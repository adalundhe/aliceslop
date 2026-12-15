#pragma once

#include "OrraNightSurface.h"

// Art/export_nell_membrane.py, in fitted head coordinates (cm).
// Call on the procedural result only, immediately before Night->Pose.
// The recorded branch already carries the whole evaluated modifier stack.
struct FOrraMembrane
{
    struct FPoint
    {
        int32 Id;
        FVector3f BindPosition, Anchor;
        int32 Chord[4];     // lateral +/- and vertical +/- in material space
        float Length[4];
        float Mobility, Thickness, Furrow;
        int32 Border;
    };
    struct FTriangle { int32 A,B,C; float RestArea; };
    struct FEdge { int32 A,B; };
    static_assert(sizeof(FPoint)==76 && sizeof(FTriangle)==16 && sizeof(FEdge)==8);

    int32 Count=0;
    TArray<FPoint> Points;
    TArray<FTriangle> Triangles;
    TArray<int32> Begin,Links,Mobile,BorderRows;
    TArray<float> FaceWeight,BlurWeight,Strain,Temp;
    TArray<FVector3f> Neutral,BaseResult,P,Target,Work,Scratch;
    float PeakMm=0.f;

    bool Bind(const FOrraNightSurface& Night)
    {
        if(Count || (Night.Count!=95735 && Night.Count!=68793) ||
           Night.Index.Num()!=Night.Count || Night.Neutral.Num()!=Night.Count ||
           Night.Rest.Num()!=Night.Count)return false;
        const bool Lip=Night.Count==68793;
        TArray<uint8> Raw;
        if(!FOrraNightSurface::Fetch(TEXT("Orra/nell_membrane.orra"),Raw))return false;
        FMemoryReader In(Raw);
        int32 Magic=0,First=0,Second=0,End=0;
        In<<Magic<<First<<Second<<End;
        if(In.IsError() || Magic!=0x31304D4E || First!=16 || Second<=First+16 ||
           End!=Raw.Num() || Second>End-16)return false;
        In.Seek(Lip?Second:First);
        int32 N=0,F=0,E=0;
        In<<Count<<N<<F<<E;
        if(In.IsError() || Count!=Night.Count || N<1 || N>Count || F<1 || F>3*N ||
           E<1 || E>4*N || In.Tell()+76LL*N+16LL*F+8LL*E!=(Lip?End:Second))return false;
        TArray<FEdge> Edges;
        Points.SetNumUninitialized(N);
        Triangles.SetNumUninitialized(F);
        Edges.SetNumUninitialized(E);
        In.Serialize(Points.GetData(),76LL*N);
        In.Serialize(Triangles.GetData(),16LL*F);
        In.Serialize(Edges.GetData(),8LL*E);
        if(In.IsError())return false;

        // NP01 groups animated and static rows separately. NM01 references
        // actual vertex IDs, including at both sides of the lip boundary.
        TArray<int32> Row;
        Row.Init(INDEX_NONE,Count);
        for(int32 I=0;I<Count;++I)
        {
            const int32 Id=Night.Index[I];
            if(!Row.IsValidIndex(Id) || Row[Id]!=INDEX_NONE)return false;
            Row[Id]=I;
        }
        Neutral.SetNumUninitialized(N);
        int32 Last=-1,Pairs=0;
        for(int32 I=0;I<N;++I)
        {
            FPoint& V=Points[I];
            if(V.Id<=Last || V.Id>=Count || V.BindPosition.ContainsNaN() || V.Anchor.ContainsNaN() ||
               !V.BindPosition.Equals(Night.Rest[Row[V.Id]],.00015f) ||
               !(V.Mobility>=0 && V.Mobility<=1 && V.Thickness>0 && V.Thickness<.5f) ||
               !(FMath::Abs(V.Furrow)<.05f) || V.Border<-1 || V.Border>=95735)return false;
            for(int K=0;K<4;++K)
                if(!Points.IsValidIndex(V.Chord[K]) || !(V.Length[K]>=0 && V.Length[K]<2.f))return false;
            if(V.Border>=0){BorderRows.Add(V.Border); ++Pairs;}
            if(V.Mobility>0)Mobile.Add(I);
            Last=V.Id;
            Neutral[I]=Night.Neutral[Row[V.Id]];
            V.Anchor.Z-=150.f; // preserve submillimetre excursions in float
        }
        if(Pairs!=(Lip?1554:0) || Mobile.IsEmpty())return false;
        FaceWeight.Init(0.f,N);
        for(const FTriangle& T:Triangles)
        {
            if(!Points.IsValidIndex(T.A) || !Points.IsValidIndex(T.B) ||
               !Points.IsValidIndex(T.C) || !(T.RestArea>=0 && T.RestArea<10.f))return false;
            FaceWeight[T.A]++; FaceWeight[T.B]++; FaceWeight[T.C]++;
        }
        for(float& W:FaceWeight)W=1.f/FMath::Max(W,1.f);
        // Geometry Nodes blurs on mesh edges, not on the longer material
        // chords. Coincident skin layers have distinct neighbourhoods.
        Begin.Init(0,N+1);
        for(const FEdge& Link:Edges)
        {
            if(!Points.IsValidIndex(Link.A) || !Points.IsValidIndex(Link.B) || Link.A==Link.B)return false;
            Begin[Link.A+1]++; Begin[Link.B+1]++;
        }
        BlurWeight.SetNumUninitialized(N);
        for(int32 I=0;I<N;++I)
        {
            BlurWeight[I]=1.f/(Begin[I+1]+1.f);
            Begin[I+1]+=Begin[I];
        }
        TArray<int32> Cursor=Begin;
        Links.SetNumUninitialized(2*E);
        for(const FEdge& Link:Edges)
        {
            Links[Cursor[Link.A]++]=Link.B;
            Links[Cursor[Link.B]++]=Link.A;
        }
        P.SetNumUninitialized(N); Target.SetNumUninitialized(N);
        Work.SetNumUninitialized(N); Scratch.SetNumUninitialized(N);
        Strain.SetNumUninitialized(N); Temp.SetNumUninitialized(N);
        for(int32 I=0;I<N;++I)P[I]=Points[I].Anchor;
        Solve();
        BaseResult=P;
        UE_LOG(LogTemp,Display,TEXT("ORRA MEMBRANE NM01 %d vertices, %d mobile, %d triangles, %d shared lip points"),
            Count,Mobile.Num(),F,Pairs);
        return true;
    }

