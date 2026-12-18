#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace orra {
namespace widowTrim {
// Centimetres in the reflected, weathered caller bind. The four moving
// channels match Widow.hpp. All of this needlework is made once at import.
constexpr float turn = 2.f * std::numbers::pi_v<float>;
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
inline V3 radial( float angle ) {
	return cosf( angle ) * X + sinf( angle ) * Y;
}
inline V3 dial( float angle ) {
	return cosf( angle ) * Y + sinf( angle ) * Z;
}

struct Dye {
	V3 rgb;
	float material, roughness, cue = 0;
};
// Linear colours. Only raised gilding on the bell answers the call.
constexpr Dye gild{ { .83f, .421f, .119f }, 33, .29f, 1 }, bronze{ { .34f, .125f, .045f }, 33, .40f },
	patina{ { .051f, .166f, .159f }, 33, .48f }, gilt{ { .59f, .284f, .086f }, 33, .31f },
	silver{ { .333f, .36f, .435f }, 33, .32f }, iron{ { .11f, .104f, .154f }, 33, .39f },
	pearl{ { .67f, .565f, .46f }, 32, .26f }, jet{ { .028f, .026f, .052f }, 32, .21f },
	ruby{ { .39f, .019f, .043f }, 32, .18f }, black{ { .021f, .016f, .035f }, 36, .69f },
	silk{ { .096f, .067f, .117f }, 36, .47f }, plum{ { .17f, .027f, .067f }, 36, .58f },
	lace{ { .22f, .166f, .2f }, 36, .61f }, thread{ { .42f, .305f, .197f }, 36, .56f },
	cordovan{ { .078f, .027f, .039f }, 35, .4f };

struct Trimmings {
	Mesh& mesh;
	int link = 0;

