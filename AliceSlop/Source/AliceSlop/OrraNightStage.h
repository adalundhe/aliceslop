#pragma once
#include "CoreMinimal.h"
#include "OrraNightCurve.h"

// Measurements from the source armature and optics, in facing space.
// The head frame is also the local basis used by the fibre simulation.
namespace OrraNightStage
{
    struct FStage
    {
        FVector Skull; FQuat Head;
        FVector Collar; FQuat Neck;
        FVector Left; FQuat SleeveL;
        FVector Right; FQuat SleeveR;
        FVector Chest; FQuat Ribs;
        FVector Eye; FQuat Camera;
    };
    #include "OrraListeningStage.inl"
    #include "OrraTurnStage.inl"
    template<int N>
    inline FStage Sample(const FStage (&Keys)[N],double Time)
    {
        const FOrraNightCurve C(Time,N);
        auto Read=[&](auto Field){return C.Read([&](int I){return Keys[I].*Field;});};
        return {Read(&FStage::Skull),Read(&FStage::Head),Read(&FStage::Collar),Read(&FStage::Neck),
                Read(&FStage::Left),Read(&FStage::SleeveL),Read(&FStage::Right),Read(&FStage::SleeveR),
                Read(&FStage::Chest),Read(&FStage::Ribs),Read(&FStage::Eye),Read(&FStage::Camera)};
    }
    inline FStage At(double Frame,bool Turning)
    {
        return Turning?Sample(Turn,Frame-129.):Sample(Listening,Frame-97.);
    }
}
