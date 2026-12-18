#pragma once

#include "Engine/Biomechanics/GpuMuscleFasciaSkin.h"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::biomechanics {

using engine::core::V3;

// ============================================================================
// Host-Side Controller, Exact CPU Reference Evaluator & Neural LOD Training
// Bridge for 40-Core Metal Volumetric Muscle/Fascia/Skin-Sliding Pipeline
//
// Strictly opt-in composable (0 heap bytes unattached), zero arbitrary hard
// caps (dynamic capacities from `gpu_muscle_fascia_skin_config.json`), exact
// CPU <-> 40-Core Metal GPU numerical parity, and direct delta export into
// `engine::rigging::frontier::NeuralTissueTrainer::fit(...)`!
// ============================================================================

struct GpuMuscleFasciaSkinConfig {
	uint32_t initialVertexCapacity = 65536u;
	uint32_t maxVertices = 0u; // 0 = unbounded
	uint32_t initialCompartmentCapacity = 256u;
	uint32_t maxCompartments = 0u; // 0 = unbounded
	uint32_t initialLandmarkCapacity = 64u;
	uint32_t maxLandmarks = 0u; // 0 = unbounded
	uint32_t contactSolverIterations = 4u;
	float contactMarginCm = 0.05f;
	float contactOvalizationMax = 0.45f;
	float muscleBulgeGain = 1.0f;
	float tendonRidgeGain = 1.0f;
	float tendonRidgeSharpness = 0.28f;
	float boneSlideMobilityGain = 1.0f;
	float minDermisClearanceCm = 0.22f;
	float wrinkleCompressRange = 0.16f;
	float wrinkleStretchRange = 0.20f;
	float normalRecomputeBlend = 0.85f;
	float vascularBlushGain = 1.0f;
	bool enableVolumeBulge = true;
	bool enableTendonPop = true;
	bool enableTissueContact = true;
	bool enableBoneSkinSlide = true;
	bool enableEdgeStrainWrinkles = true;
	uint32_t threadgroupSize = 256u;

	[[nodiscard]] static engine::core::ConfigResult<GpuMuscleFasciaSkinConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GpuMuscleFasciaSkinConfig c{};
		c.initialVertexCapacity = r.requireUintAtLeast( "initial_vertex_capacity", 0u );
		c.maxVertices = r.requireUintAtLeast( "max_vertices", 0u );
		c.initialCompartmentCapacity = r.requireUintAtLeast( "initial_compartment_capacity", 0u );
		c.maxCompartments = r.requireUintAtLeast( "max_compartments", 0u );
		c.initialLandmarkCapacity = r.requireUintAtLeast( "initial_landmark_capacity", 0u );
		c.maxLandmarks = r.requireUintAtLeast( "max_landmarks", 0u );
		c.contactSolverIterations = r.requireUint( "contact_solver_iterations", 1u, 32u );
		c.contactMarginCm = r.requireFloat( "contact_margin_cm", 0.0f, 5.0f );
		c.contactOvalizationMax = r.requireFloat( "contact_ovalization_max", 0.0f, 0.48f );
		c.muscleBulgeGain = r.requireFloat( "muscle_bulge_gain", 0.0f, 5.0f );
		c.tendonRidgeGain = r.requireFloat( "tendon_ridge_gain", 0.0f, 5.0f );
		c.tendonRidgeSharpness = r.requireFloat( "tendon_ridge_sharpness", 0.08f, 1.5f );
		c.boneSlideMobilityGain = r.requireFloat( "bone_slide_mobility_gain", 0.0f, 3.0f );
		c.minDermisClearanceCm = r.requireFloat( "min_dermis_clearance_cm", 0.01f, 3.0f );
		c.wrinkleCompressRange = r.requireFloat( "wrinkle_compress_range", 0.01f, 0.9f );
		c.wrinkleStretchRange = r.requireFloat( "wrinkle_stretch_range", 0.01f, 2.0f );
		c.normalRecomputeBlend = r.requireFloat( "normal_recompute_blend", 0.0f, 1.0f );
		c.vascularBlushGain = r.requireFloat( "vascular_blush_gain", 0.0f, 4.0f );
		c.enableVolumeBulge = r.requireBool( "enable_volume_bulge" );
		c.enableTendonPop = r.requireBool( "enable_tendon_pop" );
		c.enableTissueContact = r.requireBool( "enable_tissue_contact" );
		c.enableBoneSkinSlide = r.requireBool( "enable_bone_skin_slide" );
		c.enableEdgeStrainWrinkles = r.requireBool( "enable_edge_strain_wrinkles" );
		c.threadgroupSize = r.requirePowerOfTwoUint( "threadgroup_size", 32u, 1024u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GpuMuscleFasciaSkinConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GpuMuscleFasciaSkinConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuMuscleFasciaSkinConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuMuscleFasciaSkinConfig>( "Biomechanics/GpuMuscleFasciaSkin" );
	}
};

