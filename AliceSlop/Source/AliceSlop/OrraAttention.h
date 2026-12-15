#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "OrraResponse.h"
#include "OrraSceneGaze.h"
#include "OrraWindowData.h"

// Advance the live face once per head. The action, neck and eye clocks are independent.
struct FOrraAttention
{
    bool Live=false;
    // The full listening performance is a source of interruptible gestures.
    // A cut at the resting mark starts the original performance. Subsequent
    // watches draw separate phrases, so input never rewinds the body.
    OrraWindow::FSample Track{};
    float BlendTrack=0, FaceTrack=0, Frame=97, EndFrame=288, Wait=0, Pace=1, EndHold=0;
    double Fraction=0.; // retain subframe precision when publishing the float clock
    // Preserve the last authored gesture as the shoulders begin to move.
    // Releasing gaze and releasing a resting hand have different time scales.
    float RestFrame=97, RestTrack=0;
    bool EnteredYard=false;
    int32 LastCue=-1, Subject=-1;
    FRandomStream Cues{1779};
    Orra::FResponse Participation, EyeH, EyeV, TurnH, TurnV, Depth, FollowWeight;
    FQuat Globe[2]={FQuat::Identity,FQuat::Identity};
    bool Aligned=false;
    float Mix(float Base,float Sample)const{return FMath::Lerp(Base,Sample,FaceTrack);}
    Orra::FSceneGaze Scene;
    FVector SightOrigin{};
    // A quiet thought biases scene sampling. Give it a small, variable change
    // of direction, a dwell, then a gradual release. The reference performance
    // retains its original globe tracks while it owns the shot.
    enum class EQuiet:uint8 { Rest, Reflect, Attend, Settle };
    EQuiet QuietMode=EQuiet::Rest;
    FRandomStream Thoughts{5167};
    Orra::FResponse EaseIn, Nod, Incline, Tilt;
    FVector2f Regard{},Ambient{},FromRegard{},ToRegard{};
    // Where the eyes rest. Regard eases for the neck and the face. The eyes
    // jump to a thought's landmark and then between points beside it.
    FVector2f Landmark{},Offset{};
    float Refix=1.1f;
    FRandomStream Glances{1009};
    // Eased yaw and pitch in degrees, supplied after Step by the live hand
    // gesture. Never seed a subsequent fixation with the hand's offset.
    FVector2f GestureLook{};
    float QuietAge=0,QuietSpan=0,QuietMove=0, Calm=0,QuietRoll=0,FromRoll=0;
    bool Resting=false, FollowingTake=false, AtEase=false;
    // Unmixed aiming for the live end of the NP01 crossfade.
    float LivePitch=0,LiveYaw=0;
    float LivePitchByEye[2]={}, LiveYawByEye[2]={};
    // Shared light reflex. Hold off the response at light transitions and
    // reopen more slowly than constriction. Times are animation settings.
    float PupilRadius=1.f, RetinalLight=.5f, LightDelay=0;
    Orra::FResponse Aperture;
    bool Exposed=false;
    void AdaptPupil(float Exposure01,float Dt,bool Cut)
    {
        const float Light=FMath::Clamp(Exposure01,0.f,1.f);
        const bool Reset=!Exposed || Cut;
        if(Reset || FMath::Abs(Light-RetinalLight)<.018f)LightDelay=0;
        else LightDelay+=Dt;
        if(Reset || LightDelay>=.18f)
        {
            RetinalLight=Light;
            LightDelay=0;
        }
        const float TargetSize=FMath::Lerp(1.28f,.72f,RetinalLight);
        if(Reset)Aperture.Reset(TargetSize);
        PupilRadius=FMath::Clamp(Aperture.Step(TargetSize,TargetSize<PupilRadius?8.6f:3.6f,Dt),.72f,1.28f);
        Exposed=true;
    }

