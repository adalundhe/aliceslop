// Exercise the cooked bindings over the Studio transport. The Metal unit
// suite checks the stencil. Here we check the clock, inputs and reported result.
#include "Engine/Testing/OrraTestRunner.hpp"
#include "Game/Runtime/ProjectConfig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace engine::core;
using namespace engine::testing;

void check( bool ok, std::string_view why ) {
	if ( !ok )
		throw std::runtime_error( std::string( why ) );
}

const ConfigValue& field( const ConfigObject& object, std::string_view key ) {
	auto* entry = object.find( key );
	if ( !entry )
		throw std::runtime_error( "Missing Studio response field " + std::string( key ) );
	return *entry;
}

double finiteSample( const ConfigValue& value ) {
	check( value.isNumber() && std::isfinite( value.asNumber() ), "Non-finite or missing sample" );
	return value.asNumber();
}

struct Street {
	std::array<double, 64> depths{};
	double integrated = 0., pending = 0., end = 0., pitch = 0., length = 0., volume = 0.;
	double mm( size_t begin = 0, size_t count = 64 ) const {
		return std::accumulate( depths.begin() + begin, depths.begin() + begin + count, 0. ) * 1000. /
			   double( count );
	}
};

Street run( UnixSocketJsonRpcClient& client, uint32_t timeoutMs, int hz, std::string_view seconds,
			std::string_view input, std::string_view extra = {} ) {
	const std::string params = R"({"id":"Physics/Fluids/FluidGasCompute","rate":)" + std::to_string( hz ) +
							   R"(,"seconds":)" + std::string( seconds ) +
							   R"(,"input":{"columnDepthM":0,"filmDepthM":0.01,)" + std::string( input ) + "}" +
							   std::string( extra ) + "}";
	auto reply = client.call( "bind.run", params, timeoutMs );
	check( reply.ok() && reply.resultObject(), reply.transportError + reply.errorMessage + " for " + params );
	const auto& res = *reply.resultObject();
	check( !res.find( "faults" ), "Binding rejected a valid street protocol" );
	const auto& series = field( res, "curves" ).asObject();
	check( !series.find( "stopped" ) && !series.find( "faults" ),
		   "Studio stopped before the requested endpoint" );
	const auto& x = field( series, "x" ).asArray();
	check( !x.empty() && x.size() <= 600, "Missing or oversized presentation series" );
	const auto& answer = field( res, "answer" ).asObject();
	Street out;
	out.end = finiteSample( x[x.size() - 1] );
	out.integrated = finiteSample( field( answer, "integratedSeconds" ) );
	out.pending = finiteSample( field( answer, "pendingRainM" ) );
	out.pitch = finiteSample( field( answer, "cellPitchM" ) );
	out.length = finiteSample( field( answer, "streetLengthM" ) );
	out.volume = finiteSample( field( answer, "waterVolumeM3" ) );
	const auto& h = field( answer, "depthM" ).asArray();
	check( h.size() == out.depths.size(), "Incomplete street section" );
	for ( size_t i = 0; i < h.size(); ++i ) {
		out.depths[i] = finiteSample( h[i] );
		check( out.depths[i] >= 0., "Negative mobile depth" );
	}
	return out;
}

