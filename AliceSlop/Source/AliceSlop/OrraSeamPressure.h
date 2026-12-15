#pragma once
// Measure opening and compression across Blender's existing folds. Keep
// UVs, silhouettes, trim, braid and body animation unchanged. All samples
// are indexed by source corner, including UV seam duplicates.
struct FOrraSeamPressure
{
    struct FEdge
    {
        int32 From,To;
        float Inverse, X, Y;
    };
    TArray<FEdge> Edges;
    void Fit(const FProcMeshSection& Section,bool Sleeve)
    {
        const auto& V=Section.ProcVertexBuffer;
        const auto& Indices=Section.ProcIndexBuffer;
        for(int I=0;I<Indices.Num();I+=3)
        {
            for(int K=0;K<3;++K)
            {
                const int32 A=Indices[I+K],B=Indices[I+(K+1)%3];
                const auto& Rest=V[A];
                const double H=Rest.Position.Z;
                const double Mask=Sleeve?
                    FMath::Max(1.-FMath::SmoothStep(2.,10.,FMath::Abs(H-107.7)),
                               .66*(1.-FMath::SmoothStep(1.,7.,FMath::Abs(H-127.)))):
                    1.-FMath::SmoothStep(2.,9.,FMath::Abs(H-103.));
                if(Mask<=0.)continue;
                const FVector D=V[B].Position-Rest.Position;
                const double L=D.Size();
                if(L<.18 || L>3.)continue;
                const FVector Relief=Rest.Normal-V[B].Normal;
                const double Bend=Relief.Size();
                if(Bend<.02 || Bend>.64)continue;
                const FVector T=Rest.Tangent.TangentX;
                const FVector Side=Rest.Normal^T;
                Edges.Add({A,B,float(1./L),float(Mask*(T|Relief)),float(Mask*(Side|Relief))});
            }
        }
    }
    void Apply(const TArray<FVector>& P,TArray<FVector>& N,TArray<FProcMeshTangent>& T) const
    {
        for(const FEdge& E:Edges)
        {
            const double Shortening=1.-FVector::Dist(P[E.From],P[E.To])*E.Inverse;
            if(FMath::Abs(Shortening)<.002)continue;
            const double Gain=.48*FMath::Clamp(Shortening,-.15,.17);
            FVector& Normal=N[E.From];
            FVector& Thread=T[E.From].TangentX;
            Normal=(Normal+Gain*(Thread*E.X+(Normal^Thread)*E.Y)).GetSafeNormal();
            Thread=(Thread-Normal*(Thread|Normal)).GetSafeNormal();
        }
    }
};
