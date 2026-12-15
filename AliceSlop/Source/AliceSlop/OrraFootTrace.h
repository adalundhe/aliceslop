#pragma once
#include "CoreMinimal.h"

// Per actor, in simulation seconds. Plant each pad once during rollover.
// A stored impression never inherits subsequent boot or camera motion.
struct FOrraFootTrace
{
    struct FPad
    {
        FVector Centre=FVector::ZeroVector, Along=FVector::ForwardVector;
        int32 Deck=INDEX_NONE;
        float Weight=0.f;
    };
    struct FMark
    {
        FPad Pad;
        int32 Zone;
        float Start, Water, Impact;
        float Life() const {return Water>.03f ? .65f+1.61f*Water : .41f;}
    };
    struct FContact
    {
        float Gap=0.f, LastPlant=-1.f;
        uint8 Pressed=7;
    } Boots[2];
    TArray<FMark> Marks;
    float Last=-1.f;
    int32 Deaths=-1;

    void Begin(float Now,bool Cut,int32 Respawns)
    {
        if(Cut || Deaths!=Respawns || Now<Last || Now-Last>.25f)
        {
            Marks.Reset();
            Boots[0]=Boots[1]=FContact{};
            Last=-1.f;
            Deaths=Respawns;
        }
        Marks.RemoveAllSwap([Now](const FMark& M){return Now-M.Start>=M.Life();},EAllowShrinking::No);
    }

    void Plant(int32 Side,float Now,float Gap,const FPad (&Pads)[3],float Water,
               float Speed,float Landing,bool Grounded)
    {
        if(Now==Last)return;
        FContact& Boot=Boots[Side];
        const float Down=(Last>=0.f && Boot.Gap<7.f)?(Boot.Gap-Gap)/FMath::Max(.001f,Now-Last):0.f;
        Boot.Gap=Gap;
        // Require true clearance between plants. A rolling toe, idle sway
        // or a repeated render at the same simulation time cannot retrigger.
        if(Gap>1.85f){Boot.Pressed=0; return;}
        if(!Grounded || Last<0.f || Boot.Pressed==7 || Gap>.70f)return;
        if(Boot.Pressed==0 && Now-Boot.LastPlant<.115f)return;
        if(Boot.Pressed!=0 && Now-Boot.LastPlant>.24f)return;
        int32 First=0;
        for(int32 K=1;K<3;++K)if(Pads[K].Weight>Pads[First].Weight)First=K;
        for(int32 J=0;J<3;++J)
        {
            const int32 K=(First+J)%3;
            const FPad& Pad=Pads[K];
            if((Boot.Pressed&(1<<K)) || Pad.Weight<.048f || Pad.Deck==INDEX_NONE)continue;
            float Impact=0.f;
            if(!Boot.Pressed)
            {
                Boot.LastPlant=Now;
                const float Drive=FMath::Max3(.42f*Speed,Down,Landing);
                Impact=FMath::SmoothStep(44.f,324.f,Drive);
            }
            Boot.Pressed|=uint8(1<<K);
            if(Water<=.03f && Impact<.05f)continue;
            if(Marks.Num()>=36)Marks.RemoveAt(0,1,EAllowShrinking::No);
            Marks.Add(FMark{Pad,K,Now,Water,Impact});
        }
    }
};
