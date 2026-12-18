#pragma once
#include "Game/Enemies/WidowDress.hpp"
#include "Game/Characters/Nell/TissueSite.hpp"
#include <cstddef>
#include <stdexcept>

namespace orra {
namespace widowFlesh {
// Measurements in centimetres in the caller skull frame. Undo the shear,
// weather bend and ORR1 reflection before painting the old mandible.
constexpr V3 origin{ 18.1f, -1.8f, 178.2f };
constexpr V3 forward{ .987778f, -.153332f, -.027996f };
constexpr V3 left{ .155789f, .965561f, .208378f };
constexpr V3 up{ -.004919f, -.210193f, .977648f };
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
constexpr float pi = std::numbers::pi_v<float>;
inline V3 skull( V3 p ) {
	p.y = -p.y;
	p.z -= .068f * p.y;
	p.y -= 2.8f * sinf( .043f * p.z );
	p = ( p - origin ) / 1.04f;
	return V3{ simd_dot( p, forward ), simd_dot( p, left ), simd_dot( p, up ) };
}
inline V3 bind( V3 p ) {
	p = origin + 1.04f * ( p.x * forward + p.y * left + p.z * up );
	p.y += 2.8f * sinf( .043f * p.z );
	p.z += .068f * p.y;
	p.y = -p.y;
	return p;
}
inline float fade( float low, float high, float x ) {
	float t = std::clamp( ( x - low ) / ( high - low ), 0.f, 1.f );
	return t * t * ( 3.f - 2.f * t );
}
inline float hill( float x, float w ) {
	x /= w;
	return expf( -x * x );
}
inline V3 blend( V3 a, V3 b, float t ) {
	return a + t * ( b - a );
}

inline void mandible( Mesh& mesh, size_t first, size_t end ) {
	if ( first >= end || end > mesh.vertices.size() )
		throw std::runtime_error( "Missing Bell Widow bind range" );
	int jaw = 0, anchored = 0;
	for ( size_t i = first; i < end; ++i ) {
		auto& v = mesh.vertices[i];
		if ( v.uv.w != 2 )
			continue;
		const V3 p = skull( v.p.xyz );
		// ORR1 stores linear dye with scalar patina. The pale paired
		// rami, chin and seven teeth overlap both the clapper shaft and
		// the sewn lappets in space. Exclude these by pigment as well.
		if ( p.x <= 3 || p.z <= -21 || p.z >= -6 || fabsf( p.y ) >= 12.5f ||
			 ( p.z >= -11.5f && ( fabsf( p.y ) <= 6.2f || p.x >= 9 ) ) || v.c.x <= .38f ||
			 v.c.y <= .60f * v.c.x || v.c.z <= .40f * v.c.x )
			continue;
		v.uv.z = fade( 6, 11, -p.z );
		++jaw;
		anchored += p.z <= -11;
	}
	if ( jaw != 401 || anchored != 352 )
		throw std::runtime_error( "Bell Widow jaw and teeth need refitting to chorus.orra" );
}

constexpr V3 wax{ .585f, .384f, .255f }, ivory{ .786f, .642f, .419f }, root{ .285f, .107f, .050f },
	chalk{ .527f, .422f, .353f }, hide{ .322f, .163f, .127f }, bruise{ .105f, .042f, .055f },
	sinew{ .479f, .218f, .152f }, graft{ .251f, .041f, .041f }, gum{ .296f, .055f, .068f },
	sore{ .158f, .012f, .024f }, clot{ .051f, .005f, .014f }, pit{ .008f, .003f, .008f };
struct Finish {
	float material, roughness;
	TissueSite site = TissueSite::None;
};
constexpr Finish skin{ 39, .48f }, tendon{ 39, .37f, TissueSite::Tendon }, lining{ 40, .254f },
	film{ 40, .127f }, enamel{ 38, .266f };
struct Point {
	V3 p, rgb;
	float weight = 0;
	float lid = 0;
};
struct Curve {
	V3 a, b, c, d;
	V3 at( float t ) const {
		const float u = 1 - t;
		return u * u * ( u * a + 3 * t * b ) + t * t * ( 3 * u * c + t * d );
	}
	// Width follows the projection of the fibre, depth points forward.
	V3 across( float t ) const {
		const float u = 1 - t;
		return simd_normalize( simd_cross( X, u * u * ( b - a ) + 2 * t * u * ( c - b ) + t * t * ( d - c ) ) );
	}
};

// Multi-scale relief in the bind frame, shared by the cut edges and
// the skin. Smaller flecks survive in the dye where height is subdued.
inline float ground( float a, float b ) {
	float w = .71f * sinf( 1.34f * a - .77f * b ) + .44f * cosf( 2.34f * b + 1.67f * a );
	return .54f * sinf( a + 1.29f * b + w ) + .31f * cosf( 3.12f * a - 2.46f * b + w ) +
		   .15f * sinf( 5.62f * b + 4.41f * a );
}
inline float unit( float t ) {
	return std::clamp( t, 0.f, 1.f );
}

// The new skin tucks into the ORR1 cranium. Recess the old nasal
// bridge, polychrome nostril inserts, brow and upper lip returns
// within the new vault and preserve the original jaw and teeth.
inline void bed( Mesh& mesh, size_t first, size_t end ) {
	size_t count = 0;
	for ( size_t i = first; i < end; ++i ) {
		auto& v = mesh.vertices[i];
		if ( v.uv.w != 2 )
			continue;
		size_t index = count++;
		// Component offsets from a shared-position survey of the head
		// after per-corner dye and normal deduplication.
		const bool cranium = index < 3026 || ( index >= 4130 && index < 4230 );
		const bool brow = ( index >= 3390 && index < 3476 ) || ( index >= 4394 && index < 4480 );
		const bool lip = ( index >= 5308 && index < 5418 ) || ( index >= 5528 && index < 5638 );
		const bool strap = index >= 15716 && index < 16232;
		if ( v.uv.z > 0 || strap ) {
			const V3 p = v.p.xyz;
			float tone = ground( p.y, .61f * p.z );
			v.c.xyz = blend( v.c.xyz, strap ? clot : bruise, .54f + .24f * tone );
			v.p.w = 39;
			v.n.w = .412f;
			continue;
		}
		if ( !( cranium || brow || lip ) )
			continue;
		const V3 p = skull( v.p.xyz );
		if ( p.x <= 0 || p.z > 17 )
			continue;
		auto inset = [&]( V3 world ) {
			V3 q = skull( world );
			float band = fade( 17, 11, q.z ) * fade( 13.1f, 10.2f, fabsf( q.y ) );
			float recess = .34f + .41f * hill( q.y, 3.7f ) * hill( q.z + 3.74f, 5.77f );
			q.x *= 1 - band * recess;
			return bind( q );
		};
		const V3 a = v.p.xyz;
		const V3 u = inset( a + .025f * X ) - inset( a - .025f * X );
		const V3 j = inset( a + .025f * Y ) - inset( a - .025f * Y );
		const V3 k = inset( a + .025f * Z ) - inset( a - .025f * Z );
		v.n.xyz = simd_normalize( v.n.x * simd_cross( j, k ) + v.n.y * simd_cross( k, u ) +
								  v.n.z * simd_cross( u, j ) );
		v.p.xyz = inset( a );
		v.p.w = 39;
		v.n.w = .456f;
		const float patch = fade( 13, 6, p.z );
		v.c.xyz = blend( v.c.xyz, lip ? clot : hide, .19f + .56f * patch );
	}
	if ( count != 17350 )
		throw std::runtime_error( "Bell Widow cranial layers need a new component survey" );
}

struct Sculpt {
	Mesh& mesh;
	bool local = true;
	float group = 2;
	uint32_t pin( Point v, Finish f ) {
		V3 p = local ? bind( v.p ) : v.p;
		uint32_t k = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( { simd_make_float4( p, f.material ), V4{ 0, 0, 0, f.roughness },
								   simd_make_float4( v.rgb, siteEmission( f.site ) ),
								   V4{ .04f * ( p.y + .46f * p.x ),
									   v.lid != 0 ? v.lid : .04f * ( -p.z + .22f * p.x ), v.weight, group } } );
		return k;
	}
	// Each piece is a closed volume. A through-hole joins the last section
	// to the first, including the inner wall. The skull reflection and
	// handedness of a mirrored sculpt can each reverse the winding.
	void seal( uint32_t base, uint32_t rows, uint32_t sides, bool loop ) {
		const auto firstIndex = mesh.indices.size();
		const V3 pivot = mesh.vertices[base].p.xyz;
		double volume = 0;
		auto face = [&]( uint32_t a, uint32_t b, uint32_t c ) {
			auto& va = mesh.vertices[a];
			auto& vb = mesh.vertices[b];
			auto& vc = mesh.vertices[c];
			const V3 n = simd_cross( vb.p.xyz - va.p.xyz, vc.p.xyz - va.p.xyz );
			volume += simd_dot( va.p.xyz - pivot, n );
			va.n.xyz += n;
			vb.n.xyz += n;
			vc.n.xyz += n;
			mesh.indices.insert( mesh.indices.end(), { a, b, c } );
		};
		for ( uint32_t j = 0; j < rows - !loop; ++j ) {
			uint32_t row = base + j * sides, next = base + ( ( j + 1 ) % rows ) * sides;
			for ( uint32_t i = 0; i < sides; ++i ) {
				uint32_t k = ( i + 1 ) % sides;
				face( row + i, row + k, next + k );
				face( row + i, next + k, next + i );
			}
		}
		if ( !loop ) {
			for ( unsigned end : { 0u, 1u } ) {
				const uint32_t row = base + end * ( rows - 1 ) * sides;
				Vertex centre = mesh.vertices[row];
				V3 p{}, rgb{};
				const float lid = centre.uv.y;
				float w = 0;
				for ( uint32_t i = 0; i < sides; ++i ) {
					const auto& v = mesh.vertices[row + i];
					p += v.p.xyz;
					rgb += v.c.xyz;
					w += v.uv.z;
				}
				centre.p.xyz = p / float( sides );
				centre.c.xyz = rgb / float( sides );
				centre.n.xyz = V3{ 0, 0, 0 };
				centre.uv.z = w / sides;
				centre.uv.xy =
					V2{ .04f * ( centre.p.y + .46f * centre.p.x ), .04f * ( -centre.p.z + .22f * centre.p.x ) };
				if ( lid >= 99 && lid <= 101 )
					centre.uv.y = lid;
				uint32_t k = uint32_t( mesh.vertices.size() );
				mesh.vertices.push_back( centre );
				for ( uint32_t i = 0; i < sides; ++i ) {
					uint32_t a = row + i, b = row + ( i + 1 ) % sides;
					if ( end )
						face( k, a, b );
					else
						face( k, b, a );
				}
			}
		}
		if ( volume < 0 )
			for ( size_t i = firstIndex; i < mesh.indices.size(); i += 3 )
				std::swap( mesh.indices[i], mesh.indices[i + 2] );
		for ( size_t i = base; i < mesh.vertices.size(); ++i ) {
			auto& v = mesh.vertices[i];
			if ( !( simd_length_squared( v.n.xyz ) > 0 ) )
				throw std::runtime_error( "Invalid Bell Widow flesh surface" );
			v.n.xyz = simd_normalize( v.n.xyz ) * ( volume < 0 ? -1.f : 1.f );
		}
	}
	template <class Profile> void solid( Finish f, int samples, int sides, bool loop, Profile profile ) {
		const auto first = uint32_t( mesh.vertices.size() );
		for ( int j = 0; j < samples; ++j ) {
			const float t = float( j ) / ( samples - !loop );
			for ( int i = 0; i < sides; ++i ) {
				float a = 2 * pi * i / sides;
				pin( profile( t, cosf( a ), sinf( a ) ), f );
			}
		}
		seal( first, samples, sides, loop );
	}
	// Tapered, flattened straps. Colour and thickness track the fibres
	// along the pull. The last two arguments attach either end separately.
	void strap( Finish f, V3 colour, Curve path, float width, float depth, float start, float end, int rows,
				int sides, float w0 = 0, float w1 = 0, float lid = 0 ) {
		solid( f, rows, sides, false, [&]( float t, float c, float s ) {
			const float swell = sinf( pi * t );
			const float grain = ground( t * 7.f + path.a.y, 2.9f * c + path.b.z );
			const float r =
				( start + ( end - start ) * t + ( 1 - .5f * ( start + end ) ) * swell ) * ( 1 + .119f * grain );
			const float fibre = cosf( 16.4f * c + .8f * sinf( t * 3.7f ) + grain );

			V3 p = path.at( t ) +
				   r * ( c * width * path.across( t ) + s * depth * ( 1 + .126f * fibre + .21f * grain ) * X );
			return Point{ p, colour * ( .60f + .16f * swell + .14f * s + .116f * fibre + .18f * grain ),
						  w0 + ( w1 - w0 ) * fade( 0, 1, t ), lid };
		} );
	}

