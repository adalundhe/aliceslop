#pragma once
#include "CoreMinimal.h"

struct FOrraInput
{
    FVector Dir{};
    bool Jump=false, Attack=false, Heavy=false, Evade=false, Guard=false, Use=false, Grapple=false,
        Sprint=false, Dive=false, Ascend=false, Sneak=false, Tonic=false, Distract=false;
    float Yaw=0, Pitch=0, ForwardAxis=0, RightAxis=0;
    bool Roll=false, Burst=false, Strafe=false, Soak=false;
};
enum class EProp : uint8 { Winch, Tank, Valve, Bell, Rest, Cache, Trap, Note, Letter };
struct FOrraProp
{
    EProp Kind;
    FVector Pos;
    FString Label;
    bool Used=false;
};
struct FOrraPiece
{
    FString Asset;
    FVector Pos, Size;
    FRotator Rot;
    FLinearColor Tint;
    int32 Gate;
    uint8 Floor=0;
};
struct FAnchor { FVector Pos; int32 Gate; };
struct FMark { FVector Pos; FString Text; };
struct FOrraEvent
{
    FVector Pos;
    FLinearColor Color;
    float End;
    FString Text;
};
namespace Orra
{
    inline FVector Forward(float Yaw) {return FRotator(0,Yaw,0).Vector();}
    inline float Turn(float From, float To, float Alpha) {return From+FMath::FindDeltaAngleDegrees(From,To)*FMath::Clamp(Alpha,0.f,1.f);}
    inline bool In(float A,float Lo,float Hi) {return A>=Lo && A<=Hi;}
    const TCHAR* Title(uint8 Kind);
    const TCHAR* Model(uint8 Kind);
}
