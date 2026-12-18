// Navigation, frontier: walking a deck that moves, a swarm's shared flow field, and flight through a 3D volume.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"
#include "Engine/Navigation/Frontier/VolumetricNavOctree.hpp"

#include <array>
#include <memory>
#include <vector>

using namespace engine::navigation::frontier;
namespace fx = engine::fx;

namespace {

// --- A ferry comes in to its berth ------------------------------------------------------------------

// Where the ferry is, as whoever drives it puts it. Its speed is how far it went since the step before.
struct Ferry {
	simd_float2 ferryPosM{ 10.f, 10.f };
	float ferryYawRad = -.6f, ferryRollRad = .04f;
};

// Who is aboard, where they start on the deck and where they are going ashore.
struct Passenger {
	simd_float2 startLocalM{ -4.5f, -1.6f };
	uint16_t radiusCm = 30;
	float walkSpeedMps = 1.2f;
	simd_float3 wharfGoalM{ 50.f, 28.f, 0.f };
};

// The engine's own test: a 12 by 5 m deck with a cabin amidships, a gangplank to starboard, a berth on the wharf.
constexpr uint32_t ferryId = 1;
constexpr simd_float2 deckMinM{ -6.f, -2.5f }, deckMaxM{ 6.f, 2.5f };
constexpr DeckObstacleBox cabin{ { -2.f, -.8f, 0.f }, { 2.f, .8f, 2.5f } };
constexpr GangplankAnchor gangplank{ 10, { 0.f, 2.35f, 0.f }, { 0.f, 1.f, 0.f }, 150, 60 };
constexpr WharfBerth berth{ 100, { 50.f, 22.8f, 0.f }, { 0.f, 1.f, 0.f }, 180, 0 };

struct Crossing {
	MovingPlatformManager manager;
	PlatformPassenger passenger;
	DeckQueryContext context;
	std::vector<simd_float3> scratch;
	simd_float3 beforeM{};
	// Scratch for the route an answer asks the deck for; nothing in it lasts from one call to the next.
	mutable DeckQueryContext routeContext;
	mutable std::vector<simd_float3> route;

	explicit Crossing( const MovingPlatformAndFlowFieldConfig& config ) : manager( config ) {}
};

struct Berthing {
	simd_float3 ferryPosM{}, linearVelMps{};
	float deckTiltDeg = 0.f;
	bool deckWalkable = false;
	float gangplankGapM = 0.f;
	bool gangplankActive = false;
	uint16_t effectiveWidthCm = 0, maxAgentRadiusCm = 0;
	bool aboard = false, disembarked = false;
	simd_float3 passengerLocalM{}, passengerWorldM{};
};

struct DeckRoute {
	std::vector<simd_float3> waypointsLocalM;
};

[[nodiscard]] PlatformTransform poseOf( const Ferry& in ) {
	PlatformTransform pose;
	pose.posM = { in.ferryPosM.x, in.ferryPosM.y, 0.f };
	pose.quat = PlatformTransform::fromEulerZYX( in.ferryYawRad, 0.f, in.ferryRollRad );
	return pose;
}

// --- A swarm's flow field ---------------------------------------------------------------------------

// The engine's test: a U-shaped barrier open towards the target, a pillar before it, and the target beyond.
// Mud lies across the way round below the barrier; a cost of 1 is dry ground.
struct Arena {
	simd_float2 targetM{ 54.5f, 32.5f };
	uint8_t mudCost = 6;
};

// Where one member of the swarm stands when it asks the field which way to go.
struct Probe {
	float probeXM = 20.f, probeYM = 32.5f;
};

struct Wall {
	simd_float2 lowM, highM;
};
constexpr std::array<Wall, 4> walls{ { { { 26.f, 16.f }, { 29.f, 48.f } },
										{ { 29.f, 16.f }, { 40.f, 19.f } },
										{ { 29.f, 45.f }, { 40.f, 48.f } },
										{ { 12.f, 26.f }, { 16.f, 38.f } } } };
constexpr Wall mud{ { 22.f, 4.f }, { 44.f, 15.9f } };

struct Field {
	SwarmFlowField field;
	uint32_t sweepIterations = 0;

