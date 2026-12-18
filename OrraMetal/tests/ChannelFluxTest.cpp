#include "Game/Lighting/Channel.hpp"
#include "Game/Lighting/ChannelFlux.hpp"
#include <cassert>
#include <cstdio>
#include <numbers>

using namespace orra;
namespace {
constexpr float ior = 1.333f;
const auto drop = transport::dropMoments( ior );
using D3 = simd_double3;
D3 wide( V3 v ) {
	return { v.x, v.y, v.z };
}
struct Response {
	double flux = 0;
	static constexpr int count = 64;
	double sun[count]{};
	void add( double w, D3 fromEye ) {
		flux += w;
		for ( int i = 0; i < count; ++i ) {
			const double z = 1. - ( 2. * i + 1. ) / count;
			const double r = std::sqrt( 1. - z * z );
			const D3 view{ r * std::cos( i * 2.39996322973 ), r * std::sin( i * 2.39996322973 ), z };
			sun[i] += w * transport::dropPhase( float( simd_dot( view, fromEye ) ), 1.f / ior, drop );
		}
	}
};
Response sample( const StrikeLight& light ) {
	Response out;
	for ( auto s : light.angular ) {
		assert( s.w >= 0 && std::isfinite( s.w ) );
		if ( s.w > 0 )
			assert( std::abs( simd_length( s.xyz ) - 1.f ) < .000001f );
		out.add( s.w, wide( s.xyz ) );
	}
	assert( out.flux <= 1.000001 );
	return out;
}
// Integrate the actual projected chord at independent intermediate points.
// Its angular speed is the tangential velocity divided by radius. Use
// independent double-precision atmospheric depth and no elevation bins.
Response reference( const StrikeLight& l, V3 eye, V4 rain, float fog ) {
	Response out;
	const auto z = []( double h ) { return std::clamp( h / 1750., -.8, 80. ); };
	for ( const auto& branch : l.branch )
		for ( int i = 0; i < 8; ++i ) {
			const auto a = branch.node[i], b = branch.node[i + 1];
			const D3 start = wide( l.source.xyz ) + wide( a.xyz ) - wide( eye );
			const D3 step = wide( b.xyz ) - wide( a.xyz );
			constexpr int samples = 160;
			for ( int k = 0; k < samples; ++k ) {
				const double f = ( k + .5 ) / samples;
				const auto p = start + step * f;
				const double d = simd_length( p );
				const D3 dir = p / d;
				const double a0 = z( eye.z ), a1 = z( eye.z + p.z ), t = a1 - a0;
				const double column = std::exp( -a0 ) * ( std::abs( t ) > 1.e-10 ? -std::expm1( -t ) / t : 1. );
				const double transmission =
					std::exp( -d * ( .0000085 + ( .000040 + .01 * rain.w + .000237 * fog ) * column ) );
				const double width = std::sqrt( 2. / std::numbers::pi ) *
									 ( double( l.shape.x ) * l.shape.z + double( l.shape.y ) * l.shape.w );
				const double ds = simd_length( step - dir * simd_dot( dir, step ) ) / ( d * samples );
				out.add( ds * width / d * transmission * ( a.w + f * ( b.w - a.w ) ), dir );
			}
		}
	return out;
}
} // namespace
int main() {
	lighting::Channel channel;
	lighting::Discharge flash{};
	flash.worldCm = { 65000, 15000, 0 };
	flash.level = 1.f;
	flash.flux.incident = { 1.f, 1.f, 1.f };
	V4 rain{ 0.f, .00097341f, .00107655f, .001077491f };
	double maxPower = 0, maxDirectional = 0, low = 1, high = 0;
	unsigned total = 0;
	StrikeLight first{};
	lighting::channel::integrate( first, V3{}, V4{}, 0.f );
	assert( sample( first ).flux == 0. );
	for ( uint32_t id : { 1u, 7u, 0x44526133u } ) {
		flash.id = id;
		for ( V3 eye :
			  { V3{ 0, 0, 145 }, V3{ 12660, -3000, 289 }, V3{ 94600, 88360, 46 }, V3{ 30980, 5300, -135 } } ) {
			for ( float fog : { 0.f, .53f, 1.f } ) {
				StrikeLight light{};
				channel.project( light, flash, V3{}, eye, 85000.f );
				lighting::channel::integrate( light, eye, rain, fog );
				const Response a = sample( light ), b = reference( light, eye, rain, fog );
				assert( a.flux > 0. && b.flux > 0. );
				low = std::min( low, a.flux );
				high = std::max( high, a.flux );
				maxPower = std::max( maxPower, std::abs( a.flux - b.flux ) / b.flux );
				double absError = 0, scale = 0;
				for ( int j = 0; j < Response::count; ++j ) {
					absError += std::abs( a.sun[j] - b.sun[j] );
					scale += b.sun[j];
				}
				maxDirectional = std::max( maxDirectional, absError / scale );
				const V3 origin{ 18000, -35550, 0 };
				StrikeLight shifted{};
				channel.project( shifted, flash, origin, eye - origin, 85000.f );
				lighting::channel::integrate( shifted, eye - origin, rain, fog );
				assert( std::memcmp( shifted.angular, light.angular, sizeof light.angular ) == 0 );
				++total;
			}
		}
		for ( V3 eye :
			  { flash.worldCm, flash.worldCm + V3{ 100, 100, 18 }, flash.worldCm + V3{ 0, 0, 85000 } } ) {
			StrikeLight near{};
			channel.project( near, flash, V3{}, eye, 85000.f );
			lighting::channel::integrate( near, eye, V4{}, 0.f );
			assert( sample( near ).flux > 0. );
		}
	}
	assert( channel.builds() == 3 );
	std::printf( "Discharge %u events, %u directional samples. Compact E/pi in [%g,%g]. Largest flux error "
				 "%.6g, directional L1 %.6g. Eight rebased moments.\n",
				 total, total * Response::count, low, high, maxPower, maxDirectional );
	std::fflush( stdout );
	assert( maxPower < .01 && maxDirectional < .025 );
}
