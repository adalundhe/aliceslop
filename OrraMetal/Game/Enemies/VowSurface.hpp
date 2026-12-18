#pragma once
#include "Game/Enemies/VowRig.hpp"
#include <span>

namespace orra::vow {
namespace workshop {
// Geometric leads, turned edges, relief and individual pieces of window
// share the same joint. The pigment is specified in linear RGB.
struct Pigment {
	V3 tint;
	int code;
	float rough;
};
constexpr Pigment iron{ { .054f, .047f, .05f }, 0, .44f }, lead{ { .112f, .117f, .113f }, 1, .53f },
	old{ { .184f, .108f, .066f }, 2, .394f }, gilt{ { .441f, .294f, .143f }, 3, .358f },
	steel{ { .22f, .204f, .18f }, 4, .291f }, voids{ { .0067f, .0046f, .0073f }, 5, .73f },
	ox{ { .327f, .021f, .011f }, 6, .202f }, wine{ { .102f, .014f, .018f }, 7, .239f },
	sea{ { .024f, .106f, .107f }, 8, .161f }, deep{ { .017f, .036f, .054f }, 9, .202f },
	honey{ { .42f, .202f, .051f }, 10, .174f }, opal{ { .306f, .398f, .369f }, 11, .163f },
	wick{ { .92f, .493f, .157f }, 12, .131f }, frost{ { .456f, .522f, .451f }, 13, .167f };
constexpr float tau = 6.28318530718f;
inline Pigment value( Pigment m, float k ) {
	m.tint *= k;
	return m;
}
struct Section {
	float z, x, y, bias = 0;
};
struct Forge {
	Mesh& mesh;
	unsigned link = 0;
	int bend = 0;
	float seed = 0;
	const Frame flat{ {}, simd_quaternion( 0.f, Z ) };
	void set( int id, int hinge = 0 ) {
		link = id;
		bend = hinge;
	}
	void change() { seed = fmodf( seed + .38196601125f, 1.f ); }
	uint32_t vertex( V3 p, V3 normal, Pigment m, float tone = 1.f ) {
		uint32_t i = uint32_t( mesh.vertices.size() );
		if ( link == OpenHand || ( link >= Thumb && link <= Little ) )
			p *= 1.27f;
		if ( link == LeadHand )
			p *= 1.16f;
		mesh.vertices.push_back( { simd_make_float4( p, m.code < 6 ? 52.f : 53.f ),
								   simd_make_float4( simd_normalize( normal ), m.rough ),
								   simd_make_float4( m.tint * tone, 0.f ),
								   V4{ float( m.code ), seed, float( bend ), float( link ) } } );
		return i;
	}
	void tri( uint32_t a, uint32_t b, uint32_t c ) { mesh.indices.insert( mesh.indices.end(), { a, b, c } ); }
	void quad( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) {
		tri( a, b, c );
		tri( c, d, a );
	}
	static V3 radial( float t ) { return { cosf( t ), sinf( t ), 0 }; }
	void shaft( Frame f, std::span<const Section> profile, Pigment m, int slices = 12, int flutes = 0,
				float depth = 0 ) {
		change();
		const auto n = profile.size();
		const auto base = uint32_t( mesh.vertices.size() );
		auto point = [&]( const Section& k, float a ) {
			const float crenel = 1.f + depth * cosf( a * flutes + k.z * .033f );
			return V3{ k.bias + crenel * k.x * cosf( a ), crenel * k.y * sinf( a ), k.z };
		};
		for ( size_t k = 0; k < n; k++ ) {
			auto& cut = profile[k];
			for ( int j = 0; j < slices; j++ ) {
				const float a = j * ( tau / slices );
				auto p = point( cut, a );
				const auto around = point( cut, a + .005f ) - point( cut, a - .005f );
				const auto up =
					point( profile[std::min( k + 1, n - 1 )], a ) - point( profile[k ? k - 1 : 0], a );
				const auto normal = simd_cross( around, up );
				vertex( f( p ), f.axis( normal ), m, .966f + .044f * sinf( 3 * a + seed * tau ) );
				if ( k ) {
					auto i = uint32_t( k ) * slices + base + j,
						 b = ( j == slices - 1 ? i - slices + 1 : i + 1 );
					quad( i - slices, b - slices, b, i );
				}
			}
		}
		for ( int end = 0; end < 2; end++ ) {
			auto cut = profile[end ? n - 1 : 0];
			auto normal = f.axis( end ? Z : -Z );
			auto axis = f( V3{ cut.bias, 0, cut.z } );
			auto center = vertex( axis, normal, m, .86f );
			for ( int j = 0; j < slices; j++ ) {
				uint32_t v = vertex( f( point( cut, j * ( tau / slices ) ) ), normal, m );
				uint32_t after = j + 1 == slices ? center + 1 : v + 1;
				if ( end )
					tri( center, v, after );
				else
					tri( center, after, v );
			}
		}
	}
	void form( std::initializer_list<Section> s, Pigment m, int rings = 16, int flutes = 0,
			   float depth = 0.f ) {
		shaft( flat, s, m, rings, flutes, depth );
	}
	void rod( V3 a, V3 b, float r, Pigment m, float end = 0, int n = 7 ) {
		float length = simd_distance( a, b );
		V3 forward = std::abs( b.x - a.x ) > .82f * length ? Y : X;
		const Section shape[] = { { 0, r, r }, { length, end > 0 ? end : r, end > 0 ? end : r } };
		shaft( along( a, b, forward ), shape, m, n );
	}
	void line( std::initializer_list<V3> nodes, float r, Pigment m, int n = 6 ) {
		for ( auto a = nodes.begin(); a + 1 != nodes.end(); ++a )
			rod( *a, *( a + 1 ), r, m, 0, n );
	}
	void bead( V3 p, V3 r, Pigment m, int n = 10 ) {
		const Section cuts[] = { { -r.z, .18f * r.x, .18f * r.y },
								 { -.63f * r.z, .79f * r.x, .79f * r.y },
								 { 0, r.x, r.y },
								 { .63f * r.z, .79f * r.x, .79f * r.y },
								 { r.z, .18f * r.x, .18f * r.y } };
		shaft( { p, flat.q }, cuts, m, n );
	}
	void stud( V3 p, float r, Pigment m ) { bead( p, V3{ r, r, r }, m, 7 ); }
	// Raised edge of a pane. Draw each side with its own face normal,
	// separate from the sloped fired lip. Convex polygons only.
	void pane( std::span<const V3> rim, float thick, Pigment m, float leadCm = 0, float lip = .086f ) {
		change();
		V3 middle{};
		int count = int( rim.size() );
		for ( auto v : rim )
			middle += v;
		middle /= float( count );
		V3 axis{};
		for ( int i = 0; i < count; i++ )
			axis += simd_cross( rim[i] - middle, rim[( i + 1 ) % count] - middle );
		axis = simd_normalize( axis );
		auto raised = [&]( V3 site, float edge, float z ) {
			return middle + ( site - middle ) * edge + axis * ( thick * z );
		};
		auto side = [&]( V3 a, V3 b, V3 c, V3 d, float gain ) {
			auto wall = simd_cross( b - a, d - a );
			auto start = vertex( a, wall, m, gain );
			vertex( b, wall, m, gain );
			vertex( c, wall, m, gain );
			vertex( d, wall, m, gain );
			quad( start, start + 1, start + 2, start + 3 );
		};
		for ( int j = 0; j < 2; j++ ) {
			float direction = j ? -1.f : 1.f;
			const auto normal = axis * direction;
			const auto centre = vertex( raised( middle, 1, direction * .61f ), normal, m, 1.14f );
			for ( int i = 0; i < count; i++ ) {
				auto a = rim[i];
				auto u = raised( a, 1 - lip, direction * .48f );
				auto first = vertex( u, normal + .09f * simd_normalize( u - middle ), m, .88f );
				auto next = i + 1 == count ? centre + 1 : first + 1;
				j ? tri( centre, next, first ) : tri( centre, first, next );
			}
			for ( int i = 0; i < count; i++ ) {
				auto a = rim[i], b = rim[( i + 1 ) % count];
				if ( j )
					std::swap( a, b );
				auto u = raised( a, 1 - lip, direction * .48f ), v = raised( b, 1 - lip, direction * .48f );
				auto p = raised( a, 1, direction * .29f ), q = raised( b, 1, direction * .29f );
				side( u, p, q, v, .73f );
				if ( !j )
					side( q, p, raised( a, 1, -.29f ), raised( b, 1, -.29f ), .6f );
			}
		}
		if ( leadCm > 0 )
			for ( int i = 0; i < count; i++ )
				rod( rim[i], rim[( i + 1 ) % count], leadCm, lead );
	}
	void cut( std::initializer_list<V3> rim, float thick, Pigment m, float leadCm = 0, float lip = .086f ) {
		pane( rim, thick, m, leadCm, lip );
	}
	void oval( V3 center, V3 a, V3 b, float width, Pigment m, int n = 24, int sides = 6, float begin = 0,
			   float end = tau ) {
		change();
		const auto plane = simd_normalize( simd_cross( a, b ) );
		for ( int i = 0; i <= n; i++ ) {
			float u = mix( begin, end, float( i ) / n );
			auto p = center + cosf( u ) * a + sinf( u ) * b;
			auto normal = simd_normalize( simd_cross( cosf( u ) * b - sinf( u ) * a, plane ) );
			for ( int j = 0; j < sides; j++ ) {
				float v = j * ( tau / sides );
				auto dir = normal * cosf( v ) + plane * sinf( v );
				auto vert = vertex( p + width * dir, dir, m ),
					 next = j + 1 < sides ? vert + 1 : vert + 1 - sides;
				if ( i )
					quad( vert - sides, vert, next, next - sides );
			}
		}
	}
	void strap( V3 a, V3 b, V3 c, float r, Pigment m, int n = 8, float end = 0.f ) {
		V3 start = a;
		for ( int j = 1; j <= n; j++ ) {
			float u = float( j ) / n;
			auto next = mix( mix( a, b, u ), mix( b, c, u ), u );
			rod( start, next, mix( r, end > 0 ? end : r, float( j - 1 ) / n ), m,
				 mix( r, end > 0 ? end : r, u ), 6 );
			start = next;
		}
	}