    FRandomStream Ocular{9811};
    Orra::FResponse DriftH, DriftV;
    float FineHold=.83f, FineH=0,FineV=0;
    void Refine(float Dt)
    {
        FineHold-=Dt;
        if(FineHold<=0 && Blink(0)<.1f && FMath::Abs(EyeH.Rate)<5 && FMath::Abs(EyeV.Rate)<5)
        {
            FineH=Ocular.FRandRange(-.16f,.16f);
            FineV=Ocular.FRandRange(-.085f,.085f);
            FineHold=Ocular.FRandRange(.48f,1.64f);
        }
        DriftH.Step(FineH,72.f,Dt);
        DriftV.Step(FineV,72.f,Dt);
    }
    FOrraAttention LivePose()const
    {
        FOrraAttention A=*this;
        A.FaceTrack=0;
        if(Aligned){A.EyePitch=LivePitch; A.EyeYaw=LiveYaw;}
        return A;
    }

    void Think(float Dt,bool Still,bool Cut)
    {
        const bool Free=Still && AtEase && FaceTrack<.001f;
        if(Cut || (Still && !Resting))
        {
            QuietMode=EQuiet::Rest; QuietAge=0; QuietMove=.58f;
            QuietSpan=Thoughts.FRandRange(3.6f,Free?5.3f:6.7f);
            FromRoll=Tilt.Value; QuietRoll=0;
            FromRegard=Ambient; ToRegard=FVector2f::ZeroVector;
            Offset=FVector2f::ZeroVector; Refix=1.1f;
            if(Cut)EaseIn.Reset(Still?1.f:0.f);
        }
        Resting=Still;
        Calm=FMath::Clamp(EaseIn.Step(Still?1.f:0.f,Still?4.3f:22.f,Dt),0.f,1.f);
        if(!Still)return;
        QuietAge+=Dt;
        if(QuietAge>=QuietSpan)
        {
            QuietAge-=QuietSpan;
            FromRegard=Ambient;
            FromRoll=Tilt.Value;
            const float Draw=Thoughts.FRand();
            if(QuietMode==EQuiet::Attend || QuietMode==EQuiet::Reflect)
                QuietMode=EQuiet::Settle;
            else if(QuietMode==EQuiet::Settle || Draw<(Free?.16f:.36f))QuietMode=EQuiet::Rest;
            else QuietMode=Draw<(Free?.58f:.75f)?EQuiet::Reflect:EQuiet::Attend;
            const bool Soft=QuietMode==EQuiet::Settle || QuietMode==EQuiet::Rest;
            const bool Listening=QuietMode==EQuiet::Attend;
            const float Span=Soft?.62f:Listening?3.7f:1.85f;
            ToRegard.X=Thoughts.FRandRange(-Span,Span);
            // Attending to a sound should differ from thinking in place.
            // Keep both sides available and bias toward a readable offset.
            if(Free && Listening)
                ToRegard.X=FMath::Sign(ToRegard.X)*(1.8f+.51f*FMath::Abs(ToRegard.X));
            ToRegard.Y=QuietMode==EQuiet::Reflect?Thoughts.FRandRange(-3.1f,-1.4f):Thoughts.FRandRange(-.74f,.32f);
            QuietRoll=Listening?Thoughts.FRandRange(-1.25f,1.25f):0.f;
            QuietMove=QuietMode==EQuiet::Settle?.54f:Thoughts.FRandRange(.18f,.33f);
            if(Free)
            {
                // The quintic reaches 1.875 times its mean angular speed.
                QuietMove=FMath::Max(QuietMove,.046f*(ToRegard-FromRegard).Size());
                QuietSpan=QuietMode==EQuiet::Rest?Thoughts.FRandRange(3.64f,5.43f):
                    Soft?Thoughts.FRandRange(2.15f,2.86f):Thoughts.FRandRange(2.22f,3.23f);
            }
            else QuietSpan=QuietMode==EQuiet::Rest?Thoughts.FRandRange(3.8f,7.4f):Thoughts.FRandRange(2.15f,4.7f);
            // A new thought lands on its own point and restarts the wait.
            Offset=FVector2f::ZeroVector;
            Refix=Dt-QuietAge+Glances.FRandRange(.8f,2.6f)*(QuietMode==EQuiet::Attend?1.9f:1.f);
        }
        const FVector2f Hand=Free?GestureLook:FVector2f::ZeroVector;
        Ambient=FMath::Lerp(FromRegard,ToRegard,Ease(QuietAge/QuietMove));
        Regard=Ambient+Hand;
        // Between thoughts the eyes step sideways by 0.8 to 2.6 degrees to
        // another point within the thought's reach, every 0.8 to 2.6 s and
        // less often while attending. Each wait carries its remainder, so
        // the sequence does not depend on frame rate. No step during a
        // blink or in the last quarter second before a new thought.
        if(Free)Refix-=Dt;
        if(Refix<=0.f && QuietSpan-QuietAge>.25f && Blink(0)<.1f)
        {
            const float Low=FMath::Max(-2.f,-3.7f-ToRegard.X),High=FMath::Min(2.f,3.7f-ToRegard.X);
            float Hop=Glances.FRandRange(.8f,2.6f);
            if(Glances.FRand()<.5f)Hop=-Hop;
            if(Offset.X+Hop<Low || Offset.X+Hop>High)Hop=-Hop;
            Offset.X=FMath::Clamp(Offset.X+Hop,Low,High);
            Offset.Y=FMath::Clamp(Glances.FRandRange(-.9f,.5f),-3.1f-ToRegard.Y,.32f-ToRegard.Y);
            Refix=FMath::Max(.1f,Refix+Glances.FRandRange(.8f,2.6f)*(QuietMode==EQuiet::Attend?1.9f:1.f));
        }
        Landmark=ToRegard+Offset+Hand;
        const float Lead=Ease((QuietAge-.18f)/.61f);
        // The hand is already easing. Let the same neck springs take up a
        // share of its travel. Fixate subtracts the actual angular response.
        Incline.Step(.34f*FMath::Lerp(FromRegard.X,ToRegard.X,Lead)+.40f*Hand.X,6.f,Dt);
        Nod.Step(.47f*FMath::Lerp(FromRegard.Y,ToRegard.Y,Lead)+.46f*Hand.Y,5.2f,Dt);
        Tilt.Step(Free?FMath::Lerp(FromRoll,QuietRoll,Lead):QuietRoll,4.f,Dt);
        // Avoid an onset on every thought. Keep the concern and surprise
        // controls out of repose, even when the orbit camera moves.
        Notice=Locate=0;
        Inspect=.16f*Ease(-Regard.Y/3.f);
        Listen=.21f*FMath::Abs(Tilt.Value);
        Bias=Tilt.Value*.65f;
        LipContact=.44f-.075f*RestBreath+.043f*Inspect;
        Pressure=.043f+.015f*Listen;
        Part=.03f+.026f*RestBreath;
    }
    FQuat RestingHead()const
    {
        const auto Base=OrraWindow::AtFrame(97.f);
        return FRotator(Base.HeadPitchDeg+Nod.Value-RestPitch(),
            Base.HeadYawDeg+Incline.Value,Base.HeadRollDeg+Tilt.Value).Quaternion();
    }
    float RestBreath=0, Recuperating=0;
    float RestPitch()const{return .34f*RestBreath+Recuperating*(2.3f-1.2f*RestBreath);}
    void ListenToYard(float Dt,bool Available,bool Cut,bool Reference)
    {
        if(!EnteredYard || Cut)
        {
            EnteredYard=true;
            Participation.Reset(Available?1.f:0.f);
            FollowingTake=Reference && Available;
            Frame=97; Fraction=0.; EndFrame=FollowingTake?288.f:143.f; Pace=1; EndHold=0;
            Wait=Available?0.f:.39f;
        }
        else if(!Available)
        {
            Wait=.24f; EndHold=0; FollowingTake=false;
            // Do not resume a blink or a half-completed turn after an action.
            if(Participation.Value<.015f){Frame=EndFrame;Fraction=0.;}
        }
        else if(Wait>0)
        {
            Wait=FMath::Max(0.f,Wait-Dt);
            EndHold=FMath::Max(0.f,EndHold-Dt);
        }
        else if(Frame>=EndFrame && Participation.Value<.01f)
        {
            // Include the buckle reach from its onset. Only the shoulders
            // and hands borrow this phrase, never its recorded fixation.
            constexpr int Marks[][2]={{97,143},{110,145},{171,216},{192,242},{213,288},{150,207}};
            const int Count=AtEase?UE_ARRAY_COUNT(Marks):UE_ARRAY_COUNT(Marks)-1;
            int Pick=Cues.RandRange(0,Count-1);
            if(Pick==LastCue)Pick=(Pick+Cues.RandRange(1,Count-1))%Count;
            LastCue=Pick; Frame=Marks[Pick][0];Fraction=0.;EndFrame=Marks[Pick][1];
            Pace=Pick==2 || Pick==4 || Pick==5?1.f:Cues.FRandRange(.76f,.97f);
        }
        else if(Frame<EndFrame)
        {
            const float Rate=OrraWindow::Fps*Pace;
            const double Next=double(Frame)+Fraction+double(Rate)*Dt;
            Frame=float(FMath::Min(double(EndFrame),Next));
            Fraction=Frame<EndFrame?Next-double(Frame):0.;
            if(Frame>=EndFrame)
            {
                // The final sample occupies a full source-frame interval.
                // Account for any fraction already consumed by this tick.
                EndHold=float(FMath::Max(0.,(EndFrame+1.-Next)/Rate));
                Wait=Cues.FRandRange(1.6f,2.52f);
            }
        }
        if(Frame>=EndFrame && EndHold<=0)FollowingTake=false;
        Think(Dt,Available && !FollowingTake,Cut);
        Track=OrraWindow::AtFrame(Frame);
        // Let the response decay during the pause. Fading over the last
        // ten source frames pulled the eyes, neck and fingers off track.
        const float Envelope=Available && ((Wait<=0 && Frame<EndFrame) || EndHold>0) ? 1.f : 0.f;
        BlendTrack=Participation.Step(Envelope,Available?5.7f:23.f,Dt);
        // Returning from a fast release to a slower wait can carry enough
        // velocity to cross zero. Stop at the boundary before the face and
        // resting hands inherit an extrapolating blend or a stale velocity.
        if(BlendTrack<0.f || BlendTrack>1.f)
        {
            BlendTrack=FMath::Clamp(BlendTrack,0.f,1.f);
            Participation.Reset(BlendTrack);
        }
        // Only a directed performance owns the Blender face clock. Free
        // shoulder phrases cannot interrupt a live blink or an intake.
        FaceTrack=FollowingTake?BlendTrack:Cut?0.f:FMath::Min(FaceTrack,BlendTrack);
        if(Available || Cut)
        {
            RestFrame=Frame;
            RestTrack=BlendTrack;
        }
    }

