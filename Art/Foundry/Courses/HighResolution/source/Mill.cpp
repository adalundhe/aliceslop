// Mill grain and physical defects in chart coordinates inside Maya.
// Maya's file texture reader can quantize even float TIFFs to eight bits.
// Keep high and low bytes separate until a linear DG node combines them.
#include "Mould.hpp"
#include "Quarter.hpp"
#include "Bend.hpp"
#include "Cleave.hpp"
#include "Fired.hpp"
#include "Wrought.hpp"
#include "Stone.hpp"
#include "Organic.hpp"
#include "Dispatch.hpp"
#include <maya/MArgList.h>
#include <maya/MFnPlugin.h>
#include <maya/MGlobal.h>
#include <maya/MImage.h>
#include <maya/MPxCommand.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>
namespace {
using namespace orra::section;
namespace fs = std::filesystem;
MStatus reject( const char* reason ) {
	MGlobal::displayError( reason );
	return MS::kFailure;
}
struct Field {
	int side;
	Spec spec;
	MImage high, low;
	unsigned char* hi;
	unsigned char* lo;
	std::atomic<bool> failed = false;
	Field( int size, Spec s ) : side( size ), spec( s ) {
		for ( MImage* m : { &high, &low } ) {
			if ( !m->create( side, side, 4, MImage::kByte ) )
				throw std::runtime_error( "Maya material buffers unavailable" );
			m->setRGBA( true );
		}
		hi = high.pixels();
		lo = low.pixels();
		if ( !hi || !lo )
			throw std::runtime_error( "Missing Maya material field" );
	}
	template <class T, class... Args> void fill(Args... args) {
        const T stock(spec,args...);
		constexpr int workers = 6;
		// Maya calls stay on the main thread. Each worker has disjoint
		// pixel rows and observes the same immutable structure.
		{
			struct Grid {
				std::array<std::thread, workers> workersByRow;
				~Grid() {
					for ( auto& row : workersByRow )
						if ( row.joinable() )
							row.join();
				}
			} grid{};
			for ( int i = 0; i < workers; ++i )
				grid.workersByRow[i] = std::thread( [&, i]() {
					for ( int y = i; y < side; y += workers ) {
						const float py = ( y + .5f ) * spec.pitchMmY;
						for ( int x = 0; x < side; ++x ) {
							const auto result = stock.sample( ( x + .5f ) * spec.pitchMmX, py );
							const size_t offset = ( size_t( side ) * size_t( y ) + size_t( x ) ) * 4;
							unsigned c = 0;
							for ( float t : { result.pigment, result.height, result.scatter } ) {
								if ( !( t >= 0.f && t <= 1.f ) ) {
									failed.store( true );
									return;
								}
								const unsigned code = unsigned( t * 65535.f + .5f );
								hi[offset + c] = static_cast<unsigned char>( code >> 8 );
								lo[offset + c] = static_cast<unsigned char>( code & 255u );
								++c;
							}
							hi[offset + 3] = lo[offset + 3] = 255;
						}
					}
				} );
		}
		if ( failed.load() )
			throw std::runtime_error( "Invalid material field" );
	}
};
class Mill final : public MPxCommand {
public:
	static void* create() { return new Mill; }
	MStatus doIt( const MArgList& args ) override {
		if ( !std::getenv( "ORRA_JOB_FD" ) || args.length() != 11 )
			return reject( "Use Section.py with a process, two planes, pitch and physical dimensions" );
		const auto mode = std::string( args.asString( 0 ).asChar() );
		auto pathA = args.asString( 1 ), pathB = args.asString( 2 );
		const int side = args.asInt( 3 );
		if ( side < 128 || side > 4096 || ( side & ( side - 1 ) ) )
			return reject( "Expected a power of two in 128..4096" );
		try {
			auto p = fs::path( pathA.asChar() ), q = fs::path( pathB.asChar() );
			if ( fs::exists( p ) || fs::exists( q ) || p.lexically_normal() == q.lexically_normal() ||
				 p.extension() != ".tif" || q.extension() != ".tif" || p.parent_path() != q.parent_path() )
				return reject( "Choose a fresh pair of adjacent .tif fields" );
			auto number = [&]( unsigned i ) -> float {
				MStatus result;
				const float n = static_cast<float>( args.asDouble( i, &result ) );
				if ( !result || !( n > 0.f && n <= 4000.f ) )
					throw std::invalid_argument( "Invalid dimension" );
				return n;
			};
			float w = number( 4 ), h = number( 5 );
			const Spec spec{ w,			  h,		   number( 6 ),
							 number( 7 ), number( 8 ), number( 9 ),
							 w / side,	  h / side,	   static_cast<uint32_t>( args.asInt( 10 ) ) };
			if ( !spec.seed || std::max( w, h ) / spec.spacingMm > 512 ||
				 std::max( w, h ) / std::min( w, h ) > 64 ||
				 std::min( { spec.toothMm, spec.inclusionMm, spec.spacingMm } ) < .005f )
				return reject( "Unregistered field extent or physical seed" );
			Field plate( side, spec );
			if ( mode == "mould" )
				plate.fill<Mould>();
			else if ( mode == "cleave" )
				plate.fill<Cleave>();
			else if ( mode == "quarter" )
				plate.fill<Quarter>();
			else if ( mode == "bend" )
				plate.fill<Bend>();
			else if ( mode == "fired" )
				plate.fill<Fired>();
			else if ( mode == "wrought" )
				plate.fill<Wrought>();
            else if (mode.starts_with("street-")) {
                const auto slot=street::parse(mode);
                if (street::organic(slot)) plate.fill<Organic>(slot);
                else plate.fill<Stone>(slot);
            }
			else
				return reject( "Unknown fabrication process" );
			if ( !plate.high.writeToFile( pathA, "tif" ) || !plate.low.writeToFile( pathB, "tif" ) )
				return reject( "Maya could not write the issued separation pair" );
			setResult( side );
			return MS::kSuccess;
		} catch ( const std::exception& e ) {
			return reject( e.what() );
		}
	}
};
} // namespace
MStatus initializePlugin( MObject obj ) {
	return MFnPlugin( obj, "Saint Orra", "1.0", "Any" ).registerCommand( "orraSection", Mill::create );
}
MStatus uninitializePlugin( MObject obj ) {
	return MFnPlugin( obj ).deregisterCommand( "orraSection" );
}
