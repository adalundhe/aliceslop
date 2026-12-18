// Twelve original supernatural memorials for Saint Orra.
// Material and iconography references (no geometry taken from these):
// Victorian carved jet and hair in lockets, Victoria & Albert Museum
// https://www.vam.ac.uk/articles/an-a-z-of-gemstones/
// https://www.vam.ac.uk/blog/museum-life/hair
// Green-Wood's iconography guide, clasped hands, interrupted column, hourglass
// https://www.green-wood.com/wp-content/uploads/2020/04/GWC-scavenger-hunt-symbols.pdf
// Historic England on cemetery sculpture, angels and memorials
// https://historicengland.org.uk/advice/caring-for-heritage/cemeteries-and-burial-grounds/monuments/
// Historic Environment Scotland on iron mortsafes
// https://blog.historicenvironment.scot/2016/10/the-mysterious-and-the-macabre/
#include "Game/Enemies/Procession.hpp"
#include "Game/Characters/Nell/TissueSite.hpp"
#include "Game/Enemies/AshSurface.hpp"
#include "Game/Enemies/VowSurface.hpp"
#include "Game/Enemies/PillarSurface.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <stdexcept>

namespace orra {
namespace {
constexpr float tau = 6.28318530718f;
constexpr const char* names[] = { "Jet Cameo",		 "Borrowed Hour", "Broken Pillar", "Last Handclasp",
								  "Ashmouth",		 "Unlaid Wreath", "Vigil Tree",	   "Unfinished Psalm",
								  "Inverted Seraph", "Mortsafe",	  "Censer",		   "Black Hatchment" };
struct Paint {
	V3 tint;
	float tag, rough, emission;
	TissueSite site;
	Paint( unsigned hex, float slot = 32, float finish = .61f, float glow = 0,
		   TissueSite tissue = TissueSite::None )
		: tag( slot ), rough( finish ), emission( glow ), site( tissue ) {
		auto channel = []( unsigned c ) {
			float x = ( c & 255u ) / 255.f;
			return x <= .04045f ? x / 12.92f : powf( ( x + .055f ) / 1.055f, 2.4f );
		};
		tint = { channel( hex >> 16 ), channel( hex >> 8 ), channel( hex ) };
	}
};
const Paint jet( 0x282130, 32, .22f ), abyss( 0x110c18 ), iris( 0xeaa950, 34, .18f, 1.7f ),
	salt( 0xf9e6d8, 35, .39f ), bone( 0xd9c6a5 ), ash( 0xa69d9d ), soot( 0x4e4651 ),
	lacquer( 0xa21e3c, 32, .24f ), rose( 0xb2525e ), jade( 0x41857a, 33, .42f ), metal( 0xbe733d, 33, .35f ),
	gilt( 0xeab967, 33, .27f ), pewter( 0x8a919b, 33, .39f ), brass( 0x816247, 33, .48f ),
	iron( 0x544f5b, 33, .41f ), blackIron( 0x31303c, 33, .4f ), pearl( 0xbad7d2, 32, .18f ),
	sapphire( 0x497d98, 32, .24f ), plum( 0x652039, 36 ), silk( 0x78708e, 36 ), crape( 0x393448, 36 ),
	candle( 0xffb362, 34, .33f, 1.5f ), spirit( 0x73f5da, 34, .33f, 1.2f ), ember( 0xf53148, 34, .25f, 1.7f ),
	bark( 0x674036 ), ivory( 0xdcd4c0 ), leaf( 0x47705c ), dried( 0x967643 ), vellum( 0xe3c294, 36, .66f );

V3 pt( float x, float y, float z ) {
	return { x, y, z };
}
V3 up( float z ) {
	return { 0, 0, z };
}
V3 polar( float t, float r, float z ) {
	return { r * cosf( t ), r * sinf( t ), z };
}
V3 unit( V3 a ) {
	return simd_normalize( a );
}
struct Knot {
	float z, r;
};
struct Shrine {
	Mesh& m;
	int link = 0; // Rigid palette entry, zero stays with the memorial.
	// One grid throughout, including slip-cast shells and curved feathers.
	// A small central difference follows even the fluted and folded profiles.
	template <class Surface> void grid( Paint mat, int n, int h, Surface at, bool loop = true ) {
		uint32_t base = uint32_t( m.vertices.size() );
		int cols = n + !loop;
		auto bound = []( float v ) { return std::clamp( v, 0.f, 1.f ); };
		for ( int j = 0; j <= h; j++ )
			for ( int i = 0; i < cols; i++ ) {
				float u = float( i ) / n, v = float( j ) / h;
				V3 p = at( u, v );
				V3 du = at( loop ? u + .001f : bound( u + .001f ), v ) -
						at( loop ? u - .001f : bound( u - .001f ), v );
				V3 dv = at( u, bound( v + .001f ) ) - at( u, bound( v - .001f ) );
				V3 normal = unit( simd_cross( du, dv ) );
				V3 c = mat.tint * ( .85f + .12f * v + .03f * cosf( tau * 3 * u + v ) );
				m.vertices.push_back( Vertex{ { p.x, p.y, p.z, mat.tag },
											  { normal.x, normal.y, normal.z, mat.rough },
											  { c.x, c.y, c.z, siteEmission( mat.site, mat.emission ) },
											  { u, v, 0, float( link ) } } );
				if ( j && i < n ) {
					uint32_t a = base + ( j - 1 ) * cols + i, b = base + ( j - 1 ) * cols + ( i + 1 ) % cols;
					m.indices.insert( m.indices.end(), { a, b, b + cols, a, b + cols, a + cols } );
				}
			}
	}
	void gem( V3 centre, V3 size, Paint col, int n = 10, int h = 6, float tilt = 0 ) {
		grid( col, n, h, [&]( float u, float v ) {
			float a = u * tau, b = ( v - .5f ) * 3.128f;
			V3 p = polar( a, cosf( b ), sinf( b ) ) * size;
			return centre +
				   pt( p.x, p.y * cosf( tilt ) - p.z * sinf( tilt ), p.y * sinf( tilt ) + p.z * cosf( tilt ) );
		} );
	}
	void lathe( V3 c, Paint col, std::initializer_list<Knot> rings, int n = 24, int flutes = 0,
				float flatten = 1 ) {
		int h = int( rings.size() ) - 1;
		grid( col, n, h, [&]( float u, float v ) {
			int q = std::min( h - 1, int( v * h ) );
			float f = v * h - q, t = tau * u;
			auto a = rings.begin()[q], b = rings.begin()[q + 1];
			float r = a.r + f * ( b.r - a.r );
			if ( flutes )
				r *= 1.f + .064f * cosf( flutes * t + v * 1.8f );
			return c + pt( flatten * r * cosf( t ), r * sinf( t ), a.z + f * ( b.z - a.z ) );
		} );
	}
	void ring( V3 p, float ry, float rz, float wire, Paint col, bool upright = true, int n = 28 ) {
		grid( col, 6, n, [&]( float u, float v ) {
			float a = tau * u, b = tau * v;
			V3 pos = pt( ( ry + wire * cosf( a ) ) * cosf( b ), ( rz + wire * cosf( a ) ) * sinf( b ),
						 -wire * sinf( a ) );
			return p + ( upright ? pos.zxy : pos );
		} );
	}
	// Cubic sweep with a parallel transported cross section. Continuous at
	// both handles and exactly the specified start and tip thickness.
	void curl( Paint col, float start, float tip, V3 a, V3 b, V3 c, V3 d, int steps = 10, int sides = 6 ) {
		auto curve = [&]( float v ) {
			float u = 1 - v;
			return a * ( u * u * u ) + b * ( 3 * u * u * v ) + c * ( 3 * u * v * v ) + d * ( v * v * v );
		};
		V3 last = unit( b - a );
		V3 axis = unit( simd_cross( last, std::abs( last.z ) > .9f ? pt( 1, 0, 0 ) : up( 1 ) ) );
		std::vector<V3> axes{ axis };
		for ( int j = 1; j <= steps; j++ ) {
			float v = float( j ) / steps;
			V3 next = unit( curve( v + .001f ) - curve( v - .001f ) );
			axis = unit( axis - next * simd_dot( next, axis ) );
			axes.push_back( axis );
		}
		grid( col, sides, steps, [&]( float u, float v ) {
			int k = std::min( steps - 1, int( v * steps ) );
			float f = v * steps - k;
			V3 tangent = unit( curve( v + .001f ) - curve( v - .001f ) );
			V3 x = axes[k] * ( 1 - f ) + axes[k + 1] * f;
			V3 y = unit( simd_cross( tangent, x ) );
			x = simd_cross( y, tangent );
			return curve( v ) + ( start + ( tip - start ) * v ) * ( x * cosf( tau * u ) + y * sinf( tau * u ) );
		} );
	}
	void rod( Paint col, V3 a, V3 b, float r, float end = -1 ) {
		curl( col, r, end < 0 ? r : end, a, a + .33f * ( b - a ), b + .33f * ( a - b ), b, 2, 7 );
	}
	void eye( V3 p, float r, Paint light ) {
		gem( p, pt( .58f, 1.45f, 1.12f ) * r, abyss, 14 );
		gem( p + pt( .37f * r, 0, 0 ), pt( .46f, 1.f, .78f ) * r, light, 14 );
		gem( p + pt( .77f * r, 0, 0 ), pt( .12f, .24f, .63f ) * r, jet );
		gem( p + pt( .88f * r, -.26f * r, .32f * r ), pt( .12f, .13f, .14f ) * r, salt, 6, 4 );
		for ( float s : { -1.f, 1.f } ) {
			float h = s > 0 ? 1.44f : 1.05f;
			curl( s > 0 ? metal : brass, r * .105f, r * .064f, p + pt( .26f, -1.38f, .08f ) * r,
				  p + pt( .59f, -.45f, s * h ) * r, p + pt( .61f, .52f, s * h ) * r,
				  p + pt( .22f, 1.4f, .11f ) * r );
		}
	}
	// Ruffled funeral fabric, anchored to one edge and gathered toward its end.
	void streamer( V3 p, float length, float breadth, float sway, Paint mat ) {
		grid(
			mat, 20, 16,
			[&]( float u, float v ) {
				u = 1 - u; // Facing +X as the cloth runs downward.
				float t = u - .5f;
				return p + pt( length * .09f * sinf( 5 * v ) + breadth * .12f * cosf( 19 * u + v * 4 ),
							   breadth * t * ( 1 - .3f * v ) + sway * sinf( 3 * v ),
							   -v * ( length - breadth * .062f * cosf( 8 * u ) * v ) );
			},
			false );
	}
	void bloom( V3 p, float radius, Paint petals, Paint core ) {
		for ( int j = 0; j < 7; j++ ) {
			float a = j * tau / 7;
			V3 offset = pt( 0, sinf( a ), cosf( a ) ) * ( radius * .52f );
			gem( p + offset, pt( .23f, .35f, .54f ) * radius, petals, 7, 4, -a );
		}
		gem( p + pt( .24f * radius, 0, 0 ), pt( .29f, .37f, .37f ) * radius, core, 8, 5 );
	}

