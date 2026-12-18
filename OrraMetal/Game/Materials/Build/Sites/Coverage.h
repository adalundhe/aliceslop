#pragma once
#include "Game/Environment/StockChart.h"

namespace orra::biotic {
// Coverage is an occupied fraction of the queried footprint. An aperture
// yields no response. Its next contact, if any, belongs to another witness.
struct Sample {
    float fraction, sectionCm, roughness;
    bool valid;
    bool present() const {return valid && fraction>0.f;}
};

inline Sample decode(stockroom::Chart chart, bool cutout, float occupied, float height, float roughness) {
    if(chart.section!=stockroom::Section::SurfaceHeight ||
       !(chart.spanCm>0.f && occupied>=0.f && occupied<=1.f &&
         height>=0.f && height<=1.f && roughness>=0.f && roughness<=1.f) ||
       (!cutout && occupied!=1.f))return {0.f,0.f,0.f,false};
    if(occupied==0.f)return {0.f,0.f,0.f,true};
    return {occupied,chart.heightCmAt(height),roughness,true};
}
#ifdef __METAL_VERSION__
// Caller binds pigment as RGBA8Unorm_sRGB and detail as RG16Unorm. Both
// textures must already belong to one admitted Foundry shard. UV and the
// two screen increments are derivatives of the signed developed chart.
struct RadiometricInput {Sample face; metal::float3 linear;};
inline RadiometricInput drySample(stockroom::Chart chart,bool cutout,
                 metal::texture2d<float> pigment,metal::texture2d<float> detail,
                 metal::float2 uv,metal::float2 dx,metal::float2 dy) {
    if(!metal::all(uv>=0.f) || !metal::all(uv<1.f) ||
       !metal::all(metal::isfinite(dx)) || !metal::all(metal::isfinite(dy)) ||
       pigment.get_width()!=detail.get_width() || pigment.get_height()!=detail.get_height() ||
       pigment.get_num_mip_levels()!=detail.get_num_mip_levels())
        return {{0.f,0.f,0.f,false},metal::float3(0.f)};
    constexpr metal::sampler s(metal::coord::normalized,metal::address::clamp_to_edge,
                    metal::filter::linear,metal::mip_filter::linear);
    const auto g=metal::gradient2d(dx,dy);
    const auto p=pigment.sample(s,uv,g);
    const auto r=detail.sample(s,uv,g);
    const Sample a=decode(chart,cutout,p.a,r.r,r.g);
    return {a,a.present()?p.rgb:metal::float3(0.f)};
}
#endif
} // namespace orra::biotic
