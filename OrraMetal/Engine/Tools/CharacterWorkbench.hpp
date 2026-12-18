#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Geometry/ColliderFitter.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace engine::tools {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;
using engine::geometry::EditableMesh;
using engine::geometry::FittedColliderSet;
using engine::geometry::FittedShapeKind;
using engine::rigging::SupportPolygon;
using engine::telemetry::DebugCategory;
using engine::telemetry::DebugDraw;

// ============================================================================
// OrraMetal In-Engine Character, Animation-Blocking & Lookdev Workbench
//
// Designed for rapid animation-blocking review & technical rigging inspection:
//   - Unobstructed True Side View (orthographic sagittal X-Z plane), Front,
//     3/4 Front, Opposite Side, Rear, Top-Down, and synchronized 2x2
//     Multi-Angle Wireframe camera presets with exact cm & head-unit rulers.
//   - Live DebugDraw overlay emitter (0 allocs on hot emit):
//       * Skeleton hierarchy wireframe with stable anatomical side colors
//       * Joint-limit violation heatmap (green -> amber -> red)
//       * Skin-weight heatmap for any selected bone index
//       * Fitted hitbox (capsule/OBB/convex hull) & socket basis gizmos
//       * Center-of-mass plumb line + 2D support polygon balance indicator
//   - Strict PoseBook separating immutable ApprovedPoses from ProposedTransitions
//     (with numbered phase frames: Anticipation, Transfer, Passing, Contact,
//     FollowThrough, Recovery) so experiments never corrupt approved baselines.
//   - Portable JSON & CSV frame comparison strip exporters!
// ============================================================================

struct CharacterWorkbenchConfig {
	float defaultOrthoHalfHeightCm = 115.f;
	float defaultCameraDistanceCm = 320.f;
	float defaultFovDeg = 42.f;
	float cameraNearCm = 1.f;
	float cameraFarCm = 5000.f;
	float gridExtentCm = 160.f;
	float gridMajorStepCm = 20.f;
	float headUnitHeightCm = 22.5f;
	uint32_t proportionRulerHeadUnits = 8u;
	float jointWarnThreshold = 0.70f;
	float jointErrorThreshold = 0.95f;
	float socketAxisLengthCm = 12.f;
	uint32_t maxPoseBookEntries = 128u; // 0 = unlimited; configurable base default

	[[nodiscard]] static engine::core::ConfigResult<CharacterWorkbenchConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CharacterWorkbenchConfig cfg{};
		cfg.defaultOrthoHalfHeightCm = r.requireFloat( "default_ortho_half_height_cm", 0.1f, 100000.f );
		cfg.defaultCameraDistanceCm = r.requireFloat( "default_camera_distance_cm", 0.1f, 1000000.f );
		cfg.defaultFovDeg = r.requireFloat( "default_fov_deg", 1.f, 175.f );
		cfg.cameraNearCm = r.requireFloat( "camera_near_cm", 0.01f, 10000.f );
		cfg.cameraFarCm = r.requireFloat( "camera_far_cm", 10.f, 10000000.f );
		cfg.gridExtentCm = r.requireFloat( "grid_extent_cm", 1.f, 100000.f );
		cfg.gridMajorStepCm = r.requireFloat( "grid_major_step_cm", 0.1f, 10000.f );
		cfg.headUnitHeightCm = r.requireFloat( "head_unit_height_cm", 0.5f, 1000.f );
		cfg.proportionRulerHeadUnits = r.requireUint( "proportion_ruler_head_units", 1u, 64u );
		cfg.jointWarnThreshold = r.requireFloat( "joint_warn_threshold", 0.01f, 10.f );
		cfg.jointErrorThreshold = r.requireFloat( "joint_error_threshold", 0.02f, 100.f );
		cfg.socketAxisLengthCm = r.requireFloat( "socket_axis_length_cm", 0.1f, 10000.f );
		cfg.maxPoseBookEntries = r.requireUint( "max_pose_book_entries", 0u, 1000000u );
		if ( r.ok() && cfg.cameraNearCm >= cfg.cameraFarCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "camera_near_cm",
					"camera_near_cm must be strictly less than camera_far_cm" );
		}
		if ( r.ok() && cfg.jointWarnThreshold >= cfg.jointErrorThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "joint_warn_threshold",
					"joint_warn_threshold must be strictly less than joint_error_threshold" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CharacterWorkbenchConfig>( std::move( st ).error() );
		return engine::core::configOk<CharacterWorkbenchConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CharacterWorkbenchConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CharacterWorkbenchConfig>( "Tools/CharacterWorkbench" );
	}
};

