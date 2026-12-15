#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "OrraAttention.h"
#include "OrraExpressionData.h"

// One sample per head, shared by skin, vermilion, lashes and tongue.
// The new actions have no globe, blink, phoneme timing or skeletal keys.
struct FOrraExpression
{
    float Values[OrraExpressionData::Count]{};
    float Idle=0,Work=0,Recover=0,Watch=0,Catch=0,AlertAge=0,ImpactAge=1;
    FRandomStream Saliva{22117};
    float UntilSwallow=10.6f,SwallowAge=1.f,SealLips=0,Throat=0,TongueLift=0;
    float LidDrift=0,LidLead=.0029f;
    bool Alerted=false,Landed=false;

    void Step(float Dt,float Phase,float Demand,float Winded,float Vigilance,bool Contact,
              const FOrraAttention& Mind,bool Cut)
    {
        using namespace OrraExpressionData;
        if(Cut)*this=FOrraExpression{};
        const float Load=FMath::SmoothStep(.12f,.91f,Demand);
        const float Pant=FMath::SmoothStep(.1f,.83f,Winded);
        const bool Orient=Vigilance>.08f;
        if(Orient && !Alerted && Watch<.04f)AlertAge=0;
        if(Contact && !Landed)ImpactAge=0;
        Alerted=Orient; Landed=Contact;
        const auto Ease=[&](float At,float Target,float Rate)
        {
            return Cut?Target:FMath::Lerp(At,Target,1.f-FMath::Exp(-Rate*Dt));
        };
        Work=Ease(Work,Load,Load>Work?13.f:6.f);
        Recover=Ease(Recover,Pant,7.f);
        Watch=Ease(Watch,FMath::Clamp(Vigilance,0.f,1.f),Vigilance>Watch?21.f:7.f);
        Catch=FMath::SmoothStep(0.f,.082f,ImpactAge)*(1.f-FMath::SmoothStep(.22f,.62f,ImpactAge));
        // A slow, continuous change of lead keeps the two sweeps distinct.
        // The peak offset stays inside the common fully closed interval.
        LidDrift=FMath::Fmod(LidDrift+Dt*.67f,2.f*PI);
        LidLead=.001f+.0042f*FMath::Sin(LidDrift+.48f);
        // Wait for an easy expiration. Keep this subordinate to urgent
        // ventilation and to any directed facial performance.
        UntilSwallow-=Dt;
        if(UntilSwallow<=0 && Demand<.32f && Winded<.47f && Watch<.25f && !Contact &&
           Mind.FaceTrack<.001f && Phase>.46f && Phase<.60f)
        {
            UntilSwallow=Saliva.FRandRange(24.f,57.f);
            SwallowAge=0;
        }
        const auto Pulse=[&](float A,float B,float C,float D)
        {
            return FMath::SmoothStep(A,B,SwallowAge)*(1-FMath::SmoothStep(C,D,SwallowAge))*(1-Work)*(1-Catch);
        };
        SealLips=Pulse(0,.14f,.46f,.75f);
        TongueLift=.34f*Pulse(.06f,.22f,.29f,.49f);
        Throat=.59f*Pulse(.14f,.34f,.39f,.70f);
        SwallowAge=FMath::Min(1.f,SwallowAge+Dt);
        // Quiet phrases are interruptible. Their weight never enters Fixate,
        // the blink generator, an arm gesture or the respiratory phase.
        Idle=Mind.BlendTrack*Mind.Calm*(1-Work)*(1-Recover)*(1-Watch)*(1-Catch);
        const auto Sample=[&](const auto& Clip,double Frame,int Channel)
        {
            const FOrraNightCurve Curve(Frame,UE_ARRAY_COUNT(Clip));
            return Curve.Read([&](int I){return Clip[I][Channel];});
        };
        for(int K=0;K<Count;++K)
        {
            const float Fresh=OrraExpressionData::Alert[0][K];
            const float A=Sample(OrraExpressionData::Alert,AlertAge*Fps,K);
            const float B=Sample(Recovery,Phase*(UE_ARRAY_COUNT(Recovery)-1),K);
            const float C=Sample(Exertion,Phase*(UE_ARRAY_COUNT(Exertion)-1),K);
            const float D=Sample(Landing,ImpactAge*Fps,K);
            // Ventilation must still open the lips during sustained attention.
            float V=FMath::Lerp(Fresh,B,Recover);
            V=FMath::Lerp(V,C,Work);
            V=FMath::Lerp(V,A,Watch*(K<=Nasal?1.f-.89f*FMath::Max(Work,Recover):1.f));
            Values[K]=FMath::Lerp(V,D,Catch);
        }
        AlertAge=FMath::Min(2.f,AlertAge+Dt);
        ImpactAge=FMath::Min(1.f,ImpactAge+Dt);
    }
    float Strength()const{return 1-(1-Work)*(1-Recover)*(1-Watch)*(1-Catch);}
    float Mouth(float Part)const
    {
        return (1-.89f*SealLips)*FMath::Clamp(Part*(1-Strength())+Values[OrraExpressionData::Jaw]-
            OrraExpressionData::Alert[0][OrraExpressionData::Jaw]*(1-Strength()),0.f,1.f);
    }
};

