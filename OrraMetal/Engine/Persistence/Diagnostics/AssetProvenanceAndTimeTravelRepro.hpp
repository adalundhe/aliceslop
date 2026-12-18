#pragma once
#ifndef ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_HPP_INCLUDED
#define ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_HPP_INCLUDED

// ============================================================================
// OrraMetal DX Pillars #10 & #11 — Pure C++20 Implementation
//   1. AssetProvenanceLedger:
//      - 5-stage asset pipeline auditor across all 9 channel kinds
//      - Detects OmittedAtExport, ExportedButUnused, ImportedButUnbound,
//        and OverriddenDownstream with full provenance chains
//      - Built-in runOmissionCanarySelfTest()
//      - Human diagnostic report & strict RFC 8259 --format=json defect export
//   2. TimeTravelReproCapsule & TimeTravelScrubber:
//      - .orrarepro v1 binary container with 96-byte fixed ABI header,
//        IEEE-802.3 CRC32 header checksum, and FIPS 180-4 SHA-256 payload digest
//        (reusing engine::persistence::frontier::Sha256)
//      - Atomic disk write / verified read with 1-bit tamper & truncation checks
//      - Instant forward/backward frame scrubbing + deterministic replay
//        verification + OrraDagBisectEngine JSON descriptor export
//
// Zero __OBJC__ dependencies. Engine-only: zero project-specific dependencies.
// ============================================================================

#include "Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.h"
#include "Engine/Persistence/Frontier/AtomicFile.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace engine::persistence::diagnostics {

// ============================================================================
// Deterministic Hash, IEEE-802.3 CRC32, JSON Formatting & Binary Wire Helpers
// ============================================================================

namespace detail {

[[nodiscard]] constexpr std::array<uint32_t, 256> makeIeeeCrc32Table() noexcept {
	std::array<uint32_t, 256> tbl{};
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		uint32_t c = i;
		for ( uint32_t bit = 0u; bit < 8u; ++bit ) {
			c = ( ( c & 1u ) != 0u ) ? ( 0xEDB88320u ^ ( c >> 1u ) ) : ( c >> 1u );
		}
		tbl[i] = c;
	}
	return tbl;
}

[[nodiscard]] inline uint32_t crc32Compute( std::span<const uint8_t> data ) noexcept {
	static constexpr std::array<uint32_t, 256> kTable = makeIeeeCrc32Table();
	uint32_t crc = 0xFFFFFFFFu;
	for ( const uint8_t b : data ) {
		crc = kTable[( crc ^ static_cast<uint32_t>( b ) ) & 0xFFu] ^ ( crc >> 8u );
	}
	return ~crc;
}

[[nodiscard]] inline std::string hexU64( uint64_t value ) {
	char buf[32]{};
	std::snprintf( buf, sizeof( buf ), "0x%016llx", static_cast<unsigned long long>( value ) );
	return std::string( buf );
}

[[nodiscard]] inline std::string hexSha256( const Sha256Digest& digest ) {
	static constexpr char kHexDigits[] = "0123456789abcdef";
	std::string out;
	out.resize( 64u );
	for ( size_t i = 0u; i < 32u; ++i ) {
		out[i * 2u] = kHexDigits[( digest[i] >> 4u ) & 0x0Fu];
		out[i * 2u + 1u] = kHexDigits[digest[i] & 0x0Fu];
	}
	return out;
}

