#pragma once
#include "Game/Characters/Nell/NellFacing.hpp"
#include "tests/TouchGeometry.hpp"

namespace orra::facingTest {
// Deliberately independent of the drop coordinates and allowance profile.
// Check both edge directions. Touching a boundary is not a proper piercing.
struct Triangle {
	V3 p[3];
	V3 lo, hi;
	Triangle( V3 a, V3 b, V3 c )
		: p{ a, b, c }, lo( simd_min( a, simd_min( b, c ) ) ), hi( simd_max( a, simd_max( b, c ) ) ) {}
	bool overlaps( V3 a, V3 b ) const { return simd_all( hi >= a ) && simd_all( lo <= b ); }

	void nearest( const Triangle& other, touchTest::Hit& hit ) const {
		touchTest::Face f{ other.p[0], other.p[1], other.p[2], 0, false };
		for ( unsigned i = 0; i < 3 && !hit.piercing; ++i )
			f.nearest( p[i], p[( i + 1 ) % 3], 0, hit );
	}
	bool cuts( const Triangle& other ) const {
		V3 u = other.p[1] - other.p[0], v = other.p[2] - other.p[0];
		for ( unsigned k = 0; k < 3; ++k ) {
			V3 s = p[k] - other.p[0], e = p[( k + 1 ) % 3] - p[k];
			V3 a = simd_cross( e, v ), b = simd_cross( s, u );
			float scale = simd_dot( a, u );
			if ( std::abs( scale ) < 1.e-10f )
				continue;
			float t = simd_dot( b, v ) / scale, x = simd_dot( a, s ) / scale, y = simd_dot( b, e ) / scale;
			if ( t > 0.f && t < 1.f && x > 0.f && y > 0.f && x + y < 1.f )
				return true;
		}
		return false;
	}
};
template <typename Point>
unsigned crossings( const Mesh& mesh, size_t first, const Point& point, size_t foundation = SIZE_MAX,
					bool outer = false, float* clearanceMm = nullptr ) {
	using namespace nellFacing;
	if ( first > mesh.indices.size() || mesh.indices.size() - first < ( rows + returns ) * stride )
		throw std::invalid_argument( "Missing pleat indices in final mesh" );
	const bool base = foundation != SIZE_MAX;
	if ( outer && !base )
		throw std::invalid_argument( "Missing backing behind outside" );
	if ( base && ( foundation > mesh.indices.size() || mesh.indices.size() - foundation < woolCorners ) )
		throw std::invalid_argument( "Missing wool indices in final mesh" );
	const auto width = base ? woolColumns : sectors, height = base ? woolRows : rows;
	const auto origin = base ? foundation : first;
	auto triangle = [&]( size_t i ) {
		return Triangle( point( mesh.indices[i] ), point( mesh.indices[i + 1] ), point( mesh.indices[i + 2] ) );
	};
	// All triangles, including the alternate diagonal. Each column is
	// a broad phase box. Do not rely on a bound for angular displacement.
	std::vector<Triangle> outside;
	outside.reserve( height * width * 2 );
	struct Box {
		V3 lo, hi;
	};
	std::vector<Box> spans( width );
	for ( unsigned i = 0; i < width; ++i ) {
		auto& span = spans[i];
		for ( unsigned j = 0; j < height; ++j )
			for ( auto side : { 0u, 3u } ) {
				const auto& t = outside.emplace_back( triangle( origin + j * width * 6 + 6 * i + side ) );
				if ( !j && !side )
					span = { t.lo, t.hi };
				span.lo = simd_min( span.lo, t.lo );
				span.hi = simd_max( span.hi, t.hi );
			}
	}
	unsigned count = 0;
	// The sewn edge coincides with the face. Include it only against the distinct wool shell.
	const size_t begin = outer ? 0 : rows * stride;
	const size_t end = ( outer ? rows : rows + returns - ( base ? 0 : 1 ) ) * stride;
	touchTest::Hit nearest;
	// One millimetre is an upper reporting cap, not a lower bound or a target.
	nearest.squared = clearanceMm ? .01f : 0.f;
	float margin = clearanceMm ? .1f : 0.f;
	for ( size_t k = begin; k < end; k += 3 ) {
		auto lining = triangle( first + k );
		for ( unsigned i = 0; i < width; ++i ) {
			if ( !lining.overlaps( spans[i].lo - margin, spans[i].hi + margin ) )
				continue;
			for ( unsigned r = 0; r < height * 2; ++r ) {
				const auto& shell = outside[2 * height * i + r];

				if ( !lining.overlaps( shell.lo - margin, shell.hi + margin ) )
					continue;
				if ( lining.overlaps( shell.lo, shell.hi ) &&
					 ( lining.cuts( shell ) || shell.cuts( lining ) ) ) {
					++count;
					margin = 0;
				} else if ( margin > 0.f ) {
					lining.nearest( shell, nearest );
					shell.nearest( lining, nearest );
					margin = std::sqrt( nearest.squared );
				}
			}
		}
	}
	if ( clearanceMm )
		*clearanceMm = 10.f * margin;
	return count;
}

// An independent 16-gore pattern. Exercise the angular seam, a clear
// return and a bad source. The same generic fit must accept a different cut.
inline void pattern() {
	using namespace tailoring;
	const float rows[] = { 1.f, .75f, .5f, .25f, 0.f };
	auto profile = resources::FacingAllowance::Pleat.data;
	profile.freeStation = .35f;
	profile.sewnStation = .7f;
	profile.foldEase = 1.05f;
	profile.spread = 2;
	profile.triggerMm = .5f;
	profile.underMm = 1.f;
	profile.blendMm = 1.3f;
	const FacingPattern pattern{ .25f, .75f, rows, profile };
	Mesh support;
	for ( auto p : { V3{ 4.6f, -3.f, 0 }, V3{ 4.6f, 3.f, 0 }, V3{ 4.6f, 0, 10.f } } ) {
		support.indices.push_back( unsigned( support.vertices.size() ) );
		support.vertices.push_back( { simd_make_float4( p, 2 ), {}, {}, {} } );
	}
	const FacingBacking pressed( support, support.indices );
	if ( std::abs( pressed.clearance( V3{ 4.5f, 0, 3 }, V3{ 4.5f, 0, 7 }, V3{ -.5f, 0, 0 }, V3{ -.5f, 0, 0 } ) +
				   .1f ) > .0001f )
		throw std::logic_error( "Missed a backing piercing" );
	for ( auto& v : support.vertices )
		v.p.x = 0.f;
	const FacingBacking backing( support, support.indices );
	std::array<FacingColumn, 16> columns{};
	float fold = 0.f;
	auto point = [&]( unsigned i, unsigned j ) {
		auto a = float( i ) * .3926990817f;
		float radius = 5.f - ( i == 0 && j == 2 ? fold : 0.f );
		return V3{ radius * std::cos( a ), radius * std::sin( a ), rows[j] * 10.f };
	};
	for ( unsigned i = 0; i < columns.size(); ++i )
		for ( unsigned j = 0; j < 3; ++j ) {
			V3 p = point( i, j == 0 ? 3 : 2 - j );
			columns[i].inside[j] = V3{ p.x * .9f, p.y * .9f, p.z };
		}
	if ( conformFacing( columns, pattern, point, backing ) )
		throw std::logic_error( "Moved an unaffected facing" );
	fold = .7f;
	if ( !conformFacing( columns, pattern, point, backing ) || !columns.front().changed ||
		 !columns.back().changed || columns[8].changed ||
		 !simd_equal( columns[8].inside[0], columns[8].fitted[0] ) )
		throw std::logic_error( "Missed facing seam or altered clear side" );
	columns[0].inside[0] = point( 0, 3 );
	try {
		conformFacing( columns, pattern, point, backing );
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Accepted a missing facing allowance" );
}
} // namespace orra::facingTest
