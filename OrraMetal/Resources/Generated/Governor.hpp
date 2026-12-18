#pragma once
// Compiled Governor.orr  d3d12c21c50367ee5f31ee1a639e4ee84dfb44fcde3e7f0f82029981161091c0
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Governor {
struct Data {
    float serviceAgeHours;
    float holdMps;
    float upperMps;
    float sag;
    uint32_t stormStep;
    float shelter;
};
inline constexpr Uuid schema = Uuid{{0x63, 0xce, 0x24, 0xd9, 0x83, 0x05, 0x50, 0x41, 0xab, 0xb0, 0xbc, 0x69, 0xbf, 0x43, 0xa5, 0xef}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x5b, 0x57, 0x87, 0xdc, 0xf1, 0xe3, 0x44, 0x20, 0x8e, 0x39, 0x79, 0x23, 0x89, 0xa7, 0x46, 0x89}}, Data{0x1.1300000000000p+9f, 0x1.0666660000000p+2f, 0x1.f000000000000p+3f, 0x1.b851ec0000000p-2f, 17u, 0x1.47ae140000000p-4f}},
}};
inline constexpr const Resource<Data>& Warden = all[0];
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
