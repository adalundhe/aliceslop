#include "Environment/Immersion.hpp"
#include "../../Art/Foundry/Riverworks/Sections.hpp"

using namespace orra::environment::immersion;
static double error( double x, double y ) {
	return std::abs( x - y );
}
int main( int argc, char** argv ) {
	calibrate();
	assert( argc == 1 || argc == 2 );
	const auto data = environment::Lamina::read( argc == 2 ? argv[1] : "Art/Foundry/Riverworks/Lamina.orra" );
	assert( !find( Uuid{} ) );
	unsigned tests = 0;
	for ( const auto& stock : resources::DriftStock::all ) {
		const auto* profile = find( stock.uuid );
		assert( profile );
		const auto& sheet = data[stock.uuid].detail[0];
		for ( double invalid : { -1., 1.1, std::numeric_limits<double>::quiet_NaN() } ) {
			try {
				profile->at( invalid );
				assert( false );
			} catch ( const std::invalid_argument& ) {
			}
		}
		double maxKey = 0, maxMid = 0, maxArea = 0, maxSpan = 0, maxVolume = 0, maxLift = 0, maxInverse = 0;
		unsigned above = 0, below = 0;
		double reserveCm3 = std::numeric_limits<double>::infinity();
		for ( unsigned k = 0; k <= 4 * stages; k++ ) {
			const double s = double( k ) / ( 4 * stages );
			const auto mesh = load( sheet, float( s ) );
			const auto b = profile->at( s );
			maxArea = std::max( maxArea, error( b.planCm2, mesh.area ) / mesh.area );
			maxSpan = std::max( { maxSpan, error( mesh.lo.z, b.lowCm ), error( mesh.hi.z, b.highCm ),
								  error( mesh.hi.x - mesh.lo.x, b.lengthCm ),
								  error( mesh.hi.y - mesh.lo.y, b.widthCm ) } );
			maxVolume = std::max( maxVolume, error( mesh.volume, b.volumeCm3 ) / mesh.volume );
			assert( b.displacedCm3( b.lowCm - .1 ) == 0. && b.displacedCm3( b.highCm + .1 ) == b.volumeCm3 );
			assert( !b.levelCm( -1. ) && !b.levelCm( b.volumeCm3 + 1.e-6 ) );
			assert( !b.levelCm( std::numeric_limits<double>::quiet_NaN() ) );
			assert( b.levelCm( 0 ) == b.lowCm && b.levelCm( b.volumeCm3 ) == b.highCm );
			try {
				b.displacedCm3( std::numeric_limits<double>::quiet_NaN() );
				assert( false );
			} catch ( const std::invalid_argument& ) {
			}
			// Reference density of the dry solid and the filling water. This test
			// checks available internal space independently of buoyancy.
			const double filled = stock.data.dryMassG / 1.45 + s * stock.data.waterCapacityG / .99820715;
			reserveCm3 = std::min( { reserveCm3, mesh.volume - filled, b.volumeCm3 - filled } );
			assert( reserveCm3 >= 0 );
			const double required = stock.data.dryMassG + s * stock.data.waterCapacityG;
			if ( auto z = b.levelCm( required ) ) {
				++above;
				double a = mesh.lo.z, c = mesh.hi.z;
				for ( unsigned i = 0; i < 28; ++i ) {
					double m = ( a + c ) * .5;
					if ( immersed( mesh.skin, m ) < required )
						a = m;
					else
						c = m;
				}
				maxLift = std::max( maxLift, error( *z, c ) );
			} else {
				++below;
				assert( required > mesh.volume );
			}
			double last = 0.;
			for ( unsigned j = 0; j <= 4 * columns; j++ ) {
				double f = double( j ) / ( 4 * columns );
				const double h = std::lerp( mesh.lo.z, mesh.hi.z, f );
				const double q = b.displacedCm3( h );
				assert( q >= last && q <= b.volumeCm3 );
				auto& worst = k % 4 ? maxMid : maxKey;
				worst = std::max( worst, error( q, immersed( mesh.skin, h ) ) / mesh.volume );
				last = q;
				const auto z = b.levelCm( b.volumeCm3 * f );
				assert( z );
				maxInverse = std::max( maxInverse, error( b.displacedCm3( *z ), b.volumeCm3 * f ) );
				++tests;
			}
		}
		printf( "%02x 1g/cc float %u sink %u worst lift %.8g cm inverse %.8g cc span %.8g cm area frac %.8g "
				"volume frac %.8g immersion frac keyed %.8g tween %.8g\n",
				stock.uuid.bytes[0], above, below, maxLift, maxInverse, maxSpan, maxArea, maxVolume, maxKey,
				maxMid );
		printf( "Dry %.7g g, absorbed %.7g g, minimum pore reserve %.9g cc\n", stock.data.dryMassG,
				stock.data.waterCapacityG, reserveCm3 );
		fflush( stdout );
		assert( above && below && maxInverse < 1.e-10 && maxKey < .01 && maxMid < .02 && maxLift < .02 &&
				maxVolume < .01 && maxArea < .01 && maxSpan < .025 );
	}
	printf( "%u direct submerged sections, %zu bytes runtime total\n", tests, sizeof( profiles ) );
}
