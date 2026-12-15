#pragma once
#include "OrraNightSurface.h"
#include "OrraTearFilm.h"
#include "Materials/MaterialInstanceDynamic.h"

// Recover the four live wet margins using the same connected components
// as Art/nell_blink.py. Only the connectivity pass welds shading splits.
// All sampling below is in the moving head's local centimetres.
struct FOrraLidShadow
{
    static constexpr int Stations=41, Ring=6;
    int32 Sample[4][Stations][Ring];
    TArray<FVector2D> UV,MarginGaps;
    int32 Pupil[2]={INDEX_NONE,INDEX_NONE};
    Orra::FTearFilm Tears[2];
    TWeakObjectPtr<UMaterialInstanceDynamic> EyeMaterial;
    float ClearWidth=0.f, WhiteWidth=0.f;

    bool Bind(const FOrraNightSurface& Lashes,const FProcMeshSection& Eye)
    {
        const auto& Rest=Lashes.Rest;
        TMap<FVector3f,int32> Weld;
        TArray<int32> Parent;
        Parent.Reserve(Rest.Num());
        for(int32 I=0;I<Rest.Num();++I)Parent.Add(Weld.FindOrAdd(Rest[I],I));
        auto Root=[&](int32 I)
        {
            while(Parent[I]!=I){Parent[I]=Parent[Parent[I]];I=Parent[I];}
            return I;
        };
        for(const auto& T:Lashes.Planes)
        {
            const int32 A=Root(T.A);
            Parent[Root(T.B)]=A;
            Parent[Root(T.C)]=A;
        }
        TMap<int32,TArray<int32>> Groups;
        for(const auto& Entry:Weld)Groups.FindOrAdd(Root(Entry.Value)).Add(Entry.Value);
        int32 Found=0;
        for(auto& Entry:Groups)
        {
            auto& Rows=Entry.Value;
            if(Rows.Num()!=Stations*Ring)continue;
            Rows.Sort([&](int32 A,int32 B){return FMath::Abs(Rest[A].Y)<FMath::Abs(Rest[B].Y);});
            const FVector3f Mid=Rest[Rows[Rows.Num()/2]];
            const int32 Rim=(Mid.Y<0?2:0)+(Mid.Z>154.85f?1:0);
            if((Found&(1<<Rim)) || Mid.X<7.f ||
                FMath::Abs(Rest[Rows[0]].Y)>2.f || FMath::Abs(Rest[Rows.Last()].Y)<4.f)return false;
            Found|=1<<Rim;
            for(int32 S=0;S<Stations;++S)
                for(int32 J=0;J<Ring;++J)
                {
                    const int32 I=Rows[S*Ring+J];
                    if(Rest[I].Y*Mid.Y<=0 || FMath::Abs(Rest[I].Z-154.85f)>.9f)return false;
                    Sample[Rim][S][J]=Lashes.Index[I];
                }
        }
        if(Found!=15)return false;
        UV.Reserve(Eye.ProcVertexBuffer.Num());
        MarginGaps.SetNumUninitialized(Eye.ProcVertexBuffer.Num());
        // Nearest surface samples to the two measured Rest chart centres
        // in nell_fixation.py. Track them through rotation, even at closure.
        const FVector2D Centre[2]={{901.894,375.427},{373.201,375.410}};
        double Best[2]={9.,9.};
        for(const auto& V:Eye.ProcVertexBuffer)
        {
            const int32 I=UV.Add(V.UV1);
            if(V.Position.X<=7.)continue;
            const int32 Side=V.Position.Y<0?0:1;
            const double D=(V.UV0*1254.-Centre[Side]).SizeSquared();
            if(D<Best[Side]){Best[Side]=D;Pupil[Side]=I;}
        }
        if(Pupil[0]==INDEX_NONE || Pupil[1]==INDEX_NONE)return false;
        return true;
    }

