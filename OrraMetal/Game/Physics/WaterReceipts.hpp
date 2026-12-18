#pragma once
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Mains.hpp"
#include "Game/Physics/Constituents.hpp"
#include <map>
namespace orra::physics::water {
// Cumulative transfers, not spendable inventories. Volume is booked in
// the receiving cell before its impulse and extensive content are read.
struct Tally {
	double m3{}, workJ{}, limitNs{}, paidNs{};
	basin::Cohort received{};
	void add( const basin::Cohort& water, double volumeM3 ) {
		received += water;
		m3 += volumeM3;
	}
};
// Commit every incoming, emitted and withdrawn quantity at the
// physical cell chosen by the hydraulic solve, before a second
// parcel may read the receiver.
class Receipts : public Constituents {
	struct FlightBalance {
		double heatJ{}, rejectedJ{}, vaporKg{}, vaporJ{}, vaporOriginalKg{}, vaporBirthKgS{};
		double landedKg{}, escapedKg{};
	};
	FlightBalance drops{};

	Tally low{}, high{}, shed{}, intercepted{}, displaced{};

public:
	const auto& airborne() const { return drops; }
	void gas( const ThermalReceipt& r ) {
		if ( !( r.fraction >= r.begin && r.vaporKg >= 0. && r.vaporOriginalKg >= 0. &&
				r.vaporOriginalKg <= r.vaporKg &&
				std::isfinite( r.vaporBirthKgS + r.heatJ + r.vaporJ + r.rejectedJ ) ) )
			throw std::domain_error( "Invalid spray exchange" );
		drops.heatJ += r.heatJ;
		drops.rejectedJ += r.rejectedJ;
		drops.vaporKg += r.vaporKg;
		drops.vaporJ += r.vaporJ;
		if ( r.vaporBirthKgS >= 0. )
			drops.vaporBirthKgS += r.vaporBirthKgS;
		drops.vaporOriginalKg += r.vaporOriginalKg;
	}
	Disposition admit( const SettlementArrival& a ) {
		if ( a.landing == Landing::Exit ) {
			drops.escapedKg += a.cargo.kg;
			return Disposition::Transfer;
		}
		if ( a.landing != Landing::Liquid || a.site < 0 || !a.receiver )
			return Disposition::Denied;
		if ( !a.source.material && !a.destination.material )
			return Disposition::Return;
		const auto cargo = a.incoming();
		const auto* destination = ::engine::physics::thermo::catalog::find( a.destination.material );
		if ( !cargo || !destination || !bound() || !( cargo.densityKgM3 > 0. ) ||
			 !basin::compatible( *cargo.profile, *destination ) || a.receiver != a.destination.source ||
			 !( a.cargo.kg > 0. ) || cargo.charge.massKg != a.cargo.kg || !( a.birthKgS >= 0. ) ||
			 !( a.originalKg >= 0. && a.originalKg <= a.cargo.kg ) )
			return Disposition::Denied;
		const auto m3 = a.cargo.kg / cargo.densityKgM3;
		this->paid( a.receiver, a.site, { cargo.charge, a.birthKgS, a.originalKg }, m3, false );
		drops.landedKg += a.cargo.kg;
		return Disposition::Return;
	}
	const Tally& lower() const { return low; }
	const Tally& upper() const { return high; }
	const Tally& inlets() const { return shed; }
	const Tally& atSolids() const { return intercepted; }
	const Tally& overflow() const { return displaced; }
	void landed( uint64_t, const liquids::Charge& cargo, double volumeM3 ) {
		intercepted.add( { cargo, 0., 0. }, volumeM3 );
	}
	void accept( FluidWorld& world, const drainage::Mains::Release& paid ) {
		auto& t = paid.deep ? low : high;
		const auto& q = paid.supplied;
		if ( !( q && paid.origin && paid.mouth && paid.workJ >= 0. && paid.impulseLimitNs >= 0. ) )
			throw std::domain_error( "Invalid storm grant" );
		this->paid( paid.mouth.reach, paid.mouth.site, q.parcel, q.volumeM3, true );
		t.add( q.parcel, q.volumeM3 );
		t.limitNs += paid.impulseLimitNs;
		t.workJ += paid.workJ;
		t.paidNs += world.issue( paid.mouth, paid.into, paid.impulseLimitNs, paid.workJ );
	}
	bool runoff( FluidWorld& world, uint64_t id, V3 point, float radius, V3 impulse,
				 const liquids::Charge& cargo, double volumeM3, double now ) {
		if ( !( id && volumeM3 > 0. && cargo.massKg > 0. ) )
			return false;
		const auto s = world.sectionAt( id, point );
		if ( s.first < 0 || !s.liquid.valid )
			return false;
		const auto* medium = ::engine::physics::thermo::catalog::find( s.box.condition.material );
		if ( !medium || !basin::compatible( *medium, liquids::fresh ) )
			return false;
		const auto stream = basin::Cohort::stamped( cargo, now );
		double settled = 0.;
		auto collect = [&]( const FluidWorld::Exchange& e ) {
			if ( e.source != FluidWorld::Supply::Arrival || e.signedM3 < 0. )
				throw std::logic_error( "Unexpected roof receipt" );
			if ( e.signedM3 > 0. )
				this->paid( e.reach, e.site, stream.portion( std::min( 1., e.signedM3 / volumeM3 ) ),
							e.signedM3, true );
			settled += e.signedM3;
		};
		// The sweep selected this specific volume. Do not search a
		// second time by height when pools overlap in projection.
		const bool admitted = world.withExchanges(
			collect, [&] { return world.roofImpact( id, point, impulse, radius, volumeM3 ); } );
		if ( !admitted )
			return false;
		if ( settled > volumeM3 * ( 1. + 1.e-5 ) )
			throw std::logic_error( "Duplicate roof delivery" );
		const double part = std::min( 1., settled / volumeM3 );
		shed.add( stream.portion( part ), part * volumeM3 );
		displaced.add( stream.portion( 1. - part ), ( 1. - part ) * volumeM3 );
		return true;
	}
};
} // namespace orra::physics::water