[[nodiscard]] inline std::string escapeJsonString( std::string_view src ) {
	std::string out;
	out.reserve( src.size() + 8u );
	for ( const char ch : src ) {
		const unsigned char uch = static_cast<unsigned char>( ch );
		switch ( uch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( uch < 0x20u ) {
					char esc[8]{};
					std::snprintf( esc, sizeof( esc ), "\\u%04x", static_cast<unsigned int>( uch ) );
					out.append( esc );
				} else {
					out.push_back( static_cast<char>( uch ) );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string formatJsonDouble( double value ) {
	if ( !std::isfinite( value ) || value == 0.0 ) {
		return "0.0";
	}
	char buf[64]{};
	std::snprintf( buf, sizeof( buf ), "%.9g", value );
	std::string out( buf );
	if ( out.find( '.' ) == std::string::npos && out.find( 'e' ) == std::string::npos &&
		 out.find( 'E' ) == std::string::npos ) {
		out.append( ".0" );
	}
	return out;
}

inline void writeLeU16( uint8_t* dst, uint16_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
}

inline void writeLeU32( uint8_t* dst, uint32_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	dst[2] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	dst[3] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
}

inline void writeLeU64( uint8_t* dst, uint64_t v ) noexcept {
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		dst[i] = static_cast<uint8_t>( ( v >> ( i * 8u ) ) & 0xFFu );
	}
}

[[nodiscard]] inline uint16_t readLeU16( const uint8_t* src ) noexcept {
	return static_cast<uint16_t>( static_cast<uint16_t>( src[0] ) |
								  ( static_cast<uint16_t>( src[1] ) << 8u ) );
}

[[nodiscard]] inline uint32_t readLeU32( const uint8_t* src ) noexcept {
	return static_cast<uint32_t>( src[0] ) | ( static_cast<uint32_t>( src[1] ) << 8u ) |
		   ( static_cast<uint32_t>( src[2] ) << 16u ) | ( static_cast<uint32_t>( src[3] ) << 24u );
}

[[nodiscard]] inline uint64_t readLeU64( const uint8_t* src ) noexcept {
	uint64_t v = 0ull;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		v |= static_cast<uint64_t>( src[i] ) << ( i * 8u );
	}
	return v;
}

[[nodiscard]] inline std::array<uint8_t, kReproCapsuleHeaderBytes>
encodeCapsuleHeader( const OrraReproCapsuleHeader& hdr ) noexcept {
	std::array<uint8_t, kReproCapsuleHeaderBytes> raw{};
	writeLeU32( raw.data() + 0u, hdr.magic );
	writeLeU32( raw.data() + 4u, hdr.version );
	writeLeU32( raw.data() + 8u, hdr.flags );
	writeLeU32( raw.data() + 12u, hdr.headerCrc32 );
	writeLeU64( raw.data() + 16u, hdr.rngSeed );
	writeLeU64( raw.data() + 24u, hdr.fixedDtNs );
	writeLeU64( raw.data() + 32u, hdr.payloadBytes );
	writeLeU32( raw.data() + 40u, hdr.frameCount );
	writeLeU32( raw.data() + 44u, hdr.inputEventCount );
	writeLeU32( raw.data() + 48u, hdr.breadcrumbCount );
	writeLeU32( raw.data() + 52u, hdr.gpuDiagEventCount );
	writeLeU32( raw.data() + 56u, hdr.perfettoSpanCount );
	writeLeU32( raw.data() + 60u, hdr.reserved0 );
	std::memcpy( raw.data() + 64u, hdr.payloadSha256.data(), 32u );
	return raw;
}

[[nodiscard]] inline OrraReproCapsuleHeader
decodeCapsuleHeader( std::span<const uint8_t> raw ) noexcept {
	OrraReproCapsuleHeader hdr{};
	hdr.magic = readLeU32( raw.data() + 0u );
	hdr.version = readLeU32( raw.data() + 4u );
	hdr.flags = readLeU32( raw.data() + 8u );
	hdr.headerCrc32 = readLeU32( raw.data() + 12u );
	hdr.rngSeed = readLeU64( raw.data() + 16u );
	hdr.fixedDtNs = readLeU64( raw.data() + 24u );
	hdr.payloadBytes = readLeU64( raw.data() + 32u );
	hdr.frameCount = readLeU32( raw.data() + 40u );
	hdr.inputEventCount = readLeU32( raw.data() + 44u );
	hdr.breadcrumbCount = readLeU32( raw.data() + 48u );
	hdr.gpuDiagEventCount = readLeU32( raw.data() + 52u );
	hdr.perfettoSpanCount = readLeU32( raw.data() + 56u );
	hdr.reserved0 = readLeU32( raw.data() + 60u );
	std::memcpy( hdr.payloadSha256.data(), raw.data() + 64u, 32u );
	return hdr;
}

[[nodiscard]] inline uint32_t computeHeaderCrc32( OrraReproCapsuleHeader hdr ) noexcept {
	hdr.headerCrc32 = 0u;
	const auto encoded = encodeCapsuleHeader( hdr );
	return crc32Compute( encoded );
}

class ReproBinaryWriter {
	std::vector<uint8_t> buf_{};

public:
	void reserve( size_t bytes ) { buf_.reserve( bytes ); }
	[[nodiscard]] size_t size() const noexcept { return buf_.size(); }
	[[nodiscard]] std::span<const uint8_t> span() const noexcept { return buf_; }
	[[nodiscard]] const std::vector<uint8_t>& bytes() const noexcept { return buf_; }
	[[nodiscard]] std::vector<uint8_t> takeBytes() noexcept { return std::move( buf_ ); }

	void writeU8( uint8_t v ) { buf_.push_back( v ); }

	void writeU16( uint16_t v ) {
		uint8_t b[2]{};
		writeLeU16( b, v );
		buf_.insert( buf_.end(), b, b + 2u );
	}

	void writeU32( uint32_t v ) {
		uint8_t b[4]{};
		writeLeU32( b, v );
		buf_.insert( buf_.end(), b, b + 4u );
	}

	void writeU64( uint64_t v ) {
		uint8_t b[8]{};
		writeLeU64( b, v );
		buf_.insert( buf_.end(), b, b + 8u );
	}

	void writeF32( float v ) {
		const float canon = ( v == 0.0f ) ? 0.0f : v;
		writeU32( std::bit_cast<uint32_t>( canon ) );
	}

	void writeF64( double v ) {
		const double canon = ( v == 0.0 ) ? 0.0 : v;
		writeU64( std::bit_cast<uint64_t>( canon ) );
	}

	void writeRaw( std::span<const uint8_t> data ) {
		if ( !data.empty() ) {
			const size_t off = buf_.size();
			buf_.resize( off + data.size() );
			std::memcpy( buf_.data() + off, data.data(), data.size() );
		}
	}

	[[nodiscard]] bool writeString( std::string_view s ) {
		if ( s.size() > static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return false;
		}
		writeU32( static_cast<uint32_t>( s.size() ) );
		if ( !s.empty() ) {
			const size_t off = buf_.size();
			buf_.resize( off + s.size() );
			std::memcpy( buf_.data() + off, s.data(), s.size() );
		}
		return true;
	}

	[[nodiscard]] bool writeByteVector( std::span<const uint8_t> data ) {
		if ( data.size() > static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return false;
		}
		writeU32( static_cast<uint32_t>( data.size() ) );
		writeRaw( data );
		return true;
	}
};

class ReproBinaryReader {
	std::span<const uint8_t> data_{};
	size_t pos_ = 0u;
	bool sawNonFinite_ = false;

public:
	explicit ReproBinaryReader( std::span<const uint8_t> data ) noexcept : data_( data ) {}

	[[nodiscard]] size_t remaining() const noexcept { return data_.size() - pos_; }
	[[nodiscard]] bool sawNonFinite() const noexcept { return sawNonFinite_; }

	[[nodiscard]] bool readU8( uint8_t& out ) noexcept {
		if ( remaining() < 1u ) {
			return false;
		}
		out = data_[pos_++];
		return true;
	}

	[[nodiscard]] bool readU16( uint16_t& out ) noexcept {
		if ( remaining() < 2u ) {
			return false;
		}
		out = readLeU16( data_.data() + pos_ );
		pos_ += 2u;
		return true;
	}

	[[nodiscard]] bool readU32( uint32_t& out ) noexcept {
		if ( remaining() < 4u ) {
			return false;
		}
		out = readLeU32( data_.data() + pos_ );
		pos_ += 4u;
		return true;
	}

	[[nodiscard]] bool readU64( uint64_t& out ) noexcept {
		if ( remaining() < 8u ) {
			return false;
		}
		out = readLeU64( data_.data() + pos_ );
		pos_ += 8u;
		return true;
	}

	[[nodiscard]] bool readF32( float& out ) noexcept {
		uint32_t bits = 0u;
		if ( !readU32( bits ) ) {
			return false;
		}
		const float v = std::bit_cast<float>( bits );
		if ( !std::isfinite( v ) ) {
			sawNonFinite_ = true;
			return false;
		}
		out = v;
		return true;
	}

	[[nodiscard]] bool readF64( double& out ) noexcept {
		uint64_t bits = 0ull;
		if ( !readU64( bits ) ) {
			return false;
		}
		const double v = std::bit_cast<double>( bits );
		if ( !std::isfinite( v ) ) {
			sawNonFinite_ = true;
			return false;
		}
		out = v;
		return true;
	}

	[[nodiscard]] bool readString( std::string& out ) {
		uint32_t len = 0u;
		if ( !readU32( len ) || static_cast<size_t>( len ) > remaining() ) {
			return false;
		}
		out.assign( reinterpret_cast<const char*>( data_.data() + pos_ ), static_cast<size_t>( len ) );
		pos_ += static_cast<size_t>( len );
		return true;
	}

	[[nodiscard]] bool readByteVector( std::vector<uint8_t>& out ) {
		uint32_t len = 0u;
		if ( !readU32( len ) || static_cast<size_t>( len ) > remaining() ) {
			return false;
		}
		out.resize( static_cast<size_t>( len ) );
		if ( len > 0u ) {
			std::memcpy( out.data(), data_.data() + pos_, static_cast<size_t>( len ) );
			pos_ += static_cast<size_t>( len );
		}
		return true;
	}
};

[[nodiscard]] inline uint64_t nextAtomicTempSequence() noexcept {
	static std::atomic<uint64_t> counter{ 1ull };
	return counter.fetch_add( 1ull, std::memory_order_relaxed );
}

} // namespace detail

// Deterministic 64-bit state digest helper (FNV-1a + length mix + SplitMix64 avalanche).
[[nodiscard]] inline uint64_t computeReproStateHash64( std::span<const uint8_t> bytes,
													   uint64_t seed = kFnv1aOffsetBasis64 ) noexcept {
	uint64_t h = seed;
	for ( const uint8_t b : bytes ) {
		h ^= static_cast<uint64_t>( b );
		h *= kFnv1aPrime64;
	}
	h ^= static_cast<uint64_t>( bytes.size() ) * 0x9E3779B97F4A7C15ull;
	h ^= h >> 30u;
	h *= 0xBF58476D1CE4E5B9ull;
	h ^= h >> 27u;
	h *= 0x94D049BB133111EBull;
	h ^= h >> 31u;
	return h;
}

// ============================================================================
// 1. AssetProvenanceLedger (5-Stage Auditor + Built-in Omission-Canary Self-Test)
// ============================================================================

class AssetProvenanceLedger {
	AssetProvenanceAndTimeTravelReproConfig cfg_{};
	bool enabled_ = true;
	std::vector<AssetManifest> assets_{};
	std::map<std::string, size_t, std::less<>> assetIndexById_{};

	[[nodiscard]] static size_t findSlotIndex( const AssetManifest& manifest,
											   std::string_view slotName ) noexcept {
		for ( size_t i = 0u; i < manifest.slots.size(); ++i ) {
			if ( manifest.slots[i].slotName == slotName ) {
				return i;
			}
		}
		return std::numeric_limits<size_t>::max();
	}

	[[nodiscard]] static std::array<ProvenanceStageSnapshot, kPipelineStageCount>
	buildProvenanceChain( const AssetChannelRecord& record ) {
		std::array<ProvenanceStageSnapshot, kPipelineStageCount> chain{};
		for ( uint32_t i = 0u; i < kPipelineStageCount; ++i ) {
			const StageEvidence& ev = record.stages[i];
			ProvenanceStageSnapshot& snap = chain[i];
			snap.stage = static_cast<PipelineStage>( i );
			snap.present = ev.present;
			snap.stageTag = ev.stageTag;
			snap.contentHash64 = ev.contentHash64;
			snap.elementCount = ev.elementCount;
			snap.authorizedOverride = ev.authorizedOverride;
			snap.nonDegenerateCheckPassed = ev.nonDegenerateCheckPassed;
			snap.overrideReason = ev.overrideReason;
		}
		return chain;
	}

	static void auditManifestImpl( const AssetManifest& manifest, ProvenanceAuditReport& report ) {
		++report.assetsAudited;

		for ( const AssetChannelRecord& slot : manifest.slots ) {
			++report.channelsAudited;
			const auto chain = buildProvenanceChain( slot );

			auto emitDefect = [&]( ProvenanceDefectKind kind, PipelineStage failedStage, uint64_t expHash,
								   uint64_t obsHash, uint32_t expCount, uint32_t obsCount, std::string msg ) {
				ProvenanceDefect defect{};
				defect.assetId = manifest.assetId;
				defect.slotName = slot.slotName;
				defect.channelKind = slot.channelKind;
				defect.defectKind = kind;
				defect.failedStage = failedStage;
				defect.expectedHash64 = expHash;
				defect.observedHash64 = obsHash;
				defect.expectedElementCount = expCount;
				defect.observedElementCount = obsCount;
				defect.message = std::move( msg );
				defect.provenanceChain = chain;
				++report.defectCountsByKind[static_cast<size_t>( kind )];
				report.defects.push_back( std::move( defect ) );
			};

			const StageEvidence& s0 = slot.stages[static_cast<size_t>( PipelineStage::SourceAuthored )];
			const StageEvidence& s1 = slot.stages[static_cast<size_t>( PipelineStage::Exported )];
			const StageEvidence& s2 = slot.stages[static_cast<size_t>( PipelineStage::Imported )];
			const StageEvidence& s3 = slot.stages[static_cast<size_t>( PipelineStage::BoundLive )];
			const StageEvidence& s4 = slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )];

			if ( s0.present ) {
				uint64_t refHash = s0.contentHash64;
				uint32_t refCount = s0.elementCount;

				// Stage 1 -> 2: SourceAuthored -> Exported
				if ( !s1.present ) {
					emitDefect( ProvenanceDefectKind::OmittedAtExport, PipelineStage::Exported, refHash, 0ull,
								refCount, 0u,
								"channel authored at SourceAuthored is missing in Exported payload" );
					continue;
				}
				const bool exportDiverged =
					( s1.contentHash64 != refHash ) ||
					( refCount != 0u && s1.elementCount != 0u && s1.elementCount != refCount );
				if ( exportDiverged ) {
					if ( s1.authorizedOverride ) {
						++report.authorizedOverrideCount;
						refHash = s1.contentHash64;
						if ( s1.elementCount != 0u ) {
							refCount = s1.elementCount;
						}
					} else {
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::Exported,
									refHash, s1.contentHash64, refCount, s1.elementCount,
									"Exported channel hash/count diverged from SourceAuthored without authorization" );
					}
				}

				// Stage 2 -> 3: Exported -> Imported
				if ( !s2.present ) {
					emitDefect( ProvenanceDefectKind::ExportedButUnused, PipelineStage::Imported, refHash, 0ull,
								refCount, 0u,
								"channel present in Exported payload was never ingested at Imported" );
					continue;
				}
				const bool importDiverged =
					( s2.contentHash64 != refHash ) ||
					( refCount != 0u && s2.elementCount != 0u && s2.elementCount != refCount );
				if ( importDiverged ) {
					if ( s2.authorizedOverride ) {
						++report.authorizedOverrideCount;
						refHash = s2.contentHash64;
						if ( s2.elementCount != 0u ) {
							refCount = s2.elementCount;
						}
					} else {
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::Imported,
									refHash, s2.contentHash64, refCount, s2.elementCount,
									"Imported channel hash/count diverged from upstream without authorization" );
					}
				}

				// Stage 3 -> 4: Imported -> BoundLive
				if ( !s3.present ) {
					emitDefect( ProvenanceDefectKind::ImportedButUnbound, PipelineStage::BoundLive, refHash,
								0ull, refCount, 0u,
								"channel ingested at Imported was never bound in BoundLive" );
					continue;
				}
				const bool bindDiverged =
					( s3.contentHash64 != refHash ) ||
					( refCount != 0u && s3.elementCount != 0u && s3.elementCount != refCount );
				if ( bindDiverged ) {
					if ( s3.authorizedOverride ) {
						++report.authorizedOverrideCount;
						refHash = s3.contentHash64;
						if ( s3.elementCount != 0u ) {
							refCount = s3.elementCount;
						}
					} else {
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::BoundLive,
									refHash, s3.contentHash64, refCount, s3.elementCount,
									"BoundLive channel silently overridden from SourceAuthored/Imported without authorization" );
					}
				}

				// Stage 4 -> 5: BoundLive -> FinalRendered
				if ( !s4.present ) {
					emitDefect( ProvenanceDefectKind::ImportedButUnbound, PipelineStage::FinalRendered, refHash,
								0ull, refCount, 0u,
								"channel bound in BoundLive never reached FinalRendered" );
					continue;
				}
				const bool renderHashDiverged =
					( s4.contentHash64 != refHash ) ||
					( refCount != 0u && s4.elementCount != 0u && s4.elementCount != refCount );
				const bool renderDegenerate =
					( !s4.nonDegenerateCheckPassed ) || ( s4.hasBounds && !s4.bounds.isNonDegenerate() );
				if ( renderHashDiverged || renderDegenerate ) {
					if ( s4.authorizedOverride ) {
						++report.authorizedOverrideCount;
					} else {
						std::string reason =
							renderDegenerate
								? "FinalRendered channel failed non-degenerate transform/material check without authorization"
								: "FinalRendered channel hash/count silently overridden from upstream without authorization";
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::FinalRendered,
									refHash, s4.contentHash64, refCount, s4.elementCount, std::move( reason ) );
					}
				}
				continue;
			}

			// Orphan downstream channel (absent from SourceAuthored)
			if ( s1.present && !s2.present ) {
				emitDefect( ProvenanceDefectKind::ExportedButUnused, PipelineStage::Imported, s1.contentHash64,
							0ull, s1.elementCount, 0u,
							"orphan Exported channel was never ingested at Imported" );
				continue;
			}
			if ( s2.present ) {
				uint64_t refHash = s2.contentHash64;
				uint32_t refCount = s2.elementCount;
				if ( !s3.present ) {
					emitDefect( ProvenanceDefectKind::ImportedButUnbound, PipelineStage::BoundLive, refHash,
								0ull, refCount, 0u, "Imported channel was never bound in BoundLive" );
					continue;
				}
				const bool bindDiverged =
					( s3.contentHash64 != refHash ) ||
					( refCount != 0u && s3.elementCount != 0u && s3.elementCount != refCount );
				if ( bindDiverged ) {
					if ( s3.authorizedOverride ) {
						++report.authorizedOverrideCount;
						refHash = s3.contentHash64;
						if ( s3.elementCount != 0u ) {
							refCount = s3.elementCount;
						}
					} else {
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::BoundLive,
									refHash, s3.contentHash64, refCount, s3.elementCount,
									"BoundLive channel diverged from Imported without authorization" );
					}
				}
				if ( !s4.present ) {
					emitDefect( ProvenanceDefectKind::ImportedButUnbound, PipelineStage::FinalRendered, refHash,
								0ull, refCount, 0u, "BoundLive channel never reached FinalRendered" );
					continue;
				}
				const bool renderHashDiverged =
					( s4.contentHash64 != refHash ) ||
					( refCount != 0u && s4.elementCount != 0u && s4.elementCount != refCount );
				const bool renderDegenerate =
					( !s4.nonDegenerateCheckPassed ) || ( s4.hasBounds && !s4.bounds.isNonDegenerate() );
				if ( renderHashDiverged || renderDegenerate ) {
					if ( s4.authorizedOverride ) {
						++report.authorizedOverrideCount;
					} else {
						emitDefect( ProvenanceDefectKind::OverriddenDownstream, PipelineStage::FinalRendered,
									refHash, s4.contentHash64, refCount, s4.elementCount,
									"FinalRendered channel diverged or degenerated without authorization" );
					}
				}
			}
		}
	}

	[[nodiscard]] static AssetManifest makeCanonicalCanaryManifest() {
		AssetManifest m{};
		m.assetId = "__orra_canary_rig__";
		m.sourcePath = "dcc/canary_rig.dcc";
		m.cookedPath = "cooked/canary_rig.orck";

		auto addPassingSlot = [&]( std::string name, AssetChannelKind kind, uint64_t hash64, uint32_t count ) {
			AssetChannelRecord rec{};
			rec.slotName = std::move( name );
			rec.channelKind = kind;
			for ( uint32_t s = 0u; s < kPipelineStageCount; ++s ) {
				StageEvidence ev{};
				ev.present = true;
				ev.stageTag = std::string( pipelineStageName( static_cast<PipelineStage>( s ) ) ) + ":" +
							  rec.slotName;
				ev.contentHash64 = hash64;
				ev.elementCount = count;
				ev.bounds = StageBounds3f{ -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
				ev.hasBounds = true;
				ev.nonDegenerateCheckPassed = true;
				ev.authorizedOverride = false;
				rec.stages[s] = std::move( ev );
			}
			m.slots.push_back( std::move( rec ) );
		};

		addPassingSlot( "bone_spine_01", AssetChannelKind::Bone, 0x1122334455667788ull, 64u );
		addPassingSlot( "mat_surface_primary", AssetChannelKind::MaterialSlot, 0x2233445566778899ull, 12u );
		addPassingSlot( "feat_pbr_microdetail", AssetChannelKind::ShaderFeature, 0x33445566778899AAull, 4u );
		return m;
	}

	[[nodiscard]] static bool manifestHasCleanCanaryChannels( const AssetManifest& m ) {
		bool hasBone = false;
		bool hasMat = false;
		bool hasShader = false;
		for ( const AssetChannelRecord& slot : m.slots ) {
			if ( slot.channelKind == AssetChannelKind::Bone ) {
				hasBone = true;
			} else if ( slot.channelKind == AssetChannelKind::MaterialSlot ) {
				hasMat = true;
			} else if ( slot.channelKind == AssetChannelKind::ShaderFeature ) {
				hasShader = true;
			}
		}
		if ( !hasBone || !hasMat || !hasShader ) {
			return false;
		}
		ProvenanceAuditReport auditCheck{};
		auditManifestImpl( m, auditCheck );
		return auditCheck.defects.empty();
	}

	[[nodiscard]] static size_t pickSlotForKind( const AssetManifest& m, AssetChannelKind preferred ) noexcept {
		for ( size_t i = 0u; i < m.slots.size(); ++i ) {
			if ( m.slots[i].channelKind == preferred ) {
				return i;
			}
		}
		return m.slots.empty() ? std::numeric_limits<size_t>::max() : 0u;
	}

	[[nodiscard]] static bool runCanaryOnManifest( const AssetManifest& baselineManifest,
												   OmissionCanarySelfTestReport* reportOut ) {
		OmissionCanarySelfTestReport report{};
		ProvenanceAuditReport baseAudit{};
		auditManifestImpl( baselineManifest, baseAudit );
		report.baselineClean = baseAudit.defects.empty() && !baselineManifest.slots.empty();
		if ( !report.baselineClean ) {
			report.passed = false;
			report.summary = "Omission-canary self-test failed: baseline manifest is not clean";
			if ( reportOut != nullptr ) {
				*reportOut = std::move( report );
			}
			return false;
		}

		auto runCase = [&]( std::string caseName, AssetChannelKind preferredKind, PipelineStage mutatedStage,
							ProvenanceDefectKind expectedDefect,
							const std::function<void( AssetChannelRecord& )>& mutator ) -> bool {
			AssetManifest mutated = baselineManifest;
			const size_t slotIdx = pickSlotForKind( mutated, preferredKind );
			if ( slotIdx == std::numeric_limits<size_t>::max() ) {
				return false;
			}
			AssetChannelRecord& targetSlot = mutated.slots[slotIdx];
			const std::string slotName = targetSlot.slotName;
			const AssetChannelKind actualKind = targetSlot.channelKind;
			mutator( targetSlot );

			ProvenanceAuditReport audit{};
			auditManifestImpl( mutated, audit );

			bool caughtExact = false;
			for ( const ProvenanceDefect& d : audit.defects ) {
				if ( d.slotName == slotName && d.defectKind == expectedDefect &&
					 d.failedStage == mutatedStage ) {
					caughtExact = true;
					break;
				}
			}

			OmissionCanaryCaseResult res{};
			res.caseName = std::move( caseName );
			res.channelKind = actualKind;
			res.slotName = slotName;
			res.expectedDefect = expectedDefect;
			res.mutatedStage = mutatedStage;
			res.caught = caughtExact;
			res.defectCountObserved = static_cast<uint32_t>( audit.defects.size() );
			report.cases.push_back( std::move( res ) );
			return caughtExact;
		};

		report.caughtOmittedAtExport = runCase(
			"canary_omitted_at_export_bone", AssetChannelKind::Bone, PipelineStage::Exported,
			ProvenanceDefectKind::OmittedAtExport, []( AssetChannelRecord& slot ) {
				slot.stages[static_cast<size_t>( PipelineStage::Exported )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::Imported )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::BoundLive )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )].present = false;
			} );

		report.caughtExportedButUnused = runCase(
			"canary_exported_but_unused_material", AssetChannelKind::MaterialSlot, PipelineStage::Imported,
			ProvenanceDefectKind::ExportedButUnused, []( AssetChannelRecord& slot ) {
				slot.stages[static_cast<size_t>( PipelineStage::Imported )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::BoundLive )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )].present = false;
			} );

		report.caughtImportedButUnbound = runCase(
			"canary_imported_but_unbound_shader", AssetChannelKind::ShaderFeature, PipelineStage::BoundLive,
			ProvenanceDefectKind::ImportedButUnbound, []( AssetChannelRecord& slot ) {
				slot.stages[static_cast<size_t>( PipelineStage::BoundLive )].present = false;
				slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )].present = false;
			} );

		report.caughtImportedButNotRendered = runCase(
			"canary_bound_but_not_rendered_bone", AssetChannelKind::Bone, PipelineStage::FinalRendered,
			ProvenanceDefectKind::ImportedButUnbound, []( AssetChannelRecord& slot ) {
				slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )].present = false;
			} );

		report.caughtOverriddenDownstream = runCase(
			"canary_overridden_downstream_material", AssetChannelKind::MaterialSlot, PipelineStage::BoundLive,
			ProvenanceDefectKind::OverriddenDownstream, []( AssetChannelRecord& slot ) {
				auto& bound = slot.stages[static_cast<size_t>( PipelineStage::BoundLive )];
				bound.contentHash64 ^= 0xA5A5A5A55A5A5A5Aull;
				bound.authorizedOverride = false;
			} );

		report.caughtDegenerateFinalRender = runCase(
			"canary_degenerate_final_render_shader", AssetChannelKind::ShaderFeature,
			PipelineStage::FinalRendered, ProvenanceDefectKind::OverriddenDownstream,
			[]( AssetChannelRecord& slot ) {
				auto& finalStage = slot.stages[static_cast<size_t>( PipelineStage::FinalRendered )];
				finalStage.nonDegenerateCheckPassed = false;
				finalStage.authorizedOverride = false;
			} );

		report.passed = report.baselineClean && report.caughtOmittedAtExport && report.caughtExportedButUnused &&
						report.caughtImportedButUnbound && report.caughtImportedButNotRendered &&
						report.caughtOverriddenDownstream && report.caughtDegenerateFinalRender;
		report.summary = report.passed
							 ? "Omission-canary self-test PASSED: all 4 silent-failure classes caught loudly"
							 : "Omission-canary self-test FAILED: one or more canary mutations escaped detection";

		const bool passed = report.passed;
		if ( reportOut != nullptr ) {
			*reportOut = std::move( report );
		}
		return passed;
	}

