#pragma once
#include "CoreMinimal.h"
#include "OrraNightCurve.h"

// The input is the local NP01 position after NC02 bind restoration.
// Spin.RotateVector(Point)+Shift maps it to the posed skull's local space.
// NC01 order: neck, cervical.06 down to cervical.01, then identity head.
namespace OrraNightCervical
{
    struct FFrame { FQuat Spin[7]; FVector Shift[7]; };
    #include "OrraListeningCervical.inl"
    #include "OrraTurnCervical.inl"
    static_assert(UE_ARRAY_COUNT(Listening)==192 && UE_ARRAY_COUNT(Turn)==108);

    template<int N>
    inline FFrame Sample(const FFrame (&Keys)[N],double Time)
    {
        const FOrraNightCurve C(Time,N);
        if(C.U==0.)return Keys[C.A];
        FFrame Pose;
        // Interpolate the position of the bind pivot. Interpolating the
        // raw translation would pull it along a 152 cm radius on a turn.
        const FVector Pivot(0.,0.,151.8);
        for(int J=0;J<7;++J)
        {
            Pose.Spin[J]=C.Read([&](int I){return Keys[I].Spin[J];});
            const FVector Point=C.Read([&](int I){return Keys[I].Spin[J].RotateVector(Pivot)+Keys[I].Shift[J];});
            Pose.Shift[J]=Point-Pose.Spin[J].RotateVector(Pivot);
        }
        return Pose;
    }

    inline FFrame AtFrame(double Frame,bool Turning)
    {
        return Turning?Sample(Turn,Frame-129.):Sample(Listening,Frame-97.);
    }
}