enum class WorkbenchViewPreset : uint8_t {
	TrueSideView = 0,		 // Unobstructed orthographic sagittal X-Z profile (-Y looking +Y; +X right, +Z up)
	FrontView = 1,			 // Orthographic front (+X looking -X)
	ThreeQuarterFront = 2,	 // 45 deg azimuth, 12 deg elevation
	OppositeSideView = 3,	 // Orthographic opposite side (+Y looking -Y; +X left, +Z up)
	RearView = 4,			 // Orthographic rear (-X looking +X)
	TopDownView = 5,		 // Orthographic top-down (+Z looking -Z)
	MultiAngleWireframe = 6, // Synchronized 2x2 quad-view of the exact same sample!
};

struct WorkbenchCamera {
	WorkbenchViewPreset preset = WorkbenchViewPreset::TrueSideView;
	V3 eyeCm{};
	V3 targetCm{};
	V3 upDir{ 0.f, 0.f, 1.f };
	bool isOrthographic = true;
	float orthoHalfHeightCm = 115.f;
	float fovDeg = 42.f;
	float nearCm = 1.f;
	float farCm = 5000.f;
	simd_float4x4 viewMatrix = matrix_identity_float4x4;
	simd_float4x4 projMatrix = matrix_identity_float4x4;
};

struct MultiAngleQuadView {
	std::array<WorkbenchCamera, 4> panels{}; // [0]=TrueSide, [1]=Front, [2]=ThreeQuarter, [3]=TopDown
	uint32_t sampleFrameIndex = 0u;
};

enum class BoneSideTag : uint8_t {
	Center = 0,
	Left = 1,
	Right = 2,
};

struct SocketGizmo {
	std::string name{};
	uint32_t parentBone = 0u;
	V3 localPosCm{};
	Quat localRot = Quat::identity();
};

struct WorkbenchOverlayOptions {
	bool drawAnatomicalGrid = true;
	bool drawSkeleton = true;
	bool drawJointLimitHeatmap = true;
	bool drawSkinWeightHeatmap = false;
	int32_t skinHeatmapBoneIndex = -1;
	bool drawHitboxes = true;
	bool drawSockets = true;
	bool drawComAndSupport = true;
	float floorZCm = 0.f;
};

// ============================================================================
// PoseBook: Strictly Separates Immutable Approved Poses from Proposed Transitions
// ============================================================================

enum class BlockingPhase : uint8_t {
	ApprovedKey = 0,
	Anticipation = 1,
	Transfer = 2,
	Passing = 3,
	Contact = 4,
	FollowThrough = 5,
	Recovery = 6,
};

inline constexpr std::string_view blockingPhaseName( BlockingPhase ph ) noexcept {
	switch ( ph ) {
		case BlockingPhase::ApprovedKey:
			return "approved_key";
		case BlockingPhase::Anticipation:
			return "anticipation";
		case BlockingPhase::Transfer:
			return "transfer";
		case BlockingPhase::Passing:
			return "passing";
		case BlockingPhase::Contact:
			return "contact";
		case BlockingPhase::FollowThrough:
			return "follow_through";
		case BlockingPhase::Recovery:
			return "recovery";
	}
	return "unknown";
}

struct PoseSnapshotRecord {
	uint32_t frameNumber = 0u;
	std::string label{};
	BlockingPhase phase = BlockingPhase::ApprovedKey;
	std::vector<V3> modelPositionsCm;
	std::vector<Quat> localRotations;
	V3 centerOfMassCm{};
	float maxJointViolation = 0.f;
	float leftFootHeightCm = 0.f;
	float rightFootHeightCm = 0.f;
};

struct ApprovedPoseRecord {
	uint32_t approvalId = 0u;
	std::string actionName{};
	PoseSnapshotRecord snapshot;
};

struct ProposedTransitionRecord {
	uint32_t transitionId = 0u;
	std::string transitionName{};
	uint32_t fromApprovalId = 0u;
	uint32_t toApprovalId = 0u;
	std::vector<PoseSnapshotRecord> frames;
};

enum class WorkbenchError : uint8_t {
	None = 0,
	CapacityExceeded = 1,
	DuplicateApprovalName = 2,
	ApprovalNotFound = 3,
	ApprovedPoseImmutable = 4,
};

namespace detail {

inline std::string escapeJsonString( std::string_view s ) {
	static constexpr char kHex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve( s.size() + 8u );
	for ( unsigned char c : s ) {
		switch ( c ) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\b':
				out += "\\b";
				break;
			case '\f':
				out += "\\f";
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
			default:
				if ( c < 0x20u ) {
					out += "\\u00";
					out.push_back( kHex[( c >> 4u ) & 0x0Fu] );
					out.push_back( kHex[c & 0x0Fu] );
				} else {
					out.push_back( static_cast<char>( c ) );
				}
				break;
		}
	}
	return out;
}

