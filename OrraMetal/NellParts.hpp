#pragma once
#include "Injuries.hpp"

namespace orra::anatomy {
// Slots 0..17 correspond to the evaluated NELL bind matrices. The last
// three are independent protective surfaces. Their coupling into a limb
// is mechanical, never a second penetrating wound behind the guard.
enum Site : uint8_t {
	Pelvis,
	Thorax,
	Head,
	ArmL,
	ForearmL,
	HandL,
	ArmR,
	ForearmR,
	HandR,
	ThighL,
	CalfL,
	FootL,
	ThighR,
	CalfR,
	FootR,
	Neck,
	Lumbar,
	Ribs,
	CuffL,
	CuffR,
	Carried,
	Count
};
inline constexpr int joints = 18;
constexpr int bone( unsigned site ) {
	return int( site == CuffL	  ? unsigned( ForearmL )
				: site == CuffR	  ? unsigned( ForearmR )
				: site == Carried ? unsigned( HandR )
								  : site );
}
constexpr Site limb( Site left, int right ) {
	return Site( unsigned( left ) + 3 * right );
}
constexpr int armSide( unsigned site ) {
	const int k = bone( site );
	return k >= ArmL && k <= HandR ? ( k - ArmL ) / 3 : -1;
}
constexpr int legSide( unsigned site ) {
	const int k = bone( site );
	return k >= ThighL && k <= FootR ? ( k - ThighL ) / 3 : -1;
}
constexpr bool carried( unsigned site ) {
	return site >= CuffL && site < Count;
}

// Tunable effective masses for game contacts. They express how much of
// the current pose is coupled to a hit, never a second body mass model.
inline impact::Part tissue( unsigned k ) {
	using enum impact::Medium;
	switch ( k ) {
		case Pelvis:
			return { Skin, 26.f, .91f, .63f };
		case Thorax:
			return { Skin, 21.f, .86f, .64f };
		case Head:
			return { Skin, 9.1f, 1.14f, .71f };
		case ArmL:
		case ArmR:
			return { Skin, 6.18f, 1.f, 1.07f };
		case ForearmL:
		case ForearmR:
			return { Skin, 4.84f, 1.13f, 1.21f };
		case HandL:
		case HandR:
			return { Hide, 3.17f, .89f, 1.16f, false, .16f };
		case ThighL:
		case ThighR:
			return { Skin, 13.2f, .96f, .88f };
		case CalfL:
		case CalfR:
			return { Skin, 7.9f, .93f, 1.f };
		case FootL:
		case FootR:
			return { Hide, 5.88f, .77f, .92f, false, .28f };
		case Neck:
			return { Skin, 8.63f, 1.04f, .83f };
		case Lumbar:
		case Ribs:
			return { Skin, 19.57f, .93f, .79f };
		case CuffL:
			return { Iron, 7.58f, .37f, .46f, false, .83f };
		case CuffR:
			return { Iron, 5.24f, .46f, .51f, false, .74f };
		case Carried:
			return { Iron, 3.39f, .294f, .52f, false, .81f };
		default:
			throw std::out_of_range( "Unknown Nell contact" );
	}
}
} // namespace orra::anatomy
