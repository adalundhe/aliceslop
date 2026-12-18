#pragma once
#ifndef __METAL_VERSION__
#include "Game/Physics/SurfacePacking.hpp"
#include <array>
namespace orra {
#endif
// frameSlot is one plus the submitted instance index. Static terrain
// uses zero. A slot is rebuilt when sorting changes, never a saved key.
struct SurfaceDraw {
	SurfacePage page;
	V4 powder;
	unsigned frameSlot[32];
	unsigned volumeBase;
	float filmSeconds; // physical age since last street exchange
	float gravityMmS2;
	unsigned pad;
	chart_grid::Atlas atlas;
};
#ifndef __METAL_VERSION__
static_assert( sizeof( SurfaceDraw ) == 3248 + sizeof( chart_grid::Atlas ) );
struct SurfaceLinks {
	SurfaceDraw* draw = nullptr;
	std::array<uint64_t, 32> owners{};
	chart_grid::Packing* expanded = nullptr;
	void place( uint64_t id, unsigned slot ) const {
		if ( !draw )
			return;
		if ( expanded )
			expanded->place( id, slot );
		for ( unsigned i = 0; i < draw->page.count; ++i )
			if ( owners[i] == id )
				draw->frameSlot[i] = slot + 1;
	}
};
} // namespace orra
#endif
