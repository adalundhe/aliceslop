#pragma once
// Compiled NellFitting.orr  d77fb8086e5cf6ee32e8428e3bdba2637bb1ba01ce7cea5073d4784dcfed84e3
#include "Engine/Core/Resource.hpp"
namespace orra::resources::NellFitting {
struct Data {
    uint32_t duration;
    float minArm;
    float minCore;
    float exitCmps;
};
inline constexpr Uuid schema = Uuid{{0xda, 0x67, 0x5e, 0x45, 0xaa, 0x42, 0x54, 0xf9, 0x9c, 0x72, 0x09, 0xa1, 0x96, 0x1c, 0x26, 0x47}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x18, 0x66, 0x21, 0xd0, 0x1e, 0xfc, 0x4c, 0x9c, 0xb9, 0x70, 0x07, 0x73, 0xb7, 0x04, 0x28, 0x79}}, Data{136u, 0x1.0000000000000p-2f, 0x1.47ae140000000p-3f, 0x1.7200000000000p+7f}},
}};
inline constexpr const Resource<Data>& Sash = all[0];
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
