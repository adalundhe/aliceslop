#include "Game/Wildlife/RatPose.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>

using namespace orra;
using namespace orra::rats;
namespace {
constexpr double sample = 1. / SimulationHz;
// Test rendered geometry, including fittings without contacts. Each slab
// triangle must clear a box 0.005 cm above the published walking surface.
bool touches( V3 a, V3 b, V3 c, V3 lo, V3 hi ) {
	if ( !simd_all( simd_min( a, simd_min( b, c ) ) <= hi ) ||
		 !simd_all( simd_max( a, simd_max( b, c ) ) >= lo ) )
		return false;
	const V3 mid = ( lo + hi ) * .5f, radius = ( hi - lo ) * .5f;
	const auto separates = [&]( V3 n ) {
		const float x = simd_dot( a - mid, n ), y = simd_dot( b - mid, n ), z = simd_dot( c - mid, n );
		const float r = simd_dot( radius, simd_abs( n ) );
		return std::min( { x, y, z } ) > r || std::max( { x, y, z } ) < -r;
	};
	if ( separates( simd_cross( b - a, c - a ) ) )
		return false;
	for ( V3 edge : { b - a, c - b, a - c } )
		for ( V3 axis : { V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } } )
			if ( separates( simd_cross( edge, axis ) ) )
				return false;
	return true;
}
struct Body {
	Mesh mesh;
	Model model;
	std::vector<unsigned> binding;
	Body() {
		model.build( mesh );
		std::printf( "Rat mesh %zu vertices, %zu triangles\n", mesh.vertices.size(), mesh.indices.size() / 3 );
		assert( mesh.vertices.size() == 2240 && mesh.indices.size() == 4104 * 3 );
		binding.resize( mesh.vertices.size(), Model::joints );
		constexpr unsigned triangles[] = { 1600, 412, 428, 640, 512, 512 };
		for ( unsigned part = 0; part < Model::packets; ++part ) {
			const unsigned first = model.offsets[part], last = model.offsets[part + 1];
			assert( last - first == 3 * triangles[part] );
			for ( unsigned i = first; i < last; i += 3 ) {
				auto pos = [&]( unsigned j ) -> V3 { return mesh.vertices.at( mesh.indices.at( j ) ).p.xyz; };
				const V3 area = simd_cross( pos( i + 1 ) - pos( i ), pos( i + 2 ) - pos( i ) );
				assert( simd_length_squared( area ) > 0 );
				for ( unsigned j = i; j < i + 3; ++j ) {
					const auto k = mesh.indices[j];
					const auto& v = mesh.vertices[k];
					assert( v.p.w == 34 && v.c.w == 0 && !v.uv.z && v.uv.w >= 1 && v.uv.w <= 4 );
					assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0001f );
					const unsigned link = part * 4 + unsigned( v.uv.w ) - 1;
					assert( binding[k] == Model::joints || binding[k] == link );
					binding[k] = link;
				}
			}
		}
	}
	void inspect( const Animal& a, const Animal& prior ) const {
		const auto& motion = a.state;
		const auto& t = motion.track;
		const float s = a.variant.size;
		const auto pose = rats::Pose::at( a, t.food );
		const auto previous = rats::Pose::at( prior, t.food );
		const V3 lo = t.low() - t.food - V3{ 0, 0, .003f }, hi = t.high() - t.food;
		std::array<float, 4> sole{ 100, 100, 100, 100 };
		for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
			const auto k = binding[i];
			const auto p = rats::Pose::point( pose.link.at( k ), mesh.vertices[i].p.xyz );
			if ( !simd_all( p >= lo ) || !simd_all( p <= hi ) ) {
				std::fprintf( stderr, "Rat clearance link %u vertex %zu phase %.6f at %.3f %.3f %.3f\n", k, i,
							  motion.phase, p.x, p.y, p.z );
				assert( false );
			}
			if ( k >= 6 && k <= 15 && k % 3 == 0 ) {
				const unsigned leg = ( k - 6 ) / 3;
				sole[leg] = std::min( sole[leg], p.z );
				if ( motion.paw( leg, s ).rise == 0 && prior.state.paw( leg, s ).rise == 0 )
					assert( simd_distance( p, rats::Pose::point( previous.link[k], mesh.vertices[i].p.xyz ) ) <
							.001f );
			}
		}
		unsigned contacts = 0;
		for ( int i = 0; i < 4; ++i ) {
			const int k = 4 + 3 * i;
			const float x = i < 2 ? Model::foreArm : Model::thigh;
			const float y = i < 2 ? Model::foreShank : Model::calf;
			const V3 knee = rats::Pose::point( pose.link[k], V3{ x, 0, 0 } );
			assert( simd_distance( knee, pose.link[k + 1].columns[3].xyz ) < .001f );
			const V3 end = rats::Pose::point( pose.link[k + 1], V3{ y, 0, 0 } );
			const auto paw = motion.paw( i, s );
			assert( simd_distance( end, paw.floor.point +
											V3{ 0, 0, paw.rise + s * ( i < 2 ? .87f : 1.19f ) } ) < .001f );
			assert( std::abs( sole[i] - paw.rise ) < .001f );
			contacts += sole[i] <= .001f;
		}
		assert( contacts >= 2 );
		for ( unsigned i = 16; i < 23; ++i )
			assert( simd_distance( rats::Pose::point( pose.link[i], V3{ Model::caudal, 0, 0 } ),
								   pose.link[i + 1].columns[3].xyz ) < .001f );
	}
};

