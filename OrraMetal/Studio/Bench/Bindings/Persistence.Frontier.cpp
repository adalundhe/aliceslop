// Persistence: what is still there after the power has gone.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <numeric>

using namespace engine::persistence::frontier;
namespace fx = engine::fx;

namespace {

// Saves made one after another into one slot.
struct Saves {
	uint32_t commits = 3, payloadBytes = 4096;
	uint64_t worldSeed = 1;
};

// One byte of the newest file, turned over as a failing disk might: the header is its first 128.
struct Damage {
	int32_t damagedByte = 200;
};

// A journal with its saves in it. Its key is the engine test's way of telling a save of its own.
struct Journal {
	AtomicSaveJournal journal;
	fx::Result<CommitReceipt, JournalError> newest = fx::Result<CommitReceipt, JournalError>::failure( JournalError::Ok );

	Journal( const std::filesystem::path& folder, const AtomicSaveJournalConfig& config )
		: journal( folder, config, std::array<uint8_t, 4>{ 'o', 'r', 'r', 'a' } ) {}
};

// One file the journal looked at.
struct Looked {
	SlotOrigin origin{};
	uint32_t backupIndex = 0;
	JournalError error{};
	uint64_t observedGeneration = 0, fileBytes = 0;
};

// What came back, without the paths and the times, which are another on every run.
struct Recovered {
	uint64_t generation = 0, payloadBytes = 0;
	SlotOrigin loadedFrom{};
	uint32_t backupIndex = 0;
	bool recoveredFromBackup = false;
	JournalError primaryError{};
	uint64_t totalDiskBytes = 0;
	uint32_t fsyncCount = 0;
	Sha256Digest payloadSha256{};
	std::vector<Looked> diagnostics;
};

const orra::bench::Bound persistence{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Persistence/Frontier/AtomicSaveJournal.hpp", "Save recovery from a damaged file" )
		.config<AtomicSaveJournalConfig>()
		.input<Saves>()
		.input<Damage>()
		.limit( "commits", 1, 6 )
		.limit( "payloadBytes", 1, 1 << 20 )
		.limit( "damagedByte", -1, 1 << 20 )
		.make( []( const AtomicSaveJournalConfig& config, const Saves& in, orra::bench::Scratch& scratch ) {
			auto made = std::make_unique<Journal>( scratch.folder() / std::to_string( in.worldSeed ), config );
			std::vector<uint8_t> payload( in.payloadBytes );
			for ( uint32_t i = 0; i < in.commits; ++i ) {
				std::iota( payload.begin(), payload.end(), uint8_t( i ) );
				// The time is given, so that the file is the same on every run.
				CommitMetadata about;
				about.worldSeed = in.worldSeed;
				about.timestampNs = 1'000'000'000ull * ( i + 1 );
				made->newest = made->journal.commitSlot( "slot", payload, about );
				if ( !made->newest )
					break;
			}
			return made;
		} )
		.answer( []( const Journal& made, const Damage& in ) -> fx::Result<Recovered, JournalError> {
			using Answer = fx::Result<Recovered, JournalError>;
			if ( !made.newest )
				return Answer::failure( made.newest.error() );
			const CommitReceipt& receipt = made.newest.value();
			const auto turn = [&] {
				std::fstream file( receipt.activePath, std::ios::in | std::ios::out | std::ios::binary );
				file.seekg( in.damagedByte );
				const char was = char( file.get() );
				file.seekp( in.damagedByte );
				file.put( char( ~was ) );
			};
			const bool damaged = in.damagedByte >= 0 && uint64_t( in.damagedByte ) < receipt.totalDiskBytes;
			if ( damaged )
				turn();
			const auto loaded = made.journal.loadWithRecovery( "slot" );
			if ( damaged )
				turn();
			if ( !loaded )
				return Answer::failure( loaded.error() );
			const RecoveredSave& save = loaded.value();
			Recovered out{ save.manifest.generation, save.payload.size(), save.report.loadedFrom, save.report.backupIndex,
						   save.report.recoveredFromBackup, save.report.primaryError, receipt.totalDiskBytes,
						   receipt.fsyncCount, save.manifest.payloadSha256, {} };
			for ( const SlotDiagnostic& each : save.report.diagnostics )
				out.diagnostics.push_back( { each.origin, each.backupIndex, each.error, each.observedGeneration, each.fileBytes } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "damagedByte", 0, 159 );
} };

} // namespace
