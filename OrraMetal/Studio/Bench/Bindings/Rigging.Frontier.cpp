// Rigging, Frontier: anatomical joints solved from bone and tissue, and a body that physics drives toward its animation.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace engine::rigging::frontier;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;
namespace fx = engine::fx;

namespace {

constexpr float pi = std::numbers::pi_v<float>;

// --- The shoulder over the ribcage -----------------------------------------------------------------------

// What ShoulderRigResult says, without the rotations it hands a skeleton.
struct Shoulder {
	float glenohumeralAngleDeg = 0.f, scapulothoracicAngleDeg = 0.f;
	float clavicleElevationDeg = 0.f, clavicleProtractionDeg = 0.f, claviclePosteriorRollDeg = 0.f;
	V3 scapulaAnchorChestCm{}, scapulaSurfaceNormal{};
	float ellipsoidSignedErrorCm = 0.f;
};

// --- The foot ----------------------------------------------------------------------------------------------

// FootRollInput, whose `demiPointeAngleDeg` is given here by what the header's comment calls it: the angle the foot
// breaks at the heads of the metatarsals when the heel rises.
struct Foot {
	float metatarsalBreakDeg = 30.f, heelStrikePitchDeg = 0.f, loadFraction01 = .9f;
	// The test's sloped ground. The solver makes it a unit vector itself.
	V3 groundNormal{ 0.f, .22f, .975f };
	bool isRightFoot = true;
	FootGeometrySpec geom;
};

struct Rolled {
	V3 anklePosCm{}, heelPosCm{}, archPosCm{}, metatarsalPosCm{}, toeTipPosCm{};
	float archHeightCm = 0.f, anklePronationDeg = 0.f, toeSplayDeg = 0.f;
};

[[nodiscard]] FootRollResult rolled( const AnatomicalSkeletonRig& rig, const Foot& in ) {
	FootRollInput roll;
	roll.geom = in.geom;
	roll.groundNormal = in.groundNormal;
	roll.demiPointeAngleDeg = in.metatarsalBreakDeg;
	roll.heelStrikePitchDeg = in.heelStrikePitchDeg;
	roll.loadFraction01 = in.loadFraction01;
	roll.isRightFoot = in.isRightFoot;
	return rig.solveFootArchAndMetatarsalRoll( roll );
}

// --- The hand ----------------------------------------------------------------------------------------------

// CarpalHandInput with one drive for the index finger and one shared by the other three, as the engine's test
// drives them.
struct Hand {
	bool isRightHand = true;
	float carpalCupping01 = .85f, thumbOpposition01 = 1.f, pinchToIndex01 = 1.f;
	float thumbMcpFlexDeg = 10.f, thumbIpFlexDeg = 10.f;
	float indexMcpFlexDeg = 42.f, indexPipFlexDeg = 54.f, fingerMcpFlexDeg = 35.f, fingerPipFlexDeg = 60.f;
};

struct Grip {
	float thumbToIndexTipDistCm = 0.f;
	float ringMetacarpalCupDeg = 0.f, pinkyMetacarpalCupDeg = 0.f;
	float thumbCmcFlexDeg = 0.f, thumbCmcAbductDeg = 0.f, thumbCmcPronateDeg = 0.f;
	float middlePipFlexDeg = 0.f, middleDipFlexDeg = 0.f;
	V3 thumbTipPosCm{}, indexTipPosCm{};
};

[[nodiscard]] CarpalHandResult gripped( const AnatomicalSkeletonRig& rig, const Hand& in ) {
	CarpalHandInput hand;
	hand.isRightHand = in.isRightHand;
	hand.carpalCupping01 = in.carpalCupping01;
	hand.thumbOpposition01 = in.thumbOpposition01;
	hand.pinchToIndex01 = in.pinchToIndex01;
	hand.thumbMcpFlexDeg = in.thumbMcpFlexDeg;
	hand.thumbIpFlexDeg = in.thumbIpFlexDeg;
	hand.fingers[0] = FingerDriveSpec{ in.indexMcpFlexDeg, 0.f, in.indexPipFlexDeg, 0.f };
	for ( size_t finger = 1; finger < 4; ++finger )
		hand.fingers[finger] = FingerDriveSpec{ in.fingerMcpFlexDeg, 0.f, in.fingerPipFlexDeg, 0.f };
	return rig.solveCarpalHandAndFingers( hand );
}

// --- A body driven toward its animation --------------------------------------------------------------------

struct Blow {
	// A lateral blow to the chest, again every so many seconds, at a height above the chest's link.
	float firstStrikeSec = .5f, strikeEverySec = 2.f;
	V3 impulseNs{ 0.f, 22.f, 0.f }, offsetCm{ 0.f, 0.f, 8.f };
	// The strength the motors have left, as fatigue lowers it.
	float effortScale01 = 1.f;
	// The left leg walks in the animation, as in the engine's test.
	float gaitHz = 1.6f;
};

struct Recoil {
	float chestDeflectionDeg = 0.f, headDeflectionDeg = 0.f;
	float maxJointDeflectionRad = 0.f, maxAppliedTorqueNm = 0.f, kineticEnergyJ = 0.f;
	double maxJointSeparationM = 0.;
	bool allFinite = true;
	float leftShinDriftCm = 0.f;
	bool struck = false;
};

// The engine's own generic biped, with motors on its spine and head as the engine's test fits them, while its legs
// stay with the animation.
struct Ragdoll {
	BuiltRigAsset biped;
	PoweredAnimationRig rig;
	PoseBuffer animated, driven;
	uint32_t chestLink = 0, headLink = 0;

	Ragdoll( const PoweredAnimationRigConfig& config, BuiltRigAsset built ) : biped( std::move( built ) ), rig( config ) {
		animated.resize( biped.skeleton.boneCount() );
		driven.resize( biped.skeleton.boneCount() );
	}