// Place the active marker under the same heading-independent observations
// as play. Compare a sprint in either direction with a much slower walk.
void crossing( const Body& body, const City& city, V3 start, float speed, float direction ) {
	Registry world;
	Runway local;
	local.locate( world, city, start );
	const auto& track = local.state( world ).state.track;
	const V3 origin = track.food;
	const V3 forward{ direction, 0, 0 };
	const auto at = [&]( float x ) -> V3 { return origin + forward * x; };
	local.observe( world, city, at( -505 ), 0, sample );
	local.observe( world, city, at( -511 ), speed, sample );
	assert( local.state( world ).state.mode == Mode::Feed ); // heading away
	V3 old = at( -1008 );
	local.observe( world, city, old, 0, sample );
	const auto air = city.climate( origin );
	const float target = std::max( air.precipitation(), air.wetness );
	const bool changing = local.state( world ).mutation.damp != target;
	assert( local.due( city, old ) == changing );
	// The stationary control must stop once the new coat has equilibrated.
	// Keep the approaching animal in its original state for the swept test.
	{
		auto resting = local;
		auto copy = world;
		for ( unsigned frame = 0; frame < 320; ++frame )
			resting.observe( copy, city, old, 0, sample );
		assert( resting.state( copy ).mutation.damp == target );
		assert( !resting.due( city, old ) );
		const auto parked = resting.digest( copy );
		resting.observe( copy, city, old, 0, sample );
		assert( parked == resting.digest( copy ) );
	}
	float gap = 10000;
	bool moved = false;
	for ( unsigned frame = 1; frame < 2000; ++frame ) {
		const auto before = local.state( world );
		const float x = -1008.f + speed * ( frame * SimulationTick );
		const V3 feet = at( x );
		local.observe( world, city, feet, speed, sample );
		const auto& after = local.state( world );
		moved |= after.state.walking();
		if ( x > -300 && x < 300 ) {
			body.inspect( after, before );
			const auto p = rats::Pose::at( before, origin ), q = rats::Pose::at( after, origin );
			// Compare relative motion over each complete interval. All
			// vertices, including tail and whiskers, count toward the gap.
			const V2 lastFoot = ( old - origin ).xy, thisFoot = ( feet - origin ).xy;
			for ( size_t i = 0; i < body.binding.size(); ++i ) {
				const unsigned bone = body.binding[i];
				const V3 v = body.mesh.vertices[i].p.xyz;
				const V2 a = rats::Pose::point( p.link[bone], v ).xy - lastFoot;
				const V2 b = rats::Pose::point( q.link[bone], v ).xy - thisFoot;
				const V2 d = b - a;
				const float t =
					std::clamp( -simd_dot( a, d ) / std::max( simd_dot( d, d ), 1.e-10f ), 0.f, 1.f );
				gap = std::min( gap, simd_length( a + t * d ) );
			}
		}
		old = feet;
		if ( x > 320 )
			break;
	}
	std::printf( "Rat cross %.0f cm/s, nearest swept vertex %.2f cm to visitor axis\n", direction * speed,
				 gap );
	assert( moved && gap > 28.f && gap < 100.f );
}

