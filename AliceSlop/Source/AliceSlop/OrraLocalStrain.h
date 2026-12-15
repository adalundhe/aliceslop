#pragma once
#include "CoreMinimal.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"
#include "OrraSkinClimate.h"

// Art/nell_strain.py. The rig has consumed UV1.x at bind time. On skin
// and leather it can now carry local compression while UV1.y keeps its
// authored value. A rigid translation or rotation leaves this field zero.
struct FOrraLocalStrain
{
    struct FTriangle { int32 A,B,C; float InverseArea; };
    TArray<FTriangle> Faces;
    // Rest triangle inverse in an orthonormal material frame. Stored only
    // for facial tissue. Visually calibrated gains express the mobility of
    // the cheek and lower lid relative to the nasal bridge.
    struct FRestMetric
    {
        float InvLength, Projection, InvHeight, Gain;
    };
    TArray<FRestMetric> Metrics;
    struct FSkinRegion
    {
        float Forehead, Nose, Cheek, Chin;
        float Film(const FOrraSkinClimate& C) const
        {
            return Forehead*C.Forehead+Nose*C.Nose+Cheek*C.Cheek+Chin*C.Chin;
        }
    };
    TArray<FSkinRegion> Regions;
    TArray<FIntPoint> Edges;
    TArray<int32> Point;
    TArray<float> FaceWeight,BlurWeight,Value,Scratch;
    TArray<FVector2D> UV;

    // M_NellFace packs local perfusion and crease depth in UV2. UV1.y still drives dust deposition.
    // Select a soft, oversized orbital neighbourhood once in Nell's fitted
    // head frame. The material's Rest mask locates the actual lower lid.
    struct FSocketPoint
    {
        int32 Vertex;
        float Gate;
        float Energy=0, Length2=0, Blur=0, Count=1;
    };
    TArray<FSocketPoint> Socket;
    TArray<FIntPoint> SocketEdges, SocketCorners;
    TArray<FVector2D> OrbitUV;
    TArray<float> Pressure;
    float LastPulse=-1.f;

    // Signed change relative to the authored blood map. Compression
    // blanches first, then releases into a slower local rebound. Share
    // history between UV seams. These are response curves for animation.
    void Perfuse(float Time,bool Cut,const FOrraSkinClimate& Climate)
    {
        const float Dt=FMath::Clamp(Time-LastPulse,0.f,.25f);
        const bool Reset=Cut || LastPulse<0.f || Time<LastPulse;
        LastPulse=Time;
        if(Pressure.Num()!=Value.Num())Pressure.Init(0.f,Value.Num());
        const float Load=1.f-FMath::Exp(-Dt/.19f),Ease=1.f-FMath::Exp(-Dt/1.21f);
        for(int32 I=0;I<Value.Num();++I)
        {
            const float Force=FMath::SmoothStep(.032f,.68f,Value[I]);
            float& Held=Pressure[I];
            Held=Reset?Force:FMath::Lerp(Held,Force,Force>Held?Load:Ease);
            const float Sweat=Regions[I].Film(Climate);
            const float Flow=.53f*Held-Force+.14f*FMath::SmoothStep(.04f,.62f,-Value[I]);
            // Local warmth shifts the vascular map only where pressure
            // permits it. Preserve its signed range and blanching response.
            Scratch[I]=Flow+.27f*Sweat*(1.f-Force)*(.67f-Flow);
            // The film fills the shallowest pore relief first. UV1.x feeds
            // both grain amplitude and roughness. Keep the geometric fold
            // in Value until after the pressure solve and protect its crest.
            Value[I]-=.17f*Sweat*(1.f-FMath::Abs(Value[I]));
        }
        for(int32 I=0;I<OrbitUV.Num();++I)
        {
            OrbitUV[I].X=Scratch[Point[I]];
            UV[I].X=Value[Point[I]];
        }
    }

