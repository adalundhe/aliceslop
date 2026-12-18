#pragma once
// Compiled Roof.orr  1f3aaca1ed1e80bdcbc3e5433748dc21744df0885fc7d8569a429a95e9bfc9f4
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Roof {
struct Data {
    float assemblyDepthCm;
    float bearingCm;
    float westReturnCm;
    float eastReturnCm;
};
inline constexpr Uuid schema = Uuid{{0xf5, 0x3f, 0x64, 0x5b, 0x10, 0xa3, 0x56, 0x83, 0xa4, 0x30, 0xea, 0xb8, 0x90, 0x4f, 0x89, 0x14}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xed, 0x98, 0x1b, 0xa8, 0x39, 0x95, 0x47, 0x1c, 0xad, 0xc3, 0xa3, 0xe9, 0xe4, 0x5c, 0x25, 0x1a}}, Data{0x1.6000000000000p+4f, 0x1.5400000000000p+7f, 0x1.6800000000000p+6f, 0x1.e000000000000p+6f}},
}};
inline constexpr const Resource<Data>& BoardedNave = all[0];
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
