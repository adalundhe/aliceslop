#pragma once
#include "Game/Physics/Storage.hpp"
#include "Game/Physics/TideLeaf.hpp"

namespace orra::physics::drainage {
// All strips draw on one finite, non-prismatic forebay. Never feed
// the same storage independently to every cell next to the mouth.
struct Distribution {
	struct Arm {
		water::Flap port{};
		water::tide::Aperture aperture{};
		double initialM3s{}, offerM3{}, acceptedM3{};
	};
	std::array<Arm, Tail::limit> arms{};
	double totalM3{}, massKg{}, energyJ{}, impulseNs{};
	template <class Check> static double bound( double hi, const Check& good ) {
		if ( !( hi > 0. ) )
			return 0.;
		if ( good( hi ) )
			return hi;
		double lo = 0.;
		for ( int i = 0; i < 43; ++i ) {
			const double q = lo + .5 * ( hi - lo );
			if ( q == lo || q == hi )
				break;
			if ( good( q ) )
				lo = q;
			else
				hi = q;
		}
		return lo;
	}
	template <class Admit>
	void discharge( const Storage& source, const water::Head& a, const Tail& tail, const water::Flap& gate,
					double dt, double gravity, Admit& to ) {
		if ( !( gate.opening > 0. && a.capacityM3 > 0. && dt > 0. && gravity > 0. ) )
			return;
		double free = 0.;
		for ( size_t i = 0; i < tail.count; ++i ) {
			auto& job = arms[i];
			const auto& downstream = tail.sites[i];
			job.port = gate;
			job.port.widthM *= downstream.fraction;
			job.aperture = water::tide::aperture( job.port, a, downstream.level, gravity );
			job.initialM3s = job.aperture.rate( a.levelM, downstream.level.levelM );
			free += std::min( downstream.level.capacityM3, dt * job.initialM3s );
		}
		if ( free <= 0. )
			return;
		// Given a trial debit from the forebay, solve each rise of the
		// tail implicitly. More total debit can never increase the sum.
		const auto plan = [&]( double all ) {
			double stage = source.after( -all ), sum = 0.;
			for ( size_t i = 0; i < tail.count; ++i ) {
				auto& job = arms[i];
				const auto& b = tail.sites[i].level;
				double high = std::min( b.capacityM3, dt * job.aperture.rate( stage, b.levelM ) );
				auto fits = [&]( double q ) {
					return q <= dt * job.aperture.rate( stage, b.levelM + q / b.areaM2 );
				};
				job.offerM3 = bound( high, fits );
				sum += job.offerM3;
			}
			return sum;
		};
		double all = bound( std::min( a.capacityM3, free ), [&]( double q ) { return q <= plan( q ); } );
		if ( !( all > 0. ) || a.levelM == source.after( -all ) )
			return;
		const double collective = plan( all );
		if ( !( collective > 0. ) )
			return;
		const double factor = std::min( 1., all / collective );
		// A downstream receiver may still reject an unrepresentable
		// change or accept only a fraction. No fallback destination.
		for ( size_t i = 0; i < tail.count; ++i ) {
			auto& job = arms[i];
			const double v = std::min( job.offerM3 * factor, all - totalM3 );
			if ( !( v > 0. ) )
				continue;
			const auto& l = source.liquid();
			const Transfer offer{ l.mobile.portion( v / l.mobileM3 ), v };
			double got = 0.;
			if constexpr ( requires { to( i, offer, job.initialM3s ); } )
				got = to( i, offer, job.initialM3s );
			else
				got = to( offer, job.initialM3s );
			if ( !( got >= 0. && got <= v ) )
				throw std::domain_error( "Unfunded release" );
			job.acceptedM3 = got;
			totalM3 += got;
		}
		if ( !totalM3 )
			return;
		const double drop = a.levelM - source.after( -totalM3 );
		// Only accepted work may drive wakes. Each partial receipt
		// sees the same true elevation of the common upstream store.
		for ( size_t i = 0; i < tail.count; ++i ) {
			const auto& job = arms[i];
			const double got = job.acceptedM3;
			if ( !( got > 0. ) )
				continue;
			auto up = a;
			if ( drop > 0. )
				up.areaM2 = got / drop;
			auto down = tail.sites[i].level;
			const water::Relief quote{ water::GateState::Discharging,
									   got,
									   job.initialM3s,
									   source.after( -totalM3 ),
									   down.levelM + got / down.areaM2,
									   0.,
									   0.,
									   0.,
									   gate.id };
			const auto paid = water::paid( job.port, up, down, quote, got, gravity );
			if ( !paid )
				throw std::logic_error( "Missing discharge receipt" );
			massKg += paid.movedKg;
			energyJ += paid.pressureWorkJ;
			impulseNs += paid.maximumImpulseNs;
			if constexpr ( requires { to.paid( i, paid ); } )
				to.paid( i, paid );
		}
	}
};
} // namespace orra::physics::drainage
