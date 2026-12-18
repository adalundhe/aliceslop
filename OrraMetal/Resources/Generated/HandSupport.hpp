#pragma once
// Compiled HandSupport.orr  cf36ab1288fd97bbd0fbd025d2869d429b312980b74563f9e239957ed2d73cea
#include "Engine/Core/Resource.hpp"
namespace orra::resources::HandSupport {
struct Data {
    float extentCm;
    float lowCm;
    float highCm;
    float carpusRatio;
    float padRatio;
    float padOffset;
    float skinCm;
    float foldRatio;
    float resistance;
    float cushionCm;
    float releaseRadS;
    float releaseCmS;
    float torsoCm;
    float wristCm;
    float forecastS;
    float approachCm;
    float damping;
};
inline constexpr Uuid schema = Uuid{{0xd2, 0x67, 0xc6, 0xd5, 0xd4, 0xcd, 0x57, 0xba, 0x96, 0x4d, 0xab, 0x18, 0xd0, 0x8b, 0x6e, 0x5a}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x7c, 0x8f, 0x6f, 0xca, 0x06, 0xdc, 0x4e, 0x5d, 0xbf, 0xa9, 0x53, 0x77, 0x32, 0x20, 0xb0, 0x65}}, Data{0x1.6a00000000000p+7f, 0x0.0p+0f, 0x1.2700000000000p+8f, 0x1.70a3d80000000p-2f, 0x1.47ae140000000p-2f, 0x1.0a3d700000000p-1f, 0x1.28f5c20000000p-1f, 0x1.5c28f60000000p-2f, 0x1.4000000000000p+1f, 0x1.0000000000000p+2f, 0x1.49999a0000000p+3f, 0x1.2c00000000000p+8f, 0x1.0000000000000p+4f, 0x1.2800000000000p+4f, 0x1.ba5e360000000p-6f, 0x1.a000000000000p+4f, 0x1.e147ae0000000p-1f}},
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