	void boss( V3 p, float r, int sides = 8 ) {
		oval( p, Y * ( r * .91f ), Z * ( r * .99f ), .129f * r, old, sides * 2 );
		bead( p, X * ( r * .51f ) + ( Y + Z ) * ( .88f * r ), iron, sides );
		for ( int k = 0; k < sides; k++ ) {
			float a = k * tau / sides;
			auto spoke = cosf( a ) * Y + sinf( a ) * Z;
			auto tangent = cosf( a ) * Z - sinf( a ) * Y;
			auto gem = p + .47f * r * X;
			cut( { gem + .12f * r * spoke, gem + r * ( .47f * spoke + .11f * tangent ),
				   gem + r * ( .83f * spoke - .22f * X ), gem + r * ( .48f * spoke - .14f * tangent ) },
				 r * .112f, k % 2 ? gilt : old );
		}
		stud( p + .55f * r * X, .208f * r, honey );
	}
	void ridge( float z, float a, float b, float width, Pigment m, float x = 0 ) {
		oval( x * X + z * Z, X * a, Y * b, width, m, 24 );
	}
	void shoulder() {
		set( Mantle );
		// Scalloped iron lames, a separate golden return and a jagged
		// window below the missing section. Higher on the carrying side.
		for ( int j = 0; j < 4; j++ ) {
			float h = 20.f - 8.f * j;
			float w = 15.f + j * 4.6f;
			float front = .34f * w;
			float width = 14.f + 3.1f * j;
			for ( int k = 0; k < 8; k++ ) {
				float a = tau * ( -.129f + .104f * k ), b = a + tau * .110f;
				auto site = [&]( float arc, float drop ) {
					return V3{ front + ( width + drop * 3.6f ) * cosf( arc ),
							   10.f + ( w + 3.4f * drop ) * sinf( arc ),
							   h - 10.f * drop - 2.3f * cosf( arc * 3.f ) };
				};
				auto A = site( a, 0 ), B = site( b, 0 ), C = site( b, 1 ), D = site( a, 1 );
				cut( { A, B, C, D }, 1.89f, k == 6 && j == 2 ? deep : value( iron, .98f + .09f * j ) );
				rod( C, D, .784f, j == 1 ? gilt : old );
				if ( ( k + j ) % 2 == 0 )
					stud( mix( C, D, .55f ) + Z * 1.1f, .93f, steel );
			}
		}
		bead( { 7, 6, 9 }, { 19, 17, 12 }, iron, 13 );
		for ( int i = 0; i < 5; i++ ) {
			float y = 3.f * i + 7.f;
			auto p = V3{ 21, y, 13.f - .84f * i };
			auto q = V3{ 33, y + 3.f, -10.f - .29f * i };
			strap( p, { 29, y, 2 }, q, 1.07f, i & 1 ? lead : old, 7, .49f );
		}
		cut( { { 28, 14, 8 }, { 29, 24, 5 }, { 34, 17, -13 }, { 32, 11, -4 } }, 1.51f, iron, .66f );
		cut( { { 29, 14, 7 }, { 31, 20, 3 }, { 32, 17, -1 } }, .95f, wine, .41f );
	}
	void casework() {
		set( Seat );
		form(
			{ { -18, 8, 10 }, { -13, 14, 18 }, { -2, 21, 25 }, { 16, 18, 21 }, { 29, 13, 14 }, { 35, 12, 14 } },
			iron, 24, 8, .088f );
		for ( int k = 0; k < 5; k++ ) {
			float h = 13.f + k * 4.4f, w = 16.f - k * .74f;
			ridge( h, w, w * 1.19f, 1.52f, k & 1 ? lead : old );
		}
		for ( int j = 0; j < 12; j++ ) {
			float a = tau * j / 12;
			auto edge = [&]( float u, float z, float radius ) {
				auto d = radial( a + u );
				return V3{ d.x * radius, d.y * 1.17f * radius, z };
			};
			V3 a0 = edge( -.27f, 10, 20 ), a1 = edge( .27f, 10, 20 );
			auto b0 = edge( -.26f, -11, 24 ), b1 = edge( .26f, -11, 24 );
			auto c = edge( 0, -14, 25 );
			cut( { a0, a1, b1, c, b0 }, 2.f, lead );
			line( { b0, c, b1 }, .85f, gilt );
			stud( edge( 0, 5.f, 21.7f ), 1.14f, old );
		}
		cut( { { 22, -8, 7 }, { 22, 9, 7 }, { 25, 7, -2 }, { 26, 1, -7 }, { 25, -7, -3 } }, 1.55f, iron,
			 1.07f );
		strap( { 24, -4, 5 }, { 28, 1, 3 }, { 26, 2, -4 }, 1.2f, old, 7, .41f );
		for ( float s : { -1.f, 1.f } )
			for ( int j = 0; j < ( s > 0 ? 4 : 2 ); j++ ) {
				float h = -3.f - 9.f * j;
				float width = ( 30.f + 3.5f * j ) * s;
				V3 a = { 11, width * .83f, h + 3 }, b = { -14, width * .95f, h + 6 };
				V3 c = { -16, width + 6 * s, h - 9 }, d = { 7, width + 4 * s, h - 15 };
				cut( { a, b, c, d }, 2.36f, j % 2 ? iron : lead );
				line( { c, d }, 1.26f, old );
				line( { a, b }, .72f, steel );
				stud( a, 1.74f, old );
			}
		set( Rib );
		// Double vertical meridian. The dark slots between the ribs are
		// actual openings, including the broken low rib on the left.
		for ( float s : { -1.f, 1.f } ) {
			strap( { -7, 7 * s, -4 }, { -22, 17 * s, 32 }, { -15, 19 * s, 67 }, 4.7f, iron, 8, 3.2f );
			strap( { 1, 12 * s, -5 }, { 1, 21 * s, 41 }, { 1, 12 * s, 70 }, 3.2f, old, 7 );
		}
		form( { { -5, 8, 11 },
				{ 4, 11, 16 },
				{ 20, 10, 11 },
				{ 49, 10, 13 },
				{ 56, 15, 20 },
				{ 64, 11, 15 },
				{ 78, 8, 10 } },
			  voids, 18, 6, .096f );
		for ( float s : { -1.f, 1.f } ) {
			for ( int j = 0; j < 6; j++ ) {
				float h = 9.f + 7.77f * j, radius = 16.f + 3.04f * j;
				if ( j == 1 && s < 0 )
					continue;
				V3 a = { -14, 7 * s, h }, b = { -11, radius * s, h + 3.7f }, c = { 9, radius * s, h + 4.f },
				   d = { 14, 14 * s, h - 2.7f };
				auto down = Z * ( 4.1f + .36f * j );
				cut( { a, b, b - down, a - down }, 1.74f, iron );
				cut( { b, c, c - down, b - down }, 1.65f, j & 1 ? lead : iron );
				cut( { c, d, d - down, c - down }, 1.54f, j == 3 ? deep : iron );
				line( { a, b, c, d }, .82f, j == 0 || j == 5 ? old : steel );
				stud( c, 1.21f, gilt );
			}
			const V3 up = V3{ 0, 34.f * s, 53.f };
			rod( -3.f * X + Z * 57.f, up, 10.6f, iron, 8.3f, 13 );
			bead( up, V3{ 11, 11, 11 }, lead, 12 );
			oval( up + Y * ( 8 * s ), X * 8.f, Z * 8.f, .93f, gilt, 15 );
			for ( int j = 0; j < 3; j++ ) {
				float w = 27.f - 5.f * j;
				float z = 44.f - 13.f * j;
				cut( { { 10, 2 * s, z + 19.f },
					   { 10, w * s, z + 14.f },
					   { 22, ( w - 4 ) * s, z },
					   { 15, 4 * s, z - 17.f } },
					 2.2f, j == 1 ? wine : iron, 1.14f );
				strap( { 13, w * s, z + 14.f }, { 25, w * s, z + 4 }, { 17, 6 * s, z - 17 }, 1.f,
					   j == 0 ? gilt : old, 7, .62f );
			}
			line( { { -14, 25 * s, 49 }, { -17, 19 * s, 62 }, { -8, 4 * s, 72.f } }, 1.65f, old );
			cut( { { -15, 25 * s, 46 }, { -13, 18 * s, 62 }, { -1, 2 * s, 62 }, { -11, 7 * s, 19 } }, 1.82f,
				 s < 0 ? deep : sea, 1.29f );
		}
		ridge( 63, 12, 15, 1.16f, old );
		ridge( 67, 12, 14, 1.36f, iron );
		ridge( 70, 12, 14, 1.09f, steel );
		for ( float s : { -1.f, 1.f } ) {
			V3 a = { 18, 5 * s, 56 }, b = { 9, 24 * s, 68 }, c = { -10, 15 * s, 67 }, d = { -19, 23 * s, 64 };
			cut( { a, b, c }, 1.24f, old, .79f );
			cut( { b, c, d }, 1.4f, iron, .82f );
		}
		set( Heart );
		// A hollow where the matching flower has been chiseled out.
		// Two irregular borders separate the surviving glass fragment
		// from a dark void inside the frame.
		const V3 point = { 8, -4, -27 };
		const V3 cusp = { 3, -2, 28 };
		for ( float side : { -1.f, 1.f } ) {
			V3 upper = { 6, 13 * side, 16 };
			V3 flank = { 9, side < 0 ? -18.f : 12.f, 5 };
			V3 lower = { 9, 9 * side, -16 };
			line( { cusp, upper, flank, lower, point }, 1.45f, iron );
			line( { cusp + X, upper + X, flank + X, lower + X, point + X }, .75f, old );
			strap( cusp, { 17, 21 * side, 3 }, point, 1.13f, gilt, 12, .36f );
			cut( { cusp, upper, { 4, -1, 13 } }, 2.23f, side < 0 ? deep : wine, .68f );
			cut( { lower, point, { 6, -3, -4 } }, 2.31f, side < 0 ? sea : wine, .66f );
			stud( flank + X * 1.29f, 1.59f, old );
		}
		cut( { { 5, -1, 23 }, { 8, -10, 6 }, { 7, -6, -13 }, { 9, -1, -4 } }, 2.26f, wine, .82f );
		cut( { { 8, -10, 6 }, { 9, -15, 5 }, { 9, -4, -17 } }, 1.91f, ox, .84f );
		cut( { { 8, 0, 15 }, { 8, 7, 3 }, { 9, 5, -9 } }, 2.11f, wine, .79f );
		strap( { 9, -13, 5 }, { 21, -2, -5 }, { 9, 7, 2 }, .81f, old, 8 );
		strap( { 8, -14, -4 }, { 19, -7, 7 }, { 9, 1, 3 }, .65f, steel, 8, .38f );
		line( { { 8, -8, 9 }, { 9, -7, 7 }, { 8, -9, 4 }, { 9, -3, -1 }, { 9, -4, -4 } }, .41f, iron );
		cut( { { 12, -7, 9 }, { 12, -6, 4 }, { 11, -2, 8 } }, .52f, honey );
		cut( { { 12, -4, 6 }, { 12, -1, 11 }, { 11, 1, 9 } }, .63f, opal );

		set( Pendant );
		for ( int k = 0; k < 5; k++ ) {
			auto p = -k * 3.038f * Z + ( k & 1 ? .7f : 0 ) * X;
			oval( p, ( k & 1 ? X : Y ) * 1.085f, Z * 1.89f, .317f, old, 11, 5 );
		}
		cut( { { 0, 0, -13 }, { 1.5f, 4, -20 }, { 1, 0, -29 }, { 1.5f, -4, -20 } }, 1.84f, honey, .42f );
		shoulder();
	}
	void masque() {
		set( Helm );
		// There is no head inside. The deep shell falls away over a
		// slit cut into the pitched, projecting lip of the upper plate.
		form( { { -4, 9, 10, -4 },
				{ 6, 14, 13, -3 },
				{ 18, 15, 15, -3 },
				{ 26, 17, 16, -3 },
				{ 34, 16, 15, -5 },
				{ 39, 13, 13, -5 },
				{ 43, 7, 8, -7 },
				{ 44, 3, 3, -7 } },
			  iron, 30 );
		form( { { 3, 9, 7, 7 }, { 9, 9, 12, 8 }, { 15, 9, 14, 8 }, { 21, 9, 13, 7 }, { 29, 9, 11, 5 } }, voids,
			  22 );
		for ( float s : { -1.f, 1.f } ) {
			const V3 h0 = { 20, 0, 27 }, h1 = { 15, 12 * s, 26 }, h2 = { 5, 16 * s, 25 },
					 h3 = { -14, 15 * s, 28 };
			const V3 k0 = { 9, 0, 38 }, k1 = { 5, 11 * s, 36 }, k2 = { -7, 15 * s, 35 },
					 k3 = { -18, 11 * s, 33 };
			const V3 upper = { 26, 0, 18 }, edge = { 22, 11 * s, 18.5f }, side = { 9, 17 * s, 20 };
			cut( { h0, h1, k1, k0 }, 2.36f, lead );
			cut( { h1, h2, k2, k1 }, 1.84f, iron );
			cut( { h2, h3, k3, k2 }, 1.88f, lead );
			cut( { k0, k1, { -6, 8 * s, 43 }, { -7, 0, 45 } }, 1.71f, iron );
			cut( { k1, k2, { -6, 8 * s, 43 } }, 2.01f, iron );
			cut( { k2, k3, { -12, 7 * s, 42 }, { -6, 8 * s, 43 } }, 1.4f, s > 0 ? iron : deep );
			line( { h0, h1, h2, h3 }, 1.25f, old );
			line( { k0, k1, k2, k3 }, .56f, steel );
			strap( h0, { 8, 7 * s, 43 }, { -11, 3 * s, 46 }, .93f, old, 10, .51f );
			// The bell of the brow separates from the scalp in layers.
			cut( { h0, h1, edge, upper }, 1.92f, iron );
			cut( { h1, h2, side, edge }, 1.93f, iron );
			cut( { h2, h3, { -15, 14 * s, 9 }, side }, 2.3f, s < 0 ? deep : iron );
			line( { h0, upper }, .66f, steel );
			line( { upper, edge, side }, 1.23f, old );
			line( { upper + X * .74f, edge + X * .74f, side + X * .74f }, .59f, gilt );
			line( { upper - Z * 1.46f, edge - Z * 1.43f, side - Z * 1.42f }, .48f, iron );
			strap( h0, { 14, 13 * s, 22 }, side, .49f, old, 7, .26f );
			for ( int j = 0; j < 5; j++ ) {
				float u = .088f + .175f * j;
				stud( mix( h2, h3, u ) + Y * s, .74f, j & 1 ? old : steel );
			}
			// The inner framing and six small rivets catch a moving
			// highlight before the dark rectangular visor is visible.
			strap( k0 + X, { 14, 11 * s, 35 }, h1 + X, .66f, old, 6, .31f );
			strap( h0 + X, { 24, 8 * s, 27 }, edge + X, .44f, gilt, 7, .24f );
			strap( h0 + X, { 21, 8 * s, 25 }, side + X, .46f, old, 7, .31f );
			for ( int j = 0; j < 3; j++ ) {
				float y = ( 3.1f + 3.2f * j ) * s;
				auto dot = V3{ 20.79f - 1.31f * j, y, 25.1f - .35f * j };
				stud( dot, .64f, steel );
			}
			cut( { { 11, 5 * s, 38 }, { 7, 11 * s, 37 }, { 13, 10 * s, 33 } }, .94f, deep, .49f );
			line( { { 10, 5 * s, 37 }, { 13, 6 * s, 34 }, { 14, 8 * s, 31 }, { 18, 6 * s, 28 } }, .41f, old );
			// A slanted lower plate. Its short edge is gone, with
			// two warm splinters of glass left just inside the opening.
			auto lip = V3{ 24, 0, 10 };
			auto corner = V3{ 21, 10 * s, s > 0 ? 12.9f : 9.4f };
			auto jaw = V3{ 12, 15 * s, 13 };
			auto base = V3{ 15, 7 * s, -4 };
			auto chin = V3{ 21, 0, -8 };
			cut( { lip, corner, base, chin }, 2.1f, iron );
			cut( { corner, jaw, { 6, 12 * s, 1 }, base }, 1.51f, lead );
			cut( { jaw, side, { -14, 15 * s, 11 }, { -9, 11 * s, 2 }, { 6, 12 * s, 1 } }, 1.48f, iron );
			line( { lip, corner, jaw }, .81f, steel );
			line( { chin, base, { 8, 13 * s, -1 }, { -11, 11 * s, 2 } }, .91f, old );
			strap( corner, { 18, 8 * s, 0 }, chin, .49f, old, 7, .26f );
			stud( jaw, .73f, steel );
			cut( { jaw, { 7, 17 * s, 16 }, { 8, 15 * s, 5 } }, 1.07f, deep, .56f );
			strap( lip + X * .73f, chin + V3{ 4, 0, 7 }, chin, .46f, steel, 8, .31f );
			if ( s > 0 ) {
				for ( int j = 0; j < 4; j++ ) {
					auto b = V3{ 23.f - .54f * j, 1.8f + 2.2f * j, 9.f + .67f * j };
					auto e = V3{ 21.f - .93f * j, 1.3f + 1.74f * j, -3.8f + .67f * j };
					rod( b, e, .81f, voids, .41f );
					rod( b + .51f * Y, e + .56f * Y, .34f, steel, .19f );
				}
			} else {
				cut( { corner, { 17, -12, 11 }, { 13, -10, 3 }, { 18, -9, -7 } }, .93f, deep, .63f );
				line( { { 22, -2, 7 }, { 25, -6, 6 }, { 22, -6, 3 }, { 23, -10, 1 }, { 18, -10, -3 } }, .55f,
					  voids );
			}
			auto axle = V3{ 4, 16.5f * s, 19 };
			rod( axle - Y * 1.5f * s, axle + Y * 2.25f * s, 4.85f, old, 4.47f, 14 );
			oval( axle + Y * 2.3f * s, Z * 3.64f, X * 3.64f, .71f, gilt, 17 );
			stud( axle + Y * 2.73f * s, 2.07f, iron );
			for ( int j = 0; j < 4; j++ ) {
				V3 near = V3{ -4, 14 * s, 14 - 3.5f * j };
				V3 far = V3{ -19 - 2.1f * j, 12 * s, 17 - 4.f * j };
				cut( { near, far, far - Z * 6.f - X * 1.88f, near - Z * 5.f }, 1.15f, j & 1 ? lead : iron );
				line( { near, far }, .83f, old );
			}
		}
		// Small restrained glints. The far half stays empty.
		cut( { { 22, -1, 13 }, { 22, -4, 16.9f }, { 21, -12, 17 }, { 21, -6, 12 } }, .94f, honey );
		cut( { { 23, -4, 11.8f }, { 23, -5, 17.3f }, { 22, -11, 16.3f }, { 23, -6, 13 } }, .75f, wick );
		rod( { 23.5f, -4.7f, 12 }, { 23.f, -6.74f, 16 }, .46f, iron );
		set( Crest );
		// Bent and broken to one side, without a plume.
		strap( { 19, 0, -8 }, { 7, 1, 21 }, { -33, 3, 16 }, 2.69f, lead, 14, 1.48f );
		strap( { 19, 0, -6 }, { 7, 1, 23 }, { -33, 3, 18 }, 1.07f, gilt, 14, .41f );
		cut( { { -6, 4, 7 }, { -19, 8, 30 }, { -29, 7, 33 }, { -26, 3, 14 } }, 1.85f, iron, .92f );
		cut( { { -6, 5, 8 }, { -24, 5, 18 }, { -51, 10, 21 }, { -26, 8, 5 } }, 1.32f, deep, 1.18f );
		cut( { { -14, 5, 9 }, { -21, 8, 18 }, { -38, 17, 17 } }, 1.37f, sea, .89f );
		cut( { { -4, 4, 12 }, { -11, 9, 26 }, { -19, 8, 30 } }, 1.44f, wine, .87f );
		cut( { { -18, 6, 12 }, { -31, 11, 14 }, { -44, 12, 7 }, { -26, 8, 1 } }, 1.63f, iron, .96f );
		line( { { -20, 6, 7 }, { -25, 8, 1 }, { -44, 12, 7 } }, 1.62f, old );
		strap( { -31, 8, 14 }, { -48, 16, 6 }, { -68, 12, 23 }, 1.49f, lead, 9, .49f );
		cut( { { -42, 11, 8 }, { -67, 12, 23 }, { -54, 12, 19 } }, 1.06f, deep, .56f );
		rod( { -2, -4, 4 }, { -14, -8, 27 }, 2.29f, old, .74f );
		cut( { { -1, -5, 5 }, { -7, -3, 17 }, { -16, -7, 18 } }, 1.32f, iron, .79f );
	}

