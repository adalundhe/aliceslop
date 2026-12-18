#pragma once
// Compiled Yew.orr  956e0a6a05dd90e8867b20fc3855636596923d641c9e0ce22dbbed19952ccfc5
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Yew {
struct Data {
    float maxBendRadians;
    float inverseGustSpeedSecondsPerMetre;
    float stillAirMps;
};
inline constexpr Uuid schema = Uuid{{0xf5, 0x88, 0xb8, 0xd4, 0xde, 0x2e, 0x56, 0x14, 0x81, 0x25, 0xa4, 0x22, 0x11, 0xef, 0x6a, 0xf7}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0xf1, 0x80, 0x7e, 0x54, 0xa3, 0xbe, 0x40, 0xb8, 0x90, 0x81, 0x65, 0xdf, 0x7c, 0x1b, 0x90, 0xc9}}, Data{0x1.70a3d80000000p-3f, 0x1.c28f5c0000000p-3f, 0x1.a36e2e0000000p-14f}},
    {Uuid{{0xcf, 0x4f, 0xd4, 0x41, 0x17, 0x39, 0x48, 0xf6, 0xbd, 0xc7, 0xc2, 0x27, 0x87, 0x04, 0x94, 0x10}}, Data{0x1.47ae140000000p-3f, 0x1.5c28f60000000p-3f, 0x1.a36e2e0000000p-14f}},
}};
inline constexpr const Resource<Data>& Churchyard = all[0];
inline constexpr const Resource<Data>& StreetPlane = all[1];
inline constexpr std::array<uint16_t, 2> sortedKeys{1, 0};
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
