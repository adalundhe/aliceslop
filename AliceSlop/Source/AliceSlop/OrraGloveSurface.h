#pragma once
#include "OrraNightSurface.h"
#include "OrraGloveBinding.h"

// Art/export_yard_glove_surface.py. Both sides share one NP01 allocation.
// The row order of the captured normals is independent of that of the
// positions. All projection splits resolve through their NG01 bind index.
struct FOrraGloveSurface
{
    static constexpr int32 Vertices=89465;
    static constexpr int32 Frames=169;
    struct FChannel
    {
        FOrraNightSurface Data;
        TArray<int32> Row;

        bool Read(FMemoryReader& Input,bool IsNormal)
        {
            if(!Data.Read(Input,Vertices,Frames) || Data.Index.Num()!=Vertices)return false;
            Row.Init(INDEX_NONE,Vertices);
            for(int32 I=0;I<Vertices;++I)
            {
                const int32 Id=Data.Index[I];
                if(!Row.IsValidIndex(Id) || Row[Id]!=INDEX_NONE || Data.Rest[I].ContainsNaN())return false;
                Row[Id]=I;
            }
            if(IsNormal)
            {
                // Normals are absolute unit vectors, not signed offsets.
                // Quantisation and static averaging can move them a few ticks.
                for(const auto* Array:{&Data.Fixed,&Data.Samples})
                {
                    const int16* V=Array->GetData();
                    for(int32 J=0;J<Array->Num();J+=3)
                    {
                        const int64 Length=int64(V[J])*V[J]+int64(V[J+1])*V[J+1]+int64(V[J+2])*V[J+2];
                        if(Length<1996LL*1996 || Length>2004LL*2004)return false;
                    }
                }
            }
            return true;
        }

        FVector Sample(int32 I,int32 Frame,double Alpha) const
        {
            if(I>=Data.Moving)return FOrraNightSurface::Decode(Data.Fixed.GetData()+3*(I-Data.Moving));
            const int16* A=Data.Samples.GetData()+3*(I+Frame*Data.Moving);
            const FVector From=FOrraNightSurface::Decode(A);
            if(Alpha<=0.)return From;
            return FMath::Lerp(From,FOrraNightSurface::Decode(A+3*Data.Moving),Alpha);
        }
    };
    FChannel Position[2],Direction[2];

    bool Load()
    {
        TArray<uint8> Raw;
        if(!FOrraNightSurface::Fetch(TEXT("Orra/nell_glove_surface.orra"),Raw))return false;
        FMemoryReader In(Raw);
        int32 Magic=0,First=0,Count=0,Parts=0;
        In<<Magic<<First<<Count<<Parts;
        if(In.IsError() || Magic!=0x3130504E || First!=0 || Count!=Frames || Parts!=4)return false;
        for(auto& Field:Position)if(!Field.Read(In,false))return false;
        for(auto& Field:Direction)if(!Field.Read(In,true))return false;
        return !In.IsError() && In.AtEnd();
    }

    static TSharedPtr<FOrraGloveSurface> Attach(const FOrraGloveBinding& Bind,int32 Hand)
    {
        if(Hand<0 || Hand>1 || Bind.Points.Num()!=Vertices)return nullptr;
        // BindLimb runs on the game thread. Drop the study when both arms
        // leave the yard, and never retain a failed load across attempts.
        static TWeakPtr<FOrraGloveSurface> Cache;
        auto Study=Cache.Pin();
        if(!Study)
        {
            Study=MakeShared<FOrraGloveSurface>();
            if(!Study->Load())return nullptr;
        }
        const auto& P=Study->Position[Hand];
        const auto& N=Study->Direction[Hand];
        for(int32 Id=0;Id<Vertices;++Id)
        {
            const auto& Rest=P.Data.Rest[P.Row[Id]];
            if(Bind.Find(FVector(Rest))!=Id || !Rest.Equals(N.Data.Rest[N.Row[Id]],.00001f))return nullptr;
        }
        Cache=Study;
        UE_LOG(LogTemp,Display,TEXT("ORRA GLOVE SURFACE hand %d fitted %d rows, %d positions and %d normals moving"),
            Hand,Vertices,P.Data.Moving,N.Data.Moving);
        return Study;
    }

    // Frame zero is the neutral bind, never a sample in the 24 Hz take.
    // The caller supplies a tangent transported by the digit rotations.
    void Evaluate(int32 Hand,int32 Id,int32 Frame,double Alpha,FVector& P,FVector& N,FVector& T) const
    {
        const FChannel& Pos=Position[Hand];
        const FChannel& Norm=Direction[Hand];
        const int32 I=Pos.Row[Id];
        P=FVector(Pos.Data.Rest[I])+Pos.Sample(I,Frame,Alpha);
        N=Norm.Sample(Norm.Row[Id],Frame,Alpha).GetSafeNormal(1.e-10,N);
        T-=N*(N|T);
        if(!T.Normalize())
        {
            FVector Other;
            N.FindBestAxisVectors(T,Other);
        }
    }
};
