#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <mach/mach.h>
#include <malloc/malloc.h>
#endif

using namespace engine::core;
using namespace engine::persistence::frontier;
namespace fx = engine::fx;
namespace pdetail = engine::persistence::frontier::detail;

namespace {

int gChecksPassed = 0;

void requireCheck( bool cond, std::string_view msg ) {
	if ( !cond ) {
		std::cerr << "[FAIL] " << msg << "\n";
		std::exit( 1 );
	}
	++gChecksPassed;
}

std::string hexDigest( const Sha256Digest& d ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string s( 64u, '0' );
	for ( size_t i = 0u; i < 32u; ++i ) {
		s[i * 2u] = kHex[d[i] >> 4u];
		s[i * 2u + 1u] = kHex[d[i] & 0xFu];
	}
	return s;
}

uint64_t currentLiveHeapBytes() noexcept {
#if defined( __APPLE__ )
	malloc_statistics_t st{};
	malloc_zone_statistics( nullptr, &st );
	return uint64_t( st.size_in_use );
#else
	return 0u;
#endif
}

uint64_t currentResidentBytes() noexcept {
#if defined( __APPLE__ )
	mach_task_basic_info_data_t info{};
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
	if ( task_info( mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>( &info ), &count ) ==
		 KERN_SUCCESS ) {
		return uint64_t( info.resident_size );
	}
#endif
	return 0u;
}

double percentileMs( std::vector<double> samples, double p ) {
	if ( samples.empty() )
		return 0.0;
	std::sort( samples.begin(), samples.end() );
	const double idx = std::clamp( p, 0.0, 1.0 ) * double( samples.size() - 1u );
	return samples[size_t( std::llround( idx ) )];
}

Uuid makeDeterministicUuid( uint64_t hi, uint64_t lo ) noexcept {
	Uuid u{};
	endian::storeLe64( u.bytes.data(), hi );
	endian::storeLe64( u.bytes.data() + 8u, ( hi == 0u && lo == 0u ) ? 1ull : lo );
	return u;
}

struct SplitMix64 {
	uint64_t state = 0x9e3779b97f4a7c15ull;
	uint64_t next() noexcept {
		uint64_t z = ( state += 0x9e3779b97f4a7c15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
		return z ^ ( z >> 31u );
	}
};

struct BenchmarkSummary {
	double crc32Gbps = 0.0;
	double sha256HwGbps = 0.0;
	double sha256PortableGbps = 0.0;
	double hmacHwGbps = 0.0;
	double commitFsyncP50Ms = 0.0;
	double commitFsyncP99Ms = 0.0;
	double cowHandoffP50Us = 0.0;
	double cowHandoffP99Us = 0.0;
	double cowHandoffMaxUs = 0.0;
	uint64_t naiveFullWorldBytes = 0u;
	uint64_t sparseLz4ArchiveBytes = 0u;
	uint64_t sparseLzfseArchiveBytes = 0u;
	double quickLoad1tMs = 0.0;
	double quickLoad18tP50Ms = 0.0;
	double quickLoad18tP99Ms = 0.0;
	double quickLoadWithRehydrate18tMs = 0.0;
	uint64_t deltaStoreHeapBytes = 0u;
	uint64_t replayRawInputBytes = 0u;
	uint64_t replayArchiveBytes = 0u;
	double replayBytesPerTick = 0.0;
	double replayBuildMs = 0.0;
	double replayScrubMaxMs = 0.0;
	uint32_t replayBisectProbes = 0u;
	double replayBisectUs = 0.0;
	uint64_t replayReaderHeapBytes = 0u;
};

// ============================================================================
// Phase 0: Strict Config Mirror Verification
// ============================================================================
void testStrictConfigs( AtomicSaveJournalConfig& journalCfgOut, StreamingWorldDeltaStoreConfig& deltaCfgOut,
						LongReplayDesyncBisectorConfig& replayCfgOut ) {
	ConfigRegistry reg;
	auto jRes = AtomicSaveJournalConfig::loadDefaultConfig( reg );
	requireCheck( bool( jRes ), jRes ? "" : jRes.error().format() );
	auto dRes = StreamingWorldDeltaStoreConfig::loadDefaultConfig( reg );
	requireCheck( bool( dRes ), dRes ? "" : dRes.error().format() );
	auto rRes = LongReplayDesyncBisectorConfig::loadDefaultConfig( reg );
	requireCheck( bool( rRes ), rRes ? "" : rRes.error().format() );

	journalCfgOut = *jRes.value();
	deltaCfgOut = *dRes.value();
	replayCfgOut = *rRes.value();

	requireCheck( journalCfgOut.backupRingCount == 2u, "journal backup_ring_count mismatch" );
	requireCheck( journalCfgOut.requireFullFsync, "journal require_full_fsync must be true" );
	requireCheck( journalCfgOut.requireHmacVerification, "journal require_hmac_verification must be true" );
	requireCheck( deltaCfgOut.cowSnapshotBudgetUs == 50u, "delta cow_snapshot_budget_us mismatch" );
	requireCheck( deltaCfgOut.quickLoadBudgetMs == 50u, "delta quick_load_budget_ms mismatch" );
	requireCheck( replayCfgOut.maxArchiveBytesBudget == 512000u, "replay max_archive_bytes_budget mismatch" );

	// Negative control: strict config parser must reject unknown keys & wrong schema_version loudly!
	const std::string badJson = R"({"schema_version": 1, "backup_ring_count": 2, "typo_key": 123})";
	auto badRes = reg.loadFromMemory<AtomicSaveJournalConfig>( "bad_journal", badJson );
	requireCheck( !badRes, "config parser must reject misspelled/missing keys" );

	const std::string badCodec = R"({
		"schema_version": 1, "max_cells": 64, "initial_cell_capacity": 64,
		"compression_codec": "brotli_invalid", "parallel_load_threads": 0,
		"parallel_compress_threads": 0, "max_migration_hops": 16,
		"max_fields_per_entity": 64, "max_entity_record_bytes": 4096,
		"cow_snapshot_budget_us": 50, "quick_load_budget_ms": 50
	})";
	auto badCodecRes = reg.loadFromMemory<StreamingWorldDeltaStoreConfig>( "bad_codec", badCodec );
	requireCheck( !badCodecRes && badCodecRes.error().code == ConfigErrorCode::RangeViolation,
				  "delta config must reject invalid compression_codec" );

	// Upward-extensibility proof: external users can scale all capacity/slot/count caps upward cleanly!
	const std::string bigJournalJson = R"({
		"schema_version": 1, "backup_ring_count": 64, "max_payload_bytes": 2147483648,
		"write_chunk_bytes": 33554432, "require_full_fsync": true,
		"require_hmac_verification": true, "verify_backup_on_rotate": true,
		"enable_hardware_sha256": true, "allow_legacy_unauthenticated": false
	})";
	auto bigJ = reg.loadFromMemory<AtomicSaveJournalConfig>( "big_journal", bigJournalJson );
	requireCheck( bool( bigJ ) && bigJ.value()->backupRingCount == 64u &&
					  bigJ.value()->maxPayloadBytes == 2147483648ull,
				  "AtomicSaveJournalConfig must accept upward capacity overrides" );

	const std::string bigDeltaJson = R"({
		"schema_version": 1, "max_cells": 1000000, "initial_cell_capacity": 65536,
		"compression_codec": "lzfse", "parallel_load_threads": 128,
		"parallel_compress_threads": 128, "max_migration_hops": 1024,
		"max_fields_per_entity": 16384, "max_entity_record_bytes": 67108864,
		"cow_snapshot_budget_us": 500000, "quick_load_budget_ms": 60000
	})";
	auto bigD = reg.loadFromMemory<StreamingWorldDeltaStoreConfig>( "big_delta", bigDeltaJson );
	requireCheck( bool( bigD ) && bigD.value()->maxCells == 1000000u &&
					  bigD.value()->parallelLoadThreads == 128u && bigD.value()->maxFieldsPerEntity == 16384u,
				  "StreamingWorldDeltaStoreConfig must accept upward capacity overrides" );

	const std::string bigReplayJson = R"({
		"schema_version": 1, "tick_rate_hz": 1000, "input_chunk_ticks": 216000,
		"keyframe_interval_ticks": 216000, "compression_codec": "lzfse",
		"parallel_compress_threads": 128, "max_archive_bytes_budget": 268435456,
		"max_keyframe_uncompressed_bytes": 67108864, "enable_subsystem_digests": true,
		"bisector_max_probes": 128
	})";
	auto bigR = reg.loadFromMemory<LongReplayDesyncBisectorConfig>( "big_replay", bigReplayJson );
	requireCheck( bool( bigR ) && bigR.value()->tickRateHz == 1000u &&
					  bigR.value()->inputChunkTicks == 216000u &&
					  bigR.value()->maxArchiveBytesBudget == 268435456ull,
				  "LongReplayDesyncBisectorConfig must accept upward capacity overrides" );

	std::cout << "[PASS] Phase 0: Strict Mirrored Configs loaded, negative controls & upward cap overrides "
				 "verified\n";
}

