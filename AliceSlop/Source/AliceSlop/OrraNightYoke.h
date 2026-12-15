#pragma once
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OrraNightSkirt.h"

// Posed coordinates from the armature, including fractional cervical shares
// on the linen, collar and facing. No second breath or clavicle correction.
struct FOrraNightYoke
{
    struct FClip
    {
        TArray<uint8> Bytes;
        int32 Count=0, First=0, Last=0;
        bool Glove=false;
        const int16* Motion=nullptr;
        bool Read(bool Turn,TMap<FVector3f,int32>& Lookup)
        {
            Glove=FParse::Param(FCommandLine::Get(),TEXT("YardHands"));
            if(Glove && Turn)return false;
            const TCHAR* File=Glove?TEXT("Orra/nell_yoke_glove.orra"):
                Turn?TEXT("Orra/nell_yoke_turn.orra"):TEXT("Orra/nell_yoke.orra");
            if(!FOrraNightSurface::Fetch(File,Bytes))return false;
            FMemoryReader Reader(Bytes);
            int32 Magic=0,Frames=0;
            Reader<<Magic<<Count<<First<<Frames;
            if(Reader.IsError() || Magic!=0x3130594e || Count!=(Glove?51557:40653) ||
                First!=(Glove?1:Turn?129:97) || Frames!=(Glove?168:Turn?108:192) ||
                Bytes.Num()!=16+Count*(12+6*Frames))return false;
            Lookup.Reserve(Count);
            for(int32 K=0;K<Count;++K)
            {
                FVector3f Key;
                Reader.Serialize(&Key,12);
                if(Key.ContainsNaN() || (Key.Z>=117.f)!=(K<40653))return false;
                Lookup.Add(Key,K);
            }
            Last=Frames-1;
            Motion=reinterpret_cast<const int16*>(Bytes.GetData()+Reader.Tell());
            return Lookup.Num()==Count;
        }
        FVector Offset(int32 I,int32 V) const
        {
            const int16* D=Motion+3*(I*Count+V);
            return FVector(D[0],D[1],D[2])*.001;
        }
    } Clip;
    FQuat ChestInverse;
    FVector Origin;
    double Weight=0, Gesture=0, Alpha=0;
    int32 A=0,B=0;

    // Keep coincident corners of each material on the same moving frame.
    // Include the live lower bodice in the triangles spanning the NY01 seam.
    struct FSection : FOrraGarmentFrames
    {
        TArray<int32> Site;
        TArray<FVector> Points;

        template<class TStrip>
        void Prepare(const FProcMeshSection& Section,const TStrip& Strip)
        {
            check(Section.ProcVertexBuffer.Num()==Strip.Bind.Num());
            Site.SetNumUninitialized(Strip.Bind.Num());
            TMap<FVector,int32> Weld;
            Weld.Reserve(Strip.Bind.Num());
            for(const auto& V:Strip.Bind)
            {
                const int32 Id=Weld.FindOrAdd(V.P,Points.Num());
                if(Id==Points.Num())Points.Add(V.P);
                Site[V.Index]=Id;
            }
            const auto& Tri=Section.ProcIndexBuffer;
            Faces.Reserve(Tri.Num()/3);
            for(int32 I=0;I+2<Tri.Num();I+=3)
                Faces.Emplace(Site[Tri[I]],Site[Tri[I+1]],Site[Tri[I+2]]);
            Reference.SetNum(Points.Num());
            Current.SetNum(Points.Num());
            FramesAt(Points,Reference,true);
        }
    };
    TMap<int32,FSection> Sections;

    template<class TStrips>
    bool Bind(TStrips& Strips,bool Turn)
    {
        TMap<FVector3f,int32> Index;
        if(!Clip.Read(Turn,Index))return false;
        TBitArray<> Mapped(false,Clip.Count);
        for(auto& S:Strips)for(auto& V:S.Bind)if(Clip.Glove || V.P.Z>=117.)
        {
            const int32* Address=Index.Find(FVector3f(V.P));
            if(!Address)return false;
            Mapped[*Address]=true;
            V.Yoke=*Address;
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA YOKE %d/%d sites, %d poses"),Mapped.CountSetBits(),Clip.Count,Clip.Last+1);
        return Mapped.CountSetBits()==Clip.Count;
    }
    // Glove uses its own 1-based stage clock, shared with the arm and camera.
    void Sample(double Frame,double Blend,double Active,FQuat Chest,FVector TorsoOrigin)
    {
        const double T=FMath::Clamp(Frame-Clip.First,0.,double(Clip.Last));
        A=int32(T); B=FMath::Min(A+1,Clip.Last);
        Weight=Clip.Glove?1.:Active; Gesture=Clip.Glove?1.:Blend; Alpha=T-A;
        ChestInverse=Chest.Inverse(); Origin=TorsoOrigin;
    }
    FVector Deform(FVector P,FVector Rest,int32 V) const
    {
        if(V==INDEX_NONE || Weight<=0.)return P;
        const FVector Delta=FMath::Lerp(Clip.Offset(A,V),Clip.Offset(B,V),Alpha);
        const FVector At=Rest+FMath::Lerp(Clip.Offset(0,V),Delta,Gesture);
        const FVector Local=ChestInverse.RotateVector(At-Origin)+FVector(0,0,99.);
        // The glove study looks down over the waist and the belt. Its source
        // mesh covers the whole bodice, including the lower end of the seam.
        return Clip.Glove?Local:FMath::Lerp(P,Local,Weight*FMath::SmoothStep(117.,129.,Rest.Z));
    }

    template<class TStrip>
    void Apply(UProceduralMeshComponent* Mesh,TStrip& Strip)
    {
        auto& S=Sections.FindOrAdd(Strip.Slot);
        if(S.Site.IsEmpty())S.Prepare(*Mesh->GetProcMeshSection(Strip.Slot),Strip);
        // Breath, spinal motion and the NY01 blend are already in the points.
        // Carry each split corner from bind once, including the live waist.
        for(const auto& V:Strip.Bind)S.Points[S.Site[V.Index]]=Strip.Points[V.Index];
        S.FramesAt(S.Points,S.Current,false);
        for(const auto& V:Strip.Bind)
        {
            const int32 I=V.Index,Id=S.Site[I];
            FVector& N=Strip.Normal[I];
            FVector& T=Strip.Tangent[I].TangentX;
            if(S.Reference[Id].Valid && S.Current[Id].Valid)
            {
                N=S.Transport(Id,V.N,ChestInverse).GetSafeNormal(1.e-12,N);
                T=S.Transport(Id,V.T,ChestInverse);
            }
            else
            {
                // A collapsed site has no surface frame. Retain the live
                // column rotation and the recorded share in chest space.
                if(V.Yoke==INDEX_NONE || Weight<=0.)continue;
                const double Mix=Clip.Glove?1.:Weight*FMath::SmoothStep(117.,129.,V.P.Z);
                N=FMath::Lerp(N,ChestInverse.RotateVector(V.N),Mix).GetSafeNormal(1.e-12,N);
                T=FMath::Lerp(T,ChestInverse.RotateVector(V.T),Mix);
            }
            T-=N*(N|T);
            if(!T.Normalize(1.e-12))
            {
                FVector Other;
                N.FindBestAxisVectors(T,Other);
            }
        }
    }
};