inline std::string escapeCsvField( std::string_view s ) {
	bool needsQuotes = false;
	for ( char c : s ) {
		if ( c == ',' || c == '"' || c == '\n' || c == '\r' ) {
			needsQuotes = true;
			break;
		}
	}
	if ( !needsQuotes )
		return std::string( s );
	std::string out;
	out.reserve( s.size() + 4u );
	out.push_back( '"' );
	for ( char c : s ) {
		if ( c == '"' )
			out.push_back( '"' );
		out.push_back( c );
	}
	out.push_back( '"' );
	return out;
}

} // namespace detail

class PoseBook {
	uint32_t maxEntries_ = 128u;
	uint32_t nextApprovalId_ = 1u;
	uint32_t nextTransitionId_ = 1u;
	std::vector<ApprovedPoseRecord> approved_;
	std::vector<ProposedTransitionRecord> proposals_;

public:
	explicit PoseBook( uint32_t maxEntries = 128u ) noexcept : maxEntries_( maxEntries ) {}
	explicit PoseBook( const CharacterWorkbenchConfig& cfg ) noexcept : maxEntries_( cfg.maxPoseBookEntries ) {}

	static PoseSnapshotRecord captureSnapshot( uint32_t frameNum, std::string label, BlockingPhase phase,
											   const PoseBuffer& pose, V3 comCm, float maxJointViol = 0.f,
											   int32_t leftFootBone = -1, int32_t rightFootBone = -1 ) {
		PoseSnapshotRecord snap{};
		snap.frameNumber = frameNum;
		snap.label = std::move( label );
		snap.phase = phase;
		snap.modelPositionsCm.resize( pose.boneCount );
		snap.localRotations.resize( pose.boneCount );
		for ( uint32_t b = 0u; b < pose.boneCount; ++b ) {
			snap.modelPositionsCm[b] = pose.modelPos( b );
			snap.localRotations[b] = pose.localRot( b );
		}
		snap.centerOfMassCm = comCm;
		snap.maxJointViolation = maxJointViol;
		if ( leftFootBone >= 0 && uint32_t( leftFootBone ) < pose.boneCount )
			snap.leftFootHeightCm = pose.modelPos( uint32_t( leftFootBone ) ).z;
		if ( rightFootBone >= 0 && uint32_t( rightFootBone ) < pose.boneCount )
			snap.rightFootHeightCm = pose.modelPos( uint32_t( rightFootBone ) ).z;
		return snap;
	}

	// Register an immutable approved pose baseline (never overwritten by proposals!).
	fx::Result<uint32_t, WorkbenchError> approvePose( std::string actionName, PoseSnapshotRecord snapshot ) {
		if ( maxEntries_ > 0u && approved_.size() >= maxEntries_ )
			return fx::Result<uint32_t, WorkbenchError>::failure( WorkbenchError::CapacityExceeded );
		for ( const auto& a : approved_ ) {
			if ( a.actionName == actionName )
				return fx::Result<uint32_t, WorkbenchError>::failure( WorkbenchError::DuplicateApprovalName );
		}
		snapshot.phase = BlockingPhase::ApprovedKey;
		const uint32_t id = nextApprovalId_++;
		approved_.push_back( ApprovedPoseRecord{ id, std::move( actionName ), std::move( snapshot ) } );
		return fx::Result<uint32_t, WorkbenchError>::success( id );
	}

	// Propose a numbered transition sequence referencing approved anchors without mutating them.
	fx::Result<uint32_t, WorkbenchError> addProposedTransition( std::string transitionName,
																uint32_t fromApprovalId, uint32_t toApprovalId,
																std::vector<PoseSnapshotRecord> frames ) {
		if ( maxEntries_ > 0u && proposals_.size() >= maxEntries_ )
			return fx::Result<uint32_t, WorkbenchError>::failure( WorkbenchError::CapacityExceeded );
		if ( findApproved( fromApprovalId ) == nullptr )
			return fx::Result<uint32_t, WorkbenchError>::failure( WorkbenchError::ApprovalNotFound );
		if ( toApprovalId != 0u && findApproved( toApprovalId ) == nullptr )
			return fx::Result<uint32_t, WorkbenchError>::failure( WorkbenchError::ApprovalNotFound );
		const uint32_t id = nextTransitionId_++;
		proposals_.push_back( ProposedTransitionRecord{ id, std::move( transitionName ), fromApprovalId,
														toApprovalId, std::move( frames ) } );
		return fx::Result<uint32_t, WorkbenchError>::success( id );
	}

	const ApprovedPoseRecord* findApproved( uint32_t approvalId ) const noexcept {
		for ( const auto& a : approved_ ) {
			if ( a.approvalId == approvalId )
				return &a;
		}
		return nullptr;
	}

