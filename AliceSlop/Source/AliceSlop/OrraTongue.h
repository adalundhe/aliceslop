#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "OrraAttention.h"
#include "OrraFaceHistory.h"

// Art/export_yard_tongue.py. The tongue belongs entirely to the head bone.
// Its two linear shapes are independent of the rigid upper and lower teeth.
struct FOrraTongue
{
    float Tip=0.f; // additive driver for live articulation
    int32 Slot=INDEX_NONE;

    bool Install(UProceduralMeshComponent* Mesh,UMaterialInterface* Material)
    {
        static_assert(sizeof(FVector3f)==12 && sizeof(FVector2f)==8);
        constexpr int32 Bytes=20+IndexCount*4+3*Count*12+Frames*8;
        TArray<uint8> File,Raw;
        if(!Mesh || !Material || Slot!=INDEX_NONE ||
           !FFileHelper::LoadFileToArray(File,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_tongue.orra"))) ||
           File.Num()<=4)return false;
        int32 Size=0;
        FMemory::Memcpy(&Size,File.GetData(),4);
        if(Size!=Bytes)return false;
        Raw.SetNumUninitialized(Bytes);
        if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Bytes,File.GetData()+4,File.Num()-4) ||
           FMemory::Memcmp(Raw.GetData(),"NT01",4))return false;
        FMemoryReader In(Raw);
        In.Seek(4);
        int32 V=0,I=0,First=0,Length=0;
        In<<V<<I<<First<<Length;
        if(V!=Count || I!=IndexCount || First!=Start || Length!=Frames)return false;
        Indices.SetNumUninitialized(IndexCount);
        In.Serialize(Indices.GetData(),IndexCount*4);
        for(int32 Vertex:Indices)if(Vertex<0 || Vertex>=Count)return false;
        for(auto* Rows:{&Basis,&Follow,&Lift})
        {
            Rows->SetNumUninitialized(Count);
            In.Serialize(Rows->GetData(),Count*12);
            for(const auto& Row:*Rows)if(Row.ContainsNaN())return false;
        }
        In.Serialize(Keys,Frames*8);
        if(In.IsError() || In.Tell()!=Bytes)return false;
        for(const auto& K:Keys)if(!(K.X>=0.f && K.X<=1.f && K.Y>=0.f && K.Y<=1.f))return false;
        P.SetNumUninitialized(Count);
        N.SetNumUninitialized(Count);
        T.SetNumUninitialized(Count);
        TArray<FColor> Dye;
        Dye.Init(FColor::White,Count);
        Deform(Keys[0].X,Keys[0].Y);
        Slot=Mesh->GetNumSections();
        Mesh->CreateMeshSection(Slot,P,Indices,N,{},Dye,T,false);
        Mesh->SetMaterial(Slot,Material);
        UE_LOG(LogTemp,Display,TEXT("ORRA TONGUE %d vertices %d indices %d poses slot %d"),Count,IndexCount,Frames,Slot);
        return true;
    }

    FOrraFaceHistory Velocity;
    void Pose(UProceduralMeshComponent* Mesh,const FOrraAttention& Attention,bool ResetHistory)
    {
        if(!Mesh || Slot==INDEX_NONE)return;
        const float Sample=FMath::Clamp(Attention.Frame-Start,0.f,float(Frames-1));
        const int32 A=FMath::FloorToInt(Sample),B=FMath::Min(A+1,Frames-1);
        const FVector2f K=Keys[A]+(Keys[B]-Keys[A])*(Sample-A);
        Deform(FMath::Clamp(Attention.Mix(Attention.Part,K.X),0.f,1.f),
               FMath::Clamp(Tip+Attention.Mix(0.f,K.Y),0.f,1.f));
        Velocity.Capture(Mesh,Slot,P,ResetHistory);
        Mesh->UpdateMeshSection(Slot,P,N,{},{},{},Velocity.Packed,{},T);
    }

private:
    static constexpr int32 Count=1738,IndexCount=10416,Start=97,Frames=192;
    TArray<int32> Indices;
    TArray<FVector3f> Basis,Follow,Lift;
    FVector2f Keys[Frames];
    TArray<FVector> P,N;
    TArray<FProcMeshTangent> T;

    void Deform(float Jaw,float Raise)
    {
        for(int32 J=0;J<Count;++J)
        {
            P[J]=FVector(Basis[J]+Follow[J]*Jaw+Lift[J]*Raise);
            N[J]=FVector::ZeroVector;
        }
        // Coordinates reflect Y on the way out of Blender. Keep the original
        // triangle winding for UE and reverse the cross for outward normals.
        for(int32 J=0;J<IndexCount;J+=3)
        {
            const int32 A=Indices[J],B=Indices[J+1],C=Indices[J+2];
            const FVector Face=(P[C]-P[A])^(P[B]-P[A]);
            N[A]+=Face; N[B]+=Face; N[C]+=Face;
        }
        for(int32 J=0;J<Count;++J)
        {
            N[J]=N[J].GetSafeNormal(1.e-18,FVector::UpVector);
            const FVector Axis=FMath::Abs(N[J].Y)<.99 ? FVector::RightVector : FVector::ForwardVector;
            T[J]=FProcMeshTangent((Axis^N[J]).GetSafeNormal(),false);
        }
    }
};
