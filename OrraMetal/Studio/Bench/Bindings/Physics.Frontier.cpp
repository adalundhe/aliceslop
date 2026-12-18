// Physics: air that swirls, cloth and muscle as constraints, and what a material answers when it is stretched.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Frontier/MpmContinuum.hpp"
#include "Engine/Physics/Frontier/XpbdDistance.hpp"
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"

using namespace engine::physics::frontier;
using engine::materials::TextileTrait;

namespace {

// --- Air ---------------------------------------------------------------------------------------------

// A ring of vortices, as a puff of smoke is one, sent along x, and a place on its way to feel the air at.
struct Puff {
	float ringRadiusM = .6f, circulationM2S = 4.5f, coreRadiusM = .12f, lifetimeS = 6.f;
	uint32_t segments = 24;
	simd_float3 ambientWindMps{}, probePosM{ 1.5f, 0.f, 1.5f };
};
struct Ring {
	simd_float3 firstPosM{};
	float coreRadiusM = 0.f;
	uint32_t activeVortexCount = 0;
	AeroDynamicPressureSample probe{};
	std::vector<simd_float3> posM;
};

// The blast of the engine's test, felt by a panel that faces it.
struct Blast {
	float peakOverpressurePa = 15000.f, positivePhaseDurationS = .02f, machMultiplier = 1.f;
	float distanceM = 34.3f, panelAreaM2 = .5f, dragCoeff = .5f;
};
struct Felt {
	float overpressurePa = 0.f, airSpeedMps = 0.f, forceN = 0.f;
};

// --- Constraints -------------------------------------------------------------------------------------

// Two particles and what is between them. The scaled compliance is the compliance over the substep squared.
struct Link {
	simd_float3 spanM{ .12f, 0.f, 0.f };
	float targetM = .1f, inverseKgA = 10.f, inverseKgB = 5.f, scaledCompliance = 5.f;
	// What the constraint has pulled with so far in this substep: a pull is negative.
	float multiplier = -.0005f;
};
struct Linked {
	XpbdDistance::Correction bilateral{}, tension{};
	float bilateralMultiplier = 0.f, tensionMultiplier = 0.f;
};

// A square of cloth held along one edge, which swings down, is blown about and is then pulled at its hem.
struct Sheet {
	float wetness01 = 0.f, spacingM = .06f;
	// Less than nothing takes it from the weave's own tear threshold.
	float tearStrain = .25f;
	simd_float3 windAccelMps2{};
	float hemAccelMps2 = 0.f;
};
constexpr uint32_t sheetRows = 12;
struct Cloth {
	XpbdSoftBodyClothSolver solver;
	std::vector<XpbdVec3> accel;
};
struct Draped {
	simd_float3 hemPosM{}, hemVelMps{};
	uint32_t tornEdgeCount = 0;
	std::vector<simd_float3> posM;
};

// A muscle and its tendon, held at a length and let shorten or lengthen.
struct Pull {
	float lengthM = .3f, lengtheningVelMps = 0.f, activation01 = 1.f;
	float optimalLengthM = .25f, tendonSlackM = .05f, maxIsometricForceN = 500.f, maxShorteningVelMps = 2.5f;
	float pennationCos = 1.f, passiveStiffnessScale = .8f;
};
struct Tension {
	float forceN = 0.f, passiveForceN = 0.f;
};

// A vessel of gas with a wall, and a hole that is opened in it.
struct Vessel {
	float radiusM = .25f, shellMassKg = .6f, initialPressurePa = 303975.f, wallThicknessM = .003f, ruptureStressPa = 5.e7f;
	float orificeAreaM2 = 0.f;
};
struct Balloon {
	XpbdSoftBodyClothSolver solver;
	uint32_t chamber = 0, first = 0;
	bool opened = false;
};
struct Leak {
	float currentPressurePa = 0.f, currentVolumeM3 = 0.f, remainingMassFrac01 = 0.f, wallStressPa = 0.f;
	bool ruptured = false;
	float jetExitSpeedMps = 0.f, jetMassFlowKgS = 0.f, jetThrustN = 0.f;
	simd_float3 posM{};
};

// --- Matter ------------------------------------------------------------------------------------------

enum class Matter { Elastic, Snow, WetSand, Brittle, Liquid };

// One particle drawn out or pressed together along the upright, in one step from rest.
struct Stretch {
	Matter material = Matter::Elastic;
	float stretch = .9f, shearRatePerS = 0.f;
	float youngsModulusPa = 5.e5f, poissonRatio = .3f, yieldStressPa = 2.e4f, densityKgM3 = 1600.f;
	float wetness01 = 0.f, damage01 = 0.f;
};
// The stress is Kirchhoff's, P times F transposed, as the kernels scatter it.
struct Stressed {
	float axialKirchhoffStressPa = 0.f, lateralKirchhoffStressPa = 0.f, shearKirchhoffStressPa = 0.f;
	// How much of the stretch the material kept as elastic, and what it remembers of the rest.
	float elasticStretch = 1.f, jpOrDamage = 1.f;
	float lameMuPa = 0.f, lameLambdaPa = 0.f;
};

[[nodiscard]] MpmConstitutiveModel modelOf( Matter matter ) {
	switch ( matter ) {
		case Matter::Snow:
		case Matter::WetSand:
			return MpmModelSnowGranular;
		case Matter::Brittle:
			return MpmModelBrittle;
		case Matter::Liquid:
			return MpmModelLiquid;
		default:
			return MpmModelElastic;
	}
}

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Frontier/AeroVortexField.hpp", "Vortex ring drift, swirl and decay" )
		.config<AeroVortexFieldConfig>()
		.input<Puff>()
		.limit( "ringRadiusM", .1, 3. )
		.limit( "circulationM2S", -20., 20. )
		.limit( "coreRadiusM", .04, 1. )
		.limit( "lifetimeS", .1, 20. )
		.limit( "segments", 4, 64 )
		.limit( "ambientWindMps", -10., 10. )
		.make( []( const AeroVortexFieldConfig& config, const Puff& in ) {
			auto made = std::make_unique<AeroVortexFieldSolver>( config );
			made->emitVortexRing( AeroVec3{ 0.f, 0.f, 1.5f }, AeroVec3{ 1.f, 0.f, 0.f }, in.ringRadiusM, in.circulationM2S, in.segments,
								  in.coreRadiusM, in.lifetimeS );
			return made;
		} )
		.step( []( AeroVortexFieldSolver& field, const Puff& in, float dt ) {
			field.setAmbientWind( in.ambientWindMps );
			field.stepCpu( dt, 1u );
		} )
		.answer( []( const AeroVortexFieldSolver& field, const Puff& in ) {
			Ring out;
			out.activeVortexCount = field.activeVortexCount();
			out.probe = field.queryDynamicPressure( in.probePosM );
			for ( uint32_t i = 0; i < in.segments && i < field.vortices().size(); ++i ) {
				const AeroVortexParticle& each = field.vortices()[i];
				if ( each.velAndLifetimeS.w > 0.f )
					out.posM.push_back( each.posAndCoreRadiusM.xyz );
			}
			if ( !out.posM.empty() ) {
				out.firstPosM = out.posM.front();
				out.coreRadiusM = field.vortices()[0].posAndCoreRadiusM.w;
			}
			return out;
		} )
		.during( 4., 60. );

