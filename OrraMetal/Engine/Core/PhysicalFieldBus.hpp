#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core::fields {

using ProducerHandle = uint32_t;
inline constexpr ProducerHandle kInvalidProducerHandle = 0u;

// Strict mirrored configuration schema for OrraMetal/Engine/Config/Core/physical_field_bus_config.json.
struct PhysicalFieldBusConfig {
	uint32_t maxSurfaceDepositEventsPerFrame = kFieldBusDefaultDepositCapacity;
	uint32_t maxPressureImpulseEventsPerFrame = kFieldBusDefaultPressureCapacity;
	bool enableVelocityPressurePort = true;
	bool enableSurfaceLiquidPort = true;
	bool enableThermalPhasePort = true;
	bool enablePorousSubstratePort = true;
	bool enableGeometrySdfPort = true;
	bool enableSpectralIlluminantPort = true;
	bool enableAudioAcousticsSynergy = true;
	bool enableAiSensesSynergy = true;
	bool strictZeroAllocSteadyState = true;

	[[nodiscard]] bool operator==( const PhysicalFieldBusConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return maxSurfaceDepositEventsPerFrame <= kFieldBusMaxConfiguredCapacity &&
			   maxPressureImpulseEventsPerFrame <= kFieldBusMaxConfiguredCapacity;
	}

	[[nodiscard]] static engine::core::ConfigResult<PhysicalFieldBusConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PhysicalFieldBusConfig cfg{};
		cfg.maxSurfaceDepositEventsPerFrame =
			r.requireUint( "max_surface_deposit_events_per_frame", 0u, kFieldBusMaxConfiguredCapacity );
		cfg.maxPressureImpulseEventsPerFrame =
			r.requireUint( "max_pressure_impulse_events_per_frame", 0u, kFieldBusMaxConfiguredCapacity );
		cfg.enableVelocityPressurePort = r.requireBool( "enable_velocity_pressure_port" );
		cfg.enableSurfaceLiquidPort = r.requireBool( "enable_surface_liquid_port" );
		cfg.enableThermalPhasePort = r.requireBool( "enable_thermal_phase_port" );
		cfg.enablePorousSubstratePort = r.requireBool( "enable_porous_substrate_port" );
		cfg.enableGeometrySdfPort = r.requireBool( "enable_geometry_sdf_port" );
		cfg.enableSpectralIlluminantPort = r.requireBool( "enable_spectral_illuminant_port" );
		cfg.enableAudioAcousticsSynergy = r.requireBool( "enable_audio_acoustics_synergy" );
		cfg.enableAiSensesSynergy = r.requireBool( "enable_ai_senses_synergy" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhysicalFieldBusConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhysicalFieldBusConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhysicalFieldBusConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhysicalFieldBusConfig>( "Core/PhysicalFieldBus" );
	}
};

struct SdfSampleResult {
	float signedDistanceM = 1.0e9f;
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
	uint32_t materialId = 0u;
	bool valid = false;
};

struct RaycastHitResult {
	float distanceM = 0.0f;
	simd_float3 positionM{ 0.0f, 0.0f, 0.0f };
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
	uint32_t materialId = 0u;
	uint32_t bodyOrInstanceId = 0u;
	bool hit = false;
};

struct AcousticWetFoleyBlend {
	float dryWeight = 1.0f;
	float dampWeight = 0.0f;
	float splashWeight = 0.0f;
	float stickyMudWeight = 0.0f;
	float crunchyCrustWeight = 0.0f;
	float highFreqAbsorptionDelta = 0.0f;
};

struct SensoryTrailEmission {
	float smellIntensity01 = 0.0f;
	uint32_t smellChemicalClass = kSmellClassNone;
	float visualTrailContrast01 = 0.0f;
	float estimatedAgeSec = 0.0f;
};

namespace detail {

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( finiteOr( v, 0.0f ), 0.0f, 1.0f );
}

template <class Fn, uint32_t kMaxSlots = kFieldBusMaxProducersPerPort> class ProducerSlotList {
public:
	struct Entry {
		Fn fn = nullptr;
		void* ctx = nullptr;
		ProducerHandle handle = kInvalidProducerHandle;
	};

	[[nodiscard]] ProducerHandle add( Fn fn, void* ctx ) noexcept {
		if ( fn == nullptr || count_ >= kMaxSlots ) {
			return kInvalidProducerHandle;
		}
		ProducerHandle h = nextHandle_++;
		if ( h == kInvalidProducerHandle ) {
			h = nextHandle_++;
		}
		entries_[count_] = Entry{ fn, ctx, h };
		++count_;
		return h;
	}

	bool remove( ProducerHandle handle ) noexcept {
		if ( handle == kInvalidProducerHandle ) {
			return false;
		}
		for ( uint32_t i = 0u; i < count_; ++i ) {
			if ( entries_[i].handle == handle ) {
				for ( uint32_t j = i + 1u; j < count_; ++j ) {
					entries_[j - 1u] = entries_[j];
				}
				--count_;
				entries_[count_] = Entry{};
				return true;
			}
		}
		return false;
	}

	void clear() noexcept {
		for ( uint32_t i = 0u; i < count_; ++i ) {
			entries_[i] = Entry{};
		}
		count_ = 0u;
	}

	[[nodiscard]] uint32_t count() const noexcept { return count_; }
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }
	[[nodiscard]] const Entry& operator[]( uint32_t i ) const noexcept { return entries_[i]; }

private:
	std::array<Entry, kMaxSlots> entries_{};
	uint32_t count_{ 0u };
	ProducerHandle nextHandle_{ 1u };
};

// Opaque non-owning GPU handle storage; identical layout in .cpp and .mm TUs for strict C++ ODR.
template <size_t kSlotCount> struct GpuHandleSlots {
	std::array<void*, kSlotCount> ptrs{};

	void set( size_t index, void* ptr ) noexcept {
		if ( index < kSlotCount ) {
			ptrs[index] = ptr;
		}
	}

	[[nodiscard]] void* get( size_t index ) const noexcept {
		return ( index < kSlotCount ) ? ptrs[index] : nullptr;
	}

	void clear() noexcept { ptrs.fill( nullptr ); }

	[[nodiscard]] bool hasAny() const noexcept {
		for ( void* p : ptrs ) {
			if ( p != nullptr ) {
				return true;
			}
		}
		return false;
	}
};