public:
	AssetProvenanceLedger() noexcept = default;

	explicit AssetProvenanceLedger( const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		(void)configure( cfg );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	configure( const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		if ( !cfg.enabled ) {
			cfg_ = cfg;
			enabled_ = false;
			assets_.clear();
			assetIndexById_.clear();
			return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		if ( !cfg.isValid() ) {
			enabled_ = false;
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "", "invalid config" );
		}
		cfg_ = cfg;
		enabled_ = true;
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] const AssetProvenanceAndTimeTravelReproConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t trackedAssetCount() const noexcept { return assets_.size(); }

	void clear() noexcept {
		assets_.clear();
		assetIndexById_.clear();
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> registerAsset( std::string_view assetId,
																	 std::string_view sourcePath = {},
																	 std::string_view cookedPath = {} ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( assetId.empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "AssetProvenanceLedger",
											  "assetId must not be empty" );
		}
		if ( assetIndexById_.find( assetId ) != assetIndexById_.end() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::DuplicateAsset, assetId,
											  "asset already registered in provenance ledger" );
		}
		if ( assets_.size() >= static_cast<size_t>( cfg_.maxTrackedAssets ) ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapacityExceeded, assetId,
											  "max_tracked_assets capacity reached" );
		}
		const size_t newIdx = assets_.size();
		AssetManifest manifest{};
		manifest.assetId = std::string( assetId );
		manifest.sourcePath = std::string( sourcePath );
		manifest.cookedPath = std::string( cookedPath );
		assets_.push_back( std::move( manifest ) );
		assetIndexById_.emplace( assets_.back().assetId, newIdx );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	declareSlot( std::string_view assetId, std::string_view slotName, AssetChannelKind channelKind ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( assetId.empty() || slotName.empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "AssetProvenanceLedger",
											  "assetId and slotName must not be empty" );
		}
		if ( static_cast<uint32_t>( channelKind ) >= kAssetChannelKindCount ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, slotName,
											  "invalid AssetChannelKind value" );
		}
		const auto it = assetIndexById_.find( assetId );
		if ( it == assetIndexById_.end() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::AssetNotFound, assetId,
											  "asset is not registered in provenance ledger" );
		}
		AssetManifest& manifest = assets_[it->second];
		if ( findSlotIndex( manifest, slotName ) != std::numeric_limits<size_t>::max() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::DuplicateSlot, slotName,
											  "slot already declared on asset" );
		}
		if ( manifest.slots.size() >= static_cast<size_t>( cfg_.maxSlotsPerAsset ) ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapacityExceeded, assetId,
											  "max_slots_per_asset capacity reached" );
		}
		AssetChannelRecord rec{};
		rec.slotName = std::string( slotName );
		rec.channelKind = channelKind;
		manifest.slots.push_back( std::move( rec ) );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> recordStage( std::string_view assetId,
																   std::string_view slotName,
																   AssetChannelKind channelKind,
																   PipelineStage stage, StageEvidence evidence ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( assetId.empty() || slotName.empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "AssetProvenanceLedger",
											  "assetId and slotName must not be empty" );
		}
		if ( static_cast<uint32_t>( channelKind ) >= kAssetChannelKindCount ||
			 static_cast<uint32_t>( stage ) >= kPipelineStageCount ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, slotName,
											  "invalid AssetChannelKind or PipelineStage value" );
		}
		if ( evidence.hasBounds && !evidence.bounds.isFinite() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::NonFiniteValue, slotName,
											  "StageBounds3f contains non-finite coordinate" );
		}
		const auto it = assetIndexById_.find( assetId );
		if ( it == assetIndexById_.end() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::AssetNotFound, assetId,
											  "asset is not registered in provenance ledger" );
		}
		AssetManifest& manifest = assets_[it->second];
		size_t slotIdx = findSlotIndex( manifest, slotName );
		if ( slotIdx == std::numeric_limits<size_t>::max() ) {
			if ( manifest.slots.size() >= static_cast<size_t>( cfg_.maxSlotsPerAsset ) ) {
				return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapacityExceeded, assetId,
												  "max_slots_per_asset capacity reached" );
			}
			AssetChannelRecord rec{};
			rec.slotName = std::string( slotName );
			rec.channelKind = channelKind;
			slotIdx = manifest.slots.size();
			manifest.slots.push_back( std::move( rec ) );
		} else if ( manifest.slots[slotIdx].channelKind != channelKind ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, slotName,
											  "channelKind mismatch for already declared slot" );
		}

		evidence.present = true;
		manifest.slots[slotIdx].stages[static_cast<size_t>( stage )] = std::move( evidence );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordSourceAuthored( std::string_view assetId, std::string_view slotName, AssetChannelKind kind,
						  std::string_view dccDatablockName, uint64_t expectedHash64, uint32_t expectedCount,
						  std::optional<StageBounds3f> bounds = std::nullopt ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		StageEvidence ev{};
		ev.present = true;
		ev.stageTag = std::string( dccDatablockName );
		ev.contentHash64 = expectedHash64;
		ev.elementCount = expectedCount;
		if ( bounds.has_value() ) {
			ev.bounds = *bounds;
			ev.hasBounds = true;
		}
		return recordStage( assetId, slotName, kind, PipelineStage::SourceAuthored, std::move( ev ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordExported( std::string_view assetId, std::string_view slotName, AssetChannelKind kind,
					std::string_view interchangeRecord, uint64_t exportedHash64, uint32_t exportedCount,
					bool authorizedOverride = false, std::string_view overrideReason = {} ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		StageEvidence ev{};
		ev.present = true;
		ev.stageTag = std::string( interchangeRecord );
		ev.contentHash64 = exportedHash64;
		ev.elementCount = exportedCount;
		ev.authorizedOverride = authorizedOverride;
		ev.overrideReason = std::string( overrideReason );
		return recordStage( assetId, slotName, kind, PipelineStage::Exported, std::move( ev ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordImported( std::string_view assetId, std::string_view slotName, AssetChannelKind kind,
					std::string_view runtimeHandle, uint64_t importedHash64, uint32_t importedCount,
					bool authorizedOverride = false, std::string_view overrideReason = {} ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		StageEvidence ev{};
		ev.present = true;
		ev.stageTag = std::string( runtimeHandle );
		ev.contentHash64 = importedHash64;
		ev.elementCount = importedCount;
		ev.authorizedOverride = authorizedOverride;
		ev.overrideReason = std::string( overrideReason );
		return recordStage( assetId, slotName, kind, PipelineStage::Imported, std::move( ev ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordBoundLive( std::string_view assetId, std::string_view slotName, AssetChannelKind kind,
					 std::string_view liveBindingSlot, uint64_t boundHash64, uint32_t boundCount,
					 bool authorizedOverride = false, std::string_view overrideReason = {} ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		StageEvidence ev{};
		ev.present = true;
		ev.stageTag = std::string( liveBindingSlot );
		ev.contentHash64 = boundHash64;
		ev.elementCount = boundCount;
		ev.authorizedOverride = authorizedOverride;
		ev.overrideReason = std::string( overrideReason );
		return recordStage( assetId, slotName, kind, PipelineStage::BoundLive, std::move( ev ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordFinalRendered( std::string_view assetId, std::string_view slotName, AssetChannelKind kind,
						 std::string_view drawEvalStage, uint64_t renderedHash64, uint32_t renderedCount,
						 bool nonDegenerateCheckPassed = true,
						 std::optional<StageBounds3f> renderedBounds = std::nullopt,
						 bool authorizedOverride = false, std::string_view overrideReason = {} ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		StageEvidence ev{};
		ev.present = true;
		ev.stageTag = std::string( drawEvalStage );
		ev.contentHash64 = renderedHash64;
		ev.elementCount = renderedCount;
		ev.nonDegenerateCheckPassed = nonDegenerateCheckPassed;
		if ( renderedBounds.has_value() ) {
			ev.bounds = *renderedBounds;
			ev.hasBounds = true;
		}
		ev.authorizedOverride = authorizedOverride;
		ev.overrideReason = std::string( overrideReason );
		return recordStage( assetId, slotName, kind, PipelineStage::FinalRendered, std::move( ev ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	clearStage( std::string_view assetId, std::string_view slotName, PipelineStage stage ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( static_cast<uint32_t>( stage ) >= kPipelineStageCount ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, slotName,
											  "invalid PipelineStage value" );
		}
		const auto it = assetIndexById_.find( assetId );
		if ( it == assetIndexById_.end() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::AssetNotFound, assetId,
											  "asset is not registered in provenance ledger" );
		}
		AssetManifest& manifest = assets_[it->second];
		const size_t slotIdx = findSlotIndex( manifest, slotName );
		if ( slotIdx == std::numeric_limits<size_t>::max() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::SlotNotFound, slotName,
											  "slot not found on asset" );
		}
		manifest.slots[slotIdx].stages[static_cast<size_t>( stage )] = StageEvidence{};
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] const AssetManifest* findAsset( std::string_view assetId ) const noexcept {
		const auto it = assetIndexById_.find( assetId );
		return ( it == assetIndexById_.end() ) ? nullptr : &assets_[it->second];
	}

	[[nodiscard]] bool runOmissionCanarySelfTest( OmissionCanarySelfTestReport* reportOut = nullptr ) const {
		if ( !enabled_ ) {
			return false;
		}
		for ( const AssetManifest& m : assets_ ) {
			if ( manifestHasCleanCanaryChannels( m ) ) {
				return runCanaryOnManifest( m, reportOut );
			}
		}
		const AssetManifest synthetic = makeCanonicalCanaryManifest();
		return runCanaryOnManifest( synthetic, reportOut );
	}

	[[nodiscard]] bool runOmissionCanarySelfTest( std::string_view assetId,
												  OmissionCanarySelfTestReport* reportOut = nullptr ) const {
		if ( !enabled_ ) {
			return false;
		}
		const AssetManifest* found = findAsset( assetId );
		if ( found == nullptr ) {
			if ( reportOut != nullptr ) {
				OmissionCanarySelfTestReport r{};
				r.passed = false;
				r.summary = "Omission-canary self-test failed: asset not found";
				*reportOut = std::move( r );
			}
			return false;
		}
		return runCanaryOnManifest( *found, reportOut );
	}

	[[nodiscard]] DiagnosticsResult<ProvenanceAuditReport> auditAsset( std::string_view assetId ) const {
		if ( !enabled_ ) {
			return diagErr<ProvenanceAuditReport>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		const AssetManifest* manifest = findAsset( assetId );
		if ( manifest == nullptr ) {
			return diagErr<ProvenanceAuditReport>( DiagnosticsStatus::AssetNotFound, assetId,
												   "asset is not registered in provenance ledger" );
		}
		ProvenanceAuditReport report{};
		auditManifestImpl( *manifest, report );
		report.canaryRequired = cfg_.requireOmissionCanaryPass;
		if ( report.canaryRequired ) {
			report.canaryExecuted = true;
			report.canaryPassed = runOmissionCanarySelfTest( nullptr );
		}
		report.passed = report.defects.empty() && ( !report.canaryRequired || report.canaryPassed );
		return diagOk<ProvenanceAuditReport>( std::move( report ) );
	}

	[[nodiscard]] DiagnosticsResult<ProvenanceAuditReport> auditAll() const {
		if ( !enabled_ ) {
			return diagErr<ProvenanceAuditReport>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		ProvenanceAuditReport report{};
		for ( const AssetManifest& manifest : assets_ ) {
			auditManifestImpl( manifest, report );
		}
		report.canaryRequired = cfg_.requireOmissionCanaryPass;
		if ( report.canaryRequired ) {
			report.canaryExecuted = true;
			report.canaryPassed = runOmissionCanarySelfTest( nullptr );
		}
		report.passed = report.defects.empty() && ( !report.canaryRequired || report.canaryPassed );
		return diagOk<ProvenanceAuditReport>( std::move( report ) );
	}

	[[nodiscard]] static std::string exportReportHuman( const ProvenanceAuditReport& report ) {
		std::ostringstream oss;
		oss << "=== Asset Provenance Audit Report ===\n";
		oss << "Status: " << ( report.passed ? "PASS" : "FAIL" ) << "\n";
		oss << "Assets Audited: " << report.assetsAudited << " | Channels Audited: " << report.channelsAudited
			<< " | Authorized Overrides: " << report.authorizedOverrideCount << "\n";
		oss << "Canary Gate: required=" << ( report.canaryRequired ? "true" : "false" )
			<< " executed=" << ( report.canaryExecuted ? "true" : "false" )
			<< " passed=" << ( report.canaryPassed ? "true" : "false" ) << "\n";
		oss << "Defects: total=" << report.defects.size()
			<< " OmittedAtExport=" << report.defectCount( ProvenanceDefectKind::OmittedAtExport )
			<< " ExportedButUnused=" << report.defectCount( ProvenanceDefectKind::ExportedButUnused )
			<< " ImportedButUnbound=" << report.defectCount( ProvenanceDefectKind::ImportedButUnbound )
			<< " OverriddenDownstream=" << report.defectCount( ProvenanceDefectKind::OverriddenDownstream )
			<< "\n";
		for ( size_t i = 0u; i < report.defects.size(); ++i ) {
			const ProvenanceDefect& d = report.defects[i];
			oss << "  [" << ( i + 1u ) << "] " << provenanceDefectKindName( d.defectKind )
				<< " asset=" << d.assetId << " slot=" << d.slotName
				<< " kind=" << assetChannelKindName( d.channelKind )
				<< " failed_stage=" << pipelineStageName( d.failedStage )
				<< " expected=" << detail::hexU64( d.expectedHash64 )
				<< " observed=" << detail::hexU64( d.observedHash64 ) << "\n";
			oss << "      reason: " << d.message << "\n";
			oss << "      chain: ";
			for ( uint32_t s = 0u; s < kPipelineStageCount; ++s ) {
				const ProvenanceStageSnapshot& st = d.provenanceChain[s];
				if ( s > 0u ) {
					oss << " -> ";
				}
				oss << pipelineStageName( st.stage ) << '[';
				if ( st.present ) {
					oss << "present:" << detail::hexU64( st.contentHash64 );
					if ( st.authorizedOverride ) {
						oss << ":AUTH_OVERRIDE";
					}
					if ( !st.nonDegenerateCheckPassed ) {
						oss << ":DEGENERATE";
					}
				} else {
					oss << "MISSING";
				}
				oss << ']';
			}
			oss << "\n";
		}
		return oss.str();
	}

	[[nodiscard]] static std::string exportReportJson( const ProvenanceAuditReport& report ) {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": 1,\n";
		oss << "  \"passed\": " << ( report.passed ? "true" : "false" ) << ",\n";
		oss << "  \"canary_required\": " << ( report.canaryRequired ? "true" : "false" ) << ",\n";
		oss << "  \"canary_executed\": " << ( report.canaryExecuted ? "true" : "false" ) << ",\n";
		oss << "  \"canary_passed\": " << ( report.canaryPassed ? "true" : "false" ) << ",\n";
		oss << "  \"assets_audited\": " << report.assetsAudited << ",\n";
		oss << "  \"channels_audited\": " << report.channelsAudited << ",\n";
		oss << "  \"authorized_override_count\": " << report.authorizedOverrideCount << ",\n";
		oss << "  \"defect_count\": " << report.defects.size() << ",\n";
		oss << "  \"counts_by_kind\": {\n";
		oss << "    \"OmittedAtExport\": " << report.defectCount( ProvenanceDefectKind::OmittedAtExport )
			<< ",\n";
		oss << "    \"ExportedButUnused\": " << report.defectCount( ProvenanceDefectKind::ExportedButUnused )
			<< ",\n";
		oss << "    \"ImportedButUnbound\": " << report.defectCount( ProvenanceDefectKind::ImportedButUnbound )
			<< ",\n";
		oss << "    \"OverriddenDownstream\": "
			<< report.defectCount( ProvenanceDefectKind::OverriddenDownstream ) << "\n";
		oss << "  },\n";
		oss << "  \"defects\": [";
		if ( !report.defects.empty() ) {
			oss << "\n";
		}
		for ( size_t i = 0u; i < report.defects.size(); ++i ) {
			const ProvenanceDefect& d = report.defects[i];
			oss << "    {\n";
			oss << "      \"asset_id\": \"" << detail::escapeJsonString( d.assetId ) << "\",\n";
			oss << "      \"slot_name\": \"" << detail::escapeJsonString( d.slotName ) << "\",\n";
			oss << "      \"channel_kind\": \"" << assetChannelKindName( d.channelKind ) << "\",\n";
			oss << "      \"defect_kind\": \"" << provenanceDefectKindName( d.defectKind ) << "\",\n";
			oss << "      \"failed_stage\": \"" << pipelineStageName( d.failedStage ) << "\",\n";
			oss << "      \"expected_hash_hex\": \"" << detail::hexU64( d.expectedHash64 ) << "\",\n";
			oss << "      \"observed_hash_hex\": \"" << detail::hexU64( d.observedHash64 ) << "\",\n";
			oss << "      \"expected_element_count\": " << d.expectedElementCount << ",\n";
			oss << "      \"observed_element_count\": " << d.observedElementCount << ",\n";
			oss << "      \"message\": \"" << detail::escapeJsonString( d.message ) << "\",\n";
			oss << "      \"provenance_chain\": [\n";
			for ( uint32_t s = 0u; s < kPipelineStageCount; ++s ) {
				const ProvenanceStageSnapshot& st = d.provenanceChain[s];
				oss << "        {\n";
				oss << "          \"stage\": \"" << pipelineStageName( st.stage ) << "\",\n";
				oss << "          \"present\": " << ( st.present ? "true" : "false" ) << ",\n";
				oss << "          \"stage_tag\": \"" << detail::escapeJsonString( st.stageTag ) << "\",\n";
				oss << "          \"content_hash_hex\": \"" << detail::hexU64( st.contentHash64 ) << "\",\n";
				oss << "          \"element_count\": " << st.elementCount << ",\n";
				oss << "          \"authorized_override\": " << ( st.authorizedOverride ? "true" : "false" )
					<< ",\n";
				oss << "          \"non_degenerate\": " << ( st.nonDegenerateCheckPassed ? "true" : "false" )
					<< "\n";
				oss << "        }" << ( ( s + 1u < kPipelineStageCount ) ? "," : "" ) << "\n";
			}
			oss << "      ]\n";
			oss << "    }" << ( ( i + 1u < report.defects.size() ) ? "," : "" ) << "\n";
		}
		oss << ( report.defects.empty() ? "]\n" : "  ]\n" );
		oss << "}\n";
		return oss.str();
	}

	[[nodiscard]] static std::string exportReport( const ProvenanceAuditReport& report, ReportFormat fmt ) {
		return ( fmt == ReportFormat::Json ) ? exportReportJson( report ) : exportReportHuman( report );
	}
};

// ============================================================================
// 2. TimeTravelReproCapsule (.orrarepro Binary + Integrity Container)
// ============================================================================

class TimeTravelReproCapsule {
	AssetProvenanceAndTimeTravelReproConfig cfg_{};
	bool enabled_ = true;
	ReproCapsuleMetadata metadata_{};
	std::deque<ReproFrameSnapshot> frames_{};
	std::deque<ReproInputEvent> inputEvents_{};
	std::deque<ReproBreadcrumb> breadcrumbs_{};
	std::vector<ReproGpuDiagEvent> gpuDiagEvents_{};
	std::vector<ReproPerfettoSpanSummary> perfettoSpans_{};
	uint64_t droppedFrames_ = 0ull;
	uint64_t droppedInputEvents_ = 0ull;
	uint64_t droppedBreadcrumbs_ = 0ull;
	OrraReproCapsuleHeader lastHeader_{};

public:
	TimeTravelReproCapsule() noexcept = default;

	explicit TimeTravelReproCapsule( const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		(void)configure( cfg );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	configure( const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		if ( !cfg.enabled ) {
			cfg_ = cfg;
			enabled_ = false;
			clear();
			return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		if ( !cfg.isValid() ) {
			enabled_ = false;
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "", "invalid config" );
		}
		cfg_ = cfg;
		enabled_ = true;
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void clear() noexcept {
		metadata_.engineVersion.clear();
		metadata_.commitSha.clear();
		metadata_.platformTag.clear();
		metadata_.capsuleLabel.clear();
		metadata_.configSnapshotJson.clear();
		metadata_.activePresetStackIds.clear();
		metadata_.rngSeed = 0ull;
		metadata_.fixedDtNs = 16666667ull;
		metadata_.userFlags = 0u;
		frames_.clear();
		inputEvents_.clear();
		breadcrumbs_.clear();
		gpuDiagEvents_.clear();
		perfettoSpans_.clear();
		droppedFrames_ = 0ull;
		droppedInputEvents_ = 0ull;
		droppedBreadcrumbs_ = 0ull;
		lastHeader_ = OrraReproCapsuleHeader{};
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] const AssetProvenanceAndTimeTravelReproConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const ReproCapsuleMetadata& metadata() const noexcept { return metadata_; }
	[[nodiscard]] const std::deque<ReproFrameSnapshot>& frames() const noexcept { return frames_; }
	[[nodiscard]] const std::deque<ReproInputEvent>& inputEvents() const noexcept { return inputEvents_; }
	[[nodiscard]] const std::deque<ReproBreadcrumb>& breadcrumbs() const noexcept { return breadcrumbs_; }
	[[nodiscard]] const std::vector<ReproGpuDiagEvent>& gpuDiagEvents() const noexcept {
		return gpuDiagEvents_;
	}
	[[nodiscard]] const std::vector<ReproPerfettoSpanSummary>& perfettoSpans() const noexcept {
		return perfettoSpans_;
	}
	[[nodiscard]] uint64_t droppedFrames() const noexcept { return droppedFrames_; }
	[[nodiscard]] uint64_t droppedInputEvents() const noexcept { return droppedInputEvents_; }
	[[nodiscard]] uint64_t droppedBreadcrumbs() const noexcept { return droppedBreadcrumbs_; }
	[[nodiscard]] const OrraReproCapsuleHeader& lastHeader() const noexcept { return lastHeader_; }

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> setMetadata( ReproCapsuleMetadata meta ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( meta.fixedDtNs == 0ull ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelReproCapsule",
											  "fixedDtNs must be > 0" );
		}
		metadata_ = std::move( meta );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> setConfigSnapshotJson( std::string_view jsonSnapshot ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		metadata_.configSnapshotJson.assign( jsonSnapshot );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	setPresetStackIds( std::vector<std::string> presetStackIds ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		metadata_.activePresetStackIds = std::move( presetStackIds );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> addPresetId( std::string_view presetId ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( presetId.empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelReproCapsule",
											  "presetId must not be empty" );
		}
		metadata_.activePresetStackIds.emplace_back( presetId );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> recordFrameSnapshot( ReproFrameSnapshot snapshot ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( !std::isfinite( snapshot.frameTimeMs ) || snapshot.frameTimeMs < 0.0f ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::NonFiniteValue, "TimeTravelReproCapsule",
											  "frameTimeMs must be finite and >= 0" );
		}
		if ( !frames_.empty() && snapshot.frameIndex <= frames_.back().frameIndex ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelReproCapsule",
											  "frameIndex must be strictly increasing" );
		}
		if ( frames_.size() >= static_cast<size_t>( cfg_.maxReproRingFrames ) ) {
			frames_.pop_front();
			++droppedFrames_;
		}
		frames_.push_back( std::move( snapshot ) );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordFrameSnapshot( uint64_t frameIndex, uint64_t simTimeNs, std::span<const uint8_t> rawStateBytes,
						 uint64_t vramBytes, float frameTimeMs, bool isKeyframe = true ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		ReproFrameSnapshot snap{};
		snap.frameIndex = frameIndex;
		snap.simTimeNs = simTimeNs;
		snap.stateHash64 = computeReproStateHash64( rawStateBytes );
		if ( isKeyframe ) {
			snap.rawStateBytes.assign( rawStateBytes.begin(), rawStateBytes.end() );
		}
		snap.vramBytes = vramBytes;
		snap.frameTimeMs = frameTimeMs;
		snap.isKeyframe = isKeyframe;
		return recordFrameSnapshot( std::move( snap ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> recordInputEvent( const ReproInputEvent& ev ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( !std::isfinite( ev.valueX ) || !std::isfinite( ev.valueY ) ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::NonFiniteValue, "TimeTravelReproCapsule",
											  "ReproInputEvent valueX/valueY must be finite" );
		}
		if ( inputEvents_.size() >= static_cast<size_t>( cfg_.maxReproInputEvents ) ) {
			inputEvents_.pop_front();
			++droppedInputEvents_;
		}
		inputEvents_.push_back( ev );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> recordBreadcrumb( ReproBreadcrumb crumb ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( breadcrumbs_.size() >= static_cast<size_t>( cfg_.maxReproBreadcrumbs ) ) {
			breadcrumbs_.pop_front();
			++droppedBreadcrumbs_;
		}
		breadcrumbs_.push_back( std::move( crumb ) );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordBreadcrumb( uint64_t sequence, uint64_t timestampNs, uint64_t frameIndex, uint32_t threadId,
					  uint8_t severity, std::string_view category, std::string_view message ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		ReproBreadcrumb crumb{};
		crumb.sequence = sequence;
		crumb.timestampNs = timestampNs;
		crumb.frameIndex = frameIndex;
		crumb.threadId = threadId;
		crumb.severity = severity;
		crumb.category.assign( category );
		crumb.message.assign( message );
		return recordBreadcrumb( std::move( crumb ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> recordGpuDiagEvent( ReproGpuDiagEvent ev ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( gpuDiagEvents_.size() >= static_cast<size_t>( cfg_.maxReproBreadcrumbs ) ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapacityExceeded, "TimeTravelReproCapsule",
											  "GPU diagnostic event capacity reached" );
		}
		gpuDiagEvents_.push_back( std::move( ev ) );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	recordPerfettoSpanSummary( ReproPerfettoSpanSummary spanSummary ) {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( !std::isfinite( spanSummary.minDurationMs ) || !std::isfinite( spanSummary.meanDurationMs ) ||
			 !std::isfinite( spanSummary.p95DurationMs ) || !std::isfinite( spanSummary.maxDurationMs ) ||
			 !std::isfinite( spanSummary.totalDurationMs ) || spanSummary.minDurationMs < 0.0 ||
			 spanSummary.meanDurationMs < 0.0 || spanSummary.p95DurationMs < 0.0 ||
			 spanSummary.maxDurationMs < 0.0 || spanSummary.totalDurationMs < 0.0 ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::NonFiniteValue, "TimeTravelReproCapsule",
											  "Perfetto span summary durations must be finite and >= 0" );
		}
		if ( perfettoSpans_.size() >= static_cast<size_t>( cfg_.maxReproBreadcrumbs ) ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapacityExceeded, "TimeTravelReproCapsule",
											  "Perfetto span summary capacity reached" );
		}
		perfettoSpans_.push_back( std::move( spanSummary ) );
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] DiagnosticsResult<std::vector<uint8_t>>
	serializeToBytes( OrraReproCapsuleHeader* headerOut = nullptr ) const {
		if ( !enabled_ ) {
			return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( metadata_.fixedDtNs == 0ull ) {
			return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::InvalidArgument, "TimeTravelReproCapsule",
												  "fixedDtNs must be > 0 before serialization" );
		}

		detail::ReproBinaryWriter payload;
		payload.reserve( 4096u + frames_.size() * 64u );

		// Section 1: Metadata
		if ( !payload.writeString( metadata_.engineVersion ) || !payload.writeString( metadata_.commitSha ) ||
			 !payload.writeString( metadata_.platformTag ) || !payload.writeString( metadata_.capsuleLabel ) ||
			 !payload.writeString( metadata_.configSnapshotJson ) ) {
			return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge, "TimeTravelReproCapsule",
												  "metadata string exceeds uint32 wire limit" );
		}
		if ( metadata_.activePresetStackIds.size() >
			 static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge, "TimeTravelReproCapsule",
												  "preset count exceeds uint32 wire limit" );
		}
		payload.writeU32( static_cast<uint32_t>( metadata_.activePresetStackIds.size() ) );
		for ( const std::string& presetId : metadata_.activePresetStackIds ) {
			if ( !payload.writeString( presetId ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge,
													  "TimeTravelReproCapsule",
													  "preset ID exceeds uint32 wire limit" );
			}
		}
		payload.writeU64( droppedFrames_ );
		payload.writeU64( droppedInputEvents_ );
		payload.writeU64( droppedBreadcrumbs_ );

		// Section 2: Frame Snapshots
		for ( const ReproFrameSnapshot& f : frames_ ) {
			if ( !std::isfinite( f.frameTimeMs ) || f.frameTimeMs < 0.0f ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::NonFiniteValue,
													  "TimeTravelReproCapsule",
													  "non-finite frameTimeMs cannot be serialized" );
			}
			payload.writeU64( f.frameIndex );
			payload.writeU64( f.simTimeNs );
			payload.writeU64( f.stateHash64 );
			payload.writeU64( f.vramBytes );
			payload.writeF32( f.frameTimeMs );
			payload.writeU8( f.isKeyframe ? 1u : 0u );
			if ( !payload.writeByteVector( f.rawStateBytes ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge,
													  "TimeTravelReproCapsule",
													  "frame rawStateBytes exceeds uint32 wire limit" );
			}
		}

		// Section 3: Input Events
		for ( const ReproInputEvent& ev : inputEvents_ ) {
			if ( !std::isfinite( ev.valueX ) || !std::isfinite( ev.valueY ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::NonFiniteValue,
													  "TimeTravelReproCapsule",
													  "non-finite input value cannot be serialized" );
			}
			payload.writeU64( ev.frameIndex );
			payload.writeU64( ev.timestampNs );
			payload.writeU32( ev.deviceId );
			payload.writeU32( ev.controlCode );
			payload.writeU8( ev.inputKind );
			payload.writeU8( ev.modifiers );
			payload.writeU16( ev.flags );
			payload.writeF32( ev.valueX );
			payload.writeF32( ev.valueY );
			payload.writeU32( ev.payloadBits );
		}

		// Section 4: FlightRecorder Breadcrumbs
		for ( const ReproBreadcrumb& b : breadcrumbs_ ) {
			payload.writeU64( b.sequence );
			payload.writeU64( b.timestampNs );
			payload.writeU64( b.frameIndex );
			payload.writeU32( b.threadId );
			payload.writeU8( b.severity );
			if ( !payload.writeString( b.category ) || !payload.writeString( b.message ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge,
													  "TimeTravelReproCapsule",
													  "breadcrumb text exceeds uint32 wire limit" );
			}
		}

		// Section 5: GPU Diagnostic Trap Events
		for ( const ReproGpuDiagEvent& g : gpuDiagEvents_ ) {
			payload.writeU64( g.frameIndex );
			payload.writeU64( g.timestampNs );
			payload.writeU8( static_cast<uint8_t>( g.trapKind ) );
			payload.writeU32( g.dispatchX );
			payload.writeU32( g.dispatchY );
			payload.writeU32( g.dispatchZ );
			payload.writeU32( g.errorCode );
			if ( !payload.writeString( g.passName ) || !payload.writeString( g.shaderFunction ) ||
				 !payload.writeString( g.detailMessage ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge,
													  "TimeTravelReproCapsule",
													  "GPU diagnostic event string exceeds uint32 wire limit" );
			}
		}

		// Section 6: Perfetto Span Summaries
		for ( const ReproPerfettoSpanSummary& p : perfettoSpans_ ) {
			if ( !payload.writeString( p.spanName ) || !payload.writeString( p.category ) ) {
				return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge,
													  "TimeTravelReproCapsule",
													  "Perfetto span string exceeds uint32 wire limit" );
			}
			payload.writeU32( p.invocationCount );
			payload.writeF64( p.minDurationMs );
			payload.writeF64( p.meanDurationMs );
			payload.writeF64( p.p95DurationMs );
			payload.writeF64( p.maxDurationMs );
			payload.writeF64( p.totalDurationMs );
		}

		const uint64_t totalBytes = static_cast<uint64_t>( kReproCapsuleHeaderBytes ) +
									static_cast<uint64_t>( payload.size() );
		if ( totalBytes > cfg_.maxCapsuleBytes() ) {
			return diagErr<std::vector<uint8_t>>( DiagnosticsStatus::CapsuleTooLarge, "TimeTravelReproCapsule",
												  "serialized capsule exceeds max_repro_capsule_mib limit" );
		}

		OrraReproCapsuleHeader hdr{};
		hdr.magic = kReproCapsuleMagic;
		hdr.version = kReproCapsuleVersion;
		hdr.flags = metadata_.userFlags;
		if ( !metadata_.configSnapshotJson.empty() ) {
			hdr.flags |= kReproFlagHasConfigSnapshot;
		}
		if ( !metadata_.activePresetStackIds.empty() ) {
			hdr.flags |= kReproFlagHasPresets;
		}
		if ( !gpuDiagEvents_.empty() ) {
			hdr.flags |= kReproFlagHasGpuTrap;
		}
		if ( !perfettoSpans_.empty() ) {
			hdr.flags |= kReproFlagHasPerfettoSummary;
		}
		if ( droppedFrames_ > 0ull || droppedInputEvents_ > 0ull || droppedBreadcrumbs_ > 0ull ) {
			hdr.flags |= kReproFlagRingWrapped;
		}
		hdr.rngSeed = metadata_.rngSeed;
		hdr.fixedDtNs = metadata_.fixedDtNs;
		hdr.payloadBytes = static_cast<uint64_t>( payload.size() );
		hdr.frameCount = static_cast<uint32_t>( frames_.size() );
		hdr.inputEventCount = static_cast<uint32_t>( inputEvents_.size() );
		hdr.breadcrumbCount = static_cast<uint32_t>( breadcrumbs_.size() );
		hdr.gpuDiagEventCount = static_cast<uint32_t>( gpuDiagEvents_.size() );
		hdr.perfettoSpanCount = static_cast<uint32_t>( perfettoSpans_.size() );
		hdr.reserved0 = 0u;
		hdr.payloadSha256 = engine::persistence::frontier::Sha256::hash( payload.span() );
		hdr.headerCrc32 = detail::computeHeaderCrc32( hdr );

		if ( headerOut != nullptr ) {
			*headerOut = hdr;
		}

		const auto encodedHeader = detail::encodeCapsuleHeader( hdr );
		std::vector<uint8_t> out;
		out.resize( static_cast<size_t>( totalBytes ) );
		std::memcpy( out.data(), encodedHeader.data(), encodedHeader.size() );
		if ( !payload.bytes().empty() ) {
			std::memcpy( out.data() + encodedHeader.size(), payload.bytes().data(), payload.bytes().size() );
		}
		return diagOk<std::vector<uint8_t>>( std::move( out ) );
	}

	[[nodiscard]] static DiagnosticsResult<OrraReproCapsuleHeader>
	inspectHeaderFromBytes( std::span<const uint8_t> bytes ) {
		if ( bytes.size() < kReproCapsuleHeaderBytes ) {
			return diagErr<OrraReproCapsuleHeader>( DiagnosticsStatus::Truncated, "TimeTravelReproCapsule",
													"capsule buffer smaller than 96-byte header" );
		}
		const OrraReproCapsuleHeader hdr = detail::decodeCapsuleHeader( bytes.first( kReproCapsuleHeaderBytes ) );
		if ( hdr.magic != kReproCapsuleMagic ) {
			return diagErr<OrraReproCapsuleHeader>( DiagnosticsStatus::InvalidMagic, "TimeTravelReproCapsule",
													"invalid .orrarepro magic (expected ORRP)" );
		}
		if ( hdr.version != kReproCapsuleVersion ) {
			return diagErr<OrraReproCapsuleHeader>( DiagnosticsStatus::UnsupportedVersion,
													"TimeTravelReproCapsule",
													"unsupported .orrarepro version" );
		}
		return diagOk<OrraReproCapsuleHeader>( hdr );
	}

	[[nodiscard]] static DiagnosticsResult<TimeTravelReproCapsule>
	deserializeFromBytes( std::span<const uint8_t> bytes,
						  const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		if ( !cfg.enabled ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( !cfg.isValid() ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
													"TimeTravelReproCapsule", "invalid config" );
		}
		if ( bytes.size() < kReproCapsuleHeaderBytes ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::Truncated, "TimeTravelReproCapsule",
													"capsule truncated before end of 96-byte header" );
		}

		const OrraReproCapsuleHeader hdr =
			detail::decodeCapsuleHeader( bytes.first( kReproCapsuleHeaderBytes ) );
		if ( hdr.magic != kReproCapsuleMagic ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidMagic, "TimeTravelReproCapsule",
													"invalid .orrarepro magic (expected ORRP)" );
		}
		if ( hdr.version != kReproCapsuleVersion ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::UnsupportedVersion,
													"TimeTravelReproCapsule",
													"unsupported .orrarepro format version" );
		}
		if ( cfg.verifyCrc32AndSha256OnLoad ) {
			const uint32_t expectedCrc = detail::computeHeaderCrc32( hdr );
			if ( expectedCrc != hdr.headerCrc32 ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::HeaderCrcMismatch,
														"TimeTravelReproCapsule",
														"header IEEE-802.3 CRC32 verification failed" );
			}
		}

		const uint64_t maxBytes = cfg.maxCapsuleBytes();
		if ( hdr.payloadBytes > maxBytes ||
			 static_cast<uint64_t>( kReproCapsuleHeaderBytes ) > maxBytes - hdr.payloadBytes ||
			 static_cast<uint64_t>( bytes.size() ) > maxBytes ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::CapsuleTooLarge, "TimeTravelReproCapsule",
													"capsule size exceeds configured max_repro_capsule_mib" );
		}

		const uint64_t expectedTotalBytes =
			static_cast<uint64_t>( kReproCapsuleHeaderBytes ) + hdr.payloadBytes;
		if ( static_cast<uint64_t>( bytes.size() ) < expectedTotalBytes ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::Truncated, "TimeTravelReproCapsule",
													"capsule payload truncated relative to header payloadBytes" );
		}
		if ( static_cast<uint64_t>( bytes.size() ) > expectedTotalBytes ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::TrailingBytes, "TimeTravelReproCapsule",
													"unexpected trailing bytes past header payloadBytes" );
		}

		const std::span<const uint8_t> payloadSpan =
			bytes.subspan( kReproCapsuleHeaderBytes, static_cast<size_t>( hdr.payloadBytes ) );
		if ( cfg.verifyCrc32AndSha256OnLoad ) {
			const Sha256Digest computedSha = engine::persistence::frontier::Sha256::hash( payloadSpan );
			if ( computedSha != hdr.payloadSha256 ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::PayloadSha256Mismatch,
														"TimeTravelReproCapsule",
														"full-payload FIPS 180-4 SHA-256 verification failed" );
			}
		}

		if ( hdr.frameCount > cfg.maxReproRingFrames || hdr.inputEventCount > cfg.maxReproInputEvents ||
			 hdr.breadcrumbCount > cfg.maxReproBreadcrumbs ||
			 hdr.gpuDiagEventCount > cfg.maxReproBreadcrumbs ||
			 hdr.perfettoSpanCount > cfg.maxReproBreadcrumbs ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::CapacityExceeded,
													"TimeTravelReproCapsule",
													"capsule record counts exceed configured limits" );
		}

		if ( hdr.fixedDtNs == 0ull ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
													"TimeTravelReproCapsule",
													"capsule header fixedDtNs must be > 0" );
		}

		detail::ReproBinaryReader reader( payloadSpan );
		TimeTravelReproCapsule out( cfg );
		out.lastHeader_ = hdr;
		out.metadata_.rngSeed = hdr.rngSeed;
		out.metadata_.fixedDtNs = hdr.fixedDtNs;
		out.metadata_.userFlags = hdr.flags & ~( kReproFlagHasConfigSnapshot | kReproFlagHasPresets |
												 kReproFlagHasGpuTrap | kReproFlagHasPerfettoSummary |
												 kReproFlagRingWrapped );

		auto failRead = [&]( std::string_view section ) {
			const DiagnosticsStatus st =
				reader.sawNonFinite() ? DiagnosticsStatus::NonFiniteValue : DiagnosticsStatus::Truncated;
			return diagErr<TimeTravelReproCapsule>( st, "TimeTravelReproCapsule",
													std::string( "failed to decode capsule section: " ) +
														std::string( section ) );
		};

		// Section 1: Metadata
		uint32_t presetCount = 0u;
		if ( !reader.readString( out.metadata_.engineVersion ) ||
			 !reader.readString( out.metadata_.commitSha ) ||
			 !reader.readString( out.metadata_.platformTag ) ||
			 !reader.readString( out.metadata_.capsuleLabel ) ||
			 !reader.readString( out.metadata_.configSnapshotJson ) || !reader.readU32( presetCount ) ) {
			return failRead( "metadata" );
		}
		if ( static_cast<size_t>( presetCount ) > reader.remaining() / 4u ) {
			return failRead( "preset_count" );
		}
		out.metadata_.activePresetStackIds.reserve( presetCount );
		for ( uint32_t i = 0u; i < presetCount; ++i ) {
			std::string presetId;
			if ( !reader.readString( presetId ) ) {
				return failRead( "preset_id" );
			}
			out.metadata_.activePresetStackIds.push_back( std::move( presetId ) );
		}
		if ( !reader.readU64( out.droppedFrames_ ) || !reader.readU64( out.droppedInputEvents_ ) ||
			 !reader.readU64( out.droppedBreadcrumbs_ ) ) {
			return failRead( "dropped_counters" );
		}

		// Section 2: Frame Snapshots
		if ( static_cast<size_t>( hdr.frameCount ) > reader.remaining() / 41u ) {
			return failRead( "frame_count" );
		}
		for ( uint32_t i = 0u; i < hdr.frameCount; ++i ) {
			ReproFrameSnapshot f{};
			uint8_t kfFlag = 0u;
			if ( !reader.readU64( f.frameIndex ) || !reader.readU64( f.simTimeNs ) ||
				 !reader.readU64( f.stateHash64 ) || !reader.readU64( f.vramBytes ) ||
				 !reader.readF32( f.frameTimeMs ) || !reader.readU8( kfFlag ) ||
				 !reader.readByteVector( f.rawStateBytes ) ) {
				return failRead( "frame_snapshot" );
			}
			if ( f.frameTimeMs < 0.0f ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
														"TimeTravelReproCapsule",
														"negative frameTimeMs in capsule" );
			}
			if ( !out.frames_.empty() && f.frameIndex <= out.frames_.back().frameIndex ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
														"TimeTravelReproCapsule",
														"non-monotonic frameIndex sequence in capsule" );
			}
			f.isKeyframe = ( kfFlag != 0u );
			out.frames_.push_back( std::move( f ) );
		}

		// Section 3: Input Events
		if ( static_cast<size_t>( hdr.inputEventCount ) > reader.remaining() / 40u ) {
			return failRead( "input_event_count" );
		}
		for ( uint32_t i = 0u; i < hdr.inputEventCount; ++i ) {
			ReproInputEvent ev{};
			if ( !reader.readU64( ev.frameIndex ) || !reader.readU64( ev.timestampNs ) ||
				 !reader.readU32( ev.deviceId ) || !reader.readU32( ev.controlCode ) ||
				 !reader.readU8( ev.inputKind ) || !reader.readU8( ev.modifiers ) ||
				 !reader.readU16( ev.flags ) || !reader.readF32( ev.valueX ) || !reader.readF32( ev.valueY ) ||
				 !reader.readU32( ev.payloadBits ) ) {
				return failRead( "input_event" );
			}
			out.inputEvents_.push_back( ev );
		}

		// Section 4: FlightRecorder Breadcrumbs
		if ( static_cast<size_t>( hdr.breadcrumbCount ) > reader.remaining() / 37u ) {
			return failRead( "breadcrumb_count" );
		}
		for ( uint32_t i = 0u; i < hdr.breadcrumbCount; ++i ) {
			ReproBreadcrumb b{};
			if ( !reader.readU64( b.sequence ) || !reader.readU64( b.timestampNs ) ||
				 !reader.readU64( b.frameIndex ) || !reader.readU32( b.threadId ) ||
				 !reader.readU8( b.severity ) || !reader.readString( b.category ) ||
				 !reader.readString( b.message ) ) {
				return failRead( "breadcrumb" );
			}
			out.breadcrumbs_.push_back( std::move( b ) );
		}

		// Section 5: GPU Diagnostic Trap Events
		if ( static_cast<size_t>( hdr.gpuDiagEventCount ) > reader.remaining() / 45u ) {
			return failRead( "gpu_diag_event_count" );
		}
		out.gpuDiagEvents_.reserve( hdr.gpuDiagEventCount );
		for ( uint32_t i = 0u; i < hdr.gpuDiagEventCount; ++i ) {
			ReproGpuDiagEvent g{};
			uint8_t kindRaw = 0u;
			if ( !reader.readU64( g.frameIndex ) || !reader.readU64( g.timestampNs ) ||
				 !reader.readU8( kindRaw ) || !reader.readU32( g.dispatchX ) || !reader.readU32( g.dispatchY ) ||
				 !reader.readU32( g.dispatchZ ) || !reader.readU32( g.errorCode ) ||
				 !reader.readString( g.passName ) || !reader.readString( g.shaderFunction ) ||
				 !reader.readString( g.detailMessage ) ) {
				return failRead( "gpu_diag_event" );
			}
			if ( kindRaw > static_cast<uint8_t>( GpuDiagTrapKind::FenceTimeout ) ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
														"TimeTravelReproCapsule",
														"invalid GpuDiagTrapKind value in capsule" );
			}
			g.trapKind = static_cast<GpuDiagTrapKind>( kindRaw );
			out.gpuDiagEvents_.push_back( std::move( g ) );
		}

		// Section 6: Perfetto Span Summaries
		if ( static_cast<size_t>( hdr.perfettoSpanCount ) > reader.remaining() / 52u ) {
			return failRead( "perfetto_span_count" );
		}
		out.perfettoSpans_.reserve( hdr.perfettoSpanCount );
		for ( uint32_t i = 0u; i < hdr.perfettoSpanCount; ++i ) {
			ReproPerfettoSpanSummary p{};
			if ( !reader.readString( p.spanName ) || !reader.readString( p.category ) ||
				 !reader.readU32( p.invocationCount ) || !reader.readF64( p.minDurationMs ) ||
				 !reader.readF64( p.meanDurationMs ) || !reader.readF64( p.p95DurationMs ) ||
				 !reader.readF64( p.maxDurationMs ) || !reader.readF64( p.totalDurationMs ) ) {
				return failRead( "perfetto_span" );
			}
			if ( p.minDurationMs < 0.0 || p.meanDurationMs < 0.0 || p.p95DurationMs < 0.0 ||
				 p.maxDurationMs < 0.0 || p.totalDurationMs < 0.0 ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
														"TimeTravelReproCapsule",
														"negative Perfetto span duration in capsule" );
			}
			out.perfettoSpans_.push_back( std::move( p ) );
		}

		if ( reader.remaining() != 0u ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::TrailingBytes, "TimeTravelReproCapsule",
													"unconsumed trailing bytes inside capsule payload" );
		}

		return diagOk<TimeTravelReproCapsule>( std::move( out ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	writeToFile( const std::filesystem::path& filePath, OrraReproCapsuleHeader* headerOut = nullptr ) const {
		if ( !enabled_ ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( filePath.empty() || filePath.filename().empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelReproCapsule",
											  "output capsule path must not be empty" );
		}
		auto bytesRes = serializeToBytes( headerOut );
		if ( !bytesRes ) {
			return diagErr<engine::fx::Unit>( std::move( bytesRes ).error() );
		}
		const std::vector<uint8_t>& blob = bytesRes.value();

		engine::persistence::frontier::AtomicSaveJournalConfig atomicCfg{};
		atomicCfg.maxPayloadBytes = cfg_.maxCapsuleBytes();
		try {
			engine::persistence::frontier::publishAtomicFile(
				filePath, std::span<const uint8_t>( blob.data(), blob.size() ),
				engine::persistence::frontier::FileDisposition::Replace, atomicCfg );
		} catch ( const std::length_error& ex ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::CapsuleTooLarge, filePath.string(), ex.what() );
		} catch ( const std::invalid_argument& ex ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, filePath.string(), ex.what() );
		} catch ( const std::exception& ex ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::IoError, filePath.string(), ex.what() );
		}
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] static DiagnosticsResult<TimeTravelReproCapsule>
	readFromFile( const std::filesystem::path& filePath,
				  const AssetProvenanceAndTimeTravelReproConfig& cfg ) {
		if ( !cfg.enabled ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::Disabled, "", "disabled" );
		}
		if ( !cfg.isValid() ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::InvalidArgument,
													"TimeTravelReproCapsule", "invalid config" );
		}
		std::error_code ec;
		if ( !std::filesystem::exists( filePath, ec ) || !std::filesystem::is_regular_file( filePath, ec ) ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::IoError, filePath.string(),
													"capsule file does not exist or is not a regular file" );
		}
		const uint64_t fileSize = std::filesystem::file_size( filePath, ec );
		if ( ec ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::IoError, filePath.string(),
													"failed to query capsule file size" );
		}
		if ( fileSize > cfg.maxCapsuleBytes() ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::CapsuleTooLarge, filePath.string(),
													"capsule file size exceeds max_repro_capsule_mib" );
		}

		std::ifstream ifs( filePath, std::ios::binary );
		if ( !ifs ) {
			return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::IoError, filePath.string(),
													"failed to open capsule file for reading" );
		}
		std::vector<uint8_t> bytes( static_cast<size_t>( fileSize ) );
		if ( fileSize > 0ull ) {
			ifs.read( reinterpret_cast<char*>( bytes.data() ), static_cast<std::streamsize>( fileSize ) );
			if ( !ifs || static_cast<uint64_t>( ifs.gcount() ) != fileSize ) {
				return diagErr<TimeTravelReproCapsule>( DiagnosticsStatus::IoError, filePath.string(),
														"short read while loading capsule file" );
			}
		}
		return deserializeFromBytes( bytes, cfg );
	}

	[[nodiscard]] static std::string formatBisectSpecJson( const ReproBisectSpec& spec ) {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": 1,\n";
		oss << "  \"bisect_engine\": \"OrraDagBisectEngine\",\n";
		oss << "  \"target_metric\": \"" << detail::escapeJsonString( spec.targetMetric ) << "\",\n";
		oss << "  \"failing_frame_index\": " << spec.failingFrameIndex << ",\n";
		oss << "  \"capsule_path\": \"" << detail::escapeJsonString( spec.capsulePath ) << "\",\n";
		oss << "  \"preset_stack\": [";
		for ( size_t i = 0u; i < spec.presetStackIds.size(); ++i ) {
			if ( i > 0u ) {
				oss << ", ";
			}
			oss << "\"" << detail::escapeJsonString( spec.presetStackIds[i] ) << "\"";
		}
		oss << "],\n";
		oss << "  \"rng_seed\": " << spec.rngSeed << ",\n";
		oss << "  \"rng_seed_hex\": \"" << detail::hexU64( spec.rngSeed ) << "\",\n";
		oss << "  \"fixed_dt_ns\": " << spec.fixedDtNs << ",\n";
		oss << "  \"engine_version\": \"" << detail::escapeJsonString( spec.engineVersion ) << "\",\n";
		oss << "  \"commit_sha\": \"" << detail::escapeJsonString( spec.commitSha ) << "\",\n";
		oss << "  \"platform_tag\": \"" << detail::escapeJsonString( spec.platformTag ) << "\",\n";
		oss << "  \"expected_state_hash_hex\": \"" << detail::hexU64( spec.expectedStateHash64 ) << "\",\n";
		oss << "  \"observed_state_hash_hex\": \"" << detail::hexU64( spec.observedStateHash64 ) << "\",\n";
		oss << "  \"observed_frame_time_ms\": " << detail::formatJsonDouble( spec.observedFrameTimeMs )
			<< ",\n";
		oss << "  \"observed_vram_bytes\": " << spec.observedVramBytes << ",\n";
		oss << "  \"gpu_trap_count\": " << spec.gpuTrapCount << ",\n";
		oss << "  \"metric_gate\": {\n";
		oss << "    \"max_latency_regression_pct\": "
			<< detail::formatJsonDouble( spec.maxLatencyRegressionPct ) << ",\n";
		oss << "    \"welch_alpha\": " << detail::formatJsonDouble( spec.welchAlpha ) << ",\n";
		oss << "    \"max_vram_regression_bytes\": " << spec.maxVramRegressionBytes << ",\n";
		oss << "    \"max_flip_regression\": " << detail::formatJsonDouble( spec.maxFlipRegression ) << ",\n";
		oss << "    \"require_zero_canary_failures\": "
			<< ( spec.requireZeroCanaryFailures ? "true" : "false" ) << ",\n";
		oss << "    \"min_samples_per_revision\": " << spec.minSamplesPerRevision << "\n";
		oss << "  }\n";
		oss << "}\n";
		return oss.str();
	}

	[[nodiscard]] ReproBisectSpec buildBisectSpec( std::string_view targetMetric, uint64_t failingFrameIndex,
												   std::string_view capsulePath,
												   uint64_t expectedHash64 = 0ull,
												   uint64_t observedHash64 = 0ull ) const {
		ReproBisectSpec spec{};
		spec.targetMetric =
			targetMetric.empty() ? std::string( "determinism_state_hash" ) : std::string( targetMetric );
		spec.failingFrameIndex = failingFrameIndex;
		spec.capsulePath = std::string( capsulePath );
		spec.presetStackIds = metadata_.activePresetStackIds;
		spec.rngSeed = metadata_.rngSeed;
		spec.fixedDtNs = metadata_.fixedDtNs;
		spec.engineVersion = metadata_.engineVersion;
		spec.commitSha = metadata_.commitSha;
		spec.platformTag = metadata_.platformTag;
		spec.expectedStateHash64 = expectedHash64;
		spec.observedStateHash64 = observedHash64;
		spec.gpuTrapCount = static_cast<uint32_t>( gpuDiagEvents_.size() );

		for ( const ReproFrameSnapshot& f : frames_ ) {
			if ( f.frameIndex == failingFrameIndex ) {
				if ( spec.expectedStateHash64 == 0ull ) {
					spec.expectedStateHash64 = f.stateHash64;
				}
				spec.observedFrameTimeMs = static_cast<double>( f.frameTimeMs );
				spec.observedVramBytes = f.vramBytes;
				break;
			}
		}
		return spec;
	}

	[[nodiscard]] std::string exportBisectSpecJson( std::string_view targetMetric, uint64_t failingFrameIndex,
													std::string_view capsulePath ) const {
		return formatBisectSpecJson( buildBisectSpec( targetMetric, failingFrameIndex, capsulePath ) );
	}
};