	uint32_t pin( V3 p, V3 n, Dye dye ) {
		const uint32_t i = uint32_t( mesh.vertices.size() );
		const float wear =
			.9f + .09f * sinf( .61f * p.y + .22f * p.z ) * cosf( .43f * p.x - .58f * p.z ) + .07f * n.z;
		mesh.vertices.push_back(
			{ simd_make_float4( p, dye.material ), simd_make_float4( n, dye.roughness ),
			  simd_make_float4( wear * dye.rgb, 0 ),
			  V4{ .04f * ( p.y + .46f * p.x ), .04f * ( -p.z + .22f * p.x ), dye.cue, float( link ) } } );
		return i;
	}
	void join( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) {
		mesh.indices.insert( mesh.indices.end(), { a, b, c, a, c, d } );
	}
	// Drapery and folded petals. Derivatives taken on the actual sewn grid.
	template <class Shape> void panel( Dye dye, int width, int height, Shape shape ) {
		auto at = [&]( int i, int j ) {
			return shape( float( std::clamp( i, 0, width ) ) / width,
						  float( std::clamp( j, 0, height ) ) / height );
		};
		for ( int j = 0; j <= height; ++j )
			for ( int i = 0; i <= width; ++i ) {
				V3 across = at( i + 1, j ) - at( i - 1, j ), along = at( i, j + 1 ) - at( i, j - 1 );
				auto k = pin( at( i, j ), simd_normalize( simd_cross( across, along ) ), dye );
				if ( i && j )
					join( k - width - 2, k - width - 1, k, k - 1 );
			}
	}
	// Carry the section along an open thread or closed loop. The axis of
	// the loop gives a common seam normal even on a tilted oval link.
	template <class Path>
	void braid( Dye dye, float radius, int steps, Path path, V3 axis = {}, int sides = 5 ) {
		bool loop = simd_length_squared( axis ) > 0;
		const uint32_t start = uint32_t( mesh.vertices.size() );
		V3 side = axis;
		for ( int j = 0; j < steps + !loop; ++j ) {
			float t = float( j ) / steps;
			V3 p = path( t );
			V3 before =
				path( loop ? float( ( j + steps - 1 ) % steps ) / steps : std::max( 0.f, t - 1.f / steps ) );
			V3 after = path( loop ? float( ( j + 1 ) % steps ) / steps : std::min( 1.f, t + 1.f / steps ) );
			V3 tangent = simd_normalize( after - before );
			if ( loop )
				side = axis;
			if ( simd_length_squared( simd_cross( tangent, side ) ) < .0001f )
				side = std::abs( tangent.x ) > .8f ? Z : X;
			V3 cross = simd_normalize( simd_cross( tangent, side ) );
			side = simd_cross( cross, tangent );
			for ( int i = 0; i < sides; ++i ) {
				float a = turn * i / sides;
				V3 n = cosf( a ) * side + sinf( a ) * cross;
				auto k = pin( p + radius * n, n, dye );
				uint32_t h = k - i + ( i + 1 ) % sides;
				if ( j )
					join( k - sides, h - sides, h, k );
				if ( loop && j == steps - 1 )
					join( k, h, start + ( i + 1 ) % sides, start + i );
			}
		}
	}
	void oval( Dye dye, V3 p, V3 a, V3 b, float wire, int steps = 16 ) {
		braid(
			dye, wire, steps, [&]( float u ) { return p + a * cosf( turn * u ) + b * sinf( turn * u ); },
			simd_normalize( simd_cross( a, b ) ), 4 );
	}
	// Two unequal girdles between the poles give each stone a pear cut.
	void drop( Dye dye, V3 p, float width, float height, int sides = 7 ) {
		auto low = pin( p - height * Z, -Z, dye );
		for ( int j = 0; j < 2; ++j )
			for ( int i = 0; i < sides; ++i ) {
				auto d = radial( turn * ( i + .32f * j ) / sides );
				auto k = pin( p + width * ( j ? .77f : 1.f ) * d + height * ( j ? .27f : -.35f ) * Z,
							  simd_normalize( d + ( j ? .56f : -.36f ) * Z ), dye );
				auto h = k - i + ( i + 1 ) % sides;
				if ( j )
					join( k - sides, h - sides, h, k );
				else
					mesh.indices.insert( mesh.indices.end(), { low, h, k } );
			}
		auto top = pin( p + height * Z, Z, dye );
		for ( int i = 0; i < sides; ++i )
			mesh.indices.insert( mesh.indices.end(),
								 { top - sides + i, top - sides + ( i + 1 ) % sides, top } );
	}
	void chain( V3 from, V3 to, float sag, float bow, int count ) {
		auto path = [&]( float t ) {
			return from + t * ( to - from ) + 4.f * t * ( 1.f - t ) * ( bow * X - sag * Z );
		};
		for ( int i = 0; i < count; ++i ) {
			V3 a = path( float( i ) / count ), b = path( float( i + 1 ) / count );
			V3 tangent = simd_normalize( b - a ), across = simd_normalize( simd_cross( tangent, X ) );
			V3 side = i % 2 ? simd_cross( tangent, across ) : across;
			oval( i % 4 ? gilt : silver, .5f * ( a + b ), .5f * ( b - a ) + .32f * tangent, .64f * side, .19f,
				  8 );
		}
	}
	// Folded silk roses. Outer petals spill back over the lower row. The
	// narrower inner whorl turns in and leaves the stone proud of its seat.
	void rosette( V3 p, float r, Dye outer ) {
		for ( int k = 0; k < 13; ++k ) {
			bool inner = k >= 8;
			float phase = k * 2.4f;
			panel( inner ? plum : outer, 5, 4, [&]( float u, float v ) {
				float l = 2.f * u - 1.f;
				V3 dir = dial( phase - l * ( .23f + .38f * v ) + .31f * v );
				float curl =
					.13f + .82f * v - ( inner ? .19f : .69f ) * v * v + .079f * cosf( 4.f * l + phase ) * v;
				float edge = ( .093f + ( .99f - .24f * l * l ) * v ) * ( inner ? .55f : 1.f );
				return p + r * ( dir * edge + curl * X );
			} );
		}
		oval( gilt, p + .62f * r * X, .215f * r * Y, .215f * r * Z, .054f * r );
		drop( jet, p + .675f * r * X, .195f * r, .225f * r );
	}

