#pragma once
// Compiled Footing.orr  e147b67830bbd10aa8afb74d177d7fc731c078993221c4dd2c9ef8c86a880bf3
#include "Engine/Core/Resource.hpp"
namespace orra::resources::Footing {
struct Data {
    float hold;
    float slide;
    float wetRatio;
    float snowRatio;
    float peakWeight;
};
inline constexpr Uuid schema = Uuid{{0x94, 0xb0, 0x99, 0x82, 0x4e, 0x9c, 0x58, 0xa9, 0xbc, 0x8d, 0xc3, 0x2a, 0x8c, 0xc4, 0x00, 0x80}};
inline constexpr std::array<Resource<Data>, 3> all{{
    {Uuid{{0xfa, 0x68, 0x4d, 0xf4, 0x0c, 0x91, 0x42, 0xd8, 0x9a, 0xfd, 0x18, 0xac, 0x63, 0x91, 0x4b, 0x35}}, Data{0x1.eb851e0000000p-1f, 0x1.99999a0000000p-1f, 0x1.28f5c20000000p-1f, 0x1.99999a0000000p-2f, 0x1.4ccccc0000000p+1f}},
    {Uuid{{0x5e, 0xf6, 0x82, 0x1f, 0x13, 0x05, 0x48, 0x7b, 0xb7, 0x2a, 0x3c, 0x50, 0x0b, 0xc9, 0x67, 0x67}}, Data{0x1.70a3d80000000p-1f, 0x1.2e147a0000000p-1f, 0x1.428f5c0000000p-1f, 0x1.ae147a0000000p-2f, 0x1.a666660000000p+0f}},
    {Uuid{{0x97, 0x73, 0xf7, 0x67, 0x0c, 0xc3, 0x41, 0xf9, 0xbb, 0x6d, 0x28, 0x9d, 0xd3, 0x80, 0x0c, 0x55}}, Data{0x1.cccccc0000000p-2f, 0x1.51eb860000000p-2f, 0x1.6147ae0000000p-1f, 0x1.19999a0000000p-1f, 0x1.b333340000000p+0f}},
}};
inline constexpr const Resource<Data>& Tread = all[0];
inline constexpr const Resource<Data>& Palm = all[1];
inline constexpr const Resource<Data>& Drape = all[2];
inline constexpr std::array<uint16_t, 3> sortedKeys{1, 2, 0};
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