	// One continuous skin carries the frontal eminence, brow, zygoma,
	// pyriform opening and maxilla. The brow and cheek ridges turn back
	// into the socket instead of ending on the surface as separate cords.
	static Point relief( float y, float z ) {
		const float coarse = ground( .87f * y, .75f * z );
		const float tooth = ground( 3.23f * y, 2.71f * z );
		const float grit = ground( 6.09f * y + 5.2f, 4.86f * z );
		const float d = fabsf( y ), side = y > 0 ? 1.f : -1.f;
		const float dy = d - ( y > 0 ? 6.16f : 5.66f ), dz = z - ( y > 0 ? 2.03f : 1.79f );
		const float orbital = sqrtf( dy * dy * .051f + dz * dz * .087f );
		const float eye = hill( orbital, 1.f );
		const float bridge = y + .063f * z + .19f * sinf( z * 1.39f );
		float x = 15.13f - .046f * d * d - .00015f * d * d * d * d - .028f * ( z - 4.22f ) * ( z - 4.22f );
		x -= 7.31f * fade( 10.3f, 15.74f, z );
		x += 2.18f * hill( z + 6.88f, 2.41f ) * hill( y - .56f, 5.7f );
		x -= 6.64f * eye;
		x += 1.81f * hill( bridge, 1.88f ) * hill( z + .82f, 4.08f );
		x += 1.69f * hill( bridge - .31f, 3.04f ) * hill( z + 4.2f, 2.18f );
		// Furrowed, with the temporal end high on one side and eaten
		// away on the other. Two furrows divide the central fold.
		const float arch = dz - 3.16f + .072f * dy * dy - .17f * side * dy + .17f * coarse;
		const float ridge = hill( arch, 1.09f ) * hill( dy, 4.81f );
		const float under = hill( arch + .92f, .34f ) * hill( dy, 4.9f );
		const float medial = d - .42f - .061f * z + .24f * coarse;
		const float gather = hill( medial, .21f ) * hill( z - 6.32f, 2.66f );
		x += 1.97f * ridge - .59f * under - .46f * gather;
		x += .78f * hill( d - 1.46f, .68f ) * hill( z - 5.28f, 2.1f );
		float lines = 0;
		for ( int i = 0; i < 4; ++i ) {
			float line =
				z - 7.22f - 1.21f * i + .043f * dy * dy + .26f * cosf( .73f * y + .57f * i ) + .18f * coarse;
			lines += hill( line, .133f + .021f * i ) * hill( dy + .76f, 3.36f + .44f * i );
		}
		x -= .26f * lines;
		const float malar = z + 2.51f - .24f * dy + .22f * side + .28f * coarse;
		const float plane = hill( malar, 1.28f ) * hill( dy - 1.08f, 3.42f );
		const float trough = hill( malar - .96f, .39f ) * hill( dy + .16f, 3.34f );
		x += 2.71f * plane - .63f * trough;
		x -= 1.33f * hill( malar + 1.91f, 1.22f ) * hill( dy - 1.7f, 2.55f );
		const float fold = d + .78f * z + .88f + .24f * coarse;
		const float cleft = hill( fold, .23f ) * hill( z + 5.32f, 2.2f );
		x += .68f * hill( fold + .64f, .67f ) * hill( z + 5.45f, 2.3f ) - .56f * cleft;
		// The opening climbs higher on the veil side. A splinter of the
		// septum survives below, leaving a deep asymmetric nasal vault.
		const float b = z + 3.49f + .12f * y + .11f * coarse;
		float width = 1.89f - .24f * b - .19f * b * b + .21f * coarse + .092f * tooth;
		float notch = width - fabsf( bridge - .13f );
		const float broken = fade( -.17f, .31f, notch );
		float septum = hill( bridge + .11f + .06f * tooth, .185f ) * fade( -3.3f, -5.48f, z );
		const float cavity = broken * ( 1 - septum );
		const float spur = hill( notch + .18f, .21f ) * hill( b, 2.73f );
		x -= 5.41f * cavity;
		x += .47f * spur + .23f * coarse + .073f * tooth + .044f * grit;
		// Thin surviving skin above the half-exposed muscle. The edge of
		// the tear changes level and pigment at the same coordinates.
		const float peel = std::max( hill( y - 7.73f, 3.61f ) * hill( z - 6.22f, 4.33f ),
									 hill( y + 7.52f, 3.92f ) * hill( z + 4.61f, 2.6f ) ) +
						   .162f * coarse + .068f * tooth;
		const float raw = fade( .48f, .62f, peel );
		const float edge = hill( peel - .5f, .062f );
		float fibre = cosf( 13.4f * y + ( z > 0 ? -2.1f : 9.36f ) * z + 2.11f * coarse + .63f * tooth );
		x += .28f * edge + raw * ( .11f * fibre - .59f + .17f * tooth );
		// The wax thins over the folds. Recesses retain clotted pigment.
		const float age = unit( .27f + .24f * coarse + .17f * tooth + .13f * grit );
		V3 rgb = blend( V3{ .54f, .368f, .246f }, V3{ .21f, .124f, .092f }, age );
		rgb = blend( rgb, bruise,
					 unit( .9f * eye + .32f * trough + .61f * under + .44f * gather + .57f * cleft ) );
		rgb = blend( rgb, blend( graft, sinew, .29f + .21f * fibre ), raw );
		rgb = blend( rgb, sore, .47f * edge );
		rgb = blend( rgb, ivory, unit( .48f * spur + .16f * plane + .16f * ridge ) );
		rgb *= std::clamp( .93f + .094f * tooth + .089f * grit - .31f * lines, .37f, 1.12f );
		rgb = blend( rgb, pit, broken * ( .98f - .32f * septum ) );
		return Point{ V3{ x, y, z }, rgb };
	}
	void skullSkin() {
		// Allocate almost all of the sampling to the face. Six steps
		// return to the opposite temple inside the original cranial vault.
		constexpr int rows = 176, across = 216, sides = across + 6;
		const uint32_t base = uint32_t( mesh.vertices.size() );
		for ( int j = 0; j < rows; ++j ) {
			const float t = float( j ) / ( rows - 1 ), z = -7.89f + 23.69f * t;
			const float width = 12.12f - 4.74f * hill( z + 8.36f, 3.17f ) - 2.56f * hill( z - 16, 4.12f );
			for ( int i = 0; i < sides; ++i ) {
				if ( i > across ) {
					const float a = pi * ( i - across ) / 6;
					pin( Point{ V3{ -4.17f * sinf( a ), width * cosf( a ), z }, bruise }, skin );
					continue;
				}
				const float u = float( i ) / across * 2.f - 1.f;
				float y = u * width;
				float lip = fade( -5.41f, -7.89f, z );
				Point p = relief( y, z + lip * ( .18f * ground( y, z ) + .18f * sinf( .86f * y ) ) );
				p.p.x -= 3.17f * fade( .89f, 1.f, fabsf( u ) ) + .54f * lip;
				p.rgb = blend( p.rgb, graft, .69f * lip );
				pin( p, skin );
			}
		}
		seal( base, rows, sides, false );
	}

