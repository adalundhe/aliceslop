// From the project root, StairPoseTest [--reverse] [--strict].
// CPU diagnostic at 120 Hz. Input tick 0 produces pose 1, as in --choir-test.
// No camera smoothing, rendering, save path or level-specific rig overrides.
#include "tests/Markers.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include <array>
#include <bitset>
#include <cstring>
#include <charconv>
#include <fstream>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string_view>
#include <zlib.h>

namespace {
using namespace orra;
constexpr int hz = 120, steps = 24;
constexpr float run = 32, rise = 16;
constexpr float contactCm = .05f, slideCm = .5f, penetrationCm = .2f;
constexpr int holdTicks = 6;

void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

// Stream only as far as the second ORR2 leg. Keep the same bind sites as
// boot_contact.py without expanding the portrait, performance or groom.
struct Reader {
	std::ifstream file{ "AliceSlop/Content/Orra/cast.orra", std::ios::binary };
	z_stream stream{};
	Bytef buffer[32768];
	Reader() {
		char header[8];
		require( file.read( header, 8 ) && !std::memcmp( header, "ORZ1", 4 ), "Expected ORZ1 cast" );
		require( inflateInit( &stream ) == Z_OK, "Could not initialize archive reader" );
	}
	~Reader() { inflateEnd( &stream ); }
	void read( void* p, unsigned size ) {
		stream.next_out = static_cast<Bytef*>( p );
		stream.avail_out = size;
		while ( stream.avail_out ) {
			if ( !stream.avail_in ) {
				file.read( reinterpret_cast<char*>( buffer ), sizeof buffer );
				require( file.gcount() > 0, "Truncated cast" );
				stream.next_in = buffer;
				stream.avail_in = unsigned( file.gcount() );
			}
			int result = inflate( &stream, Z_NO_FLUSH );
			require( result == Z_OK || ( result == Z_STREAM_END && !stream.avail_out ), "Corrupt cast" );
		}
	}
	void skip( unsigned size ) {
		Bytef scratch[32768];
		while ( size ) {
			const auto n = std::min( size, unsigned( sizeof scratch ) );
			read( scratch, n );
			size -= n;
		}
	}
};

// Independent survey of Mason::stairs at the Widow chapel. Local X starts
// at the first riser. Tread 24 and the deck are flush, but only the former
// has a copper strip from .5 to 3.5 cm past the riser, .7 cm above the stone.
struct Surface {
	int step;
	float inset;
	bool copper;
	explicit Surface( float x )
		: step( std::clamp( int( std::floor( x / run ) ) + 1, 0, steps ) ), inset( x - ( step - 1 ) * run ),
		  copper( step && inset >= .5f && inset <= 3.5f ) {}
	float top() const { return step * rise + ( copper ? .7f : 0.f ); }
};

struct Peak {
	float cm = 0;
	int tick = -1, step = 0;
	void add( float v, int t, int tread = 0 ) {
		if ( v > cm )
			*this = { v, t, tread };
	}
	void print( const char* name ) const {
		std::printf( " %s %.3f", name, cm );
		if ( tick >= 0 )
			std::printf( "@%d[%d]", tick, step );
	}
};

struct Site {
	V3 bind;
	V2 start{};
	int ticks = 0, step = -1;
	bool copper = false;
	// Follow one material point on one support surface. Restart on lift,
	// tread change or a roll off the copper. Never chase the lowest vertex.
	bool planted( V3 p, const Surface& s ) {
		if ( std::abs( p.z - s.top() ) > contactCm ) {
			ticks = 0;
			return false;
		}
		if ( !ticks || step != s.step || copper != s.copper ) {
			start = p.xy;
			step = s.step;
			copper = s.copper;
			ticks = 0;
		}
		return ++ticks >= holdTicks;
	}
};

struct Body {
	Markers markers;
	V3 head;
	explicit Body( const Rig& rig ) {
		markers.sample( rig );
		const V3 local = simd_mul( rig.bones[2], V4{ 0, 0, 151.8f, 1 } ).xyz;
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		head = rig.position + V3{ c * local.x - s * local.y, s * local.x + c * local.y, local.z };
		require( std::isfinite( simd_reduce_add( head + markers.hip ) ), "Nonfinite head or hip" );
	}
};

struct Boot {
	std::vector<Site> sites;
	Peak heel, toe, sole, lip, buried, slide, overhang;
	std::bitset<steps> plants;
	int settled = 0;

