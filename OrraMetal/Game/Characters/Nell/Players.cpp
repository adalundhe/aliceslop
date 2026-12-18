#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/KilnSurface.hpp"
#include "Game/Characters/Nell/TissueSite.hpp"
#include "Game/Enemies/ApplauseSurface.hpp"
#include "Game/Enemies/ApplauseSections.hpp"
#include "Game/Enemies/GallerySurface.hpp"
#include "Game/Enemies/CourtSurface.hpp"
#include "Game/Combat/ContactShade.hpp"
#include "Game/Characters/Nell/Tissue.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

// Saint Orra's twelve mechanical players. The props are the creatures.
// Facing is +X. Metalwork, paper, porcelain, glazed eyes and velvet have
// separate surfaces. All dimensions, including the trim, are in cm.
// Period fittings and materials. Blender cage credits in Art/Anatomy/Applause.
// Science Museum Group, Jacquard loom model and Jones switchboard
// https://collection.sciencemuseumgroup.org.uk/objects/co44888
// https://collection.sciencemuseumgroup.org.uk/objects/co33123/jones-50-line-switchboard-1879
// Metropolitan Museum, gilt silk fan and tortoiseshell opera glasses
// https://www.metmuseum.org/art/collection/search/209548
// https://www.metmuseum.org/art/collection/search/102501
namespace orra {
namespace {
constexpr float turn = 6.28318530718f;
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
V3 p( float x, float y, float z ) {
	return V3{ x, y, z };
}
V3 cross( V3 a, V3 b ) {
	return simd_cross( a, b );
}
V3 unit( V3 a ) {
	return simd_normalize( a );
}
V3 normal( V3 a ) {
	return unit( cross( std::abs( a.z ) > .9f ? Y : Z, a ) );
}

struct Finish {
	V3 rgb;
	float kind, rough, light = 0;
	TissueSite site = TissueSite::None;
};
constexpr Finish iron{ { .105f, .128f, .166f }, 33, .48f }, jet{ { .019f, .024f, .042f }, 35, .33f },
	voids{ { .006f, .004f, .012f }, 32, .77f }, steel{ { .38f, .40f, .44f }, 33, .29f },
	gilt{ { .76f, .42f, .117f }, 33, .26f }, brass{ { .47f, .21f, .058f }, 33, .38f },
	copper{ { .49f, .138f, .055f }, 33, .39f }, verdigris{ { .055f, .25f, .224f }, 33, .5f },
	mahogany{ { .234f, .044f, .025f }, 35, .37f }, lacquer{ { .46f, .017f, .034f }, 35, .25f },
	bottle{ { .032f, .127f, .126f }, 35, .28f }, bone{ { .67f, .54f, .39f }, 35, .29f },
	pearl{ { .79f, .717f, .62f }, 35, .22f }, plum{ { .155f, .019f, .115f }, 36, .58f },
	velvet{ { .356f, .014f, .043f }, 36, .56f }, yarn{ { .57f, .106f, .045f }, 36, .65f },
	flame{ { 1.f, .126f, .016f }, 34, .31f, 1.46f }, lemon{ { .96f, .565f, .125f }, 34, .34f, 1.08f },
	mint{ { .086f, .643f, .49f }, 34, .23f, 1.14f }, rose{ { .651f, .022f, .054f }, 34, .32f, .91f };

struct Shop {
	Mesh& m;
	// Each complete piece rides one carriage. The chassis (0) stays fixed.
	int part = 0;
	uint32_t pin( V3 pt, V3 n, Finish f ) {
		// Variation follows the geometry at every distance. No per-frame
		// noise or random hue changes on subpixel metal edges.
		const float temper =
			.92f + .065f * sinf( pt.z * .29f + pt.y * .17f ) * cosf( pt.x * .12f - pt.y * .13f );
		const auto k = uint32_t( m.vertices.size() );
		m.vertices.push_back( { simd_make_float4( pt, f.kind ), simd_make_float4( n, f.rough ),
								simd_make_float4( f.rgb * temper, siteEmission( f.site, f.light ) ),
								V4{ .04f * ( pt.y + .46f * pt.x ), .04f * ( -pt.z + .22f * pt.x ),
									f.kind == 33 ? .67f : 0.f, float( part ) } } );
		return k;
	}
	void tri( uint32_t a, uint32_t b, uint32_t c ) { m.indices.insert( m.indices.end(), { a, b, c } ); }
	void connect( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) {
		tri( a, b, c );
		tri( a, c, d );
	}
	void face( V3 a, V3 b, V3 c, V3 d, Finish f ) {
		const auto n = unit( cross( b - a, d - a ) );
		auto k = pin( a, n, f );
		pin( b, n, f );
		pin( c, n, f );
		pin( d, n, f );
		connect( k, k + 1, k + 2, k + 3 );
	}
	void slab( V3 o, V3 a, V3 b, V3 c, Finish f ) {
		for ( float s : { -1.f, 1.f } ) {
			face( o + s * a - b - s * c, o + s * a + b - s * c, o + s * a + b + s * c, o + s * a - b + s * c,
				  f );
			face( o + s * b - c - s * a, o + s * b + c - s * a, o + s * b + c + s * a, o + s * b - c + s * a,
				  f );
			face( o + s * c - a - s * b, o + s * c + a - s * b, o + s * c + a + s * b, o + s * c - a + s * b,
				  f );
		}
	}
	void box( V3 o, V3 size, Finish f, float angle = 0 ) {
		const V3 across = Y * cosf( angle ) + Z * sinf( angle );
		slab( o, X * size.x * .5f, across * size.y * .5f, cross( X, across ) * size.z * .5f, f );
	}
	// u then v is the outside winding. Duplicating seams preserves an
	// uninterrupted tangent frame, including through the crown of a fold.
	template <class Sampler> void surface( int around, int along, Finish f, Sampler sample ) {
		for ( int j = 0; j <= along; j++ )
			for ( int i = 0; i <= around; i++ ) {
				const float u = float( i ) / around, v = float( j ) / along;
				const V3 a = sample( u + .0005f, v ) - sample( u - .0005f, v );
				const V3 b = sample( u, v + .0005f ) - sample( u, v - .0005f );
				auto k = pin( sample( u, v ), unit( cross( a, b ) ), f );
				if ( i && j )
					connect( k - around - 2, k - around - 1, k, k - 1 );
			}
	}
	void circle( V3 centre, V3 axis, float radius, Finish f, int sides = 12 ) {
		const V3 a = normal( axis ) * radius, b = cross( axis, a );
		const auto k = pin( centre, axis, f );
		for ( int i = 0; i < sides; i++ ) {
			const float q = turn * i / sides;
			pin( centre + a * cosf( q ) + b * sinf( q ), axis, f );
			tri( k, k + 1 + i, k + 1 + ( i + 1 ) % sides );
		}
	}
	void taper( V3 from, V3 to, float r, float end, Finish f, int sides = 10 ) {
		auto z = unit( to - from ), a = normal( z ), b = cross( z, a );
		const float slope = ( r - end ) / simd_distance( from, to );
		auto k = uint32_t( m.vertices.size() );
		for ( int i = 0; i < sides; i++ ) {
			float q = turn * i / sides;
			const V3 d = a * cosf( q ) + b * sinf( q ), n = unit( d + z * slope );
			pin( from + r * d, n, f );
			pin( to + end * d, n, f );
			auto l = k + 2 * i, h = k + 2 * ( ( i + 1 ) % sides );
			connect( l, h, h + 1, l + 1 );
		}
		circle( from, -z, r, f, sides );
		circle( to, z, end, f, sides );
	}
	void rod( V3 a, V3 b, float r, Finish f, int n = 8 ) { taper( a, b, r, r, f, n ); }
	void ball( V3 o, V3 r, Finish f, int sides = 12, int rows = 7 ) {
		auto bottom = pin( o - Z * r.z, -Z, f );
		for ( int j = 1; j < rows; j++ ) {
			const float lat = turn * ( .5f * j / rows - .25f );
			auto k = uint32_t( m.vertices.size() );
			for ( int i = 0; i < sides; i++ ) {
				float q = turn * i / sides;
				V3 d = p( cosf( lat ) * cosf( q ), cosf( lat ) * sinf( q ), sinf( lat ) );
				pin( o + r * d, unit( d / r ), f );
				auto l = k + i, h = k + ( i + 1 ) % sides;
				if ( j == 1 )
					tri( bottom, h, l );
				else
					connect( l - sides, h - sides, h, l );
			}
		}
		auto top = pin( o + Z * r.z, Z, f ), k = top - sides;
		for ( int i = 0; i < sides; i++ )
			tri( k + i, k + ( i + 1 ) % sides, top );
	}
	void stud( V3 o, float size, Finish f ) { ball( o, p( size, size, size ), f, 7, 4 ); }
	void ring( V3 o, V3 axis, float radius, float thick, Finish f, int n = 20 ) {
		auto a = normal( axis ), b = cross( axis, a );
		surface( n, 6, f, [=]( float u, float v ) {
			return o + ( a * cosf( u * turn ) + b * sinf( u * turn ) ) * ( radius + thick * cosf( v * turn ) ) +
				   axis * ( thick * sinf( v * turn ) );
		} );
	}
	// A quadratic sweep has a fixed binormal. Keep it through the turn
	// so fine silk threads do not twist when a strand becomes vertical.
	void curve( V3 a, V3 b, V3 c, float r, Finish f, float end = 0, int steps = 9 ) {
		if ( !end )
			end = r;
		const auto plane = cross( b - a, c - b );
		if ( simd_length_squared( plane ) < .0001f ) {
			taper( a, c, r, end, f, 7 );
			return;
		}
		const auto side = unit( plane );
		surface( 6, steps, f, [=]( float u, float v ) {
			const V3 left = a + ( b - a ) * v, right = b + ( c - b ) * v;
			const V3 across = cross( unit( right - left ), side );
			return left + v * ( right - left ) +
				   ( r + ( end - r ) * v ) * ( cosf( turn * u ) * side + sinf( turn * u ) * across );
		} );
	}
	void eye( V3 o, float r, Finish light, bool slit = false ) {
		ball( o, p( .45f, 1.26f, 1.10f ) * r, voids, 14 );
		ring( o + .18f * r * X, X, r, .16f * r, gilt, 16 );
		ball( o + .31f * r * X, p( .39f, .91f, .91f ) * r, slit ? light : bone );
		if ( !slit )
			ball( o + .59f * r * X, p( .16f, .63f, .63f ) * r, light );
		ball( o + .68f * r * X, p( .118f, slit ? .24f : .43f, slit ? .85f : .46f ) * r, jet, 10, 5 );
		stud( o + p( .78f, -.15f, .27f ) * r, .091f * r, pearl );
	}
	void rivets( V3 a, V3 b, int n, float radius, Finish f ) {
		for ( int j = 0; j <= n; j++ )
			stud( a + ( b - a ) * ( float( j ) / n ), radius, f );
	}
	void bead( V3 origin, float length, Finish f ) {
		taper( origin, origin - length * Z, 1.25f, .63f, f, 6 );
		ball( origin - length * Z, p( 1.7f, 1.7f, 3.1f ), f, 7, 5 );
	}
	void wheel( V3 at, float r, Finish f, int count = 10 ) {
		ring( at, X, r, r * .109f, f, 28 );
		ring( at + .095f * r * X, X, r * .95f, r * .036f, gilt, 28 );
		rod( at - X * 7, at + X * 7, r * .23f, brass, 16 );
		stud( at + X * 7, r * .126f, steel );
		for ( int j = 0; j < count; j++ ) {
			float q = turn * j / count;
			V3 v = Y * cosf( q ) + Z * sinf( q );
			taper( at + v * ( r * .17f ), at + v * ( r * .97f ), r * .069f, r * .04f, f, 7 );
			stud( at + v * r + X * ( r * .11f ), r * .045f, brass );
		}
	}
	void pleats( V3 base, float height, float low, float high, Finish f, int folds, float curl ) {
		surface( 6 * folds, 12, f, [=]( float u, float v ) {
			float angle = u * turn;
			float radius = low + ( high - low ) * v + ( .7f - .39f * v ) * low * .088f * sinf( folds * angle );
			float hem = ( 1 - v ) * curl * ( .5f - .5f * cosf( angle * folds * .5f ) );
			return base + p( radius * cosf( angle ) * .73f, radius * sinf( angle ), v * height + hem );
		} );
	}
	void horn( V3 root, V3 end, float flare, Finish color ) {
		V3 axis = unit( end - root ), a = normal( axis ), b = cross( axis, a );
		for ( float outside : { 1.f, -1.f } ) {
			surface( 14, 6, outside > 0 ? color : brass, [=]( float u, float v ) {
				const float angle = outside * turn * u;
				return root + ( end - root ) * v +
					   ( a * cosf( angle ) + b * sinf( angle ) ) *
						   ( flare * ( .23f + .77f * v * v * v ) + .51f * outside );
			} );
		}
		ring( end, axis, flare, 1.6f, gilt, 16 );
		circle( root + ( end - root ) * .26f, axis, .235f * flare, jet );
		circle( root + ( end - root ) * .27f, axis, .114f * flare, lemon );
	}

	// Industry
	void kiln() { orra::kiln::append( m ); }

	void ravel() {
		// The loom has dressed itself for mourning. Its split mantle opens
		// onto the last length of damask beneath the breast beam.
		constexpr Finish damask{ { .43f, .037f, .071f }, 36, .46f };
		constexpr Finish mourning{ { .048f, .038f, .077f }, 36, .56f };
		constexpr Finish braid{ { .58f, .314f, .159f }, 36, .44f };
		constexpr Finish parchment{ { .49f, .305f, .163f }, 32, .8f };
		constexpr Finish silk{ { .79f, .439f, .307f }, 36, .37f };
		part = 0;
		const auto gown = []( float a, float t, float inset ) {
			const float loose = 1 - t;
			const float fold = sinf( 17 * a + .7f * sinf( 4 * a - 5 * t ) + t );
			const float train = .5f - .5f * cosf( a );
			float r = 24 + loose * ( 40 - 10 * t + 8 * train );
			r += inset + ( 1 + 4 * loose ) * ( fold + .23f * sinf( 33 * a - 4 * t ) );
			const float edge = ( 3 + 2.4f * cosf( 7 * a ) ) * loose;
			return p( -8 + ( .7f + .25f * train * loose ) * r * cosf( a ), r * sinf( a ), 2 + 107 * t + edge );
		};
		surface( 120, 19, damask, [=]( float u, float v ) { return gown( turn * u, v, 0 ); } );
		for ( float h : { .04f, .096f } )
			surface( 120, 1, braid, [=]( float u, float v ) { return gown( turn * u, h + v * .018f, .6f ); } );
		const auto mantle = [=]( float u, float v, float relief ) {
			const float edge = .85f - .67f * v + .15f * sinf( 4 * v );
			const float a = edge + ( turn - 2 * edge ) * u;
			float h = .16f + .095f * cosf( 4 * a + .6f ) + .22f * ( 1 + cosf( a ) );
			return gown( a, h + ( 1 - h ) * v, 4 + relief + 2 * cosf( 9 * a - 4 * v ) );
		};
		surface( 116, 18, mourning, [=]( float u, float v ) { return mantle( u, v, 0 ); } );
		surface( 116, 2, braid, [=]( float u, float v ) { return mantle( u, v * .04f, .67f ); } );
		for ( int i = 0; i <= 56; ++i ) {
			const V3 hem = mantle( i / 56.f, 0, 1 );
			const float length = std::min( hem.z - 3, 7 + 3 * sinf( 1.42f * i ) );
			taper( hem, hem - Z * length, .66f, .43f, jet, 5 );
			stud( hem - Z * length, .91f, i % 4 ? jet : copper );
		}
		for ( float s : { -1.f, 1.f } ) {
			surface( 4, 28, braid, [=]( float u, float v ) {
				return mantle( s > 0 ? u * .019f : .981f + u * .019f, v, .74f );
			} );
			for ( int k = 0; k <= 11; ++k )
				stud( mantle( s > 0 ? .01f : .99f, k / 11.f, 1.3f ), 1.07f, jet );
		}
		// Three-dimensional braid on the apron follows the cloth down to the hem.
		for ( float s : { -1.f, 1.f } )
			surface( 3, 72, silk, [=]( float u, float v ) {
				const float t = .13f + v * .79f;
				const float a = s * ( .085f + .116f * sinf( 26 * t ) ) + ( u - .5f ) * .029f;
				return gown( a, t, 1.36f + .59f * s * cosf( 26 * t ) );
			} );
		// A waist wound with thread. The spool continues up behind the face.
		taper( p( -10, 0, 0 ), p( -10, 0, 219 ), 15, 18, mahogany, 18 );
		surface( 36, 34, plum, []( float u, float v ) {
			const float r = 24 + 8 * cosf( turn * ( v + .07f ) ) + .92f * sinf( turn * ( 11 * v - u ) );
			return p( -10 + .68f * r * cosf( turn * u ), r * sinf( turn * u ), 102 + 42 * v );
		} );
		for ( float h : { 105, 141 } ) {
			taper( p( -10, 0, h - 3 ), p( -10, 0, h ), 30, 33, mahogany, 28 );
			ring( p( -10, 0, h ), Z, 32, 1.45f, brass, 28 );
		}
		for ( float s : { -1.f, 1.f } ) {
			// Turned standards grow out of two carved feet.
			auto shaft = [=]( float z ) { return p( -12, 55 * s, z ); };
			taper( shaft( 0 ), shaft( 6 ), 14, 11, iron, 16 );
			curve( shaft( 9 ), p( 2, 88 * s, 34 ), shaft( 91 ), 10, mahogany, 6, 14 );
			curve( shaft( 3 ) + 9 * X, p( 10, 91 * s, 33 ), shaft( 91 ) + 5 * X, 2, brass, 1, 14 );
			rod( shaft( 80 ), shaft( 265 ), 5.7f, mahogany, 14 );
			for ( float z : { 87, 145, 219, 267 } ) {
				taper( shaft( z - 5 ), shaft( z + 2 ), 6, 8, brass, 12 );
				ring( shaft( z ), Z, 8, 1.25f, gilt, 14 );
				stud( shaft( z ) + X * 8, 1.65f, lacquer );
			}
			// Each wing is an open loom harness. The red silk fans out
			// between two carved rails, with a gap where the warp snapped.
			const auto wing = [=]( float v ) {
				const float bow = sinf( .5f * turn * v );
				return p( -12 + bow * 18, s * ( 32 + 58 * v + 22 * bow ), 108 + 138 * v - 7 * bow );
			};
			rod( p( -12, 24 * s, 140 ), shaft( 193 ), 2.8f, brass );
			stud( wing( 0 ), 8.7f, mahogany );
			for ( int k = 0; k < 12; ++k ) {
				const V3 start = wing( .37f + k * .056f );
				const V3 end = p( -12, s * ( 24 + 2.7f * k ), 140 + 4.6f * k );
				if ( k == ( s > 0 ? 7 : 3 ) ) {
					curve( start, start + p( 11, -24 * s, -30 ), start - p( 2, 28 * s, 59 ), .65f, yarn, .2f );
					continue;
				}
				rod( start, end, k % 3 ? .61f : .96f, k % 3 ? yarn : silk, 6 );
			}
			surface( 12, 30, mahogany, [=]( float u, float v ) {
				const float r = 8.6f - 5 * v + 1.1f * cosf( turn * 4 * u );
				return wing( v ) + r * ( X * cosf( turn * u ) + Y * sinf( turn * u ) );
			} );
			surface( 6, 25, gilt, [=]( float u, float v ) {
				return wing( v ) + X * ( 9 - 5 * v + 1.4f * cosf( turn * u ) ) + Y * sinf( turn * u );
			} );
			curve( wing( 1 ), p( -20, 62 * s, 252 ), shaft( 196 ), 4.2f, brass, 2 );
			curve( wing( 1 ), p( 11, 82 * s, 205 ), shaft( 196 ), 2.3f, brass, 1.2f );
			auto boss = wing( 1 );
			stud( boss, 5.3f, gilt );
			curve( boss, p( -12, 96 * s, 260 ), p( -16, 83 * s, 273 ), 3.9f, brass, .35f );
			for ( int j = 0; j < 7; ++j )
				stud( wing( .41f + .077f * j ) + X * ( 7.2f - .33f * j ), 1.43f, bone );
			rod( shaft( 225 ) + X * 13, shaft( 267 ) + X * 13, 1.9f, steel );
			for ( float h : { 224, 269 } )
				rod( shaft( h ), shaft( h ) + X * 16, 3, brass );
			rod( shaft( 145 ), p( 25, s * 55, 145 ), 3.7f, brass );
			ball( shaft( 272 ), p( 4, 4, 7 ), lacquer );
		}
		for ( float h : { 91, 141, 223, 266 } )
			rod( p( -12, -55, h ), p( -12, 55, h ), 4.5f, mahogany, 12 );
		for ( int i = -12; i <= 12; ++i )
			rod( p( -14, 4.3f * i, 222 ), p( -17, 2.54f * i, 90 ), .64f, i % 4 ? yarn : braid, 6 );

		// A ruched bonnet and the elongated porcelain death mask it holds.
		// Sculpt brow, cheek, bridge and chin in the same glazed surface.
		ball( p( 0, 0, 191 ), p( 23, 30, 30 ), mourning, 24, 14 );
		const auto bonnet = []( float u, float v ) {
			const float q = turn * u, t = cosf( q );
			const float frill = ( .7f + 1.9f * v ) * sinf( 23 * q + v * 2 );
			const float r = 30 + 4 * sinf( 3 * v ) - 3 * v + frill;
			return p( -13 + 39 * v + v * ( frill + 3 * t ), -( .91f + .19f * t ) * r * sinf( q ),
					  194 + ( .9f * r - .25f ) * t );
		};
		surface( 138, 12, mourning, [=]( float u, float v ) { return bonnet( u, v ); } );
		surface( 138, 3, velvet, [=]( float u, float v ) { return bonnet( u, 1 + v * .085f ); } );
		surface( 138, 3, braid, [=]( float u, float v ) { return bonnet( u, 1.085f + v * .031f ); } );
		const auto relief = []( float y, float z ) { return expf( -y * y - z * z ); };
		const auto porcelain = [=]( float a, float h ) {
			const float t = sinf( h ), r = cosf( h );
			const float y = 22 * ( 1 + .27f * t ) * r * sinf( a );
			const float z = 191 + 27 * t;
			const float cheek = std::abs( y ) - 11;
			float sculpt = 1.8f * relief( cheek / 5, ( z - 185 ) / 4 );
			sculpt += 2.7f * relief( ( cheek + 4 ) / 7, ( z - 202 + .15f * cheek ) / 2.9f );
			sculpt -= 3 * relief( y / 14, ( z - 193 ) / 5 );
			sculpt += 5 * relief( y / 2.9f, ( z - 183 ) / 4.6f );
			sculpt += 2 * relief( y / 6, ( z - 172 ) / 3.7f );
			return p( 15 + 19 * r * cosf( a ) + sculpt * std::max( 0.f, cosf( a ) ), y, z );
		};
		surface( 64, 48, bone, [=]( float u, float v ) { return porcelain( turn * u, ( v - .5f ) * 3.1f ); } );
		// Two eyelids share a single socket. The upper edge throws a shadow
		// across the rim, leaving the garnet and its vertical slit exposed.
		const auto socket = []( float b, float h ) {
			const float w = 1 - b * b;
			return p( 27.9f + 7.6f * w + 1.1f * ( 1 - h * h ) * w, 16 * b,
					  192 + 7.8f * h * w + 2.4f * b * b + b );
		};
		surface( 32, 12, voids, [=]( float u, float v ) { return socket( 1.96f * u - .98f, 2 * v - 1 ); } );
		for ( float s : { -1.f, 1.f } ) {
			surface( 32, 1, jet, [=]( float u, float v ) {
				return socket( s * ( 1.96f * u - .98f ), s ) - X * ( 6 * v );
			} );
			surface( 32, 6, s > 0 ? jet : brass, [=]( float u, float v ) {
				const float b = 1.96f * u - .98f;
				const float r = ( s > 0 ? 1.86f : .98f ) * ( 1.2f - b * b );
				return socket( b, s ) + r * ( X * cosf( turn * v ) + Z * sinf( turn * v ) );
			} );
			curve( p( 35, 0, 202 ), p( 35, 12 * s, 208 ), p( 25, 19 * s, 197 ), 1.5f, brass, .35f );
			for ( int i = 0; i < 5; ++i ) {
				const auto lid = socket( s * ( .4f + .127f * i ), 1 );
				curve( lid, lid + p( 4, 2 * s, 1 ), lid + p( 4, 5 * s, 4 + i * .5f ), .61f, jet, .12f, 5 );
			}
			// The snapped side of the veil hangs lower.
			auto knot = p( 24, 28 * s, 184 );
			ball( knot, p( 5, 6, 7 ), jet );
			ring( knot + X * 4, X, 4.9f, 1, brass, 14 );
			stud( knot + X * 5, 3, lacquer );
			for ( int i = 0; i < 5; ++i ) {
				float y = s * ( 28 + 3 * i );
				curve( knot, p( 19, y + 21 * s, 194 ), p( 0, y, 163 + 6 * s + i ), 1.36f, i % 2 ? velvet : jet,
					   .54f );
			}
			curve( p( 30, s * 3, 178 ), p( 33, s * 8, 178 ), p( 25, s * 14, 184 ), .39f, mahogany, .12f );
		}
		ball( p( 36, 0, 192 ), p( 2.6f, 7.9f, 6.8f ), rose, 24, 12 );
		ball( p( 38.35f, 0, 192 ), p( .84f, 1.73f, 5.8f ), voids, 14 );
		stud( p( 38.43f, -2.67f, 194.1f ), .98f, pearl );
		stud( p( 38.25f, -3.91f, 192.4f ), .39f, pearl );
		// The bobbin thread laces the lips shut. One end is still loose.
		ball( p( 31.54f, 0, 177 ), p( 1.2f, 5.62f, 2.24f ), lacquer, 18 );
		curve( p( 30, -6, 177 ), p( 35.9f, 0, 177.4f ), p( 30, 6, 176.5f ), .52f, voids );
		for ( int i = -2; i <= 2; ++i ) {
			const float y = 2.f * i;
			curve( p( 31, y - .9f, 180 ), p( 36 - i * i * .53f, y, 177 ), p( 29, y + .75f, 174 ), .34f, yarn,
				   .29f, 6 );
		}
		curve( p( 32, -4, 178 ), p( 41, -4, 172 ), p( 35, -10, 160 ), .37f, yarn );
		curve( p( 35, -10, 160 ), p( 40, -13, 158 ), p( 40, -13, 155 ), .37f, yarn );

		// Cards 1–5 make an eye when read vertically. Each perforation
		// has a cut edge and a view through to the dark reader behind it.
		box( p( -5, 0, 245 ), p( 4, 105, 39 ), jet );
		part = 2;
		constexpr const char* punches[] = { "..o...ooooo...o..", "o..ooo..o..ooo..o", ".oo....ooo....oo.",
											"...ooo..o..ooo...", "o.....ooooo.....o" };
		for ( int j = 0; j < 5; ++j ) {
			const float h = 230 + j * 6.6f;
			for ( int k = -8; k <= 8; ++k ) {
				const auto pos = p( 1, k * 5.8f, h );
				if ( punches[j][8 + k] == '.' ) {
					for ( float s : { -1.f, 1.f } ) {
						const auto c = pos + s * .5f * X;
						const auto w = s * 2.9f * Y, t = 2.95f * Z;
						face( c - w - t, c + w - t, c + w + t, c - w + t, parchment );
					}
					continue;
				}
				const auto inner = [=]( int n ) {
					float q = turn * n / 8;
					return pos + 1.92f * ( Y * cosf( q ) + Z * sinf( q ) );
				};
				const auto outer = [=]( int n ) {
					constexpr int y[] = { 1, 1, 0, -1, -1, -1, 0, 1 };
					return pos + p( 0, 2.9f * y[n % 8], 2.95f * y[( n + 6 ) % 8] );
				};
				constexpr V3 d{ .5f, 0, 0 };
				for ( int i = 0; i < 8; ++i ) {
					auto a = inner( i ), b = inner( i + 1 ), c = outer( i ), e = outer( i + 1 );
					face( a + d, c + d, e + d, b + d, parchment );
					face( a - d, b - d, e - d, c - d, parchment );
					face( a + d, b + d, b - d, a - d, mahogany );
				}
			}
			for ( float s : { -1.f, 1.f } ) {
				const V3 lip = p( 1, 0, h + 2.95f * s );
				face( lip - .5f * X - 49.3f * s * Y, lip + .5f * X - 49.3f * s * Y,
					  lip + .5f * X + 49.3f * s * Y, lip - .5f * X + 49.3f * s * Y, parchment );
				box( p( 1, s * 51, h ), p( 1, 3.4f, 5.9f ), parchment );
				taper( p( 1, s * 52, h ), p( 1, s * 54, h ), 1.32f, 2.1f, brass );
				for ( float y : { 31.9f, 50.6f } ) {
					stud( p( 1.6f, s * y, h ), .97f, brass );
					if ( j < 4 )
						curve( p( 1, s * y, h ), p( 4, s * y + .6f, h + 3.3f ), p( 1, s * y, h + 6.6f ), .52f,
							   yarn, .41f, 5 );
				}
			}
		}

		// The open shuttle runs on a fixed race. A wound pirn and two
		// ivory cheeks travel together from −12 to +15 cm along the race.
		part = 0;
		rod( p( 25, -68, 145 ), p( 25, 68, 145 ), 2.8f, brass, 12 );
		for ( float s : { -1.f, 1.f } )
			stud( p( 25, 68 * s, 145 ), 4, jet );
		part = 1;
		for ( float s : { -1.f, 1.f } ) {
			curve( p( 25, -51, 157 ), p( 25, 0, 157 + 14 * s ), p( 25, 51, 157 ), 1.2f, bone, 2, 21 );
			curve( p( 26, -49, 157 ), p( 28, 0, 157 + 14 * s ), p( 26, 49, 157 ), .63f, gilt, .63f, 19 );
			taper( p( 25, s * 43, 157 ), p( 25, s * 61, 157 ), 4.2f, 1, lemon, 12 );
			ring( p( 25, s * 44, 157 ), Y, 4.1f, .92f, brass, 12 );
			rod( p( 25, 20 * s, 152 ), p( 25, 20 * s, 147.5f ), 2, jet );
		}
		rod( p( 25, -46, 157 ), p( 25, 46, 157 ), 1.6f, copper );
		surface( 14, 60, damask, []( float u, float v ) {
			const float r = 2.6f + 1.8f * sinf( .5f * turn * v ) + .43f * sinf( turn * ( 16 * v - u ) );
			return p( 25 + r * cosf( turn * u ), 49 * v - 27, 157 - r * sinf( turn * u ) );
		} );
		for ( float y : { -27, 22 } )
			rod( p( 25, y - 1, 157 ), p( 25, y + 1, 157 ), 4.1f, gilt, 14 );

		// The jaw carries a second, independent rail in front of the race.
		// Even the shortest drops clear the shuttle as the fringe swings out.
		part = 0;
		for ( float s : { -1.f, 1.f } ) {
			curve( p( 26, 20 * s, 172 ), p( 42, 24 * s, 169 ), p( 40, 20 * s, 155 ), 2.25f, brass, 1.62f );
			stud( p( 40, 20 * s, 155 ), 2.9f, lacquer );
		}
		rod( p( 40, -20, 155 ), p( 40, 20, 155 ), 1.25f, gilt, 12 );
		part = 3;
		for ( int i = -4; i <= 4; ++i ) {
			const auto root = p( 40, i * 4.1f, 155 );
			const float drop = 37 - 4 * std::abs( i ) + 3.7f * sinf( 1.62f * i );
			ring( root, Y, 1.62f, .48f, brass, 10 );
			curve( root - 1.5f * Z, root + p( 2.6f, .4f, -.45f * drop ), root - drop * Z, .47f, yarn, .3f );
			for ( int k = 1; k <= 4; ++k ) {
				const float v = k * .19f;
				V3 at = root + p( 5.2f * v * ( 1 - v ), 0, -drop * v );
				stud( at, 1.31f, k == 3 ? bone : jet );
			}
			auto tip = root - Z * drop;
			taper( tip + 5 * Z, tip, .54f, 1.85f, i % 2 ? jet : lacquer, 7 );
			taper( tip, tip - 3 * Z, 1.85f, .28f, i % 2 ? brass : rose, 7 );
		}
		part = 0;
	}

