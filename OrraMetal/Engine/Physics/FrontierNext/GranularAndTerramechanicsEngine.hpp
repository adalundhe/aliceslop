#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_HPP_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Granular Continuum & Terramechanics Host + GPU
//
// Pure C++20 Deterministic 2.5D Cellular + 3D Particle Granular Avalanche &
// Bekker-Wong Terramechanics Engine + Strict Mirrored JSON Config +
// Isolated Objective-C++ Metal 3.1 GPU Compute Engine.
//
// Invariants:
//   - 100% engine-generic (zero game-specific headers or symbols).
//   - Zero-cost disabled path (0 B CPU & GPU allocated when cfg.enabled == false).
//   - Zero steady-state heap allocations in step(), applyStamps(),
//     evaluateTireContact(), evaluateBootContact(), and GPU encoding.
//   - Exact CPU <-> Metal 3.1 parity (< 1e-4, typically < 1e-6).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::physics::frontier {

// ============================================================================
// Strict Mirrored JSON Configuration
// (`Engine/Config/Physics/FrontierNext/granular_and_terramechanics_engine_config.json`)
// ============================================================================
struct GranularAndTerramechanicsConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	bool enableJamming = true;
	bool enableCohesion = true;
	bool enableCompactionHardening = true;

	uint32_t gridDimX = 64u;
	uint32_t gridDimY = 64u;
	float cellSizeM = 0.25f;
	float originXM = -8.0f;
	float originYM = -8.0f;

	float fixedTimeStepSec = 1.0f / 60.0f;
	uint32_t avalancheSubstepsPerStep = 2u;
	float gravityMps2 = kGranularStdGravityMps2;
	float avalancheRelaxation = 0.50f;
	float compactionHardeningGain = 0.28f;
	float jammingMarginRad = 0.035f;
	float minFlowDepthM = 1.0e-5f;
	float bermConservationGain = 1.0f;
	float moistureSofteningMax = 0.65f;
	float maxAvalancheSpeedMps = 12.0f;

	uint32_t maxStampsPerStep = 64u;
	uint32_t maxEjectaParticles = 1024u;
	float particleAirDragPerS = 0.35f;
	float particleRestitution = 0.15f;

	[[nodiscard]] bool operator==( const GranularAndTerramechanicsConfig& ) const noexcept = default;

	[[nodiscard]] uint32_t uniformFlags() const noexcept {
		uint32_t f = kGranularFlagNone;
		if ( enabled ) {
			f |= kGranularFlagEnabled;
		}
		if ( enableJamming ) {
			f |= kGranularFlagEnableJamming;
		}
		if ( enableCohesion ) {
			f |= kGranularFlagEnableCohesion;
		}
		if ( enableCompactionHardening ) {
			f |= kGranularFlagEnableCompactionHardening;
		}
		return f;
	}

	[[nodiscard]] static engine::core::ConfigResult<GranularAndTerramechanicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		GranularAndTerramechanicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		c.enableJamming = r.requireBool( "enable_jamming" );
		c.enableCohesion = r.requireBool( "enable_cohesion" );
		c.enableCompactionHardening = r.requireBool( "enable_compaction_hardening" );

		c.gridDimX = r.requireUint( "grid_dim_x", 4u, 2048u );
		c.gridDimY = r.requireUint( "grid_dim_y", 4u, 2048u );
		if ( r.ok() && static_cast<uint64_t>( c.gridDimX ) * static_cast<uint64_t>( c.gridDimY ) > 4194304ull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid_dim_y",
					"granular grid cell count exceeds 4M hardware allocation guard" );
		}
		c.cellSizeM = r.requireFloat( "cell_size_m", 0.01f, 50.0f );
		c.originXM = r.requireFloat( "origin_x_m", -1.0e6f, 1.0e6f );
		c.originYM = r.requireFloat( "origin_y_m", -1.0e6f, 1.0e6f );

		c.fixedTimeStepSec = r.requireFloat( "fixed_time_step_sec", 1.0e-4f, 0.1f );
		c.avalancheSubstepsPerStep = r.requireUint( "avalanche_substeps_per_step", 1u, 32u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", 0.1f, 50.0f );
		c.avalancheRelaxation = r.requireFloat( "avalanche_relaxation", 0.01f, 0.55f );
		c.compactionHardeningGain = r.requireFloat( "compaction_hardening_gain", 0.0f, 2.0f );
		c.jammingMarginRad = r.requireFloat( "jamming_margin_rad", 0.0f, 0.35f );
		c.minFlowDepthM = r.requireFloat( "min_flow_depth_m", 1.0e-7f, 0.05f );
		c.bermConservationGain = r.requireFloat( "berm_conservation_gain", 0.0f, 1.5f );
		c.moistureSofteningMax = r.requireFloat( "moisture_softening_max", 0.0f, 0.90f );
		c.maxAvalancheSpeedMps = r.requireFloat( "max_avalanche_speed_mps", 0.5f, 100.0f );

		c.maxStampsPerStep = r.requireUint( "max_stamps_per_step", 1u, 4096u );
		c.maxEjectaParticles = r.requireUint( "max_ejecta_particles", 0u, 65536u );
		c.particleAirDragPerS = r.requireFloat( "particle_air_drag_per_s", 0.0f, 20.0f );
		c.particleRestitution = r.requireFloat( "particle_restitution", 0.0f, 0.95f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GranularAndTerramechanicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GranularAndTerramechanicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GranularAndTerramechanicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GranularAndTerramechanicsConfig>( "Physics/FrontierNext/GranularAndTerramechanicsEngine" );
	}
};

