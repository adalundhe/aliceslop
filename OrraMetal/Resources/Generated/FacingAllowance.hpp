#pragma once
// Compiled FacingAllowance.orr  07cc1ecdf0535b3c35171ea14f0e19c15057ccc3f70342b29784dcac340f22d9
#include "Engine/Core/Resource.hpp"
namespace orra::resources::FacingAllowance {
struct Data {
    float freeStation;
    float sewnStation;
    float foldEase;
    float triggerMm;
    float underMm;
    float blendMm;
    uint32_t spread;
    float minShare;
    float clearanceMm;
    uint32_t subdivisions;
    uint32_t passes;
};
inline constexpr Uuid schema = Uuid{{0xf3, 0xf7, 0xeb, 0x6c, 0xd0, 0xc1, 0x5d, 0x46, 0x8f, 0xc7, 0x00, 0x3c, 0x63, 0x1e, 0x80, 0xda}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xeb, 0x1f, 0xca, 0x4a, 0x8b, 0xe0, 0x48, 0xdb, 0x84, 0x86, 0x08, 0x19, 0x54, 0x6e, 0xdd, 0x50}}, Data{0x1.b333340000000p-1f, 0x1.d2f1aa0000000p-1f, 0x1.6e147a0000000p+0f, 0x1.5333340000000p+2f, 0x1.8000000000000p+2f, 0x1.6666660000000p+0f, 3u, 0x1.99999a0000000p-5f, 0x1.8000000000000p-1f, 7u, 4u}},
}};
inline constexpr const Resource<Data>& Pleat = all[0];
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
