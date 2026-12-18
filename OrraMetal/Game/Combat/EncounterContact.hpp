#pragma once
#include "Game/Combat/SourceReceipt.hpp"
#include "Game/Enemies/VowDrive.hpp"

namespace orra::impact {
inline Shape palmShape( applause::Stroke call ) {
	using enum applause::Stroke;
	switch ( call ) {
		case Slap:
			return { Object::Palm, Action::Strike, 18.6f, { 25.f, 18.f } };
		case Swipe:
			return { Object::Palm, Action::Sweep, 15.2f, { 28.f, 10.6f } };
		case Punch:
			return { Object::Knuckle, Action::Strike, 27.4f, { 15.5f, 11.2f } };
		case Press:
			return { Object::Palm, Action::Pin, 34.f, { 48.f, 34.f } };
	}
	throw std::logic_error( "Unknown call" );
}

// Bind one immutable candidate to the same address and material as the
// other contact producers. The caller may react only after publication.
inline auto palmContact( Exchange& exchange, const Receiver& recipient, bool second, V3 origin ) {
	return [&exchange, &recipient, second, origin]( int n, const applause::Touch& tap,
													bool offered ) -> applause::PalmReceipt {
		using enum applause::ContactResult;
		if ( !exchange.ready() )
			return {};
		const auto& v = tap.source;
		const Trace source{ origin + tap.before, origin + tap.now, origin + tap.earlier, tap.continuous };
		const auto at = exchange.palm( { tap.time, tap.index.station, tap.index.point, source,
										 recipient.gloves.surface ? 0.f : applause::ContactSkin::cushion },
									   n );
		const Location skin{ v.p.xyz, v.n.xyz, tap.material.valid() ? tap.sourceSite : applause::part( v ) };
		const auto shape = palmShape( applause::stroke( n, second ) );
		const auto before = exchange.returns().size();
		if ( !exchange.commit( recipient, shape, at, skin, applause::anatomy( skin.part ), offered, &tap.toBind,
							   tap.material.valid() ? &tap.material : nullptr ) )
			return {};
		const auto& receipt = exchange.intercept();
		const bool turned = receipt.channel == at.channel && receipt.confirmed( at.emitter );
		if ( exchange.returns().size() > before ) {
			const auto& event = exchange.returns().begin()[before];
			const auto& h = event.hit;
			if ( h.recipient != at.emitter || h.site.part != skin.part || event.turned() != turned )
				throw std::logic_error( "Unrelated palm transfer" );
			return { turned ? Returned : Hit,
					 { h.serial,
					   h.contact.fraction,
					   skin.part,
					   false,
					   event.response.transfer.impulseNs,
					   h.contact.pointCm - origin,
					   {},
					   skin.bindCm } };
		}
		// Nell consumes this side on her own next local sample. Read the
		// same pure solution here, without publishing another event or
		// changing the work allocation, marks or damage on either side.
		const auto& h = exchange.delivered().lastContact();
		if ( turned || h.source != at.emitter )
			throw std::logic_error( "Missing connected palm transfer" );
		const auto transfer = evaluate( h, anatomy::tissue( h.site.part ) ).transfer;
		const bool mutual = h.site.part == anatomy::Carried && recipient.action.active();
		return { Hit,
				 { h.serial,
				   h.contact.fraction,
				   skin.part,
				   mutual,
				   -transfer.impulseNs,
				   h.contact.pointCm - origin,
				   {},
				   skin.bindCm } };
	};
}

inline void receiveVow( Exchange& exchange, const Receiver& recipient, const Actor& actor ) {
	const auto pose = vow::joints( actor.load, actor.phase );
	exchange.direct(
		recipient, actor.instance,
		[&]( auto& scan ) {
			for ( unsigned i = 0; i < std::size( vow::probes ); ++i )
				scan.probe( i, actor.pos + vow::turn( vow::contact( pose, i ) ), vow::probes[i].radiusCm );
		},
		[&]( unsigned i ) {
			const Location site{ vow::probes[i].local, vow::Z, vow::Needle };
			const auto inverse = inverseChart(
				site.bindCm, [&]( V3 p ) { return vow::turn( vow::site( pose, vow::Needle, p ) ); } );
			return Exchange::Surface{ site, vow::anatomy( site.part ), inverse };
		} );
}

inline bool pierce( Exchange& exchange, const Receiver& recipient, vow::Drive& drive, Actor& actor ) {
	const auto& injury = exchange.injuries( actor.instance ).parts();
	actor.load = vow::wounded( actor.load, injury );
	const bool armed = drive.available() && !vow::inhibited( injury ) && vow::threat( actor.phase, actor.load );
	if ( !exchange.ready() )
		return false;
	const auto pose = vow::joints( actor.load, actor.phase );
	exchange.start();
	for ( unsigned i = 0; i < std::size( vow::probes ); ++i )
		exchange.sample( i, actor.pos + vow::turn( vow::contact( pose, i ) ), vow::probes[i].radiusCm, armed );
	const auto q = exchange.finish();
	if ( !q.arrived() || !armed )
		return false;
	const auto site = Location{ vow::probes[q.probe].local, vow::Z, vow::Needle };
	const auto toBind =
		inverseChart( site.bindCm, [&]( V3 p ) { return vow::turn( vow::site( pose, vow::Needle, p ) ); } );
	const auto result = commitSource( exchange, recipient, actor.instance, vow::shape, q, site,
									  vow::anatomy( site.part ), toBind );
	if ( !result )
		return false;
	if ( !drive.accept( q.time, result.turned() ) )
		throw std::logic_error( "Lost Handclasp during contact publication" );
	actor.phase = drive.stopPhase();
	return result.delivery != nullptr;
}
} // namespace orra::impact
