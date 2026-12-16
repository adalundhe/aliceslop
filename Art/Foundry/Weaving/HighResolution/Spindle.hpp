#pragma once
// Physical centimetres and unlit linear sRGB. No Maya, threads or file-system
// work in sample(). Keep one immutable Cloth alive per plate during printing.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::spindle {
struct Sample {
	float r{}, g{}, b{}, height{}, roughness{}, opacity{}, dx{}, dy{};
	// Expose physical strand coordinates for use marks, without adding
	// channels to the stored PNT2 plate.
	float across = 0, warp = .5f, widthCm = 0, helix = 0;
};
class Cloth {
	static constexpr unsigned bins = 64;
	static constexpr float tau = 6.28318530718f;
	enum Finish : unsigned {
		Open = 1,
		Eye = 2,
		Pile = 4,
		Batt = 8,
		Sealed = 16,
		Gilt = 32,
		Wale = 64,
		Crepe = 128
	};
	struct Point {
		float x, y, z, vx, vy, vz, w, h;
	};
	struct Node {
		float x, y, z, dx, dy, w, h, arc;
	};
	struct Thread {
		uint32_t dye, seed;
		int plies, turns, fibres;
		float fuzz, scatter, phase, filament, lentil, length;
		bool ring = false;
	};
	struct Ribbon {
		Node a, b;
		uint32_t id;
		bool loose;
	};
	struct Ref {
		unsigned line;
		float sx, sy;
	};
	struct Hit {
		float z = -1.e12f, distance = 0, radius = 0, half = 0, round = 0, arc = 0, dx = 1, dy = 0, opacity = 0;
		unsigned id = 0;
		bool loose = false;
	};
	std::vector<Thread> yarns;
	std::vector<Ribbon> mesh;
	std::vector<std::vector<Ref>> grid;
	size_t references = 0;
	unsigned ends = 0, picks = 0;
	unsigned flags = 0, mark = 0, seed = 0;
	float w = 0, h = 0, depth = 0, nap = 0, low = 1.e8f, high = -1.e8f;
	float dye[2][3]{}, gloss[3]{};
	static float sat( float x ) { return std::clamp( x, 0.f, 1.f ); }
	static float mix( float x, float y, float a ) { return x + ( y - x ) * a; }
	static float smooth( float x ) {
		x = sat( x );
		return x * x * ( 3 - 2 * x );
	}
	static float sq( float x ) { return x * x; }
	static float turn( float t ) { return t - std::floor( t ); }
	static float wave( float a ) { return std::sin( tau * a ); }
	static unsigned hash( unsigned k ) {
		k ^= k >> 16;
		k *= 0x7feb352du;
		k ^= k >> 15;
		k *= 0x846ca68bu;
		return k ^ ( k >> 16 );
	}
	static float unit( unsigned v ) { return float( hash( v ) >> 8 ) * ( 1.f / 16777216.f ); }
	static int wrap( int i, int n ) { return ( i % n + n ) % n; }
	// Continuous along an actual ply or across a repeating print block.
	static float field( float u, float v, int nx, int ny, unsigned salt ) {
		float x = u * nx, y = v * ny;
		int i = int( std::floor( x ) ), j = int( std::floor( y ) );
		auto f = [=]( int a, int b ) {
			return unit( salt + unsigned( wrap( i + a, nx ) ) * 1973u + unsigned( wrap( j + b, ny ) ) * 6011u );
		};
		float a = smooth( x - i ), b = smooth( y - j );
		return mix( mix( f( 0, 0 ), f( 1, 0 ), a ), mix( f( 0, 1 ), f( 1, 1 ), a ), b );
	}
	static float norm( float x, float y ) { return std::sqrt( x * x + y * y ); }
	static float arc( const Node& a, const Node& b ) {
		return std::sqrt( sq( a.x - b.x ) + sq( a.y - b.y ) + sq( a.z - b.z ) );
	}
	static Node evaluated( const Point& a, const Point& b, float t ) {
		auto at = [=]( float p, float q, float dp, float dq ) {
			return p + t * ( dp + t * ( 3 * ( q - p ) - 2 * dp - dq + t * ( dp + dq - 2 * ( q - p ) ) ) );
		};
		auto tangent = [=]( float p, float q, float dp, float dq ) {
			return dp + t * ( 2 * ( 3 * ( q - p ) - 2 * dp - dq ) + 3 * t * ( dp + dq - 2 * ( q - p ) ) );
		};
		float x = tangent( a.x, b.x, a.vx, b.vx ), y = tangent( a.y, b.y, a.vy, b.vy );
		const float inv = 1.f / std::max( 1.e-10f, norm( x, y ) );
		return { at( a.x, b.x, a.vx, b.vx ),
				 at( a.y, b.y, a.vy, b.vy ),
				 at( a.z, b.z, a.vz, b.vz ),
				 x * inv,
				 y * inv,
				 mix( a.w, b.w, smooth( t ) ),
				 mix( a.h, b.h, smooth( t ) ),
				 0 };
	}
	// Midpoint chord error plus endpoint angle. Test an inflected cubic at
	// least once on both halves. Subdivision is bounded and independent of LOD.
	void split( std::vector<Node>& p, const Point& a, const Point& b, float s, float t, const Node& left,
				const Node& right, int level ) const {
		float c = .5f * ( s + t );
		Node mid = evaluated( a, b, c );
		float tol = std::min( std::min( w, h ) / 8192.f, .013f * mid.w );
		bool curved = sq( mid.x - .5f * ( left.x + right.x ) ) + sq( mid.y - .5f * ( left.y + right.y ) ) +
						  sq( mid.z - .5f * ( left.z + right.z ) ) >
					  sq( tol );
		if ( level < 5 && ( level == 0 || curved || left.dx * right.dx + left.dy * right.dy < .994f ) ) {
			split( p, a, b, s, c, left, mid, level + 1 );
			split( p, a, b, c, t, mid, right, level + 1 );
		} else {
			Node v = right;
			v.arc = p.back().arc + arc( p.back(), right );
			p.push_back( v );
		}
	}
	bool insert( Node a, Node b, unsigned id, bool loose = false ) {
		if ( mesh.size() >= 280000 || references >= 5000000 )
			return false;
		const float radius = 1.16f * std::max( a.w, b.w ) + std::max( w, h ) / 128.f;
		const float x0 = ( std::min( a.x, b.x ) - radius ) * bins / w;
		const float x1 = ( std::max( a.x, b.x ) + radius ) * bins / w;
		const float y0 = ( std::min( a.y, b.y ) - radius ) * bins / h;
		const float y1 = ( std::max( a.y, b.y ) + radius ) * bins / h;
		if ( x1 - x0 > bins * 2 || y1 - y0 > bins * 2 )
			return false;
		unsigned index = unsigned( mesh.size() );
		mesh.push_back( { a, b, id, loose } );
		for ( int j = int( std::floor( y0 ) ); j <= int( std::floor( y1 ) ); ++j ) {
			int v = wrap( j, bins );
			for ( int i = int( std::floor( x0 ) ); i <= int( std::floor( x1 ) ); ++i ) {
				int u = wrap( i, bins );
				auto& bucket = grid[size_t( v ) * bins + size_t( u )];
				if ( bucket.size() >= 4096 || ++references > 5000000 )
					return false;
				bucket.push_back(
					{ index, w * float( ( i - u ) / int( bins ) ), h * float( ( j - v ) / int( bins ) ) } );
			}
		}
		return true;
	}
	// Sparse loose ends and returning hairs. They follow the strand in 3D
	// arc length, cross its body and sometimes leave the projected edge.
	bool stray( const std::vector<Node>& path, unsigned id, float radius ) {
		const Thread& y = yarns[id];
		if ( flags & Sealed || y.fuzz < .07f )
			return true;
		int count = int( std::min( 300.f, .43f * y.fuzz * y.length / radius ) );
		const Node a = path.front(), z = path.back();
		for ( int i = 0; i < count; ++i ) {
			unsigned salt = y.seed + unsigned( i ) * 809u;
			float start = unit( salt ), side = unit( salt + 1 ) > .5f ? 1.f : -1.f;
			float span = std::min( .55f, radius * ( 1.2f + 4.7f * unit( salt + 2 ) ) / y.length );
			float lean = side * ( .44f + unit( salt + 3 ) ), phase = unit( salt + 4 ) - .5f;
			float r = std::min( radius * .075f, y.filament * .36f );
			std::array<Node, 9> line{};
			for ( int k = 0; k <= 8; ++k ) {
				float s = k * .125f, u = start + s * span, dist = turn( u ) * y.length;
				auto it = std::lower_bound( path.begin() + 1, path.end(), dist,
											[]( const Node& v, float l ) { return v.arc < l; } );
				if ( it == path.end() )
					--it;
				const Node& p = *( it - 1 );
				const Node& q = *it;
				float t = sat( ( dist - p.arc ) / std::max( 1.e-9f, q.arc - p.arc ) );
				float raise = wave( .5f * s );
				float v = ( phase + lean * raise ) * mix( p.w, q.w, t );
				float x = mix( p.x, q.x, t ) - v * mix( p.dy, q.dy, t ) + ( u >= 1 ? z.x - a.x : 0 );
				float yy = mix( p.y, q.y, t ) + v * mix( p.dx, q.dx, t ) + ( u >= 1 ? z.y - a.y : 0 );
				float zz = mix( p.z, q.z, t ) + mix( p.h, q.h, t ) * ( .71f + .71f * raise );
				float thin = r * ( .19f + .81f * raise );
				line[size_t( k )] = { x, yy, zz, 0, 0, thin, thin, u * y.length };
			}
			for ( int k = 0; k <= 8; ++k ) {
				Node& v = line[size_t( k )];
				const Node& before = line[size_t( std::max( 0, k - 1 ) )];
				const Node& after = line[size_t( std::min( 8, k + 1 ) )];
				float dx = after.x - before.x, dy = after.y - before.y,
					  len = std::max( 1.e-9f, norm( dx, dy ) );
				v.dx = dx / len;
				v.dy = dy / len;
				if ( k && !insert( before, v, id, true ) )
					return false;
			}
		}
		return true;
	}
	bool tessellate( const std::vector<Point>& p, unsigned id ) {
		std::vector<Node> line;
		line.push_back( evaluated( p[0], p[1], 0.f ) );
		float width = 0;
		for ( size_t j = 1; j < p.size(); ++j ) {
			const Point& a = p[j - 1];
			const Point& b = p[j];
			width += a.w;
			split( line, a, b, 0, 1, evaluated( a, b, 0 ), evaluated( a, b, 1 ), 0 );
		}
		width /= float( p.size() - 1 );
		auto& y = yarns[id];
		y.length = line.back().arc;
		if ( !( y.length > 1.e-7f && width > 1.e-7f ) )
			return false;
		y.fibres = int( std::clamp( std::round( tau * width / y.filament ), 5.f, 380.f ) );
		for ( size_t j = 1; j < line.size(); ++j ) {
			const auto& v = line[j];
			low = std::min( low, v.z );
			high = std::max( high, v.z + v.h );
			if ( !insert( line[j - 1], v, id ) )
				return false;
		}
		return stray( line, id, width );
	}
	// Each cross section is perpendicular to the projected tangent. Neighbouring
	// ribbons share their end planes. Using closest chord caps here produces
	// flat bright beads at every flexion, especially at knit heads.
	void intersect( Hit& hit, const Ribbon& line, float x, float y, float px, float py,
					float ceiling = 1.e12f ) const {
		const Node& a = line.a;
		const Node& b = line.b;
		float ax = x - a.x, ay = y - a.y, bx = b.x - x, by = b.y - y;
		float start = ax * a.dx + ay * a.dy;
		if ( start < 0 )
			return;
		float end = bx * b.dx + by * b.dy;
		if ( end <= 0 )
			return;
		float t = start / ( start + end );
		float lateral = mix( ay * a.dx - ax * a.dy, bx * b.dy - by * b.dx, t );
		float radius = mix( a.w, b.w, t ), gap = radius - std::abs( lateral );
		if ( gap < -.5f * std::max( px, py ) )
			return;
		const float dx = mix( a.dx, b.dx, t ), dy = mix( a.dy, b.dy, t );
		const float pixel = norm( px * dy, py * dx ) / std::max( 1.e-10f, norm( dx, dy ) );
		if ( pixel <= 0 || gap < -.5f * pixel )
			return;
		float alpha = smooth( .5f + gap / pixel ) * std::min( 1.f, 2 * radius / pixel );
		float q = std::clamp( lateral / radius, -1.f, 1.f );
		float round = std::sqrt( std::max( 0.f, 1 - q * q ) );
		float half = mix( a.h, b.h, t );
		float top = mix( a.z, b.z, t ) + half * mix( round, round * round, yarns[line.id].lentil );
		if ( top <= hit.z || top >= ceiling || alpha <= 0 )
			return;
		hit = { top, q, radius, half, round, mix( a.arc, b.arc, t ), dx, dy, alpha, line.id, line.loose };
	}
	// Dye designs follow the article's named process. Only along-yarn dye
	// varies with twist. A roller mark crosses the cloth as one registered block.
	float stencil( float u, float v, unsigned ink, bool panelStripe ) const {
		float warp = ink == 0 ? 1.f : 0.f;
		auto band = []( float x, float width ) {
			return x < .06f ? .935f : x < .17f ? .23f : x < width ? .96f : .07f;
		};
		float to = warp;
		switch ( mark ) {
			case 1:
				if ( !panelStripe )
					to = band( u, .61f );
				break;
			case 2:
			case 4:
				to = band( u, mark == 4 ? .855f : .61f );
				break;
			case 3:
				to = .5f * ( band( u, .61f ) + band( v, .61f ) );
				break;
			case 5:
				to = smooth( .5f + 3 * wave( 10 * v + .79f * wave( 2 * u + .28f * wave( v ) ) ) );
				break;
			case 6: {
				float x = turn( u * 2 ) - .5f, y = turn( v * 2 ) - .5f;
				float a = std::atan2( y, x ) / tau, r = norm( x, y );
				float lobes = .288f + .083f * wave( 8 * a ) + .016f * wave( 16 * a );
				to = smooth( .5f + 72.f * ( lobes - r ) ) * ( .1f + .9f * smooth( 85.f * ( r - .112f ) ) ) +
					 .91f * smooth( 110.f * ( .03f - std::abs( r - .432f ) ) );
				break;
			}
			case 7: {
				float x = turn( 2 * u + .32f * wave( v ) ) - .5f, y = turn( 2 * v ) - .5f;
				float centre = x - .083f * wave( y );
				float stem =
					smooth( 140 * ( .018f - std::abs( centre ) ) ) * smooth( 45 * ( .42f - std::abs( y ) ) );
				float leaf = 0;
				for ( int k = -1; k <= 1; ++k ) {
					float t = y - .226f * k, a = ( k == 0 ? -1.f : 1.f ) * centre - .118f;
					leaf = std::max( leaf,
									 smooth( 6.f * ( 1 - sq( a / .16f ) - sq( ( t - .76f * a ) / .068f ) ) ) );
				}
				to = .935f - .88f * std::max( stem, leaf );
				break;
			}
			case 8:
			case 9:
			case 10: {
				float fleck = field( u, v, mark == 9 ? 41 : 22, mark == 10 ? 14 : 31, seed );
				to = smooth( 22.f * ( fleck - .73f ) );
				break;
			}
			case 11:
				to = field( u, v, 5, 4, seed );
				break;
			case 12:
				to = .5f + .48f * wave( 2 * u + v + .18f * wave( v ) );
				break;
			case 13:
				to = .5f + .32f * wave( 3 * u - v + .04f * wave( 8 * v ) );
				break;
			case 14:
				to = smooth( .5f + .58f * wave( 4 * u + 3 * v + .68f * wave( 3 * v - 2 * u ) ) );
				break;
			case 15:
				to = field( u + .044f * wave( 3 * v ), v, 7, 3, seed );
				break;
			default:
				break;
		}
		return mix( warp, to, ( mark >= 9 ? .47f : .76f ) );
	}
	Sample face( const Hit& hit, float u, float v, float pixel, bool panelStripe ) const {
		const Thread& y = yarns[hit.id];
		float along = turn( hit.arc / y.length );
		float section = std::atan2( hit.distance, hit.round ) / tau;
		float z = ( hit.z - low ) / ( high - low );
		// Twist is a signed integral number of revolutions per period. The
		// final sub-ply fibre repeats on a whole revolution as well. A loose
		// strand already carries its own tangent and has no inner helix.
		float roll = along * y.turns + y.phase;
		float winding = section - roll;
		float plys = float( y.plies );
		float pitch = wave( plys * winding + .044f * wave( 3 * along + y.phase ) );
		float helix = hit.loose ? 0.f : float( y.turns ) * tau * hit.radius / y.length;
		// The lane ID and brightness must close across the seam as well as
		// the sinusoid. Whole fibre turns preserve both for each individual ply.
		float rollFreq = std::round( .57f * y.turns ) * y.fibres;
		float thread = section * y.fibres - along * rollFreq;
		float drift =
			.35f * wave( 7 * along + section * 3 + y.phase ) + .19f * wave( 17 * along - 5 * section );
		if ( flags & Crepe ) {
			const float torque = wave( 9 * along + 3 * section + y.phase );
			drift += .31f * torque;
			pitch += .33f * torque * wave( 5 * along + y.phase );
		}
		thread += drift;
		// Filter in physical units. Increasing the requested resolution
		// resolves finer strand groups without changing the drawing.
		float freq =
			pixel * norm( y.fibres / ( tau * hit.radius * std::max( .17f, hit.round ) ), rollFreq / y.length );
		float resolved = smooth( ( .58f - freq ) * 2.2f );
		float fibre = resolved * wave( thread + .14f * wave( thread + y.phase ) );
		float chroma = unit( y.seed ) - .5f;
		int lane = wrap( int( std::floor( thread ) ), y.fibres );
		float identity = unit( y.seed + 5153u * unsigned( lane ) ) - .5f;
		float t = turn( thread );
		float grain = ( identity + ( .5f - identity ) * .26f * wave( 5 * along + identity ) ) * resolved *
					  ( 4 * t * ( 1 - t ) );
		float bulk = field( along, section + 1, 8, 9, y.seed ) - .5f;
		float napLevel = std::min( 1.f, nap / std::max( .00001f, depth * 2.f ) );
		float covering = ( flags & Pile ) ? ( .56f + .41f * napLevel ) : .45f * napLevel;
		if ( flags & Batt )
			covering = .49f;
		float lift = 0;
		if ( covering > .02f ) {
			// Following the bent strand keeps the direction of combing.
			int roots = int( std::clamp( y.length / ( 2.6f * y.filament ), 6.f, 440.f ) );
			int locks = std::max( 4, y.fibres / 2 );
			float tuft = field( along, section + .05f * wave( along * 4 + y.phase ), roots, locks, y.seed + 9 );
			float cluster = field( along, section, 1 + roots / 6, 4 + locks / 5, y.seed + 13 );
			lift = covering * ( .58f * ( tuft - .5f ) + .42f * ( cluster - .5f ) );
			if ( flags & Wale )
				lift -= .48f * covering * smooth( 3 * wave( u * 4 ) );
		}
		const float finish = flags & Sealed ? .43f : 1.f;
		if ( hit.loose ) {
			fibre = 0;
			grain = 0;
			pitch = 0;
			lift = 0;
			z += .025f;
		}
		// Section relief and filament variations are separate from colour.
		// Nothing in this transfer depends on camera or light direction.
		float relief = .058f + .803f * z;
		if ( !hit.loose ) {
			relief = mix( relief, .694f, covering * .74f );
			relief += finish * ( .027f * pitch + .011f * fibre + .029f * grain + .042f * bulk + .381f * lift );
		}
		float lineQuality = .52f * bulk + .6f * chroma + .93f * grain + .33f * fibre + .26f * pitch;
		float stain = 1.f + y.scatter * lineQuality + ( .16f + 1.4f * y.scatter ) * lift;
		stain += hit.loose ? .11f : 0;
		float ink = stencil( u, v, y.dye, panelStripe );
		float rough = z < .44f ? mix( gloss[0], gloss[1], smooth( z / .44f ) )
							   : mix( gloss[1], gloss[2], smooth( ( z - .44f ) / .56f ) );
		rough += finish * ( .041f * fibre + .027f * pitch + .059f * grain + .17f * lift );
		if ( ( flags & Gilt ) && y.dye == 1 )
			rough *= .56f;
		// A face tangent is the guide tangent rotated by the projected lay.
		// Positive winding advances towards the left normal of the guide.
		float skew = std::clamp( .57f * helix * hit.round, -1.15f, 1.15f );
		float dx = hit.dx - skew * hit.dy, dy = hit.dy + skew * hit.dx;
		float len = std::max( 1.e-9f, norm( dx, dy ) );
		auto tint = [&]( int k ) { return sat( mix( dye[1][k], dye[0][k], ink ) * stain ); };
		return { tint( 0 ), tint( 1 ), tint( 2 ),	 sat( relief ),		   sat( rough ),   hit.opacity,
				 dx / len,	dy / len,  hit.distance, 1.f - float( y.dye ), 2 * hit.radius, winding };
	}
	Sample backing() const {
		auto at = [&]( int k ) { return .39f * ( dye[0][k] + dye[1][k] ); };
		return { at( 0 ), at( 1 ), at( 2 ), .036f, gloss[0], flags & Open ? 0.f : 1.f, 1, 0 };
	}
	static void lay( Sample& back, const Sample& front ) {
		const float opacity = front.opacity + ( 1 - front.opacity ) * back.opacity;
		const float c = front.opacity / std::max( 1.e-8f, opacity );
		back.r = mix( back.r, front.r, c );
		back.g = mix( back.g, front.g, c );
		back.b = mix( back.b, front.b, c );
		back.roughness = mix( back.roughness, front.roughness, c );
		back.height = mix( back.height, front.height, front.opacity );
		back.opacity = opacity;
		if ( c > .5f ) {
			back.dx = front.dx;
			back.dy = front.dy;
			back.across = front.across;
			back.warp = front.warp;
			back.widthCm = front.widthCm;
			back.helix = front.helix;
		}
	}
	struct Reader {
		std::span<const uint8_t> data;
		size_t at = 0;
		bool ok = true;
		uint32_t u32() {
			if ( at + 4 > data.size() ) {
				ok = false;
				return 0;
			}
			uint32_t n = 0;
			for ( unsigned j = 0; j < 4; ++j )
				n |= uint32_t( data[at++] ) << ( 8 * j );
			return n;
		}
		float real() {
			float v = std::bit_cast<float>( u32() );
			if ( !std::isfinite( v ) )
				ok = false;
			return v;
		}
	};
	static unsigned crc( std::span<const uint8_t> bytes ) {
		unsigned c = ~0u;
		for ( auto v : bytes ) {
			c ^= v;
			for ( unsigned i = 0; i < 8; ++i )
				c = ( c >> 1 ) ^ ( ( 0u - ( c & 1u ) ) & 0xedb88320u );
		}
		return ~c;
	}
	bool unpack( std::span<const uint8_t> data, std::string_view uid, float width, float height, float relief,
				 std::string& error ) {
		auto fail = [&]( const char* why ) {
			error = why;
			return false;
		};
		if ( data.size() < 292 || data.size() > 8 * 1024 * 1024 || uid.size() != 32 )
			return fail( "YRN1 size or ID" );
		Reader checksum{ data.last( 4 ) };
		Reader file{ data.first( data.size() - 4 ) };
		if ( checksum.u32() != crc( file.data ) || file.u32() != 0x314e5259u )
			return fail( "YRN1 CRC or version" );
		constexpr char digits[] = "0123456789abcdef";
		for ( unsigned i = 0; i < 16; ++i ) {
			uint8_t c = data[file.at++];
			if ( uid[2 * i] != digits[c >> 4] || uid[2 * i + 1] != digits[c & 15] )
				return fail( "YRN1 swapped stock" );
		}
		unsigned n = file.u32();
		flags = file.u32();
		mark = file.u32();
		seed = file.u32();
		if ( n < 1 || n > 512 || flags > 255 || mark > 15 || crc( data.subspan( 4, 16 ) ) != seed )
			return fail( "YRN1 registration" );
		w = file.real();
		h = file.real();
		depth = file.real();
		nap = file.real();
		auto same = []( float x, float y ) {
			return x >= .000001f && x <= 1.e3f && std::abs( x - y ) < 1.e-5f * x;
		};
		if ( std::max( w, h ) > 64.f * std::min( w, h ) || !same( w, width ) || !same( h, height ) ||
			 !same( depth, relief ) || nap < 0 || nap > 2 )
			return fail( "YRN1 centimetres" );
		for ( auto& color : dye )
			for ( float& f : color ) {
				f = file.real();
				if ( f < 0 || f > 1 )
					return fail( "YRN1 dye" );
			}
		for ( float& f : gloss ) {
			f = file.real();
			if ( f < 0 || f > 1 )
				return fail( "YRN1 roughness" );
		}
		if ( !file.ok )
			return fail( "YRN1 nonfinite header" );
		grid.resize( bins * bins );
		yarns.reserve( n );
		const float extent = std::max( w, h );
		for ( unsigned i = 0; i < n; ++i ) {
			unsigned count = file.u32(), ink = file.u32();
			int plies = std::bit_cast<int32_t>( file.u32() ), turns = std::bit_cast<int32_t>( file.u32() );
			unsigned salt = file.u32();
			Thread y{ ink,		   salt,		plies,		 turns,		  0, file.real(),
					  file.real(), file.real(), file.real(), file.real(), 0, false };
			if ( !file.ok || count < 5 || count > 1025 || ink > 1 || plies < 1 || plies > 8 || turns < -512 ||
				 turns > 512 || y.fuzz < 0 || y.fuzz > 3 || y.scatter < 0 || y.scatter > .5f || y.phase < 0 ||
				 y.phase > 1 || y.filament < .000099f || y.filament > .0501f || y.lentil < 0 || y.lentil > 1 )
				return fail( "YRN1 strand" );
			std::vector<Point> p( count );
			for ( auto& k : p ) {
				k = { file.real(), file.real(), file.real(),	   file.real(),
					  file.real(), file.real(), .5f * file.real(), .5f * file.real() };
				if ( !file.ok || std::abs( k.x ) > 6 * w || std::abs( k.y ) > 6 * h ||
					 std::abs( k.z ) > extent * 3 || std::abs( k.vx ) > 2 * w || std::abs( k.vy ) > 2 * h ||
					 std::abs( k.vz ) > extent * 2 || k.w <= 1.e-7f || k.w > extent || k.h <= 1.e-7f ||
					 k.h > extent )
					return fail( "YRN1 knot" );
			}
			const Point& a = p.front();
			const Point& b = p.back();
			if ( std::abs( std::remainder( a.x - b.x, w ) ) > w * 2.e-5f ||
				 std::abs( std::remainder( a.y - b.y, h ) ) > h * 2.e-5f ||
				 std::max( { std::abs( a.z - b.z ), std::abs( a.vx - b.vx ), std::abs( a.vy - b.vy ),
							 std::abs( a.vz - b.vz ) } ) > std::min( w, h ) * 2.e-5f ||
				 a.w != b.w || a.h != b.h )
				return fail( "YRN1 nonperiodic seam" );
			// Count axial yarns from the actual translation of each curve.
			// Closed border stitching carries no sett of its own.
			auto u = std::lround( ( b.x - a.x ) / w );
			auto v = std::lround( ( b.y - a.y ) / h );
			if ( u == 0 && v == 1 )
				++ends;
			if ( u == 1 && v == 0 )
				++picks;
			if ( std::any_of( yarns.begin(), yarns.end(),
							  [&]( const Thread& other ) { return y.seed == other.seed; } ) )
				return fail( "YRN1 repeated guide" );
			// A closed return in an eyelet draft is the overcast border.
			// The cutting line follows that editable Maya path, including any
			// transverse deformation, rather than a second procedural circle.
			y.ring =
				( flags & Eye ) && std::abs( a.x - b.x ) < w * 2.e-5f && std::abs( a.y - b.y ) < h * 2.e-5f;
			yarns.push_back( y );
			const size_t first = mesh.size();
			if ( !tessellate( p, i ) )
				return fail( "YRN1 degenerate or excessive strand" );
			if ( y.ring && !cutAlong( first ) )
				return fail( "YRN1 invalid aperture boundary" );
		}
		if ( !file.ok || file.at != file.data.size() )
			return fail( "YRN1 trailing or missing station" );
		if ( ( flags & Eye ) && ( !( flags & Open ) || !cutCount ) )
			return fail( "YRN1 missing eyelet" );
		if ( !( high > low && references >= mesh.size() && !mesh.empty() ) )
			return fail( "YRN1 collapsed envelope" );
		return true;
	}
	// Bin only the edges of the actual punched contours. The bin shift
	// restores the local chart copy when a cut crosses a tile boundary.
	std::array<std::vector<Ref>, bins> cuts;
	size_t cutCount = 0;
	bool cutAlong( size_t first ) {
		float x0 = mesh[first].a.x, x1 = x0, y0 = mesh[first].a.y, y1 = y0;
		double area2 = 0;
		for ( size_t i = first; i < mesh.size() && !mesh[i].loose; ++i ) {
			auto& r = mesh[i];
			x0 = std::min( x0, r.a.x );
			x1 = std::max( x1, r.a.x );
			y0 = std::min( y0, r.a.y );
			y1 = std::max( y1, r.a.y );
			area2 += double( r.a.x ) * r.b.y - double( r.b.x ) * r.a.y;
		}
		if ( x1 - x0 >= w || y1 - y0 >= h || std::abs( area2 ) < w * h * 1.e-8 )
			return false;
		for ( size_t i = first; i < mesh.size() && !mesh[i].loose; ++i ) {
			const auto& r = mesh[i];
			int j0 = int( std::floor( std::min( r.a.y, r.b.y ) * bins / h ) );
			int j1 = int( std::floor( std::max( r.a.y, r.b.y ) * bins / h ) );
			for ( int j = j0; j <= j1; ++j ) {
				unsigned row = unsigned( wrap( j, bins ) );
				if ( ++cutCount > 500000 )
					return false;
				cuts[row].push_back(
					{ unsigned( i ), .5f * ( x0 + x1 ), h * ( ( j - int( row ) ) / int( bins ) ) } );
			}
		}
		return true;
	}
	bool cut( float x, float y, unsigned row ) const {
		bool inside = false;
		for ( const auto& e : cuts[row] ) {
			const auto& r = mesh[e.line];
			const float yy = y + e.sy;
			if ( ( r.a.y > yy ) == ( r.b.y > yy ) )
				continue;
			const float xx = e.sx + std::remainder( x - e.sx, w );
			const float cross = r.a.x + ( yy - r.a.y ) * ( r.b.x - r.a.x ) / ( r.b.y - r.a.y );
			if ( xx < cross )
				inside = !inside;
		}
		return inside;
	}
	static Sample invalid() {
		const float f = std::numeric_limits<float>::quiet_NaN();
		return { f, f, f, f, f, f, f, f, f, f, f, f };
	}

public:
	bool load( const std::filesystem::path& path, std::string_view uid, float widthCm, float heightCm,
			   float depthCm, std::string& error ) {
		*this = Cloth{};
		std::ifstream input( path, std::ios::binary | std::ios::ate );
		const std::streamoff size = input.tellg();
		if ( !input || size < 292 || size > ( 8 << 20 ) ) {
			error = "Missing or invalid YRN1 file";
			return false;
		}
		std::vector<uint8_t> buf( static_cast<size_t>( size ) );
		input.seekg( 0 );
		if ( !input.read( reinterpret_cast<char*>( buf.data() ), size ) ||
			 input.peek() != std::char_traits<char>::eof() ) {
			error = "Short or changed YRN1 file";
			return false;
		}
		return loadBytes( buf, uid, widthCm, heightCm, depthCm, error );
	}
	bool loadBytes( std::span<const uint8_t> buf, std::string_view uid, float widthCm, float heightCm,
					float depthCm, std::string& error ) {
		*this = Cloth{};
		Cloth next;
		if ( !next.unpack( buf, uid, widthCm, heightCm, depthCm, error ) )
			return false;
		*this = std::move( next );
		error.clear();
		return true;
	}
	size_t strands() const { return yarns.size(); }
	size_t sections() const { return mesh.size(); }
	size_t entries() const { return references; }
	unsigned warpEnds() const { return ends; }
	unsigned weftPicks() const { return picks; }
	unsigned stockSeed() const { return seed; }