	void press() {
		// The press has swallowed its operator. The chin has grown into
		// the bed. Only the upper face travels with the impression plate.
		const auto first = m.vertices.size();
		constexpr Finish blacking{ { .056f, .067f, .081f }, 33, .51f };
		constexpr Finish petrol{ { .03f, .147f, .151f }, 35, .31f };
		constexpr Finish flesh{ { .539f, .338f, .229f }, 39, .47f };
		constexpr Finish welt{ { .39f, .105f, .072f }, 39, .44f };
		constexpr Finish oxblood{ { .295f, .033f, .038f }, 40, .31f };
		constexpr Finish tongue{ { .401f, .067f, .065f }, 40, .28f };
		constexpr Finish tendon{ { .593f, .31f, .19f }, 40, .34f, 0, TissueSite::Tendon };
		constexpr Finish bronze{ { .436f, .216f, .09f }, 33, .4f };
		constexpr Finish worn{ { .645f, .431f, .201f }, 33, .29f };
		constexpr Finish salt{ { .101f, .311f, .269f }, 33, .64f };
		constexpr Finish biscuit{ { .535f, .446f, .32f }, 32, .46f };
		constexpr Finish ivory{ { .812f, .693f, .503f }, 35, .23f };
		constexpr Finish fissure{ { .072f, .029f, .023f }, 32, .75f };
		constexpr Finish ink{ { .115f, .006f, .012f }, 40, .22f };
		constexpr Finish ember{ { .72f, .069f, .009f }, 34, .31f, .68f };
		const auto sq = []( float x ) { return x * x; };
		const auto hill = [=]( float y, float z ) { return expf( -sq( y ) - sq( z ) ); };

		// Each fillet, land and bevel gets its own normal across the turn.
		// Horizontal sections can range from a round shaft to a square plinth.
		struct Land {
			float h, depth, breadth, shift;
			Finish material;
		};
		const auto cast = [&]( V3 foot, float corner, int n, std::initializer_list<Land> profile ) {
			const auto at = [&]( Land l, float u ) {
				const float a = turn * u, c = cosf( a ), s = sinf( a );
				return foot + V3{ l.shift + l.depth * c / sqrtf( 1 - corner * s * s ),
								  l.breadth * s / sqrtf( 1 - corner * c * c ), l.h };
			};
			for ( auto row = profile.begin() + 1; row != profile.end(); ++row ) {
				const auto lo = row[-1], hi = row[0];
				surface( n, 1, lo.material, [&]( float u, float t ) {
					const auto a = at( lo, u );
					return a + t * ( at( hi, u ) - a );
				} );
			}
			for ( float s : { -1.f, 1.f } ) {
				const auto l = s < 0 ? profile.begin()[0] : profile.end()[-1];
				auto k = pin( foot + l.shift * X + l.h * Z, s * Z, l.material );
				for ( int i = 0; i < n; ++i ) {
					pin( at( l, s * i / n ), s * Z, l.material );
					tri( k, k + i + 1, k + ( i + 1 ) % n + 1 );
				}
			}
		};

		// Fold the casting around a raised central rib. A narrow return on
		// its back leaves a dark edge when viewed between the open scrolls.
		const auto leaf = [&]( V3 a, V3 b, V3 c, V3 d, float w, float h, Finish f, int n = 9 ) {
			const auto start = uint32_t( m.vertices.size() );
			surface( 8, n, f, [=]( float u, float t ) {
				const float q = 1 - t, angle = turn * u;
				const V3 l = q * q * a + 2 * q * t * b + t * t * c;
				const V3 r = q * q * b + 2 * q * t * c + t * t * d;
				const V3 spine = unit( r - l ), flank = unit( cross( spine, X ) );
				const float breadth = .04f + q * ( .37f + 3.45f * t );
				const float ridge = cosf( angle ) * ( .65f + .35f * cosf( 4 * angle ) );
				return q * l + t * r +
					   breadth * ( flank * ( w * sinf( angle ) ) + cross( flank, spine ) * ( h * ridge ) );
			} );
			const auto base = pin( a, unit( a - b ), f );
			const auto tip = pin( d, unit( d - c ), f );
			const auto end = start + 9 * n;
			for ( int k = 0; k < 8; ++k ) {
				tri( base, start + k + 1, start + k );
				tri( tip, end + k, end + k + 1 );
			}
		};

		part = 0;
		// The skirt necks in below the jaw, leaving four splayed feet.
		cast( V3{}, .9f, 44,
			  { { 4, 43, 60, 0, blacking },
				{ 8, 47, 63, 0, bronze },
				{ 10, 47, 63, 0, worn },
				{ 12, 44, 61, 0, petrol },
				{ 21, 36, 51, 0, blacking },
				{ 23, 36, 51, 0, bronze },
				{ 25, 38, 53, 0, petrol },
				{ 39, 37, 53, 0, blacking },
				{ 45, 42, 59, 0, bronze },
				{ 47, 44, 61, 0, worn },
				{ 49, 44, 61, 0, blacking },
				{ 51, 42, 60, 0, petrol },
				{ 56, 44, 62, 0, bronze },
				{ 59, 45, 62, 0, blacking } } );
		for ( float s : { -1.f, 1.f } ) {
			for ( float d : { -1.f, 1.f } ) {
				const V3 foot{ 31 * d, 52 * s, 0 };
				box( foot + 1.12f * Z, V3{ 36, 30, 2.24f }, blacking );
				cast( foot, .67f, 16,
					  { { 1.5f, 17, 14, 0, blacking },
						{ 3, 17, 14, 0, bronze },
						{ 5, 16, 13, 0, iron },
						{ 12, 13, 11, 0, blacking },
						{ 15, 9, 8, 0, blacking } } );
				taper( foot + V3{ 10 * d, 6 * s, 3 }, foot + V3{ 10 * d, 6 * s, 8 }, 3.6f, 2.5f, bronze, 6 );
				const V3 post{ 31 * d, 55 * s, 0 };
				// Polished running length with a bronze travelling bushing.
				rod( post + 61 * Z, post + 179 * Z, 5.4f, steel, 18 );
				cast( post, 0, 18,
					  { { 54, 12, 12, 0, blacking },
						{ 61, 12, 12, 0, bronze },
						{ 63, 12.4f, 12.4f, 0, worn },
						{ 65, 11, 11, 0, petrol },
						{ 76, 7.4f, 7.4f, 0, bronze },
						{ 77, 8.2f, 8.2f, 0, worn },
						{ 79, 8.2f, 8.2f, 0, blacking },
						{ 81, 6, 6, 0, blacking } } );
				cast( post, 0, 16,
					  { { 163, 6.4f, 6.4f, 0, bronze },
						{ 165, 8, 8, 0, worn },
						{ 167, 8, 8, 0, blacking },
						{ 175, 12, 12, 0, petrol },
						{ 192, 12, 12, 0, bronze },
						{ 195, 9, 9, 0, blacking } } );
				part = 1;
				cast( post, 0, 16,
					  { { 111, 7.5f, 7.5f, 0, bronze },
						{ 114, 10, 10, 0, worn },
						{ 117, 10, 10, 0, blacking },
						{ 120, 9, 9, 0, petrol },
						{ 143, 8.5f, 8.5f, 0, blacking },
						{ 145, 10, 10, 0, bronze },
						{ 149, 10, 10, 0, worn },
						{ 151, 8, 8, 0, blacking } } );
				part = 0;
			}
			// Compressed tendons peel away from the base and return to the
			// rail seats. The shorter ridges stop inside the bend.
			for ( int k = 0; k < 4; ++k ) {
				float y = ( 27 + 5.f * k ) * s;
				leaf( V3{ 39, .74f * y, 54 }, V3{ 53, 1.45f * y, 51 }, V3{ 50, y, 17 }, V3{ 45, y * 1.25f, 7 },
					  4.3f, 4.8f, k == 2 ? bronze : petrol );
			}
			curve( V3{ 42, 56 * s, 61 }, V3{ 56, 57 * s, 34 }, V3{ 45, 55 * s, 9 }, 3.8f, bronze, 1.35f );
			for ( float z : { 16.f, 48.f, 59.f } )
				stud( V3{ 47, s * 55, z }, 2.45f, worn );
			// Outer braces have clear air between their cast webs and the slides.
			for ( float x : { -16.f, 16.f } ) {
				leaf( V3{ x, 56 * s, 54 }, V3{ x, 85 * s, 90 }, V3{ x, 63 * s, 122 }, V3{ x, 59 * s, 184 },
					  5.75f, 4.25f, petrol, 15 );
				curve( V3{ x, 57 * s, 52 }, V3{ x, 83 * s, 94 }, V3{ x, 66 * s, 140 }, 2.54f, bronze, 1.17f,
					   12 );
				for ( int j = 0; j < 3; ++j )
					leaf( V3{ x, 67 * s, 85 + j * 15.f }, V3{ x, 72 * s, 94 + j * 15.f },
						  V3{ x, 77 * s, 99 + j * 16.f }, V3{ x, 74 * s, 114 + j * 16.f }, 2.52f, 2.38f,
						  j == 1 ? bronze : blacking, 7 );
			}
		}

		// The pleated throat is in two sliding leaves. The travelling
		// pleats pass in front of the fixed, deeper lining at the bottom.
		for ( int j = 0; j < 2; ++j ) {
			part = j;
			surface( 72, 11, j ? ink : oxblood, [=]( float u, float t ) {
				const float y = 2 * u - 1, q = turn * ( 12 * u + .16f * sinf( 4 * t + 3 * y ) );
				return V3{ 1 + 12.f * j + 11 * sq( y ) + 2.21f * cosf( q ) + .51f * cosf( 2 * q ), 39 * y,
						   j ? 95 + 20 * t + 2 * sinf( q ) : 62 + 42 * t };
			} );
			for ( float s : { -1.f, 1.f } )
				for ( int k = 1; k < 4; ++k ) {
					float y = s * ( 8.3f * k + j * 1.3f );
					curve( V3{ 5 + k * 1.2f + 12 * j, y, j ? 97.f : 63.f },
						   V3{ 8 + k * 1.2f + 12 * j, y * .68f, j ? 105.f : 78.f },
						   V3{ 3 + k * 1.2f + 12 * j, y, j ? 114.f : 100.f }, 1.22f, k == 2 ? ember : oxblood,
						   .34f, 6 );
				}
			// Both plates retain their true machined corners. The dental
			// arch rolls forward over that flat contact plane.
			const float dir = j ? -1.f : 1.f, z = j ? 116.f : 62.f;
			box( Z * z, V3{ 85, 93, 7 }, bronze );
			for ( float h : { -2.45f, 2.45f } )
				rod( V3{ 42.6f, -46.5f, z + h }, V3{ 42.6f, 46.5f, z + h }, .67f, worn );
			const auto gum = [=]( float y ) {
				return V3{ 44 - .0067f * sq( y ), y, z + dir * ( 2.7f + .0018f * sq( y ) ) };
			};
			surface( 12, 64, oxblood, [=]( float u, float t ) {
				const float y = 82 * t - 41, a = turn * u;
				const float seed = cosf( turn * ( y / 7.3f + j * .26f ) );
				return gum( y ) +
					   V3{ ( 5.55f - .58f * seed ) * cosf( a ), 0, -( 4.7f - .64f * seed ) * sinf( a ) };
			} );
			for ( float s : { -1.f, 1.f } ) {
				ball( gum( 40 * s ), V3{ 6.6f, 5.3f, 4.9f }, ink, 10, 5 );
				for ( int k = 0; k < 5; ++k ) {
					const float y = ( 3.85f + 7.57f * k + .56f * s * j ) * s;
					const V3 root = gum( y );
					const bool canine = k == ( j ? 3 : 2 ), broken = j && k == 1 && s < 0;
					const float length = broken ? 7.2f : canine ? 18.3f : 14.4f - .62f * k + 1.05f * sinf( y );
					const auto crown = [=]( float u, float t ) {
						const float angle = dir * turn * u, c = cosf( angle ), b = sinf( angle );
						const float narrowing = canine ? 1 - .89f * sq( t ) : 1 - .21f * sq( t );
						const float r = narrowing * ( .83f + .21f * sinf( 3.13f * t ) );
						const float edge =
							( broken ? 1.52f : .51f ) * sinf( angle * 3 + y ) + b * sinf( y * .73f );
						return root + V3{ 4.3f * r * c / sqrtf( 1 - .64f * b * b ) + 3.4f * sinf( 2.28f * t ),
										  3.53f * r * b / sqrtf( 1 - .67f * c * c ) + t * .77f * cosf( y ),
										  dir * ( t * length + edge * sq( t ) ) };
					};
					const Finish enamel = broken ? bronze : k == 4 ? biscuit : ivory;
					const auto toothStart = m.vertices.size();
					surface( 16, 7, enamel, crown );
					for ( auto v = toothStart; v < m.vertices.size(); ++v ) {
						auto& pt = m.vertices[v];
						const float where = dir * ( pt.p.z - root.z ) / length;
						const float stain =
							std::clamp( .83f - 1.34f * where + .14f * sinf( pt.p.y * 4 ), 0.f, .85f );
						pt.c.xyz *= V3{ 1.f - stain * .6f, 1.f - stain * .79f, 1.f - stain * .92f };
					}
					const auto tip = pin( root + V3{ 2.56f, .77f * cosf( y ), dir * length }, dir * Z, enamel );
					for ( int i = 0; i < 16; ++i ) {
						pin( crown( i / 16.f, 1 ), Z * dir, enamel );
						tri( tip, tip + 1 + i, tip + 1 + ( i + 1 ) % 16 );
					}
				}
			}
		}

		part = 0;
		// The folded metal fans sit behind the swollen chin.
		surface( 56, 21, flesh, [=]( float u, float t ) {
			const float y = ( u * 2 - 1 ) * ( 15 + 20 * t );
			const float z = 17 + t * 46 + .007f * sq( y ) * ( 1 - t );
			const float cheek = hill( ( std::abs( y ) - 16 ) / 9, ( z - 47 ) / 12 );
			const float tip = hill( y / 16, ( z - 36 ) / 12 );
			const float lip = hill( y / 22, ( z - 59 ) / 3.8f );
			const float cleft = hill( y / 2.4f, ( z - 39 ) / 5 );
			return V3{ 35 + 19 * tip + 11 * cheek + 12 * lip - 3.4f * cleft - .011f * sq( y ) + 5.1f * t, y,
					   z };
		} );
		for ( float s : { -1.f, 1.f } ) {
			curve( V3{ 51, 0, 59 }, V3{ 53, 17 * s, 54 }, V3{ 36, 37 * s, 63 }, 3.31f, oxblood, 1.1f, 12 );
			leaf( V3{ 44, 4 * s, 19 }, V3{ 53, 24 * s, 31 }, V3{ 56, 24 * s, 48 }, V3{ 40, 36 * s, 58 }, 5.5f,
				  4.2f, welt, 12 );
			curve( V3{ 43, 8 * s, 19 }, V3{ 57, 29 * s, 39 }, V3{ 41, 33 * s, 54 }, 1.9f, tendon, .4f, 9 );
			for ( int k = 0; k < 3; ++k ) {
				const auto root = V3{ 45, ( 6 + k * 4.f ) * s, 25 + k * 3.f };
				leaf( root, root + V3{ 4, 10 * s, -3 }, V3{ 44, ( 34 + k * 3.f ) * s, 18 + 5.f * k },
					  V3{ 38, ( 40 + k * 3.f ) * s, 31 + 7.f * k }, 3.2f, 2.57f, k == 1 ? salt : bronze, 7 );
			}
		}

		part = 1;
		cast( V3{}, .81f, 36,
			  { { 118, 36, 44, -3, blacking },
				{ 123, 38, 47, -3, bronze },
				{ 125, 37, 48, -3, petrol },
				{ 144, 38, 47, -5, blacking },
				{ 151, 39, 48, -4, bronze },
				{ 153, 39, 48, -4, petrol },
				{ 158, 36, 45, -5, blacking } } );
		rod( Z * 155, Z * 198, 10, steel, 20 );
		taper( Z * 156, Z * 163, 21, 12, bronze, 24 );

		// One continuous relief. The paired frontal bosses converge on the
		// bridge. The zygoma cuts back abruptly to the sunken temple, with
		// a pale pad caught between the alar crease and the upper lip.
		const auto mask = [=]( float y, float z ) {
			const float a = std::abs( y ), x = a - 20.2f;
			const float lid = z - 147.3f - .16f * x - .037f * y;
			const float orbit = hill( x / 10, lid / 5.8f );
			const float cheek = hill( ( a - 26 ) / 11, ( z - 137 - .21f * ( a - 26 ) ) / 6.7f );
			const float ridge = hill( x / 15, ( lid - 8.6f ) / 4.2f );
			const float jaw = hill( ( a - 11 ) / 10, ( z - 125 ) / 7.6f );
			const float crease = hill( ( a - 12 + .93f * ( z - 130 ) ) / 1.61f, ( z - 129 ) / 6.5f );
			const float lip = hill( y / 23, ( z - 119.6f - 1.8f * sinf( .27f * a ) ) / 2.2f );
			const float nose = hill( y / 5.4f, ( z - 143 ) / 14 );
			const float tip = hill( ( y - .7f ) / 5.9f, ( z - 133 ) / 4.7f );
			const float wing = hill( ( a - 6.45f ) / 3, ( z - 132 ) / 3.36f );
			const float root = hill( ( a - 4 ) / 1.1f, ( z - 158 ) / 7 );
			const float brow = hill( ( a - 8 ) / 6, ( z - 155 ) / 10 );
			const float rim = sq( a / 42.f );
			const float edge = 38 + 10 * hill( y / 28, ( z - 145 ) / 30 ) - 13 * rim * rim;
			return V3{ edge + 11 * cheek - 9 * orbit + 6.5f * ridge + 6 * jaw - 2.8f * crease + 4 * lip +
						   10 * nose + 10.5f * tip + 7.7f * wing + 4 * brow - 1.67f * root -
						   11 * sq( std::max( 0.f, ( z - 159 ) / 5.f ) ),
					   y, z };
		};
		const auto faceStart = m.vertices.size();
		const auto countenance = [=]( float u, float t ) {
			const float y = ( u * 2 - 1 ) * ( 39 + 5 * sinf( 2.7f * t ) );
			const float z = 116.6f + 48.3f * t + ( 1 - t ) * ( 1.6f * cosf( y * .31f ) - .0018f * sq( y ) );
			return mask( y, z );
		};
		surface( 96, 50, flesh, countenance );
		surface( 48, 4, welt, [=]( float u, float t ) {
			const auto a = countenance( u, 1 );
			return a + t * ( V3{ 5, a.y * .95f, 152 } - a ) + Z * ( 1.6f * sinf( t * turn * .5f ) );
		} );
		for ( float s : { -1.f, 1.f } )
			surface( 25, 4, oxblood, [=]( float u, float t ) {
				const auto a = countenance( .5f * ( 1 + s ), s > 0 ? 1 - u : u );
				return a + t * ( V3{ 9, 37 * s, .71f * a.z + 39.5f } - a );
			} );
		for ( auto i = faceStart; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			const float y = v.p.y, z = v.p.z, a = std::abs( y );
			const float orbit = hill( ( a - 20 ) / 15, ( z - 147 - .19f * ( a - 20 ) ) / 8.8f );
			const float oil = hill( ( a - 16 - 1.7f * sinf( .28f * z + .6f * y ) ) / 2.71f, ( z - 136 ) / 10 );
			const float patina = std::clamp( .88f * orbit + .68f * oil + .73f * sq( a / 44 ) +
												 .33f * hill( y / 12, ( z - 128 ) / 3.76f ),
											 0.f, .97f );
			v.c.xyz += ( V3{ .083f, .033f, .028f } - v.c.xyz ) * patina;
			v.n.w -= oil * .19f;
		}
		for ( float s : { -1.f, 1.f } ) {
			const float cy = 20.2f * s, cz = 147.3f + .75f * s;
			// Thick eyelids disappear under the cheek and curl back onto a separate
			// vitreous insert. The upper margin stands proud of the lower.
			const auto orbit = [=]( float u, float r ) {
				const float a = turn * u, b = sinf( a ), dy = 10.74f * cosf( a ) * r;
				return V3{ 48.3f - .16f * s * dy + 1.15f * b, cy + dy,
						   cz + .16f * s * dy + r * b * ( 5.04f + .97f * b + .34f * s ) };
			};
			surface( 40, 8, s > 0 ? welt : oxblood, [=]( float u, float t ) {
				const V3 a = orbit( u, 1.55f - .55f * t );
				const float bias = 3.4f + sinf( turn * u );
				const float x = mask( a.y, a.z ).x - .85f;
				return V3{ x + ( a.x - x ) * t + bias * sinf( t * turn * .5f ), a.y, a.z };
			} );
			surface( 40, 5, s > 0 ? ivory : tendon, [=]( float u, float t ) {
				const float r = 1.06f - 1.045f * t;
				return orbit( u, r ) + X * ( 4.52f * ( 1 - r * r ) - .15f );
			} );
			const V3 centre{ 52.14f, cy + ( s > 0 ? -.8f : -.43f ), cz + ( s > 0 ? .12f : -.94f ) };
			ball( centre, V3{ 1.23f, 4.52f, 4.54f }, jet, 20, 8 );
			ball( centre + .8f * X, V3{ .85f, 3.86f, 3.86f }, s > 0 ? flame : ember, 20, 7 );
			ring( centre + 1.57f * X, X, 2.46f, .37f, s > 0 ? lemon : worn, 18 );
			ball( centre + 1.58f * X, V3{ .51f, 1.85f, 2.31f }, voids, 12, 6 );
			stud( centre + V3{ 2.01f, -1.45f, 1.38f }, .61f, pearl );
			leaf( V3{ 53, 5 * s, 152 }, V3{ 58, 19 * s, 155 }, V3{ 50, 32 * s, 166 }, V3{ 29, 42 * s, 156 },
				  4.37f, 3.42f, flesh, 12 );
			curve( V3{ 53, 6 * s, 152 }, V3{ 57, 22 * s, 163 }, V3{ 34, 39 * s, 159 }, 1.14f, welt, .32f, 11 );
			curve( V3{ 47, 10 * s, 142 }, V3{ 56, 24 * s, 130 }, V3{ 37, 37 * s, 149 }, 1.06f, welt, 1.59f );
			// The alar wings overhang a deep nostril.
			const auto nostril = mask( 5.26f * s, 130.18f );
			ball( nostril, V3{ 2.36f, 3.08f, 1.76f }, fissure, 12, 5 );
			curve( mask( s, 129 ), nostril + V3{ 4, 0, 3 }, mask( 9 * s, 131 ), .51f, welt, .74f );
			curve( V3{ 50, 0, 118 }, V3{ 55, 11 * s, 124 }, V3{ 42, 28 * s, 117 }, 2.28f, ink, 1.15f );
			for ( int k = 0; k < 3; ++k ) {
				const auto root = V3{ 41, ( 24 + k * 3.f ) * s, 116 + k * 5.f };
				leaf( root, V3{ 50, 35 * s, 121 + 9.f * k }, V3{ 40, ( 47 + k * 5.f ) * s, 146 + 4.f * k },
					  V3{ 33, ( 46 + k * 5.f ) * s, 153 + 2.f * k }, 4, 4.47f, k == 1 ? tendon : welt, 11 );
			}
			for ( int k = 0; k < 2; ++k ) {
				V3 prev = mask( ( 29 + 3.f * k ) * s, 143 );
				for ( int n = 1; n <= 12; ++n ) {
					const float y = 29 + 3.f * k + .44f * n + .85f * sinf( 2.43f * n + s * k );
					const auto next = mask( y * s, 143 - ( 1.91f - .56f * k ) * n );
					taper( prev, next, .31f - .018f * n, .3f - .018f * n, fissure, 5 );
					prev = next;
				}
			}
		}

		// A bitten tongue rises between the two arches. A median groove
		// divides the swollen lobes. The sides disappear into the lining.
		part = 0;
		surface( 28, 18, tongue, [=]( float u, float t ) {
			const float a = turn * u, ridge = sinf( a ), c = cosf( a );
			const float bulk = .68f + .37f * sinf( 3.4f * t ) - .47f * sq( sq( t ) );
			const float groove = expf( -41 * c * c ) * std::max( 0.f, ridge );
			return V3{ -2 + 41 * t, 21 * bulk * c + 5 * sinf( t * 4.3f ),
					   71 + 4 * t + 4.85f * sinf( t * 4 ) + bulk * ( 8.2f * ridge - 2.76f * groove ) +
						   .45f * sinf( t * 51 + c * 7 ) };
		} );
		ball( V3{ 37.5f, -4, 72.2f }, V3{ 4.9f, 6.24f, 3.8f }, tongue, 12, 6 );
		for ( float s : { -1.f, 1.f } ) {
			for ( int k = 0; k < 4; ++k ) {
				const float y = s * ( 29 + 3.f * k );
				// Two overlapping fans of ragged buccal tissue. Like the
				// pharynx they slide past each other at different depths.
				part = 0;
				leaf( V3{ 29, y, 62 }, V3{ 22, 42 * s, 75 }, V3{ 15, 42 * s, 86 }, V3{ 14, y, 98 - k * 4.3f },
					  4, 3.5f, k == 1 ? tendon : welt, 8 );
				part = 1;
				leaf( V3{ 33, y, 117 }, V3{ 36, 43 * s, 109 }, V3{ 29, 43 * s, 97 },
					  V3{ 27, y, 90 + k * 4.81f }, 3.44f, 2.51f, k == 2 ? tendon : oxblood, 8 );
			}
			// Fine branches lie on the malar surface, clear of the lens.
			for ( int k = 0; k < 3; ++k ) {
				const float y = ( 15.3f + 4.88f * k ) * s;
				auto last = mask( y, 140.7f );
				for ( int i = 1; i <= 8; ++i ) {
					const float dz = i * ( 1.55f + .28f * s );
					const V3 next = mask( y - s * ( dz * .28f + sinf( i * 1.34f + k ) ), 140.7f - dz );
					taper( last, next, .26f - .02f * i, .25f - .02f * i, ink, 5 );
					last = next;
				}
			}
		}

		// Leave an open gap above the face through the entire lift.
		// Recess the top beam behind the sweep of the lower wheel rim.
		part = 0;
		cast( V3{}, .84f, 36,
			  { { 172, 32, 57, -11, blacking },
				{ 175, 33, 62, -11, bronze },
				{ 178, 32, 64, -11, worn },
				{ 180, 30, 62, -11, petrol },
				{ 190, 30, 62, -11, blacking },
				{ 192, 33, 65, -11, bronze },
				{ 195, 32, 65, -11, blacking } } );
		// A split cap and openwork corbels cradle the axle.
		taper( Z * 192, Z * 225, 19, 11, petrol, 20 );
		rod( V3{ -30, 0, 235 }, V3{ 24, 0, 235 }, 15, blacking, 24 );
		rod( V3{ -34, 0, 235 }, V3{ 43, 0, 235 }, 6.2f, steel, 18 );
		ring( V3{ -30, 0, 235 }, X, 13.4f, 2.6f, bronze, 20 );
		for ( float s : { -1.f, 1.f } ) {
			const V3 post{ 31, 55 * s, 0 };
			rod( V3{ 0, 55 * s, 182 }, post + 182 * Z, 8.7f, petrol, 16 );
			const V3 cap{ 31, 59.5f * s, 201 };
			taper( post + 192 * Z, cap, 9.54f, 6.15f, bronze, 12 );
			taper( cap, V3{ 31, 63 * s, 210 }, 6.2f, 1.87f, worn, 12 );
			leaf( V3{ 0, 57 * s, 182 }, V3{ -4, 54 * s, 211 }, V3{ -8, 18 * s, 221 }, V3{ -1, 3 * s, 236 },
				  10.5f, 10.1f, petrol, 12 );
			curve( V3{ -4, 56 * s, 194 }, V3{ -12, 56 * s, 222 }, V3{ -18, 2 * s, 239 }, 4.6f, bronze, 2.7f );
			curve( V3{ -7, 50 * s, 189 }, V3{ -16, 43 * s, 214 }, V3{ -15, 10 * s, 223 }, 2.3f, worn, 1.05f );
			// Split fins, their outside edges eaten into curled tongues.
			leaf( V3{ 2, 50 * s, 178 }, V3{ 12, 82 * s, 194 }, V3{ 14, 67 * s, 225 },
				  V3{ 8, 72 * s, 244 + 6 * s }, 6.65f, 5.5f, petrol, 13 );
			for ( int k = 0; k < 4; ++k ) {
				const float h = 192 + 8.1f * k;
				leaf( V3{ 6, 64 * s, h }, V3{ 17, 69 * s, h + 12 }, V3{ 4, 79 * s, h + 17 },
					  V3{ 3, ( 74 + 4 * sinf( k * 3.2f + s ) ) * s, h + 33 + s * 5 }, 3.6f, 3.48f,
					  k == 1 ? salt : bronze, 8 );
			}
			// An oil return runs behind each bearing to the foot of the machine.
			curve( V3{ -22, 7 * s, 235 }, V3{ -61, 33 * s, 239 }, V3{ -45, 45 * s, 170 }, 3.18f, bronze, 2.44f,
				   14 );
			curve( V3{ -45, 45 * s, 170 }, V3{ -49, 51 * s, 90 }, V3{ -32, 50 * s, 46 }, 2.44f, bronze, 2.67f );
		}

		part = 2;
		const V3 hub{ 31, 0, 235 };
		const auto spoke = [=]( float a ) { return Y * cosf( a ) + Z * sinf( a ); };
		// A deep tyre with turned rebates. The wide annular face carries
		// fifteen scalloped seats and one much heavier counterweight.
		constexpr float rim = 54 * 1.109f;
		const float section[][2] = { { 47, -4 }, { 49, -6 },	  { 58, -6 },	{ rim, -4 },
									 { rim, 3 }, { 58, 5 },		  { 56.4f, 5 }, { 55.6f, 4 },
									 { 50, 4 },	 { 49.2f, 5.3f }, { 47, 4 },	{ 47, -4 } };
		const Finish bands[] = { bronze,   blacking, bronze, steel,	 worn,	  bronze,
								 blacking, petrol,	 worn,	 bronze, blacking };
		for ( int k = 0; k < 11; ++k ) {
			surface( 80, 1, bands[k], [&]( float u, float t ) {
				const auto a = section[k], b = section[k + 1];
				return hub + spoke( turn * u ) * ( a[0] + t * ( b[0] - a[0] ) ) +
					   X * ( a[1] + t * ( b[1] - a[1] ) );
			} );
		}
		rod( hub - X * 6, hub + X * 7, 13, bronze, 24 );
		ring( hub + X * 7, X, 11.36f, 1.96f, worn, 24 );
		taper( hub + X * 8, hub + X * 15, 8.8f, 6.46f, blacking, 8 );
		rod( hub + X * 15, hub + X * 16, 5.43f, bronze, 8 );
		for ( int i = 0; i < 15; ++i ) {
			const float a = turn * i / 15;
			const V3 b = spoke( a ), c = spoke( a + turn / 30 ), d = spoke( a + turn / 15 );
			const V3 root = hub + b * 10, outer = hub + c * 50;
			leaf( root, hub + 28 * b, hub + 33 * c, outer, 4.1f, 3.3f, i % 3 ? bronze : salt, 9 );
			curve( root + 2 * X, hub + 31 * b + 4 * X, outer + X * 2, 1.21f, worn, .52f, 8 );
			curve( hub + 26 * d, hub + 36 * d, outer, 1.32f, bronze, 2.67f, 6 );
			taper( hub + 53 * c + X * 3, hub + 53 * c + X * 6, 2.25f, 1.68f, worn, 6 );
			if ( i % 3 == 0 )
				leaf( hub + b * 48, hub + b * 38 + X * 3, hub + b * 33 + X * 3, hub + b * 29, 2.57f, 2.84f,
					  bronze, 6 );
		}
		// A battered red enamel sector breaks the rotational symmetry so
		// the take-up and drop show from across the street.
		for ( int k = 0; k < 7; ++k ) {
			const float a = 1.52f + .132f * k;
			const V3 radial = spoke( a );
			slab( hub + radial * 52 + X * 5.4f, 2.4f * X, 5.82f * radial, cross( X, radial ) * 3.26f, lacquer );
			stud( hub + radial * 52.3f + X * 7.65f, 1.72f, k == 3 ? pearl : bronze );
		}
		part = 0;

		// Salt blooms around the cool rim and ferric runs follow the bed.
		// All wear and soft weights are attached to the material in bind cm.
		for ( auto i = first; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			const V3 q = v.p.xyz;
			const float mat = v.p.w;
			const float a = std::abs( q.y );
			const float grain = sinf( 2.32f * q.x + 1.59f * q.z ) * sinf( 1.31f * q.y - .78f * q.z );
			const float leak = sinf( 1.41f * q.y + .93f * q.x + .72f * cosf( .19f * q.z ) );
			const float cloud = cosf( q.z * .34f - q.x * .23f + sinf( q.y * .57f ) );
			const float stain = std::clamp( .19f + .32f * leak + .33f * cloud + .27f * grain, 0.f, .91f );
			if ( mat == 33 || mat == 35 ) {
				const float heel = std::clamp( 1 - q.z / 27, 0.f, 1.f );
				const float wear = stain * ( .44f + .33f * heel + .19f * std::abs( v.n.z ) );
				const V3 oxide = v.c.x > 1.34f * v.c.y ? V3{ .056f, .174f, .138f } : V3{ .192f, .067f, .023f };
				if ( mat == 33 )
					v.c.xyz += wear * ( oxide - v.c.xyz );
				v.c.xyz *= 1 + .11f * grain - .31f * heel - .18f * stain;
				v.n.w = std::clamp( v.n.w + .16f * wear + .08f * heel, .17f, .82f );
			}
			if ( mat != 39 && mat != 40 )
				continue;
			const float mottling = stain * ( mat == 39 ? .38f : .24f );
			v.c.xyz *= V3{ 1.08f - .72f * mottling, 1 - mottling, .98f - .46f * mottling };
			v.n.w = std::clamp( v.n.w + .09f * grain - .09f * stain, .14f, .64f );
			// A dead strip at both tooth beds prevents a slipping gumline.
			// The strongest movement is across the cheeks and nose.
			if ( v.uv.w == 1 && q.z > 121 ) {
				const float cheek = hill( ( a - 25 ) / 10, ( q.z - 135 ) / 6 );
				const float nostril = hill( q.y / 8, ( q.z - 133 ) / 5 );
				const float brow = hill( ( a - 8 ) / 6, ( q.z - 155 ) / 5 );
				v.uv.z =
					std::clamp( q.x * .07f - 2.f, 0.f, 1.f ) * ( .88f * cheek + .56f * nostril - .53f * brow );
			} else if ( v.uv.w == 0 && q.z < 57 ) {
				v.uv.z = -.64f * hill( q.y / 15, ( q.z - 39 ) / 10 );
			} else if ( q.z > 74 && q.z < 104 ) {
				const float inside = std::clamp( ( 39 - q.x ) / 10, 0.f, 1.f );
				v.uv.z = inside * ( .87f * hill( q.y / 22, ( q.z - 83 ) / 6 ) -
									.8f * hill( ( a - 32 ) / 7, ( q.z - 92 ) / 11 ) );
			}
		}
	}

