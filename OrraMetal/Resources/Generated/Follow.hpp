#pragma once
// Compiled Follow.orr  b7a0968ec36d00534a3f5b7b200bea4959137d9d4e3694df6bc0a6773c35b215
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Follow {
struct Data {
    float ascent;
    float responsePerSecond;
    float stopCm;
    simd_float3 eyeOffsetCm;
    float sampleSeconds;
};
inline constexpr Uuid schema = Uuid{{0xa0, 0x3f, 0x20, 0x5a, 0xe0, 0x2f, 0x5f, 0xad, 0x83, 0x3d, 0xdc, 0x59, 0x46, 0xf1, 0x8c, 0x9a}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x59, 0xdb, 0x0f, 0xa3, 0x0a, 0x10, 0x44, 0x4a, 0xb2, 0xb8, 0x98, 0x06, 0x30, 0x0c, 0x1e, 0xd4}}, Data{0x1.0000000000000p-1f, 0x1.94959a0000000p+4f, 0x1.a36e2e0000000p-13f, simd_float3{0x1.8a3d700000000p+2f, 0x0.0p+0f, 0x1.35d70a0000000p+7f}, 0x1.47ae140000000p-4f}},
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
