#pragma once
#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
#include <algorithm>
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "OrraNightDrape.h"
#include "OrraStrandMesh.h"
#include "GameFramework/Actor.h"

// Night Turn uses four Geometry Nodes populations on two hidden cages,
// plus individually simulated free curves and the feathered hairline.
// The original cage slots retain full vertex IDs for the facial performance.
struct FOrraFibres
{
    static constexpr int32 FixedRoots=526+2*320; // forehead and both temple banks
    static constexpr int32 LoosePaths=FOrraNightDrape::FreeCount+FixedRoots;
    struct FPath
    {
        // NG03. Generated paths encode the 16-bit Blender Hair Info value
        // in R (low) and G (high). B identifies the ramp or solid flyaway.
        // Free paths and hairline roots keep their own explicit RGB dye.
        uint8 Count,R,G,B,Tier,Wide,Close,Loose;
    };
    struct FKnot
    {
        int32 Source[4];
        float Weight[4],Radius;
        FVector3f Sample(const FVector3f* Cage) const
        {
            return Cage[Source[0]]*Weight[0]+Cage[Source[1]]*Weight[1]
                  +Cage[Source[2]]*Weight[2]+Cage[Source[3]]*Weight[3];
        }
    };
    static_assert(sizeof(FPath)==8 && sizeof(FKnot)==36);

    struct FSource
    {
        TArray<uint8> Visible;
        TArray<FPath> Paths;
        TArray<FKnot> Knots;
        bool Read(FMemoryReader& In,int32 Size)
        {
            int32 Curves=0,Nodes=0;
            In<<Curves<<Nodes;
            if(In.IsError() || Curves<1 || Curves>64000 || Nodes<1 || Nodes>2250000 ||
               In.TotalSize()-In.Tell()<8LL*Curves+36LL*Nodes)return false;
            Paths.SetNumUninitialized(Curves);
            In.Serialize(Paths.GetData(),8LL*Curves);
            int32 N=0;
            for(const auto& P:Paths)
            {
                if(P.Count<3 || P.Count>96 || P.Tier>2 || !P.Close || !P.Wide)return false;
                N+=P.Count;
            }
            if(N!=Nodes)return false;
            Knots.SetNumUninitialized(Nodes);
            In.Serialize(Knots.GetData(),36LL*Nodes);
            for(const auto& K:Knots)
            {
                if(!(K.Radius>=0.f && K.Radius<.012f))return false;
                float Sum=0.f;
                for(int32 J=0;J<4;++J)
                {
                    if(uint32(K.Source[J])>=uint32(Size) || !(FMath::Abs(K.Weight[J])<1.5f))return false;
                    Sum+=K.Weight[J];
                }
                if(FMath::Abs(Sum-1.f)>.00001f)return false;
            }
            return !In.IsError();
        }
    };
    struct FInput
    {
        FSource Source[3];
        TArray<FVector3f> Loose;
        bool Read(FMemoryReader& In)
        {
            constexpr int32 Counts[]={180487,416322};
            for(int32 L=0;L<2;++L)
            {
                auto& Visible=Source[L].Visible;
                Visible.SetNumUninitialized(Counts[L]);
                In.Serialize(Visible.GetData(),Counts[L]);
                if(In.IsError())return false;
            }
            TBitArray<> Shades(false,65536);
            int32 Ramps=0,Flyaways=0;
            for(int32 L=0;L<2;++L)
            {
                if(!Source[L].Read(In,Counts[L]))return false;
                for(const FPath& Path:Source[L].Paths)
                {
                    if(Path.Loose>1 || Path.B!=255-Path.Loose)return false;
                    if(Path.Loose){++Flyaways;continue;}
                    Shades[int32(Path.R)+(int32(Path.G)<<8)]=true;
                    ++Ramps;
                }
            }
            const int32 Unique=Shades.CountSetBits();
            if(Ramps!=81415 || Flyaways!=11227 || Unique<30000)return false;
            UE_LOG(LogTemp,Display,TEXT("ORRA GROOM NG03 %d ramp %d coordinates %d flyaways"),Ramps,Unique,Flyaways);
            int32 Size=0;
            In<<Size;
            if(Size!=FOrraNightDrape::FreeCount*FOrraNightDrape::FreeWidth+FixedRoots*9 || In.TotalSize()-In.Tell()<12LL*Size)return false;
            Loose.SetNumUninitialized(Size);
            In.Serialize(Loose.GetData(),12LL*Size);
            for(const auto& V:Loose)if(V.ContainsNaN() || V.SizeSquared()>40000.f)return false;
            if(!Source[2].Read(In,Size) || !In.AtEnd() || In.IsError())return false;
            if(Source[2].Paths.Num()!=LoosePaths)return false;
            // A reordered free/anchored prefix would put the contact solver
            // onto wholly unrelated strands even with the right byte count.
            for(int32 I=0;I<Source[2].Paths.Num();++I)
            {
                const auto& P=Source[2].Paths[I];
                if(P.B>=254 || P.Tier!=0 || P.Count!=(I<FOrraNightDrape::FreeCount?FOrraNightDrape::FreeWidth:9))return false;
            }
            return true;
        }
    };

