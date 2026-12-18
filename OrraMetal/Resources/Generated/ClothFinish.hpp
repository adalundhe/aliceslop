#pragma once
// Compiled ClothFinish.orr  2120f4962f5f81fd030c1f871c8c556774932fb963817ae12ab256cc72e729be
#include "Engine/Core/Resource.hpp"
namespace orra::resources::ClothFinish {
struct Data {
    float pressMm;
    float cordMm;
    float looseMm;
    float wearMin;
    float wearMax;
};
inline constexpr Uuid schema = Uuid{{0x79, 0x69, 0x8e, 0xb3, 0x9d, 0xb4, 0x52, 0x02, 0xa5, 0xc3, 0xd6, 0x03, 0x27, 0x22, 0xf2, 0x94}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x95, 0x09, 0x79, 0x72, 0xb6, 0x25, 0x45, 0x87, 0x97, 0x13, 0x0d, 0x14, 0x8d, 0xa3, 0x9a, 0x97}}, Data{0x1.e666660000000p+2f, 0x1.d9999a0000000p+0f, 0x1.6000000000000p+1f, 0x1.8f5c280000000p-1f, 0x1.19999a0000000p+0f}},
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
