#pragma once
// Host C++20 Controller, Strict Config Schema, Multiplicative Elastoplastic FEM Solver,
// Real-Time Swept-Blade Topological Slicer (Cloth 1->3 Tris & Solid 1->4/6 Positive-Volume Tets),
// and Optional Metal 3.1 GPU Runner for HyperelasticFemAndDynamicSlicing.

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.h"

#ifdef __OBJC__
#import <Metal/Metal.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

// ============================================================================
// Strict Engine Config Schema
// ============================================================================
struct HyperelasticFemAndDynamicSlicingConfig {
	bool enabled = true;
	uint32_t maxNodes = 16384u;
	uint32_t maxTets = 32768u;
	uint32_t maxTriangles = 32768u;
	uint32_t maxMaterials = 64u;
	float substepDtS = 0.0005f;
	uint32_t substepsPerFrame = 4u;
	float gravityMps2 = -9.80665f;
	float globalDamping = 0.9985f;
	bool enablePlasticity = true;
	bool enableFloor = true;
	float floorZM = 0.0f;
	float floorFriction = 0.35f;
	float floorRestitution = 0.2f;
	float maxFiberExpArg = 20.0f;
	float bladePlaneEpsilonM = 1.0e-5f;
	float bladeQuadMarginM = 1.0e-3f;
	float sliceSeparationImpulseMps = 0.45f;
	float minTetVolumeM3 = 1.0e-11f;

	[[nodiscard]] static engine::core::ConfigResult<HyperelasticFemAndDynamicSlicingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		HyperelasticFemAndDynamicSlicingConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxNodes = r.requireUint( "max_nodes", 8u, 1048576u );
		c.maxTets = r.requireUint( "max_tets", 4u, 2097152u );
		c.maxTriangles = r.requireUint( "max_triangles", 4u, 2097152u );
		c.maxMaterials = r.requireUint( "max_materials", 1u, 1024u );
		c.substepDtS = r.requireFloat( "substep_dt_s", 1.0e-6f, 0.05f );
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 64u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -100.0f, 100.0f );
		c.globalDamping = r.requireFloat( "global_damping", 0.5f, 1.0f );
		c.enablePlasticity = r.requireBool( "enable_plasticity" );
		c.enableFloor = r.requireBool( "enable_floor" );
		c.floorZM = r.requireFloat( "floor_z_m", -1000.0f, 1000.0f );
		c.floorFriction = r.requireFloat( "floor_friction", 0.0f, 1.0f );
		c.floorRestitution = r.requireFloat( "floor_restitution", 0.0f, 1.0f );
		c.maxFiberExpArg = r.requireFloat( "max_fiber_exp_arg", 1.0f, 60.0f );
		c.bladePlaneEpsilonM = r.requireFloat( "blade_plane_epsilon_m", 1.0e-7f, 1.0e-2f );
		c.bladeQuadMarginM = r.requireFloat( "blade_quad_margin_m", 0.0f, 0.5f );
		c.sliceSeparationImpulseMps = r.requireFloat( "slice_separation_impulse_mps", 0.0f, 50.0f );
		c.minTetVolumeM3 = r.requireFloat( "min_tet_volume_m3", 1.0e-14f, 1.0e-3f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HyperelasticFemAndDynamicSlicingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HyperelasticFemAndDynamicSlicingConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HyperelasticFemAndDynamicSlicingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HyperelasticFemAndDynamicSlicingConfig>(
			"Physics/FrontierNext/HyperelasticFemAndDynamicSlicing" );
	}
};

// ============================================================================
// Material Builders & 3x3 Geometry Utilities
// ============================================================================
[[nodiscard]] inline FemMaterialGpu makeStableNeoHookeanMaterial(
	float densityKgM3, float youngsModulusPa, float poissonRatio, float fiberK1Pa = 0.0f, float fiberK2 = 0.0f,
	float maxFiberExpArg = 20.0f ) noexcept {
	const float nu = std::clamp( poissonRatio, 0.01f, 0.49f );
	const float E = std::max( 1.0f, youngsModulusPa );
	FemMaterialGpu m{};
	m.densityKgM3 = std::max( 1.0f, densityKgM3 );
	m.lameMuPa = E / ( 2.0f * ( 1.0f + nu ) );
	m.lameLambdaPa = ( E * nu ) / ( ( 1.0f + nu ) * ( 1.0f - 2.0f * nu ) );
	m.fiberK1Pa = std::max( 0.0f, fiberK1Pa );
	m.fiberK2 = std::max( 0.0f, fiberK2 );
	m.fiberK1BPa = 0.0f;
	m.fiberK2B = 0.0f;
	m.yieldStressPa = 1.0e12f;
	m.hardeningModulusPa = 0.0f;
	m.druckerPragerAlpha = 0.0f;
	m.minCohesionPa = 0.0f;
	m.rayleighDamping = 1.0f;
	m.plasticityModel = FemPlasticityNone;
	m.flags = ( m.fiberK1Pa > 0.0f ) ? FemMaterialFlagAnisotropicPrimary : FemMaterialFlagNone;
	m.maxFiberExpArg = std::max( 1.0f, maxFiberExpArg );
	m.pad0 = 0.0f;
	return m;
}

[[nodiscard]] inline FemMaterialGpu makeVonMisesElastoplasticMaterial(
	float densityKgM3, float youngsModulusPa, float poissonRatio, float yieldStressPa,
	float hardeningModulusPa = 0.0f ) noexcept {
	FemMaterialGpu m = makeStableNeoHookeanMaterial( densityKgM3, youngsModulusPa, poissonRatio );
	m.yieldStressPa = std::max( 1.0f, yieldStressPa );
	m.hardeningModulusPa = hardeningModulusPa;
	m.minCohesionPa = std::max( 1.0f, 0.05f * m.yieldStressPa );
	m.plasticityModel = FemPlasticityVonMises;
	return m;
}

[[nodiscard]] inline float computeDruckerPragerBeta( float frictionAngleDeg ) noexcept {
	const float phi = std::clamp( frictionAngleDeg, 0.0f, 65.0f ) * 0.017453292519943295f;
	const float s = std::sin( phi );
	// beta_DP = sqrt(6) * alpha_DP = sqrt(6) * sqrt(2/3) * 2*sin(phi) / (3 - sin(phi)) = 4*sin(phi)/(3 - sin(phi))
	return ( 4.0f * s ) / std::max( 0.5f, 3.0f - s );
}

[[nodiscard]] inline FemMaterialGpu makeDruckerPragerMaterial(
	float densityKgM3, float youngsModulusPa, float poissonRatio, float cohesionStressPa,
	float frictionAngleDeg, float hardeningOrSofteningPa = 0.0f, float minCohesionPa = 100.0f ) noexcept {
	FemMaterialGpu m = makeStableNeoHookeanMaterial( densityKgM3, youngsModulusPa, poissonRatio );
	m.yieldStressPa = std::max( 1.0f, cohesionStressPa );
	m.hardeningModulusPa = hardeningOrSofteningPa;
	m.druckerPragerAlpha = computeDruckerPragerBeta( frictionAngleDeg );
	m.minCohesionPa = std::max( 1.0f, minCohesionPa );
	m.plasticityModel = FemPlasticityDruckerPrager;
	return m;
}

[[nodiscard]] inline FemTetPlasticStateGpu makeIdentityPlasticState() noexcept {
	FemTetPlasticStateGpu st{};
	st.fpInvCol0Alpha = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );
	st.fpInvCol1Jp = simd_make_float4( 0.0f, 1.0f, 0.0f, 1.0f );
	st.fpInvCol2Pad = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
	return st;
}

[[nodiscard]] inline float signedTetVolume( simd_float3 a, simd_float3 b, simd_float3 c, simd_float3 d ) noexcept {
	return simd_dot( simd_cross( b - a, c - a ), d - a ) * ( 1.0f / 6.0f );
}

[[nodiscard]] inline bool invertFemMat3( const FemMat3& m, FemMat3& outInv, float& outDet ) noexcept {
	const FemMat3 cof = fem_detail::matCofactor( m );
	outDet = fem_detail::fDot( m.c0, cof.c0 );
	if ( std::fabs( outDet ) <= 1.0e-15f ) {
		outInv = fem_detail::matIdentity();
		return false;
	}
	const float invDet = 1.0f / outDet;
	outInv = fem_detail::matScale( fem_detail::matTranspose( cof ), invDet );
	return true;
}

