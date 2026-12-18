#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_H_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, ABI constants, and the fixed-capacity
// lockless live `ran` ModuleUseRegistry for Engine module adoption telemetry and
// Apple Silicon platform capability contracts.
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with
// -Wall -Wextra -Werror.

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::core::platform {

// Immutable ABI / structural constants (operational policy values load strictly
// from Core/Diagnostics/module_adoption_and_platform_config.json).
inline constexpr uint32_t kModuleAdoptionSchemaVersion = 1u;
inline constexpr uint32_t kModuleUseRegistryCapacity = 1024u;
inline constexpr uint32_t kModuleIdMaxBytes = 128u;
inline constexpr uint32_t kAdoptionLevelCount = 6u;
inline constexpr uint32_t kInvalidSlotIndex = 0xFFFFFFFFu;

static_assert( ( kModuleUseRegistryCapacity & ( kModuleUseRegistryCapacity - 1u ) ) == 0u,
			   "kModuleUseRegistryCapacity must be a power of two" );

// ============================================================================
// 1. Authoritative Computed Adoption Levels & Three-Valued Evidence
//    Ordered weakest -> strongest: none < included < compiled < linked < configured < ran
// ============================================================================

enum class AdoptionLevel : uint8_t {
	None = 0u,
	Included = 1u,
	Compiled = 2u,
	Linked = 3u,
	Configured = 4u,
	Ran = 5u,
};

[[nodiscard]] constexpr uint8_t adoptionLevelRank( AdoptionLevel level ) noexcept {
	return static_cast<uint8_t>( level );
}

[[nodiscard]] constexpr std::string_view adoptionLevelName( AdoptionLevel level ) noexcept {
	switch ( level ) {
		case AdoptionLevel::None:
			return "none";
		case AdoptionLevel::Included:
			return "included";
		case AdoptionLevel::Compiled:
			return "compiled";
		case AdoptionLevel::Linked:
			return "linked";
		case AdoptionLevel::Configured:
			return "configured";
		case AdoptionLevel::Ran:
			return "ran";
	}
	return "none";
}

enum class EvidenceState : uint8_t {
	Unknown = 0u,
	False = 1u,
	True = 2u,
};

[[nodiscard]] constexpr std::string_view evidenceStateName( EvidenceState state ) noexcept {
	switch ( state ) {
		case EvidenceState::Unknown:
			return "null";
		case EvidenceState::False:
			return "false";
		case EvidenceState::True:
			return "true";
	}
	return "null";
}

// ============================================================================
// 2. Platform Capability Bitmask & Mach-O Parser Status Codes
// ============================================================================

enum class PlatformCapabilityFlag : uint32_t {
	None = 0u,
	MacOsVersion = 1u << 0u,
	MetalDeviceAvailable = 1u << 1u,
	AppleGpuFamily = 1u << 2u,
	Metal31 = 1u << 3u,
	SimdgroupMatrix = 1u << 4u,
	StageBoundaryCounters = 1u << 5u,
	TimestampCounterSet = 1u << 6u,
	UnifiedMemory = 1u << 7u,
	Raytracing = 1u << 8u,
	HardwareRaytracingIntersector = 1u << 9u,
};

// Centralized ray-tracing policy vs. capability vs. active backend distinction.
// Apple Silicon separates Metal compute ray-tracing API (Apple6+/7+ `device.supportsRaytracing`)
// from the dedicated Apple9+ hardware ray-tracing intersector (Metal Feature Set Tables;
// Apple Tech Talk 111373, 15m54s). Software traversal remains independently usable.
enum class RayTracingBackendPolicy : uint8_t {
	Disabled = 0u,
	SoftwareOnly = 1u,
	HardwareOptIn = 2u,
	HardwareRequired = 3u,
};

enum class ActiveRayTracingBackend : uint8_t {
	None = 0u,
	Software = 1u,
	MetalComputeRayApi = 2u,
	HardwareIntersector = 3u,
};

struct RayTracingResolution {
	ActiveRayTracingBackend backend = ActiveRayTracingBackend::None;
	bool satisfied = true;
	bool usedHardwareIntersector = false;
	bool usedMetalRayApi = false;
	bool usedSoftwareFallback = false;
};

[[nodiscard]] constexpr uint32_t capabilityBit( PlatformCapabilityFlag flag ) noexcept {
	return static_cast<uint32_t>( flag );
}

enum class MachOParseStatus : uint8_t {
	Ok = 0u,
	FileNotFound = 1u,
	ReadError = 2u,
	InvalidMagic = 3u,
	Truncated = 4u,
	NoSymtab = 5u,
	UnsupportedArch = 6u,
};

[[nodiscard]] constexpr std::string_view machOParseStatusName( MachOParseStatus status ) noexcept {
	switch ( status ) {
		case MachOParseStatus::Ok:
			return "Ok";
		case MachOParseStatus::FileNotFound:
			return "FileNotFound";
		case MachOParseStatus::ReadError:
			return "ReadError";
		case MachOParseStatus::InvalidMagic:
			return "InvalidMagic";
		case MachOParseStatus::Truncated:
			return "Truncated";
		case MachOParseStatus::NoSymtab:
			return "NoSymtab";
		case MachOParseStatus::UnsupportedArch:
			return "UnsupportedArch";
	}
	return "Unknown";
}

// ============================================================================
// 3. Trivially-Copyable Telemetry & Topology PODs
// ============================================================================

struct OsVersionPod {
	uint32_t major = 0u;
	uint32_t minor = 0u;
	uint32_t patch = 0u;
	uint32_t deploymentTargetEncoded = 0u;
	uint32_t deploymentTargetMajor = 0u;
	uint32_t deploymentTargetMinor = 0u;
	uint32_t deploymentTargetPatch = 0u;
	uint32_t pad0 = 0u;

	[[nodiscard]] constexpr bool operator==( const OsVersionPod& ) const noexcept = default;
};

struct CpuTopology {
	uint32_t perfCoreCount = 0u;
	uint32_t effCoreCount = 0u;
	uint32_t totalPhysicalCores = 0u;
	uint32_t totalLogicalCores = 0u;
	uint32_t cacheLineBytes = 0u;
	uint32_t l1DataCacheBytes = 0u;
	uint32_t l2PerfCacheBytes = 0u;
	uint32_t l2EffCacheBytes = 0u;
	uint64_t physicalMemoryBytes = 0ull;
	uint32_t renderEncodeThreads = 0u;
	uint32_t simWorkerThreads = 0u;
	uint32_t ioWorkerThreads = 0u;
	uint32_t compileWorkerThreads = 0u;
	bool heterogeneousAppleSilicon = false;
	uint8_t pad[7]{};

	[[nodiscard]] constexpr bool operator==( const CpuTopology& ) const noexcept = default;
};

struct PlatformCapabilitiesPod {
	OsVersionPod osVersion{};
	uint32_t detectedAppleGpuFamily = 0u;
	uint32_t capabilityMask = 0u;
	uint64_t recommendedMaxWorkingSetBytes = 0ull;
	uint64_t maxBufferLengthBytes = 0ull;
	uint32_t maxThreadsPerThreadgroupX = 0u;
	uint32_t maxThreadsPerThreadgroupY = 0u;
	uint32_t maxThreadsPerThreadgroupZ = 0u;
	uint32_t pad0 = 0u;
	bool hasMetalDevice = false;
	bool supportsMetal3 = false;
	bool supportsMetal31 = false;
	bool supportsSimdgroupMatrix = false;
	bool supportsStageBoundaryCounters = false;
	bool supportsTimestampCounterSet = false;
	bool hasUnifiedMemory = false;
	bool supportsRaytracing = false; // Metal ray-tracing API (Apple6+/7+ compute or Apple9+ hardware)
	bool supportsHardwareRaytracingIntersector = false; // Dedicated Apple9+ hardware ray intersector

	[[nodiscard]] constexpr bool operator==( const PlatformCapabilitiesPod& ) const noexcept = default;
};

struct ModuleUseStatsPod {
	uint32_t activeSlots = 0u;
	uint32_t capacity = kModuleUseRegistryCapacity;
	uint64_t totalMarks = 0ull;
	uint64_t overflowDrops = 0ull;

	[[nodiscard]] constexpr bool operator==( const ModuleUseStatsPod& ) const noexcept = default;
};

struct AdoptionCountsPod {
	uint32_t totalModules = 0u;
	uint32_t levelNone = 0u;
	uint32_t levelIncluded = 0u;
	uint32_t levelCompiled = 0u;
	uint32_t levelLinked = 0u;
	uint32_t levelConfigured = 0u;
	uint32_t levelRan = 0u;
	uint32_t pad0 = 0u;

	constexpr void record( AdoptionLevel level ) noexcept {
		++totalModules;
		switch ( level ) {
			case AdoptionLevel::None:
				++levelNone;
				break;
			case AdoptionLevel::Included:
				++levelIncluded;
				break;
			case AdoptionLevel::Compiled:
				++levelCompiled;
				break;
			case AdoptionLevel::Linked:
				++levelLinked;
				break;
			case AdoptionLevel::Configured:
				++levelConfigured;
				break;
			case AdoptionLevel::Ran:
				++levelRan;
				break;
		}
	}

	[[nodiscard]] constexpr uint32_t reachedCount() const noexcept {
		return totalModules - levelNone;
	}

	[[nodiscard]] constexpr bool operator==( const AdoptionCountsPod& ) const noexcept = default;
};

static_assert( std::is_trivially_copyable_v<OsVersionPod> );
static_assert( std::is_trivially_copyable_v<CpuTopology> );
static_assert( std::is_trivially_copyable_v<PlatformCapabilitiesPod> );
static_assert( std::is_trivially_copyable_v<ModuleUseStatsPod> );
static_assert( std::is_trivially_copyable_v<AdoptionCountsPod> );

// ============================================================================
// 4. Zero-Overhead Lockless Live `ran` Module Use-Mark Registry
// ============================================================================

namespace detail::use_registry {

inline constexpr uint64_t kFnvOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnvPrime64 = 1099511628211ull;

[[nodiscard]] inline uint64_t hashModuleId64( std::string_view text ) noexcept {
	uint64_t h = kFnvOffsetBasis64;
	for ( const unsigned char ch : text ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
	h ^= static_cast<uint64_t>( text.size() ) * 0x9e3779b97f4a7c15ull;
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	return h == 0ull ? 1ull : h;
}

inline void appendEscapedJsonString( std::string& out, std::string_view text ) {
	out.push_back( '"' );
	static constexpr char kHexDigits[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
	};
	for ( const unsigned char ch : text ) {
		switch ( ch ) {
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
				if ( ch < 0x20u ) {
					out.append( "\\u00" );
					out.push_back( kHexDigits[( ch >> 4u ) & 0xFu] );
					out.push_back( kHexDigits[ch & 0xFu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

} // namespace detail::use_registry

class ModuleUseRegistry {
public:
	static constexpr uint32_t kSlotEmpty = 0u;
	static constexpr uint32_t kSlotClaiming = 1u;
	static constexpr uint32_t kSlotReady = 2u;

	struct alignas( 64 ) Slot {
		std::atomic<uint32_t> state{ kSlotEmpty };
		std::atomic<uint8_t> marked{ 0u };
		uint8_t pad0 = 0u;
		uint16_t length = 0u;
		std::atomic<uint64_t> hitCount{ 0ull };
		uint64_t hash = 0ull;
		char id[kModuleIdMaxBytes]{};
	};

private:
	std::array<Slot, kModuleUseRegistryCapacity> slots_{};
	std::atomic<uint32_t> capacityLimit_{ kModuleUseRegistryCapacity };
	std::atomic<uint32_t> activeSlots_{ 0u };
	std::atomic<uint64_t> totalMarks_{ 0ull };
	std::atomic<uint64_t> overflowDrops_{ 0ull };
	std::atomic<uint32_t> resetEpoch_{ 1u };

	[[nodiscard]] static size_t clampLen( std::string_view id ) noexcept {
		return id.size() < ( kModuleIdMaxBytes - 1u ) ? id.size() : ( kModuleIdMaxBytes - 1u );
	}

	[[nodiscard]] static bool slotMatches( const Slot& slot, uint64_t h, const char* data,
										   size_t len ) noexcept {
		return slot.hash == h && static_cast<size_t>( slot.length ) == len &&
			   std::memcmp( slot.id, data, len ) == 0;
	}

public:
	ModuleUseRegistry() noexcept = default;
	ModuleUseRegistry( const ModuleUseRegistry& ) = delete;
	ModuleUseRegistry& operator=( const ModuleUseRegistry& ) = delete;
	ModuleUseRegistry( ModuleUseRegistry&& ) = delete;
	ModuleUseRegistry& operator=( ModuleUseRegistry&& ) = delete;

	[[nodiscard]] static ModuleUseRegistry& instance() noexcept {
		static ModuleUseRegistry registry;
		return registry;
	}

	void setCapacityLimit( uint32_t limit ) noexcept {
		const uint32_t clamped =
			std::clamp<uint32_t>( limit, 1u, kModuleUseRegistryCapacity );
		capacityLimit_.store( clamped, std::memory_order_release );
	}

	[[nodiscard]] uint32_t capacityLimit() const noexcept {
		return capacityLimit_.load( std::memory_order_acquire );
	}

	[[nodiscard]] uint32_t resetEpoch() const noexcept {
		return resetEpoch_.load( std::memory_order_relaxed );
	}

	// Lockless, zero-heap-allocation hot-path module mark returning the stable Slot*
	// so call sites can guard steady-state execution with a single relaxed atomic check.
	[[nodiscard]] Slot* markRanAndGetSlot( std::string_view moduleId ) noexcept {
		if ( moduleId.empty() ) {
			return nullptr;
		}
		const size_t len = clampLen( moduleId );
		const std::string_view key( moduleId.data(), len );
		const uint64_t h = detail::use_registry::hashModuleId64( key );
		const uint32_t mask = kModuleUseRegistryCapacity - 1u;

		for ( uint32_t step = 0u; step < kModuleUseRegistryCapacity; ++step ) {
			const uint32_t idx = static_cast<uint32_t>( ( h + step ) & mask );
			Slot& slot = slots_[idx];
			uint32_t st = slot.state.load( std::memory_order_acquire );
			while ( st == kSlotClaiming ) {
				st = slot.state.load( std::memory_order_acquire );
			}

			if ( st == kSlotReady ) {
				if ( slotMatches( slot, h, key.data(), len ) ) {
					if ( slot.marked.load( std::memory_order_relaxed ) == 0u ) {
						slot.marked.store( 1u, std::memory_order_relaxed );
					}
					slot.hitCount.fetch_add( 1ull, std::memory_order_relaxed );
					totalMarks_.fetch_add( 1ull, std::memory_order_relaxed );
					return &slot;
				}
				continue;
			}

			// st == kSlotEmpty: reserve capacity before claiming this slot.
			uint32_t curActive = activeSlots_.load( std::memory_order_relaxed );
			const uint32_t limit = capacityLimit_.load( std::memory_order_acquire );
			bool reserved = false;
			while ( curActive < limit ) {
				if ( activeSlots_.compare_exchange_weak( curActive, curActive + 1u,
														 std::memory_order_acq_rel,
														 std::memory_order_relaxed ) ) {
					reserved = true;
					break;
				}
			}

			if ( !reserved ) {
				st = slot.state.load( std::memory_order_acquire );
				while ( st == kSlotClaiming ) {
					st = slot.state.load( std::memory_order_acquire );
				}
				if ( st == kSlotReady ) {
					if ( slotMatches( slot, h, key.data(), len ) ) {
						if ( slot.marked.load( std::memory_order_relaxed ) == 0u ) {
							slot.marked.store( 1u, std::memory_order_relaxed );
						}
						slot.hitCount.fetch_add( 1ull, std::memory_order_relaxed );
						totalMarks_.fetch_add( 1ull, std::memory_order_relaxed );
						return &slot;
					}
					continue;
				}
				overflowDrops_.fetch_add( 1ull, std::memory_order_relaxed );
				return nullptr;
			}

			uint32_t expected = kSlotEmpty;
			if ( slot.state.compare_exchange_strong( expected, kSlotClaiming,
													 std::memory_order_acq_rel,
													 std::memory_order_acquire ) ) {
				slot.hash = h;
				slot.length = static_cast<uint16_t>( len );
				std::memcpy( slot.id, key.data(), len );
				slot.id[len] = '\0';
				slot.marked.store( 1u, std::memory_order_relaxed );
				slot.hitCount.store( 1ull, std::memory_order_relaxed );
				slot.state.store( kSlotReady, std::memory_order_release );
				totalMarks_.fetch_add( 1ull, std::memory_order_relaxed );
				return &slot;
			}

			// Lost the race on this slot; release reservation and inspect the winner.
			activeSlots_.fetch_sub( 1u, std::memory_order_relaxed );
			while ( expected == kSlotClaiming ) {
				expected = slot.state.load( std::memory_order_acquire );
			}
			if ( expected == kSlotReady && slotMatches( slot, h, key.data(), len ) ) {
				if ( slot.marked.load( std::memory_order_relaxed ) == 0u ) {
					slot.marked.store( 1u, std::memory_order_relaxed );
				}
				slot.hitCount.fetch_add( 1ull, std::memory_order_relaxed );
				totalMarks_.fetch_add( 1ull, std::memory_order_relaxed );
				return &slot;
			}
		}

		overflowDrops_.fetch_add( 1ull, std::memory_order_relaxed );
		return nullptr;
	}

	bool markRan( std::string_view moduleId ) noexcept {
		return markRanAndGetSlot( moduleId ) != nullptr;
	}

	[[nodiscard]] bool hasRan( std::string_view moduleId ) const noexcept {
		return hitCount( moduleId ) > 0ull;
	}

	[[nodiscard]] uint64_t hitCount( std::string_view moduleId ) const noexcept {
		if ( moduleId.empty() ) {
			return 0ull;
		}
		const size_t len = clampLen( moduleId );
		const std::string_view key( moduleId.data(), len );
		const uint64_t h = detail::use_registry::hashModuleId64( key );
		const uint32_t mask = kModuleUseRegistryCapacity - 1u;

		for ( uint32_t step = 0u; step < kModuleUseRegistryCapacity; ++step ) {
			const uint32_t idx = static_cast<uint32_t>( ( h + step ) & mask );
			const Slot& slot = slots_[idx];
			uint32_t st = slot.state.load( std::memory_order_acquire );
			while ( st == kSlotClaiming ) {
				st = slot.state.load( std::memory_order_acquire );
			}
			if ( st == kSlotEmpty ) {
				return 0ull;
			}
			if ( st == kSlotReady && slotMatches( slot, h, key.data(), len ) ) {
				return slot.marked.load( std::memory_order_relaxed ) != 0u
						   ? slot.hitCount.load( std::memory_order_relaxed )
						   : 0ull;
			}
		}
		return 0ull;
	}

	[[nodiscard]] ModuleUseStatsPod stats() const noexcept {
		ModuleUseStatsPod s{};
		s.activeSlots = activeSlots_.load( std::memory_order_acquire );
		s.capacity = capacityLimit_.load( std::memory_order_acquire );
		s.totalMarks = totalMarks_.load( std::memory_order_relaxed );
		s.overflowDrops = overflowDrops_.load( std::memory_order_relaxed );
		return s;
	}

	// Quiescent reset between sessions or test cases. Increments resetEpoch_ so
	// ORRA_MARK_MODULE_RAN call-site caches re-register cleanly on next execution.
	void reset() noexcept {
		for ( Slot& slot : slots_ ) {
			slot.state.store( kSlotEmpty, std::memory_order_release );
			slot.marked.store( 0u, std::memory_order_relaxed );
			slot.hitCount.store( 0ull, std::memory_order_relaxed );
			slot.hash = 0ull;
			slot.length = 0u;
			slot.id[0] = '\0';
		}
		activeSlots_.store( 0u, std::memory_order_release );
		totalMarks_.store( 0ull, std::memory_order_release );
		overflowDrops_.store( 0ull, std::memory_order_release );
		resetEpoch_.fetch_add( 1u, std::memory_order_acq_rel );
	}

	[[nodiscard]] std::vector<std::string> snapshotSortedModules() const {
		std::vector<std::string> out;
		out.reserve( activeSlots_.load( std::memory_order_acquire ) );
		for ( const Slot& slot : slots_ ) {
			if ( slot.state.load( std::memory_order_acquire ) == kSlotReady &&
				 slot.marked.load( std::memory_order_relaxed ) != 0u && slot.length > 0u ) {
				out.emplace_back( slot.id, slot.length );
			}
		}
		std::sort( out.begin(), out.end() );
		return out;
	}

	// Strict RFC 8259 JSON array: ["Core/Foo", "Render/Bar"]
	[[nodiscard]] std::string exportModulesJsonArray() const {
		const auto mods = snapshotSortedModules();
		std::string out;
		out.reserve( mods.size() * 32u + 8u );
		out.push_back( '[' );
		for ( size_t i = 0u; i < mods.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::use_registry::appendEscapedJsonString( out, mods[i] );
		}
		out.push_back( ']' );
		return out;
	}

	// Strict RFC 8259 JSON session receipt fragment: {"modules": [...]}
	[[nodiscard]] std::string exportReceiptFragmentJson() const {
		std::string out = "{\"modules\": ";
		out.append( exportModulesJsonArray() );
		out.push_back( '}' );
		return out;
	}
};

} // namespace engine::core::platform

// Zero-overhead steady-state (< 1 ns) live module execution mark for compile-time
// string-literal Engine module IDs (e.g. ORRA_MARK_MODULE_RAN("Render/Visuals/HybridReflections")).
// For dynamically computed module IDs, call ModuleUseRegistry::instance().markRan(id) directly.
#define ORRA_MARK_MODULE_RAN( moduleIdLiteral )                                                                \
	do {                                                                                                       \
		static ::std::atomic<::engine::core::platform::ModuleUseRegistry::Slot*> orraCachedSlot_{ nullptr };   \
		static ::std::atomic<::std::uint32_t> orraCachedEpoch_{ 0u };                                          \
		auto& orraReg_ = ::engine::core::platform::ModuleUseRegistry::instance();                              \
		const ::std::uint32_t orraEpoch_ = orraReg_.resetEpoch();                                              \
		auto* orraSlot_ = orraCachedSlot_.load( ::std::memory_order_acquire );                                 \
		if ( orraSlot_ == nullptr || orraCachedEpoch_.load( ::std::memory_order_relaxed ) != orraEpoch_ ||     \
			 orraSlot_->marked.load( ::std::memory_order_relaxed ) == 0u ) [[unlikely]] {                      \
			if ( auto* orraNewSlot_ = orraReg_.markRanAndGetSlot( moduleIdLiteral ) ) {                        \
				orraCachedSlot_.store( orraNewSlot_, ::std::memory_order_release );                            \
				orraCachedEpoch_.store( orraEpoch_, ::std::memory_order_relaxed );                             \
			}                                                                                                  \
		}                                                                                                      \
	} while ( 0 )

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_H_INCLUDED