	void window() {
		// A surviving sliver of memorial lancet, carried on one
		// shoulder. Part of the outer moulding is still attached to it.
		// Three fittings let the arch and the broken lower run separate
		// independently on loss of their own pieces.
		set( Rose );
		const V3 root = { 2, 0, 0 };
		const V3 offsets[] = { { 0, 0, 0 }, { 0, -33, 82 }, { 0, -57, 7 } };
		auto station = [&]( float w, float h, float offset = 0.f ) {
			// The curve is slight. It keeps near and far ribs apart
			// under raking illumination, including side views.
			float bow = 1.f + .095f * w - .0013f * w * w + .012f * h;
			return V3{ bow + offset, -w, h } - offsets[link == Thorn ? 1 : link == Stalk ? 2 : 0];
		};
		auto rail = [&]( V3 a, V3 b, V3 c, float r, float e, int n = 10 ) {
			strap( a, b, c, r, iron, n, e );
			strap( a + X * r * .84f, b + X * ( e + r ) * .42f, c + X * e * .84f, r * .31f, steel, n, e * .27f );
			strap( a + Y * r * .92f, b + Y * ( e + r ) * .46f, c + Y * e * .92f, r * .27f, old, n, e * .21f );
		};
		auto vane = [&]( float w, float h, float dw, float dh, float spread, Pigment m, float raised = 0.f ) {
			auto a = station( w, h, raised ), b = station( w + dw, h + dh, raised + 1 );
			auto cross = simd_normalize( simd_cross( b - a, X ) );
			auto c = mix( a, b, .37f ) + cross * spread + X * 1.3f;
			auto d = mix( a, b, .63f ) - cross * spread + X * 1.7f;
			cut( { a, c, b, d }, 1.79f, m, .81f );
			strap( a + X, c + X, b + X, .47f, old, 5, .18f );
		};
		rail( root, station( 29, 33 ), station( 28, 91 ), 6.f, 3.8f );
		rail( station( 6, -3 ), station( 36, -16 ), station( 111, 28 ), 3.9f, 3.2f );
		rail( station( 27, 24 ), station( 84, 24 ), station( 111, 83 ), 3.1f, 2.2f );
		rail( station( 12, -1 ), station( 27, 46 ), station( 22, 108 ), 3.15f, 1.37f );
		line( { station( 30, 9 ), station( 30, 82 ), station( 53, 110 ) }, 2.5f, lead );
		line( { station( 108, 23 ), station( 106, 79 ), station( 111, 111 ) }, 3.74f, iron );
		line( { station( 111, 7 ), station( 114, 84 ), station( 113, 112 ) }, 1.31f, steel );
		line( { station( 119, 49 ), station( 119, 115 ) }, 2.47f, old );
		for ( int col = 0; col < 4; col++ ) {
			float w = 30.f + 19 * col;
			for ( int j = 0; j < 4; j++ ) {
				if ( ( col == 3 && j < 2 ) || ( col == 1 && j == 3 ) || ( !col && j == 2 ) )
					continue;
				float h = 15.f + 21 * j;
				V3 a = station( w, h + 4 * sinf( 3.f * w + h ) );
				V3 b = station( w, h + 21 + 4 * sinf( 3.f * w + h + 21 ) );
				V3 c = station( w + 19, h + 21 + 4 * sinf( 3.f * ( w + 19 ) + h + 21 ) );
				V3 d = station( w + 19, h + 4 * sinf( 3.f * ( w + 19 ) + h ) );
				auto p = mix( mix( a, b, .4f ), mix( c, d, .54f ), .684f );
				auto tint = col == 3 || j == 0 ? wine : col == 0 ? deep : sea;
				if ( ( col + j ) % 3 != 2 ) {
					cut( { a, b, c, d }, 2.6f, value( tint, .69f + j * .077f ), .95f );
				} else {
					cut( { a, b, p }, 2.f, deep, 1.07f );
					cut( { b, c, p }, 1.7f, sea, .96f );
					cut( { a, p, d }, 1.97f, wine, .96f );
				}
			}
		}
		// A white iris leans out of the surviving panel. Tracery
		// crosses the seams of several panes as it does on the
		// painted side of a real multi-piece window.
		strap( station( 44, 13, 3 ), station( 82, 57, 3 ), station( 67, 76, 3 ), 1.17f, gilt, 13, .56f );
		vane( 59, 34, -22, 28, 5.8f, sea, 2.68f );
		vane( 65, 40, 30, 27, 5.17f, old, 2.67f );
		vane( 67, 70, -22, 26, 8.51f, opal, 3.6f );
		vane( 68, 70, 29, 18, 8.79f, frost, 3.8f );
		vane( 66, 73, 7, 36, 8.1f, opal, 4.3f );
		vane( 67, 72, -18, -10, 6.1f, honey, 4.3f );
		vane( 67, 72, 14, -12, 5.57f, honey, 4.6f );
		auto seed = station( 67, 72, 5.8f );
		oval( seed, Y * 4.6f, Z * 5.2f, .75f, old, 11 );
		stud( seed, 3.5f, ox );
		for ( float k : { 25.f, 61.f, 88.f } ) {
			auto a = station( 25, k - 3, -1 ), b = station( 119, k, -3 );
			rod( a, b, 1.63f, iron );
			for ( float u : { .04f, .23f, .62f, .95f } )
				stud( mix( a, b, u ) + 3.71f * X, 1.33f, steel );
		}
		set( Thorn );
		// The principal cusp and the broken stump at the short side.
		auto apex = station( 81, 204 );
		rail( station( 27, 80 ), station( 20, 132 ), apex, 4.55f, 2.44f, 19 );
		rail( station( 37, 90 ), station( 32, 146 ), apex - Z * 13.f, 2.3f, 1.12f, 16 );
		rail( station( 106, 78 ), station( 106, 159 ), apex, 4.29f, 2.72f, 15 );
		rail( station( 116, 76 ), station( 117, 147 ), station( 98, 169 ), 3.51f, 2.48f, 12 );
		// Pierce a long trefoil through the arch. The dark interior
		// and gaps on either side must remain open from the front.
		auto a = station( 69, 110 ), b = station( 49, 103 ), c = station( 94, 104 );
		auto d = station( 54, 134 ), e = station( 88, 134 ), f = station( 76, 176 );
		strap( a, station( 65, 95 ), b, 1.9f, old, 8 );
		strap( b, station( 28, 139 ), d, 1.82f, lead, 10 );
		strap( d, station( 53, 153 ), f, 1.82f, lead, 8 );
		strap( a, station( 86, 95 ), c, 1.88f, old, 7 );
		strap( c, station( 104, 134 ), e, 2.1f, lead, 8 );
		strap( e, station( 92, 151 ), f, 2.34f, lead, 7 );
		vane( 71, 117, 4, 46, 7.9f, ox );
		vane( 68, 117, -22, 7, 5.15f, wine );
		vane( 70, 117, 22, 7, 5.37f, wine );
		auto heart = station( 69, 118, 2 );
		stud( heart, 4.7f, old );
		stud( heart + X * 3.61f, 2.75f, honey );
		cut( { station( 106, 98 ), station( 116, 146 ), station( 115, 107 ) }, 2.47f, sea, 1.23f );
		cut( { station( 47, 149 ), station( 78, 190 ), station( 55, 151 ) }, 2.66f, wine, 1.43f );
		cut( { station( 82, 195 ), station( 100, 136 ), station( 81, 167 ) }, 2.84f, deep, 1.07f );
		auto finial = apex + V3{ 1, 5, 19 };
		rod( apex - Z * 6, finial, 4.36f, old, .39f, 8 );
		vane( 82, 192, 11, 18, 3.74f, lead );
		vane( 115, 128, 16, 29, 6.73f, iron );
		strap( station( 116, 93 ), station( 136, 115 ), station( 124, 143 ), 2.64f, old, 10, 1.12f );
		strap( station( 115, 91 ), station( 117, 123 ), station( 146, 125 ), 2.33f, iron, 10, .24f );
		for ( int j = 0; j < 5; j++ ) {
			float h = 98.f + 13.f * j;
			auto a = station( 25.f + .74f * j * j, h );
			auto b = a + V3{ .29f, 11.f, 14.f };
			cut( { a, a + Z * 9.f, b }, 2.49f, j % 2 == 0 ? iron : lead, .97f );
			stud( a + 3.7f * X, 1.68f, old );
		}
		set( Stalk );
		// Leave one long, almost bare return where the glass broke out.
		rail( station( 107, 44 ), station( 110, -31 ), station( 76, -117 ), 3.18f, 1.75f, 15 );
		rail( station( 114, 39 ), station( 117, -50 ), station( 91, -73 ), 2.89f, 1.84f );
		rail( station( 38, 15 ), station( 53, -44 ), station( 95, -70 ), 3.15f, 1.21f );
		vane( 103, 29, -26, -57, 11.7f, wine );
		vane( 81, 17, -17, -51, 8.3f, sea );
		vane( 64, 15, -18, -33, 7.9f, deep );
		cut( { station( 99, -7 ), station( 91, -55 ), station( 78, -39 ) }, 1.68f, wine, .97f );
		cut( { station( 91, -54 ), station( 79, -67 ), station( 78, -39 ) }, 1.66f, sea, .84f );
		cut( { station( 94, -63 ), station( 71, -106 ), station( 81, -64 ) }, 1.81f, wine, 1.f );
		line( { station( 74, 18 ), station( 65, -33 ), station( 62, -57 ) }, 1.37f, iron );
	}
	void limb( int id, float span, bool glass, bool leg, bool low ) {
		set( id );
		float radius = ( leg ? 13.f : 10.f ) * ( low ? .87f : 1.f );
		const auto cap = Z * span;
		bead( {}, { radius, radius * 1.15f, radius }, lead, 14 );
		for ( float s : { -1.f, 1.f } ) {
			const auto axis = Y * s * radius * 1.114f;
			oval( axis, X * ( radius * .643f ), Z * ( radius * .643f ), 1.04f, old, 17 );
			rod( axis - Y * s * 2.f, axis + Y * s * 1.4f, radius * .49f, iron, radius * .38f, 12 );
			stud( axis + Y * s * 1.39f, 1.85f, steel );
		}
		rod( {}, cap, radius * .43f, voids, radius * .37f, 13 );
		if ( !glass ) {
			const float k = radius, w = span;
			form( { { k * .83f, k * .93f, k * .97f },
					{ w * .31f, k * 1.08f, k * 1.09f, 1.f },
					{ w * .52f, k, k, .35f },
					{ w * .77f, k * .67f, k * .76f },
					{ w * .906f, k * .67f, k * .68f } },
				  iron, 20, 5, .118f );
		}
		for ( int j = 0; j < 8; j++ ) {
			const float a = j * tau / 8, h = span * ( j % 2 ? .24f : .21f );
			auto side = [&]( float z, float angle, float width ) {
				return Z * z + radius * width * radial( a + angle + .39f * z / span );
			};
			auto A = side( 9, -.37f, 1 ), B = side( 9, .37f, 1 ), C = side( h, .365f, 1.18f );
			auto D = side( .67f * span, .28f, .96f ), E = side( .89f * span, -.04f, .69f );
			auto F = side( .67f * span, -.32f, .96f ), G = side( h, -.365f, 1.18f );
			cut( { A, B, C, G }, 1.37f, iron );
			if ( !glass || j != 4 ) {
				auto tip = side( span * .57f, -.08f, 1.14f );
				cut( { G, C, tip }, 1.46f, glass ? ( j % 3 ? deep : sea ) : lead, .64f );
				cut( { tip, D, C }, 1.19f, glass ? ( j % 3 ? deep : sea ) : iron, .52f );
				if ( !glass || j % 3 )
					cut( { tip, G, F }, 1.29f, glass ? deep : lead, .51f );
				cut( { tip, D, E, F }, 1.43f, glass ? ( j & 1 ? deep : wine ) : iron, .65f );
				line( { G, F, E }, .81f, j % 2 ? old : lead );
				if ( j % 2 == 0 && leg )
					strap( side( h, .0f, 1.23f ), side( .54f * span, .0f, 1.41f ), E, .56f, gilt, 7, .26f );
				stud( C, 1.29f, old );
			}
		}
		for ( int j = 0; j < 3; j++ ) {
			float a = .8f - .07f * j;
			ridge( span * ( .783f + .044f * j ), a * radius, a * radius, .76f, j == 0 ? gilt : steel );
		}
		if ( low ) {
			for ( float s : { -1.f, 1.f } ) {
				V3 a = { radius + 4.f, 0, -17 }, b = { radius + 6.f, 0, -5 }, c = { radius + 3.f, 0, 11 };
				V3 d = { radius * .26f, ( radius + 3.f ) * s, 7 },
				   e = { radius * .29f, ( radius + 1.f ) * s, -6 };
				cut( { a, b, e }, 2.83f, iron );
				cut( { b, e, d, c }, 2.34f, s > 0 ? lead : iron );
				line( { a, e, d, c }, .89f, old );
				strap( a, b + 1.37f * X, c, .64f, steel, 8 );
				cut( { b, e, mix( d, c, .5f ) }, 1.22f, glass ? deep : lead );
				if ( leg ) {
					auto p = d + V3{ -6, 5 * s, 3 };
					cut( { e, d, p, p - Z * 14.f - X * 1.8f }, 1.84f, lead, 1.12f );
					cut( { p, p - Z * 12.f, { -18, 19 * s, 17 } }, 1.44f, iron, .69f );
				}
				line( { d, { radius * 1.19f, 5 * s, 5 }, b }, .53f, steel );
			}
		}
	}

