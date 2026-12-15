#pragma once
#include "OrraHandData.h"
#include "OrraResponse.h"
#include "OrraWindowData.h"
#include "OrraNightIdle.h"
#include "OrraGloveMotion.h"
#include "OrraGloveData.h"

// Bind the fitted openings, finger pads and nails to one curvilinear
// coordinate. A nail beyond the last joint follows one rigid transform.
struct FOrraDigits
{
    static constexpr int Rows=92;
    struct FBone {FQuat Q; FVector Offset;};
    FBone Palette[5][Rows+1];
    FBone Skin[5][4];
    float Amount[5][3]{}, Cup=0, Grip=0, Oppose=0;
    Orra::FResponse Flex[5][3], Spread[5], PalmRelief;
    Orra::FResponse Closing, Clearance, Wrapping, Cupping, Gathering, Opposition, Curls[4];
    bool Ready=false;
    static float Row(int Hand,int Digit,const FVector& P)
    {
        const auto& Path=OrraHand::Positions[Hand][Digit];
        constexpr int Thumb[]={0,53,92},Finger[]={0,36,64,92};
        const auto* Mark=Digit?Finger:Thumb;
        float Best=1.e9f;
        float R=0;
        for(int K=0;K<(Digit?3:2);K++)
        {
            const FVector Axis=Path[K+1]-Path[K];
            const double U=FMath::Clamp(((P-Path[K])|Axis)/Axis.SizeSquared(),0.,1.);
            const float Dist=FVector::DistSquared(P,Path[K]+Axis*U);
            if(Dist<Best)
            {
                Best=Dist;
                R=Mark[K]+float(U)*(Mark[K+1]-Mark[K]);
            }
        }
        return FMath::Clamp(FMath::RoundToFloat(R),0.f,92.f);
    }

    // Map the listening performance onto the same controls as the glove study.
    // The caller owns wrist orientation. Extension also changes passive curl.
    static void Gesture(OrraGloveMotion::FSample& U,double Frame,float Weight)
    {
        const auto V=OrraGloveMotion::AtFrame(Frame);
        auto Blend=[&](float& A,float B){A=FMath::Lerp(A,B,Weight);};
        Blend(U.Fist,V.Fist); Blend(U.ThumbClearance,V.ThumbClearance); Blend(U.ThumbWrap,V.ThumbWrap);
        Blend(U.WristExtension,V.WristExtension); Blend(U.WristDeviation,V.WristDeviation);
        Blend(U.PassiveFollow,V.PassiveFollow); Blend(U.Cup,V.Cup); Blend(U.Fan,V.Fan);
        Blend(U.Oppose,V.Oppose); Blend(U.Grip,V.Grip); Blend(U.Uncurl,V.Uncurl);
        for(int D=0;D<5;++D)
        {
            Blend(U.Spread[D],V.Spread[D]); Blend(U.Base[D],V.Base[D]);
            Blend(U.Middle[D],V.Middle[D]); Blend(U.Tip[D],V.Tip[D]);
            if(D==4)break;
            Blend(U.Curl[D],V.Curl[D]); Blend(U.FDS[D],V.FDS[D]); Blend(U.FDP[D],V.FDP[D]);
            Blend(U.Intrinsic[D],V.Intrinsic[D]); Blend(U.Extensor[D],V.Extensor[D]);
        }
    }
    static OrraGloveMotion::FSample Rest(const OrraWindow::FSide& S,const OrraNightIdle::FSide& Source,float Listen,float RestWeight,float Squeeze,float Wrist)
    {
        const float W=FMath::Clamp(Listen,0.f,1.f);
        OrraGloveMotion::FSample U{};
        U.Fist=W*S.Fist;
        U.ThumbClearance=W*S.ThumbClearance;
        U.ThumbWrap=W*S.ThumbWrap;
        U.WristExtension=FMath::Lerp(FMath::Clamp(Wrist,-1.f,1.f),S.WristExtension,W);
        U.WristDeviation=W*S.WristDeviation;
        U.PassiveFollow=FMath::Lerp(.55f,S.PassiveFollow,W);
        U.Cup=W*S.Cup; U.Fan=W*S.Fan; U.Oppose=W*S.Oppose;
        U.Grip=FMath::Clamp(W*S.Grip+(1.f-RestWeight)*Squeeze,0.f,1.f);
        U.Uncurl=W*S.Uncurl;
        U.Reach=W*S.Reach; U.Swing=W*S.Swing; U.ElbowGive=W*S.ElbowGive;
        U.ArmCurl=W*S.Curl; U.Twist=W*S.Twist; U.HandSettle=W*S.HandSettle;
        auto Finger=[&](int K,float Curl,float FDS,float FDP,float Intrinsic,float Extensor)
        {
            U.Curl[K]=W*Curl; U.FDS[K]=W*FDS; U.FDP[K]=W*FDP;
            U.Intrinsic[K]=W*Intrinsic; U.Extensor[K]=W*Extensor;
        };
        Finger(0,S.IndexCurl,S.IndexFDS,S.IndexFDP,S.IndexIntrinsic,S.IndexExtensor);
        Finger(1,S.MiddleCurl,S.MiddleFDS,S.MiddleFDP,S.MiddleIntrinsic,S.MiddleExtensor);
        Finger(2,S.RingCurl,S.RingFDS,S.RingFDP,S.RingIntrinsic,S.RingExtensor);
        Finger(3,S.LittleCurl,S.LittleFDS,S.LittleFDP,S.LittleIntrinsic,S.LittleExtensor);
        // Blender also keys the individual joints. These are direct inputs
        // to the tendon solve, independent of the common fist and fan.
        for(int D=0;D<5;++D)
        {
            U.Base[D]=RestWeight*Source.Raw[D][0];
            U.Middle[D]=RestWeight*Source.Raw[D][1];
            U.Tip[D]=RestWeight*Source.Raw[D][2];
            U.Spread[D]=RestWeight*Source.Raw[D][3];
        }
        return U;
    }

