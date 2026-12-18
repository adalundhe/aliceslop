#pragma once
// Compiled Breakable.orr  d473ec9b7939e48eef8802e950f2c8d8c7b01b099960a380fe5e2e6004bd0a98
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Breakable {
struct Data {
    uint32_t variant;
    uint32_t memberCount;
    float laneCm;
    float laneStepCm;
    float edgeCm;
    float edgeStepCm;
    float yawRad;
};
inline constexpr Uuid schema = Uuid{{0x99, 0xfa, 0xff, 0xda, 0x05, 0xbb, 0x58, 0xf8, 0x95, 0xf6, 0x73, 0xc1, 0x3b, 0x19, 0x8d, 0xa4}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0x1b, 0xb3, 0xf0, 0x5d, 0xeb, 0x47, 0x41, 0x10, 0x81, 0x73, 0x00, 0x34, 0xe9, 0x21, 0x21, 0x13}}, Data{0u, 12u, 0x1.e000000000000p+7f, 0x1.8000000000000p+3f, 0x1.ec00000000000p+7f, 0x1.0000000000000p+4f, 0x1.6666660000000p-1f}},
    {Uuid{{0xf2, 0x1e, 0x70, 0x6a, 0xfe, 0xc9, 0x41, 0x24, 0x9c, 0x69, 0xf9, 0xa1, 0x38, 0x47, 0x15, 0xc7}}, Data{1u, 11u, 0x1.e000000000000p+7f, 0x1.8000000000000p+3f, 0x1.ec00000000000p+7f, 0x1.0000000000000p+4f, 0x1.6666660000000p-1f}},
}};
inline constexpr const Resource<Data>& GlassMarker = all[0];
inline constexpr const Resource<Data>& PorcelainMarker = all[1];
inline constexpr std::array<uint16_t, 2> sortedKeys{0, 1};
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
