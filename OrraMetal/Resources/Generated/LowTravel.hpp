#pragma once
// Compiled LowTravel.orr  bc91ba0a9cbe04c9058c5a16424b9fd5b66434a2863a268f6f9286548dab285b
#include "Engine/Core/Resource.hpp"
namespace orra::resources::LowTravel {
struct Data {
    float strideCm;
    float minimumCm;
    float shellCm;
    float clearCm;
    float receiveCm;
    float wetRange;
    float leadTurn;
    float hinge;
};
inline constexpr Uuid schema = Uuid{{0x97, 0x6d, 0xbb, 0x04, 0x8a, 0xa5, 0x50, 0xff, 0xaf, 0x25, 0x2b, 0x7f, 0xc4, 0xff, 0x23, 0xeb}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0xdb, 0xb3, 0xad, 0xa3, 0x8b, 0xa1, 0x4b, 0x52, 0xb3, 0x3f, 0xcd, 0x1f, 0x38, 0x0a, 0x29, 0x26}}, Data{0x1.4800000000000p+7f, 0x1.5000000000000p+4f, 0x1.c000000000000p+4f, 0x1.8000000000000p+3f, 0x1.6000000000000p+3f, 0x1.ae147a0000000p-1f, 0x1.a000000000000p+3f, 0x1.2000000000000p+3f}},
    {Uuid{{0x86, 0xf4, 0xc1, 0xfc, 0x72, 0x79, 0x44, 0x85, 0xae, 0x1c, 0xd5, 0x07, 0xb6, 0x24, 0x68, 0xcc}}, Data{0x1.4e00000000000p+7f, 0x1.dc00000000000p+6f, 0x1.0000000000000p+5f, 0x1.4000000000000p+4f, 0x1.4800000000000p+5f, 0x1.bd70a40000000p-1f, 0x1.8000000000000p+4f, 0x1.b000000000000p+4f}},
}};
inline constexpr const Resource<Data>& Skip = all[0];
inline constexpr const Resource<Data>& Turnover = all[1];
inline constexpr std::array<uint16_t, 2> sortedKeys{1, 0};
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
