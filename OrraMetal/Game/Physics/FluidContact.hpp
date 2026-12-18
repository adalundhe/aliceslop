#pragma once
#include "Game/Physics/FluidLoad.hpp"

namespace orra::physics::water {
// A swept centre follows the same linear predictor used for a force
// sample. The rigid solver is still the sole owner of contact time.
struct Interval {
	float begin = 0, end = 1;
	bool clip( float p, float d, float low, float high ) {
		if ( d == 0 )
			return p >= low && p <= high;
		float a = ( low - p ) / d, b = ( high - p ) / d;
		if ( a > b )
			std::swap( a, b );
		begin = std::max( begin, a );
		end = std::min( end, b );
		return end > begin;
	}
	float mid() const { return .5f * ( begin + end ); }
};
inline float verticalRadiusCm( const Body& b ) {
	if ( b.shape.kind == Geometry::Sphere )
		return b.shape.halfCm.x;
	const V3 up = simd_act( simd_conjugate( simd_quaternion( b.rotation ) ), V3{ 0, 0, 1 } );
	return simd_dot( simd_abs( up ), b.shape.halfCm );
}

// Hamilton, NASA TM X-1781, appendix B, equation B1. Match a hemisphere
// to the wetted planform. The depth clamp and equal-area box mapping
// are our finite-domain approximations. This is virtual inertia, never
// pore water, displacement or extra gravitational mass.
inline float entrainedM3( const Body& pose, float surfaceDepthCm, float bedDepthCm ) {
	const V3 halfM = pose.shape.halfCm * .01f;
	const float level = .01f * surfaceDepthCm;
	const float area =
		pose.shape.kind == Geometry::Sphere
			? sphereAreaM2( halfM.x, -halfM.x, level, 1.f )
			: boxAreaM2( halfM, simd_quaternion( pose.rotation ), -simd_length( halfM ), level, V3{ 0, 0, 1 } );
	const float radius = std::sqrt( area / std::numbers::pi_v<float> );
	return area * std::min( ( 2.f / 3.f ) * radius, .01f * bedDepthCm );
}

// Split where a clipping plane enters a pole or crosses the equator.
// Three Gauss points integrate a translated spherical-cap volume and
// first moment exactly on each piece. Rotated box cuts are approximate.
struct Passage {
	struct Slice {
		float depthM{}, bedM{}, weight{};
	};
	std::array<Slice, 15> support{};
	int count = 0;
	Section mean{};
	V3 centreCm{};
	Interval occupied{};
	float wetShare{}, peakFraction{};
	float entrainedEndM3{}, entrainedGainM3{};
	float entryImpulse( float downwardMps, float inverseKg, float density ) const {
		if ( !( downwardMps > 0 && entrainedGainM3 > 0 ) )
			return 0;
		return downwardMps * ( density * entrainedGainM3 ) / ( 1.f + density * entrainedEndM3 * inverseKg );
	}
	float seconds() const { return wetShare * SimulationTick; }

