// Saint Orra Foundry. Evaluate the live Maya graphs at the exact texel
// centres of one physical material chart. No intermediate proxy or image.
#include "Encode.hpp"
#include "Game/Materials/Delivery/SectionTransfer.h"
#include "Game/Materials/Delivery/Area.h"
#include <sstream>
#include <locale>
#include <vector>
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
// Evaluate both connected plugs in one Maya dependency-graph request.
// The shader has no lights or transformations. The transparency socket
// carries the second linear vector only during sampling. It never replaces
// the authored opacity pin, which remains independently examined below.
bool components( const MString& group, MFloatArray& u, MFloatArray& v, MFloatArray& width,
                 MFloatVectorArray& pigment, MFloatVectorArray& relief ) {
    MFloatMatrix camera;
    const auto valid=MRenderUtil::sampleShadingNetwork(group,static_cast<int>(u.length()),
        false,false,camera,nullptr,&u,&v,nullptr,nullptr,nullptr,nullptr,&width,pigment,relief);
    return valid && pigment.length()==u.length() && relief.length()==u.length();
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
		if ( !std::getenv( "ORRA_JOB_FD" ) || ( args.length() != 9 && args.length() != 10 && args.length() != 12 ) )
			return fail( "Use the registered Maya Foundry launcher with two plugs, output, ID, extent, "
						 "centimetres and coverage" );
		const auto group = args.asString( 0 );
        if(args.asString(1)!="MayaSourcePair")return fail("Unregistered measurement surface");
        // Optical plates are admitted only if the native graph and the
        // registered transfer agree at every encoded section. No calibration
        // data, artist state or arbitrary closure is inferred from pigment.
        const bool liquid = args.length() == 12;
        MString scatter;
        std::vector<orra::material::ScatterRGB> curve;
        float errorLimit = 0.f, peakError = 0.f;
        if ( liquid ) {
            scatter = args.asString( 9 );
            const int tolerance = args.asInt( 10 );
            if ( !scatter.length() || tolerance < 0 || tolerance > 65535 )
                return fail( "Missing optical source or invalid precision" );
            errorLimit = float( tolerance ) / 65535.f;
            std::istringstream text( args.asString( 11 ).asChar() );
            text.imbue( std::locale::classic() );
            for (;;) {
                text >> std::ws;
                if ( text.eof() ) break;
                orra::material::ScatterRGB colour{};
                if ( !( text >> colour.red >> colour.green >> colour.blue ) || curve.size() >= 65536 )
                    return fail( "Malformed signed section response" );
                for ( unsigned c=0; c<3; ++c ) {
                    const float a = colour.channel( c );
                    if ( !( a>=0.f && a<=1.f ) ) return fail( "Invalid transmission colour" );
                }
                curve.push_back( colour );
            }
            if ( curve.size() < 3 ) return fail( "Incomplete section response" );
        }
		const auto path = fs::path( args.asString( 2 ).asChar() );
		const int side = args.asInt( 4 );
		const bool coverage = args.asInt( 8 ) != 0;
        const bool measured = args.length()==10;
        const MString field = measured ? args.asString(9) : MString();
        const bool unit = measured && field=="unit";
        if (measured && (!coverage || !field.length()))
            return fail("Invalid native aperture request");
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
			MFloatVectorArray light, material, fog, alpha;
            if (measured && !unit && !read(field,u,v,width,alpha))
                return fail("Failed to sample the opacity owner");
            if ( liquid && !read( scatter, u, v, width, fog ) )
                return fail( "Sampling transmission scatter failed" );
			if ( !components( group, u, v, width, light, material ) )
				return fail( "Failed Maya shading evaluation" );
			for ( unsigned k = 0; k < stripe; ++k ) {
				const MFloatVector a = light[k], b = material[k];
				if ( !std::isfinite( a.x + a.y + a.z + b.x + b.y + b.z ) || b.x < -.0001f || b.x > 1.0001f ||
					 b.y < -.0001f || b.y > 1.0001f || ( coverage && ( b.z < -.0001f || b.z > 1.0001f ) ) )
					return fail( "Missing, nonfinite or unbounded surface response" );
				const size_t j = base + k;
				const unsigned height = unsigned( std::floor( 65535.f * std::clamp( b.x, 0.f, 1.f ) + .5f ) );
                if ( liquid ) {
                    const auto q = orra::material::sampleSection( curve.data(), unsigned( curve.size() - 1 ),
                                                                 float( height ) / 65535.f );
                    for ( unsigned c=0; c<3; ++c ) {
                        const float sample = fog[k][c];
                        if ( !( sample >= 0.f && sample <= 1.f ) ) return fail( "Invalid measured scatter" );
                        peakError = std::max( peakError, std::abs( q.channel( c ) - sample ) );
                    }
                }
				pixels[j] = transfer( a.x );
				pixels[j + n] = transfer( a.y );
				pixels[j + 2 * n] = transfer( a.z );
				pixels[j + 3 * n] = Byte( height >> 8 );
				pixels[j + 4 * n] = Byte( height );
				pixels[j + 5 * n] = unorm( b.y );
				pixels[j + 6 * n] = coverage ? unorm( b.z ) : 255;
                if (measured) {
                    if (unit) {
                        if (b.z!=1.f) return fail("Nonunit opaque backing");
                    } else {
                        for(unsigned c=0;c<3;++c) {
                            const float v0=alpha[k][c];
                            if (!(v0>=-.0001f && v0<=1.0001f) ||
                                unorm(v0)!=pixels[j+6*n] || std::abs(v0-b.z)>1.e-5f)
                                return fail("Opacity and reading disagree at the chart footprint");
                        }
                    }
                }
				lmin = std::min( lmin, a.x );
				lmax = std::max( lmax, a.x );
				hmin = std::min( hmin, b.x );
				hmax = std::max( hmax, b.x );
			}
		}
		if ( hmax - hmin < .001f || lmax - lmin < .001f )
			return fail( "The selected material has lost its shading graph" );
        if ( peakError > errorLimit ) {
            std::cerr << "Transmission scatter differs from the printed section: " << peakError
                      << ", expected at most " << errorLimit << std::endl;
            return fail( "Unrepresentable transfer at this print precision" );
        }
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
        std::string stamp(result);
        if (measured) {
            const auto q=orra::stockroom::delivery::measureMask(verify.data()+6*n,uint32_t(side),1,size_t(side));
            if (q.n!=n) return fail("Invalid alpha readback extent");
            stamp.pop_back();
            char proof[304]{};
            const int wrote=std::snprintf(proof,sizeof(proof),
                R"(,"coverageProof":{"schema_version":1,"plane":6,"n":%u,"zero":%u,"partial":%u,"full":%u,"aboveHalf":%u,"sum":%llu,"crc32":%u}})",
                q.n,q.zero,q.partial,q.full,q.aboveHalf,static_cast<unsigned long long>(q.sum),q.checksum);
            if(wrote<0 || size_t(wrote)>=sizeof(proof))return fail("Invalid area statistics");
            stamp+=proof;
        }
        if ( liquid ) {
            stamp.pop_back();
            char proof[140]{};
            std::snprintf( proof, sizeof( proof ), R"(,"scatterPeakError":%.9g,"scatterSamples":%zu})",
                           double( peakError ), n );
            stamp += proof;
        }
        setResult( stamp.c_str() );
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
