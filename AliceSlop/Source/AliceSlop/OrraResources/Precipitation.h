#pragma once
// Compiled Precipitation.orr  12116dd7aea1889ed18f7084bb5413396ddd6d11ed6289674436d5333e86dc6c
#include "OrraResource.h"
namespace orra::resources::Precipitation {
struct Data {
    float peakMmPerHour;
    float weatherSecondsPerSecond;
    float dryRelativeHumidity;
    float wetRelativeHumidity;
};
inline constexpr Uuid schema = Uuid{{0x92, 0x19, 0x3f, 0x18, 0xff, 0xa1, 0x56, 0xe2, 0x95, 0x30, 0x1a, 0xdf, 0x7a, 0x45, 0x6a, 0xf7}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xec, 0xee, 0x4a, 0x00, 0x40, 0xfd, 0x47, 0x7e, 0x94, 0x00, 0xae, 0x31, 0x95, 0x7f, 0x45, 0xe9}}, Data{0x1.9333340000000p+4f, 0x1.4000000000000p+4f, 0x1.4ccccc0000000p-1f, 0x1.e51eb80000000p-1f}},
}};
inline constexpr const Resource<Data>& CoastalShower = all[0];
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