struct TissueContactDiagnostics {
	uint32_t overlappingPairsBefore = 0u;
	uint32_t overlappingPairsAfter = 0u;
	float maxPenetrationBeforeCm = 0.0f;
	float maxPenetrationAfterCm = 0.0f;
};

// Direct NeuralTissueDeformer training sample exported from live volumetric muscle/fascia/skin output!
struct NeuralLodTrainingExport {
	uint32_t vertexCount = 0u;
	uint32_t featureDim = 0u;
	std::vector<float> poseMuscleFeatures{}; // Compact driver feature vector (muscle activations + strains)
	std::vector<V3> vertexDeltasCm{};		 // Per-vertex displacement (outPos - posedPos) in cm
};

class GpuMuscleFasciaSkinSystem {
	GpuMuscleFasciaSkinConfig cfg_{};

public:
	GpuMuscleFasciaSkinSystem() noexcept = default;
	explicit GpuMuscleFasciaSkinSystem( const GpuMuscleFasciaSkinConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] const GpuMuscleFasciaSkinConfig& config() const noexcept { return cfg_; }
	void setConfig( const GpuMuscleFasciaSkinConfig& cfg ) noexcept { cfg_ = cfg; }

	// Packs up to 4 muscle compartment bindings into compact 16-byte BioUint4 (0 heap allocations!),
	// compacting valid entries to the front sorted by descending weight.
	[[nodiscard]] static BioUint4 packMuscleBindings( const uint16_t indices[4],
													  const float weights[4] ) noexcept {
		uint16_t cIdx[4]{ uint16_t( kGpuBioInvalidMuscle16 ), uint16_t( kGpuBioInvalidMuscle16 ),
						  uint16_t( kGpuBioInvalidMuscle16 ), uint16_t( kGpuBioInvalidMuscle16 ) };
		float cW[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
		uint32_t count = 0u;
		float wSum = 0.0f;
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			if ( indices[k] != kGpuBioInvalidMuscle16 && std::isfinite( weights[k] ) && weights[k] > 1e-6f ) {
				cIdx[count] = indices[k];
				cW[count] = weights[k];
				wSum += weights[k];
				++count;
			}
		}
		for ( uint32_t i = 0u; i < count; ++i ) {
			for ( uint32_t j = i + 1u; j < count; ++j ) {
				if ( cW[j] > cW[i] ) {
					std::swap( cW[i], cW[j] );
					std::swap( cIdx[i], cIdx[j] );
				}
			}
		}
		const float inv = ( wSum > 1e-6f ) ? ( 1.0f / wSum ) : 0.0f;
		auto toU16 = [&]( uint32_t k ) noexcept -> uint32_t {
			if ( k >= count || cW[k] <= 1e-6f ) {
				return 0u;
			}
			const float n = std::clamp( cW[k] * inv, 0.0f, 1.0f );
			return uint32_t( std::clamp( std::lround( n * 65535.0f ), 0L, 65535L ) );
		};
		return BioUint4{
			uint32_t( cIdx[0] ) | ( uint32_t( cIdx[1] ) << 16u ),
			uint32_t( cIdx[2] ) | ( uint32_t( cIdx[3] ) << 16u ),
			toU16( 0u ) | ( toU16( 1u ) << 16u ),
			toU16( 2u ) | ( toU16( 3u ) << 16u ),
		};
	}

