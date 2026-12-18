#pragma once
// Compiled Awning.orr  336194fe0a0112afd019d700f52c540c0796262d47048a30d802c5215a14fe07
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Awning {
struct Data {
    float tongueMinCm;
    float tongueMaxCm;
    float dropMinCm;
    float dropMaxCm;
    float beadCm;
    float biasCm;
    simd_float3 faded;
    simd_float3 dye;
    simd_float3 braid;
};
inline constexpr Uuid schema = Uuid{{0x47, 0xf3, 0xa0, 0xa4, 0x0c, 0xf6, 0x57, 0x70, 0x80, 0x07, 0xe2, 0x71, 0x9c, 0xd8, 0x65, 0x4f}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x9c, 0xe8, 0x0c, 0xa3, 0x86, 0x83, 0x4c, 0x24, 0xa1, 0x34, 0x0c, 0xb6, 0xad, 0x72, 0xb6, 0x8d}}, Data{0x1.2000000000000p+3f, 0x1.3000000000000p+4f, 0x1.cc00000000000p+5f, 0x1.0a00000000000p+6f, 0x1.5c28f60000000p-1f, 0x1.3333340000000p+1f, simd_float3{0x1.872b020000000p-3f, 0x1.8106240000000p-5f, 0x1.0624de0000000p-5f}, simd_float3{0x1.99999a0000000p-4f, 0x1.5810620000000p-6f, 0x1.0624de0000000p-5f}, simd_float3{0x1.b851ec0000000p-2f, 0x1.072b020000000p-2f, 0x1.78d4fe0000000p-4f}}},
}};
inline constexpr const Resource<Data>& OiledDuck = all[0];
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
