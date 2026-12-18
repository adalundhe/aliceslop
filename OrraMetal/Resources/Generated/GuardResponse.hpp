#pragma once
// Compiled GuardResponse.orr  c50baa23818a4782a3d096b3cad932e7b07f73dea7baec18f5d492ac39aaf123
#include "Engine/Core/Resource.hpp"
namespace orra::resources::GuardResponse {
struct Data {
    float limitMps;
    float reserveFloor;
    float formFloor;
    float effortScale;
};
inline constexpr Uuid schema = Uuid{{0x6a, 0x21, 0x83, 0x7c, 0x3d, 0x00, 0x58, 0xf9, 0x93, 0x4a, 0xef, 0xa7, 0x8d, 0x31, 0xb3, 0x62}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x74, 0x23, 0x9b, 0x17, 0x2d, 0x68, 0x44, 0xfc, 0xac, 0x09, 0x2b, 0xab, 0x15, 0x3f, 0xd5, 0x0e}}, Data{0x1.947ae20000000p+0f, 0x1.0a3d700000000p-2f, 0x1.d70a3e0000000p-2f, 0x1.4ccccc0000000p-1f}},
}};
inline constexpr const Resource<Data>& Planted = all[0];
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