// Adjacent skin and lashes share spatial falloffs across material seams.
// Nell's corneal domes and sclera move together about the globe centres.
struct FOrraFace
{
    // Map Nell's fitted height back into the head sculpt's local frame.
    // Mirrors HEAD_DROP_MM in Art/nell.py. The face uses mm, the rig cm.
    static constexpr double HeadDrop=3.2;
    static constexpr uint8 EyeMotion=47;
    struct FControl
    {
        int32 Vertex;
        FVector3f Rest;
        float Lid, Retreat, Look;
        float Arch, Knit, Cheek;
        float Corner, Lower, Seal, Nostril;
        FVector3f Normal,Tangent;
        float Upper,LowerRim,Press,Wrinkle,Pad;
        float Side,Scale;
        bool Globe;
    };
    TArray<FControl> Controls;
    struct FPatch { int32 A,B,C; FVector3f Rest; };
    TArray<FPatch> Patches;
    TArray<FVector3f> NormalChange;
    FQuat Tilt=FQuat::Identity;
    int32 Section=INDEX_NONE;
    bool Master=false, NightBind=false;

    // Field order is defined by Art/nell_tissue.py. These are Blender
    // displacements, independently addressable for each side of the face.
    enum { LeftUpper=15, RightUpper=19, FieldCount=33 };
    struct FOffset { int32 Index; FVector3f Delta; };
    TArray<FOffset> Tissue[FieldCount];
    void LoadTissue(const TArray<FProcMeshVertex>& Rest)
    {
        for(auto& Field:Tissue)Field.Reset();
        // The lash and brow vertices occupy only part of the loose-hair
        // section. The file identifies the whole section by vertex count.
        if(Master || Rest.Num()<10000 || Controls.IsEmpty() || Controls[0].Globe)return;
        TArray<uint8> Raw;
        const FString File=FPaths::ProjectContentDir()/TEXT("Orra/nell_tissue.orra");
        if(!FFileHelper::LoadFileToArray(Raw,*File) || Raw.Num()<12 ||
           FMemory::Memcmp(Raw.GetData(),"NTF5",4))return;
        FMemoryReader Read(Raw); Read.Seek(4);
        while(Read.Tell()+8<=Read.TotalSize())
        {
            uint32 Count=0,Layers=0; Read<<Count<<Layers;
            if(Layers!=FieldCount || Count>2000000)return;
            TArray<FOffset> Checked[FieldCount];
            const bool Match=Count==uint32(Rest.Num());
            for(uint32 Layer=0;Layer<Layers;Layer++)
            {
                uint32 N=0; Read<<N;
                if(Read.IsError() || N>Count || Read.Tell()+N*28>Read.TotalSize())return;
                if(!Match){Read.Seek(Read.Tell()+N*28);continue;}
                Checked[Layer].Reserve(N);
                for(uint32 K=0;K<N;K++)
                {
                    int32 Index;float Data[6];
                    Read<<Index;Read.Serialize(Data,sizeof(Data));
                    if(!Rest.IsValidIndex(Index))return;
                    const FVector Stored(Data[0]*.1,-Data[1]*.1,Data[2]*.1-HeadDrop);
                    const FVector3f D(Data[3]*.1f,-Data[4]*.1f,Data[5]*.1f);
                    // Only untagged face geometry can be driven here. Strands
                    // with a motion channel remain under the hair simulation.
                    // The longest lashes travel farther than the lid rim.
                    const float LimitCm=Layer>=LeftUpper?2.f:1.f;
                    if(Rest[Index].UV1.X!=0 || !Stored.Equals(Rest[Index].Position,.001) ||
                       D.ContainsNaN() || D.SizeSquared()>LimitCm*LimitCm)
                    {
                        UE_LOG(LogTemp,Warning,TEXT("Nell tissue topology changed at %d. Rebuild the Blender rig."),Index);
                        return;
                    }
                    Checked[Layer].Add({Index,D});
                }
            }
            if(Match)
            {
                for(int Layer=0;Layer<FieldCount;Layer++)Tissue[Layer]=MoveTemp(Checked[Layer]);
                UE_LOG(LogTemp,Display,TEXT("ORRA TISSUE verified %d layers on %u vertices"),int(FieldCount),Count);
                return;
            }
        }
    }

    bool IsEmpty() const { return Controls.IsEmpty(); }