	void cameo() {
		// The portrait has pulled its mourning hair out of the back of the locket.
		// The plaits are the load-bearing legs. The bare wax stays inside the bezel.
		const Paint wax( 0xe7d6be, 32, .43f ), bruise( 0x51313f, 32, .56f ), wine( 0x772337, 32, .32f ),
			hair( 0x392734, 32, .29f ), glint( 0x976752, 32, .32f ), damask( 0x8b2440, 36, .58f );
		const auto sq = []( float x ) { return x * x; };
		const auto stain = []( Vertex& v, const Paint& paint, float amount ) {
			v.c.xyz += ( paint.tint - v.c.xyz ) * std::clamp( amount, 0.f, 1.f );
		};
		const V3 centre = up( 124 );
		// Dished, radially carved jet with the shining cut edge left proud of the ribs.
		grid( jet, 100, 15, [&]( float u, float v ) {
			float a = tau * u, r = 1 - .997f * v;
			float flute = cosf( 24 * a + 2 * r ) * r * r;
			return centre + pt( -16 + 22 * r * r + 2.2f * flute, 58 * r * cosf( a ), 73 * r * sinf( a ) );
		} );
		ring( centre, 58, 73, 7, blackIron, true, 72 );
		ring( centre + pt( 6, 0, 0 ), 59, 74, 2.2f, gilt, true, 80 );
		ring( centre + pt( 6, 0, 0 ), 53, 68, 1.5f, brass, true, 72 );
		for ( int i = 0; i < 24; ++i ) {
			float a = i * tau / 24;
			auto rim = [&]( float x, float offset, float radius ) {
				return centre +
					   pt( x, ( 58 + radius ) * cosf( a + offset ), ( 73 + radius ) * sinf( a + offset ) );
			};
			if ( i == 18 )
				continue; // The open bay at six o’clock clears the sapphire.
			float height = i % 3 ? 12.f : 22.f;
			for ( float s : { -1.f, 1.f } )
				curl( i % 3 ? brass : metal, 2.1f, .43f, rim( 4, .113f * s, 2 ), rim( 9, .14f * s, height ),
					  rim( 3, .013f * s, height * .43f ), rim( 2, 0, height ), 8, 5 );
			gem( rim( 8, 0, -.5f ), pt( 2.6f, 3.2f, 4.5f ), i % 3 ? pearl : lacquer, 8, 5, a - tau * .25f );
		}
		ring( up( 208 ), 13, 15, 2.6f, gilt, true, 36 );
		// The reverse is a knot of hair laid in channels around the central ferrule.
		ring( pt( -9, 0, 124 ), 38, 46, 2.6f, brass, true, 48 );
		for ( int i = 0; i < 3; ++i ) {
			grid( i == 0 ? glint : hair, 7, 84, [&]( float u, float v ) {
				float a = tau * v, t = 6 * a + i * tau / 3;
				float r = .48f + .19f * cosf( t ) + .038f * cosf( tau * u );
				return pt( -16 + 22 * r * r - 3.4f - 1.7f * sinf( t ) - 2 * sinf( tau * u ), 58 * r * cosf( a ),
						   124 + 73 * r * sinf( a ) );
			} );
		}
		gem( pt( -15, 0, 124 ), pt( 5, 18, 24 ), jet, 22, 12 );
		ring( pt( -18, 0, 124 ), 16, 21, 1.2f, metal, true, 36 );
		rod( blackIron, pt( -10, 0, 71 ), pt( 16, 0, 71 ), 5 );
		lathe( pt( 16, 0, 0 ), brass,
			   { { 67, .5f }, { 70, 6 }, { 75, 7 }, { 78, 4 }, { 81, 6 }, { 86, 7 }, { 91, 4 }, { 124, 4 } },
			   20, 6 );
		// Three locks cross one another round the local tangent of each bent support.
		for ( float s : { -1.f, 1.f } ) {
			for ( int leg = 0; leg < 2; ++leg ) {
				V3 a = leg ? pt( -4, s * 53, 130 ) : pt( 6, s * 48, 162 );
				V3 b = leg ? pt( -33, s * 94, 134 ) : pt( 24, s * 120, 215 );
				V3 c = leg ? pt( -56, s * 86, 30 ) : pt( 2, s * 113, 74 );
				V3 d = leg ? pt( -26, s * 52, 10 ) : pt( 16, s * 69, 10 );
				auto spine = [&]( float v ) {
					float w = 1 - v;
					return w * w * w * a + 3 * w * w * v * b + 3 * w * v * v * c + v * v * v * d;
				};
				for ( int strand = 0; strand < 3; ++strand ) {
					grid( strand == 0	? soot
						  : strand == 1 ? jet
										: hair,
						  7, 54, [&]( float u, float v ) {
							  V3 axis = unit( spine( v + .001f ) - spine( v - .001f ) );
							  V3 right = unit( simd_cross( axis, pt( 1, 0, 0 ) ) ),
								 front = simd_cross( right, axis );
							  float turn = tau * ( strand / 3.f + v * ( leg ? 3 : 4 ) ) * s;
							  float r = ( leg ? 3.8f : 5.1f ) * ( 1 - .56f * v + .1f * sinf( 9 * v ) );
							  return spine( v ) +
									 r * ( front * ( sinf( turn * 2 ) * .60f + .82f * cosf( tau * u ) ) +
										   right * ( sinf( turn ) * 1.3f + .82f * sinf( tau * u ) ) );
						  } );
				}
				curl( glint, 1.15f, .33f, a, b + pt( 14, 0, 6 ), c + pt( 12, -s * 6, 1 ), d, 36, 5 );
				curl( brass, 2.3f, .42f, a, b + pt( -8, s * 18, 14 ), c + pt( -7, s * 12, -15 ), d, 22 );
				lathe(
					pt( d.x, d.y, 0 ), brass,
					{ { 0, .5f }, { 0, 8 }, { 2, 9 }, { 4, 6 }, { 9, 4 }, { 13, 6 }, { 15, 4 }, { 15, .4f } },
					20, 6 );
				ring( d + up( 2 ), 5, 5, 1, gilt, false, 16 );
				for ( int toe = -1; toe <= 1; ++toe )
					curl( bone, 1.9f, .16f, d, d + pt( 7, toe * 4.f, 1 ), d + pt( 9, toe * 7.f, -8 ),
						  d + pt( 14.f - 3 * std::abs( toe ), toe * 7.f, -9.6f ), 7 );
			}
			// Funeral chains under the raised shoulders. The middle bow carries a tear.
			curl( metal, 1.1f, 1.1f, { 5, s * 58, 128 }, { 9, s * 65, 54 }, { 12, s * 85, 59 },
				  { 12.5f, s * 102, 129.875f }, 22 );
			gem( { 10.0625f, s * 75, 75.11f }, pt( 3, 3, 6 ), pearl, 9, 5 );
			// The pivot line crosses the two old ribbon pins behind the bezel.
			V3 pin = pt( -9, s * 21, 66 );
			rod( brass, pin, pt( 2, s * 21, 57 ), 2.8f );
			gem( pin, pt( 4, 7, 4 ), gilt );
			link = s < 0 ? 3 : 4;
			grid(
				damask, 26, 20,
				[&]( float u, float v ) {
					float w = 1 - 2 * u, f = tau * u * 3 + v * 4;
					float edge = 9 * ( 1 - std::abs( w ) ) + 1.5f * cosf( 3 * f );
					return pin + pt( 6 * sinf( 5 * v ) + ( 1 + 2 * v ) * cosf( f ),
									 w * ( 6 + 7 * v ) + s * ( 16 * v + 4 * sinf( 4 * v ) ),
									 -57 * v + edge * v * v );
				},
				false );
			for ( int row = 0; row <= 20; ++row ) {
				size_t start = m.vertices.size() - ( 21 - row ) * 27;
				for ( int col : { 1, 25 } )
					stain( m.vertices[start + col], gilt, .75f );
			}
			link = 0;
		}
		// A pointed sapphire under its common bearing. The drop finishes above the paving.
		gem( up( 51 ), pt( 6, 7, 6 ), brass );
		link = 2;
		lathe( {}, gilt, { { 33, 1 }, { 34, 9 }, { 37, 11 }, { 40, 7 }, { 45, 4 }, { 51, 2 } }, 24, 8 );
		const size_t stone = m.vertices.size();
		lathe( {}, sapphire, { { 4, .36f }, { 9, 4 }, { 19, 9 }, { 26, 11 }, { 33, 10 }, { 37, 8 }, { 38, 1 } },
			   24, 8 );
		for ( size_t j = stone; j < m.vertices.size(); ++j ) {
			auto& v = m.vertices[j];
			float gleam = .5f + .5f * cosf( tau * 8 * v.uv.x );
			stain( v, spirit, gleam * ( 1 - v.uv.y ) * .74f );
			v.c.w = .06f + .22f * gleam;
		}
		for ( int i = 0; i < 6; ++i ) {
			float a = i * tau / 6;
			curl( metal, 1.3f, .56f, polar( a, 8, 38 ), polar( a + .3f, 16, 28 ), polar( a + .6f, 10, 12 ),
				  up( 4 ) );
		}
		gem( up( 5 ), pt( 2.3f, 2.3f, 2.7f ), gilt );

		link = 1;
		// One fitted surface in local portrait coordinates. The orbital rims, nasal
		// wings, wasting under the cheekbones and drawn jaw continue into profile.
		auto width = []( float z ) {
			return 31 * sqrtf( 1.001f - z * z / ( 46 * 46 ) ) * ( .86f + .14f * tanhf( ( z + 14 ) / 10 ) );
		};
		auto eyeLine = []( float y ) { return 5.5f - .20f * ( std::abs( y ) - 13 ) + .04f * y; };
		auto mouthLine = []( float y ) { return -23.5f + .024f * y * y + .10f * y; };
		auto depth = [&]( float y, float z, float facing ) {
			float d = std::abs( y );
			auto field = [&]( float lateral, float height, float ry, float rz ) {
				return expf( -sq( ( d - lateral ) / ry ) - sq( ( z - height ) / rz ) );
			};
			float orbit =
				-7.6f * field( 13, eyeLine( y ), 8, 5.4f ) + 3.5f * field( 11, eyeLine( y ) + 7, 10, 3.6f );
			float nose = 6 * field( 0, 2, 3.2f, 11 ) + 8 * field( 0, -6, 3.9f, 4.1f ) +
						 3.6f * field( 4.1f, -8.8f, 2.2f, 2.3f ) - 1.2f * field( 0, -12, 1.4f, 2.5f );
			float cheeks = 4.3f * field( 18, -3.5f, 7, 4 ) - 4.5f * field( 17, -14, 5.6f, 7.4f ) -
						   1.6f * field( 6 - ( z + 10 ) * .6f, -14, 1.5f, 5.5f );
			float lips = sq( y / 11 ) + sq( ( z - mouthLine( y ) ) / 8.7f );
			float jaw = 2.5f * expf( -sq( ( lips - 1 ) / .4f ) ) - 8 * expf( -2 * lips * lips ) +
						4 * field( 0, -38, 7, 4.5f );
			return 16 + std::max( -z, 0.f ) * .24f + 25 * sqrtf( 1.001f - z * z / ( 46 * 46 ) ) * facing +
				   std::max( facing, 0.f ) * ( orbit + nose + cheeks + jaw );
		};
		auto surface = [&]( float y, float z, float lift ) {
			float cosine = sqrtf( std::max( .0001f, 1 - sq( y / width( z ) ) ) );
			return pt( depth( y, z, cosine ) + lift, y, 124 + z );
		};
		const size_t head = m.vertices.size();
		grid( wax, 116, 86, [&]( float u, float v ) {
			float a = tau * u - .54f * sinf( tau * u ), z = 92 * v - 46, y = width( z ) * sinf( a );
			return pt( depth( y, z, cosf( a ) ), y, 124 + z );
		} );
		for ( size_t j = head; j < m.vertices.size(); ++j ) {
			auto& v = m.vertices[j];
			float y = v.p.y, z = v.p.z - 124, d = std::abs( y );
			float basin = sq( ( d - 13 ) / 10 ) + sq( ( z - eyeLine( y ) ) / 6.5f );
			float aperture = sq( y / 11 ) + sq( ( z - mouthLine( y ) ) / 8.7f );
			float veins = .035f * sinf( 4 * y + z ) * sinf( 1.8f * z + y ) +
						  .06f * cosf( .7f * y + .14f * z ) * cosf( .61f * z );
			v.c.xyz *= .96f + veins;
			stain( v, bruise,
				   .9f * expf( -basin * .65f ) + .61f * expf( -sq( ( d - 16 ) / 6 ) - sq( ( z + 14 ) / 8 ) ) );
			stain( v, wine, .94f * expf( -sq( ( aperture - .9f ) / .5f ) ) );
			stain( v, abyss, std::max( 1.35f - 1.3f * basin, ( 1 - aperture ) * 4 ) );
		}
		// Trace fine seams over the relief, so a line survives the turn at the cheek.
		auto seam = [&]( Paint coat, V3 a, V3 b, V3 c, float w, float tip ) {
			grid(
				coat, 4, 16,
				[&]( float u, float v ) {
					float t = 1 - v;
					V3 p = t * t * a + 2 * t * v * b + v * v * c,
					   tangent = unit( t * ( b - a ) + v * ( c - b ) );
					float k = ( 2 * u - 1 ) * ( w * t + tip * v );
					return surface( p.y + k * tangent.z, p.z - k * tangent.y,
									p.x + .26f * ( 1 - sq( 2 * u - 1 ) ) );
				},
				false );
		};
		for ( float s : { -1.f, 1.f } ) {
			// The lacquer is broken below the intact eye. Brass crosses the other lid.
			bool awake = s > 0;
			auto lid = [&]( float t, float opening ) {
				float y = s * ( 13 + 8.4f * t ), bulge = 1 - .98f * t * t;
				float z = eyeLine( y ) + bulge * opening * ( awake ? 3.9f : .58f );
				return surface( y, z, .48f + bulge * ( awake ? 5.8f - 3.2f * opening * opening : .84f ) );
			};
			size_t socket = m.vertices.size();
			grid(
				abyss, 36, 16, [&]( float u, float v ) { return lid( s * ( 2 * u - 1 ), 2 * v - 1 ); }, false );
			if ( awake ) {
				for ( size_t j = socket; j < m.vertices.size(); ++j ) {
					auto& v = m.vertices[j];
					float y = v.p.y - 12.5f, z = v.p.z - 129.9f;
					float radius = sqrtf( y * y + z * z );
					float spokes = .74f + .21f * cosf( 17 * atan2f( z, y ) );
					stain( v, ash, .48f * sinf( .5f * tau * v.uv.y ) );
					stain( v, abyss, ( 4.45f - radius ) * 3 );
					stain( v, spirit, spokes * std::clamp( ( 3.8f - radius ) * 2, 0.f, 1.f ) );
					stain( v, abyss, ( 1.98f - radius ) * 3 );
					v.c.w = .9f * expf( -sq( ( radius - 2.8f ) / .9f ) );
				}
				gem( lid( -.16f, .24f ) + pt( .11f, 0, 0 ), pt( .39f, .69f, .59f ), salt, 8, 5 );
			} else {
				for ( int i = -2; i <= 2; ++i ) {
					float y = -( 13 + 2.7f * i ), z = eyeLine( y );
					seam( gilt, V3{ .55f, y - .6f, z + 2.4f }, V3{ 3.6f, y, z }, V3{ .55f, y + .7f, z - 2.2f },
						  .36f, .31f );
				}
			}
			for ( float edge : { -1.f, 1.f } )
				grid( edge > 0 ? bruise : wine, 8, 24, [&]( float u, float v ) {
					float a = tau * u;
					V3 p = lid( s * ( 2 * v - 1 ), edge );
					return p + pt( cosf( a ), 0, -sinf( a ) ) * ( .37f + .46f * sinf( .5f * tau * v ) );
				} );
			seam( hair, V3{ .36f, s * 4, 14 }, V3{ .25f, s * 13, 19 }, V3{ .32f, s * 24, 10 }, 1.1f, .22f );
			seam( bruise, V3{ .34f, s * 6, -.8f }, V3{ .4f, s * 14, -5 }, V3{ .42f, s * 23, 1 }, .47f, .08f );
			seam( jet, V3{ .76f, s * 11.5f, 1.6f }, V3{ .44f, s * 14, -3 }, V3{ .43f, s * 13, -12 }, 1.05f,
				  .48f );
			seam( jet, V3{ .46f, s * 13, -12 }, V3{ .41f, s * 12, -19 }, V3{ .35f, s * 14, -26 + s * 3 }, .58f,
				  .18f );
			seam( bruise, V3{ .35f, s * 13, -12 }, V3{ .38f, s * 16, -10 }, V3{ .35f, s * 18, -15 }, .34f,
				  .08f );
			seam( abyss, V3{ .56f, s * 1.5f, -10 }, V3{ .6f, s * 4, -7.7f }, V3{ .38f, s * 5.7f, -10.1f }, .68f,
				  .23f );
			// Combed mourning waves break at the widow's peak and loop over the ears.
			for ( int i = 0; i < 8; ++i ) {
				float j = float( i );
				V3 start = pt( 37 - 2 * j, s * .55f, 147 + j * 2.8f ),
				   end = pt( 22 - j, s * ( 31 + j ), 113 - j * 3 );
				curl( i % 2 ? hair : jet, 3.4f, 1.8f, start, { 41 - j, s * ( 18 + j ), 165 + j * 2.4f },
					  { 26 - j, s * ( 37 + j ), 163 + j }, end, 18, 8 );
				curl( i % 2 ? glint : brass, .58f, .12f, start + pt( 3, 0, 0 ),
					  { 45 - j, s * ( 18 + j ), 166 + j * 2.4f }, { 29 - j, s * ( 38 + j ), 163 + j }, end, 18,
					  5 );
				curl( i % 2 ? hair : jet, 2.2f, .32f, end, { 30 - j, s * ( 29 + j ), 92 - j * 3 },
					  { 27 - j, s * ( 13 + j ), 88 - j * 2 }, { 25 - j, s * ( 22 + j ), 76 - j }, 13 );
			}
		}
		// The dark mouth returns under two vermilion lips. Individual blunt teeth
		// follow the receding arch. One incisor is missing.
		grid( abyss, 44, 9, [&]( float u, float v ) {
			float a = tau * u, r = .91f - .905f * v, y = 11 * r * cosf( a );
			return surface( y, mouthLine( y ) + 8.7f * r * sinf( a ), .56f );
		} );
		grid( wine, 56, 7, [&]( float u, float v ) {
			float a = tau * u, r = 1.13f - .24f * v, y = 11 * r * cosf( a );
			return surface( y, mouthLine( y ) + 8.7f * r * sinf( a ), .28f + .64f * sinf( .5f * tau * v ) );
		} );
		for ( float arch : { -1.f, 1.f } ) {
			for ( int i = -3; i <= 3; ++i ) {
				if ( arch > 0 && i == 1 )
					continue;
				float y = 2.5f * i, z = mouthLine( y ) + arch * 7.9f * sqrtf( 1 - sq( y / 11 ) );
				float length = ( arch > 0 ? 4.6f : 3.5f ) - .32f * std::abs( i ) + .37f * sinf( 4 * i );
				V3 root = surface( y, z, -.19f );
				grid( i % 3 ? bone : ivory, 9, 6, [&]( float u, float v ) {
					float a = tau * u, t = arch > 0 ? 1 - v : v;
					float r = ( 1 - .23f * t ) * sqrtf( 1.004f - t * t * t * t );
					return root + pt( r * cosf( a ) - 1.6f * t, 1.23f * r * sinf( a ) - .21f * i * t,
									  -arch * length * t );
				} );
			}
		}
		seam( bruise, V3{ .4f, -5, 31 }, V3{ .32f, -8, 23 }, V3{ .37f, -6, 20 }, .43f, .22f );
		seam( bruise, V3{ .38f, -6, 20 }, V3{ .31f, -10, 19 }, V3{ .4f, -12, 14 }, .21f, .08f );
		seam( bruise, V3{ .36f, -6, 20 }, V3{ .31f, -3, 19 }, V3{ .4f, -4, 17 }, .22f, .06f );
		// A crushed garnet rose pinned off centre over the comb, with rolled petal edges.
		const V3 rosePin = pt( 29, 30, 154 );
		for ( int i = 0; i < 15; ++i ) {
			float angle = 2.4f * i, size = 4.f + .75f * i;
			grid(
				i % 3 ? wine : lacquer, 10, 7,
				[&]( float u, float v ) {
					float t = 2 * u - 1, a = angle + t * ( .39f + .52f * v );
					float r = 1 + size * v * ( 1 - .46f * t * t );
					float x = 8 - .45f * size + 4 * sinf( v * 4.4f ) + t * t * 4 * v;
					return rosePin + pt( x, r * sinf( a ), r * cosf( a ) );
				},
				false );
		}
		gem( rosePin + pt( 8, 0, 0 ), pt( 3, 3, 3 ), gilt );
	}
	void hour() {
		// The bird carries its own cathedral clock. What falls out of the eye
		// collects in the lower bulb as a bank of golden sand.
		const Paint bronze( 0xaa7049, 33, .35f ), ormolu( 0xebb875, 33, .26f ), verdigris( 0x427574, 33, .63f ),
			niello( 0x382b35, 33, .34f ), cobalt( 0x256687, 32, .17f ), opal( 0x377779, 32, .21f ),
			rime( 0xc5e9dc, 32, .2f ), oxblood( 0x692434, 32, .34f ), plumage( 0x394056, 32, .44f ),
			down( 0xd8cbb2, 32, .6f ), quill( 0xffdf9e, 32, .35f ), honey( 0xffb346, 34, .23f, .91f );
		auto sat = []( float t ) { return std::clamp( t, 0.f, 1.f ); };
		auto sq = []( float t ) { return t * t; };
		auto tint = [&]( Vertex& a, Paint p, float t ) {
			a.c.xyz += sat( t ) * ( p.tint - a.c.xyz );
			a.n.w += sat( t ) * ( p.rough - a.n.w );
		};
		auto glaze = [&]( size_t first, auto paint ) {
			for ( size_t i = first; i < m.vertices.size(); ++i ) {
				Vertex& vertex = m.vertices[i];
				paint( vertex, vertex.uv.x, vertex.uv.y );
			}
		};
		const size_t first = m.vertices.size();
		for ( float s : { -1.f, 1.f } ) {
			link = s < 0 ? 1 : 2;
			const V3 axle{ -8, 27 * s, 132 };
			// Graduated flight feathers under two ranks of coverts. Each
			// section rolls over a raised shaft into a wider trailing vane.
			const size_t fan = m.vertices.size();
			for ( int row = 0; row < 3; ++row ) {
				int count = 12 - 2 * row;
				for ( int i = 0; i < count; ++i ) {
					float t = float( i ) / ( count - 1 );
					float phase = i * 3.67f + s * 2 + row * 3.24f;
					V3 root{ -13 + 4.8f * row, s * ( 35 + 48 * t ), 130 + 34 * t + row * 2 };
					V3 end{ -18 - 6 * t + row * 8 + sinf( phase ),
							s * ( 53 + 86 * t + 4 * sinf( 4 * t ) + 1.6f * cosf( phase ) ),
							84 + 82 * t + 6 * sinf( 6.2f * t ) + 2 * sinf( phase ) };
					if ( row ) {
						end.yz += ( root.yz - end.yz ) * ( row == 1 ? .37f : .68f );
						end.y += 4 * s;
						end.z += 2 * row;
					}
					V3 bow{ 12 - 2.f * row, s * ( 12 - row * 4 ), 11 + 21 * t - 4 * row };
					auto spine = [&]( float v ) { return root + ( end - root ) * v + bow * ( v * ( 1 - v ) ); };
					float width = ( row == 0 ? 7.8f : 8.3f ) * ( 1 - .17f * t + .07f * cosf( phase ) );
					size_t start = m.vertices.size();
					grid( row == 0	 ? down
						  : row == 1 ? plumage
									 : opal,
						  12,
						  row == 0	 ? 19
						  : row == 1 ? 12
									 : 8,
						  [&]( float u, float v ) {
							  float a = tau * u, side = sinf( a ), face = cosf( a );
							  V3 tangent = unit( end - root + ( 1 - 2 * v ) * bow );
							  V3 lateral = unit( simd_cross( tangent, V3{ 1, 0, 0 } ) );
							  V3 normal = simd_cross( lateral, tangent );
							  float taper = sqrtf( .0025f + ( .47f + 2.5f * v ) * ( 1 - v ) );
							  float nick = sat( 5 * sinf( v * 43 + phase + side * 2 ) - 4 );
							  float vane =
								  side * ( 1 + .17f * side * s ) * ( 1 - .38f * nick * sq( side ) * v );
							  float keel = face * ( 1.12f + .66f * expf( -18 * sq( side ) ) );
							  return spine( v ) + taper * ( lateral * ( width * vane ) +
															normal * ( keel - 1.55f * sq( side ) +
																	   side * s * ( 2.1f - 3 * v ) ) );
						  } );
					glaze( start, [&]( Vertex& a, float u, float v ) {
						float d = std::abs( sinf( tau * u ) );
						float bar = v - .14f * d + .03f * sinf( phase );
						float stroke = .5f + .5f * cosf( 47 * bar + phase );
						tint( a, row ? niello : plumage, .78f * sat( 6 * ( bar - .58f ) ) );
						tint( a, row == 1 ? jade : quill, .69f * expf( -650 * sq( bar - .57f ) ) );
						tint( a, row ? quill : ivory, .78f * expf( -28 * d * d ) );
						a.c.xyz *=
							( .63f + .37f * stroke ) * ( 1 - .45f * sq( d ) ) * ( .57f + .43f * sat( 3 * v ) );
					} );
					if ( !row ) {
						// A fine ridge survives even where a vane is split.
						V3 ridge = V3{ 1.65f, 0, 0 };
						curl( brass, .68f, .1f, root + ridge, root + ( end - root + bow ) / 3.f + ridge,
							  end - ( end - root - bow ) / 3.f + ridge, end, 8, 5 );
					}
				}
			}
			// Fit each fan to the existing horizontal contact envelope. The
			// scaling is about its bearing, including the inverse normal scale.
			float scale = 10.f;
			for ( size_t i = fan; i < m.vertices.size(); ++i ) {
				V3 p = m.vertices[i].p.xyz;
				if ( s * p.y > 28 )
					scale =
						std::min( scale, ( sqrtf( sq( 142.65926f ) - sq( p.x ) ) - 27 ) / ( s * p.y - 27 ) );
			}
			glaze( fan, [&]( Vertex& a, float, float ) {
				a.p.y = axle.y + ( a.p.y - axle.y ) * scale;
				a.n.xyz = unit( V3{ a.n.x, a.n.y / scale, a.n.z } );
			} );
			curl( niello, 7, 3, axle, V3{ -6, 54 * s, 140 }, V3{ -4, 68 * s, 173 }, V3{ -6, 88 * s, 166 }, 16,
				  9 );
			curl( ormolu, 2.4f, .63f, V3{ 0, 31 * s, 135 }, V3{ 2, 53 * s, 141 }, V3{ 1, 71 * s, 177 },
				  V3{ -5, 91 * s, 165 }, 16 );
			for ( int k = 0; k < 3; ++k ) {
				V3 start{ -4, s * ( 70 + 6.f * k ), 162 + 2.f * k };
				curl( k == 0 ? bronze : niello, 3.1f, .22f, start, start + V3{ 2, 12 * s, 13 },
					  start + V3{ -2, 16 * s, 9 }, start + V3{ -5, s * ( 19 + 9 * k ), 17.f - k * 4 }, 10 );
			}
			ring( V3{ 2, 63 * s, 151 }, 7, 7, 1.5f, bronze, true, 18 );
			gem( V3{ 2, 63 * s, 151 }, V3{ 4, 6.7f, 6.7f }, cobalt, 12, 7 );
		}

		// A stationary chapter ring makes the rotation of the eye readable.
		link = 0;
		V3 centre{ 36, 0, 137 };
		auto dial = [&]( float x, float r, float angle ) {
			return centre + V3{ x, r * cosf( angle ), r * sinf( angle ) };
		};
		gem( centre - V3{ 7, 0, 0 }, V3{ 10, 28, 28 }, niello, 32, 10 );
		ring( centre + V3{ 1, 0, 0 }, 25, 25, 3.4f, bronze, true, 56 );
		ring( centre + V3{ 4, 0, 0 }, 27, 27, 1.15f, ormolu, true, 56 );
		grid( jet, 60, 3,
			  [&]( float u, float v ) { return dial( 4 + .52f * sinf( 3 * v ), 26.6f - 5 * v, tau * u ); } );
		for ( int k = 0; k < 60; ++k ) {
			float t = tau * k / 60;
			if ( k % 5 )
				rod( brass, dial( 4.55f, 25.9f, t ), dial( 4.55f, 24, t ), .36f, .19f );
			else
				gem( dial( 4.9f, 24.4f, t ), V3{ 1, 2.1f, 1 }, k % 15 ? ormolu : rime, 8, 4, t );
		}
		link = 3;
		const Paint wet( 0xecbd9b, 35, .21f ), vein( 0xa33940, 35, .27f ), lid( 0x965058, 35, .44f );
		auto lens = [&]( float y, float z ) {
			return centre + V3{ 19 * sqrtf( 1 - sq( y / 23.3f ) - sq( z / 18.4f ) ), y, z };
		};
		auto rim = [&]( float t, float side ) {
			float height = side > 0 ? 12.3f : -10.3f;
			return lens( 20.7f * t, .95f * t + height * powf( 1.001f - t * t, .82f ) );
		};
		gem( centre, V3{ 10, 22.6f, 19.6f }, oxblood, 24, 8 );
		size_t white = m.vertices.size();
		grid(
			wet, 32, 12,
			[&]( float u, float v ) {
				float t = 2 * u - 1;
				return lens( 20.7f * t, ( 1 - v ) * rim( t, -1 ).z + v * rim( t, 1 ).z - centre.z );
			},
			false );
		glaze( white, [&]( Vertex& a, float u, float v ) {
			tint( a, vein, sq( 2 * u - 1 ) + .36f * sq( 2 * v - 1 ) );
			a.c.xyz *= 1 - .54f * powf( v, 4 );
		} );
		// The iris grows from a vertically drawn aperture into a dark
		// circular limbus. Offset the spokes at the collarette.
		size_t irisStart = m.vertices.size();
		grid( honey, 72, 8, [&]( float u, float v ) {
			float angle = tau * u + .046f * sinf( 9 * v + tau * u * 6 );
			float y = cosf( angle ) * ( 9.45f - 7.15f * v );
			float z = sinf( angle ) * ( 9.45f - 2.45f * v );
			return lens( y, z ) + V3{ .25f + .92f * v + .14f * sinf( 16 * v ), 0, 0 };
		} );
		glaze( irisStart, [&]( Vertex& a, float u, float v ) {
			float fleck = .48f + .31f * sinf( tau * u * 29 + v ) + .21f * cosf( tau * u * 13 - v );
			tint( a, oxblood, .77f * fleck + .96f * expf( -85 * sq( v ) ) );
			tint( a, quill, .81f * expf( -66 * sq( v - .69f + .07f * fleck ) ) );
			a.c.w *= ( .5f + fleck ) * sat( 8 * v );
		} );
		grid( abyss, 32, 5, [&]( float u, float v ) {
			float r = 1.06f - 1.055f * v;
			return lens( 2.3f * r * cosf( tau * u ), 7 * r * sinf( tau * u ) ) + V3{ 1.22f + .42f * v, 0, 0 };
		} );
		gem( lens( -3, 4.1f ) + V3{ 1.3f, 0, 0 }, V3{ .44f, 1.58f, .74f }, salt, 9, 5, .36f );
		gem( lens( -5, 2.8f ) + V3{ .94f, 0, 0 }, V3{ .43f, .51f, .46f }, rime, 7, 4 );
		for ( float s : { -1.f, 1.f } ) {
			for ( int j = 0; j < 6; ++j ) {
				float z = -3.3f + j * 1.3f;
				curl( vein, .27f, .045f, lens( 18 * s, z ), lens( 16 * s, z + sinf( 3 * j ) ),
					  lens( 14 * s, z * .6f ) + V3{ 1, 0, 0 }, lens( ( 11 + cosf( j ) ) * s, z * 1.5f ), 6, 4 );
			}
			size_t skin = m.vertices.size();
			grid(
				lid, 34, 10,
				[&]( float u, float v ) {
					float t = s * ( 2 * u - 1 );
					V3 p = rim( t, s );
					V3 q = centre + V3{ 1, 22.6f * t, 17.8f * s * sqrtf( 1.001f - sq( t ) ) + .95f * t };
					float fold = 2.7f * sinf( 4.3f * v ) + .68f * sinf( 16 * v + 1.3f * t );
					return p + ( q - p ) * v + V3{ .55f + fold, 0, s * 1.7f * sinf( 3.1f * v ) };
				},
				false );
			glaze( skin, [&]( Vertex& a, float u, float v ) {
				tint( a, oxblood, .5f + .46f * cosf( 16 * v + u * 2 ) );
				tint( a, niello, sat( 4 * v - 2 ) );
			} );
			grid( s > 0 ? abyss : wet, 6, 32, [&]( float u, float v ) {
				float t = 2 * v - 1;
				V3 p = rim( t, s );
				V3 tangent = unit( rim( t + .0003f, s ) - rim( t - .0003f, s ) );
				V3 axis = unit( simd_cross( tangent, V3{ 1, 0, 0 } ) );
				return p + V3{ .56f, 0, 0 } +
					   ( s > 0 ? .83f : .55f ) *
						   ( cosf( tau * u ) * axis + sinf( tau * u ) * simd_cross( tangent, axis ) );
			} );
			for ( int i = 0; i < 8; ++i ) {
				float t = .26f + i * .095f;
				V3 p = rim( t * s, 1 );
				curl( jet, .59f, .07f, p, p + V3{ 3, 2 * s, 1 }, p + V3{ 5, 4 * s, 2 },
					  p + V3{ 5, s * ( 5 + t ), 4 + 2 * sinf( i ) }, 5, 4 );
			}
		}

		// Opaque opaline glass. The same twisted flutes carry the bright
		// veins through the waist and into the bank of sediment below.
		link = 0;
		constexpr Knot profile[] = {
			{ 27, 24 },		{ 30, 29 },	   { 33, 33 },	   { 37, 35.8f },  { 42, 37.5f },  { 47, 38 },
			{ 52, 37.8f },	{ 57, 36.8f }, { 62, 34.5f },  { 67, 31 },	   { 72, 26.5f },  { 78, 19.6f },
			{ 83, 13.5f },	{ 88, 8.6f },  { 92, 6 },	   { 96, 5 },	   { 100, 5 },	   { 104, 6 },
			{ 109, 9 },		{ 114, 14 },   { 119, 20 },	   { 124, 26 },	   { 129, 30.6f }, { 134, 34 },
			{ 139, 35.8f }, { 144, 36 },   { 149, 35.2f }, { 154, 33.2f }, { 159, 30 },	   { 166, 25 } };
		size_t glass = m.vertices.size();
		constexpr int bands = int( std::size( profile ) ) - 1;
		grid( opal, 60, bands, [&]( float u, float v ) {
			int j = std::min( int( bands * v ), bands - 1 );
			float f = bands * v - j, t = tau * u;
			float z = profile[j].z * ( 1 - f ) + profile[j + 1].z * f;
			float r = profile[j].r * ( 1 - f ) + profile[j + 1].r * f;
			return polar( t, r * ( 1 + .019f * cosf( t * 12 + z * .084f ) ), z );
		} );
		glaze( glass, [&]( Vertex& a, float u, float ) {
			float z = a.p.z, t = tau * u;
			float curlLine = 12 * t + .084f * z;
			float flame = .56f * cosf( 5 * t + .31f * z ) + .44f * sinf( curlLine + cosf( 3 * t ) );
			float tide = z - 56 - 2.1f * sinf( 3 * t ) - 1.6f * cosf( 8 * t );
			tint( a, cobalt, .43f - .36f * flame );
			tint( a, niello, .48f * sq( cosf( .5f * curlLine ) ) );
			tint( a, bronze, sat( .3f - .7f * tide ) );
			tint( a, honey, sat( .2f - .41f * tide ) * ( .53f + .44f * flame ) );
			tint( a, rime, .79f * powf( sat( cosf( curlLine - 1.4f ) ), 5 ) );
			a.c.w = .16f * sat( .5f - .2f * tide );
			a.n.w = .17f + .08f * flame + .12f * sat( .4f - .38f * tide );
		} );
		for ( int k = 0; k < 12; ++k ) {
			float a = tau * ( k + .5f ) / 12;
			curl( k % 3 ? bronze : ormolu, 3.6f, .24f, polar( a, 29, 28 ), polar( a, 42, 36 ),
				  polar( a, 41, 51 ), polar( a, 35, k % 3 ? 59 : 63 ), 9, 5 );
			if ( cosf( a ) < .63f )
				curl( bronze, 3.2f, .4f, polar( a, 28, 166 ), polar( a, 40, 151 ), polar( a, 39, 135 ),
					  polar( a, 31, 128 ), 8, 5 );
		}
		ring( up( 96 ), 5.8f, 5.8f, 1.8f, bronze, false, 18 );
		ring( up( 100 ), 5.8f, 5.8f, 1.1f, ormolu, false, 18 );
		// The exposed stream is collected by a scalloped lip, forward of
		// the glass. An offset spring carries the spout under the dial.
		curl( niello, 4.1f, 3.3f, V3{ 36, 0, 112 }, V3{ 32, 0, 108 }, V3{ 26, 0, 114 }, V3{ 25, 0, 108 } );
		lathe( V3{ 25, 0, 0 }, ormolu, { { 106, 2 }, { 107, 5 }, { 109, 4 }, { 113, 6 }, { 116, 4 } }, 16, 5 );
		lathe( V3{ 25, 0, 0 }, bronze,
			   { { 69, 4 }, { 73, 5 }, { 76, 7.5f }, { 78, 8.5f }, { 79, 8 }, { 78, 7 }, { 74, 4 } }, 20, 6 );
		gem( V3{ 25, 0, 76 }, V3{ 6.9f, 6.9f, 1.9f }, honey, 12, 5 );
		link = 4;
		for ( int j = 0; j < 44; ++j ) {
			float angle = j * 2.4f;
			float r = j < 15 ? .74f : 2.1f + 2 * sq( sinf( angle * 4 ) );
			float z = 73 + ( j < 15 ? j * 3.f : ( j - 15 ) * 1.43f );
			float bead = j < 15 ? 1.14f + .55f * sinf( angle ) : .37f + .48f * sq( cosf( angle ) );
			gem( V3{ 25, 0, 0 } + polar( angle, r, z ), V3{ bead, bead, 1.55f * bead },
				 j % 4	 ? honey
				 : j % 8 ? candle
						 : ormolu,
				 6, 4 );
		}
		link = 0;

		// Pierced cresting and an arcade of pointed windows along the
		// plinth. Stones alternate with bare sockets in the lower register.
		for ( int top = 0; top < 2; ++top ) {
			float z = top ? 161.f : 12.f, r = top ? 46.f : 51.f;
			lathe( up( z ), jet,
				   { { 0, .3f },
					 { 0, r - 5 },
					 { 2, r + 1 },
					 { 4, r + 1 },
					 { 5, r - 2 },
					 { 10, r - 2 },
					 { 11, r },
					 { 13, r },
					 { 15, r - 6 },
					 { 15, .3f } },
				   48 );
			for ( float edge : { 3.f, 12.f } )
				ring( up( z + edge ), r + ( edge < 5 ? 1 : 0 ), r + ( edge < 5 ? 1 : 0 ), 1.36f, ormolu, false,
					  48 );
			for ( int i = 0; i < 16; ++i ) {
				float t = i * tau / 16;
				for ( float s : { -1.f, 1.f } )
					curl( bronze, 1.3f, .65f, polar( t + s * .17f, r + 1, z + 3 ),
						  polar( t + s * .17f, r + .5f, z + 8 ), polar( t + s * .09f, r, z + 9 ),
						  polar( t, r, z + 12 ), 6, 4 );
				if ( top || i % 3 )
					gem( polar( t, r - .2f, z + 7 ), V3{ 2.74f, 2.74f, 3.48f }, i % 4 ? cobalt : lacquer, 7,
						 4 );
				if ( top && i % 2 == 0 )
					lathe( polar( t, r - 5, 0 ), ormolu,
						   { { 174, 3 },
							 { 175, 4 },
							 { 177, 2 },
							 { 178, 2.5f },
							 { i % 4 ? 181.9998f : 180.5f, .2f } },
						   10, 3 );
			}
		}
		for ( float x : { -1.f, 1.f } ) {
			for ( float s : { -1.f, 1.f } ) {
				V3 post{ 29 * x, 33 * s, 0 };
				auto shelf = [&]( float out, float across, float z ) {
					return post + V3{ x * out, s * across, z };
				};
				// Bundled shafts, knops, and cast branches bending away
				// from the glass. Polished ribs rise out of dark grooves.
				size_t shaft = m.vertices.size();
				lathe( post, bronze,
					   { { 25, .4f }, { 25, 8 },	{ 30, 8 },	  { 32, 6 },  { 34, 6.6f },	 { 39, 5 },
						 { 45, 4 },	  { 55, 3.9f }, { 71, 3.3f }, { 84, 3 },  { 88, 4 },	 { 91, 3 },
						 { 97, 5 },	  { 101, 3 },	{ 104, 4 },	  { 106, 3 }, { 126, 3.6f }, { 145, 4 },
						 { 151, 5 },  { 155, 7 },	{ 158, 5 },	  { 160, 8 }, { 164, 8 },	 { 164, .4f } },
					   16, 5 );
				glaze( shaft, [&]( Vertex& a, float u, float v ) {
					float crest = cosf( 5 * tau * u + 1.8f * v );
					tint( a, niello, .75f * sat( -crest ) );
					tint( a, ormolu, .74f * sat( crest ) );
				} );
				for ( float z : { 35.f, 154.f } )
					ring( post + up( z ), 6.5f, 6.5f, 1.08f, ormolu, false, 16 );
				curl( niello, 3.2f, 1.76f, shelf( 0, 0, 32 ), shelf( 6, 23, 63 ), shelf( 5, 7, 63 ),
					  shelf( 0, 0, 99 ), 13, 6 );
				curl( bronze, 1.73f, .46f, shelf( 0, 0, 44 ), shelf( 6, 22, 62 ), shelf( 6, 1, 69 ),
					  shelf( 4, 5, 55 ), 11, 5 );
				curl( bronze, 3.3f, 1.3f, shelf( 0, 0, 150 ), shelf( 3, 8, 123 ), shelf( 3, 12, 118 ),
					  shelf( 0, 0, 98 ), 12, 5 );
				for ( float z : { 36.f, 153.f } ) {
					float rise = z > 100 ? -1.f : 1.f;
					for ( int i = -1; i < 2; ++i ) {
						float turn = i * .94f;
						curl( i ? verdigris : ormolu, 2.2f, .2f, shelf( 5, 0, z ),
							  shelf( 10, turn * 4, z + rise * 5 ), shelf( 12, turn * 7, z + rise * 12 ),
							  shelf( 5, turn * 2, z + rise * ( i ? 14 : 20 ) ), 8, 5 );
					}
				}
				// A clawed foot under each column. The broad underside of
				// the pad establishes contact before the narrow nails curl over.
				lathe( post, niello,
					   { { 0, .3f }, { 0, 7.6f }, { 2, 8.5f }, { 6, 7 }, { 8, 4.8f }, { 11, 7.4f }, { 13, 8 } },
					   16, 5 );
				for ( int i = -1; i < 2; ++i ) {
					float f = i * .88f;
					V3 nail = shelf( 10 - 4 * f, 9 + f * 4, 4 );
					curl( bronze, 3.3f, 1.82f, shelf( 0, 0, 11 ), shelf( 8 - f * 4, 7 + f * 5, 12 ),
						  nail + up( 5 ), nail, 7, 6 );
					curl( ormolu, 1.85f, .2f, nail, nail + V3{ x, s, -1 }, nail + V3{ 1.6f * x, 2 * s, -2 },
						  nail + V3{ x, 1.4f * s, -3.5f }, 5, 5 );
				}
			}
		}

		// The opposed scrolls meet the dial on the front. A twin-lobed
		// winding bow stands proud of the opposite glass shoulder.
		for ( float s : { -1.f, 1.f } ) {
			curl( bronze, 2.9f, .72f, V3{ 29, 33 * s, 155 }, V3{ 47, 31 * s, 164 }, V3{ 44, 14 * s, 159 },
				  V3{ 43, 19 * s, 154 }, 13, 6 );
			curl( ormolu, 2.3f, .38f, V3{ 31, 33 * s, 128 }, V3{ 44, 33 * s, 118 }, V3{ 43, 6 * s, 123 },
				  V3{ 39, 6 * s, 110 }, 12, 6 );
			ring( V3{ -45, 6.8f * s, 140 }, 6.6f, 8.7f, 1.62f, ormolu, true, 18 );
		}
		rod( bronze, V3{ -30, 0, 140 }, V3{ -46, 0, 140 }, 5, 2.5f );
		ring( V3{ -35, 0, 140 }, 11, 11, 2, bronze, true, 24 );
		gem( V3{ -36, 0, 140 }, V3{ 3.2f, 10, 10 }, niello, 16, 7 );
		gem( V3{ -46, 0, 140 }, V3{ 2, 3.2f, 3.2f }, cobalt, 10, 5 );

		// Cool corrosion collects in sheltered pockets. Keep the rubbed
		// high edges and the moving grains clear of the oxide.
		glaze( first, [&]( Vertex& a, float, float ) {
			if ( a.p.w != 33 || a.uv.w == 4 )
				return;
			V3 p = a.p.xyz;
			float fleck = sinf( p.y * .63f + p.x * 1.3f + p.z * .65f ) * cosf( p.z * 1.37f - p.y * .87f );
			float bloom = sinf( p.z * .17f + 1.8f * sinf( .24f * p.x ) + .26f * p.y );
			float stain = .48f * bloom + .29f * fleck - .28f * a.n.z;
			tint( a, verdigris, .79f * sat( ( stain - .21f ) * 1.8f ) );
			a.c.xyz *= .92f + .18f * fleck + .11f * a.n.z;
			a.n.w = std::clamp( a.n.w + .055f * fleck, .19f, .72f );
		} );
	}
	void wreath() {
		// A funeral wreath grown through a jaw. The channels in the outer bone
		// carry the folded skin of the sepals. Keep daylight through the throat.
		const Paint rind( 0x816376, 39, .50f ), livid( 0x3b283e, 39, .53f ), parchment( 0xddb4a2, 39, .44f ),
			withered( 0x445550, 39, .56f ), sinus( 0x541929, 40, .26f ), flesh( 0xae4551, 40, .24f ),
			papilla( 0xe69a81, 40, .22f ), recess( 0x200f20, 40, .31f ),
			tendon( 0xc6967d, 39, .41f, 0, TissueSite::Tendon ), dentine( 0x9a674a, 32, .50f ),
			enamel( 0xece2c9, 32, .26f ), marrow( 0xc7ae88, 32, .46f, 0, TissueSite::Bone ),
			sclera( 0xdecfa8, 40, .16f ), amber( 0xeeba49, 34, .23f, .76f ), coal( 0x120d19, 32, .15f );
		const V3 origin{ 0, 0, 127 }, front{ 1, 0, 0 };
		const auto ray = []( float a ) { return V3{ 0, cosf( a ), sinf( a ) }; };
		const auto tangent = []( float a ) { return V3{ 0, -sinf( a ), cosf( a ) }; };
		const auto sq = []( float x ) { return x * x; };
		const auto sat = []( float x ) { return std::clamp( x, 0.f, 1.f ); };
		const auto hill = [&]( float x, float w ) { return expf( -sq( x / w ) ); };
		const auto stain = [&]( Vertex& p, const Paint& dye, float d ) {
			p.c.xyz += sat( d ) * ( dye.tint - p.c.xyz );
		};
		const auto shade = [&]( size_t start, auto brush ) {
			for ( size_t i = start; i < m.vertices.size(); ++i ) {
				Vertex& p = m.vertices[i];
				brush( p, p.uv.x * tau, p.uv.y );
			}
		};
		// Flattened crescent section. The groove rolls around its shaft,
		// dividing the broad root into two lips before it narrows to a crest.
		const auto spur = [&]( auto path, float base, float tip, int steps ) {
			size_t start = m.vertices.size();
			grid( marrow, 12, steps, [&]( float u, float v ) {
				V3 z = unit( path( v + .001f ) - path( v - .001f ) );
				V3 y = unit( simd_cross( z, front ) ), x = simd_cross( y, z );
				float a = tau * u, s = sinf( a ), r = base * sq( 1 - v ) + tip * v;
				r += .39f * base * sinf( .5f * tau * v );
				float crest = .72f * cosf( a ) + .34f * sq( s + .36f * v );
				return path( v ) + r * ( x * crest + y * ( s + .19f * sinf( 2 * a + v ) ) );
			} );
			shade( start, [&]( Vertex& p, float a, float v ) {
				stain( p, dentine, .65f * sq( 1 - v ) + .46f * sq( cosf( 2 * a + v ) ) );
				stain( p, enamel, .46f * v + .14f * sinf( 6 * a - v ) );
			} );
		};
		// An undercut behind the mouth takes the rotating gum. The thick outer
		// lip folds back over a hollow on either side of the single orbit.
		link = 0;
		auto collar = [&]( float a, float v ) {
			float b = tau * v, c = cosf( b ), f = sinf( b );
			float low = sat( -2 * sinf( a ) - .44f );
			float cheek = sq( .5f + .5f * cosf( 13 * a + .9f * c + 1.1f * sinf( 4 * a ) ) );
			float r = 86 - 18.7f * c + ( 4 * cheek + 3.3f * sinf( 5 * a ) ) * sq( .5f - .5f * c );
			float sulcus = hill( c - .15f, .23f ) + .52f * hill( c + .34f, .16f );
			float x = -16 - f * ( 27 - 10 * low + 6 * cheek - 7 * sulcus );
			x += sq( f ) * ( 1.35f * cosf( 29 * a - b ) + .94f * cosf( 47 * a + b ) );
			return origin + ray( a ) * r + x * front;
		};
		size_t first = m.vertices.size();
		grid( rind, 156, 32, [&]( float u, float v ) { return collar( tau * u, v ); } );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float b = tau * v, c = cosf( b ), f = sinf( b );
			float ridge = .5f + .5f * cosf( 13 * a + .9f * c + 1.1f * sinf( 4 * a ) );
			stain( p, livid, .73f * ( 1 - ridge ) + .72f * hill( c - .15f, .23f ) );
			stain( p, withered, .81f * sat( -c ) );
			stain( p, parchment, .7f * sq( ridge ) * sq( f ) );
			stain( p, sinus, sat( ( c - .58f ) * 3 ) );
			p.uv.z = -.63f * sq( f ) * ridge * sat( sinf( a ) + .66f );
		} );

		// Individual torn sepals, each with a rolled rim, a branching vein,
		// and a raised bony keel. The two absent lower petals expose the foot.
		struct Sepal {
			float angle, length, breadth, curl;
		};
		const Sepal lobes[] = {
			{ .05f, 32, 16, -11 },	{ .44f, 45, 18, 14 },  { .83f, 38, 16, 21 },  { 1.13f, 54, 13, 12 },
			{ 1.42f, 36, 14, 15 },	{ 1.72f, 57, 16, 20 }, { 2.07f, 41, 15, 8 },  { 2.43f, 49, 20, 12 },
			{ 2.83f, 31, 17, 19 },	{ 3.20f, 39, 15, 16 }, { 3.62f, 29, 16, 22 }, { 4.04f, 27, 15, -9 },
			{ 4.32f, 23, 11, -15 }, { 5.09f, 19, 10, 9 },  { 5.47f, 35, 14, 15 }, { 5.90f, 36, 16, 10 } };
		for ( auto l : lobes ) {
			V3 r = ray( l.angle ), t = tangent( l.angle );
			const auto spine = [&]( float v ) {
				float bow = v * ( 1 - v ), x = -14 + ( 69 + 23 * r.z ) * bow - 12 * v;
				return origin + front * x + r * ( 84 + l.length * v ) + t * ( l.curl * v - 24 * bow );
			};
			const auto sepal = [&]( float a, float v ) {
				float w = -sinf( a ), fold = cosf( .43f * tau * v );
				float lamina = .66f + .64f * sinf( .72f * tau * v );
				float width = l.breadth * ( .018f + fold * lamina );
				float rib = .8f * cosf( 8 * w + 3 * v ) + .49f * cosf( 16 * w - 5 * v + l.angle );
				float cupping = 6.8f * sq( w ) + 4.8f * w * ( v - .37f ) + rib;
				float x = fold * ( cupping + cosf( a ) * ( 2.1f + 1.9f * sq( w ) ) ) * sat( 8.1f - 8 * v );
				return spine( v ) + front * x + t * ( width * w );
			};
			first = m.vertices.size();
			grid( withered, 24, 12, [&]( float u, float v ) { return sepal( tau * u, v ); } );
			shade( first, [&]( Vertex& p, float a, float v ) {
				float w = -sinf( a ), edge = sq( sq( w ) );
				float ridge = .5f + .5f * cosf( 8 * w + 3 * v );
				stain( p, rind, .35f + .45f * ridge );
				stain( p, livid, .58f * ( 1 - ridge ) + .39f * v );
				stain( p, papilla, edge * ( .44f + .28f * cosf( 9 * v + l.angle ) ) );
				p.uv.z = .65f * sq( w ) * sinf( .5f * tau * v );
			} );
			spur(
				[&]( float v ) {
					return spine( 1.15f * v ) + front * ( 4 + 6 * v * v ) + t * ( 9 * v * ( v - .7f ) );
				},
				5.2f, .19f, 14 );
			// Follow the actual corrugations. The branch emerges from the
			// side of the keel and shares the membrane's pulse.
			for ( float s : { -1.f, 1.f } ) {
				float span = .48f + .095f * sinf( 9 * l.angle + s );
				auto vessel = [&]( float v ) {
					float a = s * ( .18f + 1.1f * v - .16f * sinf( 5 * v ) );
					return sepal( a, .26f + span * v );
				};
				first = m.vertices.size();
				grid( s > 0 ? tendon : sinus, 6, 12, [&]( float u, float v ) {
					V3 z = unit( vessel( v + .001f ) - vessel( v - .001f ) );
					V3 y = unit( simd_cross( z, front ) ), x = simd_cross( y, z );
					return vessel( v ) + ( .84f - .73f * v ) * ( x * cosf( tau * u ) + y * sinf( tau * u ) );
				} );
				shade( first, [&]( Vertex& p, float, float v ) {
					float w = sinf( .18f + 1.1f * v - .16f * sinf( 5 * v ) );
					p.uv.z = .65f * sq( w ) * sinf( .5f * tau * ( .26f + span * v ) );
				} );
			}
		}

		// The split lower jaw bears on two flared, worn ends. The broad
		// contact patches at z = 0 keep all four motion bearings in model space.
		for ( float s : { -1.f, 1.f } ) {
			first = m.vertices.size();
			grid( marrow, 28, 24, [&]( float u, float v ) {
				float a = tau * u, c = cosf( a ), d = sinf( a );
				float foot = hill( v - .09f, .18f ), joint = hill( v - .84f, .28f );
				float w = 9 + 7 * foot + 10 * joint;
				float lobe = 1 + .1f * cosf( 3 * a + 3 * s * v ) + .074f * sinf( 5 * a - 4 * v );
				lobe *= ( .02f + .98f * sat( 24 * v ) ) * ( 1 - .94f * sq( sat( 4 * v - 3 ) ) );
				float x = -12 + 11 * foot + 8 * v - 7 * v * v * v + c * lobe * ( w + 6 );
				float y = s * ( 19 + 16 * v - 10 * sinf( .5f * tau * v ) ) + d * w * lobe;
				return V3{ x, y, 51 * sat( ( 24 * v - 1 ) / 23 ) };
			} );
			shade( first, [&]( Vertex& p, float a, float v ) {
				float vein = .5f + .5f * sinf( 5 * a - 4 * v );
				stain( p, dentine, .4f * sq( vein ) + .67f * hill( v - .33f, .14f ) );
				stain( p, livid, .88f * sat( 1 - 6 * v ) + .86f * sat( 2 * v - 1 ) );
			} );
			for ( int j = 0; j < 3; ++j ) {
				float y = s * ( 15 + 8 * j );
				curl( j == 1 ? sinus : tendon, 3.35f - .42f * j, .46f, V3{ 1, y + 10 * s, 44 },
					  V3{ 20, y - 3 * s, 29 }, V3{ 7, y - 12 * s, 17 }, V3{ 15, y - 6 * s, 8 }, 12, 7 );
			}
		}

