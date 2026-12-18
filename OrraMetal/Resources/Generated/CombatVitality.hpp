#pragma once
// Compiled CombatVitality.orr  a77e60579a649c541d8759bff093bdd5b57f5a9994cc69972ba609973903115c
#include "Engine/Core/Resource.hpp"
namespace orra::resources::CombatVitality {
struct Data {
    uint32_t windowUnits;
    uint32_t delayUnits;
    uint32_t poisonUnits;
    uint32_t vampirismUnits;
    uint32_t curseUnits;
    uint32_t chillUnits;
    uint32_t poisonLossPerUnit;
    uint32_t vampirismLossPerUnit;
    uint32_t quietGainPerUnit;
    uint32_t chillGainPerUnit;
    uint32_t openDivisor;
    uint32_t vampirismDivisor;
    uint32_t vampirismCap;
};
inline constexpr Uuid schema = Uuid{{0x83, 0x8b, 0xbe, 0x45, 0xe6, 0x58, 0x54, 0x26, 0xac, 0x85, 0xb2, 0xd0, 0xba, 0xc3, 0x74, 0xe0}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x9d, 0x86, 0x0d, 0xdd, 0xf5, 0x85, 0x4e, 0xae, 0x98, 0x1e, 0x7b, 0x23, 0x85, 0x3e, 0xcd, 0x54}}, Data{240u, 480u, 720u, 1440u, 960u, 600u, 2u, 1u, 3u, 1u, 2u, 3u, 500u}},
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
