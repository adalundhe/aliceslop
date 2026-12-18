#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/SourceReceipt.hpp"
#include "Game/Enemies/RookDrive.hpp"

namespace orra::rook {
static_assert( probeCount <= impact::ProbePath::capacity );
inline impact::Shape shape( Part site, unsigned probeId ) {
	using O = impact::Object;
	using enum impact::Action;
	// Effective coupled kg and the two full axes in cm. A curved claw
	// drags a much longer patch than the terminal point that precedes it.
	if ( site >= SecondL )
		return probeId % 2 == 0 ? impact::Shape{ O::Claw, Pierce, 1.74f, { .64f, .27f } }
								: impact::Shape{ O::Claw, Slice, 2.23f, { 2.64f, .84f } };
	if ( site == Bill || site == Jaw )
		return { O::Beak, Pierce, site == Bill ? 3.54f : 1.73f, { 1.32f, .48f } };
	if ( site == PrimaryL || site == PrimaryR )
		return { O::Wing, Sweep, .71f, { 9.13f, 1.52f } };
	if ( site == WristL || site == WristR )
		return { O::Wing, Sweep, 1.67f, { 8.61f, 2.66f } };
	if ( site == ShoulderL || site == ShoulderR )
		return { O::Wing, Sweep, 5.14f, { 17.8f, 5.31f } };
	throw std::logic_error( "Storm Rook has no contact on this part" );
}
inline bool reaching( Part site, float t ) {
	if ( site >= SecondL )
		return t >= .568f && t <= .68f;
	if ( site == Bill || site == Jaw )
		return t >= .479f && t <= .663f;
	return t >= .503f && t <= .747f;
}
inline V3 point( const Fingers& pose, const Witness& w, V3 originCm ) {
	return originCm + turn( site( pose, w.link, w.local ) );
}
inline void receive( impact::Exchange& exchange, const Receiver& recipient, const Actor& actor ) {
	const auto pose = joints( actor.load, actor.phase );
	exchange.direct(
		recipient, actor.instance,
		[&]( auto& scan ) {
			for ( unsigned i = 0; i < probeCount; ++i ) {
				const auto w = probe( i );
				scan.probe( i, point( pose, w, actor.pos ), w.radiusCm,
							rookRetainedCm( w.local, w.link, pose ) >= 0.f );
			}
		},
		[&]( unsigned i ) {
			const auto w = probe( i );
			const impact::Location siteHit{ w.local, w.normal, uint8_t( part( w.link, w.material ) ) };
			const auto inverse =
				impact::inverseChart( w.local, [&]( V3 p ) { return turn( site( pose, w.link, p ) ); } );
			return impact::Exchange::Surface{ siteHit, anatomy( part( w.link, w.material ) ), inverse };
		} );
}
// Resolve once after the active flight step. No pass or retiring bird
// can deliver another hit through the companion wing or the same claw.
inline bool rake( impact::Exchange& exchange, const Receiver& recipient, Drive& drive, uint32_t instance,
				  V3 originCm ) {
	const float t = drive.previous;
	if ( !drive.active || drive.landed || drive.missed || drive.frame.loss.w > .5f || t < .468f )
		return false;
	if ( !exchange.ready() ) {
		drive.sampled = false;
		return false;
	}
	const auto pose = joints( drive.frame, t + float( drive.second ) );
	const auto& wounds = exchange.injuries( instance );
	exchange.start();
	for ( unsigned k = 0; k < probeCount; ++k ) {
		const auto w = probe( k );
		const auto address = part( w.link, w.material );
		const bool armed = drive.sampled && reaching( address, t ) && canStrike( wounds, address ) &&
						   rookRetainedCm( w.local, w.link, pose ) >= 0.f;
		exchange.sample( k, point( pose, w, originCm ), w.radiusCm, armed );
	}
	const auto at = exchange.finish();
	drive.sampled = true;
	if ( !at.arrived() )
		return false;
	const auto w = probe( at.probe );
	const auto address = part( w.link, w.material );
	const auto feature = shape( address, at.probe );
	const auto surface = impact::Location{ w.local, w.normal, address };
	const auto toBind =
		impact::inverseChart( surface.bindCm, [&]( V3 p ) { return turn( site( pose, w.link, p ) ); } );
	const auto result =
		impact::commitSource( exchange, recipient, instance, feature, at, surface, anatomy( address ), toBind );
	if ( !result )
		return false;
	drive.react( address, result.reaction(), result.turned() );
	return result.delivery != nullptr;
}
} // namespace orra::rook
