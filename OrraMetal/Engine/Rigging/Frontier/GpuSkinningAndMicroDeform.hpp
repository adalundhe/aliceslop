#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.h"
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::rigging::frontier {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// Host-Side Controller & Exact CPU Reference Evaluator for 40-Core Metal
// Hybrid DQS/LBS + Sparse RBF + Self-Contact Bulge & Edge-Strain Skinning
//
// Zero hardcoded 4-influence or 256-bone ceilings: all capacities load from
// `gpu_skinning_and_micro_deform_config.json` and scale smoothly upward!
// ============================================================================

struct GpuSkinningAndMicroDeformConfig {
	uint32_t maxBones = 512u;
	uint32_t maxBoneInfluences = 8u; // Supports 4, 8, 12, 16+ seamlessly via inline-4 + overflow slice!
	uint32_t maxContactPairs = 64u;
	uint32_t maxRbfTargets = 256u;
	float defaultDqsBlend = 1.0f;
	float selfContactOnsetDeg = 110.0f;
	float selfContactFullDeg = 145.0f;
	float defaultLateralBulgeGain = 0.52f;
	float defaultContactMarginCm = 0.15f;
	float defaultMaxBulgeCm = 2.8f;
	float contactNormalBlend = 0.72f;
	float haloWidthFraction = 0.55f;
	float wrinkleCompressRange = 0.18f;
	float wrinkleStretchRange = 0.22f;
	bool enableMultiSegmentTwist = true;
	bool enableSelfContact = true;
	bool enableEdgeStrainWrinkles = true;

	[[nodiscard]] static engine::core::ConfigResult<GpuSkinningAndMicroDeformConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GpuSkinningAndMicroDeformConfig cfg{};
		cfg.maxBones = r.requireUint( "max_bones", 1u, 65535u );
		cfg.maxBoneInfluences = r.requireUint( "max_bone_influences", 1u, 65535u );
		cfg.maxContactPairs = r.requireUint( "max_contact_pairs", 1u, 65535u );
		cfg.maxRbfTargets = r.requireUint( "max_rbf_targets", 1u, 65535u );
		cfg.defaultDqsBlend = r.requireFloat( "default_dqs_blend", 0.f, 1.f );
		cfg.selfContactOnsetDeg = r.requireFloat( "self_contact_onset_deg", 60.f, 170.f );
		cfg.selfContactFullDeg = r.requireFloat( "self_contact_full_deg", 80.f, 180.f );
		cfg.defaultLateralBulgeGain = r.requireFloat( "default_lateral_bulge_gain", 0.f, 2.f );
		cfg.defaultContactMarginCm = r.requireFloat( "default_contact_margin_cm", 0.f, 5.f );
		cfg.defaultMaxBulgeCm = r.requireFloat( "default_max_bulge_cm", 0.f, 15.f );
		cfg.contactNormalBlend = r.requireFloat( "contact_normal_blend", 0.f, 1.f );
		cfg.haloWidthFraction = r.requireFloat( "halo_width_fraction", 0.1f, 1.5f );
		cfg.wrinkleCompressRange = r.requireFloat( "wrinkle_compress_range", 0.01f, 0.9f );
		cfg.wrinkleStretchRange = r.requireFloat( "wrinkle_stretch_range", 0.01f, 2.f );
		cfg.enableMultiSegmentTwist = r.requireBool( "enable_multi_segment_twist" );
		cfg.enableSelfContact = r.requireBool( "enable_self_contact" );
		cfg.enableEdgeStrainWrinkles = r.requireBool( "enable_edge_strain_wrinkles" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GpuSkinningAndMicroDeformConfig>( std::move( st ).error() );
		return engine::core::configOk<GpuSkinningAndMicroDeformConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuSkinningAndMicroDeformConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuSkinningAndMicroDeformConfig>(
			"Rigging/Frontier/GpuSkinningAndMicroDeform" );
	}
};

struct MultiSegmentTwistSpec {
	uint32_t twistBone = 0u;
	uint32_t sourceBone = 0u;
	V3 twistAxisLocal{ 0.f, 0.f, 1.f };
	float fraction = 0.5f;
};

enum class GpuSkinPackError : uint8_t {
	None = 0,
	InvalidBoneCount = 1,
	InvalidBoneIndex = 2,
	ZeroTotalWeight = 3,
};

struct SelfContactLimbRecipe {
	uint32_t boneA = 0u;
	uint32_t boneB = 0u;
	uint32_t regionIdA = 1u;
	uint32_t regionIdB = 2u;
	V3 localTipA{ 0.f, 0.f, -20.f };
	V3 localTipB{ 0.f, 0.f, -20.f };
	float zoneRadiusCm = 12.0f;
	float contactMarginCm = 0.15f;
	float lateralBulgeGain = 0.52f;
	float maxBulgeCm = 2.8f;
};

class GpuSkinningMicroDeformSystem {
	GpuSkinningAndMicroDeformConfig cfg_{};

public:
	GpuSkinningMicroDeformSystem() = default;
	explicit GpuSkinningMicroDeformSystem( const GpuSkinningAndMicroDeformConfig& cfg ) noexcept
		: cfg_( cfg ) {}

	const GpuSkinningAndMicroDeformConfig& config() const noexcept { return cfg_; }
	void setConfig( const GpuSkinningAndMicroDeformConfig& cfg ) noexcept { cfg_ = cfg; }

	// Fast-path pack for <=4 bone influences into compact 16-byte uint4 (0 heap allocations).
	// Leaves weights at 0 when total weight <= 1e-6f (never silently remapping to bone 0).
	static SkinUint4 packSkinInfluences( const uint16_t bones[4], const float weights[4] ) noexcept {
		float wClean[4]{};
		float wSum = 0.f;
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			if ( std::isfinite( weights[k] ) && weights[k] > 1e-6f ) {
				wClean[k] = weights[k];
				wSum += weights[k];
			}
		}
		const float inv = ( wSum > 1e-6f ) ? ( 1.f / wSum ) : 0.f;
		auto toU16 = [&]( float w ) noexcept -> uint32_t {
			const float n = std::clamp( w * inv, 0.f, 1.f );
			return uint32_t( std::clamp( std::lround( n * 65535.f ), 0L, 65535L ) );
		};
		const uint32_t w0 = ( wSum > 1e-6f ) ? toU16( wClean[0] ) : 0u;
		const uint32_t w1 = ( wSum > 1e-6f ) ? toU16( wClean[1] ) : 0u;
		const uint32_t w2 = ( wSum > 1e-6f ) ? toU16( wClean[2] ) : 0u;
		const uint32_t w3 = ( wSum > 1e-6f ) ? toU16( wClean[3] ) : 0u;
		return SkinUint4{
			uint32_t( bones[0] ) | ( uint32_t( bones[1] ) << 16u ),
			uint32_t( bones[2] ) | ( uint32_t( bones[3] ) << 16u ),
			w0 | ( w1 << 16u ),
			w2 | ( w3 << 16u ),
		};
	}

	// Validated 4-bone influence packer rejecting empty palettes, invalid bone indices, or zero total weight.
	static fx::Result<SkinUint4, GpuSkinPackError>
	tryPackSkinInfluences( const uint16_t bones[4], const float weights[4], uint32_t boneCount ) noexcept {
		if ( boneCount == 0u )
			return fx::Result<SkinUint4, GpuSkinPackError>::failure( GpuSkinPackError::InvalidBoneCount );
		float wSum = 0.f;
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			if ( std::isfinite( weights[k] ) && weights[k] > 1e-6f ) {
				if ( uint32_t( bones[k] ) >= boneCount )
					return fx::Result<SkinUint4, GpuSkinPackError>::failure(
						GpuSkinPackError::InvalidBoneIndex );
				wSum += weights[k];
			}
		}
		if ( wSum <= 1e-6f )
			return fx::Result<SkinUint4, GpuSkinPackError>::failure( GpuSkinPackError::ZeroTotalWeight );
		return fx::Result<SkinUint4, GpuSkinPackError>::success( packSkinInfluences( bones, weights ) );
	}

	// Variable-influence packer supporting ARBITRARY bone influence counts (4, 8, 12, 16+ from config!):
	// Keeps top-4 weights inline inside `outVert.packedSkin` for zero-overhead common case, and appends
	// influences 4..(N-1) cleanly into `inOutOverflowPool` with slice `(extraInfOffset, extraInfCount)`.
	static void packVariableSkinInfluences( std::span<const uint16_t> bones, std::span<const float> weights,
											uint32_t maxInfluences, GpuSkinVertexInput& outVert,
											GpuSkinVertexEdgeCorr& outEdgeCorr,
											std::vector<GpuSkinInfluenceEntry>& inOutOverflowPool ) {
		const size_t rawCount = std::min( bones.size(), weights.size() );
		std::vector<std::pair<float, uint16_t>> active;
		active.reserve( rawCount );
		for ( size_t i = 0u; i < rawCount; ++i ) {
			if ( weights[i] > 1e-6f && std::isfinite( weights[i] ) )
				active.emplace_back( weights[i], bones[i] );
		}
		std::sort( active.begin(), active.end(),
				   []( const auto& a, const auto& b ) { return a.first > b.first; } );

		const size_t limit = std::max<size_t>( 1u, size_t( maxInfluences ) );
		if ( active.size() > limit )
			active.resize( limit );

		float wSum = 0.f;
		for ( const auto& p : active )
			wSum += p.first;
		const float invSum = ( wSum > 1e-6f ) ? ( 1.f / wSum ) : 0.f;
		auto quantU16 = [&]( float w ) noexcept -> uint16_t {
			const float n = std::clamp( w * invSum, 0.f, 1.f );
			return uint16_t( std::clamp( std::lround( n * 65535.f ), 0L, 65535L ) );
		};

		uint16_t inB[4]{ 0u, 0u, 0u, 0u };
		uint16_t inW[4]{ 0u, 0u, 0u, 0u };
		if ( !active.empty() && wSum > 1e-6f ) {
			const size_t nInline = std::min<size_t>( active.size(), kGpuSkinInlineInfluences );
			for ( size_t k = 0u; k < nInline; ++k ) {
				inB[k] = active[k].second;
				inW[k] = quantU16( active[k].first );
			}
		}

		outVert.packedSkin = SkinUint4{
			uint32_t( inB[0] ) | ( uint32_t( inB[1] ) << 16u ),
			uint32_t( inB[2] ) | ( uint32_t( inB[3] ) << 16u ),
			uint32_t( inW[0] ) | ( uint32_t( inW[1] ) << 16u ),
			uint32_t( inW[2] ) | ( uint32_t( inW[3] ) << 16u ),
		};

		if ( active.size() > kGpuSkinInlineInfluences ) {
			outEdgeCorr.extraInfOffset = uint32_t( inOutOverflowPool.size() );
			outEdgeCorr.extraInfCount = uint32_t( active.size() - kGpuSkinInlineInfluences );
			for ( size_t k = kGpuSkinInlineInfluences; k < active.size(); ++k ) {
				inOutOverflowPool.push_back(
					GpuSkinInfluenceEntry{ active[k].second, quantU16( active[k].first ) } );
			}
		} else {
			outEdgeCorr.extraInfOffset = 0u;
			outEdgeCorr.extraInfCount = 0u;
		}
	}

	static fx::Result<fx::Unit, GpuSkinPackError>
	tryPackVariableSkinInfluences( std::span<const uint16_t> bones, std::span<const float> weights,
								   uint32_t maxInfluences, uint32_t boneCount, GpuSkinVertexInput& outVert,
								   GpuSkinVertexEdgeCorr& outEdgeCorr,
								   std::vector<GpuSkinInfluenceEntry>& inOutOverflowPool ) {
		if ( boneCount == 0u )
			return fx::Result<fx::Unit, GpuSkinPackError>::failure( GpuSkinPackError::InvalidBoneCount );
		const size_t rawCount = std::min( bones.size(), weights.size() );
		float wSum = 0.f;
		for ( size_t i = 0u; i < rawCount; ++i ) {
			if ( std::isfinite( weights[i] ) && weights[i] > 1e-6f ) {
				if ( uint32_t( bones[i] ) >= boneCount )
					return fx::Result<fx::Unit, GpuSkinPackError>::failure(
						GpuSkinPackError::InvalidBoneIndex );
				wSum += weights[i];
			}
		}
		if ( wSum <= 1e-6f )
			return fx::Result<fx::Unit, GpuSkinPackError>::failure( GpuSkinPackError::ZeroTotalWeight );
		packVariableSkinInfluences( bones, weights, maxInfluences, outVert, outEdgeCorr, inOutOverflowPool );
		return fx::Result<fx::Unit, GpuSkinPackError>::success( fx::Unit{} );
	}

	static void quatToMat3( Quat q, float m[3][3] ) noexcept {
		q = engine::animation::quatNormalize( q );
		const float xx = q.x * q.x;
		const float yy = q.y * q.y;
		const float zz = q.z * q.z;
		const float xy = q.x * q.y;
		const float xz = q.x * q.z;
		const float yz = q.y * q.z;
		const float wx = q.w * q.x;
		const float wy = q.w * q.y;
		const float wz = q.w * q.z;
		m[0][0] = 1.f - 2.f * ( yy + zz );
		m[0][1] = 2.f * ( xy - wz );
		m[0][2] = 2.f * ( xz + wy );
		m[1][0] = 2.f * ( xy + wz );
		m[1][1] = 1.f - 2.f * ( xx + zz );
		m[1][2] = 2.f * ( yz - wx );
		m[2][0] = 2.f * ( xz - wy );
		m[2][1] = 2.f * ( yz + wx );
		m[2][2] = 1.f - 2.f * ( xx + yy );
	}

	static GpuBoneSkinTransform makeBoneTransformFromMat3( Quat skinRot, V3 skinTrans,
														   const float linear3x3[3][3] ) noexcept {
		skinRot = engine::animation::quatNormalize( skinRot );
		GpuBoneSkinTransform out{};
		skin_detail::packDualQuat( SkinVec4{ skinRot.x, skinRot.y, skinRot.z, skinRot.w },
								   SkinVec3{ skinTrans.x, skinTrans.y, skinTrans.z }, out.dqReal, out.dqDual );
		out.lbsRow0 = SkinVec4{ linear3x3[0][0], linear3x3[0][1], linear3x3[0][2], skinTrans.x };
		out.lbsRow1 = SkinVec4{ linear3x3[1][0], linear3x3[1][1], linear3x3[1][2], skinTrans.y };
		out.lbsRow2 = SkinVec4{ linear3x3[2][0], linear3x3[2][1], linear3x3[2][2], skinTrans.z };
		return out;
	}

	// Build an exact GpuBoneSkinTransform from rigid skinning rotation + translation + scale.
	static GpuBoneSkinTransform makeBoneTransform( Quat skinRot, V3 skinTrans,
												   V3 skinScale = V3{ 1.f, 1.f, 1.f } ) noexcept {
		float r[3][3]{};
		quatToMat3( skinRot, r );
		const float s[3]{ skinScale.x, skinScale.y, skinScale.z };
		float linear[3][3]{};
		for ( int i = 0; i < 3; ++i ) {
			for ( int j = 0; j < 3; ++j ) {
				linear[i][j] = r[i][j] * s[j];
			}
		}
		return makeBoneTransformFromMat3( skinRot, skinTrans, linear );
	}

	// Build GPU skinning bone palette (Model * InvBind) with optional multi-segment twist distribution (0
	// allocs).
	void buildSkinBonePalette( const SkeletonData& skel, PoseBuffer& poseInOut,
							   std::span<const MultiSegmentTwistSpec> twistSpecs,
							   std::span<GpuBoneSkinTransform> outBones ) const noexcept {
		using namespace engine::animation;
		const uint32_t n = std::min<uint32_t>(
			{ skel.boneCount(), poseInOut.boneCount, uint32_t( outBones.size() ), cfg_.maxBones } );
		if ( n == 0u )
			return;

		if ( cfg_.enableMultiSegmentTwist && !twistSpecs.empty() ) {
			for ( const auto& ts : twistSpecs ) {
				if ( ts.twistBone >= n || ts.sourceBone >= n )
					continue;
				const Quat srcDelta = quatNormalize(
					quatMul( quatConj( skel.bindRot[ts.sourceBone] ), poseInOut.localRot( ts.sourceBone ) ) );
				Quat swing{}, twist{};
				float twistAng = 0.f;
				ik_math::decomposeSwingTwist( srcDelta, ts.twistAxisLocal, swing, twist, twistAng );
				const Quat distributed =
					quatFromAxisAngle( ik_math::safeNormalize( ts.twistAxisLocal ), twistAng * ts.fraction );
				poseInOut.setLocal( ts.twistBone, poseInOut.localPos( ts.twistBone ),
									quatNormalize( quatMul( skel.bindRot[ts.twistBone], distributed ) ),
									poseInOut.localScale( ts.twistBone ) );
			}
		}

		computeModelSpaceFK( skel, poseInOut );

		const bool hasInvBind =
			( skel.invBindRot.size() >= n && skel.invBindPos.size() >= n && skel.invBindScale.size() >= n );
		for ( uint32_t b = 0u; b < n; ++b ) {
			const Quat mRot = poseInOut.modelRot( b );
			const V3 mPos = poseInOut.modelPos( b );
			const V3 mScale{ poseInOut.modelScaleX[b], poseInOut.modelScaleY[b], poseInOut.modelScaleZ[b] };
			if ( hasInvBind ) {
				const Quat mRotN = quatNormalize( mRot );
				const Quat invBindRotN = quatNormalize( skel.invBindRot[b] );
				const Quat skinRot = quatNormalize( quatMul( mRotN, invBindRotN ) );
				const V3 skinScale = mScale * skel.invBindScale[b];
				const V3 skinTrans = mPos + quatRotate( mRotN, skel.invBindPos[b] * mScale );
				float rModel[3][3]{};
				float rInvBind[3][3]{};
				quatToMat3( mRotN, rModel );
				quatToMat3( invBindRotN, rInvBind );
				const float s[3]{ skinScale.x, skinScale.y, skinScale.z };
				float linear[3][3]{};
				for ( int i = 0; i < 3; ++i ) {
					for ( int j = 0; j < 3; ++j ) {
						linear[i][j] = rModel[i][0] * s[0] * rInvBind[0][j] +
									   rModel[i][1] * s[1] * rInvBind[1][j] +
									   rModel[i][2] * s[2] * rInvBind[2][j];
					}
				}
				outBones[b] = makeBoneTransformFromMat3( skinRot, skinTrans, linear );
			} else {
				outBones[b] = makeBoneTransform( mRot, mPos, mScale );
			}
		}
	}

	// Build a GpuSelfContactPair from an explicit contact plane & anatomical parameters.
	static GpuSelfContactPair makeSelfContactPair( V3 planePointCm, V3 planeNormal, float zoneRadiusCm,
												   float activation01, uint32_t regionIdA, uint32_t regionIdB,
												   float contactMarginCm, float lateralBulgeGain,
												   float maxBulgeCm,
												   V3 preferredBulgeAxis = V3{ 0.f, 0.f, 0.f } ) noexcept {
		const V3 n = ik_math::safeNormalize( planeNormal, V3{ 0.f, 0.f, 1.f } );
		GpuSelfContactPair cp{};
		cp.planePointAndRadius = SkinVec4{ planePointCm.x, planePointCm.y, planePointCm.z, zoneRadiusCm };
		cp.planeNormalAndAct = SkinVec4{ n.x, n.y, n.z, std::clamp( activation01, 0.f, 1.f ) };
		cp.bulgeAxisAndGain =
			SkinVec4{ preferredBulgeAxis.x, preferredBulgeAxis.y, preferredBulgeAxis.z, lateralBulgeGain };
		cp.meta = SkinUint4{ regionIdA, regionIdB, skin_detail::sFloatToUintBits( contactMarginCm ),
							 skin_detail::sFloatToUintBits( maxBulgeCm ) };
		return cp;
	}

	// Automatically compute an analytical hinge self-contact pair (e.g. bicep-forearm or thigh-calf)
	// directly from a live posed skeleton when flexion angle exceeds selfContactOnsetDeg (default 110 deg)!
	GpuSelfContactPair buildLimbHingeContactPair( const PoseBuffer& pose,
												  const SelfContactLimbRecipe& recipe ) const noexcept {
		if ( recipe.boneA >= pose.boneCount || recipe.boneB >= pose.boneCount )
			return makeSelfContactPair( V3{}, V3{ 0.f, 0.f, 1.f }, recipe.zoneRadiusCm, 0.f, recipe.regionIdA,
										recipe.regionIdB, recipe.contactMarginCm, recipe.lateralBulgeGain,
										recipe.maxBulgeCm );

		const V3 posA = pose.modelPos( recipe.boneA );
		const V3 posB = pose.modelPos( recipe.boneB );
		const V3 tipB = posB + engine::animation::quatRotate( pose.modelRot( recipe.boneB ), recipe.localTipB );

		const V3 dirA = ik_math::safeNormalize( posA - posB, V3{ 0.f, 0.f, 1.f } );
		const V3 dirB = ik_math::safeNormalize( tipB - posB, V3{ 0.f, 0.f, -1.f } );
		const float cosFold = std::clamp( simd_dot( dirA, dirB ), -1.f, 1.f );
		const float flexionDeg = ( 180.f - std::acos( cosFold ) * ( 180.f / skin_detail::kSkinPi ) );
		const float act =
			skin_detail::sSmoothstep( cfg_.selfContactOnsetDeg, cfg_.selfContactFullDeg, flexionDeg );

		const V3 midA = ( posA + posB ) * 0.5f;
		const V3 midB = ( posB + tipB ) * 0.5f;
		const V3 planePt = ( midA + midB ) * 0.5f;
		const V3 planeN = ik_math::safeNormalize( midA - midB, ik_math::safeNormalize( dirA - dirB ) );
		const V3 lateralAxis = ik_math::safeNormalize( simd_cross( dirA, dirB ), V3{ 0.f, 0.f, 0.f } );

		return makeSelfContactPair( planePt, planeN, recipe.zoneRadiusCm, act, recipe.regionIdA,
									recipe.regionIdB, recipe.contactMarginCm, recipe.lateralBulgeGain,
									recipe.maxBulgeCm, lateralAxis );
	}

	// Build per-vertex CSR sparse RBF corrective delta layout from an engine::rigging::SparseDeltaMesh.
	static void compileSparseRbfDeltasForGpu( const SparseDeltaMesh& sparseMesh,
											  std::span<GpuSkinVertexEdgeCorr> inOutEdgeCorr,
											  std::vector<GpuRbfVertexDelta>& outDeltas ) {
		const uint32_t vCount =
			std::min<uint32_t>( sparseMesh.vertexCount(), uint32_t( inOutEdgeCorr.size() ) );
		std::vector<uint32_t> counts( vCount, 0u );
		const auto targets = sparseMesh.targets();
		for ( size_t t = 0u; t < targets.size(); ++t ) {
			const auto& trg = targets[t];
			for ( uint32_t k = 0u; k < trg.activeCount; ++k ) {
				const uint32_t v = trg.vertexIndices[k];
				if ( v < vCount )
					++counts[v];
			}
		}

		uint32_t running = 0u;
		for ( uint32_t v = 0u; v < vCount; ++v ) {
			inOutEdgeCorr[v].corrOffset = running;
			inOutEdgeCorr[v].corrCount = counts[v];
			running += counts[v];
		}

		outDeltas.resize( running );
		std::vector<uint32_t> cursors( vCount, 0u );
		for ( uint32_t v = 0u; v < vCount; ++v )
			cursors[v] = inOutEdgeCorr[v].corrOffset;

		for ( size_t t = 0u; t < targets.size(); ++t ) {
			const auto& trg = targets[t];
			for ( uint32_t k = 0u; k < trg.activeCount; ++k ) {
				const uint32_t v = trg.vertexIndices[k];
				if ( v < vCount ) {
					outDeltas[cursors[v]++] =
						GpuRbfVertexDelta{ trg.dx[k], trg.dy[k], trg.dz[k], uint32_t( t ) };
				}
			}
		}
	}

	// Assemble uniform dispatch parameters struct from config & current frame counts (zero hardcoded caps!).
	GpuSkinDispatchParams makeDispatchParams( uint32_t vertexCount, uint32_t boneCount, uint32_t rbfTargetCount,
											  uint32_t contactPairCount, bool forcePureLbs = false,
											  uint32_t extraInfBufferLen = 0u, uint32_t rbfDeltaBufferLen = 0u,
											  uint32_t rbfWeightCount = 0u ) const noexcept {
		GpuSkinDispatchParams p{};
		p.vertexCount = vertexCount;
		p.boneCount = std::min( boneCount, cfg_.maxBones );
		p.rbfTargetCount = std::min( rbfTargetCount, cfg_.maxRbfTargets );
		p.contactPairCount = std::min( contactPairCount, cfg_.maxContactPairs );
		p.globalDqsBlend = cfg_.defaultDqsBlend;
		p.wrinkleCompressRange = cfg_.wrinkleCompressRange;
		p.wrinkleStretchRange = cfg_.wrinkleStretchRange;
		p.contactNormalBlend = cfg_.contactNormalBlend;
		p.haloWidthFraction = cfg_.haloWidthFraction;
		p.rbfWeightScale = 1.f;
		p.flags = ( forcePureLbs ? GpuSkinFlagForcePureLbs : 0u ) |
				  ( cfg_.enableSelfContact ? GpuSkinFlagEnableSelfContact : 0u ) |
				  ( cfg_.enableEdgeStrainWrinkles ? GpuSkinFlagEnableEdgeStrain : 0u ) |
				  ( ( p.rbfTargetCount > 0u ) ? GpuSkinFlagEnableRbfDeltas : 0u );
		p.maxBoneInfluences = cfg_.maxBoneInfluences;
		p.extraInfBufferLen = extraInfBufferLen;
		p.rbfDeltaBufferLen = rbfDeltaBufferLen;
		p.rbfWeightCount = rbfWeightCount;
		return p;
	}

	// Exact CPU reference evaluator sharing 100% of GpuSkinningAndMicroDeform.h math (0 heap allocs!).
	static void evaluateCpuReference( std::span<const GpuSkinVertexInput> inVerts,
									  std::span<const GpuSkinVertexEdgeCorr> inEdgeCorr,
									  std::span<const GpuBoneSkinTransform> bones,
									  std::span<const GpuRbfVertexDelta> rbfDeltas,
									  std::span<const float> rbfWeights,
									  std::span<const GpuSelfContactPair> contactPairs,
									  const GpuSkinDispatchParams& p, std::span<GpuSkinVertexOutput> outVerts,
									  std::span<const GpuSkinInfluenceEntry> extraInfluences = {} ) noexcept {
		const uint32_t n = std::min<uint32_t>( { p.vertexCount, uint32_t( inVerts.size() ),
												 uint32_t( inEdgeCorr.size() ), uint32_t( outVerts.size() ) } );
		const uint32_t effBoneCount = std::min<uint32_t>( p.boneCount, uint32_t( bones.size() ) );
		const uint32_t effContactPairs =
			std::min<uint32_t>( p.contactPairCount, uint32_t( contactPairs.size() ) );
		const uint32_t effExtraLen =
			std::min<uint32_t>( p.extraInfBufferLen, uint32_t( extraInfluences.size() ) );
		const uint32_t effRbfDeltaLen = std::min<uint32_t>( p.rbfDeltaBufferLen, uint32_t( rbfDeltas.size() ) );
		const uint32_t effRbfTargets =
			std::min<uint32_t>( { p.rbfTargetCount, p.rbfWeightCount, uint32_t( rbfWeights.size() ) } );

		const bool forceLbs = ( p.flags & GpuSkinFlagForcePureLbs ) != 0u;
		const bool doRbf =
			( p.flags & GpuSkinFlagEnableRbfDeltas ) != 0u && effRbfDeltaLen > 0u && effRbfTargets > 0u;
		const bool doContact = ( p.flags & GpuSkinFlagEnableSelfContact ) != 0u && effContactPairs > 0u;
		const bool doStrain = ( p.flags & GpuSkinFlagEnableEdgeStrain ) != 0u;

		// Pass A: Skin every vertex ONCE into outVerts (eliminates 3x redundant neighbor skinning!).
		for ( uint32_t vid = 0u; vid < n; ++vid ) {
			const auto& v = inVerts[vid];
			const auto& ec = inEdgeCorr[vid];
			SkinVec3 restPos{ v.posAndDqsWeight.x, v.posAndDqsWeight.y, v.posAndDqsWeight.z };
			const SkinVec3 restNorm{ v.normAndThickness.x, v.normAndThickness.y, v.normAndThickness.z };

			if ( doRbf && ec.corrCount > 0u ) {
				const uint32_t endIdx =
					skin_detail::safeSliceEnd( ec.corrOffset, ec.corrCount, effRbfDeltaLen );
				for ( uint32_t k = ec.corrOffset; k < endIdx; ++k ) {
					const auto& d = rbfDeltas[k];
					if ( d.targetId < effRbfTargets ) {
						const float w = rbfWeights[d.targetId] * p.rbfWeightScale;
						restPos += SkinVec3{ d.dx, d.dy, d.dz } * w;
					}
				}
			}

			SkinVec3 defPos{};
			SkinVec3 defNorm = restNorm;
			skin_detail::evalHybridDqsLbs( restPos, restNorm, v.posAndDqsWeight.w * p.globalDqsBlend,
										   v.packedSkin, ec.extraInfOffset, ec.extraInfCount,
										   p.maxBoneInfluences, effExtraLen, extraInfluences.data(),
										   bones.data(), effBoneCount, forceLbs, true, defPos, defNorm );
			if ( doContact ) {
				skin_detail::applySelfContactPairs( ec.contactRegionId, ec.bulgeCompliance, contactPairs.data(),
													effContactPairs, p.haloWidthFraction, p.contactNormalBlend,
													true, defPos, defNorm );
			}

			outVerts[vid].posAndEdgeStrain = SkinVec4{ defPos.x, defPos.y, defPos.z, 1.f };
			outVerts[vid].normAndWrinkle = SkinVec4{ defNorm.x, defNorm.y, defNorm.z, 0.f };
		}

		// Pass B: L2-cache-hot neighbor edge-strain, symmetric deformed surface normals & micro-wrinkles.
		if ( doStrain ) {
			for ( uint32_t vid = 0u; vid < n; ++vid ) {
				const auto& ec = inEdgeCorr[vid];
				const bool hasA = ( ec.neighborA < n && ec.restLenA > 1e-5f );
				const bool hasB = ( ec.neighborB < n && ec.restLenB > 1e-5f );
				if ( !hasA && !hasB ) {
					continue;
				}
				const SkinVec3 defPos{ outVerts[vid].posAndEdgeStrain.x, outVerts[vid].posAndEdgeStrain.y,
									   outVerts[vid].posAndEdgeStrain.z };
				const SkinVec3 baseNorm{ outVerts[vid].normAndWrinkle.x, outVerts[vid].normAndWrinkle.y,
										 outVerts[vid].normAndWrinkle.z };
				SkinVec3 posA = defPos;
				SkinVec3 posB = defPos;
				float sSum = 0.f;
				float sCnt = 0.f;
				if ( hasA ) {
					const auto& pA = outVerts[ec.neighborA].posAndEdgeStrain;
					posA = SkinVec3{ pA.x, pA.y, pA.z };
					sSum += skin_detail::sLen3( posA - defPos ) / ec.restLenA;
					sCnt += 1.f;
				}
				if ( hasB ) {
					const auto& pB = outVerts[ec.neighborB].posAndEdgeStrain;
					posB = SkinVec3{ pB.x, pB.y, pB.z };
					sSum += skin_detail::sLen3( posB - defPos ) / ec.restLenB;
					sCnt += 1.f;
				}
				if ( sCnt > 0.f ) {
					const float edgeStrain = sSum / sCnt;
					const float wrinkleFactor = skin_detail::computeWrinkleFactorFromStrain(
						edgeStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
					SkinVec3 defNorm = baseNorm;
					if ( hasA && hasB ) {
						defNorm = skin_detail::recomputeDeformedSkinNormal( baseNorm, defPos, posA, posB,
																			p.contactNormalBlend );
					}
					outVerts[vid].posAndEdgeStrain.w = edgeStrain;
					outVerts[vid].normAndWrinkle = SkinVec4{ defNorm.x, defNorm.y, defNorm.z, wrinkleFactor };
				}
			}
		}
	}

	static size_t gpuBufferBytesForVertices( uint32_t vertexCount, uint32_t rbfDeltaCount = 0u,
											 uint32_t boneCount = 128u, uint32_t extraInfEntries = 0u,
											 uint32_t contactPairs = 32u ) noexcept {
		return size_t( vertexCount ) * ( sizeof( GpuSkinVertexInput ) + sizeof( GpuSkinVertexEdgeCorr ) +
										 sizeof( GpuSkinVertexOutput ) ) +
			   size_t( rbfDeltaCount ) * sizeof( GpuRbfVertexDelta ) +
			   size_t( extraInfEntries ) * sizeof( GpuSkinInfluenceEntry ) +
			   size_t( boneCount ) * sizeof( GpuBoneSkinTransform ) +
			   size_t( contactPairs ) * sizeof( GpuSelfContactPair ) + sizeof( GpuSkinDispatchParams );
	}
};

