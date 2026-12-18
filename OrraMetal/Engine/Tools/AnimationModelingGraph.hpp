#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace engine::tools::modeling {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;

inline constexpr float kModelPi = 3.14159265358979323846f;
inline constexpr float kModelDegToRad = kModelPi / 180.0f;
inline constexpr float kModelRadToDeg = 180.0f / kModelPi;

// ============================================================================
// AnimationModelingGraphConfig — Strict Fail-Loudly Mirrored Configuration
// ============================================================================
// Zero arbitrary engine hard caps: every `max_*` capacity defaults cleanly and
// supports `0` = unbounded dynamic sizing as well as upward overrides.

struct AnimationModelingGraphConfig {
	uint32_t maxApprovedPoses = 0u;	  // 0 = unbounded
	uint32_t maxTracks = 0u;		  // 0 = unbounded
	uint32_t maxKeysPerTrack = 0u;	  // 0 = unbounded
	uint32_t maxBones = 0u;			  // 0 = unbounded
	uint32_t maxEvaluatedFrames = 0u; // 0 = unbounded
	uint32_t maxDefectsReported = 0u; // 0 = unbounded

	float defaultSampleRateHz = 60.0f;
	float defaultTcbTension = 0.0f;
	float defaultTcbContinuity = 0.0f;
	float defaultTcbBias = 0.0f;
	float defaultTimingSnapStrength = 0.0f;
	float defaultArcExaggeration = 0.0f;
	float defaultSmearStretchFactor = 0.0f;
	float defaultMusclePopGain = 0.0f;
	float maxSmearStretchScale = 1.45f;

	float footContactHeightThresholdCm = 4.0f;
	float footSlideMaxStepCm = 0.45f;
	float footSlideMaxSpeedCmPerSec = 18.0f;
	float rootHeightPopMaxDeltaCm = 2.2f;
	float rootHeightPopMaxAccelCmS2 = 7500.0f;
	float hingedWaistMinTotalBendDeg = 12.0f;
	float hingedWaistMaxShareRatio = 0.62f;
	float hingedWaistMaxSingleJointDeg = 24.0f;
	float limbOverstretchMaxRatio = 0.03f;
	float jointRangeToleranceDeg = 1.5f;
	float loopSeamMaxPosJumpCm = 2.5f;
	float loopSeamMaxRotJumpDeg = 12.0f;
	float mirroredTimingMinPhaseOffsetCycles = 0.08f;
	float mirroredTimingMaxZeroLagCorr = 0.85f;
	float mirroredTimingMinMotionCm = 2.0f;

	uint32_t offlineHtmlDefaultWidth = 1280u;
	uint32_t offlineHtmlDefaultHeight = 720u;
	uint32_t contactSheetPanelWidth = 320u;
	uint32_t contactSheetPanelHeight = 300u;

	[[nodiscard]] static engine::core::ConfigResult<AnimationModelingGraphConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AnimationModelingGraphConfig c{};
		c.maxApprovedPoses = r.requireUintAtLeast( "max_approved_poses", 0u );
		c.maxTracks = r.requireUintAtLeast( "max_tracks", 0u );
		c.maxKeysPerTrack = r.requireUintAtLeast( "max_keys_per_track", 0u );
		c.maxBones = r.requireUintAtLeast( "max_bones", 0u );
		c.maxEvaluatedFrames = r.requireUintAtLeast( "max_evaluated_frames", 0u );
		c.maxDefectsReported = r.requireUintAtLeast( "max_defects_reported", 0u );

		c.defaultSampleRateHz = r.requireFloat( "default_sample_rate_hz", 1.0f, 1000.0f );
		c.defaultTcbTension = r.requireFloat( "default_tcb_tension", -1.0f, 1.0f );
		c.defaultTcbContinuity = r.requireFloat( "default_tcb_continuity", -1.0f, 1.0f );
		c.defaultTcbBias = r.requireFloat( "default_tcb_bias", -1.0f, 1.0f );
		c.defaultTimingSnapStrength = r.requireFloat( "default_timing_snap_strength", 0.0f, 1.0f );
		c.defaultArcExaggeration = r.requireFloat( "default_arc_exaggeration", 0.0f, 2.0f );
		c.defaultSmearStretchFactor = r.requireFloat( "default_smear_stretch_factor", 0.0f, 1.0f );
		c.defaultMusclePopGain = r.requireFloat( "default_muscle_pop_gain", 0.0f, 3.0f );
		c.maxSmearStretchScale = r.requireFloat( "max_smear_stretch_scale", 1.0f, 4.0f );

		c.footContactHeightThresholdCm = r.requireFloat( "foot_contact_height_threshold_cm", 0.01f, 200.0f );
		c.footSlideMaxStepCm = r.requireFloat( "foot_slide_max_step_cm", 0.001f, 200.0f );
		c.footSlideMaxSpeedCmPerSec = r.requireFloat( "foot_slide_max_speed_cm_per_sec", 0.01f, 5000.0f );
		c.rootHeightPopMaxDeltaCm = r.requireFloat( "root_height_pop_max_delta_cm", 0.01f, 500.0f );
		c.rootHeightPopMaxAccelCmS2 = r.requireFloat( "root_height_pop_max_accel_cm_s2", 10.0f, 1000000.0f );
		c.hingedWaistMinTotalBendDeg = r.requireFloat( "hinged_waist_min_total_bend_deg", 0.5f, 180.0f );
		c.hingedWaistMaxShareRatio = r.requireFloat( "hinged_waist_max_share_ratio", 0.1f, 1.0f );
		c.hingedWaistMaxSingleJointDeg = r.requireFloat( "hinged_waist_max_single_joint_deg", 1.0f, 180.0f );
		c.limbOverstretchMaxRatio = r.requireFloat( "limb_overstretch_max_ratio", 0.0001f, 2.0f );
		c.jointRangeToleranceDeg = r.requireFloat( "joint_range_tolerance_deg", 0.0f, 90.0f );
		c.loopSeamMaxPosJumpCm = r.requireFloat( "loop_seam_max_pos_jump_cm", 0.001f, 500.0f );
		c.loopSeamMaxRotJumpDeg = r.requireFloat( "loop_seam_max_rot_jump_deg", 0.01f, 180.0f );
		c.mirroredTimingMinPhaseOffsetCycles =
			r.requireFloat( "mirrored_timing_min_phase_offset_cycles", 0.001f, 0.49f );
		c.mirroredTimingMaxZeroLagCorr = r.requireFloat( "mirrored_timing_max_zero_lag_corr", 0.0f, 0.9999f );
		c.mirroredTimingMinMotionCm = r.requireFloat( "mirrored_timing_min_motion_cm", 0.01f, 500.0f );

		c.offlineHtmlDefaultWidth = r.requireUint( "offline_html_default_width", 320u, 7680u );
		c.offlineHtmlDefaultHeight = r.requireUint( "offline_html_default_height", 240u, 4320u );
		c.contactSheetPanelWidth = r.requireUint( "contact_sheet_panel_width", 120u, 2048u );
		c.contactSheetPanelHeight = r.requireUint( "contact_sheet_panel_height", 120u, 2048u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AnimationModelingGraphConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AnimationModelingGraphConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AnimationModelingGraphConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AnimationModelingGraphConfig>( "Tools/AnimationModelingGraph" );
	}
};

// ============================================================================
// Common Error Codes, Phase Labels & Deterministic IEEE 802.3 CRC32
// ============================================================================

enum class ModelingError : uint8_t {
	None = 0,
	CapacityExceeded = 1,
	DuplicateName = 2,
	NotFound = 3,
	InvalidParameter = 4,
	BoneCountMismatch = 5,
	NonFiniteTransform = 6,
	ApprovedPoseImmutable = 7,
	IntegrityCheckFailed = 8,
	IoError = 9,
};

enum class PosePhaseLabel : uint8_t {
	ApprovedKey = 0,
	Anticipation = 1,
	Transfer = 2,
	Passing = 3,
	Contact = 4,
	FollowThrough = 5,
	Recovery = 6,
};

[[nodiscard]] inline constexpr std::string_view posePhaseKeyName( PosePhaseLabel phase ) noexcept {
	switch ( phase ) {
		case PosePhaseLabel::ApprovedKey:
			return "approved_key";
		case PosePhaseLabel::Anticipation:
			return "anticipation";
		case PosePhaseLabel::Transfer:
			return "transfer";
		case PosePhaseLabel::Passing:
			return "passing";
		case PosePhaseLabel::Contact:
			return "contact";
		case PosePhaseLabel::FollowThrough:
			return "follow_through";
		case PosePhaseLabel::Recovery:
			return "recovery";
	}
	return "unknown";
}

[[nodiscard]] inline constexpr std::string_view posePhaseDisplayName( PosePhaseLabel phase ) noexcept {
	switch ( phase ) {
		case PosePhaseLabel::ApprovedKey:
			return "Approved Key";
		case PosePhaseLabel::Anticipation:
			return "Anticipation";
		case PosePhaseLabel::Transfer:
			return "Transfer";
		case PosePhaseLabel::Passing:
			return "Passing";
		case PosePhaseLabel::Contact:
			return "Contact";
		case PosePhaseLabel::FollowThrough:
			return "Follow-Through";
		case PosePhaseLabel::Recovery:
			return "Recovery";
	}
	return "Unknown";
}

namespace detail {

inline uint32_t crc32Update( uint32_t crc, const void* data, size_t len ) noexcept {
	static constexpr auto kTable = []() constexpr {
		std::array<uint32_t, 256> t{};
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			uint32_t c = i;
			for ( uint32_t b = 0u; b < 8u; ++b ) {
				c = ( c & 1u ) ? ( 0xEDB88320u ^ ( c >> 1u ) ) : ( c >> 1u );
			}
			t[i] = c;
		}
		return t;
	}();

	const auto* bytes = static_cast<const uint8_t*>( data );
	uint32_t c = crc;
	for ( size_t i = 0u; i < len; ++i ) {
		c = kTable[( c ^ bytes[i] ) & 0xFFu] ^ ( c >> 8u );
	}
	return c;
}

inline uint32_t crc32Float( uint32_t crc, float v ) noexcept {
	// Canonicalize -0.0f to +0.0f so bit-level signatures remain stable.
	const float canon = ( v == 0.0f ) ? 0.0f : v;
	uint32_t bits = 0u;
	std::memcpy( &bits, &canon, sizeof( bits ) );
	return crc32Update( crc, &bits, sizeof( bits ) );
}

inline bool isFiniteV3( V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

inline bool isFiniteQuat( Quat q ) noexcept {
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z ) && std::isfinite( q.w );
}

inline Quat alignHemisphere( Quat ref, Quat q ) noexcept {
	if ( engine::animation::quatDot( ref, q ) < 0.0f ) {
		return Quat{ -q.x, -q.y, -q.z, -q.w };
	}
	return q;
}

// Unit-quaternion logarithm: returns pure quaternion (vx, vy, vz, 0) where |v| = theta/2.
inline V3 quatLogHalf( Quat q ) noexcept {
	q = engine::animation::quatNormalize( q );
	if ( q.w < 0.0f ) {
		q = Quat{ -q.x, -q.y, -q.z, -q.w };
	}
	const V3 v{ q.x, q.y, q.z };
	const float sinHalf = simd_length( v );
	if ( sinHalf < 1e-6f ) {
		return v;
	}
	const float halfTheta = std::atan2( sinHalf, q.w );
	return v * ( halfTheta / sinHalf );
}

// Exponential of pure quaternion (vx, vy, vz, 0) -> unit quaternion.
inline Quat quatExpHalf( V3 v ) noexcept {
	const float len = simd_length( v );
	if ( len < 1e-6f ) {
		return engine::animation::quatNormalize( Quat{ v.x, v.y, v.z, 1.0f } );
	}
	const float s = std::sin( len ) / len;
	const float c = std::cos( len );
	return engine::animation::quatNormalize( Quat{ v.x * s, v.y * s, v.z * s, c } );
}

// Compute Shoemake Squad inner quadrangle control point s_i with TCB tension coupling.
inline Quat squadControlPoint( Quat qPrev, Quat qCurr, Quat qNext, float tension ) noexcept {
	const Quat qp = alignHemisphere( qCurr, qPrev );
	const Quat qn = alignHemisphere( qCurr, qNext );
	const Quat invC = engine::animation::quatConj( qCurr );
	const V3 logNext = quatLogHalf( engine::animation::quatMul( invC, qn ) );
	const V3 logPrev = quatLogHalf( engine::animation::quatMul( invC, qp ) );
	const float scale = -0.25f * std::clamp( 1.0f - tension, 0.0f, 2.0f );
	return engine::animation::quatNormalize(
		engine::animation::quatMul( qCurr, quatExpHalf( ( logNext + logPrev ) * scale ) ) );
}

// Exact Shoemake Squad cubic quaternion spline evaluation on u in [0, 1].
inline Quat evalSquadQuat( Quat q0, Quat q1, Quat q2, Quat q3, float u, float t1, float t2 ) noexcept {
	const Quat a0 = alignHemisphere( q1, q0 );
	const Quat a2 = alignHemisphere( q1, q2 );
	const Quat a3 = alignHemisphere( a2, q3 );
	const Quat s1 = squadControlPoint( a0, q1, a2, t1 );
	const Quat s2 = squadControlPoint( q1, a2, a3, t2 );
	const Quat slerpQ = engine::animation::quatSlerp( q1, a2, u );
	const Quat slerpS = engine::animation::quatSlerp( s1, s2, u );
	return engine::animation::quatSlerp( slerpQ, slerpS, 2.0f * u * ( 1.0f - u ) );
}

// Exact Kochanek-Bartels (TCB) Cubic Hermite spline evaluation & derivative for positions.
inline void evalTcbHermiteV3( V3 p0, V3 p1, V3 p2, V3 p3, float dtPrev, float dtCurr, float dtNext, float u,
							  float t1, float c1, float b1, float t2, float c2, float b2, V3& outPos,
							  V3& outDerivPerSec ) noexcept {
	const float safePrev = std::max( dtPrev, 1e-5f );
	const float safeCurr = std::max( dtCurr, 1e-5f );
	const float safeNext = std::max( dtNext, 1e-5f );

	const float sOut = ( 2.0f * safeCurr ) / ( safePrev + safeCurr );
	const float sIn = ( 2.0f * safeCurr ) / ( safeCurr + safeNext );

	const V3 d01 = p1 - p0;
	const V3 d12 = p2 - p1;
	const V3 d23 = p3 - p2;

	const V3 m1Out = sOut * ( ( 0.5f * ( 1.0f - t1 ) * ( 1.0f + c1 ) * ( 1.0f + b1 ) ) * d01 +
							  ( 0.5f * ( 1.0f - t1 ) * ( 1.0f - c1 ) * ( 1.0f - b1 ) ) * d12 );
	const V3 m2In = sIn * ( ( 0.5f * ( 1.0f - t2 ) * ( 1.0f - c2 ) * ( 1.0f + b2 ) ) * d12 +
							( 0.5f * ( 1.0f - t2 ) * ( 1.0f + c2 ) * ( 1.0f - b2 ) ) * d23 );

	const float u2 = u * u;
	const float u3 = u2 * u;
	const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
	const float h10 = u3 - 2.0f * u2 + u;
	const float h01 = -2.0f * u3 + 3.0f * u2;
	const float h11 = u3 - u2;

	outPos = h00 * p1 + h10 * m1Out + h01 * p2 + h11 * m2In;

	const float dh00 = 6.0f * u2 - 6.0f * u;
	const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
	const float dh01 = -6.0f * u2 + 6.0f * u;
	const float dh11 = 3.0f * u2 - 2.0f * u;
	outDerivPerSec = ( dh00 * p1 + dh10 * m1Out + dh01 * p2 + dh11 * m2In ) / safeCurr;
}

