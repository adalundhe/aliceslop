#pragma once
#include "Game/Characters/Nell/MarkSite.h"
#include "Game/Combat/Injuries.hpp"

namespace orra::impact {
static_assert( std::extent_v<decltype( SurfaceMarks::rows )> == Record::marks );
static_assert( int( Change::Flex ) == 8 && int( Change::Count ) == 9 && int( Medium::Count ) == 14 &&
			   int( Debris::Count ) == 11 );

inline SurfaceMarks bindMarks( const Injuries& state ) {
	SurfaceMarks block{};
	for ( const auto& m : state.marks() ) {
		if ( !m.active() )
			continue;
		auto& row = block.rows[block.bounds.x++];
		block.bounds.y |= markBit( m.site.part );
		row.site = simd_make_float4( m.site.bindCm, float( m.site.part ) );
		row.axis = simd_make_float4( m.site.facing, m.roll );
		row.shape = { m.sizeCm, m.spanCm, m.severity, m.age };
		row.info = { unsigned( m.change ), unsigned( m.material ), unsigned( m.debris ), 0u };
	}
	return block;
}
} // namespace orra::impact