// Wait-free MPSC frame event ring using atomic fetch_add slot claims and per-slot ready-epoch tags.
// Steady-state push(), drain(), and beginFrame() execute 0 heap allocations and O(1) epoch resets.
template <class T> class LockFreeMpscEventRing {
	static_assert( std::is_trivially_copyable_v<T>, "MPSC ring payload must be trivially copyable" );

public:
	LockFreeMpscEventRing() noexcept = default;
	LockFreeMpscEventRing( const LockFreeMpscEventRing& ) = delete;
	LockFreeMpscEventRing& operator=( const LockFreeMpscEventRing& ) = delete;
	LockFreeMpscEventRing( LockFreeMpscEventRing&& ) = delete;
	LockFreeMpscEventRing& operator=( LockFreeMpscEventRing&& ) = delete;

	void configure( bool enabled, uint32_t configuredCapacity, uint32_t unboundedFastSlabCapacity,
					bool strictZeroAlloc ) {
		enabled_ = enabled;
		strictZeroAlloc_ = strictZeroAlloc;
		if ( !enabled ) {
			release();
			return;
		}
		dynamicUnbounded_ = ( configuredCapacity == 0u );
		const uint32_t targetCap =
			dynamicUnbounded_ ? std::max<uint32_t>( 1u, unboundedFastSlabCapacity ) : configuredCapacity;
		if ( targetCap != capacity_ ) {
			events_ = std::make_unique<T[]>( targetCap );
			slotEpochs_ = std::make_unique<std::atomic<uint32_t>[]>( targetCap );
			for ( uint32_t i = 0u; i < targetCap; ++i ) {
				slotEpochs_[i].store( 0u, std::memory_order_relaxed );
			}
			capacity_ = targetCap;
			activeEpoch_.store( 1u, std::memory_order_release );
		} else {
			beginFrame();
		}
		drainedCursor_ = 0u;
		overflowDrainedCursor_ = 0u;
		writeCursor_.store( 0ull, std::memory_order_relaxed );
		frameDropped_.store( 0ull, std::memory_order_relaxed );
		totalDropped_.store( 0ull, std::memory_order_relaxed );
		{
			std::lock_guard<std::mutex> lock( overflowMutex_ );
			dynamicOverflow_.clear();
			consumerOverflowScratch_.clear();
			if ( dynamicUnbounded_ && !strictZeroAlloc_ ) {
				const size_t reserveCap =
					std::min<size_t>( std::max<size_t>( 64u, static_cast<size_t>( targetCap ) / 4u ), 4096u );
				if ( dynamicOverflow_.capacity() < reserveCap ) {
					dynamicOverflow_.reserve( reserveCap );
				}
				if ( consumerOverflowScratch_.capacity() < reserveCap ) {
					consumerOverflowScratch_.reserve( reserveCap );
				}
			}
			overflowCount_.store( 0u, std::memory_order_relaxed );
		}
	}

	void release() noexcept {
		enabled_ = false;
		dynamicUnbounded_ = false;
		capacity_ = 0u;
		drainedCursor_ = 0u;
		overflowDrainedCursor_ = 0u;
		events_.reset();
		slotEpochs_.reset();
		activeEpoch_.store( 1u, std::memory_order_relaxed );
		writeCursor_.store( 0ull, std::memory_order_relaxed );
		frameDropped_.store( 0ull, std::memory_order_relaxed );
		totalDropped_.store( 0ull, std::memory_order_relaxed );
		{
			std::lock_guard<std::mutex> lock( overflowMutex_ );
			std::vector<T>().swap( dynamicOverflow_ );
			std::vector<T>().swap( consumerOverflowScratch_ );
			overflowCount_.store( 0u, std::memory_order_relaxed );
		}
	}

	void beginFrame() noexcept {
		if ( !enabled_ || capacity_ == 0u ) {
			return;
		}
		uint32_t nextEpoch = activeEpoch_.load( std::memory_order_relaxed ) + 1u;
		if ( nextEpoch == 0u ) {
			for ( uint32_t i = 0u; i < capacity_; ++i ) {
				slotEpochs_[i].store( 0u, std::memory_order_relaxed );
			}
			nextEpoch = 1u;
		}
		drainedCursor_ = 0u;
		overflowDrainedCursor_ = 0u;
		writeCursor_.store( 0ull, std::memory_order_relaxed );
		frameDropped_.store( 0ull, std::memory_order_relaxed );
		if ( overflowCount_.load( std::memory_order_relaxed ) != 0u || !consumerOverflowScratch_.empty() ) {
			std::lock_guard<std::mutex> lock( overflowMutex_ );
			dynamicOverflow_.clear();
			consumerOverflowScratch_.clear();
			overflowCount_.store( 0u, std::memory_order_relaxed );
		}
		activeEpoch_.store( nextEpoch, std::memory_order_release );
	}

	[[nodiscard]] bool push( const T& ev ) noexcept {
		if ( !enabled_ || capacity_ == 0u ) {
			frameDropped_.fetch_add( 1ull, std::memory_order_relaxed );
			totalDropped_.fetch_add( 1ull, std::memory_order_relaxed );
			return false;
		}
		const uint32_t epoch = activeEpoch_.load( std::memory_order_acquire );
		const uint64_t idx = writeCursor_.fetch_add( 1ull, std::memory_order_relaxed );
		if ( idx < static_cast<uint64_t>( capacity_ ) ) {
			events_[idx] = ev;
			slotEpochs_[idx].store( epoch, std::memory_order_release );
			return true;
		}
		if ( dynamicUnbounded_ && !strictZeroAlloc_ ) {
			try {
				std::lock_guard<std::mutex> lock( overflowMutex_ );
				dynamicOverflow_.push_back( ev );
				overflowCount_.fetch_add( 1u, std::memory_order_release );
				return true;
			} catch ( ... ) {
			}
		}
		frameDropped_.fetch_add( 1ull, std::memory_order_relaxed );
		totalDropped_.fetch_add( 1ull, std::memory_order_relaxed );
		return false;
	}

	// Returns contiguous ready prefix written in the current frame epoch; never exposes torn slots.
	[[nodiscard]] std::span<const T> drain() noexcept {
		if ( !enabled_ || capacity_ == 0u ) {
			return {};
		}
		const uint32_t epoch = activeEpoch_.load( std::memory_order_relaxed );
		const uint64_t rawClaimed = writeCursor_.load( std::memory_order_acquire );
		const uint32_t claimed =
			static_cast<uint32_t>( std::min<uint64_t>( rawClaimed, static_cast<uint64_t>( capacity_ ) ) );
		const uint32_t start = drainedCursor_;
		uint32_t end = start;
		while ( end < claimed && slotEpochs_[end].load( std::memory_order_acquire ) == epoch ) {
			++end;
		}
		drainedCursor_ = end;
		return std::span<const T>( events_.get() + start, static_cast<size_t>( end - start ) );
	}

	// Returns overflow items accumulated only when configuredCapacity == 0 && !strictZeroAlloc.
	// Swaps dynamicOverflow_ into a consumer-owned scratch vector under overflowMutex_ so concurrent
	// producer push_back() reallocations can never UAF or race on the returned span.
	[[nodiscard]] std::span<const T> drainOverflow() noexcept {
		if ( overflowCount_.load( std::memory_order_acquire ) <= overflowDrainedCursor_ ) {
			return {};
		}
		consumerOverflowScratch_.clear();
		{
			std::lock_guard<std::mutex> lock( overflowMutex_ );
			if ( dynamicOverflow_.empty() ) {
				return {};
			}
			consumerOverflowScratch_.swap( dynamicOverflow_ );
		}
		overflowDrainedCursor_ += static_cast<uint32_t>( consumerOverflowScratch_.size() );
		return std::span<const T>( consumerOverflowScratch_.data(), consumerOverflowScratch_.size() );
	}

	template <class Fn> uint32_t forEachDrained( Fn&& visit ) {
		uint32_t visited = 0u;
		const auto primary = drain();
		for ( const T& ev : primary ) {
			visit( ev );
			++visited;
		}
		const auto overflow = drainOverflow();
		for ( const T& ev : overflow ) {
			visit( ev );
			++visited;
		}
		return visited;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] bool isDynamicUnbounded() const noexcept { return dynamicUnbounded_ && !strictZeroAlloc_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		if ( capacity_ == 0u ) {
			return 0u;
		}
		return static_cast<size_t>( capacity_ ) * ( sizeof( T ) + sizeof( std::atomic<uint32_t> ) );
	}

	[[nodiscard]] uint32_t publishedCount() const noexcept {
		const uint64_t rawClaimed = writeCursor_.load( std::memory_order_acquire );
		const uint32_t primary =
			static_cast<uint32_t>( std::min<uint64_t>( rawClaimed, static_cast<uint64_t>( capacity_ ) ) );
		return primary + overflowCount_.load( std::memory_order_acquire );
	}

	[[nodiscard]] uint32_t drainedCount() const noexcept { return drainedCursor_ + overflowDrainedCursor_; }
	[[nodiscard]] uint64_t droppedThisFrame() const noexcept {
		return frameDropped_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t totalDropped() const noexcept {
		return totalDropped_.load( std::memory_order_acquire );
	}

private:
	std::unique_ptr<T[]> events_{};
	std::unique_ptr<std::atomic<uint32_t>[]> slotEpochs_{};
	uint32_t capacity_{ 0u };
	uint32_t drainedCursor_{ 0u };
	uint32_t overflowDrainedCursor_{ 0u };
	bool dynamicUnbounded_{ false };
	bool strictZeroAlloc_{ true };
	bool enabled_{ false };

	alignas( kFieldBusCacheLineBytes ) std::atomic<uint32_t> activeEpoch_{ 1u };
	alignas( kFieldBusCacheLineBytes ) std::atomic<uint64_t> writeCursor_{ 0ull };
	alignas( kFieldBusCacheLineBytes ) std::atomic<uint64_t> frameDropped_{ 0ull };
	alignas( kFieldBusCacheLineBytes ) std::atomic<uint64_t> totalDropped_{ 0ull };

	std::mutex overflowMutex_{};
	std::vector<T> dynamicOverflow_{};
	std::vector<T> consumerOverflowScratch_{};
	std::atomic<uint32_t> overflowCount_{ 0u };
};

} // namespace detail

// Port 1: Velocity & pressure continuum superposition and wait-free pressure impulse ring.
class VelocityAndPressurePort {
public:
	using SampleFn = bool ( * )( void* ctx, simd_float3 worldPosM, VelocityPressureSample& outSample ) noexcept;

	static constexpr size_t kGpuSlotVdbBrickTable = 0u;
	static constexpr size_t kGpuSlotVdbVelDivPool = 1u;
	static constexpr size_t kGpuSlotVortexBuffer = 2u;
	static constexpr size_t kGpuSlotBlastPressureGrid = 3u;
	static constexpr size_t kGpuSlotApicVelocityGrid = 4u;
	static constexpr size_t kGpuSlotCount = 5u;

	VelocityAndPressurePort() noexcept = default;
	VelocityAndPressurePort( const VelocityAndPressurePort& ) = delete;
	VelocityAndPressurePort& operator=( const VelocityAndPressurePort& ) = delete;

	void configure( bool enabled, uint32_t maxImpulsesPerFrame, bool strictZeroAlloc ) {
		enabled_ = enabled;
		impulses_.configure( enabled, maxImpulsesPerFrame, kFieldBusDefaultPressureCapacity, strictZeroAlloc );
	}

	void release() noexcept {
		enabled_ = false;
		producers_.clear();
		gpuHandles_.clear();
		impulses_.release();
	}

	void beginFrame() noexcept { impulses_.beginFrame(); }

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept { return enabled_ && !producers_.empty(); }
	[[nodiscard]] uint32_t producerCount() const noexcept { return enabled_ ? producers_.count() : 0u; }

	[[nodiscard]] ProducerHandle registerProducer( SampleFn fn, void* ctx ) noexcept {
		return enabled_ ? producers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterProducer( ProducerHandle handle ) noexcept { return producers_.remove( handle ); }
	void clearProducers() noexcept { producers_.clear(); }

	[[nodiscard]] VelocityPressureSample sampleVelocityPressure( simd_float3 worldPosM ) const noexcept {
		VelocityPressureSample out{};
		if ( !hasProducers() ) {
			return out;
		}
		bool anyHit = false;
		bool anyLiquid = false;
		float maxLiquidDensity = 0.0f;
		float maxGasDensity = 0.0f;
		float tempDeltaK = 0.0f;
		uint32_t flags = kMediumNone;

		const uint32_t n = producers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			VelocityPressureSample contrib{};
			if ( producers_[i].fn( producers_[i].ctx, worldPosM, contrib ) ) {
				anyHit = true;
				out.velX += detail::finiteOr( contrib.velX, 0.0f );
				out.velY += detail::finiteOr( contrib.velY, 0.0f );
				out.velZ += detail::finiteOr( contrib.velZ, 0.0f );
				out.overpressurePa += detail::finiteOr( contrib.overpressurePa, 0.0f );
				out.vorticityMagPerS += std::max( 0.0f, detail::finiteOr( contrib.vorticityMagPerS, 0.0f ) );
				tempDeltaK += detail::finiteOr( contrib.temperatureK, kAmbientTemperatureKelvin ) -
							  kAmbientTemperatureKelvin;
				flags |= contrib.mediumFlags;
				const float rho = std::max( 0.0f, detail::finiteOr( contrib.densityKgM3, 0.0f ) );
				if ( ( contrib.mediumFlags & kMediumLiquid ) != 0u ) {
					anyLiquid = true;
					maxLiquidDensity = std::max( maxLiquidDensity, rho );
				} else {
					maxGasDensity = std::max( maxGasDensity, rho );
				}
			}
		}
		if ( anyHit ) {
			out.temperatureK = std::max( 1.0f, kAmbientTemperatureKelvin + tempDeltaK );
			if ( anyLiquid && maxLiquidDensity > 0.0f ) {
				out.densityKgM3 = maxLiquidDensity;
			} else if ( maxGasDensity > 0.0f ) {
				out.densityKgM3 = maxGasDensity;
			}
			out.mediumFlags = ( flags != kMediumNone ) ? flags : kMediumGas;
		}
		return out;
	}