inline void computePoseFkInPlace( const SkeletonData& skel, PoseBuffer& pose ) noexcept {
	const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
	for ( uint32_t b = 0u; b < n; ++b ) {
		const int16_t pi = skel.parentIndex[b];
		const V3 lp = pose.localPos( b );
		const Quat lr = engine::animation::quatNormalize( pose.localRot( b ) );
		const V3 ls = pose.localScale( b );
		if ( pi < 0 || static_cast<uint32_t>( pi ) >= b ) {
			pose.modelPosX[b] = lp.x;
			pose.modelPosY[b] = lp.y;
			pose.modelPosZ[b] = lp.z;
			pose.modelRotX[b] = lr.x;
			pose.modelRotY[b] = lr.y;
			pose.modelRotZ[b] = lr.z;
			pose.modelRotW[b] = lr.w;
			pose.modelScaleX[b] = ls.x;
			pose.modelScaleY[b] = ls.y;
			pose.modelScaleZ[b] = ls.z;
		} else {
			const uint32_t p = static_cast<uint32_t>( pi );
			const V3 pPos = pose.modelPos( p );
			const Quat pRot = pose.modelRot( p );
			const V3 pScale{ pose.modelScaleX[p], pose.modelScaleY[p], pose.modelScaleZ[p] };
			const V3 mp = pPos + engine::animation::quatRotate( pRot, lp * pScale );
			const Quat mr = engine::animation::quatNormalize( engine::animation::quatMul( pRot, lr ) );
			const V3 ms = pScale * ls;
			pose.modelPosX[b] = mp.x;
			pose.modelPosY[b] = mp.y;
			pose.modelPosZ[b] = mp.z;
			pose.modelRotX[b] = mr.x;
			pose.modelRotY[b] = mr.y;
			pose.modelRotZ[b] = mr.z;
			pose.modelRotW[b] = mr.w;
			pose.modelScaleX[b] = ms.x;
			pose.modelScaleY[b] = ms.y;
			pose.modelScaleZ[b] = ms.z;
		}
	}
}

inline std::string escapeXmlText( std::string_view text ) {
	std::string out;
	out.reserve( text.size() + 16u );
	for ( char ch : text ) {
		switch ( ch ) {
			case '&':
				out += "&amp;";
				break;
			case '<':
				out += "&lt;";
				break;
			case '>':
				out += "&gt;";
				break;
			case '"':
				out += "&quot;";
				break;
			case '\'':
				out += "&#39;";
				break;
			default:
				out.push_back( ch );
				break;
		}
	}
	return out;
}

inline std::string escapeJsonString( std::string_view text ) {
	std::string out;
	out.reserve( text.size() + 16u );
	for ( unsigned char uch : text ) {
		switch ( uch ) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			case '<':
				out += "\\u003c";
				break;
			case '>':
				out += "\\u003e";
				break;
			default:
				if ( uch >= 0x20u ) {
					out.push_back( static_cast<char>( uch ) );
				}
				break;
		}
	}
	return out;
}

inline std::string rgba8ToCssHex( uint32_t rgba8 ) {
	char buf[16]{};
	std::snprintf( buf, sizeof( buf ), "#%02x%02x%02x", rgba8 & 0xFFu, ( rgba8 >> 8u ) & 0xFFu,
				   ( rgba8 >> 16u ) & 0xFFu );
	return std::string( buf );
}

} // namespace detail

// ============================================================================
// 1. Immutable CRC32-Signed ApprovedPoseVault
// ============================================================================

struct PoseSnapshot {
	uint32_t boneCount = 0u;
	std::vector<V3> localPos{};
	std::vector<Quat> localRot{};
	std::vector<V3> localScale{};
	std::vector<V3> modelPos{};
	std::vector<Quat> modelRot{};
	V3 centerOfMassCm{};

	[[nodiscard]] static PoseSnapshot fromPoseBuffer( const PoseBuffer& pose, V3 comCm = {} ) {
		PoseSnapshot s{};
		s.boneCount = pose.boneCount;
		s.localPos.resize( pose.boneCount );
		s.localRot.resize( pose.boneCount );
		s.localScale.resize( pose.boneCount );
		s.modelPos.resize( pose.boneCount );
		s.modelRot.resize( pose.boneCount );
		for ( uint32_t b = 0u; b < pose.boneCount; ++b ) {
			s.localPos[b] = pose.localPos( b );
			s.localRot[b] = engine::animation::quatNormalize( pose.localRot( b ) );
			s.localScale[b] = pose.localScale( b );
			s.modelPos[b] = pose.modelPos( b );
			s.modelRot[b] = engine::animation::quatNormalize( pose.modelRot( b ) );
		}
		s.centerOfMassCm = comCm;
		return s;
	}

	void writeIntoPoseBuffer( PoseBuffer& dst ) const {
		if ( dst.boneCount != boneCount ) {
			dst.resize( boneCount );
		}
		for ( uint32_t b = 0u; b < boneCount; ++b ) {
			dst.posX[b] = localPos[b].x;
			dst.posY[b] = localPos[b].y;
			dst.posZ[b] = localPos[b].z;
			dst.rotX[b] = localRot[b].x;
			dst.rotY[b] = localRot[b].y;
			dst.rotZ[b] = localRot[b].z;
			dst.rotW[b] = localRot[b].w;
			dst.scaleX[b] = localScale[b].x;
			dst.scaleY[b] = localScale[b].y;
			dst.scaleZ[b] = localScale[b].z;
			if ( b < modelPos.size() ) {
				dst.modelPosX[b] = modelPos[b].x;
				dst.modelPosY[b] = modelPos[b].y;
				dst.modelPosZ[b] = modelPos[b].z;
			}
			if ( b < modelRot.size() ) {
				dst.modelRotX[b] = modelRot[b].x;
				dst.modelRotY[b] = modelRot[b].y;
				dst.modelRotZ[b] = modelRot[b].z;
				dst.modelRotW[b] = modelRot[b].w;
			}
		}
	}
};

struct ApprovedPoseEntry {
	uint32_t approvalId = 0u;
	std::string name{};
	std::string actionTag{};
	PosePhaseLabel phase = PosePhaseLabel::ApprovedKey;
	PoseSnapshot snapshot{};
	uint32_t crc32 = 0u;
};

[[nodiscard]] inline uint32_t computeApprovedPoseCrc32( const ApprovedPoseEntry& entry ) noexcept {
	uint32_t crc = 0xFFFFFFFFu;
	crc = detail::crc32Update( crc, &entry.approvalId, sizeof( entry.approvalId ) );
	crc = detail::crc32Update( crc, entry.name.data(), entry.name.size() );
	crc = detail::crc32Update( crc, entry.actionTag.data(), entry.actionTag.size() );
	const uint8_t ph = static_cast<uint8_t>( entry.phase );
	crc = detail::crc32Update( crc, &ph, sizeof( ph ) );
	crc = detail::crc32Update( crc, &entry.snapshot.boneCount, sizeof( entry.snapshot.boneCount ) );
	crc = detail::crc32Float( crc, entry.snapshot.centerOfMassCm.x );
	crc = detail::crc32Float( crc, entry.snapshot.centerOfMassCm.y );
	crc = detail::crc32Float( crc, entry.snapshot.centerOfMassCm.z );
	for ( uint32_t b = 0u; b < entry.snapshot.boneCount; ++b ) {
		if ( b < entry.snapshot.localPos.size() ) {
			crc = detail::crc32Float( crc, entry.snapshot.localPos[b].x );
			crc = detail::crc32Float( crc, entry.snapshot.localPos[b].y );
			crc = detail::crc32Float( crc, entry.snapshot.localPos[b].z );
		}
		if ( b < entry.snapshot.localRot.size() ) {
			crc = detail::crc32Float( crc, entry.snapshot.localRot[b].x );
			crc = detail::crc32Float( crc, entry.snapshot.localRot[b].y );
			crc = detail::crc32Float( crc, entry.snapshot.localRot[b].z );
			crc = detail::crc32Float( crc, entry.snapshot.localRot[b].w );
		}
		if ( b < entry.snapshot.localScale.size() ) {
			crc = detail::crc32Float( crc, entry.snapshot.localScale[b].x );
			crc = detail::crc32Float( crc, entry.snapshot.localScale[b].y );
			crc = detail::crc32Float( crc, entry.snapshot.localScale[b].z );
		}
		if ( b < entry.snapshot.modelPos.size() ) {
			crc = detail::crc32Float( crc, entry.snapshot.modelPos[b].x );
			crc = detail::crc32Float( crc, entry.snapshot.modelPos[b].y );
			crc = detail::crc32Float( crc, entry.snapshot.modelPos[b].z );
		}
	}
	return crc ^ 0xFFFFFFFFu;
}

class ApprovedPoseVault {
	uint32_t maxApprovedPoses_ = 0u; // 0 = unbounded
	uint32_t maxBones_ = 0u;		 // 0 = unbounded
	uint32_t nextId_ = 1u;
	std::vector<ApprovedPoseEntry> entries_{};

public:
	ApprovedPoseVault() = default;
	explicit ApprovedPoseVault( const AnimationModelingGraphConfig& cfg ) noexcept
		: maxApprovedPoses_( cfg.maxApprovedPoses ), maxBones_( cfg.maxBones ) {}

	// Registers a strictly immutable, CRC32-signed reference pose. No mutable accessor is ever exposed.
	[[nodiscard]] engine::fx::Result<uint32_t, ModelingError>
	approvePose( std::string name, std::string actionTag, PoseSnapshot snapshot,
				 PosePhaseLabel phase = PosePhaseLabel::ApprovedKey ) {
		if ( name.empty() || snapshot.boneCount == 0u || snapshot.localPos.size() != snapshot.boneCount ||
			 snapshot.localRot.size() != snapshot.boneCount ) {
			return engine::fx::Result<uint32_t, ModelingError>::failure( ModelingError::InvalidParameter );
		}
		if ( maxBones_ > 0u && snapshot.boneCount > maxBones_ ) {
			return engine::fx::Result<uint32_t, ModelingError>::failure( ModelingError::CapacityExceeded );
		}
		if ( maxApprovedPoses_ > 0u && entries_.size() >= maxApprovedPoses_ ) {
			return engine::fx::Result<uint32_t, ModelingError>::failure( ModelingError::CapacityExceeded );
		}
		for ( const auto& existing : entries_ ) {
			if ( existing.name == name ) {
				return engine::fx::Result<uint32_t, ModelingError>::failure( ModelingError::DuplicateName );
			}
		}
		if ( snapshot.localScale.size() != snapshot.boneCount ) {
			snapshot.localScale.assign( snapshot.boneCount, V3{ 1.0f, 1.0f, 1.0f } );
		}
		for ( uint32_t b = 0u; b < snapshot.boneCount; ++b ) {
			if ( !detail::isFiniteV3( snapshot.localPos[b] ) || !detail::isFiniteQuat( snapshot.localRot[b] ) ||
				 !detail::isFiniteV3( snapshot.localScale[b] ) ) {
				return engine::fx::Result<uint32_t, ModelingError>::failure(
					ModelingError::NonFiniteTransform );
			}
			snapshot.localRot[b] = engine::animation::quatNormalize( snapshot.localRot[b] );
		}

		ApprovedPoseEntry entry{};
		entry.approvalId = nextId_++;
		entry.name = std::move( name );
		entry.actionTag = std::move( actionTag );
		entry.phase = phase;
		entry.snapshot = std::move( snapshot );
		entry.crc32 = computeApprovedPoseCrc32( entry );
		const uint32_t id = entry.approvalId;
		entries_.push_back( std::move( entry ) );
		return engine::fx::Result<uint32_t, ModelingError>::success( id );
	}

