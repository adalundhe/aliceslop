#include "Game/Audio/Sound.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace orra;
using game::orra::runtime::projectRegistry;
namespace fs = std::filesystem;
void require( bool condition, const char* reason ) {
	if ( !condition )
		throw std::runtime_error( reason );
}
template <class F> void rejected( F action, const char* failure ) {
	try {
		action();
	} catch ( const engine::core::ConfigException& ) {
		return;
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::runtime_error( failure );
}
SoundProfile configured( std::string_view module, std::string json ) {
	auto registry = projectRegistry();
	if ( module == "Audio/SpatialAudioEngine" )
		registry->setEngineOverrideJson( module, std::move( json ) );
	else
		registry->setGameOverrideJson( module, std::move( json ) );
	return SoundProfile( *registry );
}
struct Samples {
	std::array<float, 9600> left{}, right{};
	bool operator==( const Samples& ) const = default;
	size_t firstChange( const Samples& control ) const {
		for ( size_t i = 0; i < left.size(); ++i )
			if ( left[i] != control.left[i] || right[i] != control.right[i] )
				return i;
		return left.size();
	}
};
Samples output( const SoundProfile& profile, const SoundMix& cue, size_t block = 800 ) {
	SoundDSP dsp( profile );
	Samples samples;
	ListenerSnapshots feed;
	feed.publish( cue );
	for ( size_t at = 0; at < samples.left.size(); at += block ) {
		const size_t count = std::min( block, samples.left.size() - at );
		require( dsp.Render( feed.read(), samples.left.data() + at, samples.right.data() + at, count ),
				 "Missing mixer output" );
	}
	return samples;
}
void sources() {
	char tmp[] = "/tmp/orra-sound-XXXXXXXX";
	require( mkdtemp( tmp ) != nullptr, "Temporary project" );
	struct Cleanup {
		fs::path dir;
		~Cleanup() { fs::remove_all( dir ); }
	} cleanup{ tmp };
	const fs::path root( tmp );
	fs::create_directory_symlink( fs::absolute( "OrraMetal/Engine" ), root / "Engine" );
	fs::create_directories( root / "Game/Config" );
	fs::create_directory_symlink( fs::absolute( "OrraMetal/Game/Config/Runtime" ), root / "Game/Config/Runtime" );
	fs::copy( "OrraMetal/Game/Config/Audio", root / "Game/Config/Audio", fs::copy_options::recursive );
	const fs::path patch = root / "Game/Overrides/Game/Config/Audio/sound_config.json";
	fs::create_directories( patch.parent_path() );
	std::ofstream( patch ) << R"({"lamp_reach_cm":420})";
	auto registry = projectRegistry( nullptr, root );
	const SoundProfile project( *registry );
	require( SoundListener::LampGain( 500, 1, project ) == 0, "Project reach did not bind" );
	auto session = projectRegistry( nullptr, root );
	session->setGameOverrideJson( "Audio/Sound", R"({"lamp_reach_cm":1400})" );
	const SoundProfile take( *session );
	require( SoundListener::LampGain( 500, 1, take ) > 0 && SoundListener::LampGain( 500, 1, project ) == 0,
			 "Session reach or frozen take invalid" );
	for ( const char* file : { "rain_sound_config.json", "thunder_sound_config.json", "sound_config.json" } ) {
		const fs::path data = root / "Game/Config/Audio" / file;
		require( fs::remove( data ), "Missing fixture" );
		rejected( [&] { (void)SoundProfile( *projectRegistry( nullptr, root ) ); }, "Absent source accepted" );
		fs::copy_file( fs::path( "OrraMetal/Game/Config/Audio" ) / file, data );
	}
	rejected( [] { configured( "Audio/Sound", R"({"lamp_reach_cm":0})" ); }, "Invalid lamp accepted" );
	rejected( [] { configured( "Audio/Sound", R"({"reply_partials":[]})" ); }, "Missing bell accepted" );
	rejected( [] { configured( "Audio/ThunderSound", R"({"sample_rate_hz":44100})" ); }, "Second cue clock accepted" );
	rejected( [] { configured( "Audio/RainSound", R"({"near_catchment_weight":1})" ); }, "Invalid rain accepted" );
	rejected( [] { configured( "Audio/SpatialAudioEngine", R"({"default_sample_rate_hz":44100})" ); },
			  "Mismatched cue clock accepted" );
}
} // namespace

