#pragma once
#include "CoreMinimal.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "OrraNightCervical.h"
#include "OrraNightCurve.h"

// Geometry evaluated in Blender before the body armature. Rows are in
// fitted head coordinates, so the live cervical chain only acts once.
// The whole face has one clock, including the lashes and both corneas.
struct FOrraNightSurface
{
    int32 Count=0, Moving=0;
    TArray<int32> Index;
    TArray<FVector3f> Rest, Neutral;
    TArray<int16> Fixed, Samples;
    // A transported chart direction per corner. Seams and custom split
    // tangents are part of the binding, even at a shared position.
    struct FPlane { int32 A,B,C; FVector2f TA,TB,TC; };
    struct FSurfaceFrame
    {
        FVector3f Area,Along;
        void Add(const FVector3f& Face,const FVector3f& U,const FVector3f& V,FVector2f Coeff)
        {
            Area+=Face;
            Along+=U*Coeff.X+V*Coeff.Y;
        }
        bool Axes(FVector3f& X,FVector3f& Y,FVector3f& Z) const
        {
            Z=Area.GetSafeNormal(1.e-18f);
            Y=(Z^Along).GetSafeNormal(1.e-18f);
            if(Y.SizeSquared()<.5f)return false;
            X=Y^Z;
            return true;
        }
    };
    struct FLocalFrame { FVector3f N,T; };
    TArray<FPlane> Planes;
    TArray<FSurfaceFrame> Surface;
    TArray<FLocalFrame> Local;
    TArray<FVector3f> Normal, Tangent;
    TArray<uint8> Flip;
    bool Read(FMemoryReader& In,int32 Expected,int32 Frames=192)
    {
        int32 StaticRows=0;
        In<<Count<<Moving<<StaticRows;
        if(In.IsError() || Count!=Expected || Frames<1 || Moving<0 || Moving>Count || StaticRows<0 ||
            StaticRows>Count-Moving || StaticRows+Moving<1)return false;
        const int32 N=Moving+StaticRows;
        const int64 SamplesCount=int64(Frames)*Moving;
        if(SamplesCount>MAX_int32/3 || In.TotalSize()-In.Tell()<16LL*N+6LL*(StaticRows+SamplesCount))return false;
        Index.SetNumUninitialized(N); Rest.SetNumUninitialized(N);
        In.Serialize(Index.GetData(),4LL*N);
        In.Serialize(Rest.GetData(),12LL*N);
        Fixed.SetNumUninitialized(3*StaticRows);Samples.SetNumUninitialized(3*int32(SamplesCount));
        if(StaticRows)In.Serialize(Fixed.GetData(),6LL*StaticRows);
        if(Moving)In.Serialize(Samples.GetData(),6LL*SamplesCount);
        return !In.IsError();
    }