		// The back of the mouth is a twisting, open funnel. One cusp on the
		// right pulls the opening sideways. The inner folds start in the gum
		// valleys and converge on three lobes around the far aperture.
		link = 1;
		const auto palate = [&]( float a, float v ) {
			float t = v * v, b = a + .52f * t;
			float socket = cosf( 23 * a + .84f * sinf( 3 * a ) );
			float seam = cosf( 14 * b - 8 * v + sinf( 2 * a ) );
			float rim = hill( v - .185f, .115f );
			float flap = hill( v - .54f, .18f );
			float r = 72 - 43 * v + rim * ( 2.1f - 1.16f * socket );
			r += ( -6 * cosf( 3 * b + 1.3f ) + 4.8f * sinf( 2 * b ) - 3.8f * seam ) * t;
			r -= flap * ( 3.5f * sq( .5f + .5f * seam ) + 1.72f * sinf( 5 * a ) );
			float x = -23 + rim * ( 12 + 2.5f * socket ) - 34 * t;
			x += flap * ( 2.8f * seam + 1.79f * sinf( 7 * a - 4 * v ) );
			x += 1.7f * sinf( 6 * b - 23 * v ) * v;
			return origin + x * front + r * ray( b ) + V3{ 0, 8 * t, -5 * t };
		};
		first = m.vertices.size();
		grid( flesh, 184, 30, [&]( float u, float v ) { return palate( tau * u, v ); } );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float socket = .5f + .5f * cosf( 23 * a + .84f * sinf( 3 * a ) );
			float seam = .5f + .5f * cosf( 14 * ( a + .52f * v * v ) - 8 * v + sinf( 2 * a ) );
			stain( p, sinus, 1 - socket * hill( v - .2f, .21f ) );
			stain( p, papilla, .57f * socket * hill( v - .22f, .077f ) + .14f * seam );
			stain( p, recess, sat( 1.85f * ( v - .36f ) ) + .26f * ( 1 - seam ) );
			p.c.xyz *= 1 - .65f * sat( 3 * v - 2 );
			p.uv.z = .7f * socket * hill( v - .19f, .14f ) - .92f * seam * hill( v - .59f, .19f );
		} );
		// Fold the free edge around the back so the exit has actual thickness.
		first = m.vertices.size();
		grid( sinus, 184, 12, [&]( float u, float v ) {
			float a = tau * u;
			V3 near = palate( a, 1 ), far = palate( a, 0 );
			float roll = sinf( .5f * tau * v );
			return v == 1 ? far : near + ( far - near ) * v * v + ( 17 * ray( a + .52f ) - 16 * front ) * roll;
		} );
		shade( first, [&]( Vertex& p, float a, float v ) {
			stain( p, livid, .88f * v );
			stain( p, recess, sat( 1 - 6 * v ) );
			float seam = .5f + .5f * cosf( 14 * ( a + .52f ) - 8 + sinf( 2 * a ) );
			p.uv.z = -.92f * seam * hill( .41f, .19f ) * ( 1 - v );
		} );
		// Both rows grow out of the winding folds. Each broad tooth has two
		// unequal cusps and an eroded waist. A few have only a dark root left.
		for ( int row = 0; row < 2; ++row ) {
			int count = row ? 14 : 23;
			for ( int i = 0; i < count; ++i ) {
				float a = tau * i / count;
				a += row ? ( 8 * .54f - sinf( 2 * a ) ) / 14 - .52f * sq( .54f ) : -.84f * sinf( 3 * a ) / 23;
				float v0 = row ? .54f : .21f;
				V3 seat = palate( a, v0 );
				float angle = a + .52f * sq( v0 ), wave = sinf( 2.75f * i + row );
				V3 r = ray( angle ), t = tangent( angle );
				bool broken = row ? i == 6 : i == 3 || i == 9 || i == 20;
				bool doubleCusp = i % 3 == 1 || ( row && !( i % 3 ) );
				float reach = broken ? 5 : ( row ? 13 : 19 ) + 3 * wave + ( i % 5 ? 0 : 8 );
				float width = ( row ? 4.2f : 5.4f ) + .67f * wave;
				if ( !row ) {
					// A separate scalloped collar rises between neighbouring
					// crowns. Roll the free edge inward to a stained sulcus.
					first = m.vertices.size();
					grid( flesh, 14, 8, [&]( float u, float v ) {
						float a0 = tau * u, c = cosf( a0 ), w = sinf( a0 );
						float roll = sinf( .5f * tau * v );
						float lip = 1.11f * roll + .16f * cosf( 3 * a0 + wave );
						float tuck = sq( sat( 4 * v - 3 ) );
						float x = -1.44f + c * ( width + lip ) * ( 1 - .56f * tuck ) + roll + 1.7f * tuck;
						float y = w * ( width + lip - .98f * v ) * ( 1 - .65f * tuck ) + .53f * wave * v;
						float z = -4.6f + v * ( 6.8f + 2.6f * sq( w ) ) + 1.9f * roll - tuck;
						return seat + front * x + t * y - r * z;
					} );
					shade( first, [&]( Vertex& p, float b, float v ) {
						stain( p, papilla, .68f * hill( v - .64f, .14f ) * ( .75f + .25f * cosf( b ) ) );
						stain( p, sinus, .64f * sq( sinf( b ) ) + .67f * ( 1 - v ) );
						stain( p, recess, sat( 5 * v - 4 ) );
						p.uv.z = .65f * sinf( .5f * tau * v );
					} );
				}
				first = m.vertices.size();
				grid( enamel, row ? 10 : 14, row ? 10 : 14, [&]( float u, float v ) {
					float b = tau * u + .28f * wave * v, c = cosf( b ), w = sinf( b );
					float tip = sat( ( v - .68f ) / .32f ), neck = hill( v - .23f, .127f );
					float shoulder = .77f + .24f * sinf( 4.3f * v ) - .19f * neck;
					float side = doubleCusp || broken ? ( 1 - .96f * tip * tip ) : sq( 1 - .88f * v );
					float notch = doubleCusp ? 4.1f * sq( tip ) * c * c * sinf( .5f * tau * tip ) : 0;
					float chip = broken ? 1.25f * sinf( 3 * b + i ) * tip * ( 1 - tip ) : 0;
					float x =
						-2 + ( row ? 11 : 14 ) * v - 6 * v * v + width * c * shoulder * ( 1 - .98f * tip );
					float y = width * w * shoulder * side + ( 4 + 2.3f * wave ) * sq( v );
					return seat + x * front + t * y - r * ( reach * v - notch - 2 + chip );
				} );
				shade( first, [&]( Vertex& p, float b, float v ) {
					float vein = .5f + .5f * sinf( 5 * b + 2.5f * v );
					stain( p, dentine, .81f * hill( v - .29f, .24f ) + .22f * sq( vein ) );
					stain( p, sinus, sat( 1.15f - 4.2f * v ) );
					stain( p, livid, broken ? .74f * v : .14f * sat( 3 * v - 2 ) );
					p.n.w = .22f + .24f * sq( 1 - v ) + .064f * vein;
				} );
			}
		}

		// The sphere alone yaws. The lids return to the surface of the
		// sphere behind the wet margin, maintaining contact through the turn.
		const V3 globe{ 16, 0, 209 };
		constexpr float radius = 17;
		const auto lid = [&]( float a, float v ) {
			float c = cosf( a ), s = sinf( a );
			float y = 15.7f * c, z = 7.7f * s + .96f * sq( s ) - 1.2f + 1.91f * c;
			float span = 1 - sq( 1 - v );
			float brow = sat( 2.3f * s ), hood = .43f + .14f * c;
			float rim = sqrtf( sq( radius ) - y * y - z * z );
			float lidRoll = 1.8f * hill( v - .076f, .045f ) - .66f * hill( v, .029f );
			float frown = 6 * hill( v - hood, .16f ) - 2.7f * hill( v - .265f, .049f );
			float x = rim * ( 1 - v ) - 27 * sq( v ) + lidRoll + brow * frown;
			x += ( 3.4f * sq( c ) + 1.32f * cosf( 10 * a + v ) ) * sinf( .5f * tau * v );
			x += .72f * hill( v - .26f, .15f ) * sinf( 38 * v + 3 * a );
			y += ( 19 + 4.2f * s ) * c * span;
			z += ( 15 + 5 * s ) * s * span + span * ( 4.5f * sq( c ) + 2 * c );
			return globe + V3{ x, y, z };
		};
		link = 0;
		for ( int layer = 0; layer < 2; ++layer ) {
			const auto row = [&]( float v ) { return layer ? .107f + .893f * v : .107f * v; };
			first = m.vertices.size();
			grid( layer ? rind : flesh, 76, layer ? 26 : 6,
				  [&]( float u, float v ) { return lid( tau * u, row( 1 - v ) ); } );
			shade( first, [&]( Vertex& p, float a, float v ) {
				float q = row( 1 - v ), s = sinf( a );
				float crease = hill( q - .258f, .075f );
				stain( p, livid, .82f * crease + .42f * q );
				stain( p, parchment, .79f * hill( q - .53f, .18f ) * sat( s + .45f ) );
				stain( p, papilla, .72f * hill( q - .081f, .027f ) );
				stain( p, sinus, .64f * hill( q, .04f ) );
				p.uv.z = sat( 9 * q - 1 ) * ( 1 - q ) * ( s < 0 ? -.74f : .96f ) * sq( s );
			} );
		}
		for ( float s : { -1.f, 1.f } ) {
			spur(
				[&]( float v ) {
					float a = .25f * tau - s * ( .19f + 1.48f * v );
					return lid( a, .52f + .16f * v ) + front * ( .9f - 5 * v * v ) +
						   V3{ 0, 11 * s, 14 } * v * v * v;
				},
				4.5f, .17f, 19 );
			for ( int j = 0; j < 6; ++j ) {
				float a = tau * .25f - s * ( .61f + .154f * j );
				V3 root = lid( a, .13f );
				curl( livid, .46f, .055f, root, root + V3{ 2, .29f * s, -.95f },
					  root + V3{ 4, 3.8f * s, -.29f }, root + V3{ 4 + .35f * j, 5 * s, 2.1f }, 7, 5 );
			}
		}
		link = 2;
		first = m.vertices.size();
		gem( globe, V3{ radius, radius, radius }, sclera, 48, 26 );
		shade( first, [&]( Vertex& p, float, float ) {
			float y = p.p.y, z = p.p.z - globe.z;
			float fork = sinf( .9f * z + .44f * y + sinf( .77f * y ) );
			stain( p, livid, .46f * sat( ( z - 2 ) * .23f ) );
			stain( p, sinus, sat( ( fabsf( y ) - 8 ) * .11f ) * ( .34f + .27f * sq( fork ) ) );
		} );
		first = m.vertices.size();
		grid( amber, 80, 13, [&]( float u, float v ) {
			float r = 8.85f - 6.24f * v, a = tau * u;
			float x = sqrtf( sq( radius ) - sq( r ) ) + .27f + .23f * v;
			return globe + front * x + r * ray( a );
		} );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float stria = .5f + .5f * cosf( 29 * a + 2 * sinf( a * 8 ) + 1.1f * v );
			float limbus = sat( 1 - 6 * v ) + .63f * hill( 1 - v, .065f );
			stain( p, dentine, .65f * stria * ( 1 - v ) + .53f * hill( v - .66f, .06f ) );
			stain( p, coal, .96f * limbus );
			p.c.w *= ( 1 - limbus ) * ( .42f + .58f * stria );
		} );
		gem( globe + front * 17, V3{ .91f, 2.92f, 2.92f }, coal, 26, 14 );

		// A frenum at each side of the mouth splits into a trailing fold.
		// Keep its root on the transverse axis and curl its edges toward the
		// viewer. The two leaves peel apart in depth on different beats.
		for ( float s : { -1.f, 1.f } ) {
			const V3 root{ -8, 48 * s, 82 };
			link = 0;
			curl( sinus, 5.5f, 8, root, root + V3{ 3, 4 * s, 0 }, root + V3{ 3, 9 * s, -7 },
				  root + V3{ -3, 18 * s, -9 }, 9, 12 );
			link = s < 0 ? 3 : 4;
			const auto frenum = [&]( float a, float v ) {
				float w = sinf( a ), roll = sinf( .5f * tau * v );
				float fold = sinf( 8 * w + 2.3f * v + s ) + .46f * cosf( 11 * w - 4 * v );
				float width = 3.5f + 7.4f * roll + 5 * hill( v - .8f, .14f );
				float tear = sq( .5f + .5f * cosf( 8 * w + s ) );
				float x = 42 * ( 1 - expf( -6 * v ) ) + 5 * sinf( 8 * v + s ) * roll;
				x += ( 2.9f * fold + 5 * sq( w ) ) * v +
					 ( 1.18f + 2 * ( 1 - v ) ) * cosf( a ) * sat( 10.04f - 10 * v );
				float y = -w * width + s * v * ( 32 + 12 * cosf( 5 * v + s ) );
				float z = -( 55 - 3.5f * s ) * v + ( 8 * tear + 6 * w * s ) * v * v * v;
				return root + V3{ x, y, z };
			};
			first = m.vertices.size();
			grid( rind, 32, 26, [&]( float u, float v ) { return frenum( tau * u, v ); } );
			shade( first, [&]( Vertex& p, float a, float v ) {
				float w = sinf( a ), seam = .5f + .5f * sinf( 8 * w + 2.3f * v + s );
				stain( p, livid, .75f * sq( 1 - seam ) );
				stain( p, sinus, .74f * sq( w ) + .81f * sq( 1 - v ) );
				stain( p, parchment, .74f * sq( seam ) * v );
				p.uv.z = .86f * v * sinf( 5 * w + s );
			} );
			for ( int j = -2; j <= 2; ++j ) {
				const float a = .44f * j;
				V3 end = frenum( a, .98f );
				curl( j % 2 ? tendon : flesh, 1.1f, .12f, frenum( a, .81f ), end + front * 3,
					  end + V3{ -2, 4 * s, -5 }, end + V3{ -4, 5 * s, -8 - 2.1f * sinf( a * 6 ) }, 9, 6 );
			}
		}
	}
	void tree() {
		// The widow willow. One half of the face is turning to wood. The
		// other keeps watch through a curtain of fifty long, jointed leaves.
		const Paint rind( 0x50383c, 32, .73f ), split( 0x251a26, 32, .8f ), sapwood( 0xbd976c, 32, .52f ),
			shank( 0xddc5a1, 32, .53f, 0, TissueSite::Bone ), blight( 0x533640, 39, .54f ),
			tendon( 0xc59781, 39, .43f, 0, TissueSite::Tendon ), bast( 0x997160, 39, .5f ),
			wax( 0xd7b89a, 39, .4f ), livid( 0x70444c, 39, .54f ), lining( 0x842438, 40, .2f ),
			vesicle( 0xc64448, 40, .17f ), recess( 0x210c1b, 40, .28f ), film( 0x9d6c61, 40, .19f ),
			moss( 0x454739, 32, .8f ), vein( 0x482c39, 40, .25f, 0, TissueSite::Vessel ),
			irisLight( 0xffbd59, 34, .19f, 1.08f );
		const auto sat = []( float x ) { return std::clamp( x, 0.f, 1.f ); };
		const auto sq = []( float x ) { return x * x; };
		const auto hill = [&]( float x, float r ) { return expf( -sq( x / r ) ); };
		const auto wash = [&]( Vertex& p, const Paint& ink, float w ) {
			p.c.xyz += ( ink.tint - p.c.xyz ) * sat( w );
		};
		const auto shade = [&]( size_t first, auto paint ) {
			for ( size_t k = first; k < m.vertices.size(); k++ ) {
				Vertex& p = m.vertices[k];
				paint( p, tau * p.uv.x, p.uv.y );
			}
		};
		// Sweep a ridged, flattened section. The guide is transverse to
		// the bend, so the flanges can change width without rolling over.
		const auto rail = [&]( Paint paint, int sides, int steps, V3 guide, auto path, auto shape ) {
			grid( paint, sides, steps, [&]( float u, float v ) {
				V3 d = unit( path( v + .002f ) - path( v - .002f ) );
				V3 b = unit( simd_cross( d, guide ) ), a = simd_cross( b, d );
				V3 section = shape( tau * u, v );
				return path( v ) + a * section.x + b * section.y;
			} );
		};

		// Thick twisting sapwood at the back, a trough below the face.
		// The two-fold return of the bark becomes the lips of the cleft.
		link = 0;
		size_t first = m.vertices.size();
		grid( rind, 84, 49, [&]( float u, float v ) {
			float a = tau * u, z = 226 * v;
			float r = 18 + 35 * expf( -z / 22 ) + 9 * hill( z - 157, 42 );
			float stria = a - .38f * sinf( 6 * v ) + .08f * sinf( 6 * a + 9 * v );
			r += 2.9f * sinf( 8 * stria ) - 1.8f * sq( cosf( 9 * stria + 3 * v ) );
			r *= 1 - .975f * sq( sat( ( v - .83f ) / .17f ) );
			float x = -7 - 6 * hill( z - 88, 44 ) - 8 * hill( z - 205, 38 );
			return V3{ x + r * cosf( a ), r * sinf( a ) + 3 * sinf( 9 * v ), z };
		} );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float f = sinf( 8 * ( a - .38f * sinf( 6 * v ) + .08f * sinf( 6 * a + 9 * v ) ) );
			wash( p, sapwood, .46f * sq( sat( f ) ) );
			wash( p, split, .8f * sat( -f ) + .86f * hill( 1 - cosf( a ), .58f ) * hill( v - .44f, .21f ) );
			wash( p, moss, .72f * sat( 1 - 6 * v ) );
		} );

		// Eight broken buttresses. The long lower flanges spread into flat
		// pads at Z=0 while the narrower, exposed roots climb the trunk.
		for ( int i = 0; i < 8; ++i ) {
			float a = ( i + .47f ) * tau / 8 + .14f * sinf( i * 3.7f );
			V3 out = polar( a, 1, 0 ), across = V3{ -out.y, out.x, 0 };
			float length = 65 + 9 * sinf( i * 4.1f ), rise = 65 + 18 * sinf( i * 2.4f );
			const auto root = [&]( float t, float v ) {
				float pad = sat( 16 * v ), w = ( 1 - v ) * ( .056f + .944f * pad ) + .04f;
				float j = hill( v - .38f, .2f );
				float x = 13 + ( length - 13 ) * sq( 1 - v ) + 6 * j;
				float cheek = ( 17 - 5 * v + 5 * j ) * ( 1 + .21f * cosf( 3 * t + 4 * v ) );
				float y = 9 * sinf( v * 6 + i * 1.28f ) * v;
				return V3{ -8, 0, rise * sq( sat( ( 16 * v - 1 ) / 15 ) ) } +
					   out * ( x + w * cheek * cosf( t ) ) + across * ( y + w * ( 13 + j ) * sinf( t ) );
			};
			first = m.vertices.size();
			grid( rind, 16, 16, [&]( float u, float v ) { return root( tau * u, v ); } );
			shade( first, [&]( Vertex& p, float t, float v ) {
				wash( p, sapwood, .67f * sat( cosf( 3 * t + 4 * v ) ) * hill( v - .51f, .32f ) );
				wash( p, moss, .75f * sat( 1 - 3 * v ) );
				wash( p, split, .83f * sat( -sinf( t * 5 + 2 * v ) ) );
			} );
			for ( float s : { -1.f, 1.f } ) {
				V3 knuckle = root( .37f * s, .33f );
				curl( s < 0 ? bast : sapwood, 2.9f, .73f, root( .42f * s, .88f ),
					  root( 1.1f * s, .61f ) + out * 10, knuckle + s * across * 12, root( .6f * s, .22f ), 11,
					  6 );
				curl( bark, 3.2f, .45f, knuckle, knuckle + out * 19 + up( 7 ),
					  out * ( length + 12 ) + s * across * 8 + up( 3 ),
					  out * ( length + 19 ) + s * across * 14 + up( .6f ), 7, 6 );
			}
		}

		// A continuous pleated sternum peels back from the oesophagus.
		// Carry the same asymmetry across the change to the wet material.
		const auto cleft = [&]( float a, float v ) {
			float ca = cosf( a ), sa = sinf( a ), q = sat( ( v - 1 ) * .5f );
			float f = sq( sat( v ) ), span = 1 - .992f * q;
			float flute = cosf( 17 * a + 2 * sinf( 3 * a ) + 2.1f * v );
			float rib = sq( .5f + .5f * cosf( 22 * a + 2 * sinf( 5 * a ) + 4 * q ) );
			float rim = 36 + 3 * sinf( a * 3 - 1 ) + 4 * sa + 1.4f * flute;
			float x = -10 + ( rim + 10 ) * sinf( 1.5707963f * sat( v ) ) + ( 12 - rim ) * q;
			x += 1.8f * sinf( q * 32 + 3 * ca ) * span + 1.8f * rib * hill( q - .38f, .25f );
			float y = ( ( 28 - 12 * f ) * ( 1 - .18f * sa ) + 1.65f * flute * ( 1 - f ) - 2 * rib ) * ca;
			float z = ( 54 - 11 * f ) * sa + 3 * ca + 1.1f * sinf( 5 * a + q );
			return V3{ x, span * ( y - 3 * sa + 1.3f * sinf( 3 * sa + q * 4 ) ), 103 + span * z };
		};
		first = m.vertices.size();
		grid( bast, 96, 10, [&]( float u, float v ) { return cleft( tau * u, v ); } );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float flute = .5f + .5f * cosf( 17 * a + 2 * sinf( 3 * a ) + 2.1f * v );
			wash( p, tendon, sq( flute ) * sat( v * 2 ) );
			wash( p, blight, ( 1 - flute ) * .63f + .8f * sat( 1 - 3 * v ) );
			wash( p, lining, .86f * sat( 6 * v - 5 ) );
			p.uv.z = .82f * sq( sat( ( v - .54f ) / .46f ) ) * cosf( 2 * a );
		} );
		first = m.vertices.size();
		grid( lining, 96, 23, [&]( float u, float v ) { return cleft( tau * u, 1 + 2 * v ); } );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float rib = sq( .5f + .5f * cosf( 22 * a + 2 * sinf( 5 * a ) + 4 * v ) );
			wash( p, vesicle, .95f * rib * hill( v - .1f, .17f ) );
			wash( p, recess, .37f * ( 1 - rib ) + 1.68f * v );
			p.c.xyz *= 1 - .86f * sq( v );
			p.uv.z = .82f * cosf( 2 * a ) * ( 1 - 2 * v ) * ( 1 - v );
		} );
		// Two parted pairs of thin vocal folds per side and their cords.
		for ( float s : { -1.f, 1.f } )
			for ( int j = 0; j < 4; j++ ) {
				float q = .12f + .083f * j;
				V3 a = cleft( s < 0 ? 1.94f : 1.13f, 1 + 2 * q );
				V3 b = cleft( s < 0 ? 4.13f : 5.25f, 1 + 2 * q );
				first = m.vertices.size();
				curl( j % 2 ? film : vesicle, 1.84f - .33f * j, .51f, a, V3{ a.x + 6, s * ( 5.6f + j ), 113 },
					  V3{ b.x + 3, s * ( 11 - j ), 87 }, b, 16, 6 );
				shade( first, [&]( Vertex& p, float, float v ) {
					p.uv.z = s * ( .97f - .14f * j ) * sinf( .5f * tau * v );
				} );
			}
		// A seed suspended by its own wet stalk, with fused lobes and
		// high vessels that enter beneath the folds at the roof.
		const auto seed = [&]( float a, float v ) {
			float r = 2.3f + 4.1f * hill( v - .3f, .19f ) + 1.9f * hill( v - .86f, .13f );
			r *= 1 - .978f * sq( sat( 1 - v * 7 ) );
			r *= 1 + .21f * cosf( 3 * a - 2 * v ) + .13f * cosf( 6 * a + 5 * v );
			return V3{ 27 + 4 * sinf( 3.4f * v ) + r * cosf( a ), -3 * v + 1.4f * sinf( v * 7 ) + r * sinf( a ),
					   96 + 46 * v };
		};
		first = m.vertices.size();
		grid( vesicle, 28, 18, [&]( float u, float v ) { return seed( tau * u, v ); } );
		for ( int j = 0; j < 5; ++j ) {
			float a = .77f * j - 1.6f;
			curl( j % 2 ? film : vein, .87f, .21f, seed( a, .9f ), seed( a - .54f, .48f ) + V3{ 4, 0, 0 },
				  seed( a + .44f, .23f ) + V3{ 3, 0, 0 }, seed( a + .18f, .17f ), 14, 6 );
		}
		shade( first, [&]( Vertex& p, float, float ) {
			float v = sat( ( p.p.z - 96 ) / 46 );
			wash( p, recess, .81f * hill( v - .64f, .18f ) );
			p.uv.z = -.95f * sat( 1.45f - 2 * v );
		} );

		// The pairs share six vertebral shelves at the rear. Their front
		// ends turn up independently into the outside of the split lip.
		const auto rib = [&]( float s, int row, float v ) {
			float a = .703f - .302f * row + .04f * s * sinf( 3.6f * row );
			V3 socket = cleft( s > 0 ? a : .5f * tau - a, .56f );
			V3 back{ -31, 4 * s, 145 - 14.f * row };
			float w = .5f - .5f * cosf( .5f * tau * v );
			float arc = sinf( .5f * tau * v );
			return back + ( socket - back ) * w +
				   V3{ 0, s * ( 26 + 6 * sinf( .72f * row ) ) * arc,
					   -( 4 + row ) * sq( arc ) + 3 * sinf( tau * v ) };
		};
		for ( int row = 0; row < 6; ++row ) {
			float z = 145 - 14.f * row;
			gem( V3{ -28, 0, z }, V3{ 11, 11, 7.4f }, sapwood, 12, 8, .12f * sinf( row ) );
			curl( shank, 5.7f, .33f, V3{ -34, 0, z + 2 }, V3{ -45, 3, z }, V3{ -42, .5f, z - 11 },
				  V3{ -50 - 5 * sinf( row ), -2, z - 15 }, 8, 6 );
			for ( float s : { -1.f, 1.f } ) {
				first = m.vertices.size();
				rail(
					shank, 12, 21, up( 1 ), [&]( float v ) { return rib( s, row, v ); },
					[&]( float a, float v ) {
						float end = hill( v - .13f, .12f ) + hill( v - .88f, .1f );
						float flange = .8f * sinf( a * 2 + 4 * v ) + .34f * cosf( 4 * a - 6 * v );
						return V3{ ( 3.1f + 1.43f * end + flange ) * cosf( a ),
								   ( 2.26f + 1.14f * end + .4f * flange ) * sinf( a ), 0 };
					} );
				shade( first, [&]( Vertex& p, float a, float v ) {
					wash( p, sapwood, .69f * sq( cosf( 2 * a + 2 * v ) ) );
					wash( p, split, .66f * sat( -cosf( a ) ) + .57f * sat( 1 - 6 * v ) );
					wash( p, livid, .93f * sat( 7 * v - 5.4f ) );
				} );
				if ( row == 5 )
					continue;
				// Recess the wall between ridges, leaving a gap at the spine.
				first = m.vertices.size();
				grid(
					blight, 15, 7,
					[&]( float u, float v ) {
						float t = s > 0 ? u : 1 - u;
						float h = .18f + .72f * t + .046f * ( v - .5f );
						float fold = sinf( 25 * t - 3.8f * v + row );
						return rib( s, row, h ) * ( 1 - v ) + rib( s, row + 1, h ) * v -
							   V3{ .28f, s, 0 } * ( 1.27f + ( 2.1f + .7f * fold ) * sinf( .5f * tau * v ) );
					},
					false );
				shade( first, [&]( Vertex& p, float a, float v ) {
					float h = s > 0 ? a / tau : 1 - a / tau;
					float r = sq( sinf( .5f * tau * v ) );
					wash( p, lining, .53f * r );
					wash( p, tendon, .35f * r * sat( sinf( 25 * h - 3.8f * v + row ) ) );
					p.uv.z = .9f * r * ( 2 * h - 1 );
				} );
			}
		}

		// Tilt the entire mask, including the sockets and the tear. The
		// cheek dissolves into the lower lip, with no separate jaw line.
		const auto face = []( float x, float y, float z ) {
			return V3{ x, -2 + .9820042f * y + .1888589f * z, 161 - .1888589f * y + .9820042f * z };
		};
		const auto width = [&]( float h ) {
			return 24.5f + 3 * hill( h - 21, 13 ) - 7 * hill( h + 19, 11 ) - 16 * sq( sat( ( h - 27 ) / 19 ) );
		};
		const auto mask = [&]( float y, float h, float ca ) {
			float side = fabsf( y );
			float orbit = hill( side - 10, 6.5f ) * hill( h - 8, 5 );
			float brow = hill( h - 15 + .24f * side, 3.45f ) * hill( side - 11, 10 );
			float ridge = hill( y - 1, 3 ) * hill( h - 4, 9 );
			float nose = 8 * hill( y - .7f, 3.4f ) * hill( h + 3, 3.4f );
			float cheek = 4.3f * hill( side - 14, 6 ) * hill( h, 6 );
			float fold = .69f * sinf( 1.27f * h + .44f * cosf( y * .21f ) ) * hill( h - 19, 6.2f );
			float grain = sat( .5f + y * .042f + .024f * ( h - 17 ) );
			float wrinkle = sinf( y * .95f + .27f * h + 1.2f * cosf( h * .28f ) );
			float volume =
				-6.6f * orbit + 5.4f * brow + 6 * ridge + nose + cheek + fold + 1.26f * wrinkle * grain;
			volume -= 2 * hill( side - 6 + h * .39f, 1.67f ) * hill( h + 9, 7 );
			float cap = sq( sat( ( h - 17 ) / 29 ) );
			float x = -4 - 9 * cap + ca * ( 40 - 34 * cap - 15 * sq( sat( -h / 18 ) ) );
			return face( x + volume * sat( 1.75f * ca ), y, h );
		};
		const auto skinAt = [&]( float y, float h ) {
			return mask( y, h, sqrtf( sat( 1 - sq( y / width( h ) ) ) ) );
		};
		first = m.vertices.size();
		grid( wax, 96, 46, [&]( float u, float v ) {
			float h = 64 * v - 18, a = tau * u;
			return mask( width( h ) * sinf( a ), h, cosf( a ) );
		} );
		shade( first, [&]( Vertex& p, float a, float v ) {
			float h = 64 * v - 18, y = width( h ) * sinf( a );
			float socket = hill( fabsf( y ) - 10, 7 ) * hill( h - 7, 6.4f );
			float crack = .5f + .5f * sinf( y * .95f + .27f * h + 1.2f * cosf( h * .28f ) );
			float growth = sat( y * .046f + h * .023f - .29f );
			wash( p, livid, .39f * ( 1 - crack ) + .54f * socket + .47f * hill( h + 14, 6 ) );
			wash( p, rind, growth * ( 1.3f - .74f * crack ) + sat( .67f - cosf( a ) ) );
			wash( p, split, .71f * socket + .6f * growth * ( 1 - crack ) );
			p.uv.z = .58f * hill( h + 4, 5 ) * hill( fabsf( y ) - 13, 5 ) * sat( cosf( a ) );
		} );

		for ( float s : { -1.f, 1.f } ) {
			// One eye still admits light. A narrow line of wet tissue
			// survives under the bark that has closed the other.
			const auto orbit = [&]( float a, float r, float surround ) {
				float ca = cosf( a ), sa = sinf( a );
				float y = s * ( 10.4f + ca * ( r * 6.1f + surround * 4.3f ) );
				float h = 8.3f - .17f * ( s * y - 10.4f );
				h += sa * ( r * ( s < 0 ? 3.83f : .39f ) + surround * 5.1f ) * ( 1 - .23f * sq( ca ) );
				float x = 35.2f - 2.75f * sq( r ) - 1.93f * r * ca;
				if ( surround > 0 ) {
					float ridge = 1.8f * hill( surround - .22f, .2f ) * sat( 8 * surround ) +
								  .56f * sinf( 16 * surround );
					x += surround * ( skinAt( y, h ).x - .64f - x ) +
						 ridge * ( 1 - surround ) * ( 1 + .37f * sa );
				}
				return face( x, y, h );
			};
			first = m.vertices.size();
			grid( s < 0 ? film : recess, 40, 6,
				  [&]( float u, float v ) { return orbit( s * tau * u, 1 - .993f * v, 0 ); } );
			shade( first, [&]( Vertex& p, float, float v ) { wash( p, recess, .91f * sat( 1 - 4 * v ) ); } );
			if ( s < 0 ) {
				first = m.vertices.size();
				grid( irisLight, 32, 9, [&]( float u, float v ) {
					float a = tau * u, r = 1 - .986f * v;
					float dy = 3.24f * r * cosf( a ), dz = 3.29f * r * sinf( a );
					float x = 35.4f - 2.75f * ( sq( dy / 6.1f ) + sq( dz / 3.83f ) ) + .316f * dy;
					return face( x, dy - 10.4f, 8.3f + dz + .17f * dy );
				} );
				shade( first, [&]( Vertex& p, float a, float v ) {
					float ink = sat( 9 * ( v - .56f ) ) + sat( 1 - 9 * v );
					wash( p, abyss, ink );
					p.c.w *= ( 1 - ink ) * ( .79f + .21f * cosf( 13 * a ) );
				} );
				gem( face( 35.52f, -9.45f, 9.3f ), V3{ .47f, .65f, .62f }, salt, 8, 5 );
			}
			first = m.vertices.size();
			grid( s > 0 ? bast : tendon, 44, 12,
				  [&]( float u, float v ) { return orbit( -s * tau * u, 1, v ); } );
			shade( first, [&]( Vertex& p, float a, float v ) {
				wash( p, livid, .69f * hill( v - .63f, .16f ) + .34f * sat( s * sinf( a ) ) );
				wash( p, lining, .73f * sat( 1 - 5 * v ) );
				p.uv.z = -.7f * sq( sinf( .5f * tau * v ) ) * sinf( a );
			} );
			// Flared, turned-under nostrils and the grooves from nose to mouth.
			V3 ala = face( 40.4f, .65f + 3.36f * s, -4.75f );
			gem( ala, V3{ 2.92f, 2.77f, 2.24f }, tendon, 14, 7, s * .32f );
			gem( ala + V3{ 2.35f, -.3f * s, -.98f }, V3{ .53f, 1.57f, .85f }, recess, 12, 6, s * .28f );
			curl( bast, 1.29f, .43f, ala, face( 41, s * 8, -6 ), face( 34, s * 12, -13 ), skinAt( s * 14, -14 ),
				  13, 7 );

			// Five crown roots per side. On the blind side two grow down
			// across the socket, then dive beneath the lower cheek.
			for ( int j = 0; j < 5; ++j ) {
				bool over = s > 0 && j < 2;
				float y = s * ( 5 + 3.54f * j );
				V3 end = over ? skinAt( y + 5, -.7f ) : skinAt( y, 13 + 5 * sinf( 2.76f * j ) );
				curl( j % 2 ? rind : sapwood, 4.1f - .38f * j, over ? .43f : 1.31f, V3{ -8, y, 196 + 3.8f * j },
					  face( 32 - 3.f * j, y - s * 13, 49 - 2.f * j ),
					  face( over ? 50 : 45 - 2.f * j, y + 5 * s, over ? 7 : 17 + 1.43f * j ), end, 16, 6 );
			}
		}

		// The dark resin in the seeing eye's inner corner follows the
		// cheek instead of dropping straight through the projecting nose.
		const auto tear = [&]( float v ) {
			float y = -5 - 6 * v + .54f * sinf( 14 * v );
			float h = 8.1f - 19 * v;
			return skinAt( y, h ) + V3{ .28f + 4 * hill( v, .125f ), 0, 0 };
		};
		first = m.vertices.size();
		rail( lining, 7, 18, V3{ 0, 1, 0 }, tear, [&]( float a, float v ) {
			float r = .59f + .85f * hill( v, .15f ) + .72f * hill( v - .92f, .08f );
			return V3{ r * cosf( a ), .89f * r * sinf( a ), 0 };
		} );
		gem( tear( 1 ), V3{ 1.05f, 1.17f, 2.1f }, vesicle, 9, 6 );
		shade( first, [&]( Vertex& p, float, float ) {
			float y = .9820042f * ( p.p.y + 2 ) - .1888589f * ( p.p.z - 161 );
			float h = .1888589f * ( p.p.y + 2 ) + .9820042f * ( p.p.z - 161 );
			p.uv.z =
				.58f * hill( h + 4, 5 ) * hill( fabsf( y ) - 13, 5 ) * sqrtf( sat( 1 - sq( y / width( h ) ) ) );
			wash( p, recess, .46f * sat( ( h + 9 ) / 12 ) );
		} );

		// The front pair leaves an opening around the tilted head. Vary
		// the length of each fall independently of the height of its elbow.
		struct Bough {
			float angle, crest, reach, low, hook;
		};
		constexpr Bough limbs[] = { { .84f, 237, 104, 114, 12 }, { 1.27f, 265, 112, 38, 19 },
									{ 1.72f, 234, 97, 83, 11 },	 { 2.26f, 251, 108, 122, 15 },
									{ 2.9f, 242, 94, 34, 19 },	 { 3.47f, 263, 114, 95, 8 },
									{ 4.03f, 230, 87, 76, 16 },	 { 4.56f, 243, 105, 42, 9 },
									{ 4.99f, 269, 113, 103, 9 }, { 5.46f, 226, 99, 64, 13 } };
		for ( int i = 0; i < 10; ++i ) {
			link = 1 + 4 * i / 10;
			const Bough limb = limbs[i];
			const V3 out = polar( limb.angle, 1, 0 ), across{ -out.y, out.x, 0 };
			const float tilt = i % 2 ? 1.f : -1.f;
			const auto bough = [&]( float v ) {
				float h = 137 + ( limb.crest - 137 ) * ( 1 - sq( v / .715f - 1 ) ) - limb.hook * sq( sq( v ) );
				float r = 7 + ( limb.reach - 7 ) * ( .5f - .5f * cosf( .5f * tau * v ) );
				return out * r + across * ( 11 * tilt * sinf( .5f * tau * v ) ) + up( h );
			};
			first = m.vertices.size();
			rail( rind, 18, 22, across, bough, [&]( float a, float v ) {
				float joint = hill( v - .51f, .096f ), palm = hill( v - .946f, .092f );
				float x = 12 - 7.1f * v + 2.6f * joint;
				float grain = 1 + .18f * cosf( 5 * a - v * 7 ) + .094f * sinf( 3 * a + 8 * v );
				grain *= 1 - .985f * sq( sat( ( v - .957f ) / .043f ) );
				return V3{ ( x + 13 * palm ) * grain * cosf( a ), ( x + 4 * palm ) * grain * sinf( a ), 0 };
			} );
			shade( first, [&]( Vertex& p, float a, float v ) {
				float f = .5f + .5f * cosf( 5 * a - v * 7 );
				wash( p, sapwood, .64f * sq( f ) * hill( v - .62f, .34f ) );
				wash( p, split, .68f * ( 1 - f ) );
				wash( p, livid, .78f * sat( 9 * v - 7.2f ) );
			} );
			// A second cord separates from each bough, rejoins the wrist
			// and sends out a broken fork above the arch.
			for ( float s : { -1.f, 1.f } ) {
				curl( s < 0 ? sapwood : bast, 5.8f, 1.7f, bough( .086f ),
					  bough( .34f ) + across * ( 21 * s ) - out * 17 + up( 39 ),
					  bough( .69f ) + across * ( 18 * s ) + out * 18 + up( 31 ),
					  bough( .95f ) + across * ( 7 * s ), 18, 6 );
				float fork = .54f + .096f * s;
				V3 knot = bough( fork );
				V3 tip =
					knot + out * ( 15 + 13 * s ) + across * ( 11 * s ) + up( 17 + 8 * sinf( 2.7f * i + s ) );
				curl( s > 0 ? rind : sapwood, 4.3f, .16f, knot, knot + up( 17 ) - out * 5,
					  tip - up( 16 ) + across * ( 7 * s ), tip, 13, 7 );
			}
			// Highest spur and lateral spur preserve the old height and
			// outer reach used to frame the rite and compute its contact radius.
			if ( i == 8 || i == 1 ) {
				const V3 root = bough( i == 8 ? .707f : .903f );
				grid( sapwood, 10, 12, [&]( float u, float v ) {
					float a = tau * u, bend = sinf( .5f * tau * v );
					float r = ( .064f + 5.3f * sq( 1 - v ) ) * ( 1 + .21f * cosf( 3 * a + v * 6 ) );
					if ( i == 8 )
						return root * ( 1 - v ) + ( out * 88 + up( 294.74042f ) ) * v +
							   out * ( r * cosf( a ) - 11 * bend ) + across * ( r * sinf( a ) + 6 * bend );
					return root * ( 1 - v ) + ( out * 138.80527f + up( 186 ) ) * v +
						   across * ( r * cosf( a ) + 6 * bend ) + up( r * sinf( a ) + 11 * bend );
				} );
			}

			// The wrist divides into five hanging digits. Their skin is
			// continuous near the palm. Below it each turns into a leaf
			// with two knots, a narrowed stalk and a curling free end.
			const V3 wrist = bough( .946f );
			const auto finger = [&]( int j, float v ) {
				float h = ( wrist.z - limb.low ) * ( 1 - .144f * std::abs( j ) - .05f * sinf( 4 * j + i ) );
				float hook = sq( sat( ( v - .67f ) / .33f ) );
				float r = ( 11 + 3 * cosf( i + 2 * j ) ) * sinf( 3.41f * v ) - limb.hook * hook;
				float y = j * ( 5.94f + 4.4f * sinf( v * 3.75f ) + 3 * v );
				y += 5.17f * sinf( 5.1f * v + .12f * j ) * tilt + 3.73f * hook * sinf( j * 3.8f + i );
				return wrist + out * r + across * y - up( h * v );
			};
			for ( int j = -2; j <= 2; ++j ) {
				float turn = sinf( i * 2 + j * 4.3f );
				first = m.vertices.size();
				rail(
					j == 0	? tendon
					: j % 2 ? livid
							: bast,
					9, 16, across, [&]( float v ) { return finger( j, v ); },
					[&]( float a, float v ) {
						float joint = 1.33f * hill( v - .37f, .069f ) + 1.34f * hill( v - .68f, .07f );
						float w = 3.39f - 2.4f * v + joint;
						float h = 1 - .928f * sq( sat( ( v - .86f ) / .14f ) );
						float blade = ( 2 + turn ) * hill( v - .82f, .098f );
						float ridge = .39f * sinf( a * 3 + turn * 8 * v );
						return V3{ ( w + blade + ridge ) * h * cosf( a ), ( w - .46f + ridge ) * h * sinf( a ),
								   0 };
					} );
				shade( first, [&]( Vertex& p, float a, float v ) {
					float f = sat( .5f + .5f * sinf( 3 * a + turn * 8 * v ) );
					wash( p, rind, .72f * ( 1 - f ) + .57f * sat( 1 - 4 * v ) );
					wash( p, shank, .67f * f * ( hill( v - .36f, .085f ) + hill( v - .68f, .076f ) ) );
					wash( p, ( i + j ) % 3 ? leaf : dried, .45f * sat( 7 * v - 5 ) );
					p.uv.z = .48f * turn * sq( sinf( .5f * tau * v ) ) * sat( 5 * v - 2 );
				} );
				if ( j % 2 == 0 ) {
					// A second, wet seed peels out from under the distal plate.
					first = m.vertices.size();
					grid( j == 0 ? vesicle : film, 8, 8, [&]( float u, float v ) {
						float a = tau * u;
						float r = .09f + ( 2.83f + .62f * turn ) * sinf( .5f * tau * v ) * ( 1.54f - v );
						return finger( j, .8f ) + out * ( 2.94f - 3 * v + r * cosf( a ) ) +
							   across * ( r * sinf( a ) ) + up( v * 13 - 9 );
					} );
					shade( first, [&]( Vertex& p, float a, float v ) {
						wash( p, lining, sq( sinf( 2 * a + 3 * v ) ) * .67f );
						p.uv.z = -.73f * sat( 1 - 1.43f * v );
					} );
				}
				if ( j == 2 )
					continue;
				first = m.vertices.size();
				grid(
					blight, 6, 9,
					[&]( float u, float v ) {
						float fold = sinf( .5f * tau * u );
						float q = v * ( .29f + .049f * turn - .126f * fold );
						float bow = ( -2 + 1.04f * sinf( 12.57f * u + 2 * v ) ) * fold;
						return finger( j, q ) * u + finger( j + 1, q ) * ( 1 - u ) + out * bow;
					},
					false );
				shade( first, [&]( Vertex& p, float a, float v ) {
					float roll = sq( sinf( a * .5f ) );
					wash( p, tendon, .48f * roll + .33f * sq( v ) );
					wash( p, vein, .57f * sat( cosf( 2 * a + 2 * v ) ) );
					p.uv.z = .92f * v * roll * tilt;
				} );
			}
		}
		link = 0;
	}
	void psalm() {
		// The singer has been opened at the bridge of the nose. Each half
		// of the face is a flyleaf. The two eyes never leave their sockets.
		const Paint skin( 0xcdad92, 39, .50f ), pallor( 0xefdec0, 39, .48f ), bruise( 0x593847, 39, .53f ),
			ink( 0x331831, 39, .41f ), blood( 0x873042, 39, .43f ), cover( 0x542037, 39, .49f ),
			sinew( 0xd48e75, 39, .41f, 0, TissueSite::Tendon ), mouth( 0x812236, 40, .24f ),
			fold( 0xe58f80, 40, .21f ), gullet( 0x170f28, 40, .28f ), inkwell( 0x4a365b, 40, .25f ),
			cartilage( 0xe2c998, 38, .46f ), root( 0x8d5643, 38, .57f ), sclera( 0xd6be9e, 40, .16f ),
			honey( 0xffb452, 40, .15f ), pupil( 0x130e18, 40, .12f );
		const V3 X{ 1, 0, 0 };
		const auto sq = []( float x ) { return x * x; };
		const auto sat = []( float x ) { return std::clamp( x, 0.f, 1.f ); };
		const auto hill = [&]( float x, float width ) { return expf( -sq( x / width ) ); };
		const auto stain = [&]( Vertex& p, const Paint& mat, float t ) {
			p.c.xyz += sat( t ) * ( mat.tint - p.c.xyz );
		};
		const auto shade = [&]( size_t start, auto brush ) {
			for ( size_t i = start; i < m.vertices.size(); ++i ) {
				Vertex& p = m.vertices[i];
				brush( p, p.uv.x, p.uv.y );
			}
		};
		// Close the small central ring without collapsing grid normals.
		const auto closeCentre = [&]( size_t start, int sides ) {
			const uint32_t base = uint32_t( start );
			const uint32_t centre = uint32_t( m.vertices.size() );
			Vertex cap{};
			for ( int i = 0; i < sides; ++i ) {
				const Vertex& p = m.vertices[base + i];
				cap.p += p.p;
				cap.n += p.n;
				cap.c += p.c;
				m.indices.insert( m.indices.end(), { centre, base + ( i + 1 ) % sides, base + i } );
			}
			cap.p /= float( sides );
			cap.n /= float( sides );
			cap.n.xyz = unit( cap.n.xyz );
			cap.c /= float( sides );
			cap.uv.w = float( link );
			m.vertices.push_back( cap );
		};
		// A flared head and a twisted groove leading into the thinner,
		// flattened shaft. The local plane follows the path in elevation.
		const auto rib = [&]( auto path, float head, float tip, float depth, int steps ) {
			const size_t first = m.vertices.size();
			grid( cartilage, 12, steps, [&]( float u, float v ) {
				const V3 z = unit( path( v + .001f ) - path( v - .001f ) );
				const V3 y = unit( simd_cross( z, X ) ), x = simd_cross( y, z );
				float a = tau * u, s = sinf( a ), c = cosf( a );
				float r =
					head * ( .52f * sq( 1 - v ) + .43f * ( 1 - sq( v ) ) + .37f * hill( v - .1f, .082f ) ) +
					tip * v;
				float groove = hill( s - .34f * cosf( v * 5 ), .26f );
				return path( v ) + r * ( x * depth * ( c * ( 1 - .34f * groove ) + .24f * sq( s ) ) +
										 y * ( s + .12f * cosf( 3 * a + 4 * v ) ) );
			} );
			shade( first, [&]( Vertex& p, float u, float v ) {
				float score = sinf( tau * u ) - .34f * cosf( v * 5 );
				stain( p, root, .65f * hill( score, .29f ) + .51f * sq( 1 - v ) );
				stain( p, pallor, .65f * v );
				stain( p, ink, .58f * hill( v - .2f, .05f ) );
			} );
		};

		// The binding is a column of vertebrae. Broad bifid processes
		// overlap the disc below on the back of the book.
		link = 0;
		grid( bruise, 24, 60, [&]( float u, float v ) {
			float a = tau * u, r = 4.8f + 2.4f * sinf( .5f * tau * v ) + .77f * cosf( 13 * tau * v );
			return polar( a, r, 21 + 180 * v ) + V3{ 1.2f * sinf( 14 * v ), 0, 0 };
		} );
		for ( int j = 0; j < 13; ++j ) {
			float z = 28 + j * 13.8f, size = .68f + .46f * sinf( tau * ( j + 1 ) / 28 );
			const size_t start = m.vertices.size();
			grid( cartilage, 22, 8, [&]( float u, float v ) {
				float a = tau * u, c = cosf( a ), s = sinf( a );
				float rim = hill( v - .17f, .13f ) + hill( v - .81f, .16f );
				float r = size * ( 8.6f + 3 * rim + 1.4f * cosf( 4 * a ) ) *
						  ( .28f + .72f * sat( 8 * v ) * sat( 8 - 8 * v ) );
				float fork = sat( -c ) * hill( std::abs( s ) - .33f, .26f ) * sinf( .5f * tau * v );
				return V3{ -1 + c * r - 12 * fork, s * r,
						   z + 13.1f * ( v - .5f ) - 8 * fork + 1.5f * sinf( 3 * a ) };
			} );
			shade( start, [&]( Vertex& p, float u, float v ) {
				stain( p, root, .8f * hill( v - .49f, .22f ) + .18f * sinf( u * tau * 4 + j ) );
				stain( p, ink, sat( 12 * std::abs( v - .5f ) - 4.3f ) );
			} );
		}

		// Look down a narrow, skewed glottis. The false folds roll over
		// the pale inner folds. The dark cleft sits behind both pairs.
		const auto throat = [&]( float a, float v ) {
			float c = cosf( a ), s = sinf( a ), r = .007f + .993f * v;
			float wall = sq( c ) * ( 1 + .25f * s );
			float depth = 23 + 11 * hill( v - .31f, .131f ) + 9 * hill( v - .65f, .16f ) - 19 * sq( sq( v ) );
			float furrow = sinf( 22 * a + 3 * v ) * ( .55f + .34f * sinf( 3 * a ) );
			float z = r * s * ( 63 - 4 * s ) + 2.4f * c * r;
			return V3{ depth + wall * furrow * v + 3 * s * r,
					   c * r * ( 17 + 3 * s + 2 * cosf( 2 * a ) ) + 1.7f * sinf( z * .059f ), 118 + z };
		};
		size_t first = m.vertices.size();
		grid( inkwell, 64, 32, [&]( float u, float v ) { return throat( -tau * u, v ); } );
		closeCentre( first, 64 );
		shade( first, [&]( Vertex& p, float u, float v ) {
			float a = -tau * u, c = cosf( a );
			stain( p, gullet, sat( 3.15f - v * 12 ) + .52f * hill( v - .47f, .086f ) );
			stain( p, fold, .72f * hill( v - .65f, .11f ) * ( .8f + .2f * cosf( 22 * a + 3 * v ) ) );
			stain( p, pallor, .91f * hill( v - .31f, .053f ) * sq( c ) );
			stain( p, bruise, sat( 6 * v - 5 ) );
			p.uv.z =
				sq( c ) * ( .93f * hill( v - .31f, .17f ) - .72f * hill( v - .65f, .13f ) ) * sat( 8 - 8 * v );
		} );

		for ( float s : { -1.f, 1.f } ) {
			const auto point = [s]( float x, float y, float z ) { return V3{ x, s * y, z }; };
			// The thyroid horns clasp the moving roots. Keep the entire
			// cartilaginous frame on the stationary side of the joint.
			rib(
				[&]( float v ) {
					return point( 7 + 19 * sinf( v * 3.04f ), 4 + 12 * sinf( v * 2.81f ) + 4 * v,
								  51 + 132 * v + 4 * s * v );
				},
				6.8f, 1.35f, 1.03f, 28 );
			for ( int j = 0; j < 5; ++j ) {
				float z = 33 + 6.8f * j;
				rib(
					[&]( float v ) {
						return point( 11 * cosf( 3.03f * v ), 1 + ( 8.5f + j ) * sinf( 3.02f * v ), z + 4 * v );
					},
					2.8f, 1.4f, .73f, 10 );
			}

			// The leaves share a warped sheet in material centimetres.
			// Pull the head and tail into irregular points at the fore edge.
			const float eyeZ = 147 + s * 2.5f;
			const auto sheet = [&]( float y, float z ) {
				float w = y / 86, h = ( z - 50 ) / 140;
				float free = sq( sq( w ) );
				float edge = sq( 2 * h - 1 );
				float turn = 2.7f * w + .017f * z + s;
				float tear = 3.3f * sinf( 17 * w + s ) + 1.05f * sinf( 43 * w ) -
							 5 * hill( w - .74f - .045f * s, .068f );
				float height = 8 * sinf( 4.1f * w ) - 5 * w + 2.4f * s * w;
				return point( 17 * w + 9 * sinf( 3.5f * w ) + 4 * w * sinf( turn ) +
								  2 * free * sinf( z * .119f ),
							  y + free * ( .8f * sinf( z * .144f ) + .19f * sinf( z * .47f ) ),
							  z + edge * ( height + tear * w ) + 2 * w * edge * s );
			};
			const auto surface = [&]( float y, float z ) {
				float r = hill( y - 46, 24 );
				float brow = z - eyeZ - 14 - .13f * ( y - 40 ) + .008f * sq( y - 43 );
				float nasal = hill( y - 16 - .049f * ( 140 - z ), 8.3f ) * hill( z - 143, 28 );
				float cheek = hill( y - 48, 18 ) * hill( z - 124 + .24f * ( 46 - y ), 12 );
				float temple = hill( y - 70, 9 ) * hill( z - eyeZ, 22 );
				float arch =
					9.1f * hill( brow, 6.1f ) + 3.5f * hill( brow - 11, 9 ) - 3 * hill( brow + 7, 2.7f );
				float crease = sinf( .64f * brow + y * .075f ) * hill( brow - 15, 9 );
				float stave = z + .27f * y + 5 * sinf( .062f * y ) + .65f * sinf( .11f * z + s );
				float tissue = 1.6f * sinf( tau * stave / 10.4f ) + .47f * sinf( tau * stave / 5.2f );
				float lift = 6 + r * ( arch + crease ) + 13 * nasal + 7.8f * cheek - 4 * temple +
							 tissue * hill( z - 86, 29 );
				float edge =
					sat( y / 12 ) * sat( ( 86 - y ) / 11 ) * sat( ( z - 50 ) / 9 ) * sat( ( 190 - z ) / 10 );
				return sheet( y, z ) + X * ( lift * edge );
			};
			link = s < 0 ? 1 : 2;
			// Two faces and three returned edges of the heavy cover. The
			// folded rear skin is stretched around the projecting scapula.
			const auto board = [&]( float w, float h, float d ) {
				float crown = hill( w - .75f, .25f ) * hill( h - .76f, .18f );
				float stria = sinf( 25 * w + 11 * h ) + .51f * sinf( 13 * w - 32 * h );
				float shoulder = 6 * crown + 2.3f * stria * w * ( 1 - w );
				float rim = 2.9f * hill( w - .94f, .056f ) + 1.7f * hill( std::abs( 2 * h - 1 ) - .91f, .067f );
				return sheet( 86 * w, 50 + 140 * h ) + point( -62 * w - ( 2 + shoulder + rim ) * d, 3.4f * w,
															  ( 2 * h - 1 ) * ( 5 + 9 * crown ) );
			};
			for ( float d : { -1.f, 1.f } ) {
				first = m.vertices.size();
				grid(
					cover, 32, 30, [&]( float u, float v ) { return board( s * d < 0 ? u : 1 - u, v, d ); },
					false );
				shade( first, [&]( Vertex& p, float u, float v ) {
					float w = s * d < 0 ? u : 1 - u;
					float welt = hill( w - .94f, .061f ) + hill( std::abs( 2 * v - 1 ) - .91f, .07f );
					stain( p, ink, .82f * ( 1 - w ) + .29f * sinf( 25 * w + 11 * v ) );
					stain( p, sinew, .46f * welt );
					stain( p, blood, .53f * sq( sinf( 11 * w - 13 * v ) ) );
				} );
			}
			grid( bruise, 4, 30, [&]( float u, float v ) { return board( 1, v, s * ( 2 * u - 1 ) ); }, false );
			for ( float end : { -1.f, 1.f } )
				grid(
					sinew, 32, 4,
					[&]( float u, float v ) {
						return board( end * s < 0 ? 1 - u : u, .5f + .5f * end, 2 * v - 1 );
					},
					false );
			for ( int j = 0; j < 5; ++j ) {
				float h = .19f + .161f * j;
				rib(
					[&]( float v ) {
						float w = .06f + v * ( .83f + .055f * sinf( 4 * j + s ) );
						float t = h + ( .05f + .015f * j ) * sinf( 3.1f * v ) - .11f * sq( v );
						return board( w, t, 1 ) - X * ( 2.3f * sinf( 3.3f * v ) - .91f );
					},
					5.6f - .35f * j, .19f, .78f, 21 );
			}
			// A dislocated, hooked shoulder rises through each top corner.
			// These hooks move with the covers ahead of the two eyes.
			for ( int j = 0; j < 2; ++j ) {
				const V3 seat = board( .77f + .14f * j, .66f - .05f * j, 1 );
				float span = j ? 58 + 5 * s : 74 - 6 * s;
				const auto crest = [&]( float v ) {
					return seat + point( -14 * sinf( 3.4f * v ) + 12 * sq( v ),
										 ( j ? 15 : 9 ) * sinf( 3.1f * v ) - 12 * sq( v ), span * v );
				};
				rib( crest, j ? 5.2f : 7.6f, .27f, .72f, 24 );
				curl( blood, 2.f, .27f, seat, crest( .25f ) + point( 2, 7, 1 ),
					  crest( .6f ) + point( 0, 2, -3 ), crest( .9f ), 16, 7 );
			}

			// Separate deckled leaves span the space between the cover and
			// the face. Stagger their tips to keep both page packs visible.
			for ( int j = 0; j < 4; ++j ) {
				link = ( s < 0 ? 1 : 2 ) + ( j < 2 ? 0 : 2 );
				const auto leafPoint = [&]( float w, float h ) {
					float fringe = 2.5f * sinf( 26 * h + j + s ) + 1.7f * cosf( 38 * h - j );
					return sheet( 86 * w, 50 + 140 * h ) +
						   point( w * ( -52 + j * 13 + 2 * sinf( 17 * h + 4 * w + j ) ),
								  w * ( 2.4f - .7f * j ) + sq( sq( w ) ) * fringe,
								  w * ( 2.7f * sinf( 5 * w + j ) + 1.7f * sinf( 13 * w + 4 * h + s ) ) );
				};
				first = m.vertices.size();
				grid(
					j % 2 ? sinew : bruise, 20, 18,
					[&]( float u, float v ) { return leafPoint( s < 0 ? 1 - u : u, v ); }, false );
				shade( first, [&]( Vertex& p, float u, float v ) {
					float w = s < 0 ? 1 - u : u;
					stain( p, skin, .52f * w + .14f * sinf( 33 * v + j ) );
					stain( p, blood, .66f * sat( 12 * w - 11 ) );
					p.uv.z = ( j % 2 ? -.58f : .66f ) * ( 4 * w * ( 1 - w ) ) * ( 4 * v * ( 1 - v ) );
				} );
				grid( j % 2 ? blood : sinew, 6, 18, [&]( float u, float v ) {
					return leafPoint( 1, v ) + polar( tau * u, .63f + .26f * sinf( 13 * v + j ), 0 );
				} );
			}
			link = s < 0 ? 3 : 4;
			// One annulus runs from the wet eyelid margin all the way to
			// the corners. The globe is a recessed cap bounded by that rim.
			const auto margin = [&]( float a ) {
				float c = cosf( a ), t = sinf( a );
				float outer = 18.5f * c, height = ( 8.4f + 1.1f * s ) * t * ( .67f + .33f * std::abs( t ) ) +
												  1.65f * sq( t ) + 3.5f * c + .75f * sinf( 3 * a );
				return V2{ outer, height };
			};
			const auto edge = [&]( float a ) {
				float c = cosf( a ), t = sinf( a ), reach = 1 / std::max( std::abs( c ), std::abs( t ) );
				return V2{ 43 + 43 * c * reach, eyeZ + ( t > 0 ? 190 - eyeZ : eyeZ - 50 ) * t * reach };
			};
			const auto cap = [&]( V2 q ) {
				return point( 16.5f + sqrtf( std::max( .1f, 22 * 22 - simd_dot( q, q ) ) ), 43 + q.x,
							  eyeZ + q.y );
			};
			const auto face = [&]( float a, float v ) {
				const V2 rim = margin( a );
				const V2 corner = edge( a ) - V2{ 43, eyeZ };
				float r = v * ( .45f + .55f * v );
				const V2 q = rim + ( corner - rim ) * r;
				float d = simd_length( q - rim );
				const V3 leaf = surface( 43 + q.x, eyeZ + q.y );
				const V3 lip = cap( rim ) + point( .23f, q.x - rim.x, q.y - rim.y );
				float blend = sat( d * .084f );
				float pad = 2.3f * hill( d - 2.5f, 1.9f ) - 2 * hill( d - 6, 1.42f );
				float furrows = ( .87f * hill( d - 9.3f, 2 ) + .71f * hill( d - 13.5f, 1.7f ) ) * sinf( a );
				return lip + blend * ( leaf - lip ) + X * ( pad + furrows ) * sat( 6 - 6 * v );
			};
			first = m.vertices.size();
			grid( skin, 96, 36, [&]( float u, float v ) { return face( -s * tau * u, v ); } );
			shade( first, [&]( Vertex& p, float u, float v ) {
				float a = -s * tau * u;
				float d = simd_distance( p.p.yz, face( a, 0 ).yz );
				float y = s * p.p.y, z = p.p.z;
				float streak = .52f + .48f * sinf( .59f * y + .18f * z + 3 * sinf( z * .083f + s ) );
				float temple = hill( y - 71, 8 ) * hill( z - eyeZ, 34 );
				stain( p, bruise, .65f * temple + .64f * hill( y - 9, 12 ) + .67f * hill( d - 6, 5 ) );
				stain( p, pallor, .43f * hill( d - 2.6f, 1.2f ) + .38f * streak * hill( z - 165, 28 ) );
				stain( p, blood, .62f * hill( d, 2 ) + .45f * hill( v - .97f, .043f ) + .17f * sq( streak ) );
				stain( p, ink, .84f * hill( d - 5.9f, 1.1f ) + .63f * hill( z - eyeZ, 3 ) * temple );
				p.uv.z = ( .81f * hill( d - 2.7f, 2.6f ) - .73f * hill( d - 9, 4.1f ) ) * sat( d * .72f ) *
						 sat( 9 - 9 * v );
			} );
			// Light catches a narrow return below the upper lid. Its inner
			// lip passes just behind the globe, hiding the end of the cap.
			grid( fold, 96, 4, [&]( float u, float v ) {
				float a = -s * tau * u;
				V2 q = margin( a );
				return face( a, 0 ) + point( -.97f * ( 1 - v ) + .43f * sinf( .5f * tau * v ),
											 -.044f * q.x * ( 1 - v ), -.056f * q.y * ( 1 - v ) );
			} );
			first = m.vertices.size();
			grid( sclera, 96, 20, [&]( float u, float v ) {
				V2 q = margin( -s * tau * u ) * ( .006f + 1.001f * v );
				float r = simd_length( q + V2{ 2.2f, .83f } );
				return cap( q ) + X * ( .83f * hill( r, 4.5f ) );
			} );
			closeCentre( first, 96 );
			shade( first, [&]( Vertex& p, float u, float v ) {
				float y = s * p.p.y - 40.8f, z = p.p.z - eyeZ + .83f;
				float a = atan2f( z, y ), r = sqrtf( y * y + z * z );
				float ray = .48f + .31f * sinf( 27 * a + .37f * r ) + .21f * sinf( 13 * a - r );
				stain( p, blood, .38f * sq( v ) + .52f * hill( v - 1, .094f ) );
				stain( p, bruise, hill( r - 6, .79f ) );
				stain( p, honey, sat( ( 6.1f - r ) * 1.5f ) * ( .68f + .32f * ray ) );
				p.c.xyz *= 1 - .49f * hill( r - 4.7f, 1.34f ) * ray;
				float aperture = sat( ( 2.67f - sqrtf( sq( y * 1.48f ) + sq( z * .75f ) ) ) * 1.9f );
				stain( p, pupil, aperture );
				p.c.w = .61f * hill( r - 3.7f, 1.34f ) * ( 1 - aperture ) * ( .59f + ray * .41f );
				p.n.w = .13f + .07f * sq( v ) + .01f * cosf( 9 * tau * u );
			} );

			// The back of the eye leaf terminates at the same deckled
			// perimeter. Curl the skin over it to expose the darker edge.
			const auto reverseLeaf = [&]( float a, float v ) {
				V2 q = V2{ 43, eyeZ } + ( edge( a ) - V2{ 43, eyeZ } ) * ( .013f + .987f * v );
				return sheet( q.x, q.y ) - X * ( 2.35f + 2.8f * hill( v, .67f ) );
			};
			first = m.vertices.size();
			grid( bruise, 96, 7, [&]( float u, float v ) { return reverseLeaf( s * tau * u, v ); } );
			closeCentre( first, 96 );
			grid( blood, 96, 4, [&]( float u, float v ) {
				float a = -s * tau * u;
				V3 p = face( a, 1 ), q = reverseLeaf( a, 1 );
				return p + ( q - p ) * v + point( 0, cosf( a ), sinf( a ) ) * ( .56f * sinf( .5f * tau * v ) );
			} );
			// The broken superior rim turns into a forehead crease. The
			// lesser arches wrap the outer corner rather than crossing it.
			for ( int j = 0; j < 3; ++j ) {
				const auto arch = [&]( float v ) {
					float y = 13 + 63 * v - 3 * j;
					float z = eyeZ + 14 + .13f * ( y - 40 ) - .008f * sq( y - 43 ) + 5.1f * j;
					return surface( y, z ) + X * ( 3.5f * sinf( v * 3.06f ) - 1.47f );
				};
				rib( arch, j ? 1.9f : 4.3f, .16f, .82f, 23 );
			}

			// The lines of the score grow from the split jaw. Each line
			// carries different marks that fork into the dermis. The final
			// line stops halfway across one leaf.
			for ( int j = 0; j < 6; ++j ) {
				float span = j == 5 && s > 0 ? 35.f : 65.f + 2.3f * sinf( 4 * j + s );
				const auto stave = [&]( float v, float rise ) {
					float y = 11 + v * span;
					float z = 123 - j * 10.4f - .27f * y - 5 * sinf( .062f * y ) + rise;
					return surface( y, z );
				};
				rib( [&]( float v ) { return stave( v, 0 ) + X * ( 2.1f * sinf( 3.1f * v ) - .95f ); }, 3.6f,
					 .22f, .82f, 24 );
				int marks = span < 40 ? 3 : 6;
				for ( int k = 0; k < marks; ++k ) {
					float t = ( .27f + .69f * k / marks );
					float bend = sinf( 7 * j + k * 4.4f + s );
					float length = 4.9f + 2.7f * bend;
					grid( j == 0 ? blood : ink, 7, 8, [&]( float u, float v ) {
						float a = tau * u;
						float w = t + ( 2.6f * v + 1.6f * bend * sinf( 4 * v ) ) / span;
						float r = .16f + 1.76f * hill( v - .27f, .23f ) + .35f * ( 1 - v );
						return stave( w, 1 + length * v ) +
							   point( 1.01f + .72f * r * cosf( a ) - 1.2f * sq( sq( v ) ), s * r * sinf( a ),
									  -.41f * r * sinf( a ) );
					} );
				}
			}
			// A torn strip of tongue marks the place. Fold the ventral
			// seam underneath. Only one bifid tip reaches the paving.
			float place = 48 + 7 * s;
			const V3 seat = surface( place, 58 ) - X * 2;
			const auto tongue = [&]( float u, float v ) {
				float a = -s * tau * u, c = cosf( a ), w = sinf( a );
				float width = 7.6f - 3 * v + 2 * sinf( 5 * v + .35f );
				float bow = 6 * sinf( 6 * v ) + 12 * v;
				float crease = 1.2f * sq( w ) - .98f * hill( w, .21f ) + .46f * sinf( 11 * w + 6 * v );
				float tip = sq( sq( v ) ), split = 8 * hill( w, .26f ) + 5 * sq( w - .34f );
				float z = ( 1 - v ) * seat.z + v * ( 4 + 4 * s ) + tip * split;
				return point( seat.x + bow + crease + c * ( 2.25f - 1.84f * v ) + 3 * w * sinf( 6 * v ),
							  place + w * width + 9 * v + 4 * sinf( 4 * v ) * v, z );
			};
			first = m.vertices.size();
			grid( mouth, 24, 24, tongue );
			shade( first, [&]( Vertex& p, float u, float v ) {
				float w = sinf( tau * u );
				stain( p, fold, .66f * sq( w ) + .24f * sinf( 13 * w + 3 * v ) );
				stain( p, gullet, .56f * hill( w, .15f ) + .57f * sq( v ) );
				p.uv.z = .74f * sinf( .5f * tau * v ) * cosf( tau * u ) * sat( 8 - 8 * v );
			} );
			for ( float k : { -.16f, 0.f, .16f } ) {
				const V3 base = tongue( k, .057f );
				curl( blood, 1.42f, .14f, base, base + point( 11, 0, -8 ), tongue( k, .45f ) + point( 6, 0, 5 ),
					  tongue( k, .77f ), 14, 6 );
			}
		}
		link = 0;
	}
	void seraph() {
		// A funerary choir figure suspended upside down. The broken thorax
		// holds the high pair of wings. Their pale edges clear the still pairs.
		const Paint china( 0xe3d5bf, 32, .36f ), bruise( 0x523240, 32, .57f ), wine( 0x6c1724, 32, .33f ),
			mourning( 0x40334a, 36, .69f ), marrow( 0x946956, 32, .58f, 0, TissueSite::Marrow ),
			slate( 0x706476, 32, .43f ), fallow( 0xb9aca6, 32, .53f ), ruby( 0xb6172e, 32, .19f, .23f ),
			wick( 0xff653e, 34, .27f, .96f );
		const auto sq = []( float x ) { return x * x; };
		const auto tint = []( Vertex& v, const Paint& p, float t ) {
			v.c.xyz += std::clamp( t, 0.f, 1.f ) * ( p.tint - v.c.xyz );
		};
		const auto bend = []( V3 a, V3 b, V3 c, V3 d, float t ) {
			float f = 1 - t;
			return a * ( f * f * f ) + b * ( 3 * f * f * t ) + c * ( 3 * f * t * t ) + d * ( t * t * t );
		};

		// Carve both vanes around one shaft. A fluted ridge, biased section
		// and torn trailing edge replace the round section of the wing bone.
		auto feather = [&]( V3 a, V3 b, V3 c, V3 d, float width, float handed, Paint enamel, int index,
							bool covert ) {
			auto vane = [&]( float u, float t ) {
				V3 centre = bend( a, b, c, d, t );
				V3 tangent = ( b - a ) * sq( 1 - t ) + ( c - b ) * ( 2 * t * ( 1 - t ) ) + ( d - c ) * sq( t );
				V3 across = unit( pt( 0, tangent.z, -tangent.y ) );
				float w = sinf( tau * u ), x = cosf( tau * u );
				float shape = .033f + powf( std::max( 0.f, t * ( 1 - t ) ), covert ? .44f : .68f ) *
										  ( covert ? 1.82f : 2.43f ) * ( .76f + .57f * t );
				float barb = t - handed * w * .086f;
				float chip = expf( -sq( ( barb - .58f - .035f * ( index % 4 ) ) / .035f ) ) +
							 .63f * expf( -sq( ( barb - .79f ) / .031f ) );
				float edge = w * ( 1 - handed * .21f * w ) * ( 1 - ( covert ? .08f : .37f ) * chip * sq( w ) );
				float ridge = x * ( .165f + .079f * sq( x ) + .104f * expf( -24 * sq( w ) ) );
				float twist = w * ( .16f * handed + .29f * sinf( index + 3.9f * t ) );
				return centre + width * shape * ( across * edge + pt( ridge + twist - .15f * sq( w ), 0, 0 ) );
			};
			size_t first = m.vertices.size();
			grid( enamel, covert ? 8 : 12, covert ? 9 : 16, vane );
			for ( size_t k = first; k < m.vertices.size(); ++k ) {
				auto& v = m.vertices[k];
				float w = sinf( tau * v.uv.x ), t = v.uv.y;
				float score = .5f + .5f * cosf( tau * ( 6 * t - .54f * std::abs( w ) ) + index );
				v.c.xyz *= .8f + .18f * score + .12f * w;
				tint( v, jet, .84f * sq( 1 - t ) + .47f * sq( sq( w ) ) );
				tint( v, marrow, .38f * expf( -sq( ( t - .34f ) * 6 ) ) );
				tint( v, ivory, .69f * sq( t ) );
			}
			if ( !covert ) {
				grid( index % 3 ? brass : gilt, 4, 12, [&]( float u, float t ) {
					float h = .04f + .90f * t;
					return vane( 0, h ) + ( .79f - .65f * t ) * pt( cosf( tau * u ), 0, 0 ) +
						   ( .71f - .60f * t ) * sinf( tau * u ) * unit( pt( 0, d.z - a.z, a.y - d.y ) );
				} );
			}
		};

		// Explicit unequal primary lengths leave a cleft above the heart,
		// a dark slot below each high wing and daylight outside the nimbus.
		// The longest two tips retain the bind radius and height used by Procession.
		const V3 tips[][8] = { { { -30, 120, 123 },
								 { -18, 136, 102 },
								 { -8, 130, 77 },
								 { -21, 129, 63 },
								 { -12, 117, 40 },
								 { 2, 103, 34 },
								 { 8, 91, 14 },
								 { 14, 76, 30 } },
							   { { -29, 119, 260 },
								 { -34, 135, 243 },
								 { -23, 146.6214f, 221 },
								 { -10, 144, 204 },
								 { -19, 138, 187 },
								 { -24, 140, 159 },
								 { -26, 124, 150 },
								 { -11, 109, 138 } },
							   { { -22, 23, 357 },
								 { -15, 44, 381.713f },
								 { -29, 64, 367 },
								 { -13, 86, 362 },
								 { 2, 96, 345 },
								 { -9, 107, 321 },
								 { -17, 114, 309 },
								 { -22, 103, 281 } } };
		for ( float s : { -1.f, 1.f } ) {
			auto side = [s]( float x, float y, float z ) { return pt( x, s * y, z ); };
			for ( int tier = 0; tier < 3; ++tier ) {
				bool high = tier == 2, low = tier == 0;
				link = high ? ( s < 0 ? 1 : 2 ) : 0;
				V3 a = side( -14 + 11 * tier, 16, 133 + 33 * tier );
				V3 b = high ? side( 16, 23, 240 ) : low ? side( -9, 55, 150 ) : side( 0, 53, 159 );
				V3 c = high ? side( -9, 61, 231 ) : low ? side( 5, 75, 104 ) : side( -18, 64, 214 );
				V3 d = high ? side( -13, 58, 281 ) : low ? side( -5, 91, 88 ) : side( -17, 97, 205 );
				auto arm = [&]( float t ) { return bend( a, b, c, d, t ); };
				curl( marrow, 10, 5.6f, a, b, c, d, 15, 9 );
				curl( bone, 5.4f, 2, a + pt( 6, 0, 0 ), b + side( 7, -9, 0 ), c + side( 7, -8, 4 ),
					  d + side( 4, 0, 2 ), 14, 7 );
				for ( int i = 0; i < 8; ++i ) {
					float f = i / 7.f;
					V3 end = tips[tier][i];
					end.y *= s;
					end.z += ( s < 0 ? -4.f : 2.f ) * sinf( i * 2.4f + tier );
					V3 root = arm( .97f - .68f * f ) + pt( -4 + 1.4f * i, 0, 0 );
					// Two broken primaries, each still attached to the same elbow.
					bool broken = ( high && s < 0 && i == 3 ) || ( low && s > 0 && i == 4 );
					if ( broken )
						end += .35f * ( root - end );
					float rise = high ? 21.f : low ? 9.f : 10.f;
					bool outsideHalo = low && i >= 6;
					V3 knee = .63f * root + .37f * end +
							  side( 4, high ? 3 - 14 * f : ( outsideHalo ? 21 : 6 ), ( 1 - 1.7f * f ) * rise );
					V3 hook = .24f * root + .76f * end +
							  side( 8, high ? 5 : ( outsideHalo ? 12 : -4 ), ( low ? 11.f : -7.f ) + 7 * f );
					feather( root, knee, hook, end, high ? 12.1f : 11.6f, s,
							 high  ? china
							 : low ? slate
								   : fallow,
							 i + 3 * tier, false );
				}
				// The short coverts overlap the quills in a separate return arc.
				for ( int i = 0; i < 6; ++i ) {
					float t = .11f + i * .144f;
					V3 root = arm( t ) + side( 6, 0, 0 );
					V3 end = root + ( high	? side( 3, 38 - 24 * t, 14 + 24 * t )
									  : low ? side( 6, 7 + 18 * t, -38 + 18 * t )
											: side( 4, 34, 44 * t - 24 ) );
					V3 front = root + side( 12, 11, high ? 4 : -8 );
					feather( root, front, end + side( 4, -6, low ? 12 : -8 ), end, 10.4f, s,
							 high  ? fallow
							 : low ? mourning
								   : slate,
							 2 * tier + i, true );
				}
				// Cut-work arches over the wing bones. The long returns meet
				// their roots at the bearing, so the gilding turns with the fan.
				V3 bow = arm( .57f ) + side( 11, high ? -13 : 1, high ? 4 : 13 );
				V3 start = a + pt( 6, 0, 0 ), stop = d + pt( 5, 0, 0 );
				curl( metal, 2.6f, 1.2f, start, b + side( 15, -12, 6 ), c + side( 21, -8, 9 ), stop, 14 );
				curl( gilt, 1.7f, .35f, start, bow + side( 7, -12, 4 ), bow + side( 4, 6, 8 ), bow, 10 );
				curl( brass, 2, .44f, stop, bow + side( 11, 22, -4 ), bow + side( 10, -3, -9 ), bow, 10 );
				gem( bow, pt( 2.8f, 4.1f, 5.1f ), metal, 8, 5 );
				gem( bow + pt( 2, 0, 0 ), pt( 1.9f, 2.8f, 3.9f ), ruby, 8, 5 );
			}
		}

		link = 3;
		// Work from crown to chin, in the inverted frame. The cheek descends
		// into a hollow under the orbit. One temple has lost a strip of glaze.
		auto aperture = []( float y ) { return 22.6f - .025f * y * y + .09f * y; };
		auto socket = []( float y ) { return -4.2f + .17f * ( std::abs( y ) - 12 ) - .036f * y; };
		auto split = []( float h ) {
			return 20 + .13f * h + 1.12f * sinf( .51f * h ) - .53f * sinf( 1.4f * h );
		};
		auto face = [&]( float h, float angle, float y, bool fit ) {
			float round = sqrtf( 1.001f - sq( h / 43 ) );
			float halfWidth = 31 * round * ( .88f - .14f * tanhf( ( h - 13 ) / 9 ) );
			if ( !fit )
				y = halfWidth * sinf( angle );
			float front = fit ? sqrtf( std::max( .0001f, 1 - sq( y / halfWidth ) ) ) : cosf( angle );
			float d = std::abs( y );
			auto relief = [&]( float across, float down, float w, float hgt ) {
				return expf( -sq( ( d - across ) / w ) - sq( ( h - down ) / hgt ) );
			};
			float eyes = -7.2f * relief( 12, socket( y ), 7.1f, 5 ) +
						 3.7f * relief( 10, socket( y ) - 6, 9, 3 ) - 1.3f * relief( 3, -12, 1, 6 );
			float nose = 6.6f * relief( 0, -2, 3, 12 ) + 9.4f * relief( 0, 6, 3.4f, 4.5f ) +
						 3.2f * relief( 4.1f, 8, 2.4f, 2.7f ) - 2.7f * relief( 3, 10, 1.5f, 1.4f );
			float boneLine = 5.1f * relief( 18, 3, 8, 4.7f ) - 6 * relief( 15, 13, 5.4f, 7.4f ) -
							 1.9f * relief( 7 + .38f * ( h - 10 ), 14, 1.4f, 5.6f ) +
							 4.1f * relief( 0, 37, 6, 4.9f );
			float mouth = sq( y / 9.4f ) + sq( ( h - aperture( y ) ) / 9 );
			float lips = 3.1f * expf( -sq( ( mouth - 1 ) / .39f ) ) - 9 * expf( -2 * sq( mouth ) ) +
						 1.8f * relief( 2.3f, 14, 1.9f, 2.5f ) - 2 * relief( 0, 33, 5, 1.5f );
			float chip = expf( -sq( ( y - split( h ) ) / 1.9f ) - sq( ( h + 5 ) / 14 ) );
			float x = 7 + .12f * h + round * 26 * front +
					  std::max( 0.f, front ) * ( eyes + nose + boneLine + lips - 2.4f * chip );
			return pt( x, y, 114 + h );
		};
		auto relief = [&]( float y, float h, float lift ) { return face( h, 0, y, true ) + pt( lift, 0, 0 ); };
		size_t first = m.vertices.size();
		grid( china, 96, 68, [&]( float u, float v ) {
			float angle = tau * u - .61f * sinf( tau * u );
			return face( 86 * v - 43, angle, 0, false );
		} );
		for ( size_t k = first; k < m.vertices.size(); ++k ) {
			auto& v = m.vertices[k];
			float y = v.p.y, h = v.p.z - 114, d = std::abs( y );
			if ( v.p.x < 7 + h * .12f ) {
				tint( v, slate, .55f );
				continue;
			}
			float orbit = sq( ( d - 12 ) / 9.5f ) + sq( ( h - socket( y ) ) / 5.6f );
			float mouth = sq( y / 9.4f ) + sq( ( h - aperture( y ) ) / 9 );
			float stain = sq( ( d - 15 ) / 6 ) + sq( ( h - 14 ) / 8.1f );
			v.c.xyz *= .97f + .045f * sinf( 1.9f * h + y ) * cosf( 2.7f * h - .4f * y );
			tint( v, bruise, .8f * expf( -stain ) + 1.1f * expf( -.46f * orbit ) );
			tint( v, wine, .92f * expf( -sq( ( mouth - 1 ) / .54f ) ) );
			tint( v, abyss, std::max( 1.8f - 1.55f * orbit, 4 * ( 1 - mouth ) ) );
			tint( v, iron, expf( -sq( ( y - split( h ) ) / 1.8f ) - sq( ( h + 6 ) / 13 ) ) );
		}
		// A narrow fired seam winds down the damaged temple and forks at
		// the cheek. Sample the same surface to keep both edges seated.
		for ( int j = 0; j < 2; ++j )
			grid(
				j ? brass : metal, 3, 28,
				[&]( float u, float t ) {
					float h = j ? -9 + 13 * t : -25 + 36 * t;
					return relief( split( h ) - ( j ? 5.6f * t : 0.f ) + ( 2 * u - 1 ) * ( .65f - .46f * t ), h,
								   .51f + .24f * sinf( u * tau * .5f ) );
				},
				false );
		for ( float s : { -1.f, 1.f } ) {
			// Blackened eyelid margins enclose a sliver of furnace light.
			auto slit = [&]( float u, float v ) {
				float t = 2 * u - 1, y = 12 * s + 8.1f * t, arch = 1 - .97f * t * t;
				float h = socket( y ) + arch * ( ( 2 * v - 1 ) * ( 2.29f + .52f * s ) - .69f );
				return relief( y, h, .68f + arch * ( 4.2f - 1.21f * sq( 2 * v - 1 ) ) );
			};
			size_t eyeStart = m.vertices.size();
			grid( abyss, 24, 10, slit, false );
			for ( size_t k = eyeStart; k < m.vertices.size(); ++k ) {
				auto& v = m.vertices[k];
				float y = v.uv.x - .48f, h = v.uv.y - .5f;
				float heat = std::clamp( 1.21f - 7 * y * y - 4.3f * h * h, 0.f, 1.f );
				tint( v, ruby, heat );
				float light = expf( -sq( ( y + .03f * s ) * 8 ) - sq( h * 3.4f ) );
				tint( v, wick, light );
				v.c.w = .27f * heat + 2.2f * light;
			}
			for ( float edge : { 0.f, 1.f } )
				grid(
					edge > 0 ? iron : brass, 20, 4,
					[&]( float u, float v ) {
						V3 p = slit( edge > 0 ? u : 1 - u, edge );
						V3 q = relief( p.y, p.z - 114 + ( 2 * edge - 1 ) * ( .48f + 2 * sinf( tau * .5f * u ) ),
									   .16f );
						return p * ( 1 - v ) + q * v + pt( .58f * sinf( tau * .5f * v ), 0, 0 );
					},
					false );
			gem( relief( 3.3f * s, 9.58f, .33f ), pt( .85f, 1.53f, .74f ), abyss, 8, 4, s * .39f );

			// The enamel tear crawls over the brow before leaving the face.
			auto tear = [&]( float t ) {
				float h = -4 - 24 * t;
				return relief( s * ( 10.5f + 3.2f * t + 1.1f * sinf( 7 * t + s ) ), h,
							   .65f + 2.1f * expf( -20 * t ) );
			};
			grid( lacquer, 7, 20, [&]( float u, float t ) {
				float r = 1.29f - .44f * t + .32f * cosf( t * 11 );
				return tear( t ) + pt( r * cosf( tau * u ), -r * sinf( tau * u ), 0 );
			} );
			V3 drop = pt( 23, 15 * s, 45 + 4 * s );
			curl( lacquer, .97f, .54f, tear( 1 ), pt( 21, 15 * s, 78 ), drop + up( 15 ), drop, 10 );
			gem( drop, pt( 1.9f, 2.1f, 5.1f ), ruby, 8, 5 );
			gem( drop + up( -3 ), pt( 1.51f, 1.65f, 2.29f ), ember, 8, 4 );
			// Coiled jet hair frames the hinges. Two longer locks hang free.
			for ( int i = 0; i < 6; ++i ) {
				float f = i / 5.f;
				V3 start = pt( -7 + 17 * f, s * ( 14 + 8 * f ), 138 - 15 * f );
				V3 high = pt( -32 + 46 * f, s * ( 47 - 4 * f ), 139 - 29 * f );
				V3 low = pt( -15 + 33 * f, s * ( 22 + 16 * f ), 77 + 10 * sinf( 5 * f ) );
				V3 tip = pt( -16 + 19 * f, ( 21 + 9 * f ) * s, 77 + 8 * sinf( i * 2.3f + s ) );
				curl( jet, 6.1f, .58f, start, high, low, tip, 12, 7 );
				curl( i % 3 ? slate : brass, 1.35f, .24f, start + pt( 5, 0, 0 ), high + pt( 6, 0, 0 ),
					  low + pt( 2, 0, 0 ), tip, 11, 4 );
			}
		}
		// Ragged upper and lower teeth emerge out of the hollow. Preserve
		// the central dark opening through the full inclination of the mask.
		for ( int row = 0; row < 2; ++row )
			for ( int j = -3; j <= 3; ++j ) {
				float y = j * 1.95f, h = aperture( y ) + ( row ? 1 : -1 ) * ( 6.6f - .046f * y * y );
				float length = 2.15f + .64f * sinf( 4 * j + 1.2f * row );
				V3 p = relief( y, h, 1.7f );
				curl( row ? ash : bone, 1.09f, .51f, p + up( row ? 2 : -2 ), p + pt( .7f, 0, 0 ),
					  p + pt( 1, .24f, row ? -1 : 1 ), p + pt( .28f, .32f, row ? -length : length ), 4, 6 );
			}

		// The cast spine carries the horizontal axle and the cheek pivot.
		// Leave windows through the waist so the pale mask reads in silhouette.
		link = 0;
		lathe( {}, blackIron,
			   { { 0, .16f },
				 { 0, 25 },
				 { 2, 27 },
				 { 5, 24 },
				 { 6, 17 },
				 { 11, 13 },
				 { 19, 7 },
				 { 24, 6 },
				 { 28, 9 },
				 { 31, 7 },
				 { 42, 4 },
				 { 58, 6 } },
			   36, 6 );
		ring( up( 5 ), 23, 23, 1.32f, metal, false, 36 );
		gem( { 14, 0, 18 }, pt( 6, 7, 11 ), iris, 12, 8 );
		ring( { 16, 0, 18 }, 8, 12, 1.68f, brass );
		curl( blackIron, 5, 10, up( 58 ), { -39, 0, 71 }, { -33, 0, 98 }, { -24, 0, 114 }, 12, 9 );
		rod( brass, { -28, 0, 114 }, up( 114 ), 8 );
		rod( brass, { -54, 0, 58 }, { 54, 0, 58 }, 2 );
		curl( marrow, 10, 4, { -24, 0, 114 }, { -44, 0, 169 }, { -14, 0, 190 }, { -3, 0, 253 }, 17, 9 );
		for ( float s : { -1.f, 1.f } ) {
			auto side = [s]( float x, float y, float z ) { return pt( x, s * y, z ); };
			curl( iron, 8, 7, side( -24, 0, 114 ), side( -28, 22, 124 ), side( -24, 23, 144 ),
				  side( -3, 16, 166 ), 10, 8 );
			curl( iron, 6.5f, 7.5f, side( -3, 16, 166 ), side( -8, 32, 175 ), side( 4, 32, 187 ),
				  side( 8, 16, 199 ), 10, 8 );
			// A velvet pall gathers between the still wings, exposing its wine
			// lining through split pleats. Orient both faces toward the street.
			for ( int panel = 0; panel < 2; ++panel )
				grid(
					panel ? plum : mourning, 18, 15,
					[&]( float u, float t ) {
						float w = ( 1 - 2 * u ) * s, fold = cosf( 11 * w + 3 * t + panel );
						float rise = 13 * sq( w ) + 7 * sinf( w * 6 + 1.3f ) + 4 * fold;
						return side( -26 + 9 * sinf( 7 * t + s ) + 3.4f * fold + 2 * panel,
									 30 + 15 * t + 10 * sinf( 2.8f * t ) + 14 * w * ( 1 - .4f * t ) +
										 11 * panel,
									 160 - t * ( 75 - 14 * panel ) + rise * t * t );
					},
					false );
			// Each rib has its own arch and exposed end. The missing pieces
			// break the regular silhouette without interrupting the bearings.
			for ( int i = 0; i < 7; ++i ) {
				float z = 159 + 12.2f * i, reach = 44 + 13 * sinf( i * .59f );
				bool broken = ( s > 0 && i == 2 ) || ( s < 0 && i == 5 );
				V3 a = side( -30 + 4 * i, 0, z ), b = side( -39, reach, z - 9 );
				V3 c = side( 29, reach - 8, z - 5 ), d = side( 27, 5 + 7 * sinf( i * .53f ), z + 13 );
				if ( broken ) {
					d = bend( a, b, c, d, .72f );
					c = .28f * b + .72f * c;
				}
				curl( i == 0 ? brass : bone, 4.8f, broken ? 2.9f : 1.51f, a, b, c, d, 14, 8 );
				curl( i % 2 ? marrow : brass, 1.45f, .4f, a + up( -4 ), b + up( -4 ), c + up( -2 ), d, 11, 4 );
				if ( broken )
					gem( d, pt( 2.7f, 2.8f, 2.8f ), wine, 7, 4 );
			}
			// A pointed open shrine encloses the votive inside the split ribs.
			V3 root = pt( 26, 0, 160 ), cusp = pt( 21, 0, 251 );
			V3 turn = side( 31, 13, 211 );
			curl( brass, 3.2f, 2.1f, root, side( 30, 9, 180 ), side( 29, 19, 184 ), turn, 10 );
			curl( gilt, 2.1f, .98f, turn, side( 32, 8, 224 ), side( 32, 2, 221 ), cusp, 10 );
			curl( metal, 1.7f, .64f, turn, side( 29, 13, 229 ), side( 26, 25, 232 ), side( 21, 17, 262 ), 12 );
			curl( brass, 2, 1, side( 21, 17, 262 ), side( 27, 11, 241 ), side( 18, 5, 246 ), cusp, 10 );
			curl( gilt, 1.6f, .6f, cusp, side( 15, 9, 252 ), side( 10, 3, 270 ), side( 6, 0, 277 ), 11 );
		}
		curl( blackIron, 5, 2, { -3, 0, 253 }, { 17, 0, 250 }, { 15, 0, 262 }, { 6, 0, 277 } );
		lathe( { 26, 0, 0 }, ruby,
			   { { 175, .3f }, { 189, 6 }, { 201, 10 }, { 207, 8 }, { 210, 2 }, { 211, .3f } }, 20, 5, .68f );
		gem( { 32, 0, 201 }, pt( 1.81f, 2.54f, 5.4f ), wick, 9, 6 );
		curl( gilt, 1.45f, .98f, { 26, 0, 210 }, { 29, 0, 216 }, { 26, 0, 229 }, { 23, 0, 234 } );

		// The inverted aureole turns on the X axle. Alternating pearl drops
		// and cusped, pierced bays ride the same rim, clear of the fixed foot.
		link = 4;
		ring( up( 58 ), 54, 54, 2.94f, brass, false, 60 );
		ring( up( 61 ), 55, 55, .93f, gilt, false, 60 );
		for ( int i = 0; i < 12; ++i ) {
			float angle = tau * i / 12;
			auto rim = [angle]( float offset, float r, float z ) {
				return polar( angle + offset * tau / 12, r, z );
			};
			float h = 24 + 9 * ( i % 2 ) + 4 * sinf( angle * 3 );
			V3 cusp = rim( 0, 56, 40 ), pearlSeat = rim( 0, 56, h );
			for ( float s : { -1.f, 1.f } )
				curl( metal, 1.57f, .79f, rim( s * .5f, 54, 58 ), rim( s * .5f, 55, 45 ),
					  rim( s * .12f, 56, 54 ), cusp, 7, 5 );
			rod( gilt, cusp, pearlSeat, 1.7f, .96f );
			gem( cusp, pt( 2.35f, 2.35f, 3.06f ), gilt, 7, 4 );
			gem( pearlSeat, pt( 2.9f, 2.9f, 5.59f ), pearl, 8, 5 );
		}
	}
	void safe() {
		// A single head too long for its bier. The skin ends before the cage does.
		const Paint parchment( 0xd9b499, 39, .46f ), livid( 0x724657, 39, .47f ),
			fascia( 0xb16b5a, 39, .41f, 0, TissueSite::Tendon ),
			sinew( 0xce9a74, 39, .46f, 0, TissueSite::Tendon ), gum( 0x963345, 40, .24f ),
			lining( 0x50172d, 40, .2f ), vitreous( 0xf0d8b8, 40, .18f ), tooth( 0xe1c18d, 38, .32f ),
			vertebra( 0xbea483, 38, .47f, 0, TissueSite::Bone ), enamel( 0x243135, 38, .29f ),
			oxide( 0x526561, 33, .48f ), rail( 0x3e363c, 33, .44f ), bronze( 0x946341, 33, .4f ),
			inlay( 0xd5a363, 33, .29f ), garnet( 0x651c31, 38, .25f ), pupil( 0x190c15, 38, .12f );
		const V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 };
		auto square = []( float x ) { return x * x; };
		auto bell = [&]( float x ) { return expf( -square( x ) ); };
		auto shade = []( Vertex& v, Paint pigment, float amount ) {
			v.c.xyz += std::clamp( amount, 0.f, 1.f ) * ( pigment.tint - v.c.xyz );
		};
		auto cubic = []( V3 a, V3 b, V3 c, V3 d, float t ) {
			float h = 1 - t;
			return h * h * h * a + 3 * h * h * t * b + 3 * h * t * t * c + t * t * t * d;
		};
		// Width and thickness vary independently. A raised edge rolls along
		// each shaft, from a cut, dark socket through a paler convex belly.
		auto shaft = [&]( Paint coat, Paint edge, V3 a, V3 b, V3 c, V3 d, V3 across, V3 widths, float depth,
						  int steps, int sides, float response = 0.f ) {
			size_t start = m.vertices.size();
			grid( coat, sides, steps, [&]( float u, float t ) {
				float q = tau * u, h = 1 - t, swell = sinf( .5f * tau * t );
				V3 T = unit( h * h * ( b - a ) + 2 * h * t * ( c - b ) + t * t * ( d - c ) );
				V3 N = unit( simd_cross( T, across ) ), B = simd_cross( N, T );
				float r =
					widths.x * h + widths.z * t + ( widths.y - .5f * ( widths.x + widths.z ) ) * swell * swell;
				float fold = 1 + .082f * cosf( 3 * q + 4 * t ) + .036f * cosf( 6 * q - 2 * t );
				return cubic( a, b, c, d, t ) + r * fold * ( B * cosf( q ) + depth * N * sinf( q ) );
			} );
			for ( size_t i = start; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				float t = v.uv.y, q = tau * v.uv.x, arc = sinf( .5f * tau * t );
				shade( v, edge, .68f * bell( 4 * sinf( q + 1.4f * t ) ) + .32f * arc * arc );
				v.c.xyz *= .81f + .19f * arc + .052f * cosf( 6 * q - 2 * t );
				v.uv.z = t == 0 || t == 1 ? 0.f : response * arc * arc;
			}
		};
		link = 1;
		// A long section through the skull. The exposed end tapers to the
		// cervical cord. Ridges above the eye descend into a hollow cheek.
		struct Socket {
			V3 p;
			float r, slope;
		};
		const Socket orbits[] = { { V3{ 31, -32, 87 }, 15.5f, -.17f },
								  { V3{ 30, 16, 84 }, 9.3f, .24f },
								  { V3{ 24, 35, 72 }, 6.9f, .26f },
								  { V3{ 19, 42, 87 }, 4.7f, .4f } };
		auto lipLine = []( float k ) { return 57.5f - 3.8f * k + 4.6f * k * k + 1.4f * sinf( 5 * k ); };
		auto skull = [&]( float y, float a ) {
			float wave = sinf( a ), front = cosf( a );
			float end = sqrtf( 1.0004f - square( ( y + 19 ) / 71 ) );
			float size = end * ( 1.10f + .075f * sinf( .076f * y ) - .32f * tanhf( .057f * ( y - 30 ) ) );
			float mid = 76 + 3.7f * sinf( .054f * y + 1.4f );
			float z = mid + 26.4f * size * wave;
			float x = -3.4f + 26.1f * size * front;
			float groove = cosf( .47f * y + 4 * wave + .75f * sinf( 3 * a + .083f * y ) );
			float fold = .8f * groove - .55f * bell( ( groove + 1 ) * 5 ) + .42f * sinf( 13 * a - .34f * y );
			float dome = 7.8f * bell( ( y + 36 ) / 24 ) * bell( ( z - 99 ) / 15 );
			float cheek = 4.6f * bell( ( y + 52 ) / 12 ) * bell( ( z - 77 ) / 6 ) -
						  4 * bell( ( y + 56 ) / 8 ) * bell( ( z - 67 ) / 6 ) +
						  3 * bell( ( y + 6 ) / 7 ) * bell( ( z - 76 ) / 19 );
			float k = ( y + 34 ) / 23;
			float cleft = square( k ) + square( ( z - lipLine( k ) ) / 10 );
			float hollow = -20 * expf( -1.4f * cleft * cleft ) + 2.8f * bell( ( cleft - 1.16f ) / .32f );
			for ( auto& socket : orbits ) {
				V3 p = socket.p;
				float r = square( ( y - p.y ) / socket.r ) +
						  square( ( z - p.z - ( y - p.y ) * socket.slope ) / ( .79f * socket.r ) );
				hollow += socket.r * ( -.54f * expf( -1.25f * r ) + .19f * bell( ( r - 1.26f ) / .54f ) );
			}
			x += end * ( front * fold + square( std::max( 0.f, front ) ) * ( dome + cheek + hollow ) );
			z += end * ( wave * fold + 2.6f * sinf( 3 * a + .05f * y ) );
			return V3{ x, y, z };
		};
		size_t skin = m.vertices.size();
		grid( parchment, 106, 142, [&]( float u, float v ) { return skull( 142 * v - 90, -tau * u ); } );
		for ( size_t i = skin; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			V3 p = v.p.xyz;
			float a = -tau * v.uv.x, y = p.y;
			float pull = .42f * y + 3.8f * sinf( a ) + .78f * sinf( 2 * a + .15f * y );
			float web = bell( 5 * sinf( pull + .32f * sinf( 3.5f * pull ) ) );
			float crease = bell( 3.6f * cosf( .5f * pull ) );
			float stain =
				.27f + .14f * sinf( .32f * y + 4 * a ) + .085f * sinf( 9 * a - .26f * y ) + .3f * crease;
			shade( v, fascia, stain + .33f * bell( ( p.z - 52 ) / 12 ) );
			shade( v, livid,
				   .34f * web + .54f * bell( ( y + 49 ) / 15 ) * bell( ( p.z - 75 ) / 10 ) +
					   .34f * bell( ( y - 32 ) / 14 ) );
			v.n.w += .07f * crease - .1f * web;
			v.uv.z =
				v.uv.y == 1 ? 0.f : .84f * ( 1 - crease ) * cosf( a ) * square( sinf( tau * .5f * v.uv.y ) );
		}
		// The limbus and striated iris follow the same sphere as the sclera.
		// The slit sits off centre, turned slightly toward the grille opening.
		for ( int j = 0; j < 4; ++j ) {
			auto [centre, r, slope] = orbits[j];
			bool main = j == 0;
			auto globe = [&]( float y, float z, float lift ) {
				return centre + r * V3{ sqrtf( std::max( .001f, 1 - y * y - z * z ) ) + lift, y, z };
			};
			size_t white = m.vertices.size();
			gem( centre, V3{ r, r, r }, vitreous, main ? 52 : 28, main ? 28 : 16 );
			for ( size_t i = white; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				V3 f = ( v.p.xyz - centre ) / r;
				float capillary = bell( 11 * sinf( 15 * f.z + 4 * f.y + 1.5f * sinf( 8 * f.y + 3 * f.z ) ) );
				shade( v, gum, ( .77f + capillary ) * std::clamp( ( .89f - f.x ) * 2.1f, 0.f, 1.f ) );
			}
			float dy = main ? .115f : -.082f;
			size_t irisStart = m.vertices.size();
			grid( main ? Paint( 0xf4c172, 34, .22f, .74f ) : Paint( 0xbcd7b1, 34, .21f, .39f ), main ? 72 : 40,
				  10, [&]( float u, float v ) {
					  float t = .39f - .375f * v;
					  return globe( dy + t * cosf( tau * u ), .025f + t * sinf( tau * u ), .009f + .019f * v );
				  } );
			for ( size_t i = irisStart; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				float a = tau * v.uv.x, t = v.uv.y;
				float spoke = .5f + .32f * cosf( 19 * a + 1.5f * t ) + .18f * sinf( 31 * a - 4 * t );
				shade( v, main ? bronze : jade, .69f * spoke + .27f * t );
				shade( v, pupil, bell( 11 * t ) + bell( 8 * ( t - .94f ) ) );
				v.c.w *= ( .47f + .72f * spoke ) * std::min( 1.f, 8 * t );
			}
			gem( centre + r * V3{ 1.023f, dy, .023f }, r * V3{ .042f, .118f, .32f }, pupil, 18, 10, -slope );
			gem( globe( dy - .16f, .194f, .029f ), r * V3{ .041f, .047f, .039f }, salt, 8, 5 );
			auto rim = [&]( float a, float t ) {
				float c = cosf( a ), s = sinf( a );
				float y = ( .86f + .68f * t ) * c;
				float z = ( .49f + .065f * s + .87f * t ) * s + slope * y * ( 1 - .33f * t );
				// Hold both folds in front of the wet globe. The return
				// drops into the temple only after clearing its equator.
				float base = sqrtf( std::max( .0625f, 1 - y * y - z * z ) );
				float depth = base + .034f + .155f * bell( ( t - .245f ) / .17f ) +
							  .142f * bell( ( t - .695f ) / .126f ) +
							  ( .11f + .032f * s ) * sinf( .5f * tau * t ) -
							  .97f * square( std::max( 0.f, 5 * t - 4 ) );
				depth += .019f * t * ( sinf( 19 * a + 3 * t ) + .75f * sinf( 26 * a - 3 * t ) );
				return centre + r * V3{ depth, y, z };
			};
			size_t lid = m.vertices.size();
			grid( livid, main ? 84 : 44, 16, [&]( float u, float v ) { return rim( -tau * u, v ); } );
			for ( size_t i = lid; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				float t = v.uv.y, a = -tau * v.uv.x;
				shade( v, fascia, .66f * bell( ( t - .23f ) / .2f ) );
				shade( v, parchment, ( .63f + .27f * sinf( a ) ) * bell( ( t - .73f ) / .21f ) );
				shade( v, lining, .64f * bell( ( t - .48f ) / .08f ) + bell( 10 * t ) );
				v.uv.z = t == 1 ? 0.f : .68f * sinf( tau * .5f * t ) * sinf( a );
			}
			grid( gum, main ? 68 : 36, 4, [&]( float u, float v ) {
				float bead = .083f * sinf( .5f * tau * v ) - .087f + .055f * v;
				return rim( -tau * u, .1f * v - .034f ) + X * ( bead * r );
			} );
			// The eye grows a comb from the upper ridge, sparse at the corners.
			for ( int toothIndex = 0; toothIndex < ( main ? 17 : 6 ); ++toothIndex ) {
				float a = .26f + 2.61f * toothIndex / ( main ? 16 : 5 );
				float k = .72f + .28f * sinf( 7.3f * toothIndex + .2f );
				V3 tip = V3{ .11f, .19f * cosf( a ), .21f * sinf( a ) } * r * k;
				V3 p = rim( a, .22f );
				curl( enamel, r * .023f, .055f, p - .35f * X, p + .5f * tip, p + tip - .08f * r * X,
					  p + 1.41f * tip, 6, 5 );
			}
		}
		// The throat turns away from the long corner of the mouth. Teeth
		// follow two irregular arcs and return into a second, wet gum.
		auto mouth = [&]( float a, float q, float x ) {
			float k = q * cosf( a );
			return V3{ x - 6 * k * k + 2.1f * sinf( a ) * q, -34 + 22 * k,
					   lipLine( k ) + q * 9.6f * sinf( a ) };
		};
		size_t throat = m.vertices.size();
		grid( lining, 84, 15, [&]( float u, float t ) {
			float a = -tau * u;
			return mouth( a, .014f + 1.015f * t, 18 + 14 * t * t + .56f * t * sinf( 13 * a + 3 * t ) );
		} );
		for ( size_t i = throat; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float t = v.uv.y;
			shade( v, abyss, 1 - square( t ) );
			shade( v, gum, .5f * bell( 8 * ( t - .88f ) ) );
			v.uv.z = -.91f * ( 1 - t * t );
		}
		size_t lips = m.vertices.size();
		grid( fascia, 96, 19, [&]( float u, float t ) {
			float a = -tau * u;
			float pad = bell( ( t - .54f ) / .174f ), ridge = bell( ( t - .17f ) / .136f );
			float x = 31 + 5.4f * pad + 3.7f * ridge + .72f * pad * sinf( 23 * a + 2 * t ) - 15 * t * t * t;
			return mouth( a, .82f + .73f * t, x );
		} );
		for ( size_t i = lips; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float t = v.uv.y, a = tau * v.uv.x;
			shade( v, lining, .7f * bell( ( t - .35f ) / .09f ) + .24f * bell( 4 * sinf( 11 * a + t ) ) );
			shade( v, parchment, .73f * bell( ( t - .68f ) / .19f ) );
			v.uv.z =
				t == 0 || t == 1 ? 0.f : .93f * bell( ( t - .56f ) / .15f ) - .28f * bell( ( t - .28f ) / .1f );
		}
		grid( gum, 88, 6, [&]( float u, float t ) {
			float a = -tau * u;
			return mouth( a, .71f + .31f * t, 30.8f + 3.6f * sinf( .5f * tau * t ) + .57f * sinf( 22 * a ) );
		} );
		for ( float s : { -1.f, 1.f } ) {
			for ( int j = 0; j < 11; ++j ) {
				float a = s * ( .32f + .248f * j + .046f * cosf( 3 * j + s ) );
				if ( ( s > 0 && j == 4 ) || ( s < 0 && ( j == 2 || j == 9 ) ) )
					continue;
				V3 base = mouth( a, .89f, 32.1f );
				float reach =
					3.4f + 1.66f * cosf( 2.57f * j + s ) + ( ( j == 3 || j == 8 ) && s > 0 ? 4.7f : 0 );
				V3 tip = base + V3{ .69f, -1.07f * cosf( a ) + .41f * sinf( 11 * a ), -s * reach };
				shaft( tooth, ivory, base, base + V3{ 2.1f, 0, -s }, tip + V3{ .58f, 0, s }, tip, Y,
					   V3{ 1.29f, 1.47f + .27f * sinf( 7 * a ), .23f }, .72f, 8, 10 );
			}
		}
		shaft( gum, fascia, V3{ 17, -42, 57 }, V3{ 25, -46, 59 }, V3{ 29, -34, 51 }, V3{ 28, -24, 54 }, up( 1 ),
			   V3{ 1.2f, 3.2f, .99f }, 1.07f, 20, 12, .72f );
		for ( float k : { -.69f, -.48f, .72f } ) {
			float a = acosf( k );
			V3 roof = mouth( a, .84f, 32 ), chin = mouth( -a, .85f, 32 );
			curl( vitreous, .15f, .27f, roof, roof + V3{ -.93f, 1, -6 }, chin + V3{ -2, 0, 4 }, chin, 10, 5 );
		}
		// Zygomatic shelves, cheek slips and the cords that pull the long
		// corner forward. Opposed layers curl back around the temporal fossa.
		for ( int i = 0; i < 5; ++i ) {
			float f = float( i );
			V3 start{ -8, -67 - 3 * f, 101 - 4 * f }, end{ 23 - f, -48 - 3.4f * f, 72 - 2.3f * f };
			shaft( i == 0 ? vertebra : fascia, i == 0 ? ivory : sinew, start,
				   V3{ 19, -65 - 5 * f, 115 - 8 * f }, V3{ 32, -52 - 4 * f, 84 - 4 * f }, end, up( 1 ),
				   V3{ 1.7f, 4.2f - .32f * f, 1.28f }, .75f, 20, 12, i == 0 ? 0.f : .48f );
			curl( i % 2 ? lining : sinew, .5f, .25f, end, end + V3{ 10 - f, -5, -2 },
				  V3{ 13, -90 + f, 79 - 4 * f }, V3{ -6, -79, 74 - 4 * f }, 18, 6 );
		}
		for ( int i = 0; i < 4; ++i ) {
			float f = float( i );
			shaft( i ? fascia : vertebra, i ? parchment : ivory, V3{ 31, -23, 100 }, V3{ 27, -9, 126 - 5 * f },
				   V3{ 24, 10, 92 + 4 * f }, V3{ 4, 40, 83 }, up( 1 ), V3{ .9f, 2.5f, 1.1f }, .91f, 24, 10,
				   i ? .43f : 0.f );
			shaft( livid, sinew, V3{ 28, -11, 57 + 2 * f }, V3{ 34, 2, 78 - 6 * f }, V3{ 28, 19, 47 + 6 * f },
				   V3{ 15, 44, 71 }, up( 1 ), V3{ 1.2f, 3.2f, 1.4f }, .58f, 22, 10, .67f );
		}
		// Vertebrae and separated hook-shaped ribs on the withered side.
		shaft( lining, fascia, V3{ -12, 6, 77 }, V3{ -29, 44, 84 }, V3{ 1, 65, 55 }, V3{ -2, 92, 70 }, up( 1 ),
			   V3{ 12, 8, 3 }, 1, 36, 16, -.4f );
		struct Rib {
			V3 root, b, c, tip;
		};
		auto arch = []( int j, float s ) {
			float t = j / 6.f, y = 19 + 10.55f * j, w = 1 - .61f * t;
			V3 root{ -16 + 14 * t, y, 77 - 10 * t };
			return Rib{ root, V3{ -39 * w, y - 9, root.z + s * 53 * w },
						V3{ 33 * w, y + 7, root.z + s * 48 * w },
						V3{ 29 * w, y + 8, 78 + s * ( 8 + 5 * sinf( 4 * t ) ) - 8 * t } };
		};
		for ( int j = 0; j < 7; ++j ) {
			float t = j / 6.f;
			V3 root = arch( j, 1 ).root;
			gem( root, V3{ 11 - 5 * t, 6.7f, 11 - 6 * t }, vertebra, 14, 8, .2f );
			for ( float s : { -1.f, 1.f } ) {
				Rib rib = arch( j, s );
				V3 b = rib.b, c = rib.c, tip = rib.tip;
				shaft( vertebra, tooth, root, b, c, tip, Y, V3{ 3.2f, 4.25f - 1.6f * t, 1.45f }, .58f, 21, 10 );
				curl( fascia, 1.84f, .38f, root, b + V3{ 1, 4, -s * 7 }, c + V3{ -5, 2, -s * 2 }, tip, 17, 7 );
				if ( j < 5 ) {
					Rib next = arch( j + 1, s );
					size_t wall = m.vertices.size();
					grid(
						livid, 16, 6,
						[&]( float u, float v ) {
							float k = .11f + .56f * ( s < 0 ? 1 - u : u );
							V3 p = cubic( root, b, c, tip, k ),
							   q = cubic( next.root, next.b, next.c, next.tip, k );
							float d = sinf( .5f * tau * v );
							return ( 1 - v ) * p + v * q +
								   d * V3{ -.7f, .62f * cosf( 12 * u ),
										   -s * ( 2 + 1.41f * sinf( 17 * u + 5 * v ) ) };
						},
						false );
					for ( size_t i = wall; i < m.vertices.size(); ++i ) {
						auto& v = m.vertices[i];
						float ripple = 4 * v.uv.y * ( 1 - v.uv.y );
						v.uv.z = -.8f * ripple;
						shade( v, sinew, .65f * ( 1 - ripple ) );
					}
				}
			}
		}
		for ( int i = 0; i < 5; ++i ) {
			float f = i;
			shaft( i % 2 ? livid : fascia, sinew, V3{ -4, 37, 74 + 3 * f }, V3{ 28 - f, 53, 76 + 5 * f },
				   V3{ 13, 67, 40 + 7 * f }, V3{ 0, 90, 68 }, up( 1 ), V3{ 1.6f, 1.84f, .87f }, .66f, 20, 8,
				   .7f - .32f * f );
		}
		// A spinal seam continues on the reverse. Thin branches of the
		// temple vessels follow the same section as the underlying skin.
		for ( int j = 0; j < 8; ++j ) {
			float y = -74 + 11.f * j;
			shaft( fascia, sinew, skull( y, 2.15f ), skull( y + 4, 2.37f ) - 8 * X,
				   skull( y + 10, 3.58f ) - 7 * X, skull( y + 8, 4.28f ), Y, V3{ 1.6f, 4.6f, 1.2f }, .83f, 17,
				   10, -.62f );
			for ( float side : { 0.f, 1.f } ) {
				float a = side ? 1.32f : 3.4f;
				V3 p = skull( y, a ), q = skull( y + 8, a + .26f );
				curl( lining, .5f, .2f, p, skull( y + 1, a + .26f ) + up( 1.4f ),
					  skull( y + 5, a - .08f ) + up( 1 ), q, 9, 5 );
			}
		}
		link = 0;
		// The head turns on two coaxial trunnions inside the end bars.
		for ( float s : { -1.f, 1.f } ) {
			rod( rail, V3{ 0, 78 * s, 70 }, V3{ 0, 101 * s, 70 }, 2.48f );
			gem( V3{ 0, 99 * s, 70 }, V3{ 6.88f, 3.67f, 6.88f }, bronze, 16, 10 );
			gem( V3{ 0, 102 * s, 70 }, V3{ 3.42f, 2.08f, 3.42f }, oxide, 12, 7 );
			link = 1;
			shaft( vertebra, sinew, V3{ 0, 79 * s, 70 }, V3{ 0, 85 * s, 70 }, V3{ 0, 88 * s, 70 },
				   V3{ 0, 92 * s, 70 }, X, V3{ 6.5f, 7.2f, 3.8f }, 1, 10, 14 );
			link = 0;
		}
		// Black iron, punched and lightly crowned at each collar. Leave a
		// broad gap between the two torn bows in front of the largest eye.
		for ( float s : { -1.f, 1.f } ) {
			rod( rail, V3{ 48 * s, -98, 34 }, V3{ 48 * s, 98, 34 }, 4.9f );
			rod( bronze, V3{ 51 * s, -98, 37 }, V3{ 51 * s, 98, 37 }, 1.38f );
			rod( oxide, V3{ 49 * s, -98, 29 }, V3{ 49 * s, 98, 29 }, 1.5f );
			rod( rail, V3{ -50, 96 * s, 34 }, V3{ 50, 96 * s, 34 }, 4.8f );
			rod( rail, V3{ -50, 96 * s, 89 }, V3{ 50, 96 * s, 89 }, 2.85f );
			for ( int j = -2; j <= 2; ++j ) {
				float x = 17.f * j;
				shaft( rail, oxide, V3{ x, 96 * s, 34 }, V3{ x, 99 * s, 66 }, V3{ 1.12f * x, 102 * s, 95 },
					   V3{ .65f * x, 96 * s, 129 - 3.5f * std::abs( j ) }, X, V3{ 2.45f, 1.5f, 2.18f }, 1, 13,
					   8 );
				gem( V3{ x, 100 * s, 89 }, V3{ 2.5f, 2, 3.4f }, bronze, 8, 5 );
			}
		}
		for ( float y : { -96.f, -76.f, -58.f, -39.f, -19.f, 0.f, 28.f, 51.f, 73.f, 96.f } ) {
			for ( float s : { -1.f, 1.f } ) {
				bool torn = s > 0 && ( y == -39 || y == -19 );
				float bend = torn ? ( y == -39 ? -13.f : 12.f ) : 0.f;
				V3 heel{ 48 * s, y, 33 }, shoulder{ 48 * s, y + bend, torn ? 108.f : 88.f }, ridge{ 0, y, 129 };
				shaft( rail, oxide, ridge, V3{ 29 * s, y, 129 }, V3{ 45 * s, y + bend, 114 }, shoulder, Y,
					   V3{ 2.33f, 2.82f, 2.2f }, .82f, 17, 9 );
				curl( bronze, .84f, .41f, ridge + up( 2 ), V3{ 30 * s, y, 131 }, V3{ 47 * s, y + bend, 115 },
					  shoulder + 2 * s * X, 14, 5 );
				if ( torn ) {
					V3 spur = shoulder + V3{ 5, bend * .27f, -4 };
					shaft( oxide, pewter, shoulder, shoulder + V3{ 1, bend * .33f, -11 },
						   spur + V3{ 6, -.23f * bend, 4 }, spur, Y, V3{ 2.36f, 1.4f, .36f }, 1, 14, 8 );
					curl( rail, 2.2f, .82f, heel, heel + up( 11 ), heel + V3{ 6, bend * .66f, 4 },
						  heel + V3{ 7, bend * .7f, 11 }, 10, 7 );
				} else {
					shaft( rail, oxide, heel, heel + up( 15 ), shoulder - up( 17 ), shoulder, Y,
						   V3{ 3, 1.72f, 2.43f }, 1, 12, 8 );
					for ( float z : { 40.f, 86.f } ) {
						lathe( V3{ 48 * s, y, z }, bronze,
							   { { -3, 2.55f }, { -2, 3.8f }, { 0, 3.4f }, { 2, 3.9f }, { 3, 2.48f } }, 10 );
						gem( V3{ 51 * s, y, z }, V3{ 1.5f, 2, 1.6f }, inlay, 7, 4 );
					}
				}
				gem( heel, V3{ 5, 5.57f, 6.16f }, oxide, 10, 6 );
			}
		}
		for ( float s : { -1.f, 1.f } ) {
			float y = s < 0 ? -58 : 0;
			V3 base{ 49, y, 88 };
			curl( rail, 2.1f, .9f, base, V3{ 52, y - s * 7, 111 }, V3{ 50, -32, 123 }, V3{ 42, -32, 116 }, 20,
				  8 );
			curl( bronze, .92f, .45f, base, V3{ 55, y - s * 11, 105 }, V3{ 52, -32 + s * 10, 123 },
				  V3{ 42, -32, 116 }, 16, 6 );
		}
		rod( rail, V3{ 0, -100, 129 }, V3{ 0, 100, 129 }, 3.6f );
		// Six low extremities under split condyles. The middle front limb
		// stays below the hasp and turns sideways before rising to its knee.
		for ( float s : { -1.f, 1.f } ) {
			for ( int j = -1; j <= 1; ++j ) {
				bool front = s > 0 && j == 0;
				float f = float( j );
				V3 hip{ 48 * s, 73 * f, front ? 34.f : ( j ? 58.f : 57.f ) };
				V3 knee{ ( j ? 78.f : 85.f ) * s, front ? 27.f : 90 * f, front ? 43.f : 85 + 8 * f - 9 * s };
				V3 ankle{ 65 * s, 104.19f * f, 9 };
				V3 rise{ 13 * s, 3 * f, front ? -2.f : 27.f };
				V3 high = knee + V3{ -10 * s, front ? -7.f : -11 * f, front ? 3.f : 16.f };
				shaft( enamel, oxide, hip, hip + rise, high, knee, Y, V3{ 6.5f, 8.7f, 7.2f }, .8f, 18, 14 );
				shaft( vertebra, tooth, hip, hip + rise + up( front ? 4 : 9 ), high + up( 6 ), knee, Y,
					   V3{ 3.8f, 5.7f, 4.1f }, .74f, 18, 12 );
				V3 elbow = knee + V3{ 25 * s, front ? -10.f : 7 * f, front ? -13.f : -21.f };
				V3 hock = ankle + V3{ -1 * s, front ? 3.f : 5 * f, front ? 11.f : 24.f };
				shaft( vertebra, ivory, knee, elbow, hock, ankle, Y, V3{ 7.4f, 4.74f, 3.2f }, .76f, 24, 14 );
				shaft( rail, oxide, knee, elbow + V3{ 9 * s, 3, -2 }, hock + V3{ 9 * s, -1, 3 }, ankle, Y,
					   V3{ 6.3f, 2.43f, 3.3f }, .93f, 20, 10 );
				for ( float t : { -1.f, 1.f } ) {
					V3 pin = knee + 5.5f * t * Y;
					gem( pin, V3{ 8.4f, 4.3f, 9.8f }, bronze, 13, 9, .23f * f );
					gem( pin + 3.42f * t * Y, V3{ 4.5f, 2.4f, 5.82f }, oxide, 10, 6 );
					gem( pin + 5.4f * t * Y, V3{ 2.7f, 1.6f, 2.43f }, inlay, 8, 5 );
					curl( gum, 2.36f, .48f, pin, elbow + V3{ -7 * s, 4 * t, 0 }, hock + V3{ -10 * s, 5 * t, 0 },
						  ankle, 17, 8 );
					curl( sinew, 1.32f, .46f, hip, hip + rise + 10 * t * Y, high + 12 * t * Y, pin, 14, 6 );
				}
				shaft( bronze, inlay, knee - 6 * s * X, knee + V3{ 5 * s, -4, 19 }, knee + V3{ 17 * s, 3, 11 },
					   knee + V3{ 12 * s, 0, -12 }, Y, V3{ 3.2f, 7.2f, .52f }, .62f, 16, 10 );
				lathe( V3{ ankle.x, ankle.y, 0 }, rail,
					   { { 0, .3f },
						 { 0, 6.6f },
						 { 1, 7.32f },
						 { 3, 6.4f },
						 { 5, 6 },
						 { 8, 3.8f },
						 { 11, 5 },
						 { 13, 3.3f } },
					   16, 5 );
				ring( ankle + up( 1 ), 5.2f, 5.2f, 1.06f, bronze, false, 16 );
				for ( int k = -1; k <= 1; ++k ) {
					float d = float( k );
					V3 nail = ankle + V3{ s * ( 11 - 3 * d * d ), 6.3f * d, -8.35f };
					shaft( vertebra, tooth, ankle, ankle + V3{ 4 * s, 4 * d, 1 }, nail + up( 5 ), nail, Y,
						   V3{ 1.7f, 2.14f, .26f }, .89f, 9, 8 );
				}
			}
		}
		// The handles grew bone along their upper rims. Thin webs ascend
		// between the crests. Leave the lower loops completely open.
		for ( float s : { -1.f, 1.f } ) {
			float y = 58 * s, h = s < 0 ? 36.f : 27.f;
			V3 axle{ 0, y, 129 }, crown = axle + V3{ 0, 6 * s, h };
			for ( float k : { -1.f, 1.f } ) {
				V3 seat = axle + 17 * k * Y;
				link = 0;
				gem( seat, V3{ 6.4f, 6.87f, 5.3f }, bronze, 14, 8 );
				gem( seat + 5.1f * X, V3{ 1.75f, 3.4f, 3.4f }, inlay, 10, 7 );
				link = s < 0 ? 2 : 3;
				V3 b = seat + V3{ 0, 8 * k, 13 }, c = crown + V3{ 0, 19 * k, -8 };
				shaft( bronze, inlay, seat, b, c, crown, X, V3{ 3.8f, 2.52f, 3.2f }, 1.18f, 24, 12 );
				curl( rail, 1.34f, .81f, seat, b + V3{ 3, -6 * k, 0 }, c + V3{ 3, -5 * k, -4 }, crown, 18, 7 );
				shaft( vertebra, tooth, cubic( seat, b, c, crown, .24f ), b + V3{ 1, 6 * k, 9 },
					   c + V3{ 1, 6 * k, 9 }, crown, X, V3{ 2.6f, 3.4f, 1.86f }, .78f, 20, 12 );
				for ( int i = 0; i < 4; ++i ) {
					float t = .34f + .159f * i;
					V3 grip = cubic( seat, b, c, crown, t );
					curl( tooth, 1.26f, .35f, grip + 1.8f * k * Y, grip + V3{ 6, 5 * k, 3 },
						  grip + V3{ 6, -6 * k, 2 }, grip + V3{ 1, -1.5f * k, -1 }, 10, 7 );
				}
			}
			V3 tip = crown + V3{ -3, 27 * s, s < 0 ? 26.f : 16.f };
			auto crest = [&]( float t, float f ) {
				V3 a = crown + V3{ 0, s * ( 16 * f - 6 ), -3 - 7 * f };
				V3 b = crown + V3{ -6 * f, s * ( 23 * f - 14 ), 12 };
				V3 c = tip + V3{ 4, s * ( 14 * f - 47 ), 4 - 19 * f };
				return cubic( a, b, c, tip + V3{ 1, -s * ( 24 - 24 * f ), 8 - 16 * f }, t );
			};
			for ( int i = 0; i < 5; ++i ) {
				float f = .25f * i, length = i == 2 ? 1.f : .75f + .19f * cosf( i * 4 );
				shaft( vertebra, tooth, crest( 0, f ), crest( .38f, f ) + V3{ 1, -6 * s, 0 }, crest( .61f, f ),
					   crest( length, f ), X, V3{ 1.4f, 1.96f, .2f }, 1.3f, 16, 10 );
				if ( i == 4 )
					continue;
				size_t web = m.vertices.size();
				grid(
					gum, 11, 16,
					[&]( float u, float v ) {
						float w = s < 0 ? 1 - u : u;
						float g = f + .25f * w, flute = sinf( .5f * tau * w );
						float top =
							length * ( 1 - w ) + w * ( i == 1 ? 1.f : .75f + .19f * cosf( ( i + 1 ) * 4 ) );
						float t = v * ( .86f - .16f * flute );
						return cubic( crest( 0, g ), crest( .38f, g ) + V3{ 1, -6 * s, 0 }, crest( .61f, g ),
									  crest( top, g ), t ) +
							   flute * V3{ -2.1f + .35f * sinf( t * 15 + w * 8 ), 0, -1 };
					},
					false );
				for ( size_t v = web; v < m.vertices.size(); ++v ) {
					auto& p = m.vertices[v];
					float f = square( sinf( .5f * tau * p.uv.x ) );
					p.uv.z = p.uv.x == 1 ? 0.f : -f * p.uv.y;
					shade( p, lining, f * ( 1 - .52f * p.uv.y ) );
				}
			}
			gem( crown, V3{ 4.13f, 6.22f, 5.16f }, bronze, 16, 10 );
			gem( crown + 3 * X, V3{ 2.2f, 3.7f, 3.7f }, garnet, 12, 9 );
		}
		// A hanging escutcheon, scalloped on the sides and deep enough
		// for a real shadow inside the recessed keyhole.
		link = 0;
		rod( oxide, V3{ 51, -9, 87 }, V3{ 51, 9, 87 }, 2.96f );
		link = 4;
		for ( float s : { -1.f, 1.f } ) {
			shaft( bronze, inlay, V3{ 51, 6 * s, 87 }, V3{ 55, 17 * s, 91 }, V3{ 58, 10 * s, 77 },
				   V3{ 58, 6 * s, 71 }, X, V3{ 2.4f, 1.99f, 2.17f }, 1, 17, 10 );
		}
		auto shield = []( float a, float scale, float x ) {
			float q = cosf( a ), z = sinf( a ), w = 1 + .114f * sinf( 5 * a ) + .062f * cosf( 8 * a );
			return V3{ x, scale * w * q * ( 12 + 3 * z ), 61 + scale * w * ( 14 * z - 2 * q * q ) };
		};
		grid( bronze, 64, 14, [&]( float u, float v ) {
			float a = tau * u, b = ( v - .5f ) * 3.12f;
			return shield( a, .91f * cosf( b ), 58.8f + 4.4f * sinf( b ) );
		} );
		grid( inlay, 8, 64, [&]( float u, float v ) {
			return shield( tau * v, .925f + .113f * cosf( tau * u ), 59.5f - 2 * sinf( tau * u ) );
		} );
		gem( V3{ 63, 0, 62 }, V3{ 1.34f, 6.69f, 9.4f }, enamel, 20, 12 );
		ring( V3{ 63.4f, 0, 62 }, 6.5f, 8.76f, .69f, inlay, true, 32 );
		gem( V3{ 64.2f, 0, 64 }, V3{ .46f, 2.67f, 2.82f }, abyss, 14, 8 );
		shaft( abyss, pupil, V3{ 64.2f, 0, 56 }, V3{ 64.38f, 0, 59 }, V3{ 64.29f, 0, 61 }, V3{ 64.35f, 0, 63 },
			   Y, V3{ 2.33f, 1.47f, 1.27f }, .21f, 7, 10 );
		gem( V3{ 64.57f, 0, 64 }, V3{ .32f, .92f, 1.56f }, iris, 10, 6 );
		for ( float s : { -1.f, 1.f } ) {
			curl( inlay, .68f, .35f, V3{ 61, 10 * s, 64 }, V3{ 64, 13 * s, 56 }, V3{ 62, 3 * s, 54 },
				  V3{ 60, 0, 46 }, 13, 7 );
			gem( V3{ 62, 8.55f * s, 65 }, V3{ 1.3f, 1.23f, 1.7f }, garnet, 9, 6 );
		}
	}
	void censer() {
		// The incense escaped as two branching lungs. Their open slits echo
		// the windows between the ribs of the censer below.
		const Paint verdigris( 0x447376, 33, .48f ), copper( 0xbe7043, 33, .37f ), bronze( 0x68503d, 33, .44f ),
			soiled( 0x2f3035, 33, .51f ), cut( 0xe6ba74, 33, .29f ), porcelain( 0xd8ccb2, 38, .43f ),
			horn( 0x99694f, 38, .51f ), turquoise( 0x316967, 38, .26f ), skin( 0xd8ae93, 39, .45f ),
			blanched( 0xe0c9ac, 39, .52f ), mottled( 0x917078, 39, .42f ), scar( 0xb65746, 39, .39f ),
			vein( 0x55304b, 39, .42f, 0, TissueSite::Vessel ),
			marrow( 0x65233c, 40, .23f, 0, TissueSite::Marrow ), lining( 0xae3441, 40, .22f ),
			oil( 0xe58a65, 40, .18f ), white( 0xf2e1bb, 40, .16f ), amber( 0xffad3b, 34, .23f, .77f ),
			furnace( 0xff682d, 34, .31f, .57f ), pitch( 0x170d1b, 38, .14f );
		const V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
		auto sq = []( float k ) { return k * k; };
		auto hill = [&]( float k ) { return expf( -sq( k ) ); };
		auto paint = []( Vertex& v, const Paint& p, float t ) {
			v.c.xyz += std::clamp( t, 0.f, 1.f ) * ( p.tint - v.c.xyz );
		};
		auto taper = []( float t ) { return t == 0 || t == 1 ? 0.f : sinf( .5f * tau * t ); };
		auto cubic = []( V3 a, V3 b, V3 c, V3 d, float t ) {
			float k = 1 - t;
			return k * k * k * a + 3 * k * k * t * b + 3 * k * t * t * c + t * t * t * d;
		};
		// A flattened shaft with independent knuckles, a ridged crown and
		// a dark underside. Cross sections are perpendicular to its curve.
		auto shaft = [&]( Paint base, Paint crown, V3 a, V3 b, V3 c, V3 d, V3 across, V3 radii, float depth,
						  int n, int h, float drive = 0.f ) {
			const size_t first = m.vertices.size();
			grid( base, n, h, [&]( float u, float t ) {
				const float k = 1 - t, q = tau * u, swell = taper( t );
				V3 T = unit( sq( k ) * ( b - a ) + 2 * k * t * ( c - b ) + sq( t ) * ( d - c ) );
				V3 B = unit( simd_cross( T, across ) ), A = simd_cross( B, T );
				float r = radii.x * k + radii.z * t + ( radii.y - .5f * ( radii.x + radii.z ) ) * sq( swell );
				r *= 1 + .075f * cosf( 3 * q - 2 * t ) + .046f * sinf( 5 * q + 5 * t );
				return cubic( a, b, c, d, t ) + r * ( A * cosf( q ) + depth * B * sinf( q ) );
			} );
			for ( size_t i = first; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				float q = tau * v.uv.x, t = v.uv.y, f = taper( t );
				paint( v, crown, .22f + .57f * hill( 2.9f * sinf( q + .41f * t ) ) + .19f * f );
				v.c.xyz *= .69f + .27f * f + .12f * cosf( 3 * q - 2 * t );
				v.uv.z = drive * sq( f ) * cosf( q );
			}
		};

		// A bent bronze bail. The lower knuckle is fixed at z=244 cm.
		link = 0;
		size_t start = m.vertices.size();
		grid( bronze, 16, 56, [&]( float u, float v ) {
			float q = tau * u, a = tau * v;
			float r = 3.1f + 1.7f * sq( sinf( a ) ) + .6f * cosf( 5 * a + q ) + .32f * cosf( 4 * q - 8 * a );
			return V3{ -r * sinf( q ), ( 18 + r * cosf( q ) ) * cosf( a ) + 4.5f * ( 1 + sinf( a ) ),
					   267 + ( 23 + r * cosf( q ) ) * sinf( a ) };
		} );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float q = tau * v.uv.x, a = tau * v.uv.y;
			paint( v, verdigris, .39f + .32f * sinf( 3 * a + q ) );
			paint( v, cut, hill( 3.6f * sinf( 2 * q - 4 * a ) ) );
		}
		for ( int j = 0; j < 9; ++j ) {
			float a = .18f + .347f * j;
			V3 p{ 0, 18 * cosf( a ) + 4.5f * ( 1 + sinf( a ) ), 267 + 23 * sinf( a ) };
			gem( p, V3{ 4.86f, 5.4f, 3.2f }, j % 3 ? copper : verdigris, 12, 8, a );
			gem( p + 4.4f * X, V3{ 1.25f, 1.74f, 1.57f }, cut, 8, 5 );
		}
		gem( up( 244 ), V3{ 8, 9, 6.9f }, copper, 26, 14 );
		gem( V3{ 7, 0, 244 }, V3{ 2.3f, 5.1f, 5.1f }, turquoise, 18, 10 );
		link = 1;
		lathe( up( 0 ), bronze, { { 229, 3 }, { 232, 9 }, { 234, 10 }, { 236, 9 }, { 238, 5 }, { 244, 4 } }, 32,
			   8 );
		// Alternate the link planes along all four chains. The shoulders
		// and the socket above carry the open ends of the chain.
		for ( float front : { -1.f, 1.f } )
			for ( float side : { -1.f, 1.f } ) {
				V3 foot{ 46 * front, 37 * side, 92 }, top{ 4 * front, 3 * side, 234 };
				V3 step = ( top - foot ) / 12.f, T = unit( step ), base = unit( simd_cross( T, Z ) );
				float length = simd_length( step );
				for ( int j = 0; j < 12; ++j ) {
					V3 A = j % 2 ? simd_cross( T, base ) : base, B = simd_cross( A, T );
					V3 p = foot + ( j + .5f ) * step;
					grid( ( j + int( side ) ) % 3 ? bronze : verdigris, 7, 18, [&]( float u, float v ) {
						float q = tau * u, t = tau * v;
						float f = 1.18f + .093f * cosf( 4 * q - 2 * t );
						return p + T * ( ( .646f * length + f * cosf( q ) ) * cosf( t ) ) +
							   A * ( ( .296f * length + f * cosf( q ) ) * sinf( t ) ) + B * ( f * sinf( q ) );
					} );
				}
				gem( foot, V3{ 7.7f, 7.3f, 8.2f }, verdigris, 18, 12 );
				gem( foot + 6.f * front * X, V3{ 2.8f, 4.4f, 4.4f }, cut, 12, 7 );
				gem( foot + 8.f * front * X, V3{ 1.7f, 2.6f, 2.6f }, turquoise, 10, 6 );
				if ( front < 0 ) {
					shaft( verdigris, copper, V3{ -44, 31 * side, 55 }, V3{ -53, 33 * side, 62 }, foot - 17 * Z,
						   foot, Y, V3{ 6.5f, 4.5f, 5.7f }, .86f, 12, 19 );
					shaft( horn, porcelain, foot, foot + 13 * Z, V3{ -38, 32 * side, 121 },
						   V3{ -14, 6 * side, 145 }, Y, V3{ 5.1f, 3.6f, 4.5f }, .76f, 12, 21 );
				}
			}

		// Give the drop a single contact point. The whole finial lies
		// inside the sphere swept by that point.
		uint32_t toe = uint32_t( m.vertices.size() );
		m.vertices.push_back( Vertex{ { 0, 0, 0, turquoise.tag },
									  { 0, 0, -1, turquoise.rough },
									  { turquoise.tint.x, turquoise.tint.y, turquoise.tint.z, 0 },
									  { 0, 0, 0, 1 } } );
		lathe( up( 0 ), turquoise, { { 1, 1 }, { 4, 3.3f }, { 12, 6.6f }, { 17, 6.9f }, { 23, 4 }, { 25, 2 } },
			   22, 7 );
		for ( uint32_t j = 0; j < 22; ++j )
			m.indices.insert( m.indices.end(), { toe, toe + 1 + ( j + 1 ) % 22, toe + 1 + j } );
		lathe( up( 0 ), copper,
			   { { 17, 6.9f }, { 20, 8 }, { 21.5f, 7 }, { 22, 4 }, { 26, 6 }, { 29, 15 }, { 32, 18 } }, 40,
			   10 );
		ring( up( 20 ), 7.8f, 7.8f, .93f, cut, false, 32 );
		// The hammered rim has a rolled return, interruptions of different
		// depth, and green scale tucked behind the bright ridge.
		const Knot bowl[] = { { 26, 4 },  { 30, 17 }, { 36, 32 }, { 40, 42 }, { 45, 51 }, { 49, 56 },
							  { 50, 59 }, { 52, 60 }, { 54, 60 }, { 55, 58 }, { 56, 57 }, { 57, 58 },
							  { 58, 60 }, { 60, 60 }, { 61, 56 }, { 59, 54 }, { 54, 53 }, { 48, 46 },
							  { 44, 35 }, { 38, 20 }, { 36, 4 } };
		start = m.vertices.size();
		grid( bronze, 144, 20, [&]( float u, float v ) {
			float a = tau * u, t = 20 * v;
			int j = std::min( 19, int( t ) );
			float k = t - j;
			float r = ( 1 - k ) * bowl[j].r + k * bowl[j + 1].r;
			float z = ( 1 - k ) * bowl[j].z + k * bowl[j + 1].z;
			float bite = hill( 12 * sinf( a - .85f ) ) + .57f * hill( 17 * sinf( a * 3 + 2 ) );
			float dent = .64f * cosf( 4 * a + .66f * z ) + .38f * sinf( 16 * a + .08f * z );
			r += dent + 1.43f * cosf( 12 * a + .16f * z ) * hill( ( z - 41 ) / 8 );
			return polar( a, r, z + .84f * sinf( 2 * a - .6f ) - 4 * bite * hill( ( t - 13 ) / 3 ) );
		} );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float t = v.uv.y * 20, a = v.uv.x * tau;
			paint( v, verdigris,
				   .26f + .44f * sinf( 7 * a + 1.8f * cosf( 3 * a ) - .7f * t ) +
					   .19f * cosf( 23 * a + .8f * t ) );
			paint( v, soiled, .65f * hill( ( t - 10 ) / 1.9f ) + .7f * hill( ( t - 17 ) / 2 ) );
			paint( v, cut, ( .74f + .22f * cosf( 17 * a ) ) * ( hill( t - 7 ) + hill( t - 13 ) ) );
		}
		for ( int j = 0; j < 16; ++j ) {
			float a = tau * j / 16;
			shaft( verdigris, copper, polar( a - .15f, 11, 29 ), polar( a - .23f, 29, 28 ),
				   polar( a - .16f, 48, 39 ), polar( a, 57, 52 ), polar( a + tau * .25f, 1, 0 ),
				   V3{ 1.2f, 5.3f, 2.8f }, .61f, 12, 16 );
			gem( polar( a, 59, 53 ), V3{ 2.4f, 2.45f, 2.6f }, cut, 9, 6 );
			float h = 11 + 9 * sq( cosf( 2.6f * j ) );
			V3 pend = polar( a - .14f, 38, 38 - h );
			curl( copper, .87f, .51f, polar( a - .14f, 39, 39 ), polar( a - .1f, 40, 32 ), pend + 3.f * Z, pend,
				  6, 5 );
			gem( pend, V3{ 1.53f, 1.61f, 3.76f }, j % 3 ? turquoise : copper, 8, 6 );
		}

		// The central air sac is tethered into the bowl. The front wall
		// balloons behind the socket, the upper part narrows into a folded
		// trachea. A second winding capillary field crosses its fibres.
		auto sac = [&]( float a, float t ) {
			float z = 39 + 117 * t;
			float pulse = hill( ( z - 80 ) / 30 ), neck = hill( ( z - 135 ) / 25 );
			float fold = 7 * a + 3.7f * sinf( 2.2f * t ) + 2.1f * cosf( 4 * a - 11 * t );
			float r = 18 + 16 * ( 1 - t ) + 10 * pulse - 5 * neck;
			r += 1.7f * sinf( fold ) + 1.1f * sinf( 4 * a - 19 * t ) +
				 ( .38f + neck ) * cosf( 1.17f * z + 2 * sinf( a ) );
			return polar( a, r, z ) +
				   V3{ 2.2f * pulse + 5 * neck * sinf( 9 * t ), 3.85f * sinf( 8 * t ) * taper( t ), 0 };
		};
		start = m.vertices.size();
		grid( scar, 88, 78, [&]( float u, float t ) { return sac( tau * u, t ); } );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float t = v.uv.y, a = v.uv.x * tau, z = v.p.z;
			float fold = 7 * a + 3.7f * sinf( 2.2f * t ) + 2.1f * cosf( 4 * a - 11 * t );
			float vessel = 5 * a + 3 * sinf( 9 * t + 2 * cosf( a ) ) + .43f * sinf( 33 * t - 4 * a );
			float veinlet =
				.58f * hill( 6.4f * sinf( vessel ) ) + .35f * hill( 7 * sinf( 2 * vessel + 6 * t + .7f ) );
			paint( v, marrow, .44f + .3f * cosf( fold ) + .18f * cosf( 27 * t + 5 * a ) );
			paint( v, blanched, ( .46f + .4f * cosf( 1.17f * z + 2 * sinf( a ) ) ) * hill( ( z - 137 ) / 23 ) );
			paint( v, vein, veinlet );
			v.n.w += .09f * cosf( vessel );
			v.uv.z = .91f * cosf( a ) * sq( taper( t ) );
		}
		for ( int j = 0; j < 10; ++j ) {
			float a = ( j + .5f ) * tau / 10, k = sinf( 7.2f * j );
			V3 A = polar( a, 1, 0 ), B = polar( a + .25f * tau, 1, 0 );
			V3 root = polar( a, 54, 55 ), rootTip = polar( a + .15f, 35, 82 + 3 * k );
			shaft( lining, skin, root, root + 19 * Z, rootTip + 12 * A, rootTip, B, V3{ 5, 8, 4 }, .8f, 10, 12,
				   .53f );
			if ( !j || j == 9 )
				continue;
			// Openwork arch. The long radial stay runs clear of the sac
			// at its middle. A short bony tie returns to it from behind.
			V3 apex = polar( a + .1f, 14, 151 );
			V3 b = polar( a - .19f, 68, 92 ), c = polar( a + .16f, 51 + 7 * k, 138 );
			shaft( horn, porcelain, root, b, c, apex, B, V3{ 6, 4.95f + .67f * k, 2.95f }, .72f, 16, 28 );
			auto arch = [&]( float t ) { return cubic( root, b, c, apex, t ); };
			curl( copper, 1.73f, .83f, root + A * 3, b + 4 * A, c + 4 * A, apex + 1.52f * A, 24, 7 );
			V3 p = arch( .45f );
			shaft( vein, scar, p, p + 16 * Z - 9 * B, sac( a - .19f, .74f ) + 9 * A, sac( a - .15f, .77f ) - A,
				   B, V3{ 3.6f, 2.4f, 4.3f }, .68f, 9, 14, -.7f );
			gem( p + 2.74f * A, V3{ 3.7f, 3.7f, 5.9f }, copper, 12, 7, .16f * k );
			gem( p + 5.1f * A, V3{ 2.24f, 2.24f, 4.18f }, j % 3 ? turquoise : furnace, 10, 6 );
			V3 q = arch( .68f );
			shaft( bronze, cut, q, q + 6 * A + 8 * Z, q + 7 * A + 17 * Z + 5 * B, q + 3 * A + 21 * Z + 9 * B, B,
				   V3{ 2.24f, 2.56f, .21f }, .61f, 8, 10 );
		}
		// Long exposed cheek arches bridge the two missing staves. The eye
		// can look through them while the heavy brow stays with the bowl.
		for ( float s : { -1.f, 1.f } ) {
			V3 A{ 46, 37 * s, 92 }, B{ 40, 28 * s, 56 }, C{ 13, 8 * s, 147 };
			shaft( horn, porcelain, B, V3{ 57, 31 * s, 63 }, V3{ 54, 36 * s, 75 }, A, Y, V3{ 6.8f, 4.9f, 7.1f },
				   .77f, 16, 21 );
			shaft( horn, porcelain, A, V3{ 48, 37 * s, 124 }, V3{ 34, 9 * s, 125 }, C, Y,
				   V3{ 6.2f, 5.7f, 3.2f }, .67f, 16, 25 );
			shaft( marrow, scar, V3{ 43, 12 * s, 81 }, V3{ 41, 38 * s, 88 }, V3{ 40, 21 * s, 133 },
				   V3{ 6, 8 * s, 133 }, Y, V3{ 5, 8, 3.5f }, .68f, 14, 21, .53f );
			shaft( mottled, blanched, V3{ 47, 23 * s, 71 }, V3{ 60, 35 * s, 103 - 5 * s },
				   V3{ 45, 11 * s, 103 }, V3{ 29, 2 * s, 112 }, Y, V3{ 5, 8.4f, 5.1f }, .82f, 18, 24, .41f );
			for ( int j = 0; j < 4; ++j ) {
				float k = j - 1.5f;
				curl( j % 2 ? vein : scar, 1.17f, .29f, V3{ 48, 24 * s, 82 + k },
					  V3{ 57, ( 30 + k ) * s, 98 - 5 * s }, V3{ 50, ( 17 + 2 * k ) * s, 108 },
					  V3{ 32, ( 4 + k ) * s, 108 }, 15, 5 );
			}
		}
		lathe( up( 0 ), verdigris,
			   { { 141, 12 },
				 { 143, 19 },
				 { 144, 20 },
				 { 146, 16 },
				 { 148, 16 },
				 { 150, 20 },
				 { 153, 19 },
				 { 154, 11 } },
			   48, 9 );
		ring( up( 150 ), 19.3f, 19.3f, 1.3f, cut, false, 44 );
		gem( up( 151 ), V3{ 14, 18, 9 }, lining, 32, 16 );

		// Form the orbital skin as a return from a tightly fitted waterline
		// over the cheek to the wall. The broad lower fold breaks in the
		// inner corner. Only the globe and its pigments move in the socket.
		const V3 socket{ 53, 0, 76 };
		constexpr float radius = 19;
		auto lid = [&]( float a, float t ) {
			float sn = sinf( a ), cs = cosf( a );
			float y = ( 16.8f + 18 * t ) * cs;
			float z = ( 9.6f + 1.31f * sn + 16.8f * t ) * sn + .137f * y - 1.14f * cs * cs;
			float rim = sqrtf( std::max( 3.24f, sq( radius ) - sq( y ) - sq( z ) ) );
			float fold = 4.1f * hill( ( t - .185f ) / .095f ) + 2.6f * hill( ( t - .415f ) / .1f ) +
						 ( 6.6f + 2.57f * sn ) * hill( ( t - .672f ) / .12f );
			float seam = ( .73f * sinf( 18 * a + 5 * t ) + .36f * cosf( 31 * a - 9 * t ) ) * sq( taper( t ) );
			float x = rim + 1.27f + fold + seam - 22 * sq( std::max( 0.f, ( t - .684f ) / .316f ) );
			return socket + V3{ x, y, z };
		};
		start = m.vertices.size();
		grid( skin, 128, 36, [&]( float u, float t ) { return lid( -tau * u, t ); } );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float t = v.uv.y, a = -tau * v.uv.x;
			float seam = .72f * hill( ( t - .31f ) / .057f ) + .84f * hill( ( t - .536f ) / .063f );
			float stain = .28f + .37f * cosf( 3 * a + 4 * t ) + .19f * sinf( 11 * a - 8 * t );
			float red = hill( ( t - .13f ) / .11f ) +
						.56f * hill( 4 * sinf( 12 * a + 7 * t + .5f * sinf( 17 * t + 4 * a ) ) );
			paint( v, mottled, stain );
			paint( v, scar, red * .83f );
			paint( v, vein, seam );
			paint( v, blanched, ( .46f + .26f * sinf( a ) ) * hill( ( t - .65f ) / .137f ) );
			v.n.w += .068f * seam - .074f * red;
			v.uv.z = ( .83f - 1.69f * seam ) * sq( taper( t ) );
		}
		start = m.vertices.size();
		grid( lining, 116, 8, [&]( float u, float t ) {
			return lid( -tau * u, .082f * t - .053f ) + X * ( 1.29f * taper( t ) - 1.185f * ( 1 - t ) );
		} );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			paint( v, oil, .56f * hill( ( v.uv.y - .59f ) / .17f ) );
			v.uv.z = -.41f * sq( taper( v.uv.y ) );
		}
		// Fine curled lashes and a weeping outside corner.
		for ( int j = 0; j < 27; ++j ) {
			float a = .2f + j * .105f + .025f * cosf( 7.63f * j ), f = sinf( a ),
				  h = 5.2f + 2.65f * sinf( 9.7f * j );
			V3 p = lid( a, .173f );
			curl( j % 5 ? jet : horn, .51f, .055f, p - X * .72f, p + X * 2.8f,
				  p + V3{ 5, 1.52f * cosf( a ), .65f * h * f }, p + V3{ 3, 3.7f * cosf( a ), h * f }, 8, 5 );
		}
		for ( float s : { -1.f, 1.f } ) {
			V3 p = lid( s < 0 ? 3.58f : 5.82f, .18f );
			V3 d = p + V3{ -3, 3 * s, -16 + 3 * s };
			curl( lining, 1.26f, .39f, p - X, p + X - 6 * Z, d + 3 * Z, d, 12, 7 );
			gem( d, V3{ 1.31f, 1.31f, 2.87f }, oil, 12, 8 );
		}
		link = 4;
		start = m.vertices.size();
		gem( socket, V3{ radius, radius, radius }, white, 64, 36 );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			V3 n = ( v.p.xyz - socket ) / radius;
			float p = 11 * n.z + 2.4f * sinf( 7 * n.y + 5 * n.z ) + .49f * cosf( 19 * n.y - 4 * n.z );
			float network = .5f * hill( 8 * sinf( p ) ) + .31f * hill( 7 * sinf( 1.75f * p + 2 * n.y ) );
			paint( v, lining, ( .33f + network ) * std::clamp( 3 * ( .96f - n.x ), 0.f, 1.f ) );
		}
		// A dark horizontal pupil cuts across the amber disc. The coloured
		// spokes meet its scalloped edge and fade under the outer rim.
		auto cornea = [&]( float a, float t ) {
			float sn = sinf( a ), cs = cosf( a );
			float r = .47f * ( 1 - t ) + t * ( .213f + .018f * cosf( 7 * a ) );
			float y = r * cs, z = sn * r * ( 1 - .695f * t ) + .089f * y;
			float x = sqrtf( 1 - y * y - z * z ) + .009f + .012f * t;
			return socket + radius * V3{ x, y, z };
		};
		start = m.vertices.size();
		grid( amber, 112, 16, [&]( float u, float v ) { return cornea( tau * u, v ); } );
		for ( size_t i = start; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			float a = tau * v.uv.x, t = v.uv.y;
			float ray = .49f + .29f * cosf( 34 * a + 2.4f * t ) + .22f * sinf( 49 * a - 4.1f * t );
			float rim = hill( 9 * t ) + .84f * hill( 12 * ( 1 - t ) );
			paint( v, furnace, .53f * ray + .19f * t );
			paint( v, pitch, rim + .39f * ray );
			v.c.w *= ( .53f + ray ) * ( 1 - rim );
		}
		grid( pitch, 80, 10, [&]( float u, float t ) {
			V3 k = ( cornea( tau * u, 1 ) - socket ) / radius;
			float f = 1 - .989f * t;
			return socket + radius * V3{ sqrtf( 1 - sq( k.y * f ) - sq( k.z * f ) ) + .021f + .008f * t,
										 k.y * f, k.z * f };
		} );
		gem( socket + V3{ 19.48f, 0, 0 }, V3{ .13f, .53f, .52f }, pitch, 8, 6 );
		gem( cornea( 2.35f, .56f ), V3{ .61f, 1.08f, .73f }, salt, 12, 7, .45f );

		// Two lungs forced up through the chimney. The short one has a
		// wider distal sac. Bent fretwork traps thin cords of dried resin
		// between the living lamellae, leaving air through the intervals.
		for ( float side : { -1.f, 1.f } ) {
			link = side < 0 ? 2 : 3;
			float height = side < 0 ? 169.f : 133.f;
			int rows = side < 0 ? 7 : 5;
			auto frame = [&]( float t, float edge ) {
				float f = sinf( .5f * tau * t ), w = 2 + ( side < 0 ? 27 : 33 ) * f * f + 4 * f;
				float y =
					5 + 95 * ( 1 - ( 1 - t ) * ( 1 - t ) * ( 1 - t ) ) - 19 * t * t + 7 * sinf( 8 * t ) * f;
				if ( side < 0 )
					y += 12 * f * f;
				float x = 13 * side * sinf( 5.1f * t ) + 8 * edge * sinf( 6 * t + side ) * f;
				float h = 150 + height * t + edge * ( 9 * side * f - 5 * sinf( 6 * t ) );
				return V3{ x, side * ( y + edge * w ), h };
			};
			for ( float edge : { -1.f, 1.f } ) {
				// The whitish cortical ridge grows over the torn outer skin.
				start = m.vertices.size();
				grid( edge < 0 ? skin : horn, 16, 69, [&]( float u, float t ) {
					float q = tau * u;
					V3 T = unit( frame( t + .002f, edge ) - frame( t - .002f, edge ) );
					V3 B = unit( simd_cross( T, X ) ), A = simd_cross( B, T );
					float k = 2.83f + 4.98f * ( 1 - t ) + 1.73f * sq( taper( t ) ) +
							  .82f * cosf( 41 * t + .5f * edge );
					float r = k * ( 1 + .114f * cosf( 3 * q - 5 * t ) + .067f * sinf( 6 * q + 19 * t ) );
					return frame( t, edge ) + r * ( 1.11f * cosf( q ) * A + .85f * sinf( q ) * B );
				} );
				for ( size_t i = start; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float t = v.uv.y, a = tau * v.uv.x;
					float valley = .5f + .36f * sinf( 3 * a - 5 * t ) + .14f * sinf( 17 * a - 15 * t );
					paint( v, edge < 0 ? scar : bronze, valley * .78f );
					paint( v, porcelain,
						   .39f + .2f * edge + .29f * cosf( 3 * a - 5 * t ) + .19f * cosf( 41 * t ) );
					paint( v, vein, .63f * hill( 5 * sinf( 3 * a - 5 * t + .3f * sinf( 23 * t ) ) ) );
					v.uv.z = edge < 0 ? .53f * sq( taper( t ) ) * cosf( a ) : 0.f;
				}
				V3 point = frame( 1, edge );
				float h = side < 0 ? 25.f : 15.f;
				shaft( horn, porcelain, frame( .95f, edge ), point + 6 * Z, point + V3{ 5, -5 * side, h },
					   point + V3{ 4, -( 18 + 7 * edge ) * side, h + 8 * edge }, X, V3{ 4, 2.7f, .19f }, .64f,
					   12, 19 );
			}
			for ( int j = 0; j < rows; ++j ) {
				float t0 = .165f + .717f * j / ( rows - 1 );
				float phase = j * 5.21f + side, turn = .038f * cosf( phase );
				float depth = 1.4f + .7f * cosf( phase );
				auto span = [&]( float v ) {
					float f = sinf( tau * .5f * v );
					return frame( t0 + turn * v - .026f * f, 2 * v - 1 ) +
						   X * ( f * ( 4 + depth * sinf( 6 * v + phase ) ) );
				};
				// Raised pleats taper into the middle of each band. The
				// channel on the front receives a continuous branching vein.
				auto gill = [&]( float q, float v ) {
					V3 T = unit( span( v + .002f ) - span( v - .002f ) );
					V3 B = unit( simd_cross( T, X ) ), A = simd_cross( B, T );
					float edge = .5f + .5f * cosf( tau * v ),
						  r = 5.1f + 3.7f * edge + .84f * cosf( phase + 9 * v );
					float angle = q + .26f * sinf( 5 * v + phase );
					float pleat = 1 + .125f * sinf( 4 * angle ) + .078f * cosf( 7 * angle + 7 * v );
					float n = r * pleat * ( .73f * cosf( q ) + .104f * sinf( 15 * v + phase ) );
					return span( v ) + n * A + r * pleat * sinf( q ) * B;
				};
				start = m.vertices.size();
				grid( mottled, 22, 30, [&]( float u, float v ) { return gill( tau * u, v ); } );
				for ( size_t i = start; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float a = tau * v.uv.x, t = v.uv.y;
					float k = .45f + .23f * sinf( 4 * a + 3 * t + phase ) + .14f * cosf( 13 * a - 17 * t );
					float fold = sinf( 2 * a + .82f * sinf( 6 * t + phase ) );
					paint( v, skin, k );
					paint( v, lining, .76f * hill( 3.6f * fold ) );
					paint( v, blanched, .61f * hill( 3 * ( fold - .81f ) ) );
					paint( v, vein, .61f * hill( 6 * sinf( 26 * t + 1.4f * sinf( 5 * a + phase ) + 4 * a ) ) );
					v.n.w += .07f * fold;
					v.uv.z = sq( taper( t ) ) * ( .76f * cosf( a ) - .18f * fold );
				}
				auto capillary = [&]( float t ) {
					return .15f + .36f * sinf( 7 * t + phase ) + .12f * cosf( 18 * t );
				};
				for ( float f : { 0.f, 2.73f } ) {
					grid( f == 0 ? marrow : vein, 6, 24, [&]( float u, float t ) {
						float a = capillary( t ) + f, q = tau * u;
						V3 T = unit( span( t + .002f ) - span( t - .002f ) ), B = unit( simd_cross( T, X ) );
						return gill( a, t ) +
							   ( .86f + .28f * cosf( 11 * t + phase ) ) * ( cosf( q ) * X + sinf( q ) * B );
					} );
				}
				for ( int n = 0; n < 4; ++n ) {
					float t = .17f + .171f * n, a = capillary( t ), s = n % 2 ? 1.f : -1.f;
					curl( n % 2 ? vein : lining, .71f, .076f, gill( a, t ),
						  gill( a + .19f * s, t + .07f ) + .9f * X, gill( a + .53f * s, t + .13f ) + 1.41f * X,
						  gill( a + .91f * s, t + .177f ) - .37f * X, 9, 5 );
				}
				V3 knee = frame( t0 + turn, 1 ), out = side * Y;
				shaft( horn, porcelain, knee - 3 * Z, knee + 11 * out, knee + 18 * out + 12 * Z,
					   knee + ( 13 + 6 * depth ) * out + ( 18 + 5 * depth ) * Z - 6 * X, X,
					   V3{ 6.6f, 3.7f, .23f }, .79f, 12, 17 );
				gem( knee + 4.7f * X, V3{ 4.6f, 6.4f, 5.42f }, horn, 13, 9, turn * 7 );
				gem( knee + 8.1f * X, V3{ 2.1f, 3.62f, 2.71f }, scar, 10, 6 );
				gem( knee + 9.75f * X, V3{ 1.12f, 2.29f, 1.76f }, j % 3 ? copper : furnace, 8, 5 );
				// A cluster of split fibres hangs off the torn side. Length
				// and rake change at each break, leaving the opposite edge bare.
				for ( int n = 0; n < 5; ++n ) {
					float k = ( n - 2 ) * 1.76f, f = sinf( 9.27f * n + phase );
					V3 p = knee + ( 1.8f * k ) * Z + X * k + 3 * out;
					V3 d = p + V3{ -9 + 7 * f, side * ( 10 + 7 * depth + 6 * f ), -17 - 13 * f };
					curl( n % 2 ? vein : scar, 1.41f - .11f * n, .063f, p, p + ( 8 + 2 * f ) * out + 5 * Z,
						  d + 13 * Z, d, 12, 5 );
				}
			}
			// Mineral smoke peels off the tips in narrow curls.
			for ( int j = 0; j < 7; ++j ) {
				float t = .78f + .028f * j, f = sinf( 17.16f * j + side );
				V3 p = frame( t, 1 ), tail = frame( 1, 1 ) + V3{ 17 * f, side * ( 10 + 6 * f ), 14 + 13 * f };
				curl( j % 2 ? jet : horn, 1.3f, .074f, p, p + V3{ 12 * f, 19 * side, 22 },
					  tail + V3{ 14, -13 * side, 13 }, tail, 15, 6 );
			}
		}
	}
	void hatchment() {
		// Two heirs were made to hear a single confession. The cartilage has
		// grown through the cracked black lozenge and down into the funeral silk.
		const Paint ebon( 0x27202b, 38, .34f ), split( 0x784a35, 38, .56f ),
			ossicle( 0xe4cba1, 38, .38f, 0, TissueSite::Bone ), stain( 0x945b46, 38, .48f ),
			filigree( 0xc58d4d, 33, .31f ), oxide( 0x4f736b, 33, .51f ), cool( 0xc59c8a, 39, .48f ),
			warm( 0xb15d54, 39, .43f ), pallor( 0xe3bd96, 39, .44f ), bruise( 0x593446, 39, .5f ),
			sinew( 0xa1403a, 39, .45f, 0, TissueSite::Tendon ),
			artery( 0x732334, 39, .37f, 0, TissueSite::Vessel ),
			vein( 0x453047, 39, .45f, 0, TissueSite::Vessel ), lining( 0x7f2234, 40, .24f ),
			blood( 0xc34d42, 40, .19f ), crypt( 0x200d1c, 40, .27f ), seed( 0xffb85c, 34, .22f, .83f ),
			damask( 0x542133, 36, .63f ), velvet( 0x292435, 37, .65f ), braid( 0x8e6652, 37, .52f );
		const V3 X{ 1, 0, 0 };
		auto sq = []( float v ) { return v * v; };
		auto bell = [&]( float v ) { return expf( -sq( v ) ); };
		auto bound = []( float v ) { return std::clamp( v, 0.f, 1.f ); };
		auto dome = []( float t ) { return t * ( 4 - 4 * t ); };
		auto wash = [&]( Vertex& v, const Paint& paint, float a ) {
			v.c.xyz += ( paint.tint - v.c.xyz ) * bound( a );
		};
		// A broad ligament, cut shaft or rolled fold. Radius at each insertion
		// is independent of the belly. The flat of the cut follows the curve.
		auto span = [&]( Paint surface, Paint lip, V3 a, V3 b, V3 c, V3 d, V3 width, float thick, int steps,
						 int around, float lift = 0.f ) {
			size_t first = m.vertices.size();
			grid( surface, around, steps, [&]( float u, float t ) {
				float r = 1 - t, q = tau * u;
				V3 tangent = unit( r * r * ( b - a ) + 2 * r * t * ( c - b ) + t * t * ( d - c ) );
				V3 side = unit( simd_cross( tangent, X ) ), front = simd_cross( side, tangent );
				V3 p = r * r * r * a + 3 * r * r * t * b + 3 * r * t * t * c + t * t * t * d;
				float h = width.x * r + width.z * t;
				float size = h + ( width.y - h ) * dome( t );
				float ridge = 1 + .103f * cosf( 3 * q - 4 * t ) + .04f * sinf( 5 * q + 11 * t );
				return p + size * ridge * ( thick * cosf( q ) * front + sinf( q ) * side );
			} );
			for ( size_t i = first; i < m.vertices.size(); ++i ) {
				Vertex& v = m.vertices[i];
				float t = v.uv.y, q = tau * v.uv.x;
				wash( v, lip, .21f * t + .57f * bell( 3 * sinf( 1.5f * q - 2 * t ) ) );
				v.c.xyz *= .6f + .4f * dome( t ) + .12f * sinf( 5 * q + 11 * t );
				v.uv.z = lift * sq( dome( t ) );
			}
		};

		// A jet foot worn through to the wood, around a captive amber drop.
		// Only the lower cut touches the paving. Leave the air either side
		// of the drop open all the way through the bifurcation.
		link = 0;
		lathe( V3{}, ebon, { { 0, 22 }, { 1, 23 }, { 3, 22.4f }, { 5, 15 }, { 7, 14 }, { 9, 9 } }, 48, 9 );
		ring( up( 3 ), 22, 22, .72f, filigree, false, 48 );
		grid( Paint( 0x9e302b, 38, .19f ), 38, 25, [&]( float u, float t ) {
			float a = tau * u, h = sqrtf( .002f + dome( t ) ) * ( 1.23f - .59f * t );
			return V3{ 3 + 2 * sinf( 5 * t ), 0, 5 + t * 45 } +
				   polar( a, h * ( 10 + .62f * cosf( 7 * a + 5 * t ) ), 0 );
		} );
		for ( float s : { -1.f, 1.f } ) {
			span( ebon, split, V3{ 1, s * 12, 7 }, V3{ -9, s * 29, 22 }, V3{ 2, s * 7, 34 }, V3{ 0, 0, 65 },
				  V3{ 7, 4, 9 }, 1.2f, 24, 14 );
			span( filigree, oxide, V3{ 12, s * 4, 6 }, V3{ 20, s * 15, 22 }, V3{ 5, s * 8, 36 }, V3{ 5, 0, 55 },
				  V3{ 2, .83f, 3 }, .7f, 24, 8 );
		}
		// The hinge is a narrow column of vertebral plates. The throat is
		// behind two converging lips, visible as the cups turn away from it.
		grid( ebon, 36, 84, [&]( float u, float t ) {
			float a = u * tau, b = 16 * t * tau + .27f * cosf( 3 * a );
			float r = 7.1f + 2.7f * sq( sinf( b * .5f ) ) + .9f * cosf( 6 * a );
			return polar( a, r, 49 + t * 239 ) + V3{ -3, 0, 0 };
		} );
		lathe( up( 279 ), filigree, { { 0, 7 }, { 4, 12 }, { 8, 9 }, { 10, 6 }, { 17, 3 }, { 24, .22f } }, 24,
			   8 );
		auto throat = [&]( float t ) {
			return V3{ 7.2f + 2.3f * dome( t ), .85f * sinf( 8 * t ), 97 + 125 * t };
		};
		size_t wall = m.vertices.size();
		grid( crypt, 24, 68, [&]( float u, float t ) {
			float a = tau * u;
			return throat( t ) + polar( a, .6f + dome( t ) * ( 6 + .73f * cosf( 11 * tau * t + 3 * a ) ), 0 );
		} );
		for ( size_t i = wall; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			wash( v, lining, .55f * sq( sinf( 9 * tau * v.uv.y + 3 * tau * v.uv.x ) ) );
			v.uv.z = -.92f * sq( dome( v.uv.y ) );
		}
		for ( float s : { -1.f, 1.f } ) {
			span( lining, blood, V3{ 7, s, 99 }, V3{ 25, s * 7, 128 }, V3{ 13, s * 13, 188 },
				  V3{ 11, s * 4, 225 }, V3{ 1, 4.6f, 3 }, 1.46f, 38, 13, .91f );
			span( ossicle, stain, V3{ 4, 0, 80 }, V3{ 12, s * 17, 128 }, V3{ 6, s * 8, 208 }, V3{ 3, 0, 250 },
				  V3{ 4, 2.64f, 5 }, 1.36f, 40, 12 );
			for ( int j = 0; j < 12; ++j ) {
				float t = .142f + .061f * j + .013f * s, z = throat( t ).z;
				float reach = 1.9f + 1.6f * cosf( 5 * t + s ) + .4f * sinf( 22 * t );
				span( ossicle, stain, V3{ 12, s * 7.2f, z - 2 }, V3{ 19, s * 6, z }, V3{ 20, s * 4, z + 2 },
					  V3{ 20, s * reach, z + 2 + 3 * cosf( j * 1.6f ) },
					  V3{ 1.84f, 1.4f + .45f * cosf( j * 2.49f ), .17f }, 1.2f, 8, 8 );
			}
		}
		// A folded rose of dried tissue has formed over the shared windpipe.
		// Petals shingle in opposite directions across the outer and inner whorl.
		span( sinew, cool, up( 212 ), V3{ 18, 3, 223 }, V3{ 13, -3, 241 }, up( 252 ), V3{ 4, 10, 4 }, .94f, 20,
			  14 );
		for ( int j = 0; j < 17; ++j ) {
			bool inner = j >= 10;
			float q = inner ? -tau * ( j - 9.74f ) / 7 : tau * j / 10;
			float reach = ( inner ? 14 : 24 ) + 2 * cosf( 11 * q ) + 2.7f * sinf( q );
			size_t base = m.vertices.size();
			grid( inner ? lining : artery, 14, 14, [&]( float u, float t ) {
				float a = tau * u, v = cosf( a ), fold = sqrtf( .003f + dome( t ) );
				float r = 3 + reach * t + 1.45f * fold * cosf( 8 * v + 2 * t );
				float angle = q + ( inner ? -.6f : .42f ) * t;
				float spread = ( 4 + 5 * t ) * fold * v;
				return V3{ 14 + 17 * t + ( inner ? 1.f : -8.f ) * t + 6 * dome( t ) - 4.5f * v * v * fold +
							   1.34f * fold * sinf( a ),
						   r * cosf( angle ) - spread * sinf( angle ),
						   231 + r * sinf( angle ) + spread * cosf( angle ) };
			} );
			for ( size_t i = base; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				wash( v, inner ? blood : warm, sq( v.uv.y ) );
				wash( v, pallor, bell( 18 * ( v.uv.y - .93f ) ) * .33f );
			}
		}
		gem( V3{ 26, 0, 231 }, V3{ 7, 6, 7 }, filigree, 22, 12 );
		gem( V3{ 31, 0, 231 }, V3{ 3, 4.4f, 5.6f }, seed, 21, 10 );

		for ( float s : { -1.f, 1.f } ) {
			link = s < 0 ? 1 : 2;
			const bool torn = s < 0;
			const Paint skin = torn ? cool : warm;
			const V3 pin{ -12, 90 * s, 151 };
			// The jet and gilding break together. Nicks interrupt the long
			// silhouette, leaving a warmer, unpolished surface inside each chip.
			for ( float h : { -1.f, 1.f } ) {
				V3 direction = unit( V3{ -12, s * 111, -h * 114 } );
				V3 cross = unit( simd_cross( direction, X ) ), front = simd_cross( cross, direction );
				auto rail = [&]( float t ) { return V3{ -12 * t, s * 111 * t, 171 + h * 114 * ( 1 - t ) }; };
				auto chip = [&]( float t ) {
					float r = 0;
					for ( int j = 0; j < 5; ++j ) {
						float centre = .101f + .196f * j + .067f * sinf( 7 * j + h + 3 * s );
						r += ( .34f + .48f * sq( sinf( 4 * j - h ) ) ) * bound( 1 - fabsf( t - centre ) * 38 );
					}
					return r;
				};
				size_t first = m.vertices.size();
				grid( ebon, 22, 76, [&]( float u, float t ) {
					float a = tau * u, rim = cosf( a );
					float bite = chip( t ) * bell( 1.21f * ( sinf( a ) - h * .46f ) );
					float r = ( 8 + 1.7f * cosf( 4 * a + .12f * sinf( 31 * t ) ) + .44f * cosf( 8 * a ) ) *
							  ( 1 - .5f * bite );
					return rail( t ) + r * ( 1.16f * front * rim + cross * sinf( a ) );
				} );
				for ( size_t i = first; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float t = v.uv.y, a = tau * v.uv.x;
					float bite = chip( t ) * bell( 1.21f * ( sinf( a ) - h * .46f ) );
					wash( v, split, bite * 1.26f );
					wash( v, filigree, .37f * sq( cosf( 4 * a ) ) * ( 1 - bite ) );
					v.n.w += .21f * bite;
				}
				grid( filigree, 8, 76, [&]( float u, float t ) {
					float a = tau * u;
					float r = 1.62f - chip( t ) * .76f;
					return rail( t ) + front * ( 11.3f - 4.5f * chip( t ) + r * cosf( a ) ) +
						   cross * ( r * sinf( a ) + .7f * sinf( 41 * t ) );
				} );
				for ( int j = 0; j < 9; ++j ) {
					float t = .093f + .103f * j;
					if ( chip( t ) > .18f )
						continue;
					V3 p = rail( t ) + front * 11.6f;
					gem( p, V3{ 2.2f, 2.5f, 3.8f }, j % 3 == 1 ? oxide : filigree, 8, 5, .73f * s * h );
					gem( p + X * 1.65f, V3{ 1.2f, 1.4f, 2.49f }, ebon, 7, 4, .73f * s * h );
				}
			}
			// The meatus is a through hole. Work outward from a steep wet
			// return, across the bowl, past a bifurcating antihelix to a rolled
			// outer rim. Both faces use the same scalloped, asymmetric outline.
			const float mid = torn ? 178.f : 164.f;
			auto splitEdge = [&]( float a ) {
				float gash = torn ? .164f * bell( 8 * ( cosf( a ) - .57f ) ) * bound( sinf( a ) * 2 )
								  : .052f * bell( 10 * ( sinf( a ) + .32f ) ) * bound( cosf( a ) * 2 );
				return 1 - gash + .042f * sinf( 5 * a + s ) + .018f * cosf( 13 * a + 2 * s );
			};
			auto footprint = [&]( float a, float r ) {
				float y = cosf( a ) * r, z = sinf( a ) * r;
				return V3{ 0, s * ( 44 + 31 * y + 10 * z + 4.7f * y * z + 1.4f * z * z ),
						   mid + ( torn ? 62.f : 57.f ) * z + 5 * y - 2 * s * y * y };
			};
			auto fork = [&]( float y, float z ) {
				float stem = bell( ( y - .491f + 1.33f * sq( z + .02f ) ) / .13f ) * bound( 6 * ( .53f + z ) ) *
							 bound( 7 * ( .36f - z ) );
				float branch = bell( ( z - .34f + .26f * y + .56f * y * y ) / .086f ) *
							   bound( 5 * ( y + .45f ) ) * bound( 9 * ( .5f - y ) );
				float crest = bell( ( y - .4f + .56f * z * z ) / .084f ) * bound( 9 * ( z - .18f ) ) *
							  bound( 8 * ( .72f - z ) );
				return stem + .79f * branch + .83f * crest;
			};
			auto load = [&]( float r ) {
				float h = bound( ( r - .205f ) / .795f );
				return ( .93f * bell( ( r - .48f ) / .2f ) - .84f * bell( ( r - .75f ) / .15f ) ) * dome( h );
			};
			auto face = [&]( float a, float r ) {
				float y = r * cosf( a ), z = r * sinf( a ), lobe = bound( -2.7f * z - 1.4f );
				float plane = 10 + 3 * z + 2.15f * s * y + 1.2f * sinf( 4 * a - r * 2 );
				float root = -14 * bell( ( r - .205f ) / .122f ) + 3.6f * bell( ( r - .376f ) / .064f );
				float lip = 14.7f * bell( ( r - .873f + .033f * sinf( 3 * a ) ) / .101f ) -
							2.7f * bell( ( r - .701f ) / .059f );
				float pad = 12.4f * bell( ( y + .489f ) / .129f ) * bell( ( z + .08f ) / .231f ) +
							5.3f * bell( ( y - .11f ) / .36f ) * bell( ( z + .481f ) / .106f );
				float wrinkles = .59f * sinf( 19 * a + 16 * r + 2 * sinf( 4 * a ) ) +
								 .24f * sinf( 32 * a - 31 * r ) + .22f * cosf( 7 * a + 67 * r );
				float x = plane + root + lip * ( 1 - .45f * lobe ) +
						  ( 11.8f * fork( y, z ) + pad + 5.8f * lobe + wrinkles ) * bound( ( r - .205f ) * 6 );
				return footprint( a, r * ( 1 + sq( r ) * ( splitEdge( a ) - 1 ) ) ) + X * x;
			};
			auto back = [&]( float a, float r ) {
				float x = -4.5f - 7 * bell( ( r - .205f ) / .23f ) + 6 * sq( r ) +
						  1.5f * sinf( 5 * a + 6 * r ) * r + 1.7f * cosf( 2 * a ) * r;
				return footprint( a, r * ( 1 + sq( r ) * ( splitEdge( a ) - 1 ) ) ) + x * X;
			};
			auto chart = [&]( Paint paint, float outer, float inner, int rows ) {
				size_t start = m.vertices.size();
				grid( paint, 144, rows,
					  [&]( float u, float v ) { return face( s * tau * u, outer + ( inner - outer ) * v ); } );
				for ( size_t i = start; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float a = s * tau * v.uv.x, r = outer + ( inner - outer ) * v.uv.y;
					float ridge = fork( r * cosf( a ), r * sinf( a ) );
					float border = bell( ( r - .882f + .033f * sinf( 3 * a ) ) / .114f );
					float pools = .32f + .15f * cosf( 9 * a - 13 * r ) + .19f * sinf( 5 * a + s + 23 * r ) +
								  .1f * sinf( 27 * a - 41 * r ) + .08f * cosf( 31 * a + 77 * r );
					float fold = sinf( 13 * a - r * 27 + 1.75f * sinf( 7 * a + r * 4 ) );
					float capillary = bell( 6.1f * ( fold + .27f * sinf( 37 * a - 19 * r ) ) );
					wash( v, bruise, pools + .28f * bell( ( r - .71f ) / .069f ) );
					wash( v, pallor, .39f * ridge + .48f * border );
					wash( v, blood,
						  .47f * capillary * bound( .95f - ridge ) + .43f * bell( ( r - .38f ) / .09f ) );
					wash( v, crypt, bound( 1 - ( r - .205f ) * 6 ) );
					wash( v, stain, 6 * bound( 1 - splitEdge( a ) ) * border );
					v.c.xyz *= .52f + .38f * bound( ( v.p.x - 3 ) / 15 ) + .09f * fold;
					v.n.w += .06f * pools - .048f * capillary;
					v.uv.z = load( r );
				}
			};
			chart( lining, .372f, .205f, 15 );
			chart( skin, 1, .372f, 49 );
			grid( bruise, 144, 18, [&]( float u, float t ) { return back( s * tau * u, .205f + .795f * t ); } );
			for ( bool outside : { false, true } ) {
				size_t edge = m.vertices.size();
				grid( outside ? skin : crypt, 144, 10, [&]( float u, float t ) {
					float a = s * tau * u, r = outside ? 1.f : .205f;
					float f = outside ? t : 1 - t;
					float spread = outside ? .056f : -.029f;
					float b = r * ( 1 + sq( r ) * ( splitEdge( a ) - 1 ) );
					V3 rim = footprint( a, b + dome( f ) * spread );
					rim.x = back( a, r ).x * ( 1 - f ) + face( a, r ).x * f;
					return rim;
				} );
				for ( size_t i = edge; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float a = s * tau * v.uv.x;
					wash( v, outside ? bruise : blood, outside ? 1 - v.uv.y : .4f * dome( v.uv.y ) );
					v.c.xyz *= .85f + .12f * sinf( 12 * a + 4 * v.uv.y );
				}
			}

			// Cache only local samples for a raised vessel. Its ring colours,
			// weight and direction follow its actual insertion in the cup.
			auto vessel = [&]( Paint pigment, float a0, float a1, float r0, float r1, float size, float sway ) {
				constexpr int count = 24;
				V3 site[count + 1], width[count + 1];
				float pressure[count + 1];
				for ( int k = 0; k <= count; ++k ) {
					float t = float( k ) / count;
					float a = a0 + ( a1 - a0 ) * t + sway * dome( t ) * sinf( 7 * t + 2 * a0 );
					float r = r0 + ( r1 - r0 ) * t + .023f * dome( t ) * sinf( 11 * t + a0 );
					site[k] = face( a, r ) - X * ( .14f + .47f * sq( sq( 1 - dome( t ) ) ) );
					pressure[k] = load( r );
				}
				for ( int k = 0; k <= count; ++k ) {
					V3 step = site[std::min( count, k + 1 )] - site[std::max( k - 1, 0 )];
					width[k] = unit( simd_cross( step, X ) );
				}
				size_t start = m.vertices.size();
				grid( pigment, 6, count, [&]( float u, float t ) {
					float a = tau * u, r = ( .87f - .72f * t + .19f * dome( t ) ) * size;
					int k = std::min( count - 1, int( t * count ) );
					float f = t * count - k;
					return site[k] * ( 1 - f ) + site[k + 1] * f +
						   r * ( X * cosf( a ) + ( width[k] * ( 1 - f ) + width[k + 1] * f ) * sinf( a ) );
				} );
				for ( size_t i = start; i < m.vertices.size(); ++i )
					m.vertices[i].uv.z = pressure[( i - start ) / 6];
			};
			vessel( artery, 2.97f, .76f, .416f, .77f, 1.17f, .052f );
			vessel( vein, -2.95f, -.44f, .391f, .78f, 1.02f, -.047f );
			for ( int j = 0; j < 7; ++j ) {
				float t = .14f + .1f * j;
				bool upper = j % 2 == 0;
				float a0 = upper ? 2.97f : -2.95f;
				float a = a0 + ( upper ? -2.21f : 2.51f ) * t +
						  ( upper ? .052f : -.047f ) * dome( t ) * sinf( 7 * t + 2 * a0 );
				float r =
					( upper ? .416f + .354f * t : .391f + .389f * t ) + .023f * dome( t ) * sinf( 11 * t + a0 );
				vessel( upper ? artery : vein, a, a + ( upper ? -.43f : .36f ), r, j % 3 == 2 ? .331f : .908f,
						.61f, .039f );
			}
			// Uneven remnants of a pale hearing comb arc into each canal,
			// leaving a crescent of light visible behind them.
			for ( int j = 0; j < 9; ++j ) {
				float a = -1.69f + .34f * j + s * .38f;
				V3 root = face( a, .34f );
				V3 elbow = face( a + .09f, .302f ) + X * 5;
				V3 tip = footprint( a + .37f, .197f - .075f * sq( cosf( 4 * a + s ) ) ) + X * 9.1f;
				span( ossicle, stain, root - X * 2, elbow, ( tip + elbow ) * .5f + 3 * X, tip,
					  V3{ 1.74f, 1.17f, .16f }, .86f, 10, 9 );
			}
			grid( seed, 8, 38, [&]( float u, float v ) {
				float a = s * ( 1.53f + 2.91f * v ), b = s * tau * u, r = .12f + .81f * dome( v );
				return footprint( a, .213f - .065f * dome( v ) + r * cosf( b ) * .034f ) +
					   X * ( -7.8f - 1.13f * r * sinf( b ) );
			} );
			// Split ossified rays rake back over the shoulders. Only their
			// roots are joined by tissue. The last one has broken off short.
			auto ray = [&]( int j, float t ) {
				float a = .39f + .19f * j, h = 1 - t;
				V3 start = face( a, .89f ) - X * 7;
				V3 elbow{ 15 - 3.f * j, s * ( 99 - 7.f * j ), mid + 34 + 7.f * j };
				V3 turn{ 5 - 4.f * j, s * ( 126 - 4.f * j ), mid + 45 + 14.f * j };
				V3 tip{ -5 - 5.f * j, s * ( 138 - 13.f * j + 6 * s ), mid + 29 + 23.f * j - 8 * s };
				if ( ( torn && j == 2 ) || ( !torn && j == 0 ) ) {
					tip = .66f * turn + .34f * elbow;
					turn = .67f * tip + .33f * elbow;
				}
				return start * ( h * h * h ) + elbow * ( 3 * h * h * t ) + turn * ( 3 * h * t * t ) +
					   tip * ( t * t * t );
			};
			for ( int j = 0; j < 4; ++j ) {
				const bool broken = torn ? j == 2 : j == 0;
				size_t start = m.vertices.size();
				grid( ossicle, 16, 26, [&]( float u, float t ) {
					float a = tau * u;
					V3 axis = unit( ray( j, t + .002f ) - ray( j, t - .002f ) );
					V3 edge = unit( simd_cross( axis, X ) );
					float notch = sq( t ) * bell( ( t - .74f ) * 16 ) * bell( 2.6f * ( sinf( a ) + .91f ) );
					float r = ( 6.1f - ( broken ? 3.2f : 5.9f ) * t + 1.42f * bell( ( t - .24f ) * 9 ) ) *
							  ( 1 + .11f * sinf( 3 * a + 6 * t ) + .08f * cosf( 5 * a ) - .55f * notch );
					return ray( j, t ) +
						   r * ( .78f * cosf( a ) * simd_cross( edge, axis ) + sinf( a ) * edge ) +
						   ( broken ? axis * ( 2.4f * sinf( 5 * a + 1 ) * sq( sq( t ) ) ) : V3{} );
				} );
				for ( size_t i = start; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float a = tau * v.uv.x, t = v.uv.y;
					wash( v, stain, .43f * sq( sinf( 3 * a - 5 * t ) ) + .8f * sq( 1 - t ) );
					wash( v, ebon, ( broken ? .18f : .85f ) * sq( t ) );
				}
				if ( broken )
					gem( ray( j, .998f ), V3{ 2.55f, 2.8f, 2.6f }, stain, 12, 7 );
				if ( j == 0 )
					continue;
				size_t membrane = m.vertices.size();
				grid(
					torn ? sinew : bruise, 14, 19,
					[&]( float u, float v ) {
						float q = s < 0 ? u : 1 - u;
						float t = v * ( .57f + .072f * cosf( 2.83f * j ) - .23f * dome( q ) +
										.017f * sinf( 27 * q ) );
						V3 p = ray( j - 1, t ) * ( 1 - q ) + ray( j, t ) * q;
						return p + X * dome( q ) * ( 2.7f * v + .73f * sinf( 18 * q - 8 * v ) );
					},
					false );
				for ( size_t i = membrane; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					wash( v, warm, v.uv.y );
					v.uv.z = -.87f * dome( v.uv.x ) * v.uv.y;
				}
			}
			// Posterior buttresses enter the frame at the side joint. The
			// curved lower bridge stops short of the lobe to leave a window.
			V3 corner{ -12, s * 111, 171 };
			for ( int j = 0; j < 4; ++j ) {
				float h = j * .25f - .4f;
				V3 a = face( h, .88f );
				span( j == 3 ? ossicle : skin, j == 3 ? stain : artery, a - 5 * X,
					  V3{ 7, s * 88, a.z + 21 * h }, V3{ -3, s * 92, 170 + 35 * h }, corner,
					  V3{ 4.5f, 1.8f + .55f * j, 4 }, 1.42f, 18, 12, j == 3 ? 0.f : .61f );
			}
			span( sinew, cool, back( -1.8f, .83f ), V3{ -15, s * 16, 89 }, V3{ -9, s * 51, 87 },
				  V3{ -6, s * 58, 115 }, V3{ 6.4f, 3.1f, 6 }, 1.6f, 24, 12, .32f );
			for ( int j = 0; j < 3; ++j ) {
				V3 p = face( -2.56f + .16f * j, .81f );
				span( j == 1 ? artery : sinew, cool, p - 4 * X, V3{ 23, p.y, p.z - 21 },
					  V3{ 11, s * ( 12 + 8.f * j ), 77 + 9.f * j },
					  V3{ -2, s * ( 16 + 7.f * j ), 74 + 7.f * j }, V3{ 4, 1.1f, 3 }, 1.29f, 15, 10, .52f );
			}
			V3 lobe = face( -1.41f, .865f );
			ring( lobe - up( 9 ), 6.2f, 11, 1.36f, filigree, true, 28 );
			gem( lobe, V3{ 2.33f, 3.2f, 3.7f }, filigree, 12, 8 );
			gem( lobe - up( 22 ), V3{ 3.6f, 4.6f, 6.7f }, torn ? oxide : seed, 14, 10 );
			gem( corner, V3{ 10, 12, 11 }, ebon, 21, 14 );
			gem( corner + 9 * X, V3{ 4, 6, 8 }, oxide, 14, 9 );
			// The frame has a swelling at the pin. A split sleeve surrounds
			// it, with the face of the pin projecting through the sleeve.
			gem( pin, V3{ 9, 12, 9 }, filigree, 20, 12 );
			link = torn ? 3 : 4;
			grid( ebon, 22, 13, [&]( float u, float v ) {
				float a = tau * u, r = 8.2f + 2.14f * sq( sinf( 2 * tau * v ) );
				return pin + V3{ r * cosf( a ), 15 * ( v - .5f ), -r * sinf( a ) };
			} );
			// Two crepe tails per ear. The deep fold reveals a pallid seam
			// along the longer one. Their separate tips unravel into silk.
			for ( int j = 0; j < 2; ++j ) {
				float length = ( torn ? 121.f : 104.f ) + j * ( torn ? -34.f : 21.f );
				float width = j ? 17.f : 29.f;
				auto tail = [&]( float u, float t ) {
					float w = 2 * u - 1, phase = 2.7f * j - .64f * s;
					float cross = w * width * ( .24f + .31f * dome( t ) + .095f * t );
					float pleat = sinf( 14 * u + 4 * t + phase ) + .27f * cosf( 24 * u - 6 * t );
					float rag = t * t * t * ( 4.1f * sinf( 19 * u + phase ) + 2.9f * cosf( 30 * u ) + 6 * w );
					return pin +
						   V3{ ( j ? 13.f : -9.f ) * t + ( 1.6f + 3 * t ) * pleat +
								   7 * sinf( 8 * t + phase ) * t + .35f * cross * sinf( 6 * t + phase ),
							   s * ( cross + ( 25 + 14.f * j ) * sinf( 2.37f * t ) + t * ( j ? 5 : -12 ) ),
							   -length * t + rag + t * 1.23f * cosf( 17 * u - 6 * t ) };
				};
				size_t cloth = m.vertices.size();
				grid(
					j ? damask : velvet, 30, 38,
					[&]( float u, float t ) { return tail( torn ? u : 1 - u, t ); }, false );
				for ( size_t i = cloth; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float u = v.uv.x, t = v.uv.y, q = .5f + .5f * sinf( 23 * u + 7 * t );
					wash( v, bruise, .12f * q + .23f * sq( t ) );
					wash( v, braid, .39f * bell( 29 * ( fabsf( u - .5f ) - .47f ) ) );
					v.c.xyz *= .63f + .34f * q;
				}
				for ( float u : { .01f, .094f, .99f } ) {
					grid( u == .094f ? sinew : braid, 6, 38, [&]( float a, float t ) {
						float q = a * tau;
						float r = u == .094f ? 1.46f - t : .53f;
						return tail( u, t ) + V3{ r * cosf( q ), -r * sinf( q ), 0 };
					} );
				}
				for ( int k = 0; k < 10; ++k ) {
					float u = ( 3 * k + 1 ) / 30.f;
					float drop = 4 + 8 * sq( cosf( 5 * k + s + j ) );
					V3 p = tail( u, 1 );
					curl( k % 4 ? ( j ? damask : velvet ) : braid, .65f, .095f, p, p + V3{ 3, -s, -4 },
						  p + V3{ 4 * cosf( k ), -3 * s, -drop * .68f }, p + V3{ -1, 3 * s, -drop }, 7, 5 );
				}
			}
		}
		link = 0;
	}
};

