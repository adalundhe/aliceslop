#pragma once
// Host C++20 Controller, Strict Config Schema, MaterialTraits Adapter & Memory Accounting
// for the GPU MLS-MPM Multi-Material Continuum Solver.

#include "Engine/Core/Config.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Frontier/MpmContinuum.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

struct MpmContinuumConfig {
	uint32_t gridDimX = 64u;
	uint32_t gridDimY = 64u;
	uint32_t gridDimZ = 64u;
	float gridDxM = 0.05f;
	float substepDtS = 0.001f;
	uint32_t substepsPerFrame = 4u;
	uint32_t maxParticles = 65536u;
	uint32_t maxColliders = 32u;
	uint32_t maxMaterials = 64u;
	float gravityMps2 = -9.80665f;
	uint32_t boundaryMarginCells = 2u;
	float boundaryFriction = 0.35f;
	float referenceDensityKgM3 = 1000.f;
	float particlesPerCellRef = 8.f;
	float picFlipBlend = 0.f;
	float velocityDamping = 0.9995f;
	float snowCriticalCompression = 0.025f;
	float snowCriticalStretch = 0.0075f;
	float snowHardening = 10.f;
	float granularFrictionDeg = 32.f;
	float granularCohesionStrain = 0.004f;
	float brittleSofteningRate = 2.5f;
	float liquidBulkModulusPa = 25000.f;
	float liquidTaitGamma = 7.f;
	float liquidViscosityPaS = 0.08f;
	float stylizeSplashGain = 1.f;
	float stylizeFractureGain = 1.f;

	[[nodiscard]] static engine::core::ConfigResult<MpmContinuumConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MpmContinuumConfig c{};
		c.gridDimX = r.requireUint( "grid_dim_x", 8u, 256u );
		c.gridDimY = r.requireUint( "grid_dim_y", 8u, 256u );
		c.gridDimZ = r.requireUint( "grid_dim_z", 8u, 256u );
		c.gridDxM = r.requireFloat( "grid_dx_m", 0.005f, 2.f );
		c.substepDtS = r.requireFloat( "substep_dt_s", 1.e-5f, 0.02f );
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 32u );
		c.maxParticles = r.requireUint( "max_particles", 64u, 2097152u );
		c.maxColliders = r.requireUint( "max_colliders", 1u, 256u );
		c.maxMaterials = r.requireUint( "max_materials", 1u, 256u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -50.f, 50.f );
		c.boundaryMarginCells = r.requireUint( "boundary_margin_cells", 1u, 8u );
		c.boundaryFriction = r.requireFloat( "boundary_friction", 0.f, 2.f );
		c.referenceDensityKgM3 = r.requireFloat( "reference_density_kg_m3", 50.f, 20000.f );
		c.particlesPerCellRef = r.requireFloat( "particles_per_cell_ref", 1.f, 64.f );
		c.picFlipBlend = r.requireFloat( "pic_flip_blend", 0.f, 1.f );
		c.velocityDamping = r.requireFloat( "velocity_damping", 0.9f, 1.f );
		c.snowCriticalCompression = r.requireFloat( "snow_critical_compression", 0.001f, 0.5f );
		c.snowCriticalStretch = r.requireFloat( "snow_critical_stretch", 0.0005f, 0.5f );
		c.snowHardening = r.requireFloat( "snow_hardening", 0.f, 30.f );
		c.granularFrictionDeg = r.requireFloat( "granular_friction_deg", 1.f, 65.f );
		c.granularCohesionStrain = r.requireFloat( "granular_cohesion_strain", 0.f, 0.1f );
		c.brittleSofteningRate = r.requireFloat( "brittle_softening_rate", 0.05f, 50.f );
		c.liquidBulkModulusPa = r.requireFloat( "liquid_bulk_modulus_pa", 500.f, 2.5e9f );
		c.liquidTaitGamma = r.requireFloat( "liquid_tait_gamma", 1.f, 7.f );
		c.liquidViscosityPaS = r.requireFloat( "liquid_viscosity_pa_s", 0.f, 100.f );
		c.stylizeSplashGain = r.requireFloat( "stylize_splash_gain", 0.1f, 5.f );
		c.stylizeFractureGain = r.requireFloat( "stylize_fracture_gain", 0.1f, 5.f );
		if ( r.ok() &&
			 ( 2u * c.boundaryMarginCells + 1u >= c.gridDimX || 2u * c.boundaryMarginCells + 1u >= c.gridDimY ||
			   2u * c.boundaryMarginCells + 1u >= c.gridDimZ ) )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "boundary_margin_cells",
					"2 * boundary_margin_cells + 1 must be < grid_dim_{x,y,z}" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<MpmContinuumConfig>( std::move( st ).error() );
		return engine::core::configOk<MpmContinuumConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MpmContinuumConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MpmContinuumConfig>( "Physics/Frontier/MpmContinuum" );
	}
};

