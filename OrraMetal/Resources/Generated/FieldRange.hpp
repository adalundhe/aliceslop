#pragma once
// Compiled FieldRange.orr  eea6ac6135881c0ae94176f2c20636db30a8cd23e60bebc3c6e020469973c60f
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FieldRange {
struct Data {
    float innerM;
    float outerM;
    float fadeM;
    float edgeM;
    uint32_t samples;
    uint32_t offset;
};
inline constexpr Uuid schema = Uuid{{0x48, 0xb4, 0x8f, 0x3f, 0xbf, 0x8f, 0x52, 0xd1, 0x86, 0xb9, 0xb6, 0x38, 0x6b, 0x77, 0x47, 0x40}};
inline constexpr std::array<Resource<Data>, 3> all{{
    {Uuid{{0x94, 0xaa, 0x29, 0x30, 0xc1, 0xc9, 0x4d, 0x1d, 0xb6, 0xde, 0x2a, 0xe5, 0x8e, 0xda, 0x98, 0x76}}, Data{0x0.0p+0f, 0x1.4000000000000p+2f, 0x1.3333340000000p+0f, 0x1.4000000000000p+0f, 64u, 1664525u}},
    {Uuid{{0x0f, 0x5e, 0xb4, 0x74, 0x81, 0x81, 0x41, 0x75, 0xa0, 0x5a, 0xb9, 0x74, 0x74, 0x6b, 0x0d, 0x1a}}, Data{0x1.4000000000000p+2f, 0x1.1000000000000p+4f, 0x1.0000000000000p+2f, 0x1.0000000000000p+2f, 64u, 3339277u}},
    {Uuid{{0x6f, 0xe0, 0x8c, 0x82, 0xe0, 0xb4, 0x4f, 0x14, 0x84, 0x2c, 0x51, 0xbe, 0x12, 0x75, 0x17, 0x85}}, Data{0x1.1000000000000p+4f, 0x1.d000000000000p+5f, 0x1.8000000000000p+3f, 0x1.c000000000000p+3f, 64u, 1013904223u}},
}};
inline constexpr const Resource<Data>& Near = all[0];
inline constexpr const Resource<Data>& Street = all[1];
inline constexpr const Resource<Data>& Distance = all[2];
inline constexpr std::array<uint16_t, 3> sortedKeys{1, 2, 0};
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
