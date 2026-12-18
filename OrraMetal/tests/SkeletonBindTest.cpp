#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "CoreMinimal.h"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
using namespace orra::skeleton;
using C = Calibration;
constexpr V3 C::* landmarks[] = {
	&C::hipCentreCm,	 &C::waistCm,		  &C::lumbarCm,		   &C::ribsCm,		   &C::neckCm,
	&C::headCm,			 &C::headTailCm,	  &C::leftClavicleCm,  &C::leftShoulderCm, &C::leftElbowCm,
	&C::leftWristCm,	 &C::leftHandTailCm,  &C::leftHipCm,	   &C::leftKneeCm,	   &C::leftAnkleCm,
	&C::leftBootTailCm,	 &C::rightClavicleCm, &C::rightShoulderCm, &C::rightElbowCm,   &C::rightWristCm,
	&C::rightHandTailCm, &C::rightHipCm,	  &C::rightKneeCm,	   &C::rightAnkleCm,   &C::rightBootTailCm };
static_assert( sizeof( C ) == sizeof( V3 ) * std::size( landmarks ) );

void check( const Resource<C>& r ) {
	assert( resources::SkeletonBind::find( r.uuid ) == &r && valid( r.data ) );
	auto reject = [&]( V3 C::* field, V3 value ) {
		auto p = r.data;
		p.*field = value;
		assert( !valid( p ) );
	};
	for ( auto field : landmarks )
		for ( float v : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
						  -501.f, 500.1f, .00001f } ) {
			auto here = r.data.*field;
			here.x = v;
			reject( field, here );
		}
	reject( &C::leftShoulderCm, r.data.rightShoulderCm );
	reject( &C::rightHipCm, r.data.leftHipCm );
	reject( &C::leftWristCm, r.data.leftElbowCm );
	reject( &C::rightKneeCm, r.data.rightAnkleCm );
	reject( &C::waistCm, r.data.neckCm );
	reject( &C::headTailCm, r.data.headCm );
}

void registered() {
	const auto& c = centre<FVector>;
	assert( c.hipCentre.Z == 86. && c.waist.Z == 99. && c.head.Z == 143.3 );
	for ( int i = 0; i < 2; ++i ) {
		const auto& f = side( i );
		const auto& s = side<FVector>( i );
		const double sign = i ? 1. : -1.;
		auto pivot = []( V3 p, FVector v, FVector reference ) {
			assert( v.X == reference.X && v.Y == reference.Y && v.Z == reference.Z );
			assert( p.x == float( v.X ) && p.y == float( v.Y ) && p.z == float( v.Z ) );
		};
		pivot( f.shoulder, s.shoulder, { -1, 15.75 * sign, 135.6 } );
		pivot( f.elbow, s.elbow, { -3.88, 21.915 * sign, 107.7 } );
		pivot( f.wrist, s.wrist, { 8.015, 26.673 * sign, 88.668 } );
		pivot( f.hip, s.hip, { 0, 8.8 * sign, 86 } );
		pivot( f.knee, s.knee, { 1.2, 8.8 * sign, 49.3 } );
		pivot( f.ankle, s.ankle, { -.8, 8.8 * sign, 10 } );
	}
	auto changed = resources::SkeletonBind::Nell.data;
	changed.leftWristCm.x += .125f;
	assert( valid( changed ) );
	const Bind<FVector> altered( changed );
	assert( altered.sides[0].wrist.X == 8.14 && altered.sides[1].wrist.X == 8.015 &&
			side<FVector>( 0 ).wrist.X == 8.015 );
	for ( int i : { -1, 2 } ) {
		try {
			(void)side( i );
			assert( false );
		} catch ( const std::out_of_range& ) {
		}
	}
}
} // namespace

int main() {
	using namespace orra;
	for ( const auto& r : resources::SkeletonBind::all )
		check( r );
	assert( !resources::SkeletonBind::find( {} ) );
	registered();
	std::printf( "%zu registered biped binds, %zu landmarks each\n", resources::SkeletonBind::all.size(),
				 std::size( landmarks ) );
}
