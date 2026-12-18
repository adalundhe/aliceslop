#pragma once
// Compiled FlexureProfile.orr  b621e1fa2dc7151d9ab163f334bbfce691bdd8df1709c6f0071fc924df63ae48
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FlexureProfile {
struct Data {
    float ratePerSec;
    float gyrationCm;
    float travelCm;
    float angleRad;
};
inline constexpr Uuid schema = Uuid{{0x6f, 0x7c, 0x8b, 0x6f, 0x35, 0x03, 0x5a, 0x15, 0x99, 0xdd, 0xd2, 0xec, 0x00, 0xec, 0xcd, 0x67}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0x3c, 0x47, 0xf7, 0x58, 0xad, 0xe2, 0x4a, 0x58, 0xbe, 0xa2, 0x23, 0xc2, 0x74, 0x9a, 0x0a, 0x9b}}, Data{0x1.4000000000000p+3f, 0x1.3000000000000p+5f, 0x1.2000000000000p+5f, 0x1.147ae20000000p-1f}},
    {Uuid{{0x81, 0xaa, 0x75, 0xbe, 0x39, 0x10, 0x4e, 0x06, 0x9a, 0xb2, 0xe3, 0xfc, 0xfb, 0x34, 0x7a, 0xa1}}, Data{0x1.4000000000000p+3f, 0x1.2000000000000p+6f, 0x1.cccccc0000000p+3f, 0x1.99999a0000000p-3f}},
}};
inline constexpr const Resource<Data>& FreeLink = all[0];
inline constexpr const Resource<Data>& SuspendedPalm = all[1];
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
