#pragma once
// Radiance leaving a finite water column before the last Fresnel transmission.
// Air directions use the renderer's E/pi convention, z up. A ray through
// the water travels downward. Depth and path lengths are in centimetres.
#ifdef __METAL_VERSION__
namespace water_column {
using Pair = float2;
using Light = float3;
#else
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/Transport.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
namespace orra::water_column {
using Pair = V2;
using Light = V3;
using std::abs;
using std::fma;
using std::log2;
using std::max;
using std::min;
using std::sqrt;
#endif
struct Window {
	V4 legs;		// inverse transmitted cosines, transmitted projected powers / n²
	V4 index;		// critical cosine, reciprocal width, signed scales
	Pair phase[65]; // basis weights. Forward resources need only 17 entries.
	float residual; // critical cosine rounding correction
};
#ifndef __METAL_VERSION__
// Narrow backward lobes require angular sampling about the direction
// opposite the outgoing ray. Only the optical resource builder does this.
namespace backward {
struct Node {
	double x, weight;
};
constexpr double pi = 3.1415926535897932384626433832795;
// Gauss-Legendre on [0,1]. Generate the small tables once per resource.
template <unsigned N> inline std::array<Node, N> quadrature() {
	std::array<Node, N> points{};
	for ( unsigned k = 0; k < N / 2; ++k ) {
		double z = std::cos( pi * ( k + .75 ) / ( N + .5 ) );
		double dp = 0.;
		for ( unsigned it = 0; it < 16; ++it ) {
			double p = 1., q = 0.;
			for ( unsigned j = 1; j <= N; ++j ) {
				const double next = ( ( 2. * j - 1. ) * z * p - ( j - 1. ) * q ) / j;
				q = p;
				p = next;
			}
			dp = N * ( q - z * p ) / ( 1. - z * z );
			const double shift = p / dp;
			z -= shift;
			if ( std::abs( shift ) < 1.e-15 )
				break;
		}
		const double w = 1. / ( ( 1. - z * z ) * dp * dp );
		points[k] = { .5 * ( 1. - z ), w };
		points[N - 1 - k] = { .5 * ( 1. + z ), w };
	}
	return points;
}
inline double square( double x ) {
	return x * x;
}

struct Grid {
	std::array<Node, 24> radial = quadrature<24>();
	std::array<Node, 8> arc = quadrature<8>();
	Grid() {
		// Zero derivative at each tangency where the visible arc changes.
		for ( auto& p : radial )
			p = { .5 * ( 1. - std::cos( pi * p.x ) ), .5 * pi * std::sin( pi * p.x ) * p.weight };
		// The transmission vanishes as a square root at the cone edge.
		for ( auto& p : arc )
			p = { 1. - square( p.x ), 2. * p.x * p.weight };
	}
};

// Phase-weighted solid angle and its 1/(incident cosine + view) moment.
// Split the phase CDF exactly at both tangencies of each scattering ring
// with the refracted hemisphere. h = -g, z = 1 - cos(scattering angle).
inline Pair weights( const Grid& grid, const Window& w, double view, double edge, double eta, double h ) {
	const double v = std::sqrt( max( 0., 1. - square( view ) ) );
	const double gap = 1. - h;
	const auto cdf = [=]( double z ) {
		const double root = std::sqrt( square( gap ) + 2. * h * z );
		return ( 1. + h ) * z / ( root * ( gap + root ) );
	};
	const double split[] = { 0., cdf( .5 * ( square( view - edge ) + square( v - eta ) ) ),
							 cdf( .5 * ( square( view - edge ) + square( v + eta ) ) ) };
	double total = 0., moment = 0.;
	for ( int piece = view > edge ? 0 : 1; piece < 2; ++piece ) {
		const double span = split[piece + 1] - split[piece];
		if ( span <= 0. )
			continue;
		for ( auto radial : grid.radial ) {
			const double f = split[piece] + span * radial.x;
			const double z =
				2. * square( gap ) * f * ( 1. + h * ( 1. - f ) ) / square( gap + 2. * h * ( 1. - f ) );
			const double a = view * ( 1. - z );
			const double b = v * std::sqrt( max( 0., z * ( 2. - z ) ) );
			if ( a + b <= edge )
				continue;
			const double arc = a - b >= edge ? pi : std::acos( min( 1., max( -1., ( edge - a ) / b ) ) );
			const double weight = 4. * span * radial.weight * arc / pi;
			for ( auto ray : grid.arc ) {
				const double t = min( 1., a + b * std::cos( arc * ray.x ) );
				const double u = std::sqrt( max( 0., ( t - edge ) * ( t + edge ) ) );
				// u = eta * cos(incident air angle). Fresnel transmittance.
				const double transmit =
					2. * u * t * ( 1. / square( t + u ) + 1. / square( eta * t + u / eta ) );
				const double power = weight * ray.weight * transmit;
				total += power;
				moment += power / ( t + view );
			}
		}
	}
	// Project onto the existing two path lengths. Match the thin-layer
	// slope and the infinite-depth limit. These basis coefficients may be
	// signed. Bound their sum's thick limit for every interpolated view.
	const double s = w.legs.x, t = w.legs.y;
	const double p = s / ( 1. + view * s ), q = t / ( 1. + view * t );
	const double first = min( ( moment - total * q ) / ( p - q ), total * s / ( s - t ) );
	return { float( first / ( s * w.legs.z ) ), float( ( total - first ) / ( t * w.legs.w ) ) };
}
inline void publish( Window& w, double eta, double h ) {
	if ( !( w.legs.x > w.legs.y ) )
		throw std::invalid_argument( "Indistinct water path lengths" );
	const double edge = std::sqrt( 1. - eta * eta );
	const double width = 1. - h;
	const double left = std::log2( 1. + edge / width );
	const double right = std::log2( 1. + ( 1. - edge ) / width );
	w.index = { float( edge ), float( 1. / width ), float( -32. / left ), float( 32. / right ) };
	w.residual = float( double( w.index.x ) - edge );
	const Grid grid;
	for ( int j = 0; j <= 64; ++j ) {
		const double x = ( j - 32 ) / 32.;
		const double view = x < 0. ? edge - width * ( std::exp2( -x * left ) - 1. )
								   : edge + width * ( std::exp2( x * right ) - 1. );
		w.phase[j] = weights( grid, w, min( 1., max( 0., view ) ), edge, eta, h );
	}
}
} // namespace backward

// Integrate a uniform incident hemisphere once per optical resource. Use
// two annuli of equal incident projected area, integrated in u=cos²(i).
// Keep the first reciprocal cosine moment of each path and its own
// azimuth-integrated phase, including their correlation at the horizon.
inline Window skyWindow( float ior, float g ) {
	if ( !( ior > 1.f && std::isfinite( ior ) && std::abs( g ) < 1.f ) )
		throw std::invalid_argument( "Invalid water column" );
	Window out{};
	constexpr unsigned rings = 128, sides = 64;
	constexpr double tau = 6.283185307179586476925;
	const double ratio = 1. / ior;
	std::array<double, sides> angle{};
	for ( unsigned k = 0; k < sides; ++k )
		angle[k] = std::cos( tau * ( k + .5 ) / sides );
	for ( int h = 0; h < 2; ++h ) {
		double power = 0., slant = 0.;
		std::array<double, 17> phase{};
		for ( unsigned j = 0; j < rings; ++j ) {
			double c = std::sqrt( ( h + ( j + .5 ) / rings ) * .5 );
			const auto path = transport::dielectric( float( c ), float( ratio ) );
			const double w = ( 1. - path.reflection ) * ratio * ratio / ( 2. * rings );
			const double t = path.cosT;
			power += w;
			slant += w / t;
			const double sinT = ratio * std::sqrt( 1. - c * c );
			if ( g < 0.f )
				continue;
			for ( int v = 0; v <= 16; ++v ) {
				const double view = v / 16.;
				const double a = 1. + double( g ) * g + 2. * g * view * t;
				const double b = 2. * g * std::sqrt( 1. - view * view ) * sinT;
				double sum = 0.;
				for ( double cs : angle ) {
					double x = std::max( 1.e-14, a + b * cs );
					sum += 1. / ( x * std::sqrt( x ) );
				}
				phase[v] += ( w / t ) * ( ( 1. - double( g ) * g ) / sides ) * sum;
			}
		}
		if ( !( power > 0. && slant > 0. ) )
			throw std::invalid_argument( "Degenerate water window" );
		out.legs[h] = float( slant / power );
		out.legs[h + 2] = float( power );
		for ( int v = 0; v <= 16; ++v )
			out.phase[v][h] = float( phase[v] / slant );
	}
	if ( g < 0.f )
		backward::publish( out, ratio, -double( g ) );
	return out;
}
#endif
inline Light beer( Light thickness, float inverseCosine ) {
#ifdef __METAL_VERSION__
	return exp( -thickness * inverseCosine );
#else
	return { std::exp( -thickness.x * inverseCosine ), std::exp( -thickness.y * inverseCosine ),
			 std::exp( -thickness.z * inverseCosine ) };
#endif
}
struct Column {
	Light tau; // vertical optical depth
	Light scatter;
	Light substrate;
	Light isotropic;
	float view;
};
inline Column column( Light extinction, Light scattering, Light bed, Light tint, float depthCm, float down ) {
	// A perfectly transmitting band has no scattering events. Extinction
	// can vanish independently in each channel, including a clear solvent.
	// Never introduce a small extinction just to avoid 0/0 in the ratio.
	const Light ratio = { extinction.x > 0.f ? scattering.x / extinction.x : 0.f,
						  extinction.y > 0.f ? scattering.y / extinction.y : 0.f,
						  extinction.z > 0.f ? scattering.z / extinction.z : 0.f };
	return { extinction * max( 0.f, depthCm ), ratio, bed, tint, max( .01f, min( 1.f, down ) ) };
}
// Integrate exp[-z*sigma*(sec_i+sec_v)] from the bed to zero.
// The volume source has the same irradiance as the bed but uses
// quarter phase per unit incident solid angle after E/pi conversion.
// Tint is the spectral fraction of isotropic return, not extra energy.
// Avoid subtracting two nearly equal floats for shallow films. The
// alternating series remainder below 1/16 is at most x^6/720 per channel.
inline float removed( float x, float through ) {
	return x < .0625f ? x * ( 1.f + x * ( -.5f + x * ( 1.f / 6.f + x * ( -1.f / 24.f + x / 120.f ) ) ) )
					  : 1.f - through;
}
inline Light leg( Column c, float secant, float phase ) {
	const float path = secant + 1.f / c.view;
	const Light roundTrip = beer( c.tau, path );
	const Light x = c.tau * path;
	const Light loss = { removed( x.x, roundTrip.x ), removed( x.y, roundTrip.y ),
						 removed( x.z, roundTrip.z ) };
	const float scale = .25f * secant / ( 1.f + c.view * secant );
	const Light angular = phase * ( 1.f - c.isotropic ) + c.isotropic;
	return roundTrip * c.substrate + loss * c.scatter * angular * scale;
}
#ifdef __METAL_VERSION__
inline Light sky( Column c, constant Window& w ) {
#else
inline Light sky( Column c, const Window& w ) {
#endif
	// Only a backward-scattering resource uses the denser mapping.
	float f = c.view * 16.f;
	if ( w.index.y > 0.f ) {
		const float d = ( c.view - w.index.x ) + w.residual;
		f = min( 64.f,
				 max( 0.f, 32.f + ( d < 0.f ? w.index.z : w.index.w ) * log2( 1.f + abs( d ) * w.index.y ) ) );
	}
	const int i = min( 63, int( f ) );
	const Pair a = w.phase[i];
	const Pair h = a + ( f - float( i ) ) * ( w.phase[i + 1] - a );
	return w.legs.z * leg( c, w.legs.x, h.x ) + w.legs.w * leg( c, w.legs.y, h.y );
}
inline Light beam( Column c, Light toward, Light into, float eta, float g ) {
	const float mu = min( 1.f, max( 0.f, toward.z ) );
	if ( mu <= 0.f )
		return Light{};
	const auto face = transport::dielectric( mu, eta );
	const float cosT = max( .001f, face.cosT );
	// Squared direction separation is well conditioned at the pole.
	// 1+g²−2g cos rounds to zero for a backward resource near g=-1.
	const Light ray = { eta * toward.x, eta * toward.y, cosT };
	Light delta = ray - into;
	if ( g < 0.f ) {
		// The two unit vectors oppose each other close to the backscatter
		// pole. A one-ulp discrepancy in cosT is enough to move the peak
		// for narrow lobes. Rationalize cosT+into.z in the tangent plane.
		delta.x = fma( eta, toward.x, into.x );
		delta.y = fma( eta, toward.y, into.y );
		delta.z = into.z <= 0.f
					  ? ( ( into.x - ray.x ) * delta.x + ( into.y - ray.y ) * delta.y ) / ( cosT - into.z )
					  : cosT + into.z;
	}
	const float h = abs( g ), gap = 1.f - h;
	const float d = gap * gap + h * ( delta.x * delta.x + delta.y * delta.y + delta.z * delta.z );
	const float phase = ( gap * ( 1.f + h ) ) / ( d * sqrt( d ) );
	return ( eta * eta * mu * ( 1.f - face.reflection ) ) * leg( c, 1.f / cosT, phase );
}
}