	// Glass.metal uses just the final boot transform below Z=8, with no
	// thigh displacement or Listening row. Work in a translated local
	// frame to retain sub-centimetre resolution this far from world zero.
	float sample( const Rig& rig, int side, V3 base, int tick ) {
		const V3 root = rig.position - base;
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		const M4& bone = rig.bones[11 + 3 * side];
		float low = 1e6f, westHeel = 1e6f;
		int bearing = -1;
		std::bitset<steps> touched;
		for ( auto& site : sites ) {
			const V3 b = simd_mul( bone, simd_make_float4( site.bind, 1 ) ).xyz;
			const V3 p = root + V3{ c * b.x - s * b.y, s * b.x + c * b.y, b.z };
			require( std::isfinite( simd_reduce_add( p ) ) && std::abs( p.y ) < 159 && std::abs( p.x ) < 2500,
					 "Invalid point or left stair survey" );
			const Surface surface( p.x );
			const int i = surface.step;
			const float gap = p.z - surface.top();
			low = std::min( low, gap );
			// Raw vertical overlap is intentionally sensitive to a grazing
			// toe. Also report distance into the stone at the riser face.
			const float depth = rise * i - p.z;
			sole.add( depth, tick, i );
			if ( site.bind.x <= 0 ) {
				heel.add( depth, tick, i );
				westHeel = std::min( westHeel, p.x );
			}
			if ( site.bind.x >= 14 )
				toe.add( depth, tick, i );
			const float inside = i ? std::max( depth - rise, std::min( depth, surface.inset ) ) : depth;
			buried.add( inside, tick, i );
			if ( surface.copper )
				lip.add( std::min( .7f, -gap ), tick, i );
			if ( site.planted( p, surface ) ) {
				const float drift = simd_distance( site.start, p.xy );
				slide.add( drift, tick, i );
				if ( drift <= slideCm && i && p.x < run * steps ) {
					touched.set( i - 1 );
					bearing = std::max( bearing, i );
				}
			}
		}
		// A heel hanging off the west edge is possible during ascent. It
		// cannot by itself prove either penetration or weight support.
		if ( low >= -penetrationCm && low <= contactCm ) {
			plants |= touched;
			if ( bearing > 0 )
				overhang.add( ( bearing - 1 ) * run - westHeel, tick, bearing );
			++settled;
		} else
			settled = 0;
		return low;
	}
	bool report( const char* name ) const {
		std::printf( "%s %zu sites, %zu held treads.", name, sites.size(), plants.count() );
		heel.print( "heel" );
		toe.print( "toe" );
		sole.print( "stone" );
		buried.print( "inside" );
		lip.print( "copper" );
		slide.print( "slide" );
		overhang.print( "heel overhang" );
		std::printf( " settled %d ticks\n", settled );
		return sole.cm <= penetrationCm && lip.cm <= penetrationCm && slide.cm <= slideCm && settled >= hz;
	}
};

void boots( Boot ( &feet )[2] ) {
	Reader input;
	char schema[4];
	unsigned parts;
	input.read( schema, 4 );
	input.read( &parts, 4 );
	require( !std::memcmp( schema, "ORR2", 4 ) && parts > 0 && parts <= 256, "Expected ORR2 cast" );
	for ( unsigned i = 0; i < parts; ++i ) {
		struct Part {
			char actor[32], name[16];
			unsigned count, flags;
		} part;
		static_assert( sizeof part == 56 );
		input.read( &part, sizeof part );
		require( part.count && part.count < 16000000 && !( part.count % 3 ) && part.flags <= 3,
				 "Invalid ORR2 part" );
		const int side = !std::strncmp( part.name, "legL", 16 )	  ? 0
						 : !std::strncmp( part.name, "legR", 16 ) ? 1
																  : 2;
		if ( side < 2 && !std::strncmp( part.actor, "nell", 32 ) ) {
			require( feet[side].sites.empty() && ( part.flags & 1 ), "Bad boot batch" );
			std::set<std::array<float, 3>> unique;
			for ( unsigned k = 0; k < part.count; ++k ) {
				float row[10];
				input.read( row, sizeof row );
				require( std::isfinite( row[0] + row[1] + row[2] ), "Nonfinite boot" );
				if ( row[2] < 3 )
					unique.insert( { row[0], row[1], row[2] } );
			}
			require( unique.size() == 1039, "Recheck ORR2 boot inventory" );
			for ( auto p : unique )
				feet[side].sites.push_back( { { p[0], p[1], p[2] } } );
		} else
			input.skip( 40 * part.count );
		input.skip( ( part.flags & 1 ? 2 * ( part.count / 3 ) : 0 ) + ( part.flags & 2 ? 8 * part.count : 0 ) );
		if ( !feet[0].sites.empty() && !feet[1].sites.empty() )
			return;
	}
	throw std::runtime_error( "Missing ORR2 legs" );
}

struct Trial {
	bool reverse = false, turn = false;
	int interrupt = 1230, pause = 0;
	float pace = 1.f;
	int side = -1;
};
bool trial( Trial input ) {
	const bool reverse = input.reverse;
	Boot feet[2];
	boots( feet );
	City city;
	Cast cast;
	cast.load();
	cast.setReview( true );
	Rig rig;
	const V3 start = Cast::sight( Cast::bellWidow ) - V3{ 1580, 0, 384 };
	const V3 base = start + V3{ 160, 0, 0 };
	const float sign = reverse ? -1.f : 1.f;
	rig.position = reverse ? start + V3{ 1600, 0, 384 } : start;
	rig.yaw = reverse ? std::numbers::pi_v<float> : 0.f;
	const V3 initial = rig.position;
	city.stream( initial );
	require( city.canStand( initial ), "Start obstructed" );
	cast.step( 0, initial, city );
	rig.pose( 0 );
	Body prior( rig );
	Peak head, hip, vertical, gap;
	int previous = reverse ? steps : 0, crossed = 0, release = -1;
	// Travel to within the normal braking distance of the 16 m mark.
	// Continue through the last gathering step and two seconds of rest.
	bool stopped = input.pause < 2 * hz;
	int farthest = 0, pauseTicks = 0, sideTicks = 0;
	std::bitset<steps> visited;
	for ( int tick = 0; tick < hz * 150; ++tick ) {
		const bool away = !input.turn || tick < input.interrupt;
		const bool paused = tick >= input.interrupt && tick < input.interrupt + input.pause;
		if ( !stopped && tick == input.interrupt + input.pause ) {
			std::printf( "Mid-flight pause %d ticks from %d. Settled L %d R %d, speed %.2f\n", input.pause,
						 input.interrupt, feet[0].settled, feet[1].settled, rig.speed );
			stopped = feet[0].settled >= hz && feet[1].settled >= hz && rig.speed < .1f;
		}
		const float advance = ( rig.position.x - initial.x ) * sign;
		if ( release < 0 && ( input.turn ? ( !away && advance < 10 ) : advance >= 1591 ) )
			release = tick;
		if ( release < 0 && paused )
			++pauseTicks;
		V2 wish{ ( away ? sign : -sign ) * input.pace, 0 };
		if ( input.side >= 0 && tick >= input.interrupt + input.pause &&
			 tick < input.interrupt + input.pause + 150 && release < 0 ) {
			float x = input.side / 1000.f;
			wish = { x * sign, std::sqrt( 1.f - x * x ) };
			++sideTicks;
		}
		rig.stepTick( release < 0 && !paused ? wish : V2{}, false, city, cast );
		city.stream( rig.position );
		cast.step( 1.f / hz, rig.position, city );
		rig.pose( float( ( tick + 1 ) % 960 ) / hz );
		const Body now( rig );
		const int tread = Surface( rig.position.x - base.x ).step;
		if ( tread > 0 && rig.position.x - base.x < run * steps )
			visited.set( tread - 1 );
		if ( tread != previous ) {
			require( std::abs( tread - previous ) == 1 &&
						 ( input.turn || tread - previous == ( reverse ? -1 : 1 ) ),
					 "Reversed or skipped stair" );
			farthest = std::max( farthest, std::abs( tread - ( reverse ? steps : 0 ) ) );
			previous = tread;
			++crossed;
		}
		head.add( simd_distance( now.head, prior.head ), tick, tread );
		hip.add( simd_distance( now.markers.hip, prior.markers.hip ), tick, tread );
		vertical.add( std::abs( now.markers.hip.z - prior.markers.hip.z ), tick, tread );
		prior = now;
		float support = 1e6f;
		for ( int side = 0; side < 2; ++side )
			support = std::min( support, std::abs( feet[side].sample( rig, side, base, tick ) ) );
		gap.add( support, tick, tread );
		if ( release >= 0 && tick - release >= hz * 3 )
			break;
	}
	const float end = sign * ( rig.position.x - initial.x );
	std::printf( "%s %d risers, release %d, travel %.2f cm. Peaks cm@inputTick[tread].\n",
				 reverse ? "West" : "East", crossed, release, end );
	head.print( "head/tick" );
	hip.print( "hip/tick" );
	vertical.print( "hip Z/tick" );
	gap.print( "nearest support error" );
	std::puts( "" );
	const bool left = feet[0].report( "Left" );
	const bool right = feet[1].report( "Right" );
	const auto covered = feet[0].plants | feet[1].plants;
	std::printf( "Held %zu/24, missing", covered.count() );
	for ( int i = 0; i < steps; ++i )
		if ( !covered.test( i ) )
			std::printf( " %d", i + 1 );
	std::puts( covered.all() ? " none" : "" );
	const bool reached = input.turn ? farthest >= 1 && crossed >= 2 * farthest && std::abs( end ) < 25
									: crossed == steps && std::abs( end - 1600 ) < 25;
	require( pauseTicks == input.pause && ( input.side < 0 || sideTicks == 150 ),
			 "Input event skipped before release" );
	require( release >= 0 && reached && rig.speed < .1f &&
				 std::abs( rig.position.z - ( reverse != input.turn ? 0.f : 384.f ) ) < .1f && !cast.dirty(),
			 "Incomplete stair run or unsettled controller" );
	// Local regression limits, not population measurements. A vertex
	// survey cannot prove clearance between sites or GPU equivalence.
	return head.cm <= 3 && hip.cm <= 3 && stopped && gap.cm <= penetrationCm &&
		   ( input.turn ? ( visited & ~covered ).none() : covered.all() ) && left && right;
}
} // namespace

