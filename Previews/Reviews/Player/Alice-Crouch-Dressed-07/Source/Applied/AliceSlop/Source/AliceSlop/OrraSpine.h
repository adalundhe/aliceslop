#pragma once
#include "OrraResponse.h"
#include "OrraMuscles.h"

namespace Orra
{
// Animator trims are additive, in degrees. The clavicles live in the
// sternum frame, while the belt is independent of the upper trunk.
struct FTrunkPose
{
    FRotator Pelvis{}, Lower{}, Ribs{}, Sternum{}, Clavicle[2]{};
    float Effort[FAxialRecruitment::Channels]{}, Brace=0;
    // Share of the muscle-driven bend and tilt that the upper ribs give
    // back, so the waist works while the shoulders stay where they were
    // asked to be. Zero leaves the whole column to the muscles.
    float Carriage=0;
    // Authored regional angles relative to the unguided posture. The
    // shared skeleton supplies the inherited fraction along each arc.
    double BeltPitch=0.,LumbarPitch=0.,RibPitch=0.,SternumPitch=0.;
    void Guide(double Belt,double Waist,double Thorax,double Top)
    {
        BeltPitch+=Belt;
        LumbarPitch+=Waist;
        RibPitch+=Thorax;
        SternumPitch+=Top;
    }
    // The pelvis's change of velocity over this frame in the actor frame,
    // in cm/s. Slack is how loose a tired trunk hangs. Follow is the share
    // of the answer allowed: none with the hands on a ledge or the back on
    // the deck.
    FVector Shove{};
    float Slack=0, Follow=1;
    float WallDrive[3][2]{};
    bool Set(FName Bone,FRotator Angles)
    {
        if(Bone==TEXT("Reset")){*this={};return true;}
        auto Clamp=[](double A){return FMath::Clamp(A,-15.,15.);};
        const FRotator Local(Clamp(Angles.Pitch),Clamp(Angles.Yaw),Clamp(Angles.Roll));
        if(Bone==TEXT("Pelvis"))Pelvis=Local;
        else if(Bone==TEXT("Lumbar"))Lower=Local;
        else if(Bone==TEXT("Ribs"))Ribs=Local;
        else if(Bone==TEXT("Sternum"))Sternum=Local;
        else if(Bone==TEXT("Left"))Clavicle[0]=Local;
        else if(Bone==TEXT("Right"))Clavicle[1]=Local;
        else return false;
        return true;
    }
};

// Forward momentum persists past the propulsive step. Separate the
// transient drive from the pitch held at speed. Neither is keyed to time
// since the run button was pressed. Units are cm/s and cm/s^2.
struct FRunLoad
{
    FResponse Carry, Launch;
    void Step(float ForwardSpeed,float ForwardAccel,bool Ground,float Dt,bool Cut)
    {
        const float Moving=Ground?FMath::SmoothStep(165.f,510.f,ForwardSpeed):0.f;
        const float Force=Ground?FMath::SmoothStep(380.f,1130.f,ForwardAccel)*
            FMath::SmoothStep(0.f,78.f,ForwardSpeed):0.f;
        if(Cut){Carry.Reset(Moving);Launch.Reset(Force);}
        Carry.Step(Moving,Moving>Carry.Value?28.f:14.f,Dt);
        Launch.Step(Force,Force>Launch.Value?34.f:13.f,Dt);
    }
};

// Local space in cm. The waist, lumbar spine, floating ribs and sternum have
// separate angular velocities. Build a bent centreline from their tangents.
// Every attachment uses the same integral, including the two sleeve heads.
struct FYardSpine
{
    static constexpr int Base=99, Top=135, Count=Top-Base;
    FSwing Hip, Lumbar, Rib, Collar[2];
    // Share the moving waist with the skirt across all ground gaits.
    float WalkWeight=0.f;
    static FVector RootFor(int SideId){return FVector(4.2,SideId?2.1:-2.1,134.2);}
    FVector Socket(int SideId,const FVector& Point) const
    {
        const FVector Root=RootFor(SideId);
        return Root+Collar[SideId].Basis.RotateVector(Point-Root);
    }
    FResponse Fore, Side, Sink, Pivot;
    FRunLoad Run;
    FQuat Rotation[Count+1]{};
    FVector Bias[Count+1]{};
    FVector Arc{};
    // During a recorded pose the yoke height already includes breathing.
    float CapturedLift=0;
    double BreathAt(double Height) const
    {
        return 1.-CapturedLift*FMath::SmoothStep(119.,134.,Height);
    }
    FVector RibFit{}, CollarFit{}, SleeveFit[2]{};
    FSwing Link[18];
    // Follow-through of the lower back and of the ribs above it, in degrees
    // for a shove forward, to her right and upward. Sustained is the part
    // of each push she is already leaning into.
    FSpring WhipLow[3], WhipHigh[3];
    FResponse Sustained[3];
    // A change of velocity still to be felt. The simulation launches and
    // lands in one tick. A body takes a few frames over it.
    float Unfelt[3]{};
    FVector RestAxis[Count+1]{};
    FAxialRecruitment Muscle;
    FMotorUnit NeckMotor[2];
    // Completed C3 motion expressed relative to the fitted C7.
    FTransform Cervical03=FTransform::Identity;
    double NeckLength[2]{1.,1.};

