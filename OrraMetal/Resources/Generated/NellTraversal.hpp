#pragma once
// Compiled NellTraversal.orr  ae61af1abd2d771b937c3f16a3ac346134ae289c9231ad2ff3c3dab915594657
#include "Resource.hpp"
namespace orra::resources::NellTraversal {
struct Data {
    float lowerPerSecond;
    float risePerSecond;
    float minimumSinkSeconds;
    float runoutBlendSeconds;
    float landingRecoverySeconds;
    float deckRecoverySeconds;
    float catchSeconds;
    float airCatchSeconds;
    float hangHoldSeconds;
    float shimmySeconds;
    float shimmyReachCm;
    float shimmyExtraCm;
    float pullSeconds;
    float lowerFromDeckSeconds;
    float ladderMountSeconds;
    float ladderStepSeconds;
    float ladderEaseSeconds;
    float ladderOverSeconds;
    float ladderBoardSeconds;
    float ladderLeaveSeconds;
    float ladderSwayCm;
    float ladderHandOffsetCm;
    float ladderBootOffsetCm;
    float ladderFirstStart;
    float ladderFirstEnd;
    float ladderSecondStart;
    float ladderSecondEnd;
    float lipHandOffsetCm;
    float lipBootOffsetCm;
    float vaultSoloOffsetCm;
    float vaultPairOffsetCm;
    float vaultBaseSpeedCmS;
    float vaultApproachGain;
    float vaultFastSeconds;
    float vaultSlowSeconds;
    float vaultExitCm;
    float vaultExtraExitCm;
    float vaultSpeedCarry;
    float vaultMinimumExitCmS;
    uint32_t vaultRotationLength;
    uint32_t vaultRightIndex;
    uint32_t vaultPairIndex;
    float vaultReferenceHeightCm;
    float vaultYieldCm;
    float vaultHeelDrawCm;
    float vaultLaunchClearanceCm;
    float vaultLaunchLeadSeconds;
    float vaultLoadingShare;
    float vaultRunningPalmFraction;
};
inline constexpr Uuid schema = Uuid{{0xf7, 0xb8, 0xab, 0x81, 0x71, 0x74, 0x5d, 0x0e, 0xa4, 0xfe, 0xc6, 0x33, 0x00, 0xc9, 0xee, 0x54}};
inline constexpr std::array<Resource<Data>, 1> all{{
    {Uuid{{0x9a, 0xa5, 0x30, 0xf1, 0xb5, 0x3a, 0x4b, 0xc7, 0xaa, 0x26, 0xb9, 0x30, 0xf9, 0x7e, 0x0d, 0x91}}, Data{0x1.f000000000000p+3f, 0x1.9666660000000p+3f, 0x1.3333340000000p-2f, 0x1.bbbbbc0000000p-3f, 0x1.bbbbbc0000000p-4f, 0x1.7777780000000p-3f, 0x1.570a3e0000000p-1f, 0x1.5c28f60000000p-2f, 0x1.5555560000000p-3f, 0x1.23d70a0000000p-1f, 0x1.3000000000000p+4f, 0x1.4000000000000p+2f, 0x1.23d70a0000000p+0f, 0x1.7ae1480000000p+0f, 0x1.1eb8520000000p-1f, 0x1.a3d70a0000000p-2f, 0x1.0a3d700000000p-3f, 0x1.051eb80000000p+0f, 0x1.547ae20000000p+0f, 0x1.eb851e0000000p-2f, 0x1.6666660000000p+1f, 0x1.a000000000000p+3f, 0x1.6000000000000p+3f, 0x1.c28f5c0000000p-5f, 0x1.e147ae0000000p-2f, 0x1.0f5c280000000p-1f, 0x1.e147ae0000000p-1f, 0x1.4000000000000p+4f, 0x1.0000000000000p+4f, 0x1.0000000000000p+4f, 0x1.4000000000000p+4f, 0x1.6800000000000p+7f, 0x1.2e147a0000000p-1f, 0x1.1eb8520000000p-1f, 0x1.c7ae140000000p-1f, 0x1.8800000000000p+6f, 0x1.d000000000000p+4f, 0x1.b851ec0000000p-1f, 0x1.a400000000000p+6f, 7u, 2u, 4u, 0x1.4a00000000000p+6f, 0x1.e000000000000p+2f, 0x1.8000000000000p+4f, 0x1.2000000000000p+5f, 0x1.99999a0000000p-4f, 0x1.a3d70a0000000p-2f, 0x1.0f5c280000000p-1f}},
}};
inline constexpr const Resource<Data>& Dancer = all[0];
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
