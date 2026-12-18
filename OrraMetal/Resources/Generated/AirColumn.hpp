#pragma once
// Compiled AirColumn.orr  f996a444923c33a37bbe41adf50bb97e38daf073abaf572b934e41ae092d5246
#include "Engine/Core/Resource.hpp"
namespace orra::resources::AirColumn {
struct Data {
    float pressurePa;
    float dryR;
    float vapourR;
    float referenceC;
};
inline constexpr Uuid schema = Uuid{{0xde, 0xea, 0xf7, 0x84, 0x82, 0x1f, 0x5c, 0xbb, 0x8a, 0x31, 0x9d, 0xd1, 0x7a, 0xf5, 0x11, 0x4d}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x32, 0x22, 0x25, 0x09, 0x6f, 0xed, 0x45, 0x27, 0x81, 0x94, 0x0c, 0x2a, 0x5d, 0x86, 0x46, 0x8f}}, Data{0x1.8bcd000000000p+16f, 0x1.1f0ccc0000000p+8f, 0x1.cd80000000000p+8f, 0x1.4000000000000p+4f}},
}};
inline constexpr const Resource<Data>& Coastal = all[0];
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