	// Builds GPU dispatch uniforms directly from mirrored config & live buffer sizes.
	[[nodiscard]] GpuBioDispatchParams
	buildDispatchParams( uint32_t vertexCount, uint32_t compartmentCount, uint32_t landmarkCount,
						 float globalPhysiologyBlush01 = 0.0f ) const noexcept {
		GpuBioDispatchParams p{};
		p.vertexCount = ( cfg_.maxVertices > 0u ) ? std::min( vertexCount, cfg_.maxVertices ) : vertexCount;
		p.compartmentCount = ( cfg_.maxCompartments > 0u ) ? std::min( compartmentCount, cfg_.maxCompartments )
														   : compartmentCount;
		p.landmarkCount =
			( cfg_.maxLandmarks > 0u ) ? std::min( landmarkCount, cfg_.maxLandmarks ) : landmarkCount;
		p.contactIteration = 0u;
		p.contactMarginCm = cfg_.contactMarginCm;
		p.contactOvalizationMax = cfg_.contactOvalizationMax;
		p.muscleBulgeGain = cfg_.muscleBulgeGain;
		p.tendonRidgeGain = cfg_.tendonRidgeGain;
		p.tendonRidgeSharpness = cfg_.tendonRidgeSharpness;
		p.boneSlideMobilityGain = cfg_.boneSlideMobilityGain;
		p.minDermisClearanceCm = cfg_.minDermisClearanceCm;
		p.wrinkleCompressRange = cfg_.wrinkleCompressRange;
		p.wrinkleStretchRange = cfg_.wrinkleStretchRange;
		p.normalRecomputeBlend = cfg_.normalRecomputeBlend;
		p.vascularBlushGain = cfg_.vascularBlushGain;
		p.globalPhysiologyBlush01 = std::clamp( globalPhysiologyBlush01, 0.0f, 1.0f );
		p.flags = 0u;
		p.contactSolverIterations = std::max( 1u, cfg_.contactSolverIterations );
		if ( cfg_.enableVolumeBulge ) {
			p.flags |= GpuBioFlagVolumeBulge;
		}
		if ( cfg_.enableTendonPop ) {
			p.flags |= GpuBioFlagTendonPop;
		}
		if ( cfg_.enableTissueContact ) {
			p.flags |= GpuBioFlagTissueContact;
		}
		if ( cfg_.enableBoneSkinSlide ) {
			p.flags |= GpuBioFlagBoneSkinSlide;
		}
		if ( cfg_.enableEdgeStrainWrinkles ) {
			p.flags |= GpuBioFlagEdgeStrainWrinkles;
		}
		return p;
	}

	// Computes exact total GPU VRAM footprint in bytes for a given character workload (zero guesswork!).
	[[nodiscard]] static size_t computeRequiredGpuVramBytes( uint32_t vertexCount, uint32_t compartmentCount,
															 uint32_t landmarkCount ) noexcept {
		return size_t( vertexCount ) * ( sizeof( GpuBioSkinVertexInput ) + sizeof( GpuBioSkinTopology ) +
										 sizeof( GpuBioSkinVertexOutput ) ) +
			   size_t( compartmentCount ) * sizeof( GpuMuscleCapsuleState ) * 2u + // ping-pong contact buffers
			   size_t( std::max( 1u, landmarkCount ) ) * sizeof( GpuBoneLandmark ) +
			   sizeof( GpuBioDispatchParams );
	}