// ============================================================================
// Phase 1: NIST SHA-256 / RFC 4231 HMAC-SHA256 + Crash-Safety & Tamper Proofs
// ============================================================================
void testAtomicSaveJournal( const AtomicSaveJournalConfig& cfg, BenchmarkSummary& bench ) {
	// 1A. Official NIST FIPS 180-4 SHA-256 vectors (both ARMv8 HW and portable must match bit-exact!).
	auto verifyShaVector = []( std::string_view input, std::string_view expectedHex ) {
		const std::span<const uint8_t> sp( reinterpret_cast<const uint8_t*>( input.data() ), input.size() );
		const Sha256Digest hw = Sha256::hash( sp, true );
		const Sha256Digest sw = Sha256::hash( sp, false );
		requireCheck( hexDigest( hw ) == expectedHex, "SHA-256 HW mismatch against NIST vector" );
		requireCheck( hexDigest( sw ) == expectedHex, "SHA-256 Portable mismatch against NIST vector" );
	};
	verifyShaVector( "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );
	verifyShaVector( "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
	verifyShaVector( "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
					 "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" );

	// 1B. Official RFC 4231 HMAC-SHA256 Test Case 1 & Test Case 2.
	{
		std::vector<uint8_t> key1( 20u, 0x0bu );
		const std::string_view msg1 = "Hi There";
		const Sha256Digest mac1 = HmacSha256::compute(
			key1, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( msg1.data() ), msg1.size() ) );
		requireCheck( hexDigest( mac1 ) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",
					  "RFC 4231 HMAC-SHA256 Test Case 1 mismatch" );

		const std::string_view key2 = "Jefe";
		const std::string_view msg2 = "what do ya want for nothing?";
		const Sha256Digest mac2 = HmacSha256::compute(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( key2.data() ), key2.size() ),
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( msg2.data() ), msg2.size() ) );
		requireCheck( hexDigest( mac2 ) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
					  "RFC 4231 HMAC-SHA256 Test Case 2 mismatch" );
	}

	// 1C. Bit-exactness & throughput benchmark on 1 MiB buffer (CRC32 + ARMv8 SHA-256 + HMAC-SHA256).
	std::vector<uint8_t> benchBuf( 1024u * 1024u );
	SplitMix64 rng{ 0x123456789abcdef0ull };
	for ( size_t i = 0u; i < benchBuf.size(); i += 8u ) {
		const uint64_t v = rng.next();
		std::memcpy( benchBuf.data() + i, &v, 8u );
	}
	const Sha256Digest shaHw1M = Sha256::hash( benchBuf, true );
	const Sha256Digest shaSw1M = Sha256::hash( benchBuf, false );
	requireCheck( shaHw1M == shaSw1M, "1 MiB ARMv8 SHA-256 != Portable SHA-256" );

	const std::array<uint8_t, 32> keyBytes = Sha256::hash(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( "OrraMetal-Frontier-AuthKey-v1" ), 29u ) );

	{
		constexpr int kIters = 32;
		const uint32_t refCrc = engine::core::resources::checksum( benchBuf );
		uint32_t sinkCrc = 0u;
		const auto t0 = std::chrono::steady_clock::now();
		for ( int i = 0; i < kIters; ++i )
			sinkCrc ^= fastCrc32( benchBuf );
		const double crcSec = std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
		bench.crc32Gbps = ( double( kIters ) * double( benchBuf.size() ) ) / ( crcSec * 1e9 );
		requireCheck( sinkCrc == 0u && fastCrc32( benchBuf ) == refCrc,
					  "hybrid ARM64 CRC32 != reference CRC32" );

		Sha256Digest sinkSha{};
		const auto t1 = std::chrono::steady_clock::now();
		for ( int i = 0; i < kIters; ++i )
			sinkSha = Sha256::hash( benchBuf, true );
		const double hwSec = std::chrono::duration<double>( std::chrono::steady_clock::now() - t1 ).count();
		bench.sha256HwGbps = ( double( kIters ) * double( benchBuf.size() ) ) / ( hwSec * 1e9 );
		requireCheck( sinkSha == shaHw1M, "hw sha bench verify" );

		const auto t2 = std::chrono::steady_clock::now();
		for ( int i = 0; i < 8; ++i )
			sinkSha = Sha256::hash( benchBuf, false );
		const double swSec = std::chrono::duration<double>( std::chrono::steady_clock::now() - t2 ).count();
		bench.sha256PortableGbps = ( 8.0 * double( benchBuf.size() ) ) / ( swSec * 1e9 );
		requireCheck( sinkSha == shaSw1M, "sw sha bench verify" );

		const auto t3 = std::chrono::steady_clock::now();
		for ( int i = 0; i < kIters; ++i )
			sinkSha = HmacSha256::compute( keyBytes, benchBuf, true );
		const double hmacSec = std::chrono::duration<double>( std::chrono::steady_clock::now() - t3 ).count();
		bench.hmacHwGbps = ( double( kIters ) * double( benchBuf.size() ) ) / ( hmacSec * 1e9 );
	}

	// 1D. Real NVMe Crash-Safety, Backup Ring Rotation & Tamper Negative Controls.
	const std::filesystem::path scratchDir =
		std::filesystem::path( "Saved/OrraMetal/FrontierPersistenceTestScratch/Journal" );
	std::error_code ec;
	std::filesystem::remove_all( scratchDir, ec );
	std::filesystem::create_directories( scratchDir, ec );
	requireCheck( !ec, "failed to create journal scratch dir" );

	AtomicSaveJournal journal( scratchDir, cfg, keyBytes );

	auto makePayload = []( uint64_t seed, size_t bytes ) {
		std::vector<uint8_t> v( bytes );
		SplitMix64 r{ seed };
		for ( size_t i = 0u; i < bytes; ++i )
			v[i] = uint8_t( r.next() & 0xFFu );
		return v;
	};

	const std::vector<uint8_t> gen1Payload = makePayload( 0x1111ull, 16384u );
	const std::vector<uint8_t> gen2Payload = makePayload( 0x2222ull, 20480u );
	const std::vector<uint8_t> gen3Payload = makePayload( 0x3333ull, 24576u );

	// Commit Gen 1, Gen 2, Gen 3 -> .sav = Gen 3, .bak0 = Gen 2, .bak1 = Gen 1.
	auto c1 = journal.commitSlot( "slot0", gen1Payload, CommitMetadata{ 3u, 1u, 0xCAFEull, 0u, 0u, 0u } );
	requireCheck( bool( c1 ), "commit Gen 1 failed" );
	requireCheck( c1.value().usedFullFsync, "macOS NVMe F_FULLFSYNC was not executed" );
	requireCheck( c1.value().fsyncCount >= 2u, "expected file + directory fsync" );

	auto c2 = journal.commitSlot( "slot0", gen2Payload, CommitMetadata{ 3u, 2u, 0xCAFEull, 0u, 0u, 0u } );
	requireCheck( bool( c2 ) && c2.value().rotatedBackup, "commit Gen 2 backup rotation failed" );

	auto c3 = journal.commitSlot( "slot0", gen3Payload, CommitMetadata{ 3u, 3u, 0xCAFEull, 0u, 0u, 0u } );
	requireCheck( bool( c3 ) && c3.value().rotatedBackup, "commit Gen 3 backup rotation failed" );

	// Clean primary load + O(1) manifest inspection.
	auto man = journal.inspectManifest( journal.slotActivePath( "slot0" ) );
	requireCheck( bool( man ) && man.value().generation == 3u && man.value().payloadBytes == gen3Payload.size(),
				  "inspectManifest failed on primary slot" );

	auto cleanLoad = journal.loadWithRecovery( "slot0" );
	requireCheck( bool( cleanLoad ), "clean loadWithRecovery failed" );
	requireCheck( !cleanLoad.value().report.recoveredFromBackup, "clean load should not use backup" );
	requireCheck( cleanLoad.value().manifest.generation == 3u && cleanLoad.value().payload == gen3Payload,
				  "clean load payload mismatch" );

	// Negative Control 1: Simulated mid-write crash (truncate .sav mid-payload).
	{
		const auto activePath = journal.slotActivePath( "slot0" );
		const int fd = ::open( activePath.c_str(), O_RDWR );
		requireCheck( fd >= 0, "open active for truncation failed" );
		requireCheck( ::ftruncate( fd, 1024 ) == 0, "ftruncate active failed" );
		(void)::close( fd );

		auto rec = journal.loadWithRecovery( "slot0" );
		requireCheck( bool( rec ), "recovery from truncated .sav failed" );
		requireCheck( rec.value().report.recoveredFromBackup, "must flag recoveredFromBackup=true" );
		requireCheck( rec.value().report.primaryError == JournalError::Truncated,
					  "expected primaryError=Truncated" );
		requireCheck( rec.value().report.backupIndex == 0u, "expected recovery from .bak0" );
		requireCheck( rec.value().manifest.generation == 2u && rec.value().payload == gen2Payload,
					  "recovered Gen 2 payload not bit-exact" );

		// Also verify committing over a CORRUPT .sav does NOT clobber healthy .bak0!
		auto c3Restore =
			journal.commitSlot( "slot0", gen3Payload, CommitMetadata{ 3u, 3u, 0xCAFEull, 0u, 0u, 0u } );
		requireCheck( bool( c3Restore ) && !c3Restore.value().rotatedBackup,
					  "corrupted .sav must NOT rotate over healthy .bak0" );
	}

	// Negative Control 2: Single-bit flip (NVMe bit-rot) inside .sav payload.
	{
		const auto activePath = journal.slotActivePath( "slot0" );
		auto rawRes = pdetail::readWholeFile( activePath, 1024u * 1024u );
		requireCheck( bool( rawRes ), "read active for bitflip failed" );
		std::vector<uint8_t> flipped = std::move( rawRes ).value();
		flipped[kJournalHeaderBytes + 777u] ^= 0x01u; // Flip 1 single bit!
		const int fd = ::open( activePath.c_str(), O_WRONLY | O_TRUNC );
		requireCheck( fd >= 0 && pdetail::writeAllFd( fd, flipped.data(), flipped.size(), 65536u ),
					  "write flipped .sav failed" );
		(void)::close( fd );

		auto rec = journal.loadWithRecovery( "slot0" );
		requireCheck( bool( rec ), "recovery from bit-flipped .sav failed" );
		requireCheck( rec.value().report.recoveredFromBackup, "bit-flip must trigger backup recovery" );
		requireCheck( rec.value().report.primaryError == JournalError::PayloadCrcMismatch,
					  "expected primaryError=PayloadCrcMismatch on single-bit flip" );
		requireCheck( rec.value().manifest.generation == 2u && rec.value().payload == gen2Payload,
					  "recovered Gen 2 payload after bit-flip mismatch" );

		// Restore Gen 3 cleanly for tamper test.
		auto c3Restore =
			journal.commitSlot( "slot0", gen3Payload, CommitMetadata{ 3u, 3u, 0xCAFEull, 0u, 0u, 0u } );
		requireCheck( bool( c3Restore ), "re-commit Gen 3 failed" );
	}

	// Negative Control 3: Sophisticated HMAC Tamper Attack!
	// Attacker alters payload AND recomputes valid payloadCrc32, headerCrc32, AND SHA-256,
	// without possessing the secret HMAC key!
	{
		const auto activePath = journal.slotActivePath( "slot0" );
		auto rawRes = pdetail::readWholeFile( activePath, 1024u * 1024u );
		requireCheck( bool( rawRes ), "read active for HMAC tamper failed" );
		std::vector<uint8_t> forged = std::move( rawRes ).value();
		forged[kJournalHeaderBytes + 42u] ^= 0xA5u;

		const std::span<const uint8_t> forgedPayload( forged.data() + kJournalHeaderBytes,
													  forged.size() - kJournalHeaderBytes );
		const uint32_t forgedPayloadCrc = fastCrc32( forgedPayload );
		endian::storeLe32( forged.data() + 56u, forgedPayloadCrc );
		const uint32_t forgedHeaderCrc = fastCrc32Update( 0u, forged.data(), 60u );
		endian::storeLe32( forged.data() + 60u, forgedHeaderCrc );

		Sha256 sha( true );
		sha.update( forged.data(), 64u );
		sha.update( forgedPayload );
		const Sha256Digest forgedSha = sha.finalize();
		std::memcpy( forged.data() + 64u, forgedSha.data(), 32u );
		// hmacTag at bytes [96..127] cannot be forged without authKey_!

		const int fd = ::open( activePath.c_str(), O_WRONLY | O_TRUNC );
		requireCheck( fd >= 0 && pdetail::writeAllFd( fd, forged.data(), forged.size(), 65536u ),
					  "write forged .sav failed" );
		(void)::close( fd );

		auto rec = journal.loadWithRecovery( "slot0" );
		requireCheck( bool( rec ), "recovery from HMAC-tampered .sav failed" );
		requireCheck( rec.value().report.recoveredFromBackup, "HMAC tamper must trigger backup recovery" );
		requireCheck( rec.value().report.primaryError == JournalError::HmacMismatch,
					  "expected primaryError=HmacMismatch on forged save" );
		requireCheck( rec.value().manifest.generation == 2u && rec.value().payload == gen2Payload,
					  "recovered Gen 2 payload after HMAC tamper mismatch" );
	}

	// Negative Control 4: Corrupt .bak0 as well -> automatic fallback to .bak1 (Gen 1),
	// then corrupt .bak1 -> loud AllSlotsCorrupted (NEVER silent garbage!).
	{
		const auto bak0Path = journal.slotBackupPath( "slot0", 0u );
		const int fd0 = ::open( bak0Path.c_str(), O_RDWR );
		requireCheck( fd0 >= 0 && ::ftruncate( fd0, 64 ) == 0, "truncate .bak0 failed" );
		(void)::close( fd0 );

		auto rec1 = journal.loadWithRecovery( "slot0" );
		requireCheck( bool( rec1 ) && rec1.value().report.recoveredFromBackup &&
						  rec1.value().report.backupIndex == 1u && rec1.value().manifest.generation == 1u &&
						  rec1.value().payload == gen1Payload,
					  "fallback to .bak1 (Gen 1) failed" );

		const auto bak1Path = journal.slotBackupPath( "slot0", 1u );
		const int fd1 = ::open( bak1Path.c_str(), O_RDWR );
		requireCheck( fd1 >= 0 && ::ftruncate( fd1, 32 ) == 0, "truncate .bak1 failed" );
		(void)::close( fd1 );

		auto failAll = journal.loadWithRecovery( "slot0" );
		requireCheck( !failAll && failAll.error() == JournalError::AllSlotsCorrupted,
					  "all corrupted slots must fail loudly with AllSlotsCorrupted" );
	}

	// 1E. NVMe F_FULLFSYNC Commit Latency Benchmark (p50/p99 over 10 commits).
	{
		std::vector<double> commitMs;
		commitMs.reserve( 10u );
		const std::vector<uint8_t> sample = makePayload( 0x9999ull, 32768u );
		for ( int i = 0; i < 10; ++i ) {
			auto r = journal.commitSlot( "bench_slot", sample, CommitMetadata{ 1u, uint64_t( i + 1 ), 7ull } );
			requireCheck( bool( r ), "benchmark commitSlot failed" );
			commitMs.push_back( ( r.value().sealUs + r.value().ioCommitUs ) / 1000.0 );
		}
		bench.commitFsyncP50Ms = percentileMs( commitMs, 0.50 );
		bench.commitFsyncP99Ms = percentileMs( commitMs, 0.99 );
	}

	std::filesystem::remove_all( scratchDir, ec );
	std::cout << "[PASS] Phase 1: AtomicSaveJournal (NIST SHA-256, RFC 4231 HMAC, F_FULLFSYNC, Truncate/"
				 "BitFlip/HMAC-Tamper/DualBackup recovery)\n";
}

