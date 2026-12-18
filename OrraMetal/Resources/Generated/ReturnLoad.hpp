#pragma once
// Compiled ReturnLoad.orr  a4fe5de0f94ff863a3205cd06fd7a014698f8c5553d72e9bab2c350409d34044
#include "Engine/Core/Resource.hpp"
namespace orra::resources::ReturnLoad {
struct Data {
    float spreadCm2;
    float workJ;
    float slipWeight;
    float shock;
    float strain;
    float stain;
};
inline constexpr Uuid schema = Uuid{{0x64, 0x24, 0x64, 0x42, 0xa5, 0xfc, 0x5f, 0x4c, 0xb1, 0x8a, 0x80, 0xbe, 0x0d, 0x07, 0xd1, 0x5a}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0x82, 0x55, 0x0d, 0x49, 0xaa, 0xa1, 0x44, 0xc6, 0x82, 0xf2, 0xbc, 0x2a, 0xaa, 0xec, 0xe3, 0x94}}, Data{0x1.9000000000000p+4f, 0x1.c000000000000p+6f, 0x1.1eb8520000000p-1f, 0x1.ae147a0000000p-2f, 0x1.3333340000000p-3f, 0x1.eb851e0000000p-3f}},
    {Uuid{{0xca, 0x47, 0xc7, 0x59, 0xce, 0xc0, 0x4f, 0x2f, 0x97, 0x24, 0x6b, 0x95, 0xb3, 0x78, 0x06, 0x4d}}, Data{0x1.a000000000000p+3f, 0x1.5800000000000p+6f, 0x1.d70a3e0000000p-1f, 0x1.cccccc0000000p-2f, 0x1.851eb80000000p-3f, 0x1.99999a0000000p-3f}},
}};
inline constexpr const Resource<Data>& Forearm = all[0];
inline constexpr const Resource<Data>& Palm = all[1];
inline constexpr std::array<uint16_t, 2> sortedKeys{0, 1};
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
