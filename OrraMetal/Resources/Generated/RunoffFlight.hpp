#pragma once
// Compiled RunoffFlight.orr  1ce9f3b990ae7f516f28d9635d29ebc1c8db0e9c7e5e373f5f48fa38133a00ac
#include "Engine/Core/Resource.hpp"
namespace orra::resources::RunoffFlight {
struct Data {
    float minimumSeed;
    float maximumSeed;
    float gasWeBreak;
    float secondaryRatio;
    float secondaryReturn;
    float sprayRatio;
    float maxNormalShare;
    float onsetWe;
    float saturationWe;
    float retireAfterS;
    float lowCm;
    float districtRadiusCm;
    float ejectRadiusRatio;
};
inline constexpr Uuid schema = Uuid{{0x77, 0x61, 0x25, 0x26, 0x76, 0x5e, 0x53, 0xd6, 0xa1, 0xec, 0xef, 0x83, 0x84, 0x17, 0xf9, 0x18}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xd0, 0x36, 0xbf, 0x87, 0x7d, 0x59, 0x44, 0x9c, 0x90, 0xb4, 0x3c, 0xf6, 0x70, 0x52, 0x12, 0xdf}}, Data{0x1.0624de0000000p-8f, 0x1.1eb8520000000p-5f, 0x1.8000000000000p+3f, 0x1.1eb8520000000p-5f, 0x1.0624de0000000p-7f, 0x1.70a3d80000000p-3f, 0x1.6666660000000p-2f, 0x1.4000000000000p+5f, 0x1.a400000000000p+8f, 0x1.8000000000000p+4f, -0x1.c200000000000p+10f, 0x1.9000000000000p+13f, 0x1.1eb8520000000p-2f}},
}};
inline constexpr const Resource<Data>& Fresh = all[0];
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
