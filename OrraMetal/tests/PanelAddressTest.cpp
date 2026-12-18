#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Combat/PanelAddress.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::fabric;
void check( bool condition, const char* message ) {
	if ( !condition )
		throw std::runtime_error( message );
}
template <class F> void reject( F f ) {
	try {
		f();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::runtime_error( "Invalid panel assignment accepted" );
}
void controls() {
	// Four columns roll into the first cell. The open cut has the same guide
	// spacing, but its last column cannot acquire a connection to the first.
	DressStudy s;
	s.cut[0] = { DressStudy::Ring, weave::Taffeta, 4, 2, 0, 0, 1, 1, 0, 0, 3 };
	s.cut[1] = { DressStudy::Fan, weave::Broadcloth, 4, 2, 8, 0, 1, 1, 0, 0, 7 };
	s.panel.guide.resize( 16 );
	for ( unsigned i = 0; i < 16; ++i ) {
		auto& g = s.panel.guide[i];
		g.fabric = i < 8 ? weave::Taffeta : weave::Broadcloth;
		g.freeM = i < 8 ? .02f : 0.f;
	}
	s.pins = { { 30, 3, 4u << 16 | 7, 32768 },
			   { 31, 1u << 16, 5u << 16 | 4, 32768 },
			   { 32, 7u << 16 | 6, 11u << 16 | 10, 0 },
			   { 33, 11u << 16 | 11, 15u << 16 | 15, 0 },
			   { 34, 3, 4u << 16 | 7, 16384u << 16 | 32768 } };
	const auto p = atPin( s, 0 );
	check( p.cut == 1 && p.circular && p.material == resources::FabricResponse::Taffeta.uuid &&
			   p.grid.x > 3.49f && p.grid.x < 3.51f && p.roomCm == 2.f,
		   "Incorrect ring coordinate" );
	const auto q = atPin( s, 3 );
	check( q.cut == 2 && !q.circular && q.grid.x == 3 && q.roomCm == 0.f, "Folded an open fan" );
	const auto tri = onTriangle( s, { 30, 31, 34 }, V3{ .25f, .5f, .25f } );
	check( tri.grid.x < .001f && tri.grid.y > .06f && tri.grid.y < .065f,
		   "Wrap interpolated through opposite side" );
	reject( [&] { atPin( s, 2 ); } );
	reject( [&] { atPin( s, 7 ); } );
	reject( [&] { onTriangle( s, { 30, 31, 33 }, V3{ .5f, .25f, .25f } ); } );
	reject( [&] { onTriangle( s, { 30, 31, 34 }, V3{ .5f, .25f, .26f } ); } );
	reject( [&] { onTriangle( s, { 30, 31, 31 }, V3{ .5f, .25f, .25f } ); } );
	reject( [&] { onTriangle( s, { 30, 31, 41 }, V3{ .5f, .25f, .25f } ); } );
	reject( [&] { onTriangle( s, { 30, 31, 34 }, V3{ NAN, .25f, .75f } ); } );
}
void complete() {
	Nell n;
	n.load();
	const auto& s = *n.dress;
	std::array<size_t, DressStudy::Cuts> count{};
	unsigned mobile = 0, pinned = 0, rolling = 0;
	for ( size_t i = 0; i < s.pins.size(); ++i ) {
		const auto p = atPin( s, i );
		const auto& pin = s.pins[i];
		const auto& f = s.cut[p.cut - 1];
		check( p.cut && p.cut <= DressStudy::Cuts && p.grid.x >= 0 && p.grid.y >= 0 && p.grid.y <= f.rows - 1 &&
				   ( p.circular ? p.grid.x < f.columns : p.grid.x <= f.columns - 1 ) &&
				   p.material == profile( f.material ).uuid,
			   "Lost a panel or material" );
		check( p.roomCm == weave::LayerSite::from( pin ).reachCm( s.panel.guide ),
			   "Lost the movement allowance" );
		++count[p.cut - 1];
		( p.roomCm > 0 ? mobile : pinned )++;
		if ( pin.tap( 1 ) < pin.tap( 0 ) )
			++rolling;
	}
	check( count == s.sites && mobile && pinned && rolling, "Missing a cut or wrap" );
	unsigned stitched = 0;
	for ( unsigned i = 0; i < s.panel.edge.size(); ++i ) {
		const auto& edge = s.panel.edge[i];
		if ( edge.axis != weave::Axis::Stitch )
			continue;
		const auto key = stitch( s, i );
		check( key.a == edge.a && key.b == edge.b, "Replaced a stitch" );
		++stitched;
	}
	check( stitched && stitched == s.stitches, "Stitch coverage" );
	reject( [&] { stitch( s, 0 ); } );
	reject( [&] { stitch( s, s.panel.edge.size() ); } );
	std::printf( "panels %zu sites %zu mobile %u fixed %u wrap %u stitches %u\n", s.sites.size(), s.pins.size(),
				 mobile, pinned, rolling, stitched );
}
} // namespace
int main() {
	controls();
	complete();
}
