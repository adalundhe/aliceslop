#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include <cstdio>
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace {
using namespace engine::animation::frontier;
using Settings = LocomotionWarpingConfig;
Settings program( engine::core::ConfigRegistry& registry ) {
	return *engine::core::requireConfigOrThrow( Settings::loadDefaultConfig( registry ) );
}
using Limit = PelvisFit::Limit;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
double distance( simd_double3 a, simd_double3 b ) { return simd_length( a - b ); }
void bilateral( const LocomotionWarpingConfig& cfg ) {
	// One ankle is farther away in plan than the working leg length.
	const LegReach right{ { -53., 32., 14. }, { 0., 8.8, 0. }, 76.07 };
	const LegReach left{ { -17., -2., 10. }, { 0., -8.8, 0. }, 76.07 };
	const simd_double3 target{ -2., -31., 81. };
	auto result = fitBilateralReach( target, left, right, 1., cfg );
	require( result.limit == Limit::Reached && result.pelvisCm.z > right.ankleCm.z &&
			 result.pelvisCm.z >= target.z - cfg.maxPelvisDropCm, "A long reach folded both hips to the floor" );
	auto mirror = fitBilateralReach( target, right, left, 1., cfg );
	require( distance( result.pelvisCm, mirror.pelvisCm ) < 1e-9, "The last constraint overwrote the first" );
	const auto offset = simd_double3{ 4215., -8821., 117. };
	LegReach a = right, b = left;
	a.ankleCm += offset;
	b.ankleCm += offset;
	const auto shifted = fitBilateralReach( target + offset, a, b, 1., cfg );
	require( distance( shifted.pelvisCm - offset, result.pelvisCm ) < 1e-8, "Moved origin changed reach" );
	const LegReach single{ {}, {}, 100. };
	const auto centre = simd_double3{0.,0.,63.};
	auto free = fitBilateralReach( centre, single, single, 0., cfg );
	require( free.limit == Limit::Free && distance( free.pelvisCm, centre ) == 0., "Free ring was disturbed" );
	auto narrow = single, wide = single;
	narrow.articulatedLengthCm = 85.;
	auto same = fitBilateralReach( simd_double3{ 0., 0., 92. }, single, narrow, 1., cfg );
	require( std::abs( same.pelvisCm.z - 85. * cfg.softStretchStartRatio ) < 1e-9,
			 "Coaxial unequal limbs changed reach" );
	wide.ankleCm.x = 200.;
	auto split = fitBilateralReach( centre, single, wide, 1., cfg );
	require( split.limit == Limit::Separated && split.pelvisCm.x == 100., "Impossible marks silently accepted" );
	wide.ankleCm.x = 100. * ( cfg.maxLegExtensionRatio + double( cfg.softStretchStartRatio ) );
	auto strain = fitBilateralReach( simd_double3{ 98., 0., 10. }, single, wide, 1., cfg );
	require( strain.limit == Limit::Flexion, "Available extension reserve ignored" );
	auto tall = fitBilateralReach( simd_double3{ 0., 0., 180. }, single, single, 0., cfg );
	require( tall.limit == Limit::Height, "Height limit silently exceeded" );
	std::printf( "Long reach pelvis %.6f %.6f %.6f cm\n", result.pelvisCm.x, result.pelvisCm.y, result.pelvisCm.z );
}
void sweep( const LocomotionWarpingConfig& cfg ) {
	const LegReach a{ { -47., 5., 2. }, { 0., -8., 0. }, 88. };
	const LegReach b{ { 58., 2., 3. }, { 0., 9., 0. }, 85. };
	int n = 0, onCircle = 0, clipped = 0, free = 0;
	double worst = 0.;
	for ( int i = 0; i <= 12; ++i ) {
		const double load = double( i ) / 12.;
		const auto reach = std::lerp( double( cfg.maxLegExtensionRatio ), double( cfg.softStretchStartRatio ), load );
		const double r1 = reach * a.articulatedLengthCm, r2 = reach * b.articulatedLengthCm;
		for ( double z : { 42., 68., 77. } ) {
			simd_double3 prior{};
			for ( int j = -384; j <= 384; ++j ) {
				const simd_double3 target{ .25 * j, 13., z };
				const auto fit = fitBilateralReach( target, a, b, load, cfg );
				const auto flip = fitBilateralReach( target, b, a, load, cfg );
				require( fit.limit == flip.limit && distance( fit.pelvisCm, flip.pelvisCm ) <= 1e-8,
						 "Exchanging legs changed the pose" );
				const double ar = distance( fit.pelvisCm + a.hipOffsetCm, a.ankleCm );
				const double br = distance( fit.pelvisCm + b.hipOffsetCm, b.ankleCm );
				require( ar <= r1 + 1e-9 && br <= r2 + 1e-9, "A placed foot missed reach" );
				require( fit.pelvisCm.z >= z - cfg.maxPelvisDropCm - 1e-9, "Feasible height lost" );
				onCircle += std::abs( ar - r1 ) < 1e-9 && std::abs( br - r2 ) < 1e-9;
				clipped += std::abs( fit.pelvisCm.z - ( z - cfg.maxPelvisDropCm ) ) < 1e-9;
				free += fit.limit == Limit::Free;
				// Metric projection onto a fixed convex set is non-expansive.
				if ( j != -384 )
					worst = std::max( worst, distance( fit.pelvisCm, prior ) );
				prior = fit.pelvisCm;
				++n;
			}
		}
	}
	require( worst <= .25 + 1e-8 && onCircle && clipped && free, "Sweep failed a continuity or coverage check" );
	std::printf( "%d poses, %d double boundary, %d at height, %d free. Largest step %.9g for .25 cm input\n",
				 n, onCircle, clipped, free, worst );
}
// Sweep the boundary itself. A fixed-height lateral sweep with
// room to spare misses both extension-reserve transitions.
void crossover( const LocomotionWarpingConfig& cfg ) {
	const double length = 100., half = 60.;
	const LegReach a{ { -half, 0., 0. }, {}, length }, b{ { half, 0., 0. }, {}, length };
	const auto zTop = [&]( double r ) { return std::sqrt( length * length * r * r - half * half ); };
	int count = 0;
	double worst = 0., freeError = 0., strainError = 0., heightError = 0.;
	for ( const auto r : {cfg.softStretchStartRatio, cfg.maxLegExtensionRatio} ) {
		const auto top = zTop( r );
		for ( double lateral : { -19., 0., 19. } ) {
			constexpr double epsilon = 1e-8;
			const auto p = [&]( double z ) {
				return fitBilateralReach( simd_double3{ 0., lateral, z + cfg.maxPelvisDropCm }, a, b, 1., cfg );
			};
			const auto prior = p( top - epsilon ), next = p( top + epsilon );
			worst = std::max( worst, distance( prior.pelvisCm, next.pelvisCm ) );
		}
	}
	for ( int i = 0; i <= 1600; ++i ) {
		const double z = 72. + i / 100.;
		const double soft = zTop( cfg.softStretchStartRatio ), hard = zTop( cfg.maxLegExtensionRatio );
		const auto v = fitBilateralReach( simd_double3{ 0., 23., z + cfg.maxPelvisDropCm }, a, b, 1., cfg );
		const simd_double3 correct{ 0., 0., std::min( z,hard ) };
		if ( z <= soft ) {
			const double d = distance( v.pelvisCm, a.ankleCm ) - length * cfg.softStretchStartRatio;
			freeError = std::max( freeError, std::max( z - v.pelvisCm.z, d ) );
		} else if ( z <= hard ) {
			strainError = std::max( strainError, distance( v.pelvisCm, correct ) );
			require( v.limit == Limit::Flexion, "Reserve status lost" );
		} else {
			heightError = std::max( heightError, distance( v.pelvisCm, correct ) );
			require( v.limit == Limit::Height, "Infeasible height not reported" );
		}
		++count;
	}
	std::printf( "Reserve transitions %d plus six crossings. Change across 2e-8 cm %.9g. Errors %.8g %.8g %.8g cm\n",
				 count, worst, freeError, strainError, heightError );
	require( worst <= std::sqrt( 2. * length * 2.e-8 )+1.e-6 && freeError < 1e-7 && strainError < 1e-7 &&
			 heightError < 1e-7, "Discontinuous extension reserve" );
}
void graded( const LocomotionWarpingConfig& cfg ) {
	// Different leg lengths and uneven ground. Independent feasibility
	// check by intersecting the two circles at a candidate height.
	int clamps = 0, relaxed = 0, impossible = 0;
	for ( int i = -12; i <= 12; ++i ) for ( unsigned j = 0; j < 124; ++j ) {
		const LegReach a{ { -49., 3., double( i ) }, { 2., 7., 0. }, 82. };
		const LegReach b{ { 37., 0., double( i * -2 ) }, { -2., -9., 0. }, 91. };
		const auto aa=a.ankleCm-a.hipOffsetCm, bb=b.ankleCm-b.hipOffsetCm;
		const simd_double3 target{ 17., double(i), 40.+double( j )*.75 };
		const double low=target.z-cfg.maxPelvisDropCm;
		auto possible=[&]( double z, double scale ) {
			auto disk=[](double r,double h){return std::sqrt(std::max(0.,r*r-h*h));};
			if ( (z-aa.z)>scale*a.articulatedLengthCm || (z-bb.z)>scale*b.articulatedLengthCm )return false;
			return disk(scale*a.articulatedLengthCm,z-aa.z)+disk(scale*b.articulatedLengthCm,z-bb.z)
					>=simd_length(aa.xy-bb.xy);
		};
		const auto v = fitBilateralReach( target,a,b,1.,cfg );
		const auto q = fitBilateralReach( target,b,a,1.,cfg );
		require( distance(v.pelvisCm,q.pelvisCm)<1.e-7,"Ground slope introduced a favoured side" );
		const double ratio=std::max(distance(v.pelvisCm,aa)/a.articulatedLengthCm,
									distance(v.pelvisCm,bb)/b.articulatedLengthCm);
		require( ratio<=cfg.maxLegExtensionRatio+1.e-8, "Overextended leg on slope" );
		if ( possible(low,cfg.softStretchStartRatio) ) {
			require( ratio<=cfg.softStretchStartRatio+1.e-8 && v.pelvisCm.z>=low-1.e-7, "Lost usable reserve" );
			++clamps;
		} else if( possible(low,cfg.maxLegExtensionRatio) ){
			require( !possible(low,ratio-1.e-6) && v.pelvisCm.z>=low-1.e-7 && v.limit==Limit::Flexion,
					 "Skipped available knee bend" );
			++relaxed;
		} else {
			require( !possible(v.pelvisCm.z+1.e-5,cfg.maxLegExtensionRatio) && v.limit==Limit::Height,
					 "Discarded attainable seat height" );
			++impossible;
		}
	}
	require( clamps && relaxed && impossible,"No boundary grades tested" );
	std::printf("Unequal legs on 25 slopes. Regular %d, using reserve %d, below height %d\n",clamps,relaxed,impossible);
}

void layers( engine::core::ConfigRegistry& r, const Settings& base ) {
	const auto key = "Animation/Frontier/LocomotionWarping";
	const LegReach leg{ {}, {}, 100. };
	const auto apply = [&]( const Settings& cfg ) {
		return fitBilateralReach( simd_double3{ 0., 0., 100. }, leg, leg, 1., cfg ).pelvisCm.z;
	};
	auto a = apply( base );
	r.setEngineOverrideJson( key, R"({"soft_stretch_start_ratio":0.87})" );
	const auto changed = program( r );
	auto b = apply( changed );
	require( a != b && std::abs( b - 87. ) < 1e-4 && apply( base ) == a, "Session layer not bound to reach" );
	for ( auto bad : { R"({"soft_stretch_start_ratio":0.93,"max_leg_extension_ratio":0.91})",
					   R"({"max_pelvis_drop_cm":-2.0})" } ) {
		r.setEngineOverrideJson( key, bad );
		bool rejected = false;
		try { (void)program( r ); } catch ( const std::exception& ) { rejected = true; }
		require( rejected, "Invalid registered limits were accepted" );
	}
	std::printf( "Compatible layers reached %.6g and %.6g cm. Two invalid settings rejected\n", a, b );
}
}
int main() {
	std::setbuf( stdout, nullptr );
	auto session=game::orra::runtime::projectRegistry();
	auto& r=*session;
	const auto cfg = program( r );
	bilateral( cfg );
	sweep( cfg );
	crossover( cfg );
	graded( cfg );
	layers( r, cfg );
}