    template<class T>
    void Blur(const TArray<T>& Src,TArray<T>& Dst) const
    {
        for(int32 I=0;I<Points.Num();++I)
        {
            T V=Src[I];
            for(int32 J=Begin[I];J<Begin[I+1];++J)V+=Src[Links[J]];
            Dst[I]=V*BlurWeight[I];
        }
    }

    // Area on the posed mesh. Smooth normals start with Blender's
    // corner-angle weighting, not a triangle count or rest-space axis.
    void Measure(bool AfterSlide)
    {
        FMemory::Memzero(Work.GetData(),Work.Num()*sizeof(FVector3f));
        FMemory::Memzero(Strain.GetData(),Strain.Num()*sizeof(float));
        for(const FTriangle& T:Triangles)
        {
            const FVector3f U=P[T.B]-P[T.A],V=P[T.C]-P[T.A],Cross=U^V;
            const float Twice=Cross.Size(),Area=.5f*Twice;
            float D=0;
            if(AfterSlide)
                D=T.RestArea>0.f?FMath::Clamp((1.f-Area/T.RestArea)/.24f,-1.f,1.f):1.f;
            else if(T.RestArea>1.e-5f && Area>0.f)
                D=FMath::Clamp(T.RestArea/Area-1.f,-.25f,.29f);
            Strain[T.A]+=D; Strain[T.B]+=D; Strain[T.C]+=D;
            if(Twice<=1.e-12f)continue;
            const FVector3f Axis=Cross/Twice;
            const float A=FMath::Atan2(Twice,U|V);
            const float B=FMath::Atan2(Twice,U|(U-V));
            Work[T.A]+=Axis*A;
            Work[T.B]+=Axis*B;
            Work[T.C]+=Axis*FMath::Max(0.f,float(UE_PI)-A-B);
        }
        for(int32 I=0;I<Points.Num();++I)
        {
            Work[I]=Work[I].GetSafeNormal(1.e-16f);
            Strain[I]*=FaceWeight[I];
        }
    }

