#include "Game/City/Tape.hpp"
#include "Game/Runtime/Shot.hpp"
#include <cassert>
#include <iterator>
#ifdef NDEBUG
#error TapeTest requires assertions.
#endif

namespace {
using namespace orra;
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
const std::string build( 64, 'b' ), assets( 64, 'a' );
const std::string launch = "Saint Orra build " + build + " shot " + std::string( 64, '1' );
const std::string replay = "Saint Orra build " + build + " shot " + std::string( 64, '2' );
constexpr std::size_t header = 304, row = 168, seal = 32;

struct Scratch {
	std::string path = ( fs::temp_directory_path() / "OrraTape.XXXXXX" ).string();
	Scratch() { assert( mkdtemp( path.data() ) ); }
	~Scratch() { fs::remove_all( path ); }
};

void rejects( auto action, std::string_view message = {} ) {
	try {
		action();
		assert( false );
	} catch ( const std::exception& e ) {
		assert( std::string_view( e.what() ).find( message ) != std::string_view::npos );
	}
}

Bytes readFile( const std::string& path ) {
	std::ifstream file( path, std::ios::binary );
	assert( file );
	return { std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

TapeStart opening() {
	TapeStart start{ 0x0102030405060708ULL, 1, 2, 3, {} };
	auto& s = start.encounter;
	s.campaignDigest = 0x8765432156781234ULL;
	s.reviewedMask = 1ULL << 35;
	s.encounter = 300001;
	s.type = s.isolated = 1;
	s.eligible = true;
	s.campaignVictories = 8;
	s.beatSeconds = 1.8f;
	s.pressure = .25f;
	s.markCm = { -320.f, -130.f, 0.f };
	s.previousCm = { -319.5f, -127.5f, -.125f };
	return start;
}

InputFrame sample( uint64_t tick ) {
	InputFrame f{};
	f.wish = { 1, -1 }; // diagonal before normalization
	f.yaw = -.75f;
	f.pitch = .32f;
	f.zoom = 1.25f;
	f.cameraLevelCm = -512.f;
	f.sprint = f.cut = true;
	f.jump = tick % 2;
	f.dash = !f.jump;
	f.parry = !f.jump;
	f.focus = f.jump;
	f.intent = { uint16_t( tick % 2 ? 0x10 : 0x805 ), 0x241 };
	f.dashing = f.dash;
	f.longJump = f.jump;
	f.answers = f.jump ? 1 : 0;
	f.root = { -0.f, -72.f, -512.f, 1.1f };
	f.gait = { 5.5f, 113.f, .25f, .94f };
	f.motor = tick + 1;
	f.witness = tick + 2;
	f.pose = tick + 3;
	f.stamp = commandStamp( tick, f.wish, f.sprint, f.jump, f.dash, f.answers, f.yaw, f.pitch, f.zoom, f.cut,
							f.parry, f.focus, f.intent );
	f.encounter = opening().encounter;
	f.encounter.beat = 1;
	f.encounter.eligible = false;
	f.encounter.beatSeconds = .125f;
	f.encounter.pauseSeconds = .625f;
	return f;
}

void roundTrip( const std::string& path ) {
	const auto start = opening();
	const std::array frames{ sample( start.tick ), sample( start.tick + 1 ), sample( start.tick + 2 ) };
	const auto hash = Tape::save( path, launch, assets, start, frames );
	assert( Tape::inspect( path ).mark == StartMark::Street && Tape::inspect( path ).sha256 == hash );
	auto other = start;
	other.mark = StartMark::ClearLane;
	Tape::save( path + ".lane", launch, assets, other, frames );
	assert( Tape::inspect( path + ".lane" ).mark == StartMark::ClearLane );
	rejects( [&] { Tape::load( path + ".lane", launch, assets, start ); }, "incompatible" );
	const auto raw = readFile( path );
	assert( raw.size() == header + 3 * row + seal );
	assert( std::string( raw.begin(), raw.begin() + 4 ) == "ORTP" );
	assert( raw[4] == 4 && raw[8] == 120 && raw[12] == 3 );
	for ( unsigned i = 0; i < 8; ++i )
		assert( raw[208 + i] == 8 - i );
	assert( raw[header + 2] == 0x80 && raw[header + 3] == 0x3f ); // +1.0f
	assert( raw[header + 37] == 0x80 );							  // -0.0f
	assert( raw[header + 24] == 1 && raw[header + 25] == 0 && raw[header + 26] == 1 );
	assert( raw[header + row + 30] == 1 && raw[header + 2 * row + 30] == 0 );
	const auto tape = Tape::load( path, replay, assets, start );
	assert( hash.size() == 64 && hash == tape.sha256 && tape.launch == launch );
	assert( tape.frames.size() == 3 && tape.frames[2].pose == frames.back().pose );
	assert( std::signbit( tape.frames[0].root.x ) );
	assert( tape.frames[0].intent == frames[0].intent && tape.frames[1].intent == frames[1].intent );
	assert( raw[header + 164] == 5 && raw[header + 165] == 8 && raw[header + 166] == 0x41 &&
			raw[header + 167] == 2 );
	assert( tape.frames[0].parry && !tape.frames[1].parry && !tape.frames[0].focus && tape.frames[1].focus );
	auto isolated = start;
	isolated.encounter.type = isolated.encounter.isolated = 21;
	isolated.encounter.encounter = 300021;
	isolated.mark = StartMark::Applause;
	Tape::save( path + ".applause", launch, assets, isolated, frames );
	auto flags = Tape::inspect( path + ".applause" );
	assert( flags.mark == StartMark::Applause );
	rejects( [&] { Tape::load( path + ".applause", launch, assets, start ); }, "incompatible" );
	for ( unsigned i = unsigned( StartMark::Pew ); i < unsigned( StartMark::Count ); ++i ) {
		auto trial = start;
		trial.mark = StartMark( i );
		auto next = path + ".station" + std::to_string( i );
		Tape::save( next, launch, assets, trial, frames );
		assert( Tape::inspect( next ).mark == trial.mark );
		rejects( [&] { Tape::load( next, launch, assets, start ); }, "incompatible" );
	}
	isolated.mark = StartMark::ClearLane;
	rejects( [&] { Tape::save( path + ".ambiguous", launch, assets, isolated, frames ); }, "Ambiguous" );
	const auto stamps = [&]( const auto& f ) {
		return takeDigest( start.tick, start.motor, start.pose, start.witness, start.encounter, f );
	};
	assert( stamps( frames ) == stamps( tape.frames ) );
	assert( hash == Tape::save( path + ".again", launch, assets, start, tape.frames ) );
	assert( readFile( path + ".again" ) == raw );
	rejects( [&] { Tape::save( path, replay, assets, start, frames ); } );
	assert( readFile( path ) == raw );
}

void incompatible( const std::string& path ) {
	const auto start = opening();
	auto wrongBuild = launch;
	wrongBuild[17] = 'c';
	rejects( [&] { Tape::load( path, wrongBuild, assets, start ); }, "incompatible" );
	rejects( [&] { Tape::load( path, "untracked", assets, start ); }, "tracked" );
	rejects( [&] { Tape::load( path, launch, build, start ); }, "incompatible" );
	rejects( [&] { Tape::load( path, launch, std::string( 64, 'B' ), start ); }, "asset digest" );
	for ( unsigned i = 0; i < 5; ++i ) {
		auto first = start;
		if ( i == 0 )
			++first.tick;
		if ( i == 1 )
			++first.motor;
		if ( i == 2 )
			++first.pose;
		if ( i == 3 )
			++first.witness;
		if ( i == 4 )
			first.encounter.markCm[2] = -0.f;
		rejects( [&] { Tape::load( path, replay, assets, first ); }, "incompatible" );
	}
}

void corruption( const std::string& path ) {
	const auto original = readFile( path );
	const auto damaged = path + ".bad";
	const auto reject = [&]( Bytes bytes, std::string_view reason, bool reseal = true ) {
		if ( reseal ) {
			const auto payload = bytes.size() - seal;
			CC_SHA256( bytes.data(), CC_LONG( payload ), bytes.data() + payload );
		}
		std::ofstream file( damaged, std::ios::binary );
		file.write( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
		file.close();
		assert( file );
		rejects( [&] { Tape::load( damaged, launch, assets, opening() ); }, reason );
	};
	Bytes bytes = original;
	bytes.pop_back();
	reject( bytes, "length", false );
	bytes = original;
	bytes.push_back( 0 );
	reject( bytes, "length", false );
	bytes = original;
	bytes.back() ^= 1;
	reject( bytes, "SHA-256", false );
	bytes = original;
	bytes[header + row + 90] ^= 1; // interior pose
	reject( bytes, "SHA-256", false );
	// Also attack invariants with a valid outer checksum.
	const auto changed = [&]( std::size_t offset, unsigned char byte, std::string_view why ) {
		auto edited = original;
		edited[offset] = byte;
		reject( edited, why );
	};
	changed( 0, 'X', "incompatible" );
	changed( 4, 1, "incompatible" );
	changed( 4, 3, "incompatible" );
	changed( 5, static_cast<unsigned char>( StartMark::Count ), "incompatible" );
	changed( header + 165, 128, "action bits" );
	changed( header + 167, 16, "action bits" );
	changed( header + 164, 4, "tick " + std::to_string( opening().tick ) );
	changed( header + 166, 0, "tick " + std::to_string( opening().tick ) );
	changed( 8, 60, "incompatible" );
	changed( 12, 0, "incompatible" );
	changed( 80, 'G', "tracked" );
	changed( header + 24, 2, "boolean" );
	changed( header + 162, 2, "boolean" );
	changed( header + 163, 2, "boolean" );
	changed( header + 163, 1, "tick " + std::to_string( opening().tick ) );
	changed( header + 162, 0, "tick " + std::to_string( opening().tick ) );
	changed( header + 31, 5, "command or lens" );
	changed( header + 121, 2, "boolean" );
	changed( header + 118, 36, "encounter" );
	changed( header + 57, 0xc2, "movement" ); // -113 cm/s for a speed magnitude
	changed( header + 2 * row + 25, 1, "tick " + std::to_string( opening().tick + 2 ) );
	bytes = original;
	bytes[header + 56] = 0x80;
	bytes[header + 57] = 0x7f;
	reject( bytes, "non-finite" );
}

void lengthLimits( const std::string& path ) {
	TapeStart start{};
	std::vector<InputFrame> frames;
	const auto write = [&] { Tape::save( path, launch, assets, start, frames ); };
	rejects( write, "count" );
	frames.push_back( sample( 0 ) );
	start.tick = UINT64_MAX;
	rejects( write, "overflow" );
	start.tick = 0;
	frames[0].zoom = 2;
	rejects( write, "lens" );
	frames[0] = sample( 0 );
	frames[0].answers = -1;
	rejects( write, "command" );
	frames[0] = sample( 0 );
	frames[0].wish = { 1.5f, 0 };
	rejects( write, "command" );
	assert( !fs::exists( path ) );
	frames.clear();
	for ( unsigned i = 0; i <= maxTicks; ++i )
		frames.push_back( sample( i ) );
	rejects( write, "count" );
	frames.pop_back();
	write();
	assert( fs::file_size( path ) == header + 14400 * row + seal );
	const auto tape = Tape::load( path, replay, assets, start );
	assert( tape.frames.size() == 14400 && tape.frames.back().stamp == frames.back().stamp );
	const std::string single = path + ".single";
	frames.resize( 1 );
	Tape::save( single, launch, assets, start, frames );
	assert( Tape::load( single, replay, assets, start ).frames.size() == 1 );
}
} // namespace

int main() {
	Scratch scratch;
	const auto path = scratch.path + "/subdir/three.ortp";
	roundTrip( path );
	incompatible( path );
	corruption( path );
	lengthLimits( scratch.path + "/limits.ortp" );
}
