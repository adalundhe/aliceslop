// Feed the Night surface sampler from THIS engine frame, never a reference
// movie. Coordinates use delivery pixel centres and camera depth in metres.
#include "Camera/CameraTypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "SceneView.h"
#include "HAL/FileManager.h"
#include "Misc/Crc.h"

bool AOrraPawn::ProjectYardHair(const FString& Folder,int32 FrameIndex,float Dt)
{
    if(Rigs.IsEmpty())return false;
    FMinimalViewInfo CameraInfo;
    CalcCamera(Dt,CameraInfo);
    int32 W=0,H=0;
    if(!FParse::Value(FCommandLine::Get(),TEXT("ResX="),W) ||
       !FParse::Value(FCommandLine::Get(),TEXT("ResY="),H) || W<1 || H<1)return false;
    FSceneViewProjectionData Projection;
    const FIntRect Bounds(0,0,W,H);
    Projection.SetViewRectangle(Bounds);
    FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(CameraInfo,
        GetDefault<ULocalPlayer>()->AspectRatioAxisConstraint,Bounds,Projection);
    const double Fx=W*.5*Projection.ProjectionMatrix.M[0][0];
    const double Fy=H*.5*Projection.ProjectionMatrix.M[1][1];
    const FQuat Inverse=CameraInfo.Rotation.Quaternion().Inverse();
    auto Project=[&](const FVector& World)
    {
        const FVector C=Inverse.RotateVector(World-CameraInfo.Location);
        return FVector3f(float((W-1)*.5+Fx*C.Y/C.X),float((H-1)*.5-Fy*C.Z/C.X),float(.01*C.X));
    };
    TArray<FVector3f> Points;
    TArray<FIntVector4> Tri;
    static_assert(sizeof(FVector3f)==12 && sizeof(FIntVector4)==16);
    Points.Reserve(1100000);
    const FOrraFibres* Hair=nullptr;
    FTransform HeadPose;
    for(const auto& Part:Rigs[0].Parts)
    {
        const bool Head=Part.Key==TEXT("head");
        const bool Arm=Part.Key.StartsWith(TEXT("arm"));
        if(!Head && !Arm && Part.Key!=TEXT("body"))continue;
        if(Head)
        {
            Hair=Part.Flex->Fibres.Get();
            if(!Hair)return false;
            HeadPose=Part.Mesh->GetComponentTransform();
        }
        const FTransform World=Part.Mesh->GetComponentTransform();
        // Use the same two continuous lock cages as the Night projection.
        // They remain hidden in the render. The lock pass follows deformed
        // bind points even after the visible filaments split into batches.
        const int Limit=Head ? Hair->OriginalBuffer.Slot : Part.Mesh->GetNumSections();
        for(int Slot=0;Slot<Limit;++Slot)
        {
            const auto* Section=Part.Mesh->GetProcMeshSection(Slot);
            if(!Section || !Section->bSectionVisible)continue;
            const FName Name=Part.Mesh->GetMaterial(Slot)->GetBaseMaterial()->GetFName();
            if(Arm && Name!=TEXT("M_Wool"))continue;
            const bool Groom=Name==TEXT("M_YardHair");
            const int Layer=Section->ProcVertexBuffer.Num()==180487?0:1;
            const int Surface=Groom?1:Name==TEXT("M_Eye")?3:
                (Name==TEXT("M_Metal") || Name==TEXT("M_Cabochon") ||
                 Name==TEXT("M_NellBrass") || Name==TEXT("M_NellStone"))?2:Head?0:4;
            const int Base=Points.Num();
            for(int I=0;I<Section->ProcVertexBuffer.Num();++I)
            {
                FVector At=Section->ProcVertexBuffer[I].Position;
                if(Groom)At+=Part.Flex->Drapery->Night->Offset(Layer,I);
                Points.Add(Project(World.TransformPosition(At)));
            }
            if(FrameIndex==0)
            {
                const auto& Indices=Groom?Hair->ProjectionIndices[Layer]:Section->ProcIndexBuffer;
                if(Indices.IsEmpty())return false;
                for(int J=0;J<Indices.Num();J+=3)
                    Tri.Emplace(Base+Indices[J],Base+Indices[J+1],Base+Indices[J+2],Surface);
            }
        }
    }
    if(!Hair)return false;
    int Paths=0;
    for(const auto* Batch:{&Hair->Pinned,&Hair->Coverage,&Hair->Detail})
        // Loose also tags flyaways already represented by the two cages.
        // Only the third source contains Free fibres and Feathered roots.
        for(const auto& C:Batch->Curves)if(C.FreeOrRoot)
        {
            ++Paths;
            const int Count=C.Path.Count;
            FVector3f Line[96];
            if(Count>96 || Count<2)return false;
            for(int J=0;J<Count;++J)
                Line[J]=Project(HeadPose.TransformPosition(FVector(
                    Batch->Knots[C.First+J].Sample(Hair->Positions.GetData()))));
            for(int J=0;J<Count;++J)
            {
                const FVector3f D=Line[FMath::Min(J+1,Count-1)]-Line[FMath::Max(J-1,0)];
                const FVector3f Side=FVector3f(D.Y,-D.X,0).GetSafeNormal()*1.15f;
                const int I=Points.Num();
                Points.Add(Line[J]+Side); Points.Add(Line[J]-Side);
                if(FrameIndex==0 && J+1<Count)
                {
                    Tri.Emplace(I,I+1,I+2,5);
                    Tri.Emplace(I+2,I+1,I+3,5);
                }
            }
        }
    if(Paths!=FOrraFibres::LoosePaths)
    {
        UE_LOG(LogTemp,Error,TEXT("ORRA PROJECTION %d/%d free and rooted paths"),Paths,FOrraFibres::LoosePaths);
        return false;
    }
    for(const auto& P:Points)if(P.ContainsNaN() || P.Z<=0.f)return false;
    auto Save=[&](const FString& File,const auto& Data)
    {
        const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(Data.GetData()),int32(Data.Num()*sizeof(Data[0])));
        return FFileHelper::SaveArrayToFile(Bytes,*(Folder/File));
    };
    if(FrameIndex==0)
    {
        IFileManager::Get().MakeDirectory(*Folder,true);
        if(!Save(TEXT("topology.bin"),Tri))return false;
    }
    UE_LOG(LogTemp,Display,TEXT("YARD_PROJECTION %d %d %d %d %d %.4f %.4f"),FrameIndex,
        W,H,Points.Num(),Paths,Fx,Fy);
    return Save(FString::Printf(TEXT("projection%04d.bin"),FrameIndex),Points);
}
