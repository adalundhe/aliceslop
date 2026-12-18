#pragma once
// Compiled NailContour.orr  dac3935539bae24c290e65f3f595c8cde3483a5ece37aadbfe78be60e4bafaae
#ifdef __METAL_VERSION__
namespace orra { namespace resources {
namespace NailContour {
struct Data {
    float3 bedBaseCm;
    float3 bedEndCm;
    float bedRadiusCm;
    float3 rimBaseCm;
    float3 rimEndCm;
    float rimRadiusCm;
    float extentCm;
};
struct Entry { Data data; };
constant Entry LeftThumb = {Data{float3{-0x1.10340a0000000p+0f, 0x1.ffda400000000p-6f, -0x1.00114e0000000p-3f}, float3{-0x1.7f94420000000p-2f, 0x1.36a4000000000p-8f, -0x1.b4d37c0000000p-3f}, 0x1.28effe0000000p-1f, float3{0x1.5c219e0000000p-4f, -0x1.881e480000000p-4f, 0x1.25907e0000000p-3f}, float3{0x1.4c90820000000p-3f, 0x1.2722180000000p-3f, 0x1.17f9500000000p-4f}, 0x1.4160520000000p-3f, 0x1.a6e9780000000p+0f}};
constant Entry LeftIndex = {Data{float3{-0x1.2628aa0000000p+0f, -0x1.b5a6400000000p-8f, -0x1.27589e0000000p-5f}, float3{-0x1.2d4bf00000000p-2f, -0x1.beb1820000000p-11f, -0x1.9e8f6c0000000p-4f}, 0x1.ada9000000000p-2f, float3{0x1.9257860000000p-4f, -0x1.5b30720000000p-4f, 0x1.b9d7fe0000000p-4f}, float3{0x1.8cf4a60000000p-4f, 0x1.3733a80000000p-4f, 0x1.cdf58c0000000p-4f}, 0x1.2ebe5a0000000p-3f, 0x1.91eb860000000p+0f}};
constant Entry LeftMiddle = {Data{float3{-0x1.2db61c0000000p+0f, -0x1.8a3b580000000p-6f, -0x1.53ac500000000p-8f}, float3{-0x1.2c19c20000000p-2f, 0x1.7dae820000000p-9f, -0x1.5aaf780000000p-4f}, 0x1.b4c37e0000000p-2f, float3{0x1.d7de0e0000000p-4f, -0x1.48e3680000000p-4f, 0x1.ee45c40000000p-4f}, float3{0x1.cfe79e0000000p-4f, 0x1.63dc480000000p-4f, 0x1.0110a20000000p-3f}, 0x1.33671a0000000p-3f, 0x1.9b22d00000000p+0f}};
constant Entry LeftRing = {Data{float3{-0x1.1e2fe00000000p+0f, -0x1.f57b420000000p-8f, -0x1.c921460000000p-6f}, float3{-0x1.1641700000000p-2f, 0x1.bb8c320000000p-10f, -0x1.7b54a00000000p-4f}, 0x1.966adc0000000p-2f, float3{0x1.93597a0000000p-4f, -0x1.253c9a0000000p-4f, 0x1.a851220000000p-4f}, float3{0x1.905e1c0000000p-4f, 0x1.098e540000000p-4f, 0x1.c8a9bc0000000p-4f}, 0x1.2700040000000p-3f, 0x1.8418940000000p+0f}};
constant Entry LeftLittle = {Data{float3{-0x1.e8bd660000000p-1f, -0x1.4456720000000p-7f, -0x1.40c62e0000000p-5f}, float3{-0x1.0422460000000p-2f, 0x1.4595360000000p-9f, -0x1.a2d5180000000p-4f}, 0x1.7096bc0000000p-2f, float3{0x1.0f91a40000000p-4f, -0x1.1f12800000000p-5f, 0x1.3077cc0000000p-4f}, float3{0x1.173a7a0000000p-4f, 0x1.170f7c0000000p-5f, 0x1.4283d40000000p-4f}, 0x1.2f59040000000p-3f, 0x1.50e5600000000p+0f}};
constant Entry RightThumb = {Data{float3{-0x1.dad6020000000p-1f, -0x1.1040c00000000p-5f, -0x1.448cb40000000p-1f}, float3{-0x1.1633260000000p-1f, 0x1.14b05c0000000p-4f, -0x1.dbdf0a0000000p-3f}, 0x1.55b9c80000000p-1f, float3{0x1.22c3ca0000000p-3f, 0x1.af7a0c0000000p-4f, -0x1.41205c0000000p-6f}, float3{0x1.e61d000000000p-5f, -0x1.1e29300000000p-3f, 0x1.650a460000000p-4f}, 0x1.6440f20000000p-3f, 0x1.cac0840000000p+0f}};
constant Entry RightIndex = {Data{float3{-0x1.16b7ba0000000p+0f, 0x1.8024b40000000p-4f, -0x1.7a8c580000000p-3f}, float3{-0x1.6bfec20000000p-2f, -0x1.af965c0000000p-5f, 0x1.1dcb580000000p-5f}, 0x1.f73e240000000p-2f, float3{0x1.27d4e00000000p-3f, 0x1.e826240000000p-4f, 0x1.3dab5c0000000p-6f}, float3{0x1.3527e60000000p-3f, 0x1.228dca0000000p-7f, -0x1.8442840000000p-4f}, 0x1.36c1e40000000p-3f, 0x1.99db220000000p+0f}};
constant Entry RightMiddle = {Data{float3{-0x1.1d26960000000p+0f, 0x1.7c4e300000000p-3f, -0x1.6f6dfc0000000p-3f}, float3{-0x1.6a55080000000p-2f, -0x1.0e6d160000000p-4f, 0x1.722e1a0000000p-7f}, 0x1.038b040000000p-1f, float3{0x1.35c7480000000p-3f, 0x1.9e939e0000000p-4f, 0x1.0b2a6c0000000p-5f}, float3{0x1.4125140000000p-3f, 0x1.5e4e6a0000000p-6f, -0x1.cd887e0000000p-4f}, 0x1.4411c20000000p-3f, 0x1.a6a7f00000000p+0f}};
constant Entry RightRing = {Data{float3{-0x1.102d280000000p+0f, 0x1.29cbac0000000p-6f, -0x1.92de440000000p-3f}, float3{-0x1.59b90e0000000p-2f, -0x1.1926420000000p-7f, 0x1.3ed3100000000p-5f}, 0x1.d2541e0000000p-2f, float3{0x1.1f05ea0000000p-3f, 0x1.3ded6c0000000p-4f, -0x1.09dbec0000000p-4f}, float3{0x1.2085b20000000p-3f, -0x1.b75a740000000p-5f, -0x1.4460ee0000000p-4f}, 0x1.2e6d160000000p-3f, 0x1.89ba5e0000000p+0f}};
constant Entry RightLittle = {Data{float3{-0x1.dd42600000000p-1f, -0x1.992c8c0000000p-7f, 0x1.5b078e0000000p-6f}, float3{-0x1.f008a60000000p-3f, 0x1.7460240000000p-9f, -0x1.45d95e0000000p-4f}, 0x1.8287c20000000p-2f, float3{0x1.a5c4ec0000000p-4f, -0x1.ab5c3a0000000p-5f, 0x1.69856a0000000p-4f}, float3{0x1.ae7d560000000p-4f, 0x1.43f5fa0000000p-6f, 0x1.93d74e0000000p-4f}, 0x1.2eb91c0000000p-3f, 0x1.4f9db20000000p+0f}};
} } }
#else
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::NailContour {
struct Data {
    simd_float3 bedBaseCm;
    simd_float3 bedEndCm;
    float bedRadiusCm;
    simd_float3 rimBaseCm;
    simd_float3 rimEndCm;
    float rimRadiusCm;
    float extentCm;
};
inline constexpr Uuid schema = Uuid{{0x11, 0x3e, 0x05, 0x5d, 0x31, 0xf7, 0x52, 0x2f, 0x81, 0x19, 0x91, 0xa5, 0xda, 0x56, 0x4c, 0x7f}};
inline constexpr std::array<Resource<Data>, 10> all{{
    {Uuid{{0x8a, 0x6e, 0x0c, 0x47, 0xf6, 0xe7, 0x51, 0x3c, 0x97, 0xbc, 0x8c, 0x8a, 0x59, 0xa7, 0x27, 0x7d}}, Data{simd_float3{-0x1.10340a0000000p+0f, 0x1.ffda400000000p-6f, -0x1.00114e0000000p-3f}, simd_float3{-0x1.7f94420000000p-2f, 0x1.36a4000000000p-8f, -0x1.b4d37c0000000p-3f}, 0x1.28effe0000000p-1f, simd_float3{0x1.5c219e0000000p-4f, -0x1.881e480000000p-4f, 0x1.25907e0000000p-3f}, simd_float3{0x1.4c90820000000p-3f, 0x1.2722180000000p-3f, 0x1.17f9500000000p-4f}, 0x1.4160520000000p-3f, 0x1.a6e9780000000p+0f}},
    {Uuid{{0x46, 0x7f, 0xd9, 0x18, 0xea, 0x52, 0x59, 0x93, 0xa1, 0x80, 0xf7, 0xee, 0xc1, 0x29, 0x96, 0x0f}}, Data{simd_float3{-0x1.2628aa0000000p+0f, -0x1.b5a6400000000p-8f, -0x1.27589e0000000p-5f}, simd_float3{-0x1.2d4bf00000000p-2f, -0x1.beb1820000000p-11f, -0x1.9e8f6c0000000p-4f}, 0x1.ada9000000000p-2f, simd_float3{0x1.9257860000000p-4f, -0x1.5b30720000000p-4f, 0x1.b9d7fe0000000p-4f}, simd_float3{0x1.8cf4a60000000p-4f, 0x1.3733a80000000p-4f, 0x1.cdf58c0000000p-4f}, 0x1.2ebe5a0000000p-3f, 0x1.91eb860000000p+0f}},
    {Uuid{{0x6c, 0x68, 0xdc, 0xe4, 0xf9, 0x39, 0x51, 0xff, 0xb1, 0x28, 0x0d, 0x8d, 0x18, 0x80, 0x8b, 0x8e}}, Data{simd_float3{-0x1.2db61c0000000p+0f, -0x1.8a3b580000000p-6f, -0x1.53ac500000000p-8f}, simd_float3{-0x1.2c19c20000000p-2f, 0x1.7dae820000000p-9f, -0x1.5aaf780000000p-4f}, 0x1.b4c37e0000000p-2f, simd_float3{0x1.d7de0e0000000p-4f, -0x1.48e3680000000p-4f, 0x1.ee45c40000000p-4f}, simd_float3{0x1.cfe79e0000000p-4f, 0x1.63dc480000000p-4f, 0x1.0110a20000000p-3f}, 0x1.33671a0000000p-3f, 0x1.9b22d00000000p+0f}},
    {Uuid{{0x48, 0x7f, 0x6f, 0x5a, 0xcc, 0xfe, 0x51, 0xd3, 0x9d, 0xc5, 0xa7, 0x5a, 0xa3, 0xfd, 0x9f, 0xfc}}, Data{simd_float3{-0x1.1e2fe00000000p+0f, -0x1.f57b420000000p-8f, -0x1.c921460000000p-6f}, simd_float3{-0x1.1641700000000p-2f, 0x1.bb8c320000000p-10f, -0x1.7b54a00000000p-4f}, 0x1.966adc0000000p-2f, simd_float3{0x1.93597a0000000p-4f, -0x1.253c9a0000000p-4f, 0x1.a851220000000p-4f}, simd_float3{0x1.905e1c0000000p-4f, 0x1.098e540000000p-4f, 0x1.c8a9bc0000000p-4f}, 0x1.2700040000000p-3f, 0x1.8418940000000p+0f}},
    {Uuid{{0x7e, 0x4d, 0x14, 0xfe, 0x92, 0xa6, 0x52, 0xa8, 0xa2, 0x76, 0x2b, 0x5c, 0xc0, 0x51, 0xfe, 0x26}}, Data{simd_float3{-0x1.e8bd660000000p-1f, -0x1.4456720000000p-7f, -0x1.40c62e0000000p-5f}, simd_float3{-0x1.0422460000000p-2f, 0x1.4595360000000p-9f, -0x1.a2d5180000000p-4f}, 0x1.7096bc0000000p-2f, simd_float3{0x1.0f91a40000000p-4f, -0x1.1f12800000000p-5f, 0x1.3077cc0000000p-4f}, simd_float3{0x1.173a7a0000000p-4f, 0x1.170f7c0000000p-5f, 0x1.4283d40000000p-4f}, 0x1.2f59040000000p-3f, 0x1.50e5600000000p+0f}},
    {Uuid{{0x0b, 0xa3, 0xe1, 0x6e, 0x55, 0x01, 0x5f, 0x86, 0x85, 0x8a, 0xca, 0xd4, 0x0f, 0x4b, 0xd6, 0xa2}}, Data{simd_float3{-0x1.dad6020000000p-1f, -0x1.1040c00000000p-5f, -0x1.448cb40000000p-1f}, simd_float3{-0x1.1633260000000p-1f, 0x1.14b05c0000000p-4f, -0x1.dbdf0a0000000p-3f}, 0x1.55b9c80000000p-1f, simd_float3{0x1.22c3ca0000000p-3f, 0x1.af7a0c0000000p-4f, -0x1.41205c0000000p-6f}, simd_float3{0x1.e61d000000000p-5f, -0x1.1e29300000000p-3f, 0x1.650a460000000p-4f}, 0x1.6440f20000000p-3f, 0x1.cac0840000000p+0f}},
    {Uuid{{0xed, 0xc2, 0xc5, 0xdf, 0x43, 0x66, 0x51, 0xc7, 0xa0, 0x4f, 0x6c, 0xbb, 0x1c, 0xb2, 0xce, 0x0a}}, Data{simd_float3{-0x1.16b7ba0000000p+0f, 0x1.8024b40000000p-4f, -0x1.7a8c580000000p-3f}, simd_float3{-0x1.6bfec20000000p-2f, -0x1.af965c0000000p-5f, 0x1.1dcb580000000p-5f}, 0x1.f73e240000000p-2f, simd_float3{0x1.27d4e00000000p-3f, 0x1.e826240000000p-4f, 0x1.3dab5c0000000p-6f}, simd_float3{0x1.3527e60000000p-3f, 0x1.228dca0000000p-7f, -0x1.8442840000000p-4f}, 0x1.36c1e40000000p-3f, 0x1.99db220000000p+0f}},
    {Uuid{{0x1a, 0x61, 0xc6, 0x95, 0x90, 0x01, 0x52, 0xac, 0xb1, 0x55, 0x51, 0xc4, 0xec, 0x18, 0xa5, 0x31}}, Data{simd_float3{-0x1.1d26960000000p+0f, 0x1.7c4e300000000p-3f, -0x1.6f6dfc0000000p-3f}, simd_float3{-0x1.6a55080000000p-2f, -0x1.0e6d160000000p-4f, 0x1.722e1a0000000p-7f}, 0x1.038b040000000p-1f, simd_float3{0x1.35c7480000000p-3f, 0x1.9e939e0000000p-4f, 0x1.0b2a6c0000000p-5f}, simd_float3{0x1.4125140000000p-3f, 0x1.5e4e6a0000000p-6f, -0x1.cd887e0000000p-4f}, 0x1.4411c20000000p-3f, 0x1.a6a7f00000000p+0f}},
    {Uuid{{0x2f, 0x42, 0x64, 0xd0, 0xf1, 0x18, 0x57, 0x78, 0xa8, 0xbe, 0x69, 0xf3, 0x3d, 0x07, 0x79, 0x6e}}, Data{simd_float3{-0x1.102d280000000p+0f, 0x1.29cbac0000000p-6f, -0x1.92de440000000p-3f}, simd_float3{-0x1.59b90e0000000p-2f, -0x1.1926420000000p-7f, 0x1.3ed3100000000p-5f}, 0x1.d2541e0000000p-2f, simd_float3{0x1.1f05ea0000000p-3f, 0x1.3ded6c0000000p-4f, -0x1.09dbec0000000p-4f}, simd_float3{0x1.2085b20000000p-3f, -0x1.b75a740000000p-5f, -0x1.4460ee0000000p-4f}, 0x1.2e6d160000000p-3f, 0x1.89ba5e0000000p+0f}},
    {Uuid{{0x57, 0xb4, 0x65, 0xfd, 0x04, 0xda, 0x5a, 0x47, 0x82, 0x7e, 0x74, 0x51, 0x19, 0x10, 0x43, 0x5a}}, Data{simd_float3{-0x1.dd42600000000p-1f, -0x1.992c8c0000000p-7f, 0x1.5b078e0000000p-6f}, simd_float3{-0x1.f008a60000000p-3f, 0x1.7460240000000p-9f, -0x1.45d95e0000000p-4f}, 0x1.8287c20000000p-2f, simd_float3{0x1.a5c4ec0000000p-4f, -0x1.ab5c3a0000000p-5f, 0x1.69856a0000000p-4f}, simd_float3{0x1.ae7d560000000p-4f, 0x1.43f5fa0000000p-6f, 0x1.93d74e0000000p-4f}, 0x1.2eb91c0000000p-3f, 0x1.4f9db20000000p+0f}},
}};
inline constexpr const Resource<Data>& LeftThumb = all[0];
inline constexpr const Resource<Data>& LeftIndex = all[1];
inline constexpr const Resource<Data>& LeftMiddle = all[2];
inline constexpr const Resource<Data>& LeftRing = all[3];
inline constexpr const Resource<Data>& LeftLittle = all[4];
inline constexpr const Resource<Data>& RightThumb = all[5];
inline constexpr const Resource<Data>& RightIndex = all[6];
inline constexpr const Resource<Data>& RightMiddle = all[7];
inline constexpr const Resource<Data>& RightRing = all[8];
inline constexpr const Resource<Data>& RightLittle = all[9];
inline constexpr std::array<uint16_t, 10> sortedKeys{5, 7, 8, 1, 3, 9, 2, 4, 0, 6};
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
#endif
