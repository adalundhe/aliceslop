#pragma once

// Autonomous Multi-Cam Editorial Director: backed by the engine's
// AutonomousDirectorAndMultiCamEditorialEngine (FilmGrammarAndEnsembleDpSolver,
// VirtualFirstAcAndOperatorPhysics & LiveMultiCamProductionSwitcher).
// Evaluates camera cut index, 180-degree line-of-action compliance, grammar score and salience curves.

#include "Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace orra::stage {

namespace editorial = ::engine::cinematics::cinema_frontier;

struct DirectorEditorialDesc {
	float minShotSec = 1.2f;
	float lineOfActionAxisDeg = 0.f;
	float paceTension = 0.5f;
	float minCutAngleDeg = 30.f;
	float aspectRatio = 2.39f;
	bool autoCut = true;
};

class EditorialDirector final : public System {
public:
	static void describe( std::vector<Kind>& kinds,
						  const editorial::AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
		DirectorEditorialDesc usual{};
		usual.minShotSec = cfg.switcher.minShotHoldSec;
		usual.minCutAngleDeg = cfg.filmGrammar.minCutAngleDeg;
		Kind item = Kind::of<DirectorEditorialDesc>( "director", "editorial" );
		item.rules = describe::rules( usual );
		kinds.push_back( std::move( item ).looks( "rule", "quiet" ).first( { "minShotSec", "lineOfActionAxisDeg", "paceTension" } ) );
	}

	void build( Setting& setting, Recorder& ) override {
		cfg_ = configured<editorial::AutonomousDirectorAndMultiCamEditorialConfig>(
			setting, "Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial" );

		DirectorEditorialDesc usual{};
		usual.minShotSec = cfg_.switcher.minShotHoldSec;
		usual.minCutAngleDeg = cfg_.filmGrammar.minCutAngleDeg;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "director.editorial" )
				continue;
			const auto desc = made<DirectorEditorialDesc>( item, setting.faults, {}, {}, usual );
			if ( !desc )
				continue;
			if ( desc->minShotSec < 0.05f ) {
				setting.faults.push_back( { item.id, "minShotSec", "must be at least 0.05 s" } );
				continue;
			}
			if ( desc->paceTension < 0.f || desc->paceTension > 1.f ) {
				setting.faults.push_back( { item.id, "paceTension", "must be 0 to 1" } );
				continue;
			}
			Entry entry{};
			entry.id = item.id;
			entry.desc = *desc;
			editorial::AutonomousDirectorAndMultiCamEditorialConfig instCfg = cfg_;
			instCfg.switcher.minShotHoldSec = desc->minShotSec;
			instCfg.filmGrammar.minCutAngleDeg = std::clamp( desc->minCutAngleDeg, 5.f, 90.f );
			entry.engine = std::make_unique<editorial::AutonomousDirectorAndMultiCamEditorialEngine>();
			entry.engine->initialize( instCfg );
			entry.engine->switcher().setControlMode( desc->autoCut ? editorial::kSwitcherAiGrammarDirector
																   : editorial::kSwitcherManual );
			entries_.push_back( std::move( entry ) );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( entries_.empty() )
			return;

		const double music01 = [&]() {
			if ( const auto it = frame.shown.find( "MusicIntensity01" ); it != frame.shown.end() )
				return std::clamp( it->second, 0., 1. );
			return 0.;
		}();
		const double trauma01 = [&]() {
			if ( const auto it = frame.shown.find( "CameraHandheldTrauma01" ); it != frame.shown.end() )
				return std::clamp( it->second, 0., 1. );
			return 0.;
		}();

		const simd_float3 camM =
			simd_make_float3( float( frame.cameraCm.x * 0.01 ), float( frame.cameraCm.y * 0.01 ),
							  float( frame.cameraCm.z * 0.01 ) );
		const simd_float3 subjM =
			simd_make_float3( float( frame.subjectCm.x * 0.01 ), float( frame.subjectCm.y * 0.01 ),
							  float( frame.subjectCm.z * 0.01 ) );