    // Night's normal maps use the Rest chart. Accumulate per split vertex
    // (never by position), keeping opposite UV windings apart at transitions.
    // A collapsed pole falls back to the existing stable bind frame.
    static void FitPortraitTangents(FProcMeshSection& Mesh)
    {
        struct FChart
        {
            FVector3f U[2];
            float Weight[2];
        };
        auto& Vertices=Mesh.ProcVertexBuffer;
        const auto& Tri=Mesh.ProcIndexBuffer;
        TArray<FChart> Chart;
        Chart.SetNumZeroed(Vertices.Num());
        for(int K=0;K+2<Tri.Num();K+=3)
        {
            const auto& A=Vertices[Tri[K]];
            const auto& B=Vertices[Tri[K+1]];
            const auto& C=Vertices[Tri[K+2]];
            const FVector2D S=B.UV0-A.UV0,T=C.UV0-A.UV0;
            const double D=S.X*T.Y-S.Y*T.X;
            if(!FMath::IsFinite(D) || FMath::Abs(D)<1.e-14 ||
               D*D<1.e-12*S.SizeSquared()*T.SizeSquared())continue;
            const FVector AB=B.Position-A.Position,AC=C.Position-A.Position;
            const FVector Basis=AB^AC;
            if(Basis.SizeSquared()<1.e-18)continue;
            // Direction only. Removing |det| before normalizing avoids
            // enormous derivatives in the small triangles around the iris.
            const FVector U=((AB*T.Y-AC*S.Y)*(D<0.?-1.:1.)).GetSafeNormal(1.e-28);
            if(U.IsNearlyZero())continue;
            auto Accumulate=[&](int I,const FVector& Edge1,const FVector& Edge2)
            {
                const FVector& N=Vertices[I].Normal;
                const FVector Along=(U-N*(N|U)).GetSafeNormal(1.e-16);
                if(Along.IsNearlyZero())return;
                const int Sign=((Basis|N)*D<0.)?1:0;
                const float Angle=float(FMath::Atan2(Basis.Size(),Edge1|Edge2));
                Chart[I].U[Sign]+=FVector3f(Along)*Angle;
                Chart[I].Weight[Sign]+=Angle;
            };
            const FVector BC=C.Position-B.Position;
            Accumulate(Tri[K],AB,AC);
            Accumulate(Tri[K+1],BC,-AB);
            Accumulate(Tri[K+2],-AC,-BC);
        }
        for(int I=0;I<Vertices.Num();++I)
        {
            const auto& Frame=Chart[I];
            const int Sign=Frame.Weight[1]>Frame.Weight[0]?1:0;
            const FVector3f U=Frame.U[Sign].GetSafeNormal(1.e-12f);
            if(!U.IsNearlyZero())Vertices[I].Tangent=FProcMeshTangent(FVector(U),Sign==1);
        }
    }

    bool Match(const FProcMeshSection& Mesh)
    {
        if(Mesh.ProcVertexBuffer.Num()!=Count)return false;
        // Reverse map excludes moving hair in the brow material.
        TArray<int32> Row;
        Row.Init(INDEX_NONE,Count);
        const int32 N=Index.Num();
        Surface.SetNumZeroed(N);
        Local.SetNumZeroed(N);
        Normal.Reserve(N); Tangent.Reserve(N); Flip.Reserve(N);
        for(int I=0;I<N;++I)
        {
            const int V=Index[I];
            if(!Row.IsValidIndex(V) || Row[V]!=INDEX_NONE)return false;
            Row[V]=I;
            const auto& B=Mesh.ProcVertexBuffer[V];
            if(!B.Position.Equals(FVector(Rest[I]),.00015))return false;
            const FVector3f Axis=FVector3f(B.Normal).GetSafeNormal(1.e-12f,FVector3f::UpVector);
            FVector3f Direction(B.Tangent.TangentX);
            Direction-=Axis*(Axis|Direction);
            if(!Direction.Normalize())
            {
                FVector3f Other;
                Axis.FindBestAxisVectors(Direction,Other);
            }
            Normal.Add(Axis);
            Tangent.Add(Direction);
            Flip.Add(B.Tangent.bFlipTangentY);
        }
        const auto& Tri=Mesh.ProcIndexBuffer;
        Planes.Reserve(Tri.Num()/3);
        for(int K=0;K+2<Tri.Num();K+=3)
        {
            const int A=Row[Tri[K]], B=Row[Tri[K+1]], C=Row[Tri[K+2]];
            if(A<0||B<0||C<0)continue;
            const FVector3f U=Rest[B]-Rest[A],V=Rest[C]-Rest[A],Basis=U^V;
            const float Size=Basis.Size();
            if(Size<1.e-9f)continue;
            // Dual edge basis times twice the triangle area. Resolve the
            // authored tangent here so even a collapsed UV chart at an eye
            // pole needs no division by its texture-space determinant.
            const FVector3f Z=Basis/Size,DU=V^Z,DV=Z^U;
            auto BindCorner=[&](int I)
            {
                const FVector2f Coeff(DU|Tangent[I],DV|Tangent[I]);
                Surface[I].Add(Basis,U,V,Coeff);
                return Coeff;
            };
            Planes.Add({A,B,C,BindCorner(A),BindCorner(B),BindCorner(C)});
        }
        for(int I=0;I<N;++I)
        {
            FVector3f X,Y,Z;
            if(!Surface[I].Axes(X,Y,Z))continue;
            const auto& Axis=Normal[I];
            const auto& Direction=Tangent[I];
            Local[I]={{X|Axis,Y|Axis,Z|Axis},{X|Direction,Y|Direction,Z|Direction}};
        }
        return true;
    }

