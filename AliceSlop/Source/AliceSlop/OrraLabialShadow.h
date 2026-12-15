#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// The enamel is only a few mm behind the rolling lip. At this scale the
// regular shadow map lets light through closed lips. Measure a local sky
// opening in head space after evaluating the skin. Taper the effect away
// from the opening. Nothing here can move the teeth, lip edges or jaw.
struct FOrraLabialShadow
{
    static constexpr int Columns=52,Rows=104;
    float Front[Columns][Rows];
    TArray<FColor> Source,Shade;
    TArray<int32> Teeth;
    static int Column(double Y) {return FMath::Clamp(FMath::RoundToInt(Y*10.+25.5),0,Columns-1);}
    static int Row(double Z) {return FMath::Clamp(FMath::RoundToInt((Z-149.)*24.+51.5),0,Rows-1);}

    void Apply(const TArray<FVector>& Lips,const FProcMeshSection& Bind,const TArray<FVector>& P)
    {
        if(Source.IsEmpty())
        {
            for(int I=0;I<P.Num();I++)
            {
                const auto& V=Bind.ProcVertexBuffer[I];
                Source.Add(V.Color);
                if(V.UV1.X==1. && V.Position.Z<152.)Teeth.Add(I);
            }
            Shade=Source;
            UE_LOG(LogTemp,Display,TEXT("ORRA ORAL %d dental samples, %d lip vertices"),Teeth.Num(),Lips.Num());
        }
        FMemory::Memzero(Front,sizeof(Front));
        for(const FVector& V:Lips)
        {
            float& X=Front[Column(V.Y)][Row(V.Z)];
            X=FMath::Max(X,float(V.X));
        }
        // Integrate the projected occluder at each tooth across a small
        // horizontal cone. Scalar visibility is continuous between rows.
        for(int I:Teeth)
        {
            const FVector& V=P[I];
            const int K=Column(V.Y);
            float Light=0;
            for(int L=K-1;L<=K+1;++L)
            {
                const auto& X=Front[FMath::Clamp(L,0,Columns-1)];
                double Sky=0;
                for(int R=0;R<Rows;++R)
                {
                    if(X[R]>V.X)continue;
                    const double Slope=(149.+(R-51.5)/24.-V.Z)/.43;
                    const double Filter=1./(1.+Slope*Slope);
                    Sky+=Filter*Filter;
                }
                Light+=float(Sky/(24.*.43*UE_HALF_PI*3.));
            }
            const float Gain=.018f+.86f*FMath::SmoothStep(.04f,.86f,Light);
            const FColor C=Source[I];
            Shade[I]=FColor(uint8(C.R*Gain),uint8(C.G*Gain),uint8(C.B*Gain),C.A);
        }
    }
};