struct MpmMemoryFootprint {
	size_t particleBytes = 0u;
	size_t gridBytes = 0u;
	size_t colliderAndMaterialBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t bytesPerParticle = 48u;
	size_t bytesPerGridNode = 16u;
};

[[nodiscard]] inline MpmMemoryFootprint computeMpmMemoryFootprint( const MpmContinuumConfig& cfg ) noexcept {
	MpmMemoryFootprint m{};
	m.bytesPerParticle = 3u * sizeof( MpmUint4 ); // 48 bytes/particle!
	// 16 bytes/node in pure MLS-MPM/APIC (picFlipBlend == 0); 32 bytes/node when FLIP delta half is active.
	m.bytesPerGridNode = ( cfg.picFlipBlend > 1.e-6f ) ? ( 2u * sizeof( MpmInt4 ) ) : sizeof( MpmInt4 );
	m.particleBytes = size_t( cfg.maxParticles ) * m.bytesPerParticle;
	m.gridBytes = size_t( cfg.gridDimX ) * size_t( cfg.gridDimY ) * size_t( cfg.gridDimZ ) * m.bytesPerGridNode;
	m.colliderAndMaterialBytes =
		size_t( cfg.maxMaterials ) * sizeof( MpmMaterialGpu ) +
		size_t( cfg.maxColliders ) * ( sizeof( MpmColliderGpu ) + sizeof( MpmColliderFeedbackGpu ) ) +
		sizeof( MpmGridParams );
	m.totalGpuBytes = m.particleBytes + m.gridBytes + m.colliderAndMaterialBytes;
	return m;
}

// Compute Drucker-Prager yield cone alpha_DP = sqrt(2/3) * 2*sin(phi) / (3 - sin(phi)).
[[nodiscard]] inline float druckerPragerAlpha( float frictionAngleDeg ) noexcept {
	const float phiRad = std::clamp( frictionAngleDeg, 1.f, 70.f ) * 0.0174532925f;
	const float s = std::sin( phiRad );
	return std::sqrt( 2.f / 3.f ) * ( 2.f * s ) / std::max( 0.5f, 3.f - s );
}

// Convert Orra's real MaterialTraits (BulkTrait + MechanicalTrait + optional PorousTrait) into
// an MpmMaterialGpu entry, capping explicit CFL elastic wave speed safely for the chosen grid & dt!
[[nodiscard]] inline MpmMaterialGpu
makeMpmMaterialFromTraits( const engine::materials::BulkTrait& bulk,
						   const engine::materials::MechanicalTrait& mech, MpmConstitutiveModel model,
						   const MpmContinuumConfig& cfg, float wetness01 = 0.f,
						   bool granularDruckerPrager = false, float maxExplicitYoungsPa = 0.f ) noexcept {
	// Derive CFL-safe upper bound on explicit Young's modulus: c_p = sqrt(E/rho) <= 0.32 * dx / dt.
	const float rho = std::max( 50.f, bulk.densityKgM3 );
	const float cflSpeed = 0.32f * cfg.gridDxM / std::max( 1.e-5f, cfg.substepDtS );
	const float cflMaxE = rho * cflSpeed * cflSpeed;
	const float capE = maxExplicitYoungsPa > 0.f ? std::min( maxExplicitYoungsPa, cflMaxE ) : cflMaxE;

	// Wetness softens cohesive soils/clays slightly while adding pore-water bulk mass.
	const float w01 = std::clamp( wetness01, 0.f, 1.f );
	const float loE = std::min( 500.f, capE );
	const float E = std::clamp( mech.youngsModulusPa * ( 1.f - 0.30f * w01 ), loE, capE );
	const float nu = std::clamp( mech.poissonRatio, 0.05f, 0.45f );
	const float mu = E / ( 2.f * ( 1.f + nu ) );
	const float lam = ( E * nu ) / ( ( 1.f + nu ) * ( 1.f - 2.f * nu ) );

	MpmMaterialGpu out{};
	out.densityKgM3 = rho;
	out.lameMuPa = mu;
	out.lameLambdaPa = lam;
	out.yieldStressPa = std::max( 100.f, std::min( mech.yieldStressPa, E * 0.35f ) );
	out.viscosityPaS = ( model == MpmModelLiquid ) ? cfg.liquidViscosityPaS : 0.f;
	out.wetness01 = w01;
	out.frictionCoeff = mech.dryFriction * ( 1.f - w01 ) + mech.wetFriction * w01;
	out.restitution = std::clamp( mech.restitution, 0.f, 0.9f );
	out.constitutiveModel = static_cast<uint32_t>( model );
	out.subModeFlags = granularDruckerPrager ? 1u : 0u;
	out.damageThresholdStrain = 0.01f;

	if ( model == MpmModelSnowGranular ) {
		if ( !granularDruckerPrager ) {
			out.critCompression = cfg.snowCriticalCompression;
			out.critStretch = cfg.snowCriticalStretch;
			out.hardeningOrFriction = cfg.snowHardening;
			out.cohesionOrSoftening = 0.f;
		} else {
			out.critCompression = w01 > 0.05f ? ( cfg.snowCriticalCompression * ( 0.5f + 0.5f * w01 ) ) : 0.f;
			out.critStretch = 0.f;
			out.hardeningOrFriction = druckerPragerAlpha( cfg.granularFrictionDeg );
			out.cohesionOrSoftening = cfg.granularCohesionStrain;
		}
	} else if ( model == MpmModelBrittle ) {
		out.cohesionOrSoftening = cfg.brittleSofteningRate;
	} else if ( model == MpmModelLiquid ) {
		out.critCompression = std::min( cfg.liquidBulkModulusPa, cflMaxE * 0.45f );
		out.critStretch = cfg.liquidTaitGamma;
	}
	return out;
}

