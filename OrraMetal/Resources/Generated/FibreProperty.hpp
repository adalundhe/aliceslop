#pragma once
// Compiled FibreProperty.orr  983f4ab3b38e6c1fc2869d999e613357ab5993b4b8e06023e2308b155177fa2c
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FibreProperty {
struct Data {
    float wetMassGain;
    float crossDragPerCm;
    float axialDragHz;
    float crossDragHz;
    float contactFriction;
    float wetFriction;
    float dryDampingHz;
    float wetDampingHz;
    float clumpRangeCm;
    float wetRangeCm;
    float ruptureCm;
    float bridgeSeconds;
    float bridgeStiffnessHz2;
    float contactLayerCm;
};
inline constexpr Uuid schema = Uuid{{0xbc, 0x2c, 0x91, 0xca, 0x84, 0x83, 0x5d, 0x2b, 0x81, 0xd2, 0x77, 0x83, 0xa9, 0xc9, 0xe5, 0x64}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xd3, 0x46, 0xb0, 0xd0, 0x0c, 0x21, 0x4e, 0xd6, 0x94, 0x52, 0x7e, 0xd3, 0x36, 0x75, 0xed, 0xa5}}, Data{0x1.0a3d700000000p-1f, 0x1.374bc60000000p-6f, 0x1.28f5c20000000p-1f, 0x1.e666660000000p+0f, 0x1.47ae140000000p-3f, 0x1.c28f5c0000000p-3f, 0x1.0000000000000p+3f, 0x1.8000000000000p+1f, 0x1.1eb8520000000p-4f, 0x1.d70a3e0000000p-4f, 0x1.0000000000000p-1f, 0x1.0a3d700000000p-4f, 0x1.3880000000000p+10f, 0x1.eb851e0000000p-5f}},
}};
inline constexpr const Resource<Data>& Combed = all[0];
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