	[[nodiscard]] VelocityPressureSample
	sampleVelocityPressure( engine::units::Pos3Meters worldPosM ) const noexcept {
		return sampleVelocityPressure( worldPosM.raw() );
	}

	[[nodiscard]] bool pushPressureImpulse( const PressureImpulseEventGpu& ev ) noexcept {
		return impulses_.push( ev );
	}

	[[nodiscard]] std::span<const PressureImpulseEventGpu> drainPressureImpulses() noexcept {
		return impulses_.drain();
	}

	[[nodiscard]] std::span<const PressureImpulseEventGpu> drainPressureImpulseOverflow() noexcept {
		return impulses_.drainOverflow();
	}

	template <class Fn> uint32_t forEachPressureImpulse( Fn&& visit ) {
		return impulses_.forEachDrained( std::forward<Fn>( visit ) );
	}

	[[nodiscard]] uint32_t pressureImpulseCapacity() const noexcept { return impulses_.capacity(); }
	[[nodiscard]] uint32_t pressureImpulsePublishedCount() const noexcept { return impulses_.publishedCount(); }
	[[nodiscard]] uint64_t pressureImpulseDroppedThisFrame() const noexcept {
		return impulses_.droppedThisFrame();
	}
	[[nodiscard]] uint64_t pressureImpulseTotalDropped() const noexcept { return impulses_.totalDropped(); }
	[[nodiscard]] bool isDynamicUnbounded() const noexcept { return impulses_.isDynamicUnbounded(); }
	[[nodiscard]] size_t allocatedBytes() const noexcept { return impulses_.allocatedBytes(); }

	void setGpuHandle( size_t slot, void* opaquePtr ) noexcept { gpuHandles_.set( slot, opaquePtr ); }
	[[nodiscard]] void* gpuHandle( size_t slot ) const noexcept { return gpuHandles_.get( slot ); }
	void clearGpuHandles() noexcept { gpuHandles_.clear(); }
	[[nodiscard]] bool hasGpuResources() const noexcept { return enabled_ && gpuHandles_.hasAny(); }

private:
	bool enabled_{ true };
	detail::ProducerSlotList<SampleFn> producers_{};
	detail::LockFreeMpscEventRing<PressureImpulseEventGpu> impulses_{};
	detail::GpuHandleSlots<kGpuSlotCount> gpuHandles_{};
};

// Port 2: Surface liquid query composition and wait-free surface deposit ring.
class SurfaceDepositAndLiquidPort {
public:
	using SampleFn = bool ( * )( void* ctx, simd_float3 worldPosM, SurfaceLiquidSample& outSample ) noexcept;

	static constexpr size_t kGpuSlotDepositEventRing = 0u;
	static constexpr size_t kGpuSlotDepositCounterBuf = 1u;
	static constexpr size_t kGpuSlotLiquidSpeciesTable = 2u;
	static constexpr size_t kGpuSlotTexLiquidStainAtlas = 3u;
	static constexpr size_t kGpuSlotTexLiquidOpticalAux = 4u;
	static constexpr size_t kGpuSlotCount = 5u;

	SurfaceDepositAndLiquidPort() noexcept = default;
	SurfaceDepositAndLiquidPort( const SurfaceDepositAndLiquidPort& ) = delete;
	SurfaceDepositAndLiquidPort& operator=( const SurfaceDepositAndLiquidPort& ) = delete;

	void configure( bool enabled, uint32_t maxDepositsPerFrame, bool strictZeroAlloc ) {
		enabled_ = enabled;
		deposits_.configure( enabled, maxDepositsPerFrame, kFieldBusDefaultDepositCapacity, strictZeroAlloc );
	}

	void release() noexcept {
		enabled_ = false;
		producers_.clear();
		gpuHandles_.clear();
		deposits_.release();
	}

	void beginFrame() noexcept { deposits_.beginFrame(); }

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept { return enabled_ && !producers_.empty(); }
	[[nodiscard]] uint32_t producerCount() const noexcept { return enabled_ ? producers_.count() : 0u; }

	[[nodiscard]] ProducerHandle registerProducer( SampleFn fn, void* ctx ) noexcept {
		return enabled_ ? producers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterProducer( ProducerHandle handle ) noexcept { return producers_.remove( handle ); }
	void clearProducers() noexcept { producers_.clear(); }

	[[nodiscard]] SurfaceLiquidSample sampleSurfaceLiquid( simd_float3 worldPosM ) const noexcept {
		SurfaceLiquidSample out{};
		if ( !hasProducers() ) {
			return out;
		}
		uint32_t hits = 0u;
		float bestWeight = -1.0f;
		float secondWeight = -1.0f;
		float totalWeight = 0.0f;
		float weightedAge = 0.0f;
		float minFriction = 1.5f;
		float satComplement = 1.0f;

		const uint32_t n = producers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			SurfaceLiquidSample s{};
			if ( !producers_[i].fn( producers_[i].ctx, worldPosM, s ) ) {
				continue;
			}
			const float film = std::max( 0.0f, detail::finiteOr( s.filmThicknessMm, 0.0f ) );
			const float sat = detail::clamp01( s.poreSaturation01 );
			const float seepage = std::max( 0.0f, detail::finiteOr( s.seepageDepthMm, 0.0f ) );
			const float age = std::max( 0.0f, detail::finiteOr( s.ageSec, 0.0f ) );
			const float fric = std::clamp( detail::finiteOr( s.frictionMultiplier, 1.0f ), 0.05f, 1.5f );
			const float acoustic =
				std::clamp( detail::finiteOr( s.acousticAbsorptionShift, 0.0f ), -1.0f, 1.0f );
			const float scent = detail::clamp01( s.scentVolatility01 );
			const float contrast = detail::clamp01( s.visualTrailContrast01 );
			const float mixFrac = detail::clamp01( s.speciesMixFrac );
			const float w = film + 0.5f * sat + 0.1f * contrast + 1.0e-4f;

			++hits;
			if ( hits == 1u ) {
				out.filmThicknessMm = film;
				out.poreSaturation01 = sat;
				out.seepageDepthMm = seepage;
				out.ageSec = age;
				out.frictionMultiplier = fric;
				out.acousticAbsorptionShift = acoustic;
				out.scentVolatility01 = scent;
				out.visualTrailContrast01 = contrast;
				out.primarySpeciesId = s.primarySpeciesId;
				out.secondarySpeciesId = s.secondarySpeciesId;
				out.speciesMixFrac = ( out.secondarySpeciesId != kLiquidSpeciesNone ) ? mixFrac : 0.0f;
				out.surfaceFlags = s.surfaceFlags;
				if ( out.primarySpeciesId == kLiquidSpeciesNone &&
					 out.secondarySpeciesId != kLiquidSpeciesNone ) {
					out.primarySpeciesId = out.secondarySpeciesId;
					out.secondarySpeciesId = kLiquidSpeciesNone;
					out.speciesMixFrac = 0.0f;
				}
				if ( out.primarySpeciesId != kLiquidSpeciesNone ) {
					bestWeight = w;
					if ( out.secondarySpeciesId != kLiquidSpeciesNone &&
						 out.secondarySpeciesId != out.primarySpeciesId ) {
						secondWeight = ( out.speciesMixFrac > 0.0f && out.speciesMixFrac < 1.0f )
										   ? ( bestWeight * out.speciesMixFrac / ( 1.0f - out.speciesMixFrac ) )
										   : ( out.speciesMixFrac >= 1.0f ? bestWeight : -1.0f );
					}
				}
				totalWeight = w;
				weightedAge = age * w;
				minFriction = fric;
				satComplement = 1.0f - sat;
				continue;
			}

			out.filmThicknessMm = std::max( 0.0f, detail::finiteOr( out.filmThicknessMm + film, film ) );
			satComplement *= ( 1.0f - sat );
			out.poreSaturation01 = std::clamp( 1.0f - satComplement, 0.0f, 1.0f );
			out.seepageDepthMm = std::max( out.seepageDepthMm, seepage );
			weightedAge += age * w;
			totalWeight += w;
			out.ageSec = ( totalWeight > 0.0f )
							 ? std::max( 0.0f, detail::finiteOr( weightedAge / totalWeight, age ) )
							 : 0.0f;

			minFriction = std::min( minFriction, fric );
			out.frictionMultiplier = minFriction;
			out.acousticAbsorptionShift = std::clamp( out.acousticAbsorptionShift + acoustic, -1.0f, 1.0f );
			out.scentVolatility01 = std::max( out.scentVolatility01, scent );
			out.visualTrailContrast01 = std::max( out.visualTrailContrast01, contrast );
			out.surfaceFlags |= s.surfaceFlags;

			const uint32_t candidateSpecies =
				( s.primarySpeciesId != kLiquidSpeciesNone ) ? s.primarySpeciesId : s.secondarySpeciesId;
			if ( candidateSpecies != kLiquidSpeciesNone ) {
				if ( out.primarySpeciesId == kLiquidSpeciesNone || w > bestWeight ) {
					if ( out.primarySpeciesId != kLiquidSpeciesNone &&
						 out.primarySpeciesId != candidateSpecies ) {
						out.secondarySpeciesId = out.primarySpeciesId;
						secondWeight = bestWeight;
					}
					out.primarySpeciesId = candidateSpecies;
					bestWeight = w;
				} else if ( candidateSpecies != out.primarySpeciesId && w > secondWeight ) {
					out.secondarySpeciesId = candidateSpecies;
					secondWeight = w;
				}
				if ( out.secondarySpeciesId != kLiquidSpeciesNone && secondWeight > 0.0f &&
					 bestWeight > 0.0f ) {
					out.speciesMixFrac = detail::clamp01( secondWeight / ( bestWeight + secondWeight ) );
				}
			}
		}
		return out;
	}

