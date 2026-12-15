#pragma once
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OrraNightSurface.h"

// NY01 and NS01 both use the rendered topology and a fixed material frame
// per weld. Preserve the split normals and tangent charts on each corner.
struct FOrraGarmentFrames
{
    TArray<FIntVector> Faces;
    // A shared material frame transports all split normals and projection
    // tangents at a site, without averaging away a sharp crease or a seam.
    // Its tangent follows a fixed incident edge, never a per-frame choice.
    struct FFrame
    {
        FVector X,Y,Z;
        int32 Along=INDEX_NONE;
        bool Valid=false;
    };
    TArray<FFrame> Reference,Current;

    void FramesAt(const TArray<FVector>& Points,TArray<FFrame>& Out,bool BindPose)
    {
        const int32 SiteCount=Points.Num();
        for(auto& F:Out)F.Z=FVector::ZeroVector;
        for(const FIntVector& Face:Faces)
        {
            const FVector& A=Points[Face.X];
            const FVector Area=(Points[Face.Y]-A)^(Points[Face.Z]-A);
            Out[Face.X].Z+=Area;
            Out[Face.Y].Z+=Area;
            Out[Face.Z].Z+=Area;
        }
        if(BindPose)
        {
            TArray<double> Best;
            Best.Init(0.,SiteCount);
            auto Offer=[&](int32 A,int32 B)
            {
                const double Score=(Out[A].Z^(Points[B]-Points[A])).SizeSquared();
                if(Score>Best[A]){Best[A]=Score;Out[A].Along=B;}
            };
            for(const FIntVector& Face:Faces)
            {
                Offer(Face.X,Face.Y); Offer(Face.X,Face.Z);
                Offer(Face.Y,Face.X); Offer(Face.Y,Face.Z);
                Offer(Face.Z,Face.X); Offer(Face.Z,Face.Y);
            }
        }
        for(int32 I=0;I<SiteCount;++I)
        {
            FFrame& F=Out[I];
            if(!BindPose)F.Along=Reference[I].Along;
            F.Valid=false;
            if(F.Along==INDEX_NONE || !F.Z.Normalize(1.e-18))continue;
            F.Y=F.Z^(Points[F.Along]-Points[I]);
            if(!F.Y.Normalize(1.e-12))continue;
            F.X=F.Y^F.Z;
            F.Valid=true;
        }
    }

    FVector Transport(int32 Id,const FVector& D,const FQuat& Fallback) const
    {
        const FFrame& A=Reference[Id];
        const FFrame& B=Current[Id];
        if(!A.Valid || !B.Valid)return Fallback.RotateVector(D);
        return B.X*(D|A.X)+B.Y*(D|A.Y)+B.Z*(D|A.Z);
    }
};

// Art/export_yard_skirt.py. Positions are already posed through the complete
// armature in actor space. Let the solver advance underneath the take, then
// blend the two final positions once, including the panel, trim and bow.
struct FOrraNightSkirt : FOrraGarmentFrames
{
    static constexpr int32 Count=111785;
    int32 First=97, Frames=192;
    bool Glove=false;
    TArray<uint8> Bytes;
    TArray<FVector> Rest,Local;
    struct FSection { TArray<int32> Site; };
    TArray<FSection> Sections;
    double Gesture=0.,Weight=0.;
    FQuat Inverse=FQuat::Identity;