    void Solve()
    {
        // nell_membrane.solver: conserve local volume, blur twice before
        // and twice after thickness. Mobility is applied after the blur.
        Measure(false);
        Blur(Work,Scratch); Blur(Scratch,Work);
        for(int32 I=0;I<Points.Num();++I)Work[I]*=Strain[I]*Points[I].Thickness;
        Blur(Work,Scratch); Blur(Scratch,Work);
        for(int32 I=0;I<Points.Num();++I)
        {
            P[I]+=Work[I]*Points[I].Mobility;
            Target[I]=P[I];
        }
        FMemory::Memzero(Work.GetData(),Work.Num()*sizeof(FVector3f));
        for(int Pass=0;Pass<5;++Pass)
        {
            for(int32 I:Mobile)
            {
                const auto& V=Points[I];
                FVector3f Force=FVector3f::ZeroVector;
                for(int K=0;K<4;++K)
                {
                    const FVector3f Chord=P[I]-P[V.Chord[K]];
                    const float Length=Chord.Size();
                    if(Length>1.e-8f)
                        Force+=Chord*FMath::Clamp(V.Length[K]/Length-1.f,-.38f,.38f);
                }
                Work[I]=Force*.192f+(Target[I]-P[I])*.205f;
            }
            Blur(Work,Scratch);
            for(int32 I:Mobile)P[I]+=Scratch[I]*Points[I].Mobility;
        }
        if(Count==68793)
        {
            // nell_labial.relief reads the three-pass post-solve strain.
            // Furrow includes the authored furrow gain in centimetres.
            Measure(true);
            Blur(Strain,Temp); Blur(Temp,Strain); Blur(Strain,Temp);
            for(int32 I=0;I<Points.Num();++I)
                P[I]+=Work[I]*(Points[I].Furrow*(1.f+.64f*Temp[I]));
        }
    }

    void Pose(TArray<FVector>& Surface,const TArray<FVector>* Complexion=nullptr)
    {
        check(Surface.Num()==Count && BaseResult.Num()==Points.Num());
        // Neutral already contains the source's solved bind. Reapply only
        // the delta between two solutions, with no history or double shift.
        for(int32 I=0;I<Points.Num();++I)
            P[I]=Points[I].Anchor+FVector3f(Surface[Points[I].Id]-FVector(Neutral[I]));
        Solve();
        float MaxSquared=0;
        int32 Seam=0;
        check(!Complexion || Complexion->Num()==BorderRows.Num());
        for(int32 I=0;I<Points.Num();++I)
        {
            const auto& V=Points[I];
            FVector& X=Surface[V.Id];
            if(V.Border>=0 && Complexion)
                X=(*Complexion)[Seam++];
            else if(V.Mobility>0 || V.Furrow!=0)
            {
                const FVector3f D=P[I]-BaseResult[I];
                MaxSquared=FMath::Max(MaxSquared,(D-FVector3f(X-FVector(Neutral[I]))).SizeSquared());
                X=FVector(Neutral[I])+FVector(D);
            }
        }
        PeakMm=10.f*FMath::Sqrt(MaxSquared);
    }
};