	[[nodiscard]] std::vector<PoweredBoneMotorSpec> motors() {
		std::vector<PoweredBoneMotorSpec> specs;
		const auto add = [&]( uint32_t bone, int32_t parent, feather::ArticulationJointType joint, float massKg, float lengthCm,
							  float radiusCm, float kp, float kd, float maxTorqueNm ) {
			PoweredBoneMotorSpec spec;
			spec.boneIndex = bone;
			spec.parentLinkIndex = parent;
			spec.jointType = joint;
			spec.massKg = massKg;
			spec.lengthCm = lengthCm;
			spec.radiusCm = radiusCm;
			spec.comOffsetLocalCm = V3{ 0.f, 0.f, lengthCm * .5f };
			spec.kpNmPerRad = kp;
			spec.kdNmSecPerRad = kd;
			spec.maxMuscleTorqueNm = maxTorqueNm;
			spec.physicsBlendWeight = joint == feather::ArticulationJointType::Fixed ? 0.f : 1.f;
			spec.limitMinRad = -1.25f;
			spec.limitMaxRad = 1.25f;
			if ( joint != feather::ArticulationJointType::Fixed )
				spec.gravityCompWeight = .92f;
			specs.push_back( spec );
			return int32_t( specs.size() - 1 );
		};
		int32_t link = add( uint32_t( biped.pelvisBone ), -1, feather::ArticulationJointType::Fixed, 12.f, 18.f, 13.f, 0.f, 0.f, 0.f );
		for ( const uint32_t bone : biped.spineBones ) {
			link = add( bone, link, feather::ArticulationJointType::Spherical, 5.5f, 12.5f, 11.f, 340.f, 54.f, 220.f );
			if ( int32_t( bone ) == biped.chestBone )
				chestLink = uint32_t( link );
		}
		headLink = uint32_t( add( uint32_t( biped.headBone ), link, feather::ArticulationJointType::Spherical, 4.5f, 15.f, 9.5f, 95.f,
								  16.f, 55.f ) );
		return specs;
	}

	Recoil step( const Blow& in, const Moment& now ) {
		const uint32_t thigh = uint32_t( biped.legs[0].thigh ), shin = uint32_t( biped.legs[0].shin );
		const float phase = 2.f * pi * in.gaitHz * float( now.seconds );
		animated.setBindPose( biped.skeleton );
		animated.setLocal( thigh, animated.localPos( thigh ),
						   engine::animation::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, .45f * std::sin( phase ) ) );
		animated.setLocal( shin, animated.localPos( shin ),
						   engine::animation::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, std::max( 0.f, .65f * std::sin( phase + .6f ) ) ) );
		engine::animation::computeModelSpaceFK( biped.skeleton, animated );

		Recoil out;
		if ( in.strikeEverySec > 0.f ) {
			// The first strike time at or after the start of this step.
			const double count = std::max( 0., std::ceil( ( now.seconds - in.firstStrikeSec ) / in.strikeEverySec ) );
			const double at = in.firstStrikeSec + count * in.strikeEverySec;
			out.struck = at >= now.seconds && at < now.seconds + now.dt;
		}
		if ( out.struck )
			rig.applyStrikeImpulse( chestLink, in.impulseNs, in.offsetCm );
		rig.setGlobalEffortScale( in.effortScale01 );
		const PoweredStepTelemetry told = rig.step( biped.skeleton, animated, float( now.dt ), driven );
		const auto deflection = [&]( int32_t bone ) {
			return engine::animation::quatAngleBetween( animated.modelRot( uint32_t( bone ) ), driven.modelRot( uint32_t( bone ) ) ) *
				   kAnatRadToDeg;
		};
		out.chestDeflectionDeg = deflection( biped.chestBone );
		out.headDeflectionDeg = deflection( biped.headBone );
		out.maxJointDeflectionRad = told.maxJointDeflectionRad;
		out.maxAppliedTorqueNm = told.maxAppliedTorqueNm;
		out.kineticEnergyJ = told.kineticEnergyJ;
		out.maxJointSeparationM = told.maxJointSeparationM;
		out.allFinite = told.allFinite;
		out.leftShinDriftCm = simd_length( driven.modelPos( shin ) - animated.modelPos( shin ) );
		return out;
	}
};

// Seen from the front, the body's left to the right of the page and up the page.
void drawBiped( Figure& figure, const BuiltRigAsset& biped, const PoseBuffer& pose, std::string_view tone ) {
	const auto at = [&]( int32_t bone ) { return Point{ pose.modelPos( uint32_t( bone ) ).y, pose.modelPos( uint32_t( bone ) ).z }; };
	std::vector<Point> spine{ at( biped.pelvisBone ) };
	for ( const uint32_t bone : biped.spineBones )
		spine.push_back( at( int32_t( bone ) ) );
	spine.push_back( at( biped.headBone ) );
	figure.line( tone, spine );
	for ( const SemanticLimbHandles& arm : biped.arms ) {
		std::vector<Point> chain;
		for ( const int32_t bone : { arm.clavicle, arm.humerus, arm.forearm, arm.hand } )
			if ( bone >= 0 )
				chain.push_back( at( bone ) );
		figure.line( tone, chain );
	}
	for ( const SemanticLegHandles& leg : biped.legs ) {
		std::vector<Point> chain{ at( biped.pelvisBone ) };
		for ( const int32_t bone : { leg.thigh, leg.shin, leg.ankle, leg.ball, leg.toe } )
			if ( bone >= 0 )
				chain.push_back( at( bone ) );
		figure.line( tone, chain );
	}
}

// --- The face ------------------------------------------------------------------------------------------------

// The action units moved here, by their FACS numbers, and where the eyes are sent.
struct Expression {
	// AU6, more on one side than the other as in the engine's test.
	float cheekRaiserLeft01 = 0.f, cheekRaiserRight01 = 0.f;
	// AU12, AU5, AU24 and AU26.
	float lipCornerPuller01 = 0.f, upperLidRaiser01 = 0.f, lipPressor01 = 0.f, jawDrop01 = 0.f;
	float bilabialClosure01 = 0.f;
	float gazeYawDeg = 0.f, gazePitchDeg = 0.f;
	bool blink = false, restingMicroSaccades = false, spontaneousBlink = false;
};

struct Expressed {
	float eyePitchDeg = 0.f, eyeYawDeg = 0.f;
	float upperLidAngleDegLeft = 0.f, lowerLidAngleDegLeft = 0.f, lowerLidAngleDegRight = 0.f, blinkWeightLeft = 0.f;
	bool scleraClipDetected = false;
	// The solved channels: the lower lid the cheek lifts, the wide eye it overrides, and the AU6 x AU12 combination.
	float lowerLidRaiseLeft01 = 0.f, lowerLidRaiseRight01 = 0.f, upperLidRaiserLeft01 = 0.f;
	float cheekLipComboLeft01 = 0.f, cheekLipComboRight01 = 0.f;
	float lipSealCenter01 = 0.f, effectiveLipSeparation01 = 0.f, stickyPopImpulse01 = 0.f, jawPitchRad = 0.f;
};