    // Each carrier is evaluated once. Neighbouring strands can cross the
    // same section at different depths, including negative flyaway weights.
    struct FCarrier { int32 Layer,Vertex,Output; FVector3f Rest; };
    TArray<FCarrier> Moving;
    TArray<FVector3f> Positions;
    struct FBuffer
    {
        int32 Slot=INDEX_NONE;
        TArray<FVector> P,N;
        TArray<FProcMeshTangent> T;
        void Resize(int32 Count)
        {
            P.SetNumUninitialized(Count);
            N.SetNumUninitialized(Count);
            T.SetNum(Count);
        }
        void Upload(UProceduralMeshComponent* Mesh) const
        {
            if(Slot!=INDEX_NONE)Mesh->UpdateMeshSection(Slot,P,N,{},{},T);
        }
    };
    struct FOriginal
    {
        int32 Layer,Vertex;
        FVector P,N,T;
    };
    // Small triangular filaments in the original cast retain their own
    // vertex colour and radius. Move only their active triangles to a new
    // slot instead of uploading a 416k vertex pinned crown every frame.
    TArray<FOriginal> Originals;
    FBuffer OriginalBuffer;
    int32 OriginalSlots[2]={INDEX_NONE,INDEX_NONE};
    TArray<uint32> ProjectionIndices[2];
    static bool Active(const FOrraNightDrape& Night,int32 Layer,int32 Vertex)
    {
        return (Layer!=2 || Vertex<FOrraNightDrape::FreeCount*FOrraNightDrape::FreeWidth) && Night.Moving(Layer,Vertex);
    }
    void Extract(UProceduralMeshComponent* Mesh,int32 Slot,int32 Layer,const TArray<uint8>& Mask,
                 const FOrraNightDrape& Night,FProcMeshSection& Output)
    {
        OriginalSlots[Layer]=Slot;
        auto& Source=*Mesh->GetProcMeshSection(Slot);
        auto& Id=Source.ProcIndexBuffer;
        TArray<int32> Taken;
        Taken.Init(INDEX_NONE,Mask.Num());
        int32 End=0;
        for(int32 I=0;I+2<Id.Num();I+=3)
        {
            if(!Mask[Id[I]])continue;
            if(!Night.Moving(Layer,Id[I]) && !Night.Moving(Layer,Id[I+1]) && !Night.Moving(Layer,Id[I+2]))
            {
                for(int32 J=0;J<3;++J)Id[End++]=Id[I+J];
                continue;
            }
            for(int32 J=0;J<3;++J)
            {
                const int32 K=Id[I+J];
                auto& Copy=Taken[K];
                if(Copy==INDEX_NONE)
                {
                    const auto& V=Source.ProcVertexBuffer[K];
                    Copy=Output.ProcVertexBuffer.Add(V);
                    Output.SectionLocalBox+=V.Position;
                    Originals.Add({Layer,K,V.Position,V.Normal,V.Tangent.TangentX});
                }
                Output.ProcIndexBuffer.Add(Copy);
            }
        }
        Id.SetNum(End,EAllowShrinking::No);
    }