	void bell() {
		link = 3;
		// Section centres and skirt of the flare measured after the Blender
		// displacement. The bell's lower axis sits 2 cm towards +Y after export.
		auto bellPoint = []( float a, float r, float z ) {
			return V3{ 36.25f, -29.1f - 2.8f * sinf( .043f * z ), z } + r * radial( a );
		};
		auto band = [&]( Dye dye, float r, float z, float wire ) {
			braid(
				dye, wire, 72,
				[&]( float t ) { return bellPoint( turn * t, r, z + .21f * sinf( 3.f * turn * t + .4f ) ); }, Z,
				6 );
		};
		// Cast collars framing nine pierced pointed arches. The worn original
		// metal shows through the apertures and between the nine paired ribs.
		band( bronze, 17.65f, 90.52f, .81f );
		band( gild, 18.18f, 91.14f, .37f );
		band( gild, 16.38f, 94.53f, .51f );
		band( gild, 11.2f, 110.32f, .36f );
		band( patina, 8.57f, 118.5f, .61f );
		band( gild, 7.67f, 120.16f, .46f );
		for ( int k = 0; k < 9; ++k ) {
			float a = turn * ( k + .5f ) / 9;
			for ( float s : { -1.f, 1.f } ) {
				braid( gild, .43f, 13, [&]( float t ) {
					float q = std::max( 0.f, ( t - .54f ) / .46f );
					float arch = .325f * ( 1.f - q * q * ( 2.f - q ) );
					return bellPoint( a + s * arch, 16.5f - 6.72f * t + 1.67f * t * t, 94.5f + 14.8f * t );
				} );
				// Reverse scrolls end in a punched eye at the gilded arch.
				braid( patina, .32f, 12, [&]( float t ) {
					float b = t * 4.88f;
					return bellPoint( a + s * ( .114f + .119f * cosf( b ) * ( 1.f - .62f * t ) ),
									  15.79f - 1.91f * t - .68f * sinf( b ),
									  96.2f + 4.1f * t + 1.6f * sinf( b ) );
				} );
				braid( bronze, .39f, 7, [&]( float t ) {
					return bellPoint( a + s * ( .32f - .24f * t ), 11.15f - 2.53f * t, 110.3f + 8.1f * t );
				} );
			}
			auto face = radial( a );
			auto across = simd_cross( Z, face );
			oval( gild, bellPoint( a, 13.54f, 103.26f ), 1.29f * across, 2.2f * Z - .66f * face, .29f );
			drop( ruby, bellPoint( a, 13.75f, 103.26f ), 1.07f, 1.89f );
			drop( gild, bellPoint( a, 11.59f, 109.47f ), .72f, 1.05f );
			drop( patina, bellPoint( a, 10.45f, 113.35f ), .98f, 1.57f );
			drop( gild, bellPoint( a, 17.88f, 92.96f ), .76f, .86f );
			// The suspended blackwork below the flange deliberately has no cue.
			braid( bronze, .32f, 12, [&]( float t ) {
				return bellPoint( a + turn * ( t - .5f ) / 9, 18.08f + 1.91f * sinf( .5f * turn * t ),
								  90.86f - 4.87f * sinf( .5f * turn * t ) );
			} );
			oval( gilt, bellPoint( a, 19.95f, 85.35f ), .75f * across, 1.21f * Z, .24f, 10 );
			drop( k % 3 ? jet : ruby, bellPoint( a, 19.95f, 82.63f ), 1.03f, 2.51f );
		}
		// A split ferrule and a pierced pommel between the thumb and bonnet.
		band( bronze, 4.2f, 123.05f, .65f );
		band( gilt, 3.55f, 125.72f, .67f );
		oval( gilt, { 36.1f, -30.1f, 152.f }, 5.15f * X, 5.15f * Y, .47f, 24 );
		oval( bronze, { 36.1f, -30.35f, 158.8f }, 2.34f * Y, 3.21f * Z, .64f );
		drop( ruby, { 41.06f, -30.2f, 151.9f }, 1.51f, 1.97f );
	}

