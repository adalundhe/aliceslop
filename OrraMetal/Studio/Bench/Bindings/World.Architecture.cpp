// World: buildings, bridges and streets made by rule, that stand by their load paths and fall when one is cut.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Architecture/LoadBearingArchitecture.hpp"

using namespace engine::world::architecture;
namespace fx = engine::fx;

namespace {

using Engine = LoadBearingArchitectureEngine;
using Config = LoadBearingArchitectureConfig;

// A StructuralMember, by what somebody would look at. Its id is its place in the list, from 0.
struct Member {
	StructuralRole role{};
	ArchitectureMaterialKind material{};
	uint32_t storyIndex = 0;
	simd_float3 startM{}, endM{};
	float lengthM = 0.f;
	// More than 0 is compression, less is tension.
	float axialForceN = 0.f, archThrustN = 0.f, bendingMomentNm = 0.f, utilization = 0.f, decayKtFactor = 0.f;
	FailureMode failureMode{};
	uint32_t cascadeWave = 0;
	bool intact = false, loadBearing = false;
};

[[nodiscard]] std::vector<Member> membersOf( const Engine& engine ) {
	std::vector<Member> out;
	for ( const StructuralMember& from : engine.members() )
		out.push_back( { StructuralRole( from.role ), ArchitectureMaterialKind( from.material ), from.storyIndex,
						 { from.startM[0], from.startM[1], from.startM[2] }, { from.endM[0], from.endM[1], from.endM[2] },
						 from.lengthM, from.axialForceN, from.archThrustN, from.bendingMomentNm, from.utilization,
						 from.decayKtFactor, FailureMode( from.failureMode ), from.cascadeWave,
						 ( from.flags & kMemberFlagIntact ) != 0u, ( from.flags & kMemberFlagLoadBearing ) != 0u } );
	return out;
}

// A DestructionHandoffRecord: what the destruction system is handed for each member that came down.
struct Debris {
	simd_float3 worldPosCm{}, halfExtCm{}, linearVelMps{};
	float massKg = 0.f, fractureEnergyJ = 0.f;
	FailureMode failureMode{};
	CollapseCause cause{};
	uint32_t cascadeWave = 0;
};

[[nodiscard]] std::vector<Debris> debrisOf( const Engine& engine ) {
	std::vector<Debris> out;
	for ( const StructuralCollapseEvent& event : engine.collapseEvents() ) {
		const DestructionHandoffRecord told = makeDestructionHandoff( event );
		out.push_back( { { told.worldPosCm[0], told.worldPosCm[1], told.worldPosCm[2] },
						 { told.halfExtCm[0], told.halfExtCm[1], told.halfExtCm[2] },
						 { told.linearVelMps[0], told.linearVelMps[1], told.linearVelMps[2] },
						 told.massKg, told.fractureEnergyJ, FailureMode( told.failureMode ), CollapseCause( told.cause ),
						 told.cascadeWave } );
	}
	return out;
}

// --- A building ---------------------------------------------------------------------------------------

// The stone house on timber beams of the engine's own test.
[[nodiscard]] BuildingSpec house() {
	BuildingSpec out;
	out.seed = 8080;
	return out;
}

// What applyBlastImpulse takes: the engine test's charge at the foot of a corner, at a tenth of its pressure,
// which is already past what the corner bears.
struct Blast {
	simd_float3 epicenterM{ 0.f, 0.f, 1.5f };
	float blastRadiusM = 3.f, peakOverpressurePa = 2.5e6f;
};

struct Standing {
	uint32_t damagedMembers = 0;
	StructuralSolveSummary solve;
	InteriorConnectivityReport interior;
	std::vector<Member> members;
	std::vector<Debris> debris;
};

// --- A bridge -----------------------------------------------------------------------------------------

// One member taken out, as a shot or a charge would; -1 is none.
struct Cut {
	int32_t removedMemberId = -1;
};

struct Spanned {
	StructuralSolveSummary solve;
	std::vector<Member> members;
	std::vector<Debris> debris;
};

// --- A district ---------------------------------------------------------------------------------------

// The three blocks by three with sewers of the engine's own test.
[[nodiscard]] DistrictNetworkSpec quarter() {
	DistrictNetworkSpec out;
	out.seed = 987654;
	return out;
}

// A StreetNetworkNode, a StreetNetworkSegment and a CityBlockLot, by what somebody would look at.
struct Crossing {
	simd_float3 posM{};
	uint32_t degree = 0;
	bool sewer = false, boundary = false;
};
struct Street {
	StreetSegmentKind kind{};
	uint32_t nodeA = 0, nodeB = 0;
	float lengthM = 0.f, widthM = 0.f, clearanceHeightM = 0.f;
	bool traversable = false;
};
struct Lot {
	simd_float2 minM{}, maxM{};
	uint32_t storyCount = 0;
	RoofKind roofKind{};
	ArchitectureMaterialKind primaryMaterial{};
};
struct District {
	StreetNetworkConnectivityReport connectivity;
	std::vector<Crossing> crossings;
	std::vector<Street> streets;
	std::vector<Lot> lots;
};

const orra::bench::Bound architecture{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Architecture/LoadBearingArchitecture.hpp";
	bind.at( header, "Building load paths and progressive collapse under blast" )
		.config<Config>()
		.input<BuildingSpec>( house() )
		.input<Blast>()
		.limit( "baysX", 0, 9 )
		.limit( "baysY", 0, 9 )
		.limit( "stories", 0, 11 )
		.limit( "baySpanX_m", 1., 12. )
		.limit( "baySpanY_m", 1., 12. )
		.limit( "storyHeightM", 2., 8. )
		.limit( "epicenterM", -50., 50. )
		.limit( "blastRadiusM", 0., 50. )
		.limit( "peakOverpressurePa", 0., 2.e8 )
		.make( []( const BuildingSpec& spec, const Config& config ) -> fx::Result<Engine, ArchitectureError> {
			using Made = fx::Result<Engine, ArchitectureError>;
			Engine engine( config );
			const ArchitectureError refused = engine.generateBuilding( spec );
			return refused == ArchErrNone ? Made::success( std::move( engine ) ) : Made::failure( refused );
		} )
		// By value, a call has its own copy of the building to bring down.
		.answer( []( Engine engine, const Blast& blast ) -> fx::Result<Standing, ArchitectureError> {
			using Answer = fx::Result<Standing, ArchitectureError>;
			Standing out;
			const float at[3]{ blast.epicenterM.x, blast.epicenterM.y, blast.epicenterM.z };
			const ArchitectureError refused =
				engine.applyBlastImpulse( at, blast.blastRadiusM, blast.peakOverpressurePa, out.damagedMembers, out.solve );
			if ( refused != ArchErrNone )
				return Answer::failure( refused );
			out.interior = engine.verifyInteriorConnectivity();
			out.members = membersOf( engine );
			out.debris = debrisOf( engine );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "peakOverpressurePa", 0., 3.e6 );

	bind.at( header, "Bridge member forces, utilisation and collapse by span", "Bridge" )
		.config<Config>()
		.input<BridgeSpec>()
		.input<Cut>()
		.limit( "spanLengthM", 2., 130. )
		.limit( "deckWidthM", 1., 26. )
		.limit( "riseOrTowerHeightM", .5, 40. )
		.limit( "deckElevationM", 1., 40. )
		.limit( "segmentCount", 3, 33 )
		.limit( "spanCount", 0, 5 )
		.limit( "liveTrafficLoadKPa", 0., 50. )
		.limit( "removedMemberId", -1, 1024 )
		.answer( []( const BridgeSpec& spec, const Cut& cut, const Config& config ) -> fx::Result<Spanned, ArchitectureError> {
			using Answer = fx::Result<Spanned, ArchitectureError>;
			Engine engine( config );
			ArchitectureError refused = engine.generateBridge( spec );
			Spanned out;
			out.solve = engine.lastSummary();
			if ( refused == ArchErrNone && cut.removedMemberId >= 0 )
				refused = engine.removeMember( uint32_t( cut.removedMemberId ), CollapseCausePrimaryRemoval, out.solve );
			if ( refused != ArchErrNone )
				return Answer::failure( refused );
			out.members = membersOf( engine );
			out.debris = debrisOf( engine );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "spanLengthM", 4., 60. );

	bind.at( header, "Street, alley and sewer network with building lots", "District" )
		.config<Config>()
		.input<DistrictNetworkSpec>( quarter() )
		.limit( "blocksX", 0, 13 )
		.limit( "blocksY", 0, 13 )
		.limit( "blockSizeX_m", 5., 200. )
		.limit( "blockSizeY_m", 5., 200. )
		.limit( "avenueWidthM", 1., 40. )
		.limit( "sideStreetWidthM", 1., 40. )
		.limit( "alleyWidthM", .5, 20. )
		.answer( []( const DistrictNetworkSpec& spec, const Config& config ) -> fx::Result<District, ArchitectureError> {
			using Answer = fx::Result<District, ArchitectureError>;
			Engine engine( config );
			if ( const ArchitectureError refused = engine.generateDistrictNetwork( spec ); refused != ArchErrNone )
				return Answer::failure( refused );
			District out;
			out.connectivity = engine.verifyStreetConnectivity();
			for ( const StreetNetworkNode& from : engine.streetNodes() )
				out.crossings.push_back( { { from.posM[0], from.posM[1], from.posM[2] }, from.degree, from.isSewer != 0u,
										   from.isBoundary != 0u } );
			for ( const StreetNetworkSegment& from : engine.streetSegments() )
				out.streets.push_back( { StreetSegmentKind( from.kind ), from.nodeA, from.nodeB, from.lengthM, from.widthM,
										 from.clearanceHeightM, from.traversable != 0u } );
			for ( const CityBlockLot& from : engine.cityLots() )
				out.lots.push_back( { { from.minX_m, from.minY_m }, { from.maxX_m, from.maxY_m }, from.storyCount,
									  RoofKind( from.roofKind ), ArchitectureMaterialKind( from.primaryMaterial ) } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "blocksX", 1, 12 );
} };

} // namespace
