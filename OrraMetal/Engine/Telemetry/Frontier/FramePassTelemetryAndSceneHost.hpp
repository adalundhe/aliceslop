#pragma once
#ifndef ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_HPP
#define ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_HPP

// ============================================================================
// Phase 1 Item 1 Implementation:
//   - FramePassTelemetryConfig strict ConfigReader loader
//   - 64-Stage Lockless ExtendedLivePassClock<N> (Compute + Vertex + Fragment + Blit)
//   - Lockless mach_continuous_time CpuSubScopeClock<M> & RAII ScopedCpuSubTimer<M>
//   - FixedFourSceneRoute::makeDefault4K60Route() & EngineSceneFrameHost
// ============================================================================

#include "Engine/Telemetry/Frontier/FramePassTelemetryAndSceneHost.h"

namespace engine::telemetry::frontier {

// ============================================================================
// 1. FramePassTelemetryConfig Implementation
// ============================================================================

inline bool FramePassTelemetryConfig::isValid() const noexcept {
	if ( targetWidth < 64u || targetWidth > 16384u ) {
		return false;
	}
	if ( targetHeight < 64u || targetHeight > 16384u ) {
		return false;
	}
	if ( targetFps < 1u || targetFps > 1000u ) {
		return false;
	}
	if ( !std::isfinite( frameBudgetMs ) || frameBudgetMs < 0.5 || frameBudgetMs > 1000.0 ) {
		return false;
	}
	if ( passClockFlights < 1u || passClockFlights > 65535u ) {
		return false;
	}
	if ( passClockHistory < 1u || passClockHistory > 1048576u ) {
		return false;
	}
	if ( cpuSubscopeHistory < 1u || cpuSubscopeHistory > 1048576u ) {
		return false;
	}
	if ( maxGpuStages < 1u || maxGpuStages > kMaxExtendedGpuStages ) {
		return false;
	}
	if ( !std::isfinite( districtCrossingBudgetMs ) || districtCrossingBudgetMs < 1.0 ||
		 districtCrossingBudgetMs > 5000.0 ) {
		return false;
	}
	if ( !std::isfinite( warmStartupBudgetS ) || warmStartupBudgetS < 0.05 || warmStartupBudgetS > 600.0 ) {
		return false;
	}
	if ( !std::isfinite( coldStartupBudgetS ) || coldStartupBudgetS < warmStartupBudgetS ||
		 coldStartupBudgetS > 600.0 ) {
		return false;
	}
	return true;
}

inline engine::core::ConfigResult<FramePassTelemetryConfig>
FramePassTelemetryConfig::fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
	engine::core::ConfigReader r( obj, filePath );
	(void)r.requireSchemaVersion( 1u );

	FramePassTelemetryConfig cfg{};
	cfg.targetWidth = r.requireUint( "target_width", 64u, 16384u );
	cfg.targetHeight = r.requireUint( "target_height", 64u, 16384u );
	cfg.targetFps = r.requireUint( "target_fps", 1u, 1000u );
	cfg.frameBudgetMs = r.requireDouble( "frame_budget_ms", 0.5, 1000.0 );
	cfg.passClockFlights = r.requireUint( "pass_clock_flights", 1u, 65535u );
	cfg.passClockHistory = r.requireUint( "pass_clock_history", 1u, 1048576u );
	cfg.cpuSubscopeHistory = r.requireUint( "cpu_subscope_history", 1u, 1048576u );
	cfg.maxGpuStages = r.requireUint( "max_gpu_stages", 1u, kMaxExtendedGpuStages );
	cfg.enableBlitPassTiming = r.requireBool( "enable_blit_pass_timing" );
	cfg.enableParallelCommandEncoding = r.requireBool( "enable_parallel_command_encoding" );
	cfg.forbidPerFrameCpuUploads = r.requireBool( "forbid_per_frame_cpu_uploads" );
	cfg.districtCrossingBudgetMs = r.requireDouble( "district_crossing_budget_ms", 1.0, 5000.0 );
	cfg.warmStartupBudgetS = r.requireDouble( "warm_startup_budget_s", 0.05, 600.0 );
	cfg.coldStartupBudgetS = r.requireDouble( "cold_startup_budget_s", 0.05, 600.0 );

	if ( r.ok() && cfg.coldStartupBudgetS < cfg.warmStartupBudgetS ) {
		r.fail( engine::core::ConfigErrorCode::RangeViolation, "cold_startup_budget_s",
				"cold_startup_budget_s must be greater than or equal to warm_startup_budget_s" );
	}

	if ( auto st = r.finishStrict(); !st ) {
		return engine::core::configErr<FramePassTelemetryConfig>( std::move( st ).error() );
	}
	return engine::core::configOk<FramePassTelemetryConfig>( std::move( cfg ) );
}

inline engine::core::ConfigResult<const FramePassTelemetryConfig*>
FramePassTelemetryConfig::loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
	return registry.loadEngine<FramePassTelemetryConfig>(
		"Telemetry/Frontier/FramePassTelemetryAndSceneHost" );
}

// ============================================================================
// 2. Canonical 36-Stage GPU Pipeline Catalog (Covers All 10 Pipeline Domains)
// ============================================================================