void configuredRunway( const City& city, const Track& track ) {
	auto registry = ::game::orra::runtime::projectRegistry();
	registry->setGameOverrideJson( "Wildlife/BrownRat", R"({
        "wake_radius_cm":900,"keep_radius_cm":1100,"probe_recheck_cm":48,
        "hold_distance_cm":500,"dart_step_cm":3.3,"return_step_cm":4.5,
        "coat_wet_rate":0.5,"coat_dry_rate":0.25,"observer_height_cm":55
    })" );
	Runway tuned( *registry );
	Registry world;
	const auto p = track.food;
	tuned.locate( world, city, p - V3{ 901, 0, 0 } );
	assert( !tuned.owner && !tuned.due( city, p - V3{ 854, 0, 0 } ) && tuned.due( city, p - V3{ 853, 0, 0 } ) );
	assert( Track::near( p - V3{ 901, 0, 0 } ).value().key() == track.key() );
	tuned.locate( world, city, p - V3{ 900, 0, 0 } );
	assert( tuned.owner && tuned.state( world ).state.track.key() == track.key() );
	const auto owner = tuned.owner;
	tuned.locate( world, city, p + V3{ 1099, 0, 0 } );
	assert( tuned.owner == owner );
	tuned.locate( world, city, p + V3{ 1100, 0, 0 } );
	assert( !tuned.owner && !world.alive( owner ) );
	const V3 rest = p - V3{ 600, 0, 0 };
	tuned.observeTicks( world, city, rest, 0, 1 );
	assert( tuned.owner && !tuned.due( city, rest ) );
	tuned.observeTicks( world, city, p + V3{ 0, 0, 56 }, 0, 1 );
	assert( tuned.state( world ).state.mode == Mode::Feed );
	tuned.observeTicks( world, city, p, 0, 1 );
	auto animal = tuned.state( world );
	assert( animal.state.mode == Mode::Dart && animal.state.steps() == 1 + int( ceilf( track.leg() / 3.3f ) ) );
	const auto original = animal.state.clock;
	weather::Climate air{};
	air.wetness = 1;
	Instinct::advance( animal, { p, 0, 1 }, air );
	assert( animal.mutation.damp == .5f && animal.state.clock == original + 1 );
	air.wetness = 0;
	Instinct::advance( animal, { p, 0, 1 }, air );
	assert( animal.mutation.damp == .375f );
	registry->setGameOverrideJson(
		"Wildlife/BrownRat",
		R"({"track_bend_cm":18,"track_escape_cm":44,"track_margin_cm":34,"track_clearance_cm":17})" );
	Runway other( *registry );
	const auto route = Track::near( p, other.settings ).value();
	assert( route.key() == track.key() && route.run == track.run );
	assert( route.leg() == 44 + track.run + rats::pi * 18 && route.high().z == p.z + 17 &&
			route.low().x == p.x - 34 );
	assert( tuned.settings.trackBendCm == 16 && tuned.settings.wakeRadiusCm == 900 );
	for ( auto invalid : { R"({"run_max_cm":100})", R"({"keep_radius_cm":1000})", R"({"keep_height_cm":70})",
						   R"({"dart_step_cm":0})" } ) {
		registry->setGameOverrideJson( "Wildlife/BrownRat", invalid );
		assert( !RatSettings::loadDefaultConfig( *registry ) );
	}
	const auto missing = registry->loadFromMemory<RatSettings>( "MissingTrack", R"({"schema_version":1})" );
	assert( !missing && missing.error().keyPath == "track_bend_cm" );
	std::puts( "Rat marker, wake, retention, hold, path, step, coat and missing settings passed" );
}
enum class Site { Sewer, Gallery, OpenQuay };

