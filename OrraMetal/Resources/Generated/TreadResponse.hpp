#pragma once
// Compiled TreadResponse.orr  51d6440d276020d9f06e5927a8f870eec437450f2c3340f86b695ca2c0d080ad
#include "Engine/Core/Resource.hpp"
namespace orra::resources::TreadResponse {
struct Data {
    float stepCm;
    float cutCm;
    float onsetWe;
    float breakupFraction;
    float upShare;
    float rimShare;
    float capillaryScale;
    float minDiameterMm;
};
inline constexpr Uuid schema = Uuid{{0xa0, 0x59, 0x4b, 0x7a, 0xfd, 0x2b, 0x5e, 0x75, 0x9d, 0x86, 0x6f, 0x97, 0x18, 0x69, 0xef, 0x7d}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x3f, 0xbd, 0x7f, 0x38, 0x6d, 0x0b, 0x4e, 0x02, 0x94, 0xfd, 0x35, 0xfc, 0xb1, 0x2a, 0xce, 0x89}}, Data{0x1.0000000000000p-3f, 0x1.6666660000000p+0f, 0x1.1800000000000p+7f, 0x1.47ae140000000p-4f, 0x1.6666660000000p-2f, 0x1.19999a0000000p-1f, 0x1.0000000000000p-1f, 0x1.0000000000000p-2f}},
}};
inline constexpr const Resource<Data>& Welted = all[0];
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
