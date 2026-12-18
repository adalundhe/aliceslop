#pragma once
#ifndef ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_HPP
#define ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_HPP

// ============================================================================
// OrraMetal Cinema Frontier Lane 2:
//   Autonomous Director, Virtual 1st AC, Live Multi-Cam Production Switcher &
//   Non-Linear Editorial Conform Engine
//
// Core Systems:
//   1. FilmGrammarAndEnsembleDpSolver
//      - Exact signed half-space 180-deg Line-of-Action test
//      - 30-deg minimum angle / 20% focal-size jump-cut guard
//      - Neutral cutaway & continuous camera-move axis-crossing bridge validator
//      - Eyeline & screen-direction opposition matching across shot/reverse-shot
//      - Multi-subject N-actor Ensemble Framing optimizer (headroom, lead room,
//        silhouette-merger avoidance & anti-joint-crop framing nudge)
//   2. VirtualFirstAcAndOperatorPhysics
//      - Torque- and velocity-limited motorized follow-focus solver with
//        anticipation lead & smooth C2 S-curve rack-focus beats
//      - Physical 7-rig operator ergonomics simulator (Locked Tripod, Handheld
//        Shoulder, Iso-Elastic Steadicam, 3-Axis Gimbal, Dolly on Rails,
//        Technocrane Boom, Russian Arm Pursuit Vehicle)
//   3. LiveMultiCamProductionSwitcher
//      - Manages A/B/C/D+ live camera rigs (Manual / Beat-Locked /
//        Match-on-Action peak-velocity cut window / AI-Grammar director)
//      - Exact J-Cut audio-lead & L-Cut audio-trail split triggers
//      - Whip-Pan & Foreground-Wipe Hidden-Cut "Oner" synthesizers
//      - Zero-pop C2 continuous Gameplay <-> Cinematic handoffs
//   4. NonLinearEditorialAndConformEngine
//      - Real CMX 3600 EDL emitter & parser (bit-exact SMPTE timecodes)
//      - Real OpenTimelineIO (.otio RFC 8259 JSON) serializer & deserializer
//      - Real FCPXML 1.10 exporter
//      - Non-destructive Slip / Slide / Ripple edits, multi-take switching &
//        analytical speed-ramp time remapping
//      - Animated Aspect-Ratio Matte Morphing (2.39:1 <-> 1.43:1 IMAX, etc.)
//      - Virtual Scouting Viewfinder (turret lens kit, solar ephemeris
//        sun-seeker, CSV & strict JSON shot-list export)
//
// Performance & Safety Invariants:
//   - Zero-cost disabled path (enabled == false -> strictly 0 heap allocations)
//   - Strictly 0 steady-state heap allocations in hot frame evaluation
//   - Pure C++20 (-std=c++20 -Wall -Wextra -Werror), 100% engine-generic
// ============================================================================

#include "Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::cinematics::cinema_frontier {

