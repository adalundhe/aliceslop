#pragma once
// Compiled GripArc.orr  3c7df492d05c2af5da98b563478c73d6710dd390f02ba06f07539196b7e88c84
#include "Engine/Core/Resource.hpp"
namespace orra::resources::GripArc {
struct Data {
    float pivotCm;
    float turnRad;
    float indexOpen;
    float middleOpen;
    float orbitRad;
};
inline constexpr Uuid schema = Uuid{{0x59, 0xcb, 0x9f, 0xc2, 0x72, 0x80, 0x54, 0xf0, 0xbf, 0x4c, 0x20, 0x90, 0x47, 0x08, 0x29, 0x10}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0x70, 0xb5, 0xb5, 0x34, 0xa7, 0x65, 0x48, 0xa5, 0xae, 0x15, 0xc7, 0x25, 0x09, 0xcc, 0xfe, 0xa6}}, Data{0x1.8000000000000p+1f, 0x1.0a3d700000000p-2f, 0x0.0p+0f, 0x0.0p+0f, 0x1.dc28f60000000p-1f}},
    {Uuid{{0x4a, 0xc3, 0x28, 0xd3, 0xe9, 0xf0, 0x47, 0x46, 0xa7, 0x33, 0x9f, 0x66, 0x24, 0xbe, 0x5c, 0x86}}, Data{0x1.8000000000000p+1f, 0x1.147ae20000000p-1f, 0x1.4ccccc0000000p-1f, 0x1.0000000000000p+0f, 0x1.12b0200000000p+0f}},
}};
inline constexpr const Resource<Data>& RungLeft = all[0];
inline constexpr const Resource<Data>& RungRight = all[1];
inline constexpr std::array<uint16_t, 2> sortedKeys{1, 0};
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