    // Rebase before evaluating untracked gameplay controls, including rows
    // outside their masks. Otherwise an interrupted gesture accumulates.
    void ResetPoints(TArray<FVector>& Points) const
    {
        for(int I=0;I<Index.Num();++I)Points[Index[I]]=FVector(Neutral[I]);
    }
    static FVector Decode(const int16* Value)
    {
        return FVector(Value[0],Value[1],Value[2])*.0005;
    }
    void Pose(float Frame,float Weight,TArray<FVector>& Points,
              TArray<FVector>& Normals,TArray<FProcMeshTangent>& Tangents,
              const FVector& Cushion=FVector::ZeroVector)
    {
        if(Weight>0.f)
        {
            const FOrraNightCurve Curve(double(Frame)-97.,192);
            for(int I=0;I<Index.Num();++I)
            {
                FVector& P=Points[Index[I]];
                FVector Target(Rest[I]);
                if(I<Moving)
                {
                    Target+=Curve.Read([&](int K){return Decode(Samples.GetData()+3*(K*Moving+I));});
                }
                else Target+=Decode(Fixed.GetData()+3*(I-Moving));
                P=FMath::Lerp(P,Target,double(Weight));
            }
        }

        // Evaluate the same spatial field on both sides of the lip seam.
        // Fade below the orbital margin and over the nasal bridge.
        if(!Cushion.IsNearlyZero(.00001))
        {
            for(int I=0;I<Index.Num();++I)
            {
                const FVector3f& P=Rest[I];
                if(P.Z<146.5f || P.Z>153.6f || P.X<3.7f)continue;
                const float Lateral=FMath::Abs(P.Y);
                const float Cheek=FMath::SmoothStep(1.8f,3.9f,Lateral)*
                    (1.f-FMath::SmoothStep(4.8f,7.2f,Lateral))*
                    (1.f-FMath::SmoothStep(.65f,2.6f,FMath::Abs(P.Z-151.f)));
                const float Mouth=.38f*(1.f-FMath::SmoothStep(.85f,1.94f,Lateral))*
                    (1.f-FMath::SmoothStep(.61f,1.85f,FMath::Abs(P.Z-149.05f)));
                Points[Index[I]]+=Cushion*(FMath::SmoothStep(3.7f,6.25f,P.X)*(Cheek+Mouth));
            }
        }
        // Rebuild from the final blended surface. The two axes retain
        // rotation about the normal as well as bending across the fold.
        FMemory::Memzero(Surface.GetData(),Surface.Num()*sizeof(FSurfaceFrame));
        for(const FPlane& Tri:Planes)
        {
            const FVector& P=Points[Index[Tri.A]];
            const FVector3f EdgeB(Points[Index[Tri.B]]-P),EdgeC(Points[Index[Tri.C]]-P);
            const FVector3f Basis=EdgeB^EdgeC;
            Surface[Tri.A].Add(Basis,EdgeB,EdgeC,Tri.TA);
            Surface[Tri.B].Add(Basis,EdgeB,EdgeC,Tri.TB);
            Surface[Tri.C].Add(Basis,EdgeB,EdgeC,Tri.TC);
        }
        for(int I=0;I<Index.Num();++I)
        {
            const auto& Bind=Local[I];
            FVector3f X,Y,Z;
            const int V=Index[I];
            // The projected frame may rotate, but its chart winding is fixed
            // even through a near-closed eyelid or compressed lip corner.
            Tangents[V].bFlipTangentY=Flip[I]!=0;
            if(Bind.N.SizeSquared()>.5f && Surface[I].Axes(X,Y,Z))
            {
                // Posed frame times inverse bind frame. A static vertex
                // keeps the authored normal, including its smoothing bias.
                Normals[V]=FVector(X*Bind.N.X+Y*Bind.N.Y+Z*Bind.N.Z);
                Tangents[V].TangentX=FVector(X*Bind.T.X+Y*Bind.T.Y+Z*Bind.T.Z);
            }
            else
            {
                Normals[V]=FVector(Normal[I]);
                Tangents[V].TangentX=FVector(Tangent[I]);
            }
        }
    }