	std::span<const ApprovedPoseRecord> approvedPoses() const noexcept { return approved_; }
	std::span<const ProposedTransitionRecord> proposedTransitions() const noexcept { return proposals_; }

	void clearProposals() noexcept { proposals_.clear(); }

	[[nodiscard]] std::string exportComparisonStripJson( uint32_t transitionId ) const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 4 );
		const ProposedTransitionRecord* tr = nullptr;
		for ( const auto& p : proposals_ ) {
			if ( p.transitionId == transitionId ) {
				tr = &p;
				break;
			}
		}
		oss << "{\n  \"schema_version\": 1,\n";
		oss << "  \"approved_pose_count\": " << approved_.size() << ",\n";
		if ( !tr ) {
			oss << "  \"transition\": null\n}\n";
			return oss.str();
		}
		oss << "  \"transition_name\": \"" << detail::escapeJsonString( tr->transitionName ) << "\",\n";
		oss << "  \"from_approval_id\": " << tr->fromApprovalId << ",\n";
		oss << "  \"to_approval_id\": " << tr->toApprovalId << ",\n";
		oss << "  \"frames\": [\n";
		for ( size_t i = 0u; i < tr->frames.size(); ++i ) {
			const auto& f = tr->frames[i];
			if ( i > 0u )
				oss << ",\n";
			oss << "    {\"frame\": " << f.frameNumber << ", \"label\": \""
				<< detail::escapeJsonString( f.label ) << "\", \"phase\": \"" << blockingPhaseName( f.phase )
				<< "\", \"com_cm\": [" << f.centerOfMassCm.x << ", " << f.centerOfMassCm.y << ", "
				<< f.centerOfMassCm.z << "], \"left_foot_z_cm\": " << f.leftFootHeightCm
				<< ", \"right_foot_z_cm\": " << f.rightFootHeightCm
				<< ", \"max_joint_violation\": " << f.maxJointViolation
				<< ", \"joint_count\": " << f.modelPositionsCm.size() << "}";
		}
		oss << "\n  ]\n}\n";
		return oss.str();
	}

	[[nodiscard]] std::string exportComparisonStripCsv( uint32_t transitionId ) const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 4 );
		oss << "frame,label,phase,com_x_cm,com_y_cm,com_z_cm,left_foot_z_cm,right_foot_z_cm,max_joint_"
			   "violation\n";
		for ( const auto& p : proposals_ ) {
			if ( p.transitionId != transitionId )
				continue;
			for ( const auto& f : p.frames ) {
				oss << f.frameNumber << ',' << detail::escapeCsvField( f.label ) << ','
					<< blockingPhaseName( f.phase ) << ',' << f.centerOfMassCm.x << ',' << f.centerOfMassCm.y
					<< ',' << f.centerOfMassCm.z << ',' << f.leftFootHeightCm << ',' << f.rightFootHeightCm
					<< ',' << f.maxJointViolation << '\n';
			}
			break;
		}
		return oss.str();
	}
};

// ============================================================================
// CharacterWorkbench: Camera Presets + Zero-Alloc Diagnostic Overlay Emitter
// ============================================================================

class CharacterWorkbench {
	CharacterWorkbenchConfig cfg_{};

	static simd_float4x4 lookAtRH( V3 eye, V3 target, V3 up ) noexcept {
		const V3 f = simd_normalize( target - eye );
		const V3 s = simd_normalize( simd_cross( f, up ) );
		const V3 u = simd_cross( s, f );
		simd_float4x4 m = matrix_identity_float4x4;
		m.columns[0] = simd_make_float4( s.x, u.x, -f.x, 0.f );
		m.columns[1] = simd_make_float4( s.y, u.y, -f.y, 0.f );
		m.columns[2] = simd_make_float4( s.z, u.z, -f.z, 0.f );
		m.columns[3] = simd_make_float4( -simd_dot( s, eye ), -simd_dot( u, eye ), simd_dot( f, eye ), 1.f );
		return m;
	}

	static simd_float4x4 orthoRH( float halfW, float halfH, float zn, float zf ) noexcept {
		simd_float4x4 m{};
		m.columns[0] = simd_make_float4( 1.f / std::max( halfW, 1e-3f ), 0.f, 0.f, 0.f );
		m.columns[1] = simd_make_float4( 0.f, 1.f / std::max( halfH, 1e-3f ), 0.f, 0.f );
		m.columns[2] = simd_make_float4( 0.f, 0.f, -1.f / std::max( zf - zn, 1e-3f ), 0.f );
		m.columns[3] = simd_make_float4( 0.f, 0.f, -zn / std::max( zf - zn, 1e-3f ), 1.f );
		return m;
	}