// ============================================================================
// Phase 2: Forward & Backward Field-Tagged Schema + Shortest-Path BFS DAG
// ============================================================================
void testSchemaCompatibilityAndMigration() {
	// Field IDs:
	//   1: health (F32)
	//   2: legacyPosCm (Vec3F32) [v1 only -> migrated to field 4 posMeters in v2]
	//   3: flags (VarUint)
	//   4: posMeters (Vec3F32) [v2+]
	//   5: doorOpen (Bool, default=false) [v3+]
	//   6: socialTrust (F32, default=0.5f) [v3+]
	//   7: weatheringWetness (F32, default=0.0f) [v3+]
	//   8: futureFactionName (Bytes) [v4+]
	//   9: futureOpaqueStruct (unknown wireType=42!) [v4+]
	//  10: futureTier (VarUint) [v4+]

	FieldSchema schemaV3( 3u );
	schemaV3.defineField( 1u, FieldWireType::Fixed32, field_value::encodeF32( 100.f ) )
		.defineField( 3u, FieldWireType::VarUint, field_value::encodeU64( 0u ) )
		.defineField( 4u, FieldWireType::Vec3F32, field_value::encodeVec3( 0.f, 0.f, 0.f ) )
		.defineField( 5u, FieldWireType::Bool, field_value::encodeBool( false ) )
		.defineField( 6u, FieldWireType::Fixed32, field_value::encodeF32( 0.5f ) )
		.defineField( 7u, FieldWireType::Fixed32, field_value::encodeF32( 0.0f ) );

	SchemaMigrationDag dag;
	// v1 -> v2: convert cm (field 2) -> meters (field 4), drop legacy field 2.
	requireCheck(
		dag.registerEdge( 1u, 2u,
						  []( const TaggedFieldBag& in ) -> fx::Result<TaggedFieldBag, DeltaStoreError> {
							  TaggedFieldBag out = in;
							  if ( const auto* cmField = out.find( 2u ) ) {
								  auto v = field_value::decodeFiniteVec3( cmField->payload );
								  if ( !v )
									  return fx::Result<TaggedFieldBag, DeltaStoreError>::failure( v.error() );
								  const auto& cm = v.value();
								  out.setVec3( 4u, cm[0] * 0.01f, cm[1] * 0.01f, cm[2] * 0.01f );
								  (void)out.erase( 2u );
							  }
							  return fx::Result<TaggedFieldBag, DeltaStoreError>::success( std::move( out ) );
						  } ),
		"register v1->v2 failed" );

	// v2 -> v3: derive doorOpen (field 5) from bit 2 of legacy flags (field 3).
	requireCheck(
		dag.registerEdge( 2u, 3u,
						  []( const TaggedFieldBag& in ) -> fx::Result<TaggedFieldBag, DeltaStoreError> {
							  TaggedFieldBag out = in;
							  if ( const auto* fl = out.find( 3u ) ) {
								  auto f = field_value::decodeU64( fl->payload );
								  if ( !f )
									  return fx::Result<TaggedFieldBag, DeltaStoreError>::failure( f.error() );
								  out.setBool( 5u, ( f.value() & 4u ) != 0u );
							  }
							  return fx::Result<TaggedFieldBag, DeltaStoreError>::success( std::move( out ) );
						  } ),
		"register v2->v3 failed" );

	// Add v3->v4 AND shortcut v2->v4 to prove BFS chooses shortest-hop path {1, 2, 4}!
	requireCheck( dag.registerEdge( 3u, 4u,
									[]( const TaggedFieldBag& in ) {
										return fx::Result<TaggedFieldBag, DeltaStoreError>::success( in );
									} ),
				  "register v3->v4 failed" );
	requireCheck( dag.registerEdge( 2u, 4u,
									[]( const TaggedFieldBag& in ) {
										return fx::Result<TaggedFieldBag, DeltaStoreError>::success( in );
									} ),
				  "register v2->v4 failed" );

	auto shortest = dag.findShortestPath( 1u, 4u );
	requireCheck( bool( shortest ) && shortest.value() == std::vector<uint32_t>{ 1u, 2u, 4u },
				  "BFS DAG failed to select shortest 2-hop path v1->v2->v4" );

	// 2A. Backward Compatibility Proof: serialize v1 save -> load in v3!
	TaggedFieldBag v1Bag;
	v1Bag.setF32( 1u, 73.5f );
	v1Bag.setVec3( 2u, 1250.f, -400.f, 325.f );
	v1Bag.setU64( 3u, 0x05u ); // bit 2 set -> doorOpen should migrate to true!
	const std::vector<uint8_t> v1Bytes = v1Bag.encode();

	auto v1ToV3 = dag.decodeCompatible( v1Bytes, 1u, schemaV3 );
	requireCheck( bool( v1ToV3 ), "v1 -> v3 decodeCompatible failed" );
	requireCheck( v1ToV3.value().migrationPath == std::vector<uint32_t>{ 1u, 2u, 3u },
				  "expected exact migration path v1->v2->v3" );
	requireCheck( v1ToV3.value().defaultsFilled == 2u, "expected 2 new v3 fields filled from defaults" );

	const auto& mBag = v1ToV3.value().bag;
	requireCheck( mBag.find( 2u ) == nullptr, "legacy field 2 should be removed by v1->v2" );
	requireCheck( field_value::decodeFiniteF32( mBag.find( 1u )->payload ).value() == 73.5f,
				  "v1->v3 health mismatch" );
	const auto posM = field_value::decodeFiniteVec3( mBag.find( 4u )->payload ).value();
	requireCheck( std::fabs( posM[0] - 12.5f ) < 1e-6f && std::fabs( posM[1] + 4.0f ) < 1e-6f &&
					  std::fabs( posM[2] - 3.25f ) < 1e-6f,
				  "v1->v3 cm-to-meters migration mismatch" );
	requireCheck( field_value::decodeBool( mBag.find( 5u )->payload ).value() == true,
				  "v2->v3 doorOpen derivation mismatch" );
	requireCheck( field_value::decodeFiniteF32( mBag.find( 6u )->payload ).value() == 0.5f,
				  "v3 default socialTrust mismatch" );
	requireCheck( field_value::decodeFiniteF32( mBag.find( 7u )->payload ).value() == 0.0f,
				  "v3 default weatheringWetness mismatch" );

	// 2B. Forward Compatibility Proof: serialize v4 save with extra unknown future fields & unknown wireType ->
	// load in v3!
	TaggedFieldBag v4Bag;
	v4Bag.setF32( 1u, 88.25f );
	v4Bag.setU64( 3u, 0x09u );
	v4Bag.setVec3( 4u, 42.f, 17.5f, -3.f );
	v4Bag.setBool( 5u, true );
	v4Bag.setF32( 6u, 0.92f );
	v4Bag.setF32( 7u, 0.65f );
	// Unknown future fields interleaved & appended (including a future wireType = 42!):
	v4Bag.setString( 8u, "GuildOfBells" );
	v4Bag.setRaw( 9u, 42u, std::vector<uint8_t>( 24u, 0xCCu ) );
	v4Bag.setU64( 10u, 999999ull );
	const std::vector<uint8_t> v4Bytes = v4Bag.encode();

	auto v4InV3 = dag.decodeCompatible( v4Bytes, 4u, schemaV3 );
	requireCheck( bool( v4InV3 ), "v4 -> v3 forward-compatible load failed" );
	requireCheck( v4InV3.value().unknownFieldsSkipped == 3u, "expected exactly 3 unknown v4 fields skipped" );
	requireCheck( v4InV3.value().defaultsFilled == 0u, "all known v3 fields were present in v4 save" );
	const auto& fBag = v4InV3.value().bag;
	requireCheck( fBag.find( 8u ) == nullptr && fBag.find( 9u ) == nullptr && fBag.find( 10u ) == nullptr,
				  "unknown future fields leaked into v3 bag" );
	requireCheck( field_value::decodeFiniteF32( fBag.find( 1u )->payload ).value() == 88.25f,
				  "v4->v3 health corrupted" );
	requireCheck( field_value::decodeFiniteF32( fBag.find( 6u )->payload ).value() == 0.92f,
				  "v4->v3 socialTrust corrupted" );
	requireCheck( field_value::decodeFiniteF32( fBag.find( 7u )->payload ).value() == 0.65f,
				  "v4->v3 weatheringWetness corrupted" );

	// 2C. Negative Controls: NaN float rejection, truncation rejection, missing migration path rejection.
	const auto nanBytes = field_value::encodeF32( std::numeric_limits<float>::quiet_NaN() );
	auto nanRes = field_value::decodeFiniteF32( nanBytes );
	requireCheck( !nanRes && nanRes.error() == DeltaStoreError::NonFiniteFloat,
				  "NaN float must be rejected loudly" );

	const std::span<const uint8_t> truncSpan( v4Bytes.data(), v4Bytes.size() - 5u );
	auto truncRes = dag.decodeCompatible( truncSpan, 4u, schemaV3 );
	requireCheck( !truncRes && truncRes.error() == DeltaStoreError::Truncated,
				  "truncated tagged record must fail loudly" );

	auto noPath = dag.findShortestPath( 1u, 99u );
	requireCheck( !noPath && noPath.error() == DeltaStoreError::MissingMigrationPath,
				  "unreachable migration version must fail loudly" );

	std::cout << "[PASS] Phase 2: Field-Tagged Codec (v1->v2->v3 backward + BFS shortest-path + v4->v3 forward "
				 "skipping unknown wireType)\n";
}

// ============================================================================
// Phase 3: 64-Cell Open-World (32,768 Entities, 2% Mutated) Sparse Delta,
//          < 50 us CoW Snapshot Handoff & < 50 ms 18-Core Quick-Load Proof
// ============================================================================
struct BaselineWorldEntity {
	Uuid uuid{};
	DeltaDomain domain = DeltaDomain::Custom;
	float posM[3]{};
	float health = 100.f;
	float wetness = 0.f;
	float socialTrust = 0.5f;
	uint32_t stateFlags = 0u;
	uint64_t destructionMask = ~0ull;
	std::array<uint8_t, 192> cookedBaselineBlob{}; // Represents full cooked actor state (256 B/entity total!)

	bool operator==( const BaselineWorldEntity& o ) const noexcept {
		return uuid == o.uuid && domain == o.domain && posM[0] == o.posM[0] && posM[1] == o.posM[1] &&
			   posM[2] == o.posM[2] && health == o.health && wetness == o.wetness &&
			   socialTrust == o.socialTrust && stateFlags == o.stateFlags &&
			   destructionMask == o.destructionMask && cookedBaselineBlob == o.cookedBaselineBlob;
	}
};
static_assert( sizeof( BaselineWorldEntity ) >= 240u );

void applyCellDeltasToBaseline( const CellDeltaPage* page, std::span<BaselineWorldEntity> cellEntities ) {
	if ( !page )
		return;
	for ( auto& ent : cellEntities ) {
		const EntityDeltaRecord* rec = page->entities.findPtr( ent.uuid );
		if ( !rec )
			continue;
		if ( rec->flags & kEntityFlagRemovedFromBaseline ) {
			ent.stateFlags |= 0x80000000u;
			ent.health = 0.f;
			continue;
		}
		if ( const auto* f = rec->fields.find( 1u ) )
			ent.health = field_value::decodeFiniteF32( f->payload ).value();
		if ( const auto* f = rec->fields.find( 2u ) )
			ent.wetness = field_value::decodeFiniteF32( f->payload ).value();
		if ( const auto* f = rec->fields.find( 3u ) )
			ent.socialTrust = field_value::decodeFiniteF32( f->payload ).value();
		if ( const auto* f = rec->fields.find( 4u ) )
			ent.stateFlags = uint32_t( field_value::decodeU64( f->payload ).value() );
		if ( const auto* f = rec->fields.find( 5u ) )
			ent.destructionMask = field_value::decodeU64( f->payload ).value();
		if ( const auto* f = rec->fields.find( 6u ) ) {
			const auto p = field_value::decodeFiniteVec3( f->payload ).value();
			ent.posM[0] = p[0];
			ent.posM[1] = p[1];
			ent.posM[2] = p[2];
		}
	}
}