	bool measure( const Body& pose, V3 to, float top, float bed, Interval interval ) {
		const V3 from = pose.positionCm;
		const V3 delta = to - from;
		const float half = verticalRadiusCm( pose );
		const float firstWater = top - ( from.z + delta.z * interval.begin );
		if ( !( top > bed ) || !interval.clip( from.z, delta.z, bed - half, top + half ) )
			return false;
		occupied = interval;
		wetShare = interval.end - interval.begin;
		const float z = from.z + delta.z * interval.mid();
		const float travel = std::abs( delta.z ) * wetShare;
		const float gap = std::min( top + half - z, z + half - bed );
		if ( gap <= 0 )
			return false;
		if ( delta.z < 0 && firstWater < half ) {
			const float lastWater = top - ( from.z + delta.z * interval.end );
			const float startVolume = firstWater <= -half ? 0.f : entrainedM3( pose, firstWater, top - bed );
			entrainedEndM3 = entrainedM3( pose, lastWater, top - bed );
			entrainedGainM3 = std::max( 0.f, entrainedEndM3 - startVolume );
		}
		float weightCentre = 0;
		const auto add = [&]( float t, float w ) {
			Body b = pose;
			b.positionCm.z = from.z + delta.z * t;
			const Section s = section( b, top, bed );
			if ( s.fraction <= 0 )
				return;
			support[count++] = { .01f * ( top - b.positionCm.z ), .01f * ( bed - b.positionCm.z ), w };
			mean.fraction += w * s.fraction;
			mean.momentM += w * s.momentM;
			weightCentre += t * w * s.fraction;
			peakFraction = std::max( peakFraction, s.fraction );
		};
		const bool deep = std::min( z - bed, top - z ) >= half + .5f * travel;
		if ( deep || travel <= .2f * std::min( half, gap ) )
			add( interval.mid(), 1.f );
		else {
			float splits[6] = { interval.begin, interval.end };
			int n = 2;
			for ( float level : { bed, bed + half, top - half, top } ) {
				const float t = ( level - from.z ) / delta.z;
				if ( t > interval.begin && t < interval.end )
					splits[n++] = t;
			}
			std::sort( splits, splits + n );
			for ( int j = 1; j < n; ++j ) {
				if ( splits[j] <= splits[j - 1] )
					continue;
				const float mid = .5f * ( splits[j] + splits[j - 1] ), span = splits[j] - splits[j - 1];
				const float w = span / wetShare, offset = .3872983346207417f * span;
				add( mid - offset, w * ( 5.f / 18.f ) );
				add( mid, w * ( 4.f / 9.f ) );
				add( mid + offset, w * ( 5.f / 18.f ) );
			}
		}
		if ( !( mean.fraction > 0 ) )
			return false;
		centreCm = from + delta * ( weightCentre / mean.fraction );
		mean.fraction = std::min( 1.f, mean.fraction );
		return true;
	}
	float drag( const Body& pose, V3 unit, float speed, float density, const Response& d ) const {
		float resistance = 0;
		for ( int i = 0; i < count; ++i ) {
			const auto& s = support[i];
			resistance += s.weight * dragKgS( pose, s.bedM, s.depthM, unit, speed, density, d );
		}
		return resistance;
	}
	// Only one centred, continuously submerged body can use the direct
	// velocity solution. The circumsphere also covers a turn between
	// samples. A clipped or eccentric load keeps its point-mass bound.
	bool fullDepth( const Body& mid, V3 endCm ) const {
		if ( count != 1 || wetShare != 1.f || mean.fraction != 1.f || entrainedGainM3 > 0.f ||
			 simd_any( mean.momentM != V3{} ) )
			return false;
		const float radius =
			mid.shape.kind == Geometry::Sphere ? mid.shape.halfCm.x : simd_length( mid.shape.halfCm );
		const auto& slab = support[0];
		const float halfTravel = std::abs( endCm.z - mid.positionCm.z );
		return 100.f * std::min( slab.depthM, -slab.bedM ) >= radius + halfTravel;
	}
	// Net drive includes weight and lift once. Return the drag part
	// only, so the opposite momentum sent to the liquid excludes gravity.
	V3 bodyDrag( const Body& mid, V3 endCm, V3 arm, V3 slip, float speed, float mass, V3 driveNs, float density,
				 const Response& d ) const {
		if ( speed == 0.f && simd_all( driveNs == V3{} ) )
			return {};
		// Cheap bound on the creeping response. The mixed resistance
		// above pressure is below four times that limit on both shapes.
		const V3 h = .01f * mid.shape.halfCm;
		constexpr float pi = std::numbers::pi_v<float>;
		const bool sphere = mid.shape.kind == Geometry::Sphere;
		const float upper =
			( sphere ? 6.f * pi * h.x : 1.384f * 8.f * pi * simd_reduce_max( h ) ) * d.viscosityPaS;
		const bool deep = 4.f * upper * SimulationTick > .01f * mass && fullDepth( mid, endCm );
		if ( speed == 0.f && !deep )
			return {};
		const V3 dir = speed > 0.f ? slip / speed : simd_normalize( -driveNs );
		const V3 lever = simd_cross( arm, dir );
		const float inverseMass = 1.f / mass + simd_dot( lever, inverseInertia( mid, lever ) );
		const float resistance = drag( mid, dir, speed, density, d );
		const V3 limited = slip * std::min( 1.f / inverseMass, resistance * seconds() );
		if ( !deep )
			return limited;
		const auto& slab = support[0];
		const float pressure =
			sphere ? .22f * density * speed * sphereAreaM2( h.x, slab.bedM, slab.depthM, dir.z )
				   : .5f * density * 1.07f *
						 boxAreaM2( h, simd_quaternion( mid.rotation ), slab.bedM, slab.depthM, dir ) * speed;
		const float viscous = ( resistance - pressure ) * SimulationTick / mass;
		if ( viscous <= .01f )
			return limited;
		// For dr/dt = -a - k r/m use the exact half-interval slip for
		// frozen k, then sample k once more there for mixed resistance.
		const float q = resistance * SimulationTick / mass;
		const float half = -std::expm1( -.5f * q );
		const V3 centre = slip * ( 1.f - half ) - driveNs * ( ( half / q ) / mass );
		const float rate = simd_length( centre );
		const float corrected =
			drag( mid, rate > 0.f ? centre / rate : dir, rate, density, d ) * SimulationTick / mass;
		const float decay = -std::expm1( -corrected );
		const V3 resolved = slip * ( mass * decay ) + driveNs * ( decay / corrected - 1.f );
		if ( viscous >= .02f )
			return resolved;
		// The explicit low-rate impulse differs by about 0.5% at the
		// lower threshold. Join continuously to avoid a wake impulse.
		const float t = ( viscous - .01f ) * 100.f;
		return limited + ( resolved - limited ) * ( t * t * ( 3.f - 2.f * t ) );
	}
};

// Lee et al. 2016, equations 2–3, pole solution at constant viscosity.
// Coverage tracks a thin external film in active time. Pore water has
// its own mass and remains the material owner's responsibility.
inline float film( const Body& b, float wetFraction, V3 gravity, const Response& d ) {
	const float cover = std::sqrt( std::clamp( wetFraction, 0.f, 1.f ) );
	if ( b.wetness <= cover )
		return cover;
	const float g = simd_length( gravity );
	const float radius = b.shape.kind == Geometry::Sphere
							 ? .01f * b.shape.halfCm.x
							 : std::cbrt( (.75f / std::numbers::pi_v<float>)*volumeM3( b.shape ) );
	const float h = b.wetness * d.filmReferenceM;
	const float decay =
		( 4.f / 3.f ) * d.residualDensityKgM3 * g * h * h * SimulationTick / ( d.viscosityPaS * radius );
	return std::max( cover, b.wetness / std::sqrt( 1.f + decay ) );
}
} // namespace orra::physics::water