	static simd_float4x4 perspRH( float fovDeg, float aspect, float zn, float zf ) noexcept {
		const float rad = std::clamp( fovDeg, 2.f, 175.f ) * ( 3.14159265358979323846f / 180.f );
		const float f = 1.f / std::tan( 0.5f * rad );
		const float safeNear = std::max( zn, 1e-3f );
		const float span = std::max( zf - safeNear, 1e-3f );
		const float safeFar = safeNear + span;
		const float invSpan = -1.f / span;
		simd_float4x4 m{};
		m.columns[0] = simd_make_float4( f / std::max( aspect, 1e-3f ), 0.f, 0.f, 0.f );
		m.columns[1] = simd_make_float4( 0.f, f, 0.f, 0.f );
		m.columns[2] = simd_make_float4( 0.f, 0.f, safeFar * invSpan, -1.f );
		m.columns[3] = simd_make_float4( 0.f, 0.f, ( safeFar * safeNear ) * invSpan, 0.f );
		return m;
	}

public:
	CharacterWorkbench() = default;
	explicit CharacterWorkbench( CharacterWorkbenchConfig cfg ) noexcept : cfg_( cfg ) {}

	const CharacterWorkbenchConfig& config() const noexcept { return cfg_; }

	// Map joint utilization ratio u -> Green (safe) -> Amber (warning) -> Red (violation).
	uint32_t jointViolationHeatmapColor( float ratio ) const noexcept {
		if ( !std::isfinite( ratio ) || ratio <= 0.f )
			return engine::telemetry::kColorGreen;
		if ( ratio >= cfg_.jointErrorThreshold )
			return engine::telemetry::kColorRed;
		if ( ratio <= cfg_.jointWarnThreshold ) {
			const float t = std::clamp( ratio / std::max( cfg_.jointWarnThreshold, 1e-3f ), 0.f, 1.f );
			const uint8_t r = uint8_t( 58.f + t * ( 252.f - 58.f ) );
			const uint8_t g = uint8_t( 224.f + t * ( 180.f - 224.f ) );
			const uint8_t b = uint8_t( 112.f * ( 1.f - t ) );
			return engine::telemetry::rgba8( r, g, b );
		}
		const float span = std::max( cfg_.jointErrorThreshold - cfg_.jointWarnThreshold, 1e-3f );
		const float t = std::clamp( ( ratio - cfg_.jointWarnThreshold ) / span, 0.f, 1.f );
		const uint8_t r = uint8_t( 252.f );
		const uint8_t g = uint8_t( 180.f * ( 1.f - t ) + 52.f * t );
		const uint8_t b = uint8_t( 36.f );
		return engine::telemetry::rgba8( r, g, b );
	}

	// Map skin influence weight [0..1] -> Dark Blue -> Cyan -> Green -> Yellow -> Red.
	static uint32_t skinWeightHeatmapColor( float weight ) noexcept {
		const float w = std::clamp( weight, 0.f, 1.f );
		if ( w < 0.01f )
			return engine::telemetry::rgba8( 36, 52, 92 );
		if ( w < 0.5f ) {
			const float t = w * 2.f;
			return engine::telemetry::rgba8( uint8_t( 40.f * ( 1.f - t ) + 58.f * t ),
											 uint8_t( 120.f * ( 1.f - t ) + 224.f * t ),
											 uint8_t( 240.f * ( 1.f - t ) + 112.f * t ) );
		}
		const float t = ( w - 0.5f ) * 2.f;
		return engine::telemetry::rgba8( uint8_t( 58.f + t * ( 245.f - 58.f ) ),
										 uint8_t( 224.f * ( 1.f - t ) + 56.f * t ),
										 uint8_t( 112.f * ( 1.f - t ) + 44.f * t ) );
	}