	[[nodiscard]] SurfaceLiquidSample
	sampleSurfaceLiquid( engine::units::Pos3Meters worldPosM ) const noexcept {
		return sampleSurfaceLiquid( worldPosM.raw() );
	}

	[[nodiscard]] bool pushSurfaceDeposit( const SurfaceDepositEventGpu& ev ) noexcept {
		return deposits_.push( ev );
	}

	[[nodiscard]] std::span<const SurfaceDepositEventGpu> drainSurfaceDeposits() noexcept {
		return deposits_.drain();
	}

	[[nodiscard]] std::span<const SurfaceDepositEventGpu> drainSurfaceDepositOverflow() noexcept {
		return deposits_.drainOverflow();
	}

	template <class Fn> uint32_t forEachSurfaceDeposit( Fn&& visit ) {
		return deposits_.forEachDrained( std::forward<Fn>( visit ) );
	}

	[[nodiscard]] uint32_t surfaceDepositCapacity() const noexcept { return deposits_.capacity(); }
	[[nodiscard]] uint32_t surfaceDepositPublishedCount() const noexcept { return deposits_.publishedCount(); }
	[[nodiscard]] uint64_t surfaceDepositDroppedThisFrame() const noexcept {
		return deposits_.droppedThisFrame();
	}
	[[nodiscard]] uint64_t surfaceDepositTotalDropped() const noexcept { return deposits_.totalDropped(); }
	[[nodiscard]] bool isDynamicUnbounded() const noexcept { return deposits_.isDynamicUnbounded(); }
	[[nodiscard]] size_t allocatedBytes() const noexcept { return deposits_.allocatedBytes(); }

	void setGpuHandle( size_t slot, void* opaquePtr ) noexcept { gpuHandles_.set( slot, opaquePtr ); }
	[[nodiscard]] void* gpuHandle( size_t slot ) const noexcept { return gpuHandles_.get( slot ); }
	void clearGpuHandles() noexcept { gpuHandles_.clear(); }
	[[nodiscard]] bool hasGpuResources() const noexcept { return enabled_ && gpuHandles_.hasAny(); }

private:
	bool enabled_{ true };
	detail::ProducerSlotList<SampleFn> producers_{};
	detail::LockFreeMpscEventRing<SurfaceDepositEventGpu> deposits_{};
	detail::GpuHandleSlots<kGpuSlotCount> gpuHandles_{};
};

// Port 3: Thermal, humidity, wind, precipitation, and phase-state field.
class ThermalAndPhasePort {
public:
	using SampleFn = bool ( * )( void* ctx, simd_float3 worldPosM, ThermalSample& outSample ) noexcept;

	static constexpr size_t kGpuSlotThermalFieldBuffer = 0u;
	static constexpr size_t kGpuSlotCombustionGridBuffer = 1u;
	static constexpr size_t kGpuSlotTexThermalAtlas = 2u;
	static constexpr size_t kGpuSlotCount = 3u;

	ThermalAndPhasePort() noexcept = default;
	ThermalAndPhasePort( const ThermalAndPhasePort& ) = delete;
	ThermalAndPhasePort& operator=( const ThermalAndPhasePort& ) = delete;

	void configure( bool enabled ) noexcept { enabled_ = enabled; }

	void release() noexcept {
		enabled_ = false;
		producers_.clear();
		gpuHandles_.clear();
		ambientDefaults_ = ThermalSample{};
	}

	void setAmbientDefaults( const ThermalSample& ambient ) noexcept { ambientDefaults_ = ambient; }
	[[nodiscard]] const ThermalSample& ambientDefaults() const noexcept { return ambientDefaults_; }

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept { return enabled_ && !producers_.empty(); }
	[[nodiscard]] uint32_t producerCount() const noexcept { return enabled_ ? producers_.count() : 0u; }

	[[nodiscard]] ProducerHandle registerProducer( SampleFn fn, void* ctx ) noexcept {
		return enabled_ ? producers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterProducer( ProducerHandle handle ) noexcept { return producers_.remove( handle ); }
	void clearProducers() noexcept { producers_.clear(); }

	[[nodiscard]] ThermalSample sampleThermal( simd_float3 worldPosM ) const noexcept {
		if ( !hasProducers() ) {
			return ambientDefaults_;
		}
		ThermalSample out = ambientDefaults_;
		uint32_t hits = 0u;
		float tempDeltaK = 0.0f;
		const uint32_t n = producers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			ThermalSample s{};
			if ( !producers_[i].fn( producers_[i].ctx, worldPosM, s ) ) {
				continue;
			}
			if ( hits == 0u ) {
				out = s;
				tempDeltaK = detail::finiteOr( s.temperatureK, ambientDefaults_.temperatureK ) -
							 ambientDefaults_.temperatureK;
			} else {
				tempDeltaK += detail::finiteOr( s.temperatureK, ambientDefaults_.temperatureK ) -
							  ambientDefaults_.temperatureK;
				out.heatFluxWm2 += detail::finiteOr( s.heatFluxWm2, 0.0f );
				out.relativeHumidity01 =
					std::max( out.relativeHumidity01, detail::clamp01( s.relativeHumidity01 ) );
				out.ambientWindMps = std::max( out.ambientWindMps,
											   std::max( 0.0f, detail::finiteOr( s.ambientWindMps, 0.0f ) ) );
				out.rainRateMmHr =
					std::max( out.rainRateMmHr, std::max( 0.0f, detail::finiteOr( s.rainRateMmHr, 0.0f ) ) );
				out.thermalFlags |= s.thermalFlags;
			}
			++hits;
		}
		if ( hits > 1u ) {
			out.temperatureK = std::max( 1.0f, ambientDefaults_.temperatureK + tempDeltaK );
		}
		return out;
	}

	[[nodiscard]] ThermalSample sampleThermal( engine::units::Pos3Meters worldPosM ) const noexcept {
		return sampleThermal( worldPosM.raw() );
	}

	void setGpuHandle( size_t slot, void* opaquePtr ) noexcept { gpuHandles_.set( slot, opaquePtr ); }
	[[nodiscard]] void* gpuHandle( size_t slot ) const noexcept { return gpuHandles_.get( slot ); }
	void clearGpuHandles() noexcept { gpuHandles_.clear(); }
	[[nodiscard]] bool hasGpuResources() const noexcept { return enabled_ && gpuHandles_.hasAny(); }

private:
	bool enabled_{ true };
	ThermalSample ambientDefaults_{};
	detail::ProducerSlotList<SampleFn> producers_{};
	detail::GpuHandleSlots<kGpuSlotCount> gpuHandles_{};
};

// Port 4: Porous substrate properties and irreversible chemical/thermal feedback.
class PorousSubstratePort {
public:
	using SampleFn = bool ( * )( void* ctx, simd_float3 worldPosM, PorousSubstrateSample& outSample ) noexcept;
	using FeedbackFn = void ( * )( void* ctx, simd_float3 worldPosM, float acidEtchDelta, float charDelta,
								   float stainDelta ) noexcept;

	static constexpr size_t kGpuSlotSubstrateTableBuffer = 0u;
	static constexpr size_t kGpuSlotTexPorosityAtlas = 1u;
	static constexpr size_t kGpuSlotTexSubstrateFeedbackAtlas = 2u;
	static constexpr size_t kGpuSlotCount = 3u;

	PorousSubstratePort() noexcept = default;
	PorousSubstratePort( const PorousSubstratePort& ) = delete;
	PorousSubstratePort& operator=( const PorousSubstratePort& ) = delete;

	void configure( bool enabled ) noexcept { enabled_ = enabled; }

