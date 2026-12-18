#pragma once
// Compiled GravitySea.orr  8a47bfa480b373a84ddc7040f9e96df9ac33d52041b61023f6e2c29aa93e18ad
#include "Engine/Core/Resource.hpp"
namespace orra::resources::GravitySea {
struct Data {
    float lowerM;
    float upperM;
    float fetchStartM;
    float fetchFullM;
    float fetchLimitM;
    float startMps;
    float stormMps;
    float maxSlopeShare;
    float geometryPitchCm;
};
inline constexpr Uuid schema = Uuid{{0x9f, 0xa9, 0x50, 0x56, 0x4c, 0x60, 0x59, 0xed, 0x87, 0x0e, 0xf3, 0x38, 0xfe, 0x61, 0x7f, 0x05}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0e, 0x34, 0x59, 0x82, 0xd4, 0x3d, 0x43, 0xd2, 0x91, 0x32, 0xed, 0xab, 0xd2, 0x13, 0xaa, 0x3d}}, Data{0x1.eb851e0000000p-2f, 0x1.99999a0000000p+0f, 0x1.4000000000000p+3f, 0x1.c000000000000p+3f, 0x1.f800000000000p+5f, 0x1.0000000000000p+2f, 0x1.0000000000000p+3f, 0x1.6666660000000p-2f, 0x1.8000000000000p+4f}},
}};
inline constexpr const Resource<Data>& Urban = all[0];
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