	void signal() {
		// Three eyes in one long skull. The chest has opened along the sternum,
		// leaving two ranks of ribs that meet as teeth inside a second mouth.
		const auto first = m.vertices.size();
		constexpr Finish hide{ { .228f, .124f, .119f }, 39, .49f };
		constexpr Finish wax{ { .522f, .326f, .239f }, 39, .41f };
		constexpr Finish livid{ { .159f, .043f, .056f }, 39, .44f };
		constexpr Finish sail{ { .502f, .035f, .041f }, 39, .39f };
		constexpr Finish gum{ { .388f, .057f, .053f }, 40, .32f };
		constexpr Finish cord{ { .607f, .264f, .167f }, 40, .31f, 0, TissueSite::Tendon };
		constexpr Finish wine{ { .111f, .009f, .023f }, 40, .27f };
		constexpr Finish sclera{ { .718f, .517f, .349f }, 40, .22f };
		constexpr Finish marrow{ { .607f, .446f, .288f }, 32, .48f, 0, TissueSite::Bone };
		constexpr Finish shale{ { .106f, .065f, .059f }, 32, .63f };
		constexpr Finish dentine{ { .791f, .637f, .422f }, 35, .31f };
		constexpr Finish hoof{ { .056f, .031f, .043f }, 35, .37f };
		constexpr Finish socket{ { .021f, .006f, .013f }, 40, .23f };
		const auto hill = []( float x ) { return expf( -x * x ); };
		const auto sat = []( float x ) { return std::clamp( x, 0.f, 1.f ); };

		// Continuous rings with shared flank normals. Compute the tangent
		// across the actual neighbouring samples, including the wrapped seam.
		const auto loft = [&]( int n, int rows, Finish f, auto sample ) {
			const auto begin = uint32_t( m.vertices.size() );
			const auto index = [=]( int i, int j ) { return begin + j * n + ( i + n ) % n; };
			const auto site = [&]( int i, int j ) -> V3 { return m.vertices[index( i, j )].p.xyz; };
			for ( int j = 0; j <= rows; ++j )
				for ( int i = 0; i < n; ++i )
					pin( sample( turn * i / n, float( j ) / rows ), X, f );
			for ( int j = 0; j <= rows; ++j ) {
				V3 centre = {};
				for ( int i = 0; i < n; ++i ) {
					const auto a = site( i + 1, j ) - site( i - 1, j );
					const auto b = site( i, std::min( rows, j + 1 ) ) - site( i, std::max( 0, j - 1 ) );
					m.vertices[index( i, j )].n.xyz = unit( cross( a, b ) );
					if ( j )
						connect( index( i, j - 1 ), index( i + 1, j - 1 ), index( i + 1, j ), index( i, j ) );
					centre += site( i, j );
				}
				if ( !j || j == rows ) {
					centre /= float( n );
					const auto cap = pin(
						centre,
						unit( cross( site( 0, j ) - centre, site( 1, j ) - centre ) ) * ( j ? 1.f : -1.f ), f );
					for ( int i = 0; i < n; ++i )
						tri( cap, index( i, j ), index( i + ( j ? 1 : -1 ), j ) );
				}
			}
		};
		// The long bones have a keel on the outside and paired swellings
		// where the shaft turns into the joint. Choose the broad axis per bone.
		const auto bonePath = [&]( V3 a, V3 b, V3 c, V3 d, V3 axis, V3 widths, float depth, Finish f,
								   int rows = 10 ) {
			loft( 10, rows, f, [=]( float angle, float t ) {
				const float q = 1 - t;
				const V3 l = q * q * a + 2 * q * t * b + t * t * c;
				const V3 r = q * q * b + 2 * q * t * c + t * t * d;
				const V3 tangent = unit( r - l ), side = unit( cross( tangent, axis ) );
				const float radius = ( q * q * widths.x + 2 * q * t * widths.y + t * t * widths.z ) *
									 ( 1 + .14f * hill( ( t - .13f ) * 11 ) + .073f * cosf( 3 * angle + t ) );
				return q * l + t * r +
					   radius * ( side * ( depth * sinf( angle ) ) + cross( side, tangent ) * cosf( angle ) );
			} );
		};

		part = 0;
		// Two forward hocks and one recurved heel. The patella rises from
		// the continuous skin. The back leg bends away from the viewer.
		for ( V3 foot : { V3{ 15, -53, 0 }, V3{ 15, 53, 0 }, V3{ -60, 0, 0 } } ) {
			const auto out = unit( foot ), side = cross( Z, out );
			const float stagger = out.y > 0 ? 1.f : out.y < 0 ? -1.f : 0.f;
			const auto knee = .59f + .028f * stagger;
			const auto limb = [=]( float a, float t ) {
				const float hock = hill( ( t - .29f ) / .079f );
				const float joint = hill( ( t - knee ) / .084f );
				const float calf = hill( ( t - .435f ) / .101f );
				const float thigh = hill( ( t - .824f ) / .157f );
				const float heel = hill( t / .098f );
				const float c = cosf( a ), s = sinf( a );
				const float r = 5.65f + 5 * heel + 3.57f * hock + 4.21f * joint + 3.13f * calf + 7.67f * thigh;
				const float reach = 1 - .874f * t * t - .215f * hock + .193f * joint;
				const float ridge = ( .41f + .72f * calf + .82f * thigh ) * cosf( 4 * a + 1.4f * t ) +
									.54f * sinf( 7 * a - 2.6f * t ) + .85f * hock * cosf( 21 * t + a );
				const V3 centre = foot * reach + side * ( stagger * 8 * sinf( 4.8f * t ) + 3 * calf );
				return centre + out * ( ( r + ridge + 2 * joint * c ) * c ) +
					   side * ( ( .866f * r + ridge ) * s ) + Z * ( 126 * t );
			};
			loft( 26, 38, hide,
				  [=]( float a, float t ) { return limb( a, t ) + Z * ( 1.1f * hill( t * 44 ) ); } );
			loft( 28, 6, hoof, [=]( float a, float t ) {
				const auto rim = limb( a, t * ( .053f + .007f * sinf( a * 3 ) ) );
				return rim + ( out * cosf( a ) + side * sinf( a ) ) *
								 ( 1.31f + .85f * sinf( t * 3.14f ) + .19f * sinf( 10 * a ) );
			} );
			// The hoof cast covers the skin at the sole. Split nails emerge
			// through it and follow the three extensor bands over the instep.
			for ( int j = -1; j <= 1; ++j ) {
				const auto toe = foot + out * ( 20.f - 4 * std::abs( j ) ) + side * ( 10.f * j );
				bonePath( limb( j * .59f, .107f ), toe * .71f + foot * .29f + Z * 12, toe + Z * 8,
						  toe + Z * 1.56f, side, V3{ 4.38f, 5.5f, .78f }, .83f, hoof, 8 );
				curve( limb( j * .56f, .285f ), limb( j * .59f, .157f ) + out * 5, limb( j * .59f, .098f ),
					   1.14f, cord, 1.62f, 6 );
			}
			for ( float s : { -1.f, 1.f } ) {
				bonePath( limb( s * 1.97f, .22f ), limb( s * 1.96f, .36f ) - out * 8,
						  limb( s * 1.91f, .49f ) + side * ( s * 3 ), limb( s * 1.57f, knee ), side,
						  V3{ 1.28f, 3.41f, 2.51f }, .62f, wax );
				curve( limb( s * 1.09f, knee ), limb( s * .8f, .775f ) + out * 6, limb( s * .61f, .966f ),
					   1.63f, livid, 3.32f, 8 );
			}
			bonePath( limb( 0, knee - .069f ), limb( 0, knee ) + 8 * out, limb( 0, knee + .03f ) + out * 3,
					  limb( 0, knee + .121f ), side, V3{ 1.36f, 8.47f, 2.85f }, .58f, marrow );
		}

		// One shell from the pelvis to the occiput. The lopsided cheeks
		// under each opening grow out of the fluted sides of the skull.
		const auto skull = [=]( float a, float t ) {
			const float z = 97 + 218 * t;
			const float hip = hill( ( z - 113 ) / 14 ), lung = hill( ( z - 149 ) / 21 );
			const float crown = sat( ( z - 286 ) / 29 );
			const float ridge = cosf( a * 7 + .87f * sinf( z * .079f ) );
			const float jaw = hill( ( z - 180 ) / 12 ) + hill( ( z - 220 ) / 9 ) + hill( ( z - 259 ) / 9 );
			const float c = cosf( a ), s = sinf( a );
			const float r =
				( 1 - .89f * crown * crown ) *
				( 25 + 9 * hip + 6 * lung + jaw * 4.2f - 9 * hill( ( z - 98 ) / 7 ) + 1.37f * ridge +
				  .65f * cosf( a * 14 - .041f * z ) + 1.13f * sinf( 3 * a + .095f * z ) );
			const float lean = 2 + 4 * sinf( .036f * z - 1.14f ) - 17 * crown * crown;
			return V3{ lean + c * ( .776f * r - 5 * lung - 4 * hip ), s * r + 2.89f * sinf( z * .069f ), z };
		};
		loft( 60, 76, hide, skull );
		// Neural arches and the bifurcating occipital crest along the back.
		for ( int j = 0; j < 13; ++j ) {
			const float t = .094f + j * .066f;
			const auto root = skull( turn * .5f, t );
			bonePath( root, root - X * 15, root - X * 16 + Z * 8, root - X * 11 + Z * 15, Y,
					  V3{ 6.2f, 3.97f, .61f }, .71f, j > 7 ? shale : marrow, 7 );
			for ( float s : { -1.f, 1.f } )
				curve( root - 5 * X, root + 12 * s * Y - 6 * X + Z * 5,
					   skull( .5f * turn + s * .74f, t + .038f ), 2.79f, wax, 1.63f, 7 );
		}

		// A recess runs down between the ribs. Draw the inside wall back
		// under the lip and fit the two costal arches to its actual outline.
		const auto mouth = []( float a ) {
			const float c = cosf( a ), s = sinf( a );
			return V3{ 31 - 3 * c * c, 12.4f * s * ( 1 + .21f * c ) + 2.2f * c, 143 + 30 * c };
		};
		ball( V3{ 19, 0, 144 }, V3{ 5, 15, 32 }, socket, 28, 15 );
		surface( 48, 7, wine, [=]( float u, float t ) {
			const auto rim = mouth( u * turn );
			const float r = .51f + t * .49f;
			return V3{ rim.x - 11 * ( 1 - t ) + .58f * sinf( 11 * turn * u ), r * rim.y,
					   143 + r * ( rim.z - 143 ) };
		} );
		surface( 48, 9, gum, [=]( float u, float t ) {
			const auto rim = mouth( u * turn );
			const float fold = sinf( .5f * turn * t );
			const float crease = .64f * cosf( 14 * u * turn + 3 * t ) + .51f * sinf( 7 * u * turn );
			return rim + V3{ 5.8f * fold + crease * fold - 23 * t * t * t, 7 * t * sinf( turn * u ),
							 6 * t * cosf( turn * u ) };
		} );
		bonePath( V3{ 23, -3, 164 }, V3{ 38, 3, 146 }, V3{ 22, -5, 126 }, V3{ 25, 1, 119 }, Y,
				  V3{ 3.2f, 7.4f, 1.21f }, .53f, gum, 16 );
		for ( float s : { -1.f, 1.f } ) {
			curve( V3{ 24, s, 162 }, V3{ 36, 4 * s, 149 }, V3{ 27, 2 * s, 134 }, .87f, cord, .31f );
			for ( int j = 0; j < 8; ++j ) {
				const float t = float( j ) / 7;
				const auto seat = mouth( s * acosf( -.825f + t * 1.66f ) );
				const float span = 26 + 9 * sinf( t * 3.14f ) + 2.29f * s;
				const float fall = 8 - 6 * t;
				const auto rib = [=]( float v ) {
					const float a = turn * .5f * v;
					return V3{ 6 - 25 * cosf( a ), s * span * sinf( a ) + seat.y * v,
							   seat.z + 8 * ( 1 - v ) - fall * sinf( a ) - 1.32f * s };
				};
				loft( 10, 18, j < 2 ? wax : marrow, [=]( float a, float v ) {
					const auto d = unit( rib( v + .001f ) - rib( v - .001f ) );
					const auto n = unit( cross( d, Z ) );
					const float r = 2.29f + .75f * cosf( v * turn ) + .41f * hill( ( v - .64f ) * 9 );
					return rib( v ) + r * ( Z * cosf( a ) + n * ( .77f * sinf( a ) ) );
				} );
				const auto root = rib( 1 );
				const float drop = 3.8f + 2.3f * cosf( j * 5.4f + s );
				bonePath( root, root + X * 6 - s * Y * 3, root + X * 5 - s * Y * 6 - Z * drop,
						  root - X * 2 - s * Y * ( 7.5f + 1.16f * sinf( j + s ) ) - Z * drop, Z,
						  V3{ 2.79f, 3.08f, .138f }, .87f, dentine, 8 );
				if ( j && j < 7 ) {
					const auto a = rib( .63f );
					curve( a, a + s * Y * 4 + 5 * Z, rib( .83f ) - 5 * Z, .94f, cord, .46f, 6 );
				}
			}
		}

		const auto endChest = m.vertices.size();
		// Three fissures, each with a different cant, lid pressure and gaze.
		// The upper lid bulges and recedes twice before it meets the brow.
		// The waterline, sclera and iris share their actual boundary samples.
		for ( int j = 0; j < 3; ++j ) {
			const float z = 193.f + j * 41;
			const float shift = 2.89f * sinf( z * .069f );
			const float cant = j == 1 ? -.154f : .086f;
			const float radius = 6.37f + .68f * j;
			const float height = 8.4f + 1.53f * j;
			const float centre = j == 1 ? -1.85f : 1.41f;
			const float depth = j == 2 ? 43.f : 39.f;
			const auto lens = [=]( float y, float h ) {
				return V3{ depth - .027f * y * y - .034f * h * h, shift + y, z + h + cant * y };
			};
			const auto eyeSurface = [=]( float a, float t ) {
				const float c = cosf( a ), s = sinf( a );
				const float y = centre + radius * s, h = radius * c - 1;
				const float line = c * height * ( .67f + .33f * c * c + .122f * s ) - s * .83f;
				return lens( y + ( 17.71f * s - y ) * t, h + ( line - h ) * t );
			};
			const auto lid = [=]( float a, float t ) {
				const auto edge = eyeSurface( a, 1 );
				const float c = cosf( a ), s = sinf( a );
				const float lift = 3.38f * sinf( t * 6.66f ) + 1.11f * sinf( t * 14.5f ) +
								   1.08f * hill( ( t - .72f ) / .061f ) + 2 * c * sinf( .5f * turn * t );
				const float fold = .58f * sinf( 11 * a + t * 4 ) + .39f * cosf( 5 * a - t * 9 );
				return edge + V3{ lift + t * fold + ( 1.8f - edge.x ) * t * t * t * t,
								  s * t * ( 3.27f + 2.89f * c * c ), 9.27f * c * t };
			};
			const auto skinStart = m.vertices.size();
			surface( 52, 3, gum, [=]( float u, float v ) { return lid( u * turn, v * .116f ); } );
			surface( 52, 13, wax, [=]( float u, float v ) { return lid( u * turn, .116f + v * .884f ); } );
			for ( auto k = skinStart; k < m.vertices.size(); ++k ) {
				auto& v = m.vertices[k];
				const float dy = v.p.y - shift;
				const float h = v.p.z - z - cant * dy;
				const float squeeze = sat( ( v.p.x - 16 ) / 18 ) * hill( dy / 13 ) *
									  hill( ( std::abs( h ) - height - 4 ) / 3.1f );
				// Leave the shared scleral boundary and lash roots still.
				const int row = int( k - skinStart ) / 53;
				v.uv.z = sat( ( row - 4 ) * .25f ) * ( h < 0 ? .78f : -.91f ) * squeeze;
				v.c.xyz *= V3{ 1, .79f, .86f } * ( .71f + .29f * sat( ( v.p.x - 9 ) / 29 ) );
			}
			const auto white = m.vertices.size();
			surface( 52, 6, sclera, [=]( float u, float v ) { return eyeSurface( u * turn, v ); } );
			for ( auto k = white; k < m.vertices.size(); ++k ) {
				auto& v = m.vertices[k];
				const float t = float( ( k - white ) / 53 ) / 6;
				const float vein = .33f * hill( sinf( v.p.z * 1.71f + 1.3f * sinf( v.p.y * .46f ) ) * 4 );
				const float stain = sat( t * t * ( .79f + vein ) );
				v.c.xyz *= V3{ 1 - .28f * stain, 1 - .81f * stain, 1 - .65f * stain };
			}
			const Finish signalLight = j == 0 ? mint : j == 1 ? lemon : flame;
			const auto colour = m.vertices.size();
			const auto iris = [=]( float a, float t ) {
				const auto q = lens( centre + 1.93f * sinf( a ), .78f * radius * cosf( a ) - 1 );
				return q + t * ( eyeSurface( a, 0 ) - q ) + .53f * X * sinf( t * turn * .5f );
			};
			surface( 52, 5, signalLight, [=]( float u, float t ) { return iris( u * turn, t ); } );
			for ( auto k = colour; k < m.vertices.size(); ++k ) {
				auto& v = m.vertices[k];
				const float a = turn * ( ( k - colour ) % 53 ) / 52;
				const float t = float( ( k - colour ) / 53 ) / 5;
				const float ray = .82f + .18f * cosf( a * 17 + t ) + .089f * sinf( a * 9 );
				const float value = ( .23f + .84f * hill( ( t - .47f ) / .34f ) ) * ray;
				v.c.xyz *= value;
				v.c.w *= value * .82f;
			}
			const auto middle = pin( lens( centre, -1 ) - .41f * X, X, socket );
			for ( int k = 0; k < 52; ++k ) {
				pin( iris( turn * k / 52, 0 ), X, socket );
				tri( middle, middle + 1 + ( k + 1 ) % 52, middle + 1 + k );
			}
			stud( iris( -.91f, .46f ) + X * .29f, 1.01f, pearl );
			stud( iris( -.55f, .6f ) + X * .29f, .44f, pearl );
			const auto tear = lid( turn * ( j == 1 ? .75f : .25f ), 0 );
			ball( tear, V3{ 2.21f, 2.54f, 1.71f }, gum, 12, 6 );
			for ( float s : { -1.f, 1.f } ) {
				const auto brow = lid( s * .061f, .48f );
				const auto outer = lid( s * 1.54f, .43f );
				bonePath( brow, brow + V3{ 2, 11 * s, 9 }, outer + V3{ 1, 12 * s, 13 }, outer, X,
						  V3{ 2.07f, 5.97f, 2.3f }, 1.03f, marrow, 13 );
				// The cheek runs behind the raised edge of the next orbit.
				bonePath( outer, outer + V3{ -2, 14 * s, -4 }, V3{ 14, s * 29, z - 18 },
						  V3{ 7, s * 16, z - 22 }, X, V3{ 3.17f, 4.98f, 4.42f }, .7f, wax );
				for ( int k = 0; k < 6; ++k ) {
					const float a = s * ( .4f + k * .182f );
					const auto root = lid( a, .113f );
					const float rise = 1.31f + 2.2f * cosf( float( k ) + j );
					curve( root, root + V3{ 3, 1.7f * s, -.44f }, root + V3{ 4.44f, 3.62f * s, rise }, .34f,
						   hoof, .067f, 4 );
				}
			}
		}

		// A split, serrated hood behind the top eye and two tattered rows
		// of squamous growths. Break the outer silhouette in uneven groups.
		for ( float s : { -1.f, 1.f } ) {
			bonePath( V3{ 3, s * 15, 282 }, V3{ 11, s * 28, 307 }, V3{ -12, s * 21, 321 },
					  V3{ -34, s * 8, 326 + s * 5 }, Y, V3{ 9.01f, 8.42f, .47f }, .81f, marrow, 19 );
			bonePath( V3{ 36, s * 3, 292 }, V3{ 48, 11 * s, 308 }, V3{ 13, 39 * s, 304 }, V3{ -8, 14 * s, 288 },
					  X, V3{ 3.13f, 9.48f, 5.83f }, .78f, shale, 18 );
			for ( int k = 0; k < 14; ++k ) {
				const float t = .37f + k * .039f;
				const float a = s * ( 1.89f + .3f * sinf( k * 3.22f ) );
				const auto root = skull( a, t );
				const float h = 16 + 8 * sinf( k * 1.87f + s );
				bonePath( root, root + V3{ -8, s * 7, 1 }, root + V3{ -15, s * 14, h * .35f },
						  root + V3{ -19, s * ( 10 + 5 * cosf( k + s ) ), h }, Z, V3{ 5.18f, 5.61f, .17f },
						  .48f, k % 3 ? shale : hoof, 7 );
			}
		}

		for ( float s : { -1.f, 1.f } ) {
			const float h = s < 0 ? 217 : 275, angle = s < 0 ? .38f : .68f;
			const V3 axle{ 2, 0, h };
			const V3 reach = s * ( Y * cosf( angle ) + Z * sinf( angle ) );
			const V3 up = Z * cosf( angle ) - Y * sinf( angle );
			const auto at = [=]( float d, float z, float x = 0 ) { return axle + reach * d + up * z + X * x; };
			part = 0;
			rod( axle - X * 31, axle + X * 5, 8.91f, iron, 22 );
			ring( axle - X * 29, X, 8.3f, 2.16f, copper, 22 );
			part = s < 0 ? 1 : 2;
			// The two fans have different pressure and camber. A knuckle
			// may carry a whole scallop, but its web yields between the rays.
			struct Ray {
				float root, tip, top, low;
			};
			const Ray rays[] = { { 6, 9, 7, -8 },
								 { 34, 45, 16, -32 },
								 { 52, 78, 9, -48 + s * 5 },
								 { 74, 103, 6, -36 },
								 { 119, 119, 9, -9 } };
			const auto web = [&]( int bay, float u, float t, float face ) {
				const auto left = rays[bay], right = rays[bay + 1];
				const float q = 1 - u, r = 1 - t;
				const float d = q * ( r * left.root + t * left.tip ) + u * ( r * right.root + t * right.tip );
				const float belly = sinf( .5f * turn * u );
				const float arc = sinf( .5f * turn * t );
				const float top = q * left.top + u * right.top + 2.53f * belly;
				const float low = q * left.low + u * right.low + ( bay == 1 ? 14.f : 9.f ) * belly;
				const float ripple = .72f * sinf( 5 * u * turn + 2 * t ) + .41f * sinf( 3 * t * turn + 9 * u );
				const float depth = belly * ( ( 3.9f + s ) * arc + ripple * t ) - 3.24f * arc + .78f * face;
				return at( d, r * top + t * low, depth );
			};
			for ( int bay = 0; bay < 4; ++bay ) {
				for ( float side : { -1.f, 1.f } ) {
					const auto membrane = m.vertices.size();
					surface( 20, 17, sail,
							 [&]( float u, float v ) { return web( bay, side == s ? 1 - u : u, v, side ); } );
					for ( auto k = membrane; k < m.vertices.size(); ++k ) {
						auto& v = m.vertices[k];
						const float u = float( ( k - membrane ) % 21 ) / 20;
						const float t = float( ( k - membrane ) / 21 ) / 17;
						const float tension = sinf( u * turn * .5f ) * sinf( t * turn * .5f );
						const float stain = .19f * sinf( 137 * u + 31 * t ) * tension;
						v.c.xyz *= V3{ .56f + .64f * tension, .37f + .87f * tension, .66f + .49f * tension } *
								   ( 1 + stain );
						if ( u > 0 && u < 1 && t > 0 && t < 1 )
							v.uv.z = ( bay % 2 ? -.71f : .96f ) * tension;
					}
				}
				surface( 20, 1, wine, [&]( float u, float v ) { return web( bay, u, 1, s * ( 2 * v - 1 ) ); } );
				// The long leading edge has compressed knuckles at its joints.
				loft( 16, 16, bay == 1 ? dentine : livid, [&]( float a, float t ) {
					const auto d = unit( web( bay, t + .001f, 0, 0 ) - web( bay, t - .001f, 0, 0 ) );
					const float r =
						( 4.36f + s * .49f + 1.7f * cosf( t * turn ) ) * ( 1 + .066f * sinf( 5 * a ) );
					return web( bay, t, 0, 0 ) + r * ( X * cosf( a ) + cross( d, X ) * sinf( a ) * 1.31f );
				} );
				// Branching veins sit on the same membrane. Retain their
				// continuous displacement across the vascular fork.
				for ( int twig = 0; twig < 3; ++twig ) {
					const auto capillary = m.vertices.size();
					const auto path = [&]( float t ) {
						const float v = twig ? .42f + t * .42f : .1f + t * .8f;
						const float u =
							.29f + .157f * sinf( 3.6f * v ) + ( twig ? t * ( twig == 1 ? .37f : -.24f ) : 0 );
						return V3{ u, v, 0 };
					};
					loft( 6, 11, twig ? gum : wine, [&]( float a, float t ) {
						const auto q = path( t );
						const auto d =
							unit( web( bay, q.x, q.y + .001f, 1 ) - web( bay, q.x, q.y - .001f, 1 ) );
						const float r = ( twig ? .23f : .49f ) * ( 1 - .81f * t );
						return web( bay, q.x, q.y, 1 ) +
							   r * ( X * cosf( a ) + unit( cross( d, X ) ) * sinf( a ) );
					} );
					for ( auto k = capillary; k < m.vertices.size(); ++k ) {
						// After the twelve rings come the base and tip centres.
						const int i = int( k - capillary );
						const auto q = path( ( i < 72 ? i / 6 : i == 72 ? 0 : 11 ) / 11.f );
						m.vertices[k].uv.z =
							( bay % 2 ? -.71f : .96f ) * sinf( q.x * turn * .5f ) * sinf( q.y * turn * .5f );
					}
				}
			}
			for ( int k = 0; k <= 4; ++k ) {
				const auto finger = [&]( float t ) { return web( std::min( k, 3 ), k == 4 ? 1 : 0, t, 0 ); };
				loft( 12, 15, k == 2 || k == 4 ? marrow : wax, [&]( float a, float t ) {
					const auto d = unit( finger( t + .001f ) - finger( t - .001f ) );
					const auto n = unit( cross( d, X ) );
					const float r = 1.45f + 2.9f * ( 1 - t ) * ( 1 - t ) + .93f * hill( ( t - .66f ) * 12 ) +
									.44f * hill( ( t - .91f ) * 20 );
					return finger( t ) + r * ( n * cosf( a ) + cross( d, n ) * sinf( a ) );
				} );
				if ( k > 0 && k < 4 ) {
					const auto nail = finger( 1 );
					bonePath( nail + up, nail - up * 5 + reach * 4, nail - up * 13 + X * 4,
							  nail - up * 12 + X * 10 - reach * 6, reach, V3{ 1.98f, 3.31f, .16f }, .68f,
							  hoof );
				}
			}
			const auto thumb = web( 1, 0, 0, 0 );
			bonePath( thumb, thumb + up * 13, thumb + up * 16 - 11 * reach, thumb + up * 20 - reach * 3, X,
					  V3{ 5.76f, 3.64f, .24f }, 1.24f, marrow, 14 );
			bonePath( at( 0, 0 ), at( 12, 21, -6 ), at( 31, 22, -5 ), thumb, X, V3{ 8.3f, 5.21f, 4.16f }, .93f,
					  wax, 15 );

			// Keep the tendon and the copper stay on their own carriage,
			// including the return to the axle. The paired sockets at the
			// terminal cast the square stop against the last knuckle.
			curve( at( 118, -10 ), at( 63, -89, -36 ), axle, 1.52f, copper, 2.73f, 21 );
			curve( at( 115, -9 ), at( 78, -81, -25 ), axle, 2.76f, cord, 3.27f, 22 );
			const auto ferrule = [&]( float d, float dx, float dz, float next, float nx, float nz, Finish f ) {
				for ( float b : { -1.f, 1.f } ) {
					const auto a = s * b;
					face( at( d, -a * dz, b * dx ), at( next, -a * nz, b * nx ), at( next, a * nz, b * nx ),
						  at( d, a * dz, b * dx ), f );
					face( at( d, b * dz, -a * dx ), at( d, b * dz, a * dx ), at( next, b * nz, a * nx ),
						  at( next, b * nz, -a * nx ), f );
				}
			};
			ferrule( 114, 2, 7, 118, 6, 12, lacquer );
			ferrule( 118, 6, 12, 120, 6, 12, brass );
			ferrule( 120, 6, 12, 124, 5, 11, dentine );
			face( at( 124, -11, -5 * s ), at( 124, 11, -5 * s ), at( 124, 11, 5 * s ), at( 124, -11, 5 * s ),
				  lacquer );
			face( at( 114, -7, 2 * s ), at( 114, 7, 2 * s ), at( 114, 7, -2 * s ), at( 114, -7, -2 * s ),
				  lacquer );
		}
		part = 0;

		// Pool colour at the edges of the nail beds and between the ribs.
		// Keep the exposed teeth, hard rims and moving hinge seats pinned.
		for ( auto k = first; k < m.vertices.size(); ++k ) {
			auto& v = m.vertices[k];
			const V3 q = v.p.xyz;
			const float fleck = sinf( q.z * .37f + .46f * q.y ) * sinf( q.y * .71f + .51f * q.x );
			const float patch = sinf( .169f * q.z + .25f * sinf( q.x ) + .143f * q.x ) * cosf( .13f * q.y );
			const float stain = sat( .38f + .28f * patch + .23f * fleck );
			if ( v.p.w == 32 ) {
				v.c.xyz *= V3{ 1 - .18f * stain, 1 - .32f * stain, 1 - .39f * stain };
			} else if ( v.p.w == 39 || v.p.w == 40 ) {
				const float bruise = sat( stain + .48f * hill( ( q.z - 12 ) * .15f ) );
				v.c.xyz *= V3{ 1.06f - .42f * bruise, 1.08f - .57f * bruise, 1 - .26f * bruise };
				v.n.w = std::clamp( v.n.w + .061f * fleck - .055f * patch, .15f, .62f );
				if ( k < endChest && q.z > 109 && q.z < 171 ) {
					const float centre = hill( ( q.z - 141 ) / 15 );
					const float throat = hill( q.y / 6.1f ) * sat( ( q.x - 19 ) / 6 );
					const float flank = hill( ( std::abs( q.y ) - 25 ) / 6.3f );
					v.uv.z = centre * ( .91f * throat - .69f * flank );
				}
			}
		}
	}

