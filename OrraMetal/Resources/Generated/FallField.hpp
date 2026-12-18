#pragma once
// Compiled FallField.orr  796bb9fffc451fe4fbc47cb6efa97a11a3f9cdfd14305b63d9e32a654f968b95
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FallField {
struct Data {
    float sideM;
    float waterPerSecond;
    float icePerSecond;
    float snowPerSecond;
    float minimumRadiusMm;
    float maximumRadiusMm;
    float sampleSeconds;
    float pixelMinRadius;
};
inline constexpr Uuid schema = Uuid{{0x2e, 0xb0, 0xaa, 0xde, 0x12, 0xd5, 0x55, 0x34, 0xae, 0x57, 0xc7, 0x01, 0xdb, 0xba, 0x51, 0x77}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xf6, 0x62, 0xc0, 0x0f, 0xb9, 0xd8, 0x45, 0x15, 0xa0, 0x51, 0xb3, 0x45, 0x9a, 0x71, 0x64, 0xba}}, Data{0x1.b000000000000p+3f, 0x1.c200000000000p+10f, 0x1.4000000000000p+9f, 0x1.b800000000000p+7f, 0x1.3d70a40000000p-1f, 0x1.d70a3e0000000p+0f, 0x1.1111120000000p-7f, 0x1.4ccccc0000000p-1f}},
}};
inline constexpr const Resource<Data>& Shower = all[0];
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
