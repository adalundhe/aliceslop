// Biomechanics: what a muscle and its tendon pull with, and what effort costs a body.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"

#include <array>
#include <cmath>
#include <span>
#include <vector>

using namespace engine::biomechanics;
using orra::bench::Figure;
using orra::bench::Point;

namespace {

constexpr simd_float3 yAxis{ 0.f, 1.f, 0.f };

// --- The curves of one muscle --------------------------------------------------------------------------

struct Fibre {
	float normalizedFiberLength = 1.2f, normalizedFiberVelocity = -.2f, tendonStrain = .03f;
};

// What each curve of the Hill-Thelen model answers there, for a muscle of the engine's usual architecture.
struct Curves {
	float activeForceLength = 0.f, passiveForceLength = 0.f, forceVelocity = 0.f, pennationRad = 0.f;
	float tendonForceN = 0.f, tendonStiffnessNPerM = 0.f, tendonElasticEnergyJ = 0.f;
};

// --- One muscle over a joint -----------------------------------------------------------------------------

struct Knee {
	float kneeFlexionDeg = 20.f, excitation01 = .8f, fatigueForceScale01 = 1.f;
	// Off, the tendon runs straight through the bone: the engine's own negative control.
	bool bypassWrapping = false;
	float condyleRadiusCm = 3.6f, peakIsometricForceN = 2200.f;
};

// What MusculotendonState holds that a person reads.
struct Loaded {
	float activation01 = 0.f;
	bool wrapped = false;
	float pathLengthM = 0.f, straightLineLengthM = 0.f, wrapArcLengthM = 0.f;
	float normalizedFiberLength = 0.f, pennationRad = 0.f, tendonStrain = 0.f;
	float activeFiberForceN = 0.f, passiveFiberForceN = 0.f, tendonForceN = 0.f, tendonElasticEnergyJ = 0.f;
	float eccentricBrakingPowerW = 0.f, concentricWorkPowerW = 0.f, metabolicPowerW = 0.f;
	float momentArmM = 0.f, jointTorqueNm = 0.f, liveBellyRadiusCm = 0.f;
};

// The knee extensor of the engine's test: a thigh, a shank, and a tendon that runs over the front of a
// cylinder at the joint.
struct Extensor {
	MusculotendonRig rig;
	std::array<SegmentPose, 2> poses{};
	float condyleRadiusCm = 0.f;

