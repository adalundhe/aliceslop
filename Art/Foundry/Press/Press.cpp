// Saint Orra Foundry. Evaluate the live Maya graphs at the exact texel
// centres of one physical material chart. No intermediate proxy or image.
#include "Encode.hpp"
#include <maya/MArgList.h>
#include <maya/MFloatArray.h>
#include <maya/MFloatMatrix.h>
#include <maya/MFloatPointArray.h>
#include <maya/MFloatVectorArray.h>
#include <maya/MFnPlugin.h>
#include <maya/MGlobal.h>
#include <maya/MPxCommand.h>
#include <maya/MRenderUtil.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
namespace {
using namespace orra::print;
namespace fs = std::filesystem;
Byte unorm( float x ) {
	return Byte( std::floor( 255.f * std::clamp( x, 0.f, 1.f ) + .5f ) );
}
Byte transfer( float x ) {
	return unorm( x <= .0031308f ? 12.92f * x : 1.055f * std::pow( x, 1.f / 2.4f ) - .055f );
}
unsigned digit( char n ) {
	if ( n >= '0' && n <= '9' )
		return unsigned( n - '0' );
	if ( n >= 'a' && n <= 'f' )
		return 10u + unsigned( n - 'a' );
	return 16;
}
bool identity( const std::string& hex, Identity& id ) {
	if ( hex.size() != 32 )
		return false;
	for ( size_t j = 0; j < 16; ++j ) {
		unsigned hi = digit( hex[2 * j] ), lo = digit( hex[2 * j + 1] );
		if ( hi >= 16 || lo >= 16 )
			return false;
		id[j] = Byte( 16 * hi + lo );
	}
	return id != Identity{};
}
MStatus fail( const char* reason ) {
	MGlobal::displayError( reason );
	return MS::kFailure;
}
bool read( const MString& plug, MFloatArray& u, MFloatArray& v, MFloatArray& size, MFloatVectorArray& output ) {
	MFloatMatrix m;
	MFloatVectorArray transparency;
	MStatus s = MRenderUtil::sampleShadingNetwork( plug, static_cast<int>( u.length() ), false, false, m,
												   nullptr, &u, &v, nullptr, nullptr, nullptr, nullptr, &size,
												   output, transparency );
	return s && output.length() == u.length();
}
bool publish( const fs::path& path, const Bytes& encoded ) {
	if ( path.empty() || fs::exists( path ) || !fs::is_directory( path.parent_path() ) )
		return false;
	const auto work = fs::path( path.string() + ".pending" );
	if ( fs::exists( work ) )
		return false;
	std::ofstream out( work, std::ios::out | std::ios::binary );
	if ( !out )
		return false;
	out.write( reinterpret_cast<const char*>( encoded.data() ), encoded.size() );
	out.close();
	if ( !out )
		return false;
	std::error_code ec;
	fs::rename( work, path, ec );
	return !ec;
}
class Plate final : public MPxCommand {
public:
	static void* create() { return new Plate; }
	MStatus doIt( const MArgList& args ) override {
		using clock = std::chrono::steady_clock;
		auto begin = clock::now();
		if ( !std::getenv( "ORRA_JOB_FD" ) || args.length() != 9 )
			return fail( "Use the registered Maya Foundry launcher with two plugs, output, ID, extent, "
						 "centimetres and coverage" );
		const auto tint = args.asString( 0 ), detail = args.asString( 1 );
		const auto path = fs::path( args.asString( 2 ).asChar() );
		const int side = args.asInt( 4 );
		const bool coverage = args.asInt( 8 ) != 0;
		Info meta{ {},
				   uint32_t( side ),
				   uint32_t( side ),
				   float( args.asDouble( 5 ) ),
				   float( args.asDouble( 6 ) ),
				   float( args.asDouble( 7 ) ) };
		if ( !identity( args.asString( 3 ).asChar(), meta.id ) || !valid( meta ) || fs::exists( path ) )
			return fail( "Invalid material dimensions, ID or existing destination" );
		const size_t n = side * side;
		Bytes pixels( n * planes );
		// Keep Maya's shader working set bounded. Every stripe has the same
		// footprint and texel spacing as its neighbours. Do not restart UVs.
		const unsigned stripe = std::min<unsigned>( 32768, n );
		MFloatArray u( stripe, 0.f ), v( stripe, 0.f ), width( stripe, 1.f / float( side ) );
		const float scale = 1.f / float( side );
		float lmin = 1.e30f, lmax = -lmin, hmin = lmin, hmax = lmax;
		for ( size_t base = 0; base < n; base += stripe ) {
			for ( unsigned k = 0; k < stripe; ++k ) {
				const size_t j = base + k;
				u[k] = ( float( j % side ) + .5f ) * scale;
				v[k] = ( float( j / side ) + .5f ) * scale;
			}
			MFloatVectorArray light, material;
			if ( !read( tint, u, v, width, light ) || !read( detail, u, v, width, material ) )
				return fail( "Failed Maya shading evaluation" );
			for ( unsigned k = 0; k < stripe; ++k ) {
				const MFloatVector a = light[k], b = material[k];
				if ( !std::isfinite( a.x + a.y + a.z + b.x + b.y + b.z ) || b.x < -.0001f || b.x > 1.0001f ||
					 b.y < -.0001f || b.y > 1.0001f || ( coverage && ( b.z < -.0001f || b.z > 1.0001f ) ) )
					return fail( "Missing, nonfinite or unbounded surface response" );
				const size_t j = base + k;
				const unsigned height = unsigned( std::floor( 65535.f * std::clamp( b.x, 0.f, 1.f ) + .5f ) );
				pixels[j] = transfer( a.x );
				pixels[j + n] = transfer( a.y );
				pixels[j + 2 * n] = transfer( a.z );
				pixels[j + 3 * n] = Byte( height >> 8 );
				pixels[j + 4 * n] = Byte( height );
				pixels[j + 5 * n] = unorm( b.y );
				pixels[j + 6 * n] = coverage ? unorm( b.z ) : 255;
				lmin = std::min( lmin, a.x );
				lmax = std::max( lmax, a.x );
				hmin = std::min( hmin, b.x );
				hmax = std::max( hmax, b.x );
			}
		}
		if ( hmax - hmin < .001f || lmax - lmin < .001f )
			return fail( "The selected material has lost its shading graph" );
		auto evaluated = clock::now();
		Bytes output;
		if ( !encode( meta, pixels, output ) )
			return fail( "PNT2 encoding failure" );
		Info check{};
		Bytes verify;
		if ( !unpack( output, meta.id, check, verify ) || !( check == meta ) || verify != pixels )
			return fail( "Reconstructed chart does not match source" );
		if ( !publish( path, output ) )
			return fail( "Unable to write chart" );
		auto done = clock::now();
		const auto s = []( auto a, auto b ) { return std::chrono::duration<double>( b - a ).count(); };
		char result[400]{};
		std::snprintf(
			result, sizeof( result ),
			R"({"size":%zu,"side":%i,"graphSeconds":%.6f,"packSeconds":%.6f,"heightSpan":%.7f,"redSpan":%.7f,"checksum":%u})",
			output.size(), side, s( begin, evaluated ), s( evaluated, done ), hmax - hmin, lmax - lmin,
			checksum( pixels.data(), pixels.size() ) );
		setResult( result );
		return MS::kSuccess;
	}
};
} // namespace
MStatus initializePlugin( MObject obj ) {
	MFnPlugin plugin( obj, "Saint Orra", "1.0", "Any" );
	return plugin.registerCommand( "orraPrint", Plate::create );
}
MStatus uninitializePlugin( MObject obj ) {
	return MFnPlugin( obj ).deregisterCommand( "orraPrint" );
}