[[nodiscard]] inline simd_float3 safeUnitFemVec3( simd_float3 v, simd_float3 fallback ) noexcept {
	const float lenSq = simd_dot( v, v );
	if ( lenSq <= 1.0e-12f ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline bool buildFemTetTopology( uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3,
											   std::span<const simd_float3> restPositions, uint32_t materialId,
											   simd_float3 fiberDirA, simd_float3 fiberDirB,
											   float minVolumeM3, FemTetTopologyGpu& outTet ) noexcept {
	if ( i0 >= restPositions.size() || i1 >= restPositions.size() || i2 >= restPositions.size() ||
		 i3 >= restPositions.size() ) {
		return false;
	}
	float vol = signedTetVolume( restPositions[i0], restPositions[i1], restPositions[i2], restPositions[i3] );
	if ( vol < 0.0f ) {
		std::swap( i2, i3 );
		vol = -vol;
	}
	if ( vol < minVolumeM3 ) {
		return false;
	}
	FemMat3 Dm{};
	Dm.c0 = restPositions[i1] - restPositions[i0];
	Dm.c1 = restPositions[i2] - restPositions[i0];
	Dm.c2 = restPositions[i3] - restPositions[i0];
	FemMat3 DmInv{};
	float det = 0.0f;
	if ( !invertFemMat3( Dm, DmInv, det ) || det <= 0.0f ) {
		return false;
	}

	const simd_float3 uA =
		( simd_dot( fiberDirA, fiberDirA ) > 1.0e-8f ) ? safeUnitFemVec3( fiberDirA, simd_make_float3( 1.0f, 0.0f, 0.0f ) )
													   : simd_make_float3( 0.0f, 0.0f, 0.0f );
	const simd_float3 uB =
		( simd_dot( fiberDirB, fiberDirB ) > 1.0e-8f ) ? safeUnitFemVec3( fiberDirB, simd_make_float3( 0.0f, 1.0f, 0.0f ) )
													   : simd_make_float3( 0.0f, 0.0f, 0.0f );

	outTet.verts = simd_make_uint4( i0, i1, i2, i3 );
	outTet.dmInvCol0Vol = simd_make_float4( DmInv.c0.x, DmInv.c0.y, DmInv.c0.z, vol );
	outTet.dmInvCol1Pad = simd_make_float4( DmInv.c1.x, DmInv.c1.y, DmInv.c1.z, 0.0f );
	outTet.dmInvCol2Pad = simd_make_float4( DmInv.c2.x, DmInv.c2.y, DmInv.c2.z, 0.0f );
	outTet.fiberDirAPad = simd_make_float4( uA.x, uA.y, uA.z, 0.0f );
	outTet.fiberDirBPad = simd_make_float4( uB.x, uB.y, uB.z, 0.0f );
	outTet.materialId = materialId;
	outTet.active = 1u;
	outTet.pad0 = 0u;
	outTet.pad1 = 0u;
	return true;
}

// ============================================================================
// HyperelasticFemSolver — Pre-Allocated Zero-Steady-State-Alloc CPU Reference
// ============================================================================
class HyperelasticFemSolver {
	HyperelasticFemAndDynamicSlicingConfig cfg_{};
	bool initialized_ = false;
	uint32_t stepIndex_ = 0u;

	std::vector<FemMaterialGpu> materials_{};
	std::vector<FemNodeGpu> nodes_{};
	std::vector<simd_float3> restPositions_{};
	std::vector<FemTetTopologyGpu> tets_{};
	std::vector<FemTetPlasticStateGpu> plasticStates_{};
	std::vector<FemTetForceOutputGpu> tetForces_{};

	// Pre-allocated CSR node->incident-tet adjacency for lock-free deterministic force gather.
	std::vector<uint32_t> incidentOffsets_{};
	std::vector<FemNodeIncidentEntryGpu> incidentEntries_{};
	std::vector<uint32_t> scratchCounts_{};

public:
	HyperelasticFemSolver() = default;

	void initialize( const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
		cfg_ = cfg;
		stepIndex_ = 0u;
		materials_.clear();
		nodes_.clear();
		restPositions_.clear();
		tets_.clear();
		plasticStates_.clear();
		tetForces_.clear();
		incidentOffsets_.clear();
		incidentEntries_.clear();
		scratchCounts_.clear();

		if ( !cfg_.enabled ) {
			initialized_ = true;
			return;
		}
		materials_.reserve( cfg_.maxMaterials );
		nodes_.reserve( cfg_.maxNodes );
		restPositions_.reserve( cfg_.maxNodes );
		tets_.reserve( cfg_.maxTets );
		plasticStates_.reserve( cfg_.maxTets );
		tetForces_.reserve( cfg_.maxTets );
		incidentOffsets_.reserve( static_cast<size_t>( cfg_.maxNodes ) + 1u );
		incidentEntries_.reserve( static_cast<size_t>( cfg_.maxTets ) * 4u );
		scratchCounts_.reserve( cfg_.maxNodes );
		initialized_ = true;
	}

	void clearMesh() noexcept {
		nodes_.clear();
		restPositions_.clear();
		tets_.clear();
		plasticStates_.clear();
		tetForces_.clear();
		incidentOffsets_.clear();
		incidentEntries_.clear();
		stepIndex_ = 0u;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const HyperelasticFemAndDynamicSlicingConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] uint32_t addMaterial( const FemMaterialGpu& mat ) {
		if ( !cfg_.enabled || materials_.size() >= cfg_.maxMaterials ) {
			return UINT32_MAX;
		}
		const uint32_t id = static_cast<uint32_t>( materials_.size() );
		materials_.push_back( mat );
		return id;
	}

	[[nodiscard]] uint32_t addNode( simd_float3 restPos, simd_float3 initPos, float massKg,
									simd_float3 initVel = { 0.0f, 0.0f, 0.0f }, float localDamping = 1.0f ) {
		if ( !cfg_.enabled || nodes_.size() >= cfg_.maxNodes ) {
			return UINT32_MAX;
		}
		const uint32_t id = static_cast<uint32_t>( nodes_.size() );
		FemNodeGpu n{};
		const float invMass = ( massKg > 0.0f ) ? ( 1.0f / massKg ) : 0.0f;
		n.posInvMass = simd_make_float4( initPos.x, initPos.y, initPos.z, invMass );
		n.velDamp = simd_make_float4( initVel.x, initVel.y, initVel.z, std::clamp( localDamping, 0.0f, 1.0f ) );
		n.extForcePad = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		nodes_.push_back( n );
		restPositions_.push_back( restPos );
		return id;
	}

	[[nodiscard]] uint32_t addTet( uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3, uint32_t materialId,
								   simd_float3 fiberDirA = { 1.0f, 0.0f, 0.0f },
								   simd_float3 fiberDirB = { 0.0f, 0.0f, 0.0f } ) {
		if ( !cfg_.enabled || tets_.size() >= cfg_.maxTets ) {
			return UINT32_MAX;
		}
		FemTetTopologyGpu tet{};
		if ( !buildFemTetTopology( i0, i1, i2, i3, restPositions_, materialId, fiberDirA, fiberDirB,
								   cfg_.minTetVolumeM3, tet ) ) {
			return UINT32_MAX;
		}
		const uint32_t id = static_cast<uint32_t>( tets_.size() );
		tets_.push_back( tet );
		plasticStates_.push_back( makeIdentityPlasticState() );
		tetForces_.push_back( FemTetForceOutputGpu{} );
		return id;
	}

	// Builds a parity-alternating 5-tet-per-hex bar (zero T-junctions, strictly positive rest volumes).
	[[nodiscard]] bool buildTetrahedralBar( uint32_t nx, uint32_t ny, uint32_t nz, simd_float3 minCorner,
											simd_float3 maxCorner, uint32_t materialId,
											simd_float3 fiberDir = { 1.0f, 0.0f, 0.0f } ) {
		if ( !cfg_.enabled || nx == 0u || ny == 0u || nz == 0u || materialId >= materials_.size() ) {
			return false;
		}
		const uint32_t vx = nx + 1u;
		const uint32_t vy = ny + 1u;
		const uint32_t vz = nz + 1u;
		const size_t neededNodes = static_cast<size_t>( vx ) * vy * vz;
		const size_t neededTets = static_cast<size_t>( nx ) * ny * nz * 5u;
		if ( neededNodes > cfg_.maxNodes || neededTets > cfg_.maxTets ) {
			return false;
		}
		clearMesh();

		const simd_float3 extent = maxCorner - minCorner;
		for ( uint32_t iz = 0u; iz <= nz; ++iz ) {
			const float fz = static_cast<float>( iz ) / static_cast<float>( nz );
			for ( uint32_t iy = 0u; iy <= ny; ++iy ) {
				const float fy = static_cast<float>( iy ) / static_cast<float>( ny );
				for ( uint32_t ix = 0u; ix <= nx; ++ix ) {
					const float fx = static_cast<float>( ix ) / static_cast<float>( nx );
					const simd_float3 p = minCorner + simd_make_float3( extent.x * fx, extent.y * fy, extent.z * fz );
					(void)addNode( p, p, 1.0f );
				}
			}
		}

		auto nodeId = [&]( uint32_t ix, uint32_t iy, uint32_t iz ) -> uint32_t {
			return ( iz * vy + iy ) * vx + ix;
		};

		for ( uint32_t iz = 0u; iz < nz; ++iz ) {
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const uint32_t c000 = nodeId( ix, iy, iz );
					const uint32_t c100 = nodeId( ix + 1u, iy, iz );
					const uint32_t c010 = nodeId( ix, iy + 1u, iz );
					const uint32_t c110 = nodeId( ix + 1u, iy + 1u, iz );
					const uint32_t c001 = nodeId( ix, iy, iz + 1u );
					const uint32_t c101 = nodeId( ix + 1u, iy, iz + 1u );
					const uint32_t c011 = nodeId( ix, iy + 1u, iz + 1u );
					const uint32_t c111 = nodeId( ix + 1u, iy + 1u, iz + 1u );

					if ( ( ( ix + iy + iz ) & 1u ) == 0u ) {
						(void)addTet( c000, c110, c101, c011, materialId, fiberDir );
						(void)addTet( c100, c000, c110, c101, materialId, fiberDir );
						(void)addTet( c010, c000, c011, c110, materialId, fiberDir );
						(void)addTet( c001, c000, c101, c011, materialId, fiberDir );
						(void)addTet( c111, c110, c011, c101, materialId, fiberDir );
					} else {
						(void)addTet( c100, c010, c001, c111, materialId, fiberDir );
						(void)addTet( c000, c100, c010, c001, materialId, fiberDir );
						(void)addTet( c110, c100, c111, c010, materialId, fiberDir );
						(void)addTet( c101, c100, c001, c111, materialId, fiberDir );
						(void)addTet( c011, c010, c111, c001, materialId, fiberDir );
					}
				}
			}
		}

		recomputeLumpedNodeMasses();
		rebuildAdjacency();
		return true;
	}

	void recomputeLumpedNodeMasses() noexcept {
		if ( nodes_.empty() ) {
			return;
		}
		// Accumulate 1/4 of each tet's rest mass onto its 4 corners (preserving pinned invMass == 0).
		scratchCounts_.assign( nodes_.size(), 0u );
		for ( size_t i = 0u; i < nodes_.size(); ++i ) {
			if ( nodes_[i].posInvMass.w > 0.0f ) {
				nodes_[i].posInvMass.w = 0.0f;
				scratchCounts_[i] = 1u; // free node marker
			}
		}
		for ( const FemTetTopologyGpu& tet : tets_ ) {
			if ( tet.active == 0u ) {
				continue;
			}
			const uint32_t matIdx = ( tet.materialId < materials_.size() ) ? tet.materialId : 0u;
			const float rho = materials_.empty() ? 1000.0f : materials_[matIdx].densityKgM3;
			const float quarterMass = 0.25f * rho * tet.dmInvCol0Vol.w;
			const std::array<uint32_t, 4> vs = { tet.verts.x, tet.verts.y, tet.verts.z, tet.verts.w };
			for ( uint32_t v : vs ) {
				if ( v < nodes_.size() && scratchCounts_[v] != 0u ) {
					nodes_[v].posInvMass.w += quarterMass;
				}
			}
		}
		for ( size_t i = 0u; i < nodes_.size(); ++i ) {
			if ( scratchCounts_[i] != 0u ) {
				const float m = nodes_[i].posInvMass.w;
				nodes_[i].posInvMass.w = ( m > 1.0e-12f ) ? ( 1.0f / m ) : 0.0f;
			}
		}
	}

	void rebuildAdjacency() noexcept {
		const size_t nNodes = nodes_.size();
		const size_t nTets = tets_.size();
		incidentOffsets_.assign( nNodes + 1u, 0u );
		scratchCounts_.assign( nNodes, 0u );
		for ( size_t t = 0u; t < nTets; ++t ) {
			if ( tets_[t].active == 0u ) {
				continue;
			}
			const FemUint4 v = tets_[t].verts;
			++scratchCounts_[v.x];
			++scratchCounts_[v.y];
			++scratchCounts_[v.z];
			++scratchCounts_[v.w];
		}
		uint32_t running = 0u;
		for ( size_t i = 0u; i < nNodes; ++i ) {
			incidentOffsets_[i] = running;
			running += scratchCounts_[i];
			scratchCounts_[i] = incidentOffsets_[i];
		}
		incidentOffsets_[nNodes] = running;
		incidentEntries_.resize( running );
		for ( uint32_t t = 0u; t < static_cast<uint32_t>( nTets ); ++t ) {
			if ( tets_[t].active == 0u ) {
				continue;
			}
			const std::array<uint32_t, 4> vs = { tets_[t].verts.x, tets_[t].verts.y, tets_[t].verts.z,
												 tets_[t].verts.w };
			for ( uint32_t c = 0u; c < 4u; ++c ) {
				const uint32_t dst = scratchCounts_[vs[c]]++;
				incidentEntries_[dst] = FemNodeIncidentEntryGpu{ t, c };
			}
		}
	}

	[[nodiscard]] FemSimParamsGpu makeSimParams( float dtSOverride = -1.0f ) const noexcept {
		FemSimParamsGpu p{};
		p.nodeCount = static_cast<uint32_t>( nodes_.size() );
		p.tetCount = static_cast<uint32_t>( tets_.size() );
		p.materialCount = static_cast<uint32_t>( materials_.size() );
		p.stepIndex = stepIndex_;
		p.dtS = ( dtSOverride > 0.0f ) ? dtSOverride : cfg_.substepDtS;
		p.gravityX = 0.0f;
		p.gravityY = 0.0f;
		p.gravityZ = cfg_.gravityMps2;
		p.globalDamping = cfg_.globalDamping;
		p.floorZ = cfg_.floorZM;
		p.floorFriction = cfg_.floorFriction;
		p.floorRestitution = cfg_.floorRestitution;
		p.enableFloor = cfg_.enableFloor ? 1u : 0u;
		p.enablePlasticity = cfg_.enablePlasticity ? 1u : 0u;
		p.pad0 = 0u;
		p.pad1 = 0u;
		return p;
	}

	// Zero-allocation CPU per-tet evaluation matching Metal kernel bit-for-bit.
	void evaluateTetsCpu( const FemSimParamsGpu& params ) noexcept {
		if ( !cfg_.enabled || materials_.empty() ) {
			return;
		}
		const uint32_t nTets = static_cast<uint32_t>( tets_.size() );
		const uint32_t nMats = static_cast<uint32_t>( materials_.size() );
		for ( uint32_t t = 0u; t < nTets; ++t ) {
			const FemTetTopologyGpu& tet = tets_[t];
			const uint32_t matIdx = ( tet.materialId < nMats ) ? tet.materialId : 0u;
			const FemVec4 p0 = nodes_[tet.verts.x].posInvMass;
			const FemVec4 p1 = nodes_[tet.verts.y].posInvMass;
			const FemVec4 p2 = nodes_[tet.verts.z].posInvMass;
			const FemVec4 p3 = nodes_[tet.verts.w].posInvMass;
			fem_detail::evaluateTetStressAndForces(
				tet, materials_[matIdx], simd_make_float3( p0.x, p0.y, p0.z ),
				simd_make_float3( p1.x, p1.y, p1.z ), simd_make_float3( p2.x, p2.y, p2.z ),
				simd_make_float3( p3.x, p3.y, p3.z ), params.enablePlasticity, plasticStates_[t], tetForces_[t] );
		}
	}

	// Zero-allocation CPU node integration matching Metal kernel bit-for-bit.
	void integrateNodesCpu( const FemSimParamsGpu& params ) noexcept {
		if ( !cfg_.enabled ) {
			return;
		}
		const uint32_t nNodes = static_cast<uint32_t>( nodes_.size() );
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			fem_detail::integrateFemNode( i, params, nodes_.data(), incidentOffsets_.data(),
										  incidentEntries_.data(), tetForces_.data() );
		}
	}

	void stepSubstepCpu( float dtS = -1.0f ) noexcept {
		if ( !cfg_.enabled ) {
			return;
		}
		const FemSimParamsGpu params = makeSimParams( dtS );
		evaluateTetsCpu( params );
		integrateNodesCpu( params );
		++stepIndex_;
	}

	void setGravityZ( float gz ) noexcept { cfg_.gravityMps2 = gz; }
	void setEnableFloor( bool on ) noexcept { cfg_.enableFloor = on; }
	void setGlobalDamping( float d ) noexcept { cfg_.globalDamping = std::clamp( d, 0.0f, 1.0f ); }

	[[nodiscard]] std::vector<FemMaterialGpu>& materials() noexcept { return materials_; }
	[[nodiscard]] const std::vector<FemMaterialGpu>& materials() const noexcept { return materials_; }
	[[nodiscard]] std::vector<FemNodeGpu>& nodes() noexcept { return nodes_; }
	[[nodiscard]] const std::vector<FemNodeGpu>& nodes() const noexcept { return nodes_; }
	[[nodiscard]] const std::vector<simd_float3>& restPositions() const noexcept { return restPositions_; }
	[[nodiscard]] std::vector<FemTetTopologyGpu>& tets() noexcept { return tets_; }
	[[nodiscard]] const std::vector<FemTetTopologyGpu>& tets() const noexcept { return tets_; }
	[[nodiscard]] std::vector<FemTetPlasticStateGpu>& plasticStates() noexcept { return plasticStates_; }
	[[nodiscard]] const std::vector<FemTetPlasticStateGpu>& plasticStates() const noexcept { return plasticStates_; }
	[[nodiscard]] std::vector<FemTetForceOutputGpu>& tetForces() noexcept { return tetForces_; }
	[[nodiscard]] const std::vector<FemTetForceOutputGpu>& tetForces() const noexcept { return tetForces_; }
	[[nodiscard]] const std::vector<uint32_t>& incidentOffsets() const noexcept { return incidentOffsets_; }
	[[nodiscard]] const std::vector<FemNodeIncidentEntryGpu>& incidentEntries() const noexcept {
		return incidentEntries_;
	}
};

