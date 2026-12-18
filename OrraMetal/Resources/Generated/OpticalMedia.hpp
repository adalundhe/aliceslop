#pragma once
// Compiled OpticalMedia.orr  ef79ee4f2fd4cdd6f5bbfe250ca98e21dfc3b6891d60a99b4c41efa02203a481
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::OpticalMedia {
struct Data {
    simd_float3 scatterPerCm;
    simd_float3 turbidAbsorptionPerCm;
    float waterIor;
    float phaseG;
    float glassIor;
    simd_float3 glassAbsorptionPerCm;
    float paneThicknessCm;
    simd_float3 bedAlbedo;
};
inline constexpr Uuid schema = Uuid{{0x3c, 0x37, 0xf5, 0xb5, 0xea, 0x39, 0x53, 0x23, 0xaf, 0x3c, 0x6f, 0x52, 0x31, 0x69, 0xb3, 0xf9}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x20, 0x9d, 0x42, 0xdd, 0x00, 0xbb, 0x46, 0x6f, 0xae, 0x51, 0x08, 0x85, 0x6e, 0x16, 0x49, 0x25}}, Data{simd_float3{0x1.13404e0000000p-9f, 0x1.7c1bda0000000p-9f, 0x1.a9fbe80000000p-9f}, simd_float3{0x1.d7dbf40000000p-10f, 0x1.61e4f80000000p-10f, 0x1.205bc00000000p-10f}, 0x1.553f7c0000000p+0f, 0x1.19999a0000000p-1f, 0x1.828f5c0000000p+0f, simd_float3{0x1.70a3d80000000p-5f, 0x1.eb851e0000000p-7f, 0x1.cac0840000000p-6f}, 0x1.0a3d700000000p-1f, simd_float3{0x1.d2f1aa0000000p-4f, 0x1.7ced920000000p-4f, 0x1.3333340000000p-4f}}},
}};
inline constexpr const Resource<Data>& District = all[0];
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