// ============================================================================
// 3. TimeTravelScrubber (Forward/Backward Keyframe Seek + Bit-Exact Replay)
// ============================================================================

class TimeTravelScrubber {
public:
	using StateHashCallback = std::function<uint64_t( std::span<const uint8_t> )>;
	using StepCallback = std::function<bool( const ScrubStepContext& ctx,
											 std::span<const uint8_t> prevStateBytes,
											 std::vector<uint8_t>& outNextStateBytes )>;

private:
	struct FrameInputSpan {
		size_t offset = 0u;
		size_t count = 0u;
	};

	const TimeTravelReproCapsule* capsule_ = nullptr;
	std::vector<ReproInputEvent> sortedInputs_{};
	std::vector<FrameInputSpan> inputSpansByFramePos_{};
	StateHashCallback hashFn_{};

	size_t currentPos_ = 0u;
	uint64_t currentFrameIndex_ = 0ull;
	uint64_t currentSimTimeNs_ = 0ull;
	uint64_t currentStateHash64_ = 0ull;
	std::vector<uint8_t> currentStateBytes_{};
	uint32_t lastReplayStepsExecuted_ = 0u;

	[[nodiscard]] uint64_t computeHash( std::span<const uint8_t> stateBytes ) const {
		if ( hashFn_ ) {
			return hashFn_( stateBytes );
		}
		return computeReproStateHash64( stateBytes );
	}

