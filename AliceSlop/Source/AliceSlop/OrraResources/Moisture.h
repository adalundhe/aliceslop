#pragma once
// Compiled Moisture.orr  5ebb6fe1fcbb7e029682aa9e0e1b235e2a455aa360060f2de259c0c90a08ab45
#include "OrraResource.h"
namespace orra::resources::Moisture {
struct Data {
    float upperAreaM2;
    float waistAreaM2;
    float middleAreaM2;
    float hemAreaM2;
    float upperCapacityKgM2;
    float skirtCapacityKgM2;
    float upperOuterFraction;
    float skirtOuterFraction;
    float upperExchangePerS;
    float skirtExchangePerS;
    float seamExchangePerS;
    float panelExchangePerS;
    float heldFraction;
    float drainagePerS;
    float activeDrainagePerS;
    float upperCatch;
    float waistCatch;
    float middleCatch;
    float hemCatch;
    float immersedHemKgM2S;
    float firstSplashFraction;
    float downstreamSplashFraction;
    float heatedDryGm2Min;
    float stretchedDryGm2Min;
    float coveredDryGm2Min;
    float exposedDryGm2Min;
    float referenceC;
    float contactC;
    float referenceHumidity;
    float airSpeedCmS;
    float airGain;
    float evaporationScale;
    float legDryGrip;
    float legWetGrip;
    float sceneryDryGrip;
    float sceneryWetGrip;
    float sceneryPeakGrip;
    float sceneryPeakFraction;
};
inline constexpr Uuid schema = Uuid{{0x75, 0x6a, 0x86, 0xe3, 0x44, 0xc4, 0x5a, 0xbf, 0x92, 0xac, 0x46, 0xb9, 0xc7, 0xaf, 0x6a, 0x7a}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x72, 0x07, 0x4f, 0xcd, 0xf7, 0x1e, 0x43, 0xe8, 0xa9, 0x6a, 0x8d, 0x7e, 0x78, 0xf7, 0x2c, 0xc7}}, Data{0x1.5c28f60000000p-1f, 0x1.0a3d700000000p-1f, 0x1.99999a0000000p-1f, 0x1.28f5c20000000p-1f, 0x1.0000000000000p-1f, 0x1.7333340000000p-1f, 0x1.70a3d80000000p-1f, 0x1.51eb860000000p-1f, 0x1.47ae140000000p-2f, 0x1.eb851e0000000p-3f, 0x1.89374c0000000p-7f, 0x1.0a3d700000000p-4f, 0x1.7ae1480000000p-1f, 0x1.1eb8520000000p-1f, 0x1.0000000000000p-1f, 0x1.0000000000000p+0f, 0x1.20ea0e0000000p-1f, 0x1.5b6db60000000p-1f, 0x1.2f8af80000000p-1f, 0x1.7333340000000p+0f, 0x1.570a3e0000000p-1f, 0x1.0a3d700000000p-1f, 0x1.f9999a0000000p+2f, 0x1.5333340000000p+3f, 0x1.19999a0000000p+0f, 0x1.99999a0000000p+0f, 0x1.4000000000000p+4f, 0x1.1800000000000p+5f, 0x1.4ccccc0000000p-1f, 0x1.0e00000000000p+9f, 0x1.e666660000000p-1f, 0x1.e000000000000p+6f, 0x1.70a3d80000000p-2f, 0x1.3851ec0000000p-1f, 0x1.f5c2900000000p-2f, 0x1.28f5c20000000p-1f, 0x1.3851ec0000000p-1f, 0x1.7ae1480000000p-1f}},
}};
inline constexpr const Resource<Data>& LinedDress = all[0];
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
