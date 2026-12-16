#pragma once
#include "Controls.hpp"
#include "StartMark.hpp"
#include "HandSkin.h"
#include "Dress.hpp"
#include "SettingPose.h"
#include "Temple.h"
#include "StrandHistory.hpp"
#include "Procession.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unistd.h>

namespace orra {
// A take records commands on simulation ticks, independent of the rate
// at which the window manager presents drawables. One tick is 1/120 s.
struct InputFrame {
	V2 wish;
	float yaw, pitch, zoom, cameraLevelCm;
	bool sprint, jump, dash, cut;
	bool dashing, longJump;
	int answers;
	V4 root;
	V4 gait;
	uint64_t motor, witness, stamp, pose;
	Procession::ReplayState encounter;
	bool parry = false, focus = false;
	PlayerIntent intent{};
};
constexpr unsigned maxTicks = 120 * 120;

inline V2 worldWish( float heading, float forward, float side ) {
	const V2 axis = { cosf( heading ), sinf( heading ) };
	return axis * forward + V2{ -axis.y, axis.x } * side;
}

// Hash just the named input and lens values. No padding, pointers,
// presentation history or transient button state enter a tick receipt.
inline uint64_t commandStamp( uint64_t tick, V2 wish, bool sprint, bool jump, bool dash, int answers, float yaw,
							  float pitch, float zoom, bool reset, bool parry = false, bool focus = false,
							  PlayerIntent intent = {} ) {
	uint64_t hash = 14695981039346656037ULL;
	auto add = [&]( uint64_t field ) { hash = ( hash ^ field ) * 1099511628211ULL; };
	add( tick );
	add( std::bit_cast<uint32_t>( wish.x ) );
	add( std::bit_cast<uint32_t>( wish.y ) );
	add( sprint );
	add( jump );
	add( dash );
	add( answers );
	add( std::bit_cast<uint32_t>( yaw ) );
	add( std::bit_cast<uint32_t>( pitch ) );
	add( std::bit_cast<uint32_t>( zoom ) );
	add( reset );
	add( parry );
	add( focus );
	add( intent.word() );
	return hash;
}

// The simulation projects these arrays at the end of each tick. The
// renderer samples them again at the last tick of each exported picture.
inline uint64_t poseStamp( const M4 ( &bones )[18], const V4 ( &muscles )[28], const V4 ( &skirt )[48],
						   const V4 ( &hair )[6], const FacePose& face = {}, const CollarPose& collar = {},
						   const HandPose& hands = {}, const SettingPose& settings = {}, uint64_t fabric = 0,
						   const TempleState& temple = {}, uint64_t strand = 0, const M4& carried = {} ) {
	uint64_t hash = 14695981039346656037ULL;
	const auto add = [&]( V4 v ) {
		for ( int i = 0; i < 4; ++i )
			hash = ( hash ^ std::bit_cast<uint32_t>( float( v[i] ) ) ) * 1099511628211ULL;
	};
	for ( const auto& bone : bones )
		for ( const auto& column : bone.columns )
			add( column );
	for ( auto v : carried.columns )
		add( v );
	for ( auto m : muscles )
		add( m );
	for ( auto s : skirt )
		add( s );
	for ( auto h : hair )
		add( h );
	for ( auto v : face.channel )
		add( v );
	for ( auto q : face.globe )
		add( q );
	add( face.stress );
	add( face.gate );
	for ( auto v : collar.root.columns )
		add( v );
	for ( auto v : collar.bend.columns )
		add( v );
	for ( auto v : collar.swing )
		add( v );
	for ( auto v : collar.stone )
		add( v );
	for ( const auto& side : hands.side ) {
		for ( const auto& b : side.bone ) {
			add( b.q );
			add( b.d );
		}
		for ( auto g : side.gain )
			add( g );
	}
	for ( const auto& x : settings.item ) {
		add( x.q );
		add( x.offset );
	}
	for ( const auto& guide : temple.shift )
		for ( auto v : guide )
			add( v );
	for ( auto v : temple.finger )
		add( v );
	for ( auto v : temple.axis )
		add( v );
	for ( auto v : temple.stone )
		add( v );
	for ( auto v : temple.nail )
		add( v );
	for ( auto v : temple.knuckle )
		add( v );
	const auto crown = [&]( const CrownLoad& side ) {
		for ( const auto& course : side.shift )
			for ( auto v : course )
				add( v );
		add( side.bounds );
	};
	crown( temple.support.left );
	crown( temple.support.right );
	return ( hash ^ fabric ^ std::rotl( strand, 25 ) ) * 1099511628211ULL;
}

// Input is sampled at 120 Hz, movies at 60 Hz. A cut on either half
// invalidates history. Opening and final partial pictures count too.
struct PictureHistory {
	bool pending = true;
	void command( bool cut ) { pending |= cut; }
	bool accepts( float weight ) const { return pending ? weight == 0 : weight > 0; }
	void emitted() { pending = false; }
};

// Fingerprint a reproducible opening. No saved state is applied to the game.
struct TapeStart {
	uint64_t tick, motor, pose, witness;
	Procession::ReplayState encounter;
	StartMark mark = StartMark::Street;
};

struct Tape {
	std::string launch, sha256;
	std::vector<InputFrame> frames;