	// The municipality
	void census() {
		// Only the registrar can see. Every other face is an impression
		// made from the wrong side of the vellum.
		const auto first = m.vertices.size();
		constexpr Finish parchment{ { .63f, .415f, .284f }, 39, .47f };
		constexpr Finish livid{ { .338f, .156f, .137f }, 39, .42f };
		constexpr Finish muscle{ { .244f, .048f, .057f }, 39, .38f, 0, TissueSite::Muscle };
		constexpr Finish lining{ { .385f, .062f, .053f }, 40, .21f };
		constexpr Finish stain{ { .069f, .012f, .023f }, 40, .24f };
		constexpr Finish ivory{ { .717f, .556f, .368f }, 32, .49f };
		constexpr Finish binding{ { .044f, .097f, .082f }, 35, .46f };
		constexpr Finish ink{ { .016f, .013f, .019f }, 35, .31f };
		const auto sq = []( float a ) { return a * a; };
		const auto peak = [=]( float a ) { return expf( -sq( a ) ); };
		const auto sat = []( float a ) { return std::clamp( a, 0.f, 1.f ); };

		// Flatten a bone along its arc. Carry a fixed reference direction
		// along each short non-looping path. Seal both exposed ends.
		struct Section {
			V3 centre;
			float wide, deep;
		};
		const auto sweep = [&]( int sides, int steps, Finish f, V3 reference, auto path ) {
			auto base = uint32_t( m.vertices.size() );
			surface( sides, steps, f, [&]( float u, float t ) {
				const auto q = path( t );
				auto axis = unit( path( t + .003f ).centre - path( t - .003f ).centre );
				auto b = unit( cross( axis, reference ) ), a = cross( b, axis );
				const float w = turn * u;
				return q.centre + ( q.wide * cosf( w ) * a + q.deep * sinf( w ) * b ) *
									  ( 1 + .057f * sinf( 3 * w + 4 * t ) + .025f * cosf( 5 * w - 6 * t ) );
			} );
			for ( int end : { 0, 1 } ) {
				const auto q = path( float( end ) );
				const auto n = unit( q.centre - path( end ? .997f : .003f ).centre );
				auto hub = pin( q.centre, n, f ), rim = base + end * steps * ( sides + 1 );
				for ( int i = 0; i < sides; ++i )
					tri( hub, rim + i + 1 - end, rim + i + end );
			}
		};

		// The lower spine bends forward under the weight of the book.
		// The trough at the sternum opens into the knotted binding above.
		part = 0;
		const auto trunk = [=]( float a, float t ) {
			const float ribs = peak( ( t - .315f ) / .193f );
			const float pelvis = peak( ( t - .129f ) / .109f );
			const float sternum = peak( 5.1f * sinf( a ) );
			const float ridges = cosf( 15 * turn * t + 2.8f * cosf( a ) );
			const float r = 5.8f + 15 * ribs + 10 * pelvis + .72f * ridges - 2.9f * sternum * ribs +
							.86f * cosf( 8 * a + 4 * t );
			return V3{ -10 + 13 * ribs + r * cosf( a ) + 1.6f * sinf( 6 * t ),
					   ( r + 6 * pelvis + 1.5f * ribs ) * sinf( a ) + 2 * sinf( 5 * t ) * ribs, 38 + 149 * t };
		};
		auto low = m.vertices.size();
		surface( 40, 64, muscle, [=]( float u, float t ) { return trunk( turn * u, t ); } );
		for ( auto k = low; k < m.vertices.size(); ++k ) {
			auto& v = m.vertices[k];
			const auto q = v.p.xyz;
			v.uv.z = peak( ( q.z - 76 ) / 13 ) *
					 ( .89f * peak( q.y / 8 ) - .69f * peak( ( std::abs( q.y ) - 14 ) / 5 ) ) *
					 sat( ( q.x - 5 ) / 8 );
		}
		for ( int end : { 0, 1 } ) {
			auto hub = pin( V3{ -10, 0, 38.f + 149 * end }, end ? Z : -Z, muscle );
			auto rim = uint32_t( low + end * 64 * 41 );
			for ( int i = 0; i < 40; ++i )
				tri( hub, rim + i + 1 - end, rim + i + end );
		}
		for ( int j = 0; j < 14; ++j ) {
			const float t = .072f + .066f * j;
			const auto seat = trunk( .5f * turn, t );
			sweep( 12, 6, j < 6 ? ivory : binding, X, [=]( float v ) {
				const float flare = sq( 2 * v - 1 );
				return Section{ seat + V3{ 1.1f - 2 * flare, 0, 9 * v - 4.5f }, 4 + flare, 6 + 2 * flare };
			} );
			sweep( 7, 5, ivory, Y, [=]( float v ) {
				return Section{ seat - V3{ 11 * v, 1.1f * v, 6 * v * v }, 3.9f - 3.3f * v, 3.3f - 2.7f * v };
			} );
		}

		for ( float s : { -1.f, 1.f } ) {
			for ( int j = 0; j < 7; ++j ) {
				const float rise = .165f + .039f * j;
				sweep( 10, 20, ivory, Z, [=]( float v ) {
					const float a = 3.07f - v * ( 2.94f - 1.33f * peak( j / 1.44f ) );
					const float t = rise + .036f * ( 1 - v ) - .032f * sinf( v * turn * .5f );
					const float ridge = peak( ( v - .75f ) / .23f );
					const auto seat = trunk( a * s, t );
					const auto edge = V3{ cosf( a ), s * sinf( a ), 0 };
					return Section{ seat + edge * ( 2.5f * sinf( v * turn * .5f ) + .4f ), 2.28f - .9f * ridge,
									2.07f - .63f * ridge };
				} );
			}
			for ( int j = 0; j < 5; ++j ) {
				const auto foot = trunk( s * ( .66f + .13f * j ), .159f + j * .024f );
				const auto neck = trunk( s * ( .26f + .19f * j ), .43f + .017f * j );
				curve( foot, V3{ 34.f - j * 2, s * ( 11 + 4.f * j ), 77 }, neck, 1.9f, j % 2 ? lining : livid,
					   .75f, 13 );
			}
		}

		// Two bent forelimbs and a shorter rear prop. Each knuckle has
		// a pad, a long return tendon and a split, curled nail.
		for ( int leg = -1; leg <= 1; ++leg ) {
			const V3 out{ leg ? .53f : -1.f, .848f * leg, 0 }, side = cross( Z, out );
			const float reach = leg ? 58.f : 43.f;
			const auto limb = [=]( float a, float t ) {
				const float knee = peak( ( t - .61f ) / .118f );
				const float calf = peak( ( t - .39f ) / .157f );
				const float bulge = peak( ( t - .87f ) / .13f );
				const float width = 4 + 3.1f * knee + 2.4f * calf + 6.8f * bulge + 4.7f * peak( t / .16f );
				const float r = width * ( 1 + .074f * cosf( 4 * a + 2 * t ) + .068f * sinf( 3 * a - t ) ) +
								2.83f * knee * peak( 3.3f * sinf( a ) );
				const float bow = reach - ( reach - 14 ) * t * t + 10 * knee - 6 * calf;
				return out * ( bow + r * cosf( a ) ) + side * ( .86f * r * sinf( a ) + 7 * sinf( 4 * t ) ) +
					   Z * ( 4 + ( 65.f + 4 * leg ) * t );
			};
			surface( 22, 27, livid, [=]( float u, float t ) { return limb( turn * u, t ); } );
			for ( float a : { -.72f, -.22f, .44f, 2.86f } )
				sweep( 7, 17, std::abs( a ) > 1 ? muscle : ivory, side, [=]( float t ) {
					const float h = .58f + .41f * t;
					return Section{ limb( a + .5f * t, h ), 1 + 1.33f * sinf( t * 3.14f ), 1.15f };
				} );
			const auto foot = out * reach;
			ball( foot + 4.3f * Z, V3{ 10, 10, 4.3f }, binding, 14, 7 );
			for ( int d = -1; d <= 1; ++d ) {
				const auto tip = foot + out * ( 17.f - 3.f * std::abs( d ) ) + side * ( 8.f * d );
				curve( limb( d * .41f, .581f ), foot - 4 * out + 26 * Z + 7.f * d * side,
					   foot + out * 6 + side * ( 5.f * d ) + 5 * Z, 1.86f, ivory, .94f, 12 );
				sweep( 10, 12, parchment, side, [=]( float v ) {
					const float joint = peak( ( v - .66f ) / .16f );
					return Section{ foot + 3.8f * d * side * ( 1 - v ) + ( tip - foot ) * v +
										Z * ( 5.7f - 2.34f * v + 3.73f * sinf( v * 3.14f ) ),
									3.78f - 1.85f * v + joint, 3.7f - 1.74f * v + .68f * joint };
				} );
				sweep( 8, 7, ink, side, [=]( float v ) {
					return Section{ tip + out * ( 8 * v - 3.45f ) + Z * ( 5.47f - 4.91f * v * v ),
									2.41f - 2.2f * v, 1.18f - .96f * v };
				} );
			}
		}

		// The raised profile and pigment use the same oblique local
		// coordinates as the closed lids and the returns of the lips.
		for ( float s : { -1.f, 1.f } ) {
			part = s < 0 ? 1 : 2;
			const float h = .504f + s * .052f;
			const float lean = .228f * s - .074f;
			const float gape = s < 0 ? 7.35f : 3.46f;
			const auto eyeLine = [=]( float y ) {
				return 7 + .19f * ( std::abs( y ) - 7.5f ) + .26f * y * s * .23f;
			};
			const auto lipLine = [=]( float y ) { return -11.6f + .055f * y * y + .153f * y * s; };
			struct Impression {
				float height, shadow, weight;
			};
			const auto faceRelief = [=]( float y, float z ) {
				const float d = std::abs( y );
				const float arch = peak( ( d - 8.4f ) / 6.4f ), mouth = peak( y / 6.1f );
				const float corner = eyeLine( y );
				const float socket = peak( ( z - corner ) / 3.45f ) * arch;
				const float cheek = peak( ( d - 11.1f ) / 5.1f ) * peak( ( z - 1.2f ) / 5.7f );
				const float lips = peak( ( z - lipLine( y ) ) / gape ) * mouth;
				const float bridge = peak( ( y - s * .93f ) / 2.96f ) * peak( ( z - 2.f ) / 9 );
				const float nose = peak( ( y - s * .93f ) / 4.8f ) * peak( ( z + 2 ) / 2.73f );
				const float nostril = peak( ( d - 2.85f ) / 1.03f ) * peak( ( z + 4.27f ) / 1.31f );
				const float furrow = peak( ( d + .31f * z - 4.01f ) / 1.04f ) * peak( ( z + 8 ) / 6 );
				const float chin = peak( y / 7.65f ) * peak( ( z + 21 ) / 4.34f );
				const float dome = expf( -sq( y / 16 ) - sq( ( z - 3 ) / 24 ) );
				float level = 13 * dome + 4.1f * cheek + 5.9f * chin + 6.7f * bridge + 6.1f * nose -
							  4.5f * nostril - 2.6f * furrow - 6.5f * socket - 9.6f * lips;
				level += 4.2f * arch * peak( ( z - corner - 4.4f ) / 2.5f ) +
						 1.07f * arch * peak( ( z - corner + 2.15f ) / 1.23f );
				level +=
					1.38f * sinf( 1.32f * d - .63f * z ) * peak( ( z + 15 ) / 12 ) * peak( ( d - 11 ) / 6 );
				return Impression{ level, sat( .88f * socket + .9f * lips + .52f * furrow + nostril ),
								   .9f * dome - .98f * lips - 1.37f * socket - .27f * furrow };
			};
			// Each leaf springs from the exact vertical axle. Delaminate
			// the two darker skins as the outer edge turns back on itself.
			const auto leaf = [=]( float t, float v, float layer ) {
				const float z = 91 * ( v - h ), y = 71 * ( t - .666f ) + lean * z;
				const float curl = sinf( turn * ( .5f * t - .071f * v ) ) + sinf( turn * .071f * v );
				const float fold = sinf( 27 * t + 3.1f * v + s ) + .55f * sinf( 47 * t - 4.3f * v );
				const float torn = 8 * peak( ( t - .82f ) / .064f ) - 6.6f * peak( ( t - .719f ) / .037f ) +
								   4 * sinf( t * 22 + s * .81f ) + 2.73f * sinf( t * 69 - s * .88f );
				const float corner = sq( sq( v ) ) * t;
				const float x = -10 + 15.1f * curl + 9.2f * t - 13.7f * t * sq( t ) +
								t * ( 2.2f * fold + 5.2f * sinf( 5 * v + s ) ) - layer * ( 1.45f + 5.2f * t );
				const float drift =
					t * ( 67 + 6.8f * v + 1.9f * sq( 4 * v * ( 1 - v ) ) * sinf( 11 * v + s ) + layer * 4.1f );
				const float hem = t * ( 9 * t + 2.45f * fold + 12 * t * v + 2.3f * layer * sinf( 9 * t ) ) +
								  torn * ( corner + t * sq( sq( 1 - v ) ) * .46f ) + layer * corner * 2.26f;
				const float relief = layer == 0 ? faceRelief( y, z ).height : 0.f;
				return V3{ x + relief, s * ( 3 + drift ), 94 + 91 * v + hem };
			};
			const auto imprint = [=]( float y, float z, float depth ) {
				return leaf( .666f + ( y - lean * z ) / 71, h + z / 91, 0 ) + depth * X;
			};
			const auto sheet = m.vertices.size();
			constexpr int across = 78, rows = 84, backingRows = 14;
			surface( across, rows, parchment,
					 [=]( float u, float v ) { return leaf( s > 0 ? u : 1 - u, v, 0 ); } );
			for ( auto k = sheet; k < m.vertices.size(); ++k ) {
				auto& vertex = m.vertices[k];
				const float u = float( ( k - sheet ) % ( across + 1 ) ) / across;
				const float v = float( ( k - sheet ) / ( across + 1 ) ) / rows;
				const float t = s > 0 ? u : 1 - u;
				const float z = ( v - h ) * 91, y = ( t - .666f ) * 71 + lean * z;
				const auto q = faceRelief( y, z );
				const float strain = sat( 8 * t ) * sat( 14 * ( 1 - t ) ) * sat( 11 * std::min( v, 1 - v ) );
				const float scar =
					sat( .54f + .39f * sinf( 33 * t + 6 * v + s ) - .32f * cosf( 44 * v + 12 * t ) );
				const float margin = 1 - strain;
				const float bruise = sat( .78f * q.shadow + .21f * scar + .39f * margin );
				vertex.c.xyz *= V3{ 1.05f - .77f * bruise, 1.06f - .99f * bruise, 1.06f - .82f * bruise };
				// Keep the stitched lids, lip rims and thread ends anchored.
				const float orbit = sat( ( std::abs( z - eyeLine( y ) ) - 3.2f ) / 2.4f );
				const float mouth = sat( ( std::abs( z - lipLine( y ) ) - 1.39f * gape ) / 2.4f );
				const float freeSkin = std::max( orbit * mouth, sat( ( std::abs( y ) - 14 ) / 4 ) );
				vertex.uv.z = std::clamp( q.weight - .48f * scar * peak( ( t - .38f ) / .15f ), -1.f, 1.f ) *
							  strain * freeSkin;
			}
			for ( int layer = 1; layer <= 2; ++layer ) {
				surface( across, backingRows, layer == 1 ? muscle : binding, [=]( float u, float v ) {
					const float dir = layer == 1 ? s : -s;
					return leaf( dir > 0 ? u : 1 - u, v, float( layer ) );
				} );
				// Return the fore-edge to the next leaf. Follow its sampled
				// segments so the thinner backing cannot pull a gap open.
				const auto edge = [&]( int which, float v ) {
					if ( !which )
						return leaf( 1, v, 0 );
					const int j = std::clamp( int( v * backingRows ), 0, backingRows - 1 );
					const auto a = leaf( 1, float( j ) / backingRows, float( which ) );
					const auto b = leaf( 1, float( j + 1 ) / backingRows, float( which ) );
					return a + ( b - a ) * ( v * backingRows - j );
				};
				surface( rows, 2, layer == 1 ? livid : binding, [&]( float u, float t ) {
					const float v = s > 0 ? 1 - u : u;
					const auto a = edge( layer - 1, v ), b = edge( layer, v );
					return a + ( b - a ) * t + .53f * Y * s * sinf( .5f * turn * t );
				} );
				for ( float v : { 0.f, 1.f } ) {
					const float sign = v ? 1.f : -1.f;
					surface( across, 2, layer == 1 ? livid : binding, [=]( float u, float b ) {
						const float t = s * sign > 0 ? u : 1 - u;
						const auto a = leaf( t, v, float( layer - 1 ) ), c = leaf( t, v, float( layer ) );
						return a + ( c - a ) * b + Z * ( sign * .71f * sinf( .5f * turn * b ) );
					} );
				}
			}
			for ( float v : { 0.f, 1.f } )
				sweep( 6, 48, ivory, Z, [=]( float t ) {
					const float width = 1.52f - 1.36f * t;
					return Section{ leaf( t, v, 0 ), width, width };
				} );
			sweep( 7, 35, lining, Y,
				   [=]( float v ) { return Section{ leaf( 1, v, 0 ), 1.07f + .62f * sinf( 21 * v ), .96f }; } );

			// Creases below the pale blind lids. Three lengths of dark
			// thread cross each closure. The holes sink inside the skin.
			for ( float eyeSide : { -1.f, 1.f } ) {
				const auto shut = [=]( float t, float z, float front ) {
					const float y = eyeSide * ( 7.95f + 5.1f * t );
					return imprint( y, eyeLine( y ) - 1.17f + 1.38f * t * t + z, front );
				};
				for ( float sign : { -1.f, 1.f } )
					surface( 16, 5, sign > 0 ? livid : muscle, [=]( float u, float b ) {
						const float t = ( 2 * u - 1 ) * s * sign * eyeSide;
						const float pad = .16f + 1 - t * t;
						return shut( t, sign * b * pad * ( sign > 0 ? 1.39f : .81f ),
									 pad * ( .84f + .82f * sinf( b * turn * .5f ) - b * b ) );
					} );
				for ( int j = -1; j <= 1; ++j ) {
					const float a = j * .51f;
					sweep( 5, 7, ink, Y, [=]( float v ) {
						return Section{ shut( a + .1f * ( 2 * v - 1 ), 4.7f * v - 2,
											  2.76f * sinf( turn * .5f * v ) - .37f ),
										.235f, .22f };
					} );
				}
			}
			// The whole lip turns into the depression. Let the darker
			// centre meet the face surface so no hole opens on compression.
			const auto seam = [=]( float a, float scale, float depth ) {
				const float y = 6.1f * cosf( a ) * scale;
				return imprint( y, lipLine( y ) + gape * sinf( a ) * scale, depth );
			};
			surface( 36, 6, stain,
					 [=]( float u, float v ) { return seam( turn * u * s, .946f - .92f * v, .71f ); } );
			surface( 40, 9, lining, [=]( float u, float b ) {
				const float a = turn * u * s;
				return seam( a, 1.33f - .54f * b,
							 -.52f + 1.46f * b + 1.07f * sinf( b * turn * .5f ) + .26f * cosf( a * 7 ) );
			} );
			for ( int j = -1; j <= 1; ++j ) {
				const float y = 2.35f * j, depth = gape * sqrtf( 1 - sq( y / 6.1f ) );
				const auto lip = imprint( y, lipLine( y ) + depth, 1.06f );
				const auto chin = imprint( y + .69f, lipLine( y ) - depth, .76f );
				curve( lip, ( lip + chin ) * .5f + Y * ( .51f * j ), chin, .28f, livid, .13f, 6 );
			}

			// The binding cords emerge from inside the flesh, bend past
			// the hinge into the lower margin and fray where the skin tears.
			for ( int j = 0; j < 5; ++j ) {
				const float h0 = .18f * j + .122f;
				sweep( 6, 14, j % 2 ? brass : muscle, Z, [=]( float t ) {
					const auto loc = leaf( .025f + .391f * t, h0 + .074f * sinf( t * 5 + s ), 0 );
					return Section{ loc + X * ( 1.15f - 1.63f * t * t ), 1.68f - 1.35f * t, 1.24f - .99f * t };
				} );
			}
			for ( int j = 0; j < 7; ++j ) {
				const float t = .387f + .092f * j;
				const auto root = leaf( t, 0, 0 );
				const float hang = 9 + 7 * sinf( 4.7f * j + s ) + 8 * t;
				for ( int thread = 0; thread < 3; ++thread ) {
					const float length = hang * ( 1 - .21f * thread );
					curve( root, root + V3{ 7, -4 * s, -length * .39f },
						   root + V3{ 3.3f * thread, ( 3 * thread - 1 ) * s, -length }, thread ? .52f : 1.1f,
						   thread ? muscle : lining, .113f, 6 );
				}
			}
		}

		// A single orbit replaces the registrar's face. Work in the
		// rolling frame, from the swivel over the brow to the pupil.
		part = 3;
		const V3 centre{ 18, 0, 144 };
		const auto opening = [=]( float a ) {
			const float y = cosf( a ), z = sinf( a );
			return centre + V3{ 21 - 8 * y * y + .85f * z, 21.3f * y * ( 1 + .085f * z ),
								13.44f * z * ( 1 - .42f * y * y ) + 1.44f * y + .94f * z * z };
		};
		const auto skull = [=]( float a ) {
			const float y = cosf( a ), z = sinf( a );
			const float crest = 3.41f * cosf( 7 * a ) + 1.14f * sinf( 17 * a );
			const float jaw = peak( ( z + .86f ) / .18f );
			return centre + V3{ 2.9f - 3.1f * y + 1.41f * crest + 4.2f * jaw,
								( 30 + .7f * crest + 2.7f * z - 4 * jaw ) * y,
								( 38 + 2.84f * z + crest ) * z + 1.38f * y };
		};
		const auto brow = [=]( float a, float t ) {
			const float y = cosf( a ), z = sinf( a );
			const auto orbital = opening( a );
			const auto q = skull( a ) * ( 1 - t ) + orbital * t;
			const float bridge = peak( ( z + 1 ) / .04f );
			const float ridge = peak( ( t - .61f ) / .24f );
			const float crest = peak( ( t - .76f ) / .14f );
			const float flute = cosf( 13 * a + sinf( 4 * a ) + 3 * t ) + .69f * sinf( 19 * a - 6 * t );
			const float rim = peak( ( t - .944f ) / .059f );
			const float front = .67f * flute + ( 12 + 3 * z + 6 * bridge ) * ridge + 1.12f * crest;
			return q +
				   X * ( front * sat( 9 * t ) * sat( 18 * ( 1 - t ) ) + 1.7f * rim * sat( 26 * ( 1 - t ) ) ) +
				   V3{ 0, y * ridge * 1.3f, -z * crest * ( 1.31f + 1.2f * z ) };
		};
		constexpr int arc = 80;
		surface( arc, 8, binding, [=]( float u, float v ) {
			const float a = u * turn;
			return ( 1 - v ) * ( V3{ -10, 0, 144 } + 6.f * ( Y * cosf( a ) + Z * sinf( a ) ) ) +
				   v * skull( a ) - X * ( 1.8f * sinf( .5f * turn * v ) );
		} );
		const auto socket = m.vertices.size();
		surface( arc, 21, parchment, [=]( float u, float t ) { return brow( turn * u, t ); } );
		for ( auto k = socket; k < m.vertices.size(); ++k ) {
			auto& v = m.vertices[k];
			const float a = turn * float( ( k - socket ) % ( arc + 1 ) ) / arc;
			const float t = float( ( k - socket ) / ( arc + 1 ) ) / 21;
			const float red = peak( ( t - .88f ) / .12f );
			v.c.xyz *= V3{ 1 - .33f * red, 1 - .79f * red, 1 - .66f * red };
			v.uv.z = .81f * sinf( a ) * sq( sinf( .5f * turn * t ) ) * sat( 5 * ( t - .47f ) );
		}
		for ( int j = -3; j <= 3; ++j ) {
			const float a = .25f * turn + j * .346f + .037f * sinf( 9 * j );
			const auto root = brow( a, .68f ), joint = skull( a );
			const auto end = joint + V3{ -7, 8 * cosf( a ) - 2.1f, 12 + 6.2f * sinf( 13 * j + 2 ) };
			sweep( 10, 11, ivory, Y * sinf( a ) - Z * cosf( a ), [=]( float t ) {
				const auto point =
					root * sq( 1 - t ) + ( joint + 21 * X ) * ( 2 * t * ( 1 - t ) ) + end * t * t;
				const float glabella = peak( ( t - .22f ) / .21f );
				return Section{ point, 4.71f - 4.48f * t + 1.44f * glabella,
								3.52f - 3.31f * t + .91f * glabella };
			} );
		}
		for ( float s : { -1.f, 1.f } ) {
			// Undercut the cheek. Two apertures turn inwards beneath
			// the eye alongside the thin exposed nasal septum.
			const float mid = .75f * turn;
			const auto pit = [=]( float a, float scale ) {
				const float w = scale * cosf( a ), d = scale * sinf( a );
				const float b = mid + .25f * s + .125f * w * ( 1 - .29f * d );
				return brow( b, .48f + .19f * d ) + X * ( 2.4f - 1.5f * scale * scale );
			};
			surface( 24, 4, stain, [=]( float u, float v ) { return pit( turn * u, 1.07f - 1.04f * v ); } );
			sweep( 6, 24, ivory, X, [=]( float v ) {
				return Section{ pit( v * turn, 1 ), .91f, 1.11f - .37f * sinf( v * turn ) };
			} );
			const float start = mid + s * 1.49f;
			const auto chin = brow( mid + s * .26f, .02f );
			sweep( 10, 15, ivory, Z, [=]( float t ) {
				const float a = start - 1.23f * t * s;
				const auto root = brow( a, .56f * ( 1 - t ) + .02f );
				const float limb = sinf( turn * .5f * t );
				return Section{ root + V3{ 5.86f * limb, 5.3f * s * limb, 3 * limb },
								2.03f + 2.46f * sq( 1 - t ), 2.31f + .9f * cosf( 7 * t ) };
			} );
			curve( chin, chin + V3{ 11, -2 * s, -11 }, chin + V3{ 17, -3 * s, -10 }, 2.91f, ivory, .19f );
		}
		sweep( 9, 10, ivory, Y, [=]( float v ) {
			return Section{ brow( .75f * turn, .81f - .67f * v ) +
								X * ( 1.71f + 4.1f * sinf( .5f * turn * v ) ),
							1.29f - .62f * v, 3.7f - 2.08f * v };
		} );

		// A continuous wet margin fits the irregular aperture. From
		// there the sclera rolls forward to a round, off-centre limbus.
		const auto limbus = [=]( float a ) {
			return centre + V3{ 23.21f, 10.67f * cosf( a ) - 1.09f, 10.67f * sinf( a ) + .57f };
		};
		const auto slit = [=]( float a ) {
			const float y = cosf( a );
			return centre + V3{ 25.05f + .38f * y * y, 2.23f * y * ( .59f + .41f * y * y ) - 1.09f,
								8.16f * sinf( a ) + .57f };
		};
		const auto sclera = [=]( float a, float t ) {
			return opening( a ) * ( 1 - t ) + limbus( a ) * t +
				   X * ( 1.56f * sinf( turn * .5f * t ) - 1.04f * ( 1 - t ) );
		};
		surface( arc, 8, Finish{ { .521f, .47f, .369f }, 40, .18f },
				 [=]( float u, float v ) { return sclera( turn * u, v ); } );
		sweep( 8, arc, lining, X, [=]( float t ) {
			const float a = turn * t;
			return Section{ opening( a ) - .41f * X, 1.38f + .31f * sinf( a ), .94f + .32f * cosf( 2 * a ) };
		} );
		for ( float s : { -1.f, 1.f } )
			for ( int j = -2; j <= 2; ++j ) {
				const float a = ( s > 0 ? 0.f : .5f * turn ) + .234f * j;
				sweep( 5, 6, muscle, Z, [=]( float v ) {
					const float b = a + .097f * sinf( 9 * v + j ) * v;
					return Section{ sclera( b, v * .79f ) + .03f * X, .18f - .15f * v, .17f - .145f * v };
				} );
			}
		const auto iris = m.vertices.size();
		surface( arc, 12, mint, [=]( float u, float v ) {
			const float a = turn * u;
			return limbus( a ) * ( 1 - v ) + slit( a ) * v +
				   X * ( .16f * sinf( 31 * a + 2 * v ) * v * ( 1 - v ) );
		} );
		for ( auto k = iris; k < m.vertices.size(); ++k ) {
			auto& q = m.vertices[k];
			const float a = turn * float( ( k - iris ) % ( arc + 1 ) ) / arc;
			const float t = float( ( k - iris ) / ( arc + 1 ) ) / 12;
			const float ray = .61f + .27f * cosf( 34 * a + sinf( 8 * a ) + t ) + .12f * cosf( 13 * a );
			const float rim = peak( ( t - .84f ) / .101f );
			const float glow = ( .28f + .72f * ray ) * sat( 7 * t ) * sat( 11 * ( 1 - t ) );
			q.c = V4{ .041f + .66f * rim, .15f + .64f * glow + .11f * rim, .116f + .49f * glow,
					  .15f + 1.16f * glow };
		}
		const auto pupil = pin( centre + V3{ 25.51f, -1.09f, .57f }, X, ink );
		for ( int i = 0; i < arc; ++i ) {
			const float a = turn * i / arc;
			pin( slit( a ), unit( X + .22f * Y * cosf( a ) + .14f * Z * sinf( a ) ), ink );
			tri( pupil, pupil + i + 1, pupil + ( i + 1 ) % arc + 1 );
		}

		part = 0;
		for ( auto k = first; k < m.vertices.size(); ++k ) {
			auto& v = m.vertices[k];
			const auto q = v.p.xyz;
			const float age = .5f + .18f * sinf( .43f * q.x + .67f * q.y ) * cosf( .39f * q.z ) +
							  .21f * sinf( .27f * q.z + .11f * q.x + sinf( .11f * q.y ) ) +
							  .105f * cosf( 1.37f * q.y + q.z );
			if ( v.p.w == 32 )
				v.c.xyz *= V3{ 1.04f - .24f * age, 1.02f - .34f * age, .96f - .39f * age };
			if ( v.p.w == 39 || v.p.w == 40 ) {
				v.c.xyz *= V3{ 1.11f - .33f * age, 1.11f - .51f * age, 1 - .22f * age };
				v.n.w += .109f * ( age - .5f );
			}
		}
	}

	void exchange() {
		// The operator's lips have been patched together. The seven voices
		// still lean out over her head, each carrying its own exposed glottis.
		const auto first = m.vertices.size();
		constexpr Finish hide{ { .382f, .223f, .178f }, 39, .51f };
		constexpr Finish scald{ { .318f, .073f, .059f }, 39, .46f };
		constexpr Finish tendon{ { .535f, .348f, .223f }, 39, .45f, 0, TissueSite::Tendon };
		constexpr Finish marrow{ { .56f, .442f, .292f }, 38, .39f, 0, TissueSite::Bone };
		constexpr Finish lining{ { .343f, .048f, .061f }, 40, .203f };
		constexpr Finish fold{ { .604f, .386f, .26f }, 40, .224f };
		constexpr Finish well{ { .046f, .007f, .018f }, 40, .257f };
		constexpr Finish tarnish{ { .205f, .095f, .036f }, 33, .41f };
		constexpr Finish gutta{ { .028f, .059f, .063f }, 35, .39f };
		const auto sq = []( float a ) { return a * a; };
		const auto peak = [=]( float a ) { return expf( -sq( a ) ); };
		const auto sat = []( float a ) { return std::clamp( a, 0.f, 1.f ); };
		const auto arch = []( float t ) { return sinf( .5f * turn * t ); };

		// The same section can flatten against a jaw, swell over a bearing
		// or narrow into a loose, twisted end. The path supplies both radii.
		struct Slice {
			V3 at;
			float width, depth;
		};
		const auto strand = [&]( int sides, int rows, Finish f, V3 across, auto path ) {
			const auto start = uint32_t( m.vertices.size() );
			surface( sides, rows, f, [&]( float u, float t ) {
				const auto q = path( t );
				const auto axis = unit( path( t + .002f ).at - path( t - .002f ).at );
				const auto b = unit( cross( axis, across ) ), a = cross( b, axis );
				const float w = u * turn;
				const float ridge = .079f * sinf( 3 * w + 6 * t ) + .045f * cosf( 5 * w - t * 9 );
				return q.at + ( a * ( q.width * cosf( w ) ) + b * ( q.depth * sinf( w ) ) ) * ( 1 + ridge );
			} );
			for ( int end : { 0, 1 } ) {
				const V3 q = path( float( end ) ).at;
				const auto cap = pin( q, unit( q - path( end ? .996f : .004f ).at ), f );
				const auto edge = start + end * ( sides + 1 ) * rows;
				for ( int i = 0; i < sides; ++i )
					tri( cap, edge + i + 1 - end, edge + i + end );
			}
		};

		part = 0;
		// One skin surface from the chin around the occiput. The jaw
		// narrows below the sockets. The cords at the nape fan into the axle.
		const auto breadth = [=]( float t ) {
			return 3 + 30 * sqrtf( .037f + arch( t ) ) + 13 * t + 9 * peak( ( t - .809f ) / .156f ) -
				   4 * peak( ( t - .46f ) / .19f ) + 12 * sq( sq( t ) );
		};
		const auto cranium = [=]( float a, float t ) {
			const float z = 28 + 103 * t, c = cosf( a ), y = breadth( t ) * sinf( a );
			const float k = std::abs( y );
			const float pit = peak( ( k - 19 ) / 10 ) * peak( ( z - 106 - .186f * ( k - 19 ) ) / 8.14f );
			const float brow = peak( ( z - 114 - .34f * k + .009f * k * k ) / 5.1f );
			const float cheek = peak( ( k - 29 ) / 9 ) * peak( ( z - 96 ) / 12 );
			const float jaw = peak( ( z - 67 ) / 25 );
			const float furrow = k - ( 19 - .009f * sq( z - 66 ) + .78f * sinf( .27f * z ) );
			const float cleft = peak( ( y - 1.3f * sinf( .17f * z ) ) / 7.9f );
			const float front = 9.3f * brow + 8.9f * cheek - 10.5f * pit +
								8 * peak( y / 6 ) * peak( ( z - 104 ) / 12 ) +
								jaw * ( 4 * peak( ( furrow - 5 ) / 5 ) - 2.85f * peak( furrow / 2.3f ) -
										6 * cleft + .62f * sinf( z * 1.09f + .22f * k ) ) +
								1.04f * cosf( z * 1.47f + k * .28f ) * peak( ( z - 124 ) / 5 );
			const float nape = 3.6f * cosf( 15 * a + 1.3f * sinf( 4 * t ) ) + 6 * peak( y / 7 ) +
							   1.65f * sinf( .55f * z - .13f * k );
			const float x =
				-6 + 4 * cosf( 4.3f * t ) +
				c * ( 9 + 19 * sqrtf( .052f + arch( t ) ) + 11 * t + 3 * peak( ( t - .15f ) / .13f ) ) +
				sat( 2 * c ) * front - sat( -2 * c ) * nape;
			return V3{ x, y, z };
		};
		const auto faceAt = [=]( float y, float z ) {
			const float t = ( z - 28 ) / 103;
			return cranium( asinf( std::clamp( y / breadth( t ), -.998f, .998f ) ), t );
		};
		const auto vault = uint32_t( m.vertices.size() );
		surface( 108, 68, hide, [=]( float u, float t ) { return cranium( turn * u, t ); } );
		for ( auto i = vault; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			const auto q = v.p.xyz;
			const float orbit = peak( ( std::abs( q.y ) - 19 ) / 12 ) * peak( ( q.z - 106 ) / 9 );
			const float wound = peak( q.y / 14 ) * peak( ( q.z - 66 ) / 24 );
			const float temple = sat( ( std::abs( q.y ) - 26 ) / 15 );
			v.c.xyz *= V3{ 1 - .46f * orbit - .23f * temple, 1 - .73f * orbit - .6f * wound,
						   1 - .49f * orbit - .45f * wound + .25f * temple };
			// Small patches of free tissue between bone and plug plate.
			v.uv.z = -.69f * sat( ( -q.x - 12 ) / 18 ) * peak( ( std::abs( q.y ) - 18 ) / 9 ) *
					 sq( arch( ( q.z - 28 ) / 103 ) );
		}
		for ( int end : { 0, 1 } ) {
			const auto centre = pin( V3{ -5, 0, 28.f + 103 * end }, end ? Z : -Z, scald );
			const auto rim = vault + end * 68 * 109;
			for ( int i = 0; i < 108; ++i )
				tri( centre, rim + i + 1 - end, rim + i + end );
		}

		// The zygomatic arches have grown down to the ground. Keep the
		// four original sole centres under the splayed middle knuckles.
		for ( float s : { -1.f, 1.f } )
			for ( float d : { -1.f, 1.f } ) {
				const auto leg = [=]( float a, float t ) {
					const float elbow = peak( ( t - .59f ) / .103f );
					const float boot = peak( t / .094f );
					const float girth = 4.25f + 2.67f * elbow + 5.7f * boot + 6.45f * sq( t ) +
										.85f * cosf( 3 * a + 2.4f * t ) + .48f * cosf( 6 * a - 3 * t );
					const float x = d * ( 22 - 11 * t + 7 * sinf( 6 * t ) + 4 * elbow );
					const float y = s * ( 41 + 24 * arch( t ) + 7 * elbow - 9 * t * t * t );
					return V3{ x + girth * cosf( a ), y + girth * .84f * sinf( a ), 104 * t };
				};
				const auto sole = uint32_t( m.vertices.size() );
				surface( 22, 29, d > 0 ? marrow : gutta,
						 [=]( float u, float t ) { return leg( turn * u, t ); } );
				for ( int e : { 0, 1 } ) {
					const auto site =
						e ? ( leg( 0, e ) + leg( .5f * turn, e ) ) * .5f : V3{ d * 22, s * 41, 0 };
					const auto root = pin( site, e ? Z : -Z, gutta );
					const auto rim = sole + e * 29 * 23;
					for ( int i = 0; i < 22; ++i )
						tri( root, rim + i + 1 - e, rim + i + e );
				}
				for ( int j = -1; j <= 1; ++j ) {
					const auto toe = V3{ d * ( 37 - 4.f * std::abs( j ) ), 41 * s + j * 7.f, 1.24f };
					const auto high = leg( ( d > 0 ? 0.f : .5f * turn ) + .4f * j, .122f );
					strand( 8, 8, j == 0 ? tarnish : marrow, Y, [=]( float t ) {
						const auto q = toe + ( high - toe ) * t + Z * ( 2.9f * arch( t ) );
						return Slice{ q, 1.6f + 1.9f * t,
									  .88f + 1.95f * t + .88f * peak( ( t - .53f ) / .2f ) };
					} );
				}
				for ( float h : { -1.f, 1.f } )
					strand( 8, 16, h > 0 ? scald : tendon, X, [=]( float t ) {
						const auto q = leg( .5f * s + h * .56f, .075f + .82f * t );
						return Slice{ q + X * ( .89f * arch( t ) ), .8f + 1.46f * t, 1.14f + 1.79f * t };
					} );
				const auto joint = leg( s * 1.52f, .59f );
				curve( joint - Z * 7, joint + Y * ( 12 * s ) + Z * 11, joint + Y * ( 6 * s ) + Z * 18, 3.6f,
					   marrow, .24f, 10 );
			}

		// The brow continues down into each canthus. Thin wet lid edges
		// and a dark vitreous surface surround the surviving signal lamps.
		for ( float s : { -1.f, 1.f } ) {
			const float y0 = 18.94f * s, z0 = 106.8f + .83f * s;
			const auto orbit = [=]( float a, float r ) {
				const float c = cosf( a ), h = sinf( a );
				const float y = 10.12f * c * r;
				const float z = h * r * ( 5.12f - 1.42f * c * c * r ) + s * y * .23f;
				return V3{ 35.33f - 3.6f * sq( r ) - .45f * s * y, y0 + y, z0 + z };
			};
			const auto lid = [=]( float a, float t ) {
				const auto q = orbit( a, 1 );
				const auto root = orbit( a, 1.48f );
				const auto base = faceAt( root.y, root.z );
				const float h = sinf( a );
				return q + ( base - q ) * t +
					   X * ( .38f - 1.31f * t + ( 3.9f + 1.7f * h ) * arch( t ) +
							 .42f * sinf( 14 * t + 3 * h ) * arch( t ) );
			};
			surface( 40, 11, scald, [=]( float u, float t ) { return lid( turn * u, 1 - t ); } );
			surface( 40, 3, lining, [=]( float u, float t ) {
				const auto q = orbit( turn * u, 1.027f - .089f * t );
				return q + X * ( .55f + .36f * arch( t ) - .92f * t );
			} );
			const auto globe = uint32_t( m.vertices.size() );
			surface( 40, 12, well, [=]( float u, float t ) { return orbit( turn * u, 1.06f - t ); } );
			const auto pole = pin( orbit( 0, 0 ), X, well );
			for ( int i = 0; i < 40; ++i )
				tri( pole, globe + 12 * 41 + i, globe + 12 * 41 + i + 1 );
			const auto iris = [=]( float a, float r ) {
				const float y = 3.08f * r * cosf( a ) - s * .93f, z = 3.58f * r * sinf( a );
				return V3{ 36.36f - .45f * s * y - .94f * r * r, y0 + y, z0 + z };
			};
			surface( 34, 2, well,
					 [=]( float u, float t ) { return iris( turn * u, 1.04f ) - X * ( 2.31f * ( 1 - t ) ); } );
			const auto lamp = m.vertices.size();
			surface( 34, 6, mint, [=]( float u, float t ) { return iris( turn * u, 1.04f - .71f * t ); } );
			for ( auto i = lamp; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				const float ray = .74f + .19f * cosf( turn * 13 * ( ( i - lamp ) % 35 ) / 34 );
				v.c = V4{ .76f * ray, .682f * ray, .323f * ray, .81f * ray };
			}
			const auto pupil = uint32_t( m.vertices.size() );
			surface( 34, 4, jet,
					 [=]( float u, float t ) { return iris( turn * u, .33f - .28f * t ) + .21f * t * X; } );
			const auto centre = pin( iris( 0, 0 ) + .21f * X, X, jet );
			for ( int i = 0; i < 34; ++i )
				tri( centre, pupil + 140 + i, pupil + 141 + i );
			stud( iris( 2.22f, .61f ) + X * .19f, .52f, pearl );
			for ( int j = 0; j < 3; ++j ) {
				const auto origin = faceAt( s * ( 26 + j * 2 ), 96 - 2.f * j );
				const auto tip = faceAt( s * ( 33 - j * 2 ), 117 + j * 3.f );
				curve( origin, V3{ 34, ( 52 + 5 * j ) * s, 100.f + 5 * j }, tip, 2.26f - j * .41f,
					   j ? tendon : marrow, .82f, 11 );
			}
		}

		// A vertical seam follows the fault in the chin. Pull each pad
		// towards its row of jacks, keeping the enamel roots stationary.
		const auto seam = [=]( float a, float t ) {
			const float h = sinf( a ), c = cosf( a );
			const float z = 66 + h * ( 30 - 6.5f * t );
			const float pinch = cosf( .594f * ( z - 45 ) + .7f * c + .47f * t );
			const float y = ( 11.5f - 7.46f * t + .71f * pinch ) * c + 1.3f * sinf( .17f * z );
			const float curl = arch( t ) * ( 5.72f - 1.19f * pinch + .49f * sinf( .99f * z + 4 * t ) );
			return faceAt( y, z ) + X * ( -.79f + 6.91f * t + curl );
		};
		const auto lip = m.vertices.size();
		surface( 76, 12, scald, [=]( float u, float t ) { return seam( turn * u, t ); } );
		for ( auto i = lip; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			const float t = ( ( i - lip ) / 77 ) / 12.f;
			v.uv.z = .95f * sq( arch( t ) );
			v.c.xyz *= V3{ 1 + .43f * arch( t ), 1 + .27f * arch( t ), 1 + .17f * t };
		}
		const auto throat = uint32_t( m.vertices.size() );
		surface( 76, 10, well, [=]( float u, float t ) {
			const auto q = seam( turn * u, 1 );
			const float z = 66 + ( q.z - 66 ) * ( 1 - .98f * t );
			const float y = 1.3f * sinf( .17f * z ) + ( q.y - 1.3f * sinf( .17f * q.z ) ) * ( 1 - .98f * t );
			return faceAt( y, z ) + X * ( 6.12f - 5 * ( 1 - sq( 1 - t ) ) );
		} );
		const auto stop = pin( faceAt( 1.3f * sinf( .17f * 66 ), 66 ) + X * 1.12f, X, well );
		for ( int i = 0; i < 76; ++i )
			tri( stop, throat + 770 + i, throat + 771 + i );
		for ( float s : { -1.f, 1.f } )
			for ( int j = -3; j <= 3; ++j ) {
				const float h = .245f * j + .059f * s;
				const auto root = seam( s > 0 ? asinf( h ) : .5f * turn - asinf( h ), 1 );
				strand( 8, 6, marrow, Z, [=]( float t ) {
					const float length = 2.93f + .71f * sinf( 2.51f * j + s );
					const auto q = root + V3{ .79f * arch( t ) - .89f * t, s * ( .55f - length * t ),
											  .9f * t * sinf( 8 * h ) };
					return Slice{ q, 1.81f - .84f * t, 1.32f - 1.12f * sq( t ) };
				} );
			}

		const auto socket = [=]( int row, float side ) {
			const float z = 44.7f + 10.64f * row + side * ( 1.22f - .42f * row );
			const float y = side * ( 11.65f + 4.04f * arch( row * .25f ) ) + 1.74f * sinf( z * .19f );
			return faceAt( y, z );
		};
		for ( int row = 0; row < 5; ++row ) {
			for ( float s : { -1.f, 1.f } ) {
				const auto jack = socket( row, s );
				taper( jack - X * 2.45f, jack + X * 4.24f, 4.72f, 4.07f, gutta, 15 );
				ring( jack + X * 4.46f, X, 3.42f, .67f, brass, 16 );
				taper( jack + X * 4.12f, jack + X * 8.61f, 2.37f, 2.11f, tarnish, 11 );
				const auto root = jack + V3{ 0, 3 * s, 0 };
				const auto tip = faceAt( jack.y + s * ( 8 + 1.28f * row ), jack.z + 9 + 1.43f * row );
				curve( root, ( root + tip ) * .5f + V3{ 5, 5 * s, -6 }, tip, 1.74f, tendon, .57f, 9 );
			}
			const auto a = socket( row, -1 ) + X * 8.44f;
			const auto b = socket( row, 1 ) + X * 8.44f;
			const auto cord = [=]( float t ) {
				const float hang = ( row == 0 ? 27.f : 6.63f + .92f * row );
				return a + ( b - a ) * t +
					   V3{ 15 + 4.76f * cosf( row * 3.37f ), 2.1f * sinf( row * 1.3f ),
						   -hang - 3.8f * sinf( turn * t + row ) } *
						   arch( t );
			};
			const auto start = m.vertices.size();
			strand( 11, 25, row % 2 ? gutta : lining, Z, [=]( float t ) {
				const float r = 1.93f - .53f * arch( t ) + .19f * cosf( 54 * t );
				return Slice{ cord( t ), r, r * .9f };
			} );
			if ( row % 2 == 0 )
				for ( auto i = start; i < start + 26 * 12; ++i )
					m.vertices[i].uv.z = -.76f * sq( arch( ( ( i - start ) / 12 ) / 25.f ) );
		}

		// Seven distinct bends around a common bearing. At the root the
		// lumen climbs. At the lip it faces +X, with the long axis of
		// the opening pointing outwards from the fan.
		rod( V3{ -4, -33, 130 }, V3{ -4, 33, 130 }, 3.91f, tarnish, 18 );
		for ( int j = -3; j <= 3; ++j ) {
			const int pair = std::abs( j );
			const float side = j < 0 ? -1.f : 1.f;
			const float sway = sinf( 2.28f * j + .32f );
			const float spread = .398f * j + .018f * sway;
			const V3 across{ 0, cosf( spread ), -sinf( spread ) };
			const V3 radial = cross( X, across );
			const V3 base{ -4, 9.f * j, 130 };
			const float length = ( j == 0 ? 87.f : 80.f ) + 3.15f * sway;
			const float depth = 36.4f + 4.1f * cosf( 2.94f * j ) - 1.7f * pair;
			const float width = ( j == 0 ? 17.94f : 15.3f ) - .95f * pair + .83f * sway;
			const float height = ( j == 0 ? 22.f : 18.5f ) + 1.31f * sway;
			const auto spine = [=]( float t ) {
				return base + radial * ( length * t * ( 2 - t ) ) + X * ( depth * t * t - 6 * arch( t ) ) +
					   across * ( 3.5f * sway * sq( arch( t ) ) );
			};
			const auto branch = [=]( float a, float t ) {
				const float c = cosf( a ), h = sinf( a ), open = sq( sq( t ) );
				const V3 rise = unit( X * ( 2 * depth * t - 3 * turn * cosf( turn * .5f * t ) ) +
									  radial * ( 2 * length * ( 1 - t ) ) );
				const V3 along = cross( rise, across );
				const float crest = peak( ( c - .31f * side ) / .27f ) * sat( h );
				const float split = peak( ( c + .22f * side ) / .194f ) * sat( h );
				const float wrinkle = .43f * sinf( 7 * a + 6 * t + j ) + .26f * cosf( 13 * a - 3 * t );
				const float ringed = .66f * cosf( 61 * t + 1.31f * c ) * peak( ( t - .57f ) / .29f );
				const float r = 3.91f + 3.04f * arch( t ) + ringed + ( .48f + t ) * wrinkle;
				const float y = ( r + open * ( width - 3.91f + h * 3 ) ) * c;
				const float z = ( r + open * ( height - 3.91f + c * 1.37f ) ) * h +
								open * ( 4.7f * crest - 2.3f * split + 1.42f * c * sway );
				const float hook = 2.34f * sinf( 3 * a + j ) + 2.7f * h + 2 * crest;
				return spine( t ) + across * y + along * z + X * ( open * hook );
			};
			part = pair + 1;
			const auto stalk = m.vertices.size();
			surface( 36, 33, hide, [=]( float u, float t ) { return branch( turn * u, t ); } );
			for ( auto i = stalk; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				const float t = ( ( i - stalk ) / 37 ) / 33.f;
				const float a = turn * ( ( i - stalk ) % 37 ) / 36.f;
				const float flush = sq( arch( t ) ) * ( .66f + .23f * sinf( a * 6 + 4 * t + j ) );
				v.c.xyz *= V3{ 1.23f - .41f * flush, 1.09f - .77f * flush, 1.12f - .65f * flush };
				v.uv.z = .79f * sinf( a ) * sq( arch( t ) );
			}
			// The socket is fixed to the axle. Its membrane hides the foot
			// of the moving neck throughout the short forward tilt.
			part = 0;
			rod( base - 4.f * Y, base + 4.f * Y, 6.67f, gutta, 16 );
			ring( base - 3.37f * Y, Y, 6.74f, .73f, tarnish, 16 );
			part = pair + 1;

			// A bony splint runs up the outside. The high end has split
			// away and draws a narrower, returning tendon out of the fold.
			for ( float sidewall : { -1.f, 1.f } ) {
				const float startAngle = sidewall > 0 ? .48f : 2.67f;
				const auto splint = [=]( float t ) {
					const float a = startAngle + .34f * sinf( 4 * t + .62f * j ) + .46f * sidewall * t * t;
					const float pull = sq( sq( t ) );
					return branch( a, .063f + .83f * t ) + radial * ( 14 * pull + 1.74f * arch( t ) ) +
						   across * ( sidewall * ( 6.55f * pull + 1.57f * arch( t ) ) ) - X * ( 4.6f * pull );
				};
				strand( 10, 20, sidewall == side ? marrow : tarnish, across, [=]( float t ) {
					const float r = 1.16f + 1.74f * arch( t ) + 1.36f * peak( ( t - .66f ) / .085f ) - .93f * t;
					return Slice{ splint( t ), .73f * r, 1.23f * r };
				} );
				curve( splint( .91f ), splint( .8f ) + radial * 6, branch( startAngle, .95f ), .47f, scald,
					   1.33f );
			}

			const auto centre = spine( 1 );
			// Roll the warm outer rim back into cool, wet, pleated tissue.
			// Derive the return and both attachments from one irregular edge.
			const auto pad = [=]( float a, float t ) {
				const float c = cosf( a ), h = sinf( a );
				const auto root = branch( a, 1 );
				const float swell = arch( t ) * ( 2.48f + .58f * sinf( 8 * a + j ) + .84f * h );
				return root + X * ( swell + .96f * t ) - across * ( 3.31f * t * c ) -
					   radial * ( 3.67f * t * h );
			};
			const auto rim = m.vertices.size();
			surface( 36, 7, scald, [=]( float u, float t ) { return pad( turn * u, t ); } );
			for ( auto i = rim; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				const float h = arch( ( ( i - rim ) / 37 ) / 7.f );
				v.uv.z = .98f * h * h;
				v.c.xyz *= V3{ 1 + .49f * h, 1 + .91f * h, 1 + .62f * h };
			}
			const auto fissure = [=]( float a ) {
				const float h = sinf( a ), c = cosf( a );
				return centre - X * ( 9.5f + .83f * h ) + across * ( width * .235f * c * ( 1 + .68f * h ) ) +
					   radial * ( height * ( .49f * h - .128f ) );
			};
			const auto liningAt = [=]( float a, float t ) {
				const float foldDepth = .93f * cosf( 5 * a + j + 1.11f * t ) + .44f * sinf( 11 * a - 3 * t );
				const auto root = pad( a, 1 );
				return root + ( fissure( a ) - root ) * t + X * ( arch( t ) * ( 1.3f + foldDepth ) );
			};
			const auto recess = m.vertices.size();
			surface( 36, 13, lining, [=]( float u, float t ) { return liningAt( turn * u, t ); } );
			for ( auto i = recess; i < m.vertices.size(); ++i ) {
				auto& v = m.vertices[i];
				const float t = ( ( i - recess ) / 37 ) / 13.f;
				const float a = turn * ( ( i - recess ) % 37 ) / 36.f;
				v.c.xyz *= ( 1.06f - .71f * t ) * ( .83f + .17f * cosf( 5 * a + j + t ) );
				v.uv.z = -.74f * sq( arch( t ) );
			}
			const auto airway = uint32_t( m.vertices.size() );
			const auto floor = centre - X * 23;
			surface( 36, 5, well, [=]( float u, float t ) {
				const auto q = fissure( turn * u );
				return q + ( floor - q ) * ( .92f * t ) - X * ( 1.67f * arch( t ) );
			} );
			const auto deep = pin( floor, X, well );
			for ( int i = 0; i < 36; ++i )
				tri( deep, airway + 185 + i, airway + 186 + i );
			// Paired pale shelves taper towards a common commissure. Their
			// upper ends splay by different amounts in each throat.
			for ( float s : { -1.f, 1.f } ) {
				const auto shelf = [=]( float t ) {
					const float a = -.25f * turn + s * ( 2.48f + s * sway * .18f ) * t;
					const auto q = liningAt( a, 1 - .19f * t );
					return q + X * ( .41f + 1.41f * arch( t ) );
				};
				strand( 10, 13, fold, X, [=]( float t ) {
					const float r = .57f + .77f * arch( t ) + .47f * t;
					return Slice{ shelf( t ), r * 1.22f, r };
				} );
				curve( shelf( .85f ), shelf( 1 ) + X * 2.36f, liningAt( 1.54f - s * .65f, .29f ), .94f, lining,
					   1.62f, 9 );
			}
		}
		part = 0;
		// Thin pale skin over bone, irregular blue shadows and darkened
		// return folds. Bake in centimetres so the stains travel with the call.
		for ( auto i = first; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			if ( v.p.w != 39 && v.p.w != 40 )
				continue;
			const auto q = v.p.xyz;
			const float line = sinf( .31f * q.y + .24f * q.z + .68f * sinf( .65f * q.x - .54f * q.z ) );
			const float patch = sinf( .13f * q.z + .16f * q.x ) * cosf( .29f * q.y - .42f * q.x );
			const float stain = peak( line * 4.7f ) * ( .54f + .41f * patch );
			v.c.xyz *= V3{ 1 + .1f * patch - .22f * stain, 1 + .21f * patch - .34f * stain,
						   1 + .14f * patch - .067f * stain };
			v.n.w += .043f * patch;
		}
	}

