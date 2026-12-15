#pragma once
#include "OrraResponse.h"
#include "OrraAxialData.h"
#include "OrraMuscleData.h"
#include "OrraMotor.h"

namespace Orra
{
// Twelve paired-side channels. The short multifidus slips retain their
// individual lengths even though each side shares an excitation signal.
struct FAxialRecruitment
{
    static constexpr int Channels=12;
    FMotorUnit Motor[40];
    float Loss[UE_ARRAY_COUNT(OrraTissue::Axial)+2*UE_ARRAY_COUNT(OrraTissue::Wall)]{};
    double Lengths[40]{};
    // Three paired transverse wraps tension the wall rather than
    // contributing a fictitious long moment arm across the spine.
    FMotorUnit Wall[3][2];
    double ArcRatio[3][2]{}, Tension[3][2]{};
    FResponse Rigidity;
    FRotator Net=FRotator::ZeroRotator;
    double Stretch[Channels]{}, Rate[Channels]{};
    double Fullness[2]{}, Shortest=1., Longest=1.;
    bool Measured=false;

    void Advance(const float* Demand,const float (&WallDrive)[3][2],float Brace,float Dt,bool Cut,FRotator (&Torque)[18])
    {
        if(Cut)
        {
            Measured=false;
            Rigidity.Reset(Brace);
        }
        double Total=0.;
        const double Hold=Rigidity.Step(Brace,48.f,Dt);
        // Reference loads in N for the calibrated 54 kg bind. Keep these
        // independent of a changed tissue volume or strength. Force from
        // each slip acts only across the joints it actually spans.
        static constexpr double ReferenceN[]={410.,74.,208.,166.,0.,156.};
        static constexpr double SlipN[]={50.,47.,44.,48.,55.,64.,60.,55.,51.,46.,42.,37.,32.,27.,23.};
        double Recruited[Channels]{},Capacity[Channels]{};
        double PullN[Channels][17]{},RatedN[Channels][17]{};
        for(int I=0;I<40;I++)
        {
            const auto& Path=OrraMuscle::Axial[I];
            const auto& U=OrraTissue::Axial[I];
            const int J=Path.Group;
            const double Force=Motor[I].Advance(U,Demand[J],Measured?Lengths[I]:1.,Dt,Cut,1.-Loss[I]);
            const double Reference=J/2==4?SlipN[Path.Start]:ReferenceN[J/2];
            Recruited[J]+=U.PeakN*(1.-Loss[I])*Motor[I].Activation;
            Capacity[J]+=Reference;
            // Short slips contribute only where they cross the joint.
            for(int K=Path.Start;K<Path.End;K++)
            {
                PullN[J][K]+=Force;
                RatedN[J][K]+=Reference;
            }
        }
        for(int J=0;J<Channels;J++)Total+=Recruited[J]/Capacity[J];
        // The same co-contraction term as nell_spine.py, including opposing
        // muscles that brace the ribs without producing a net rotation.
        double WallLoad=0.;
        for(int Region=0;Region<3;++Region)
            for(int Side=0;Side<2;++Side)
            {
                const auto& U=OrraTissue::Wall[Region][Side];
                const double Length=Measured?ArcRatio[Region][Side]:1.;
                const double Force=Wall[Region][Side].Advance(U,WallDrive[Region][Side],Length,Dt,Cut,1.-Loss[UE_ARRAY_COUNT(OrraTissue::Axial)+Region*2+Side]);
                Tension[Region][Side]=FMath::Clamp(Force/U.PeakN,0.,1.25);
                WallLoad+=Force;
            }
        const double Impedance=1.+.98*Hold+.24*Total+.0011*WallLoad;
        for(int J=0;J<Channels;++J)
        {
            const FRotator* Pull=J<10?OrraAxial::Pull[J]:OrraMuscle::Rectus[J-10];
            for(int K=0;K<17;K++)
                if(RatedN[J][K]>0.)Torque[K+1]+=Pull[K]*(PullN[J][K]/(Impedance*RatedN[J][K]));
        }
        for(int K=1;K<=17;K++)Torque[K]+=Torque[K-1];
        Net=Torque[17];
    }

    void Measure(const FSwing (&Links)[18],float Dt)
    {
        // Sample after the articulated solve. Measure in the source rig's
        // own cm coordinates, before fitting the costume's longer bind.
        const auto* P=OrraAxial::Spine;
        FVector Centre[18]{};
        for(int K=1;K<=17;++K)
            Centre[K]=Centre[K-1]+FQuat::Slerp(Links[K-1].Basis,Links[K].Basis,.5).RotateVector(P[K]-P[K-1]);
        // Integrate over the curved surface of the abdomen. Each point
        // follows its own lumbar or costal frame, including the wrap
        // below the pelvis origin. A rigid turn preserves the whole arc.
        for(int R=0;R<3;++R)for(int Side=0;Side<2;++Side)
        {
            FVector PreviousPoint{};
            double Arc=0.;
            for(int J=0;J<7;++J)
            {
                const FVector V=OrraMuscle::Wall[R][Side][J];
                int K=0;
                while(K<16 && P[K+1].Z<V.Z)++K;
                const double T=FMath::Clamp((V.Z-P[K].Z)/(P[K+1].Z-P[K].Z),0.,1.);
                const FQuat Q=FQuat::Slerp(Links[K].Basis,Links[K+1].Basis,T);
                const FVector At=FMath::Lerp(Centre[K],Centre[K+1],T)+Q.RotateVector(V-FMath::Lerp(P[K],P[K+1],T));
                if(J)Arc+=FVector::Dist(PreviousPoint,At);
                PreviousPoint=At;
            }
            const auto& U=OrraTissue::Wall[R][Side];
            ArcRatio[R][Side]=Arc/(100.*(U.OptimalM+U.SlackM));
        }
        double Sum[Channels]{}, Mass[Channels]{};
        Shortest=10.;
        Longest=0.;
        for(int I=0;I<40;I++)
        {
            const auto& Line=OrraMuscle::Axial[I];
            const auto& Span=Line.Span;
            const int A=Line.Start, B=Line.End;
            const FVector Origin=Centre[A]+Links[A].Basis.RotateVector(Span.A-P[A]);
            const FVector End=Centre[B]+Links[B].Basis.RotateVector(Span.B-P[B]);
            const double Length=FVector::Distance(Origin,End)/Span.Rest;
            Lengths[I]=Length;
            const double Volume=OrraTissue::Axial[I].MuscleKg;
            Sum[Line.Group]+=Length*Volume;
            Mass[Line.Group]+=Volume;
            Shortest=FMath::Min(Shortest,Length);
            Longest=FMath::Max(Longest,Length);
        }
        for(int J=0;J<Channels;++J)
        {
            const double Length=Sum[J]/Mass[J];
            Rate[J]=Measured && Dt>0.f?(Length-Stretch[J])/Dt:0.;
            Stretch[J]=Length;
        }
        Measured=true;
        for(int I=0;I<2;I++)
        {
            // Constant-volume shortening of the abdominal wall. Blend its
            // lateral and anterior fibres underneath the fitted bodice.
            const double L=.25*Stretch[4+I]+.35*Stretch[6+I]+.40*Stretch[10+I];
            Fullness[I]=FMath::Clamp(1./FMath::Sqrt(FMath::Max(L,.55))-1.,-.055,.085);
        }
    }
};
}
