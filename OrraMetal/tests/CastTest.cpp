// Run from the project root with OrraMetal/{Cast,City,Procession,Mourners,Players,Deep}.cpp and -lz.
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Characters/Locomotion/Approach.hpp"
#include "Game/Characters/Locomotion/Guidance.hpp"
#include "tests/WidowCueTest.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <initializer_list>
#include <numbers>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <unistd.h>
#include <utility>
#include <zlib.h>
#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace orra;
namespace fs = std::filesystem;
namespace {
// Independent post-import inventory. Fingerprint the actual outward
// triangle stream, including positions, original split normals, linear
// pigment and material. A channel count alone cannot detect a swapped
// tooth, sleeve, eye insert or misdirected normal.
void checkArchiveSkin( const Cast& cast ) {
	struct Record {
		unsigned family, channel, triangles;
		uint32_t checksum;
	};
	constexpr Record expected[] = {
		{ 20, 1, 13280, 0xa11db41e }, // hearse/body
		{ 8, 3, 3136, 0x77f7a1fa },	  // mimic/armL
		{ 8, 4, 2632, 0x06b239ef },	  // mimic/armR
		{ 8, 2, 4673, 0x2f600a86 },	  // mimic/head
		{ 11, 3, 1820, 0x0782ca8f },  // penitent/armL
		{ 11, 4, 1568, 0x41329662 },  // penitent/armR
		{ 9, 3, 8313, 0x951313ff },	  // warden/armL
		{ 9, 4, 1568, 0x62c35bc8 },	  // warden/armR
		{ 9, 2, 4673, 0x2c3bc0ca },	  // warden/head

		{ 4, 2, 1140, 0xf0779c11 },	  // crawler/head
		{ 6, 2, 1140, 0x999da2f0 },	  // drowned/head
		{ 3, 2, 1140, 0x98d52a85 },	  // usher/head
		{ 18, 7, 2016, 0x65649529 },  // vale/skirt
		{ 1, 1, 164, 0x05e9be5a },	  // vesper/body
		{ 1, 2, 51756, 0x6c563959 },  // vesper/head
		{ 2, 2, 1140, 0xa5ca6988 },	  // watch/head
		{ 19, 2, 2228, 0x438d5a35 },  // widow/head
		{ 14, 4, 3764, 0xc9ef19e6 },  // plate/armR
		{ 14, 2, 15542, 0x3b977770 }, // plate/head
		{ 12, 4, 3764, 0xc2637d80 },  // sweep/armR
		{ 12, 2, 13854, 0x75206d4b }, // sweep/head
		{ 13, 2, 26321, 0x9dde4200 }, // veil/head
		{ 17, 3, 784, 0x79c2cc3b },	  // gutter/armL
		{ 17, 2, 18793, 0xc670acd5 }, // gutter/head
		{ 16, 3, 3764, 0xc584f513 },  // knell/armL
		{ 16, 4, 3764, 0x6726b5fa },  // knell/armR
		{ 16, 2, 16960, 0x0489a7f4 }, // knell/head
		{ 15, 3, 3764, 0x01abc411 },  // moth/armL
		{ 15, 4, 3764, 0xacd948ce },  // moth/armR
		{ 15, 2, 18793, 0x49e93e57 }, // moth/head
	};
	struct Reading {
		unsigned corners = 0;
		uint32_t checksum = 0;
	};
	Reading readings[21][8]{};
	for ( size_t t = 0; t < cast.mesh.indices.size(); t += 3 ) {
		int family = 0, channel = 0;
		for ( unsigned k = 0; k < 3; ++k ) {
			const auto& v = cast.mesh.vertices.at( cast.mesh.indices[t + k] );
			const int code = v.p.w == 39.f && v.uv.z < 0 ? -int( v.uv.z ) : 0;
			if ( !k ) {
				family = code;
				channel = int( v.uv.w );
			}
			assert( code == family );
			if ( !code )
				continue;
			assert( family > 0 && family < 21 && channel > 0 && channel < 8 );
			assert( v.uv.z == -float( family ) && v.uv.w == float( channel ) );
			assert( v.c.w == 0 && std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .005f );
			auto& read = readings[family][channel];
			++read.corners;
			read.checksum = crc32( read.checksum, reinterpret_cast<const Bytef*>( &v ), 3 * sizeof( V4 ) );
		}
	}
	for ( auto r : expected ) {
		auto& read = readings[r.family][r.channel];
		assert( read.corners == 3 * r.triangles && read.checksum == r.checksum );
		read = {};
	}
	for ( auto& group : readings )
		for ( auto read : group )
			assert( !read.corners );
}

struct Scratch {
	fs::path path;
	Scratch() {
		auto prefix = "orra-cast-" + std::to_string( ::getpid() ) + "-XXXXXX";
		auto name = ( fs::temp_directory_path() / prefix ).string();
		if ( !::mkdtemp( name.data() ) )
			throw std::runtime_error( "Cannot create cast test directory" );
		path = name;
	}
	~Scratch() {
		std::error_code error;
		fs::remove_all( path, error );
	}
};

template <class Error = std::runtime_error, class Test> void reject( Test test ) {
	try {
		test();
	} catch ( const Error& ) {
		return;
	}
	throw std::runtime_error( "Unexpected success" );
}

// These are save addresses, independent of where the actors stand in the world.
constexpr int widowKey = 40 + 200 + ( 70 + 150 ) * 400;
constexpr unsigned widowInstance = 1 + 2 * widowKey;
constexpr V3 chapel = { 39 * City::block, 69 * City::block, 0 };

void guidance( Cast& cast, City& city ) {
	static_assert( std::is_trivially_copyable_v<GuidanceKey> && sizeof( GuidanceKey ) <= 96 );
	static_assert( std::is_trivially_copyable_v<GuidanceText> && sizeof( GuidanceText ) <= 256 );
	const auto before = cast.digest();
	Procession procession;
	auto sign = [&]( V3 feet, bool review = false, bool recording = false ) {
		return guidanceKey( cast, procession, feet, review, recording );
	};
	const V3 goal = Cast::sight( 0 );
	auto offset = [&]( float cm ) { return sign( goal - V3{ cm, 0, 0 } ); };
	assert( offset( 100 ) == offset( 199 ) && offset( 100 ) != offset( 200 ) );
	assert( guidanceText( offset( 100 ) ).view() == "Night Beadle   1 m E" );
	assert( guidanceText( offset( 99 ) ).view() == "Night Beadle   99 cm E" );
	assert( guidanceText( offset( -10 ) ).view() == "Night Beadle   10 cm W" );
	assert( offset( 9 ) == offset( -9 ) && guidanceText( offset( 9 ) ).view() == "Night Beadle" );
	assert( guidanceText( sign( goal, true ) ).view() == "Review    1–7 · places    [ ] · witnesses" );
	reject<std::invalid_argument>( [&] { sign( V3{ NAN, 0, 0 } ); } );
	GuidanceText full;
	full.append( std::string( 191, 'x' ) );
	assert( full.view().size() == 191 && full.c_str()[191] == '\0' );
	reject<std::length_error>( [&] { full.append( "·" ); } );
	reject<std::length_error>( [&] { full.append( 1 ); } );

	// Check opening, closing and repeated frames with no elapsed UI clock.
	cast.setReview( true );
	const V3 p = Cast::sight( Cast::bellWidow );
	city.stream( p );
	cast.step( 0, p, city );
	const auto listen = sign( p, true );
	assert( guidanceText( listen ).view() == "Bell Widow  0/2  ·  Listen" );
	cast.step( .55f, p, city );
	cast.step( .54f, p, city );
	assert( sign( p, true ) == listen );
	cast.step( .02f, p, city );
	const auto reply = sign( p, true );
	assert( reply != listen && guidanceText( reply ).view() == "Bell Widow  0/2  ·  E   Answer" );
	assert( sign( p, true, true ) != reply );
	assert( guidanceText( sign( p, true, true ) ).view() == "REC    Bell Widow  0/2  ·  E   Answer" );
	cast.step( .68f, p, city );
	const auto missed = sign( p, true );
	assert( guidanceText( missed ).view() == "The call repeats" );
	cast.step( .49f, p, city );
	assert( sign( p, true ) == listen && guidanceText( missed ).view() == "The call repeats" );
	cast.step( .61f, p, city );
	assert( cast.interact( p ) );
	assert( guidanceText( sign( p, true ) ).view() == "Bell Widow  1/2  ·  Listen" );

	const V3 outer = Cast::sight( 16 );
	city.stream( outer );
	cast.step( 0, outer, city );
	const auto hem = sign( outer, true );
	const V3 inner = outer + V3{ 400, 0, 0 };
	cast.step( 0, inner, city );
	assert( sign( inner, true ) != hem );
	assert( guidanceText( sign( inner, true ) ).view() == "Mrs. Vale  0/3  ·  Leave the hem" );

	// The apparition takes precedence over a simultaneous witness. Its
	// alternate side and beat change together on a successful answer.
	procession.review( 7 );
	procession.step( 0, V3{} );
	const auto south = sign( p, true );
	assert( guidanceText( south ).view() == "Unfinished Psalm   1/2    South of the echo" );
	const V3 side{ 0, 64, 0 };
	procession.step( 2, side );
	assert( sign( p, true ) == south );
	procession.step( .2f, side );
	assert( guidanceText( sign( p, true ) ).view() == "Unfinished Psalm   1/2    E   Answer" );
	assert( procession.interact( side ) );
	assert( guidanceText( sign( p, true ) ).view() == "Unfinished Psalm   2/2    North of the echo" );
	assert( procession.status() == guidanceText( sign( p, true ) ).view() );
	procession.review( 0 );
	for ( int i = 0; i < 4; ++i )
		procession.step( 3, V3{} );
	assert( guidanceText( sign( p, true ) ).view() == "Jet Cameo   1/1    Echo lost" );
	procession.step( 1.4f, V3{} );
	assert( guidanceText( sign( p, true ) ).view() == "Jet Cameo   1/1    Hold still" );
	cast.setReview( false );
	assert( cast.digest() == before );
}

void widowDeparture( Cast& cast, City& city ) {
	static_assert( Cast::afterimageTicks == 192 );
	constexpr float dt = 1.f / 120;
	const auto before = cast.digest();
	const V3 p = Cast::sight( Cast::bellWidow );
	const V3 stage = p + V3{ 520, 0, 0 };
	const V3 other = p + V3{ 0, 130, 0 };
	city.stream( p );
	auto find = [&]( unsigned instance ) {
		return std::find_if( cast.visible.begin(), cast.visible.end(),
							 [=]( const Actor& a ) { return a.instance == instance; } );
	};
	std::array<uint64_t, Cast::afterimageTicks + 1> history{};
	enum Run { Record, Replay, Warp, Reset };
	for ( auto run : { Record, Replay, Warp, Reset } ) {
		cast.setReview( true );
		for ( int reply = 0; reply < 2; ++reply ) {
			for ( int tick = 0; tick < 140; ++tick )
				cast.step( dt, p, city );
			assert( !cast.afterimage() && cast.awaitingReply( Cast::bellWidow ) );
			assert( !cast.cleared( Cast::bellWidow ) && cast.collide( p, stage, 28 ).x < stage.x );
			if ( !reply )
				assert( cast.interact( p ) && !cast.afterimage() );
		}
		const auto entry = find( widowInstance );
		assert( entry != cast.visible.end() && entry->glow == 1 && entry->bellCue );
		const Actor source = *entry;
		const auto count = cast.visible.size();
		// The player sweep precedes the next Cast::step. An appended
		// Procession contact must survive removal of the gallery body.
		cast.AddApparition( other, 22, 150 );
		const V3 blocked = cast.collide( p, other, 28 );
		assert( blocked.y < other.y && cast.interact( p ) );
		assert( cast.cleared( Cast::bellWidow ) && !cast.dirty() && !cast.interact( p ) );
		assert( simd_all( cast.collide( p, stage, 28 ) == stage ) );
		assert( simd_all( cast.collide( p, other, 28 ) == blocked ) );
		assert( cast.visible.size() + 1 == count && find( widowInstance ) == cast.visible.end() );
		const auto neighbour = find( widowInstance - 2 );
		assert( neighbour != cast.visible.end() && neighbour->name == source.name &&
				neighbour->start == source.start && neighbour->count == source.count );
		assert( cast.afterimage() && cast.afterimage()->elapsed == 0 );
		for ( int tick = 0; tick <= Cast::afterimageTicks; ++tick ) {
			if ( tick )
				cast.step( dt, p, city );
			if ( run == Reset && tick == 1 )
				break;
			// At tick 17 leave the draw radius and return at the same
			// instant. Only the transient should differ until expiry.
			if ( run == Warp && tick == 17 ) {
				const V3 far = p + V3{ 0, 4200, 0 };
				city.stream( far );
				cast.step( 0, far, city );
				city.stream( p );
				cast.step( 0, p, city );
			}
			const bool culled = run == Warp && tick >= 17 && tick < Cast::afterimageTicks;
			const auto* image = cast.afterimage();
			if ( tick == Cast::afterimageTicks || culled )
				assert( !image );
			else {
				assert( image && std::abs( image->elapsed - tick / 192.f ) < 1e-6f );
				const auto& a = image->actor;
				assert( a.instance == widowInstance && a.start == source.start && a.count == source.count );
				assert( simd_all( a.pos == source.pos ) && a.yaw == source.yaw && a.name == source.name &&
						a.bellCue && a.glow == 0 );
			}
			assert( cast.cleared( Cast::bellWidow ) && find( widowInstance ) == cast.visible.end() );
			if ( run == Record )
				history[tick] = cast.digest();
			else if ( ( cast.digest() != history[tick] ) != culled ) {
				std::fprintf( stderr, "Unexpected Widow replay digest in run %d at departure tick %d\n",
							  int( run ), tick );
				assert( false );
			}
		}
		cast.setReview( false );
		assert( !cast.afterimage() && cast.digest() == before && !cast.cleared( Cast::bellWidow ) );
	}
}

void complete( Cast& cast, City& city, int site ) {
	V3 p = Cast::sight( site );
	int answers = 0;
	for ( int frame = 0; frame < 60 * 22 && !cast.cleared( site ); ++frame ) {
		auto prompt = cast.status();
		auto old = p;
		if ( prompt.find( "Enter the hem" ) != std::string::npos )
			p.x += 4;
		if ( prompt.find( "Leave the hem" ) != std::string::npos )
			p.x -= 4;
		if ( prompt.find( "marked stone" ) != std::string::npos )
			p.y += ( answers % 2 ? -4 : 4 );
		if ( prompt.find( "rails" ) != std::string::npos )
			p.y += 4;
		if ( prompt.find( "left bell" ) != std::string::npos )
			p.y -= 4;
		if ( prompt.find( "right bell" ) != std::string::npos )
			p.y += 4;
		p = cast.collide( old, city.collide( old, p, 20 ), 20 );
		cast.step( 1.f / 60, p, city );
		if ( cast.status().find( "Answer" ) != std::string::npos ) {
			assert( cast.interact( p ) );
			++answers;
			assert( bool( cast.afterimage() ) == ( site == Cast::bellWidow && answers == 2 ) );
			assert( !cast.interact( p ) );
			assert( cast.dirty() == cast.cleared( site ) );
		}
	}
	assert( cast.cleared( site ) && answers > 0 );
	if ( site == Cast::bellWidow )
		assert( answers == 2 );
	if ( site >= 16 )
		assert( answers == ( site == 19 ? 4 : 3 ) );
	cast.step( .01f, p, city );
	for ( const auto& a : cast.visible ) {
		// A separate street witness at (39,70) shares her model and name.
		if ( site == Cast::bellWidow )
			assert( a.instance != widowInstance );
		else
			assert( a.name != Cast::title( site ) );
		if ( site == 19 )
			assert( a.name != "Edmund Vesper" && a.name != "The Understudy" );
	}
}

std::string readFile( const fs::path& path ) {
	std::ifstream in( path, std::ios::binary );
	assert( in );
	return { std::istreambuf_iterator<char>( in ), {} };
}

// Independent interpretation of the labels displayed by Runtime.
constexpr float diagonal = .70710678f;
constexpr V2 compass[] = { { 1, 0 },  { diagonal, diagonal },	{ 0, 1 },  { -diagonal, diagonal },
						   { -1, 0 }, { -diagonal, -diagonal }, { 0, -1 }, { diagonal, -diagonal } };

void westDoor() {
	for ( int i = 0; i < 8; ++i )
		assert( approachHeading( compass[i] ) == i );
	assert( approachHeading( V2{ 1, .41f } ) == 0 && approachHeading( V2{ 1, .42f } ) == 1 );
	assert( approachHeading( V2{ 1, -.41f } ) == 0 && approachHeading( V2{ 1, -.42f } ) == 7 );
	const V3 junction = chapel + V3{ 0, 5000, 0 };
	// From the old reversal at x=65 out to the last clear centimetre
	// alongside the chapel. Never turn an exterior exit back inside.
	for ( float x : { 0.f, 64.f, 65.f, 66.f, 400.f, 800.f, 1000.f, 1012.f } ) {
		for ( int y = 1500; y < 4980; y += 10 ) {
			const V3 p = chapel + V3{ x, float( y ), 0 };
			const auto out = nextApproach( 6, p );
			assert( simd_all( out.point == junction ) );
			const auto step = compass[approachHeading( out.point.xy - p.xy )];
			assert( step.x <= 0 && step.y >= 0 );
			if ( std::abs( y - 2500 ) > 65 ) {
				const auto in = nextApproach( 5, p );
				assert( simd_all( in.point == ( chapel + V3{ 0, 2500, 0 } ) ) );
			}
		}
	}
	// The open leaves bound a clear span of 304 cm for a 28 cm radius.
	for ( int x = 1013; x <= 1328; x += 5 )
		for ( int y = 2348; y <= 2652; y += 4 ) {
			const V3 p = chapel + V3{ float( x ), float( y ), 0 };
			const auto out = nextApproach( 6, p );
			assert( approachHeading( out.point.xy - p.xy ) == 4 );
		}
}

// Keep the exact 4 cm reference sweep. For compass trials hold only the
// displayed direction between refreshes, without snapping at corners.
void trace( Cast& cast, City& city, V3 p, V3 end, bool leaving, float speed, int ticksPerSign ) {
	const int next = cast.objective();
	city.stream( p );
	cast.step( 0, p, city );
	std::vector<V3> turns;
	const int change = int( end.z - p.z );
	int rises = 0, drops = 0;
	V2 direction{};
	for ( int tick = 0; tick < 18000; ++tick ) {
		const auto hint = nextApproach( next, p );
		const V2 delta = hint.point.xy - p.xy;
		const float distance = simd_length( delta );
		const float tolerance = ticksPerSign ? 10.f : 0.f;
		if ( leaving ? distance > 10000 : simd_distance( p, end ) <= tolerance ) {
			assert( city.canStand( p ) && simd_distance( p, end ) <= ( leaving ? 75 : tolerance ) );
			assert( ( rises - drops ) * 16 == change && !( rises && drops ) );
			return;
		}
		assert( hint.label && *hint.label && distance > 0 && distance < 6000 );
		if ( turns.empty() || simd_any( turns.back() != hint.point ) ) {
			for ( const auto& prior : turns )
				assert( simd_any( prior != hint.point ) );
			turns.push_back( hint.point );
		}
		V3 desired = p;
		if ( ticksPerSign ) {
			if ( tick % ticksPerSign == 0 )
				direction = compass[approachHeading( delta )];
			desired.xy += direction * ( speed / 120 );
		} else if ( distance <= 4 )
			desired.xy = hint.point.xy;
		else
			desired.xy += delta * ( 4.f / distance );
		V3 q = city.collide( p, cast.collide( p, desired, 28 ), 28 );
		q.z = city.floor( q );
		if ( simd_any( q.xy != desired.xy ) || q.z != city.landingFloor( p, q.xy ) ||
			 std::abs( q.z - p.z ) > 16 ) {
			std::fprintf( stderr, "Mark %d, %s, %.0f cm/s, sign every %d ticks, tick %d, at %.2f %.2f %.2f\n",
						  next, hint.label, speed, ticksPerSign, tick, p.x, p.y, p.z );
			assert( false && "Blocked local route or invalid support" );
		}
		rises += q.z > p.z;
		drops += q.z < p.z;
		p = q;
		city.stream( p );
		// Only the reference run credits campaign time.
		cast.step( ticksPerSign ? 0.f : 1.f / 120, p, city );
	}
	assert( false && "Local waypoint route did not terminate" );
}

void follow( Cast& cast, City& city, V3 p, V3 end, bool leaving ) {
	for ( float speed : { 118.f, 540.f } )
		for ( int ticksPerSign : { 2, 4 } )
			trace( cast, city, p, end, leaving, speed, ticksPerSign );
	trace( cast, city, p, end, leaving, 480.f, 0 );
}

// Cross the actual west door, nave and stair with the live sweep order.
// Targets check arrival. Only the support probe can change the height.
void gallery( Cast& cast, City& city, const fs::path& path, std::set<std::string>& names ) {
	V3 p = chapel + V3{ 800, 2500, 0 };
	city.stream( p );
	cast.step( 0, p, city );
	auto walk = [&]( V3 local ) {
		const V3 goal = chapel + local;
		const V2 start = p.xy;
		const int steps = int( std::ceil( simd_distance( goal.xy, start ) / 4 ) );
		for ( int i = 1; i <= steps; ++i ) {
			V3 next = p;
			next.xy = start + ( goal.xy - start ) * ( float( i ) / steps );
			V3 feet = city.collide( p, cast.collide( p, next, 28 ), 28 );
			assert( simd_all( feet.xy == next.xy ) );
			feet.z = city.floor( feet );
			assert( feet.z == city.landingFloor( p, feet.xy ) && std::abs( p.z - feet.z ) <= 16 );
			p = feet;
			city.stream( p );
			cast.step( 1.f / 120, p, city );
		}
		assert( simd_all( p == goal ) && city.canStand( p ) );
	};
	Procession procession;
	Recovery effort;
	effort.burst = .625f;
	effort.paths.back().rapidFatigued = .25;
	auto resume = [&]( bool cleared ) {
		const auto digest = cast.digest();
		cast.save( path.string(), &procession, TravelState{ p, .25f }, &effort );
		assert( cast.digest() == digest && bool( cast.afterimage() ) == cleared );
		// Reject an incomplete ORCP 5 restore without consuming the departure.
		reject( [&] { cast.restore( path.string() ); } );
		assert( cast.digest() == digest && bool( cast.afterimage() ) == cleared );
		const auto bytes = readFile( path );
		assert( bytes.at( 4 ) == 5 );
		assert( bool( bytes.at( 16 + widowKey / 8 ) & ( 1 << ( widowKey % 8 ) ) ) == cleared );
		assert( !( bytes.at( 16 + ( widowKey - 1 ) / 8 ) & ( 1 << ( ( widowKey - 1 ) % 8 ) ) ) );
		std::optional<Recovery> restored;
		const auto travel = cast.restore( path.string(), &procession, &restored );
		assert( travel && simd_all( travel->positionCm == p ) && travel->yawRadians == .25f );
		assert( restored == effort && cast.cleared( Cast::bellWidow ) == cleared );
		assert( cast.objective() == ( cleared ? 6 : Cast::bellWidow ) && city.canStand( p ) );
		cast.step( 0, p, city );
		assert( !cast.afterimage() );
	};
	walk( V3{ 3500, 2500, 0 } );
	walk( V3{ 3500, 3370, 0 } );
	assert( city.ceiling( p ) == 356 );
	for ( V3 below : { p, p + V3{ 0, 0, 172 } } ) {
		cast.step( .55f, below, city );
		cast.step( .55f, below, city );
		assert( cast.status().empty() && !cast.interact( below ) );
	}
	walk( V3{ 3500, 2500, 0 } );
	walk( V3{ 1400, 2500, 0 } );
	walk( V3{ 1400, 3370, 0 } );
	walk( V3{ 1944, 3370, 208 } );
	resume( false );
	walk( V3{ 2448, 3370, 384 } );
	assert( cast.status().empty() );
	walk( V3{ 2452, 3370, 384 } );
	assert( cast.status().find( "Bell Widow" ) != std::string::npos );
	walk( V3{ 2980, 3370, 384 } );
	assert( simd_all( p == Cast::sight( Cast::bellWidow ) ) );
	const V3 centre = chapel + V3{ 3500, 3370, 384 };
	auto actor = std::find_if( cast.visible.begin(), cast.visible.end(),
							   []( const Actor& a ) { return a.instance == widowInstance; } );
	assert( actor != cast.visible.end() && actor->name == "Bell Widow" &&
			simd_all( actor->pos.xy == centre.xy ) );
	assert( actor->yaw == std::numbers::pi_v<float> && actor->count && actor->count % 3 == 0 &&
			actor->start + actor->count <= cast.mesh.indices.size() );
	names.emplace( actor->name );
	// The resting mesh faces west. Check its actual extent against the
	// unobstructed floor between the organ, north wall and balcony rails.
	V3 low{ 1e6f, 1e6f, 1e6f }, high = -low;
	for ( unsigned i = 0; i < actor->count; ++i ) {
		const auto& v = cast.mesh.vertices[cast.mesh.indices[actor->start + i]];
		const V3 xyz = actor->pos - chapel + v.p.xyz * V3{ -1, -1, 1 };
		low = simd_min( low, xyz );
		high = simd_max( high, xyz );
	}
	printf( "Resting Bell Widow, chapel local cm [%.3f, %.3f, %.3f] to [%.3f, %.3f, %.3f]\n", low.x, low.y,
			low.z, high.x, high.y, high.z );
	assert( std::abs( low.z - 384 ) < .01f && high.z < 952 );
	assert( low.x > 3160 && high.x < 3832 && low.y > 3010 && high.y < 3710 );
	const auto contact = cast.collide( p, centre, 28 );
	assert( contact.x > p.x && contact.x < centre.x && city.canStand( contact ) );
	complete( cast, city, Cast::bellWidow );
	const auto reply = guidanceKey( cast, procession, p, false, false );
	assert( guidanceText( reply ).view() == "Bell Widow  ·  Silenced   ·   Down choir stair W" );
	assert( guidanceKey( cast, procession, p - V3{ 125, 0, 0 }, false, false ) == reply );
	const auto street = guidanceKey( cast, procession, chapel + V3{ 800, 3400, 0 }, false, false );
	assert( street != reply &&
			guidanceText( street ).view() == "Bell Widow  ·  Silenced   ·   Street junction SW" );
	resume( true );
	assert( guidanceText( reply ).view() == "Bell Widow  ·  Silenced   ·   Down choir stair W" );
	assert( guidanceText( guidanceKey( cast, procession, p, false, false ) ).view() ==
			"False Coffin   ·   Down choir stair   15 m W" );
	assert( simd_all( cast.collide( p, centre, 28 ) == centre ) );
	assert( std::any_of( cast.visible.begin(), cast.visible.end(), []( const Actor& a ) {
		return a.instance == widowInstance - 2 && a.name == "Bell Widow";
	} ) );
	const V3 junction = chapel + V3{ 0, 5000, 0 };
	trace( cast, city, chapel + V3{ 800, 3400, 0 }, junction, true, 540.f, 4 );
	trace( cast, city, chapel + V3{ 2980, 3370, 0 }, junction, true, 540.f, 4 );
	follow( cast, city, p, junction, true );
}

void writeFile( const fs::path& path, const std::string& data ) {
	std::ofstream out( path, std::ios::binary );
	out.write( data.data(), data.size() );
	out.close();
	assert( out );
}
void fixChecksum( std::string& bytes ) {
	const auto sum = crc32( 0, reinterpret_cast<const Bytef*>( bytes.data() ), bytes.size() - 4 );
	for ( int j = 0; j < 4; ++j )
		bytes[bytes.size() - 4 + j] = char( sum >> ( 8 * j ) );
}
// Spell out the file representation independently of SIMD padding and the
// implementation's pack/unpack routines.
void writeTravel( std::string& bytes, const TravelState& travel ) {
	size_t offset = 45016;
	const auto p = travel.positionCm;
	for ( float f : { p.x, p.y, p.z, travel.yawRadians } ) {
		const auto bits = std::bit_cast<uint32_t>( f );
		for ( int j = 0; j < 4; ++j )
			bytes.at( offset++ ) = char( bits >> ( j * 8 ) );
	}
}
// Distinct little-endian sentinels in every field, including the low bits
// of double-precision state. Pin the byte order separately from round trips.
template <class UInt> void writeWord( std::string& bytes, size_t start, UInt bits ) {
	for ( size_t i = 0; i < sizeof( UInt ); ++i )
		bytes.at( start + i ) = char( bits >> ( 8 * i ) );
}

// ORCP 7 keeps the entire injury block, including zero slots when only a
// status is active. Pin the vitality layout independently of visit().
constexpr size_t vitalsAt = 51856, statusAt = vitalsAt + 4 * 4;
std::string vitalityBytes( const std::string& prior, uint32_t life, uint32_t poisonTicks ) {
	auto bytes = prior.substr( 0, prior.size() - 4 );
	bytes.resize( 51892 );
	bytes[4] = 7;
	writeWord( bytes, vitalsAt, life );
	writeWord( bytes, statusAt, poisonTicks );
	fixChecksum( bytes );
	return bytes;
}

void vitality( Cast& cast, Procession& procession, const fs::path& file, const TravelState& travel,
			   const Recovery& prior ) {
	const auto original = readFile( file );
	// Life alone, a status at full life, and both at once.
	for ( const auto& [life, ticks] :
		  { std::pair{ 8000u, 0u }, std::pair{ 10000u, 120u }, std::pair{ 8000u, 120u } } ) {
		auto state = prior;
		state.damage.vitals.life = life;
		state.damage.vitals.remaining[0] = ticks;
		const auto expected = vitalityBytes( original, life, ticks );
		cast.save( file.string(), &procession, travel, &state );
		assert( readFile( file ) == expected );
		std::optional<Recovery> loaded;
		const auto where = cast.restore( file.string(), &procession, &loaded );
		assert( where && loaded == state );
		cast.save( file.string(), &procession, where, &*loaded );
		state.damage.vitals.life = 10001;
		reject( [&] { cast.save( file.string(), &procession, where, &state ); } );
		assert( readFile( file ) == expected );
	}
	// Mid-interval progress must survive a save between two local events.
	auto state = prior;
	state.damage.vitals.remaining[0] = 120;
	// Isolate the phase from the byte-pinned v6 physical rows. Advancing
	// those rows would change their shock and inhibition before the save.
	impact::Record clock;
	clock.vitals = state.damage.vitals;
	impact::Injuries timing( clock );
	timing.advance( 1.f / 240.f );
	state.damage.residual = timing.snapshot().residual;
	assert( state.damage.residual == 32768 );
	impact::Injuries reference( state.damage );
	cast.save( file.string(), &procession, travel, &state );
	auto bytes = vitalityBytes( original, 10000, 120 );
	bytes.resize( 51896 );
	bytes[4] = 8;
	writeWord( bytes, 51888, 32768 );
	fixChecksum( bytes );
	assert( readFile( file ) == bytes );
	std::optional<Recovery> loaded;
	auto where = cast.restore( file.string(), &procession, &loaded );
	assert( where && loaded == state );
	impact::Injuries resumed( loaded->damage );
	reference.advance( 1.f / 240.f );
	resumed.advance( 1.f / 240.f );
	assert( resumed.snapshot() == reference.snapshot() && resumed.vitals().life == 9998 );
	for ( auto phase : { 0u, 65536u, UINT32_MAX } ) {
		writeWord( bytes, 51888, phase );
		fixChecksum( bytes );
		writeFile( file, bytes );
		reject( [&] { cast.restore( file.string(), &procession, &loaded ); } );
		assert( loaded == state );
	}
	cast.save( file.string(), &procession, travel, &prior );
	assert( readFile( file ) == original );
}

// ORCP 6 uses the injury slot indices, even when only the final mark
// remains. Pin flag bits, tag numbers, XYZ order and tail padding separately
// from the reader. Part 20 has functional loss with no remaining mark.
constexpr size_t partsAt = 50512, marksAt = partsAt + 24 * 32, lastMark = marksAt + 11 * 48;
std::string injuries( Cast& cast, Procession& procession, const fs::path& file, const TravelState& travel,
					  const Recovery& healthy ) {
	auto state = healthy;
	auto& damage = state.damage;
	damage.parts[18] = { .11f, .12f, .73f, .14f, .15f, .16f, 0, true, false };
	damage.parts[20] = { .21f, .22f, .23f, .94f, .25f, .26f, .27f, true, true };
	damage.surface.back() = { { { -3.25f, -24.5f, 103.75f }, { .36f, -.48f, .8f }, 18 },
							  impact::Change::Tear,
							  impact::Medium::Textile,
							  impact::Debris::Thread,
							  2.5f,
							  4.125f,
							  .81f,
							  1800.f,
							  -.38f };
	const auto v5 = readFile( file );
	vitality( cast, procession, file, travel, healthy );
	auto v6 = v5.substr( 0, partsAt );
	v6.resize( 51860 );
	v6[4] = 6;
	auto floats = [&]( size_t at, std::initializer_list<float> values ) {
		for ( auto x : values ) {
			writeWord( v6, at, std::bit_cast<uint32_t>( x ) );
			at += 4;
		}
	};
	floats( partsAt + 18 * 32, { .11f, .12f, .73f, .14f, .15f, .16f, 0 } );
	writeWord( v6, partsAt + 18 * 32 + 28, 1u );
	floats( partsAt + 20 * 32, { .21f, .22f, .23f, .94f, .25f, .26f, .27f } );
	writeWord( v6, partsAt + 20 * 32 + 28, 3u );
	writeWord( v6, lastMark, 0x02010312u );
	floats( lastMark + 4, { -3.25f, -24.5f, 103.75f, .36f, -.48f, .8f, 2.5f, 4.125f, .81f, 1800.f, -.38f } );
	fixChecksum( v6 );
	cast.save( file.string(), &procession, travel, &state );
	assert( readFile( file ) == v6 );
	vitality( cast, procession, file, travel, state );
	std::optional<Recovery> loaded;
	reject( [&] { cast.restore( file.string(), &procession ); } );
	reject( [&] { cast.restore( file.string(), nullptr, &loaded ); } );
	reject( [&] { cast.save( file.string(), &procession, travel ); } );
	const auto where = cast.restore( file.string(), &procession, &loaded );
	assert( where && loaded == state );
	cast.save( file.string(), &procession, where, &*loaded );
	damage.parts[21].strain = .3f;
	reject( [&] { cast.save( file.string(), &procession, where, &state ); } );
	damage.parts[21] = {};
	damage.surface.front().site.part = 255;
	reject( [&] { cast.save( file.string(), &procession, where, &state ); } );
	assert( readFile( file ) == v6 );
	cast.save( file.string(), &procession, where, &healthy );
	cast.restore( file.string(), &procession, &loaded );
	assert( readFile( file ) == v5 && loaded == healthy );
	return v6;
}

void invalidInjuries( const std::string& v6, auto rejectFile ) {
	auto corrupt = [&]( size_t at, uint32_t bits ) {
		auto bytes = v6;
		writeWord( bytes, at, bits );
		rejectFile( bytes );
	};
	corrupt( 4, 5u );
	corrupt( partsAt, std::bit_cast<uint32_t>( float( NAN ) ) );
	corrupt( partsAt + 18 * 32 + 24, std::bit_cast<uint32_t>( .5f ) ); // separation without detachment
	corrupt( partsAt + 20 * 32 + 28, 2u );							   // detached yet enabled
	corrupt( partsAt + 20 * 32 + 28, 0x80000003u );					   // unknown flags
	corrupt( partsAt + 21 * 32, std::bit_cast<uint32_t>( .25f ) );	   // reserved site
	corrupt( marksAt, 255u );										   // stale inactive slot
	corrupt( lastMark, 0x02010311u );								   // no condition on this part
	corrupt( lastMark, 0x02010318u );								   // outside the array
	for ( int shift : { 8, 16, 24 } )
		corrupt( lastMark, 0x02010312u | ( 255u << shift ) );
	corrupt( lastMark + 4, std::bit_cast<uint32_t>( float( INFINITY ) ) );
	corrupt( lastMark + 16, 0u ); // non-unit normal
	corrupt( lastMark + 28, 0u ); // zero width
	corrupt( lastMark + 40, std::bit_cast<uint32_t>( 1801.f ) );
	corrupt( lastMark + 44, std::bit_cast<uint32_t>( 8.f ) );
	auto bytes = v6;
	bytes[lastMark + 44] ^= 1;
	rejectFile( bytes, false );
	rejectFile( v6.substr( 0, v6.size() - 1 ) );
	bytes.assign( v6, 0, partsAt );
	bytes.resize( v6.size() );
	rejectFile( bytes ); // empty records use version 5

	rejectFile( vitalityBytes( v6, 10000, 0 ) ); // injuries alone use version 6
	rejectFile( vitalityBytes( v6, 10001, 120 ) );
	const auto v7 = vitalityBytes( v6, 8000, 120 );
	for ( int i = 0; i < 4; ++i ) {
		bytes = v7;
		writeWord( bytes, statusAt + i * 4, UINT32_MAX );
		rejectFile( bytes );
	}
	bytes = v7;
	bytes[statusAt] ^= 1;
	rejectFile( bytes, false );
	rejectFile( v7.substr( 0, v7.size() - 1 ) );
	bytes = v7;
	bytes[4] = 6;
	rejectFile( bytes );
	bytes = v7;
	writeWord( bytes, partsAt + 21 * 32, std::bit_cast<uint32_t>( .25f ) );
	rejectFile( bytes ); // version 7 still validates the reserved injury slots
}

void accrue( Cast& cast, City& city, int seconds );
void recovery( Cast& cast, City& city, const fs::path& empty, const fs::path& current,
			   const TravelState& sample ) {
	const auto folder = empty.parent_path();
	const auto broken = folder / "recovery-corrupt.orcp";
	Procession procession;
	std::optional<Recovery> restored;
	for ( const auto& old : { folder / "missing.orcp", folder / "legacy.orcp", empty, current } ) {
		restored.emplace();
		const auto travel = cast.restore( old.string(), &procession, &restored );
		assert( !restored && bool( travel ) == ( old == current ) );
	}
	const auto before = cast.digest();
	const auto victories = procession.CampaignVictories();
	assert( victories.count() == 2 && cast.objective() == 1 );
	const auto v4 = readFile( current );
	assert( v4.size() == 45036 && v4[4] == 4 );
	std::string v5 = v4;
	v5.resize( 50516 );
	v5[4] = 5;
	constexpr size_t start = 45032, slow = start + 18 * 4, paths = slow + 4 * 8;
	size_t offset = start;
	Recovery state;
	int index = 0;
	for ( auto f : { &state.burst, &state.legs, &state.form, &state.oxygen, &state.lactate, &state.warmth,
					 &state.breath, &state.burstDebt, &state.localLeg, &state.localCore, &state.localArm,
					 &state.legCue, &state.balanceCue, &state.heartReserve, &state.glycolytic, &state.pulse,
					 &state.refillDelay, &state.skinFlush } ) {
		*f = ++index / 32.f;
		writeWord( v5, offset, std::bit_cast<uint32_t>( *f ) );
		offset += 4;
	}
	assert( offset == slow );
	auto put = [&]( double& x ) {
		x = std::nextafter( ++index / 4096., 1. );
		writeWord( v5, offset, std::bit_cast<uint64_t>( x ) );
		offset += 8;
	};
	for ( auto f : { &state.fuelUsed, &state.neuralLoad, &state.thermalLoad, &state.recoveryOxygen } )
		put( *f );
	assert( offset == paths );
	for ( auto& p : state.paths )
		for ( auto f : { &p.rapidActive, &p.rapidFatigued, &p.enduringActive, &p.enduringFatigued, &p.loss,
						 &p.restSeconds } )
			put( *f );
	assert( offset == v5.size() - 4 );
	fixChecksum( v5 );
	cast.save( current.string(), &procession, sample, &state );
	assert( readFile( current ) == v5 );
	cast.restore( empty.string(), &procession );
	const auto position = cast.restore( current.string(), &procession, &restored );
	assert( position && simd_equal( position->positionCm, sample.positionCm ) &&
			position->yawRadians == sample.yawRadians && restored == state );
	assert( cast.digest() == before && procession.CampaignVictories() == victories );
	cast.save( current.string(), &procession, position, &*restored );
	reject( [&] { cast.save( current.string() ); } );
	reject( [&] { cast.save( current.string(), &procession ); } );
	reject( [&] { cast.save( current.string(), &procession, sample ); } );
	reject( [&] { cast.save( current.string(), &procession, std::nullopt, &state ); } );
	reject( [&] { cast.save( current.string(), nullptr, sample, &state ); } );

	const auto v6 = injuries( cast, procession, current, sample, state );

	// The last binary64 second value that still encodes below 2^63 us
	// rounds to 2^63 - 2048 us. The next second of play must fail to save.
	constexpr uint64_t ceiling = uint64_t{ 1 } << 63;
	Recovery sentinel;
	sentinel.refillDelay = .70f;
	sentinel.paths.back() = { .125, .875, .25, .75, .30, 1800.5 };
	cast.save( broken.string(), &procession, sample, &sentinel );
	auto limit = readFile( broken );
	writeWord( limit, 8, ceiling - 2048 );
	fixChecksum( limit );
	writeFile( broken, limit );
	const auto atLimit = cast.restore( broken.string(), &procession, &restored );
	assert( atLimit && restored == sentinel );
	cast.save( broken.string(), &procession, atLimit, &*restored );
	assert( readFile( broken ) == limit );
	city.stream( V3{ 1820, 0, 0 } );
	cast.step( 0, { 1820, 0, 0 }, city );
	cast.step( 1, { 1980, 0, 0 }, city );
	reject( [&] { cast.save( broken.string(), &procession, atLimit, &*restored ); } );
	assert( readFile( broken ) == limit );

	// Repair the checksum after editing a value so validation has to catch
	// it. Neither a broken physiology field nor a later ledger error may
	// replace any part of an already running campaign.
	cast.restore( empty.string(), &procession );
	accrue( cast, city, 60 );
	assert( cast.dirty() );
	procession.review( 4 );
	const auto prior = procession.Snapshot();
	const auto digest = cast.digest();
	auto unchanged = [&] {
		assert( restored == sentinel && cast.dirty() && cast.digest() == digest &&
				procession.Snapshot() == prior && procession.CampaignVictories().none() );
	};
	reject( [&] { cast.restore( current.string(), &procession ); } );
	unchanged();
	reject( [&] { cast.restore( current.string(), nullptr, &restored ); } );
	unchanged();
	auto rejectFile = [&]( std::string bytes, bool repair = true ) {
		if ( repair )
			fixChecksum( bytes );
		writeFile( broken, bytes );
		reject( [&] { cast.restore( broken.string(), &procession, &restored ); } );
		unchanged();
	};
	invalidInjuries( v6, rejectFile );
	for ( uint64_t micros : { ( uint64_t{ 1 } << 53 ) + 1, ceiling - 1024, ceiling - 1, ceiling } ) {
		auto bytes = v5;
		writeWord( bytes, 8, micros );
		rejectFile( bytes );
	}
	auto bad = v5;
	bad[paths + 19] ^= 1;
	rejectFile( bad, false );
	bad = v5;
	bad[4] = 4;
	rejectFile( bad );
	rejectFile( v5.substr( 0, v5.size() - 1 ) );
	bad = v5;
	bad[15016 + 15000 + ( 200 + 150 * 400 ) / 8] |= 1; // impossible sewer victory
	rejectFile( bad );
	for ( float value : { float( NAN ), float( INFINITY ), -1.f, 1.01f } ) {
		bad = v5;
		writeWord( bad, start + 7 * 4, std::bit_cast<uint32_t>( value ) );
		rejectFile( bad );
		auto invalid = state;
		invalid.burstDebt = value;
		reject( [&] { cast.save( current.string(), &procession, sample, &invalid ); } );
	}
	bad = v5;
	writeWord( bad, start + 16 * 4, std::bit_cast<uint32_t>( .71f ) );
	rejectFile( bad );
	auto rejectDouble = [&]( size_t at, double value ) {
		auto bytes = v5;
		writeWord( bytes, at, std::bit_cast<uint64_t>( value ) );
		rejectFile( bytes );
	};
	rejectDouble( slow, NAN );
	rejectDouble( slow + 24, 1.01 );
	rejectDouble( paths, 1. );		// rapid cohort exceeds unity
	rejectDouble( paths + 16, 1. ); // enduring cohort exceeds unity
	rejectDouble( paths + 32, .301 );
	rejectDouble( v5.size() - 12, -1. );
	rejectDouble( v5.size() - 12, INFINITY );
	assert( readFile( current ) == v5 );
	cast.restore( empty.string(), &procession );
}
void campaign( Cast& cast, City& city, const fs::path& empty ) {
	const auto folder = empty.parent_path();
	const auto legacy = folder / "legacy.orcp", current = folder / "combined.orcp",
			   broken = folder / "broken.orcp";
	constexpr int first = 200 + 150 * 400;
	// Independent v2 fixture, with one cleared story crossing and one second of play.
	std::string v2( 15020, 0 );
	v2.replace( 0, 5, "ORCP\2" );
	v2[8] = 0x40;
	v2[9] = 0x42;
	v2[10] = 0x0f;
	v2[16 + first / 8] = 1;
	fixChecksum( v2 );
	writeFile( legacy, v2 );
	Procession procession;
	Procession::VictoryBits wins;
	// Street and sewer keys won through the live rules in ProcessionTest.
	wins.set( 64196 ).set( 181396 );
	procession.RestoreCampaignVictories( wins );
	assert( !cast.restore( legacy.string(), &procession ) );
	assert( cast.objective() == 1 && cast.activeSeconds() == 1 && procession.CampaignVictories().none() );
	assert( readFile( legacy ) == v2 );
	const auto one = cast.digest();

	// Pin the digest to both ledger and clock independently. No call is active.
	auto changed = v2;
	changed[16 + first / 8] = 0;
	fixChecksum( changed );
	writeFile( broken, changed );
	cast.restore( broken.string() );
	assert( cast.digest() != one && cast.activeSeconds() == 1 );
	changed = v2;
	++changed[8]; // a single microsecond
	fixChecksum( changed );
	writeFile( broken, changed );
	cast.restore( broken.string() );
	assert( cast.digest() != one && cast.objective() == 1 );
	cast.save( current.string(), &procession );
	assert( readFile( current ).compare( 8, 8, changed, 8, 8 ) == 0 );
	cast.restore( legacy.string(), &procession );
	assert( cast.digest() == one );

	procession.RestoreCampaignVictories( wins );
	cast.save( current.string(), &procession );
	auto v3 = readFile( current );
	assert( v3.size() == 45020 && v3[4] == 3 );
	assert( v3.compare( 8, 15008, v2, 8, 15008 ) == 0 );
	assert( v3[15016 + 64196 / 8] == 16 && v3[15016 + 181396 / 8] == 16 );
	reject( [&] { cast.save( current.string() ); } );
	reject( [&] { cast.restore( current.string() ); } );
	assert( readFile( current ) == v3 );
	cast.restore( legacy.string(), &procession );
	assert( !cast.restore( current.string(), &procession ) );
	assert( cast.digest() == one && procession.CampaignVictories() == wins && procession.victories() == 2 );

	// Upgrade the v3 file in place. Preserve both ledgers, the clock, the
	// root at each level and the body angle, including the wrap boundaries.
	constexpr float pi = std::numbers::pi_v<float>;
	constexpr TravelState samples[] = { { { -750000.0625f, 550000.f, 0 }, -pi }, { { 2690, 3370, 384 }, pi },
										{ { 2690, 3370, 0 }, -1.75f },			 { { 532, 720, -32 }, 0 },
										{ { 1680, 720, -512 }, -.125f },		 { { 2300, 912, -544 }, .33f },
										{ { 2300, 2500, -1024 }, 2.5f } };
	auto v4 = v3;
	v4.resize( 45036 );
	v4[4] = 4;
	for ( const auto& sample : samples ) {
		cast.save( current.string(), &procession, sample );
		writeTravel( v4, sample );
		fixChecksum( v4 );
		assert( readFile( current ) == v4 && !cast.dirty() );
		assert( !cast.restore( empty.string(), &procession ) );
		const auto travel = cast.restore( current.string(), &procession );
		assert( travel && simd_all( travel->positionCm == sample.positionCm ) &&
				travel->yawRadians == sample.yawRadians );
		assert( cast.digest() == one && procession.CampaignVictories() == wins && !cast.dirty() );
	}
	reject( [&] { cast.save( current.string(), &procession ); } );
	reject( [&] { cast.save( current.string(), nullptr, samples[0] ); } );
	reject( [&] { cast.restore( current.string() ); } );
	assert( readFile( current ) == v4 );

	// Start with a different state on both sides so partial installs cannot
	// hide behind equality with the saved data.
	cast.restore( empty.string(), &procession );
	procession.review( 4 );
	const auto before = cast.digest();
	const auto prior = procession.Snapshot();
	auto rejectBoth = [&]( std::string data, bool repair ) {
		if ( repair )
			fixChecksum( data );
		writeFile( broken, data );
		reject( [&] { cast.restore( broken.string(), &procession ); } );
		assert( cast.digest() == before && procession.Snapshot() == prior &&
				procession.CampaignVictories().none() );
	};
	auto bad = v3;
	bad[15016 + 64196 / 8] ^= 16;
	rejectBoth( bad, false ); // victory bytes must participate in the CRC
	bad = v3;
	bad[15016 + 15000 + first / 8] |= 1; // valid prefix, impossible sewer win in a story block
	rejectBoth( bad, true );
	bad = v3;
	bad[16 + first / 8] = 0;
	bad[16 + ( first + 40 ) / 8] = 1; // cast validation must precede installation of valid victories
	rejectBoth( bad, true );
	bad = v3;
	bad[4] = 2;
	rejectBoth( bad, true );
	bad = v2;
	bad[4] = 3;
	rejectBoth( bad, true );
	bad = v2;
	bad.back() ^= 1;
	rejectBoth( bad, false );
	bad = v4;
	bad[45016] ^= 1;
	rejectBoth( bad, false ); // location belongs to the same checksum
	bad = v4;
	bad[4] = 3;
	rejectBoth( bad, true );
	rejectBoth( v4.substr( 0, v4.size() - 1 ), true );
	const TravelState invalid[] = { { { NAN, 0, 0 }, 0 },
									{ { 0, INFINITY, 0 }, 0 },
									{ { 0, 0, NAN }, 0 },
									{ { City::width * .5f, 0, 0 }, 0 },
									{ { 0, -City::depth * .5f, 0 }, 0 },
									{ { 0, 0, 384 }, 0 },
									{ { 532, 720, 0 }, 0 },
									{ {}, NAN },
									{ {}, -4.f } };
	for ( const auto& sample : invalid ) {
		bad = v4;
		writeTravel( bad, sample );
		rejectBoth( bad, true );
		reject( [&] { cast.save( current.string(), &procession, sample ); } );
		assert( readFile( current ) == v4 );
	}
	assert( cast.objective() == 0 && cast.activeSeconds() == 0 && procession.victories() == 0 );
	recovery( cast, city, empty, current, samples[std::size( samples ) - 1] );
}

void malformed( Cast& cast, const fs::path& valid, const fs::path& broken ) {
	auto original = readFile( valid );
	assert( original.size() == 45020 );
	auto check = [&]( std::string bytes ) {
		writeFile( broken, bytes );
		const auto digest = cast.digest();
		reject( [&] { cast.restore( broken.string() ); } );
		// A failed read must leave the current save and pending changes intact.
		for ( int i = 0; i < Cast::encounters; ++i )
			assert( cast.cleared( i ) );
		assert( cast.dirty() && cast.digest() == digest );
	};
	check( original.substr( 0, 44 ) );
	check( original + "x" );
	auto wrongVersion = original;
	wrongVersion[4] = 1;
	check( wrongVersion );
	// Valid checksum with impossible mission history must also fail.
	auto outOfOrder = original;
	outOfOrder[16 + ( 200 + 150 * 400 ) / 8] ^= 1;
	fixChecksum( outOfOrder );
	check( outOfOrder );
	original[840] ^= 4;
	check( original );
}
void locked( Cast& cast, City& city, int mark ) {
	auto p = Cast::sight( mark );
	city.stream( p );
	cast.step( 0, p, city );
	for ( int i = 0; i < 4; ++i ) {
		cast.step( 1, p, city );
		assert( !cast.interact( p ) );
	}
	assert( cast.status().empty() );
	for ( const auto& actor : cast.visible )
		assert( actor.name != Cast::title( mark ) );
	assert( !cast.cleared( mark ) );
}

// Integrate the public step API in one-second increments. No wall clock or
// hidden progress setter. This exercises the timer only, not route pacing.
void accrue( Cast& cast, City& city, int seconds ) {
	V3 p{ 1820, 0, 0 };
	city.stream( p );
	cast.step( 0, p, city );
	const float before = cast.activeSeconds();
	for ( int i = 0; i < seconds; ++i ) {
		p.x += ( i % 2 ? -160 : 160 );
		cast.step( 1, p, city );
	}
	assert( std::abs( cast.activeSeconds() - before - seconds ) < .002f );
}
} // namespace

