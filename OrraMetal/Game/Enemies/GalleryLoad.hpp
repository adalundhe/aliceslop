#pragma once
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/GalleryRig.hpp"
#include "Game/Enemies/GalleryArrest.hpp"
#include "Game/Enemies/GalleryBreak.hpp"
#include <bit>
#include <cstdint>
namespace orra {
// Four contacts, each with an independent rate of acceptance and
// fatigue. The arresting elbow gives way faster than the boot. Four
// secondary coordinates carry actual velocities across the turnover.
class GalleryLoad {
	fall::Arrest arrest;
	fall::Bracelet bracelet;
	V4 bearing{}, fatigue{}, displacement{}, velocity{};
	float oldX = 0, oldZ = 0, forward = 0, vertical = 0, tension = 0;
	bool sampled = false;
	static float saturate( float x ) { return std::clamp( x, 0.f, 1.f ); }

	GalleryLocks strands = galleryRest( galleryJoints( {}, 0.f ) );
	V3 travel[13][9]{};
	float settle = 0;
	void comb( float dt, float phase, bool atRest ) {
		using namespace fall;
		const Fingers pose = galleryJoints( load(), phase );
		bracelet.sample( pose.link[12], dt );
		bracelet.advance( strands, dt, arrest.air, arrest.water );
		const GalleryLocks start = strands;
		const V3 brow = moveLink( V3{ .3f, 0, 465.6f }, pose.link[6], false );
		const V3 neck = moveLink( V3{ 0, 0, 422 }, pose.link[5], false );
		const auto avoid = []( V3 p, V3 a, V3 b, float radius, V3 outward ) {
			const auto line = b - a;
			const float t =
				std::clamp( simd_dot( p - a, line ) / std::max( .01f, simd_length_squared( line ) ), 0.f, 1.f );
			const V3 c = a + t * line;
			const V3 d = p - c;
			return simd_length_squared( d ) < radius * radius ? c + fallUnit( d, outward ) * radius : p;
		};
		// At true rest let the last few fibres finish crossing the stone.
		// A finite blend back to the authored rest shape is part of release.
		settle = atRest ? std::min( 2.f, settle + dt ) : 0.f;
		const float returnToRest = ease( ( settle - .41f ) / 1.09f );
		GalleryLocks rest{};
		if ( returnToRest > 0.f )
			rest = galleryRest( pose );
		for ( int g = 0; g < 13; g++ ) {
			auto& row = strands.point[g];
			const auto& last = start.point[g];
			const V3 root = moveLink( fallRoot[g].xyz, pose.link[6], false );
			const V3 fan = trail( g );
			const V3 rad = direction( root - brow );
			const float length = fallRoot[g].w / 8.f;
			const float mass = ( length / 19.f ) * ( 1.f + .28f * arrest.water );
			const V3 rootRate = ( root - last[0].xyz ) / dt;
			row[0] = simd_make_float4( root, 0.f );
			const V3 lean = direction( V3{ 0, 0, -1 } + .53f * rad + .19f * fan );
			V3 parent = lean;
			for ( int k = 1; k <= 8; k++ ) {
				const float u = float( k ) / 8.f;
				const V3 base = row[k - 1].xyz;
				const V3 old = last[k].xyz;
				const float level = restHeight( k );
				const bool dragging = old.z < level + .084f;
				const float damp = ( dragging ? 9.8f + 1.7f * mass : 2.83f / mass + .65f ) +
								   .75f * arrest.water + 1.6f * arrest.injury.tangle;
				const float bend = ( k == 1 ? .41f : k == 2 ? .185f : .085f ) / mass;
				const V3 relative = travel[g][k] - rootRate;
				const V3 velocity = travel[g][k] / ( 1.f + damp * dt );
				const V3 wind = ( V3{ -.39f * forward, .13f * relative.x + .033f * forward, 0 } +
								  ( 63.f / mass ) * arrest.air ) *
								u;
				const V3 forecast =
					old + dt * velocity + dt * dt * ( V3{ 0, 0, -physics::gravityCmS2 } + wind );
				// Carry a fraction of upstream displacement into the prediction.
				// Rebasing only the constraint, then applying the entire projected
				// change as velocity, can amplify noise down eight wet segments.
				const V3 held = base + ( old - last[k - 1].xyz );
				V3 q = held + .26f * ( forecast - held );
				for ( int j = 0; j < 2; j++ ) {
					const auto goal = fallUnit( q - base, parent );
					const float bias = j ? 0.f : bend * ( dt * 16.8f );
					V3 dir = fallUnit( goal + ( parent - goal ) * bias, parent );
					q = touch( base, dir * length, level, length, fan );
					q = avoid( q, brow, brow, 16.47f, rad );
					q = avoid( q, brow, neck, 12.6f, rad );
					for ( int side = 0; side < 2; side++ )
						q = avoid( q, pose.pad[side].centre.xyz, pose.pad[side].side.xyz, 10.9f, rad );
				}
				if ( returnToRest > 0.f )
					q += ( rest.point[g][k].xyz - q ) * returnToRest;
				const V3 delta = q - base;
				parent = fallUnit( delta, parent );
				q = touch( base, parent * length, level, length, fan );
				// Store velocity in centimetres per second. Keep horizontal
				// residual movement on wet ends once vertical travel arrests.
				// Reinstate only the dissipative portion of each correction as
				// velocity. The chain retains tension without flinging its last tip.
				V3 v = ( forecast - old + .34f * ( q - forecast ) ) / dt;
				if ( q.z <= level + .001f ) {
					v.z = 0.f;
					v *= 1.f / ( 1.f + dt * ( 5.2f + mass ) );
				}
				const float speed = simd_length( v );
				if ( speed > 1160.f )
					v *= 1160.f / speed;
				travel[g][k] = v * ( 1.f - returnToRest );
				row[k] = simd_make_float4( q, 0.f );
			}
			fall::transport( strands, &start, pose, g );
		}
	}

public:
	BodyLoad advance( float dt, float phase, float effort, bool retreat, const impact::Injuries& injury,
					  const weather::Coating& coating ) {
		if ( !( dt >= 0.f && dt <= 60.f && phase >= 0.f && phase <= 1.f && effort >= 0.f && effort <= 1.f ) )
			throw std::invalid_argument( "Invalid Balcony interval" );
		if ( dt == 0 )
			return load();
		arrest.bind( injury, coating );
		constexpr float quantum = 1.f / 120.f;
		while ( dt > quantum ) {
			step( quantum, phase, effort, retreat );
			dt -= quantum;
		}
		step( dt, phase, effort, retreat );
		return load();
	}
	bool committed() const { return arrest.falling; }
	bool contacted() const { return arrest.spent; }
	bool struck() const { return arrest.landed; }
	bool available( unsigned site ) const { return !arrest.spent && arrest.injury.permits( site ); }
	BodyLoad load() const { return arrest.load( bearing, displacement ); }
	static BodyLoad parked( const impact::Injuries& injury ) {
		fall::Arrest rest{};
		rest.injury = fall::impairment( injury );
		return rest.load( {}, {} );
	}
	void receive( float phase, V3 impulseNs, V3 unspentCm, bool hit, bool split ) {
		arrest.receive( phase, impulseNs, unspentCm, hit );
		const auto local = fall::world( impulseNs );
		if ( split ) {
			arrest.injury.grip |= 1u << 20;
			bracelet.split( galleryJoints( load(), phase ).link[12], local, strands );
		}
		velocity.y += std::min( 110.f, .87f * simd_length( local ) );
		velocity.z += std::clamp( .023f * local.y - .014f * local.z, -2.16f, 2.16f );
		velocity.w += std::clamp( .91f * local.x, -119.f, 89.f );
	}
	void step( float dt, float phase, float effort, bool retreat ) {
		if ( !( dt >= 0.f && dt <= 1.f / 120.f && phase >= 0.f && phase <= 1.f && effort >= 0.f &&
				effort <= 1.f ) )
			throw std::invalid_argument( "Invalid Third Balcony support step" );
		if ( dt == 0 )
			return;
		const bool free = retreat || phase <= 0.f || phase >= 1.f;
		const auto k = fall::targets( phase );
		arrest.advance( k, phase, dt );
		const auto& hurt = arrest.injury;
		const auto follow = [dt]( float a, float b, float speed ) {
			return a + ( b - a ) * ( speed * dt / ( 1.f + speed * dt ) );
		};
		const float activity =
			free ? 0.f : fall::ease( phase / .075f ) * ( 1.f - fall::ease( ( phase - .90f ) / .079f ) );
		const float live = activity * ( .76f + .24f * effort );
		const float dx = sampled ? ( k.pelvis.x - oldX ) / dt : 0.f;
		const float dz = sampled ? ( k.pelvis.z - oldZ ) / dt : 0.f;
		const float prior = vertical;
		forward = follow( forward, std::clamp( dx, -1000.f, 1000.f ), 21.f );
		vertical = follow( vertical, std::clamp( dz, -480.f, 480.f ), 30.f );
		oldX = k.pelvis.x;
		oldZ = k.pelvis.z;
		sampled = true;
		const float check = saturate( ( vertical - prior ) / ( dt * 1800.f ) );
		const float drive = saturate( std::abs( forward ) / 740.f );
		const float pitch = k.pelvis.x + 51.f + 26.f * k.release + .052f * forward;
		const float roll = k.pelvis.y - 16.f + 18.f * k.reach;
		const V3 support[4] = { k.sole[0], k.sole[1], k.palm[0], k.palm[1] };
		V4 taking{};
		float total = 0;
		for ( int i = 0; i < 4; ++i ) {
			const float h = 1.f - fall::ease( k.clearance[i] / 4.6f );
			const float d = ( support[i].x - pitch ) / 126.f, y = ( support[i].y - roll ) / 79.f;
			taking[i] = h * ( 1.f - .92f * hurt.support[i] ) /
						( ( 1.f + d * d + .47f * y * y ) * ( 1.f + .22f * fatigue[i] ) );
			total += taking[i];
		}
		// No support in flight. The first actual palm arrest takes the
		// descending weight before the ankles can contribute again.
		const V4 stress =
			total > 0.f ? taking * ( live * ( .91f + .27f * drive + .41f * check ) / total ) : V4{};
		for ( int j = 0; j < 4; ++j ) {
			const float next = saturate( stress[j] * ( j < 2 ? 1.48f : 1.71f ) );
			const float speed = next > bearing[j] ? ( j == 2 ? 58.f : j < 2 ? 34.f : 42.f ) : 25.f;
			bearing[j] = follow( bearing[j], next, speed );
			fatigue[j] = follow( fatigue[j], saturate( bearing[j] * bearing[j] ), next > .24f ? 2.1f : 5.9f );
		}
		// Compression of the rear chain sets the height of the girdle.
		// The two elongated arms share one chest. An unequal load also
		// turns the shoulder line. The neck checks against a soft limit.
		const float toes = bearing.x + 1.21f * bearing.y;
		const float arms = 1.18f * bearing.z + bearing.w;
		const float buckle = 1.14f * toes + 2.4f * fatigue.y + live * check;
		const float fold = 2.7f * arms + 2.6f * fatigue.z + 1.79f * live * check +
						   2.4f * live * ( bearing.z * hurt.support.z + bearing.w * hurt.support.w );
		tension = follow( tension, live * ( .21f * arms + .37f * drive + .29f * k.catching ), 17.f );
		const float pendulum = live * ( .00048f * vertical - .00014f * forward - .09f * arms + .14f * check );
		const float hem = live *
						  ( -.035f * forward + .012f * vertical - 4.1f * k.catching + .78f * arrest.air.x -
							3.9f * arrest.water ) *
						  ( 1.f + .24f * hurt.train );
		const float inertia = 1.f + .55f * arrest.water;
		const V4 target{ buckle, fold, pendulum, hem };
		const V4 strength{ 647.f, 930.f, 393.f + 170.f * tension - 86.f * hurt.throat,
						   ( 209.f - 55.f * hurt.train ) / inertia };
		const V4 drag{ 37.f, 42.f, 19.4f + 4.f * tension, ( 17.9f + 3.2f * arrest.water ) / inertia };
		velocity += dt * ( strength * ( target - displacement ) - drag * velocity );
		displacement += dt * velocity;
		constexpr V4 low{ 0, 0, -.284f, -29.f }, high{ 6.2f, 8.9f, .263f, 27.f };
		for ( int i = 0; i < 4; ++i ) {
			if ( displacement[i] <= low[i] || displacement[i] >= high[i] ) {
				displacement[i] = std::clamp( displacement[i], low[i], high[i] );
				velocity[i] = 0;
			}
		}
		comb( dt, phase, free );
		if ( free ) {
			bool still = std::abs( forward ) < .01f && std::abs( vertical ) < .01f && tension < .0001f;
			for ( int i = 0; i < 4; ++i )
				still = still && std::abs( velocity[i] ) < .009f && std::abs( displacement[i] ) < .001f &&
						bearing[i] < .0001f && fatigue[i] < .001f;
			if ( still && settle >= 1.5f && ( phase == 0.f || phase == 1.f ) ) {
				const auto keep = arrest;
				*this = {};
				arrest = keep;
			}
		}
	}
	const GalleryLocks& locks() const { return strands; }
	V4 pressure() const { return bearing; }
	V4 strain() const { return displacement; }
	uint64_t digest() const {
		uint64_t h = arrest.digest() ^ std::rotl( bracelet.digest(), 37 ) ^ ( sampled ? 1 : 0 );
		const auto add = [&]( float x ) { h = ( h ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull; };
		for ( int j = 0; j < 4; ++j ) {
			add( bearing[j] );
			add( fatigue[j] );
			add( displacement[j] );
			add( velocity[j] );
		}
		add( oldX );
		add( oldZ );
		add( forward );
		add( vertical );
		add( tension );
		add( settle );
		for ( int g = 0; g < 13; g++ )
			for ( int k = 0; k < 9; k++ ) {
				auto p = strands.point[g][k];
				add( p.x );
				add( p.y );
				add( p.z );
				add( p.w );
				add( travel[g][k].x );
				add( travel[g][k].y );
				add( travel[g][k].z );
			}
		return h;
	}
};
} // namespace orra
