#pragma once
#include "Game/City/StaticTile.hpp"
#include <stdexcept>

namespace orra {
// A disk take may only open at one of these authored, reproducible
// starting marks. The replay receives no position or pose from the file.
enum class StartMark : uint8_t {
	Street,
	ClearLane,
	Applause,
	Pew,
	Press,
	UpperPress,
	Ladder,
	LadderTop,
	GalleryEdge,
	Quay,
	Staith,
	Count
};
struct PlayerStart {
	V3 cm;
	float yaw;
	const char* name = "Choir approach";
	static constexpr bool fixed( StartMark mark ) { return mark >= StartMark::Pew && mark < StartMark::Count; }
	static PlayerStart station( StartMark mark ) {
		constexpr float west = 3.14159265f;
		switch ( mark ) {
			case StartMark::Staith: {
				constexpr float block = StaticTile::source.data.parcelMetres * StaticTile::centimetres;
				return { V3{ 2 * block + 2540, 2540, 0 }, 0, "Lily footbridge" };
			}
			case StartMark::Quay: {
				constexpr float block = StaticTile::source.data.parcelMetres * StaticTile::centimetres;
				return { V3{ 2 * block + 545, 2470, 0 }, 0, "Lily Quay" };
			}
			case StartMark::Pew:
				return { V3{ 1435, 2076, 0 }, 0 };
			case StartMark::Press:
				return { V3{ 2845, 2115, 0 }, 0 };
			case StartMark::UpperPress:
				return { V3{ 3053, 2115, 202 }, 0 };
			case StartMark::Ladder:
				return { V3{ 3044, 2720, 0 }, 0 };
			case StartMark::LadderTop:
				return { V3{ 3171, 2720, 384 }, west };
			case StartMark::GalleryEdge:
				return { V3{ 3171, 2115, 384 }, west };
			default:
				throw std::invalid_argument( "Unknown fixed approach" );
		}
	}
};
} // namespace orra
