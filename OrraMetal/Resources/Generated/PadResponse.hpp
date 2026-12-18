#pragma once
// Compiled PadResponse.orr  3e6cdbce72fed1cc7fa520107262a63cc9cc02c2617fd8fb0c4487cb78f0276f
#include "Engine/Core/Resource.hpp"
namespace orra::resources::PadResponse {
struct Data {
    float lowerShare;
    float maxRadiusMm;
    float frontDepthMm;
    float edgeWidthMm;
    float bodyHeightMm;
    float innerMm;
    float outerMm;
    float fullPress;
    float cornerPress;
    float softRangeMm;
    float clearanceMm;
    float edgeClearanceMm;
    float engagement;
    float padSlope;
    float curvatureMm;
    float cornerSlope;
};
inline constexpr Uuid schema = Uuid{{0xac, 0x47, 0x04, 0x6c, 0x74, 0x1f, 0x58, 0x25, 0xa5, 0x42, 0x70, 0x9c, 0x91, 0x4d, 0xd6, 0x02}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xcf, 0xe5, 0x7c, 0x9d, 0x6b, 0xbc, 0x45, 0x23, 0x84, 0xe7, 0x94, 0x12, 0x6e, 0xe4, 0x54, 0x9e}}, Data{0x1.46a7f00000000p-1f, 0x1.5000000000000p+4f, 0x1.c000000000000p+1f, 0x1.0000000000000p-2f, 0x1.e666660000000p+1f, 0x1.0000000000000p+3f, 0x1.4000000000000p+4f, 0x1.28f5c20000000p-1f, 0x1.7ae1480000000p-2f, 0x1.5810620000000p-5f, 0x1.26e9780000000p-5f, 0x1.a1cac00000000p-4f, 0x1.ba5e360000000p-5f, 0x1.147ae20000000p-2f, 0x1.ae147a0000000p-4f, 0x1.6147ae0000000p-2f}},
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