    void BindOrbit(const FProcMeshSection& Section,const TArray<FVector>& Neutral)
    {
        TArray<int32> Local;
        Local.Init(INDEX_NONE,Value.Num());
        Regions.SetNumUninitialized(Value.Num());
        OrbitUV.Reserve(Neutral.Num());
        for(int32 I=0;I<Neutral.Num();++I)
        {
            const auto& V=Section.ProcVertexBuffer[I];
            OrbitUV.Emplace(V.UV2.X,0.);
            const FVector& P=Neutral[I];
            const double Y=FMath::Abs(P.Y);
            // Bind in centimetres once. Keep the eye opening and vermilion
            // dry, and blend continuously across brow, nose and jaw.
            const double Eye=FMath::SmoothStep(.8,1.95,Y)*(1.-FMath::SmoothStep(4.1,5.35,Y))*
                (1.-FMath::SmoothStep(.57,1.32,FMath::Abs(P.Z-154.85)));
            const double Mouth=(1.-FMath::SmoothStep(1.85,3.10,Y))*
                (1.-FMath::SmoothStep(.72,1.63,FMath::Abs(P.Z-149.05)));
            const double Mask=FMath::SmoothStep(3.7,6.2,P.X)*FMath::SmoothStep(144.5,146.7,P.Z)*
                (1.-Eye)*(1.-Mouth);
            const double Brow=FMath::SmoothStep(155.2,157.55,P.Z);
            const double Bridge=(1.-FMath::SmoothStep(.72,2.35,Y))*FMath::SmoothStep(150.2,152.05,P.Z);
            const double Jaw=1.-FMath::SmoothStep(147.95,150.35,P.Z);
            const double Lower=Mask*(1.-Brow);
            Regions[Point[I]]={float(Mask*Brow),float(Lower*Bridge),
                float(Lower*(1.-Bridge)*(1.-Jaw)),float(Lower*(1.-Bridge)*Jaw)};
            // The same Rest texel can project onto the inner socket.
            // Exclude it in bind space, never by a view-facing test.
            if(P.X<4.8 || Y<.8 || Y>6.1 || P.Z<152.65 || P.Z>155.65)continue;
            int32& J=Local[Point[I]];
            if(J==INDEX_NONE)
            {
                const double Gate=FMath::SmoothStep(5.6,6.55,P.X)*FMath::SmoothStep(.12,.55,V.Normal.X)
                    *FMath::SmoothStep(1.25,1.8,Y)*(1.-FMath::SmoothStep(4.9,5.55,Y))
                    *FMath::SmoothStep(153.05,153.55,P.Z)*(1.-FMath::SmoothStep(154.7,155.2,P.Z));
                J=Socket.Add(FSocketPoint{I,float(Gate)});
            }
            SocketCorners.Emplace(I,J);
        }
        for(const FIntPoint& E:Edges)
        {
            const int32 A=Local[E.X],B=Local[E.Y];
            if(A==INDEX_NONE || B==INDEX_NONE)continue;
            SocketEdges.Emplace(A,B);
            ++Socket[A].Count; ++Socket[B].Count;
        }
    }

    void PoseOrbit(const TArray<FVector>& P,const TArray<FVector>& Normals)
    {
        for(auto& S:Socket)S.Energy=S.Length2=0.f;
        for(const FIntPoint& E:SocketEdges)
        {
            auto& A=Socket[E.X];
            auto& B=Socket[E.Y];
            const FVector D=P[B.Vertex]-P[A.Vertex];
            const double L2=D.SizeSquared();
            if(L2<1.e-8)continue;
            // Normal convergence per cm. Use the positive directional RMS
            // so convexity along a curved crease cannot cancel its trough.
            // Area weighting and a one-ring average suppress NP01 rounding.
            const double K=FMath::Clamp(((Normals[A.Vertex]-Normals[B.Vertex])|D)/L2,0.,3.);
            const float Energy=float(L2*K*K);
            A.Energy+=Energy; B.Energy+=Energy;
            A.Length2+=float(L2); B.Length2+=float(L2);
        }
        for(auto& S:Socket)
        {
            S.Energy/=FMath::Max(1.e-8f,S.Length2);
            S.Blur=S.Energy;
        }
        for(const FIntPoint& E:SocketEdges)
        {
            Socket[E.X].Blur+=Socket[E.Y].Energy;
            Socket[E.Y].Blur+=Socket[E.X].Energy;
        }
        for(const FIntPoint& C:SocketCorners)
        {
            const auto& S=Socket[C.Y];
            const float K=FMath::Sqrt(S.Blur/S.Count);
            // The exterior lower socket on Night spans about .14 to .78
            // cm^-1 (25th to 95th percentiles). Reject broad curvature.
            OrbitUV[C.X].Y=S.Gate*FMath::SmoothStep(.17f,.85f,K);
        }
    }

    static bool Supports(UMaterialInterface* Instance)
    {
        const auto* Material=Instance?Instance->GetBaseMaterial():nullptr;
        if(!Material)return false;
        const FName Name=Material->GetFName();
        return Name==TEXT("M_HandSkin") || Name==TEXT("M_Glove") ||
            Name==TEXT("M_NellFace") || Name==TEXT("M_Lip");
    }

