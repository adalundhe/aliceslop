#pragma once
// Compiled Bird.orr  1e0da1fc12fab11f3e8a2651eb08070f8c1f6f41aafdc7c24b2b69b58d7ae6a4
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Bird {
struct Data {
    float startleCm;
    float watchBandCm;
    float speedLeadSeconds;
    float landingClearCm;
    float feedingSeconds;
    float nightDelaySeconds;
    uint32_t quietSeconds;
};
inline constexpr Uuid schema = Uuid{{0x6f, 0x4e, 0xf6, 0xb9, 0xd5, 0xe6, 0x50, 0xd7, 0xb6, 0xc7, 0x4e, 0xc8, 0xbd, 0x72, 0x97, 0x96}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xd2, 0xaa, 0x17, 0x79, 0x2b, 0x89, 0x4b, 0x51, 0x87, 0x69, 0xe5, 0x3f, 0x80, 0x7a, 0x31, 0xe3}}, Data{0x1.da00000000000p+7f, 0x1.b800000000000p+6f, 0x1.b851ec0000000p-2f, 0x1.0000000000000p+9f, 0x1.7d70a40000000p+0f, 0x1.7333340000000p+0f, 4u}},
}};
inline constexpr const Resource<Data>& RockDove = all[0];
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
