#pragma once
// Compiled InterfaceTransfer.orr  aa09d7204c5fb943e8d44b4509f5085e1ca2d894ec91baf01213ac10e73df1e6
#include "Engine/Core/Resource.hpp"
namespace orra::resources::InterfaceTransfer {
struct Data {
    float aerationFraction;
    float outgoingFraction;
    float volumeLimit;
    float radiusRatio;
    float capMobilitySeconds;
};
inline constexpr Uuid schema = Uuid{{0xca, 0x68, 0x38, 0xa3, 0x5f, 0x24, 0x53, 0x33, 0x83, 0x56, 0x82, 0xb0, 0x60, 0xa9, 0x59, 0x26}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xee, 0xc7, 0xc6, 0xfc, 0x51, 0x0c, 0x45, 0xd6, 0x97, 0x50, 0x8b, 0x78, 0x09, 0x40, 0x6c, 0xc6}}, Data{0x1.89374c0000000p-9f, 0x1.47ae140000000p-7f, 0x1.c28f5c0000000p-5f, 0x1.1eb8520000000p-4f, 0x1.99999a0000000p-5f}},
}};
inline constexpr const Resource<Data>& FreeSurface = all[0];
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