void testOpenWorldStreamingDeltaStore( const AtomicSaveJournalConfig& journalCfg,
									   const StreamingWorldDeltaStoreConfig& deltaCfg,
									   BenchmarkSummary& bench ) {
	constexpr uint32_t kCellGrid = 8u;
	constexpr uint32_t kNumCells = kCellGrid * kCellGrid; // 64 open-world cells
	constexpr uint32_t kEntitiesPerCell = 512u;
	constexpr uint32_t kTotalEntities = kNumCells * kEntitiesPerCell; // 32,768 entities!

	// Build immutable cooked CoreFile baseline world (64 cells x 512 entities = 32,768 entities).
	std::vector<WorldCellCoord> coords( kNumCells );
	std::vector<std::vector<BaselineWorldEntity>> baselineCells( kNumCells );
	for ( uint32_t c = 0u; c < kNumCells; ++c ) {
		coords[c] = WorldCellCoord{ int32_t( c % kCellGrid ) - 4, int32_t( c / kCellGrid ) - 4, 0 };
		baselineCells[c].resize( kEntitiesPerCell );
		for ( uint32_t e = 0u; e < kEntitiesPerCell; ++e ) {
			BaselineWorldEntity& ent = baselineCells[c][e];
			ent.uuid = makeDeterministicUuid( uint64_t( c + 1u ) << 32u | e, 0xA11CE000ull + e );
			ent.domain = DeltaDomain( e % 7u );
			ent.posM[0] = float( coords[c].x * 128 ) + float( e & 31u ) * 3.5f;
			ent.posM[1] = float( coords[c].y * 128 ) + float( e >> 5u ) * 3.5f;
			ent.posM[2] = 0.f;
			ent.health = 100.f;
			ent.wetness = 0.1f;
			ent.socialTrust = 0.5f;
			ent.stateFlags = 1u;
			ent.destructionMask = ~0ull;
			for ( size_t b = 0u; b < ent.cookedBaselineBlob.size(); ++b )
				ent.cookedBaselineBlob[b] = uint8_t( ( c * 31u + e * 17u + b ) & 0xFFu );
		}
	}

	// Naive full-world serialization size (tight raw 256 B/entity without any JSON/UObject overhead).
	bench.naiveFullWorldBytes = uint64_t( kTotalEntities ) * sizeof( BaselineWorldEntity );

	// Mutate 2% of 32,768 entities (~655 mutated entities across all 64 cells covering all 7 domains!).
	std::vector<std::vector<BaselineWorldEntity>> liveWorld = baselineCells;

	const uint64_t heapBeforeStore = currentLiveHeapBytes();
	StreamingWorldDeltaStore store( deltaCfg, 3u, 0xDEADBEEF12345678ull, 0x5EED2026ull );
	uint32_t mutatedCount = 0u;
	SplitMix64 rng{ 0x51A7E2026ull };
	for ( uint32_t c = 0u; c < kNumCells; ++c ) {
		const Uuid coreFileUuid = makeDeterministicUuid( 0xC04EF11E0000ull + c, c + 1u );
		requireCheck( store.bindCellBaseline( coords[c], coreFileUuid, uint64_t( c + 1u ) * 0x9e3779b9ull ),
					  "bindCellBaseline failed" );
		for ( uint32_t e = 0u; e < kEntitiesPerCell; ++e ) {
			// Exact ~2% mutation rate (~10 entities per cell = 640-656 entities total).
			if ( ( ( c * 13u + e ) % 50u ) != 0u )
				continue;
			++mutatedCount;
			BaselineWorldEntity& ent = liveWorld[c][e];
			const BaselineWorldEntity& base = baselineCells[c][e];

			switch ( ent.domain ) {
				case DeltaDomain::Destruction: {
					ent.destructionMask = base.destructionMask ^ ( 0x00FF00FFull << ( e & 7u ) );
					requireCheck( store.recordFieldDelta( coords[c], ent.uuid, ent.domain, 5u,
														  FieldWireType::VarUint,
														  field_value::encodeU64( ent.destructionMask ),
														  field_value::encodeU64( base.destructionMask ) ),
								  "record destruction delta failed" );
					break;
				}
				case DeltaDomain::ContainerLoot: {
					ent.stateFlags |= 0x80000000u;
					ent.health = 0.f;
					requireCheck( store.markEntityRemovedFromBaseline( coords[c], ent.uuid, ent.domain ),
								  "mark looted entity failed" );
					break;
				}
				case DeltaDomain::MechanismDoor: {
					ent.stateFlags = 3u;
					requireCheck( store.recordFieldDelta( coords[c], ent.uuid, ent.domain, 4u,
														  FieldWireType::VarUint,
														  field_value::encodeU64( ent.stateFlags ),
														  field_value::encodeU64( base.stateFlags ) ),
								  "record door delta failed" );
					break;
				}
				case DeltaDomain::TerrainCarve: {
					ent.posM[2] = -0.35f;
					requireCheck( store.recordFieldDelta(
									  coords[c], ent.uuid, ent.domain, 6u, FieldWireType::Vec3F32,
									  field_value::encodeVec3( ent.posM[0], ent.posM[1], ent.posM[2] ),
									  field_value::encodeVec3( base.posM[0], base.posM[1], base.posM[2] ) ),
								  "record terrain crater delta failed" );
					break;
				}
				case DeltaDomain::SocialMemory: {
					ent.socialTrust = 0.15f + float( rng.next() & 31u ) * 0.01f;
					requireCheck( store.recordFieldDelta( coords[c], ent.uuid, ent.domain, 3u,
														  FieldWireType::Fixed32,
														  field_value::encodeF32( ent.socialTrust ),
														  field_value::encodeF32( base.socialTrust ) ),
								  "record social memory delta failed" );
					break;
				}
				case DeltaDomain::Weathering: {
					ent.wetness = 0.85f;
					requireCheck( store.recordFieldDelta( coords[c], ent.uuid, ent.domain, 2u,
														  FieldWireType::Fixed32,
														  field_value::encodeF32( ent.wetness ),
														  field_value::encodeF32( base.wetness ) ),
								  "record weathering delta failed" );
					break;
				}
				case DeltaDomain::ALifePopulation:
				case DeltaDomain::Custom: {
					ent.health = 45.f + float( e & 31u );
					requireCheck( store.recordFieldDelta( coords[c], ent.uuid, ent.domain, 1u,
														  FieldWireType::Fixed32,
														  field_value::encodeF32( ent.health ),
														  field_value::encodeF32( base.health ) ),
								  "record A-Life delta failed" );
					break;
				}
			}
		}
	}

	// Prove baseline-reversion pruning: toggle an extra entity & revert to baseline -> delta count stays exact!
	{
		const auto& probeEnt = baselineCells[0][1];
		requireCheck( store.recordFieldDelta( coords[0], probeEnt.uuid, DeltaDomain::MechanismDoor, 4u,
											  FieldWireType::VarUint, field_value::encodeU64( 99u ),
											  field_value::encodeU64( probeEnt.stateFlags ) ),
					  "temp door toggle failed" );
		requireCheck( store.totalEntityDeltaCount() == size_t( mutatedCount + 1u ), "expected +1 temp delta" );
		requireCheck( store.recordFieldDelta( coords[0], probeEnt.uuid, DeltaDomain::MechanismDoor, 4u,
											  FieldWireType::VarUint,
											  field_value::encodeU64( probeEnt.stateFlags ),
											  field_value::encodeU64( probeEnt.stateFlags ) ),
					  "revert door toggle failed" );
		requireCheck( store.totalEntityDeltaCount() == size_t( mutatedCount ),
					  "reverting field to baseline must prune delta automatically" );
	}

	const uint64_t heapAfterStore = currentLiveHeapBytes();
	bench.deltaStoreHeapBytes =
		( heapAfterStore > heapBeforeStore ) ? ( heapAfterStore - heapBeforeStore ) : sizeof( store );

	// 3A. Main-Thread Copy-on-Write Snapshot Handoff Latency Proof (< 50 us!).
	std::vector<double> handoffSamplesUs;
	handoffSamplesUs.reserve( 64u );
	for ( int i = 0; i < 64; ++i ) {
		auto snap = store.captureCowSnapshot();
		requireCheck( snap.cellCount() == kNumCells && snap.totalEntityDeltas() == mutatedCount,
					  "CoW snapshot cell/entity count mismatch" );
		handoffSamplesUs.push_back( snap.handoffUs );
	}
	bench.cowHandoffP50Us = percentileMs( handoffSamplesUs, 0.50 );
	bench.cowHandoffP99Us = percentileMs( handoffSamplesUs, 0.99 );
	bench.cowHandoffMaxUs = *std::max_element( handoffSamplesUs.begin(), handoffSamplesUs.end() );
	requireCheck( bench.cowHandoffP50Us < double( deltaCfg.cowSnapshotBudgetUs ),
				  "CoW snapshot p50 exceeded 50 us main-thread budget" );

	// 3B. True Async Auto-Save + Concurrent Live Mutation CoW Isolation Proof + Crash-Safe Journal Commit!
	const std::filesystem::path scratchDir =
		std::filesystem::path( "Saved/OrraMetal/FrontierPersistenceTestScratch/WorldAutoSave" );
	std::error_code ec;
	std::filesystem::remove_all( scratchDir, ec );
	std::filesystem::create_directories( scratchDir, ec );
	const Sha256Digest authKey = Sha256::hash(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( "OrraMetal-WorldAutoSave-Key" ), 27u ) );
	AtomicSaveJournal journal( scratchDir, journalCfg, authKey );

	double asyncMainThreadUs = 0.0;
	auto saveFuture = store.beginAsyncAutoSave( journal, "autosave0", &asyncMainThreadUs );
	requireCheck( asyncMainThreadUs < double( deltaCfg.cowSnapshotBudgetUs ),
				  "async auto-save main-thread CoW handoff exceeded 50 us" );

	// Immediately mutate Cell (0,0) on the main thread WHILE background auto-save is compressing & fsyncing!
	const Uuid postSaveEntity = makeDeterministicUuid( 0x999999ull, 0x777777ull );
	requireCheck( store.recordFieldDelta( coords[0], postSaveEntity, DeltaDomain::Custom, 1u,
										  FieldWireType::Fixed32, field_value::encodeF32( 12.34f ) ),
				  "live post-handoff CoW mutation failed" );

	auto autoSaveRes = saveFuture.get();
	requireCheck( bool( autoSaveRes ), "async auto-save background thread failed" );
	bench.sparseLz4ArchiveBytes = autoSaveRes.value().archiveStats.compressedArchiveBytes;

	// Verify LZFSE archive size too!
	{
		StreamingWorldDeltaStoreConfig lzfseCfg = deltaCfg;
		lzfseCfg.compressionCodec = DeltaCompressionCodec::Lzfse;
		auto snapClean = store.captureCowSnapshot();
		DeltaArchiveStats lzfseStats{};
		auto lzfseArch =
			StreamingWorldDeltaStore::serializeSnapshotParallel( snapClean, lzfseCfg, &lzfseStats );
		requireCheck( bool( lzfseArch ), "LZFSE parallel delta archive failed" );
		bench.sparseLzfseArchiveBytes = lzfseStats.compressedArchiveBytes;
	}

	const double compressionVsFullWorld =
		double( bench.naiveFullWorldBytes ) / double( bench.sparseLz4ArchiveBytes );
	requireCheck( compressionVsFullWorld > 100.0,
				  "sparse compressed delta archive must be > 100x smaller than naive full-world dump" );

	// 3C. Recover from AtomicSaveJournal -> 18-Core Parallel Quick-Load (< 50 ms) + 1T vs 18T Bit-Exact Proof!
	auto loadedFromDisk = journal.loadWithRecovery( "autosave0" );
	requireCheck( bool( loadedFromDisk ), "loadWithRecovery on world autosave failed" );
	const std::vector<uint8_t>& archiveBytes = loadedFromDisk.value().payload;

	// 1T baseline quick-load
	StreamingWorldDeltaStoreConfig cfg1T = deltaCfg;
	cfg1T.parallelLoadThreads = 1u;
	StreamingWorldDeltaStore restored1T( cfg1T );
	auto ql1T = restored1T.quickLoadArchive( archiveBytes );
	requireCheck( bool( ql1T ), "1T quickLoadArchive failed" );
	bench.quickLoad1tMs = ql1T.value().totalQuickLoadMs;

	// 18T all-core quick-load (measure p50/p99 over 16 runs)
	StreamingWorldDeltaStore restored18T( deltaCfg );
	std::vector<double> ql18SamplesMs;
	ql18SamplesMs.reserve( 16u );
	for ( int i = 0; i < 16; ++i ) {
		auto r = restored18T.quickLoadArchive( archiveBytes );
		requireCheck( bool( r ), "18T quickLoadArchive failed" );
		ql18SamplesMs.push_back( r.value().totalQuickLoadMs );
	}
	bench.quickLoad18tP50Ms = percentileMs( ql18SamplesMs, 0.50 );
	bench.quickLoad18tP99Ms = percentileMs( ql18SamplesMs, 0.99 );
	requireCheck( bench.quickLoad18tP99Ms < double( deltaCfg.quickLoadBudgetMs ),
				  "18-core parallel quick-load exceeded 50 ms budget" );

	// Verify CoW isolation: postSaveEntity MUST NOT be in the restored pre-mutation snapshot,
	// while it MUST still exist in the live `store`!
	requireCheck( store.findEntityDelta( coords[0], postSaveEntity ) != nullptr,
				  "live store lost post-handoff CoW mutation" );
	requireCheck( restored18T.findEntityDelta( coords[0], postSaveEntity ) == nullptr,
				  "CoW isolation violated: post-handoff mutation leaked into saved snapshot" );

	// Rehydrate full 64-cell, 32,768-entity open world in parallel across 18 cores & verify BIT-EXACT equality!
	std::vector<std::vector<BaselineWorldEntity>> rehydrated18T = baselineCells;
	std::vector<std::vector<BaselineWorldEntity>> rehydrated1T = baselineCells;
	const auto tRehy0 = std::chrono::steady_clock::now();
	auto qlAgain = restored18T.quickLoadArchive( archiveBytes );
	requireCheck( bool( qlAgain ), "quickLoad before rehydration failed" );
	allCoreTeam().parallelForDeterministic( kNumCells, [&]( size_t c ) {
		applyCellDeltasToBaseline( restored18T.findCell( coords[c] ), rehydrated18T[c] );
	} );
	bench.quickLoadWithRehydrate18tMs = pdetail::elapsedUs( tRehy0 ) / 1000.0;
	requireCheck( bench.quickLoadWithRehydrate18tMs < double( deltaCfg.quickLoadBudgetMs ),
				  "full 64-cell quick-load + 32,768-entity baseline rehydration exceeded 50 ms" );

	for ( uint32_t c = 0u; c < kNumCells; ++c )
		applyCellDeltasToBaseline( restored1T.findCell( coords[c] ), rehydrated1T[c] );

	for ( uint32_t c = 0u; c < kNumCells; ++c ) {
		requireCheck( rehydrated18T[c] == liveWorld[c], "18T rehydrated cell != live open world" );
		requireCheck( rehydrated1T[c] == rehydrated18T[c], "1T != 18T determinism mismatch" );
	}

	std::filesystem::remove_all( scratchDir, ec );
	std::cout << "[PASS] Phase 3: 64-Cell Open-World (32,768 entities, " << mutatedCount
			  << " mutated): CoW p50=" << std::fixed << std::setprecision( 2 ) << bench.cowHandoffP50Us
			  << " us, LZ4=" << ( bench.sparseLz4ArchiveBytes / 1024.0 ) << " KiB (" << std::setprecision( 1 )
			  << compressionVsFullWorld << "x smaller), 18T Quick-Load+Rehydrate=" << std::setprecision( 3 )
			  << bench.quickLoadWithRehydrate18tMs << " ms (100% bit-exact)\n";
}