// ============================================================================
// Real-Time Swept-Blade Topological Slicing (SweptBladeSlicer)
//
// Splits:
//   - Cloth triangle meshes: 1 -> 3 triangles (off-vertex) / 1 -> 2 (on-vertex)
//   - Tetrahedral solid meshes: 1 -> 4 (1+3) or 1 -> 6 (2+2) valid positive-volume
//     tetrahedra using Dompierre canonical shared-face diagonals, plus exact
//     handling of on-plane vertices (1+1+2 -> 2 tets, 1+2+1 -> 3 tets).
// Duplicates seam vertices into disconnected (+ / -) sides with opposing
// separation velocity impulses, conserving area/volume & manifold topology!
// ============================================================================
struct SweptBladeQuad {
	simd_float3 tipPrev{ 0.0f, 0.0f, 0.0f };
	simd_float3 basePrev{ 0.0f, 0.0f, 0.0f };
	simd_float3 tipCurr{ 0.0f, 0.0f, 0.0f };
	simd_float3 baseCurr{ 0.0f, 0.0f, 0.0f };
};

struct SliceClothVertex {
	simd_float3 pos{ 0.0f, 0.0f, 0.0f };
	simd_float3 restPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 vel{ 0.0f, 0.0f, 0.0f };
	float invMass = 1.0f;
};

struct SliceClothTri {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
};

struct SliceableClothMesh {
	std::vector<SliceClothVertex> vertices{};
	std::vector<SliceClothTri> triangles{};

	void reserve( uint32_t maxVerts, uint32_t maxTris ) {
		vertices.reserve( maxVerts );
		triangles.reserve( maxTris );
	}

	void buildGrid( uint32_t nx, uint32_t ny, float widthM, float heightM,
					simd_float3 origin = { 0.0f, 0.0f, 0.0f } ) {
		vertices.clear();
		triangles.clear();
		const uint32_t vx = nx + 1u;
		for ( uint32_t iy = 0u; iy <= ny; ++iy ) {
			const float fy = static_cast<float>( iy ) / static_cast<float>( ny );
			for ( uint32_t ix = 0u; ix <= nx; ++ix ) {
				const float fx = static_cast<float>( ix ) / static_cast<float>( nx );
				const simd_float3 p = origin + simd_make_float3( ( fx - 0.5f ) * widthM, 0.0f, fy * heightM );
				vertices.push_back( SliceClothVertex{ p, p, simd_make_float3( 0.0f, 0.0f, 0.0f ), 1.0f } );
			}
		}
		for ( uint32_t iy = 0u; iy < ny; ++iy ) {
			for ( uint32_t ix = 0u; ix < nx; ++ix ) {
				const uint32_t v00 = iy * vx + ix;
				const uint32_t v10 = v00 + 1u;
				const uint32_t v01 = v00 + vx;
				const uint32_t v11 = v01 + 1u;
				triangles.push_back( SliceClothTri{ v00, v10, v11 } );
				triangles.push_back( SliceClothTri{ v00, v11, v01 } );
			}
		}
	}