// Local rigid links. Pivots are in centimetres after makeMourner grounds the mesh.
M4 pivot( V3 joint, V3 axis, float radians ) {
	M4 m = simd_matrix4x4( simd_quaternion( radians, axis ) );
	m.columns[3].xyz = joint - simd_mul( m, simd_make_float4( joint, 0 ) ).xyz;
	return m;
}
} // namespace

const char* mournerName( int i ) {
	if ( i < 0 || i >= int( sizeof( names ) / sizeof( *names ) ) )
		throw std::out_of_range( "Mourner index" );
	return names[i];
}

// Each rite owns the duration. Independently timed excursions join at rest
// with zero velocity and acceleration so a delayed stroke can outlast its driver.
std::array<M4, 4> mournerPose( int i, float phase, bool reverse ) {
	mournerName( i );
	if ( !( phase >= 0 && phase <= 1 ) )
		throw std::invalid_argument( "Mourner phase" );
	std::array<M4, 4> pose;
	pose.fill( matrix_identity_float4x4 );
	if ( phase == 0 || phase == 1 )
		return pose;
	const V3 x = pt( 1, 0, 0 ), y = pt( 0, 1, 0 ), z = up( 1 );
	const auto arc = [phase]( float begin, float apex, float end ) {
		if ( phase <= begin || phase >= end )
			return 0.f;
		const float t = phase < apex ? ( phase - begin ) / ( apex - begin ) : ( end - phase ) / ( end - apex );
		const float u = 1 - t;
		return t * t * t * ( t * t + 5 * u * t + 10 * u * u );
	};
	switch ( i ) {
		case 0: { // Averted wax face turns through centre. The sapphire finishes the sweep.
			float search = -.31f * arc( .03f, .29f, .59f ) + .24f * arc( .37f, .65f, .93f );
			pose[0] = pivot( pt( 16, 0, 0 ), z, search );
			pose[1] = pivot( up( 51 ), x, .18f * arc( .17f, .41f, .69f ) - .25f * arc( .49f, .73f, 1 ) );
			pose[2] = pivot( pt( -9, 0, 66 ), y, .26f * arc( .28f, .59f, .91f ) );
			pose[3] = pivot( pt( -9, 0, 66 ), y, .19f * arc( .39f, .71f, 1 ) );
			break;
		}
		case 1: { // A lifted fan brakes as the grain column sinks through the neck.
			const float sink = arc( .41f, .65f, .98f );
			for ( int side = 0; side < 2; ++side ) {
				float s = side ? 1.f : -1.f;
				float fan = .31f * arc( .08f + .06f * side, .42f + .04f * side, .85f );
				pose[side] = pivot( pt( -8, 27 * s, 132 ), x, s * ( fan - .26f * sink ) );
			}
			pose[2] = pivot( pt( 36, 0, 137 ), y, .35f * arc( .29f, .61f, .85f ) );
			pose[3].columns[3].z = 4 * arc( .09f, .38f, .56f ) - 10 * sink;
			break;
		}
		case 2: // Each casting is carried by the empty effigy palette.
			return pose;
		case 3: // The glass knight uses its own palette.
			return pose;
		case 4: // Ashmouth uses its own thirty flight centres.
			return pose;
		case 5: { // The jaw ends meet the floor. The gum turns around its open throat.
			float ratchet = -.097f * arc( .13f, .39f, .57f ) + .32f * arc( .43f, .65f, .96f );
			pose[0] = pivot( up( 127 ), x, ratchet );
			pose[1] = pivot( pt( 16, 0, 0 ), z, -.39f * arc( .25f, .6f, .92f ) );
			pose[2] = pivot( pt( -8, 0, 82 ), y, .31f * arc( .27f, .6f, .88f ) );
			pose[3] = pivot( pt( -8, 0, 82 ), y, -.22f * arc( .5f, .74f, 1 ) );
			break;
		}
		case 6: // Torsion passes through the crown. Each branch carries the nearest five drops.
			for ( int sector = 0; sector < 4; ++sector ) {
				float delay = .047f * sector;
				float twist = .126f * arc( .12f + delay, .535f + delay, .87f + delay * .4f );
				float recoil = .042f * arc( .7f + delay * .3f, .84f + delay * .3f, 1 );
				pose[sector] = pivot( {}, z, twist - recoil );
			}
			break;
		case 7: {
			// The book faces world -X. Its -Y eye asks for +Y on the first
			// reply. The second eye waits under tension, then opens in one stroke.
			const auto sustain = [&]( float begin, float full, float release, float end ) {
				if ( phase < full )
					return arc( begin, full, release );
				if ( phase > release )
					return arc( full, release, end );
				return 1.f;
			};
			float cover, eye, counter, follower;
			if ( !reverse ) {
				// Two aborted openings. Each time the heavy page pulls first,
				// the eye catches up, then the other half answers more softly.
				const float stammer = .117f * arc( .061f, .177f, .276f ) + .079f * arc( .221f, .296f, .372f );
				const float open = .293f * sustain( .307f, .602f, .71f, .981f );
				cover = stammer + open;
				eye =
					stammer * ( .94f - .49f * arc( .062f, .128f, .19f ) - .47f * arc( .212f, .261f, .322f ) ) +
					open * ( .94f - .237f * arc( .33f, .457f, .642f ) - .089f * arc( .71f, .777f, .891f ) );
				counter = .045f * arc( .138f, .26f, .384f ) + .083f * sustain( .406f, .579f, .687f, .886f );
				follower = counter * ( .79f - .31f * arc( .42f, .518f, .652f ) );
			} else {
				// The shoulder locks. Hold both pairs still from .231 to .418.
				// A small second lift catches the tongue before the final release.
				const float brace = .06f * sustain( .045f, .218f, .705f, .861f );
				const float spread = .272f * sustain( .418f, .635f, .714f, .902f );
				const float catchUp = .032f * arc( .847f, .926f, .994f );
				cover = brace + spread + catchUp;
				eye = ( brace + spread ) *
						  ( .91f - .55f * arc( .083f, .167f, .22f ) - .17f * arc( .426f, .533f, .65f ) -
							.077f * arc( .724f, .766f, .824f ) ) +
					  catchUp * ( .92f - .47f * arc( .847f, .899f, .939f ) );
				counter = .037f * arc( .064f, .14f, .231f ) + .056f * sustain( .431f, .568f, .75f, .925f );
				follower = counter * ( .67f + .29f * arc( .552f, .641f, .766f ) );
			}
			// Both packs share the vertebral axis. Keeping eye travel inside
			// the corresponding cover angle preserves the order of the leaves.
			const int lead = reverse ? 1 : 0;
			const float side = reverse ? 1.f : -1.f;
			pose[lead] = pivot( V3{}, z, side * cover );
			pose[1 - lead] = pivot( V3{}, z, -side * counter );
			pose[2 + lead] = pivot( V3{}, z, side * eye );
			pose[3 - lead] = pivot( V3{}, z, -side * follower );
			break;
		}
		case 8: { // Only the high feather pair fans out. The lower pairs carry the load.
			float fold = .048f * arc( .07f, .36f, .48f );
			pose[0] = pivot( pt( 8, -16, 199 ), x, .265f * arc( .36f, .65f, .93f ) - fold );
			pose[1] = pivot( pt( 8, 16, 199 ), x, fold - .24f * arc( .42f, .68f, .97f ) );
			pose[2] = pivot( up( 114 ), x, -.25f * arc( .18f, .56f, .89f ) );
			pose[3] = pivot( up( 58 ), x, .155f * arc( .49f, .74f, 1 ) );
			break;
		}
		case 9: { // The mass behind the bars drops its gaze. Handles kick and the small lock follows.
			float roll = -.14f * arc( .08f, .38f, .56f ) + .215f * arc( .4f, .65f, .9f );
			pose[0] = pivot( up( 70 ), y, roll );
			pose[1] = pivot( up( 129 ), y, .61f * arc( .39f, .6f, .84f ) );
			pose[2] = pivot( up( 129 ), y, -.54f * arc( .47f, .69f, .93f ) );
			pose[3] = pivot( pt( 51, 0, 87 ), y, -.49f * arc( .51f, .72f, 1 ) );
			break;
		}
		case 10: {
			// The pupil finds its mark as the basket draws away. The heavy
			// side swings through first. The gills flare, close and shiver.
			const V3 hook = up( 244 ), throat = up( 151 ), socket{ 53, 0, 76 };
			const float haul = arc( .026f, .341f, .577f );
			const float rush = arc( .354f, .632f, .909f );
			const float check = arc( .73f, .858f, .987f );
			const float lean = .071f * haul - .132f * arc( .345f, .548f, .824f ) + .032f * check;
			const float cross = -.162f * haul + .238f * rush - .041f * check;
			const float turn = .092f * arc( .097f, .396f, .601f ) - .124f * arc( .418f, .69f, .974f );
			pose[0] =
				simd_mul( pivot( hook, y, lean ), simd_mul( pivot( hook, x, cross ), pivot( hook, z, turn ) ) );
			auto flare = [&]( float spread, float pitch ) {
				return simd_mul( pose[0], simd_mul( pivot( throat, x, spread ), pivot( throat, y, pitch ) ) );
			};
			const float drag = arc( .285f, .511f, .76f );
			const float fold = arc( .095f, .384f, .59f );
			const float late = arc( .738f, .885f, .991f );
			pose[1] = flare( -.088f * fold + .163f * arc( .424f, .677f, .927f ) - .062f * late,
							 .046f * fold + .104f * drag - .066f * arc( .565f, .769f, .981f ) );
			pose[2] = flare( .109f * drag - .205f * arc( .522f, .708f, .94f ) + .04f * late,
							 -.122f * fold + .152f * arc( .454f, .643f, .879f ) - .041f * late );
			const float seek = -.354f * arc( .014f, .161f, .413f ) + .438f * arc( .235f, .453f, .701f ) -
							   .232f * arc( .509f, .681f, .958f );
			const float lift = .095f * haul - .184f * arc( .323f, .606f, .836f ) + .052f * check;
			pose[3] = simd_mul( pose[0], simd_mul( pivot( socket, z, seek ), pivot( socket, y, lift ) ) );
			break;
		}
		case 11: {
			// A question passes from the dry ear to the swollen one. Turn both
			// away to expose the voice down the middle. Let the cloth finish.
			const float listen = arc( .032f, .204f, .397f );
			const float answer = arc( .196f, .365f, .546f );
			const float release = arc( .38f, .615f, .946f );
			const float follow = arc( .448f, .662f, .898f );
			for ( int side = 0; side < 2; ++side ) {
				const float s = side ? 1.f : -1.f;
				const float turn = side ? .224f * answer + .615f * follow + .057f * arc( .84f, .92f, .987f )
										: .298f * listen + .684f * release - .041f * arc( .786f, .887f, .976f );
				pose[side] = pivot( V3{ 0, 0, 171 }, z, s * turn );
				const float catchUp =
					side ? -.14f * arc( .215f, .309f, .41f ) + .109f * arc( .332f, .45f, .566f )
						 : -.179f * arc( .044f, .15f, .278f ) + .152f * arc( .183f, .312f, .461f );
				const float drag = side
									   ? -.344f * arc( .471f, .57f, .711f ) + .361f * arc( .586f, .774f, .916f )
									   : -.38f * arc( .397f, .505f, .67f ) + .322f * arc( .573f, .744f, .93f );
				const float echo = ( side ? -.078f : -.124f ) * arc( .806f, .909f, .995f );
				const V3 pin{ -12, 90 * s, 151 };
				pose[side + 2] = simd_mul( pose[side], pivot( pin, y, catchUp + drag + echo ) );
			}
			break;
		}
	}
	return pose;
}