	// The bell side has a collapsed orbit. Opposite it a cold cataract
	// reflects the window. Shape the lid around its own eccentric opening.
	void orbit( float side ) {
		const bool blind = side > 0;
		const float centre = blind ? 6.16f : 5.66f, height = blind ? 2.03f : 1.79f;
		auto edge = [&]( float a ) {
			float c = cosf( a ), s = sinf( a );
			const float tilt = ( blind ? .39f : .16f ) * c;
			const float aperture = s > 0 ? ( blind ? .52f : 1.02f ) : ( blind ? .66f : .65f );
			return V3{ 11.89f - 1.04f * c + .27f * c * c + .07f * sinf( a * 5.f + side ),
					   side * ( centre + 2.66f * c ), height + tilt + s * aperture * ( 1 - .24f * c ) };
		};
		solid( film, 32, 48, false, [&]( float t, float c, float s ) {
			const float a = .038f + ( pi - .076f ) * t;
			const float y = 2.94f * sinf( a ) * c, z = 1.85f * sinf( a ) * s;
			const float dy = y + ( blind ? .71f : .36f ), dz = z + ( blind ? .03f : .18f );
			const float r = sqrtf( dy * dy + dz * dz ), theta = atan2f( dz, dy );
			const float halo = hill( r - .71f, .17f );
			const float rays = .057f * cosf( 27 * theta + 1.6f * sinf( 8 * theta ) + 2.7f * r );
			V3 iris = blind ? V3{ .112f, .043f, .018f } : V3{ .393f, .513f, .483f };
			iris = blend( iris, ivory, .19f * halo + rays * halo );
			const float pupil = fade( .19f, .33f, r );
			iris = blend( blind ? pit : V3{ .055f, .121f, .10f }, iris, pupil );
			V3 sclera = blend( blind ? pit : chalk, clot, .82f * fade( .95f, 2.33f, r ) );
			V3 colour = blend( iris, sclera, fade( .76f, 1.02f, r ) );
			colour *= 1.f - .57f * hill( r - .88f, .066f );
			const float x =
				10.24f + 1.68f * cosf( a ) - .335f * y + .17f * hill( r, .91f ) * std::max( 0.f, cosf( a ) );
			return Point{ V3{ x, side * ( centre + y ), height + z }, colour };
		} );
		auto lid = [&]( float a ) {
			float h = sinf( a );
			return ( h > 0 ? 1.f : .58f ) * h;
		};
		// Open weights in UV.y. Both canthi are fixed. The tarsal margin
		// carries the wet rim and each lash root through the opening.
		solid( skin, 84, 36, true, [&]( float t, float c, float s ) {
			float a = t * 2 * pi, b = cosf( a ), h = sinf( a ), r = .5f * ( 1 - c );
			V3 inner = edge( a );
			float y = inner.y + r * ( side * ( 6.f + 4.21f * b ) - inner.y );
			float z = inner.z + r * ( height + .46f * b + h * ( h > 0 ? 3.3f : 3.08f ) - inner.z );
			Point bed = relief( y, z );
			float crease = hill( r - ( h > 0 ? .43f : .53f ) - .055f * b, .082f );
			float margin = hill( r - .08f, .095f );
			float scar = ground( 1.48f * y, 1.84f * z );
			float folds = .14f * cosf( 23 * r + 1.2f * b + .81f * scar ) * fabsf( h );
			float x = inner.x + ( bed.p.x - .61f - inner.x ) * fade( .11f, 1, r );
			x += s *
				 ( .83f + .19f * margin + .18f * hill( r - .67f, .21f ) - .36f * crease + folds + .15f * scar );
			V3 skinColour = blend( bruise, bed.rgb, fade( .1f, .82f, r ) );
			skinColour = blend( skinColour, graft, .51f * margin + .09f );
			return Point{ V3{ x, y, z }, skinColour * ( .72f + .27f * s - .32f * crease + .13f * scar ), 0,
						  100.f + lid( a ) * fade( .82f, .13f, r ) };
		} );
		solid( film, 84, 8, true, [&]( float t, float c, float s ) {
			const float a = t * 2 * pi, b = cosf( a ), h = sinf( a );
			V3 p = edge( a ) + V3{ .13f + .079f * s, side * .09f * b * c, .069f * h * c };
			const float canthus = hill( b + 1, .13f );
			return Point{ p, blend( h < 0 ? gum : clot, sore, canthus ), 0, 100.f + lid( a ) };
		} );
		for ( int i = 0; i < 16; ++i ) {
			const float a = .31f + .134f * i + .056f * sinf( i * 2.8f );
			V3 p = edge( a ) + V3{ .12f, 0, .086f };
			const float l = .73f + .30f * cosf( i * 2.45f + side );
			strap( Finish{ 39, .37f, TissueSite::Protected }, pit,
				   Curve{ p, p + V3{ .37f, 0, -.17f }, p + l * V3{ .71f, .29f * side, .04f },
						  p + l * V3{ .79f, .65f * side, .43f } },
				   .066f, .052f, .88f, .13f, 6, 5, 0, 0, 100.f + lid( a ) );
		}
	}
	// A branching capillary bed lies in the surface. A ridge follows
	// the cheek or forehead through changes of depth at the wound edge.
	void vessel( Curve trace, float radius, int steps, V3 colour ) {
		solid( Finish{ lining.material, lining.roughness, TissueSite::Vessel }, steps, 6, false,
			   [&]( float t, float c, float s ) {
				   float r = radius * ( 1 - .81f * t ) * ( .96f + .13f * sinf( 19 * t ) );
				   V3 point = trace.at( t ) + trace.across( t ) * r * c;
				   Point p = relief( point.y, point.z );
				   p.p.x += r * ( .75f * s - .08f );
				   p.rgb = blend( colour, p.rgb, .12f + .38f * t );
				   return p;
			   } );
	}
	void veins( float side ) {
		auto p = [&]( float y, float z ) { return V3{ 0, side * y, z }; };
		Curve rootLine{ p( 9.16f, 2.07f ), p( 11.21f, 6.01f ), p( 7.17f, 6.67f ), p( 5.33f, 11.52f ) };
		Curve malar{ p( 9.19f, -.65f ), p( 9.31f, -2.9f ), p( 6.18f, -2.36f ), p( 5.31f, -5.78f ) };
		for ( auto line : { rootLine, malar } ) {
			bool top = line.a.z > 0;
			vessel( line, top ? .112f : .134f, 64, top ? bruise : sore );
			for ( int i = 0; i < 4; ++i ) {
				float t = .09f + .184f * i;
				V3 a = line.at( t ), b = line.at( t + .19f );
				float k = i % 2 ? 1.f : -1.f;
				Curve branch{ a, blend( a, b, .68f ) + p( .29f * k, .03f ), b + p( 1.28f * k, .26f ),
							  b + p( 1.49f * k, top ? 1.48f : -.91f ) };
				vessel( branch, .073f, 29, i % 2 ? clot : sore );
				V3 c = branch.at( .52f );
				vessel( Curve{ c, c + p( .31f * k, .18f ), c + p( .44f * k, .53f ), c + p( .98f * k, .17f ) },
						.044f, 17, bruise );
			}
		}
	}

