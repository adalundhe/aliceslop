#pragma once
// Compiled CombatEvasion.orr  ae72bc818a2bf670766b4f49fa7c6b2fe6d55ee33b5d570fe8aafcc7badc2562
#include "Engine/Core/Resource.hpp"
namespace orra::resources::CombatEvasion {
struct Data {
    bool roll;
    uint32_t duration;
    float form;
    float legFloor;
    float coreFloor;
    float armFloor;
};
inline constexpr Uuid schema = Uuid{{0x8e, 0x28, 0xc4, 0x33, 0x2f, 0x9b, 0x5d, 0x86, 0xad, 0x5d, 0xea, 0x33, 0xf9, 0xf0, 0x67, 0x99}};
inline constexpr std::array<Resource<Data>, 2> all{{
    {Uuid{{0x5e, 0xf2, 0x1d, 0x0f, 0x35, 0xb3, 0x47, 0x9a, 0xa7, 0x9e, 0x8d, 0x4f, 0xf9, 0x0a, 0xe1, 0x6e}}, Data{false, 104u, 0x1.1eb8520000000p-2f, 0x1.1eb8520000000p-2f, 0x1.eb851e0000000p-3f, 0x0.0p+0f}},
    {Uuid{{0x07, 0x32, 0x02, 0x05, 0x3b, 0xf9, 0x47, 0x68, 0x98, 0x26, 0xc6, 0x89, 0xcc, 0x38, 0x8d, 0xae}}, Data{true, 112u, 0x1.47ae140000000p-2f, 0x1.5c28f60000000p-2f, 0x1.6666660000000p-2f, 0x1.3333340000000p-2f}},
}};
inline constexpr const Resource<Data>& ShortStep = all[0];
inline constexpr const Resource<Data>& ShoulderRoll = all[1];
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