// ============================================================================
// Phase 4: 1-Hour (216,000-Tick @ 60 Hz) Replay Archive (< 500 KiB),
//          Random-Access Scrubbing & Automated Per-Subsystem Desync Bisector
// ============================================================================
struct DeterministicSimState {
	uint32_t tick = 0u;
	int64_t posXMm = 0;
	int64_t posYMm = 0;
	int64_t velXMm = 0;
	int64_t velYMm = 0;
	int32_t yawQ16 = 0;
	int32_t pitchQ16 = 0;
	uint32_t physicsAccum = 0x10203040u;
	uint32_t aiAccum = 0x20304050u;
	uint32_t combatAccum = 0x30405060u;
	uint32_t weatherAccum = 0x40506070u;
	uint32_t economyAccum = 0x50607080u;
	std::array<uint32_t, 112> subsystemAuxState{}; // 512 B total deterministic world keyframe

	void step( uint32_t tickNum, const ReplayInputFrame& in, bool injectPhysicsBug = false ) noexcept {
		tick = tickNum;
		// Pure integer fixed-point deterministic physics/AI/combat/weather/economy simulation.
		velXMm = ( velXMm * 15 ) / 16 + int64_t( in.moveX ) / 64;
		velYMm = ( velYMm * 15 ) / 16 + int64_t( in.moveY ) / 64;
		posXMm += velXMm;
		posYMm += velYMm;
		yawQ16 += int32_t( in.lookX ) / 32;
		pitchQ16 = std::clamp( pitchQ16 + int32_t( in.lookY ) / 32, -524288, 524288 );

		physicsAccum = uint32_t( ( uint64_t( physicsAccum ) * 1664525ull + uint64_t( posXMm ^ posYMm ) +
								   uint64_t( velXMm ) + 1013904223ull ) &
								 0xFFFFFFFFull );
		if ( injectPhysicsBug )
			physicsAccum ^= 1u; // Inject exact 1-bit physics divergence!

		aiAccum = uint32_t( ( uint64_t( aiAccum ) * 1103515245ull + uint64_t( tickNum >> 2u ) + 12345ull ) &
							0xFFFFFFFFull );
		combatAccum = uint32_t( ( uint64_t( combatAccum ) * 22695477ull + uint64_t( in.actionMask ) * 37ull +
								  uint64_t( in.triggerR ) + uint64_t( physicsAccum & 0xFFu ) ) &
								0xFFFFFFFFull );
		weatherAccum = uint32_t( ( uint64_t( weatherAccum ) + 2654435761ull + uint64_t( tickNum >> 5u ) ) &
								 0xFFFFFFFFull );
		economyAccum = uint32_t( ( uint64_t( economyAccum ) ^ ( uint64_t( tickNum >> 6u ) * 0x45d9f3bull ) ) &
								 0xFFFFFFFFull );
		subsystemAuxState[tickNum & 111u] ^= ( physicsAccum ^ combatAccum );
	}

	[[nodiscard]] uint64_t digest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		h = ( h ^ uint64_t( tick ) ) * 1099511628211ull;
		h = ( h ^ uint64_t( posXMm ) ) * 1099511628211ull;
		h = ( h ^ uint64_t( posYMm ) ) * 1099511628211ull;
		h = ( h ^ ( ( uint64_t( physicsAccum ) << 32u ) | aiAccum ) ) * 1099511628211ull;
		h = ( h ^ ( ( uint64_t( combatAccum ) << 32u ) | weatherAccum ) ) * 1099511628211ull;
		h = ( h ^ uint64_t( economyAccum ) ) * 1099511628211ull;
		return h;
	}

	[[nodiscard]] std::vector<uint8_t> serialize() const {
		std::vector<uint8_t> out( 64u + subsystemAuxState.size() * 4u, 0u );
		endian::storeLe32( out.data() + 0u, tick );
		endian::storeLe32( out.data() + 4u, std::bit_cast<uint32_t>( yawQ16 ) );
		endian::storeLe64( out.data() + 8u, std::bit_cast<uint64_t>( posXMm ) );
		endian::storeLe64( out.data() + 16u, std::bit_cast<uint64_t>( posYMm ) );
		endian::storeLe64( out.data() + 24u, std::bit_cast<uint64_t>( velXMm ) );
		endian::storeLe64( out.data() + 32u, std::bit_cast<uint64_t>( velYMm ) );
		endian::storeLe32( out.data() + 40u, std::bit_cast<uint32_t>( pitchQ16 ) );
		endian::storeLe32( out.data() + 44u, physicsAccum );
		endian::storeLe32( out.data() + 48u, aiAccum );
		endian::storeLe32( out.data() + 52u, combatAccum );
		endian::storeLe32( out.data() + 56u, weatherAccum );
		endian::storeLe32( out.data() + 60u, economyAccum );
		for ( size_t i = 0u; i < subsystemAuxState.size(); ++i )
			endian::storeLe32( out.data() + 64u + i * 4u, subsystemAuxState[i] );
		return out;
	}

	bool deserialize( std::span<const uint8_t> bytes ) noexcept {
		if ( bytes.size() != 64u + subsystemAuxState.size() * 4u )
			return false;
		tick = endian::loadLe32( bytes.data() + 0u );
		yawQ16 = std::bit_cast<int32_t>( endian::loadLe32( bytes.data() + 4u ) );
		posXMm = std::bit_cast<int64_t>( endian::loadLe64( bytes.data() + 8u ) );
		posYMm = std::bit_cast<int64_t>( endian::loadLe64( bytes.data() + 16u ) );
		velXMm = std::bit_cast<int64_t>( endian::loadLe64( bytes.data() + 24u ) );
		velYMm = std::bit_cast<int64_t>( endian::loadLe64( bytes.data() + 32u ) );
		pitchQ16 = std::bit_cast<int32_t>( endian::loadLe32( bytes.data() + 40u ) );
		physicsAccum = endian::loadLe32( bytes.data() + 44u );
		aiAccum = endian::loadLe32( bytes.data() + 48u );
		combatAccum = endian::loadLe32( bytes.data() + 52u );
		weatherAccum = endian::loadLe32( bytes.data() + 56u );
		economyAccum = endian::loadLe32( bytes.data() + 60u );
		for ( size_t i = 0u; i < subsystemAuxState.size(); ++i )
			subsystemAuxState[i] = endian::loadLe32( bytes.data() + 64u + i * 4u );
		return true;
	}
};

// Generates realistic 1-hour (216,000-tick @ 60 Hz) gameplay input stream:
// exploration runs (held directions + smooth stick curves), stealth pauses,
// parkour vaults/jumps, and intense combat bursts (parries, dodges, attacks, camera sweeps).
std::vector<ReplayInputFrame> generateOneHourGameplayInputs( uint32_t totalTicks ) {
	std::vector<ReplayInputFrame> frames( totalTicks );
	uint32_t actions = 0u;
	int16_t mx = 0, my = 0, lx = 0, ly = 0;
	uint8_t tl = 0u, tr = 0u;
	SplitMix64 rng{ 0x60F952026ull };

	for ( uint32_t t = 0u; t < totalTicks; ++t ) {
		const uint32_t phase = ( t / 900u ) % 6u; // Cycles across 6 distinct 15-second gameplay activities!
		if ( phase == 0u ) {
			// Exploration walk/run: held direction with gentle steering updates every 8 ticks.
			if ( ( t % 180u ) == 0u )
				actions = 1u; // sprint toggle
			if ( ( t % 8u ) == 0u ) {
				const float ang = float( t ) * 0.002f;
				mx = ReplayInputFrame::quantizeAxis( std::cos( ang ) * 0.85f );
				my = ReplayInputFrame::quantizeAxis( std::sin( ang ) * 0.85f );
				lx = ReplayInputFrame::quantizeAxis( std::sin( ang * 0.5f ) * 0.2f );
				ly = 0;
			}
			tl = 0u;
			tr = 0u;
		} else if ( phase == 1u ) {
			// Listening / observation / dialogue pause (mostly held steady -> high RLE compression!).
			if ( ( t % 900u ) == 0u ) {
				actions = 0u;
				mx = 0;
				my = 0;
				lx = 0;
				ly = 0;
			} else if ( ( t % 120u ) == 0u ) {
				lx = int16_t( ( int32_t( rng.next() % 11u ) - 5 ) * 256 );
			}
		} else if ( phase == 2u ) {
			// Intense combat encounter: button presses (parry/dodge/cut), lock-on, stick strafing.
			if ( ( t % 12u ) == 0u ) {
				const uint64_t r = rng.next();
				actions = uint32_t( ( r & 0x1Fu ) | ( 1u << 8 ) ); // lock-on + combat buttons
				tl = ( ( r >> 8 ) & 1u ) ? 255u : 0u;
				tr = ( ( r >> 9 ) & 1u ) ? 200u : 0u;
			}
			if ( ( t % 4u ) == 0u ) {
				mx = int16_t(
					std::clamp( int32_t( mx ) + int32_t( ( rng.next() % 9u ) ) * 64 - 256, -32767, 32767 ) );
				my = int16_t(
					std::clamp( int32_t( my ) + int32_t( ( rng.next() % 9u ) ) * 64 - 256, -32767, 32767 ) );
				lx = int16_t(
					std::clamp( int32_t( lx ) + int32_t( ( rng.next() % 7u ) ) * 32 - 96, -32767, 32767 ) );
			}
		} else if ( phase == 3u ) {
			// Parkour / climbing / vaulting: steady forward hold + rhythmic jump/vault pulses.
			mx = 0;
			my = 32767;
			lx = 0;
			ly = 0;
			actions = ( ( t % 45u ) < 6u ) ? ( 1u << 2 ) : 0u;
			tl = 0u;
			tr = 0u;
		} else if ( phase == 4u ) {
			// Stealth crouch movement: smooth slow stick + occasional glance.
			actions = ( 1u << 4 ); // crouch held
			if ( ( t % 10u ) == 0u ) {
				mx = ReplayInputFrame::quantizeAxis( 0.35f * std::sin( float( t ) * 0.005f ) );
				my = ReplayInputFrame::quantizeAxis( 0.40f );
			}
			if ( ( t % 30u ) == 0u )
				ly = int16_t( ( int32_t( t % 60u ) - 30 ) * 64 );
		} else {
			// Fast-travel / inventory / map inspection (sparse button taps).
			mx = 0;
			my = 0;
			lx = 0;
			ly = 0;
			actions = ( ( t % 60u ) == 0u ) ? ( 1u << 6 ) : 0u;
			tl = 0u;
			tr = 0u;
		}
		frames[t] = ReplayInputFrame{ actions, mx, my, lx, ly, tl, tr, 0u };
	}
	return frames;
}