	void fare() {
		// The conductor was punched through the temple. Half of the peaked cap
		// is still on him. Three pieces of his tongue come out as tickets.
		constexpr Finish skin{ { .438f, .242f, .162f }, 39, .47f };
		constexpr Finish fascia{ { .57f, .326f, .214f }, 39, .37f, 0, TissueSite::Tendon };
		constexpr Finish muscle{ { .245f, .041f, .045f }, 39, .43f, 0, TissueSite::Muscle };
		constexpr Finish gum{ { .398f, .051f, .059f }, 40, .22f };
		constexpr Finish lacuna{ { .064f, .009f, .018f }, 40, .24f };
		constexpr Finish ivory{ { .63f, .459f, .279f }, 35, .48f };
		constexpr Finish soot{ { .054f, .078f, .074f }, 33, .54f };
		constexpr Finish uniform{ { .026f, .061f, .069f }, 36, .69f };
		constexpr Finish bronze{ { .412f, .229f, .092f }, 33, .41f };
		const auto sq = []( float t ) { return t * t; };
		const auto bell = []( float t ) { return expf( -t * t ); };
		const auto ease = []( float t ) {
			t = std::clamp( t, 0.f, 1.f );
			return t * t * ( 3 - 2 * t );
		};
		const auto shade = []( Finish f, float light ) {
			f.rgb *= light;
			return f;
		};
		struct Site {
			V3 pt;
			Finish f;
			float pull = 0;
		};
		// Continuous circumferential rows. Get the normal from actual neighbours,
		// including the return into each hollow. Closed profiles share both seams.
		const auto shell = [&]( int count, int steps, bool closed, auto shape ) {
			const auto start = uint32_t( m.vertices.size() );
			const auto at = [=]( int i, int j ) { return start + j * count + ( i + count ) % count; };
			const int rows = steps + ( closed ? 0 : 1 );
			for ( int j = 0; j < rows; ++j )
				for ( int i = 0; i < count; ++i ) {
					const Site site = shape( turn * i / count, float( j ) / steps );
					const auto k = pin( site.pt, X, site.f );
					if ( site.f.kind == 39 || site.f.kind == 40 )
						m.vertices[k].uv.z = site.pull;
				}
			for ( int j = 0; j < rows; ++j ) {
				const int before = j ? j - 1 : ( closed ? rows - 1 : 0 );
				const int after = j < rows - 1 ? j + 1 : ( closed ? 0 : j );
				for ( int i = 0; i < count; ++i ) {
					const auto k = at( i, j );
					const auto u = m.vertices[at( i + 1, j )].p.xyz - m.vertices[at( i - 1, j )].p.xyz;
					const auto v = m.vertices[at( i, after )].p.xyz - m.vertices[at( i, before )].p.xyz;
					m.vertices[k].n.xyz = unit( cross( u, v ) );
					if ( j != after )
						connect( k, at( i + 1, j ), at( i + 1, after ), at( i, after ) );
				}
			}
			if ( closed )
				return;
			for ( int j : { 0, steps } ) {
				V3 centre{}, n{};
				float weight = 0;
				for ( int i = 0; i < count; ++i ) {
					const auto& v = m.vertices[at( i, j )];
					centre += v.p.xyz;
					weight += v.uv.z;
				}
				centre /= float( count );
				for ( int i = 0; i < count; ++i )
					n += cross( m.vertices[at( i, j )].p.xyz - centre,
								m.vertices[at( i + 1, j )].p.xyz - centre );
				const auto k = pin( centre, unit( j ? n : -n ), shape( 0, j ? 1.f : 0.f ).f );
				m.vertices[k].uv.z = weight / count;
				for ( int i = 0; i < count; ++i )
					tri( k, at( i + ( j ? 0 : 1 ), j ), at( i + ( j ? 1 : 0 ), j ) );
			}
		};
		// Width across the fibre, thickness through it. The cords swell in
		// tension, then flatten into their two insertions.
		const auto cord = [&]( int n, int steps, Finish f, V3 guide, float load, auto shape ) {
			shell( n, steps, false, [&]( float a, float t ) {
				const auto [q, width, depth] = shape( t );
				const auto l = shape( t - .001f ).centre;
				const auto h = shape( t + .001f ).centre;
				const auto d = unit( h - l ), side = unit( cross( d, guide ) );
				const auto v = side * ( width * cosf( a ) ) + cross( d, side ) * ( depth * sinf( a ) );
				const float grain = cosf( a * 4 + 3 * t + sinf( t * 8 ) );
				const float arch = 4 * t * ( 1 - t );
				return Site{ q + v * ( 1 + .076f * grain ), shade( f, .84f + .14f * grain + .1f * arch ),
							 load * sq( arch ) };
			} );
		};
		struct Slice {
			V3 centre;
			float width, depth;
		};
		const auto cubic = []( V3 a, V3 b, V3 c, V3 d, float t ) {
			const float h = 1 - t;
			return h * h * h * a + 3 * h * h * t * b + 3 * h * t * t * c + t * t * t * d;
		};
		part = 0;

		// The brake and the spine share an axle. A black steel tread forms a
		// single planted contact at z = 0. The split spokes meet in the marrow.
		const V3 hub{ 0, 0, 41 };
		const auto radial = []( float a ) { return Y * cosf( a ) + Z * sinf( a ); };
		shell( 72, 16, true, [&]( float a, float t ) {
			const float z = cosf( turn * t ), x = sinf( turn * t );
			const float tread = 37 + 4 * z * ( 1.46f - .46f * z * z );
			const auto pt = hub + radial( a ) * tread + 6.2f * x * ( 1.51f - .51f * x * x ) * X;
			return Site{ pt, shade( soot, .84f + .35f * z + .11f * cosf( 18 * a ) ) };
		} );
		for ( float s : { -1.f, 1.f } )
			ring( hub + 6.15f * s * X, X, 36.7f, .81f, bronze, 56 );
		taper( hub - X * 12, hub + X * 11, 8, 9.2f, soot, 24 );
		ring( hub + X * 10.7f, X, 8.71f, 1.43f, bronze, 32 );
		for ( int j = 0; j < 9; ++j ) {
			const float a = turn * j / 9;
			cord( 10, 12, j % 3 == 1 ? ivory : fascia, X, -.48f, [&]( float t ) {
				const auto pt = hub + X * ( 2 + 4 * cosf( t * 4 ) ) +
								( 7 + 27.47f * t ) * radial( a + .204f * sinf( t * 4 ) );
				const float r = 1.3f + 2.7f * sq( 2 * t - 1 ) + .6f * bell( 9 * t - 6 );
				return Slice{ pt, r, .71f * r };
			} );
			curve( hub + .39f * X + radial( a + .19f ) * 21, hub + 2 * X + radial( a + .32f ) * 35,
				   hub + radial( a + .51f ) * 34, .65f, muscle, 1.74f, 8 );
		}
		shell( 36, 11, false, [&]( float a, float t ) {
			const float r = 7.5f - 5.95f * t + .47f * sinf( 11 * a + 3 * t );
			return Site{ hub + X * ( 11.2f + 3.8f * sinf( 4.1f * t ) ) + r * radial( a ),
						 shade( gum, .95f - .72f * t ), -.7f * sinf( .5f * turn * t ) };
		} );

		// A hollow axial section through the mouth, from the ticket roots to
		// the lower lip and around the nape. Cross sections widen at the jowls.
		const auto mouth = [&]( float a, float t ) {
			const float y = cosf( a ), z = sinf( a ), d = std::abs( y );
			const float roll = sinf( t * turn ), wall = .5f - .5f * cosf( t * turn );
			const float lip = bell( ( t - .23f ) * 17 ), jaw = bell( ( t - .415f ) * 11 );
			const float pad = bell( 4.9f * ( d - .225f ) );
			const float corner = .25f * y + .42f * sinf( y * 3.8f ) + 1.6f * y * y;
			const float x = 3 + 25.8f * roll + 6.3f * lip + ( 1.9f * lip + 3.4f * jaw ) * pad -
							( 3 + 9 * d * d ) * roll * d * d + .66f * sinf( 15 * a + turn * t ) +
							.31f * cosf( 37 * a - 11 * t ) * lip;
			const float w = 21.6f + 18.3f * wall + 1.41f * sinf( a * 5 + t * turn ) * z * z;
			const float h = 8.7f + 27 * wall + 1.86f * jaw * pad - z * 3 * wall;
			return V3{ x, y * w, 106 + h * z + corner + 2.8f * y * wall + 1.14f * sinf( 9 * a ) * wall };
		};
		shell( 80, 42, true, [&]( float a, float t ) {
			const float edge = bell( ( t - .22f ) * 13 );
			const float w = sinf( 9 * a + 12 * t );
			const Finish f = t < .13f || t > .81f ? lacuna : t < .296f ? gum : cosf( a ) > .12f ? muscle : skin;
			return Site{ mouth( -a, t ), shade( f, .76f + .13f * w + .24f * edge ),
						 edge * ( .86f * sinf( a ) + .08f * w ) - .53f * bell( ( t - .73f ) * 11 ) };
		} );
		// Three wet channels on the front wall of a deep pharynx. The raised
		// lower rail catches the tongue edges along the stationary slot.
		shell( 48, 14, false, [&]( float a, float t ) {
			const float r = 1 - .154f * t;
			return Site{ V3{ -13 + 35 * t + 2.5f * sinf( .5f * turn * t ), 29 * r * cosf( a ),
							 106 + 16 * r * sinf( a ) },
						 shade( lacuna, 1 - .57f * t ) };
		} );
		for ( float s : { -1.f, 1.f } ) {
			cord( 10, 18, gum, X, 0, [&]( float t ) {
				const float y = 32 * t - 16.f;
				return Slice{
					V3{ 22.7f - .006f * y * y, y, 106 + s * ( 2.85f + .31f * cosf( y * turn / 11 ) ) }, 1.3f,
					1.9f };
			} );
			// Two arcs of uneven crowns set into scalloped gums. The outer
			// canines turn away from the strips, the incisors turn inward.
			for ( int k = -6; k <= 6; ++k ) {
				if ( ( k == -4 && s < 0 ) || ( k == 5 && s > 0 ) )
					continue;
				const float y = 3.51f * k + .31f * sinf( k * 4 + s );
				const float r = std::abs( y ) / 23;
				const float x = 30.7f - 11.5f * r * r;
				const float z = 106 + s * ( 16.4f - 5.76f * r * r ) + 1.58f * r * r + y * .067f;
				const float length = 7.8f + sinf( k * 7.4f + s ) + 3.45f * bell( ( r - .76f ) * 9 );
				shell( 12, 8, false, [&]( float a, float v ) {
					const float t = s > 0 ? 1 - v : v;
					const float f = sinf( a ), c = cosf( a );
					const float width = ( 1.9f - .23f * r + .13f * sinf( k * 2.31f ) ) *
										( .36f + .64f * ease( 4 * ( 1 - t ) ) - .17f * sq( 1 - t ) );
					const float chip = ( k == 1 ? 1.95f : .43f ) * sq( f ) * t;
					const auto tooth = V3{ x + 1.24f * sinf( 4 * t ) + ( 1.83f - t ) * c,
										   y + width * f * ( 1.33f - .33f * f * f ) +
											   ( r > .69f ? .064f : -.057f ) * y * t * t,
										   z - s * ( length * t - chip ) };
					const float stain = .33f + .71f * ease( t * 1.9f ) - .08f * sinf( 5 * a );
					return Site{ tooth, shade( ivory, stain ) };
				} );
				ball( V3{ x - .9f, y, z + 1.4f * s }, V3{ 2.7f, 2.31f, 3.16f }, gum, 9, 5 );
			}
		}

		// Orbit to cheek to occiput, with a continuous inner wall. The taller,
		// exposed side is open all the way through. The two vaults part above
		// the bridge and pull the remaining forehead into a diagonal fold.
		for ( float s : { -1.f, 1.f } ) {
			const bool punched = s > 0;
			const V3 centre = punched ? V3{ -5, 23, 153 } : V3{ 1, -19.2f, 146 };
			const auto orbit = [&]( float a, float t ) {
				const float c = cosf( a ), z = sinf( a ), out = s * c;
				const float wall = .5f - .5f * cosf( turn * t ), roll = sinf( turn * t );
				const float lower = ease( -z * 1.8f ), upper = ease( z * 1.8f );
				const float temple = ease( out * 2.3f );
				const float arch = bell( ( z + .48f ) * 3 ) * temple;
				const float rim = bell( ( t - .204f ) * 12 );
				const float brow = bell( ( t - .246f ) * 14 ) * upper;
				const float fold = sinf( 9 * turn * t + 1.4f * sinf( 3 * a ) + .61f * cosf( 6 * a ) );
				const float cheek = bell( ( t - .274f ) * 15 ) * lower;
				const float notch = bell( ( out + .54f ) * 9 ) * upper;
				const float pit = bell( ( t - .314f ) * 22 ) * ( 1 - .83f * lower );
				const float width = ( punched ? 11.2f : 8.8f ) + wall * ( 11 + 7 * temple + 3 * arch );
				const float height = ( punched ? 11.7f : 5.5f + .72f * z - 1.7f * c * c ) +
									 wall * ( 24 + 11 * upper + 2.5f * sinf( 5 * a ) );
				const float x = roll * ( 26 - 5.7f * out + 1.24f * cosf( 3 * a ) ) + 4.6f * rim + 6 * brow +
								3.1f * arch * rim + 3.8f * cheek - 3 * pit - 2.7f * notch * rim +
								fold * ( .54f + 1.16f * cheek ) + .39f * cosf( 18 * a + turn * t );
				const float y = c * width + s * ( 6 * upper - 3 * lower ) * wall +
								( punched ? 4.6f * z : -.94f * z ) + .41f * sinf( a * 9 + turn * t );
				const float h = height * z + 3.2f * out + .83f * sinf( 5 * a - turn * t ) + 3 * wall * arch;
				return centre + V3{ x, y, h };
			};
			shell( 76, 48, true, [&]( float a, float t ) {
				const float inner = bell( ( t - .103f ) * 13 );
				const float defect = bell( ( t - .28f - .032f * sinf( 6 * a ) ) * 21 );
				const float welt = bell( ( t - .174f ) * 18 );
				const float suture = .54f + .13f * sinf( 7 * a + 3 * t ) + .087f * sinf( a * 19 );
				const float split = bell( ( t - suture ) * 29 );
				Finish f = punched ? ivory : skin;
				if ( t < .1f || t > .83f )
					f = lacuna;
				else if ( inner > .43f || ( punched && defect > .38f ) )
					f = gum;
				else if ( t > suture && ( punched || cosf( a ) < -.34f ) )
					f = muscle;
				const float pull = punched ? -.58f * defect : .55f * welt - .38f * defect;
				const float dark = .93f + .11f * cosf( 5 * a + 9 * t ) - .51f * split - .27f * inner;
				return Site{ orbit( -a, t ), shade( f, dark ), pull };
			} );
			if ( !punched ) {
				// Fitted cornea, off-centre iris, dark limbus and broken radial
				// pigment. The canthi share the contour of the contracting lids.
				const V3 gaze = centre + V3{ 30.8f, 1.84f, -.41f };
				shell( 64, 22, false, [&]( float a, float t ) {
					const float r = 1 - .981f * t;
					const auto edge = orbit( a, .166f );
					const float f = sinf( 22 * a + .43f * sinf( 8 * a ) + 3 * t );
					const float iris = .48f + .014f * f;
					auto pt = gaze + r * ( edge - gaze );
					pt.x = gaze.x + r * r * ( edge.x - gaze.x - 2.43f ) + .6f * bell( r * 2 );
					Finish coating = r > .59f ? fascia : r > iris ? lacuna : r > .222f ? lemon : jet;
					// The iris uses the fascia dye for the outer sclera.
					if ( coating.site == TissueSite::Tendon )
						coating.site = TissueSite::Protected;
					coating.light *= .66f + .24f * f;
					coating.rough = .16f;
					return Site{ pt, shade( coating, 1 - .71f * r * r + .116f * f ) };
				} );
				for ( float side : { -1.f, 1.f } ) {
					cord( 10, 24, gum, X, .44f, [&]( float t ) {
						const float a = .5f * turn * t * side;
						const auto pt = orbit( a, .167f ) + X * .36f;
						return Slice{ pt, .42f + 1.14f * sq( sinf( a ) ), 1.43f };
					} );
					for ( int fold = 0; fold < 3; ++fold )
						cord( 7, 19, fold == 0 ? muscle : skin, X, -.35f, [&]( float t ) {
							const float a = side * ( .29f + 2.5f * t );
							const float k = .196f + .025f * fold + .01f * sinf( 2 * a );
							const float r = .09f + .5f * sinf( .5f * turn * t );
							return Slice{ orbit( a, k ) + X * .51f, r, r * 1.62f };
						} );
				}
				stud( gaze + V3{ .48f, -.94f, .92f }, .47f, pearl );
			} else {
				// An incomplete fan of torn extraocular slips leaves the central
				// part of the tunnel clear.
				for ( int k = 0; k < 8; ++k ) {
					const float a = 2.1f + k * .314f;
					const auto root = orbit( a, .13f );
					const auto end = root + V3{ -4 - 5.f * cosf( k ), 6.4f, -2 - 3.7f * cosf( k * 2.23f ) };
					cord( 7, 10, k % 2 ? gum : fascia, X, -.69f, [&]( float t ) {
						const auto pt = cubic( root, root + Y * 5, end + Z * 4, end, t );
						return Slice{ pt, 1.68f - 1.44f * t, .82f - .69f * t };
					} );
				}
				for ( int i = 0; i < 5; ++i ) {
					const float a = 1.56f - i * .28f;
					const auto tip = orbit( a, .42f ) + V3{ -9, 8.f + 2 * i, 11.f + 4 * sinf( 4.f * i ) };
					cord( 9, 12, ivory, X, 0, [&]( float t ) {
						const auto pt = orbit( a, .29f + .17f * t );
						return Slice{ pt + sq( t ) * ( tip - pt ), 3.1f - 2.92f * t, 2.64f - 2.46f * t };
					} );
				}
			}

			// Under the zygomatic arch the masseter stretches into a fork,
			// suspended between temple and wheel. Leave air between the struts.
			for ( int i = 0; i < 2; ++i ) {
				const auto root = orbit( s > 0 ? -.47f : 3.61f, .34f + .13f * i );
				const auto seat = hub + V3{ i ? -4.f : 3.f, s * ( i ? 24 : 33 ), i ? 27.f : 13.f };
				const auto brace = [&]( float t ) {
					return cubic( root, V3{ i ? -30.f : 40.f, s * ( 65 + 6 * s ), 123 - 8 * s },
								  V3{ i ? -35.f : 27.f, s * ( 50 + 11 * i ), 42 + 7 * s }, seat, t );
				};
				cord( 18, 24, i ? muscle : ivory, X, -.77f, [&]( float t ) {
					const float joint = bell( ( t - .34f ) * 10 );
					const float r = 3.4f + 2.1f * joint + 8 * sq( 1 - t ) + 2.1f * bell( ( t - .94f ) * 12 );
					return Slice{ brace( t ), r, r * .72f };
				} );
				for ( int k = 0; k < 4; ++k ) {
					const float j = k - 1.5f;
					cord( 7, 16, k == 0 ? gum : fascia, X, .47f, [&]( float t ) {
						const float h = 4 * t * ( 1 - t );
						const auto pt =
							brace( t ) + h * V3{ 3.7f + .42f * j, s * ( 3 * j - 2 * sinf( 6 * t ) ), 0 };
						return Slice{ pt, .96f + .84f * h, .71f + .38f * h };
					} );
				}
			}
			// Tension fans between cheek and mouth corner. Each one stops in
			// tissue, with a narrow saliva filament bridging the inside of the lip.
			for ( int k = 0; k < 5; ++k ) {
				const float a = s > 0 ? -.78f : 3.92f;
				const auto cheek = orbit( a - s * .14f * k, .243f + .021f * k );
				const auto corner = mouth( ( s > 0 ? 0.f : .5f * turn ) + s * ( k * .18f - .25f ), .244f );
				cord( 8, 13, k == 0 ? fascia : muscle, X, -.83f, [&]( float t ) {
					const auto q = cubic( cheek, cheek + 14 * X - 14 * Z, corner + 12 * X + 6 * Z, corner, t );
					return Slice{ q, 2.41f - t, 1.6f - .83f * t };
				} );
			}
			for ( int k = 0; k < 3; ++k ) {
				const auto y = s * ( 17.8f + k * 1.43f );
				curve( V3{ 25, y, 117 }, V3{ 28, y - 2 * s, 99 }, V3{ 26 - 2.f * k, y + s, 95 }, .21f, fascia,
					   .43f, 8 );
			}
		}

		// The remnant of the bridge is pinched high and divided below. There
		// is a real passage between the two nasal bones and above the maxilla.
		for ( float s : { -1.f, 1.f } ) {
			cord( 16, 19, s > 0 ? ivory : fascia, X, .26f, [&]( float t ) {
				const auto pt =
					cubic( V3{ 20, s * 7, 166 }, V3{ 34, s, 151 }, V3{ 43, s, 138 }, V3{ 30, s * 10, 126 }, t );
				const float r = 3.1f + 2.1f * sq( 1 - t ) - 1.32f * bell( ( t - .68f ) * 9 );
				return Slice{ pt, r, 1.3f * r };
			} );
			curve( V3{ 33, s * 6, 128 }, V3{ 43, s * 17, 136 }, V3{ 30, s * 6, 142 }, 1.8f, gum, 2.4f, 12 );
		}

		// The surviving half of the uniform slopes into the brow. Flatten its
		// inner edge against the break and let the twisted peak curl underneath.
		const auto cap = [&]( float a, float t ) {
			const float x = cosf( a ), y = sinf( a );
			const float pleat = .68f * cosf( 12 * a + 3 * t + sinf( 6 * a ) ) + .44f * sinf( 8 * a - 2 * t );
			const float radius = 1 + .28f * t - .68f * ease( ( t - .76f ) * 4.17f );
			return V3{ -2 + x * radius * ( 29.2f + pleat ) - 7 * t,
					   -23.1f + y * radius * ( 20.1f + pleat - 4.1f * y ) - 2.5f * t,
					   161.6f + 23 * t + y * 5.5f + pleat * ( 1.24f - .97f * t ) + 2.1f * cosf( 3 * a + t ) };
		};
		shell( 60, 16, false, [&]( float a, float t ) {
			return Site{ cap( a, t ), t < .23f ? jet : shade( uniform, .83f + .24f * cosf( 6 * a + 4 * t ) ) };
		} );
		for ( float h : { .214f, .76f } )
			shell( 56, 6, true, [&]( float a, float t ) {
				const V3 n{ cosf( a ), sinf( a ), 0 };
				return Site{ cap( a, h ) + .86f * ( n * cosf( t * turn ) + Z * sinf( t * turn ) ), bronze };
			} );
		shell( 12, 32, false, [&]( float a, float t ) {
			const float r = 4 * t * ( 1 - t );
			const float d = 2 * t - 1;
			const float w = .6f + 11.7f * r;
			const auto peak = V3{ 12 + 20.5f * r + 4.1f * d, -23 + 24 * d,
								  162 + 3.1f * d - 3.6f * r + .61f * sinf( 14 * t ) };
			return Site{ peak + V3{ w * cosf( a ), 0, -.96f * sinf( a ) - 1.62f * cosf( a ) },
						 cosf( a ) > .89f ? bronze : jet };
		} );
		// The trolley bow is now a pair of long temporal processes that meet
		// inside the overhead collector. Two teased strips remain under strain.
		for ( float s : { -1.f, 1.f } ) {
			const auto bow = [&]( float t ) {
				return cubic( V3{ -7, s * 30, 171 }, V3{ -31, s * ( 65 + 9 * s ), 207 - 7 * s },
							  V3{ -12, s * 11, 195 + 7 * s }, V3{ -4, 0, 226 }, t );
			};
			cord( 14, 22, s > 0 ? ivory : bronze, X, 0, [&]( float t ) {
				const float r = 2.09f + 5.6f * sq( 1 - t ) + 1.98f * bell( ( t - .37f ) * 12 );
				return Slice{ bow( t ), r, .78f * r };
			} );
			for ( float h : { -1.f, 1.f } )
				cord( 7, 16, h < 0 ? fascia : gum, X, -.74f, [&]( float t ) {
					const auto pt = bow( t ) + 4 * t * ( 1 - t ) * V3{ 4 + 3 * h, -s * ( 11 + 4 * h ), -7 };
					return Slice{ pt, .52f + .74f * sq( t ), .81f };
				} );
		}
		ring( V3{ -4, 0, 226 }, X, 4.96f, 1.04f, bronze, 28 );
		taper( V3{ -7, 0, 226 }, V3{ -3, 0, 226 }, 5.7f, 4.49f, soot, 16 );
		ball( V3{ -1, 0, 226 }, V3{ 2.66f, 3.18f, 3.18f }, mint, 16, 9 );

		// Keep every transverse print ridge on its own moving receipt. The
		// middles curl forward, then peel outwards beyond the fixed arches.
		// The six outer corners at t = 0 are on the original Y bearing.
		for ( int j = -1; j <= 1; ++j ) {
			part = j + 2;
			const float reach = 31.f + 1.6f * j, fall = 73 - 8.f * j;
			const auto ticket = [&]( float a, float t, float print ) {
				const float f = sinf( .5f * turn * t ), c = cosf( .5f * turn * t );
				const float wind = t * t * ( 3 - 2 * t );
				const float x = 22 + reach * f + 22 * t;
				// Preserve the 77.879 cm outer bind radius used for street contact.
				const float y = 11 * j + ( 32.391f * j + 3 ) * wind + 1.82f * f * sinf( 6 * t + j );
				const float z = 106 - fall * wind - 5.2f * t;
				const auto n = unit( V3{ 6 * fall * t * ( 1 - t ) + 5.2f, 0, reach * .5f * turn * c + 22 } );
				const float v = cosf( a ), h = sinf( a );
				const float fold = sinf( 35 * t + 2 * v + j ) + .55f * sinf( 53 * t - 2 * v );
				const float width = 4.5f + wind * ( 1.3f + .46f * fold ) + 1.91f * f * f - .89f * sq( t * t );
				const float cut = ( 2.46f * sinf( 12 * v + j ) + 2.4f * v ) * ease( 14 * ( t - .92f ) );
				const float rib = bell( ( std::abs( v ) - .72f ) * 7.5f );
				const float depth = h * ( .92f + .47f * f + t * .41f + .42f * f * fold + .89f * rib ) +
									wind * ( 1.35f * v * sinf( 8 * t + j ) - 1.13f * v * v ) + print;
				const V3 pt = V3{ x, y + width * v, z } + depth * n + cut * cross( Y, n );
				Finish parchment = h < .23f ? gum : fascia;
				const float line = bell( ( v + .14f * sinf( 10 * t + j ) ) * 8 );
				parchment.rgb *= V3{ 1 - .12f * line, 1 - .57f * line, 1 - .39f * line };
				return Site{ pt, shade( parchment, .74f + .2f * h + .083f * fold ),
							 .82f * f * sinf( 6.2f * t + .93f * j ) };
			};
			shell( 28, 60, false, [&]( float a, float t ) { return ticket( a, t, 0 ); } );
			for ( int k = 1; k <= 14; ++k ) {
				const float mid = .042f + k * .061f;
				const bool stamp = k % 4 == 0;
				const float end = ( stamp ? .81f : .56f + .13f * sinf( 4.f * k ) );
				shell( 6, 11, false, [&]( float a, float u ) {
					const float t = mid + ( stamp ? .009f : .0043f ) * cosf( a ) + .003f * sinf( 4 * u + k );
					const float y = -.73f + ( .73f + end ) * u;
					const float b = ( .16f - .32f * sinf( a ) ) * ( .63f + .37f * sinf( .5f * turn * u ) );
					auto site = ticket( acosf( y ), t, b );
					site.f = stamp ? gum : lacuna;
					return site;
				} );
			}
		}
		part = 0;
	}