	void release() noexcept {
		enabled_ = false;
		producers_.clear();
		feedbackReceivers_.clear();
		gpuHandles_.clear();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept { return enabled_ && !producers_.empty(); }
	[[nodiscard]] bool hasFeedbackReceivers() const noexcept { return enabled_ && !feedbackReceivers_.empty(); }
	[[nodiscard]] uint32_t producerCount() const noexcept { return enabled_ ? producers_.count() : 0u; }

	[[nodiscard]] ProducerHandle registerProducer( SampleFn fn, void* ctx ) noexcept {
		return enabled_ ? producers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterProducer( ProducerHandle handle ) noexcept { return producers_.remove( handle ); }

	[[nodiscard]] ProducerHandle registerFeedbackReceiver( FeedbackFn fn, void* ctx ) noexcept {
		return enabled_ ? feedbackReceivers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterFeedbackReceiver( ProducerHandle handle ) noexcept {
		return feedbackReceivers_.remove( handle );
	}

	void clearProducers() noexcept {
		producers_.clear();
		feedbackReceivers_.clear();
	}

	[[nodiscard]] PorousSubstrateSample samplePorousSubstrate( simd_float3 worldPosM ) const noexcept {
		PorousSubstrateSample out{};
		if ( !hasProducers() ) {
			return out;
		}
		const uint32_t n = producers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			PorousSubstrateSample s{};
			if ( producers_[i].fn( producers_[i].ctx, worldPosM, s ) ) {
				return s;
			}
		}
		return out;
	}

	[[nodiscard]] PorousSubstrateSample
	samplePorousSubstrate( engine::units::Pos3Meters worldPosM ) const noexcept {
		return samplePorousSubstrate( worldPosM.raw() );
	}

	uint32_t applySurfaceFeedback( simd_float3 worldPosM, float acidEtchDelta, float charDelta,
								   float stainDelta ) const noexcept {
		if ( !hasFeedbackReceivers() ) {
			return 0u;
		}
		const uint32_t n = feedbackReceivers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			feedbackReceivers_[i].fn( feedbackReceivers_[i].ctx, worldPosM, acidEtchDelta, charDelta,
									  stainDelta );
		}
		return n;
	}

	uint32_t applySurfaceFeedback( engine::units::Pos3Meters worldPosM, float acidEtchDelta, float charDelta,
								   float stainDelta ) const noexcept {
		return applySurfaceFeedback( worldPosM.raw(), acidEtchDelta, charDelta, stainDelta );
	}

	void setGpuHandle( size_t slot, void* opaquePtr ) noexcept { gpuHandles_.set( slot, opaquePtr ); }
	[[nodiscard]] void* gpuHandle( size_t slot ) const noexcept { return gpuHandles_.get( slot ); }
	void clearGpuHandles() noexcept { gpuHandles_.clear(); }
	[[nodiscard]] bool hasGpuResources() const noexcept { return enabled_ && gpuHandles_.hasAny(); }

private:
	bool enabled_{ true };
	detail::ProducerSlotList<SampleFn> producers_{};
	detail::ProducerSlotList<FeedbackFn> feedbackReceivers_{};
	detail::GpuHandleSlots<kGpuSlotCount> gpuHandles_{};
};

// Port 5: Unified world geometry signed-distance and raycast port.
class UnifiedGeometryAndSdfPort {
public:
	using SdfFn = bool ( * )( void* ctx, simd_float3 worldPosM, SdfSampleResult& outResult ) noexcept;
	using RaycastFn = bool ( * )( void* ctx, simd_float3 originM, simd_float3 dirUnit, float maxDistM,
								  RaycastHitResult& outHit ) noexcept;

	static constexpr size_t kGpuSlotWorldTlas = 0u;
	static constexpr size_t kGpuSlotColliderSdfBuffer = 1u;
	static constexpr size_t kGpuSlotCount = 2u;

	UnifiedGeometryAndSdfPort() noexcept = default;
	UnifiedGeometryAndSdfPort( const UnifiedGeometryAndSdfPort& ) = delete;
	UnifiedGeometryAndSdfPort& operator=( const UnifiedGeometryAndSdfPort& ) = delete;

	void configure( bool enabled ) noexcept { enabled_ = enabled; }

	void release() noexcept {
		enabled_ = false;
		sdfProducers_.clear();
		raycastProducers_.clear();
		gpuHandles_.clear();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept {
		return enabled_ && ( !sdfProducers_.empty() || !raycastProducers_.empty() );
	}
	[[nodiscard]] bool hasSdfProducers() const noexcept { return enabled_ && !sdfProducers_.empty(); }
	[[nodiscard]] bool hasRaycastProducers() const noexcept { return enabled_ && !raycastProducers_.empty(); }
	[[nodiscard]] uint32_t producerCount() const noexcept {
		return enabled_ ? ( sdfProducers_.count() + raycastProducers_.count() ) : 0u;
	}

	[[nodiscard]] ProducerHandle registerSdfProducer( SdfFn fn, void* ctx ) noexcept {
		return enabled_ ? sdfProducers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterSdfProducer( ProducerHandle handle ) noexcept { return sdfProducers_.remove( handle ); }

	[[nodiscard]] ProducerHandle registerRaycastProducer( RaycastFn fn, void* ctx ) noexcept {
		return enabled_ ? raycastProducers_.add( fn, ctx ) : kInvalidProducerHandle;
	}

	bool unregisterRaycastProducer( ProducerHandle handle ) noexcept {
		return raycastProducers_.remove( handle );
	}

	void clearProducers() noexcept {
		sdfProducers_.clear();
		raycastProducers_.clear();
	}

	[[nodiscard]] SdfSampleResult sampleSignedDistanceDetailed( simd_float3 worldPosM ) const noexcept {
		SdfSampleResult best{};
		if ( !hasSdfProducers() ) {
			return best;
		}
		const uint32_t n = sdfProducers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			SdfSampleResult cand{};
			if ( sdfProducers_[i].fn( sdfProducers_[i].ctx, worldPosM, cand ) && cand.valid &&
				 std::isfinite( cand.signedDistanceM ) ) {
				if ( !best.valid || cand.signedDistanceM < best.signedDistanceM ) {
					best = cand;
				}
			}
		}
		return best;
	}

	[[nodiscard]] float sampleSignedDistance( simd_float3 worldPosM,
											  simd_float3* outNormal = nullptr ) const noexcept {
		const SdfSampleResult res = sampleSignedDistanceDetailed( worldPosM );
		if ( outNormal != nullptr ) {
			*outNormal = res.normal;
		}
		return res.signedDistanceM;
	}

	[[nodiscard]] float sampleSignedDistance( engine::units::Pos3Meters worldPosM,
											  simd_float3* outNormal = nullptr ) const noexcept {
		return sampleSignedDistance( worldPosM.raw(), outNormal );
	}

	[[nodiscard]] RaycastHitResult raycast( simd_float3 originM, simd_float3 dir,
											float maxDistM ) const noexcept {
		RaycastHitResult best{};
		if ( !hasRaycastProducers() || !std::isfinite( maxDistM ) || maxDistM <= 0.0f ) {
			return best;
		}
		const float lenSq = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
		if ( !std::isfinite( lenSq ) || lenSq <= 1.0e-12f ) {
			return best;
		}
		const float invLen = 1.0f / std::sqrt( lenSq );
		const simd_float3 dirUnit{ dir.x * invLen, dir.y * invLen, dir.z * invLen };
		float closestDist = maxDistM;

		const uint32_t n = raycastProducers_.count();
		for ( uint32_t i = 0u; i < n; ++i ) {
			RaycastHitResult cand{};
			if ( raycastProducers_[i].fn( raycastProducers_[i].ctx, originM, dirUnit, closestDist, cand ) &&
				 cand.hit && std::isfinite( cand.distanceM ) && cand.distanceM >= 0.0f &&
				 cand.distanceM <= closestDist ) {
				if ( !best.hit || cand.distanceM < best.distanceM ) {
					best = cand;
					closestDist = cand.distanceM;
				}
			}
		}
		return best;
	}

	void setGpuHandle( size_t slot, void* opaquePtr ) noexcept { gpuHandles_.set( slot, opaquePtr ); }
	[[nodiscard]] void* gpuHandle( size_t slot ) const noexcept { return gpuHandles_.get( slot ); }
	void clearGpuHandles() noexcept { gpuHandles_.clear(); }
	[[nodiscard]] bool hasGpuResources() const noexcept { return enabled_ && gpuHandles_.hasAny(); }

private:
	bool enabled_{ true };
	detail::ProducerSlotList<SdfFn> sdfProducers_{};
	detail::ProducerSlotList<RaycastFn> raycastProducers_{};
	detail::GpuHandleSlots<kGpuSlotCount> gpuHandles_{};
};

// Port 6: Inline 32-light spectral illuminant span (0 heap allocations).
class SpectralIlluminantPort {
public:
	SpectralIlluminantPort() noexcept = default;
	SpectralIlluminantPort( const SpectralIlluminantPort& ) = delete;
	SpectralIlluminantPort& operator=( const SpectralIlluminantPort& ) = delete;

	void configure( bool enabled ) noexcept {
		enabled_ = enabled;
		if ( !enabled ) {
			clear();
		}
	}

	void release() noexcept {
		enabled_ = false;
		clear();
	}

