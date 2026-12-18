#pragma once

// Master Gaffer Grip & DI Color Finishing: backed by the engine's MasterGafferAndDiEngine.
// Evaluates closed-loop portrait lighting ratios (Rembrandt, Chiaroscuro, Butterfly, HighKey, Split),
// physical black duvetyne negative-fill solid-angle occlusion, and world-tracked 3D DI power windows.

#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace orra::stage {

namespace gaffer = ::engine::render::lighting::cinema_frontier;

enum class PortraitPreset : uint8_t {
	Rembrandt = 0,
	Chiaroscuro = 1,
	Butterfly = 2,
	HighKey = 3,
	Split = 4,
};

struct GafferRigDesc {
	PortraitPreset portraitPreset = PortraitPreset::Rembrandt;
	float keyLux = 160.f;
	float targetRatio = 0.f;
	float ceilingLux = 220.f;
	float ambientFillLux = 18.f;
	float keySideSign = 1.f;
	simd_float3 subjectOffsetCm{ 0.f, 0.f, 160.f };
};

struct GafferNegativeFillDesc {
	float widthM = 2.4f;
	float heightM = 2.4f;
	float distanceM = 1.2f;
	float reflectance = 0.04f;
	float azimuthDeg = -60.f;
	bool twoSided = true;
};

struct DiPowerWindowDesc {
	float centerX = 0.5f;
	float centerY = 0.5f;
	float radius = 0.25f;
	float softness = 0.25f;
	float exposureOffsetEv = 0.35f;
	float saturation = 1.10f;
	float contrastDelta = 0.0f;
	float tempShiftK = 0.0f;
	bool invertMask = false;
	bool trackSubject = true;
};

class GafferDi final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const gaffer::MasterGafferAndDiConfig& cfg ) {
		{
			GafferRigDesc usual{};
			usual.targetRatio = cfg.portraitSolver.rembrandtTargetRatio;
			Kind rig = Kind::of<GafferRigDesc>( "gaffer", "rig" );
			rig.rules = describe::rules( usual );
			kinds.push_back( std::move( rig )
								 .link( "subject", { "*" } )
								 .looks( "light", "fourth" )
								 .first( { "portraitPreset", "keyLux", "targetRatio", "ceilingLux" } ) );
		}
		{
			GafferNegativeFillDesc usual{};
			usual.distanceM = cfg.portraitSolver.defaultNegFillDistanceM;
			usual.widthM = cfg.portraitSolver.defaultNegFillHalfExtentM * 2.f;
			usual.heightM = cfg.portraitSolver.defaultNegFillHalfExtentM * 2.f;
			Kind neg = Kind::of<GafferNegativeFillDesc>( "gaffer", "negative_fill" );
			neg.rules = describe::rules( usual );
			kinds.push_back( std::move( neg )
								 .link( "rig", { "gaffer.rig" } )
								 .size( "widthM", "heightM", { .across = "tangentDir", .up = "bitangentDir" } )
								 .looks( "light", "quiet" )
								 .first( { "widthM", "heightM", "distanceM", "reflectance" } ) );
		}
		kinds.push_back( Kind::of<DiPowerWindowDesc>( "di", "power_window" )
							 .link( "subject", { "*" } )
							 .looks( "picture", "fifth" )
							 .first( { "centerX", "centerY", "radius", "softness", "exposureOffsetEv", "saturation" } ) );
	}

	void build( Setting& setting, Recorder& ) override {
		cfg_ = configured<gaffer::MasterGafferAndDiConfig>(
			setting, "Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing" );

		GafferRigDesc usualRig{};
		usualRig.targetRatio = cfg_.portraitSolver.rembrandtTargetRatio;
		GafferNegativeFillDesc usualNeg{};
		usualNeg.distanceM = cfg_.portraitSolver.defaultNegFillDistanceM;
		usualNeg.widthM = cfg_.portraitSolver.defaultNegFillHalfExtentM * 2.f;
		usualNeg.heightM = cfg_.portraitSolver.defaultNegFillHalfExtentM * 2.f;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "gaffer.rig" ) {
				const auto desc = made<GafferRigDesc>( item, setting.faults, {}, { "subject" }, usualRig );
				if ( !desc )
					continue;
				if ( desc->keyLux <= 0.f || desc->ceilingLux <= 0.f ) {
					setting.faults.push_back( { item.id, "keyLux", "keyLux and ceilingLux must be positive" } );
					continue;
				}
				rigs_.push_back( { item.id, std::string( item.values.at( "subject" ).string() ), *desc } );
			} else if ( item.kind == "gaffer.negative_fill" ) {
				const auto desc = made<GafferNegativeFillDesc>( item, setting.faults, {}, { "rig" }, usualNeg );
				if ( !desc )
					continue;
				if ( desc->widthM <= 0.05f || desc->heightM <= 0.05f || desc->distanceM <= 0.05f ) {
					setting.faults.push_back( { item.id, "widthM", "dimensions and distanceM must exceed 0.05 m" } );
					continue;
				}
				if ( desc->reflectance < 0.f || desc->reflectance > 1.f ) {
					setting.faults.push_back( { item.id, "reflectance", "must be 0 to 1" } );
					continue;
				}
				negFills_.push_back( { item.id, std::string( item.values.at( "rig" ).string() ), *desc } );
			} else if ( item.kind == "di.power_window" ) {
				const auto desc = made<DiPowerWindowDesc>( item, setting.faults, {}, { "subject" } );
				if ( !desc )
					continue;
				if ( desc->radius <= 1.e-3f ) {
					setting.faults.push_back( { item.id, "radius", "must be positive" } );
					continue;
				}
				windows_.push_back( { item.id, std::string( item.values.at( "subject" ).string() ), *desc } );
			}
		}

		if ( !rigs_.empty() || !negFills_.empty() || !windows_.empty() ) {
			gaffer::MasterGafferAndDiConfig hostCfg = cfg_;
			hostCfg.budgets.scopeWidth = 32u;
			hostCfg.budgets.scopeHeight = 16u;
			hostCfg.budgets.vectorscopeSize = 16u;
			hostCfg.budgets.maxDiPixels = 64u;
			hostCfg.budgets.maxGafferSamples = 64u;
			engine_.init( hostCfg );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( rigs_.empty() && negFills_.empty() && windows_.empty() )
			return;
		stepGaffer( frame, record );
		stepPowerWindows( frame, record );
	}