struct Face {
	FacialRigSystem rig;
	FacialControlInput control;
	FacialRigOutput out;

	explicit Face( const FacialRigSystemConfig& config ) : rig( config ), control( rig.makeInput() ), out( rig.makeOutput() ) {
		rig.reset();
	}

	Expressed step( const Expression& in, float dt ) {
		control.clearAus();
		control.setBilateral( FacsActionUnit::AU6_CheekRaiser, in.cheekRaiserLeft01, in.cheekRaiserRight01 );
		control.setSymmetric( FacsActionUnit::AU12_LipCornerPuller, in.lipCornerPuller01 );
		control.setSymmetric( FacsActionUnit::AU5_UpperLidRaiser, in.upperLidRaiser01 );
		control.setSymmetric( FacsActionUnit::AU24_LipPressor, in.lipPressor01 );
		control.setSymmetric( FacsActionUnit::AU26_JawDrop, in.jawDrop01 );
		control.bilabialClosureCmd = in.bilabialClosure01;
		control.targetGazeYawDeg = in.gazeYawDeg;
		control.targetGazePitchDeg = in.gazePitchDeg;
		control.triggerManualBlink = in.blink;
		control.enableRestingMicroSaccades = in.restingMicroSaccades;
		control.enableSpontaneousBlink = in.spontaneousBlink;
		rig.evaluate( control, dt, out );
		const auto left = [&]( FacsActionUnit unit ) { return out.solvedLeft[size_t( unit )]; };
		return { out.eyePitchDeg,
				 out.eyeYawDeg,
				 out.upperLidAngleDegLeft,
				 out.lowerLidAngleDegLeft,
				 out.lowerLidAngleDegRight,
				 out.blinkWeightLeft,
				 out.scleraClipDetected,
				 left( FacsActionUnit::LowerLidRaise ),
				 out.solvedRight[size_t( FacsActionUnit::LowerLidRaise )],
				 left( FacsActionUnit::AU5_UpperLidRaiser ),
				 out.comboLeft[0],
				 out.comboRight[0],
				 out.lipSealCenter01,
				 out.effectiveLipSeparation01,
				 out.stickyPopImpulse01,
				 out.jawPitchRad };
	}
};

// A vowel as the engine's test makes one: a voice's fundamental and two formants, in blocks of 16 ms.
struct Vowel {
	float fundamentalHz = 180.f, firstFormantHz = 760.f, secondFormantHz = 1220.f;
	float fundamentalLevel = .2f, firstFormantLevel = .55f, secondFormantLevel = .3f;
	float exertion01 = .2f;
};

// AudioFormantFeatures with the visemes it drives first.
struct Visemes {
	float jawOpenViseme = 0.f, lipRoundViseme = 0.f, lipSpreadViseme = 0.f, tongueElevateViseme = 0.f;
	float bilabialClosureViseme = 0.f, nostrilFlare = 0.f;
	float f1Hz = 0.f, f2Hz = 0.f, f1Energy = 0.f, f2Energy = 0.f, rmsEnergy = 0.f, voiceEnvelope01 = 0.f, zeroCrossingRate = 0.f;
};

// --- Tissue learned from examples ----------------------------------------------------------------------------

// The engine test's sleeve of tissue: 32 columns of 48 vertices round a cylinder 4.5 cm across and 30 cm long, and
// its six pose features.
constexpr uint32_t tissueColumns = 32, tissueRows = 48, tissueVertices = tissueColumns * tissueRows, poseFeatures = 6;
constexpr float tissueRadiusCm = 4.5f, tissueLengthCm = 30.f;

[[nodiscard]] V3 restVertex( uint32_t vertex ) {
	const float along = float( vertex % tissueRows ) / float( tissueRows - 1 );
	const float turn = 2.f * pi * float( vertex / tissueRows ) / float( tissueColumns );
	return { tissueRadiusCm * std::cos( turn ), tissueRadiusCm * std::sin( turn ), along * tissueLengthCm };
}

// What the engine's test teaches the deformer: a belly that bulges with flexion, a slide near the top with elevation
// and twist, and a crease that folds near the bottom. It is the examples the engine learns from, as the test writes them.
[[nodiscard]] V3 testTissueField( const std::array<float, poseFeatures>& f, uint32_t vertex ) {
	const V3 p = restVertex( vertex );
	const float height = p.z / tissueLengthCm, around = std::atan2( p.y, p.x );
	const float belly = std::exp( -( ( height - .55f ) * ( height - .55f ) ) / .045f ) * std::max( 0.f, std::cos( around ) );
	const float flex = std::max( 0.f, f[0] ) * std::max( 0.f, f[0] ) * 1.45f;
	const float slide = std::exp( -( ( height - .85f ) * ( height - .85f ) ) / .03f );
	const float slideDrive = std::sin( f[1] ) * .95f + .35f * f[2] * std::cos( f[0] );
	const float crease = std::exp( -( ( height - .22f ) * ( height - .22f ) ) / .02f ) * std::sin( 2.f * around );
	const float creaseDrive = ( f[0] * f[3] + .5f * f[4] ) * .65f + .25f * std::tanh( f[5] );
	const V3 outward = engine::rigging::ik_math::safeNormalize( V3{ p.x, p.y, 0.f }, V3{ 1.f, 0.f, 0.f } );
	return outward * ( belly * flex + slide * slideDrive * .55f ) + V3{ 0.f, 0.f, slide * slideDrive * .45f } +
		   V3{ -outward.y, outward.x, .4f } * ( crease * creaseDrive );
}

struct Training {
	uint32_t trainingPoses = 80, hiddenUnits = 48, pcaModes = 10;
};

// The six features of the test's examples: flexion from 0 to 1.4, the others from -1 to 1.
struct ArmPose {
	float flexion = .9f, elevation = .5f, twist = 0.f, creaseA = 0.f, creaseB = 0.f, creaseC = 0.f;
	[[nodiscard]] std::array<float, poseFeatures> features() const { return { flexion, elevation, twist, creaseA, creaseB, creaseC }; }
};

