#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

// The evaluated Night surface carries the broad shoulder, skin glide and
// displacement at the control points. Resolve sub-edge valleys between
// those points in the same material coordinates on every pose.
struct FOrraKnuckle
{
    static constexpr int32 Rows=20215;
    static constexpr float Height=.0138f*.73f; // cm, Blender's 0.138 mm at strength .73
    static constexpr float Limit=.018f; // UV1.y = inward displacement / this physical depth
    static constexpr float Radius[6]={.20f,.226f,.184f,.13f,.155f,.147f};
    struct FFields
    {
        float D[6],W[6]; // signed distance (mm) and amplitude, nell_digit_folds.py
        float Pattern() const
        {
            float Sum=0;
            for(int32 J=0;J<6;++J)
            {
                const float Q=D[J]/Radius[J];
                Sum+=W[J]/(1.f+Q*Q);
            }
            return Sum;
        }
        bool Crosses(const FFields& B) const
        {
            for(int32 I=0;I<6;I++)
            {
                if(FMath::Max(W[I],B.W[I])<.022f)continue;
                const float Lo=FMath::Min(D[I],B.D[I]),Hi=FMath::Max(D[I],B.D[I]);
                if(Hi>-.59f && Lo<.59f && Hi-Lo>.145f)return true;
            }
            return false;
        }
    };
    // Compare opposing strips of the actual Blender finger in posed space.
    // GloveIndex addresses the authored material row, independent of UV seams.
    static constexpr int32 Sides=40, Rings=93, Stride=Rings*Sides+19*17;
    static_assert(Rows==5*Stride);
    struct FSpan { int32 Index,A,B,Left,Right,Across; float InvA,InvB; };
    struct FDrive
    {
        float Load=0, Slide=0;
        FDrive operator+(FDrive B) const{return {Load+B.Load,Slide+B.Slide};}
        FDrive operator*(float F) const{return {Load*F,Slide*F};}
    };
    TArray<FSpan> Spans;
    static constexpr int32 Frames=169;
    TArray<int16> Compression;
    TArray<int32> SourceRow;
    float SourceStrain(int32 I, double Frame) const
    {
        const double F=FMath::Clamp(Frame,0.,double(Frames-1));
        const int32 A=FMath::FloorToInt(F),B=FMath::Min(A+1,Frames-1),R=SourceRow[I];
        return FMath::Lerp(float(Compression[Rows*A+R]),float(Compression[Rows*B+R]),float(F-A))/32767.f;
    }
    template<class TChannel>
    FVector RecoverCore(int32 I,const TChannel& Channel,int32 Frame,double Alpha) const
    {
        if(Profile[I]<=0.f)return FVector::ZeroVector;
        // The exporter cut the groove along each sample's OWN normal.
        // Interpolating first and normalizing can inject almost a whole
        // extra groove at an inside fold where the normals turn back.
        const int32 Row=Channel.Row[SourceRow[I]];
        auto Restore=[&](int32 At)
        {
            return Channel.Sample(Row,At,0.).GetSafeNormal()*
                (Height*Profile[I]*(1.f+.48f*SourceStrain(I,At)));
        };
        return Alpha>0. && Frame+1<Frames?
            FMath::Lerp(Restore(Frame),Restore(Frame+1),Alpha):Restore(Frame);
    }
    // Shared material vertices through the centres of PIP and DIP. Keep
    // the dorsal and palmar sides separate even when a fist hides one.
    TArray<int32> Probe[2];
    TArray<FDrive> Raw,Drive;
    TArray<FFields> Fields;
    struct FPair { int32 A,B; };
    TArray<FPair> Edges;
    TArray<int32> Weld;
    TArray<float> Profile,Depth,Area,RestArea;
    TArray<FVector2f> PreviousSlope;
    TArray<FVector> Gradient;
    TArray<FIntVector> Hinge;
    TArray<FVector> P,N;
    TArray<FProcMeshTangent> T;
    TArray<FVector2D> UV,SurfaceProfile;
    int32 Count=0;
    double Previous=-1.;
    bool WasSampled=false;

