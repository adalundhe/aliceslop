#pragma once
// Compiled Outfall.orr  4db874011abc876a2776e7ec47c0dc87a1f13a80b50ee97050a5e46ef9bb184a
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Outfall {
struct Data {
    simd_float3 chamberLow;
    simd_float3 chamberHigh;
    simd_float3 grate;
    float grateWidth;
    float grateDepth;
    simd_float3 catchLow;
    simd_float3 catchHigh;
    simd_float3 approach;
    simd_float3 entry;
    float approachWidth;
    float approachSoffit;
    simd_float3 lip;
    simd_float3 toe;
    float bore;
    float wall;
    simd_float3 run;
    simd_float3 crest;
    simd_float3 seat;
    float clear;
    float crown;
    float soffit;
    float sillLength;
    float expansionY;
    simd_float3 shaft;
    simd_float3 closed;
    simd_float3 half;
    float openDegrees;
    simd_float3 datum;
    float kerb;
};
inline constexpr Uuid schema = Uuid{{0x7d, 0xc8, 0x44, 0x04, 0xc0, 0x4f, 0x53, 0xcb, 0xa8, 0x6c, 0x2e, 0x7b, 0x51, 0x1e, 0xc5, 0x33}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x25, 0x0b, 0xd1, 0x85, 0x48, 0xdb, 0x5d, 0x8a, 0x94, 0x02, 0xdd, 0xee, 0x4b, 0x8f, 0x56, 0xc8}}, Data{simd_float3{0x1.c280000000000p+11f, 0x1.a780000000000p+11f, -0x1.e800000000000p+6f}, simd_float3{0x1.d080000000000p+11f, 0x1.b700000000000p+11f, -0x1.8000000000000p+4f}, simd_float3{0x1.b380000000000p+11f, 0x1.acc0000000000p+11f, 0x0.0p+0f}, 0x1.4000000000000p+6f, 0x1.4000000000000p+5f, simd_float3{0x1.ae80000000000p+11f, 0x1.aa40000000000p+11f, -0x1.cc00000000000p+6f}, simd_float3{0x1.b880000000000p+11f, 0x1.af40000000000p+11f, 0x0.0p+0f}, simd_float3{0x1.b880000000000p+11f, 0x1.acc0000000000p+11f, -0x1.5000000000000p+6f}, simd_float3{0x1.c280000000000p+11f, 0x1.acc0000000000p+11f, -0x1.6000000000000p+6f}, 0x1.0000000000000p+5f, -0x1.1000000000000p+5f, simd_float3{0x1.c980000000000p+11f, 0x1.b400000000000p+11f, -0x1.9800000000000p+6f}, simd_float3{0x1.c980000000000p+11f, 0x1.b400000000000p+11f, -0x1.7880000000000p+9f}, 0x1.2000000000000p+4f, 0x1.8000000000000p+1f, simd_float3{0x1.c980000000000p+11f, 0x1.b400000000000p+11f, -0x1.0000000000000p+10f}, simd_float3{0x1.c980000000000p+11f, 0x1.a780000000000p+11f, -0x1.e800000000000p+5f}, simd_float3{0x1.c980000000000p+11f, 0x1.9d10000000000p+11f, -0x1.5400000000000p+6f}, 0x1.4000000000000p+6f, -0x1.3000000000000p+4f, -0x1.9000000000000p+4f, 0x1.8000000000000p+3f, 0x1.9ec0000000000p+11f, simd_float3{0x1.c980000000000p+11f, 0x1.9c90000000000p+11f, -0x1.c000000000000p+3f}, simd_float3{0x1.c980000000000p+11f, 0x1.9c90000000000p+11f, -0x1.9c00000000000p+5f}, simd_float3{0x1.5800000000000p+5f, 0x1.0000000000000p+1f, 0x1.2400000000000p+5f}, -0x1.1000000000000p+6f, simd_float3{0x1.c980000000000p+11f, 0x1.b400000000000p+11f, -0x1.7700000000000p+8f}, 0x1.f000000000000p+4f}},
}};
inline constexpr const Resource<Data>& Intercept = all[0];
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