    // Keep the real gaze and respiratory clock independent of the borrowed
    // shoulder phrases. Strong exertion also reduces the contribution of
    // baked face samples so they cannot seal the lips over an intake.
    void Respond(float AttentionLevel,float BreathDebt,float Intake)
    {
        Recuperating=FollowingTake?0.f:BreathDebt;
        if(FollowingTake)return;
        const float Alert=FMath::Clamp(AttentionLevel,0.f,1.f);
        const float Pant=BreathDebt*(.47f+.53f*Intake);
        BlendTrack*=1.f-.84f*BreathDebt;
        Notice*=1.f-Alert;
        Locate*=1.f-Alert;
        Inspect=FMath::Lerp(Inspect,.59f,Alert);
        Listen=FMath::Lerp(Listen,.16f,Alert);
        // Firm the mouth only as far as respiration allows.
        Pressure+=.045f*Alert*(1.f-BreathDebt);
        if(Resting)
        {
            // RestTrack is held when leaving repose. Scale only fresh samples
            // so an interruption cannot damp the held hand pose every tick.
            RestTrack*=1.f-.50f*BreathDebt;
            LipContact=FMath::Max(0.f,LipContact-.34f*Pant);
            Part+=.132f*Pant;
        }
    }

    // Resolve one common spatial fixation through both posed sockets. Each
    // pupil originates on a different optical axis in the exported UV mesh.
    void Fixate(FQuat& Pose,FVector Ray,int32 Id,float Dt,bool Cut,float HeadWeight)
    {
        Subject=Id;
        const FRotator Dir=Ray.Rotation();
        const float Az=FMath::Clamp(float(Dir.Yaw),-46.f,46.f);
        const float El=FMath::Clamp(float(Dir.Pitch),-26.f,27.f);
        // Smooth inverse distance, proportional to binocular disparity.
        const float Range=1.f/FMath::Max(float(Ray.Size()),8.f);
        if(!Aligned || Cut)
        {
            FollowWeight.Reset(HeadWeight); EyeH.Reset(Az); EyeV.Reset(El); Depth.Reset(Range);
            TurnH.Reset(.56f*(Az-float(Pose.Rotator().Yaw)));
            TurnV.Reset(.58f*(El-float(Pose.Rotator().Pitch)));
        }
        Aligned=true;
        // The eyes jump to a new point. About 35 deg/s for one degree and
        // 270 deg/s for eight, complete in three frames at 60 Hz.
        EyeH.TurnTo(Az,115.f,520.f,Dt);
        EyeV.TurnTo(El,115.f,430.f,Dt);
        Depth.Step(Range,18.f,Dt);
        // Stagger the living gaze and upper cervical response. Suppress
        // extra head motion during authored traversal contact and aiming.
        const float YawError=FMath::FindDeltaAngleDegrees(float(Pose.Rotator().Yaw),EyeH.Value);
        const float H=TurnH.TurnTo(.56f*FMath::Clamp(YawError,-46.f,46.f),9.f,46.f,Dt);
        // Share only the residual elevation with the neck. Otherwise the
        // solver doubles a downward glance already present in the run.
        const float V=TurnV.TurnTo(.58f*(EyeV.Value-float(Pose.Rotator().Pitch)),8.f,37.f,Dt);
        const FQuat Oriented=FRotator(V,H,-.081f*H).Quaternion();
        Pose=FQuat::Slerp(Pose,Oriented*Pose,FollowWeight.Step(HeadWeight,13.f,Dt));
        Pose=FQuat::Slerp(Pose,FRotator(Track.HeadPitchDeg,Track.HeadYawDeg,Track.HeadRollDeg).Quaternion(),FaceTrack);
    }