    void Pose(const TArray<FVector>& Lids,const TArray<FVector>& Eyes,
        TArray<FVector>& Normals,TArray<FProcMeshTangent>& Tangents,
        UMaterialInterface* Material,float Time,bool Cut)
    {
        if(UV.IsEmpty())return;
        FVector Curve[4][Stations];
        for(int32 R=0;R<4;++R)
            for(int32 S=0;S<Stations;++S)
            {
                FVector P=FVector::ZeroVector;
                for(int32 I:Sample[R][S])P+=Lids[I];
                P/=double(Ring);
                P.Y=FMath::Abs(P.Y);
                if(S)P.Y=FMath::Max(P.Y,Curve[R][S-1].Y+.0001);
                Curve[R][S]=P;
            }
        for(int32 I=0;I<Eyes.Num();++I)
        {
            const FVector& P=Eyes[I];
            const double W=FMath::Abs(P.Y);
            auto Horizon=[&](int32 Margin)
            {
                const auto* Line=Curve[(P.Y<0?2:0)+Margin];
                int32 A=0,B=Stations-1;
                while(B-A>1)
                {
                    const int32 M=(A+B)/2;
                    if(W<Line[M].Y)B=M;else A=M;
                }
                const double T=FMath::Clamp((W-Line[A].Y)/(Line[B].Y-Line[A].Y),0.,1.);
                const FVector Lid=FMath::Lerp(Line[A],Line[B],T);
                const double Gap=(Margin?1.:-1.)*(Lid.Z-P.Z);
                // Unsigned occlusion alone cannot distinguish a heavy
                // upper lid from the narrow contact shadow at the sill.
                MarginGaps[I][Margin]=10.*Gap; // lower, upper in mm
                const double Depth=FMath::Max(0.,Lid.X-P.X);
                // Sine of the elevation bounds integrates the cosine-weighted
                // opening. A 2 mm soft edge accounts for tissue above the rim
                // and keeps the horizon continuous through contact.
                return Gap/FMath::Sqrt(Gap*Gap+Depth*Depth+.04);
            };
            const double Lower=Horizon(0),Upper=Horizon(1);
            UV[I].Y=FMath::Clamp(1.-.5*(Lower+Upper),0.,1.);
        }
        for(int32 Side=0;Side<2;++Side)
        {
            const auto& Gap=MarginGaps[Pupil[Side]];
            Tears[Side].Step(Time,Gap.X+Gap.Y,Cut);
        }
        UMaterialInstanceDynamic* Film=EyeMaterial.Get();
        if(!Film || Film!=Material)
        {
            Film=Cast<UMaterialInstanceDynamic>(Material);
            ClearWidth=Film?Film->K2_GetScalarParameterValue(TEXT("CorneaFilm")):0.f;
            WhiteWidth=Film?Film->K2_GetScalarParameterValue(TEXT("ScleraFilm")):0.f;
            if(ClearWidth<=0.f || WhiteWidth<=0.f)
            {
                UE_LOG(LogTemp,Error,TEXT("ORRA LIDS missing cornea or sclera film on live eye material"));
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            EyeMaterial=Film;
        }
        // Both globes share a single coat. Narrow that lobe slightly as
        // the film spreads without adding energy or changing the pupil UV.
        const float Fresh=float(.5*(Tears[0].Fresh+Tears[1].Fresh));
        Film->SetScalarParameterValue(TEXT("CorneaFilm"),ClearWidth*(1.f-.065f*Fresh));
        Film->SetScalarParameterValue(TEXT("ScleraFilm"),WhiteWidth*(1.f-.085f*Fresh));
        if(FParse::Param(FCommandLine::Get(),TEXT("YardFilm")))
            UE_LOG(LogTemp,Display,TEXT("YARD_TEAR %.6f %.6f %.6f %.6f %.6f"),
                Time,Tears[0].Fresh,Tears[1].Fresh,
                Film->K2_GetScalarParameterValue(TEXT("CorneaFilm")),
                Film->K2_GetScalarParameterValue(TEXT("ScleraFilm")));
        if(Fresh<=0.f)return;
        // Night rebuilt the tangent frame from the final eye triangles
        // this step. Affect reflection and refraction, never globe position.
        for(int32 I=0;I<Eyes.Num();++I)
        {
            if(Eyes[I].X<=7.)continue;
            const auto& Gap=MarginGaps[I];
            const double Slope=Tears[Eyes[I].Y<0?0:1].Slope(Gap.X,Gap.Y);
            if(Slope==0.)continue;
            FVector& N=Normals[I];
            FVector& T=Tangents[I].TangentX;
            N=(N+FVector::UpVector*Slope).GetSafeNormal();
            T=(T-N*(N|T)).GetSafeNormal();
        }
    }
};
