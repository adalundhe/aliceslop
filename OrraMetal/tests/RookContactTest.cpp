#include "Game/Enemies/RookContact.hpp"
#include "Game/Enemies/RookSurface.hpp"
#include <cstdio>
#include <source_location>

namespace {
using namespace orra;
namespace r = rook;
namespace i = impact;
constexpr float dt = 1.f / 120.f;
constexpr uint32_t instance = 540032;
constexpr V3 mark{ 640, 0, 164 }, origin{ 640, 0, 0 };
void check( bool condition, std::source_location at = std::source_location::current() ) {
	if ( !condition )
		throw std::runtime_error( "Storm Rook contact failed at line " + std::to_string( at.line() ) );
}
float phase( int tick ) {
	return tick <= 408 ? .65f * float( tick ) / 408.f : .65f + .35f * float( tick - 408 ) / 216.f;
}
Receiver target( V3 at, float radius, uint8_t part, uint32_t parry = 0 ) {
	Receiver who{};
	for ( auto& m : who.frame )
		m = matrix_identity_float4x4;
	who.gloves.body.put( applause::Receipt::Head, at, radius, part );
	who.parryTarget = parry;
	return who;
}
i::Injuries offline( unsigned slot, float amount = 1.f, bool initial = true ) {
	i::Record rec{};
	rec.parts[slot] = { .strain = amount,
						.integrityLoss = amount,
						.inhibition = initial ? amount : 0.f,
						.disabled = amount >= .68f };
	return i::Injuries( rec );
}
void ingestion( Mesh& mesh ) {
	std::bitset<r::Count> sites;
	for ( const auto& v : mesh.vertices ) {
		if ( v.uv.w == 0 )
			continue;
		auto k = r::part( int( v.uv.z ), int( v.p.w ) );
		sites.set( k );
		check( r::anatomy( k ).valid() );
	}
	check( sites.all() );
	for ( unsigned k = 0; k < r::probeCount; ++k ) {
		auto w = r::probe( k );
		auto address = r::part( w.link, w.material );
		check( r::canStrike( {}, address ) && r::shape( address, k ).valid() );
		if ( k < r::clawCount )
			check( address == r::SecondL + k / 2 );
		check( !r::canStrike( offline( address ), address ) );
	}
	for ( unsigned k : { 0u, 5u, 14u } ) {
		auto& n = mesh.vertices[r::rim[k].index].n;
		auto saved = n;
		n.xyz = -n.xyz;
		bool rejected = false;
		try {
			r::validate( mesh.vertices, mesh.indices );
		} catch ( const std::runtime_error& ) {
			rejected = true;
		}
		n = saved;
		check( rejected );
	}
	check( !r::canStrike( offline( r::LegL ), r::ThirdL ) && r::canStrike( offline( r::LegL ), r::ThirdR ) );
	check( !r::canStrike( offline( r::WristR ), r::PrimaryR ) &&
		   r::canStrike( offline( r::WristR ), r::PrimaryL ) );
	check( !r::canStrike( offline( r::Jaw ), r::Bill ) && r::canStrike( offline( r::Jaw ), r::SecondL ) );
	bool rejected = false;
	try {
		(void)r::part( 37, 56 );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	check( rejected );
}
// A moving physical station crosses the chosen ORK1 point between
// samples. It never occupies the targeted crown or the actor root.
uint64_t crossing( unsigned k, int tick, bool returned, bool equipment, i::Debris debris, bool spent = false ) {
	auto w = r::probe( k );
	auto address = r::part( w.link, w.material );
	auto feature = r::shape( address, k );
	r::Drive bird;
	for ( int n = 1; n <= tick - 3; ++n )
		bird.advance( dt, phase( n ), false, mark, false, {}, {} );
	r::Drive scout = bird;
	V3 path[3]{};
	for ( int j = 0; j < 3; ++j ) {
		const auto t = phase( tick - 2 + j );
		auto raw = scout.advance( dt, t, false, mark, false, {}, {} );
		path[j] = r::point( r::joints( raw, t ), w, origin );
	}
	const V3 axis = simd_normalize( path[2] - path[1] );
	const V3 slide = -.37f * axis;
	auto who =
		target( path[2], .16f, equipment ? anatomy::Carried : anatomy::ForearmL, returned ? instance : 0 );
	i::Exchange x;
	x.select( instance );
	int count = 0;
	x.begin( who, -3.f * slide, dt );
	for ( int j = 0; j <= 4; ++j ) {
		V3 root = slide * float( j - 2 );
		// The same emitter's earlier spell can occupy the identical
		// station and channel. The contact must still land normally.
		if ( spent && j == 2 ) {
			const i::Shape spell{ i::Object::Shade, i::Action::Strike,	  1,
								  { 8, 8 },			combat::Effect::None, i::Delivery::Spell };
			check( x.release(
				{ instance, spell, path[2] - slide + V3{ 1.17f, 0, 0 }, path[2] - V3{ 5, 0, 0 }, 1, 1 } ) );
		}
		const combat::Cover open{};
		x.begin( who, root, dt, []( uint32_t, combat::AnchorResponse& ) {}, &open );
		check( !x.intercept().emitter );
		const auto t = phase( tick - 2 + j );
		bird.advance( dt, t, false, mark, false, x.injuries( instance ), {} );
		bool landed = r::rake( x, who, bird, instance, origin );
		x.finishFlights();
		const bool turn = returned && equipment && !spent;
		if ( spent && j == 2 ) {
			const auto& earlier = x.intercept();
			check( earlier.confirmed( instance ) && earlier.deflection.hit.serial && !earlier.channel &&
				   !earlier.station );
			check( x.delivered().count == 1 &&
				   x.delivered().lastContact().contact.fraction > earlier.fraction );
		}
		if ( !x.delivered().count && x.returns().empty() ) {
			check( !landed );
			continue;
		}
		++count;
		check( j == 2 && landed != turn && bird.landed && bird.struck() != turn );
		check( x.delivered().count == size_t( !turn ) && x.returns().size() == size_t( equipment ) );
		if ( !turn ) {
			const auto& h = x.delivered().records[0];
			check( h.source == instance && h.site.part == who.part( 0 ) && h.shape.object == feature.object );
			const auto& c = h.contact;
			check( c.fraction > 0.f && c.fraction < 1.f );
			check( simd_distance( c.velocityMps, ( path[2] - path[1] - slide ) * ( .01f / dt ) ) < .0002f );
			check( simd_distance( c.accelerationMps2,
								  ( path[2] - 2.f * path[1] + path[0] ) * ( .01f / ( dt * dt ) ) ) < .025f );
		}
		if ( equipment ) {
			const auto& e = *x.returns().begin();
			check( e.turned() == turn && e.response.debris == debris && e.hit.site.part == address );
			check( simd_distance( e.hit.site.bindCm, w.local ) < .0001f && e.hit.recipient == instance );
			check( x.injuries( instance ).active() && !x.injuries( instance + 1 ).active() );
			check( x.injuries( instance ).snapshot().surface.front().material ==
				   r::anatomy( address ).surface );
		}
	}
	check( count == 1 );
	return bird.digest();
}
// With the original aim fixed, the same head station can escape the
// foot and still enter the returning outer wing. Mirror the late route
// to prove that a proximity test would give a false positive.
void lateral( float side ) {
	r::Drive d;
	i::Exchange x;
	x.select( instance );
	auto who = target( V3{ 0, 0, 155.3f }, 8.63f, anatomy::Head );
	int first = -1;
	for ( int n = 1; n <= 624; ++n ) {
		V3 player = V3{ 114, 84 * side, 0 } * r::ease( float( n ), 201.f, 390.f );
		x.begin( who, player, dt );
		d.advance( dt, phase( n ), false, mark + r::turn( player ), false, x.injuries( instance ), {} );
		if ( !r::rake( x, who, d, instance, origin ) )
			continue;
		check( first < 0 && x.delivered().count == 1 );
		const auto& h = x.delivered().records[0];
		check( h.shape.object == i::Object::Wing && h.shape.action == i::Action::Sweep );
		check( h.site.part == anatomy::Head && simd_length( h.contact.velocityMps ) > 1.f );
		first = n;
	}
	check( side < 0 ? first >= 435 && first <= 439 : first < 0 );
}
void reach( bool reverse, bool grounded ) {
	r::Drive d;
	auto wounds = offline( grounded ? r::ShoulderL : r::LegL + int( reverse ) );
	i::Exchange x;
	x.select( instance );
	auto who = target( V3{ 0, 0, 155.3f }, 8.63f, anatomy::Head );
	int tick = -1;
	float high = 0;
	for ( int n = 1; n <= 624; ++n ) {
		x.begin( who, {}, dt );
		auto load = d.advance( dt, phase( n ), reverse, mark, false, wounds, {} );
		high = std::max( high, r::carriage( load, phase( n ), reverse ).origin.z );
		if ( r::rake( x, who, d, instance, origin ) ) {
			check( tick < 0 && x.delivered().count == 1 &&
				   x.delivered().records[0].shape.object == i::Object::Beak );
			tick = n;
		}
	}
	check( grounded ? tick < 0 && high <= 194.f : tick >= 380 && tick <= 389 && high > 300.f );
	std::printf( "Rook reverse=%d grounded=%d beak=%d peak %.2f cm\n", reverse, grounded, tick, high );
}
// Opposite contacts have separate surface wear, recoil and capacity.
void breakage() {
	i::Injuries wounds;
	auto w = r::probe( 25 );
	auto k = r::part( w.link, w.material );
	check( k == r::PrimaryL );
	i::Hit h{ 1,
			  i::nell,
			  instance,
			  { i::Object::Guard, i::Action::Deflect, 5.8f, { 11.4f, 7.2f } },
			  { {}, r::front, { 14, 3, 0 }, {}, .31f },
			  { w.local, w.normal, k } };
	for ( ; h.serial <= 12 && !wounds.detached(); ++h.serial ) {
		auto cut = wounds.receive( h, r::anatomy( k ) );
		check( cut.debris == i::Debris::Pinion && cut.change == i::Change::Tear );
	}
	check( wounds.detached() == ( 1u << k ) );
	check( !r::canStrike( wounds, k ) && r::canStrike( wounds, r::PrimaryR ) );
	BodyLoad state{};
	int gone = 0;
	for ( int n = 0; n <= 25; ++n ) {
		wounds.advance( dt );
		r::innervate( state, wounds );
		auto pose = r::joints( state, .625f );
		check( rookRetainedCm( w.local, 76, pose ) > 0.f && rookRetainedCm( V3{ 18, 0, 0 }, 56, pose ) > 0.f );
		if ( rookRetainedCm( w.local, 56, pose ) < 0 )
			++gone;
	}
	check( gone > 0 && gone < 26 && state.loss.y > .99f && state.loss.z == 0 );
	check( !wounds.receive( h, r::anatomy( k ) ).effective() );
	for ( int link : { 2, 3, 56, 76 } ) {
		state.loss.x = .78f;
		auto pose = r::joints( state, .562f );
		V4 uv{ 0, 0, float( link ), 1 };
		const V3 p = link >= 56 ? V3{ 103, 6, -2 } : V3{ 54, 2, -4 };
		auto q = [&]( V3 a ) { return rookPoint( a, r::up, uv, pose, false ); };
		auto normal = rookPoint( p, r::up, uv, pose, true );
		for ( auto tangent : { r::front, r::right } ) {
			V3 step = .4f * tangent;
			check( std::abs( simd_dot( normal, simd_normalize( q( p + step ) - q( p - step ) ) ) ) < .0003f );
		}
		check( ( rookWear( p, link, 57, state ) > 0 ) == ( link != 76 ) );
	}
}
void support( const Mesh& mesh, int side ) {
	std::vector<const Vertex*> foot;
	for ( const auto& v : mesh.vertices ) {
		auto k = int( v.uv.z );
		if ( ( k >= 16 && k <= 23 ) || ( k >= 32 && k <= 35 ) )
			foot.push_back( &v );
	}
	r::Drive d;
	i::Injuries injury;
	float clearance = 1.e5f, peak = 0.f, gap = 0.f;
	V3 last[3]{}, rate[3]{};
	for ( int n = 1; n <= 624; ++n ) {
		auto t = phase( n );
		if ( n == 393 )
			injury = offline( r::LegL + side, 1, false );
		injury.advance( dt );
		auto load = d.advance( dt, t, false, mark, false, injury, {} );
		auto pose = r::joints( load, t );
		for ( int j = 0; j < 3; ++j ) {
			auto point = r::site( pose, j == 0 ? 2 : 17 + j, j == 0 ? V3{ 78, -10, -29 } : V3{} );
			auto v = point - last[j];
			if ( n > 2 )
				peak = std::max( peak, simd_length( v - rate[j] ) );
			rate[j] = v;
			last[j] = point;
		}
		for ( int j = 0; j < 2; ++j ) {
			auto leg = r::support( r::carriage( load, t, false ), t, j );
			gap = std::max( { gap, std::abs( simd_distance( leg.hip, leg.knee ) - 29.f ),
							  std::abs( simd_distance( leg.ankle, leg.knee ) - 37.f ) } );
		}
		if ( t > .89f )
			for ( auto v : foot ) {
				auto p = rookPoint( v->p.xyz, v->n.xyz, v->uv, pose, false );
				if ( std::abs( p.y ) < 42.f )
					clearance = std::min( clearance, std::hypot( p.x, p.z - r::barHeight ) - r::barRadius );
			}
	}
	std::printf( "Rook leg %d peak second difference %.3f cm, rail %.4f cm, gap %.6f cm\n", side, peak,
				 clearance, gap );
	check( peak < 1.6f && clearance >= -.001f && clearance < .06f && gap < .001f );
}
void exposure() {
	r::Drive calm, breeze, wet, replay;
	weather::Coating dry{}, wind{}, rain{};
	weather::Exposure air{};
	air.windMps = { .8f, 5.4f, .4f };
	float windCm = 0, wetCm = 0;
	for ( int n = 1; n <= 420; ++n ) {
		auto t = phase( n );
		wind.advance( air, dt, .75f );
		auto drizzle = air;
		drizzle.rain = n < 250 ? 1.f : 0.f;
		rain.advance( drizzle, dt, .75f );
		auto sample = [&]( r::Drive& d, const weather::Coating& coat ) {
			auto load = d.advance( dt, t, false, mark, false, {}, coat );
			return r::site( r::joints( load, t ), 56, V3{ 114, 0, -2 } );
		};
		auto p = sample( calm, dry ), a = sample( breeze, wind ), b = sample( wet, rain );
		check( simd_all( b == sample( replay, rain ) ) && wet.digest() == replay.digest() );
		windCm = std::max( windCm, simd_distance( p, a ) );
		wetCm = std::max( wetCm, simd_distance( a, b ) );
	}
	check( windCm > .1f && wetCm > .2f && rain.water > .1f && rain.local.rain == 0.f && dry.water == 0.f );
	auto key = wet.digest();
	wet.advance( 0.f, 1.f, true, {}, true, {}, dry );
	check( wet.digest() == key );
	std::printf( "Rook wind %.2f cm, retained water %.2f cm\n", windCm, wetCm );
	bool bad = false;
	rain.water = NAN;
	try {
		wet.advance( dt, .6f, false, mark, false, {}, rain );
	} catch ( const std::invalid_argument& ) {
		bad = true;
	}
	check( bad );
}
} // namespace
int main() {
	Mesh mesh;
	r::append( mesh );
	ingestion( mesh );
	const auto passive = crossing( 2, 390, false, true, i::Debris::Chip );
	check( crossing( 2, 390, true, true, i::Debris::Chip, true ) == passive );
	crossing( 16, 376, true, true, i::Debris::Chip );
	crossing( 31, 429, true, true, i::Debris::Pinion );
	crossing( 21, 378, true, false, i::Debris::None );
	for ( bool reverse : { false, true } ) {
		lateral( reverse ? 1.f : -1.f );
		reach( reverse, false );
		reach( reverse, true );
		support( mesh, reverse );
	}
	breakage();
	exposure();
}