	[[nodiscard]] const ApprovedPoseEntry* get( uint32_t approvalId ) const noexcept {
		for ( const auto& e : entries_ ) {
			if ( e.approvalId == approvalId ) {
				return &e;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const ApprovedPoseEntry* findByName( std::string_view name ) const noexcept {
		for ( const auto& e : entries_ ) {
			if ( e.name == name ) {
				return &e;
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool verifyIntegrity( uint32_t approvalId ) const noexcept {
		const ApprovedPoseEntry* e = get( approvalId );
		return e != nullptr && computeApprovedPoseCrc32( *e ) == e->crc32;
	}

	[[nodiscard]] bool verifyAllIntegrity() const noexcept {
		for ( const auto& e : entries_ ) {
			if ( computeApprovedPoseCrc32( e ) != e.crc32 ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] std::span<const ApprovedPoseEntry> entries() const noexcept { return entries_; }
	[[nodiscard]] size_t size() const noexcept { return entries_.size(); }
};

// ============================================================================
// 2. Non-Destructive ModelingTrack, ModelingClip & Stylization Modifiers
// ============================================================================

struct TcbParams {
	float tension = 0.0f;	 // [-1, 1]
	float continuity = 0.0f; // [-1, 1]
	float bias = 0.0f;		 // [-1, 1]
};

struct StylizationModifier {
	float timingSnapStrength = 0.0f; // [0, 1] S-curve pose-hold & snappy breakdown timing
	float arcExaggeration = 0.0f;	 // [0, 2] amplifies curvature deviation from chord
	float smearStretchFactor = 0.0f; // [0, 1] velocity-aligned directional squash & stretch
	float musclePopGain = 0.0f;		 // [0, 3] amplifies live muscle activation readability

	[[nodiscard]] static StylizationModifier fromConfig( const AnimationModelingGraphConfig& cfg ) noexcept {
		return StylizationModifier{
			cfg.defaultTimingSnapStrength,
			cfg.defaultArcExaggeration,
			cfg.defaultSmearStretchFactor,
			cfg.defaultMusclePopGain,
		};
	}

	[[nodiscard]] bool isRealismIdentity() const noexcept {
		return std::fabs( timingSnapStrength ) < 1e-6f && std::fabs( arcExaggeration ) < 1e-6f &&
			   std::fabs( smearStretchFactor ) < 1e-6f && std::fabs( musclePopGain ) < 1e-6f;
	}
};

struct ModelingKeyframe {
	float timeSec = 0.0f;
	uint32_t frameNumber = 0u;
	PosePhaseLabel phase = PosePhaseLabel::Transfer;
	std::string label{};
	uint32_t approvedPoseId = 0u; // >0 = immutable anchor referenced from ApprovedPoseVault
	bool isBreakdown = false;
	TcbParams tcb{};
	std::vector<V3> localPos{};
	std::vector<Quat> localRot{};
	std::vector<V3> localScale{};
	std::vector<float> muscleActivations{};
	bool leftFootContact = false;
	bool rightFootContact = false;
	bool leftHandContact = false;
	bool rightHandContact = false;
};

class ModelingTrack {
	std::string name_{};
	uint32_t boneCount_ = 0u;
	uint32_t maxKeys_ = 0u; // 0 = unbounded
	bool looping_ = false;
	float loopDurationSec_ = 0.0f;
	float maxSmearScale_ = 1.45f;
	TcbParams defaultTcb_{};
	StylizationModifier stylization_{};
	std::vector<ModelingKeyframe> keys_{};

	[[nodiscard]] size_t wrapKeyIndex( int64_t idx ) const noexcept {
		const int64_t n = static_cast<int64_t>( keys_.size() );
		if ( n <= 0 ) {
			return 0u;
		}
		if ( looping_ ) {
			int64_t m = idx % n;
			if ( m < 0 ) {
				m += n;
			}
			return static_cast<size_t>( m );
		}
		return static_cast<size_t>( std::clamp<int64_t>( idx, 0, n - 1 ) );
	}

public:
	ModelingTrack() = default;
	ModelingTrack( std::string name, uint32_t boneCount, const AnimationModelingGraphConfig& cfg,
				   bool looping = false )
		: name_( std::move( name ) ), boneCount_( boneCount ), maxKeys_( cfg.maxKeysPerTrack ),
		  looping_( looping ), maxSmearScale_( cfg.maxSmearStretchScale ),
		  defaultTcb_{ cfg.defaultTcbTension, cfg.defaultTcbContinuity, cfg.defaultTcbBias },
		  stylization_( StylizationModifier::fromConfig( cfg ) ) {}

	[[nodiscard]] const std::string& name() const noexcept { return name_; }
	[[nodiscard]] uint32_t boneCount() const noexcept { return boneCount_; }
	[[nodiscard]] bool isLooping() const noexcept { return looping_; }
	[[nodiscard]] const TcbParams& defaultTcb() const noexcept { return defaultTcb_; }
	void setLooping( bool looping, float loopDurationSec = 0.0f ) noexcept {
		looping_ = looping;
		loopDurationSec_ = loopDurationSec;
	}
	[[nodiscard]] const StylizationModifier& stylization() const noexcept { return stylization_; }
	void setStylization( StylizationModifier mod ) noexcept { stylization_ = mod; }
	[[nodiscard]] std::span<const ModelingKeyframe> keyframes() const noexcept { return keys_; }

	[[nodiscard]] float durationSec() const noexcept {
		if ( keys_.empty() ) {
			return 0.0f;
		}
		if ( looping_ && loopDurationSec_ > keys_.back().timeSec ) {
			return loopDurationSec_;
		}
		return keys_.back().timeSec;
	}

	// Anchor an immutable approved pose from ApprovedPoseVault onto this track (deep-copies pose; never mutates
	// vault).
	[[nodiscard]] engine::fx::Result<size_t, ModelingError>
	addApprovedAnchor( const ApprovedPoseVault& vault, uint32_t approvalId, float timeSec, uint32_t frameNum,
					   PosePhaseLabel phase, std::optional<TcbParams> tcb = std::nullopt,
					   bool leftFootContact = false, bool rightFootContact = false ) {
		const ApprovedPoseEntry* entry = vault.get( approvalId );
		if ( entry == nullptr ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::NotFound );
		}
		if ( !vault.verifyIntegrity( approvalId ) ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::IntegrityCheckFailed );
		}
		ModelingKeyframe key{};
		key.timeSec = timeSec;
		key.frameNumber = frameNum;
		key.phase = phase;
		key.label = entry->name;
		key.approvedPoseId = approvalId;
		key.isBreakdown = false;
		key.tcb = tcb.value_or( defaultTcb_ );
		key.localPos = entry->snapshot.localPos;
		key.localRot = entry->snapshot.localRot;
		key.localScale = entry->snapshot.localScale;
		key.leftFootContact = leftFootContact;
		key.rightFootContact = rightFootContact;
		return addKeyframe( std::move( key ) );
	}

	[[nodiscard]] engine::fx::Result<size_t, ModelingError> addKeyframe( ModelingKeyframe key ) {
		if ( !std::isfinite( key.timeSec ) || key.timeSec < 0.0f ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::InvalidParameter );
		}
		if ( boneCount_ == 0u ) {
			boneCount_ = static_cast<uint32_t>( key.localPos.size() );
		}
		if ( key.localPos.size() != boneCount_ || key.localRot.size() != boneCount_ ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::BoneCountMismatch );
		}
		if ( key.localScale.size() != boneCount_ ) {
			key.localScale.assign( boneCount_, V3{ 1.0f, 1.0f, 1.0f } );
		}
		if ( maxKeys_ > 0u && keys_.size() >= maxKeys_ ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::CapacityExceeded );
		}
		for ( uint32_t b = 0u; b < boneCount_; ++b ) {
			if ( !detail::isFiniteV3( key.localPos[b] ) || !detail::isFiniteQuat( key.localRot[b] ) ||
				 !detail::isFiniteV3( key.localScale[b] ) ) {
				return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::NonFiniteTransform );
			}
			key.localRot[b] = engine::animation::quatNormalize( key.localRot[b] );
		}
		auto it =
			std::lower_bound( keys_.begin(), keys_.end(), key.timeSec,
							  []( const ModelingKeyframe& a, float t ) noexcept { return a.timeSec < t; } );
		if ( it != keys_.end() && std::fabs( it->timeSec - key.timeSec ) < 1e-5f ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::DuplicateName );
		}
		const size_t insertIdx = static_cast<size_t>( std::distance( keys_.begin(), it ) );
		keys_.insert( it, std::move( key ) );
		return engine::fx::Result<size_t, ModelingError>::success( insertIdx );
	}

	// Non-destructively edit a proposed breakdown/transition keyframe; strictly refuses to mutate Approved
	// anchors!
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, ModelingError>
	editBreakdownBone( size_t keyIndex, uint32_t boneIndex, V3 newLocalPos, Quat newLocalRot,
					   TcbParams newTcb ) {
		if ( keyIndex >= keys_.size() || boneIndex >= boneCount_ ) {
			return engine::fx::Result<engine::fx::Unit, ModelingError>::failure( ModelingError::NotFound );
		}
		if ( keys_[keyIndex].approvedPoseId != 0u ) {
			return engine::fx::Result<engine::fx::Unit, ModelingError>::failure(
				ModelingError::ApprovedPoseImmutable );
		}
		if ( !detail::isFiniteV3( newLocalPos ) || !detail::isFiniteQuat( newLocalRot ) ) {
			return engine::fx::Result<engine::fx::Unit, ModelingError>::failure(
				ModelingError::NonFiniteTransform );
		}
		keys_[keyIndex].localPos[boneIndex] = newLocalPos;
		keys_[keyIndex].localRot[boneIndex] = engine::animation::quatNormalize( newLocalRot );
		keys_[keyIndex].tcb = newTcb;
		return engine::fx::Result<engine::fx::Unit, ModelingError>::success( engine::fx::Unit{} );
	}

	// Zero-allocation hot-path spline evaluation (TCB Hermite + Shoemake Squad + reversible stylization + FK).
	bool evaluateAtTime( const SkeletonData& skel, float timeSec, PoseBuffer& outPose,
						 std::span<float> outMuscleActs = {}, bool* outLeftFootContact = nullptr,
						 bool* outRightFootContact = nullptr ) const noexcept {
		if ( keys_.empty() || outPose.boneCount < boneCount_ ) {
			return false;
		}
		const size_t keyCount = keys_.size();
		const float dur = durationSec();

		float evalT = timeSec;
		if ( looping_ && dur > 1e-6f ) {
			evalT = std::fmod( timeSec, dur );
			if ( evalT < 0.0f ) {
				evalT += dur;
			}
		} else {
			evalT = std::clamp( timeSec, keys_.front().timeSec, keys_.back().timeSec );
		}

		if ( keyCount == 1u ) {
			const auto& k = keys_[0];
			for ( uint32_t b = 0u; b < boneCount_; ++b ) {
				outPose.posX[b] = k.localPos[b].x;
				outPose.posY[b] = k.localPos[b].y;
				outPose.posZ[b] = k.localPos[b].z;
				outPose.rotX[b] = k.localRot[b].x;
				outPose.rotY[b] = k.localRot[b].y;
				outPose.rotZ[b] = k.localRot[b].z;
				outPose.rotW[b] = k.localRot[b].w;
				outPose.scaleX[b] = k.localScale[b].x;
				outPose.scaleY[b] = k.localScale[b].y;
				outPose.scaleZ[b] = k.localScale[b].z;
			}
			const float popScale = 1.0f + std::clamp( stylization_.musclePopGain, 0.0f, 3.0f );
			const size_t mCount = std::min( outMuscleActs.size(), k.muscleActivations.size() );
			for ( size_t m = 0u; m < mCount; ++m ) {
				outMuscleActs[m] = std::clamp( k.muscleActivations[m] * popScale, 0.0f, 1.0f );
			}
			if ( outLeftFootContact ) {
				*outLeftFootContact = k.leftFootContact;
			}
			if ( outRightFootContact ) {
				*outRightFootContact = k.rightFootContact;
			}
			detail::computePoseFkInPlace( skel, outPose );
			return true;
		}

		// Locate segment [i1, i2] containing evalT (zero alloc binary search).
		size_t i1 = 0u;
		size_t i2 = 1u;
		float dtCurr = 1.0f;
		float rawU = 0.0f;

		const float wrapGap = ( dur - keys_.back().timeSec ) + keys_.front().timeSec;
		if ( looping_ && wrapGap > 1e-6f &&
			 ( evalT >= keys_.back().timeSec || evalT < keys_.front().timeSec ) ) {
			i1 = keyCount - 1u;
			i2 = 0u;
			dtCurr = std::max( wrapGap, 1e-5f );
			const float elapsedSinceBack = ( evalT >= keys_.back().timeSec )
											   ? ( evalT - keys_.back().timeSec )
											   : ( ( dur - keys_.back().timeSec ) + evalT );
			rawU = std::clamp( elapsedSinceBack / dtCurr, 0.0f, 1.0f );
		} else {
			auto it =
				std::upper_bound( keys_.begin(), keys_.end(), evalT,
								  []( float t, const ModelingKeyframe& k ) noexcept { return t < k.timeSec; } );
			if ( it == keys_.begin() ) {
				i1 = 0u;
				i2 = 1u;
			} else if ( it == keys_.end() ) {
				i1 = keyCount - 2u;
				i2 = keyCount - 1u;
			} else {
				i2 = static_cast<size_t>( std::distance( keys_.begin(), it ) );
				i1 = i2 - 1u;
			}
			dtCurr = std::max( keys_[i2].timeSec - keys_[i1].timeSec, 1e-5f );
			rawU = std::clamp( ( evalT - keys_[i1].timeSec ) / dtCurr, 0.0f, 1.0f );
		}

		const size_t i0 = wrapKeyIndex( static_cast<int64_t>( i1 ) - 1 );
		const size_t i3 = wrapKeyIndex( static_cast<int64_t>( i2 ) + 1 );

		auto segDt = [&]( size_t a, size_t b ) noexcept -> float {
			if ( a == b ) {
				return dtCurr;
			}
			float d = keys_[b].timeSec - keys_[a].timeSec;
			if ( looping_ && d <= 0.0f && dur > 0.0f ) {
				d += dur;
			}
			return std::max( d, 1e-5f );
		};
		const float dtPrev = segDt( i0, i1 );
		const float dtNext = segDt( i2, i3 );

		// Reversible Timing-Snap Modifier: exact endpoints u=0 and u=1 preserved!
		const float snap = std::clamp( stylization_.timingSnapStrength, 0.0f, 1.0f );
		float u = rawU;
		if ( snap > 1e-6f ) {
			const float s1 = rawU * rawU * ( 3.0f - 2.0f * rawU );
			const float s2 = s1 * s1 * ( 3.0f - 2.0f * s1 );
			u = rawU + snap * ( s2 - rawU );
		}

		const ModelingKeyframe& k0 = keys_[i0];
		const ModelingKeyframe& k1 = keys_[i1];
		const ModelingKeyframe& k2 = keys_[i2];
		const ModelingKeyframe& k3 = keys_[i3];

		const float arcGain = std::clamp( stylization_.arcExaggeration, 0.0f, 2.0f );
		const float smearFactor = std::clamp( stylization_.smearStretchFactor, 0.0f, 1.0f );
		const float endpointEnvelope = 4.0f * u * ( 1.0f - u ); // 0 at approved anchor endpoints!

		for ( uint32_t b = 0u; b < boneCount_; ++b ) {
			V3 pos{};
			V3 velPerSec{};
			detail::evalTcbHermiteV3( k0.localPos[b], k1.localPos[b], k2.localPos[b], k3.localPos[b], dtPrev,
									  dtCurr, dtNext, u, k1.tcb.tension, k1.tcb.continuity, k1.tcb.bias,
									  k2.tcb.tension, k2.tcb.continuity, k2.tcb.bias, pos, velPerSec );

			if ( arcGain > 1e-6f ) {
				const V3 linearPos = k1.localPos[b] + ( k2.localPos[b] - k1.localPos[b] ) * u;
				pos = linearPos + ( pos - linearPos ) * ( 1.0f + arcGain );
			}

			const Quat rot = detail::evalSquadQuat( k0.localRot[b], k1.localRot[b], k2.localRot[b],
													k3.localRot[b], u, k1.tcb.tension, k2.tcb.tension );

			V3 scale = k1.localScale[b] + ( k2.localScale[b] - k1.localScale[b] ) * u;
			if ( smearFactor > 1e-6f && endpointEnvelope > 1e-4f ) {
				const float speed = simd_length( velPerSec );
				const float stretch =
					std::clamp( 1.0f + smearFactor * endpointEnvelope * std::min( speed * 0.002f, 0.65f ), 1.0f,
								maxSmearScale_ );
				const float invSqrtStretch = 1.0f / std::sqrt( stretch );
				scale = V3{ scale.x * stretch, scale.y * invSqrtStretch, scale.z * invSqrtStretch };
			}

			outPose.posX[b] = pos.x;
			outPose.posY[b] = pos.y;
			outPose.posZ[b] = pos.z;
			outPose.rotX[b] = rot.x;
			outPose.rotY[b] = rot.y;
			outPose.rotZ[b] = rot.z;
			outPose.rotW[b] = rot.w;
			outPose.scaleX[b] = scale.x;
			outPose.scaleY[b] = scale.y;
			outPose.scaleZ[b] = scale.z;
		}

		const float popScale = 1.0f + std::clamp( stylization_.musclePopGain, 0.0f, 3.0f );
		const size_t mCount = std::min( outMuscleActs.size(),
										std::min( k1.muscleActivations.size(), k2.muscleActivations.size() ) );
		for ( size_t m = 0u; m < mCount; ++m ) {
			const float a = k1.muscleActivations[m] + ( k2.muscleActivations[m] - k1.muscleActivations[m] ) * u;
			outMuscleActs[m] = std::clamp( a * popScale, 0.0f, 1.0f );
		}

		if ( outLeftFootContact ) {
			*outLeftFootContact = ( u < 0.5f ) ? k1.leftFootContact : k2.leftFootContact;
		}
		if ( outRightFootContact ) {
			*outRightFootContact = ( u < 0.5f ) ? k1.rightFootContact : k2.rightFootContact;
		}

		detail::computePoseFkInPlace( skel, outPose );
		return true;
	}
};

// Dense sampled frame payload used for auditing, multi-view rendering, and cold-offline HTML/SVG export.
struct SampledMotionFrame {
	uint32_t frameIndex = 0u;
	float timeSec = 0.0f;
	PosePhaseLabel phase = PosePhaseLabel::Transfer;
	std::string label{};
	std::vector<V3> localPos{};
	std::vector<Quat> localRot{};
	std::vector<V3> localScale{};
	std::vector<V3> modelPos{};
	std::vector<Quat> modelRot{};
	V3 centerOfMassCm{};
	std::vector<float> muscleActivations{};
	bool hasExplicitContacts = false;
	bool leftFootContact = false;
	bool rightFootContact = false;
	bool leftHandContact = false;
	bool rightHandContact = false;
};

struct SampledMotionClip {
	std::string title{};
	std::string sourceNote{};
	uint32_t boneCount = 0u;
	float sampleRateHz = 60.0f;
	bool looping = false;
	std::vector<SampledMotionFrame> frames{};
};

class ModelingClip {
	std::string title_{};
	std::string sourceNote_{};
	AnimationModelingGraphConfig cfg_{};
	std::vector<ModelingTrack> tracks_{};

public:
	ModelingClip() = default;
	ModelingClip( std::string title, std::string sourceNote, const AnimationModelingGraphConfig& cfg )
		: title_( std::move( title ) ), sourceNote_( std::move( sourceNote ) ), cfg_( cfg ) {}