// ============================================================================
// Internal Math & String Utilities
// ============================================================================
namespace detail {

[[nodiscard]] inline simd_float2 safeNormalize2( simd_float2 v, simd_float2 fallback ) noexcept {
	if ( !std::isfinite( v.x ) || !std::isfinite( v.y ) ) {
		return fallback;
	}
	const float lenSq = v.x * v.x + v.y * v.y;
	if ( lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

inline void stepDampedOscillator( float& value, float& velocity, float target, float omega, float zeta,
								  float dt ) noexcept {
	if ( dt <= 0.0f || !std::isfinite( dt ) ) {
		return;
	}
	if ( !std::isfinite( value ) || !std::isfinite( velocity ) || !std::isfinite( target ) ) {
		value = std::isfinite( target ) ? target : 0.0f;
		velocity = 0.0f;
		return;
	}
	const double w = std::max( std::isfinite( omega ) ? static_cast<double>( omega ) : 1e-3, 1e-3 );
	const double z = std::max( std::isfinite( zeta ) ? static_cast<double>( zeta ) : 0.01, 0.01 );
	const double t = static_cast<double>( dt );
	const double x0 = static_cast<double>( value ) - static_cast<double>( target );
	const double v0 = static_cast<double>( velocity );

	double xNext = 0.0;
	double vNext = 0.0;
	if ( std::fabs( z - 1.0 ) < 1e-4 ) {
		// Critically damped exact closed-form analytical solution.
		const double decay = std::exp( -w * t );
		const double c2 = v0 + w * x0;
		xNext = decay * ( x0 + c2 * t );
		vNext = decay * ( v0 - w * c2 * t );
	} else if ( z < 1.0 ) {
		// Underdamped exact closed-form analytical solution.
		const double alpha = z * w;
		const double wd = w * std::sqrt( 1.0 - z * z );
		const double decay = std::exp( -alpha * t );
		const double c = std::cos( wd * t );
		const double s = std::sin( wd * t );
		const double b = ( v0 + alpha * x0 ) / wd;
		xNext = decay * ( x0 * c + b * s );
		vNext = decay * ( v0 * c - ( alpha * b + wd * x0 ) * s );
	} else {
		// Overdamped exact closed-form analytical solution using strictly negative roots (unconditionally stable).
		const double sqrtTerm = std::sqrt( z * z - 1.0 );
		const double r2 = -w * ( z + sqrtTerm );
		const double r1 = ( w * w ) / r2;
		const double e1 = std::exp( r1 * t );
		const double e2 = std::exp( r2 * t );
		const double invSpan = 1.0 / ( r1 - r2 );
		const double c1 = ( v0 - r2 * x0 ) * invSpan;
		const double c2 = ( r1 * x0 - v0 ) * invSpan;
		xNext = c1 * e1 + c2 * e2;
		vNext = c1 * r1 * e1 + c2 * r2 * e2;
	}

	value = static_cast<float>( static_cast<double>( target ) + xNext );
	velocity = static_cast<float>( vNext );
}

inline void stepDampedOscillator3( simd_float3& value, simd_float3& velocity, simd_float3 target, float omega,
								   float zeta, float dt ) noexcept {
	float x = value.x, y = value.y, z = value.z;
	float vx = velocity.x, vy = velocity.y, vz = velocity.z;
	stepDampedOscillator( x, vx, target.x, omega, zeta, dt );
	stepDampedOscillator( y, vy, target.y, omega, zeta, dt );
	stepDampedOscillator( z, vz, target.z, omega, zeta, dt );
	value = simd_make_float3( x, y, z );
	velocity = simd_make_float3( vx, vy, vz );
}

inline void copyFixedLabel( std::array<char, 32>& dst, std::string_view src ) noexcept {
	dst.fill( '\0' );
	const size_t n = std::min( src.size(), dst.size() - 1u );
	if ( n > 0u ) {
		std::memcpy( dst.data(), src.data(), n );
	}
}

[[nodiscard]] inline std::string_view fixedLabelView( const std::array<char, 32>& buf ) noexcept {
	size_t n = 0u;
	while ( n < buf.size() && buf[n] != '\0' ) {
		++n;
	}
	return std::string_view( buf.data(), n );
}

[[nodiscard]] inline std::string escapeJsonString( std::string_view s ) {
	std::string out;
	out.reserve( s.size() + 8u );
	for ( const unsigned char ch : s ) {
		switch ( ch ) {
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
				if ( ch < 0x20u ) {
					char hex[8]{};
					std::snprintf( hex, sizeof( hex ), "\\u%04x", static_cast<unsigned>( ch ) );
					out += hex;
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string escapeXmlText( std::string_view s ) {
	std::string out;
	out.reserve( s.size() + 8u );
	for ( const char ch : s ) {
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
				out += "&apos;";
				break;
			default:
				out.push_back( ch );
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string escapeCsvField( std::string_view s ) {
	bool needsQuotes = false;
	for ( const char ch : s ) {
		if ( ch == ',' || ch == '"' || ch == '\n' || ch == '\r' ) {
			needsQuotes = true;
			break;
		}
	}
	if ( !needsQuotes ) {
		return std::string( s );
	}
	std::string out;
	out.reserve( s.size() + 4u );
	out.push_back( '"' );
	for ( const char ch : s ) {
		if ( ch == '"' ) {
			out += "\"\"";
		} else {
			out.push_back( ch );
		}
	}
	out.push_back( '"' );
	return out;
}

[[nodiscard]] inline std::string_view trimAscii( std::string_view sv ) noexcept {
	while ( !sv.empty() && std::isspace( static_cast<unsigned char>( sv.front() ) ) != 0 ) {
		sv.remove_prefix( 1u );
	}
	while ( !sv.empty() && std::isspace( static_cast<unsigned char>( sv.back() ) ) != 0 ) {
		sv.remove_suffix( 1u );
	}
	return sv;
}

[[nodiscard]] inline std::string sanitizeEdlReelName( std::string_view reel ) {
	std::string out;
	out.reserve( 8u );
	for ( const unsigned char ch : reel ) {
		if ( out.size() >= 8u ) {
			break;
		}
		if ( std::isalnum( ch ) != 0 || ch == '_' || ch == '-' ) {
			out.push_back( static_cast<char>( std::toupper( ch ) ) );
		} else if ( std::isspace( ch ) != 0 ) {
			out.push_back( '_' );
		}
	}
	if ( out.empty() ) {
		out = "AX";
	}
	return out;
}

} // namespace detail

// ============================================================================
// SYSTEM 1: Computational Film Grammar & Multi-Subject Ensemble DP Solver
// ============================================================================

struct CutBridgeContext {
	bool isNeutralCutaway = false;		  // True if candidate shot is an axis-neutral insert/overhead/head-on
	bool isContinuousCameraMove = false;  // True if camera moved continuously rather than hard-cutting
	bool precededByNeutralBridge = false; // True if previous shot already broke the old 180-deg axis
	bool samePrimarySubject = true;		  // True if both shots frame the same primary subject (30-deg check)
};

struct EnsembleFramingResult {
	CinemaCameraPose cameraPose{};
	FilmGrammarAudit audit{};
	bool valid = false;
	uint32_t framedActorCount = 0u;
	float achievedHeadroomNdc = 0.0f;
	float achievedLeadRoomNdc = 0.0f;
};

class FilmGrammarAndEnsembleDpSolver {
public:
	FilmGrammarAndEnsembleDpSolver() = default;

	void configure( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) noexcept {
		enabled_ = cfg.enabled;
		cfg_ = cfg.filmGrammar;
		maxActors_ = cfg.limits.maxActors;
	}

	void resetAxisLock() noexcept {
		axisLocked_ = false;
		committedSideSign_ = 1.0f;
		lastWasNeutralBridge_ = false;
	}

	// Signed perpendicular distance from the 180-degree Line of Action connecting Actor A -> Actor B in XY.
	[[nodiscard]] static float signedLineOfActionDistanceM( simd_float3 camPosM, simd_float3 actorAEyeM,
															simd_float3 actorBEyeM ) noexcept {
		const simd_float2 axis = detail::safeNormalize2(
			simd_make_float2( actorBEyeM.x - actorAEyeM.x, actorBEyeM.y - actorAEyeM.y ),
			simd_make_float2( 1.0f, 0.0f ) );
		const simd_float2 normal = simd_make_float2( -axis.y, axis.x );
		const simd_float2 mid =
			simd_make_float2( 0.5f * ( actorAEyeM.x + actorBEyeM.x ), 0.5f * ( actorAEyeM.y + actorBEyeM.y ) );
		return ( camPosM.x - mid.x ) * normal.x + ( camPosM.y - mid.y ) * normal.y;
	}

	// Canonical pair ordering so swapping speaker/listener across reverse cuts NEVER inverts the locked 180-deg side!
	static void canonicalLinePair( const ActorStagePose& a, const ActorStagePose& b, simd_float3& outEyeA,
								   simd_float3& outEyeB ) noexcept {
		if ( a.actorId != b.actorId ) {
			if ( a.actorId < b.actorId ) {
				outEyeA = a.eyePos;
				outEyeB = b.eyePos;
			} else {
				outEyeA = b.eyePos;
				outEyeB = a.eyePos;
			}
			return;
		}
		if ( a.eyePos.x < b.eyePos.x || ( a.eyePos.x == b.eyePos.x && a.eyePos.y <= b.eyePos.y ) ) {
			outEyeA = a.eyePos;
			outEyeB = b.eyePos;
		} else {
			outEyeA = b.eyePos;
			outEyeB = a.eyePos;
		}
	}

	// Locks the committed 180-degree side from an establishing camera pose.
	void establishLineOfAction( const CinemaCameraPose& establishingCam, const ActorStagePose& actorA,
								const ActorStagePose& actorB ) noexcept {
		simd_float3 cA{}, cB{};
		canonicalLinePair( actorA, actorB, cA, cB );
		const float d = signedLineOfActionDistanceM( establishingCam.positionM, cA, cB );
		committedSideSign_ = ( d >= 0.0f ) ? 1.0f : -1.0f;
		axisLocked_ = true;
		lastWasNeutralBridge_ = isNeutralAxisAngle( establishingCam, actorA, actorB );
	}

	[[nodiscard]] bool isAxisLocked() const noexcept { return axisLocked_; }
	[[nodiscard]] float committedLineSideSign() const noexcept { return committedSideSign_; }

	// Detects whether a shot is geometrically axis-neutral (overhead or aligned along the line of action).
	[[nodiscard]] bool isNeutralAxisAngle( const CinemaCameraPose& cam, const ActorStagePose& actorA,
										   const ActorStagePose& actorB ) const noexcept {
		const simd_float3 f = cam.forward();
		if ( std::fabs( f.z ) >= 0.85f ) {
			return true; // Overhead god's-eye / neutral cutaway
		}
		const simd_float2 axis = detail::safeNormalize2(
			simd_make_float2( actorB.eyePos.x - actorA.eyePos.x, actorB.eyePos.y - actorA.eyePos.y ),
			simd_make_float2( 1.0f, 0.0f ) );
		const simd_float2 fxy = detail::safeNormalize2( simd_make_float2( f.x, f.y ), axis );
		const float cosTol = std::cos( cfg_.axisBridgeNeutralYawTolDeg * kCinemaDegToRad );
		const float signedDist = signedLineOfActionDistanceM( cam.positionM, actorA.eyePos, actorB.eyePos );
		return ( std::fabs( fxy.x * axis.x + fxy.y * axis.y ) >= cosTol ) &&
			   ( std::fabs( signedDist ) <= std::max( cfg_.lineOfActionMinMarginM * 2.0f, 0.25f ) );
	}

	// Audits framing composition of a single camera pose (joint crop bands & silhouette mergers; 0 allocs).
	[[nodiscard]] FilmGrammarAudit auditComposition( const CinemaCameraPose& cam,
													 std::span<const ActorStagePose> actors ) const noexcept {
		FilmGrammarAudit audit{};
		if ( !enabled_ ) {
			return audit;
		}
		const size_t n = std::min<size_t>( actors.size(), static_cast<size_t>( maxActors_ ) );
		const float tanHalfH = std::max( cam.tanHalfHorizontalFov(), 1e-4f );

		for ( size_t i = 0u; i < n; ++i ) {
			const ActorStagePose& a = actors[i];
			simd_float2 eyeNdc{};
			float eyeDepth = 0.0f;
			if ( !cam.projectWorldToNdc( a.eyePos, eyeNdc, eyeDepth ) ) {
				continue;
			}
			if ( std::fabs( eyeNdc.x ) > 1.15f ) {
				continue;
			}
			for ( uint32_t k = 0u; k < kJointBandCount; ++k ) {
				const simd_float3 jointWorld =
					simd_make_float3( a.worldPos.x, a.worldPos.y, a.worldPos.z + a.jointHeights[k] );
				simd_float2 jNdc{};
				float jDepth = 0.0f;
				if ( cam.projectWorldToNdc( jointWorld, jNdc, jDepth ) && std::fabs( jNdc.x ) <= 1.05f ) {
					const bool hitsBottomEdge = std::fabs( jNdc.y + 1.0f ) <= cfg_.jointCropBandHalfNdc;
					const bool hitsTopEdge = std::fabs( jNdc.y - 1.0f ) <= cfg_.jointCropBandHalfNdc;
					if ( hitsBottomEdge || hitsTopEdge ) {
						audit.badJointCropMask |= ( 1u << k );
					}
				}
			}
		}

		// Pairwise screen-space silhouette merger check (0 heap allocs).
		for ( size_t i = 0u; i < n; ++i ) {
			simd_float2 ndcFootI{}, ndcHeadI{}, ndcMidI{};
			float dFootI = 0.0f, dHeadI = 0.0f, dMidI = 0.0f;
			const simd_float3 midI = simd_make_float3(
				actors[i].worldPos.x, actors[i].worldPos.y, 0.5f * ( actors[i].worldPos.z + actors[i].headTopZ ) );
			if ( !cam.projectWorldToNdc( midI, ndcMidI, dMidI ) || std::fabs( ndcMidI.x ) > 1.1f ) {
				continue;
			}
			(void)cam.projectWorldToNdc( actors[i].worldPos, ndcFootI, dFootI );
			(void)cam.projectWorldToNdc(
				simd_make_float3( actors[i].worldPos.x, actors[i].worldPos.y, actors[i].headTopZ ), ndcHeadI,
				dHeadI );
			const float halfWi = actors[i].bodyRadiusM / ( std::max( dMidI, 0.1f ) * tanHalfH );
			const float minYi = std::min( ndcFootI.y, ndcHeadI.y );
			const float maxYi = std::max( ndcFootI.y, ndcHeadI.y );

			for ( size_t j = i + 1u; j < n; ++j ) {
				simd_float2 ndcFootJ{}, ndcHeadJ{}, ndcMidJ{};
				float dFootJ = 0.0f, dHeadJ = 0.0f, dMidJ = 0.0f;
				const simd_float3 midJ = simd_make_float3( actors[j].worldPos.x, actors[j].worldPos.y,
														   0.5f * ( actors[j].worldPos.z + actors[j].headTopZ ) );
				if ( !cam.projectWorldToNdc( midJ, ndcMidJ, dMidJ ) || std::fabs( ndcMidJ.x ) > 1.1f ) {
					continue;
				}
				(void)cam.projectWorldToNdc( actors[j].worldPos, ndcFootJ, dFootJ );
				(void)cam.projectWorldToNdc(
					simd_make_float3( actors[j].worldPos.x, actors[j].worldPos.y, actors[j].headTopZ ), ndcHeadJ,
					dHeadJ );
				const float halfWj = actors[j].bodyRadiusM / ( std::max( dMidJ, 0.1f ) * tanHalfH );
				const float minYj = std::min( ndcFootJ.y, ndcHeadJ.y );
				const float maxYj = std::max( ndcFootJ.y, ndcHeadJ.y );

				const float ovX = ( halfWi + halfWj ) - std::fabs( ndcMidI.x - ndcMidJ.x );
				const float ovY = std::min( maxYi, maxYj ) - std::max( minYi, minYj );
				if ( ovX > cfg_.silhouetteOverlapThresholdNdc && ovY > 0.05f ) {
					++audit.silhouetteMergerCount;
				}
			}
		}

		audit.grammarScore01 = computeGrammarScore( audit );
		return audit;
	}

	// Evaluates eyeline & screen-direction matching between Shot A (Speaker A) and Reverse Shot B (Speaker B).
	// If Speaker A looks screen-right (dot(lookA, rightA) > 0), legal reverse shot guarantees Speaker B looks
	// screen-left (dot(lookB, rightB) < 0) with matching off-axis angle magnitude!
	static void evaluateEyelineMatch( const CinemaCameraPose& shotA, const ActorStagePose& speakerA,
									  const CinemaCameraPose& shotB, const ActorStagePose& speakerB,
									  float& outMismatchDeg, bool& outOpposedMatch ) noexcept {
		const simd_float3 lookA = detail::safeNormalize3( speakerA.lookDir, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 lookB = detail::safeNormalize3( speakerB.lookDir, simd_make_float3( -1.0f, 0.0f, 0.0f ) );

		const simd_float3 rA = shotA.right();
		const simd_float3 uA = shotA.up();
		const simd_float3 backA = -shotA.forward();

		const simd_float3 rB = shotB.right();
		const simd_float3 uB = shotB.up();
		const simd_float3 backB = -shotB.forward();

		const float screenRightA = simd_dot( lookA, rA );
		const float screenRightB = simd_dot( lookB, rB );
		const float yawA = std::atan2( screenRightA, simd_dot( lookA, backA ) ) * kCinemaRadToDeg;
		const float yawB = std::atan2( screenRightB, simd_dot( lookB, backB ) ) * kCinemaRadToDeg;

		const float elevA = std::asin( std::clamp( simd_dot( lookA, uA ), -1.0f, 1.0f ) ) * kCinemaRadToDeg;
		const float elevB = std::asin( std::clamp( simd_dot( lookB, uB ), -1.0f, 1.0f ) ) * kCinemaRadToDeg;

		// Opposed gaze directions across a reverse cut cancel: yawA + yawB == 0 and elevA + elevB == 0.
		const float horizErr = std::fabs( yawA + yawB );
		const float vertErr = std::fabs( elevA + elevB );
		outMismatchDeg = std::hypot( horizErr, vertErr );

		// Screen-direction opposition: if both have meaningful horizontal gaze, signs must strictly oppose.
		if ( std::fabs( screenRightA ) > 0.05f && std::fabs( screenRightB ) > 0.05f ) {
			outOpposedMatch = ( screenRightA * screenRightB ) < 0.0f;
		} else {
			outOpposedMatch = ( horizErr <= 15.0f );
		}
	}

	// Full computational film grammar audit across a proposed cut (prevCam -> candCam; 0 heap allocs).
	[[nodiscard]] FilmGrammarAudit auditCut( const CinemaCameraPose& prevCam, const CinemaCameraPose& candCam,
											 const ActorStagePose& actorA, const ActorStagePose& actorB,
											 std::span<const ActorStagePose> sceneActors,
											 const CutBridgeContext& bridge = {} ) const noexcept {
		FilmGrammarAudit audit = auditComposition( candCam, sceneActors );
		if ( !enabled_ ) {
			return audit;
		}

		// 1. Exact signed half-space 180-degree Line-of-Action test + Axis Bridge Validator.
		simd_float3 cA{}, cB{};
		canonicalLinePair( actorA, actorB, cA, cB );
		const float prevSignedD = signedLineOfActionDistanceM( prevCam.positionM, cA, cB );
		const float candSignedD = signedLineOfActionDistanceM( candCam.positionM, cA, cB );
		const float refSign = axisLocked_ ? committedSideSign_ : ( ( prevSignedD >= 0.0f ) ? 1.0f : -1.0f );
		audit.signedLineDistanceM = candSignedD * refSign;

		const bool candIsNeutral = bridge.isNeutralCutaway || isNeutralAxisAngle( candCam, actorA, actorB );
		const bool prevWasNeutral =
			bridge.precededByNeutralBridge || lastWasNeutralBridge_ || isNeutralAxisAngle( prevCam, actorA, actorB );
		const bool crossedLine = ( candSignedD * refSign ) < cfg_.lineOfActionMinMarginM;

		const simd_float3 mid = ( actorA.eyePos + actorB.eyePos ) * 0.5f;
		const simd_float3 anchor = bridge.samePrimarySubject ? actorA.eyePos : mid;
		const simd_float3 vPrev =
			detail::safeNormalize3( prevCam.positionM - anchor, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
		const simd_float3 vCand =
			detail::safeNormalize3( candCam.positionM - anchor, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
		audit.cameraAngleDeltaDeg =
			std::acos( std::clamp( simd_dot( vPrev, vCand ), -1.0f, 1.0f ) ) * kCinemaRadToDeg;

		if ( crossedLine ) {
			const bool continuousLegal =
				bridge.isContinuousCameraMove &&
				( audit.cameraAngleDeltaDeg <= cfg_.axisBridgeMaxContinuousStepDeg );
			if ( candIsNeutral || prevWasNeutral || continuousLegal ) {
				audit.axisBridgeValid = true;
				audit.violates180Line = false;
			} else {
				audit.axisBridgeValid = false;
				audit.violates180Line = true;
			}
		} else {
			audit.axisBridgeValid = true;
			audit.violates180Line = false;
		}

		// 2. 30-degree minimum angle / 20% focal-size jump-cut guard (on same subject).
		const float dPrev = std::max( simd_length( prevCam.positionM - anchor ), 0.1f );
		const float dCand = std::max( simd_length( candCam.positionM - anchor ), 0.1f );
		const float magPrev = ( prevCam.focalLengthMm / std::max( prevCam.sensorWidthMm, 1.0f ) ) / dPrev;
		const float magCand = ( candCam.focalLengthMm / std::max( candCam.sensorWidthMm, 1.0f ) ) / dCand;
		audit.focalSizeDeltaFrac = std::fabs( magCand - magPrev ) / std::max( magPrev, 1e-5f );

		if ( bridge.samePrimarySubject && !bridge.isContinuousCameraMove ) {
			audit.violates30DegJumpCut = ( audit.cameraAngleDeltaDeg < cfg_.minCutAngleDeg ) &&
										 ( audit.focalSizeDeltaFrac < cfg_.minFocalSizeDeltaFrac );
		} else {
			audit.violates30DegJumpCut = false;
		}

		// 3. Eyeline & Screen-Direction Match across shot/reverse-shot cuts.
		if ( !bridge.samePrimarySubject ) {
			evaluateEyelineMatch( prevCam, actorA, candCam, actorB, audit.eyelineMismatchDeg,
								  audit.eyelineOpposedMatch );
		} else {
			audit.eyelineMismatchDeg = 0.0f;
			audit.eyelineOpposedMatch = true;
		}

		audit.grammarScore01 = computeGrammarScore( audit );
		return audit;
	}

	// Commits an accepted cut to update 180-degree axis lock & neutral-bridge history.
	void commitAcceptedShot( const CinemaCameraPose& acceptedCam, const ActorStagePose& actorA,
							 const ActorStagePose& actorB, bool isNeutralCutaway = false ) noexcept {
		const bool neutral = isNeutralCutaway || isNeutralAxisAngle( acceptedCam, actorA, actorB );
		lastWasNeutralBridge_ = neutral;
		if ( !neutral ) {
			simd_float3 cA{}, cB{};
			canonicalLinePair( actorA, actorB, cA, cB );
			const float d = signedLineOfActionDistanceM( acceptedCam.positionM, cA, cB );
			if ( std::fabs( d ) >= cfg_.lineOfActionMinMarginM ) {
				committedSideSign_ = ( d >= 0.0f ) ? 1.0f : -1.0f;
				axisLocked_ = true;
			}
		}
	}

	// Synthesizes a mathematically 180-degree legal, eyeline-matched reverse shot for Speaker B
	// mirroring Shot A's off-axis geometry across the perpendicular bisector on the SAME half-space!
	[[nodiscard]] CinemaCameraPose solveLegalReverseShot( const CinemaCameraPose& shotA,
														  const ActorStagePose& speakerA,
														  const ActorStagePose& speakerB ) const noexcept {
		simd_float3 cA{}, cB{};
		canonicalLinePair( speakerA, speakerB, cA, cB );
		const simd_float2 axisCanon =
			detail::safeNormalize2( simd_make_float2( cB.x - cA.x, cB.y - cA.y ), simd_make_float2( 1.0f, 0.0f ) );
		const simd_float2 axisAB = detail::safeNormalize2(
			simd_make_float2( speakerB.eyePos.x - speakerA.eyePos.x, speakerB.eyePos.y - speakerA.eyePos.y ),
			simd_make_float2( 1.0f, 0.0f ) );
		const simd_float3 axis3 = simd_make_float3( axisAB.x, axisAB.y, 0.0f );
		const simd_float3 sideNCanon = simd_make_float3( -axisCanon.y, axisCanon.x, 0.0f );
		const float dA = signedLineOfActionDistanceM( shotA.positionM, cA, cB );
		const float sideSign = axisLocked_ ? committedSideSign_ : ( ( dA >= 0.0f ) ? 1.0f : -1.0f );

		// Decompose Shot A's offset from Speaker A along (axisAB, sideNCanon, Z).
		const simd_float3 relA = shotA.positionM - speakerA.eyePos;
		const float alongA = simd_dot( relA, axis3 );
		const float perpA =
			std::max( std::fabs( simd_dot( relA, sideNCanon ) ), cfg_.lineOfActionMinMarginM + 0.35f );
		const float dzA = relA.z;

		// Mirror along axisAB while keeping STRICTLY the same canonical half-space (sideSign * perpA)!
		const simd_float3 posB = speakerB.eyePos - axis3 * alongA + sideNCanon * ( sideSign * perpA ) +
								 simd_make_float3( 0.0f, 0.0f, dzA );
		return CinemaCameraPose::lookAt( posB, speakerB.eyePos, shotA.focalLengthMm, shotA.sensorWidthMm,
										 shotA.aspectRatio, shotA.tStop, 0.0f );
	}

	// Multi-Subject Ensemble Framing Optimizer (0 heap allocations!):
	// Solves optimal focal length + pullback + pan/tilt to frame N moving actors with target
	// headroom & lead-room while nudging crop framing cleanly off forbidden joint-slice bands.
	[[nodiscard]] EnsembleFramingResult
	solveEnsembleFraming( std::span<const ActorStagePose> actors, simd_float3 preferredViewFromDirXY,
						  float aspectRatio, EnsembleShotScale shotScale = kShotScaleAutoEnsemble,
						  bool respectLocked180Side = false, const ActorStagePose* lineActorA = nullptr,
						  const ActorStagePose* lineActorB = nullptr ) const noexcept {
		EnsembleFramingResult res{};
		if ( !enabled_ || actors.empty() ) {
			return res;
		}
		const size_t n = std::min<size_t>( actors.size(), static_cast<size_t>( maxActors_ ) );
		const float safeAspect = std::max( aspectRatio, 0.25f );

		// Determine horizontal camera view direction (pointing FROM ensemble center TOWARD camera).
		simd_float2 dirXY =
			detail::safeNormalize2( simd_make_float2( preferredViewFromDirXY.x, preferredViewFromDirXY.y ),
									simd_make_float2( 0.0f, -1.0f ) );
		if ( respectLocked180Side && axisLocked_ && lineActorA != nullptr && lineActorB != nullptr ) {
			simd_float3 cA{}, cB{};
			canonicalLinePair( *lineActorA, *lineActorB, cA, cB );
			const simd_float2 axis =
				detail::safeNormalize2( simd_make_float2( cB.x - cA.x, cB.y - cA.y ), simd_make_float2( 1.0f, 0.0f ) );
			const simd_float2 legalSide =
				simd_make_float2( -axis.y * committedSideSign_, axis.x * committedSideSign_ );
			if ( dirXY.x * legalSide.x + dirXY.y * legalSide.y < 0.1f ) {
				dirXY = legalSide;
			}
		}

		const simd_float3 camBack = simd_make_float3( dirXY.x, dirXY.y, 0.0f );
		const simd_float3 camFwd = -camBack;
		const simd_float3 camRight = detail::safeNormalize3(
			simd_cross( camFwd, simd_make_float3( 0.0f, 0.0f, 1.0f ) ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );

		// Gather horizontal/depth/vertical bounds and gaze-weighted lead direction.
		float minR = std::numeric_limits<float>::max();
		float maxR = -std::numeric_limits<float>::max();
		float minDepth = std::numeric_limits<float>::max();
		float maxDepth = -std::numeric_limits<float>::max();
		float maxHeadZ = -std::numeric_limits<float>::max();
		float minFootZ = std::numeric_limits<float>::max();
		float minKneeZ = std::numeric_limits<float>::max();
		float minWristHipZ = std::numeric_limits<float>::max();
		float minNeckZ = std::numeric_limits<float>::max();

		float weightSum = 0.0f;
		float gazeRightAccum = 0.0f;

		for ( size_t i = 0u; i < n; ++i ) {
			const ActorStagePose& a = actors[i];
			const float w = 1.0f + 2.0f * std::clamp( a.speakingWeight01, 0.0f, 1.0f ) +
							2.5f * std::clamp( a.threatWeight01, 0.0f, 1.0f );
			weightSum += w;

			const simd_float3 lk = detail::safeNormalize3( a.lookDir, camRight );
			gazeRightAccum += w * simd_dot( lk, camRight );

			const float projR = simd_dot( a.worldPos, camRight );
			const float projD = simd_dot( a.worldPos, camBack );
			minR = std::min( minR, projR - a.bodyRadiusM );
			maxR = std::max( maxR, projR + a.bodyRadiusM );
			minDepth = std::min( minDepth, projD - a.bodyRadiusM );
			maxDepth = std::max( maxDepth, projD + a.bodyRadiusM );

			maxHeadZ = std::max( maxHeadZ, a.headTopZ );
			minFootZ = std::min( minFootZ, a.worldPos.z );
			minKneeZ = std::min( minKneeZ, a.worldPos.z + a.jointHeights[kJointBandKnee] );
			minWristHipZ = std::min( minWristHipZ, a.worldPos.z + a.jointHeights[kJointBandWristHip] );
			minNeckZ = std::min( minNeckZ, a.worldPos.z + a.jointHeights[kJointBandNeck] );
		}

		const float horizSpan = std::max( maxR - minR, 0.5f );
		const float centerR = 0.5f * ( minR + maxR );
		const float centerD = 0.5f * ( minDepth + maxDepth );
		const float frontOffset = std::max( maxDepth - centerD, 0.25f );

		EnsembleShotScale effScale = shotScale;
		if ( effScale == kShotScaleAutoEnsemble ) {
			effScale = ( n >= 3u || horizSpan > 2.2f ) ? kShotScaleFullBody : kShotScaleCowboyMid;
		}

		float bottomTargetZ = minFootZ - 0.12f;
		if ( effScale == kShotScaleCowboyMid ) {
			// Mid-thigh crop: cleanly midway between knee & hip/wrist bands.
			bottomTargetZ = 0.5f * ( minKneeZ + minWristHipZ );
		} else if ( effScale == kShotScaleMediumClose ) {
			// Mid-chest crop: cleanly midway between wrist/hip & neck bands.
			bottomTargetZ = 0.5f * ( minWristHipZ + minNeckZ );
		}

		const float vertSpan = std::max( maxHeadZ - bottomTargetZ, 0.35f );
		const float headroom = cfg_.ensembleTargetHeadroomNdc;
		const float usableVertNdc = std::max( 2.0f - headroom - 0.04f, 0.5f );

		// Lead room: shift horizontal aim point in dominant gaze direction so actors look into open frame.
		const float avgGazeRight = ( weightSum > 1e-5f ) ? std::clamp( gazeRightAccum / weightSum, -1.0f, 1.0f ) : 0.0f;
		const float leadShiftM = avgGazeRight * cfg_.ensembleTargetLeadRoomNdc * ( 0.5f * horizSpan + 0.5f );

		// Choose focal length proportional to compactness (portrait compression for tight shots, wider for wide).
		const float spreadT = std::clamp( ( horizSpan - 0.8f ) / 5.0f, 0.0f, 1.0f );
		const float nominalFocal =
			std::clamp( 62.0f - 34.0f * spreadT, cfg_.ensembleMinFocalMm, cfg_.ensembleMaxFocalMm );

		auto buildCandidate = [&]( float focalMm, float pullbackScale, float aimDz,
								   float yawNudgeRad ) noexcept -> CinemaCameraPose {
			const float cy = std::cos( yawNudgeRad );
			const float sy = std::sin( yawNudgeRad );
			const simd_float2 rotDir =
				simd_make_float2( dirXY.x * cy - dirXY.y * sy, dirXY.x * sy + dirXY.y * cy );
			const simd_float3 back = simd_make_float3( rotDir.x, rotDir.y, 0.0f );

			const float clampedFocal = std::clamp( focalMm, cfg_.ensembleMinFocalMm, cfg_.ensembleMaxFocalMm );
			const float th = cfg_.ensembleSensorWidthMm / ( 2.0f * clampedFocal );
			const float tv = th / safeAspect;

			const float halfW = 0.5f * horizSpan + std::fabs( leadShiftM ) + 0.22f;
			const float halfH = 0.5f * vertSpan;
			const float reqDistH = ( halfW / std::max( 0.84f * th, 1e-4f ) ) + frontOffset;
			const float reqDistV = ( halfH / std::max( ( 0.5f * usableVertNdc ) * tv, 1e-4f ) ) + frontOffset;
			const float baseDist = std::max( reqDistH, reqDistV );

			float finalFocal = clampedFocal;
			float finalDist = baseDist * pullbackScale;
			if ( finalDist > cfg_.ensembleMaxPullbackM ) {
				const float ratio = cfg_.ensembleMaxPullbackM / std::max( finalDist, 1e-3f );
				finalFocal = std::clamp( clampedFocal * ratio, cfg_.ensembleMinFocalMm, cfg_.ensembleMaxFocalMm );
				finalDist = cfg_.ensembleMaxPullbackM;
			}
			finalDist = std::clamp( finalDist, cfg_.ensembleMinPullbackM, cfg_.ensembleMaxPullbackM );

			const float finalTh = cfg_.ensembleSensorWidthMm / ( 2.0f * finalFocal );
			const float finalTv = finalTh / safeAspect;
			const float halfFrustumH = finalDist * finalTv;
			const float idealAimZ = maxHeadZ - ( 1.0f - headroom ) * halfFrustumH;
			const float maxAllowedAimZ = std::min( maxHeadZ, bottomTargetZ + 0.94f * halfFrustumH );
			const float minAllowedAimZ = maxHeadZ - 0.96f * halfFrustumH;
			const float resolvedAimZ = std::clamp( idealAimZ, std::min( minAllowedAimZ, maxAllowedAimZ ), maxAllowedAimZ );

			const simd_float3 baseTarget = camRight * ( centerR + leadShiftM ) + camBack * centerD +
										   simd_make_float3( 0.0f, 0.0f, resolvedAimZ + aimDz );
			const simd_float3 eye =
				baseTarget + back * finalDist + simd_make_float3( 0.0f, 0.0f, 0.06f );
			return CinemaCameraPose::lookAt( eye, baseTarget, finalFocal, cfg_.ensembleSensorWidthMm, safeAspect,
											 2.8f, 0.0f );
		};

		auto evaluateCandidateCost = [&]( const CinemaCameraPose& cand, FilmGrammarAudit& outAudit,
										  uint32_t& outFramed, float& outHeadroom ) noexcept -> float {
			outAudit = auditComposition( cand, actors );
			outFramed = 0u;
			float topHeadNdc = -2.0f;
			float overflowPenalty = 0.0f;

			for ( size_t i = 0u; i < n; ++i ) {
				const ActorStagePose& a = actors[i];
				simd_float2 hNdc{}, eNdc{};
				float hDepth = 0.0f, eDepth = 0.0f;
				const simd_float3 headPt = simd_make_float3( a.worldPos.x, a.worldPos.y, a.headTopZ );
				const bool hVis = cand.projectWorldToNdc( headPt, hNdc, hDepth );
				const bool eVis = cand.projectWorldToNdc( a.eyePos, eNdc, eDepth );
				if ( hVis && eVis && std::fabs( eNdc.x ) <= 0.96f && hNdc.y <= 0.99f && hNdc.y >= -0.95f ) {
					++outFramed;
				} else {
					overflowPenalty += 50.0f;
				}
				if ( hVis ) {
					topHeadNdc = std::max( topHeadNdc, hNdc.y );
					if ( hNdc.y > 1.0f - 0.02f ) {
						overflowPenalty += 25.0f * ( hNdc.y - 0.98f );
					}
				}
				if ( eVis && std::fabs( eNdc.x ) > 0.92f ) {
					overflowPenalty += 12.0f * ( std::fabs( eNdc.x ) - 0.92f );
				}
			}

			// Enforce locked 180-degree half-plane if requested.
			if ( respectLocked180Side && axisLocked_ && lineActorA != nullptr && lineActorB != nullptr ) {
				simd_float3 cA{}, cB{};
				canonicalLinePair( *lineActorA, *lineActorB, cA, cB );
				const float d = signedLineOfActionDistanceM( cand.positionM, cA, cB );
				if ( d * committedSideSign_ < cfg_.lineOfActionMinMarginM ) {
					overflowPenalty += 100.0f;
				}
			}

			outHeadroom = ( topHeadNdc > -1.5f ) ? ( 1.0f - topHeadNdc ) : 0.0f;
			const float jointPenalty = 30.0f * static_cast<float>( detail::countBits32( outAudit.badJointCropMask ) );
			const float mergerPenalty = 18.0f * static_cast<float>( outAudit.silhouetteMergerCount );
			float headroomErr = 3.0f * std::fabs( outHeadroom - cfg_.ensembleTargetHeadroomNdc );
			if ( outHeadroom < 0.045f ) {
				headroomErr += 40.0f * ( 0.045f - outHeadroom );
			} else if ( outHeadroom > 0.34f ) {
				headroomErr += 40.0f * ( outHeadroom - 0.34f );
			}
			return overflowPenalty + jointPenalty + mergerPenalty + headroomErr;
		};

		CinemaCameraPose bestPose = buildCandidate( nominalFocal, 1.0f, 0.0f, 0.0f );
		FilmGrammarAudit bestAudit{};
		uint32_t bestFramed = 0u;
		float bestHeadroom = 0.0f;
		float bestCost = evaluateCandidateCost( bestPose, bestAudit, bestFramed, bestHeadroom );

		// Deterministic zero-alloc micro-search to clear forbidden joint-crop bands, silhouette mergers & headroom bounds!
		if ( bestAudit.badJointCropMask != 0u || bestAudit.silhouetteMergerCount > 0u || bestFramed < n ||
			 bestHeadroom < 0.045f || bestHeadroom > 0.34f ) {
			static constexpr std::array<float, 7> kDzOffsets = {
				{ -0.22f, -0.13f, -0.06f, 0.0f, 0.06f, 0.13f, 0.22f }
			};
			static constexpr std::array<float, 6> kPullScales = { { 0.90f, 0.96f, 1.00f, 1.08f, 1.18f, 1.32f } };
			static constexpr std::array<float, 5> kYawNudges = { { -0.16f, -0.08f, 0.0f, 0.08f, 0.16f } };

			for ( const float yaw : kYawNudges ) {
				for ( const float ps : kPullScales ) {
					for ( const float dz : kDzOffsets ) {
						const CinemaCameraPose cand = buildCandidate( nominalFocal, ps, dz, yaw );
						FilmGrammarAudit candAudit{};
						uint32_t candFramed = 0u;
						float candHeadroom = 0.0f;
						const float cost =
							evaluateCandidateCost( cand, candAudit, candFramed, candHeadroom ) +
							0.35f * std::fabs( ps - 1.0f ) + 0.5f * std::fabs( yaw ) + 0.4f * std::fabs( dz );
						if ( cost < bestCost ) {
							bestCost = cost;
							bestPose = cand;
							bestAudit = candAudit;
							bestFramed = candFramed;
							bestHeadroom = candHeadroom;
						}
					}
				}
			}
		}

		res.cameraPose = bestPose;
		res.audit = bestAudit;
		res.valid = true;
		res.framedActorCount = bestFramed;
		res.achievedHeadroomNdc = bestHeadroom;
		res.achievedLeadRoomNdc =
			std::fabs( avgGazeRight ) * cfg_.ensembleTargetLeadRoomNdc;
		return res;
	}

	// Nudges an existing camera pose minimally (pitch tilt + pullback/focal tweak) to move frame edges
	// cleanly off forbidden anatomical joint-slice bands (ankles, knees, hips/wrists, neck; 0 allocs!).
	[[nodiscard]] CinemaCameraPose
	nudgePoseOffForbiddenJointCrops( const CinemaCameraPose& initialPose, std::span<const ActorStagePose> actors,
									 FilmGrammarAudit* outAudit = nullptr ) const noexcept {
		FilmGrammarAudit baseAudit = auditComposition( initialPose, actors );
		if ( !enabled_ || actors.empty() || baseAudit.badJointCropMask == 0u ) {
			if ( outAudit != nullptr ) {
				*outAudit = baseAudit;
			}
			return initialPose;
		}
		const size_t n = std::min<size_t>( actors.size(), static_cast<size_t>( maxActors_ ) );
		const simd_float3 fwd = initialPose.forward();
		const simd_float3 aimPt = initialPose.positionM + fwd * std::max( initialPose.focusDistanceM, 1.0f );

		CinemaCameraPose bestPose = initialPose;
		FilmGrammarAudit bestAudit = baseAudit;
		float bestCost = 1e9f;

		static constexpr std::array<float, 9> kTiltDz = {
			{ -0.28f, -0.20f, -0.12f, -0.06f, 0.0f, 0.06f, 0.12f, 0.20f, 0.28f }
		};
		static constexpr std::array<float, 7> kFocalScales = { { 0.82f, 0.88f, 0.94f, 1.00f, 1.06f, 1.12f, 1.18f } };

		for ( const float fs : kFocalScales ) {
			const float candFocal =
				std::clamp( initialPose.focalLengthMm * fs, cfg_.ensembleMinFocalMm, cfg_.ensembleMaxFocalMm );
			for ( const float dz : kTiltDz ) {
				const simd_float3 candTarget = aimPt + simd_make_float3( 0.0f, 0.0f, dz );
				CinemaCameraPose cand =
					CinemaCameraPose::lookAt( initialPose.positionM, candTarget, candFocal,
											  initialPose.sensorWidthMm, initialPose.aspectRatio,
											  initialPose.tStop, initialPose.rollRad );
				const FilmGrammarAudit audit = auditComposition( cand, actors );
				float headPenalty = 0.0f;
				for ( size_t i = 0u; i < n; ++i ) {
					simd_float2 hNdc{};
					float hDepth = 0.0f;
					const simd_float3 headPt =
						simd_make_float3( actors[i].worldPos.x, actors[i].worldPos.y, actors[i].headTopZ );
					if ( !cand.projectWorldToNdc( headPt, hNdc, hDepth ) || hNdc.y > 0.98f ||
						 std::fabs( hNdc.x ) > 0.98f ) {
						headPenalty += 40.0f;
					}
				}
				const float cost = headPenalty +
								   35.0f * static_cast<float>( detail::countBits32( audit.badJointCropMask ) ) +
								   15.0f * static_cast<float>( audit.silhouetteMergerCount ) +
								   1.2f * std::fabs( fs - 1.0f ) + 0.8f * std::fabs( dz );
				if ( cost < bestCost ) {
					bestCost = cost;
					bestPose = cand;
					bestAudit = audit;
				}
			}
		}

		if ( outAudit != nullptr ) {
			*outAudit = bestAudit;
		}
		return bestPose;
	}

private:
	[[nodiscard]] float computeGrammarScore( const FilmGrammarAudit& a ) const noexcept {
		float score = 1.0f;
		if ( a.violates180Line ) {
			score -= cfg_.penalty180Line;
		}
		if ( a.violates30DegJumpCut ) {
			score -= cfg_.penalty30DegJump;
		}
		if ( !a.eyelineOpposedMatch ) {
			score -= cfg_.penaltyEyeline;
		} else if ( a.eyelineMismatchDeg > 0.0f ) {
			const float frac = std::clamp( a.eyelineMismatchDeg / std::max( cfg_.maxEyelineMismatchDeg, 1.0f ),
										   0.0f, 1.0f );
			score -= cfg_.penaltyEyeline * frac;
		}
		score -= cfg_.penaltyJointCrop * static_cast<float>( detail::countBits32( a.badJointCropMask ) );
		score -= cfg_.penaltySilhouetteMerger * static_cast<float>( a.silhouetteMergerCount );
		return std::clamp( score, 0.0f, 1.0f );
	}

	bool enabled_ = true;
	AutonomousDirectorAndMultiCamEditorialConfig::FilmGrammarConfig cfg_{};
	uint32_t maxActors_ = 32u;
	bool axisLocked_ = false;
	float committedSideSign_ = 1.0f;
	bool lastWasNeutralBridge_ = false;
};

// ============================================================================
// SYSTEM 2: Virtual 1st AC Focus Puller & Physical Operator Rig Ergonomics
// ============================================================================

class VirtualFirstAcAndOperatorPhysics {
public:
	VirtualFirstAcAndOperatorPhysics() = default;

	void configure( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) noexcept {
		enabled_ = cfg.enabled;
		focusCfg_ = cfg.focusPuller;
		rigCfg_ = cfg.operatorRig;
		maxActors_ = cfg.limits.maxActors;
		focusState_.anticipationLeadSec = focusCfg_.defaultAnticipationLeadSec;
		focusState_.rackDurationSec = focusCfg_.rackFocusDurationSec;
	}

	void resetFocus( float initialFocusM, uint32_t initialActorId = 0u ) noexcept {
		const float clamped =
			std::clamp( initialFocusM, focusCfg_.minFocusDistanceM, focusCfg_.maxFocusDistanceM );
		focusState_ = FocusPullerState{};
		focusState_.currentFocusM = clamped;
		focusState_.targetFocusM = clamped;
		focusState_.anticipationLeadSec = focusCfg_.defaultAnticipationLeadSec;
		focusState_.rackStartFocusM = clamped;
		focusState_.rackEndFocusM = clamped;
		focusState_.rackDurationSec = focusCfg_.rackFocusDurationSec;
		focusState_.trackedActorId = initialActorId;
	}

	void resetOperatorRig( const CinemaCameraPose& initialPose ) noexcept {
		rigInitialized_ = true;
		rigElapsedSec_ = 0.0f;
		breathPhase_ = 0.0f;
		breathYawPhase_ = 0.0f;
		torsoOffsetM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		torsoVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		sledOffsetM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		sledVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		rotOffsetRad_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		rotOffsetVelRadps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		boomPosM_ = initialPose.positionM;
		boomVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		suspensionOffsetM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		suspensionVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		lastDesiredPosM_ = initialPose.positionM;
		dollyTravelM_ = 0.0f;
	}

	[[nodiscard]] const FocusPullerState& focusState() const noexcept { return focusState_; }

	[[nodiscard]] float effectiveMaxMotorAccelMps2() const noexcept {
		const float torqueLimitAccel =
			( focusCfg_.maxMotorTorqueNm / std::max( focusCfg_.lensRingInertiaKgM2, 1e-5f ) ) *
			focusCfg_.ringGearLinearGain;
		return std::min( focusCfg_.maxMotorAccelMps2, torqueLimitAccel );
	}

	// Triggers an explicit smooth C2 S-curve rack-focus beat to a new depth (metres).
	void triggerRackFocusBeat( float targetFocusM, float customDurationSec = -1.0f,
							   uint32_t targetActorId = 0u ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		const float clamped =
			std::clamp( targetFocusM, focusCfg_.minFocusDistanceM, focusCfg_.maxFocusDistanceM );
		focusState_.rackStartFocusM = focusState_.currentFocusM;
		focusState_.rackEndFocusM = clamped;
		focusState_.targetFocusM = clamped;
		focusState_.rackElapsedSec = 0.0f;
		focusState_.rackDurationSec =
			( customDurationSec > 0.01f ) ? customDurationSec : focusCfg_.rackFocusDurationSec;
		focusState_.rackBeatActive = true;
		focusState_.rackProgress01 = 0.0f;
		if ( targetActorId != 0u ) {
			focusState_.trackedActorId = targetActorId;
		}
	}

	// Advances motorized torque- & velocity-limited follow-focus with anticipation lead & auto rack beats (0 allocs).
	[[nodiscard]] FocusPullerState stepFocusPuller( const CinemaCameraPose& cam,
													std::span<const ActorStagePose> actors, float dtSec,
													float manualOverrideFocusM = -1.0f ) noexcept {
		if ( !enabled_ ) {
			return focusState_;
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.25f );
		if ( dt <= 0.0f ) {
			return focusState_;
		}

		float targetDepthM = focusState_.targetFocusM;
		float radialVelMps = 0.0f;
		uint32_t selectedActorId = focusState_.trackedActorId;
		bool urgentRackTrigger = false;

		if ( manualOverrideFocusM > 0.0f && std::isfinite( manualOverrideFocusM ) ) {
			targetDepthM =
				std::clamp( manualOverrideFocusM, focusCfg_.minFocusDistanceM, focusCfg_.maxFocusDistanceM );
		} else if ( !actors.empty() ) {
			const size_t n = std::min<size_t>( actors.size(), static_cast<size_t>( maxActors_ ) );
			size_t bestIdx = 0u;
			float bestPriority = -1.0f;
			bool foundFrontActor = false;
			bool bestIsThreatOrDialogue = false;
			const simd_float3 fwd = cam.forward();

			for ( size_t i = 0u; i < n; ++i ) {
				const ActorStagePose& a = actors[i];
				const float depth = simd_dot( a.eyePos - cam.positionM, fwd );
				if ( depth <= focusCfg_.minFocusDistanceM * 0.5f ) {
					continue;
				}
				const bool isThreat = a.threatWeight01 >= focusCfg_.rackThreatTriggerWeight;
				const bool isSpeaker = a.speakingWeight01 >= focusCfg_.rackDialogueTriggerWeight;
				float priority = a.speakingWeight01 + 1.15f * a.threatWeight01;
				if ( isThreat ) {
					priority += 4.0f;
				} else if ( isSpeaker ) {
					priority += 2.0f;
				}
				if ( !foundFrontActor || priority > bestPriority ) {
					bestPriority = priority;
					bestIdx = i;
					foundFrontActor = true;
					bestIsThreatOrDialogue = isThreat || isSpeaker;
				}
			}

			if ( foundFrontActor ) {
				const ActorStagePose& chosen = actors[bestIdx];
				const float rawDepth = simd_dot( chosen.eyePos - cam.positionM, fwd );
				radialVelMps = simd_dot( chosen.velocityMps, fwd );
				const float anticipated = rawDepth + radialVelMps * focusState_.anticipationLeadSec;
				targetDepthM = std::clamp( anticipated, focusCfg_.minFocusDistanceM, focusCfg_.maxFocusDistanceM );
				selectedActorId = chosen.actorId;
				urgentRackTrigger = bestIsThreatOrDialogue;
			}
		}

		// Auto-trigger smooth S-curve rack-focus beat on dialogue turn-taking or threat spike!
		if ( urgentRackTrigger && focusState_.trackedActorId != 0u && selectedActorId != focusState_.trackedActorId &&
			 std::fabs( targetDepthM - focusState_.currentFocusM ) >= focusCfg_.rackMinDepthDeltaM ) {
			triggerRackFocusBeat( targetDepthM, focusCfg_.rackFocusDurationSec, selectedActorId );
		} else {
			focusState_.trackedActorId = selectedActorId;
			focusState_.targetFocusM = targetDepthM;
		}

		// Compute instantaneous trajectory reference (S-curve rack beat or predictive tracking).
		const float effAccel = std::max( effectiveMaxMotorAccelMps2(), 0.05f );
		float desiredVelMps = 0.0f;

		if ( focusState_.rackBeatActive ) {
			focusState_.rackEndFocusM = targetDepthM;
			focusState_.targetFocusM = targetDepthM;
			focusState_.rackElapsedSec += dt;
			const float dur = std::max( focusState_.rackDurationSec, 0.02f );
			const float u = std::clamp( focusState_.rackElapsedSec / dur, 0.0f, 1.0f );
			focusState_.rackProgress01 = detail::quinticSmootherstep01( u );
			const float refFocusM = focusState_.rackStartFocusM +
									( focusState_.rackEndFocusM - focusState_.rackStartFocusM ) *
										focusState_.rackProgress01;
			const float sCurveVel = ( focusState_.rackEndFocusM - focusState_.rackStartFocusM ) *
									detail::quinticSmootherstepDeriv01( u ) / dur;
			const float trackErr = refFocusM - focusState_.currentFocusM;
			if ( u >= 0.99f ) {
				const float stopSpeed = std::sqrt( 2.0f * effAccel * std::fabs( trackErr ) );
				const float signErr = ( trackErr >= 0.0f ) ? 1.0f : -1.0f;
				desiredVelMps = signErr * std::min( stopSpeed, std::fabs( trackErr ) / std::max( dt, 1e-3f ) );
			} else {
				desiredVelMps =
					sCurveVel +
					std::clamp( trackErr / std::max( dt, 1e-3f ), -focusCfg_.maxMotorVelocityMps,
								focusCfg_.maxMotorVelocityMps ) *
						0.35f;
			}
			if ( u >= 1.0f && std::fabs( focusState_.rackEndFocusM - focusState_.currentFocusM ) <= 0.025f ) {
				focusState_.rackBeatActive = false;
				focusState_.rackProgress01 = 1.0f;
			}
		} else {
			const float err = focusState_.targetFocusM - focusState_.currentFocusM;
			const float stopSpeed = std::sqrt( 2.0f * effAccel * std::fabs( err ) );
			const float signErr = ( err >= 0.0f ) ? 1.0f : -1.0f;
			const float stepSpeed = std::min( stopSpeed, std::fabs( err ) / std::max( dt, 1e-3f ) );
			desiredVelMps = signErr * stepSpeed + radialVelMps * 0.25f;
		}

		const float clampedVel =
			std::clamp( desiredVelMps, -focusCfg_.maxMotorVelocityMps, focusCfg_.maxMotorVelocityMps );
		const float rawAccel = ( clampedVel - focusState_.motorVelocityMps ) / dt;
		const float clampedAccel = std::clamp( rawAccel, -effAccel, effAccel );

		focusState_.motorAccelMps2 = clampedAccel;
		focusState_.motorVelocityMps = std::clamp( focusState_.motorVelocityMps + clampedAccel * dt,
												   -focusCfg_.maxMotorVelocityMps, focusCfg_.maxMotorVelocityMps );
		focusState_.currentFocusM =
			std::clamp( focusState_.currentFocusM + focusState_.motorVelocityMps * dt,
						focusCfg_.minFocusDistanceM, focusCfg_.maxFocusDistanceM );

		return focusState_;
	}

	// Physical 7-rig operator ergonomics simulator (0 heap allocations!).
	[[nodiscard]] CinemaCameraPose stepOperatorRig( OperatorRigKind rigKind, const CinemaCameraPose& desiredPose,
													const OperatorRigInput& input, float dtSec,
													OperatorRigTelemetry* outTelemetry = nullptr ) noexcept {
		if ( !enabled_ ) {
			if ( outTelemetry != nullptr ) {
				*outTelemetry = OperatorRigTelemetry{};
				outTelemetry->rigKind = rigKind;
			}
			return desiredPose;
		}
		if ( !rigInitialized_ ) {
			resetOperatorRig( desiredPose );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.25f );
		rigElapsedSec_ += dt;

		CinemaCameraPose out = desiredPose;
		OperatorRigTelemetry telem{};
		telem.rigKind = rigKind;

		const simd_float3 rDir = desiredPose.right();
		const simd_float3 uDir = desiredPose.up();
		const simd_float3 fDir = desiredPose.forward();

		if ( dt <= 0.0f || rigKind == kRigLockedTripod ) {
			lastDesiredPosM_ = desiredPose.positionM;
			if ( outTelemetry != nullptr ) {
				*outTelemetry = telem;
			}
			return out;
		}

		switch ( rigKind ) {
			case kRigLockedTripod:
				break;

			case kRigHandheldShoulder: {
				// Footstep base excitation directly into operator shoulder spring-mass system.
				if ( std::fabs( input.footstepImpulse ) > 1e-6f ) {
					torsoVelMps_.z -= input.footstepImpulse * rigCfg_.handheldFootstepImpulseGain;
					torsoVelMps_.x += input.footstepImpulse * 0.22f * rigCfg_.handheldFootstepImpulseGain;
					rotOffsetVelRadps_.z += input.footstepImpulse * 0.09f * rigCfg_.handheldFootstepImpulseGain;
					rotOffsetVelRadps_.x -= input.footstepImpulse * 0.07f * rigCfg_.handheldFootstepImpulseGain;
				}
				detail::stepDampedOscillator3( torsoOffsetM_, torsoVelMps_, simd_make_float3( 0.0f, 0.0f, 0.0f ),
											   rigCfg_.handheldPosOmega, rigCfg_.handheldPosDamping, dt );
				detail::stepDampedOscillator3( rotOffsetRad_, rotOffsetVelRadps_,
											   simd_make_float3( 0.0f, 0.0f, 0.0f ), rigCfg_.handheldPosOmega * 0.85f,
											   rigCfg_.handheldPosDamping, dt );

				const float stress = std::clamp( input.breathStress01, 0.0f, 1.0f );
				const float breathFreq = std::max( 0.0f, rigCfg_.handheldBreathFreqHz * ( 1.0f + 0.85f * stress ) );
				breathPhase_ = std::fmod( breathPhase_ + kCinemaTwoPi * breathFreq * dt, kCinemaTwoPi );
				breathYawPhase_ =
					std::fmod( breathYawPhase_ + kCinemaTwoPi * ( breathFreq * 0.63f ) * dt, kCinemaTwoPi );
				const float breathHeave =
					std::sin( breathPhase_ ) * rigCfg_.handheldBreathHeaveM * ( 1.0f + 0.5f * stress );
				const float breathPitch =
					std::sin( breathPhase_ ) * rigCfg_.handheldBreathPitchRad * ( 1.0f + 0.6f * stress );
				const float breathYaw = std::cos( breathYawPhase_ ) * ( rigCfg_.handheldBreathPitchRad * 0.45f );

				const simd_float3 localOff =
					rDir * torsoOffsetM_.x + fDir * torsoOffsetM_.y + uDir * ( torsoOffsetM_.z + breathHeave );
				const float pitchOff = rotOffsetRad_.x + breathPitch;
				const float yawOff = rotOffsetRad_.y + breathYaw;
				const float rollOff = rotOffsetRad_.z;

				out.positionM += localOff;
				const simd_quatf deltaQ =
					detail::quatFromRotationVector( rDir * pitchOff + uDir * yawOff - fDir * rollOff );
				out.rotation = detail::safeNormalizeQuat( simd_mul( deltaQ, out.rotation ) );
				out.rollRad += rollOff;

				telem.positionalOffsetM = localOff;
				telem.verticalDisplacementM = torsoOffsetM_.z + breathHeave;
				telem.pitchOffsetRad = pitchOff;
				telem.rollOffsetRad = rollOff;
				break;
			}

			case kRigSteadicamIsoElastic: {
				// Base-excited iso-elastic arm vibration isolation:
				// Torso receives the exact same footstep shock, while the low-pass iso-elastic spring
				// arm + gimbal isolates the camera sled from high-frequency operator impulses!
				if ( std::fabs( input.footstepImpulse ) > 1e-6f ) {
					torsoVelMps_.z -= input.footstepImpulse * rigCfg_.handheldFootstepImpulseGain;
					torsoVelMps_.x += input.footstepImpulse * 0.22f * rigCfg_.handheldFootstepImpulseGain;
				}
				detail::stepDampedOscillator3( torsoOffsetM_, torsoVelMps_, simd_make_float3( 0.0f, 0.0f, 0.0f ),
											   rigCfg_.handheldPosOmega, rigCfg_.handheldPosDamping, dt );

				const simd_float3 attenuatedTarget = torsoOffsetM_ * rigCfg_.steadicamFootstepAttenuation;
				detail::stepDampedOscillator3( sledOffsetM_, sledVelMps_, attenuatedTarget, rigCfg_.steadicamIsoOmega,
											   rigCfg_.steadicamIsoDamping, dt );

				const simd_float3 rotTarget = simd_make_float3(
					-torsoOffsetM_.z * 0.12f * rigCfg_.steadicamFootstepAttenuation, 0.0f,
					torsoOffsetM_.x * 0.18f * rigCfg_.steadicamFootstepAttenuation );
				detail::stepDampedOscillator3( rotOffsetRad_, rotOffsetVelRadps_, rotTarget,
											   rigCfg_.steadicamIsoOmega, rigCfg_.steadicamIsoDamping, dt );

				const simd_float3 localOff =
					rDir * sledOffsetM_.x + fDir * sledOffsetM_.y + uDir * sledOffsetM_.z;
				out.positionM += localOff;
				const simd_quatf deltaQ =
					detail::quatFromRotationVector( rDir * rotOffsetRad_.x + uDir * rotOffsetRad_.y - fDir * rotOffsetRad_.z );
				out.rotation = detail::safeNormalizeQuat( simd_mul( deltaQ, out.rotation ) );
				out.rollRad += rotOffsetRad_.z;

				telem.positionalOffsetM = localOff;
				telem.verticalDisplacementM = sledOffsetM_.z;
				telem.pitchOffsetRad = rotOffsetRad_.x;
				telem.rollOffsetRad = rotOffsetRad_.z;
				break;
			}

			case kRigThreeAxisGimbal: {
				// Active brushless 3-axis rotational stabilization with residual vertical walking Z-bob.
				if ( std::fabs( input.footstepImpulse ) > 1e-6f ) {
					torsoVelMps_.z -= input.footstepImpulse * rigCfg_.gimbalWalkBobGain;
					rotOffsetVelRadps_.z += input.footstepImpulse * 0.008f;
				}
				detail::stepDampedOscillator3( torsoOffsetM_, torsoVelMps_, simd_make_float3( 0.0f, 0.0f, 0.0f ),
											   rigCfg_.handheldPosOmega * 0.7f, 0.65f, dt );
				detail::stepDampedOscillator3( rotOffsetRad_, rotOffsetVelRadps_,
											   simd_make_float3( 0.0f, 0.0f, 0.0f ), rigCfg_.gimbalRotOmega,
											   rigCfg_.gimbalRotDamping, dt );

				const simd_float3 localOff = uDir * torsoOffsetM_.z;
				out.positionM += localOff;
				const simd_quatf deltaQ =
					detail::quatFromRotationVector( rDir * rotOffsetRad_.x - fDir * rotOffsetRad_.z );
				out.rotation = detail::safeNormalizeQuat( simd_mul( deltaQ, out.rotation ) );
				out.rollRad += rotOffsetRad_.z;

				telem.positionalOffsetM = localOff;
				telem.verticalDisplacementM = torsoOffsetM_.z;
				telem.rollOffsetRad = rotOffsetRad_.z;
				break;
			}

			case kRigDollyOnRails: {
				// High lateral stiffness keeping rig locked to rail + subtle rail-joint chatter.
				const float stepDist = std::max( simd_length( desiredPose.positionM - lastDesiredPosM_ ),
												 std::fabs( input.operatorSpeedMps ) * dt );
				dollyTravelM_ += stepDist;
				const float chatter =
					std::sin( dollyTravelM_ * 22.0f ) * rigCfg_.dollyRailChatterAmpM *
					std::clamp( input.operatorSpeedMps / 2.0f, 0.0f, 1.5f );
				const float lateralRestoreOmega = std::sqrt( std::max( rigCfg_.dollyRailLateralStiffness, 1.0f ) );
				detail::stepDampedOscillator3( sledOffsetM_, sledVelMps_, simd_make_float3( 0.0f, 0.0f, chatter ),
											   lateralRestoreOmega, 0.95f, dt );
				const simd_float3 localOff = uDir * sledOffsetM_.z;
				out.positionM += localOff;

				telem.positionalOffsetM = localOff;
				telem.verticalDisplacementM = sledOffsetM_.z;
				break;
			}

			case kRigTechnocrane: {
				// Heavy telescoping boom arm inertia introduces smooth arc lag on rapid accelerations.
				const float boomOmega = 1.0f / std::max( rigCfg_.technocraneBoomInertiaSec, 0.02f );
				detail::stepDampedOscillator3( boomPosM_, boomVelMps_, desiredPose.positionM, boomOmega,
											   rigCfg_.technocraneBoomDamping, dt );
				const simd_float3 lagOff = boomPosM_ - desiredPose.positionM;
				out.positionM = boomPosM_;

				telem.positionalOffsetM = lagOff;
				telem.verticalDisplacementM = lagOff.z;
				break;
			}

			case kRigRussianArmVehicle: {
				// High-speed pursuit vehicle suspension spring-damper + inertial acceleration squat/lag.
				const float rough = std::clamp( input.groundRoughness01, 0.0f, 1.0f );
				const float roadBump =
					rough * 0.035f *
					( std::sin( rigElapsedSec_ * 17.0f ) + 0.5f * std::sin( rigElapsedSec_ * 31.0f ) );
				simd_float3 targetLag = -input.carrierAccelMps2 * 0.035f;
				const float lagLen = simd_length( targetLag );
				if ( lagLen > rigCfg_.russianArmMaxAccelLagM && lagLen > 1e-5f ) {
					targetLag *= ( rigCfg_.russianArmMaxAccelLagM / lagLen );
				}
				targetLag.z += roadBump - input.footstepImpulse * 0.04f;

				detail::stepDampedOscillator3( suspensionOffsetM_, suspensionVelMps_, targetLag,
											   rigCfg_.russianArmSuspensionOmega,
											   rigCfg_.russianArmSuspensionDamping, dt );
				out.positionM += suspensionOffsetM_;

				telem.positionalOffsetM = suspensionOffsetM_;
				telem.verticalDisplacementM = suspensionOffsetM_.z;
				telem.suspensionCompressionM = std::fabs( suspensionOffsetM_.z );
				break;
			}
		}

		lastDesiredPosM_ = desiredPose.positionM;
		if ( outTelemetry != nullptr ) {
			*outTelemetry = telem;
		}
		return out;
	}

private:
	bool enabled_ = true;
	AutonomousDirectorAndMultiCamEditorialConfig::FocusPullerConfig focusCfg_{};
	AutonomousDirectorAndMultiCamEditorialConfig::OperatorRigConfig rigCfg_{};
	uint32_t maxActors_ = 32u;
	FocusPullerState focusState_{};

	bool rigInitialized_ = false;
	float rigElapsedSec_ = 0.0f;
	float breathPhase_ = 0.0f;
	float breathYawPhase_ = 0.0f;
	simd_float3 torsoOffsetM_{ 0.0f, 0.0f, 0.0f };
	simd_float3 torsoVelMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 sledOffsetM_{ 0.0f, 0.0f, 0.0f };
	simd_float3 sledVelMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 rotOffsetRad_{ 0.0f, 0.0f, 0.0f };
	simd_float3 rotOffsetVelRadps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 boomPosM_{ 0.0f, 0.0f, 0.0f };
	simd_float3 boomVelMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 suspensionOffsetM_{ 0.0f, 0.0f, 0.0f };
	simd_float3 suspensionVelMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 lastDesiredPosM_{ 0.0f, 0.0f, 0.0f };
	float dollyTravelM_ = 0.0f;
};

// ============================================================================
// SYSTEM 3: Live Multi-Cam Production Switcher
//   - A/B/C/D+ live camera rigs
//   - Manual / Beat-Locked / Match-on-Action / AI Grammar Director
//   - J-Cut (audio lead) & L-Cut (audio trail) split triggers
//   - Whip-Pan & Foreground-Wipe Hidden-Cut "Oner" synthesizers
//   - Zero-pop C2 Hermite Gameplay <-> Cinematic handoffs
// ============================================================================

struct LiveCameraRigSlot {
	uint32_t rigId = 0u;
	std::array<char, 32> label{};
	CinemaCameraPose pose{};
	simd_float3 linearVelMps{ 0.0f, 0.0f, 0.0f };
	simd_float3 angularVelRadps{ 0.0f, 0.0f, 0.0f };
	OperatorRigKind rigKind = kRigLockedTripod;
	uint32_t primarySubjectId = 0u;
	bool isNeutralCutaway = false;
	bool active = false;
};
static_assert( std::is_trivially_copyable_v<LiveCameraRigSlot>,
			   "LiveCameraRigSlot must be trivially copyable" );

struct SwitcherStepInput {
	float dtSec = 1.0f / 60.0f;
	float actionVelocityMps = 0.0f;		  // Subject peak swing/action velocity for Match-on-Action
	float beatIntervalSec = 0.5f;		  // Tempo beat spacing when in kSwitcherBeatLocked
	bool hasBeatPulse = false;			  // Optional explicit external beat trigger
	bool hasGameplayTargetPose = false;	  // Optional live gameplay return pose during handoff
	CinemaCameraPose gameplayTargetPose{};
	simd_float3 gameplayTargetVelMps{ 0.0f, 0.0f, 0.0f };
	simd_float3 gameplayTargetAngVelRadps{ 0.0f, 0.0f, 0.0f };
};

struct SwitcherFrameOutput {
	CinemaCameraPose outputPose{};
	simd_float3 outputLinearVelMps{ 0.0f, 0.0f, 0.0f };
	simd_float3 outputAngularVelRadps{ 0.0f, 0.0f, 0.0f };
	uint32_t activeVideoRigId = 0u;
	uint32_t activeAudioRigId = 0u;
	MultiCamCutKind activeCutKind = kCutHard;
	bool videoCutTriggeredThisFrame = false;
	bool audioCutTriggeredThisFrame = false;
	bool hiddenSpliceOccurred = false;
	bool handoffActive = false;
	float handoffProgress01 = 1.0f;
	float motionBlurMask01 = 0.0f;
	float foregroundWipeProgress01 = 0.0f;
	float audioLeadRemainingSec = 0.0f;
	float audioTrailRemainingSec = 0.0f;
	FilmGrammarAudit lastDecisionAudit{};
};
static_assert( std::is_trivially_copyable_v<SwitcherFrameOutput>,
			   "SwitcherFrameOutput must be trivially copyable" );

class LiveMultiCamProductionSwitcher {
public:
	LiveMultiCamProductionSwitcher() = default;

	void initialize( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
		enabled_ = cfg.enabled;
		cfg_ = cfg.switcher;
		maxRigs_ = cfg.limits.maxCameraRigs;
		resetState();
		if ( !enabled_ ) {
			return; // Zero-cost disabled path: 0 heap allocations!
		}
		rigs_.clear();
		rigs_.reserve( maxRigs_ );
	}

	void resetState() noexcept {
		clockSec_ = 0.0;
		shotHoldSec_ = 0.0f;
		activeVideoRigId_ = 0u;
		activeAudioRigId_ = 0u;
		controlMode_ = kSwitcherManual;
		pendingVideoCut_ = false;
		pendingVideoRigId_ = 0u;
		pendingVideoCutTimeSec_ = 0.0;
		pendingVideoCutKind_ = kCutHard;
		pendingAudioCut_ = false;
		pendingAudioRigId_ = 0u;
		pendingAudioCutTimeSec_ = 0.0;
		pendingAudioCutKind_ = kCutHard;
		beatQueuedCut_ = false;
		beatQueuedRigId_ = 0u;
		beatQueuedKind_ = kCutHard;
		matchArmed_ = false;
		matchTargetRigId_ = 0u;
		matchPeakVel_ = 0.0f;
		matchRising_ = false;
		whipActive_ = false;
		whipSpliced_ = false;
		whipElapsedSec_ = 0.0f;
		whipTrackedToQuat_ = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		wipeActive_ = false;
		wipeSpliced_ = false;
		wipeElapsedSec_ = 0.0f;
		handoffActive_ = false;
		handoffToGameplay_ = false;
		handoffElapsedSec_ = 0.0f;
		handoffDurationSec_ = cfg_.gameplayHandoffDurationSec;
		lastOutput_ = SwitcherFrameOutput{};
	}

	void setControlMode( SwitcherControlMode mode ) noexcept { controlMode_ = mode; }
	[[nodiscard]] SwitcherControlMode controlMode() const noexcept { return controlMode_; }
	[[nodiscard]] double clockSec() const noexcept { return clockSec_; }
	[[nodiscard]] uint32_t activeVideoRigId() const noexcept { return activeVideoRigId_; }
	[[nodiscard]] uint32_t activeAudioRigId() const noexcept { return activeAudioRigId_; }

	// Registers or updates a live camera rig slot (0 allocs once pre-reserved up to maxCameraRigs).
	[[nodiscard]] bool registerOrUpdateRig( uint32_t rigId, std::string_view label, const CinemaCameraPose& pose,
											OperatorRigKind rigKind = kRigLockedTripod,
											uint32_t primarySubjectId = 0u, bool isNeutralCutaway = false,
											simd_float3 linearVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f ),
											simd_float3 angularVelRadps = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) {
		if ( !enabled_ ) {
			return false;
		}
		for ( LiveCameraRigSlot& slot : rigs_ ) {
			if ( slot.rigId == rigId ) {
				detail::copyFixedLabel( slot.label, label );
				slot.pose = pose;
				slot.linearVelMps = linearVelMps;
				slot.angularVelRadps = angularVelRadps;
				slot.rigKind = rigKind;
				slot.primarySubjectId = primarySubjectId;
				slot.isNeutralCutaway = isNeutralCutaway;
				slot.active = true;
				return true;
			}
		}
		if ( rigs_.size() >= static_cast<size_t>( maxRigs_ ) ) {
			return false;
		}
		LiveCameraRigSlot slot{};
		slot.rigId = rigId;
		detail::copyFixedLabel( slot.label, label );
		slot.pose = pose;
		slot.linearVelMps = linearVelMps;
		slot.angularVelRadps = angularVelRadps;
		slot.rigKind = rigKind;
		slot.primarySubjectId = primarySubjectId;
		slot.isNeutralCutaway = isNeutralCutaway;
		slot.active = true;
		if ( rigs_.empty() ) {
			activeVideoRigId_ = rigId;
			activeAudioRigId_ = rigId;
		}
		rigs_.push_back( slot );
		return true;
	}

	// Zero-alloc live kinematic update for an existing camera rig.
	[[nodiscard]] bool updateRigPose( uint32_t rigId, const CinemaCameraPose& pose,
									  simd_float3 linearVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f ),
									  simd_float3 angularVelRadps = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) noexcept {
		if ( !enabled_ ) {
			return false;
		}
		if ( LiveCameraRigSlot* slot = findRigMutable( rigId ) ) {
			slot->pose = pose;
			slot->linearVelMps = linearVelMps;
			slot->angularVelRadps = angularVelRadps;
			return true;
		}
		return false;
	}

	void setInitialActiveRig( uint32_t rigId ) noexcept {
		if ( findRig( rigId ) != nullptr ) {
			activeVideoRigId_ = rigId;
			activeAudioRigId_ = rigId;
			shotHoldSec_ = 0.0f;
		}
	}

	// Schedules a J-Cut: audio switches at (videoCutTimeSec - leadSec), video switches at videoCutTimeSec.
	[[nodiscard]] bool scheduleJCut( uint32_t targetRigId, double videoCutTimeSec,
									 float customLeadSec = -1.0f ) noexcept {
		if ( !enabled_ || findRig( targetRigId ) == nullptr ) {
			return false;
		}
		const float lead = ( customLeadSec > 0.0f ) ? customLeadSec : cfg_.defaultJCutLeadSec;
		const double audioTime = std::max( clockSec_, videoCutTimeSec - static_cast<double>( lead ) );
		pendingAudioCut_ = true;
		pendingAudioRigId_ = targetRigId;
		pendingAudioCutTimeSec_ = audioTime;
		pendingAudioCutKind_ = kCutJCutAudioLead;

		pendingVideoCut_ = true;
		pendingVideoRigId_ = targetRigId;
		pendingVideoCutTimeSec_ = std::max( audioTime, videoCutTimeSec );
		pendingVideoCutKind_ = kCutJCutAudioLead;
		return true;
	}

	// Triggers a cut request of any MultiCamCutKind (0 heap allocations!).
	[[nodiscard]] bool requestCut( uint32_t targetRigId, MultiCamCutKind kind,
								   float customDurationOrOffsetSec = -1.0f ) noexcept {
		if ( !enabled_ || findRig( targetRigId ) == nullptr ) {
			return false;
		}
		if ( controlMode_ == kSwitcherBeatLocked && kind == kCutHard ) {
			beatQueuedCut_ = true;
			beatQueuedRigId_ = targetRigId;
			beatQueuedKind_ = kind;
			return true;
		}

		switch ( kind ) {
			case kCutHard: {
				pendingVideoCut_ = true;
				pendingVideoRigId_ = targetRigId;
				pendingVideoCutTimeSec_ = clockSec_;
				pendingVideoCutKind_ = kCutHard;
				pendingAudioCut_ = true;
				pendingAudioRigId_ = targetRigId;
				pendingAudioCutTimeSec_ = clockSec_;
				pendingAudioCutKind_ = kCutHard;
				return true;
			}
			case kCutJCutAudioLead: {
				const float lead =
					( customDurationOrOffsetSec > 0.0f ) ? customDurationOrOffsetSec : cfg_.defaultJCutLeadSec;
				return scheduleJCut( targetRigId, clockSec_ + static_cast<double>( lead ), lead );
			}
			case kCutLCutAudioTrail: {
				const float trail =
					( customDurationOrOffsetSec > 0.0f ) ? customDurationOrOffsetSec : cfg_.defaultLCutTrailSec;
				pendingVideoCut_ = true;
				pendingVideoRigId_ = targetRigId;
				pendingVideoCutTimeSec_ = clockSec_;
				pendingVideoCutKind_ = kCutLCutAudioTrail;

				pendingAudioCut_ = true;
				pendingAudioRigId_ = targetRigId;
				pendingAudioCutTimeSec_ = clockSec_ + static_cast<double>( trail );
				pendingAudioCutKind_ = kCutLCutAudioTrail;
				return true;
			}
			case kCutMatchOnAction: {
				matchArmed_ = true;
				matchTargetRigId_ = targetRigId;
				matchPeakVel_ = 0.0f;
				matchRising_ = false;
				return true;
			}
			case kCutWhipPanOner: {
				const LiveCameraRigSlot* fromSlot = findRig( activeVideoRigId_ );
				const LiveCameraRigSlot* toSlot = findRig( targetRigId );
				if ( fromSlot == nullptr || toSlot == nullptr ) {
					return false;
				}
				whipActive_ = true;
				whipSpliced_ = false;
				whipToRigId_ = targetRigId;
				whipElapsedSec_ = 0.0f;
				whipDurationSec_ = ( customDurationOrOffsetSec > 0.02f ) ? customDurationOrOffsetSec
																		 : cfg_.whipPanDurationSec;
				whipFromPose_ = fromSlot->pose;
				whipFromPose_.rotation = detail::safeNormalizeQuat( whipFromPose_.rotation );
				whipToPose_ = toSlot->pose;
				whipToPose_.rotation = detail::safeNormalizeQuat( whipToPose_.rotation );
				whipTrackedToQuat_ = detail::alignQuatHemisphere( whipFromPose_.rotation, whipToPose_.rotation );

				const simd_float3 rotVec =
					detail::rotationVectorBetween( whipFromPose_.rotation, whipTrackedToQuat_ );
				const float angleRad = simd_length( rotVec );
				if ( angleRad > 1e-4f ) {
					whipPanAxis_ = rotVec / angleRad;
					whipDeltaAngleRad_ = angleRad;
				} else {
					whipPanAxis_ = simd_make_float3( 0.0f, 0.0f, 1.0f );
					whipDeltaAngleRad_ = 0.0f;
				}
				const float naturalPeak = ( 2.0f * whipDeltaAngleRad_ ) / std::max( whipDurationSec_, 0.02f );
				whipExactSingleArc_ = ( naturalPeak >= cfg_.whipPanMinAngVelRadps );
				whipPeakAngVelRadps_ = std::max( naturalPeak, cfg_.whipPanMinAngVelRadps );
				return true;
			}
			case kCutForegroundWipeOner: {
				wipeActive_ = true;
				wipeSpliced_ = false;
				wipeToRigId_ = targetRigId;
				wipeElapsedSec_ = 0.0f;
				wipeDurationSec_ = ( customDurationOrOffsetSec > 0.02f ) ? customDurationOrOffsetSec
																		 : cfg_.foregroundWipeDurationSec;
				return true;
			}
			case kCutGameplayHandoff: {
				const LiveCameraRigSlot* fromSlot = findRig( activeVideoRigId_ );
				if ( fromSlot == nullptr ) {
					return false;
				}
				return beginGameplayToCinematicHandoff( fromSlot->pose, fromSlot->linearVelMps,
														fromSlot->angularVelRadps, targetRigId,
														customDurationOrOffsetSec );
			}
		}
		return false;
	}

	// Starts a zero-pop C2 continuous Gameplay -> Cinematic handoff into targetRigId (0 allocs!).
	[[nodiscard]] bool beginGameplayToCinematicHandoff( const CinemaCameraPose& gameplayPose,
														simd_float3 gameplayLinearVelMps,
														simd_float3 gameplayAngularVelRadps,
														uint32_t targetRigId,
														float customDurationSec = -1.0f ) noexcept {
		if ( !enabled_ || findRig( targetRigId ) == nullptr ) {
			return false;
		}
		handoffActive_ = true;
		handoffToGameplay_ = false;
		handoffTargetRigId_ = targetRigId;
		handoffStartPose_ = gameplayPose;
		handoffStartLinearVelMps_ = gameplayLinearVelMps;
		handoffStartAngularVelRadps_ = gameplayAngularVelRadps;
		handoffElapsedSec_ = 0.0f;
		handoffDurationSec_ =
			( customDurationSec > 0.02f ) ? customDurationSec : cfg_.gameplayHandoffDurationSec;
		activeVideoRigId_ = targetRigId;
		activeAudioRigId_ = targetRigId;
		return true;
	}

	// Starts a zero-pop C2 continuous Cinematic -> Gameplay return handoff (0 allocs!).
	[[nodiscard]] bool beginCinematicToGameplayHandoff( float customDurationSec = -1.0f ) noexcept {
		if ( !enabled_ ) {
			return false;
		}
		const LiveCameraRigSlot* curSlot = findRig( activeVideoRigId_ );
		handoffActive_ = true;
		handoffToGameplay_ = true;
		handoffStartPose_ = ( curSlot != nullptr ) ? curSlot->pose : lastOutput_.outputPose;
		handoffStartLinearVelMps_ =
			( curSlot != nullptr ) ? curSlot->linearVelMps : lastOutput_.outputLinearVelMps;
		handoffStartAngularVelRadps_ =
			( curSlot != nullptr ) ? curSlot->angularVelRadps : lastOutput_.outputAngularVelRadps;
		handoffElapsedSec_ = 0.0f;
		handoffDurationSec_ =
			( customDurationSec > 0.02f ) ? customDurationSec : cfg_.gameplayHandoffDurationSec;
		return true;
	}

	// Advances the live multi-cam production switcher by one frame (strictly 0 heap allocations!).
	[[nodiscard]] SwitcherFrameOutput step( const SwitcherStepInput& in,
											const FilmGrammarAndEnsembleDpSolver* grammarSolver = nullptr,
											std::span<const ActorStagePose> actors = {} ) noexcept {
		SwitcherFrameOutput out{};
		if ( !enabled_ ) {
			return out;
		}
		const float dt = std::clamp( std::isfinite( in.dtSec ) ? in.dtSec : 0.0f, 0.0f, 0.25f );
		const double prevClock = clockSec_;
		clockSec_ += static_cast<double>( dt );
		shotHoldSec_ += dt;

		// 1. Beat-locked queued cut check
		if ( beatQueuedCut_ ) {
			bool onBeat = in.hasBeatPulse;
			if ( !onBeat && in.beatIntervalSec > 1e-3f ) {
				const double b = static_cast<double>( in.beatIntervalSec );
				const double nextBeat = std::ceil( prevClock / b ) * b;
				if ( clockSec_ + static_cast<double>( cfg_.beatLockToleranceSec ) >= nextBeat ) {
					onBeat = true;
				}
			}
			if ( onBeat ) {
				activeVideoRigId_ = beatQueuedRigId_;
				activeAudioRigId_ = beatQueuedRigId_;
				out.videoCutTriggeredThisFrame = true;
				out.audioCutTriggeredThisFrame = true;
				out.activeCutKind = beatQueuedKind_;
				shotHoldSec_ = 0.0f;
				beatQueuedCut_ = false;
			}
		}

		// 2. Match-on-Action peak-velocity cut window detector
		if ( matchArmed_ ) {
			const float v = std::isfinite( in.actionVelocityMps ) ? in.actionVelocityMps : 0.0f;
			if ( v >= cfg_.matchActionMinPeakVelocity ) {
				if ( v > matchPeakVel_ ) {
					matchPeakVel_ = v;
					matchRising_ = true;
				} else if ( matchRising_ && v <= matchPeakVel_ * cfg_.matchActionDropConfirmRatio ) {
					activeVideoRigId_ = matchTargetRigId_;
					activeAudioRigId_ = matchTargetRigId_;
					out.videoCutTriggeredThisFrame = true;
					out.audioCutTriggeredThisFrame = true;
					out.activeCutKind = kCutMatchOnAction;
					shotHoldSec_ = 0.0f;
					matchArmed_ = false;
					matchRising_ = false;
				}
			} else if ( matchRising_ ) {
				// Velocity spiked above threshold and immediately fell below it: peak was crossed!
				activeVideoRigId_ = matchTargetRigId_;
				activeAudioRigId_ = matchTargetRigId_;
				out.videoCutTriggeredThisFrame = true;
				out.audioCutTriggeredThisFrame = true;
				out.activeCutKind = kCutMatchOnAction;
				shotHoldSec_ = 0.0f;
				matchArmed_ = false;
				matchRising_ = false;
			}
		}

		// 3. Scheduled J-Cut / L-Cut / Hard-Cut exact audio & video split triggers
		if ( pendingAudioCut_ && clockSec_ + 1e-7 >= pendingAudioCutTimeSec_ ) {
			activeAudioRigId_ = pendingAudioRigId_;
			out.audioCutTriggeredThisFrame = true;
			out.activeCutKind = pendingAudioCutKind_;
			pendingAudioCut_ = false;
		}
		if ( pendingVideoCut_ && clockSec_ + 1e-7 >= pendingVideoCutTimeSec_ ) {
			activeVideoRigId_ = pendingVideoRigId_;
			out.videoCutTriggeredThisFrame = true;
			out.activeCutKind = pendingVideoCutKind_;
			shotHoldSec_ = 0.0f;
			pendingVideoCut_ = false;
		}

		// 4. AI Grammar-Scored Autonomous Director (only when idle from manual transitions)
		if ( controlMode_ == kSwitcherAiGrammarDirector && grammarSolver != nullptr && actors.size() >= 2u &&
			 shotHoldSec_ >= cfg_.minShotHoldSec && !whipActive_ && !wipeActive_ && !handoffActive_ &&
			 !pendingVideoCut_ ) {
			const LiveCameraRigSlot* curSlot = findRig( activeVideoRigId_ );
			if ( curSlot != nullptr ) {
				// Find active speaker & listener among actors.
				size_t speakerIdx = 0u;
				size_t listenerIdx = 1u;
				float bestSpeak = -1.0f;
				for ( size_t i = 0u; i < actors.size(); ++i ) {
					const float w = actors[i].speakingWeight01 + 1.2f * actors[i].threatWeight01;
					if ( w > bestSpeak ) {
						bestSpeak = w;
						speakerIdx = i;
					}
				}
				listenerIdx = ( speakerIdx == 0u ) ? 1u : 0u;

				const ActorStagePose& speaker = actors[speakerIdx];
				const ActorStagePose& listener = actors[listenerIdx];

				// If current rig does not frame the active speaker, evaluate all grammar-legal candidates.
				if ( curSlot->primarySubjectId != speaker.actorId ) {
					uint32_t bestRigId = activeVideoRigId_;
					float bestScore = -1.0f;
					FilmGrammarAudit bestAudit{};

					for ( const LiveCameraRigSlot& cand : rigs_ ) {
						if ( !cand.active || cand.rigId == activeVideoRigId_ ) {
							continue;
						}
						CutBridgeContext ctx{};
						ctx.isNeutralCutaway = cand.isNeutralCutaway;
						ctx.samePrimarySubject =
							( curSlot->primarySubjectId != 0u && curSlot->primarySubjectId == cand.primarySubjectId );
						const FilmGrammarAudit audit =
							grammarSolver->auditCut( curSlot->pose, cand.pose, listener, speaker, actors, ctx );
						if ( audit.violates180Line || audit.violates30DegJumpCut ) {
							continue;
						}
						float score = audit.grammarScore01;
						if ( cand.primarySubjectId == speaker.actorId ) {
							score += 0.35f;
						}
						if ( audit.grammarScore01 >= cfg_.aiGrammarMinAcceptScore && score > bestScore ) {
							bestScore = score;
							bestRigId = cand.rigId;
							bestAudit = audit;
						}
					}

					if ( bestRigId != activeVideoRigId_ ) {
						activeVideoRigId_ = bestRigId;
						activeAudioRigId_ = bestRigId;
						out.videoCutTriggeredThisFrame = true;
						out.audioCutTriggeredThisFrame = true;
						out.activeCutKind = kCutHard;
						out.lastDecisionAudit = bestAudit;
						shotHoldSec_ = 0.0f;
					}
				}
			}
		}

		// 5. Evaluate active visual pose: Whip-Pan Oner, Foreground-Wipe Oner, C2 Handoff, or Live Rig
		const LiveCameraRigSlot* activeSlot = findRig( activeVideoRigId_ );
		CinemaCameraPose evalPose = ( activeSlot != nullptr ) ? activeSlot->pose : CinemaCameraPose{};
		simd_float3 evalLinVel =
			( activeSlot != nullptr ) ? activeSlot->linearVelMps : simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 evalAngVel =
			( activeSlot != nullptr ) ? activeSlot->angularVelRadps : simd_make_float3( 0.0f, 0.0f, 0.0f );

		if ( whipActive_ ) {
			whipElapsedSec_ += dt;
			const float dur = std::max( whipDurationSec_, 0.02f );
			const float u = std::clamp( whipElapsedSec_ / dur, 0.0f, 1.0f );
			const float sinPiU = std::sin( kCinemaPi * u );
			const float bell = sinPiU * sinPiU; // C^inf bell peaking at 1.0 at u = 0.5
			const float sNorm =
				( u >= 1.0f ) ? 1.0f : ( u - std::sin( kCinemaTwoPi * u ) / kCinemaTwoPi ); // [0..1], s'(u) = 2*sin^2(pi*u)

			if ( !whipSpliced_ && u >= 0.5f ) {
				whipSpliced_ = true;
				activeVideoRigId_ = whipToRigId_;
				activeAudioRigId_ = whipToRigId_;
				out.hiddenSpliceOccurred = true;
				out.videoCutTriggeredThisFrame = true;
				out.audioCutTriggeredThisFrame = true;
				shotHoldSec_ = 0.0f;
			}

			simd_float3 toLiveAngVel{ 0.0f, 0.0f, 0.0f };
			if ( const LiveCameraRigSlot* toLive = findRig( whipToRigId_ ) ) {
				whipToPose_ = toLive->pose;
				whipToPose_.rotation = detail::safeNormalizeQuat( whipToPose_.rotation );
				if ( detail::isFinite3( toLive->angularVelRadps ) ) {
					toLiveAngVel = toLive->angularVelRadps;
				}
			}
			if ( whipExactSingleArc_ ) {
				// Smoothly track live whipToPose_.rotation along exact signed single arc so u=1 matches toLive->pose.rotation with zero next-frame snap!
				const simd_quatf qa = detail::safeNormalizeQuat( whipFromPose_.rotation );
				whipTrackedToQuat_ =
					detail::alignQuatHemisphere( whipTrackedToQuat_, detail::safeNormalizeQuat( whipToPose_.rotation ) );
				const simd_quatf dq = detail::safeNormalizeQuat( simd_mul( whipTrackedToQuat_, simd_inverse( qa ) ) );
				const simd_float3 dqVec = simd_make_float3( dq.vector.x, dq.vector.y, dq.vector.z );
				const float dqVecLen = simd_length( dqVec );
				if ( dqVecLen > 1e-6f ) {
					whipPanAxis_ = dqVec / dqVecLen;
					whipDeltaAngleRad_ = 2.0f * std::atan2( dqVecLen, std::clamp( dq.vector.w, -1.0f, 1.0f ) );
				} else {
					whipDeltaAngleRad_ = ( dq.vector.w < 0.0f ) ? kCinemaTwoPi : 0.0f;
				}
				whipPeakAngVelRadps_ = ( 2.0f * whipDeltaAngleRad_ ) / dur;
				const float omegaNow = whipPeakAngVelRadps_ * bell;

				// Exact C^2 continuous orientation & angular velocity across the u = 0.5 hidden splice!
				const simd_quatf spinQ = detail::quatFromRotationVector( whipPanAxis_ * ( whipDeltaAngleRad_ * sNorm ) );
				evalPose = ( u < 0.5f ) ? whipFromPose_ : whipToPose_;
				evalPose.rotation = detail::safeNormalizeQuat( simd_mul( spinQ, qa ) );
				const float posBlend = detail::quinticSmootherstep01( u );
				evalPose.positionM = whipFromPose_.positionM * ( 1.0f - posBlend ) + whipToPose_.positionM * posBlend;
				evalPose.focalLengthMm =
					whipFromPose_.focalLengthMm * ( 1.0f - posBlend ) + whipToPose_.focalLengthMm * posBlend;
				evalPose.tStop = whipFromPose_.tStop * ( 1.0f - posBlend ) + whipToPose_.tStop * posBlend;
				evalPose.focusDistanceM =
					whipFromPose_.focusDistanceM * ( 1.0f - posBlend ) + whipToPose_.focusDistanceM * posBlend;
				evalPose.aspectRatio =
					whipFromPose_.aspectRatio * ( 1.0f - posBlend ) + whipToPose_.aspectRatio * posBlend;
				evalPose.rollRad = whipFromPose_.rollRad * ( 1.0f - posBlend ) + whipToPose_.rollRad * posBlend;
				evalAngVel = whipPanAxis_ * omegaNow + toLiveAngVel * sNorm;
			} else {
				// High-speed two-half hidden splice: continuous angular velocity omegaPeak * sin^2(pi*u) across u=0.5!
				const float omegaNow = whipPeakAngVelRadps_ * bell;
				const float totalWhipRad = 0.5f * whipPeakAngVelRadps_ * dur;
				const float thetaNow = totalWhipRad * sNorm;
				if ( u < 0.5f ) {
					evalPose = whipFromPose_;
					const simd_quatf spinQ = detail::quatFromRotationVector( whipPanAxis_ * thetaNow );
					evalPose.rotation = detail::safeNormalizeQuat( simd_mul( spinQ, whipFromPose_.rotation ) );
				} else {
					evalPose = whipToPose_;
					const float remAngle = totalWhipRad - thetaNow;
					const simd_quatf spinQ = detail::quatFromRotationVector( whipPanAxis_ * ( -remAngle ) );
					evalPose.rotation = detail::safeNormalizeQuat( simd_mul( spinQ, whipToPose_.rotation ) );
				}
				evalAngVel = whipPanAxis_ * omegaNow;
			}

			out.motionBlurMask01 = bell;
			out.activeCutKind = kCutWhipPanOner;

			if ( u >= 1.0f ) {
				whipActive_ = false;
			}
		} else if ( wipeActive_ ) {
			wipeElapsedSec_ += dt;
			const float dur = std::max( wipeDurationSec_, 0.02f );
			const float u = std::clamp( wipeElapsedSec_ / dur, 0.0f, 1.0f );
			out.foregroundWipeProgress01 = u;
			out.activeCutKind = kCutForegroundWipeOner;
			out.motionBlurMask01 = std::sin( kCinemaPi * u ) * 0.5f;

			if ( !wipeSpliced_ && u >= 0.5f ) {
				wipeSpliced_ = true;
				activeVideoRigId_ = wipeToRigId_;
				activeAudioRigId_ = wipeToRigId_;
				out.hiddenSpliceOccurred = true;
				out.videoCutTriggeredThisFrame = true;
				out.audioCutTriggeredThisFrame = true;
				shotHoldSec_ = 0.0f;
			}
			const LiveCameraRigSlot* curWipeSlot = findRig( activeVideoRigId_ );
			if ( curWipeSlot != nullptr ) {
				evalPose = curWipeSlot->pose;
				evalLinVel = curWipeSlot->linearVelMps;
				evalAngVel = curWipeSlot->angularVelRadps;
			}
			if ( u >= 1.0f ) {
				wipeActive_ = false;
			}
		} else if ( handoffActive_ ) {
			handoffElapsedSec_ += dt;
			const float dur = std::max( handoffDurationSec_, 0.02f );
			const float u = std::clamp( handoffElapsedSec_ / dur, 0.0f, 1.0f );
			const float s = detail::quinticSmootherstep01( u );
			const float dsDt = detail::quinticSmootherstepDeriv01( u ) / dur;

			CinemaCameraPose tgtPose = evalPose;
			simd_float3 tgtLinVel = evalLinVel;
			simd_float3 tgtAngVel = evalAngVel;
			if ( handoffToGameplay_ && in.hasGameplayTargetPose ) {
				tgtPose = in.gameplayTargetPose;
				tgtLinVel = in.gameplayTargetVelMps;
				tgtAngVel = in.gameplayTargetAngVelRadps;
			} else if ( const LiveCameraRigSlot* tSlot = findRig( handoffTargetRigId_ ) ) {
				tgtPose = tSlot->pose;
				tgtLinVel = tSlot->linearVelMps;
				tgtAngVel = tSlot->angularVelRadps;
			}

			// Exact C2 continuous Hermite/quintic blend between extrapolated outgoing velocity path
			// and live incoming moving target path: exact position & velocity match at u=0 and u=1!
			const simd_float3 p0Extrap = handoffStartPose_.positionM + handoffStartLinearVelMps_ * handoffElapsedSec_;
			const simd_quatf q0Extrap = detail::safeNormalizeQuat(
				simd_mul( detail::quatFromRotationVector( handoffStartAngularVelRadps_ * handoffElapsedSec_ ),
						  handoffStartPose_.rotation ) );

			evalPose = tgtPose;
			evalPose.positionM = p0Extrap * ( 1.0f - s ) + tgtPose.positionM * s;
			evalPose.rotation = detail::safeSlerp( q0Extrap, tgtPose.rotation, s );
			evalPose.focalLengthMm = handoffStartPose_.focalLengthMm * ( 1.0f - s ) + tgtPose.focalLengthMm * s;
			evalPose.tStop = handoffStartPose_.tStop * ( 1.0f - s ) + tgtPose.tStop * s;
			evalPose.focusDistanceM = handoffStartPose_.focusDistanceM * ( 1.0f - s ) + tgtPose.focusDistanceM * s;
			evalPose.aspectRatio = handoffStartPose_.aspectRatio * ( 1.0f - s ) + tgtPose.aspectRatio * s;
			evalPose.rollRad = handoffStartPose_.rollRad * ( 1.0f - s ) + tgtPose.rollRad * s;

			evalLinVel = handoffStartLinearVelMps_ * ( 1.0f - s ) + tgtLinVel * s +
						 ( tgtPose.positionM - p0Extrap ) * dsDt;
			const simd_float3 rotGap = detail::rotationVectorBetween( q0Extrap, tgtPose.rotation );
			evalAngVel = handoffStartAngularVelRadps_ * ( 1.0f - s ) + tgtAngVel * s + rotGap * dsDt;

			out.handoffActive = ( u < 1.0f );
			out.handoffProgress01 = s;
			out.activeCutKind = kCutGameplayHandoff;
			if ( u >= 1.0f ) {
				handoffActive_ = false;
			}
		}

		out.outputPose = evalPose;
		out.outputLinearVelMps = evalLinVel;
		out.outputAngularVelRadps = evalAngVel;
		out.activeVideoRigId = activeVideoRigId_;
		out.activeAudioRigId = activeAudioRigId_;

		if ( pendingVideoCut_ && pendingVideoCutKind_ == kCutJCutAudioLead ) {
			out.audioLeadRemainingSec =
				static_cast<float>( std::max( 0.0, pendingVideoCutTimeSec_ - clockSec_ ) );
		}
		if ( pendingAudioCut_ && pendingAudioCutKind_ == kCutLCutAudioTrail ) {
			out.audioTrailRemainingSec =
				static_cast<float>( std::max( 0.0, pendingAudioCutTimeSec_ - clockSec_ ) );
		}

		lastOutput_ = out;
		return out;
	}

private:
	[[nodiscard]] const LiveCameraRigSlot* findRig( uint32_t rigId ) const noexcept {
		for ( const LiveCameraRigSlot& s : rigs_ ) {
			if ( s.rigId == rigId && s.active ) {
				return &s;
			}
		}
		return nullptr;
	}

	[[nodiscard]] LiveCameraRigSlot* findRigMutable( uint32_t rigId ) noexcept {
		for ( LiveCameraRigSlot& s : rigs_ ) {
			if ( s.rigId == rigId && s.active ) {
				return &s;
			}
		}
		return nullptr;
	}

	bool enabled_ = true;
	AutonomousDirectorAndMultiCamEditorialConfig::SwitcherConfig cfg_{};
	uint32_t maxRigs_ = 16u;
	std::vector<LiveCameraRigSlot> rigs_{};

	double clockSec_ = 0.0;
	float shotHoldSec_ = 0.0f;
	uint32_t activeVideoRigId_ = 0u;
	uint32_t activeAudioRigId_ = 0u;
	SwitcherControlMode controlMode_ = kSwitcherManual;

	bool pendingVideoCut_ = false;
	uint32_t pendingVideoRigId_ = 0u;
	double pendingVideoCutTimeSec_ = 0.0;
	MultiCamCutKind pendingVideoCutKind_ = kCutHard;

	bool pendingAudioCut_ = false;
	uint32_t pendingAudioRigId_ = 0u;
	double pendingAudioCutTimeSec_ = 0.0;
	MultiCamCutKind pendingAudioCutKind_ = kCutHard;

	bool beatQueuedCut_ = false;
	uint32_t beatQueuedRigId_ = 0u;
	MultiCamCutKind beatQueuedKind_ = kCutHard;

	bool matchArmed_ = false;
	uint32_t matchTargetRigId_ = 0u;
	float matchPeakVel_ = 0.0f;
	bool matchRising_ = false;

	bool whipActive_ = false;
	bool whipSpliced_ = false;
	bool whipExactSingleArc_ = true;
	uint32_t whipToRigId_ = 0u;
	float whipElapsedSec_ = 0.0f;
	float whipDurationSec_ = 0.28f;
	float whipPeakAngVelRadps_ = 7.5f;
	float whipDeltaAngleRad_ = 0.0f;
	simd_float3 whipPanAxis_{ 0.0f, 0.0f, 1.0f };
	CinemaCameraPose whipFromPose_{};
	CinemaCameraPose whipToPose_{};
	simd_quatf whipTrackedToQuat_ = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );

	bool wipeActive_ = false;
	bool wipeSpliced_ = false;
	uint32_t wipeToRigId_ = 0u;
	float wipeElapsedSec_ = 0.0f;
	float wipeDurationSec_ = 0.34f;

	bool handoffActive_ = false;
	bool handoffToGameplay_ = false;
	uint32_t handoffTargetRigId_ = 0u;
	float handoffElapsedSec_ = 0.0f;
	float handoffDurationSec_ = 0.65f;
	CinemaCameraPose handoffStartPose_{};
	simd_float3 handoffStartLinearVelMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 handoffStartAngularVelRadps_{ 0.0f, 0.0f, 0.0f };

	SwitcherFrameOutput lastOutput_{};
};

// ============================================================================
// SYSTEM 4: Non-Linear Editorial Conform, Aspect Matte Morph & Virtual Scouting
// ============================================================================

struct SolarEphemerisSample {
	float solarElevationDeg = 0.0f;
	float solarAzimuthDeg = 0.0f;
	simd_float3 sunDirectionWorld{ 0.0f, 0.0f, 1.0f };
};
static_assert( std::is_trivially_copyable_v<SolarEphemerisSample>,
			   "SolarEphemerisSample must be trivially copyable" );

class AspectRatioMatteMorpher {
public:
	AspectRatioMatteMorpher() = default;

	void configure( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) noexcept {
		enabled_ = cfg.enabled;
		defaultDurationSec_ = cfg.editorial.defaultAspectMorphDurationSec;
	}

	void setImmediateAspect( AspectRatioPreset preset, float hostViewportAspect = 16.0f / 9.0f ) noexcept {
		setImmediateAspectRatio( aspectRatioPresetValue( preset ), hostViewportAspect );
	}

	void setImmediateAspectRatio( float ratio, float hostViewportAspect = 16.0f / 9.0f ) noexcept {
		const float safe = std::clamp( ratio, 0.5f, 4.0f );
		state_.startAspectRatio = safe;
		state_.targetAspectRatio = safe;
		state_.currentAspectRatio = safe;
		state_.morphProgress01 = 1.0f;
		state_.morphActive = false;
		elapsedSec_ = durationSec_;
		updateGateRect( hostViewportAspect );
	}

	void beginMorph( AspectRatioPreset fromPreset, AspectRatioPreset toPreset,
					 float customDurationSec = -1.0f ) noexcept {
		beginMorphRatio( aspectRatioPresetValue( fromPreset ), aspectRatioPresetValue( toPreset ),
						 customDurationSec );
	}

	void beginMorphRatio( float fromRatio, float toRatio, float customDurationSec = -1.0f ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		state_.startAspectRatio = std::clamp( fromRatio, 0.5f, 4.0f );
		state_.targetAspectRatio = std::clamp( toRatio, 0.5f, 4.0f );
		state_.currentAspectRatio = state_.startAspectRatio;
		state_.morphProgress01 = 0.0f;
		state_.morphActive = true;
		elapsedSec_ = 0.0f;
		durationSec_ = ( customDurationSec > 0.01f ) ? customDurationSec : defaultDurationSec_;
	}

	// Strictly zero-allocation per-frame monotonic C2 aspect-ratio morph.
	[[nodiscard]] AspectMatteState step( float dtSec, float hostViewportAspect = 16.0f / 9.0f ) noexcept {
		if ( !enabled_ ) {
			return state_;
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.25f );
		if ( state_.morphActive ) {
			elapsedSec_ += dt;
			const float u = std::clamp( elapsedSec_ / std::max( durationSec_, 1e-3f ), 0.0f, 1.0f );
			const float s = detail::quinticSmootherstep01( u );
			state_.morphProgress01 = s;
			state_.currentAspectRatio =
				state_.startAspectRatio + ( state_.targetAspectRatio - state_.startAspectRatio ) * s;
			if ( u >= 1.0f - 1e-5f ) {
				state_.currentAspectRatio = state_.targetAspectRatio;
				state_.morphProgress01 = 1.0f;
				state_.morphActive = false;
			}
		}
		updateGateRect( hostViewportAspect );
		return state_;
	}

	[[nodiscard]] const AspectMatteState& state() const noexcept { return state_; }

private:
	void updateGateRect( float hostViewportAspect ) noexcept {
		const float vp = std::max( hostViewportAspect, 0.25f );
		const float cur = std::max( state_.currentAspectRatio, 0.25f );
		if ( std::fabs( cur - vp ) < 1e-4f ) {
			state_.activeGateRectUv = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
			state_.isLetterboxed = false;
			state_.isPillarboxed = false;
		} else if ( cur > vp ) {
			const float activeH = vp / cur;
			const float mV = 0.5f * ( 1.0f - activeH );
			state_.activeGateRectUv = simd_make_float4( 0.0f, mV, 1.0f, 1.0f - mV );
			state_.isLetterboxed = true;
			state_.isPillarboxed = false;
		} else {
			const float activeW = cur / vp;
			const float mU = 0.5f * ( 1.0f - activeW );
			state_.activeGateRectUv = simd_make_float4( mU, 0.0f, 1.0f - mU, 1.0f );
			state_.isLetterboxed = false;
			state_.isPillarboxed = true;
		}
	}

	bool enabled_ = true;
	float defaultDurationSec_ = 1.50f;
	float elapsedSec_ = 0.0f;
	float durationSec_ = 1.50f;
	AspectMatteState state_{};
};

class VirtualScoutingViewfinder {
public:
	VirtualScoutingViewfinder() = default;

	void initialize( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
		enabled_ = cfg.enabled;
		maxSnapshots_ = cfg.limits.maxScoutingSnapshots;
		latitudeDeg_ = cfg.editorial.defaultScoutingLatitudeDeg;
		dayOfYear_ = cfg.editorial.defaultScoutingDayOfYear;
		solarHour_ = 12.0f;
		lensKitIndex_ = 0u;
		if ( !enabled_ ) {
			return; // Zero-cost disabled path: 0 heap allocations!
		}
		lensFocalKit_ = cfg.editorial.scoutingLensKitFocalMm;
		lensMinTStopKit_ = cfg.editorial.scoutingLensKitMinTStop;
		snapshots_.clear();
		snapshots_.reserve( maxSnapshots_ );
		if ( !lensFocalKit_.empty() ) {
			pose_.focalLengthMm = lensFocalKit_[0];
			pose_.tStop = std::max( pose_.tStop, lensMinTStopKit_[0] );
		}
		ephemeris_ = computeSolarEphemeris( solarHour_, latitudeDeg_, dayOfYear_ );
	}

	// Genuine astronomical solar ephemeris (Cooper declination + spherical trig altitude/azimuth; 0 allocs!).
	[[nodiscard]] static SolarEphemerisSample computeSolarEphemeris( float solarHour, float latitudeDeg,
																	 uint32_t dayOfYear ) noexcept {
		SolarEphemerisSample out{};
		const float latRad = std::clamp( latitudeDeg, -89.9f, 89.9f ) * kCinemaDegToRad;
		const float day = static_cast<float>( std::clamp( dayOfYear, 1u, 366u ) );
		const float declRad =
			( 23.44f * kCinemaDegToRad ) * std::sin( kCinemaTwoPi * ( 284.0f + day ) / 365.0f );
		float wrappedHour = std::fmod( solarHour, 24.0f );
		if ( wrappedHour < 0.0f ) {
			wrappedHour += 24.0f;
		}
		const float hourAngleRad = ( 15.0f * ( wrappedHour - 12.0f ) ) * kCinemaDegToRad;

		const float sinEl = std::clamp(
			std::sin( latRad ) * std::sin( declRad ) +
				std::cos( latRad ) * std::cos( declRad ) * std::cos( hourAngleRad ),
			-1.0f, 1.0f );
		const float elRad = std::asin( sinEl );
		const float cosEl = std::max( std::cos( elRad ), 1e-5f );

		const float sinAz = -( std::cos( declRad ) * std::sin( hourAngleRad ) ) / cosEl;
		const float cosAz =
			( std::sin( declRad ) - std::sin( latRad ) * sinEl ) / ( std::max( std::cos( latRad ), 1e-5f ) * cosEl );
		float azRad = std::atan2( sinAz, cosAz );
		if ( azRad < 0.0f ) {
			azRad += kCinemaTwoPi;
		}

		out.solarElevationDeg = elRad * kCinemaRadToDeg;
		out.solarAzimuthDeg = azRad * kCinemaRadToDeg;
		// Z-up world convention: +X East, +Y North, +Z Zenith.
		out.sunDirectionWorld = detail::safeNormalize3(
			simd_make_float3( cosEl * std::sin( azRad ), cosEl * std::cos( azRad ), sinEl ),
			simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		return out;
	}

	void setCameraPose( const CinemaCameraPose& p ) noexcept { pose_ = p; }
	[[nodiscard]] const CinemaCameraPose& cameraPose() const noexcept { return pose_; }
	[[nodiscard]] uint32_t lensKitIndex() const noexcept { return lensKitIndex_; }
	[[nodiscard]] const SolarEphemerisSample& ephemeris() const noexcept { return ephemeris_; }
	[[nodiscard]] float solarHour() const noexcept { return solarHour_; }
	[[nodiscard]] size_t snapshotCount() const noexcept { return snapshots_.size(); }
	[[nodiscard]] std::span<const VirtualScoutingSnapshot> snapshots() const noexcept { return snapshots_; }

	// Turret lens swap (0 heap allocations!).
	[[nodiscard]] bool selectLensKitIndex( uint32_t idx ) noexcept {
		if ( !enabled_ || idx >= lensFocalKit_.size() ) {
			return false;
		}
		lensKitIndex_ = idx;
		pose_.focalLengthMm = lensFocalKit_[idx];
		pose_.tStop = std::max( pose_.tStop, lensMinTStopKit_[idx] );
		return true;
	}

	void cycleNextLens() noexcept {
		if ( !enabled_ || lensFocalKit_.empty() ) {
			return;
		}
		(void)selectLensKitIndex( ( lensKitIndex_ + 1u ) % static_cast<uint32_t>( lensFocalKit_.size() ) );
	}

	void cyclePrevLens() noexcept {
		if ( !enabled_ || lensFocalKit_.empty() ) {
			return;
		}
		const uint32_t count = static_cast<uint32_t>( lensFocalKit_.size() );
		(void)selectLensKitIndex( ( lensKitIndex_ + count - 1u ) % count );
	}

	// Ephemeris sun-seeker update (0 heap allocations!).
	[[nodiscard]] SolarEphemerisSample setSunSeeker( float solarHour, float latitudeDeg,
													 uint32_t dayOfYear ) noexcept {
		solarHour_ = solarHour;
		latitudeDeg_ = std::clamp( latitudeDeg, -90.0f, 90.0f );
		dayOfYear_ = std::clamp( dayOfYear, 1u, 366u );
		ephemeris_ = computeSolarEphemeris( solarHour_, latitudeDeg_, dayOfYear_ );
		return ephemeris_;
	}

	// Binary-searches solar hour for a target solar elevation (e.g., 8 deg golden hour; 0 allocs!).
	[[nodiscard]] float seekSolarHourForElevation( float targetElevationDeg, bool afternoon = true ) noexcept {
		float lo = afternoon ? 12.0f : 4.0f;
		float hi = afternoon ? 21.0f : 12.0f;
		for ( int iter = 0; iter < 24; ++iter ) {
			const float mid = 0.5f * ( lo + hi );
			const float el = computeSolarEphemeris( mid, latitudeDeg_, dayOfYear_ ).solarElevationDeg;
			if ( afternoon ) {
				if ( el > targetElevationDeg ) {
					lo = mid;
				} else {
					hi = mid;
				}
			} else {
				if ( el < targetElevationDeg ) {
					lo = mid;
				} else {
					hi = mid;
				}
			}
		}
		solarHour_ = 0.5f * ( lo + hi );
		ephemeris_ = computeSolarEphemeris( solarHour_, latitudeDeg_, dayOfYear_ );
		return solarHour_;
	}

	[[nodiscard]] bool captureSnapshot( std::string_view shotLabel ) {
		if ( !enabled_ || snapshots_.size() >= static_cast<size_t>( maxSnapshots_ ) ) {
			return false;
		}
		VirtualScoutingSnapshot snap{};
		snap.cameraPose = pose_;
		snap.focalLengthMm = pose_.focalLengthMm;
		snap.tStop = pose_.tStop;
		snap.aspectRatio = pose_.aspectRatio;
		snap.solarHour = solarHour_;
		snap.latitudeDeg = latitudeDeg_;
		snap.dayOfYear = dayOfYear_;
		snap.shotLabel = std::string( shotLabel );
		snap.lensKitIndex = lensKitIndex_;
		snap.solarElevationDeg = ephemeris_.solarElevationDeg;
		snap.solarAzimuthDeg = ephemeris_.solarAzimuthDeg;
		snap.sunDirectionWorld = ephemeris_.sunDirectionWorld;
		snapshots_.push_back( std::move( snap ) );
		return true;
	}

	[[nodiscard]] std::string exportShotListCsv() const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << "shot_label,lens_kit_index,focal_mm,t_stop,aspect_ratio,pos_x_m,pos_y_m,pos_z_m,"
			   "solar_hour,latitude_deg,day_of_year,solar_elevation_deg,solar_azimuth_deg\n";
		oss << std::fixed << std::setprecision( 4 );
		for ( const VirtualScoutingSnapshot& s : snapshots_ ) {
			oss << detail::escapeCsvField( s.shotLabel ) << ',' << s.lensKitIndex << ',' << s.focalLengthMm << ','
				<< s.tStop << ',' << s.aspectRatio << ',' << s.cameraPose.positionM.x << ','
				<< s.cameraPose.positionM.y << ',' << s.cameraPose.positionM.z << ',' << s.solarHour << ','
				<< s.latitudeDeg << ',' << s.dayOfYear << ',' << s.solarElevationDeg << ','
				<< s.solarAzimuthDeg << '\n';
		}
		return oss.str();
	}

	[[nodiscard]] std::string exportShotListJson() const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << std::fixed << std::setprecision( 5 );
		oss << "{\n  \"schema_version\": 1,\n  \"shots\": [\n";
		for ( size_t i = 0u; i < snapshots_.size(); ++i ) {
			const VirtualScoutingSnapshot& s = snapshots_[i];
			oss << "    {\n";
			oss << "      \"shot_label\": \"" << detail::escapeJsonString( s.shotLabel ) << "\",\n";
			oss << "      \"lens_kit_index\": " << s.lensKitIndex << ",\n";
			oss << "      \"focal_length_mm\": " << s.focalLengthMm << ",\n";
			oss << "      \"t_stop\": " << s.tStop << ",\n";
			oss << "      \"aspect_ratio\": " << s.aspectRatio << ",\n";
			oss << "      \"position_m\": [" << s.cameraPose.positionM.x << ", " << s.cameraPose.positionM.y
				<< ", " << s.cameraPose.positionM.z << "],\n";
			oss << "      \"solar_hour\": " << s.solarHour << ",\n";
			oss << "      \"latitude_deg\": " << s.latitudeDeg << ",\n";
			oss << "      \"day_of_year\": " << s.dayOfYear << ",\n";
			oss << "      \"solar_elevation_deg\": " << s.solarElevationDeg << ",\n";
			oss << "      \"solar_azimuth_deg\": " << s.solarAzimuthDeg << "\n";
			oss << "    }" << ( ( i + 1u < snapshots_.size() ) ? "," : "" ) << "\n";
		}
		oss << "  ]\n}\n";
		return oss.str();
	}

private:
	bool enabled_ = true;
	uint32_t maxSnapshots_ = 128u;
	CinemaCameraPose pose_{};
	uint32_t lensKitIndex_ = 0u;
	float solarHour_ = 12.0f;
	float latitudeDeg_ = 34.05f;
	uint32_t dayOfYear_ = 172u;
	SolarEphemerisSample ephemeris_{};
	std::vector<float> lensFocalKit_{};
	std::vector<float> lensMinTStopKit_{};
	std::vector<VirtualScoutingSnapshot> snapshots_{};
};

// ============================================================================
// Non-Linear Editorial Conform Engine (CMX 3600 EDL, OTIO JSON, FCPXML,
// Slip/Slide/Ripple, Multi-Take Switching, Analytical Speed Ramps)
// ============================================================================

class NonLinearEditorialAndConformEngine {
public:
	NonLinearEditorialAndConformEngine() = default;

	void configure( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) noexcept {
		enabled_ = cfg.enabled;
		limits_ = cfg.limits;
		defaultHandleFrames_ = cfg.editorial.defaultHandleFrames;
		minSpeedRampMultiplier_ = cfg.editorial.minSpeedRampMultiplier;
		maxSpeedRampMultiplier_ = cfg.editorial.maxSpeedRampMultiplier;
	}

	// ---- Exact SMPTE Timecode Formatting & Parsing (NDF & Drop-Frame Bijection) ----
	[[nodiscard]] static uint32_t nominalFpsForRate( uint32_t fpsNum, uint32_t fpsDen ) noexcept {
		if ( fpsDen == 0u || fpsNum == 0u ) {
			return 24u;
		}
		return static_cast<uint32_t>(
			( static_cast<uint64_t>( fpsNum ) + static_cast<uint64_t>( fpsDen ) / 2ull ) /
			static_cast<uint64_t>( fpsDen ) );
	}

	[[nodiscard]] static uint32_t dropFramesPerMinute( uint32_t fpsNum, uint32_t fpsDen,
													   bool dropFrame ) noexcept {
		if ( !dropFrame ) {
			return 0u;
		}
		const uint32_t nom = nominalFpsForRate( fpsNum, fpsDen );
		if ( nom == 30u ) {
			return 2u;
		}
		if ( nom == 60u ) {
			return 4u;
		}
		return 0u;
	}

	[[nodiscard]] static size_t formatTimecodeToBuffer( int64_t frameNumber, uint32_t fpsNum, uint32_t fpsDen,
														bool dropFrame, std::span<char> outBuf ) noexcept {
		if ( outBuf.size() < 12u ) {
			return 0u;
		}
		const uint32_t nom = std::max( nominalFpsForRate( fpsNum, fpsDen ), 1u );
		const uint32_t d = dropFramesPerMinute( fpsNum, fpsDen, dropFrame );
		const bool isDf = ( d > 0u );

		const int64_t n = static_cast<int64_t>( nom );
		const int64_t per10Min = 10LL * 60LL * n - 9LL * static_cast<int64_t>( d );
		const int64_t dayFrames = per10Min * 6LL * 24LL;
		int64_t f = frameNumber % dayFrames;
		if ( f < 0LL ) {
			f += dayFrames;
		}

		int64_t totalNominal = f;
		if ( isDf ) {
			const int64_t dd = static_cast<int64_t>( d );
			const int64_t perMinDrop = 60LL * n - dd;
			const int64_t tenMinBlocks = f / per10Min;
			const int64_t rem = f % per10Min;
			const int64_t extraDropMins = ( rem >= dd ) ? ( ( rem - dd ) / perMinDrop ) : 0LL;
			totalNominal = f + dd * ( 9LL * tenMinBlocks + extraDropMins );
		}

		const uint32_t ff = static_cast<uint32_t>( totalNominal % n );
		const int64_t totalSec = totalNominal / n;
		const uint32_t ss = static_cast<uint32_t>( totalSec % 60LL );
		const int64_t totalMin = totalSec / 60LL;
		const uint32_t mm = static_cast<uint32_t>( totalMin % 60LL );
		const uint32_t hh = static_cast<uint32_t>( ( totalMin / 60LL ) % 24LL );

		const char sep = isDf ? ';' : ':';
		outBuf[0] = static_cast<char>( '0' + ( hh / 10u ) );
		outBuf[1] = static_cast<char>( '0' + ( hh % 10u ) );
		outBuf[2] = ':';
		outBuf[3] = static_cast<char>( '0' + ( mm / 10u ) );
		outBuf[4] = static_cast<char>( '0' + ( mm % 10u ) );
		outBuf[5] = ':';
		outBuf[6] = static_cast<char>( '0' + ( ss / 10u ) );
		outBuf[7] = static_cast<char>( '0' + ( ss % 10u ) );
		outBuf[8] = sep;
		outBuf[9] = static_cast<char>( '0' + ( ff / 10u ) );
		outBuf[10] = static_cast<char>( '0' + ( ff % 10u ) );
		outBuf[11] = '\0';
		return 11u;
	}

	[[nodiscard]] static std::string formatTimecode( int64_t frameNumber, uint32_t fpsNum, uint32_t fpsDen,
													 bool dropFrame ) {
		std::array<char, 16> buf{};
		const size_t len = formatTimecodeToBuffer( frameNumber, fpsNum, fpsDen, dropFrame, buf );
		return std::string( buf.data(), len );
	}

	[[nodiscard]] static bool parseTimecode( std::string_view tc, uint32_t fpsNum, uint32_t fpsDen,
											 bool defaultDropFrame, int64_t& outFrame,
											 bool* outWasDropFrame = nullptr ) noexcept {
		if ( tc.size() != 11u || tc[2] != ':' || tc[5] != ':' || ( tc[8] != ':' && tc[8] != ';' ) ) {
			return false;
		}
		auto parse2 = [&]( size_t off, uint32_t& val ) noexcept -> bool {
			const char c0 = tc[off];
			const char c1 = tc[off + 1u];
			if ( c0 < '0' || c0 > '9' || c1 < '0' || c1 > '9' ) {
				return false;
			}
			val = static_cast<uint32_t>( ( c0 - '0' ) * 10 + ( c1 - '0' ) );
			return true;
		};

		uint32_t hh = 0u, mm = 0u, ss = 0u, ff = 0u;
		if ( !parse2( 0u, hh ) || !parse2( 3u, mm ) || !parse2( 6u, ss ) || !parse2( 9u, ff ) ) {
			return false;
		}
		const uint32_t nom = std::max( nominalFpsForRate( fpsNum, fpsDen ), 1u );
		if ( hh >= 24u || mm >= 60u || ss >= 60u || ff >= nom ) {
			return false;
		}
		const bool df = ( tc[8] == ';' ) || defaultDropFrame;
		const uint32_t d = dropFramesPerMinute( fpsNum, fpsDen, df );
		if ( d > 0u && ( mm % 10u ) != 0u && ss == 0u && ff < d ) {
			return false; // Invalid dropped timecode label
		}
		const int64_t n = static_cast<int64_t>( nom );
		const int64_t totalMin = static_cast<int64_t>( hh ) * 60LL + static_cast<int64_t>( mm );
		const int64_t nominalFrames =
			( totalMin * 60LL + static_cast<int64_t>( ss ) ) * n + static_cast<int64_t>( ff );
		if ( d > 0u ) {
			const int64_t droppedIntervals = totalMin - ( totalMin / 10LL );
			outFrame = nominalFrames - static_cast<int64_t>( d ) * droppedIntervals;
		} else {
			outFrame = nominalFrames;
		}
		if ( outWasDropFrame != nullptr ) {
			*outWasDropFrame = ( d > 0u );
		}
		return true;
	}

	// ---- Non-Destructive NLE Operations (Slip, Slide, Ripple, Take Switch, Speed Ramp) ----

	// Slip: shifts source in/out within handles without altering timeline placement or duration.
	[[nodiscard]] bool slipClip( EditorialTimeline& timeline, size_t trackIdx, size_t clipIdx,
								 int64_t deltaSourceFrames, int64_t* outAppliedDelta = nullptr ) const noexcept {
		if ( !enabled_ || trackIdx >= timeline.tracks.size() ) {
			return false;
		}
		EditorialTrack& track = timeline.tracks[trackIdx];
		if ( track.locked || clipIdx >= track.clips.size() ) {
			return false;
		}
		EditorialClip& clip = track.clips[clipIdx];
		const int64_t minDelta = -std::min( clip.handleInFrames, clip.sourceInFrame );
		const int64_t maxDelta = clip.handleOutFrames;
		const int64_t applied = std::clamp( deltaSourceFrames, minDelta, maxDelta );
		clip.sourceInFrame += applied;
		clip.sourceOutFrame += applied;
		clip.handleInFrames += applied;
		clip.handleOutFrames -= applied;
		if ( outAppliedDelta != nullptr ) {
			*outAppliedDelta = applied;
		}
		return true;
	}

	// Slide: moves clip along the timeline while trimming adjacent clips gaplessly.
	[[nodiscard]] bool slideClip( EditorialTimeline& timeline, size_t trackIdx, size_t clipIdx,
								  int64_t deltaRecordFrames, int64_t* outAppliedDelta = nullptr ) const noexcept {
		if ( !enabled_ || trackIdx >= timeline.tracks.size() ) {
			return false;
		}
		EditorialTrack& track = timeline.tracks[trackIdx];
		if ( track.locked || clipIdx >= track.clips.size() ) {
			return false;
		}
		EditorialClip& clip = track.clips[clipIdx];
		int64_t minDelta = -clip.recordInFrame;
		int64_t maxDelta = std::numeric_limits<int64_t>::max() / 4LL;

		if ( clipIdx > 0u ) {
			const EditorialClip& prev = track.clips[clipIdx - 1u];
			minDelta = std::max( minDelta, -( prev.recordDurationFrames() - 1LL ) );
			maxDelta = std::min( maxDelta, prev.handleOutFrames );
		}
		if ( clipIdx + 1u < track.clips.size() ) {
			const EditorialClip& next = track.clips[clipIdx + 1u];
			minDelta = std::max( minDelta, -std::min( next.handleInFrames, next.sourceInFrame ) );
			maxDelta = std::min( maxDelta, next.recordDurationFrames() - 1LL );
		}
		if ( minDelta > maxDelta ) {
			return false;
		}
		const int64_t applied = std::clamp( deltaRecordFrames, minDelta, maxDelta );
		clip.recordInFrame += applied;
		clip.recordOutFrame += applied;

		if ( clipIdx > 0u ) {
			EditorialClip& prev = track.clips[clipIdx - 1u];
			prev.recordOutFrame += applied;
			prev.sourceOutFrame += applied;
			prev.handleOutFrames -= applied;
		}
		if ( clipIdx + 1u < track.clips.size() ) {
			EditorialClip& next = track.clips[clipIdx + 1u];
			next.recordInFrame += applied;
			next.sourceInFrame += applied;
			next.handleInFrames += applied;
		}
		if ( outAppliedDelta != nullptr ) {
			*outAppliedDelta = applied;
		}
		return true;
	}

	// Ripple edit: extends/trims clip out-point and shifts ALL downstream clips by exact applied delta!
	[[nodiscard]] bool rippleEditClipOut( EditorialTimeline& timeline, size_t trackIdx, size_t clipIdx,
										  int64_t deltaOutFrames,
										  int64_t* outAppliedDelta = nullptr ) const noexcept {
		if ( !enabled_ || trackIdx >= timeline.tracks.size() ) {
			return false;
		}
		EditorialTrack& track = timeline.tracks[trackIdx];
		if ( track.locked || clipIdx >= track.clips.size() ) {
			return false;
		}
		EditorialClip& clip = track.clips[clipIdx];
		const int64_t minDelta = -( clip.recordDurationFrames() - 1LL );
		const int64_t maxDelta = clip.handleOutFrames;
		if ( minDelta > maxDelta ) {
			return false;
		}
		const int64_t applied = std::clamp( deltaOutFrames, minDelta, maxDelta );
		clip.sourceOutFrame += applied;
		clip.recordOutFrame += applied;
		clip.handleOutFrames -= applied;

		for ( size_t j = clipIdx + 1u; j < track.clips.size(); ++j ) {
			track.clips[j].recordInFrame += applied;
			track.clips[j].recordOutFrame += applied;
		}
		if ( outAppliedDelta != nullptr ) {
			*outAppliedDelta = applied;
		}
		return true;
	}

	// Multi-take angle switcher: swaps active alternate take non-destructively.
	[[nodiscard]] bool switchClipTake( EditorialTimeline& timeline, size_t trackIdx, size_t clipIdx,
									   uint32_t newTakeIndex ) const {
		if ( !enabled_ || trackIdx >= timeline.tracks.size() ) {
			return false;
		}
		EditorialTrack& track = timeline.tracks[trackIdx];
		if ( track.locked || clipIdx >= track.clips.size() ) {
			return false;
		}
		EditorialClip& clip = track.clips[clipIdx];
		if ( newTakeIndex >= clip.alternateTakes.size() || newTakeIndex >= limits_.maxTakesPerClip ) {
			return false;
		}
		const int64_t oldOff =
			( clip.activeTakeIndex < clip.alternateTakes.size() )
				? clip.alternateTakes[clip.activeTakeIndex].sourceOffsetFrames
				: 0LL;
		const EditorialTakeAlternate& nextTake = clip.alternateTakes[newTakeIndex];
		const int64_t deltaOff = nextTake.sourceOffsetFrames - oldOff;
		const int64_t srcDur = clip.sourceDurationFrames();

		clip.activeTakeIndex = newTakeIndex;
		clip.reelName = nextTake.reelName;
		clip.mediaUrl = nextTake.mediaUrl;
		clip.cameraRigId = nextTake.cameraRigId;
		clip.sourceInFrame = std::max<int64_t>( 0LL, clip.sourceInFrame + deltaOff );
		clip.sourceOutFrame = clip.sourceInFrame + srcDur;
		return true;
	}

	// Analytical piecewise speed-ramp time remapping (strictly monotonic, 0 allocs!).
	[[nodiscard]] double evaluateClipSourceTimeSec( const EditorialClip& clip,
													double localTimelineSec ) const noexcept {
		if ( localTimelineSec <= 0.0 || !std::isfinite( localTimelineSec ) ) {
			return 0.0;
		}
		if ( clip.speedRamps.empty() ) {
			return localTimelineSec;
		}
		const double minMul = static_cast<double>( minSpeedRampMultiplier_ );
		const double maxMul = static_cast<double>( maxSpeedRampMultiplier_ );
		auto clampSpeed = [&]( double s ) noexcept -> double {
			return std::clamp( std::isfinite( s ) ? s : 1.0, minMul, maxMul );
		};

		const size_t count =
			std::min<size_t>( clip.speedRamps.size(), static_cast<size_t>( limits_.maxSpeedRampKeys ) );
		double accumSourceSec = 0.0;
		double segStart = 0.0;

		const double firstT = std::max( 0.0, clip.speedRamps[0].timelineOffsetSec );
		const double firstS = clampSpeed( clip.speedRamps[0].speedMultiplier );
		if ( localTimelineSec <= firstT ) {
			return localTimelineSec * firstS;
		}
		if ( firstT > 0.0 ) {
			accumSourceSec += firstT * firstS;
			segStart = firstT;
		}

		for ( size_t i = 0u; i + 1u < count && segStart < localTimelineSec; ++i ) {
			const double t0 = std::max( segStart, clip.speedRamps[i].timelineOffsetSec );
			const double t1 = clip.speedRamps[i + 1u].timelineOffsetSec;
			if ( t1 <= t0 ) {
				continue;
			}
			const double s0 = clampSpeed( clip.speedRamps[i].speedMultiplier );
			const double s1 = clampSpeed( clip.speedRamps[i + 1u].speedMultiplier );
			const double span = t1 - t0;
			const double endT = std::min( t1, localTimelineSec );
			const double u = std::clamp( ( endT - t0 ) / span, 0.0, 1.0 );

			if ( clip.speedRamps[i].smooth ) {
				// Exact integral of cubic smoothstep rate s(x) = s0 + (s1-s0)*(3x^2 - 2x^3):
				accumSourceSec += span * ( s0 * u + ( s1 - s0 ) * ( u * u * u - 0.5 * u * u * u * u ) );
			} else {
				// Exact trapezoidal linear ramp integral:
				accumSourceSec += span * ( s0 * u + 0.5 * ( s1 - s0 ) * u * u );
			}
			segStart = endT;
		}

		if ( segStart < localTimelineSec ) {
			const double tailS = clampSpeed( clip.speedRamps[count - 1u].speedMultiplier );
			accumSourceSec += ( localTimelineSec - segStart ) * tailS;
		}
		return accumSourceSec;
	}

	// ---- Real CMX 3600 EDL Emitter & Parser ----
	[[nodiscard]] std::string exportCmx3600Edl( const EditorialTimeline& timeline ) const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << "TITLE: " << ( timeline.title.empty() ? "UNTITLED" : timeline.title ) << "\n";
		oss << "FCM: " << ( timeline.dropFrame ? "DROP FRAME" : "NON-DROP FRAME" ) << "\n\n";

		uint32_t eventNum = 1u;
		for ( const EditorialTrack& track : timeline.tracks ) {
			std::string chan = "V";
			switch ( track.kind ) {
				case kTrackVideo:
					chan = "V";
					break;
				case kTrackAudio:
				case kTrackDialogue:
					chan = ( track.channelIndex <= 1u ) ? "A" : "A2";
					break;
				case kTrackSfx:
					chan = "A2";
					break;
				case kTrackMusic:
					chan = "AA";
					break;
			}

			for ( const EditorialClip& clip : track.clips ) {
				const std::string reel = detail::sanitizeEdlReelName( clip.reelName );
				const std::string srcIn = formatTimecode( clip.sourceInFrame, timeline.fpsNumerator,
														  timeline.fpsDenominator, timeline.dropFrame );
				const std::string srcOut = formatTimecode( clip.sourceOutFrame, timeline.fpsNumerator,
														   timeline.fpsDenominator, timeline.dropFrame );
				const std::string recIn = formatTimecode( timeline.startTimecodeFrame + clip.recordInFrame,
														  timeline.fpsNumerator, timeline.fpsDenominator,
														  timeline.dropFrame );
				const std::string recOut = formatTimecode( timeline.startTimecodeFrame + clip.recordOutFrame,
														   timeline.fpsNumerator, timeline.fpsDenominator,
														   timeline.dropFrame );

				char lineBuf[192]{};
				if ( clip.transitionInFrames > 0LL ) {
					const char* editCode =
						( clip.transitionInKind == kCutForegroundWipeOner ) ? "W001" : "D   ";
					std::snprintf( lineBuf, sizeof( lineBuf ), "%03u  %-8s %-5s %-4s %03lld %s %s %s %s\n",
								   eventNum, reel.c_str(), chan.c_str(), editCode,
								   static_cast<long long>( std::clamp<int64_t>( clip.transitionInFrames, 1LL, 999LL ) ),
								   srcIn.c_str(), srcOut.c_str(), recIn.c_str(), recOut.c_str() );
				} else {
					std::snprintf( lineBuf, sizeof( lineBuf ), "%03u  %-8s %-5s C        %s %s %s %s\n",
								   eventNum, reel.c_str(), chan.c_str(), srcIn.c_str(), srcOut.c_str(),
								   recIn.c_str(), recOut.c_str() );
				}
				oss << lineBuf;
				if ( !clip.clipName.empty() ) {
					oss << "* FROM CLIP NAME: " << clip.clipName << "\n";
				}
				if ( !clip.speedRamps.empty() ) {
					const double rateFps = clip.speedRamps.front().speedMultiplier * timeline.framesPerSecond();
					char m2Buf[128]{};
					std::snprintf( m2Buf, sizeof( m2Buf ), "M2   %-8s %05.1f                %s\n", reel.c_str(),
								   rateFps, srcIn.c_str() );
					oss << m2Buf;
				}
				++eventNum;
			}
		}
		return oss.str();
	}

	[[nodiscard]] bool parseCmx3600Edl( std::string_view edlText, EditorialTimeline& outTimeline,
										uint32_t fpsNumerator = 24u, uint32_t fpsDenominator = 1u ) const {
		outTimeline = EditorialTimeline{};
		outTimeline.fpsNumerator = std::max( fpsNumerator, 1u );
		outTimeline.fpsDenominator = std::max( fpsDenominator, 1u );
		outTimeline.dropFrame = false;
		outTimeline.startTimecodeFrame = 0LL;

		auto ensureTrack = [&]( EditorialTrackKind kind, std::string_view name, uint32_t ch ) -> EditorialTrack& {
			for ( EditorialTrack& t : outTimeline.tracks ) {
				if ( t.kind == kind && t.channelIndex == ch ) {
					return t;
				}
			}
			EditorialTrack t{};
			t.trackId = static_cast<uint32_t>( outTimeline.tracks.size() + 1u );
			t.name = std::string( name );
			t.kind = kind;
			t.channelIndex = ch;
			outTimeline.tracks.push_back( std::move( t ) );
			return outTimeline.tracks.back();
		};

		EditorialClip* lastClip = nullptr;
		uint32_t parsedEvents = 0u;
		size_t pos = 0u;

		while ( pos < edlText.size() ) {
			size_t nl = edlText.find( '\n', pos );
			if ( nl == std::string_view::npos ) {
				nl = edlText.size();
			}
			std::string_view line = detail::trimAscii( edlText.substr( pos, nl - pos ) );
			pos = ( nl < edlText.size() ) ? ( nl + 1u ) : nl;

			if ( line.empty() ) {
				continue;
			}
			if ( line.starts_with( "TITLE:" ) ) {
				outTimeline.title = std::string( detail::trimAscii( line.substr( 6u ) ) );
				continue;
			}
			if ( line.starts_with( "FCM:" ) ) {
				const std::string_view fcm = detail::trimAscii( line.substr( 4u ) );
				outTimeline.dropFrame = ( fcm == "DROP FRAME" );
				continue;
			}
			if ( line.starts_with( "* FROM CLIP NAME:" ) ) {
				if ( lastClip != nullptr ) {
					lastClip->clipName = std::string( detail::trimAscii( line.substr( 17u ) ) );
				}
				continue;
			}
			if ( line[0] == '*' || line.starts_with( "M2" ) ) {
				continue;
			}

			// Tokenize whitespace-separated CMX 3600 event fields.
			std::array<std::string_view, 12> toks{};
			size_t tokCount = 0u;
			size_t p = 0u;
			while ( p < line.size() && tokCount < toks.size() ) {
				while ( p < line.size() && std::isspace( static_cast<unsigned char>( line[p] ) ) != 0 ) {
					++p;
				}
				const size_t s = p;
				while ( p < line.size() && std::isspace( static_cast<unsigned char>( line[p] ) ) == 0 ) {
					++p;
				}
				if ( p > s ) {
					toks[tokCount++] = line.substr( s, p - s );
				}
			}

			if ( tokCount < 8u ) {
				continue;
			}
			// Event number token must be digits.
			bool isEventNum = true;
			for ( const char ch : toks[0] ) {
				if ( ch < '0' || ch > '9' ) {
					isEventNum = false;
					break;
				}
			}
			if ( !isEventNum ) {
				continue;
			}

			const std::string_view reelTok = toks[1];
			const std::string_view chanTok = toks[2];
			const std::string_view editTok = toks[3];

			size_t tcStartIdx = 4u;
			int64_t transFrames = 0LL;
			MultiCamCutKind transKind = kCutHard;
			if ( editTok == "D" || ( !editTok.empty() && editTok[0] == 'W' ) ) {
				if ( tokCount < 9u ) {
					return false;
				}
				for ( const char ch : toks[4] ) {
					if ( ch < '0' || ch > '9' ) {
						return false;
					}
					transFrames = transFrames * 10LL + static_cast<int64_t>( ch - '0' );
				}
				transKind = ( editTok[0] == 'W' ) ? kCutForegroundWipeOner : kCutHard;
				tcStartIdx = 5u;
			}

			if ( tcStartIdx + 4u > tokCount ) {
				return false;
			}

			int64_t srcIn = 0LL, srcOut = 0LL, recIn = 0LL, recOut = 0LL;
			bool dfSeen = outTimeline.dropFrame;
			if ( !parseTimecode( toks[tcStartIdx], outTimeline.fpsNumerator, outTimeline.fpsDenominator,
								 outTimeline.dropFrame, srcIn, &dfSeen ) ||
				 !parseTimecode( toks[tcStartIdx + 1u], outTimeline.fpsNumerator, outTimeline.fpsDenominator,
								 outTimeline.dropFrame, srcOut ) ||
				 !parseTimecode( toks[tcStartIdx + 2u], outTimeline.fpsNumerator, outTimeline.fpsDenominator,
								 outTimeline.dropFrame, recIn ) ||
				 !parseTimecode( toks[tcStartIdx + 3u], outTimeline.fpsNumerator, outTimeline.fpsDenominator,
								 outTimeline.dropFrame, recOut ) ) {
				return false;
			}
			outTimeline.dropFrame = dfSeen;

			EditorialTrackKind tk = kTrackVideo;
			std::string_view tName = "V1";
			uint32_t chIdx = 1u;
			if ( chanTok == "A" ) {
				tk = kTrackAudio;
				tName = "A1";
				chIdx = 1u;
			} else if ( chanTok == "A2" ) {
				tk = kTrackSfx;
				tName = "A2";
				chIdx = 2u;
			} else if ( chanTok == "AA" ) {
				tk = kTrackMusic;
				tName = "A3";
				chIdx = 3u;
			}

			EditorialTrack& track = ensureTrack( tk, tName, chIdx );
			EditorialClip clip{};
			clip.clipId = ++parsedEvents;
			clip.reelName = std::string( reelTok );
			clip.sourceInFrame = srcIn;
			clip.sourceOutFrame = srcOut;
			clip.recordInFrame = recIn;
			clip.recordOutFrame = recOut;
			clip.handleInFrames = std::min<int64_t>( srcIn, static_cast<int64_t>( defaultHandleFrames_ ) );
			clip.handleOutFrames = static_cast<int64_t>( defaultHandleFrames_ );
			clip.mediaDurationFrames = srcOut + clip.handleOutFrames;
			clip.transitionInKind = transKind;
			clip.transitionInFrames = transFrames;

			track.clips.push_back( std::move( clip ) );
			lastClip = &track.clips.back();
		}

		return parsedEvents > 0u;
	}

	// ---- Real OpenTimelineIO (.otio RFC 8259 JSON) Serializer & Deserializer ----
	[[nodiscard]] std::string exportOtioJson( const EditorialTimeline& timeline ) const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << std::fixed << std::setprecision( 6 );
		const double rate = timeline.framesPerSecond();

		oss << "{\n";
		oss << "  \"OTIO_SCHEMA\": \"Timeline.1\",\n";
		oss << "  \"name\": \"" << detail::escapeJsonString( timeline.title ) << "\",\n";
		oss << "  \"global_start_time\": {\n";
		oss << "    \"OTIO_SCHEMA\": \"RationalTime.1\",\n";
		oss << "    \"value\": " << timeline.startTimecodeFrame << ",\n";
		oss << "    \"rate\": " << rate << "\n";
		oss << "  },\n";
		oss << "  \"metadata\": {\n";
		oss << "    \"orra_fps_num\": " << timeline.fpsNumerator << ",\n";
		oss << "    \"orra_fps_den\": " << timeline.fpsDenominator << ",\n";
		oss << "    \"orra_drop_frame\": " << ( timeline.dropFrame ? "true" : "false" ) << ",\n";
		oss << "    \"orra_aspect_preset\": " << static_cast<uint32_t>( timeline.aspectPreset ) << "\n";
		oss << "  },\n";
		oss << "  \"tracks\": {\n";
		oss << "    \"OTIO_SCHEMA\": \"Stack.1\",\n";
		oss << "    \"name\": \"tracks\",\n";
		oss << "    \"children\": [\n";

		for ( size_t ti = 0u; ti < timeline.tracks.size(); ++ti ) {
			const EditorialTrack& trk = timeline.tracks[ti];
			const char* otioKind = ( trk.kind == kTrackVideo ) ? "Video" : "Audio";
			oss << "      {\n";
			oss << "        \"OTIO_SCHEMA\": \"Track.1\",\n";
			oss << "        \"name\": \"" << detail::escapeJsonString( trk.name ) << "\",\n";
			oss << "        \"kind\": \"" << otioKind << "\",\n";
			oss << "        \"metadata\": {\n";
			oss << "          \"track_id\": " << trk.trackId << ",\n";
			oss << "          \"track_kind\": " << static_cast<uint32_t>( trk.kind ) << ",\n";
			oss << "          \"channel_index\": " << trk.channelIndex << ",\n";
			oss << "          \"muted\": " << ( trk.muted ? "true" : "false" ) << ",\n";
			oss << "          \"locked\": " << ( trk.locked ? "true" : "false" ) << "\n";
			oss << "        },\n";
			oss << "        \"children\": [\n";

			for ( size_t ci = 0u; ci < trk.clips.size(); ++ci ) {
				const EditorialClip& c = trk.clips[ci];
				const int64_t srcDur = c.sourceDurationFrames();
				const std::string activeKey = "TAKE_" + std::to_string( c.activeTakeIndex );

				oss << "          {\n";
				oss << "            \"OTIO_SCHEMA\": \"Clip.1\",\n";
				oss << "            \"name\": \"" << detail::escapeJsonString( c.clipName ) << "\",\n";
				oss << "            \"source_range\": {\n";
				oss << "              \"OTIO_SCHEMA\": \"TimeRange.1\",\n";
				oss << "              \"start_time\": { \"OTIO_SCHEMA\": \"RationalTime.1\", \"value\": "
					<< c.sourceInFrame << ", \"rate\": " << rate << " },\n";
				oss << "              \"duration\": { \"OTIO_SCHEMA\": \"RationalTime.1\", \"value\": " << srcDur
					<< ", \"rate\": " << rate << " }\n";
				oss << "            },\n";
				oss << "            \"active_media_reference_key\": \"" << activeKey << "\",\n";
				oss << "            \"media_references\": {\n";
				if ( c.alternateTakes.empty() ) {
					oss << "              \"" << activeKey << "\": {\n";
					oss << "                \"OTIO_SCHEMA\": \"ExternalReference.1\",\n";
					oss << "                \"name\": \"" << detail::escapeJsonString( c.clipName ) << "\",\n";
					oss << "                \"target_url\": \"" << detail::escapeJsonString( c.mediaUrl ) << "\",\n";
					oss << "                \"metadata\": { \"reel_name\": \""
						<< detail::escapeJsonString( c.reelName ) << "\", \"camera_rig_id\": " << c.cameraRigId
						<< ", \"source_offset_frames\": 0 }\n";
					oss << "              }\n";
				} else {
					for ( size_t ai = 0u; ai < c.alternateTakes.size(); ++ai ) {
						const EditorialTakeAlternate& alt = c.alternateTakes[ai];
						oss << "              \"TAKE_" << ai << "\": {\n";
						oss << "                \"OTIO_SCHEMA\": \"ExternalReference.1\",\n";
						oss << "                \"name\": \"" << detail::escapeJsonString( alt.takeName ) << "\",\n";
						oss << "                \"target_url\": \"" << detail::escapeJsonString( alt.mediaUrl )
							<< "\",\n";
						oss << "                \"metadata\": { \"reel_name\": \""
							<< detail::escapeJsonString( alt.reelName )
							<< "\", \"camera_rig_id\": " << alt.cameraRigId
							<< ", \"source_offset_frames\": " << alt.sourceOffsetFrames << " }\n";
						oss << "              }" << ( ( ai + 1u < c.alternateTakes.size() ) ? "," : "" ) << "\n";
					}
				}
				oss << "            },\n";

				oss << "            \"effects\": [";
				if ( !c.speedRamps.empty() ) {
					oss << "\n              {\n";
					oss << "                \"OTIO_SCHEMA\": \"TimeEffect.1\",\n";
					oss << "                \"name\": \"SpeedRamp\",\n";
					oss << "                \"effect_name\": \"SpeedRamp\",\n";
					oss << "                \"metadata\": {\n";
					oss << "                  \"keyframes\": [\n";
					for ( size_t ki = 0u; ki < c.speedRamps.size(); ++ki ) {
						const SpeedRampKeyframe& k = c.speedRamps[ki];
						oss << "                    { \"timeline_offset_sec\": " << k.timelineOffsetSec
							<< ", \"speed_multiplier\": " << k.speedMultiplier
							<< ", \"smooth\": " << ( k.smooth ? "true" : "false" ) << " }"
							<< ( ( ki + 1u < c.speedRamps.size() ) ? "," : "" ) << "\n";
					}
					oss << "                  ]\n";
					oss << "                }\n";
					oss << "              }\n            ";
				}
				oss << "],\n";

				oss << "            \"metadata\": {\n";
				oss << "              \"clip_id\": " << c.clipId << ",\n";
				oss << "              \"reel_name\": \"" << detail::escapeJsonString( c.reelName ) << "\",\n";
				oss << "              \"media_url\": \"" << detail::escapeJsonString( c.mediaUrl ) << "\",\n";
				oss << "              \"camera_rig_id\": " << c.cameraRigId << ",\n";
				oss << "              \"record_in_frame\": " << c.recordInFrame << ",\n";
				oss << "              \"record_out_frame\": " << c.recordOutFrame << ",\n";
				oss << "              \"handle_in_frames\": " << c.handleInFrames << ",\n";
				oss << "              \"handle_out_frames\": " << c.handleOutFrames << ",\n";
				oss << "              \"media_duration_frames\": " << c.mediaDurationFrames << ",\n";
				oss << "              \"transition_in_kind\": " << static_cast<uint32_t>( c.transitionInKind )
					<< ",\n";
				oss << "              \"transition_in_frames\": " << c.transitionInFrames << ",\n";
				oss << "              \"audio_offset_frames\": " << c.audioOffsetFrames << ",\n";
				oss << "              \"active_take_index\": " << c.activeTakeIndex << ",\n";
				oss << "              \"has_explicit_takes\": "
					<< ( c.alternateTakes.empty() ? "false" : "true" ) << "\n";
				oss << "            }\n";
				oss << "          }" << ( ( ci + 1u < trk.clips.size() ) ? "," : "" ) << "\n";
			}

			oss << "        ]\n";
			oss << "      }" << ( ( ti + 1u < timeline.tracks.size() ) ? "," : "" ) << "\n";
		}

		oss << "    ]\n";
		oss << "  }\n";
		oss << "}\n";
		return oss.str();
	}

	[[nodiscard]] bool parseOtioJson( std::string_view otioJson, EditorialTimeline& outTimeline ) const {
		auto doc = engine::core::parseConfigJson( otioJson, "<otio>" );
		if ( !doc || !doc.value().isObject() ) {
			return false;
		}
		const engine::core::ConfigObject& root = doc.value().asObject();
		const engine::core::ConfigValue* schemaVal = root.find( "OTIO_SCHEMA" );
		if ( schemaVal == nullptr || !schemaVal->isString() || schemaVal->asString() != "Timeline.1" ) {
			return false;
		}

		outTimeline = EditorialTimeline{};
		if ( const auto* nameV = root.find( "name" ); nameV != nullptr && nameV->isString() ) {
			outTimeline.title = nameV->asString();
		}
		if ( const auto* gstV = root.find( "global_start_time" ); gstV != nullptr && gstV->isObject() ) {
			if ( const auto* valV = gstV->asObject().find( "value" ); valV != nullptr && valV->isNumber() ) {
				outTimeline.startTimecodeFrame = static_cast<int64_t>( std::llround( valV->asNumber() ) );
			}
		}
		if ( const auto* metaV = root.find( "metadata" ); metaV != nullptr && metaV->isObject() ) {
			const auto& m = metaV->asObject();
			if ( const auto* fn = m.find( "orra_fps_num" ); fn != nullptr && fn->isInt() && fn->asInt() > 0 ) {
				outTimeline.fpsNumerator = static_cast<uint32_t>( fn->asInt() );
			}
			if ( const auto* fd = m.find( "orra_fps_den" ); fd != nullptr && fd->isInt() && fd->asInt() > 0 ) {
				outTimeline.fpsDenominator = static_cast<uint32_t>( fd->asInt() );
			}
			if ( const auto* df = m.find( "orra_drop_frame" ); df != nullptr && df->isBool() ) {
				outTimeline.dropFrame = df->asBool();
			}
			if ( const auto* ap = m.find( "orra_aspect_preset" ); ap != nullptr && ap->isInt() ) {
				outTimeline.aspectPreset = static_cast<AspectRatioPreset>( ap->asInt() );
			}
		}

		const auto* tracksStackV = root.find( "tracks" );
		if ( tracksStackV == nullptr || !tracksStackV->isObject() ) {
			return false;
		}
		const auto* trackArrV = tracksStackV->asObject().find( "children" );
		if ( trackArrV == nullptr || !trackArrV->isArray() ) {
			return false;
		}

		const auto& trackArr = trackArrV->asArray();
		for ( size_t ti = 0u; ti < trackArr.size(); ++ti ) {
			if ( !trackArr[ti].isObject() ) {
				return false;
			}
			const auto& tObj = trackArr[ti].asObject();
			EditorialTrack trk{};
			trk.trackId = static_cast<uint32_t>( ti + 1u );
			if ( const auto* tn = tObj.find( "name" ); tn != nullptr && tn->isString() ) {
				trk.name = tn->asString();
			}
			if ( const auto* tk = tObj.find( "kind" ); tk != nullptr && tk->isString() ) {
				trk.kind = ( tk->asString() == "Video" ) ? kTrackVideo : kTrackAudio;
			}
			if ( const auto* tmV = tObj.find( "metadata" ); tmV != nullptr && tmV->isObject() ) {
				const auto& tm = tmV->asObject();
				if ( const auto* v = tm.find( "track_id" ); v != nullptr && v->isInt() ) {
					trk.trackId = static_cast<uint32_t>( v->asInt() );
				}
				if ( const auto* v = tm.find( "track_kind" ); v != nullptr && v->isInt() ) {
					trk.kind = static_cast<EditorialTrackKind>( v->asInt() );
				}
				if ( const auto* v = tm.find( "channel_index" ); v != nullptr && v->isInt() ) {
					trk.channelIndex = static_cast<uint32_t>( v->asInt() );
				}
				if ( const auto* v = tm.find( "muted" ); v != nullptr && v->isBool() ) {
					trk.muted = v->asBool();
				}
				if ( const auto* v = tm.find( "locked" ); v != nullptr && v->isBool() ) {
					trk.locked = v->asBool();
				}
			}

			const auto* clipArrV = tObj.find( "children" );
			if ( clipArrV != nullptr && clipArrV->isArray() ) {
				const auto& clipArr = clipArrV->asArray();
				int64_t runningRecCursor = 0LL;
				for ( size_t ci = 0u; ci < clipArr.size(); ++ci ) {
					if ( !clipArr[ci].isObject() ) {
						return false;
					}
					const auto& cObj = clipArr[ci].asObject();
					EditorialClip c{};
					c.clipId = static_cast<uint32_t>( ci + 1u );
					if ( const auto* cn = cObj.find( "name" ); cn != nullptr && cn->isString() ) {
						c.clipName = cn->asString();
					}
					if ( const auto* srV = cObj.find( "source_range" ); srV != nullptr && srV->isObject() ) {
						const auto& sr = srV->asObject();
						int64_t startF = 0LL;
						int64_t durF = 0LL;
						if ( const auto* stV = sr.find( "start_time" ); stV != nullptr && stV->isObject() ) {
							if ( const auto* vv = stV->asObject().find( "value" ); vv != nullptr && vv->isNumber() ) {
								startF = static_cast<int64_t>( std::llround( vv->asNumber() ) );
							}
						}
						if ( const auto* duV = sr.find( "duration" ); duV != nullptr && duV->isObject() ) {
							if ( const auto* vv = duV->asObject().find( "value" ); vv != nullptr && vv->isNumber() ) {
								durF = static_cast<int64_t>( std::llround( vv->asNumber() ) );
							}
						}
						c.sourceInFrame = startF;
						c.sourceOutFrame = startF + durF;
						c.recordInFrame = runningRecCursor;
						c.recordOutFrame = runningRecCursor + durF;
						runningRecCursor = c.recordOutFrame;
					}

					bool hasExplicitTakes = false;
					if ( const auto* cmV = cObj.find( "metadata" ); cmV != nullptr && cmV->isObject() ) {
						const auto& cm = cmV->asObject();
						if ( const auto* v = cm.find( "clip_id" ); v != nullptr && v->isInt() ) {
							c.clipId = static_cast<uint32_t>( v->asInt() );
						}
						if ( const auto* v = cm.find( "reel_name" ); v != nullptr && v->isString() ) {
							c.reelName = v->asString();
						}
						if ( const auto* v = cm.find( "media_url" ); v != nullptr && v->isString() ) {
							c.mediaUrl = v->asString();
						}
						if ( const auto* v = cm.find( "camera_rig_id" ); v != nullptr && v->isInt() ) {
							c.cameraRigId = static_cast<uint32_t>( v->asInt() );
						}
						if ( const auto* v = cm.find( "record_in_frame" ); v != nullptr && v->isInt() ) {
							c.recordInFrame = v->asInt();
						}
						if ( const auto* v = cm.find( "record_out_frame" ); v != nullptr && v->isInt() ) {
							c.recordOutFrame = v->asInt();
							runningRecCursor = c.recordOutFrame;
						}
						if ( const auto* v = cm.find( "handle_in_frames" ); v != nullptr && v->isInt() ) {
							c.handleInFrames = v->asInt();
						}
						if ( const auto* v = cm.find( "handle_out_frames" ); v != nullptr && v->isInt() ) {
							c.handleOutFrames = v->asInt();
						}
						if ( const auto* v = cm.find( "media_duration_frames" ); v != nullptr && v->isInt() ) {
							c.mediaDurationFrames = v->asInt();
						}
						if ( const auto* v = cm.find( "transition_in_kind" ); v != nullptr && v->isInt() ) {
							c.transitionInKind = static_cast<MultiCamCutKind>( v->asInt() );
						}
						if ( const auto* v = cm.find( "transition_in_frames" ); v != nullptr && v->isInt() ) {
							c.transitionInFrames = v->asInt();
						}
						if ( const auto* v = cm.find( "audio_offset_frames" ); v != nullptr && v->isInt() ) {
							c.audioOffsetFrames = v->asInt();
						}
						if ( const auto* v = cm.find( "active_take_index" ); v != nullptr && v->isInt() ) {
							c.activeTakeIndex = static_cast<uint32_t>( v->asInt() );
						}
						if ( const auto* v = cm.find( "has_explicit_takes" ); v != nullptr && v->isBool() ) {
							hasExplicitTakes = v->asBool();
						}
					}

					// Reconstruct multi-take alternate angles from media_references.
					if ( hasExplicitTakes ) {
						if ( const auto* mrV = cObj.find( "media_references" );
							 mrV != nullptr && mrV->isObject() ) {
							const auto& mr = mrV->asObject();
							for ( size_t mi = 0u; mi < mr.size(); ++mi ) {
								const auto& mem = mr.memberAt( mi );
								if ( !mem.value.isObject() ) {
									continue;
								}
								const auto& refObj = mem.value.asObject();
								EditorialTakeAlternate alt{};
								if ( const auto* v = refObj.find( "name" ); v != nullptr && v->isString() ) {
									alt.takeName = v->asString();
								}
								if ( const auto* v = refObj.find( "target_url" ); v != nullptr && v->isString() ) {
									alt.mediaUrl = v->asString();
								}
								if ( const auto* rmV = refObj.find( "metadata" );
									 rmV != nullptr && rmV->isObject() ) {
									const auto& rm = rmV->asObject();
									if ( const auto* v = rm.find( "reel_name" ); v != nullptr && v->isString() ) {
										alt.reelName = v->asString();
									}
									if ( const auto* v = rm.find( "camera_rig_id" ); v != nullptr && v->isInt() ) {
										alt.cameraRigId = static_cast<uint32_t>( v->asInt() );
									}
									if ( const auto* v = rm.find( "source_offset_frames" );
										 v != nullptr && v->isInt() ) {
										alt.sourceOffsetFrames = v->asInt();
									}
								}
								c.alternateTakes.push_back( std::move( alt ) );
							}
						}
					}

					// Reconstruct speed-ramp keyframes from TimeEffect.1 effects.
					if ( const auto* efArrV = cObj.find( "effects" ); efArrV != nullptr && efArrV->isArray() ) {
						const auto& efArr = efArrV->asArray();
						for ( size_t ei = 0u; ei < efArr.size(); ++ei ) {
							if ( !efArr[ei].isObject() ) {
								continue;
							}
							const auto& efObj = efArr[ei].asObject();
							const auto* emV = efObj.find( "metadata" );
							if ( emV == nullptr || !emV->isObject() ) {
								continue;
							}
							const auto* kfArrV = emV->asObject().find( "keyframes" );
							if ( kfArrV == nullptr || !kfArrV->isArray() ) {
								continue;
							}
							const auto& kfArr = kfArrV->asArray();
							for ( size_t ki = 0u; ki < kfArr.size(); ++ki ) {
								if ( !kfArr[ki].isObject() ) {
									continue;
								}
								const auto& kfObj = kfArr[ki].asObject();
								SpeedRampKeyframe k{};
								if ( const auto* v = kfObj.find( "timeline_offset_sec" );
									 v != nullptr && v->isNumber() ) {
									k.timelineOffsetSec = v->asNumber();
								}
								if ( const auto* v = kfObj.find( "speed_multiplier" );
									 v != nullptr && v->isNumber() ) {
									k.speedMultiplier = v->asNumber();
								}
								if ( const auto* v = kfObj.find( "smooth" ); v != nullptr && v->isBool() ) {
									k.smooth = v->asBool();
								}
								c.speedRamps.push_back( k );
							}
						}
					}

					trk.clips.push_back( std::move( c ) );
				}
			}
			outTimeline.tracks.push_back( std::move( trk ) );
		}
		return true;
	}

	// ---- Real Apple Final Cut Pro FCPXML 1.10 Exporter ----
	[[nodiscard]] static std::string formatFcpxmlRationalTime( int64_t frames, uint32_t fpsNum,
															   uint32_t fpsDen ) {
		if ( frames == 0LL || fpsNum == 0u ) {
			return "0s";
		}
		const int64_t rawNum = frames * static_cast<int64_t>( std::max( fpsDen, 1u ) );
		const int64_t rawDen = static_cast<int64_t>( fpsNum );
		const int64_t g = std::gcd( std::llabs( rawNum ), rawDen );
		const int64_t num = rawNum / std::max<int64_t>( g, 1LL );
		const int64_t den = rawDen / std::max<int64_t>( g, 1LL );
		if ( den == 1LL ) {
			return std::to_string( num ) + "s";
		}
		return std::to_string( num ) + "/" + std::to_string( den ) + "s";
	}

	[[nodiscard]] std::string exportFcpxml( const EditorialTimeline& timeline ) const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );

		const std::string frameDur =
			formatFcpxmlRationalTime( 1LL, timeline.fpsNumerator, timeline.fpsDenominator );
		const std::string tcStart =
			formatFcpxmlRationalTime( timeline.startTimecodeFrame, timeline.fpsNumerator, timeline.fpsDenominator );
		const char* tcFormat = timeline.dropFrame ? "DF" : "NDF";

		int64_t totalDurFrames = 0LL;
		for ( const EditorialTrack& trk : timeline.tracks ) {
			for ( const EditorialClip& c : trk.clips ) {
				totalDurFrames = std::max( totalDurFrames, c.recordOutFrame );
			}
		}

		oss << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
		oss << "<!DOCTYPE fcpxml>\n";
		oss << "<fcpxml version=\"1.10\">\n";
		oss << "  <resources>\n";
		oss << "    <format id=\"r1\" name=\"FFVideoFormatCinema\" frameDuration=\"" << frameDur
			<< "\" width=\"3840\" height=\"2160\"/>\n";

		uint32_t assetCounter = 2u;
		for ( const EditorialTrack& trk : timeline.tracks ) {
			for ( const EditorialClip& c : trk.clips ) {
				const std::string srcUrl =
					c.mediaUrl.empty() ? ( "file:///media/" + c.reelName + ".mov" ) : c.mediaUrl;
				const int64_t availDur = std::max( c.mediaDurationFrames, c.sourceOutFrame );
				oss << "    <asset id=\"r" << assetCounter << "\" name=\"" << detail::escapeXmlText( c.clipName )
					<< "\" start=\"0s\" duration=\""
					<< formatFcpxmlRationalTime( availDur, timeline.fpsNumerator, timeline.fpsDenominator )
					<< "\" hasVideo=\"" << ( trk.kind == kTrackVideo ? "1" : "0" ) << "\" hasAudio=\"1\">\n";
				oss << "      <media-rep kind=\"original-media\" src=\"" << detail::escapeXmlText( srcUrl )
					<< "\"/>\n";
				oss << "    </asset>\n";
				++assetCounter;
			}
		}
		oss << "  </resources>\n";

		oss << "  <library>\n";
		oss << "    <event name=\"" << detail::escapeXmlText( timeline.title ) << "\">\n";
		oss << "      <project name=\"" << detail::escapeXmlText( timeline.title ) << "\">\n";
		oss << "        <sequence format=\"r1\" duration=\""
			<< formatFcpxmlRationalTime( totalDurFrames, timeline.fpsNumerator, timeline.fpsDenominator )
			<< "\" tcStart=\"" << tcStart << "\" tcFormat=\"" << tcFormat << "\">\n";
		oss << "          <spine>\n";

		uint32_t clipAssetId = 2u;
		for ( const EditorialTrack& trk : timeline.tracks ) {
			for ( const EditorialClip& c : trk.clips ) {
				const std::string offsetStr = formatFcpxmlRationalTime(
					timeline.startTimecodeFrame + c.recordInFrame, timeline.fpsNumerator, timeline.fpsDenominator );
				const std::string startStr =
					formatFcpxmlRationalTime( c.sourceInFrame, timeline.fpsNumerator, timeline.fpsDenominator );
				const std::string durStr = formatFcpxmlRationalTime(
					c.recordDurationFrames(), timeline.fpsNumerator, timeline.fpsDenominator );

				oss << "            <asset-clip name=\"" << detail::escapeXmlText( c.clipName ) << "\" ref=\"r"
					<< clipAssetId << "\" offset=\"" << offsetStr << "\" start=\"" << startStr << "\" duration=\""
					<< durStr << "\"";
				if ( trk.kind != kTrackVideo ) {
					oss << " lane=\"-" << trk.channelIndex << "\"";
				}
				if ( c.audioOffsetFrames != 0LL ) {
					oss << " audioStart=\""
						<< formatFcpxmlRationalTime( std::max<int64_t>( 0LL, c.sourceInFrame + c.audioOffsetFrames ),
													 timeline.fpsNumerator, timeline.fpsDenominator )
						<< "\"";
				}
				if ( c.speedRamps.empty() ) {
					oss << "/>\n";
				} else {
					oss << ">\n";
					oss << "              <timeMap>\n";
					for ( const SpeedRampKeyframe& k : c.speedRamps ) {
						const int64_t tFrames = static_cast<int64_t>(
							std::llround( k.timelineOffsetSec * timeline.framesPerSecond() ) );
						const double srcSec = evaluateClipSourceTimeSec( c, k.timelineOffsetSec );
						const int64_t sFrames =
							static_cast<int64_t>( std::llround( srcSec * timeline.framesPerSecond() ) );
						oss << "                <timept time=\""
							<< formatFcpxmlRationalTime( tFrames, timeline.fpsNumerator, timeline.fpsDenominator )
							<< "\" value=\""
							<< formatFcpxmlRationalTime( c.sourceInFrame + sFrames, timeline.fpsNumerator,
														 timeline.fpsDenominator )
							<< "\" interp=\"" << ( k.smooth ? "smooth2" : "linear" ) << "\"/>\n";
					}
					oss << "              </timeMap>\n";
					oss << "            </asset-clip>\n";
				}
				++clipAssetId;
			}
		}

		oss << "          </spine>\n";
		oss << "        </sequence>\n";
		oss << "      </project>\n";
		oss << "    </event>\n";
		oss << "  </library>\n";
		oss << "</fcpxml>\n";
		return oss.str();
	}

private:
	bool enabled_ = true;
	AutonomousDirectorAndMultiCamEditorialConfig::LimitsConfig limits_{};
	uint32_t defaultHandleFrames_ = 24u;
	float minSpeedRampMultiplier_ = 0.05f;
	float maxSpeedRampMultiplier_ = 16.0f;
};

// ============================================================================
// Unified Zero-Alloc Per-Frame Coordinator
//   (Zero-cost disabled path: enabled == false -> strictly 0 heap allocations!)
// ============================================================================

struct AutonomousDirectorFrameInput {
	float dtSec = 1.0f / 60.0f;
	float viewportAspect = 16.0f / 9.0f;
	std::span<const ActorStagePose> actors{};
	OperatorRigKind activeOperatorRig = kRigSteadicamIsoElastic;
	OperatorRigInput operatorRigInput{};
	SwitcherStepInput switcherInput{};
	bool runEnsembleSolver = true;
	simd_float3 preferredEnsembleViewDirXY{ 0.0f, -1.0f, 0.0f };
	EnsembleShotScale ensembleShotScale = kShotScaleAutoEnsemble;
};

struct AutonomousDirectorFrameOutput {
	CinemaCameraPose finalPose{};
	engine::camera::frontier::CameraFrameOutput cameraFrame{};
	FilmGrammarAudit grammarAudit{};
	FocusPullerState focusState{};
	OperatorRigTelemetry rigTelemetry{};
	SwitcherFrameOutput switcherOutput{};
	AspectMatteState aspectMatte{};
	SolarEphemerisSample solarEphemeris{};
	bool active = false;
};

class AutonomousDirectorAndMultiCamEditorialEngine {
public:
	AutonomousDirectorAndMultiCamEditorialEngine() = default;

	void initialize( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
		enabled_ = cfg.enabled;
		grammar_.configure( cfg );
		firstAcAndRig_.configure( cfg );
		switcher_.initialize( cfg );
		editorial_.configure( cfg );
		aspectMorph_.configure( cfg );
		scouting_.initialize( cfg );
		if ( !enabled_ ) {
			return; // Zero-cost disabled path: 0 heap allocations!
		}
		aspectMorph_.setImmediateAspect( kAspect239Scope );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] FilmGrammarAndEnsembleDpSolver& grammarSolver() noexcept { return grammar_; }
	[[nodiscard]] const FilmGrammarAndEnsembleDpSolver& grammarSolver() const noexcept { return grammar_; }
	[[nodiscard]] VirtualFirstAcAndOperatorPhysics& firstAcAndRig() noexcept { return firstAcAndRig_; }
	[[nodiscard]] const VirtualFirstAcAndOperatorPhysics& firstAcAndRig() const noexcept { return firstAcAndRig_; }
	[[nodiscard]] LiveMultiCamProductionSwitcher& switcher() noexcept { return switcher_; }
	[[nodiscard]] const LiveMultiCamProductionSwitcher& switcher() const noexcept { return switcher_; }
	[[nodiscard]] NonLinearEditorialAndConformEngine& editorial() noexcept { return editorial_; }
	[[nodiscard]] const NonLinearEditorialAndConformEngine& editorial() const noexcept { return editorial_; }
	[[nodiscard]] AspectRatioMatteMorpher& aspectMorpher() noexcept { return aspectMorph_; }
	[[nodiscard]] const AspectRatioMatteMorpher& aspectMorpher() const noexcept { return aspectMorph_; }
	[[nodiscard]] VirtualScoutingViewfinder& scoutingViewfinder() noexcept { return scouting_; }
	[[nodiscard]] const VirtualScoutingViewfinder& scoutingViewfinder() const noexcept { return scouting_; }

	// Hot per-frame evaluation: strictly 0 steady-state heap allocations!
	[[nodiscard]] AutonomousDirectorFrameOutput stepFrame( const AutonomousDirectorFrameInput& in ) noexcept {
		AutonomousDirectorFrameOutput out{};
		if ( !enabled_ ) {
			return out;
		}
		out.active = true;
		out.aspectMatte = aspectMorph_.step( in.dtSec, in.viewportAspect );

		SwitcherStepInput swIn = in.switcherInput;
		swIn.dtSec = in.dtSec;
		out.switcherOutput = switcher_.step( swIn, &grammar_, in.actors );

		CinemaCameraPose basePose = out.switcherOutput.outputPose;
		basePose.aspectRatio = out.aspectMatte.currentAspectRatio;

		if ( in.runEnsembleSolver && !in.actors.empty() ) {
			const EnsembleFramingResult ens = grammar_.solveEnsembleFraming(
				in.actors, in.preferredEnsembleViewDirXY, out.aspectMatte.currentAspectRatio,
				in.ensembleShotScale );
			if ( ens.valid ) {
				out.grammarAudit = ens.audit;
			}
		} else if ( !in.actors.empty() ) {
			out.grammarAudit = grammar_.auditComposition( basePose, in.actors );
		}

		out.focusState = firstAcAndRig_.stepFocusPuller( basePose, in.actors, in.dtSec );
		basePose.focusDistanceM = out.focusState.currentFocusM;

		out.finalPose = firstAcAndRig_.stepOperatorRig( in.activeOperatorRig, basePose, in.operatorRigInput,
														in.dtSec, &out.rigTelemetry );
		out.cameraFrame = out.finalPose.toCameraFrameOutput( out.switcherOutput.activeVideoRigId );
		out.solarEphemeris = scouting_.ephemeris();
		return out;
	}

private:
	bool enabled_ = false;
	FilmGrammarAndEnsembleDpSolver grammar_{};
	VirtualFirstAcAndOperatorPhysics firstAcAndRig_{};
	LiveMultiCamProductionSwitcher switcher_{};
	NonLinearEditorialAndConformEngine editorial_{};
	AspectRatioMatteMorpher aspectMorph_{};
	VirtualScoutingViewfinder scouting_{};
};

} // namespace engine::cinematics::cinema_frontier

#endif // ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_HPP