	[[nodiscard]] std::span<const ReproInputEvent> inputsForFramePosition( size_t framePos ) const noexcept {
		if ( framePos >= inputSpansByFramePos_.size() ) {
			return {};
		}
		const FrameInputSpan sp = inputSpansByFramePos_[framePos];
		if ( sp.count == 0u || sp.offset + sp.count > sortedInputs_.size() ) {
			return {};
		}
		return std::span<const ReproInputEvent>( sortedInputs_.data() + sp.offset, sp.count );
	}

	[[nodiscard]] size_t findFramePosition( uint64_t targetFrameIndex ) const noexcept {
		if ( capsule_ == nullptr ) {
			return std::numeric_limits<size_t>::max();
		}
		const auto& frames = capsule_->frames();
		auto it = std::lower_bound( frames.begin(), frames.end(), targetFrameIndex,
									[]( const ReproFrameSnapshot& f, uint64_t idx ) {
										return f.frameIndex < idx;
									} );
		if ( it == frames.end() || it->frameIndex != targetFrameIndex ) {
			return std::numeric_limits<size_t>::max();
		}
		return static_cast<size_t>( it - frames.begin() );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	replayRangeToPosition( size_t startKeyframePos, size_t targetPos, const StepCallback& stepFn ) {
		const auto& frames = capsule_->frames();
		if ( startKeyframePos > targetPos || targetPos >= frames.size() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::FrameOutOfRange, "TimeTravelScrubber",
											  "invalid replay frame range" );
		}
		if ( !frames[startKeyframePos].isKeyframe || frames[startKeyframePos].rawStateBytes.empty() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelScrubber",
											  "start frame is not a valid keyframe with raw state bytes" );
		}

