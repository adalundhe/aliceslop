#include "OrraGame.h"
#include "OrraDirectionInput.h"
#include "OrraEvasionTransfer.h"
#include "OrraCourse.h"
#include "OrraTravelLook.h"
#include "OrraMovementScore.h"
#include "OrraLeg.h"
#include "OrraDrape.h"
#include "OrraDigits.h"
#include "OrraLimbResponse.h"
bool OrraAudition(AOrraPawn* Pawn);

// Run inside the map with -OrraTest -nullrhi -NoSound. Every route step below
// goes through the live simulation, including collisions, AI and effort.
void AOrraPawn::SelfTest()
{
    int Count=0, Failed=0;
    auto Verify=[&](bool OK,const TCHAR* Name)
    {
        ++Count;
        if(!OK)++Failed;
        UE_LOG(LogTemp,Display,TEXT("ORRA TEST %s   %s"),OK?TEXT("PASS"):TEXT("FAIL"),Name);
    };
    for(int Hz:{30,60,120})
    {
        const float Dt=1.f/Hz;
        for(int Held=0;Held<4;++Held)
        {
            FOrraIdleGesture G;
            int Seen=0;
            bool Valid=true;
            float Previous=0;
            for(int Frame=0;Frame<120*Hz;++Frame)
            {
                G.Step(Dt,true,!(Held&1),!(Held&2),Frame==0);
                if(G.Blend>.95f)Seen|=1<<G.Kind;
                Valid &= !(G.Uses(0) && (Held&1)) && !(G.Uses(1) && (Held&2)) &&
                    FMath::Abs(Previous-G.Blend)<4*Dt && G.Blend>=0 && G.Blend<=1.0001f;
                Previous=G.Blend;
            }
            const int Expected=(Held&1?0:12)|(Held&2?0:2);
            Verify(Valid && Seen==Expected,TEXT("Idle uses only available hands, with smooth onset and release"));
        }
        FOrraIdleGesture IdleReach;
        IdleReach.Step(Dt,true,true,true,true);
        for(int Frame=0;Frame<8*Hz && IdleReach.Blend<.99f;++Frame)
            IdleReach.Step(Dt,true,true,true,false);
        Verify(IdleReach.Uses(1) && IdleReach.Blend>=.99f,TEXT("Free resting hand reaches hair"));
        for(int Frame=0;Frame<Hz;++Frame)IdleReach.Step(Dt,false,false,false,false);
        Verify(IdleReach.Kind==FOrraIdleGesture::None && !IdleReach.Blend && IdleReach.Look.IsNearlyZero(),
            TEXT("Movement releases the grooming reach and gaze"));
    }
    // Drive a full minute of quiet attention independently of the camera.
    for(int32 Hz:{30,60,120})
    {
        FOrraAttention Idle;
        float MaxPitch=0, MaxYaw=0, PeakSpeed=0, MaxTilt=0;
        int32 Still=0, Shifts=0, Shoulders=0, Blinks=0;
        bool FreeFace=true, Closed=false, Diverged=false, LidLag=false;
        const float Dt=1.f/Hz;
        for(int32 F=0;F<60*Hz;F++)
        {
            const FVector2f Prior=Idle.Regard;
            Idle.Step(F*Dt,Dt,0,0,.5f,0,40.f*FMath::Sin(F*Dt),F==0);
            Idle.ListenToYard(Dt,true,F==0,false);
            Idle.Respond(0.f,0.f,.5f);
            // Exercise the same delayed lid channels as FOrraFace. A new
            // shoulder phrase must neither supply nor cancel an eyelid beat.
            const float Upper=Idle.Blink(.0029f),Lower=Idle.Blink(.019f);
            const float Support=Idle.Blink(.040f);
            FreeFace &= Idle.FaceTrack==0.f && !Idle.FollowingTake &&
                Idle.Mix(Upper,Idle.Track.L.Blink)==Upper &&
                Idle.Mix(Lower,Idle.Track.L.LowerLid)==Lower &&
                Idle.Mix(Support,Idle.Track.L.BlinkSupport)==Support;
            Shoulders+=Idle.BlendTrack>.95f;
            Diverged |= Upper>.92f && Idle.Track.L.Blink<.1f;
            LidLag |= Upper>Lower+.05f && Lower>Support+.05f;
            if(Upper>.92f)Closed=true;
            if(Closed && Upper<.04f){++Blinks;Closed=false;}
            const float Speed=(Prior-Idle.Regard).Size()*Hz;
            PeakSpeed=FMath::Max(Speed,PeakSpeed);
            MaxPitch=FMath::Max(MaxPitch,FMath::Abs(Idle.Regard.Y));
            MaxYaw=FMath::Max(MaxYaw,FMath::Abs(Idle.Regard.X));
            MaxTilt=FMath::Max(MaxTilt,FMath::Abs(Idle.Tilt.Value));
            Still+=Speed<.01f;
            Shifts+=Idle.QuietAge<Dt;
        }
        Verify(Still>Hz*48 && Shifts>=6 && Shifts<=25 && PeakSpeed<49.f &&
               MaxYaw>2.f && MaxYaw<=3.71f && MaxPitch<=3.11f && MaxPitch>1.f &&
               MaxTilt>.25f && MaxTilt<=1.25f &&
               Idle.Calm>.999f && Idle.Notice==0.f && Idle.Locate==0.f,
               TEXT("Quiet gaze has long holds, small changing thoughts and no surveillance sweep"));
        Verify(FreeFace && Shoulders>6*Hz,TEXT("Quiet shoulder phrases reach full weight without borrowing the recorded face"));
        Verify(Blinks>=8 && Blinks<=20 && Diverged && LidLag,
               TEXT("Live blinks close and reopen independently with delayed lower lid and cheek support"));
        for(int32 F=0;F<Hz/2;F++)Idle.ListenToYard(Dt,false,false,false);
        Verify(Idle.Calm<.002f && Idle.BlendTrack<.002f,TEXT("Input releases both quiet gaze and resting body"));
        Idle.ListenToYard(Dt,true,true,true);
        Verify(Idle.FollowingTake && Idle.FaceTrack>.999f && Idle.Mix(1.f,0.f)<.001f,
               TEXT("A directed performance can still own eyelid timing"));
        Idle.ListenToYard(Dt,true,true,false);
        Verify(Idle.FaceTrack==0.f && Idle.BlendTrack>.999f && Idle.Mix(1.f,0.f)==1.f,
               TEXT("A cut back to live repose clears recorded eyelid ownership immediately"));
        // Interrupt for 100 ms, then return with the release spring still
        // moving quickly. The waiting interval must absorb its velocity.
        for(int32 F=0;F<Hz/10;++F)Idle.ListenToYard(Dt,false,false,false);
        bool Bounded=Idle.BlendTrack>0.f && Idle.Participation.Rate<0.f;
        for(int32 F=0;F<Hz;++F)
        {
            Idle.ListenToYard(Dt,true,false,false);
            Bounded &= Idle.FaceTrack==0.f && Idle.BlendTrack>=0.f && Idle.BlendTrack<=1.f &&
                Idle.RestTrack==Idle.BlendTrack && Idle.Participation.Value==Idle.BlendTrack;
        }
        Verify(Bounded && Idle.BlendTrack>.8f,
               TEXT("Rapid interruption cannot drive a negative face or shoulder blend during re-entry"));
        // A hand cue moves the eyes first. Its damped follow must not
        // persist as the next quiet target, or contaminate a directed take.
        FOrraAttention HandLook;
        const FVector2f Cuff(-2.f,-5.f);
        bool Independent=true;
        for(int F=0;F<3*Hz;F++)
        {
            HandLook.Step(F*Dt,Dt,0,0,.5f,0,0,F==0);
            if(F<Hz)HandLook.GestureLook=Cuff;
            HandLook.ListenToYard(Dt,true,F==0,false);
            Independent &= HandLook.Regard==(F<Hz?Cuff:FVector2f::ZeroVector);
            if(!F)Independent &= FMath::Abs(HandLook.Nod.Value)<.05f;
            if(F==Hz-1)Independent &= HandLook.Nod.Value<-2.f && HandLook.Incline.Value<-.7f;
        }
        Independent &= FMath::Abs(HandLook.Nod.Value)<.01f;
        for(int Context=0;Context<3;Context++)
        {
            HandLook.Step(0,Dt,0,Context==0?.8f:0.f,.5f,Context==1?1.f:0.f,0,true);
            HandLook.GestureLook=Cuff;
            HandLook.ListenToYard(Dt,Context!=1,true,Context==2);
            Independent &= HandLook.Regard==FVector2f::ZeroVector && HandLook.FollowingTake==(Context==2);
        }
        Verify(Independent,TEXT("Idle hand regard leads its neck response, releases and respects recovery, focus and takes"));
    }
    #include "OrraPresenceTests.inl"
    #include "OrraGazeTests.inl"
    #include "OrraForceTests.inl"
    #include "OrraWeatherTests.inl"
    #include "OrraTraversalTests.inl"
    #include "OrraDirectionTests.inl"
    #include "OrraExertionTests.inl"
    {
        bool Smooth=true,Stationary=true;
        float Old=-1.f;
        for(int Index=0;Index<=1000;++Index)
        {
            const float U=Index*.001f;
            const Orra::FJumpPhrase Takeoff(U,-1,-1),Flight(-1,U,-1),Arrival(-1,-1,U);
            for(float Value:{Takeoff.Gather,Takeoff.Hinge,Takeoff.Sweep,Takeoff.Ankle,Takeoff.Finish,
                    Flight.Suspend,Flight.Open,Arrival.Absorb,Arrival.Settle})
                Smooth&=FMath::IsFinite(Value) && Value>=-1.e-6f && Value<=1.000001f;
            if(Index)Smooth&=FMath::Abs(Old-Takeoff.Gather)<.01f;
            Old=Takeoff.Gather;
            for(bool High:{true,false})
            {
                float Lift=0;
                const float Units=U+(High?0.f:1.f);
                const float Anchor=Units+Orra::GripTrack(High,Units,Lift);
                Stationary&=FMath::Abs(Anchor-(High?1.f:2.f))<.00001f && Lift==0;
            }
        }
        const Orra::FJumpPhrase End(1,-1,-1),Begin(-1,0,-1);
        Verify(Smooth && End.Finish==Begin.Finish && End.Ankle==Begin.Ankle && End.Gather==0,
            TEXT("Smooth support, release and landing with continuous heel drive"));
        Verify(Stationary,TEXT("Alternating palms maintain world contact across the opposing reach"));
    }
    {
        // Exercise the same torso and upper arm functions used by the
        // live pose. Check both phase handoffs at every compass heading.
        bool Continuous=true,Mirror=true,Neutral=true;
        for(int Heading=0;Heading<32;++Heading)
        for(float Intent:{.25f,.75f,1.f})
        {
            const FVector Dir=FRotator(0.,Heading*11.25,0.).Vector();
            const Orra::FYardLeap JumpLine(Dir*(540.*Intent));
            auto TravelPose=[&](float Start,float Air,float Recovery)
            {
                return Orra::FJumpTravel(JumpLine.Along,JumpLine.Across,JumpLine.Long,JumpLine.Lead,
                    Start,Air,Recovery);
            };
            auto Same=[&](const Orra::FJumpTravel& A,const Orra::FJumpTravel& B)
            {
                return FMath::Abs(A.OffsetX-B.OffsetX)+FMath::Abs(A.OffsetY-B.OffsetY)+
                    FMath::Abs(A.Twist-B.Twist)+FMath::Abs(A.Bank-B.Bank)+FMath::Abs(A.Pitch-B.Pitch)<.001f &&
                    A.Arm(-1,JumpLine.Lead).Equals(B.Arm(-1,JumpLine.Lead),.001) &&
                    A.Arm(1,JumpLine.Lead).Equals(B.Arm(1,JumpLine.Lead),.001);
            };
            Continuous&=Same(TravelPose(1,-1,-1),TravelPose(-1,0,-1)) &&
                Same(TravelPose(-1,1,-1),TravelPose(-1,-1,0));
            Neutral&=Same(TravelPose(0,-1,-1),TravelPose(-1,-1,-1)) &&
                Same(TravelPose(-1,-1,1),TravelPose(-1,-1,-1));
        }
        for(int I=0;I<=60;++I)
        {
            const float T=I/60.f;
            const Orra::FJumpTravel L(0,-1,1,1,-1,T,-1),R(0,1,1,-1,-1,T,-1);
            Mirror&=FMath::Abs(L.OffsetY+R.OffsetY)+FMath::Abs(L.Bank+R.Bank)+
                FMath::Abs(L.Twist+R.Twist)<.001f &&
                FMath::Abs(L.Arm(1,1).Roll+R.Arm(-1,-1).Roll)<.001;
        }
        const Orra::FJumpTravel Ahead(1,0,1,1,-1,.22f,-1),Away(-1,0,1,1,-1,.22f,-1);
        const Orra::FJumpTravel Side(0,1,1,-1,-1,.22f,-1),Up(0,0,0,1,-1,.22f,-1);
        Verify(Continuous && Neutral,TEXT("Jump torso, arm and weight transfer join at 32 headings and three speeds"));
        Verify(Mirror && Side.Bank>5 && Side.OffsetY>2 && Up.Arm(1,1).IsNearlyZero() && Up.Bank==0,
            TEXT("Lateral flight mirrors the bank and outside arm while vertical flight stays paired"));
        Verify(Ahead.Pitch<Away.Pitch-8 && Ahead.OffsetX>2 && Away.OffsetX<-4 &&
            Ahead.Arm(-1,1).Pitch>Away.Arm(-1,1).Pitch+25,
            TEXT("Running leap drives across the body, retreat projects the pelvis behind the chest"));
    }
    for(const auto& Spot:Orra::Stations)
    {
        FOrraSim Trial;
        Spot.Place(Trial);
        int Modes=0,Evades=0,Flights=0,Planted=0,Low=0;
        float UnfinishedGather=0.f;
        double TopSpeed=0;
        for(int Frame=0;Frame<Orra::ShotFrames;++Frame)
        {
            FOrraInput In=Orra::CourseInput(Spot.Route,Frame,Trial);
            const bool OnFloor=Trial.Nell.Grounded;
            const auto Before=Trial.Traverse;
            for(int Sub=0;Sub<2;++Sub)
            {
                const float SupportLeft=Trial.SpringLeft;
                const bool Grounded=Trial.Nell.Grounded;
                Trial.Step(In,1.f/120.f);
                if(Grounded && !Trial.Nell.Grounded && !Trial.Attached())
                    UnfinishedGather=FMath::Max(UnfinishedGather,SupportLeft);
                In.Jump=In.Use=In.Evade=In.Roll=In.Burst=false;
            }
            const auto& Player=Trial.Nell;
            if(OnFloor && !Player.Grounded)++Flights;
            if(Player.Sneak)++Low;
            if(Player.Grounded && Player.Vel.Size2D()<5)++Planted;
            if(Trial.Dash>0)Evades|=1<<int(Trial.DodgeStyle);
            TopSpeed=FMath::Max(TopSpeed,Player.Vel.Size2D());
            Modes|=1<<int(Trial.Traverse);
            if(Before!=Trial.Traverse || OnFloor!=Player.Grounded)
                UE_LOG(LogTemp,Display,TEXT("STATION_EVENT %d %d mode=%d ground=%d xyz=%s"),Spot.Route,
                    Frame,int(Trial.Traverse),int(Player.Grounded),*Player.Pos.ToCompactString());
        }
        UE_LOG(LogTemp,Display,TEXT("STATION_END %d modes=%d evades=%d flights=%d low=%d rest=%d top=%.1f pos=%s"),
            Spot.Route,Modes,Evades,Flights,Low,Planted,TopSpeed,*Trial.Nell.Pos.ToCompactString());
        bool Valid=Trial.Nell.Grounded && !Trial.Attached();
        switch(Spot.Route)
        {
            case 8:Valid&=TopSpeed>75 && TopSpeed<180 && Planted>80;break;
            case 9:Valid&=TopSpeed>350 && Low>=90 && Flights==1;break;
            case 3:Valid&=Evades==7;break;
            case 0:Valid&=(Modes&46)==46 && Trial.Nell.Pos.Z>210;break;
            case 1:Valid&=(Modes&20)==20 && Trial.Nell.Pos.Z<1;break;
            case 2:Valid&=(Modes&448)==448 && Trial.Nell.Pos.Z<1;break;
            case 5:Valid&=Flights==3 && Trial.Nell.Pos.Z>290;break;
            default:Valid=false;
        }
        Verify(Valid,Spot.Label);
        if(Spot.Route==5)
            Verify(UnfinishedGather<=2.f/120.f,TEXT("Both running crossings finish their gather before leaving the deck"));
    }
    #include "OrraDirectionPoseTests.inl"
    #include "OrraYardTests.inl"
    #include "OrraWetRigTests.inl"
    #include "OrraCadenceTests.inl"
    {
        // Night fingertip bone endpoints in centimetres after removing
        // the wrist transform. See Art/export_yard_glove.py verify().
        const FVector FingerEnds[2][5]={
            {{11.9557,-22.4481,80.8645},{12.0904,-24.6857,82.9480},{10.3596,-24.5264,83.4814},
                {8.8996,-24.4749,83.6597},{7.7022,-24.3858,83.8377}},
            {{15.6329,-21.7861,80.8682},{15.3173,-24.5338,75.1333},{13.0460,-24.6331,74.3027},
                {9.0104,-23.8663,83.4918},{7.9019,-23.7463,83.7237}}
        };
        auto Digits=MakeUnique<FOrraDigits>();
        for(int K=0;K<2;++K)
        {
            const auto Sample=OrraGloveMotion::AtFrame(K?131:72);
            Digits->Pose(0,Sample,0.f,nullptr,1.f/60.f,K==0,true);
            bool Agrees=true;
            for(int D=0;D<5;++D)
            {
                const auto& Bone=Digits->Skin[D][3];
                const FVector Tip=Bone.Q.RotateVector(OrraGlove::Bones[0][D][3].Tail)+Bone.Offset;
                Agrees&=FVector::Dist(Tip,FingerEnds[K][D])<.001;
            }
            Verify(Agrees,K?TEXT("Night frame 131 frees two fingers and curls ring and little"):
                TEXT("Night frame 72 wraps the thumb around the closed fingers"));
        }
    }
    {
        Orra::FResponse Direct,Fine;
        Direct.Step(1.f,11.f,.15f);
        for(int k=0;k<18;k++)Fine.Step(1.f,11.f,1.f/120.f);
        Verify(FMath::IsNearlyEqual(Direct.Value,Fine.Value,1.e-5f) &&
            FMath::IsNearlyEqual(Direct.Rate,Fine.Rate,1.e-4f),TEXT("torso carries velocity across different frame rates"));
        Orra::FResponse Pivot; Pivot.Reset(171.f);
        const float First=Pivot.TurnTo(-39.f,15.5f,345.f,1.f/30.f);
        bool Bounded=First>171 && First<177;
        for(int k=1;k<30;k++)
        {
            const float Previous=Pivot.Value;
            const float Angle=Pivot.TurnTo(-39.f,15.5f,345.f,1.f/30.f);
            const float Delta=FRotator::NormalizeAxis(Angle-Previous);
            Bounded&=Delta>=-.001f && Delta<11.51f;
        }
        Verify(Bounded && FMath::Abs(Pivot.Value+39)<.12f,TEXT("turn eases through the yaw seam and brakes before the mark"));
        const float Locked=Pivot.Value;
        Pivot.TurnTo(128,18,350,0);
        Verify(Pivot.Value==Locked,TEXT("contact pause freezes visual rotation"));
        Orra::FSwing Joint;
        const FQuat Target=FRotator(85,-68,17).Quaternion();
        Joint.Step(FQuat::Identity,22,.033f,true);
        const FQuat Opening=Joint.Step(Target,22,1.f/30.f,false);
        for(int k=0;k<18;k++)Joint.Step(Target,22,1.f/30.f,false);
        Verify(Opening.GetAngle()<Target.GetAngle()*.23 && Joint.Basis.AngularDistance(Target)<.001,
            TEXT("arm starts smoothly and reaches the requested rotation"));
        FOrraSim Model; Model.Layout(); Model.Enemies.Reset();
        FOrraInput I; I.Dir=FVector(.29,0,0);
        for(int k=0;k<30;k++)Model.Step(I,.01f);
        Model.Step({},.033f);
        Verify(!Model.Yard && Model.MuscleWork.Num()==FOrraSim::PathCount && Model.Effort.Oxygen>0.f,
            TEXT("City walking drives the same physiological state as the Yard"));
        const bool Coasts=Model.Nell.Vel.X>70 && Model.Nell.Vel.X<120;
        for(int k=0;k<20;k++)Model.Step({},.01f);
        Verify(Coasts && Model.Nell.Vel.IsNearlyZero(),TEXT("walking speed falls over more than a single display frame"));
        Model.Nell.Vel=FVector(-1.e-11,0,0);
        Model.Step(I,.01f);
        Verify(Model.Nell.Vel.X>0,TEXT("a nearly stationary reversal can initiate a new step"));
    }
    {
        const float Walk=Orra::StrideRate(160,0)*Orra::HalfStep(160,0);
        const float Creep=Orra::StrideRate(161,1)*Orra::HalfStep(161,1);
        const float Run=Orra::StrideRate(454,0)*Orra::HalfStep(454,0);
        Verify(Walk>HALF_PI && Creep>HALF_PI && Run<HALF_PI,
            TEXT("both boots share support in the walk and crouch, flight is possible at a run"));
        float Elbow=1,Wrist=1,SubElbow=1,SubWrist=1;
        Orra::ArmFollow(0,.1f,Elbow,Wrist);
        for(int I=0;I<12;++I)Orra::ArmFollow(0,1.f/120.f,SubElbow,SubWrist);
        Verify(Wrist>Elbow && Elbow>0 && FMath::IsNearlyEqual(Elbow,SubElbow,1.e-5f) &&
            FMath::IsNearlyEqual(Wrist,SubWrist,1.e-5f),TEXT("wrist trails the elbow across a subdivided stop"));
        Orra::ArmFollow(0,.6f,Elbow,Wrist);
        Verify(Elbow<.01f && Wrist<.01f,TEXT("both arm layers settle after the last footfall"));
    }
    {
        FOrraSim Room;
        Room.Nell.Pos={0,0,0};
        Room.Walls.Add({FBox::BuildAABB({87,0,50},{21,48,50}),0,EOrraBody::Wood});
        FOrraInput Cut;Cut.Attack=true;
        Room.Battle(Cut,.01f);Cut.Attack=false;
        Room.Strike=Room.StrikeTime*.51f;
        Room.Battle(Cut,.01f);
        Verify(Room.Contacts.Num()==1 && Room.Contacts[0].Body==EOrraBody::Wood && Room.BindForce>.7f,
            TEXT("a cut glancing off wooden cover catches the arm and triggers a separate contact"));
        Room.Walls.Reset();Room.StrikeDone=false;
        Room.Battle(Cut,.01f);
        Verify(Room.Contacts.Num()==1,TEXT("a miss makes no impact"));
        auto& Actor=Room.Enemies.AddDefaulted_GetRef();
        Actor.Pos={130,0,0}; Actor.Kind=EKind::Usher;
        Room.Impact(0,1,.7f);Room.Impact(0,3,.93f);
        Verify(Room.Contacts.Num()==3 && Room.Contacts[1].Body==EOrraBody::Flesh &&
            Room.Contacts[2].Body==EOrraBody::Metal && Room.Contacts[2].Blow==EOrraBlow::Claw,
            TEXT("a sweep and a parry retain distinct source and receiving surfaces in one frame"));
    }
    {
        FOrraDrape Hair, Skirt; Hair.Locks=true;
        bool Pinned=true,Bounded=true;
        for(int K=0;K<360;K++)
        {
            const float Dt=K%3==0?.062f:.012f;
            for(auto* D:{&Hair,&Skirt})
            {
                D->Step(Dt,K*.03f,FVector(7800*FMath::Sin(K*.21f),0,500),330,.96f,1.f,K/360.f,K>270);
                for(int I=0;I<D->Count;I++)
                {
                    const auto V=D->Nodes[I].D;
                    if(I<D->Width)Pinned&=V.IsNearlyZero();
                    else Bounded&=!V.ContainsNaN() && (V-D->Nodes[I-D->Width].D).Size()<2.251;
                }
            }
        }
        Verify(Pinned && Bounded,TEXT("hair and skirt retain anchors and strain limits under impact and immersion"));
        const FVector Lock=Hair.Offset(Hair.Bind({-16,7,115})), Hem=Skirt.Offset(Skirt.Bind({-16,7,35}));
        Hair.Step(0,.2f,{},50,2,1,1,false);
        Verify(Lock.Equals(Hair.Offset(Hair.Bind({-16,7,115}))) && !Lock.Equals(Hem,.01),
            TEXT("hair holds in hit pause and follows independent guides"));
    }
    {
        bool Length=true,Heel=true,Angle=true;
        for(int F:{-1,1})for(int i=0;i<=120;i++)
        {
            const float Phase=i*2*PI/120;
            FVector Hip(0,F*8.8,86),Knee(1.2,F*8.8,49.3),Ankle(-.8,F*8.8,10);
            FVector Root=Hip+FVector(2*FMath::Sin(Phase),2*FMath::Cos(Phase),-i*.101);
            FVector Goal=Ankle+FVector(F*35*FMath::Sin(Phase),F*3,13*FMath::Max(0.f,F*FMath::Cos(Phase)));
            FQuat Sole=FRotator(14*FMath::Sin(Phase),F*9,0).Quaternion();
            Orra::FFootPlant Solve(Hip,Knee,Ankle,Root,Goal,Sole);
            Length&=FMath::Abs((Solve.Knee-Solve.Hip).Size()-(Knee-Hip).Size())<.001 &&
                       FMath::Abs((Solve.Knee-Solve.Ankle).Size()-(Knee-Ankle).Size())<.001;
            FVector Actual=Solve.Hip+Solve.Upper.RotateVector(Knee-Hip+Solve.Lower.RotateVector(Ankle-Knee));
            Heel&=FVector::Dist(Goal,Actual)<.01;
            Angle&=(Solve.Upper*Solve.Lower*Solve.Boot).Equals(Sole,.0001);
        }
        Verify(Length,TEXT("thigh and shin lengths fixed over 242 step poses"));
        Verify(Heel,TEXT("both ankles reach the requested support point"));
        Verify(Angle,TEXT("heel and toe orientation independent of shin bend"));
    }
    TSet<EKind> Kinds;
    for(auto& E:Sim.Enemies)if(!E.Boss())Kinds.Add(E.Kind);
    Verify(Kinds.Num()==16,TEXT("sixteen regular enemy types"));
    {
        FOrraSim S;
        S.Layout();
        S.Step({},.01f);
        S.Pick(0,0);
        int Lock=S.Target;
        S.Pick(0,1);
        Verify(Lock>=0 && S.Target>=0 && S.Target!=Lock,TEXT("acquire and switch target"));
        S.Target=-1;
        int Id=S.Nearest(EKind::Caller);
        FOrraInput I;
        I.Guard=true;
        S.Step(I,.01f);
        S.HitNell(Id,15,24,true);
        Verify(S.Nell.HP==100 && S.Enemies[Id].State==EAct::Stun,TEXT("timed parry staggers attacker"));
        for(int k=0;k<39;k++)S.Step(I,.01f);
        S.HitNell(Id,15,24,true);
        Verify(S.Nell.HP==100 && S.Effort.Form<1,TEXT("sustained guard costs poise"));
        S.HitNell(Id,15,24,false);
        Verify(S.Nell.HP==85,TEXT("red tell breaks through guard"));
        I.Guard=false; I.Evade=true;
        for(int k=0;k<55;k++)S.Step({},.01f);
        S.Step(I,.01f);
        S.HitNell(Id,15,24,false);
        Verify(S.Dash>0 && S.Nell.HP==85,TEXT("dodge evades red tell"));
    }
    {
        FOrraSim S;
        S.Layout();
        S.Nell.Pos={-3020,-430,0};
        FOrraInput I;
        I.Dir={1,0,0}; I.Jump=true;
        S.Step(I,.01f);
        for(int j=0;j<47;j++)S.Step({},.01f);
        Verify(S.Mantle && !S.Nell.Grounded && S.Nell.Pos.X<-2960 &&
            S.Nell.Pos.Z>65 && S.Nell.Pos.Z<94,TEXT("mantle lifts the body before crossing the stall"));
        for(int j=0;j<51;j++)S.Step({},.01f);
        Verify(!S.Mantle && S.HookLeft<=0 && S.Nell.Pos.Equals(FVector(-2885,-430,94),.1) &&
            S.Nell.Grounded,TEXT("vault over the stall"));
        S.Pall=2;
        Verify(!S.Arrived() && !S.On(3),TEXT("dry station disappears without water supply"));
        S.Filled=true;
        Verify(!S.Arrived(),TEXT("cistern alone cannot summon train"));
        S.Valve=true;
        Verify(S.Arrived() && S.On(3) && !S.On(2),TEXT("sprinklers preserve the railway under cover"));
    }
    {
        FOrraSim S;
        S.Layout();
        S.Nell.Pos={-2440,350,0};
        FOrraInput I;
        I.Dir={1,0,0}; I.Jump=true;
        S.Step(I,1.f/120.f);
        bool Clear=S.Mantle && !S.Reel;
        double Peak=0;
        for(int J=0;J<119;J++)
        {
            S.Step({},1.f/120.f);
            Peak=FMath::Max(Peak,S.Nell.Pos.Z);
            Clear&=!S.Solid(S.Nell.Pos,27);
        }
        Verify(Clear && Peak>106 && Peak<=107.01 && !S.Mantle && S.Nell.Grounded &&
            S.Nell.Pos.Equals(FVector(-2305,350,100),.1) && S.Landing>0,
            TEXT("oak box mantle clears the wall and settles on its deck without the reel"));
    }
    {
        bool Continuous=true;
        for(int Hz:{30,60,120})
        {
            FOrraSim S;
            S.Layout();
            S.Nell.Pos={-2440,350,0}; S.Nell.Vel={135,0,0}; S.Nell.Yaw=-45;
            FOrraInput I;
            I.Dir=FVector::ForwardVector; I.Jump=true;
            const float Dt=1.f/Hz;
            S.MoveHero(I,Dt);
            Continuous&=S.Mantle && S.Nell.Vel.X>110 && S.Nell.Yaw<-43;
            for(int J=1;J<Hz && S.Mantle;++J)
            {
                const auto From=S.Nell;
                S.MoveHero({},Dt);
                Continuous&=!S.Solid(S.Nell.Pos,27) && S.Nell.Pos.X>=From.Pos.X-.001 &&
                    FMath::Abs(S.Nell.Yaw-From.Yaw)<230*Dt &&
                    (S.Nell.Vel-From.Vel).Size()<3100*Dt;
            }
            Continuous&=!S.Mantle && S.Nell.Grounded && S.Nell.Vel.IsNearlyZero() &&
                S.Nell.Pos.Equals(FVector(-2305,350,100),.1);
        }
        Verify(Continuous,TEXT("mantle carries entry speed, turns continuously and brakes onto the deck at 30, 60 and 120 Hz"));
    }
    {
        FOrraSim S;
        S.Nell.Pos=FVector(300,0,0);
        S.Decks.Add({{0,0,0},{2200,2200,40}});
        S.Walls.Add({FBox::BuildAABB({0,0,180},{28,490,200})});
        auto& E=S.Enemies.AddDefaulted_GetRef();
        E.Home=E.Pos=E.Seen={-330,0,0};E.Yaw=0;
        S.Noise(S.Nell.Pos,1300);
        for(int k=0;k<145;k++)S.Step({},.01);
        Verify(!E.Alert && E.Suspicion==0 && E.LastSight<0,TEXT("wall hides motion and muffles sound"));
        S.Noise({-100,280,0},1100);
        S.Step({},.01);
        Verify(!E.Alert && E.Suspicion>.1f,TEXT("sound behind cover causes investigation"));
    }
    {
        FOrraSim S;
        S.Layout(); S.TrainWon=true; S.Nell.Pos={9960,230,1060};
        FOrraInput I;
        I.Heavy=true;
        S.Step(I,.01f);
        auto& Paper=S.Enemies[S.Nearest(EKind::Paper)];
        for(int k=0;k<40;k++)S.Step({},.01f);
        Verify(Paper.Mimic!=EMove::Heavy,TEXT("the double waits for Nell"));
        for(int k=0;k<10;k++)S.Step({},.01f);
        Verify(Paper.Mimic==EMove::Heavy,TEXT("the double echoes a heavy attack"));
    }
    {
        FOrraSim S;
        S.Nell.Pos={4000,2500,0}; S.Nell.Sneak=true;
        S.Decks.Add({{3500,2300,0},{2000,2000,40}});
        auto& E=S.Enemies.AddDefaulted_GetRef();
        E.Home=E.Pos=E.Seen={3200,2500,0}; E.Yaw=180;
        S.Noise(S.Nell.Pos,1200);
        S.Step({},.01);
        Verify(E.Suspicion==0,TEXT("rain masks a distant sound"));
        S.Noise({3040,2450,0},1200);
        S.Step({},.01);
        Verify(E.Suspicion>.15f && !E.Alert,TEXT("rain lets a close sound through"));
    }
    {
        FOrraSim S;
        S.Layout(); S.Reel=true;
        S.Nell.Pos={-1100,-626,0};
        FOrraInput I;
        I.Grapple=true; I.Yaw=180; I.Pitch=35;
        S.Step(I,.01f);
        for(int k=0;k<100;k++)S.Step({},.01f);
        UE_LOG(LogTemp,Display,TEXT("ORRA LAND %s"),*S.Nell.Pos.ToString());
        Verify(S.Nell.Pos.Z>840 && S.Nell.Grounded,TEXT("return to the locked loft above Bell Street"));
        I={}; I.Dir={-1,0,0};
        for(int k=0;k<180;k++)S.Step(I,.01f);
        for(int n=0;n<2;n++)
        {
            I.Dir={0,1,0}; I.Sprint=true;
            for(int k=0;k<(n==0?76:97);k++)
            {
                I.Jump=(k==(n==0?13:17)); S.Step(I,.01f);
            }
        }
        I={}; I.Use=true; S.Step(I,.01f);
        UE_LOG(LogTemp,Display,TEXT("ORRA LOFT %s"),*S.Nell.Pos.ToString());
        Verify(S.Letter,TEXT("jump across the collapsed landing for Evelyn's letter"));
    }
    {
        FOrraSim S; S.Layout();
        S.Nell.Pos={-1310,-617,0};
        S.Step({},.01);
        auto Awake=[&](EKind K){return S.Enemies[S.Nearest(K)].Present;};
        Verify(!Awake(EKind::Knell) && Awake(EKind::Moth),TEXT("the dry quay attracts the moth before midnight"));
        FOrraInput I; I.Sneak=true; I.Use=true;
        S.Step(I,.01);
        Verify(Awake(EKind::Knell) && !S.Storm(),TEXT("waiting at a shelter calls the midnight Sexton"));
        S.Pall=1;
        S.Step(I,.01);
        Verify(!Awake(EKind::Knell) && S.Storm() && !Awake(EKind::Moth) && Awake(EKind::Gutter),TEXT("downpour wakes exposed stone and drives off the moth"));
    }
    for(int Kind=0;Kind<int(EKind::Vale);Kind++)
    {
        TSet<FString> Attacks;
        for(double Range : {104.,193.,249.,316.,415.,505.,608.,725.,880.})
        {
            FOrraSim S;
            const EKind K=EKind(Kind);
            bool Swim=K==EKind::Veil || K==EKind::Drowned;
            const double Floor=Swim?-415.:0.;
            S.Nell.Swimming=Swim; S.Nell.Grounded=!Swim;
            S.Nell.HP=5000;
            S.Nell.Pos={3300+Range,0,Floor};
            S.Decks.Add({{3450,0,Swim?-685.:0.},{3400,2800,32}});
            auto& E=S.Enemies.AddDefaulted_GetRef();
            E.Home=E.Pos=E.Origin={3300,0,K==EKind::Sweep?285.:Floor};
            E.Seen=S.Nell.Pos; E.Active=E.Alert=true; E.Yaw=0; E.Kind=K;
            E.Suspicion=1;
            for(int j=0;j<620;j++)
            {
                S.Time+=.025;
                if(K==EKind::Gutter && j==240){S.SplashAt=S.Nell.Pos; S.SplashUntil=S.Time+1;}
                S.TickAI(.025);
                if(E.State==EAct::Wind || E.State==EAct::Swing)Attacks.Add(E.MoveName());
            }
        }
        const FString Report=FString::Printf(TEXT("%s attacks (%d)  %s"),Orra::Title(Kind),Attacks.Num(),*FString::Join(Attacks.Array(),TEXT(", ")));
        Verify(Attacks.Num()>=3,*Report);
    }
    auto Route=[&]()
    {
        FOrraSim S; S.Layout();
        auto& N=S.Nell;
        auto Travel=[&](double X,double Y,bool Dive=false,bool Rise=false)
        {
            for(int k=0;k<1400 && !S.Deaths;k++)
            {
                const FVector To=FVector(X,Y,0)-N.Pos;
                if(To.Size2D()<20 && (N.Grounded || N.Swimming) && S.HookLeft<=0) return true;
                FOrraInput I; I.Dir=To.GetSafeNormal2D(); I.Yaw=To.Rotation().Yaw;
                I.Dive=Dive;I.Ascend=Rise;I.Sprint=true;
                I.Tonic=N.HP<=50; S.Step(I,.01);
            }
            UE_LOG(LogTemp,Display,TEXT("ORRA ROUTE blocked toward %.0f %.0f at %s HP %.0f deaths %d"),X,Y,*N.Pos.ToString(),N.HP,S.Deaths);
            return false;
        };
        auto Fight=[&](EKind K)
        {
            int Id=S.Nearest(K);
            if(Id<0)return true;
            auto& E=S.Enemies[Id];
            for(int j=0;j<6000 && !S.Deaths && E.HP>0;j++)
            {
                FVector D=E.Pos-N.Pos;
                FOrraInput I; I.Yaw=D.Rotation().Yaw; I.Tonic=N.HP<=53;
                bool Near=D.Size2D()<S.BodyRadius(E)+153;
                if(!Near)I.Dir=D.GetSafeNormal2D();
                if(E.State==EAct::Wind && E.Timer<.13f && E.Parryable) I.Guard=true;
                else if(E.State==EAct::Wind && E.Timer<.09f && !E.Parryable && S.Dash<=0)
                {
                    I.Dir=Orra::Forward(I.Yaw+90);I.Evade=true;
                }
                else if(Near && S.Strike<=0 && E.State!=EAct::Wind)
                {
                    I.Heavy=S.Effort.CanLunge();
                    I.Attack=!I.Heavy && S.Effort.Form>.05f;
                }
                S.Step(I,.01);
            }
            UE_LOG(LogTemp,Display,TEXT("ORRA FIGHT %s left %.1f at %s Nell %.1f at %s tonics %d deaths %d"),Orra::Title(uint8(K)),E.HP,*E.Pos.ToString(),N.HP,*N.Pos.ToString(),S.TonicCount,S.Deaths);
            return E.HP<=0;
        };
        auto Use=[&](){FOrraInput I;I.Use=true;S.Step(I,.01);};
        auto Reel=[&](float Yaw)
        {
            FOrraInput I;I.Grapple=true;I.Yaw=Yaw;
            S.Step(I,.01);
            bool OK=S.HookLeft>0;
            for(int k=0;k<110;k++)S.Step({},.01);
            return OK;
        };
        if(!Travel(-2850,215))return false;
        Use();
        Verify(S.Done(EKind::Caller),TEXT("drop awning on bell ringer"));
        if(!Travel(-1320,0) || !Fight(EKind::Vale))return false;
        Verify(S.Reel && !S.On(1),TEXT("defeat Vale and open the quay"));
        if(!Travel(1760,16))return false;
        Verify(Reel(0) && N.Pos.X>2650,TEXT("reel across canal"));
        if(!Travel(3380,0) || !Travel(3380,-3080) || !Travel(3640,-3080) || !Travel(3640,-4370) || !Fight(EKind::Widow))return false;
        Verify(S.GardenWon,TEXT("defeat Miss Bell in gardens"));
        if(!Travel(4690,-4240))return false;
        Verify(Reel(0) && N.Pos.Z>870,TEXT("climb rafters with reel"));
        if(!Travel(5660,-5380))return false;
        Use(); Verify(S.Filled,TEXT("charge cistern"));
        if(!Travel(5630,-4240) || !Travel(3640,-4240) || !Travel(3640,-3060) || !Travel(3380,-3060) || !Travel(3380,0))return false;
        if(!Travel(4250,836)||!Travel(4270,1600))return false;
        for(int k=0;k<123;k++){FOrraInput I;I.Dive=true;S.Step(I,.01);}
        Use();Verify(S.Valve && N.Swimming && N.Pos.Z< -400,TEXT("dive to submerged valve"));
        if(!Travel(4270,560,false,true) || !Travel(3440,-340))return false;
        Use();Verify(S.Pall==1 && S.On(3),TEXT("uncover station"));
        Verify(S.Destination()==0,TEXT("the quay drum cannot call the hearse"));
        if(!Travel(3490,3230))return false;
        Use();Verify(S.Arrived(),TEXT("call the hearse from the surviving island"));
        if(!Travel(3490,4550) || !Fight(EKind::Hearse))return false;
        Verify(S.TrainWon && S.On(5),TEXT("defeat hearse and open shortcut"));
        if(!Travel(7290,4660) || !Travel(7290,0) || !Travel(9100,0))return false;
        if(!Fight(EKind::Paper) || !Fight(EKind::Vesper))return false;
        return S.Victory && !S.Deaths;
    };
    Verify(Route(),TEXT("continuous route from Bell Street through the opera"));
    Verify(OrraAudition(this),TEXT("render eight finite stereo contact cues from the 52-clip bank"));
    {
        Sim.YardReset(); YardRemainder=0; YardSampleValid=false; YardPending={};
        FOrraInput Weather;
        auto Expose=[&](int Frames){for(int I=0;I<Frames;++I)YardTick(Weather,1.f/30.f);};
        Expose(30);
        Verify(Sim.SurfaceFilm==0 && Sim.BootWater==0 && Sim.Fabric.Upper==0,TEXT("dry yard has no rain film"));
        Weather.Soak=true;
        Expose(30);
        const float Upper=Sim.Fabric.Upper;
        Verify(Sim.SurfaceFilm>.8f && Sim.BootWater>.9f && Upper>0,TEXT("yard shower wets skin, boots and fabric"));
        Weather.Soak=false;
        Expose(60);
        Verify(Sim.SurfaceFilm>0 && Sim.SurfaceFilm<.89f && Sim.BootWater<.9f && Sim.Fabric.Upper>0,
            TEXT("shelter removes input while retained moisture dries"));
        Expose(630);
        Verify(Sim.SurfaceFilm==0 && Sim.BootWater==0,TEXT("exposed surfaces dry after shower"));
    }
    // Exercise the real input accumulator and camera at frame rates which
    // are not divisors of 120. A fixed replay at 30 would miss this fault.
    for(const bool Sprint:{false,true})
    {
        Sim.YardReset(); YardRemainder=0; YardSampleValid=false; YardPending={};
        Sim.Nell.Pos={-710,-1160,0}; Yaw=Pitch=0; Zoom=348;
        CameraClearance=1; YardHeight.Reset(YardAimHeight); YardZoom.Reset(Zoom);
        FOrraInput Input;
        Input.Sprint=Sprint; Input.Dir=FVector(1,0,0); Input.ForwardAxis=1;
        for(int Frame=0;Frame<42;++Frame)
        {
            YardTick(Input,1.f/30.f); PresentFrame(1.f/30.f,false);
        }
        const double Velocity=Sprint?540.:Orra::YardWalkSpeed;
        double Peak=0.;
        for(int Repeat=0;Repeat<10;++Repeat)
        for(const float Hz:{144.f,48.f,90.f,30.f,75.f,165.f,53.f,60.f})
        {
            const FVector From=Eye;
            YardTick(Input,1.f/Hz);
            const FVector Physics=Sim.Nell.Pos;
            PresentFrame(1.f/Hz,false);
            Peak=FMath::Max(Peak,(Eye-From-FVector(Velocity/Hz,0,0)).Size());
            if(Physics!=Sim.Nell.Pos)Peak=1.e4;
        }
        UE_LOG(LogTemp,Display,TEXT("YARD_PACING %.0f cm/s worst frame error %.5f cm"),Velocity,Peak);
        Verify(Peak<.015,Sprint?TEXT("sprint camera remains level across variable intervals"):
            TEXT("walk camera remains level across variable intervals"));
    }
    {
        Orra::Stations[6].Place(Sim);
        YardPending={}; YardRemainder=0; YardSampleValid=false;
        double LargestError=0.;
        int Launches=0;
        for(int Frame=0;Frame<Orra::ShotFrames;++Frame)
        {
            const bool Planted=Sim.Nell.Grounded;
            YardTick(Orra::CourseInput(5,Frame,Sim),1.f/60.f);
            LargestError=FMath::Max(LargestError,(PresentationRoot()-Sim.Nell.Pos).Size());
            if(Planted && !Sim.Nell.Grounded && Sim.Nell.Vel.Z>50)++Launches;
        }
        Verify(Launches==3 && LargestError<.001,
            TEXT("At 60 Hz all three live gap jumps show the same completed ticks as capture"));
        Sim.Nell.Vel={}; YardSampleValid=true; YardRemainder=1.f/240.f;
        PreviousRoot=Sim.Nell.Pos-FVector(2.,0.,0.);
        Verify(PresentationRoot()==Sim.Nell.Pos,TEXT("A stopped boot cannot predict through contact"));
        YardRemainder=0; YardSampleValid=false; YardPending={};
    }
    Sim.YardReset(); Yaw=180; Pitch=0; Zoom=348; YardZoom.Reset(Zoom);
    // This fixture starts 26 cm below the standing deck. Start the height
    // filter there too, so the boom intersects the beam on frame zero.
    YardHeight.Reset(YardAimHeight-26); CameraClearance=1;
    // Slide the camera anchor toward the timber wall at constant speed.
    double Error=0.;
    for(int Frame=0;Frame<=80;++Frame)
    {
        Sim.Nell.Pos=FVector(291.+Frame,0,-26);
        UpdateView(.016f);
        Error=FMath::Max(Error,FMath::Abs(Eye.X-526.));
    }
    Verify(Error<.01,TEXT("camera boom maintains continuous 14 cm clearance at the timber rail"));
    Sim.Nell.Pos=FVector(510,0,0);
    CameraClearance=1;
    YardHeight.Reset(YardAimHeight);
    double RailReach=1.;
    for(int I=0;I<=120;++I)
    {
        Yaw=180.f-I*.65f;
        Pitch=-8.f*FMath::Sin(I*PI/120.);
        UpdateView(1.f/60);
        RailReach=FMath::Min(RailReach,double(CameraClearance));
    }
    Verify(RailReach>.999,TEXT("full camera orbit distance beside the low rail at standing height"));
    UE_LOG(LogTemp,Display,TEXT("ORRA TEST RESULT %d passed, %d failed"),Count-Failed,Failed);
    if(Failed)FPlatformMisc::RequestExitWithStatus(false,1);
}