	// Build exact orthographic/perspective camera for any blocking review preset.
	WorkbenchCamera makeCameraPreset( WorkbenchViewPreset preset, V3 subjectCenterCm = { 0.f, 0.f, 90.f },
									  float aspect = 16.f / 9.f ) const noexcept {
		WorkbenchCamera cam{};
		cam.preset = preset;
		cam.targetCm = subjectCenterCm;
		cam.orthoHalfHeightCm = cfg_.defaultOrthoHalfHeightCm;
		cam.fovDeg = cfg_.defaultFovDeg;
		cam.nearCm = cfg_.cameraNearCm;
		cam.farCm = cfg_.cameraFarCm;
		const float d = cfg_.defaultCameraDistanceCm;

		switch ( preset ) {
			case WorkbenchViewPreset::TrueSideView:
				// Unobstructed true orthographic sagittal view (-Y looking +Y; +X forward goes right, +Z up).
				cam.eyeCm = subjectCenterCm + V3{ 0.f, -d, 0.f };
				cam.upDir = V3{ 0.f, 0.f, 1.f };
				cam.isOrthographic = true;
				break;
			case WorkbenchViewPreset::OppositeSideView:
				// Reverse orthographic sagittal view (+Y looking -Y; +X forward goes left, +Z up).
				cam.eyeCm = subjectCenterCm + V3{ 0.f, d, 0.f };
				cam.upDir = V3{ 0.f, 0.f, 1.f };
				cam.isOrthographic = true;
				break;
			case WorkbenchViewPreset::FrontView:
				cam.eyeCm = subjectCenterCm + V3{ d, 0.f, 0.f };
				cam.upDir = V3{ 0.f, 0.f, 1.f };
				cam.isOrthographic = true;
				break;
			case WorkbenchViewPreset::RearView:
				cam.eyeCm = subjectCenterCm + V3{ -d, 0.f, 0.f };
				cam.upDir = V3{ 0.f, 0.f, 1.f };
				cam.isOrthographic = true;
				break;
			case WorkbenchViewPreset::TopDownView:
				cam.eyeCm = subjectCenterCm + V3{ 0.f, 0.f, d };
				cam.upDir = V3{ 1.f, 0.f, 0.f };
				cam.isOrthographic = true;
				break;
			case WorkbenchViewPreset::ThreeQuarterFront:
			case WorkbenchViewPreset::MultiAngleWireframe: {
				constexpr float kDeg = 3.14159265358979323846f / 180.f;
				const float az = 45.f * kDeg;
				const float el = 12.f * kDeg;
				cam.eyeCm = subjectCenterCm + V3{ d * std::cos( el ) * std::cos( az ),
												  d * std::cos( el ) * std::sin( az ), d * std::sin( el ) };
				cam.upDir = V3{ 0.f, 0.f, 1.f };
				cam.isOrthographic = false;
				break;
			}
		}

		cam.viewMatrix = lookAtRH( cam.eyeCm, cam.targetCm, cam.upDir );
		cam.projMatrix = cam.isOrthographic ? orthoRH( cam.orthoHalfHeightCm * aspect, cam.orthoHalfHeightCm,
													   cam.nearCm, cam.farCm )
											: perspRH( cam.fovDeg, aspect, cam.nearCm, cam.farCm );
		return cam;
	}

	// Build synchronized 2x2 Multi-Angle Wireframe quad-view for the exact same sample frame!
	MultiAngleQuadView makeMultiAngleQuadView( V3 subjectCenterCm, uint32_t sampleFrameIndex,
											   float panelAspect = 1.f ) const noexcept {
		MultiAngleQuadView q{};
		q.sampleFrameIndex = sampleFrameIndex;
		q.panels[0] = makeCameraPreset( WorkbenchViewPreset::TrueSideView, subjectCenterCm, panelAspect );
		q.panels[1] = makeCameraPreset( WorkbenchViewPreset::FrontView, subjectCenterCm, panelAspect );
		q.panels[2] = makeCameraPreset( WorkbenchViewPreset::ThreeQuarterFront, subjectCenterCm, panelAspect );
		q.panels[3] = makeCameraPreset( WorkbenchViewPreset::TopDownView, subjectCenterCm, panelAspect );
		return q;
	}

	// Emit all live diagnostic overlays directly into DebugDraw (ZERO heap allocations!).
	void emitOverlays( DebugDraw& dd, const SkeletonData& skel, const PoseBuffer& pose,
					   const WorkbenchOverlayOptions& opts, std::span<const BoneSideTag> boneSides = {},
					   std::span<const float> jointViolationRatios = {},
					   const EditableMesh* skinnedMesh = nullptr, const FittedColliderSet* colliders = nullptr,
					   std::span<const SocketGizmo> sockets = {}, const V3* comCm = nullptr,
					   const SupportPolygon* supportPoly = nullptr ) const noexcept {
		using namespace engine::telemetry;
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );

		// 1. Common ground line & anatomical proportion rulers (cm grid + head-unit ticks).
		if ( opts.drawAnatomicalGrid ) {
			const float ext = cfg_.gridExtentCm;
			const float step = std::max( cfg_.gridMajorStepCm, 5.f );
			const uint32_t gridCol = rgba8( 90, 98, 112 );
			const float z0 = opts.floorZCm;
			for ( float p = -ext; p <= ext + 0.01f; p += step ) {
				dd.addLine( V3{ p, -ext, z0 }, V3{ p, ext, z0 }, gridCol, DebugCategory::Rendering );
				dd.addLine( V3{ -ext, p, z0 }, V3{ ext, p, z0 }, gridCol, DebugCategory::Rendering );
			}
			// Common sagittal ground baseline & vertical proportion ruler (0..proportionRulerHeadUnits) at x =
			// -ext
			// * 0.6
			const float rulerX = -ext * 0.6f;
			const uint32_t rulerUnits = std::max<uint32_t>( 1u, cfg_.proportionRulerHeadUnits );
			dd.addLine( V3{ -ext, 0.f, z0 }, V3{ ext, 0.f, z0 }, kColorWhite, DebugCategory::Rendering );
			dd.addLine( V3{ rulerX, 0.f, z0 },
						V3{ rulerX, 0.f, z0 + cfg_.headUnitHeightCm * float( rulerUnits ) }, kColorYellow,
						DebugCategory::Rendering );
			for ( uint32_t h = 1u; h <= rulerUnits; ++h ) {
				const float hz = z0 + float( h ) * cfg_.headUnitHeightCm;
				dd.addLine( V3{ rulerX - 6.f, 0.f, hz }, V3{ rulerX + 6.f, 0.f, hz }, kColorYellow,
							DebugCategory::Rendering );
			}
		}

