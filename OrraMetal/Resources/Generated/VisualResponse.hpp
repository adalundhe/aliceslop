#pragma once
// Compiled VisualResponse.orr  b0c99ed5045661c8c54e299def8b58464090f861ed2b8864c77eaa9b2cbf28d7
#include "Engine/Core/Resource.hpp"
namespace orra::resources::VisualResponse {
struct Data {
    float orientQuietSec;
    float orientUrgentSec;
    float prepareQuietSec;
    float prepareUrgentSec;
    float changeQuietSec;
    float changeUrgentSec;
    float memorySec;
};
inline constexpr Uuid schema = Uuid{{0x3e, 0x55, 0xa8, 0xfd, 0xe4, 0x40, 0x5d, 0xe0, 0x95, 0x28, 0x21, 0xf9, 0x24, 0xb0, 0x0e, 0x36}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xa3, 0xe2, 0x0c, 0x54, 0xa9, 0x56, 0x43, 0x7a, 0xad, 0x02, 0x94, 0x87, 0xdd, 0x9c, 0x40, 0x56}}, Data{0x1.9581060000000p-3f, 0x1.147ae20000000p-3f, 0x1.0000000000000p-2f, 0x1.6872b00000000p-3f, 0x1.d70a3e0000000p-4f, 0x1.2f1aa00000000p-4f, 0x1.eb851e0000000p-4f}},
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
