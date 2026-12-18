#pragma once
// Compiled Adaptation.orr  c6de1bb150172ad302d802fa98011fbb27b67ce84fea40a18ded889ef9f7d37a
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Adaptation {
struct Data {
    float delaySeconds;
    float constrictPerSecond;
    float dilatePerSecond;
    float moonGain;
    float daylightGain;
    float diffuse;
    float shaded;
    float minScale;
    float maxScale;
    float localGain;
    float minimumDelta;
};
inline constexpr Uuid schema = Uuid{{0xdc, 0xbc, 0x62, 0x55, 0x23, 0x23, 0x5f, 0xf6, 0xaa, 0x3f, 0x2a, 0xf2, 0xcc, 0x4d, 0xa6, 0x20}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x3b, 0x4b, 0xf9, 0x0d, 0x4d, 0xa2, 0x44, 0x49, 0x98, 0x06, 0xe4, 0xef, 0xbe, 0x59, 0x54, 0xa7}}, Data{0x1.7777720000000p-3f, 0x1.dae1480000000p+1f, 0x1.a3d70a0000000p-1f, 0x1.6872b00000000p-6f, 0x1.3d70a40000000p-2f, 0x1.6666660000000p-1f, 0x1.eb851e0000000p-4f, 0x1.851eb80000000p-1f, 0x1.3ae1480000000p+0f, 0x1.ae147a0000000p-3f, 0x1.3a92a40000000p-11f}},
}};
inline constexpr const Resource<Data>& Hazel = all[0];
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
