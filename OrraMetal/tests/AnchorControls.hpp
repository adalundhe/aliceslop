#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Combat/CombContact.hpp"
#include "Game/Characters/Nell/StrandMotion.hpp"
#include <bit>
#include <cstdio>
#include <stdexcept>

namespace orra::anchors {
struct Probe {
	unsigned eligible = 0, caught = 0, clear = 0;
	bool directSweep = false, cutDigest = false;
	float followingCm = 0, staleCm = 0;
};
// Load the base of each thumb against an outer lock while every
// fingertip lies outside its old broad phase. Include a nearer
// encounter, a miss, then a complete transit right after a cut.
inline Probe observe() {
	Probe probe{};
	Registry entities;
	const auto receiver = entities.create();
	if ( !entities.attach( receiver, CombContact{} ) )
		throw std::logic_error( "Failed to bind comb" );
	Rig rig;
	rig.bones[2] = matrix_identity_float4x4;
	using Shape = NellGroom::Side;
	for ( int side = 0; side < 2; ++side ) {
		const auto& bind = Shape::bind[side ? 3 : 0];
		const auto mark = bind[10] + .3f * ( bind[11] - bind[10] );
		const auto neutral = poseDigits( side, HandKey{}, rig.bones[2], rig.bones[2] );
		const auto origin = digitPoint( neutral, side, 0, 0 );
		const auto shift = mark + V3{ 0, side ? .57f : -.57f, 0 } - origin;
		for ( float dz : { 0.f, 4.f, -16.f } ) {
			for ( int h = 0; h < 2; ++h ) {
				M4 m = matrix_identity_float4x4;
				m.columns[3].xyz = side == h ? shift + V3{ 0, 0, dz } : V3{};
				rig.hands.side[h] = poseDigits( h, HandKey{}, m, m );
			}
			const TempleHand hands[2]{ TempleHand::fromRig( rig, 0 ), TempleHand::fromRig( rig, 1 ) };
			const auto& hand = hands[side];
			TemplePose witness{};
			hand.describe<Shape>( witness );
			const auto out = gatherContacts( entities, receiver, hands );
			const auto& joint = hand.base[4];
			float distance = INFINITY;
			for ( const auto& f : hand.fit ) {
				auto v = f.pad.xyz;
				v.y = std::abs( float( v.y ) );
				distance = std::min( distance, simd_distance( v, Shape::handCentre ) );
			}
			const float radius = std::min( float( hand.fit[4].radii.x ), float( hand.fit[4].radii.z ) );
			const auto gap = simd_distance( joint, mark ) - radius;
			const bool eligible = witness.finger[4].w > 0;
			const bool caught = out.near.owner == hand.owner;
			if ( std::popcount( out.touch.mask() ) != 48 ||
				 ( dz == 0 && ( distance <= Shape::reach || gap >= 0 || !eligible ) ) ||
				 ( dz > 0 && ( !eligible || !caught ) ) || ( dz < 0 && ( eligible || out.near.owner ) ) )
				throw std::logic_error( "Changed calibrated pose or loss of unaffected control" );
			probe.eligible += !dz && eligible;
			probe.caught += !dz && caught;
			probe.clear += dz < 0 && !caught;
			std::printf( "Anchor side %d dz %.2f pulpMin %.7f gapUpper %.7f describe %u gathered %u\n", side,
						 dz, distance, gap, unsigned( eligible ), unsigned( caught ) );
		}
	}

	auto tool = []( float y ) {
		fibre::Touch set{};
		const V3 nail{ 0, y, 0 };
		set.add( 3, nail, nail, .23f );
		return set;
	};
	const auto pending = tool( -.38f ), at = tool( .38f );
	const V3 a{ -.5f, 0, 0 }, b{ .5f, 0, 0 };
	fibre::Sweep::Contact hit{};
	const auto direct = fibre::Sweep( at, pending );
	const auto stationary = fibre::Sweep( at, at );
	probe.directSweep = direct.links[0].contact( a, b, a, b, .01f, hit ) &&
						!stationary.links[0].contact( a, b, a, b, .01f, hit );
	if ( !probe.directSweep )
		throw std::logic_error( "Direct entry and stationary controls failed" );
	auto data = std::make_shared<StrandStudy>();
	data->material = { 1.f, 1.f, 1.f, 1.f };
	data->curves.push_back( { 0, 8, 2, 0, 1.f, 0.f } );
	for ( unsigned j = 0; j < 8; ++j )
		data->samples.push_back( { V3{ float( j ) - 3.5f, 0, 0 }, .01f } );
	StrandMotion crossing, fixed, removed;
	StrandMotion::Mount pose{ matrix_identity_float4x4, {}, {}, 0.f, &pending };
	for ( auto* motion : { &crossing, &fixed, &removed } )
		motion->attach( data, pose );
	std::array<uint64_t, fibre::Touch::capacity> fingerprints{};
	for ( unsigned key = 0; key < fingerprints.size(); ++key ) {
		fibre::Touch one{};
		one.add( key, { 0.f, -.38f, 0.f }, { 0.f, -.38f, 0.f }, .23f );
		auto single = pose;
		single.touch = &one;
		crossing.reset( single );
		const auto h = crossing.digest();
		if ( std::find( fingerprints.begin(), fingerprints.begin() + key, h ) != fingerprints.begin() + key )
			throw std::logic_error( "Repeated strand contact address" );
		fingerprints[key] = h;
	}
	crossing.reset( pose );
	pose.touch = &at;
	fixed.reset( pose );
	probe.cutDigest = crossing.digest() != fixed.digest();
	pose.touch = nullptr;
	removed.reset( pose );
	pose.touch = &at;
	const auto zero = []( V3 ) { return V3{}; };
	for ( auto* motion : { &crossing, &fixed, &removed } )
		motion->step( pose, {}, zero );
	for ( unsigned j = 2; j < 8; ++j ) {
		probe.followingCm =
			std::max( probe.followingCm, simd_distance( crossing.station( j ), fixed.station( j ) ) );
		probe.staleCm = std::max( probe.staleCm, simd_distance( removed.station( j ), fixed.station( j ) ) );
	}
	std::printf( "Anchor sweep %u resetDistinct %u followingCm %.8g staleCm %.8g\n",
				 unsigned( probe.directSweep ), unsigned( probe.cutDigest ), probe.followingCm, probe.staleCm );
	if ( probe.staleCm != 0 )
		throw std::logic_error( "Retained pre-cut hand" );
	return probe;
}
} // namespace orra::anchors
