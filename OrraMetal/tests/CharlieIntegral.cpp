// Numerical fog-free unit irradiance over the horizon for the engine's Charlie lobe.
// Keep the non-dimensional grazing limit finite by integrating L.z = sqrt(r) * u.
// Coordinates x^2 = V.z/(V.z+(1-V.z)*sqrt(r)), y = sqrt(r).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <utility>
#include <vector>
using std::sqrt;
using std::numbers::pi;
struct Sample {
	double x, weight;
};
static std::vector<Sample> legendre( int n ) {
	std::vector<Sample> nodes;
	for ( int j = 0; j < n; ++j ) {
		double x = std::cos( pi * ( j + .75 ) / ( n + .5 ) ), slope = 0;
		for ( int t = 0; t < 16; ++t ) {
			double prev = 0, curr = 1;
			for ( int k = 1; k <= n; ++k ) {
				double p = prev;
				prev = curr;
				curr = ( ( 2 * k - 1 ) * x * curr - ( k - 1 ) * p ) / k;
			}
			slope = n * ( x * curr - prev ) / ( x * x - 1 );
			const double change = curr / slope;
			x -= change;
			if ( std::abs( change ) < 1e-15 )
				break;
		}
		nodes.push_back( { .5 * ( 1 + x ), 1 / ( ( 1 - x * x ) * slope * slope ) } );
	}
	return nodes;
}
struct Furnace {
	std::vector<Sample> theta, phi;
	explicit Furnace( int n ) : theta( legendre( n ) ), phi( theta ) {
		for ( auto& p : phi )
			p.x = std::cos( pi * p.x );
	}
	double scaled( double x, double y ) const {
		if ( y == 0 && x == 1 )
			return 0;
		double q = x * x / ( 1 - x * x + x * x * y );
		double v = std::min( 1., q * y ), sv = sqrt( 1. - v * v );
		double span = y == 0 ? 20. : std::min( 20., 1. / y );
		double integral = 0;
		for ( auto a : theta ) {
			double u = a.x * a.x * span, l = y * u, s = sv * sqrt( 1 - l * l );
			double b = ( q + u ) * ( q + u ) * .5;
			double energy = 0;
			for ( auto p : phi ) {
				double t = b / ( 1 + v * l + s * p.x );
				double d = y == 0 ? std::exp( -.5 * t )
								  : std::exp( .5 * std::log1p( -std::min( 1., t * y * y ) ) / ( y * y ) );
				energy += d * p.weight;
			}
			integral += a.weight * 2 * span * a.x * ( u / ( q + u - v * u ) ) * energy;
		}
		return .25 * ( 1 + 2 * y * y ) * integral;
	}
};
template <int X, int Y> struct Grid {
	std::array<std::array<double, X + 1>, Y + 1> e{};
	double at( double x, double y ) const {
		int a = std::min( int( x * X ), X - 1 ), b = std::min( int( y * Y ), Y - 1 );
		auto line = [&]( int row ) { return std::lerp( e[row][a], e[row][a + 1], x * X - a ); };
		return std::lerp( line( b ), line( b + 1 ), y * Y - b );
	}
	void print() const {
		printf( "constant float kCharlieArea[%d][%d] = {\n", Y + 1, X + 1 );
		for ( const auto& row : e ) {
			printf( "    {" );
			for ( auto t : row )
				if ( t == 0. )
					printf( " 0.0f," );
				else
					printf( " %.9gf,", t );
			printf( " },\n" );
		}
		printf( "};\n" );
	}
};
int main() {
	const Furnace precise( 96 ), check( 48 );
	constexpr int X = 24, Y = 16, sub = 5;
	Grid<X, Y> g;
	double maxDiff = 0;
	for ( int i = 0; i <= Y; ++i )
		for ( int j = 0; j <= X; ++j ) {
			double y = double( i ) / Y, x = double( j ) / X;
			g.e[i][j] = precise.scaled( x, y );
			maxDiff = std::max( maxDiff, std::abs( g.e[i][j] - check.scaled( x, y ) ) );
		}
	fprintf( stderr, "96 vs 48 scaled absolute max %.9g\n", maxDiff );
	struct Measured {
		double x, y, f;
	};
	std::vector<Measured> cases;
	for ( int i = 0; i <= Y * sub; ++i )
		for ( int j = 0; j <= X * sub; ++j ) {
			double x = double( j ) / ( X * sub ), y = double( i ) / ( Y * sub );
			cases.push_back( { x, y, check.scaled( x, y ) } );
		}
	auto assess = [&]() {
		double worst = 0, excess = 0, xx = 0, yy = 0, dev = 0;
		for ( const auto& c : cases ) {
			double area = g.at( c.x, c.y );
			double miss = ( c.f - area ) / std::max( c.y, area );
			if ( miss > worst ) {
				worst = miss;
				xx = c.x;
				yy = c.y;
			}
			dev = std::max( dev, std::abs( c.f - area ) );
			if ( c.y > .02 )
				excess = std::max( excess, -miss );
		}
		fprintf( stderr, "peak excess E %.7g @%.4f %.4f, reserve %.7g, scaled err %.7g\n", worst, xx, yy,
				 excess, dev );
	};
	assess();
	for ( int z = 0; z < 3; ++z ) {
		auto revision = g;
		for ( const auto& c : cases ) {
			double residual = c.f - g.at( c.x, c.y );
			if ( residual <= 0 )
				continue;
			int a = std::min( int( c.x * X ), X - 1 ), b = std::min( int( c.y * Y ), Y - 1 );
			for ( int j = b; j <= b + 1; ++j )
				for ( int i = a; i <= a + 1; ++i ) {
					double w = ( 1 - std::abs( c.x * X - i ) ) * ( 1 - std::abs( c.y * Y - j ) );
					auto& q = revision.e[j][i];
					if ( w > 1e-6 )
						q = std::max( q, g.e[j][i] + residual );
				}
		}
		g = revision;
		assess();
	}
	g.print();
	for ( double r : { .001, .02, .032, .05, .25, .5, 1. } ) {
		fprintf( stderr, "%.4g", r );
		for ( double v : { .001, .05, .125, .5, 1. } ) {
			double y = sqrt( r ), x = sqrt( v / ( v + ( 1 - v ) * y ) );
			fprintf( stderr, " %.5f/%.5f", precise.scaled( x, y ) / y, g.at( x, y ) / y );
		}
		fprintf( stderr, "\n" );
	}
}
