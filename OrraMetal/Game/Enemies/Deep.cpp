// Twelve original apparitions from the outfall. Radial forms and colony
// structures informed by the Smithsonian's Challenger expedition studies.
// https://library.si.edu/field-collection/field-section/678
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/RookSurface.hpp"
#include "Game/Enemies/FerrySurface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra {
namespace {
constexpr float tau = 6.28318530718f;
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
constexpr V3 crown{ 0, 0, 228 }, collector{ 0, 0, 140 }, plume{ 0, 0, 218 }, comb{ 0, 0, 112 },
	rose{ 0, 0, 167 }, thorax{ 0, 0, 124 }, well{ 0, 0, 124 }, mantle{ 0, 0, 160 }, beads{ 24, 0, 145 },
	crest{ -36.52f, 0, 93.72f };
constexpr const char* names[] = { "The Glass Tide", "Fog Collector", "Pearl Diver",	   "Clatterking",
								  "Cholera Rose",	"Brine Moth",	 "The Lost Ferry", "Storm Rook",
								  "Well of Eyes",	"Salt Oracle",	 "The Ninth Wave", "Thaw" };
constexpr V3 pitch = { .019, .022, .028 }, kelp = { .025, .096, .082 }, shell = { .58, .45, .31 },
			 brass = { .39, .19, .056 }, green = { .21, .78, .63 }, ember = { .99, .29, .068 },
			 gill = { .34, .045, .056 }, bone = { .73, .64, .45 }, blue = { .055, .126, .183 };
V3 radial( float a ) {
	return { cosf( a ), sinf( a ), 0 };
}
V3 fan( float a ) {
	return { 0, cosf( a ), sinf( a ) };
}
struct Tide {
	Mesh& mesh;
	int part = 0; // One link per primitive, including every layer of an eye.
	// Parametric closed ring strip with analytic round normals.
	template <class Surface> void sweep( int count, int side, V3 col, Surface surface, float glow = 0 ) {
		auto first = uint32_t( mesh.vertices.size() );
		int mat = glow ? 34 : simd_length( col - brass ) < .001f ? 33 : 32;
		for ( int i = 0; i <= count; i++ )
			for ( int j = 0; j < side; j++ ) {
				float u = float( i ) / count, v = tau * j / side;
				V3 p, n;
				surface( u, v, p, n );
				V3 tint = col * ( .84f + .16f * cosf( v * 3 + u * 6 ) );
				mesh.vertices.push_back( { { p.x, p.y, p.z, float( mat ) },
										   { n.x, n.y, n.z, mat == 33 ? .29f : .41f },
										   { tint.x, tint.y, tint.z, glow },
										   { u, v / tau, 0, float( part ) } } );
				if ( i ) {
					uint32_t a = first + ( i - 1 ) * side + j, b = first + ( i - 1 ) * side + ( j + 1 ) % side,
							 s = side;
					mesh.indices.insert( mesh.indices.end(), { a, b, a + s, b, b + s, a + s } );
				}
			}
	}
	void pod( V3 c, V3 size, V3 dye, float shine = 0, int n = 10 ) {
		sweep(
			n * 2 / 3, n, dye,
			[=]( float u, float v, V3& p, V3& normal ) {
				float a = ( u - .5f ) * ( tau * .5f - .002f );
				V3 dir = radial( v ) * cosf( a ) + V3{ 0, 0, sinf( a ) };
				p = c + dir * size;
				normal = simd_normalize( dir / size );
			},
			shine );
	}
	void curve( V3 a, V3 b, V3 c, float r, float end, V3 dye, int n = 10 ) {
		V3 axis = simd_cross( b - a, c - b );
		if ( simd_length_squared( axis ) < .00001f )
			axis = simd_cross( c - a, fabsf( a.x - c.x ) > 1 ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 } );
		axis = simd_normalize( axis );
		sweep( n, 7, dye, [=]( float u, float v, V3& p, V3& normal ) {
			float k = 1 - u;
			V3 t = simd_normalize( ( b - a ) * k + ( c - b ) * u );
			normal = axis * cosf( v ) + simd_cross( t, axis ) * sinf( v );
			p = a * k * k + b * ( 2 * k * u ) + c * u * u + normal * ( r * k + end * u );
		} );
	}
	void eye( V3 c, float r, V3 iris = green ) {
		pod( c, V3{ .72f, 1.26f, 1.04f } * r, pitch );
		pod( c + V3{ .52f * r, 0, 0 }, V3{ .44f, 1, .83f } * r, iris, 2.7f );
		pod( c + V3{ .9f * r, 0, 0 }, V3{ .11f, .19f, .74f } * r, pitch );
	}
	void shellFan( V3 center, int count, float radius, float height, V3 dye ) {
		for ( int i = 0; i < count; i++ ) {
			float a = i * tau / count;
			V3 t = radial( a ) * radius, b = center + t * .5f + V3{ 0, 0, height };
			V3 end = center + t + V3{ 0, 0, .26f * height };
			curve( center, b, end, 4.2, 1, dye );
			pod( end, { 2, 2, 3 }, brass );
		}
	}
	void root( int count, V3 top, float span, V3 dye ) {
		for ( int i = 0; i < count; i++ ) {
			float a = i * tau / count;
			V3 b = radial( a + .55f ) * span + V3{ 0, 0, top.z * .64f };
			V3 c = radial( a ) * span * .83f + V3{ 0, 0, 2 };
			curve( top, b, c, 8, 2, dye, 14 );
			pod( c, { 6, 5, 2 }, brass );
		}
	}
	void build( int k ) {
		const auto blend = []( V3 a, V3 b, float t ) { return a + ( b - a ) * t; };
		struct Glaze {
			V3 site, pigment;
			float rough, light, strain = 0;
		};
		// A folded sheet changes direction across the fold. Take both normal tangents
		// from the finished rings, including the wrap, before moving the whole link.
		const auto skin = [&]( int rows, int sides, int material, auto sample ) {
			const uint32_t base = uint32_t( mesh.vertices.size() );
			for ( int i = 0; i <= rows; ++i ) {
				const float u = float( i ) / rows;
				for ( int j = 0; j < sides; ++j ) {
					const float v = float( j ) / sides;
					const Glaze g = sample( i, u, tau * v );
					mesh.vertices.push_back( { simd_make_float4( g.site, float( material ) ),
											   { 0, 0, 0, g.rough },
											   simd_make_float4( g.pigment, g.light ),
											   { u, v, g.strain, float( part ) } } );
				}
			}
			for ( int i = 0; i <= rows; ++i ) {
				const uint32_t row = base + i * sides;
				for ( int j = 0; j < sides; ++j ) {
					const uint32_t a = row + j, b = row + ( j + 1 ) % sides,
								   c = row + ( j + sides - 1 ) % sides;
					const auto& vertices = mesh.vertices;
					const V3 around = vertices[b].p.xyz - vertices[c].p.xyz;
					const V3 along =
						vertices[i == rows ? a : a + sides].p.xyz - vertices[i ? a - sides : a].p.xyz;
					mesh.vertices[a].n.xyz = simd_normalize( simd_cross( around, along ) );
					if ( i != rows )
						mesh.indices.insert( mesh.indices.end(), { a, b, a + sides, b, b + sides, a + sides } );
				}
			}
		};

		switch ( k ) {
			case 0: {
				// The Glass Tide. A drowned reliquary, grown through with a medusa.
				// Rings run from the throat under the bell, over its lip and up to the bearing.
				constexpr V3 ink{ .011f, .012f, .026f }, wine{ .285f, .032f, .059f },
					lake{ .033f, .159f, .207f }, foam{ .44f, .75f, .65f }, coral{ .61f, .144f, .106f },
					gilt{ .77f, .401f, .128f }, nacre{ .79f, .639f, .445f };
				part = 1;
				// Radius, height and lappet relief. The raised rim returns underneath to
				// a hollow red throat. The spiral seams fork before each opaline cusp.
				constexpr V3 section[] = {
					{ 2, 118, 0 },	   { 9, 122, 0 },	  { 16, 142, 0 },	 { 25, 153, 0 },
					{ 41, 158, .2f },  { 53, 150, .65f }, { 64, 144, .96f }, { 72, 144, 1 },
					{ 76, 147, .95f }, { 75, 151, .84f }, { 70, 156, .72f }, { 68, 161, .54f },
					{ 69, 167, .4f },  { 67, 175, .29f }, { 64, 184, .21f }, { 60, 193, .13f },
					{ 54, 202, .08f }, { 46, 209, .05f }, { 34, 217, .03f }, { 22, 222, 0 },
					{ 11, 227, 0 },	   { 1, 228, 0 } };
				const auto bell = [&]( int i, float a ) {
					const V3 s = section[i];
					const float fold = cosf( 12 * a ), flap = .5f + .5f * fold;
					const float fall = 1.8f * sinf( 3 * a + .57f ) - 2.9f * sinf( a ) + sinf( 5 * a + .7f );
					const float shoulder = std::min( 1.f, s.x / 56.f );
					const float r = s.x + shoulder * ( 1.95f * fold - .65f * cosf( 24 * a ) + fall ) +
									s.z * ( 4.3f * flap - 2.f * sinf( 7 * a ) );
					const float z = s.y + s.z * ( 3.5f + 1.3f * fall - 10.f * flap ) + shoulder * fall * .59f;
					return radial( a + .009f * ( i - 14 ) ) * r + Z * z;
				};
				skin( 21, 144, 32, [&]( int i, float, float a ) {
					const float fold = .5f + .5f * cosf( 12 * a );
					const float vein = .5f + .5f * sinf( 5 * a + cosf( i * 1.45f + 7 * a ) );
					V3 pigment =
						blend( ink, blend( lake, V3{ .132f, .397f, .402f }, vein ), .28f + .72f * fold );
					float shine = .085f + .16f * vein * fold;
					if ( i <= 7 ) {
						pigment = blend( wine, coral, fold * ( i < 5 ? .35f : .76f ) );
						shine = .16f;
					} else if ( i <= 10 ) {
						pigment = blend( lake, foam, fold * ( i == 8 ? 1.f : .51f ) );
						shine = .32f * fold;
					}
					return Glaze{ bell( i, a ), pigment, .205f + .09f * vein, shine };
				} );
				pod( Z * 120, { 6, 6, 4 }, ink );
				for ( int i = 0; i < 12; ++i ) {
					const float a = ( i + .5f ) * tau / 12;
					const V3 rootPoint = bell( 12, a ), cusp = bell( 8, a );
					// A dark came with a bevel worn through to the brass.
					skin( 12, 8, 33, [&]( int j, float u, float v ) {
						const V3 d = radial( a + .009f * ( j - 6 ) );
						const V3 t = simd_cross( Z, d );
						const V3 p = bell( j + 8, a ) + t * ( ( 2.22f - u ) * cosf( v ) ) -
									 ( d + Z * u ) * ( 1.32f * sinf( v ) );
						return Glaze{ p, cosf( v ) > .4f ? gilt : brass, .29f, .066f };
					} );
					for ( const float side : { -1.f, 1.f } ) {
						const float b = a + side * tau / 24;
						const V3 tip = bell( 8, b ), elbow = bell( 11, b - .039f * side );
						curve( rootPoint, 2 * elbow - ( rootPoint + tip ) * .5f, tip, 1.32f, .65f, brass, 8 );
						curve( bell( 15, a ), bell( 14, a + side * .112f ) + radial( a ) * 4.f,
							   bell( 12, a + side * .173f ), .82f, .21f, shell, 6 );
					}
					pod( rootPoint, { 3.35f, 3.35f, 4.4f }, brass, 0, 8 );
					pod( rootPoint + radial( a ) * 2.5f, { 1.94f, 1.94f, 2.7f }, coral, .47f, 8 );
					const V3 spur = cusp + radial( a + .23f ) * ( 6.f + 3.f * sinf( 5 * a ) );
					curve( cusp, spur - Z * 9, spur - Z * ( 12.f + 6.f * cosf( 3 * a ) ) - radial( a ) * 7,
						   2.35f, .14f, bone, 8 );
				}
				// Follow the actual scallops. A flat torus would cut across the hanging cusps.
				skin( 144, 6, 33, [&]( int, float u, float v ) {
					const float a = u * tau;
					return Glaze{ bell( 8, a ) + 1.23f * ( radial( a - .054f ) * cosf( v ) - Z * sinf( v ) ),
								  blend( brass, gilt, .46f + .44f * sinf( 17 * a ) ), .25f, .08f };
				} );

				// One obliquely set socket. The inner edges of both lids tuck under a
				// fleshy fold. The cornea encloses a cut emerald iris and an ink fissure.
				// Rows give anterior distance, transverse radius, vertical radius.
				constexpr V3 orbit[] = {
					{ 25, 38, 31 },			 { 53, 37, 28 },	   { 58, 36, 26 },		  { 63, 35, 24 },
					{ 65, 33, 22 },			 { 63, 32, 21 },	   { 66, 31, 20 },		  { 70, 29, 18 },
					{ 72, 28, 16 },			 { 71, 27, 15 },	   { 68, 26, 14 },		  { 71, 24, 13 },
					{ 74, 20, 12 },			 { 75, 16, 11 },	   { 76, 12, 10.5f },	  { 77, 11, 10 },
					{ 78, 9.5f, 9.6f },		 { 79, 7, 9 },		   { 79.4f, 4.8f, 8.2f }, { 79, 3.1f, 7.9f },
					{ 78.6f, 2.45f, 7.65f }, { 78.5f, .18f, .23f } };
				constexpr V3 socket[] = { ink,	 lake,	ink,   brass, gilt,	 ink,	wine,
										  coral, nacre, wine,  ink,	  wine,	 shell, V3{ .21f, .225f, .177f },
										  ink,	 kelp,	green, foam,  green, gilt,	ink,
										  ink };
				const auto orbitPoint = [&]( int i, float v ) {
					const V3 s = orbit[i];
					const float y = s.y * cosf( v ), lid = i > 13 ? 0.f : 1.f;
					const float z = s.z * sinf( v ) * ( 1.f - .43f * lid * cosf( v ) * cosf( v ) );
					return V3{ s.x - .0087f * y * y + lid * std::max( 0.f, .19f * z ), y - 2.f,
							   185.f + z + y * .114f };
				};
				skin( 21, 64, 34, [&]( int i, float, float v ) {
					const bool lit = i >= 16 && i < 20;
					const float fibres = .55f + .24f * sinf( 19 * v ) + .2f * cosf( 11 * v - .5f * i );
					return Glaze{ orbitPoint( i, v ), socket[i] * ( .68f + .36f * fibres ),
								  i > 7 ? .124f : .34f, lit ? .62f + .95f * fibres : .058f };
				} );
				pod( { 78, -2, 185 }, { .66f, .59f, 1.28f }, ink, 0, 8 );
				pod( { 78.6f, -7.1f, 188.5f }, { .85f, 1.67f, 1.28f }, foam, 2.f, 8 );
				pod( { 79, -4.75f, 186.4f }, { .49f, .56f, .52f }, nacre, 1.6f, 7 );
				for ( float side : { -1.f, 1.f } ) {
					const V3 across = Y * side;
					const V3 corner = orbitPoint( 7, side > 0 ? 0 : tau / 2 );
					// Layered operculum sweeps back into the bell and splinters above it.
					for ( int i = 0; i < 5; ++i ) {
						const float rise = 29.f - 11.f * i + 4.f * side;
						const V3 start = corner - across * 9 + Z * ( 10 - 5 * i ) + X * 3;
						const V3 joint = corner + across * 18 + Z * ( .43f * rise ) - X * 5;
						const V3 end = V3{ 20.f - 3.f * i, side * ( 68.f + 7.f * cosf( 2.f * i ) ),
										   182.f + rise + ( side > 0 ? 4.f : -3.f ) };
						curve( start, joint, end, 3.88f, .18f, i % 2 ? brass : shell, 12 );
						curve( start, joint + X * 6 - Z * 6, end, 1.83f, .27f, wine, 9 );
					}
					for ( int i = 0; i < 8; ++i ) {
						const float v = .175f * ( i + 1 );
						const V3 lid = orbitPoint( 8, side > 0 ? v : tau * .5f - v );
						curve( lid, lid + X * 6 + across * 3,
							   lid + across * ( 9 - .65f * i ) + Z * ( 6 + .31f * i ), .82f, .1f, pitch, 6 );
					}
				}

				part = 2;
				// The crown swings clear of the bell. Cast arches survive to different
				// lengths on either side. The broken bank folds down behind the socket.
				pod( crown - Z * 1.2f, { 15, 15, 5 }, brass, 0, 17 );
				pod( crown + Z * 2, { 9, 9, 6 }, lake, .35f, 15 );
				constexpr V3 crooks[] = { { 59, 222, 7 },  { 77, 227, -7 }, { 91, 248, 11 }, { 84, 239, 5 },
										  { 94, 213, 4 },  { 76, 201, -9 }, { 84, 222, 9 },	 { 69, 220, -4 },
										  { 91, 185, -7 }, { 88, 199, 14 }, { 79, 217, 3 },	 { 62, 232, -8 } };
				for ( int i = 0; i < 12; ++i ) {
					const float a = tau * ( i + .5f ) / 12;
					const V3 d = radial( a ), t = simd_cross( Z, d ), reach = crooks[i];
					const auto spar = [&]( float u ) {
						const float r = 7 + ( reach.x - 7 ) * u;
						return d * r + t * ( reach.z * u * u - 4 * sinf( tau * u ) ) +
							   Z * ( 228.f - 36.f * u * u + ( reach.y - 192.f ) * u * u * u * u );
					};
					const auto flange = []( float u ) {
						return .15f + ( 1.f - u ) * ( 2.55f + 10 * u + 2.45f * sinf( 4 * tau * u ) * u );
					};
					skin( 20, 10, 33, [&]( int, float u, float v ) {
						const float flute = .86f + .14f * cosf( v * 4 );
						const V3 p =
							spar( u ) + flange( u ) * flute * ( t * cosf( v ) + Z * sinf( v ) * 1.36f );
						return Glaze{ p, blend( brass * .5f, gilt, flute * flute ), .26f, .093f };
					} );
					// Paired pointed openings, hooked leaf finials and suspended garnets.
					const V3 base = spar( .4f ), peak = spar( .91f ) + 2 * Z;
					for ( float side : { -1.f, 1.f } ) {
						const V3 arch = spar( .68f ) + t * ( 8 * side ) + Z * ( 9 + 3 * side );
						curve( base, 2 * arch - ( base + peak ) * .5f, peak, 1.5f, .62f, brass, 10 );
						const V3 curl = spar( .72f );
						curve( curl, curl + 7 * d + t * ( 8 * side ), curl + 4 * d + t * ( 9 * side ) + Z * 8,
							   1.74f, .15f, shell, 7 );
					}
					const V3 bail = spar( .81f );
					pod( bail - 2 * Z, { 2.3f, 2.3f, 3.25f }, brass, 0, 8 );
					pod( bail - 5 * Z, { 1.7f, 1.7f, 2.87f }, coral, .54f, 8 );
				}

				// Four broad, crimped oral arms. Narrow roots gather inside the throat.
				// Each remaining edge length goes into the pleats, with a pearly welt
				// following both free edges around the twisting lamella.
				constexpr V3 arms[] = {
					{ .73f, 97, 19 }, { 2.39f, 79, 13 }, { 3.87f, 105, 16 }, { 5.54f, 127, 21 } };
				for ( int i = 0; i < 4; ++i ) {
					part = i < 2 ? 3 : 4;
					const V3 arm = arms[i];
					const V3 d = radial( arm.x ), t = simd_cross( Z, d );
					const auto pleat = [&]( float u, float v ) {
						const float phase = 1.5f * tau * u + arm.x;
						const float fullness = .018f + sinf( tau * .5f * ( .14f + .86f * u ) );
						const float twist = arm.x + .41f * sinf( phase ) + ( i % 2 ? 3.1f : -2.3f ) * u;
						const float s = cosf( v ), edge = s * s, crimp = 6.4f * tau * u + 2.f * s + 2.f * arm.x;
						const V3 p = Z * ( 159.f - arm.y * u ) + d * ( 18 + 15 * u + 7 * sinf( phase ) ) +
									 t * ( 3 + u * 11 + 9 * cosf( phase * .67f ) );
						const V3 out = radial( twist ), across = simd_cross( Z, out );
						const float w = arm.z + 3.7f * sinf( crimp ) * edge;
						const float ridge =
							3.7f * sinf( 6 * s + phase ) + edge * ( 5.7f * cosf( crimp ) - 3.f );
						return p + fullness * ( across * ( w * s ) + out * ( 3.1f * sinf( v ) + ridge ) );
					};
					skin( 42, 20, 32, [&]( int, float u, float v ) {
						const float edge = cosf( v ) * cosf( v );
						const V3 body = i % 2 ? blend( wine, coral, .42f + .28f * sinf( 17 * u + v ) )
											  : blend( ink, lake, .46f + .26f * sinf( 14 * u + v ) );
						return Glaze{ pleat( u, v ),
									  blend( body, i % 2 ? nacre : foam, edge * edge * edge * .67f ), .304f,
									  .105f + .093f * edge };
					} );
					for ( float lip : { 0.f, tau * .5f } ) {
						skin( 42, 5, 32, [&]( int, float u, float v ) {
							const float w = .21f + .72f * ( 1 - u ) + .18f * sinf( 17 * tau * u );
							return Glaze{ pleat( u, lip ) + radial( -v ) * w, i % 2 ? coral : foam, .225f,
										  .14f };
						} );
					}
				}

				// Each streamer has its own drop, outward bow and drift around the bell.
				// Keep the longest pendant at z=1 cm in the bind pose. Inward rotation
				// of the two banks is measured about +X at z=172, carried by the lift.
				constexpr V3 cords[] = {
					{ 65, 4, .13f },   { 24, 18, .19f },  { 44, 12, -.25f }, { 87, 18, -.15f },
					{ 31, 34, .21f },  { 6, 41, -.11f },  { 58, 21, .17f },	 { 36, 27, .36f },
					{ 75, 7, .4f },	   { 33, 3, -.15f },  { 56, 16, -.44f }, { 91, 1, -.35f },
					{ 19, 17, -.61f }, { 78, 14, .36f },  { 45, 1, .3f },	 { 25, 13, .59f },
					{ 49, 17, -.12f }, { 72, 29, -.16f }, { 30, 35, -.08f }, { 12, 36, -.21f },
					{ 59, 33, .12f },  { 93, 14, .17f },  { 47, 26, .03f },	 { 25, 15, -.56f },
					{ 79, 2, -.34f },  { 39, 3, -.38f } };
				for ( int i = 0; i < 26; ++i ) {
					part = i < 13 ? 3 : 4;
					const V3 drop = cords[i];
					const float a = tau * ( i + .5f ) / 26, seed = 2.39f * i,
								size = 1.15f + .43f * sinf( seed );
					const float tone = .49f + .46f * sinf( 1.45f * i );
					const auto strand = [&]( float u ) {
						const float bend = sinf( tau * .5f * u );
						const float twist = a + drop.z * u + .134f * bend * sinf( 9 * u + seed );
						const float flare = ( drop.y + 5 * sinf( 11 * u + seed ) ) * bend;
						const float r = 57 + flare + u * ( -11 + 8 * cosf( seed ) );
						return radial( twist ) * r + Z * ( 169 + ( drop.x + 5 - 169 ) * u );
					};
					const V3 body = i % 3 ? blend( kelp, lake, tone ) : blend( wine, coral, tone * .34f );
					skin( 26, 8, 32, [&]( int, float u, float v ) {
						const float roll = a - v + seed + 6.4f * u;
						const float w =
							size * ( .47f + 2.87f * ( 1 - u ) * ( 1 - u ) + .16f * cosf( 24 * u + seed ) );
						const V3 p = strand( u ) + radial( roll ) * w * ( 1.f + .28f * cosf( 2 * v ) );
						const float rib = .5f + .5f * cosf( v );
						return Glaze{ p, blend( body, i % 3 ? foam : coral, .34f * rib * rib ), .232f, .09f };
					} );
					if ( i % 2 == 0 ) {
						skin( 25, 5, 32, [&]( int, float u, float v ) {
							const float s = u * .89f, wavelet = seed + 13 * s;
							const float split = s * ( 7 + 4 * cosf( wavelet ) );
							const V3 p = strand( s ) + radial( wavelet * .63f ) * split +
										 radial( -v ) * ( 1.1f - .97f * u );
							return Glaze{ p, blend( wine, nacre, .26f * u ), .26f, .14f };
						} );
					}

					// Tarnished cap, pinched neck and a blown glass drop. The light pools
					// near its foot, leaving the neck and setting in the street light.
					const V3 tip = strand( 1 );
					pod( tip, { 2.2f, 2.2f, 2.4f }, brass, 0, 8 );
					skin( 9, 10, 34, [&]( int, float u, float v ) {
						const float x = sinf( tau * .5f * u );
						const float neck = .085f + x * ( 1.29f - .8f * u );
						const float r = neck * ( 2.92f + .71f * sinf( seed ) ) * ( 1 + .095f * cosf( 5 * v ) );
						const V3 p = tip + Z * ( -10.f + 10 * u ) + radial( v ) * r;
						const V3 tint = blend( foam, lake, u * u );
						return Glaze{ p, tint, .134f, ( 1.2f + .83f * cosf( seed ) ) * ( 1.f - u ) };
					} );
				}
				break;
			}
			case 1: {
				// Fog Collector. Five hooves support an organ of red bladders. The nine
				// buds above it have grown through the sockets of a sanctuary lamp.
				constexpr V3 tar{ .013f, .008f, .021f }, claret{ .238f, .024f, .048f },
					coral{ .66f, .132f, .083f }, quartz{ .89f, .636f, .362f }, verdigris{ .044f, .181f, .157f },
					gilt{ .855f, .426f, .106f }, burnt{ .183f, .05f, .018f }, pearl{ .94f, .841f, .617f };
				// Wear the raised bevel through the lacquer. Corrosion pools in the
				// recesses and crosses the bright patches at a different frequency.
				const auto alloy = [&]( V3 p, float bevel ) {
					const float rub =
						.52f + .25f * cosf( .75f * p.z + .34f * p.x ) + .22f * sinf( .73f * p.y - .28f * p.z );
					const float bloom = .5f + .5f * sinf( .27f * p.x + .43f * p.y + 1.5f * cosf( .19f * p.z ) );
					const V3 base = blend( burnt, verdigris, bloom * bloom );
					const V3 polished = blend( base, gilt, bevel * ( .47f + .53f * rub ) );
					return Glaze{ p, polished, .44f - .2f * bevel + .06f * bloom, .083f + .094f * bevel };
				};

				part = 0;
				// Cabriole roots. Each horizontal section gives height, distance to the
				// axis and girth. The knee turns into the flank, leaving a hollow under it.
				constexpr V3 rootRow[] = {
					{ 0, 65, .35f },	{ 0, 65, 7.8f },  { 1, 65, 8.4f },	{ 2, 65, 8.45f },
					{ 3, 64, 7.2f },	{ 6, 62, 6.3f },  { 9, 60, 4.7f },	{ 11, 59, 5.6f },
					{ 13, 59, 4.6f },	{ 19, 59, 3.7f }, { 27, 62, 3.5f }, { 35, 67, 4.4f },
					{ 46, 74, 5.6f },	{ 57, 79, 6.3f }, { 63, 80, 6.1f }, { 66, 80, 7.5f },
					{ 68, 80, 7.3f },	{ 70, 80, 6.4f }, { 76, 78, 8.2f }, { 81, 75, 10.4f },
					{ 86, 71, 10.2f },	{ 93, 62, 8.7f }, { 98, 53, 7.4f }, { 104, 41, 9.1f },
					{ 111, 31, 11.6f }, { 118, 21, 12 },  { 132, 8, 10 } };
				for ( int leg = 0; leg < 5; ++leg ) {
					const float a = .63f + leg * tau / 5;
					const V3 out = radial( a ), across = simd_cross( Z, out );
					const float spiral = 9.f + 6.f * cosf( leg * 1.9f );
					const auto foot = [&]( int i, float v ) {
						const V3 r = rootRow[i];
						const float drift = spiral * sinf( r.x * .036f );
						const float flute = 1.f + .11f * cosf( 4 * v + .061f * r.x );
						const float edge = r.z * flute;
						return Z * r.x + out * ( r.y + edge * cosf( v ) * ( i < 6 ? 1.3f : .92f ) ) +
							   across * ( drift + edge * sinf( v ) );
					};
					skin( 26, 20, 35, [&]( int i, float u, float v ) {
						const float rib = .5f + .5f * cosf( 4 * v + .061f * rootRow[i].x );
						const float pelt = .5f + .5f * cosf( 21 * u + v * 2 );
						const V3 enamel = blend( blue, verdigris, .75f * pelt );
						V3 tint = blend( tar, enamel, .26f + .74f * rib );
						if ( i < 6 || i == 15 || i == 16 )
							tint = blend( burnt, shell, rib * .81f );
						return Glaze{ foot( i, v ), tint, .33f + .19f * pelt, .149f };
					} );
					// A split, raised moulding runs from the instep up to the flexor.
					for ( float side : { -1.f, 1.f } ) {
						skin( 18, 6, 33, [&]( int i, float u, float v ) {
							const float phi = side * ( .19f + .82f * sinf( 3.14159f * u ) );
							const V3 center = foot( i + 5, phi );
							const float relief = .21f + ( 1 - u ) * .55f + 1.22f * sinf( 2.7f * u );
							const V3 p = center + radial( a + phi + v ) * relief;
							return alloy( p, .43f + .48f * cosf( v ) * cosf( v ) );
						} );
						const V3 toe = foot( 4, side * .46f );
						const V3 pad = out * 78 + across * side * 5 + Z * 1.7f;
						curve( toe, pad + Z * 7, pad, 2.7f, .6f, bone, 6 );
						const V3 knee = foot( 20, side * .37f );
						curve( knee, knee + out * 12 + across * side * 8 + Z * 9, knee - out * 9 + Z * 20, 3.8f,
							   .16f, shell, 8 );
					}
					// An open curve picks up the knee, distinct from the lower leg.
					const V3 joint = foot( 16, 0 );
					curve( foot( 11, 0 ), joint + out * 18, foot( 19, 0 ), 1.08f, 2.12f, brass, 10 );
					pod( foot( 19, 0 ), V3{ 3.9f, 3.9f, 5.8f }, brass, 0, 8 );
					pod( foot( 19, 0 ) + out * 2.55f, V3{ 2.2f, 2.2f, 3.9f }, coral, .68f, 8 );
				}

				part = 1;
				// The bright lobes constrict under their hoops. Gores taper under the
				// upper binding and splay out along the underside of the swimming sac.
				constexpr V3 sacRow[] = { { 1, 1, 77 },	   { 11, 14, 77 },	{ 17, 23, 80 },	 { 20, 27, 83 },
										  { 20, 26, 86 },  { 22, 30, 90 },	{ 28, 39, 96 },	 { 32, 45, 103 },
										  { 35, 48, 108 }, { 35, 49, 111 }, { 37, 51, 116 }, { 40, 55, 123 },
										  { 41, 57, 131 }, { 41, 58, 139 }, { 40, 57, 146 }, { 37, 53, 152 },
										  { 34, 49, 156 }, { 33, 47, 159 }, { 35, 46, 162 }, { 31, 40, 165 },
										  { 20, 29, 170 }, { 16, 25, 171 }, { 17, 24, 174 }, { 14, 22, 177 },
										  { 8, 15, 179 },  { 1, 2, 180 } };
				const auto sac = [&]( int i, float a ) {
					const V3 s = sacRow[i];
					const float gather = cosf( 12 * a + .74f * sinf( .091f * s.z ) );
					const float stretch = 1 + .087f * gather + .037f * sinf( 5 * a + .096f * s.z );
					const float tide = sinf( i * .34f ) * sinf( 3 * a ) * 2.2f;
					return V3{ s.x * cosf( a ) * stretch, s.y * sinf( a ) * stretch, s.z + tide };
				};
				skin( 25, 96, 32, [&]( int i, float u, float v ) {
					const V3 p = sac( i, v );
					const float lobe = .5f + .5f * cosf( 12 * v + .74f * sinf( .091f * sacRow[i].z ) );
					const float stain = .5f + .5f * cosf( 17 * v + 27 * u + 1.25f * sinf( 9 * v - 7 * u ) );
					const V3 flesh = blend( claret, coral, stain * lobe );
					const V3 tint = blend( tar, flesh, .18f + .82f * lobe );
					return Glaze{ p, tint, .24f + .14f * stain, .11f + .28f * lobe * lobe };
				} );
				pod( Z * 78, V3{ 5, 5, 1.72f }, claret, 0, 8 );
				for ( int row : { 4, 9, 17, 21 } ) {
					skin( 72, 6, 33, [&]( int, float u, float v ) {
						const float angle = tau * u;
						const V3 p = sac( row, angle ) + radial( angle ) * ( 1.f + 1.78f * cosf( v ) ) -
									 Z * ( 2.21f * sinf( v ) );
						return alloy( p, .61f + .32f * cosf( v ) );
					} );
				}
				// Scalloped stays meet under the heavy upper ring. Two of them turn
				// aside at the front to leave the siphon clear.
				for ( int j = 1; j < 11; ++j ) {
					const float a = ( j + .5f ) * tau / 12;
					skin( 18, 6, 33, [&]( int i, float u, float v ) {
						const float bow = .115f * sinf( tau * u ) * ( j % 2 ? -1.f : 1.f );
						const float angle = a + bow;
						const V3 center = sac( i + 3, angle ) + radial( angle ) * .88f;
						const float w = 1.48f + .64f * cosf( 2 * tau * u );
						const V3 p = center + radial( angle ) * 1.84f * cosf( v ) +
									 simd_cross( Z, radial( angle ) ) * w * sinf( v );
						return alloy( p, .22f + .74f * cosf( v ) * cosf( v ) );
					} );
					const V3 stud = sac( 12, a ) + radial( a ) * 1.4f;
					pod( stud, V3{ 2.1f, 2.1f, 3.1f }, brass, 0, 7 );
				}

				// Fold the siphon back into itself. The vermilion inner seam rolls
				// away from the pale, fluted lip into a dark, offset glottis.
				constexpr V3 throatRow[] = { { 17, 34, 40 }, { 27, 35, 42 }, { 33, 33, 40 },	{ 37, 30, 38 },
											 { 40, 31, 36 }, { 43, 28, 33 }, { 46, 27, 31 },	{ 48, 28, 32 },
											 { 50, 31, 35 }, { 54, 32, 34 }, { 57, 31, 34 },	{ 59, 28, 31 },
											 { 61, 26, 29 }, { 60, 24, 28 }, { 58, 23, 27 },	{ 54, 21, 25 },
											 { 51, 17, 22 }, { 52, 14, 18 }, { 53, 11, 16 },	{ 52, 9, 14 },
											 { 50, 6, 10 },	 { 49, 3, 7 },	 { 48, .25f, .28f } };
				constexpr V3 lining[] = { tar,	  claret, coral, tar,	 quartz, claret, tar,	coral,
										  burnt,  shell,  coral, claret, quartz, claret, coral, gill,
										  claret, tar,	  gill,	 tar,	 tar,	 tar,	 tar };
				const auto siphon = [&]( int row, float a ) {
					const V3 r = throatRow[row];
					const float h = cosf( a ), s = sinf( a );
					const float fold = 1.f + .052f * cosf( 18 * a - .33f * row ) + .055f * sinf( 3 * a );
					const float skew = row < 15 ? 1.f : ( 22 - row ) / 7.f;
					return V3{ r.x + skew * ( 1.45f * s + 1.51f * cosf( 6 * a ) ),
							   r.y * h * fold + 3.3f * ( 1 - skew ),
							   132 + r.z * s * fold - 2.1f * ( 1 - skew ) + r.y * h * .083f };
				};
				skin( 22, 72, 32, [&]( int row, float, float a ) {
					const float crease = .5f + .5f * cosf( 18 * a - .33f * row );
					const float vein = .5f + .5f * sinf( 5 * a + cosf( 13 * a + row * .61f ) );
					const V3 tint = lining[row] * ( .46f + .39f * crease + .15f * vein );
					return Glaze{ siphon( row, a ), tint, .17f + .18f * vein, row == 14 ? .51f : .19f };
				} );
				pod( V3{ 47, 3.3f, 129.9f }, V3{ 2.1f, 3, 3 }, tar, 0, 8 );
				for ( int i = 0; i < 36; ++i ) {
					const float a = tau * i / 36.f + .022f * sinf( i * 5.f );
					const int row = i % 2 ? 15 : 12;
					const V3 base = siphon( row, a );
					const float reach = 6.f + 7.f * fabsf( sinf( a ) ) + 3.f * sinf( 11 * a );
					const V3 brush = fan( a + .13f * cosf( 5 * a ) ) * reach;
					const V3 tip = base - brush + X * ( i % 2 ? 1.8f : -3.3f );
					curve( base, base + X * ( 7 + 4 * sinf( 7 * a ) ) - .46f * brush, tip, 1.78f, .105f,
						   i % 2 ? shell : pearl, 5 );
				}
				for ( float side : { -1.f, 1.f } ) {
					const V3 cheek = V3{ 37, side * 32, 123 };
					const V3 hinge = V3{ 39, side * 59, 139 };
					const V3 jaw = V3{ 63, side * 17, 96 };
					curve( cheek, hinge + Z * 22, hinge, 5.1f, .27f, bone, 11 );
					curve( cheek, hinge - Z * 41, jaw, 6.4f, .24f, shell, 12 );
					curve( cheek + X * 3, hinge + X * 6 - Z * 35, jaw, 2.2f, .17f, brass, 11 );
				}

				// Fine feeding branches hang in the gaps between the legs. Beads of
				// condensate collect at their tips and along the longest strands.
				for ( int i = 0; i < 13; ++i ) {
					const float angle = tau * i / 13.f;
					const V3 start = sac( 4, angle );
					const float length = 19.f + 39.f * ( .5f + .5f * cosf( 2.52f * i ) );
					const V3 end = start - Z * length + radial( angle + 1.32f ) * 7;
					const V3 mid = ( start + end ) * .5f + radial( angle - 1 ) * 12;
					curve( start, mid, end, 1.76f, .33f, claret, 7 );
					pod( end, V3{ 1.21f, 1.21f, 2.65f }, quartz, .56f, 6 );
					if ( length > 53.f )
						pod( start * .25f + mid * .5f + end * .25f, V3{ 1.53f, 1.53f, 1.84f }, coral, .41f, 6 );
				}

				// Three independently searching banks. Put the tallest lights on the
				// shoulders and bring the short ones forward through the arch. The left
				// crest sets the 116.106 cm footprint, the next tops out at 304 cm.
				constexpr V3 buds[] = { { -12, -98.74632f, 217 }, { 10, -84, 266 }, { -8, -52, 243 },
										{ 22, -29, 204 },		  { 0, 0, 236 },	{ 16, 31, 211 },
										{ -9, 54, 252 },		  { 12, 87, 261 },	{ -10, 98, 207 } };
				constexpr float lean[] = { .19f, .22f, -.08f, .21f, -.12f, -.27f, .08f, -.29f, -.27f };
				// Socket radius and height relative to the moving iris, then edge wear.
				constexpr V3 cup[] = { { 4, -29, .17f },	 { 7, -28, .69f },	   { 7.4f, -26, 1 },
									   { 5.1f, -25, .26f },	 { 5, -22, .18f },	   { 7, -20, .64f },
									   { 9, -19, .29f },	 { 12, -17, .84f },	   { 12.7f, -15, 1 },
									   { 12.4f, -14, .42f }, { 10.9f, -14, .23f }, { 6, -17, .24f } };
				// One continuous shell through the eyelids, corneal lip and pupil.
				// First coordinate measures projection along the sightline.
				constexpr V3 socket[] = { { -10, .18f, .22f },	   { -9, 6, 9 },
										  { -6, 10, 14 },		   { 0, 12.8f, 16 },
										  { 5, 13, 15 },		   { 7, 12, 12 },
										  { 7.1f, 11.5f, 10.2f },  { 8.4f, 11.3f, 9.9f },
										  { 9, 11, 9.1f },		   { 8.4f, 10.5f, 8.1f },
										  { 9.2f, 9.9f, 7.6f },	   { 9.9f, 9.7f, 7.2f },
										  { 9.6f, 9.3f, 6.7f },	   { 10.7f, 7.7f, 6.15f },
										  { 11.5f, 6, 5.7f },	   { 11.9f, 5.4f, 5.5f },
										  { 12.3f, 4.8f, 5.2f },   { 12.5f, 3, 4.9f },
										  { 12.42f, 1.67f, 4.5f }, { 12.25f, 1.23f, 4.3f },
										  { 12.1f, .15f, .21f } };
				constexpr V3 lids[] = { tar,  verdigris, claret, shell, quartz, burnt, tar,
										gill, coral,	 claret, pearl, coral,	gill,  shell,
										tar,  ember,	 quartz, ember, coral,	tar,   tar };
				for ( int bud = 0; bud < 9; ++bud ) {
					part = 2 + bud / 3;
					const V3 center = buds[bud], up = fan( tau * .25f + lean[bud] ), right = fan( lean[bud] );
					const float seed = 2.17f * bud;
					const V3 base = collector + V3{ center.x * .4f, center.y * .27f, -4 };
					const V3 heel = center - up * 17;
					const V3 bend = V3{ center.x * .7f - 17, center.y * .94f, 150 + 12 * cosf( seed ) };
					const V3 knuckle = heel - up * 35 - X * 13;
					const auto stem = [&]( float u ) {
						const float s = 1 - u;
						return base * ( s * s * s ) + bend * ( 3 * s * s * u ) + knuckle * ( 3 * s * u * u ) +
							   heel * ( u * u * u );
					};
					const auto stemSurface = [&]( float u, float v ) {
						const V3 tangent = simd_normalize( stem( u + .002f ) - stem( u - .002f ) );
						const V3 side = simd_normalize( simd_cross( tangent, X ) );
						const V3 face = simd_cross( side, tangent );
						const float radius = 5.1f + 5.8f * ( 1 - u ) * ( 1 - u ) + .8f * sinf( 8 * u + seed );
						const float rib =
							1.f + .13f * cosf( 5 * v + 4 * u ) + .057f * cosf( 44 * u + 1.8f * sinf( v ) );
						return stem( u ) + ( face * cosf( v ) + side * sinf( v ) ) * ( radius * rib );
					};
					skin( 23, 14, 32, [&]( int, float u, float v ) {
						const float rib = .5f + .5f * cosf( 5 * v + 4 * u );
						const float fleck = .5f + .5f * sinf( seed + 7 * v - 25 * u );
						const V3 tissue = blend( blue, verdigris, fleck );
						return Glaze{ stemSurface( u, v ), blend( tar, tissue, .24f + .76f * rib ),
									  .26f + .15f * fleck, .18f };
					} );
					// An exposed nerve spirals off the stem and into the cup.
					skin( 19, 5, 32, [&]( int, float u, float v ) {
						const float s = .17f + .74f * u;
						const V3 p = stemSurface( s, .66f * sinf( 5 * s + seed ) ) +
									 radial( v ) * ( .95f + .42f * cosf( 14 * s ) );
						return Glaze{ p, blend( gill, quartz, .51f + .41f * cosf( v ) ), .27f, .23f };
					} );

					// Rolled drip pan, pierced gallery and swollen slits in the setting.
					const auto axis = [&]( float a ) { return X * cosf( a ) + right * sinf( a ); };
					skin( 11, 20, 33, [&]( int i, float, float v ) {
						const V3 r = cup[i];
						const float flute = .5f + .5f * cosf( 5 * v + seed );
						const V3 p =
							center + up * r.y + axis( v ) * ( r.x + flute * ( i > 4 && i < 8 ? 1.32f : .21f ) );
						return alloy( p, r.z * ( .69f + .31f * flute ) );
					} );
					for ( int j = 0; j < 5; ++j ) {
						const float a = tau * j / 5 - .5f;
						const V3 leftRim = center - up * 15 + axis( a ) * 12;
						const V3 crownRim = center - up * ( j == 0 ? 9.f : 6.f ) + axis( a + .49f ) * 14;
						const V3 rightRim = center - up * 15 + axis( a + .98f ) * 12;
						curve( leftRim, leftRim + up * 6, crownRim, 1.23f, .8f, brass, 3 );
						curve( rightRim, rightRim + up * 6, crownRim, 1.23f, .8f, brass, 3 );
					}

					// Wrinkled mantle above each lid, stretched into a curling flame.
					// Vary both the palpebral tilt and the angle of the deep pupil.
					const auto budPoint = [&]( int i, float a ) {
						const V3 r = socket[i];
						const float h = cosf( a ), s = sinf( a );
						const float tension = i >= 6 && i <= 13 ? 1.f : 0.f;
						const float scale = i >= 1 && i < 6 ? 1.f : 0.f;
						const float flare = s > 0 ? s * s * s * s * scale : 0.f;
						const float y = r.y * h + flare * 2.8f * sinf( seed );
						const float z =
							r.z * s * ( 1 - .46f * h * h * tension ) + flare * ( 4.8f + 1.6f * cosf( seed ) );
						const float crease = scale * .63f * sinf( 11 * a + 1.8f * i );
						const float x = r.x - .015f * y * y + crease + .116f * z;
						return center + X * x + right * y + up * ( z + .12f * cosf( seed ) * y );
					};
					const auto orbit = [&]( int i, float a ) {
						const float grain =
							.51f + .24f * sinf( 11 * a + .66f * i + seed ) + .23f * cosf( 7 * a - .31f * i );
						const float crease = .5f + .5f * sinf( 11 * a + 1.8f * i );
						const bool iris = i >= 15 && i <= 18;
						const V3 tint = lids[i] * ( i < 6 ? .49f + .51f * crease : .65f + .39f * grain );
						return Glaze{ budPoint( i, a ), tint, i < 7 ? .39f : .139f,
									  iris ? 1.53f + 1.29f * grain : .123f };
					};
					skin( 12, 32, 32, [&]( int i, float, float a ) { return orbit( i, a ); } );
					skin( 8, 32, 34, [&]( int i, float, float a ) { return orbit( i + 12, a ); } );
					pod( budPoint( 19, tau * .25f ) - up * 4.3f - X * .48f, V3{ .56f, 1.36f, 4.36f }, tar, 0,
						 7 );
					pod( center + X * 12.5f - right * 2.73f + up * 2.55f, V3{ .6f, 1.01f, .78f }, pearl, 2.21f,
						 7 );

					const float height = bud == 1 ? 38.21436f : 26.f + 6.f * cosf( seed );
					const V3 fire = center + up * height + right * ( 3.f * sinf( seed ) ) - X * 8;
					for ( float side : { -1.f, 1.f } ) {
						const V3 flank = budPoint( 3, side > 0 ? .46f : 2.68f );
						const V3 curl =
							center + right * side * 16 + up * ( height * .68f ) + X * ( 3 + side * 4 );
						curve( flank, curl, fire, 2.36f, .18f, side > 0 ? bone : shell, 8 );
					}
					curve( budPoint( 3, tau * .25f ), center + up * 23 - X * 10, fire, 4.81f, .15f, claret, 9 );
				}
				break;
			}
			case 2: {
				// The Pearl Diver. A shell has grown through a diver's visor.
				// The eye presses between the jaws, against the last ring of brass.
				constexpr V3 hollow{ .014f, .008f, .019f }, bruise{ .121f, .027f, .052f },
					liver{ .278f, .039f, .054f }, lip{ .56f, .132f, .093f }, wax{ .705f, .423f, .251f },
					ivory{ .825f, .7f, .453f }, rust{ .228f, .077f, .028f }, copper{ .679f, .305f, .09f },
					patina{ .038f, .16f, .148f }, slate{ .071f, .084f, .124f }, milk{ .872f, .932f, .79f },
					opalescent{ .132f, .598f, .656f };
				const auto wave = []( float f ) { return .5f + .5f * cosf( f ); };
				const auto sq = []( float f ) { return f * f; };
				const auto peak = []( float u ) { return 4.f * u * ( 1.f - u ); };
				// Close a polar ring without stacking duplicate vertices.
				const auto seal = [&]( uint32_t row, uint32_t count, V3 site, V3 normal, bool reversed ) {
					Vertex cap = mesh.vertices[row];
					cap.p.xyz = site;
					cap.n.xyz = normal;
					const auto pole = uint32_t( mesh.vertices.size() );
					mesh.vertices.push_back( cap );
					for ( uint32_t j = 0; j < count; ++j ) {
						const uint32_t a = row + j, b = row + ( j + 1 ) % count;
						mesh.indices.insert( mesh.indices.end(), { pole, reversed ? b : a, reversed ? a : b } );
					}
				};

				// A cord has a flattened, furrowed cross section. The bulge may
				// sit well before or beyond the middle of the quadratic.
				const auto cord = [&]( int rows, int sides, int material, V3 a, V3 b, V3 c, V3 radii,
									   V3 rootDye, V3 tipDye, float motion = 0.f ) {
					V3 axis = simd_cross( b - a, c - b );
					if ( simd_length_squared( axis ) < .0001f )
						axis = simd_cross( c - a, fabsf( c.z - a.z ) > .5f ? Y : Z );
					axis = simd_normalize( axis );
					skin( rows, sides, material, [&]( int, float u, float v ) {
						const float h = 1 - u, roll = peak( u );
						const V3 tangent = simd_normalize( h * ( b - a ) + u * ( c - b ) );
						const V3 site = a * h * h + b * ( 2 * h * u ) + c * u * u;
						const float fibre = wave( 3 * v + 4 * u );
						const float radius = ( radii.x * h * h + 2 * radii.y * h * u + radii.z * u * u ) *
											 ( .91f + .13f * fibre );
						const V3 p = site + radius * ( axis * cosf( v ) +
													   simd_cross( tangent, axis ) * .71f * sinf( v ) );
						const V3 dye = blend( rootDye, tipDye, u ) * ( .7f + .31f * fibre );
						return Glaze{ p, dye, material == 40 ? .166f : .36f, .087f, motion * roll * roll };
					} );
				};

				part = 0;
				// Six digits curl under the weight. The flattened pulp turns
				// under a discoloured nail, then narrows at the distal crease.
				// Height, radial distance, dorsal depth and transverse breadth.
				constexpr V4 digit[] = {
					{ 0, 55, .3f, .25f },	  { 0, 55, 7, 4.6f },		{ .65f, 55, 8.8f, 5.6f },
					{ 1.7f, 55, 9.4f, 5.9f }, { 3.2f, 55, 9, 6 },		{ 5, 54, 7, 5.4f },
					{ 6, 52, 5.4f, 5 },		  { 8.3f, 50, 5, 5.1f },	{ 10, 49, 5.8f, 6 },
					{ 11.6f, 49, 5.7f, 6 },	  { 13, 49, 4.6f, 5.3f },	{ 16, 50, 4.7f, 5.5f },
					{ 23, 54, 4.8f, 5.3f },	  { 30, 57, 5.1f, 5.2f },	{ 34, 58, 6.2f, 7.1f },
					{ 36, 58, 7.4f, 7.9f },	  { 38, 58, 7.1f, 8 },		{ 41, 56, 6.7f, 7.1f },
					{ 48, 51, 7.6f, 7.6f },	  { 55, 44, 8, 8.5f },		{ 60, 39, 9.6f, 10.8f },
					{ 64, 35, 11.7f, 11.6f }, { 69, 30, 11.1f, 12.8f }, { 75, 24, 10, 12.5f },
					{ 81, 19, 8, 11 } };
				for ( int finger = 0; finger < 6; ++finger ) {
					const float seed = finger * 2.31f;
					const float angle = .53f + tau * finger / 6 + .092f * sinf( seed );
					const V3 out = radial( angle ), across = simd_cross( Z, out );
					const auto pad = [&]( int i, float a ) {
						const V4 r = digit[i];
						const float pull = 1 + .087f * cosf( 3 * a + .044f * r.x ) + .04f * cosf( 6 * a );
						const float twist = 7 * sinf( seed + r.x * .047f );
						const float reach = ( 1 - r.x / 81 ) * ( 1 + cosf( seed - .43f ) );
						return Z * r.x + out * ( r.y - reach + r.z * cosf( a ) * pull ) +
							   across * ( twist + r.w * sinf( a ) * pull );
					};
					skin( 24, 24, 39, [&]( int i, float u, float a ) {
						const V3 p = pad( i, a );
						const float ridge = wave( 3 * a + .044f * p.z );
						const float pressure = wave( 1.7f * p.z + .8f * cosf( 2 * a ) );
						const V3 base = blend( slate, bruise, .19f + .72f * pressure );
						const float exposed = i < 8 ? .52f : i == 9 || i == 15 || i == 16 ? .84f : .24f;
						return Glaze{ p, blend( base, wax, exposed * sq( ridge ) ), .33f + .13f * u, .082f };
					} );
					// The free edge doubles back under the nail bed.
					skin( 9, 18, 32, [&]( int, float u, float a ) {
						const float closing = 1 - .97f * sq( sq( sq( sq( u ) ) ) );
						const float breadth = 3.89f * ( 1 - .4f * u ) * closing * cosf( a );
						const V3 p = pad( 6, 0 ) + across * breadth +
									 out * ( 8 * u + 1.37f * closing * sinf( a ) - .093f * breadth * breadth ) -
									 Z * ( 4.69f * u - .93f * peak( u ) - .84f * closing * sinf( a ) );
						return Glaze{ p, blend( rust, ivory, .18f + .72f * u ), .27f, .08f };
					} );
					for ( float side : { -1.f, 1.f } ) {
						// Long tendon branches at the raised knuckle.
						skin( 16, 8, 39, [&]( int i, float u, float a ) {
							const float v = side * ( .18f + .68f * sq( sinf( 4.9f * u ) ) );
							const V3 p = pad( i + 6, v ) + radial( a + angle ) * ( .36f + .95f * peak( u ) );
							return Glaze{ p, blend( liver, wax, .45f + .37f * cosf( a - v ) ), .31f, .111f };
						} );
						cord( 10, 8, 40, pad( 11, side ), pad( 12, side ) - out * 12, pad( 17, side * 1.8f ),
							  V3{ .64f, 1.4f, .88f }, bruise, lip );
					}
				}

				// A throat of pleated muscle passes up the inside of all six
				// bearings. Its blind end stays inside the head as the latter rises.
				constexpr V3 neck[] = { { 1, 1, 45 },	 { 8, 10, 46 },	  { 14, 18, 50 },  { 20, 24, 55 },
										{ 24, 30, 61 },	 { 27, 33, 67 },  { 31, 36, 73 },  { 32, 35, 80 },
										{ 32, 34, 86 },	 { 31, 33, 90 },  { 29, 32, 96 },  { 25, 30, 102 },
										{ 23, 28, 108 }, { 21, 25, 114 }, { 22, 23, 120 }, { 21, 24, 126 },
										{ 19, 23, 132 }, { 19, 23, 138 }, { 19, 22, 144 }, { 16, 19, 150 },
										{ 14, 17, 156 }, { 11, 13, 162 }, { 4, 6, 165 } };
				const auto throat = [&]( int i, float a ) {
					const V3 r = neck[i];
					const float pull =
						cosf( 12 * a - r.z * .046f ) * .053f + sinf( 5 * a + r.z * .02f ) * .081f;
					return V3{ r.x * cosf( a ) * ( 1 + pull ) - 5.f * sinf( .013f * r.z ),
							   r.y * sinf( a ) * ( 1 + pull ), r.z };
				};
				skin( 22, 88, 39, [&]( int i, float, float a ) {
					const V3 p = throat( i, a );
					const float muscle = wave( 12 * a - p.z * .046f ), capillary = wave( 36 * a - p.z * .18f );
					const V3 body = blend( hollow, liver, muscle * ( .47f + .53f * capillary ) );
					return Glaze{ p, blend( body, wax, sq( muscle ) * .23f ), .368f, .089f, 0 };
				} );
				for ( int j = 0; j < 10; ++j ) {
					const float angle = tau * j / 10;
					skin( 16, 8, 40, [&]( int i, float u, float a ) {
						const float f = angle + .131f * sinf( u * 8 + angle );
						const V3 p = throat( i + 3, f ) + radial( a + f ) * ( .4f + 1.66f * peak( u ) );
						return Glaze{ p, blend( bruise, lip, wave( a + 4 * u ) ), .24f, .09f };
					} );
				}

				// Heavy ribs return towards the spine. Each successive pair
				// slides under the one above it. Leave the soft sternum exposed.
				// Height, breadth, front reach and pitch of the forward ends.
				constexpr V4 collar[] = { { 78, 51, 41, 12 },  { 89, 49, 40, 13 },	{ 101, 44, 35, 15 },
										  { 112, 39, 33, 16 }, { 123, 37, 31, 13 }, { 134, 34, 29, 11 } };
				for ( int rank = 0; rank < 6; ++rank ) {
					part = rank < 2 ? 0 : rank < 4 ? 3 : 4;
					const V4 r = collar[rank];
					for ( float sign : { -1.f, 1.f } ) {
						const float angle = 2.93f + .094f * sinf( 1.1f * rank + sign );
						const auto rib = [&]( float u ) {
							const float a = .5f * tau - angle * u;
							const float y = sinf( a ) * ( r.y - 4.f * u ) + 2.3f * sinf( 5 * a + sign );
							return V3{ -4 + cosf( a ) * r.z, sign * y, r.x + 4 - r.w * u * u - 4 * sinf( a ) };
						};
						skin( 29, 12, 32, [&]( int, float u, float a ) {
							const float t = .5f * tau - angle * u;
							const V3 normal = V3{ cosf( t ), sign * sinf( t ), 0 };
							const float ridge = wave( 3 * a + 1.1f * u ), enamel = wave( 22 * u + a + rank );
							const float knob = sq( wave( 9.5f * u - 2.f ) );
							const float w =
								( 2.36f + 2.5f * knob + 1.06f * ridge ) * ( 1.f - .92f * sq( sq( sq( u ) ) ) );
							const V3 p = rib( u ) + w * ( normal * cosf( a ) + sign * Z * sinf( a ) * 1.35f );
							const V3 hue =
								blend( rust, ivory, ( .29f + .63f * ridge ) * ( .65f + .35f * enamel ) );
							return Glaze{ p, hue, .35f + .15f * enamel, .106f };
						} );
						// The proximal head meets the back of the throat.
						// Anterior slips tuck through the cartilage on either side.
						const V3 vertebra{ -4.f - .53f * r.z, sign * 2.f, r.x + 3.f };
						cord( 10, 9, 32, vertebra, rib( 0 ) + Z * 3, rib( .12f ), V3{ 4.8f, 7.9f, 4.2f },
							  bruise, shell );
						const V3 tip = rib( .97f );
						const V3 chest{ r.z * .36f, 6 * sign, tip.z + 5 };
						cord( 10, 8, 39, chest, tip + Z * 4 + Y * sign * 7, rib( .89f ),
							  V3{ 4.8f, 4.85f, 1.8f }, liver, wax, rank >= 2 ? .37f : 0 );
						cord( 12, 8, 39, rib( .48f ), rib( .71f ) - Z * 15, tip, V3{ 2.9f, 4.4f, .98f }, bruise,
							  lip, rank >= 2 ? .37f : 0 );
						// Torn whitish slips still span part of the costal arch.
						cord( 11, 8, 40, rib( .13f ), rib( .25f ) - Z * 14, rib( .46f ), V3{ .78f, 2, 1.1f },
							  lip, wax );
					}
				}

				part = 1;
				// Occiput, temples, broken visor flange and the wet inner return.
				// Sections run forwards, then back through the opening into the dark.
				// Fourth coordinate draws the brow down towards a split keystone.
				constexpr V4 skull[] = {
					{ -49, .4f, .5f, 0 },  { -48, 9, 8, 0 },	  { -46, 17, 16, .01f }, { -42, 29, 24, .06f },
					{ -35, 37, 33, .12f }, { -27, 44, 39, .17f }, { -18, 47, 42, .26f }, { -9, 49, 44, .41f },
					{ 0, 48, 43, .56f },   { 8, 47, 42, .63f },	  { 13, 46, 42, .74f },	 { 17, 45, 40, .81f },
					{ 21, 42, 39, .89f },  { 24, 41, 39, .96f },  { 25, 43, 41, 1 },	 { 29, 44, 42, 1 },
					{ 32, 44, 42, 1 },	   { 34, 42, 40, 1 },	  { 35, 40, 38, 1 },	 { 36, 41, 39, 1 },
					{ 39, 42, 39, 1 },	   { 42, 41, 38, 1 },	  { 43, 39, 36, 1 },	 { 42, 38, 34, .96f },
					{ 43, 36, 32, .9f },   { 47, 37, 32, .81f },  { 51, 36, 31, .77f },	 { 54, 34, 29, .72f },
					{ 54, 32, 27, .65f },  { 52, 31, 26, .61f },  { 49, 30, 25, .55f },	 { 46, 31, 25, .51f },
					{ 43, 30, 24, .48f },  { 41, 29, 23, .38f },  { 38, 27, 21, .25f },	 { 35, 24, 19, .14f },
					{ 34, 21, 16, .1f },   { 34, 14, 11, .03f },  { 34, 3, 4, 0 } };
				const auto visage = [&]( int i, float a ) {
					const V4 r = skull[i];
					const float c = cosf( a ), s = sinf( a ), lift = std::max( s, 0.f );
					const float cheek = sq( wave( 4 * a + .92f ) );
					const float median = expf( -23 * c * c );
					const float wrinkle = ( .65f * sinf( 15 * a + .17f * i ) + .47f * sinf( 9 * a + 2 * s ) ) *
										  ( i > 22 ? 1.63f : .73f );
					const float depth = 5 * lift - 11 * c * c + 2.4f * cheek + 4 * median * lift;
					const float y = r.y * c + ( 4 * cheek * c + 1.9f * s + c * wrinkle ) * r.w;
					const float z =
						183 + r.z * s + ( 3 * c - 4.2f * median * lift + 1.4f * cheek + s * wrinkle ) * r.w;
					return V3{ r.x + r.w * ( depth + wrinkle ), y, z };
				};
				const uint32_t occiput = uint32_t( mesh.vertices.size() );
				skin( 13, 112, 32, [&]( int i, float u, float a ) {
					const float seam = wave( 9 * a + .48f * i + .69f * sinf( 3 * a ) );
					const float spent = wave( 27 * a - u * 12 + 1.1f * sinf( 9 * a ) );
					const V3 p = visage( i, a ) + fan( a ) * ( 2.14f * peak( u ) * sq( seam ) );
					const V3 dye = blend( slate, patina, .32f + .62f * spent );
					return Glaze{ p, blend( dye, shell, sq( seam ) * ( .13f + .49f * u ) ), .37f, .083f };
				} );
				seal( occiput, 112, V3{ -49, 0, 183 }, -X, true );
				// Two ledges and a dark groove turn back into the cheeks.
				skin( 10, 112, 33, [&]( int i, float, float a ) {
					const float pits = wave( 12 * a + 1.32f * sinf( 9 * a ) + i * .54f );
					const float wipe = ( i == 3 || i == 7 || i == 8 ) ? .87f : .17f;
					const V3 under = blend( rust, patina, sq( pits ) );
					return Glaze{ visage( i + 13, a ), blend( under, copper, wipe * ( 1 - .43f * pits ) ),
								  .39f - .14f * wipe, .11f };
				} );
				skin( 15, 112, 40, [&]( int i, float u, float a ) {
					const float fold = wave( 23 * a + .54f * i + .63f * sinf( 8 * a ) );
					const float fullness = sq( std::max( 0.f, sinf( 4.3f * u ) ) );
					const float strain = fullness * ( .28f + .68f * fold ) * sinf( a );
					const V3 dye = blend( hollow, blend( liver, lip, fold ), .18f + .82f * fullness );
					const V3 p = visage( i + 23, a ) + fan( a ) * ( .95f * fold * fullness );
					return Glaze{ p, dye, .176f + .11f * fold, .076f, strain };
				} );

				// A broad zygomatic arch gives way to the thin exposed muscle
				// below. The two sides have different remnants of the shell.
				for ( float side : { -1.f, 1.f } ) {
					const float a = side > 0 ? 0.f : tau * .5f;
					const auto temple = [&]( int i, float v ) { return visage( i, a + side * v ); };
					const V3 joint = temple( 11, -.32f );
					cord( 21, 14, 32, temple( 4, .41f ), joint + Y * side * 26 + Z * 4, temple( 22, -.18f ),
						  V3{ 3.8f, 12, 3.9f }, patina, ivory );
					cord( 16, 12, 32, joint, joint + Y * side * 7 - Z * 21, temple( 26, -.94f ),
						  V3{ 4.7f, 8, 2.6f }, shell, wax );
					cord( 17, 11, 32, temple( 10, .52f ), temple( 17, .82f ) + X * 22 + Z * 16,
						  temple( 25, 1.54f ), V3{ 4, 7.3f, 2.4f }, rust, ivory );
					for ( int j = 0; j < 7; ++j ) {
						const float f = j / 6.f;
						const V3 upper = temple( 6 + j, .34f + .14f * f );
						const V3 lower = temple( 8 + j, -.59f - .45f * f );
						const V3 middle = blend( upper, lower, .59f ) + side * Y * ( 16 - 4 * f ) - X * 16;
						cord( 15, 9, 39, upper, middle, lower, V3{ 2.25f, 4.1f, 1.71f }, bruise,
							  j % 2 ? lip : wax, side * .72f );
					}
					// Soft, trailing strands peel away from the hinge.
					for ( int j = 0; j < ( side < 0 ? 7 : 4 ); ++j ) {
						const float f = .29f + .083f * j;
						const V3 start = temple( 19, -f );
						const V3 tip = start + Y * side * ( 6 + 6 * sinf( 2.3f * j ) ) -
									   Z * ( 33 + 12 * cosf( j * 3.6f ) ) - X * 12;
						cord( 13, 7, 40, start, start + Y * side * 20 - Z * 28 + X * 6, tip,
							  V3{ 1.8f, .65f, .09f }, bruise, wax, -.62f );
					}
				}

				// Upper arcade and broken lower arcade. The crowns flatten
				// into incisors in front and curl towards the eye at the sides.
				constexpr V3 tooth[] = { { 0, .82f, .65f },	   { .14f, 1.08f, .9f }, { .23f, .92f, .84f },
										 { .31f, 1, .86f },	   { .52f, .93f, .72f }, { .74f, .86f, .59f },
										 { .9f, .8f, .47f },   { .96f, .72f, .36f }, { 1, .55f, .22f },
										 { 1.02f, .08f, .06f } };
				for ( float row : { -1.f, 1.f } ) {
					for ( int j = -8; j <= 8; ++j ) {
						if ( ( row < 0 && ( j == -4 || j == 3 ) ) || ( row > 0 && j == 6 ) )
							continue;
						const float a = row * ( tau * .25f + .174f * j + .031f * row );
						const float canine = sq( wave( 1.07f * j + .71f * row ) );
						const float length = 7 + 4.7f * canine + 1.24f * cosf( 3.34f * j );
						const V3 root = visage( 28, a ) + fan( a ) * 2;
						const V3 edge = simd_cross( X, fan( a ) );
						skin( 9, 12, 32, [&]( int i, float, float v ) {
							const V3 cut = tooth[i];
							const float u = cut.x;
							const float w =
								( 2.74f + .34f * sinf( j * 4.3f ) ) * cut.y * ( 1 - .84f * canine * u );
							const float chip = .28f * sq( u ) * sinf( 3 * v + j );
							const V3 p = root + X * ( 2.2f * peak( u ) - 3 * cut.z * sinf( v ) ) +
										 edge * ( w * cosf( v ) + 1.32f * u * sinf( j * 3.91f ) ) -
										 fan( a ) * ( length * u + chip );
							const V3 stain = blend( liver, shell, .27f + .39f * wave( 4 * v + 2.4f * u ) );
							return Glaze{ p, blend( stain, ivory, std::min( 1.f, u * 1.42f ) ), .28f, .139f };
						} );
					}
				}

				// A pearl taking the shape of an eye. The vitreous surface
				// rises from the throat before the nacre contracts to a crosswise
				// notch. Keep the corneal pole on the 70.22 cm collision extent.
				constexpr V3 optic[] = { { 30, 6, 7 },
										 { 33, 14, 12 },
										 { 37, 19, 16 },
										 { 41, 20, 17.2f },
										 { 45, 20.6f, 17.7f },
										 { 48, 20.3f, 17.6f },
										 { 51, 19.7f, 17.3f },
										 { 54, 18.8f, 16.6f },
										 { 57, 17.9f, 15.7f },
										 { 59, 17.1f, 14.8f },
										 { 61, 16, 13.7f },
										 { 62.9f, 14.5f, 12.6f },
										 { 64, 13.1f, 11.9f },
										 { 64.6f, 12.8f, 11.4f },
										 { 65.1f, 12.3f, 10.9f },
										 { 65.7f, 11.8f, 10.4f },
										 { 66.3f, 11, 9.4f },
										 { 67.4f, 9.9f, 8.4f },
										 { 68.1f, 9.2f, 7.1f },
										 { 68.7f, 8.4f, 5.8f },
										 { 69, 8, 4.3f },
										 { 69.2f, 7.5f, 3.7f },
										 { 69.4f, 7, 3.2f },
										 { 69.6f, 6.6f, 2.84f },
										 { 69.9f, 5, 2 },
										 { 70.12f, 3, 1 },
										 { 70.20f, 1.3f, .62f } };
				skin( 26, 112, 40, [&]( int i, float u, float a ) {
					const V3 lens = optic[i];
					const float limbus = wave( 38 * a + 1.6f * sinf( 8 * a ) + i * .17f );
					const float fleck = wave( 17 * a - 4.3f * u );
					const float notch = std::max( 0.f, 1 - fabsf( 22.f - i ) * .25f );
					const float y = lens.y * cosf( a );
					const float z = lens.z * sinf( a ) * ( 1 - .72f * notch * sq( cosf( a ) ) );
					const V3 p{ lens.x, y, 183 + z + .157f * y + notch * .62f * cosf( 3 * a ) };
					V3 colour = blend( liver, milk, .31f + .054f * i + .097f * fleck );
					float light = .164f;
					if ( i == 13 || i == 14 )
						colour = blend( hollow, patina, .75f * limbus );
					else if ( i >= 15 && i <= 21 ) {
						colour = blend( patina, opalescent, .28f + .72f * limbus );
						if ( i >= 20 )
							colour = blend( copper, milk, .33f + .58f * fleck );
						light = .78f + .78f * limbus;
					} else if ( i >= 22 )
						colour = hollow * ( .42f + .26f * fleck );
					return Glaze{ p, colour, .111f + .085f * ( 1 - u ), light };
				} );

				seal( uint32_t( mesh.vertices.size() ) - 112, 112, V3{ 70.22f, 0, 183 }, X, false );

				// A ragged line of small blue sense organs and fine papillae
				// follows the mantle on the underside of the visor.
				for ( int j = 0; j < 23; ++j ) {
					const float a = 3.42f + .116f * j + .021f * sinf( 2.66f * j );
					const V3 attachment = visage( 25, a );
					const V3 bead = attachment + X * ( 6.7f + 1.29f * cosf( 2.82f * j ) ) + fan( a ) * 2.8f;
					cord( 7, 7, 39, attachment, attachment + fan( a ) * 5, bead, V3{ 1.3f, 1.08f, .81f }, liver,
						  wax, .48f );
					skin( 8, 11, 40, [&]( int i, float u, float v ) {
						const float r = .93f + .67f * wave( 1.57f * j );
						const float b = ( u - .5f ) * 3.07f;
						const V3 p = bead + r * ( X * sinf( b ) + fan( v ) * cosf( b ) );
						const V3 dye = i < 4 ? patina : i < 7 ? opalescent : hollow;
						return Glaze{ p, dye, .142f, i == 5 || i == 6 ? .52f : .084f };
					} );
					for ( float side : { -1.f, 1.f } ) {
						const float phi = a + side * .037f;
						const V3 start = visage( 24, phi );
						const float fall = 8.f + 9.f * wave( j * 3.7f + 1.6f * side );
						const V3 end = start + X * 8 + fan( phi ) * fall;
						cord( 8, 6, 39, start, start + X * 13 + fan( phi ) * 6, end, V3{ .84f, .57f, .065f },
							  lip, ivory, -.85f );
					}
				}

				part = 2;
				// Gill plume growing through the sagittal suture. Flattened
				// leaves diverge from the 218 cm pivot, exposing a raised rachis.
				// Each torn edge follows its own fold. The median leaf sets
				// the silhouette height used by the encounter.
				for ( int j = -7; j <= 7; ++j ) {
					const float seed = 2.39f * j, spread = j / 7.f;
					const float top =
						j == 0 ? 238.58298f : 236.f - 8 * sq( spread ) - 3.72f * sinf( seed ) * sinf( seed );
					const V3 root = plume + V3{ -7 + 5 * sinf( seed ), 15 * spread, -7 };
					const V3 tip{ -21.f + 17 * sinf( seed ), 54 * spread + 2 * cosf( seed ), top };
					const auto leaf = [&]( float u, float a ) {
						const float s = peak( u ), t = 1 - u;
						const float ripple = wave( a * 3 + 11 * u + seed );
						const float vane = ( .081f + 5.7f * s * ( .6f + .45f * u ) ) * ( .65f + .53f * ripple );
						const V3 mid = root * t + tip * u + X * ( s * ( 8 + 4 * sinf( seed ) ) ) +
									   Y * ( s * ( 7 * spread + 2 * cosf( 7 * u ) ) );
						const V3 line = radial( seed * .24f + u * 1.3f );
						return mid + vane * ( line * cosf( a ) + simd_cross( Z, line ) * sinf( a ) * .41f );
					};
					skin( 17, 14, 39, [&]( int, float u, float a ) {
						const float fold = wave( a * 3 + 11 * u + seed );
						const V3 p = leaf( u, a );
						const V3 mass = blend( bruise, j % 3 ? lip : patina, .18f + .82f * fold );
						const V3 dye = blend( mass, ivory, sq( u ) * ( .38f + .5f * fold ) );
						return Glaze{ p, dye, .316f, .128f, .82f * sq( peak( u ) ) * sinf( seed ) };
					} );
					cord( 12, 7, 32, root, blend( root, tip, .46f ) + V3{ 13, spread * 16, 7 },
						  leaf( .88f, .23f ), V3{ 1.92f, 1.43f, .48f }, rust, ivory );
				}
				break;
			}
			case 3: {
				// Clatterking. The two halves of the maxilla have parted and turned on
				// end. The vault between them opens directly into the branchial chamber.
				constexpr V3 soot{ .014f, .009f, .024f }, clotted{ .139f, .021f, .032f },
					vermilion{ .52f, .067f, .038f }, salmon{ .74f, .235f, .14f }, chalk{ .795f, .635f, .395f },
					horn{ .41f, .223f, .104f }, grape{ .093f, .044f, .081f }, shale{ .061f, .105f, .124f },
					oyster{ .64f, .678f, .551f }, viridian{ .049f, .345f, .297f }, ice{ .611f, .995f, .831f };
				const auto square = []( float t ) { return t * t; };
				const auto gleam = []( float t ) { return .5f + .5f * cosf( t ); };
				const auto arch = []( float t ) { return 4 * t * ( 1 - t ); };
				const auto bow = []( V3 a, V3 b, V3 c, float t ) {
					return a * ( 1 - t ) * ( 1 - t ) + b * ( 2 * t * ( 1 - t ) ) + c * t * t;
				};
				// Seal the narrow ends with single fans. Use the actual cut plane of
				// each skewed ring, including sloping roots and the flat toe pads.
				const auto closePole = [&]( uint32_t first, uint32_t count, bool back ) {
					Vertex centre = mesh.vertices[first];
					V3 sum{};
					for ( uint32_t i = 0; i < count; ++i )
						sum += mesh.vertices[first + i].p.xyz;
					centre.p.xyz = sum / float( count );
					V3 normal{};
					for ( uint32_t i = 0; i < count; ++i ) {
						const V3 a = mesh.vertices[first + i].p.xyz - centre.p.xyz;
						const V3 b = mesh.vertices[first + ( i + 1 ) % count].p.xyz - centre.p.xyz;
						normal += simd_cross( a, b );
					}
					centre.n.xyz = simd_normalize( back ? -normal : normal );
					const uint32_t index = uint32_t( mesh.vertices.size() );
					mesh.vertices.push_back( centre );
					for ( uint32_t i = 0; i < count; ++i ) {
						const uint32_t a = first + i, b = first + ( i + 1 ) % count;
						mesh.indices.insert( mesh.indices.end(), { index, back ? b : a, back ? a : b } );
					}
				};
				const auto closed = [&]( int rows, int sides, int material, auto sample ) {
					const uint32_t base = uint32_t( mesh.vertices.size() );
					skin( rows, sides, material, sample );
					closePole( base, sides, true );
					closePole( base + rows * sides, sides, false );
				};
				// A triangular keel in hard cuticle becomes two soft flutes on the tendon.
				// The middle radius controls the belly, the last two parameters its flatness
				// and the displacement at the midpoint of a soft span.
				const auto sinew = [&]( int rows, int sides, int mat, V3 a, V3 b, V3 c, V3 radii, V3 rootColour,
										V3 tipColour, float flat = 1.f, float flex = 0.f ) {
					const V3 span = c - a;
					V3 side = simd_cross( span, b - a );
					if ( simd_length_squared( side ) < .0001f )
						side = simd_cross( span, fabsf( span.x ) < .8f * simd_length( span ) ? X : Y );
					side = simd_normalize( side );
					closed( rows, sides, mat, [&]( int, float u, float v ) {
						const V3 t = simd_normalize( blend( b - a, c - b, u ) );
						const float relief = gleam( ( mat == 32 ? 3 : 2 ) * v + u * 1.7f );
						const float r =
							( radii.x * square( 1 - u ) + 2 * u * ( 1 - u ) * radii.y + radii.z * u * u ) *
							( .85f + .21f * relief );
						const V3 p = bow( a, b, c, u ) +
									 r * ( side * cosf( v ) + simd_cross( t, side ) * flat * sinf( v ) );
						const V3 col = blend( rootColour, tipColour, u ) * ( .69f + .36f * relief );
						return Glaze{ p, col, mat == 40 ? .158f : .336f, .078f, flex * square( arch( u ) ) };
					} );
				};

				part = 0;
				// Six different knees per side, each above the original paving mark.
				// The short first pair folds in against the cheeks. The rearmost tibiae
				// flare out and back underneath so their joints show between the others.
				constexpr V3 knees[] = { { 91, 73, 115 },  { 61, 103, 90 },	 { 31, 128, 117 },
										 { -9, 151, 100 }, { -55, 145, 79 }, { -94, 107, 98 } };
				// Along the shaft, breadth, depth. Opposed ends swell around the flexure,
				// then return under the lip. The heavier front and back walls wear unevenly.
				constexpr V3 cuff[] = { { -.05f, .32f, .36f }, { 0, .79f, .87f },	   { .047f, 1, .95f },
										{ .105f, .95f, .87f }, { .16f, .73f, .76f },   { .25f, .67f, .84f },
										{ .34f, .63f, .9f },   { .445f, .61f, .91f },  { .56f, .58f, .8f },
										{ .67f, .55f, .69f },  { .78f, .57f, .64f },   { .82f, .61f, .62f },
										{ .86f, .71f, .78f },  { .92f, .9f, .91f },	   { .965f, .83f, .82f },
										{ .99f, .64f, .71f },  { 1.018f, .34f, .43f }, { 1.029f, .18f, .15f } };
				constexpr V3 claw[] = { { 0, .24f, 0 },			{ 0, 1.83f, 0 },		{ .24f, 2.16f, -.09f },
										{ 1, 2.4f, -.28f },		{ 2.3f, 2.55f, -.33f }, { 4.4f, 2.7f, -.36f },
										{ 7.5f, 2.81f, -.19f }, { 11, 3.24f, .06f },	{ 15, 3.58f, .14f },
										{ 19, 3.45f, .19f },	{ 22, 3.8f, .15f },		{ 25, 5.1f, .07f },
										{ 28, 4.47f, .01f },	{ 31, 2.34f, 0 } };
				for ( float s : { -1.f, 1.f } )
					for ( int j = 0; j < 6; ++j ) {
						const float x = 65.f - 26 * j, seed = s * 1.6f + j * 4.27f;
						const V3 pad{ x * 1.8f, s * ( 112 + 6 * j ), 0 };
						const V3 joint = knees[j] * V3{ 1, s, 1 } +
										 V3{ 3 * cosf( seed ), 4 * sinf( seed ), 5 * cosf( seed + .6f ) };
						const V3 socket{ x * .78f, s * ( 41 - 12 * square( x / 65 ) ), 72 + 5 * sinf( seed ) };
						const V3 ankle = pad + V3{ -x * .13f, s * ( 10 + 8 * cosf( seed ) ), 28 };
						const V3 haunch = socket + V3{ x * .17f, s * 14, -7 };
						const float scale = 1.12f - j * .063f;
						sinew( 12, 10, 39, socket - Y * s * 6, haunch - Z * 6,
							   haunch + ( joint - haunch ) * .25f, V3{ 10, 17, 5 } * scale, grape, salmon,
							   .84f );
						const auto shaft = [&]( V3 a, V3 b, V3 c, float width, bool upper ) {
							closed( 17, upper ? 16 : 13, 32, [&]( int i, float, float angle ) {
								const V3 section = cuff[i];
								const float u = section.x;
								const V3 t = simd_normalize( blend( b - a, c - b, u ) );
								const V3 up = simd_normalize( simd_cross( t, X ) ) * s;
								const V3 forward = simd_cross( up, t );
								const float v = angle + .62f * u + .22f * seed;
								const float ridge = square( gleam( 3 * v + .29f * sinf( 6 * u ) ) );
								const float wear = gleam( 31 * u + 3 * v + seed + 1.4f * cosf( 7 * v + seed ) );
								const float spur =
									( i == 13 || i == 3 ) ? square( square( gleam( v + .5f * seed ) ) ) : 0;
								const float r = width * ( .85f + .21f * ridge + .067f * wear + .43f * spur );
								const V3 p = bow( a, b, c, u ) + r * ( forward * cosf( v ) * section.y +
																	   up * sinf( v ) * section.z );
								const float bloom = square( gleam( 9.2f * u + 1.4f * sinf( 3 * v ) + seed ) );
								const float bare = .16f + .34f * ridge + .45f * bloom;
								V3 col = blend( upper ? clotted : shale,
												blend( horn, chalk, .21f + .79f * wear ), bare );
								if ( i <= 1 || i >= 15 )
									col = blend( soot, clotted, wear );
								return Glaze{ p, col * ( 1.17f - .095f * j ), .269f + .166f * wear, .072f };
							} );
						};
						shaft( haunch, blend( haunch, joint, .36f ) + V3{ 5, s * 9, -5 }, joint, 11.7f * scale,
							   true );
						shaft( joint, blend( joint, ankle, .62f ) + V3{ -5, s * 14, 5 }, ankle, 8.47f * scale,
							   false );
						// The heel bends past the toe. Its first two rings share the deck.
						closed( 13, 14, 32, [&]( int i, float u, float v ) {
							const V3 r = claw[i];
							const V3 p = pad + ( ankle - pad ) * ( r.x / 28 ) + Y * ( s * r.z * 13 ) +
										 V3{ .84f * cosf( v ), sinf( v ), 0 } *
											 ( r.y * ( 1 + .15f * cosf( 3 * v + seed ) ) );
							return Glaze{ p, blend( soot, blend( shale, horn, gleam( v + seed ) ), u ),
										  .24f + .11f * u, .047f };
						} );
						// The exposed flexor takes a shorter route inside each hinged bend.
						sinew( 9, 8, 40, blend( haunch, joint, .69f ), joint - Z * 12,
							   blend( joint, ankle, .24f ), V3{ 3, 8, 2 } * scale, clotted, salmon, .78f );
						sinew( 10, 7, 39, haunch, blend( haunch, joint, .5f ) - Z * 17, joint - Z * 3,
							   V3{ 2.7f, 4.75f, 1.58f } * scale, vermilion, chalk, .47f );
						sinew( 10, 8, 32, joint - Z * 3, joint + V3{ 1, s * 4, 13 },
							   joint + V3{ -3, s * 13, 13 + 6 * cosf( seed ) }, V3{ 6, 4.1f, .15f } * scale,
							   horn, chalk );
						for ( int k = 0; k < 3; ++k ) {
							const V3 anchor = bow( joint, blend( joint, ankle, .62f ) + V3{ -5, s * 14, 5 },
												   ankle, .18f + .125f * k );
							sinew( 7, 7, 32, anchor, anchor + V3{ 1, s * 7, 3 },
								   anchor + V3{ -2, s * ( 10.f + 3 * sinf( seed + k ) ), 9.f - 2 * k },
								   V3{ 3.7f, 2.3f, .1f } * scale, clotted, horn );
						}
					}

				part = 1;
				// A single continuous shell. Sections from the tail to the cleft and
				// down into the pharynx give X, half breadth, half height and centre Z.
				constexpr V4 vault[] = {
					{ -75, .32f, .4f, 73 }, { -74, 11, 9, 73 },	 { -71, 25, 14, 73 }, { -67, 34, 17, 74 },
					{ -63, 39, 21, 74 },	{ -57, 46, 22, 76 }, { -51, 52, 24, 77 }, { -44, 54, 24, 77 },
					{ -39, 56, 26, 78 },	{ -33, 58, 28, 79 }, { -27, 58, 29, 79 }, { -19, 56, 29, 79 },
					{ -12, 58, 32, 79 },	{ -4, 61, 33, 79 },	 { 4, 63, 32, 79 },	  { 11, 60, 29, 79 },
					{ 18, 62, 27, 79 },		{ 25, 61, 26, 79 },	 { 32, 57, 25, 78 },  { 38, 55, 26, 77 },
					{ 43, 51, 29, 75 },		{ 48, 48, 31, 74 },	 { 52, 46, 33, 72 },  { 56, 45, 36, 71 },
					{ 61, 40, 37, 70 },		{ 65, 37, 38, 70 },	 { 67, 33, 37, 69 },  { 71, 31, 39, 68 },
					{ 76, 29, 40, 68 },		{ 83, 28, 38, 68 },	 { 86, 26, 36, 68 },  { 85, 23, 34, 68 },
					{ 82, 21, 33, 68 },		{ 77, 20, 32, 68 },	 { 76, 19, 30, 68 },  { 72, 18, 30, 68 },
					{ 69, 18, 28, 68 },		{ 66, 17, 26, 68 },	 { 63, 16, 24, 68 },  { 59, 16, 23, 68 },
					{ 56, 14, 20, 68 },		{ 54, 10, 17, 68 },	 { 53, 6, 13, 68 },	  { 52, 2, 8, 68 },
					{ 51, .2f, .22f, 68 } };
				const auto face = [&]( int i, float a ) {
					const V4 r = vault[i];
					const float ta = cosf( a ), tb = sinf( a ),
								lip = std::clamp( ( i - 19 ) * .125f, 0.f, 1.f ) *
									  std::clamp( ( 44 - i ) * .2f, 0.f, 1.f );
					const float rib = gleam( .81f * i + 2.6f * tb + 1.4f * ta );
					const float keel = square( gleam( 8 * a + .31f * i ) );
					const float archway = 1 - .17f * tb + .11f * cosf( 4 * a + .4f );
					const float shellWidth = .937f + .065f * keel + .043f * rib;
					const float cheek = .38f * sinf( 13 * a + .31f * i ) + sinf( 3 * a + 1 );
					const float x = r.x + lip * ( 4.3f * ta - 4.9f * tb * tb + 1.15f * cheek );
					const float y = r.y * ta * ( ( 1 - lip ) * shellWidth + lip * archway ) +
									lip * ( 1.89f * sinf( 3 * tb + .6f ) - 1.14f * tb );
					const float z = r.w +
									r.z * tb * ( ( 1 - lip ) * ( .948f + .112f * rib + .049f * keel ) + lip ) +
									lip * ( ta * 3.16f + cheek );
					return V3{ x, y, z };
				};
				// Match the boundary positions exactly as cuticle turns to mucosa.
				const uint32_t tail = uint32_t( mesh.vertices.size() );
				skin( 27, 112, 32, [&]( int i, float, float a ) {
					const float keel = gleam( 8 * a + .31f * i ),
								ridge = gleam( .81f * i + 2.6f * sinf( a ) + 1.4f * cosf( a ) );
					const float stain = gleam( 17 * a + 1.8f * sinf( 9 * a + .57f * i ) + .46f * i );
					const V3 dark = blend( grape, shale, .5f + .49f * sinf( a ) );
					V3 col = blend( dark, blend( horn, chalk, stain ), .09f + .38f * keel + .32f * ridge );
					if ( i > 20 )
						col = blend( col, blend( clotted, chalk, square( keel ) ), ( i - 20 ) / 7.f );
					return Glaze{ face( i, a ), col, .367f + .12f * stain, .077f };
				} );
				skin( 17, 112, 40, [&]( int j, float u, float a ) {
					const float fold = gleam( 24 * a + 1.36f * sinf( 9 * a ) + j * .61f );
					const float vein = gleam( 37 * a + 4 * u + 1.83f * sinf( 13 * a ) );
					const V3 lip = blend( clotted, salmon, .19f + .41f * fold + .23f * vein );
					const float muscle = j == 0 || j >= 14 ? 0 : arch( j / 14.f );
					const V3 p = face( 27 + j, a ) - fan( a ) * ( .77f * fold * muscle );
					return Glaze{ p, blend( lip, soot, std::min( 1.f, 1.86f * u ) ), .171f + .12f * vein, .09f,
								  muscle * ( .39f + .47f * fold ) };
				} );
				closePole( uint32_t( mesh.vertices.size() ) - 112, 112, false );
				closePole( tail, 112, true );
				// Fluted gill covers sweep around the trunk and recede into each leg socket.
				// The lower edge lifts in front to expose the interleaved red lamellae.
				for ( float s : { -1.f, 1.f } ) {
					for ( int j = 0; j < 6; ++j ) {
						const int row = 5 + j * 3;
						const float seed = 1.73f * j + s;
						const auto ribSite = [&]( float u ) {
							const float a = 1.3f - u * 1.73f;
							const V3 side{ 0, s * cosf( a ), sinf( a ) };
							const float phi = s < 0 ? tau * .5f - a : a;
							return face( row, phi ) + side * ( 6.3f * arch( u ) - 2.4f ) +
								   X * ( 10 * sinf( 4.1f * u ) - 6 * u );
						};
						closed( 21, 12, 32, [&]( int, float u, float v ) {
							const V3 tangent = simd_normalize( ribSite( u + .001f ) - ribSite( u - .001f ) );
							const V3 out = simd_normalize( simd_cross( tangent, X ) ) * -s;
							const float ridge = gleam( 3 * v + u * 1.36f ),
										edge = gleam( 22 * u + seed + 1.8f * sinf( v ) );
							const float r =
								( .93f + .19f * edge ) * ( .77f + 5.1f * arch( u ) + 1.68f * gleam( 7 * u ) );
							const V3 p = ribSite( u ) + r * ( simd_cross( out, tangent ) * cosf( v ) +
															  out * sinf( v ) * .68f );
							const V3 col =
								blend( horn, chalk, ( .11f + .77f * ridge ) * ( .42f + .57f * edge ) );
							return Glaze{ p, col, .4f + .11f * edge, .088f };
						} );
						const V3 rim = ribSite( .6f );
						sinew( 10, 8, 39, ribSite( .32f ), rim + V3{ 14, s * 11, -6 }, ribSite( .91f ),
							   V3{ 2, 11, 1.8f }, vermilion, clotted, .48f, .83f );
						sinew( 8, 8, 32, rim - Y * s * 3, rim + V3{ -3, s * 9, 4 },
							   rim + V3{ -13, s * ( 9 + 5 * cosf( seed ) ), 11 }, V3{ 5.1f, 3.6f, .08f }, horn,
							   chalk );
					}
				}

				// Hooked cheeks fold back from the cleft. Four masseter slips fan
				// out from each split jaw hinge. One process snapped above the gum.
				for ( float s : { -1.f, 1.f } ) {
					const V3 hinge{ 43, s * 39, 81 }, chin{ 85, s * 24, 33 };
					const V3 elbow{ 77, s * 57, 61 }, tip = s > 0 ? V3{ 94, s * 14, 57 } : V3{ 94, s * 11, 73 };
					sinew( 21, 16, 32, hinge, elbow + Z * 6, chin, V3{ 11, 15, 6.6f }, horn, chalk, .78f );
					sinew( 16, 12, 32, chin - Z * 2, chin + V3{ 12, -s * 6, 7 }, tip,
						   V3{ 7, 4.8f, s > 0 ? 1.14f : .11f }, chalk, horn, .81f );
					for ( int j = 0; j < 4; ++j ) {
						const V3 end = bow( hinge, elbow + Z * 6, chin, .4f + .15f * j );
						const V3 root = face( 24, ( s > 0 ? .58f : tau * .5f - .58f ) + s * .18f * j );
						sinew( 15, 9, 39, root, blend( root, end, .34f ) + V3{ 9, s * 14, 5 }, end,
							   V3{ 6, 4.9f, 2 }, salmon, clotted, .51f, .64f );
						sinew( 8, 7, 32, end - Z * 4, end + V3{ 3, s * 6, -3 },
							   end + V3{ 5, s * 9, -12.f - 2 * j }, V3{ 3.7f, 2, .09f }, horn, chalk );
					}
				}

				// Broad incisal edges are chipped on opposite corners. A second cusp
				// emerges at each canine. Leave two decayed sockets open to the throat.
				constexpr V3 tooth[] = { { -.19f, .61f, .67f }, { .02f, .78f, .83f }, { .14f, .88f, .93f },
										 { .29f, 1, 1 },		{ .47f, .94f, .93f }, { .72f, .89f, .83f },
										 { .91f, .8f, .63f },	{ .98f, .73f, .47f }, { 1, .045f, .044f } };
				for ( float s : { -1.f, 1.f } ) {
					for ( int j = -6; j <= 6; ++j ) {
						const float seed = 3.76f * j + s;
						const float angle = .145f * j + .00089f * j * j * j + .035f * s;
						const float a = s > 0 ? angle : tau * .5f - angle;
						const V3 root = face( 32, a ) + X * 2;
						const bool missing = ( s > 0 && j == 4 ) || ( s < 0 && j == -2 );
						const float canine = std::abs( j ) == 3 ? 1.f : 0.f;
						const float length = missing ? 2.6f
													 : 10.81f - 4.25f * square( j / 6.f ) + 6.85f * canine +
														   2.16f * cosf( seed );
						closed( 8, 13, 32, [&]( int i, float, float v ) {
							const V3 ring = tooth[i];
							const float u = ring.x, cut = square( u ) * sinf( 3 * v + seed );
							const float width = ( 2.32f + .21f * sinf( seed ) ) * ( 1 - .84f * canine * u );
							const float z =
								width * ring.y * cosf( v ) - u * ( .26f * j + 1.21f * sinf( seed ) );
							const V3 p = root + Z * z -
										 Y * ( s * ( u * length + .44f * cut + u * z * .27f * cosf( seed ) ) ) +
										 X * ( -s * 3.13f * ring.z * sinf( v ) + 3.31f * arch( u ) +
											   u * ( 2.11f + sinf( seed ) ) );
							const V3 stain = blend( clotted, horn, .19f + .71f * gleam( 5 * v + seed ) );
							const float shade =
								missing ? .12f : std::clamp( .31f + u + .17f * sinf( seed + 3 * v ), 0.f, 1.f );
							return Glaze{ p, blend( stain, chalk, shade ), .284f + .068f * cut, .126f };
						} );
						if ( j == -3 || j == 3 )
							sinew( 9, 8, 32, root - X * 2, root - Y * s * 8 + X * 3, root - Y * s * 13 - Z * 5,
								   V3{ 2, 3, .09f }, horn, chalk );
					}
					// Viscous threads stretch across only a few gaps, behind the enamel.
					for ( int j = 0; j < 3; ++j ) {
						const float a = -.82f + .78f * j + .21f * s;
						const V3 start = face( 34, a ), end = face( 34, tau * .5f - a - .24f * s );
						sinew( 10, 6, 40, start, blend( start, end, .42f ) + V3{ 5, 2 * s, -8.f - 2 * j }, end,
							   V3{ .85f, .08f, .53f }, salmon, oyster, .76f, -.58f );
					}
				}
				// The ventral fold curls forwards, then hangs down under its own root.
				closed( 22, 20, 40, [&]( int, float u, float v ) {
					const V3 a{ 56, 0, 60 }, b{ 97, -9, 53 }, c{ 86, 7, 15 };
					const V3 t = simd_normalize( blend( b - a, c - b, u ) );
					const V3 up = simd_normalize( simd_cross( t, Y ) );
					const float furrow = gleam( 6 * v + 1.6f * sinf( 7 * u + v ) ),
								puff = gleam( 29 * u + 2 * cosf( v ) );
					const float r = ( .93f + .11f * furrow + .09f * puff ) *
									( 8.15f * ( 1 - u ) + 3.31f * arch( u ) + .21f );
					const V3 p =
						bow( a, b, c, u ) + r * ( simd_cross( up, t ) * cosf( v ) + up * sinf( v ) * .64f );
					return Glaze{ p,
								  blend( clotted, salmon, ( .18f + .57f * furrow ) * ( .51f + .44f * puff ) ),
								  .176f, .113f, -.88f * arch( u ) };
				} );

				// Peduncles grow from the original paired bearings. Thick proximal
				// sheaths taper into separate tendon slips under the socket floor.
				for ( float s : { -1.f, 1.f } ) {
					part = s < 0 ? 2 : 3;
					const V3 pivot{ 28, 12 * s, 91 }, bend{ 27, 39 * s, 133 }, eyeBase{ 53, 34 * s, 153 };
					const auto stalk = [&]( float u, float a ) {
						const V3 t = simd_normalize( blend( bend - pivot, eyeBase - bend, u ) );
						const V3 lateral = simd_normalize( simd_cross( t, X ) );
						const float lobe = gleam( 5 * a + 4 * u + .23f * cosf( 21 * u ) );
						const float fold = square( gleam( 46 * u + .9f * cosf( 2 * a + 3 * u ) ) );
						const float r = ( 12.5f - 7.6f * arch( u ) + 1.6f * fold ) * ( 1 + .21f * lobe ) *
										( 1 - .79f * square( square( square( u ) ) ) );
						return bow( pivot, bend, eyeBase, u ) +
							   r * ( lateral * cosf( a ) + simd_cross( t, lateral ) * sinf( a ) * .79f );
					};
					closed( 34, 26, 39, [&]( int, float u, float v ) {
						const float line = gleam( 5 * v + 4 * u + .23f * cosf( 21 * u ) );
						const float vein = gleam( 9 * v + 1.91f * sinf( v * 3 + 11 * u ) );
						return Glaze{ stalk( u, v ),
									  blend( grape, blend( salmon, chalk, .49f * vein ), square( line ) ),
									  .319f - .067f * vein, .083f, .55f * line * arch( u ) };
					} );
					for ( int j = 0; j < 5; ++j ) {
						const float a = j * tau / 5 + s * .33f;
						sinew( 14, 8, j % 2 ? 39 : 32, stalk( .19f, a ),
							   stalk( .46f, a - .28f ) + V3{ -6, 5 * s, 3 }, stalk( .95f, a - .63f ),
							   V3{ 3.8f, 1.28f, 2.9f }, j % 2 ? salmon : horn, chalk, .66f, j % 2 ? .47f : 0 );
					}
					// A ragged bony brow overhangs a tilted palpebral opening. The
					// lower lid, stretched at the outer corner, shows its pink return.
					constexpr V3 lid[] = {
						{ -15, 1.2f, 1.1f },	{ -13, 6, 5 },			{ -9, 11, 9 },
						{ -3, 14, 11 },			{ 1, 16, 12 },			{ 4, 16.4f, 12.1f },
						{ 6, 15.6f, 11.4f },	{ 7, 14.8f, 10.7f },	{ 7.6f, 15, 10.3f },
						{ 9, 14.8f, 9.3f },		{ 10, 14, 8.4f },		{ 11, 13.3f, 8.1f },
						{ 11.6f, 12.2f, 7.9f }, { 10.6f, 11.2f, 7.3f }, { 10.1f, 10.7f, 6.8f } };
					const auto orbit = [&]( int i, float a ) {
						const V3 h = lid[i];
						const float tense = std::clamp( ( i - 5 ) * .14f, 0.f, 1.f );
						const float y = h.y * cosf( a ), lift = sinf( a );
						const float shift = tense * ( 1.75f * lift + .41f * sinf( 5 * a ) );
						const float z =
							h.z * lift * ( 1 - tense * ( .28f * square( cosf( a ) ) + .095f * s ) ) +
							s * y * ( .109f + .136f * tense ) + shift * .24f;
						return V3{ 57 + h.x + shift, 34 * s + y, 156.2f + z };
					};
					const uint32_t occiput = uint32_t( mesh.vertices.size() );
					skin( 14, 76, 39, [&]( int i, float, float a ) {
						const float crease = gleam( 12 * a + .61f * i + sinf( 6 * a ) );
						V3 col = blend( grape, blend( horn, chalk, crease ),
										( .49f + .31f * sinf( a ) ) * gleam( 1.4f * i ) );
						if ( i >= 10 )
							col = i <= 11 ? blend( clotted, salmon, crease ) : blend( clotted, soot, .64f );
						return Glaze{ orbit( i, a ), col, i < 10 ? .347f : .198f, .070f };
					} );
					// Radial iris fibres dive towards a scalloped, eccentrically placed
					// pupil. Sclera and lid share a real edge all round the tilted eye.
					skin( 16, 76, 40, [&]( int i, float u, float a ) {
						const V3 rim = orbit( 14, a );
						const float spoke = gleam( 29 * a + .34f * i + 1.86f * sinf( 7 * a ) );
						const float whorl = gleam( 9 * a + .63f * i );
						const float radius = 1 - u;
						const float notch =
							1 - .61f * square( std::clamp( ( i - 8 ) / 5.f, 0.f, 1.f ) ) * square( cosf( a ) );
						V3 p = blend( rim, V3{ 73, 32.1f * s, 155.3f }, u );
						p.x += 2.2f * arch( u );
						p.y += radius * ( notch - 1 ) * 10.7f * cosf( a );
						p.z += radius * .27f * arch( u ) * sinf( 4 * a );
						if ( i == 16 )
							p += fan( a ) * .04f;
						V3 pigment = blend( grape, oyster, .24f + .63f * whorl );
						float light = .16f;
						if ( i == 4 )
							pigment = shale;
						if ( i >= 5 && i < 12 ) {
							pigment = blend( viridian, ice, .13f + .63f * spoke + .23f * whorl );
							light = .91f + .49f * spoke;
						}
						if ( i >= 12 ) {
							pigment = soot * .45f;
							light = .018f;
						}
						return Glaze{ p, pigment, .108f + .061f * radius, light };
					} );
					closePole( uint32_t( mesh.vertices.size() ) - 76, 76, false );
					closePole( occiput, 76, true );
					for ( int j = 0; j < 6; ++j ) {
						const float a = .32f + .51f * j;
						const V3 root = orbit( 5, a ) - Z * 1.45f;
						sinew( 8, 7, 32, root, root + V3{ -4, s * 4, 2.1f },
							   root + V3{ -10, s * 9, -.6f + sinf( 6 * a ) }, V3{ 1.45f, 2, .07f }, horn, chalk,
							   .66f );
					}
				}

				part = 4;
				// The crest is a torn branchial fan. Bone rays continue beyond each
				// scallop. All of the web roots tip about the same 112 cm bearing.
				constexpr V3 rays[] = { { -31, -59, 134 }, { -21, -45, 152 },	   { -17, -26, 143 },
										{ -9, -12, 164 },  { -15, 0, 170.51999f }, { -19, 13, 158 },
										{ -15, 27, 148 },  { -25, 44, 154 },	   { -39, 53, 128 } };
				const auto ray = [&]( int j, float u ) {
					const float k = j - 4.f;
					const V3 base = comb + V3{ -5, 3 * k, -11 };
					const V3 mid = comb + V3{ 6 * cosf( j * 3.7f ) - 15, 5 * k, 9 + 4 * cosf( j * 2.39f ) };
					return bow( base, mid, rays[j], u );
				};
				for ( int j = 0; j < 9; ++j ) {
					closed( 18, 13, 32, [&]( int, float u, float v ) {
						const float relief = gleam( 3 * v + 4 * u ),
									seam = gleam( 26 * u + .42f * cosf( 2 * v ) );
						const float radius =
							( .08f + 5.3f * ( 1 - u ) + 1.08f * arch( u ) * seam ) * ( .75f + .34f * relief );
						const V3 p = ray( j, u ) + radial( v ) * V3{ 1.38f, .79f, 1 } * radius;
						const V3 root = blend( grape, horn, .16f + .66f * seam );
						return Glaze{ p, blend( root, chalk, u * ( .35f + .65f * relief ) ), .341f, .1f };
					} );
					for ( float s : { -1.f, 1.f } ) {
						const V3 a = ray( j, .67f + s * .115f );
						sinew( 8, 7, 32, a, a + V3{ -4, 2 * s, 5 },
							   a + V3{ -13, 4 * s, 8 + 1.8f * cosf( j + s ) }, V3{ 3, 2.6f, .11f }, horn,
							   chalk );
					}
					if ( j == 8 )
						continue;
					// Cross the membrane once on the front and once on the back.
					// The pale ribs hold the edges. Darker, thinner scallops bow forward.
					const uint32_t web = uint32_t( mesh.vertices.size() );
					skin( 15, 24, 39, [&]( int, float u, float v ) {
						const float h = .5f + .5f * cosf( v ), fold = gleam( 4 * v + .51f * cosf( 9 * u ) + j );
						const float notch = square( gleam( 5 * v + 1.26f * j ) );
						const float reach = .83f - arch( h ) * ( .23f + .087f * fold + .11f * notch );
						const float along = u * reach;
						const float bowing = arch( h ) * arch( u );
						const V3 p =
							blend( ray( j, along ), ray( j + 1, along ), h ) +
							X * ( bowing * ( 1.1f + 2.69f * fold ) - sinf( v ) * ( .58f + .41f * fold ) );
						const V3 col = blend( clotted, blend( vermilion, salmon, u ), .18f + .72f * fold );
						return Glaze{ p, col, .26f + .084f * fold, .121f, .93f * bowing };
					} );
					// Close each scallop between corresponding front and back sites.
					// A triangle fan would reach across the concave notches.
					for ( uint32_t k = 0; k < 12; ++k ) {
						const uint32_t a = web + 15 * 24 + k, b = web + 15 * 24 + ( 24 - k ) % 24;
						if ( k )
							mesh.indices.insert( mesh.indices.end(), { a, a + 1, b } );
						if ( k < 11 )
							mesh.indices.insert( mesh.indices.end(), { a + 1, web + 15 * 24 + 23 - k, b } );
					}
				}
				break;
			}
			case 4: {
				// Cholera Rose. Its column has grown an open thorax. The same pale
				// costal arches reappear in the swollen partitions of the oral disc.
				constexpr V3 abyss{ .008f, .004f, .012f }, bruise{ .077f, .012f, .033f },
					carmine{ .356f, .027f, .048f }, muscle{ .545f, .103f, .088f }, wax{ .707f, .423f, .296f },
					marrow{ .65f, .538f, .367f }, brine{ .032f, .076f, .079f }, shale{ .132f, .174f, .149f };
				const auto wave01 = []( float t ) { return .5f + .5f * cosf( t ); };
				const auto bow = []( float u ) { return 4 * u * ( 1 - u ); };
				const auto spot = []( float x ) { return expf( -x * x ); };
				// Close a ring in strips, preserving the turns of a cupped edge.
				const auto seal = [&]( uint32_t a, int n, bool start ) {
					const auto tri = [&]( uint32_t b, uint32_t c, uint32_t d ) {
						if ( start )
							std::swap( c, d );
						mesh.indices.insert( mesh.indices.end(), { a + b, a + c, a + d } );
					};
					for ( int j = 0; j < n / 2; ++j ) {
						if ( j + 1 < n / 2 )
							tri( j, j + 1, n - j - 1 );
						if ( j )
							tri( j, n - j - 1, n - j );
					}
				};
				const auto closed = [&]( int rows, int sides, int mat, auto sample ) {
					const uint32_t a = uint32_t( mesh.vertices.size() );
					skin( rows, sides, mat, sample );
					seal( a, sides, true );
					seal( a + rows * sides, sides, false );
				};
				// Section widths at the insertion, belly and tip. The cross-section
				// follows the local tangent even as a rib hooks back towards the column.
				const auto tendon = [&]( int rows, int sides, int mat, auto path, V3 axis, V3 width,
										 float flatten, V3 rootDye, V3 tipDye, float strain = 0.f ) {
					V3 c{}, across{}, up{};
					closed( rows, sides, mat, [&]( int, float u, float v ) {
						if ( v == 0 ) {
							c = path( u );
							const V3 t = simd_normalize( path( std::min( 1.f, u + .012f ) ) -
														 path( std::max( 0.f, u - .012f ) ) );
							up = simd_normalize( simd_cross( t, axis ) );
							across = simd_cross( up, t );
						}
						const float fibre = wave01( 3 * v + 1.5f * u + .36f * sinf( 14 * u ) );
						const float r = ( ( 1 - u ) * width.x + u * width.z +
										  bow( u ) * ( width.y - .5f * ( width.z + width.x ) ) ) *
										( .9f + .16f * fibre );
						const V3 p = c + r * ( cosf( v ) * across + flatten * sinf( v ) * up );
						const float fade =
							std::clamp( 1.29f * u - .12f + .13f * sinf( 4 * v + 9 * u ), 0.f, 1.f );
						return Glaze{ p, blend( rootDye, tipDye, fade ) * ( .74f + .28f * fibre ),
									  ( mat == 40 ? .17f : .34f ) + .066f * fibre, .044f, strain * bow( u ) };
					} );
				};
				// Centre X, height and transverse half-width. The throat leans away
				// from the lowermost folds, leaving a negative space above the sternum.
				constexpr V3 column[] = {
					{ -5, 0, 22 },	  { -5, 0, 29 },	{ -5, 1, 30 },	  { -6, 4, 29 },
					{ -6, 8, 26 },	  { -7, 13, 24 },	{ -9, 18, 22 },	  { -10, 23, 20 },
					{ -9, 28, 18 },	  { -9, 32, 17 },	{ -10, 36, 16 },  { -11, 40, 18 },
					{ -12, 44, 22 },  { -14, 48, 25 },	{ -15, 53, 29 },  { -17, 57, 31 },
					{ -19, 62, 32 },  { -22, 67, 33 },	{ -25, 71, 34 },  { -28, 76, 34 },
					{ -31, 81, 33 },  { -34, 86, 31 },	{ -36, 91, 28 },  { -37, 96, 23 },
					{ -37, 101, 19 }, { -36, 108, 17 }, { -35, 115, 17 }, { -33, 123, 20 },
					{ -30, 132, 24 }, { -27, 139, 29 }, { -22, 147, 35 }, { -16, 157, 41 },
					{ -13, 166, 43 }, { -14, 175, 42 }, { -16, 184, 38 }, { -20, 192, 31 },
					{ -22, 198, 22 }, { -23, 202, 13 }, { -24, 204, 4 },  { -24, 204.4f, .4f } };
				const auto columnPoint = [&]( float row, float a ) {
					const int k0 = std::min( int( row ), 38 );
					const V3 p = blend( column[k0], column[k0 + 1], row - k0 );
					const float fold = 10 * a + .18f * row + .51f * sinf( 4 * a + .48f * row );
					const float chest = spot( ( row - 17 ) / 6.f );
					const float cleft = spot( sinf( .5f * a ) * 4.9f );
					const float r = p.z * ( 1 + .077f * cosf( fold ) + .039f * cosf( 2 * fold ) +
											.081f * sinf( 3 * a + .33f * row ) );
					return V3{ p.x + .82f * r * cosf( a ) - 15 * chest * cleft,
							   r * sinf( a ) + 3 * sinf( .29f * row ), p.y };
				};
				part = 0;
				closed( 39, 68, 39, [&]( int i, float u, float a ) {
					const float cord = wave01( 10 * a + .18f * i + .51f * sinf( 4 * a + .48f * i ) );
					const float raw = spot( sinf( .5f * a ) * 2.95f ) * spot( ( i - 17 ) / 6.f );
					const V3 hide =
						blend( brine, blend( shale, wax, .42f * wave01( 3 * a + i * .62f ) ), cord * cord );
					return Glaze{ columnPoint( i, a ), blend( hide, blend( abyss, carmine, cord ), raw ),
								  .49f - .15f * raw, .035f, i > 9 && i < 25 ? .55f * raw * bow( u ) : 0.f };
				} );
				// Seven load-bearing pleats spread into flat pressure pads. Frayed
				// side slips and a broad dark heel replace the detached end beads.
				for ( int i = 0; i < 7; ++i ) {
					const float a = tau * i / 7 + .099f * sinf( i * 5.21f );
					const V3 d = radial( a ), side = simd_cross( Z, d );
					const float reach = 54 + 8 * sinf( i * 2.83f );
					const V3 pad = V3{ -6, 0, 0 } + reach * d;
					const auto foot = [&]( float u ) {
						return blend( pad, V3{ -13, 1, 56 } + 14 * d, u ) -
							   ( 12 * d + side * ( 4 + 3 * sinf( i ) ) ) * bow( u );
					};
					closed( 22, 16, 39, [&]( int j, float u, float v ) {
						const float t = j ? ( j - 1 ) / 21.f : 0.f;
						const float ridge = wave01( 4 * v + 3 * t + .91f * sinf( 9 * t ) );
						const float pressure = spot( t * 7 );
						const float r = ( j ? 1.f : .71f ) * ( 1 + .11f * ridge );
						const V3 p = foot( t ) + r * ( d * ( 7 + 8 * t + 6 * pressure ) * cosf( v ) +
													   side * ( 6 + 6 * bow( t ) + 3 * pressure ) * sinf( v ) );
						return Glaze{ p,
									  blend( abyss,
											 blend( brine, blend( shale, wax, .4f * pressure ), ridge * ridge ),
											 .39f + .61f * bow( u ) ),
									  .41f + .13f * ridge, .047f };
					} );
					for ( int j = -1; j <= 1; ++j ) {
						const float s = float( j );
						const V3 tip = pad + d * ( 16 + 6 * sinf( 5 * i + s ) ) + side * s * 14 + Z * 1.7f;
						tendon(
							9, 8, 32,
							[&]( float u ) {
								return blend( foot( .34f ) + side * 5 * s, tip, u ) - Z * ( 4.9f * bow( u ) ) +
									   side * ( 3 * bow( u ) );
							},
							side, V3{ 4.2f, 3.9f, 1.3f }, .48f, shale, brine );
					}
				}
				for ( float s : { -1.f, 1.f } ) {
					for ( int j = 0; j < 7; ++j ) {
						const float row = 14 + j * 1.63f + .37f * s;
						const float gap = .11f + .18f * wave01( j * 2.72f + s ) + .3f * spot( j - 2.f * s );
						tendon(
							17, 10, 32,
							[&]( float u ) {
								const float a = s * ( 2.53f * ( 1 - u ) + gap * u );
								const float r = row - 2.6f * u + .51f * bow( u );
								return columnPoint( r, a ) + radial( a ) * ( 6.3f * bow( u ) + 2 * u - 2 ) +
									   X * ( 9 * u * u * u ) + Z * ( 2 * sinf( 4 * u + j ) * u );
							},
							Z, V3{ 3.6f, 2.73f, .89f }, .79f, shale,
							blend( marrow, wax, wave01( 3 * j + s ) ) );
					}
				}
				// A fixed muscular collar receives all three insertions. Its recessed
				// centre leaves room for the eye to draw back without losing the seal.
				constexpr V3 throat[] = { { -32, 2, 2 },   { -30, 23, 24 }, { -26, 31, 29 }, { -21, 34, 34 },
										  { -14, 36, 35 }, { -8, 37, 37 },	{ 0, 36, 35 },	 { 7, 34, 33 },
										  { 14, 32, 32 },  { 18, 31, 31 },	{ 20, 30, 29 },	 { 22, 27, 27 },
										  { 21, 24, 23 },  { 17, 22, 21 },	{ 7, 19, 18 },	 { 5, 11, 10 },
										  { 5, 1, 1 } };
				closed( 16, 72, 40, [&]( int i, float u, float a ) {
					const V3 section = throat[i];
					const float gather = wave01( 14 * a + .41f * i + sinf( 3 * a ) );
					const V3 p = rose + X * section.x +
								 V3{ 0, section.y * cosf( a ), section.z * sinf( a ) } *
									 ( 1 + .059f * bow( u ) * gather );
					return Glaze{ p, blend( abyss, bruise, .23f + .74f * gather ), .23f, .034f };
				} );
				// Each partition has a broad muscular insertion, a cupped face, a
				// thinner return and a cleft that cuts the free edge. Outer septa
				// ossify past the lip. Inner ones turn inward into the eye's socket.
				constexpr float tips[] = { 49, 54, 47, 52,	45,	 53, 79, 69,  72, 81, 65,
										   74, 70, 90, 106, 114, 91, 87, 103, 92, 81, 105 };
				for ( int i = 0; i < 22; ++i ) {
					const bool inner = i < 6, outer = i >= 13;
					part = inner ? 1 : outer ? 3 : 2;
					const float seed = 2.731f * i + .73f;
					const float step = tau / ( inner ? 6 : outer ? 9 : 7 );
					const int first = inner ? 0 : outer ? 13 : 6;
					const float angle0 = inner ? .053f : outer ? .17f : -.25f;
					const float a = ( i - first ) * step + angle0;
					const float lean = outer ? .22f : inner ? .39f : -.29f;
					const float bend = .068f * sinf( seed );
					const float span = tips[i];
					const float cleft = .44f * sinf( seed * 1.94f );
					const float split = ( outer ? 17.f : inner ? 3.f : 7.f ) * ( .37f + .63f * wave01( seed ) );
					const float r0 = outer ? 16.f : inner ? 23.5f : 19.f;
					const float x0 = outer ? -26.f : inner ? 18.f : -4.f;
					const V3 dark = inner ? bruise : outer ? blend( bruise, brine, .54f ) : carmine;
					const V3 fair = inner	? blend( muscle, wax, .24f )
									: outer ? blend( shale, muscle, .58f )
											: blend( muscle, wax, .47f );
					const auto fold = [&]( float u, float q, float face ) {
						const float tip = u * u;
						const float cleave = spot( ( q - cleft ) / .145f );
						const float lobe = wave01( 12 * q + seed + 1.71f * u );
						const float fluting = wave01( 22 * q + 1.2f * sinf( 6 * q + seed + 4 * u ) + seed );
						const float score = spot( ( q - .14f * sinf( seed + 3 * u ) ) * 4.8f );
						const float loss = q * q * ( span - r0 ) * .21f + split * cleave + 1.6f * lobe;
						const float r = r0 + ( span - r0 ) * u - tip * loss;
						const float width = ( .57f + .34f * bow( u ) + .12f * u - .19f * tip * tip );
						const float b = a + lean * ( u - .49f ) + .5f * step * q * width + bend * bow( u );
						const float angle = b + .064f * sinf( 3 * b + .75f ) + .043f * cosf( 5 * b + u );
						const float edge = spot( ( fabsf( q ) - .85f ) * 6 );
						const float hollow =
							bow( u ) * ( ( outer ? 9 : 5 ) * q * q + 4 * q * sinf( seed ) - 2.6f * edge );
						const float overhang = outer   ? 32 * u
											   : inner ? 29 * u + 7 * bow( u )
													   : 22 * u + 5 * bow( u );
						const float base = std::max( 0.f, -sinf( angle ) );
						const float x = x0 + overhang + hollow +
										tip * ( 5 * q * sinf( seed ) - 2 - 5 * cleave +
												( outer ? 21 * base * base * base * base : 0.f ) );
						const float thickness = ( .18f + ( 1 - tip * tip ) * ( outer   ? 2.1f
																			   : inner ? 6.1f
																					   : 3.9f ) ) *
												( .85f + .3f * lobe + .31f * score );
						const float corrugation =
							u * ( 2.6f * lobe + 1.19f * fluting + ( outer ? 4 : 2 ) * score - .92f );
						const V3 p = rose + fan( angle ) * r + X * ( x + face * thickness + corrugation );
						const float blot = wave01( 3 * q + seed + 7 * u + 1.52f * sinf( 4 * q + 7 * u ) );
						const float blush = .21f + .27f * blot + .17f * lobe + .16f * fluting + .13f * score;
						const float vessel =
							spot( ( q - .17f * sinf( 3 * u + seed ) + .032f * cosf( 17 * u ) ) * 11 );
						V3 col = blend( dark, fair, blush * ( .72f + .28f * face ) );
						col = blend( col, bruise, .67f * vessel + .23f * edge );
						col = blend( col, inner ? muscle : blend( marrow, wax, blot ),
									 tip * tip * ( .27f + .46f * lobe ) );
						col *= .55f + .37f * u + .13f * face;
						// Free membrane buckles between the bone and the rim. The
						// attachment to the column and the exposed septum stay rigid.
						const float flex = outer ? 1 - score : inner ? -.96f : .94f;
						const float strain = flex * bow( u ) * ( .62f + .38f * lobe ) * face;
						return Glaze{ p, col, ( inner ? .16f : .34f ) + .077f * fluting, .039f + .049f * tip,
									  strain };
					};
					closed( 21, 36, inner ? 40 : 39,
							[&]( int, float u, float v ) { return fold( u, cosf( v ), sinf( v ) ); } );
					const auto surface = [&]( float u, float q ) {
						return fold( u, q, sqrtf( std::max( 0.f, 1 - q * q ) ) ).site;
					};
					// A turned, glistening free edge follows both sides of each cleft.
					tendon(
						18, 6, 40, [&]( float u ) { return surface( 1, cosf( tau * .5f * u ) ); }, X,
						V3{ .34f, inner ? 1.24f : .88f, .29f }, .88f, bruise, inner ? muscle : wax );
					if ( outer ) {
						const auto septum = [&]( float u ) {
							return surface( u, .14f * sinf( seed + 3 * u ) );
						};
						const V3 tip = septum( 1 );
						const V3 d = simd_normalize( ( tip - rose ) * V3{ 0, 1, 1 } ), t = simd_cross( X, d );
						const float hook = 8 + 14 * wave01( seed + .74f );
						tendon(
							24, 10, 32,
							[&]( float u ) {
								if ( u <= .8f )
									return septum( u * 1.25f ) - X * ( 2.3f * ( 1 - u / .8f ) );
								const float h = ( u - .8f ) * 5;
								return tip + hook * h * ( d + ( .18f + .67f * h ) * X ) +
									   t * ( h * h * 11 * sinf( seed ) );
							},
							t, V3{ 4.1f, 2.94f, .12f }, .84f, shale, marrow );
						const float side = cleft < 0 ? 1.f : -1.f;
						tendon(
							10, 8, 32,
							[&]( float u ) {
								return blend( septum( .65f ), surface( .97f, side * .74f ), u ) +
									   X * ( 6 * bow( u ) ) + t * side * ( u * u * 9 + 2 * bow( u ) );
							},
							X, V3{ 2.14f, 1.47f, .12f }, .74f, shale, wax );
						if ( d.z < -.29f ) {
							// Ruptured strands hang below the lower partitions.
							for ( float q : { -.68f, .42f } ) {
								const V3 rootPoint = surface( 1, q );
								tendon(
									12, 6, 40,
									[&]( float u ) {
										return rootPoint - Z * u * ( 13 + 22 * wave01( seed + q * 3 ) ) +
											   bow( u ) * ( X * 3 + Y * ( 4 * q ) ) + X * u * 3;
									},
									X, V3{ 1.18f, .51f, .21f }, .82f, carmine, wax, .58f );
							}
						}
					} else if ( inner ) {
						// Uneven enamel grows through the soft palate. Keep each tip
						// outside the sliding chamber even in the fully turned pose.
						for ( int j = 0; j < 4; ++j ) {
							const float q = .39f * j - .575f;
							const float h = .39f + .085f * sinf( 4 * j + seed );
							const V3 start = surface( h, q );
							const V3 d = simd_normalize( ( start - rose ) * V3{ 0, 1, 1 } );
							const V3 t = simd_cross( X, d );
							const float length = 6 + 7 * wave01( seed + 2.28f * j );
							const float turn = std::min( length * .65f, simd_dot( start - rose, d ) - 28.2f );
							tendon(
								10, 8, 38,
								[&]( float u ) {
									return start + X * ( u * length - 1.44f + 1.6f * bow( u ) ) -
										   d * ( turn * u * u ) + t * ( 1.06f * u * sinf( seed + j ) );
								},
								t, V3{ 2.08f, 1.47f, .17f }, .76f, muscle, marrow );
						}
					}
					if ( !inner ) {
						const float side = cleft < 0 ? -1.f : 1.f;
						for ( int j = 0; j < 2; ++j )
							tendon(
								13, 6, 40,
								[&]( float u ) {
									const float q = side * ( .27f + .12f * sinf( 3 * u + seed ) +
															 .024f * sinf( 13 * u ) + j * .47f * u * u );
									return surface( .21f + u * ( j ? .57f : .69f ), q ) - X * .12f;
								},
								X, V3{ .73f, .57f, .15f }, .76f, bruise, carmine, .44f );
					}
				}
				part = 4;
				// Posterior sleeve, swollen supraorbital fold, crease and turned-in
				// conjunctiva. The last ring is also the edge of the wet sclera.
				constexpr V3 socket[] = { { -7, 1, 1 },
										  { -6, 11, 10 },
										  { -2, 16, 14 },
										  { 9, 18, 16 },
										  { 17, 19, 17 },
										  { 25, 21, 20 },
										  { 30, 24, 21 },
										  { 34, 25, 22 },
										  { 38, 25.6f, 21.9f },
										  { 42, 25, 20.5f },
										  { 45, 24.3f, 19.7f },
										  { 46, 24, 18 },
										  { 44, 23.4f, 17.4f },
										  { 45, 23.1f, 16.9f },
										  { 48, 22.6f, 16.4f },
										  { 50, 22.3f, 15.9f },
										  { 51.7f, 22, 14.7f },
										  { 51.9f, 21.4f, 13.9f },
										  { 51.3f, 21.1f, 13.3f },
										  { 50.6f, 21, 13.1f },
										  { 50.3f, 20.6f, 12.9f } };
				const auto orbit = [&]( int i, float a ) {
					const V3 h = socket[i];
					const float y = h.y * cosf( a ), lift = sinf( a );
					const float squeeze = std::clamp( ( i - 7 ) * .15f, 0.f, 1.f );
					const float roll = spot( ( i - 10 ) * .46f );
					const float sag = .107f * y - .004f * y * y;
					const float z = h.z * lift * ( 1 - squeeze * .41f * cosf( a ) * cosf( a ) ) + sag * squeeze;
					const float pressure = roll * ( 4 * lift + .63f * cosf( 7 * a ) + .46f * sinf( 11 * a ) );
					return rose + V3{ h.x + pressure + squeeze * ( 2.3f * lift - .012f * y * y ), y, z };
				};
				const uint32_t sleeve = uint32_t( mesh.vertices.size() );
				skin( 20, 96, 39, [&]( int i, float, float a ) {
					const float cord = wave01( 17 * a + .74f * i + 1.7f * cosf( 4 * a ) );
					const float blot = wave01( 5 * a + .53f * i );
					const float plane = .39f + .18f * sinf( a ) + .18f * blot + .21f * cord;
					V3 col = blend( bruise, wax, plane * spot( ( i - 9 ) * .34f ) );
					if ( i >= 12 )
						col = blend( i > 16 ? abyss : bruise, i > 15 ? muscle : wax,
									 plane * spot( ( i - 16 ) * .57f ) );
					return Glaze{ orbit( i, a ), col, .32f + .12f * cord, .045f,
								  i > 5 && i < 20 ? .82f * spot( ( i - 11 ) / 3.4f ) * sinf( a ) : 0.f };
				} );
				seal( sleeve, 96, true );
				// A warped transverse pupil under an amber iris. Distort the whole
				// inner chart so that the iris fibres follow the folds of the pupil.
				const auto cornea = [&]( float row, float a ) {
					const V3 rim = orbit( 20, a );
					const V3 limbus = rose + V3{ 57.2f, 1.4f + 10.5f * cosf( a ), -.7f + 10.4f * sinf( a ) };
					if ( row < 6 ) {
						const float u = row / 6;
						return blend( rim, limbus, u ) + X * ( 1.07f * bow( u ) );
					}
					const V3 pupil = rose + V3{ 58.34f, 1.4f + 7.74f * cosf( a ), -.7f + 3.24f * sinf( a ) };
					const V3 centre = rose + V3{ 58.79f, 1.4f, -.7f } + .11f * fan( a );
					const float f = std::clamp( ( row - 6 ) / 9.f, 0.f, 1.f );
					V3 p = row < 15 ? blend( limbus, pupil, f ) : blend( pupil, centre, ( row - 15 ) / 6.f );
					p.x += .35f * bow( f );
					p.z += f * ( 1.24f * cosf( .72f * ( p.y - 1.4f ) ) - .145f * p.y );
					return p;
				};
				skin( 21, 96, 40, [&]( int i, float, float a ) {
					const float spoke = wave01( 37 * a + .39f * i + 1.7f * sinf( 8 * a ) );
					const float ray = wave01( 11 * a + .16f * i + 1.2f * sinf( 3 * a ) );
					const float stroma = .13f + .49f * spoke + .37f * ray;
					const V3 opal{ .74f, .65f, .45f }, gold{ 1.f, .58f, .132f };
					V3 col =
						blend( bruise, opal,
							   ( .57f + .29f * wave01( 4 * a ) + .14f * spoke ) * spot( ( i - 3 ) * .46f ) );
					float gleam = .093f;
					if ( i == 6 || i == 7 )
						col = blend( abyss, brine, ray );
					if ( i >= 8 && i < 15 ) {
						col = blend( V3{ .284f, .061f, .012f }, gold, stroma );
						gleam = ( .48f + stroma ) * ( .62f + .38f * spot( ( i - 12 ) * .66f ) );
					}
					if ( i >= 15 ) {
						col = abyss * .38f;
						gleam = .011f;
					}
					return Glaze{ cornea( i, a ), col, .127f, gleam };
				} );
				seal( uint32_t( mesh.vertices.size() ) - 96, 96, false );
				for ( float s : { -1.f, 1.f } ) {
					// The raised meniscus casts a narrow shadow against the lid.
					tendon(
						36, 6, 40,
						[&]( float u ) { return orbit( 19, s * ( .014f + .473f * u ) * tau ) + X * .2f; }, X,
						V3{ .24f, .61f, .24f }, .79f, carmine, wax );
					for ( int j = 0; j < 5; ++j ) {
						const float start = ( s < 0 ? tau * .5f : 0.f ) + .228f * ( j - 2 );
						tendon(
							10, 6, 40,
							[&]( float u ) {
								return cornea( u * ( 3.1f + 1.9f * wave01( 4 * j + s ) ),
											   start + .046f * sinf( 11 * u + 2 * j ) + .21f * s * u ) +
									   X * .044f;
							},
							X, V3{ .26f, .14f, .04f }, .71f, carmine, bruise );
					}
				}
				break;
			}
			case 5: {
				// The Brine Moth has shed its eyes into the two forewings. The blind
				// sockets feed the roots of the combs, above a split, unhealed sternum.
				constexpr V3 cuticle{ .025f, .047f, .069f }, petrol{ .063f, .154f, .163f },
					crust{ .282f, .336f, .272f }, salt{ .783f, .682f, .506f }, vellum{ .542f, .347f, .251f },
					meat{ .432f, .069f, .062f }, wine{ .127f, .016f, .038f }, clot{ .037f, .005f, .018f },
					voidDye{ .006f, .004f, .013f }, yolk{ .956f, .478f, .102f };
				const auto peak = []( float x ) { return expf( -x * x ); };
				const auto swell = []( float u ) { return 4 * u * ( 1 - u ); };
				const auto ripple = []( float x ) { return .5f + .5f * sinf( x ); };
				const auto quadratic = [&]( V3 a, V3 b, V3 c, float u ) {
					return blend( blend( a, b, u ), blend( b, c, u ), u );
				};
				// Zip opposite sites across each edge. A triangle fan through the centre
				// would bridge the scallops on a curved, returning wing margin.
				const auto solid = [&]( int rows, int sides, int material, auto sample ) {
					const auto base = uint32_t( mesh.vertices.size() );
					skin( rows, sides, material, sample );
					for ( int end : { 0, 1 } ) {
						const uint32_t row = base + end * rows * sides;
						const auto face = [&]( uint32_t a, uint32_t b, uint32_t c ) {
							if ( !end )
								std::swap( b, c );
							mesh.indices.insert( mesh.indices.end(), { row + a, row + b, row + c } );
						};
						for ( int j = 0; j < sides / 2; ++j ) {
							if ( j )
								face( j, sides - j - 1, sides - j );
							if ( j + 1 < sides / 2 )
								face( j, j + 1, sides - j - 1 );
						}
					}
				};
				// Flatten a swept section against the local tangent. Radii are quadratic
				// controls. The fluting follows the bend instead of sliding down the fibre.
				const auto fibre = [&]( int rows, int sides, int material, auto path, V3 axis, V3 radius,
										float depth, V3 dark, V3 light, float strain = 0.f ) {
					V3 center{}, width{}, thick{};
					solid( rows, sides, material, [&]( int, float u, float v ) {
						if ( v == 0.f ) {
							center = path( u );
							const V3 tangent = simd_normalize( path( std::min( 1.f, u + .01f ) ) -
															   path( std::max( 0.f, u - .01f ) ) );
							thick = simd_normalize( simd_cross( tangent, axis ) );
							width = simd_cross( thick, tangent );
						}
						const float ridge = ripple( 3 * v + 2 * u + .33f * sinf( 12 * u ) );
						const float r =
							radius.x * ( 1 - u ) * ( 1 - u ) + radius.y * .5f * swell( u ) + radius.z * u * u;
						const V3 p = center + r * ( .92f + .12f * ridge ) *
												  ( width * cosf( v ) + depth * thick * sinf( v ) );
						const V3 dye = blend( dark, light, .73f * u + .27f * ridge ) * ( .81f + .19f * ridge );
						return Glaze{ p, dye, ( material == 40 ? .18f : .38f ) + .08f * ridge, .036f,
									  strain * swell( u ) };
					} );
				};

				part = 0;
				// Posterior abdomen, flared shoulders, narrow neck and brow in one
				// continuous skin. Each section gives forward offset, height and width.
				constexpr V3 trunk[] = {
					{ -19, 36, .4f }, { -20, 39, 5 },  { -21, 46, 8 },	{ -21, 49, 8 },	 { -20, 53, 12 },
					{ -19, 59, 14 },  { -18, 62, 12 }, { -17, 66, 16 }, { -16, 71, 17 }, { -14, 75, 15 },
					{ -13, 81, 19 },  { -12, 87, 19 }, { -11, 91, 17 }, { -8, 96, 18 },	 { -6, 101, 21 },
					{ -4, 109, 22 },  { -3, 116, 24 }, { -2, 122, 26 }, { -2, 129, 27 }, { -2, 137, 27 },
					{ -1, 144, 26 },  { 0, 150, 24 },  { 0, 155, 20 },	{ 1, 160, 15 },	 { 2, 165, 13 },
					{ 4, 169, 13 },	  { 6, 174, 14 },  { 6, 179, 17 },	{ 5, 184, 19 },	 { 5, 189, 20 },
					{ 5, 194, 21 },	  { 4, 199, 21 },  { 3, 204, 19 },	{ 1, 209, 16 },	 { 0, 213, 11 },
					{ -1, 215, 6 },	  { -2, 216, .7f } };
				solid( 36, 56, 39, [&]( int i, float, float a ) {
					const V3 row = trunk[i];
					const float z = row.y, c = cosf( a ), d = sinf( a );
					const float front = std::max( 0.f, c );
					const float socket = peak( ( z - 191 ) / 9 ) * peak( ( fabsf( d ) - .51f ) * 5 ) * front;
					const float split = peak( ( z - 130 ) / 26 ) * peak( 3.3f * d ) * front;
					const float muscle = ripple( 10 * a + .21f * i + .63f * sinf( 4 * a - .36f * i ) );
					const float r = row.z * ( .954f + .08f * muscle + .024f * sinf( 3 * a + .51f * i ) );
					const V3 p{ row.x + .89f * r * c - 8 * socket - 9 * split, r * d, z };
					const V3 hide = blend( cuticle, crust, muscle * ( .4f + .23f * ripple( 5 * a + i ) ) );
					V3 dye = blend( hide, blend( vellum, salt, muscle ), peak( ( z - 198 ) / 21 ) * front );
					dye = blend( dye, clot, std::min( 1.f, .93f * split + socket ) );
					return Glaze{ p, dye, .42f, .041f, ( .51f * c + .35f * split ) * peak( ( z - 119 ) / 24 ) };
				} );
				for ( const float s : { -1.f, 1.f } ) {
					const V3 aside = s * Y;
					// Four bent legs. Only the ventral tarsal plates reach the stone.
					for ( const float f : { -1.f, 1.f } ) {
						const bool nearLeg = f > 0;
						const V3 hip{ -7 + f * 9, s * 9, nearLeg ? 107.f : 75.f };
						const V3 knee{ f * 47, s * ( nearLeg ? 44 : 25 ), ( nearLeg ? 83.f : 53.f ) + s * 3 };
						const V3 hock{ f * 40, s * ( nearLeg ? 26 : 21 ), 16 };
						const V3 toe{ f * 34, s * ( nearLeg ? 31 : 24 ), 3.3f };
						fibre(
							10, 8, 39,
							[&]( float u ) {
								return quadratic( hip, knee + Z * 21 - aside * 13 - X * ( 13 * f ), knee, u );
							},
							Z, V3{ 7.6f, 9.2f, 3.7f }, .7f, wine, petrol );
						fibre(
							12, 8, 38,
							[&]( float u ) {
								return quadratic( knee, knee - Z * 37 + X * ( 12 * f ), hock, u );
							},
							Y, V3{ 5.1f, 2.4f, 2.5f }, .79f, crust, cuticle );
						fibre(
							7, 8, 38, [&]( float u ) { return quadratic( hock, hock - Z * 11, toe, u ); }, Y,
							V3{ 2.5f, 1.9f, 3.7f }, .87f, cuticle, crust );
						solid( 6, 12, 38, [&]( int, float u, float a ) {
							const float r = .19f + .81f * sqrtf( 1 - u * u );
							const V3 p =
								toe + V3{ 6.3f * r * cosf( a ), 4.4f * r * sinf( a ), 5.1f * u - 3.3f };
							return Glaze{ p, blend( cuticle, crust, u ), .46f, .017f };
						} );
						for ( int j : { -1, 0, 1 } ) {
							const V3 tip =
								toe + V3{ f * ( 13.f - 3 * std::abs( j ) ), s * ( 8.f * j + 3 ), -3.f };
							fibre(
								6, 6, 38,
								[&]( float u ) { return quadratic( toe, tip + V3{ -f * 2, 0, 4 }, tip, u ); },
								Y, V3{ 1.9f, 1.45f, .16f }, .7f, crust, vellum );
						}
					}
					// Ribs hook forwards into the open sternum. The exposed ends split
					// away from the muscle, leaving a dark channel behind the siphon.
					for ( int i = 0; i < 7; ++i ) {
						const float breadth = 21 + 10 * peak( ( i - 3.1f ) / 2.6f );
						const auto rib = [&]( float u ) {
							const float a = u * 2.62f + .21f;
							return V3{ -1 - breadth * cosf( a ), s * ( breadth * sinf( a ) - 1.8f * u * u ),
									   161.f - 8.7f * i - 13 * u + ( 3.7f - i ) * swell( u ) };
						};
						fibre( 17, 8, 38, rib, Z, V3{ 4.6f, 3.3f, .42f }, .61f, crust, salt );
						const V3 tip = rib( 1 );
						fibre(
							7, 6, 40,
							[&]( float u ) {
								return quadratic( rib( .65f ) - Z * 2, tip - Z * 5, tip - aside * 3 - X * 7,
												  u );
							},
							Z, V3{ 2.5f, 2.3f, .37f }, .85f, meat, wine, .38f );
					}
					// Hollow socket with a raised frontal shelf, rolled lining and
					// recessed floor. The paler ridge continues down the cheek.
					constexpr V3 orbit[] = { { 12, 12, 15 },		{ 16, 11, 14 },		   { 19, 10, 12 },
											 { 21, 9.2f, 11 },		{ 20, 8.5f, 10 },	   { 18, 8.2f, 9 },
											 { 18.6f, 7.8f, 8.3f }, { 17.5f, 7.1f, 7.6f }, { 16.6f, 6.7f, 7 },
											 { 16, 6, 5.6f },		{ 15.6f, 4, 4 },	   { 15, .5f, .4f } };
					const auto socketFloor = uint32_t( mesh.vertices.size() ) + 11 * 36;
					skin( 11, 36, 39, [&]( int i, float, float a ) {
						const V3 h = orbit[i];
						const float brow = .5f + .5f * sinf( a );
						const float y = h.y * cosf( a );
						const V3 p{ h.x + 4.1f * brow - .47f * s * y, 10.8f * s + y,
									191 + h.z * sinf( a ) + .34f * s * y };
						const V3 rim = i < 5 ? blend( crust, salt, brow ) : i < 8 ? wine : voidDye;
						return Glaze{ p, rim, i < 5 ? .43f : .28f, .022f, i == 6 ? -.51f : 0.f };
					} );
					for ( uint32_t i = 2; i < 36; ++i )
						mesh.indices.insert( mesh.indices.end(),
											 { socketFloor, socketFloor + i - 1, socketFloor + i } );
					fibre(
						12, 8, 38,
						[&]( float u ) {
							return quadratic( V3{ 12, 18 * s, 194 }, V3{ 27, 18 * s, 174 },
											  V3{ 24, 2 * s, 165 }, u );
						},
						Z, V3{ 4.4f, 3.3f, .42f }, .65f, crust, salt );
					fibre(
						10, 8, 39,
						[&]( float u ) {
							return quadratic( V3{ 20, 2 * s, 201 }, V3{ 27, 4 * s, 185 }, V3{ 22, 7 * s, 175 },
											  u );
						},
						Y, V3{ 2.9f, 2.1f, 3.4f }, 1.13f, salt, wine, -.53f );
					// Paired, tapering turns project clear of the chest before folding in.
					fibre(
						54, 10, 40,
						[&]( float u ) {
							const float a = u * 8.6f;
							const float r = 37 - 33 * u + s * ( 3.21f - 3.f * u );
							return V3{ 21 + 32 * ( 1 - peak( 8 * u ) ) - 9 * u, r * sinf( a ),
									   135 + r * cosf( a ) };
						},
						X, V3{ 4.3f, 2.9f, .29f }, .94f, wine, meat, .7f );

					part = s < 0 ? 1 : 2;
					for ( const bool fore : { true, false } ) {
						// Two separate membranes share a bearing. Use polar coordinates on
						// the actual folds for every vein, rim, teardrop and transplanted eye.
						constexpr float leading[] = { 90,  123, 129, 147, 151, 165, 179,
													  190, 194, 178, 151, 114, 59 };
						constexpr float trailing[] = { 56,	83,	 92,  107, 111, 104, 103,
													   109, 119, 122, 114, 95,	72 };
						const float low = fore ? -.043f : -.89f, sweepAngle = fore ? 1.136f : 1.093f;
						const float socketAngle = fore ? .548f : -.426f;
						const float socketRadius = fore ? 118 + s * 2 : 70 - s * 3;
						const auto span = [&]( float t ) {
							const float* profile = fore ? leading : trailing;
							const float q = std::clamp( 12.f * t, 0.f, 12.f );
							const int j = std::min( 11, int( q ) );
							const float arc = profile[j] + ( q - j ) * ( profile[j + 1] - profile[j] );
							const float bite = s > 0 ? peak( 43 * ( t - .257f ) ) : peak( 48 * ( t - .72f ) );
							return arc - 4 * swell( q - j ) + 2.6f * sinf( 16 * t + s ) -
								   ( fore ? 23 : 16 ) * bite;
						};
						const auto sheet = [&]( float r, float a ) {
							const float t = ( a - low ) / sweepAngle;
							const float pleat = cosf( 8 * tau * t + .027f * r + .55f * s );
							const float e =
								peak( ( r - socketRadius ) * .032f ) * peak( ( a - socketAngle ) * 3.5f );
							const float scale = 1 - peak( r / 35 );
							const float x = ( fore ? 5.f : -20.f ) - 13 * sinf( .023f * r ) +
											6.5f * sinf( a * 3.8f + .012f * r ) +
											( 1 - e ) * ( 2.8f * pleat + .61f * sinf( .31f * r + 15 * a ) );
							return thorax + V3{ x * scale, s * r * cosf( a ), r * sinf( a ) };
						};
						const auto outline = [&]( float t ) {
							return sheet( span( t ), low + sweepAngle * t );
						};
						const int bays = fore ? 10 : 8;
						solid( fore ? 36 : 27, fore ? 112 : 88, 39, [&]( int, float u, float v ) {
							// A triangular parameter across the fan keeps both sides of the
							// rim equally sampled. Sign reverses the winding on the far wing.
							const float t = fabsf( 1.f - v * ( 2.f / tau ) );
							const float a = low + sweepAngle * t;
							const float limit = span( t ), r = 5 + ( limit - 5 ) * u;
							const float face = s * sinf( v );
							const float half = ( .27f + 1.6f * ( 1 - u ) * ( 1 - u ) ) * face;
							const V3 p = sheet( r, a ) + X * half;
							const float stain = ripple( 17 * a + .21f * r + 1.5f * sinf( 28 * t - .057f * r ) );
							const float pane = ripple( 43 * a + .029f * r + .5f * sinf( 91 * t ) );
							const float d = ( r - socketRadius ) / ( fore ? 34 : 18 );
							const float h = ( a - socketAngle ) * ( fore ? 3.9f : 4.8f );
							const float spot = sqrtf( d * d + h * h );
							const float band = ( limit - r - 21 - 5 * sinf( 17 * t + s ) );
							const float fray = peak( ( limit - r ) / 8 );
							const float cell = .24f + .42f * pane + .26f * stain;
							V3 dye = blend( petrol, fore ? vellum : crust, cell );
							dye = blend( dye, salt, .52f * peak( ( u - .62f ) / .29f ) * pane );
							dye = blend( dye, wine, .94f * peak( band / 5.7f ) );
							dye = blend( dye, salt, .8f * peak( ( band + 6 ) / 3.8f ) );
							dye = blend( dye, cuticle, .87f * fray );
							dye = blend( dye, clot, .98f * peak( ( spot - .66f ) * 2.4f ) );
							dye = blend( dye, salt, .69f * peak( ( spot - 1.18f ) * 9 ) );
							if ( !fore )
								dye = blend( dye, yolk, .93f * peak( 2.2f * spot ) );
							const float tension = sinf( tau * t * bays * .5f );
							const float strain =
								.91f * tension * tension * swell( u ) * face * ( 1 - peak( spot ) );
							return Glaze{ p, dye, .39f + .15f * stain, .046f, strain };
						} );

						// Offset the narrow radial ribs in front of the sheet. Suppress
						// secondary branches where the ribs pass beneath the orbit.
						for ( int j = 0; j <= bays; ++j ) {
							const float t = float( j ) / bays;
							const float a = low + t * sweepAngle;
							const float range = span( t );
							const bool behindLid = fore && fabsf( a - socketAngle ) < .21f;
							const auto ribPath = [&]( float u ) {
								const float r = 6 + u * ( range - 6 );
								return sheet( r, a ) + X * ( .26f + 1.44f * ( 1 - u ) * ( 1 - u ) );
							};
							const bool edge = j == bays || !j;
							fibre( 14, 6, 38, ribPath, X, V3{ edge ? 4.2f : 2.7f, edge ? 2.6f : .68f, .36f },
								   .76f, cuticle, edge ? salt : wine );
							if ( j == bays || behindLid )
								continue;
							const V3 fork = ribPath( .54f );
							const float tip = t + .54f / bays;
							fibre(
								8, 6, 40,
								[&]( float u ) {
									const float r = .46f * 6 + .54f * range;
									const V3 p = sheet( r + u * ( span( tip ) - r ),
														a + sweepAngle * ( tip - t ) * u * u );
									return p + X * ( .22f + ( fork.x - sheet( r, a ).x - .22f ) * ( 1 - u ) );
								},
								X, V3{ .85f, .46f, .12f }, .69f, wine, meat );
						}
						fibre( fore ? 56 : 44, 6, 39, outline, X, V3{ 1.18f, 1.81f, 1.08f }, .88f, clot, wine );
						// Ragged scales curl backwards at the cut edge. Long and short
						// groups leave negative spaces between opposing fans of fringe.
						const int scales = fore ? 25 : 18;
						for ( int j = 0; j < scales; ++j ) {
							const float t = ( j + .35f ) / scales;
							const V3 stem = outline( t );
							const V3 d = simd_normalize( stem - thorax );
							const V3 twist = simd_cross( d, X ) * s;
							const float reach = 4 + 9 * ripple( 1.27f * j + s ) + 7 * peak( ( t - .64f ) * 13 );
							fibre(
								5, 6, 39,
								[&]( float u ) {
									return quadratic( stem - d * 2, stem + d * ( .8f * reach ) + X * 2,
													  stem + d * reach + twist * 6 - X * ( 4 + s ), u );
								},
								twist, V3{ 1.8f, 3.2f, .19f }, .2f, cuticle, j % 4 ? petrol : vellum );
						}
						if ( !fore ) {
							// One trailing tongue is torn short. The remaining tip curls
							// forward, exposing the dark underside and a pale median nerve.
							const V3 attachment = outline( .209f );
							const auto tail = [&]( float u ) {
								return quadratic( attachment + Z * 7, V3{ -44, 72 * s, 11 },
												  V3{ 7, 82 * s, s < 0 ? 14.f : 24.f }, u );
							};
							fibre( 22, 14, 39, tail, Y, V3{ 12, 6, .39f }, .15f, petrol, vellum, -.74f );
							fibre( 14, 6, 38, tail, Y, V3{ 2.1f, 1.2f, .18f }, .9f, crust, salt );
							continue;
						}

						// Long almond-shaped sclera, an uneven annulus of amber fibres,
						// a narrow pupil. The outer fold lies beneath the wing surface.
						constexpr V3 lens[] = {
							{ -1, 30, 24 },		   { 1, 29, 22 },		  { 2, 27, 20 },
							{ 1.1f, 26, 18 },	   { 3, 25, 17 },		  { 5.3f, 24, 16 },
							{ 6.7f, 23, 14 },	   { 6.2f, 22.5f, 13 },	  { 4.1f, 22, 12 },
							{ 3.6f, 21, 11.6f },   { 4, 19, 11.4f },	  { 5, 15, 11 },
							{ 6, 11.4f, 10.6f },   { 6.7f, 10.6f, 9.8f }, { 7.4f, 9.6f, 9.3f },
							{ 8, 8.4f, 8.61f },	   { 8.55f, 6.9f, 8 },	  { 8.92f, 5.3f, 7.6f },
							{ 9.2f, 3.2f, 7.3f },  { 9.36f, 2.3f, 7.1f }, { 9.45f, 1.9f, 6.8f },
							{ 9.52f, 1.2f, 5.1f }, { 9.57f, .48f, 2.1f }, { 9.6f, .09f, .21f } };
						const V3 centre = sheet( socketRadius, socketAngle );
						const auto lid = [&]( int i, float v ) {
							const V3 h = lens[i];
							const float pinch = peak( ( i - 8.f ) / 3.9f );
							const float y = centre.y + h.y * cosf( v );
							const float z = centre.z +
											h.z * sinf( v ) * ( 1 - .32f * pinch * cosf( v ) * cosf( v ) ) +
											.28f * s * ( y - centre.y );
							const float a = atan2f( z - thorax.z, s * y );
							const float r = hypotf( z - thorax.z, y );
							const float seam =
								( .54f * sinf( 13 * v + s ) + 1.4f * sinf( v ) ) * peak( ( i - 4.f ) / 3 );
							// The distal side of the membrane turns forwards under the
							// sclera. Lift the globe 6 cm clear of that fold and its ribs.
							const float x = sheet( r, a ).x;
							return V3{ x + ( centre.x + 6 - x ) * std::min( 1.f, i / 9.f ) + h.x + seam, y, z };
						};
						const auto start = uint32_t( mesh.vertices.size() );
						constexpr int spokes = 72;
						skin( 23, spokes, 40, [&]( int i, float, float v ) {
							const float ray = ripple( 31 * v + .41f * i + 2.8f * sinf( 7 * v ) );
							const float patch = ripple( 6 * v + s + .29f * i );
							V3 dye = i < 4	 ? blend( clot, wine, patch )
									 : i < 8 ? blend( meat, vellum, patch )
											 : clot;
							float glow = .035f;
							if ( i >= 9 && i < 13 )
								dye = blend( vellum, salt, patch );
							if ( i > 13 && i < 20 ) {
								dye = blend( meat, yolk, .33f + .41f * ray + .24f * patch );
								glow = .34f + .33f * ray;
							}
							if ( i >= 20 )
								dye = voidDye;
							return Glaze{ lid( i, v ), dye, i < 8 ? .29f : .139f, glow,
										  -.89f * peak( ( i - 6.f ) / 2 ) };
						} );
						const uint32_t last = start + 23 * spokes;
						for ( int i = 2; i < spokes; ++i )
							mesh.indices.insert( mesh.indices.end(), { last, last + i - 1, last + i } );
						for ( int j = 0; j < 13; ++j ) {
							const float v = .26f + j * .215f;
							const V3 lash = lid( 5, v );
							fibre(
								6, 6, 38,
								[&]( float u ) {
									return quadratic( lash, lash + 7 * X + Z * 3,
													  lash + X * 2 + Z * ( 4 + 8 * sinf( v ) ) + aside * 7, u );
								},
								Y, V3{ 1.26f, .68f, .098f }, .54f, clot, crust );
						}
					}
					part = s < 0 ? 3 : 4;
					const V3 socket{ 0, 9 * s, 190 };
					const auto shaft = [&]( float u ) {
						return quadratic( socket, V3{ 24, 24 * s, 285 }, V3{ 10, 78 * s, 292 + s * 6 }, u );
					};
					fibre( 26, 10, 38, shaft, X, V3{ 5, 2.5f, .36f }, .83f, clot, salt );
					// Pectinate barbs turn with each independent shaft. The two ranks
					// have unequal depth and the outer rank rolls back over the ridge.
					for ( int j = 0; j < 21; ++j ) {
						const float t = .152f + .039f * j;
						const V3 stem = shaft( t );
						const V3 along = simd_normalize( shaft( t + .01f ) - shaft( t - .01f ) );
						const V3 across = s * simd_cross( along, X );
						const float span = 5 + 14 * sinf( .15f * j ) + 2.4f * sinf( 2.7f * j + s );
						for ( float rank : { -1.f, 1.f } ) {
							const float reach = span * ( rank < 0 ? .78f : 1 );
							const V3 tip = stem + along * ( .66f * reach ) + across * ( rank * reach ) -
										   X * ( 2 + rank * 3 );
							fibre(
								6, 6, 39,
								[&]( float u ) {
									return quadratic( stem, stem + across * ( .67f * rank * reach ) + X * 3,
													  tip, u );
								},
								along, V3{ 1.3f, 1.47f, .15f }, .41f, wine, j % 5 ? vellum : salt, .43f );
						}
					}
					part = 0;
					// A shaggy, salt-stiff collar breaks the pale face away from the
					// wing roots. The upper course falls across the lower one.
					for ( int tier : { 0, 1 } )
						for ( int j = 0; j < 17; ++j ) {
							const float a = .35f + j * .163f + .072f * tier;
							const V3 outward = X * cosf( a ) + aside * sinf( a );
							const V3 start = outward * 10 + Z * ( 155.f + 10 * tier );
							const float lift = 12 + 6 * ripple( j * 2.8f + s );
							const float reach = 17 + 10 * ripple( j * 1.25f + s ) - 5 * tier;
							const V3 end = start + outward * reach - Z * ( 8 + 9 * ripple( j + s ) );
							fibre(
								7, 6, 39,
								[&]( float u ) {
									return quadratic( start, start + outward * reach + Z * lift, end, u );
								},
								simd_cross( Z, outward ), V3{ 2.1f, 4.3f, .17f }, .31f, cuticle,
								j % 5 ? petrol : crust, -.37f );
						}
				}
				break;
			}
			case 6:
				appendFerry( mesh );
				break;
			case 7:
				rook::append( mesh );
				break;
			case 8: {
				root( 11, { 0, 0, 95 }, 84, brass );
				pod( { 0, 0, 127 }, { 67, 67, 41 }, blue );
				for ( int i = 0; i < 18; i++ ) {
					part = 1 + i * 4 / 18;
					V3 end = radial( i * 2.4f ) * ( 44 + i * 3.f ) + V3{ 0, 0, 157 + i * 7.f };
					curve( well, V3{ 0, 0, 189 } + radial( i * 2.4f + 1 ) * 75, end, 8, 4, kelp );
					eye( end, 9 + i % 4, i % 3 ? green : ember );
				}
				break;
			}
			case 9: {
				root( 4, { 0, 0, 164 }, 64, bone );
				part = 1;
				pod( { 0, 0, 180 }, { 26, 31, 54 }, shell );
				for ( float s : { -1.f, 1.f } ) {
					part = s < 0 ? 2 : 3;
					for ( int i = 0; i < 8; i++ ) {
						V3 t = { -14.f + i * 6, s * ( 50 + 17 * sinf( i * 2.f ) ), 233.f + 12 * i };
						curve( mantle, { -11, s * ( 129 - i * 5 ), 139.f + i * 5 }, t, 9, 1,
							   i % 2 ? shell : brass );
					}
					part = 1;
					eye( { 20, s * 11, 191 }, 8 );
				}
				part = 4;
				for ( int i = 0; i < 11; i++ )
					pod( beads - Z * ( 8.f * i ), { 7, 7, 9 }, bone );
				break;
			}
			case 10: {
				for ( int i = -12; i <= 12; i++ ) {
					V3 base = { 17 * cosf( i * .81f ), float( i * 8 ), 5 };
					V3 end = { 39, base.y + 20, 183 + 51 * cosf( i * .26f ) };
					// Divide the quadratic at 4/20. The bolted foot stays on
					// the paving while a shell sleeve encloses the flexure.
					V3 b = { -119, base.y, 260 };
					V3 lower = base * .8f + b * .2f, upper = b * .8f + end * .2f;
					V3 pin = lower * .8f + upper * .2f;
					auto color = i % 4 ? blue : brass;
					part = 0;
					pod( base, { 7, 6, 5 }, brass );
					curve( base, lower, pin, 6, 5.8f, color, 4 );
					pod( pin, { 10, 7, 10 }, color );
					part = 1 + ( i + 12 ) * 4 / 25;
					curve( pin, upper, end, 5.8f, 5, color, 16 );
					pod( end, { 8, 7, 11 }, i % 5 ? shell : green, i % 5 ? 0 : 2 );
					if ( i % 5 == 0 )
						eye( end + V3{ 9, 0, 0 }, 7 );
				}
				break;
			}
			case 11: {
				for ( int i = 0; i < 21; i++ ) {
					// The longest seven touch down. Two shorter ranks hang free.
					part = i % 3 == 0 ? 0 : i % 3 == 1 ? 2 : i < 11 ? 3 : 4;
					V3 p = radial( i * 2.4f ) * ( 83 - 2.f * i ) + V3{ 0, 0, 111 + 4.f * i };
					curve( mantle, p + Z * 24, p, 6, 8, kelp );
					curve( p, p + V3{ 2, 7, -55 }, { p.x, p.y, 1.f + ( i % 3 ) * 15 }, 10, 1, bone );
					curve( p, p + V3{ -4, 18, 37 }, V3{ 0, 0, 244 } + radial( i * .92f ) * 38, 9, .4, kelp );
					if ( i % 3 == 0 ) {
						pod( { p.x, p.y, 1 }, { 3, 3, 1 }, bone );
						eye( p + V3{ 9, 0, 4 }, 9 );
					}
				}
				part = 1;
				pod( { 0, 0, 160 }, { 52, 65, 51 }, blue );
				eye( { 52, 0, 154 }, 19, ember );
				break;
			}
		}
	}
};