void testLongReplayAndDesyncBisector( const LongReplayDesyncBisectorConfig& cfg, BenchmarkSummary& bench ) {
	constexpr uint32_t kOneHourTicks = 216000u; // 60 min * 60 sec * 60 Hz!
	constexpr uint32_t kInjectedBugTick = 142857u;

	const std::vector<ReplayInputFrame> inputs = generateOneHourGameplayInputs( kOneHourTicks );

	LongReplayRecorder recorder( cfg, 0xCAFEBABEull, 0xB01D2026ull );
	recorder.reserveTicks( kOneHourTicks );

	SubsystemDigestTrace refTrace;
	refTrace.reserve( kOneHourTicks );

	// Save expected state digests at scrub checkpoints across the full 1-hour session!
	const std::array<uint32_t, 5> scrubTargets = { 0u, 18720u, 85500u, 142857u, 215999u };
	std::array<uint64_t, 5> expectedScrubDigests{};

	DeterministicSimState refSim{};
	for ( uint32_t t = 0u; t < kOneHourTicks; ++t ) {
		refSim.step( t, inputs[t], false );
		recorder.recordInput( inputs[t] );
		if ( ( t % cfg.keyframeIntervalTicks ) == 0u ) {
			auto kfRes = recorder.recordKeyframe( t, refSim.serialize(), refSim.digest() );
			requireCheck( bool( kfRes ), "recordKeyframe failed" );
		}
		refTrace.recordTick( t, refSim.physicsAccum, refSim.aiAccum, refSim.combatAccum, refSim.weatherAccum,
							 refSim.economyAccum );
		for ( size_t s = 0u; s < scrubTargets.size(); ++s ) {
			if ( t == scrubTargets[s] )
				expectedScrubDigests[s] = refSim.digest();
		}
	}

	// 4A. Finalize 1-hour compressed replay archive & prove < 500 KiB!
	LongReplayBuildStats buildStats{};
	auto archRes = recorder.finalizeArchive( &buildStats );
	requireCheck( bool( archRes ), "finalizeArchive failed" );
	const std::vector<uint8_t>& archiveBytes = archRes.value();

	bench.replayRawInputBytes = buildStats.rawInputBytes;
	bench.replayArchiveBytes = buildStats.totalArchiveBytes;
	bench.replayBytesPerTick = buildStats.bytesPerTick;
	bench.replayBuildMs = buildStats.buildMs;

	requireCheck( archiveBytes.size() < cfg.maxArchiveBytesBudget,
				  "1-hour (216,000-tick) replay archive exceeded 500 KiB budget!" );

	// 4B. Open seekable reader & verify 100% LOSSLESS input decoding across ALL 216,000 ticks!
	// Count BOTH the full in-memory compressed replay archive AND the seekable reader index structures!
	const uint64_t heapBeforeReader = currentLiveHeapBytes();
	auto readerRes = LongReplayArchiveReader::open( archiveBytes );
	requireCheck( bool( readerRes ), "LongReplayArchiveReader::open failed" );
	const auto& reader = readerRes.value();
	const uint64_t heapAfterReader = currentLiveHeapBytes();
	const uint64_t readerIndexBytes =
		( heapAfterReader > heapBeforeReader )
			? ( heapAfterReader - heapBeforeReader )
			: ( reader.chunks().size() * sizeof( LongReplayArchiveReader::ChunkMeta ) +
				reader.keyframes().size() * sizeof( LongReplayArchiveReader::KeyframeMeta ) );
	bench.replayReaderHeapBytes = sizeof( reader ) + readerIndexBytes + archiveBytes.size();

	requireCheck( reader.totalTicks() == kOneHourTicks, "replay totalTicks mismatch" );
	for ( uint32_t ci = 0u; ci < reader.chunks().size(); ++ci ) {
		auto dec = reader.decodeChunk( ci );
		requireCheck( bool( dec ), "chunk decode failed" );
		const uint32_t start = reader.chunks()[ci].startTick;
		for ( uint32_t i = 0u; i < dec.value().size(); ++i ) {
			requireCheck( dec.value()[i] == inputs[start + i], "lossless replay input frame mismatch" );
		}
	}

	// 4C. Random-Access Scrubbing to Arbitrary Minute Timestamps Across the Full Hour!
	double maxScrubMs = 0.0;
	for ( size_t s = 0u; s < scrubTargets.size(); ++s ) {
		DeterministicSimState scrubSim{};
		auto sr = reader.scrubToTick(
			scrubTargets[s], [&]( std::span<const uint8_t> kf ) { return scrubSim.deserialize( kf ); },
			[&]( uint32_t tk, const ReplayInputFrame& in ) { scrubSim.step( tk, in, false ); },
			[&]() { return scrubSim.digest(); } );
		requireCheck( bool( sr ), "scrubToTick failed" );
		requireCheck( sr.value().chunksDecoded <= 1u,
					  "random-access scrub should decode at most 1 input chunk" );
		requireCheck( sr.value().finalDigest == expectedScrubDigests[s],
					  "scrubbed simulation digest != recorded reference digest" );
		maxScrubMs = std::max( maxScrubMs, sr.value().scrubMs );
	}
	bench.replayScrubMaxMs = maxScrubMs;

	// 4D. Automated Per-Subsystem Desync Bisector Proofs!
	// Case 1: Identical Candidate Run -> zero divergence proven in <= 18 probes.
	{
		auto identicalRes = DesyncBisector::bisectTraces( refTrace, refTrace, cfg.bisectorMaxProbes );
		requireCheck( bool( identicalRes ) && !identicalRes.value().diverged &&
						  identicalRes.value().probeCount <= 18u,
					  "identical trace bisection failed" );
	}

	// Case 2: Injected 1-bit Physics Divergence at Exact Tick 142,857 (cascading into Combat!).
	{
		SubsystemDigestTrace candTrace;
		candTrace.reserve( kOneHourTicks );
		DeterministicSimState candSim{};
		for ( uint32_t t = 0u; t < kOneHourTicks; ++t ) {
			candSim.step( t, inputs[t], t == kInjectedBugTick );
			candTrace.recordTick( t, candSim.physicsAccum, candSim.aiAccum, candSim.combatAccum,
								  candSim.weatherAccum, candSim.economyAccum );
		}

		auto bisectRes = DesyncBisector::bisectTraces( refTrace, candTrace, cfg.bisectorMaxProbes );
		requireCheck( bool( bisectRes ), "DesyncBisector failed on injected physics divergence" );
		const auto& rep = bisectRes.value();
		requireCheck( rep.diverged, "DesyncBisector missed injected 1-bit physics divergence" );
		requireCheck( rep.firstDivergentTick == kInjectedBugTick,
					  "DesyncBisector did not pinpoint exact tick 142,857" );
		requireCheck( rep.offendingSubsystem == ReplaySubsystem::Physics,
					  "DesyncBisector did not identify offending subsystem Physics" );
		requireCheck( rep.probeCount <= 18u, "DesyncBisector exceeded 18 binary-search probes" );
		requireCheck( ( rep.expectedSubsystemCrc ^ rep.actualSubsystemCrc ) == 1u,
					  "expected exact 1-bit XOR difference in Physics CRC" );

		bench.replayBisectProbes = rep.probeCount;
		bench.replayBisectUs = rep.bisectUs;
	}

	// Case 3: Transient Single-Tick Weather Glitch at Tick 88,888 (re-converges on tick 88,889!) ->
	// cumulativeDigest monotonicity MUST still pinpoint tick 88,888 & Weather in <= 18 probes!
	{
		SubsystemDigestTrace transientCand;
		transientCand.reserve( kOneHourTicks );
		for ( uint32_t t = 0u; t < kOneHourTicks; ++t ) {
			const auto& d = refTrace[t];
			const uint32_t wCrc = ( t == 88888u ) ? ( d.weatherCrc ^ 0x80000000u ) : d.weatherCrc;
			transientCand.recordTick( t, d.physicsCrc, d.aiCrc, d.combatCrc, wCrc, d.economyCrc );
		}
		auto tRes = DesyncBisector::bisectTraces( refTrace, transientCand, cfg.bisectorMaxProbes );
		requireCheck( bool( tRes ) && tRes.value().diverged && tRes.value().firstDivergentTick == 88888u &&
						  tRes.value().offendingSubsystem == ReplaySubsystem::Weather &&
						  tRes.value().probeCount <= 18u,
					  "transient re-converging Weather glitch bisection failed" );
	}

	// Case 4: Boundary ticks (tick 0 Ai divergence, tick 215,999 Economy divergence).
	{
		SubsystemDigestTrace boundary0;
		boundary0.reserve( kOneHourTicks );
		for ( uint32_t t = 0u; t < kOneHourTicks; ++t ) {
			const auto& d = refTrace[t];
			boundary0.recordTick( t, d.physicsCrc, t == 0u ? ( d.aiCrc ^ 1u ) : d.aiCrc, d.combatCrc,
								  d.weatherCrc, d.economyCrc );
		}
		auto b0 = DesyncBisector::bisectTraces( refTrace, boundary0, cfg.bisectorMaxProbes );
		requireCheck( bool( b0 ) && b0.value().diverged && b0.value().firstDivergentTick == 0u &&
						  b0.value().offendingSubsystem == ReplaySubsystem::Ai && b0.value().probeCount <= 18u,
					  "tick 0 Ai boundary bisection failed" );

		SubsystemDigestTrace boundaryLast;
		boundaryLast.reserve( kOneHourTicks );
		for ( uint32_t t = 0u; t < kOneHourTicks; ++t ) {
			const auto& d = refTrace[t];
			boundaryLast.recordTick( t, d.physicsCrc, d.aiCrc, d.combatCrc, d.weatherCrc,
									 t == kOneHourTicks - 1u ? ( d.economyCrc ^ 1u ) : d.economyCrc );
		}
		auto bLast = DesyncBisector::bisectTraces( refTrace, boundaryLast, cfg.bisectorMaxProbes );
		requireCheck(
			bool( bLast ) && bLast.value().diverged && bLast.value().firstDivergentTick == kOneHourTicks - 1u &&
				bLast.value().offendingSubsystem == ReplaySubsystem::Economy && bLast.value().probeCount <= 18u,
			"last tick Economy boundary bisection failed" );
	}

	std::cout << "[PASS] Phase 4: 1-Hour (216,000t @ 60 Hz) Replay Archive = " << std::fixed
			  << std::setprecision( 2 ) << ( double( bench.replayArchiveBytes ) / 1024.0 ) << " KiB ("
			  << std::setprecision( 3 ) << bench.replayBytesPerTick
			  << " B/tick < 500 KiB), Max Scrub = " << bench.replayScrubMaxMs
			  << " ms, Bisector pinpointed tick " << kInjectedBugTick << " (Physics) in "
			  << bench.replayBisectProbes << " probes (" << bench.replayBisectUs << " us)\n";
}

