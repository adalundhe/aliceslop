#include "Game/City/RootFill.hpp"
#include "Game/Characters/Garments/FibreDensity.hpp"
#include <cassert>
#include <cstring>

namespace {
using namespace orra;
// A short parted fibre swatch, independently curved along each axis.
// This fixture uses its own material, split, lengths and primary guides.
struct Swatch {
	static constexpr float probeLength = .6f, minimumDeparture = .26f, edgeVariance = .035f;
	static constexpr V3 origin{}, along{ 1, 0, 0 }, across{ 0, 1, 0 }, normal{ 0, 0, 1 };
	static constexpr float first = -1.6f, last = 1.6f, spread = .19f, targetPitch = .044f, bound = 2.f;
	static constexpr unsigned minimum = 1, minimumBundle = 2, seed = 713, steps = 8;
	static constexpr float shortest = .84f, longest = 1.44f, down = .53f, tilt = .085f, lift = .08f;
	static bool skin( const Vertex& v ) { return v.p.w == 3.f; }
	static bool near( const Knot& k ) { return std::abs( k.p.y ) < .4f; }
	static bool possible( const Knot& k ) { return k.d.w == 3.f; }
	static V2 line( float u ) { return V2{ .05f * std::sin( u ), .07f }; }
};
Mesh support() {
	Mesh result;
	for ( int j = -4; j <= 4; ++j )
		for ( int i = -4; i <= 4; ++i ) {
			const float x = i * .6f, y = j * .6f;
			Vertex v{};
			v.p = { x, y, 1.f - .02f * x * x - .03f * y * y, 3.f };
			result.vertices.push_back( v );
			const auto a = uint32_t( result.vertices.size() - 1 );
			if ( i > -4 && j > -4 )
				result.indices.insert( result.indices.end(), { a - 10, a - 9, a, a - 10, a, a - 1 } );
		}
	return result;
}
Groom swatch( bool dense = false ) {
	Groom g;
	auto add = [&]( float x, float sign ) {
		for ( int i = 0; i < 9; ++i ) {
			const float t = i / 8.f;
			const V3 p{ x + .06f * t, sign * ( .12f + 1.7f * t ), 1.f - .02f * x * x };
			g.knots.push_back(
				{ simd_make_float4( p, .004f ), { 0, sign, 0, t }, { .028f, .018f, .008f, 3.f } } );
			g.links.push_back( 0 );
		}
	};
	for ( float sign : { 1.f, -1.f } ) {
		if ( dense )
			for ( int i = -9; i <= 9; ++i )
				add( .15f * i, sign );
		else
			for ( float a : { -1.32f, -1.30f, -.05f, 0.f, 1.28f, 1.30f } )
				add( a, sign );
	}
	// A stationary root with driven downstream sites must retain its links.
	const auto unrelated = g.knots.size();
	add( -.6f, 1 );
	for ( unsigned i = 1; i < 9; ++i )
		g.links[unrelated + i] = guideKey( 10 + i );
	return g;
}
bool preserved( const Groom& now, const Groom& prior ) {
	return now.knots.size() >= prior.knots.size() && now.links.size() >= prior.links.size() &&
		   !std::memcmp( now.knots.data(), prior.knots.data(), sizeof( Knot ) * prior.knots.size() ) &&
		   std::equal( prior.links.begin(), prior.links.end(), now.links.begin() );
}
void curved() {
	const auto mesh = support();
	const auto original = swatch();
	auto a = original, b = a;
	const RootFill<Swatch> fit( mesh );
	auto binding = fit.append( a );
	fit.append( b );
	assert( preserved( a, original ) && preserved( a, b ) && a.knots.size() == b.knots.size() &&
			a.links == b.links );
	assert( !binding.roots.empty() && a.knots.size() == a.links.size() );
	for ( const auto& side : binding.side ) {
		assert( side.bundles == 3 && side.donors == 6 && side.added > 0 );
		assert( side.priorGap > 1.f && side.gap < .075f && side.wideGap < .22f );
	}
	double area[17]{};
	for ( const auto& r : binding.roots ) {
		const auto* strand = &a.knots.at( r.first );
		V3 anchor{};
		for ( int j = 0; j < 3; ++j )
			anchor += r.barycentric[j] * mesh.vertices.at( mesh.indices.at( 3 * r.triangle + j ) ).p.xyz;
		assert( simd_distance( anchor, strand[0].p.xyz ) < .0001f && strand[0].t.w == 0.f );
		assert( strand[Swatch::steps].t.w == 1.f && strand[Swatch::steps].p.w == 0.f );
		assert( simd_all( strand[0].d.xyz == a.knots.at( r.donor[0] ).d.xyz ) );
		for ( unsigned j = 1; j <= Swatch::steps; ++j ) {
			const auto& p = strand[j - 1];
			const auto& q = strand[j];
			const auto delta = q.p.xyz - p.p.xyz;
			assert( !a.links[r.first + j] && q.t.w > p.t.w && q.d.w == p.d.w );
			assert( simd_dot( q.t.xyz, simd_normalize( delta ) ) > .98f );
			assert( fit.clearance( p.p.xyz + .5f * delta ) > 0.f );
			for ( int k = 0; k < 17; k++ )
				area[k] += double( simd_length( delta ) ) * ( p.p.w + q.p.w ) *
						   FibreDensity( float( k ) / 16.f ).width[unsigned( q.d.w )];
		}
	}
	for ( auto total : area )
		assert( total > 0 && std::abs( total / area[0] - 1. ) < .00001 );
}
struct Bound : Swatch {
	static constexpr RootSpacing spacing{ .67f, .4f, .044f };
	static constexpr RootReach reach{ .57f, .93f, 1.29f, .082f };
	static constexpr float interleave = .023f;
	static bool anchor( const Knot& k ) { return possible( k ); }
};
void anchored() {
	auto original = swatch();
	for ( unsigned i = 0; i < original.knots.size(); i++ ) {
		auto& k = original.knots[i];
		k.p.z += .084f + .111f * std::sin( k.t.w * 3.14159265f );
	}
	auto g = original;
	auto mesh = support();
	auto result = RootFill<Bound>( mesh ).append( g );
	assert( result.bases.size() == 13 && g.paths.size() == 13 + result.roots.size() );
	float spread = 0;
	for ( unsigned i = 0; i < result.bases.size(); ++i ) {
		const auto& b = result.bases[i];
		assert( g.paths[i].fixed == b.joint - b.first && b.first < b.joint );
		V3 p{};
		for ( unsigned j = 0; j < 3; ++j )
			p += b.barycentric[j] * mesh.vertices[mesh.indices[3 * b.triangle + j]].p.xyz;
		assert( simd_distance( p, g.knots[b.first].p.xyz ) < 1.e-5f );
		assert( simd_all( g.knots[b.joint].p == original.knots[9 * i].p ) );
		for ( unsigned j = b.first; j < b.joint; ++j ) {
			assert( !g.links[j] && g.knots[j].t.w < g.knots[j + 1].t.w );
			assert( g.knots[j].p.w < g.knots[j + 1].p.w );
		}
		for ( unsigned j = 0; j < 9; ++j ) {
			const auto now = b.joint + j, before = 9 * i + j;
			const auto& a = g.knots[now];
			const auto& o = original.knots[before];
			assert( simd_all( a.d == o.d ) && a.p.w == o.p.w && g.links[now] == original.links[before] );
			if ( j ) {
				const auto moved = simd_distance( a.p.xyz, g.knots[now - 1].p.xyz );
				const auto initial = simd_distance( o.p.xyz, original.knots[before - 1].p.xyz );
				assert( std::abs( moved - initial ) < .00001f );
			}
			const float d = simd_distance( a.p.xyz, o.p.xyz );
			if ( j >= 7 || i == 12 )
				assert( d == 0.f );
			spread = std::max( spread, d );
		}
	}
	assert( spread > .002f );
	for ( const auto& q : result.roots )
		for ( auto source : q.donor ) {
			bool bound = false;
			for ( const auto& b : result.bases )
				bound |= b.joint == source;
			assert( bound );
		}
}
void taut() {
	std::array<Knot, 6> fibre{};
	for ( unsigned i = 0; i < 6; ++i )
		fibre[i].p = { float( i ), 0.f, 0.f, .003f };
	const auto prior = fibre;
	FibreSpacing solver;
	solver.open( fibre, { 0, .45f, 0 }, 1.2f );
	assert( !std::memcmp( fibre.data(), prior.data(), sizeof( fibre ) ) );
	fibre[2].p = fibre[1].p;
	try {
		solver.open( fibre, { 0, .5f, 0 }, 1.f );
		assert( false );
	} catch ( const std::runtime_error& ) {
	}
}

void controls() {
	const auto mesh = support();
	const auto dense = swatch( true );
	auto g = dense;
	auto roots = RootFill<Swatch>( mesh ).append( g );
	assert( roots.roots.empty() && g.knots.size() == dense.knots.size() && preserved( g, dense ) );
	auto reject = []( Groom g, const Mesh& m ) {
		auto intact = g;
		bool failed = false;
		try {
			RootFill<Swatch>( m ).append( g );
		} catch ( const std::runtime_error& ) {
			failed = true;
		}
		assert( failed && g.knots.size() == intact.knots.size() && preserved( g, intact ) );
	};
	auto damaged = swatch();
	damaged.links.pop_back();
	reject( damaged, mesh );
	auto missing = mesh;
	for ( auto& v : missing.vertices )
		v.p.w = 4.f;
	reject( swatch(), missing );
}
} // namespace
int main() {
	curved();
	anchored();
	taut();
	controls();
}
