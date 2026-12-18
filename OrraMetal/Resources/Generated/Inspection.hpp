#pragma once
// Compiled Inspection.orr  7d313cbd54eb5da3a791550713516e4a9f1b1419c3db4a82b45c672300cb88a6
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::Inspection {
struct Data {
    simd_float3 innerCm;
    simd_float3 outerCm;
    float lower;
    float upper;
};
inline constexpr Uuid schema = Uuid{{0xeb, 0xd7, 0x37, 0x19, 0xef, 0xfa, 0x5d, 0x02, 0x8d, 0x2a, 0xf2, 0x37, 0x19, 0x4c, 0x54, 0xfa}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xcc, 0x38, 0xd5, 0x2d, 0x87, 0xae, 0x4f, 0x09, 0xae, 0xee, 0xf4, 0xf9, 0xf4, 0x28, 0x4c, 0x80}}, Data{simd_float3{0x1.f9d1b80000000p+4f, 0x1.76b8520000000p+4f, 0x1.350a3e0000000p+6f}, simd_float3{0x1.7702760000000p+5f, 0x1.7baa640000000p+4f, 0x1.2bb74c0000000p+6f}, 0x1.c28f5c0000000p-1f, 0x1.f851ec0000000p-1f}},
}};
inline constexpr const Resource<Data>& Nell = all[0];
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