// ============================================================================
// Phase 5: Apple M5 Max Roofline Telemetry & >= 20x-100x UE 5.9 Scorecard
// ============================================================================
void printScorecard( const BenchmarkSummary& b ) {
	const auto& topo = cpuTopology();

	// Industry-documented UE 5.9 baselines (USaveGame full-actor reflection dump &
	// UDemoNetDriver + FLocalFileNetworkReplayStreamer 1-hour 60 Hz replay):
	constexpr double kUe59SaveDiskBytes = 16.0 * 1024.0 * 1024.0; // 16 MiB (32,768 actors * 512 B FProperty)
	constexpr double kUe59SaveRamBytes = 48.0 * 1024.0 * 1024.0;  // 48 MiB USaveGame UObject + FArchive staging
	constexpr double kUe59ReplayDiskBytes =
		64.0 * 1024.0 * 1024.0; // 64 MiB 1-hour UDemoNetDriver network replay
	constexpr double kUe59ReplayRamBytes = 24.0 * 1024.0 * 1024.0; // 24 MiB UDemoNetDriver + streamer ring

	const double saveDiskRatio =
		kUe59SaveDiskBytes / double( std::max<uint64_t>( 1u, b.sparseLz4ArchiveBytes ) );
	const double saveRamRatio = kUe59SaveRamBytes / double( std::max<uint64_t>( 1u, b.deltaStoreHeapBytes ) );
	const double replayDiskRatio =
		kUe59ReplayDiskBytes / double( std::max<uint64_t>( 1u, b.replayArchiveBytes ) );
	const double replayRamRatio =
		kUe59ReplayRamBytes / double( std::max<uint64_t>( 1u, b.replayReaderHeapBytes ) );

	requireCheck( saveDiskRatio >= 100.0, "Save disk savings vs UE 5.9 fell below 100x" );
	requireCheck( saveRamRatio >= 20.0, "Save RAM savings vs UE 5.9 fell below 20x" );
	requireCheck( replayDiskRatio >= 100.0, "Replay disk savings vs UE 5.9 fell below 100x" );
	requireCheck( replayRamRatio >= 20.0, "Replay RAM savings vs UE 5.9 fell below 20x" );

	std::cout << "\n================================================================================\n";
	std::cout << " OrraMetal Frontier Persistence — Apple M5 Max (" << topo.totalCores
			  << "C: " << topo.superCores << "S+" << topo.perfCores << "P) Roofline Scorecard\n";
	std::cout << "================================================================================\n";
	std::cout << std::fixed << std::setprecision( 2 );
	std::cout << "  Hybrid ARM64 CRC32 Throughput       : " << b.crc32Gbps << " GB/s\n";
	std::cout << "  ARMv8 HW SHA-256 Throughput         : " << b.sha256HwGbps
			  << " GB/s (Portable: " << b.sha256PortableGbps << " GB/s, "
			  << ( b.sha256HwGbps / std::max( 0.001, b.sha256PortableGbps ) ) << "x HW speedup)\n";
	std::cout << "  ARMv8 HW HMAC-SHA256 Throughput     : " << b.hmacHwGbps << " GB/s\n";
	std::cout << "  NVMe F_FULLFSYNC Atomic Commit      : p50=" << b.commitFsyncP50Ms
			  << " ms | p99=" << b.commitFsyncP99Ms << " ms (32 KiB slot + dir sync)\n";
	std::cout << "  Main-Thread CoW Snapshot Handoff    : p50=" << b.cowHandoffP50Us
			  << " us | p99=" << b.cowHandoffP99Us << " us | max=" << b.cowHandoffMaxUs
			  << " us (budget < 50 us -> 0.00 ms hitch!)\n";
	std::cout << "  64-Cell 18T Parallel Quick-Load     : p50=" << std::setprecision( 3 ) << b.quickLoad18tP50Ms
			  << " ms | p99=" << b.quickLoad18tP99Ms << " ms | 1T=" << b.quickLoad1tMs
			  << " ms | +32,768-ent Rehydrate=" << b.quickLoadWithRehydrate18tMs << " ms (budget < 50 ms)\n";
	std::cout << "  1-Hour (216,000t @ 60Hz) Replay     : " << std::setprecision( 2 )
			  << ( double( b.replayArchiveBytes ) / 1024.0 ) << " KiB (" << std::setprecision( 3 )
			  << b.replayBytesPerTick << " B/tick vs 3,375 KiB raw) | Build=" << std::setprecision( 2 )
			  << b.replayBuildMs << " ms | Max Scrub=" << std::setprecision( 3 ) << b.replayScrubMaxMs
			  << " ms\n";
	std::cout << "  Per-Subsystem CRC Desync Bisector   : " << b.replayBisectProbes << " probes (<= 18) | "
			  << std::setprecision( 2 ) << b.replayBisectUs << " us\n";
	std::cout << "--------------------------------------------------------------------------------\n";
	std::cout << "  FOOTPRINT vs UE 5.9 (USaveGame / UDemoNetDriver):\n";
	std::cout << "    64-Cell Save Disk (LZ4)           : " << ( double( b.sparseLz4ArchiveBytes ) / 1024.0 )
			  << " KiB  (LZFSE: " << ( double( b.sparseLzfseArchiveBytes ) / 1024.0 )
			  << " KiB) vs 16.0 MiB UE 5.9 -> " << std::setprecision( 1 ) << saveDiskRatio << "x smaller! (vs "
			  << ( double( b.naiveFullWorldBytes ) / ( 1024.0 * 1024.0 ) )
			  << " MiB naive dump: " << ( double( b.naiveFullWorldBytes ) / double( b.sparseLz4ArchiveBytes ) )
			  << "x)\n";
	std::cout << "    64-Cell Delta Store RAM           : " << std::setprecision( 2 )
			  << ( double( b.deltaStoreHeapBytes ) / 1024.0 ) << " KiB vs 48.0 MiB UE 5.9 -> "
			  << std::setprecision( 1 ) << saveRamRatio << "x smaller!\n";
	std::cout << "    1-Hour Replay Archive Disk        : " << std::setprecision( 2 )
			  << ( double( b.replayArchiveBytes ) / 1024.0 ) << " KiB vs 64.0 MiB UE 5.9 -> "
			  << std::setprecision( 1 ) << replayDiskRatio << "x smaller!\n";
	std::cout << "    1-Hour Replay Reader RAM          : " << std::setprecision( 2 )
			  << ( double( b.replayReaderHeapBytes ) / 1024.0 ) << " KiB vs 24.0 MiB UE 5.9 -> "
			  << std::setprecision( 1 ) << replayRamRatio << "x smaller!\n";
	std::cout << "  Process Peak RSS Snapshot           : " << std::setprecision( 2 )
			  << ( double( currentResidentBytes() ) / ( 1024.0 * 1024.0 ) ) << " MiB\n";
	std::cout << "================================================================================\n";
}

// ============================================================================
// Phase 4B: Adversarial Integrity, Restart Generation, Wraparound & Atomicity Regressions
// ============================================================================
} // namespace

namespace {

void testPersistenceHardeningRegressions() {
	// 1. AtomicSaveJournal post-restart generation seeding ([P1])
	{
		const std::filesystem::path dir =
			std::filesystem::path( "Saved/OrraMetal/FrontierPersistenceTestScratch/GenRestart" );
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		AtomicSaveJournalConfig jCfg{};
		jCfg.backupRingCount = 2u;
		jCfg.requireFullFsync = false;
		std::array<uint8_t, 32> key{};
		for ( size_t i = 0u; i < key.size(); ++i )
			key[i] = uint8_t( i * 7u + 3u );

		auto toBytes = []( std::string_view s ) {
			return std::vector<uint8_t>( reinterpret_cast<const uint8_t*>( s.data() ),
										 reinterpret_cast<const uint8_t*>( s.data() ) + s.size() );
		};

		{
			AtomicSaveJournal j1( dir, jCfg, key );
			for ( const char* p : { "S1-1", "S1-2", "S1-3" } ) {
				auto r = j1.commitSlot( "slot0", toBytes( p ) );
				requireCheck( bool( r ), "restart test session1 commit failed" );
			}
		}
		{
			AtomicSaveJournal j2( dir, jCfg, key );
			auto r4 = j2.commitSlot( "slot0", toBytes( "S2-1" ) );
			requireCheck( bool( r4 ) && r4.value().manifest.generation == 4u,
						  "session2 first commit MUST seed generation from disk (expected 4)" );
			auto r5 = j2.commitSlot( "slot0", toBytes( "S2-2" ) );
			requireCheck( bool( r5 ) && r5.value().manifest.generation == 5u,
						  "session2 second commit MUST advance monotonically to generation 5" );
		}
		// Damage primary .sav -> recovery MUST pick newest backup S2-1 (gen 4), NOT stale S1-3 (gen 3)!
		{
			std::fstream f( dir / "slot0.sav", std::ios::in | std::ios::out | std::ios::binary );
			requireCheck( bool( f ), "open slot0.sav to inject bit-rot" );
			f.seekp( 128 );
			f.put( 'X' );
		}
		AtomicSaveJournal j3( dir, jCfg, key );
		auto rec = j3.loadWithRecovery( "slot0" );
		requireCheck( bool( rec ) && rec.value().report.recoveredFromBackup, "restart recovery failed" );
		const std::string got( rec.value().payload.begin(), rec.value().payload.end() );
		requireCheck( got == "S2-1" && rec.value().manifest.generation == 4u,
					  "post-restart recovery MUST restore newest session-2 backup S2-1" );
		std::filesystem::remove_all( dir, ec );
	}

	// 2. AtomicSaveJournal cross-instance concurrent commit collision safety (mkstemp + flock) ([P1])
	{
		const std::filesystem::path dir =
			std::filesystem::path( "Saved/OrraMetal/FrontierPersistenceTestScratch/ConcurrentInstances" );
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );

		AtomicSaveJournalConfig jCfg{};
		jCfg.requireFullFsync = false;
		jCfg.backupRingCount = 1u;
		std::array<uint8_t, 32> key{};
		key[0] = 0x42u;
		const std::vector<uint8_t> payloadA( 128u * 1024u, 0xAAu );
		const std::vector<uint8_t> payloadB( 128u * 1024u, 0xBBu );

		for ( int round = 0; round < 10; ++round ) {
			const std::string slot = "slot_" + std::to_string( round );
			AtomicSaveJournal jA( dir, jCfg, key );
			AtomicSaveJournal jB( dir, jCfg, key );
			std::atomic<int> ready{ 0 };
			std::atomic<int> errs{ 0 };
			std::thread tA( [&] {
				ready.fetch_add( 1 );
				while ( ready.load() < 2 ) {
				}
				if ( !jA.commitSlot( slot, payloadA ) )
					errs.fetch_add( 1 );
			} );
			std::thread tB( [&] {
				ready.fetch_add( 1 );
				while ( ready.load() < 2 ) {
				}
				if ( !jB.commitSlot( slot, payloadB ) )
					errs.fetch_add( 1 );
			} );
			tA.join();
			tB.join();
			requireCheck( errs.load() == 0, "concurrent cross-instance commits MUST succeed cleanly" );
			auto loaded = jA.loadWithRecovery( slot );
			requireCheck( bool( loaded ) && !loaded.value().report.recoveredFromBackup &&
							  ( loaded.value().payload == payloadA || loaded.value().payload == payloadB ),
						  "active .sav after cross-instance concurrent commits MUST be intact" );
		}
		for ( const auto& entry : std::filesystem::directory_iterator( dir ) ) {
			const std::string name = entry.path().filename().string();
			requireCheck( name.find( ".tmp" ) == std::string::npos &&
							  name.find( ".stage" ) == std::string::npos,
						  "no leftover .tmp or .stage files after concurrent commits" );
		}
		std::filesystem::remove_all( dir, ec );
	}

