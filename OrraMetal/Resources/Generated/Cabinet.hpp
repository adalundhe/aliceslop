#pragma once
// Compiled Cabinet.orr  0bffd6f5197149130e93e1edea2b3c045caeb6df3c2f56d948cacceba5c53639
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Cabinet {
struct Data {
    float bayCm;
    float endCm;
    float eavesCm;
    float ridgeCm;
    simd_float3 shingle;
    simd_float3 casing;
    simd_float3 lozenge;
    simd_float3 galvanized;
    simd_float3 stove;
    simd_float3 passage;
    simd_float3 planks;
    simd_float3 sash;
    simd_float3 decay;
};
inline constexpr Uuid schema = Uuid{{0x80, 0xe7, 0x8c, 0x19, 0x43, 0x17, 0x5e, 0x9a, 0xa6, 0x3b, 0xff, 0x7d, 0xf6, 0x50, 0x84, 0x3d}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x9b, 0x2f, 0x0d, 0x1a, 0xe9, 0x04, 0x47, 0x69, 0xba, 0x2c, 0x2a, 0x8b, 0x9a, 0xbb, 0x51, 0x02}}, Data{0x1.a000000000000p+6f, 0x1.4000000000000p+6f, 0x1.0900000000000p+8f, 0x1.7100000000000p+8f, simd_float3{0x1.020c4a0000000p-3f, 0x1.645a1c0000000p-4f, 0x1.ba5e360000000p-5f}, simd_float3{0x1.78d4fe0000000p-6f, 0x1.c28f5c0000000p-5f, 0x1.47ae140000000p-5f}, simd_float3{0x1.8f5c280000000p-2f, 0x1.2f1aa00000000p-2f, 0x1.147ae20000000p-3f}, simd_float3{0x1.b851ec0000000p-3f, 0x1.b439580000000p-3f, 0x1.8d4fe00000000p-3f}, simd_float3{0x1.16872c0000000p-5f, 0x1.a9fbe80000000p-6f, 0x1.89374c0000000p-6f}, simd_float3{0x1.3f7cee0000000p-4f, 0x1.0624de0000000p-4f, 0x1.a9fbe80000000p-5f}, simd_float3{0x1.0624de0000000p-5f, 0x1.0a3d700000000p-3f, 0x1.5810620000000p-4f}, simd_float3{0x1.1581060000000p-2f, 0x1.e978d40000000p-3f, 0x1.3d70a40000000p-3f}, simd_float3{0x1.3d70a40000000p-3f, 0x1.3333340000000p-4f, 0x1.60418a0000000p-5f}}},
}};
inline constexpr const Resource<Data>& NightFerry = all[0];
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
