#pragma once
#include "Game/Physics/Support.hpp"
#include "Game/Physics/Surface.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Engine/Physics/Rigid/CollisionFilter.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <optional>

namespace orra::physics::traction {
// Support and touchdown both select the lowest stable key among city
// boundary tops at the actual floor. Do not mistake a wall, a loose
// fragment, an overhead deck or a nearby rendered face for support.
struct Paving {
	uint64_t receiver{};
	Material material{};
	rigid::Frame frame{};
};
template <class Visit>
inline void interval( const RigidIndex& index, V2 low, V2 high, float floorCm, Visit visit ) {
	const V3 up{ 0, 0, 1 };
	const V3 lo = simd_make_float3( low, floorCm - .01f );
	const V3 hi = simd_make_float3( high, floorCm + .01f );
	index.visit( { lo, hi }, [&]( const rigid::Target& t ) {
		if ( ( t.id >> 60 ) != 1 || !acceptsPair( CollisionFilter{ drivenGroup, ~0u }, t ) )
			return;
		const auto& f = t.motion.initial;
		if ( f.sphere || simd_any( f.axis( 2 ) != up ) ||
			 std::abs( ( floorCm - f.centre.z ) - f.half.z ) > .01f )
			return;
		visit( t );
	} );
}
inline void consider( Paving& found, const rigid::Target& t, V3 localCm ) {
	const auto& f = t.motion.initial;
	if ( ( found.receiver && t.id >= found.receiver ) ||
		 simd_any( simd_abs( f.local( localCm - f.centre ).xy ) > f.half.xy ) )
		return;
	found = { t.id, t.material, f };
}
inline Paving atFloor( const RigidIndex& index, V3 localCm ) {
	Paving found{};
	interval( index, localCm.xy, localCm.xy, localCm.z,
			  [&]( const rigid::Target& t ) { consider( found, t, localCm ); } );
	return found;
}

inline bool inContact( float gapCm ) {
	return gapCm < .48f && gapCm > -3.f;
}
struct Environment {
	float bootWet{}, wet{}, snow{};
};
struct Local {
	float wet{}, snow{};
};
inline Local conditions( Environment exposure, bool sheltered, std::optional<float> sheet ) {
	const float wet = sheet.value_or( sheltered ? 0.f : exposure.wet );
	return { wet, sheltered ? 0.f : exposure.snow };
}
// Tread and pavement describe opposite sides of one contact. Retained
// shoe wetness can outlast a wet receiver. Snow covers the interface
// once, using the same Footing law as other support modes.
inline float paired( const Law& law, float bootWet, Local e, float receiverRatio ) {
	if ( !( bootWet >= 0 && bootWet <= 1 && e.wet >= 0 && e.wet <= 1 && e.snow >= 0 && e.snow <= 1 &&
			receiverRatio >= 0 && receiverRatio <= 4 ) )
		throw std::invalid_argument( "Invalid surface contact" );
	const float wet = std::max( bootWet, e.wet ) * ( 1.f - e.snow );
	const auto shoe = graph::SupportGrip::evaluate( { 1, 1, law.wetRatio, 1, wet, 0 } );
	const auto frozen = graph::SupportGrip::evaluate( { 1, 1, 1, law.snowRatio, 0, e.snow } );
	return std::sqrt( shoe.stick * receiverRatio ) * frozen.stick;
}
struct Station {
	V3 pointCm{};
	float weight{};
};
// Quadrature over authored rocker stations. Uneven toe spacing must
// not allocate nine times as much normal load to the tip as the heel.
inline auto stations( const M4& pose, unsigned side ) {
	constexpr unsigned count = std::size( boot::tread );
	std::array<Station, count> out{};
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& s = boot::tread[i];
		const V4 p{ float( s.x ), side ? s.right : s.left, float( s.z ), 1 };
		const double x0 = boot::tread[i ? i - 1 : i].x;
		const double x1 = boot::tread[i + 1 < count ? i + 1 : i].x;
		out[i] = { simd_mul( pose, p ).xyz, float( .5 * ( x1 - x0 ) ) };
	}
	return out;
}

