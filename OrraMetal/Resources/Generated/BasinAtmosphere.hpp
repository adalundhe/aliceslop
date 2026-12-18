#pragma once
// Compiled BasinAtmosphere.orr  138ab2a3b8c364e8cdb8ec29db2ce03eb1870730587ca7175d53df531c3c296d
#include "Engine/Core/Resource.hpp"
namespace orra::resources::BasinAtmosphere {
struct Data {
    float airCpJkgK;
    float stanton;
    float dalton;
    float solarAlbedo;
    float longwaveEmissivity;
    float extinctionPerM;
    float diffuseShare;
    float overcastLoss;
    float brutsaert;
    float iceAlbedo;
};
inline constexpr Uuid schema = Uuid{{0xe7, 0x60, 0x3d, 0x4e, 0xce, 0x25, 0x57, 0x71, 0xb4, 0xca, 0x76, 0xb2, 0x83, 0xfe, 0x08, 0x15}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x39, 0xad, 0xc1, 0x04, 0xc7, 0xde, 0x4e, 0xe1, 0xae, 0x54, 0x71, 0xd8, 0x8b, 0x13, 0x54, 0x14}}, Data{0x1.f680000000000p+9f, 0x1.6f00680000000p-10f, 0x1.0624de0000000p-10f, 0x1.1eb8520000000p-4f, 0x1.f0a3d80000000p-1f, 0x1.8000000000000p+0f, 0x1.70a3d80000000p-3f, 0x1.75c2900000000p-1f, 0x1.3d70a40000000p+0f, 0x1.0000000000000p-1f}},
}};
inline constexpr const Resource<Data>& Estuary = all[0];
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
