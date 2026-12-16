#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace orra::physics::water {
// Stable physical membership, independent of the order of resident reaches.
// The maximum level is measured above this cell's fixed bed in metres.
// Use mouthAt to retain an actual aperture point across topology changes.
struct Mouth {
	uint64_t reach{};
	int site = -1;
	double rimM{};
	double xM{}, yM{};
	bool anchored{};
	float intoX{}, intoY{};
	uint64_t owner{};
	explicit operator bool() const { return reach && site >= 0; }
};

// Partition the surveyed aperture once on registration. One receiving
// cell gets one inventory. offsetM identifies a supported point, measured
// along (-normal.y,normal.x) from the authored seat in metres.
struct SeatStrip {
	Mouth mouth{};
	double widthM{}, offsetM{};
};
struct SeatResult {
	size_t count{};
	double widthM{}, blockedM{};
	bool valid{};
};

// The geometry, the service state of the moving leaf and its losses come
// from the drain owner. Opening is a fraction of available clear width.
// A settled weighing flap can carry a positive cracking head.
struct Flap {
	uint64_t id{};
	double sillM{}, crownM{}, widthM{}, coefficient{}, opening = 1., crackingM{};
};

// SI, one common elevation datum. Capacity is the amount available for
// withdrawal upstream or unoccupied storage downstream, never a source.
struct Head {
	double levelM{}, areaM2{}, capacityM3{}, densityKgM3 = 1000., pressurePa = 101325.;
	bool valid() const {
		return std::isfinite( levelM ) && std::isfinite( areaM2 ) && areaM2 > 0. &&
			   std::isfinite( capacityM3 ) && capacityM3 >= 0. && std::isfinite( densityKgM3 ) &&
			   densityKgM3 > 0. && std::isfinite( pressurePa ) && pressurePa >= 0.;
	}
};
enum class GateState : uint8_t { Invalid, Closed, Empty, BelowSill, TideLocked, Full, Discharging, Unresolved };
struct Relief {
	GateState state = GateState::Invalid;
	double movedM3{}, rateM3s{};	   // accepted integral, initial free rate before storage constraints
	double upstreamM{}, downstreamM{}; // final levels at full acceptance
	// An offer carries no mass or work until its owner reports payment.
	double movedKg{}, pressureWorkJ{}, maximumImpulseNs{};
	uint64_t owner{};
	explicit operator bool() const { return movedM3 > 0.; }
};

namespace tide {
// Integral of sqrt(h(z)) across one interval of piecewise linear
// differential head. Rationalization gives the exact constant-head limit
// without subtracting almost equal powers in the drowned case.
inline double section( double dz, double a, double b ) {
	if ( dz <= 0. || a < 0. || b < 0. || a + b == 0. )
		return 0.;
	const double x = std::sqrt( a ), y = std::sqrt( b );
	return ( 2. / 3. ) * dz * ( a + x * y + b ) / ( x + y );
}

struct Bands {
	double submerged{}, free{}, low{}, split{}, high{};
	double discharge() const { return section( submerged, low, split ) + section( free, split, high ); }
	// Integrate H and H^(3/2) over the same wet strip. Divide by the
	// discharge integral only after combining the two portions.
	double momentum() const { return .5 * ( submerged * ( low + split ) + free * ( split + high ) ); }
	double work() const {
		const auto power = []( double dz, double a, double b ) {
			if ( dz == 0. || a + b == 0. )
				return 0.;
			const double x = std::sqrt( a ), y = std::sqrt( b );
			return .4 * dz * ( a * a + a * b + b * b + x * y * ( a + b ) ) / ( x + y );
		};
		return power( submerged, low, split ) + power( free, split, high );
	}
};
struct Aperture {
	double sill{}, crown{}, ratio{}, bias{}, factor{};
	Bands wet( double up, double down ) const {
		const double top = std::min( up + std::min( 0., bias ), crown );
		if ( top <= sill )
			return {};
		const double split = std::clamp( down, sill, top );
		const double submerged = ( up - down ) + bias;
		// A one-way gate cannot carry simultaneous counterflows. Hold
		// the flap shut if any wetted layer has adverse pressure.
		const double atSplit = split > sill ? submerged + ( 1. - ratio ) * ( down - split ) : up - split + bias;
		const double atBottom = split > sill ? submerged + ( 1. - ratio ) * ( down - sill ) : atSplit;
		const double atTop = split == top ? atSplit : std::max( 0., ( up + bias ) - top );
		if ( atBottom < 0. || atSplit < 0. || atTop < 0. )
			return {};
		return { split - sill, top - split, atBottom, atSplit, atTop };
	}
	double rate( double up, double down ) const { return factor * wet( up, down ).discharge(); }
};
inline Aperture aperture( const Flap& f, const Head& source, const Head& tail, double downMps2 ) {
	return { f.sillM, f.crownM, tail.densityKgM3 / source.densityKgM3,
			 ( source.pressurePa - tail.pressurePa ) / ( source.densityKgM3 * downMps2 ) - f.crackingM,
			 f.coefficient * f.opening * f.widthM * std::sqrt( 2. * downMps2 ) };
}
} // namespace tide