int main() {
	Scratch temp;
	const auto progress = temp.path / "player" / "witnesses.orra";
	const auto first = temp.path / "first.orra";
	City city;
	Cast cast;
	reject<std::logic_error>( [&] { cast.step( 0, { 0, 0, 0 }, city ); } );
	reject( [&] { cast.load( temp.path.string() + "/" ); } );
	reject<std::out_of_range>( [] { Cast::sight( -1 ); } );
	reject<std::out_of_range>( [] { Cast::sight( Cast::encounters ); } );
	cast.load();
	reject<std::out_of_range>( [] { Cast::reviewFrames( Cast::encounters ); } );
	reject<std::out_of_range>( [&] { cast.framing( -1 ); } );
	reject<std::logic_error>( [&] { cast.framing( 0 ); } );
	cast.setReview( true );
	for ( int site = 0; site < Cast::encounters; ++site ) {
		const auto feet = Cast::sight( site );
		city.stream( feet );
		cast.step( 0, feet, city );
		const auto frame = cast.framing( site );
		assert( simd_all( frame.sizeCm > 0.f ) && frame.centreCm.x > feet.x );
		assert( Cast::reviewFrames( site ) > 60 );
		if ( site == 19 ) {
			assert( frame.sizeCm.y > 214.f );
			const auto saved = cast.visible;
			std::erase_if( cast.visible, []( const Actor& a ) { return a.name == "The Understudy"; } );
			reject<std::logic_error>( [&] { cast.framing( site ); } );
			cast.visible = saved;
		}
	}
	cast.setReview( false );
	checkArchiveSkin( cast );
	checkWidowCue( cast, city );
	widowDeparture( cast, city );
	guidance( cast, city );
	assert( !cast.restore( progress.string() ) );
	assert( !cast.dirty() && !fs::exists( progress ) );
	assert( cast.mesh.indices.size() == ( 1862626 + 77416 + 248664 ) * 3 );
	for ( auto i : cast.mesh.indices )
		assert( i < cast.mesh.vertices.size() );
	std::set<std::string> names;
	auto initial = Cast::sight( 0 );
	locked( cast, city, 1 );
	locked( cast, city, Cast::provost );
	locked( cast, city, 16 );
	assert( cast.objective() == 0 && cast.activeSeconds() == 0 );
	cast.setReview( true );
	reject( [&] { cast.save( progress.string() ); } );
	reject( [&] { cast.restore( progress.string() ); } );
	auto preview = Cast::sight( 16 );
	city.stream( preview );
	cast.step( 0, preview, city );
	assert( cast.status().find( Cast::title( 16 ) ) != std::string::npos );
	cast.step( 1, preview + V3{ 100, 0, 0 }, city );
	assert( cast.activeSeconds() == 0 && !cast.dirty() );
	cast.setReview( false );
	locked( cast, city, 16 );

	city.stream( initial );
	cast.step( 0, initial, city );
	for ( int i = 0; i < 16; ++i )
		cast.step( 1, initial, city );
	assert( cast.activeSeconds() == 0 );
	cast.step( 0, { 0, 0, 0 }, city );
	cast.step( 1, { 0, 0, 0 }, city );
	cast.step( 0, initial, city );
	const auto listening = cast.digest();
	assert( !cast.interact( initial ) && !cast.dirty() );
	assert( cast.digest() != listening ); // early input affects a later answer
	const auto early = cast.digest();
	for ( int j = 0; j < 3; j++ )
		cast.step( .5f, initial, city );
	assert( cast.status().find( "Answer" ) != std::string::npos );
	assert( cast.digest() != early && cast.activeSeconds() == 0 );
	assert( cast.interact( initial ) );
	assert( cast.activeSeconds() == 0 ); // Early keypress forfeits idle time.
	cast.load();
	const auto empty = temp.path / "empty.orra";
	cast.save( empty.string() );
	campaign( cast, city, empty );
	accrue( cast, city, 7200 );
	assert( cast.dirty() );
	locked( cast, city, Cast::provost ); // Time alone is insufficient.
	cast.restore( empty.string() );
	assert( cast.activeSeconds() == 0 );
	float route = 0;
	V3 previous{};
	for ( int i : { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 16, 17, 18, 19 } ) {
		assert( cast.objective() == i );
		if ( i == Cast::provost ) {
			locked( cast, city, i ); // Witnesses alone are insufficient.
			accrue( cast, city, 7199 - int( cast.activeSeconds() ) );
			assert( cast.activeSeconds() < 7200 && cast.dirty() );
			cast.save( progress.string() );
			cast.restore( progress.string() );
			locked( cast, city, i );
			const Procession idle{};
			const auto waiting = guidanceKey( cast, idle, Cast::sight( i ), false, false );
			assert( guidanceText( waiting ).view() ==
					"The Bell Provost   ·   Continue exploring until the second hour" );
			accrue( cast, city, 1 );
			assert( cast.activeSeconds() >= 7200 && cast.dirty() );
			const auto ready = guidanceKey( cast, idle, Cast::sight( i ), false, false );
			assert( waiting != ready && guidanceText( ready ).view() == "The Bell Provost" );
			cast.save( progress.string() );
			locked( cast, city, 16 ); // Provost still present.
		}
		auto p = Cast::sight( i );
		assert( Cast::storyBlock( int( roundf( p.x / City::block ) ), int( roundf( p.y / City::block ) ) ) );
		if ( i < 16 || i == Cast::provost ) {
			route += std::abs( p.x - previous.x ) + std::abs( p.y - previous.y );
			previous = p;
		}
		if ( i == Cast::bellWidow ) {
			westDoor();
			const auto below = nextApproach( i, V3{ p.x, p.y, 0 } );
			assert( below.point.z == 0 && below.point.x > p.x );
			follow( cast, city, chapel, p, false );
			gallery( cast, city, temp.path / "choir.orcp", names );
		} else {
			const bool submerged = i == 4 || i == 11;
			const V3 parcel = i == 4 ? V3{ 395000, 345000, 0 } : V3{ -430000, -300000, 0 };
			if ( submerged ) {
				// Intact paving directly above the first landing must not
				// lead straight down the second flight through the roof.
				const auto street = nextApproach( i, parcel + V3{ 2300, 720, 0 } );
				const auto landing = nextApproach( i, parcel + V3{ 2300, 720, -512 } );
				assert( street.point.z == 0 && street.point.y < parcel.y + 720 );
				assert( landing.point.z == -1024 && landing.point.y == parcel.y + 2500 );
				follow( cast, city, parcel + V3{ 3650, i == 4 ? 0.f : 5000.f, 0 }, p, false );
			}
			city.stream( p );
			assert( std::abs( city.floor( p ) - p.z ) < 1 );
			cast.step( 0, p, city );
			assert( !cast.visible.empty() && !cast.status().empty() );
			for ( const auto& a : cast.visible ) {
				assert( a.count && a.count % 3 == 0 && a.start + a.count <= cast.mesh.indices.size() );
				names.emplace( a.name );
			}
			if ( i == 0 ) {
				auto collided = cast.collide( p, p + V3{ 800, 0, 0 }, 20 );
				assert( collided.x < 1440 && collided.x > 1300 );
				assert( cast.collide( p + V3{ 0, 0, 220 }, p + V3{ 800, 0, 220 }, 20 ).x == p.x + 800 );
			}
			complete( cast, city, i );
			if ( submerged )
				follow( cast, city, p, parcel + V3{ -200, 0, 0 }, true );
		}
		if ( i == 0 ) {
			assert( cast.activeSeconds() > 1.1f && cast.activeSeconds() < 1.3f );
			// Force a rename failure by trying to replace an existing directory.
			fs::create_directory( temp.path / "unwritable" );
			reject( [&] { cast.save( temp.path.string() + "/unwritable" ); } );
			assert( cast.dirty() );
		}
		const auto digest = cast.digest();
		cast.save( progress.string() );
		assert( !cast.dirty() && cast.digest() == digest );
		if ( i == Cast::provost ) {
			auto historic = readFile( progress );
			auto shortened = temp.path / "shortened.orcp";
			for ( uint64_t micros : { 59'999'999ull, 60'000'000ull } ) {
				writeWord( historic, 8, micros );
				fixChecksum( historic );
				writeFile( shortened, historic );
				if ( micros < 60'000'000 )
					reject( [&] { cast.restore( shortened.string() ); } );
				else {
					cast.restore( shortened.string() );
					assert( cast.cleared( Cast::provost ) && cast.activeSeconds() == 60 );
				}
			}
			cast.restore( progress.string() );
		}
		// Retain the first inode. In-place overwrites would change it too.
		if ( i == 0 )
			fs::create_hard_link( progress, first );
	}
	assert( names.size() == 22 ); // 21 models plus the Bell Provost variant.
	assert( route > 3190000 && route < 3210000 );
	assert( cast.objective() == -1 );
	for ( int i = 0; i < Cast::encounters; ++i )
		assert( cast.cleared( i ) );

	// A procedural crossing well beyond the named marks has its own save bit.
	V3 distant{ 178 * City::block - 430, -131 * City::block, 0 };
	city.stream( distant );
	cast.step( .5f, distant, city );
	cast.step( .5f, distant, city );
	assert( cast.interact( distant ) && cast.dirty() );
	malformed( cast, progress, temp.path / "corrupt.orra" );
	cast.save( progress.string() );
	cast.restore( first.string() );
	assert( cast.cleared( 0 ) && cast.objective() == 1 && cast.activeSeconds() < 1.3f );
	for ( int i = 1; i < Cast::encounters; ++i )
		assert( !cast.cleared( i ) );
	cast.step( .01f, distant, city );
	assert( !cast.visible.empty() );
	cast.restore( progress.string() );
	cast.step( .01f, distant, city );
	assert( cast.visible.empty() && cast.status().empty() && !cast.dirty() );
	for ( int i = 0; i < Cast::encounters; ++i )
		assert( cast.cleared( i ) );
	printf( "%.2f km on the grid. All 21 models, 21 story encounters, choir approach and return, timing gates, "
			"actor contact, distant "
			"crossing, replay digests, ORCP 2-8 migration, travel, recovery, injuries, vitality and atomic "
			"save checks "
			"passed.\n",
			route / 1e5 );
}
