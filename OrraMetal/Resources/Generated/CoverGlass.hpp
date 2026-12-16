#pragma once
// Compiled CoverGlass.orr  8c1cbfd31ad5e8a8e455ae48aee78f0887a9c3673de735cf0e49e38bc68b533a
#include "Resource.hpp"
namespace orra::resources::CoverGlass {
struct Data {
    float outerMm;
    float distanceMm;
    float hoodMm;
    float hoodHalfWidthMm;
    float hoodHalfHeightMm;
    float coverPupilMm;
    float clearHalfWidthMm;
    float clearHalfHeightMm;
    float recoverySeconds;
    float intervalVariation;
    float seatingImpulseNs;
    float halfPassMm3;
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
inline constexpr Uuid schema = Uuid{{0xac, 0xa0, 0xe0, 0x88, 0xa7, 0xa9, 0x5d, 0x5f, 0xaf, 0x48, 0x12, 0xfe, 0x8d, 0x14, 0x5a, 0xcc}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0d, 0x39, 0xb2, 0xbd, 0x4a, 0xc8, 0x43, 0x64, 0xa0, 0x3d, 0x8c, 0x87, 0x68, 0x87, 0xa2, 0x5e}}, Data{0x1.5800000000000p+5f, 0x1.1800000000000p+6f, 0x1.0000000000000p+3f, 0x1.54cccc0000000p+5f, 0x1.8266660000000p+4f, 0x1.3333340000000p-4f, 0x1.f800000000000p+4f, 0x1.1b80000000000p+4f, 0x1.028f5c0000000p+1f, 0x1.0a3d700000000p-1f, 0x1.ad7f2a0000000p-21f, 0x1.c28f5c0000000p-2f, 0x1.b800000000000p+5f, 0x1.7000000000000p+5f, 0x1.22d0e60000000p-4f, 0x1.26e9780000000p-4f, 0x1.e258500000000p-11f, 0x1.4c00000000000p+8f, 0x1.51eb860000000p+0f, 0x1.6872b00000000p-6f, 0x1.fbe76c0000000p-5f}},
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