	// Each station follows one original root. Two rear stations run into
	// the cheek. The empty lower socket on the veil side stays open.
	struct Tooth {
		V3 gumCentre;
		float reach, width, cusp, lean;
	};
	void teeth( bool lower ) {
		static constexpr Tooth upperArch[] = { { V3{ 8.44f, -5.59f, -8.92f }, 0, 0, 0, 0 },
											   { V3{ 10.51f, -4.19f, -8.42f }, 2.36f, .88f, .51f, -.09f },
											   { V3{ 11.94f, -2.91f, -8.34f }, 2.95f, .80f, 1.21f, .05f },
											   { V3{ 13.03f, -1.57f, -8.17f }, 2.27f, .73f, .26f, .14f },
											   { V3{ 13.42f, -.16f, -8.21f }, 2.79f, .70f, .17f, .16f },
											   { V3{ 13.53f, 1.34f, -8.16f }, 3.09f, .77f, .21f, .07f },
											   { V3{ 13.06f, 2.77f, -8.35f }, 3.33f, .68f, .33f, .20f },
											   { V3{ 11.94f, 4.15f, -8.67f }, 3.72f, .85f, 1.49f, -.12f },
											   { V3{ 10.41f, 5.45f, -8.83f }, 2.11f, .93f, .49f, .12f },
											   { V3{ 8.74f, 6.75f, -9.38f }, 0, 0, 0, 0 } };
		static constexpr Tooth lowerArch[] = { { V3{ 7.38f, -5.96f, -16.88f }, 0, 0, 0, 0 },
											   { V3{ 9.46f, -4.08f, -17.78f }, 2.02f, .83f, .35f, -.14f },
											   { V3{ 11.08f, -2.93f, -17.99f }, 2.85f, .79f, 1.04f, -.12f },
											   { V3{ 12.21f, -1.46f, -18.06f }, 2.43f, .72f, .21f, .02f },
											   { V3{ 12.75f, -.07f, -18.12f }, 2.21f, .61f, .18f, .09f },
											   { V3{ 12.63f, 1.44f, -18.06f }, 2.93f, .72f, .19f, -.1f },
											   { V3{ 12.11f, 2.73f, -18.39f }, 0, 0, 0, 0 },
											   { V3{ 11.28f, 3.93f, -17.87f }, 3.34f, .75f, 1.38f, -.04f },
											   { V3{ 9.69f, 5.21f, -17.61f }, 2.4f, .83f, .49f, .24f },
											   { V3{ 7.62f, 6.25f, -16.49f }, 0, 0, 0, 0 } };
		const Tooth* row = lower ? lowerArch : upperArch;
		const float direction = lower ? 1.f : -1.f, weight = lower ? 1.f : 0.f;
		auto centre = [&]( float u ) {
			int i = std::clamp( int( u ), 0, 8 );
			float t = u - i, r = 1.f - t;
			V3 a = row[i].gumCentre, b = row[i + 1].gumCentre;
			V3 da = .5f * ( b - row[std::max( i - 1, 0 )].gumCentre );
			V3 db = .5f * ( row[std::min( i + 2, 9 )].gumCentre - a );
			return blend( a, b, fade( 0, 1, t ) ) + r * t * ( r * da - t * db );
		};
		auto normal = [&]( float u ) {
			return simd_normalize( simd_cross( centre( u + .015f ) - centre( u - .015f ), Z ) );
		};
		solid( lining, 145, 20, false, [&]( float t, float c, float s ) {
			const float u = 9 * t, scallop = cosf( 2 * pi * u ), sulcus = hill( s - .52f, .162f );
			const float socket = lower ? hill( u - 6, .39f ) : 0;
			float w = 1.06f + .144f * scallop - .34f * socket - .11f * sulcus;
			float h = 1.14f - .255f * scallop - .55f * socket;
			V3 p = centre( u ) + normal( u ) * c * w + direction * h * s * Z;
			V3 colour = blend( sore, sinew, .33f + .27f * s + .19f * c );
			return Point{ p, colour * ( .83f + .09f * scallop - .28f * sulcus - .41f * socket ), weight };
		} );
		for ( int i = 1; i <= 8; ++i ) {
			const Tooth& site = row[i];
			V3 out = normal( float( i ) ), across = simd_cross( Z, out );
			if ( !site.reach ) {
				solid( lining, 16, 12, false, [&]( float t, float c, float s ) {
					float a = .058f + ( pi - .116f ) * t;
					return Point{ site.gumCentre + .67f * out + .61f * Z +
									  .52f * sinf( a ) * ( c * out + s * across ) + .33f * cosf( a ) * Z,
								  clot, weight };
				} );
				continue;
			}
			// A rounded rectangular labial section becomes thinner towards
			// the cutting edge. The cusps, chips and stains vary per crown.
			solid( enamel, 19, 20, false, [&]( float t, float c, float s ) {
				float x = c * ( 1.31f - .31f * c * c ), y = s * ( 1.27f - .27f * s * s );
				float bevel = fade( .83f, 1, t );
				float arc = .91f + .13f * sinf( t * pi ) - .16f * bevel;
				float height = t * site.reach - t * t * t * site.cusp * y * y;
				float chip = hill( y - .57f * cosf( 9.7f * i ), .24f );
				height -= bevel * ( .19f * chip + .13f * y * sinf( 3.9f * i ) + .097f * x * x );
				float groove = hill( y - .37f, .12f ) + hill( y + .39f, .12f );
				float w = ( .86f - .41f * t - .052f * groove ) * arc;
				V3 p = site.gumCentre + across * ( site.width * y * arc + site.lean * t ) +
					   out * ( w * x + .19f * sinf( t * pi ) + .094f * t ) + direction * Z * height;
				const float stain = fade( .18f, .64f, t + .047f * y );
				V3 colour = blend( root, ivory, stain );
				float value =
					.82f + .075f * sinf( 5.31f * i ) + .075f * x - .061f * groove - .098f * bevel * chip;
				return Point{ p, colour * value, weight };
			} );
		}
	}
	void mouth() {
		teeth( false );
		teeth( true );
		// Dorsal groove and lateral halves of the tongue trail into the
		// dark arch behind the teeth. The root moves less than the tip.
		solid( lining, 39, 36, false, [&]( float t, float c, float s ) {
			float a = .07f + t * ( pi - .14f ), y = 3.95f * sinf( a ) * c;
			float groove = .39f * hill( y, .26f );
			float grain = ground( 8.4f * y, t * 38.f );
			float z = -15.6f + ( 1.58f - groove + .19f * grain ) * sinf( a ) * s + .61f * t - .12f * y;
			V3 p{ 8.41f - 3.13f * cosf( a ), y + .31f * sinf( a ), z };
			return Point{ p,
						  blend( clot, gum, fade( .26f, .94f, t ) ) *
							  ( .77f + .11f * s - .46f * groove + .24f * grain ),
						  .15f + .79f * t };
		} );
		for ( int i = 0; i < 2; ++i ) {
			float side = i ? 1.f : -1.f;
			strap( lining, sore,
				   Curve{ V3{ 8.5f, .15f * side, -8.4f }, V3{ 9.8f, 3.61f * side, -9.36f },
						  V3{ 9.6f, 4.52f * side, -11.77f }, V3{ 8.4f, 4.1f * side, -16.78f } },
				   .95f, 1.09f, .59f, .47f, 26, 12, 0, .76f );
		}
		strap( lining, graft,
			   Curve{ V3{ 8.93f, .04f, -8.91f }, V3{ 9.1f, -.4f, -10.94f }, V3{ 9.76f, .38f, -11.21f },
					  V3{ 9.77f, .31f, -12.47f } },
			   .62f, .58f, .47f, .22f, 19, 12 );
	}