    // Use the fitted head pivot after cervical integration and the seated
    // blend. The common facing, roll and floor lift cancel in this chord.
    void MeasureNeck(const FQuat& Head,const FVector& FromC7,const FVector& BindFromC7)
    {
        const FVector C7=OrraAxial::Spine[17];
        for(int I=0;I<2;++I)
        {
            const auto& Span=OrraMuscle::Limb[OrraMuscle::SCM][I];
            const FVector BaseAt=Sternum.RotateVector(Span.A-C7);
            const FVector Mastoid=FromC7+Head.RotateVector(Span.B-C7-BindFromC7);
            NeckLength[I]=(Mastoid-BaseAt).Size()/Span.Rest;
        }
    }

    FQuat NeckEffort(FQuat NeckTarget,double Dt,bool Reset,double Free,double Left=1.,double Right=1.)
    {
        const FQuat Relative=(Sternum.Inverse()*NeckTarget).GetNormalized();
        const FRotator Angles=Relative.Rotator();
        double Tension[2];
        for(int I=0;I<2;I++)
        {
            const auto& U=OrraTissue::Limb[OrraMuscle::SCM][I];
            // Feed back the last completed pose without advancing twice.
            const double Length=Reset?1.:NeckLength[I];
            const double Intent=.055+FMath::Max(0.,-Angles.Pitch/75.)+
                FMath::Max(0.,(I?-1.:1.)*Angles.Yaw/90.);
            Tension[I]=NeckMotor[I].Advance(U,Intent,Length,Dt,Reset,I?Right:Left)/118.; // Reference SCM load in newtons
        }
        // Only couple lateral flexion to voluntary neck rotation. Never
        // translate the head or pull an authored idle back to a rest frame.
        return (NeckTarget*FRotator(0.,0.,Free*2.4*(Tension[1]-Tension[0])).Quaternion()).GetNormalized();
    }
    FQuat Sternum=FQuat::Identity;
    // Correct small differences in height and origin between the display
    // bind and the Night armature. Retain both sagittal curves.
    static FVector RestAt(int I)
    {
        const auto* P=OrraAxial::Spine;
        const double T=P[I].Z/P[17].Z;
        return P[I]-P[17]*T+FVector(0,0,Count*T);
    }
    void Support(FVector Drive,float Turn,float Brake,float Dt,bool Init)
    {
        if(Init)
        {
            Fore.Reset(0); Side.Reset(0); Sink.Reset(0); Pivot.Reset(0);
        }
        Fore.Step(FMath::Clamp(float(Drive.X/1310.),-1.f,1.f),30.f,Dt);
        Side.Step(FMath::Clamp(float(Drive.Y/1310.),-1.f,1.f),27.f,Dt);
        Sink.Step(Brake,24.f,Dt);
        Pivot.Step(FMath::Clamp(Turn/385.f,-1.f,1.f),21.f,Dt);
    }
    template<class SpineInput>
    void Solve(SpineInput Drive,FQuat Waist,FQuat Chest,float Stress,float Dt,bool Init,const FTrunkPose& Posture=FTrunkPose{},const FVector* Recorded=nullptr,
               const FRotator& Upper=FRotator{})
    {
        RibFit=CollarFit=SleeveFit[0]=SleeveFit[1]=FVector::ZeroVector;
        // A carried trunk bends at the waist in step with the pelvis. The
        // usual lag would bring the ribs back after the hips had gone.
        const float Settle=FMath::Lerp(27.f,54.f,Stress);
        const float Hz=Settle*FMath::Lerp(1.f,2.6f,Posture.Carriage);
        Hip.Step((Waist*Posture.Pelvis.Quaternion()).GetNormalized(),Settle*1.23f,Dt,Init);
        for(int I=0;I<2;I++)
            Collar[I].Step(Posture.Clavicle[I].Quaternion(),Settle*(I?.92f:1.02f),Dt,Init);
        auto Lower=Posture.Lower;
        auto UpperRibs=Posture.Ribs;
        Lower.Pitch+=FMath::Lerp(Posture.BeltPitch,Posture.SternumPitch,Drive.flex(0,5))-Posture.LumbarPitch;
        UpperRibs.Pitch+=FMath::Lerp(Posture.LumbarPitch,Posture.SternumPitch,Drive.flex(5,10))-Posture.RibPitch;
        const FQuat LumbarTarget=Drive.target(0,5,Hip.Basis,Chest)*
            FRotator(-3.3*Fore.Value-2.1*Sink.Value,-4.5*Pivot.Value,3.4*Side.Value).Quaternion();
        Lumbar.Step(LumbarTarget*Lower.Quaternion(),Hz,Dt,Init);
        const FQuat RibTarget=Drive.target(5,10,Lumbar.Basis,Chest)*
            FRotator(-2.8*Fore.Value,2.4*Pivot.Value,2.1*Side.Value).Quaternion();
        Rib.Step(RibTarget*UpperRibs.Quaternion(),Hz*.9f,Dt,Init);
        // Independent upper thoracic steering. Lower links have already
        // taken their share of the chest tangent.
        Chest*=Upper.Quaternion();
        FRotator Torque[18]{};
        Muscle.Advance(Posture.Effort,Posture.WallDrive,Posture.Brace,Dt,Init,Torque);
        if(Posture.Carriage>0.f)
        {
            // A carried upper body. Flank and abdominal effort still bend
            // the waist. From the lower ribs up the column returns that
            // pitch and tilt, leaving the sternum on its own target.
            const FRotator Net=Torque[17];
            for(int K=6;K<=17;K++)
            {
                const double Return=Posture.Carriage*FMath::SmoothStep(5.,15.,double(K));
                Torque[K].Pitch-=Return*Net.Pitch;
                Torque[K].Roll-=Return*Net.Roll;
            }
        }
        // Follow-through. The column above the pelvis is carried, not bolted
        // on. A shove at the pelvis reaches the lower back first and the
        // ribs after it. Each arrives late, passes its line and settles. A
        // push she is already leaning into leaves the column alone, so only
        // its change is answered. Held muscle makes the column quicker and
        // stiffer, a tired one slower and wider. A recorded pose keeps its own.
        {
            const float Hold=FMath::Clamp(Posture.Brace,0.f,1.f);
            const float Give=Posture.Follow*(1.f-CapturedLift)*FMath::Lerp(1.25f,.7f,Hold)*(1.f+.5f*Posture.Slack);
            const float LowRate=FMath::Lerp(15.f,24.f,Hold), HighRate=FMath::Lerp(10.5f,17.f,Hold);
            const float Damp=FMath::Lerp(.42f,.6f,Hold);
            // Degrees of lag at the lower back per cm/s2 of shove forward, to the side and upward.
            const float Lag[3]={.00155f,.0017f,.0007f};
            for(int Axis=0;Axis<3;Axis++)
            {
                if(Init || Dt<=0)
                {
                    WhipLow[Axis].Reset(); WhipHigh[Axis].Reset(); Sustained[Axis].Reset(0);
                    Unfelt[Axis]=0;
                    continue;
                }
                Unfelt[Axis]=FMath::Clamp(Unfelt[Axis]+float(Posture.Shove[Axis]),-600.f,600.f);
                const float Felt=FMath::Clamp(Unfelt[Axis],-150.f,150.f);
                Unfelt[Axis]-=Felt;
                const float Push=Felt/Dt;
                const float Fresh=Push-Sustained[Axis].Step(Push,6.f,Dt);
                WhipLow[Axis].Step(Lag[Axis]*Fresh,LowRate,Damp,Dt);
                WhipHigh[Axis].Step(1.4f*WhipLow[Axis].Value,HighRate,.9f*Damp,Dt);
            }
            for(int K=1;K<=17;K++)
            {
                const double LowShare=FMath::SmoothStep(0.,9.,double(K)), HighShare=FMath::SmoothStep(6.,17.,double(K));
                const double Back=LowShare*WhipLow[0].Value+HighShare*WhipHigh[0].Value;
                const double Aside=LowShare*WhipLow[1].Value+HighShare*WhipHigh[1].Value;
                const double Fold=LowShare*WhipLow[2].Value+HighShare*WhipHigh[2].Value;
                // Shoved forward the ribs trail back, shoved right they trail
                // left, and an upward shove folds the column forward.
                Torque[K].Pitch+=Give*FMath::Clamp(Back-Fold,-16.,16.);
                Torque[K].Roll-=Give*FMath::Clamp(Aside,-16.,16.);
            }
        }
        Drive.place(Hip.Basis,Lumbar.Basis,Rib.Basis,Chest);
        for(int K=0;K<=17;K++)
        {
            const double H=RestAt(K).Z/Count;
            FQuat Goal=Drive.joint(K);
            // Preserve roll around the centreline while matching the
            // measured tangent of the seated performance. Both the mesh
            // and diagnostics consume the resulting articulated links.
            if(Recorded && CapturedLift>0 && K>0 && K<17)
            {
                const FVector From=Goal.RotateVector(RestAt(K+1)-RestAt(K-1)).GetSafeNormal();
                const FVector To=(Recorded[K+1]-Recorded[K-1]).GetSafeNormal();
                if(!To.IsNearlyZero())
                    Goal=FQuat::Slerp(Goal,FQuat::FindBetweenNormals(From,To)*Goal,CapturedLift);
            }
            Goal*=Torque[K].Quaternion();
            // The top link shares the release time of the upper ribs.
            // A direct sternum snap would leave the thorax folded behind it.
            Link[K].Step(Goal,Hz*(1.85+.64*H),Dt,Init || K==0 || (K==17 && CapturedLift>=1.f));
        }
        Muscle.Measure(Link,Dt);
        Sternum=Link[17].Basis;
        const FQuat Inv=Sternum.Inverse();
        FVector Centre{};
        int K=0;
        for(int I=0;I<=Count;++I)
        {
            auto AxisAt=[&](double Height,FVector& Axis)
            {
                while(K<16 && RestAt(K+1).Z<Height)++K;
                const auto Lo=RestAt(K), Hi=RestAt(K+1);
                const double R=FMath::Clamp((Height-Lo.Z)/(Hi.Z-Lo.Z),0.,1.);
                Axis=FMath::Lerp(Lo,Hi,R);
                return FQuat::Slerp(Link[K].Basis,Link[K+1].Basis,R);
            };
            FVector Here,Next;
            const FQuat Frame=AxisAt(I,Here);
            RestAxis[I]=Here;
            Rotation[I]=(Inv*Frame).GetNormalized();
            const FVector Origin(0,0,Base);
            Bias[I]=Origin+Inv.RotateVector(Centre)-Rotation[I].RotateVector(Here+Origin);
            if(I<Count)
            {
                const FQuat Future=AxisAt(I+1,Next);
                Centre+=FQuat::Slerp(Frame,Future,.5).RotateVector(Next-Here);
            }
        }
        Arc=Centre-Sternum.RotateVector(FVector(0,0,Count));
        const FVector Anchor=Inv.RotateVector(Arc);
        for(FVector& Offset:Bias)Offset-=Anchor;
    }
    void Skin(double Height,FVector& Point,FQuat& Q) const
    {
        // Blend clavicle travel into each side of the yoke. The collar
        // stand and centre placket stay with the sternum.
        const int SideId=Point.Y>0?1:0;
        const double ShoulderWeight=FMath::SmoothStep(120.,135.,Height)*
            FMath::SmoothStep(6.8,15.5,FMath::Abs(Point.Y))*
            (1.-FMath::SmoothStep(136.,141.5,Height));
        const double H=FMath::Clamp(Height-Base,0.,double(Count));
        const int I=FMath::Min(Count-1,FMath::FloorToInt(H));
        if(H>0 && H<26 && CapturedLift<1)
        {
            const FVector Axis=FMath::Lerp(RestAxis[I],RestAxis[I+1],H-I);
            const FVector Radial(Point.X-Axis.X,Point.Y-Axis.Y,0.);
            const double Mask=FMath::SmoothStep(0.,8.,H)*(1.-FMath::SmoothStep(14.,26.,H))*
                FMath::SmoothStep(1.,6.,Radial.SizeSquared())*FMath::SmoothStep(-9.,3.,Radial.X);
            const double BiasSide=FMath::SmoothStep(-4.,4.,Radial.Y);
            // Change the waist laterally where each wrap meets the
            // garment. The lower region carries into the belt line.
            auto Wrap=[&](int Region)
            {
                return FMath::Lerp(Muscle.Tension[Region][0],Muscle.Tension[Region][1],BiasSide);
            };
            const double Belt=FMath::Lerp(Wrap(0),Wrap(1),FMath::SmoothStep(0.,6.,H));
            const double Hoop=FMath::Lerp(Belt,Wrap(2),FMath::SmoothStep(6.,14.,H));
            const double Lateral=FMath::SmoothStep(1.5,7.5,FMath::Abs(Radial.Y));
            const double Gather=Hoop*.023*Lateral*FMath::SmoothStep(0.,2.,H)*(1.-FMath::SmoothStep(14.,21.,H));
            const double Dilation=.49*Mask*FMath::Lerp(Muscle.Fullness[0],Muscle.Fullness[1],BiasSide);
            Point+=Radial*((Dilation-Gather)*(1.-CapturedLift));
        }
        Q=FQuat::FastLerp(Rotation[I],Rotation[I+1],H-I).GetNormalized();
        Point=Q.RotateVector(Point)+FMath::Lerp(Bias[I],Bias[I+1],H-I);
        if(ShoulderWeight>0)
        {
            const FVector Root=RootFor(SideId);
            const FQuat Turn=FQuat::FastLerp(FQuat::Identity,Collar[SideId].Basis,ShoulderWeight).GetNormalized();
            Point=Root+Turn.RotateVector(Point-Root);
            Q=Turn*Q;
        }
        const double Lift=FMath::SmoothStep(99.,117.6,Height);
        const double High=FMath::SmoothStep(117.6,134.38,Height);
        Point+=FMath::Lerp(RibFit,CollarFit,High)*Lift+SleeveFit[SideId]*ShoulderWeight;
    }
};
}
