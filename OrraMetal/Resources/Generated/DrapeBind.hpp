#pragma once
// Compiled DrapeBind.orr  ec0c4048aa9acf0cc21a24fa7ca698dec58e07c63377808527b19e5f626b8f13
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::DrapeBind {
struct Data {
    simd_float3 originCm;
    simd_float3 collarCm;
    simd_float3 leftArmCm;
    simd_float3 rightArmCm;
    simd_float3 chestCm;
    simd_float3 leftAxisXYZ;
    float leftAxisW;
    simd_float3 rightAxisXYZ;
    float rightAxisW;
};
inline constexpr Uuid schema = Uuid{{0xaa, 0x90, 0xc9, 0xab, 0xa4, 0x00, 0x58, 0x4e, 0x91, 0x5c, 0x15, 0x68, 0xb7, 0x96, 0xa5, 0x70}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x61, 0x8b, 0x8e, 0xab, 0x7a, 0x18, 0x4d, 0xf3, 0xbd, 0x24, 0xcb, 0x0b, 0xf4, 0x32, 0xc4, 0x01}}, Data{simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.2f999a0000000p+7f}, simd_float3{-0x1.29a8580000000p+1f, 0x1.aabf340000000p-1f, 0x1.0cc4bc0000000p+7f}, simd_float3{-0x1.4e20ee0000000p+2f, -0x1.d986980000000p+3f, 0x1.0ee2020000000p+7f}, simd_float3{0x1.17c5040000000p+0f, 0x1.00a7da0000000p+4f, 0x1.118c4e0000000p+7f}, simd_float3{-0x1.944e500000000p-2f, 0x1.425b960000000p+1f, 0x1.d678fa0000000p+6f}, simd_float3{0x1.8a9b400000000p-6f, 0x1.f7109a0000000p-5f, 0x1.4f38620000000p-4f}, 0x1.fd29e20000000p-1f, simd_float3{-0x1.5a68080000000p-3f, -0x1.c1f3c80000000p-4f, 0x1.22dc6e0000000p-4f}, 0x1.f428ae0000000p-1f}},
}};
inline constexpr const Resource<Data>& Night = all[0];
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