	// A single lower return crosses the jaw symphysis. The muscles and
	// the edge of the rolled-out lip share its uninterrupted section.
	void chin() {
		solid( skin, 122, 30, false, [&]( float t, float c, float s ) {
			float u = t * 2.f - 1.f, y = 7.31f * u;
			const float grain = ground( y * 2.33f, s * 4.41f );
			const float flake = ground( y * 4.83f, s * 6.23f );
			float lip = s - .63f - .067f * grain + .023f * y;
			const float tear = hill( y - .83f + .41f * s + .14f * grain, .26f );
			float scar = hill( lip + .22f, .16f ) * fade( .18f, .69f, c );
			float pad = hill( fabsf( y + .26f ) - 1.43f, 1.41f ) * hill( s + .23f, .68f );
			const float edge = hill( lip, .22f );
			float neck = 1 - .47f * u * u;
			float x = 13.17f - .122f * y * y + .16f * sinf( 1.38f * y );
			float z = -19.04f + .075f * y * y + .18f * cosf( .66f * y ) + .07f * y;
			V3 normal = simd_normalize( V3{ 1, .244f * y, 0 } );
			float r =
				1.63f + .31f * pad + .38f * edge - .28f * scar + .18f * grain + .078f * flake - .44f * tear;
			V3 p = V3{ x, y, z } + neck * ( c * r * normal + s * ( 1.68f + .16f * grain ) * Z );
			const float raw = fade( -.47f, .64f, grain + .28f * flake + .18f * y );
			V3 colour = blend( blend( wax, hide, .44f ), graft, raw );
			colour = blend( colour, gum, fade( .39f, .82f, s ) );
			colour = blend( colour, clot, unit( .72f * scar + .79f * tear ) );
			return Point{ p, colour * ( .76f + .18f * c + .16f * grain + .12f * flake ), 1 };
		} );
	}

