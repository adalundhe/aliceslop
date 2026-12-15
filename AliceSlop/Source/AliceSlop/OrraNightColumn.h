#pragma once
#include "CoreMinimal.h"
#include "OrraNightCurve.h"

// Actor space in cm. Lumbar starts at 0, thoracic at 5, cervical at 17.
// 24 is the skull cradle, 25 is its tip.
namespace OrraNightColumn
{
    struct FFrame { FVector Point[26]; };
    #include "OrraListeningColumn.inl"
    #include "OrraTurnColumn.inl"
    static_assert(UE_ARRAY_COUNT(Listening)==192 && UE_ARRAY_COUNT(Turn)==108);

    inline FFrame AtFrame(double Frame, bool Turning, double Weight)
    {
        if(Weight<=0.)return Listening[0];
        const FFrame* Keys=Turning?Turn:Listening;
        const int Count=int(Turning?UE_ARRAY_COUNT(Turn):UE_ARRAY_COUNT(Listening));
        const FOrraNightCurve C(Frame-(Turning?129.:97.),Count);
        if(C.U==0. && Weight>=1.)return Keys[C.A];
        FFrame Pose;
        for(int K=0;K<26;++K)
        {
            const FVector P=C.Read([&](int I){return Keys[I].Point[K];});
            Pose.Point[K]=Weight>=1.?P:FMath::Lerp(Listening[0].Point[K],P,Weight);
        }
        return Pose;
    }
}
