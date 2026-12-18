#pragma once
// Compiled BondStore.orr  28a109d3b7b4a7e9f851db538932de1a9ff23c452d80d33d54a4444bbf631ae1
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::BondStore {
struct Data {
    simd_float3 brick;
    simd_float3 trim;
    simd_float3 joinery;
    simd_float3 ironwork;
    simd_float3 lead;
    float liftCm;
    float sashCm;
    uint32_t floors;
    uint32_t panes;
};
inline constexpr Uuid schema = Uuid{{0x5a, 0x60, 0x8b, 0x82, 0x84, 0xc7, 0x52, 0x8c, 0x82, 0x70, 0xa0, 0x08, 0xff, 0xff, 0x4e, 0x8f}};
inline constexpr std::array<Resource<Data>, 4> all{{
    {Uuid{{0x4e, 0xc3, 0xf9, 0xf9, 0x70, 0x55, 0x41, 0x52, 0x91, 0x72, 0x99, 0x79, 0x69, 0x87, 0x39, 0xc5}}, Data{simd_float3{0x1.9ba5e40000000p-3f, 0x1.fbe76c0000000p-4f, 0x1.2f1aa00000000p-4f}, simd_float3{0x1.71a9fc0000000p-2f, 0x1.3a5e360000000p-2f, 0x1.dd2f1a0000000p-3f}, simd_float3{0x1.0e56040000000p-4f, 0x1.2b020c0000000p-3f, 0x1.f3b6460000000p-4f}, simd_float3{0x1.f3b6460000000p-5f, 0x1.47ae140000000p-4f, 0x1.3333340000000p-4f}, simd_float3{0x1.1a9fbe0000000p-4f, 0x1.2b020c0000000p-4f, 0x1.5c28f60000000p-4f}, 0x1.4600000000000p+8f, 0x1.4600000000000p+7f, 4u, 4u}},
    {Uuid{{0x3a, 0x86, 0xd0, 0x4b, 0x03, 0xbd, 0x46, 0x9f, 0xbf, 0xa1, 0xb6, 0x02, 0xbe, 0x5e, 0x9a, 0xc1}}, Data{simd_float3{0x1.c28f5c0000000p-3f, 0x1.9374bc0000000p-3f, 0x1.26e9780000000p-3f}, simd_float3{0x1.3f7cee0000000p-2f, 0x1.19999a0000000p-2f, 0x1.ac08320000000p-3f}, simd_float3{0x1.a1cac00000000p-3f, 0x1.126e980000000p-4f, 0x1.26e9780000000p-5f}, simd_float3{0x1.7ced920000000p-4f, 0x1.3333340000000p-4f, 0x1.d2f1aa0000000p-5f}, simd_float3{0x1.4395820000000p-4f, 0x1.851eb80000000p-4f, 0x1.eb851e0000000p-4f}, 0x1.2e00000000000p+8f, 0x1.1600000000000p+7f, 3u, 3u}},
    {Uuid{{0xec, 0x9a, 0xef, 0xcd, 0x2a, 0x3e, 0x43, 0x4b, 0x83, 0x45, 0x5d, 0xd3, 0x73, 0x2e, 0xaa, 0xf2}}, Data{simd_float3{0x1.3958100000000p-3f, 0x1.a9fbe80000000p-5f, 0x1.0e56040000000p-5f}, simd_float3{0x1.1893740000000p-2f, 0x1.ac08320000000p-3f, 0x1.2d0e560000000p-3f}, simd_float3{0x1.8106240000000p-5f, 0x1.4bc6a80000000p-4f, 0x1.8d4fe00000000p-4f}, simd_float3{0x1.70a3d80000000p-5f, 0x1.db22d00000000p-5f, 0x1.22d0e60000000p-4f}, simd_float3{0x1.c28f5c0000000p-5f, 0x1.1eb8520000000p-4f, 0x1.4bc6a80000000p-4f}, 0x1.3a00000000000p+8f, 0x1.2400000000000p+7f, 4u, 3u}},
    {Uuid{{0x1e, 0x12, 0x82, 0xc2, 0x97, 0xf1, 0x47, 0xd5, 0xa9, 0x76, 0x61, 0x9a, 0x39, 0x54, 0x65, 0x93}}, Data{simd_float3{0x1.89374c0000000p-4f, 0x1.47ae140000000p-4f, 0x1.0a3d700000000p-4f}, simd_float3{0x1.6353f80000000p-2f, 0x1.3439580000000p-2f, 0x1.0106240000000p-2f}, simd_float3{0x1.f9db220000000p-3f, 0x1.28f5c20000000p-3f, 0x1.b22d0e0000000p-5f}, simd_float3{0x1.53f7ce0000000p-4f, 0x1.cac0840000000p-4f, 0x1.ba5e360000000p-4f}, simd_float3{0x1.6872b00000000p-5f, 0x1.a9fbe80000000p-5f, 0x1.020c4a0000000p-4f}, 0x1.5f00000000000p+8f, 0x1.6c00000000000p+7f, 3u, 4u}},
}};
inline constexpr const Resource<Data>& Tea = all[0];
inline constexpr const Resource<Data>& Salt = all[1];
inline constexpr const Resource<Data>& Oil = all[2];
inline constexpr const Resource<Data>& Silk = all[3];
inline constexpr std::array<uint16_t, 4> sortedKeys{3, 1, 0, 2};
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