		// 2. Skeleton hierarchy wireframe + Joint-limit violation heatmap!
		if ( opts.drawSkeleton ) {
			for ( uint32_t b = 0u; b < n; ++b ) {
				const V3 pos = pose.modelPos( b );
				uint32_t col = kColorWhite;
				if ( opts.drawJointLimitHeatmap && b < jointViolationRatios.size() ) {
					col = jointViolationHeatmapColor( jointViolationRatios[b] );
				} else if ( b < boneSides.size() ) {
					if ( boneSides[b] == BoneSideTag::Left )
						col = kColorCyan;
					else if ( boneSides[b] == BoneSideTag::Right )
						col = kColorOrange;
					else
						col = kColorGreen;
				}

				const int16_t pi = skel.parentIndex[b];
				if ( pi >= 0 && uint32_t( pi ) < n )
					dd.addLine( pose.modelPos( uint32_t( pi ) ), pos, col, DebugCategory::Gameplay );

				const bool violating = opts.drawJointLimitHeatmap && b < jointViolationRatios.size() &&
									   jointViolationRatios[b] >= cfg_.jointErrorThreshold;
				dd.addSphere( pos, violating ? 3.0f : 1.4f, col, DebugCategory::Gameplay, 8u );
			}
		}

		// 3. Skin-weight heatmap wireframe for selected bone index across ALL influences (inline + overflow)!
		if ( opts.drawSkinWeightHeatmap && skinnedMesh != nullptr && opts.skinHeatmapBoneIndex >= 0 &&
			 opts.skinHeatmapBoneIndex <= 65535 ) {
			const uint16_t targetB = uint16_t( opts.skinHeatmapBoneIndex );
			auto weightOf = [&]( const engine::geometry::SkinnedVertex& v ) noexcept -> float {
				return v.boneWeight( targetB );
			};
			const size_t vCount = skinnedMesh->vertices.size();
			const uint32_t tris = skinnedMesh->triangleCount();
			for ( uint32_t t = 0u; t < tris; ++t ) {
				const size_t base = size_t( t ) * 3u;
				if ( base + 2u >= skinnedMesh->indices.size() )
					break;
				const uint32_t i0 = skinnedMesh->indices[base + 0u];
				const uint32_t i1 = skinnedMesh->indices[base + 1u];
				const uint32_t i2 = skinnedMesh->indices[base + 2u];
				if ( i0 >= vCount || i1 >= vCount || i2 >= vCount )
					continue;
				const auto& v0 = skinnedMesh->vertices[i0];
				const auto& v1 = skinnedMesh->vertices[i1];
				const auto& v2 = skinnedMesh->vertices[i2];
				const float avgW = ( weightOf( v0 ) + weightOf( v1 ) + weightOf( v2 ) ) * ( 1.f / 3.f );
				const uint32_t col = skinWeightHeatmapColor( avgW );
				dd.addLine( v0.pos, v1.pos, col, DebugCategory::Rendering );
				dd.addLine( v1.pos, v2.pos, col, DebugCategory::Rendering );
				dd.addLine( v2.pos, v0.pos, col, DebugCategory::Rendering );
			}
		}