	// The original article and a much larger, finite piece have different
	// footprints at the same image resolution. Together the two physical
	// pitches define the filter along the thread's projected left normal.
	Sample sample( float u, float v, unsigned side ) const {
		if ( side < 64 )
			return invalid();
		return sampleCm( u, v, w / side, h / side );
	}
	Sample sampleCm( float u, float v, float px, float py, bool panelStripe = false ) const {
		if ( yarns.empty() || !std::isfinite( u ) || !std::isfinite( v ) ||
			 !( px > 0 && py > 0 && std::max( px, py ) <= std::max( w, h ) / 64.f ) )
			return invalid();
		u = turn( u );
		v = turn( v );
		if ( u == 1 )
			u = 0;
		if ( v == 1 )
			v = 0;
		unsigned i = unsigned( u * bins ), j = unsigned( v * bins );
		float x = u * w, y = v * h;
		bool aperture = ( flags & Eye ) && cut( x, y, j );
		const auto& bucket = grid[j * bins + i];
		Hit front;
		for ( const auto& ref : bucket ) {
			const Ribbon& r = mesh[ref.line];
			if ( aperture && !yarns[r.id].ring )
				continue;
			intersect( front, r, x + ref.sx, y + ref.sy, px, py );
		}
		auto result = backing();
		if ( front.opacity <= 0 )
			return result;
		auto surface = [&]( const Hit& hit ) {
			float footprint = norm( px * hit.dy, py * hit.dx );
			return face( hit, u, v, footprint, panelStripe );
		};
		// A partially covered edge (including a fine loose fibre) cannot
		// erase the yarn underneath. Keep the upper and lower intersections
		// distinct. For most interior pixels the first hit covers everything.
		if ( front.opacity < 1 ) {
			Hit beneath;
			for ( const auto& ref : bucket ) {
				const Ribbon& r = mesh[ref.line];
				if ( aperture && !yarns[r.id].ring )
					continue;
				intersect( beneath, r, x + ref.sx, y + ref.sy, px, py, front.z );
			}
			if ( beneath.opacity > 0 )
				lay( result, surface( beneath ) );
		}
		lay( result, surface( front ) );
		return result;
	}
};
} // namespace orra::spindle
