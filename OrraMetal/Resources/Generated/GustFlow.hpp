#pragma once
// Compiled GustFlow.orr  0c3c6300dc025bb6a4ef2091a641056f99c73bd8e5c754d275b8b8f435da96e9
#include "Engine/Core/Resource.hpp"
namespace orra::resources::GustFlow {
struct Data {
    float travel;
    float timeS;
    float referenceMps;
    float responseMm;
    float xCm;
    float yCm;
    float fineCm;
    float xyRadM;
    float xzRadM;
    float yxRadM;
    float yzRadM;
    float fineYRadM;
    float fineZRadM;
};
inline constexpr Uuid schema = Uuid{{0x6e, 0xa6, 0x24, 0x6d, 0xde, 0x68, 0x54, 0xc1, 0x92, 0x59, 0xc6, 0x5c, 0x93, 0x29, 0xf5, 0xb5}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x10, 0x54, 0xe5, 0x25, 0xf1, 0xb1, 0x47, 0x32, 0xb5, 0xea, 0x4a, 0xf5, 0xef, 0xfc, 0xee, 0x6d}}, Data{0x1.428f5c0000000p-1f, 0x1.cccccc0000000p-2f, 0x1.8000000000000p+3f, 0x1.5c28f60000000p+0f, 0x1.6000000000000p+4f, 0x1.e000000000000p+3f, 0x1.4666660000000p+2f, 0x1.2e147a0000000p-1f, 0x1.07ae140000000p+0f, -0x1.1c28f60000000p+0f, 0x1.68f5c20000000p+0f, -0x1.eb851e0000000p+0f, -0x1.4147ae0000000p+1f}},
}};
inline constexpr const Resource<Data>& Street = all[0];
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