struct Tissue {
	NeuralTissueAsset asset;
	NeuralTissueFitMetrics fitted;
	NeuralTissueDeformer deformer;
};

// The front of the sleeve, from its lower end up: what the deformer moves each vertex out by, and the examples' own.
struct Bulged {
	float bellyBulgeCm = 0.f, bellyFieldCm = 0.f;
	std::vector<float> frontBulgeCm, frontFieldCm;
};

[[nodiscard]] std::vector<NeuralVec4> deformed( const Tissue& made, const ArmPose& in ) {
	NeuralTissueWorkspace workspace;
	workspace.prepare( made.asset );
	std::vector<NeuralVec4> out( tissueVertices );
	const std::array<float, poseFeatures> features = in.features();
	made.deformer.evaluateCpu( made.asset, features, workspace, out, 1.f );
	return out;
}

// --- Skin over a twisting forearm and a bending elbow ---------------------------------------------------------

struct Skin {
	GpuSkinningMicroDeformSystem system;
	std::vector<GpuSkinVertexInput> vertices;
	std::vector<GpuSkinVertexEdgeCorr> edges;
};

// A cylinder of rings along +Z, each vertex weighted between two bones, its neighbours along and around it.
// `contact` gives the regions of the engine's elbow test: the upper arm above 4 cm, the forearm below -4 cm.
[[nodiscard]] Skin cylinder( const GpuSkinningAndMicroDeformConfig& config, uint32_t rings, uint32_t around, float radiusCm,
							 float lowestCm, float spacingCm, bool contact ) {
	Skin out{ GpuSkinningMicroDeformSystem( config ), std::vector<GpuSkinVertexInput>( rings * around ),
			  std::vector<GpuSkinVertexEdgeCorr>( rings * around ) };
	for ( uint32_t ring = 0; ring < rings; ++ring ) {
		const float z = lowestCm + float( ring ) * spacingCm;
		// The twist test blends from the first bone to the second along its length; the elbow across its crease.
		const float second = contact ? std::clamp( ( 4.f - z ) / 8.f, 0.f, 1.f ) : float( ring ) / float( rings - 1 );
		const uint16_t bones[4] = { 0u, 1u, 0u, 0u };
		const float weights[4] = { 1.f - second, second, 0.f, 0.f };
		for ( uint32_t step = 0; step < around; ++step ) {
			const float turn = 2.f * pi * float( step ) / float( around );
			const uint32_t vertex = ring * around + step;
			out.vertices[vertex].posAndDqsWeight = SkinVec4{ radiusCm * std::cos( turn ), radiusCm * std::sin( turn ), z, 1.f };
			out.vertices[vertex].normAndThickness = SkinVec4{ std::cos( turn ), std::sin( turn ), 0.f, contact ? 2.5f : 2.f };
			out.vertices[vertex].packedSkin = GpuSkinningMicroDeformSystem::packSkinInfluences( bones, weights );
			GpuSkinVertexEdgeCorr& edge = out.edges[vertex];
			if ( contact ) {
				edge.neighborA = ring > 0 ? ( ring - 1 ) * around + step : kGpuSkinInvalidNeighbor;
				edge.neighborB = ring + 1 < rings ? ( ring + 1 ) * around + step : kGpuSkinInvalidNeighbor;
				edge.restLenA = edge.restLenB = spacingCm;
				edge.contactRegionId = z > 4.f ? 1u : ( z < -4.f ? 2u : 0u );
				edge.bulgeCompliance = 1.f;
			} else {
				edge.neighborA = ring * around + ( step + 1 ) % around;
				edge.neighborB = ring + 1 < rings ? ( ring + 1 ) * around + step : kGpuSkinInvalidNeighbor;
				edge.restLenA = 2.f * radiusCm * std::sin( pi / float( around ) );
				edge.restLenB = spacingCm;
			}
		}
	}
	return out;
}

constexpr uint32_t forearmRings = 17, forearmAround = 32, armRings = 25, armAround = 24;

struct Twist {
	float twistDeg = 150.f;
};

// The middle ring of the forearm, as plain linear blending leaves it and as dual quaternions do.
struct Twisted {
	float linearMidRadiusCm = 0.f, dualQuaternionMidRadiusCm = 0.f;
	float linearMidEdgeStrain = 0.f, dualQuaternionMidEdgeStrain = 0.f;
};

[[nodiscard]] std::vector<GpuSkinVertexOutput> twisted( const Skin& made, const Twist& in, bool linear ) {
	const std::vector<GpuBoneSkinTransform> bones = {
		GpuSkinningMicroDeformSystem::makeBoneTransform( Quat::identity(), V3{ 0.f, 0.f, 0.f } ),
		GpuSkinningMicroDeformSystem::makeBoneTransform(
			engine::animation::quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, in.twistDeg * kAnatDegToRad ), V3{ 0.f, 0.f, 0.f } ),
	};
	std::vector<GpuSkinVertexOutput> out( made.vertices.size() );
	const GpuSkinDispatchParams params = made.system.makeDispatchParams( uint32_t( made.vertices.size() ), 2u, 0u, 0u, linear );
	GpuSkinningMicroDeformSystem::evaluateCpuReference( made.vertices, made.edges, bones, {}, {}, {}, params, out );
	return out;
}

struct Elbow {
	float elbowFlexDeg = 135.f;
	// The weight of the test's one sculpted corrective, 0.8 cm out on the front of the upper arm.
	float bicepsCorrective01 = 1.f;
};

struct ElbowSkin {
	float contactActivation01 = 0.f;
	float innerCreaseStrain = 0.f, innerCreaseWrinkle = 0.f, outerElbowStrain = 0.f, outerElbowWrinkle = 0.f;
	V3 upperArmFrontCm{}, upperArmSideCm{}, forearmFrontCm{};
};

struct Bent {
	GpuSelfContactPair contact{};
	std::vector<GpuSkinVertexOutput> out;
};