	// Publish only after recording ends. Never replace a previous tape.
	static std::string save( const std::string& path, const std::string& launch, const std::string& assets,
							 const TapeStart& start, std::span<const InputFrame> frames ) {
		check( !frames.empty() && frames.size() <= maxTicks, "invalid tick count" );
		Bytes data( length( frames.size() ) );
		Wire<false> out{ data };
		header( out, launch, assets, start, uint32_t( frames.size() ) );
		uint64_t tick = start.tick;
		for ( const auto& frame : frames )
			record( out, frame, tick++ );
		check( out.rest.size() == digestBytes, "record size mismatch" );
		const auto seal = digest( std::span( data ).first( data.size() - digestBytes ) );
		std::copy( seal.begin(), seal.end(), out.rest.begin() );
		const auto identifier = hex( digest( data ) );
		publish( path, data );
		return identifier;
	}

	static Tape load( const std::string& path, const std::string& launch, const std::string& assets,
					  const TapeStart& start ) {
		auto data = readFile( path );
		const auto size = data.size();
		const auto payload = std::span( data ).first( size - digestBytes );
		// Recreate the expected opening, including every float bit. Only the
		// source shot ID may differ between the recording and replay launches.
		const uint32_t count = uint32_t( ( size - length( 0 ) ) / recordBytes );
		Tape tape;
		tape.launch = launch;
		const std::string source( reinterpret_cast<const char*>( data.data() + shotOffset ), hexBytes );
		validateLaunch( launch );
		tape.launch.replace( launch.size() - hexBytes, hexBytes, source );
		std::array<unsigned char, headerBytes> expected{};
		Wire<false> out{ expected };
		header( out, tape.launch, assets, start, count );
		check( std::equal( expected.begin(), expected.end(), payload.begin() ),
			   "incompatible format, build, assets, length or starting state" );
		Wire<true> in{ payload.subspan( headerBytes ) };
		tape.frames.resize( count );
		uint64_t tick = start.tick;
		for ( auto& frame : tape.frames )
			record( in, frame, tick++ );
		check( in.rest.empty(), "trailing data" );
		tape.sha256 = hex( digest( data ) );
		return tape;
	}

	// Only a named, isolated review start can cross the
	// load boundary. No arbitrary transform, save or path is accepted.
	struct Source {
		StartMark mark;
		std::string sha256;
	};
	static Source inspect( const std::string& path ) {
		const auto data = readFile( path );
		check( data[4] == 4 && data[5] < unsigned( StartMark::Count ), "invalid tape version or opening lane" );
		return { StartMark( data[5] ), hex( digest( data ) ) };
	}

private:
	using Bytes = std::vector<unsigned char>;
	static constexpr std::size_t digestBytes = CC_SHA256_DIGEST_LENGTH, hexBytes = 2 * digestBytes;
	using Digest = std::array<unsigned char, digestBytes>;
	static constexpr std::size_t shotOffset = 16 + hexBytes;
	static constexpr std::size_t headerBytes = 16 + 3 * hexBytes + 96, recordBytes = 168;
	static constexpr std::string_view prefix = "Saint Orra build ", separator = " shot ";
	static constexpr std::string_view digits = "0123456789abcdef";
	static constexpr std::size_t length( std::size_t n ) { return headerBytes + n * recordBytes + digestBytes; }