	// Zero-allocation bridge packing Pillar 1 (MusculotendonRig) + Pillar 2 (PhysiologyExertionSystem)
	// live states directly into GPU muscle capsule structs!
	static uint32_t packCapsulesFromSimulation( const MusculotendonRig& rig,
												const PhysiologyExertionSystem* phys,
												std::span<GpuMuscleCapsuleState> outCapsules ) noexcept {
		const auto defs = rig.muscleDefs();
		const auto states = rig.muscleStates();
		const uint32_t count = uint32_t( std::min( { defs.size(), states.size(), outCapsules.size() } ) );
		const auto physRegions = ( phys != nullptr ) ? &phys->state().regionSignals : nullptr;

		for ( uint32_t i = 0u; i < count; ++i ) {
			const MusculotendonDef& def = defs[i];
			const MusculotendonState& st = states[i];

			float blush = 0.0f;
			if ( physRegions != nullptr ) {
				const uint32_t sr =
					( def.region == AnatomicalRegion::NeckHead )
						? 0u
						: ( def.region == AnatomicalRegion::ShoulderArm
								? 1u
								: ( def.region == AnatomicalRegion::ForearmHand
										? 2u
										: ( def.region == AnatomicalRegion::Trunk ? 3u : 4u ) ) );
				blush = ( *physRegions )[sr].vascularBlush01;
			}

			// Use wrapped tangent endpoints when wrapped over bone, otherwise origin -> insertion.
			const V3 p0 = st.effectiveOriginCm;
			const V3 p1 = st.effectiveInsertionCm;
			GpuMuscleCapsuleState cap{};
			cap.p0AndRestRadiusCm = BioVec4{ p0.x, p0.y, p0.z, def.restBellyRadiusCm };
			cap.p1AndLiveRadiusCm = BioVec4{ p1.x, p1.y, p1.z, st.liveBellyRadiusCm };
			cap.physState = BioVec4{ st.activation01, st.fiberStrain, st.tendonTension01,
									 std::clamp( 1.0f - def.tendonDistalFraction, 0.25f, 0.90f ) };
			cap.tissueParams = BioVec4{ def.tissueCompliance01, def.isTendonProminent ? 0.55f : 0.22f, blush,
										rig.config().stylizationBulgeGain };
			cap.contactNormalAndOval = BioVec4{ 0.f, 0.f, 0.f, 0.f };
			const uint32_t regIdx = uint32_t( def.region ) & 7u;
			uint32_t regionBit = 0u;
			if ( p0.y < -1.5f && p1.y < -1.5f ) {
				regionBit = 1u << regIdx;
			} else if ( p0.y > 1.5f && p1.y > 1.5f ) {
				regionBit = 1u << ( regIdx + 8u );
			} else {
				regionBit = ( 1u << regIdx ) | ( 1u << ( regIdx + 8u ) );
			}
			uint32_t flags = GpuMuscleFlagAllowContactResolve;
			if ( def.isTendonProminent ) {
				flags |= GpuMuscleFlagTendonProminent;
			}
			cap.meta = BioUint4{ def.compartmentId, uint32_t( def.region ), regionBit, flags };
			outCapsules[i] = cap;
		}
		return count;
	}

	// Measures exact worst-case inter-compartment penetration across a capsule array.
	static void measureCapsulePenetration( std::span<const GpuMuscleCapsuleState> capsules,
										   float contactMarginCm, uint32_t& outOverlapPairs,
										   float& outMaxPenCm ) noexcept {
		outOverlapPairs = 0u;
		outMaxPenCm = 0.0f;
		const size_t n = capsules.size();
		for ( size_t i = 0u; i < n; ++i ) {
			if ( ( capsules[i].meta.w & GpuMuscleFlagAllowContactResolve ) == 0u ) {
				continue;
			}
			const BioVec3 a0{ capsules[i].p0AndRestRadiusCm.x, capsules[i].p0AndRestRadiusCm.y,
							  capsules[i].p0AndRestRadiusCm.z };
			const BioVec3 a1{ capsules[i].p1AndLiveRadiusCm.x, capsules[i].p1AndLiveRadiusCm.y,
							  capsules[i].p1AndLiveRadiusCm.z };
			const float rA = std::max( 0.05f, capsules[i].p1AndLiveRadiusCm.w );
			for ( size_t j = i + 1u; j < n; ++j ) {
				if ( ( capsules[j].meta.w & GpuMuscleFlagAllowContactResolve ) == 0u ) {
					continue;
				}
				if ( ( capsules[i].meta.z & capsules[j].meta.z ) == 0u ) {
					continue;
				}
				const BioVec3 b0{ capsules[j].p0AndRestRadiusCm.x, capsules[j].p0AndRestRadiusCm.y,
								  capsules[j].p0AndRestRadiusCm.z };
				const BioVec3 b1{ capsules[j].p1AndLiveRadiusCm.x, capsules[j].p1AndLiveRadiusCm.y,
								  capsules[j].p1AndLiveRadiusCm.z };
				const float rB = std::max( 0.05f, capsules[j].p1AndLiveRadiusCm.w );
				BioVec3 cA{}, cB{};
				gpu_bio_detail::closestPointsSegmentSegment( a0, a1, b0, b1, cA, cB );
				const BioVec3 diff = cA - cB;
				const float dist = gpu_bio_detail::bLen3( diff );
				const BioVec3 fallbackDir = ( i < j ) ? BioVec3{ 1.f, 0.f, 0.f } : BioVec3{ -1.f, 0.f, 0.f };
				const BioVec3 contactN = ( dist > 1e-3f ) ? ( diff * ( 1.f / dist ) ) : fallbackDir;
				const float rAEff = gpu_bio_detail::evalOvalizedCrossSectionRadius(
					rA, contactN, capsules[i].contactNormalAndOval );
				const float rBEff = gpu_bio_detail::evalOvalizedCrossSectionRadius(
					rB, contactN, capsules[j].contactNormalAndOval );
				const float pen = ( rAEff + rBEff + contactMarginCm ) - dist;
				if ( pen > 1e-4f ) {
					++outOverlapPairs;
					outMaxPenCm = std::max( outMaxPenCm, pen );
				}
			}
		}
	}

