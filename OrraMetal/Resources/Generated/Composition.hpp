#pragma once
// Compiled Composition.orr  eab0e84aaaa96ffce75e6e43c0f0b371394fe0a91f166b53a577086d2e94f8da
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Composition {
struct Data {
    float orientRad;
    float crossCm;
    float pitchRad;
    float boomCm;
    float openMm;
    float shoulderCm;
    float ceilingCm;
    float spring;
    float release;
    float holdSeconds;
};
inline constexpr Uuid schema = Uuid{{0x61, 0xeb, 0xd3, 0x4a, 0x87, 0xaa, 0x52, 0xe6, 0xb0, 0x1e, 0x27, 0x71, 0xbb, 0x7f, 0x3b, 0x7d}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xe2, 0x96, 0x65, 0xbc, 0xd3, 0xa8, 0x4a, 0x74, 0xb3, 0xfc, 0x6a, 0x85, 0x0c, 0xad, 0xa6, 0xf5}}, Data{0x1.eb851e0000000p-2f, 0x1.3800000000000p+5f, 0x1.a5e3540000000p-4f, 0x1.b000000000000p+5f, 0x1.f333340000000p+1f, 0x1.2a00000000000p+7f, 0x1.3000000000000p+8f, 0x1.79999a0000000p+3f, 0x1.f333340000000p+2f, 0x1.28f5c20000000p-2f}},
}};
inline constexpr const Resource<Data>& Shoulder = all[0];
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
