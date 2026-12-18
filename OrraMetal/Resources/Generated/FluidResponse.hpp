#pragma once
// Compiled FluidResponse.orr  418e60a97b4cfad24a5eb2c718a7ed9ac9caeebbf1d3c99ca195e56e3f3b0212
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FluidResponse {
struct Data {
    float viscosityPaS;
    float tensionNm;
    float bulkDecayPerS;
    float detailDecayPerS;
    float retentionDepthM;
    float boxSpinDecayPerS;
    float boxSpinGain;
    float foamLifetimeS;
    float foamThresholdPerS;
    float foamGain;
    float foamDepthM;
    float minimumWavelengthCm;
    float maximumWavelengthCm;
    float amplitudePerWavelength;
    float amplitudePerDepth;
    float tangentialImpact;
    float windShortestM;
    float windLongestM;
    float windOnsetMps;
    float windFullMps;
    float frictionVelocityRatio;
    float windGrowth;
    float windMixPerS;
    float windSlopePerMps;
    float windSlopeLimit;
    float windFetchM;
    float bankFeatherM;
    float filmReferenceM;
    float residualDensityKgM3;
    float sheetSpeedRatio;
    float sheetRadiusRatio;
    float sprayWorkFraction;
    float sprayMassFraction;
    float spraySizeRatio;
    float sprayMinRadiusCm;
    float sprayMaxRadiusCm;
    float sprayYield;
    float sprayTangentRatio;
    float sprayMinVertical;
    float rainWaveRadM;
    float rainHalfWidthCm;
    float rainReferenceMm;
    float rainWorkRatio;
    float rainDecayPerS;
    float rainTrackedShare;
    float rainSlopeLimit;
};
inline constexpr Uuid schema = Uuid{{0x2a, 0x5a, 0xcc, 0x74, 0xd0, 0x09, 0x55, 0xaa, 0x80, 0x23, 0xc1, 0x1c, 0x5a, 0x55, 0x6e, 0xae}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xa8, 0x9f, 0x00, 0x1c, 0xf1, 0x33, 0x4c, 0x8b, 0x85, 0x85, 0x8c, 0x76, 0x0e, 0xb8, 0x0f, 0xd4}}, Data{0x1.06903c0000000p-10f, 0x1.29f16c0000000p-4f, 0x1.4ccccc0000000p-1f, 0x1.c000000000000p+0f, 0x1.47ae140000000p-8f, 0x1.4000000000000p+0f, 0x1.47ae140000000p-4f, 0x1.d5cb640000000p-2f, 0x1.eb851e0000000p-2f, 0x1.0000000000000p+1f, 0x1.99999a0000000p-6f, 0x1.4000000000000p+1f, 0x1.6000000000000p+3f, 0x1.70a3d80000000p-5f, 0x1.6666660000000p-2f, 0x1.6666660000000p-2f, 0x1.ba5e360000000p-6f, 0x1.3f7cee0000000p-2f, 0x1.8000000000000p+0f, 0x1.b333340000000p+1f, 0x1.374bc60000000p-5f, 0x1.47ae140000000p-5f, 0x1.47ae140000000p-3f, 0x1.4f8b580000000p-8f, 0x1.cac0840000000p-6f, 0x1.cccccc0000000p+0f, 0x1.19999a0000000p-1f, 0x1.81e0400000000p-14f, 0x1.f400000000000p+9f, 0x1.0000000000000p-2f, 0x1.1eb8520000000p-3f, 0x1.99999a0000000p-6f, 0x1.47ae140000000p-6f, 0x1.d70a3e0000000p-3f, 0x1.cac0840000000p-6f, 0x1.eb851e0000000p-3f, 0x1.99999a0000000p-6f, 0x1.6666660000000p-2f, 0x1.4ccccc0000000p-1f, 0x1.9000000000000p+7f, 0x1.8000000000000p+1f, 0x1.6666660000000p+1f, 0x1.47ae140000000p-6f, 0x1.cccccc0000000p-1f, 0x1.47ae140000000p-7f, 0x1.99999a0000000p-7f}},
}};
inline constexpr const Resource<Data>& QuayWater = all[0];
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