	[[nodiscard]] const std::string& title() const noexcept { return title_; }
	[[nodiscard]] const std::string& sourceNote() const noexcept { return sourceNote_; }
	[[nodiscard]] const AnimationModelingGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] engine::fx::Result<size_t, ModelingError> addTrack( ModelingTrack track ) {
		if ( cfg_.maxTracks > 0u && tracks_.size() >= cfg_.maxTracks ) {
			return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::CapacityExceeded );
		}
		tracks_.push_back( std::move( track ) );
		return engine::fx::Result<size_t, ModelingError>::success( tracks_.size() - 1u );
	}

	[[nodiscard]] ModelingTrack* track( size_t index ) noexcept {
		return index < tracks_.size() ? &tracks_[index] : nullptr;
	}
	[[nodiscard]] const ModelingTrack* track( size_t index ) const noexcept {
		return index < tracks_.size() ? &tracks_[index] : nullptr;
	}
	[[nodiscard]] size_t trackCount() const noexcept { return tracks_.size(); }

	// Zero-allocation evaluation of primary track at `timeSec`.
	bool evaluateAtTime( const SkeletonData& skel, float timeSec, PoseBuffer& outPose,
						 std::span<float> outMuscleActs = {}, bool* outLeftFootContact = nullptr,
						 bool* outRightFootContact = nullptr ) const noexcept {
		if ( tracks_.empty() ) {
			return false;
		}
		return tracks_[0].evaluateAtTime( skel, timeSec, outPose, outMuscleActs, outLeftFootContact,
										  outRightFootContact );
	}

	// Sample the clip densely at `sampleRateHz` into a `SampledMotionClip`.
	[[nodiscard]] engine::fx::Result<SampledMotionClip, ModelingError>
	bakeSampledClip( const SkeletonData& skel, float sampleRateHz = 0.0f, uint32_t rootBone = 0u,
					 uint32_t muscleCount = 0u ) const {
		if ( tracks_.empty() || tracks_[0].keyframes().empty() ) {
			return engine::fx::Result<SampledMotionClip, ModelingError>::failure(
				ModelingError::InvalidParameter );
		}
		const ModelingTrack& base = tracks_[0];
		const float fps = ( sampleRateHz > 0.0f ) ? sampleRateHz : cfg_.defaultSampleRateHz;
		const float dur = base.durationSec();
		const uint32_t frameCount =
			base.isLooping() ? std::max<uint32_t>( 2u, static_cast<uint32_t>( std::lround( dur * fps ) ) )
							 : ( static_cast<uint32_t>( std::lround( dur * fps ) ) + 1u );
		if ( cfg_.maxEvaluatedFrames > 0u && frameCount > cfg_.maxEvaluatedFrames ) {
			return engine::fx::Result<SampledMotionClip, ModelingError>::failure(
				ModelingError::CapacityExceeded );
		}

		SampledMotionClip out{};
		out.title = title_;
		out.sourceNote = sourceNote_;
		out.boneCount = base.boneCount();
		out.sampleRateHz = fps;
		out.looping = base.isLooping();
		out.frames.resize( frameCount );

		PoseBuffer scratch{};
		scratch.resize( base.boneCount() );
		std::vector<float> actScratch( muscleCount, 0.0f );

		const auto keys = base.keyframes();
		for ( uint32_t f = 0u; f < frameCount; ++f ) {
			const float t = static_cast<float>( f ) / fps;
			bool lFoot = false;
			bool rFoot = false;
			(void)base.evaluateAtTime( skel, t, scratch, actScratch, &lFoot, &rFoot );

			SampledMotionFrame& sf = out.frames[f];
			sf.frameIndex = f;
			sf.timeSec = t;
			sf.localPos.resize( base.boneCount() );
			sf.localRot.resize( base.boneCount() );
			sf.localScale.resize( base.boneCount() );
			sf.modelPos.resize( base.boneCount() );
			sf.modelRot.resize( base.boneCount() );
			for ( uint32_t b = 0u; b < base.boneCount(); ++b ) {
				sf.localPos[b] = scratch.localPos( b );
				sf.localRot[b] = scratch.localRot( b );
				sf.localScale[b] = scratch.localScale( b );
				sf.modelPos[b] = scratch.modelPos( b );
				sf.modelRot[b] = scratch.modelRot( b );
			}
			sf.centerOfMassCm = ( rootBone < base.boneCount() ) ? scratch.modelPos( rootBone ) : V3{};
			sf.muscleActivations = actScratch;
			sf.hasExplicitContacts = true;
			sf.leftFootContact = lFoot;
			sf.rightFootContact = rFoot;

			// Assign nearest preceding keyframe phase label.
			sf.phase = keys.front().phase;
			sf.label = keys.front().label;
			for ( const auto& k : keys ) {
				if ( k.timeSec <= t + 0.5f / fps ) {
					sf.phase = k.phase;
					sf.label = k.label;
				}
			}
		}
		return engine::fx::Result<SampledMotionClip, ModelingError>::success( std::move( out ) );
	}
};

// ============================================================================
// 3. Automated Biomechanical Defect Auditor (All 7 Core Defect Detectors!)
// ============================================================================

enum class MotionDefectKind : uint8_t {
	FootSlide = 0,
	RootHeightPop = 1,
	HingedLumbarWaist = 2,
	LimbOverstretch = 3,
	JointRangeViolation = 4,
	LoopSeamJump = 5,
	MirroredRoboticTiming = 6,
};

[[nodiscard]] inline constexpr std::string_view motionDefectKindName( MotionDefectKind kind ) noexcept {
	switch ( kind ) {
		case MotionDefectKind::FootSlide:
			return "FootSlide";
		case MotionDefectKind::RootHeightPop:
			return "RootHeightPop";
		case MotionDefectKind::HingedLumbarWaist:
			return "HingedLumbarWaist";
		case MotionDefectKind::LimbOverstretch:
			return "LimbOverstretch";
		case MotionDefectKind::JointRangeViolation:
			return "JointRangeViolation";
		case MotionDefectKind::LoopSeamJump:
			return "LoopSeamJump";
		case MotionDefectKind::MirroredRoboticTiming:
			return "MirroredRoboticTiming";
	}
	return "Unknown";
}

enum class DefectSeverity : uint8_t {
	Info = 0,
	Warning = 1,
	Error = 2,
};

[[nodiscard]] inline constexpr std::string_view defectSeverityName( DefectSeverity sev ) noexcept {
	switch ( sev ) {
		case DefectSeverity::Info:
			return "info";
		case DefectSeverity::Warning:
			return "warning";
		case DefectSeverity::Error:
			return "error";
	}
	return "info";
}

// Fixed-footprint defect diagnostic (zero heap allocations on hot audit path!).
struct MotionDefect {
	MotionDefectKind kind = MotionDefectKind::FootSlide;
	uint32_t frameIndex = 0u;
	int32_t boneIndex = -1;
	float measuredValue = 0.0f;
	float threshold = 0.0f;
	DefectSeverity severity = DefectSeverity::Error;
	std::array<char, 160> messageBuf{};

	void setMessage( std::string_view msg ) noexcept {
		const size_t n = std::min( msg.size(), messageBuf.size() - 1u );
		std::memcpy( messageBuf.data(), msg.data(), n );
		messageBuf[n] = '\0';
	}

	[[nodiscard]] std::string_view message() const noexcept { return std::string_view( messageBuf.data() ); }
};

struct AnatomicalJointLimit {
	uint32_t boneIndex = 0u;
	V3 twistAxisLocal{ 0.0f, 0.0f, 1.0f };
	float maxSwingDeg = 90.0f;
	float minTwistDeg = -60.0f;
	float maxTwistDeg = 60.0f;
	float maxTotalAngleDeg = 120.0f;
};

struct BilateralLimbPair {
	uint32_t leftBone = 0u;
	uint32_t rightBone = 0u;
	bool expectAlternating = true;
};

struct AuditRigSpec {
	int32_t rootBone = 0;
	int32_t leftFootBone = -1;
	int32_t rightFootBone = -1;
	std::vector<uint32_t> extraFootBones{};
	std::vector<uint32_t> spineBones{}; // Articulated vertebrae (e.g. lumbar1, lumbar2, thoracic1, thoracic2)
	std::vector<AnatomicalJointLimit> jointLimits{};
	std::vector<BilateralLimbPair> bilateralPairs{};
	float floorZCm = 0.0f;
};

// Preallocated reusable scratch buffers guaranteeing 0 heap allocations during hot defect auditing!
struct DefectAuditScratch {
	std::vector<float> restBoneLengths{};
	std::vector<float> rootZ{};
	std::vector<float> centeredPop{};
	std::vector<float> onsetDeltaV{};
	std::vector<float> sigLx{};
	std::vector<float> sigRx{};
	std::vector<float> sigLz{};
	std::vector<float> sigRz{};

	void reserve( uint32_t maxBones, uint32_t maxFrames ) {
		restBoneLengths.reserve( maxBones );
		rootZ.reserve( maxFrames );
		centeredPop.reserve( maxFrames );
		onsetDeltaV.reserve( maxFrames );
		sigLx.reserve( maxFrames );
		sigRx.reserve( maxFrames );
		sigLz.reserve( maxFrames );
		sigRz.reserve( maxFrames );
	}
};

struct MotionAuditReport {
	uint32_t framesScanned = 0u;
	uint32_t bonesScanned = 0u;
	std::vector<MotionDefect> defects{};
	std::array<uint32_t, 7> countsByKind{};

	[[nodiscard]] bool isClean() const noexcept { return defects.empty(); }
	[[nodiscard]] uint32_t countOf( MotionDefectKind kind ) const noexcept {
		return countsByKind[static_cast<size_t>( kind )];
	}
};

