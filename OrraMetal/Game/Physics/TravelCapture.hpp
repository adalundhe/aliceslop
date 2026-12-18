#pragma once
#include "Game/Physics/TravelTrace.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/Flight.hpp"
#include <algorithm>

namespace orra::physics::travel {
struct Trace {
	std::array<Plane, 2> axes{};
	V3 old{}, proposed{}, afterCast{}, afterTravel{};
	double dt{}, kg{}, verticalCmps{};
	bool aloft{};
	Stops settled{};
	void hit( int i, const City::Parcel& p, uint32_t raw, City::Matter material, V3 low, V3 high, V3 normal,
			  float radius, float height ) {
		axes[i] = { low, high, normal, p.x, p.y, p.lod, raw, radius, height, boundaryMaterial( material ) };
	}
	void record( int axis, V3 end, const FlightInterval& flight, double vxCmps, double vyCmps,
				 double remainingCmps ) {
		const auto& f = axes[axis];
		// The last velocity clamp can include a moving body, a navigation
		// limit or a flight veto. It may be assigned only once.
		if ( !f || settled.count == 2 || !( dt > 0. && kg > 0. ) || flight.capped ||
			 simd_any( afterCast.xy != proposed.xy ) || simd_any( end.xy != afterTravel.xy ) )
			return;
		const int other = 1 - axis;
		const double sign = f.normal[axis], incoming = axis == 0 ? vxCmps : vyCmps;
		const double distance = double( proposed[axis] ) - old[axis];
		const double after = remainingCmps * .01, before = incoming * .01;
		if ( !( distance * sign < 0 && sign * before < 0 && sign * after <= 0 &&
				sign * ( after - before ) > 0 ) )
			return;
		const double u = ( double( end[axis] ) - old[axis] ) / distance;
		if ( !( u >= 0 && u < 1 ) )
			return; // not a depenetration
		const auto limited = [&]( int k ) {
			return float( std::clamp( double( old[k] ) + u * ( double( proposed[k] ) - old[k] ),
									  double( std::min( old[k], end[k] ) ),
									  double( std::max( old[k], end[k] ) ) ) );
		};
		V3 at = { limited( 0 ), limited( 1 ), old.z };
		at[axis] = end[axis];
		// Axis splitting can otherwise manufacture a witness on a
		// corner outside the tangential projection at this instant.
		if ( !( at[other] > f.lowCm[other] && at[other] < f.highCm[other] ) )
			return;
		double vz{};
		if ( aloft ) {
			const double t = u * dt;
			if ( flight.landed && t >= flight.firstFloorS )
				at.z = end.z;
			else {
				at.z = float( old.z + t * ( verticalCmps - .5 * gravityCm * t ) );
				vz = verticalCmps - gravityCm * t;
				// Exclude a clamped launch or an unresolved overhead stop.
				if ( !flight.landed && std::abs( ( old.z + dt * ( verticalCmps - .5 * gravityCm * dt ) ) -
												 flight.heightCm ) > .001 )
					return;
			}
		}
		const float lower = std::max( f.lowCm.z, at.z + 16.f ),
					upper = std::min( f.highCm.z, at.z + f.heightCm );
		if ( !( lower < upper ) )
			return;
		City::Parcel p{ f.x, f.y, f.lod, 0, {}, {}, {} };
		V3 point = at;
		point[axis] = sign < 0 ? f.lowCm[axis] : f.highCm[axis];
		point.z = lower;
		Stop r{};
		r.face = f;
		r.centreCm = at;
		r.axisPointCm = point;
		r.zMinCm = lower;
		r.zMaxCm = upper;
		r.surface = boundaryId( p, f.raw );
		r.axisFraction = u;
		r.massKg = kg;
		r.relativeBeforeMps = { float( vxCmps * .01 ), float( vyCmps * .01 ), float( vz * .01 ) };
		r.relativeAfterMps = r.relativeBeforeMps;
		r.relativeAfterMps[axis] = float( after );
		r.normalNs = kg * sign * ( after - before );
		r.removedJ = .5 * kg * ( before - after ) * ( before + after );
		if ( !( r.normalNs > 0. && r.removedJ > 0. &&
				std::isfinite( r.normalNs + r.removedJ + vz + vxCmps + vyCmps ) ) )
			return;
		settled.axes[settled.count++] = r;
		if ( settled.count == 2 && u < settled.axes[0].axisFraction )
			std::swap( settled.axes[0], settled.axes[1] );
	}
};
} // namespace orra::physics::travel
