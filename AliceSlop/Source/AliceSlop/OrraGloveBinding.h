#pragma once
#include "CoreMinimal.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "OrraDigits.h"

// Art/export_glove_binding.py uses the exact NH01 rest positions. Source
// vertices are unique, but OrraSurface can split each by projection plane.
// Split copies share the same record, including the wrist and skin weights.
struct FOrraGloveBinding
{
    struct FPoint
    {
        int32 First,Transform;
        uint8 Wrist,Count;
    };
    struct FBlend {uint16 Weight; uint8 A,B;};
    static constexpr int32 Bones=20;
    struct FDelta
    {
        int16 Channel,X,Y,Z,RX,RY,RZ;
    };
    static_assert(sizeof(FDelta)==14);
    TMap<FVector3f,int32> Lookup;
    TArray<FPoint> Points;
    TArray<FDelta> Responses;
    // One transform for each distinct ordered pair and full 16-bit weight.
    // Split corners still supply their own position, normal and tangent.
    TArray<FBlend> Blends;
    TArray<FOrraDigits::FBone> Palette;
    float Gains[26]{};

    bool Load(int32 Hand)
    {
        Lookup.Empty();Points.Reset();Responses.Reset();
        Blends.Reset();Palette.Reset();
        TArray<uint8> File,Raw;
        const FString Path=FPaths::ProjectContentDir()/TEXT("Orra/nell_glove_binding.orra");
        if(Hand<0 || Hand>1 || !FFileHelper::LoadFileToArray(File,*Path) || File.Num()<8)return false;
        int32 Size=0;
        FMemory::Memcpy(&Size,File.GetData(),4);
        if(Size<20 || Size>16000000)return false;
        Raw.SetNumUninitialized(Size);
        if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Size,File.GetData()+4,File.Num()-4))
            return false;
        FMemoryReader Input(Raw);
        uint32 Magic=0;
        Input<<Magic;
        if(Magic!=0x3130474e)return false; // NG01
        int32 N=0,K=0;
        for(int32 H=0;H<=Hand;H++)
        {
            if(Input.TotalSize()-Input.Tell()<8)return false;
            Input<<N<<K;
            const int64 Bytes=20LL*N+14LL*K;
            if(N<=0 || N>140000 || K<0 || K>8*N || Bytes>Input.TotalSize()-Input.Tell())return false;
            if(H<Hand)Input.Seek(Input.Tell()+Bytes);
        }
        // Only publish the lookup after validating every reference. Bad
        // or missing supplementary data leaves the older palette usable.
        TMap<FVector3f,int32> Map;
        Map.Reserve(N);
        for(int32 I=0;I<N;++I)
        {
            float XYZ[3];Input.Serialize(XYZ,sizeof(XYZ));
            const FVector3f Key(XYZ[0],XYZ[1],XYZ[2]);
            if(Key.ContainsNaN() || Key.SizeSquared()>40000.f)return false;
            Map.Add(Key,I);
        }
        if(Map.Num()!=N)return false;
        TMap<uint32,int32> Unique;
        int32 Start=0;
        Points.Reserve(N);
        for(int32 I=0;I<N;++I)
        {
            uint8 A=0,B=0;
            uint16 Blend=0,Wrist=0,Count=0;
            Input<<A<<B<<Blend<<Wrist<<Count;
            if(A>=Bones || B>=Bones || Count>8 || Start+Count>K)return false;
            const uint8 Bin=uint8(96+(int32(Wrist)*96+32767)/65535);
            int32 Transform=(A==0 && B==0)?INDEX_NONE:int32(A);
            if(A!=B && Blend)
            {
                const uint32 Key=(uint32(A)<<24)|(uint32(B)<<16)|Blend;
                const int32 Id=Unique.FindOrAdd(Key,Blends.Num());
                if(Id==Blends.Num())Blends.Add({Blend,A,B});
                Transform=Bones+Id;
            }
            Points.Add({Start,Transform,Bin,uint8(Count)});
            Start+=Count;
        }
        if(Start!=K)return false;
        Responses.SetNumUninitialized(K);
        Input.Serialize(Responses.GetData(),int64(K)*sizeof(FDelta));
        if(Input.IsError())return false;
        for(const auto& D:Responses)if(D.Channel<0 || D.Channel>25)return false;
        Blends.Shrink();
        Palette.SetNumUninitialized(Bones+Blends.Num());
        Lookup=MoveTemp(Map);
        return true;
    }
    int32 Find(const FVector& P) const
    {
        const int32* Index=Lookup.Find(FVector3f(P));
        return Index?*Index:INDEX_NONE;
    }
    void ReleaseLookup(){Lookup.Empty();}
    uint8 WristBin(int32 Index) const {return Points[Index].Wrist;}

    // The Blender controls are normalized before being converted to
    // angles. Leather gathering and skin pressure have different drivers.
    static float Response(int32 Channel,const FOrraDigits& Rig)
    {
        if(Channel==25)
            return FMath::Clamp(float(Rig.Cup)+.55f*Rig.Amount[4][0]+.3f*Rig.Amount[3][0],-1.f,1.f);
        const auto& V=Rig.Amount[Channel%5];
        if(Channel<5)return FMath::Clamp(.76f*V[0]+.51f*V[1],0.f,1.f);
        if(Channel<10)return FMath::SmoothStep(0.f,1.f,.74f*V[0]+.34f*V[1]);
        if(Channel<15)return FMath::Clamp(1.15f*V[0]+.42f*V[1],-.52f,1.f);
        const float Bend=V[Channel<20?1:2];
        return Bend>0?Bend:.34f*Bend;
    }

    // Refresh per pose, including repeated poses within a single engine frame.
    // Index zero in NG01 is the wrist, independent of the thumb saddle.
    void Prepare(const FOrraDigits& Rig)
    {
        for(int32 I=0;I<26;++I)Gains[I]=Response(I,Rig);
        Palette[0]={FQuat::Identity,FVector::ZeroVector};
        FQuat Dual[Bones];
        for(int32 I=0;I<Bones;++I)
        {
            if(I)Palette[I]=Rig.Skin[I/4][I%4];
            const FVector& T=Palette[I].Offset;
            Dual[I]=FQuat(T.X,T.Y,T.Z,0.)*Palette[I].Q;
        }
        for(int32 I=0;I<Blends.Num();++I)
        {
            const auto& V=Blends[I];
            const FQuat& A=Palette[V.A].Q;
            const FQuat& B=Palette[V.B].Q;
            const double U=V.Weight/65535.;
            const double W=(A|B)<0.?-U:U;
            const FQuat Real=A*(1.-U)+B*W;
            const double Inv=FMath::InvSqrt(Real.SizeSquared());
            const FQuat Turn=Real*Inv;
            // As in Blender's preserve-volume armature, translation comes
            // from the vector part of dual times the unit real conjugate.
            const FQuat Shift=(Dual[V.A]*(1.-U)+Dual[V.B]*W)*Turn.Inverse();
            Palette[Bones+I]={Turn,FVector(Shift.X,Shift.Y,Shift.Z)*Inv};
        }
    }

    bool Apply(int32 Index,const FOrraDigits& Rig,FVector& P,FQuat& Q) const
    {
        if(!Points.IsValidIndex(Index))return false;
        const FPoint& V=Points[Index];
        FQuat Surface=FQuat::Identity;
        if(V.Count)
        {
            FVector Spin=FVector::ZeroVector;
            for(int32 J=V.First;J<V.First+V.Count;++J)
            {
                const FDelta& D=Responses[J];
                const double Gain=Gains[D.Channel];
                checkSlow(Gain==Response(D.Channel,Rig));
                P+=FVector(D.X,D.Y,D.Z)*(Gain/65536.);
                Spin+=FVector(D.RX,D.RY,D.RZ)*(Gain/8192.);
            }
            const double Angle=Spin.Size();
            if(Angle>1.e-6)Surface=FQuat(Spin/Angle,Angle);
        }
        if(V.Transform==INDEX_NONE)
        {
            // The outer arm chain supplies forearm and hand transforms.
            Q=Q*Surface;
            return true;
        }
        const auto& Bone=Palette[V.Transform];
        P=Bone.Q.RotateVector(P)+Bone.Offset;
        Q=Q*Bone.Q*Surface;
        return true;
    }
};