	void clear() noexcept {
		count_ = 0u;
		dominantIndex_ = 0u;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool hasProducers() const noexcept { return enabled_ && count_ > 0u; }
	[[nodiscard]] uint32_t count() const noexcept { return enabled_ ? count_ : 0u; }

	bool pushIlluminant( const SpectralIlluminantSample& light ) noexcept {
		if ( !enabled_ || count_ >= kFieldBusMaxActiveIlluminants ) {
			return false;
		}
		const uint32_t idx = count_++;
		illuminants_[idx] = light;
		if ( idx == 0u ) {
			dominantIndex_ = 0u;
		} else {
			const auto& curDom = illuminants_[dominantIndex_];
			const bool newExplicitDom = ( light.flags & kIlluminantFlagDominant ) != 0u;
			const bool curExplicitDom = ( curDom.flags & kIlluminantFlagDominant ) != 0u;
			if ( ( newExplicitDom && !curExplicitDom ) ||
				 ( newExplicitDom == curExplicitDom && light.intensityLux > curDom.intensityLux ) ) {
				dominantIndex_ = idx;
			}
		}
		return true;
	}

	void setIlluminants( std::span<const SpectralIlluminantSample> lights ) noexcept {
		clear();
		if ( !enabled_ ) {
			return;
		}
		for ( const auto& light : lights ) {
			if ( !pushIlluminant( light ) ) {
				break;
			}
		}
	}

	[[nodiscard]] std::span<const SpectralIlluminantSample> activeIlluminants() const noexcept {
		if ( !enabled_ || count_ == 0u ) {
			return {};
		}
		return std::span<const SpectralIlluminantSample>( illuminants_.data(), static_cast<size_t>( count_ ) );
	}

	[[nodiscard]] SpectralIlluminantSample dominantIlluminant() const noexcept {
		if ( !enabled_ || count_ == 0u ) {
			return SpectralIlluminantSample{};
		}
		return illuminants_[dominantIndex_];
	}

private:
	bool enabled_{ true };
	std::array<SpectralIlluminantSample, kFieldBusMaxActiveIlluminants> illuminants_{};
	uint32_t count_{ 0u };
	uint32_t dominantIndex_{ 0u };
};

// Emergent cross-system synergy helpers (pure inline, zero coupling, 0 allocs).

// Dry -> wet hydroplaning -> oil/blood slip -> sticky resin -> rough dried crust.
[[nodiscard]] inline float computeEffectiveFootingFriction( float baseFriction,
															const SurfaceLiquidSample& surf ) noexcept {
	const float safeBase = std::clamp( detail::finiteOr( baseFriction, 0.0f ), 0.0f, 4.0f );
	if ( safeBase <= 0.0f ) {
		return 0.0f;
	}
	const float film = std::max( 0.0f, detail::finiteOr( surf.filmThicknessMm, 0.0f ) );
	const float sat = detail::clamp01( surf.poreSaturation01 );
	const float age = std::max( 0.0f, detail::finiteOr( surf.ageSec, 0.0f ) );
	const uint32_t flags = surf.surfaceFlags;
	const float baseMult = std::clamp( detail::finiteOr( surf.frictionMultiplier, 1.0f ), 0.05f, 1.5f );

	constexpr uint32_t kActiveSurfFlags = kSurfFlagStandingPuddle | kSurfFlagCoagulated |
										  kSurfFlagEfflorescent | kSurfFlagCracked | kSurfFlagFlammableOil |
										  kSurfFlagStickyResin | kSurfFlagSlurryMud | kSurfFlagFrozenIce;
	if ( film <= 1.0e-4f && sat <= 1.0e-4f && ( flags & kActiveSurfFlags ) == 0u ) {
		return safeBase * baseMult;
	}

	float regimeMult = baseMult;

	if ( ( flags & kSurfFlagFrozenIce ) != 0u ) {
		regimeMult *= 0.14f;
	} else {
		const bool isBlood = ( surf.primarySpeciesId == kLiquidSpeciesArterialBlood ||
							   surf.primarySpeciesId == kLiquidSpeciesVenousBlood );
		const bool isOil =
			( ( flags & kSurfFlagFlammableOil ) != 0u || surf.primarySpeciesId == kLiquidSpeciesLampOil );
		const bool isSticky =
			( ( flags & kSurfFlagStickyResin ) != 0u || surf.primarySpeciesId == kLiquidSpeciesPlantResin ||
			  surf.primarySpeciesId == kLiquidSpeciesTarPitch );
		const bool isMud =
			( ( flags & kSurfFlagSlurryMud ) != 0u || surf.primarySpeciesId == kLiquidSpeciesMudSlurry );
		const bool hasCrust =
			( ( flags & ( kSurfFlagCoagulated | kSurfFlagEfflorescent | kSurfFlagCracked ) ) != 0u );

		if ( isSticky ) {
			regimeMult *= 1.28f;
		} else if ( isBlood ) {
			const float coagFrac = ( ( flags & kSurfFlagCoagulated ) != 0u )
									   ? 1.0f
									   : std::clamp( ( age - 600.0f ) / 3000.0f, 0.0f, 1.0f );
			if ( coagFrac >= 0.85f && film < 0.15f ) {
				regimeMult *= 1.18f;
				if ( ( flags & kSurfFlagCracked ) != 0u ) {
					regimeMult *= 1.06f;
				}
			} else {
				const float hydro = 1.0f / ( 1.0f + 0.35f * film );
				const float bloodLub = 0.44f + 0.68f * coagFrac;
				regimeMult *= hydro * bloodLub;
			}
		} else if ( isOil ) {
			const float oilFilm = std::clamp( film * 2.0f + sat * 0.5f, 0.2f, 1.0f );
			regimeMult *= ( 1.0f - 0.68f * oilFilm );
		} else if ( isMud ) {
			regimeMult *= 0.48f;
		} else if ( hasCrust && film < 0.15f ) {
			regimeMult *= 1.16f;
		} else if ( film > 0.0f || ( flags & kSurfFlagStandingPuddle ) != 0u ) {
			float hydro = 1.0f / ( 1.0f + 0.35f * film );
			if ( ( flags & kSurfFlagStandingPuddle ) != 0u ) {
				hydro *= 0.85f;
			}
			regimeMult *= hydro;
		} else if ( sat > 0.0f ) {
			regimeMult *= ( 1.0f - 0.15f * sat );
		}
	}

	return safeBase * std::clamp( regimeMult, 0.05f, 1.5f );
}

// Fisher-Rumpf capillary liquid-bridge cohesion stress (Pa) for DEM wet granular media.
// Peaks in the funicular regime (S ~ 0.15..0.55, exact peak at S = 1/3) and vanishes at S = 0 and S = 1.
[[nodiscard]] inline float computeCapillaryLiquidBridgeCohesion( const SurfaceLiquidSample& surf,
																 float grainRadiusM ) noexcept {
	if ( !std::isfinite( grainRadiusM ) || grainRadiusM <= 0.0f ) {
		return 0.0f;
	}
	if ( ( surf.surfaceFlags & kSurfFlagFrozenIce ) != 0u ) {
		return 0.0f;
	}
	const float sat = detail::clamp01( surf.poreSaturation01 );
	if ( sat <= 1.0e-5f || sat >= 1.0f - 1.0e-5f ) {
		return 0.0f;
	}
	// Fully flooded puddles erase air-liquid menisci when pores are saturated.
	if ( ( surf.surfaceFlags & kSurfFlagStandingPuddle ) != 0u && sat >= 0.98f ) {
		return 0.0f;
	}

	float gammaNpm = kWaterSurfaceTensionNpm;
	switch ( surf.primarySpeciesId ) {
		case kLiquidSpeciesSaltBrine:
			gammaNpm = 0.076f;
			break;
		case kLiquidSpeciesArterialBlood:
		case kLiquidSpeciesVenousBlood:
			gammaNpm = 0.056f;
			break;
		case kLiquidSpeciesLampOil:
			gammaNpm = 0.030f;
			break;
		case kLiquidSpeciesPlantResin:
		case kLiquidSpeciesTarPitch:
			gammaNpm = 0.045f;
			break;
		default:
			break;
	}

	// Normalized Beta(alpha=0.75, beta=1.50) envelope: exact 0 at S=0,1; exact 1.0 peak at S=1/3.
	constexpr float kInvPeakNorm = 4.18772191f;
	const float sqrtS = std::sqrt( sat );
	const float sPow075 = sqrtS * std::sqrt( sqrtS );
	const float oneMinusS = 1.0f - sat;
	const float oneMinusSPow15 = oneMinusS * std::sqrt( oneMinusS );
	const float regimeFactor = std::clamp( kInvPeakNorm * sPow075 * oneMinusSPow15, 0.0f, 1.0f );

	const float safeRadius = std::max( grainRadiusM, 1.0e-6f );
	return ( 3.0f * gammaNpm / safeRadius ) * regimeFactor;
}

// Normalized 5-way wet foley synthesis weights + high-frequency pore-sealing acoustic absorption shift.
[[nodiscard]] inline AcousticWetFoleyBlend
computeAcousticWetFoleyBlend( const SurfaceLiquidSample& surf ) noexcept {
	AcousticWetFoleyBlend out{};
	const float film = std::max( 0.0f, detail::finiteOr( surf.filmThicknessMm, 0.0f ) );
	const float sat = detail::clamp01( surf.poreSaturation01 );
	const float age = std::max( 0.0f, detail::finiteOr( surf.ageSec, 0.0f ) );
	const uint32_t flags = surf.surfaceFlags;

	const bool isMudOrSticky = ( ( flags & ( kSurfFlagSlurryMud | kSurfFlagStickyResin ) ) != 0u ||
								 surf.primarySpeciesId == kLiquidSpeciesMudSlurry ||
								 surf.primarySpeciesId == kLiquidSpeciesPlantResin ||
								 surf.primarySpeciesId == kLiquidSpeciesTarPitch );
	const bool isDriedBrine =
		( surf.primarySpeciesId == kLiquidSpeciesSaltBrine && film < 0.15f && age > 600.0f );
	const bool isCrust =
		( ( flags & ( kSurfFlagEfflorescent | kSurfFlagCracked | kSurfFlagFrozenIce ) ) != 0u ||
		  ( ( flags & kSurfFlagCoagulated ) != 0u && film < 0.25f ) || isDriedBrine );

	float splashRaw = 0.0f;
	if ( !isCrust || ( flags & kSurfFlagStandingPuddle ) != 0u ) {
		splashRaw = std::clamp( ( film - 0.15f ) / 1.5f, 0.0f, 1.0f ) * 1.8f +
					( ( flags & kSurfFlagStandingPuddle ) != 0u ? 1.5f : 0.0f );
		if ( isMudOrSticky ) {
			splashRaw *= 0.35f;
		}
	}

	float stickyMudRaw = 0.0f;
	if ( isMudOrSticky ) {
		stickyMudRaw = 2.4f * std::max( sat, std::clamp( film * 0.5f, 0.35f, 1.0f ) );
	}

	float crunchyCrustRaw = 0.0f;
	if ( isCrust ) {
		const float dryness = std::clamp( 1.0f - film * 2.0f, 0.1f, 1.0f );
		crunchyCrustRaw = dryness * ( 1.8f + ( ( flags & kSurfFlagEfflorescent ) != 0u ? 1.0f : 0.0f ) +
									  ( ( flags & kSurfFlagCracked ) != 0u ? 0.6f : 0.0f ) );
	}

	float dampRaw = 0.0f;
	if ( !( crunchyCrustRaw > 0.5f && film < 0.05f && sat < 0.15f ) ) {
		dampRaw = std::clamp( sat * 1.1f + std::clamp( film * 2.0f, 0.0f, 0.8f ), 0.0f, 1.2f ) *
				  std::clamp( 1.0f - 0.5f * std::min( splashRaw + stickyMudRaw, 1.0f ), 0.15f, 1.0f );
	}

	const float wetTotal = dampRaw + splashRaw + stickyMudRaw + crunchyCrustRaw;
	const float dryRaw = std::max( 0.0f, 1.0f - std::min( 1.0f, wetTotal ) );
	const float sum = dryRaw + wetTotal;

	if ( sum > 1.0e-6f ) {
		const float invSum = 1.0f / sum;
		out.dryWeight = dryRaw * invSum;
		out.dampWeight = dampRaw * invSum;
		out.splashWeight = splashRaw * invSum;
		out.stickyMudWeight = stickyMudRaw * invSum;
		out.crunchyCrustWeight = crunchyCrustRaw * invSum;
	}

	const float baseShift = detail::finiteOr( surf.acousticAbsorptionShift, 0.0f );
	out.highFreqAbsorptionDelta =
		std::clamp( baseShift - 0.25f * sat - 0.15f * std::clamp( film * 0.5f, 0.0f, 1.0f ) +
						0.12f * out.crunchyCrustWeight,
					-1.0f, 1.0f );
	return out;
}

// Olfactory & visual trail emission for SensoryCortex consumers (age-attenuated volatiles + stain contrast).
[[nodiscard]] inline SensoryTrailEmission
computeSensoryTrailEmission( const SurfaceLiquidSample& surf ) noexcept {
	SensoryTrailEmission out{};
	const float film = std::max( 0.0f, detail::finiteOr( surf.filmThicknessMm, 0.0f ) );
	const float sat = detail::clamp01( surf.poreSaturation01 );
	const float age = std::max( 0.0f, detail::finiteOr( surf.ageSec, 0.0f ) );
	const float vol = detail::clamp01( surf.scentVolatility01 );
	const float baseContrast = detail::clamp01( surf.visualTrailContrast01 );
	const uint32_t flags = surf.surfaceFlags;

	out.estimatedAgeSec = age;

	switch ( surf.primarySpeciesId ) {
		case kLiquidSpeciesArterialBlood:
		case kLiquidSpeciesVenousBlood:
			out.smellChemicalClass = kSmellClassBlood;
			break;
		case kLiquidSpeciesLampOil:
		case kLiquidSpeciesTarPitch:
			out.smellChemicalClass = kSmellClassOilHydrocarbon;
			break;
		case kLiquidSpeciesAcidCorrosive:
			out.smellChemicalClass = kSmellClassCorrosiveAcid;
			break;
		case kLiquidSpeciesSaltBrine:
			out.smellChemicalClass = kSmellClassSaltBrine;
			break;
		case kLiquidSpeciesMudSlurry:
			out.smellChemicalClass = kSmellClassWetOrganic;
			break;
		case kLiquidSpeciesPlantResin:
			out.smellChemicalClass = kSmellClassAromaticResin;
			break;
		case kLiquidSpeciesFreshWater:
			out.smellChemicalClass = kSmellClassFreshWater;
			break;
		case kLiquidSpeciesInkDye:
			out.smellChemicalClass = kSmellClassSolventToxic;
			break;
		case kLiquidSpeciesNone:
			if ( ( flags & kSurfFlagFlammableOil ) != 0u ) {
				out.smellChemicalClass = kSmellClassOilHydrocarbon;
			} else if ( ( flags & kSurfFlagCorrosive ) != 0u ) {
				out.smellChemicalClass = kSmellClassCorrosiveAcid;
			} else {
				out.smellChemicalClass = kSmellClassNone;
			}
			break;
		default:
			out.smellChemicalClass = ( vol > 0.0f ) ? kSmellClassWetOrganic : kSmellClassNone;
			break;
	}

	if ( vol > 0.0f && out.smellChemicalClass != kSmellClassNone ) {
		const float tauSec = ( ( flags & kSurfFlagFlammableOil ) != 0u ) ? 7200.0f : 3600.0f;
		const float freshness = 0.08f + 0.92f * std::exp( -age / tauSec );
		const float moistureBoost =
			std::clamp( 0.35f + 0.65f * std::max( std::clamp( film * 2.0f, 0.0f, 1.0f ), sat ), 0.25f, 1.0f );
		const float coagFactor = ( ( flags & kSurfFlagCoagulated ) != 0u ) ? 0.35f : 1.0f;
		out.smellIntensity01 = std::clamp( vol * freshness * moistureBoost * coagFactor, 0.0f, 1.0f );
	}

	if ( baseContrast > 0.0f ) {
		const float stainRetention = 0.55f + 0.45f * std::exp( -age / 172800.0f );
		const float wetSheenBoost = 0.08f * std::clamp( film, 0.0f, 1.0f ) * baseContrast;
		out.visualTrailContrast01 = std::clamp( baseContrast * stainRetention + wetSheenBoost, 0.0f, 1.0f );
	}
	return out;
}

// 6-port PhysicalFieldBus aggregator (0 heap bytes when detached or disabled).
class PhysicalFieldBus {
public:
	PhysicalFieldBus() noexcept = default;
	explicit PhysicalFieldBus( const PhysicalFieldBusConfig& cfg ) { initialize( cfg ); }
	PhysicalFieldBus( const PhysicalFieldBus& ) = delete;
	PhysicalFieldBus& operator=( const PhysicalFieldBus& ) = delete;
	PhysicalFieldBus( PhysicalFieldBus&& ) = delete;
	PhysicalFieldBus& operator=( PhysicalFieldBus&& ) = delete;