inline std::array<ExtendedPassStage, kCanonicalGpuStageCount> makeCanonical36StageCatalog() noexcept {
	return std::array<ExtendedPassStage, kCanonicalGpuStageCount>{ {
		// Shadows (cascades, local/clerestory, shadow atlas blit)
		{ "Shadows.Cascade0.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Shadows },
		{ "Shadows.Cascade1.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Shadows },
		{ "Shadows.Cascade2.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Shadows },
		{ "Shadows.LocalClerestory.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::Shadows },
		{ "Shadows.AtlasCopy.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },

		// Visibility / Opaque (Hi-Z, cluster cull, vertex+fragment, depth copy blit)
		{ "Visibility.HiZBuild.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::VisibilityOpaque },
		{ "Visibility.ClusterCull.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::VisibilityOpaque },
		{ "Visibility.Opaque.Vertex", ExtendedPassStageKind::Vertex,
		  ExtendedPassStageCategory::VisibilityOpaque },
		{ "Visibility.Opaque.Fragment", ExtendedPassStageKind::Fragment,
		  ExtendedPassStageCategory::VisibilityOpaque },
		{ "Visibility.DepthCopy.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },

		// Hair / Fibre (strand simulation, tile cull, fibre vertex+fragment)
		{ "Hair.StrandSim.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::HairFibre },
		{ "Hair.TileCull.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::HairFibre },
		{ "Hair.Fibre.Vertex", ExtendedPassStageKind::Vertex, ExtendedPassStageCategory::HairFibre },
		{ "Hair.Fibre.Fragment", ExtendedPassStageKind::Fragment, ExtendedPassStageCategory::HairFibre },

		// Dermal / Subsurface Scattering (pre-integrate, vertex+fragment, scatter blur)
		{ "Dermal.PreIntegrate.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::DermalSubsurface },
		{ "Dermal.SSS.Vertex", ExtendedPassStageKind::Vertex, ExtendedPassStageCategory::DermalSubsurface },
		{ "Dermal.SSS.Fragment", ExtendedPassStageKind::Fragment,
		  ExtendedPassStageCategory::DermalSubsurface },
		{ "Dermal.ScatterBlur.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::DermalSubsurface },

		// Wet-Lens / Refraction (droplet advect, refraction vertex+fragment, mip pyramid blit)
		{ "WetLens.DropletAdvect.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::WetLensRefraction },
		{ "WetLens.Refraction.Vertex", ExtendedPassStageKind::Vertex,
		  ExtendedPassStageCategory::WetLensRefraction },
		{ "WetLens.Refraction.Fragment", ExtendedPassStageKind::Fragment,
		  ExtendedPassStageCategory::WetLensRefraction },
		{ "WetLens.MipPyramid.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },

		// Reflections (raytrace/SSR, denoise, history blit)
		{ "Reflections.RayTrace.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::Reflections },
		{ "Reflections.Denoise.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::Reflections },
		{ "Reflections.HistoryCopy.Blit", ExtendedPassStageKind::Blit,
		  ExtendedPassStageCategory::BlitResolve },

		// Temporal / TAA / TSR (motion vectors, resolve, temporal history blit)
		{ "Temporal.MotionVectors.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::TemporalReconstruction },
		{ "Temporal.TaaTsrResolve.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::TemporalReconstruction },
		{ "Temporal.HistoryCopy.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },

		// Optics / DoF / Sensor / Print
		{ "Optics.ApertureDof.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::OpticsPostProcess },
		{ "Optics.ChromaticFlare.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::OpticsPostProcess },
		{ "Optics.SensorPrint.Compute", ExtendedPassStageKind::Compute,
		  ExtendedPassStageCategory::OpticsPostProcess },

		// Display (stage 31 Vertex + stage 32 Fragment intentionally span the 32-bit boundLo/boundHi split!)
		{ "Display.Composite.Vertex", ExtendedPassStageKind::Vertex, ExtendedPassStageCategory::Display },
		{ "Display.Composite.Fragment", ExtendedPassStageKind::Fragment, ExtendedPassStageCategory::Display },
		{ "Display.HdrLut.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Display },
		{ "Display.ReadbackResolve.Blit", ExtendedPassStageKind::Blit,
		  ExtendedPassStageCategory::BlitResolve },
		{ "Display.PresentCopy.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::Display },
	} };
}

// ============================================================================
// 3. ExtendedLivePassClock<N> Implementation (Objective-C++ / Metal 3.1)
// ============================================================================

#if defined( __OBJC__ )

template <unsigned N>
inline void ExtendedLivePassClock<N>::Ring::keep( uint32_t capacity, float value ) noexcept {
	const uint64_t at = written.fetch_add( 1u, std::memory_order_relaxed );
	values[at % capacity].store( value, std::memory_order_release );
	lastMs.store( value, std::memory_order_relaxed );
}

template <unsigned N>
inline uint32_t ExtendedLivePassClock<N>::Ring::read( uint32_t capacity, float* into ) const noexcept {
	const uint64_t total = written.load( std::memory_order_acquire );
	const uint32_t held = static_cast<uint32_t>( std::min<uint64_t>( total, capacity ) );
	uint32_t found = 0u;
	for ( uint32_t i = 0u; i < held; ++i ) {
		const float value = values[i].load( std::memory_order_acquire );
		if ( std::isfinite( value ) ) {
			into[found++] = value;
		}
	}
	return found;
}

template <unsigned N>
inline bool ExtendedLivePassClock<N>::Flight::bindSingle( uint64_t taking, unsigned stage ) noexcept {
	if ( stage >= kMaxExtendedGpuStages ) {
		return false;
	}
	if ( state.load( std::memory_order_acquire ) != word( taking, kOut ) ) {
		return false;
	}
	std::atomic<uint64_t>& target = ( stage < 32u ) ? boundLo : boundHi;
	const uint64_t bit = uint64_t( 1u ) << ( ( stage < 32u ) ? stage : ( stage - 32u ) );
	const uint64_t expectedTag = tag( taking );
	uint64_t seen = target.load( std::memory_order_relaxed );
	do {
		if ( ( seen & ~0xFFFFFFFFull ) != expectedTag || ( seen & bit ) != 0ull ) {
			return false;
		}
	} while ( !target.compare_exchange_weak( seen, seen | bit, std::memory_order_acq_rel,
											 std::memory_order_relaxed ) );
	return true;
}

template <unsigned N>
inline bool ExtendedLivePassClock<N>::Flight::bindRenderPair( uint64_t taking,
															  unsigned vertexStage ) noexcept {
	if ( vertexStage + 1u >= kMaxExtendedGpuStages ) {
		return false;
	}
	if ( state.load( std::memory_order_acquire ) != word( taking, kOut ) ) {
		return false;
	}
	const uint64_t expectedTag = tag( taking );
	if ( vertexStage < 31u ) {
		const uint64_t pairBits = uint64_t( 3u ) << vertexStage;
		uint64_t seen = boundLo.load( std::memory_order_relaxed );
		do {
			if ( ( seen & ~0xFFFFFFFFull ) != expectedTag || ( seen & pairBits ) != 0ull ) {
				return false;
			}
		} while ( !boundLo.compare_exchange_weak( seen, seen | pairBits, std::memory_order_acq_rel,
												  std::memory_order_relaxed ) );
		return true;
	}
	if ( vertexStage >= 32u ) {
		const uint64_t pairBits = uint64_t( 3u ) << ( vertexStage - 32u );
		uint64_t seen = boundHi.load( std::memory_order_relaxed );
		do {
			if ( ( seen & ~0xFFFFFFFFull ) != expectedTag || ( seen & pairBits ) != 0ull ) {
				return false;
			}
		} while ( !boundHi.compare_exchange_weak( seen, seen | pairBits, std::memory_order_acq_rel,
												  std::memory_order_relaxed ) );
		return true;
	}
	// Cross-word boundary: vertexStage == 31 (bit 31 of boundLo), fragmentStage == 32 (bit 0 of boundHi).
	constexpr uint64_t kLoBit31 = uint64_t( 1u ) << 31u;
	constexpr uint64_t kHiBit0 = uint64_t( 1u );
	uint64_t seenLo = boundLo.load( std::memory_order_relaxed );
	do {
		if ( ( seenLo & ~0xFFFFFFFFull ) != expectedTag || ( seenLo & kLoBit31 ) != 0ull ) {
			return false;
		}
	} while ( !boundLo.compare_exchange_weak( seenLo, seenLo | kLoBit31, std::memory_order_acq_rel,
											  std::memory_order_relaxed ) );
	uint64_t seenHi = boundHi.load( std::memory_order_relaxed );
	do {
		if ( ( seenHi & ~0xFFFFFFFFull ) != expectedTag || ( seenHi & kHiBit0 ) != 0ull ) {
			return false;
		}
	} while ( !boundHi.compare_exchange_weak( seenHi, seenHi | kHiBit0, std::memory_order_acq_rel,
											  std::memory_order_relaxed ) );
	return true;
}

template <unsigned N>
inline uint64_t ExtendedLivePassClock<N>::Flight::loadActiveMask( uint64_t taking ) const noexcept {
	const uint64_t expectedTag = tag( taking );
	const uint64_t rawLo = boundLo.load( std::memory_order_acquire );
	const uint64_t rawHi = boundHi.load( std::memory_order_acquire );
	const uint64_t lo = ( ( rawLo & ~0xFFFFFFFFull ) == expectedTag ) ? ( rawLo & 0xFFFFFFFFull ) : 0ull;
	const uint64_t hi = ( ( rawHi & ~0xFFFFFFFFull ) == expectedTag ) ? ( rawHi & 0xFFFFFFFFull ) : 0ull;
	return lo | ( hi << 32u );
}

template <unsigned N> inline void ExtendedLivePassClock<N>::Flight::comeBack( uint64_t taking ) noexcept {
	const uint64_t nextTaking = taking + 1u;
	boundLo.store( tag( nextTaking ), std::memory_order_release );
	boundHi.store( tag( nextTaking ), std::memory_order_release );
	state.store( word( nextTaking, kFree ), std::memory_order_release );
}

template <unsigned N>
inline void ExtendedLivePassClock<N>::State::land( uint32_t index, uint64_t taking,
												   id<MTLCommandBuffer> done ) noexcept {
	Flight& flight = flights[index];
	const uint64_t active = flight.loadActiveMask( taking );
	bool read = ( done != nil ) && ( active != 0ull ) && ( done.status == MTLCommandBufferStatusCompleted );
	uint64_t good = 0ull;
	if ( read ) {
		MTLTimestamp cpuNow = 0u;
		MTLTimestamp gpuNow = 0u;
		[device sampleTimestamps:&cpuNow gpuTimestamp:&gpuNow];
		NSData* values = [flight.samples resolveCounterRange:NSMakeRange( 0u, kStride )];
		if ( values != nil && values.length == kStride * sizeof( MTLCounterResultTimestamp ) &&
			 cpuNow > cpuOrigin && gpuNow > gpuOrigin ) {
			const double step = static_cast<double>( cpuNow - cpuOrigin ) /
								static_cast<double>( gpuNow - gpuOrigin );
			const auto* counter = static_cast<const MTLCounterResultTimestamp*>( values.bytes );
			for ( unsigned stage = 0u; stage < N; ++stage ) {
				if ( ( ( active >> stage ) & 1ull ) == 0ull ) {
					continue;
				}
				const uint64_t a = counter[2u * stage].timestamp;
				const uint64_t b = counter[2u * stage + 1u].timestamp;
				if ( a == 0u || b == 0u || a == MTLCounterErrorValue || b == MTLCounterErrorValue || b < a ||
					 a < gpuOrigin || b > gpuNow ) {
					continue;
				}
				good |= ( uint64_t( 1u ) << stage );
				const double durationMs = static_cast<double>( b - a ) * step * 1.0e-6;
				stageMs[stage].keep( history, static_cast<float>( durationMs ) );
				if ( sink ) {
					sink->recordGpuPass( stages[stage].name,
										 static_cast<uint64_t>( static_cast<double>( a - gpuOrigin ) * step ),
										 static_cast<uint64_t>( static_cast<double>( b - gpuOrigin ) * step ),
										 static_cast<uint32_t>( stages[stage].kind ) );
				}
			}
		}
		read = ( good != 0ull );
	}
	if ( read ) {
		const double spanMs = ( done.GPUEndTime - done.GPUStartTime ) * 1.0e3;
		if ( std::isfinite( spanMs ) && spanMs > 0.0 ) {
			submissionMs.keep( history, static_cast<float>( spanMs ) );
		}
		timed.fetch_add( 1u, std::memory_order_relaxed );
	} else {
		refused.fetch_add( 1u, std::memory_order_relaxed );
	}
	flight.comeBack( taking );
}

template <unsigned N>
inline double ExtendedLivePassClock<N>::quantile( const float* sorted, uint32_t count, double q ) noexcept {
	if ( count == 0u ) {
		return 0.0;
	}
	const double rank = std::ceil( q * static_cast<double>( count ) );
	const uint32_t idx =
		std::min<uint32_t>( count - 1u, rank < 1.0 ? 0u : static_cast<uint32_t>( rank ) - 1u );
	return static_cast<double>( sorted[idx] );
}

template <unsigned N>
inline typename ExtendedLivePassClock<N>::Held
ExtendedLivePassClock<N>::named( uint64_t ticket ) const noexcept {
	const uint64_t place = ticket & kPlaceMask;
	if ( !state_ || place == 0u || place > state_->flightCount ) {
		return {};
	}
	return Held{ &state_->flights[place - 1u], ticket >> kPlaceBits };
}

template <unsigned N>
inline bool ExtendedLivePassClock<N>::setup( id<MTLDevice> device,
											 const std::array<ExtendedPassStage, N>& stages, uint32_t flights,
											 uint32_t history, bool enableBlitTiming,
											 std::shared_ptr<Profiler> sink ) {
	state_.reset();
	scratch_.reset();
	auto refuse = [this]( const char* why ) {
		unavailable_ = why;
		return false;
	};
	if ( device == nil ) {
		return refuse( "No Metal device." );
	}
	if ( flights > kPlaceMask ) {
		return refuse( "More flights than a ticket can name." );
	}
	if ( flights == 0u || history == 0u ) {
		return refuse( "The extended pass clock needs at least one flight and one frame of history." );
	}
	for ( unsigned i = 0u; i < N; ++i ) {
		const ExtendedPassStage& stage = stages[i];
		if ( stage.name == nullptr || *stage.name == '\0' ) {
			return refuse( "A stage has no name." );
		}
		for ( unsigned j = 0u; j < i; ++j ) {
			if ( std::strcmp( stage.name, stages[j].name ) == 0 ) {
				return refuse( "Two stages share a name." );
			}
		}
		if ( stage.kind == ExtendedPassStageKind::Vertex &&
			 ( i + 1u >= N || stages[i + 1u].kind != ExtendedPassStageKind::Fragment ) ) {
			return refuse( "A vertex stage is not followed by its fragment stage." );
		}
		if ( stage.kind == ExtendedPassStageKind::Fragment &&
			 ( i == 0u || stages[i - 1u].kind != ExtendedPassStageKind::Vertex ) ) {
			return refuse( "A fragment stage does not follow its vertex stage." );
		}
	}
	if ( ![device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] ) {
		return refuse( "This GPU does not sample counters at stage boundaries." );
	}
	id<MTLCounterSet> timestamps = nil;
	for ( id<MTLCounterSet> candidate in device.counterSets ) {
		if ( [candidate.name isEqualToString:MTLCommonCounterSetTimestamp] ) {
			timestamps = candidate;
			break;
		}
	}
	if ( timestamps == nil ) {
		return refuse( "This GPU has no timestamp counter set." );
	}

	auto state = std::make_shared<State>();
	state->stages = stages;
	state->device = device;
	state->history = history;
	state->sink = std::move( sink );
	state->enableBlitTiming = enableBlitTiming;
	state->flightCount = flights;
	state->flights = std::make_unique<Flight[]>( flights );

	for ( uint32_t i = 0u; i < flights; ++i ) {
		MTLCounterSampleBufferDescriptor* descriptor = [MTLCounterSampleBufferDescriptor new];
		descriptor.counterSet = timestamps;
		descriptor.sampleCount = kStride;
		descriptor.storageMode = MTLStorageModeShared;
		descriptor.label = @"Extended 64-stage live pass counters";
		NSError* error = nil;
		state->flights[i].samples = [device newCounterSampleBufferWithDescriptor:descriptor error:&error];
		if ( state->flights[i].samples == nil ) {
			return refuse( "Metal could not allocate the timestamp counter sample buffer." );
		}
	}

	const size_t places = static_cast<size_t>( N + 1u ) * static_cast<size_t>( history );
	state->storage = std::make_unique<std::atomic<float>[]>( places );
	for ( size_t i = 0u; i < places; ++i ) {
		state->storage[i].store( std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed );
	}
	for ( unsigned stage = 0u; stage < N; ++stage ) {
		state->stageMs[stage].values = state->storage.get() + static_cast<size_t>( stage ) * history;
	}
	state->submissionMs.values = state->storage.get() + static_cast<size_t>( N ) * history;
	scratch_ = std::make_unique<float[]>( history );
	[device sampleTimestamps:&state->cpuOrigin gpuTimestamp:&state->gpuOrigin];
	state_ = std::move( state );
	unavailable_ = "";
	return true;
}

template <unsigned N>
inline bool ExtendedLivePassClock<N>::setup( id<MTLDevice> device,
											 const std::array<ExtendedPassStage, N>& stages,
											 const FramePassTelemetryConfig& config,
											 std::shared_ptr<Profiler> sink ) {
	if ( !config.isValid() ) {
		state_.reset();
		scratch_.reset();
		unavailable_ = "Invalid FramePassTelemetryConfig supplied to ExtendedLivePassClock.";
		return false;
	}
	if ( N > config.maxGpuStages ) {
		state_.reset();
		scratch_.reset();
		unavailable_ = "Stage count exceeds configured max_gpu_stages.";
		return false;
	}
	return setup( device, stages, config.passClockFlights, config.passClockHistory,
				  config.enableBlitPassTiming, std::move( sink ) );
}

template <unsigned N> inline bool ExtendedLivePassClock<N>::available() const noexcept {
	return state_ != nullptr;
}

template <unsigned N> inline bool ExtendedLivePassClock<N>::blitTimingEnabled() const noexcept {
	return state_ != nullptr && state_->enableBlitTiming;
}

template <unsigned N> inline uint64_t ExtendedLivePassClock<N>::begin() noexcept {
	if ( !state_ ) {
		return 0u;
	}
	for ( uint32_t i = 0u; i < state_->flightCount; ++i ) {
		Flight& f = state_->flights[i];
		uint64_t seen = f.state.load( std::memory_order_relaxed );
		if ( ( seen & 3u ) != Flight::kFree ) {
			continue;
		}
		const uint64_t taking = seen >> 2u;
		if ( f.state.compare_exchange_strong( seen, Flight::word( taking, Flight::kOut ),
											  std::memory_order_acq_rel, std::memory_order_relaxed ) ) {
			return ( taking << kPlaceBits ) | static_cast<uint64_t>( i + 1u );
		}
	}
	state_->passedOver.fetch_add( 1u, std::memory_order_relaxed );
	return 0u;
}

template <unsigned N>
inline void ExtendedLivePassClock<N>::compute( uint64_t ticket, unsigned stage,
											   MTLComputePassDescriptor* pass ) {
	if ( pass == nil || stage >= N || !state_ || pass.sampleBufferAttachments[0].sampleBuffer != nil ) {
		return;
	}
	const Held held = named( ticket );
	if ( held.flight == nullptr || state_->stages[stage].kind != ExtendedPassStageKind::Compute ||
		 !held.flight->bindSingle( held.taking, stage ) ) {
		return;
	}
	MTLComputePassSampleBufferAttachmentDescriptor* a = pass.sampleBufferAttachments[0];
	a.sampleBuffer = held.flight->samples;
	a.startOfEncoderSampleIndex = 2u * stage;
	a.endOfEncoderSampleIndex = 2u * stage + 1u;
}

template <unsigned N>
inline MTLComputePassDescriptor* ExtendedLivePassClock<N>::compute( uint64_t ticket, unsigned stage ) {
	MTLComputePassDescriptor* pass = [MTLComputePassDescriptor computePassDescriptor];
	compute( ticket, stage, pass );
	return pass;
}

template <unsigned N>
inline void ExtendedLivePassClock<N>::render( uint64_t ticket, unsigned stage,
											  MTLRenderPassDescriptor* pass ) {
	if ( pass == nil || stage + 1u >= N || !state_ || pass.sampleBufferAttachments[0].sampleBuffer != nil ) {
		return;
	}
	const Held held = named( ticket );
	if ( held.flight == nullptr || state_->stages[stage].kind != ExtendedPassStageKind::Vertex ||
		 state_->stages[stage + 1u].kind != ExtendedPassStageKind::Fragment ||
		 !held.flight->bindRenderPair( held.taking, stage ) ) {
		return;
	}
	MTLRenderPassSampleBufferAttachmentDescriptor* a = pass.sampleBufferAttachments[0];
	a.sampleBuffer = held.flight->samples;
	a.startOfVertexSampleIndex = 2u * stage;
	a.endOfVertexSampleIndex = 2u * stage + 1u;
	a.startOfFragmentSampleIndex = 2u * stage + 2u;
	a.endOfFragmentSampleIndex = 2u * stage + 3u;
}

template <unsigned N>
inline void ExtendedLivePassClock<N>::blit( uint64_t ticket, unsigned stage, MTLBlitPassDescriptor* pass ) {
	if ( pass == nil || stage >= N || !state_ || !state_->enableBlitTiming ||
		 pass.sampleBufferAttachments[0].sampleBuffer != nil ) {
		return;
	}
	const Held held = named( ticket );
	if ( held.flight == nullptr || state_->stages[stage].kind != ExtendedPassStageKind::Blit ||
		 !held.flight->bindSingle( held.taking, stage ) ) {
		return;
	}
	MTLBlitPassSampleBufferAttachmentDescriptor* a = pass.sampleBufferAttachments[0];
	a.sampleBuffer = held.flight->samples;
	a.startOfEncoderSampleIndex = 2u * stage;
	a.endOfEncoderSampleIndex = 2u * stage + 1u;
}

template <unsigned N>
inline MTLBlitPassDescriptor* ExtendedLivePassClock<N>::blit( uint64_t ticket, unsigned stage ) {
	MTLBlitPassDescriptor* pass = [MTLBlitPassDescriptor blitPassDescriptor];
	blit( ticket, stage, pass );
	return pass;
}

template <unsigned N>
inline void ExtendedLivePassClock<N>::commit( uint64_t ticket, id<MTLCommandBuffer> commands ) {
	const Held held = named( ticket );
	if ( held.flight == nullptr ) {
		return;
	}
	uint64_t out = Flight::word( held.taking, Flight::kOut );
	if ( !held.flight->state.compare_exchange_strong( out, Flight::word( held.taking, Flight::kCommitted ),
													  std::memory_order_acq_rel,
													  std::memory_order_relaxed ) ) {
		return;
	}
	if ( commands == nil ) {
		held.flight->comeBack( held.taking );
		return;
	}
	std::shared_ptr<State> state = state_;
	const uint32_t at = static_cast<uint32_t>( ticket & kPlaceMask ) - 1u;
	const uint64_t taking = held.taking;
	[commands addCompletedHandler:^( id<MTLCommandBuffer> done ) {
	  state->land( at, taking, done );
	}];
}

template <unsigned N>
inline ExtendedLivePassReport<N> ExtendedLivePassClock<N>::report() const noexcept {
	ExtendedLivePassReport<N> out{};
	out.available = ( state_ != nullptr );
	out.unavailable = unavailable_;
	if ( !state_ ) {
		out.untimedStageCount = N;
		return out;
	}
	const State& state = *state_;
	out.timed = state.timed.load( std::memory_order_relaxed );
	out.refused = state.refused.load( std::memory_order_relaxed );
	out.passedOver = state.passedOver.load( std::memory_order_relaxed );
	float* values = scratch_.get();
	for ( unsigned stage = 0u; stage < N; ++stage ) {
		const uint32_t held = state.stageMs[stage].read( state.history, values );
		std::sort( values, values + held );
		const float rawLast = state.stageMs[stage].lastMs.load( std::memory_order_relaxed );
		const double med = quantile( values, held, 0.50 );
		out.stages[stage] = ExtendedPassStageTime{
			state.stages[stage].name,
			state.stages[stage].kind,
			state.stages[stage].category,
			held,
			med,
			quantile( values, held, 0.95 ),
			held > 0u ? static_cast<double>( values[held - 1u] ) : 0.0,
			std::isfinite( rawLast ) ? static_cast<double>( rawLast ) : 0.0,
		};
		if ( held > 0u ) {
			++out.timedStageCount;
			out.totalStageMedianSumMs += med;
			if ( state.stages[stage].kind == ExtendedPassStageKind::Blit ) {
				++out.blitStageCount;
			}
		} else {
			++out.untimedStageCount;
		}
	}
	const uint32_t subHeld = state.submissionMs.read( state.history, values );
	std::sort( values, values + subHeld );
	out.submissionMedianMs = quantile( values, subHeld, 0.50 );
	out.submissionP95Ms = quantile( values, subHeld, 0.95 );
	out.submissionMaxMs = subHeld > 0u ? static_cast<double>( values[subHeld - 1u] ) : 0.0;
	return out;
}

#endif // defined(__OBJC__)

// ============================================================================
// 4. Lockless CPU Sub-Scope Clock & mach_continuous_time Implementation
// ============================================================================

inline double machTimebaseNsPerTick() noexcept {
#if defined( __APPLE__ )
	static const double kNsPerTick = []() noexcept {
		mach_timebase_info_data_t info{};
		if ( mach_timebase_info( &info ) != KERN_SUCCESS || info.denom == 0u ) {
			return 1.0;
		}
		return static_cast<double>( info.numer ) / static_cast<double>( info.denom );
	}();
	return kNsPerTick;
#else
	return 1.0;
#endif
}

inline uint64_t readContinuousTimeTicks() noexcept {
#if defined( __APPLE__ )
	return mach_continuous_time();
#else
	return static_cast<uint64_t>( std::chrono::steady_clock::now().time_since_epoch().count() );
#endif
}

inline double continuousTicksToMs( uint64_t deltaTicks ) noexcept {
	return static_cast<double>( deltaTicks ) * machTimebaseNsPerTick() * 1.0e-6;
}

inline uint64_t continuousTicksToNs( uint64_t deltaTicks ) noexcept {
	return static_cast<uint64_t>( static_cast<double>( deltaTicks ) * machTimebaseNsPerTick() );
}

inline std::array<CpuSubScopeDescriptor, kCanonicalCpuSubScopeCount> makeCanonicalCpuSubScopes() noexcept {
	return std::array<CpuSubScopeDescriptor, kCanonicalCpuSubScopeCount>{ {
		{ "Simulation", CpuSubScopeKind::Simulation },
		{ "Streaming", CpuSubScopeKind::Streaming },
		{ "VisibilityCull", CpuSubScopeKind::VisibilityCull },
		{ "CommandEncode", CpuSubScopeKind::CommandEncode },
		{ "UploadAudit", CpuSubScopeKind::UploadAudit },
		{ "PresentWait", CpuSubScopeKind::PresentWait },
	} };
}

template <unsigned M>
inline void CpuSubScopeClock<M>::ScopeRing::keep( uint32_t capacity, float value ) noexcept {
	if ( !std::isfinite( value ) ) {
		return;
	}
	const float clamped = value < 0.0f ? 0.0f : value;
	const uint64_t at = written.fetch_add( 1u, std::memory_order_relaxed );
	values[at % capacity].store( clamped, std::memory_order_release );
	lastMs.store( clamped, std::memory_order_relaxed );
}

template <unsigned M>
inline uint32_t CpuSubScopeClock<M>::ScopeRing::read( uint32_t capacity, float* into ) const noexcept {
	const uint64_t total = written.load( std::memory_order_acquire );
	const uint32_t held = static_cast<uint32_t>( std::min<uint64_t>( total, capacity ) );
	uint32_t found = 0u;
	for ( uint32_t i = 0u; i < held; ++i ) {
		const float value = values[i].load( std::memory_order_acquire );
		if ( std::isfinite( value ) ) {
			into[found++] = value;
		}
	}
	return found;
}

template <unsigned M>
inline double CpuSubScopeClock<M>::quantile( const float* sorted, uint32_t count, double q ) noexcept {
	if ( count == 0u ) {
		return 0.0;
	}
	const double rank = std::ceil( q * static_cast<double>( count ) );
	const uint32_t idx =
		std::min<uint32_t>( count - 1u, rank < 1.0 ? 0u : static_cast<uint32_t>( rank ) - 1u );
	return static_cast<double>( sorted[idx] );
}

template <unsigned M>
inline bool CpuSubScopeClock<M>::setup( const std::array<CpuSubScopeDescriptor, M>& scopes,
										uint32_t history ) {
	initialized_ = false;
	history_ = 0u;
	storage_.reset();
	rings_.reset();
	scratch_.reset();
	if ( history == 0u ) {
		return false;
	}
	for ( unsigned i = 0u; i < M; ++i ) {
		if ( scopes[i].name == nullptr || *scopes[i].name == '\0' ) {
			return false;
		}
		for ( unsigned j = 0u; j < i; ++j ) {
			if ( std::strcmp( scopes[i].name, scopes[j].name ) == 0 ) {
				return false;
			}
		}
	}

	scopes_ = scopes;
	history_ = history;
	const size_t totalSlots = static_cast<size_t>( M ) * static_cast<size_t>( history );
	storage_ = std::make_unique<std::atomic<float>[]>( totalSlots );
	rings_ = std::make_unique<ScopeRing[]>( M );
	scratch_ = std::make_unique<float[]>( history );
	for ( unsigned s = 0u; s < M; ++s ) {
		rings_[s].values = storage_.get() + static_cast<size_t>( s ) * history;
	}
	initialized_ = true;
	resetSamples();
	return true;
}

template <unsigned M> inline void CpuSubScopeClock<M>::resetSamples() noexcept {
	if ( !initialized_ ) {
		return;
	}
	const size_t totalSlots = static_cast<size_t>( M ) * static_cast<size_t>( history_ );
	for ( size_t i = 0u; i < totalSlots; ++i ) {
		storage_[i].store( std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed );
	}
	for ( unsigned s = 0u; s < M; ++s ) {
		rings_[s].written.store( 0u, std::memory_order_release );
		rings_[s].lastMs.store( std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed );
	}
	frameIndex_.store( 0u, std::memory_order_relaxed );
	perFrameCpuUploadsBytes_.store( 0u, std::memory_order_relaxed );
	totalCpuUploadsBytes_.store( 0u, std::memory_order_relaxed );
	perFrameHotAllocs_.store( 0u, std::memory_order_relaxed );
	totalHotAllocs_.store( 0u, std::memory_order_relaxed );
	uploadViolationFrames_.store( 0u, std::memory_order_relaxed );
	allocViolationFrames_.store( 0u, std::memory_order_relaxed );
	simulationOnDrawCallbackViolations_.store( 0u, std::memory_order_relaxed );
	streamingOnTickViolations_.store( 0u, std::memory_order_relaxed );
}

template <unsigned M> inline bool CpuSubScopeClock<M>::initialized() const noexcept {
	return initialized_;
}

template <unsigned M> inline uint32_t CpuSubScopeClock<M>::historyCapacity() const noexcept {
	return history_;
}

template <unsigned M> inline void CpuSubScopeClock<M>::beginFrame( uint64_t frameIndex ) noexcept {
	frameIndex_.store( frameIndex, std::memory_order_relaxed );
	perFrameCpuUploadsBytes_.store( 0u, std::memory_order_release );
	perFrameHotAllocs_.store( 0u, std::memory_order_release );
}

template <unsigned M>
inline void CpuSubScopeClock<M>::recordDurationMs( unsigned scopeIndex, double durationMs ) noexcept {
	if ( !initialized_ || scopeIndex >= M || !std::isfinite( durationMs ) ) {
		return;
	}
	rings_[scopeIndex].keep( history_, static_cast<float>( durationMs ) );
}

template <unsigned M>
inline void CpuSubScopeClock<M>::recordDurationMs( CpuSubScopeKind kind, double durationMs ) noexcept {
	recordDurationMs( static_cast<unsigned>( kind ), durationMs );
}

template <unsigned M> inline void CpuSubScopeClock<M>::recordCpuUploadBytes( uint64_t bytes ) noexcept {
	if ( bytes == 0u ) {
		return;
	}
	perFrameCpuUploadsBytes_.fetch_add( bytes, std::memory_order_relaxed );
	totalCpuUploadsBytes_.fetch_add( bytes, std::memory_order_relaxed );
}

template <unsigned M> inline void CpuSubScopeClock<M>::recordHotAllocation( uint64_t count ) noexcept {
	if ( count == 0u ) {
		return;
	}
	perFrameHotAllocs_.fetch_add( count, std::memory_order_relaxed );
	totalHotAllocs_.fetch_add( count, std::memory_order_relaxed );
}

template <unsigned M>
inline void CpuSubScopeClock<M>::recordSimulationOnDrawCallbackViolation() noexcept {
	simulationOnDrawCallbackViolations_.fetch_add( 1u, std::memory_order_relaxed );
}

template <unsigned M> inline void CpuSubScopeClock<M>::recordStreamingOnTickViolation() noexcept {
	streamingOnTickViolations_.fetch_add( 1u, std::memory_order_relaxed );
}

template <unsigned M>
inline void CpuSubScopeClock<M>::endFrameAudit( bool forbidPerFrameCpuUploads ) noexcept {
	if ( forbidPerFrameCpuUploads && perFrameCpuUploadsBytes_.load( std::memory_order_acquire ) > 0u ) {
		uploadViolationFrames_.fetch_add( 1u, std::memory_order_relaxed );
	}
	if ( perFrameHotAllocs_.load( std::memory_order_acquire ) > 0u ) {
		allocViolationFrames_.fetch_add( 1u, std::memory_order_relaxed );
	}
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::perFrameCpuUploadsBytes() const noexcept {
	return perFrameCpuUploadsBytes_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::totalCpuUploadsBytes() const noexcept {
	return totalCpuUploadsBytes_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::perFrameHotAllocs() const noexcept {
	return perFrameHotAllocs_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::totalHotAllocs() const noexcept {
	return totalHotAllocs_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::uploadViolationFrames() const noexcept {
	return uploadViolationFrames_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::allocViolationFrames() const noexcept {
	return allocViolationFrames_.load( std::memory_order_acquire );
}

template <unsigned M>
inline uint64_t CpuSubScopeClock<M>::simulationOnDrawCallbackViolations() const noexcept {
	return simulationOnDrawCallbackViolations_.load( std::memory_order_acquire );
}

template <unsigned M> inline uint64_t CpuSubScopeClock<M>::streamingOnTickViolations() const noexcept {
	return streamingOnTickViolations_.load( std::memory_order_acquire );
}

template <unsigned M> inline CpuSubScopeReport<M> CpuSubScopeClock<M>::report() const noexcept {
	CpuSubScopeReport<M> out{};
	out.initialized = initialized_;
	out.frameIndex = frameIndex_.load( std::memory_order_relaxed );
	out.perFrameCpuUploadsBytes = perFrameCpuUploadsBytes_.load( std::memory_order_acquire );
	out.totalCpuUploadsBytes = totalCpuUploadsBytes_.load( std::memory_order_acquire );
	out.perFrameHotAllocs = perFrameHotAllocs_.load( std::memory_order_acquire );
	out.totalHotAllocs = totalHotAllocs_.load( std::memory_order_acquire );
	out.uploadViolationFrames = uploadViolationFrames_.load( std::memory_order_acquire );
	out.allocViolationFrames = allocViolationFrames_.load( std::memory_order_acquire );
	out.simulationOnDrawCallbackViolations =
		simulationOnDrawCallbackViolations_.load( std::memory_order_acquire );
	out.streamingOnTickViolations = streamingOnTickViolations_.load( std::memory_order_acquire );
	if ( !initialized_ ) {
		return out;
	}
	float* values = scratch_.get();
	for ( unsigned s = 0u; s < M; ++s ) {
		const uint64_t written = rings_[s].written.load( std::memory_order_acquire );
		const uint32_t held = rings_[s].read( history_, values );
		std::sort( values, values + held );
		double sum = 0.0;
		for ( uint32_t i = 0u; i < held; ++i ) {
			sum += static_cast<double>( values[i] );
		}
		const float rawLast = rings_[s].lastMs.load( std::memory_order_relaxed );
		out.scopes[s] = CpuSubScopeStats{
			scopes_[s].name,
			scopes_[s].kind,
			written,
			held,
			held > 0u ? static_cast<double>( values[0u] ) : 0.0,
			held > 0u ? ( sum / static_cast<double>( held ) ) : 0.0,
			quantile( values, held, 0.50 ),
			quantile( values, held, 0.95 ),
			quantile( values, held, 0.99 ),
			held > 0u ? static_cast<double>( values[held - 1u] ) : 0.0,
			std::isfinite( rawLast ) ? static_cast<double>( rawLast ) : 0.0,
		};
	}
	return out;
}

template <unsigned M>
inline ScopedCpuSubTimer<M>::ScopedCpuSubTimer( CpuSubScopeClock<M>* clock, unsigned scopeIndex ) noexcept
	: clock_( clock ),
	  scopeIndex_( scopeIndex ),
	  startTicks_( readContinuousTimeTicks() ),
	  stopped_( false ) {}

template <unsigned M>
inline ScopedCpuSubTimer<M>::ScopedCpuSubTimer( CpuSubScopeClock<M>& clock, unsigned scopeIndex ) noexcept
	: ScopedCpuSubTimer( &clock, scopeIndex ) {}

template <unsigned M>
inline ScopedCpuSubTimer<M>::ScopedCpuSubTimer( CpuSubScopeClock<M>* clock, CpuSubScopeKind kind ) noexcept
	: ScopedCpuSubTimer( clock, static_cast<unsigned>( kind ) ) {}

template <unsigned M>
inline ScopedCpuSubTimer<M>::ScopedCpuSubTimer( CpuSubScopeClock<M>& clock, CpuSubScopeKind kind ) noexcept
	: ScopedCpuSubTimer( &clock, static_cast<unsigned>( kind ) ) {}

template <unsigned M> inline ScopedCpuSubTimer<M>::~ScopedCpuSubTimer() noexcept {
	if ( !stopped_ ) {
		(void)stopAndGetMs();
	}
}

template <unsigned M> inline double ScopedCpuSubTimer<M>::stopAndGetMs() noexcept {
	if ( stopped_ ) {
		return 0.0;
	}
	stopped_ = true;
	const uint64_t endTicks = readContinuousTimeTicks();
	const uint64_t deltaTicks = ( endTicks >= startTicks_ ) ? ( endTicks - startTicks_ ) : 0ull;
	const double elapsedMs = continuousTicksToMs( deltaTicks );
	if ( clock_ != nullptr ) {
		clock_->recordDurationMs( scopeIndex_, elapsedMs );
	}
	return elapsedMs;
}

// ============================================================================
// 5. Fixed Four-Scene 4K60 Benchmark Route & EngineSceneFrameHost Implementation
// ============================================================================

namespace detail {

[[nodiscard]] inline float lerpFloat( float a, float b, double t ) noexcept {
	return static_cast<float>( static_cast<double>( a ) + ( static_cast<double>( b ) - a ) * t );
}

[[nodiscard]] inline SceneVec3 lerpVec3( const SceneVec3& a, const SceneVec3& b, double t ) noexcept {
	return SceneVec3{ lerpFloat( a.x, b.x, t ), lerpFloat( a.y, b.y, t ), lerpFloat( a.z, b.z, t ) };
}

inline void appendJsonEscapedString( std::string& out, std::string_view text ) {
	out.push_back( '"' );
	for ( const char ch : text ) {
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
			default: {
				const unsigned char u = static_cast<unsigned char>( ch );
				if ( u < 0x20u ) {
					char buf[8];
					std::snprintf( buf, sizeof( buf ), "\\u%04x", static_cast<unsigned>( u ) );
					out.append( buf );
				} else {
					out.push_back( ch );
				}
				break;
			}
		}
	}
	out.push_back( '"' );
}

inline void appendJsonFiniteDouble( std::string& out, double value ) {
	const double safe = std::isfinite( value ) ? value : 0.0;
	char buf[48];
	std::snprintf( buf, sizeof( buf ), "%.6f", safe );
	out.append( buf );
}

inline void appendJsonUint64( std::string& out, uint64_t value ) {
	char buf[32];
	std::snprintf( buf, sizeof( buf ), "%llu", static_cast<unsigned long long>( value ) );
	out.append( buf );
}

inline void appendJsonVec3( std::string& out, const SceneVec3& v ) {
	out.push_back( '[' );
	appendJsonFiniteDouble( out, static_cast<double>( v.x ) );
	out.push_back( ',' );
	appendJsonFiniteDouble( out, static_cast<double>( v.y ) );
	out.push_back( ',' );
	appendJsonFiniteDouble( out, static_cast<double>( v.z ) );
	out.push_back( ']' );
}

inline void appendJsonCameraPose( std::string& out, const SceneCameraPose& p ) {
	out.append( "{\"position\":" );
	appendJsonVec3( out, p.position );
	out.append( ",\"target\":" );
	appendJsonVec3( out, p.target );
	out.append( ",\"up\":" );
	appendJsonVec3( out, p.up );
	out.append( ",\"vertical_fov_deg\":" );
	appendJsonFiniteDouble( out, static_cast<double>( p.verticalFovDeg ) );
	out.append( ",\"focal_distance_m\":" );
	appendJsonFiniteDouble( out, static_cast<double>( p.focalDistanceM ) );
	out.append( ",\"aperture_f_stop\":" );
	appendJsonFiniteDouble( out, static_cast<double>( p.apertureFStop ) );
	out.push_back( '}' );
}

struct ScopedAtomicFlagPhaseGuard {
	std::atomic<bool>* flag = nullptr;
	std::atomic<FrameExecutionPhase>* phase = nullptr;
	bool prevFlag = false;
	FrameExecutionPhase prevPhase = FrameExecutionPhase::Idle;

	ScopedAtomicFlagPhaseGuard( std::atomic<bool>* f, std::atomic<FrameExecutionPhase>* p,
								FrameExecutionPhase activePhase ) noexcept
		: flag( f ), phase( p ) {
		if ( flag != nullptr ) {
			prevFlag = flag->exchange( true, std::memory_order_acq_rel );
		}
		if ( phase != nullptr ) {
			prevPhase = phase->exchange( activePhase, std::memory_order_acq_rel );
		}
	}

	~ScopedAtomicFlagPhaseGuard() noexcept {
		if ( flag != nullptr ) {
			flag->store( prevFlag, std::memory_order_release );
		}
		if ( phase != nullptr ) {
			phase->store( prevPhase, std::memory_order_release );
		}
	}
};

} // namespace detail

inline SceneCameraPose BenchmarkSceneSpec::evaluateCameraPose( double t01 ) const noexcept {
	const double t = std::clamp( std::isfinite( t01 ) ? t01 : 0.0, 0.0, 1.0 );
	const double smooth = t * t * ( 3.0 - 2.0 * t );
	SceneCameraPose out{};
	out.position = detail::lerpVec3( startPose.position, endPose.position, smooth );
	out.target = detail::lerpVec3( startPose.target, endPose.target, smooth );
	out.up = detail::lerpVec3( startPose.up, endPose.up, smooth );
	out.verticalFovDeg = detail::lerpFloat( startPose.verticalFovDeg, endPose.verticalFovDeg, smooth );
	out.nearPlaneM = detail::lerpFloat( startPose.nearPlaneM, endPose.nearPlaneM, smooth );
	out.farPlaneM = detail::lerpFloat( startPose.farPlaneM, endPose.farPlaneM, smooth );
	out.focalDistanceM = detail::lerpFloat( startPose.focalDistanceM, endPose.focalDistanceM, smooth );
	out.apertureFStop = detail::lerpFloat( startPose.apertureFStop, endPose.apertureFStop, smooth );
	out.shutterSeconds = detail::lerpFloat( startPose.shutterSeconds, endPose.shutterSeconds, smooth );
	out.iso = detail::lerpFloat( startPose.iso, endPose.iso, smooth );
	return out;
}

inline FixedFourSceneRoute
FixedFourSceneRoute::makeDefault4K60Route( const FramePassTelemetryConfig& cfg ) noexcept {
	FixedFourSceneRoute route{};
	const uint32_t w = cfg.targetWidth;
	const uint32_t h = cfg.targetHeight;
	const uint32_t fps = cfg.targetFps;
	const double budget = cfg.frameBudgetMs;

	// Scene 1: OpenVista4K (broad architectural & terrain horizon sweep + district crossing)
	{
		BenchmarkSceneSpec& s = route.scenes[0u];
		s.id = BenchmarkSceneId::OpenVista4K;
		s.name = "OpenVista4K";
		s.description = "Wide daylight vista stressing GPU visibility, cluster LOD, shadow cascades, and "
						"district streaming boundary transitions.";
		s.targetWidth = w;
		s.targetHeight = h;
		s.targetFps = fps;
		s.warmupFrames = 8u;
		s.measuredFrames = 60u;
		s.frameBudgetMs = budget;
		s.startPose = SceneCameraPose{ { -42.0f, 14.5f, -120.0f }, { 8.0f, 6.0f, 40.0f },
									   { 0.0f, 1.0f, 0.0f }, 52.0f, 0.15f, 4000.0f, 85.0f, 5.6f,
									   1.0f / 250.0f, 100.0f };
		s.endPose = SceneCameraPose{ { 36.0f, 18.0f, -35.0f }, { 24.0f, 8.0f, 110.0f },
									 { 0.0f, 1.0f, 0.0f }, 48.0f, 0.15f, 4000.0f, 110.0f, 5.6f,
									 1.0f / 250.0f, 100.0f };
		s.lighting = SceneLightingPreset{ "ClearHighSunDaylight",
										  { -0.48f, -0.76f, 0.44f },
										  { 11.5f, 10.8f, 9.8f },
										  { 1.85f, 2.25f, 3.10f },
										  49.5f,
										  132.0f,
										  2.1f,
										  0.0f,
										  0.05f,
										  0.0012f,
										  13.2f };
		s.expectedMeshlets = 65536u;
		s.expectedInstances = 8192u;
		s.expectedLights = 32u;
		s.expectedHairStrands = 0u;
		s.expectWetLens = false;
		s.expectVolumetrics = false;
		s.expectDistrictCrossing = true;
	}

	// Scene 2: WetStreetReflections4K (rain-slicked specular corridor + wet-lens refraction)
	{
		BenchmarkSceneSpec& s = route.scenes[1u];
		s.id = BenchmarkSceneId::WetStreetReflections4K;
		s.name = "WetStreetReflections4K";
		s.description = "Rain-slicked dusk street corridor stressing planar/raytraced reflections, "
						"multi-emitter lighting, and wet-lens droplet refraction.";
		s.targetWidth = w;
		s.targetHeight = h;
		s.targetFps = fps;
		s.warmupFrames = 8u;
		s.measuredFrames = 60u;
		s.frameBudgetMs = budget;
		s.startPose = SceneCameraPose{ { 0.0f, 1.45f, -24.0f }, { 0.5f, 1.25f, 18.0f },
									   { 0.0f, 1.0f, 0.0f }, 42.0f, 0.08f, 1200.0f, 14.0f, 2.2f,
									   1.0f / 120.0f, 400.0f };
		s.endPose = SceneCameraPose{ { 2.4f, 1.55f, 12.0f }, { -1.0f, 1.35f, 48.0f },
									 { 0.0f, 1.0f, 0.0f }, 40.0f, 0.08f, 1200.0f, 18.0f, 2.2f,
									 1.0f / 120.0f, 400.0f };
		s.lighting = SceneLightingPreset{ "DuskWetCorridorLamps",
										  { 0.25f, -0.34f, 0.90f },
										  { 2.8f, 2.1f, 1.6f },
										  { 0.42f, 0.55f, 0.88f },
										  19.8f,
										  215.0f,
										  3.8f,
										  0.55f,
										  0.92f,
										  0.0085f,
										  8.5f };
		s.expectedMeshlets = 48000u;
		s.expectedInstances = 4096u;
		s.expectedLights = 96u;
		s.expectedHairStrands = 16384u;
		s.expectWetLens = true;
		s.expectVolumetrics = false;
		s.expectDistrictCrossing = false;
	}

	// Scene 3: DenseGroomAndSubsurface4K (close-to-medium hero strand groom + dermal SSS + shallow DoF)
	{
		BenchmarkSceneSpec& s = route.scenes[2u];
		s.id = BenchmarkSceneId::DenseGroomAndSubsurface4K;
		s.name = "DenseGroomAndSubsurface4K";
		s.description = "Hero portrait & dense strand groom stressing hair fibre shading, dermal "
						"subsurface scattering, and finite-aperture optics.";
		s.targetWidth = w;
		s.targetHeight = h;
		s.targetFps = fps;
		s.warmupFrames = 8u;
		s.measuredFrames = 60u;
		s.frameBudgetMs = budget;
		s.startPose = SceneCameraPose{ { -1.35f, 1.62f, -2.40f }, { 0.0f, 1.55f, 0.0f },
									   { 0.0f, 1.0f, 0.0f }, 32.0f, 0.05f, 250.0f, 2.75f, 1.8f,
									   1.0f / 120.0f, 200.0f };
		s.endPose = SceneCameraPose{ { 1.35f, 1.66f, -2.20f }, { 0.0f, 1.55f, 0.0f },
									 { 0.0f, 1.0f, 0.0f }, 32.0f, 0.05f, 250.0f, 2.58f, 1.8f,
									 1.0f / 120.0f, 200.0f };
		s.lighting = SceneLightingPreset{ "KeyRimSubsurfaceStudio",
										  { -0.62f, -0.45f, 0.64f },
										  { 7.2f, 6.4f, 5.5f },
										  { 0.95f, 1.10f, 1.35f },
										  26.7f,
										  145.0f,
										  1.9f,
										  0.0f,
										  0.12f,
										  0.0015f,
										  10.4f };
		s.expectedMeshlets = 24576u;
		s.expectedInstances = 1024u;
		s.expectedLights = 16u;
		s.expectedHairStrands = 120000u;
		s.expectWetLens = false;
		s.expectVolumetrics = false;
		s.expectDistrictCrossing = false;
	}

	// Scene 4: DynamicStormVolumetrics4K (nocturnal storm clouds, heavy rain, lightning & wet-lens)
	{
		BenchmarkSceneSpec& s = route.scenes[3u];
		s.id = BenchmarkSceneId::DynamicStormVolumetrics4K;
		s.name = "DynamicStormVolumetrics4K";
		s.description = "Nocturnal squall stressing animated volumetric cloud/fog marching, heavy "
						"precipitation, lightning shadow impulses, and wet-lens refraction.";
		s.targetWidth = w;
		s.targetHeight = h;
		s.targetFps = fps;
		s.warmupFrames = 8u;
		s.measuredFrames = 60u;
		s.frameBudgetMs = budget;
		s.startPose = SceneCameraPose{ { -18.0f, 6.0f, -55.0f }, { 4.0f, 12.0f, 35.0f },
									   { 0.0f, 1.0f, 0.0f }, 56.0f, 0.10f, 3000.0f, 45.0f, 2.8f,
									   1.0f / 120.0f, 800.0f };
		s.endPose = SceneCameraPose{ { 16.0f, 9.5f, -15.0f }, { -6.0f, 16.0f, 75.0f },
									 { 0.0f, 1.0f, 0.0f }, 54.0f, 0.10f, 3000.0f, 60.0f, 2.8f,
									 1.0f / 120.0f, 800.0f };
		s.lighting = SceneLightingPreset{ "NocturnalStormLightning",
										  { 0.32f, -0.82f, -0.47f },
										  { 4.6f, 5.2f, 7.8f },
										  { 0.30f, 0.40f, 0.65f },
										  55.0f,
										  305.0f,
										  6.5f,
										  0.95f,
										  1.0f,
										  0.0280f,
										  7.2f };
		s.expectedMeshlets = 52000u;
		s.expectedInstances = 6144u;
		s.expectedLights = 64u;
		s.expectedHairStrands = 32768u;
		s.expectWetLens = true;
		s.expectVolumetrics = true;
		s.expectDistrictCrossing = true;
	}

	return route;
}

inline uint32_t FixedFourSceneRoute::totalMeasuredFrames() const noexcept {
	uint32_t total = 0u;
	for ( const BenchmarkSceneSpec& s : scenes ) {
		total += s.measuredFrames;
	}
	return total;
}

inline uint32_t FixedFourSceneRoute::totalFramesIncludingWarmup() const noexcept {
	uint32_t total = 0u;
	for ( const BenchmarkSceneSpec& s : scenes ) {
		total += s.warmupFrames + s.measuredFrames;
	}
	return total;
}

inline double EngineSceneFrameHost::computeDoubleQuantile( const double* sorted, uint32_t count,
														   double q ) noexcept {
	if ( count == 0u ) {
		return 0.0;
	}
	const double rank = std::ceil( q * static_cast<double>( count ) );
	const uint32_t idx =
		std::min<uint32_t>( count - 1u, rank < 1.0 ? 0u : static_cast<uint32_t>( rank ) - 1u );
	return sorted[idx];
}

inline bool EngineSceneFrameHost::initialize( const FramePassTelemetryConfig& cfg,
											  uint32_t maxRecordedSnapshots, uint32_t parallelLanes ) {
	initialized_ = false;
	if ( !cfg.isValid() || maxRecordedSnapshots == 0u ) {
		return false;
	}
	config_ = cfg;
	const uint32_t lanes =
		( parallelLanes > 0u ) ? parallelLanes : ( cfg.enableParallelCommandEncoding ? 4u : 1u );
	parallelLaneCount_ = std::max<uint32_t>( 1u, lanes );
	maxSnapshots_ = maxRecordedSnapshots;

	if ( !cpuClock_.setup( makeCanonicalCpuSubScopes(), cfg.cpuSubscopeHistory ) ) {
		return false;
	}
	commandBatches_ = std::make_unique<SceneDrawCommandBatch[]>( parallelLaneCount_ );
	for ( uint32_t i = 0u; i < parallelLaneCount_; ++i ) {
		commandBatches_[i].workerLaneIndex = i;
		commandBatches_[i].clear();
	}
	snapshots_ = std::make_unique<SceneFrameTelemetrySnapshot[]>( maxSnapshots_ );
	quantileScratch_ = std::make_unique<double[]>( maxSnapshots_ );
	initialized_ = true;
	resetSession();
	return true;
}

inline void EngineSceneFrameHost::resetSession() noexcept {
	snapshotCount_ = 0u;
	frameCounter_.store( 0u, std::memory_order_relaxed );
	simTickCount_.store( 0u, std::memory_order_relaxed );
	streamingStepCount_.store( 0u, std::memory_order_relaxed );
	drawCallbackCount_.store( 0u, std::memory_order_relaxed );
	decouplingViolations_.store( 0u, std::memory_order_relaxed );
	currentPhase_.store( FrameExecutionPhase::Idle, std::memory_order_release );
	inDrawCallback_.store( false, std::memory_order_release );
	inSimulationTick_.store( false, std::memory_order_release );
	lastSimulationMs_ = 0.0;
	lastStreamingMs_ = 0.0;
	cpuClock_.resetSamples();
}

inline void EngineSceneFrameHost::setHotAllocationCounterHook( HotAllocCounterFn probeFn ) noexcept {
	hotAllocCounterFn_ = probeFn;
}

inline void EngineSceneFrameHost::setPresentWaitHook( PresentWaitHookFn hookFn, void* userData ) noexcept {
	presentWaitHookFn_ = hookFn;
	presentWaitUserData_ = userData;
}

inline double EngineSceneFrameHost::runSimulationTick( ISceneFrameSource& source, double dtSeconds ) {
	if ( !initialized_ ) {
		return 0.0;
	}
	if ( inDrawCallback_.load( std::memory_order_acquire ) ) {
		cpuClock_.recordSimulationOnDrawCallbackViolation();
		decouplingViolations_.fetch_add( 1u, std::memory_order_relaxed );
	}
	detail::ScopedAtomicFlagPhaseGuard guard( &inSimulationTick_, &currentPhase_,
											  FrameExecutionPhase::SimulationTick );
	CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::Simulation );
	source.prepareSimulationTick( dtSeconds );
	const double elapsedMs = timer.stopAndGetMs();
	lastSimulationMs_ = elapsedMs;
	simTickCount_.fetch_add( 1u, std::memory_order_release );
	return elapsedMs;
}

inline double EngineSceneFrameHost::runStreamingStep( ISceneFrameSource& source ) {
	if ( !initialized_ ) {
		return 0.0;
	}
	if ( inSimulationTick_.load( std::memory_order_acquire ) ||
		 inDrawCallback_.load( std::memory_order_acquire ) ) {
		cpuClock_.recordStreamingOnTickViolation();
		decouplingViolations_.fetch_add( 1u, std::memory_order_relaxed );
	}
	detail::ScopedAtomicFlagPhaseGuard guard( nullptr, &currentPhase_, FrameExecutionPhase::StreamingStep );
	CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::Streaming );
	source.prepareStreamingStep();
	const double elapsedMs = timer.stopAndGetMs();
	lastStreamingMs_ = elapsedMs;
	streamingStepCount_.fetch_add( 1u, std::memory_order_release );
	return elapsedMs;
}

inline SceneFrameTelemetrySnapshot
EngineSceneFrameHost::runDrawCallback( ISceneFrameSource& source, double interpAlpha, uint32_t sceneIndex,
									   uint32_t sceneLocalFrame, bool isWarmup, double gpuSubmissionMs,
									   void* nativeCommandQueue, void* nativeCommandBuffer,
									   void* nativePassClock, uint64_t gpuPassTicket,
									   uint64_t preFrameHotAllocs, bool hasPreFrameHotAllocs ) {
	SceneFrameTelemetrySnapshot snap{};
	if ( !initialized_ ) {
		return snap;
	}

	const uint64_t frameIdx = frameCounter_.fetch_add( 1u, std::memory_order_relaxed );
	const uint64_t frameStartTicks = readContinuousTimeTicks();
	const uint64_t allocBaseline =
		hasPreFrameHotAllocs ? preFrameHotAllocs : ( hotAllocCounterFn_ ? hotAllocCounterFn_() : 0ull );
	const uint64_t simBefore = simTickCount_.load( std::memory_order_acquire );
	const uint64_t streamBefore = streamingStepCount_.load( std::memory_order_acquire );
	const uint64_t simViolBefore = cpuClock_.simulationOnDrawCallbackViolations();
	const uint64_t streamViolBefore = cpuClock_.streamingOnTickViolations();

	cpuClock_.beginFrame( frameIdx );

	detail::ScopedAtomicFlagPhaseGuard drawGuard( &inDrawCallback_, &currentPhase_,
												  FrameExecutionPhase::ViewBuild );

	// 1. Visibility & View Snapshot Build (decoupled from simulation tick)
	double visMs = 0.0;
	SceneViewPacket view{};
	{
		CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::VisibilityCull );
		view = source.buildSceneView( interpAlpha );
		visMs = timer.stopAndGetMs();
	}

	// 2. Parallel Command Encoding (zero allocations: reuses pre-allocated commandBatches_)
	for ( uint32_t lane = 0u; lane < parallelLaneCount_; ++lane ) {
		commandBatches_[lane].clear();
	}
	SceneFrameContext ctx{};
	ctx.frameIndex = frameIdx;
	ctx.sceneIndex = sceneIndex;
	ctx.sceneLocalFrame = sceneLocalFrame;
	ctx.viewportWidth = view.viewportWidth > 0u ? view.viewportWidth : config_.targetWidth;
	ctx.viewportHeight = view.viewportHeight > 0u ? view.viewportHeight : config_.targetHeight;
	ctx.parallelLaneCount = parallelLaneCount_;
	ctx.parallelEncodingEnabled = config_.enableParallelCommandEncoding;
	ctx.blitPassTimingEnabled = config_.enableBlitPassTiming;
	ctx.forbidPerFrameCpuUploads = config_.forbidPerFrameCpuUploads;
	ctx.view = &view;
	ctx.commandBatches = commandBatches_.get();
	ctx.cpuClock = &cpuClock_;
	ctx.gpuPassTicket = gpuPassTicket;
	ctx.nativeCommandQueue = nativeCommandQueue;
	ctx.nativeCommandBuffer = nativeCommandBuffer;
	ctx.nativePassClock = nativePassClock;

	currentPhase_.store( FrameExecutionPhase::DrawCallbackEncode, std::memory_order_release );
	double encodeMs = 0.0;
	{
		CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::CommandEncode );
		source.encodeRenderPasses( ctx );
		encodeMs = timer.stopAndGetMs();
	}

	// 3. Per-Frame Upload, Allocation & Decoupling Invariant Audit
	currentPhase_.store( FrameExecutionPhase::UploadAudit, std::memory_order_release );
	double auditMs = 0.0;
	bool simDecoupled = true;
	bool streamDecoupled = true;
	{
		CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::UploadAudit );
		uint64_t batchUploadBytes = 0u;
		uint32_t batchPasses = 0u;
		uint32_t batchBlitPasses = 0u;
		for ( uint32_t lane = 0u; lane < parallelLaneCount_; ++lane ) {
			const SceneDrawCommandBatch& b = commandBatches_[lane];
			batchUploadBytes += b.cpuUploadBytes;
			batchPasses += b.count;
			for ( uint32_t c = 0u; c < b.count; ++c ) {
				if ( b.items[c].stageKind == ExtendedPassStageKind::Blit ) {
					++batchBlitPasses;
				}
			}
		}
		if ( batchUploadBytes > 0u ) {
			cpuClock_.recordCpuUploadBytes( batchUploadBytes );
		}
		if ( ctx.encodedPassCount == 0u ) {
			ctx.encodedPassCount = batchPasses;
		}
		if ( ctx.encodedBlitPassCount == 0u ) {
			ctx.encodedBlitPassCount = batchBlitPasses;
		}
		if ( simTickCount_.load( std::memory_order_acquire ) != simBefore ||
			 cpuClock_.simulationOnDrawCallbackViolations() != simViolBefore ) {
			simDecoupled = false;
		}
		if ( streamingStepCount_.load( std::memory_order_acquire ) != streamBefore ||
			 cpuClock_.streamingOnTickViolations() != streamViolBefore ) {
			streamDecoupled = false;
		}
		if ( hotAllocCounterFn_ != nullptr ) {
			const uint64_t allocNow = hotAllocCounterFn_();
			if ( allocNow > allocBaseline ) {
				cpuClock_.recordHotAllocation( allocNow - allocBaseline );
			}
		}
		cpuClock_.endFrameAudit( config_.forbidPerFrameCpuUploads );
		auditMs = timer.stopAndGetMs();
	}

	// 4. Present Wait / Frame Pacing Sub-Scope
	currentPhase_.store( FrameExecutionPhase::PresentWait, std::memory_order_release );
	double presentMs = 0.0;
	{
		CanonicalScopedCpuSubTimer timer( cpuClock_, CpuSubScopeKind::PresentWait );
		if ( presentWaitHookFn_ != nullptr ) {
			presentWaitHookFn_( presentWaitUserData_ );
		}
		presentMs = timer.stopAndGetMs();
	}

	drawCallbackCount_.fetch_add( 1u, std::memory_order_release );

	const uint64_t frameEndTicks = readContinuousTimeTicks();
	const double drawCallbackMs =
		continuousTicksToMs( frameEndTicks >= frameStartTicks ? ( frameEndTicks - frameStartTicks ) : 0ull );
	const double totalCpuMs = lastSimulationMs_ + lastStreamingMs_ + drawCallbackMs;

	snap.frameIndex = frameIdx;
	snap.sceneIndex = sceneIndex;
	snap.sceneLocalFrame = sceneLocalFrame;
	snap.isWarmup = isWarmup;
	snap.viewportWidth = ctx.viewportWidth;
	snap.viewportHeight = ctx.viewportHeight;
	snap.frameTotalCpuMs = totalCpuMs;
	snap.simulationMs = lastSimulationMs_;
	snap.streamingMs = lastStreamingMs_;
	snap.visibilityCullMs = visMs;
	snap.commandEncodeMs = encodeMs;
	snap.uploadAuditMs = auditMs;
	snap.presentWaitMs = presentMs;
	snap.gpuSubmissionMs = gpuSubmissionMs;
	snap.perFrameCpuUploadsBytes = cpuClock_.perFrameCpuUploadsBytes();
	snap.perFrameHotAllocs = cpuClock_.perFrameHotAllocs();
	snap.encodedPassCount = ctx.encodedPassCount;
	snap.encodedBlitPassCount = ctx.encodedBlitPassCount;
	snap.encodedParallelCommandBuffers = ctx.encodedParallelCommandBuffers;
	snap.simulationDecoupledFromDraw = simDecoupled;
	snap.streamingDecoupledFromTick = streamDecoupled;
	snap.withinFrameBudget = ( totalCpuMs <= config_.frameBudgetMs );

	if ( snapshotCount_ < maxSnapshots_ ) {
		snapshots_[snapshotCount_++] = snap;
	}
	return snap;
}

inline SceneFrameTelemetrySnapshot
EngineSceneFrameHost::runDecoupledFrame( ISceneFrameSource& source, double fixedSimDtS, double interpAlpha,
										 uint32_t sceneIndex, uint32_t sceneLocalFrame, bool isWarmup,
										 double gpuSubmissionMs, void* nativeCommandQueue,
										 void* nativeCommandBuffer, void* nativePassClock,
										 uint64_t gpuPassTicket ) {
	const uint64_t preFrameAllocs = hotAllocCounterFn_ ? hotAllocCounterFn_() : 0ull;
	(void)runSimulationTick( source, fixedSimDtS );
	(void)runStreamingStep( source );
	return runDrawCallback( source, interpAlpha, sceneIndex, sceneLocalFrame, isWarmup, gpuSubmissionMs,
							nativeCommandQueue, nativeCommandBuffer, nativePassClock, gpuPassTicket,
							preFrameAllocs, hotAllocCounterFn_ != nullptr );
}

inline FourSceneRouteReport
EngineSceneFrameHost::runFixedFourSceneBenchmark( ISceneFrameSource& source,
												  const FixedFourSceneRoute& route,
												  void* nativeCommandQueue ) {
	if ( !initialized_ ) {
		return FourSceneRouteReport{};
	}
	resetSession();

	for ( uint32_t sceneIdx = 0u; sceneIdx < FixedFourSceneRoute::kSceneCount; ++sceneIdx ) {
		const BenchmarkSceneSpec& spec = route.scenes[sceneIdx];
		source.onBenchmarkSceneActivated( spec );

		const double fixedDt = 1.0 / static_cast<double>( std::max<uint32_t>( 1u, spec.targetFps ) );
		const uint32_t totalSceneFrames = spec.warmupFrames + spec.measuredFrames;
		for ( uint32_t localFrame = 0u; localFrame < totalSceneFrames; ++localFrame ) {
			const bool isWarmup = ( localFrame < spec.warmupFrames );
			const double interpAlpha =
				isWarmup ? 0.0
						 : ( spec.measuredFrames > 1u
								 ? static_cast<double>( localFrame - spec.warmupFrames ) /
									   static_cast<double>( spec.measuredFrames - 1u )
								 : 1.0 );
			(void)runDecoupledFrame( source, fixedDt, interpAlpha, sceneIdx, localFrame, isWarmup, 0.0,
									 nativeCommandQueue, nullptr, nullptr, 0u );
		}
	}

	return summarizeRoute( route );
}

inline FourSceneRouteReport
EngineSceneFrameHost::summarizeRoute( const FixedFourSceneRoute& route ) const noexcept {
	FourSceneRouteReport report{};
	if ( !initialized_ ) {
		return report;
	}

	double* scratch = quantileScratch_.get();
	bool allPassed = true;

	for ( uint32_t sceneIdx = 0u; sceneIdx < FixedFourSceneRoute::kSceneCount; ++sceneIdx ) {
		const BenchmarkSceneSpec& spec = route.scenes[sceneIdx];
		BenchmarkSceneReport& sr = report.scenes[sceneIdx];
		sr.sceneId = spec.id;
		sr.sceneName = spec.name;
		sr.warmupFrames = spec.warmupFrames;

		auto collectQuantiles = [&]( auto fieldGetter, double& p50Out, double& p95Out,
									 double& maxOut ) noexcept -> uint32_t {
			uint32_t n = 0u;
			for ( uint32_t i = 0u; i < snapshotCount_; ++i ) {
				const SceneFrameTelemetrySnapshot& snap = snapshots_[i];
				if ( snap.sceneIndex != sceneIdx || snap.isWarmup ) {
					continue;
				}
				scratch[n++] = fieldGetter( snap );
			}
			std::sort( scratch, scratch + n );
			p50Out = computeDoubleQuantile( scratch, n, 0.50 );
			p95Out = computeDoubleQuantile( scratch, n, 0.95 );
			maxOut = n > 0u ? scratch[n - 1u] : 0.0;
			return n;
		};

		sr.measuredFrames =
			collectQuantiles( []( const SceneFrameTelemetrySnapshot& s ) { return s.frameTotalCpuMs; },
							  sr.cpuFrameP50Ms, sr.cpuFrameP95Ms, sr.cpuFrameMaxMs );

		double unusedP50 = 0.0;
		double unusedMax = 0.0;
		(void)collectQuantiles( []( const SceneFrameTelemetrySnapshot& s ) { return s.simulationMs; },
								unusedP50, sr.simulationP95Ms, unusedMax );
		(void)collectQuantiles( []( const SceneFrameTelemetrySnapshot& s ) { return s.streamingMs; },
								unusedP50, sr.streamingP95Ms, unusedMax );
		(void)collectQuantiles( []( const SceneFrameTelemetrySnapshot& s ) { return s.visibilityCullMs; },
								unusedP50, sr.visibilityCullP95Ms, unusedMax );
		(void)collectQuantiles( []( const SceneFrameTelemetrySnapshot& s ) { return s.commandEncodeMs; },
								unusedP50, sr.commandEncodeP95Ms, unusedMax );

		for ( uint32_t i = 0u; i < snapshotCount_; ++i ) {
			const SceneFrameTelemetrySnapshot& snap = snapshots_[i];
			if ( snap.sceneIndex != sceneIdx || snap.isWarmup ) {
				continue;
			}
			sr.totalCpuUploadsBytes += snap.perFrameCpuUploadsBytes;
			sr.totalHotAllocs += snap.perFrameHotAllocs;
			if ( !snap.simulationDecoupledFromDraw || !snap.streamingDecoupledFromTick ) {
				++sr.decouplingViolations;
			}
			if ( config_.forbidPerFrameCpuUploads && snap.perFrameCpuUploadsBytes > 0u ) {
				++sr.uploadViolationFrames;
			}
		}

		sr.passedBudget = ( sr.measuredFrames > 0u ) && ( sr.cpuFrameP95Ms <= spec.frameBudgetMs ) &&
						  ( sr.decouplingViolations == 0u ) && ( sr.uploadViolationFrames == 0u ) &&
						  ( sr.totalHotAllocs == 0u );

		report.totalMeasuredFrames += sr.measuredFrames;
		report.totalCpuUploadsBytes += sr.totalCpuUploadsBytes;
		report.totalHotAllocs += sr.totalHotAllocs;
		report.totalDecouplingViolations += sr.decouplingViolations;
		report.totalUploadViolations += sr.uploadViolationFrames;
		if ( !sr.passedBudget ) {
			allPassed = false;
		}
	}

	const uint64_t hostDecouplingViol = decouplingViolations_.load( std::memory_order_acquire );
	report.totalDecouplingViolations =
		std::max<uint64_t>( report.totalDecouplingViolations, hostDecouplingViol );
	report.totalUploadViolations =
		std::max<uint64_t>( report.totalUploadViolations, cpuClock_.uploadViolationFrames() );
	report.totalAllocViolations = cpuClock_.allocViolationFrames();
	report.allScenesPassed = allPassed && ( report.totalMeasuredFrames > 0u ) &&
							 ( report.totalDecouplingViolations == 0u ) &&
							 ( report.totalUploadViolations == 0u ) && ( report.totalAllocViolations == 0u );
	return report;
}

inline std::string
EngineSceneFrameHost::exportTelemetryJson( const FixedFourSceneRoute& route,
										   const FourSceneRouteReport& report ) const {
	const CpuSubScopeReport<kCanonicalCpuSubScopeCount> cpuRep = cpuClock_.report();

	std::string out;
	out.reserve( 16384u + static_cast<size_t>( snapshotCount_ ) * 256u );

	out.append( "{\"schema_version\":1,\"config\":{\"target_width\":" );
	detail::appendJsonUint64( out, config_.targetWidth );
	out.append( ",\"target_height\":" );
	detail::appendJsonUint64( out, config_.targetHeight );
	out.append( ",\"target_fps\":" );
	detail::appendJsonUint64( out, config_.targetFps );
	out.append( ",\"frame_budget_ms\":" );
	detail::appendJsonFiniteDouble( out, config_.frameBudgetMs );
	out.append( ",\"enable_blit_pass_timing\":" );
	out.append( config_.enableBlitPassTiming ? "true" : "false" );
	out.append( ",\"enable_parallel_command_encoding\":" );
	out.append( config_.enableParallelCommandEncoding ? "true" : "false" );
	out.append( ",\"forbid_per_frame_cpu_uploads\":" );
	out.append( config_.forbidPerFrameCpuUploads ? "true" : "false" );
	out.append( ",\"district_crossing_budget_ms\":" );
	detail::appendJsonFiniteDouble( out, config_.districtCrossingBudgetMs );
	out.append( "},\"summary\":{\"total_measured_frames\":" );
	detail::appendJsonUint64( out, report.totalMeasuredFrames );
	out.append( ",\"total_cpu_uploads_bytes\":" );
	detail::appendJsonUint64( out, report.totalCpuUploadsBytes );
	out.append( ",\"total_hot_allocs\":" );
	detail::appendJsonUint64( out, report.totalHotAllocs );
	out.append( ",\"total_decoupling_violations\":" );
	detail::appendJsonUint64( out, report.totalDecouplingViolations );
	out.append( ",\"total_upload_violations\":" );
	detail::appendJsonUint64( out, report.totalUploadViolations );
	out.append( ",\"total_alloc_violations\":" );
	detail::appendJsonUint64( out, report.totalAllocViolations );
	out.append( ",\"all_scenes_passed\":" );
	out.append( report.allScenesPassed ? "true" : "false" );
	out.append( "},\"scenes\":[" );

	for ( uint32_t i = 0u; i < FixedFourSceneRoute::kSceneCount; ++i ) {
		if ( i > 0u ) {
			out.push_back( ',' );
		}
		const BenchmarkSceneSpec& spec = route.scenes[i];
		const BenchmarkSceneReport& sr = report.scenes[i];
		out.append( "{\"index\":" );
		detail::appendJsonUint64( out, i );
		out.append( ",\"name\":" );
		detail::appendJsonEscapedString( out, spec.name ? spec.name : "" );
		out.append( ",\"lighting_preset\":" );
		detail::appendJsonEscapedString( out, spec.lighting.presetName ? spec.lighting.presetName : "" );
		out.append( ",\"target_width\":" );
		detail::appendJsonUint64( out, spec.targetWidth );
		out.append( ",\"target_height\":" );
		detail::appendJsonUint64( out, spec.targetHeight );
		out.append( ",\"warmup_frames\":" );
		detail::appendJsonUint64( out, sr.warmupFrames );
		out.append( ",\"measured_frames\":" );
		detail::appendJsonUint64( out, sr.measuredFrames );
		out.append( ",\"start_pose\":" );
		detail::appendJsonCameraPose( out, spec.startPose );
		out.append( ",\"end_pose\":" );
		detail::appendJsonCameraPose( out, spec.endPose );
		out.append( ",\"cpu_frame_p50_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.cpuFrameP50Ms );
		out.append( ",\"cpu_frame_p95_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.cpuFrameP95Ms );
		out.append( ",\"cpu_frame_max_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.cpuFrameMaxMs );
		out.append( ",\"simulation_p95_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.simulationP95Ms );
		out.append( ",\"streaming_p95_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.streamingP95Ms );
		out.append( ",\"visibility_cull_p95_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.visibilityCullP95Ms );
		out.append( ",\"command_encode_p95_ms\":" );
		detail::appendJsonFiniteDouble( out, sr.commandEncodeP95Ms );
		out.append( ",\"total_cpu_uploads_bytes\":" );
		detail::appendJsonUint64( out, sr.totalCpuUploadsBytes );
		out.append( ",\"total_hot_allocs\":" );
		detail::appendJsonUint64( out, sr.totalHotAllocs );
		out.append( ",\"decoupling_violations\":" );
		detail::appendJsonUint64( out, sr.decouplingViolations );
		out.append( ",\"passed_budget\":" );
		out.append( sr.passedBudget ? "true" : "false" );
		out.push_back( '}' );
	}

	out.append( "],\"cpu_subscopes\":[" );
	for ( uint32_t s = 0u; s < kCanonicalCpuSubScopeCount; ++s ) {
		if ( s > 0u ) {
			out.push_back( ',' );
		}
		const CpuSubScopeStats& st = cpuRep.scopes[s];
		out.append( "{\"name\":" );
		detail::appendJsonEscapedString( out, st.name ? st.name : "" );
		out.append( ",\"samples\":" );
		detail::appendJsonUint64( out, st.samples );
		out.append( ",\"total_written\":" );
		detail::appendJsonUint64( out, st.totalWritten );
		out.append( ",\"min_ms\":" );
		detail::appendJsonFiniteDouble( out, st.minMs );
		out.append( ",\"mean_ms\":" );
		detail::appendJsonFiniteDouble( out, st.meanMs );
		out.append( ",\"p50_ms\":" );
		detail::appendJsonFiniteDouble( out, st.p50Ms );
		out.append( ",\"p95_ms\":" );
		detail::appendJsonFiniteDouble( out, st.p95Ms );
		out.append( ",\"p99_ms\":" );
		detail::appendJsonFiniteDouble( out, st.p99Ms );
		out.append( ",\"max_ms\":" );
		detail::appendJsonFiniteDouble( out, st.maxMs );
		out.push_back( '}' );
	}

	out.append( "],\"raw_samples\":[" );
	for ( uint32_t i = 0u; i < snapshotCount_; ++i ) {
		if ( i > 0u ) {
			out.push_back( ',' );
		}
		const SceneFrameTelemetrySnapshot& snap = snapshots_[i];
		out.append( "{\"frame_index\":" );
		detail::appendJsonUint64( out, snap.frameIndex );
		out.append( ",\"scene_index\":" );
		detail::appendJsonUint64( out, snap.sceneIndex );
		out.append( ",\"scene_local_frame\":" );
		detail::appendJsonUint64( out, snap.sceneLocalFrame );
		out.append( ",\"is_warmup\":" );
		out.append( snap.isWarmup ? "true" : "false" );
		out.append( ",\"frame_total_cpu_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.frameTotalCpuMs );
		out.append( ",\"simulation_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.simulationMs );
		out.append( ",\"streaming_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.streamingMs );
		out.append( ",\"visibility_cull_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.visibilityCullMs );
		out.append( ",\"command_encode_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.commandEncodeMs );
		out.append( ",\"upload_audit_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.uploadAuditMs );
		out.append( ",\"present_wait_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.presentWaitMs );
		out.append( ",\"gpu_submission_ms\":" );
		detail::appendJsonFiniteDouble( out, snap.gpuSubmissionMs );
		out.append( ",\"per_frame_cpu_uploads_bytes\":" );
		detail::appendJsonUint64( out, snap.perFrameCpuUploadsBytes );
		out.append( ",\"per_frame_hot_allocs\":" );
		detail::appendJsonUint64( out, snap.perFrameHotAllocs );
		out.append( ",\"encoded_pass_count\":" );
		detail::appendJsonUint64( out, snap.encodedPassCount );
		out.append( ",\"encoded_blit_pass_count\":" );
		detail::appendJsonUint64( out, snap.encodedBlitPassCount );
		out.append( ",\"encoded_parallel_command_buffers\":" );
		detail::appendJsonUint64( out, snap.encodedParallelCommandBuffers );
		out.append( ",\"simulation_decoupled_from_draw\":" );
		out.append( snap.simulationDecoupledFromDraw ? "true" : "false" );
		out.append( ",\"streaming_decoupled_from_tick\":" );
		out.append( snap.streamingDecoupledFromTick ? "true" : "false" );
		out.append( ",\"within_frame_budget\":" );
		out.append( snap.withinFrameBudget ? "true" : "false" );
		out.push_back( '}' );
	}
	out.append( "]}" );
	return out;
}

} // namespace engine::telemetry::frontier

#endif // ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_HPP
