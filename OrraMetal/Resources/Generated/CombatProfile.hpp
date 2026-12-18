#pragma once
// Compiled CombatProfile.orr  e0f5eb930698eb2b7c09ebac16a8589f2ec2ad5b4899d3971d87ecfe1e29844a
#include "Engine/Core/Resource.hpp"
namespace orra::resources::CombatProfile {
struct Data {
    float localPoints;
    float bodyPoints;
    float strainPoints;
    float blockScale;
    float resistAt;
};
inline constexpr Uuid schema = Uuid{{0x88, 0x0c, 0x97, 0x1c, 0xd6, 0x04, 0x50, 0xf6, 0xa8, 0x63, 0xe0, 0xa8, 0x0c, 0xa7, 0xb5, 0x24}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x3d, 0x1d, 0xbf, 0x9e, 0xdd, 0xfb, 0x45, 0xed, 0x84, 0xc2, 0x31, 0x9b, 0xdb, 0xb5, 0x98, 0xea}}, Data{0x1.8600000000000p+10f, 0x1.5400000000000p+9f, 0x1.0e00000000000p+9f, 0x1.3333340000000p-2f, 0x1.0000000000000p-1f}},
}};
inline constexpr const Resource<Data>& Standard = all[0];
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