struct GranularTelemetry {
	double totalGranularVolumeM3 = 0.0;
	double totalParticleVolumeM3 = 0.0;
	double totalConservedVolumeM3 = 0.0;
	float maxSurfaceHeightM = 0.0f;
	float maxRutDepthM = 0.0f;
	float maxSlopeAngleDeg = 0.0f;
	float meanActiveSlopeDeg = 0.0f;
	float coneEquivalentAngleDeg = 0.0f;
	uint32_t avalanchingCellCount = 0u;
	uint32_t jammedCellCount = 0u;
	uint32_t activeParticleCount = 0u;
	uint64_t stampOverflowCount = 0ull;
	uint64_t ringOverwriteCount = 0ull;
};

// ============================================================================
// Pure C++20 Host Solver: GranularAndTerramechanicsEngine
// ============================================================================
class GranularAndTerramechanicsEngine {
	GranularAndTerramechanicsConfig cfg_{};
	std::vector<GranularCellGpu> cellsA_{};
	std::vector<GranularCellGpu> cellsB_{};
	std::vector<GranularFlux8Gpu> fluxes_{};
	std::vector<GranularToolStampGpu> pendingStamps_{};
	std::vector<GranularParticleGpu> particles_{};
	uint32_t pendingStampCount_ = 0u;
	uint32_t particleCursor_ = 0u;
	uint32_t stepIndex_ = 0u;
	float simTimeSec_ = 0.0f;
	uint64_t stampOverflowCount_ = 0ull;
	uint64_t ringOverwriteCount_ = 0ull;
	bool active_ = false;

	[[nodiscard]] bool worldToCell( float worldX, float worldY, uint32_t& outX, uint32_t& outY ) const noexcept {
		const float fx = ( worldX - cfg_.originXM ) / cfg_.cellSizeM;
		const float fy = ( worldY - cfg_.originYM ) / cfg_.cellSizeM;
		if ( !std::isfinite( fx ) || !std::isfinite( fy ) || fx < 0.0f || fy < 0.0f ) {
			return false;
		}
		const uint32_t ix = static_cast<uint32_t>( fx );
		const uint32_t iy = static_cast<uint32_t>( fy );
		if ( ix >= cfg_.gridDimX || iy >= cfg_.gridDimY ) {
			return false;
		}
		outX = ix;
		outY = iy;
		return true;
	}

	// Precompute exact carved-volume-to-berm-weight balance factor so interactive stamps conserve volume.
	void calibrateStampBermVolumeScale( GranularToolStampGpu& st ) const noexcept {
		if ( st.stampKind == kGranularStampDeposit || st.stampKind == kGranularStampExcavate ) {
			st.bermVolumeScale = 0.0f;
			return;
		}
		const float targetD = std::max( 0.0f, st.sinkageOrDepthM );
		if ( targetD <= 1.0e-6f ) {
			st.bermVolumeScale = 0.0f;
			return;
		}
		const float spread = std::max( 1.15f, st.bermSpreadScale );
		const float outerHalfL = std::max( st.halfLengthM * spread, st.halfLengthM + 1.05f * cfg_.cellSizeM );
		const float outerHalfW = std::max( st.halfWidthM * spread, st.halfWidthM + 1.05f * cfg_.cellSizeM );
		const float maxRadius =
			std::max( outerHalfL, outerHalfW ) * 1.5f + std::max( st.halfLengthM, st.halfWidthM ) * 1.5f +
			std::fabs( st.bulldozeThrowM ) + 2.0f * cfg_.cellSizeM;
		const float minX = st.centerXY.x - maxRadius;
		const float maxX = st.centerXY.x + maxRadius;
		const float minY = st.centerXY.y - maxRadius;
		const float maxY = st.centerXY.y + maxRadius;

		const int32_t x0 = std::max<int32_t>( 0, static_cast<int32_t>( std::floor( ( minX - cfg_.originXM ) / cfg_.cellSizeM ) ) );
		const int32_t x1 = std::min<int32_t>( static_cast<int32_t>( cfg_.gridDimX ) - 1,
											  static_cast<int32_t>( std::ceil( ( maxX - cfg_.originXM ) / cfg_.cellSizeM ) ) );
		const int32_t y0 = std::max<int32_t>( 0, static_cast<int32_t>( std::floor( ( minY - cfg_.originYM ) / cfg_.cellSizeM ) ) );
		const int32_t y1 = std::min<int32_t>( static_cast<int32_t>( cfg_.gridDimY ) - 1,
											  static_cast<int32_t>( std::ceil( ( maxY - cfg_.originYM ) / cfg_.cellSizeM ) ) );

		double carvedHeightSum = 0.0;
		double bermWeightSum = 0.0;
		const GranularSimUniforms u = buildUniforms( cfg_.fixedTimeStepSec );
		for ( int32_t iy = y0; iy <= y1; ++iy ) {
			for ( int32_t ix = x0; ix <= x1; ++ix ) {
				const uint32_t ux = static_cast<uint32_t>( ix );
				const uint32_t uy = static_cast<uint32_t>( iy );
				const GranularVec2 p = granular_detail::grnCellCenterXY( ux, uy, u );
				const float wCarve = evalGranularStampCarveWeightCell( p, u.cellSizeM, st );
				if ( wCarve > 0.0f ) {
					float h = granular_detail::grnMax(
						0.0f, granular_detail::grnFiniteOr(
								  cellsA_[granular_detail::grnCellIndex( ux, uy, cfg_.gridDimX )].granularDepthM,
								  0.0f ) );
					for ( uint32_t ps = 0u; ps < pendingStampCount_; ++ps ) {
						h = evalGranularStampDepthAfter( p, h, pendingStamps_[ps], u );
					}
					carvedHeightSum += static_cast<double>( std::min( h, targetD * wCarve ) );
				} else {
					const float wBerm = evalGranularStampBermWeightCell( p, u.cellSizeM, st );
					if ( wBerm > 0.0f ) {
						bermWeightSum += static_cast<double>( wBerm );
					}
				}
			}
		}
		if ( bermWeightSum > 1.0e-7 && carvedHeightSum > 0.0 ) {
			st.bermVolumeScale = static_cast<float>( carvedHeightSum / ( static_cast<double>( targetD ) * bermWeightSum ) );
		} else {
			st.bermVolumeScale = 0.0f;
		}
	}

