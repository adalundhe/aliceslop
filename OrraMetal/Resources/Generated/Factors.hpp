#pragma once
// Compiled Factors.orr  61fd6f574fc0edd29f84059be190573c9ba565c2f337a00a3f3a1ee1850d8af0
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Factors {
struct Data {
    simd_float3 blue;
    simd_float3 stone;
    simd_float3 clay;
    simd_float3 board;
    simd_float3 rust;
    simd_float3 pitch;
    float spring;
    float radius;
    float ring;
    float yard;
    float lift;
};
inline constexpr Uuid schema = Uuid{{0x3f, 0x09, 0x51, 0xb6, 0x86, 0x59, 0x55, 0x09, 0xb9, 0x87, 0x1f, 0x44, 0xa7, 0xa1, 0xb1, 0x69}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x20, 0x25, 0xbe, 0xb5, 0xc7, 0xe7, 0x41, 0xcc, 0xaa, 0x86, 0x95, 0xe7, 0xe8, 0x9e, 0x10, 0x40}}, Data{simd_float3{0x1.8106240000000p-5f, 0x1.ba5e360000000p-5f, 0x1.22d0e60000000p-4f}, simd_float3{0x1.20c49c0000000p-2f, 0x1.f7ceda0000000p-3f, 0x1.8d4fe00000000p-3f}, simd_float3{0x1.b851ec0000000p-3f, 0x1.47ae140000000p-4f, 0x1.8106240000000p-5f}, simd_float3{0x1.ac08320000000p-3f, 0x1.9581060000000p-3f, 0x1.26e9780000000p-3f}, simd_float3{0x1.8d4fe00000000p-3f, 0x1.1eb8520000000p-4f, 0x1.16872c0000000p-5f}, simd_float3{0x1.0624de0000000p-6f, 0x1.cac0840000000p-7f, 0x1.26e9780000000p-6f}, 0x1.c800000000000p+7f, 0x1.6c00000000000p+6f, 0x1.2000000000000p+4f, 0x1.6d00000000000p+8f, 0x1.1000000000000p+6f}},
}};
inline constexpr const Resource<Data>& Canal = all[0];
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
