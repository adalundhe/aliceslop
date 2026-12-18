#pragma once
#include "Game/Wildlife/BrownRat.hpp"
#include <initializer_list>

namespace orra::rats {

// Joint-local centimetres. Four links per draw. A continuous contour
// crosses the waist and cheeks. Rings of the bare tail diminish distally.
struct Model {
	static constexpr unsigned packets = 6, joints = packets * 4;
	static constexpr float foreArm = 2.83f, foreShank = 3.25f, thigh = 3.70f, calf = 3.92f, caudal = 2.36f;
	static constexpr float chart = 34.f;
	std::array<uint32_t, packets + 1> offsets{};

	void build( Mesh& m ) {
		if ( !m.vertices.empty() || !m.indices.empty() )
			throw std::invalid_argument( "Occupied rat mesh" );
		const V3 guard{ .121f, .077f, .052f }, under{ .216f, .162f, .129f }, mask{ .067f, .043f, .031f };
		const V3 pinna{ .296f, .134f, .107f }, heel{ .234f, .133f, .113f }, pad{ .336f, .195f, .157f };
		const V3 graphite{ .006f, .004f, .003f };
		coat( m, 0, guard,
			  { { -4.25f, -.46f, 0, 0 },
				{ -3.63f, -.25f, 1.6f, 1.73f },
				{ -2.1f, -.03f, 2.81f, 2.8f },
				{ -.25f, .16f, 3.12f, 3.22f },
				{ 1.64f, .11f, 3.14f, 3.29f },
				{ 3.72f, -.08f, 2.87f, 3.11f },
				{ 5.3f, -.18f, 2.26f, 2.58f },
				{ 6.6f, -.23f, 0, 0 } } );
		coat( m, 1, guard * 1.12f,
			  { { -5.96f, 0, 0, 0 },
				{ -4.42f, .03f, 2.53f, 2.69f },
				{ -2.58f, -.08f, 2.91f, 2.94f },
				{ -.6f, -.16f, 2.83f, 2.87f },
				{ .82f, -.25f, 2.58f, 2.65f },
				{ 2.67f, -.21f, 2.15f, 2.21f },
				{ 3.9f, -.22f, 0, 0 } } );
		coat( m, 2, guard,
			  { { -1.7f, 0, 0, 0 },
				{ -.7f, .12f, 1.75f, 1.81f },
				{ .65f, .28f, 2.07f, 2.09f },
				{ 1.65f, .19f, 2.14f, 2.04f },
				{ 2.73f, .01f, 1.83f, 1.73f },
				{ 3.8f, -.20f, 1.26f, 1.22f },
				{ 4.97f, -.55f, .74f, .65f },
				{ 5.75f, -.54f, 0, 0 } } );
		oval( m, 2, V3{ 3.91f, 0, -1.f }, V3{ 1.51f, .79f, .56f }, under, .73f, 8 );
		for ( float s : { -1.f, 1.f } ) {
			const V3 eye{ 2.93f, 1.6f * s, .57f };
			oval( m, 2, eye, V3{ .51f, .213f, .42f }, mask * .62f, .61f, 10 );
			oval( m, 2, eye + V3{ .055f, .103f * s, -.045f }, V3{ .344f, .236f, .32f }, graphite, .094f, 10 );
			// Sloping ears show a rolled rim, dark concha and a fine fold.
			const V3 ear{ .02f, s * 1.85f, 1.58f };
			oval( m, 2, ear, V3{ .43f, .77f, 1.24f }, mask, .62f, 10 );
			oval( m, 2, ear + V3{ .158f, .075f * s, .04f }, V3{ .365f, .69f, 1.057f }, pinna, .49f, 10 );
			oval( m, 2, ear + V3{ .336f, .146f * s, -.06f }, V3{ .25f, .5f, .824f }, pinna * .32f, .55f, 8 );
			strand( m, 2, ear + V3{ .45f, .05f * s, -.36f }, ear + V3{ .61f, .29f * s, .41f }, .092f, .065f,
					pinna, .59f, 5 );
			oval( m, 3, V3{ .89f, s * .565f, -.64f }, V3{ 1.14f, .65f, .63f }, under, .67f, 8 );
			for ( int i = 0; i < 4; ++i ) {
				const float h = float( i );
				const V3 p{ 1.32f + .13f * h, s * .96f, -.89f + h * .15f };
				const V3 q = p + V3{ .84f * h - 1.62f, s * ( 3.1f + .22f * h ), .42f * h - .57f };
				strand( m, 3, p, q, .037f, .009f, h == 2 ? mask : under * 1.17f, .46f, 4 );
			}
			oval( m, 3, V3{ 2.385f, .245f * s, -.48f }, V3{ .132f, .115f, .113f }, mask * .28f, .23f, 6 );
		}
		oval( m, 3, V3{ 1.56f, 0, -.57f }, V3{ .98f, .624f, .47f }, guard, .53f, 8 );
		oval( m, 3, V3{ 2.15f, 0, -.50f }, V3{ .353f, .492f, .33f }, pinna * .56f, .24f, 8 );

		for ( unsigned i = 0; i < 4; ++i ) {
			const bool front = i < 2;
			const unsigned bone = 4 + 3 * i;
			const float a = front ? foreArm : thigh, b = front ? foreShank : calf;
			const float r = front ? .927f : 1.34f;
			oval( m, bone, V3{ .42f * a, 0, 0 }, V3{ .66f * a, r, r * 1.21f }, guard, .78f, 10 );
			oval( m, bone + 1, V3{ .38f * b, 0, 0 }, V3{ .63f * b, r * .61f, r * .66f }, guard * .79f, .67f,
				  8 );
			strand( m, bone + 1, V3{ .59f * b, 0, 0 }, V3{ b + .041f, 0, 0 }, .46f, .259f, heel, .57f, 7 );
			const float ankle = front ? .87f : 1.19f;
			strand( m, bone + 2, V3{ -.08f, 0, ankle }, V3{ .7f, 0, .30f }, .33f, .32f, heel, .63f, 6 );
			const float d = front ? .63f : 1.09f;
			oval( m, bone + 2, V3{ d, 0, .282f }, V3{ d + .5f, .61f, .282f }, heel, .52f, 8 );
			for ( int toe = 0; toe < ( front ? 4 : 5 ); ++toe ) {
				const float w = float( toe ) - ( front ? 1.5f : 2.f );
				const float reach = 2 * d + ( front ? .85f : 1.05f ) - .137f * w * w;
				const V3 a0{ 1.65f * d, .196f * w, .153f }, b0{ reach, .364f * w, .145f };
				strand( m, bone + 2, a0, b0, .15f, .123f, pad, .5f, 5 );
				strand( m, bone + 2, b0, b0 + V3{ .181f, .019f * w, -.072f }, .086f, .021f, under * 1.46f, .42f,
						4 );
			}
		}
		for ( unsigned j = 0; j < 8; ++j ) {
			const float root = .517f - .05f * j, tip = root - .05f;
			const auto tint = heel * ( .62f + .032f * j );
			profile( m, 16 + j, tint, .55f, 8,
					 { { -.088f, 0, 0, 0 },
					   { -.042f, 0, root, root },
					   { .41f, 0, root, root },
					   { .49f, 0, root * .886f, root * .886f },
					   { .58f, 0, root * .972f, root * .972f },
					   { 1.36f, 0, tip, tip },
					   { 1.45f, 0, tip * .91f, tip * .91f },
					   { 1.53f, 0, tip, tip },
					   { caudal + .042f, 0, tip, tip },
					   { caudal + .099f, 0, 0, 0 } },
					 V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, false );
		}
		offsets[packets] = uint32_t( m.indices.size() );
		for ( unsigned i = 0; i < packets; ++i )
			if ( offsets[i] >= offsets[i + 1] )
				throw std::logic_error( "Missing rat packet" );
		if ( m.vertices.size() > 3200 || m.indices.size() > 14640 )
			throw std::length_error( "Rat mesh exceeded budget" );
	}

private:
	struct Slice {
		float x, z, width, height;
	};
	void profile( Mesh& mesh, unsigned bone, V3 rgb, float rough, unsigned sides,
				  std::initializer_list<Slice> rings, V3 base, V3 axis, V3 side, bool fur ) {
		const unsigned part = bone / 4;
		if ( part && !offsets[part] )
			offsets[part] = uint32_t( mesh.indices.size() );
		const unsigned first = uint32_t( mesh.vertices.size() );
		const V3 up = simd_cross( axis, side );
		auto triangle = [&]( uint32_t a, uint32_t b, uint32_t c ) {
			auto at = [&]( unsigned i ) -> V3 { return mesh.vertices[i].p.xyz; };
			const auto n = simd_normalize( simd_cross( at( b ) - at( a ), at( c ) - at( a ) ) );
			for ( unsigned i : { a, b, c } )
				mesh.vertices[i].n.xyz += n;
			mesh.indices.insert( mesh.indices.end(), { a, b, c } );
		};
		unsigned prior = 0, span = 0, row = 0;
		for ( auto section : rings ) {
			const auto begin = uint32_t( mesh.vertices.size() );
			const unsigned count = section.width ? sides : 1;
			for ( unsigned i = 0; i < count; ++i ) {
				const float angle = 2.f * pi * i / sides;
				const float t = count > 1 ? sinf( angle ) : 0.f;
				const V3 point = base + axis * section.x + up * ( section.z + section.height * t ) +
								 side * ( section.width * cosf( angle ) );
				const float mottling = float( ( 131 * i + 61 * row + 19 * bone ) % 17 ) / 16.f;
				const float grain = .89f + .21f * mottling;
				const V3 colour = fur ? rgb * ( grain - .21f * t ) +
											V3{ .093f, .093f, .082f } * weather::ramp( .36f, .84f, -t )
									  : rgb * ( .935f + .07f * grain );
				mesh.vertices.push_back( { simd_make_float4( point, chart ), V4{ 0, 0, 0, rough },
										   simd_make_float4( colour, 0 ),
										   V4{ 0, 0, 0, float( 1 + bone % 4 ) } } );
			}
			if ( span )
				for ( unsigned i = 0; i < sides; ++i ) {
					const auto a = prior + i % span, b = prior + ( i + 1 ) % span;
					const auto c = begin + i % count, d = begin + ( i + 1 ) % count;
					if ( span > 1 )
						triangle( a, b, c );
					if ( count > 1 )
						triangle( c, b, d );
				}
			prior = begin;
			span = count;
			++row;
		}
		for ( size_t i = first; i < mesh.vertices.size(); ++i ) {
			auto& n = mesh.vertices[i].n;
			n.xyz = simd_normalize( n.xyz );
		}
	}
	void coat( Mesh& m, unsigned bone, V3 c, std::initializer_list<Slice> rings ) {
		profile( m, bone, c, .761f, 16, rings, V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, true );
	}
	void oval( Mesh& m, unsigned bone, V3 centre, V3 r, V3 c, float rough, unsigned sides ) {
		profile( m, bone, c, rough, sides,
				 { { -r.x, 0, 0, 0 },
				   { -.735f * r.x, 0, .678f * r.y, .678f * r.z },
				   { 0, 0, r.y, r.z },
				   { .735f * r.x, 0, .678f * r.y, .678f * r.z },
				   { r.x, 0, 0, 0 } },
				 centre, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, false );
	}
	void strand( Mesh& m, unsigned bone, V3 from, V3 to, float a, float b, V3 c, float rough, unsigned sides ) {
		const V3 axis = simd_normalize( to - from );
		const V3 guide = std::abs( axis.z ) > .91f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 };
		const V3 side = simd_normalize( simd_cross( guide, axis ) );
		const float d = simd_distance( from, to );
		profile( m, bone, c, rough, sides,
				 { { -.15f * a, 0, 0, 0 }, { 0, 0, a, a }, { d, 0, b, b }, { d + .15f * b, 0, 0, 0 } }, from,
				 axis, side, false );
	}
};
} // namespace orra::rats