    int32 Site(int32 Slot,int32 Vertex) const
    {
        return Sections[Slot].Site[Vertex];
    }
    template<class TStrips>
    bool Bind(UProceduralMeshComponent* Mesh,const TStrips& Strips)
    {
        // The Glove armature holds all six skirt layers at its first pose.
        Glove=FParse::Param(FCommandLine::Get(),TEXT("YardHands"));
        First=Glove?1:97;
        Frames=Glove?1:192;
        const TCHAR* File=Glove?TEXT("Orra/nell_skirt_glove.orra"):TEXT("Orra/nell_skirt.orra");
        if(!Mesh || !FOrraNightSurface::Fetch(File,Bytes) ||
           Bytes.Num()!=16+Count*(12+6*Frames))return false;
        FMemoryReader Reader(Bytes);
        int32 Magic=0,Rows=0,Start=0,Length=0;
        Reader<<Magic<<Rows<<Start<<Length;
        if(Reader.IsError() || Magic!=0x3130534e || Rows!=Count || Start!=First || Length!=Frames)return false;
        TMap<FVector3f,int32> Id;
        Id.Reserve(Count);
        Rest.Reserve(Count);
        for(int32 I=0;I<Count;++I)
        {
            FVector3f P;
            Reader.Serialize(&P,12);
            if(P.ContainsNaN())return false;
            Id.Add(P,I);
            Rest.Emplace(P);
        }
        if(Reader.IsError() || Id.Num()!=Count)return false;
        Sections.SetNum(Mesh->GetNumSections());
        if(Sections.Num()!=Strips.Num())return false;
        TArray<uint8> Layers;
        Layers.Init(0,Count);
        int32 Mapped[8]={};
        for(const auto& Strip:Strips)
        {
            if(!Sections.IsValidIndex(Strip.Slot))return false;
            const auto* Section=Mesh->GetProcMeshSection(Strip.Slot);
            auto& Map=Sections[Strip.Slot].Site;
            if(!Section || !Map.IsEmpty() || Section->ProcVertexBuffer.Num()!=Strip.Bind.Num())return false;
            Map.Init(INDEX_NONE,Strip.Bind.Num());
            for(const auto& V:Strip.Bind)
            {
                const int32* Key=Id.Find(FVector3f(V.P));
                if(!Key || !Map.IsValidIndex(V.Index) || Map[V.Index]!=INDEX_NONE ||
                   V.Motion<2 || V.Motion>7)return false;
                Map[V.Index]=*Key;
                if(!Layers[*Key]){Layers[*Key]=V.Motion;++Mapped[V.Motion];}
                else if(Layers[*Key]!=V.Motion)return false;
            }
            const auto& Tri=Section->ProcIndexBuffer;
            if(Tri.Num()%3)return false;
            for(int32 I=0;I<Tri.Num();I+=3)
            {
                if(!Map.IsValidIndex(Tri[I]) || !Map.IsValidIndex(Tri[I+1]) || !Map.IsValidIndex(Tri[I+2]))return false;
                Faces.Emplace(Map[Tri[I]],Map[Tri[I+1]],Map[Tri[I+2]]);
            }
        }
        constexpr int32 Required[8]={0,0,57340,36694,7752,2814,3950,3235};
        for(int32 I=2;I<8;++I)if(Mapped[I]!=Required[I])return false;
        Reference.SetNum(Count); Current.SetNum(Count); Local.SetNumUninitialized(Count);
        FramesAt(Rest,Reference,true);
        UE_LOG(LogTemp,Display,TEXT("ORRA SKIRT %d sites, %d poses, layers %d %d %d %d %d %d"),
            Count,Frames,Mapped[2],Mapped[3],Mapped[4],Mapped[5],Mapped[6],Mapped[7]);
        return true;
    }

    void Sample(double Frame,double Blend,double Active,const FQuat& Pose,
                const FVector& JointTarget,const FVector& Joint)
    {
        Weight=Glove?1.:FMath::Clamp(Active,0.,1.);
        Gesture=Glove?1.:FMath::Clamp(Blend,0.,1.);
        if(Weight<=0.)return;
        const double T=FMath::Clamp(Frame-First,0.,double(Frames-1));
        const int32 A=int32(T),B=FMath::Min(A+1,Frames-1);
        const int16* Base=reinterpret_cast<const int16*>(Bytes.GetData()+16+12*Count);
        const int16* From=Base+3*Count*A;
        const int16* To=Base+3*Count*B;
        Inverse=Pose.Inverse();
        const FVector Origin=Joint-Inverse.RotateVector(JointTarget);
        const double F0=.001*(1.-Gesture),F1=.001*Gesture*(1.-(T-A)),F2=.001*Gesture*(T-A);
        auto Delta=[&](int32 Index){return F0*Base[Index]+F1*From[Index]+F2*To[Index];};
        for(int32 I=0;I<Count;++I)
        {
            const FVector At=Rest[I]+FVector(Delta(3*I),Delta(3*I+1),Delta(3*I+2));
            Local[I]=Origin+Inverse.RotateVector(At);
        }
        FramesAt(Local,Current,false);
    }

    template<class TStrip>
    void Apply(TStrip& Strip) const
    {
        if(Weight<=0.)return;
        const auto& Map=Sections[Strip.Slot].Site;
        for(const auto& V:Strip.Bind)
        {
            const int32 I=V.Index,Id=Map[I];
            FVector& P=Strip.Points[I];
            FVector& N=Strip.Normal[I];
            FVector& T=Strip.Tangent[I].TangentX;
            const FVector Normal=Transport(Id,V.N,Inverse),Tangent=Transport(Id,V.T,Inverse);
            if(Weight>=1.){P=Local[Id];N=Normal;T=Tangent;}
            else
            {
                P=FMath::Lerp(P,Local[Id],Weight);
                N=FMath::Lerp(N,Normal,Weight).GetSafeNormal(1.e-12,Normal);
                T=FMath::Lerp(T,Tangent,Weight);
            }
            T=(T-N*(N|T)).GetSafeNormal(1.e-12,Tangent);
        }
    }
};