void route( const Body& body, V3 start, Site site ) {
	const bool sewer = site == Site::Sewer, exposed = site == Site::OpenQuay;
	City city;
	city.sky = weather::Sky::at( 0, true );
	const auto picked = Track::near( start );
	assert( picked && !picked->clear( city ) );
	const auto t = *picked;
	const auto tile = StaticTile::at( t.food.xy );
	assert( ( t.food.z < City::shelterFloorCm ) == sewer );
	unsigned checked = 0;
	City::Parcel markerPage{};
	city.stream( start, [&]( const City::Parcel& page, const Mesh& mesh ) {
		if ( page.x != int( floorf( t.food.x / City::block ) ) ||
			 page.y != int( floorf( t.food.y / City::block ) ) )
			return;
		assert( page.lod == 0 );
		markerPage = page;
		const V3 lo = t.low() - page.origin + V3{ 0, 0, .005f }, hi = t.high() - page.origin;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			auto point = [&]( size_t j ) -> V3 { return mesh.vertices.at( mesh.indices.at( j ) ).p.xyz; };
			if ( touches( point( i ), point( i + 1 ), point( i + 2 ), lo, hi ) ) {
				std::fprintf( stderr, "Runway obstruction at %d %d triangle %zu\n", page.x, page.y, i / 3 );
				assert( false );
			}
			++checked;
		}
	} );
	assert( checked && t.clear( city ) );
	// The gallery follows the secondary loading bay. Check the actual
	// authored catchment independently of the city's shelter query.
	if ( !sewer ) {
		const auto falls = city.falls( markerPage );
		assert( falls.size() == 1 );
		unsigned galleries = 0;
		for ( const auto& roof : city.drips( markerPage ) ) {
			if ( roof.id != falls.front().dripId )
				continue;
			++galleries;
			const V3 corner = markerPage.origin + roof.top;
			const V3 opposite = corner + roof.spanCm + roof.uphill;
			const bool covered =
				simd_all( t.food.xy > corner.xy ) && simd_all( t.food.xy < opposite.xy ) && t.food.z < corner.z;
			assert( covered == ( site == Site::Gallery ) );
			std::printf( "Quay marker %.0f %.0f cm, gallery %.1f to %.1f cm, exposed %d\n", t.food.x, t.food.y,
						 corner.x, opposite.x, int( exposed ) );
		}
		assert( galleries == 1 );
	}
	assert( city.shelteredAt( t.food ) == !exposed );
	auto invalid = t;
	invalid.food.z += .25f;
	assert( !invalid.clear( city ) );
	const V3 pageBase{ City::block * floorf( t.food.x / City::block ),
					   City::block * floorf( t.food.y / City::block ), 0 };
	invalid.food = pageBase + V3{ 746, 720, 0 };
	assert( !invalid.clear( city ) ); // real sloping stair
	invalid.food = pageBase + ( sewer ? V3{ 2630, 2500, -1024 } : V3{ 1680, 2530, 0 } );
	assert( !invalid.clear( city ) ); // channel or basin
	invalid.food = pageBase + ( sewer ? V3{ 2660, 2685, -1024 } : V3{ 1040, 3500, 0 } );
	assert( !invalid.clear( city ) ); // pier or door jamb
	const V3 slopeA{ 0, 0, -.2f }, slopeB{ 10, 0, .2f }, slopeC{ 0, 10, .2f };
	assert( touches( slopeA, slopeB, slopeC, V3{ 2, 2, .005f }, V3{ 7, 7, 16 } ) );

	Registry world;
	Runway local;
	local.locate( world, city, start );
	configuredRunway( city, t );
	assert( local.owner && world.size() == 1 && local.state( world ).state.track.key() == tile.index() + 1 );
	const Entity e = local.owner;
	const auto baseline = local.digest( world );
	const V3 absent = t.food - V3{ 678, 0, 0 }, near = t.food - V3{ 159, 0, 0 };
	const auto event = e.send( rats::Observe{ near, 0, 1 } );
	const auto once = event.run( Context<rats::Habitat>{ world, { city } } );
	assert( once && once.value().integrated && once.value().value->state.mode == Mode::Dart );
	assert( baseline == local.digest( world ) );
	auto broken = world;
	assert( broken.remove<rats::Instinct>( e ) );
	auto stalled = local;
	try {
		stalled.observe( broken, city, near, 0, sample );
		assert( false );
	} catch ( const std::logic_error& ) {
		assert( stalled.state( broken ).state.clock == 0 );
	}
	assert( broken.destroy( e ) && !event.run( Context<rats::Habitat>{ broken, { city } } ) );
	try {
		local.observe( world, city, near, std::numeric_limits<float>::quiet_NaN(), sample );
		assert( false );
	} catch ( const std::invalid_argument& ) {
		assert( local.digest( world ) == baseline );
	}
	auto wet = world;
	auto rain = local;
	const V3 far = t.food - V3{ 817, 0, 0 };
	rain.observe( wet, city, far, 0, sample );
	assert( !rain.due( city, far ) && rain.due( city, near ) );
	city.sky.precipitation = 1;
	assert( rain.due( city, far ) == exposed );
	rain.observe( wet, city, far, 0, .25 );
	assert( ( rain.state( wet ).state.mode == Mode::Dart ) == exposed );
	assert( ( rain.state( wet ).mutation.damp > 0 ) == exposed );
	city.sky.precipitation = 0;
	crossing( body, city, start, 120, 1 );
	crossing( body, city, start, 720, -1 );
	city.sky.precipitation = .45f;
	crossing( body, city, start, 720, 1 );
	city.sky.precipitation = 0;
	local.observe( world, city, near + V3{ 0, 0, 99 }, 610, sample );
	assert( local.state( world ).state.mode == Mode::Feed );
	auto twin = world;
	auto duplicate = local;
	auto step = [&]( V3 feet ) {
		const auto last = local.state( world );
		local.observeTicks( world, city, feet, 0, 1 );
		duplicate.observe( twin, city, feet, 0, sample * .5 );
		duplicate.observe( twin, city, feet, 0, sample * .5 );
		assert( local.digest( world ) == duplicate.digest( twin ) );
		body.inspect( local.state( world ), last );
	};
	float floor = 100, high = -100;
	for ( int i = 0; i < 240; ++i ) {
		step( absent );
		const auto& a = local.state( world );
		assert( a.state.mode == Mode::Feed && local.due( city, absent ) );
		const auto p = rats::Pose::at( a, t.food );
		float low = 100;
		for ( size_t j = 0; j < body.binding.size(); ++j )
			if ( body.binding[j] == 3 )
				low = std::min( low, float( rats::Pose::point( p.link[3], body.mesh.vertices[j].p.xyz ).z ) );
		floor = std::min( floor, low );
		high = std::max( high, low );
	}
	std::printf( "Rat muzzle envelope %.3f to %.3f cm above stone\n", floor, high );
	assert( floor >= 0 && floor < .65f && high - floor > 1.4f );
	step( near );
	assert( local.state( world ).state.mode == Mode::Dart && local.due( city, near ) );
	for ( int i = 0; i < 30; ++i )
		step( near );
	const V3 stop = t.food + local.state( world ).state.root().at( 56, 0, 0 );
	for ( int i = 0; i < 30; ++i )
		step( stop );
	const float pause = local.state( world ).state.phase;
	step( stop );
	assert( pause == floorf( pause ) && local.state( world ).state.phase == pause );
	for ( int i = 0; i < 800 && local.state( world ).state.walking(); ++i )
		step( near );
	assert( local.state( world ).state.mode == Mode::Watch );
	for ( int i = 0; i < 160; ++i )
		step( near );
	assert( local.state( world ).state.quiet == 0 );
	assert( !local.due( city, near ) );
	const auto waiting = local.digest( world );
	step( near );
	assert( waiting == local.digest( world ) && local.due( city, absent ) );
	step( absent );
	assert( local.state( world ).state.quiet == 1 && local.due( city, absent ) );
	for ( int i = 0; i < 1850 && !local.state( world ).mutation.visits; ++i )
		step( absent );
	assert( local.state( world ).mutation.visits == 1 && local.state( world ).state.mode == Mode::Feed );
	assert( world.size() == 1 && local.owner == e );

	rats::History history;
	Visibility all( matrix_identity_float4x4 );
	unsigned packets = 0;
	auto count = [&]( const Object&, uint32_t, uint32_t ) { ++packets; };
	history.prepare( world, local, pageBase, false );
	history.submit( all, true, false, body.model, count );
	assert( !history.seen && packets == Model::packets );
	history.submit( all, true, true, body.model, count );
	const auto visible = history.now;
	step( near );
	history.prepare( world, local, pageBase + V3{ 2500, 0, 0 }, false );
	assert( history.valid && history.now.model.columns[3].x + 2500 == visible.model.columns[3].x );
	unsigned k = 0;
	history.submit( all, true, true, body.model, [&]( const Object& out, uint32_t, uint32_t ) {
		assert( simd_all( out.prior.columns[3] == visible.model.columns[3] ) );
		for ( int j = 0; j < 4; ++j )
			for ( int c = 0; c < 4; ++c )
				assert( simd_all( out.joints.prev[j].columns[c] == visible.link[4 * k + j].columns[c] ) );
		++k;
	} );
	assert( k == Model::packets );
	history.prepare( world, local, pageBase, true );
	assert( !history.valid );
	auto empty = body.model;
	empty.offsets[1] = 0;
	try {
		history.submit( all, true, true, empty, count );
		assert( false );
	} catch ( const std::logic_error& ) {
		assert( !history.seen );
	}
	const auto traits = local.state( world ).variant;
	local.observe( world, city, t.food + V3{ 1690, 0, 0 }, 0, sample );
	assert( !world.alive( e ) && !local.owner && !local.digest( world ) && !world.size() );
	local.observe( world, city, start, 0, sample );
	assert( local.owner && local.owner != e && traits.umber == local.state( world ).variant.umber );
	history.prepare( world, local, pageBase, false );
	assert( !history.valid );
	std::printf( "Rat marker %d %d, food %.0f %.0f %.0f cm, run %.0f cm, checked %u page triangles\n", tile.x,
				 tile.y, t.food.x, t.food.y, t.food.z, t.run, checked );
}
} // namespace

int main() {
	const Body body;
	City city;
	Registry world;
	Runway local;
	local.locate( world, city, V3{} );
	assert( !local.owner && !local.digest( world ) && !local.due( city, V3{ 95, 0, 0 } ) );
	for ( int i = 0; i < 2000; ++i )
		local.observe( world, city, V3{ float( i ), 0, 0 }, 440, sample );
	assert( !world.size() && local.digest( world ) == 0 );
	route( body, V3{ 2300, 2500, -1024 }, Site::Sewer );
	route( body, V3{ 10545, 2470, 0 }, Site::Gallery );
	route( body, V3{ 510545, 2470, 0 }, Site::OpenQuay );
	route( body, V3{ -987700, -727500, -1024 }, Site::Sewer );
}