	bind.at( "OrraMetal/Engine/Physics/Frontier/AeroVortexField.hpp", "Friedlander blast wave at a distance", "Shockwave" )
		.config<AeroVortexFieldConfig>()
		.input<Blast>()
		.limit( "peakOverpressurePa", 0., 1.e6 )
		.limit( "positivePhaseDurationS", .001, .2 )
		.limit( "machMultiplier", .25, 4. )
		.limit( "distanceM", .5, 79. )
		.make( []( const AeroVortexFieldConfig& config, const Blast& in ) {
			AeroVortexFieldConfig calm = config;
			calm.curlNoiseAmplitudeMps = 0.f;
			auto made = std::make_unique<AeroVortexFieldSolver>( calm );
			(void)made->triggerShockwave( AeroVec3{ 0.f, 0.f, 0.f }, in.peakOverpressurePa, in.positivePhaseDurationS, 80.f,
										  in.machMultiplier );
			return made;
		} )
		.step( []( AeroVortexFieldSolver& field, float dt ) { field.stepCpu( dt, 1u ); } )
		.answer( []( const AeroVortexFieldSolver& field, const Blast& in ) {
			AeroQueryPoint panel{};
			panel.posAndAreaM2 = AeroVec4{ in.distanceM, 0.f, 0.f, in.panelAreaM2 };
			panel.velAndDragCoeff = AeroVec4{ 0.f, 0.f, 0.f, in.dragCoeff };
			const AeroSampleResult found = field.evaluatePointCpu( panel );
			return Felt{ found.airVelAndOverpressurePa.w, found.airVelAndOverpressurePa.x, found.totalForceNAndSwirl.x };
		} )
		.during( .25, 2000. );

