#pragma once
// Compiled Atlas.orr  1aa987e246fdd51b24df0b8db2e7314985b2ff904535f333910945dea6b60462
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Atlas {
struct Data {
    int32_t halfWidthMetres;
    int32_t halfDepthMetres;
    int32_t parcelMetres;
    uint32_t seed;
    uint32_t chapelPeriod;
    uint32_t cemeteryPeriod;
    uint32_t courtPeriod;
};
inline constexpr Uuid schema = Uuid{{0x5a, 0x9e, 0x99, 0xa9, 0x8b, 0x19, 0x53, 0xe1, 0x9b, 0xf3, 0x35, 0x63, 0x74, 0xa7, 0x3e, 0x9f}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xc9, 0x17, 0xc4, 0x86, 0xec, 0x4d, 0x4f, 0xcc, 0x86, 0x05, 0xb6, 0x24, 0x6d, 0xdd, 0x1a, 0x7e}}, Data{10000, 7500, 50, 1896u, 9u, 5u, 7u}},
}};
inline constexpr const Resource<Data>& SaintOrra = all[0];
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