    void Bind(const FString& Name, int Slot, const TArray<FProcMeshVertex>& Rest, const TArray<uint32>& Faces)
    {
        Controls.Reset(); Patches.Reset(); NormalChange.Reset();
        Section=Slot;
        Master=Name==TEXT("vesper");
        if(!Master && Name!=TEXT("nell")) return;

        // Undo the natural cant of Vesper's head about the base of his
        // neck. Both Blender sculpts use millimetres and positive Y left.
        Tilt=Master ? FQuat(FVector::UpVector,.034)*FQuat(FVector::RightVector,.124)*
            FQuat(FVector::ForwardVector,-.118) : FQuat::Identity;
        const FVector Pivot(0,0,1480);
        auto Bell=[](float U)
        {
            const float A=FMath::Max(0.f,1.f-U*U);
            return A*A;
        };
        for(int32 Index=0;Index<Rest.Num();++Index)
        {
            const bool Eye=!Master && Rest[Index].UV1.X==EyeMotion;
            if(!Master && !Eye && Rest[Index].UV1.X!=0)continue;
            const FVector& P=Rest[Index].Position;
            FVector Q(P.X*10,-P.Y*10,P.Z*10);
            if(Master) Q=Pivot+Tilt.UnrotateVector(Q-Pivot);
            else Q.Z+=10*HeadDrop;
            const float X=float(Q.X), Y=float(Q.Y), Z=float(Q.Z);
            const float W=FMath::Abs(Y), Side=Y<0?-1.f:1.f;
            if(X<30 || W>(Master?82.f:63.f) || Z<(Master?1460:1475) || Z>(Master?1680:1623)) continue;
            const float Front=Master?FMath::SmoothStep(42.f,76.f,X):FMath::SmoothStep(30.f,51.f,X);
            if(Front<=0) continue;
            FControl C{};
            C.Vertex=Index;
            C.Rest=FVector3f(P);
            C.Normal=FVector3f(Rest[Index].Normal);
            C.Tangent=FVector3f(Rest[Index].Tangent.TangentX);
            C.Side=Side*FMath::SmoothStep(0.f,6.f,W);

            if(Eye)
            {
                C.Globe=true;
                Controls.Add(C);
                continue;
            }
            // Match the canthi and the two different lid contours in
            // nell_face.portrait and vesper.eye. The meeting line sits near
            // the lower lid. Do not translate a rigid eyeball through skin.
            const float U=Master?(W-40.f)/23.f:(W-30.45f)/15.1f;
            if(FMath::Abs(U)<1.f)
            {
                const float Span=FMath::Pow(1.f-U*U,Master?.72f:.84f);
                const float Baseline=Master?1620+2*Side+2*U:1579.65f+.15f*Side+1.10f*U;
                const float Low=Baseline-(Master?4.3f:4.5f)*Span;
                const float High=Low+(Master?12.4f-1.7f*Side:10.45f+.13f*Side)*Span;
                const float Gap=High-Low;
                const float Meet=Low+Gap*(Master?.155f:.186f);
                const float Border=FMath::Max(0.f,FMath::Max(Low-Z,Z-High));
                const float Feather=FMath::SmoothStep(0.f,.29f,Span);
                const float LidMask=Front*Feather*Bell(Border/(Master?12.f:10.8f));
                // Keep the rim and lashes together during closure.
                C.Lid=(Meet-(Master?Z:FMath::Clamp(Z,Low,High)))*LidMask;
                C.Upper=LidMask*Span*FMath::SmoothStep(Low+.2f*Gap,High,Z);
                C.LowerRim=LidMask*Span*(1-FMath::SmoothStep(Low,Low+.68f*Gap,Z));
                // Tuck the central convex patch just behind the lash rim.
                // Fade gaze to zero toward both wet edges and both ducts.
                const float Centre=(Z-Low)/FMath::Max(.01f,Gap);
                const float Wet=Bell((Centre-.5f)/.5f)*Front*Feather;
                C.Retreat=Master?Wet*Span*3.4f:-1.25f*Span*LidMask;
                C.Look=float(Master)*Front*Feather*Bell(U*.94f)*FMath::SmoothStep(.01f,.26f,Centre)
                    *(1.f-FMath::SmoothStep(.75f,.99f,Centre));
            }

            // Keep the brow and cheek drives outside the palpebral opening.
            // Otherwise a full blink during effort could fold the lid back
            // on itself at the inner corner.
            const float Roof=Master?1630.f:1587.f;
            const float BrowMask=Front*FMath::SmoothStep(Roof,Roof+6,Z);
            const float BrowZ=Master ? 1642+13*FMath::SmoothStep(11.f,59.f,W)+Side
                                      : 1592+4*FMath::SmoothStep(12.f,38.f,W)+.21f*Side;
            C.Arch=BrowMask*Bell((Z-BrowZ)/(Master?21.f:14.f))*Bell((W-(Master?44:32))/(Master?43.f:34.f));
            C.Knit=BrowMask*Bell((Z-BrowZ)/(Master?16.f:13.f))*Bell((W-18)/(Master?28.f:22.f));
            const float Sill=Master?1613.f:1574.f;
            C.Cheek=Front*(1-FMath::SmoothStep(Sill-5,Sill,Z))*Bell((W-(Master?52:41))/(Master?33.f:24.f))
                *Bell((Z-(Master?1591:1558))/(Master?24.f:18.f));

            // Open the lower lip and chin with exertion and broaden
            // the dark crease very slightly, keeping the corners attached.
            const float Lip=Master?1521+13*FMath::Square(Y/48.f)+3.1f*FMath::Sin(Y/23.f)-1.35f*FMath::Cos(Y/9.f)
                :1522.4f-1.43f*FMath::Square(Y/22.f)+.24f*FMath::Sin(Y*.21f)+.27f*FMath::Exp(-Y*Y/16);
            const float LipZ=Z-Lip;
            C.Corner=Front*Bell((W-(Master?43:21))/(Master?24.f:15.f))*Bell(LipZ/(Master?20.f:13.f));
            C.Lower=Master?Front*Bell(W/55.f)*(1-FMath::SmoothStep(-4.f,4.f,LipZ)):
                Front*Bell(W/49.f)*(1-FMath::SmoothStep(-3.5f,3.5f,LipZ))*FMath::SmoothStep(1460.f,1490.f,Z);
            C.Seal=Front*Bell(W/(Master?44.f:24.f))*Bell(LipZ/8.f);
            C.Nostril=Front*Bell((W-(Master?16:11))/(Master?11.f:8.f))*Bell((Z-(Master?1564:1544))/9.f);
            // Separate lip roll and cheek compression from gross jaw travel.
            C.Press=Front*Bell(W/23.f)*Bell(LipZ/9.f)*(1-2*FMath::SmoothStep(-1.3f,1.3f,LipZ));
            C.Pad=Front*Bell((W-28)/17)*Bell((Z-1535-.67f*(W-22))/19);
            C.Wrinkle=Front*Bell((Z-1599)/13)*Bell((W-5)/6)*FMath::Cos((W-5)*1.21f);
            if(FMath::Abs(C.Lid)+C.Look+C.Arch+C.Knit+C.Cheek+C.Corner+C.Lower+C.Seal+C.Nostril+
                FMath::Abs(C.Wrinkle)+C.Pad+C.Upper+C.LowerRim>.0001f)
                Controls.Add(C);
        }
        if(Master || Controls.IsEmpty() || Controls[0].Globe)return;
        // Transport smooth split normals by the change in triangle area.
        LoadTissue(Rest);
        TBitArray<> Moving(false,Rest.Num());
        for(const auto& C:Controls)Moving[C.Vertex]=true;
        for(const auto& Field:Tissue)for(const auto& V:Field)
        {
            if(Moving[V.Index])continue;
            FControl C{};C.Vertex=V.Index; C.Rest=FVector3f(Rest[V.Index].Position);
            C.Normal=FVector3f(Rest[V.Index].Normal);
            C.Tangent=FVector3f(Rest[V.Index].Tangent.TangentX);
            Moving[V.Index]=true;Controls.Add(C);
        }
        NormalChange.SetNumZeroed(Rest.Num());
        for(int i=0;i+2<Faces.Num();i+=3)
        {
            const int A=Faces[i],B=Faces[i+1],D=Faces[i+2];
            if(!(Moving[A] || Moving[B] || Moving[D]))continue;
            const FVector3f Cross((Rest[B].Position-Rest[A].Position)^(Rest[D].Position-Rest[A].Position));
            NormalChange[A]+=Cross; NormalChange[B]+=Cross; NormalChange[D]+=Cross;
            Patches.Add({A,B,D,Cross});
        }
        for(auto& C:Controls)
        {
            const FVector3f Area=NormalChange[C.Vertex];
            const float Size=Area.Size();
            C.Scale=Size>1.e-9f?FMath::Sign(C.Normal|Area)/Size:0;
        }
    }