	Extensor( const MusculotendonAnatomyConfig& config, const Knee& in ) : rig( config ), condyleRadiusCm( in.condyleRadiusCm ) {
		const uint32_t thigh = rig.addSegment( BodySegmentDef{} );
		const uint32_t shank = rig.addSegment( BodySegmentDef{ 1u, thigh, AnatomicalRegion::CalfAnkle } );
		SynovialJointDef knee;
		knee.kind = SynovialJointKind::Condyloid;
		knee.parentSegment = thigh;
		knee.childSegment = shank;
		const uint32_t joint = rig.addJoint( knee );
		const uint32_t condyle[1] = { rig.addWrapSurface( { WrapSurfaceKind::Cylinder, thigh, {}, yAxis, { 1.f, 0.f, 0.f },
															 { in.condyleRadiusCm, in.condyleRadiusCm, in.condyleRadiusCm }, 1.f } ) };
		MusculotendonDef muscle;
		muscle.originBone = thigh;
		muscle.insertionBone = shank;
		muscle.originLocalCm = { 2.5f, 0.f, 28.f };
		muscle.insertionLocalCm = { 2.5f, 0.f, -12.f };
		muscle.primaryJointIndex = joint;
		muscle.optimalFiberLengthM = .09f;
		muscle.tendonSlackLengthM = .31f;
		muscle.peakIsometricForceN = in.peakIsometricForceN;
		(void)rig.addMuscle( muscle, {}, condyle );
		rig.initializeRestLengthsFromPose( poses );
	}
};

// --- Effort ----------------------------------------------------------------------------------------------

struct Work {
	float bodyMassKg = 70.f, compartmentMuscleKg = 3.f;
	// The metabolic power asked of each of the four compartments of the legs, and of each of the four above.
	float lowerLimbPowerW = 1.f, upperBodyPowerW = 1.f;
	PhysiologyEnvironment env;
};

struct Vital {
	float heartRateBpm = 0.f, cardiacOutputLPerMin = 0.f, vo2MlKgMin = 0.f, oxygenDebtLiters = 0.f;
	float respiratoryRateBpm = 0.f, minuteVentilationLPerMin = 0.f;
	float coreTempC = 0.f, skinTempC = 0.f, sweatRateLPerHr = 0.f, globalSkinWetness01 = 0.f;
	float wholeBodyExertion01 = 0.f, wholeBodyFatigue01 = 0.f, meanLactateMmolL = 0.f, minAtpPcr01 = 0.f;
};

// What CompartmentMetabolicState holds of one muscle compartment's own reserves.
struct Local {
	float atpPcr01 = 0.f, glycolyticLactateMmolL = 0.f, localAerobicFlux01 = 0.f, localFatigue01 = 0.f;
	float forceCapacity01 = 0.f, tremorFreqHz = 0.f, tremorAmplitude = 0.f;
};

struct Exerted {
	Vital vital;
	Local calf, forearm;
	SkeletonBreathDrive breath;
	FacialAutonomicDrive face;
};

[[nodiscard]] Local localOf( const CompartmentMetabolicState& state ) {
	return { state.atpPcr01,		state.glycolyticLactateMmolL, state.localAerobicFlux01, state.localFatigue01,
			 state.forceCapacity01, state.tremorFreqHz,			  state.tremorAmplitude };
}

// One compartment for each region of the body, in the order the engine gives them.
constexpr uint32_t regions = 8;

// --- The bindings ----------------------------------------------------------------------------------------

const orra::bench::Bound biomechanics{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Biomechanics/MusculotendonAnatomy.hpp", "Hill-Thelen fibre and tendon force curves" )
		.config<MusculotendonAnatomyConfig>()
		.input<Fibre>()
		.limit( "normalizedFiberLength", .2, 2. )
		.limit( "normalizedFiberVelocity", -1.2, 1.2 )
		.limit( "tendonStrain", -.02, .12 )
		.answer( []( const Fibre& in, const MusculotendonAnatomyConfig& config ) {
			MusculotendonDef muscle;
			muscle.bakeDerivedConstants( config );
			Curves out;
			float slope = 0.f, cosine = 0.f, sine = 0.f;
			out.activeForceLength = evalActiveForceLength( in.normalizedFiberLength, config.activeGamma );
			evalPassiveForceLength( in.normalizedFiberLength, config.passiveKpe, config.passiveStrain0, out.passiveForceLength, slope );
			evalForceVelocity( in.normalizedFiberVelocity, config.hillAfShape, config.defaultMaxEccentricMultiplier,
							   out.forceVelocity, slope );
			evalPennationCosSin( in.normalizedFiberLength * muscle.optimalFiberLengthM, muscle.optimalFiberLengthM,
								 muscle.pennationAtOptRad, out.pennationRad, cosine, sine );
			evalTendonForceAndEnergy( in.tendonStrain, muscle.peakIsometricForceN, muscle.tendonSlackLengthM, muscle.tendonCurve,
									  out.tendonForceN, out.tendonStiffnessNPerM, out.tendonElasticEnergyJ );
			return out;
		} )
		.sweep( "normalizedFiberLength", .4, 1.8 );

	bind.at( "OrraMetal/Engine/Biomechanics/MusculotendonAnatomy.hpp", "Knee extensor wrapped over the condyle under load",
			 "Knee extensor" )
		.config<MusculotendonAnatomyConfig>()
		.input<Knee>()
		.limit( "kneeFlexionDeg", 0., 140. )
		.limit( "condyleRadiusCm", .5, 8. )
		.limit( "peakIsometricForceN", 50., 8000. )
		.make( []( const MusculotendonAnatomyConfig& config, const Knee& in ) { return Extensor( config, in ); } )
		.step( []( Extensor& made, const Knee& in, float dt ) {
			// Turning about +Y carries the shank back, as the engine's test flexes it.
			made.poses[1].rot = engine::animation::quatFromAxisAngle( yAxis, in.kneeFlexionDeg * kBioDegToRad );
			const std::array<float, 1> excitation{ in.excitation01 }, fatigue{ in.fatigueForceScale01 };
			MusculotendonStepInput input;
			input.segmentPoses = made.poses;
			input.excitations01 = excitation;
			input.fatigueForceScale01 = fatigue;
			input.bypassWrapping = in.bypassWrapping;
			(void)made.rig.step( input, dt, 1u );
		} )
		.answer( []( const Extensor& made ) {
			const MusculotendonState& state = made.rig.muscleStates()[0];
			return Loaded{ state.activation01,			  state.wrapped,			   state.pathLengthM,
						   state.straightLineLengthM,	  state.wrapArcLengthM,		   state.normalizedFiberLength,
						   state.pennationRad,			  state.tendonStrain,		   state.activeFiberForceN,
						   state.passiveFiberForceN,	  state.tendonForceN,		   state.tendonElasticEnergyJ,
						   state.eccentricBrakingPowerW, state.concentricWorkPowerW, state.metabolicPowerW,
						   state.momentArmM,			  state.jointTorqueNm,		   state.liveBellyRadiusCm };
		} )
		.over( "kneeFlexionDeg", { { 0., 20. }, { 1., 20. }, { 2., 110. }, { 3., 110. }, { 4., 20. } } )
		.over( "excitation01", { { 0., .05 }, { .5, .05 }, { .5, .8 }, { 4.5, .8 }, { 4.5, .05 } } )
		.during( 5., 240. )
		.figure( []( const Extensor& made ) {
			// From the side: forward to the right, up the page.
			const auto side = []( simd_float3 at ) { return Point{ at.x, at.z }; };
			const MusculotendonState& state = made.rig.muscleStates()[0];
			std::vector<Point> condyle;
			for ( int i = 0; i <= 32; ++i )
				condyle.push_back( { made.condyleRadiusCm * std::cos( float( i ) * kBioTwoPi / 32.f ),
									 made.condyleRadiusCm * std::sin( float( i ) * kBioTwoPi / 32.f ) } );
			Figure out( "cm" );
			out.area( "ground", condyle, "Condyle" );
			out.line( "solid", { { 0., 32. }, { 0., 0. } }, "Thigh" );
			out.line( "solid", { { 0., 0. }, side( made.poses[1].transformPoint( { 0.f, 0.f, -36.f } ) ) }, "Shank" );
			if ( state.wrapped )
				out.line( "first", { side( state.effectiveOriginCm ), side( state.wrapTangentStartCm ), side( state.wrapTangentEndCm ),
									 side( state.effectiveInsertionCm ) },
						  "Muscle and tendon" );
			else
				out.line( "first", { side( state.effectiveOriginCm ), side( state.effectiveInsertionCm ) }, "Muscle and tendon" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Biomechanics/PhysiologyExertion.hpp", "Local fatigue, heart, breath and heat under a sprint" )
		.config<PhysiologyExertionConfig>()
		.input<Work>()
		.limit( "bodyMassKg", 30., 160. )
		.limit( "compartmentMuscleKg", .2, 8. )
		.limit( "lowerLimbPowerW", 0., 1200. )
		.limit( "upperBodyPowerW", 0., 1200. )
		.make( []( const PhysiologyExertionConfig& config, const Work& in ) {
			PhysiologyExertionSystem made;
			made.initialize( config, in.bodyMassKg, regions, in.compartmentMuscleKg );
			return made;
		} )
		.step( []( PhysiologyExertionSystem& made, const Work& in, float dt ) {
			std::array<float, regions> power;
			for ( uint32_t i = 0; i < regions; ++i )
				power[i] = AnatomicalRegion( i ) >= AnatomicalRegion::PelvisHip ? in.lowerLimbPowerW : in.upperBodyPowerW;
			PhysiologyStepInput input;
			input.compartmentMetabolicPowerW = power;
			input.env = in.env;
			made.step( input, dt );
		} )
		.answer( []( const PhysiologyExertionSystem& made ) {
			const CardiopulmonaryThermalState& state = made.state();
			return Exerted{ { state.heartRateBpm, state.cardiacOutputLPerMin, state.vo2MlKgMin, state.oxygenDebtLiters,
							  state.respiratoryRateBpm, state.minuteVentilationLPerMin, state.coreTempC, state.skinTempC,
							  state.sweatRateLPerHr, state.globalSkinWetness01, state.wholeBodyExertion01,
							  state.wholeBodyFatigue01, state.meanLactateMmolL, state.minAtpPcr01 },
							localOf( made.compartments()[size_t( AnatomicalRegion::CalfAnkle )] ),
							localOf( made.compartments()[size_t( AnatomicalRegion::ForearmHand )] ),
							made.exportSkeletonBreathDrive(), made.exportFacialAutonomicDrive() };
		} )
		// A minute of sprinting with the legs between two of rest.
		.over( "lowerLimbPowerW", { { 0., 1. }, { 20., 1. }, { 20., 525. }, { 80., 525. }, { 80., 1. } } )
		.during( 200., 20. );
} };

} // namespace
