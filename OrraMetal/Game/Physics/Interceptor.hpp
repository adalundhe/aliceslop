#pragma once
#include "Game/Physics/Sumps.hpp"
#include "Game/Physics/Distribution.hpp"
#include <deque>
#include <limits>
#include <utility>

namespace orra::physics::drainage {
// All stations here are absolute signed levels in metres.
// The height of a full chamber is separate from pressure head.
// Its small top compliance represents a hydraulic grade line in a
// surcharged closed service. It never moves an exposed pavement.
struct Spillway {
	uint32_t port{};
	Section pit{}, approach{}, collector{}, trough{};
	Window link{}, entry{};
	Sluice seat{};
	double lip{}, toe{}, bed{}, bore{}, sill{}, crestWidth{};
	bool valid() const {
		return port && seat.valid() && pit.shape.valid() && approach.shape.valid() && entry.valid() &&
			   collector.shape.valid() && trough.shape.valid() && link.valid() && bed < toe &&
			   toe < collector.shape.bottomM && collector.shape.bottomM < lip && bore > 0. && lip < sill &&
			   sill < collector.shape.shoulderM && seat.sillM < sill && sill < seat.crownM &&
			   seat.sillM == trough.shape.bottomM && link.invertM > pit.shape.bottomM &&
			   link.invertM >= entry.invertM && entry.invertM == approach.shape.bottomM &&
			   entry.invertM > collector.shape.bottomM && approach.profile == pit.profile && crestWidth > 0. &&
			   pit.profile && pit.profile == collector.profile && collector.profile == trough.profile &&
			   std::isfinite( sill + lip + toe + bed + bore + crestWidth );
	}
};
struct Stocks {
	Transfer fromRoad{}, fromLateral{}, toRoad{}, toLow{}, toHigh{};
	double vaporKg{}, vaporJ{}, heatInJ{}, rejectedJ{}, outfallWorkJ{}, outfallMaxImpulseNs{};
};
struct Emergency {
	// Remaining free opening of the service branch, not a source term.
	double shaft = 1., gratePipe = 1., relief = 1.;
};
// Positive speed and distance point down. Absolute levels point up.
// The bed ETA is retained as an upper bound during free fall. The actual
// contact is solved from the receiving surface at successive barriers.
struct Approach {
	double contactS{}, contactZM{}, speedMps{};
	bool stopped{};
};
struct DropBudget {
	double arrivingJ{}, liftJ{}, workJ{}, arrestJ{};
	DropBudget& operator+=( const DropBudget& q ) {
		arrivingJ += q.arrivingJ;
		liftJ += q.liftJ;
		workJ += q.workJ;
		arrestJ += q.arrestJ;
		return *this;
	}
};
struct Lifted {
	double arriveS{};
	Transfer paid{};
	double speedMps{};
	double epochS{}, fromM{}, fromMps{}, gravity{};
	bool stopped{};
	double stopZM{};
	double distance( double seconds ) const {
		double t = seconds - epochS;
		return fromM + t * ( fromMps + .5 * gravity * t );
	}
	double speed( double seconds ) const { return fromMps + gravity * ( seconds - epochS ); }
	void reframe( double seconds, double fallM, double next ) {
		if ( stopped || next == gravity )
			return;
		fromM = distance( seconds );
		fromMps = speed( seconds );
		epochS = seconds;
		gravity = next;
		const double remain = std::max( 0., fallM - fromM );
		speedMps = std::sqrt( fromMps * fromMps + 2. * gravity * remain );
		arriveS = speedMps > 0. ? seconds + 2. * remain / ( fromMps + speedMps )
								: std::numeric_limits<double>::infinity();
	}
	// Exactly one advancing crossing when the initial gap is positive.
	// The endpoint derivative may reverse with receding water.
	bool strike( double beginS, double endS, double level0, double level1, double immediate, double lipM,
				 double bedM, Approach& hit ) const {
		if ( stopped ) {
			hit = { arriveS, stopZM, 0., true };
			return true;
		}
		beginS = std::clamp( beginS, epochS, endS );
		const double dt = endS - beginS;
		const double startZ = lipM - distance( beginS ), endZ = lipM - distance( endS );
		const double gap = startZ - level0;
		if ( level0 == bedM && level1 == bedM && immediate == bedM ) {
			if ( arriveS > endS )
				return false;
			// An unobserved crossing at the edge of an unloaded
			// interval can only be witnessed on re-entry. The limiting
			// dry flight speed is still determined by the real bed.
			hit = { std::max( beginS, arriveS ), bedM, speedMps, false };
			return true;
		}
		if ( gap <= 0. ) {
			hit = { beginS, std::max( startZ, bedM ), std::min( speed( beginS ), speedMps ), false };
			return true;
		}
		if ( endZ <= level1 && dt > 0. ) {
			const double b = speed( beginS ) + ( level1 - level0 ) / dt;
			const double d = std::sqrt( b * b + 2. * gravity * gap );
			const double root = b > 0. ? 2. * gap / ( d + b ) : ( gravity > 0. ? ( d - b ) / gravity : dt );
			const double t = std::clamp( root, 0., dt );
			const double z = std::lerp( level0, level1, t / dt );
			hit = { std::min( endS, beginS + t ), z, speed( beginS ) + gravity * t, false };
			return true;
		}
		// Earlier receipts at this barrier may themselves have raised the
		// surface. They cannot move a later contact into the past.
		if ( endZ > immediate && endS < arriveS )
			return false;
		hit = { endS, std::max( endZ, bedM ), std::min( speed( endS ), speedMps ), false };
		return true;
	}
	void park( const Approach& hit ) {
		arriveS = hit.contactS;
		stopZM = hit.contactZM;
		speedMps = 0.;
		stopped = true;
	}
};
// A falling parcel has already left its upstream control volume.
// Only a supported receipt leaves the finite shaft inventory. A stopped
// remainder carries its original charge and no kinetic entitlement.
struct Shaft {
	std::deque<Lifted> parcels;
	double airborneM3{}, airborneKg{};
	DropBudget energy{};
	double sampledS{}, sampledZM{}, lastGravity{};
	bool observed{};
	// The total shaft charge includes both the moving train and
	// its stopped front. The front can contain many joined arrivals.
	// A shaft with only that front has exactly zero mass in flight.
	bool standingOnly() const { return parcels.size() == 1 && parcels.front().stopped; }
	double movingKg() const {
		if ( parcels.empty() )
			return 0.;
		if ( !parcels.front().stopped )
			return airborneKg;
		if ( parcels.size() == 1 )
			return 0.;
		return std::max( 0., airborneKg - parcels.front().paid.parcel.quantity.massKg );
	}
	double hold( double bore, double length ) const {
		const double spare = bore * bore * length - airborneM3;
		return airborneM3 + spare > airborneM3 ? spare : 0.;
	}
	template <class Deliver> static water::Head surface( Deliver& receiver, double bedM ) {
		if constexpr ( requires { receiver.surface(); } ) {
			const auto h = receiver.surface();
			if ( !h.valid() || h.levelM < bedM - 1.e-6 )
				throw std::domain_error( "Invalid drop receiver" );
			return h;
		} else
			return { bedM, 1., 0. };
	}
	void dispatch( Transfer debit, double seconds, double fallM, double gravity ) {
		if ( !debit )
			return;
		const double flight = std::sqrt( 2. * fallM / gravity );
		lastGravity = gravity;
		parcels.push_back( { seconds + flight, debit, gravity * flight, seconds, 0., 0., gravity } );
		airborneM3 += debit.volumeM3;
		airborneKg += debit.parcel.quantity.massKg;
	}
	template <class Deliver>
	void launch( Transfer debit, double seconds, const Spillway& layout, double gravity, Deliver& receiver ) {
		if ( !debit )
			return;
		if ( debit.volumeM3 > hold( layout.bore, layout.lip - layout.toe ) )
			throw std::domain_error( "Shaft capacity exceeded" );
		if ( parcels.empty() ) {
			sampledS = seconds;
			sampledZM = surface( receiver, layout.bed ).levelM;
			observed = true;
		}
		dispatch( debit, seconds, layout.lip - layout.bed, gravity );
	}
	void pause( double delay ) {
		for ( auto& p : parcels )
			if ( !p.stopped ) {
				p.arriveS += delay;
				p.epochS += delay;
			}
		// The other chart had no observable head during the pause.
		observed = false;
	}
	template <class Deliver>
	void land( double seconds, Deliver& receiver, Transfer& sent, const Spillway& layout, double gravity ) {
		if ( parcels.empty() )
			return;
		const auto clip = [&]( double z ) { return std::clamp( z, layout.bed, layout.lip ); };
		auto head = surface( receiver, layout.bed );
		const double beginS = observed ? sampledS : seconds;
		const double level1 = clip( head.levelM ), level0 = observed ? clip( sampledZM ) : level1;
		const auto arrived = [&]( const Lifted& p, Approach& hit ) {
			return p.strike( beginS, seconds, level0, level1, clip( head.levelM ), layout.lip, layout.bed,
							 hit );
		};
		// A backed-up bore is its own wet receiving surface. Only the
		// stopped stock contributes to its height. Counting all inventory
		// here would turn the falling parcels into their own landing pad.
		constexpr bool resolved = requires { receiver.surface(); };
		const auto heldSurface = [&]( double volume ) {
			return resolved ? clip( layout.toe + volume / ( layout.bore * layout.bore ) ) : layout.bed;
		};
		const auto retain = [&]( double when ) {
			while ( parcels.size() > 1 ) {
				const auto& stopped = parcels.front();
				const auto& flying = parcels[1];
				const auto level = heldSurface( stopped.paid.volumeM3 );
				Approach next;
				if ( !flying.strike( when, seconds, std::max( level, level0 ), std::max( level, level1 ),
									 std::max( level, clip( head.levelM ) ), layout.lip, layout.bed, next ) )
					break;
				const double m = flying.paid.parcel.quantity.massKg;
				const double k = .5 * next.speedMps * next.speedMps;
				const double mean = heldSurface( stopped.paid.volumeM3 + .5 * flying.paid.volumeM3 );
				const double cost = std::min( k, flying.gravity * std::max( 0., mean - next.contactZM ) );
				energy += DropBudget{ m * k, m * cost, 0., m * ( k - cost ) };
				when = next.contactS;
				const auto prior = stopped;
				parcels.pop_front();
				auto& joined = parcels.front();
				Totals::count( joined.paid, prior.paid );
				joined.park( { prior.arriveS, prior.stopZM, 0., true } );
			}
		};
		// A paid reopening at this barrier cannot undo an interception
		// during the preceding interval by a previously stopped column.
		if ( resolved && parcels.front().stopped )
			retain( beginS );
		while ( !parcels.empty() ) {
			auto& p = parcels.front();
			// The initial denial was already published on arrest. Until
			// there is capacity the same held charge cannot cross again.
			// Keep observing the actual tail, including after rebinding.
			// Anonymous receivers have no capacity signal and must be asked.
			if ( resolved && p.stopped && head.capacityM3 == 0. )
				break;
			Approach hit;
			if ( !arrived( p, hit ) )
				break;
			const double offered = p.paid.volumeM3;
			const double result = receiver( std::as_const( p.paid ), hit.speedMps );
			if ( !( result >= 0. && result <= offered ) )
				throw std::domain_error( "Unbacked shaft receipt" );
			const double specific = .5 * hit.speedMps * hit.speedMps;
			const auto amount = p.paid.parcel.portion( result / offered );
			const double heldKg = std::max( 0., p.paid.parcel.quantity.massKg - amount.quantity.massKg );
			const double incoming = specific * p.paid.parcel.quantity.massKg;
			double rise = 0.;
			if constexpr ( requires { receiver.surface(); } ) {
				// The prismatic receiver gains potential m g (H+dH/2).
				// Only lift above the actual point of impact is additional.
				rise = std::max( 0., ( head.levelM - hit.contactZM ) + .5 * result / head.areaM2 );
			}
			const double paid = amount.quantity.massKg * specific;
			const double lift = amount.quantity.massKg * std::min( specific, p.gravity * rise );
			const double heldMean = heldSurface( .5 * ( offered - result ) );
			const double retained = std::min( specific, p.gravity * std::max( 0., heldMean - hit.contactZM ) );
			DropBudget receipt{ incoming, lift + retained * heldKg, std::max( 0., paid - lift ),
								( specific - retained ) * heldKg };
			energy += receipt;
			if ( result > 0. ) {
				const Transfer accepted{ amount, result };
				Totals::count( sent, accepted );
				airborneM3 -= result;
				airborneKg -= amount.quantity.massKg;
				if constexpr ( requires { receiver.paid( accepted, hit, receipt ); } )
					receiver.paid( accepted, hit, receipt );
				head = surface( receiver, layout.bed );
			}
			if ( result < offered ) {
				if ( result > 0. ) {
					p.paid.volumeM3 -= result;
					p.paid.parcel = p.paid.parcel.portion( p.paid.volumeM3 / offered );
				}
				// Keep a single backed-up store. An arrival into that
				// store loses its kinetic energy once, even on a full stop.
				p.park( hit );
				retain( std::max( beginS, hit.contactS ) );
				break;
			}
			parcels.pop_front();
		}
		sampledS = seconds;
		sampledZM = head.levelM;
		observed = true;
		if ( parcels.empty() )
			airborneM3 = airborneKg = 0.;
		else if ( lastGravity != gravity ) {
			for ( auto& p : parcels )
				p.reframe( seconds, layout.lip - layout.bed, gravity );
			lastGravity = gravity;
		}
	}
};

inline double overflow( double high, double low, double width, double gravity ) {
	if ( !( high > 0. && high > low && width > 0. && gravity > 0. ) )
		return 0.;
	const double depth = std::max( low, 2. / 3. * high );
	return width * depth * std::sqrt( 2. * gravity * ( high - depth ) );
}

// Use the column's actual representation. A tiny parcel can leave
// a nearly empty store even when the same volume could not debit a
// full one. A quoted debit must change both charge and volume before
// any local recipient or falling parcel acquires it.
inline bool canTransfer( const Storage& source, double m3, const Storage* sink = nullptr ) {
	const auto& a = source.liquid();
	if ( !( m3 > 0. && m3 <= a.mobileM3 ) )
		return false;
	const double fraction = m3 / a.mobileM3;
	const double remaining = 1. - fraction;
	const double kg = a.mobile.quantity.massKg;
	if ( !( remaining * a.mobileM3 < a.mobileM3 && remaining * kg < kg ) )
		return false;
	if ( !sink )
		return true;
	const auto& b = sink->liquid();
	const auto stored = b.mobile.quantity.massKg;
	return b.mobileM3 + m3 > b.mobileM3 && stored + fraction * kg > stored;
}

// Head reversal is solved with the same frozen inventories. Bound
// the accepted volume by the actual crossing of both grade lines,
// then evaluate the section at the new rather than the old head.
template <class Rate>
inline double linkVolume( const Storage& from, const Storage& to, double base, double dt, const Rate& rate ) {
	const auto flow = [&]( double q ) { return rate( from.after( -q ), to.after( q ) ); };
	double upper = std::min( { from.reserveAbove( base ), to.availableM3(), dt * flow( 0. ) } );
	if ( !canTransfer( from, upper, &to ) )
		return 0.;
	double lower = 0.;
	if ( upper <= dt * flow( upper ) )
		return upper;
	for ( int j = 0; j < 42; ++j ) {
		const double middle = .5 * ( lower + upper );
		if ( middle <= dt * flow( middle ) )
			lower = middle;
		else
			upper = middle;
	}
	if ( from.after( -lower ) == from.headM() && to.after( lower ) == to.headM() &&
		 std::nextafter( from.headM(), -INFINITY ) <= std::nextafter( to.headM(), INFINITY ) )
		return 0.;
	return canTransfer( from, lower, &to ) ? lower : 0.;
}

class Interceptor {
	Spillway layout;
	Storage pit, inlet, main, side;
	Shaft fall;
	Leaf gate;
	double clockS{}, rate{}, lastTail{};
	Stocks total;
	static void move( Storage& a, Storage& b, double volume, double z ) {
		if ( volume > 0. && !b.receive( a.draw( volume, z ) ) )
			throw std::logic_error( "Lost an internal receipt" );
	}
	static water::Head upstream( const Storage& s, double sill ) {
		const double at = s.headM();
		const auto& q = s.section();
		return { at, std::max( 1.e-12, q.shape.area( at ) ), s.reserveAbove( sill ),
				 s.liquid().mobileM3 > 0. ? s.liquid().density()
										  : liquids::evaluate( *q.profile, 293.15, q.pressurePa ).densityKgM3,
				 q.pressurePa };
	}

public:
	explicit Interceptor( Spillway path, double seconds = 0. )
		: layout( path ), pit( path.pit, 0., 293.15, seconds ), inlet( path.approach, 0., 293.15, seconds ),
		  main( path.collector, 0., 293.15, seconds ), side( path.trough, 0., 293.15, seconds ),
		  clockS( seconds ) {
		if ( !path.valid() )
			throw std::invalid_argument( "Invalid drainage stations" );
	}
	const Stocks& totals() const { return total; }
	const Storage& street() const { return pit; }
	const Storage& approach() const { return inlet; }
	const Storage& collector() const { return main; }
	const Storage& relief() const { return side; }
	const Shaft& underway() const { return fall; }
	const Leaf& leaf() const { return gate; }
	double seconds() const { return clockS; }
	double heldKg() const {
		return pit.liquid().massKg() + inlet.liquid().massKg() + main.liquid().massKg() +
			   side.liquid().massKg() + fall.airborneKg;
	}
	// Inactive time ages stored stock, but cannot pay an off-page
	// receipt or integrate an unavailable downstream free surface.
	void resume( double now ) {
		if ( !std::isfinite( now ) || now < clockS )
			throw std::domain_error( "Invalid station resume" );
		if ( now > clockS ) {
			fall.pause( now - clockS );
			rate = 0.;
			clockS = now;
		}
	}
	void observe( const Tail& tail ) {
		if ( !tail.valid() )
			throw std::domain_error( "Invalid tide sample" );
		lastTail = tail.mean();
	}
	GatePose pose() const {
		return { true,
				 -float( gate.radians ),
				 -float( gate.speed ),
				 float( 100. * main.headM() ),
				 float( lastTail * 100. ),
				 float( rate ) };
	}
	bool add( const Transfer& fromStreet ) {
		if ( !pit.receive( fromStreet ) )
			return false;
		Totals::count( total.fromRoad, fromStreet );
		return true;
	}
	Transfer returnToStreet( double m3 ) {
		auto q = pit.backUp( m3 );
		Totals::count( total.toRoad, q );
		return q;
	}
	bool deposit( const Solid& s ) { return pit.deposit( s ); }
	void heat( double seconds, gas::Demand top, gas::Demand vault, gas::Demand forebay,
			   gas::Demand throat = {} ) {
		const auto apply = [&]( Storage& where, const gas::Demand& d ) {
			auto q = where.condition( seconds, d );
			total.vaporKg += q.vaporKg;
			total.vaporJ += q.vaporJ;
			total.rejectedJ += q.rejectedJ;
			total.heatInJ += d.heatJ;
		};
		apply( pit, top );
		apply( inlet, throat );
		apply( main, vault );
		apply( side, forebay );
	}
	// Accept a genuinely supplied lateral from a connected house drain.
	// Sources in the road, in the main and in the river stay independent.
	bool lateral( const Transfer& grant ) {
		if ( !main.receive( grant ) )
			return false;
		Totals::count( total.fromLateral, grant );
		return true;
	}

private:
	// The bound also applies to the largest subinterval the station
	// may execute. A fresh grant or a changed gravity can wake it.
	static constexpr double stationIntervalS = 1. / 60.;
	double dropVolume( double opening, double gravity, double dt ) const {
		if ( !( opening > 0. && gravity > 0. ) )
			return 0.;
		const double head = main.headM() - layout.lip;
		if ( !( head > 0. ) )
			return 0.;
		const double available = fall.hold( layout.bore, layout.lip - layout.toe );
		if ( !( available > 0. ) )
			return 0.;
		const double clear = layout.bore * std::sqrt( opening );
		const double weir = overflow( head, 0., 4. * clear, gravity );
		const double bore = layout.seat.plate->data.dropCd * clear * clear * std::sqrt( 2. * gravity * head );
		const double take =
			std::min( { available, main.reserveAbove( layout.lip ), dt * std::min( bore, weir ) } );
		return canTransfer( main, take ) ? take : 0.;
	}

