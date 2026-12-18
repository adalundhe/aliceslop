#pragma once
// Compiled NellRecruitment.orr  52e4efc52e163ffe465fedf9e538b11bc431f294f56a76cca29b0f5dc2730334
#include "Engine/Core/Resource.hpp"
namespace orra::resources::NellRecruitment {
struct Data {
    uint32_t fastIntervals;
    uint32_t linkedIntervals;
    float stretchShare;
    float linkedRate;
    float loadedRate;
};
inline constexpr Uuid schema = Uuid{{0xe3, 0x78, 0xfa, 0x90, 0xc2, 0x8f, 0x5b, 0xe7, 0x9d, 0x87, 0xec, 0x8d, 0xb0, 0x1e, 0x90, 0x5a}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0a, 0xe2, 0xbb, 0x88, 0xc9, 0x6c, 0x44, 0x54, 0xa3, 0x63, 0x26, 0xfe, 0xbd, 0xdc, 0x7c, 0x6e}}, Data{3u, 7u, 0x1.ae147a0000000p-3f, 0x1.1800000000000p+5f, 0x1.6000000000000p+4f}},
}};
inline constexpr const Resource<Data>& UpperLimb = all[0];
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