// Convenience builder pulling traits directly from Orra's MaterialLibrary by stock ID.
[[nodiscard]] inline MpmMaterialGpu makeMpmMaterialFromStock( const engine::materials::MaterialLibrary& lib,
															  uint32_t stockId, MpmConstitutiveModel model,
															  const MpmContinuumConfig& cfg,
															  float wetness01 = 0.f,
															  bool granularDruckerPrager = false ) {
	const engine::materials::MaterialId mid = lib.findByFabricStockId( stockId );
	const auto* b = ( mid != engine::materials::InvalidMaterialId ) ? lib.bulk( mid ) : nullptr;
	const auto* m = ( mid != engine::materials::InvalidMaterialId ) ? lib.mechanical( mid ) : nullptr;
	if ( !b || !m )
		throw std::invalid_argument( "Missing stock material traits for MPM" );
	return makeMpmMaterialFromTraits( *b, *m, model, cfg, wetness01, granularDruckerPrager );
}

// Build MpmGridParams with scale-invariant associative fixed-point quantization factors.
[[nodiscard]] inline MpmGridParams makeMpmGridParams( const MpmContinuumConfig& cfg, MpmVec3 originM,
													  uint32_t activeParticles, uint32_t activeColliders,
													  uint32_t activeMaterials, uint32_t stepIndex = 0u ) {
	if ( activeParticles > 0u && activeMaterials == 0u )
		throw std::invalid_argument( "MPM requires at least one material when particles are active" );
	MpmGridParams g{};
	g.dimX = cfg.gridDimX;
	g.dimY = cfg.gridDimY;
	g.dimZ = cfg.gridDimZ;
	g.particleCount = activeParticles;
	g.colliderCount = activeColliders;
	g.materialCount = activeMaterials;
	g.boundaryMargin = cfg.boundaryMarginCells;
	g.stepIndex = stepIndex;
	g.originX = originM.x;
	g.originY = originM.y;
	g.originZ = originM.z;
	g.dxM = cfg.gridDxM;
	g.invDxM = 1.f / cfg.gridDxM;
	g.extentX = float( cfg.gridDimX ) * cfg.gridDxM;
	g.extentY = float( cfg.gridDimY ) * cfg.gridDxM;
	g.extentZ = float( cfg.gridDimZ ) * cfg.gridDxM;
	g.invExtentX = 1.f / g.extentX;
	g.invExtentY = 1.f / g.extentY;
	g.invExtentZ = 1.f / g.extentZ;
	g.dtS = cfg.substepDtS;
	g.gravityX = 0.f;
	g.gravityY = 0.f;
	g.gravityZ = cfg.gravityMps2;
	const float cellVol = cfg.gridDxM * cfg.gridDxM * cfg.gridDxM;
	g.particleVol0 = cellVol / std::max( 1.f, cfg.particlesPerCellRef );
	const float refMass = std::max( 1.e-7f, cfg.referenceDensityKgM3 * g.particleVol0 );
	// Scale-invariant associative int32 fixed point: 1 ref particle = 65536 mass units, 4096 mom units/(m/s).
	g.massFixedScale = 65536.f / refMass;
	g.invMassFixedScale = 1.f / g.massFixedScale;
	g.momFixedScale = 4096.f / refMass;
	g.invMomFixedScale = 1.f / g.momFixedScale;
	g.boundaryFriction = cfg.boundaryFriction;
	g.velocityDamping = cfg.velocityDamping;
	g.stylizeSplashGain = cfg.stylizeSplashGain;
	g.stylizeFractureGain = cfg.stylizeFractureGain;
	g.picFlipBlend = std::clamp( cfg.picFlipBlend, 0.f, 1.f );
	g.pad0 = 0.f;
	g.pad1 = 0.f;
	g.pad2 = 0.f;
	return g;
}

