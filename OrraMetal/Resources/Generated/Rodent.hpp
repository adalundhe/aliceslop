#pragma once
// Compiled Rodent.orr  494f376cb01bd8d773252426418614b780bd8641c5364a65b7861f18ada5b7a6
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Rodent {
struct Data {
    float startleCm;
    float speedLeadSeconds;
    float releaseCm;
    float wetLimit;
    float dartCmS;
    float returnCmS;
    float quietSeconds;
};
inline constexpr Uuid schema = Uuid{{0x42, 0x68, 0xd7, 0x7a, 0x4b, 0x4f, 0x59, 0x49, 0xbe, 0x8e, 0xa1, 0x2b, 0x47, 0x36, 0xef, 0x4c}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x0a, 0x4b, 0x4d, 0x6c, 0x6e, 0x02, 0x47, 0xec, 0x9d, 0x93, 0x30, 0xa4, 0x4c, 0x64, 0xe7, 0x3c}}, Data{0x1.c800000000000p+7f, 0x1.2e147a0000000p+0f, 0x1.8d00000000000p+8f, 0x1.eb851e0000000p-2f, 0x1.d000000000000p+5f, 0x1.0800000000000p+5f, 0x1.99999a0000000p+1f}},
}};
inline constexpr const Resource<Data>& BrownRat = all[0];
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