    // Dimensionless, symmetric about the relaxed length. No hard change of
    // derivative at a flexion threshold or a saturated load.
    static float Axial(double Ratio)
    {
        const double X=2.*(1.-Ratio)/(1.+Ratio);
        return float(X/FMath::Sqrt(.24*.24+X*X));
    }

    // D remains in the artist's material coordinates (mm). Compression
    // closes the valley and displaces its banks, opposing gradients roll
    // the centre toward the shortening strip. Lift a shallow pair of banks
    // beside each trough so that an inward fold gathers adjacent tissue.
    static float Width(float Load){return 1.f-.095f*Load;}
    static float Resolve(const FFields& F,FDrive State)
    {
        const float S=State.Load, Spread=Width(S);
        // The mesh itself stretches. Let the small folds spread a little
        // further while retaining their full branching pattern under tension.
        // NK01's 0.52 minimum amplitude replaces the old near-zero fade.
        const float Gather=(1.f+.48f*S)/Spread*(1.f+.12f*S*FMath::Max(0.f,S));
        const float BankRadius=.46f*Spread;
        const float BankWidth=.24f*Spread;
        float Sum=0.f;
        for(int32 J=0;J<6;J++)
        {
            if(F.W[J]<=0.f)continue;
            const float D=F.D[J]-.085f*State.Slide;
            const float Q=D/(Radius[J]*Spread);
            const float L=(D-BankRadius)/BankWidth, R=(D+BankRadius)/BankWidth;
            const float Banks=1.f/((1.f+L*L)*(1.f+L*L))+1.f/((1.f+R*R)*(1.f+R*R));
            // NP01 already contains the broad shoulders. Only raised tissue
            // local to a fine groove is redistributed here.
            Sum+=F.W[J]*(1.f/(1.f+Q*Q)-(.115f+.07f*S)*Banks);
        }
        // Keep a single unit crease linear. Smoothly bound coincident
        // branches above that depth with matching first and second derivatives.
        const float H=Height*Sum*Gather;
        const float Excess=FMath::Abs(H)-Height;
        if(Excess<=0.f)return H;
        // Two folds can meet on the inner hinge. Retain some depth range
        // above the single-crease shading scale at that intersection.
        const float Q=Excess/(.024f-Height);
        return FMath::Sign(H)*(Height+Excess/FMath::Sqrt(1.f+Q*Q));
    }

