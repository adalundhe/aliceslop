#pragma once
// Compiled CoverGlass.orr  992ef1413cd47a843ba13ff97bd92b1a7ca6906443819c1d1c559b8819eb819e
#include "Resource.hpp"
namespace orra::resources::CoverGlass {
struct Data {
    float outerMm;
    float distanceMm;
    float advancingDeg;
    float recedingDeg;
    float retention;
    float tensionNm;
    float viscosityPaS;
    float drag;
    float capSpread;
    float retainedVelocity;
    float shakeSeconds;
};
inline constexpr Uuid schema = Uuid{{0x91, 0xfd, 0x56, 0x87, 0xcb, 0xbf, 0x57, 0xf0, 0x94, 0x69, 0x79, 0xd4, 0x69, 0xb9, 0xc9, 0x40}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0d, 0x39, 0xb2, 0xbd, 0x4a, 0xc8, 0x43, 0x64, 0xa0, 0x3d, 0x8c, 0x87, 0x68, 0x87, 0xa2, 0x5e}}, Data{0x1.5800000000000p+5f, 0x1.f000000000000p+5f, 0x1.e800000000000p+6f, 0x1.b800000000000p+6f, 0x1.2e147a0000000p-1f, 0x1.26e9780000000p-4f, 0x1.e258500000000p-11f, 0x1.f800000000000p+5f, 0x1.51eb860000000p+0f, 0x1.6872b00000000p-6f, 0x1.fbe76c0000000p-5f}},
}};
inline constexpr const Resource<Data>& ClearFilter = all[0];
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