	void assize() {
		// Night Assize. A hollow ivory magistrate wears her eyes in the scales.
		// All patina, socket shadow and edge wear are anchored in bind space.
		const Finish enamel{ { .63f, .483f, .34f }, 35, .41f };
		const Finish ochre{ { .26f, .117f, .053f }, 33, .54f };
		const Finish ormolu{ { .698f, .40f, .153f }, 33, .34f };
		const Finish seal{ { .217f, .013f, .027f }, 35, .29f };
		const Finish mourning{ { .037f, .027f, .077f }, 36, .66f };
		const Finish claret{ { .174f, .008f, .028f }, 36, .62f };
		const Finish soot{ { .075f, .023f, .027f }, 32, .7f };
		const auto bell = []( float x ) { return expf( -x * x ); };
		auto ease = []( float t ) {
			t = std::clamp( t, 0.f, 1.f );
			return t * t * ( 3 - 2 * t );
		};
		// Arched scallops have their own seam. Project edging onto the same
		// sampling path as the cloth, including the train dragging behind.
		const auto robe = []( float a, float v ) {
			float h = 1 - v, sa = sinf( a ), ca = cosf( a );
			float fold = 14 * a + 1.36f * v + .57f * sinf( 5 * a - 4 * v ) + .44f * sinf( 3 * a + 3 * v );
			float width = 25 + 17 * h * h + 6 * h * h * h + 5 * v * v * v + ( 1.4f + 2.2f * h ) * cosf( fold ) +
						  1.3f * sinf( 2 * fold + .45f );
			float hem = 1.9f - 1.65f * sinf( 7 * a + 1.7f ) + 1.2f * ( 1 - cosf( fold ) );
			return p( -6 - 13 * h * h * h + .78f * width * ca, width * sa, v * 136 + h * hem );
		};
		part = 0;
		surface( 112, 17, mourning, [&]( float u, float v ) { return robe( u * turn, v ); } );
		for ( float edge : { .039f, .078f } ) {
			surface( 112, 1, edge < .05f ? ochre : ormolu, [&]( float u, float v ) {
				float a = u * turn;
				return robe( a, edge + .007f * v ) + .67f * p( cosf( a ), sinf( a ), 0 );
			} );
		}
		// Split velvet stole. It pulls in below the clasp and parts over the hem.
		for ( float s : { -1.f, 1.f } ) {
			auto stole = [&]( float u, float v ) {
				float a = s * ( .038f + .47f * ( 1 - v ) * ( 1 - v ) + .35f * u + .065f * sinf( v * 8 ) );
				float h = .065f + .21f * ( u - .5f ) * ( u - .5f ) + .018f * s;
				float lift = 2.8f + .98f * sinf( 8 * u + 3 * v );
				return robe( a, h + ( .87f - h ) * v ) + lift * p( cosf( a ), sinf( a ), 0 );
			};
			surface( 14, 19, claret, [&]( float u, float v ) { return stole( s < 0 ? 1 - u : u, v ); } );
			for ( float edge : { .042f, .92f } )
				surface( 1, 19, ormolu, [&]( float u, float v ) {
					return stole( edge + .049f * ( s < 0 ? 1 - u : u ), v ) + X * .54f;
				} );
		}
		const auto mantleStart = m.vertices.size();
		// Jet-encrusted mourning cape, wide broken silhouette above a cinched waist.
		const auto cape = []( float a, float v ) {
			float sa = sinf( a ), ca = cosf( a );
			float fold = 18 * a + 1.2f * sinf( 5 * a - 2 * v ) + .7f * v;
			float r = 52 - 32 * powf( v * v, 1.85f ) + 2.3f * sinf( fold ) + .9f * sinf( 2 * fold + .6f );
			float h = 75 + 27 * sa * sa + 6 * ca - 4 * cosf( 9 * a ) + 4 * sinf( 3 * a );
			return p( -5 + .715f * r * ca, r * sa, h + ( 154 - h ) * v );
		};
		surface( 126, 16, mourning, [&]( float u, float v ) { return cape( turn * u, v ); } );
		for ( float edge : { .017f, .07f, .148f } )
			surface( 126, 1,
					 edge < .05f  ? ormolu
					 : edge < .1f ? claret
								  : ochre,
					 [&]( float u, float v ) {
						 float a = turn * u;
						 return cape( a, edge + ( edge == .07f ? .06f : .018f ) * v ) +
								p( cosf( a ), sinf( a ), 0 ) * .49f;
					 } );
		for ( int i = 0; i < 36; i++ ) {
			float a = turn * i / 36;
			V3 hem = cape( a, 0 );
			stud( hem, 1.2f, ormolu );
			bead( hem, 3.5f + ( i % 4 == 0 ? 8 : 1.3f * sinf( i * 5.f ) ), jet );
		}
		for ( float s : { -1.f, 1.f } ) {
			for ( int row = 0; row < 2; row++ ) {
				V3 last = {};
				for ( int j = 0; j <= 16; j++ ) {
					float t = j / 16.f, a = s * t * 1.4f;
					float v = .60f + .04f * t - ( .33f - .15f * row ) * sinf( .5f * turn * t );
					auto here = cape( a, v ) + p( cosf( a ), sinf( a ), 0 ) * 1.28f;
					if ( j )
						rod( last, here, .65f, ochre, 5 );
					stud( here, j % 4 == 0 ? 1.86f : 1.13f, j % 4 == 0 ? ormolu : jet );
					last = here;
				}
			}
		}
		const V3 clasp = cape( 0, .6f ) + X * 3;
		ball( clasp, p( 4, 8, 11 ), ochre );
		ring( clasp + X * 3, X, 7, .87f, ormolu, 18 );
		ball( clasp + X * 4, p( 3, 5.6f, 6 ), seal );
		bead( clasp - Z * 10, 8, ormolu );

		const auto mantleEnd = m.vertices.size();
		// Old verdicts are still held in place by two shrunken hands. The
		// clavicles diverge round a wet vertical cleft below the court's mouth.
		const Finish hide{ p( .288f, .137f, .107f ), 39, .52f }, scarlet{ p( .175f, .027f, .042f ), 40, .225f },
			tendon{ p( .402f, .228f, .136f ), 39, .36f, 0, TissueSite::Tendon };

		// Model the seam as rolled, irregular flaps with tendons that
		// pull into the two recesses. Sample the same rim for the fingertips.
		const auto shrine = [&]( float y, float z ) {
			float h = ( z - 111 ) / 24;
			return p( 36.5f - 3.6f * h * h - .014f * y * y + .49f * sinf( .82f * z + .24f * y ) +
						  .35f * cosf( .93f * y + .37f * z ),
					  y, z );
		};
		const auto flap = [&]( float s, float w, float v ) {
			float a = w * 3.6f - .28f, z = 94 + 41 * v, r = 4.61f + .57f * sinf( .29f * z + 2 * s );
			float y = 2.27f + 8.4f * ( 1 - v ) * v + .98f * sinf( 11 * v + s ) + .34f * sinf( 29 * v - s );
			float furrow = .4f * sinf( 5 * a + 2 * sinf( z * .44f ) ) + .21f * cosf( 11 * a + .31f * z ) +
						   .065f * sinf( 26 * a + .8f * z ) -
						   .63f * bell( ( w - .3f - .14f * sinf( .54f * z ) ) / .095f );
			return shrine( s * ( y + r * ( 1 - cosf( a ) ) ), z ) +
				   X * ( ( 2.71f + furrow ) * sinf( a ) - 9.f * w * w * w );
		};
		surface( 64, 54, scarlet, [&]( float u, float v ) {
			float h = 2 * v - 1, y = ( 2 * u - 1 ) * ( 4 + 10 * ( 1 - h * h ) );
			auto q = shrine( y, 114 + 21 * h );
			return q - X * ( 5.8f * bell( y / 4.7f ) + .51f * sinf( 4 * y + h ) + .32f * sinf( 2.1f * q.z ) );
		} );
		const auto liningEnd = m.vertices.size();
		for ( float s : { -1.f, 1.f } ) {
			auto start = m.vertices.size();
			surface( 44, 90, hide, [&]( float u, float v ) { return flap( s, s > 0 ? u : 1 - u, v ); } );
			for ( auto i = start; i < m.vertices.size(); ++i ) {
				auto& vert = m.vertices[i];
				float w = float( ( i - start ) % 45 ) / 44;
				if ( s < 0 )
					w = 1 - w;
				float scar = ease( ( .39f - w + .054f * sinf( vert.p.z * 1.23f ) ) / .28f );
				vert.c.xyz *= ( p( 1, .86f, .74f ) - p( .22f, .68f, .57f ) * scar ) *
							  ( 1 - .62f * ease( ( w - .54f ) * 3.2f ) );
				vert.n.w -= .23f * scar;
			}
			for ( int i = 0; i < 7; i++ ) {
				float z = 97 + 4.91f * i + s * .72f;
				V3 inner = shrine( s * ( 1.76f + .95f * sinf( i ) ), z ) - X * 2.1f,
				   rim = shrine( s * 11, z + 3.2f );
				auto centre = flap( s, .39f, ( z - 94 ) / 41 );
				curve( inner, centre + X * 3.79f - Z * ( 2.42f + sinf( i ) ), rim - X * 3, 1.06f,
					   i % 2 ? hide : tendon, .53f, 16 );
				curve( inner + Z * .67f, centre + X * 3.5f - Z * 1.5f, rim - X * 2 + Z * .43f, .18f, scarlet,
					   .059f, 13 );
			}
			for ( int i = 0; i < 4; i++ ) {
				float bias = .15f * i;
				auto trace = [&]( float t ) {
					float v = .14f + .65f * t + .044f * sinf( i * 5.8f + t * 8 );
					float w = .13f + bias + .08f * sinf( 6 * t + s + i ) + .034f * sinf( t * 27 + i * 12 );
					return flap( s, w, v ) + X * .064f;
				};
				V3 last = trace( 0 );
				for ( int j = 1; j <= 34; j++ ) {
					auto site = trace( j / 34.f );
					float r = .104f + .077f * sinf( j * .084f + i );
					rod( last, site, r, i % 2 ? scarlet : tendon, 6 );
					last = site;
				}
			}
		}
		for ( auto i = mantleEnd; i < m.vertices.size(); ++i )
			m.vertices[i].uv.y = i < liningEnd ? -15.f : -13.f;
		for ( float s : { -1.f, 1.f } ) {
			// Wrist slips under the cape. The palm arches over the four roots.
			float level = s > 0 ? 108.f : 119.f;
			V3 wrist = p( 11, 39 * s, level - 12 ), palm = p( 36, 28 * s, level );
			auto hand = m.vertices.size();
			auto joint = [&]( float u, float v ) {
				float a = s * turn * u, h = 2 * v - 1, bulb = 1 - h * h;
				float crest = ease( ( v - .42f ) * 3.f ) *
							  ( .56f * cosf( 13 * a + .72f ) + .22f * sinf( 19 * a + v * 5 ) );
				float taper = 1 - .995f * ease( ( v - .79f ) / .21f );
				float broad = .54f + .46f * ease( v * 4 );
				return wrist + ( palm - wrist ) * ( v * ( 1.81f - .74f * v ) ) +
					   X * ( 4.36f * bulb + ( 3.47f + .89f * bulb + crest ) * cosf( a ) * taper ) +
					   p( 0, s * ( 2.9f * sinf( a ) * taper - 3.2f * ease( ( v - .8f ) / .2f ) ),
						  ( 10.17f + .83f * bulb ) * broad * sinf( a ) * taper - 1.19f * bulb );
			};
			surface( 64, 40, hide, joint );
			for ( auto i = hand; i < m.vertices.size(); i++ ) {
				auto& vert = m.vertices[i];
				vert.uv.y = -14;
				vert.c.xyz *= .66f + .43f * ease( ( vert.p.x - 19.f ) / 14 );
			}
			for ( int j = 0; j < 5; j++ ) {
				bool thumb = j == 4;
				float k = thumb ? -2.32f : ( j - 1.5f );
				float row = k * 4.1f + .46f * sinf( 3.61f * j + s );
				V3 root = palm + p( thumb ? -2.f : 0.f, thumb ? 6.f * s : 2.f * s, row - 1.08f );
				float base = thumb ? 2.43f : 1.95f - .156f * k;
				float targetV =
					( level + row * 1.32f - 1.35f + 1.38f * s + .84f * sinf( j * 2 + s ) - 94 ) / 41;
				float targetU = .341f + .098f * k * k + .061f * s + .042f * sinf( j * .66f + 2 * s );
				// The pad seats on the turned lip of the flesh, even as
				// load migrates from the bent wrist to the knuckles.
				V3 target = thumb ? p( 31, 20 * s, level - 6 ) : flap( s, targetU, targetV ) + X * .34f;
				float extend = s * ( root.y - target.y );
				auto path = [&]( float t ) {
					float b = t * ( 1 - t );
					return root + ( target - root ) * t +
						   p( ( thumb ? 16.4f : 21.4f + 9.8f * cosf( j * 1.64f + s ) ) * b +
								  .83f * bell( ( t - .44f ) / .103f ) + .47f * bell( ( t - .737f ) / .084f ),
							  -s * 3.f * b,
							  ( thumb ? -3.f : row * .29f + 1.42f * s ) * b + .49f * sinf( turn * t ) * s );
				};
				auto skin = [&]( float a, float t ) {
					float joint = bell( ( t - .41f ) / .084f ) + .87f * bell( ( t - .72f ) / .076f );
					float pad = bell( ( t - .88f ) / .08f );
					float fold = 0;
					for ( float crease : { .384f, .448f, .703f, .753f } )
						fold += bell( ( t - crease - .012f * cosf( a * 2 ) ) / .013f );
					float r = base *
							  ( 1.03f - .36f * t + .176f * joint + .07f * pad - .073f * fold +
								.023f * sinf( 11 * a + 4 * t ) ) *
							  ( 1 - .985f * ease( ( t - .916f ) / .093f ) );
					return path( t ) + p( r * cosf( a ) * .89f, s * .35f * r * cosf( a ), r * sinf( a ) );
				};
				auto digit = m.vertices.size();
				surface( 22, 46, hide, [&]( float u, float v ) { return skin( s * turn * u, v ); } );
				auto nail = [&]( float u, float t ) {
					float a = s * 2.27f * ( u - .5f ), over = std::max( 0.f, t - .58f );
					return skin( a, .777f + .206f * t - .026f * cosf( 3.14159f * t ) * a * a ) +
						   p( .1f + .22f * sinf( t * 3.14f ) - 1.24f * over * over + .044f * cosf( 28 * a ),
							  -s * over * 3.48f, .22f * over );
				};
				surface( 15, 13, { p( .452f, .33f, .21f ), 38, .25f }, nail );
				for ( float a : { .23f, .472f, .68f } ) {
					V3 at = skin( a, .05f );
					curve( wrist + Z * row * .53f, at + p( 5.f, 7 * s, -3.f ), skin( a, .31f ) - X * .32f,
						   .274f, a > .6f ? scarlet : tendon, .089f, 16 );
				}
				for ( auto i = digit; i < m.vertices.size(); ++i ) {
					auto& v = m.vertices[i];
					float t = ease( ( s * ( root.y - v.p.y ) + .56f ) / ( extend + 1.f ) );
					v.uv.x = thumb ? 0.f : ease( ( t - .33f ) / .52f );
					v.uv.z = 4.f * t * ( 1 - t ) * ( .72f + .28f * sinf( 1.13f * j + 1.74f ) );
					v.uv.y = 32 + j; // flexion order, independent of the coat
					if ( v.p.w == 39 ) {
						float groove = bell( ( t - .47f ) / .081f ) + bell( ( t - .847f ) / .089f );
						v.c.xyz *= p( 1.31f, .99f, .89f ) * ( 1 - .54f * groove );
					}
				}
			}
		}
		// Leave fixed metal on the post. Only the joined garment and exposed
		// tissue travel with the shrug, including the chains and the clasp.
		for ( auto i = mantleStart; i < mantleEnd; ++i ) {
			auto& v = m.vertices[i];
			if ( v.p.w != 37 )
				v.uv.y = -12;
		}

		// Deep cowl undercuts the chin and drapes behind the neck. The
		// capital of the hidden post bears the central axle and the aureole.
		taper( p( -12, 0, 100 ), p( -12, 0, 222 ), 8, 4, ochre );
		surface( 80, 16, mourning, []( float u, float v ) {
			float a = turn * u;
			float r = 32 + 6 * cosf( 3 * v ) - 18 * v * v * v + 1.65f * cosf( 15 * a + 3 * v );
			return p( -7 + .69f * r * cosf( a ), r * sinf( a ), 129 + 73 * v - 10 * cosf( a ) * ( 1 - v ) );
		} );
		rod( p( -17, 0, 222 ), p( 9, 0, 222 ), 5, iron, 12 );

		part = 4;
		// The painted shell survives over the bridge and frontal bone. Its
		// broken edges expose the shrunken face and the wet oral lining.
		// Section half-breadth, centre X and depth every 7 cm from the chin.
		auto silhouette = []( float z ) {
			constexpr V3 section[] = { { 3, 29, 3 },
									   { 14, 22, 14 },
									   { 20.9f, 17.7f, 18.3f },
									   { 22.3f, 15.7f, 21.1f },
									   { 27.2f, 14.6f, 23 },
									   { 27.4f, 13.8f, 23.4f },
									   { 25.7f, 12.6f, 24.5f },
									   { 26.4f, 11.8f, 25 },
									   { 25.3f, 10.5f, 24.8f },
									   { 20.7f, 9, 22.1f },
									   { 3, 8, 3 } };
			float t = ( z - 133 ) / 7;
			int i = std::clamp( int( t ), 0, 9 );
			t -= i;
			auto a = section[std::max( i - 1, 0 )], b = section[i], c = section[i + 1],
				 d = section[std::min( i + 2, 10 )];
			return b +
				   .5f * t *
					   ( ( c - a ) + t * ( ( 2 * a - 5 * b + 4 * c - d ) + t * ( 3 * ( b - c ) + d - a ) ) );
		};
		auto seam = [&]( float y ) {
			return 148.22f + .061f * y - .019f * y * y - .47f * bell( y / 1.58f ) +
				   .26f * bell( ( std::abs( y ) - 2.7f ) / 1.45f );
		};
		auto aperture = [&]( float y ) {
			float t = y / 9.4f;
			return ( 2.3f - .64f * t ) * ease( 1.07f - t * t );
		};
		// Keep the return of the upper lip still. The cheek and the cords
		// across the cleft follow the same graduated mandibular attachment.
		auto jawWeight = [&]( float y, float z ) {
			float edge = seam( std::clamp( y, -9.f, 9.f ) );
			float cheek = ease( ( std::abs( y ) - 6.5f ) / 11 );
			return ease( .5f + ( edge + 1.7f * cheek - z ) / ( 3.7f + 13 * cheek ) );
		};
		auto cleft = []( float s, float z ) {
			float t = z - 147;
			return 9.35f + ( .55f + .073f * s ) * t + .54f * sinf( .85f * t + s ) +
				   .31f * sinf( 2.17f * t + 2 * s ) + .11f * sinf( 5.21f * t );
		};
		auto splitWidth = [&]( float s, float z ) {
			return ( .59f + ( 1.43f + .64f * s ) * bell( ( z - 152 - s ) / 4.32f ) +
					 .34f * sinf( 1.64f * z + s ) ) *
				   ease( ( z - 144 ) / 3 ) * ease( ( 166 - z ) / 5 );
		};
		struct CastPoint {
			V3 point;
			Finish coat;
		};
		auto sculpt = [&]( float a, float z ) -> CastPoint {
			V3 r = silhouette( z );
			float ca = cosf( a ), y = r.x * sinf( a ), d = std::abs( y ), s = y < 0 ? -1.f : 1.f;
			float rim = ease( 3 * ca ), t = z - 155;
			float cut = .35f * sinf( 1.18f * y + 2.45f * t ) + .26f * sinf( 3.11f * y - .7f * t ) +
						.39f * cosf( .67f * y + sinf( t * 3.7f ) );
			// A collapsed temple interrupts the far contour above the knot.
			float loss = 2.65f * bell( ( a + 1.4f ) / .39f ) * bell( ( z - 187.4f ) / 3.9f );
			V3 point = p( r.y + r.z * ca, y, z ) - loss * p( ca, sinf( a ), 0 );
			Finish coat{ enamel.rgb, 38, .45f };
			if ( ca <= 0 ) {
				coat.rgb *= .52f;
				return { point, coat };
			}
			// Brow bosses, two empty orbits and a thin crushed bridge. The
			// zygoma turns into a narrow ridge above a deep buccal hollow.
			float frontal = bell( ( d - 10 ) / 8.9f ) * bell( ( z - 189 ) / 6 );
			float brow = bell( ( d - 10 ) / 9 ) * bell( ( z - 182.8f + .14f * d - s ) / 3.2f );
			float orbit = bell( ( d - 12.4f ) / 8.4f ) * bell( ( z - 171.5f ) / 6.65f );
			float arch = bell( ( d - 16 ) / 7 ) * bell( ( z - 157.3f - .33f * d + s ) / 3.15f );
			float hollow = bell( ( d - 15 ) / 6 ) * bell( ( z - 149.7f - .23f * d ) / 6.1f );
			float ramus = bell( ( d - 18.8f ) / 3.8f ) * bell( ( z - 147 ) / 4.5f );
			float furrow =
				bell( ( d - 2.8f - .22f * ( z - 184 ) - .27f * cut ) / .73f ) * bell( ( z - 184.5f ) / 3.5f );
			float x = 2.06f * frontal + 3.4f * brow - 6.2f * orbit + 4.67f * arch - 4.14f * hollow +
					  2.8f * ramus - 1.22f * furrow;
			// Tip, alar roll, columella and oblique nostril vaults. Let the
			// alar crease continue towards the mouth and die at the corner.
			float bridge = bell( ( y - .39f * sinf( t * .33f ) ) / 3.65f ) * bell( ( z - 165 ) / 9.5f );
			float tip = bell( ( y - .3f ) / 3.52f ) * bell( ( z - 159.2f ) / 2.77f );
			float ala = bell( ( d - 4.63f ) / 2.06f ) * bell( ( z - 157.3f + s * .26f ) / 2.1f );
			float hole = bell( ( d - 3.7f ) / 1.35f ) *
						 bell( ( z - 156.45f + .18f * s + .18f * ( d - 3.4f ) * ( d - 3.4f ) ) / .75f );
			float fold = bell( ( d - 7.05f + .4f * t + .021f * t * t ) / .85f ) * bell( ( t + 1.35f ) / 5 );
			x += 8.6f * bridge + 6.24f * tip + 4.55f * ala - 4.7f * hole - 1.68f * fold +
				 3.38f * bell( y / 1.4f ) * bell( ( z - 156.5f ) / 1.55f ) +
				 .83f * bell( ( d - 1.55f + t * .18f ) / .93f ) * bell( ( z - 153.9f ) / 2.48f );
			// Paired lower pads have an undercut above a divided chin.
			// The lip turns all the way back into the mouth in this mesh.
			float gap = z - seam( y ), e = std::abs( gap ) - aperture( y );
			float lipEnd = ease( ( 10.43f - d ) / 3.5f ), low = gap < 0 ? 1.f : 0.f;
			float thickness = .78f + .39f * low + .32f * bell( ( d - 2 ) / 2 );
			float pad = bell( ( e - .92f ) / thickness ) * lipEnd;
			float margin = ease( ( 2.5f + .19f * low - e + .24f * cut ) / .66f ) * lipEnd;
			float well = ease( ( .29f - e ) / .89f ) * ease( ( 10.4f - d ) / 1.92f );
			float chin = bell( ( d - 2.4f ) / 5.5f ) * bell( ( z - 137.65f ) / 3.24f );
			float shelf = bell( ( z - 142.12f + .12f * d ) / 1.27f ) * bell( y / 6.35f );
			float flute = sinf( 5.12f * y + .76f * sinf( y * 2 ) - .17f * y * e );
			x += 1.82f * bell( y / 8.51f ) * bell( ( z - 148.4f ) / 6.2f ) +
				 ( 2.35f + .31f * low + .12f * flute ) * pad - 11.7f * well + 2.28f * chin - 1.62f * shelf;
			// A broad split on one side, a narrower repaired one opposite.
			// Oxide and wet tissue sit below the chipped white ground.
			float delta = d - cleft( s, z ), width = splitWidth( s, z );
			float split = ease( ( width - std::abs( delta ) + .32f ) / .9f ) * ease( width * 4 );
			float flake = bell( ( std::abs( delta ) - width - .46f ) / .61f ) * ease( width * 3 );
			float twig = bell( ( d - 14.2f - .83f * ( 153 - z ) - .42f * cut ) / .44f ) *
						 bell( ( z - 151 ) / 3.75f ) * ( s > 0 ? 1.f : .35f );
			// A branched fracture climbs from under the binding, with the
			// attached plate sitting proud of the eroded high forehead.
			float splitY = 12.3f - .67f * ( z - 186 ) + 1.03f * sinf( z * .73f ) + .19f * cut;
			float crack = bell( ( y - splitY ) / ( .85f + 1.09f * bell( ( z - 190 ) / 2.01f ) ) ) *
						  ease( ( z - 178 ) / 5 ) * ease( ( 201 - z ) / 4 );
			float branch = bell( ( y - 8.8f - 1.04f * ( z - 191 ) + .21f * cut ) / .76f ) *
						   bell( ( z - 194.53f ) / 4.33f );
			float scar = std::max( crack, branch );
			x += ( .83f + .45f * cut ) * flake - ( 5.6f + .52f * cut ) * split * ( 1 - well ) - .92f * twig -
				 2.65f * scar + cut * ( .074f + .26f * hollow + .24f * scar );
			point.x += rim * x;
			float live = ease( ( 165.3f - z + .48f * cut + 1.5f * sinf( y * .49f ) ) / 9 ) *
						 ease( ( 20.9f - d + cut ) / 2.6f ) * ( 1 - .82f * chin );
			live = std::max( live, std::max( margin, split ) ) * rim;
			// Weathering follows the hollows. Keep the warm lip separate
			// from the colder, poorly supplied plane under each cheekbone.
			float oxide = std::min( 1.f, scar + .71f * twig + .58f * flake );
			V3 flesh =
				p( .54f, .284f, .20f ) + p( .069f, .084f, .063f ) * cut - p( .232f, .123f, .057f ) * hollow;
			V3 pigment = coat.rgb + p( .064f, .052f, .034f ) * cut + p( .075f, .071f, .065f ) * arch;
			pigment += live * ( flesh - pigment );
			pigment += margin * ( p( .367f + .047f * flute, .073f, .062f ) - pigment );
			pigment += oxide * ( p( .212f, .069f, .026f ) - pigment );
			pigment += split * ( p( .229f, .019f, .027f ) - pigment );
			pigment += well * ( .34f * soot.rgb - pigment );
			float shadow = .82f * orbit + .26f * hollow + .52f * fold + .94f * hole + .31f * shelf +
						   .43f * scar + .48f * split + .24f * well + .26f * furrow +
						   .52f * bell( ( z - 166.4f - .14f * y ) / 3.6f );
			coat.rgb = pigment * ( .52f + .48f * rim ) * ( 1 - std::min( .965f, shadow ) );
			coat.kind = rim > .45f && std::max( { well, split, hole } ) > .34f ? 40.f
						: live > .43f										   ? 39.f
																			   : 38.f;
			coat.rough = .46f + .14f * oxide - .12f * live - .12f * margin - .11f * split;
			return { point, coat };
		};

		// Sample each site once. Spend the small intervals on the lip return,
		// nostrils and splits. Use neighbours in the final mesh for normals.
		constexpr int columns = 240, rows = 201;
		const auto head = uint32_t( m.vertices.size() );
		for ( int j = 0; j <= rows; ++j ) {
			float z = j <= 12	 ? 133 + j * .75f
					  : j <= 104 ? 142 + ( j - 12 ) * .25f
					  : j <= 116 ? 165 + ( j - 104 ) * 1.25f
								 : 180 + ( j - 116 ) * ( 23.f / 85 );
			for ( int i = 0; i < columns; ++i ) {
				float k = i - columns * .5f, d = std::abs( k );
				float a =
					d <= 96 ? k * .0125f : std::copysign( 1.2f + ( d - 96 ) * ( turn * .5f - 1.2f ) / 24, k );
				auto site = sculpt( a, z );
				uint32_t index = pin( site.point, X, site.coat );
				m.vertices[index].uv.z = jawWeight( site.point.y, z );
				auto next = i + 1 == columns ? index + 1 - columns : index + 1;
				if ( j )
					connect( index - columns, next - columns, next, index );
			}
		}
		for ( int j = 0; j <= rows; ++j )
			for ( int i = 0; i < columns; ++i ) {
				auto k = head + j * columns + i;
				V3 across = m.vertices[i + 1 == columns ? k + 1 - columns : k + 1].p.xyz -
							m.vertices[i ? k - 1 : k + columns - 1].p.xyz;
				V3 up = m.vertices[j < rows ? k + columns : k].p.xyz - m.vertices[j ? k - columns : k].p.xyz;
				m.vertices[k].n.xyz = unit( cross( across, up ) );
			}
		// Caps share perimeter indices and therefore the actual section.
		for ( int j : { 0, rows } ) {
			auto hub = pin( j ? p( 8, 0, 203 ) : p( 29, 0, 133 ), j ? Z : -Z, { enamel.rgb, 38, .5f } );
			m.vertices[hub].uv.z = j ? 0.f : 1.f;
			for ( int i = 0; i < columns; ++i ) {
				auto k = head + j * columns;
				auto h = k + ( i + 1 ) % columns;
				tri( hub, j ? k + i : h, j ? h : k + i );
			}
		}

		auto facePoint = [&]( float y, float z ) {
			float a = asinf( std::clamp( y / silhouette( z ).x, -.998f, .998f ) );
			return sculpt( a, z ).point;
		};
		auto attach = [&]( size_t first ) {
			for ( auto k = first; k < m.vertices.size(); ++k ) {
				auto& vertex = m.vertices[k];
				vertex.uv.z = jawWeight( vertex.p.y, vertex.p.z );
			}
		};
		// Work the enamel into thin overlapping lips. Each island has an
		// eroded underside, top ground, a broken edge and its own occlusion.
		for ( int i = 0; i < 42; i++ ) {
			float z = 180.9f + 19.f * ( i + .35f ) / 42.f;
			float s = i % 2 ? 1.f : -1.f;
			float y = 12.3f - .67f * ( z - 186 ) + 1.03f * sinf( z * .73f ) +
					  s * ( 1.01f + 1.76f * bell( ( z - 190 ) / 1.72f ) + .47f * sinf( i * 7.2f ) );
			float len = .53f + .47f * cosf( i * .68f ) + .13f, reach = .71f + .65f * sinf( i * 4.17f ) + .43f;
			V3 ground = facePoint( y, z );
			auto section = [&]( float u, float v ) {
				float a = u * turn, d = ( 2 * v - 1 ) * len, h = .6f + .38f * sinf( 3.14159f * v );
				float chip = reach * h * ( .72f + .64f * cosf( a ) ) + .13f * sinf( 11 * v + 3 * a );
				V3 rim = facePoint( y + s * chip - .48f * d, z + d + .15f * sinf( 6 * v ) );
				float t = sinf( a );
				return rim + X * ( h * ( .69f * t - .41f * chip + .28f ) - .32f * bell( ( v - .02f ) / .113f ) -
								   .51f * bell( ( v - .97f ) / .11f ) );
			};
			auto at = m.vertices.size();
			surface( 12, 8, { enamel.rgb, 38, .52f }, section );
			for ( auto j = at; j < m.vertices.size(); j++ ) {
				auto& v = m.vertices[j];
				float sun = ease( ( v.p.x - ground.x + .19f ) * .91f );
				v.c.xyz *= p( .42f, .22f, .15f ) + sun * p( .73f, .79f, .73f );
			}
		}
		for ( float s : { -1.f, 1.f } ) {
			// Stipple satellites of the broken shell out over the coronal seam.
			for ( int j = 0; j < 16; j++ ) {
				float y = s * ( 6.4f + j * .74f ), z = 182.1f + 6.75f * bell( ( j - 8.f ) / 6.f ) + s * .96f;
				float length = 1.29f + .68f * sinf( j * 7.4f + s );
				auto start = facePoint( y, z );
				auto last = facePoint( y + .81f * s, z + length );
				auto mid = facePoint( y + .34f * s, z + length * .45f );
				curve( start - X * .08f, mid + X * .51f, last - X * .19f, .124f,
					   { p( .39f, .226f, .136f ), 38, .6f }, .037f, 6 );
			}
		}

		// Incisors follow the maxillary arch. The crown turns inward at the
		// cutting edge. Each root disappears into the dark upper return.
		for ( float s : { -1.f, 1.f } ) {
			for ( int i = 0; i < 3; ++i ) {
				float centre = s * ( i == 0 ? 1.32f : i == 1 ? 3.72f : 5.86f );
				float width = i == 0 ? 1.31f : 1.07f;
				float bottom = seam( centre ) + .18f + .15f * s + .15f * i;
				auto first = m.vertices.size();
				surface( 16, 9, { p( .58f, .431f, .264f ), 38, .27f }, [&]( float u, float v ) {
					float q = u * turn, sy = sinf( q ), cx = cosf( q );
					float rounded = .39f + .61f * ease( v * 5.8f );
					float side = sy * ( 1.37f - .37f * sy * sy );
					float y = centre + width * side * rounded * ( 1 - .17f * v * v ) + .18f * s * v;
					float chip = s > 0 && i == 1 ? .93f * ease( ( side + .25f ) * 2 ) : 0.f;
					float z = bottom + 3.8f * v + ( 1 - v ) * ( chip + .18f * side * side + .07f * sy );
					float arch = 34.19f - .074f * y * y + .44f * sinf( v * 3.13f );
					return p( arch + rounded * cx * ( 1.47f - .46f * cx * cx ), y, z );
				} );
				const uint32_t tip = uint32_t( first );
				V3 tipCentre = ( m.vertices[tip].p.xyz + m.vertices[tip + 8].p.xyz ) * .5f;
				auto cap = pin( tipCentre - .055f * Z, -Z, { p( .51f, .41f, .31f ), 38, .29f } );
				for ( uint32_t k = tip; k < tip + 16; ++k )
					tri( cap, k + 1, k );
				for ( auto k = first; k < m.vertices.size(); ++k ) {
					auto& v = m.vertices[k];
					v.uv.y = 54;
					float stain = ease( ( v.p.z - bottom - .21f ) * .47f );
					v.c.xyz *= ( 1 - .71f * stain ) * ( .55f + .45f * std::max( v.n.x, 0.f ) );
				}
			}
		}
		// A deep, grooved tongue, the wet line below it and two filaments
		// at the open corner. All are attached in the lower jaw's frame.
		const Finish lining{ { .165f, .018f, .024f }, 40, .18f };
		const Finish wet{ { .392f, .112f, .083f }, 40, .12f };
		auto tongue = m.vertices.size();
		surface( 38, 11, lining, [&]( float u, float v ) {
			float y = 13 * u - 6.5f;
			return p( 29.2f + 3.38f * cosf( ( v - .35f ) * 3.77f ) - .58f * bell( y / .63f ) - .12f * y * y -
						  2.6f * ease( ( v - .8f ) * 5 ),
					  y, 143.7f + 3.56f * v - .064f * y * y + .16f * sinf( 2 * y ) );
		} );
		for ( auto k = tongue; k < m.vertices.size(); ++k )
			m.vertices[k].uv.z = 1;
		auto saliva = m.vertices.size();
		surface( 52, 5, wet, [&]( float u, float v ) {
			float y = 13 * u - 7;
			float z = seam( y ) - aperture( y ) - .44f + .23f * v;
			return facePoint( y, z ) + X * ( .07f + .21f * sinf( .5f * turn * v ) );
		} );
		for ( float y : { -6.12f, -5.77f } ) {
			auto a = facePoint( y, seam( y ) - aperture( y ) - .14f );
			auto b = facePoint( y + .12f, seam( y + .12f ) + aperture( y + .12f ) + .16f );
			curve( a - .19f * X, .5f * ( a + b ) - .69f * X + .11f * Y, b - .26f * X, y < -6 ? .13f : .067f,
				   wet, .041f, 7 );
		}
		attach( saliva );

		for ( float s : { -1.f, 1.f } ) {
			// Tension across the split fans out towards the cheekbone.
			// Fibres retract into the incision at two different depths.
			auto tie = [&]( float z, float offset ) {
				return facePoint( s * ( cleft( s, z ) + offset * splitWidth( s, z ) ), z );
			};
			auto tissue = m.vertices.size();
			for ( int i = 0; i < ( s > 0 ? 7 : 4 ); ++i ) {
				float z = 148.76f + 1.19f * i + .27f * cosf( 2.1f * i );
				V3 a = tie( z + .43f, -.98f ), b = tie( z - .48f - .15f * i, 1.02f );
				V3 mid = .5f * ( a + b ) - X * ( 1.68f + .56f * sinf( 2 * i ) ) - .49f * Z;
				curve( a - .42f * X, mid, b - .38f * X, i == 3 ? .48f : .26f,
					   { p( .341f, .066f, .041f ), 39, .36f }, .16f, 8 );
				curve( a - .22f * X, mid + .38f * X - .18f * Z, b - .26f * X, .12f, wet, .057f, 7 );
			}
			// Glistening inner margin on the lower edge of the tear.
			surface( 5, 54, lining, [&]( float u, float v ) {
				float z = 147 + 12 * v;
				return tie( z, .72f + .31f * ( s > 0 ? u : 1 - u ) ) +
					   X * ( .53f * sinf( u * turn * .5f ) - .07f );
			} );
			attach( tissue );
			// Flattened old staples bridge only the skull-fixed ends. Their
			// legs turn through the broken ground at both attachment sites.
			for ( float z : { 158.7f, 162.5f } ) {
				if ( s > 0 && z > 161 )
					continue;
				V3 left = facePoint( s * ( cleft( s, z + .85f ) - 2.26f ), z + .85f );
				V3 right = facePoint( s * ( cleft( s, z - .91f ) + 2.38f ), z - .91f );
				surface( 8, 10, ormolu, [&]( float u, float v ) {
					float q = turn * u;
					V3 base = left + ( right - left ) * v +
							  X * ( 1.04f + .32f * sinf( 3.14f * v ) -
									2.68f * ( bell( v / .135f ) + bell( ( 1 - v ) / .135f ) ) );
					return base + p( .26f * cosf( q ), -.18f * sinf( q ), -s * .44f * sinf( q ) );
				} );
				for ( V3 root : { left, right } )
					ball( root + .18f * X, p( .41f, .72f, .67f ), ochre, 8, 5 );
			}
		}

		// Three overlapping windings, pulled tight at the left temple.
		// A continuous UV chart in centimetres runs along each warp.
		auto linen = [&]( int nu, int nv, float length, float width, V3 rgb, auto sample ) {
			auto first = m.vertices.size();
			surface( nu, nv, { rgb, 37, .68f }, sample );
			for ( int j = 0; j <= nv; ++j )
				for ( int i = 0; i <= nu; ++i ) {
					auto& vertex = m.vertices[first + ( nu + 1 ) * j + i];
					float along = length * i / nu, across = width * j / nv;
					vertex.uv.x = along;
					vertex.uv.y = across;
					float fold = sinf( .34f * along + across * .92f + sinf( .45f * across ) );
					float stain = bell( ( along - .54f * length ) / 9 ) *
								  bell( ( across - .2f * width + .4f * fold ) / 2.7f );
					vertex.c.xyz *= ( .94f + .085f * fold - .44f * stain );
				}
		};
		auto binding = [&]( int layer, float a, float v ) {
			float sa = sinf( a ), ca = cosf( a );
			float gather = bell( ( sa + 1 ) / .24f ) * bell( ( ca - .19f ) / .46f );
			float lower = 165.37f + 3.53f * sa - .59f * cosf( 2 * a ) + .87f * sinf( 3 * a + .43f );
			float offset = layer == 0	? 0.f
						   : layer == 1 ? 2.17f + 2.6f * sinf( a - .48f )
										: 7.2f - 3.92f * sinf( a + .27f );
			float span = layer == 0 ? 16.8f : layer == 1 ? 9.32f : 7.98f;
			float z = lower + offset + v * span + .51f * sinf( a * 5 + v * 2 + layer ) +
					  .091f * sinf( 28 * a - v * 3 ) + .32f * cosf( 9 * a - 5 * v );
			z += gather * ( 171 - z ) * .43f;
			float ridge = ( layer ? 14.3f : 22.4f ) * v + 1.78f * cosf( 3 * a + v ) +
						  1.12f * sinf( 5 * a - 4 * v ) + layer;
			float pleat = ( .29f + .49f * gather ) * cosf( ridge ) + .11f * sinf( 2 * ridge ) +
						  .26f * sinf( 6 * a + 4 * v ) + .17f * cosf( 11 * a - v );
			float roll = .26f * ( bell( ( v - .06f ) / .063f ) + bell( ( v - .936f ) / .063f ) );
			float lift = 1.31f * layer + pleat + roll;
			float bridge = ca > 0 ? bell( sa / .261f ) * ( 2.6f + 6.07f * ease( ( 178 - z ) / 14 ) ) : 0.f;
			return p( 4.68f + ( 36.87f + lift ) * ca + bridge, ( 34.12f + lift ) * sa, z );
		};
		for ( int layer = 0; layer < 3; ++layer ) {
			V3 dye = layer == 0	  ? p( .131f, .015f, .024f )
					 : layer == 1 ? p( .327f, .028f, .033f )
								  : p( .245f, .015f, .034f );
			float width = layer == 0 ? 16.8f : layer == 1 ? 9.32f : 7.98f;
			linen( 128, layer ? 16 : 22, 223, width, dye,
				   [&]( float u, float v ) { return binding( layer, turn * ( u - .5f ), v ); } );
			for ( float edge : { 0.f, 1.f } ) {
				// The selvage rolls into the previous layer. The innermost
				// lining continues behind the brow and down into the cowl.
				linen( 128, 4, 223, layer ? 1.73f : 11.f, dye * .46f, [&]( float u, float v ) {
					float a = turn * ( u - .5f ), h = edge ? v : 1 - v;
					float depth = .54f * h + ( layer ? 1.23f : 13.6f ) * h * h * h;
					return binding( layer, a, edge ) - depth * p( cosf( a ), sinf( a ), 0 ) +
						   Z * ( ( edge ? 1.f : -1.f ) * ( .29f * sinf( 4 * h ) - 1.17f * h * h ) );
				} );
			}
		}
		// Faded thread pierces the outer fold. A pulled loop and a missing
		// run beside it break up the line on the lit side of the face.
		const Finish thread{ { .495f, .226f, .125f }, 32, .73f };
		for ( int i = -21; i <= 23; ++i ) {
			if ( i == 8 || i == 9 || i == -14 )
				continue;
			float a = .062f * i + .007f * sinf( 2.5f * i );
			float edge = .076f + .011f * cosf( 3.6f * i );
			V3 radial = p( cosf( a ), sinf( a ), 0 );
			auto start = binding( 2, a, edge ), end = binding( 2, a + .029f, edge + .062f );
			V3 high = binding( 2, a + .014f, edge + .031f ) + radial * .63f;
			if ( i == 7 ) {
				high += 1.05f * radial - 2.86f * Z;
				end = binding( 2, a + .126f, edge );
			}
			curve( start - .19f * radial, high, end - .18f * radial, .122f, thread, .096f, 5 );
		}
		const V3 knot = binding( 2, -1.36f, .33f );
		for ( float s : { -1.f, 1.f } ) {
			V3 dye = s > 0 ? p( .261f, .019f, .034f ) : p( .132f, .011f, .022f );
			// A folded bight wraps across the gathered roots of the tails.
			linen( 28, 13, 26, 8, dye, [&]( float u, float v ) {
				float q = -s * ( u - .5f ) * 4.05f, w = v - .5f;
				float r = 5.21f - .64f * cosf( 11 * w + 2 * u ) - .45f * sinf( 6 * v - 2 * q );
				return knot + p( 5.43f * sinf( q ) + 5.65f * w, 1.06f - r * cosf( q ),
								 s * ( 5.03f * sinf( q ) - 6.91f * w ) );
			} );
			float length = 58 + 9 * s;
			auto tail = [&]( float h, float v ) {
				float w = v - .5f, theta = .58f + s * ( .78f * sinf( h * 4.6f ) + h );
				float width = w * ( 7.15f + 6.29f * ease( 3.1f * h ) );
				float pinch = ( .77f + .41f * h ) * sinf( 15.7f * w - 2.42f * h ) + .41f * sinf( 26 * w + h );
				float rag =
					( 9 * std::abs( w + .13f ) - 1.47f * sinf( 23 * v ) + .63f * cosf( v * 53 ) ) * h * h * h;
				return knot +
					   p( s * ( 2.21f + 9 * h ) + 4.31f * sinf( 6 * h + s ) + width * cosf( theta ) -
							  pinch * sinf( theta ),
						  -17 * h - 7.92f * sinf( 3.65f * h ) + width * sinf( theta ) + pinch * cosf( theta ),
						  -length * h + rag );
			};
			linen( 32, 24, length, 13, dye, tail );
			for ( float edge : { 0.f, 1.f } )
				linen( 32, 3, length, .63f, dye * .68f, [&]( float u, float v ) {
					float h = edge ? 1 - v : v;
					return tail( u, edge + ( edge ? -.065f : .065f ) * h ) + Y * ( .27f * sinf( 2.8f * h ) );
				} );
			for ( int j = 0; j < 15; ++j ) {
				float v = ( j + .5f ) / 15;
				V3 start = tail( 1, v );
				curve( start, start + p( .81f * cosf( 4 * j ), .8f * sinf( 5 * j ), -1.9f ),
					   start + p( 1.14f * sinf( j ), .58f * cosf( j ), -3.2f - 2.26f * sinf( 3.72f * j ) ),
					   .115f, { dye, 32, .8f }, .039f, 5 );
			}
		}

		part = 0;
		// The aureole is a pierced gallery behind the moving beam. Every
		// surviving lancet has a root, including the one with the broken arch.
		const V3 halo = p( -20, 0, 214 );
		ring( halo, X, 44, 1.81f, ochre, 48 );
		ring( halo + X * 1.5f, X, 44, .79f, ormolu, 48 );
		ring( halo, X, 38, 1.08f, verdigris, 48 );
		for ( float s : { -1.f, 1.f } )
			curve( p( -12, 0, 222 ), p( -28, s * 33, 228 ), halo + Y * s * 44, 2.8f, ochre, 1.4f );
		for ( int i = -5; i <= 5; i++ ) {
			float a = .318f * i;
			V3 up = Z * cosf( a ) + Y * sinf( a ), side = Y * cosf( a ) - Z * sinf( a );
			float h = i % 2 == 0 ? 60 : 54;
			auto root = halo + up * 44, cusp = halo + up * h;
			rod( halo + up * 38, root, 1.31f, ochre, 6 );
			stud( root + X * 1.35f, 1.69f, ormolu );
			for ( float s : { -1.f, 1.f } ) {
				auto base = root + side * s * 6;
				auto tip = i == 3 && s > 0 ? base + up * 4 : cusp;
				curve( base, base + up * 6, tip, 1.23f, ormolu, .64f, 6 );
				curve( halo + up * 38, root + side * 5 * s, base, .79f, ochre, .55f, 4 );
			}
			if ( i != 3 ) {
				taper( cusp - up * 3, cusp + up * 1.5f, 1.13f, 2.27f, ochre, 6 );
				taper( cusp + up * 1.5f, cusp + up * ( i % 2 == 0 ? 10 : 5 ), 2.27f, .21f, ormolu, 6 );
			}
		}
		// The central pin and two trussed arms share the beam transform.
		part = 1;
		auto hub = Z * 222;
		rod( hub - 6 * X, hub + 8 * X, 10, iron, 18 );
		ring( hub + X * 8, X, 9.1f, 1.23f, ormolu );
		ball( hub + X * 9, p( 4, 6, 6 ), seal );
		for ( float s : { -1.f, 1.f } ) {
			part = 1;
			const auto hook = p( 0, 102 * s, 222 + 14 * s );
			auto rail = [&]( float t, float row ) {
				float z = ( row < 0 ? -1 : 1 ) * ( 2 + 4.8f * sinf( .5f * turn * t ) + 4 * ( 1 - t ) );
				return hub + ( hook - hub ) * t + Z * z;
			};
			for ( float row : { -1.f, 1.f } ) {
				for ( int j = 0; j < 9; j++ ) {
					auto a = rail( j / 9.f, row ), b = rail( ( j + 1 ) / 9.f, row );
					rod( a, b, 1.8f, ochre, 7 );
					rod( a + X * 1.7f, b + X * 1.7f, .64f, ormolu, 5 );
					if ( j % 2 == ( row < 0 ? 0 : 1 ) )
						curve( a, ( a + b ) * .5f + Z * ( row * 3 ), rail( ( j + 1 ) / 9.f, -row ), 1.58f,
							   verdigris, 1.1f, 5 );
					else
						stud( a + X * 1.97f, 1.44f, ormolu );
				}
			}
			rod( hook - X * 5, hook + X * 6, 4.2f, iron, 10 );
			stud( hook + X * 6, 2.28f, ormolu );
			// The front of each three-point sling remains open to the gaze.
			// Hook and chain anchor are shared landmarks in PlayerPoseTest.
			part = s < 0 ? 2 : 3;
			auto pan = hook - Z * ( 108 - 11 * s );
			ring( hook, X, 6, 1.58f, ormolu, 14 );
			rod( hook - Z * 6, hook - Z * 11, 1.81f, ochre );
			for ( int i = 0; i < 3; i++ ) {
				float a = turn * ( i + .5f ) / 3;
				auto foot = pan + p( cosf( a ) * 30, sinf( a ) * 30, 0 );
				auto apex = hook - Z * 10;
				rod( foot, apex, .94f, ochre, 7 );
				rod( foot + X * .91f, apex + X * .91f, .39f, ormolu, 5 );
				for ( float t : { .03f, .21f, .78f } )
					stud( foot + ( apex - foot ) * t, 1.76f, ormolu );
				taper( foot, foot + ( apex - foot ) * .14f, 2.63f, .82f, verdigris, 7 );
			}
			// Lobed bowl pulled into an ogee finial, with a turned inner lip.
			surface( 60, 8, ochre, [&]( float u, float v ) {
				float a = u * turn;
				float r =
					4 + 25 * v * v * ( 3 - 2 * v ) + 2 * v + 1.7f * cosf( 12 * a ) * sinf( turn * .5f * v );
				return pan + p( r * cosf( a ), r * sinf( a ), 19 * ( v - 1 ) );
			} );
			circle( pan, Z, 30, jet, 28 );
			ring( pan, Z, 31, 1.68f, ormolu, 32 );
			ring( pan - Z * 2.8f, Z, 29, .91f, verdigris, 32 );
			for ( int i = 0; i < 12; i++ ) {
				float a = i * turn / 12;
				V3 ray = p( cosf( a ), sinf( a ), 0 );
				curve( pan - Z * 16 + ray * 7, pan - Z * 9 + ray * 31, pan + ray * 31, .64f, ormolu, .94f, 4 );
			}
			taper( pan - Z * 24, pan - Z * 16, 2, 8, ormolu );
			bead( pan - Z * 24, 8, seal );

			// A glazed eye looks through a pinched almond aperture. Its lid
			// and vault sit on the rim, inside the two forward suspensions.
			V3 centre = pan + p( 9, 0, 10 );
			ball( centre - X * 6, p( 12, 17, 12 ), bottle, 15, 9 );
			auto lens = [&]( float u, float v ) {
				float y = 2 * u - 1, span = 1 + 7.6f * sinf( turn * .5f * u );
				float z = span * v + 1.4f * y * s;
				return centre + p( 5 + ( 1 - y * y ) * ( 7 - 4 * v * v ), 17 * y, z );
			};
			surface( 22, 10, enamel, [&]( float u, float v ) { return lens( u, 2 * v - 1 ); } );
			for ( float lid : { -1.f, 1.f } ) {
				surface( 22, 4, ochre, [&]( float u, float v ) {
					float w = lid < 0 ? 1 - v : v;
					return lens( u, lid ) + p( 1.4f - 6 * w, 0, lid * w * ( 4 + 3 * sinf( u * turn * .5f ) ) );
				} );
				for ( int i = 0; i < 10; i++ )
					rod( lens( i * .1f, lid ) + X, lens( ( i + 1 ) * .1f, lid ) + X, .79f, ormolu, 6 );
			}
			const size_t irisStart = m.vertices.size();
			V3 iris = centre + X * 11.7f - Y * 1.4f * s;
			ball( iris, p( 1.93f, 6.8f, 6.8f ), jet, 16, 7 );
			ball( iris + X * .53f, p( 2.1f, 5.6f, 5.6f ), s < 0 ? rose : mint, 16, 8 );
			ball( iris + X * 1.36f, p( 1.72f, 2.96f, 4.56f ), jet, 12, 7 );
			stud( iris + p( 3, 1.78f, 2.14f ), .92f, pearl );
			for ( size_t k = irisStart; k < m.vertices.size(); ++k )
				m.vertices[k].uv.y = 53.f;
			for ( float flank : { -1.f, 1.f } ) {
				auto corner = lens( flank < 0 ? 0 : 1, 0 );
				curve( pan + p( 11, flank * 21, 0 ), corner + Y * 3 * flank, corner + X, 1.86f, verdigris, 1.5f,
					   5 );
				curve( corner, p( 1, flank * 11, 24 ) + pan, pan + Z * 27, 1.49f, ormolu, .89f, 6 );
			}
			stud( pan + Z * 27, 2.12f, seal );
		}
		part = 0;
	}