int main() {
	using namespace orra;
	sources();
	const SoundProfile base( *projectRegistry() );
	const auto otherHead = configured( "Audio/SpatialAudioEngine", R"({"head_radius_m":0.16})" );
	const auto dry = configured( "Audio/SpatialAudioEngine", R"({"default_reverb_wet_mix":0})" );
	const auto pre = configured( "Audio/SpatialAudioEngine", R"({"default_reverb_predelay_ms":20})" );
	const auto shelter = configured( "Audio/Sound", R"({"sheltered_wind_scale":0.08})" );
	const auto quay = configured( "Audio/Sound", R"({"rooms":{"Lily Quay":{"resonance_hz":196}}})" );
	const auto rain = configured( "Audio/RainSound", R"({"cross_channel_bleed":0})" );
	const auto thunder = configured( "Audio/ThunderSound", R"({"deep_gain":0})" );
	ReplyChime chime;
	SoundListener live( base );
	SoundListener film( chime, {}, {}, base );
	auto quiet = live.Listen( "Bell Street", false, 0, 0, chime );
	auto control = output( base, quiet );
	auto water = live.Listen( "Lily Quay", false, 0, 0, chime );
	require( output( base, water ) != output( quay, water ) && control == output( quay, quiet ),
			 "Sparse acoustic override lost district identity" );
	require( control == output( otherHead, quiet ) && control == output( shelter, quiet ) &&
			 control == output( rain, quiet ) && control == output( thunder, quiet ), "Dry control changed" );
	rejected( [&] { live.Listen( "Missing district", false, 0, 0, chime ); }, "Unrecognized district accepted" );
	chime.Observe( {}, 0, { 7, { 0, -100 }, true, true }, {} );
	const auto first = live.Listen( "Bell Street", false, 0, 0, chime );
	const auto planned = film.Listen( "Bell Street", false, 0, 0, chime );
	const auto reply = output( base, planned );
	require( first == planned && reply == output( base, first, 37 ), "Live/tape reply mismatch" );
	require( reply.firstChange( control ) < 800 && reply != output( otherHead, first ), "Native first reply missing" );
	SoundDSP monitored( base );
	SoundDSP::Output stats;
	std::array<float, 800> l{}, r{};
	require( monitored.Render( {}, l.data(), r.data(), 800, &stats ) && !stats.hasSignal(),
			 "Inactive device mistaken for playback" );
	for ( int i = 0; i < 3; ++i )
		require( monitored.Render( first, l.data(), r.data(), 800, &stats ), "Device block failed" );
	require( stats.hasSignal() && stats.frames.load() == 2400 && stats.commands.load() == 2,
			 "Missing room, repeated reply, or incorrect device frame count" );
	auto bad = first;
	bad.room = 15;
	require( !monitored.Render( bad, l.data(), r.data(), 800, &stats ) && !stats.hasSignal(),
			 "Invalid audio room replayed as Bell Street" );
	SoundListener subsequent( chime, {}, {}, base );
	require( subsequent.Listen( "Bell Street", false, 0, 0, chime ) == quiet, "Pre-roll struck twice" );

	auto accent = first;
	accent.impacts.end = 1;
	accent.impacts.through = 800;
	auto& note = accent.impacts.notes[0];
	note.offset = 100;
	note.left = 150;
	note.right = 60;
	note.source = impact::Medium::Iron;
	note.target = impact::Medium::Water;
	const auto impact = output( base, accent );
	require( impact.firstChange( reply ) == 100 && impact == output( base, accent, 43 ),
			 "First material onset shifted or replayed" );

	auto covered = quiet;
	covered.sheltered = true;
	covered.air( V3{ 3, 4, 0 } );
	require( output( base, covered ) != output( shelter, covered ), "Wind exposure ignored" );
	auto wet = quiet;
	wet.rain = ambience::RainCue::sample( 1, 0, false, false, .5f );
	require( output( base, wet ) != output( rain, wet ), "Rain controls ignored" );
	auto storm = quiet;
	storm.thunder = ambience::ThunderCue::project( 17, 0, 220, .8f, 0, false, 6.f, base.thunder );
	require( output( base, storm ) != output( thunder, storm ), "Thunder controls ignored" );
	auto lamp = quiet;
	lamp.lampLeft = 255;
	const auto anechoic = output( dry, lamp );
	const auto normal = output( base, lamp ).firstChange( anechoic );
	const auto delayed = output( pre, lamp ).firstChange( anechoic );
	require( normal > 0 && delayed == normal + 576, "Authored ambience bypassed the native wet bus" );
	std::printf( "First reply sample %zu, impact %zu, room %zu, delayed %zu. 800/37/43-frame callbacks matched.\n",
				 reply.firstChange( control ), impact.firstChange( reply ), normal, delayed );
}