	// The brass hem in Art/chorus.py is weathered before subdivision.
	// These 51 averaged stations follow that actual ORR1 rim, including
	// the off-centre crown and the mismatched ends of the two lappets.
	static V3 rim( float t ) {
		static constexpr V3 point[] = {
			{ 23.01f, -25.07f, 158.55f }, { 24.74f, -25.93f, 162.33f }, { 26.58f, -27.27f, 164.81f },
			{ 26.66f, -30.64f, 166.67f }, { 25.91f, -32.89f, 169.16f }, { 25.33f, -32.38f, 172.61f },
			{ 26.17f, -32.03f, 174.86f }, { 28.68f, -34.01f, 177.95f }, { 29.54f, -35.44f, 181.49f },
			{ 29.00f, -34.00f, 183.59f }, { 27.54f, -32.34f, 186.13f }, { 27.18f, -32.27f, 189.05f },
			{ 29.18f, -33.13f, 192.70f }, { 30.78f, -31.62f, 195.21f }, { 31.98f, -28.05f, 196.92f },
			{ 31.32f, -26.85f, 198.30f }, { 30.25f, -26.15f, 202.41f }, { 30.74f, -24.57f, 203.99f },
			{ 31.91f, -20.33f, 204.93f }, { 33.27f, -17.90f, 205.42f }, { 33.56f, -15.86f, 208.00f },
			{ 32.33f, -13.67f, 210.30f }, { 31.18f, -10.34f, 209.66f }, { 31.83f, -7.49f, 208.96f },
			{ 33.59f, -4.32f, 210.07f },  { 35.00f, -0.83f, 211.61f },	{ 34.40f, 1.42f, 210.64f },
			{ 32.89f, 4.14f, 208.33f },	  { 32.44f, 6.15f, 208.21f },	{ 33.52f, 9.94f, 209.01f },
			{ 35.10f, 12.48f, 207.27f },  { 35.68f, 13.90f, 204.33f },	{ 34.37f, 15.89f, 202.38f },
			{ 32.42f, 19.20f, 201.40f },  { 32.04f, 21.64f, 200.27f },	{ 33.06f, 22.10f, 196.65f },
			{ 34.42f, 22.68f, 193.32f },  { 34.48f, 25.32f, 191.95f },	{ 32.85f, 28.15f, 189.66f },
			{ 31.30f, 27.63f, 186.13f },  { 31.36f, 26.40f, 183.16f },	{ 32.03f, 27.75f, 180.25f },
			{ 32.70f, 29.84f, 177.54f },  { 32.57f, 29.55f, 174.68f },	{ 30.10f, 27.38f, 172.01f },
			{ 28.97f, 27.02f, 169.48f },  { 29.50f, 28.10f, 165.93f },	{ 30.55f, 27.60f, 163.32f },
			{ 30.63f, 24.40f, 161.77f },  { 29.29f, 22.56f, 160.25f },	{ 27.48f, 22.76f, 157.24f },
		};
		float x = 50.f * std::clamp( t, 0.f, 1.f );
		int i = std::min( int( x ), 49 );
		return point[i] + ( point[i + 1] - point[i] ) * ( x - i );
	}
	static V3 outward( float t ) {
		float a = -.74f + 4.59f * t;
		return -cosf( a ) * Y + sinf( a ) * Z;
	}
	void plume( V3 root, V3 length, float spread, float fall ) {
		auto quill = [&]( float t ) {
			return root + t * length + t * t * ( -fall * Z - 17.f * X ) + 2.87f * sinf( 5.f * t ) * Y;
		};
		braid( silk, .42f, 20, quill );
		for ( int i = 0; i < 19; ++i ) {
			float t = i / 20.f;
			for ( float s : { -1.f, 1.f } ) {
				if ( ( s > 0 && i == 7 ) || ( s < 0 && i == 14 ) )
					continue;
				panel( i % 5 ? black : silk, 2, 4, [&]( float u, float v ) {
					if ( s > 0 )
						u = 1.f - u;
					float w = t + .06f * u + ( .147f + .26f * t ) * v * ( 1.f - .6f * t );
					float width = spread * ( .29f + .71f * sinf( 3.1f * t ) ) * v;
					float tip = .28f * sinf( .5f * turn * v ) + .72f * v;
					return quill( w ) + s * width * Y - tip * ( 2.f + .85f * sinf( 19.f * t ) ) * Z +
						   tip * ( 1.4f * u - .8f * v ) * X;
				} );
			}
		}
	}
	void bonnet() {
		link = 2;
		// Shirred black silk behind two rows of open scallops. Varying the
		// reach of the picots breaks the silhouette at the two old tears.
		auto frill = []( float u, float v ) {
			float q = turn * 25.f * u;
			float reach = 3.15f + 1.37f * sinf( 17.f * u ) + .84f * cosf( 31.f * u );
			return rim( u ) + ( .3f + v * reach ) * outward( u ) +
				   X * ( .5f + .93f * v * sinf( 2.f * q ) + .98f * v * v );
		};
		panel( silk, 250, 3, frill );
		braid( gilt, .37f, 150, []( float u ) { return rim( u ) + 1.03f * X; } );
		braid( black, .48f, 200, [&]( float u ) { return frill( u, 1.f ); } );
		for ( int j = 0; j < 25; ++j ) {
			float reach = 5.5f + 1.3f * sinf( 4.21f * j );
			if ( j == 3 || j == 21 )
				reach += 3.25f;
			auto loop = [&]( float t, float size ) {
				float u = ( j + t ) / 25.f;
				float arc = sinf( .5f * turn * t );
				return rim( u ) + ( 1.24f + .94f * arc ) * X + outward( u ) * ( size * reach * arc + .28f );
			};
			braid( lace, .31f, 10, [&]( float t ) { return loop( t, 1.f ); } );
			braid( silk, .49f, 8, [&]( float t ) { return loop( t, .53f ); } );
			V3 apex = loop( .5f, 1.f );
			drop( jet, apex, .79f, 1.f );
			drop( pearl, loop( 0, 1 ), .56f, .69f );
			braid(
				thread, .2f, 6,
				[&]( float t ) { return loop( .25f + .5f * t, .59f + .4f * sinf( .5f * turn * t ) ); }, {}, 4 );
		}
		// The spray grows out of the pinned fold opposite the bell hand.
		plume( { 29, 24, 191 }, { -17, 15, 46 }, 5.8f, 18 );
		plume( { 30, 22, 193 }, { -11, 26, 33 }, 5.3f, 19 );
		plume( { 28, 21, 194 }, { -23, 6, 38 }, 4.8f, 13 );
		rosette( { 32.7f, 25.5f, 191.6f }, 8.5f, plum );
		rosette( { 33.2f, 20.6f, 199.2f }, 5.1f, black );
		rosette( { 32.3f, 30.2f, 183.7f }, 4.3f, silk );
		rosette( { 27.6f, -33.3f, 181.2f }, 5.8f, silk );
		chain( { 32.5f, 27.f, 182 }, { 32.23f, 28.5f, 165.86f }, 2.8f, 6.f, 11 );
		chain( { 27.15f, -33.f, 180 }, { 27.2f, -31.4f, 167.44f }, 2.1f, 4.8f, 9 );
		for ( float s : { -1.f, 1.f } ) {
			// Keep the bell side short so the raised pommel can pass.
			V3 anchor = rim( s > 0 ? 1.f : .06f );
			oval( silver, anchor - 1.53f * Z, 1.34f * Y, 2.2f * Z, .32f );
			drop( pearl, anchor - 4.47f * Z, 1.07f, 1.44f );
			if ( s > 0 ) {
				chain( anchor - 5.75f * Z, anchor - 23.f * Z + 3.4f * Y, 1.f, 1.8f, 10 );
				V3 tip = anchor - 25.f * Z + 3.4f * Y;
				drop( ruby, tip, 1.54f, 2.65f );
				oval( gilt, tip, 2.15f * Y, 3.61f * Z, .29f );
			}
		}
		// A garnet in a silver cage on the existing throat clapper.
		V3 throat{ 25.65f, .68f, 139.14f };
		oval( gilt, throat + 1.74f * X, 4.77f * Y, 5.79f * Z, .58f, 24 );
		for ( int i = 0; i < 6; ++i ) {
			float a = turn * i / 6;
			braid( silver, .33f, 7, [&]( float t ) {
				float b = .97f * t;
				return throat + 1.6f * X + dial( a + .28f * t ) * cosf( b ) * 5.4f + 4.51f * sinf( b ) * X;
			} );
		}
		oval( gilt, throat + 5.43f * X, 2.42f * Y, 3.12f * Z, .42f );
		drop( ruby, throat + 5.85f * X, 2.21f, 3.07f );
	}

