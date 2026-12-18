#pragma once
// Compiled SkeletonBind.orr  84701b5d57f98105c4e2e81f720d478dc0b2d9055f1334cde6d6ec46a9e74124
#include "Engine/Core/Resource.hpp"
#include <simd/simd.h>
namespace orra::resources::SkeletonBind {
struct Data {
    simd_float3 hipCentreCm;
    simd_float3 waistCm;
    simd_float3 lumbarCm;
    simd_float3 ribsCm;
    simd_float3 neckCm;
    simd_float3 headCm;
    simd_float3 headTailCm;
    simd_float3 leftClavicleCm;
    simd_float3 leftShoulderCm;
    simd_float3 leftElbowCm;
    simd_float3 leftWristCm;
    simd_float3 leftHandTailCm;
    simd_float3 leftHipCm;
    simd_float3 leftKneeCm;
    simd_float3 leftAnkleCm;
    simd_float3 leftBootTailCm;
    simd_float3 rightClavicleCm;
    simd_float3 rightShoulderCm;
    simd_float3 rightElbowCm;
    simd_float3 rightWristCm;
    simd_float3 rightHandTailCm;
    simd_float3 rightHipCm;
    simd_float3 rightKneeCm;
    simd_float3 rightAnkleCm;
    simd_float3 rightBootTailCm;
};
inline constexpr Uuid schema = Uuid{{0x3f, 0xe2, 0x0c, 0x01, 0x75, 0xb7, 0x5f, 0x08, 0xb0, 0xb2, 0x9f, 0x6e, 0x35, 0x1b, 0x6f, 0x6c}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0xdb, 0x7b, 0x61, 0xae, 0x48, 0x10, 0x4d, 0x01, 0x82, 0x3f, 0x50, 0xb7, 0x0e, 0x77, 0xa1, 0xaa}}, Data{simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.5800000000000p+6f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.8c00000000000p+6f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.b800000000000p+6f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.e800000000000p+6f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.0e00000000000p+7f}, simd_float3{0x1.99999a0000000p-3f, 0x0.0p+0f, 0x1.1e999a0000000p+7f}, simd_float3{0x0.0p+0f, 0x0.0p+0f, 0x1.3c00000000000p+7f}, simd_float3{0x1.0000000000000p+2f, -0x1.6666660000000p+0f, 0x1.1000000000000p+7f}, simd_float3{-0x1.0000000000000p+0f, -0x1.f800000000000p+3f, 0x1.0f33340000000p+7f}, simd_float3{-0x1.f0a3d80000000p+1f, -0x1.5ea3d80000000p+4f, 0x1.aecccc0000000p+6f}, simd_float3{0x1.007ae20000000p+3f, -0x1.aac49c0000000p+4f, 0x1.62ac080000000p+6f}, simd_float3{0x1.6d47ae0000000p+3f, -0x1.aac49c0000000p+4f, 0x1.3aac080000000p+6f}, simd_float3{0x0.0p+0f, -0x1.19999a0000000p+3f, 0x1.5800000000000p+6f}, simd_float3{0x1.3333340000000p+0f, -0x1.19999a0000000p+3f, 0x1.8a66660000000p+5f}, simd_float3{-0x1.99999a0000000p-1f, -0x1.19999a0000000p+3f, 0x1.4000000000000p+3f}, simd_float3{0x1.a000000000000p+3f, -0x1.19999a0000000p+3f, 0x1.8000000000000p+1f}, simd_float3{0x1.0000000000000p+2f, 0x1.6666660000000p+0f, 0x1.1000000000000p+7f}, simd_float3{-0x1.0000000000000p+0f, 0x1.f800000000000p+3f, 0x1.0f33340000000p+7f}, simd_float3{-0x1.f0a3d80000000p+1f, 0x1.5ea3d80000000p+4f, 0x1.aecccc0000000p+6f}, simd_float3{0x1.007ae20000000p+3f, 0x1.aac49c0000000p+4f, 0x1.62ac080000000p+6f}, simd_float3{0x1.6d47ae0000000p+3f, 0x1.aac49c0000000p+4f, 0x1.3aac080000000p+6f}, simd_float3{0x0.0p+0f, 0x1.19999a0000000p+3f, 0x1.5800000000000p+6f}, simd_float3{0x1.3333340000000p+0f, 0x1.19999a0000000p+3f, 0x1.8a66660000000p+5f}, simd_float3{-0x1.99999a0000000p-1f, 0x1.19999a0000000p+3f, 0x1.4000000000000p+3f}, simd_float3{0x1.a000000000000p+3f, 0x1.19999a0000000p+3f, 0x1.8000000000000p+1f}}},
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