// Zero-allocation-per-frame deterministic biomechanical defect scanner across ALL 7 core defects.
inline uint32_t auditMotionClipInto( const SkeletonData& skel, const SampledMotionClip& clip,
									 const AuditRigSpec& spec, const AnimationModelingGraphConfig& cfg,
									 DefectAuditScratch& scratch, std::span<MotionDefect> outDefects ) {
	const uint32_t frameCount = static_cast<uint32_t>( clip.frames.size() );
	const uint32_t boneCount = std::min( skel.boneCount(), clip.boneCount );
	if ( frameCount == 0u || boneCount == 0u ) {
		return 0u;
	}

	const uint32_t capLimit =
		( cfg.maxDefectsReported > 0u )
			? std::min<uint32_t>( cfg.maxDefectsReported, static_cast<uint32_t>( outDefects.size() ) )
			: static_cast<uint32_t>( outDefects.size() );
	uint32_t outCount = 0u;

	auto pushDefect = [&]( MotionDefectKind kind, uint32_t frameIdx, int32_t boneIdx, float measured,
						   float threshold, DefectSeverity sev, const char* fmtMsg ) noexcept {
		if ( outCount >= capLimit ) {
			return;
		}
		MotionDefect& d = outDefects[outCount++];
		d.kind = kind;
		d.frameIndex = frameIdx;
		d.boneIndex = boneIdx;
		d.measuredValue = measured;
		d.threshold = threshold;
		d.severity = sev;
		std::snprintf( d.messageBuf.data(), d.messageBuf.size(), "%s (measured=%.3f, limit=%.3f)", fmtMsg,
					   static_cast<double>( measured ), static_cast<double>( threshold ) );
	};

	const float fps = std::max( clip.sampleRateHz, 1.0f );
	const float dt = 1.0f / fps;

	// Compute bind-pose bone rest lengths (zero-alloc if scratch reserved).
	scratch.restBoneLengths.resize( boneCount );
	for ( uint32_t b = 0u; b < boneCount; ++b ) {
		const int16_t pi = skel.parentIndex[b];
		if ( pi >= 0 && static_cast<uint32_t>( pi ) < boneCount ) {
			scratch.restBoneLengths[b] = simd_length( skel.bindPos[b] );
		} else {
			scratch.restBoneLengths[b] = 0.0f;
		}
	}

	// ------------------------------------------------------------------------
	// Detector 1: FootSlide (planted foot horizontal slip while contact active)
	// ------------------------------------------------------------------------
	auto checkFootBone = [&]( int32_t footBone, bool isLeft, bool isRight ) noexcept {
		if ( footBone < 0 || static_cast<uint32_t>( footBone ) >= boneCount ) {
			return;
		}
		const uint32_t fb = static_cast<uint32_t>( footBone );
		for ( uint32_t f = 1u; f < frameCount; ++f ) {
			const auto& prevF = clip.frames[f - 1u];
			const auto& curF = clip.frames[f];
			if ( fb >= prevF.modelPos.size() || fb >= curF.modelPos.size() ) {
				continue;
			}
			auto isPlanted = [&]( const SampledMotionFrame& sf ) noexcept -> bool {
				if ( sf.hasExplicitContacts ) {
					if ( isLeft ) {
						return sf.leftFootContact;
					}
					if ( isRight ) {
						return sf.rightFootContact;
					}
				}
				return sf.modelPos[fb].z <= ( spec.floorZCm + cfg.footContactHeightThresholdCm );
			};
			if ( isPlanted( prevF ) && isPlanted( curF ) ) {
				const float dx = curF.modelPos[fb].x - prevF.modelPos[fb].x;
				const float dy = curF.modelPos[fb].y - prevF.modelPos[fb].y;
				const float stepCm = std::hypot( dx, dy );
				const float speedCmS = stepCm * fps;
				if ( stepCm > cfg.footSlideMaxStepCm || speedCmS > cfg.footSlideMaxSpeedCmPerSec ) {
					pushDefect( MotionDefectKind::FootSlide, f, footBone, stepCm, cfg.footSlideMaxStepCm,
								DefectSeverity::Error, "Planted foot horizontal slip" );
				}
			}
		}
	};
	checkFootBone( spec.leftFootBone, true, false );
	checkFootBone( spec.rightFootBone, false, true );
	for ( uint32_t extraFoot : spec.extraFootBones ) {
		checkFootBone( static_cast<int32_t>( extraFoot ), false, false );
	}

	// ------------------------------------------------------------------------
	// Detector 2: RootHeightPop (discontinuous pelvis/CoM vertical jump/accel)
	// ------------------------------------------------------------------------
	scratch.rootZ.resize( frameCount );
	scratch.centeredPop.assign( frameCount, 0.0f );
	scratch.onsetDeltaV.assign( frameCount, 0.0f );

	for ( uint32_t f = 0u; f < frameCount; ++f ) {
		const auto& sf = clip.frames[f];
		if ( spec.rootBone >= 0 && static_cast<uint32_t>( spec.rootBone ) < sf.modelPos.size() ) {
			scratch.rootZ[f] = sf.modelPos[static_cast<size_t>( spec.rootBone )].z;
		} else {
			scratch.rootZ[f] = sf.centerOfMassCm.z;
		}
	}
	for ( uint32_t f = 1u; f + 1u < frameCount; ++f ) {
		scratch.centeredPop[f] =
			std::fabs( scratch.rootZ[f] - 0.5f * ( scratch.rootZ[f - 1u] + scratch.rootZ[f + 1u] ) );
	}
	for ( uint32_t f = 2u; f < frameCount; ++f ) {
		const float dzPrev = scratch.rootZ[f - 1u] - scratch.rootZ[f - 2u];
		const float dzCurr = scratch.rootZ[f] - scratch.rootZ[f - 1u];
		scratch.onsetDeltaV[f] = std::fabs( dzCurr - dzPrev );
	}

	const float invDt2 = 1.0f / ( dt * dt );
	for ( uint32_t f = 1u; f < frameCount; ++f ) {
		const float popCm = scratch.centeredPop[f];
		const float centeredAccel = ( 2.0f * popCm ) * invDt2;
		const bool centeredViol = ( f + 1u < frameCount ) && ( popCm > cfg.rootHeightPopMaxDeltaCm ||
															   centeredAccel > cfg.rootHeightPopMaxAccelCmS2 );
		const bool isStrictCenteredPeak =
			centeredViol && ( popCm > scratch.centeredPop[f - 1u] ) && ( popCm > scratch.centeredPop[f + 1u] );

		if ( isStrictCenteredPeak ) {
			pushDefect( MotionDefectKind::RootHeightPop, f, spec.rootBone, popCm, cfg.rootHeightPopMaxDeltaCm,
						DefectSeverity::Error, "Discontinuous root vertical height spike" );
			continue;
		}

		// Catch step discontinuities (onset at frame f where centeredPop[f-1] == centeredPop[f]).
		if ( f >= 2u ) {
			const float dv = scratch.onsetDeltaV[f];
			const float onsetAccel = dv * invDt2;
			const bool onsetViol =
				( dv > cfg.rootHeightPopMaxDeltaCm ) || ( onsetAccel > cfg.rootHeightPopMaxAccelCmS2 );
			const bool prevWasCenteredPeak =
				( f >= 2u ) &&
				( scratch.centeredPop[f - 1u] > cfg.rootHeightPopMaxDeltaCm ||
				  2.0f * scratch.centeredPop[f - 1u] * invDt2 > cfg.rootHeightPopMaxAccelCmS2 ) &&
				( scratch.centeredPop[f - 1u] > scratch.centeredPop[f - 2u] ) &&
				( scratch.centeredPop[f - 1u] > scratch.centeredPop[f] );
			const bool nextIsCenteredPeak = ( f + 2u < frameCount ) &&
											( scratch.centeredPop[f + 1u] > scratch.centeredPop[f] ) &&
											( scratch.centeredPop[f + 1u] > scratch.centeredPop[f + 2u] );
			const bool prevOnsetViol = ( scratch.onsetDeltaV[f - 1u] > cfg.rootHeightPopMaxDeltaCm ) ||
									   ( scratch.onsetDeltaV[f - 1u] * invDt2 > cfg.rootHeightPopMaxAccelCmS2 );
			if ( onsetViol && !prevWasCenteredPeak && !nextIsCenteredPeak && !prevOnsetViol ) {
				pushDefect( MotionDefectKind::RootHeightPop, f, spec.rootBone, dv, cfg.rootHeightPopMaxDeltaCm,
							DefectSeverity::Error, "Discontinuous root vertical step pop" );
			}
		}
	}

	// ------------------------------------------------------------------------
	// Detector 3: HingedLumbarWaist (excessive single-vertebra bend ratio)
	// ------------------------------------------------------------------------
	if ( spec.spineBones.size() >= 2u ) {
		for ( uint32_t f = 0u; f < frameCount; ++f ) {
			const auto& sf = clip.frames[f];
			float totalBendDeg = 0.0f;
			float maxJointDeg = 0.0f;
			int32_t maxBone = -1;
			for ( uint32_t sb : spec.spineBones ) {
				if ( sb >= boneCount || sb >= sf.localRot.size() ) {
					continue;
				}
				const float deg =
					engine::animation::quatAngleBetween( skel.bindRot[sb], sf.localRot[sb] ) * kModelRadToDeg;
				totalBendDeg += deg;
				if ( deg > maxJointDeg ) {
					maxJointDeg = deg;
					maxBone = static_cast<int32_t>( sb );
				}
			}
			if ( totalBendDeg >= cfg.hingedWaistMinTotalBendDeg ) {
				const float share = maxJointDeg / std::max( totalBendDeg, 1e-4f );
				if ( share > cfg.hingedWaistMaxShareRatio ) {
					pushDefect( MotionDefectKind::HingedLumbarWaist, f, maxBone, share,
								cfg.hingedWaistMaxShareRatio, DefectSeverity::Error,
								"Single-vertebra lumbar waist hinge concentration" );
				} else if ( maxJointDeg > cfg.hingedWaistMaxSingleJointDeg ) {
					pushDefect( MotionDefectKind::HingedLumbarWaist, f, maxBone, maxJointDeg,
								cfg.hingedWaistMaxSingleJointDeg, DefectSeverity::Warning,
								"Single spine segment exceeds bend angle limit" );
				}
			}
		}
	}

	// ------------------------------------------------------------------------
	// Detector 4: LimbOverstretch (bone length exceeding measured rest length)
	// ------------------------------------------------------------------------
	for ( uint32_t f = 0u; f < frameCount; ++f ) {
		const auto& sf = clip.frames[f];
		for ( uint32_t b = 1u; b < boneCount; ++b ) {
			const float restLen = scratch.restBoneLengths[b];
			if ( restLen <= 1.0f ) {
				continue;
			}
			const int16_t pi = skel.parentIndex[b];
			if ( pi < 0 || static_cast<uint32_t>( pi ) >= sf.modelPos.size() || b >= sf.modelPos.size() ) {
				continue;
			}
			const float liveLen = simd_length( sf.modelPos[b] - sf.modelPos[static_cast<size_t>( pi )] );
			const float stretchRatio = ( liveLen - restLen ) / restLen;
			if ( stretchRatio > cfg.limbOverstretchMaxRatio ) {
				pushDefect( MotionDefectKind::LimbOverstretch, f, static_cast<int32_t>( b ), stretchRatio,
							cfg.limbOverstretchMaxRatio, DefectSeverity::Error,
							"Bone segment overstretched beyond rest length tolerance" );
			}
		}
	}

	// ------------------------------------------------------------------------
	// Detector 5: JointRangeViolation (anatomical swing/twist/total ROM bounds)
	// ------------------------------------------------------------------------
	for ( uint32_t f = 0u; f < frameCount; ++f ) {
		const auto& sf = clip.frames[f];
		for ( const auto& lim : spec.jointLimits ) {
			if ( lim.boneIndex >= boneCount || lim.boneIndex >= sf.localRot.size() ) {
				continue;
			}
			const Quat qBind = engine::animation::quatNormalize( skel.bindRot[lim.boneIndex] );
			const Quat qCur = engine::animation::quatNormalize( sf.localRot[lim.boneIndex] );
			Quat qRel = engine::animation::quatNormalize(
				engine::animation::quatMul( engine::animation::quatConj( qBind ), qCur ) );
			if ( qRel.w < 0.0f ) {
				qRel = Quat{ -qRel.x, -qRel.y, -qRel.z, -qRel.w };
			}

			const float totalDeg = engine::animation::quatAngleBetween( qBind, qCur ) * kModelRadToDeg;
			const float axLen = simd_length( lim.twistAxisLocal );
			const V3 axis = ( axLen > 1e-5f ) ? ( lim.twistAxisLocal / axLen ) : V3{ 0.0f, 0.0f, 1.0f };
			const V3 qv{ qRel.x, qRel.y, qRel.z };
			const float proj = simd_dot( qv, axis );
			const Quat qTwist =
				engine::animation::quatNormalize( Quat{ axis.x * proj, axis.y * proj, axis.z * proj, qRel.w } );
			const float twistSin = simd_dot( V3{ qTwist.x, qTwist.y, qTwist.z }, axis );
			const float twistDeg = 2.0f * std::atan2( twistSin, qTwist.w ) * kModelRadToDeg;
			const Quat qSwing = engine::animation::quatNormalize(
				engine::animation::quatMul( qRel, engine::animation::quatConj( qTwist ) ) );
			const float swingDeg =
				engine::animation::quatAngleBetween( Quat::identity(), qSwing ) * kModelRadToDeg;

			const float tol = cfg.jointRangeToleranceDeg;
			if ( totalDeg > lim.maxTotalAngleDeg + tol ) {
				pushDefect( MotionDefectKind::JointRangeViolation, f, static_cast<int32_t>( lim.boneIndex ),
							totalDeg, lim.maxTotalAngleDeg, DefectSeverity::Error, "Joint total ROM exceeded" );
			} else if ( swingDeg > lim.maxSwingDeg + tol ) {
				pushDefect( MotionDefectKind::JointRangeViolation, f, static_cast<int32_t>( lim.boneIndex ),
							swingDeg, lim.maxSwingDeg, DefectSeverity::Error,
							"Joint swing cone limit exceeded" );
			} else if ( twistDeg < lim.minTwistDeg - tol ) {
				pushDefect( MotionDefectKind::JointRangeViolation, f, static_cast<int32_t>( lim.boneIndex ),
							twistDeg, lim.minTwistDeg, DefectSeverity::Error,
							"Joint minimum axial twist violated" );
			} else if ( twistDeg > lim.maxTwistDeg + tol ) {
				pushDefect( MotionDefectKind::JointRangeViolation, f, static_cast<int32_t>( lim.boneIndex ),
							twistDeg, lim.maxTwistDeg, DefectSeverity::Error,
							"Joint maximum axial twist violated" );
			}
		}
	}

	// ------------------------------------------------------------------------
	// Detector 6: LoopSeamJump (position or rotation discontinuity at wrap)
	// ------------------------------------------------------------------------
	if ( clip.looping && frameCount >= 3u ) {
		const uint32_t last = frameCount - 1u;
		const auto& f0 = clip.frames[0];
		const auto& fLast = clip.frames[last];
		const auto& fPrev = clip.frames[last - 1u];

		const uint32_t rIdx = ( spec.rootBone >= 0 && static_cast<uint32_t>( spec.rootBone ) < boneCount )
								  ? static_cast<uint32_t>( spec.rootBone )
								  : 0u;
		float worstPosErr = 0.0f;
		int32_t worstPosBone = static_cast<int32_t>( rIdx );
		float worstRotErrDeg = 0.0f;
		int32_t worstRotBone = static_cast<int32_t>( rIdx );

		// Root height continuity across loop wrap.
		const bool hasRoot =
			( rIdx < f0.modelPos.size() && rIdx < fLast.modelPos.size() && rIdx < fPrev.modelPos.size() );
		if ( hasRoot ) {
			const float z0 = f0.modelPos[rIdx].z;
			const float zLast = fLast.modelPos[rIdx].z;
			const float zPrev = fPrev.modelPos[rIdx].z;
			const float rootZErr =
				std::min( std::fabs( z0 - zLast ), std::fabs( z0 - ( 2.0f * zLast - zPrev ) ) );
			if ( rootZErr > worstPosErr ) {
				worstPosErr = rootZErr;
				worstPosBone = static_cast<int32_t>( rIdx );
			}
		}

		for ( uint32_t b = 0u; b < boneCount; ++b ) {
			if ( hasRoot && b < f0.modelPos.size() && b < fLast.modelPos.size() && b < fPrev.modelPos.size() ) {
				const V3 rel0 = f0.modelPos[b] - f0.modelPos[rIdx];
				const V3 relLast = fLast.modelPos[b] - fLast.modelPos[rIdx];
				const V3 relPrev = fPrev.modelPos[b] - fPrev.modelPos[rIdx];
				const float posErr = std::min( simd_length( rel0 - relLast ),
											   simd_length( rel0 - ( 2.0f * relLast - relPrev ) ) );
				if ( posErr > worstPosErr ) {
					worstPosErr = posErr;
					worstPosBone = static_cast<int32_t>( b );
				}
			}

			if ( b < f0.localRot.size() && b < fLast.localRot.size() && b < fPrev.localRot.size() ) {
				const Quat q0 = f0.localRot[b];
				const Quat qL = fLast.localRot[b];
				const Quat qP = fPrev.localRot[b];
				const Quat qStep = engine::animation::quatMul( engine::animation::quatConj( qP ), qL );
				const Quat qPred = engine::animation::quatNormalize( engine::animation::quatMul( qL, qStep ) );
				const float rErr = std::min( engine::animation::quatAngleBetween( q0, qL ),
											 engine::animation::quatAngleBetween( q0, qPred ) ) *
								   kModelRadToDeg;
				if ( rErr > worstRotErrDeg ) {
					worstRotErrDeg = rErr;
					worstRotBone = static_cast<int32_t>( b );
				}
			}
		}

		if ( worstPosErr > cfg.loopSeamMaxPosJumpCm ) {
			pushDefect( MotionDefectKind::LoopSeamJump, last, worstPosBone, worstPosErr,
						cfg.loopSeamMaxPosJumpCm, DefectSeverity::Error,
						"Position discontinuity across loop seam" );
		} else if ( worstRotErrDeg > cfg.loopSeamMaxRotJumpDeg ) {
			pushDefect( MotionDefectKind::LoopSeamJump, last, worstRotBone, worstRotErrDeg,
						cfg.loopSeamMaxRotJumpDeg, DefectSeverity::Error,
						"Rotation discontinuity across loop seam" );
		}
	}

	// ------------------------------------------------------------------------
	// Detector 7: MirroredRoboticTiming (near-zero phase offset on alternating pairs)
	// ------------------------------------------------------------------------
	if ( frameCount >= 4u ) {
		scratch.sigLx.resize( frameCount );
		scratch.sigRx.resize( frameCount );
		scratch.sigLz.resize( frameCount );
		scratch.sigRz.resize( frameCount );
		const uint32_t rIdx = ( spec.rootBone >= 0 && static_cast<uint32_t>( spec.rootBone ) < boneCount )
								  ? static_cast<uint32_t>( spec.rootBone )
								  : 0u;

		for ( const auto& pair : spec.bilateralPairs ) {
			if ( !pair.expectAlternating || pair.leftBone >= boneCount || pair.rightBone >= boneCount ) {
				continue;
			}
			bool allFramesValid = true;
			for ( uint32_t f = 0u; f < frameCount; ++f ) {
				const size_t mpSize = clip.frames[f].modelPos.size();
				if ( rIdx >= mpSize || pair.leftBone >= mpSize || pair.rightBone >= mpSize ) {
					allFramesValid = false;
					break;
				}
			}
			if ( !allFramesValid ) {
				continue;
			}
			float meanLx = 0.0f, meanRx = 0.0f, meanLz = 0.0f, meanRz = 0.0f;
			for ( uint32_t f = 0u; f < frameCount; ++f ) {
				const V3 rootP = clip.frames[f].modelPos[rIdx];
				const V3 lP = clip.frames[f].modelPos[pair.leftBone] - rootP;
				const V3 rP = clip.frames[f].modelPos[pair.rightBone] - rootP;
				scratch.sigLx[f] = lP.x;
				scratch.sigRx[f] = rP.x;
				scratch.sigLz[f] = lP.z;
				scratch.sigRz[f] = rP.z;
				meanLx += lP.x;
				meanRx += rP.x;
				meanLz += lP.z;
				meanRz += rP.z;
			}
			const float invN = 1.0f / static_cast<float>( frameCount );
			meanLx *= invN;
			meanRx *= invN;
			meanLz *= invN;
			meanRz *= invN;

			float energyL = 0.0f;
			float energyR = 0.0f;
			for ( uint32_t f = 0u; f < frameCount; ++f ) {
				scratch.sigLx[f] -= meanLx;
				scratch.sigRx[f] -= meanRx;
				scratch.sigLz[f] -= meanLz;
				scratch.sigRz[f] -= meanRz;
				energyL += scratch.sigLx[f] * scratch.sigLx[f] + scratch.sigLz[f] * scratch.sigLz[f];
				energyR += scratch.sigRx[f] * scratch.sigRx[f] + scratch.sigRz[f] * scratch.sigRz[f];
			}
			const float stdL = std::sqrt( energyL * invN );
			const float stdR = std::sqrt( energyR * invN );
			if ( stdL < cfg.mirroredTimingMinMotionCm || stdR < cfg.mirroredTimingMinMotionCm ) {
				continue;
			}

			const float denom = std::sqrt( std::max( energyL * energyR, 1e-8f ) );
			float bestCorr = -2.0f;
			uint32_t bestLag = 0u;
			float corrZero = 0.0f;

			for ( uint32_t lag = 0u; lag < frameCount; ++lag ) {
				float dotSum = 0.0f;
				for ( uint32_t f = 0u; f < frameCount; ++f ) {
					const uint32_t g = ( f + lag ) % frameCount;
					dotSum += scratch.sigLx[f] * scratch.sigRx[g] + scratch.sigLz[f] * scratch.sigRz[g];
				}
				const float c = dotSum / denom;
				if ( lag == 0u ) {
					corrZero = c;
				}
				if ( c > bestCorr ) {
					bestCorr = c;
					bestLag = lag;
				}
			}

			const uint32_t wrappedLag = std::min( bestLag, frameCount - bestLag );
			const float phaseOffsetCycles = static_cast<float>( wrappedLag ) * invN;

			if ( phaseOffsetCycles < cfg.mirroredTimingMinPhaseOffsetCycles &&
				 corrZero > cfg.mirroredTimingMaxZeroLagCorr ) {
				// Pinpoint exact frame of maximum synchronized bilateral lockstep excursion.
				uint32_t peakFrame = 0u;
				float bestSync = -1.0f;
				for ( uint32_t f = 0u; f < frameCount; ++f ) {
					const float syncScore =
						scratch.sigLx[f] * scratch.sigRx[f] + scratch.sigLz[f] * scratch.sigRz[f];
					if ( syncScore > bestSync ) {
						bestSync = syncScore;
						peakFrame = f;
					}
				}
				pushDefect( MotionDefectKind::MirroredRoboticTiming, peakFrame,
							static_cast<int32_t>( pair.leftBone ), phaseOffsetCycles,
							cfg.mirroredTimingMinPhaseOffsetCycles, DefectSeverity::Error,
							"Alternating bilateral limbs locked in near-zero phase offset" );
			}
		}
	}

	return outCount;
}

