#pragma once
// Compiled DriftStock.orr  da2ab53050a672a0c7073e29c6d474c81ff4f1b1aaa4cb673127423093ed4d40
#include "Engine/Core/Resource.hpp"
namespace orra::resources::DriftStock {
struct Data {
    float lengthCm;
    float widthCm;
    float areaCm2;
    float displacedCm3;
    float dryMassG;
    float waterCapacityG;
    float soakSeconds;
    float dragCd;
};
inline constexpr Uuid schema = Uuid{{0x90, 0x17, 0x8a, 0x16, 0xc4, 0x67, 0x56, 0xce, 0xbc, 0x8d, 0x48, 0x68, 0x67, 0xb3, 0xfa, 0xbd}};
inline constexpr std::array<Resource<Data>, 3> all{{
    {Uuid{{0x7b, 0x38, 0xb2, 0xa9, 0xd6, 0x52, 0x5e, 0x04, 0x88, 0x5a, 0xc0, 0xdb, 0x95, 0xfd, 0x15, 0xf8}}, Data{0x1.7fa8d40000000p+4f, 0x1.8031fc0000000p+4f, 0x1.c25f340000000p+7f, 0x1.ab13be0000000p+1f, 0x1.f50d180000000p+0f, 0x1.f84ff40000000p+0f, 0x1.28e0000000000p+13f, 0x1.2666660000000p+0f}},
    {Uuid{{0x24, 0x1a, 0xd6, 0x91, 0xf8, 0xdd, 0x51, 0x0f, 0x93, 0x3b, 0x41, 0x14, 0x33, 0x3f, 0x41, 0xd0}}, Data{0x1.91fc080000000p+3f, 0x1.d72c300000000p+2f, 0x1.a6e5820000000p+5f, 0x1.718b940000000p-1f, 0x1.01346a0000000p-1f, 0x1.7c94700000000p-2f, 0x1.c200000000000p+12f, 0x1.19999a0000000p+0f}},
    {Uuid{{0x3f, 0x88, 0x5d, 0xeb, 0x4d, 0x37, 0x56, 0x0f, 0xb3, 0x19, 0x16, 0xad, 0xca, 0x47, 0xb6, 0xae}}, Data{0x1.de147a0000000p+3f, 0x1.12344c0000000p+1f, 0x1.330b000000000p+4f, 0x1.6bddba0000000p-2f, 0x1.18ff760000000p-3f, 0x1.0a79bc0000000p-2f, 0x1.1300000000000p+12f, 0x1.23d70a0000000p+0f}},
}};
inline constexpr const Resource<Data>& LondonPlane = all[0];
inline constexpr const Resource<Data>& PlaneWing = all[1];
inline constexpr const Resource<Data>& FlagTip = all[2];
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
