// Saint Orra Foundry. Original Maya 2027 yarn printer. C++20 on Apple Silicon.
// Only the Maya owner's thread resolves the drawing or publishes a result.
#include "Encode.hpp"
#include "Spindle.hpp"
#include "Jobs.hpp"
#include <maya/MArgList.h>
#include <maya/MFnPlugin.h>
#include <maya/MPxCommand.h>
#include <maya/MGlobal.h>
#include <chrono>
#include <cstdlib>
#include <locale>
#include "Scene.hpp"
#include "Measure.hpp"
#include "Service.hpp"
#include <type_traits>

namespace orra::weaver {
using namespace orra::print;
using orra::spindle::Sample;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
static double elapsed( Clock::time_point start ) {
	return std::chrono::duration<double>( Clock::now() - start ).count();
}
static Byte linear( float x ) {
	return Byte( std::floor( 255.f * std::clamp( x, 0.f, 1.f ) + .5f ) );
}
static Byte colour( float x ) {
	return linear( x <= .0031308f ? x * 12.92f : 1.055f * std::pow( x, 1.f / 2.4f ) - .055f );
}
static std::array<Byte, planes> quantize( Sample q ) {
	const float d = q.dx * q.dx + q.dy * q.dy;
	require( std::abs( d - 1.f ) < .0002f && std::isfinite( q.r + q.g + q.b ) && q.height >= 0 &&
				 q.height <= 1 && q.roughness >= 0 && q.roughness <= 1 && q.opacity >= 0 && q.opacity <= 1,
			 "Invalid yarn response" );
	const unsigned z = unsigned( std::floor( 65535.f * q.height + .5f ) );
	return { colour( q.r ), colour( q.g ),		   colour( q.b ),	   Byte( z >> 8 ),
			 Byte( z ),		linear( q.roughness ), linear( q.opacity ) };
}
static bool hex( std::string_view text, size_t n ) {
	return text.size() == n && text.find_first_not_of( "0123456789abcdef" ) == std::string_view::npos;
}
static Identity identity( const std::string& text ) {
	require( hex( text, 32 ), "Expected 32 lowercase UUID digits" );
	Identity id;
	for ( size_t i = 0; i < id.size(); ++i )
		id[i] = Byte( std::stoul( text.substr( i * 2, 2 ), nullptr, 16 ) );
	return id;
}
static Bytes read( const fs::path& path, size_t maximum ) {
	const auto n = fs::file_size( path );
	require( n && n <= maximum, "Unexpected packet extent" );
	Bytes data( static_cast<size_t>( n ) );
	std::ifstream in( path, std::ios::binary );
	require( bool( in.read( reinterpret_cast<char*>( data.data() ), std::streamsize( n ) ) ),
			 "Could not read plate input" );
	return data;
}
static void publish( const fs::path& file, const Bytes& data, bool replace ) {
	const fs::path part = file.string() + ".part";
	require( replace || !fs::exists( file ), "Already printed" );
	std::ofstream out( part, std::ios::binary | std::ios::trunc );
	out.write( reinterpret_cast<const char*>( data.data() ), std::streamsize( data.size() ) );
	out.close();
	require( bool( out ), "Incomplete temporary print" );
	fs::rename( part, file );
}
// Each paused job commits exactly the finished global rows of each plane.
// SHA-256 identity includes the sampler, scene, actual reopened data and side.
static void checkpoint( const fs::path& file, const std::string& key, unsigned w, unsigned y, const Bytes& p ) {
	const size_t bytes = size_t( w ) * y, n = size_t( w ) * w;
	Bytes packet = { 'W', 'S', 'P', '1' };
	packet.reserve( 80 + bytes * planes );
	packet.insert( packet.end(), key.begin(), key.end() );
	auto number = [&]( unsigned v ) {
		for ( unsigned k = 0; k < 4; ++k )
			packet.push_back( Byte( v >> ( k * 8 ) ) );
	};
	number( w );
	number( y );
	for ( int i = 0; i < planes; ++i )
		packet.insert( packet.end(), p.data() + i * n, p.data() + i * n + bytes );
	number( checksum( packet.data(), packet.size() ) );
	publish( file, packet, true );
}
static unsigned restore( const fs::path& file, const std::string& key, unsigned w, Bytes& p ) {
	if ( !fs::exists( file ) )
		return 0;
	const size_t n = size_t( w ) * w;
	auto packet = read( file, 80 + n * planes );
	require( packet.size() >= 80 && !std::memcmp( packet.data(), "WSP1", 4 ) &&
				 !std::memcmp( packet.data() + 4, key.data(), 64 ),
			 "Wrong checkpoint registration" );
	auto number = [&]( size_t offset ) {
		uint32_t x;
		std::memcpy( &x, packet.data() + offset, 4 );
		return x;
	};
	unsigned rows = number( 72 );
	require( number( 68 ) == w && rows > 0 && rows < w && packet.size() == 80 + size_t( w ) * rows * planes &&
				 number( packet.size() - 4 ) == checksum( packet.data(), packet.size() - 4 ),
			 "Torn checkpoint" );
	const size_t prefix = size_t( w ) * rows;
	for ( int i = 0; i < planes; ++i )
		std::memcpy( p.data() + n * i, packet.data() + 76 + prefix * i, prefix );
	return rows;
}
template <class Cloth>
static void exposure( const Cloth& cloth, Bytes& p, size_t side, size_t start, size_t rows, size_t workers ) {
	const size_t n = side * side;
	const float inv = 1.f / float( side );
	// No MObject, file handle, scene access or order-dependent reduction.
	const bool done = orra::jobs::parallelFor( workers, 1, [&]( size_t lane ) {
		for ( size_t j = start + lane; j < start + rows; j += workers ) {
			const float v = ( float( j ) + .5f ) * inv;
			for ( size_t i = 0; i < side; ++i ) {
				float u = ( float( i ) + .5f ) * inv;
				auto q = quantize( cloth.sample( u, v, unsigned( side ) ) );
				for ( size_t k = 0; k < q.size(); ++k )
					p[k * n + j * side + i] = q[k];
			}
		}
	} );
	require( done, "Interrupted sample range" );
}
template <class Cloth> static void orientation( const Cloth& cloth, const Bytes& p, size_t side ) {
	// Incommensurate positions include edge texels, both row orders and cuts.
	for ( size_t j : { size_t( 0 ), side / 13, side / 3, side / 2, side - 1 } ) {
		for ( size_t i : { size_t( 0 ), side / 17, side / 5, side / 2, side - 1 } ) {
			float u = ( i + .5f ) / side, v = ( j + .5f ) / side;
			if constexpr ( std::is_same_v<Cloth, orra::spindle::Cloth> ) {
				u -= 2;
				v += 1;
			}
			auto q = quantize( cloth.sample( u, v, unsigned( side ) ) );
			for ( size_t k = 0; k < q.size(); ++k )
				require( p[k * side * side + j * side + i] == q[k],
						 "Axis, CRC or origin does not match drawing" );
		}
	}
}
template <class Cloth> static std::string run( const MArgList& args ) {
	const auto start = Clock::now();
	require( std::getenv( "ORRA_JOB_FD" ) && args.length() == 12, "Use the reserved Foundry print job" );
	const std::string surface = args.asString( 0 ).asChar();
	const fs::path input = args.asString( 1 ).asChar();
	const fs::path work = args.asString( 2 ).asChar();
	const std::string uid = args.asString( 3 ).asChar();
	const unsigned side = unsigned( args.asInt( 4 ) );
	Info info{ identity( uid ),
			   side,
			   side,
			   float( args.asDouble( 5 ) ),
			   float( args.asDouble( 6 ) ),
			   float( args.asDouble( 7 ) ) };
	const std::string key = args.asString( 8 ).asChar();
	const unsigned workers = unsigned( args.asInt( 9 ) );
	const double seconds = args.asDouble( 10 );
	const unsigned limit = unsigned( args.asInt( 11 ) );
	require( valid( info ) && ( side == 2048 || side == 4096 ) && workers && workers <= 8 && seconds > 0 &&
				 seconds <= 48 && limit <= side && hex( key, 64 ) && fs::is_directory( work ),
			 "Unsupported chart, worker count, budget or key" );
	const auto src = read( input, 8u << 20 );
	Cloth cloth;
	std::string error;
	if constexpr ( std::is_same_v<Cloth, Panel> ) {
		cloth.read( work / "Service.txt", uid, info.widthCm, info.heightCm, info.depthCm );
		if ( !cloth.stock().loadBytes( src, cloth.source, cloth.stockW(), cloth.stockH(), cloth.stockDepth(),
									   error ) )
			throw std::runtime_error( error );
		scene::compare( surface, cloth.source, src );
		cloth.verifyScene( surface, uid );
	} else {
		if ( !cloth.loadBytes( src, uid, info.widthCm, info.heightCm, info.depthCm, error ) )
			throw std::runtime_error( error );
		scene::compare( surface, uid, src );
	}
	const fs::path packet = work / "plate.pnt", partial = work / "Rows.wsp";
	const size_t n = size_t( side ) * side;
	Bytes pixels, output;
	unsigned from = 0;
	if ( !fs::exists( packet ) ) {
		pixels.resize( n * planes );
		from = restore( partial, key, side, pixels );
		unsigned y = from;
		do {
			unsigned rows = std::min( 32u, side - y );
			if ( limit )
				rows = std::min( rows, limit - ( y - from ) );
			exposure( cloth, pixels, side, y, rows, workers );
			y += rows;
		} while ( y < side && elapsed( start ) < seconds && ( !limit || y - from < limit ) );
		if ( y < side ) {
			checkpoint( partial, key, side, y, pixels );
			std::ostringstream pause;
			pause.imbue( std::locale::classic() );
			pause << R"({"complete":false,"fromRow":)" << from << R"(,"nextRow":)" << y << R"(,"graphSeconds":)"
				  << elapsed( start ) << '}';
			return pause.str();
		}
	} else {
		output = read( packet, sizeof( Header ) + n * planes * 2 );
	}
	double graph = elapsed( start );
	const bool fresh = output.empty();
	if ( fresh )
		require( encode( info, pixels, output ), "PNT2 encoding failed" );
	Bytes decoded;
	Info actual{};
	require( unpack( output, info.id, actual, decoded ) && actual == info && ( !fresh || pixels == decoded ),
			 "PNT2 reconstruction differs from source" );
	orientation( cloth, decoded, side );
	testPeriods();
	Study stats( decoded, side, info.depthCm );
	require( !stats.aliased && stats.height.count && stats.height.sigma() > 0 && stats.colour.sigma() > 0 &&
				 stats.roughness.sigma() > 0,
			 "Repeated, flat or invisible texture" );
	if ( fresh )
		publish( packet, output, false );
	if ( fs::exists( partial ) )
		fs::remove( partial );
	std::ostringstream result;
	result.imbue( std::locale::classic() );
	result << std::setprecision( 10 ) << R"({"complete":true,"size":)" << output.size() << R"(,"side":)" << side
		   << R"(,"fromRow":)" << from << R"(,"samples":)" << n << R"(,"checksum":)"
		   << checksum( decoded.data(), decoded.size() ) << R"(,"strands":)" << cloth.strands()
		   << R"(,"sections":)" << cloth.sections() << R"(,"entries":)" << cloth.entries()
		   << R"(,"graphSeconds":)" << graph << R"(,"packSeconds":)" << elapsed( start ) - graph
		   << stats.result() << '}';
	return result.str();
}
template <class Cloth> class Weaver final : public MPxCommand {
public:
	static void* create() { return new Weaver; }
	MStatus doIt( const MArgList& args ) override {
		try {
			const auto result = run<Cloth>( args );
			setResult( MString( result.c_str() ) );
			return MS::kSuccess;
		} catch ( const std::exception& e ) {
			MGlobal::displayError( e.what() );
			return MS::kFailure;
		}
	}
};
} // namespace orra::weaver

MStatus initializePlugin( MObject obj ) {
	MFnPlugin plugin( obj, "Saint Orra", "1.1", "Any" );
	MStatus first = plugin.registerCommand( "orraWeave", orra::weaver::Weaver<orra::spindle::Cloth>::create );
	if ( !first )
		return first;
	MStatus second =
		plugin.registerCommand( "orraWorkedCloth", orra::weaver::Weaver<orra::weaver::Panel>::create );
	if ( !second )
		plugin.deregisterCommand( "orraWeave" );
	return second;
}
MStatus uninitializePlugin( MObject obj ) {
	MFnPlugin plugin( obj );
	const auto first = plugin.deregisterCommand( "orraWorkedCloth" );
	const auto second = plugin.deregisterCommand( "orraWeave" );
	return first ? second : first;
}