// Convenience wrapper returning a structured MotionAuditReport.
[[nodiscard]] inline MotionAuditReport auditMotionClip( const SkeletonData& skel, const SampledMotionClip& clip,
														const AuditRigSpec& spec,
														const AnimationModelingGraphConfig& cfg ) {
	MotionAuditReport report{};
	report.framesScanned = static_cast<uint32_t>( clip.frames.size() );
	report.bonesScanned = std::min( skel.boneCount(), clip.boneCount );

	const size_t maxOut =
		( cfg.maxDefectsReported > 0u ) ? static_cast<size_t>( cfg.maxDefectsReported ) : size_t( 4096u );
	std::vector<MotionDefect> buf( maxOut );
	DefectAuditScratch scratch{};
	scratch.reserve( report.bonesScanned, report.framesScanned );
	const uint32_t count = auditMotionClipInto( skel, clip, spec, cfg, scratch, buf );
	buf.resize( count );
	for ( const auto& d : buf ) {
		++report.countsByKind[static_cast<size_t>( d.kind )];
	}
	report.defects = std::move( buf );
	return report;
}

// ============================================================================
// 4. Native Cold-Offline Portable Review Bundle Exporter (HTML5 + SVG Sheet)
// ============================================================================

struct ReviewBoneMetadata {
	std::string name{};
	int16_t parent = -1;
	AnatomicalSide side = AnatomicalSide::Center;
	float capsuleRadiusCm = 4.2f;
};

struct ReviewMuscleLink {
	uint32_t originBone = 0u;
	uint32_t insertionBone = 0u;
	AnatomicalSide side = AnatomicalSide::Center;
};

struct ReviewPoseMark {
	uint32_t number = 1u;
	uint32_t frameIndex = 0u;
	PosePhaseLabel phase = PosePhaseLabel::Transfer;
	std::string label{};
};

struct OfflineReviewBundleInput {
	const SampledMotionClip* clip = nullptr;
	const ApprovedPoseVault* vault = nullptr;
	const MotionAuditReport* auditReport = nullptr;
	const AnatomicalWireframeStudioConfig* studioCfg = nullptr;
	std::vector<ReviewBoneMetadata> bones{};
	std::vector<ReviewMuscleLink> muscles{};
	std::vector<uint32_t> motionArcBones{};
	std::vector<ReviewPoseMark> poseMarks{};
	float floorZCm = 0.0f;
	uint32_t rootBone = 0u;
};