	[[nodiscard]] double totalArea() const noexcept {
		double sum = 0.0;
		for ( const SliceClothTri& t : triangles ) {
			const simd_float3 e1 = vertices[t.i1].pos - vertices[t.i0].pos;
			const simd_float3 e2 = vertices[t.i2].pos - vertices[t.i0].pos;
			sum += 0.5 * static_cast<double>( simd_length( simd_cross( e1, e2 ) ) );
		}
		return sum;
	}

	[[nodiscard]] double minTriangleArea() const noexcept {
		if ( triangles.empty() ) {
			return 0.0;
		}
		double minA = std::numeric_limits<double>::max();
		for ( const SliceClothTri& t : triangles ) {
			const simd_float3 e1 = vertices[t.i1].pos - vertices[t.i0].pos;
			const simd_float3 e2 = vertices[t.i2].pos - vertices[t.i0].pos;
			minA = std::min( minA, 0.5 * static_cast<double>( simd_length( simd_cross( e1, e2 ) ) ) );
		}
		return minA;
	}
};

struct SliceTetVertex {
	simd_float3 pos{ 0.0f, 0.0f, 0.0f };
	simd_float3 restPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 vel{ 0.0f, 0.0f, 0.0f };
	float invMass = 1.0f;
};

struct SliceTetElement {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
	uint32_t i3 = 0u;
	uint32_t materialId = 0u;
	simd_float3 fiberDirA{ 1.0f, 0.0f, 0.0f };
	simd_float3 fiberDirB{ 0.0f, 0.0f, 0.0f };
	FemTetPlasticStateGpu plasticState = makeIdentityPlasticState();
};

struct SliceableTetMesh {
	std::vector<SliceTetVertex> vertices{};
	std::vector<SliceTetElement> tets{};

	void reserve( uint32_t maxVerts, uint32_t maxTets ) {
		vertices.reserve( maxVerts );
		tets.reserve( maxTets );
	}

	void buildBar( uint32_t nx, uint32_t ny, uint32_t nz, simd_float3 minCorner, simd_float3 maxCorner,
				   uint32_t materialId = 0u ) {
		vertices.clear();
		tets.clear();
		const uint32_t vx = nx + 1u;
		const uint32_t vy = ny + 1u;
		const simd_float3 ext = maxCorner - minCorner;
		for ( uint32_t iz = 0u; iz <= nz; ++iz ) {
			const float fz = static_cast<float>( iz ) / static_cast<float>( nz );
			for ( uint32_t iy = 0u; iy <= ny; ++iy ) {
				const float fy = static_cast<float>( iy ) / static_cast<float>( ny );
				for ( uint32_t ix = 0u; ix <= nx; ++ix ) {
					const float fx = static_cast<float>( ix ) / static_cast<float>( nx );
					const simd_float3 p = minCorner + simd_make_float3( ext.x * fx, ext.y * fy, ext.z * fz );
					vertices.push_back( SliceTetVertex{ p, p, simd_make_float3( 0.0f, 0.0f, 0.0f ), 1.0f } );
				}
			}
		}
		auto nid = [&]( uint32_t ix, uint32_t iy, uint32_t iz ) -> uint32_t { return ( iz * vy + iy ) * vx + ix; };
		auto pushPosTet = [&]( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) {
			if ( signedTetVolume( vertices[a].pos, vertices[b].pos, vertices[c].pos, vertices[d].pos ) < 0.0f ) {
				std::swap( c, d );
			}
			SliceTetElement e{};
			e.i0 = a;
			e.i1 = b;
			e.i2 = c;
			e.i3 = d;
			e.materialId = materialId;
			tets.push_back( e );
		};
		for ( uint32_t iz = 0u; iz < nz; ++iz ) {
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const uint32_t c000 = nid( ix, iy, iz );
					const uint32_t c100 = nid( ix + 1u, iy, iz );
					const uint32_t c010 = nid( ix, iy + 1u, iz );
					const uint32_t c110 = nid( ix + 1u, iy + 1u, iz );
					const uint32_t c001 = nid( ix, iy, iz + 1u );
					const uint32_t c101 = nid( ix + 1u, iy, iz + 1u );
					const uint32_t c011 = nid( ix, iy + 1u, iz + 1u );
					const uint32_t c111 = nid( ix + 1u, iy + 1u, iz + 1u );
					if ( ( ( ix + iy + iz ) & 1u ) == 0u ) {
						pushPosTet( c000, c110, c101, c011 );
						pushPosTet( c100, c000, c110, c101 );
						pushPosTet( c010, c000, c011, c110 );
						pushPosTet( c001, c000, c101, c011 );
						pushPosTet( c111, c110, c011, c101 );
					} else {
						pushPosTet( c100, c010, c001, c111 );
						pushPosTet( c000, c100, c010, c001 );
						pushPosTet( c110, c100, c111, c010 );
						pushPosTet( c101, c100, c001, c111 );
						pushPosTet( c011, c010, c111, c001 );
					}
				}
			}
		}
	}

	[[nodiscard]] double totalSignedVolume() const noexcept {
		double sum = 0.0;
		for ( const SliceTetElement& t : tets ) {
			sum += static_cast<double>(
				signedTetVolume( vertices[t.i0].pos, vertices[t.i1].pos, vertices[t.i2].pos, vertices[t.i3].pos ) );
		}
		return sum;
	}

	[[nodiscard]] double minSignedVolume() const noexcept {
		if ( tets.empty() ) {
			return 0.0;
		}
		double minV = std::numeric_limits<double>::max();
		for ( const SliceTetElement& t : tets ) {
			minV = std::min( minV, static_cast<double>( signedTetVolume( vertices[t.i0].pos, vertices[t.i1].pos,
																		 vertices[t.i2].pos, vertices[t.i3].pos ) ) );
		}
		return minV;
	}
};

struct SliceResult {
	bool succeeded = false;
	uint32_t cutElementCount = 0u;
	uint32_t splitOneToThreeCount = 0u;
	uint32_t splitOneToFourCount = 0u;
	uint32_t splitOneToSixCount = 0u;
	uint32_t addedVertices = 0u;
	uint32_t seamVertexPairs = 0u;
	uint32_t connectedComponentsAfter = 0u;
	double measureBefore = 0.0; // Total area (cloth) or total signed volume (tets)
	double measureAfter = 0.0;
	double minElementMeasureAfter = 0.0;
};

class SweptBladeSlicer {
	struct EdgeSlot {
		uint64_t key = UINT64_MAX;
		uint32_t vPos = UINT32_MAX;
		uint32_t vNeg = UINT32_MAX;
	};

	struct BladeFrame {
		simd_float3 origin{ 0.0f, 0.0f, 0.0f };
		simd_float3 normal{ 1.0f, 0.0f, 0.0f };
		simd_float3 axisU{ 0.0f, 1.0f, 0.0f };
		simd_float3 axisV{ 0.0f, 0.0f, 1.0f };
		std::array<simd_float2, 4> quad2D{}; // basePrev, tipPrev, tipCurr, baseCurr
		float marginM = 1.0e-3f;
		bool valid = false;
	};

	HyperelasticFemAndDynamicSlicingConfig cfg_{};
	std::vector<float> signedDist_{};
	std::vector<int8_t> vertSide_{};
	std::vector<uint32_t> onPlanePos_{};
	std::vector<uint32_t> onPlaneNeg_{};
	std::vector<EdgeSlot> edgeTable_{};
	uint32_t edgeMask_ = 0u;
	std::vector<SliceClothTri> scratchTris_{};
	std::vector<SliceTetElement> scratchTets_{};
	std::vector<uint32_t> ufParent_{};
	std::vector<uint8_t> ufUsed_{};

	[[nodiscard]] static uint32_t nextPow2( uint32_t n ) noexcept {
		uint32_t p = 64u;
		while ( p < n && p < ( 1u << 24u ) ) {
			p <<= 1u;
		}
		return p;
	}

	[[nodiscard]] static uint64_t makeEdgeKey( uint32_t a, uint32_t b ) noexcept {
		const uint32_t lo = std::min( a, b );
		const uint32_t hi = std::max( a, b );
		return ( static_cast<uint64_t>( lo ) << 32u ) | static_cast<uint64_t>( hi );
	}

	[[nodiscard]] static uint32_t hashEdgeKey( uint64_t k ) noexcept {
		k ^= k >> 33u;
		k *= 0xff51afd7ed558ccdull;
		k ^= k >> 33u;
		return static_cast<uint32_t>( k );
	}

	void clearEdgeTable() noexcept {
		for ( EdgeSlot& slot : edgeTable_ ) {
			slot.key = UINT64_MAX;
		}
	}

	[[nodiscard]] EdgeSlot* findOrCreateEdgeSlot( uint32_t a, uint32_t b, bool& outCreated ) noexcept {
		const uint64_t k = makeEdgeKey( a, b );
		uint32_t idx = hashEdgeKey( k ) & edgeMask_;
		for ( uint32_t probe = 0u; probe < edgeTable_.size(); ++probe ) {
			EdgeSlot& s = edgeTable_[idx];
			if ( s.key == k ) {
				outCreated = false;
				return &s;
			}
			if ( s.key == UINT64_MAX ) {
				s.key = k;
				outCreated = true;
				return &s;
			}
			idx = ( idx + 1u ) & edgeMask_;
		}
		outCreated = false;
		return nullptr;
	}

	[[nodiscard]] static float cross2D( simd_float2 a, simd_float2 b ) noexcept {
		return a.x * b.y - a.y * b.x;
	}

	[[nodiscard]] static bool pointInTri2D( simd_float2 p, simd_float2 a, simd_float2 b, simd_float2 c,
											float margin ) noexcept {
		const float area2 = cross2D( b - a, c - a );
		const float sgn = ( area2 >= 0.0f ) ? 1.0f : -1.0f;
		const float tol = -margin * ( std::max( 1.0e-5f, simd_length( b - a ) + simd_length( c - b ) +
															 simd_length( a - c ) ) );
		return sgn * cross2D( b - a, p - a ) >= tol && sgn * cross2D( c - b, p - b ) >= tol &&
			   sgn * cross2D( a - c, p - c ) >= tol;
	}

