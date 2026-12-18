#include "Game/Environment/MaterialTransport.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

using namespace orra;
using namespace orra::fabrication;
static void need( bool p ) {
	if ( !p )
		throw std::runtime_error( "Material transport contract" );
}
static bool near( double x, double y, double rel = 1.e-5 ) {
	return std::abs( x - y ) <= rel * std::max( std::abs( y ), 1.e-30 );
}
static Layer face( const Resource<resources::Fabric::Data>& r, V2 axis = { 1, 0 } ) {
	return { 1223, r.uuid, r.data, r.data.referenceThicknessM, 0, 0, 35, axis };
}
int main() {
	namespace f = resources::Fabric;
	unsigned trials = 0;
	for ( const auto& m : f::all ) {
		auto layer = face( m );
		const auto r = transport( layer );
		need( r && r->profile && r->layer == layer.id && r->material == layer.material &&
			  r->volumetricHeatJm3K > 0 );
		auto& d = layer.data;
		const auto& k = r->permeabilityM2;
		need( k.along >= 0 && k.across >= 0 && k.through >= 0 &&
			  near( k.through * 998.2 * 9.80665 / .001002, d.conductivityMps ) );
		need( r->thermalWmK.through > 0 && r->thermalWmK.along > 0 && r->thermalWmK.across > 0 );
		const auto gas = r->vapourKgMsPa( 293.15, 101325. );
		if ( gas ) {
			need( gas->through >= 0 && gas->along >= 0 && gas->across >= 0 );
			need( near( r->vapourKgMsPa( 293.15, 50662.5 )->through, 2 * gas->through ) );
		}
		if ( r->sorption ) {
			double prev = -1.;
			for ( int i = 30; i <= 95; ++i ) {
				const auto q = r->sorptionKgKg( double( i ) / 100. );
				need( q && *q >= prev && *q * d.dryDensityKgM3 <= 998.2 * d.connectedFraction );
				prev = *q;
			}
		}
		for ( int a = 0; a < 64; ++a ) {
			const float ang = a * .125f;
			V2 normal{ std::cos( ang ), std::sin( ang ) }, b{ -normal.y, normal.x };
			layer.orientation = normal;
			const auto t = transport( layer ).value();
			need( near( k.inPlane( normal, b ), k.across ) && near( k.inPlane( normal, normal ), k.along ) );
			need( near( k.inPlane( normal, -b ), k.across ) );
			need( near( t.roughnessM.inPlane( normal, normal ), r->roughnessM.along ) );
			need( near( t.roughnessM.inPlane( normal, b ), r->roughnessM.across ) );
			V2 delta{ .72f, -.88f };
			auto q = k.transform( normal, delta );
			double work = delta.x * q[0] + delta.y * q[1];
			need( work >= 0 && near( work, k.inPlane( normal, delta ) * simd_dot( delta, delta ) ) );
			++trials;
		}
		auto other = face( m );
		other.id = 0;
		need( !transport( other ) );
		other = face( m );
		other.material = {};
		need( !transport( other ) );
		other = face( m );
		other.data.stockId += 1;
		need( !transport( other ) );
		// Vary the placed sample without changing its stock UUID.
		other = face( m );
		other.data.conductivityMps *= .25f;
		other.data.roughnessM *= .5f;
		auto fitted = transport( other ).value();
		need( near( fitted.permeabilityM2.through, k.through * .25 ) &&
			  near( fitted.roughnessM.across, r->roughnessM.across * .5 ) );
	}
	const auto iron = transport( face( f::CastIron ) ).value();
	const auto grease = transport( face( f::WheelGrease ) ).value();
	need( iron.vapourKgMsPa( 293, 101325 )->through == 0. && iron.sorptionKgKg( .99 ) == 0. );
	need( !grease.vapourKgMsPa( 293, 101325 ) && !grease.sorptionKgKg( .65 ) );
	need( iron.permeabilityM2.through == 0. && grease.permeabilityM2.through == 0. );
	auto oak = transport( face( f::Oak ) ).value();
	auto end = transport( face( f::WoodPavior ) ).value();
	auto sand = transport( face( f::JointSand ) ).value();
	need( oak.permeabilityM2.along > oak.permeabilityM2.through &&
		  end.permeabilityM2.through > end.permeabilityM2.along );
	need( near( *oak.sorptionKgKg( .3 ), .062 ) && near( *oak.sorptionKgKg( .65 ), .12 ) &&
		  near( *oak.sorptionKgKg( .725 ), .14 ) );
	need( !oak.sorptionKgKg( .961 ) && !oak.sorptionKgKg( .265 ) );
	need( near( sand.permeabilityM2.along, sand.permeabilityM2.across ) );
	need( near( transport( face( f::RedKiln ) )->volumetricHeatJm3K, 1820. * 868. ) );
	unsigned rejected = 0;
	auto invalid = [&]( auto f ) {
		try {
			f();
		} catch ( const std::invalid_argument& ) {
			++rejected;
			return;
		}
		throw std::runtime_error( "Admitted invalid material state" );
	};
	invalid( [&] { (void)transport( face( f::Oak, V2{ 0, 0 } ) ); } );
	invalid( [&] { (void)iron.vapourKgMsPa( 0., 1. ); } );
	invalid( [&] { (void)oak.vapourKgMsPa( 293., -1. ); } );
	invalid( [&] { (void)sand.sorptionKgKg( std::numeric_limits<double>::quiet_NaN() ); } );
	invalid( [&] { (void)oak.sorptionKgKg( 93. ); } );
	invalid( [&] { (void)oak.permeabilityM2.transform( V2{ 1, 0 }, V2{ NAN, 1 } ); } );
	// Signed street placements including loose material.
	unsigned sections = 0;
	for ( int i = -24; i <= 24; ++i )
		for ( int j = -24; j <= 24; ++j ) {
			auto q = paving( V2{ i * 18.375f, j * 177.25f } );
			auto body = transport( q.body ).value(), loose = transport( q.deposit ).value();
			need( body.layer != loose.layer && body.material == q.body.material &&
				  loose.material == q.deposit.material );
			need( body.profile != loose.profile );
			++sections;
		}
	printf(
		"Transport %zu stocks %u turns %u sections %u bad inputs rejected. Pine and oak are wood analogues.\n",
		f::all.size(), trials, sections, rejected );
}