void verify( UnixSocketJsonRpcClient& client, const UnixRpcContractSpec& spec ) {
	auto play = [&]( int hz, std::string_view seconds, std::string_view input, std::string_view config ) {
		return run( client, spec.callTimeoutMs, hz, seconds, input, config );
	};
	constexpr std::string_view wet = R"("fallM":0,"rainRateMps":0.0003)";
	constexpr std::string_view grade = R"("fallM":0.24609375,"gravityMps2":9.80665,"manningN":0.015)";
	constexpr std::string_view accurate =
		R"(,"config":{"swe_dt_s":0.005,"swe_dx_m":0.25,"swe_vorticity_eps":0,"swe_viscosity_m2_s":0.000001})";
	constexpr std::string_view base = R"(,"config":{"swe_dt_s":0.016666668})";
	const auto zero = play( 120, "2", R"("fallM":0.24609375,"gravityMps2":0)", accurate );
	check( std::all_of( zero.depths.begin(), zero.depths.end(),
						[]( double h ) { return std::abs( h - .01 ) < 1.e-8; } ),
		   "A slope accelerated with gravity disabled" );
	const auto wide = play( 120, "2", R"("fallM":0.24609375,"gravityMps2":0)",
							R"(,"config":{"swe_dx_m":0.5,"swe_dt_s":0.005})" );
	check( zero.pitch == .25 && wide.pitch == .5 && zero.length == 16. && wide.length == 32. &&
			   std::abs( zero.volume - 2.56 ) < 1.e-6 && std::abs( wide.volume - 10.24 ) < 1.e-6 &&
			   zero.depths == wide.depths,
		   "Street sample spacing or mobile volume ignored the active grid" );
	auto desc =
		client.call( "bind.describe", R"({"id":"Physics/Fluids/FluidGasCompute"})", spec.callTimeoutMs );
	check( desc.ok() && desc.resultObject(), "Missing Studio hydraulic description" );
	const auto& axes = field( *desc.resultObject(), "axes" ).asObject();
	const auto& axis = field( axes, "depthM" ).asObject();
	check( field( axis, "along" ).asString() == "cellIndex" && finiteSample( field( axis, "first" ) ) == 0. &&
			   finiteSample( field( axis, "last" ) ) == double( zero.depths.size() - 1 ),
		   "The depth chart spans the wrong sample positions" );
	Street first;
	for ( const int hz : { 24, 60, 120 } ) {
		const auto rain = play( hz, "2", wet, base );
		check( std::abs( rain.integrated - 2. ) < 1.e-8 && rain.pending == 0. &&
				   std::abs( rain.mm() - 10.6 ) < .0001,
			   "Rain inventory depends on presentation rate" );
		const auto ramp = play( hz, "8", grade, accurate );
		check( std::abs( ramp.integrated - 8. ) < 1.e-8 && std::abs( ramp.mm() - 10. ) < .001 &&
				   std::abs( ramp.volume - zero.volume ) < .00002 && ramp.mm( 0, 10 ) < 5. &&
				   ramp.mm( 54, 10 ) > 15.,
			   "Insufficient transport on a wet grade" );
		if ( hz == 24 )
			first = ramp;
		else
			check( first.depths == ramp.depths, "Changing display rate changed the solved field" );
		std::printf( "Studio %d Hz: received %.6f mm, upper %.6f lower %.6f mean %.6f mm\n", hz,
					 rain.mm() - 10., ramp.mm( 0, 10 ), ramp.mm( 54, 10 ), ramp.mm() );
	}
	const auto pulse = play(
		120, "0.25", wet,
		R"(,"config":{"swe_dt_s":0.016666668},"over":{"rainRateMps":[{"at":0,"value":0.0006},{"at":0.008333333333333333,"value":0}]})" );
	check( std::abs( pulse.mm() - 10.005 ) < .000002, "A substep pulse was lost or duplicated" );
	const auto tail = play( 60, "10.016666666666667", wet, base );
	check( std::abs( tail.end - 601. / 60. ) < 1.e-5 && std::abs( tail.integrated - 601. / 60. ) < 1.e-7,
		   "Decimation dropped the last physical step" );
}

} // namespace
int main( int argc, char** argv ) {
	try {
		const auto settings = game::orra::runtime::projectRegistry();
		const auto& cfg = *requireConfigOrThrow( OrraTestRunnerConfig::loadDefaultConfig( *settings ) );
		auto spec = cfg.makeBindContractSpec();
		check( argc <= 2, "Expected at most one bindings executable" );
		if ( argc == 2 )
			spec.binaryPath = argv[1];
		check( std::filesystem::is_regular_file( spec.binaryPath ),
			   "Build the Studio bindings or pass the product path" );
		UnixSocketJsonRpcClient client;
		std::string why;
		if ( !client.startServer( std::filesystem::absolute( spec.binaryPath ), spec.extraArgs, {},
								  spec.readyTimeoutMs, spec.pollIntervalMs, spec.maxFrameBytes, &why ) )
			throw std::runtime_error( why );
		const auto hello = client.hello( "fluid-binding-test", "test", "1", cfg.jsonRpcHandshakeTimeoutMs );
		check( hello.ok(), hello.transportError + hello.errorMessage );
		verify( client, spec );
		client.close( spec.quitMethod, spec.gracefulShutdownMs );
		std::puts( "Studio hydraulic clock and gravity passed" );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FluidBinding: %s\n", e.what() );
		return 1;
	}
}