	void legs() {
		for ( int i = 0; i < 2; i++ ) {
			const int k = i ? LeftThigh : RightThigh;
			limb( k, thigh, i, true, false );
			limb( k + 1, calf, !i, true, true );
			set( k + 2 );
			bead( { 0, 0, 1 }, { 11, 13, 11 }, lead );
			const Section heel[] = { { -18, 15, 11, 1 },   { -15, 15.4f, 11.6f, 1 }, { -12, 14.5f, 11, 1 },
									 { -6, 14, 10.8f, 2 }, { 3, 10, 10, 0 },		 { 11, 9, 10, -3 },
									 { 14, 8, 9, -4 } };
			shaft( flat, heel, iron, 20 );
			ridge( -14.5f, 15.2f, 11.4f, 1.f, old, 1 );
			ridge( 4.f, 11.8f, 12.12f, .89f, gilt );
			for ( int j = 0; j < 3; j++ ) {
				float lift = 9.f * j / 3;
				float u = 14.f - j * 4.07f;
				auto a = V3{ u, -11, -12 }, b = V3{ u, 0, -5.f + lift }, c = V3{ u, 11, -12 };
				strap( a, b + Z * 6, c, 1.53f, lead, 7 );
				strap( a, b + Z * 9, c, .72f, steel, 8 );
			}
			set( i ? LeftToe : RightToe );
			const Section tip[] = { { -3, 9, 10, 8 }, { -1.9f, 11, 10.9f, 8 }, { -1.1f, 11, 11.4f, 8 },
									{ 2, 10, 10, 7 }, { 5, 9, 9, 6 },		   { 7, 8, 8, 5 },
									{ 9, 6, 6, 3 } };
			shaft( flat, tip, iron, 13 );
			ridge( -1.2f, 11.23f, 11.8f, .65f, steel, 8 );
			for ( float s : { -1.f, 1.f } ) {
				cut( { { 0, 11 * s, 0 }, { 2, 0, 9.1f }, { 19, 0, 3.82f }, { 15, 6 * s, 0 } }, 1.38f,
					 i ? sea : wine, .78f );
				rod( { 4, 9 * s, 0 }, { 27, 1 * s, 2 }, 1.5f, old, .58f );
			}
			line( { { 0, 0, 9 }, { 21, 0, 3 }, { 27, 0, 2 } }, 1.46f, old );
		}
	}
	void palm() {
		limb( OpenArm, upper, false, false, false );
		limb( OpenElbow, lower, true, false, true );
		set( OpenHand );
		form( { { -7, 4, 6 }, { 0, 6, 7 }, { 9, 5, 10 }, { 17, 4, 9 }, { 20, 3, 8 } }, lead, 18 );
		ridge( 0.f, 6.3f, 7.52f, .87f, old );
		ridge( 2.f, 6.19f, 7.97f, .65f, gilt );
		for ( float s : { -1.f, 1.f } ) {
			cut( { { 5, 0, 1 }, { 1, 9 * s, 12 }, { 2, 7 * s, 19 }, { 5, 0, 17 } }, 1.17f, s > 0 ? wine : sea,
				 .65f );
			strap( { -5, 0, 0 }, { -7, 9 * s, 8 }, { -2, 6 * s, 19 }, .68f, old, 7 );
		}
		// Nested, open arcs leave a recess at the heel. Two dissimilar
		// hinges wrap the sides where the cuff meets the carpal plates.
		for ( float s : { -1.f, 1.f } ) {
			auto a = V3{ -4, 2 * s, -7 }, b = V3{ -4, 10 * s, -11 };
			auto c = V3{ 1, 10 * s, -3 }, d = V3{ 1, 6 * s, 7 };
			cut( { a, b, c, d }, 1.33f, iron, .57f );
			cut( { b, c, { 7, 1 * s, -2 }, { 7, 2 * s, -9 } }, 1.07f, lead, .53f );
			line( { { 7, 1 * s, -9 }, { 1, 11 * s, -9 }, { -5, 8 * s, -12 } }, .59f, old );
			stud( { 1, 10 * s, -5 }, 1.21f, gilt );
			cut( { { -4, 0, 2 }, { -1, 8 * s, 5 }, { -3, 8 * s, 17 }, { -6, 0, 18 } }, 1.69f, iron, .44f );
			strap( { -5, s, 3 }, { -8, 3 * s, 17 }, { -3, 8 * s, 16 }, .39f, gilt, 6, .17f );
		}
		for ( int j = 0; j < 4; j++ ) {
			float y = ( j - 1.5f ) * 4.f;
			auto a = V3{ -6, y * .67f, 3 };
			auto b = V3{ -6, y, 18 };
			auto c = V3{ -4, y, 21.f - .81f * std::abs( float( j ) - 1.f ) };
			cut( { a, b + 1.24f * Y, c, b - 1.24f * Y }, .79f, j == 1 ? sea : lead, .36f );
			strap( a, { -9, y, 12 }, c, .57f, old, 6, .24f );
			stud( c, .83f, steel );
		}
		oval( { 6.1f, 0, 11 }, Y * 4.f, Z * 5.f, .57f, old, 21 );
		bead( { 5.58f, 0, 11 }, { 1.39f, 3.97f, 4.98f }, voids, 17 );
		for ( int j = 0; j < 5; j++ ) {
			float angle = tau * j / 5.f;
			auto v = Y * cosf( angle ) + Z * sinf( angle );
			auto u = Z * cosf( angle ) - Y * sinf( angle );
			V3 c = { 6.46f, 0, 11 };
			cut( { c, c + v * 1.86f - u * .72f, c + v * 3.63f, c + v * 2.19f + u * 1.02f }, .55f,
				 j % 2 ? honey : ox, .21f );
		}
		stud( { 7.17f, 0, 11 }, 1.09f, opal );

		for ( int j = 0; j < 5; j++ ) {
			int k = Thumb + j;
			float z = 0;
			for ( int m = 0; m < 3; m++ ) {
				set( k, m );
				float u = lengths[j][m];
				float r = ( j ? 1.76f : 2.01f ) - .213f * m - ( j == 4 ? .26f : 0.f );
				auto a = Z * z, b = Z * ( z + u );
				bead( a, V3{ r, r, r }, iron, 8 );
				oval( a, r * Z, r * X, .315f, steel, 12 );
				auto mid = mix( a, b, .5f );
				bead( mid, V3{ r * .84f, r, .52f * u }, m == 2 ? old : lead, 9 );
				for ( float s : { -1.f, 1.f } ) {
					auto x = a + r * .74f * X;
					cut( { x, x + r * s * Y, mid + r * Y * s, b - X * .27f, b + r * .85f * X }, .54f,
						 m == 0	  ? opal
						 : m == 1 ? deep
								  : steel );
				}
				strap( a - r * X, mid - X * r * 1.3f, b - X * r * .8f, .37f, old, 4, .23f );
				z += u;
			}
		}
	}
	void ornament() {
		limb( LeadArm, upper, false, false, false );
		limb( LeadElbow, lower, true, false, true );
		set( LeadHand );
		form( { { -12, 5, 7 }, { -6, 11, 12 }, { 3, 11, 11 }, { 8, 9, 11 }, { 13, 6, 7 } }, iron, 16, 4, .11f );
		for ( int i = 0; i < 4; i++ ) {
			auto base = Z * ( 9.f - 5.f * i );
			line( { base - 7 * Y - 6 * X, base - 11 * Y + 6 * X, base - 6 * Y + 11 * X, base + 5 * Y + 10 * X,
					base + 9 * Y + 5 * X },
				  2.13f, old );
			stud( base - 11 * Y + 6 * X, 2.56f, steel );
			stud( base - 6 * Y + 11 * X, 2.61f, iron );
			stud( base + 5 * Y + 10 * X, 2.11f, gilt );
		}
		line( { { -8, 8, -9 }, { 3, 13, 1 }, { 8, 8, 9 } }, 3.17f, steel );
		ridge( -12.f, 6.8f, 7.6f, .74f, gilt );
		for ( float s : { -1.f, 1.f } ) {
			auto tip = V3{ -11, 2 * s, 13 }, peak = V3{ -8, 10 * s, 7 }, near = V3{ -12, 0, 2 };
			auto flank = V3{ -7, 11 * s, -5 }, low = V3{ -9, 5 * s, -12 };
			cut( { tip, peak, near }, 1.66f, iron, .81f );
			cut( { peak, near, low, flank }, 1.24f, deep, .81f );
			strap( low, { -16, 7 * s, -5 }, tip, .8f, old, 8, .47f );
			strap( low, { -14, 2 * s, -7 }, near, .48f, gilt, 6, .22f );
			line( { flank, { -11, 9 * s, -8 }, { -7, 6 * s, -13 } }, .72f, lead );
			for ( int j = 0; j < 3; j++ ) {
				float a = j * 4.f;
				auto c = V3{ -6, ( 10.6f - j * 1.3f ) * s, 4.f - a };
				cut( { c - X * 3.f, c + V3{ 8.f, s, 2.f }, c + V3{ 5.f, s, -2.f }, c - X * 1.89f - Z * 3 },
					 .97f, lead, .48f );
				stud( c + Y * 1.4f * s, 1.f, j & 1 ? old : steel );
			}
		}
		set( Needle );
		// A sliver of the long lancet breaks free of the offered window.
		// One named terminal vertex binds both the visual and the sweep.
		for ( float s : { -1.f, 1.f } ) {
			V3 a = { 0, 0, 10 }, b = { 0, 12 * s, 22 }, d = { 0, 23 * s, 26 }, c = { 0, 28 * s, 16 };
			cut( { a, b, d, c }, 1.84f, deep, 1.31f );
			strap( a, { -1, 16 * s, 12 }, d, 1.15f, old, 7, .59f );
			oval( { 0, 16 * s, 19 }, Y * 4, Z * 3.7f, .728f, gilt, 12 );
			rod( a, c, 1.63f, steel, .72f, 7 );
		}
		// A dark strip survives the length of the pale sliver.
		// The fixing is folded through it and there are three gaps
		// where small pieces have dropped away.
		rod( { .26f, 0, 16 }, { .05f, 0, 138 }, 2.62f, iron, 1.37f, 9 );
		for ( float s : { -1.f, 1.f } ) {
			const V3 heel = { 0, 2 * s, 19 }, corner = { 0, 9 * s, 34 }, shoulder = { 0, 7 * s, 65 };
			const V3 tail = { 0, 3.64f * s, 137 };
			cut( { heel, corner, shoulder, { 0, 1 * s, 62 } }, 1.81f, s > 0 ? wine : deep, .66f );
			cut( { { 0, 1 * s, 62 }, shoulder, tail, { 0, s, 118 } }, 2.11f, s > 0 ? sea : opal, .47f );
			cut( { { 0, s, 118 }, tail, { 0, 0, 137 } }, 1.81f, opal, .42f );
			strap( heel, { 0, 12 * s, 38 }, shoulder, 1.58f, steel, 9, 1.07f );
			rod( shoulder, tail, 1.11f, steel, .57f, 9 );
			strap( heel, { .85f, 11 * s, 22 }, shoulder, .93f, old, 7, .52f );
			cut( { corner, { 0, 12 * s, 26 }, { 0, 5 * s, 35 } }, 1.31f, s < 0 ? opal : iron, .48f );
			strap( { 1, s, 23 }, { 3, 6 * s, 45 }, { 2, s, 79 }, .67f, old, 7, .39f );
			if ( s < 0 ) {
				line( { { 1, -7, 64 }, { 2, -4, 66 }, { 1, -5, 69 }, { 1, -2, 80 } }, .46f, voids );
				line( { { 1, -4, 66 }, { 2, -2, 65 }, { 1, -2, 61 } }, .38f, lead );
			}
		}

		rod( -Z * 19, Z * 24, 2.91f, iron, 2.71f, 8 );
		stud( -Z * 17, 5.05f, old );
		boss( X * 2 + Z * 19, 7.91f );
		// Terminal facets taper to one physical vertex. The projection
		// includes the same vertex used by tip() in VowRig.hpp.
		change();
		const auto terminal = vertex( Z * pointLength, Z, frost );
		constexpr int n = 8;
		for ( int j = 0; j < n; j++ ) {
			float u = tau * j / n;
			auto w = radial( u );
			auto point = Z * 136.f + V3{ w.x * 2.15f, w.y * 4.11f, 0 };
			const auto v = vertex( point, w + .127f * Z, frost );
			tri( terminal, v, j == n - 1 ? terminal + 1 : v + 1 );
		}
	}
	void build() {
		casework();
		masque();
		window();
		legs();
		palm();
		ornament();
	}
};
} // namespace workshop
inline void verify( const Mesh& mesh, size_t vertexStart = 0, size_t indexStart = 0 ) {
	if ( vertexStart >= mesh.vertices.size() || indexStart >= mesh.indices.size() ||
		 ( mesh.indices.size() - indexStart ) % 3 )
		throw std::runtime_error( "Empty Handclasp" );
	std::array<bool, Count> links{};
	std::array<bool, 14> pigments{};
	std::array<unsigned, 5> fingers{};
	std::vector<bool> referenced( mesh.vertices.size() - vertexStart );
	unsigned points = 0;
	for ( size_t k = indexStart; k < mesh.indices.size(); k += 3 ) {
		const auto tri = mesh.indices.data() + k;
		for ( int j = 0; j < 3; j++ ) {
			if ( tri[j] < vertexStart || tri[j] >= mesh.vertices.size() )
				throw std::runtime_error( "Foreign Handclasp vertex" );
			referenced[tri[j] - vertexStart] = true;
		}
		const auto& a = mesh.vertices[tri[0]];
		const auto& b = mesh.vertices[tri[1]];
		const auto& c = mesh.vertices[tri[2]];
		auto face = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
		if ( !( simd_dot( face, a.n.xyz + b.n.xyz + c.n.xyz ) > 0.f ) || !simd_all( a.uv == b.uv ) ||
			 !simd_all( a.uv == c.uv ) )
			throw std::runtime_error( "Invalid Handclasp facet" );
	}
	for ( size_t i = vertexStart; i < mesh.vertices.size(); ++i ) {
		const auto& a = mesh.vertices[i];
		if ( !referenced[i - vertexStart] ||
			 !std::isfinite( simd_length_squared( a.c ) + simd_length_squared( a.p ) +
							 simd_length_squared( a.uv ) + simd_length_squared( a.n ) ) ||
			 !( a.n.w > 0.f && a.n.w <= 1.f ) || std::abs( simd_length_squared( a.n.xyz ) - 1.f ) > .00025f )
			throw std::runtime_error( "Invalid Handclasp surface" );
		const auto attachment = part( a.uv );
		if ( !anatomy( attachment ).valid() )
			throw std::runtime_error( "Missing Handclasp motor" );
		if ( a.uv.x < 0 || a.uv.x >= float( pigments.size() ) || a.uv.x != floorf( a.uv.x ) ||
			 a.p.w != ( a.uv.x < 6.f ? 52.f : 53.f ) )
			throw std::runtime_error( "Invalid Handclasp finish" );
		const auto link = unsigned( a.uv.w );
		if ( link >= Thumb && link <= Little ) {
			if ( !( a.uv.z == 0 || a.uv.z == 1 || a.uv.z == 2 ) )
				throw std::runtime_error( "Invalid Handclasp phalanx" );
			fingers[link - Thumb] |= 1u << unsigned( a.uv.z );
		} else if ( a.uv.z != 0 )
			throw std::runtime_error( "Handclasp digit attached to armour" );
		if ( link == Needle && a.p.z == pointLength && a.p.x == 0 && a.p.y == 0 )
			++points;
		links[link] = true;
		pigments[int( a.uv.x )] = true;
	}
	if ( points != 1 || std::find( links.begin(), links.end(), false ) != links.end() ||
		 std::find( pigments.begin(), pigments.end(), false ) != pigments.end() ||
		 !std::all_of( fingers.begin(), fingers.end(), []( unsigned group ) { return group == 7; } ) )
		throw std::runtime_error( "Incomplete Handclasp" );
}
inline void append( Mesh& mesh ) {
	const auto first = mesh.vertices.size(), start = mesh.indices.size();
	workshop::Forge cutter{ mesh };
	cutter.build();
	verify( mesh, first, start );
}
} // namespace orra::vow