// Emit a 100% self-contained cold-offline HTML5 interactive wireframe review studio!
// Zero external scripts, zero fonts, zero CDNs, zero http:// or https:// URLs!
[[nodiscard]] inline std::string exportOfflineReviewHtml( const OfflineReviewBundleInput& input,
														  const AnimationModelingGraphConfig& cfg ) {
	if ( input.clip == nullptr || input.clip->frames.empty() ) {
		return {};
	}
	const SampledMotionClip& clip = *input.clip;
	const AnatomicalWireframeStudioConfig defaultStudio{};
	const AnatomicalWireframeStudioConfig& sc = input.studioCfg ? *input.studioCfg : defaultStudio;

	// Build auto pose marks covering Anticipation -> Recovery if caller omitted custom marks.
	std::vector<ReviewPoseMark> marks = input.poseMarks;
	if ( marks.empty() ) {
		const size_t nFrames = clip.frames.size();
		const size_t markCount = std::min<size_t>( nFrames, 6u );
		for ( size_t i = 0u; i < markCount; ++i ) {
			const uint32_t fIdx = ( markCount > 1u )
									  ? static_cast<uint32_t>( std::lround(
											double( i ) * double( nFrames - 1u ) / double( markCount - 1u ) ) )
									  : 0u;
			marks.push_back( ReviewPoseMark{
				static_cast<uint32_t>( i + 1u ),
				fIdx,
				clip.frames[fIdx].phase,
				clip.frames[fIdx].label.empty() ? std::string( posePhaseDisplayName( clip.frames[fIdx].phase ) )
												: clip.frames[fIdx].label,
			} );
		}
	}

	// Serialize embedded JSON payload cleanly.
	std::ostringstream payload;
	payload << std::fixed << std::setprecision( 2 );
	payload << "{\"title\":\"" << detail::escapeJsonString( clip.title ) << "\",";
	payload << "\"source\":\"" << detail::escapeJsonString( clip.sourceNote ) << "\",";
	payload << "\"fps\":" << clip.sampleRateHz << ",\"loop\":" << ( clip.looping ? "true" : "false" ) << ",";
	payload << "\"floorZ\":" << input.floorZCm << ",\"rootBone\":" << input.rootBone
			<< ",\"hasAudit\":" << ( input.auditReport != nullptr ? "true" : "false" ) << ",";
	payload << "\"palette\":{";
	payload << "\"center\":\"" << detail::rgba8ToCssHex( sc.paletteCenterRgba ) << "\",";
	payload << "\"left\":\"" << detail::rgba8ToCssHex( sc.paletteLeftRgba ) << "\",";
	payload << "\"right\":\"" << detail::rgba8ToCssHex( sc.paletteRightRgba ) << "\",";
	payload << "\"tendon\":\"" << detail::rgba8ToCssHex( sc.paletteTendonRgba ) << "\",";
	payload << "\"silFg\":\"" << detail::rgba8ToCssHex( sc.paletteSilhouetteFgRgba ) << "\",";
	payload << "\"silBg\":\"" << detail::rgba8ToCssHex( sc.paletteSilhouetteBgRgba ) << "\",";
	payload << "\"bg\":\"" << detail::rgba8ToCssHex( sc.paletteStudioBgRgba ) << "\"},";

	payload << "\"bones\":[";
	for ( size_t b = 0u; b < input.bones.size(); ++b ) {
		if ( b > 0u ) {
			payload << ',';
		}
		const auto& bm = input.bones[b];
		payload << "{\"n\":\"" << detail::escapeJsonString( bm.name ) << "\",\"p\":" << bm.parent
				<< ",\"s\":" << static_cast<uint32_t>( bm.side ) << ",\"r\":" << bm.capsuleRadiusCm << '}';
	}
	payload << "],\"muscles\":[";
	for ( size_t m = 0u; m < input.muscles.size(); ++m ) {
		if ( m > 0u ) {
			payload << ',';
		}
		payload << "{\"a\":" << input.muscles[m].originBone << ",\"b\":" << input.muscles[m].insertionBone
				<< ",\"s\":" << static_cast<uint32_t>( input.muscles[m].side ) << '}';
	}
	payload << "],\"arcBones\":[";
	for ( size_t i = 0u; i < input.motionArcBones.size(); ++i ) {
		if ( i > 0u ) {
			payload << ',';
		}
		payload << input.motionArcBones[i];
	}
	payload << "],\"marks\":[";
	for ( size_t i = 0u; i < marks.size(); ++i ) {
		if ( i > 0u ) {
			payload << ',';
		}
		payload << "{\"num\":" << marks[i].number << ",\"f\":" << marks[i].frameIndex << ",\"phase\":\""
				<< posePhaseDisplayName( marks[i].phase ) << "\",\"label\":\""
				<< detail::escapeJsonString( marks[i].label ) << "\"}";
	}
	payload << "],\"approved\":[";
	if ( input.vault != nullptr ) {
		const auto entries = input.vault->entries();
		for ( size_t i = 0u; i < entries.size(); ++i ) {
			if ( i > 0u ) {
				payload << ',';
			}
			char hexBuf[16]{};
			std::snprintf( hexBuf, sizeof( hexBuf ), "%08X", entries[i].crc32 );
			payload << "{\"id\":" << entries[i].approvalId << ",\"name\":\""
					<< detail::escapeJsonString( entries[i].name ) << "\",\"crc\":\"" << hexBuf << "\"}";
		}
	}
	payload << "],\"defects\":[";
	if ( input.auditReport != nullptr ) {
		for ( size_t i = 0u; i < input.auditReport->defects.size(); ++i ) {
			if ( i > 0u ) {
				payload << ',';
			}
			const auto& d = input.auditReport->defects[i];
			payload << "{\"k\":\"" << motionDefectKindName( d.kind ) << "\",\"f\":" << d.frameIndex
					<< ",\"b\":" << d.boneIndex << ",\"sev\":\"" << defectSeverityName( d.severity )
					<< "\",\"msg\":\"" << detail::escapeJsonString( d.message() ) << "\"}";
		}
	}
	payload << "],\"frames\":[";
	for ( size_t f = 0u; f < clip.frames.size(); ++f ) {
		if ( f > 0u ) {
			payload << ',';
		}
		const auto& sf = clip.frames[f];
		payload << "{\"f\":" << sf.frameIndex << ",\"ph\":\"" << posePhaseDisplayName( sf.phase )
				<< "\",\"com\":[" << sf.centerOfMassCm.x << ',' << sf.centerOfMassCm.y << ','
				<< sf.centerOfMassCm.z << "],\"c\":[" << ( sf.leftFootContact ? 1 : 0 ) << ','
				<< ( sf.rightFootContact ? 1 : 0 ) << "],\"p\":[";
		for ( size_t b = 0u; b < sf.modelPos.size(); ++b ) {
			if ( b > 0u ) {
				payload << ',';
			}
			payload << '[' << sf.modelPos[b].x << ',' << sf.modelPos[b].y << ',' << sf.modelPos[b].z << ']';
		}
		payload << "],\"a\":[";
		for ( size_t m = 0u; m < sf.muscleActivations.size(); ++m ) {
			if ( m > 0u ) {
				payload << ',';
			}
			payload << sf.muscleActivations[m];
		}
		payload << "]}";
	}
	payload << "]}";

	std::ostringstream html;
	html
		<< "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
		<< "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
		<< "<title>" << detail::escapeXmlText( clip.title ) << " — Offline Wireframe Studio</title>\n"
		<< "<style>\n"
		<< "*{box-sizing:border-box}html,body{margin:0;background:#0b121a;color:#dce8ee;"
		<< "font:14px/1.4 -apple-system,BlinkMacSystemFont,Segoe UI,sans-serif}\n"
		<< "body{padding:14px 18px;max-width:1520px;margin:0 auto}\n"
		<< "header,.bar,.row{display:flex;align-items:center;gap:8px;flex-wrap:wrap}\n"
		<< "header{justify-content:space-between;margin-bottom:10px}\n"
		<< "h1{margin:0;font-size:19px;color:#fff3dc}small{color:#9ab6c4}\n"
		<< "#stage{display:grid;grid-template-columns:1.8fr 1fr;grid-template-rows:1fr 1fr;gap:8px;"
		<< "height:min(72vh," << cfg.offlineHtmlDefaultHeight << "px)}\n"
		<< "#stage.solo{grid-template-columns:1fr;grid-template-rows:1fr}\n"
		<< "#stage.solo .pane:not(:first-child){display:none}\n"
		<< ".pane{position:relative;background:#0e1720;border:1px solid "
		   "#243848;border-radius:8px;overflow:hidden}\n"
		<< ".pane:first-child{grid-row:1/-1}\n"
		<< "canvas{display:block;width:100%;height:100%;cursor:grab;touch-action:none}\n"
		<< "canvas:active{cursor:grabbing}\n"
		<< ".tag{position:absolute;left:10px;top:8px;background:#0b121acc;padding:3px "
		   "8px;border-radius:4px;font-size:12px}\n"
		<< "button,select{font:inherit;color:#d6e9ef;background:#142532;border:1px solid "
		   "#304b5d;border-radius:5px;"
		<< "padding:5px 10px;cursor:pointer}\n"
		<< "button.on,button:hover{background:#1b454b;border-color:#5ce0cb;color:#eafffb}\n"
		<< "#playBtn{background:#52eed2;color:#082024;font-weight:700;min-width:74px}\n"
		<< "input[type=range]{flex:1;min-width:140px;accent-color:#52eed2}\n"
		<< ".bar{margin-top:9px}.pill{padding:2px 8px;border-radius:99px;font-size:12px;background:#16313a}\n"
		<< ".ok{color:#5ff0a8;border:1px solid #2c6d4e}.err{color:#ff7b7b;border:1px solid "
		   "#8a3030;cursor:pointer}\n"
		<< "#defects{margin-top:8px;display:flex;gap:6px;flex-wrap:wrap}\n"
		<< "</style>\n</head>\n<body>\n"
		<< "<header><div><h1 id=\"title\"></h1><small id=\"meta\"></small></div>"
		<< "<div class=\"row\" id=\"vaultBadges\"></div></header>\n"
		<< "<div id=\"stage\">\n"
		<< "  <div class=\"pane\"><canvas id=\"cvMain\" width=\"" << cfg.offlineHtmlDefaultWidth
		<< "\" height=\"" << cfg.offlineHtmlDefaultHeight
		<< "\"></canvas><span class=\"tag\" id=\"mainTag\">Ortho Side</span></div>\n"
		<< "  <div class=\"pane\"><canvas id=\"cvFront\" width=\"640\" height=\"360\"></canvas><span "
		   "class=\"tag\">Ortho Front</span></div>\n"
		<< "  <div class=\"pane\"><canvas id=\"cvIso\" width=\"640\" height=\"360\"></canvas><span "
		   "class=\"tag\">Three-Quarter</span></div>\n"
		<< "</div>\n"
		<< "<div class=\"bar\">\n"
		<< "  <button id=\"playBtn\">Pause</button><button id=\"prevBtn\">-1</button><button "
		   "id=\"nextBtn\">+1</button>"
		<< "<button id=\"resetBtn\">Start</button>\n"
		<< "  <select id=\"speedSel\" aria-label=\"Playback speed\">"
		<< "<option value=\"0.1\">0.1x</option><option value=\"0.25\">0.25x</option><option "
		   "value=\"0.5\">0.5x</option>"
		<< "<option value=\"1\" selected>1.0x</option><option value=\"1.5\">1.5x</option><option "
		   "value=\"2\">2.0x</option></select>\n"
		<< "  <input type=\"range\" id=\"scrubber\" min=\"0\" max=\"0\" value=\"0\">\n"
		<< "  <span id=\"frameOut\" style=\"font-family:ui-monospace,monospace\"></span>\n"
		<< "</div>\n"
		<< "<div class=\"bar\" id=\"camBar\">\n"
		<< "  <button data-cam=\"side\" class=\"on\">Side</button><button data-cam=\"front\">Front</button>"
		<< "<button data-cam=\"iso\">3/4</button><button data-cam=\"rear\">Rear</button>"
		<< "<button data-cam=\"top\">Top</button><button data-cam=\"opp\">Opp Side</button>"
		<< "<button data-cam=\"sil\">Silhouette</button>\n"
		<< "  <label><input type=\"checkbox\" id=\"lSkel\" checked>Skeleton</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"lMusc\" checked>Muscles</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"lCage\" checked>Volumetric Cage</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"lCont\" checked>Contacts &amp; CoM</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"lArcs\" checked>Motion Arcs</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"fixedCam\">Fixed World</label>\n"
		<< "  <label><input type=\"checkbox\" id=\"soloView\">Solo View</label>\n"
		<< "</div>\n"
		<< "<div class=\"bar\" id=\"poseMarks\"></div>\n"
		<< "<div id=\"defects\"></div>\n"
		<< "<script type=\"application/json\" id=\"orra-motion-payload\">" << payload.str() << "</script>\n"
		<< "<script>\n"
		<< "const $=id=>document.getElementById(id);\n"
		<< "const D=JSON.parse($('orra-motion-payload').textContent);\n"
		<< "const N=D.frames.length,CAP=Math.max(0,N-1);\n"
		<< "$('title').textContent=D.title||'Anatomical Wireframe Review';\n"
		<< "$('meta').textContent=(D.source?D.source+' · ':'')+N+' frames @ '+D.fps+' fps'+(D.loop?' · "
		   "Loop':'');\n"
		<< "$('scrubber').max=CAP;\n"
		<< "for(const a of D.approved){const s=document.createElement('span');s.className='pill ok';"
		<< "s.textContent='Approved '+a.name+' [CRC32:'+a.crc+']';$('vaultBadges').append(s);}\n"
		<< "for(const m of D.marks){const b=document.createElement('button');"
		<< "b.textContent='#'+m.num+' F'+String(m.f).padStart(3,'0')+' '+m.phase;"
		<< "b.onclick=()=>seek(m.f);$('poseMarks').append(b);}\n"
		<< "if(!D.defects.length){const s=document.createElement('span');"
		<< "s.className=D.hasAudit?'pill ok':'pill';"
		<< "s.textContent=D.hasAudit?'0 Biomechanical Defects — Clean':'Audit not run';"
		<< "$('defects').append(s);}else{\n"
		<< "for(const d of D.defects){const s=document.createElement('span');s.className='pill err';"
		<< "s.textContent='[!] F'+String(d.f).padStart(3,'0')+' '+d.k+': '+d.msg;"
		<< "s.onclick=()=>seek(d.f);$('defects').append(s);}}\n"
		<< "let fPos=0,playing=N>1,lastT=null,yaw=0,pitch=0,zoom=1,silOnly=false,drag=null;\n"
		<< "const CAMS={side:[0,0,false,'Ortho Side'],front:[90,0,false,'Ortho "
		   "Front'],iso:[38,12,false,'Three-Quarter'],"
		<< "rear:[-90,0,false,'Ortho Rear'],top:[0,89,false,'Ortho Top'],opp:[180,0,false,'Opposite Side'],"
		<< "sil:[0,0,true,'Silhouette Only']};\n"
		<< "function sideCol(s){return s===1?D.palette.left:s===2?D.palette.right:D.palette.center;}\n"
		<< "function muscCol(a){const t=Math.max(0,Math.min(1,a));"
		<< "const r=t<.5?76+2*t*168:244+2*(t-.5)*11,g=t<.5?98-2*t*40:58+2*(t-.5)*174,"
		<< "b=t<.5?168-2*t*102:66+2*(t-.5)*26;return "
		   "'rgb('+Math.round(r)+','+Math.round(g)+','+Math.round(b)+')';}\n"
		<< "function projPt(p,anchor,cy,sy,cp,sp,sc,cx,cz){const "
		   "x=p[0]-anchor[0],y=p[1]-anchor[1],z=p[2]-anchor[2];"
		<< "const rx=x*cy-y*sy,ry=x*sy+y*cy,rz=z*cp-ry*sp,d=ry*cp+z*sp;return [cx+rx*sc,cz-rz*sc,d];}\n"
		<< "function drawPane(cv,fi,yDeg,pDeg,isSil){\n"
		<< "  const rect=cv.getBoundingClientRect(),dpr=window.devicePixelRatio||1;"
		<< "  const "
		   "w=Math.max(64,Math.round((rect.width||cv.width)*dpr)),h=Math.max(64,Math.round((rect.height||cv."
		   "height)*dpr));"
		<< "  if(cv.width!==w||cv.height!==h){cv.width=w;cv.height=h;}\n"
		<< "  const ctx=cv.getContext('2d');ctx.clearRect(0,0,w,h);\n"
		<< "  ctx.fillStyle=isSil?D.palette.silBg:D.palette.bg;ctx.fillRect(0,0,w,h);\n"
		<< "  const fr=D.frames[fi],fixed=$('fixedCam').checked;\n"
		<< "  const rp=fr.p[D.rootBone]||fr.com||[0,0,90];\n"
		<< "  const anchor=fixed?[0,0,90]:[rp[0],rp[1],90];\n"
		<< "  const "
		   "yr=yDeg*Math.PI/180,pr=pDeg*Math.PI/"
		   "180,cy=Math.cos(yr),sy=Math.sin(yr),cp=Math.cos(pr),sp=Math.sin(pr);\n"
		<< "  const sc=(Math.min(w,h)/235)*zoom,cx=w*0.5,cz=h*0.52;\n"
		<< "  const P=pt=>projPt(pt,anchor,cy,sy,cp,sp,sc,cx,cz);\n"
		<< "  if(!isSil){const "
		   "g0=P([anchor[0]-140,anchor[1],D.floorZ]),g1=P([anchor[0]+140,anchor[1],D.floorZ]);"
		<< "    "
		   "ctx.strokeStyle='#3a5866';ctx.lineWidth=1.4*dpr;ctx.beginPath();ctx.moveTo(g0[0],g0[1]);ctx.lineTo("
		   "g1[0],g1[1]);ctx.stroke();}\n"
		<< "  const showCage=isSil||$('lCage').checked;\n"
		<< "  if(showCage){const segs=[];for(let i=0;i<D.bones.length;i++){const "
		   "bm=D.bones[i];if(bm.p<0)continue;"
		<< "    const a=P(fr.p[bm.p]),b=P(fr.p[i]);segs.push({a,b,d:(a[2]+b[2])*0.5,r:bm.r*sc,s:bm.s});}\n"
		<< "    segs.sort((u,v)=>u.d-v.d);ctx.lineCap='round';\n"
		<< "    for(const sg of segs){ctx.strokeStyle=isSil?D.palette.silFg:sideCol(sg.s);"
		<< "      ctx.globalAlpha=isSil?1:0.28;ctx.lineWidth=Math.max(2,sg.r*2);"
		<< "      ctx.beginPath();ctx.moveTo(sg.a[0],sg.a[1]);ctx.lineTo(sg.b[0],sg.b[1]);ctx.stroke();"
		<< "      if(!isSil){ctx.globalAlpha=0.75;ctx.lineWidth=1.2*dpr;ctx.stroke();}}\n"
		<< "    ctx.globalAlpha=1;}\n"
		<< "  if(isSil)return;\n"
		<< "  if($('lArcs').checked){for(const bi of "
		   "D.arcBones){ctx.strokeStyle='#5ae2ff';ctx.lineWidth=1.6*dpr;ctx.beginPath();"
		<< "    for(let k=0;k<N;k++){const pt=P(D.frames[k].p[bi]);if(k===0)ctx.moveTo(pt[0],pt[1]);else "
		   "ctx.lineTo(pt[0],pt[1]);}"
		<< "    ctx.stroke();ctx.fillStyle='#ffffff';for(let k=0;k<N;k+=2){const pt=P(D.frames[k].p[bi]);"
		<< "      ctx.fillRect(pt[0]-1.5*dpr,pt[1]-1.5*dpr,3*dpr,3*dpr);}}}\n"
		<< "  if($('lMusc').checked){for(let i=0;i<D.muscles.length;i++){const "
		   "m=D.muscles[i],a=P(fr.p[m.a]),b=P(fr.p[m.b]);"
		<< "    const "
		   "mx1=a[0]+(b[0]-a[0])*0.2,my1=a[1]+(b[1]-a[1])*0.2,mx2=a[0]+(b[0]-a[0])*0.8,my2=a[1]+(b[1]-a[1])*0."
		   "8;"
		<< "    "
		   "ctx.strokeStyle=D.palette.tendon;ctx.lineWidth=2.0*dpr;ctx.beginPath();ctx.moveTo(a[0],a[1]);ctx."
		   "lineTo(mx1,my1);"
		<< "    ctx.moveTo(mx2,my2);ctx.lineTo(b[0],b[1]);ctx.stroke();"
		<< "    "
		   "ctx.strokeStyle=muscCol(fr.a[i]||0.2);ctx.lineWidth=3.2*dpr;ctx.beginPath();ctx.moveTo(mx1,my1);"
		   "ctx.lineTo(mx2,my2);ctx.stroke();}}\n"
		<< "  if($('lSkel').checked){ctx.lineCap='round';for(let i=0;i<D.bones.length;i++){const "
		   "bm=D.bones[i],p=P(fr.p[i]);"
		<< "    if(bm.p>=0){const pa=P(fr.p[bm.p]);ctx.strokeStyle=sideCol(bm.s);ctx.lineWidth=2.4*dpr;"
		<< "      ctx.beginPath();ctx.moveTo(pa[0],pa[1]);ctx.lineTo(p[0],p[1]);ctx.stroke();}"
		<< "    "
		   "ctx.fillStyle=sideCol(bm.s);ctx.beginPath();ctx.arc(p[0],p[1],3.2*dpr,0,Math.PI*2);ctx.fill();}}\n"
		<< "  if($('lCont').checked){const cm=P(fr.com),fl=P([fr.com[0],fr.com[1],D.floorZ]);"
		<< "    "
		   "ctx.strokeStyle='#48f088';ctx.lineWidth=1.8*dpr;ctx.beginPath();ctx.moveTo(cm[0],cm[1]);ctx.lineTo("
		   "fl[0],fl[1]);ctx.stroke();"
		<< "    ctx.fillStyle='#48f088';ctx.beginPath();ctx.arc(cm[0],cm[1],5*dpr,0,Math.PI*2);ctx.fill();}\n"
		<< "}\n"
		<< "function render(){const fi=Math.min(CAP,Math.max(0,Math.floor(fPos)));$('scrubber').value=fi;"
		<< "$('frameOut').textContent='F'+String(fi).padStart(3,'0')+'/'+String(CAP).padStart(3,'0')+' "
		   "('+(fi/D.fps).toFixed(2)+'s · '+D.frames[fi].ph+')';"
		<< "const solo=$('soloView').checked;$('stage').classList.toggle('solo',solo);"
		<< "drawPane($('cvMain'),fi,yaw,pitch,silOnly);"
		<< "if(!solo){drawPane($('cvFront'),fi,90,0,false);drawPane($('cvIso'),fi,38,12,false);}}\n"
		<< "function "
		   "seek(f){playing=false;$('playBtn').textContent='Play';fPos=Math.max(0,Math.min(CAP,f));render();}\n"
		<< "$('playBtn').onclick=()=>{playing=!playing;$('playBtn').textContent=playing?'Pause':'Play';lastT="
		   "null;};\n"
		<< "$('prevBtn').onclick=()=>seek(Math.floor(fPos)-1);$('nextBtn').onclick=()=>seek(Math.floor(fPos)+1)"
		   ";\n"
		<< "$('resetBtn').onclick=()=>seek(0);$('scrubber').oninput=e=>seek(+e.target.value);\n"
		<< "for(const id of "
		   "['lSkel','lMusc','lCage','lCont','lArcs','fixedCam','soloView'])$(id).onchange=render;\n"
		<< "for(const b of document.querySelectorAll('#camBar button[data-cam]'))b.onclick=()=>{\n"
		<< "  for(const o of document.querySelectorAll('#camBar "
		   "button[data-cam]'))o.classList.remove('on');b.classList.add('on');\n"
		<< "  const "
		   "c=CAMS[b.dataset.cam];yaw=c[0];pitch=c[1];silOnly=c[2];$('mainTag').textContent=c[3];render();};\n"
		<< "const cv=$('cvMain');\n"
		<< "cv.onpointerdown=e=>{cv.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY,yaw,pitch];};\n"
		<< "cv.onpointermove=e=>{if(!drag)return;yaw=drag[2]+(e.clientX-drag[0])*0.45;"
		<< "  pitch=Math.max(-89,Math.min(89,drag[3]+(e.clientY-drag[1])*0.35));"
		<< "  $('mainTag').textContent='Orbit '+Math.round(yaw)+'°/'+Math.round(pitch)+'°';render();};\n"
		<< "cv.onpointerup=cv.onpointercancel=()=>{drag=null;};\n"
		<< "cv.onwheel=e=>{e.preventDefault();zoom=Math.max(0.35,Math.min(4,zoom*(e.deltaY<0?1.08:0.92)));"
		   "render();};\n"
		<< "window.addEventListener('keydown',e=>{if(e.code==='Space'){e.preventDefault();$('playBtn').click();"
		   "}"
		<< "  else if(e.key==='ArrowLeft')seek(Math.floor(fPos)-(e.shiftKey?5:1));"
		<< "  else if(e.key==='ArrowRight')seek(Math.floor(fPos)+(e.shiftKey?5:1));});\n"
		<< "function tick(ts){if(playing&&lastT!==null&&CAP>0){const "
		   "dt=(ts-lastT)*0.001*D.fps*Number($('speedSel').value);"
		<< "  "
		   "fPos+=dt;if(fPos>=N){if(D.loop)fPos%=N;else{fPos=CAP;playing=false;$('playBtn').textContent='Play';"
		   "}}render();}"
		<< "  lastT=ts;requestAnimationFrame(tick);}\n"
		<< "render();requestAnimationFrame(tick);\n"
		<< "</script>\n</body>\n</html>\n";
	return html.str();
}