	static void check( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( std::string( "Tape " ) + why );
	}
	static Digest digest( std::span<const unsigned char> bytes ) {
		Digest d;
		CC_SHA256( bytes.data(), CC_LONG( bytes.size() ), d.data() );
		return d;
	}
	static std::string hex( const Digest& digest ) {
		std::string text;
		text.reserve( hexBytes );
		for ( auto byte : digest ) {
			text += digits[byte >> 4];
			text += digits[byte & 15];
		}
		return text;
	}
	static Bytes readFile( const std::string& path ) {
		const auto size = std::filesystem::file_size( path );
		check( std::filesystem::is_regular_file( path ) && size >= length( 1 ) && size <= length( maxTicks ) &&
				   ( size - length( 0 ) ) % recordBytes == 0,
			   "invalid file length" );
		Bytes data( size );
		std::ifstream file( path, std::ios::binary );
		check( file.read( reinterpret_cast<char*>( data.data() ), size ) && file.peek() == EOF && !file.bad(),
			   "file changed or unreadable" );
		const auto payload = std::span( data ).first( data.size() - digestBytes );
		const auto seal = digest( payload );
		check( std::equal( seal.begin(), seal.end(), data.end() - digestBytes ), "SHA-256 mismatch" );
		return data;
	}
	static bool identifier( std::string_view s ) {
		return s.size() == hexBytes && s.find_first_not_of( digits ) == std::string_view::npos;
	}
	static void validateLaunch( std::string_view text ) {
		check( text.size() == prefix.size() + separator.size() + 2 * hexBytes && text.starts_with( prefix ) &&
				   identifier( text.substr( prefix.size(), hexBytes ) ) &&
				   text.substr( prefix.size() + hexBytes ).starts_with( separator ) &&
				   identifier( text.substr( text.size() - hexBytes ) ),
			   "requires a tracked build and shot" );
	}

	// The reader and writer visit exactly the same named fields. All integers
	// and IEEE-754 words are little-endian. Never serialize SIMD padding.
	template <bool reading> struct Wire {
		std::span<unsigned char> rest;
		template <class T> void field( T& value ) {
			using V = std::remove_const_t<T>;
			if constexpr ( std::is_same_v<V, V2> || std::is_same_v<V, V4> ) {
				for ( unsigned i = 0; i < ( std::is_same_v<V, V2> ? 2u : 4u ); ++i ) {
					float x = 0;
					if constexpr ( !reading )
						x = value[i];
					field( x );
					if constexpr ( reading )
						value[i] = x;
				}
			} else if constexpr ( std::is_same_v<V, PlayerIntent> ) {
				uint32_t bits = value.word();
				field( bits );
				if constexpr ( reading )
					value = PlayerIntent::unpack( bits );
				check( value.valid(), "invalid player action bits" );
			} else if constexpr ( std::is_same_v<V, bool> ) {
				uint8_t flag = 0;
				if constexpr ( !reading )
					flag = value;
				field( flag );
				if constexpr ( reading ) {
					check( flag <= 1, "invalid boolean" );
					value = flag != 0;
				}
			} else {
				static_assert( sizeof( V ) == 1 || sizeof( V ) == 4 || sizeof( V ) == 8 );
				using Word = std::conditional_t<sizeof( V ) == 1, uint8_t,
												std::conditional_t<sizeof( V ) == 4, uint32_t, uint64_t>>;
				check( rest.size() >= sizeof( V ), "short record" );
				if constexpr ( reading ) {
					uint64_t bits = 0;
					for ( unsigned i = 0; i < sizeof( V ); ++i )
						bits |= uint64_t( rest[i] ) << ( 8 * i );
					value = std::bit_cast<V>( Word( bits ) );
				} else {
					const auto bits = std::bit_cast<Word>( value );
					for ( unsigned i = 0; i < sizeof( V ); ++i )
						rest[i] = uint8_t( bits >> ( 8 * i ) );
				}
				rest = rest.subspan( sizeof( V ) );
				if constexpr ( std::is_same_v<V, float> )
					check( std::isfinite( value ), "non-finite scalar" );
			}
		}
		template <class... T> void fields( T&... values ) { ( field( values ), ... ); }
	};

