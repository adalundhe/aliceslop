#pragma once
// Compiled SluiceMetal.orr  3915d54d08ce98cf5d8a5c43b1d24780b64db6543e712ef0ff66b22bc33c9784
#include "Engine/Core/Resource.hpp"
namespace orra::resources::SluiceMetal {
struct Data {
    float massKg;
    float inertiaKgM2;
    float leverCm;
    float outsetCm;
    float solidKgM3;
    float dragCd;
    float contraction;
    float dropCd;
};
inline constexpr Uuid schema = Uuid{{0x87, 0xcd, 0x63, 0x39, 0x8a, 0x0e, 0x5a, 0x7b, 0x9b, 0x4f, 0x61, 0xcd, 0x78, 0x61, 0x72, 0x72}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x26, 0x9f, 0x5e, 0xbb, 0x63, 0x9f, 0x45, 0x63, 0xa6, 0x7a, 0xa5, 0xcb, 0xbf, 0x10, 0x52, 0xde}}, Data{0x1.2097240000000p+6f, 0x1.c03f7e0000000p+3f, 0x1.296f520000000p+5f, 0x1.ce28160000000p-4f, 0x1.c200000000000p+12f, 0x1.2666660000000p+0f, 0x1.3d70a40000000p-1f, 0x1.3851ec0000000p-1f}},
}};
inline constexpr const Resource<Data>& CastTideLeaf = all[0];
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