	// Exact CPU Reference Pass 1 (matches `gpuResolveMuscleContactsKernel` bit-for-bit!).
	TissueContactDiagnostics resolveMuscleContactsCpu( std::span<const GpuMuscleCapsuleState> inCapsules,
													   std::span<GpuMuscleCapsuleState> pingBuf,
													   std::span<GpuMuscleCapsuleState> outResolved,
													   const GpuBioDispatchParams& params ) const noexcept {
		TissueContactDiagnostics diag{};
		const uint32_t n = uint32_t( std::min(
			{ inCapsules.size(), pingBuf.size(), outResolved.size(), size_t( params.compartmentCount ) } ) );
		if ( n == 0u ) {
			return diag;
		}
		measureCapsulePenetration( inCapsules.subspan( 0u, n ), params.contactMarginCm,
								   diag.overlappingPairsBefore, diag.maxPenetrationBeforeCm );

		for ( uint32_t i = 0u; i < n; ++i ) {
			pingBuf[i] = inCapsules[i];
		}
		if ( ( params.flags & GpuBioFlagTissueContact ) == 0u ) {
			for ( uint32_t i = 0u; i < n; ++i ) {
				outResolved[i] = inCapsules[i];
			}
			diag.overlappingPairsAfter = diag.overlappingPairsBefore;
			diag.maxPenetrationAfterCm = diag.maxPenetrationBeforeCm;
			return diag;
		}

		const uint32_t iters = std::max( 1u, params.contactSolverIterations );
		const GpuMuscleCapsuleState* src = pingBuf.data();
		GpuMuscleCapsuleState* dst = outResolved.data();
		for ( uint32_t it = 0u; it < iters; ++it ) {
			for ( uint32_t i = 0u; i < n; ++i ) {
				dst[i] = gpu_bio_detail::resolveSingleCapsuleContactIter( i, src, n, params.contactMarginCm,
																		  params.contactOvalizationMax );
			}
			if ( it + 1u < iters ) {
				for ( uint32_t i = 0u; i < n; ++i ) {
					pingBuf[i] = dst[i];
				}
				src = pingBuf.data();
				dst = outResolved.data();
			}
		}

		measureCapsulePenetration( outResolved.subspan( 0u, n ), params.contactMarginCm,
								   diag.overlappingPairsAfter, diag.maxPenetrationAfterCm );
		return diag;
	}

