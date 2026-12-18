#pragma once
// Compiled LipRelief.orr  822c056309ca4fc2ff33a06dced23b08d9e89d539aec530ebb160b5ed208cbc7
#include "Engine/Core/Resource.hpp"
namespace orra::resources::LipRelief {
struct Data {
    float startMm;
    float crestMm;
    float releaseMm;
    float endMm;
    float returnMm;
    float halfHeightMm;
    float incline;
    float recessMm;
    float fullDepthMm;
    float fadeDepthMm;
    float fullHeightMm;
    float fadeHeightMm;
    float fanAltitudeMm;
};
inline constexpr Uuid schema = Uuid{{0xce, 0xdd, 0x4e, 0x3a, 0x61, 0xac, 0x50, 0xf8, 0x9b, 0xa2, 0x16, 0xd6, 0x97, 0x95, 0xf9, 0x4f}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x16, 0xc8, 0x64, 0xc6, 0x6c, 0xf1, 0x42, 0x63, 0x83, 0xb4, 0x15, 0x49, 0x7f, 0xec, 0x07, 0x04}}, Data{0x1.14cccc0000000p+4f, 0x1.2ccccc0000000p+4f, 0x1.4000000000000p+4f, 0x1.5000000000000p+4f, 0x1.851eb80000000p-3f, 0x1.2e147a0000000p-1f, 0x1.47ae140000000p-4f, 0x1.cac0840000000p-6f, 0x1.a3d70a0000000p-1f, 0x1.8666660000000p+1f, 0x1.0a3d700000000p+0f, 0x1.8000000000000p+1f, 0x1.0624de0000000p-9f}},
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
