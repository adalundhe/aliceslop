#pragma once
#include "Game/Physics/TravelTrace.hpp"
#include "Game/Physics/Environmental.hpp"
#include "Game/Physics/ContactExchange.hpp"
#include "Game/Physics/Matter.hpp"
namespace orra::physics::travel {
// Per-observer frame. Recipient and support generations must be read
// from their bindings while the same interval is still live. No damage
// or change in velocity is prescribed by these inspection functions.
struct Frame {
	uint64_t tick{}, producer{}, receiver{}, binding{}, surfaceGeneration{};
	V3 originCm{};
	explicit operator bool() const {
		return producer && receiver && binding && surfaceGeneration && exchange::finite( originCm );
	}
};
inline exchange::Observation posed( const Frame& frame, uint32_t pair, uint64_t site, uint64_t surface,
									Material m ) {
	exchange::Observation row{};
	row.tick = frame.tick;
	row.pair = pair;
	row.a.owner = frame.receiver;
	row.a.generation = frame.binding;
	row.a.feature = site;
	row.b.owner = surface;
	row.b.generation = frame.surfaceGeneration;
	if ( m != Material::None )
		row.b.material = matterResource( m ).uuid;
	return row;
}
template <class Observer> bool wall( const Frame& frame, uint32_t pair, const Stop& hit, Observer& observer ) {
	if ( !frame || !hit.face || !hit.surface || hit.face.material == Material::None ||
		 !( hit.zMinCm < hit.zMaxCm && hit.axisFraction >= 0. && hit.axisFraction < 1. && hit.normalNs > 0. &&
			hit.removedJ > 0. && hit.massKg > 0. && std::isfinite( hit.massKg ) ) )
		return false;
	auto row = posed( frame, pair, 0, hit.surface, hit.face.material );
	row.normal = hit.face.normal;
	// AxisPoint is the start of the witnessed interval, never an
	// anatomical anchor or even a centre of applied pressure.
	row.pointCm = hit.axisPointCm - frame.originCm;
	if ( simd_dot( row.normal, hit.relativeBeforeMps ) >= 0.f || !exchange::finite( hit.supportMps ) )
		return false;
	row.phase = hit.beganApart() ? exchange::Phase::First : exchange::Phase::Unknown;
	row.relativeBeforeMps = hit.relativeBeforeMps;
	row.relativeAfterMps = hit.relativeAfterMps;
	row.fraction = hit.axisFraction;
	row.impulse = exchange::Impulse{ hit.normalNs, {} };
	return exchange::publish(
		exchange::Batch{
			{ &row, 1 }, exchange::Settlement{ hit.removedJ, 0. }, exchange::Source::Travel, frame.producer },
		observer );
}
// Consume the immutable Arrivals::deliver callback. Uncharted hits
// remain uncharted. No new arrival is added or work allocated.
template <class Observer>
bool landing( const Frame& frame, uint32_t pair, const Arrival& a, Observer& observer ) {
	if ( !frame || !a.serial || a.cause != Arrival::Cause::Landing || !a.appliedToRecipient ||
		 frame.receiver != a.instance || !a.site || !a.source || !simd_all( a.normal == V3{ 0, 0, 1 } ) ||
		 !simd_all( a.impulseNs.xy == V2{} ) ||
		 !( a.relativeMps.z < 0 && a.impulseNs.z > 0 && a.dissipatedJ > 0. && a.slidingJ == 0. &&
			a.recipientJ >= 0 && a.recipientJ <= a.dissipatedJ ) )
		return false;
	auto row = posed( frame, pair, a.site, a.source, a.material );
	row.pointCm = a.worldCm - frame.originCm;
	row.normal = a.normal;
	row.fraction = a.fraction;
	row.phase = exchange::Phase::First;
	row.relativeBeforeMps = a.relativeMps;
	row.relativeAfterMps = simd_make_float3( a.relativeMps.xy, 0.f );
	row.impulse = exchange::Impulse{ a.impulseNs.z, {} };
	return exchange::publish(
		exchange::Batch{
			{ &row, 1 }, exchange::Settlement{ a.dissipatedJ, 0. }, exchange::Source::Support, frame.producer },
		observer );
}
} // namespace orra::physics::travel