// Emit a crisp numbered Pose Contact Sheet SVG (Top Row: Ortho Side, Bottom Row: Synchronized 3/4)
// labeling Anticipation -> Transfer -> Passing -> Contact -> Follow-Through -> Recovery + defect annotations!
[[nodiscard]] inline std::string exportContactSheetSvg( const OfflineReviewBundleInput& input,
														const AnimationModelingGraphConfig& cfg ) {
	if ( input.clip == nullptr || input.clip->frames.empty() ) {
		return {};
	}
	const SampledMotionClip& clip = *input.clip;
	const AnatomicalWireframeStudioConfig defaultStudio{};
	const AnatomicalWireframeStudioConfig& sc = input.studioCfg ? *input.studioCfg : defaultStudio;

	std::vector<ReviewPoseMark> marks = input.poseMarks;
	if ( marks.empty() ) {
		const size_t nFrames = clip.frames.size();
		const size_t markCount = std::min<size_t>( nFrames, 6u );
		for ( size_t i = 0u; i < markCount; ++i ) {
			const uint32_t fIdx = ( markCount > 1u )
									  ? static_cast<uint32_t>( std::lround(
											double( i ) * double( nFrames - 1u ) / double( markCount - 1u ) ) )
									  : 0u;
			marks.push_back( ReviewPoseMark{
				static_cast<uint32_t>( i + 1u ),
				fIdx,
				clip.frames[fIdx].phase,
				std::string( posePhaseDisplayName( clip.frames[fIdx].phase ) ),
			} );
		}
	}

	const uint32_t cols = std::max<uint32_t>( 1u, static_cast<uint32_t>( marks.size() ) );
	const uint32_t pw = cfg.contactSheetPanelWidth;
	const uint32_t ph = cfg.contactSheetPanelHeight;
	const uint32_t pad = 12u;
	const uint32_t headerH = 68u;
	const uint32_t footerH = 44u;
	const uint32_t totalW = pad + cols * ( pw + pad );
	const uint32_t totalH = headerH + 2u * ( ph + pad ) + footerH;

	const std::string cCenter = detail::rgba8ToCssHex( sc.paletteCenterRgba );
	const std::string cLeft = detail::rgba8ToCssHex( sc.paletteLeftRgba );
	const std::string cRight = detail::rgba8ToCssHex( sc.paletteRightRgba );
	const std::string cBg = detail::rgba8ToCssHex( sc.paletteStudioBgRgba );

	auto sideCss = [&]( AnatomicalSide s ) -> const std::string& {
		if ( s == AnatomicalSide::Left ) {
			return cLeft;
		}
		if ( s == AnatomicalSide::Right ) {
			return cRight;
		}
		return cCenter;
	};

	std::ostringstream svg;
	svg << std::fixed << std::setprecision( 1 );
	svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << totalW << "\" height=\"" << totalH
		<< "\" viewBox=\"0 0 " << totalW << ' ' << totalH
		<< "\" font-family=\"-apple-system,Helvetica,Arial,sans-serif\">\n";
	svg << "<rect width=\"100%\" height=\"100%\" fill=\"" << cBg << "\"/>\n";

	// Header + audit summary badge
	svg << "<text x=\"16\" y=\"28\" font-size=\"18\" font-weight=\"700\" fill=\"#fff3dc\">"
		<< detail::escapeXmlText( clip.title ) << " — Numbered Pose Contact Sheet</text>\n";
	svg << "<text x=\"16\" y=\"50\" font-size=\"12\" fill=\"#9ab6c4\">"
		<< detail::escapeXmlText( clip.sourceNote ) << " · " << clip.frames.size() << " frames @ "
		<< clip.sampleRateHz << " fps · Biomechanical Audit: ";
	if ( input.auditReport != nullptr ) {
		svg << input.auditReport->defects.size() << " defect(s)";
	} else {
		svg << "Audit not run";
	}
	svg << "</text>\n";

	auto drawPanel = [&]( uint32_t ox, uint32_t oy, const ReviewPoseMark& mark, float yawDeg, float pitchDeg,
						  const char* angleName ) {
		const uint32_t fi =
			std::min<uint32_t>( mark.frameIndex, static_cast<uint32_t>( clip.frames.size() - 1u ) );
		const SampledMotionFrame& fr = clip.frames[fi];
		const V3 anchor = ( input.rootBone < fr.modelPos.size() )
							  ? V3{ fr.modelPos[input.rootBone].x, fr.modelPos[input.rootBone].y, 90.0f }
							  : V3{ fr.centerOfMassCm.x, fr.centerOfMassCm.y, 90.0f };

		const float yr = yawDeg * kModelDegToRad;
		const float pr = pitchDeg * kModelDegToRad;
		const float cy = std::cos( yr ), sy = std::sin( yr );
		const float cp = std::cos( pr ), sp = std::sin( pr );
		const float scale = static_cast<float>( std::min( pw, ph ) ) / 235.0f;
		const float cx = static_cast<float>( ox ) + static_cast<float>( pw ) * 0.5f;
		const float cz = static_cast<float>( oy ) + static_cast<float>( ph ) * 0.56f;

		auto proj = [&]( V3 p ) -> std::array<float, 2> {
			const float x = p.x - anchor.x;
			const float y = p.y - anchor.y;
			const float z = p.z - anchor.z;
			const float rx = x * cy - y * sy;
			const float ry = x * sy + y * cy;
			const float rz = z * cp - ry * sp;
			return { cx + rx * scale, cz - rz * scale };
		};

		svg << "<g>\n";
		svg << "<rect x=\"" << ox << "\" y=\"" << oy << "\" width=\"" << pw << "\" height=\"" << ph
			<< "\" rx=\"6\" fill=\"#101a24\" stroke=\"#263b4c\" stroke-width=\"1.2\"/>\n";

		// Common ground baseline
		const auto g0 = proj( V3{ anchor.x - 100.0f, anchor.y, input.floorZCm } );
		const auto g1 = proj( V3{ anchor.x + 100.0f, anchor.y, input.floorZCm } );
		svg << "<line x1=\"" << g0[0] << "\" y1=\"" << g0[1] << "\" x2=\"" << g1[0] << "\" y2=\"" << g1[1]
			<< "\" stroke=\"#517482\" stroke-width=\"1.2\"/>\n";

		// Volumetric anatomical capsules + bone skeleton
		for ( size_t b = 0u; b < input.bones.size() && b < fr.modelPos.size(); ++b ) {
			const auto& bm = input.bones[b];
			if ( bm.parent < 0 || static_cast<size_t>( bm.parent ) >= fr.modelPos.size() ) {
				continue;
			}
			const auto pa = proj( fr.modelPos[static_cast<size_t>( bm.parent )] );
			const auto pb = proj( fr.modelPos[b] );
			const std::string& col = sideCss( bm.side );
			svg << "<line x1=\"" << pa[0] << "\" y1=\"" << pa[1] << "\" x2=\"" << pb[0] << "\" y2=\"" << pb[1]
				<< "\" stroke=\"" << col << "\" stroke-opacity=\"0.24\" stroke-width=\""
				<< std::max( 2.0f, bm.capsuleRadiusCm * scale * 2.0f ) << "\" stroke-linecap=\"round\"/>\n";
			svg << "<line x1=\"" << pa[0] << "\" y1=\"" << pa[1] << "\" x2=\"" << pb[0] << "\" y2=\"" << pb[1]
				<< "\" stroke=\"" << col << "\" stroke-width=\"2.0\" stroke-linecap=\"round\"/>\n";
		}

		// CoM plumb-line
		const auto cmP = proj( fr.centerOfMassCm );
		const auto flP = proj( V3{ fr.centerOfMassCm.x, fr.centerOfMassCm.y, input.floorZCm } );
		svg << "<line x1=\"" << cmP[0] << "\" y1=\"" << cmP[1] << "\" x2=\"" << flP[0] << "\" y2=\"" << flP[1]
			<< "\" stroke=\"#48f088\" stroke-width=\"1.2\" stroke-dasharray=\"3,3\"/>\n";
		svg << "<circle cx=\"" << cmP[0] << "\" cy=\"" << cmP[1] << "\" r=\"3.5\" fill=\"#48f088\"/>\n";

		// Panel header label: #N · FXXX · Phase (View)
		svg << "<text x=\"" << ( ox + 10u ) << "\" y=\"" << ( oy + 20u )
			<< "\" font-size=\"12\" font-weight=\"700\" fill=\"#eaf6f8\">#" << mark.number << " F"
			<< std::setw( 3 ) << std::setfill( '0' ) << fi << std::setfill( ' ' ) << " · "
			<< detail::escapeXmlText( posePhaseDisplayName( mark.phase ) ) << "</text>\n";
		svg << "<text x=\"" << ( ox + pw - 10u ) << "\" y=\"" << ( oy + 20u )
			<< "\" text-anchor=\"end\" font-size=\"11\" fill=\"#8eb2c2\">" << angleName << "</text>\n";

		// Defect callout badge if any defect occurs at this frame
		if ( input.auditReport != nullptr ) {
			for ( const auto& d : input.auditReport->defects ) {
				if ( d.frameIndex == fi ) {
					svg << "<rect x=\"" << ( ox + 8u ) << "\" y=\"" << ( oy + ph - 26u ) << "\" width=\""
						<< ( pw - 16u ) << "\" height=\"20\" rx=\"4\" fill=\"#5a1b1f\" stroke=\"#ff6868\"/>\n";
					svg << "<text x=\"" << ( ox + 14u ) << "\" y=\"" << ( oy + ph - 12u )
						<< "\" font-size=\"10.5\" font-weight=\"600\" fill=\"#ffd4d4\">[!] "
						<< motionDefectKindName( d.kind ) << " (" << d.measuredValue << ")</text>\n";
					break;
				}
			}
		}
		svg << "</g>\n";
	};

	for ( uint32_t i = 0u; i < cols; ++i ) {
		const uint32_t ox = pad + i * ( pw + pad );
		drawPanel( ox, headerH, marks[i], 0.0f, 0.0f, "Ortho Side" );
		drawPanel( ox, headerH + ph + pad, marks[i], sc.threeQuarterAzimuthDeg, sc.threeQuarterElevationDeg,
				   "3/4" );
	}

	// Footer legend
	const uint32_t fy = headerH + 2u * ( ph + pad ) + 26u;
	svg << "<text x=\"16\" y=\"" << fy << "\" font-size=\"12\" fill=\"#9ab6c4\">Palette: "
		<< "<tspan fill=\"" << cCenter << "\">■ Spine/Center</tspan>  "
		<< "<tspan fill=\"" << cLeft << "\">■ Left Side</tspan>  "
		<< "<tspan fill=\"" << cRight << "\">■ Right Side</tspan>  "
		<< "<tspan fill=\"#48f088\">● CoM Plumb</tspan></text>\n";
	svg << "</svg>\n";
	return svg.str();
}

[[nodiscard]] inline engine::fx::Result<size_t, ModelingError>
writeTextArtifactFile( const std::filesystem::path& filePath, std::string_view contents ) {
	if ( contents.empty() ) {
		return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::InvalidParameter );
	}
	std::error_code ec;
	if ( filePath.has_parent_path() ) {
		std::filesystem::create_directories( filePath.parent_path(), ec );
	}
	std::ofstream out( filePath, std::ios::binary | std::ios::trunc );
	if ( !out ) {
		return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::IoError );
	}
	out.write( contents.data(), static_cast<std::streamsize>( contents.size() ) );
	if ( !out.good() ) {
		return engine::fx::Result<size_t, ModelingError>::failure( ModelingError::IoError );
	}
	return engine::fx::Result<size_t, ModelingError>::success( contents.size() );
}

} // namespace engine::tools::modeling
