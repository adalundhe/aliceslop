#include "Game/Characters/Garments/ArmResponse.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>

using namespace orra;
using namespace orra::gesture;

namespace {
const auto& profile = resources::NellRecruitment::UpperLimb;

auto snapshot( const ArmResponse& arm ) {
	std::vector<double> values;
	arm.visit( [&]( auto v ) { values.push_back( v ); } );
	return values;
}

// Exact convolution of a critical second-order system with a unit square
// pulse. No ring or velocity state is shared with the moving rig.
double step( double time, double rate ) {
	if ( time <= 0. )
		return 0.;
	return 1. - ( 1. + rate * time ) * std::exp( -rate * time );
}
double expected( int index, unsigned length, float load ) {
	const auto& p = profile.data;
	const double rate = p.linkedRate + ( p.loadedRate - p.linkedRate ) * load;
	auto pulse = [&]( int lag ) {
		const double age = ( index + 1 - lag ) / 120.;
		return step( age, rate ) - step( age - length / 120., rate );
	};
	return pulse( p.fastIntervals ) * p.stretchShare + ( 1. - p.stretchShare ) * pulse( p.linkedIntervals );
}
template <class F> void mustReject( F f ) {
	try {
		f();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::runtime_error( "Malformed upper limb input accepted" );
}
} // namespace
int main() {
	assert( profile.data.fastIntervals == 3 && profile.data.linkedIntervals == 7 );
	double worst = 0;
	for ( float load : { 0.f, .5f, 1.f } ) {
		for ( unsigned len : { 1u, 7u, 13u, 83u } ) {
			constexpr V3 pulse{ -.67f, .92f, .16f };
			ArmResponse arm, opposite, rest;
			for ( int i = 0; i < 360; ++i ) {
				auto before = arm;
				const auto stimulus = unsigned( i ) < len ? pulse : V3{};
				arm.advance( stimulus, load );
				opposite.advance( -stimulus, load );
				rest.advance( {}, load );
				before.advance( stimulus, load );
				assert( snapshot( before ) == snapshot( arm ) );
				assert( snapshot( rest ).empty() );
				if ( i < 3 )
					assert( simd_length( arm.demand() ) == 0 && !snapshot( arm ).empty() );
				if ( i == 3 )
					assert( arm.demand().x < 0.f && arm.demand().y > 0.f );
				const auto error = simd_length( arm.demand() - pulse * float( expected( i, len, load ) ) );
				worst = std::max<double>( worst, error );
				assert( error < 5.e-6f && simd_length( arm.demand() + opposite.demand() ) == 0 );
			}
			assert( snapshot( arm ).empty() );
		}
	}
	ArmResponse arm;
	arm.advance( V3{ 0, 0, .45 }, 0.f );
	auto saved = snapshot( arm );
	mustReject( [&] { arm.advance( V3{ NAN, 0, 0 }, 0 ); } );
	for ( float f : { -1.f, 1.01f, std::numeric_limits<float>::infinity() } )
		mustReject( [&] { arm.advance( {}, f ); } );
	assert( snapshot( arm ) == saved );
	auto source = profile.data;
	auto reject = [&] {
		const Resource<Timing> malformed{ profile.uuid, source };
		ArmResponse invalid( malformed );
	};
	source.fastIntervals = 0;
	mustReject( reject );
	source = profile.data;
	source.linkedIntervals = Preparation::count;
	mustReject( reject );
	printf( "Upper limb recruitment 4320 steps. Worst difference %.9g. Copies, empty history, signs and "
			"invalid samples passed\n",
			worst );
}