	void stepParticles( float dtSec ) noexcept {
		if ( particles_.empty() || !( dtSec > 0.0f ) ) {
			return;
		}
		const float cellArea = cfg_.cellSizeM * cfg_.cellSizeM;
		const float dragDecay = std::exp( -cfg_.particleAirDragPerS * dtSec );
		for ( GranularParticleGpu& pt : particles_ ) {
			if ( pt.active == 0u || pt.maxLifetimeSec <= 0.0f ) {
				continue;
			}
			pt.velMps.x *= dragDecay;
			pt.velMps.y *= dragDecay;
			pt.velMps.z = ( pt.velMps.z - cfg_.gravityMps2 * dtSec ) * dragDecay;
			pt.posM.x += pt.velMps.x * dtSec;
			pt.posM.y += pt.velMps.y * dtSec;
			pt.posM.z += pt.velMps.z * dtSec;
			pt.ageSec += dtSec;

			uint32_t cx = 0u;
			uint32_t cy = 0u;
			if ( worldToCell( pt.posM.x, pt.posM.y, cx, cy ) ) {
				GranularCellGpu& cell = cellsA_[granular_detail::grnCellIndex( cx, cy, cfg_.gridDimX )];
				const float surfaceZ = cell.bedrockHeightM + cell.granularDepthM;
				if ( pt.posM.z <= surfaceZ || pt.ageSec >= pt.maxLifetimeSec ) {
					// Re-deposit particle volume conservatively back into the heightfield.
					cell.granularDepthM += std::max( 0.0f, pt.volumeM3 ) / cellArea;
					cell.materialKind = pt.materialKind;
					pt.volumeM3 = 0.0f;
					pt.active = 0u;
				}
			} else if ( pt.ageSec >= pt.maxLifetimeSec ) {
				pt.active = 0u;
			}
		}
	}

public:
	GranularAndTerramechanicsEngine() noexcept = default;

