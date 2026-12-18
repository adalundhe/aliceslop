#include "Game/Graphs/Generated/ThreadEnergy.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
namespace yarn = orra::graph::ThreadEnergy;

struct Material {
	const char* name;
	double lo, hi, warp, ground, f0, wet;
};
constexpr Material cloth[] = {
	{ "Jacquard", .409, .625, .44, .17, .0328, .62 },
	{ "Wine silk", .325, .470, .68, .42, .0288, .74 },
	{ "Cotton lawn", .569, .735, .14, .065, .0232, .62 },
};

struct Case {
	double mix, water, azimuth;
};

struct View {
	double nv, vx, vy, a, x, y;
};

View direction( const Material& kind, const Case& site, double cosine ) {
	const double r = std::lerp( kind.lo, kind.hi, site.mix ) * std::lerp( 1., kind.wet, site.water );
	const double a = r * r;
	const double ratio = std::sqrt( 1. - .9 * std::lerp( kind.warp, kind.ground, site.mix ) );
	const double phi = std::numbers::pi * site.azimuth;
	const double sine = std::sqrt( 1. - cosine * cosine );
	return { cosine, sine * std::cos( phi ), sine * std::sin( phi ), a, a / ratio, a * ratio };
}

double square( double a ) {
	return a * a;
}

// Integrate an independent unit-radiance hemisphere in half-vector
// space. Equal GGX slope-CDF strata cancel D in the change of variables.
// Remaining terms are the separable Smith visibility, Schlick Fresnel
// and the Jacobian from reflection. No fitted coefficients enter here.
double integrate( const View& v, double f0 ) {
	const auto extent = [&]( double x, double y, double z ) {
		return z + std::sqrt( square( v.x * x ) + square( v.y * y ) + z * z );
	};
	constexpr int rings = 80, turns = 160;
	const double eye = extent( v.vx, v.vy, v.nv );
	double sum = 0.;
	for ( int i = 0; i < rings; ++i ) {
		const double u = ( i + .5 ) / rings;
		const double radius = std::sqrt( u / ( 1. - u ) );
		for ( int j = 0; j < turns; ++j ) {
			const double phi = 2. * std::numbers::pi * ( j + .5 ) / turns;
			const double p = v.x * radius * std::cos( phi ), q = v.y * radius * std::sin( phi );
			const double nz = 1. / std::sqrt( p * p + q * q + 1. );
			const double vh = ( v.vx * p + v.vy * q + v.nv ) * nz;
			const double k = 2. * vh * nz, z = k - v.nv;
			if ( z <= 0. )
				continue;
			const double source = extent( k * p - v.vx, k * q - v.vy, z );
			const double fresnel = f0 + ( 1. - f0 ) * std::pow( 1. - vh, 5. );
			sum += 4. * z * vh * fresnel / ( eye * source * nz );
		}
	}
	return sum / ( rings * turns );
}
} // namespace

int main() {
	// Interleaved states and angles withheld from the fit. Include
	// smooth floats, satin in shade, compressed lawn and a wet lining.
	constexpr Case cases[] = { { .11, .13, .07 }, { .36, 0., .46 },	 { .87, .79, .33 }, { .67, 0., .16 },
							   { .21, .94, .49 }, { .74, .14, .29 }, { .96, 0., .42 } };
	for ( const auto& kind : cloth ) {
		double peak = 0., sum = 0., old = 0.;
		unsigned n = 0;
		for ( const auto& test : cases ) {
			for ( double nv : { .018, .115, .22, .306, .42, .61, .904 } ) {
				const auto v = direction( kind, test, nv );
				const auto target = integrate( v, kind.f0 );
				const double width =
					std::sqrt( square( v.vx * v.x ) + square( v.vy * v.y ) + square( v.nv * v.a ) );
				const auto q = yarn::evaluate( { float( nv ), float( v.a ), float( width ) } );
				if ( !( q.zeroFresnel >= 0 && q.zeroFresnel <= q.unitFresnel && q.unitFresnel <= 1 ) )
					return 1;
				const double estimate = std::lerp( double( q.zeroFresnel ), double( q.unitFresnel ), kind.f0 );
				const double prior = std::lerp( kind.f0, 1. - std::sqrt( v.a ), std::pow( 1. - nv, 5. ) );
				const double e = std::abs( estimate - target );
				peak = std::max( e, peak );
				sum += e;
				old += std::abs( prior - target );
				++n;
			}
		}
		std::printf( "%s %u max %.5f mean %.5f prior %.5f\n", kind.name, n, peak, sum / n, old / n );
		if ( !( peak < .010 && sum / n < .002 && old > sum * 10. ) )
			return 1;
	}
	return 0;
}
