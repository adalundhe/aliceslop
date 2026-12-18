// Physics: contact that lets nothing through, what two solvers owe each other where they meet, and how a contact
// grips, slides, floats and heats.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp"
#include "Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp"

#include <span>

using namespace engine::physics::frontier;

namespace {

constexpr float radPerDeg = float( M_PI ) / 180.f;

// --- A stack of cloth on a blade -----------------------------------------------------------------------

// The engine test's sheets of cloth, one above the other, thrown down on a roof of two slopes that is as thin as
// a blade and stands still. The roof is as large as the broad phase's cells reach across as they are set; the
// test's is 35 cm by 50 cm a side, and sets the cells larger for it.
struct Stack {
	uint32_t layers = 3;
	float dropSpeedMps = 20.f, firstGapM = .008f, layerGapM = .006f;
	float sheetMassKg = .18f, springStiffnessNpm = 240.f;
	float bladeHalfLengthM = .17f;
	simd_float3 gravityMps2{ 0.f, 0.f, -9.80665f };
	float velocityDampingPerS = .25f;
};
// A sheet is three vertices by three and 24 cm wide; the roof falls 5 cm over the 30 cm to either side.
constexpr uint32_t sheetSide = 3, roofVertices = 6;
constexpr float sheetWidthM = .24f, roofReachM = .3f, roofFallM = .05f;

struct Pile {
	IpcBarrierContactSolver solver;
	uint32_t layers = 0;
};

struct Stopped {
	// The middle of the lowest sheet and of the highest. The ridge of the roof is at a height of nothing.
	float lowestSheetHeightM = 0.f, highestSheetHeightM = 0.f;
	// The engine's own measure over every pair there is, whether its broad phase saw the pair or not.
	float exactMinClearanceM = 0.f;
	uint32_t exactZeroCrossings = 0;
	IpcOverflowTelemetryGpu overflow{};
	uint64_t allocatedBytes = 0;
	std::vector<simd_float3> posM;
};

void must( bool taken, const char* what ) {
	if ( !taken )
		throw std::runtime_error( std::string( "The solver took no more " ) + what + ": it is disabled, or its capacity is spent" );
}

// --- One pair ------------------------------------------------------------------------------------------

// One point over one triangle, or one edge over another: how near, and how fast along it.
struct Near {
	IpcPairKind kind = kIpcPairPointTriangle;
	float distanceM = .002f, slipSpeedMps = .004f;
	// The normal force of the step before, by which friction is lagged. At nothing it is the barrier's own.
	float laggedNormalForceN = 0.f;
	// Between two edges. The nearer they are to parallel, the less of the barrier the mollifier leaves.
	float edgeAngleDeg = 90.f;
};

// IpcPairEvalOutputGpu with what repels put first, and what the pair's first vertex is pushed with.
struct Repelled {
	float normalForceMagN = 0.f, frictionForceMagN = 0.f, barrierValue = 0.f, barrierGrad = 0.f, barrierHessSpd = 0.f;
	bool active = false;
	simd_float3 forceN{};
	float edgeMollifierWeight = 1.f;
	// The friction mollifier's own functions at this slip.
	float mollifierF0 = 0.f, mollifierF1 = 0.f, mollifierF1OverU = 0.f, mollifierF2 = 0.f;
	float slipSpeedMps = 0.f, distanceM = 0.f;
};

[[nodiscard]] Repelled repelled( const IpcBarrierContactSolver& solver, const IpcBarrierContactSolverConfig& config, const Near& in ) {
	IpcContactPairGpu pair{};
	pair.kind = in.kind;
	pair.laggedNormalForceN = in.laggedNormalForceN;
	const simd_float3 slip{ in.slipSpeedMps, 0.f, 0.f }, still{};
	simd_float3 at[4], speed[4] = { slip, still, still, still };
	Repelled out;
	if ( in.kind == kIpcPairEdgeEdge ) {
		const simd_float3 along{ .5f * std::cos( in.edgeAngleDeg * radPerDeg ), .5f * std::sin( in.edgeAngleDeg * radPerDeg ), 0.f };
		at[0] = { -.5f, 0.f, in.distanceM };
		at[1] = { .5f, 0.f, in.distanceM };
		at[2] = -along;
		at[3] = along;
		speed[1] = slip;
		out.edgeMollifierWeight = ipcEdgeEdgeMollifierWeight( at[0], at[1], at[2], at[3], config.edgeMollifierEps );
	} else {
		at[0] = { .25f, .25f, in.distanceM };
		at[1] = { 0.f, 0.f, 0.f };
		at[2] = { 1.f, 0.f, 0.f };
		at[3] = { 0.f, 1.f, 0.f };
	}
	simd_float3 forces[4], hessDiag[4];
	IpcPairEvalOutputGpu told{};
	ipcEvaluatePairForceAndHessDiag( pair, at[0], at[1], at[2], at[3], speed[0], speed[1], speed[2], speed[3],
									 solver.makeUniforms( 1.f / 60.f ), forces, hessDiag, told );
	out.normalForceMagN = told.normalForceMagN;
	out.frictionForceMagN = told.frictionForceMagN;
	out.barrierValue = told.barrierValue;
	out.barrierGrad = told.barrierGrad;
	out.barrierHessSpd = told.barrierHessSpd;
	out.active = told.activeFlag > 0.f;
	out.forceN = forces[0];
	out.mollifierF0 = ipcFrictionMollifierF0( in.slipSpeedMps, config.frictionEpsVMps );
	out.mollifierF1 = ipcFrictionMollifierF1( in.slipSpeedMps, config.frictionEpsVMps );
	out.mollifierF1OverU = ipcFrictionMollifierF1OverU( in.slipSpeedMps, config.frictionEpsVMps );
	out.mollifierF2 = ipcFrictionMollifierF2( in.slipSpeedMps, config.frictionEpsVMps );
	out.slipSpeedMps = told.slipSpeedMps;
	out.distanceM = told.distanceM;
	return out;
}

// --- Something that falls through something --------------------------------------------------------------

// A point over the engine test's triangle and an edge over another, which drop this far in one step.
struct Fall {
	float clearanceM = .01f, dropM = 1.f;
	// Where over the triangle the point is. The triangle reaches a metre either way.
	simd_float2 pointOffsetM{};
	float edgeAngleDeg = 90.f, minSeparationM = 0.f;
};
// IpcCcdQueryResult, with the time first.
struct Impact {
	float toi = 1.f;
	bool hit = false;
	uint32_t subdivisionsUsed = 0;
};
struct Swept {
	Impact pointTriangle, edgeEdge;
};

[[nodiscard]] Impact impactOf( const IpcCcdQueryResult& found ) { return { found.toi, found.hit, found.subdivisionsUsed }; }

// --- Two solvers and a link ------------------------------------------------------------------------------

// The engine test's first two bodies and the link between them: a heavy rigid ball of half a metre at the
// origin, and a light segment of rope, a box 40 cm long, at ( 0.6, 0.15, 0.05 ).
struct Joined {
	CouplingLinkKind kind = CouplingLinkKind::BilateralPin3Dof;
	float massAKg = 200.f;
	simd_float3 velAMps{ 3.2f, -1.4f, .6f }, angVelARadS{ .4f, -.8f, 1.2f };
	float massBKg = 5.f;
	simd_float3 velBMps{ -2.f, 2.5f, -.4f }, angVelBRadS{ -1.5f, .9f, -2.f };
	simd_float3 anchorWorldM{ .48f, .08f, .02f };
	// For a contact, from the second body to the first.
	simd_float3 normal{ -1.f, 0.f, 0.f };
	float complianceLinear = 0.f, restitution = 0.f, frictionCoeff = .5f, rollingArmM = 0.f, spinArmM = 0.f;
	simd_float3 targetRelVelMps{};
	bool activeEnergyInjection = false;
	float dtS = 1.f / 60.f;
};

struct Coupled {
	// What the two were left with.
	simd_float3 velBMps{}, angVelBRadS{}, velAMps{}, angVelARadS{};
	CouplerStepTelemetry telemetry{};
	CouplerMomentumSnapshot before{}, after{};
};

// The engine test's chain across four solvers: a rigid ball, a segment of rope pinned to it off its middle, a
// vertex of cloth pinned to the end of the rope, and a parcel of liquid that drags on the cloth where it is.
struct Chain {
	float rigidMassKg = 200.f, ropeMassKg = 5.f, clothMassKg = 1.f, liquidMassKg = 1.f;
	float complianceLinear = 0.f, dtS = 1.f / 60.f;
};
// One body of the chain as it was left.
struct Member {
	CouplingDomainId domain = kCouplingDomainRigid;
	float massKg = 0.f;
	simd_float3 linearVelMps{}, angularVelRadS{};
};
// CouplerStepTelemetry, with what the coupling took and cost put first, and the bodies.
struct Chained {
	double deltaKineticEnergyJ = 0., maxBilateralRelVelMps = 0.;
	uint32_t cgIterationsUsed = 0, passivityClampCount = 0;
	double relativeLinearMomentumError = 0., relativeAngularMomentumError = 0.;
	uint64_t allocatedBytes = 0;
	std::vector<Member> bodies;
};

// --- A contact that slides -------------------------------------------------------------------------------

// The engine test's contact on a wet floor: a pad of 15 mm under 25 N in 4 mm of water.
struct Rub {
	float normalForceN = 25.f, slipSpeedMps = 3.f;
	float filmDepthM = .004f, biofilm01 = 0.f, stiction01 = 0.f;
	// A patch that is given. With either at nothing it is Hertz's, of the load, the two radii and the modulus.
	float explicitSemiMajorA = .015f, explicitSemiMinorB = .015f;
	float radius1M = .08f, radius2M = .04f, effectiveModulusPa = 2.e8f;
	float muStatic = .8f, muKinetic = .62f, muRolling = .035f, rmsRoughnessM = 5.e-5f;
	float liquidViscosityPaS = .001002f, contactAngleRad = .436332f;
	// About an axis in the floor, across the slip, and about the upright.
	float rollSpeedRadS = 0.f, spinSpeedRadS = 0.f;
};

// The engine test's contact as it stands there, in water at 20 C, which the bindings change a few values of.
[[nodiscard]] TribologyContactInputGpu testContact() {
	TribologyContactInputGpu in{};
	in.normalZ = 1.f;
	in.normalForceN = 450.f;
	in.effectiveModulusPa = 2.e8f;
	in.radius1M = .08f;
	in.radius2M = .04f;
	in.muStatic = .8f;
	in.muKinetic = .62f;
	in.muRolling = .035f;
	in.rmsRoughnessM = 5.e-5f;
	in.liquidViscosityPaS = .001002f;
	in.liquidDensityKgM3 = 998.2f;
	in.surfaceTensionNpm = .0728f;
	in.contactAngleRad = .436332f;
	in.ambientTempK = in.prevTempK = 293.15f;
	in.thermalEffusivitySum = 12000.f;
	in.baseModalFreqHz = 1800.f;
	in.modalForceRefN = 100.f;
	in.tangentHintX = 1.f;
	in.domainA = in.domainB = kCouplingDomainRigid;
	return in;
}

// TribologyContactOutputGpu, with its vectors put together and the friction first.
struct Rubbed {
	float effectiveMu = 0.f;
	TribologyLubricationRegime regime = kTribRegimeBoundary;
	float tallianLambda = 0.f, solidLoadFrac = 0.f, tangentialForceMagN = 0.f;
	simd_float3 tangentialForceN{};
	float capillaryAdhesionN = 0.f;
	float semiMajorA = 0.f, semiMinorB = 0.f, contactAreaM2 = 0.f, meanPressurePa = 0.f;
	float rollingTorqueMagNm = 0.f;
	simd_float3 rollingTorqueNm{};
	float spinTorqueMagNm = 0.f;
	simd_float3 spinTorqueNm{};
	float frictionalPowerW = 0.f, rotationalPowerW = 0.f, flashTempRiseK = 0.f, interfaceTempK = 0.f;
	float sparkProb01 = 0.f, squealFreqHz = 0.f, squealAmp01 = 0.f;
};

// The engine test's steel edge ground along stone under the load its squeal is tested with: it is drawn faster,
// water is thrown on it, and it stops.
struct Grind {
	float normalForceN = 200.f, slipSpeedMps = 0.f, filmDepthM = 0.f;
	float effectiveModulusPa = 1.e11f, thermalEffusivitySum = 14000.f, sparkSusceptibility01 = .95f;
	float ambientTempK = 293.15f, baseModalFreqHz = 1800.f, modalForceRefN = 100.f;
	float muStatic = .8f, muKinetic = .62f;
};
struct Hot {
	UnifiedMultiphysicsCouplerAndTribology system;
	// What the contact was left at, which the next step begins from.
	float prevTempK = 0.f;
	TribologyContactOutputGpu last{};
};
struct Heated {
	float interfaceTempK = 0.f, flashTempRiseK = 0.f, frictionalPowerW = 0.f, sparkProb01 = 0.f;
	float squealAmp01 = 0.f, squealFreqHz = 0.f, effectiveMu = 0.f;
	TribologyLubricationRegime regime = kTribRegimeBoundary;
	float tangentialForceMagN = 0.f, semiMajorA = 0.f, meanPressurePa = 0.f;
};

[[nodiscard]] TribologyContactOutputGpu evaluated( const UnifiedMultiphysicsCouplerAndTribology& system,
													   const TribologyContactInputGpu& contact, float dt ) {
	if ( !system.isEnabled() )
		throw std::runtime_error( "The coupler is disabled, and evaluates no contact" );
	TribologyContactOutputGpu out{};
	system.evaluateTribologyBatchCpu( std::span( &contact, 1 ), dt, std::span( &out, 1 ) );
	return out;
}

const orra::bench::Bound contact{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp",
			 "Fast cloth layers stopped intersection-free on a thin blade" )
		.config<IpcBarrierContactSolverConfig>()
		.input<Stack>()
		.limit( "layers", 1, 6 )
		.limit( "dropSpeedMps", 0., 80. )
		.limit( "firstGapM", .001, .2 )
		.limit( "layerGapM", .001, .05 )
		.limit( "sheetMassKg", .01, 5. )
		.limit( "springStiffnessNpm", 0., 5000. )
		.limit( "bladeHalfLengthM", .13, .6 )
		.limit( "gravityMps2", -400., 400. )
		.limit( "velocityDampingPerS", 0., 10. )
		.make( []( const IpcBarrierContactSolverConfig& config, const Stack& in ) {
			Pile made{ IpcBarrierContactSolver( config ), in.layers };
			IpcBarrierContactSolver& solver = made.solver;
			// The roof: a ridge along y, and an eave to either side of it. It weighs nothing and is not moved.
			const uint32_t roof = 100u, thin = kIpcVertKinematic | kIpcVertThinShell;
			uint32_t ridge[2], left[2], right[2];
			for ( uint32_t end = 0; end < 2; ++end ) {
				const float y = end ? in.bladeHalfLengthM : -in.bladeHalfLengthM;
				ridge[end] = solver.addVertex( { 0.f, y, 0.f }, {}, 0.f, roof, thin );
				left[end] = solver.addVertex( { -roofReachM, y, -roofFallM }, {}, 0.f, roof, thin );
				right[end] = solver.addVertex( { roofReachM, y, -roofFallM }, {}, 0.f, roof, thin );
				must( right[end] != kIpcInvalidIndex, "vertices" );
			}
			must( solver.addTriangle( left[0], ridge[0], ridge[1], roof ) != kIpcInvalidIndex &&
					  solver.addTriangle( left[0], ridge[1], left[1], roof ) != kIpcInvalidIndex &&
					  solver.addTriangle( ridge[0], right[0], right[1], roof ) != kIpcInvalidIndex &&
					  solver.addTriangle( ridge[0], right[1], ridge[1], roof ) != kIpcInvalidIndex,
				  "triangles" );
			must( solver.addEdge( ridge[0], ridge[1], roof ) != kIpcInvalidIndex &&
					  solver.addEdge( left[0], ridge[0], roof ) != kIpcInvalidIndex &&
					  solver.addEdge( ridge[0], right[0], roof ) != kIpcInvalidIndex &&
					  solver.addEdge( left[1], ridge[1], roof ) != kIpcInvalidIndex &&
					  solver.addEdge( ridge[1], right[1], roof ) != kIpcInvalidIndex,
				  "edges" );
			// The sheets, each a square of triangles with a spring along every edge and across every square.
			const float pitch = sheetWidthM / float( sheetSide - 1 ), across = pitch * std::sqrt( 2.f );
			const float invMass = float( sheetSide * sheetSide ) / in.sheetMassKg;
			for ( uint32_t layer = 0; layer < in.layers; ++layer ) {
				const uint32_t first = uint32_t( solver.vertices().size() ), body = 1u + layer;
				const auto vertex = [&]( uint32_t i, uint32_t j ) { return first + j * sheetSide + i; };
				for ( uint32_t j = 0; j < sheetSide; ++j )
					for ( uint32_t i = 0; i < sheetSide; ++i )
						must( solver.addVertex( { float( i ) * pitch - sheetWidthM / 2.f, float( j ) * pitch - sheetWidthM / 2.f,
												  in.firstGapM + float( layer ) * in.layerGapM },
												{ 0.f, 0.f, -in.dropSpeedMps }, invMass, body ) != kIpcInvalidIndex,
							  "vertices" );
				for ( uint32_t j = 0; j + 1 < sheetSide; ++j )
					for ( uint32_t i = 0; i + 1 < sheetSide; ++i ) {
						must( solver.addTriangle( vertex( i, j ), vertex( i + 1, j ), vertex( i + 1, j + 1 ), body ) != kIpcInvalidIndex &&
								  solver.addTriangle( vertex( i, j ), vertex( i + 1, j + 1 ), vertex( i, j + 1 ), body ) != kIpcInvalidIndex,
							  "triangles" );
						must( solver.addEdge( vertex( i, j ), vertex( i + 1, j + 1 ), body ) != kIpcInvalidIndex, "edges" );
						must( solver.addElasticSpring( vertex( i, j ), vertex( i + 1, j + 1 ), across, in.springStiffnessNpm ) &&
								  solver.addElasticSpring( vertex( i + 1, j ), vertex( i, j + 1 ), across, in.springStiffnessNpm * .5f ),
							  "springs" );
					}
				for ( uint32_t j = 0; j < sheetSide; ++j )
					for ( uint32_t i = 0; i + 1 < sheetSide; ++i ) {
						must( solver.addEdge( vertex( i, j ), vertex( i + 1, j ), body ) != kIpcInvalidIndex &&
								  solver.addEdge( vertex( j, i ), vertex( j, i + 1 ), body ) != kIpcInvalidIndex,
							  "edges" );
						must( solver.addElasticSpring( vertex( i, j ), vertex( i + 1, j ), pitch, in.springStiffnessNpm ) &&
								  solver.addElasticSpring( vertex( j, i ), vertex( j, i + 1 ), pitch, in.springStiffnessNpm ),
							  "springs" );
					}
			}
			return made;
		} )
		.step( []( Pile& pile, const Stack& in, float dt ) { return pile.solver.step( dt, in.gravityMps2, in.velocityDampingPerS ); } )
		.answer( []( const Pile& pile ) {
			const auto vertices = pile.solver.vertices();
			const uint32_t middle = roofVertices + sheetSide * sheetSide / 2, sheet = sheetSide * sheetSide;
			Stopped out;
			out.lowestSheetHeightM = vertices[middle].posZ;
			out.highestSheetHeightM = vertices[middle + ( pile.layers - 1 ) * sheet].posZ;
			out.exactMinClearanceM = pile.solver.computeMinClearanceM( &out.exactZeroCrossings );
			out.overflow = pile.solver.lastOverflowTelemetry();
			out.allocatedBytes = pile.solver.allocatedBytes();
			for ( const IpcVertexGpu& each : vertices )
				out.posM.push_back( simd_float3{ each.posX, each.posY, each.posZ } );
			return out;
		} )
		// It lies there, is pressed down as by fifteen times its weight, and is let go.
		.over( "gravityMps2.z", { { 0., -9.80665 }, { .5, -9.80665 }, { .5, -150. }, { .75, -150. }, { .75, -9.80665 } } )
		.during( 1., 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp",
			 "Barrier energy, force and stiffness across the activation distance", "Barrier" )
		.config<IpcBarrierContactSolverConfig>()
		.input<Near>()
		.limit( "distanceM", 0., .05 )
		.limit( "slipSpeedMps", 0., 1. )
		.limit( "laggedNormalForceN", 0., 10000. )
		.limit( "edgeAngleDeg", 0., 90. )
		.make( []( const IpcBarrierContactSolverConfig& config ) { return IpcBarrierContactSolver( config ); } )
		.answer( []( const IpcBarrierContactSolver& solver, const IpcBarrierContactSolverConfig& config, const Near& in ) {
			return repelled( solver, config, in );
		} )
		.sweep( "distanceM", .0002, .0075 );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp",
			 "Smooth Coulomb friction from stick to slip", "Friction" )
		.config<IpcBarrierContactSolverConfig>()
		// A hundred newtons on the pair, as in the engine's test, and a slip inside the stick zone.
		.input( Near{ kIpcPairPointTriangle, .002f, .004f, 100.f, 90.f } )
		.limit( "distanceM", 0., .05 )
		.limit( "slipSpeedMps", 0., 1. )
		.limit( "laggedNormalForceN", 0., 10000. )
		.limit( "edgeAngleDeg", 0., 90. )
		.make( []( const IpcBarrierContactSolverConfig& config ) { return IpcBarrierContactSolver( config ); } )
		.answer( []( const IpcBarrierContactSolver& solver, const IpcBarrierContactSolverConfig& config, const Near& in ) {
			return repelled( solver, config, in );
		} )
		.sweep( "slipSpeedMps", 0., .04 );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp",
			 "Tight-inclusion time of impact and its subdivision cost", "Ccd" )
		.config<IpcBarrierContactSolverConfig>()
		.input<Fall>()
		.limit( "clearanceM", 0., 1. )
		.limit( "dropM", 0., 10. )
		.limit( "pointOffsetM", -1.5, 1.5 )
		.limit( "edgeAngleDeg", 0., 90. )
		.limit( "minSeparationM", 0., .1 )
		.answer( []( const Fall& in, const IpcBarrierContactSolverConfig& config ) {
			const simd_float3 a{ -1.f, -1.f, 0.f }, b{ 1.f, -1.f, 0.f }, c{ 0.f, 1.f, 0.f };
			const simd_float3 drop{ 0.f, 0.f, -in.dropM }, point{ in.pointOffsetM.x, in.pointOffsetM.y, in.clearanceM };
			const simd_float3 first{ -.5f, 0.f, in.clearanceM }, second{ .5f, 0.f, in.clearanceM };
			const simd_float3 along{ .5f * std::cos( in.edgeAngleDeg * radPerDeg ), .5f * std::sin( in.edgeAngleDeg * radPerDeg ), 0.f };
			return Swept{ impactOf( ipcTightInclusionCcdPT( point, point + drop, a, a, b, b, c, c, in.minSeparationM, config.ccdToiTolerance,
															 config.maxCcdSubdivisions ) ),
						  impactOf( ipcTightInclusionCcdEE( first, first + drop, second, second + drop, -along, -along, along, along,
															 in.minSeparationM, config.ccdToiTolerance, config.maxCcdSubdivisions ) ) };
		} )
		.sweep( "dropM", .001, 1. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp",
			 "Momentum-conserving impulse between two coupled solver domains" )
		.config<UnifiedMultiphysicsCouplerAndTribologyConfig>()
		.input<Joined>()
		.limit( "massAKg", 0., 10000. )
		.limit( "massBKg", 0., 10000. )
		.limit( "velAMps", -50., 50. )
		.limit( "velBMps", -50., 50. )
		.limit( "angVelARadS", -50., 50. )
		.limit( "angVelBRadS", -50., 50. )
		.limit( "anchorWorldM", -2., 2. )
		.limit( "normal", -1., 1. )
		.limit( "complianceLinear", 0., 10. )
		.limit( "restitution", 0., 1. )
		.limit( "frictionCoeff", 0., 2. )
		.limit( "rollingArmM", 0., .2 )
		.limit( "spinArmM", 0., .2 )
		.limit( "targetRelVelMps", -20., 20. )
		.limit( "dtS", 0., .1 )
		.answer( []( const UnifiedMultiphysicsCouplerAndTribologyConfig& config, const Joined& in ) {
			UnifiedMultiphysicsCouplerAndTribology coupler( config );
			CouplingLinkDesc link;
			link.kind = in.kind;
			link.bodyA = coupler.addBody(
				CoupledBodyState::makeRigidSphere( kCouplingDomainRigid, in.massAKg, .5f, {}, in.velAMps, in.angVelARadS ) );
			link.bodyB = coupler.addBody( CoupledBodyState::makeRigidBox( kCouplingDomainCosseratRope, in.massBKg, { .2f, .04f, .04f },
																		  { .6f, .15f, .05f }, in.velBMps, in.angVelBRadS ) );
			link.anchorWorldM = in.anchorWorldM;
			link.normal = in.normal;
			link.targetRelVelMps = in.targetRelVelMps;
			link.complianceLinear = in.complianceLinear;
			link.restitution = in.restitution;
			link.frictionCoeff = in.frictionCoeff;
			link.rollingArmM = in.rollingArmM;
			link.spinArmM = in.spinArmM;
			link.activeEnergyInjection = in.activeEnergyInjection;
			if ( link.bodyA == kCouplerInvalidBody || link.bodyB == kCouplerInvalidBody || coupler.addLink( link ) == kCouplerInvalidBody )
				throw std::runtime_error( "The coupler took no two bodies and a link: it is disabled, or its capacity is spent" );
			Coupled out;
			out.before = coupler.computeTotalMomentum();
			out.telemetry = coupler.stepCoupler( in.dtS, false );
			out.after = coupler.computeTotalMomentum();
			const auto bodies = coupler.bodies();
			out.velAMps = bodies[link.bodyA].linearVelMps;
			out.angVelARadS = bodies[link.bodyA].angularVelRadS;
			out.velBMps = bodies[link.bodyB].linearVelMps;
			out.angVelBRadS = bodies[link.bodyB].angularVelRadS;
			return out;
		} )
		.sweep( "massAKg", .5, 1000. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp",
			 "Monolithic coupling of a chain across four solvers", "Chain" )
		.config<UnifiedMultiphysicsCouplerAndTribologyConfig>()
		.input<Chain>()
		.limit( "rigidMassKg", 0., 100000. )
		.limit( "ropeMassKg", .01, 1000. )
		.limit( "clothMassKg", .01, 1000. )
		.limit( "liquidMassKg", .01, 1000. )
		.limit( "complianceLinear", 0., 10. )
		.limit( "dtS", 0., .1 )
		.answer( []( const UnifiedMultiphysicsCouplerAndTribologyConfig& config, const Chain& in ) {
			UnifiedMultiphysicsCouplerAndTribology coupler( config );
			const simd_float3 end{ .95f, .25f, .05f };
			const uint32_t rigid = coupler.addBody( CoupledBodyState::makeRigidSphere( kCouplingDomainRigid, in.rigidMassKg, .5f, {},
																					  { 3.2f, -1.4f, .6f }, { .4f, -.8f, 1.2f } ) );
			const uint32_t rope = coupler.addBody( CoupledBodyState::makeRigidBox( kCouplingDomainCosseratRope, in.ropeMassKg, { .2f, .04f, .04f },
																				  { .6f, .15f, .05f }, { -2.f, 2.5f, -.4f }, { -1.5f, .9f, -2.f } ) );
			const uint32_t cloth =
				coupler.addBody( CoupledBodyState::makePointMass( kCouplingDomainCloth, in.clothMassKg, end, { -4.5f, -3.f, 1.8f } ) );
			const uint32_t liquid =
				coupler.addBody( CoupledBodyState::makePointMass( kCouplingDomainApicFlip, in.liquidMassKg, end, { 5.f, 4.f, -2.5f } ) );
			const auto joined = [&]( CouplingLinkKind kind, uint32_t a, uint32_t b, simd_float3 anchor ) {
				CouplingLinkDesc link;
				link.kind = kind;
				link.bodyA = a;
				link.bodyB = b;
				link.anchorWorldM = anchor;
				link.complianceLinear = in.complianceLinear;
				return coupler.addLink( link ) != kCouplerInvalidBody;
			};
			if ( !joined( CouplingLinkKind::BilateralPin3Dof, rigid, rope, simd_float3{ .48f, .08f, .02f } ) ||
				 !joined( CouplingLinkKind::BilateralPin3Dof, rope, cloth, end ) || !joined( CouplingLinkKind::FluidDrag3Dof, cloth, liquid, end ) )
				throw std::runtime_error( "The coupler took no four bodies and three links: it is disabled, or its capacity is spent" );
			const CouplerStepTelemetry told = coupler.stepCoupler( in.dtS, true );
			Chained out{ told.deltaKineticEnergyJ, told.maxBilateralRelVelMps, told.cgIterationsUsed, told.passivityClampCount,
						 told.relativeLinearMomentumError, told.relativeAngularMomentumError, coupler.allocatedBytes(), {} };
			for ( const CoupledBodyState& each : coupler.bodies() )
				out.bodies.push_back( { each.domain, each.massKg, each.linearVelMps, each.angularVelRadS } );
			return out;
		} )
		.sweep( "rigidMassKg", 1., 2000. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp",
			 "Contact friction through boundary, mixed and aquaplaning regimes", "Tribology" )
		.config<UnifiedMultiphysicsCouplerAndTribologyConfig>()
		.input<Rub>()
		.limit( "normalForceN", 0., 20000. )
		.limit( "slipSpeedMps", 0., 60. )
		.limit( "filmDepthM", 0., .05 )
		.limit( "explicitSemiMajorA", 0., .5 )
		.limit( "explicitSemiMinorB", 0., .5 )
		.limit( "radius1M", .001, 2. )
		.limit( "radius2M", .001, 2. )
		.limit( "effectiveModulusPa", 1.e5, 2.e11 )
		.limit( "muStatic", 0., 2. )
		.limit( "muKinetic", 0., 2. )
		.limit( "muRolling", 0., .5 )
		.limit( "rmsRoughnessM", 1.e-7, 1.e-2 )
		.limit( "liquidViscosityPaS", 1.e-4, 10. )
		.limit( "contactAngleRad", 0., 3.1416 )
		.limit( "rollSpeedRadS", -200., 200. )
		.limit( "spinSpeedRadS", -200., 200. )
		.make( []( const UnifiedMultiphysicsCouplerAndTribologyConfig& config ) { return UnifiedMultiphysicsCouplerAndTribology( config ); } )
		.answer( []( const UnifiedMultiphysicsCouplerAndTribology& system, const Rub& in ) {
			TribologyContactInputGpu contact = testContact();
			contact.normalForceN = in.normalForceN;
			contact.relVelX = in.slipSpeedMps;
			contact.relAngVelY = in.rollSpeedRadS;
			contact.relAngVelZ = in.spinSpeedRadS;
			contact.filmDepthM = in.filmDepthM;
			contact.biofilm01 = in.biofilm01;
			contact.stiction01 = in.stiction01;
			contact.explicitSemiMajorA = in.explicitSemiMajorA;
			contact.explicitSemiMinorB = in.explicitSemiMinorB;
			contact.radius1M = in.radius1M;
			contact.radius2M = in.radius2M;
			contact.effectiveModulusPa = in.effectiveModulusPa;
			contact.muStatic = in.muStatic;
			contact.muKinetic = in.muKinetic;
			contact.muRolling = in.muRolling;
			contact.rmsRoughnessM = in.rmsRoughnessM;
			contact.liquidViscosityPaS = in.liquidViscosityPaS;
			contact.contactAngleRad = in.contactAngleRad;
			const TribologyContactOutputGpu told = evaluated( system, contact, 1.f / 60.f );
			Rubbed out;
			out.effectiveMu = told.effectiveMu;
			out.regime = TribologyLubricationRegime( told.regime );
			out.tallianLambda = told.tallianLambda;
			out.solidLoadFrac = told.solidLoadFrac;
			out.tangentialForceMagN = told.tangentialForceMagN;
			out.tangentialForceN = { told.tangentialForceX, told.tangentialForceY, told.tangentialForceZ };
			out.capillaryAdhesionN = told.capillaryAdhesionN;
			out.semiMajorA = told.semiMajorA;
			out.semiMinorB = told.semiMinorB;
			out.contactAreaM2 = told.contactAreaM2;
			out.meanPressurePa = told.meanPressurePa;
			out.rollingTorqueMagNm = told.rollingTorqueMagNm;
			out.rollingTorqueNm = { told.rollingTorqueX, told.rollingTorqueY, told.rollingTorqueZ };
			out.spinTorqueMagNm = told.spinTorqueMagNm;
			out.spinTorqueNm = { told.spinTorqueX, told.spinTorqueY, told.spinTorqueZ };
			out.frictionalPowerW = told.frictionalPowerW;
			out.rotationalPowerW = told.rotationalPowerW;
			out.flashTempRiseK = told.flashTempRiseK;
			out.interfaceTempK = told.interfaceTempK;
			out.sparkProb01 = told.sparkProb01;
			out.squealFreqHz = told.squealFreqHz;
			out.squealAmp01 = told.squealAmp01;
			return out;
		} )
		.sweep( "slipSpeedMps", 0., 12. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp",
			 "Frictional heating, sparks and squeal of a ground edge", "Heat" )
		.config<UnifiedMultiphysicsCouplerAndTribologyConfig>()
		.input<Grind>()
		.limit( "normalForceN", 0., 5000. )
		.limit( "slipSpeedMps", 0., 60. )
		.limit( "filmDepthM", 0., .05 )
		.limit( "effectiveModulusPa", 1.e5, 2.e11 )
		.limit( "thermalEffusivitySum", 100., 80000. )
		.limit( "ambientTempK", 200., 400. )
		.limit( "baseModalFreqHz", 20., 20000. )
		.limit( "modalForceRefN", 1., 10000. )
		.limit( "muStatic", 0., 2. )
		.limit( "muKinetic", 0., 2. )
		.make( []( const UnifiedMultiphysicsCouplerAndTribologyConfig& config, const Grind& in ) {
			return Hot{ UnifiedMultiphysicsCouplerAndTribology( config ), in.ambientTempK, {} };
		} )
		.step( []( Hot& hot, const Grind& in, float dt ) {
			TribologyContactInputGpu contact = testContact();
			contact.normalForceN = in.normalForceN;
			contact.relVelX = in.slipSpeedMps;
			contact.filmDepthM = in.filmDepthM;
			contact.effectiveModulusPa = in.effectiveModulusPa;
			contact.thermalEffusivitySum = in.thermalEffusivitySum;
			contact.sparkSusceptibility01 = in.sparkSusceptibility01;
			contact.ambientTempK = in.ambientTempK;
			contact.baseModalFreqHz = in.baseModalFreqHz;
			contact.modalForceRefN = in.modalForceRefN;
			contact.muStatic = in.muStatic;
			contact.muKinetic = in.muKinetic;
			contact.prevTempK = hot.prevTempK;
			hot.last = evaluated( hot.system, contact, dt );
			hot.prevTempK = hot.last.interfaceTempK;
		} )
		.answer( []( const Hot& hot ) {
			const TribologyContactOutputGpu& told = hot.last;
			return Heated{ told.interfaceTempK, told.flashTempRiseK, told.frictionalPowerW, told.sparkProb01, told.squealAmp01,
						   told.squealFreqHz, told.effectiveMu, TribologyLubricationRegime( told.regime ), told.tangentialForceMagN,
						   told.semiMajorA, told.meanPressurePa };
		} )
		.over( "slipSpeedMps", { { 0., 0. }, { .5, 0. }, { 2.5, 6. }, { 5., 6. }, { 5., 0. } } )
		.over( "filmDepthM", { { 0., 0. }, { 3.5, 0. }, { 3.5, .002 } } )
		.during( 7., 60. );
} };

} // namespace
