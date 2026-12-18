#include "Game/Physics/PavementFlow.hpp"
#include "Game/Physics/SurfaceWork.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics::pavement;
namespace z = orra::physics::wetting;
namespace {
void need( bool ok, const char* text ) {
	if ( !ok )
		throw std::runtime_error( text );
}
void strip( Grid& g, float x0, float x1, float y0, float y1, const auto& z ) {
	const V3 a{ x0, y0, z( x0, y0 ) }, b{ x1, y0, z( x1, y0 ) }, c{ x1, y1, z( x1, y1 ) },
		d{ x0, y1, z( x0, y1 ) };
	g.emit( a, b, c );
	g.emit( c, d, a );
}
constexpr Forcing still{ 1.f / 60.f, 9.80665f, 1.e-6f, 9.80665f * .014f * .014f };

void exchange() {
	const V3 p{ 1, -10, 7 };
	unsigned stationary = 0, mobile = 0;
	for ( auto& resource : resources::Fabric::all ) {
		const auto& d = resource.data;
		const auto body = z::Wearing::from( d );
		const double m = d.dryDensityKgM3 * d.referenceThicknessM;
		z::Memory mem;
		auto press = mem.receive( body, m, d.durabilityJm2, { { 2, 1 }, 0, 38000 }, 1, 1 );
		need( !press.massKgM2 && !mem.shearJm2 && mem.peakPa == 38000,
			  "Frictionless pressure removed material" );
		mem.moisture( 0, 2 );
		mem.moisture( 1.4, 2 );
		mem.moisture( 2, 2 );
		mem.moisture( 0, 2 );
		need( std::abs( mem.cycles - 1. ) < 1.e-6, "Subcycles miscounted" );
		double sum = 0;
		for ( int i = 0; i < 12; i++ ) {
			constexpr double j = .001;
			auto wet = mem.receive( body, m, d.durabilityJm2, { { 12, -4 }, j, 90 }, .5, .06 );
			need( wet.energyJm2 <= j * ( 1. + 1e-13 ) && wet.massKgM2 >= 0, "Loose grain outside funded work" );
			sum += wet.massKgM2;
		}
		auto observation = mem.at( 25, resource.uuid, p, body, m );
		need( observation.layer == 25 && resource.uuid == observation.material &&
				  simd_all( observation.pointCm == p ) && observation.tangent && observation.tangent->y < 0 &&
				  !observation.momentNm && !observation.witness,
			  "Unsupported contact detail" );
		need( std::abs( sum - observation.detachedKgM2 ) < 1.e-12 && sum <= m &&
				  std::abs( observation.lossM * d.dryDensityKgM3 - sum ) < 1.e-10,
			  "Physical inventory" );
		if ( d.erodibilityKgM2SPa > 0 ) {
			++mobile;
			need( sum > 0, "Unresponsive sediment" );
		} else {
			++stationary;
			need( !sum, "Fixed material released" );
		}
	}
	printf( "Materials with loss %u and fixed %u\n", mobile, stationary );
	need( stationary && mobile, "No paired solids" );
}
double run( float rough, float density, float nu, float n, float speed, int dim = 8 ) {
	Grid g( dim );
	strip( g, 0, 50, 0, 50, []( float, float ) { return 0.f; } );
	g.seal();
	Block b;
	b.survey( g );
	for ( int k = 0; k < dim * dim; k++ ) {
		b.place( k, .001 );
		auto& site = b.film[k];
		site.skin.rho = density;
		site.skin.nu = nu;
		site.skin.n2 = n * n;
		site.skin.asperityM = rough;
		site.pending = { speed * .001f, 0 };
	}
	const auto middle = ( dim / 2 ) * dim + dim / 2;
	b.pressure();
	b.propose( still );
	const double q = b.next[middle].x;
	const double impulse = b.reaction[middle].impulseNsM2.x;
	const double paid = b.reaction[middle].workJm2.x;
	const double old = .5 * density * .001 * speed * speed;
	const double newV = q / .001;
	const double current = .5 * density * .001 * newV * newV;
	need( impulse * speed >= 0 && current + paid <= old + 1e-8 && paid > 0, "Friction created energy" );
	need( std::abs( density * .001 * ( speed - newV ) - impulse ) < 1.e-7, "Momentum did not reach bed" );
	double sites = 0, faces = 0;
	for ( int k = 0; k < dim * dim; ++k ) {
		sites += b.support( k % dim, k / dim, nullptr, nullptr ).workJm2;
		faces += simd_reduce_add( b.reaction[k].workJm2 );
	}
	need( std::abs( sites - faces ) < 1.e-10, "Traction spent twice" );
	b.advance( still.seconds );
	need( simd_all( b.film[middle].pending == V2{} ) && std::abs( b.sum() - .001 ) < 1.e-9,
		  "Impulse retained or water missing" );
	return newV;
}
void variable() {
	for ( float d : { 1.e-6f, 1.e-4f, .002f, .1f } ) {
		float old = 1;
		for ( int n = 0; n <= 200; n++ ) {
			const auto v = z::viscousMobility( d, n * .00001f );
			need( v <= old && v > 0, "Unphysical viscous mobility" );
			old = v;
		}
	}
	double clean = run( 0, 998, 1.e-6f, .01f, .08f ), pitted = run( .001f, 998, 1.e-6f, .01f, .08f );
	double sticky = run( .001f, 998, 1.e-5f, .01f, .08f ), drag = run( .001f, 998, 1.e-6f, .06f, .08f );
	need( pitted < clean && sticky < pitted && drag < pitted, "No resolved drag" );
	need( std::abs( run( .001f, 998, 1.e-6f, .01f, -.08f ) + pitted ) < 1.e-8, "Orientation bias" );
	printf( "0.08 m/s slip after one step %.8g, textured %.8g, more viscous %.8g, higher n %.8g\n", clean,
			pitted, sticky, drag );
}
} // namespace
int main() {
	variable();
	exchange();
}
