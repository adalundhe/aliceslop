#pragma once
// Compiled Lighter.orr  d8f7d74d93a0540bd34367e6762b0f5f53f24232c7e1f5f67b9b2c48e2088f79
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Lighter {
struct Data {
    float wellLengthCm;
    float wellBeamCm;
    float railCm;
    float coamingCm;
    float sheerMinCm;
    float sheerMaxCm;
    simd_float3 wale;
    simd_float3 tar;
    simd_float3 tidePaint;
    simd_float3 bright;
};
inline constexpr Uuid schema = Uuid{{0x69, 0x8d, 0xf0, 0x43, 0x75, 0x73, 0x5f, 0xbc, 0xae, 0xfb, 0x48, 0x48, 0x15, 0xc4, 0x2c, 0xb0}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xfe, 0x89, 0x34, 0xfa, 0x86, 0x7d, 0x46, 0xda, 0x92, 0xd2, 0xbb, 0xd3, 0x45, 0xe0, 0x80, 0x63}}, Data{0x1.2280000000000p+9f, 0x1.5c00000000000p+8f, 0x1.5000000000000p+3f, 0x1.0000000000000p+5f, 0x1.b000000000000p+4f, 0x1.5000000000000p+5f, simd_float3{0x1.24dd300000000p-3f, 0x1.126e980000000p-4f, 0x1.a9fbe80000000p-6f}, simd_float3{0x1.26e9780000000p-5f, 0x1.78d4fe0000000p-6f, 0x1.374bc60000000p-6f}, simd_float3{0x1.0624de0000000p-4f, 0x1.60418a0000000p-4f, 0x1.26e9780000000p-4f}, simd_float3{0x1.3851ec0000000p-2f, 0x1.60418a0000000p-3f, 0x1.6872b00000000p-4f}}},
}};
inline constexpr const Resource<Data>& Hulk = all[0];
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