	void init( const GranularAndTerramechanicsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return;
		}
		const size_t nCells = static_cast<size_t>( cfg_.gridDimX ) * static_cast<size_t>( cfg_.gridDimY );
		cellsA_.assign( nCells, GranularCellGpu{} );
		cellsB_.assign( nCells, GranularCellGpu{} );
		fluxes_.assign( nCells, GranularFlux8Gpu{} );
		pendingStamps_.assign( static_cast<size_t>( cfg_.maxStampsPerStep ), GranularToolStampGpu{} );
		particles_.assign( static_cast<size_t>( cfg_.maxEjectaParticles ), GranularParticleGpu{} );
		pendingStampCount_ = 0u;
		particleCursor_ = 0u;
		stepIndex_ = 0u;
		simTimeSec_ = 0.0f;
		stampOverflowCount_ = 0ull;
		ringOverwriteCount_ = 0ull;
		active_ = true;
	}

	void shutdown() noexcept {
		cellsA_.clear();
		cellsA_.shrink_to_fit();
		cellsB_.clear();
		cellsB_.shrink_to_fit();
		fluxes_.clear();
		fluxes_.shrink_to_fit();
		pendingStamps_.clear();
		pendingStamps_.shrink_to_fit();
		particles_.clear();
		particles_.shrink_to_fit();
		pendingStampCount_ = 0u;
		particleCursor_ = 0u;
		stepIndex_ = 0u;
		simTimeSec_ = 0.0f;
		stampOverflowCount_ = 0ull;
		ringOverwriteCount_ = 0ull;
		active_ = false;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const GranularAndTerramechanicsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint64_t stampOverflowCount() const noexcept { return stampOverflowCount_; }
	[[nodiscard]] uint64_t ringOverwriteCount() const noexcept { return ringOverwriteCount_; }
	void resetOverflowTelemetry() noexcept {
		stampOverflowCount_ = 0ull;
		ringOverwriteCount_ = 0ull;
	}

	[[nodiscard]] size_t residentCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return cellsA_.capacity() * sizeof( GranularCellGpu ) + cellsB_.capacity() * sizeof( GranularCellGpu ) +
			   fluxes_.capacity() * sizeof( GranularFlux8Gpu ) +
			   pendingStamps_.capacity() * sizeof( GranularToolStampGpu ) +
			   particles_.capacity() * sizeof( GranularParticleGpu );
	}

	[[nodiscard]] std::span<const GranularCellGpu> cells() const noexcept { return cellsA_; }
	[[nodiscard]] std::span<GranularCellGpu> cellsMutable() noexcept { return cellsA_; }
	[[nodiscard]] std::span<const GranularFlux8Gpu> fluxes() const noexcept { return fluxes_; }
	[[nodiscard]] std::span<const GranularToolStampGpu> pendingStamps() const noexcept {
		return std::span<const GranularToolStampGpu>( pendingStamps_.data(), pendingStampCount_ );
	}

	[[nodiscard]] GranularSimUniforms buildUniforms( float dtSec ) const noexcept {
		GranularSimUniforms u{};
		u.originXY = GranularVec2{ cfg_.originXM, cfg_.originYM };
		u.cellSizeM = cfg_.cellSizeM;
		u.dtSec = dtSec;
		u.dimX = cfg_.gridDimX;
		u.dimY = cfg_.gridDimY;
		u.stampCount = pendingStampCount_;
		u.flags = cfg_.uniformFlags();
		u.gravityMps2 = cfg_.gravityMps2;
		u.avalancheRelaxation = cfg_.avalancheRelaxation;
		u.compactionHardeningGain = cfg_.compactionHardeningGain;
		u.jammingMarginRad = cfg_.jammingMarginRad;
		u.minFlowDepthM = cfg_.minFlowDepthM;
		u.bermConservationGain = cfg_.bermConservationGain;
		u.moistureSofteningMax = cfg_.moistureSofteningMax;
		u.maxAvalancheSpeedMps = cfg_.maxAvalancheSpeedMps;
		u.stepIndex = stepIndex_;
		u.simTimeSec = simTimeSec_;
		return u;
	}

	void fillUniformBed( float bedrockZ, float granularDepthM, uint32_t materialKind, float compaction01 = 0.0f,
						 float moisture01 = 0.0f ) noexcept {
		if ( !active_ ) {
			return;
		}
		const float d = std::max( 0.0f, granularDepthM );
		const float c = std::clamp( compaction01, 0.0f, 1.0f );
		const float m = std::clamp( moisture01, 0.0f, 1.0f );
		for ( GranularCellGpu& cell : cellsA_ ) {
			cell.bedrockHeightM = bedrockZ;
			cell.granularDepthM = d;
			cell.compaction01 = c;
			cell.moisture01 = m;
			cell.rutDepthM = 0.0f;
			cell.flowSpeedMps = 0.0f;
			cell.materialKind = materialKind;
			cell.flags = kGranularCellFlagNone;
		}
	}

	void addGranularColumn( float centerXM, float centerYM, float radiusM, float heightM, uint32_t materialKind,
							float compaction01 = 0.0f, float moisture01 = 0.0f ) noexcept {
		if ( !active_ || !( radiusM > 0.0f ) || !( heightM > 0.0f ) ) {
			return;
		}
		const float r2 = radiusM * radiusM;
		const GranularSimUniforms u = buildUniforms( cfg_.fixedTimeStepSec );
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const GranularVec2 p = granular_detail::grnCellCenterXY( x, y, u );
				const float dx = p.x - centerXM;
				const float dy = p.y - centerYM;
				if ( dx * dx + dy * dy <= r2 ) {
					GranularCellGpu& cell = cellsA_[granular_detail::grnCellIndex( x, y, cfg_.gridDimX )];
					cell.granularDepthM += heightM;
					cell.materialKind = materialKind;
					cell.compaction01 = std::clamp( compaction01, 0.0f, 1.0f );
					cell.moisture01 = std::clamp( moisture01, 0.0f, 1.0f );
				}
			}
		}
	}

	// Queue an interactive wheel rut, boot print, bulldozer pass, excavation, or deposit (0 allocs).
	bool queueStamp( GranularToolStampGpu stamp, bool autoCalibrateBermVolume = true ) noexcept {
		if ( !active_ ) {
			return false;
		}
		if ( pendingStampCount_ >= pendingStamps_.size() ) {
			++stampOverflowCount_;
			return false;
		}
		stamp.active = 1u;
		if ( autoCalibrateBermVolume ) {
			calibrateStampBermVolumeScale( stamp );
		}
		pendingStamps_[pendingStampCount_] = stamp;
		++pendingStampCount_;
		return true;
	}

	void clearPendingStamps() noexcept { pendingStampCount_ = 0u; }

	// Spawn a 3D ballistic granular ejecta particle from a ring pool (0 steady-state allocs).
	bool spawnEjectaParticle( GranularVec3 posM, GranularVec3 velMps, float volumeM3, uint32_t materialKind,
							  float maxLifetimeSec = 2.0f ) noexcept {
		if ( !active_ || particles_.empty() || !( volumeM3 > 0.0f ) ) {
			return false;
		}
		const uint32_t slot = particleCursor_ % static_cast<uint32_t>( particles_.size() );
		++particleCursor_;
		GranularParticleGpu& pt = particles_[slot];
		if ( pt.active != 0u ) {
			++ringOverwriteCount_;
		}
		pt.posM = posM;
		pt.velMps = velMps;
		pt.volumeM3 = volumeM3;
		pt.ageSec = 0.0f;
		pt.maxLifetimeSec = std::max( 0.05f, maxLifetimeSec );
		pt.materialKind = materialKind;
		pt.active = 1u;
		return true;
	}

	// Evaluate Bekker-Wong tire contact at a world position and optionally queue a persistent rut stamp.
	[[nodiscard]] TerramechanicsContactResult
	evaluateTireContact( float worldX, float worldY, GranularVec2 headingXY, float normalLoadN, float tireWidthM,
						 float contactLengthM, float slipRatio, bool carvePersistentRut = false ) noexcept {
		uint32_t cx = 0u;
		uint32_t cy = 0u;
		GranularMaterialProps mat = makeGranularMaterialPreset( kGranularDrySand );
		float moist = 0.0f;
		float comp = 0.0f;
		uint32_t matKind = kGranularDrySand;
		if ( active_ && worldToCell( worldX, worldY, cx, cy ) ) {
			const GranularCellGpu& cell = cellsA_[granular_detail::grnCellIndex( cx, cy, cfg_.gridDimX )];
			matKind = cell.materialKind;
			mat = makeGranularMaterialPreset( matKind );
			moist = cell.moisture01;
			comp = cell.compaction01;
		}
		const TerramechanicsContactResult res = evaluateBekkerWongContact(
			normalLoadN, tireWidthM, contactLengthM, slipRatio, moist, comp, mat, cfg_.gravityMps2 );
		if ( active_ && carvePersistentRut && res.rutCarveDepthM > 1.0e-5f ) {
			GranularToolStampGpu st{};
			st.centerXY = GranularVec2{ worldX, worldY };
			st.dirXY = headingXY;
			st.halfWidthM = 0.5f * std::max( 0.04f, tireWidthM );
			st.halfLengthM = 0.5f * std::max( 0.08f, contactLengthM );
			st.sinkageOrDepthM = res.rutCarveDepthM;
			st.bermSpreadScale = 1.9f;
			st.compactionAdd01 = res.compactionDelta01;
			st.bulldozeThrowM = 0.0f;
			st.slipRatio = slipRatio;
			st.stampKind = kGranularStampWheelRut;
			st.materialKind = matKind;
			(void)queueStamp( st, true );
		}
		return res;
	}

	// Evaluate Bekker-Wong bipedal boot contact at a world position and optionally queue a footprint stamp.
	[[nodiscard]] TerramechanicsContactResult
	evaluateBootContact( float worldX, float worldY, GranularVec2 headingXY, float normalLoadN, float soleWidthM,
						 float soleLengthM, float pushOffSlipRatio, bool carveFootprint = false ) noexcept {
		uint32_t cx = 0u;
		uint32_t cy = 0u;
		GranularMaterialProps mat = makeGranularMaterialPreset( kGranularDrySand );
		float moist = 0.0f;
		float comp = 0.0f;
		uint32_t matKind = kGranularDrySand;
		if ( active_ && worldToCell( worldX, worldY, cx, cy ) ) {
			const GranularCellGpu& cell = cellsA_[granular_detail::grnCellIndex( cx, cy, cfg_.gridDimX )];
			matKind = cell.materialKind;
			mat = makeGranularMaterialPreset( matKind );
			moist = cell.moisture01;
			comp = cell.compaction01;
		}
		const TerramechanicsContactResult res = evaluateBekkerWongContact(
			normalLoadN, soleWidthM, soleLengthM, pushOffSlipRatio, moist, comp, mat, cfg_.gravityMps2 );
		if ( active_ && carveFootprint && res.rutCarveDepthM > 1.0e-5f ) {
			GranularToolStampGpu st{};
			st.centerXY = GranularVec2{ worldX, worldY };
			st.dirXY = headingXY;
			st.halfWidthM = 0.5f * std::max( 0.04f, soleWidthM );
			st.halfLengthM = 0.5f * std::max( 0.10f, soleLengthM );
			st.sinkageOrDepthM = res.rutCarveDepthM;
			st.bermSpreadScale = 1.7f;
			st.compactionAdd01 = res.compactionDelta01;
			st.bulldozeThrowM = 0.0f;
			st.slipRatio = pushOffSlipRatio;
			st.stampKind = kGranularStampBootFootprint;
			st.materialKind = matKind;
			(void)queueStamp( st, true );
		}
		return res;
	}

	// Apply queued stamps synchronously on CPU (0 steady-state heap allocations).
	void applyPendingStampsCpu( bool clearAfter = true ) noexcept {
		if ( !active_ || pendingStampCount_ == 0u ) {
			return;
		}
		const GranularSimUniforms u = buildUniforms( cfg_.fixedTimeStepSec );
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const uint32_t idx = granular_detail::grnCellIndex( x, y, cfg_.gridDimX );
				cellsB_[idx] = evalGranularApplyStampsCell( x, y, cellsA_.data(), pendingStamps_.data(), u );
			}
		}
		cellsA_.swap( cellsB_ );
		if ( clearAfter ) {
			pendingStampCount_ = 0u;
		}
	}

	// Advance one exact Mohr-Coulomb avalanche substep on CPU (0 steady-state heap allocations).
	void stepAvalancheSubstepCpu( float substepDtSec ) noexcept {
		if ( !active_ ) {
			return;
		}
		const GranularSimUniforms u = buildUniforms( substepDtSec );
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const uint32_t idx = granular_detail::grnCellIndex( x, y, cfg_.gridDimX );
				fluxes_[idx] = evalGranularAvalancheFluxCell( x, y, cellsA_.data(), u );
			}
		}
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const uint32_t idx = granular_detail::grnCellIndex( x, y, cfg_.gridDimX );
				cellsB_[idx] = evalGranularApplyFluxCell( x, y, cellsA_.data(), fluxes_.data(), u );
			}
		}
		cellsA_.swap( cellsB_ );
	}

	// Full fixed simulation step: stamps -> avalanche substeps -> 3D ejecta particles (0 allocs).
	void stepFixed( float dtSec = -1.0f ) noexcept {
		if ( !active_ ) {
			return;
		}
		const float dt = ( dtSec > 0.0f ) ? dtSec : cfg_.fixedTimeStepSec;
		if ( pendingStampCount_ > 0u ) {
			applyPendingStampsCpu( true );
		}
		const uint32_t substeps = std::max( 1u, cfg_.avalancheSubstepsPerStep );
		const float subDt = dt / static_cast<float>( substeps );
		for ( uint32_t s = 0u; s < substeps; ++s ) {
			stepAvalancheSubstepCpu( subDt );
		}
		stepParticles( dt );
		++stepIndex_;
		simTimeSec_ += dt;
	}

	[[nodiscard]] GranularTelemetry computeTelemetry() const noexcept {
		GranularTelemetry t{};
		if ( !active_ ) {
			return t;
		}
		const double cellArea = static_cast<double>( cfg_.cellSizeM ) * static_cast<double>( cfg_.cellSizeM );
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const GranularCellGpu& c = cellsA_[granular_detail::grnCellIndex( x, y, cfg_.gridDimX )];
				const float h = std::max( 0.0f, c.granularDepthM );
				t.totalGranularVolumeM3 += static_cast<double>( h ) * cellArea;
				t.maxSurfaceHeightM = std::max( t.maxSurfaceHeightM, c.bedrockHeightM + h );
				t.maxRutDepthM = std::max( t.maxRutDepthM, c.rutDepthM );
				if ( ( c.flags & kGranularCellFlagAvalanching ) != 0u ) {
					++t.avalanchingCellCount;
				}
				if ( ( c.flags & kGranularCellFlagJammed ) != 0u ) {
					++t.jammedCellCount;
				}
			}
		}

		double slopeAngleSumDeg = 0.0;
		uint32_t slopeSampleCount = 0u;
		const float minInteriorH = std::max( 0.02f, 0.12f * t.maxSurfaceHeightM );
		const float maxInteriorH = 0.88f * t.maxSurfaceHeightM;
		for ( uint32_t y = 1u; y + 1u < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 1u; x + 1u < cfg_.gridDimX; ++x ) {
				const GranularCellGpu& c = cellsA_[granular_detail::grnCellIndex( x, y, cfg_.gridDimX )];
				const float h = std::max( 0.0f, c.granularDepthM );
				if ( h <= 0.02f ) {
					continue;
				}
				const GranularCellGpu& cL = cellsA_[granular_detail::grnCellIndex( x - 1u, y, cfg_.gridDimX )];
				const GranularCellGpu& cR = cellsA_[granular_detail::grnCellIndex( x + 1u, y, cfg_.gridDimX )];
				const GranularCellGpu& cD = cellsA_[granular_detail::grnCellIndex( x, y - 1u, cfg_.gridDimX )];
				const GranularCellGpu& cU = cellsA_[granular_detail::grnCellIndex( x, y + 1u, cfg_.gridDimX )];
				const float hL = cL.bedrockHeightM + cL.granularDepthM;
				const float hR = cR.bedrockHeightM + cR.granularDepthM;
				const float hD = cD.bedrockHeightM + cD.granularDepthM;
				const float hU = cU.bedrockHeightM + cU.granularDepthM;
				const float gx = ( hR - hL ) / ( 2.0f * cfg_.cellSizeM );
				const float gy = ( hU - hD ) / ( 2.0f * cfg_.cellSizeM );
				const float grad = std::sqrt( gx * gx + gy * gy );
				const float angleDeg = std::atan( grad ) * kGranularRadToDeg;
				t.maxSlopeAngleDeg = std::max( t.maxSlopeAngleDeg, angleDeg );
				const bool interiorSlope =
					( h >= minInteriorH && h <= maxInteriorH && cL.granularDepthM > 0.01f &&
					  cR.granularDepthM > 0.01f && cD.granularDepthM > 0.01f && cU.granularDepthM > 0.01f &&
					  grad > 0.15f );
				if ( interiorSlope ) {
					slopeAngleSumDeg += static_cast<double>( angleDeg );
					++slopeSampleCount;
				}
			}
		}

		for ( const GranularParticleGpu& pt : particles_ ) {
			if ( pt.active != 0u ) {
				t.totalParticleVolumeM3 += static_cast<double>( std::max( 0.0f, pt.volumeM3 ) );
				++t.activeParticleCount;
			}
		}
		t.totalConservedVolumeM3 = t.totalGranularVolumeM3 + t.totalParticleVolumeM3;
		if ( slopeSampleCount > 0u ) {
			t.meanActiveSlopeDeg = static_cast<float>( slopeAngleSumDeg / static_cast<double>( slopeSampleCount ) );
		}
		if ( t.maxSurfaceHeightM > 1.0e-3f && t.totalGranularVolumeM3 > 1.0e-5 ) {
			const double rEff =
				std::sqrt( ( 3.0 * t.totalGranularVolumeM3 ) /
						   ( static_cast<double>( kGranularPi ) * static_cast<double>( t.maxSurfaceHeightM ) ) );
			if ( rEff > 1.0e-4 ) {
				t.coneEquivalentAngleDeg =
					static_cast<float>( std::atan( static_cast<double>( t.maxSurfaceHeightM ) / rEff ) *
										static_cast<double>( kGranularRadToDeg ) );
			}
		}
		t.stampOverflowCount = stampOverflowCount_;
		t.ringOverwriteCount = ringOverwriteCount_;
		return t;
	}
};

