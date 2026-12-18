#pragma once
// Compiled CarriedReach.orr  ef21f311ca9bffe1bde333adfcf90507e8b8c8ad353d22b7aa2b6d8f9b3ec260
#include "Engine/Core/Resource.hpp"
namespace orra::resources::CarriedReach {
struct Data {
    float softRad;
    float fullRad;
    float rollRad;
    float opposeRad;
    float biasRad;
    float guideRad;
    float spanTurnRad;
    float flightClearRad;
    float flightTrailRad;
    float flightSettleRad;
    float flightSweepRad;
    float flightFoldRad;
};
inline constexpr Uuid schema = Uuid{{0xb6, 0xbb, 0x3a, 0xf5, 0x63, 0x6d, 0x52, 0x8e, 0x89, 0x69, 0xf5, 0x05, 0xf3, 0x2a, 0x19, 0x99}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x7c, 0xf4, 0xb4, 0x2d, 0xac, 0x19, 0x4e, 0xa9, 0x90, 0xb9, 0x78, 0x65, 0xea, 0x2d, 0xb3, 0xf7}}, Data{0x1.3333340000000p-1f, 0x1.570a3e0000000p+0f, 0x1.70a3d80000000p-2f, 0x1.99999a0000000p-3f, 0x1.99999a0000000p-4f, 0x1.5c28f60000000p-2f, 0x1.47ae140000000p-1f, 0x1.8f5c280000000p-3f, 0x1.0624de0000000p-3f, 0x1.60418a0000000p-3f, 0x1.ae147a0000000p-3f, 0x1.3d70a40000000p-2f}},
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