    // Only after the seated head, roll, cervical effort and translation
    // have settled do we know the two actual globe centres. No second tick.
    FVector ResolveEyes(FQuat Pose,FVector SocketOffset)
    {
        FVector Aim=Pose.UnrotateVector(FRotator(EyeV.Value,EyeH.Value,0).Vector()/
            FMath::Max(1.e-8f,Depth.Value)+SocketOffset);
        // Release an unreachable fixation through a shoulder roll. Avoid a
        // discontinuous change of ocular side when passing through inversion.
        const double Length=FMath::Max(Aim.Size(),.01);
        const double ReleaseEye=1.-FMath::SmoothStep(.32,.72,Aim.X/Length);
        Aim=FMath::Lerp(Aim,FVector(Length,0.,0.),ReleaseEye);
        Aim=FRotator(DriftV.Value,DriftH.Value,0).RotateVector(Aim);
        LivePitch=LiveYaw=EyeYaw=EyePitch=0;
        for(int I=0;I<2;I++)
        {
            const auto& Optic=I?Track.R:Track.L;
            const FVector Bind=I ? FVector(1.61810257,-.06923061,-.03368612) : FVector(1.62118115,.05239006,-.03588516);
            const auto Desired=(Aim-FVector(0,I?3.04519:-3.04519,I?-.015:.015)).Rotation();
            const float Y=FMath::Clamp(float(Desired.Yaw),-21.f,21.f);
            const float P=FMath::Clamp(float(Desired.Pitch),-14.f,15.f);
            const auto Driven=FQuat::FindBetweenNormals(Bind.GetSafeNormal(),FRotator(P-1.6f*Blink(0),Y,0).Vector());
            // A directed take still supplies its fitted eye vertices in Night->Pose.
            Globe[I]=Driven;
            LivePitchByEye[I]=P;
            LiveYawByEye[I]=Y;
            LiveYaw+=.5f*Y;
            LivePitch+=.5f*P;
            EyeYaw+=.5f*Mix(Y,Optic.AimYawDeg);
            EyePitch+=.5f*Mix(P,Optic.AimPitchDeg);
        }
        return Aim;
    }

