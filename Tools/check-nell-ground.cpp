// Exercise the actual Yard stride, pelvis, boot and arm swing targets without
// loading Unreal. Only the scalar math and vector storage used by this header are
// provided here. Final bone, skirt and sole positions need a live review.
#include "../AliceSlop/Source/AliceSlop/OrraGroundStep.h"
#include "../AliceSlop/Source/AliceSlop/OrraMovementScore.h"

int main()
{
    // A one-degree correction during final descent must not exchange
    // the incoming leg. Cross the ambiguous direction in both orders.
    float SteeringError=0;
    for(float Speed:{118.f,240.f,304.f,540.f})
    for(float Sign:{-1.f,1.f})
    {
        float Prior=0,Boot=0;
        Orra::TrackContact(-Sign,{FVector(0,-Sign*Speed,0),FVector(1,0,0),0},.28f,Boot);
        if(Boot!=0)return 8;
        for(int K=0;K<20;++K)
        {
            const float S=.425f+Sign*(K%2==0?.0075f:-.0075f);
            const Orra::FYardStride G({Speed*std::sqrt(1.f-S*S),Speed*S,0},{1,0,0},0);
            const float Next=Orra::TrackContact(S,G,.165f-K/120.f,Boot);
            if(Boot!=-Sign)return 9;
            if(K)SteeringError=std::max(SteeringError,std::abs(Next-Prior));
            Prior=Next;
        }
    }
    std::printf("Peak receiving phase change %.3f degrees\n",SteeringError*180/PI);
    if(SteeringError>.1f)return 7;
    // Reproduce the final approach with a held facing. A small change in
    // velocity at commitment can place the new target half a gait away.
    // Check both boots at the integrated phase of the first grounded tick.
    constexpr float Dt=1.f/120.f;
    int Landings=0,Missed=0;
    float WorstDelay=0,PeakStep=0,LastStep=0;
    for(float Speed:{118.f,240.f,304.f,420.f,540.f})
    for(float Sign:{-1.f,1.f})
    for(int TickOffset=1;TickOffset<=100;++TickOffset)
    {
        auto Cycle=[&](float S){
            return Orra::FYardStride({Speed*std::sqrt(1.f-S*S),Speed*S,0},{1,0,0},0);
        };
        const float Before=.425f-Sign*.002f,After=.425f+Sign*.002f;
        float Phase=Orra::ContactPhase(Before,Cycle(Before)),Boot=0;
        const auto Ground=Cycle(After);
        const float Offset=TickOffset*.01f;
        for(int K=int(Orra::ReceiveStart/Dt-Offset);K>=0;--K)
        {
            const float Until=(K+Offset)*Dt;
            const float Target=Orra::TrackContact(After,Ground,Until,Boot);
            const float Next=Orra::AdvanceLandingPhase(Phase,Target,Until,Dt);
            const float Change=std::abs(Next-Phase);
            PeakStep=std::max(PeakStep,Change);
            if(!K)LastStep=std::max(LastStep,Change);
            Phase=Next;
        }
        if(Boot!=-Sign)return 11;
        Phase+=Speed*Dt*Ground.Rate;
        const float Lead=Phase+(Boot<0?PI:0.f);
        const Orra::FGroundPhase Receiver(Ground,Lead),Trailing(Ground,Lead+PI);
        if(Receiver.Free || (Speed>=240.f && !Trailing.Free))++Missed;
        WorstDelay=std::max(WorstDelay,(-Receiver.At-Ground.Span*Ground.Rate)/(Ground.Rate*Speed));
        ++Landings;
    }
    std::printf("%d first ground ticks, %d misses, maximum delay %.2f ms, peak/last phase step %.3f/%.3f deg\n",
        Landings,Missed,WorstDelay*1000,PeakStep*180/PI,LastStep*180/PI);
    if(Missed || PeakStep>PI*(1.f-std::exp(-13.f*Dt))+.0001f || LastStep>.035f)return 12;
    float MaxRoll=0,MaxLoad=0,MaxToe=0,MaxPitch=0,MaxOffset=0;
    float FrameRoll=0,FrameLoad=0;
    int Edges=0;
    for(float Speed:{75.f,100.f,118.f,210.f,304.f,420.f,540.f})
    {
        float SpeedRoll=0,SpeedLoad=0;
        for(int D=0;D<32;++D)
        for(float Low:{0.f,.5f,1.f})
        {
            if(Low>0 && Speed>210)continue;
            const float Along=std::cos(D*PI/16),Across=std::sin(D*PI/16);
            const Orra::FYardStride G({Speed*Along,Speed*Across,0},{1,0,0},Low);
            for(float Side:{-1.f,1.f})
            {
                auto Foot=[&](float Phase){return Orra::FGroundFoot(G,Phase,Side,Along,Across,1,1);};
                for(float Edge:{-G.Span*G.Rate,G.Span*G.Rate})
                {
                    const auto A=Foot(Edge-.0001f),B=Foot(Edge+.0001f);
                    if(A.Free==B.Free)return 2;
                    MaxRoll=std::max(MaxRoll,std::abs(A.Roll-B.Roll));
                    MaxLoad=std::max(MaxLoad,std::abs(A.Load-B.Load));
                    MaxToe=std::max(MaxToe,std::abs(A.Toe-B.Toe));
                    MaxPitch=std::max(MaxPitch,std::abs(A.Pitch-B.Pitch));
                    MaxOffset=std::max(MaxOffset,std::hypot(A.X-B.X,A.Y-B.Y));
                    ++Edges;
                }
                float Peak=0;
                for(int K=0;K<=360;++K)
                {
                    const float Phase=K*PI/180;
                    const auto F=Foot(Phase);
                    const auto Next=Foot(Phase+G.Rate*Speed/60.f);
                    SpeedRoll=std::max(SpeedRoll,std::abs(Next.Roll-F.Roll));
                    SpeedLoad=std::max(SpeedLoad,std::abs(Next.Load-F.Load));
                    if(F.Free && F.Load!=0)return 3;
                    if(!std::isfinite(F.Load+F.Roll+F.X+F.Y+F.Pitch) || F.Load<0 || F.Y*Side>=0)return 4;
                    Peak=std::max(Peak,F.Load);
                    if(Low==1)
                    {
                        const Orra::FGroundBody Body(G,Phase,Along,Across,1,Low,0,0,0,0,0);
                        if(Body.Centre.Z>-24.6)return 5;
                    }
                }
                if(Peak<.8f)return 6;
            }
        }
        FrameRoll=std::max(FrameRoll,SpeedRoll);
        FrameLoad=std::max(FrameLoad,SpeedLoad);
        std::printf("%3.0f cm/s: %.4f deg roll, %.4f load\n",Speed,SpeedRoll,SpeedLoad);
        // Catch a rescaled timing curve that hides a jump a few samples
        // away from the contact boundary. Check the player cadence too.
        if(SpeedLoad>(Speed<=304.f?.50f:.8f) || SpeedRoll>3.f)return 10;
    }
    std::printf("Largest change over 1/60 s: %.4f deg roll, %.4f load\n",FrameRoll,FrameLoad);
    // Each arm swings with the opposite boot. Compare a whole cycle of the
    // keyed shoulder sweep with both boots' reach, then both first contacts.
    // An arm that goes forward with its own leg reads as a pacing gait.
    for(float Speed:{118.f,240.f,304.f,420.f,540.f})
    {
        const Orra::FYardStride G({Speed,0,0},{1,0,0},0);
        const float Arc=G.Rate*G.Span;
        constexpr int Samples=360;
        float Arm[2][Samples],Reach[2][Samples];
        for(int K=0;K<Samples;++K)
        {
            const float Phase=K*2.f*PI/Samples;
            Arm[0][K]=Orra::FArmSwing(Phase,true).Shoulder;
            Arm[1][K]=Orra::FArmSwing(Phase,false).Shoulder;
            Reach[0][K]=Orra::FGroundFoot(G,Phase,1,1,0,1,1).X;
            Reach[1][K]=Orra::FGroundFoot(G,Phase+PI,-1,1,0,1,1).X;
        }
        auto Match=[&](const float* A,const float* B)
        {
            double MeanA=0,MeanB=0,AB=0,AA=0,BB=0;
            for(int K=0;K<Samples;++K){MeanA+=A[K];MeanB+=B[K];}
            MeanA/=Samples; MeanB/=Samples;
            for(int K=0;K<Samples;++K)
            {
                AB+=(A[K]-MeanA)*(B[K]-MeanB);
                AA+=(A[K]-MeanA)*(A[K]-MeanA);
                BB+=(B[K]-MeanB)*(B[K]-MeanB);
            }
            return float(AB/std::sqrt(AA*BB));
        };
        const float OwnLeft=Match(Arm[0],Reach[0]),AcrossLeft=Match(Arm[0],Reach[1]);
        const float OwnRight=Match(Arm[1],Reach[1]),AcrossRight=Match(Arm[1],Reach[0]);
        // First contact is at -Arc on each boot's own clock.
        const float LeftAtOwn=Orra::FArmSwing(-Arc,true).Shoulder;
        const float LeftAtOther=Orra::FArmSwing(-Arc-PI,true).Shoulder;
        const float RightAtOwn=Orra::FArmSwing(-Arc-PI,false).Shoulder;
        const float RightAtOther=Orra::FArmSwing(-Arc,false).Shoulder;
        std::printf("%3.0f cm/s arm against own boot %.3f and %.3f, opposite boot %.3f and %.3f. "
                    "At own contact %.2f and %.2f, at the other %.2f and %.2f\n",Speed,
                    OwnLeft,OwnRight,AcrossLeft,AcrossRight,LeftAtOwn,RightAtOwn,LeftAtOther,RightAtOther);
        if(OwnLeft>-.6f || OwnRight>-.6f || AcrossLeft<.6f || AcrossRight<.6f)return 12;
        // Running shortens support, which moves first contact along the
        // clock. Hold the walk to its crest and every pace to the right side.
        const float Crest=Speed<=118.f?.8f:0.f;
        if(LeftAtOwn>-Crest || RightAtOwn>-Crest || LeftAtOther<Crest || RightAtOther<Crest)return 13;
        if(LeftAtOwn>=0 || RightAtOwn>=0 || LeftAtOther<=0 || RightAtOther<=0)return 13;
    }
    {
        // An unhurried walk from rest and a release at pace, integrated at
        // 120 Hz with the drive lag used in play but without the muscle
        // limiter. Limits follow the gait record in Nell-Movement.md.
        constexpr double Tick=1./120.,Pace=118.;
        const Orra::FYardStride G(FVector(Pace,0,0),FVector(1,0,0),0);
        const double Step=Orra::FFirstStep::Advance(G);
        double V=0,Drive=0,X=0,Push=0,To90=0,StepAt=0,StepPace=0;
        for(int K=1;K<=240;++K)
        {
            const double Error=Pace-V;
            const double Target=std::min(Orra::WalkDrive(V,Pace,false),Error*16.);
            Drive+=(Target-Drive)*(1.-std::exp(-Tick*35.));
            const double Next=std::min(Pace,V+Drive*Tick);
            Push=std::max(Push,(Next-V)/Tick);
            V=Next; X+=V*Tick;
            if(To90==0 && V>=.9*Pace)To90=K*Tick;
            if(StepAt==0 && X>=Step){StepAt=K*Tick; StepPace=V;}
        }
        double Brake=0,Stop=0,Half=0,Travel=0;
        Drive=0;
        for(int K=1;K<=240 && V>0;++K)
        {
            const double Target=std::min(Orra::WalkDrive(V,0,true),V*16.);
            Drive+=(-Target-Drive)*(1.-std::exp(-Tick*48.));
            const double Next=std::max(0.,V+Drive*Tick);
            Brake=std::max(Brake,(V-Next)/Tick);
            V=Next<1.?0.:Next; Travel+=V*Tick;
            if(Half==0 && V<=.5*Pace)Half=K*Tick;
            if(Stop==0 && V==0)Stop=K*Tick;
        }
        const float Stride=PI/G.Rate;
        const float First=float(Step)+Orra::FFirstStep::Reach*Orra::FGroundFoot(G,.001f-G.Span*G.Rate,1,1,0,1,1).X;
        std::printf("Walk from rest: 90%% of pace at %.3f s, peak %.0f cm/s2. First step lands at %.3f s and %.0f%% of pace "
                    "after %.1f cm, %.1f cm from the standing boot against %.1f cm steady. "
                    "Release: half pace at %.3f s, rest at %.3f s after %.1f cm, peak %.0f cm/s2\n",
                    To90,Push,StepAt,100.*StepPace/Pace,Step,First,Stride,Half,Stop,Travel,Brake);
        if(To90<.38 || To90>.62 || Push>300. || StepAt<.33 || StepAt>.6 || StepPace<.6*Pace || StepPace>.93*Pace)return 14;
        // From standing the hips are still at 82 cm when the first boot lands
        // and the leg reaches 27 cm, which makes the step 71% of a steady
        // one. People measure 80 to 90%. A longer first step needs the hips
        // to fall further into it.
        if(First<.70f*Stride || First>.9f*Stride)return 14;
        // The first boot lands inside an ordinary reach and the stride
        // repays the difference in phase. It must be repaid before that boot
        // leaves, or the boot ends its support beyond the leg and needs a
        // catch-up step.
        const float StartArc=G.Span*G.Rate,Owed=(1.f-Orra::FFirstStep::Reach)*StartArc;
        if(Orra::FFirstStep::Reach<.7f || Orra::FFirstStep::Reach>1.f ||
           Owed/Orra::FFirstStep::Repay>2.f*StartArc-Owed)return 14;
        if(Stop<.38 || Stop>.62 || Travel<18. || Travel>30. || Brake>360. || Half>.5*Stop)return 14;
        // Steering at pace keeps the earlier authority.
        if(Orra::WalkDrive(Pace,Pace,false)<680.)return 14;
        // The last step is aimed with WalkHalt before the root has stopped.
        // Integrate the same braking with no lag, from several speeds, and
        // compare the ground covered.
        for(double From:{118.,100.,80.,50.,30.,10.})
        {
            double Speed=From,Covered=0;
            for(int K=0;K<4000 && Speed>.01;++K)
            {
                Speed-=std::min(Orra::WalkDrive(Speed,0,true),Speed*16.)*.0005;
                Covered+=Speed*.0005;
            }
            if(std::abs(Covered-Orra::WalkHalt(From))>.25)
            {
                std::printf("WalkHalt(%.0f) gives %.2f cm, integration gives %.2f cm\n",From,Orra::WalkHalt(From),Covered);
                return 16;
            }
        }
        // The first boot leaves and meets the floor without sliding.
        // Its heel rises before the toe and its heel arrives first.
        const float Arc=G.Span*G.Rate;
        float LastTravel=0;
        for(int K=0;K<=100;++K)
        {
            const float U=K/100.f,T=Orra::FFirstStep::Travel(U);
            if(T<LastTravel-1.e-6f)return 15;
            LastTravel=T;
        }
        const Orra::FGroundFoot Peel(G,Orra::FFirstStep::Phase(G,.09f),1,1,0,1,1);
        const Orra::FGroundFoot Arrive(G,Orra::FFirstStep::Phase(G,.97f),1,1,0,1,1);
        const float Leaving=Orra::FFirstStep::Travel(.01f)/.01f,Meeting=(1.f-Orra::FFirstStep::Travel(.99f))/.01f;
        std::printf("First boot: world speed %.3f and %.3f of the step per unit at the two ends. "
                    "Heel pitch %.1f deg at %.2f cm clearance as it peels, %.1f deg arriving. Swing phase starts at %.3f rad\n",
                    Leaving,Meeting,Peel.Pitch,Peel.Clearance,Arrive.Pitch,Orra::FFirstStep::Phase(G,0.f)-Arc);
        if(Orra::FFirstStep::Travel(0.f)!=0.f || Orra::FFirstStep::Travel(1.f)!=1.f || Leaving>.2f || Meeting>.2f)return 15;
        if(Orra::FFirstStep::Peel(0.f)!=0.f || Orra::FFirstStep::Peel(.09f)<1.f)return 15;
        if(!Peel.Free || Peel.Pitch>-15.f || Peel.Clearance>1.5f || !Arrive.Free || Arrive.Pitch<5.f)return 15;
    }
    std::printf("%d foot contacts. Largest boundary differences: %.6f cm, %.6f deg pitch, "
                "%.6f deg roll, %.6f toe, %.6f load\n",Edges,MaxOffset,MaxPitch,MaxRoll,MaxToe,MaxLoad);
    return MaxOffset<.02f && MaxPitch<.01f && MaxRoll<.01f && MaxToe<.001f && MaxLoad<.001f?0:1;
}