	// Theatre
	void overture() {
		// A deaf organist. The stops have grown through his face, the ears
		// are hollow, and the two manuals have taken the place of his jaws.
		const auto first = m.vertices.size();
		constexpr Finish ash{ V3{ .46f, .303f, .235f }, 39, .528f };
		constexpr Finish wax{ V3{ .696f, .478f, .301f }, 39, .398f };
		constexpr Finish bruise{ V3{ .247f, .082f, .101f }, 39, .485f };
		constexpr Finish sinew{ V3{ .456f, .096f, .074f }, 39, .449f, 0, TissueSite::Tendon };
		constexpr Finish throat{ V3{ .206f, .018f, .042f }, 40, .206f };
		constexpr Finish claret{ V3{ .358f, .034f, .049f }, 40, .235f };
		constexpr Finish cord{ V3{ .827f, .528f, .369f }, 40, .193f };
		constexpr Finish blood{ V3{ .117f, .009f, .022f }, 40, .226f };
		constexpr Finish vein{ V3{ .062f, .051f, .102f }, 39, .441f, 0, TissueSite::Vessel };
		constexpr Finish ivory{ V3{ .727f, .626f, .456f }, 38, .287f };
		constexpr Finish dentine{ V3{ .511f, .308f, .154f }, 38, .49f };
		constexpr Finish ebony{ V3{ .021f, .017f, .028f }, 35, .232f };
		constexpr Finish lead{ V3{ .217f, .247f, .268f }, 33, .484f };
		constexpr Finish tarnish{ V3{ .129f, .26f, .208f }, 33, .491f };
		constexpr Finish amber{ V3{ .951f, .39f, .053f }, 34, .196f, .65f };
		constexpr Finish plumage{ V3{ .058f, .029f, .049f }, 37, .625f };
		auto sq = []( float x ) { return x * x; };
		auto bump = [&]( float x ) { return expf( -sq( x ) ); };
		auto bell = []( float t ) { return sinf( turn * .5f * t ); };
		auto arch = [&]( float t ) { return sq( bell( t ) ); };
		auto bevel = []( float t ) { return t / sqrtf( .086f + .914f * t * t ); };
		auto mix = []( V3 a, V3 b, float t ) { return a + ( b - a ) * t; };
		auto cubic = [&]( V3 a, V3 b, V3 c, V3 d, float t ) {
			return mix( mix( mix( a, b, t ), mix( b, c, t ), t ), mix( mix( b, c, t ), mix( c, d, t ), t ), t );
		};
		// Elliptic sections with a raised longitudinal ridge. Keep the
		// broad dimension normal to the sight line on the long bends.
		const auto band = [&]( auto line, V3 pole, float r0, float belly, float r1, float depth, Finish f,
							   int rings, int sides ) {
			surface( sides, rings, f, [&]( float u, float t ) {
				V3 z = unit( line( t + .002f ) - line( t - .002f ) );
				V3 y = unit( cross( z, pole ) ), x = cross( y, z );
				const float a = u * turn, r = r0 + ( r1 - r0 ) * t + belly * bell( t );
				float keel = .097f * cosf( 3 * a + 2.1f * t ) + .022f * sinf( 6 * a - 9 * t );
				return line( t ) + r * ( 1 + keel ) * ( depth * x * cosf( a ) + y * sinf( a ) );
			} );
		};
		const auto ligament = [&]( V3 a, V3 b, V3 c, V3 d, float r0, float swell, float r1, Finish f,
								   int n = 12, int sides = 9 ) {
			// The spinal processes leave the midline along X. Transport
			// these planar sections around Y to keep an orthogonal normal.
			const V3 guide = ( a.y == b.y && b.y == c.y && c.y == d.y ) ? Y : X;
			band( [&]( float t ) { return cubic( a, b, c, d, t ); }, guide, r0, swell, r1, .83f, f, n, sides );
		};
		part = 0;

		// Split pedal board. A bony hock folds back into the flanks.
		// The eight brass shoes sit on their own flat soles.
		for ( float s : { -1.f, 1.f } ) {
			const auto shin = [&]( float a, float t ) {
				float muscle = bump( ( t - .59f ) * 6 ), ankle = bump( ( t - .21f ) * 11 );
				float r = 8.8f + 5.8f * muscle + 2.1f * ankle + 5.5f * sq( 1 - t ) + 3.8f * t;
				r += ( .71f + .82f * muscle ) * cosf( 4 * a + 3 * s * t ) + .41f * sinf( 7 * a - 2 * t );
				return V3{ -10 + 6 * s - 17 * sinf( turn * t ) + 1.06f * r * cosf( a ),
						   s * ( 46 + 18 * sq( bell( t ) ) - 9 * t ) + r * sinf( a ), 6 + ( 80 + 5 * s ) * t };
			};
			surface( 28, 27, ash, [&]( float u, float v ) { return shin( turn * u, v ); } );
			const V3 foot{ -10 + 6 * s, s * 46, 7 };
			taper( foot - 7 * Z, foot + Z, 16.9f, 15.3f, lead, 20 );
			ring( foot - 4 * Z, Z, 16.42f, .82f, brass, 20 );
			for ( int i = 0; i < 4; ++i ) {
				float k = i - 1.5f;
				const V3 toe{ 23 + 2 * s - 3 * k * k - 3 * k, ( 46 + 8 * k ) * s, 0 };
				taper( toe, toe + 2.65f * Z, 3.47f, 3.76f, brass, 12 );
				auto root = shin( k * .49f * s, .177f );
				band(
					[&]( float t ) {
						return cubic( toe + 2.6f * Z, toe - 6 * X + Z * 14, root - Z * 12, root - X * 3, t );
					},
					Y, 3.21f, .22f, 3.31f, .94f, i % 2 ? tarnish : dentine, 12, 10 );
				curve( toe + Z * 2.5f + X * 2, toe + Z * 12, toe + Z * 10 - 7 * X, .57f, gilt, 1.19f, 6 );
				band(
					[&]( float t ) {
						return shin( s * ( .49f * k - .92f * t + .107f * sinf( 6 * t ) ), .15f + .59f * t );
					},
					X, .46f, 1.03f, .62f, .78f, i % 2 ? sinew : wax, 14, 7 );
			}
			for ( int i = 0; i < 3; ++i ) {
				float z = .28f + .037f * i;
				band( [&]( float t ) { return shin( turn * t, z + .016f * sinf( turn * t ) ); }, Z, .92f, 0,
					  .92f, .87f, i == 1 ? lead : gilt, 22, 6 );
			}
			const V3 knee = shin( 0, .625f );
			ligament( knee - Z * 13, knee + X * 4 - Z * 2, knee + X * 4 + Z * 10, shin( 0, .8f ), 1.4f, 6.f,
					  2.1f, ivory );
			ligament( foot, foot - X * 63 + 26 * Z, knee - 21 * X - 28 * Z, shin( turn * .5f, .68f ), 3.5f, 3,
					  2.2f, sinew );
		}

		// Folded, bruised leather between the hocks. Each pleat has a
		// long slope and a short return. The vertebrae bite into its back.
		const auto lung = [&]( float a, float t ) {
			const float fold = turn * ( 8 * t + .126f * sinf( 2 * a + 4 * t ) );
			float r = 1 + .083f * ( cosf( fold ) - .323f * sinf( 2 * fold ) );
			r += .012f * cosf( 13 * a + 3 * t ) + .016f * sinf( 6 * a - 6 * t );
			// Dish the front wall behind the open throat.
			float hollow = 27 * bump( ( t - .82f ) / .35f ) * sq( .5f + .5f * cosf( a ) );
			return V3{ -14 + ( 20 + 12 * bell( t ) ) * r * cosf( a ) - hollow,
					   ( 31 + 18 * bell( t ) + 14 * t ) * r * sinf( a ),
					   42 + 98 * t + ( 8 - 5 * t ) * sq( cosf( a ) ) - 3 * sinf( a ) };
		};
		surface( 54, 58, plumage, [&]( float u, float t ) { return lung( turn * u, t ); } );
		for ( float z : { 0.f, 1.f } )
			surface( 54, 2, ebony, [&]( float u, float v ) {
				return mix( lung( ( 2 * z - 1 ) * turn * u, z ), V3{ -14, 0, 62 + 65 * z }, .995f * v );
			} );
		for ( int i = 0; i < 9; ++i ) {
			const float t = .054f + .109f * i;
			const auto spine = lung( turn * .5f, t );
			ligament( spine + 5 * X - 6 * Z, spine - 12 * X - Z * 6, spine - 8 * X + Z * 2,
					  spine + X * 6 + Z * 9, 3.f, 4.5f, 3.f, ivory, 9, 9 );
			for ( float s : { -1.f, 1.f } ) {
				const V3 start = spine + X * 2 + Y * ( 4 * s );
				const V3 end = lung( s * ( .36f + .127f * i ), t - .035f );
				const auto rib = [&]( float x ) {
					return cubic( start, V3{ -58, ( 41 + i ) * s, start.z + 13 },
								  V3{ 18, ( 75 + i ) * s, end.z - 21 }, end, x );
				};
				Finish osseous = dentine;
				osseous.site = TissueSite::Bone;
				band( rib, Z, 3.2f, .49f, 1.15f, 1.26f, i % 3 ? osseous : brass, 18, 9 );
				band( [&]( float u ) { return rib( u ) + 2.2f * Z; }, Z, .91f, .27f, .37f, .92f,
					  i % 3 ? sinew : tarnish, 14, 6 );
			}
		}

		// Each cup has a through opening. Across the section the cuticle
		// rolls in at the helix, flattens into the translucent bowl and
		// thickens again around the auditory canal. The two lobes sag unevenly.
		for ( float s : { -1.f, 1.f } ) {
			const auto pinna = [&]( float a, float r, float depth ) {
				float tip = sinf( a ), out = cosf( a ), tilt = .85f * tip + .28f * out;
				float scallop = 1 + .043f * cosf( 5 * a + s ) - .028f * sinf( 8 * a ) +
								.014f * cosf( 15 * a + s ) + .027f * sinf( 3 * a );
				float notch = bump( 13 * ( a - 1.02f ) ) + bump( 22 * ( a - 1.21f ) );
				float size = r * ( 1 + ( scallop - 1 ) * r - .148f * r * r * notch );
				return V3{ 8 + depth + size * ( 8 * out + 7 * tip - 5 * sinf( 2 * a ) ) - 4 * s,
						   s * ( 68 + size * ( 32 * out + 19 * tip + 6 * sq( tip ) + 4 * tip * out ) ),
						   157 + 4 * s + size * ( 63 * tip + ( 13 + 11 * s ) * tilt - 4 * out ) };
			};
			auto shell = [&]( float a, float b ) {
				const float r = .594f + .411f * cosf( b );
				const float d = ( 6.1f + 1.8f * sinf( 3 * a - b ) ) * sinf( b ) +
								8 * bump( ( r - .865f ) * 9 ) - 3 * bump( ( r - .61f ) * 9 );
				return pinna( a, r, d );
			};
			surface( 72, 34, s < 0 ? bruise : ash,
					 [&]( float u, float v ) { return shell( u * turn, ( s > 0 ? 1.f : -1.f ) * turn * v ); } );
			const auto helix = [&]( float t ) { return pinna( turn * t, .938f, 9 + sinf( 2 * turn * t ) ); };
			band( helix, X, 3.42f, 1.04f, 3.42f, 1.15f, wax, 64, 10 );
			band(
				[&]( float t ) {
					float a = -1.89f + 5.13f * t;
					return shell( a, 1.96f + .35f * sinf( 8 * t ) ) + X * 1.1f;
				},
				X, 1.28f, 2.26f, 1.45f, 1.23f, sinew, 38, 9 );
			const auto notch = pinna( .47f, .516f, 6 );
			ligament( notch, notch + Z * 13, pinna( 1.42f, .57f, 10 ), pinna( 1.9f, .82f, 11 ), 2.6f, 1.17f,
					  1.26f, ash );
			// Branches follow the folds, winding into the old brass ear wires.
			for ( int i = 0; i < 8; ++i ) {
				const float offset = .49f * i - 1.38f - .11f * s;
				auto capillary = [&]( float t, float fork ) {
					float a = offset + .31f * sinf( 3.8f * t ) + .027f * sinf( 17 * t ) + fork;
					return shell( a, 2.02f - 1.48f * t ) + X * .34f;
				};
				band( [&]( float t ) { return capillary( t, 0 ); }, X, .69f, -.09f, .21f, .71f,
					  i % 3 ? blood : vein, 11, 6 );
				curve( capillary( .48f, 0 ), capillary( .53f, .072f ) + 4 * X, capillary( .84f, .18f ), .32f,
					   i % 3 ? blood : vein, .091f, 6 );
			}
			// A calcified jaw brace transfers the weight of each sound cup
			// into the knee. Space stays open between the two bearing struts.
			const V3 seat = lung( s * turn * .25f, .47f ), root = pinna( 2.57f, .86f, .7f );
			ligament( seat, V3{ -28, 95 * s, 71 }, V3{ -31, 73 * s, 193 }, root, 10, -3, 9, dentine, 24, 12 );
			ligament( seat, V3{ 27, 75 * s, 92 }, pinna( 4.3f, .87f, 11 ), pinna( 3.36f, .73f, 7 ), 9, -1,
					  6.25f, ash, 20, 11 );
			ligament( lung( 1.23f * s, .53f ), V3{ 16, 94 * s, 61 }, pinna( 5.3f, .77f, 26 ),
					  pinna( 5.71f, .9f, 10 ), 4, -1.6f, 2.85f, gilt, 18, 9 );
			for ( int i = 0; i < 3; ++i ) {
				const float u = .842f + .043f * i;
				const V3 post = helix( u );
				const V3 drop = post - ( 23.f + 7 * i + 8 * s ) * Z;
				ring( post, Y, 5.7f, 1.08f, brass, 13 );
				curve( post - 5 * Z, mix( post, drop, .4f ) + X * 3, drop, .61f, brass, .4f, 7 );
				taper( drop + 3 * Z, drop - 5 * Z, 1, 2.21f, i % 2 ? tarnish : gilt, 8 );
				ball( drop - Z * 5, V3{ 1.85f, 1.85f, 2.55f }, i == 1 ? amber : pearl, 8, 5 );
			}
		}

		// Hollow reeds with a dark bore and a broken rolled edge. Their
		// gilded labia run out to points like the cusps of the vocal folds.
		constexpr float crown[] = { 297, 271, 248, 225, 246, 277, 239, 220, 252, 286, 313 };
		for ( int j = -5; j <= 5; ++j ) {
			const int rank = std::abs( j ) % 4;
			const V3 seat{ -9, 11.6f * j, 144 };
			const float length = crown[j + 5] - seat.z;
			const float offset = 2.73f * j, s = j < 0 ? -1.f : 1.f;
			const auto axis = [&]( float t ) {
				// Use absolute rise below the rim so the shorter pipes
				// cannot splay into the neighbouring rank as it recoils.
				float flare = std::abs( j ) == 5 ? 5.78f : std::abs( j ) == 4 ? 2.8f : 0.f;
				float split =
					j * ( 3.92f * ( 1 - expf( -.00019f * sq( t * length ) ) ) + flare * sq( sq( t ) ) );
				return seat + V3{ -55 * t + t * ( 6 * sinf( offset ) + 22 * sq( t ) ),
								  split + .54f * t * sinf( 6.37f * t + offset ), t * length };
			};
			const auto reed = [&]( float a, float t, float relief ) {
				float lip = bump( ( 1 - t ) * 12 );
				float r = 3.84f + 1.14f * t + 1.81f * lip + .218f * sinf( 4 * a + t * 5 + offset ) + relief;
				float chip = 6.4f * sq( sq( sq( .5f + .5f * sinf( 3 * a + offset ) ) ) );
				float cut = 11 * cosf( a + .41f + offset ) + 2.33f * sinf( 7 * a + j ) - chip;
				return axis( t ) + V3{ 1.12f * r * cosf( a ), r * sinf( a ), t * t * t * cut };
			};
			// A sliding shank sits inside each ribbed wind chest. The cap
			// centre travels with the rank and lies exactly on the Y axle.
			part = 0;
			taper( seat - 60 * Z, seat - Z * 7, 4.05f, 5.38f, lead, 12 );
			for ( float h : { 8.f, 14.f, 23.f } )
				ring( seat - h * Z, Z, 4.94f, .78f, h == 8 ? gilt : brass, 12 );
			part = rank + 1;
			taper( seat, seat - 27 * Z, 3.93f, 2.12f, lead, 12 );
			surface( 22, 22, j % 3 ? lead : brass, [&]( float u, float t ) { return reed( turn * u, t, 0 ); } );
			surface( 22, 5, ebony,
					 [&]( float u, float t ) { return reed( -turn * u, .767f + .233f * t, -1 ); } );
			surface( 22, 2, dentine, [&]( float u, float v ) { return reed( turn * u, 1, -v ); } );
			surface( 22, 1, voids, [&]( float u, float t ) {
				return mix( reed( turn * u, .767f, -1 ), axis( .767f ) - 1.5f * Z, t * .996f );
			} );
			for ( float t : { .391f, .894f } )
				band( [&]( float u ) { return reed( turn * u, t, .4f ); }, Z, .94f, 0, .94f, 1.22f,
					  t < .5f ? tarnish : gilt, 18, 6 );
			band( [&]( float t ) { return reed( 1.6f * s + .86f * sinf( t * 8 + offset ), t * .902f, .17f ); },
				  X, 1.68f, .29f, .17f, .81f, j % 2 ? sinew : ash, 21, 7 );
			for ( int k = 0; k < 3; ++k ) {
				const float h = .21f + k * .089f;
				band( [&]( float u ) { return reed( turn * u, h + .016f * sinf( turn * u + offset ), .52f ); },
					  Z, .87f, 0, .87f, 1.67f, bruise, 14, 6 );
			}
			const auto lip = [&]( float u, float t, float depth ) {
				float a = .827f * u * ( 1 - .94f * t * t );
				return reed( a, .568f + t * .244f, depth );
			};
			surface( 10, 6, gilt, [&]( float u, float t ) { return lip( 2 * u - 1, t, .331f ); } );
			surface( 10, 2, voids,
					 [&]( float u, float t ) { return lip( 2 * u - 1, .128f * t - .118f, .382f ); } );
			for ( float w : { -1.f, 1.f } )
				band( [&]( float t ) { return lip( w, 1.12f * t - .12f, .458f ); }, X, .517f, .062f, .21f,
					  1.05f, brass, 8, 6 );
			curve( lip( -1, -.12f, .52f ), lip( 0, -.23f, 1.4f ), lip( 1, -.12f, .52f ), .7f, gilt, .71f, 6 );
		}

		// The paired white folds occupy a deep triangular cleft. The
		// vestibular folds lie higher, wrapping back under the epiglottis.
		// Leave darkness behind the opening even at the widest separation.
		part = 0;
		auto cleft = [&]( float a, float r, float x ) {
			const float y = cosf( a ), h = sinf( a );
			return V3{ x - 1.96f * h + .72f * sinf( 3 * a ),
					   r * ( 1.7f + ( 11.7f - 6.7f * h ) * y ) + 1.46f * h,
					   127 + r * ( 20.5f * h + 1.85f * y - 2.1f * y * y ) };
		};
		auto gullet = [&]( float a, float t ) {
			float h = sinf( a ), y = cosf( a );
			V3 p = mix( cleft( a, .85f, 15 ), V3{ 20.5f + 3 * h, 59 * y, 124 + 62 * h - 3.6f * y }, t );
			float fold = .5f + .5f * sinf( 18 * a + 1.21f * sinf( 6 * a + 3 * t ) - 2 * t );
			p.x += bell( t ) *
				   ( 4.19f * sq( fold ) + 2.74f * sinf( 18 * t - 4 * h ) + 6.44f * sq( y ) - 1.2f * h );
			return p;
		};
		surface( 108, 26, throat, [&]( float u, float v ) { return gullet( turn * u, 1 - v ); } );
		surface( 56, 11, blood,
				 [&]( float u, float v ) { return cleft( turn * u, .85f - .23f * v, 15 - 10 * v ); } );
		surface( 56, 2, voids, [&]( float u, float v ) {
			return mix( cleft( turn * u, .62f, 5 ), V3{ 4, 0, 125 }, v * .996f );
		} );
		// The rear of the cup closes around the wind chest.
		const auto shoulder = []( float a ) { return V3{ -23, 47 * cosf( a ), 112 + 25 * sinf( a ) }; };
		surface( 60, 7, bruise, [&]( float u, float t ) {
			float a = turn * u;
			return mix( shoulder( a ), gullet( a, 1 ), t );
		} );
		surface( 60, 2, bruise, [&]( float u, float t ) {
			return mix( shoulder( -turn * u ), V3{ -26, 0, 114 }, t * .997f );
		} );
		ligament( V3{ -11, -59, 107 }, V3{ -28, -26, 88 }, V3{ -27, 26, 90 }, V3{ -11, 59, 107 }, 5, 3, 5,
				  dentine, 20, 10 );
		for ( float s : { -1.f, 1.f } ) {
			auto fold = [&]( float t ) {
				return cubic( V3{ 17, 12 * s, 111 - s }, V3{ 23, 10 * s, 117 }, V3{ 19, 6 * s, 138 },
							  V3{ 18, 1 + 2.48f * s, 148 }, t );
			};
			band( fold, X, 2.13f, 1.14f, 1.43f, 1.18f, cord, 20, 12 );
			band( [&]( float t ) { return fold( t ) + Y * s * ( 6 - 2 * t ) + 2 * X; }, X, 3.11f, 1.7f, 2.37f,
				  .908f, claret, 17, 10 );
			band( [&]( float t ) { return fold( t ) + 1.7f * X - Y * s * ( 1.2f + 1.26f * bell( t ) ); }, X,
				  .46f, .084f, .36f, .97f, amber, 17, 6 );
			ligament( V3{ 21, 12 * s, 111 }, V3{ 26, 21 * s, 91 }, V3{ 26, 46 * s, 113 }, V3{ 22, 43 * s, 134 },
					  4, 2.61f, 3, claret, 18, 10 );
			for ( int i = 0; i < 8; ++i ) {
				float a = -.96f + i * .259f;
				if ( s < 0 )
					a = turn * .5f - a;
				band(
					[&]( float t ) { return gullet( a + .02f * sinf( 8 * t ), .034f + .71f * t ) + X * .34f; },
					Z, .47f, .68f, .25f, .71f, i % 3 ? claret : blood, 11, 6 );
			}
		}
		ligament( V3{ 21, -22, 136 }, V3{ 25, -16, 152 }, V3{ 26, 14, 162 }, V3{ 19, 25, 138 }, 3, 3.81f, 3.16f,
				  claret, 21, 10 );
		// A wet, upturned tongue with a central groove and raised papillae.
		auto tongue = [&]( float u, float v ) {
			float a = turn * u, t = cosf( a ), h = sinf( a );
			float width = 5 + 15 * bell( .133f + .858f * v );
			float ridge = 3.82f * h - 1.41f * bump( t * 5 ) + .49f * sinf( 17 * t + 4 * v );
			return V3{ 17 + 20 * v + 4 * sq( h ) * v, 3 + width * t - 4 * sq( v ),
					   93 + 9 * v + 6 * arch( v ) + ridge * ( 1 - .86f * sq( v ) ) };
		};
		surface( 38, 19, claret, tongue );
		surface( 38, 3, claret,
				 [&]( float u, float v ) { return mix( tongue( u, 1 ), V3{ 41, -1, 102 }, v * .997f ); } );
		for ( int i = 0; i < 6; ++i )
			for ( int j = 0; j < 10; ++j ) {
				float v = .21f + .117f * i + .019f * sinf( 7.f * j );
				float u = .063f + .041f * j + .009f * ( i % 2 );
				auto q = tongue( u, v );
				ball( q, V3{ .82f, .613f, .615f } * ( 1 + .29f * sinf( i + j * 4.f ) ), j % 3 ? throat : sinew,
					  6, 4 );
			}

		// Two manuals. Grow each ivory key out of a scalloped gum pocket.
		// A chip changes the edge, bevel and colour below it. The short
		// ebony accidentals nest behind the broad incisors in twos and threes.
		for ( float s : { -1.f, 1.f } ) {
			part = s > 0 ? 1 : 4;
			auto bite = [&]( float k ) {
				return V3{ 53 - 22 * k * k + 1.86f * k, 48 * k,
						   135 + 3.5f * k + s * ( 24.8f - 16.2f * k * k ) };
			};
			for ( float w : { -1.f, 1.f } ) {
				const V3 seat{ -9, ( s > 0 ? 46.4f : 34.8f ) * w, 144 };
				ligament( seat, seat + V3{ 14, 3 * w, -2 * s }, V3{ 24, 58 * w, 131 + 17 * s },
						  bite( w ) - 4 * X, 4.8f, 3.22f, 6.11f, dentine, 15, 11 );
				ligament( seat + X * 3, V3{ 16, 63 * w, 147 + 9 * s }, bite( .9f * w ) + Y * 14 * w,
						  bite( .81f * w ), 2.34f, 3.64f, 3.81f, sinew, 16, 10 );
			}
			auto gum = [&]( float k, float a ) {
				const float socket = .88f * cosf( 8 * turn * k ) + .41f * sinf( 13 * turn * k + s );
				const float r = 6.41f + socket + .411f * cosf( 3 * a + 2 * k );
				return bite( k ) +
					   V3{ r * cosf( a ) - 2.8f, 3.6f * k * cosf( a ), 1.1f * r * sinf( a ) + s * 3.6f };
			};
			surface( 18, 104, claret, [&]( float u, float t ) { return gum( 2 * t - 1, -turn * u ); } );
			for ( int row = 0; row < 2; ++row ) {
				band(
					[&]( float t ) {
						float k = 2 * t - 1;
						return gum( k, s * ( .33f + row * .578f + .116f * sinf( 49 * k ) ) ) + .62f * X;
					},
					X, .67f, .49f, .61f, .81f, row ? sinew : throat, 78, 7 );
			}
			for ( int i = -7; i <= 7; ++i ) {
				const float k = i * .125f, rare = sinf( 7.41f * i + s * 2.94f );
				const auto socket = bite( k );
				const bool broken = ( s > 0 ? i == 3 || i == -6 : i == -4 );
				const float length = ( 17.3f - 10.1f * sq( k ) + 1.18f * rare ) * ( broken ? .49f : 1.f );
				const V3 out = unit( V3{ 1, .77f * k, 0 } ), side = cross( Z, out );
				auto key = [&]( float a, float t ) {
					float x = bevel( cosf( a ) ), y = bevel( sinf( a ) );
					float chip = bump( 3 * ( y - .68f * rare ) ) * ( broken ? 1.67f : .93f + .74f * rare );
					float edge =
						.77f * y * rare + .42f * sinf( 7 * a + i ) + ( broken ? .65f * sinf( 3 * a ) : 0 );
					float finish = sq( t );
					float r = .818f + .183f * sinf( t * 2.18f ) - .093f * sq( sq( finish ) );
					return socket + out * ( 3.02f * x * r + 2.4f * bell( t ) + 1.07f * t ) +
						   side * ( ( 2.92f + .8f * sq( k ) ) * y * r + rare * .39f * t ) -
						   s * Z * ( t * length - 2.6f - ( edge + chip ) * finish );
				};
				surface( 16, 9, ivory, [&]( float u, float v ) { return key( -s * turn * u, v ); } );
				const V3 crownCentre = socket + out - s * Z * ( length - 3 );
				surface( 16, 2, broken ? dentine : ivory, [&]( float u, float v ) {
					return mix( key( -s * turn * u, 1 ), crownCentre, v * .997f );
				} );
				if ( i < 7 && ( i + 7 ) % 7 != 2 && ( i + 7 ) % 7 != 6 ) {
					const V3 start = bite( k + .0625f ) + X * 4.6f + Z * s * 2;
					const V3 end = start - s * Z * ( 7.56f - 2.83f * sq( k ) ) + out * 2.2f;
					band( [&]( float t ) { return mix( start, end, t ); }, X, 1.72f, -.28f, 1.35f, 1.04f, ebony,
						  6, 9 );
					ball( end, V3{ 1.37f, 1.39f, 1.02f }, ebony, 9, 5 );
				}
				// Short radial folds fork as they leave the neck of a tooth.
				for ( float h : { -1.f, 1.f } ) {
					const auto gap = gum( k + .063f * h, .06f * s );
					curve( gap, gap + X * 2.93f + s * Z * 4, gum( k + .089f * h, s * .971f ), .46f,
						   i % 3 ? blood : vein, .165f, 6 );
				}
			}
			// The upper lip stretches into a collapsed nasal bridge between
			// two excavated orbits. Below, the chin splits into two pendulous
			// pads. The rear of each jaw rolls under into the red gum.
			const auto mask = [&]( float k, float t ) {
				auto root = bite( k );
				const float ridge = bell( t );
				const float height = s > 0 ? 43 - 8 * sq( k ) : 36 - 7 * sq( k );
				float x = root.x - 3.5f + 11.51f * ridge - ( 25 - 14 * sq( k ) ) * sq( t );
				const float y = root.y * ( 1 + .117f * ridge - .117f * t * t * t );
				const float z = root.z + s * ( 3 + height * t + 1.7f * ridge * sinf( 4 * k ) );
				const float split = std::abs( k ) - .389f;
				if ( s > 0 ) {
					x -= 11.18f * bump( split * 4.91f ) * bump( ( t - .361f ) * 4.91f );
					x += 6.33f * bump( k * 7 ) * bump( ( t - .19f ) * 4.7f );
					x += 5 * bump( split * 3.4f ) * bump( ( t - .638f + .125f * k ) * 9 );
					x -= 3.4f * bump( ( std::abs( k ) - .18f - .54f * t ) * 19 ) * bump( ( t - .156f ) * 7 );
					x += 1.1f * sinf( 71 * t + 2 * cosf( 14 * k ) ) * bump( ( t - .79f ) * 7 );
				} else {
					x += ( 5.23f - 6.7f * bump( k * 7 ) ) * bump( ( t - .42f ) * 4 );
					x -= 3.27f * bump( 13 * t - 2.38f + 1.25f * sq( k ) );
					x += 1.09f * cosf( 28 * k + sinf( 7 * t ) ) * ridge;
				}
				x += 1.37f * sinf( 53 * k + 4.9f * t ) * bump( ( t - .072f ) * 7 );
				return V3{ x, y, z };
			};
			surface( 94, 36, ash, [&]( float u, float t ) { return mask( s * ( 2 * u - 1 ), t ); } );
			const auto marrow = [&]( float k, float t ) {
				const auto q = mask( k, t );
				return V3{ 15 - 4.3f * k * k + 1.09f * sinf( 4 * k + 6 * t ), q.y, q.z - s * 4 * t };
			};
			surface( 32, 10, bruise, [&]( float u, float t ) { return marrow( -s * ( 2 * u - 1 ), t ); } );
			for ( float h : { -1.f, 1.f } ) {
				surface( 24, 4, sinew, [&]( float u, float v ) {
					float t = .5f - s * h * ( u - .5f );
					return mix( mask( h, t ), marrow( h, t ), v );
				} );
				surface( 48, 4, h > 0 ? wax : throat, [&]( float u, float v ) {
					float t = ( 1 + h ) * .5f, k = s * h * ( 2 * u - 1 );
					return mix( mask( k, t ), marrow( k, t ), v );
				} );
				// Thin, radiating superficial vessels bifurcate over a
				// diagonal cheek fold and disappear into the side of the jaw.
				for ( int i = 0; i < 6; ++i ) {
					const auto vessel = [&]( float t, float y ) {
						const float k =
							.946f - t * ( .214f + .21f * sinf( i * 1.4f ) ) + .031f * sinf( 13 * t + i ) + y;
						return mask( h * k, .16f + .12f * i - .14f * t + .068f * sinf( 5 * t - i ) ) + X * .27f;
					};
					band( [&]( float t ) { return vessel( t, 0 ); }, X, .66f, -.14f, .089f, .72f,
						  i % 3 ? blood : vein, 12, 6 );
					curve( vessel( .35f, 0 ), vessel( .51f, -.071f ) + X * 1.41f, vessel( .78f, -.137f ), .26f,
						   i % 3 ? blood : vein, .078f, 6 );
				}
				ligament( mask( .75f * h, .12f ), mask( .92f * h, .58f ) + 4.5f * X,
						  mask( .89f * h, .94f ) + 9 * X, marrow( .55f * h, 1 ), 2.1f, 2.58f, 3.11f, dentine,
						  17, 10 );
			}
			if ( s < 0 ) {
				for ( int i = -19; i <= 19; ++i ) {
					float k = i * .042f, step = sinf( 7.69f * i );
					V3 at = mask( k, .591f + .08f * step );
					curve( at - .48f * X, at + V3{ 8, 2 * k, -7 + 2 * step },
						   at + V3{ 3, 7 * k + step, -15 - 6 * step }, .45f + .16f * step,
						   i % 4 ? ebony : dentine, .065f, 6 );
				}
				continue;
			}
			// Amber glass caught behind two wet canthi, one opened farther
			// than the other. The limbus darkens before the enamel turns away.
			for ( float side : { -1.f, 1.f } ) {
				const auto seat = mask( .389f * side, .364f );
				const V3 centre = seat + X * 4.7f;
				const auto canthus = [&]( float a, float r, float depth ) {
					float y = cosf( a ), z = sinf( a );
					return centre +
						   V3{ depth - 4.7f * r * r * y * y - side * y * 2.7f, 11 * r * y,
							   r * ( 2.74f * y * side + ( 4.62f + .85f * side ) * z * ( 1 - .29f * y * y ) ) };
				};
				const auto orbit = [&]( float a, float t ) {
					float r = .815f + t * .826f;
					float d = 6.42f + 2.36f * sinf( 4.3f * t ) - 1.68f * sinf( 11.4f * t + .47f );
					return canthus( a, r, d );
				};
				surface( 40, 12, bruise, [&]( float u, float t ) { return orbit( turn * u, 1 - t ); } );
				band( [&]( float t ) { return canthus( turn * t, .812f, 6.06f ); }, X, .816f, .23f, .816f, .88f,
					  claret, 34, 7 );
				band( [&]( float t ) { return canthus( turn * t * .5f, 1.58f, 6 ); }, X, 1.14f, 2.43f, 1.12f,
					  1.3f, wax, 22, 10 );
				ball( centre, V3{ 6.79f, 9.61f, 6.5f }, cord, 24, 13 );
				const auto eye = [&]( float a, float r ) {
					float y = r * cosf( a ), z = r * sinf( a );
					return centre +
						   V3{ 7.77f - 1.64f * r * r, 4.07f * y - side * .71f, 4.24f * z + .42f * side };
				};
				surface( 28, 4, ebony, [&]( float u, float t ) { return eye( turn * u, 1 - .35f * t ); } );
				surface( 28, 5, amber, [&]( float u, float t ) { return eye( turn * u, .657f - .418f * t ); } );
				for ( int i = 0; i < 16; ++i ) {
					float a = turn * i / 16;
					const auto q = eye( a, .27f );
					curve( q, eye( a + .14f, .44f ) + .219f * X, eye( a, .63f ), .071f, i % 3 ? brass : gilt,
						   .139f, 3 );
				}
				ball( eye( 0, 0 ), V3{ .21f, 1.68f, 1.01f }, jet, 12, 6 );
				stud( eye( 2.11f, .467f ) + X * .31f, .39f, pearl );
				const auto nostril = mask( side * .084f, .147f );
				ligament( nostril - Z * 3, nostril + X * 3 - Y * side, nostril + X * 1.2f + Z * 3,
						  nostril - X * 3 + Z * 5, .84f, 1.03f, .53f, ebony, 10, 7 );
			}
		}

		// Paint from the bind position. Old brass leaves cold stains in the
		// creases. The exposed edges lose their pigment, the vessels under
		// the ears branch toward the high ridge. Anchors never breathe.
		for ( auto n = first; n < m.vertices.size(); ++n ) {
			auto& v = m.vertices[n];
			const auto q = v.p.xyz;
			float warp = sinf( .267f * q.y - .378f * q.z + .42f * sinf( .673f * q.x ) );
			float wash = .5f + .5f * sinf( .128f * q.z + .103f * q.y + warp + .17f * q.x );
			float pit = .5f + .5f * sinf( 1.71f * q.x - .36f * q.y + 1.47f * q.z + 3 * warp );
			float fold = .5f + .5f * cosf( .662f * q.y + .24f * q.x + .83f * warp + 1.61f * wash );
			const float shade = std::clamp( .57f + .41f * v.n.x + .15f * v.n.z, .23f, 1.f );
			V3 c = v.c.xyz;
			if ( v.p.w == 39 || v.p.w == 40 ) {
				const float old = sq( wash ) * ( .38f + .62f * pit );
				const float marbling = sq( sq( sq( fold ) ) ) * wash;
				c *= V3{ 1.01f - .14f * old, 1.07f - .38f * old, .98f - .18f * old };
				c = mix( c, V3{ .119f, .044f, .089f }, .523f * marbling );
				c *= .58f + .411f * shade + .147f * pit;
				const auto group = int( v.uv.w );
				const float rim = bump( ( std::abs( q.y ) - 77 ) / 18 ) * bump( ( q.z - 156 ) / 54 );
				const float centre = bump( q.y / 26 ) * bump( ( q.z - 128 ) / 26 );
				if ( group == 0 && q.z > 71 && q.x > -4 )
					v.uv.z = std::clamp( .48f * rim - centre * ( .5f + .5f * fold ), -1.f, 1.f );
				else if ( ( group == 1 || group == 4 ) && q.x > 7 )
					v.uv.z = .75f * bump( ( q.x - 53 ) / 12 ) * bump( ( q.z - 135 ) / 23 ) * bump( q.y / 36 );
			} else if ( v.p.w == 38 ) {
				const float stain = .18f * pit + .47f * sq( wash ) + .29f * ( 1 - shade );
				c *= V3{ 1.1f - .39f * stain, 1.06f - .59f * stain, 1.04f - .81f * stain };
			} else if ( v.p.w == 33 ) {
				c = mix( c, tarnish.rgb, .41f * sq( wash ) * pit );
			}
			v.c = simd_make_float4( c, v.c.w );
		}
	}

