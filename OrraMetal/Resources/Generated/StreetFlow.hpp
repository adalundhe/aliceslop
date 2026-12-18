#pragma once
// Compiled StreetFlow.orr  55c9d67380e95af8ec50016c32bd6561acbff0f7e03dc12992f7480833ddb280
#include "Engine/Core/Resource.hpp"
namespace orra::resources::StreetFlow {
struct Data {
    float roughnessN;
    float sedimentN;
    float baseRetentionMm;
    float porousRetentionMm;
    float saturationMm;
    float initialSupplySeconds;
    float maximumDepthMm;
    float weirDischarge;
    float orificeDischarge;
    float dryingScale;
    float squeezeLoadFraction;
};
inline constexpr Uuid schema = Uuid{{0xd5, 0xfe, 0x2a, 0x3f, 0x9e, 0x7c, 0x57, 0xb7, 0xb4, 0x54, 0x23, 0xec, 0xba, 0xbf, 0x70, 0x9f}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0b, 0xd2, 0x88, 0xd7, 0x98, 0x8f, 0x45, 0xc6, 0x83, 0x80, 0x1b, 0xaa, 0xfb, 0xf5, 0x33, 0xe7}}, Data{0x1.cac0840000000p-7f, 0x1.0624de0000000p-9f, 0x1.1eb8520000000p-4f, 0x1.51eb860000000p-2f, 0x1.1eb8520000000p-3f, 0x1.f000000000000p+4f, 0x1.9000000000000p+5f, 0x1.7ae1480000000p-2f, 0x1.570a3e0000000p-1f, 0x1.0000000000000p+0f, 0x1.47ae140000000p-7f}},
}};
inline constexpr const Resource<Data>& Setts = all[0];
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
