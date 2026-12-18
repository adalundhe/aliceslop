#pragma once
// Compiled StreetGrate.orr  4ea7703936e458845b4b0ad72e523a4a9a1623ae623e3d8bd967e6c02f928032
#include "Engine/Core/Resource.hpp"
namespace orra::resources::StreetGrate {
struct Data {
    float spanCm;
    float depthCm;
    float spineCm;
    float lipCm;
    float footCm;
    float crownCm;
    float sweepCm;
    uint32_t ribsPerBank;
};
inline constexpr Uuid schema = Uuid{{0x84, 0xb1, 0xb1, 0x34, 0x58, 0x12, 0x5b, 0x1b, 0x8b, 0xfb, 0xd4, 0x8f, 0x29, 0x2f, 0x23, 0x18}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x61, 0x2d, 0x38, 0x0a, 0xec, 0x12, 0x4b, 0x97, 0xa2, 0x50, 0x02, 0x1c, 0xe3, 0xab, 0x47, 0x7d}}, Data{0x1.4000000000000p+6f, 0x1.4000000000000p+5f, 0x1.0000000000000p+2f, 0x0.0p+0f, 0x1.4ccccc0000000p+2f, 0x1.7333340000000p+1f, 0x1.0000000000000p+2f, 8u}},
}};
inline constexpr const Resource<Data>& TwinBank = all[0];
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
