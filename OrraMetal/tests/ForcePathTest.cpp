#include "Game/Combat/ForcePath.hpp"
#include <cstdio>
using namespace orra;
namespace {
using namespace combat;
using namespace impact;
using physics::travel::Stops;
void check( bool event, const char* message ) {
	if ( !event )
		throw std::logic_error( message );
}
struct Fixture {
	Registry owner;
	Entity entity = owner.create();
	ArrestBinding who;
	Stops stops{};
	ForcePath path;
	Momentum push;
	Fixture() {
		check( owner.bind( nell, entity ), "Missing body" );
		attachContact( owner, entity, nell );
		who = ArrestBinding::read( owner, nell );
		stops.count = 2;
		auto& x = stops.axes[0];
		x.surface = 831;
		x.face.normal = V3{ 1, 0, 0 };
		x.relativeBeforeMps = V3{ -1, 1.5f, 0 };
		x.normalNs = 27;
		x.removedJ = 12;
		x.axisFraction = .61;
		auto& y = stops.axes[1];
		y = x;
		y.surface = 833;
		y.face.normal = V3{ 0, -1, 0 };
		GuardImpact hit{ V3{ -90, 120, 60 }, {}, 13, 1, anatomy::CuffL, true, .5f };
		hit.drive.source = 24;
		Recoil body;
		push = body.transport( {}, nell, 60, Footing::Grounded, hit );
		check( push.origin.count == 1 && push.origin.rows[0].actor == 24 && push.origin.rows[0].serial == 13 &&
				   !body.transport( {}, nell, 60, Footing::Grounded, hit ).origin.count,
			   "Duplicate guard trace" );
	}
	void step( bool fresh, V2 goal, V2 end, bool aerial = false, uint64_t floor = 0, bool cut = false ) {
		++stops.interval;
		path.begin( stops.interval, cut );
		path.advance( who, fresh ? push : Momentum{}, goal, end, stops, aerial, floor );
	}
};
void supported() {
	Fixture f;
	f.step( true, V2{ -134, 190 }, V2{ -71, 90 }, true );
	const auto& p = f.path.trace();
	check( p.wall( 0 ) && p.wall( 1 ) && p.origin.count == 1 && p.first == 1 && p.interval == 1,
		   "Manifold missing" );
	f.step( false, V2{ -60, 90 }, V2{ 0, 60 }, true );
	check( p.wall( 0 ) && p.wall( 1 ) && p.first == 1 && p.interval == 2, "Lost continuing contribution" );
	f.step( false, V2{ -60, 90 }, V2{ -10, 20 }, true );
	check( !p.wall( 0 ) && p.wall( 1 ), "Restored spent velocity" );
	f.step( false, V2{ -35, 0 }, V2{}, true, 93 );
	check( !p.walls && p.floor == 93 && !f.path.ongoing(), "Landing missed" );
	f.step( false, V2{ -35, 10 }, V2{ -35, 10 } );
	check( !f.path.active(), "Standing motion adopted a spent load" );
	for ( unsigned test = 0; test < 7; ++test ) {
		Fixture q;
		q.step( true, V2{ -90, 160 }, V2{ -85, 160 } );
		if ( test == 0 )
			++q.stops.interval;
		if ( test == 1 ) {
			auto e = q.entity;
			check( q.owner.destroy( e ), "Missing actor" );
			q.entity = q.owner.create();
			check( q.owner.bind( nell, q.entity ), "Binding not retired" );
			attachContact( q.owner, q.entity, nell );
			q.who = ArrestBinding::read( q.owner, nell );
		}
		if ( test == 2 ) {
			check( q.owner.replace( q.entity, ContactBody{ nell } ), "Same-value replacement failed" );
			q.who = ArrestBinding::read( q.owner, nell );
		}
		if ( test == 3 )
			for ( auto& r : q.stops.axes )
				r.relativeBeforeMps = {};
		if ( test == 4 )
			for ( auto& r : q.stops.axes )
				r.axisFraction = 0;
		if ( test == 5 )
			for ( auto& r : q.stops.axes )
				r.relativeBeforeMps = -r.relativeBeforeMps;
		q.step( false, V2{ -85, 160 }, V2{ -42, 80 }, false, 0, test == 6 );
		check( !q.path.trace().walls, "Stale or separating stop inherited a load" );
	}
}
void sequence() {
	Fixture f;
	f.step( true, V2{ -87, 23 }, V2{ -76, 18 } );
	f.push.origin.rows[0].serial = f.push.origin.rows[0].first = 14;
	f.push.deltaCmps = V3{ 0, 45, 0 };
	f.step( true, V2{ -40, 45 }, V2{ -27, 40 } );
	check( !f.path.trace().wall( 0 ) && f.path.trace().wall( 1 ) && f.path.trace().first == 2 &&
			   f.path.trace().origin.rows[0].serial == 14,
		   "Replaced transfer still credited" );
	f.step( false, V2{ 0, -25 }, V2{ 0, -15 } );
	check( !f.path.active(), "Credited counter motion" );
	Events batch;
	Injuries wounds;
	for ( uint64_t i : { 2u, 6u } ) {
		Hit h{ i,
			   8,
			   nell,
			   { Object::Palm, impact::Action::Strike, 24.f, { 25, 18 } },
			   { { 2, 0, 104 }, { -1, 0, 0 }, { -6, 0, 0 }, {}, .375f },
			   { { -3, -24, 103 }, { 1, 0, 0 }, 4 } };
		check( batch.apply( wounds, h, { Medium::Skin, 9.f } ), "Missing receipt" );
	}
	const auto mixed =
		Recoil{}.transport( batch, nell, 60, Footing::Grounded,
							GuardImpact{ V3{ -90, 120, 0 }, {}, 4, 1, anatomy::CuffL, true, .6f } );
	auto rows = mixed.origin.entries();
	check( rows.size() == 3 && rows[0].serial == 2 && rows[1].serial == 4 && rows[2].serial == 6,
		   "Sorted journal dropped a legitimate contribution" );
}
} // namespace
int main() {
	try {
		supported();
		sequence();
		std::puts( "ForcePathTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "ForcePathTest failed %s\n", e.what() );
		return 1;
	}
}
