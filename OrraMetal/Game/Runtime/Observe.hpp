#pragma once
#include "Game/Combat/CombatAttachment.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/FerryLook.hpp"
#include <algorithm>

namespace orra {
// Take one immutable sample after the body has advanced. All points
// share the same world axes relative to the moving root.
inline Receiver receiver( const Rig& rig, uint32_t parryTarget = 0 ) {
	auto site = [&]( int bone, V3 bind ) {
		return applause::local( simd_mul( rig.bones[bone], simd_make_float4( bind, 1.f ) ).xyz, -rig.yaw );
	};
	auto mount = [&]( int bone, V3 p, V3 n ) {
		V3 origin = site( bone, p );
		auto axis = simd_mul( rig.bones[bone], simd_make_float4( n, 0.f ) ).xyz;
		const auto seam = rig.bones[bone].columns[2].xyz;
		return applause::Mount{ origin, applause::local( axis, -rig.yaw ), applause::local( seam, -rig.yaw ) };
	};
	Receiver result{ rig.crownWorldCm() - rig.position,
					 { site( 5, V3{ 8.015f, -26.673f, 88.668f } ), site( 8, V3{ 8.015f, 26.673f, 88.668f } ),
					   site( 5, V3{ 11.9f, -25.1f, 76.9f } ), site( 8, V3{ 11.15f, 24.6f, 80.4f } ),
					   mount( 4, V3{ 4.18f, -33.76f, 97.755f }, V3{ -.14647f, -.98921f, 0.f } ),
					   mount( 7, V3{ 3.2311f, 31.8763f, 96.955f }, V3{ 0, 1, 0 } ) },
					 parryTarget };
	// Keep the two gloves, wrists and sleeves independent. The actual
	// metacarpal and phalangeal pivots travel with the live corrective
	// solve. Each row has the same correspondence at both ends of a tick.
	using S = applause::Receipt;
	auto& body = result.gloves.body;
	result.gloves.posed = true;
	if ( const auto& skin = rig.surfaces() ) {
		result.gloves.surface = skin;
		result.gloves.pose = combat::ReceivingPose::capture(
			rig.bones, rig.hands, rig.face, rig.eyes, rig.listeningSample(), rig.yokeWeight, rig.neckline );
		result.gloves.pose.carried = rig.carried;
		result.gloves.facing = rig.yaw;
	}
	body.unavailable = rig.injuries().disabled();
	if ( !rig.gearReady() )
		body.unavailable |= 1u << anatomy::Carried;
	result.action = rig.combatSample();
	if ( parryTarget )
		body.presentedSides = combat::Authority::presented( result.action.move );
	result.carried = rig.carried;
	result.yaw = rig.yaw;
	for ( int k = 0; k < anatomy::joints; k++ )
		result.frame[k] = rig.bones[k];
	for ( int i = 0; i < 2; ++i ) {
		float s = i ? 1.f : -1.f;
		auto region = i ? S::Occupied : S::Free;
		auto w = i ? result.gloves.right : result.gloves.left;
		auto e = site( 3 + 3 * i, V3{ -3.88f, 21.915f * s, 107.7f } );
		auto shoulder = site( 3 + 3 * i, V3{ -1, 15.75f * s, 135.6f } );
		body.put( region, e, 4.8f, 4 + i * 3 );
		body.put( region, applause::lerp( e, w, .34f ), 4.5f, 4 + i * 3 );
		body.put( region, applause::lerp( e, w, .66f ), 4.2f, 4 + i * 3 );
		body.put( region, w, 3.72f, 4 + i * 3 );
		body.put( region, shoulder, 5.55f, 3 + i * 3 );
		body.put( region, applause::lerp( shoulder, e, .39f ), 5.2f, 3 + i * 3 );
		body.put( region, applause::lerp( shoulder, e, .73f ), 4.6f, 3 + i * 3 );
		for ( int j = 0; j < 5; ++j ) {
			auto last = w;
			for ( int k = 0; k < ( j ? 4 : 3 ); ++k ) {
				auto p = applause::local( rig.digitCm( i, j, k ), -rig.yaw );
				if ( !k )
					body.put( region, applause::lerp( last, p, .55f ), 2.55f, 5 + i * 3 );
				else if ( k == 1 )
					body.put( region, ( last + p ) * .5f, j ? 1.22f : 1.42f, 5 + i * 3 );
				body.put( region, p, ( j ? 1.17f : 1.38f ) + ( k ? -.092f * ( k - 1 ) : .62f ), 5 + i * 3 );
				last = p;
			}
		}
	}
	// A narrow rigid detail can pass right through a fingertip between
	// two rendered frames. Use the same attachment transform as the colour pass.
	auto edge = [&]( V3 a, V3 b, int spans, float r, float end ) {
		for ( int i = 0; i <= spans; ++i ) {
			float u = float( i ) / spans;
			const V3 q = applause::lerp( a, b, u );
			const auto attached = simd_mul( rig.carried, simd_make_float4( q, 1.f ) ).xyz;
			body.put( S::Edging, applause::local( attached, -rig.yaw ), r + u * ( end - r ), anatomy::Carried );
		}
	};
	edge( V3{ 1.74f, 23.77f, 81.6f }, V3{ 18.6f, 23.77f, 78.6f }, 5, 2.07f, 1.82f );
	edge( V3{ 17.86f, 23.77f, 70.1f }, V3{ 21.33f, 23.77f, 86.67f }, 7, 1.2f, 1.2f );
	edge( combat::startCm, combat::endCm, combat::spans, 1.37f, combat::tipRadiusCm );
	body.put( S::Head, result.crown - V3{ 0, 0, 8.7f }, 8.63f, anatomy::Head );
	body.put( S::Head, site( 2, V3{ .2f, 0, 151.6f } ), 8.36f, anatomy::Head );
	body.put( S::Trunk, site( 15, V3{ 0, 0, 140.5f } ), 5.93f, anatomy::Neck );
	body.put( S::Trunk, site( 1, V3{ 0, 0, 130.0f } ), 11.42f, anatomy::Thorax );
	body.put( S::Trunk, site( 17, V3{ 0, 0, 116.0f } ), 10.48f, anatomy::Ribs );
	body.put( S::Trunk, site( 16, V3{ 0, 0, 102.0f } ), 10.f, anatomy::Lumbar );
	body.put( S::Trunk, site( 0, V3{ 0, 0, 88.0f } ), 12.2f, anatomy::Pelvis );
	for ( int i = 0; i < 2; ++i ) {
		float s = i ? 1.f : -1.f;
		auto a = site( 9 + 3 * i, V3{ 0, 8.8f * s, 86 } ), b = site( 10 + 3 * i, V3{ 1.2f, 8.8f * s, 49.3f } );
		auto c = site( 11 + 3 * i, V3{ -.8f, 8.8f * s, 10 } );
		for ( int k = 0; k < 4; ++k )
			body.put( S::Legs, applause::lerp( a, b, .25f * k ), 7.47f - .55f * k, 9 + i * 3 );
		for ( int k = 0; k <= 5; ++k )
			body.put( S::Legs, applause::lerp( b, c, .2f * k ), 5.3f - .22f * k,
					  k == 5 ? 11 + i * 3 : 10 + i * 3 );
	}
	return result;
}
// Observe the last completed tick. Visibility, scoring and recording
// cannot change the contact state or run the enemy simulation twice.
inline Perception perceive( const Rig& rig, const City& city, const Cast& cast, const Procession& procession,
							uint32_t pin = 0 ) {
	Perception cue{};
	auto ramp = []( float x, float a, float b ) {
		float t = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	};
	V3 forward = { cosf( rig.yaw ), sinf( rig.yaw ), 0 };
	auto local = simd_mul( rig.bones[2], V4{ 6.15764f, 0.f, 154.921f, 1.f } ).xyz;
	auto eye = rig.position + applause::local( local, -rig.yaw );
	V3 facing = applause::local( rig.bones[2].columns[0].xyz, -rig.yaw );
	V3 lateral = { -forward.y, forward.x, 0 };
	auto clear = [&]( V3 site ) {
		auto dir = site - eye;
		float radius = simd_length( dir );
		return radius >= 3.f && simd_dot( facing, dir ) > radius * .238f &&
			   simd_dot( forward, dir ) > .18f * radius &&
			   simd_distance( city.camera( eye, site, 0.f ), site ) < 1.f;
	};
	auto seen = [&]( V3 p, float dx, float dz ) {
		const V3 up{ 0, 0, dz };
		return clear( p ) && clear( p + dx * lateral ) && clear( p - dx * lateral ) && clear( p + up ) &&
			   clear( p - up );
	};
	auto observe = [&]( const Actor& actor, V3 mark, float urgency, bool hand ) {
		auto ray = mark - eye;
		float distance = simd_length( ray );
		float view = simd_dot( forward, ray ) / std::max( 4.f, distance );
		float visual = ramp( view, -.36f, .39f ) * ( 1.f - ramp( distance, 700.f, 1400.f ) );
		if ( visual <= 0 || !clear( mark ) )
			return 0.f;
		float interest = visual * ( .28f + .66f * ( 1.f - ramp( distance, 95, 1040 ) ) + .13f * urgency );
		if ( cue.fixed || ( pin && pin != actor.instance ) ||
			 interest + .48f * urgency * visual <= cue.interest + .48f * cue.loom )
			return visual;
		cue.seenTarget = cue.target = actor.instance;
		cue.interest = std::min( interest, 1.f );
		cue.loom = visual * urgency;
		cue.markCm = mark;
		cue.fixed = pin == actor.instance;
		if ( !hand )
			cue.press = 0;
		return visual;
	};
	auto selected = procession.replyCue().instance;
	if ( selected )
		for ( const auto& actor : procession.visible ) {
			if ( actor.instance != selected || actor.action < 0 || actor.action >= Procession::types )
				continue;
			bool second = actor.phase > 1.f;
			float t = actor.phase - float( second );
			float height = procession.heightCm( actor.action );
			float active = ramp( t, .18f, .60f ) * ( 1.f - ramp( t, .645f, .79f ) );
			float near = 1.f - ramp( simd_distance( actor.pos.xy, eye.xy ), 110, 913 );
			V3 aim = actor.pos + V3{ 0, 0, .69f * height };
			float wetSpan = 0;
			if ( actor.action == 30 ) {
				auto view = quay::look( actor, rig.position, procession.injuries( actor.instance ).disabled(),
										procession.pendingWave(), seen );
				aim = view.aim;
				near = view.near;
				active = view.active;
				wetSpan = view.breadth;
			}
			if ( actor.action == 3 ) {
				// Follow the offer, then the moving gauntlet. The high crest
				// behind the shoulders has no bearing on impact width.
				const auto pose = vow::joints( actor.load, actor.phase );
				const auto head = actor.pos + vow::turn( vow::site( pose, vow::Helm, V3{ 18, 0, 16 } ) );
				const auto palm = actor.pos + vow::turn( vow::grasp( pose ) );
				const auto wrist = actor.pos + vow::turn( vow::site( pose, vow::LeadHand, {} ) );
				const float invite = ramp( t, .11f, .24f ) * ( 1.f - ramp( t, .315f, .457f ) );
				const float gather = ramp( t, .374f, .519f ) * ( 1.f - ramp( t, .617f, .738f ) );
				aim = vow::mix( head, palm, .53f * invite * ( 1.f - actor.load.strain.x ) );
				aim = vow::mix( aim, wrist, .65f * gather * ( 1.f - actor.load.strain.y ) );
				const auto mark = actor.pos + vow::turn( vow::neutralMark + actor.load.pressure.xyz );
				active = .45f * ramp( t, .486f, .574f ) * ( 1.f - ramp( t, .606f, .666f ) );
				near = 1.f - ramp( simd_distance( mark.xy, rig.position.xy ), 32.f, 71.f );
				if ( active > 0 && near > 0 &&
					 ( actor.load.pressure.w > 0 || actor.load.strain.y >= .61f || !seen( head, 16.f, 23.f ) ||
					   !seen( wrist, 12.f, 14.f ) ) )
					active = 0;
			}
			if ( actor.action == 12 ) {
				const auto pose = kiln::joints( actor.load, actor.phase );
				aim = actor.pos + kiln::halfTurn * kiln::site( pose, 4, V3{ 18, 0, 7 } );
				const auto bow = actor.pos + kiln::halfTurn * kiln::site( pose, 1, V3{ 8, 0, 9 } );
				active = ramp( t, .413f, .597f ) * ( 1.f - ramp( t, .634f, .68f ) );
				near = 1.f - ramp( simd_distance( aim, eye ), 126.f, 678.f );
				if ( active > 0 && ( !seen( bow, 19.f, 24.f ) || ( pose.disabled & 0xf000u ) == 0xf000u ) )
					active = 0;
			}
			if ( actor.action == 31 ) {
				const auto pose = rook::joints( actor.load, actor.phase );
				const auto skull = rook::site( pose, 2, V3{ 16, 0, 2 } );
				aim = actor.pos + applause::local( skull, -actor.yaw );
				active = ramp( t, .355f, .591f ) * ( 1.f - ramp( t, .625f, .676f ) );
				// Watch the returning outer primary only if it is both
				// nearer and visible. The head may already have passed.
				if ( t > .588f && t < .747f ) {
					float best = simd_distance( aim, eye );
					for ( int j : { 9, 15 } ) {
						const auto& site = rook::rim[j];
						const auto point = actor.pos + rook::turn( rook::site( pose, site.link, site.local ) );
						const float reach = simd_distance( point, eye );
						if ( reach < best && seen( point, 12.f, 18.f ) ) {
							best = reach;
							aim = point;
							active = std::max( active, 1.f - ramp( t, .697f, .747f ) );
						}
					}
				}
				if ( actor.load.loss.w > .5f )
					active = 0.f;
				near = 1.f - ramp( simd_distance( aim, eye ), 155.f, 663.f );
			}
			if ( actor.action == 21 ) {
				auto skull = applause::pose( t, second, actor.aim )[2];
				aim = actor.pos +
					  applause::local( simd_mul( skull, V4{ 1.f, 0.f, 199.f, 1.f } ).xyz, -actor.yaw );
			}
			if ( actor.action == 23 ) {
				const auto pose = galleryJoints( actor.load, t );
				const auto head = actor.pos + fall::world( moveLink( V3{ 14, 0, 464 }, pose.link[6], false ) );
				const auto hand =
					actor.pos + fall::world( moveLink( V3{ 0, -35, 211 }, pose.link[14], false ) );
				const float take = ramp( t, .339f, .531f ) * ( 1.f - ramp( t, .683f, .793f ) );
				aim = head + take * ( hand - head );
				const auto lane = actor.pos - rig.position;
				near = ( 1.f - ramp( std::abs( lane.y ), 23.f, 54.f ) ) * ramp( lane.x, 356.f, 498.f ) *
					   ( 1.f - ramp( lane.x + 55.f * actor.load.impairment.w, 638.f, 687.f ) );
				active = ramp( t, .436f, .58f ) * ( 1.f - ramp( t, .628f, .696f ) );
				if ( near <= 0.f || !seen( hand, 12.f, 15.f ) || !seen( head, 14.f, 20.f ) ||
					 fall::impairment( procession.injuries( actor.instance ) ).interrupted ||
					 simd_length_squared( actor.load.loss.xyz ) > .01f )
					active = 0.f;
			}
			if ( actor.action == 22 ) {
				const auto pose = courtJoints( actor.load, actor.phase );
				aim = actor.pos + court::world( moveLink( V3{ 16, 0, 382 }, pose.link[5], false ) );
				auto lane = actor.pos - rig.position;
				const float loss = actor.load.pressure.y;
				lane.x += court::shortfall( loss );
				near = ( 1.f - ramp( std::abs( lane.y ), 32, 64 ) ) * ramp( lane.x, 367, 471 ) *
					   ( 1.f - ramp( lane.x, 632, 691 ) );
				active = ramp( t, .365f, .544f ) * ( 1.f - ramp( t, .607f, .658f ) ) *
						 ( 1.f - ramp( loss, .58f, .82f ) );
			}
			if ( actor.action == 2 ) {
				auto mark = pillar::focus( actor.load, t );
				aim = actor.pos + V3{ -mark.x, -mark.y, mark.z };
				auto lane = actor.pos - rig.position;
				near = ( 1.f - ramp( std::abs( lane.y ), 27, 59 ) ) * ramp( lane.x, 360, 547 ) *
					   ( 1.f - ramp( lane.x, 626, 723 ) );
				active = ramp( t, .408f, .608f ) * ( 1.f - ramp( t, .635f, .697f ) );
			}
			float urgency = actor.action == 21 ? 0.f : .69f * near * active;
			if ( actor.action == 4 ) {
				int lead = actor.load.pressure.w < 0.f ? 1 : 0;
				auto point = ashFocus( actor.load, actor.phase, lead );
				aim = actor.pos + V3{ -point.x, -point.y, point.z };
				near = 1.f - ramp( simd_distance( aim, eye ), 95.f, 631.f );
				active = ramp( t, .243f, .468f ) * ( 1.f - ramp( t, .594f, .731f ) );
				urgency = active * ( .35f + .39f * near );
			}
			float facing = seen( aim, actor.action == 21 ? 23.f : 19.f, actor.action == 21 ? 31.f : 27.f )
							   ? observe( actor, aim, urgency, false )
							   : 0.f;
			if ( actor.action != 21 && facing > 0.f && cue.target == actor.instance &&
				 procession.Snapshot().pauseSeconds <= 0.f ) {
				cue.breadth = actor.action == 3	   ? .15f
							  : actor.action == 4  ? .33f
							  : actor.action == 23 ? .29f
							  : actor.action == 12 ? .74f
							  : actor.action == 30 ? wetSpan
							  : actor.action == 31 ? .66f
												   : ramp( height, 90.f, 390.f );
				cue.crossing = std::clamp( simd_dot( lateral, aim - eye ) /
											   std::max( 40.f, simd_length( aim - eye ) * .4f ),
										   -1.f, 1.f );
				cue.warning = active * near * facing;
				if ( facing > .25f && ( actor.action == 2 || actor.action == 3 || actor.action == 22 ||
										( ( actor.action == 4 || actor.action == 12 || actor.action == 23 ||
											actor.action == 30 || actor.action == 31 ) &&
										  active > 0.f ) ) ) {
					cue.challenger = actor.instance;
					cue.arrival = cue.crossing;
					cue.overhead = cue.warning * ramp( aim.z - eye.z, 6.f, 92.f );
				}
			}
			if ( actor.action != 21 )
				break;
			const auto event = procession.handSound();
			if ( facing > .25f && cue.target == actor.instance && procession.Snapshot().pauseSeconds <= 0.f )
				cue.challenger = actor.instance;
			bool body = ( event & 0xf0 ) == 16 || ( event & 0xf0 ) == 32;
			for ( int n = 0; n < 2; ++n ) {
				bool lead = applause::leading( n, second );
				auto frame = applause::flight( n, t, second, actor.aim );
				auto centre = simd_mul( frame, simd_make_float4( applause::palm( n ), 1.f ) ).xyz;
				V3 palm = actor.pos + applause::local( centre, -actor.yaw );
				const auto kind = applause::stroke( n, second );
				const bool overhead = kind == applause::Stroke::Press;
				const bool fist = kind == applause::Stroke::Punch;
				const float size = fist ? .51f : overhead ? 1.f : kind == applause::Stroke::Swipe ? .78f : .88f;
				const float end = applause::accent( lead );
				float gather = ramp( t, applause::commit( lead ) - .053f, end - .055f );
				float release = 1.f - ramp( t, end - .017f, end + .022f );
				const bool advancing = cue.challenger && gather > 0.f && release > 0.f &&
									   !actor.aim.turned[n] && !actor.aim.caught[n];
				if ( advancing && seen( palm, fist ? 24.f : 36.f, fist ? 25.f : 42.f ) ) {
					auto mark =
						actor.pos + applause::local( simd_make_float3( actor.aim.mark[n], 0.f ), -actor.yaw );
					const float path = 1.f - ramp( simd_distance( mark.xy, rig.position.xy ), 76.f, 193.f );
					const float warning = facing * gather * release * path;
					const float closing = 1.f - ramp( simd_distance( eye, palm ), 85, 473 );
					if ( warning > cue.warning ) {
						cue.warning = warning;
						cue.breadth = size;
						cue.arrival = applause::side( n );
						cue.overhead = overhead ? warning : 0;
						cue.crossing = std::clamp( simd_dot( lateral, palm - eye ) /
													   std::max( 30.f, .38f * simd_length( palm - eye ) ),
												   -1.f, 1.f );
						if ( !cue.fixed ) {
							// The nearer hand wins the look before the shoulders move.
							cue.interest = std::max( cue.interest, .8f );
							cue.markCm = palm;
							cue.loom = warning * ( .25f + .75f * closing );
						}
					}
				}
				if ( body && actor.aim.caught[n] > 0 &&
					 applause::stroke( n, second ) == applause::Stroke::Press )
					cue.press =
						1.f - ramp( t, applause::accent( lead ) + .038f, applause::accent( lead ) + .17f );
			}
			cue.serial = event;
			if ( body && procession.handShock() > 0 ) {
				cue.contact = procession.handShock();
				cue.impulse = procession.handRecoil();
				cue.target = actor.instance;
			}
			if ( body && cue.press <= 0 && simd_length_squared( procession.handRecoil() ) > 0 ) {
				cue.travel = procession.handRecoil();
				cue.travelSource = actor.instance;
				cue.target = actor.instance;
			}
			if ( cue.press > 0 )
				cue.target = actor.instance;
			break;
		}
	if ( !cue.challenger && !cue.contact && !cue.press && !cue.warning && !simd_length_squared( cue.travel ) &&
		 cast.announcing() ) {
		auto caller = cast.replyCue().instance;
		for ( const auto& actor : cast.visible ) {
			if ( !caller || caller != actor.instance )
				continue;
			bool widow = actor.action == WidowAction;
			float t = actor.phase - ( actor.phase > 1.f ? 1.f : 0.f );
			float reach = widow ? ramp( t, .2f, .62f ) * ( 1.f - ramp( t, .64f, .85f ) ) : 0.f;
			observe( actor, actor.pos + V3{ 0, 0, widow ? 197.f : 152.f }, .46f * reach, false );
			break;
		}
	}
	// A sound can outlive a contact. Only the receipt from this completed
	// sample can own a turn, including one without a reciprocal wound.
	for ( const auto& e : procession.enemyEvents() )
		cue.confirm( e );
	const auto& interception = procession.intercept();
	if ( interception.confirmed( interception.emitter ) && interception.reply.serial() >= cue.reply.serial() ) {
		cue.reply = interception.reply;
		cue.landedStroke = 0;
		cue.target = interception.emitter;
		if ( ( cue.serial & 0xf0u ) != 64u )
			cue.serial = uint8_t( 64u | ( cue.reply.serial() & 15u ) );
	}
	if ( cue.challenger && cue.challenger != cue.target ) {
		cue.challenger = 0;
		cue.arrival = 0;
	}
	cue.damage = procession.incoming();
	for ( const auto& hit : cue.damage )
		cue.react( hit, impact::evaluate( hit, anatomy::tissue( hit.site.part ) ) );
	return cue;
}
} // namespace orra
