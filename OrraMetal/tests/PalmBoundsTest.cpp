#include "Game/Enemies/ApplauseHunt.hpp"
#include "Game/Enemies/ApplauseSurface.hpp"
#include "Game/Characters/Garments/PalmBounds.hpp"
#include <cstdio>

using namespace orra;
using namespace orra::applause;
namespace {
using Palm = ContactSkin::Palm;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
void contains( const combat::ContactWindow& box, V3 p ) {
	require( simd_all( ( p >= box.low ) & ( p <= box.high ) ), "Excluded posed material" );
}

// All three vertices occupy the same bind point. The intermediate joint
// weight travels outside both end-weight boxes by much more than rounding.
void curvature() {
	combat::StrikingSkin skin;
	for ( float weight : { .05f, .25f, .45f } ) {
		Vertex v{};
		v.p = V4{ 50, 0, 0, 39 };
		v.uv = V4{ weight, 200, 0, 1 };
		v.n = V4{ 1, 0, 0, .6f };
		skin.points.push_back( v );
	}
	skin.faces.push_back( { { 0, 1, 2 }, 0 } );
	Palm p{ matrix_identity_float4x4, articulate( Aim{} ), {} };
	const auto end = simd_quaternion( 2.9f, Z );
	p.pose.link[0] = { end.vector, {}, {} };
	const V4 rest{ 0, 0, 0, 1 };
	const auto middle = simd_normalize( rest + .25f * ( end.vector - rest ) );
	p.frame = simd_matrix4x4( simd_conjugate( simd_quaternion( middle ) ) );
	const auto a = p.at( skin.points[0], 0 ), b = p.at( skin.points[1], 0 ), c = p.at( skin.points[2], 0 );
	require( b.x > std::max( a.x, c.x ) + 2.f, "Lost the arc witness" );
	PalmBounds bounds;
	bounds.fit( skin, 1 );
	const auto box = bounds.bounds( 0, 0, p, p );
	for ( auto q : { a, b, c } )
		contains( box.from, q );
}

void checkSkin( const combat::StrikingSkin& skin, int n, const Palm& a, const Palm& b ) {
	PalmBounds bounds;
	std::vector<combat::VertexMotion> exact;
	exact.reserve( skin.points.size() );
	for ( const auto& v : skin.points )
		exact.push_back( { a.at( v, n ), b.at( v, n ) } );
	uint32_t first = 0;
	for ( uint32_t patch = 0; first < skin.faces.size(); ++patch ) {
		const auto count = std::min( uint32_t( skin.faces.size() - first ), 257u + patch % 3 * 319u );
		require( bounds.append( skin, first, count ) == patch, "Lost palm patch order" );
		const auto query = bounds.bounds( patch, n, a, b );
		const combat::ContactWindow mid{ lerp( query.from.low, query.to.low, .5f ),
										 lerp( query.from.high, query.to.high, .5f ) };
		for ( uint32_t i = first; i < first + count; ++i ) {
			V3 centre{};
			for ( auto v : skin.faces[i].v ) {
				const auto& path = exact.at( v );
				contains( query.from, path.from );
				contains( query.to, path.to );
				centre += lerp( path.from, path.to, .5f );
			}
			contains( mid, centre / 3.f );
		}
		first += count;
	}
	require( bounds.size() > 1, "No loaded palm patches" );
}
} // namespace

int main() {
	curvature();
	Mesh mesh;
	appendSurface( mesh, handSource, true );
	ContactSkin skin;
	skin.indexFaces( mesh, 0, uint32_t( mesh.indices.size() ) );
	Aim closed{}, mixed{};
	closed.sheet.fill( 255 );
	for ( int i = 0; i < 10; ++i ) {
		closed.activation[i] = V4{ 1, 1, 1, 0 };
		mixed.activation[i] = V4{ .61f, .04f, .95f, 1.f };
	}
	for ( unsigned i = 0; i < mixed.sheet.size(); ++i )
		mixed.sheet[i] = uint8_t( 73u * i );
	closed.motion.wrist = { 127, -128, -128, 127 };
	mixed.motion.wrist = { -128, 127, 127, -128 };
	for ( int n : { 0, 1 } ) {
		Palm a{ matrix_identity_float4x4, articulate( Aim{} ), {} };
		Palm b{ flight( n, .312f, false, closed ), articulate( closed ), {} };
		Palm c{ flight( n, .579f, true, mixed ), articulate( mixed ), {} };
		b.load.strain[n] = 1.f;
		c.load.pressure[n] = 1.f;
		checkSkin( ( *skin.surface )[n], n, a, b );
		checkSkin( ( *skin.surface )[n], n, b, c );
		std::printf( "Palm %d enclosed %zu indexed faces at rest, full curl and loaded extension\n", n,
					 ( *skin.surface )[n].faces.size() );
	}
}