// ============================================================================
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedGranularAndTerramechanicsMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "GranularAndTerramechanicsEngine: unable to open Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.metal" );
	return merged;
}

class GranularAndTerramechanicsGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pFluxes_ = nil;
	id<MTLComputePipelineState> pApplyFluxes_ = nil;
	id<MTLComputePipelineState> pApplyStamps_ = nil;

	id<MTLBuffer> bufCellsA_ = nil;
	id<MTLBuffer> bufCellsB_ = nil;
	id<MTLBuffer> bufFluxes_ = nil;
	id<MTLBuffer> bufStamps_ = nil;

	GranularAndTerramechanicsConfig cfg_{};
	uint64_t stampOverflowCount_ = 0ull;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error( std::string( "GranularAndTerramechanicsGpuEngine: missing Metal kernel " ) +
									  name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger maxTg = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		if ( maxTg >= 256u ) {
			return MTLSizeMake( 16u, 16u, 1u );
		}
		if ( maxTg >= 64u ) {
			return MTLSizeMake( 8u, 8u, 1u );
		}
		return MTLSizeMake( 8u, 4u, 1u );
	}

public:
	GranularAndTerramechanicsGpuEngine() noexcept = default;
	GranularAndTerramechanicsGpuEngine( const GranularAndTerramechanicsGpuEngine& ) = delete;
	GranularAndTerramechanicsGpuEngine& operator=( const GranularAndTerramechanicsGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const GranularAndTerramechanicsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument( "GranularAndTerramechanicsGpuEngine::init: nil Metal handle" );
		}
		gpu_ = dev;
		queue_ = q;
		pFluxes_ = makePipe( dev, lib, "granularComputeAvalancheFluxes" );
		pApplyFluxes_ = makePipe( dev, lib, "granularApplyAvalancheFluxes" );
		pApplyStamps_ = makePipe( dev, lib, "granularApplyRutAndStampDeposition" );

		const size_t nCells = static_cast<size_t>( cfg.gridDimX ) * static_cast<size_t>( cfg.gridDimY );
		const size_t nStamps = static_cast<size_t>( std::max( cfg.maxStampsPerStep, 1u ) );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufCellsA_ = [dev newBufferWithLength:nCells * sizeof( GranularCellGpu ) options:shrd];
		bufCellsB_ = [dev newBufferWithLength:nCells * sizeof( GranularCellGpu ) options:shrd];
		bufFluxes_ = [dev newBufferWithLength:nCells * sizeof( GranularFlux8Gpu ) options:shrd];
		bufStamps_ = [dev newBufferWithLength:nStamps * sizeof( GranularToolStampGpu ) options:shrd];

		if ( bufCellsA_ == nil || bufCellsB_ == nil || bufFluxes_ == nil || bufStamps_ == nil ) {
			shutdown();
			throw std::runtime_error( "GranularAndTerramechanicsGpuEngine::init: MTLBuffer allocation failed" );
		}
		bufCellsA_.label = @"OrraMetal.Granular.CellsA";
		bufCellsB_.label = @"OrraMetal.Granular.CellsB";
		bufFluxes_.label = @"OrraMetal.Granular.Fluxes";
		bufStamps_.label = @"OrraMetal.Granular.Stamps";
		stampOverflowCount_ = 0ull;
		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pFluxes_ = nil;
		pApplyFluxes_ = nil;
		pApplyStamps_ = nil;
		bufCellsA_ = nil;
		bufCellsB_ = nil;
		bufFluxes_ = nil;
		bufStamps_ = nil;
		stampOverflowCount_ = 0ull;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint64_t stampOverflowCount() const noexcept { return stampOverflowCount_; }
	void resetOverflowTelemetry() noexcept { stampOverflowCount_ = 0ull; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufCellsA_.length + bufCellsB_.length + bufFluxes_.length + bufStamps_.length );
	}

	[[nodiscard]] std::span<const GranularCellGpu> cellsView() const noexcept {
		if ( !initialized_ || bufCellsA_ == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.gridDimX ) * static_cast<size_t>( cfg_.gridDimY );
		return std::span<const GranularCellGpu>( static_cast<const GranularCellGpu*>( bufCellsA_.contents ), n );
	}

	void uploadCells( std::span<const GranularCellGpu> cells ) noexcept {
		if ( !initialized_ || cells.empty() ) {
			return;
		}
		const size_t n = std::min( cells.size(), static_cast<size_t>( cfg_.gridDimX ) * static_cast<size_t>( cfg_.gridDimY ) );
		std::memcpy( bufCellsA_.contents, cells.data(), n * sizeof( GranularCellGpu ) );
	}

	void uploadStamps( std::span<const GranularToolStampGpu> stamps ) noexcept {
		if ( !initialized_ || stamps.empty() ) {
			return;
		}
		const size_t cap = static_cast<size_t>( cfg_.maxStampsPerStep );
		if ( stamps.size() > cap ) {
			stampOverflowCount_ += static_cast<uint64_t>( stamps.size() - cap );
		}
		const size_t n = std::min( stamps.size(), cap );
		std::memcpy( bufStamps_.contents, stamps.data(), n * sizeof( GranularToolStampGpu ) );
	}

	// Non-blocking fused single-encoder GPU step (exact 32-multiple threadgroups + buffer barriers).
	bool encodeStepGpu( id<MTLCommandBuffer> cmd, GranularSimUniforms uniforms, bool runStamps,
						uint32_t avalancheSubsteps ) noexcept {
		if ( !initialized_ || cmd == nil ) {
			return false;
		}
		if ( uniforms.stampCount > cfg_.maxStampsPerStep ) {
			stampOverflowCount_ += static_cast<uint64_t>( uniforms.stampCount - cfg_.maxStampsPerStep );
			uniforms.stampCount = cfg_.maxStampsPerStep;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		auto dispatch2D = [&]( id<MTLComputePipelineState> pso ) {
			const MTLSize tg = makeThreadgroup2D( pso );
			const MTLSize groups = MTLSizeMake( ( static_cast<NSUInteger>( cfg_.gridDimX ) + tg.width - 1u ) / tg.width,
												( static_cast<NSUInteger>( cfg_.gridDimY ) + tg.height - 1u ) / tg.height,
												1u );
			[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
		};

		bool ranAny = false;
		if ( runStamps && uniforms.stampCount > 0u ) {
			[enc setComputePipelineState:pApplyStamps_];
			[enc setBuffer:bufCellsA_ offset:0 atIndex:0];
			[enc setBuffer:bufCellsB_ offset:0 atIndex:1];
			[enc setBuffer:bufStamps_ offset:0 atIndex:2];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:3];
			dispatch2D( pApplyStamps_ );
			id<MTLBuffer> tmpBuf = bufCellsA_;
			bufCellsA_ = bufCellsB_;
			bufCellsB_ = tmpBuf;
			ranAny = true;
		}
		for ( uint32_t s = 0u; s < avalancheSubsteps; ++s ) {
			if ( ranAny ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setComputePipelineState:pFluxes_];
			[enc setBuffer:bufCellsA_ offset:0 atIndex:0];
			[enc setBuffer:bufFluxes_ offset:0 atIndex:1];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:2];
			dispatch2D( pFluxes_ );

			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			[enc setComputePipelineState:pApplyFluxes_];
			[enc setBuffer:bufCellsA_ offset:0 atIndex:0];
			[enc setBuffer:bufFluxes_ offset:0 atIndex:1];
			[enc setBuffer:bufCellsB_ offset:0 atIndex:2];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:3];
			dispatch2D( pApplyFluxes_ );
			id<MTLBuffer> tmpBuf = bufCellsA_;
			bufCellsA_ = bufCellsB_;
			bufCellsB_ = tmpBuf;
			ranAny = true;
		}
		[enc endEncoding];
		return true;
	}

	double runStampsAndAvalancheGpu( GranularSimUniforms uniforms, bool runStamps, uint32_t avalancheSubsteps ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil || !encodeStepGpu( cmd, uniforms, runStamps, avalancheSubsteps ) ) {
			throw std::runtime_error( "GranularAndTerramechanicsGpuEngine: failed encoding GPU step" );
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "GranularAndTerramechanicsGpuEngine: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_HPP_INCLUDED