    void CheckFilamentWidths(UProceduralMeshComponent* Mesh) const
    {
        const FProcMeshSection* Layers[]={Mesh->GetProcMeshSection(OriginalSlots[0]),
                                         Mesh->GetProcMeshSection(OriginalSlots[1])};
        int32 Rows=0,Facial=0,Errors=0;
        double Low=1.,High=0.;
        for(const auto* Layer:Layers)
        {
            for(const auto& V:Layer->ProcVertexBuffer)
            {
                if(V.UV2.X==1.)
                {
                    ++Facial;
                    if(V.UV1!=FVector2D::ZeroVector)++Errors;
                }
                else if(V.UV1.Y==1.)
                {
                    ++Rows;
                    if(V.UV2.X!=2. || !(V.UV1.X>0.))++Errors;
                    Low=FMath::Min(Low,V.UV1.X);
                    High=FMath::Max(High,V.UV1.X);
                }
            }
        }
        const auto& Copies=Mesh->GetProcMeshSection(OriginalBuffer.Slot)->ProcVertexBuffer;
        if(Copies.Num()!=Originals.Num())++Errors;
        else for(int32 I=0;I<Originals.Num();++I)
        {
            const auto& O=Originals[I];
            const auto& Source=Layers[O.Layer]->ProcVertexBuffer[O.Vertex];
            if(Copies[I].UV1.Y!=1. || Copies[I].UV1!=Source.UV1 || Copies[I].UV2.X!=2.)++Errors;
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA GROOM NL01 UV1 %d rows, %d moving copies, %d facial, %.7f..%.7f cm, %d mismatches"),
            Rows,Copies.Num(),Facial,Low,High,Errors);
    }

    struct FWidthReadback
    {
        int32 Rings=0,Adaptive=0,Tips=0,Errors=0;
        double Low=1.,High=0.;
    };
    uint8 WidthsChecked=0;
    UOrraStrandMesh* Tubes=nullptr;
    struct FBatch
    {
        int32 Slot=INDEX_NONE;
        struct FCurve
        {
            FPath Path;
            int32 First,Start;
            FVector3f Right;
            bool FreeOrRoot;
        };
        TArray<FCurve> Curves;
        TArray<FKnot> Knots;
        // Each ring addresses a quarter step in its parent path. The knot
        // table and projected guide order are independent of tessellation.
        TArray<uint16> Station;
        int32 Rings=0,FlyawayBends=0,Adaptive=0;

        // Uniform Catmull-Rom in segment-local coordinates. Repeat the
        // terminal controls, and share the derivative on both sides of a knot.
        struct FArc
        {
            FVector3f U,V,W;
            FArc(FVector3f A,FVector3f B,FVector3f C,FVector3f D)
            {
                U=.5f*(C-A);
                const FVector3f End=.5f*(D-B),Delta=C-B;
                V=3.f*Delta-2.f*U-End;
                W=U+End-2.f*Delta;
            }
            FVector3f Position(float S) const { return S*(U+S*(V+S*W)); }
            FVector3f Derivative(float S) const { return U+S*(2.f*V+3.f*S*W); }
        };
        static bool Misses(FVector3f Chord,FVector3f Sample)
        {
            // Perpendicular error is invariant under a rigid head turn.
            // A 0.18 mm miss is roughly 0.4 px at the Strands delivery lens.
            const float S=FMath::Clamp((Sample|Chord)/FMath::Max(1.e-12f,Chord.SizeSquared()),0.f,1.f);
            return (Sample-S*Chord).SizeSquared()>.018f*.018f;
        }
        static float GaugeAt(const FKnot* K,uint16 Sample)
        {
            const int32 J=Sample/4;
            return Sample%4 ? FMath::Lerp(K[J].Radius,K[J+1].Radius,.25f*(Sample%4)) : K[J].Radius;
        }