    static bool Fetch(const TCHAR* Name,TArray<uint8>& Raw)
    {
        TArray<uint8> Data;
        if(!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/Name)) ||
            Data.Num()<5)return false;
        int32 Size=0;
        FMemory::Memcpy(&Size,Data.GetData(),4);
        if(Size<16 || Size>400000000)return false;
        Raw.SetNumUninitialized(Size);
        if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Size,Data.GetData()+4,Data.Num()-4))return false;
        return true;
    }
    // Art/export_yard_neck.py. neck, cervical.06 down to cervical.01,
    // then the rigid head. The source uses exact increments of 1/512.
    struct FNeckRow { uint16 W[8]; };
    TArray<FNeckRow> NeckRows;
    TArray<FVector3f> Restore;
    TArray<float> MandibleSupport;
    bool HasNeck() const { return !NeckRows.IsEmpty(); }

    template<class TStrip>
    bool BindNeck(TStrip& Strip,const FProcMeshSection& Section)
    {
        TArray<uint8> Bytes;
        if(!Fetch(TEXT("Orra/nell_neck.orra"),Bytes))return false;
        FMemoryReader Data(Bytes);
        int32 Magic=0,Rows=0,Width=0,Unit=0;
        Data<<Magic<<Rows<<Width<<Unit;
        static_assert(sizeof(FNeckRow)==16);
        if(Data.IsError() || Magic!=0x3130434e || Rows!=Count || Rows!=Index.Num() ||
           Width!=8 || Unit!=512 || Bytes.Num()!=16+28*Rows)return false;
        TArray<FVector3f> Bind;
        Bind.SetNumUninitialized(Rows);
        Data.Serialize(Bind.GetData(),12LL*Rows);
        TArray<FNeckRow> Weights;
        Weights.SetNumUninitialized(Rows);
        Data.Serialize(Weights.GetData(),16LL*Rows);
        if(Data.IsError() || !Data.AtEnd())return false;
        // NP01 has a moving/static permutation. NC01 is always in mesh
        // vertex order. Reject the whole correction before touching the
        // analytic strip if even one row addresses a different bind.
        int32 Support[8]{};
        for(int32 I=0;I<Rows;++I)
        {
            const int32 V=Index[I];
            if(Bind[V].ContainsNaN() || !Rest[I].Equals(Bind[V],.00015f))return false;
            int32 Sum=0;
            for(int J=0;J<8;++J)
            {
                Sum+=Weights[V].W[J];
                Support[J]+=Weights[V].W[J]>0;
            }
            if(Sum!=512)return false;
        }
        for(int N:Support)if(!N)return false;
        int32 Retired=0;
        const int32 Previous=Strip.Neck.Num();
        for(const auto& V:Strip.Neck)Retired+=Weights[V.Index].W[7]==512;
        TArray<uint8> Offsets;
        if(!Fetch(TEXT("Orra/nell_cervical.orra"),Offsets) || Offsets.Num()!=8+12*Rows)return false;
        FMemoryReader BindReader(Offsets);
        int32 Code=0, Num=0;
        BindReader<<Code<<Num;
        if(Code!=0x3230434e || Num!=Rows)return false;
        Restore.SetNumUninitialized(Rows);
        BindReader.Serialize(Restore.GetData(),12LL*Rows);
        if(BindReader.IsError())return false;
        for(auto& V:Restore)if(V.ContainsNaN())return false;
        UE_LOG(LogTemp,Display,TEXT("ORRA CERVICAL NC02 %d bind offsets"),Rows);
        NeckRows=MoveTemp(Weights);
        MandibleSupport.SetNumZeroed(Rows);
        Strip.Neck.Reset();
        for(int32 I=0;I<Rows;++I)
        {
            if(NeckRows[I].W[7]==512)continue;
            const auto& V=Section.ProcVertexBuffer[I];
            // The submental plane is tethered to the jaw. Follow the
            // underside back towards the ramus, tapering into the throat.
            // This field lives on the bind surface, never on posed XYZ.
            const float Lateral=FMath::Max(0.f,FMath::Abs(Bind[I].Y)-1.5f);
            MandibleSupport[I]=.93f*FMath::SmoothStep(2.1f,6.9f,Bind[I].X+.5f*Lateral)*
                FMath::SmoothStep(141.7f,144.9f,Bind[I].Z-.4f*Lateral);
            Strip.Neck.Add({V.Position,V.Normal,V.Tangent.TangentX,I,1.f-NeckRows[I].W[7]/512.f});
        }
        const int32 Active=Strip.Neck.Num();
        UE_LOG(LogTemp,Display,TEXT("ORRA NECK fitted %d rows, %d flexible, %d head-only, %d analytic-only, %d newly recruited, 7 segments"),
            Rows,Active,Rows-Active,Retired,Active-Previous+Retired);
        return true;
    }

    template<class TChain>
    void WarpNeck(const TChain& Chain,int32 IndexInMesh,const FVector& Root,const FVector& Offset,
                  FVector& Point,FQuat& Q) const
    {
        // Reconstruct each bone's local skin transform around the measured
        // centre line. Endpoint offsets already carry chest and skull, so
        // add only the bend relative to the chord between those endpoints.
        // Blend rigid motions as dual quaternions to preserve throat volume.
        const auto& Row=NeckRows[IndexInMesh];
        const double Captured=Chain.RecordedWeight;
        const double Support=MandibleSupport[IndexInMesh];
        Point+=FVector(Restore[IndexInMesh])*(Captured+(1.-Captured)*Support);
        FQuat Real(0.,0.,0.,double(Row.W[7])),Dual(0.,0.,0.,0.);
        for(int I=0;I<7;++I)
        {
            if(!Row.W[I])continue;
            const double U=I/8.;
            const FVector Bend=Chain.Centres[I]-Chain.Centres[8]*U;
            // Skin[0] is fixed to the ribs. Segment I rotates about
            // centre I with the orientation at the end of that bone. Map
            // each rest centre to its own point on the posed chord before
            // adding curvature. Rotating just the rest bend incorrectly
            // swings every vertebra about the low collar.
            FQuat Spin=Chain.Skin[I+1];
            FVector Shift=Offset*(1.-U)+Chain.Rest[8]*U+Chain.Skin[0].RotateVector(Bend)
                -Spin.RotateVector(Chain.Rest[I]);
            if(Support>0. && Captured<1.)
            {
                // Use the relaxed cervical pose under the mandible. Keep
                // facial movement already present in Point and the same
                // eight NC01 weights. Only the free neck bend is damped.
                const auto& Base=OrraNightCervical::Listening[0];
                const FVector SupportShift=Base.Spin[I].RotateVector(Root)+Base.Shift[I]-Root;
                Spin=FQuat::FastLerp(Spin,Base.Spin[I],Support).GetNormalized();
                Shift=FMath::Lerp(Shift,SupportShift,Support);
            }
            if(Captured>0.)
            {
                // NC02 restores coordinates that NP01 had removed. Convert
                // source transforms to the same local pivot as the live rig.
                const auto& Recorded=Chain.Recorded;
                const FVector Target=Recorded.Spin[I].RotateVector(Root)+Recorded.Shift[I]-Root;
                Spin=FQuat::Slerp(Spin,Recorded.Spin[I],Captured);
                Shift=FMath::Lerp(Shift,Target,Captured);
            }
            const FQuat Weighted=Spin*(Spin.W<0.?-double(Row.W[I]):double(Row.W[I]));
            Real+=Weighted;
            Dual+=FQuat(Shift.X,Shift.Y,Shift.Z,0.)*Weighted;
        }
        const double Inv=FMath::InvSqrt(FMath::Max(Real.SizeSquared(),1.e-16));
        Q=Real*Inv;
        // The factor 1/2 in the dual and the 2 in its decoded translation
        // cancel. Projection onto Real changes only the discarded scalar.
        const FQuat D=(Dual*Inv)*Q.Inverse();
        Point=Root+Q.RotateVector(Point-Root)+FVector(D.X,D.Y,D.Z);
    }

    template<class TFlex>
    static bool Attach(UProceduralMeshComponent* Mesh,TFlex& Flex)
    {
        TArray<uint8> Raw,Static;
        if(!Fetch(TEXT("Orra/nell_performance.orra"),Raw) ||
           !Fetch(TEXT("Orra/nell_neutral.orra"),Static))return false;
        FMemoryReader Base(Static);
        int32 Tag=0,Start=0,Length=0,Parts=0;
        Base<<Tag<<Start<<Length<<Parts;
        if(Tag!=0x3130504E || Start!=0 || Length!=1 || Parts!=5)return false;
        FMemoryReader In(Raw);
        int32 Id=0,First=0,Frames=0,Sections=0;
        In<<Id<<First<<Frames<<Sections;
        if(Id!=0x3130504E || First!=97 || Frames!=192 || Sections!=5)return false;
        constexpr int Sizes[]={95735,68793,180487,4242,23647};
        TSharedPtr<FOrraNightSurface> Part[5];
        int32 Slot[5],Total=0;
        for(int K=0;K<5;++K)
        {
            Part[K]=MakeShared<FOrraNightSurface>();
            if(!Part[K]->Read(In,Sizes[K]))return false;
            FOrraNightSurface Sculpt;
            if(!Sculpt.Read(Base,Sizes[K]) || Sculpt.Moving || Sculpt.Index.Num()!=Part[K]->Index.Num())return false;
            Slot[K]=INDEX_NONE;
            for(int I=0;I<Mesh->GetNumSections();++I)
            {
                auto* Section=Mesh->GetProcMeshSection(I);
                if(!Section || Section->ProcVertexBuffer.Num()!=Sizes[K])continue;
                // Complexion, Vermilion and Cornea are the three Rest-UV
                // sections. Leave chestnut fibres and dental sections alone.
                if(K==0 || K==1 || K==4)FitPortraitTangents(*Section);
                if(!Part[K]->Match(*Section))return false;
                Slot[K]=I;
                break;
            }
            if(Slot[K]==INDEX_NONE)return false;
            TArray<int32> Lookup;
            Lookup.Init(INDEX_NONE,Sizes[K]);
            for(int I=0;I<Sculpt.Index.Num();++I)
            {
                if(!Lookup.IsValidIndex(Sculpt.Index[I]))return false;
                Lookup[Sculpt.Index[I]]=I;
            }
            for(int I=0;I<Part[K]->Index.Num();++I)
            {
                const int J=Lookup[Part[K]->Index[I]];
                if(J<0 || !Sculpt.Rest[J].Equals(Part[K]->Rest[I],.00015f))return false;
                Part[K]->Neutral.Add(Sculpt.Rest[J]+FVector3f(Decode(Sculpt.Fixed.GetData()+3*J)));
            }
            Total+=Part[K]->Index.Num();
        }
        if(In.IsError() || !In.AtEnd() || Base.IsError() || !Base.AtEnd())return false;
        // Commit all five parts together. Dental geometry may have had
        // no procedural controls, in which case give it a strip here.
        bool FittedNeck=false;
        for(int K=0;K<5;++K)
        {
            auto* Strip=Flex.Strips.FindByPredicate([&](const auto& S){return S.Slot==Slot[K];});
            if(!Strip)
            {
                Strip=&Flex.Strips.AddDefaulted_GetRef();
                Strip->Slot=Slot[K];
                for(const auto& V:Mesh->GetProcMeshSection(Slot[K])->ProcVertexBuffer)
                {
                    Strip->Points.Add(V.Position); Strip->Normal.Add(V.Normal); Strip->Tangent.Add(V.Tangent);
                }
            }
            Strip->Night=MoveTemp(Part[K]);
            Strip->Night->ResetPoints(Strip->Points);
            if(K==0)
            {
                FittedNeck=Strip->Night->BindNeck(*Strip,*Mesh->GetProcMeshSection(Slot[K]));
                if(!FittedNeck)return false;
            }
            // The verified lip, dental and optical bindings in the Night
            // source are wholly head-owned. Chestnut has its own solver.
            else if(FittedNeck && K!=2)Strip->Neck.Reset();
            for(auto& C:Strip->Face.Controls)C.Rest=FVector3f(Strip->Points[C.Vertex]);
            Strip->Face.NightBind=true;
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA NIGHT fitted %d vertices across %d sections x %d frames"),Total,Sections,Frames);
        return true;
    }
};