// The engine's own contact plane for the bend, from a two-bone arm posed as the skin's bones are.
[[nodiscard]] Bent bent( const Skin& made, const Elbow& in ) {
	const Quat elbow = engine::animation::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -in.elbowFlexDeg * kAnatDegToRad );
	SkeletonData arm;
	arm.parentIndex = { -1, 0 };
	arm.bindPos = { V3{ 0.f, 0.f, 26.f }, V3{ 0.f, 0.f, -26.f } };
	arm.bindRot = { Quat::identity(), Quat::identity() };
	arm.bindScale = { V3{ 1.f, 1.f, 1.f }, V3{ 1.f, 1.f, 1.f } };
	arm.computeInverseBindPose();
	PoseBuffer pose;
	pose.resize( 2 );
	pose.setBindPose( arm );
	pose.setLocal( 1, arm.bindPos[1], elbow );
	engine::animation::computeModelSpaceFK( arm, pose );
	SelfContactLimbRecipe recipe;
	recipe.boneA = 0;
	recipe.boneB = 1;
	recipe.zoneRadiusCm = 14.f;
	recipe.lateralBulgeGain = .58f;
	recipe.maxBulgeCm = 2.6f;
	Bent out;
	out.contact = made.system.buildLimbHingeContactPair( pose, recipe );
	const std::vector<GpuBoneSkinTransform> bones = {
		GpuSkinningMicroDeformSystem::makeBoneTransform( Quat::identity(), V3{ 0.f, 0.f, 0.f } ),
		GpuSkinningMicroDeformSystem::makeBoneTransform( elbow, V3{ 0.f, 0.f, 0.f } ),
	};
	const std::vector<GpuRbfVertexDelta> corrective = { GpuRbfVertexDelta{ .8f, 0.f, 0.f, 0u } };
	const std::vector<float> weight = { in.bicepsCorrective01 };
	const std::vector<GpuSelfContactPair> contacts = { out.contact };
	out.out.resize( made.vertices.size() );
	const GpuSkinDispatchParams params = made.system.makeDispatchParams( uint32_t( made.vertices.size() ), 2u, 1u, 1u, false, 0u, 1u, 1u );
	GpuSkinningMicroDeformSystem::evaluateCpuReference( made.vertices, made.edges, bones, corrective, weight, contacts, params, out.out );
	return out;
}

[[nodiscard]] V3 placeOf( const GpuSkinVertexOutput& vertex ) {
	return { vertex.posAndEdgeStrain.x, vertex.posAndEdgeStrain.y, vertex.posAndEdgeStrain.z };
}

// --- The bindings ------------------------------------------------------------------------------------------

