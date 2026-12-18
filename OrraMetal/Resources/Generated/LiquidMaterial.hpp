#pragma once
// Compiled LiquidMaterial.orr  ef2807ce4fa13f44277c90387668354203e6fb0cb90e4c9dd6a0b0f93826d696
#include "Engine/Core/Resource.hpp"
namespace orra::resources::LiquidMaterial {
struct Data {
    uint32_t law;
    uint32_t vaporLaw;
    uint32_t viscosityLaw;
    float salinityGkg;
    float minK;
    float maxK;
    float referenceK;
    float densityKgM3;
    float expansionPerK;
    float bulkPa;
    float viscosityPaS;
    float viscosityActivationK;
    float tensionNm;
    float tensionSlopeNmK;
    float cpJkgK;
    float cpSlope;
    float conductivityWmK;
    float conductivitySlope;
    float freezingK;
    float fusionJkg;
    float boilReferenceK;
    float latentJkg;
    float molarKg;
    float refractiveIndex;
};
inline constexpr Uuid schema = Uuid{{0x1e, 0xb9, 0x23, 0x30, 0x57, 0xac, 0x5a, 0x93, 0x8a, 0x4d, 0x57, 0x4f, 0x40, 0x45, 0x9e, 0xd7}};
inline constexpr std::array<Resource<Data>, 6> all{{
    {Uuid{{0x39, 0xc6, 0x2f, 0x93, 0x26, 0xbd, 0x4b, 0xa6, 0xb1, 0x49, 0xd8, 0x3f, 0x76, 0x12, 0xa5, 0x37}}, Data{1u, 1u, 0u, 0x0.0p+0f, 0x1.fa4ccc0000000p+7f, 0x1.7f26660000000p+8f, 0x1.2526660000000p+8f, 0x1.f31ae20000000p+9f, 0x1.b21c480000000p-13f, 0x1.03e0520000000p+31f, 0x1.068e060000000p-10f, 0x0.0p+0f, 0x1.29f16c0000000p-4f, 0x0.0p+0f, 0x1.0580000000000p+12f, 0x0.0p+0f, 0x1.322d0e0000000p-1f, 0x0.0p+0f, 0x1.11270a0000000p+8f, 0x1.45bb800000000p+18f, 0x1.751fd20000000p+8f, 0x1.1370800000000p+21f, 0x1.2729820000000p-6f, 0x1.553f7c0000000p+0f}},
    {Uuid{{0xae, 0x28, 0x0e, 0x2d, 0x78, 0xef, 0x41, 0x8b, 0x83, 0xc4, 0x37, 0x8f, 0x88, 0xf9, 0x78, 0xd0}}, Data{1u, 1u, 0u, 0x1.1800000000000p+5f, 0x1.0f26660000000p+8f, 0x1.7f26660000000p+8f, 0x1.2526660000000p+8f, 0x1.0033340000000p+10f, 0x1.0d7bea0000000p-12f, 0x1.122e6e0000000p+31f, 0x1.1a11240000000p-10f, 0x0.0p+0f, 0x1.2de00e0000000p-4f, 0x0.0p+0f, 0x1.f340000000000p+11f, 0x0.0p+0f, 0x1.2e147a0000000p-1f, 0x0.0p+0f, 0x1.0f3d700000000p+8f, 0x1.45bb800000000p+18f, 0x1.75a3d80000000p+8f, 0x1.1370800000000p+21f, 0x1.2729820000000p-6f, 0x1.56c8b40000000p+0f}},
    {Uuid{{0x86, 0xbd, 0xad, 0x40, 0xf8, 0x90, 0x4d, 0xef, 0x92, 0x65, 0xab, 0x58, 0xf7, 0x26, 0xde, 0xcb}}, Data{2u, 2u, 1u, 0x0.0p+0f, 0x1.1126660000000p+8f, 0x1.6ea1480000000p+8f, 0x1.2526660000000p+8f, 0x1.8b2f5c0000000p+9f, 0x1.3554760000000p-10f, 0x1.9ed92c0000000p+29f, 0x1.36e71c0000000p-10f, 0x1.b370d80000000p+10f, 0x1.6d5cfa0000000p-6f, -0x1.6052500000000p-14f, 0x1.2c00000000000p+11f, 0x1.e000000000000p+2f, 0x1.5e35400000000p-3f, -0x1.cd5f9a0000000p-13f, 0x1.3e00000000000p+7f, 0x1.a5e0000000000p+16f, 0x1.5f80000000000p+8f, 0x1.a081000000000p+19f, 0x1.7964860000000p-5f, 0x1.5c6a7e0000000p+0f}},
    {Uuid{{0xfc, 0xcd, 0x98, 0xd5, 0xb5, 0x03, 0x4e, 0xe4, 0xa8, 0x4c, 0xf6, 0x04, 0x25, 0xe8, 0x6b, 0xbb}}, Data{2u, 3u, 2u, 0x0.0p+0f, 0x1.1126660000000p+8f, 0x1.7526660000000p+8f, 0x1.2526660000000p+8f, 0x1.3b53340000000p+10f, 0x1.07b7840000000p-11f, 0x1.0e9ae80000000p+32f, 0x1.69f0c40000000p+0f, 0x0.0p+0f, 0x1.03afb80000000p-4f, -0x1.7119480000000p-14f, 0x1.2c36660000000p+11f, 0x1.5e76c80000000p+1f, 0x1.23d70a0000000p-2f, 0x1.10a1380000000p-13f, 0x1.23cccc0000000p+8f, 0x1.84ac000000000p+17f, 0x1.1980000000000p+9f, 0x1.a004000000000p+19f, 0x1.79375e0000000p-4f, 0x1.7916880000000p+0f}},
    {Uuid{{0x63, 0xa6, 0xc5, 0xb9, 0x2e, 0x33, 0x42, 0xd2, 0xb5, 0xf2, 0x30, 0x2f, 0xfd, 0x1a, 0x76, 0x54}}, Data{2u, 0u, 3u, 0x0.0p+0f, 0x1.1126660000000p+8f, 0x1.7526660000000p+8f, 0x1.2a26660000000p+8f, 0x1.db00000000000p+9f, 0x1.187e7c0000000p-10f, 0x1.dcd6500000000p+29f, 0x1.374bc60000000p-6f, 0x1.a71f9e0000000p+10f, 0x1.5182aa0000000p-6f, 0x0.0p+0f, 0x1.9000000000000p+10f, 0x0.0p+0f, 0x1.23571e0000000p-3f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x1.66a1620000000p+0f}},
    {Uuid{{0x6d, 0xf3, 0xf1, 0x89, 0xaf, 0x48, 0x46, 0x8c, 0xbe, 0xa1, 0x22, 0xc7, 0x3b, 0xc8, 0x74, 0x70}}, Data{2u, 0u, 3u, 0x0.0p+0f, 0x1.1126660000000p+8f, 0x1.7526660000000p+8f, 0x1.2a26660000000p+8f, 0x1.e300000000000p+9f, 0x1.f751040000000p-11f, 0x1.dcd6500000000p+29f, 0x1.8bac720000000p-4f, 0x1.b2d7800000000p+10f, 0x1.566cf40000000p-6f, 0x0.0p+0f, 0x1.7700000000000p+10f, 0x0.0p+0f, 0x1.3d0bfa0000000p-3f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x0.0p+0f, 0x1.670a3e0000000p+0f}},
}};
inline constexpr const Resource<Data>& FreshWater = all[0];
inline constexpr const Resource<Data>& Seawater = all[1];
inline constexpr const Resource<Data>& Ethanol = all[2];
inline constexpr const Resource<Data>& Glycerol = all[3];
inline constexpr const Resource<Data>& Silicone20 = all[4];
inline constexpr const Resource<Data>& Silicone100 = all[5];
inline constexpr std::array<uint16_t, 6> sortedKeys{0, 4, 5, 2, 1, 3};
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