	static void state( auto& wire, auto& snapshot ) {
		auto& [campaign, reviewed, token, type, isolated, beat, eligible, victories, seconds, pause, pressure,
			   mark, previous] = snapshot;
		wire.fields( campaign, reviewed, token, type, isolated, beat, eligible, victories, seconds, pause,
					 pressure );
		for ( auto& v : mark )
			wire.field( v );
		for ( auto& v : previous )
			wire.field( v );
		constexpr int types = Procession::types, addresses = Procession::crossings * 2;
		const bool validToken = type < 0	   ? token == -1 && !eligible
								: isolated < 0 ? token >= 0 && token < addresses
											   : token == 300000 + isolated && type == isolated;
		check( type >= -1 && type < types && isolated >= -1 && isolated < types && validToken &&
				   !( reviewed >> types ) && victories >= 0 && victories <= addresses && beat <= 2 &&
				   seconds >= 0 && pause >= 0 && pressure >= 0 && pressure <= 1,
			   "invalid encounter" );
	}

	static void header( Wire<false>& out, std::string_view launch, std::string_view assets,
						const TapeStart& start, uint32_t count ) {
		static_assert( sizeof( int ) == 4 && sizeof( float ) == 4 && std::numeric_limits<float>::is_iec559 );
		validateLaunch( launch );
		check( identifier( assets ), "invalid asset digest" );
		check( start.tick <= UINT64_MAX - count, "tick overflow" );
		const bool applause = start.encounter.isolated == 21;
		check( start.mark < StartMark::Count && ( start.mark == StartMark::Applause ) == applause,
			   "Ambiguous review start" );
		const uint32_t lane = uint32_t( start.mark );
		const uint32_t magic = 0x5054524f, version = 4u + ( lane << 8 ),
					   hz = 120; // ORTP
		out.fields( magic, version, hz, count );
		for ( auto id :
			  { launch.substr( prefix.size(), hexBytes ), launch.substr( launch.size() - hexBytes ), assets } )
			for ( unsigned char c : id )
				out.field( c );
		out.fields( start.tick, start.motor, start.pose, start.witness );
		state( out, start.encounter );
	}

	static void record( auto& wire, auto& frame, uint64_t tick ) {
		auto& [wish, yaw, pitch, zoom, level, sprint, jump, dash, cut, dashing, longJump, answers, root, gait,
			   motor, witness, stamp, pose, encounter, parry, focus, intent] = frame;
		wire.fields( wish, yaw, pitch, zoom, level, sprint, jump, dash, cut, dashing, longJump, answers, root,
					 gait, motor, witness, stamp, pose );
		state( wire, encounter );
		wire.field( parry );
		wire.field( focus );
		wire.field( intent );
		// A raw diagonal is longer than one. Normalize only in Engine::advanceTicks.
		check( simd_length_squared( wish ) <= 2.00001f && pitch >= -.72f && pitch <= .98f && zoom >= -.65f &&
				   zoom <= 1.75f && answers >= 0 && std::size_t( answers ) <= Controls::capacity,
			   "invalid command or lens" );
		check( gait.y >= 0 && gait.z >= 0 && gait.z <= 1 && gait.w > 0, "invalid movement sample" );
		if ( stamp != commandStamp( tick, wish, sprint, jump, dash, answers, yaw, pitch, zoom, cut, parry,
									focus, intent ) )
			throw std::runtime_error( "Tape command mismatch at tick " + std::to_string( tick ) );
	}

	static void publish( const std::string& path, const Bytes& data ) {
		const auto parent = std::filesystem::path( path ).parent_path();
		if ( !parent.empty() )
			std::filesystem::create_directories( parent );
		std::string temporary = path + ".tmp.XXXXXX";
		int fd = ::mkstemp( temporary.data() );
		if ( fd < 0 )
			throw std::system_error( errno, std::generic_category(), "Cannot create tape" );
		int error = 0;
		for ( std::size_t i = 0; i < data.size(); ) {
			auto n = ::write( fd, data.data() + i, data.size() - i );
			if ( n < 0 && errno == EINTR )
				continue;
			if ( n <= 0 ) {
				error = n < 0 ? errno : EIO;
				break;
			}
			i += std::size_t( n );
		}
		if ( !error && ::fsync( fd ) < 0 )
			error = errno;
		if ( ::close( fd ) < 0 && !error )
			error = errno;
		if ( !error && ::renamex_np( temporary.c_str(), path.c_str(), RENAME_EXCL ) < 0 )
			error = errno;
		if ( error ) {
			::unlink( temporary.c_str() );
			throw std::system_error( error, std::generic_category(), "Cannot publish tape" );
		}
	}
};
} // namespace orra
