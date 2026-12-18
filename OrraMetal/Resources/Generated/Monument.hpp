#pragma once
// Compiled Monument.orr  1b7c0c051c9d7ce18f20cd322eae1bd44f1e25955567961739281e5e62e3a622
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Monument {
struct Data {
    float crownCm;
    simd_float3 stone;
    simd_float3 trim;
};
inline constexpr Uuid schema = Uuid{{0x1d, 0x20, 0xeb, 0x73, 0x1f, 0x64, 0x5b, 0xa9, 0x80, 0xe9, 0xea, 0xff, 0x9b, 0x51, 0xc6, 0xfb}};
inline constexpr std::array<Resource<Data>, 4> all{{
    {Uuid{{0x61, 0x97, 0x1b, 0x04, 0x6f, 0xb8, 0x49, 0x2c, 0x99, 0x30, 0x40, 0x33, 0x39, 0x69, 0x5c, 0x12}}, Data{0x1.4400000000000p+6f, simd_float3{0x1.b851ec0000000p-3f, 0x1.8b43960000000p-3f, 0x1.47ae140000000p-3f}, simd_float3{0x1.8f5c280000000p-2f, 0x1.5c28f60000000p-2f, 0x1.1eb8520000000p-2f}}},
    {Uuid{{0x95, 0x11, 0xee, 0x22, 0xa2, 0x6e, 0x4f, 0xae, 0x9d, 0xa4, 0x22, 0x65, 0xc7, 0x5f, 0xc1, 0x5e}}, Data{0x1.6000000000000p+5f, simd_float3{0x1.3b645a0000000p-3f, 0x1.147ae20000000p-3f, 0x1.020c4a0000000p-3f}, simd_float3{0x1.3439580000000p-2f, 0x1.49ba5e0000000p-3f, 0x1.e353f80000000p-4f}}},
    {Uuid{{0xd2, 0x7e, 0x24, 0x61, 0x1e, 0xa9, 0x41, 0x8d, 0xaf, 0xcd, 0xc9, 0xbf, 0x44, 0x95, 0x52, 0xeb}}, Data{0x1.dc00000000000p+6f, simd_float3{0x1.4395820000000p-4f, 0x1.70a3d80000000p-4f, 0x1.9168720000000p-4f}, simd_float3{0x1.5c28f60000000p-3f, 0x1.7ced920000000p-3f, 0x1.9ba5e40000000p-3f}}},
    {Uuid{{0x94, 0xfc, 0x70, 0x28, 0xd6, 0xc3, 0x43, 0xcf, 0x82, 0x8d, 0x6a, 0xf4, 0x69, 0x76, 0x95, 0xbe}}, Data{0x1.f000000000000p+5f, simd_float3{0x1.b020c40000000p-3f, 0x1.ac08320000000p-3f, 0x1.9581060000000p-3f}, simd_float3{0x1.bd70a40000000p-2f, 0x1.a3d70a0000000p-2f, 0x1.71a9fc0000000p-2f}}},
}};
inline constexpr const Resource<Data>& Portland = all[0];
inline constexpr const Resource<Data>& Peterhead = all[1];
inline constexpr const Resource<Data>& Rubislaw = all[2];
inline constexpr const Resource<Data>& Carrara = all[3];
inline constexpr std::array<uint16_t, 4> sortedKeys{0, 3, 1, 2};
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