#if defined( __OBJC__ ) && defined( __APPLE__ )

// Two-pass Metal 3.1 compute dispatcher eliminating 3x redundant vertex skinning:
//   Pass A (`gpuSkinVertexPositionsKernel`): skins every vertex position + normal ONCE.
//   Fence:  `[enc memoryBarrierWithScope:MTLBarrierScopeBuffers]` in ONE compute encoder.
//   Pass B (`gpuSkinEdgeStrainWrinklesKernel`): computes edge-strain & dynamic wrinkles from
//           L2-cache-hot Pass A neighbor positions (zero bone/RBF/contact reads).
struct GpuSkinningMicroDeformGpuPipelines {
	id<MTLComputePipelineState> psoSkinPositions = nil;
	id<MTLComputePipelineState> psoEdgeStrainWrinkles = nil;

	[[nodiscard]] bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, std::string* errorOut = nullptr ) {
		shutdown();
		if ( dev == nil || lib == nil ) {
			if ( errorOut != nullptr ) {
				*errorOut = "GpuSkinningMicroDeformGpuPipelines requires valid MTLDevice and MTLLibrary";
			}
			return false;
		}
		auto makePipe = [&]( NSString* fnName ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:fnName];
			if ( fn == nil ) {
				if ( errorOut != nullptr ) {
					*errorOut = std::string( "Missing Metal kernel: " ) + fnName.UTF8String;
				}
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil && errorOut != nullptr ) {
				*errorOut = std::string( "Pipeline creation failed for " ) + fnName.UTF8String + ": " +
							( err != nil ? err.localizedDescription.UTF8String : "unknown" );
			}
			return pso;
		};
		psoSkinPositions = makePipe( @"gpuSkinVertexPositionsKernel" );
		psoEdgeStrainWrinkles = makePipe( @"gpuSkinEdgeStrainWrinklesKernel" );
		if ( psoSkinPositions == nil || psoEdgeStrainWrinkles == nil ) {
			shutdown();
			return false;
		}
		return true;
	}

	void shutdown() noexcept {
		psoSkinPositions = nil;
		psoEdgeStrainWrinkles = nil;
	}

	[[nodiscard]] bool isInitialized() const noexcept {
		return psoSkinPositions != nil && psoEdgeStrainWrinkles != nil;
	}

	void encodeTwoPass( id<MTLComputeCommandEncoder> enc, id<MTLBuffer> inVerts, id<MTLBuffer> inEdgeCorr,
						id<MTLBuffer> bones, id<MTLBuffer> rbfDeltas, id<MTLBuffer> rbfWeights,
						id<MTLBuffer> contactPairs, id<MTLBuffer> outVerts, id<MTLBuffer> extraInfluences,
						const GpuSkinDispatchParams& params ) const noexcept {
		if ( !isInitialized() || enc == nil || params.vertexCount == 0u ) {
			return;
		}
		const MTLSize grid = MTLSizeMake( params.vertexCount, 1u, 1u );
		const NSUInteger roundedCount = ( ( static_cast<NSUInteger>( params.vertexCount ) + 31u ) / 32u ) * 32u;

		// Pass A: Skin every vertex position + normal ONCE (no redundant neighbor skinning!).
		const NSUInteger rawMaxA = psoSkinPositions.maxTotalThreadsPerThreadgroup;
		const NSUInteger alignedMaxA = ( rawMaxA >= 32u ) ? ( ( rawMaxA / 32u ) * 32u ) : rawMaxA;
		const NSUInteger tgA = std::min<NSUInteger>( std::min<NSUInteger>( alignedMaxA, 256u ), roundedCount );
		[enc setComputePipelineState:psoSkinPositions];
		[enc setBuffer:inVerts offset:0u atIndex:0u];
		[enc setBuffer:inEdgeCorr offset:0u atIndex:1u];
		[enc setBuffer:bones offset:0u atIndex:2u];
		[enc setBuffer:rbfDeltas offset:0u atIndex:3u];
		[enc setBuffer:rbfWeights offset:0u atIndex:4u];
		[enc setBuffer:contactPairs offset:0u atIndex:5u];
		[enc setBuffer:outVerts offset:0u atIndex:6u];
		[enc setBytes:&params length:sizeof( params ) atIndex:7u];
		[enc setBuffer:extraInfluences offset:0u atIndex:8u];
		[enc dispatchThreads:grid threadsPerThreadgroup:MTLSizeMake( tgA, 1u, 1u )];

		// Pass B: L2-cache-hot neighbor edge-strain & dynamic wrinkle pass inside ONE compute encoder.
		if ( ( params.flags & GpuSkinFlagEnableEdgeStrain ) != 0u ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			const NSUInteger rawMaxB = psoEdgeStrainWrinkles.maxTotalThreadsPerThreadgroup;
			const NSUInteger alignedMaxB = ( rawMaxB >= 32u ) ? ( ( rawMaxB / 32u ) * 32u ) : rawMaxB;
			const NSUInteger tgB = std::min<NSUInteger>( std::min<NSUInteger>( alignedMaxB, 256u ), roundedCount );
			[enc setComputePipelineState:psoEdgeStrainWrinkles];
			[enc setBuffer:inEdgeCorr offset:0u atIndex:0u];
			[enc setBuffer:outVerts offset:0u atIndex:1u];
			[enc setBytes:&params length:sizeof( params ) atIndex:2u];
			[enc dispatchThreads:grid threadsPerThreadgroup:MTLSizeMake( tgB, 1u, 1u )];
		}
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::rigging::frontier