        void Add(const FPath& Path,const FKnot* K,const TArray<int32>& Map,const FVector3f* Cage,bool FreeOrRoot)
        {
            const int32 Start=Knots.Num();
            FVector3f Control[96];
            for(int32 J=0;J<Path.Count;++J)Control[J]=K[J].Sample(Cage);
            const auto Tangent=(Control[1]-Control[0]).GetSafeNormal();
            FVector3f X,Y;
            Tangent.FindBestAxisVectors(X,Y);
            const float Angle=2.39996323f*(Start%65536);
            Curves.Add({Path,Start,Rings,X*FMath::Cos(Angle)+Y*FMath::Sin(Angle),FreeOrRoot});
            for(int32 J=0;J<Path.Count;++J)
            {
                auto& Point=Knots.Add_GetRef(K[J]);
                for(auto& I:Point.Source)I=Map[I];
                Station.Add(4*J);
                if(FreeOrRoot || J+1==Path.Count)continue; // authored POLY
                const auto& A=Control[FMath::Max(J-1,0)];
                const auto& B=Control[J];
                const auto& C=Control[J+1];
                const auto& D=Control[FMath::Min(J+2,int32(Path.Count)-1)];
                // Retain every original midpoint. A reversing bend can have
                // zero midpoint error, so also test both quarter stations.
                const bool Mid=J && J+2<Path.Count && (B+C-A-D).SizeSquared()>.288f*.288f;
                if(Mid && Path.Loose)++FlyawayBends;
                const FArc Arc(A,B,C,D);
                const FVector3f Q=Arc.Position(.25f),M=Arc.Position(.5f),R=Arc.Position(.75f);
                if(!Mid && !Misses(C-B,M) && !Misses(C-B,Q) && !Misses(C-B,R))continue;
                if(Misses(M,Q)){Station.Add(4*J+1);++Adaptive;}
                Station.Add(4*J+2);
                if(!Mid)++Adaptive;
                if(Misses(C-B-M,R-M)){Station.Add(4*J+3);++Adaptive;}
            }
            Rings=Station.Num();
        }
        TSharedRef<FOrraStrandFrame,ESPMode::ThreadSafe> Shape(const FVector3f* Source,bool ResetHistory=true) const
        {
            auto Frame=MakeShared<FOrraStrandFrame,ESPMode::ThreadSafe>();
            Frame->ResetHistory=ResetHistory;
            Frame->Points.SetNumUninitialized(3*Rings);
            Frame->Axes.SetNumUninitialized(3*Rings);
            TArray<FBox3f> Boxes;
            Boxes.Init(FBox3f(ForceInit),(Curves.Num()+31)/32);
            // Parallel transport from the pinned tangent every frame.
            // Rebuilding from the posed curve avoids temporal twist drift
            // and preserves the azimuth of each triangular cross section.
            ParallelFor(Boxes.Num(),[this,Source,&Frame,&Boxes](int32 Block)
            {
                FBox3f Bounds(ForceInit);
                auto* Points=Frame->Points.GetData();
                auto* Axes=Frame->Axes.GetData();
                FVector3f Control[96];
                for(int32 Index=Block*32;Index<FMath::Min(Curves.Num(),Block*32+32);++Index)
                {
                    const auto& C=Curves[Index];
                    const FKnot* K=Knots.GetData()+C.First;
                    // A triangular cross section projects to 3*sqrt(3)/pi
                    // radii on average. Match the original round fibre width.
                    constexpr float Native=1.20919958f;
                    constexpr float Gauge=Native;
                    for(int32 J=0;J<C.Path.Count;++J)Control[J]=K[J].Sample(Source);
                    FVector3f Right=C.Right;
                    FVector3f Prev=(Control[1]-Control[0]).GetSafeNormal(1.e-12f,FVector3f::UpVector);
                    const int32 End=Index+1<Curves.Num()?Curves[Index+1].Start:Rings;
                    const int32 Last=C.Path.Count-1;
                    for(int32 Ring=C.Start;Ring<End;++Ring)
                    {
                        const uint16 Param=Station[Ring];
                        const int32 J=Param/4;
                        const float Radius=GaugeAt(K,Param)*Gauge;
                        FVector3f Centre=Control[J];
                        const auto& Before=Control[FMath::Max(0,J-1)];
                        const auto& After=Control[FMath::Min(J+1,Last)];
                        FVector3f Along;
                        if(C.FreeOrRoot)
                            Along=(Centre-Before).GetSafeNormal()+(After-Centre).GetSafeNormal();
                        else if(Param%4)
                        {
                            const FArc Arc(Before,Centre,After,Control[FMath::Min(J+2,Last)]);
                            const float T0=.25f*(Param%4);
                            Centre+=Arc.Position(T0);
                            Along=Arc.Derivative(T0);
                        }
                        else Along=After-Before;
                        Along=Along.GetSafeNormal(1.e-12f,Prev);
                        const auto Bisect=Prev+Along;
                        const float Div=Bisect.SizeSquared();
                        if(Div>.0001f)Right-=Bisect*((2.f*(Right|Bisect))/Div);
                        Right=(Right-Along*(Right|Along)).GetSafeNormal();
                        if(Right.IsNearlyZero())
                        {
                            FVector3f Other;
                            Along.FindBestAxisVectors(Right,Other);
                        }
                        const FVector3f Up=Along^Right;
                        Prev=Along;
                        const FVector3f A=-.5f*Right,B=.8660254f*Up;
                        const FVector3f Dir[]={Right,A+B,A-B};
                        const FPackedNormal Tangent(Along);
                        for(int32 L=0;L<3;++L)
                        {
                            const int32 I=Ring*3+L;
                            Points[I]=Centre+Radius*Dir[L];
                            Bounds+=Points[I];
                            Axes[I].Along=Tangent;
                            Axes[I].Out=Dir[L];
                            Axes[I].Out.Vector.W=127;
                        }
                    }
                }
                Boxes[Block]=Bounds;
            });
            for(const auto& Box:Boxes)Frame->Bounds+=Box;
            return Frame;
        }
        void Build(UOrraStrandMesh* Mesh,const FVector3f* Cage)
        {
            if(!Rings)return;
            auto Indices=MakeShared<TArray<uint32>,ESPMode::ThreadSafe>();
            FOrraStrandSection Data{{},Indices,Shape(Cage)};
            Data.Rings.Reserve(Rings);
            Indices->Reserve(18*(Rings-Curves.Num()));
            for(int32 I=0;I<Curves.Num();++I)
            {
                const auto& C=Curves[I];
                const int32 End=I+1<Curves.Num()?Curves[I+1].Start:Rings;
                for(int32 J=C.Start;J<End;++J)
                {
                    const float U=float(Station[J])/(4*(C.Path.Count-1));
                    const float Width=2.f*GaugeAt(Knots.GetData()+C.First,Station[J]);
                    Data.Rings.Add({U,Width,FColor(C.Path.R,C.Path.G,C.Path.B,0)});
                    if(J+1<End)for(uint32 K=0;K<3;++K)
                    {
                        const uint32 A=3*J+K,B=3*J+(K+1)%3;
                        Indices->Append({A,A+3,B,B,A+3,B+3});
                    }
                }
            }
            Slot=Mesh->Sections.Add(MoveTemp(Data));
        }