private:
	struct RigEntry {
		std::string id, subject;
		GafferRigDesc desc;
	};
	struct NegFillEntry {
		std::string id, rig;
		GafferNegativeFillDesc desc;
	};
	struct WindowEntry {
		std::string id, subject;
		DiPowerWindowDesc desc;
	};

	[[nodiscard]] static uint32_t styleOf( PortraitPreset preset ) noexcept {
		switch ( preset ) {
			case PortraitPreset::Rembrandt:
				return gaffer::kPortraitRembrandt;
			case PortraitPreset::Chiaroscuro:
				return gaffer::kPortraitChiaroscuro;
			case PortraitPreset::Butterfly:
				return gaffer::kPortraitButterfly;
			case PortraitPreset::HighKey:
				return gaffer::kPortraitHighKey;
			case PortraitPreset::Split:
				return gaffer::kPortraitSplit;
		}
		return gaffer::kPortraitRembrandt;
	}

	[[nodiscard]] static gaffer::MgdVec3 toM( V3 cm ) noexcept {
		return gaffer::mgdMakeVec3( float( cm.x * 0.01 ), float( cm.y * 0.01 ), float( cm.z * 0.01 ) );
	}

	[[nodiscard]] static V3 toCm( gaffer::MgdVec3 m ) noexcept {
		return V3{ double( m.x ) * 100., double( m.y ) * 100., double( m.z ) * 100. };
	}

	void stepGaffer( const Frame& frame, Recorder& record ) {
		if ( rigs_.empty() && negFills_.empty() )
			return;

		const double keyShowMult = [&]() {
			if ( const auto it = frame.shown.find( "LightingKeyDimmer01" ); it != frame.shown.end() )
				return std::max( it->second, 0.05 );
			return 1.;
		}();
		const double fillShowMult = [&]() {
			if ( const auto it = frame.shown.find( "LightingFillDimmer01" ); it != frame.shown.end() )
				return std::max( it->second, 0.05 );
			return 1.;
		}();

		const gaffer::MgdVec3 camPosM = toM( frame.cameraCm );

		// Evaluate every gaffer.rig with motivated ceiling & any attached gaffer.negative_fill floppies.
		for ( const RigEntry& rig : rigs_ ) {
			V3 subjBase = frame.subjectCm;
			if ( !rig.subject.empty() ) {
				if ( const auto found = frame.places.find( rig.subject ); found != frame.places.end() )
					subjBase = found->second;
			}
			const V3 headCm{ subjBase.x + rig.desc.subjectOffsetCm.x, subjBase.y + rig.desc.subjectOffsetCm.y,
							 subjBase.z + rig.desc.subjectOffsetCm.z };
			const gaffer::MgdVec3 headM = toM( headCm );
			const gaffer::MgdVec3 toCam = gaffer::mgdSub3( camPosM, headM );
			const gaffer::MgdVec3 subjFwd =
				gaffer::mgdNormalize3( gaffer::mgdMakeVec3( toCam.x, toCam.y, 0.f ), gaffer::mgdMakeVec3( 1.f, 0.f, 0.f ) );

			engine_.clearScene();

			// Place a motivated practical on the key side calibrated to hit ceilingLux at subjectHeadPos
			// without spilling flat front fill across the shadow cheek.
			const gaffer::MgdVec3 upWorld = gaffer::mgdMakeVec3( 0.f, 0.f, 1.f );
			const gaffer::MgdVec3 sideAxis =
				gaffer::mgdNormalize3( gaffer::mgdCross3( upWorld, subjFwd ), gaffer::mgdMakeVec3( 0.f, 1.f, 0.f ) );
			const float keySign = ( rig.desc.keySideSign >= 0.f ) ? 1.f : -1.f;
			const gaffer::MgdVec3 keySide = gaffer::mgdScale3( sideAxis, keySign );
			const float gain = std::max( cfg_.gaffer.practicalDarknessCeilingGain, 0.1f );
			const float neededPracticalLux = std::max( rig.desc.ceilingLux - cfg_.gaffer.darkRoomFloorLux, 1.f ) / gain;
			const float practDistM = 3.0f;
			const float rEff = std::max( cfg_.gaffer.minDistanceRegM, 0.25f );
			const float practCd = neededPracticalLux * ( practDistM * practDistM + rEff * rEff );
			const gaffer::MgdVec3 practDir = gaffer::mgdNormalize3(
				gaffer::mgdAdd3( gaffer::mgdAdd3( gaffer::mgdScale3( subjFwd, 0.25f ), gaffer::mgdScale3( keySide, 0.85f ) ),
								 gaffer::mgdScale3( upWorld, 0.46f ) ),
				keySide );
			const gaffer::MgdVec3 practPos = gaffer::mgdAdd3( headM, gaffer::mgdScale3( practDir, practDistM ) );
			(void)engine_.registerPractical( gaffer::makePracticalEmitter( practPos, practCd ) );

			// Attach negative-fill floppies bound to this rig (or unbound stage-wide floppies).
			for ( const NegFillEntry& nf : negFills_ ) {
				if ( !nf.rig.empty() && nf.rig != rig.id )
					continue;
				const float azRad = nf.desc.azimuthDeg * gaffer::kMgdDegToRad;
				const gaffer::MgdVec3 dir = gaffer::mgdNormalize3(
					gaffer::mgdAdd3( gaffer::mgdScale3( subjFwd, std::cos( azRad ) ),
									 gaffer::mgdScale3( sideAxis, std::sin( azRad ) ) ),
					gaffer::mgdScale3( sideAxis, -1.f ) );
				const gaffer::MgdVec3 pos = gaffer::mgdAdd3( headM, gaffer::mgdScale3( dir, nf.desc.distanceM ) );
				const float abs01 =
					std::clamp( 1.f - nf.desc.reflectance, 0.f, cfg_.gaffer.negativeFillAbsorptionLimit );
				(void)engine_.registerGripModifier( gaffer::makeGripNegativeFillFloppy(
					pos, gaffer::mgdScale3( dir, -1.f ),
					gaffer::mgdMakeVec2( nf.desc.widthM * 0.5f, nf.desc.heightM * 0.5f ), abs01, nf.desc.twoSided ) );
			}

			gaffer::PortraitGoalRequest req{};
			req.subjectHeadPos = headM;
			req.headRadiusM = 0.11f;
			req.subjectForward = subjFwd;
			req.targetKeyToFillRatio = rig.desc.targetRatio;
			req.cameraPos = camPosM;
			req.ambientFillLux = float( rig.desc.ambientFillLux * fillShowMult );
			req.style = styleOf( rig.desc.portraitPreset );
			req.keySideSign = rig.desc.keySideSign;
			req.desiredKeyLux = float( rig.desc.keyLux * keyShowMult );

			const gaffer::PortraitGoalSolution sol = engine_.solvePortraitLightingGoal( req, float( frame.seconds ) );
			record.value( rig.id, "achievedKeyLux", sol.achievedKeyLux );
			record.value( rig.id, "achievedFillLux", sol.achievedFillLux );
			record.value( rig.id, "achievedKeyToFillRatio", sol.achievedKeyToFillRatio );
			record.value( rig.id, "targetKeyToFillRatio", sol.targetKeyToFillRatio );
			record.value( rig.id, "keyCandela", sol.keyCandela );
			record.value( rig.id, "fillCandela", sol.fillCandela );
			record.value( rig.id, "rimCandela", sol.rimCandela );
			record.value( rig.id, "negFillAbsorption01", sol.negFillAbsorption01 );
			record.value( rig.id, "motivatedCeilingLux", sol.motivatedCeilingLux );
			record.value( rig.id, "relativeRatioError", sol.relativeRatioError );
			record.value( rig.id, "converged", double( sol.converged ) );
			record.place( rig.id, "keyPositionCm", toCm( sol.keyLightPos ) );
			record.place( rig.id, "fillPositionCm", toCm( sol.fillLightPos ) );
			record.place( rig.id, "rimPositionCm", toCm( sol.rimLightPos ) );

			if ( frame.index == 0u && !record.shaped( rig.id ) ) {
				Shape rays{ "segments", "first", {} };
				rays.points.push_back( toCm( sol.keyLightPos ) );
				rays.points.push_back( headCm );
				rays.points.push_back( toCm( sol.fillLightPos ) );
				rays.points.push_back( headCm );
				rays.points.push_back( toCm( sol.rimLightPos ) );
				rays.points.push_back( headCm );
				record.shape( rig.id, std::move( rays ) );
			}
		}

		// Evaluate each gaffer.negative_fill directly via analytical solid-angle occlusion & contrast deepening.
		for ( const NegFillEntry& nf : negFills_ ) {
			const float baseKeyLux = !rigs_.empty() ? float( rigs_.front().desc.keyLux * keyShowMult ) : 160.f;
			const float baseAmbientLux = !rigs_.empty() ? float( rigs_.front().desc.ambientFillLux * fillShowMult ) : 24.f;
			const V3 headCm{ frame.subjectCm.x, frame.subjectCm.y, frame.subjectCm.z + 160. };
			const gaffer::MgdVec3 headM = toM( headCm );
			const gaffer::MgdVec3 toCam = gaffer::mgdSub3( camPosM, headM );
			const gaffer::MgdVec3 subjFwd =
				gaffer::mgdNormalize3( gaffer::mgdMakeVec3( toCam.x, toCam.y, 0.f ), gaffer::mgdMakeVec3( 1.f, 0.f, 0.f ) );
			const gaffer::MgdVec3 sideAxis = gaffer::mgdNormalize3(
				gaffer::mgdCross3( gaffer::mgdMakeVec3( 0.f, 0.f, 1.f ), subjFwd ), gaffer::mgdMakeVec3( 0.f, 1.f, 0.f ) );
			const float azRad = nf.desc.azimuthDeg * gaffer::kMgdDegToRad;
			const gaffer::MgdVec3 dir = gaffer::mgdNormalize3(
				gaffer::mgdAdd3( gaffer::mgdScale3( subjFwd, std::cos( azRad ) ),
								 gaffer::mgdScale3( sideAxis, std::sin( azRad ) ) ),
				gaffer::mgdScale3( sideAxis, -1.f ) );
			const gaffer::MgdVec3 flagPosM = gaffer::mgdAdd3( headM, gaffer::mgdScale3( dir, nf.desc.distanceM ) );
			const float abs01 =
				std::clamp( 1.f - nf.desc.reflectance, 0.f, cfg_.gaffer.negativeFillAbsorptionLimit );
			const gaffer::GripHardwareModifierGpu floppy = gaffer::makeGripNegativeFillFloppy(
				flagPosM, gaffer::mgdScale3( dir, -1.f ),
				gaffer::mgdMakeVec2( nf.desc.widthM * 0.5f, nf.desc.heightM * 0.5f ), abs01, nf.desc.twoSided );

			const gaffer::MgdVec3 fillCheekPos = gaffer::mgdAdd3( headM, gaffer::mgdScale3( dir, 0.11f ) );
			const float occ01 =
				gaffer::mgdEvalNegativeFillFormFactor( fillCheekPos, dir, floppy ) * abs01;

			engine_.clearScene();
			gaffer::GafferSurfaceSampleGpu fillProbe{};
			fillProbe.worldPos = fillCheekPos;
			fillProbe.normal = dir;
			fillProbe.ambientFillLux = baseAmbientLux;
			fillProbe.viewDir = subjFwd;
			const gaffer::GafferSurfaceLightingResultGpu beforeRes =
				engine_.evalGafferSurfaceSingleCpu( fillProbe, float( frame.seconds ), false );
			(void)engine_.registerGripModifier( floppy );
			const gaffer::GafferSurfaceLightingResultGpu afterRes =
				engine_.evalGafferSurfaceSingleCpu( fillProbe, float( frame.seconds ), false );

			const double ambBefore = std::max( double( beforeRes.totalIlluminanceLux ), 1.e-3 );
			const double ambAfter = std::max( double( afterRes.totalIlluminanceLux ), 1.e-3 );
			const double baseContrast = ( double( baseKeyLux ) + ambBefore ) / ambBefore;
			const double deepenedContrast = ( double( baseKeyLux ) + ambAfter ) / ambAfter;

			record.value( nf.id, "fillOcclusion01", std::max( double( occ01 ), double( afterRes.negativeFillOcclusion01 ) ) );
			record.value( nf.id, "absorption01", abs01 );
			record.value( nf.id, "ambientLuxBefore", ambBefore );
			record.value( nf.id, "ambientLuxAfter", ambAfter );
			record.value( nf.id, "baseContrastRatio", baseContrast );
			record.value( nf.id, "deepenedContrastRatio", deepenedContrast );
			record.value( nf.id, "contrastGainRatio", deepenedContrast / std::max( baseContrast, 1.e-4 ) );
			record.place( nf.id, "positionCm", toCm( flagPosM ) );
			gaffer::MgdVec3 fn{}, ft{}, fb{};
			gaffer::mgdBuildGripFrame( floppy, fn, ft, fb );
			record.place( nf.id, "tangentDir", V3{ ft.x, ft.y, ft.z } );
			record.place( nf.id, "bitangentDir", V3{ fb.x, fb.y, fb.z } );

			if ( frame.index == 0u && !record.shaped( nf.id ) ) {
				const float hx = nf.desc.widthM * 0.5f;
				const float hy = nf.desc.heightM * 0.5f;
				const auto corner = [&]( float sx, float sy ) {
					return toCm( gaffer::mgdAdd3( flagPosM,
												  gaffer::mgdAdd3( gaffer::mgdScale3( ft, sx * hx ),
																   gaffer::mgdScale3( fb, sy * hy ) ) ) );
				};
				Shape rect{ "line", "quiet",
							{ corner( -1.f, -1.f ), corner( 1.f, -1.f ), corner( 1.f, 1.f ), corner( -1.f, 1.f ),
							  corner( -1.f, -1.f ) } };
				record.shape( nf.id, std::move( rect ) );
			}
		}
	}

	void stepPowerWindows( const Frame& frame, Recorder& record ) {
		if ( windows_.empty() )
			return;

		double showExpEv = 0.;
		if ( const auto it = frame.shown.find( "CameraExposureBiasEv" ); it != frame.shown.end() )
			showExpEv = it->second;
		double keyDim = 1.;
		if ( const auto it = frame.shown.find( "LightingKeyDimmer01" ); it != frame.shown.end() )
			keyDim = std::max( it->second, 0.01 );

		const float baseLin = float( 0.18 * keyDim * std::exp2( showExpEv ) );

		for ( const WindowEntry& entry : windows_ ) {
			const DiPowerWindowDesc& d = entry.desc;
			V3 targetCm = frame.subjectCm;
			if ( !entry.subject.empty() ) {
				if ( const auto found = frame.places.find( entry.subject ); found != frame.places.end() )
					targetCm = found->second;
			}
			const gaffer::MgdVec3 anchorM = d.trackSubject
												? gaffer::mgdMakeVec3( float( targetCm.x * 0.01 ), float( targetCm.y * 0.01 ),
																	   float( targetCm.z * 0.01 ) + 1.5f )
												: gaffer::mgdMakeVec3( 0.f, 0.f, 1.5f );
			// Offset window center in meters relative to anchor using (centerX - 0.5, centerY - 0.5).
			const gaffer::MgdVec3 winCenter = gaffer::mgdAdd3(
				anchorM, gaffer::mgdMakeVec3( ( d.centerX - 0.5f ) * 4.0f, ( d.centerY - 0.5f ) * 4.0f, 0.f ) );
			const float radM = std::max( d.radius * 4.0f, 0.05f );
			const gaffer::PowerWindow3DGpu win = gaffer::makePowerWindow3D(
				winCenter, gaffer::mgdMakeVec3( radM, radM, radM ), d.softness, d.exposureOffsetEv, d.contrastDelta,
				d.saturation - 1.0f, d.tempShiftK, d.invertMask );

			engine_.clearPowerWindows();
			(void)engine_.registerPowerWindow3D( win );

			const gaffer::DiGradeUniforms u = gaffer::makeNeutralDiGradeUniforms( cfg_, 16u, 16u );

			// Probe right at window center and at 75% radius edge for softness verification.
			const gaffer::MgdVec3 edgePos = gaffer::mgdAdd3( winCenter, gaffer::mgdMakeVec3( radM * 0.75f, 0.f, 0.f ) );
			const float centerMask = gaffer::mgdEvalPowerWindow3DMask( win, winCenter );
			const float edgeMask = gaffer::mgdEvalPowerWindow3DMask( win, edgePos );
			const float subjectMask = gaffer::mgdEvalPowerWindow3DMask( win, anchorM );

			gaffer::DiPixelInputGpu pxIn{};
			pxIn.sceneLinearRgb = gaffer::mgdMakeVec3( baseLin * 1.08f, baseLin * 0.96f, baseLin * 0.86f );
			pxIn.alphaOrMask = 1.f;
			pxIn.worldPos = anchorM;
			pxIn.pixelFlags = gaffer::kDiPixelFlagHasWorldPos;

			const gaffer::DiPixelOutputGpu graded = engine_.evalDiPixelSingleCpu( pxIn, u );
			engine_.clearPowerWindows();
			const gaffer::DiPixelOutputGpu baseline = engine_.evalDiPixelSingleCpu( pxIn, u );

			record.value( entry.id, "windowMask01", subjectMask );
			record.value( entry.id, "centerMask01", centerMask );
			record.value( entry.id, "edgeMask01", edgeMask );
			record.value( entry.id, "lumaIre", graded.lumaIre );
			record.value( entry.id, "baselineLumaIre", baseline.lumaIre );
			record.value( entry.id, "ireDelta", double( graded.lumaIre ) - double( baseline.lumaIre ) );
			record.value( entry.id, "gradedR", graded.gradedLinearRgb.x );
			record.value( entry.id, "gradedG", graded.gradedLinearRgb.y );
			record.value( entry.id, "gradedB", graded.gradedLinearRgb.z );
			record.value( entry.id, "clippedHighlight",
						  ( graded.diagFlags & gaffer::kDiDiagClippedHighlight ) != 0u ? 1. : 0. );
			record.value( entry.id, "crushedShadow",
						  ( graded.diagFlags & gaffer::kDiDiagCrushedShadow ) != 0u ? 1. : 0. );
			record.value( entry.id, "skinToneInRange",
						  ( graded.diagFlags & gaffer::kDiDiagFalseColorSkinTone ) != 0u ? 1. : 0. );
			record.place( entry.id, "positionCm", toCm( winCenter ) );
		}
	}

	gaffer::MasterGafferAndDiConfig cfg_{};
	gaffer::MasterGafferAndDiEngine engine_{};
	std::vector<RigEntry> rigs_;
	std::vector<NegFillEntry> negFills_;
	std::vector<WindowEntry> windows_;
};

} // namespace orra::stage
