#pragma once
#include "OrraSim.h"
#include "Math/RandomStream.h"

namespace Orra
{
// Geometric visibility in the rehearsal set. OrraArt builds the Yard from
// these same oriented boxes, including trim and recessed window panes.
// Collision alone stops at the blank plane in front of a gallery window.
struct FSceneGaze
{
    enum EMode : uint8 { Unset, Quiet, Recover, Travel, Approach, Transfer, Watch };
    EMode Mode=Unset;
    FRandomStream Survey{451};
    FVector Point{};
    FVector2f LastCue{};
    float Hold=0, Heading=0;
    int32 Piece=INDEX_NONE;
    bool CheckGround=false;

    static int32 FirstHit(const FOrraSim& S,FVector Origin,FVector Unit,FVector& Hit)
    {
        double Range=1.e8;
        int32 Found=INDEX_NONE;
        for(int32 I=0;I<S.Set.Num();++I)
        {
            const auto& P=S.Set[I];
            const FVector D=P.Pos-Origin;
            const double Along=D|Unit;
            const double Nearest=FMath::Clamp(Along,0.,Range);
            if((D-Nearest*Unit).SizeSquared()>.25*P.Size.SizeSquared() || !S.On(P.Gate))continue;
            if(P.Asset!=TEXT("box") && P.Asset!=TEXT("yardpane"))continue;
            const FQuat World=P.Rot.Quaternion();
            const FVector Centre=World.UnrotateVector(D);
            const FVector Ray=World.UnrotateVector(Unit);
            double Enter=0.,Exit=Range;
            for(int K=0;K<3;++K)
            {
                const double Extent=P.Size[K]*.5;
                if(FMath::Abs(Ray[K])<1.e-9)
                {
                    if(FMath::Abs(Centre[K])>Extent){Exit=-1.;break;}
                    continue;
                }
                const double A=(Centre[K]-Extent)/Ray[K],B=(Centre[K]+Extent)/Ray[K];
                Enter=FMath::Max(Enter,FMath::Min(A,B));
                Exit=FMath::Min(Exit,FMath::Max(A,B));
                if(Enter>Exit)break;
            }
            if(Enter>Exit || Enter>=Range)continue;
            Found=I;
            Range=Enter;
        }
        if(Found>=0)Hit=Origin+Unit*Range;
        return Found;
    }

    // Hold a landmark in world space, including as the skull moves. During
    // a hand glance follow the existing eased cue, then reacquire the set.
    // A ray into open sky or an unreachable surface leaves the eyes parallel.
    FVector Sample(const FOrraSim& S,FVector Origin,FQuat Facing,EMode State,float Ahead,
        float Demand,float Dt,FVector2f Cue,FVector TransferRay)
    {
        const bool Standing=State==Quiet || State==Recover;
        const bool Changed=State!=Mode;
        const bool Gesture=Standing && !Cue.Equals(LastCue,.001f);
        const bool Turn=FMath::Abs(Ahead-Heading)>7.f;
        const bool Acquiring=Changed || Hold<=0.f || (!Standing && Turn);
        Mode=State;
        Hold-=Dt;
        LastCue=Cue;
        FVector Local=Facing.UnrotateVector(Point-Origin);
        const bool Passed=Local.X<65. || FMath::Abs(Local.Y)>.82*Local.X ||
            FMath::Abs(Local.Z)>.45*Local.X;
        const bool Select=Acquiring || Passed || Gesture || State==Transfer;
        if(Select)
        {
            float Yaw=Ahead,Pitch=0;
            if(Standing)
            {
                // Quiet thoughts supply a landmark that holds, then jumps.
                // The scene sets the actual depth and remains fixed on a hold.
                Yaw=Cue.X;
                Pitch=Cue.Y-1.f-(State==Recover?4.5f*Demand:0.f);
                Hold=6.f;
            }
            else
            {
                const float Speed=float(S.Nell.Vel.Size2D());
                const float Run=FMath::SmoothStep(80.f,510.f,Speed);
                const float Work=FMath::Max(Run,Demand);
                const float Spread=State==Watch?2.f:FMath::Lerp(14.f,3.f,Work);
                Yaw+=Survey.FRandRange(-Spread,Spread);
                // Alternate an inspection of upcoming footing with a farther
                // view along the route. Speed extends preview distance.
                CheckGround=State==Approach ||
                    (State==Travel && !CheckGround && Survey.FRand()<.38f+.43f*Work);
                const float PreviewCm=FMath::Max(440.f,Speed*Survey.FRandRange(1.30f,1.94f));
                Pitch=CheckGround?-FMath::RadiansToDegrees(FMath::Atan2(
                    float(Origin.Z-S.Nell.Pos.Z),PreviewCm)):Survey.FRandRange(-3.2f,2.3f);
                if(State==Approach)Pitch-=5.f*FMath::SmoothStep(.48f,.95f,1.f-S.LandingIn);
                Hold=Survey.FRandRange(.73f,1.56f)*(1.f-.43f*Work);
            }
            Heading=Ahead;
            Local=State==Transfer?TransferRay:FRotator(Pitch,Yaw,0.).Vector();
        }
        const FVector Unit=Facing.RotateVector(Local.GetSafeNormal());
        // Recheck the ray for occlusion and gates. Only the first surface
        // can be selected. Keep the exact anchor between acquisitions.
        FVector Hit{};
        const int32 Index=FirstHit(S,Origin,Unit,Hit);
        if(Index<0 || FVector::DistSquared(Hit,Origin)<38.*38.)
        {
            Piece=INDEX_NONE;
            Point=Origin+Unit*1.e8;
            return Facing.UnrotateVector(Unit)*1.e8;
        }
        if(Select || Index!=Piece || !Point.Equals(Hit,.01))Point=Hit;
        Piece=Index;
        return Facing.UnrotateVector(Point-Origin);
    }
};
}