void makeMourner( int i, Mesh& mesh ) {
	using Maker = void ( Shrine::* )();
	constexpr Maker makers[] = { &Shrine::cameo,  &Shrine::hour,   nullptr,			nullptr,
								 nullptr,		  &Shrine::wreath, &Shrine::tree,	&Shrine::psalm,
								 &Shrine::seraph, &Shrine::safe,   &Shrine::censer, &Shrine::hatchment };
	static_assert( sizeof( names ) / sizeof( *names ) == sizeof( makers ) / sizeof( *makers ) );
	mournerName( i ); // Reject bad requests before writing the shared mesh.
	if ( i == 4 ) {
		appendAshmouth( mesh );
		return;
	}
	if ( i == 3 ) {
		vow::append( mesh );
		return;
	}
	if ( i == 2 ) {
		pillar::append( mesh );
		return;
	}
	Shrine maker{ mesh };
	size_t first = mesh.vertices.size();
	( maker.*makers[i] )();
	float foot = mesh.vertices.at( first ).p.z;
	for ( size_t v = first; v < mesh.vertices.size(); v++ )
		foot = std::min( foot, mesh.vertices[v].p.z );
	for ( size_t v = first; v < mesh.vertices.size(); v++ )
		mesh.vertices[v].p.z -= foot;
}
} // namespace orra