	void cuffs() {
		for ( float s : { -1.f, 1.f } ) {
			link = s < 0 ? 3 : 4;
			V3 p = s < 0 ? V3{ 26.98f, -29.5f, 137.65f } : V3{ 19.61f, 42.f, 105.54f };
			auto turnback = [&]( float t, float v ) {
				float a = turn * t;
				float depth = 5.4f + .87f * sinf( 10.f * a ) + 1.4f * cosf( 2.f * a + .7f * s );
				float r = 7.09f + v * ( 2.19f + .75f * sinf( 10.f * a ) + .4f * cosf( 5.f * a ) );
				return p + ( -3.f + depth * v ) * X + r * dial( a );
			};
			panel( cordovan, 70, 3, turnback );
			braid( silk, .56f, 48, [&]( float t ) { return turnback( t, 0 ); }, X );
			braid( gilt, .28f, 70, [&]( float t ) { return turnback( t, 1 ); }, X );
			for ( int i = 0; i < 10; ++i ) {
				auto cuffLace = [&]( float t ) {
					float u = ( i + t ) / 10.f;
					return turnback( u, 1 ) + sinf( .5f * turn * t ) * ( 1.73f * X + 1.07f * dial( turn * u ) );
				};
				braid( lace, .32f, 7, cuffLace );
				drop( pearl, cuffLace( .5f ), .47f, .55f );
				// Short crossing saddle stitches follow the fold all the way around.
				for ( int j = 0; j < 3; ++j ) {
					braid(
						thread, .14f, 2,
						[&]( float u ) {
							float t = ( i + ( j + .74f * u ) / 3.f ) / 10.f;
							return turnback( t, .31f + .08f * u ) + .13f * dial( turn * t );
						},
						{}, 4 );
				}
			}
			rosette( p + V3{ 2.1f, s * 5.5f, 7.71f }, 3.81f, silk );
		}
	}
	void bodice() {
		link = 1;
		auto waist = []( float t, float v ) {
			float a = turn * t;
			float flare = 1.f - .23f * v;
			return V3{ 0, 2.7f, 98.8f + 12.1f * v - 3.2f * cosf( a ) * ( 1.f - v ) } +
				   flare * radial( a ) * V3{ 19.6f, 22.96f, 1.f };
		};
		panel( plum, 80, 4, waist );
		for ( float v : { 0.f, .14f, .87f, 1.f } )
			braid( v == 0 || v == 1 ? black : gilt, .45f, 64, [&]( float t ) { return waist( t, v ); }, Z );
		// Alternating hooked eyes draw the belt in, below the exposed ribs.
		for ( int i = 0; i < 16; ++i ) {
			float t = i / 16.f;
			V3 a = radial( turn * t ), b = simd_cross( Z, a );
			oval( iron, waist( t, .53f ) + .2f * a, 1.43f * b, 3.52f * Z - 1.2f * a, .46f );
			drop( gilt, waist( t, .54f ) + .53f * a, .88f, 1.4f );
		}
		V3 clasp{ 18.4f, 2.7f, 103.05f };
		for ( float s : { -1.f, 1.f } ) {
			// Watch chains fastened to the corset. Both ends follow the same
			// channel even where a chain hangs below the waist.
			V3 catchPoint{ 13.8f, 2.6f + 15.81f * s, 105.97f };
			chain( catchPoint, clasp + 3.88f * s * Y - 1.5f * Z, 9.72f, 4.3f, 13 );
			chain( catchPoint, clasp + 3.88f * s * Y, 6.12f, 4.01f, 10 );
			drop( ruby, catchPoint + X, 1.22f, 1.61f );
			for ( int i = 0; i < 4; ++i ) {
				V3 p{ 19.3f, 1.94f + ( 5.73f + .83f * i ) * s, 115.f + 6.32f * i };
				oval( gilt, p, .93f * Y, 1.72f * Z, .27f, 10 );
				drop( jet, p + X * .25f, .72f, 1.21f );
				if ( i < 3 )
					chain( p + .8f * Z, p + Z * 5.78f + .79f * s * Y, .23f, 1.2f, 4 );
			}
		}
		rosette( clasp, 6.29f, black );
		oval( gilt, clasp + 1.97f * X, 5.56f * Y, 7.2f * Z, .43f, 24 );
		for ( int i = 0; i < 12; ++i ) {
			V3 d = dial( turn * i / 12.f ) * V3{ 1, 5.56f, 7.2f };
			drop( pearl, clasp + 2.34f * X + d, .61f, .74f );
		}
		V3 pendant = clasp + 4.56f * X - 11.82f * Z;
		chain( clasp + 2.04f * X - 6.54f * Z, pendant + 2.81f * Z, .33f, .54f, 3 );
		drop( ruby, pendant, 1.81f, 3.29f );
		oval( gilt, pendant, 2.38f * Y, 3.86f * Z, .4f );
	}

