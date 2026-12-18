// Physics: ropes and cables, currents and sparks, magnets, and fire in a room.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace engine::physics::fields;
using Config = CosseratRopesAndElectromagnetismConfig;
using World = CosseratAndElectromagnetismWorld;
using orra::bench::Figure;

namespace {

// --- A rope ----------------------------------------------------------------------------------------------

// A rope of this length between two posts five metres up, the second of which is moved. Its numbers are those of
// the engine's own test, and it breaks at the strength given, or never at 0.
struct Rope {
	float spanM = 4.f;
	CosseratRodKind kind = kRodKindRope;
	float lengthM = 4.f, totalMassKg = 2.f, radiusM = .008f;
	float stretchStiffnessN = 40000.f, bendStiffnessNm2 = .004f;
	float ultimateTensileForceN = 900.f;
	uint32_t segmentCount = 20;
};

struct Hung {
	World world;
	uint32_t rope = 0, last = 0;

	explicit Hung( const Config& config ) : world( config ) {}
};

struct RopeState {
	simd_float3 middleM{};
	float maxRodTensionN = 0.f, totalArcLengthM = 0.f;
	bool snapped = false;
	float maxCableRecoilSpeedMps = 0.f;
	std::vector<simd_float3> nodesM;
};

// --- A circuit -------------------------------------------------------------------------------------------

// A supply, a fuse, a load, and beside the load a switch that shorts it. The engine's own test.
struct Circuit {
	bool shortClosed = false;
	float supplyV = 12.f, loadOhm = 10.f, shortOhm = .5f;
	float fuseOhm = .5f, fuseCurrentRatingA = 5.f, fuseTripTempK = 420.f;
	float fuseHeatCapacityJK = .4f, fuseCoolingWPerK = .1f;
};

struct Wired {
	World world;
	uint32_t after = 0, fuse = 0, load = 0, bypass = 0;

	explicit Wired( const Config& config ) : world( config ) {}
};

struct CircuitState {
	float fuseCurrentA = 0.f, loadCurrentA = 0.f, shortCurrentA = 0.f;
	float loadVoltageV = 0.f, fusePowerW = 0.f, fuseTemperatureK = 0.f;
	FuseState fuseState{};
	uint32_t kirchhoffIterations = 0;
};

// --- A spark ---------------------------------------------------------------------------------------------

struct Gap {
	float voltageV = 130000.f, gapM = .05f, relativeHumidity01 = .9f;
};

struct Spark {
	float breakdownFieldVPerM = 0.f;
	bool arcs = false;
	float currentA = 0.f;
	std::vector<simd_float3> channelM;
};

// --- A magnet --------------------------------------------------------------------------------------------

// A coil, and a piece of iron on its axis.
struct Coil {
	float ironTemperatureK = 293.15f, distanceM = .3f;
	float solenoidTurns = 600.f, solenoidCurrentA = 25.f;
	float ironVolumeM3 = 2.e-4f, susceptibility = 250.f, curieTempK = 1043.f;
};

struct Pull {
	float forceZN = 0.f, momentZAm2 = 0.f, fieldZT = 0.f;
};

// --- A fire ----------------------------------------------------------------------------------------------

// Four heaps of fuel half a metre apart, one of them lit, in a room or in the open.
struct Fire {
	float waterMmPerS = 0.f;
	PyrolysisFuelKind fuelKind = kFuelKindCloth;
	bool enclosed = true;
	float fuelMassKg = 2.5f, ventilationRatePerS = .6f, pilotTempK = 950.f;
};

struct Burning {
	World world;
	uint32_t cells[4]{};

