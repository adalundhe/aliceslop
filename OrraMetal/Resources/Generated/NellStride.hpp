#pragma once
// Compiled NellStride.orr  4fa9939dcbb38bfbd98dd5308a24a111f26ebb15537cfd352f416d3417386be7
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::NellStride {
struct Data {
    simd_float3 trailCm;
    simd_float3 foldBackCm;
    simd_float3 gatherBehindCm;
    simd_float3 openingLeadCm;
    simd_float3 heelLiftCm;
    simd_float3 foldExtraCm;
    simd_float3 passingPercent;
    simd_float3 openingMm;
    float pivotLiftCm;
    uint32_t pivotFadeStartPercent;
    uint32_t pivotFadeEndPercent;
};
inline constexpr Uuid schema = Uuid{{0x85, 0x1c, 0x45, 0x7d, 0xa3, 0xe0, 0x53, 0x64, 0x9e, 0x61, 0x02, 0xcc, 0x24, 0x98, 0xb4, 0x48}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x6d, 0xae, 0x65, 0x88, 0xd3, 0xe1, 0x47, 0xc8, 0xb3, 0xc3, 0x7d, 0x27, 0x8e, 0x5d, 0x47, 0xe4}}, Data{simd_float3{0x1.a000000000000p+4f, 0x1.4800000000000p+5f, 0x1.5800000000000p+5f}, simd_float3{0x1.0000000000000p+2f, 0x1.0000000000000p+2f, 0x1.c000000000000p+2f}, simd_float3{0x1.8000000000000p+2f, 0x1.8000000000000p+3f, 0x1.0000000000000p+4f}, simd_float3{0x1.c000000000000p+1f, 0x1.0000000000000p-1f, 0x1.8000000000000p+0f}, simd_float3{0x1.8000000000000p+2f, 0x1.e000000000000p+3f, 0x1.a000000000000p+4f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.4000000000000p+3f}, simd_float3{0x1.5800000000000p+6f, 0x1.2800000000000p+6f, 0x1.b800000000000p+5f}, simd_float3{0x1.7000000000000p+5f, 0x1.1800000000000p+6f, 0x1.6800000000000p+6f}, 0x1.a000000000000p+3f, 37u, 67u}},
}};
inline constexpr const Resource<Data>& Dancer = all[0];
inline constexpr std::array<uint16_t, 1> sortedKeys{0};
constexpr const Resource<Data>* find(Uuid id) {
    size_t lo=0, hi=all.size();
    while(lo < hi) {
        const auto mid=lo+(hi-lo)/2;
        const auto& item=all[sortedKeys[mid]];
        if(id==item.uuid) return &item;
        if(id<item.uuid) hi=mid; else lo=mid+1;
    }
    return nullptr;
}
}
