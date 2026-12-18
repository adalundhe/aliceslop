#pragma once
// Compiled LipStriae.orr  a95b8a6624183d405fa222678ec09258e8fcb57639aee201cd17ebc48ed13697
#include "Engine/Core/Resource.hpp"
namespace orra::resources::LipStriae {
struct Data {
    float responseScale;
    float residualMm;
    float outwardMm;
    float fullMm;
    float firstMarginMm;
    float fullMarginMm;
    float taperMm;
    uint32_t passes;
    uint32_t sourceCrc;
    uint32_t assetCrc;
    uint32_t points;
    uint32_t upperPasses;
    float upperResponseScale;
    float upperResidualMm;
    float upperThresholdMm;
    float gaugeRadiusMm;
    float responseLimit;
    float strainGain;
};
inline constexpr Uuid schema = Uuid{{0xa8, 0xba, 0x34, 0x1b, 0xd5, 0x9a, 0x5c, 0x7f, 0xae, 0x05, 0x04, 0x30, 0x60, 0x5b, 0x37, 0x2d}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x77, 0x3c, 0x1f, 0x18, 0xda, 0xf9, 0x4d, 0xda, 0x93, 0xd6, 0xd4, 0x37, 0x2c, 0x75, 0x1e, 0x3c}}, Data{0x1.ae147a0000000p-4f, 0x1.ba5e360000000p-6f, 0x1.4ccccc0000000p+0f, 0x1.4ccccc0000000p+1f, 0x1.99999a0000000p-1f, 0x1.99999a0000000p+0f, 0x1.0ccccc0000000p+1f, 4u, 3462577751u, 1442106632u, 17969u, 16u, 0x1.10624e0000000p-3f, 0x1.0624de0000000p-8f, 0x1.bda5120000000p-10f, 0x1.3d70a40000000p-1f, 0x1.3333340000000p-2f, 0x1.4000000000000p+0f}},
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
