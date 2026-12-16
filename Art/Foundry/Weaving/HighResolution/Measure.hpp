#pragma once
// Diagnostics use the decoded channels of the shipping plate in UV order.
#include <array>
#include <set>
#include <sstream>
#include <iomanip>

namespace orra::weaver {
using namespace orra::print;
struct Variation {
	double sum = 0, s2 = 0;
	size_t count = 0;
	void add( double x ) {
		++count;
		sum += x;
		s2 += x * x;
	}
	double mean() const { return sum / std::max<size_t>( 1, count ); }
	double rms() const { return std::sqrt( s2 / std::max<size_t>( 1, count ) ); }
	double sigma() const { return std::sqrt( std::max( 0., rms() * rms() - mean() * mean() ) ); }
};
struct Study {
	Variation coverage, colour, roughness, height, uStep, vStep, uEdge, vEdge;
	std::array<Variation, 8> shifted;
	std::set<uint32_t> sectors;
	int dark = 255, bright = 0, lower = 65535, upper = 0;
	bool aliased = false;
	Study( const Bytes& p, size_t w, double rangeCm ) {
		const size_t n = w * w;
		const double mm = 10. * rangeCm / 65535.;
		auto z = [&]( size_t k ) { return ( int( p[k + 3 * n] ) << 8 ) | p[k + 4 * n]; };
		const size_t stride = w / 16;
		for ( size_t y = 0; y < w; ++y ) {
			for ( size_t x = 0; x < w; ++x ) {
				const size_t k = y * w + x;
				int h = z( k );
				dark = std::min( dark, int( p[k] ) );
				bright = std::max( bright, int( p[k] ) );
				lower = std::min( lower, h );
				upper = std::max( upper, h );
				double alpha = p[k + 6 * n] / 255.;
				coverage.add( alpha );
				if ( alpha > .5 ) {
					colour.add( ( .2126 * p[k] + .7152 * p[k + n] + .0722 * p[k + 2 * n] ) / 255. );
					roughness.add( p[k + 5 * n] / 255. );
					height.add( h * mm );
				}
				if ( x + 1 == w )
					uEdge.add( ( h - z( k - x ) ) * mm );
				else
					uStep.add( ( h - z( k + 1 ) ) * mm );
				if ( y + 1 == w )
					vEdge.add( ( h - z( x ) ) * mm );
				else
					vStep.add( ( h - z( k + w ) ) * mm );
				if ( x % stride == 0 && y % stride == 0 ) {
					uint32_t crc = 0;
					for ( size_t row = 0; row < stride; ++row )
						crc = uint32_t( crc32( crc, p.data() + 3 * n + k + row * w, uInt( stride ) ) );
					sectors.insert( crc );
				}
				// Coprime walks cover all phases of a power-of-two chart.
				if ( ( x + 41 * y ) % 59 )
					continue;
				for ( size_t j = 0; j < shifted.size(); j += 2 ) {
					size_t shift = w >> ( 1 + j / 2 );
					shifted[j].add( ( h - z( y * w + ( ( x + shift ) % w ) ) ) * mm );
					shifted[j + 1].add( ( h - z( ( ( y + shift ) % w ) * w + x ) ) * mm );
				}
			}
		}
		aliased = sectors.size() <= 1;
		for ( const auto& r : shifted )
			aliased |= r.s2 == 0;
	}
	std::string result() const {
		std::ostringstream out;
		out << std::setprecision( 10 ) << R"(,"heightSpan":)" << ( upper - lower ) / 65535. << R"(,"redSpan":)"
			<< ( bright - dark ) / 255. << R"(,"coverage":)" << coverage.mean() << R"(,"opaqueSamples":)"
			<< height.count << R"(,"heightSDmm":)" << height.sigma() << R"(,"colourSD":)" << colour.sigma()
			<< R"(,"roughnessSD":)" << roughness.sigma() << R"(,"distinctSectors":)" << sectors.size()
			<< R"(,"interiorStepMm":[)" << uStep.rms() << ',' << vStep.rms() << R"(],"borderStepMm":[)"
			<< uEdge.rms() << ',' << vEdge.rms() << R"(],"shiftStepMm":[)";
		for ( size_t i = 0; i < shifted.size(); ++i )
			out << ( i ? "," : "" ) << shifted[i].rms();
		out << ']';
		return out.str();
	}
};
inline void testPeriods() {
	constexpr size_t w = 64, n = w * w;
	Bytes pattern( n * planes, 255 );
	for ( size_t y = 0; y < w; ++y ) {
		for ( size_t x = 0; x < w; ++x )
			pattern[3 * n + y * w + x] = Byte( ( x % 8 ) * 13 + ( y % 8 ) * 17 );
	}
	require( Study( pattern, w, .1 ).aliased, "Copied texture was accepted" );
	for ( size_t y = 0; y < w; ++y ) {
		for ( size_t x = 0; x < w; ++x )
			pattern[3 * n + y * w + x] = Byte( x * 3 + y * 5 );
	}
	require( !Study( pattern, w, .1 ).aliased, "Distinct control was rejected" );
}
} // namespace orra::weaver
