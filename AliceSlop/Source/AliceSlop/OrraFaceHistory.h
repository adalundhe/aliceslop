#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// ProcMesh carries half-precision UVs. Two exact signed 12-bit integers
// store three companded bytes of local displacement in UV3. Zero is
// invariant. Root/head motion comes separately from UE's previous transform.
// Keep in step with Tools/nell_motion_material.py.
struct FOrraFaceHistory
{
    TArray<FVector2D> Packed;
    bool Moving=false;

    static int32 Encode(double CM)
    {
        const int32 Q=FMath::RoundToInt(127.*FMath::Sqrt(FMath::Min(1.,FMath::Abs(CM)*.25)));
        return (CM<0.?-Q:Q)&255;
    }
    static FVector2D Pack(const FVector& Delta)
    {
        const int32 Z=Encode(Delta.Z);
        const int32 A=Encode(Delta.X)|((Z&15)<<8);
        const int32 B=Encode(Delta.Y)|((Z&240)<<4);
        return FVector2D(A<2048?A:A-4096,B<2048?B:B-4096);
    }
    void Capture(UProceduralMeshComponent* Mesh,int32 Slot,const TArray<FVector>& Points,
                 bool Reset,bool SharedGroom=false)
    {
        // Read the last published positions after all deformation and
        // before UpdateMeshSection replaces them. Never sample the bind pose.
        const auto& Old=Mesh->GetProcMeshSection(Slot)->ProcVertexBuffer;
        check(Old.Num()==Points.Num());
        const bool Clear=Reset || Packed.Num()!=Old.Num();
        Moving=!Clear;
        Packed.SetNumUninitialized(Old.Num());
        for(int32 I=0;I<Old.Num();++I)
        {
            // Other rows of the shared Chestnut section use UV3 for
            // their NL01 optical field. Leave that field byte-for-byte intact.
            if(SharedGroom && Old[I].UV2.X!=1.)Packed[I]=Old[I].UV3;
            else Packed[I]=Clear?FVector2D::ZeroVector:Pack(Old[I].Position-Points[I]);
        }
    }

    // Pausing stops Pose. Publish zero local velocity once, with identical
    // positions and optical channels, until the next live pose takes over.
    void Hold(UProceduralMeshComponent* Mesh,int32 Slot,bool SharedGroom=false)
    {
        if(!Moving)return;
        const auto& Old=Mesh->GetProcMeshSection(Slot)->ProcVertexBuffer;
        TArray<FVector> Points;
        Points.Reserve(Old.Num());
        for(const auto& V:Old)Points.Add(V.Position);
        Capture(Mesh,Slot,Points,true,SharedGroom);
        Mesh->UpdateMeshSection(Slot,Points,{},{},{},{},Packed,{},{});
    }
};
