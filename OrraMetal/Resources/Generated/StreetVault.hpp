#pragma once
// Compiled StreetVault.orr  1ede36b6ea502a5a2a662138df85c2bd2b15fa3d0d9deba2ad799950eb12b399
#include "Engine/Core/Resource.hpp"
namespace orra::resources::StreetVault {
struct Data {
    float chamberAreaM2;
    float perimeterM;
    float neckAreaM2;
    float depthM;
    float collarM;
    float spillAboveBedM;
    float widthM;
    float heightM;
    float coefficient;
    float permeabilityM2;
    float bedPathM;
    float floorFraction;
    float wallFraction;
};
inline constexpr Uuid schema = Uuid{{0x48, 0x86, 0xf9, 0x27, 0xeb, 0x06, 0x53, 0x11, 0xb9, 0x64, 0xb9, 0x2f, 0x8e, 0x1d, 0xa8, 0x0c}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xbf, 0xd3, 0x3a, 0x32, 0xe1, 0x59, 0x42, 0x37, 0xbf, 0xf6, 0x6a, 0xec, 0x65, 0x10, 0x32, 0x81}}, Data{0x1.47ae140000000p-2f, 0x1.3333340000000p+1f, 0x1.1b1d920000000p-3f, 0x1.e666660000000p-1f, 0x1.3333340000000p-3f, 0x1.99999a0000000p-2f, 0x1.99999a0000000p-4f, 0x1.99999a0000000p-4f, 0x1.3d70a40000000p-1f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f}},
}};
inline constexpr const Resource<Data>& IronGully = all[0];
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
