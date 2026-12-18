#pragma once
// Compiled Couching.orr  00abae65568a79e785cb1d6799d3ad26b31c9a229ff699ef39c6624a7d9dc281
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Couching {
struct Data {
    float rise;
    float chordShare;
    float ease;
    float loopEase;
    float overlap;
    float shoulder;
    float guardMm;
    float reserveMm;
    uint32_t passes;
    uint32_t settle;
    uint32_t fitted;
};
inline constexpr Uuid schema = Uuid{{0x7a, 0xb5, 0x01, 0xe2, 0x79, 0xde, 0x57, 0x96, 0x8b, 0x2e, 0xcd, 0xfd, 0xa1, 0x28, 0xe3, 0xbd}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x24, 0xe6, 0x8e, 0xad, 0xe0, 0x74, 0x40, 0x5d, 0xa6, 0x4d, 0xe2, 0x9c, 0xfa, 0x2d, 0xe0, 0x87}}, Data{0x1.5c28f60000000p-1f, 0x1.3333340000000p-3f, 0x1.eb851e0000000p-5f, 0x1.99999a0000000p-4f, 0x1.3333340000000p-3f, 0x1.a3d70a0000000p-1f, 0x1.1eb8520000000p-2f, 0x1.5c28f60000000p-2f, 4u, 12u, 9u}},
}};
inline constexpr const Resource<Data>& Night = all[0];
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
