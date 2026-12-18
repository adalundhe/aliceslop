#pragma once
// Compiled Came.orr  c831a22f7b75f85aea2e2e2fb2be26f0f554ee42f86b28852141c876c337e96a
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Came {
struct Data {
    float beadCm;
    float dropCm;
    float vergeCm;
    simd_float3 flint;
    simd_float3 silver;
    simd_float3 ruby;
    simd_float3 cobalt;
    simd_float3 vine;
    simd_float3 solder;
};
inline constexpr Uuid schema = Uuid{{0x93, 0x7a, 0x6a, 0x53, 0xee, 0x09, 0x56, 0x97, 0xbe, 0x8e, 0x9f, 0x8a, 0x69, 0x60, 0xba, 0xf5}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xcb, 0x55, 0x86, 0x52, 0xb0, 0xf7, 0x45, 0x02, 0x90, 0xbc, 0xa1, 0x9e, 0x85, 0x13, 0xbc, 0x56}}, Data{0x1.a8f5c20000000p-1f, 0x1.47ae140000000p-2f, 0x1.1eb8520000000p+0f, simd_float3{0x1.70a3d80000000p-1f, 0x1.4ccccc0000000p-1f, 0x1.e147ae0000000p-2f}, simd_float3{0x1.eb851e0000000p-1f, 0x1.3851ec0000000p-1f, 0x1.147ae20000000p-3f}, simd_float3{0x1.147ae20000000p-1f, 0x1.60418a0000000p-5f, 0x1.16872c0000000p-5f}, simd_float3{0x1.374bc60000000p-5f, 0x1.16872c0000000p-3f, 0x1.051eb80000000p-1f}, simd_float3{0x1.3f7cee0000000p-4f, 0x1.28f5c20000000p-2f, 0x1.74bc6a0000000p-3f}, simd_float3{0x1.0a3d700000000p-3f, 0x1.0624de0000000p-3f, 0x1.e353f80000000p-4f}}},
}};
inline constexpr const Resource<Data>& Vesper = all[0];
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