	void initialize( const PhysicalFieldBusConfig& cfg ) {
		config_ = cfg;
		initialized_ = true;
		frameIndex_ = 0ull;
		velocityPressure_.configure( cfg.enableVelocityPressurePort, cfg.maxPressureImpulseEventsPerFrame,
									 cfg.strictZeroAllocSteadyState );
		surfaceLiquid_.configure( cfg.enableSurfaceLiquidPort, cfg.maxSurfaceDepositEventsPerFrame,
								  cfg.strictZeroAllocSteadyState );
		thermalPhase_.configure( cfg.enableThermalPhasePort );
		porousSubstrate_.configure( cfg.enablePorousSubstratePort );
		geometrySdf_.configure( cfg.enableGeometrySdfPort );
		spectralIlluminants_.configure( cfg.enableSpectralIlluminantPort );
	}

	void shutdown() noexcept {
		velocityPressure_.release();
		surfaceLiquid_.release();
		thermalPhase_.release();
		porousSubstrate_.release();
		geometrySdf_.release();
		spectralIlluminants_.release();
		initialized_ = false;
		frameIndex_ = 0ull;
	}

	void beginFrame() noexcept {
		++frameIndex_;
		velocityPressure_.beginFrame();
		surfaceLiquid_.beginFrame();
	}

	[[nodiscard]] const PhysicalFieldBusConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint64_t frameIndex() const noexcept { return frameIndex_; }

	[[nodiscard]] size_t totalRingAllocatedBytes() const noexcept {
		return velocityPressure_.allocatedBytes() + surfaceLiquid_.allocatedBytes();
	}

	[[nodiscard]] bool anyProducerAttached() const noexcept {
		return velocityPressure_.hasProducers() || surfaceLiquid_.hasProducers() ||
			   thermalPhase_.hasProducers() || porousSubstrate_.hasProducers() || geometrySdf_.hasProducers() ||
			   spectralIlluminants_.hasProducers();
	}

	[[nodiscard]] VelocityAndPressurePort& velocityPressure() noexcept { return velocityPressure_; }
	[[nodiscard]] const VelocityAndPressurePort& velocityPressure() const noexcept { return velocityPressure_; }

	[[nodiscard]] SurfaceDepositAndLiquidPort& surfaceLiquid() noexcept { return surfaceLiquid_; }
	[[nodiscard]] const SurfaceDepositAndLiquidPort& surfaceLiquid() const noexcept { return surfaceLiquid_; }

	[[nodiscard]] ThermalAndPhasePort& thermalPhase() noexcept { return thermalPhase_; }
	[[nodiscard]] const ThermalAndPhasePort& thermalPhase() const noexcept { return thermalPhase_; }

	[[nodiscard]] PorousSubstratePort& porousSubstrate() noexcept { return porousSubstrate_; }
	[[nodiscard]] const PorousSubstratePort& porousSubstrate() const noexcept { return porousSubstrate_; }

	[[nodiscard]] UnifiedGeometryAndSdfPort& geometrySdf() noexcept { return geometrySdf_; }
	[[nodiscard]] const UnifiedGeometryAndSdfPort& geometrySdf() const noexcept { return geometrySdf_; }

	[[nodiscard]] SpectralIlluminantPort& spectralIlluminants() noexcept { return spectralIlluminants_; }
	[[nodiscard]] const SpectralIlluminantPort& spectralIlluminants() const noexcept {
		return spectralIlluminants_;
	}

	// Zero-cost bus-level synergy queries: 1 branch skip when detached or disabled in config.
	[[nodiscard]] float sampleEffectiveFootingFriction( float baseFriction,
														simd_float3 worldPosM ) const noexcept {
		if ( !surfaceLiquid_.hasProducers() ) {
			return baseFriction;
		}
		return computeEffectiveFootingFriction( baseFriction, surfaceLiquid_.sampleSurfaceLiquid( worldPosM ) );
	}

	[[nodiscard]] float sampleCapillaryCohesion( simd_float3 worldPosM, float grainRadiusM ) const noexcept {
		if ( !surfaceLiquid_.hasProducers() ) {
			return 0.0f;
		}
		return computeCapillaryLiquidBridgeCohesion( surfaceLiquid_.sampleSurfaceLiquid( worldPosM ),
													 grainRadiusM );
	}

