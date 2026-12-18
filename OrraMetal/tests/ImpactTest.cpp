#include "Game/Combat/Injuries.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include "Game/City/SurfaceMarks.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::impact;
namespace {
void check( bool q, const char* reason ) {
	if ( !q )
		throw std::logic_error( reason );
}
void bad( auto op ) {
	try {
		op();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Malformed collision accepted" );
}
constexpr Part muscle{ Medium::Skin, 9.f, 1.f, 1.f };
Hit sample() {
	Hit h;
	h.source = 64;
	h.recipient = nell;
	h.serial = 1;
	h.shape = { impact::Object::Palm, Action::Strike, 24.f, { 25, 18 } };
	h.contact = { { 2, 0, 104 }, { 1, 0, 0 }, { 6, 2, 0 }, { 0, 0, 0 }, .375f };
	h.site = { { -3, -24, 103 }, { -1, 0, 0 }, 4 };
	return h;
}
} // namespace
void chart() {
	const V3 root{ 113.4f, -7.1f, -15.f };
	// Shear a contact patch. Simply transposing a rotation would lose
	// which side of the crease received the incoming load.
	auto world = []( V3 p ) -> V3 { return V3{ 8.f + p.z + .3f * p.y, 12.f - 1.2f * p.y, 19.f + .75f * p.x }; };
	auto m = inverseChart( root, world );
	V3 slide{ .247f, -.06f, .513f };
	check( simd_distance( simd_mul( m, world( root + slide ) - world( root ) ), slide ) < .0001f,
		   "Deforming contact inverse" );
	bool failed = false;
	try {
		(void)inverseChart( root, []( V3 x ) { return V3{ x.x, x.x, x.z }; } );
	} catch ( const std::logic_error& ) {
		failed = true;
	}
	check( failed, "Singular wound direction accepted" );
}
void marker() {
	Injuries state;
	check( bindMarks( state ).bounds.x == 0, "uninjured mark" );
	auto h = sample();
	h.slideInBind = { 0, 0, 2.2f };
	h.shape.action = Action::Slice;
	state.receive( h, muscle );
	auto block = bindMarks( state );
	auto m = block.rows[0];
	check( block.bounds.x == 1 && block.bounds.y == markBit( 4 ) && m.site.w == 4 &&
			   m.info.x == unsigned( Change::Cut ) && std::abs( cosf( m.axis.w ) ) < .00001f &&
			   sinf( m.axis.w ) > .99f,
		   "missing bind tangent or ownership" );
	check( ( nellSites( V4{ 0, -23, 99, 3 }, V4{ 0, 0, 1, 1 } ) & block.bounds.y ) != 0, "lost forearm mark" );
	check( !( nellSites( V4{ 0, -23, 99, 7 }, V4{ 0, 0, mountRow(), 1 } ) & block.bounds.y ),
		   "unrelated cuff changed" );
	check( !( nellSites( V4{ 0, 23, 99, 3 }, V4{ 0, 0, 1, 2 } ) & block.bounds.y ),
		   "contralateral arm changed" );
	for ( int side = 0; side < 2; ++side ) {
		auto sites = [side]( float finish, float index ) {
			return nellSites( V4{ 0, 0, 84, finish }, V4{ 0, 0, index, float( side + 1 ) } );
		};
		const auto hand = markBit( side ? anatomy::HandR : anatomy::HandL );
		const auto cuff = markBit( side ? anatomy::CuffR : anatomy::CuffL );
		check( sites( 5, -4 ) == hand && sites( 9, -4 ) == hand && sites( 6, -4 ) == hand &&
				   sites( 6, -100 ) == hand,
			   "Packed hand index inherited a mount mark" );
		check( sites( 6, mountRow() ) == cuff && sites( 7, mountRow() ) == cuff,
			   "Lost leather or stud mount mark" );
	}
	check( vowSite( 21 ) == 5 && vowSite( 28 ) == 21 && applauseSite( V4{ .8f, 209, 5, 2 }, .1f ) == 12,
		   "recipient chart drift" );
	h.slideInBind.y = NAN;
	h.serial = 2;
	bad( [&] { state.receive( h, muscle ); } );
}
void spans() {
	// Middle of an articulated leg, well clear of either end sphere.
	V3 a{ -15, -5, 0 }, b{ -15, 15, 0 }, da{ 30, 0, 0 };
	auto q = closingSpan( a, b, da, da, 2.f );
	check( fabsf( q.time - 13.f / 30.f ) < .00001f && fabsf( q.along - .25f ) < .00001f,
		   "Skipped centre of span" );
	V3 d{ 0, 0, 5 };
	check( closingSpan( a + d, b + d, da, da, 2 ).time > 1.f, "Missed leg reported" );
	check( closingSpan( a, b, da, da, 2, .25f ).time > 1.f, "Ordering override" );
	check( closingSpan( V3{ 1, -2, 0 }, V3{ 1, 1, 0 }, da, da, 2 ).time > 1.f, "Separating leg" );
	// A turning axis. At t=.5 the endpoints line up at x=-2 for
	// the first time the centre reaches the surface.
	q = closingSpan( V3{ -12, -8, 0 }, V3{ -6, 8, 0 }, V3{ 20, 0, 0 }, V3{ 8, 0, 0 }, 2 );
	check( fabsf( q.time - .5f ) < .00001f && fabsf( q.along - .5f ) < .00001f, "Rotating span missed" );
	q = closingSpan( a, a, da, da, 6 );
	check( fabsf( q.time - closingEntry( a, da, 6, 0 ) ) < .00001f && !q.along, "Zero length axis" );
	bad( [&] { closingSpan( a, b, da, da, 0 ); } );
}
int main() {
	spans();
	chart();
	marker();
	auto h = sample();
	auto p = evaluate( h, muscle );
	check( p.transfer.normalMps == 6 && p.transfer.slipMps == 2 && p.change == Change::Bruise, "Flat impact" );
	const auto t = resolve( h, 24, 0, 1 );
	check( t.energyJ == 0 && t.normalNs == 144 && t.slideNs == 0, "Elastic limit" );
	auto away = h;
	away.contact.velocityMps.x = -1;
	check( !evaluate( away, muscle ).effective(), "Receding contact" );
	auto narrow = h;
	narrow.shape = { impact::Object::Sword, Action::Pierce, 1.64f, { 1.6f, 1.1f } };
	auto q = evaluate( narrow, muscle );
	check( q.change == Change::Puncture && q.local > p.local && q.body < p.body && q.cut > p.cut &&
			   q.debris == Debris::Blood,
		   "Narrow and broad contacts collapsed" );
	auto vary = h;
	vary.shape.massKg *= .5f;
	check( evaluate( vary, muscle ).body < p.body, "Mass not coupled" );
	vary = h;
	vary.shape.diameterCm.y *= .5f;
	auto small = evaluate( vary, muscle );
	check( small.local > p.local && small.body == p.body, "Area changes momentum" );
	vary = h;
	vary.contact.accelerationMps2.x = 450;
	auto faster = evaluate( vary, muscle );
	vary.contact.accelerationMps2.x = -450;
	auto slower = evaluate( vary, muscle );
	check( faster.local > p.local && slower.local < p.local &&
			   faster.transfer.normalNs == slower.transfer.normalNs,
		   "Acceleration absent or double counted" );
	vary = h;
	vary.contact.velocityMps.x *= .5f;
	check( evaluate( vary, muscle ).body < p.body, "Speed not coupled" );
	vary = h;
	vary.shape.object = impact::Object::Shade;
	check( evaluate( vary, muscle ).local < p.local, "Object not coupled" );
	vary = h;
	vary.shape.action = Action::Slice;
	check( evaluate( vary, muscle ).change == Change::Cut, "Action not coupled" );
	V3 before{ -5, 1, 0 };
	auto g = movingPair( {}, V3{ 1, 0, 0 }, V3{ -3, 1, 0 }, V3{ 0, 1, 0 }, .5f, .01f, &before );
	check( g.velocityMps.x == 3.f && g.accelerationMps2.x == 100.f, "Source and target derivatives" );
	bad( [&] { movingPair( {}, V3{}, V3{}, V3{}, .4f, 0.f ); } );
	vary = h;
	vary.contact.normal = {};
	bad( [&] { evaluate( vary, muscle ); } );
	vary = h;
	vary.shape.diameterCm.x = NAN;
	bad( [&] { evaluate( vary, muscle ); } );
	vary = h;
	vary.site.part = 255;
	bad( [&] { evaluate( vary, muscle ); } );
	vary = h;
	vary.contact.accelerationMps2.x = INFINITY;
	bad( [&] { evaluate( vary, muscle ); } );
	auto stone = evaluate( h, { Medium::Porcelain, 12.f } );
	check( stone.change == Change::Crack && stone.debris == Debris::Chip && stone.cut == 0,
		   "Ceramic response" );
	Injuries body;
	check( body.receive( narrow, muscle ).effective(), "Missing primary injury" );
	auto key = body.digest();
	check( !body.receive( narrow, muscle ).effective() && body.digest() == key,
		   "Sustained overlap multiplied damage" );
	check( body.part( 4 ).function() == 1.f, "Abrupt inhibition" );
	body.advance( .008f );
	float granted = body.part( 4 ).function();
	body.advance( .008f );
	check( granted < 1.f && body.part( 4 ).function() < granted && body.part( 7 ).function() == 1.f,
		   "Bilateral leak" );
	for ( uint64_t i = 2; i < 8; i++ ) {
		narrow.serial = i;
		body.receive( narrow, muscle );
	}
	check( body.disabled() == ( 1u << 4 ) && body.detached() == 0, "Local disable" );
	auto s = body.snapshot();
	check( s.valid() && s.surface[0].active() && !s.surface[1].active(), "Repeated site merge" );
	Injuries copy( s );
	for ( int i = 0; i < 120; i++ ) {
		copy.advance( 1.f / 120.f );
		body.advance( 1.f / 120.f );
	}
	check( copy.snapshot() == body.snapshot() && body.part( 4 ).function() < .001f, "Restart or recovery" );
	Injuries glass;
	for ( int i = 0; i < 12; i++ ) {
		h.serial++;
		glass.receive( h, { Medium::Glass, 12.f, 1.6f, 1.f, true } );
	}
	check( glass.detached() == ( 1u << 4 ), "Missing breakaway" );
	glass.advance( .07f );
	check( glass.part( 4 ).separation > 0.f && glass.part( 4 ).separation < 1.f, "No fracture transition" );
	h.serial++;
	check( !glass.receive( h, muscle ).effective(), "Re-hit missing part" );
	std::printf(
		"ImpactTest: narrow %.3f local / %.3f body, broad %.3f / %.3f, braking %.3f rising %.3f. PASS\n",
		q.local, q.body, p.local, p.body, slower.local, faster.local );
}
