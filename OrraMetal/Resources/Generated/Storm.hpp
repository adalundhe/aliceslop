#pragma once
// Compiled Storm.orr  c0577c090067cc21d2b92d43bdf3688ac8066cf851a7d09770474b96925c506c
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Storm {
struct Data {
    float gustMps;
    float speedMps;
    float radiusM;
    float soundMps;
    float flashSeconds;
    float rumbleSeconds;
};
inline constexpr Uuid schema = Uuid{{0x1c, 0xbf, 0xd9, 0x76, 0x15, 0x3e, 0x58, 0x88, 0xa5, 0xe6, 0x3a, 0x53, 0x4f, 0x32, 0x18, 0xb0}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x4d, 0x0d, 0x01, 0x39, 0x44, 0x40, 0x4a, 0xd7, 0xb7, 0xb2, 0x82, 0xde, 0x94, 0x81, 0x51, 0xc6}}, Data{0x1.a000000000000p+3f, 0x1.8000000000000p+4f, 0x1.a900000000000p+11f, 0x1.5700000000000p+8f, 0x1.47ae140000000p-3f, 0x1.8000000000000p+2f}},
}};
inline constexpr const Resource<Data>& Estuary = all[0];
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
