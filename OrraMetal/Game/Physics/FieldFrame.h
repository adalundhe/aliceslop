#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
#endif
// A block of weather samples, or the envelope of one moving parcel. All
// lengths on the wire are cm. Per-lane optical area is integrated over
// the unfiltered footprint, so changing resolution leaves it unchanged.
// The first lane of a mesh group is always a multiple of 32.
// Pack the group number instead, leaving 21 bits for the source index.
namespace field_work {
enum : unsigned { sourceCapacity = 1u << 21u };
inline unsigned pack( unsigned source, unsigned first ) {
	return ( source << 11u ) | ( first >> 5u );
}
inline unsigned source( unsigned span ) {
	return span >> 11u;
}
inline unsigned firstLane( unsigned span ) {
	return ( span & 2047u ) << 5u;
}
} // namespace field_work
// Gas (volume 1) uses limits.xyz and sweep.xyz for the two chords.
// For an incandescent interval, sweep.w is the solved tick count and
// limits.w indexes the older temperatures uploaded on this same page.
struct FieldBatch {
	V4 centre;							// middle of box in current origin, half edge or parcel radius
	V4 prior;							// same identity at previous submission, negative radius if new
	V4 limits;							// fade in from x to y, fade out from z to w, by radial distance
	V4 grain;							// physical radius, extinction area (cm^2), K, shutter seconds
	V4 sweep;							// instantaneous velocity cm/s and fraction of previous interval open
	unsigned seed, kind, lanes, volume; // 0 weather, 1 cloud, 2 grain, 3 runoff, 4 light
};
#ifndef __METAL_VERSION__
static_assert( sizeof( FieldBatch ) == 96 );
} // namespace orra
#endif