	// Exact CPU Reference Pass 2 (matches `gpuDeformMuscleFasciaSkinKernel` vertex-for-vertex!).
	static void deformSkinCpu( std::span<const GpuBioSkinVertexInput> inVerts,
							   std::span<const GpuBioSkinTopology> inTopo,
							   std::span<const GpuMuscleCapsuleState> resolvedCapsules,
							   std::span<const GpuBoneLandmark> landmarks,
							   std::span<GpuBioSkinVertexOutput> outVerts,
							   const GpuBioDispatchParams& p ) noexcept {
		using namespace gpu_bio_detail;
		const uint32_t nVerts =
			uint32_t( std::min( { inVerts.size(), inTopo.size(), outVerts.size(), size_t( p.vertexCount ) } ) );
		GpuBioDispatchParams localP = p;
		localP.vertexCount = nVerts;
		localP.compartmentCount = uint32_t( std::min( size_t( p.compartmentCount ), resolvedCapsules.size() ) );
		localP.landmarkCount = uint32_t( std::min( size_t( p.landmarkCount ), landmarks.size() ) );
		const GpuMuscleCapsuleState* capPtr = resolvedCapsules.empty() ? nullptr : resolvedCapsules.data();
		const GpuBoneLandmark* lmPtr = landmarks.empty() ? nullptr : landmarks.data();

		for ( uint32_t vid = 0u; vid < nVerts; ++vid ) {
			const GpuBioSkinVertexInput v = inVerts[vid];
			const GpuBioSkinTopology topo = inTopo[vid];
			const BioVec3 baseNorm = bSafeNormalize(
				BioVec3{ v.posedNormAndSlideMask.x, v.posedNormAndSlideMask.y, v.posedNormAndSlideMask.z },
				BioVec3{ 0.f, 0.f, 1.f } );

			BioVec3 defPos{ 0.f, 0.f, 0.f };
			float blush = 0.f, tendonPop = 0.f, boneSlideCm = 0.f, bulgeCm = 0.f;
			deformBioSkinVertexCore( v, topo, capPtr, lmPtr, localP, defPos, blush, tendonPop, boneSlideCm,
									 bulgeCm );

			float microStrain = 1.f;
			float wrinkle = 0.f;
			BioVec3 defNorm = baseNorm;
			const bool hasA = ( topo.neighborA < nVerts && topo.restLenA > 1e-5f );
			const bool hasB = ( topo.neighborB < nVerts && topo.restLenB > 1e-5f );

			if ( ( localP.flags & GpuBioFlagEdgeStrainWrinkles ) != 0u && ( hasA || hasB ) ) {
				BioVec3 posA = defPos;
				BioVec3 posB = defPos;
				float strainSum = 0.f;
				float strainCnt = 0.f;
				if ( hasA ) {
					float d1 = 0.f, d2 = 0.f, d3 = 0.f, d4 = 0.f;
					deformBioSkinVertexCore( inVerts[topo.neighborA], inTopo[topo.neighborA], capPtr, lmPtr,
											 localP, posA, d1, d2, d3, d4 );
					strainSum += bLen3( posA - defPos ) / topo.restLenA;
					strainCnt += 1.f;
				}
				if ( hasB ) {
					float d1 = 0.f, d2 = 0.f, d3 = 0.f, d4 = 0.f;
					deformBioSkinVertexCore( inVerts[topo.neighborB], inTopo[topo.neighborB], capPtr, lmPtr,
											 localP, posB, d1, d2, d3, d4 );
					strainSum += bLen3( posB - defPos ) / topo.restLenB;
					strainCnt += 1.f;
				}
				if ( strainCnt > 0.f ) {
					microStrain = strainSum / strainCnt;
					wrinkle =
						evalBioWrinkleFromStrain( microStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
				}
				if ( hasA && hasB ) {
					defNorm =
						recomputeDeformedBioNormal( baseNorm, defPos, posA, posB, p.normalRecomputeBlend );
				}
			}

			outVerts[vid].posAndMicroStrain = BioVec4{ defPos.x, defPos.y, defPos.z, microStrain };
			outVerts[vid].normAndWrinkle = BioVec4{ defNorm.x, defNorm.y, defNorm.z, wrinkle };
			outVerts[vid].surfaceSignals = BioVec4{ blush, tendonPop, boneSlideCm, bulgeCm };
		}
	}

	// Neural LOD Bridge: exports posed vertex deltas & driver features directly compatible with
	// `engine::rigging::frontier::NeuralTissueTrainer::fit(...)`!
	static void exportNeuralTrainingDeltas( std::span<const GpuBioSkinVertexInput> posedVerts,
											std::span<const GpuBioSkinVertexOutput> deformedVerts,
											std::span<const GpuMuscleCapsuleState> capsules,
											uint32_t maxDriverMuscles, std::vector<float>& outAppendFeatures,
											std::vector<V3>& outAppendDeltasCm ) {
		const size_t nVerts = std::min( posedVerts.size(), deformedVerts.size() );
		const size_t nDrivers = std::min<size_t>( capsules.size(), std::max( 1u, maxDriverMuscles ) );
		outAppendFeatures.reserve( outAppendFeatures.size() + nDrivers * 2u );
		for ( size_t m = 0u; m < nDrivers; ++m ) {
			outAppendFeatures.push_back( capsules[m].physState.x ); // activation01
			outAppendFeatures.push_back( capsules[m].physState.y ); // fiberStrain
		}
		outAppendDeltasCm.reserve( outAppendDeltasCm.size() + nVerts );
		for ( size_t v = 0u; v < nVerts; ++v ) {
			const BioVec4 pIn = posedVerts[v].posedPosAndThicknessCm;
			const BioVec4 pOut = deformedVerts[v].posAndMicroStrain;
			outAppendDeltasCm.push_back( V3{ pOut.x - pIn.x, pOut.y - pIn.y, pOut.z - pIn.z } );
		}
	}
};

} // namespace engine::biomechanics