		// 4. Fitted hitbox collider gizmos transformed into live bone pose!
		if ( opts.drawHitboxes && colliders != nullptr ) {
			for ( const auto& c : colliders->colliders ) {
				if ( c.boneIndex >= n )
					continue;
				const V3 bPos = pose.modelPos( c.boneIndex );
				const Quat bRot = pose.modelRot( c.boneIndex );
				if ( c.shape == FittedShapeKind::Capsule ) {
					const V3 pA = bPos + engine::animation::quatRotate( bRot, c.capsule.pointA );
					const V3 pB = bPos + engine::animation::quatRotate( bRot, c.capsule.pointB );
					dd.addCapsule( pA, pB, c.capsule.radius, kColorMagenta, DebugCategory::Physics, 10u );
				} else if ( c.shape == FittedShapeKind::Obb ) {
					const V3 center = bPos + engine::animation::quatRotate( bRot, c.obb.center );
					const simd_float3 axes[3] = {
						engine::animation::quatRotate( bRot, c.obb.axes[0] ),
						engine::animation::quatRotate( bRot, c.obb.axes[1] ),
						engine::animation::quatRotate( bRot, c.obb.axes[2] ),
					};
					dd.addObb( center, c.obb.halfExtents, axes, kColorMagenta, DebugCategory::Physics );
				} else {
					const size_t hvCount = c.hull.vertices.size();
					for ( size_t t = 0u; t + 2u < c.hull.indices.size(); t += 3u ) {
						const uint32_t i0 = c.hull.indices[t];
						const uint32_t i1 = c.hull.indices[t + 1u];
						const uint32_t i2 = c.hull.indices[t + 2u];
						if ( i0 >= hvCount || i1 >= hvCount || i2 >= hvCount )
							continue;
						const V3 a = bPos + engine::animation::quatRotate( bRot, c.hull.vertices[i0] );
						const V3 b = bPos + engine::animation::quatRotate( bRot, c.hull.vertices[i1] );
						const V3 p = bPos + engine::animation::quatRotate( bRot, c.hull.vertices[i2] );
						dd.addLine( a, b, kColorMagenta, DebugCategory::Physics );
						dd.addLine( b, p, kColorMagenta, DebugCategory::Physics );
						dd.addLine( p, a, kColorMagenta, DebugCategory::Physics );
					}
				}
			}
		}

		// 5. Socket RGB orthonormal gizmos!
		if ( opts.drawSockets ) {
			const float len = cfg_.socketAxisLengthCm;
			for ( const auto& s : sockets ) {
				if ( s.parentBone >= n )
					continue;
				const V3 worldPos =
					pose.modelPos( s.parentBone ) +
					engine::animation::quatRotate( pose.modelRot( s.parentBone ), s.localPosCm );
				const Quat worldRot = engine::animation::quatNormalize(
					engine::animation::quatMul( pose.modelRot( s.parentBone ), s.localRot ) );
				dd.addArrow( worldPos,
							 worldPos + engine::animation::quatRotate( worldRot, V3{ len, 0.f, 0.f } ),
							 kColorRed, DebugCategory::Gameplay );
				dd.addArrow( worldPos,
							 worldPos + engine::animation::quatRotate( worldRot, V3{ 0.f, len, 0.f } ),
							 kColorGreen, DebugCategory::Gameplay );
				dd.addArrow( worldPos,
							 worldPos + engine::animation::quatRotate( worldRot, V3{ 0.f, 0.f, len } ),
							 kColorBlue, DebugCategory::Gameplay );
				dd.addText( worldPos + V3{ 0.f, 0.f, len * 0.5f }, s.name, kColorWhite,
							DebugCategory::Gameplay );
			}
		}

		// 6. Center-of-Mass plumb line + 2D support polygon!
		if ( opts.drawComAndSupport && comCm != nullptr ) {
			const float z0 = opts.floorZCm;
			const V3 plumbFoot{ comCm->x, comCm->y, z0 };
			bool inside = true;
			V2 closestXY{ comCm->x, comCm->y };
			const uint32_t polyCount =
				supportPoly ? std::min<uint32_t>( supportPoly->count, uint32_t( supportPoly->vertices.size() ) )
							: 0u;
			if ( supportPoly != nullptr && polyCount > 0u ) {
				if ( supportPoly->count <= supportPoly->vertices.size() )
					inside = supportPoly->containsOrProject( V2{ comCm->x, comCm->y }, closestXY );
				for ( uint32_t i = 0u; i < polyCount; ++i ) {
					const V2 a = supportPoly->vertices[i];
					const V2 b = supportPoly->vertices[( i + 1u ) % polyCount];
					dd.addLine( V3{ a.x, a.y, z0 + 0.5f }, V3{ b.x, b.y, z0 + 0.5f }, kColorCyan,
								DebugCategory::Physics );
				}
			}
			const uint32_t comCol = inside ? kColorGreen : kColorRed;
			dd.addSphere( *comCm, 3.5f, comCol, DebugCategory::Physics, 12u );
			dd.addLine( *comCm, plumbFoot, comCol, DebugCategory::Physics );
			dd.addSphere( plumbFoot, 2.0f, comCol, DebugCategory::Physics, 8u );
			if ( !inside )
				dd.addArrow( plumbFoot, V3{ closestXY.x, closestXY.y, z0 + 0.5f }, kColorRed,
							 DebugCategory::Physics );
		}
	}
};

} // namespace engine::tools
