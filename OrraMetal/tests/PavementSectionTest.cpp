#include "Game/Physics/PavementSection.hpp"
#include <cstdio>
#include <numbers>
using namespace orra;
using namespace orra::physics::pavement;
namespace {
void need( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}
template <class F> void rejected( const F& f ) {
	try {
		f();
	} catch ( const std::domain_error& ) {
		return;
	}
	throw std::runtime_error( "Invalid paving accepted" );
}
void square( Grid& g, float x0, float x1, float y0, float y1, const auto& z, bool flip = false ) {
	V3 a{ x0, y0, z( x0, y0 ) }, b{ x1, y0, z( x1, y0 ) }, c{ x1, y1, z( x1, y1 ) }, d{ x0, y1, z( x0, y1 ) };
	if ( flip ) {
		g.emit( a, b, d );
		g.emit( b, c, d );
	} else {
		g.emit( a, b, c );
		g.emit( a, c, d );
	}
}
void analytic() {
	// Known rise across a rectangular slab. At half rising head the
	// wetted plan is half, the integrated mean depth is one eighth.
	for ( int n : { 1, 2, 3, 4, 6, 7, 8, 11, 13, 16, 35, 63, 99, 125, 127, 128 } )
		for ( bool flip : { false, true } ) {
			Grid g( n );
			square( g, 0, 50, 0, 50, []( float x, float ) { return .04f * x - 1.f; }, flip );
			g.seal();
			Profile::Store s;
			double mean = 0, area = 0;
			std::vector<double> heights;
			for ( const auto& x : g.part ) {
				const auto p = x.bed.compile( s, g.pitch * g.pitch, heights );
				const auto m = p.at( s, 0 );
				mean += m.meanM / g.part.size();
				area += m.fraction / g.part.size();
			}
			need( std::abs( mean - .0025 ) < 1e-9 && std::abs( area - .5 ) < 1.e-6,
				  "Paving slope integrated incorrectly" );
		}
	// Right triangular hollow. V/A = (h-z0)^3/(3*rise^2).
	Facet f{ .5, 0, .01, .01 };
	auto q = f.at( .005 );
	need( std::abs( q.meanM - .005 / 12. ) < 1e-14 && std::abs( q.fraction - .25 ) < 1e-14,
		  "Triangular hollow" );
	auto reverse = Facet{ .5, 0, 0, .01 }.at( .005 );
	need( std::abs( reverse.meanM - ( .005 - .01 / 3. + .005 / 12. ) ) < 1.e-14 && reverse.fraction == .75,
		  "Triangular cap" );
}
void ledge() {
	Grid g( 1 );
	square( g, 0, 5, 0, 50, []( float, float ) { return -2.f; } );
	square( g, 5, 50, 0, 50, []( float, float ) { return 1.25f; } );
	g.seal();
	Profile::Store s;
	std::vector<double> heights;
	auto p = g.part[0].bed.compile( s, 2500, heights );
	const auto wet = p.surface( s, .00025 );
	need( std::abs( wet.levelM + .0175 ) < 1.e-8 && std::abs( wet.coverage - .1 ) < 1.e-6, "Submerged curb" );
	const auto full = p.surface( s, .00425 );
	need( std::abs( full.levelM - .0135 ) < 1.e-8 && full.coverage == 1, "Missing terrace overflow" );
	// Rising and falling lines meet inside a segment. Each outer
	// bank is low at a different end. The true saddle lies at +1cm.
	Gate::Store store;
	std::array<Span, 1> a{ { { 0, 50, 0, 2 } } }, b{ { { 0, 50, 2, 0 } } };
	auto gate = Gate::stitch( store, a, b, 50 );
	auto closed = gate.at( store, .0099 ), open = gate.at( store, .015 );
	need( !closed.fraction && !closed.cubeM3 && std::abs( open.fraction - .5 ) < 1.e-6 &&
			  std::abs( open.meanM - .00125 ) < 1.e-9 && std::abs( open.cubeM3 - 1.5625e-8 ) < 1.e-13 &&
			  std::abs( open.squareM2 - 1.25e-5 / 3. ) < 1.e-12,
		  "False breached sill" );
	b.front().high = 40;
	rejected( [&] { Gate::stitch( store, a, b, 50 ); } );
	rejected( [] {
		Grid p( 4 );
		p.emit( { 0, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 } );
	} );
	rejected( [] {
		Grid p( 4 );
		p.emit( { 0, 0, 0 }, { 0, 1, 0 }, { 1, 0, 0 } );
	} );
	rejected( [] {
		Grid p( 4 );
		square( p, 0, 49, 0, 50, []( float, float ) { return 0.f; } );
		p.seal();
	} );
	rejected( [] {
		Grid p( 2 );
		for ( int i = 0; i < 2; i++ )
			square( p, 0, 50, 0, 50, []( float, float ) { return 0.f; } );
		p.seal();
	} );
}
// Direct clipping on each side of every height must agree with the
// stored limits, including a terrace next to a face that merely touches it.
unsigned checkLimits( const Cut& cut, const Profile::Store& store, Profile p, const std::vector<double>& z ) {
	const auto nodes = store[p];
	unsigned ordinal = 0;
	for ( double h : z ) {
		if ( ordinal && nodes[ordinal - 1].z == float( h ) )
			continue;
		need( ordinal < nodes.size(), "Missing storage knot" );
		const auto& node = nodes[ordinal++];
		const auto upper = cut.at( h ), lower = cut.at( h, false );
		need( node.z == float( h ) && node.v == float( upper.meanM ) && node.v == float( lower.meanM ) &&
				  node.before == float( lower.fraction ) && node.after == float( upper.fraction ),
			  "Wrong wetted area at a terrace" );
	}
	need( ordinal == nodes.size(), "Spurious receiver height" );
	return ordinal;
}
void mixedLimits() {
	Cut strip;
	auto add = [&]( double lo, double mid, double hi ) {
		const auto x = double( strip.pieces.size() );
		strip.insert( { x, 0, lo }, { x + 1., 0, mid }, { x, 1, hi } );
	};
	add( -1., -1., -1. );
	add( -1., -1., 0. );
	add( -1., 0., 0. );
	add( 0., 0., 0. );
	add( -1., 0., 1. );
	add( 0., 0., 1. );
	add( 0., 1., 1. );
	add( 1., 1., 1. );
	Profile::Store store;
	std::vector<double> heights;
	auto p = strip.compile( store, 4., heights );
	need( checkLimits( strip, store, p, heights ) == 3, "Terrace count" );
	for ( const auto& x : store[p] )
		need( x.after - x.before == .125f, "Wrong jump at a shared edge" );
}

void convergence() {
	unsigned limits = 0;
	double worstV = 0, worstA = 0, worstH = 0, integral[4]{};
	int trials = 0;
	for ( int n : { 1, 2, 4, 6, 8, 16, 32 } ) {
		Grid g( n );
		// One narrow joint, two different slopes, a chip and two footway
		// crossfalls. Cut at fixed physical coordinates for every layout.
		const float xs[]{ 0, 3.3f, 9.7f, 21.65f, 22.19f, 23.f, 33.8f, 50 };
		const float ys[]{ 0, 7.1f, 17.9f, 30.11f, 40.f, 50 };
		auto z = []( float x, float y ) {
			return .12f * sinf( .08f * x ) + y * .013f + ( x > 22.f && x < 22.9f ? -.89f : 0.f ) +
				   ( y > 30.f && x < 4.f ? .95f : 0.f );
		};
		for ( int x = 0; x < 7; x++ )
			for ( int y = 0; y < 5; y++ )
				square( g, xs[x], xs[x + 1], ys[y], ys[y + 1], z, ( x + y ) % 2 );
		g.seal();
		Profile::Store store;
		Gate::Store edges;
		std::vector<double> heights;
		double vv[4]{};
		for ( int y = 0; y < n; y++ )
			for ( int x = 0; x < n; x++ ) {
				const auto& c = g( x, y );
				auto p = c.bed.compile( store, g.pitch * g.pitch, heights );
				limits += checkLimits( c.bed, store, p, heights );
				if ( x + 1 < n )
					Gate::stitch( edges, c.edge[Patch::East], g( x + 1, y ).edge[Patch::West], g.pitch );
				if ( y + 1 < n )
					Gate::stitch( edges, c.edge[Patch::North], g( x, y + 1 ).edge[Patch::South], g.pitch );
				for ( int i = 0; i < 4; i++ )
					vv[i] += p.at( store, .004 * i - .002 ).meanM / ( n * n );
				double last = -1.;
				for ( int i = 0; i <= 160; i++ ) {
					const double level = -.01 + i * .00025;
					const auto exact = c.bed.at( level ), r = p.at( store, level );
					worstV = std::max( worstV, std::abs( r.meanM - exact.meanM ) );
					worstA = std::max( worstA, std::abs( r.fraction - exact.fraction ) );
					if ( exact.fraction > .001 && exact.meanM > 1.e-9 ) {
						auto f = p.surface( store, exact.meanM );
						worstH = std::max( worstH, std::abs( f.levelM - level ) );
					}
					need( r.meanM >= last - 2.e-9 && r.fraction >= 0 && r.fraction <= 1,
						  "Nonmonotone storage" );
					last = r.meanM;
					trials++;
				}
			}
		for ( int i = 0; i < 4; i++ ) {
			if ( n == 1 )
				integral[i] = vv[i];
			need( std::abs( vv[i] - integral[i] ) < 5.e-9, "Changing resolution changed capacity" );
		}
	}
	printf( "Both one-sided areas checked at %u heights\n", limits );
	printf( "Storage checks %d, max volume/area %.9g m, fractional area %.9g, level %.9g m\n", trials, worstV,
			worstA, worstH );
	fflush( stdout );
	need( worstV < 5.e-9 && worstH < 1.e-7 && worstA < 1.e-4, "Pavement profile reconstruction" );
}
void horizontal() {
	std::vector<double> z;
	Profile::Store bag;
	unsigned checks = 0;
	for ( int i = -2048; i <= 2048; i++ ) {
		double y = -2. + .00002 * i;
		Cut strip;
		strip.insert( { 0, 0, y }, { 1, 0, y }, { 0, 1, y } );
		strip.insert( { 1, 0, y }, { 1, 1, y + .03 }, { 0, 1, y } );
		auto c = strip.compile( bag, 1., z );
		const auto lower = bag[c].front();
		need( !lower.v && lower.after == .5f && !lower.before, "Nonempty terrace at zero pressure" );
		const auto tiny = c.surface( bag, 1.e-20 );
		need( std::isfinite( tiny.levelM ) && tiny.coverage >= .49999 && tiny.coverage < .50001 &&
				  std::abs( tiny.levelM - .01 * y ) < 1.1e-9,
			  "Thin film fell through terrace" );
		++checks;
	}
	Cut flat;
	flat.insert( { 0, 0, -2.01 }, { 1, 0, -2.01 }, { 0, 1, -2.01 } );
	auto c = flat.compile( bag, .5, z );
	need( c.surface( bag, 1.e-19 ).coverage == 1., "Level bed lost the waterline" );
	bag.knots[c.first].v = 1.e-17f;
	rejected( [&] { (void)c.surface( bag, 1.e-20 ); } );
	printf( "Near-dry signed terraces %u, unbracketed curve rejected\n", checks );
}
void lift() {
	Profile::Store bag;
	std::vector<double> z;
	Cut flat;
	flat.insert( { 0, 0, -2.01 }, { 1, 0, -2.01 }, { 0, 1, -2.01 } );
	auto floor = flat.compile( bag, .5, z );
	Grid g( 1 );
	square( g, 0, 50, 0, 50, []( float x, float ) { return x / 50.f; } );
	auto ramp = g.part[0].bed.compile( bag, 2500., z );
	for ( int i = 1; i <= 20; ++i ) {
		double h = .0005 * i;
		// A linear grade V=h^2/(2 rise) below the crest.
		double v = 50 * h * h;
		for ( int k = 1; k <= 20; ++k ) {
			const double r = k * v / 20.;
			const double l = std::sqrt( std::max( 0., ( v - r ) / 50. ) );
			double expected = ( 50. / 3. ) * ( h * h * h - l * l * l ) - ( h - l ) * ( v - r );
			need( std::abs( floor.liftMomentM2( bag, v, std::min( v, r ) ) - .5 * r * r ) < 1.e-15,
				  "Rectangular column work" );
			auto actual = ramp.liftMomentM2( bag, v, std::min( v, r ) );
			need( std::abs( actual - expected ) < 2.e-12, "Sloping column work" );
			need( actual + 2.e-12 >= .5 * r * r, "Free work from partial inundation" );
		}
	}
	rejected( [&] { floor.liftMomentM2( bag, .0004, .001 ); } );
	rejected( [&] { floor.liftMomentM2( bag, .0004, -.001 ); } );
	printf( "800 lifts over a terrace and a linear grade verified\n" );
}
} // namespace
int main() {
	mixedLimits();
	lift();
	horizontal();
	analytic();
	ledge();
	convergence();
}