        void ReadWidths(const UOrraStrandMesh* Mesh,FWidthReadback& Stats) const
        {
            if(Slot==INDEX_NONE)return;
            const auto& Data=Mesh->Sections[Slot];
            const auto& Vertex=Data.Rings;
            if(Vertex.Num()!=Rings || Data.Frame->Points.Num()!=3*Rings || Data.Frame->Axes.Num()!=3*Rings){++Stats.Errors;return;}
            Stats.Adaptive+=Adaptive;
            for(int32 I=0;I<Curves.Num();++I)
            {
                const auto& C=Curves[I];
                const int32 End=I+1<Curves.Num()?Curves[I+1].Start:Rings;
                const auto* K=Knots.GetData()+C.First;
                for(int32 J=C.Start;J<End;++J)
                {
                    const double W=Vertex[J].Width;
                    ++Stats.Rings;
                    Stats.Low=FMath::Min(Stats.Low,W);
                    Stats.High=FMath::Max(Stats.High,W);
                    if(J+1==End && W<2.*K[0].Radius)++Stats.Tips;
                    if(!FMath::IsNearlyEqual(W,2.*GaugeAt(K,Station[J]),1.e-8) ||
                       Vertex[J].Dye!=FColor(C.Path.R,C.Path.G,C.Path.B,0) ||
                       Vertex[J].U!=float(Station[J])/(4*(C.Path.Count-1)))++Stats.Errors;
                }
            }
        }
    };
    // The ellipsoids handle the bulk of the hair during integration. For
    // individual temple hairs, follow nell_rain_hair.contact on the *posed*
    // complexion after clumping. Refit the tree without changing topology.
    // All coordinates and tolerances below are in cm, in head space.
    struct FSkin
    {
        struct FTri { int32 A,B,C; FVector Centre; };
        struct FBranch
        {
            FBox Box{ForceInit};
            int32 First=0,End=0,Left=INDEX_NONE,Right=INDEX_NONE;
        };
        TArray<FTri> Tris;
        TArray<FBranch> Tree;
        TArray<int32> Mapping;
        int32 Slot=INDEX_NONE;

