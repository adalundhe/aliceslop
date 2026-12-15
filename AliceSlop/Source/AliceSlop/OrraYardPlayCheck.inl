// Optional -YardPlayCheck. Only inject W and ordinary wheel notches at
// polling. The game still owns delta, simulation, camera and presentation.
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "Components/LightComponent.h"
#include "Engine/GameViewportClient.h"

#include "OrraStrandMesh.h"

struct FOrraYardPlayCheck
{
    enum class EStage { Warm, Idle, WideShot, Move, Zoom, Close, CloseShot, Done };
    EStage Stage=EStage::Warm;
    int32 Count=0;
    double Elapsed=0.;
    FString Shot;
    static constexpr int32 Samples=45;
    struct FSample
    {
        double Start,Work,Dt,Speed,Zoom;
        bool Held;
    };
    FSample Rows[Samples]{};
    bool Forward() const {return Stage==EStage::Move && Elapsed<1.;}
    bool Scroll(float Zoom) const {return Stage==EStage::Zoom && Zoom>56.f;}

    void Begin(EStage Next)
    {
        Stage=Next;
        Count=0;
        Elapsed=0.;
    }

    // Read the section buffers published by the game. These are enabled
    // mesh submissions, not estimates of post-occlusion pixel coverage.
    static void Inspect(AOrraPawn& P,const TCHAR* Name)
    {
        int32 Triangles=0,HeadTriangles=0,HairTriangles=0,Curves=0,Caps=0,Sections=0;
        UProceduralMeshComponent* Head=nullptr;
        TMap<FName,int32> Materials;
        double EyeDistance=-1.;
        if(!P.Rigs.IsEmpty())for(const auto& Part:P.Rigs[0].Parts)
        {
            auto* Mesh=Part.Mesh;
            if(!Mesh || !Mesh->IsRegistered() || !Mesh->ShouldRender())continue;
            const bool IsHead=Part.Key==TEXT("head");
            if(IsHead)Head=Mesh;
            if(IsHead)for(USceneComponent* Child:Mesh->GetAttachChildren())
            {
                auto* Tubes=Cast<UOrraStrandMesh>(Child);
                if(!Tubes || !Tubes->IsRegistered() || !Tubes->ShouldRender() ||
                    !Tubes->GetSceneProxy() || !Tubes->GetRelativeTransform().Equals(FTransform::Identity))continue;
                auto* Surface=Tubes->GetMaterial(0);
                if(!Surface || Surface->GetBaseMaterial()->GetFName()!=TEXT("M_YardHair"))continue;
                UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_STREAM %s %llu %llu"),Name,
                    (unsigned long long)Tubes->Stats->UpdatedVertices.load(),
                    (unsigned long long)Tubes->Stats->SubmittedVertices.load());
                UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_HISTORY %s %llu"),Name,
                    (unsigned long long)Tubes->Stats->HistoryVertices.load());
                int32 Slot=Mesh->GetNumSections();
                for(const auto& Draw:Tubes->Sections)
                {
                    const int32 Tris=Draw.Indices->Num()/3;
                    const int32 CountPaths=Draw.Frame->Points.Num()/3-Draw.Indices->Num()/18;
                    Curves+=CountPaths;
                    HairTriangles+=Tris;
                    HeadTriangles+=Tris;
                    Triangles+=Tris;
                    Materials.FindOrAdd(Surface->GetBaseMaterial()->GetFName())+=Tris;
                    ++Sections;
                    UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_HEAD %s slot=%d material=M_YardHair triangles=%d ng03=%d nl01_caps=0"),
                        Name,Slot,Tris,CountPaths);
                    ++Slot;
                }
            }
            for(int32 Slot=0;Slot<Mesh->GetNumSections();++Slot)
            {
                const auto* S=Mesh->GetProcMeshSection(Slot);
                if(!S || !S->bSectionVisible || S->ProcIndexBuffer.IsEmpty())continue;
                auto* Material=Mesh->GetMaterial(Slot);
                auto* Source=Material?Material->GetBaseMaterial():nullptr;
                const FName Base=Source?Source->GetFName():NAME_None;
                const auto& V=S->ProcVertexBuffer;
                const auto& Index=S->ProcIndexBuffer;
                const int32 Tris=Index.Num()/3;
                Materials.FindOrAdd(Base)+=Tris;
                Triangles+=Tris;
                if(!IsHead)continue;
                HeadTriangles+=Tris;
                if(Base==TEXT("M_Eye"))
                    EyeDistance=FVector::Dist(P.Eye,Mesh->GetComponentTransform().TransformPosition(S->SectionLocalBox.GetCenter()));
                int32 Paths=0,Ends=0;
                if(Base==TEXT("M_YardHair"))
                {
                    HairTriangles+=Tris;
                    ++Sections;
                    // NG03 batches contain open tubes, three vertices per
                    // station and six triangles between adjacent stations.
                    const auto& First=V[Index[0]];
                    if(First.UV1.Y==1. && First.UV2.X==0.)
                    {
                        Paths=V.Num()/3-Index.Num()/18;
                        Curves+=Paths;
                    }
                    else
                    {
                        // NL01 tubes have two same-station end caps, which
                        // may be split across original and moving sections.
                        // Exclude the shared NP01 brow and lash triangles.
                        for(int32 I=0;I+2<Index.Num();I+=3)
                        {
                            const auto& A=V[Index[I]];
                            if(A.UV2.X==2. && A.UV1.Y==1. &&
                               FMath::Abs(A.UV0.Y-V[Index[I+1]].UV0.Y)<1.e-6 &&
                               FMath::Abs(A.UV0.Y-V[Index[I+2]].UV0.Y)<1.e-6)++Ends;
                        }
                        Caps+=Ends;
                    }
                }
                UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_HEAD %s slot=%d material=%s triangles=%d ng03=%d nl01_caps=%d"),
                    Name,Slot,*Base.ToString(),Tris,Paths,Ends);
            }
        }
        for(const auto& M:Materials)
            UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_MATERIAL %s %s triangles=%d"),Name,*M.Key.ToString(),M.Value);
        int32 Active=0,Nearby=0,Shadow=0,Rect=0;
        TInlineComponentArray<ULightComponent*> Lights(&P);
        for(auto* L:Lights)
        {
            if(!L->bAddedToSceneVisible || L->Intensity<=0.f)continue;
            ++Active;
            // Bounds relevance is not a visibility test through geometry.
            if(!Head || !L->AffectsPrimitive(Head))continue;
            ++Nearby;
            Shadow+=L->IsShadowCast(Head);
            Rect+=L->GetLightType()==LightType_Rect;
        }
        FMinimalViewInfo View;
        P.CalcCamera(0.f,View);
        auto* Client=P.GetWorld()->GetGameViewport();
        const FIntPoint Size=Client && Client->Viewport?Client->Viewport->GetSizeXY():FIntPoint::ZeroValue;
        const double Boom=(P.YardZoom.Value+P.YardLensShift+P.CameraRange.Value)*P.CameraClearance;
        UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_SCENE %s viewport=%dx%d zoom_cm=%.2f boom_cm=%.2f eyes_cm=%.2f fov=%.2f exposure_bias=%.2f recent_head=%d triangles=%d head_triangles=%d hair_material_triangles=%d hair_sections=%d ng03=%d nl01=%d lights=%d head_lights=%d head_shadow=%d head_rect=%d"),
            Name,Size.X,Size.Y,P.YardZoom.Value,Boom,EyeDistance,View.FOV,View.PostProcessSettings.AutoExposureBias,int(Head && Head->WasRecentlyRendered()),
            Triangles,HeadTriangles,HairTriangles,Sections,Curves,Caps/2,Active,Nearby,Shadow,Rect);
    }

    void Report(AOrraPawn& P,double Next)
    {
        const TCHAR* Name=Stage==EStage::Idle?TEXT("idle"):Stage==EStage::Move?TEXT("move"):TEXT("close");
        double Work=0.,Peak=0.;
        for(int32 I=0;I<Samples;++I)
        {
            const auto& R=Rows[I];
            const double Wall=1000.*((I+1<Samples?Rows[I+1].Start:Next)-R.Start);
            Work+=R.Work;
            Peak=FMath::Max(Peak,Wall);
            UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_TICK %s %d wall_ms=%.3f tick_ms=%.3f dt_ms=%.3f w=%d speed_cm_s=%.2f zoom_cm=%.2f"),
                Name,I,Wall,R.Work,R.Dt,int(R.Held),R.Speed,R.Zoom);
        }
        const double Seconds=Next-Rows[0].Start;
        UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_PHASE %s frames=%d fps=%.2f wall_ms=%.3f peak_ms=%.3f tick_ms=%.3f"),
            Name,Samples,Samples/Seconds,1000.*Seconds/Samples,Peak,Work/Samples);
        Inspect(P,Name);
    }

    void After(AOrraPawn& P,double Start,double End,float Dt)
    {
        if(Stage==EStage::Warm || Stage==EStage::Zoom)
        {
            Elapsed+=Dt;
            ++Count;
            if(Stage==EStage::Warm && Count>=20 && Elapsed>=.5)Begin(EStage::Idle);
            else if(Stage==EStage::Zoom && Elapsed>=1. && FMath::Abs(P.YardZoom.Value-56.f)<.05f &&
                P.Sim.Nell.Vel.Size2D()<1.)Begin(EStage::Close);
            else if(Elapsed>10. || Count>3000)
            {
                UE_LOG(LogTemp,Error,TEXT("YARD_PLAY_FAIL Unsettled camera or speed"));
                Begin(EStage::Done);
                FPlatformMisc::RequestExitWithStatus(false,1);
            }
            return;
        }
        if(Stage==EStage::WideShot || Stage==EStage::CloseShot)
        {
            ++Count;
            if(Count>=4 && !FScreenshotRequest::IsScreenshotRequested() && IFileManager::Get().FileSize(*Shot)>0)
            {
                UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_SHOT %s %s"),Stage==EStage::WideShot?TEXT("idle"):TEXT("close"),*Shot);
                if(Stage==EStage::WideShot)Begin(EStage::Move);
                else
                {
                    Begin(EStage::Done);
                    UE_LOG(LogTemp,Display,TEXT("YARD_PLAY_DONE"));
                    FPlatformMisc::RequestExit(false);
                }
            }
            else if(Count>=90)
            {
                UE_LOG(LogTemp,Error,TEXT("YARD_PLAY_FAIL Missing screenshot %s"),*Shot);
                Begin(EStage::Done);
                FPlatformMisc::RequestExitWithStatus(false,1);
            }
            return;
        }
        if(Stage==EStage::Done)return;
        // Pair each work interval with the time until the following Tick.
        // Defer all logging, inspection and readback to that extra tick.
        if(Count<Samples)
        {
            Rows[Count++]={Start,1000.*(End-Start),1000.*Dt,P.Sim.Nell.Vel.Size2D(),P.YardZoom.Value,Forward()};
            Elapsed+=Dt;
            return;
        }
        Report(P,Start);
        if(Stage==EStage::Move){Begin(EStage::Zoom);return;}
        const bool Wide=Stage==EStage::Idle;
        const FString Path=FPaths::ProjectSavedDir()/(Wide?TEXT("YardPlayIdle.png"):TEXT("YardPlayClose.png"));
        FScreenshotRequest::RequestScreenshot(Path,false,true,false,FIntRect(),true);
        Shot=FScreenshotRequest::GetFilename();
        Begin(Wide?EStage::WideShot:EStage::CloseShot);
    }
};
