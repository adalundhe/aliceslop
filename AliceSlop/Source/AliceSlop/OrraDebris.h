#pragma once
#include "CoreMinimal.h"

// Local to one view. Decoration never consumes simulation randomness or
// raises a second AI noise for an event already heard by the witnesses.
struct FOrraDebris
{
    enum class EKind : uint8 { Slate, Gilt, Leaf, Mist };
    struct FChip
    {
        FVector P{}, V{}, Normal=FVector::UpVector;
        FLinearColor Dye{};
        float Age=0, Life=0, Length=0, Width=0, Heading=0, Spin=0, Tilt=0;
        int32 Support=INDEX_NONE;
        EKind Kind=EKind::Slate;
        bool Wet=false;
    };

    TArray<FChip> Pieces;
    FRandomStream Scatter{58063};
    int32 LastImpact=0, Deaths=0;
    float PreviousTime=-1, LastDash=0, LastStep=0, LastLanding=0, LastClink=-1;
};
