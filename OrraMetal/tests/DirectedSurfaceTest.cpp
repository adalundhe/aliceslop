#include "Game/Combat/DirectedSurface.hpp"
#include <cmath>
#include <stdexcept>

using namespace orra;
using namespace orra::impact;
namespace {
using namespace orra::combat;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
constexpr V3 y{ 0, 1, 0 }, z{ 0, 0, .5f }, x{ 1, 0, 0 };
const V3 p = startCm + .25f * ( endCm - startCm );
struct Chart : DirectedSpan {
	void add( V3 a, V3 b, V3 c, uint32_t id ) {
		const auto i = uint32_t( size() );
		points.insert( points.end(), { a, b, c } );
		faces.push_back( { { i, i + 1, i + 2 }, id, 0 } );
	}
	void sheet( V3 shift ) {
		const auto i = uint32_t( faces.size() ) * 3;
		const auto a = startCm + shift, b = endCm + shift;
		// Split vertex indices across a shared geometric edge.
		add( a - z, a + z, b - z, i );
		add( a + z, b + z, b - z, i + 3 );
	}
	void reject() {
		index.fit( faces, *this );
		try {
			(void)DirectedSpan::fit( *this );
		} catch ( const std::logic_error& ) {
			return;
		}
		throw std::logic_error( "Ambiguous or missing active span accepted" );
	}
};

applause::ContactSkin palms() {
	Mesh mesh;
	for ( int n = 0; n < 2; ++n ) {
		for ( auto q : { p, p + x + 4.f * y, p + z + 4.f * y } ) {
			Vertex v{};
			v.p = simd_make_float4( q, 39.f );
			v.n = simd_make_float4( -y, .4f );
			v.uv = { 1, 200.f + 5 * n, 0, 1.f + n };
			mesh.indices.push_back( uint32_t( mesh.vertices.size() ) );
			mesh.vertices.push_back( v );
		}
	}
	applause::ContactSkin skin;
	skin.indexFaces( mesh, 0, uint32_t( mesh.indices.size() ) );
	return skin;
}
// World transforms stay fixed on both opponents. Only their articulated
// corrections and the carried endpoint change.
DirectedPose pose( float first, float second, float held ) {
	DirectedPose f{};
	f.carried = matrix_identity_float4x4;
	f.carried.columns[3].y = 550000.f + held;
	for ( int n = 0; n < 2; ++n ) {
		f.world[n] = matrix_identity_float4x4;
		f.world[n].columns[3].y = 550000.f;
		f.fingers.link[n * 15] = { { 0, 0, 0, 1 }, { 0, n ? second : first, 0, 0 }, {} };
	}
	return f;
}
void crossing() {
	Chart chart;
	// A trim face on the same chart crosses earlier. A separate piece
	// shares one exact point with the span. Neither is active.
	chart.add( p + 2.f * y - x - z, p + 2.f * y + x - z, p + 2.f * y + z, 0 );
	chart.add( startCm - z, p + 1.5f * y - x - z, p + 1.5f * y + x + z, 3 );
	chart.sheet( {} );
	chart.index.fit( chart.faces, chart );
	const auto active = DirectedSpan::fit( chart );
	require( active->size() == 4 && active->faces.size() == 2, "Incorrect active face component" );
	const auto skin = palms();
	SurfaceSweep sweep;
	SurfaceSweep::Room room;
	for ( const auto& s : *skin.surface )
		room.include( s );
	sweep.bind( room, chart );
	const auto earlier = pose( 6, 4, -2 ), before = pose( 3, 2, 0 );
	auto now = pose( 0, -1, 1 );
	now.fingers.disabled = 1u << 8;
	const auto query = [&]( uint32_t detached, float since = 0.f, float through = 1.f ) {
		return directedSurface( sweep, *active, skin, before, now, &earlier, detached, since, through );
	};
	const auto w = query( 0 );
	// Preserve a sub-centimetre crossing when the two rigid roots live
	// far from zero, before adding either root to its local chart.
	for ( float side : { -1.f, 1.f } ) {
		auto translated = [&]( DirectedPose p ) {
			p.palmRoot = p.heldRoot = side * V3{ 786432.f, -786432.f, 0.f };
			return p;
		};
		auto a = pose( .03125f, .015625f, 0.f );
		auto b = pose( -.03125f, -.015625f, 0.f );
		const auto here = directedSurface( sweep, *active, skin, a, b, nullptr, 0 );
		const auto there =
			directedSurface( sweep, *active, skin, translated( a ), translated( b ), nullptr, 0 );
		require( here.arrived() && there.arrived() && here.side == there.side &&
					 there.pair.hit.fraction == here.pair.hit.fraction &&
					 simd_all( here.contactFromPalmRoot == there.contactFromPalmRoot ) &&
					 simd_all( here.material.relative.from == there.material.relative.from ) &&
					 simd_all( here.material.relative.to == there.material.relative.to ),
				 "Rounded remote surface before origin subtraction" );
	}
	const auto& hit = w.pair.hit;
	require( w.arrived() && w.side == 1 && w.site.part == 8 && std::abs( hit.fraction - .5f ) < 1.e-5f,
			 "Earlier disabled but present palm lost" );
	require( w.pair.sourceCorner == 3 && w.pair.targetCorner == 6 &&
				 chart.faces.at( w.pair.receiving ).first == 6,
			 "Lost original topology" );
	require( simd_distance( w.material.bindCm, p ) < .0001f && simd_distance( w.site.bindCm, p ) < .0001f &&
				 hit.target.x > .2f && hit.target.y > .4f && hit.target.z > .2f,
			 "Snapped interior contact to a station" );
	require( w.track.continuous && simd_distance( w.material.earlier, 6.f * y ) < .0001f &&
				 simd_distance( w.material.relative.from, 2.f * y ) < .0001f &&
				 simd_distance( w.material.relative.to, -2.f * y ) < .0001f &&
				 simd_dot( w.material.inward, -y ) > .99f,
			 "Lost relative deformation or target history" );
	require( simd_distance( simd_mul( w.worldToBind, x ), x ) < .001f, "Broken material frame" );
	const auto other = query( 1u << 8 );
	require( other.side == 0 && std::abs( other.pair.hit.fraction - .75f ) < 1.e-5f,
			 "Detached palm stole first entry" );
	require( !query( 0, 0, .49f ).arrived() && query( 0, .55f ).side == 0, "Ignored local contact interval" );
	require( !query( ( 1u << 1 ) | ( 1u << 8 ) ).arrived(), "Detached geometry retained a receipt" );
	const auto miss = pose( .05f, .05f, 0 );
	require( !directedSurface( sweep, *active, skin, before, miss, nullptr, 0 ).arrived(), "Padded near miss" );
	const auto tie = directedSurface( sweep, *active, skin, pose( 2, 2, 0 ), pose( 0, 0, 1 ), nullptr, 0 );
	require( tie.side == 0 && !tie.track.continuous && simd_all( tie.material.earlier == V3{} ),
			 "Unstable tie or invented third sample" );
}
} // namespace
int main() {
	crossing();
	Chart empty;
	empty.add( startCm, startCm + x, startCm + z, 0 );
	empty.reject();
	Chart ambiguous;
	ambiguous.sheet( {} );
	ambiguous.sheet( .25f * y );
	ambiguous.reject();
}
