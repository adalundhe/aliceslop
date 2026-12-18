#pragma once
#include "Game/Wildlife/RockDoves.hpp"

namespace orra::doves {
// A four-link packet for body, head, feet and tail. A second packet
// for the paired arms and hands. Rigid vertices carry one local index
// in uv.w, with no tissue weight, dissolve drive, reply or emission.
struct Plumage {
	// Generic untextured chart. Emission is zero. The rook plumage
	// shader requires the rook's flight rig and distinct vane coordinates.
	static constexpr float material = 34.f;
	enum class Coat { Plain, Nape };
	enum class Tract { Tail, Secondary, Primary, Covert, Scapular };
	// Both legs keep the old rigid link outside a ground transfer. Put
	// the six existing parts together so only their transforms change.
	static constexpr std::array<uint32_t, 3> legIndices{ 144, 144, 192 };
	static constexpr uint32_t legs = 2 * ( legIndices[0] + legIndices[1] + legIndices[2] );
	static V3 heel( float side ) { return V3{ -.4f, side * 2, .25f * cosf( pi / 6 ) }; }
	static V3 hock( float side ) { return V3{ -2.3f, side * 2, 4.8f }; }
	static V3 knee( float side ) { return V3{ .96f, side * 1.73f, 9.f }; }
	uint32_t wingStart = 0;
	void build( Mesh& mesh ) {
		if ( !mesh.vertices.empty() || !mesh.indices.empty() )
			throw std::invalid_argument( "Dove mesh destination must be empty" );
		const V3 ash{ .139f, .172f, .218f }, slate{ .063f, .082f, .117f }, ink{ .029f, .033f, .043f },
			rose{ .36f, .082f, .063f };
		mantle( mesh, ash, slate );
		loft( mesh, 2, { 3.34f, 0, 13.45f }, { 8.16f, 0, 20.35f }, 2.95f, 2.95f, slate, .51f, 12, Coat::Nape );
		loft( mesh, 2, { 4.05f, 0, 18.66f }, { 11.56f, 0, 19.47f }, 2.74f, 2.76f, slate );
		loft( mesh, 2, { 9, 0, 19 }, { 14, 0, 17.9f }, .76f, .62f, ink, .31f, 8 );
		loft( mesh, 2, { 10, 0, 19.46f }, { 12.56f, 0, 18.99f }, .87f, .55f, V3{ .54f, .56f, .56f }, .48f, 8 );
		for ( float side : { -1.f, 1.f } ) {
			const V3 eye{ 9, side * 2.52f, 19.6f };
			loft( mesh, 2, eye - V3{ .61f, 0, 0 }, eye + V3{ .61f, 0, 0 }, .28f, .57f, { .65f, .241f, .045f },
				  .32f, 8 );
			const V3 pupil = eye + V3{ .07f, side * .235f, 0 };
			loft( mesh, 2, pupil - V3{ .34f, 0, 0 }, pupil + V3{ .34f, 0, 0 }, .14f, .36f,
				  { .006f, .009f, .012f }, .17f, 8 );
		}
		// Short mantle feathers lap onto a restricted pale rump patch.
		for ( int k = -2; k <= 2; ++k ) {
			const float i = float( k ), y = i * .89f;
			vane( mesh, 1, V3{ 1.5f, y, 16.70f - .194f * i * i },
				  V3{ -8.12f + .39f * i * i, y * 1.57f, 14.58f - .205f * i * i }, 1.02f,
				  ash * ( .92f + .05f * ( k & 1 ) ), Tract::Scapular );
		}
		for ( int k = 0; k < 12; ++k ) {
			const float i = float( k ) - 5.5f;
			const float arch = i * i, outer = std::abs( i ) / 5.5f;
			vane( mesh, 4, V3{ -5.f, i * .38f, 13 - .008f * arch },
				  V3{ -19.77f + .103f * arch, i * 1.058f, 11.94f - .058f * arch }, .86f,
				  ash * ( .76f + .14f * outer ), Tract::Tail );
		}
		for ( float side : { -1.f, 1.f } ) {
			size_t next = mesh.indices.size();
			auto part = [&]( size_t i ) {
				next += legIndices[i];
				if ( next != mesh.indices.size() )
					throw std::logic_error( "Incomplete dove leg" );
			};
			const V3 pad = heel( side ), ankle = hock( side );
			loft( mesh, 3, ankle, knee( side ), .74f, .77f, ash * .62f, .68f, 6 );
			part( 0 );
			loft( mesh, 3, pad, ankle, .34f, .36f, rose, .5f, 6 );
			part( 1 );
			for ( V3 toe :
				  { V3{ -1.89f, 0, 0 }, V3{ 2.1f, -1.28f, 0 }, V3{ 3.36f, 0, 0 }, V3{ 2.28f, 1.28f, 0 } } )
				loft( mesh, 3, pad, pad + toe, .18f, .25f, rose, .58f, 4 );
			part( 2 );
		}
		wingStart = uint32_t( mesh.indices.size() );
		for ( int i = 0; i < 2; ++i ) {
			const float side = i ? 1.f : -1.f;
			const unsigned arm = 1 + i * 2, hand = arm + 1;
			// Each vane has its own camber and shaft line. The secondaries
			// overlap two dark bars on each extended wing.
			for ( int j = 0; j < 10; ++j ) {
				const float u = float( j ) / 9;
				const float chord = 5.2f + 1.6f * u + 1.9f * sinf( pi * u );
				vane( mesh, arm, V3{ .1f, 9.57f * u * side, 0 },
					  V3{ -chord, ( -.52f + 13.1f * u ) * side, -.14f - .3f * u }, 1.05f, ash,
					  Tract::Secondary );
			}
			for ( int j = 0; j < 7; ++j ) {
				const float u = float( j ) / 6;
				vane( mesh, arm, V3{ .18f, ( .43f + 8.6f * u ) * side, .58f },
					  V3{ -2.32f - 1.41f * u, ( .17f + 10.47f * u ) * side, .21f }, 1.23f,
					  ash * ( 1.10f - .12f * u ), Tract::Covert );
			}
			loft( mesh, arm, {}, { 0, 10.56f * side, 0 }, .97f, .81f, ash, .61f, 8 );
			for ( int j = 0; j < 10; ++j ) {
				const float u = float( j ) / 9, t = u * ( 1.52f - .52f * u );
				// A round leading tip, then the inner primaries shorten
				// towards the distal secondaries instead of a square cuff.
				const float length = 20.85f + 2.85f * t - 17.6f * t * t;
				vane( mesh, hand, V3{ -t * 1.15f, ( 3.35f - 3.3f * t ) * side, -.31f * t },
					  V3{ -.23f - 7.39f * t, length * side, -.18f - .72f * t }, 1.17f,
					  ash * ( .68f + .19f * t ), Tract::Primary );
			}
			// The covert row beds into the wrist and leading metacarpal.
			for ( int j = 0; j < 6; ++j ) {
				const float t = float( j ) / 5;
				vane( mesh, hand, V3{ -.13f, ( -.17f + 7.62f * t ) * side, .23f - .2f * t },
					  V3{ -4.5f + 2.1f * t, ( .65f + 9.84f * t ) * side, .08f - .26f * t }, 1.24f,
					  ash * ( .92f - .29f * t ), Tract::Covert );
			}
			loft( mesh, hand, { 0, -.4f * side, 0 }, { -.44f, 11.f * side, -.41f }, .67f, .61f, ash * 1.24f,
				  .59f, 8 );
		}
		if ( !wingStart || wingStart >= mesh.indices.size() || mesh.indices.size() > 14000 ||
			 mesh.vertices.size() > 5000 )
			throw std::length_error( "Dove mesh budget" );
	}

private:
	static uint32_t add( Mesh& m, unsigned link, V3 p, V3 n, V3 c, float rough ) {
		uint32_t index = uint32_t( m.vertices.size() );
		m.vertices.push_back( { simd_make_float4( p, material ),
								simd_make_float4( n, rough ),
								simd_make_float4( c, 0 ),
								{ 0, 0, 0, float( link ) } } );
		return index;
	}
	static void tri( Mesh& m, uint32_t a, uint32_t b, uint32_t c ) {
		m.indices.insert( m.indices.end(), { a, b, c } );
	}
	// One authored profile in centimetres from the upper tail coverts
	// through the keel and breast. A single moving crop has no circular
	// seam where the darker down meets the mantle.
	static void mantle( Mesh& m, V3 ash, V3 slate ) {
		using weather::ramp;
		struct Ring {
			float fore, width, low, high;
			V3 at( float y, float z ) const {
				return V3{ fore, y * width, .5f * ( low + high + ( high - low ) * z ) };
			}
		};
		static constexpr Ring rings[]{
			{ -10.9f, 0, 12.44f, 12.44f },	 { -9.6f, 2.13f, 11.51f, 13.65f }, { -7.9f, 2.96f, 10.57f, 14.36f },
			{ -6.3f, 3.45f, 9.48f, 14.92f }, { -4.7f, 3.94f, 8.19f, 15.58f },  { -2.5f, 4.31f, 7.12f, 16.14f },
			{ .15f, 4.63f, 6.54f, 16.62f },	 { 2.57f, 4.53f, 6.68f, 17.04f },  { 4.59f, 4.15f, 7.33f, 17.61f },
			{ 6.34f, 3.61f, 8.31f, 17.49f }, { 7.94f, 2.66f, 9.49f, 16.27f },  { 9.1f, 1.49f, 11.f, 14.93f },
			{ 9.68f, 0, 12.89f, 12.89f } };
		constexpr unsigned n = 12, bands = std::size( rings ) - 2;
		const uint32_t start = add( m, 1, rings[0].at( 0, 0 ), V3{ -1, 0, 0 }, ash * .7f, .68f );
		for ( unsigned i = 1; i <= bands; ++i ) {
			const auto& r = rings[i];
			for ( unsigned j = 0; j < n; ++j ) {
				const float phi = j * ( 2 * pi / n ), y = cosf( phi ), z = sinf( phi );
				const V3 p = r.at( y, z );
				const V3 along = rings[i + 1].at( y, z ) - rings[i - 1].at( y, z );
				const V3 around{ 0, -z * r.width, .5f * y * ( r.high - r.low ) };
				const V3 normal = simd_normalize( simd_cross( around, along ) );
				const float throat = ramp( .8f, 6.f, p.x ) * ramp( 10.25f, 16.25f, p.z );
				const float collar = throat * ramp( .2f, .81f, std::abs( y ) );
				const float rump =
					ramp( 5.4f, 7.7f, -p.x ) * ( 1 - ramp( 8.1f, 10.2f, -p.x ) ) * ramp( .66f, .99f, z );
				V3 colour = ash * ( .65f + .31f * ramp( -.26f, .74f, z ) );
				colour += ( slate - colour ) * throat;
				colour += ( V3{ .081f, .06f, .106f } - colour ) * collar;
				colour += ( V3{ .218f, .251f, .292f } - colour ) * rump;
				add( m, 1, p, normal, colour, .68f - .13f * throat );
			}
		}
		const uint32_t end = add( m, 1, rings[bands + 1].at( 0, 0 ), V3{ 1, 0, 0 }, ash * .6f, .65f );
		join( m, start, end, n, bands );
	}
	static void loft( Mesh& m, unsigned link, V3 a, V3 b, float width, float height, V3 colour,
					  float rough = .66f, int sides = 12, Coat coat = Coat::Plain ) {
		const V3 d = ( b - a ) * .5f, axis = simd_normalize( d );
		const V3 across = simd_normalize( simd_cross( V3{ 0, 0, 1 }, axis ) ), up = simd_cross( axis, across );
		const uint32_t start = add( m, link, a, -axis, colour, rough );
		const unsigned bands = sides > 8 ? 7 : sides > 4 ? 4 : 2;
		const unsigned n = unsigned( sides );
		for ( unsigned i = 1; i <= bands; ++i ) {
			const float slope = pi * ( float( i ) / ( bands + 1 ) - .5f );
			const float x = sinf( slope ), r = cosf( slope );
			for ( unsigned j = 0; j < n; ++j ) {
				const float phi = j * ( 2 * pi / n );
				const V3 y = r * cosf( phi ) * across, z = r * sinf( phi ) * up;
				const V3 normal = simd_normalize( axis * ( x / simd_length( d ) ) + y / width + z / height );
				V3 p = a + d * ( 1.f + x ) + y * width + z * height;
				V3 pigment = colour * ( .9f + .14f * normal.z );
				if ( coat == Coat::Nape ) {
					const float flanks = weather::ramp( .41f, .94f, std::abs( normal.y ) );
					const float sheen = flanks * ( 1 - weather::ramp( 17.52f, 19.06f, p.z ) );
					pigment += ( V3{ .047f, .103f, .099f } - pigment ) * sheen;
				}
				add( m, link, p, normal, pigment, rough );
			}
		}
		const uint32_t end = add( m, link, b, axis, colour, rough );
		join( m, start, end, n, bands );
	}
	static void join( Mesh& m, uint32_t start, uint32_t end, unsigned n, unsigned bands ) {
		for ( unsigned j = 0; j < n; ++j ) {
			uint32_t k = start + 1 + j, l = start + 1 + ( j + 1 ) % n;
			tri( m, start, l, k );
			for ( unsigned i = 1; i < bands; ++i ) {
				tri( m, k, l, k + n );
				tri( m, l, l + n, k + n );
				k += n;
				l += n;
			}
			tri( m, k, l, end );
		}
	}
	static void vane( Mesh& m, unsigned link, V3 start, V3 tip, float width, V3 ash, Tract tract ) {
		const V3 d = tip - start;
		const V3 side = simd_normalize( V3{ -d.y, d.x, 0 } ), upper = simd_normalize( simd_cross( d, side ) );
		const uint32_t first = uint32_t( m.vertices.size() );
		const unsigned rows = tract == Tract::Covert || tract == Tract::Scapular ? 3
							  : tract == Tract::Tail							 ? 7
																				 : 6;
		for ( unsigned j = 0; j < rows; ++j ) {
			const float t = float( j ) / ( rows - 1 );
			const float end = tract == Tract::Tail ? .54f : tract == Tract::Secondary ? .42f : .19f;
			const float w = width * ( end + ( 1 - end ) * sqrtf( std::max( 0.f, sinf( t * pi ) ) ) );
			float above = 1, below = .83f;
			switch ( tract ) {
				case Tract::Tail:
					above = j >= 5 ? .14f : .86f;
					below = .88f * above;
					break;
				case Tract::Secondary:
					above = j == 3 ? .14f : j > 3 ? .52f : .86f;
					below = 1.47f - .69f * t;
					break;
				case Tract::Primary:
					above = 1.f - .79f * weather::ramp( .19f, .87f, t );
					below = 1.51f * above;
					break;
				case Tract::Covert:
					above = j == 2 ? .14f : 1.08f;
					below = 1.72f;
					break;
				case Tract::Scapular:
					above = j == 2 ? .68f : 1.f;
					break;
			}
			// Duplicate the two thin edges. A single normal across a
			// vane would point sideways on both faces at the same pixel.
			for ( int face : { 1, -1 } )
				for ( int k = -1; k <= 1; ++k ) {
					const float height = face > 0 ? .19f : -.088f;
					const V3 p = start + d * t + side * ( k * w ) + upper * ( ( k ? 0.f : height ) * w );
					const V3 n = simd_normalize( upper * float( face ) + side * ( k * std::abs( height ) ) );
					const float shade = ( face > 0 ? above : below ) * ( k ? .93f : 1.04f );
					add( m, link, p, n, ash * shade, face > 0 ? .64f : .71f );
				}
			if ( j ) {
				const uint32_t base = first + 6 * ( j - 1 );
				for ( uint32_t k : { 0u, 1u, 3u, 4u } ) {
					const uint32_t a = base + k, b = a + 1;
					if ( k < 3 ) {
						tri( m, a, a + 6, b );
						tri( m, b, a + 6, b + 6 );
					} else {
						tri( m, a, b, a + 6 );
						tri( m, b, b + 6, a + 6 );
					}
				}
			}
		}
		for ( unsigned j : { 0u, rows - 1 } ) {
			const V3 axis = simd_normalize( d ) * ( j ? 1.f : -1.f );
			const uint32_t cap = uint32_t( m.vertices.size() );
			for ( unsigned k : { 0u, 1u, 2u, 4u } ) {
				const auto v = m.vertices[first + 6 * j + k];
				add( m, link, v.p.xyz, axis, v.c.xyz, .71f );
			}
			tri( m, cap, cap + ( j ? 2 : 1 ), cap + ( j ? 1 : 2 ) );
			tri( m, cap, cap + ( j ? 3 : 2 ), cap + ( j ? 2 : 3 ) );
		}
	}
};
} // namespace orra::doves