[[nodiscard]] inline MpmColliderGpu makeSphereCollider( MpmVec3 centerM, float radiusM, MpmVec3 velMps,
														float friction = 0.45f, float restitution = 0.05f,
														bool sticky = false ) noexcept {
	MpmColliderGpu c{};
	c.p0AndRadiusM = MpmVec4{ centerM.x, centerM.y, centerM.z, radiusM };
	c.p1AndType = MpmVec4{ 0.f, 0.f, 0.f, detail::bitsToF32( MpmColliderSphere ) };
	c.velAndFric = MpmVec4{ velMps.x, velMps.y, velMps.z, friction };
	c.extra = MpmVec4{ restitution, 0.f, 1.f, sticky ? 1.f : 0.f };
	return c;
}

[[nodiscard]] inline MpmColliderGpu makeCapsuleCollider( MpmVec3 p0M, MpmVec3 p1M, float radiusM,
														 MpmVec3 velMps, float friction = 0.55f,
														 float restitution = 0.05f,
														 bool sticky = false ) noexcept {
	MpmColliderGpu c{};
	c.p0AndRadiusM = MpmVec4{ p0M.x, p0M.y, p0M.z, radiusM };
	c.p1AndType = MpmVec4{ p1M.x, p1M.y, p1M.z, detail::bitsToF32( MpmColliderCapsule ) };
	c.velAndFric = MpmVec4{ velMps.x, velMps.y, velMps.z, friction };
	c.extra = MpmVec4{ restitution, 0.f, 1.f, sticky ? 1.f : 0.f };
	return c;
}

[[nodiscard]] inline MpmVec3 reactionImpulseNs( const MpmColliderFeedbackGpu& fb ) noexcept {
	return MpmVec3{ float( fb.impulseMicroNsX ) * 1.e-6f, float( fb.impulseMicroNsY ) * 1.e-6f,
					float( fb.impulseMicroNsZ ) * 1.e-6f };
}

// Host-side SoA particle staging container (48 B/particle) for zero-overhead GPU upload/readback.
class MpmParticleBatch {
public:
	std::vector<MpmUint4> stream0{};
	std::vector<MpmUint4> stream1{};
	std::vector<MpmUint4> stream2{};

	void reserve( size_t cap ) {
		stream0.reserve( cap );
		stream1.reserve( cap );
		stream2.reserve( cap );
	}

	void resize( size_t count ) {
		stream0.resize( count );
		stream1.resize( count );
		stream2.resize( count );
	}

	void clear() noexcept {
		stream0.clear();
		stream1.clear();
		stream2.clear();
	}

	[[nodiscard]] size_t size() const noexcept { return stream0.size(); }
	[[nodiscard]] size_t byteSize() const noexcept { return stream0.size() * 3u * sizeof( MpmUint4 ); }

	void pushParticle( const MpmParticleUnpacked& p, const MpmGridParams& g ) {
		MpmUint4 s0{}, s1{}, s2{};
		detail::packParticle48( p, g, s0, s1, s2 );
		stream0.push_back( s0 );
		stream1.push_back( s1 );
		stream2.push_back( s2 );
	}

	[[nodiscard]] MpmParticleUnpacked unpack( size_t i, const MpmGridParams& g ) const noexcept {
		return detail::unpackParticle48( stream0[i], stream1[i], stream2[i], g );
	}

	// Fill a rectangular 3D block with jittered lattice particles (for snowdrifts, mud, blocks, liquid pools).
	void addBlock( MpmVec3 minM, MpmVec3 maxM, float spacingM, uint32_t materialId, MpmVec3 initialVelMps,
				   const MpmGridParams& g, uint32_t extraFlags = 0u, float initialJpOrDamage = 1.f ) {
		const float step = std::max( 0.004f, spacingM );
		const uint32_t flags = MpmParticleActive | extraFlags;
		for ( float z = minM.z + 0.5f * step; z < maxM.z; z += step ) {
			for ( float y = minM.y + 0.5f * step; y < maxM.y; y += step ) {
				for ( float x = minM.x + 0.5f * step; x < maxM.x; x += step ) {
					MpmParticleUnpacked p{};
					p.pos = MpmVec3{ x, y, z };
					p.vel = initialVelMps;
					p.F = detail::mpmIdentity();
					p.C = detail::mpmZero();
					p.jpOrDamage = initialJpOrDamage;
					p.materialId = materialId;
					p.flags = flags;
					pushParticle( p, g );
				}
			}
		}
	}
};

} // namespace engine::physics::frontier