	[[nodiscard]] static bool segsIntersect2D( simd_float2 p0, simd_float2 p1, simd_float2 q0,
											   simd_float2 q1 ) noexcept {
		const simd_float2 r = p1 - p0;
		const simd_float2 s = q1 - q0;
		const float rxs = cross2D( r, s );
		const simd_float2 qp = q0 - p0;
		if ( std::fabs( rxs ) <= 1.0e-10f ) {
			return false;
		}
		const float t = cross2D( qp, s ) / rxs;
		const float u = cross2D( qp, r ) / rxs;
		return t >= -1.0e-5f && t <= 1.0f + 1.0e-5f && u >= -1.0e-5f && u <= 1.0f + 1.0e-5f;
	}

	[[nodiscard]] BladeFrame buildBladeFrame( const SweptBladeQuad& q ) const noexcept {
		BladeFrame f{};
		const simd_float3 e0 = q.tipPrev - q.basePrev;
		const simd_float3 e1 = q.tipCurr - q.basePrev;
		const simd_float3 e2 = q.baseCurr - q.basePrev;
		const simd_float3 nSum = simd_cross( e0, e1 ) + simd_cross( e1, e2 );
		const float nLen = simd_length( nSum );
		if ( nLen <= 1.0e-8f ) {
			return f;
		}
		f.normal = nSum * ( 1.0f / nLen );
		f.origin = 0.25f * ( q.basePrev + q.tipPrev + q.tipCurr + q.baseCurr );
		f.axisU = safeUnitFemVec3( e0 - f.normal * simd_dot( e0, f.normal ), simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		f.axisV = simd_cross( f.normal, f.axisU );
		auto proj = [&]( simd_float3 p ) -> simd_float2 {
			const simd_float3 d = p - f.origin;
			return simd_make_float2( simd_dot( d, f.axisU ), simd_dot( d, f.axisV ) );
		};
		f.quad2D = { proj( q.basePrev ), proj( q.tipPrev ), proj( q.tipCurr ), proj( q.baseCurr ) };
		f.marginM = cfg_.bladeQuadMarginM;
		f.valid = true;
		return f;
	}

	[[nodiscard]] static bool pointInsideBladeQuad( const BladeFrame& f, simd_float3 p ) noexcept {
		const simd_float3 d = p - f.origin;
		const simd_float2 p2 = simd_make_float2( simd_dot( d, f.axisU ), simd_dot( d, f.axisV ) );
		return pointInTri2D( p2, f.quad2D[0], f.quad2D[1], f.quad2D[2], f.marginM ) ||
			   pointInTri2D( p2, f.quad2D[0], f.quad2D[2], f.quad2D[3], f.marginM );
	}

	[[nodiscard]] static bool segmentHitsBladeQuad( const BladeFrame& f, simd_float3 a, simd_float3 b ) noexcept {
		if ( pointInsideBladeQuad( f, a ) || pointInsideBladeQuad( f, b ) ||
			 pointInsideBladeQuad( f, 0.5f * ( a + b ) ) ) {
			return true;
		}
		const simd_float3 da = a - f.origin;
		const simd_float3 db = b - f.origin;
		const simd_float2 a2 = simd_make_float2( simd_dot( da, f.axisU ), simd_dot( da, f.axisV ) );
		const simd_float2 b2 = simd_make_float2( simd_dot( db, f.axisU ), simd_dot( db, f.axisV ) );
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( segsIntersect2D( a2, b2, f.quad2D[i], f.quad2D[( i + 1u ) & 3u] ) ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] uint32_t ufFind( uint32_t x ) noexcept {
		while ( ufParent_[x] != x ) {
			ufParent_[x] = ufParent_[ufParent_[x]];
			x = ufParent_[x];
		}
		return x;
	}

	void ufUnion( uint32_t a, uint32_t b ) noexcept {
		const uint32_t ra = ufFind( a );
		const uint32_t rb = ufFind( b );
		if ( ra != rb ) {
			ufParent_[rb] = ra;
		}
	}

public:
	SweptBladeSlicer() = default;

	void initialize( const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return;
		}
		const uint32_t capV = cfg_.maxNodes;
		signedDist_.reserve( capV );
		vertSide_.reserve( capV );
		onPlanePos_.reserve( capV );
		onPlaneNeg_.reserve( capV );
		ufParent_.reserve( capV );
		ufUsed_.reserve( capV );
		scratchTris_.reserve( cfg_.maxTriangles );
		scratchTets_.reserve( cfg_.maxTets );
		const uint32_t tableSize = nextPow2( std::max( cfg_.maxTriangles, cfg_.maxTets ) * 2u );
		edgeTable_.assign( tableSize, EdgeSlot{} );
		edgeMask_ = tableSize - 1u;
	}

	[[nodiscard]] uint32_t countClothComponents( const SliceableClothMesh& mesh ) noexcept {
		const uint32_t nV = static_cast<uint32_t>( mesh.vertices.size() );
		if ( nV == 0u || mesh.triangles.empty() ) {
			return 0u;
		}
		ufParent_.resize( nV );
		ufUsed_.assign( nV, 0u );
		for ( uint32_t i = 0u; i < nV; ++i ) {
			ufParent_[i] = i;
		}
		for ( const SliceClothTri& t : mesh.triangles ) {
			ufUsed_[t.i0] = 1u;
			ufUsed_[t.i1] = 1u;
			ufUsed_[t.i2] = 1u;
			ufUnion( t.i0, t.i1 );
			ufUnion( t.i1, t.i2 );
		}
		uint32_t comps = 0u;
		for ( uint32_t i = 0u; i < nV; ++i ) {
			if ( ufUsed_[i] != 0u && ufFind( i ) == i ) {
				++comps;
			}
		}
		return comps;
	}

	[[nodiscard]] uint32_t countTetComponents( const SliceableTetMesh& mesh ) noexcept {
		const uint32_t nV = static_cast<uint32_t>( mesh.vertices.size() );
		if ( nV == 0u || mesh.tets.empty() ) {
			return 0u;
		}
		ufParent_.resize( nV );
		ufUsed_.assign( nV, 0u );
		for ( uint32_t i = 0u; i < nV; ++i ) {
			ufParent_[i] = i;
		}
		for ( const SliceTetElement& t : mesh.tets ) {
			ufUsed_[t.i0] = 1u;
			ufUsed_[t.i1] = 1u;
			ufUsed_[t.i2] = 1u;
			ufUsed_[t.i3] = 1u;
			ufUnion( t.i0, t.i1 );
			ufUnion( t.i1, t.i2 );
			ufUnion( t.i2, t.i3 );
		}
		uint32_t comps = 0u;
		for ( uint32_t i = 0u; i < nV; ++i ) {
			if ( ufUsed_[i] != 0u && ufFind( i ) == i ) {
				++comps;
			}
		}
		return comps;
	}

	// Slices a cloth triangle mesh cleanly along the swept blade quad (1->3 triangles for interior cuts).
	[[nodiscard]] SliceResult sliceCloth( SliceableClothMesh& mesh, const SweptBladeQuad& blade,
										  float separationImpulseOverride = -1.0f ) noexcept {
		SliceResult res{};
		if ( !cfg_.enabled || mesh.vertices.empty() || mesh.triangles.empty() ) {
			return res;
		}
		const BladeFrame frame = buildBladeFrame( blade );
		if ( !frame.valid ) {
			return res;
		}

		res.measureBefore = mesh.totalArea();
		const float sepImp =
			( separationImpulseOverride >= 0.0f ) ? separationImpulseOverride : cfg_.sliceSeparationImpulseMps;
		const uint32_t origVertCount = static_cast<uint32_t>( mesh.vertices.size() );
		const float eps = cfg_.bladePlaneEpsilonM;

		signedDist_.resize( origVertCount );
		vertSide_.resize( origVertCount );
		onPlanePos_.assign( origVertCount, UINT32_MAX );
		onPlaneNeg_.assign( origVertCount, UINT32_MAX );
		clearEdgeTable();
		scratchTris_.clear();

		for ( uint32_t i = 0u; i < origVertCount; ++i ) {
			const float d = simd_dot( mesh.vertices[i].pos - frame.origin, frame.normal );
			signedDist_[i] = d;
			if ( d > eps ) {
				vertSide_[i] = 1;
			} else if ( d < -eps ) {
				vertSide_[i] = -1;
			} else {
				vertSide_[i] = 0;
			}
		}

		auto ensureOnPlaneSplit = [&]( uint32_t v ) -> bool {
			if ( onPlanePos_[v] != UINT32_MAX ) {
				return true;
			}
			if ( mesh.vertices.size() + 1u >= cfg_.maxNodes ) {
				return false;
			}
			const SliceClothVertex orig = mesh.vertices[v];
			onPlanePos_[v] = v;
			mesh.vertices[v].vel += frame.normal * sepImp;
			const uint32_t vNeg = static_cast<uint32_t>( mesh.vertices.size() );
			SliceClothVertex dup = orig;
			dup.vel -= frame.normal * sepImp;
			mesh.vertices.push_back( dup );
			onPlaneNeg_[v] = vNeg;
			++res.addedVertices;
			++res.seamVertexPairs;
			return true;
		};

		auto getEdgeSplit = [&]( uint32_t a, uint32_t b, int8_t targetSide ) -> uint32_t {
			bool created = false;
			EdgeSlot* slot = findOrCreateEdgeSlot( a, b, created );
			if ( slot == nullptr ) {
				return UINT32_MAX;
			}
			if ( created ) {
				if ( mesh.vertices.size() + 2u > cfg_.maxNodes ) {
					return UINT32_MAX;
				}
				const float da = signedDist_[a];
				const float db = signedDist_[b];
				const float t = std::clamp( da / ( da - db ), 1.0e-4f, 1.0f - 1.0e-4f );
				const SliceClothVertex& va = mesh.vertices[a];
				const SliceClothVertex& vb = mesh.vertices[b];
				SliceClothVertex base{};
				base.pos = va.pos + ( vb.pos - va.pos ) * t;
				base.restPos = va.restPos + ( vb.restPos - va.restPos ) * t;
				base.vel = va.vel + ( vb.vel - va.vel ) * t;
				base.invMass = 0.5f * ( va.invMass + vb.invMass );

				SliceClothVertex vp = base;
				vp.vel += frame.normal * sepImp;
				SliceClothVertex vn = base;
				vn.vel -= frame.normal * sepImp;

				slot->vPos = static_cast<uint32_t>( mesh.vertices.size() );
				mesh.vertices.push_back( vp );
				slot->vNeg = static_cast<uint32_t>( mesh.vertices.size() );
				mesh.vertices.push_back( vn );
				res.addedVertices += 2u;
				++res.seamVertexPairs;
			}
			return ( targetSide > 0 ) ? slot->vPos : slot->vNeg;
		};

		// First split any on-plane vertices touched by the blade quad.
		for ( uint32_t i = 0u; i < origVertCount; ++i ) {
			if ( vertSide_[i] == 0 && pointInsideBladeQuad( frame, mesh.vertices[i].pos ) ) {
				(void)ensureOnPlaneSplit( i );
			}
		}

		for ( const SliceClothTri& tri : mesh.triangles ) {
			const std::array<uint32_t, 3> idx = { tri.i0, tri.i1, tri.i2 };
			const std::array<int8_t, 3> s = { vertSide_[idx[0]], vertSide_[idx[1]], vertSide_[idx[2]] };
			uint32_t nPos = 0u;
			uint32_t nNeg = 0u;
			uint32_t nOn = 0u;
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				if ( s[k] > 0 ) {
					++nPos;
				} else if ( s[k] < 0 ) {
					++nNeg;
				} else {
					++nOn;
				}
			}

			// Non-straddling triangle: preserve and remap any split on-plane vertices to triangle's side.
			if ( nPos == 0u || nNeg == 0u ) {
				const int8_t triSide = ( nPos > 0u ) ? 1 : -1;
				auto remap = [&]( uint32_t v ) -> uint32_t {
					if ( vertSide_[v] == 0 && onPlanePos_[v] != UINT32_MAX ) {
						return ( triSide > 0 ) ? onPlanePos_[v] : onPlaneNeg_[v];
					}
					return v;
				};
				if ( scratchTris_.size() < cfg_.maxTriangles ) {
					scratchTris_.push_back( SliceClothTri{ remap( tri.i0 ), remap( tri.i1 ), remap( tri.i2 ) } );
				}
				continue;
			}

			// Case 1+1+1on: one vertex on-plane, one on +, one on -.
			if ( nOn == 1u ) {
				uint32_t onK = 0u;
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					if ( s[k] == 0 ) {
						onK = k;
					}
				}
				const uint32_t vOn = idx[onK];
				const uint32_t v1 = idx[( onK + 1u ) % 3u];
				const uint32_t v2 = idx[( onK + 2u ) % 3u];
				const float t12 = signedDist_[v1] / ( signedDist_[v1] - signedDist_[v2] );
				const simd_float3 p12 = mesh.vertices[v1].pos + ( mesh.vertices[v2].pos - mesh.vertices[v1].pos ) * t12;
				if ( !segmentHitsBladeQuad( frame, mesh.vertices[vOn].pos, p12 ) ) {
					if ( scratchTris_.size() < cfg_.maxTriangles ) {
						scratchTris_.push_back( tri );
					}
					continue;
				}
				if ( !ensureOnPlaneSplit( vOn ) || scratchTris_.size() + 2u > cfg_.maxTriangles ) {
					return res;
				}
				const int8_t s1 = vertSide_[v1];
				const int8_t s2 = vertSide_[v2];
				const uint32_t onFor1 = ( s1 > 0 ) ? onPlanePos_[vOn] : onPlaneNeg_[vOn];
				const uint32_t onFor2 = ( s2 > 0 ) ? onPlanePos_[vOn] : onPlaneNeg_[vOn];
				const uint32_t eFor1 = getEdgeSplit( v1, v2, s1 );
				const uint32_t eFor2 = getEdgeSplit( v1, v2, s2 );
				if ( eFor1 == UINT32_MAX || eFor2 == UINT32_MAX ) {
					return res;
				}
				scratchTris_.push_back( SliceClothTri{ onFor1, v1, eFor1 } );
				scratchTris_.push_back( SliceClothTri{ onFor2, eFor2, v2 } );
				++res.cutElementCount;
				continue;
			}

			// Case 1+2 (classic 1 -> 3 triangles preserving exact winding and area!).
			uint32_t soloK = 0u;
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				if ( ( nPos == 1u && s[k] > 0 ) || ( nNeg == 1u && s[k] < 0 ) ) {
					soloK = k;
				}
			}
			const uint32_t v0 = idx[soloK];
			const uint32_t v1 = idx[( soloK + 1u ) % 3u];
			const uint32_t v2 = idx[( soloK + 2u ) % 3u];
			const float t01 = signedDist_[v0] / ( signedDist_[v0] - signedDist_[v1] );
			const float t02 = signedDist_[v0] / ( signedDist_[v0] - signedDist_[v2] );
			const simd_float3 p01 = mesh.vertices[v0].pos + ( mesh.vertices[v1].pos - mesh.vertices[v0].pos ) * t01;
			const simd_float3 p02 = mesh.vertices[v0].pos + ( mesh.vertices[v2].pos - mesh.vertices[v0].pos ) * t02;
			if ( !segmentHitsBladeQuad( frame, p01, p02 ) ) {
				if ( scratchTris_.size() < cfg_.maxTriangles ) {
					scratchTris_.push_back( tri );
				}
				continue;
			}
			if ( scratchTris_.size() + 3u > cfg_.maxTriangles ) {
				return res;
			}
			const int8_t s0 = vertSide_[v0];
			const int8_t s12 = static_cast<int8_t>( -s0 );
			const uint32_t e01Solo = getEdgeSplit( v0, v1, s0 );
			const uint32_t e02Solo = getEdgeSplit( v0, v2, s0 );
			const uint32_t e01Pair = getEdgeSplit( v0, v1, s12 );
			const uint32_t e02Pair = getEdgeSplit( v0, v2, s12 );
			if ( e01Solo == UINT32_MAX || e02Solo == UINT32_MAX || e01Pair == UINT32_MAX ||
				 e02Pair == UINT32_MAX ) {
				return res;
			}
			// Solo triangle + pair quad triangulated cleanly with exact winding preservation.
			scratchTris_.push_back( SliceClothTri{ v0, e01Solo, e02Solo } );
			scratchTris_.push_back( SliceClothTri{ e01Pair, v1, v2 } );
			scratchTris_.push_back( SliceClothTri{ e01Pair, v2, e02Pair } );
			++res.cutElementCount;
			++res.splitOneToThreeCount;
		}

		mesh.triangles.assign( scratchTris_.begin(), scratchTris_.end() );
		res.measureAfter = mesh.totalArea();
		res.minElementMeasureAfter = mesh.minTriangleArea();
		res.connectedComponentsAfter = countClothComponents( mesh );
		res.succeeded = true;
		return res;
	}

	// Slices a tetrahedral solid mesh cleanly into valid positive-volume tets (1->4 or 1->6).
	[[nodiscard]] SliceResult sliceTetMesh( SliceableTetMesh& mesh, const SweptBladeQuad& blade,
											float separationImpulseOverride = -1.0f ) noexcept {
		SliceResult res{};
		if ( !cfg_.enabled || mesh.vertices.empty() || mesh.tets.empty() ) {
			return res;
		}
		const BladeFrame frame = buildBladeFrame( blade );
		if ( !frame.valid ) {
			return res;
		}

		res.measureBefore = mesh.totalSignedVolume();
		const float sepImp =
			( separationImpulseOverride >= 0.0f ) ? separationImpulseOverride : cfg_.sliceSeparationImpulseMps;
		const uint32_t origVertCount = static_cast<uint32_t>( mesh.vertices.size() );
		const float eps = cfg_.bladePlaneEpsilonM;

		signedDist_.resize( origVertCount );
		vertSide_.resize( origVertCount );
		onPlanePos_.assign( origVertCount, UINT32_MAX );
		onPlaneNeg_.assign( origVertCount, UINT32_MAX );
		clearEdgeTable();
		scratchTets_.clear();

		for ( uint32_t i = 0u; i < origVertCount; ++i ) {
			const float d = simd_dot( mesh.vertices[i].pos - frame.origin, frame.normal );
			signedDist_[i] = d;
			if ( d > eps ) {
				vertSide_[i] = 1;
			} else if ( d < -eps ) {
				vertSide_[i] = -1;
			} else {
				vertSide_[i] = 0;
			}
		}

		auto ensureOnPlaneSplit = [&]( uint32_t v ) -> bool {
			if ( onPlanePos_[v] != UINT32_MAX ) {
				return true;
			}
			if ( mesh.vertices.size() + 1u >= cfg_.maxNodes ) {
				return false;
			}
			const SliceTetVertex orig = mesh.vertices[v];
			onPlanePos_[v] = v;
			mesh.vertices[v].vel += frame.normal * sepImp;
			const uint32_t vNeg = static_cast<uint32_t>( mesh.vertices.size() );
			SliceTetVertex dup = orig;
			dup.vel -= frame.normal * sepImp;
			mesh.vertices.push_back( dup );
			onPlaneNeg_[v] = vNeg;
			++res.addedVertices;
			++res.seamVertexPairs;
			return true;
		};

		auto getEdgeSplit = [&]( uint32_t a, uint32_t b, int8_t targetSide ) -> uint32_t {
			bool created = false;
			EdgeSlot* slot = findOrCreateEdgeSlot( a, b, created );
			if ( slot == nullptr ) {
				return UINT32_MAX;
			}
			if ( created ) {
				if ( mesh.vertices.size() + 2u > cfg_.maxNodes ) {
					return UINT32_MAX;
				}
				const float da = signedDist_[a];
				const float db = signedDist_[b];
				const float t = std::clamp( da / ( da - db ), 1.0e-4f, 1.0f - 1.0e-4f );
				const SliceTetVertex& va = mesh.vertices[a];
				const SliceTetVertex& vb = mesh.vertices[b];
				SliceTetVertex base{};
				base.pos = va.pos + ( vb.pos - va.pos ) * t;
				base.restPos = va.restPos + ( vb.restPos - va.restPos ) * t;
				base.vel = va.vel + ( vb.vel - va.vel ) * t;
				base.invMass = 0.5f * ( va.invMass + vb.invMass );

				SliceTetVertex vp = base;
				vp.vel += frame.normal * sepImp;
				SliceTetVertex vn = base;
				vn.vel -= frame.normal * sepImp;

				slot->vPos = static_cast<uint32_t>( mesh.vertices.size() );
				mesh.vertices.push_back( vp );
				slot->vNeg = static_cast<uint32_t>( mesh.vertices.size() );
				mesh.vertices.push_back( vn );
				res.addedVertices += 2u;
				++res.seamVertexPairs;
			}
			return ( targetSide > 0 ) ? slot->vPos : slot->vNeg;
		};

		auto emitChildTet = [&]( const SliceTetElement& parent, uint32_t a, uint32_t b, uint32_t c,
								 uint32_t d ) -> bool {
			if ( scratchTets_.size() >= cfg_.maxTets ) {
				return false;
			}
			const float vol =
				signedTetVolume( mesh.vertices[a].pos, mesh.vertices[b].pos, mesh.vertices[c].pos, mesh.vertices[d].pos );
			if ( vol < 0.0f ) {
				std::swap( c, d );
			}
			SliceTetElement child = parent;
			child.i0 = a;
			child.i1 = b;
			child.i2 = c;
			child.i3 = d;
			scratchTets_.push_back( child );
			return true;
		};

		// Duplicate on-plane vertices touched by the blade quad first.
		for ( uint32_t i = 0u; i < origVertCount; ++i ) {
			if ( vertSide_[i] == 0 && pointInsideBladeQuad( frame, mesh.vertices[i].pos ) ) {
				(void)ensureOnPlaneSplit( i );
			}
		}

		for ( const SliceTetElement& tet : mesh.tets ) {
			const std::array<uint32_t, 4> verts = { tet.i0, tet.i1, tet.i2, tet.i3 };
			std::array<uint32_t, 4> posV{};
			std::array<uint32_t, 4> negV{};
			std::array<uint32_t, 4> onV{};
			uint32_t nPos = 0u;
			uint32_t nNeg = 0u;
			uint32_t nOn = 0u;
			for ( uint32_t v : verts ) {
				if ( vertSide_[v] > 0 ) {
					posV[nPos++] = v;
				} else if ( vertSide_[v] < 0 ) {
					negV[nNeg++] = v;
				} else {
					onV[nOn++] = v;
				}
			}

			// Non-straddling tet: preserve & remap any split on-plane vertices to this tet's side.
			if ( nPos == 0u || nNeg == 0u ) {
				const int8_t tetSide = ( nPos > 0u ) ? 1 : -1;
				auto remap = [&]( uint32_t v ) -> uint32_t {
					if ( vertSide_[v] == 0 && onPlanePos_[v] != UINT32_MAX ) {
						return ( tetSide > 0 ) ? onPlanePos_[v] : onPlaneNeg_[v];
					}
					return v;
				};
				if ( !emitChildTet( tet, remap( tet.i0 ), remap( tet.i1 ), remap( tet.i2 ), remap( tet.i3 ) ) ) {
					return res;
				}
				continue;
			}

			// Compute cut polygon points to verify intersection with bounded blade quad.
			std::array<simd_float3, 6> cutPts{};
			uint32_t nCutPts = 0u;
			for ( uint32_t k = 0u; k < nOn; ++k ) {
				cutPts[nCutPts++] = mesh.vertices[onV[k]].pos;
			}
			for ( uint32_t a = 0u; a < nPos; ++a ) {
				for ( uint32_t b = 0u; b < nNeg; ++b ) {
					const uint32_t va = posV[a];
					const uint32_t vb = negV[b];
					const float t = signedDist_[va] / ( signedDist_[va] - signedDist_[vb] );
					cutPts[nCutPts++] = mesh.vertices[va].pos + ( mesh.vertices[vb].pos - mesh.vertices[va].pos ) * t;
				}
			}
			bool hitsBlade = false;
			simd_float3 centroid = simd_make_float3( 0.0f, 0.0f, 0.0f );
			for ( uint32_t k = 0u; k < nCutPts; ++k ) {
				centroid += cutPts[k];
				if ( pointInsideBladeQuad( frame, cutPts[k] ) ) {
					hitsBlade = true;
				}
			}
			if ( !hitsBlade && nCutPts > 0u ) {
				centroid *= ( 1.0f / static_cast<float>( nCutPts ) );
				if ( pointInsideBladeQuad( frame, centroid ) ) {
					hitsBlade = true;
				}
			}
			if ( !hitsBlade && nCutPts >= 2u ) {
				for ( uint32_t i = 0u; i < nCutPts && !hitsBlade; ++i ) {
					for ( uint32_t j = i + 1u; j < nCutPts && !hitsBlade; ++j ) {
						if ( segmentHitsBladeQuad( frame, cutPts[i], cutPts[j] ) ) {
							hitsBlade = true;
						}
					}
				}
			}
			if ( !hitsBlade ) {
				if ( !emitChildTet( tet, tet.i0, tet.i1, tet.i2, tet.i3 ) ) {
					return res;
				}
				continue;
			}

			// Sort vertex lists by original mesh index for Dompierre conformant diagonal selection!
			std::sort( posV.begin(), posV.begin() + static_cast<std::ptrdiff_t>( nPos ) );
			std::sort( negV.begin(), negV.begin() + static_cast<std::ptrdiff_t>( nNeg ) );

			// Case A: (1, 3, 0) or (3, 1, 0) -> 1 -> 4 positive-volume tets!
			if ( nOn == 0u && ( nPos == 1u || nNeg == 1u ) ) {
				const int8_t soloSide = ( nPos == 1u ) ? 1 : -1;
				const int8_t triSide = static_cast<int8_t>( -soloSide );
				const uint32_t a = ( nPos == 1u ) ? posV[0] : negV[0];
				const uint32_t q0 = ( nPos == 1u ) ? negV[0] : posV[0];
				const uint32_t q1 = ( nPos == 1u ) ? negV[1] : posV[1];
				const uint32_t q2 = ( nPos == 1u ) ? negV[2] : posV[2];

				const uint32_t p0Solo = getEdgeSplit( a, q0, soloSide );
				const uint32_t p1Solo = getEdgeSplit( a, q1, soloSide );
				const uint32_t p2Solo = getEdgeSplit( a, q2, soloSide );
				const uint32_t p0Tri = getEdgeSplit( a, q0, triSide );
				const uint32_t p1Tri = getEdgeSplit( a, q1, triSide );
				const uint32_t p2Tri = getEdgeSplit( a, q2, triSide );
				if ( p0Solo == UINT32_MAX || p1Solo == UINT32_MAX || p2Solo == UINT32_MAX ||
					 p0Tri == UINT32_MAX || p1Tri == UINT32_MAX || p2Tri == UINT32_MAX ) {
					return res;
				}

				// 1 tet on solo side + 3 conformant prism tets on triple side (exact volume sum = 1.0).
				if ( !emitChildTet( tet, a, p0Solo, p1Solo, p2Solo ) ||
					 !emitChildTet( tet, p0Tri, p1Tri, p2Tri, q2 ) ||
					 !emitChildTet( tet, p0Tri, p1Tri, q1, q2 ) ||
					 !emitChildTet( tet, p0Tri, q0, q1, q2 ) ) {
					return res;
				}
				++res.cutElementCount;
				++res.splitOneToFourCount;
				continue;
			}

			// Case B: (2, 2, 0) -> 1 -> 6 positive-volume tets (3 on + side, 3 on - side)!
			if ( nOn == 0u && nPos == 2u && nNeg == 2u ) {
				const uint32_t a0 = posV[0];
				const uint32_t a1 = posV[1]; // a0 < a1
				const uint32_t b0 = negV[0];
				const uint32_t b1 = negV[1]; // b0 < b1

				const uint32_t p00Pos = getEdgeSplit( a0, b0, +1 );
				const uint32_t p01Pos = getEdgeSplit( a0, b1, +1 );
				const uint32_t p10Pos = getEdgeSplit( a1, b0, +1 );
				const uint32_t p11Pos = getEdgeSplit( a1, b1, +1 );
				const uint32_t p00Neg = getEdgeSplit( a0, b0, -1 );
				const uint32_t p01Neg = getEdgeSplit( a0, b1, -1 );
				const uint32_t p10Neg = getEdgeSplit( a1, b0, -1 );
				const uint32_t p11Neg = getEdgeSplit( a1, b1, -1 );
				if ( p00Pos == UINT32_MAX || p01Pos == UINT32_MAX || p10Pos == UINT32_MAX ||
					 p11Pos == UINT32_MAX || p00Neg == UINT32_MAX || p01Neg == UINT32_MAX ||
					 p10Neg == UINT32_MAX || p11Neg == UINT32_MAX ) {
					return res;
				}

				// Positive wedge (3 tets, diagonals to a1: exact match to Case A canonical rule).
				if ( !emitChildTet( tet, a0, a1, p00Pos, p01Pos ) ||
					 !emitChildTet( tet, a1, p00Pos, p01Pos, p10Pos ) ||
					 !emitChildTet( tet, a1, p01Pos, p10Pos, p11Pos ) ) {
					return res;
				}
				// Negative wedge (3 tets, diagonals to b1: exact volume complement summing to 1.0).
				if ( !emitChildTet( tet, b0, b1, p00Neg, p10Neg ) ||
					 !emitChildTet( tet, b1, p00Neg, p10Neg, p01Neg ) ||
					 !emitChildTet( tet, b1, p10Neg, p01Neg, p11Neg ) ) {
					return res;
				}
				++res.cutElementCount;
				++res.splitOneToSixCount;
				continue;
			}

			// Case C: (1, 1, 2) -> 1 -> 2 tets.
			if ( nOn == 2u && nPos == 1u && nNeg == 1u ) {
				if ( !ensureOnPlaneSplit( onV[0] ) || !ensureOnPlaneSplit( onV[1] ) ) {
					return res;
				}
				const uint32_t ePos = getEdgeSplit( posV[0], negV[0], +1 );
				const uint32_t eNeg = getEdgeSplit( posV[0], negV[0], -1 );
				if ( ePos == UINT32_MAX || eNeg == UINT32_MAX ) {
					return res;
				}
				if ( !emitChildTet( tet, posV[0], onPlanePos_[onV[0]], onPlanePos_[onV[1]], ePos ) ||
					 !emitChildTet( tet, negV[0], onPlaneNeg_[onV[0]], onPlaneNeg_[onV[1]], eNeg ) ) {
					return res;
				}
				++res.cutElementCount;
				continue;
			}

			// Case D: (1, 2, 1) or (2, 1, 1) -> 1 -> 3 tets.
			if ( nOn == 1u ) {
				if ( !ensureOnPlaneSplit( onV[0] ) ) {
					return res;
				}
				const int8_t soloSide = ( nPos == 1u ) ? 1 : -1;
				const int8_t pairSide = static_cast<int8_t>( -soloSide );
				const uint32_t a = ( nPos == 1u ) ? posV[0] : negV[0];
				const uint32_t b0 = ( nPos == 1u ) ? negV[0] : posV[0];
				const uint32_t b1 = ( nPos == 1u ) ? negV[1] : posV[1]; // b0 < b1
				const uint32_t cSolo = ( soloSide > 0 ) ? onPlanePos_[onV[0]] : onPlaneNeg_[onV[0]];
				const uint32_t cPair = ( pairSide > 0 ) ? onPlanePos_[onV[0]] : onPlaneNeg_[onV[0]];
				const uint32_t e0Solo = getEdgeSplit( a, b0, soloSide );
				const uint32_t e1Solo = getEdgeSplit( a, b1, soloSide );
				const uint32_t e0Pair = getEdgeSplit( a, b0, pairSide );
				const uint32_t e1Pair = getEdgeSplit( a, b1, pairSide );
				if ( e0Solo == UINT32_MAX || e1Solo == UINT32_MAX || e0Pair == UINT32_MAX ||
					 e1Pair == UINT32_MAX ) {
					return res;
				}
				if ( !emitChildTet( tet, a, cSolo, e0Solo, e1Solo ) ||
					 !emitChildTet( tet, cPair, b0, b1, e0Pair ) ||
					 !emitChildTet( tet, cPair, b1, e0Pair, e1Pair ) ) {
					return res;
				}
				++res.cutElementCount;
				continue;
			}
		}

		mesh.tets.assign( scratchTets_.begin(), scratchTets_.end() );
		res.measureAfter = mesh.totalSignedVolume();
		res.minElementMeasureAfter = mesh.minSignedVolume();
		res.connectedComponentsAfter = countTetComponents( mesh );
		res.succeeded = true;
		return res;
	}
};