	void crinoline() {
		link = 0;
		// The two hoops of reliquary() hang from 26 exposed stays. The lower
		// flounce is longer at the back and worn through at two of those stays.
		for ( int tier = 0; tier < 2; ++tier ) {
			float z = tier ? 52.4f : 23.8f;
			float radius = tier ? 39.f : 47.f;
			V3 centre{ -14.8f, tier ? -2.15f : -2.31f, z };
			auto ruffle = [&]( float t, float v ) {
				float a = t * turn;
				float flutes = cosf( 52.f * a + .48f * v );
				float edge = 1.f - v;
				float r = radius - .54f + edge * ( 3.84f + 1.16f * flutes );
				float fall = 8.31f - 1.03f * cosf( a ) + 1.65f * sinf( 5.f * a ) + .91f * cosf( 26.f * a );
				return centre + radial( a ) * V3{ r, r * .987f, 1 } + Z * ( 1.09f - edge * fall );
			};
			panel( tier ? silk : black, 208, 3, ruffle );
			braid( tier ? iron : plum, .67f, 208, [&]( float t ) { return ruffle( t, 0 ); }, Z );
			braid(
				tier ? bronze : silver, .38f, 104,
				[&]( float t ) { return ruffle( t, .85f ) + radial( turn * t ); }, Z );
			for ( int j = 0; j < 26; ++j ) {
				if ( !tier && ( j == 7 || j == 19 ) )
					continue;
				auto festoon = [&]( float u, float length ) {
					float t = ( j + u ) / 26.f;
					float sag = length * sinf( .5f * turn * u );
					return ruffle( t, 0 ) + sag * ( .47f * radial( turn * t ) - Z );
				};
				float length = 4.16f + .68f * sinf( 2.73f * j );
				braid( lace, .37f, 10, [&]( float u ) { return festoon( u, length ); }, {}, 4 );
				braid(
					tier ? plum : silk, .32f, 8, [&]( float u ) { return festoon( u, .43f * length ); }, {},
					4 );
				drop( gilt, festoon( 0, 0 ), .74f, .94f );
				drop( j % 3 ? jet : pearl, festoon( .5f, length ), .81f, 1.32f );
				if ( tier ) {
					// Narrow folds split below the upper valance. The chewed ends
					// return behind the lower rim, with a brighter centre on each fold.
					float sign = j % 2 ? -1.f : 1.f;
					panel( j % 3 ? black : plum, 4, 5, [&]( float u, float v ) {
						float tip = ( .5f - u ) * ( 1.f - .9f * v );
						float a = turn * ( j + .35f * tip + .21f * v * sign ) / 26.f;
						float height = 21.73f + 4.71f * cosf( j * 3.87f );
						float r = radius + .6f + v * ( 10.f + 2.21f * cosf( 6.f * u ) );
						return centre + r * radial( a ) + Z * ( .44f - v * height + tip * 2.1f );
					} );
				}
			}
		}
	}
};
} // namespace widowTrim

inline void dressWidow( Mesh& mesh ) {
	widowTrim::Trimmings trim{ mesh };
	trim.bell();
	trim.bonnet();
	trim.cuffs();
	trim.bodice();
	trim.crinoline();
}
} // namespace orra
