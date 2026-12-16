#pragma once
#ifndef __METAL_VERSION__
#include "Environment/Laid.h"
#endif

// Interface is centimetres in signed world axes. No absolute float is
// multiplied by the texture size. Resolve the 32 cm phase before sampling
// the atlas or applying a sub-texel correction to the chart position.
namespace orra::facet {
#ifdef __METAL_VERSION__
using V2 = float2;
using namespace metal;
#else
using std::abs;
using std::floor;
#endif
struct Frame {
    V2 uv, flip;
    fabrication::Address owner;
    unsigned stock, variation, swap, compact;
};
inline V2 orient( V2 v, unsigned swapped ) { return swapped ? v.yx : v; }
inline V2 periodic( V2 v ) { return {v.x-floor(v.x),v.y-floor(v.y)}; }

inline Frame map( V2 absoluteCm, street::course::Stone stone, fabrication::Lot lot, bool loose ) {
    using namespace fabrication;
    const bool bedJoint=lot.stock==Pointing || lot.stock==Sand;
    const unsigned stock=loose ? lot.fines : lot.stock;
    auto owner=stone.address;
    if (bedJoint) owner.second|=0x20000000u;
    if (loose) owner.second|=0x40000000u;
    const unsigned key=loose ? permute(lot.variation+1u) : lot.variation;
    // Mastic and broken rock cover the nominal courses. A deposit can cross
    // stone, joint and bound areas. Carry its own UUID continuous phase.
    const bool compact=loose || stock==Asphalt || stock==Macadam;
    V2 flip,uv;
    if (compact) {
        flip={1.f,1.f};
        const V2 phase=loose ? V2{grain(stock,0x314u),grain(stock,0x732u)} : V2{0.f,0.f};
        uv=periodic(periodic(absoluteCm*(1.f/32.f))+phase);
    } else {
        flip={grain(stone.grain,90)<.5f?-1.f:1.f,grain(stone.id,92)<.5f?-1.f:1.f};
        const V2 phase={grain(stone.id,171),grain(stone.grain,172)};
        uv=periodic(stone.offsetCm*(1.f/32.f)*flip+phase);
    }
    return {uv,flip,owner,stock,key,unsigned(!compact && stone.swap),unsigned(compact)};
}

// Supply unwrapped absolute derivatives in cm. A change of address at a
// kerb must never suggest hundreds of texture pixels of coverage.
inline V2 uvStep( Frame f, V2 worldStepCm ) {
    return orient(worldStepCm,f.swap)*f.flip*(1.f/32.f);
}
inline V2 withOffset( Frame f, V2 deltaCm ) {
    return periodic( f.uv+uvStep(f,deltaCm) );
}
inline V2 slope( Frame f,V2 chartDz ) {
    return orient(chartDz*f.flip,f.swap);
}
inline V2 normalXY( Frame f,V2 centralSpan,V2 plusMinus,float chartDepthCm ) {
    return -slope(f,(plusMinus*chartDepthCm)/(32.f*centralSpan));
}
} // namespace orra::facet
