// Exercise the optical data at their permanent stock identities, including
// the difference between an omitted feature and an authored zero.
#include "Game/Environment/StockBook.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <filesystem>
#include <string_view>
using namespace orra;
using namespace orra::stockroom;
namespace {
using Bytes = print::Bytes;
void need( bool pass, const char* problem ) {
	if ( !pass )
		throw std::runtime_error( problem );
}
Bytes load( const char* path ) {
	std::ifstream f( path, std::ios::binary | std::ios::ate );
	if ( !f )
		throw std::runtime_error( std::string( "Missing stock file " ) + path );
	const auto n = f.tellg();
	need( n > 0 && n < 0x40000000, "Invalid byte count" );
	Bytes encoded( static_cast<size_t>( n ) );
	f.seekg( 0 );
	f.read( reinterpret_cast<char*>( encoded.data() ), n );
	need( f.good(), "Short plate" );
	return encoded;
}
void catalogue( const Bytes& input, const Book& book ) {
	size_t liquid = 0, ink = 0, plan = 0, fibre = 0, solid = 0, air = 0;
	need( book.find( {} ) == nullptr, "Empty lookup" );
	auto a = book.all();
	for ( const auto& item : a ) {
		need( book.find( item.id ) == &item, "Lookup misbound" );
		const auto& chart = item.chart;
		const auto path = chart.section == Section::OpticalThickness;
		need( ( chart.opticalCmAt( .5f ) > 0 ) == path && ( chart.heightCmAt( .5f ) > 0 ) != path,
			  "Wrong field role" );
		need( chart.opticalCmAt( .5f ) + chart.heightCmAt( .5f ) == chart.spanCm * .5f,
			  "Incorrect physical extent" );
		const auto coat = chart.coatRoughness( .0625f, -1.f );
		if ( chart.coatSharesRoughness )
			need( coat == .0625f, "Varying coat flattened" );
		if ( path )
			++liquid;
		else
			++solid;
		if ( chart.has( EndsPerCm ) )
			++fibre;
		if ( chart.orElse( Transmission, -1 ) < 0 )
			++air;
		if ( chart.orElse( Transmission, -1 ) == 0 )
			++plan;
		if ( chart.orElse( Transmission, -1 ) > 0 )
			++ink;
		need( !item.value( Features ), "Feature bounds" );
	}
	need( solid && liquid && fibre && plan && air && ink, "Incomplete stock sample" );
	size_t rejects = 0;
	auto bad = [&]( const Bytes& bytes ) {
		try {
			Book invalid( bytes );
		} catch ( const std::invalid_argument& ) {
			++rejects;
			return;
		}
		throw std::logic_error( "Invalid input accepted" );
	};
	bad( {} );
	auto cut = input;
	cut.pop_back();
	bad( cut );
	cut = input;
	cut.push_back( 0 );
	bad( cut );
	cut = input;
	cut.back() ^= 1;
	bad( cut );
	cut = input;
	cut[offsetof( Header, tag )] ^= 1;
	bad( cut );
	auto altered = [&]( Record r ) {
		Bytes work = input;
		Header h{};
		std::memcpy( &h, work.data(), sizeof h );
		std::memcpy( work.data() + sizeof h, &r, sizeof r );
		h.checksum = print::checksum( work.data() + sizeof h, h.length );
		h.headerChecksum =
			print::checksum( reinterpret_cast<uint8_t*>( &h ), offsetof( Header, headerChecksum ) );
		std::memcpy( work.data(), &h, sizeof h );
		bad( work );
	};
	Record r = a[0];
	r.scene = {};
	altered( r );
	r = a[0];
	r.registration = {};
	altered( r );
	r = a[0];
	r.id = a[1].id;
	altered( r );
	r = a[0];
	r.chart.authored |= 1u << Features;
	altered( r );
	r = a[0];
	r.chart.spanCm = std::numeric_limits<float>::infinity();
	altered( r );
	r = a[0];
	r.chart.coverage = std::numeric_limits<float>::quiet_NaN();
	altered( r );
	r = a[0];
	r.chart.values[Metalness] = 1.125f;
	altered( r );
	r = a[0];
	r.chart.section = Section( 35 );
	altered( r );
	r = a[0];
	r.chart.section = Section::OpticalThickness;
	r.chart.values[Transmission] = 0.f;
	altered( r );
	r = a[0];
	r.chart.authored |= 1u << WarpTex;
	r.chart.authored &= ~( 1u << WeftTex );
	r.chart.values[WarpTex] = 2.f;
	r.chart.values[WeftTex] = 0.f;
	altered( r );
	std::printf(
		"Maya %zu solid %zu optical %zu woven %zu transmission absent %zu zero %zu nonzero %zu rejected %zu\n",
		a.size(), solid, liquid, fibre, air, plan, ink, rejects );
}
void inspect( const Book& book, const char* path ) {
	auto input = load( path );
	need( input.size() > sizeof( print::Header ), "Short PNT" );
	print::Header h{};
	std::memcpy( &h, input.data(), sizeof h );
	const Record& source = book.at( Uuid{ h.info.id } );
	const auto& unrelated = book.all()[source.id == book.all()[0].id ? 1 : 0];
	need( !unrelated.accepts( h.info ), "Cross-material acceptance" );
	auto wrong = h.info;
	wrong.widthCm += .01f;
	need( !source.accepts( wrong ), "Changed physical dimensions" );
	Master master( source, input );
	auto detached = source;
	detached.id = unrelated.id;
	bool failed = false;
	try {
		Master invalid( detached, input );
	} catch ( const std::invalid_argument& ) {
		failed = true;
	}
	need( failed, "Wrong material read" );
	const size_t n = master.info.width * master.info.height;
	print::Bytes raw;
	print::Info meta;
	need( print::unpack( input, source.id.bytes, meta, raw ), "Unpack" );
	need( master.colour.size() == 4 * n && master.detail.size() == 4 * n, "Lost texture channel" );
	unsigned minH = 65535, maxH = 0, minR = 255, maxR = 0;
	for ( size_t i = 0; i < n; ++i ) {
		const auto a = master.colour.data() + 4 * i, b = master.detail.data() + 4 * i;
		need( a[0] == raw[i] && a[1] == raw[n + i] && a[2] == raw[2 * n + i] && a[3] == raw[6 * n + i],
			  "Tint/coverage" );
		const auto h = ( unsigned( b[1] ) << 8 ) + b[0], r = unsigned( b[2] );
		need( h == ( ( unsigned( raw[3 * n + i] ) << 8 ) + raw[4 * n + i] ) && r == raw[5 * n + i] && b[3] == r,
			  "Depth or roughness loss" );
		minH = std::min( minH, h );
		maxH = std::max( maxH, h );
		minR = std::min( minR, r );
		maxR = std::max( maxR, r );
	}
	std::printf( "%s %ux%u %.7g mm %s range %.7g..%.7g roughness %u..%u\n",
				 std::filesystem::path( path ).filename().c_str(), meta.width, meta.height, 10 * meta.widthCm,
				 source.chart.section == Section::SurfaceHeight ? "height" : "optical depth",
				 minH * 10 * meta.depthCm / 65535., maxH * 10 * meta.depthCm / 65535., minR, maxR );
}
} // namespace
int main( int argc, char** argv ) {
	try {
		need( argc >= 2, "Expected registered book and optional master plates" );
		auto data = load( argv[1] );
		Book book( data );
		catalogue( data, book );
		for ( int i = 2; i < argc; i++ )
			inspect( book, argv[i] );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "StockChartTest failed %s\n", e.what() );
		return 1;
	}
}
