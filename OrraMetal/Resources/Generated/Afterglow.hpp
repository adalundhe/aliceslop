#pragma once
// Compiled Afterglow.orr  f6f3296b30e58c8fbce584d9cf059c04a686450292c723df1dc73d3aa277d656
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Afterglow {
struct Data {
    float lifetimeS;
    float halfLifeS;
    float relaxationS;
    float split;
    float normalShare;
    float tangentShare;
    float spread;
    float extent;
    uint32_t packets;
};
inline constexpr Uuid schema = Uuid{{0x62, 0xb0, 0xb5, 0xc6, 0x7c, 0x32, 0x54, 0xd2, 0xbb, 0xe2, 0x8e, 0xc1, 0x85, 0xb0, 0x6e, 0xd7}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x06, 0xbe, 0xbb, 0x02, 0x92, 0x7f, 0x47, 0x12, 0xa8, 0x94, 0x70, 0x29, 0x44, 0xfe, 0xda, 0x74}}, Data{0x1.fbe76c0000000p-3f, 0x1.e353f80000000p-5f, 0x1.d70a3e0000000p-4f, 0x1.47ae140000000p-2f, 0x1.051eb80000000p-2f, 0x1.47ae140000000p-2f, 0x1.a1cac00000000p-3f, 0x1.eb851e0000000p-3f, 9u}},
}};
inline constexpr const Resource<Data>& Air = all[0];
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
