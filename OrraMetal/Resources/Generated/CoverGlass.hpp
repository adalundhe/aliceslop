#pragma once
// Compiled CoverGlass.orr  5b807b54b5947e046b9a53034e68f1beb01a97c453c578b8294629ad8e7da8f9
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
inline constexpr Uuid schema = Uuid{{0xc4, 0x6f, 0x7d, 0x99, 0x4e, 0xa1, 0x54, 0x11, 0xab, 0xf5, 0x51, 0x5e, 0x7e, 0xdd, 0xb8, 0x21}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0d, 0x39, 0xb2, 0xbd, 0x4a, 0xc8, 0x43, 0x64, 0xa0, 0x3d, 0x8c, 0x87, 0x68, 0x87, 0xa2, 0x5e}}, Data{0x1.5800000000000p+5f, 0x1.f000000000000p+5f, 0x1.2000000000000p+4f, 0x1.54cccc0000000p+5f, 0x1.8266660000000p+4f, 0x1.47ae140000000p-3f, 0x1.e000000000000p+4f, 0x1.0e00000000000p+4f, 0x1.9435e60000000p+2f, 0x1.b851ec0000000p-2f, 0x1.7ad45c0000000p-17f, 0x1.b800000000000p+5f, 0x1.7000000000000p+5f, 0x1.22d0e60000000p-4f, 0x1.26e9780000000p-4f, 0x1.e258500000000p-11f, 0x1.4c00000000000p+8f, 0x1.51eb860000000p+0f, 0x1.6872b00000000p-6f, 0x1.fbe76c0000000p-5f}},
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
