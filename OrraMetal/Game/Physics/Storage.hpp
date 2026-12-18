#pragma once
#include "Game/Physics/BasinTransport.hpp"
#include "Game/Physics/Depth.hpp"
#include "Game/Physics/TidalGate.hpp"
#include <limits>

namespace orra::physics::drainage {
// The lower pit and narrower connection have independent areas.
// All elevations are absolute metres in one hydraulic frame. Reserve
// above the rim, if any, is physical connected storage under head.
// The street sheet is a distinct inventory and never counted here.
struct Geometry {
	double bottomM{}, shoulderM{}, rimM{}, limitM{};
	double planM2{}, perimeterM{}, neckM2{};
	// A flat vessel, a ramp ending in a horizontal table or a pit
	// interrupted by a low pier. Above the shoulder a short rising
	// soffit may precede the pressure slot. Plan is the clear area
	// between the invert features and the start of the soffit.
	double rampM{}, tableM2{}, pierM2{}, pierRiseM{}, roofRiseM{}, roofM2{};
	bool simple() const { return !rampM && !pierRiseM && !roofRiseM; }
	bool valid() const {
		return std::isfinite( bottomM + shoulderM + rimM + limitM + planM2 + perimeterM + neckM2 + rampM +
							  tableM2 + pierM2 + pierRiseM + roofRiseM + roofM2 ) &&
			   bottomM < shoulderM && shoulderM + roofRiseM <= rimM && rimM <= limitM && planM2 > 0. &&
			   perimeterM > 0. && neckM2 > 0. && neckM2 <= planM2 && rampM >= 0. &&
			   rampM <= shoulderM - bottomM && tableM2 >= 0. && tableM2 < planM2 && ( !tableM2 || rampM ) &&
			   pierM2 >= 0. && pierM2 < planM2 && pierRiseM >= 0. && pierRiseM <= shoulderM - bottomM &&
			   ( ( !pierRiseM && !pierM2 ) || ( pierRiseM && pierM2 && !rampM ) ) && roofRiseM >= 0. &&
			   roofM2 >= 0. && roofM2 <= planM2 &&
			   ( ( !roofRiseM && !roofM2 ) || ( roofRiseM && roofM2 >= neckM2 ) );
	}
	double body( double h ) const {
		if ( h < rampM )
			return .5 * ( planM2 - tableM2 ) * h * ( h / rampM );
		return planM2 * ( h - rampM ) + .5 * ( planM2 - tableM2 ) * rampM - pierM2 * std::min( h, pierRiseM );
	}
	double roof( double depth ) const {
		if ( depth <= roofRiseM && roofRiseM > 0. )
			return roofM2 * depth * ( 1. - .5 * depth / roofRiseM );
		return .5 * roofM2 * roofRiseM + neckM2 * ( depth - roofRiseM );
	}
	double volume( double z ) const {
		if ( z <= bottomM )
			return 0.;
		if ( z <= shoulderM )
			return body( z - bottomM );
		return body( shoulderM - bottomM ) + roof( std::min( z, limitM ) - shoulderM );
	}
	double level( double m3 ) const {
		const double first = body( shoulderM - bottomM );
		if ( !( m3 > 0. ) )
			return bottomM;
		if ( m3 <= first ) {
			const double tri = .5 * ( planM2 - tableM2 ) * rampM;
			if ( m3 < tri )
				return bottomM + std::sqrt( 2. * ( m3 / ( planM2 - tableM2 ) ) * rampM );
			if ( m3 < ( planM2 - pierM2 ) * pierRiseM )
				return bottomM + m3 / ( planM2 - pierM2 );
			return bottomM + rampM + ( m3 - tri + pierM2 * pierRiseM ) / planM2;
		}
		const double full = .5 * roofM2 * roofRiseM;
		const double extra = m3 - first;
		if ( extra < full )
			return shoulderM +
				   ( 2. * extra / roofM2 ) / ( 1. + std::sqrt( std::max( 0., 1. - extra / full ) ) );
		return shoulderM + roofRiseM + ( extra - full ) / neckM2;
	}
	double area( double z ) const {
		if ( z >= shoulderM + roofRiseM )
			return neckM2;
		if ( z > shoulderM )
			return std::max( neckM2, roofM2 * ( 1. - ( z - shoulderM ) / roofRiseM ) );
		if ( rampM > 0. && z < bottomM + rampM )
			return ( planM2 - tableM2 ) * std::max( 0., z - bottomM ) / rampM;
		return z < bottomM + pierRiseM ? planM2 - pierM2 : planM2;
	}
	double capacity() const { return volume( limitM ); }
};
struct Window {
	double invertM{}, widthM{}, heightM{}, discharge{};
	bool valid() const {
		return std::isfinite( invertM + widthM + heightM + discharge ) && widthM >= 0. && heightM >= 0. &&
			   discharge >= 0. && discharge <= 1.;
	}
	// Integrate Cd * width * sqrt(2 g Δh) over the wetted height.
	// Both sides contribute pressure below tailwater. The remaining
	// band discharges into air. Nonzero only on the higher side.
	double out( double upperM, double lowerM, double gravity, double opening, double buriedM ) const {
		const double base = std::max( invertM, buriedM );
		const double top = std::min( invertM + opening * heightM, upperM );
		if ( upperM <= lowerM || top <= base || !opening )
			return 0.;
		const double split = std::clamp( lowerM, base, top );
		const double h0 = std::max( 0., upperM - split ), h1 = std::max( 0., upperM - top );
		// Conjugate form retains the head of shallow wet bands.
		const double air = water::tide::section( top - split, h0, h1 );
		return discharge * widthM * std::sqrt( 2. * gravity ) *
			   ( ( split - base ) * std::sqrt( upperM - lowerM ) + air );
	}
	// Drain a prismatic band without stepping over a rim or tailwater.
	// With h above the higher of tailwater and invert, the free lip
	// gives Q/K = submerged*sqrt(h) + 2/3*h^(3/2) below the crown.
	// Above the crown integrate in u = sqrt(h) + sqrt(h-freeHeight).
	// dh / (Q/K) is smooth at the submerged transition in u.
	double descend( double upperM, double lowerM, double gravity, double opening, double buriedM, double boundM,
					double areaM2, double& remainingS ) const {
		const double bottom = std::max( invertM, buriedM );
		const double crown = invertM + opening * heightM;
		const double cut = std::clamp( lowerM, bottom, std::max( crown, bottom ) );
		const double ref = std::max( lowerM, bottom ), limit = std::max( ref, boundM );
		const double rate = discharge * widthM * std::sqrt( 2. * gravity ) / areaM2;
		if ( !( crown > bottom && upperM > limit && rate > 0. && remainingS > 0. ) )
			return upperM;
		const double sub = cut - bottom, length = crown - cut;
		double hi = upperM - ref;
		const double lo = limit - ref;
		if ( length > 0. && hi > length ) {
			const auto coord = [&]( double h ) {
				return std::sqrt( h ) + std::sqrt( std::max( 0., h - length ) );
			};
			const double stop = std::max( lo, length ), u1 = coord( hi ), u0 = coord( stop );
			const auto integrand = [&]( double u ) {
				const double q = length / ( u * u );
				return ( 1. - q * q ) / ( sub * ( 1. + q ) + length * ( 1. + q * q / 3. ) );
			};
			const auto elapsed = [&]( double local ) {
				// Split octaves to handle an opening far smaller than the head.
				double s = 0.;
				while ( local < u1 ) {
					const double right = std::min( 2. * local, u1 );
					const double m = ( local + right ) * .5, d = ( right - local ) * .5;
					constexpr double x[] = { .1834346424956498, .525532409916329, .7966664774136267,
											 .9602898564975363 };
					constexpr double w[] = { .362683783378362, .3137066458778873, .2223810344533745,
											 .1012285362903763 };
					for ( unsigned j = 0; j < 4; ++j )
						s += w[j] * d * ( integrand( m - d * x[j] ) + integrand( m + d * x[j] ) );
					local = right;
				}
				return s;
			};
			const double span = elapsed( u0 ), request = rate * remainingS;
			if ( request < span ) {
				double l = u0, r = u1;
				double u = std::clamp( u1 - request / integrand( u1 ), l, r );
				for ( unsigned j = 0; j < 40; ++j ) {
					const double e = elapsed( u ) - request;
					if ( std::abs( e ) < 1.e-14 * std::max( 1., request ) )
						break;
					if ( e > 0. )
						l = u;
					else
						r = u;
					const double next = u + e / std::max( 1.e-30, integrand( u ) );
					if ( next == u )
						break;
					u = ( next > l && next < r ) ? next : .5 * ( l + r );
				}
				const double h = .5 * ( u + length / u );
				remainingS = 0.;
				return std::clamp( ref + h * h, limit, upperM );
			}
			hi = stop;
			remainingS = std::max( 0., remainingS - span / rate );
			if ( hi <= lo )
				return limit;
		}
		const double a = std::sqrt( lo ), b = std::sqrt( hi );
		const double demand = remainingS * rate;
		double next = 0., time = 0.;
		if ( !length ) {
			time = 2. * ( b - a ) / sub;
			next = std::max( 0., b - .5 * demand * sub );
		} else if ( !sub ) {
			time = a > 0. ? 3. * ( b - a ) / ( a * b ) : std::numeric_limits<double>::infinity();
			next = b / ( 1. + demand * b / 3. );
		} else {
			const double factor = std::sqrt( 1.5 * sub );
			const double angle = std::atan( b / factor );
			time = 3. / factor * std::atan2( factor * ( b - a ), factor * factor + a * b );
			if ( demand < time )
				next = factor * std::tan( angle - demand * factor / 3. );
		}
		if ( demand >= time ) {
			remainingS = std::max( 0., remainingS - time / rate );
			return limit;
		}
		remainingS = 0.;
		return std::clamp( ref + next * next, limit, upperM );
	}
};
struct Soil {
	// Intrinsic permeability in m². A closed masonry bottom and
	// an open or perforated side are separate boundary conditions.
	double permeabilityM2{}, pathM{}, floorFraction{}, wallFraction{};
	bool valid() const {
		return std::isfinite( permeabilityM2 + pathM + floorFraction + wallFraction ) && permeabilityM2 >= 0. &&
			   pathM >= 0. && ( !permeabilityM2 || pathM > 0. ) && basin::unit( floorFraction ) &&
			   basin::unit( wallFraction );
	}
	// Hydraulic gradient integrated over the submerged section.
	// Wall above the exterior level sees zero exterior gauge head.
	double out( const Geometry& c, double upperM, double outsideM, double bedM, double density,
				double dynamicViscosity, double gravity ) const {
		if ( !permeabilityM2 || upperM <= outsideM || upperM <= bedM )
			return 0.;
		const double stop = std::min( upperM, c.shoulderM );
		const double middle = std::clamp( outsideM, bedM, std::max( bedM, stop ) );
		const double floorHead = upperM - std::max( bedM, outsideM );
		const double below = ( middle - bedM ) * ( upperM - outsideM );
		const double above = std::max( 0., stop - middle ) * ( upperM - .5 * ( stop + middle ) );
		const double section =
			c.planM2 * floorFraction * floorHead + c.perimeterM * wallFraction * ( below + above );
		return ( permeabilityM2 * density * gravity ) / ( dynamicViscosity * pathM ) * section;
	}
};
struct Section {
	Geometry shape{};
	Window outlet{};
	Soil soil{};
	double pressurePa{ liquids::atmospherePa };
	const liquids::Profile* profile{};
};
struct BoundaryHead {
	double pipeM{}, groundM{}, opening{}, gravity{ 9.80665 };
};
struct Transfer {
	basin::Cohort parcel{};
	double volumeM3{};
	explicit operator bool() const { return volumeM3 > 0.; }
};
struct Delivery {
	Transfer conduit{}, percolation{};
};
struct Debris {
	double kg{}, m3{};
};
// One owner per vessel. It receives mass only from an admitted port,
// an authored initial volume or an actual external transfer. Proposals
// and air demand are evaluated by the enclosing event scheduler.
class Storage {
	Section setup_{};
	basin::Column fluid_{};
	Debris bed_{};
	double lastS_{};
	static constexpr double iceKgM3 = 916.7;
	// Vented pit, top crust supported by the masonry. Occupied space includes
	// the crust. The liquid head beneath it does not carry its weight.
	double mobileLevelVolume() const { return fluid_.mobileM3 + bed_.m3; }
	double heldM3() const { return mobileLevelVolume() + fluid_.fixed.quantity.massKg / iceKgM3; }
	double floorM() const { return setup_.shape.level( bed_.m3 ); }
	double above( double sill ) const {
		return std::clamp( mobileLevelVolume() - setup_.shape.volume( sill ), 0., fluid_.mobileM3 );
	}
	Transfer remove( double m3 ) {
		if ( !m3 )
			return {};
		if ( !( m3 > 0. && m3 <= fluid_.mobileM3 ) )
			throw std::domain_error( "Drain extraction" );
		const double f = m3 / fluid_.mobileM3;
		auto cargo = fluid_.mobile.portion( f );
		fluid_.commit( { {}, 0., f } );
		return { cargo, m3 };
	}

public:
	Storage( const Section& design, double m3, double k, double seconds )
		: setup_( design ), lastS_( seconds ) {
		if ( !( design.profile && design.shape.valid() && design.outlet.valid() && design.soil.valid() &&
				( design.shape.simple() || ( !design.outlet.widthM && !design.soil.permeabilityM2 ) ) &&
				m3 >= 0. && m3 <= design.shape.capacity() ) )
			throw std::invalid_argument( "Drain storage" );
		fluid_ = basin::Column::filled( *design.profile, k, design.pressurePa, m3, seconds );
	}
	const Section& section() const { return setup_; }
	const basin::Column& liquid() const { return fluid_; }
	Debris sediment() const { return bed_; }
	double headM() const { return setup_.shape.level( mobileLevelVolume() ); }
	double occupiedLevelM() const { return setup_.shape.level( heldM3() ); }
	double availableM3() const { return std::max( 0., setup_.shape.capacity() - heldM3() ); }
	double reserveAbove( double z ) const { return above( z ); }
	double after( double changeM3 ) const { return setup_.shape.level( mobileLevelVolume() + changeM3 ); }
	Transfer draw( double m3, double sillM ) {
		if ( !( m3 >= 0. && m3 <= above( sillM ) ) )
			throw std::domain_error( "Water below physical opening" );
		return remove( m3 );
	}
	Stage stage() const {
		const double give = above( setup_.shape.rimM );
		return { headM(), availableM3(), give,
				 give > 0. ? fluid_.mobile.quantity.portion( give / fluid_.mobileM3 ) : liquids::Charge{} };
	}
	// A delayed source can already have age. Do not reset it to now.
	bool receive( const Transfer& in ) {
		if ( !( in.volumeM3 > 0. && in.volumeM3 <= availableM3() && in.parcel.quantity.massKg > 0. &&
				std::isfinite( in.parcel.birthKgS ) && in.parcel.birthKgS >= 0. && in.parcel.originalKg >= 0. &&
				in.parcel.originalKg <= in.parcel.quantity.massKg ) )
			return false;
		liquids::enthalpy::validate( *setup_.profile, setup_.pressurePa, in.parcel.quantity, 0. );
		(void)liquids::enthalpy::solutionAt( *setup_.profile, in.parcel.quantity.saltKg,
											 in.parcel.quantity.massKg );
		fluid_.mobile += in.parcel;
		fluid_.mobileM3 += in.volumeM3;
		return true;
	}
	Transfer backUp( double m3 ) {
		if ( !( m3 >= 0. && m3 <= stage().offerM3 ) )
			throw std::domain_error( "Unfunded drain reversal" );
		return remove( m3 );
	}
	// Execute both decisions against the same opening state. A positive
	// street receipt cannot pay for a simultaneous reverse receipt.
	Transfer cross( const Transfer& down, double upM3 ) {
		const auto s = stage();
		if ( !( down.volumeM3 >= 0. && down.volumeM3 <= s.acceptM3 && upM3 >= 0. && upM3 <= s.offerM3 ) )
			throw std::domain_error( "Inconsistent drain plan" );
		auto next = *this;
		auto out = next.backUp( upM3 );
		if ( down.volumeM3 && !next.receive( down ) )
			throw std::domain_error( "Lost water receipt" );
		*this = next;
		return out;
	}
	bool deposit( const Solid& load ) {
		if ( !( load.id && load.volumeM3 > 0. && load.dryKg > 0. && load.diameterM > 0. &&
				std::isfinite( load.volumeM3 + load.dryKg + load.diameterM ) &&
				load.volumeM3 <= availableM3() &&
				bed_.m3 + load.volumeM3 <= setup_.shape.volume( setup_.shape.shoulderM ) ) )
			return false;
		bed_.kg += load.dryKg;
		bed_.m3 += load.volumeM3;
		return true;
	}
	basin::Change condition( double seconds, gas::Demand demand = {} ) {
		if ( !( seconds >= lastS_ && std::isfinite( seconds ) ) )
			throw std::domain_error( "Drain clock" );
		auto next = fluid_;
		auto change = next.equilibrate( *setup_.profile, setup_.pressurePa, demand );
		fluid_ = next;
		lastS_ = seconds;
		// A solid cap consumes headroom without becoming a liquid offer.
		// Mobile surcharge alone is offered at the hydraulic barrier.
		return change;
	}
	// Upper boundaries supply real transfers through cross/receive.
	// A specified external head alone cannot create inflow. Only the
	// mobile liquid over the usable opening can reach the pipe.
	Delivery discharge( double dt, const BoundaryHead& head ) {
		if ( !( dt >= 0. && basin::unit( head.opening ) && head.gravity >= 0. &&
				std::isfinite( dt + head.pipeM + head.groundM + head.opening + head.gravity ) ) )
			throw std::invalid_argument( "Drain boundary" );
		if ( !dt || !fluid_.mobileM3 || !head.gravity )
			return {};
		const auto& c = setup_.shape;
		const auto& w = setup_.outlet;
		const double here = headM();
		double q1 = w.out( here, head.pipeM, head.gravity, head.opening, floorM() );
		double q2 = 0.;
		if ( setup_.soil.permeabilityM2 ) {
			const auto state = liquids::atPhase( *setup_.profile, setup_.pressurePa, fluid_.state() );
			q2 = setup_.soil.out( c, here, head.groundM, floorM(), state.densityKgM3, state.viscosityPaS,
								  head.gravity );
		}
		if ( !q1 && !q2 )
			return {};
		// The two histories compete for the same donor. Limit each
		// to its accessible band, then limit total to the deeper exit.
		const double a = above( std::max( w.invertM, head.pipeM ) ), b = above( head.groundM );
		double u = std::min( dt * q1, a ), v = std::min( dt * q2, b );
		if ( q1 > 0. && !q2 ) {
			double left = dt, h = here;
			auto piece = [&]( double bound, double area ) {
				h = w.descend( h, head.pipeM, head.gravity, head.opening, floorM(), bound, area, left );
			};
			if ( h > c.shoulderM )
				piece( c.shoulderM, c.neckM2 );
			if ( left > 0. && h <= c.shoulderM )
				piece( floorM(), c.planM2 );
			// Account in mobile volume. Permit an already surcharged
			// interface above nominal storage, with the same neck area.
			const double remain = c.volume( h ) + std::max( 0., h - c.limitM ) * c.neckM2;
			u = std::clamp( mobileLevelVolume() - remain, 0., a );
		}
		// Uniform shaft with a saturated base only. Integrate the head
		// loss exactly over arbitrarily long idle gaps, even when the
		// level is just above the water table.
		if ( q2 > 0. && !q1 && here <= c.shoulderM && !setup_.soil.wallFraction && b > 0. )
			v = -b * std::expm1( -dt * q2 / b );
		double available = std::max( q1 ? a : 0., q2 ? b : 0. );
		if ( u + v > available ) {
			const double ratio = u / ( u + v );
			u = ratio * available;
			v = available - u;
		}
		const auto e = remove( std::min( available, u + v ) );
		if ( !e )
			return {};
		const double f = u / ( u + v );
		return { { e.parcel.portion( f ), f * e.volumeM3 },
				 { e.parcel.portion( 1. - f ), ( 1. - f ) * e.volumeM3 } };
	}
};
} // namespace orra::physics::drainage
