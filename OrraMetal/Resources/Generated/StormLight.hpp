#pragma once
// Compiled StormLight.orr  c1c54c1028ac429ea0e9500145e05f2c1b167272aacdd1dc5f3c783ac263cb48
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::StormLight {
struct Data {
    simd_float3 incident;
    float cloudReturn;
    float mistReturn;
    float radiantHeight;
    float channelWidthCm;
    float haloWidthCm;
    float channelPeak;
    float haloPeak;
    float fracture;
    float forkGain;
};
inline constexpr Uuid schema = Uuid{{0x41, 0x7c, 0x07, 0x22, 0x14, 0xc8, 0x59, 0xb6, 0xb6, 0x84, 0xb3, 0x9b, 0x5f, 0x46, 0xde, 0xe7}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xa5, 0x6d, 0xbc, 0xf3, 0xb4, 0x27, 0x4d, 0x8e, 0x93, 0x35, 0xc3, 0x0d, 0x5f, 0x87, 0x91, 0x95}}, Data{simd_float3{0x1.4f5c280000000p+1f, 0x1.b0a3d80000000p+1f, 0x1.347ae20000000p+2f}, 0x1.851eb80000000p-3f, 0x1.147ae20000000p-2f, 0x1.5c28f60000000p-2f, 0x1.3000000000000p+3f, 0x1.2c00000000000p+8f, 0x1.5000000000000p+5f, 0x1.4ccccc0000000p+0f, 0x1.ae147a0000000p-4f, 0x1.70a3d80000000p-2f}},
}};
inline constexpr const Resource<Data>& CloudToGround = all[0];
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