template <class Climate>
inline Contact footprint( const RigidIndex& scenery, const surface::Ledger& ledger, const Law& law,
						  std::span<const Station> points, float floorCm, float bootWet, Climate local ) {
	// The rocker is one compact contact hull. Traverse the existing
	// scene index once, then test each loaded station on the exact face.
	constexpr unsigned count = std::size( boot::tread );
	if ( points.size() > count )
		throw std::length_error( "Sole support station count" );
	std::array<Paving, count> contacts{};
	std::array<unsigned, count> loaded{};
	unsigned active = 0;
	V2 low{}, high{};
	for ( unsigned i = 0; i < points.size(); ++i ) {
		const auto& s = points[i];
		if ( !inContact( s.pointCm.z - floorCm ) || !( s.weight > 0 ) )
			continue;
		low = active ? simd_min( low, s.pointCm.xy ) : s.pointCm.xy;
		high = active ? simd_max( high, s.pointCm.xy ) : s.pointCm.xy;
		loaded[active++] = i;
	}
	if ( !active )
		return {};
	interval( scenery, low, high, floorCm, [&]( const rigid::Target& target ) {
		for ( unsigned i = 0; i < active; ++i )
			consider( contacts[i], target, points[loaded[i]].pointCm );
	} );
	double weighted = 0, total = 0;
	uint64_t receiver = 0;
	for ( unsigned i = 0; i < active; ++i ) {
		const auto& s = points[loaded[i]];
		const V3 p = simd_make_float3( s.pointCm.xy, floorCm );
		const auto& address = contacts[i];
		if ( !address.receiver || !surface::finish( address.material ) )
			continue;
		const auto env = local( address.receiver, p );
		const auto site = surface::site( address.receiver, address.material, address.frame, p, V3{ 0, 0, 1 } );
		if ( !site.receiver )
			continue;
		const auto sample = ledger.sample( site, env.wet, env.snow );
		weighted += double( s.weight ) * paired( law, bootWet, env, sample.gripRatio );
		total += s.weight;
		if ( !receiver || address.receiver < receiver )
			receiver = address.receiver;
	}
	return total > 0 ? Contact{ receiver, float( weighted / total ) } : Contact{};
}

template <class Film, class District, class Feet>
inline void receivePose( Registry& world, const Placement& at, const RigidIndex& scenery,
						 const surface::Ledger& ledger, const District& scene, const Film& film,
						 const Feet& feet, const std::array<M4, 2>& poses, float originZ,
						 Environment exposure ) {
	const auto* support = world.get<SupportMotion>( at.owner );
	if ( !support )
		return;
	if ( !support->sole || !support->sole->uuid || !valid( support->sole->data ) )
		throw std::logic_error( "Missing sole resource" );
	Stamp s{ at.owner, at.rootCm, at.yaw, {} };
	if ( exposure.wet || exposure.snow || exposure.bootWet || ledger.size() || film.hasPavingFilm() ) {
		const auto read = [&]( uint64_t receiver, V3 p ) {
			std::optional<float> water;
			if ( scene.street( receiver ) ) {
				const auto q = film.sample( p );
				if ( q.valid )
					water = q.wetness;
			}
			const bool covered = ( exposure.wet || exposure.snow ) && scene.shelter.blocked( p );
			return conditions( exposure, covered, water );
		};
		for ( unsigned i : { 0u, 1u } ) {
			const auto& foot = feet[i];
			if ( !foot.onGround )
				continue;
			const auto points = stations( poses[i], i );
			const float height = foot.pointCm.z - foot.gapCm - originZ;
			s.purchase.foot[i] =
				footprint( scenery, ledger, support->sole->data, points, height, exposure.bootWet, read );
		}
	}
	changeGround( world, at, { GroundObservation::Phase::Record, s } );
}
} // namespace orra::physics::traction
