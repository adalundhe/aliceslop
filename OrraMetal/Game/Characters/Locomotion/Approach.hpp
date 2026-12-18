#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include <cmath>
#include <numbers>

namespace orra {
struct Approach {
	V3 point; // World centimetres. Only the simulation changes support height.
	const char* label;
};

// +Y is south. Indices run clockwise from east in the status display.
inline int approachHeading( V2 delta ) {
	const float octants = std::atan2( delta.y, delta.x ) * ( 4.f / std::numbers::pi_v<float> );
	return ( int( std::round( octants ) ) + 8 ) % 8;
}

// Local directions for three named witnesses. Outside the approach, point
// at a street junction. That bearing does not describe a path across town.
// Use the same position on every query, including after a campaign restart.
inline Approach nextApproach( int next, V3 feet ) {
	const V3 goal = Cast::sight( next );
	constexpr float block = City::block;
	const auto origin = []( V3 p ) -> V3 {
		return { std::floor( p.x / block ) * block, std::floor( p.y / block ) * block, 0 };
	};
	// Both drain mouths are west of the witness. The street through
	// the next mark lies along the north edge of the access parcel.
	const bool leavingDrain = next == Cast::bellWidow || next == 12;
	if ( next == 4 || next == 11 || leavingDrain ) {
		const V3 base = origin( leavingDrain ? Cast::sight( next - 1 ) : goal );
		const V3 p = feet - base;
		const auto at = [base]( float x, float y, float z, const char* label ) -> Approach {
			return { base + V3{ x, y, z }, label };
		};
		const bool local = p.x > -500 && p.x < 6100 && p.y > -250 && p.y < 5250;
		if ( local && p.z < 0 ) {
			// The north-south collector joins the transverse conduit
			// only at the vaulted crossing. Turn inside its clear width.
			if ( std::abs( p.x - 3660 ) < 240 && std::abs( p.y - 2500 ) > 120 )
				return at( 3660, 2500, -1024, "Conduit crossing" );
			const bool onFlight = p.y >= 880 && p.y < 2260 && std::abs( p.x - 2300 ) < 160;
			if ( leavingDrain ) {
				if ( p.y >= 2260 && std::abs( p.x - 2300 ) > 65 )
					return at( 2300, 2500, -1024, "Conduit exit" );
				if ( p.y > 785 )
					return at( 2300, 720, -512, "Up to cistern" );
				return at( -200, 720, 0, "Up to street" );
			}
			if ( p.y >= 2435 || ( p.y >= 2260 && std::abs( p.x - 2300 ) > 160 ) ) {
				// A player arriving from the east can answer on that
				// side without having to walk through the witness.
				V3 target = goal;
				if ( p.x > block )
					target.x = base.x + 2 * block - ( goal.x - base.x );
				return { target, "Black Conduit" };
			}
			if ( onFlight || std::abs( p.x - 2300 ) <= 65 )
				return at( 2300, 2500, -1024, "Down to conduit" );
			return at( 2300, 720, -512, "Cistern landing" );
		}
		if ( leavingDrain && p.x >= -300 && p.x < 500 && p.y > 40 && p.y < 880 ) {
			if ( p.x > -135 && p.y >= 540 )
				return at( -200, 720, 0, "Clear the stair" );
			return at( -200, 0, 0, "Street junction" );
		}
	}
	const bool leavingChoir = next == Cast::bellWidow + 1;
	const bool choir = next == Cast::bellWidow || leavingChoir;
	if ( !choir && next != 4 && next != 11 )
		return { goal, nullptr };
	const V3 base = origin( leavingChoir ? Cast::sight( Cast::bellWidow ) : goal );
	const V3 p = feet - base;
	const auto at = [base]( float x, float y, const char* label ) -> Approach {
		return { base + V3{ x, y, 0 }, label };
	};
	// The outside face is x=1040. Once the full 28 cm sweep is clear
	// of it, don't turn back toward the nave to align with the door.
	constexpr float westStreet = 1040 - 28;
	const float aisle = std::abs( p.y - 2500 );
	if ( leavingChoir ) {
		if ( p.x < -300 || p.x > 3900 || p.y < 1500 || p.y >= 4980 )
			return { goal, nullptr };
		if ( p.x <= westStreet || p.y >= 3860 )
			return at( 0, block, "Street junction" );
		// At street height, the upper flight and its rails separate
		// the back of the room from the stair foot. Exit via the aisle.
		if ( p.z == 0 && p.x > 2328 && p.y > 3050 && p.x < 3400 )
			return at( 3500, 3370, "Under gallery" );
		if ( p.z == 0 && p.x >= 3400 && aisle > 65 )
			return at( 3500, 2500, "Central aisle" );
		if ( p.z > 0 && p.x > 2328 && std::abs( p.y - 3370 ) > 75 )
			return { base + V3{ 3500, 3370, 384 }, "Gallery landing" };
		if ( p.x > 1440 && p.y > 3100 )
			return at( 1400, 3370, "Down choir stair" );
		if ( aisle > 65 && ( p.x > 1328 || aisle > 152 ) )
			return at( 1400, 2500, "Nave" );
		return at( 0, 2500, "West door" );
	}
	// Enter from the open west street. The drain route stays clear
	// of a second witness beside the corner at the first submerged mark.
	const float lane = choir ? 0 : -200;
	const float street = p.y > 2500 ? block : 0;
	if ( p.x < -500 || p.x > 5500 || p.y < -400 || p.y > 5400 )
		return at( p.x > 4000 && p.x <= 5500 ? block : lane, street, "Street junction" );
	if ( p.x > 4000 && std::abs( p.y - street ) > 250 )
		return at( block, street, "Street junction" );
	if ( choir ? ( p.x > 430 && p.y < 550 ) || ( p.x > westStreet && p.y >= 3860 )
			   : p.x > lane + 65 && ( p.y < 550 || p.y > 4200 ) )
		return at( lane, street, "West street" );
	if ( !choir ) {
		if ( p.x > 1550 && p.y < 1100 )
			return at( 2300, 0, "Street junction" );
		if ( p.x > 430 && p.y > 880 && p.y < 1150 )
			return at( lane, 1030, "Clear the stair" );
		if ( std::abs( p.y - 720 ) > 65 )
			return at( lane, 720, "Lantern steps" );
		return { base + V3{ 2300, 720, -512 }, "Down to cistern" };
	}
	if ( p.z > 0 && p.x > 3120 && p.y < 3100 )
		return { base + V3{ 3360, 3140, 384 }, "Gallery landing" };
	if ( p.z > 0 || ( p.x >= 1350 && p.x <= 1560 && std::abs( p.y - 3370 ) < 65 ) )
		return { goal, "Choir gallery" };
	if ( p.x > 2328 && p.y > 3050 && p.x < 3400 )
		return at( 3500, 3370, "Under gallery" );
	if ( p.x >= 3400 && std::abs( p.y - 2500 ) > 65 )
		return at( 3500, 2500, "Central aisle" );
	if ( p.x <= westStreet && aisle > 65 )
		return at( 0, 2500, "West door" );
	if ( p.x < 1350 || p.x > 1450 )
		return at( 1400, 2500, "Nave" );
	return at( 1400, 3370, "Choir stair" );
}
} // namespace orra