	template <class Blocked>
	bool restingWhen( const Tail& tail, double g, const Emergency& open, Blocked&& blocked ) const {
		const bool pending = !fall.parcels.empty();
		if ( !gate.settled() || ( pending && !fall.standingOnly() ) )
			return false;
		if ( dropVolume( open.shaft, g, stationIntervalS ) > 0. )
			return false;
		// An upper bound is sufficient to exclude a transfer at rest.
		// The iterative solve will still decide the realised volume.
		const auto possible = [&]( const Storage& a, const Storage& b, double z, const auto& rate ) {
			const double u = a.headM(), v = b.headM();
			if ( !( g > 0. && u > v ) )
				return false;
			const double bound = std::min( a.reserveAbove( z ), b.availableM3() );
			return bound > 0. && canTransfer( a, std::min( bound, stationIntervalS * rate( u, v ) ), &b );
		};
		const auto exchange = [&]( const Storage& a, const Storage& b, double z, const auto& flow ) {
			return possible( a, b, z, flow ) || possible( b, a, z, flow );
		};
		if ( open.gratePipe ) {
			const double bed = layout.pit.shape.level( pit.sediment().m3 );
			const auto& w = layout.link;
			if ( exchange( pit, inlet, std::max( w.invertM, bed ),
						   [&]( double a, double b ) { return w.out( a, b, g, open.gratePipe, bed ); } ) )
				return false;
		}
		const auto& w = layout.entry;
		if ( exchange( inlet, main, w.invertM,
					   [&]( double a, double b ) { return w.out( a, b, g, 1., w.invertM ); } ) )
			return false;
		if ( exchange( main, side, layout.sill, [&]( double a, double b ) {
				 return overflow( a - layout.sill, b - layout.sill, layout.crestWidth, g );
			 } ) )
			return false;
		if ( open.relief &&
			 !( gate.load( layout.seat, upstream( side, layout.seat.sillM ), tail, g ).driving() <= 0. ) )
			return false;
		// A lower surface read is needed only for a stationary parcel
		// with no other active path. Use the current observed capacity.
		return !pending || blocked();
	}

public:
	bool atRest( const Tail& tail, double g, const Emergency& open ) const {
		return restingWhen( tail, g, open, [] { return false; } );
	}
	template <class Deep> bool atRest( const Tail& tail, double g, const Emergency& open, Deep& outlet ) const {
		return restingWhen( tail, g, open, [&] {
			if constexpr ( requires { outlet.surface(); } )
				return Shaft::surface( outlet, layout.bed ).capacityM3 == 0.;
			else
				return false;
		} );
	}
	template <class Tide, class Deep, class Release>
	void advance( double now, double gravity, const Emergency& service, const Tide& river, Deep&& low,
				  Release&& high ) {
		if ( !( std::isfinite( now ) && std::isfinite( gravity ) && gravity >= 0. && now >= clockS &&
				basin::unit( service.shaft ) && basin::unit( service.relief ) &&
				basin::unit( service.gratePipe ) ) )
			throw std::domain_error( "Invalid drainage interval" );
		if ( now == clockS )
			return;
		const double elapsed = now - clockS;
		double quayside = 0.;
		const auto& s = layout.seat;
		const auto& p = s.plate->data;
		while ( clockS < now ) {
			const Tail tail = river();
			if ( !tail.valid() )
				throw std::domain_error( "Missing receiving pound" );
			lastTail = tail.mean();
			if ( atRest( tail, gravity, service, low ) ) {
				clockS = now;
				break;
			}
			const double h = std::min( stationIntervalS, now - clockS );
			if ( !( clockS + h > clockS ) )
				throw std::domain_error( "Drain clock lost resolution" );
			// All reverse and forward grants see their actual donors.
			// Service outflows first. A road arrival can advance at
			// most one link during this local solve.
			fall.land( clockS, low, total.toLow, layout, gravity );
			const auto a = upstream( side, s.sillM );
			const double prev = gate.opening( s );
			gate.advance( s, a, tail, gravity, h );
			const double pass = .5 * ( prev + gate.opening( s ) ) * service.relief;
			if ( pass > 0. && a.capacityM3 > 0. ) {
				const water::Flap hatch{ layout.port, s.sillM, s.crownM, s.widthM, p.contraction, pass };
				Distribution paid;
				paid.discharge( side, a, tail, hatch, h, gravity, high );
				if ( paid.totalM3 > 0. ) {
					Totals::count( total.toHigh, side.draw( paid.totalM3, s.sillM ) );
					total.outfallWorkJ += paid.energyJ;
					total.outfallMaxImpulseNs += paid.impulseNs;
					quayside += paid.totalM3;
				}
			}
			if ( const double take = dropVolume( service.shaft, gravity, h ); take > 0. )
				fall.launch( main.draw( take, layout.lip ), clockS, layout, gravity, low );
			if ( gravity > 0. ) {
				const double z = layout.sill;
				const auto spill = [&]( double source, double tail ) {
					return overflow( source - z, tail - z, layout.crestWidth, gravity );
				};
				const bool out = main.headM() > side.headM();
				auto& donor = out ? main : side;
				auto& receiver = out ? side : main;
				const double volume = linkVolume( donor, receiver, z, h, spill );
				move( donor, receiver, volume, z );
			}
			if ( gravity > 0. ) {
				const auto& w = layout.entry;
				const bool forward = inlet.headM() > main.headM();
				auto& donor = forward ? inlet : main;
				auto& receiver = forward ? main : inlet;
				const double volume = linkVolume( donor, receiver, w.invertM, h, [&]( double from, double to ) {
					return w.out( from, to, gravity, 1., w.invertM );
				} );
				move( donor, receiver, volume, w.invertM );
			}
			if ( gravity > 0. && service.gratePipe ) {
				const auto& w = layout.link;
				const bool forward = pit.headM() > inlet.headM();
				auto& donor = forward ? pit : inlet;
				auto& receiver = forward ? inlet : pit;
				const double occupied = layout.pit.shape.level( pit.sediment().m3 );
				const double base = std::max( w.invertM, occupied );
				const double volume = linkVolume( donor, receiver, base, h, [&]( double from, double to ) {
					return w.out( from, to, gravity, service.gratePipe, occupied );
				} );
				move( donor, receiver, volume, base );
			}
			clockS = std::min( now, clockS + h );
		}
		rate = quayside / elapsed;
	}
};
} // namespace orra::physics::drainage
