// Physics: solids that stretch, dent and are cut, rollouts with exact gradients, and bodies that ring.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.hpp"
#include "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.hpp"
#include "Engine/Physics/FrontierNext/ModalVibroAcoustics.hpp"

using namespace engine::physics::frontier;

namespace {

constexpr float radPerDeg = float( M_PI ) / 180.f;

// --- Solids ------------------------------------------------------------------------------------------

enum class Solid { Elastic, VonMises, DruckerPrager };

// The yield stress is that of von Mises, or the cohesion of Drucker-Prager.
[[nodiscard]] FemMaterialGpu solidOf( Solid solid, float densityKgM3, float youngsModulusPa, float poissonRatio, float yieldStressPa,
									  float hardeningModulusPa, float frictionAngleDeg ) {
	switch ( solid ) {
		case Solid::VonMises:
			return makeVonMisesElastoplasticMaterial( densityKgM3, youngsModulusPa, poissonRatio, yieldStressPa, hardeningModulusPa );
		case Solid::DruckerPrager:
			return makeDruckerPragerMaterial( densityKgM3, youngsModulusPa, poissonRatio, yieldStressPa, frictionAngleDeg,
											  hardeningModulusPa );
		default:
			return makeStableNeoHookeanMaterial( densityKgM3, youngsModulusPa, poissonRatio );
	}
}

// The engine test's tetrahedron, 20 cm along each edge from one corner. Its base is held, and its apex is pressed
// down and let go. The press is lighter than the test's, which runs with far more damping than the project's.
struct Press {
	Solid material = Solid::VonMises;
	float densityKgM3 = 7800.f, youngsModulusPa = 40000.f, poissonRatio = .3f;
	float yieldStressPa = 2500.f, hardeningModulusPa = 4000.f, frictionAngleDeg = 32.f;
	float apexMassKg = .03f, pressForceN = 0.f;
};
struct Dented {
	simd_float3 apexPosM{}, apexVelMps{};
	float detF = 1.f, strainEnergyJ = 0.f, vonMisesStressPa = 0.f, meanPressurePa = 0.f;
	float plasticStrain = 0.f, plasticJp = 1.f;
	bool yielded = false, inverted = false;
};

// One element drawn out along its fibres, which lie in the plane of x and y.
struct Stretch {
	float stretch = 1.3f, lateralStretch = 1.f, shear = 0.f;
	float youngsModulusPa = 18000.f, poissonRatio = .32f, fiberK1Pa = 45000.f, fiberK2 = 3.2f, fiberAngleDeg = 0.f;
};
// The first Piola-Kirchhoff stress: along the stretch, across it, and the shear between the two.
struct Stressed {
	float piolaAxialPa = 0.f, piolaLateralPa = 0.f, piolaShearPa = 0.f;
	float energyDensity = 0.f, detFe = 1.f, fiberI4 = 1.f;
	float lameMuPa = 0.f, lameLambdaPa = 0.f;
};

// Logarithmic strain along three axes: the mean of them, and how far the first two are from it either way.
struct Strain {
	Solid model = Solid::DruckerPrager;
	float meanStrain = .02f, deviatoricStrain = .08f;
	float youngsModulusPa = 50000.f, poissonRatio = .25f, yieldStressPa = 3500.f, hardeningModulusPa = 1000.f;
	float frictionAngleDeg = 32.f, plasticStrainBefore = 0.f;
};
struct Returned {
	float plasticStrain = 0.f;
	bool yielded = false;
	// The engine counts tension as positive here.
	float vonMisesStressPa = 0.f, meanPressurePa = 0.f, plasticJp = 1.f;
	simd_float3 elasticStretch{ 1.f, 1.f, 1.f };
};

enum class Cuttable { TetBar, Cloth };

// A blade edge that stands upright and is swept across, from one side of the engine test's bar or cloth to the other.
struct Cut {
	Cuttable mesh = Cuttable::TetBar;
	uint32_t segments = 4;
	float bladeXM = .07f, bladeHalfSweepM = .5f, bladeBaseZM = -.2f, bladeTipZM = 1.5f;
	float separationImpulseMps = .5f;
};
// A vertex after the cut: those of the seam are pushed apart at the separation speed.
struct Piece {
	simd_float3 posM{}, velMps{};
};
struct Severed {
	SliceResult slice;
	uint32_t componentsBefore = 0;
	uint64_t verticesAfter = 0, elementsAfter = 0;
	std::vector<Piece> vertices;
};

// --- Rollouts with gradients -------------------------------------------------------------------------

[[nodiscard]] DiffVec3 wide( simd_float3 v ) {
	return DiffVec3{ double( v.x ), double( v.y ), double( v.z ) };
}

// A shot through wind with drag. The speed, elevation and azimuth are where a search for the target starts.
struct Shot {
	float launchSpeedMps = 16.f, launchAngleRad = .35f, launchAzimuthRad = -.2f;
	float dragCoeffCd = .47f, dragAreaOver2Mass = .02f;
	simd_float3 windVelMps{ -3.f, 1.5f, 0.f }, targetPosM{ 18.f, 2.5f, 2.f };
	uint32_t steps = 110;
	float dtS = .01f;
};
struct Search {
	uint32_t maxIterations = 350;
	float learningRate = .06f, posTolM = .002f;
};
// What the search settled on, and the shot it settled on rolled out: its loss is half the square of the miss.
struct Aimed {
	DiffOptSummary solve;
	double launchSpeedMps = 0., launchAngleRad = 0., launchAzimuthRad = 0.;
	BallisticAdjointResult rollout;
};

[[nodiscard]] BallisticParams shotOf( const Shot& in ) {
	BallisticParams shot;
	shot.launchSpeed = in.launchSpeedMps;
	shot.launchAngleRad = in.launchAngleRad;
	shot.launchAzimuthRad = in.launchAzimuthRad;
	shot.dragCoeffCd = in.dragCoeffCd;
	shot.dragAreaOver2Mass = in.dragAreaOver2Mass;
	shot.windVel = wide( in.windVelMps );
	shot.targetPos = wide( in.targetPosM );
	shot.steps = in.steps;
	shot.dtS = in.dtS;
	return shot;
}

// The engine test's ball, thrown down at a floor with spin. Its mass, radius and the rest stand as the engine has them.
struct Throw {
	simd_float3 initialPosM{ 0.f, 0.f, 1.25f }, initialVelMps{ 8.f, 2.f, -2.5f }, initialOmegaRadS{ -4.f, -6.f, .4f };
	float frictionMu = .12f, restitutionE = .72f;
	simd_float3 targetPosM{ 4.2f, .9f, .8f };
	uint32_t steps = 80;
};

// A limb of two or more links that hangs from its shoulder and has to bring its end to a place.
struct Reach {
	uint32_t linkCount = 2;
	simd_float2 targetEndEffectorM{ .72f, .38f };
	uint32_t steps = 45;
	float dtS = .015f, kd = .4f, terminalVelWeight = .005f, torqueRegWeight = 1.e-5f;
	uint32_t maxIterations = 80;
	float posTolM = .005f;
};
struct Reached {
	DiffOptSummary solve;
	ArticulatedAdjointResult rollout;
	// What the search decided for the first joint, a torque for each step.
	std::vector<double> shoulderTorqueNm;
};

// The rollouts bound here have no cloth, so the engine each call copies is made without the cloth's tape.
[[nodiscard]] std::unique_ptr<DifferentiablePhysicsEngine> rolloutEngine( const DifferentiablePhysicsEngineConfig& config ) {
	DifferentiablePhysicsEngineConfig lean = config;
	lean.maxClothNodes = 1;
	lean.maxClothSprings = 1;
	auto made = std::make_unique<DifferentiablePhysicsEngine>();
	made->initialize( lean );
	return made;
}

// --- Bodies that ring --------------------------------------------------------------------------------

// A body struck where the three shares say, along it, across it and through it. Each time `strikes` goes up it is
// struck again.
struct Strike {
	ModalMaterialPreset preset = ModalPresetTautAcousticString;
	uint32_t requestedModes = 12;
	float impulseNs = .02f, normU = .5f, normV = .5f, normW = .5f;
	uint32_t strikes = 1;
};
struct Instrument {
	ModalVibroAcousticsEngine engine;
	ModalBodyBank bank;
	uint32_t body = 0, struck = 0;
	// The last 4096 samples it gave, which is what the engine's test measures a partial in.
	std::vector<float> heard;
};
struct Partial {
	float frequencyHz = 0.f, dampingRatio = 0.f, decaySigmaPerS = 0.f, effectiveMassKg = 0.f;
	float shapeAtStrike = 0.f, peakEnergyJ = 0.f;
};
struct Rung {
	float rmsAudioAmplitude = 0.f, peakAudioAmplitude = 0.f;
	double firstModeAmplitude = 0., secondModeAmplitude = 0.;
	float currentStrainEnergyJ = 0.f, peakStrainEnergyJ = 0.f;
	uint32_t dominantModeIndex = 0;
	bool shatterTriggered = false;
	std::vector<float> audio;
	std::vector<Partial> modes;
};

// A steady tone played at a body for a while.
struct Tone {
	ModalMaterialPreset preset = ModalPresetTemperedGlassPane;
	float splDb = 130.f, driveFrequencyHz = 520.f, durationS = .256f;
};
struct Resonated {
	float peakStrainEnergyJ = 0.f, fractureStrainEnergyJ = 0.f;
	bool shatterTriggered = false;
	uint32_t shatterSampleIndex = 0;
	float peakPressurePa = 0.f, fundamentalHz = 0.f, rmsAudioAmplitude = 0.f;
};

// Equal masses in a row, each joined to the next by a spring and the first to a wall.
struct Chain {
	uint32_t masses = 3;
	double massKg = 1., stiffnessNPerM = 4.e6;
	bool lastHeldToo = false;
	float rayleighAlpha = 1.f, rayleighBeta = 1.e-7f;
};
struct Eigenmode {
	float frequencyHz = 0.f, dampingRatio = 0.f, decaySigmaPerS = 0.f, effectiveMassKg = 0.f;
};
struct Eigenmodes {
	float lowestHz = 0.f, highestHz = 0.f;
	std::vector<Eigenmode> modes;
};

const orra::bench::Bound deformable{ []( orra::bench::Bindings& bind ) {
	static const char* const fem = "OrraMetal/Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.hpp";
	static const char* const diff = "OrraMetal/Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.hpp";
	static const char* const modal = "OrraMetal/Engine/Physics/FrontierNext/ModalVibroAcoustics.hpp";

	bind.at( fem, "Impact dent and springback of an elastoplastic solid" )
		.config<HyperelasticFemAndDynamicSlicingConfig>()
		.input<Press>()
		.limit( "densityKgM3", 100., 20000. )
		.limit( "youngsModulusPa", 1.e3, 1.e7 )
		.limit( "poissonRatio", .01, .49 )
		.limit( "yieldStressPa", 10., 1.e6 )
		.limit( "hardeningModulusPa", -1.e5, 1.e6 )
		.limit( "frictionAngleDeg", 0., 65. )
		.limit( "apexMassKg", .001, 10. )
		.limit( "pressForceN", -500., 500. )
		.make( []( const HyperelasticFemAndDynamicSlicingConfig& config, const Press& in ) {
			HyperelasticFemSolver made;
			made.initialize( config );
			const uint32_t material = made.addMaterial( solidOf( in.material, in.densityKgM3, in.youngsModulusPa, in.poissonRatio,
																 in.yieldStressPa, in.hardeningModulusPa, in.frictionAngleDeg ) );
			(void)made.addNode( { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, 0.f );
			(void)made.addNode( { .2f, 0.f, 0.f }, { .2f, 0.f, 0.f }, 0.f );
			(void)made.addNode( { 0.f, .2f, 0.f }, { 0.f, .2f, 0.f }, 0.f );
			(void)made.addNode( { 0.f, 0.f, .2f }, { 0.f, 0.f, .2f }, in.apexMassKg );
			if ( made.addTet( 0u, 1u, 2u, 3u, material ) == UINT32_MAX )
				throw std::runtime_error( "addTet took no tetrahedron: the solver is off, or full" );
			made.rebuildAdjacency();
			return made;
		} )
		.step( []( HyperelasticFemSolver& solver, const Press& in, float dt ) {
			solver.nodes()[3].extForcePad = simd_make_float4( 0.f, 0.f, -in.pressForceN, 0.f );
			for ( long left = std::max( 1l, std::lround( dt / solver.config().substepDtS ) ); left > 0; --left )
				solver.stepSubstepCpu();
		} )
		.answer( []( const HyperelasticFemSolver& solver ) {
			const FemNodeGpu& apex = solver.nodes()[3];
			const FemTetForceOutputGpu& force = solver.tetForces()[0];
			const FemTetPlasticStateGpu& plastic = solver.plasticStates()[0];
			Dented out;
			out.apexPosM = apex.posInvMass.xyz;
			out.apexVelMps = apex.velDamp.xyz;
			out.detF = force.force0DetF.w;
			out.strainEnergyJ = force.force1Energy.w;
			out.vonMisesStressPa = force.force2VmStress.w;
			out.meanPressurePa = force.diagStressPad.y;
			out.plasticStrain = plastic.fpInvCol0Alpha.w;
			out.plasticJp = plastic.fpInvCol1Jp.w;
			out.yielded = force.diagStressPad.z > .5f;
			out.inverted = force.diagStressPad.w > .5f;
			return out;
		} )
		.over( "pressForceN", { { 0., 0. }, { .05, 0. }, { .1, 40. }, { .2, 40. }, { .25, 0. } } )
		.during( .6, 500. );

	bind.at( fem, "Stable Neo-Hookean and fiber stress through inversion", "Stress" )
		.config<HyperelasticFemAndDynamicSlicingConfig>()
		.input<Stretch>()
		.limit( "stretch", -1., 3. )
		.limit( "lateralStretch", .2, 3. )
		.limit( "shear", -1., 1. )
		.limit( "youngsModulusPa", 1.e3, 1.e9 )
		.limit( "poissonRatio", .01, .49 )
		.limit( "fiberK1Pa", 0., 1.e7 )
		.limit( "fiberK2", 0., 50. )
		.limit( "fiberAngleDeg", -90., 90. )
		.answer( []( const Stretch& in, const HyperelasticFemAndDynamicSlicingConfig& config ) {
			const FemMaterialGpu material = makeStableNeoHookeanMaterial( 1050.f, in.youngsModulusPa, in.poissonRatio, in.fiberK1Pa,
																		  in.fiberK2, config.maxFiberExpArg );
			FemMat3 deformation = fem_detail::matIdentity();
			deformation.c0.x = in.stretch;
			deformation.c1 = simd_make_float3( in.shear, in.lateralStretch, 0.f );
			deformation.c2.z = in.lateralStretch;
			const float angle = in.fiberAngleDeg * radPerDeg;
			const FemConstitutiveEval found = fem_detail::evalStableNeoHookeanHgo(
				deformation, material, simd_make_float3( std::cos( angle ), std::sin( angle ), 0.f ), simd_make_float3( 0.f, 0.f, 0.f ) );
			Stressed out;
			out.piolaAxialPa = found.P.c0.x;
			out.piolaLateralPa = found.P.c1.y;
			out.piolaShearPa = found.P.c1.x;
			out.energyDensity = found.energyDensity;
			out.detFe = found.detFe;
			out.fiberI4 = found.fiberI4;
			out.lameMuPa = material.lameMuPa;
			out.lameLambdaPa = material.lameLambdaPa;
			return out;
		} )
		.sweep( "stretch", -.5, 1.6 );

	bind.at( fem, "Von Mises and Drucker-Prager return mapping", "Yield" )
		.input<Strain>()
		.limit( "meanStrain", -.3, .3 )
		.limit( "deviatoricStrain", 0., .5 )
		.limit( "youngsModulusPa", 1.e3, 1.e9 )
		.limit( "poissonRatio", .01, .49 )
		.limit( "yieldStressPa", 10., 1.e7 )
		.limit( "hardeningModulusPa", -1.e5, 1.e6 )
		.limit( "frictionAngleDeg", 0., 65. )
		.limit( "plasticStrainBefore", 0., 2. )
		.answer( []( const Strain& in ) {
			const FemMaterialGpu material = solidOf( in.model, 2400.f, in.youngsModulusPa, in.poissonRatio, in.yieldStressPa,
													 in.hardeningModulusPa, in.frictionAngleDeg );
			FemMat3 total = fem_detail::matZero();
			total.c0.x = std::exp( in.meanStrain + in.deviatoricStrain );
			total.c1.y = std::exp( in.meanStrain - in.deviatoricStrain );
			total.c2.z = std::exp( in.meanStrain );
			FemMat3 plasticInverse = fem_detail::matIdentity(), elastic = total;
			Returned out;
			out.plasticStrain = in.plasticStrainBefore;
			float yielded = 0.f;
			fem_detail::applyMultiplicativePlasticity( total, material, plasticInverse, out.plasticStrain, out.plasticJp, elastic,
													   out.vonMisesStressPa, out.meanPressurePa, yielded );
			out.yielded = yielded > .5f;
			out.elasticStretch = simd_make_float3( elastic.c0.x, elastic.c1.y, elastic.c2.z );
			return out;
		} )
		.sweep( "meanStrain", -.1, .06 );

	bind.at( fem, "Swept-blade cut of a tetrahedral bar or cloth", "Slice" )
		.config<HyperelasticFemAndDynamicSlicingConfig>()
		.input<Cut>()
		.limit( "segments", 1, 16 )
		.limit( "bladeXM", -1., 1. )
		.limit( "bladeHalfSweepM", .01, 2. )
		.limit( "bladeBaseZM", -1., 2. )
		.limit( "bladeTipZM", -1., 2. )
		.limit( "separationImpulseMps", 0., 10. )
		.answer( []( const Cut& in, const HyperelasticFemAndDynamicSlicingConfig& config ) {
			SweptBladeSlicer slicer;
			slicer.initialize( config );
			const SweptBladeQuad blade{ simd_make_float3( in.bladeXM, -in.bladeHalfSweepM, in.bladeTipZM ),
										simd_make_float3( in.bladeXM, -in.bladeHalfSweepM, in.bladeBaseZM ),
										simd_make_float3( in.bladeXM, in.bladeHalfSweepM, in.bladeTipZM ),
										simd_make_float3( in.bladeXM, in.bladeHalfSweepM, in.bladeBaseZM ) };
			Severed out;
			if ( in.mesh == Cuttable::Cloth ) {
				SliceableClothMesh cloth;
				cloth.reserve( config.maxNodes, config.maxTriangles );
				cloth.buildGrid( in.segments, in.segments, 1.2f, 1.2f );
				out.componentsBefore = slicer.countClothComponents( cloth );
				out.slice = slicer.sliceCloth( cloth, blade, in.separationImpulseMps );
				out.verticesAfter = cloth.vertices.size();
				out.elementsAfter = cloth.triangles.size();
				for ( const SliceClothVertex& each : cloth.vertices )
					out.vertices.push_back( { each.pos, each.vel } );
			} else {
				SliceableTetMesh bar;
				bar.reserve( config.maxNodes, config.maxTets );
				bar.buildBar( in.segments, 2u, 2u, { -.5f, -.15f, 0.f }, { .5f, .15f, .3f }, 0u );
				out.componentsBefore = slicer.countTetComponents( bar );
				out.slice = slicer.sliceTetMesh( bar, blade, in.separationImpulseMps );
				out.verticesAfter = bar.vertices.size();
				out.elementsAfter = bar.tets.size();
				for ( const SliceTetVertex& each : bar.vertices )
					out.vertices.push_back( { each.pos, each.vel } );
			}
			return out;
		} )
		.sweep( "bladeXM", -.7, .7 );

	bind.at( diff, "Ballistic intercept solved by Adam on exact gradients" )
		.config<DifferentiablePhysicsEngineConfig>()
		.input<Shot>()
		.input<Search>()
		.limit( "launchSpeedMps", 1., 160. )
		.limit( "launchAngleRad", -1.45, 1.45 )
		.limit( "launchAzimuthRad", -3.14, 3.14 )
		.limit( "dragCoeffCd", 0., 2. )
		.limit( "dragAreaOver2Mass", 0., .5 )
		.limit( "windVelMps", -30., 30. )
		.limit( "targetPosM", -100., 100. )
		.limit( "steps", 1, 1024 )
		.limit( "dtS", .001, .05 )
		.limit( "maxIterations", 1, 600 )
		.limit( "learningRate", .001, 1. )
		.limit( "posTolM", 1.e-4, 1. )
		.make( rolloutEngine )
		.answer( []( DifferentiablePhysicsEngine engine, const Shot& in, const Search& search ) {
			BallisticParams shot = shotOf( in );
			Aimed out;
			out.solve = engine.solveBallisticInterceptAdam( shot, search.maxIterations, search.learningRate, search.posTolM );
			out.rollout = engine.forwardAndBackwardBallistic( shot );
			if ( !out.rollout.valid )
				throw std::runtime_error( "forwardAndBackwardBallistic rolled nothing out: the engine is off, or the steps are more than max_tape_steps" );
			out.launchSpeedMps = shot.launchSpeed;
			out.launchAngleRad = shot.launchAngleRad;
			out.launchAzimuthRad = shot.launchAzimuthRad;
			return out;
		} )
		.sweep( "maxIterations", 1, 350 );

	bind.at( diff, "Ballistic loss and its analytical gradients", "Gradients" )
		.config<DifferentiablePhysicsEngineConfig>()
		.input<Shot>( Shot{ 24.f, .58f, .15f, .47f, .025f, { -2.5f, 1.2f, .3f }, { 18.f, 2.f, 2.5f }, 80, .01f } )
		.limit( "launchSpeedMps", 1., 160. )
		.limit( "launchAngleRad", -1.45, 1.45 )
		.limit( "launchAzimuthRad", -3.14, 3.14 )
		.limit( "dragCoeffCd", 0., 2. )
		.limit( "dragAreaOver2Mass", 0., .5 )
		.limit( "windVelMps", -30., 30. )
		.limit( "targetPosM", -100., 100. )
		.limit( "steps", 1, 1024 )
		.limit( "dtS", .001, .05 )
		.make( rolloutEngine )
		.answer( []( DifferentiablePhysicsEngine engine, const Shot& in ) {
			const BallisticAdjointResult found = engine.forwardAndBackwardBallistic( shotOf( in ) );
			if ( !found.valid )
				throw std::runtime_error( "forwardAndBackwardBallistic rolled nothing out: the engine is off, or the steps are more than max_tape_steps" );
			return found;
		} )
		.sweep( "launchAngleRad", 0., 1.4 );

	bind.at( diff, "Bounce with friction, and gradients through the impact", "Bounce" )
		.config<DifferentiablePhysicsEngineConfig>()
		.input<Throw>()
		.limit( "initialPosM", -10., 10. )
		.limit( "initialVelMps", -30., 30. )
		.limit( "initialOmegaRadS", -60., 60. )
		.limit( "frictionMu", 0., 1.5 )
		.limit( "restitutionE", 0., 1. )
		.limit( "targetPosM", -20., 20. )
		.limit( "steps", 1, 1024 )
		.make( rolloutEngine )
		.answer( []( DifferentiablePhysicsEngine engine, const Throw& in ) {
			RigidBounceParams ball;
			ball.initialPos = wide( in.initialPosM );
			ball.initialVel = wide( in.initialVelMps );
			ball.initialOmega = wide( in.initialOmegaRadS );
			ball.frictionMu = in.frictionMu;
			ball.restitutionE = in.restitutionE;
			ball.targetPos = wide( in.targetPosM );
			ball.steps = in.steps;
			const RigidBounceAdjointResult found = engine.forwardAndBackwardRigidBounce( ball );
			if ( !found.valid )
				throw std::runtime_error( "forwardAndBackwardRigidBounce rolled nothing out: the engine is off, or the steps are more than max_tape_steps" );
			return found;
		} )
		.sweep( "frictionMu", 0., .6 );

	bind.at( diff, "Limb reach torques solved by L-BFGS", "Reach" )
		.config<DifferentiablePhysicsEngineConfig>()
		.input<Reach>()
		.limit( "linkCount", 1, 8 )
		.limit( "targetEndEffectorM", -2., 2. )
		.limit( "steps", 1, 64 )
		.limit( "dtS", .001, .05 )
		.limit( "kd", 0., 10. )
		.limit( "terminalVelWeight", 0., 1. )
		.limit( "torqueRegWeight", 0., .01 )
		.limit( "maxIterations", 1, 200 )
		.limit( "posTolM", 1.e-4, 1. )
		.make( rolloutEngine )
		.answer( []( DifferentiablePhysicsEngine engine, const Reach& in ) {
			ArticulatedLimbSpec limb;
			limb.linkCount = in.linkCount;
			limb.steps = in.steps;
			limb.dtS = in.dtS;
			limb.kp = 0.;
			limb.kd = in.kd;
			limb.terminalVelWeight = in.terminalVelWeight;
			limb.torqueRegWeight = in.torqueRegWeight;
			limb.targetEndEffector = DiffVec2{ double( in.targetEndEffectorM.x ), double( in.targetEndEffectorM.y ) };
			std::vector<double> torques( size_t( in.steps ) * in.linkCount, 0. ), gradient( torques.size(), 0. );
			Reached out;
			out.solve = engine.solveArticulatedReachLbfgs( limb, torques, in.maxIterations, in.posTolM );
			out.rollout = engine.forwardAndBackwardArticulated( limb, torques, gradient );
			if ( !out.rollout.valid )
				throw std::runtime_error( "forwardAndBackwardArticulated rolled nothing out: the engine is off, or the links or steps are more than it holds" );
			for ( size_t step = 0; step < in.steps; ++step )
				out.shoulderTorqueNm.push_back( torques[step * in.linkCount] );
			return out;
		} )
		.line( "shoulderTorqueNm", "seconds", 0., .675 )
		.sweep( "maxIterations", 1, 200 );

	bind.at( modal, "Struck body ringing, by where it is struck" )
		.config<ModalVibroAcousticsConfig>()
		.input<Strike>()
		.limit( "requestedModes", 1, 64 )
		.limit( "impulseNs", 0., 5. )
		.limit( "normU", 0., 1. )
		.limit( "normV", 0., 1. )
		.limit( "normW", 0., 1. )
		.limit( "strikes", 0, 8 )
		.make( []( const ModalVibroAcousticsConfig& config, const Strike& in ) {
			auto made = std::make_unique<Instrument>();
			made->engine.initialize( config );
			made->bank = makePresetModalBank( in.preset, config.sampleRateHz, in.requestedModes );
			made->body = made->engine.registerBody( made->bank );
			if ( made->body == UINT32_MAX )
				throw std::runtime_error( "registerBody took no body: the engine is off, or the preset has no mode under the sample rate" );
			return made;
		} )
		.step( []( Instrument& rings, const Strike& in, const ModalVibroAcousticsConfig& config, float dt ) {
			if ( in.strikes > rings.struck )
				rings.engine.applyStrikeImpulse( rings.body, in.impulseNs, in.normU, in.normV, in.normW );
			rings.struck = in.strikes;
			constexpr size_t window = 4096;
			for ( long left = std::max( 1l, std::lround( dt * config.sampleRateHz / float( config.blockSamples ) ) ); left > 0; --left ) {
				rings.engine.processBlockCpu( config.blockSamples );
				const std::span<const float> block = rings.engine.bodyAudioSpan( rings.body, config.blockSamples );
				rings.heard.insert( rings.heard.end(), block.begin(), block.end() );
			}
			if ( rings.heard.size() > window )
				rings.heard.erase( rings.heard.begin(), rings.heard.end() - window );
		} )
		.answer( []( const Instrument& rings, const Strike& in, const ModalVibroAcousticsConfig& config ) {
			const ModalBodyStatusGpu& status = rings.engine.bodyStatus( rings.body );
			Rung out;
			out.rmsAudioAmplitude = status.rmsAudioAmplitude;
			out.peakAudioAmplitude = status.peakAudioAmplitude;
			out.firstModeAmplitude = measureSpectralAmplitudeAtHz( rings.heard, config.sampleRateHz, rings.bank.modeFrequencyHz( 0u ) );
			out.secondModeAmplitude = measureSpectralAmplitudeAtHz( rings.heard, config.sampleRateHz, rings.bank.modeFrequencyHz( 1u ) );
			out.currentStrainEnergyJ = status.currentStrainEnergyJ;
			out.peakStrainEnergyJ = status.peakStrainEnergyJ;
			out.dominantModeIndex = status.dominantModeIndex;
			out.shatterTriggered = status.shatterTriggered != 0u;
			const std::span<const float> block = rings.engine.bodyAudioSpan( rings.body, config.blockSamples );
			out.audio.assign( block.begin(), block.end() );
			const ModalBodyDescGpu& body = rings.engine.bodies()[rings.body];
			for ( uint32_t i = 0; i < body.modeCount; ++i ) {
				const ModalModeGpu& mode = rings.engine.modes()[body.modeOffset + i];
				out.modes.push_back( { rings.bank.modeFrequencyHz( i ), mode.dampingRatio, mode.decaySigmaPerS, mode.effectiveMassKg,
									   modal_detail::evaluateModeShape3D( mode, in.normU, in.normV, in.normW ),
									   rings.engine.states()[body.modeOffset + i].peakEnergyJ } );
			}
			return out;
		} )
		.line( "audio", "blockTimeS", 0., 256. / 48000. )
		.over( "strikes", { { 0., 1. }, { .25, 2. } } )
		.over( "normU", { { 0., .5 }, { .25, .5 }, { .25, .25 } } )
		.during( .5, 187.5 );

	bind.at( modal, "Sympathetic resonance and shatter under a tone", "Resonance" )
		.config<ModalVibroAcousticsConfig>()
		.input<Tone>()
		.limit( "splDb", 40., 170. )
		.limit( "driveFrequencyHz", 20., 20000. )
		.limit( "durationS", .01, 1. )
		.answer( []( const Tone& in, const ModalVibroAcousticsConfig& config ) {
			// One body is all that rings here, so the engine is made with room for one.
			ModalVibroAcousticsConfig one = config;
			one.maxBodies = 1;
			ModalVibroAcousticsEngine engine;
			engine.initialize( one );
			const ModalBodyBank bank = makePresetModalBank( in.preset, config.sampleRateHz, 16u );
			const uint32_t body = engine.registerBody( bank );
			if ( body == UINT32_MAX )
				throw std::runtime_error( "registerBody took no body: the engine is off, or the preset has no mode under the sample rate" );
			Resonated out;
			out.peakPressurePa = splDbToPeakPressurePa( in.splDb );
			for ( long left = std::max( 1l, std::lround( in.durationS * config.sampleRateHz / float( config.blockSamples ) ) ); left > 0; --left ) {
				engine.fillSinePressureWave( out.peakPressurePa, in.driveFrequencyHz, engine.sampleCursor(), config.blockSamples );
				engine.processBlockCpu( config.blockSamples );
			}
			const ModalBodyStatusGpu& status = engine.bodyStatus( body );
			out.peakStrainEnergyJ = status.peakStrainEnergyJ;
			out.fractureStrainEnergyJ = bank.desc.fractureStrainEnergyJ;
			out.shatterTriggered = status.shatterTriggered != 0u;
			out.shatterSampleIndex = status.shatterSampleIndex;
			out.fundamentalHz = bank.modeFrequencyHz( 0u );
			out.rmsAudioAmplitude = status.rmsAudioAmplitude;
			return out;
		} )
		.sweep( "driveFrequencyHz", 500., 540. );

	bind.at( modal, "Eigenmodes of a mass-spring chain by Jacobi", "Eigenmodes" )
		.config<ModalVibroAcousticsConfig>()
		.input<Chain>()
		.limit( "masses", 1, 24 )
		.limit( "massKg", .001, 1000. )
		.limit( "stiffnessNPerM", 1., 1.e10 )
		.limit( "rayleighAlpha", 0., 100. )
		.limit( "rayleighBeta", 0., 1.e-4 )
		.answer( []( const Chain& in, const ModalVibroAcousticsConfig& config ) {
			const size_t count = in.masses;
			const std::vector<double> masses( count, in.massKg );
			std::vector<double> stiffness( count * count, 0. );
			for ( size_t i = 0; i < count; ++i ) {
				// A spring on either side, but for the last, which has one unless it is held as well.
				stiffness[i * count + i] = ( i + 1 < count || in.lastHeldToo ? 2. : 1. ) * in.stiffnessNPerM;
				if ( i + 1 < count )
					stiffness[i * count + i + 1] = stiffness[( i + 1 ) * count + i] = -in.stiffnessNPerM;
			}
			const ModalBodyBank bank = makeFemGeneralizedEigenmodeBank( masses, stiffness, in.masses, config.sampleRateHz, in.rayleighAlpha,
																		in.rayleighBeta, 10.f, .1f );
			Eigenmodes out;
			for ( uint32_t i = 0; i < bank.modeCount; ++i )
				out.modes.push_back( { bank.modeFrequencyHz( i ), bank.modes[i].dampingRatio, bank.modes[i].decaySigmaPerS,
									   bank.modes[i].effectiveMassKg } );
			if ( bank.modeCount ) {
				out.lowestHz = bank.modeFrequencyHz( 0u );
				out.highestHz = bank.modeFrequencyHz( bank.modeCount - 1u );
			}
			return out;
		} )
		.sweep( "stiffnessNPerM", 1.e4, 1.e8 );
} };

} // namespace