	// Shape both faces and the undercut edge of a tear. The hole
	// contracts unevenly. Branches terminate inside the neighbouring
	// folds, leaving the long central opening clear.
	void membrane( Curve axis, float width, float depth, float gap, float phase, int rows, int sides, float w0,
				   float w1 ) {
		solid( tendon, rows, sides, true, [&]( float t, float c, float s ) {
			const float a = 2 * pi * t, b = cosf( a ), h = sinf( a );
			float radial = .5f * ( 1 + c );
			float ripple = ground( phase + 3.71f * h, 4.18f * b );
			float u = .5f + b * ( .3f + .2f * radial ) + .052f * h * sinf( phase ) + .024f * h * ripple;
			float gather = ground( 1.62f * c + phase, 4.9f * u );
			float flake = ground( 4.32f * c + phase, 15.1f * u );
			float lip = hill( c + .68f + .16f * gather, .19f );
			float crease = hill( c + .28f + .13f * flake, .13f );
			float fibres = cosf( 24.f * c + 2.3f * sinf( 5 * u + phase ) + 1.48f * gather );
			float pull = 1 + .19f * sinf( 3 * a + phase ) + .13f * cosf( 7 * a ) + .22f * ripple;
			float span = gap * pull + radial * ( width - gap ) * ( .96f + .14f * gather + .09f * flake );
			float relief =
				depth * ( .7f + .13f * fibres + .18f * lip - .28f * crease + .21f * gather + .13f * flake );
			float twist = depth * h * ( .26f * sinf( 6 * u + phase ) + .49f * ripple );
			V3 p = axis.at( u ) + h * span * axis.across( u ) + ( s * relief + twist ) * X;
			float anchor = fade( .37f, .94f, fabsf( b ) );
			float wet = fade( -.29f, .61f, flake - .43f * gather + .29f * h );
			V3 colour = blend( graft, hide, .12f + .28f * radial + .41f * anchor );
			colour = blend( colour, sideDye( phase ), .42f * wet );
			colour = blend( colour, wax, unit( .21f * lip + .25f * anchor + .15f * gather + .12f * fibres ) );
			colour = blend( colour, clot, unit( .33f * crease + .22f * ( 1 - radial ) + .17f * flake ) );
			return Point{ p, colour * ( .71f + .14f * s + .15f * fibres + .15f * flake ),
						  w0 + ( w1 - w0 ) * fade( .025f, .971f, u ) };
		} );
	}
	static V3 sideDye( float phase ) { return phase < 0 ? bruise : sore; }
	// Thin folded slips under tension, broad and frayed at one end.
	// Their irregular section shifts side to side and flattens at
	// the outer edge. Light catches successive lengths of the ridges.
	void slip( Curve path, float width, float depth, float w0, float w1, float phase, V3 dye ) {
		solid( skin, 37, 20, false, [&]( float t, float c, float s ) {
			float coarse = ground( phase + 2.34f * c, 6.67f * t );
			float vein = c + .34f * sinf( t * 4.81f + phase ) - .16f * coarse;
			float branch = vein + .78f * fade( .44f, .81f, t );
			float vessel = std::max( hill( vein, .105f ), hill( branch, .11f ) );
			float fibre = cosf( 20.4f * c + 1.83f * coarse + .84f * sinf( 5.4f * t ) );
			float notch = hill( t - .33f - .14f * cosf( phase ), .058f ) * fade( .11f, .87f, c );
			float flare = hill( t - .19f, .19f ) + .61f * hill( t - .88f, .11f );
			float widthScale = .53f + .52f * flare + .27f * coarse - .42f * notch;
			float x = depth * ( s * ( .64f + .18f * fibre + .22f * coarse + .13f * vessel ) +
								c * ( .57f * coarse + .31f * fibre ) );
			V3 p = path.at( t ) + c * width * std::max( .12f, widthScale ) * path.across( t ) + x * X;
			V3 rgb = blend( dye, bruise, unit( .39f - .31f * coarse + .22f * notch ) );
			rgb = blend( rgb, clot, .74f * vessel );
			return Point{ p, rgb * ( .72f + .18f * s + .14f * fibre + .16f * coarse ),
						  w0 + ( w1 - w0 ) * fade( .05f, .95f, t ) };
		} );
	}
	void cheek( float side ) {
		const float hitch = side > 0 ? 1.04f : -.42f;
		Curve masseter{ V3{ 7.42f, 10.41f * side, -1.81f }, V3{ 7.02f, 12.43f * side, -7.89f },
						V3{ 7.66f, 9.64f * side, -11.82f }, V3{ 7.64f, 6.31f * side, -16.82f + hitch } };
		membrane( masseter, 2.41f, .94f, .66f, .91f + side, 66, 32, 0, 1 );
		Curve cheekWall{ V3{ 10.72f, 7.26f * side, -3.1f }, V3{ 10.91f, 8.84f * side, -7.49f },
						 V3{ 9.35f, 7.36f * side, -12.33f },
						 V3{ 9.93f, 5.16f * side, -17.79f + .61f * hitch } };
		membrane( cheekWall, 2.23f, 1.04f, side > 0 ? .77f : 1.08f, 2.87f * side, 72, 34, 0, 1 );
		slip( Curve{ V3{ 11.8f, 7.41f * side, -1.94f }, V3{ 11.25f, 6.68f * side, -6.64f },
					 V3{ 11.32f, 5.87f * side, -8.13f }, V3{ 10.61f, 5.54f * side, -10.41f } },
			  1.62f, .88f, 0, .24f, 2.71f * side, sinew );
		slip( Curve{ V3{ 7.36f, 10.31f * side, -2.69f }, V3{ 9.33f, 12.44f * side, -5.16f },
					 V3{ 9.65f, 9.24f * side, -10.93f }, V3{ 7.61f, 6.38f * side, -16.61f } },
			  1.58f, .97f, 0, 1, 3.77f * side, hide );
		slip( Curve{ V3{ 10.79f, 6.09f * side, -5.72f }, V3{ 11.76f, 6.33f * side, -9.63f },
					 V3{ 10.82f, 5.07f * side, -14.05f }, V3{ 10.97f, 4.18f * side, -17.52f } },
			  .99f, .72f, 0, 1, 1.91f * side, graft );
		for ( int j = 0; j < 4; ++j ) {
			float k = float( j ) / 3;
			strap( j == 0 ? lining : tendon, j == 0 ? clot : ( j == 1 ? graft : sinew ),
				   Curve{ V3{ 10.81f - k * 3.82f, ( 7.38f + 3.63f * k ) * side, -2.91f },
						  V3{ 12.16f - 3.57f * k, ( 8.47f + 3.43f * k ) * side, -6.65f },
						  V3{ 8.94f - 1.47f * k, ( 6.04f + 4.14f * k ) * side, -14.39f },
						  V3{ 10.78f - 3.12f * k, ( 4.32f + 2.42f * k ) * side, -17.87f + hitch } },
				   .13f + .071f * k, .18f, .89f, .16f, 29, 8, 0, 1 );
		}
		for ( int i = 0; i < 2; ++i ) {
			float d = i * .54f;
			strap( film, i ? graft : sinew,
				   Curve{ V3{ 10.33f + d, ( 5.28f - d ) * side, -9.23f },
						  V3{ 9.65f + d, ( 4.84f - d ) * side, -11.61f },
						  V3{ 9.24f + d, ( 4.91f - d ) * side, -15.12f },
						  V3{ 9.52f + d, ( 4.46f - d ) * side, -17.55f } },
				   .061f, .072f, 2.01f, 1.76f, 17, 6, 0, 1 );
		}
	}