    // NP01 is already membrane solved. Replace only free portions of the
    // finished skin. Both wet margins and their lashes use the same field.
    struct FOrbit { int32 Row; float Mask; FVector3f Offset; };
    TArray<FOrbit> Orbit;
    TArray<float> ApertureMask,OralMask;
    TArray<FOffset> ThroatSlide;
    template<class TSurface>
    void Listen(const TSurface& Night,TArray<FVector>& Points,const FOrraAttention& Act,float Amount,
                const FOrraExpression& Performance)
    {
        if(Night.Count==23647)return; // keep the actual pair of fixations
        const auto Decode=[&](int I,int K)
        {
            return I<Night.Moving?TSurface::Decode(Night.Samples.GetData()+3*(K*Night.Moving+I)):
                TSurface::Decode(Night.Fixed.GetData()+3*(I-Night.Moving));
        };
        if(ApertureMask.Num()!=Night.Index.Num())
        {
            Orbit.Reset();
            ThroatSlide.Reset();
            ApertureMask.Init(0.f,Night.Index.Num());
            OralMask.Init(0.f,Night.Index.Num());
            for(int I=0;I<Night.Index.Num();++I)
            {
                const FVector3f P=Night.Neutral[I];
                const float W=FMath::Abs(P.Y);
                const float H=P.Z+float(HeadDrop);
                OralMask[I]=FMath::SmoothStep(3.5f,6.f,P.X)*(1-FMath::SmoothStep(2.6f,4.1f,W))*
                    (1-FMath::SmoothStep(1.3f,2.9f,FMath::Abs(H-152.2f)));
                if(Night.Count==95735)
                {
                    // Throat shape from nell_admission_fit.py, in cm.
                    const float Front=FMath::SmoothStep(.8f,3.3f,P.X)*(1-FMath::SmoothStep(5.3f,7.1f,P.X));
                    const float Pull=Front*FMath::Exp(-FMath::Square((H-147.3f)/1.4f)-FMath::Square(W/1.7f));
                    if(Pull>.0001f)ThroatSlide.Add({Night.Index[I],FVector3f(.21f,0,.43f)*Pull});
                }
                const float Z=P.Z+float(HeadDrop)-157.965f-.11f*(W-3.045f)/1.51f;
                const float Mask=FMath::SmoothStep(3.f,4.9f,P.X)*
                    (1-FMath::SmoothStep(1.65f,2.16f,FMath::Abs(W-3.045f)))*
                    (1-FMath::SmoothStep(.78f,1.32f,FMath::Abs(Z)));
                if(Mask<=0)continue;
                ApertureMask[I]=Mask;
                Orbit.Add({I,Mask,Night.Rest[I]+FVector3f(Decode(I,0))-P});
            }
        }
        // As a lid closes, return its baseline to the fitted blink sculpt.
        // Otherwise the new rest correction would leave a slit at full seal.
        const float OpenL=1.f-Act.Blink(Performance.LidLead),OpenR=1.f-Act.Blink(-Performance.LidLead);
        for(const auto& V:Orbit)
            Points[Night.Index[V.Row]]+=FVector(V.Offset)*(V.Mask*(Night.Neutral[V.Row].Y<0?OpenL:OpenR));
        if(Amount>.00001f)
        {
            const FOrraNightCurve Curve(double(Act.Frame)-97.,192);
            for(int I=0;I<Night.Index.Num();++I)
            {
                const float Weight=Amount*(1-ApertureMask[I])*(1-Performance.SealLips*OralMask[I]);
                if(Weight<=0)continue;
                const FVector Sample=FVector(Night.Rest[I])+Curve.Read([&](int K){return Decode(I,K);});
                FVector& P=Points[Night.Index[I]];
                P=FMath::Lerp(P,Sample,double(Weight));
            }
        }
        if(Performance.Throat>0)for(const auto& V:ThroatSlide)Points[V.Index]+=FVector(V.Delta)*Performance.Throat;
    }