        int32 Split(int32 First,int32 End)
        {
            const int32 K=Tree.AddDefaulted();
            Tree[K].First=First; Tree[K].End=End;
            if(End-First>8)
            {
                FBox Box(ForceInit);
                for(int32 I=First;I<End;++I)Box+=Tris[I].Centre;
                const FVector Span=Box.GetSize();
                int32 Axis=Span.X>Span.Y?0:1;
                if(Span.Z>Span[Axis])Axis=2;
                const int32 Mid=(First+End)/2;
                auto* T=Tris.GetData();
                std::nth_element(T+First,T+Mid,T+End,[Axis](const FTri& A,const FTri& B)
                {return A.Centre[Axis]<B.Centre[Axis];});
                const int32 L=Split(First,Mid),R=Split(Mid,End);
                Tree[K].Left=L; Tree[K].Right=R;
            }
            return K;
        }
        void Bind(UProceduralMeshComponent* Mesh,int32 SkinSlot)
        {
            Slot=SkinSlot;
            const auto& S=*Mesh->GetProcMeshSection(Slot);
            const auto& V=S.ProcVertexBuffer;
            const auto& T=S.ProcIndexBuffer;
            for(int32 I=0;I+2<T.Num();I+=3)
            {
                const int32 A=T[I],B=T[I+1],C=T[I+2];
                const auto& X=V[A].Position;
                const auto& Y=V[B].Position;
                const auto& Z=V[C].Position;
                if(X.Z<139 && Y.Z<139 && Z.Z<139)continue;
                Tris.Add({A,B,C,(X+Y+Z)/3.});
            }
            if(Tris.Num())Split(0,Tris.Num());
        }
        using FVertices=TArray<FProcMeshVertex>;
        void Refit(const FVertices& V)
        {
            for(int32 K=Tree.Num()-1;K>=0;--K)
            {
                auto& B=Tree[K];
                if(B.Left!=INDEX_NONE)
                    B.Box=Tree[B.Left].Box+Tree[B.Right].Box;
                else
                {
                    B.Box.Init();
                    for(int32 I=B.First;I<B.End;++I)
                    {
                        const auto& T=Tris[I];
                        B.Box+=V[T.A].Position; B.Box+=V[T.B].Position; B.Box+=V[T.C].Position;
                    }
                }
            }
        }
        void Near(const FVertices& V,int32 K,const FVector& P,double& Best,FVector& Point,FVector& Normal) const
        {
            const auto& B=Tree[K];
            if(B.Left!=INDEX_NONE)
            {
                const double L=Tree[B.Left].Box.ComputeSquaredDistanceToPoint(P);
                const double R=Tree[B.Right].Box.ComputeSquaredDistanceToPoint(P);
                if(FMath::Min(L,R)<Best)Near(V,L<R?B.Left:B.Right,P,Best,Point,Normal);
                if(FMath::Max(L,R)<Best)Near(V,L<R?B.Right:B.Left,P,Best,Point,Normal);
                return;
            }
            for(int32 I=B.First;I<B.End;++I)
            {
                const auto& T=Tris[I];
                const FVector A=V[T.A].Position,C=V[T.C].Position,D=V[T.B].Position;
                FVector N=(C-A)^(D-A);
                if(N.SizeSquared()<1.e-18)continue;
                const FVector Q=FMath::ClosestPointOnTriangleToPoint(P,A,C,D);
                const double Dist=(Q-P).SizeSquared();
                if(Dist>=Best)continue;
                Best=Dist; Point=Q;
                if((N|V[T.A].Normal)<0.)N=-N;
                Normal=N.GetSafeNormal(1.e-20);
            }
        }
        void Contact(UProceduralMeshComponent* Mesh,const FOrraNightDrape& Night,TArray<FVector3f>& P)
        {
            if(Tree.IsEmpty() || Mapping.Num()!=FOrraNightDrape::FreeCount*FOrraNightDrape::FreeWidth)return;
            const auto& V=Mesh->GetProcMeshSection(Slot)->ProcVertexBuffer;
            Refit(V);
            ParallelFor(FOrraNightDrape::FreeCount,[&](int32 I)
            {
                const auto& G=Night.Chains[Night.FirstFree+I];
                const int32* Row=Mapping.GetData()+I*FOrraNightDrape::FreeWidth;
                // Free guide samples may be omitted by the display tiers.
                for(int32 J=G.pin-1;J<G.end;++J)if(Row[J]==INDEX_NONE)return;
                FVector A(P[Row[G.pin-1]]);
                for(int32 J=G.pin;J<G.end;++J)
                {
                    const double Length=100.*G.pt[J].ds;
                    FVector Edge=(FVector(P[Row[J]])-A).GetSafeNormal(1.e-18)*Length;
                    const FVector Tip=A+Edge;
                    if(Tip.Z>151.8-9.9 && FMath::Abs(Tip.Y)<8.7)
                    {
                        const double Arc=Night.Family[I*FOrraNightDrape::FreeWidth+J].Arc;
                        const double Release=FMath::Clamp((Arc-.011)/.032,0.,1.);
                        double Best=1.4*1.4;
                        FVector Q=Tip,N=FVector::ZeroVector;
                        if(Release>0)Near(V,0,Tip,Best,Q,N);
                        if(Best<1.4*1.4)
                        {
                            const double Dot=Edge|N,Remaining=((Q-A)|N)+.039;
                            const double Height=FMath::Min(.985*Length,Dot+Release*(Remaining-Dot));
                            if(Height>Dot)
                            {
                                FVector Tangent=Edge-Dot*N;
                                if(!Tangent.Normalize(1.e-18))
                                {
                                    FVector Other;
                                    N.FindBestAxisVectors(Tangent,Other);
                                }
                                Edge=Height*N+FMath::Sqrt(FMath::Max(0.,Length*Length-Height*Height))*Tangent;
                            }
                        }
                    }
                    A+=Edge;
                    P[Row[J]]=FVector3f(A);
                }
            });
        }
    } Skin;
    FBatch Pinned,Coverage,Detail;
    // Rigid sections follow the head without a second upload. Every mobile
    // strand updates from its own current control points at all distances.
    FBatch InnerStatic[2],InnerMoving[2];
    void Install(UProceduralMeshComponent* Mesh,UMaterialInterface* Surface,FInput& Input,
                 int32 DrapeSlot,int32 CrownSlot,const FOrraNightDrape& Night,int32 SkinSlot)
    {
        Skin.Bind(Mesh,SkinSlot);
        FProcMeshSection Filaments;
        for(int32 L=0;L<3;++L)
        {
            FSource& Src=Input.Source[L];
            const int32 Slot=L==0?DrapeSlot:CrownSlot;
            TArray<FVector3f> Rest;
            if(L==2)Rest=MoveTemp(Input.Loose);
            else
            {
                if(FParse::Param(FCommandLine::Get(),TEXT("YardProjection")))
                    ProjectionIndices[L]=Mesh->GetProcMeshSection(Slot)->ProcIndexBuffer;
                Extract(Mesh,Slot,L,Src.Visible,Night,Filaments);
                const auto& Original=Mesh->GetProcMeshSection(Slot)->ProcVertexBuffer;
                Rest.Reserve(Original.Num());
                for(const auto& V:Original)Rest.Add(FVector3f(V.Position));
            }
            TArray<int32> Map;
            Map.Init(INDEX_NONE,Rest.Num());
            int32 Offset=0;
            for(const auto& Path:Src.Paths)
            {
                const auto* K=Src.Knots.GetData()+Offset;
                Offset+=Path.Count;
                // Keep every authored knot and every inner fibre at all distances.
                bool Moves=false;
                for(int32 J=0;J<Path.Count;++J)for(int32 I:K[J].Source)
                {
                    if(Map[I]==INDEX_NONE)
                    {
                        Map[I]=Positions.Add(Rest[I]);
                        if(Active(Night,L,I))Moving.Add({L,I,Map[I],Rest[I]});
                    }
                    Moves|=Active(Night,L,I);
                }
                FBatch& B=Path.Tier==2 ? (Moves?InnerMoving[L]:InnerStatic[L]) :
                    !Moves ? Pinned : Path.Tier==0 ? Coverage : Detail;
                B.Add(Path,K,Map,Rest.GetData(),L==2);
            }
            if(L==2)
            {
                // Loose also contains fixed hairline knots after the free guides.
                // Only the guide prefix has rows in the contact solver.
                const int32 GuideKnots=FOrraNightDrape::FreeCount*FOrraNightDrape::FreeWidth;
                check(Map.Num()>=GuideKnots);
                Map.SetNum(GuideKnots,EAllowShrinking::No);
                Skin.Mapping=MoveTemp(Map);
            }
            Src=FSource{};
        }
        OriginalBuffer.Slot=Mesh->GetNumSections();
        Mesh->SetMaterial(OriginalBuffer.Slot,Surface);
        Mesh->SetProcMeshSection(OriginalBuffer.Slot,Filaments);
        OriginalBuffer.Resize(Originals.Num());
        for(int32 I=0;I<Originals.Num();++I)
            OriginalBuffer.T[I]=Filaments.ProcVertexBuffer[I].Tangent;
        Tubes=NewObject<UOrraStrandMesh>(Mesh->GetOwner());
        Tubes->SetMobility(EComponentMobility::Movable);
        Tubes->SetupAttachment(Mesh);
        Tubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tubes->SetGenerateOverlapEvents(false);
        Tubes->SetCastShadow(Mesh->CastShadow);
        Tubes->SetMaterial(0,Surface);
        Pinned.Build(Tubes,Positions.GetData());
        Coverage.Build(Tubes,Positions.GetData());
        Detail.Build(Tubes,Positions.GetData());
        int32 Rendered=0;
        for(int32 L=0;L<2;++L)
            for(FBatch* Layer:{&InnerStatic[L],&InnerMoving[L]})
            {
                if(!Layer->Rings)continue;
                Layer->Build(Tubes,Positions.GetData());
                Rendered+=Layer->Curves.Num();
            }
        Tubes->RegisterComponent();
        UE_LOG(LogTemp,Display,TEXT("ORRA PORTRAIT HAIR enabled %d inner curves, %d total at full density"),
            Rendered,Rendered+Pinned.Curves.Num()+Coverage.Curves.Num()+Detail.Curves.Num());
        int32 Bends=Pinned.FlyawayBends+Coverage.FlyawayBends+Detail.FlyawayBends;
        for(int32 L=0;L<2;++L)Bends+=InnerStatic[L].FlyawayBends+InnerMoving[L].FlyawayBends;
        UE_LOG(LogTemp,Display,TEXT("ORRA GROOM %d flyaway spline midpoints"),Bends);
        UE_LOG(LogTemp,Display,TEXT("ORRA FIBRES %d fixed / %d active / %d close curves, %d rings, %d carrier points, %d original moving vertices"),
            Pinned.Curves.Num(),Coverage.Curves.Num(),Detail.Curves.Num(),
            Pinned.Rings+Coverage.Rings+Detail.Rings,Moving.Num(),Originals.Num());
    }
    void Pose(UProceduralMeshComponent* Mesh,const FOrraNightDrape& Night,bool ResetHistory)
    {
        if(!Night.Ready)return;
        for(int32 I=0;I<Moving.Num();++I)
        {
            const auto& V=Moving[I];
            Positions[V.Output]=V.Rest+FVector3f(Night.Offset(V.Layer,V.Vertex));
        }
        Skin.Contact(Mesh,Night,Positions);
        for(int32 I=0;I<Originals.Num();++I)
        {
            const auto& V=Originals[I];
            const auto Q=Night.Turn(V.Layer,V.Vertex);
            OriginalBuffer.P[I]=V.P+Night.Offset(V.Layer,V.Vertex);
            OriginalBuffer.N[I]=Q.RotateVector(V.N);
            OriginalBuffer.T[I].TangentX=Q.RotateVector(V.T);
        }
        OriginalBuffer.Upload(Mesh);
        for(FBatch* Layer:{&Coverage,&Detail,&InnerMoving[0],&InnerMoving[1]})
        {
            if(!Layer->Rings)continue;
            Tubes->Submit(Layer->Slot,Layer->Shape(Positions.GetData(),ResetHistory));
        }
        Tubes->FinishFrame();
        if(!WidthsChecked && FParse::Param(FCommandLine::Get(),TEXT("YardFilm")))
        {
            CheckFilamentWidths(Mesh);
            WidthsChecked=1;
            FWidthReadback Stats;
            Pinned.ReadWidths(Tubes,Stats);
            Coverage.ReadWidths(Tubes,Stats);
            Detail.ReadWidths(Tubes,Stats);
            for(int32 L=0;L<2;++L)
            {
                InnerStatic[L].ReadWidths(Tubes,Stats);
                InnerMoving[L].ReadWidths(Tubes,Stats);
            }
            UE_LOG(LogTemp,Display,TEXT("ORRA GROOM UV1 %d rings, %d adaptive, %d tapered tips, %.7f..%.7f cm, %d mismatches"),
                Stats.Rings,Stats.Adaptive,Stats.Tips,Stats.Low,Stats.High,Stats.Errors);
        }
    }
};
