#pragma once
// Compiled ChoirAccess.orr  7f4aee560fd728a569f6be1b1a69b395fb3fb94477fae208143146e102d2c61d
#include "Engine/Core/Resource.hpp"
namespace orra::resources::ChoirAccess {
struct Data {
    float kickProjectionCm;
    float upperRailDropCm;
    float lowerRailDropCm;
    uint32_t ladderRungs;
    float ladderStandOffCm;
    float ladderPostOffsetCm;
};
inline constexpr Uuid schema = Uuid{{0xcf, 0xb4, 0x55, 0xca, 0x50, 0x21, 0x59, 0x33, 0xb2, 0x3a, 0xaa, 0x46, 0x0a, 0x58, 0xff, 0xaa}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xad, 0xa5, 0xb0, 0x94, 0xde, 0xc2, 0x4d, 0x50, 0xad, 0x17, 0xb0, 0x69, 0x35, 0xac, 0x16, 0x6f}}, Data{0x1.8000000000000p+2f, 0x1.0400000000000p+7f, 0x1.3000000000000p+7f, 12u, 0x1.0000000000000p+4f, 0x1.3800000000000p+5f}},
}};
inline constexpr const Resource<Data>& OrganCase = all[0];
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
