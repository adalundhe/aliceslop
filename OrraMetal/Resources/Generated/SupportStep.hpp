#pragma once
// Compiled SupportStep.orr  504d4236aa73c3abca5e7b0e7972ccb400adb9de2e1dd3d55683b879cfa91315
#include "Engine/Core/Resource.hpp"
namespace orra::resources::SupportStep {
struct Data {
    float beginBreadth;
    float fullBreadth;
    float openBreadth;
    float wideBreadth;
    float compactBackCm;
    float broadBackCm;
    float overheadBackCm;
    float sideCm;
    float crossingCm;
    float overheadSideCm;
    float compactTurnDeg;
    float broadTurnDeg;
    float overheadTurnDeg;
    float compactSeatCm;
    float broadSeatCm;
};
inline constexpr Uuid schema = Uuid{{0x90, 0x0d, 0x10, 0x47, 0x7d, 0xe8, 0x57, 0xf8, 0xa7, 0x9b, 0xca, 0x7f, 0xaa, 0xaf, 0xa4, 0x79}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x18, 0x8d, 0xff, 0x60, 0xcb, 0x5f, 0x4d, 0xef, 0x84, 0x10, 0x2b, 0x09, 0x13, 0xbf, 0x91, 0xc5}}, Data{0x1.99999a0000000p-3f, 0x1.0000000000000p-1f, 0x1.19999a0000000p-1f, 0x1.8000000000000p-1f, 0x1.a800000000000p+5f, 0x1.6000000000000p+5f, 0x1.4000000000000p+5f, 0x1.8000000000000p+3f, 0x1.a000000000000p+3f, 0x1.8000000000000p+4f, 0x1.0000000000000p+3f, 0x1.1000000000000p+4f, 0x1.c000000000000p+3f, 0x1.29999a0000000p+4f, 0x1.01999a0000000p+4f}},
}};
inline constexpr const Resource<Data>& Nell = all[0];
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