// Rigid link in bind space. Compose it on the right of the parent's
// displacement so a rotating parent carries the child's bearing too.
M4 swivel( V3 joint, V3 axis, float angle ) {
	M4 m = simd_matrix4x4( simd_quaternion( angle, axis ) );
	m.columns[3].xyz = joint - simd_mul( m, simd_make_float4( joint, 0 ) ).xyz;
	return m;
}
M4 moveBy( V3 shift ) {
	M4 m = matrix_identity_float4x4;
	m.columns[3].xyz = shift;
	return m;
}
float flow( float u ) {
	u = std::clamp( u, 0.f, 1.f );
	return u * u * u * ( 10.f - u * ( 15.f - 6.f * u ) );
}
} // namespace
const char* deepName( int i ) {
	if ( i < 0 || i >= 12 )
		throw std::out_of_range( "unknown deep apparition" );
	return names[i];
}
void makeDeep( int i, Mesh& mesh ) {
	deepName( i );
	Tide{ mesh }.build( i );
}

// A single call in simulation time. Phase .65 is the opening of the reply.
// No hidden clock, camera dependency or accumulated integration error.
std::array<M4, 4> deepPose( int i, float phase, bool reverse ) {
	deepName( i );
	if ( !( phase >= 0 && phase <= 1 ) )
		throw std::invalid_argument( "Invalid deep apparition phase" );
	std::array<M4, 4> link;
	link.fill( matrix_identity_float4x4 );
	if ( phase == 0 || phase == 1 )
		return link;
	const auto pulse = [phase]( float onset, float crestAt, float end ) {
		return phase < crestAt ? flow( ( phase - onset ) / ( crestAt - onset ) )
							   : flow( ( end - phase ) / ( end - crestAt ) );
	};
	switch ( i ) {
		case 0: { // Glass Tide. Gather, rise, drift on the refill.
			const float lift = pulse( .32f, .65f, 1 );
			const float refill = pulse( .67f, .85f, 1 );
			link[0] = moveBy( Z * ( 19 * lift + 4 * refill ) );
			link[1] = simd_mul( link[0], swivel( crown, Z, -.18f * pulse( .08f, .47f, .93f ) ) );
			for ( int j = 0; j < 2; ++j ) {
				// Tie the narrowing skirt to the rise so the low pearls
				// cannot cross the floor. The second bank trails by .055.
				float pull = pulse( .35f + .055f * j, .67f + .055f * j, .94f + .055f * j );
				float angle = ( j ? 1.f : -1.f ) * lift * ( .15f * pull - .055f * refill );
				link[j + 2] = simd_mul( link[0], swivel( Z * 172, X, angle ) );
			}
			break;
		}
		case 1: { // Fog Collector. A search passes across the whole crown.
			float nod = -.068f * pulse( 0, .28f, .46f ) + .13f * pulse( .34f, .65f, .91f );
			link[0] = swivel( Z * 132, Y, nod );
			for ( int j = 0; j < 3; ++j ) {
				float delay = .111f * j;
				float bend = .19f * pulse( .07f + delay, .32f + delay, .58f + delay ) -
							 .12f * pulse( .4f + delay, .65f + .07f * j, .9f + .05f * j );
				link[j + 1] = simd_mul( link[0], swivel( collector, X, bend ) );
			}
			break;
		}
		case 2: { // Pearl Diver. Neck rings take up slack, the visor turns and surfaces.
			float sink = pulse( .04f, .33f, .58f ), look = pulse( .24f, .65f, .96f );
			link[0] = simd_mul( moveBy( Z * ( 8 * look - 9 * sink ) ), swivel( Z * 183, Z, -.52f * look ) );
			float slip = .24f * pulse( .25f, .54f, .75f ) - .09f * pulse( .64f, .81f, 1 );
			link[1] = simd_mul( link[0], swivel( plume, X, slip ) );
			link[2] = moveBy( Z * ( 1.7f * pulse( .36f, .57f, .94f ) - 1.5f * sink ) );
			link[3] = moveBy( Z * ( 3.3f * pulse( .4f, .61f, .97f ) - 3 * sink ) );
			break;
		}
		case 3: { // Clatterking. Keep the legs braced while the eyestalks spread.
			link[0] = swivel( Z * 79, Z, ( reverse ? .058f : -.058f ) * pulse( .11f, .45f, .84f ) );
			for ( int j = 0; j < 2; ++j ) {
				float s = j ? 1.f : -1.f;
				const bool lead = j == int( reverse );
				float seek = .088f * pulse( lead ? .05f : .17f, lead ? .24f : .36f, .51f );
				float spread =
					lead ? .29f * pulse( reverse ? .46f : .39f, .65f, 1 ) : .085f * pulse( .47f, .72f, .89f );
				link[j + 1] = simd_mul( link[0], swivel( V3{ 28, 12 * s, 91 }, X, s * ( seek - spread ) ) );
			}
			link[3] = simd_mul( link[0], swivel( comb, Y, .32f * pulse( .48f, .71f, .94f ) ) );
			break;
		}
		case 4: { // Cholera Rose. The inner folds turn first and expose the eye.
			for ( int j = 0; j < 3; ++j ) {
				float b = pulse( .1f + .12f * j, .48f + .085f * j, 1 - .051f * j );
				link[j] = swivel( rose, X, ( .42f - .113f * j ) * b );
			}
			link[3] = moveBy( X * ( 9 * pulse( .41f, .65f, .89f ) - 6 * pulse( .12f, .31f, .51f ) ) );
			break;
		}
		case 5: { // Brine Moth. A single folded beat and a delayed antennal whip.
			for ( int j = 0; j < 2; ++j ) {
				float s = j ? 1.f : -1.f;
				float tuck = pulse( .13f + .07f * j, .39f, .58f );
				float flare = pulse( .39f + .037f * j, .65f, .93f + .04f * j );
				float sweep = s * ( .57f * tuck - .38f * flare );
				link[j] = simd_mul( swivel( thorax, Z, sweep ), swivel( thorax, X, s * .18f * flare ) );
				float feel = .17f * pulse( .19f, .51f, .73f ) - .13f * pulse( .52f, .76f + .05f * j, 1 );
				link[j + 2] = swivel( V3{ 0, 9 * s, 190 }, X, s * feel );
			}
			break;
		}
		case 6:
			// FerryRig and FerrySkin drive the moored hull and rolling water.
			break;
		case 7:
			// RookRig and RookSkin operate in local anatomical charts.
			// The four old affine slots no longer displace the geometry.
			break;
		case 8: { // Well of Eyes. A falling spiral unwinds from the highest tier.
			for ( int j = 0; j < 4; ++j ) {
				float unwinding = pulse( .31f - .087f * j, .65f - .074f * j, .97f - .035f * j );
				float recoil = pulse( .56f + .044f * j, .73f + .047f * j, 1 );
				link[j] = swivel( well, Z, ( .44f - .037f * j ) * unwinding - .091f * recoil );
			}
			break;
		}
		case 9: { // Salt Oracle. Raise the two fans and leave the beads swinging.
			float incline = .23f * pulse( .12f, .52f, .91f ) - .06f * pulse( .69f, .84f, 1 );
			link[0] = swivel( Z * 164, X, incline );
			for ( int j = 0; j < 2; ++j ) {
				float s = j ? 1.f : -1.f;
				float open = .23f * pulse( .24f + .18f * j, .57f + .08f * j, .88f + .12f * j );
				link[j + 1] = simd_mul( link[0], swivel( mantle, X, -s * open ) );
			}
			float swing = .248f * pulse( .39f, .65f, .85f ) - .113f * pulse( .72f, .875f, 1 );
			link[3] = simd_mul( link[0], swivel( beads, X, swing - incline ) );
			break;
		}
		case 10: { // Ninth Wave. Four fronts break in order above fixed lower stems.
			for ( int j = 0; j < 4; ++j ) {
				float load = pulse( .03f + .08f * j, .24f + .07f * j, .49f + .061f * j );
				float spill = pulse( .27f + .084f * j, .53f + .06f * j, .85f + .05f * j );
				link[j] = swivel( crest, Y, .31f * spill - .19f * load );
			}
			break;
		}
		case 11: { // Thaw. Short pieces break free of the still, floor-reaching rank.
			link[0] = swivel( mantle, Z, -.39f * pulse( .18f, .65f, .94f ) );
			link[1] = swivel( mantle, Y, .125f * pulse( .36f, .69f, 1 ) );
			link[2] = swivel( mantle, X, -.20f * pulse( .27f, .56f, .86f ) );
			link[3] = swivel( mantle, X, .17f * pulse( .44f, .73f, .99f ) );
			break;
		}
	}
	return link;
}
} // namespace orra
