#pragma once
// Compiled SkyResponse.orr  abda8f55eb6baa14a049d34eb090df46e6141df68526ad52461c9c2edf99bc6e
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::SkyResponse {
struct Data {
    simd_float3 moon;
    simd_float3 lowSun;
    simd_float3 highSun;
    float cloudLoss;
    float wetCover;
    float hazeCover;
    float dayCompensation;
    float zenithCompensation;
    float sampleHeightCm;
};
inline constexpr Uuid schema = Uuid{{0x42, 0x47, 0xbb, 0x63, 0xaa, 0xab, 0x57, 0x7e, 0x95, 0xe9, 0x9f, 0x0a, 0x04, 0x66, 0x17, 0xa3}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x80, 0x82, 0xba, 0xa5, 0xf4, 0x5b, 0x45, 0xf8, 0xb2, 0xc4, 0x56, 0x5d, 0xf0, 0xe5, 0x7d, 0xc6}}, Data{simd_float3{0x1.28f5c20000000p-2f, 0x1.a3d70a0000000p-2f, 0x1.3d70a40000000p-1f}, simd_float3{0x1.770a3e0000000p+1f, 0x1.428f5c0000000p+0f, 0x1.3d70a40000000p-1f}, simd_float3{0x1.88f5c20000000p+2f, 0x1.60a3d80000000p+2f, 0x1.33d70a0000000p+2f}, 0x1.9eb8520000000p-1f, 0x1.ae147a0000000p-1f, 0x1.1eb8520000000p-1f, 0x1.99999a0000000p+0f, 0x1.99999a0000000p-1f, 0x1.2c00000000000p+7f}},
}};
inline constexpr const Resource<Data>& Exterior = all[0];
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
