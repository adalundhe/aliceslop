#pragma once
#include <cstdint>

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
} // namespace orra::anatomy