	void applause() {
		applause::appendSurface( m, applause::headSource, false );
		const auto first = m.indices.size();
		applause::appendSurface( m, applause::handSource, true );
		applause::appendSections( m, first );
	}
	void apology() { court::appendCourt( m ); }
#include "Game/City/Balcony.inl"
};

constexpr const char* names[] = { "Kiln Maw",		"The Ravel Mother", "Fifteen Tons",
								  "The Red Signal", "Census of One",	"The Mute Exchange",
								  "The Half-Fare",	"The Night Assize", "Hollow Overture",
								  "Last Applause",	"The Apology",		"The Third Balcony" };
constexpr void ( Shop::* parts[] )() = { &Shop::kiln,	  &Shop::ravel,	   &Shop::press,   &Shop::signal,
										 &Shop::census,	  &Shop::exchange, &Shop::fare,	   &Shop::assize,
										 &Shop::overture, &Shop::applause, &Shop::apology, &Shop::balcony };
static_assert( std::size( names ) == 12 && std::size( parts ) == std::size( names ) );

// Zero velocity and acceleration where a cam picks up or releases its follower.
float rise( float t ) {
	t = std::clamp( t, 0.f, 1.f );
	return t * t * t * ( 10.f + t * ( 6.f * t - 15.f ) );
}
M4 slide( V3 delta ) {
	M4 m = matrix_identity_float4x4;
	m.columns[3] = simd_make_float4( delta, 1 );
	return m;
}
M4 hinge( V3 centre, V3 axis, float radians ) {
	M4 m = simd_matrix4x4( simd_quaternion( radians, axis ) );
	m.columns[3] = simd_make_float4( centre - simd_mul( m, simd_make_float4( centre, 0 ) ).xyz, 1 );
	return m;
}
} // namespace

// Local axes and bearings are those of Shop. The simulation owns the beat.
std::array<M4, 4> playerPose( int i, float phase, bool reverse ) {
	if ( i < 0 || i >= int( std::size( parts ) ) )
		throw std::out_of_range( "No such mechanical player" );
	if ( !( phase >= 0 && phase <= 1 ) )
		throw std::invalid_argument( "Invalid mechanical player phase" );
	std::array<M4, 4> pose;
	pose.fill( matrix_identity_float4x4 );
	if ( phase == 0 || phase == 1 )
		return pose;
	const auto cam = [phase]( float start, float peak, float release, float end ) {
		return rise( ( phase - start ) / ( peak - start ) ) - rise( ( phase - release ) / ( end - release ) );
	};
	switch ( i ) {
		case 0:
			// The hound uses the linked castings in KilnSkin.
			break;
		case 1: { // Lift the cards, throw the shuttle, let the bead curtain settle.
			float feed = cam( .11f, .32f, .43f, .65f );
			pose[0] = slide( Y * ( 15 * cam( .43f, .65f, .74f, .95f ) - 12 * feed ) );
			pose[1] = slide( Z * ( 6 * cam( .06f, .27f, .69f, .86f ) ) );
			pose[2] = hinge( p( 40, 0, 155 ), Y, -.32f * cam( .48f, .71f, .75f, 1 ) );
			break;
		}
		case 2: { // Take up slack, then drop the upper die between the guides.
			float lift = cam( .08f, .36f, .48f, .65f );
			float fall = cam( .48f, .65f, .83f, 1 );
			pose[0] = slide( Z * ( 4 * lift - 6 * fall ) );
			pose[1] = hinge( p( 31, 0, 235 ), X, .55f * lift - .9f * fall );
			break;
		}
		case 3: // The lower semaphore checks first. Both boards stop level.
			pose[0] = hinge( p( 2, 0, 217 ), X, -.38f * cam( .18f, .39f, .74f, .92f ) );
			pose[1] = hinge( p( 2, 0, 275 ), X, -.68f * cam( .39f, .65f, .81f, 1 ) );
			break;
		case 4: // Open the ledger away from its raised central dial.
			pose[0] = hinge( p( -10, -3, 92 ), Z, -.41f * cam( .19f, .53f, .76f, .98f ) );
			pose[1] = hinge( p( -10, 3, 92 ), Z, .41f * cam( .29f, .65f, .71f, .92f ) );
			pose[2] = hinge( p( 18, 0, 144 ), X, .31f * cam( .45f, .68f, .79f, 1 ) );
			break;
		case 5: // Outer pairs lean in first. All seven sockets share the Y axle.
			for ( int n = 0; n < 4; n++ ) {
				float lag = ( 3 - n ) * .1f;
				pose[n] = hinge( p( -4, 0, 130 ), Y,
								 ( .25f - .025f * n ) * cam( .13f + lag, .35f + lag, .68f + lag * .3f, 1 ) );
			}
			break;
		case 6: // One gust peels the tickets from left to right at the slot.
			for ( int n = 0; n < 3; n++ ) {
				float lag = .073f * n;
				pose[n] = hinge( p( 22, 0, 106 ), Y,
								 -( .14f + .045f * n ) * cam( .29f + lag, .5f + lag, .68f + lag, 1 ) );
			}
			break;
		case 7: { // The pivots keep the pans close to plumb.
				  // The beam starts with the south pan 28 cm lower. Level it
			// before asking. The return crosses level and settles later.
			float tilt = reverse
							 ? .048f * cam( .055f, .19f, .34f, .52f ) - .371f * cam( .355f, .65f, .716f, 1 ) +
								   .036f * cam( .776f, .89f, .902f, 1 )
							 : -.1364f * cam( .04f, .31f, .42f, .61f ) + .133f * cam( .43f, .65f, .77f, 1 );
			pose[0] = hinge( Z * 222, X, tilt );
			// Listen with the nearer cheek before the pan moves. A dip then a
			// hard turn replaces the first small back-and-forth on the rebuttal.
			float yaw =
				reverse ? -.119f * cam( .029f, .16f, .363f, .49f ) + .41f * cam( .361f, .563f, .754f, .957f ) -
							  .035f * cam( .863f, .93f, .934f, .996f )
						: .098f * cam( .041f, .187f, .224f, .367f ) -
							  .328f * cam( .241f, .482f, .698f, .943f ) + .043f * cam( .802f, .894f, .91f, 1 );
			float nod =
				reverse
					? .147f * cam( .075f, .272f, .391f, .542f ) - .092f * cam( .411f, .58f, .682f, .765f ) +
						  .095f * cam( .697f, .81f, .836f, .985f )
					: -.072f * cam( .074f, .282f, .373f, .487f ) + .135f * cam( .407f, .611f, .681f, .944f );
			float lean =
				reverse ? .126f * cam( .307f, .616f, .742f, .98f ) : -.116f * cam( .193f, .52f, .764f, .981f );
			V3 skull = p( 15, 0, 159 );
			pose[3] =
				simd_mul( hinge( skull, Z, yaw ), simd_mul( hinge( skull, X, lean ), hinge( skull, Y, nod ) ) );
			for ( int n = 0; n < 2; n++ ) {
				float s = n == 0 ? -1.f : 1.f;
				auto hook = p( 0, 102 * s, 222 + 14 * s );
				float sway = s * ( reverse ? .031f * cam( .46f, .72f, .73f, .98f )
										   : -.021f * cam( .53f, .74f, .762f, 1 ) );
				pose[n + 1] = simd_mul( pose[0], hinge( hook, X, sway - tilt ) );
			}
			break;
		}
		case 8: {
			// Eleven reeds ride four coaxial rockers. A catch in the breath
			// stills the chin while the crest rises. The mandible releases
			// before the outer reeds, then hangs open through their rebound.
			const V3 axle{ -9, 0, 144 };
			const float swallow = cam( .029f, .132f, .158f, .254f );
			const float intake = cam( .123f, .381f, .443f, .603f );
			const float catchBreath = cam( .309f, .458f, .481f, .627f );
			const float bow = cam( .436f, .629f, .694f, .879f );
			const float gape = cam( .389f, .648f, .746f, .972f );
			const float echo = cam( .739f, .859f, .871f, 1.f );
			auto rock = [&]( float down, float pitch ) {
				return simd_mul( slide( -Z * down ), hinge( axle, Y, pitch ) );
			};
			pose[0] = rock( 3.7f * swallow - 6.5f * intake + 13 * bow - 3.3f * echo,
							.029f * swallow + .086f * intake - .207f * bow + .043f * echo );
			const float treble = cam( .492f, .648f, .663f, .856f );
			pose[1] = rock( 4.7f * catchBreath + 16 * treble - 2.8f * echo,
							-.174f * intake + .228f * treble - .071f * echo );
			const float bass = cam( .412f, .607f, .716f, .942f );
			pose[2] =
				rock( -4.6f * catchBreath + 19 * bass, .147f * catchBreath - .274f * bass + .041f * echo );
			pose[3] = rock( 2.f * swallow - 3.6f * catchBreath + 22 * gape,
							.039f * swallow - .039f * catchBreath + .229f * gape - .011f * echo );
			break;
		}
		case 9:
			return applause::pose( phase, reverse );
		case 10: // All joints are resolved together by courtJoints().
			break;
		case 11: // The spectator uses the full palette from galleryJoints().
			break;
	}
	return pose;
}

const char* playerName( int i ) {
	if ( i < 0 || i >= int( std::size( names ) ) )
		throw std::out_of_range( "No such mechanical player" );
	return names[i];
}
void makePlayer( int i, Mesh& mesh ) {
	if ( i < 0 || i >= int( std::size( parts ) ) )
		throw std::out_of_range( "No such mechanical player" );
	const auto start = mesh.indices.size();
	Shop shop{ mesh };
	( shop.*parts[i] )();
	if ( i == 9 ) {
		for ( int island : { 1, 2, 3 } )
			ContactShade::bake( mesh, start, island );
	}
}
} // namespace orra