    void Pose(int Hand,const OrraGloveMotion::FSample& U,float Brace,const FVector* Trim,
              float Dt,bool Cut,bool Authored)
    {
        // Stage clearance, curls and wrap from one filtered fist command.
        // Separate low-pass filters on the resulting joint angles would let
        // the thumb close through the index before the fingers had cleared.
        auto Follow=[&](Orra::FResponse& R,float Target,float Frequency)
        {
            if(!Ready || Cut || Authored){R.Reset(Target);return Target;}
            return R.Step(Target,Frequency,Dt);
        };
        auto Signed=[](float V){return FMath::Clamp(V,-1.f,1.f);};
        auto Unit=[](float V){return FMath::Clamp(V,0.f,1.f);};
        const float Support=Unit(Brace);
        Cup=Signed(Follow(Cupping,U.Cup,21.f));
        Grip=Unit(Follow(Gathering,U.Grip,27.f));
        Oppose=Signed(Follow(Opposition,U.Oppose,23.f));
        const float Fist=Unit(Follow(Closing,U.Fist,25.f));
        float Clear=Unit(Follow(Clearance,U.ThumbClearance,29.f)+FMath::SmoothStep(0.f,.49f,Fist));
        const float Wrap=Unit(Follow(Wrapping,U.ThumbWrap,23.f)+FMath::SmoothStep(.76f,1.f,Fist));
        float Fold[4];
        for(int I=0;I<4;++I)
        {
            const float Curl=Follow(Curls[I],U.Curl[I],27.f-I);
            const auto& Interval=OrraGlove::Intervals[I];
            Fold[I]=Unit(Curl+FMath::SmoothStep(Interval[0],Interval[1],Fist));
            if(Hand && !I)Clear=FMath::Max(Clear,FMath::SmoothStep(.5f,.87f,Curl));
        }

        // Blender XYZ in the reflected bind axes of each ray. The shared
        // pivot is transformed only by the parent, preserving link lengths.
        auto Link=[&](int D,int J,double X,double Y,double Z)
        {
            const auto& Bone=OrraGlove::Bones[Hand][D][J];
            const FBone Parent=J?Skin[D][J-1]:FBone{FQuat::Identity,FVector::ZeroVector};
            const FQuat Q=(Parent.Q*FQuat(Bone.Z,FMath::DegreesToRadians(Z))*
                FQuat(Bone.Y,FMath::DegreesToRadians(Y))*FQuat(Bone.X,FMath::DegreesToRadians(X))).GetNormalized();
            Skin[D][J]={Q,Parent.Q.RotateVector(Bone.Head)+Parent.Offset-Q.RotateVector(Bone.Head)};
        };
        auto Adjust=[&](int D,int J){return Trim?float(Trim[D][J]):0.f;};
        // The thumb has a three-axis saddle, a proximal joint and an IP
        // hinge. Its normalized skin drivers include the combined motion.
        float Thumb[7];
        for(int A=0;A<7;++A)
            Thumb[A]=Clear*FMath::Lerp(OrraGlove::Clear[Hand][A],OrraGlove::Wrap[Hand][A],Wrap);
        for(int A=0;A<3;++A)Thumb[A]+=Oppose*OrraGlove::Oppose[Hand][A];
        const float ThumbFan=Signed(Follow(Spread[0],U.Spread[0],24.f));
        const float Base=U.Base[0]+(Adjust(0,0)-4*Support)/36.f;
        const float Tip=U.Tip[0]+(Adjust(0,1)-4*Support)/79.f;
        Amount[0][0]=Signed(Signed(Follow(Flex[0][0],Base,26.f))-Thumb[3]/36.f);
        Amount[0][1]=Amount[0][2]=Signed(Signed(Follow(Flex[0][1],Tip,24.f))-Thumb[6]/79.f);
        Link(0,0,Thumb[0],Thumb[1],Thumb[2]);
        Link(0,1,-36.*Amount[0][0],Thumb[4],Thumb[5]+ThumbFan*OrraGlove::Spread[Hand][0]);
        Link(0,2,-79.*Amount[0][1],0.,0.);
        Skin[0][3]=Skin[0][2];

        // Art/humanoid_hand.py and Anatomy/NellHand.json. Each row is one
        // joint's FDS, FDP, intrinsic, extensor and passive wrist response.
        constexpr float Gain[][5]={{.16f,.22f,.58f,-.57f,.22f},{.57f,.37f,-.29f,-.51f,.26f},
                                   {.09f,.86f,-.23f,-.32f,.20f}};
        constexpr float Gather[]={.76f,.86f,.91f,.94f}, Fan[]={.71f,.09f,.33f,.75f};
        for(int I=0;I<4;++I)
        {
            const int D=I+1;
            const auto& Fit=OrraGlove::Curl[Hand][I];
            const float FanInput=U.Spread[D]+Fan[I]*(U.Fan+.34f*Support);
            const float Splay=Signed(Follow(Spread[D],FanInput,21.f-I))*OrraGlove::Spread[Hand][D];
            Link(D,0,OrraGlove::Cup[D]*Signed(Cup+.5f*Grip),0.,0.);
            const float Direct[]={U.Base[D],U.Middle[D],U.Tip[D]};
            for(int J=0;J<3;++J)
            {
                const float* A=Gain[J];
                const float Positive=OrraGlove::Positive[Hand][J], Negative=OrraGlove::Negative[Hand][J];
                const float Delta=Adjust(D,J);
                const float Pull=Direct[J]+A[0]*U.FDS[I]+A[1]*U.FDP[I]+A[2]*U.Intrinsic[I]
                    +A[3]*(U.Extensor[I]+U.Uncurl)+A[4]*U.WristExtension*U.PassiveFollow
                    +Gather[I]*(A[0]*.75f+A[1]*.86f+A[2]*.34f)*Grip-.49f*Support
                    +Delta/(Delta>0?Positive:Negative);
                const float Effort=Signed(Follow(Flex[D][J],Pull,28.f-I*.75f-J*2.f));
                const float Bend=Signed(Effort+Fold[I]+OrraGlove::Lead[J]*Fold[I]*(1-Fold[I]));
                Amount[D][J]=Bend;
                const float Angle=-Bend*(Bend>0?FMath::Lerp(Positive,Fit[J],Bend*Bend):Negative);
                Link(D,J+1,Angle,J?0:Fold[I]*Fit[3],J?0:Splay+Fold[I]*Fit[4]);
            }
        }
        // Compatibility path for the coarse row bindings and contact probes.
        for(int I=0;I<5;++I)
        {
            for(int K=0;K<=Rows;++K)
            {
                const int J=K<16?0:(I && K>=51?2:1);
                const float Centre=J==0?2.f:I?(J==1?36.f:64.f):53.f;
                const float Width=J==2?6.f:9.f;
                float UBlend=FMath::SmoothStep(Centre-Width,Centre+Width,float(K));
                if(!J)UBlend*=FMath::SmoothStep(0.f,8.f,float(K));
                const FBone& Prev=Skin[I][J];
                const FBone& Next=Skin[I][J+1];
                if(UBlend>=1){Palette[I][K]=Next;continue;}
                if(UBlend<=0){Palette[I][K]=Prev;continue;}
                const FVector& Pivot=OrraGlove::Bones[Hand][I][J+1].Head;
                const auto Q=FQuat::Slerp(Prev.Q,Next.Q,UBlend);
                Palette[I][K]={Q,Prev.Q.RotateVector(Pivot)+Prev.Offset-Q.RotateVector(Pivot)};
            }
        }
        Ready=true;
    }
};