    template<class TBind>
    bool Bind(UProceduralMeshComponent* Mesh,int32 Slot,const TArray<TBind>& Bindings,bool Right)
    {
        static_assert(sizeof(FFields)==48);
        TArray<uint8> File;
        if(!FFileHelper::LoadFileToArray(File,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_digit_folds.orra"))) ||
            File.Num()!=4+Rows*2*48 || FMemory::Memcmp(File.GetData(),"NF01",4))return false;
        FProcMeshSection Surface=*Mesh->GetProcMeshSection(Slot);
        auto& Vertices=Surface.ProcVertexBuffer;
        auto& Indices=Surface.ProcIndexBuffer;
        Count=Vertices.Num();
        Fields.SetNumZeroed(Count);
        TArray<int32> Corner;
        Corner.Init(INDEX_NONE,Rows);
        // NP01 and NK01 must come from the same evaluated skin, including
        // split copies at UV seams. Do not infer a second load from NP01.
        TArray<uint8> Track;
        const int32 Size=Frames*Rows*sizeof(int16);
        const int32 Layout[]={2,Frames,Rows};
        if(!FFileHelper::LoadFileToArray(Track,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_glove_compression.orra"))) ||
            Track.Num()!=16+2*Size || FMemory::Memcmp(Track.GetData(),"NK01",4) ||
            FMemory::Memcmp(Track.GetData()+4,Layout,12))return false;
        Compression.SetNumUninitialized(Frames*Rows);
        FMemory::Memcpy(Compression.GetData(),Track.GetData()+16+(Right?Size:0),Size);
        SourceRow.SetNumUninitialized(Count);
        int32 Bound=0;
        for(const auto& V:Bindings)
        {
            if(!Vertices.IsValidIndex(V.Index) || V.GloveIndex<0 || V.GloveIndex>=Rows)return false;
            FMemory::Memcpy(&Fields[V.Index],File.GetData()+4+48*(V.GloveIndex+(Right?Rows:0)),48);
            for(int32 J=0;J<6;++J)
                if(!FMath::IsFinite(Fields[V.Index].D[J]) || !FMath::IsFinite(Fields[V.Index].W[J]) || Fields[V.Index].W[J]<0)return false;
            Corner[V.GloveIndex]=V.Index;
            SourceRow[V.Index]=V.GloveIndex;
            ++Bound;
        }
        if(Bound!=Count)return false;
        // Store the continuous Blender weather fields at every seam copy,
        // then subdivide them on the same edges as the underlying skin.
        TArray<uint8> Weather;
        bool HasWeather=FFileHelper::LoadFileToArray(Weather,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_hand_weather.orra")))
            && Weather.Num()==4+Rows*2*12 && !FMemory::Memcmp(Weather.GetData(),"NW01",4);
        if(HasWeather)
        {
            for(const auto& V:Bindings)
            {
                float W[3];
                FMemory::Memcpy(W,Weather.GetData()+4+12*(V.GloveIndex+(Right?Rows:0)),12);
                if(!(W[0]>0.f && W[0]<=1.f && W[1]>=0.f && W[1]<=1.f && W[2]>=0.f && W[2]<=1.f))
                { HasWeather=false;break; }
                Vertices[V.Index].UV2=FVector2D(W[0],0.);
                // HC01 amplitudes are nonnegative. Mark NW01 with a negative
                // third-channel amplitude so its shader can also accept HC01.
                Vertices[V.Index].UV3=FVector2D(W[1],-1.-W[2]);
            }
        }
        if(HasWeather)
        {
            UE_LOG(LogTemp,Display,TEXT("ORRA HAND WEATHER NW01 hand %d fitted %d rows"),Right?1:0,Rows);
        }
        else
        {
            UE_LOG(LogTemp,Error,TEXT("ORRA HAND WEATHER missing or invalid NW01"));
            return false;
        }
        // Use the evaluated frame-zero bind, including the neutral shoulder
        // and skin glide. The original mesh section can be an earlier cast.
        TArray<FVector> Rest;
        Rest.SetNumUninitialized(Count);
        Weld.SetNumUninitialized(Count);
        for(const auto& V:Bindings)
        {
            Rest[V.Index]=V.P+V.N*(Height*Fields[V.Index].Pattern()*(1.f+.48f*SourceStrain(V.Index,0.)));
            Weld[V.Index]=Corner[V.GloveIndex];
        }
        for(const auto& V:Bindings)
        {
            const int32 Id=V.GloveIndex, Row=(Id%Stride)/Sides;
            if(Row<2 || Row>=Rings-2 || Weld[V.Index]!=V.Index)continue;
            const int32 A=Corner[Id-2*Sides],B=Corner[Id+2*Sides];
            const int32 Col=(Id%Stride)%Sides, First=Id-Col;
            if(Id>=Stride && (FMath::Abs(Row-36)<=3 || FMath::Abs(Row-64)<=3) &&
               (Col==0 || Col==Sides/2))Probe[Col==0?0:1].Add(V.Index);
            const int32 Left=Corner[First+(Col+Sides-1)%Sides],RightCol=Corner[First+(Col+1)%Sides];
            if(A<0 || B<0 || Left<0 || RightCol<0)return false;
            const double LA=FVector::Distance(Rest[A],Rest[V.Index]);
            const double LB=FVector::Distance(Rest[B],Rest[V.Index]);
            if(LA>1.e-5 && LB>1.e-5)
                Spans.Add({V.Index,A,B,Left,RightCol,Corner[First+(Col+Sides/2)%Sides],float(1./LA),float(1./LB)});
        }
        if(Spans.IsEmpty() || Probe[0].Num()!=56 || Probe[1].Num()!=56)return false;
        TMap<uint64,int32> Joined;
        // A shared edge is split on both incident triangles. Decisions
        // depend on the two source samples only, even across UV seams.
        for(int32 Pass=0;Pass<3;Pass++)
        {
            TMap<uint64,int32> Midpoints;
            auto Mid=[&](int32 A,int32 B) -> int32
            {
                if(A>B)Swap(A,B);
                if(!Fields[A].Crosses(Fields[B]))return INDEX_NONE;
                uint64 Id=(uint64(A)<<32)|uint32(B);
                if(const int32* Found=Midpoints.Find(Id))return *Found;
                FFields M;
                for(int32 J=0;J<6;J++)
                {
                    M.D[J]=.5f*(Fields[A].D[J]+Fields[B].D[J]);
                    M.W[J]=.5f*(Fields[A].W[J]+Fields[B].W[J]);
                }
                Fields.Add(M);
                const auto& VA=Vertices[A]; const auto& VB=Vertices[B];
                FProcMeshVertex V=VA;
                V.Position=(VA.Position+VB.Position)*.5;
                V.Normal=(VA.Normal+VB.Normal).GetSafeNormal();
                V.UV0=(VA.UV0+VB.UV0)*.5;
                V.UV1=(VA.UV1+VB.UV1)*.5;
                V.UV2=(VA.UV2+VB.UV2)*.5;
                V.UV3=(VA.UV3+VB.UV3)*.5;
                V.Color=FColor((int(VA.Color.R)+VB.Color.R+1)/2,(int(VA.Color.G)+VB.Color.G+1)/2,
                    (int(VA.Color.B)+VB.Color.B+1)/2,(int(VA.Color.A)+VB.Color.A+1)/2);
                const int32 Index=Vertices.Add(V);
                const uint32 L=FMath::Min(Weld[A],Weld[B]),R=FMath::Max(Weld[A],Weld[B]);
                Weld.Add(Joined.FindOrAdd((uint64(L)<<32)|R,Index));
                Edges.Add({A,B});
                Midpoints.Add(Id,Index);
                return Index;
            };
            TArray<uint32> Next;
            Next.Reserve(Indices.Num()*2);
            auto Tri=[&](int32 A,int32 B,int32 C){Next.Add(A); Next.Add(B); Next.Add(C);};
            for(int32 I=0;I<Indices.Num();I+=3)
            {
                int32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
                int32 X=Mid(A,B),Y=Mid(B,C),Z=Mid(C,A);
                if(X<0 && Y<0 && Z<0){Tri(A,B,C);continue;}
                if(X>=0 && Y>=0 && Z>=0)
                { Tri(A,X,Z); Tri(X,B,Y); Tri(Z,Y,C); Tri(X,Y,Z); continue; }
                // Rotate so that AB is split and CA is intact.
                for(int32 J=0;J<2 && (X<0 || Z>=0);J++)
                { Swap(A,B);Swap(B,C);Swap(X,Y);Swap(Y,Z); }
                Tri(A,X,C);
                if(Y<0)Tri(X,B,C);
                else {Tri(X,B,Y); Tri(X,Y,C);}
            }
            Indices=MoveTemp(Next);
        }
        const int32 Total=Vertices.Num();
        Raw.SetNumZeroed(Count); Drive.SetNumZeroed(Total);
        SurfaceProfile.Reserve(Total);
        Profile.Reserve(Total);
        for(int32 I=0;I<Total;I++)
        {
            const float W=Fields[I].Pattern();
            if(!FMath::IsFinite(W) || W<0 || W>10)return false;
            Profile.Add(W);
            // Keep the artist's broad knuckle flush independent of the
            // depth and of the NW01 oil, water and grime channels.
            Vertices[I].UV2.Y=Vertices[I].UV1.Y;
            SurfaceProfile.Add(Vertices[I].UV2);
        }
        for(const auto& E:Edges)
        {
            const FVector Midpoint=(Rest[E.A]+Rest[E.B])*.5;
            Rest.Add(Midpoint);
        }
        for(int32 I=0;I<Indices.Num();I+=3)
        {
            const int32 A=Indices[I],B=Indices[I+1],C=Indices[I+2];
            if(FMath::Max3(Profile[A],Profile[B],Profile[C])>0.f)
            {
                Hinge.Emplace(A,B,C);
                RestArea.Add(float(((Rest[B]-Rest[A])^(Rest[C]-Rest[A])).Size()));
            }
        }
        Area.SetNumUninitialized(Total); Depth.Init(0.f,Total);
        PreviousSlope.SetNumZeroed(Total);
        Gradient.SetNumUninitialized(Total);
        P.SetNumUninitialized(Total); N.SetNumUninitialized(Total);
        T.SetNumUninitialized(Total); UV.SetNumUninitialized(Total);
        Mesh->SetProcMeshSection(Slot,Surface);
        UE_LOG(LogTemp,Display,TEXT("ORRA HINGE %d base + %d new vertices, %d triangles"),Count,Edges.Num(),Indices.Num()/3);
        return true;
    }

    void Pose(UProceduralMeshComponent* Mesh,int32 Slot,const TArray<FVector>& Pos,
        const TArray<FVector>& Normals,const TArray<FProcMeshTangent>& Tangents,
        const TArray<FVector2D>& Strain,double SampleTime,float Time)
    {
        const bool Evaluated=SampleTime>0.;
        const double Clock=Evaluated?SampleTime/24.:double(Time);
        const double Dt=Clock-Previous;
        const bool Cut=Previous<0. || WasSampled!=Evaluated || Dt<0. || Dt>.125;
        Previous=Clock;
        WasSampled=Evaluated;
        const float Close=Cut?1.f:float(1.-FMath::Exp(-Dt/.024));
        const float Release=Cut?1.f:float(1.-FMath::Exp(-Dt/.052));
        for(int32 I=0;I<Count;++I)
        {
            N[I]=Normals[I]; T[I]=Tangents[I]; UV[I]=Strain[I];
            // Undo only the baked core, before interpolation and before
            // measuring. NP01 includes active area gain, live FK uses the
            // neutral core. Preserve the broader Blender skin glide.
            if(Evaluated)
            {
                Raw[I]={SourceStrain(I,SampleTime),0.f};
                P[I]=Pos[I];
            }
            else
            {
                const float Load=float(Compression[SourceRow[I]])/32767.f;
                P[I]=Pos[I]+N[I]*(Height*Profile[I]*(1.f+.48f*Load));
            }
        }
        // On a tightly gathered inner hinge a single folded triangle can
        // reverse a sampled normal. Derive the outside from the opposite
        // material point on that same ring, prior to refining the edges.
        for(const FSpan& S:Spans)
        {
            const int32 I=S.Index;
            if(Profile[I]<=0.f)continue;
            const FVector Outward=(P[I]-P[S.Across]).GetSafeNormal();
            const double Alignment=N[I]|Outward;
            if(Alignment<.48)
                N[I]=FMath::Lerp(Outward,N[I],FMath::SmoothStep(-.05,.48,Alignment)).GetSafeNormal();
        }
        if(!Evaluated)for(const FSpan& S:Spans)
        {
            const float A=Axial(FVector::Distance(P[S.A],P[S.Index])*S.InvA);
            const float B=Axial(FVector::Distance(P[S.B],P[S.Index])*S.InvB);
            Raw[S.Index]={.39f*(A+B)+.22f*float(Strain[S.Index].X),.5f*(B-A)};
        }
        // Both paths pass through the same compliant surface. NP01 already
        // includes bulk glide, so use the gradient of its area driver for
        // submillimetre shear and never translate the digit itself.
        if(Evaluated)for(const FSpan& S:Spans)
            Raw[S.Index].Slide=.5f*(Raw[S.B].Load-Raw[S.A].Load);
        for(const FSpan& S:Spans)
        {
            const FDrive Aim=Raw[S.Index]*.68f+(Raw[S.Left]+Raw[S.Right])*.10f+
                (Raw[S.A]+Raw[S.B])*.06f;
            FDrive& V=Drive[S.Index];
            const float W=FMath::Lerp(Release,Close,FMath::SmoothStep(-.08f,.08f,Aim.Load-V.Load));
            V=V*(1.f-W)+Aim*W;
        }
        for(int32 I=0;I<Count;++I)
        {
            Drive[I]=Drive[Weld[I]];
            if(Profile[I]>0.f)N[I]=N[Weld[I]];
        }
        for(int32 I=Count;I<P.Num();++I)
        {
            const auto [A,B]=Edges[I-Count];
            P[I]=(P[A]+P[B])*.5;
            N[I]=(N[A]+N[B]).GetSafeNormal();
            T[I]=T[A];
            T[I].TangentX=(T[A].TangentX+T[B].TangentX).GetSafeNormal();
            UV[I]=(UV[A]+UV[B])*.5;
            Drive[I]=(Drive[A]+Drive[B])*.5f;
        }
        FMemory::Memzero(Gradient.GetData(),Gradient.Num()*sizeof(FVector));
        FMemory::Memzero(Area.GetData(),Area.Num()*sizeof(float));
        float Peak=0.f,Press=0.f,Pull=0.f,MaxDelta=0.f,MaxShift=0.f,MaxSlope=0.f;
        double Energy=0.,DeltaEnergy=0.,SlopeEnergy=0.,SlopeChange=0.,DepthError=0.;
        int32 Active=0;
        for(int32 I=0;I<P.Num();++I)
        {
            UV[I].Y=0.;
            if(Profile[I]<=0.f)continue;
            const FDrive V=Drive[I];
            const float H=Resolve(Fields[I],V);
            if(Evaluated)
            {
                const float Delta=Cut?0.f:FMath::Abs(H-Depth[I]);
                Peak=FMath::Max(Peak,H);
                Press=FMath::Max(Press,V.Load);
                Pull=FMath::Max(Pull,-V.Load);
                MaxShift=FMath::Max(MaxShift,.085f*FMath::Abs(V.Slide));
                MaxDelta=FMath::Max(MaxDelta,Delta);
                Energy+=H*H;
                DeltaEnergy+=Delta*Delta;
                ++Active;
            }
            Depth[I]=H;
            UV[I].X=V.Load;
            UV[I].Y=FMath::Max(0.f,H)/Limit;
        }
        // Differentiate on the uncarved surface before displacing vertices.
        // Sum area and gradient across copies of
        // the same vertex, and across the corresponding split seam edges.
        for(int32 K=0;K<Hinge.Num();++K)
        {
            const FIntVector& Face=Hinge[K];
            const int32 A=Face.X,B=Face.Y,C=Face.Z;
            const FVector U=P[B]-P[A],V=P[C]-P[A],Cross=U^V;
            // Regularize in units of the undeformed triangle. As the
            // inner hinge pinches shut, its signed contribution should
            // approach zero continuously on either side of a foldover.
            const double D=FMath::Sqrt(Cross.SizeSquared()+FMath::Square(.32*RestArea[K]));
            if(D<1.e-9)continue;
            const FVector Slope=((V^Cross)*(Depth[B]-Depth[A])+(Cross^U)*(Depth[C]-Depth[A]))/D;
            for(const int32 I:{Weld[A],Weld[B],Weld[C]})
            {
                Gradient[I]+=Slope;
                Area[I]+=float(D);
            }
        }
        float MaxTravel=0.f,MaxSlopeChange=0.f;
        const float Rate=Cut?0.f:float(1.-FMath::Exp(-Dt/.014));
        const float LimitStep=FMath::Max(1.e-7f,float(Dt)*12.f);
        const float RateSquared=FMath::Square(Rate/LimitStep);
        for(int32 I=0;I<P.Num();I++)
        {
            const FVector Before=P[I];
            P[I]-=N[I]*Depth[I];
            const int32 J=Weld[I];
            if(Area[J]<=1.e-8f)continue;
            FVector Offset=Gradient[J]/Area[J];
            Offset-=N[I]*(Offset|N[I]);
            Offset/=FMath::Sqrt(1.+Offset.SizeSquared()/(.85*.85));
            // Relax in the moving tangent plane. Never integrate the hand's
            // global rotation into the strain. Limit the rate when the
            // local metric is ill-conditioned at a compressed fingertip.
            FVector X=T[I].TangentX-N[I]*(T[I].TangentX|N[I]),Y;
            if(!X.Normalize())N[I].FindBestAxisVectors(X,Y);
            Y=N[I]^X;
            FVector2f Components(float(Offset|X),float(Offset|Y));
            if(!Cut)
            {
                const FVector2f Delta=Components-PreviousSlope[I];
                Components=PreviousSlope[I]+Delta*(Rate/FMath::Sqrt(
                    1.f+Delta.SizeSquared()*RateSquared));
            }
            Offset=X*Components.X+Y*Components.Y;
            // Displace the banks towards a loaded trough and draw them
            // apart on the extensor side. Carry the skin UVs with them.
            // The gradient is tangent to this pose, including through curl.
            const FVector Gather=Offset*(.006*Drive[I].Load);
            P[I]+=Gather;
            if(Evaluated)
            {
                DepthError=FMath::Max(DepthError,FMath::Abs(((Before-P[I])|N[I])-Depth[I]));
                MaxTravel=FMath::Max(MaxTravel,10.f*float(Gather.Size()));
                const float Change=Cut?0.f:(Components-PreviousSlope[I]).Size();
                SlopeChange+=Change*Change;
                MaxSlopeChange=FMath::Max(MaxSlopeChange,Change);
                const float Slope=float(Offset.Size());
                MaxSlope=FMath::Max(MaxSlope,Slope);
                SlopeEnergy+=Slope*Slope;
            }
            // Track the vector in a material basis. A reversing slope can
            // flash in the light even if its magnitude never changes.
            PreviousSlope[I]=Components;
            N[I]=(N[I]+Offset).GetSafeNormal();
            FVector& Axis=T[I].TangentX;
            Axis=(Axis-N[I]*(N[I]|Axis)).GetSafeNormal();
        }
        Mesh->UpdateMeshSection(Slot,P,N,{},UV,SurfaceProfile,{},{},T);
        if(Evaluated)
        {
            const int32 Size=FMath::Max(1,Active);
            const auto* Out=Mesh->GetProcMeshSection(Slot);
            double PublishError=0.,IntensityError=0.;
            double Load[2]={},Inward[2]={},Core[2]={},Spread[2]={};
            for(int32 K=0;K<2;++K)for(int32 I:Probe[K])
            {
                Load[K]+=Raw[I].Load/Probe[K].Num();
                Core[K]+=10.*Height*Profile[I]*(1.+.48*Raw[I].Load)/Probe[K].Num();
                Spread[K]+=Width(Drive[I].Load)/Probe[K].Num();
                Inward[K]+=10.*FMath::Max(0.f,Depth[I])/Probe[K].Num();
            }
            if(!Out || Out->ProcVertexBuffer.Num()!=P.Num())PublishError=1.;
            else for(int32 I=0;I<P.Num();++I)
            {
                const auto& V=Out->ProcVertexBuffer[I];
                PublishError=FMath::Max(PublishError,FVector::Distance(V.Position,P[I]));
                IntensityError=FMath::Max(IntensityError,FMath::Abs(V.UV1.Y-FMath::Max(0.,double(Depth[I]))/.018));
            }
            UE_LOG(LogTemp,Display,TEXT("ORRA FOLD %d triangles, peak %.6f mm, %d spans press %.6f pull %.6f sample %.6f t %.6f active %d rms_mm %.7f delta_mm %.7f rms_delta_mm %.7f shift_mm %.7f slope %.7f rms_slope %.7f slope_change %.7f depth_error_mm %.7f mesh_error_mm %.7f uv_error %.7f dorsal %.6f palmar %.6f dorsal_mm %.7f palmar_mm %.7f dorsal_core %.7f palmar_core %.7f dorsal_width %.7f palmar_width %.7f travel_mm %.7f local_change %.7f"),
                Hinge.Num(),Peak*10.f,Spans.Num(),Press,Pull,SampleTime,Time,Active,
                10.*FMath::Sqrt(Energy/Size),10.f*MaxDelta,10.*FMath::Sqrt(DeltaEnergy/Size),
                MaxShift,MaxSlope,FMath::Sqrt(SlopeEnergy/Size),FMath::Sqrt(SlopeChange/Size),
                DepthError*10.,PublishError*10.,IntensityError,Load[0],Load[1],Inward[0],Inward[1],
                Core[0],Core[1],Spread[0],Spread[1],MaxTravel,MaxSlopeChange);
        }
    }
};