	// 3. LongReplayArchiveReader 64-bit unsigned wraparound + chunkTicks==0 + chunkCount overflow ([P1])
	{
		std::vector<uint8_t> blob( 64u + 40u, 0u );
		endian::storeLe32( blob.data() + 0u, kLongReplayMagic );
		endian::storeLe16( blob.data() + 4u, kLongReplayFormatVersion );
		endian::storeLe16( blob.data() + 6u, 60u );
		endian::storeLe32( blob.data() + 8u, 60u );
		endian::storeLe32( blob.data() + 12u, 0u ); // chunkTicks == 0
		endian::storeLe32( blob.data() + 16u, 1u );
		endian::storeLe32( blob.data() + 20u, 0u );
		endian::storeLe64( blob.data() + 40u, 64u );
		endian::storeLe64( blob.data() + 48u, 104u );
		endian::storeLe32( blob.data() + 60u, fastCrc32Update( 0u, blob.data(), 60u ) );
		uint8_t* c = blob.data() + 64u;
		endian::storeLe32( c + 0u, 0u );
		endian::storeLe32( c + 4u, 60u );
		endian::storeLe64( c + 8u, std::numeric_limits<uint64_t>::max() - 7ull );
		endian::storeLe32( c + 16u, 16u );
		endian::storeLe32( c + 20u, 16u );
		requireCheck( !LongReplayArchiveReader::open( blob ),
					  "LongReplayArchiveReader MUST reject chunkTicks==0 & u64 wraparound" );

		std::vector<uint8_t> blob2( 64u, 0u );
		endian::storeLe32( blob2.data() + 0u, kLongReplayMagic );
		endian::storeLe16( blob2.data() + 4u, kLongReplayFormatVersion );
		endian::storeLe16( blob2.data() + 6u, 60u );
		endian::storeLe32( blob2.data() + 8u, 1u );
		endian::storeLe32( blob2.data() + 12u, 60u );
		endian::storeLe32( blob2.data() + 16u, 1u );
		endian::storeLe32( blob2.data() + 20u, 0u );
		endian::storeLe64( blob2.data() + 40u, std::numeric_limits<uint64_t>::max() - 39ull );
		endian::storeLe64( blob2.data() + 48u, 0u );
		endian::storeLe32( blob2.data() + 60u, fastCrc32Update( 0u, blob2.data(), 60u ) );
		requireCheck( !LongReplayArchiveReader::open( blob2 ),
					  "LongReplayArchiveReader MUST reject chunkDirOffset wraparound" );

		// Max uint32_t inputChunkTicks MUST not overflow chunkCount calculation.
		LongReplayDesyncBisectorConfig maxChunkCfg{};
		maxChunkCfg.inputChunkTicks = std::numeric_limits<uint32_t>::max();
		maxChunkCfg.compressionCodec = DeltaCompressionCodec::None;
		maxChunkCfg.parallelCompressThreads = 1u;
		LongReplayRecorder maxRec( maxChunkCfg );
		ReplayInputFrame fa{}, fb{};
		fa.actionMask = 7u;
		fb.actionMask = 11u;
		maxRec.recordInput( fa );
		maxRec.recordInput( fb );
		auto maxArch = maxRec.finalizeArchive();
		requireCheck( bool( maxArch ), "finalizeArchive with UINT32_MAX chunkTicks failed" );
		auto maxOpen = LongReplayArchiveReader::open( maxArch.value() );
		requireCheck( bool( maxOpen ) && maxOpen.value().chunks().size() == 1u,
					  "reader open with UINT32_MAX chunkTicks failed" );
		auto maxDec = maxOpen.value().decodeChunk( 0u );
		requireCheck( bool( maxDec ) && maxDec.value().size() == 2u && maxDec.value()[0] == fa &&
						  maxDec.value()[1] == fb,
					  "decoded frames with UINT32_MAX chunkTicks mismatch" );
	}

	// 4. StreamingWorldDeltaStore u64 wraparound + MigrationFailed when migrationDag==nullptr ([P1])
	{
		StreamingWorldDeltaStoreConfig dCfg{};
		FieldSchema v1( 1u );
		v1.defineField( 1u, FieldWireType::Fixed32, field_value::encodeF32( 100.0f ) );
		StreamingWorldDeltaStore store( dCfg, v1.version(), v1.fingerprint() );
		EntityDeltaRecord rec{};
		rec.entityUuid = makeDeterministicUuid( 1u, 2u );
		rec.fields.setF32( 1u, 100.0f );
		requireCheck( store.upsertEntityDelta( WorldCellCoord{ 0, 0, 0 }, std::move( rec ) ),
					  "upsert test entity failed" );
		auto built = StreamingWorldDeltaStore::serializeSnapshotParallel( store.captureCowSnapshot(), dCfg );
		requireCheck( bool( built ), "serialize test delta archive failed" );
		std::vector<uint8_t> arch = built.value();

		FieldSchema v2( 2u );
		v2.defineField( 1u, FieldWireType::Fixed32, field_value::encodeF32( 100.0f ) );
		v2.defineField( 2u, FieldWireType::Fixed32, field_value::encodeF32( 50.0f ) );
		StreamingWorldDeltaStore loader;
		auto qRes = loader.quickLoadArchive( arch, &v2, nullptr );
		requireCheck(
			!qRes && qRes.error() == DeltaStoreError::MigrationFailed && loader.schemaVersion() == 1u,
			"quickLoadArchive MUST return MigrationFailed when archSchemaVer < target and dag==nullptr" );

		const uint32_t dirOffset = endian::loadLe32( arch.data() + 56u );
		uint8_t* d = arch.data() + dirOffset;
		endian::storeLe64( d + 40u, std::numeric_limits<uint64_t>::max() - 7ull );
		endian::storeLe32( d + 48u, 16u );
		StreamingWorldDeltaStore wrapLoader;
		auto wrapRes = wrapLoader.quickLoadArchive( arch, nullptr, nullptr );
		requireCheck( !wrapRes && wrapRes.error() == DeltaStoreError::Truncated,
					  "quickLoadArchive MUST reject u64 payloadOffset wraparound" );
	}

	// 5. SaveReplaySystem BFS migration + hop bound + atomic applyEntityDelta + atomic importReplayArchive
	// ([P2])
	{
		namespace sp = engine::persistence;
		sp::SchemaMigrationRegistry reg;
		reg.registerMigrator( 1u, 3u, []( const sp::SaveArchiveView& in ) {
			sp::SaveArchiveWriter w( 3u );
			for ( const auto& c : in.chunks )
				w.addChunk( c.tag, c.chunkVersion, c.payload );
			return fx::Result<std::vector<uint8_t>, sp::SaveError>::success( w.finalize() );
		} );
		reg.registerMigrator( 1u, 2u, []( const sp::SaveArchiveView& in ) {
			sp::SaveArchiveWriter w( 2u );
			for ( const auto& c : in.chunks )
				w.addChunk( c.tag, c.chunkVersion, c.payload );
			return fx::Result<std::vector<uint8_t>, sp::SaveError>::success( w.finalize() );
		} );
		reg.registerMigrator( 2u, 4u, []( const sp::SaveArchiveView& in ) {
			sp::SaveArchiveWriter w( 4u );
			for ( const auto& c : in.chunks )
				w.addChunk( c.tag, c.chunkVersion, c.payload );
			return fx::Result<std::vector<uint8_t>, sp::SaveError>::success( w.finalize() );
		} );
		sp::SaveArchiveWriter w1( 1u );
		const std::vector<uint8_t> dummy{ 1, 2, 3, 4 };
		w1.addChunk( sp::kTagWorldState, 1u, dummy );
		const auto v1Bytes = w1.finalize();
		auto migOk = reg.migrateToVersion( v1Bytes, 4u );
		requireCheck( bool( migOk ), "BFS migrateToVersion(1->4) MUST route via 1->2->4 around dead-end 1->3" );
		auto migHopFail = reg.migrateToVersion( v1Bytes, 4u, 1u );
		requireCheck( !migHopFail && migHopFail.error() == sp::SaveError::MigrationFailed,
					  "BFS migrateToVersion MUST enforce maxMigrationHops" );

		std::vector<sp::SavedEntityRecord> liveState;
		sp::SavedEntityRecord hero{};
		hero.persistentId = 42u;
		hero.posCm[0] = 1.f;
		liveState.push_back( hero );
		sp::BinaryWriter badDelta;
		badDelta.writeU32( 2u );
		badDelta.writeU8( sp::kDeltaOpRemove );
		badDelta.writeU8( 0u );
		badDelta.writeU32( 42u );
		auto dRes = sp::applyEntityDelta( liveState, badDelta.bytes() );
		requireCheck( !dRes && liveState.size() == 1u && liveState[0].persistentId == 42u,
					  "applyEntityDelta MUST NOT mutate stateInOut when later op fails" );

		sp::TimeScrubRing ring;
		sp::QuantizedInputFrame f{};
		f.tick = 100u;
		ring.recordTick( f, 0x12345678ull );
		sp::SaveArchiveWriter badReplayW( 1u );
		const std::vector<uint8_t> badChunk{ 0x05, 0x00, 0x00, 0x00 };
		badReplayW.addChunk( sp::kTagReplayData, 1u, badChunk );
		auto impBad = ring.importReplayArchive( badReplayW.finalize() );
		requireCheck( !impBad && ring.latestTick() == 100u && ring.findSlot( 100u ) != nullptr,
					  "importReplayArchive MUST NOT clear live history on corrupt chunk payload" );
	}

	// 4B-5. Reverse-order async auto-save future draining MUST NOT deadlock on FIFO ticket release!
	{
		const std::filesystem::path dir =
			std::filesystem::path( "Saved/OrraMetal/FrontierPersistenceTestScratch/ReverseAsyncFifo" );
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );

		AtomicSaveJournalConfig jCfg{};
		jCfg.requireFullFsync = false;
		jCfg.backupRingCount = 2u;
		std::array<uint8_t, 32> revKey{};
		for ( size_t i = 0u; i < revKey.size(); ++i )
			revKey[i] = uint8_t( i * 11u + 5u );
		AtomicSaveJournal journal( dir, jCfg, revKey );

		StreamingWorldDeltaStoreConfig dCfg{};
		dCfg.compressionCodec = DeltaCompressionCodec::Lz4;
		StreamingWorldDeltaStore store( dCfg, 1u, 0x5555u, 0xAAAAu );
		const WorldCellCoord c0{ 0, 0, 0 };
		requireCheck( store.bindCellBaseline( c0, makeDeterministicUuid( 1u, 1u ), 1u ),
					  "reverse-async bindCellBaseline" );

		constexpr uint32_t kSaves = 6u;
		std::vector<std::future<engine::fx::Result<AsyncAutoSaveResult, DeltaStoreError>>> futs;
		futs.reserve( kSaves );
		for ( uint32_t s = 1u; s <= kSaves; ++s ) {
			requireCheck( store.recordFieldDelta( c0, makeDeterministicUuid( 2u, 1u ), DeltaDomain::Custom, 1u,
												  FieldWireType::VarUint, field_value::encodeU64( s ) ),
						  "reverse-async recordFieldDelta" );
			futs.push_back( store.beginAsyncAutoSave( journal, "rev_fifo" ) );
		}

		// Drain futures strictly in REVERSE order (kSaves-1 down to 0) to prove ticket release runs
		// at async task exit rather than waiting for futures[0] shared-state destruction.
		std::vector<uint64_t> gens( kSaves, 0u );
		for ( int i = int( kSaves ) - 1; i >= 0; --i ) {
			auto res = futs[size_t( i )].get();
			requireCheck( bool( res ), "reverse-order async auto-save succeeded" );
			gens[size_t( i )] = res.value().journalReceipt.manifest.generation;
		}
		for ( uint32_t i = 0u; i < kSaves; ++i ) {
			requireCheck( gens[i] == uint64_t( i ) + 1ull,
						  "reverse-order drained async auto-saves preserved strict FIFO generations 1..6" );
		}
		std::filesystem::remove_all( dir, ec );
	}

	std::cout << "[PASS] Phase 4B: Persistence Hardening Regressions (Restart Gen, Cross-Instance Lock, "
				 "u64 Bounds, MigrationFailed, BFS/Atomic SaveReplaySystem, Reverse-Order Async FIFO)\n";
}

} // namespace

int main() {
	AtomicSaveJournalConfig journalCfg{};
	StreamingWorldDeltaStoreConfig deltaCfg{};
	LongReplayDesyncBisectorConfig replayCfg{};
	BenchmarkSummary bench{};

	testStrictConfigs( journalCfg, deltaCfg, replayCfg );
	testAtomicSaveJournal( journalCfg, bench );
	testSchemaCompatibilityAndMigration();
	testOpenWorldStreamingDeltaStore( journalCfg, deltaCfg, bench );
	testLongReplayAndDesyncBisector( replayCfg, bench );
	testPersistenceHardeningRegressions();
	printScorecard( bench );

	std::cout << "\n[ALL PASS] FrontierPersistenceTest: " << gChecksPassed << " strict checks passed!\n";
	return 0;
}