    // Called immediately before first pose, when the evaluated neutral
    // surface has replaced the original cast geometry for all four slots.
    void Bind(const FProcMeshSection& Section,const TArray<FVector>& Neutral,bool Facial=false)
    {
        const auto& Vertices=Section.ProcVertexBuffer;
        const auto& Indices=Section.ProcIndexBuffer;
        const int32 N=Vertices.Num();
        check(Neutral.Num()==N);
        UV.Reserve(N);
        Point.Reserve(N);
        // A seam in the UV chart must not interrupt the spread of a fold.
        // Share the scalar only, never the rendered UVs, tangents or normals.
        TMap<FVector,int32> Points;
        Points.Reserve(N);
        for(int32 I=0;I<N;++I)
        {
            UV.Emplace(0.,Vertices[I].UV1.Y);
            Point.Add(Points.FindOrAdd(Neutral[I],Points.Num()));
        }
        const int32 Count=Points.Num();
        FaceWeight.Init(0.f,Count);
        BlurWeight.Init(1.f,Count);
        Value.SetNumUninitialized(Count);
        Scratch.SetNumUninitialized(Count);
        TSet<uint64> Seen;
        auto Connect=[&](int32 A,int32 B)
        {
            if(A>B)Swap(A,B);
            const uint64 Key=(uint64(A)<<32)|uint32(B);
            bool Known=false;
            Seen.Add(Key,&Known);
            if(Known)return;
            Edges.Emplace(A,B);
            ++BlurWeight[A]; ++BlurWeight[B];
        };
        Faces.Reserve(Indices.Num()/3);
        if(Facial)Metrics.Reserve(Indices.Num()/3);
        for(int32 I=0;I+2<Indices.Num();I+=3)
        {
            const int32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            const FVector E=Neutral[B]-Neutral[A], H=Neutral[C]-Neutral[A];
            const double Area=(E^H).Size();
            if(Area<1.e-9)continue;
            Faces.Add({A,B,C,float(1./Area)});
            if(Facial)
            {
                const FVector Center=(Neutral[A]+Neutral[B]+Neutral[C])/3.;
                const double W=FMath::Abs(Center.Y);
                const double Mobile=FMath::SmoothStep(.88,2.25,W)*(1.-FMath::SmoothStep(4.8,6.5,W))*
                    FMath::SmoothStep(149.,152.,Center.Z)*(1.-FMath::SmoothStep(155.,157.,Center.Z));
                // Reduce sensitivity to quantization on sliver triangles.
                const double Shape=Area/FMath::Max3(E.SizeSquared(),H.SizeSquared(),(H-E).SizeSquared());
                const double Gain=(.47+.38*Mobile)*FMath::SmoothStep(.018,.105,Shape);
                const double Length=E.Size();
                Metrics.Add({float(1./Length),float((E|H)/E.SizeSquared()),float(Length/Area),float(Gain)});
            }
            ++FaceWeight[Point[A]]; ++FaceWeight[Point[B]]; ++FaceWeight[Point[C]];
            Connect(Point[A],Point[B]); Connect(Point[B],Point[C]); Connect(Point[C],Point[A]);
        }
        for(int32 I=0;I<Count;++I)
        {
            FaceWeight[I]=1.f/FMath::Max(1.f,FaceWeight[I]);
            BlurWeight[I]=1.f/BlurWeight[I];
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA STRAIN %d vertices, %d shared points, %d valid triangles, %d degenerate"),
            N,Count,Faces.Num(),Indices.Num()/3-Faces.Num());
    }

    void Pose(const TArray<FVector>& P)
    {
        const int32 N=Value.Num();
        FMemory::Memzero(Value.GetData(),N*sizeof(float));
        for(int32 J=0;J<Faces.Num();++J)
        {
            const auto& F=Faces[J];
            const FVector E=P[F.B]-P[F.A], H=P[F.C]-P[F.A];
            const double Ratio=(E^H).Size()*F.InverseArea;
            double Compression=1.-Ratio;
            if(!Metrics.IsEmpty())
            {
                // Principal compression can coexist with extension at
                // constant area. Resolve both directions in F^T F, including
                // off-diagonal shear, then add only the anisotropic part.
                // A rigid transform or uniform scale adds no fold here.
                // Regional blink strain reference, PMID 32207543.
                const auto& M=Metrics[J];
                const FVector U=E*M.InvLength, V=(H-E*M.Projection)*M.InvHeight;
                const double A=U.SizeSquared(), B=V.SizeSquared(), Shear=U|V;
                const double Split=FMath::Sqrt(.25*(A-B)*(A-B)+Shear*Shear);
                const double Principal=.5*(1.-.5*(A+B)+Split);
                const double Fold=FMath::Clamp(FMath::Min(.5*Split,Principal)-.002,0.,.24);
                Compression+=M.Gain*Fold;
            }
            const float S=FMath::Clamp(float(Compression/.24),-1.f,1.f);
            Value[Point[F.A]]+=S; Value[Point[F.B]]+=S; Value[Point[F.C]]+=S;
        }
        for(int32 I=0;I<N;++I)Value[I]*=FaceWeight[I];
        // Blender shares the mean per vertex over three one-ring passes.
        for(int32 Pass=0;Pass<3;++Pass)
        {
            FMemory::Memcpy(Scratch.GetData(),Value.GetData(),N*sizeof(float));
            for(const auto& Edge:Edges)
            {
                Scratch[Edge.X]+=Value[Edge.Y];
                Scratch[Edge.Y]+=Value[Edge.X];
            }
            for(int32 I=0;I<N;++I)Value[I]=Scratch[I]*BlurWeight[I];
        }
        for(int32 I=0;I<UV.Num();++I)UV[I].X=Value[Point[I]];
    }
};
