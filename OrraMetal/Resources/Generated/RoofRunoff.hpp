#pragma once
// Compiled RoofRunoff.orr  ed52d670468c2d7bd7f3d7cb8747ff4f92072ddabdc67f6fd8a250d4a37624fd
#include "Engine/Core/Resource.hpp"
namespace orra::resources::RoofRunoff {
struct Data {
    float captureMm;
    float captureSpreadMm;
    float roughnessN;
    float edgeDiameterMm;
    float wettedDiameterMm;
    float edgeSpread;
    float groupSpacing;
    float recedeRatio;
    float dryingScale;
};
inline constexpr Uuid schema = Uuid{{0x43, 0xeb, 0x35, 0x98, 0x0f, 0xc6, 0x5f, 0x97, 0x87, 0x44, 0xf5, 0x7b, 0x03, 0xde, 0x87, 0xa5}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x49, 0x16, 0xd0, 0x11, 0xb6, 0x3f, 0x4a, 0xf3, 0xa2, 0xcb, 0x7b, 0x05, 0xc0, 0x43, 0x11, 0x54}}, Data{0x1.3333340000000p-2f, 0x1.99999a0000000p-4f, 0x1.99999a0000000p-6f, 0x1.99999a0000000p+0f, 0x1.0e147a0000000p+1f, 0x1.70a3d80000000p-4f, 0x1.c000000000000p+1f, 0x1.99999a0000000p-1f, 0x1.0000000000000p+0f}},
}};
inline constexpr const Resource<Data>& Pitch = all[0];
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