	explicit Burning( const Config& config ) : world( config ) {}
};

struct FireState {
	float litTemperatureK = 0.f, farTemperatureK = 0.f, roomGasTemperatureK = 0.f;
	float totalHeatReleaseW = 0.f, roomRadiantFluxWm2 = 0.f;
	float litFuelKg = 0.f, litOxygenFrac01 = 0.f;
	CombustionPhase litPhase{}, farPhase{};
	bool flashover = false;
};

constexpr const char* header = "OrraMetal/Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp";

const orra::bench::Bound ropesAndFields{ []( orra::bench::Bindings& bind ) {
	bind.at( header, "Cosserat rope sag, tension and snap" )
		.config<Config>()
		.input<Rope>()
		.limit( "spanM", .5, 8. )
		.limit( "lengthM", .5, 8. )
		.limit( "totalMassKg", .05, 100. )
		.limit( "radiusM", .001, .1 )
		.limit( "stretchStiffnessN", 100., 1.e6 )
		.limit( "bendStiffnessNm2", 0., 10. )
		.limit( "ultimateTensileForceN", 0., 50000. )
		.limit( "segmentCount", 4, 60 )
		.make( []( const Config& config, const Rope& in ) {
			auto made = std::make_unique<Hung>( config );
			CosseratRodDesc rope{};
			rope.kind = in.kind;
			rope.startM = { 0.f, 0.f, 5.f };
			rope.endM = { in.lengthM, 0.f, 5.f };
			rope.segmentCount = in.segmentCount;
			rope.radiusM = in.radiusM;
			rope.totalMassKg = in.totalMassKg;
			rope.stretchStiffnessN = in.stretchStiffnessN;
			rope.shearStiffnessN = 12000.f;
			rope.bendStiffnessNm2 = rope.twistStiffnessNm2 = in.bendStiffnessNm2;
			rope.ultimateTensileForceN = in.ultimateTensileForceN;
			rope.dampingScale = 3.5f;
			rope.pinEnd = true;
			made->rope = made->world.addRod( rope );
			made->last = in.segmentCount;
			return made;
		} )
		.step( []( Hung& made, const Rope& in, float dt ) {
			made.world.setRodNodePosition( made.rope, made.last, { in.spanM, 0.f, 5.f } );
			made.world.step( dt );
		} )
		.answer( []( const Hung& made ) {
			const World& world = made.world;
			RopeState out{ world.rodNodePosition( made.rope, made.last / 2 ), world.telemetry().maxRodTensionN,
						   world.rodTotalArcLength( made.rope ), world.isRodSnapped( made.rope ),
						   world.telemetry().maxCableRecoilSpeedMps, {} };
			for ( uint32_t i = 0; i < world.rodNodeCount( made.rope ); ++i )
				out.nodesM.push_back( world.rodNodePosition( made.rope, i ) );
			return out;
		} )
		.figure( []( const Hung& made ) {
			std::vector<orra::bench::Point> line;
			for ( uint32_t i = 0; i < made.world.rodNodeCount( made.rope ); ++i ) {
				const simd_float3 at = made.world.rodNodePosition( made.rope, i );
				line.push_back( { at.x, at.z } );
			}
			Figure out( "m" );
			out.line( "first", line, "rope" );
			if ( !line.empty() )
				out.dot( "solid", line.front(), "post" ).dot( "solid", line.back(), "post" );
			return out;
		} )
		// Let in until it hangs as a catenary, and then drawn out past its own length.
		.over( "spanM", { { 0., 4. }, { 1., 3. }, { 4., 3. }, { 6., 4.15 } } )
		.during( 7., 60. );

	bind.at( header, "Fuse heating and melting under a short circuit", "Circuit" )
		.config<Config>()
		.input<Circuit>()
		.limit( "supplyV", 0., 1000. )
		.limit( "loadOhm", .01, 10000. )
		.limit( "shortOhm", .001, 100. )
		.limit( "fuseOhm", .001, 10. )
		.limit( "fuseCurrentRatingA", .01, 1000. )
		.limit( "fuseTripTempK", 300., 2000. )
		.limit( "fuseHeatCapacityJK", .01, 100. )
		.limit( "fuseCoolingWPerK", 0., 10. )
		.make( []( const Config& config, const Circuit& in ) {
			auto made = std::make_unique<Wired>( config );
			const auto node = [&]( float at, float volts, bool fixed ) {
				CircuitNodeDesc desc{};
				desc.worldPosM = { at, 0.f, 0.f };
				desc.initialVoltageV = desc.fixedVoltageV = volts;
				desc.isFixedVoltage = fixed;
				return made->world.addCircuitNode( desc );
			};
			const uint32_t rail = node( 0.f, in.supplyV, true );
			made->after = node( 1.f, 0.f, false );
			const uint32_t ground = node( 2.f, 0.f, true );
			CircuitBranchDesc fuse{};
			fuse.nodeA = rail;
			fuse.nodeB = made->after;
			fuse.kind = kCircuitElemFuse;
			fuse.resistanceOhm = in.fuseOhm;
			fuse.fuseCurrentRatingA = in.fuseCurrentRatingA;
			fuse.fuseTripTempK = in.fuseTripTempK;
			fuse.heatCapacityJK = in.fuseHeatCapacityJK;
			fuse.coolingWPerK = in.fuseCoolingWPerK;
			made->fuse = made->world.addCircuitBranch( fuse );
			CircuitBranchDesc load{};
			load.nodeA = made->after;
			load.nodeB = ground;
			load.resistanceOhm = in.loadOhm;
			made->load = made->world.addCircuitBranch( load );
			CircuitBranchDesc bypass = load;
			bypass.kind = kCircuitElemSwitch;
			bypass.resistanceOhm = in.shortOhm;
			bypass.switchClosed = false;
			made->bypass = made->world.addCircuitBranch( bypass );
			return made;
		} )
		.step( []( Wired& made, const Circuit& in, float dt ) {
			made.world.setSwitchClosed( made.bypass, in.shortClosed );
			made.world.step( dt );
		} )
		.answer( []( const Wired& made ) {
			const World& world = made.world;
			return CircuitState{ world.circuitBranchCurrent( made.fuse ),	   world.circuitBranchCurrent( made.load ),
								 world.circuitBranchCurrent( made.bypass ),	   world.circuitNodeVoltage( made.after ),
								 world.circuitBranchPowerW( made.fuse ),	   world.circuitBranchTemperatureK( made.fuse ),
								 world.circuitFuseState( made.fuse ),		   world.telemetry().kirchhoffIterations };
		} )
		.over( "shortClosed", { { 0., 0. }, { 1., 1. } } )
		.during( 3., 240. );

	bind.at( header, "Air-gap breakdown and arc channel by humidity", "Arc" )
		.config<Config>()
		.input<Gap>()
		.limit( "voltageV", 0., 2.e6 )
		.limit( "gapM", .001, 2. )
		.answer( []( const Gap& in, const Config& config ) {
			engine::core::fields::PhysicalFieldBus bus;
			float humidity = in.relativeHumidity01;
			(void)bus.thermalPhase().registerProducer(
				[]( void* air, simd_float3, engine::core::fields::ThermalSample& out ) noexcept {
					out = {};
					out.relativeHumidity01 = *static_cast<const float*>( air );
					return true;
				},
				&humidity );
			World world( config );
			CircuitNodeDesc electrode{};
			electrode.isFixedVoltage = electrode.canArc = true;
			electrode.initialVoltageV = electrode.fixedVoltageV = in.voltageV;
			(void)world.addCircuitNode( electrode );
			electrode.worldPosM.x = in.gapM;
			electrode.initialVoltageV = electrode.fixedVoltageV = 0.f;
			(void)world.addCircuitNode( electrode );
			world.step( 1.f / 60.f, &bus );
			Spark out{ world.computeAirBreakdownFieldVPerM( in.gapM, in.relativeHumidity01 ), !world.activeArcSegments().empty(),
					   world.telemetry().maxArcCurrentA, {} };
			for ( const ElectricalArcSegmentGpu& segment : world.activeArcSegments() ) {
				if ( out.channelM.empty() )
					out.channelM.push_back( simd_float3{ segment.startX, segment.startY, segment.startZ } );
				out.channelM.push_back( simd_float3{ segment.endX, segment.endY, segment.endZ } );
			}
			return out;
		} )
		.sweep( "relativeHumidity01", 0., 1. );

	bind.at( header, "Electromagnet pull on iron past its Curie point", "Magnet" )
		.config<Config>()
		.input<Coil>()
		.limit( "ironTemperatureK", 100., 2000. )
		.limit( "distanceM", .02, 2. )
		.limit( "solenoidTurns", 1., 10000. )
		.limit( "solenoidCurrentA", -500., 500. )
		.limit( "ironVolumeM3", 1.e-6, 1.e-2 )
		.limit( "susceptibility", 0., 10000. )
		.limit( "curieTempK", 300., 2000. )
		.answer( []( const Coil& in, const Config& config ) {
			World world( config );
			MagneticBodyDesc coil{};
			coil.kind = kMagKindSolenoid;
			coil.solenoidTurns = in.solenoidTurns;
			coil.solenoidCurrentA = in.solenoidCurrentA;
			coil.solenoidRadiusM = .06f;
			(void)world.addMagneticBody( coil );
			MagneticBodyDesc iron{};
			iron.kind = kMagKindFerromagnetic;
			iron.posM = { 0.f, 0.f, in.distanceM };
			iron.volumeM3 = in.ironVolumeM3;
			iron.susceptibility = in.susceptibility;
			iron.curieTempK = in.curieTempK;
			iron.temperatureK = in.ironTemperatureK;
			const uint32_t piece = world.addMagneticBody( iron );
			world.step( 1.f / 60.f );
			return Pull{ world.magneticBodyForceN( piece ).z, world.magneticBodyMomentAm2( piece ).z,
						 world.sampleMagneticFieldT( iron.posM, piece ).z };
		} )
		.sweep( "ironTemperatureK", 293., 1200. );

	bind.at( header, "Room fire growth, flashover and suppression", "Fire" )
		.config<Config>()
		.input<Fire>()
		.limit( "waterMmPerS", 0., 10. )
		.limit( "fuelMassKg", .01, 50. )
		.limit( "ventilationRatePerS", 0., 5. )
		.limit( "pilotTempK", 293., 1500. )
		.make( []( const Config& config, const Fire& in ) {
			auto made = std::make_unique<Burning>( config );
			for ( uint32_t i = 0; i < 4; ++i ) {
				CombustionCellDesc cell{};
				cell.worldPosM = { i & 1 ? .5f : 0.f, i & 2 ? .5f : 0.f, 0.f };
				cell.fuelKind = in.fuelKind;
				cell.fuelMassKg = in.fuelMassKg;
				cell.ventilationRatePerS = in.ventilationRatePerS;
				cell.roomId = in.enclosed ? 1 : 0;
				made->cells[i] = made->world.addCombustionCell( cell );
			}
			made->world.igniteCombustionCell( made->cells[0], in.pilotTempK, .08f );
			return made;
		} )
		.step( []( Burning& made, const Fire& in, float dt ) {
			if ( in.waterMmPerS > 0.f )
				for ( const uint32_t cell : made.cells )
					made.world.applyCombustionSuppression( cell, in.waterMmPerS * dt, 0.f );
			made.world.step( dt );
		} )
		.answer( []( const Burning& made ) {
			const World& world = made.world;
			const CombustionCellGpu lit = world.exportCombustionCellGpu( made.cells[0] );
			return FireState{ world.combustionTemperatureK( made.cells[0] ),
							  world.combustionTemperatureK( made.cells[3] ),
							  world.roomGasTemperatureK( 1 ),
							  world.telemetry().totalHeatReleaseW,
							  world.roomRadiantFluxWm2( 1 ),
							  world.combustionFuelMassKg( made.cells[0] ),
							  lit.oxygenFrac01,
							  world.combustionPhase( made.cells[0] ),
							  world.combustionPhase( made.cells[3] ),
							  world.isRoomFlashoverActive( 1 ) };
		} )
		// Flashover at two seconds, and water on it at six, while there is still fuel to save.
		.over( "waterMmPerS", { { 0., 0. }, { 6., 0. }, { 6., 2. } } )
		.during( 12., 60. );
} };

} // namespace