		for ( Entry& entry : entries_ ) {
			const DirectorEditorialDesc& d = entry.desc;
			const float axisRad = d.lineOfActionAxisDeg * editorial::kCinemaDegToRad;
			const simd_float3 axisDir = simd_make_float3( std::cos( axisRad ), std::sin( axisRad ), 0.f );
			const simd_float3 sideNormal = simd_make_float3( -axisDir.y, axisDir.x, 0.f );

			// Pair of staged focal subjects positioned along the authored 180-deg Line of Action.
			const float tensionNow =
				std::clamp( d.paceTension + float( 0.25 * music01 + 0.20 * trauma01 ), 0.f, 1.f );
			const float wave = 0.5f + 0.5f * std::sin( float( frame.seconds ) * ( 0.8f + 1.4f * tensionNow ) );
			const float salienceA = std::clamp( 0.35f + 0.60f * wave * ( 0.5f + 0.5f * tensionNow ), 0.f, 1.f );
			const float salienceB = std::clamp( 0.35f + 0.60f * ( 1.f - wave ) * ( 0.5f + 0.5f * tensionNow ), 0.f, 1.f );

			std::array<editorial::ActorStagePose, 2> actors{};
			actors[0].actorId = 1u;
			actors[0].worldPos = subjM - axisDir * 1.1f;
			actors[0].eyePos = actors[0].worldPos + simd_make_float3( 0.f, 0.f, 1.60f );
			actors[0].lookDir = axisDir;
			actors[0].headTopZ = actors[0].worldPos.z + 1.76f;
			actors[0].speakingWeight01 = salienceA;
			actors[0].threatWeight01 = float( trauma01 );

			actors[1].actorId = 2u;
			actors[1].worldPos = subjM + axisDir * 1.1f;
			actors[1].eyePos = actors[1].worldPos + simd_make_float3( 0.f, 0.f, 1.60f );
			actors[1].lookDir = -axisDir;
			actors[1].headTopZ = actors[1].worldPos.z + 1.76f;
			actors[1].speakingWeight01 = salienceB;
			actors[1].threatWeight01 = tensionNow * 0.6f;

			const simd_float3 midEye = ( actors[0].eyePos + actors[1].eyePos ) * 0.5f;
			const float focalMm = frame.cameraFocalLengthMm > 1. ? float( frame.cameraFocalLengthMm ) : 35.f;
			const float tStop = frame.cameraApertureFStop > 0.5 ? float( frame.cameraApertureFStop ) : 2.8f;

			// Rig 1: live stage camera (or wide establishing on compliant side).
			const simd_float3 rig1Pos =
				!frame.camera.empty() ? camM : ( midEye + sideNormal * 4.2f + simd_make_float3( 0.f, 0.f, 0.1f ) );
			const float sideSign =
				editorial::FilmGrammarAndEnsembleDpSolver::signedLineOfActionDistanceM(
					rig1Pos, actors[0].eyePos, actors[1].eyePos ) >= 0.f
					? 1.f
					: -1.f;
			const simd_float3 compliantSide = sideNormal * sideSign;

			const editorial::CinemaCameraPose rig1Pose =
				editorial::CinemaCameraPose::lookAt( rig1Pos, midEye, focalMm, 36.f, d.aspectRatio, tStop );
			const editorial::CinemaCameraPose rig2Pose = editorial::CinemaCameraPose::lookAt(
				actors[0].eyePos + compliantSide * 2.8f + axisDir * 2.6f, actors[0].eyePos, 55.f, 36.f, d.aspectRatio,
				2.0f );
			const editorial::CinemaCameraPose rig3Pose = editorial::CinemaCameraPose::lookAt(
				actors[1].eyePos + compliantSide * 2.8f - axisDir * 2.6f, actors[1].eyePos, 75.f, 36.f, d.aspectRatio,
				2.0f );

			auto& switcher = entry.engine->switcher();
			auto& grammar = entry.engine->grammarSolver();
			if ( !entry.initialized ) {
				(void)switcher.registerOrUpdateRig( 1u, "CamA_Wide", rig1Pose, editorial::kRigDollyOnRails, 1u, false );
				(void)switcher.registerOrUpdateRig( 2u, "CamB_CloseA", rig2Pose, editorial::kRigSteadicamIsoElastic, 1u,
													false );
				(void)switcher.registerOrUpdateRig( 3u, "CamC_CloseB", rig3Pose, editorial::kRigSteadicamIsoElastic, 2u,
													false );
				switcher.setInitialActiveRig( 1u );
				grammar.establishLineOfAction( rig1Pose, actors[0], actors[1] );
				entry.prevPose = rig1Pose;
				entry.activeRigId = 1u;
				entry.initialized = true;
			} else {
				(void)switcher.updateRigPose( 1u, rig1Pose );
				(void)switcher.updateRigPose( 2u, rig2Pose );
				(void)switcher.updateRigPose( 3u, rig3Pose );
			}

			// Pace-driven editorial cut scheduling respecting minShotSec & 180-deg grammar.
			const float effectiveHoldSec = std::max( d.minShotSec, d.minShotSec * ( 1.8f - 0.9f * tensionNow ) );
			if ( d.autoCut && frame.dt > 0.f ) {
				entry.holdSec += frame.dt;
				if ( entry.holdSec >= effectiveHoldSec ) {
					const uint32_t candidate =
						( salienceA > salienceB + 0.10f ) ? 2u : ( salienceB > salienceA + 0.10f ? 3u : 1u );
					if ( candidate != entry.activeRigId ) {
						const editorial::CinemaCameraPose& candPose =
							candidate == 1u ? rig1Pose : ( candidate == 2u ? rig2Pose : rig3Pose );
						const editorial::FilmGrammarAudit cutAudit =
							grammar.auditCut( entry.prevPose, candPose, actors[0], actors[1], actors );
						if ( !cutAudit.violates180Line ) {
							(void)switcher.requestCut( candidate, editorial::kCutHard );
						}
					}
				}
			}

			editorial::AutonomousDirectorFrameInput in{};
			in.dtSec = frame.dt > 0.f ? frame.dt : ( 1.f / 30.f );
			in.viewportAspect = d.aspectRatio;
			in.actors = actors;
			in.activeOperatorRig = editorial::kRigDollyOnRails;
			in.runEnsembleSolver = false;
			const editorial::AutonomousDirectorFrameOutput out = entry.engine->stepFrame( in );

			const uint32_t activeRig = out.switcherOutput.activeVideoRigId ? out.switcherOutput.activeVideoRigId : 1u;
			const editorial::CinemaCameraPose& curPose =
				activeRig == 1u ? rig1Pose : ( activeRig == 2u ? rig2Pose : rig3Pose );
			const editorial::FilmGrammarAudit axisAudit =
				grammar.auditCut( entry.prevPose, curPose, actors[0], actors[1], actors );

			if ( activeRig != entry.activeRigId ) {
				++entry.cutCount;
				entry.activeRigId = activeRig;
				entry.holdSec = 0.f;
				record.event( "cut", entry.id, "rig " + std::to_string( activeRig ) );
				if ( axisAudit.violates180Line )
					record.event( "axis", entry.id, "180-deg line crossed" );
			}
			entry.prevPose = curPose;

			const float peakSalience = std::max( salienceA, salienceB );
			record.value( entry.id, "cameraCutIndex", double( entry.cutCount ) );
			record.value( entry.id, "activeRigId", double( entry.activeRigId ) );
			record.value( entry.id, "compliant180", axisAudit.violates180Line ? 0. : 1. );
			record.value( entry.id, "signedLineDistanceM", axisAudit.signedLineDistanceM );
			record.value( entry.id, "grammarScore01", axisAudit.grammarScore01 );
			record.value( entry.id, "salience01", peakSalience );
			record.value( entry.id, "salienceA01", salienceA );
			record.value( entry.id, "salienceB01", salienceB );
			record.value( entry.id, "paceTension", tensionNow );
			record.value( entry.id, "shotHoldSec", entry.holdSec );
			record.value( entry.id, "focusPullerM", out.focusState.currentFocusM );
		}
	}

private:
	struct Entry {
		std::string id;
		DirectorEditorialDesc desc;
		std::unique_ptr<editorial::AutonomousDirectorAndMultiCamEditorialEngine> engine;
		editorial::CinemaCameraPose prevPose{};
		uint32_t activeRigId = 1u;
		uint32_t cutCount = 0u;
		float holdSec = 0.f;
		bool initialized = false;
	};

	editorial::AutonomousDirectorAndMultiCamEditorialConfig cfg_{};
	std::vector<Entry> entries_;
};

} // namespace orra::stage
