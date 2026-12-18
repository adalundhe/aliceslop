#pragma once
// Compiled FieldOutlet.orr  355a4b484de4c99dacc6b47aadc9818cda69c1b64969463194a89e1e59bd1fbc
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FieldOutlet {
struct Data {
    uint32_t slot;
    float portK;
    float gasMps;
    float sootMgS;
    float ashMgS;
    float emberMgS;
    float vapourGS;
    float jetSpread;
    float glowingArea;
    float duty;
};
inline constexpr Uuid schema = Uuid{{0x7a, 0x55, 0x6c, 0x84, 0x41, 0x74, 0x50, 0x5f, 0x83, 0xb7, 0xcc, 0x34, 0xfc, 0x12, 0x52, 0x7e}};
inline constexpr std::array<Resource<Data>, 4> all{{
    {Uuid{{0x0e, 0x95, 0xa0, 0x4d, 0xc7, 0xcb, 0x47, 0x6b, 0xbf, 0x18, 0xdd, 0x1d, 0x67, 0x60, 0xfe, 0xfb}}, Data{0u, 0x1.b300000000000p+8f, 0x1.7333340000000p+1f, 0x1.8000000000000p+3f, 0x1.c000000000000p+2f, 0x0.0p+0f, 0x1.b333340000000p+0f, 0x1.1eb8520000000p-3f, 0x0.0p+0f, 0x1.eb851e0000000p-3f}},
    {Uuid{{0xff, 0xc1, 0xff, 0xd0, 0x30, 0x77, 0x42, 0x3c, 0x97, 0x4c, 0x02, 0x51, 0xa8, 0x96, 0x39, 0x28}}, Data{1u, 0x1.9b00000000000p+8f, 0x1.6ccccc0000000p+2f, 0x1.3333340000000p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x1.0000000000000p+7f, 0x1.99999a0000000p-3f, 0x0.0p+0f, 0x1.0000000000000p+0f}},
    {Uuid{{0x55, 0x95, 0x57, 0xad, 0x32, 0x26, 0x4c, 0xcd, 0x8d, 0xf1, 0x8d, 0x10, 0x78, 0xd5, 0x65, 0x2b}}, Data{2u, 0x1.2b00000000000p+8f, 0x1.1eb8520000000p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x1.c000000000000p+0f, 0x1.3d70a40000000p-2f, 0x0.0p+0f, 0x1.0000000000000p+0f}},
    {Uuid{{0x6d, 0x90, 0x55, 0x05, 0x54, 0x9a, 0x48, 0xc0, 0xa0, 0xa3, 0xf4, 0x57, 0x50, 0x81, 0x2f, 0x6d}}, Data{3u, 0x1.7480000000000p+10f, 0x1.19999a0000000p+1f, 0x1.0000000000000p+3f, 0x1.0000000000000p+6f, 0x1.d800000000000p+6f, 0x1.19999a0000000p+0f, 0x1.0a3d700000000p-2f, 0x1.ae147a0000000p-2f, 0x1.0000000000000p+0f}},
}};
inline constexpr const Resource<Data>& Hearth = all[0];
inline constexpr const Resource<Data>& Boiler = all[1];
inline constexpr const Resource<Data>& Drain = all[2];
inline constexpr const Resource<Data>& Brazier = all[3];
inline constexpr std::array<uint16_t, 4> sortedKeys{0, 2, 3, 1};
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