		std::vector<uint8_t> state = frames[startKeyframePos].rawStateBytes;
		std::vector<uint8_t> nextState;
		uint32_t steps = 0u;

		for ( size_t idx = startKeyframePos + 1u; idx <= targetPos; ++idx ) {
			if ( !stepFn ) {
				return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelScrubber",
												  "step callback is required for deterministic replay" );
			}
			ScrubStepContext ctx{};
			ctx.fromFrameIndex = frames[idx - 1u].frameIndex;
			ctx.targetFrameIndex = frames[idx].frameIndex;
			ctx.simTimeNs = frames[idx].simTimeNs;
			ctx.fixedDtNs = capsule_->metadata().fixedDtNs;
			ctx.rngSeed = capsule_->metadata().rngSeed;
			ctx.inputsForTargetFrame = inputsForFramePosition( idx );

			nextState.clear();
			if ( !stepFn( ctx, state, nextState ) ) {
				return diagErr<engine::fx::Unit>( DiagnosticsStatus::ReplayDiverged, "TimeTravelScrubber",
												  "step callback returned false during replay" );
			}
			state.swap( nextState );
			++steps;
		}

		currentPos_ = targetPos;
		currentFrameIndex_ = frames[targetPos].frameIndex;
		currentSimTimeNs_ = frames[targetPos].simTimeNs;
		currentStateBytes_ = std::move( state );
		currentStateHash64_ = computeHash( currentStateBytes_ );
		lastReplayStepsExecuted_ = steps;
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	TimeTravelScrubber() noexcept = default;

	explicit TimeTravelScrubber( const TimeTravelReproCapsule& capsule, StateHashCallback hashFn = {} ) {
		(void)attach( capsule, std::move( hashFn ) );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> attach( const TimeTravelReproCapsule& capsule,
															  StateHashCallback hashFn = {} ) {
		if ( capsule.frames().empty() ) {
			capsule_ = nullptr;
			sortedInputs_.clear();
			inputSpansByFramePos_.clear();
			currentStateBytes_.clear();
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
											  "cannot attach scrubber to capsule with zero frames" );
		}
		capsule_ = &capsule;
		hashFn_ = std::move( hashFn );

		sortedInputs_.assign( capsule.inputEvents().begin(), capsule.inputEvents().end() );
		std::stable_sort( sortedInputs_.begin(), sortedInputs_.end(),
						  []( const ReproInputEvent& a, const ReproInputEvent& b ) {
							  return a.frameIndex < b.frameIndex;
						  } );

		const auto& frames = capsule.frames();
		inputSpansByFramePos_.assign( frames.size(), FrameInputSpan{} );
		size_t inputCursor = 0u;
		for ( size_t fPos = 0u; fPos < frames.size(); ++fPos ) {
			const uint64_t fIdx = frames[fPos].frameIndex;
			while ( inputCursor < sortedInputs_.size() && sortedInputs_[inputCursor].frameIndex < fIdx ) {
				++inputCursor;
			}
			const size_t start = inputCursor;
			while ( inputCursor < sortedInputs_.size() && sortedInputs_[inputCursor].frameIndex == fIdx ) {
				++inputCursor;
			}
			inputSpansByFramePos_[fPos] = FrameInputSpan{ start, inputCursor - start };
		}

		currentPos_ = 0u;
		currentFrameIndex_ = frames[0].frameIndex;
		currentSimTimeNs_ = frames[0].simTimeNs;
		currentStateBytes_ = frames[0].rawStateBytes;
		currentStateHash64_ = frames[0].stateHash64;
		lastReplayStepsExecuted_ = 0u;
		return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] bool isAttached() const noexcept { return capsule_ != nullptr && !capsule_->frames().empty(); }
	[[nodiscard]] uint64_t currentFrameIndex() const noexcept { return currentFrameIndex_; }
	[[nodiscard]] uint64_t currentSimTimeNs() const noexcept { return currentSimTimeNs_; }
	[[nodiscard]] uint64_t currentStateHash64() const noexcept { return currentStateHash64_; }
	[[nodiscard]] std::span<const uint8_t> currentStateBytes() const noexcept { return currentStateBytes_; }
	[[nodiscard]] uint32_t lastReplayStepsExecuted() const noexcept { return lastReplayStepsExecuted_; }

	[[nodiscard]] uint64_t firstFrameIndex() const noexcept {
		return isAttached() ? capsule_->frames().front().frameIndex : 0ull;
	}

	[[nodiscard]] uint64_t lastFrameIndex() const noexcept {
		return isAttached() ? capsule_->frames().back().frameIndex : 0ull;
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> seekFrame( uint64_t targetFrameIndex,
																 const StepCallback& stepFn = {} ) {
		if ( !isAttached() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
											  "scrubber is not attached to a non-empty capsule" );
		}
		const size_t targetPos = findFramePosition( targetFrameIndex );
		if ( targetPos == std::numeric_limits<size_t>::max() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::FrameOutOfRange, "TimeTravelScrubber",
											  "requested frameIndex is outside captured capsule range" );
		}

		const auto& frames = capsule_->frames();
		if ( frames[targetPos].isKeyframe && !frames[targetPos].rawStateBytes.empty() ) {
			currentPos_ = targetPos;
			currentFrameIndex_ = frames[targetPos].frameIndex;
			currentSimTimeNs_ = frames[targetPos].simTimeNs;
			currentStateBytes_ = frames[targetPos].rawStateBytes;
			currentStateHash64_ = frames[targetPos].stateHash64;
			lastReplayStepsExecuted_ = 0u;
			return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}

		// Sparse keyframe seek: locate nearest prior keyframe <= targetPos and replay deterministically.
		size_t kfPos = targetPos;
		bool foundKf = false;
		while ( true ) {
			if ( frames[kfPos].isKeyframe && !frames[kfPos].rawStateBytes.empty() ) {
				foundKf = true;
				break;
			}
			if ( kfPos == 0u ) {
				break;
			}
			--kfPos;
		}
		if ( !foundKf ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::InvalidArgument, "TimeTravelScrubber",
											  "no prior keyframe exists before requested frame" );
		}
		return replayRangeToPosition( kfPos, targetPos, stepFn );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit>
	seekFrameViaReplay( uint64_t targetFrameIndex, const StepCallback& stepFn,
						bool forceFromFirstKeyframe = false ) {
		if ( !isAttached() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
											  "scrubber is not attached to a non-empty capsule" );
		}
		const size_t targetPos = findFramePosition( targetFrameIndex );
		if ( targetPos == std::numeric_limits<size_t>::max() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::FrameOutOfRange, "TimeTravelScrubber",
											  "requested frameIndex is outside captured capsule range" );
		}
		const auto& frames = capsule_->frames();
		size_t kfPos = 0u;
		if ( !forceFromFirstKeyframe && targetPos > 0u ) {
			size_t search = targetPos - 1u;
			while ( true ) {
				if ( frames[search].isKeyframe && !frames[search].rawStateBytes.empty() ) {
					kfPos = search;
					break;
				}
				if ( search == 0u ) {
					break;
				}
				--search;
			}
		}
		return replayRangeToPosition( kfPos, targetPos, stepFn );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> stepForward( const StepCallback& stepFn = {} ) {
		if ( !isAttached() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
											  "scrubber is not attached to a non-empty capsule" );
		}
		const auto& frames = capsule_->frames();
		if ( currentPos_ + 1u >= frames.size() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::FrameOutOfRange, "TimeTravelScrubber",
											  "already at last captured frame" );
		}
		const size_t nextPos = currentPos_ + 1u;
		if ( stepFn ) {
			ScrubStepContext ctx{};
			ctx.fromFrameIndex = frames[currentPos_].frameIndex;
			ctx.targetFrameIndex = frames[nextPos].frameIndex;
			ctx.simTimeNs = frames[nextPos].simTimeNs;
			ctx.fixedDtNs = capsule_->metadata().fixedDtNs;
			ctx.rngSeed = capsule_->metadata().rngSeed;
			ctx.inputsForTargetFrame = inputsForFramePosition( nextPos );

			std::vector<uint8_t> nextState;
			if ( !stepFn( ctx, currentStateBytes_, nextState ) ) {
				return diagErr<engine::fx::Unit>( DiagnosticsStatus::ReplayDiverged, "TimeTravelScrubber",
												  "step callback returned false during stepForward" );
			}
			currentPos_ = nextPos;
			currentFrameIndex_ = frames[nextPos].frameIndex;
			currentSimTimeNs_ = frames[nextPos].simTimeNs;
			currentStateBytes_ = std::move( nextState );
			currentStateHash64_ = computeHash( currentStateBytes_ );
			lastReplayStepsExecuted_ = 1u;
			return diagOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		return seekFrame( frames[nextPos].frameIndex );
	}

	[[nodiscard]] DiagnosticsResult<engine::fx::Unit> stepBackward( const StepCallback& stepFn = {} ) {
		if ( !isAttached() ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
											  "scrubber is not attached to a non-empty capsule" );
		}
		if ( currentPos_ == 0u ) {
			return diagErr<engine::fx::Unit>( DiagnosticsStatus::FrameOutOfRange, "TimeTravelScrubber",
											  "already at first captured frame" );
		}
		const auto& frames = capsule_->frames();
		return seekFrame( frames[currentPos_ - 1u].frameIndex, stepFn );
	}

	[[nodiscard]] DiagnosticsResult<ReplayVerificationReport>
	verifyBitExactReplay( const StepCallback& stepFn ) const {
		if ( !isAttached() ) {
			return diagErr<ReplayVerificationReport>( DiagnosticsStatus::EmptyCapsule, "TimeTravelScrubber",
													  "scrubber is not attached to a non-empty capsule" );
		}
		if ( !stepFn ) {
			return diagErr<ReplayVerificationReport>( DiagnosticsStatus::InvalidArgument, "TimeTravelScrubber",
													  "stepFn is required for verifyBitExactReplay" );
		}
		const auto& frames = capsule_->frames();
		if ( !frames[0].isKeyframe || frames[0].rawStateBytes.empty() ) {
			return diagErr<ReplayVerificationReport>( DiagnosticsStatus::InvalidArgument, "TimeTravelScrubber",
													  "initial frame 0 must be a keyframe with raw state bytes" );
		}

		ReplayVerificationReport report{};
		const uint64_t initialHash = computeHash( frames[0].rawStateBytes );
		if ( initialHash != frames[0].stateHash64 ) {
			report.bitExact = false;
			report.diverged = true;
			report.firstDivergentFrame = frames[0].frameIndex;
			report.expectedHash64 = frames[0].stateHash64;
			report.observedHash64 = initialHash;
			report.framesVerified = 0u;
			report.totalFramesChecked = 1u;
			report.detailMessage = "initial keyframe hash mismatch at frame " +
								   std::to_string( frames[0].frameIndex );
			return diagOk<ReplayVerificationReport>( std::move( report ) );
		}

		std::vector<uint8_t> state = frames[0].rawStateBytes;
		std::vector<uint8_t> nextState;

		for ( size_t idx = 1u; idx < frames.size(); ++idx ) {
			ScrubStepContext ctx{};
			ctx.fromFrameIndex = frames[idx - 1u].frameIndex;
			ctx.targetFrameIndex = frames[idx].frameIndex;
			ctx.simTimeNs = frames[idx].simTimeNs;
			ctx.fixedDtNs = capsule_->metadata().fixedDtNs;
			ctx.rngSeed = capsule_->metadata().rngSeed;
			ctx.inputsForTargetFrame = inputsForFramePosition( idx );

			nextState.clear();
			const bool stepOk = stepFn( ctx, state, nextState );
			const uint64_t obsHash = stepOk ? computeHash( nextState ) : 0ull;
			const bool hashMatches = stepOk && ( obsHash == frames[idx].stateHash64 );
			const bool bytesMatch = !frames[idx].isKeyframe || frames[idx].rawStateBytes.empty() ||
									( nextState == frames[idx].rawStateBytes );

			if ( !hashMatches || !bytesMatch ) {
				report.bitExact = false;
				report.diverged = true;
				report.firstDivergentFrame = frames[idx].frameIndex;
				report.expectedHash64 = frames[idx].stateHash64;
				report.observedHash64 = obsHash;
				report.framesVerified = static_cast<uint32_t>( idx );
				report.totalFramesChecked = static_cast<uint32_t>( idx + 1u );
				report.detailMessage = "nondeterministic divergence detected at frame " +
									   std::to_string( frames[idx].frameIndex ) + " (expected " +
									   detail::hexU64( frames[idx].stateHash64 ) + ", observed " +
									   detail::hexU64( obsHash ) + ")";
				return diagOk<ReplayVerificationReport>( std::move( report ) );
			}
			state.swap( nextState );
		}

		report.bitExact = true;
		report.diverged = false;
		report.firstDivergentFrame = std::nullopt;
		report.expectedHash64 = frames.back().stateHash64;
		report.observedHash64 = frames.back().stateHash64;
		report.framesVerified = static_cast<uint32_t>( frames.size() );
		report.totalFramesChecked = static_cast<uint32_t>( frames.size() );
		report.detailMessage = "bit-exact deterministic replay verified across all " +
							   std::to_string( frames.size() ) + " frames";
		return diagOk<ReplayVerificationReport>( std::move( report ) );
	}

	[[nodiscard]] ReproBisectSpec
	buildBisectSpec( std::string_view targetMetric, uint64_t failingFrameIndex, std::string_view capsulePath,
					 const ReplayVerificationReport* replayReport = nullptr ) const {
		if ( !isAttached() ) {
			ReproBisectSpec emptySpec{};
			emptySpec.targetMetric = std::string( targetMetric );
			emptySpec.failingFrameIndex = failingFrameIndex;
			emptySpec.capsulePath = std::string( capsulePath );
			return emptySpec;
		}
		const uint64_t expHash = ( replayReport != nullptr ) ? replayReport->expectedHash64 : 0ull;
		const uint64_t obsHash = ( replayReport != nullptr ) ? replayReport->observedHash64 : 0ull;
		return capsule_->buildBisectSpec( targetMetric, failingFrameIndex, capsulePath, expHash, obsHash );
	}

	[[nodiscard]] std::string
	exportBisectSpecJson( std::string_view targetMetric, uint64_t failingFrameIndex,
						  std::string_view capsulePath,
						  const ReplayVerificationReport* replayReport = nullptr ) const {
		return TimeTravelReproCapsule::formatBisectSpecJson(
			buildBisectSpec( targetMetric, failingFrameIndex, capsulePath, replayReport ) );
	}

	[[nodiscard]] std::string
	exportBisectSpecJson( const ReplayVerificationReport& replayReport, std::string_view capsulePath,
						  std::string_view targetMetric = "determinism_state_hash" ) const {
		const uint64_t failingFrame = replayReport.firstDivergentFrame.value_or( currentFrameIndex_ );
		return exportBisectSpecJson( targetMetric, failingFrame, capsulePath, &replayReport );
	}
};

} // namespace engine::persistence::diagnostics

#endif // ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_HPP_INCLUDED