int main( int argc, char** argv ) {
	try {
		bool strict = false;
		Trial input;
		for ( int i = 1; i < argc; ++i ) {
			const std::string_view arg( argv[i] );
			auto number = [&]() {
				if ( ++i >= argc )
					throw std::invalid_argument( "missing count" );
				const std::string_view s( argv[i] );
				int v;
				const auto n = std::from_chars( s.begin(), s.end(), v );
				if ( n.ec != std::errc{} || n.ptr != s.end() || v < 0 || v > 6000 )
					throw std::invalid_argument( "bad count" );
				return v;
			};
			if ( arg == "--reverse" )
				input.reverse = true;
			else if ( arg == "--turn" )
				input.turn = true;
			else if ( arg == "--pause" )
				input.pause = number();
			else if ( arg == "--at" )
				input.interrupt = number();
			else if ( arg == "--side" ) {
				input.side = number();
				if ( input.side > 1000 )
					throw std::invalid_argument( "bad axis" );
			} else if ( arg == "--half" )
				input.pace = .5f;
			else if ( arg == "--strict" )
				strict = true;
			else
				throw std::invalid_argument( "usage: StairPoseTest [--reverse] [--strict] [--at N] [--pause "
											 "ticks] [--turn] [--half] [--side 0..1000]" );
		}
		const bool clean = trial( input );
		std::printf( "Motion limits %s. 3 cm/tick head and hip, .20 cm overlap/support, .50 cm slide, "
					 "6-tick hold per tread, both boots settled 120 ticks. %s\n",
					 clean ? "pass" : "FAIL", strict ? "Strict" : "Diagnostic" );
		return strict && !clean ? 1 : 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "StairPoseTest: %s\n", e.what() );
		return 2;
	}
}