const orra::bench::Bound frontierRigging{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp", "Scapulohumeral rhythm with the scapula gliding on the ribcage" )
		.config<AnatomicalSkeletonRigConfig>()
		.input( ShoulderRigInput{ .armElevationDeg = 90.f } )
		.limit( "armElevationDeg", -20., 200. )
		.limit( "horizontalAdductionDeg", -45., 110. )
		.limit( "humeralAxialRollDeg", -90., 90. )
		.make( []( const AnatomicalSkeletonRigConfig& config ) { return AnatomicalSkeletonRig( config ); } )
		.answer( []( const AnatomicalSkeletonRig& rig, const ShoulderRigInput& in ) {
			const ShoulderRigResult solved = rig.solveScapulothoracicShoulder( in );
			return Shoulder{ solved.glenohumeralAngleDeg,	   solved.scapulothoracicAngleDeg, solved.clavicleElevationDeg,
							 solved.clavicleProtractionDeg,	   solved.claviclePosteriorRollDeg, solved.scapulaAnchorChestCm,
							 solved.scapulaSurfaceNormal, solved.ellipsoidSignedErrorCm };
		} )
		.sweep( "armElevationDeg", 0., 180. )
		.figure( []( const AnatomicalSkeletonRig& rig, const ShoulderRigInput& in ) {
			// Seen from behind, the body's right to the right of the page: the ribcage cut where the scapula lies on it.
			const ShoulderRigResult solved = rig.solveScapulothoracicShoulder( in );
			const V3 radii = in.thorax.radiiCm, centre = in.thorax.centerChestCm;
			const float depth = ( solved.scapulaAnchorChestCm.x - centre.x ) / std::max( 1e-3f, radii.x );
			const float shrink = std::sqrt( std::max( 0.f, 1.f - depth * depth ) );
			std::vector<Point> ribcage;
			for ( int i = 0; i <= 48; ++i ) {
				const float turn = 2.f * pi * float( i ) / 48.f;
				ribcage.push_back( { -( centre.y + radii.y * shrink * std::cos( turn ) ), centre.z + radii.z * shrink * std::sin( turn ) } );
			}
			const V3 anchor = solved.scapulaAnchorChestCm, outward = anchor + 4.f * solved.scapulaSurfaceNormal;
			Figure out( "cm" );
			out.area( "ground", ribcage, "Ribcage" );
			out.line( "quiet", { { -anchor.y, anchor.z }, { -outward.y, outward.z } } );
			out.dot( "first", { -anchor.y, anchor.z }, "Scapula" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp", "Foot arch, metatarsal roll and toe splay under load", "Foot" )
		.config<AnatomicalSkeletonRigConfig>()
		.input<Foot>()
		.limit( "metatarsalBreakDeg", 0., 90. )
		.limit( "heelStrikePitchDeg", 0., 35. )
		.make( []( const AnatomicalSkeletonRigConfig& config ) { return AnatomicalSkeletonRig( config ); } )
		.answer( []( const AnatomicalSkeletonRig& rig, const Foot& in ) {
			const FootRollResult solved = rolled( rig, in );
			return Rolled{ solved.anklePosCm,	   solved.heelPosCm,		solved.archPosCm,		  solved.metatarsalPosCm,
						   solved.toeTipPosCm,	   solved.archHeightCm,		solved.anklePronationDeg, solved.toeSplayDeg };
		} )
		.sweep( "metatarsalBreakDeg", 0., 80. )
		.figure( []( const AnatomicalSkeletonRig& rig, const Foot& in ) {
			// From the side, toes to the right.
			const FootRollResult solved = rolled( rig, in );
			const auto side = []( V3 at ) { return Point{ at.x, at.z }; };
			Figure out( "cm" );
			out.line( "ground", { { -12., 0. }, { 26., 0. } } );
			out.line( "solid", { side( solved.heelPosCm ), side( solved.anklePosCm ), side( solved.metatarsalPosCm ) }, "Rearfoot" );
			out.line( "first", { side( solved.heelPosCm ), side( solved.archPosCm ), side( solved.metatarsalPosCm ) }, "Arch" );
			out.line( "second", { side( solved.metatarsalPosCm ), side( solved.toeTipPosCm ) }, "Toes" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp", "Carpal arch, thumb opposition and coupled finger flexion",
			 "Hand" )
		.config<AnatomicalSkeletonRigConfig>()
		.input<Hand>()
		.limit( "indexMcpFlexDeg", -15., 92. )
		.limit( "fingerMcpFlexDeg", -15., 92. )
		.limit( "indexPipFlexDeg", 0., 110. )
		.limit( "fingerPipFlexDeg", 0., 110. )
		.make( []( const AnatomicalSkeletonRigConfig& config ) { return AnatomicalSkeletonRig( config ); } )
		.answer( []( const AnatomicalSkeletonRig& rig, const Hand& in ) {
			const CarpalHandResult solved = gripped( rig, in );
			return Grip{ solved.thumbToIndexTipDistCm, solved.ringMetacarpalCupDeg, solved.pinkyMetacarpalCupDeg,
						 solved.thumbCmcFlexDeg,	   solved.thumbCmcAbductDeg,	solved.thumbCmcPronateDeg,
						 solved.fingers[1].pipFlexDeg, solved.fingers[1].dipFlexDeg,  solved.thumbTipPosCm,
						 solved.fingers[0].tipPosCm };
		} )
		.sweep( "pinchToIndex01", 0., 1. )
		.figure( []( const AnatomicalSkeletonRig& rig, const Hand& in ) {
			// From the thumb's side: from the wrist to the right, the back of the hand up the page.
			const CarpalHandResult solved = gripped( rig, in );
			const auto side = []( V3 at ) { return Point{ at.x, at.z }; };
			Figure out( "cm" );
			static constexpr std::string_view tones[] = { "first", "quiet", "quiet", "quiet" };
			static constexpr std::string_view names[] = { "Index", "", "", "" };
			for ( size_t finger = 4; finger-- > 0; ) {
				const FingerSolvedChain& chain = solved.fingers[finger];
				out.line( tones[finger],
						  { { 0., 0. }, side( chain.mcpPosCm ), side( chain.pipPosCm ), side( chain.dipPosCm ), side( chain.tipPosCm ) },
						  names[finger] );
			}
			out.line( "second",
					  { { 0., 0. }, side( solved.thumbCmcPosCm ), side( solved.thumbMcpPosCm ), side( solved.thumbIpPosCm ),
						side( solved.thumbTipPosCm ) },
					  "Thumb" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/PoweredAnimationRig.hpp", "Powered spine recoiling from blows, fresh and fatigued" )
		.config<PoweredAnimationRigConfig>()
		.input<Blow>()
		.limit( "effortScale01", 0., 1. )
		.limit( "strikeEverySec", 0., 10. )
		.limit( "gaitHz", 0., 4. )
		.make( []( const PoweredAnimationRigConfig& config ) -> fx::Result<std::unique_ptr<Ragdoll>, PoweredRigError> {
			using Made = fx::Result<std::unique_ptr<Ragdoll>, PoweredRigError>;
			auto built = AutoRigBuilder( AutoRigBuilderConfig{} ).build( AutoRigBuilder::makeBipedDnaRecipe() );
			if ( !built )
				throw std::runtime_error( "The engine's biped recipe did not build: error " + std::to_string( int( built.error() ) ) );
			auto made = std::make_unique<Ragdoll>( config, std::move( built ).value() );
			const std::vector<PoweredBoneMotorSpec> motors = made->motors();
			const auto ready = made->rig.initialize( made->biped.skeleton, motors );
			if ( !ready )
				return Made::failure( ready.error() );
			return Made::success( std::move( made ) );
		} )
		.step( []( Ragdoll& made, const Blow& in, const Moment& now ) { return made.step( in, now ); } )
		.answer( "memoryBytes", []( const Ragdoll& made ) { return uint64_t( made.rig.memoryBytes() ); } )
		// Strong for the first blow and spent for the second, as the engine's test compares them.
		.over( "effortScale01", { { 0., 1. }, { 2.2, 1. }, { 2.2, .35 } } )
		.during( 4.5, 60. )
		.figure( []( const Ragdoll& made ) {
			Figure out( "cm" );
			out.line( "ground", { { -60., 0. }, { 60., 0. } } );
			drawBiped( out, made.biped, made.animated, "quiet" );
			drawBiped( out, made.biped, made.driven, "first" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/FacialRigSystem.hpp", "FACS expression, saccades, eyelid coupling and sticky lips" )
		.config<FacialRigSystemConfig>()
		.input<Expression>()
		.limit( "gazeYawDeg", -60., 60. )
		.limit( "gazePitchDeg", -50., 50. )
		.make( []( const FacialRigSystemConfig& config ) { return Face( config ); } )
		.step( []( Face& made, const Expression& in, float dt ) { return made.step( in, dt ); } )
		.answer( "memoryBytes", []( const Face& made ) { return uint64_t( made.rig.memoryBytes() + made.out.memoryBytes() ); } )
		// The test's sequence: a smile that squints one side more, a look up and a look down, a blink, then the lips
		// pressed shut, held as the jaw starts to open, and popping apart as it opens further.
		.over( "cheekRaiserLeft01", { { .5, 0. }, { .9, .95 }, { 3.6, .95 }, { 3.9, 0. } } )
		.over( "cheekRaiserRight01", { { .5, 0. }, { .9, .25 }, { 3.6, .25 }, { 3.9, 0. } } )
		.over( "lipCornerPuller01", { { .5, 0. }, { .9, .9 }, { 3.6, .9 }, { 3.9, 0. } } )
		.over( "upperLidRaiser01", { { .5, 0. }, { .9, .8 }, { 3.6, .8 }, { 3.9, 0. } } )
		.over( "gazePitchDeg", { { 1.4, 0. }, { 1.4, 30. }, { 2.1, 30. }, { 2.1, -30. }, { 2.8, -30. }, { 2.8, 0. } } )
		.over( "blink", { { 3.2, 0. }, { 3.2, 1. }, { 3.22, 1. }, { 3.22, 0. } } )
		.over( "bilabialClosure01", { { 4., 0. }, { 4., .95 }, { 4.4, .95 }, { 4.4, 0. } } )
		.over( "lipPressor01", { { 4., 0. }, { 4., .9 }, { 4.4, .9 }, { 4.4, 0. } } )
		.over( "jawDrop01", { { 4.4, 0. }, { 4.4, .16 }, { 4.6, .16 }, { 4.6, .55 }, { 5.4, .55 }, { 5.4, 0. } } )
		.during( 6., 100. )
		.figure( []( const Face& made ) {
			// The left eye from the side, looking to the right: the eyeball, the edges of both lids and the pupil, and
			// the jaw below it turning about its hinge.
			const FacialRigOutput& out = made.out;
			const auto rim = []( float degrees, float radiusCm ) {
				return Point{ radiusCm * std::cos( degrees * kFacialDegToRad ), radiusCm * std::sin( degrees * kFacialDegToRad ) };
			};
			std::vector<Point> ball, upper, lower;
			for ( int i = 0; i <= 36; ++i )
				ball.push_back( rim( float( i ) * 10.f, 1.2f ) );
			for ( float degrees = 100.f; degrees >= out.upperLidAngleDegLeft; degrees -= 5.f )
				upper.push_back( rim( degrees, 1.3f ) );
			upper.push_back( rim( out.upperLidAngleDegLeft, 1.3f ) );
			for ( float degrees = -100.f; degrees <= out.lowerLidAngleDegLeft; degrees += 5.f )
				lower.push_back( rim( degrees, 1.3f ) );
			lower.push_back( rim( out.lowerLidAngleDegLeft, 1.3f ) );
			const Point hinge{ -6., -4. };
			const float jaw = -.35f - out.jawPitchRad;
			Figure figure( "cm" );
			figure.area( "glass", ball, "Eye" );
			figure.dot( "first", rim( out.eyePitchDeg, 1.2f ), "Pupil" );
			figure.line( "solid", upper, "Upper lid" ).line( "solid", lower, "Lower lid" );
			figure.line( "second", { hinge, { hinge[0] + 9. * std::cos( jaw ), hinge[1] + 9. * std::sin( jaw ) } }, "Jaw" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/FacialRigSystem.hpp", "Jaw, lip and tongue visemes from vowel formants",
			 "Lip sync" )
		.config<FacialRigSystemConfig>()
		.input<Vowel>()
		.limit( "fundamentalHz", 60., 400. )
		.limit( "firstFormantHz", 150., 1200. )
		.limit( "secondFormantHz", 500., 3200. )
		.make( []( const FacialRigSystemConfig& config ) { return FacialRigSystem( config ); } )
		.answer( []( FacialRigSystem rig, const Vowel& in ) {
			constexpr float rateHz = 16000.f;
			std::array<float, 256> block{};
			for ( size_t i = 0; i < block.size(); ++i ) {
				const float t = float( i ) / rateHz;
				block[i] = in.fundamentalLevel * std::sin( 2.f * pi * in.fundamentalHz * t ) +
						   in.firstFormantLevel * std::sin( 2.f * pi * in.firstFormantHz * t ) +
						   in.secondFormantLevel * std::sin( 2.f * pi * in.secondFormantHz * t );
			}
			AudioFormantFeatures heard;
			// Twelve blocks, as the test lets the followers settle.
			for ( int k = 0; k < 12; ++k )
				heard = rig.ingestAudioBlock( block, rateHz, in.exertion01 );
			return Visemes{ heard.jawOpenViseme, heard.lipRoundViseme,		heard.lipSpreadViseme, heard.tongueElevateViseme,
							heard.bilabialClosureViseme, heard.nostrilFlare,	heard.f1Hz,			   heard.f2Hz,
							heard.f1Energy,		  heard.f2Energy,		heard.rmsEnergy,	   heard.voiceEnvelope01,
							heard.zeroCrossingRate };
		} )
		.sweep( "firstFormantHz", 250., 900. );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/NeuralTissueDeformer.hpp", "PCA and MLP tissue deformer learned from posed examples" )
		.config<NeuralTissueDeformerConfig>()
		.input<Training>()
		.input<ArmPose>()
		.limit( "trainingPoses", 2., 400. )
		.limit( "hiddenUnits", 1., 128. )
		.limit( "pcaModes", 1., 64. )
		.limit( "flexion", 0., 1.4 )
		.limit( "elevation", -1., 1. )
		.limit( "twist", -1., 1. )
		.limit( "creaseA", -1., 1. )
		.limit( "creaseB", -1., 1. )
		.limit( "creaseC", -1., 1. )
		.make( []( const NeuralTissueDeformerConfig& config, const Training& in ) -> fx::Result<std::unique_ptr<Tissue>, NeuralDeformerError> {
			using Made = fx::Result<std::unique_ptr<Tissue>, NeuralDeformerError>;
			// The test's examples, from its own generator of poses.
			uint32_t state = 0xDEADBEEFu;
			std::vector<float> poses;
			std::vector<V3> deltas;
			for ( uint32_t sample = 0; sample < in.trainingPoses; ++sample ) {
				std::array<float, poseFeatures> f{};
				for ( uint32_t i = 0; i < poseFeatures; ++i ) {
					state ^= state << 13u;
					state ^= state >> 17u;
					state ^= state << 5u;
					const float u = float( state & 0xFFFFu ) / 65535.f;
					f[i] = i == 0 ? u * 1.4f : u * 2.f - 1.f;
					poses.push_back( f[i] );
				}
				for ( uint32_t vertex = 0; vertex < tissueVertices; ++vertex )
					deltas.push_back( testTissueField( f, vertex ) );
			}
			auto fitted = NeuralTissueTrainer::fit( in.trainingPoses, poseFeatures, tissueVertices, poses, deltas, config, in.hiddenUnits,
													in.hiddenUnits, in.pcaModes );
			if ( !fitted )
				return Made::failure( fitted.error() );
			auto [asset, metrics] = std::move( fitted ).value();
			return Made::success( std::unique_ptr<Tissue>( new Tissue{ std::move( asset ), metrics, NeuralTissueDeformer( config ) } ) );
		} )
		.answer( []( const Tissue& made, const ArmPose& in ) {
			const std::vector<NeuralVec4> out = deformed( made, in );
			// The front column is the first: there the outward direction is +X.
			constexpr uint32_t belly = 26;
			Bulged bulged{ out[belly].x, testTissueField( in.features(), belly ).x, {}, {} };
			for ( uint32_t row = 0; row < tissueRows; ++row ) {
				bulged.frontBulgeCm.push_back( out[row].x );
				bulged.frontFieldCm.push_back( testTissueField( in.features(), row ).x );
			}
			return bulged;
		} )
		.answer( []( const Tissue& made ) {
			return made.fitted;
		} )
		.line( "frontBulgeCm", "heightCm", 0., tissueLengthCm )
		.line( "frontFieldCm", "heightCm", 0., tissueLengthCm )
		.sweep( "flexion", 0., 1.4 )
		.figure( []( const Tissue& made, const ArmPose& in ) {
			// From the side: the front of the sleeve to the right, its back to the left, as at rest and as deformed.
			const std::vector<NeuralVec4> out = deformed( made, in );
			std::vector<Point> front, back, frontRest, backRest;
			for ( uint32_t row = 0; row < tissueRows; ++row ) {
				const uint32_t behind = ( tissueColumns / 2 ) * tissueRows + row;
				const V3 atFront = restVertex( row ), atBack = restVertex( behind );
				frontRest.push_back( { atFront.x, atFront.z } );
				backRest.push_back( { atBack.x, atBack.z } );
				front.push_back( { atFront.x + out[row].x, atFront.z + out[row].z } );
				back.push_back( { atBack.x + out[behind].x, atBack.z + out[behind].z } );
			}
			Figure figure( "cm" );
			figure.line( "quiet", frontRest ).line( "quiet", backRest );
			figure.line( "first", front, "Front" ).line( "second", back, "Back" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp", "Dual-quaternion against linear skinning of a twisting forearm" )
		.config<GpuSkinningAndMicroDeformConfig>()
		.input<Twist>()
		.limit( "twistDeg", -180., 180. )
		.make( []( const GpuSkinningAndMicroDeformConfig& config ) {
			return cylinder( config, forearmRings, forearmAround, 4.5f, 0.f, 26.f / float( forearmRings - 1 ), false );
		} )
		.answer( []( const Skin& made, const Twist& in ) {
			const std::vector<GpuSkinVertexOutput> linear = twisted( made, in, true ), dual = twisted( made, in, false );
			const GpuSkinVertexOutput &a = linear[( forearmRings / 2 ) * forearmAround], &b = dual[( forearmRings / 2 ) * forearmAround];
			return Twisted{ std::hypot( a.posAndEdgeStrain.x, a.posAndEdgeStrain.y ), std::hypot( b.posAndEdgeStrain.x, b.posAndEdgeStrain.y ),
							a.posAndEdgeStrain.w, b.posAndEdgeStrain.w };
		} )
		.answer( "gpuBufferBytes", []( const Skin& made ) {
			return uint64_t( GpuSkinningMicroDeformSystem::gpuBufferBytesForVertices( uint32_t( made.vertices.size() ), 0u, 2u, 0u, 0u ) );
		} )
		.sweep( "twistDeg", 0., 180. )
		.figure( []( const Skin& made, const Twist& in ) {
			// The middle ring seen along the forearm.
			const std::vector<GpuSkinVertexOutput> linear = twisted( made, in, true ), dual = twisted( made, in, false );
			std::vector<Point> rest, lbs, dqs;
			for ( uint32_t step = 0; step <= forearmAround; ++step ) {
				const uint32_t vertex = ( forearmRings / 2 ) * forearmAround + step % forearmAround;
				rest.push_back( { made.vertices[vertex].posAndDqsWeight.x, made.vertices[vertex].posAndDqsWeight.y } );
				lbs.push_back( { linear[vertex].posAndEdgeStrain.x, linear[vertex].posAndEdgeStrain.y } );
				dqs.push_back( { dual[vertex].posAndEdgeStrain.x, dual[vertex].posAndEdgeStrain.y } );
			}
			Figure figure( "cm" );
			figure.line( "quiet", rest, "Rest" ).line( "second", lbs, "Linear" ).line( "first", dqs, "Dual quaternion" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp", "Elbow self-contact flattening, bulge and crease wrinkles",
			 "Elbow" )
		.config<GpuSkinningAndMicroDeformConfig>()
		.input<Elbow>()
		.limit( "elbowFlexDeg", 0., 170. )
		.make( []( const GpuSkinningAndMicroDeformConfig& config ) {
			Skin made = cylinder( config, armRings, armAround, 4.8f, -24.f, 2.f, true );
			// The corrective sits on the front of the upper arm, at 12 cm.
			made.edges[18 * armAround].corrOffset = 0;
			made.edges[18 * armAround].corrCount = 1;
			return made;
		} )
		.answer( []( const Skin& made, const Elbow& in ) {
			const Bent solved = bent( made, in );
			const GpuSkinVertexOutput &inner = solved.out[12 * armAround], &outer = solved.out[12 * armAround + armAround / 2];
			return ElbowSkin{ solved.contact.planeNormalAndAct.w,
							  inner.posAndEdgeStrain.w,
							  inner.normAndWrinkle.w,
							  outer.posAndEdgeStrain.w,
							  outer.normAndWrinkle.w,
							  placeOf( solved.out[16 * armAround] ),
							  placeOf( solved.out[16 * armAround + armAround / 4] ),
							  placeOf( solved.out[8 * armAround] ) };
		} )
		.sweep( "elbowFlexDeg", 0., 160. )
		.figure( []( const Skin& made, const Elbow& in ) {
			// From the side, the front of the arm to the right: the inside and outside of the skin, and the engine's
			// plane between upper arm and forearm.
			const Bent solved = bent( made, in );
			std::vector<Point> front, back;
			for ( uint32_t ring = 0; ring < armRings; ++ring ) {
				const V3 a = placeOf( solved.out[ring * armAround] ), b = placeOf( solved.out[ring * armAround + armAround / 2] );
				front.push_back( { a.x, a.z } );
				back.push_back( { b.x, b.z } );
			}
			const SkinVec4 at = solved.contact.planePointAndRadius, normal = solved.contact.planeNormalAndAct;
			const float length = std::max( 1e-6f, std::hypot( normal.x, normal.z ) );
			const Point along{ normal.z / length * at.w, -normal.x / length * at.w };
			Figure figure( "cm" );
			figure.line( "first", front, "Front" ).line( "second", back, "Back" );
			figure.line( "quiet", { { at.x - along[0], at.z - along[1] }, { at.x + along[0], at.z + along[1] } }, "Contact plane" );
			return figure;
		} );
} };

} // namespace