// ============================================================================
// Merged Metal 3.1 Source Loader & Optional Objective-C++ GPU Runner
// ============================================================================
[[nodiscard]] inline std::string loadMergedHyperelasticFemMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) -> std::string {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "HyperelasticFem: missing Metal source " + p.string() );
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
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.metal" );
	return merged;
}

#ifdef __OBJC__
class HyperelasticFemGpuRunner {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pEvalTets_ = nil;
	id<MTLComputePipelineState> pIntegrateNodes_ = nil;

	id<MTLBuffer> bufNodes_ = nil;
	id<MTLBuffer> bufTets_ = nil;
	id<MTLBuffer> bufMaterials_ = nil;
	id<MTLBuffer> bufPlastic_ = nil;
	id<MTLBuffer> bufForces_ = nil;
	id<MTLBuffer> bufIncOffsets_ = nil;
	id<MTLBuffer> bufIncEntries_ = nil;

	HyperelasticFemAndDynamicSlicingConfig cfg_{};
	bool initialized_ = false;

public:
	HyperelasticFemGpuRunner() = default;

	bool initialize( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
					 const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = false;
		if ( !cfg_.enabled || gpu == nil || queue == nil || lib == nil ) {
			return !cfg_.enabled;
		}
		gpu_ = gpu;
		queue_ = queue;

		NSError* err = nil;
		id<MTLFunction> fnEval = [lib newFunctionWithName:@"femEvalTetStressAndForces"];
		id<MTLFunction> fnInt = [lib newFunctionWithName:@"femIntegrateNodes"];
		if ( fnEval == nil || fnInt == nil ) {
			return false;
		}
		pEvalTets_ = [gpu_ newComputePipelineStateWithFunction:fnEval error:&err];
		pIntegrateNodes_ = [gpu_ newComputePipelineStateWithFunction:fnInt error:&err];
		if ( pEvalTets_ == nil || pIntegrateNodes_ == nil ) {
			return false;
		}

		const MTLResourceOptions opts = MTLResourceStorageModeShared;
		bufNodes_ = [gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxNodes ) * sizeof( FemNodeGpu )
									  options:opts];
		bufTets_ = [gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxTets ) * sizeof( FemTetTopologyGpu )
									 options:opts];
		bufMaterials_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxMaterials ) * sizeof( FemMaterialGpu )
							  options:opts];
		bufPlastic_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxTets ) * sizeof( FemTetPlasticStateGpu )
							  options:opts];
		bufForces_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxTets ) * sizeof( FemTetForceOutputGpu )
							  options:opts];
		bufIncOffsets_ =
			[gpu_ newBufferWithLength:( static_cast<size_t>( cfg_.maxNodes ) + 1u ) * sizeof( uint32_t )
							  options:opts];
		bufIncEntries_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxTets ) * 4u * sizeof( FemNodeIncidentEntryGpu )
							  options:opts];

		initialized_ = ( bufNodes_ != nil && bufTets_ != nil && bufMaterials_ != nil && bufPlastic_ != nil &&
						 bufForces_ != nil && bufIncOffsets_ != nil && bufIncEntries_ != nil );
		return initialized_;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	void uploadFromSolver( const HyperelasticFemSolver& solver ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		if ( !solver.nodes().empty() ) {
			std::memcpy( bufNodes_.contents, solver.nodes().data(), solver.nodes().size() * sizeof( FemNodeGpu ) );
		}
		if ( !solver.tets().empty() ) {
			std::memcpy( bufTets_.contents, solver.tets().data(),
						 solver.tets().size() * sizeof( FemTetTopologyGpu ) );
		}
		if ( !solver.materials().empty() ) {
			std::memcpy( bufMaterials_.contents, solver.materials().data(),
						 solver.materials().size() * sizeof( FemMaterialGpu ) );
		}
		if ( !solver.plasticStates().empty() ) {
			std::memcpy( bufPlastic_.contents, solver.plasticStates().data(),
						 solver.plasticStates().size() * sizeof( FemTetPlasticStateGpu ) );
		}
		if ( !solver.incidentOffsets().empty() ) {
			std::memcpy( bufIncOffsets_.contents, solver.incidentOffsets().data(),
						 solver.incidentOffsets().size() * sizeof( uint32_t ) );
		}
		if ( !solver.incidentEntries().empty() ) {
			std::memcpy( bufIncEntries_.contents, solver.incidentEntries().data(),
						 solver.incidentEntries().size() * sizeof( FemNodeIncidentEntryGpu ) );
		}
	}

	// Non-blocking fused single-encoder GPU FEM step (1 MTLComputeCommandEncoder + buffer barrier).
	bool encodeStepGpu( id<MTLCommandBuffer> cmd, const FemSimParamsGpu& params, bool integrateNodes ) const noexcept {
		if ( !initialized_ || cmd == nil || params.tetCount == 0u ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		{
			[enc setComputePipelineState:pEvalTets_];
			[enc setBuffer:bufNodes_ offset:0u atIndex:0u];
			[enc setBuffer:bufTets_ offset:0u atIndex:1u];
			[enc setBuffer:bufMaterials_ offset:0u atIndex:2u];
			[enc setBuffer:bufPlastic_ offset:0u atIndex:3u];
			[enc setBuffer:bufForces_ offset:0u atIndex:4u];
			[enc setBytes:&params length:sizeof( params ) atIndex:5u];
			const NSUInteger rawTg = std::min<NSUInteger>( 256u, pEvalTets_.maxTotalThreadsPerThreadgroup );
			const NSUInteger tg = std::max<NSUInteger>( 32u, ( rawTg / 32u ) * 32u );
			const NSUInteger groups = ( static_cast<NSUInteger>( params.tetCount ) + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		}
		if ( integrateNodes && params.nodeCount > 0u ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			[enc setComputePipelineState:pIntegrateNodes_];
			[enc setBuffer:bufNodes_ offset:0u atIndex:0u];
			[enc setBuffer:bufIncOffsets_ offset:0u atIndex:1u];
			[enc setBuffer:bufIncEntries_ offset:0u atIndex:2u];
			[enc setBuffer:bufForces_ offset:0u atIndex:3u];
			[enc setBytes:&params length:sizeof( params ) atIndex:4u];
			const NSUInteger rawTg = std::min<NSUInteger>( 256u, pIntegrateNodes_.maxTotalThreadsPerThreadgroup );
			const NSUInteger tg = std::max<NSUInteger>( 32u, ( rawTg / 32u ) * 32u );
			const NSUInteger groups = ( static_cast<NSUInteger>( params.nodeCount ) + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		}
		[enc endEncoding];
		return true;
	}

	bool dispatchStep( const FemSimParamsGpu& params, bool integrateNodes ) noexcept {
		if ( !initialized_ || params.tetCount == 0u ) {
			return false;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil || !encodeStepGpu( cmd, params, integrateNodes ) ) {
			return false;
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		return cmd.status == MTLCommandBufferStatusCompleted;
	}

	bool stepGpu( const FemSimParamsGpu& params, bool integrateNodes = true ) noexcept {
		return dispatchStep( params, integrateNodes );
	}

	void downloadToSolver( HyperelasticFemSolver& solver ) const noexcept {
		if ( !initialized_ ) {
			return;
		}
		if ( !solver.nodes().empty() ) {
			std::memcpy( solver.nodes().data(), bufNodes_.contents, solver.nodes().size() * sizeof( FemNodeGpu ) );
		}
		if ( !solver.plasticStates().empty() ) {
			std::memcpy( solver.plasticStates().data(), bufPlastic_.contents,
						 solver.plasticStates().size() * sizeof( FemTetPlasticStateGpu ) );
		}
		if ( !solver.tetForces().empty() ) {
			std::memcpy( solver.tetForces().data(), bufForces_.contents,
						 solver.tetForces().size() * sizeof( FemTetForceOutputGpu ) );
		}
	}
};
#endif // __OBJC__

} // namespace engine::physics::frontier