	[[nodiscard]] AcousticWetFoleyBlend sampleAcousticWetFoley( simd_float3 worldPosM ) const noexcept {
		if ( !config_.enableAudioAcousticsSynergy || !surfaceLiquid_.hasProducers() ) {
			return AcousticWetFoleyBlend{};
		}
		return computeAcousticWetFoleyBlend( surfaceLiquid_.sampleSurfaceLiquid( worldPosM ) );
	}

	[[nodiscard]] SensoryTrailEmission sampleSensoryTrail( simd_float3 worldPosM ) const noexcept {
		if ( !config_.enableAiSensesSynergy || !surfaceLiquid_.hasProducers() ) {
			return SensoryTrailEmission{};
		}
		return computeSensoryTrailEmission( surfaceLiquid_.sampleSurfaceLiquid( worldPosM ) );
	}

private:
	PhysicalFieldBusConfig config_{};
	VelocityAndPressurePort velocityPressure_{};
	SurfaceDepositAndLiquidPort surfaceLiquid_{};
	ThermalAndPhasePort thermalPhase_{};
	PorousSubstratePort porousSubstrate_{};
	UnifiedGeometryAndSdfPort geometrySdf_{};
	SpectralIlluminantPort spectralIlluminants_{};
	uint64_t frameIndex_{ 0ull };
	bool initialized_{ false };
};

#ifdef __OBJC__

// Non-owning Objective-C++ GPU view binders (free functions preserve identical class ODR across .cpp/.mm).
#if __has_feature( objc_arc )
#define ORRA_PFB_TO_OPAQUE( obj ) ( (__bridge void*)( obj ) )
#define ORRA_PFB_FROM_OPAQUE( T, ptr ) ( ( __bridge T )( ptr ) )
#else
#define ORRA_PFB_TO_OPAQUE( obj ) ( (void*)( obj ) )
#define ORRA_PFB_FROM_OPAQUE( T, ptr ) ( (T)( ptr ) )
#endif

inline void setGpuView( VelocityAndPressurePort& port, const VelocityPressureGpuView& view ) noexcept {
	port.setGpuHandle( VelocityAndPressurePort::kGpuSlotVdbBrickTable,
					   ORRA_PFB_TO_OPAQUE( view.vdbBrickTable ) );
	port.setGpuHandle( VelocityAndPressurePort::kGpuSlotVdbVelDivPool,
					   ORRA_PFB_TO_OPAQUE( view.vdbVelDivPool ) );
	port.setGpuHandle( VelocityAndPressurePort::kGpuSlotVortexBuffer, ORRA_PFB_TO_OPAQUE( view.vortexBuffer ) );
	port.setGpuHandle( VelocityAndPressurePort::kGpuSlotBlastPressureGrid,
					   ORRA_PFB_TO_OPAQUE( view.blastPressureGrid ) );
	port.setGpuHandle( VelocityAndPressurePort::kGpuSlotApicVelocityGrid,
					   ORRA_PFB_TO_OPAQUE( view.apicVelocityGrid ) );
}

[[nodiscard]] inline VelocityPressureGpuView getGpuView( const VelocityAndPressurePort& port ) noexcept {
	VelocityPressureGpuView view{};
	view.vdbBrickTable =
		ORRA_PFB_FROM_OPAQUE( id<MTLBuffer>, port.gpuHandle( VelocityAndPressurePort::kGpuSlotVdbBrickTable ) );
	view.vdbVelDivPool =
		ORRA_PFB_FROM_OPAQUE( id<MTLBuffer>, port.gpuHandle( VelocityAndPressurePort::kGpuSlotVdbVelDivPool ) );
	view.vortexBuffer =
		ORRA_PFB_FROM_OPAQUE( id<MTLBuffer>, port.gpuHandle( VelocityAndPressurePort::kGpuSlotVortexBuffer ) );
	view.blastPressureGrid = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( VelocityAndPressurePort::kGpuSlotBlastPressureGrid ) );
	view.apicVelocityGrid = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( VelocityAndPressurePort::kGpuSlotApicVelocityGrid ) );
	return view;
}

inline void setGpuView( SurfaceDepositAndLiquidPort& port, const SurfaceLiquidGpuView& view ) noexcept {
	port.setGpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotDepositEventRing,
					   ORRA_PFB_TO_OPAQUE( view.depositEventRing ) );
	port.setGpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotDepositCounterBuf,
					   ORRA_PFB_TO_OPAQUE( view.depositCounterBuf ) );
	port.setGpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotLiquidSpeciesTable,
					   ORRA_PFB_TO_OPAQUE( view.liquidSpeciesTable ) );
	port.setGpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotTexLiquidStainAtlas,
					   ORRA_PFB_TO_OPAQUE( view.texLiquidStainAtlas ) );
	port.setGpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotTexLiquidOpticalAux,
					   ORRA_PFB_TO_OPAQUE( view.texLiquidOpticalAux ) );
}

[[nodiscard]] inline SurfaceLiquidGpuView getGpuView( const SurfaceDepositAndLiquidPort& port ) noexcept {
	SurfaceLiquidGpuView view{};
	view.depositEventRing = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotDepositEventRing ) );
	view.depositCounterBuf = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotDepositCounterBuf ) );
	view.liquidSpeciesTable = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotLiquidSpeciesTable ) );
	view.texLiquidStainAtlas = ORRA_PFB_FROM_OPAQUE(
		id<MTLTexture>, port.gpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotTexLiquidStainAtlas ) );
	view.texLiquidOpticalAux = ORRA_PFB_FROM_OPAQUE(
		id<MTLTexture>, port.gpuHandle( SurfaceDepositAndLiquidPort::kGpuSlotTexLiquidOpticalAux ) );
	return view;
}

inline void setGpuView( ThermalAndPhasePort& port, const ThermalPhaseGpuView& view ) noexcept {
	port.setGpuHandle( ThermalAndPhasePort::kGpuSlotThermalFieldBuffer,
					   ORRA_PFB_TO_OPAQUE( view.thermalFieldBuffer ) );
	port.setGpuHandle( ThermalAndPhasePort::kGpuSlotCombustionGridBuffer,
					   ORRA_PFB_TO_OPAQUE( view.combustionGridBuffer ) );
	port.setGpuHandle( ThermalAndPhasePort::kGpuSlotTexThermalAtlas,
					   ORRA_PFB_TO_OPAQUE( view.texThermalAtlas ) );
}

[[nodiscard]] inline ThermalPhaseGpuView getGpuView( const ThermalAndPhasePort& port ) noexcept {
	ThermalPhaseGpuView view{};
	view.thermalFieldBuffer = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( ThermalAndPhasePort::kGpuSlotThermalFieldBuffer ) );
	view.combustionGridBuffer = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( ThermalAndPhasePort::kGpuSlotCombustionGridBuffer ) );
	view.texThermalAtlas =
		ORRA_PFB_FROM_OPAQUE( id<MTLTexture>, port.gpuHandle( ThermalAndPhasePort::kGpuSlotTexThermalAtlas ) );
	return view;
}

inline void setGpuView( PorousSubstratePort& port, const PorousSubstrateGpuView& view ) noexcept {
	port.setGpuHandle( PorousSubstratePort::kGpuSlotSubstrateTableBuffer,
					   ORRA_PFB_TO_OPAQUE( view.substrateTableBuffer ) );
	port.setGpuHandle( PorousSubstratePort::kGpuSlotTexPorosityAtlas,
					   ORRA_PFB_TO_OPAQUE( view.texPorosityAtlas ) );
	port.setGpuHandle( PorousSubstratePort::kGpuSlotTexSubstrateFeedbackAtlas,
					   ORRA_PFB_TO_OPAQUE( view.texSubstrateFeedbackAtlas ) );
}

[[nodiscard]] inline PorousSubstrateGpuView getGpuView( const PorousSubstratePort& port ) noexcept {
	PorousSubstrateGpuView view{};
	view.substrateTableBuffer = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( PorousSubstratePort::kGpuSlotSubstrateTableBuffer ) );
	view.texPorosityAtlas =
		ORRA_PFB_FROM_OPAQUE( id<MTLTexture>, port.gpuHandle( PorousSubstratePort::kGpuSlotTexPorosityAtlas ) );
	view.texSubstrateFeedbackAtlas = ORRA_PFB_FROM_OPAQUE(
		id<MTLTexture>, port.gpuHandle( PorousSubstratePort::kGpuSlotTexSubstrateFeedbackAtlas ) );
	return view;
}

inline void setGpuView( UnifiedGeometryAndSdfPort& port, const GeometrySdfGpuView& view ) noexcept {
	port.setGpuHandle( UnifiedGeometryAndSdfPort::kGpuSlotWorldTlas, ORRA_PFB_TO_OPAQUE( view.worldTlas ) );
	port.setGpuHandle( UnifiedGeometryAndSdfPort::kGpuSlotColliderSdfBuffer,
					   ORRA_PFB_TO_OPAQUE( view.colliderSdfBuffer ) );
}

[[nodiscard]] inline GeometrySdfGpuView getGpuView( const UnifiedGeometryAndSdfPort& port ) noexcept {
	GeometrySdfGpuView view{};
	view.worldTlas = ORRA_PFB_FROM_OPAQUE( id<MTLAccelerationStructure>,
										   port.gpuHandle( UnifiedGeometryAndSdfPort::kGpuSlotWorldTlas ) );
	view.colliderSdfBuffer = ORRA_PFB_FROM_OPAQUE(
		id<MTLBuffer>, port.gpuHandle( UnifiedGeometryAndSdfPort::kGpuSlotColliderSdfBuffer ) );
	return view;
}

#undef ORRA_PFB_TO_OPAQUE
#undef ORRA_PFB_FROM_OPAQUE

#endif // __OBJC__

} // namespace engine::core::fields