    void Pose(int Slot,TArray<FVector>& Points,TArray<FVector>& Normals,TArray<FProcMeshTangent>& Tangents,
        float Time, float Effort, float Pain, float Gaze,float Intake,const FOrraAttention& Act,
        const FOrraExpression& Performance)
    {
        if(Slot!=Section || Controls.IsEmpty()) return;
        Effort=FMath::Clamp(Effort,0.f,1.f);
        Pain=FMath::Clamp(Pain,0.f,1.f);
        Gaze=FMath::Clamp(Gaze,-1.f,1.f);
        // Keep the frame-addressable Blender comparison take separate from
        // the live lookout. Vesper also retains his authored performance.
        const bool Live=Act.Live && !Master;
        namespace FaceKey=OrraExpressionData;
        const auto& Key=Performance.Values;
        const float Shape=Live?Performance.Strength():0.f;
        const float Cycle=Live?0.f:FMath::Fmod(Time,Master?14.73f:12.81f);
        const float Breath=Master?.5f+.5f*FMath::Sin(Time*1.81f+.21f*FMath::Sin(Time*.78f)):Intake;
        auto Blink=[&](float Start,float Duration)
        {
            const float U=(Cycle-Start)/Duration;
            // Fast sweep, a brief closed hold, slower levator release.
            return FMath::SmoothStep(0.f,.31f,U)*(1-FMath::SmoothStep(.43f,1.f,U));
        };
        // Listening, holding a breath and looking down happen on
        // different clocks. Exertion and pain interrupt these small actions.
        auto Phrase=[&](float A,float B,float C,float D)
        {
            return FMath::SmoothStep(A,B,Cycle)*(1-FMath::SmoothStep(C,D,Cycle));
        };
        const auto& Take=Act.Track;
        const float Quiet=Master || Live?0.f:(1-Effort*.82f)*(1-Pain);
        const float Listen=Live?(1-Pain)*(.13f*Act.Listen+.18f*Act.Notice):Quiet*Phrase(.63f,1.20f,1.69f,2.52f);
        const float Worry=Live?.028f+.067f*Act.Inspect:Quiet*(Phrase(1.82f,2.54f,3.07f,4.33f)+.64f*Phrase(6.13f,6.68f,7.16f,8.f));
        const auto Channel=[&](int K,float Base)
        {
            return Base+(Key[K]-FaceKey::Alert[0][K])+(FaceKey::Alert[0][K]-Base)*Shape;
        };
        const float Brace=Live?Act.Mix(FMath::Lerp(Channel(FaceKey::Press,Act.Pressure),.29f,Performance.SealLips),Take.LipPressure):Quiet*Phrase(3.13f,3.72f,4.4f,5.05f);
        const float Contact=Live?Act.Mix(FMath::Lerp(FMath::Clamp(Channel(FaceKey::Seal,Act.LipContact),0.f,1.f),1.f,Performance.SealLips),Take.LipContact)*(1-Pain):Quiet*(Phrase(.35f,.72f,1.17f,1.54f)+Phrase(2.79f,3.23f,4.62f,5.15f));
        const float Part=Live?Act.Mix(Performance.Mouth(Act.Part),Take.JawOpen):Quiet*(Phrase(1.24f,1.99f,2.25f,3.31f)+.88f*Phrase(5.13f,5.78f,6.35f,7.52f));
        const float Dip=Quiet*Phrase(3.65f,3.83f,4.56f,4.88f);
        const float Glance=Phrase(6.04f,6.14f,6.63f,6.76f);
        const float Focus=Live?FMath::Clamp((Act.Aligned?0.f:-.79f*Gaze)-Act.EyeYaw/13.7f,-1.f,1.f):
            FMath::Clamp((Master?Gaze:-.79f*Gaze)+
            (Master?-.31f:.43f)*Glance+Quiet*(.33f*Phrase(.55f,.68f,1.55f,1.74f)
            -.28f*Phrase(1.81f,1.96f,2.69f,2.85f)+.22f*Phrase(3.66f,3.78f,4.23f,4.4f)),-1.f,1.f);
        static const auto RestEyes=OrraWindow::AtFrame(97.f);
        const float Elevation=Live?.1f*Act.EyePitch:.39f*Listen-.72f*Dip+.21f*Part-.13f*Worry;
        const float Squint=Live?.034f*Act.Inspect+.018f*Act.Listen:.21f*Brace+.1f*Worry;
        // The 30 Hz study takes its first sample after one simulation step.
        // Keep the clock continuous so the curves work at gameplay rates.
        const float FilmFrame=30.f*Cycle-1.f;
        const float Soft=Live?Act.Calm*(1.f-Act.Recuperating)*(1.f-Pain)*(1.f-Effort):0.f;
        struct FLids {float Upper,Lower,Support,Raise=0,Pitch=0,Follow=0;};
        auto Lids=[&](float Side)->FLids
        {
            const float Wince=Pain*(Side<0?.81f:.66f);
            const float Narrow=FMath::Min(.93f,Wince+Squint+Effort*(Master?.117f:.171f));
            if(Master)
            {
                const float Close=.979f*FMath::Max(Narrow,Blink(2.52f,.302f)+Blink(10.15f,.235f));
                return {Close,Close,0};
            }
            if(Live)
            {
                const auto& T=Side>0?Take.L:Take.R;
                const auto& Rest=Side>0?RestEyes.L:RestEyes.R;
                const float Tension=Channel(Side>0?FaceKey::NarrowL:FaceKey::NarrowR,0.f);
                const float Gather=FMath::Clamp(Wince+Squint+.13f*Tension,0.f,.93f);
                const float Lower=FMath::Clamp(Gather+.24f*Tension+.019f*Act.Inspect,0.f,.94f);
                // Signed lift is independent of closure. The closed shape
                // always wins, even at the height of the alert reaction.
                const auto& QuietEye=Side>0?Act.Track.L:Act.Track.R;
                const float Lift=Channel(Side>0?FaceKey::RaiseL:FaceKey::RaiseR,.10f*Act.Notice+.05f*Act.Locate)
                    +Performance.Idle*(QuietEye.LidAperture-Rest.LidAperture);
                const float Offset=Side*Performance.LidLead;
                // Use the actual converged direction of this globe. Keep the
                // eyelid contour at the measured angle in Listening frame 97.
                const int I=Side>0?0:1;
                const float Pitch=(Act.Aligned?Act.LivePitchByEye[I]:Act.EyePitch)-(NightBind?Rest.AimPitchDeg:0.f);
                const float Yaw=(Act.Aligned?Act.LiveYawByEye[I]:Act.EyeYaw)-(NightBind?Rest.AimYawDeg:0.f);
                return {Act.Mix(FMath::Lerp(Gather,1.f,Act.Blink(Offset)),T.Blink),
                        Act.Mix(FMath::Lerp(Lower,1.f,Act.Blink(.014f+.75f*Offset)),T.LowerLid),
                        Act.Mix(Act.Blink(.038f+.55f*Offset),T.BlinkSupport),
                        FMath::Clamp(Act.Mix(Lift,T.LidAperture),-.38f,.45f),
                        FMath::Clamp(Pitch*.1f,-1.72f,1.3f),FMath::Clamp(-Yaw/13.7f,-1.f,1.f)};
            }
            const float T=FilmFrame-.12f*Side;
            auto Beat=[](float F,float Start,float Shut,float Release,float End)
            {
                return FMath::SmoothStep(Start,Shut,F)*(1-FMath::SmoothStep(Release,End,F));
            };
            // The lower rim gathers a beat later. Both sides seal during
            // frames 35–36 and 148–149, followed by a softer partial blink.
            auto UpperAt=[&](float F)
            {
                return Beat(F,30.8f,34.55f,36.35f,42.3f)
                    +Beat(F,143.8f,147.55f,149.5f,155.4f)
                    +.64f*Beat(F,155.6f,157.9f,158.25f,162.7f)
                    +Beat(F,275.9f,279.2f,280.8f,286.1f);
            };
            const float Lower=Beat(T,31.8f,34.75f,36.7f,43.f)
                +Beat(T,144.8f,147.75f,149.75f,156.f)
                +.47f*Beat(T,156.4f,158.1f,158.6f,163.2f)
                +Beat(T,276.7f,279.4f,281.f,286.8f);
            return {FMath::Max(Narrow,UpperAt(T)),FMath::Max(Narrow,Lower),UpperAt(T-.9f)};
        };
        const FLids Left=Lids(1.f),Right=Lids(-1.f);
        const float GlanceDown=Master?0.f:Left.Upper+Right.Upper;
        const FQuat BaseLook=FRotator(Elevation*10-GlanceDown,-13.7*Focus,0).Quaternion();
        const float Draw=(Master?0.f:.36f)+Effort*(Master?.46f:.93f)+Pain*.85f+Worry*1.57f-.43f*Listen;
        const bool Sculpted=!Tissue[0].IsEmpty();
        const bool FittedLids=!Tissue[LeftUpper].IsEmpty() || !Tissue[RightUpper].IsEmpty();
        const float Jaw=Live?.87f*Pain:
            (Master?.46f:.69f)*Breath+Effort*(Master?.95f:1.45f)+Pain*1.19f+
            (Sculpted?1.30f:2.78f)*Part-.45f*Brace+.42f*Listen;
        // The listening rig binds the cast globes before applying socket motion.
        const FQuat OpticalBind(FVector::UpVector,-.08210141644);
        const float Flare=Live?Channel(FaceKey::Nasal,.11f*Breath+.13f*Part+.16f*Listen)+.18f*Pain:
            .18f*Breath+.42f*Effort+.18f*Pain+.37f*Part+.26f*Listen;
        // nell_performance.py places the transverse hinge at (12,*,1535)
        // millimetres, with .095 radians of excursion per unit of Jaw open.
        const float Hinge=Live?.095f*Part:0.f;
        const float JawSin=FMath::Sin(Hinge),JawCos=FMath::Cos(Hinge)-1.f;
        const float Smile=Live?-.07f-.12f*Effort+.065f*Act.Release+.11f*Soft:
            Master?.7f+.49f*FMath::Sin(Time*1.31f)+.86f*Effort:-.48f-.39f*Effort-.12f*Breath;

        for(const FControl& C:Controls)
        {
            if(!Points.IsValidIndex(C.Vertex)) continue;
            const float Side=C.Side;
            const FLids& Eye=Side>0?Left:Right;
            const float Lid=Eye.Upper;
            if(C.Globe)
            {
                const FQuat& LookRotation=Act.Aligned?Act.Globe[Side>0?0:1]:BaseLook;
                const FVector Pivot(6.15764,-3.04519*Side,158.121+.015*Side-HeadDrop);
                FVector Ball=FVector(C.Rest)-Pivot;
                FVector Normal(C.Normal), Tangent(C.Tangent);
                if(Act.Aligned)
                {
                    Ball=OpticalBind.RotateVector(Ball);
                    Normal=OpticalBind.RotateVector(Normal);
                    Tangent=OpticalBind.RotateVector(Tangent);
                    const double W=FMath::Clamp((-Side*Ball.Y-.9)/.86,0.,1.);
                    if(!NightBind)Ball.Y+=Side*.19*W*W*(3-2*W);
                    const double J=1.-6.*.19/.86*W*(1.-W);
                    Normal.Y/=J; Tangent.Y*=J;
                    Normal.Normalize(); Tangent.Normalize();
                }
                Points[C.Vertex]=Pivot+LookRotation.RotateVector(Ball)-FVector(.045*Lid*Lid,0,0);
                Normals[C.Vertex]=LookRotation.RotateVector(Normal);
                Tangents[C.Vertex].TangentX=LookRotation.RotateVector(Tangent);
                continue;
            }
            const float Shift=C.Look*Focus*(Master?2.16f:1.06f)*(1-Lid);
            const float Asymmetry=Master?1+.43f*Side:1-.1f*Side;
            const auto& Detail=Side>0?Take.L:Take.R;
            const float Corner=Live?Act.Mix(Smile-.12f*Side+.09f*Side*Act.Bias*Act.Listen-.06f*Act.Locate,Detail.Corner-Detail.Depressor+.38f*Detail.Lift)-.81f*Pain:
                Smile*Asymmetry-Pain*1.38f-(1.12f+.33f*Side)*Worry+(.51f-.45f*Side)*Brace;
            const float Arch=Live?Act.Mix(.85f-.52f*Soft+.12f*Side+.09f*Breath+.18f*Side*Focus-.38f*Draw
                +.21f*Act.Notice+.15f*Side*Act.Bias*Act.Listen-.16f*Act.Inspect,.56f+1.7f*Detail.Brow+.59f*Detail.BrowTail)-.17f*Eye.Support:
                (Master?.45f:.47f)*Breath+.43f*Side*Focus-Draw*.62f+(Master?0.f:1.14f+.12f*Side)+(2.37f+.67f*Side)*Listen-.8f*Brace-.37f*Eye.Support;
            const float LegacyLid=FittedLids?0.f:Lid;
            const float Dx=Shift*Side*.38f-C.Retreat*LegacyLid-C.Lower*.24f*Jaw
                +C.Seal*(.19f*Breath-.26f*Effort)+C.Cheek*(.28f*Effort+.36f*Pain+.78f*Brace+.44f*Worry)
                +C.Seal*(.41f*Part-.56f*Brace)+.66f*C.Pad*Brace-(Sculpted?0.f:.22f)*C.Wrinkle*Worry;
            const float Dy=-Shift+Side*(C.Corner*.49f*Corner+C.Nostril*Flare-C.Knit*.82f*Draw+C.Corner*(.69f*Brace-.63f*Part)+C.Pad*.51f*Worry);
            const float Dz=C.Lid*LegacyLid+C.Arch*Arch+C.Knit*(Pain*.87f-Effort*1.36f+(Master?0.f:1.26f))
                +C.Cheek*(.82f*Pain+.42f*Effort)+C.Corner*Corner-C.Lower*Jaw+C.Nostril*Flare*.45f
                +C.Knit*(1.42f*Worry+.94f*Listen)-C.Pad*.53f*Part
                +C.Cheek*(1.13f*Brace+.52f*Worry+.46f*Eye.Support)+(Sculpted?.17f:1.3f)*C.Press*Brace
                +(1-Lid)*C.Upper*(Live?1.55f*Eye.Pitch+2.82f*Eye.Raise:1.55f*Elevation+.89f*Listen)
                +(1-Eye.Lower)*C.LowerRim*(Live?.73f*Eye.Pitch:.73f*Elevation+.64f*Worry);
            FVector Delta(Dx,Dy,Dz);
            if(Live)
            {
                const float X=10*C.Rest.X-12.f,Z=10*C.Rest.Z+10*float(HeadDrop)-1535.f;
                Delta.X+=C.Lower*(JawCos*X+JawSin*Z);
                Delta.Z+=C.Lower*(JawCos*Z-JawSin*X);
                const float Raise=Channel(Side>0?FaceKey::ArchL:FaceKey::ArchR,0.f);
                const float Knit=Channel(Side>0?FaceKey::KnitL:FaceKey::KnitR,0.f);
                const float Lift=Channel(Side>0?FaceKey::CheekL:FaceKey::CheekR,0.f);
                Delta.Z+=C.Arch*3.2f*Raise-C.Knit*1.4f*Knit+1.3f*C.Cheek*Lift;
                Delta.Y-=Side*(C.Knit*.91f*Knit+C.Cheek*.44f*Lift);
                Delta.X+=C.Cheek*.52f*Lift;
            }
            if(Act.FaceTrack>0)
            {
                // Tangential transport across the labial seam, cheek and brow.
                // Contract from the lateral cheek towards the lifting corner.
                const float UpperLip=.5f*(C.Seal-C.Press);
                const float Lift=Detail.Lift+.34f*Detail.Corner;
                const float Pressure=Detail.Cheek+.33f*Detail.BlinkSupport;
                const float DrawIn=Detail.Knit-.26f;
                const float Nasal=Take.Nostrils-.09f*Breath;
                Delta+=Act.FaceTrack*FVector(
                    C.Cheek*.62*Pressure+C.Pad*(.49*Pressure-.68*Lift)+C.Press*.56*Take.LipRoll
                        +C.Nostril*Nasal-.25*C.Knit*DrawIn+.17*C.Seal*Take.JawTension,
                    Side*(C.Corner*Detail.Spread-.91*C.Knit*DrawIn-C.Cheek*.58*Pressure
                        -C.Pad*.51*Detail.Muzzle+.49*C.Nostril*Nasal)+Take.LipBias*C.Seal,
                    C.Knit*(1.28*Detail.InnerBrow-.46*DrawIn-.43)+C.Cheek*Pressure
                        +C.Pad*.65*Lift+UpperLip*Lift-C.Lower*(1.76*Take.JawOpen+.42*Take.ChinPad)
                        +C.Upper*.61*Detail.LidAperture*(1-Lid));
            }
            if(Master) Delta=Tilt.RotateVector(Delta);
            Points[C.Vertex]=FVector(C.Rest)+FVector(Delta.X,-Delta.Y,Delta.Z)*.1;
        }
        if(Patches.IsEmpty())return;
        if(Sculpted || FittedLids)
        {
            // The centre releases before the commissures, which retain
            // slight contact at the start and return first on closure.
            const float Roll=Live?Channel(FaceKey::Roll,.53f*Part)*(1-Contact):
                FMath::Clamp(.84f*Part+.14f*Breath+.22f*Effort,0.f,1.f)*(1-Contact);
            const float L=Live?Part*(.39f+.07f*Act.Bias):Quiet*(Phrase(1.40f,2.04f,2.27f,3.03f)+.76f*Phrase(5.25f,5.89f,6.30f,7.29f));
            const float R=Live?Part*(.39f-.07f*Act.Bias):Quiet*(Phrase(1.47f,2.13f,2.31f,3.10f)+.81f*Phrase(5.33f,5.98f,6.32f,7.33f));
            const float Furrow=FMath::Min(1.f,.82f*Worry+.71f*Pain+.46f*Effort);
            const float Cheeks=.72f*Brace+.39f*Worry+.64f*Pain+.13f*Soft;
            const float CheekL=FMath::Min(1.f,Cheeks+.27f*Left.Support);
            const float CheekR=FMath::Min(1.f,Cheeks+.27f*Right.Support);
            const float Fold=FMath::Min(1.f,.68f*Brace+.43f*Worry+.36f*Effort+.38f*Pain);
            const float ArcL=4*Left.Upper*(1-Left.Upper);
            const float ArcR=4*Right.Upper*(1-Right.Upper);
            // A caught breath and a softer exhale use the same smaller
            // shapes as speech. The cheek arrives after the corner pulls.
            const float Release=1-Contact;
            const float Round=Quiet*(.29f*Phrase(.85f,1.4f,1.53f,2.37f)
                +.39f*Phrase(4.2f,5.41f,5.58f,6.93f));
            const float Spread=Live?.024f+.028f*Act.Inspect:Quiet*(.11f*Phrase(1.55f,2.f,2.14f,2.63f)
                +.34f*Phrase(2.48f,3.54f,3.93f,5.f));
            const float LipLift=Quiet*Release*Phrase(1.4f,1.87f,2.04f,2.82f);
            const float Bite=Quiet*Release*(.17f*Phrase(.23f,.5f,.55f,.75f)
                +.19f*Phrase(2.55f,2.86f,2.94f,3.2f));
            const float Vowel=Live?Release*Channel(FaceKey::Vowel,.14f*Part):
                Release*(Part*(.075f+.1f*Phrase(1.34f,1.98f,2.26f,3.1f))+.14f*Effort);
            float Weights[FieldCount]={1,Roll,Contact,L,Furrow,Listen,CheekL,Fold,
                R,.91f*Furrow,.77f*Listen,.94f*CheekR,.91f*Fold,1,Brace,
                Left.Upper,Left.Lower,ArcL,ArcL,Right.Upper,Right.Lower,ArcR,ArcR,
                Round,Vowel,Bite,.09f*Release*Quiet*Phrase(2.45f,2.72f,2.8f,3.1f),
                .78f*Spread,1.22f*Spread,.30f*LipLift,.08f*LipLift,
                (Live?Left.Follow:Focus)*(1-Left.Upper),(Live?Right.Follow:Focus)*(1-Right.Upper)};
            if(Act.FaceTrack>0)
            {
                auto Set=[&](int K,float V){Weights[K]=Act.Mix(Weights[K],FMath::Clamp(V,-1.f,1.f));};
                Set(1,.67f*Take.JawOpen*Release+Take.LipRoll);
                Set(23,Take.Round);Set(24,Take.Vowel+Release*.085f*Part);
                for(int I=0;I<2;++I)
                {
                    const auto& D=I?Take.R:Take.L;
                    const int Index=I?8:3;
                    const float Compression=D.Knit*(.19f+.32f*D.InnerBrow);
                    const float Support=(I?Right:Left).Support;
                    Set(Index,.63f*D.Release+.53f*Part);
                    Set(Index+1,Compression);
                    Set(Index+2,.42f*D.InnerBrow+.20f*D.Brow);
                    Set(Index+3,.59f*D.Cheek+.30f*Support);
                    Set(Index+4,.52f*D.Muzzle+.18f*D.Cheek+.13f*D.Lift);
                    Set(27+I,D.Spread);Set(29+I,D.Lift);
                }
            }
            if(NightBind)Weights[0]=Weights[13]=0.f;
            for(int K=0;K<FieldCount;K++)if(FMath::Abs(Weights[K])>.0001f)
                for(const auto& V:Tissue[K])Points[V.Index]+=FVector(V.Delta)*Weights[K];
        }
        if(NightBind)return; // rebuild once after mixing the evaluated performance
        FMemory::Memzero(NormalChange.GetData(),NormalChange.Num()*sizeof(FVector3f));
        for(const FPatch& T:Patches)
        {
            const FVector3f Delta=FVector3f((Points[T.B]-Points[T.A])^(Points[T.C]-Points[T.A]))-T.Rest;
            NormalChange[T.A]+=Delta; NormalChange[T.B]+=Delta; NormalChange[T.C]+=Delta;
        }
        for(const auto& C:Controls)
        {
            if(C.Globe)continue;
            const FVector3f N=(C.Normal+(C.Scale*NormalChange[C.Vertex]).GetClampedToMaxSize(.84f)).GetSafeNormal();
            Normals[C.Vertex]=FVector(N);
            Tangents[C.Vertex].TangentX=FVector((C.Tangent-N*(C.Tangent|N)).GetSafeNormal());
        }
    }
};