	bind.at( "OrraMetal/Engine/Physics/Frontier/XpbdDistance.hpp", "Compliant distance constraint, bilateral and tension-only" )
		.input<Link>()
		.limit( "spanM", -1., 1. )
		.limit( "targetM", 0., 1. )
		.limit( "inverseKgA", 0., 1000. )
		.limit( "inverseKgB", 0., 1000. )
		.limit( "scaledCompliance", 0., 1.e6 )
		.answer( []( const Link& in ) {
			Linked out;
			out.bilateralMultiplier = out.tensionMultiplier = in.multiplier;
			const float lengthM = simd_length( in.spanM );
			out.bilateral = XpbdDistance::project( in.spanM, lengthM, in.targetM, in.inverseKgA, in.inverseKgB, in.scaledCompliance,
												   &out.bilateralMultiplier, XpbdDistance::Mode::Bilateral );
			out.tension = XpbdDistance::project( in.spanM, lengthM, in.targetM, in.inverseKgA, in.inverseKgB, in.scaledCompliance,
												 &out.tensionMultiplier, XpbdDistance::Mode::Tension );
			return out;
		} )
		.sweep( "spanM.x", .06, .16 );

	bind.at( "OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp", "Hanging cloth in wind, and how it tears" )
		.config<XpbdSoftBodyClothConfig>()
		.input<Sheet>()
		// The weave the engine's test falls back to.
		.input<TextileTrait>( "textile", TextileTrait{ .22f, 2400.f, 1800.f, 750.f, .03f, 1.65f, 1200.f, .5f } )
		.limit( "spacingM", .01, .2 )
		.limit( "tearStrain", -1., 2. )
		.limit( "windAccelMps2", -60., 60. )
		.limit( "hemAccelMps2", 0., 20000. )
		.make( []( const XpbdSoftBodyClothConfig& config, const Sheet& in, const TextileTrait& textile ) {
			Cloth made{ XpbdSoftBodyClothSolver( config ), std::vector<XpbdVec3>( sheetRows * sheetRows ) };
			(void)made.solver.addAnisotropicTextileGrid( sheetRows, sheetRows, in.spacingM, in.spacingM, XpbdVec3{ 0.f, 0.f, 1.5f },
														 textile, true, in.wetness01, in.tearStrain );
			made.solver.finalizeTopology();
			return made;
		} )
		.step( []( Cloth& cloth, const Sheet& in, float dt ) {
			for ( uint32_t i = 0; i < cloth.accel.size(); ++i )
				cloth.accel[i] = i / sheetRows + 1 == sheetRows ? in.windAccelMps2 + XpbdVec3{ 0.f, 0.f, -in.hemAccelMps2 } : in.windAccelMps2;
			cloth.solver.step( dt, cloth.accel, 1u );
		} )
		.answer( []( const Cloth& cloth ) {
			const uint32_t hem = ( sheetRows - 1 ) * sheetRows + sheetRows / 2;
			Draped out{ cloth.solver.position( hem ), cloth.solver.velocity( hem ), cloth.solver.tornEdgeCount(), {} };
			for ( uint32_t i = 0; i < cloth.solver.particleCount(); ++i )
				out.posM.push_back( cloth.solver.position( i ) );
			return out;
		} )
		.over( "windAccelMps2.y", { { 0., 0. }, { 2., 0. }, { 2.5, 12. }, { 3.5, 12. }, { 4., 0. } } )
		.over( "hemAccelMps2", { { 0., 0. }, { 4.5, 0. }, { 5.5, 4000. } } )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp", "Hill muscle force by length, velocity and activation",
			 "Muscle" )
		.config<XpbdSoftBodyClothConfig>()
		.input<Pull>()
		.limit( "lengthM", .05, 1. )
		.limit( "lengtheningVelMps", -5., 5. )
		.limit( "pennationCos", .2, 1. )
		.answer( []( const Pull& in, const XpbdSoftBodyClothConfig& config ) {
			XpbdHillMuscle muscle;
			muscle.optimalLengthM = in.optimalLengthM;
			muscle.tendonSlackM = in.tendonSlackM;
			muscle.maxIsometricForceN = in.maxIsometricForceN;
			muscle.maxShorteningVelMps = in.maxShorteningVelMps;
			muscle.pennationCos = in.pennationCos;
			muscle.passiveStiffnessScale = in.passiveStiffnessScale;
			Tension out;
			out.passiveForceN = evaluateHillMuscleForceN( muscle, in.lengthM, in.lengtheningVelMps, config );
			muscle.activation01 = in.activation01;
			out.forceN = evaluateHillMuscleForceN( muscle, in.lengthM, in.lengtheningVelMps, config );
			return out;
		} )
		.sweep( "lengthM", .1, .5 );

	bind.at( "OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp", "Pressure vessel puncture, jet and recoil", "Pressure" )
		.config<XpbdSoftBodyClothConfig>()
		.input<Vessel>()
		.limit( "radiusM", .05, 1. )
		.limit( "shellMassKg", .05, 50. )
		.limit( "initialPressurePa", 1.e5, 5.e6 )
		.limit( "wallThicknessM", .0002, .02 )
		.limit( "ruptureStressPa", 1.e5, 1.e9 )
		.limit( "orificeAreaM2", 0., .01 )
		.make( []( const XpbdSoftBodyClothConfig& config, const Vessel& in ) {
			Balloon made{ XpbdSoftBodyClothSolver( config ) };
			XpbdPressureChamberDesc gas;
			gas.initialPressurePa = in.initialPressurePa;
			gas.wallThicknessM = in.wallThicknessM;
			gas.ruptureStressPa = in.ruptureStressPa;
			std::tie( made.chamber, made.first ) =
				made.solver.addPressurizedIcosahedronChamber( XpbdVec3{ 0.f, 0.f, 1.5f }, in.radiusM, in.shellMassKg, 1.e-6f, gas );
			made.solver.finalizeTopology();
			return made;
		} )
		.step( []( Balloon& balloon, const Vessel& in, float dt ) {
			if ( in.orificeAreaM2 > 0.f && !balloon.opened )
				balloon.solver.punctureChamber( balloon.chamber, 0u, in.orificeAreaM2 );
			balloon.opened = in.orificeAreaM2 > 0.f;
			balloon.solver.step( dt, {}, 1u );
		} )
		.answer( []( const Balloon& balloon ) {
			const XpbdPressureChamberState& state = balloon.solver.chamberState( balloon.chamber );
			return Leak{ state.currentPressurePa, state.currentVolumeM3, state.remainingMassFrac01, state.wallStressPa, state.ruptured,
						 state.lastJetExitSpeedMps, state.lastJetMassFlowKgS, state.lastJetThrustN, balloon.solver.position( balloon.first ) };
		} )
		.over( "orificeAreaM2", { { 0., 0. }, { .2, 0. }, { .2, .0005 } } )
		.during( 1.2, 240. );

	bind.at( "OrraMetal/Engine/Physics/Frontier/MpmContinuum.hpp", "Stress, yield and damage of the constitutive models", "Stress" )
		.config<MpmContinuumConfig>()
		.input<Stretch>()
		.limit( "stretch", .5, 1.5 )
		.limit( "youngsModulusPa", 1.e3, 1.e9 )
		.limit( "poissonRatio", .05, .45 )
		.limit( "yieldStressPa", 100., 1.e9 )
		.limit( "densityKgM3", 50., 12000. )
		.answer( []( const Stretch& in, const MpmContinuumConfig& config ) {
			engine::materials::BulkTrait bulk{};
			bulk.densityKgM3 = in.densityKgM3;
			engine::materials::MechanicalTrait mechanical{};
			mechanical.youngsModulusPa = in.youngsModulusPa;
			mechanical.poissonRatio = in.poissonRatio;
			mechanical.yieldStressPa = in.yieldStressPa;
			const bool granular = in.material == Matter::WetSand;
			const MpmMaterialGpu material =
				makeMpmMaterialFromTraits( bulk, mechanical, modelOf( in.material ), config, in.wetness01, granular );
			MpmMat3 deformation = engine::physics::frontier::detail::mpmIdentity();
			deformation.c2.z = in.stretch;
			MpmMat3 rate = engine::physics::frontier::detail::mpmZero();
			rate.c2.x = in.shearRatePerS;
			// What a liquid remembers is its volume, and what something brittle does is its damage.
			Stressed out;
			out.jpOrDamage = in.material == Matter::Liquid ? in.stretch : in.material == Matter::Brittle ? in.damage01 : 1.f;
			const MpmMat3 stress = engine::physics::frontier::detail::mpmApplyPlasticityAndStress(
				deformation, out.jpOrDamage, rate, material, MpmParticleActive | ( granular ? MpmParticleGranularDp : 0u ), config.substepDtS,
				config.stylizeFractureGain );
			out.axialKirchhoffStressPa = stress.c2.z;
			out.lateralKirchhoffStressPa = stress.c0.x;
			out.shearKirchhoffStressPa = stress.c2.x;
			out.elasticStretch = deformation.c2.z;
			out.lameMuPa = material.lameMuPa;
			out.lameLambdaPa = material.lameLambdaPa;
			return out;
		} )
		.sweep( "stretch", .75, 1.25 );
} };

} // namespace