// A passive pressure boundary between two finite stores. Backward Euler
// incorporates the simultaneous fall of the source and rise of the tail.
// The signed level gap is invariant under a vertical world-origin rebase.
inline Relief relief( const Flap& f, Head source, Head tail, double dtS, double downMps2 ) {
	if ( !f.id || !std::isfinite( f.sillM ) || !std::isfinite( f.crownM ) || !( f.crownM > f.sillM ) ||
		 !std::isfinite( f.widthM ) || !( f.widthM > 0. ) || !( f.coefficient > 0. && f.coefficient <= 1. ) ||
		 !( f.opening >= 0. && f.opening <= 1. ) || !( f.crackingM >= 0. ) || !std::isfinite( f.crackingM ) ||
		 !source.valid() || !tail.valid() || !std::isfinite( dtS ) || !( dtS > 0. ) ||
		 !std::isfinite( downMps2 ) || downMps2 < 0. )
		return {};
	const auto hold = [&]( GateState state ) { return Relief{ state, 0., 0., source.levelM, tail.levelM }; };
	if ( f.opening == 0. || downMps2 == 0. )
		return hold( GateState::Closed );
	if ( source.capacityM3 == 0. )
		return hold( GateState::Empty );
	if ( source.levelM <= f.sillM )
		return hold( GateState::BelowSill );
	if ( tail.capacityM3 == 0. )
		return hold( GateState::Full );
	const auto aperture = tide::aperture( f, source, tail, downMps2 );
	const double rate = aperture.rate( source.levelM, tail.levelM );
	if ( !std::isfinite( rate ) )
		return {};
	if ( !( rate > 0. ) )
		return hold( GateState::TideLocked );
	const auto upstream = [&]( double m3 ) { return source.levelM - m3 / source.areaM2; };
	const auto downstream = [&]( double m3 ) { return tail.levelM + m3 / tail.areaM2; };
	const auto canFlow = [&]( double m3 ) {
		return m3 <= dtS * aperture.rate( upstream( m3 ), downstream( m3 ) );
	};
	double lo = 0., hi = std::min( { rate * dtS, ( source.levelM - f.sillM ) * source.areaM2, source.capacityM3,
									 tail.capacityM3 } );
	if ( canFlow( hi ) )
		lo = hi;
	else
		for ( int k = 0; k < 48; ++k ) {
			const double mid = lo + .5 * ( hi - lo );
			if ( mid == lo || mid == hi )
				break;
			if ( canFlow( mid ) )
				lo = mid;
			else
				hi = mid;
		}
	if ( !( lo > 0. ) )
		return hold( GateState::TideLocked );
	// At equilibrium two adjacent representable heads need not be equal.
	// Reissuing the last fraction of one ulp would create gross turnover
	// each time the same still boundary is queried. Reject only when
	// both stages are unchanged AND the next representable motion shuts
	// the flap. A genuinely small inventory or short pulse can still pay.
	if ( upstream( lo ) == source.levelM && downstream( lo ) == tail.levelM &&
		 aperture.rate( std::nextafter( source.levelM, -INFINITY ), std::nextafter( tail.levelM, INFINITY ) ) ==
			 0. )
		return hold( GateState::TideLocked );
	return { GateState::Discharging, lo, rate, upstream( lo ), downstream( lo ), 0., 0., 0., f.id };
}

// Return the terminal-pressure budget for an already committed parcel.
// The owner resolves storage geometry to the actual stage change. There
// is no assumed drop to a lower bed and no credit for exterior motion.
inline Relief paid( const Flap& f, Head source, Head tail, const Relief& offer, double acceptedM3,
					double downMps2 ) {
	if ( !offer )
		return offer;
	if ( offer.state != GateState::Discharging || offer.owner != f.id || !f.id || offer.movedKg != 0. ||
		 !( acceptedM3 > 0. && acceptedM3 <= offer.movedM3 && acceptedM3 <= source.capacityM3 &&
			acceptedM3 <= tail.capacityM3 ) ||
		 !std::isfinite( acceptedM3 ) || !source.valid() || !tail.valid() || !std::isfinite( downMps2 ) ||
		 !( downMps2 > 0. ) || !( f.opening > 0. && f.opening <= 1. ) ||
		 !( f.coefficient > 0. && f.coefficient <= 1. ) || !( f.widthM > 0. ) || !( f.crownM > f.sillM ) ||
		 !( f.crackingM >= 0. ) )
		return {};
	const double up = source.levelM - acceptedM3 / source.areaM2;
	const double down = tail.levelM + acceptedM3 / tail.areaM2;
	const auto strips = tide::aperture( f, source, tail, downMps2 ).wet( up, down );
	const double q = strips.discharge();
	const double mass = acceptedM3 * source.densityKgM3;
	Relief receipt{ GateState::Discharging, acceptedM3, offer.rateM3s, up, down, mass, 0., 0., f.id };
	if ( q > 0. ) {
		const double energy = mass * downMps2 * ( strips.work() / q );
		const double thrust = mass * std::sqrt( 2. * downMps2 ) * ( strips.momentum() / q );
		if ( std::isfinite( energy ) && std::isfinite( thrust ) && energy > 0. && thrust > 0. ) {
			receipt.pressureWorkJ = energy;
			receipt.maximumImpulseNs = std::min( thrust, std::sqrt( 2. * mass * energy ) );
		}
	}
	return receipt;
}

struct Outfall {
	Flap flap{};
	Mouth source{}, destination{};
};
// A separate, finite boundary. Loss outside the streamed world is never
// inferred from the absence of a downstream hydraulic chart.
struct Reservoir {
	uint64_t id{};
	Head tail{};
	double receivedM3{};
};
} // namespace orra::physics::water