    FRotator Head=FRotator::ZeroRotator;
    float EyeYaw=0, EyePitch=0;
    float Notice=0, Inspect=0, Listen=0, Locate=0, Release=0, Bias=0;
    float LipContact=0, Part=0, Pressure=0;

    float Blink(float Delay) const
    {
        const float U=(float(Clock-BlinkAt)-Delay)/BlinkScale;
        return Ease(U/.093f)-Ease((U-.131f)/.201f);
    }

    void Step(float Time,float Dt,float Effort,float Winded,float Intake,float Lock,float LookAhead,bool Cut)
    {
        if(!Live || Cut || Time<LastTime)
        {
            *this=FOrraAttention{};
            Live=true;
            NextBlink=Random.FRandRange(2.3f,4.45f);
            Deadline=Hold(Watch);
        }
        LastTime=Time;
        GestureLook=FVector2f::ZeroVector;
        AtEase=Winded<=.225f && Effort<.05f && Lock<.01f;
        RestBreath=Intake;
        Clock+=FMath::Max(0.f,Dt); // pause during hit stop
        // Always process events in time order, even across skipped frames.
        if(Resting || FollowingTake)Deadline=Clock+1.8;
        while(FMath::Min(Deadline,NextBlink)<=Clock)
        {
            if(Deadline<=NextBlink)Decide(Deadline);
            else if(NextBlink-MovedAt<.36)NextBlink+=.46;
            else
            {
                BlinkAt=NextBlink;
                BlinkScale=Random.FRandRange(.9f,1.14f);
                // Mostly two to four seconds apart with an occasional long
                // stare. About 17 a minute at rest and 27 while moving.
                const float Spread=Random.FRand();
                NextBlink+=(Resting?1.f:.62f)*(1.4f+7.2f*Spread*Spread*(.55f+.45f*Spread));
            }
        }
        Refine(Dt);
        const float Load=FMath::Clamp(Effort,0.f,1.f);
        const float Focus=FMath::Clamp(Lock,0.f,1.f);
        const float Directed=FMath::Max(Focus,FMath::SmoothStep(2.f,21.f,FMath::Abs(LookAhead)));
        Freedom+=((1-Directed)-Freedom)*(1-FMath::Exp(-Dt*(Directed>.2f?17.f:5.f)));
        const float Age=float(Clock-Entered);
        const float Travel=float(Clock-MovedAt);
        const float Mix=Blend(Age);
        auto Weight=[&](EState State)
        {
            return Freedom*FMath::Lerp(Before[State],Mode==State?Gain:0.f,Mix);
        };
        Notice=Freedom*Gain*(Ease((Travel-.025f)/.19f)-Ease((Travel-.27f)/.55f));
        Locate=Weight(LocatePoint);
        Inspect=Weight(Study)+.80f*Directed+.18f*Load;
        Listen=Weight(Hear)+.28f*Weight(Recheck);
        Release=(Mode==Hear || Mode==Watch)?Freedom*Gain*(Ease((Age-.11f)/.31f)-Ease((Age-.50f)/.67f)):0;
        Bias=FMath::Lerp(OldBias,Side,Mix);

        // Expressions can tilt the head but cannot choose a fixation.
        Head=FRotator(-.46f*Inspect,0.,1.68f*Bias*Listen-.68f*Inspect+.55f*Weight(Recheck));

        // Same intake that lifts the collar. Ventilation outlasts the burst.
        const float Air=FMath::Clamp(.36f*Load+.64f*Winded,0.f,1.f);
        LipContact=FMath::Clamp(.46f+.32f*Release-.21f*Notice-.10f*Locate
            -.08f*Intake-.32f*Air,0.f,.85f);
        Part=.027f+.03f*Intake+.082f*Notice+.04f*Locate+.12f*Air*(.4f+.6f*Intake);
        Pressure=.050f+.054f*Release+.026f*Listen+.044f*Load;
    }

private:
    enum EState : uint8 { Watch,LocatePoint,Study,Hear,Recheck,Count };
    EState Mode=Watch;
    // UE's generator differs from Python's. This seed gives a short first
    // watch and a visible change of fixation before the first blink.
    FRandomStream Random{5};
    double Clock=0, Deadline=0, Entered=-10, MovedAt=-10, BlinkAt=-10, NextBlink=0;
    float LastTime=0, BlinkScale=1, Freedom=1, Gain=1, Side=1, OldBias=1;
    float Before[Count]={};
    static float Ease(float T)
    {
        T=FMath::Clamp(T,0.f,1.f);
        return T*T*T*(10.f+T*(6.f*T-15.f));
    }
    float Blend(float Age) const {return Ease((Age-.11f)/(Mode==LocatePoint?.44f:.66f));}
    float Hold(EState State) const
    {
        static constexpr float Range[][2]={{2.4f,5.7f},{.65f,1.33f},{1.65f,3.65f},{1.8f,4.2f},{.84f,1.68f}};
        return .86f*Random.FRandRange(Range[State][0],Range[State][1]);
    }
    void Decide(double At)
    {
        static constexpr float Edges[Count][Count]={
            {.41f,.32f,0,.20f,.07f}, {.14f,.16f,.52f,.18f,0}, {.29f,.21f,.24f,.26f,0},
            {.15f,.24f,0,.28f,.33f}, {.38f,0,.35f,0,.27f}};
        float Weights[Count],Sum=0;
        for(int32 I=0;I<Count;++I)
        {
            Weights[I]=Edges[Mode][I]*(I==Mode?1.27f:1.f);
            Sum+=Weights[I];
        }
        float Draw=Random.FRand()*Sum;
        int32 Next=0;
        while(Next<Count-1 && Draw>=Weights[Next])Draw-=Weights[Next++];
        const EState State=EState(Next);
        Deadline=At+Hold(State);
        if(State==Mode)return; // prolong the fixation without replaying onset
        if(State==LocatePoint || State==Recheck)MovedAt=At;
        const float Mix=Blend(float(At-Entered));
        for(int32 I=0;I<Count;++I)Before[I]=FMath::Lerp(Before[I],I==Mode?Gain:0.f,Mix);
        OldBias=FMath::Lerp(OldBias,Side,Mix);
        Side=Random.FRand()<.5f?-1.f:1.f;
        Gain=Random.FRandRange(.81f,1.06f);
        Mode=State;
        Entered=At;
    }
};