	void throat() {
		local = false;
		// The cartilage is exposed along only one part of each turn.
		// Tendon folds obscure the rest and merge into the clapper seat.
		solid( tendon, 78, 52, false, [&]( float t, float c, float s ) {
			float z = 142.47f + 17.34f * t;
			float grain = ground( 3.84f * s, 9.71f * t );
			float flank = hill( s + .19f, .62f ) * fade( .12f, .78f, c );
			float breakUp = fade( -.45f, .33f, grain + .48f * sinf( 7 * t + 3 * s ) );
			float n = 5.86f * t + .153f * s + .037f * grain + .11f * cosf( 8.1f * t );
			float cartilage = hill( cosf( 2 * pi * n ) - 1, .58f ) * flank;
			float channel = hill( s - .23f + .16f * cosf( 8 * t ), .18f ) * flank;
			float r =
				2.91f + .51f * t + .41f * grain + .61f * cartilage - .18f * channel + .34f * sinf( 9.14f * t );
			V3 p{ 25.74f + .89f * t + r * c, .25f - 1.48f * t + r * s, z + .56f * c + .31f * s };
			V3 colour = blend( clot, graft, .79f * breakUp );
			colour = blend( colour, sinew, .37f * channel );
			colour = blend( colour, chalk, cartilage * ( .44f + .37f * breakUp ) );
			return Point{ p, colour * ( .83f + .16f * grain ) };
		} );
		for ( float side : { -1.f, 1.f } ) {
			const V3 jaw = bind( V3{ 11.95f, -side * 2.39f, -19.88f } );
			const V3 angle = bind( V3{ 7.71f, -side * 6.73f, -15.85f } );
			const V3 rootEar = bind( V3{ 5.06f, -side * 10.71f, -3.13f } );
			const V3 seat{ 25.68f, .68f + 3.44f * side, 141.79f };
			slip( Curve{ jaw, V3{ 29.39f, -1.34f + 3.36f * side, 155.34f },
						 V3{ 28.1f, -.68f + 4.32f * side, 147.36f }, seat },
				  1.66f, 1.21f, 1, 0, 1.73f * side, sinew );
			slip( Curve{ jaw, V3{ 30.36f, -1.34f + 2.36f * side, 155.66f },
						 V3{ 28.1f, -.84f + 2.49f * side, 148.94f }, seat },
				  .91f, .58f, 1, 0, 3.74f * side, graft );
			membrane( Curve{ angle, V3{ 26.17f, -2.31f + 9.41f * side, 156.41f },
							 V3{ 24.1f, -.43f + 7.53f * side, 147.59f }, seat },
					  3.26f, 1.47f, 1.37f, 1.34f * side, 72, 32, 1, 0 );
			membrane( Curve{ rootEar, V3{ 21.24f, -2.01f + 10.21f * side, 163.15f },
							 V3{ 20.06f, -1.03f + 15.41f * side, 152.11f },
							 V3{ 18.86f, .53f + 17.48f * side, 141.52f } },
					  3.99f, 1.83f, side > 0 ? 1.64f : 1.04f, 1.24f + side, 66, 32, 0, 0 );
			slip( Curve{ rootEar, V3{ 22.31f, -1.42f + side * 13.81f, 157.87f },
						 V3{ 21.61f, side * 15.31f, 148.22f }, V3{ 19.81f, side * 20.18f, 141.22f } },
				  1.51f, 1.31f, 0, 0, 4.61f * side, hide );
			slip( Curve{ angle, V3{ 25.79f, -1.7f + side * 12.71f, 156.78f },
						 V3{ 22.53f, -.54f + side * 11.18f, 150.43f }, V3{ 18.16f, side * 12.69f, 142.25f } },
				  1.88f, 1.03f, 1, 0, .94f * side, sinew );
			// Branching fibres behind the outer slips end at different
			// heights between the clapper and the last open fold.
			for ( int i = 0; i < 6; ++i ) {
				float u = .2f * i;
				V3 tip = i == 0 ? seat
								: V3{ 18.69f + .89f * i, side * ( 9.73f + 2.72f * i ),
									  140.32f + 2.9f * sinf( i * 4.31f + side ) };
				strap( i % 2 ? tendon : lining,
					   i == 0  ? hide
					   : i % 2 ? sinew
							   : sore,
					   Curve{ rootEar, V3{ 23.15f, -.54f + side * ( 9.21f + 4.81f * u ), 159.11f },
							  V3{ 23.36f - 3 * u, -.41f + side * ( 6.71f + 11.67f * u ), 147.6f }, tip },
					   .24f - .08f * u, .26f, .76f, i == 0 ? .58f : .092f, 29, 7 );
			}
		}
	}
	void ribWall() {
		group = 1;
		// Four intercostal spaces per side. The open centre leaves the
		// lacing visible. The changing lateral reach follows the five
		// exported stays, including the offset of the central placket.
		for ( float side : { -1.f, 1.f } ) {
			for ( int i = 0; i < 5; ++i ) {
				float z = 115.f + 6.32f * i, centre = -2.8f * sinf( .043f * z );
				auto station = [&]( float x, float width, float height ) {
					return V3{ x, centre + side * width, z + height };
				};
				Curve stay{ station( 19.39f, 3.13f, 1.08f ), station( 20.11f, 8.81f + .36f * i, -1.28f ),
							station( 15.94f, 13.67f + 1.27f * i, -1.97f ),
							station( 4.82f, 16.29f + 1.41f * i, 3.04f ) };
				strap( tendon, i % 2 ? chalk : wax, stay, .92f + .113f * i, 1.19f, .44f, .31f, 29, 12, .08f,
					   .36f );
				strap( lining, graft,
					   Curve{ stay.a, stay.b + V3{ .5f, 0, -1.18f }, stay.c + V3{ .71f, 0, -1.52f }, stay.d },
					   .37f, .62f, .4f, .22f, 24, 8, .08f, .36f );
				if ( i == 4 )
					continue;
				const float gap = .74f + .61f * ( .5f + .5f * sinf( 4.62f * i + side ) );
				membrane( Curve{ station( 18.86f, 5.77f + .65f * i, 3.28f ),
								 station( 20.13f, 9.61f + .65f * i, 3.03f ),
								 station( 16.92f, 13.52f + i, 1.61f ), station( 8.12f, 15.33f + i, 5.05f ) },
						  3.46f, 1.09f, gap, 3.71f * i + side, 44, 16, .18f, .82f );
				// Opposing fibre directions separate from the strut over
				// the opening, then merge back into the neighbouring rib.
				for ( int j = 0; j < 2; ++j ) {
					float k = 6.93f + 3.51f * j + .71f * i;
					strap( tendon, j == 0 ? graft : sinew,
						   Curve{ station( 19.44f - 2 * j, k, .18f ),
								  station( 20.24f - 2 * j, k + .66f, 1.19f ),
								  station( 20.71f - 2.16f * j, k + 2.14f, 4.17f ),
								  station( 18.21f - 2 * j, k + 3.13f, 5.91f ) },
						   .46f, .64f, .91f, .71f, 17, 8, .16f, .64f );
				}
			}
		}
	}
};
} // namespace widowFlesh

inline void fleshWidow( Mesh& mesh, size_t first, size_t end ) {
	widowFlesh::mandible( mesh, first, end );
	widowFlesh::bed( mesh, first, end );
	widowFlesh::Sculpt sculpt{ mesh };
	sculpt.skullSkin();
	for ( float side : { -1.f, 1.f } ) {
		sculpt.orbit( side );
		sculpt.veins( side );
		sculpt.cheek( side );
	}
	sculpt.mouth();
	sculpt.chin();
	sculpt.throat();
	sculpt.ribWall();
}
} // namespace orra