	explicit Field( const MovingPlatformAndFlowFieldConfig& config ) : field( config ) {}
};

struct Heading {
	uint32_t sweepIterations = 0;
	uint16_t cost = 0;
	simd_float2 direction{};
	bool solid = false;
	FlowFieldMemoryStats memory{};
};

// --- Flight through a canyon ------------------------------------------------------------------------

// The engine's test: a courtyard wall to fly over, a barrier with an arch high in it, a block hanging behind.
struct Canyon {
	float lowerWallTopM = 12.f, archBottomM = 14.f, archTopM = 22.f;
};

struct Flight {
	simd_float3 startM{ 10.f, 32.f, 5.f }, goalM{ 52.f, 32.f, 18.f };
};

// A bird of the test: 0.4 m across the wings' reach, climbing at 55 degrees at most and diving at 65.
constexpr VolumetricQueryFilter bird{ .4f, 55.f, 65.f, 1.f, 55.f, false, false };

struct Sky {
	VolumetricNavOctree octree;
	std::vector<VolumetricObstacleBox> obstacles;
	// Scratch for the search; an epoch in it keeps one call's marks from the next.
	mutable VolumetricQueryContext context;

	explicit Sky( const VolumetricNavOctreeConfig& config ) : octree( config ) {}
};

struct FlightPath {
	float totalLengthM = 0.f;
	uint32_t nodesExpanded = 0, rawLeafCount = 0;
	std::vector<simd_float3> waypointsM;
};

[[nodiscard]] std::vector<VolumetricObstacleBox> canyonOf( const Canyon& in ) {
	return {
		{ { 20.f, 6.f, 0.f }, { 22.f, 58.f, in.lowerWallTopM } },
		{ { 32.f, 0.f, 0.f }, { 34.f, 28.f, 62.f } },
		{ { 32.f, 36.f, 0.f }, { 34.f, 64.f, 62.f } },
		{ { 32.f, 28.f, 0.f }, { 34.f, 36.f, in.archBottomM } },
		{ { 32.f, 28.f, in.archTopM }, { 34.f, 36.f, 62.f } },
		{ { 40.f, 28.f, 14.f }, { 44.f, 36.f, 24.f } },
	};
}

const orra::bench::Bound navigation{ []( orra::bench::Bindings& bind ) {
	using Config = MovingPlatformAndFlowFieldConfig;
	constexpr const char* platforms = "OrraMetal/Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp";

	bind.at( platforms, "Deck-local walking and gangplank berthing on a ferry" )
		.config<Config>()
		.input<Ferry>()
		.input<Passenger>()
		.limit( "ferryYawRad", -3.2, 3.2 )
		.limit( "ferryRollRad", -1.2, 1.2 )
		.limit( "radiusCm", 5, 150 )
		.limit( "walkSpeedMps", .1, 6. )
		.make( []( const Config& config, const Ferry& ferry, const Passenger& in ) {
			auto made = std::make_unique<Crossing>( config );
			MovingPlatformNavVolume deck;
			deck.initialize( ferryId, deckMinM, deckMaxM, 0.f, poseOf( ferry ), std::span( &cabin, 1 ),
							 config.deckBuildGridDim, config.maxPolysPerDeck, config.maxWalkableTiltDeg );
			deck.addGangplankAnchor( gangplank );
			made->manager.addPlatform( std::move( deck ) );
			made->manager.addWharfBerth( berth );
			made->manager.updateGangplankLinks();
			PlatformPassenger& passenger = made->passenger;
			passenger.platformId = ferryId;
			passenger.localPosM = { in.startLocalM.x, in.startLocalM.y, 0.f };
			passenger.radiusCm = in.radiusCm;
			passenger.walkSpeedMps = in.walkSpeedMps;
			passenger.worldPosM = made->manager.findPlatform( ferryId )->transform().localToWorldPoint( passenger.localPosM );
			made->context.prepare( config.maxPolysPerDeck );
			made->scratch.reserve( 64 );
			made->routeContext.prepare( config.maxPolysPerDeck );
			made->route.reserve( 64 );
			made->beforeM = poseOf( ferry ).posM;
			return made;
		} )
		.step( []( Crossing& crossing, const Ferry& ferry, const Passenger& in, float dt ) {
			PlatformTransform& pose = crossing.manager.findPlatform( ferryId )->transform();
			const PlatformTransform now = poseOf( ferry );
			pose.posM = now.posM;
			pose.quat = now.quat;
			pose.linearVelMps = ( now.posM - crossing.beforeM ) / dt;
			crossing.beforeM = now.posM;
			crossing.manager.updateGangplankLinks();
			crossing.manager.stepPassengerTowardWharf( crossing.passenger, in.wharfGoalM, dt, crossing.context,
													  crossing.scratch );
		} )
		.answer( []( const Crossing& crossing ) {
			const MovingPlatformNavVolume& deck = *crossing.manager.findPlatform( ferryId );
			const PlatformTransform& pose = deck.transform();
			const PlatformPassenger& passenger = crossing.passenger;
			Berthing out{ pose.posM,
						  pose.linearVelMps,
						  pose.deckTiltDeg(),
						  deck.isWalkableTilt(),
						  0.f,
						  false,
						  0,
						  0,
						  passenger.platformId != kInvalidPlatformId,
						  passenger.disembarked,
						  passenger.localPosM,
						  passenger.worldPosM };
			if ( const auto links = crossing.manager.gangplankLinks(); !links.empty() ) {
				out.gangplankGapM = links[0].gapM;
				out.gangplankActive = links[0].active;
				out.effectiveWidthCm = links[0].effectiveWidthCm;
				out.maxAgentRadiusCm = links[0].maxAgentRadiusCm;
			}
			return out;
		} )
		// The way the deck offers from where the passenger started to the gangplank, as it is now.
		.answer( "deckRoute", []( const Crossing& crossing, const Passenger& in ) {
			using Route = fx::Result<DeckRoute, PlatformFlowError>;
			const auto found = crossing.manager.findPlatform( ferryId )->findLocalPath(
				{ in.startLocalM.x, in.startLocalM.y, 0.f }, gangplank.localPosM, in.radiusCm, crossing.routeContext,
				crossing.route );
			if ( !found )
				return Route::failure( found.error() );
			return Route::success( DeckRoute{ crossing.route } );
		} )
		.figure( []( const Crossing& crossing, const Passenger& in ) {
			const MovingPlatformNavVolume& deck = *crossing.manager.findPlatform( ferryId );
			const PlatformTransform& pose = deck.transform();
			const auto onDeck = [&]( float x, float y ) {
				const simd_float3 at = pose.localToWorldPoint( { x, y, 0.f } );
				return orra::bench::Point{ at.x, at.y };
			};
			orra::bench::Figure out( "m" );
			out.area( "glass",
					  { onDeck( deckMinM.x, deckMinM.y ), onDeck( deckMaxM.x, deckMinM.y ), onDeck( deckMaxM.x, deckMaxM.y ),
						onDeck( deckMinM.x, deckMaxM.y ) },
					  "deck" );
			out.area( "solid",
					  { onDeck( cabin.minLocalM.x, cabin.minLocalM.y ), onDeck( cabin.maxLocalM.x, cabin.minLocalM.y ),
						onDeck( cabin.maxLocalM.x, cabin.maxLocalM.y ), onDeck( cabin.minLocalM.x, cabin.maxLocalM.y ) },
					  "cabin" );
			out.line( "quiet", { { 40., berth.worldPosM.y }, { 60., berth.worldPosM.y } }, "wharf" );
			if ( const auto links = crossing.manager.gangplankLinks(); !links.empty() )
				out.line( links[0].active ? "first" : "quiet",
						  { { links[0].deckWorldPosM.x, links[0].deckWorldPosM.y },
							{ links[0].wharfWorldPosM.x, links[0].wharfWorldPosM.y } },
						  "gangplank" );
			out.dot( "third", { in.wharfGoalM.x, in.wharfGoalM.y }, "goal" );
			out.dot( "second", { crossing.passenger.worldPosM.x, crossing.passenger.worldPosM.y }, "passenger" );
			return out;
		} )
		// The test's crossing: ten seconds from open water to the berth, easing in. A heel at three seconds tilts the
		// deck past walking for a moment. Berthed, the ferry drifts a metre and a half off and comes back in.
		.over( "ferryPosM.x", { { 0., 10. }, { 1., 11.12 }, { 2., 14.16 }, { 3., 18.64 }, { 4., 24.08 }, { 5., 30. },
								{ 6., 35.92 }, { 7., 41.36 }, { 8., 45.84 }, { 9., 48.88 }, { 10., 50. } } )
		.over( "ferryPosM.y", { { 0., 10. }, { 1., 10.27 }, { 2., 11. }, { 3., 12.07 }, { 4., 13.38 }, { 5., 14.8 },
								{ 6., 16.22 }, { 7., 17.53 }, { 8., 18.6 }, { 9., 19.33 }, { 10., 19.6 }, { 13., 19.6 },
								{ 19., 18.1 }, { 20., 18.1 }, { 26., 19.6 } } )
		.over( "ferryYawRad", { { 0., -.6 }, { 1., -.583 }, { 2., -.538 }, { 3., -.47 }, { 4., -.389 }, { 5., -.3 },
								{ 6., -.211 }, { 7., -.13 }, { 8., -.062 }, { 9., -.017 }, { 10., 0. } } )
		.over( "ferryRollRad", { { 0., .04 }, { 1., -.03 }, { 2., .04 }, { 2.6, .02 }, { 3.1, .65 }, { 3.7, .65 },
								 { 4.3, 0. }, { 5., -.03 }, { 6., .03 }, { 7., -.02 }, { 8., .015 }, { 9., -.005 },
								 { 10., 0. } } )
		.during( 28., 30. );

	bind.at( platforms, "Swarm flow field around walls and costly ground", "Swarm flow" )
		.config<Config>()
		.input<Probe>()
		.input<Arena>()
		.limit( "mudCost", 1, 254 )
		.make( []( const Config& config, const Arena& in ) {
			using Made = fx::Result<std::unique_ptr<Field>, PlatformFlowError>;
			auto made = std::make_unique<Field>( config );
			SwarmFlowField& field = made->field;
			if ( const auto ready = field.initializeFromConfig(); !ready )
				return Made::failure( ready.error() );
			for ( const Wall& wall : walls )
				field.setObstacleBox( wall.lowM, wall.highM );
			// The mud's cells, from where it lies in metres. A wall keeps its own cost.
			const simd_float2 origin = field.originM();
			const float size = field.cellSizeM();
			const auto cell = [&]( float metres, float from ) { return uint32_t( ( metres - from ) / size ); };
			for ( uint32_t y = cell( mud.lowM.y, origin.y ); y <= cell( mud.highM.y, origin.y ); ++y )
				for ( uint32_t x = cell( mud.lowM.x, origin.x ); x <= cell( mud.highM.x, origin.x ); ++x )
					if ( !field.isSolidWorld( { origin.x + ( float( x ) + .5f ) * size, origin.y + ( float( y ) + .5f ) * size } ) )
						field.setCellCost( x, y, in.mudCost );
			field.commitObstacles();
			const auto solved = field.solve( in.targetM, 0, 1 );
			if ( !solved )
				return Made::failure( solved.error() );
			made->sweepIterations = solved.value();
			return Made::success( std::move( made ) );
		} )
		.answer( []( const Field& made, const Probe& in ) {
			Heading out;
			out.sweepIterations = made.sweepIterations;
			out.direction = made.field.sampleDirection( { in.probeXM, in.probeYM }, 0, &out.cost );
			out.solid = made.field.isSolidWorld( { in.probeXM, in.probeYM } );
			out.memory = made.field.memoryStats();
			return out;
		} )
		.figure( []( const Field& made, const Arena& in, const Probe& probe ) {
			const SwarmFlowField& field = made.field;
			orra::bench::Figure out( "m" );
			for ( const Wall& wall : walls )
				out.box( "solid", { wall.lowM.x, wall.lowM.y }, { wall.highM.x, wall.highM.y } );
			out.box( "quiet", { mud.lowM.x, mud.lowM.y }, { mud.highM.x, mud.highM.y }, "mud" );
			// Every fourth cell's way, as the field holds it.
			const float size = field.cellSizeM();
			for ( uint32_t y = 2; y < field.height(); y += 4 )
				for ( uint32_t x = 2; x < field.width(); x += 4 ) {
					const FlowCell& cell = field.cellAt( x, y );
					if ( cell.cost == kFlowInfCost || ( cell.dirX == 0 && cell.dirY == 0 ) )
						continue;
					const double cx = field.originM().x + ( x + .5 ) * size, cy = field.originM().y + ( y + .5 ) * size;
					out.line( "first", { { cx, cy }, { cx + 1.6 * size * cell.dirX / 127., cy + 1.6 * size * cell.dirY / 127. } } );
				}
			out.dot( "second", { in.targetM.x, in.targetM.y }, "target" );
			out.dot( "third", { probe.probeXM, probe.probeYM }, "probe" );
			return out;
		} )
		.sweep( "probeYM", .5, 63.5 );

	using Volume = VolumetricNavOctreeConfig;
	bind.at( "OrraMetal/Engine/Navigation/Frontier/VolumetricNavOctree.hpp", "Sparse voxel octree flight path through a canyon" )
		.config<Volume>()
		.input<Flight>()
		.input<VolumetricQueryFilter>( "filter", bird )
		.input<Canyon>()
		.limit( "filter.agentRadiusM", .05, 8. )
		.limit( "filter.maxClimbAngleDeg", 1., 90. )
		.limit( "filter.maxDiveAngleDeg", 1., 90. )
		.limit( "lowerWallTopM", 0., 62. )
		.limit( "archBottomM", 0., 62. )
		.limit( "archTopM", 0., 62. )
		.make( []( const Volume& config, const Canyon& in ) {
			using Made = fx::Result<std::unique_ptr<Sky>, VolumetricNavError>;
			auto made = std::make_unique<Sky>( config );
			made->obstacles = canyonOf( in );
			if ( const auto built = made->octree.buildFromConfig( { 0.f, 0.f, 0.f }, made->obstacles ); !built )
				return Made::failure( built.error() );
			made->context.prepare( made->octree.nodeCount(), 512, config.initialNeighborScratch );
			return Made::success( std::move( made ) );
		} )
		.answer( []( const Sky& sky, const Flight& in, const VolumetricQueryFilter& filter ) {
			using Path = fx::Result<FlightPath, VolumetricNavError>;
			VolumetricPath3D path;
			path.waypoints.reserve( 256 );
			const auto found = sky.octree.findPath3D( in.startM, in.goalM, filter, sky.context, path );
			if ( !found )
				return Path::failure( found.error() );
			return Path::success( FlightPath{ path.totalLengthM, path.nodesExpanded, path.rawLeafCount, path.waypoints } );
		} )
		.answer( "octree", []( const Sky& sky ) { return sky.octree.memoryStats(); } )
		// From the side, along the canyon: the walls, and the way found through them.
		.figure( []( const Sky& sky, const Flight& in, const VolumetricQueryFilter& filter ) {
			orra::bench::Figure out( "m" );
			for ( const VolumetricObstacleBox& box : sky.obstacles )
				out.box( "solid", { box.minM.x, box.minM.z }, { box.maxM.x, box.maxM.z } );
			VolumetricPath3D path;
			path.waypoints.reserve( 256 );
			if ( sky.octree.findPath3D( in.startM, in.goalM, filter, sky.context, path ) ) {
				std::vector<orra::bench::Point> line;
				for ( const simd_float3& at : path.waypoints )
					line.push_back( { at.x, at.z } );
				out.line( "first", line, "flight" );
			}
			out.dot( "second", { in.startM.x, in.startM.z }, "start" );
			out.dot( "third", { in.goalM.x, in.goalM.z }, "goal" );
			return out;
		} )
		.sweep( "filter.agentRadiusM", .1, 5. );
} };

} // namespace
