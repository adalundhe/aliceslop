#pragma once
#ifndef __METAL_VERSION__
#include "Game/Characters/Nell/Temple.h"
namespace orra {
#endif

// Physical guide motion in head space, followed by nearby contact. The
// optical volume uses the same operation at a weighted material centroid.
// A pressure-free support row still inherits its own strand's motion.
struct FibreSite {
	TempleVec p, tangent;
};
#ifndef __METAL_VERSION__
inline FibreSite poseFibre( unsigned mode, unsigned bank, float arc, bool brow, ContactShape shape,
							FibreSite rest, unsigned key, const StrandFrame* guide, const TemplePose& loose,
							const CrownPair& support, float radiusCm = .0045f,
							float centroidWeight = -1.f )
#else
inline FibreSite poseFibre( unsigned mode, unsigned bank, float arc, bool brow, ContactShape shape,
							FibreSite rest, unsigned key, const device StrandFrame* guide,
							constant TemplePose& loose, constant CrownPair& support, float radiusCm = .0045f,
							float centroidWeight = -1.f )
#endif
{
	FibreSite live = rest;
	live.p = followGuide( guide, key, rest.p, live.tangent );
	if ( mode == RibbonFree ) {
		const auto transfer = guideTransfer( key );
		const float weight = centroidWeight < 0.f ? transfer.weight : centroidWeight;
		rest.p = templePoint( loose, support, bank, arc, rest.p, rest.tangent, brow, shape, key != 0, live.p,
							  live.tangent, radiusCm, weight, transfer.slope );
		return rest;
	}
	if ( mode == RibbonSupport )
		live.p = crownPoint( loose, support, arc, live.p, live.tangent, shape, radiusCm );
	return live;
}

struct CrownSampleGpu {
	V4 pArc;      // xyz = rest centroid (cm), w = arc (cm)
	V4 areaRadTr; // x = area, y = radiusCm, z = transfer, w = 0
	unsigned station;
	unsigned packed; // bits 0..7 = bank, bit 8 = brow, bits 9..10 = kind (0=movable, 1=carried, 2=supported)
	unsigned pad0;
	unsigned pad1;
};
struct CrownDispatchParams {
	unsigned sampleCount;
	unsigned hasLengths;
	unsigned pad0;
	unsigned pad1;
	ContactShape shape;
};
#ifndef __METAL_VERSION__
static_assert( sizeof( CrownSampleGpu ) == 48 );
} // namespace orra
#endif
