#include "OrraGame.h"
#include "OrraFanlight.h"
#include "OrraEvasionTransfer.h"
#include "OrraTravelLook.h"
#include "OrraMovementScore.h"
#include "Algo/Find.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
using namespace Orra;
#include "OrraLeg.h"
#include "OrraGloveStage.h"
#include "OrraNightIdle.h"
#include "OrraNightStanding.h"
#include "OrraNightTurn.h"
#include "OrraNightStage.h"
#include "OrraNightColumn.h"
#include "OrraFlex.inl"
#include "OrraGroom.h"
#include "OrraYardProjection.inl"

namespace
{
using FMesh=UProceduralMeshComponent;
struct FDigitChart
{
    int32 Source;
    FVector2f UV;
    float Flush;
    FVector2f Arc,Branch;
    FColor Pigment;
};
struct FGeo
{
    int32 FingerCorner=INDEX_NONE;
    TArray<FDigitChart> Charts;
    TArray<FVector2f> GloveUV;
    FString Part;
    TArray<FVector> P,N;
    TArray<FColor> C;
    TArray<int32> Ind;
    TArray<uint16> Tags;
    TArray<FVector2f> PortraitUV;
    void V(FVector Pos,FVector Normal,FLinearColor Col)
    {
        P.Add(Pos); N.Add(Normal); C.Add(Col.ToFColor(false));
    }
    void Face(FVector A,FVector B,FVector D,FVector E,FLinearColor Col)
    {
        const int32 i=P.Num();
        FVector Normal=((D-A)^(B-A)).GetSafeNormal();
        V(A,Normal,Col);V(B,Normal,Col);V(D,Normal,Col);V(E,Normal,Col);
        Ind.Append({i,i+1,i+2,i,i+2,i+3});
    }
    void Box(FVector Mid,FVector Size,FRotator Rot,FLinearColor Col)
    {
        const FQuat R=Rot.Quaternion();
        const FVector X=R.RotateVector({Size.X*.5,0,0}),Y=R.RotateVector({0,Size.Y*.5,0}),Z=R.RotateVector({0,0,Size.Z*.5});
        for(int s : {-1,1})
        {
            FVector A=Mid+Z*s;
            Face(A-X-Y*s,A-X+Y*s,A+X+Y*s,A+X-Y*s,Col);
            A=Mid+X*s;
            Face(A-Y-Z*s,A-Y+Z*s,A+Y+Z*s,A+Y-Z*s,Col);
            A=Mid+Y*s;
            Face(A-Z-X*s,A-Z+X*s,A+Z+X*s,A+Z-X*s,Col);
        }
    }
    // Soft additive shafts and motes. Cubic falloff from centre to edge.
    void Puff(FVector At,FVector Camera,float Radius,FLinearColor Col)
    {
        if(Radius<.02f || Col.A<.002f)return;
        const FVector View=(Camera-At).GetSafeNormal();
        FVector Right,Up;
        View.FindBestAxisVectors(Right,Up);
        const int Base=P.Num(), Count=Radius<2?6:12;
        V(At,View,Col);
        const int Rings=Radius<2?1:3;
        for(int RingIndex=1;RingIndex<=Rings;RingIndex++)
        {
            const double U=double(RingIndex)/Rings;
            FLinearColor Rim=Col; Rim.A*=FMath::Square(1-U*U)*(1-U);
            for(int k=0;k<Count;k++)
            {
                const double A=2*PI*k/Count;
                const int L=Base+1+(RingIndex-1)*Count, I=L+k, J=L+(k+1)%Count;
                V(At+(Right*FMath::Cos(A)+Up*FMath::Sin(A))*Radius*U,View,Rim);
                if(RingIndex==1)Ind.Append({Base,I,J});
                else Ind.Append({I-Count,I,J,J,J-Count,I-Count});
            }
        }
    }
    void Line(FVector A,FVector B,float Width,FLinearColor Col)
    {
        FVector Axis=(B-A).GetSafeNormal(),Right,Up;
        Axis.FindBestAxisVectors(Right,Up);
        Right*=Width; Up*=Width;
        Face(A-Right,B-Right,B+Right,A+Right,Col);
        Face(A-Up,B-Up,B+Up,A+Up,Col);
    }
    void Ring(FVector Mid,float Radius,float W,FLinearColor Col,float Start=-180,float End=180,bool Vertical=false,float Yaw=0)
    {
        FVector Last{};
        for(int i=0;i<=32;i++)
        {
            FVector Dir=Forward(FMath::Lerp(Start,End,i/32.f));
            if(Vertical)Dir=Forward(Yaw+90)*Dir.X+FVector(0,0,Dir.Y);
            FVector Next=Mid+Dir*Radius;
            if(i)Line(Last,Next,W,Col);
            Last=Next;
        }
    }
    void Apply(FMesh* M) const
    {
        M->CreateMeshSection(0,P,Ind,N,{},C,{},false);
    }
};

#include "OrraNightLace.h"
#include "OrraSurface.inl"
#include "OrraPortrait.inl"

void ImportGeometry(FString Name,TMap<FString,TArray<FGeo>>& Library)
{
    TArray<uint8> Bytes;
    const auto Path=FPaths::ProjectContentDir()/TEXT("Orra")/(Name+TEXT(".orra"));
    if(!FFileHelper::LoadFileToArray(Bytes,*Path))
    {
        UE_LOG(LogTemp,Error,TEXT("Missing art library %s"),*Path);return;
    }
    if(Bytes.Num()>8 && !FMemory::Memcmp(Bytes.GetData(),"ORZ1",4))
    {
        uint32 Length;
        FMemory::Memcpy(&Length,Bytes.GetData()+4,4);
        if(!Length || Length>500000000u){UE_LOG(LogTemp,Error,TEXT("Invalid art size %s"),*Path);return;}
        TArray<uint8> Raw; Raw.SetNumUninitialized(Length);
        if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Length,Bytes.GetData()+8,Bytes.Num()-8))
        {UE_LOG(LogTemp,Error,TEXT("Corrupt art library %s"),*Path);return;}
        Bytes=MoveTemp(Raw);
    }
    FMemoryReader In(Bytes);
    uint32 Magic=0,Batches=0; In<<Magic<<Batches;
    const bool Tagged=Magic==0x3252524F; // ORR2
    if((!Tagged && Magic!=0x3152524F) || Batches>1024) return;
    for(uint32 b=0;b<Batches;b++)
    {
        ANSICHAR Asset[33]={},Part[17]={};
        In.Serialize(Asset,32); In.Serialize(Part,16);
        uint32 Count=0; In<<Count;
        uint32 Flags=0;
        if(Tagged) In<<Flags;
        if(In.IsError() || Count>6000000 || Count%3 || Flags>3) return;
        const uint32 Tags=(Flags&1)?Count/3:0, UVs=(Flags&2)?Count:0;
        if(In.TotalSize()-In.Tell()<Count*40+Tags*2+UVs*8) return;
        FGeo& G=Library.FindOrAdd(UTF8_TO_TCHAR(Asset)).AddDefaulted_GetRef();
        G.Part=UTF8_TO_TCHAR(Part);
        G.P.Reserve(Count);G.N.Reserve(Count);G.C.Reserve(Count);G.Ind.Reserve(Count);
        for(uint32 k=0;k<Count;k++)
        {
            float V[10];In.Serialize(V,sizeof(V));
            G.V({V[0],V[1],V[2]},{V[3],V[4],V[5]},FLinearColor(V[6],V[7],V[8],V[9]));G.Ind.Add(k);
        }
        if(Tags)
        {
            G.Tags.SetNumUninitialized(Tags);
            In.Serialize(G.Tags.GetData(),Tags*sizeof(uint16));
        }
        if(UVs)
        {
            G.PortraitUV.SetNumUninitialized(UVs);
            In.Serialize(G.PortraitUV.GetData(),UVs*sizeof(FVector2f));
        }
    }
}
#include "OrraHandFit.inl"
}
void AOrraPawn::InitArt()
{
    const bool Fanlight=Sim.Yard && OrraFanlight::Enabled();
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Orra.M_Orra"));
    auto* CastBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Cast.M_Cast"));
    auto* Water=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Water.M_Water"));
    auto* Veil=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Veil.M_Veil"));
    UTexture2D* Glass=nullptr;
    if(Fanlight)
    {
        Glass=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Orra/Scans/NellFanlight.NellFanlight"));
        Veil=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_YardContact.M_YardContact"));
        if(!Glass || !Veil)UE_LOG(LogTemp,Fatal,TEXT("Fanlight requires Tools/nell-fanlight-assets-mac.sh"));
    }
    TMap<FString,TArray<FGeo>> Library;
    ImportGeometry(TEXT("district"),Library);
    ImportGeometry(TEXT("cast"),Library);
    ImportGeometry(TEXT("relics"),Library);
    ImportGeometry(TEXT("chorus"),Library);
    ImportGeometry(TEXT("lastcall"),Library);
    ImportGeometry(TEXT("vigil"),Library);
    if(!FitHands(Library.FindChecked(TEXT("nell"))))
    {
        UE_LOG(LogTemp,Error,TEXT("ORRA HANDS: missing or mismatched Night arms, skin or glove charts"));
        SetActorTickEnabled(false);
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("ORRA ART: %d assets"),Library.Num());
    auto Mesh=[&](UMaterialInterface* M,FVector P=FVector::ZeroVector){
        auto* Comp=NewObject<FMesh>(this);
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetupAttachment(RootComponent);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetGenerateOverlapEvents(false);
        Comp->SetMaterial(0,M); Comp->SetRelativeLocation(P);Comp->RegisterComponent();
        return Comp;
    };
    auto Light=[&](FVector P,FLinearColor C,float Intensity,float Radius,bool Shadow=true,float Scatter=1.f){
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetMobility(EComponentMobility::Movable); L->SetCastShadows(Shadow); L->SetCastVolumetricShadow(Shadow);
        L->SetVolumetricScatteringIntensity(Scatter);
        L->ShadowResolutionScale=(NellStudy || Sim.Yard) && Radius<450 ? 2.0f : .7f;
        if((NellStudy || Sim.Yard) && Radius<450)
        {
            L->ShadowBias=.13f;
            L->ShadowSlopeBias=.21f;
        }
        L->ContactShadowLength=.054f;
        L->SetRelativeLocation(P);L->SetLightColor(C);L->SetIntensity(Intensity*(Radius>900?.74f:.91f));L->SetAttenuationRadius(Radius*(Radius>900?.85f:.95f));L->SetSourceRadius(Shadow?13.f:46.f);
        L->RegisterComponent();
        if(Intensity>0)PracticalLights.Add(L);
        return L;
    };
    const FLinearColor Amber(1,.355,.115),Night(.39,.58,1);
    auto* Sun=NewObject<UDirectionalLightComponent>(this);
    Sun->SetMobility(EComponentMobility::Movable);Sun->SetLightColor(Night);
    Sun->SetRelativeRotation(FRotator(-48,161,0));Sun->SetIntensity(.136f);
    Sun->SetCastShadows(true); Sun->SetCastVolumetricShadow(true);
    Sun->SetVolumetricScatteringIntensity(.52f);
    Sun->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
    CityFog=Fog;
    Fog->SetFogDensity(.092f);Fog->SetFogHeightFalloff(.255f);
    Fog->SetFogInscatteringColor(FLinearColor(.021,.05,.084));
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogAlbedo(FColor(168,194,210));
    Fog->SetVolumetricFogDistance(4850);
    Fog->SetVolumetricFogScatteringDistribution(.39f);
    Fog->SetVolumetricFogExtinctionScale(1.64f);
    Fog->SetRelativeLocation(FVector(0,0,430)); Fog->RegisterComponent();
    ThreatLamp=Light(Sim.Nell.Pos,Amber,0,334,false,.23f);
    ContactLamp=Light(Sim.Nell.Pos,Amber,0,295,false,.34f);
    Glow=Light(Sim.Nell.Pos+FVector(0,0,150),FLinearColor(.93,.79,.65),425,510,false,.01f);
    if(Sim.Yard)
    {
        Sun->SetLightColor(FLinearColor(.69,.79,1));
        Sun->SetRelativeRotation(FRotator(-49,39,0));
        Sun->SetIntensity(Fanlight?.31f:.95f);
        const bool HandSetup=FParse::Param(FCommandLine::Get(),TEXT("YardHands"));
        // Broad reflected skylight keeps the boot under the skirt readable.
        auto* SkyBounce=NewObject<UDirectionalLightComponent>(this);
        SkyBounce->SetMobility(EComponentMobility::Movable);
        SkyBounce->SetRelativeRotation(FRotator(-18,-122,0));
        SkyBounce->SetLightColor(FLinearColor(.89,.83,.8));
        SkyBounce->SetIntensity(Fanlight ? .009f : HandSetup ? .049f : .028f);
        SkyBounce->SetCastShadows(false);
        SkyBounce->RegisterComponent();
        const bool StudyLights=YardRecord && FParse::Param(FCommandLine::Get(),TEXT("YardReview"))
            && FParse::Param(FCommandLine::Get(),TEXT("YardLightStudy"));
        if(StudyLights)
        {
            ReviewLights.Reset();
            ReviewLights.Emplace(TEXT("Sun"),Sun);
            ReviewLights.Emplace(TEXT("Bounce"),SkyBounce);
        }
        if(Fanlight)
        {
            Glow->SetIntensity(0);
            float Haze=.011f;
            FParse::Value(FCommandLine::Get(),TEXT("YardMist="),Haze);
            Fog->SetFogDensity(FMath::Clamp(Haze,0.f,.045f));
            Fog->SetVolumetricFog(Haze>0);
            Fog->SetVolumetricFogScatteringDistribution(.24f);
            Fog->SetVolumetricFogExtinctionScale(.69f);
            for(const auto& L:OrraFanlight::Lights)
            {
                auto* Pane=NewObject<URectLightComponent>(this);
                Pane->SetMobility(EComponentMobility::Movable);
                Pane->SetRelativeLocationAndRotation(L.At,(L.Aim-L.At).Rotation());
                Pane->SetSourceWidth(L.Width);
                Pane->SetSourceHeight(L.Height);
                if(L.Glazed)Pane->SetSourceTexture(Glass);
                Pane->SetLightColor(L.Colour);
                Pane->SetDiffuseScale(L.Diffuse);
                Pane->SetIntensity(L.Power);
                Pane->SetAttenuationRadius(L.Reach);
                Pane->SetCastShadows(true);
                Pane->SetCastVolumetricShadow(true);
                Pane->SetVolumetricScatteringIntensity(L.Glazed?.125f:.018f);
                Pane->SetTransmission(true);
                Pane->ShadowBias=.055f;
                Pane->ShadowSlopeBias=.13f;
                Pane->ContactShadowLengthInWS=true;
                Pane->ContactShadowLength=.75f;
                Pane->ContactShadowCastingIntensity=.42f;
                Pane->ShadowResolutionScale=1.5f;
                Pane->RegisterComponent();
            }
            auto* Sky=NewObject<USkyLightComponent>(this);
            Sky->SetMobility(EComponentMobility::Movable);
            Sky->SetRelativeLocation(OrraFanlight::Mark+FVector(0,0,163));
            Sky->SkyDistanceThreshold=194.f;
            Sky->SetIntensity(.045f);
            Sky->SetCastShadows(true);
            Sky->RegisterComponent();
            UE_LOG(LogTemp,Display,TEXT("FANLIGHT world=%d glass=%s contact=%s mist=%.4f"),
                int32(UE_ARRAY_COUNT(OrraFanlight::Lights)),*Glass->GetName(),*Veil->GetName(),Haze);
        }
        else
        {
        // Keep the Night sources fixed in the yard as Nell moves.
        const FVector Station(-155,0,0);
        auto Card=[&](const TCHAR* Name,FVector At,FQuat Aim,float W,float H,float Energy,FLinearColor Hue,float Reach,float Reflection=1.f)
        {
            auto* Lamp=NewObject<URectLightComponent>(this);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetRelativeLocationAndRotation(Station+At,Aim);
            Lamp->SetSourceWidth(W); Lamp->SetSourceHeight(H);
            // Calibrate specular response independently of diffuse exposure.
            Lamp->SetIntensity(Energy*(HandSetup?84.f:25.f)*Reflection);
            Lamp->SetDiffuseScale(1.f/Reflection);
            Lamp->SetAttenuationRadius(Reach);
            Lamp->SetLightColor(Hue);
            Lamp->SetCastShadows(true);
            Lamp->SetTransmission(true);
            Lamp->ShadowBias=.045f; Lamp->ShadowSlopeBias=.12f;
            // Keep the glove's close camera trace. On the standing stage
            // probe within the depth of the nostril and lip margin in cm.
            Lamp->ContactShadowLength=HandSetup?.0065f:.65f;
            if(!HandSetup)
            {
                Lamp->ContactShadowLengthInWS=true;
                Lamp->ContactShadowCastingIntensity=.48f;
            }
            Lamp->ShadowResolutionScale=2.f;
            Lamp->RegisterComponent();
            if(StudyLights)ReviewLights.Emplace(Name,Lamp);
        };
        // Match Night's pane sizes in cm. The standing window lights both
        // skin and linen. Calibrate it independently of sky and rim so that
        // softer highlights leave the shadow side and copper edge legible.
        const float ReturnScale=HandSetup?1.f:60.f/18.1f;
        const FLinearColor WindowLight=HandSetup ? FLinearColor(.655,.781,1) : FLinearColor(.604,.756,1);
        // Limit spill on the white pleats while retaining the measured
        // facial exposure. The glove setup uses its own reach and energy.
        Card(TEXT("Window"),{115.849,62.060,207.5},{.203868,.049702,-.949914,.231583},
            73.5f,102.f,HandSetup?18.1f:45.5f,WindowLight,HandSetup?425.f:295.f,HandSetup?1.1f:1.45f);
        Card(TEXT("Sky"),{-52.39,-89.595,219.1},{-.137517,.242046,.474457,.835101},
            81.f,114.f,10.3f*ReturnScale,{.427,.611,1},302,HandSetup?1.f:1.18f);
        Card(TEXT("Edge"),{-47.849,85.562,194.5},{.103228,.185950,-.474260,.854309},47,69,11.f*ReturnScale,{1,.446,.214},300,HandSetup?1.f:1.85f);
        // Low, broad paving return. Limit its reach so it lifts the dark
        // hem and boots without introducing a second key beneath the chin.
        Card(TEXT("Floor"),{95.639,-31.212,20},{.437791,-.079815,.881006,.160618},
            172,122,HandSetup?.55f:4.5f,{.402,.543,.75},HandSetup?320.f:178.f);
        // The saved glove scene has five lights. Its high window replaces
        // the two paving reflections on the standing stage.
        if(HandSetup)
        {
            const FVector HemAt(27.61446,42.73982,128.),HemAim(22.46,.91,108);
            Card(TEXT("Hem"),HemAt,(HemAim-HemAt).Rotation().Quaternion(),42,54,1.2f,{.92,.88,.85},118);
        }
        else
        {
            Card(TEXT("WarmRim"),{-42.44,106.859,51},{.083040,.148781,-.480239,.860430},64,106,3.8f,{1,.46,.22},265);
            Card(TEXT("CoolRim"),{-92.944,-44.961,51},{-.03685,.152101,.23256,.959908},64,106,5.1f,{.29,.58,.86},265);
        }
        auto* Spill=Light({475,195,277},FLinearColor(.60,.73,1),1390,660,true,.02f);
        Spill->SetSourceRadius(64);
        // Broad return from the paving. Keep the direction fixed in the
        // yard as the player rotates the camera around the character.
        Glow->SetLightColor(FLinearColor(1,.86,.76));
        Glow->SetSourceRadius(76);
        Glow->SetSpecularScale(.24f);
        // One static scene capture, with a low return so the dark arcade stays dark.
        auto* Reflections=NewObject<USkyLightComponent>(this);
        Reflections->SetMobility(EComponentMobility::Movable);
        Reflections->SetRelativeLocation(Station+FVector(0,0,165));
        Reflections->SkyDistanceThreshold=190.f;
        Reflections->SetIntensity(.065f);
        Reflections->SetCastShadows(false);
        Reflections->RegisterComponent();
        auto Follow=[&](float Width,float Height,FLinearColor Colour,bool Diffuse)
        {
            auto* Panel=NewObject<URectLightComponent>(this);
            Panel->SetMobility(EComponentMobility::Movable);
            Panel->SetSourceWidth(Width);
            Panel->SetSourceHeight(Height);
            Panel->SetLightColor(Colour);
            Panel->SetCastShadows(true);
            Panel->SetTransmission(Diffuse);
            Panel->SetDiffuseScale(Diffuse?1.f:0.f);
            Panel->SetAttenuationRadius(245.f);
            Panel->SetIntensity(0.f);
            Panel->ShadowBias=.07f;
            Panel->ShadowSlopeBias=.18f;
            Panel->RegisterComponent();
            return Panel;
        };
        WindowKey=Follow(79,103,{.64,.79,1},true);
        WindowRim=Follow(38,81,{1,.43,.19},true);
        EyeLight=Follow(9,13,{.94,.97,1},false);
        // Separate the reflected rectangle from the diffuse exposure. The
        // source edge is the brightest part of the dry hair silhouette.
        WindowKey->SetDiffuseScale(.56f);
        WindowRim->SetDiffuseScale(.52f);
        Fog->SetFogDensity(.031f);
        Fog->SetVolumetricFog(false);
        // Cool return from the south arcade. Fixed in world space so
        // the dark side of a stride stays legible under the canopy.
        // Soft light along the covered practice lane. Keep the fixtures
        // inside the arcade and outside the Night portrait set.
        auto* Arcade=Light({-210,-1390,340},FLinearColor(.74,.81,1),10700,1090,true,.01f);
        Arcade->SetSourceRadius(136);
        auto* Opening=Light({-765,-923,297},FLinearColor(1,.69,.42),7250,817,false,.01f);
        Opening->SetSourceRadius(110);
        Opening->SetSpecularScale(.64f);
        auto* Arch=Light({-665,-1390,205},FLinearColor(.76,.83,1),3210,738,false,.01f);
        Arch->SetSourceRadius(108);
        Arch->SetSpecularScale(.55f);
        Light({-165,-760,640},FLinearColor(.53,.71,1),21360,1000,true,.1f);
        Light({714,634,600},FLinearColor(1,.68,.39),26900,1520,true,.1f);
        Light({1830,-298,868},FLinearColor(.58,.77,1),33600,1720,true,.1f);
        Light({2120,1190,625},FLinearColor(1,.66,.39),16400,1150,false,.1f);
        Light({-691,902,320},FLinearColor(.95,.54,.28),8700,981,false,.1f);
        // Local spill only. Even the nearest attenuation sphere stops
        // outside the 425 cm Night station. Leave shadow definition to
        // the existing key lights and keep these broad returns subdued.
        auto GalleryReturn=[&](FVector At,FVector Aim,float W,float H,
            float Energy,FLinearColor Hue,float Radius)
        {
            auto* Bounce=NewObject<URectLightComponent>(this);
            Bounce->SetMobility(EComponentMobility::Movable);
            Bounce->SetRelativeLocationAndRotation(At,(Aim-At).Rotation());
            Bounce->SetSourceWidth(W);
            Bounce->SetSourceHeight(H);
            Bounce->SetAttenuationRadius(Radius);
            Bounce->SetIntensity(Energy);
            Bounce->SetLightColor(Hue);
            Bounce->SetSpecularScale(.38f);
            Bounce->SetCastShadows(false);
            Bounce->RegisterComponent();
        };
        // South wing bays 1, 4 and 6, just in front of the fanlights.
        const FLinearColor Honey(1,.548,.268), SlateBlue(.47,.675,1.);
        GalleryReturn({-411,-1681,339},{-366,-1260,48},161,244,1520,Honey,706);
        GalleryReturn({886,-1681,339},{538,-797,245},174,265,2660,Honey,1140);
        GalleryReturn({1751,-1681,339},{1340,-817,240},161,244,2390,Honey,1110);
        // Cooler reflected sky on the shaded uprights. Pick up the
        // leading arm and back of the coat as she crosses the oak rail.
        GalleryReturn({425,-885,251},{540,-620,172},122,217,840,SlateBlue,455);
        GalleryReturn({1225,-885,251},{1330,-620,172},122,217,790,SlateBlue,455);
        GalleryReturn({754,-319,257},{561,0,129},164,135,1240,Honey,511);
        }
    }
    else
    {
    // Cold light from the broken roofs crosses the pools of gas light.
    Light({-2940,33,710},FLinearColor(.27,.51,.79),17820,1220,true,2.6f);
    Light({-1500,-40,415},FLinearColor(.23,.5,.82),10750,970,true,1.9f);
    Light({-3620,185,205},FLinearColor(.28,.45,.76),495,450,false,.34f);
    Light({-3630,23,229},FLinearColor(.35,.58,.97),335,340,true,.14f);
    Light({-3400,-90,197},FLinearColor(1,.69,.44),481,373,true,.22f);
    if(NellStudy)
    {
        // Warm streetlamp behind her, reflected sky from the open end of the lane.
        Light({-3596,215,229},FLinearColor(1,.53,.29),5430,377,true,.11f);
        Light({-3421,111,67},FLinearColor(.68,.76,1),226,285,true,.01f);
        Light({-3557,-118,126},FLinearColor(.58,.73,1),668,341,true,.06f);
        Light({-3434,124,224},FLinearColor(1,.86,.75),2120,370,true,.04f);
        Light({-3590,201,65},FLinearColor(1,.56,.32),495,240,true,.02f);
    }
    Light({-320,-582,395},FLinearColor(1,.41,.20),6300,1030,true,1.1f);
    Light({876,58,401},FLinearColor(.27,.55,.85),23800,1580,true,1.8f);
    Light({4000,175,615},FLinearColor(.32,.62,.79),16700,1540);
    Light({5920,-4340,969},FLinearColor(.25,.56,.68),11700,1440,true,2.f);
    Light({5620,4290,865},FLinearColor(.12,.45,.8),13400,1190,true,1.9f);
    Light({4250,-4600,732},FLinearColor(.23,.71,.67),16300,1540);
    Light({4940,4750,933},Amber,7240,1350);
    for(int S:{-1,1})for(int k=0;k<3;k++)
        Light({9220.+k*1380,980.*S,1690},Amber,8800,1750,k!=1);

    // Raking light from open doorways and cracked roofs. Offset from the
    // line of approach so a face crosses into shadow during a turn.
    Light({-2190,-242,295},FLinearColor(.94,.47,.32),2370,674,true,.63f);
    Light({-87,360,512},FLinearColor(.71,.81,1),13890,976,true,.99f);
    Light({3670,-4880,812},FLinearColor(.70,.88,1),17370,1060,true,1.12f);
    Light({3520,4840,937},FLinearColor(.55,.72,1),21450,1340,true,1.85f);
    Light({4330,3940,792},FLinearColor(1,.41,.17),11390,925,true,.93f);
    Light({4190,4670,696},FLinearColor(1,.69,.37),5200,680,false,.33f);
    Light({3310,-390,432},FLinearColor(1,.33,.115),5150,860,true,1.15f);
    Light({4810,-635,317},FLinearColor(.28,.47,.8),11600,970,true,2.2f);
    Light({4450,2010,-218},FLinearColor(.24,.61,.69),9950,967,true,1.f);
    Light({10430,398,1535},FLinearColor(1,.61,.42),13600,776,true,1.55f);
    Light({11385,-526,1338},FLinearColor(1,.48,.26),6050,831,true,.58f);
    Light({11980,-220,1280},FLinearColor(.42,.58,1),6130,946,true,1.f);
    Light({-2750,275,196},FLinearColor(.96,.49,.24),2410,510,true,.75f);
    Light({-2200,-503,221},FLinearColor(.32,.54,.81),3130,640,true,.5f);
    Light({3790,418,289},FLinearColor(1,.56,.29),5850,730,true,.81f);
    Light({4190,-552,207},FLinearColor(.99,.56,.4),3360,695,true,.36f);
    Light({-2910,405,1195},FLinearColor(.42,.69,.96),2050,524,true,.7f);
    Light({7470,-615,1387},FLinearColor(.37,.59,.85),9410,726,true,1.02f);
    Light({-96,-169,273},FLinearColor(1,.38,.23),4150,865,true,1.f);
    }
    FFinishes Finish;
    // Confine shadow casters to street-sized chunks. A shared city-wide
    // bounding box makes the renderer mark unrelated pages for every lamp.
    TMap<FIntVector,FGeo> Batches;
    auto Gated=[&](FMesh* M,int Gate){if(Gate)Gates.Add({M,Gate});};
    for(const auto& Piece:Sim.Set)
    {
        const bool WindowPane=Sim.Yard && Piece.Asset==TEXT("yardpane");
        if(Piece.Asset==TEXT("box") || WindowPane)
        {
            FLinearColor C=Piece.Tint;
            if(!WindowPane)C.A=0;
            else if(Fanlight)C.A*=.56f;
            // Thin metalwork, visible stairs, beams and tall walls need different finishes.
            const int Type=Piece.Floor ? Piece.Floor :
                (Piece.Size.GetMin()<20 || (C.R>C.G*1.8 && C.G>C.B*2))?8:
                C.R>C.B*1.46?2:Piece.Size.Z<53?3:5;
            const FIntVector Cell(FMath::FloorToInt(Piece.Pos.X/1780),FMath::FloorToInt(Piece.Pos.Y/1780),Piece.Gate*10+Type);
            Batches.FindOrAdd(Cell).Box(Piece.Pos,Piece.Size,Piece.Rot,C);continue;
        }
        if(Piece.Asset==TEXT("lamp"))Light(Piece.Pos+FVector(0,0,291),Amber,4400,805,true,2.18f);
        for(const FGeo& G:Library.FindChecked(Piece.Asset))
        {
            FMesh* M=Mesh(Base,Piece.Pos); M->SetRelativeRotation(Piece.Rot);M->SetRelativeScale3D(Piece.Size);
            if(Piece.Asset==TEXT("lamp") || Piece.Asset==TEXT("sconce"))M->SetCastShadow(false);
            Finish.Surface(G,M,Piece.Asset);Gated(M,Piece.Gate);
        }
    }
    if(Fanlight)
    {
        #include "OrraFanlightCache.inl"
    }
    for(auto& It:Batches)
    {
        auto* M=Mesh(Base);
        if(Fanlight)M->SetVisibleInRayTracing(false);
        Finish.Surface(It.Value,M,TEXT("city"),EOrraFinish(It.Key.Z%10));
        if(Fanlight && OrraFanlight::Damp()>0 && It.Key.Z%10==int(EOrraFinish::Street))
            if(auto* Ground=M->CreateDynamicMaterialInstance(0))
                Ground->SetScalarParameterValue(TEXT("Soak"),OrraFanlight::Damp());
        Gated(M,It.Key.Z/10);
    }
    for(int Id=-1;Id<Sim.Enemies.Num();Id++)
    {
        auto& Rig=Rigs.AddDefaulted_GetRef();
        FString Key=Id<0?TEXT("nell"):Model((uint8)Sim.Enemies[Id].Kind);
        const bool Ghost=Key==TEXT("shade") || Key==TEXT("veil");
        if(Ghost)Rig.Paints.Add(0,UMaterialInstanceDynamic::Create(Veil,this));
        for(const FGeo& G:Library.FindChecked(Key))
        {
            FBox Bounds(G.P);
            FVector Pivot=Bounds.GetCenter();
            if(G.Part.StartsWith(TEXT("arm"))||G.Part.StartsWith(TEXT("leg"))) Pivot.Z=Bounds.Max.Z-8;
            auto* M=Mesh(Ghost?static_cast<UMaterialInterface*>(Rig.Paints[0]):CastBase);
            if(Ghost)G.Apply(M);
            else Finish.Surface(G,M,Key,EOrraFinish::Default,&Rig,Id<0 && G.Part==TEXT("body"));
            auto& Limb=Rig.Parts.Add_GetRef({M,G.Part,Pivot,{}});
            Limb.Flex=(Id<0 && G.Part==TEXT("head")) ? FOrraGroom::Bind(Limb,Rig.Paints.FindChecked(int(EOrraFinish::Tress))) : FOrraFlex::BindLimb(Key,Limb);
            if(Id<0)
            {
                const bool Arm=G.Part.StartsWith(TEXT("arm"));
                const bool Leg=G.Part.StartsWith(TEXT("leg"));
                const bool Torso=G.Part==TEXT("body");
                const bool Required=Torso || Arm || Leg || G.Part==TEXT("head") || G.Part==TEXT("skirt");
                bool Ready=!Required || !!Limb.Flex;
                if(Ready && Arm)Ready=Limb.Flex->Glove && Limb.Flex->GloveSurface;
                if(Ready && Leg)Ready=!!Limb.Flex->FootRig;
                if(Ready && G.Part==TEXT("skirt"))
                {
                    Limb.Flex->NightSkirt=MakeUnique<FOrraNightSkirt>();
                    Ready=Limb.Flex->NightSkirt->Bind(M,Limb.Flex->Strips);
                }
                if(Ready && Torso)
                {
                    Limb.Flex->Yoke=MakeUnique<FOrraNightYoke>();
                    Ready=Limb.Flex->Yoke->Bind(Limb.Flex->Strips,FParse::Param(FCommandLine::Get(),TEXT("YardStrands")));
                }
                if(!Ready)
                {
                    UE_LOG(LogTemp,Error,TEXT("ORRA NIGHT required Blender binding failed for Nell %s"),*G.Part);
                    SetActorTickEnabled(false);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
            if(Fanlight && Id<0 && Limb.Flex && (G.Part==TEXT("body") || G.Part.StartsWith(TEXT("arm"))))
            {
                int32 Edges=0;
                for(auto& Strip:Limb.Flex->Strips)
                {
                    const auto* Section=M->GetProcMeshSection(Strip.Slot);
                    const auto* Paint=M->GetMaterial(Strip.Slot);
                    if(!Section || !Paint || Strip.Bind.Num()!=Section->ProcVertexBuffer.Num())continue;
                    for(const auto Style : {EOrraFinish::Cloth,EOrraFinish::Wool,EOrraFinish::Silk,EOrraFinish::Cotton})
                        if(Paint==Rig.Paints.FindRef(int(Style)))
                        {
                            Strip.Weave.Fit(*Section,G.Part.StartsWith(TEXT("arm")));
                            Edges+=Strip.Weave.Edges.Num();
                            break;
                        }
                }
                UE_LOG(LogTemp,Display,TEXT("FANLIGHT garment %s %d edges"),*G.Part,Edges);
            }
            if(Id<0 && G.Part==TEXT("skirt") && Limb.Flex)
            {
                for(auto& Strip:Limb.Flex->Strips)
                {
                    const auto* Paint=M->GetMaterial(Strip.Slot);
                    for(const auto Style : {EOrraFinish::Cloth,EOrraFinish::Wool,EOrraFinish::Silk,EOrraFinish::Cotton})
                        if(Paint && Paint==Rig.Paints.FindRef(int(Style)))
                        {
                            Strip.BindDye(*M->GetProcMeshSection(Strip.Slot));
                            break;
                        }
                }
            }
        }
        if(Id<0)
            Rig.Parts.StableSort([](const FOrraLimb& A,const FOrraLimb& B)
                {
                    // Legs shape the skirt, then the near hand rests on its folds.
                    auto Order=[](const FString& K){return K==TEXT("head")?3:K==TEXT("armL")?2:K==TEXT("skirt")?1:0;};
                    return Order(A.Key)<Order(B.Key);
                });
    }
    if(Sim.Yard)
    {
        // The shared hanging-cloth component carries the processional drops in the arcade.
        PallMesh=Mesh(Fanlight?CastBase:Base);
        PallMesh->SetVisibility(Fanlight);
    }
    else
    {
    #include "OrraTraces.inl"
    #include "OrraPatina.inl"
    FGeo Canal;
    for(int y=0;y<=128;y++)for(int x=0;x<=118;x++)
    {
        int32 i=Canal.P.Num();
        Canal.V({1500.+x*50,y*50.-3200,-81},FVector::UpVector,{.031,.118,.135,0});
        if(x && y)Canal.Ind.Append({i-120,i-1,i,i-120,i,i-119});
    }
    CanalSurface=Mesh(Water);CanalSurface->SetCastShadow(false);Canal.Apply(CanalSurface);
    CanalPoints=MoveTemp(Canal.P); CanalColors=MoveTemp(Canal.C); CanalNormals=MoveTemp(Canal.N);
    FGeo Canopy;
    for(int k=-20;k<20;k++)
    {
        auto Cloth=[](int x,int s){return FVector(100*x,1570*s,165*FMath::Cos(x*.32f)+20*FMath::Sin(x*2.f));};
        Canopy.Face(Cloth(k,-1),Cloth(k,1),Cloth(k+1,1),Cloth(k+1,-1),FLinearColor(.048,.025,.047,0));
        for(int s:{-1,1})
        {
            FVector Edge=Cloth(k,s);
            Canopy.Line(Edge,Cloth(k+1,s),5,FLinearColor(.31,.15,.045,0));
            auto Hem=[&](int x){
                return Cloth(x,s)-FVector(0,0,310+147*FMath::Sin(PI*((x+20)%5)/5.f));};
            Canopy.Face(Edge,Cloth(k+1,s),Hem(k+1),Hem(k),{.11,.024,.045,0});
            Canopy.Line(Hem(k),Hem(k+1),6,{.47,.22,.046,.022});
            Canopy.Line(Hem(k),Hem(k)-FVector(0,0,k%5?46:281),3,{.58,.36,.082,.041});
            if(k%5==0)
            {
                Canopy.Line(Edge,Edge+FVector(0,0,1520),5,{.22,.16,.09,0});
                Canopy.Ring(Hem(k)-FVector(0,0,300),27,4,{.95,.71,.28,.094},0,360,true,90);
            }
        }
    }
    PallLocation=Sim.RoofCenter();PallMesh=Mesh(Base,PallLocation); Finish.Surface(Canopy,PallMesh,TEXT("pall"));
    // Iron mains connect the cistern, submerged valve and railway sprinklers.
    FGeo Pipes;
    const FLinearColor Rust(.225,.089,.037,0), Brass(.42,.27,.087,0), Soot(.04,.056,.068,0);
    auto Main=[&](FVector A,FVector B,float Radius)
    {
        FVector Axis=(B-A).GetSafeNormal(), V,W;
        Axis.FindBestAxisVectors(V,W);
        auto Cuff=[&](FVector P,float R,FLinearColor Color,double Thickness)
        {
            for(int k=0;k<12;k++)
            {
                auto Outer=[&](float T){return P+(V*FMath::Cos(T)+W*FMath::Sin(T))*R;};
                FVector X=Outer(PI*k/6), Y=Outer(PI*(k+1)/6);
                Pipes.Face(X,Y,Y+Axis*Thickness,X+Axis*Thickness,Color);
            }
        };
        Cuff(A,Radius,Rust,FVector::Distance(A,B));
        int Num=FMath::CeilToInt((B-A).Size()/270);
        for(int i=0;i<=Num;i++)Cuff(FMath::Lerp(A,B,double(i)/Num),Radius*1.32f,Brass,14);
    };
    const FVector Bend[]={{5840,-5580,906},{5840,-5580,1260},{5840,-3560,1260},{5840,-3560,116},
        {4900,-3560,116},{4900,-2610,116},{4900,-2610,-532},{4900,1600,-532},
        {4270,1600,-532},{4270,1600,-634},{5230,1600,-634},{5230,2900,-634},{5230,2900,1385},{5230,6020,1385}};
    for(int i=1;i<UE_ARRAY_COUNT(Bend);i++) Main(Bend[i-1],Bend[i],24);
    for(int j=0;j<4;j++)
    {
        double Y=3360+j*850.;
        Main({3140,Y,1385},{5680,Y,1385},10);
        for(int k=0;k<6;k++)
        {
            FVector B(3160.+k*465,Y,1339);
            Pipes.Box(B+FVector(0,0,20),{12,12,49},FRotator::ZeroRotator,Soot);
            Pipes.Ring(B,28,6,Brass);
        }
    }
    for(int k=0;k<24;k++)
    {
        auto Rim=[](int i){return FVector(5850,-5370,902)+Forward(i*15)*109;};
        const FVector Up(0,0,327);
        Pipes.Face(Rim(k),Rim(k+1),Rim(k+1)+Up,Rim(k)+Up,k%2?Rust:Soot);
    }
    for(int k=0;k<5;k++)Pipes.Ring({5850,-5370,912.+k*79},110,6,Brass);
    Finish.Surface(Pipes,Mesh(Base),TEXT("pipes"),EOrraFinish::Metal);
    Light({4280,1610,-390},FLinearColor(.19,.74,.8),2600,820);
    Light({-2670,520,1290},Amber,3900,700);
    Light({11150,-210,1630},FLinearColor(.66,.76,1),19900,1340);
    for(auto& A:Sim.Anchors)
    {
        FGeo G;FVector P=A.Pos;
        G.Box(P+FVector(0,0,64),{10,10,128},FRotator::ZeroRotator,{.27,.15,.05,0});
        for(int j=0;j<2;j++)G.Ring(P+FVector(0,0,154),31,3,{.79,.47,.16,.115},0,360,true,j*90);
        FMesh* M=Mesh(Base);G.Apply(M);Gated(M,A.Gate);
    }
    for(const auto& P:Sim.Props)
    {
        FString Key=TEXT("book");
        if(P.Kind==EProp::Rest)Key=TEXT("shelter");
        if(P.Kind==EProp::Cache)Key=TEXT("coffin");
        if(P.Kind==EProp::Winch || P.Kind==EProp::Tank || P.Kind==EProp::Valve || P.Kind==EProp::Trap) Key=TEXT("winch");
        FGeo G=Library.FindChecked(Key)[0];
        FLinearColor Lamp=P.Kind==EProp::Rest?FLinearColor(.17,.8,.66,.136):FLinearColor(.74,.44,.14,.07);
        for (int k=0;k<4;k++)G.Ring({0,0,2},58,1.24f,Lamp,90*k+12,90*k+78);
        if(P.Kind==EProp::Note || P.Kind==EProp::Letter)
            Light(P.Pos+FVector(-32,22,133),FLinearColor(1,.53,.25),118,226,false,.1f);
        if(P.Kind==EProp::Rest) Light(P.Pos+FVector(0,0,147),Amber,1100,602);
        auto* M=Mesh(Base,P.Pos);Finish.Surface(G,M,Key); M->SetRelativeRotation(FRotator(0,165,0));Markers.Add(M);
    }
    }
    Effects=Mesh(CastBase); Effects->SetCastShadow(false);
    Vapor=Mesh(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Mist.M_Mist")));
    Vapor->SetCastShadow(false);
    Shadows=Mesh(Veil); Shadows->SetCastShadow(false);
    for(auto* Particles:{Effects,Shadows,Vapor})Particles->SetVisibleInRayTracing(false);
}


void AOrraPawn::HoldStrands()
{
    TInlineComponentArray<UOrraStrandMesh*> Strands(this);
    for(auto* Tubes:Strands)Tubes->HoldPose();
    if(Rigs.IsEmpty())return;
    for(auto& Part:Rigs[0].Parts)if(Part.Key==TEXT("head") && Part.Mesh && Part.Flex)
    {
        for(auto& Strip:Part.Flex->Strips)if(Strip.Night)
            Strip.Velocity.Hold(Part.Mesh,Strip.Slot,Strip.Night->Count==180487);
        if(auto& Tongue=Part.Flex->Tongue)Tongue->Velocity.Hold(Part.Mesh,Tongue->Slot);
    }
}

void AOrraPawn::DrawWorld(float Dt)
{
    auto& S=Sim;auto& N=S.Nell;
    const float Time=S.Time;
    const bool Fanlight=S.Yard && OrraFanlight::Enabled();
    const float WindowFalloff=FMath::SmoothStep(52.f,238.f,float(FVector::Dist2D(N.Pos,FVector(-155,0,0))));
    if(!Fanlight)Glow->SetIntensity(S.Yard?138.f*WindowFalloff+41.f*PortraitMix:S.ShadowTaken()?18.f:192.f);
    if(S.Yard && !Fanlight)
    {
        const FVector Centre=N.Pos+FVector(0,0,149.-28.*S.StrideCrouch);
        auto Place=[&](URectLightComponent* Panel,FVector Arm,float Power)
        {
            Panel->SetWorldLocationAndRotation(Centre+Arm,(-Arm).Rotation());
            Panel->SetIntensity(Power);
        };
        // Maintain the direction of the window and opposing lantern bank as
        // the camera orbits. Crossfade where their stationary sources fall off.
        Place(WindowKey,{112,63,59},1390.f*WindowFalloff+590.f*PortraitMix);
        Place(WindowRim,{-57,89,50},1070.f*WindowFalloff+680.f*PortraitMix);
        Place(EyeLight,{114,28,31},9.f+46.f*WindowFalloff+43.f*PortraitMix);
    }
    const float LampHeading=S.Yard?-128.f:NellStudy?-45.f:Yaw;
    if(!Fanlight)Glow->SetWorldLocation(N.Pos+FVector(0,0,205)-Forward(LampHeading)*93+Forward(LampHeading+90)*98);
    for(const auto& Pair:Gates)Pair.Key->SetVisibility(S.On(Pair.Value));
    for(int j=0;j<Markers.Num();j++)Markers[j]->SetVisibility(!S.Props[j].Used);
    FGeo G, Shade, Mist;
    if(!S.Yard)
    {
    #include "OrraWeather.inl"
    }
    else if(Fanlight)
    {
        #include "OrraFanlightAir.inl"
        #include "OrraFanlightStandards.inl"
    }
    const FLinearColor White(.62,.77,.9,.18),Red(.94,.12,.042,.48),Gold(.89,.46,.15,.45);
    #include "OrraImpact.inl"
    #include "OrraDebris.inl"
    #include "OrraContactFX.inl"
    double SignalRange=2300.*2300.;
    for(int j=0;j<Rigs.Num();j++)
    {
        auto& R=Rigs[j];auto* E=j?&S.Enemies[j-1]:nullptr;
        FVector Pos=E?E->Pos:N.Pos;
        const bool Dead=E?E->HP<=0:N.HP<=0;
        const bool Statue=E && E->Kind==EKind::Gutter && !E->Present;
        const bool Show=!E || Statue || (E->Present && (E->Kind!=EKind::Hearse || S.Arrived()));
        const bool Cloak=E && !E->Visible && !Dead;
        if(Cloak)
        {
            G.Ring(Pos+FVector(0,0,10),85+18*FMath::Sin(Time*5),2,White);
            for(int k=0;k<8;k++)
            {
                FVector A=Pos+Forward(k*45)*72+FVector(0,0,70+65*FMath::Sin(Time*4+k));
                G.Line(A,A+FVector(0,0,18),1.4,White);
            }
        }
        const bool LargeFrame=E && E->Boss() && E->Kind!=EKind::Paper && E->Kind!=EKind::Vesper;
        if(!Dead){R.CollapseAt=-1;R.FinalPoseAtContact.Reset();}
        else if(R.CollapseAt<0)
        {
            R.CollapseAt=Time;
            for(auto& Limb:R.Parts)R.FinalPoseAtContact.Add(Limb.Mesh->GetRelativeTransform());
        }
        const float Fallen=Dead?FMath::Clamp((Time-R.CollapseAt)/(LargeFrame?.76f:.48f),0.f,1.f):0.f;
        bool Visible=Show && !Cloak && !(Dead && E && E->Boss() && Time-R.CollapseAt>1.3f);
        if(E && E->Home.X>7000 && !S.TrainWon) Visible=false;
        if(!Visible || FVector::DistSquared(Pos,N.Pos)>4800.*4800.)
        {for(auto& Part:R.Parts)Part.Mesh->SetVisibility(false,true);continue;}
        // Contact shadows in the lamp pools.
        const float Floor=S.Ground(Pos,30);
        if((E || (!Fanlight && !S.ShadowTaken())) && Floor> -690 && Pos.Z-Floor<330 && !(E && E->Kind==EKind::Shade))
        {
            const float Width=E?FMath::Clamp(S.BodyRadius(*E)*.94f,37.f,192.f):38.f;
            for(int jx=0;jx<2;jx++)
            {
                const float Radius=Width*(jx?.82f:1.21f);
                auto Patch=[&](FVector P){
                    float Level=S.Ground(P,43);
                    P.Z=FMath::Abs(Level-Floor)<45?Level+2+jx:Floor+2+jx;
                    return P;
                };
                auto Edge=[&](int i){return Patch(Pos+Forward(22.5f*i)*Radius);};
                for(int i=0;i<16;i+=2) Shade.Face(Patch(Pos),Edge(i),Edge(i+1),Edge(i+2),{.002,.003,.006,Fanlight?.41f:0.f});
            }
        }
        float ActorYaw=E?E->Yaw:N.Yaw;
        float Travel=FVector::Dist2D(R.Last,Pos);
        const bool CutPose=R.FirstPose || Travel>136.f;
        const FVector Velocity=CutPose?(E?FVector::ZeroVector:N.Vel):E||S.Yard?(Pos-R.Last)/FMath::Max(.003f,Dt):N.Vel;
        const FVector Inertia=CutPose?FVector::ZeroVector:(Velocity-R.BodyVelocity)/FMath::Max(.003f,Dt);
        R.BodyVelocity=Velocity;
        R.Gait+=FMath::Min(Travel,22.f)*.024f; R.Last=Pos;
        float Walk=FMath::Min(1.f,Travel/FMath::Max(.2f,Dt*216.f));
        float Beat=FMath::Sin(R.Gait)*Walk;
        const bool Wind=E && E->State==EAct::Wind;
        const bool Swing=E && E->State==EAct::Swing;
        float T=E && E->Duration>0?1-E->Timer/E->Duration:S.StrikeTime>0?1-S.Strike/S.StrikeTime:0;
        float Attack=E?(Swing?FMath::Cos(PI*T):Wind?-T:0):S.Strike>0?FMath::Sin(2*PI*(T-.12f)):0;
        const bool Guard=E?E->Guarding:N.Block || (S.Yard && S.Parry>0);
        const bool Hit=E?E->HitFlash>.08f:S.HurtFlash>.28f;
        const bool Air=!E && !N.Grounded;
        FLinearColor Tint=Hit?FLinearColor(1.21,.58,.54):Wind?FLinearColor(1.12,1.02,.92):FLinearColor::White;
        if(Statue)Tint=FLinearColor(.32,.33,.34);
        const bool Drenched=(!E && N.Swimming) || (E && (E->Kind==EKind::Drowned || E->Kind==EKind::Veil));
        const bool Raining=S.Wet(Pos);
        const float Saturation=Drenched?1.f:Raining?(.57f+.4f*S.RainStrength()):0.f;
        const float DryingRate=R.Soak>Saturation?.048f:Drenched?2.f:.34f;
        R.Soak=R.FirstPose?Saturation:FMath::FInterpConstantTo(R.Soak,Saturation,Dt,DryingRate);
        // Upper fabric drives the shared water film. The hem receives its
        // own rest-space shade inside FOrraFlex, including partial immersion.
        if(S.Yard && !E)R.Soak=S.Fabric.Upper;
        if(S.Yard && !E)
        {
            if(CutPose)R.Grime=0;
            const float Rub=N.Grounded?FMath::Min(1.f,float(N.Vel.Size2D())/540.f):0.f;
            const float PickUp=.028f*Rub+((S.Dash>0 && S.DodgeStyle==FOrraSim::EDodge::Roll)?.24f:0.f);
            R.Grime=FMath::Clamp(R.Grime+Dt*(PickUp*(1-R.Grime)-.32f*S.SurfaceFilm*R.Grime),0.f,1.f);
        }
        for(auto& Paint:R.Paints)
        {
            FLinearColor Pigment=Tint;
            if(!E)
            {
                // Only the face has the painted vascular mask. The fitted
                // costume covers the chest. Reserve generic skin tint for exposed body sections.
                const float Flush=S.SkinFlush;
                if(Paint.Key==int(EOrraFinish::NellFace))
                    Paint.Value->SetScalarParameterValue(TEXT("BlushStrength"),.30f+.21f*Flush);
                if(Paint.Key==int(EOrraFinish::Skin))
                    Pigment*=FLinearColor(1.f+.105f*Flush,1.f-.072f*Flush,1.f-.065f*Flush);
            }
            Paint.Value->SetVectorParameterValue(TEXT("Tint"),Pigment);
            if(Paint.Key!=0)Paint.Value->SetScalarParameterValue(TEXT("Soak"),R.Soak);
            if(Fanlight && !E)
            {
                const int Style=Paint.Key%int(EOrraFinish::Total);
                if(Style==int(EOrraFinish::NellFace) || Style==int(EOrraFinish::Lip))
                {
                    // Carbon deposition and natural sebum are independent.
                    Paint.Value->SetScalarParameterValue(TEXT("CoalSmoke"),.32f*R.Grime);
                }
                if(Style==int(EOrraFinish::Eye))
                {
                    Paint.Value->SetScalarParameterValue(TEXT("WindowReturn"),.82f);
                    Paint.Value->SetScalarParameterValue(TEXT("IrisGain"),1.17f);
                }
                if(Style==int(EOrraFinish::Tress))
                {
                    // Soften point glints while preserving the Night longitudinal lobe.
                    Paint.Value->SetScalarParameterValue(TEXT("FibreCoat"),.119f);
                    Paint.Value->SetScalarParameterValue(TEXT("LightFibreReturn"),.54f);
                    Paint.Value->SetVectorParameterValue(TEXT("CopperTransmission"),FLinearColor(2.46,2.02,.52,1));
                }
            }
            if(!E)FFinishes::YardFinish(Paint.Key%int(EOrraFinish::Total),Paint.Value,S.Fabric,S.SurfaceFilm,S.BootWater,R.Winded,R.Grime);
        }
        float Lean=Hit?9:0;
        if(!E && (N.Sneak || N.Swimming)) Lean-=N.Swimming?47:16;
        if(E && E->State==EAct::Stun)Lean-=21;
        // In the yard all reaction weight belongs to the pelvis pass.
        // Leaning the entire actor from its origin makes both feet skate.
        if(S.Yard || (!E && S.SharedMotion()))Lean=0;
        if(E && E->Kind==EKind::Shade)Pos.Z+=14*FMath::Sin(Time*2);
        if(E && !S.Yard && !Statue && !Dead)Pos.Z+=FMath::Abs(Beat)*4 + 1.25*FMath::Sin(Time*3+j);
        if(Dead)
        {
            const float BounceBack=FMath::Sin(Fallen*PI*1.16f)*Fallen;
            Pos.Z+=Fallen*(LargeFrame?-139.f:24.f)+17*BounceBack;
            Lean=LargeFrame?-9*Fallen:-88*Fallen;
        }
        if(N.Swimming && !E)Pos.Z+=28;
        const float MotionDt=S.HitPause>0?0.f:Dt;
        auto& M=R.Motion;
        if(!E)
        {
            // Game logic can acquire a target immediately. The rendered
            // body still has to plant a foot and build angular velocity.
            if(CutPose)
            {
                M.Reset(ActorYaw,FMath::SmoothStep(0.f,116.f,float(N.Vel.Size2D())),Guard,N.Sneak);
                R.Swerve=R.Hair=R.HairVelocity=R.Hem=R.HemVelocity=0;
            }
            const bool Urgent=S.Attached() || S.Strike>0 || S.Dash>0 || S.HookLeft>0;
            ActorYaw=M.Facing.TurnTo(ActorYaw,Urgent?32.f:15.5f,Urgent?890.f:345.f,MotionDt);
            R.Presence.Step(S,MotionDt,CutPose);
            const bool Locked=S.Target>=0 && R.Presence.Subject==S.Target;
            M.Focus.Step(Locked?1.f:0.f,17.f,MotionDt);
            M.Propulsion.Step(S.MoveDrive,18.f,MotionDt);
            M.SideLoad.Step(S.TurnDrive,16.f,MotionDt);
        }
        const FQuat Whole=FRotator(Lean,ActorYaw,0).Quaternion();
        // Secondary motion lives on the character clock, including hit pauses.
        if(CutPose){R.LastHeading=ActorYaw;R.FirstPose=false;}
        const float TurnRate=FMath::Clamp(FMath::FindDeltaAngleDegrees(R.LastHeading,ActorYaw)/FMath::Max(.002f,Dt),-350.f,350.f);
        R.LastHeading=ActorYaw;
        R.Swerve=FMath::FInterpTo(R.Swerve,TurnRate*.039f,MotionDt,7.f);
        auto Spring=[&](float Goal,float& X,float& V,float Hz)
        {
            float Step=MotionDt*.25f;
            for(int k=0;k<4;k++)
            {
                V+=Step*(Hz*Hz*(Goal-X)-1.36f*Hz*V);
                X+=V*Step;
            }
        };
        float FabricSpeed=E?Walk*.75f:float(N.Vel.Size2D())/660.f;
        Spring((S.Yard && !E?0:6*FabricSpeed)+(E?3*Beat:4*M.Propulsion.Value+3*M.SideLoad.Value)+3*FMath::Sin(2.7f*Time+j),R.Hem,R.HemVelocity,12);
        Spring(17*FabricSpeed+(E?0:6*M.Propulsion.Value+FMath::Clamp(float(N.Vel.Z)*-.022f,-9.f,13.f)),R.Hair,R.HairVelocity,16);
        if(!E)
        {
            // Passing round the front with the camera cannot flip Nell's
            // gaze from one shoulder to the other. Let her follow the path.
            const float DeltaLook=FMath::FindDeltaAngleDegrees(ActorYaw,S.Target>=0?N.Yaw:(YardRecord && YardRunStudy?148.f:Yaw));
            const float Follow=S.Yard?1.f-FMath::SmoothStep(49.f,104.f,FMath::Abs(DeltaLook)):1.f;
            float Aim=Preview?0.f:Follow*FMath::Clamp(DeltaLook,-52.f,52.f);
            if(S.Yard && S.Target<0 && !R.Presence.Engaged && !YardRunStudy)
            {
                // Never look around merely because the viewer orbits the
                // camera. Acquire a turn ahead of the chest, but don't try
                // to follow a backstep through the back of the head.
                Aim=Orra::TravelLook(S,ActorYaw);
            }
            if(CutPose){R.LookAhead=R.HeadTrack=R.ChestTrack=0;for(auto& Foot:R.Feet)Foot={};}
            R.LookAhead+=(Aim-R.LookAhead)*(1-FMath::Exp(-MotionDt*24.f));
            R.HeadTrack=M.Attention.Step(R.LookAhead,16.f,MotionDt);
            R.ChestTrack+=(R.HeadTrack-R.ChestTrack)*(1-FMath::Exp(-MotionDt*5.1f));
            // A shorter intake, a soft pause and a longer release. Keep the
            // phase continuous even when effort refills or a sprint ends.
            if(CutPose)
            {
                R.BreathPhase=R.Winded=R.CollarLift=0;
                R.BreathPace=R.BreathDepth=1;
                R.BreathDraw=FRandomStream(3301);
            }
            const float Demand=FMath::Max(Orra::FPresence::Demand(S),S.Effort.Breath);
            M.Exertion.Step(Demand,12.f,MotionDt);
            R.Winded+=(Demand-R.Winded)*(1-FMath::Exp(-MotionDt*(Demand>R.Winded?1.58f:.31f)));
            const float Frequency=(.239f+.212f*R.Winded+.265f*S.Effort.Breath+.047f*R.Presence.Vigilance+.014f*FMath::Sin(Time*.78f))*R.BreathPace;
            const float NextPhase=R.BreathPhase+Frequency*MotionDt;
            R.BreathPhase=FMath::Fmod(NextPhase,1.f);
            // No two resting breaths are alike. As each one ends draw the
            // next pace and depth, and now and then a slow full breath.
            // Effort steadies both. A recorded take keeps its own intake.
            if(R.Mind.FaceTrack>.001f || R.Mind.FollowingTake || TurnFrame>0. || GloveFrame>0.)
                R.BreathPace=R.BreathDepth=1;
            else if(NextPhase>=1.f)
            {
                const float BreathQuiet=1.f-FMath::Clamp(2.f*FMath::Max(R.Winded,S.Effort.Breath),0.f,1.f);
                const float SighDraw=R.BreathDraw.FRand();
                const float PaceDraw=R.BreathDraw.FRandRange(.78f,1.27f);
                const float DepthDraw=R.BreathDraw.FRandRange(.64f,.98f);
                const bool Sigh=SighDraw<.033f*BreathQuiet;
                R.BreathPace=Sigh?.72f:FMath::Lerp(1.f,PaceDraw,BreathQuiet);
                R.BreathDepth=Sigh?1.f:FMath::Lerp(1.f,DepthDraw,BreathQuiet);
            }
            R.LungVolume=R.BreathDepth*FMath::SmoothStep(.025f,.371f,R.BreathPhase)*
                (1-FMath::SmoothStep(.422f,.976f,R.BreathPhase));
            if(!NellStudy)
            {
                R.Mind.Step(Time,MotionDt,M.Exertion.Value,R.Winded,R.LungVolume,
                    FMath::Max(M.Focus.Value,R.Presence.Vigilance),R.LookAhead,CutPose);
                // Approximate incident illumination before camera exposure. No
                // dependence on the grade, rendering history or viewport size.
                const FVector Sight=N.Pos+FVector(0,0,155.-29.*S.StrideCrouch);
                const FVector Facing=Forward(ActorYaw);
                float Radiance=.08f+.32f*(1.f-WindowFalloff)+.12f*PortraitMix;
                FVector Incident=FVector(112,63,59).GetSafeNormal()*Radiance;
                if(Fanlight)OrraFanlight::ReadLight(S,Sight,Facing,Radiance,Incident);
                for(auto* Source:PracticalLights)
                {
                    if(Source==Glow || !Source->IsVisible())continue;
                    const FVector To=Source->GetComponentLocation()-Sight;
                    const float R2=float(To.SizeSquared());
                    const float Radius=Source->AttenuationRadius;
                    if(R2>=Radius*Radius || Radius<=0)continue;
                    if(Fanlight && !S.Clear(Sight,Source->GetComponentLocation()))continue;
                    const float Cosine=FMath::Max(0.f,float(Facing|To.GetSafeNormal()));
                    const float Contribution=Source->Intensity*(.15f+.85f*Cosine)*
                        FMath::Square(1.f-R2/(Radius*Radius))/(1600.f+R2);
                    Radiance+=Contribution;
                    Incident+=To.GetSafeNormal()*Contribution;
                }
                Incident.Normalize();
                if(Fanlight && YardRecord && !E && YardFrame%30==0)
                    UE_LOG(LogTemp,Display,TEXT("FANLIGHT incident %d %.4f %.4f %.4f %.4f"),YardFrame,Radiance,Incident.X,Incident.Y,Incident.Z);
                for(auto& Paint:R.Paints)
                    if(Paint.Key%int(EOrraFinish::Total)==int(EOrraFinish::Eye))
                        Paint.Value->SetVectorParameterValue(TEXT("EyeKeyDirection"),
                            FLinearColor(Incident.X,Incident.Y,Incident.Z,1.f));
                if(auto* FibreFinish=R.Paints.FindRef(int(EOrraFinish::Tress)))
                    FibreFinish->SetVectorParameterValue(TEXT("FibreIncident"),
                        FLinearColor(Incident.X,Incident.Y,Incident.Z,1.f));
                R.Mind.AdaptPupil(1.f-FMath::Exp(-2.f*Radiance),MotionDt,CutPose);
                {
                    const bool Waiting=!Dead && N.Grounded && !S.Attached() && S.SpringTime<=0 && N.Vel.Size2D()<9
                        && !Guard && S.Dash<=0 && S.Strike<=0 && S.Stun<=0 && !R.Presence.Engaged
                        && !N.Swimming && !N.Sneak && !S.Mantle && S.Landing<=0 && S.Drink<=0;
                    if(TurnFrame>0.)
                    {
                        // The turn was authored on the same timeline as
                        // Listening. Sample its underlying expression and
                        // breath at the same time as the thoracic turn.
                        R.Mind.Frame=float(TurnFrame);
                        R.Mind.Track=OrraWindow::AtFrame(R.Mind.Frame);
                        R.Mind.FaceTrack=R.Mind.BlendTrack=1.f;
                        R.Mind.RestFrame=R.Mind.Frame;
                        R.Mind.RestTrack=1.f;
                    }
                    else
                    {
                        // Settle secondary motion without running ahead of
                        // the first authored eyelid and expression sample.
                        const bool Preroll=YardRecord && YardFrame<0 && (FParse::Param(FCommandLine::Get(),TEXT("YardListening")) ||
                            FParse::Param(FCommandLine::Get(),TEXT("YardQuiet")));
                        const bool Reference=YardRecord && YardPerformance &&
                            !FParse::Param(FCommandLine::Get(),TEXT("YardWalk")) &&
                            !FParse::Param(FCommandLine::Get(),TEXT("YardQuiet"));
                        const bool Leisure=S.Yard && Waiting && !Reference && GloveFrame<=0. &&
                            M.Focus.Value<.01f && R.Presence.Vigilance<.05f && R.Winded<.225f && S.Effort.Heavy()<.35f && S.Effort.Imbalance()<.35f && S.Effort.Breath<.22f &&
                            R.Mind.FaceTrack<.001f && S.Parry<=0 && !N.Block;
                        R.Idle.Step(MotionDt,Leisure,!S.YardShieldHeld,!S.YardSwordHeld,CutPose || Preroll);
                        R.Mind.GestureLook=R.Idle.Look;
                        if(YardRecord && YardFrame>=0)
                            UE_LOG(LogTemp,Display,TEXT("YARD_GESTURE %d %d %.6f %.6f %.6f"),
                                YardFrame,int(R.Idle.Kind),R.Idle.Blend,R.Idle.Look.X,R.Idle.Look.Y);
                        R.Mind.ListenToYard(MotionDt,Waiting,CutPose || Preroll,Reference);
                        R.Mind.Respond(R.Presence.Vigilance,Orra::FPresence::Recovery(R.Winded),R.LungVolume);
                    }
                    const float Intake=FMath::Clamp(R.Mind.Track.Expansion*3.31f,0.f,1.f);
                    R.LungVolume=FMath::Lerp(R.LungVolume,Intake,R.Mind.FaceTrack*(1-.88f*R.Winded));
                    for(auto& Piece:R.Parts)if(Piece.Key==TEXT("head") && Piece.Flex)
                    {
                        Piece.Flex->Expression.Step(MotionDt,R.BreathPhase,M.Exertion.Value,
                            FMath::Max(S.Effort.Breath,R.Winded),FMath::Max(M.Focus.Value,R.Presence.Vigilance),
                            S.Landing>0.f || S.DashRollTime>=0.f,R.Mind,CutPose || Dead);
                        break;
                    }
                }
            }
            R.CollarLift+=(R.LungVolume-R.CollarLift)*(1-FMath::Exp(-MotionDt*7.7f));
            if(YardRecord && YardFrame>=0 && FParse::Param(FCommandLine::Get(),TEXT("YardDashJump")))
                UE_LOG(LogTemp,Display,TEXT("YARD_BREATH %d %.6f %.6f %.6f %.6f %.6f"),
                    YardFrame,Frequency,R.BreathPhase,R.LungVolume,R.CollarLift,R.Winded);
        }
        else if(E->Kind==EKind::Hearse)
        {
            const float Brake=float(Whole.UnrotateVector(Inertia).X);
            const float Demand=FMath::Clamp(.00036f*Brake,-1.45f,1.45f);
            // Oil damper with a hard stop. Negative pitch compresses the front.
            for(int k=0;k<5;++k)
            {
                const float Delta=.2f*MotionDt;
                R.Damper+=Delta*(183*(Demand-R.Compression)-10*R.Damper);
                R.Compression=FMath::Clamp(R.Compression+Delta*R.Damper,-1.8f,1.8f);
            }
        }
        // Sample the rehearsal partner once for all parts. The wind-up
        // includes approach to the cue. Contact is shared with the input,
        // sound and hit stop, then the pose relaxes past it.
        const float CueIn=S.Yard && E && Wind?1-FMath::SmoothStep(0.f,.14f,E->Timer):0.f;
        const float CueAge=E?FMath::Max(0.f,E->Duration-E->Timer):0.f;
        const bool Replied=E && E->State==EAct::Stun && S.ImpactType==3 && S.ImpactLeft>0;
        const float CueOut=Swing || Replied?1-FMath::SmoothStep(.024f,.248f,CueAge):0.f;
        const float CuePose=CueIn+CueOut;
        const float CueLift=Wind?FMath::SmoothStep(0.f,.55f,T)*(1-CueIn):0.f;
        // The authored prop has its own draw sections. Evaluate the hand
        // first, independent of the ordering of parts in the cast archive.
        UProceduralMeshComponent* Heirloom=nullptr;
        FTransform PalmWorld=FTransform::Identity;
        // Pressure on the fitted toes and the final lift of the rig must
        // agree on where the unsupported part of the stride begins.
        const float DashStrideLift=S.DashRollTime>=0?FMath::SmoothStep(.56f,.70f,S.DashRollTime):
            !S.DashJump?1.f:S.SpringLeft>0?FMath::SmoothStep(-.004f,.045f,S.SpringTime-S.SpringLeft):
            FMath::SmoothStep(.09f,.18f,FOrraSim::YardLanding-S.Landing);
        double YardFloorOffset=-1.e5;
        const bool LeavingDeck=!E && S.SharedMotion() && !N.Grounded && !S.Attached() &&
            (S.SpringTime>0.f || (S.Dash>0.f && S.DodgeStyle==FOrraSim::EDodge::Step)) &&
            S.AirTime<.115f && N.Vel.Z>0. && !CutPose;
        const auto Listening=TurnFrame>0.?OrraNightTurn::AtFrame(TurnFrame):
            OrraNightIdle::AtFrame(R.Mind.Frame,R.Mind.BlendTrack);
        const auto HandTrack=OrraWindow::AtFrame(R.Mind.RestFrame);
        const auto HandPose=TurnFrame>0.?Listening:OrraNightIdle::AtFrame(R.Mind.RestFrame,R.Mind.RestTrack);
        const auto ColumnPose=OrraNightColumn::AtFrame(R.Mind.Frame,TurnFrame>0.,R.Mind.BlendTrack);
        float ListeningAlpha=0, YokeAlpha=0;
        FVector FinalJoints[4][3]{};
        int JointMask=0;
        FOrraLimb* EyePart=nullptr;
        FQuat EyeBend=FQuat::Identity,EyeTip=FQuat::Identity;
        float EyeBreathDebt=0,EyeListening=0,EyeYoke=0;
        FOrraLimb* BodicePart=nullptr;
        FQuat BodiceBend=FQuat::Identity,BodiceTip=FQuat::Identity;
        const FOrraLimbResponse* Arms[2]{};
        for(auto& Part:R.Parts)
        {
            if(!E && Part.Key==TEXT("sword")){Heirloom=Part.Mesh;continue;}
            if(!Part.Mesh->IsVisible())Part.Mesh->SetVisibility(true,true);
            float F=Part.Key.EndsWith(TEXT("L"))?1.f:-1.f;
            FRotator Rot=FRotator::ZeroRotator;
            FVector Offset=FVector::ZeroVector;
            FQuat LocalBend=FQuat::Identity, LocalTip=FQuat::Identity;
            FQuat SupportTurn=FQuat::Identity;
            FVector ColumnPivot=Pos+Whole.RotateVector(FVector(0,0,Orra::FYardSpine::Base));
            if(!Dead && !Statue)
            {
                if(Part.Key.StartsWith(TEXT("arm")))
                {
                    Rot.Pitch=F*Beat*26;
                    if(F>0 && Guard)Rot.Pitch+=62;
                    else if(F<0 && (Wind||Swing||(!E && S.Strike>0)))
                    {
                        Rot.Pitch=73+Attack*49;
                        Rot.Yaw=Attack*55;
                    }
                    else if(Air)Rot.Roll=F*47;
                }
                if(Part.Key.StartsWith(TEXT("leg")))Rot.Pitch=-F*Beat*32+(Air?F*18:0);
                if(Part.Key==TEXT("head"))Rot.Yaw=4*FMath::Sin(Time*1.6f+j);
                if(Part.Key==TEXT("skirt"))Rot.Roll=Beat*4;
                if(Part.Key==TEXT("extra"))Rot.Pitch=4*FMath::Sin(Time*3);
                #include "OrraMotion.inl"
                #include "OrraEnemyWeight.inl"
                #include "OrraNellMotion.inl"
            }
            if(Part.Flex)
            {
                #include "OrraJointMotion.inl"
                if(Part.Flex->Drapery)
                {
                    auto& Cloth=*Part.Flex->Drapery;
                    if(CutPose)Cloth.Reset();
                    // Hair guides live in the skull's local frame, including
                    // when only the neck turns and the boots stay planted.
                    const FQuat Basis=Cloth.Locks || !E ? Whole*Rot.Quaternion() : Whole;
                    float Spin=TurnRate;
                    if(Cloth.Locks)
                    {
                        const float Heading=float(Basis.Rotator().Yaw);
                        Spin=CutPose || MotionDt<=0 ? 0.f : FMath::Clamp(
                            FMath::FindDeltaAngleDegrees(R.LastHeadYaw,Heading)/MotionDt,-350.f,350.f);
                        R.LastHeadYaw=Heading;
                    }
                    const FVector WindVelocity=S.Breeze(Pos+FVector(0,0,128))*(1.f-StationView);
                    const bool AirCloth=!E && !Cloth.Locks;
                    FVector Carried=Velocity, Force=Inertia;
                    if(AirCloth && Part.Key==TEXT("skirt") && MotionDt>0)
                    {
                        // Separate the moving belt from actor translation. Filter
                        // its local velocity before differentiating for the folds.
                        const FVector Here=Pos+Whole.RotateVector(Offset+Part.Pivot)+
                            Basis.RotateVector(FVector(0,0,99)-Part.Pivot)-N.Pos;
                        const float Heading=Basis.Rotator().Yaw;
                        if(!BeltHistory || CutPose)
                        {
                            BeltOffset=Here; BeltSpeed=FVector::ZeroVector; BeltYaw=Heading;
                            BeltHistory=true;
                        }
                        const FVector Prev=BeltSpeed;
                        BeltSpeed+=((Here-BeltOffset)/MotionDt-BeltSpeed)*(1.-FMath::Exp(-26.*MotionDt));
                        const float Transfer=R.Column.WalkWeight;
                        Carried+=BeltSpeed*Transfer;
                        Force+=((BeltSpeed-Prev)/MotionDt).GetClampedToMaxSize(500.)*Transfer;
                        Spin=FMath::Lerp(Spin,FMath::Clamp(FMath::FindDeltaAngleDegrees(BeltYaw,Heading)/MotionDt,-350.f,350.f),Transfer);
                        BeltOffset=Here; BeltYaw=Heading;
                    }
                    const FOrraFabricAir Flow{Basis.UnrotateVector(Carried-WindVelocity),FMath::DegreesToRadians(Spin),S.HemGather};
                    if(!E && Cloth.Locks && !N.Swimming)
                    {
                        const FVector Tie(-13.8,0,155.-FOrraFace::HeadDrop);
                        const FVector RootWorld=Pos+Whole.RotateVector(Offset+Part.Pivot)+Basis.RotateVector(Tie-Part.Pivot);
                        BodyPins[0]=RootWorld+Basis.RotateVector(FVector(13.8,0,0));
                        BodyAxes[0]=Basis;
                        const FVector CollarAt=Part.Flex->NeckRoot+Part.Flex->CollarOffset-Tie;
                        if(Cloth.Night)
                        {
                            // Simulate against the same collar, sleeves and ribs that are drawn.
                            for(int Bone=1;Bone<=4;++Bone)
                                if(BodyAxes[Bone].IsNormalized())Cloth.Night->SetBody(Bone,BodyPins[Bone],BodyAxes[Bone]);
                        }
                        if(Cloth.Night && R.Idle.Touch && R.Idle.Uses(1))
                            Cloth.Night->SetGroomHand(R.Idle.Wrist,R.Idle.Palm,R.Idle.Tips);
                        Cloth.StepHair(MotionDt,Basis,RootWorld,Velocity,WindVelocity,CollarAt,
                            Part.Flex->CollarRotation,S.Yard?S.SurfaceFilm:R.Soak);
                        if(YardRecord && YardFrame>=0 && Cloth.HairFrame)
                        {
                            const auto& H=*Cloth.HairFrame;
                            if(Cloth.Night && R.Idle.Uses(1))
                                UE_LOG(LogTemp,Display,TEXT("YARD_TUCK %d %d %.5f %.5f %.5f"),
                                    YardFrame,Cloth.Night->GroomHandContacts,R.Idle.Tips.X-N.Pos.X,
                                    R.Idle.Tips.Y-N.Pos.Y,R.Idle.Tips.Z-N.Pos.Z);
                            UE_LOG(LogTemp,Display,TEXT("YARD_HAIR %d %.4f %d %.3f %.3f %.3f %.3f %.3f %.3f"),
                                YardFrame,H.MaxStretch,int(H.Contacts),H.PeakSpeed,H.Tip.X,H.Tip.Y,H.Tip.Z,
                                H.Knot.Size(),H.TempleTip.Size());
                        }
                        // Legacy speed-driven hinges would add a second swing.
                        LocalBend=LocalTip=FQuat::Identity;
                    }
                    else Cloth.Step(MotionDt,Time,Basis.UnrotateVector(AirCloth?Force:Inertia-WindVelocity*1.91),Spin,FabricSpeed,
                        E?Beat:float(R.StrideDrive.Size())*FMath::Sin(S.Gait),R.Soak,!E && N.Swimming,
                        Basis.UnrotateVector(WindVelocity),AirCloth?&Flow:nullptr,AirCloth?&S.Fabric:nullptr);
                }
                const float Effort=E?Wind||Swing?1.f:Walk:
                    FMath::Clamp(.8f*FabricSpeed+.65f*FMath::Max(S.Effort.Breath,S.Effort.Heavy())+
                    (S.Strike>0?.5f:.0f),0.f,1.f);
                if(!E && Part.Key==TEXT("armR"))
                {
                    auto& HandRig=Part.Flex->Fingers;
                    if(!HandRig)HandRig=MakeUnique<FOrraDigits>();
                    auto HandInput=FOrraDigits::Rest(HandTrack.R,HandPose.Side[1],R.Mind.RestTrack*YokeAlpha,YokeAlpha,
                        .07f+.25f*M.Exertion.Value,float(LocalTip.Rotator().Pitch)/48);
                    if(R.Idle.Uses(1))
                    {
                        // Let the fingers open before reaching the temple, then
                        // draw the two outside pads in as the wrist turns away.
                        const double Source=101.+30.*R.Idle.Stroke();
                        FOrraDigits::Gesture(HandInput,Source,R.Idle.Blend*YokeAlpha);
                    }
                    HandTrim[1].Apply(HandInput);
                    HandRig->Pose(1,HandInput,S.PalmLoad(false),FingerTrim[1],MotionDt,CutPose,YokeAlpha>=1.f);
                    if(R.Idle.Uses(1))
                    {
                        const auto& Limb=*Part.Flex;
                        const FQuat ArmQ=Rot.Quaternion();
                        const FQuat LowerQ=ArmQ*LocalBend;
                        const FQuat PalmQ=LowerQ*LocalTip;
                        const FVector Centre=Pos+Whole.RotateVector(Offset+Part.Pivot);
                        const FVector Wrist=Centre+Whole.RotateVector(ArmQ.RotateVector(Limb.Joint-Part.Pivot)+
                            LowerQ.RotateVector(Limb.Tip-Limb.Joint));
                        auto PosedPad=[&](int D,int Row,int Bone){
                            const auto& Node=HandRig->Palette[D][Row];
                            const FVector P=Node.Q.RotateVector(OrraHand::Positions[1][D][Bone])+Node.Offset;
                            return Wrist+Whole.RotateVector(PalmQ.RotateVector(P-Limb.Tip));
                        };
                        R.Idle.Wrist=Wrist;
                        R.Idle.Tips=(PosedPad(1,92,3)+PosedPad(2,92,3))*.5;
                        R.Idle.Palm=FMath::Lerp(Wrist,PosedPad(2,36,1),.58);
                        R.Idle.Touch=true;
                    }
                }
                if(!E && Part.Flex->LimbResponse)
                {
                    const auto& Tissue=*Part.Flex->LimbResponse;
                    if(Tissue.Arm)Arms[Tissue.Side]=&Tissue;
                    FOrraLimbResponse::FSupport Contact;
                    Contact.Body=Contact.Collar=Whole;
                    if(S.SharedMotion() && !Dead && !Statue)
                    {
                        const FQuat Frame=Whole*SupportTurn;
                        Contact.Body=Frame*(Tissue.Arm?R.Column.Sternum:R.Column.Link[0].Basis);
                        Contact.Collar=Contact.Body*R.Column.Collar[Tissue.Side].Basis;
                        Contact.SetColumn(R.Column,Frame,ColumnPivot);
                    }
                    else Contact.Waist=Contact.Lumbar03=Contact.Thoracic09=FTransform(Whole,Pos);
                    Part.Flex->DriveLimb(S,MotionDt,CutPose||Dead||Statue,
                        Pos+Whole.RotateVector(Offset+Part.Pivot),Whole*Rot.Quaternion(),
                        Part.Pivot,LocalBend,LocalTip,Contact);
                    if(YardRecord && YardFrame>=0 && S.Yard && !Dead && !Statue &&
                       !N.Swimming && !Tissue.Arm && Part.Flex->FootRig)
                    {
                        const int Calf=OrraMuscle::Calf-Tissue.FirstGroup, Shin=OrraMuscle::Tibialis-Tissue.FirstGroup;
                        const auto& Used=Part.Flex->FootRig->Motor;
                        UE_LOG(LogTemp,Display,TEXT("YARD_FOOT_FORCE %d %d %.6f %.6f %.6f %.6f %.6f %.6f"),
                            YardFrame,Tissue.Side+2,Tissue.Motor[Calf].Force,Tissue.Motor[Shin].Force,
                            Tissue.Drive[FOrraLimbResponse::FirstMuscle+Calf].Value,
                            Tissue.Drive[FOrraLimbResponse::FirstMuscle+Shin].Value,Used.Calf,Used.Shin);
                    }
                }
                if(!E && Part.Flex->Fibres)
                {
                    // Screen coverage depends on magnification as well as
                    // range. The standing lens still resolves the hairline.
                    // Match the delivery lens, independent of internal supersampling.
                    if(auto* HairPaint=R.Paints.FindRef(int(EOrraFinish::Tress)))
                    {
                        auto* Client=GetWorld()->GetGameViewport();
                        if(Client && Client->Viewport)
                        {
                            const FIntPoint OutputSize=Client->Viewport->GetSizeXY();
                            if(OutputSize.X>0 && OutputSize.Y>0)
                            {
                                FMinimalViewInfo LensInfo;
                                CalcCamera(0.f,LensInfo);
                                FSceneViewProjectionData LensProjection;
                                const FIntRect OutputRect(FIntPoint::ZeroValue,OutputSize);
                                LensProjection.SetViewRectangle(OutputRect);
                                FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(LensInfo,
                                    GetDefault<ULocalPlayer>()->AspectRatioAxisConstraint,OutputRect,LensProjection);
                                // Resolve the camera footprint in the delivery grid. A 2x
                                // capture of the same lens should not switch to portrait hair.
                                const int32 Width=FParse::Param(FCommandLine::Get(),TEXT("YardListening"))?
                                    OrraNightStanding::Width:FParse::Param(FCommandLine::Get(),TEXT("YardStrands"))?
                                    992:OutputSize.X;
                                HairPaint->SetScalarParameterValue(TEXT("FocalPixels"),float(.5*Width*LensProjection.ProjectionMatrix.M[0][0]));
                            }
                        }
                    }
                }
                // Defer just the corset surface until both moving shoulder
                // girdles have advanced. Keep the original joint solve order.
                if(!E && !Dead && !Statue && Part.Flex->Corset)
                {
                    BodicePart=&Part;
                    BodiceBend=LocalBend;
                    BodiceTip=LocalTip;
                }
                else if(!E && !Dead && !Statue && !NellStudy && Part.Key==TEXT("head"))
                {
                    // Binocular convergence needs the final posed socket centres.
                    EyePart=&Part;
                    EyeBend=LocalBend;
                    EyeTip=LocalTip;
                }
                else Part.Flex->Pose(Part.Mesh,LocalBend,LocalTip,Time,E?Effort:M.Exertion.Value,
                    E?FMath::Clamp(E->HitFlash*5.f,0.f,1.f):FMath::Clamp(S.HurtFlash*2.42f,0.f,1.f),
                    FMath::Clamp(E?R.Swerve*.06f:(R.LookAhead-.68f*R.HeadTrack)*.043f,-1.f,1.f),
                    R.LungVolume,R.Winded,CutPose);
            }
            if(Dead && !LargeFrame)
            {
                if(Part.Key.StartsWith(TEXT("arm")))Rot.Roll=F*(18+6*F);
                if(Part.Key.StartsWith(TEXT("leg")))Rot.Roll=F*8;
                if(Part.Key==TEXT("head")){Rot.Yaw=34;Rot.Pitch=-7;}
            }
            const FQuat Q=Rot.Quaternion();
            FTransform Result(Whole*Q,Pos+Whole.RotateVector(Offset+Part.Pivot-Q.RotateVector(Part.Pivot)));
            if(Dead && R.FinalPoseAtContact.Num()==R.Parts.Num())
            {
                const int32 Index=int32(&Part-R.Parts.GetData());
                FTransform Slump;
                Slump.Blend(R.FinalPoseAtContact[Index],Result,FMath::SmoothStep(0.f,.56f,Fallen));
                Result=Slump;
            }
            Part.Mesh->SetRelativeLocationAndRotation(Result.GetLocation(),Result.GetRotation());
            if(YardRecord && !E && YardFrame>=0 && Part.Flex &&
               (Part.Key.StartsWith(TEXT("arm")) || Part.Key.StartsWith(TEXT("leg"))))
            {
                const bool Leg=Part.Key.StartsWith(TEXT("leg"));
                const int Side=Part.Key.EndsWith(TEXT("L"))?0:1;
                const double Sign=Side?1.:-1.;
                const auto& Bind=*Part.Flex;
                const FVector Origin=Leg?FVector(0.,Orra::YardHalfSeat*Sign,Orra::YardHipHeight):FOrraFlex::NellShoulder(Sign);
                auto& Chain=FinalJoints[2*int(Leg)+Side];
                Chain[0]=Origin;
                Chain[1]=Bind.Joint;
                Chain[2]=Bind.Joint+LocalBend.RotateVector(Bind.Tip-Bind.Joint);
                JointMask|=1<<(2*int(Leg)+Side);
                if(!Leg && Bind.Fingers)
                {
                    FString Values;
                    for(int D=1;D<5;++D)
                        for(float A:Bind.Fingers->Amount[D])Values+=FString::Printf(TEXT(" %.6f"),A);
                    UE_LOG(LogTemp,Display,TEXT("YARD_DIGITS %d %d%s"),YardFrame,Side,*Values);
                }
            }
            if(!E && Part.Key==TEXT("armR") && Part.Flex)
            {
                const auto& Arm=*Part.Flex;
                const FQuat PalmRot=LocalBend*LocalTip;
                const FVector Socket=Arm.Joint+LocalBend.RotateVector(Arm.Tip-Arm.Joint);
                PalmWorld=FTransform(PalmRot,Socket-PalmRot.RotateVector(Arm.Tip))*Result;
            }
        }
        if(BodicePart)
        {
            if(!Arms[0] || !Arms[1])UE_LOG(LogTemp,Fatal,TEXT("Missing Nell shoulder tissue for bodice"));
            BodicePart->Flex->Pose(BodicePart->Mesh,BodiceBend,BodiceTip,Time,M.Exertion.Value,
                FMath::Clamp(S.HurtFlash*2.42f,0.f,1.f),FMath::Clamp((R.LookAhead-.68f*R.HeadTrack)*.043f,-1.f,1.f),
                R.LungVolume,R.Winded,CutPose,Arms);
        }
        if(Heirloom)
        {
            Heirloom->SetRelativeLocationAndRotation(PalmWorld.GetLocation(),PalmWorld.GetRotation());
            Heirloom->SetVisibility((!S.Attached() || (S.Yard && S.Traverse==FOrraSim::ETraverse::Vault)) &&
                (!S.Yard || S.YardSwordHeld) && !(S.Dash>0 && S.DodgeStyle==FOrraSim::EDodge::Roll) &&
                !N.Swimming && !S.Mantle && S.HookLeft<=0 && S.Drink<=0);
        }
        // One floor correction for the whole rig, including clothing,
        // attachments and diagnostic points. Never offset either hip alone.
        const bool LeavingRailApproach=!E && S.Yard && !CutPose &&
            S.Traverse==FOrraSim::ETraverse::Vault && S.TraverseT<.10f;
        if(LeavingRailApproach ||
            (!E && S.SharedMotion() && (N.Grounded || LeavingDeck) && !S.Attached() && YardFloorOffset>-1.e4))
        {
            if(LeavingRailApproach)
            {
                // The torso carries its last supported stride into the vault.
                // Release the matching tread fit with it, once for the whole rig.
                YardFloorOffset=M.TakeoffFit*(1.-FMath::SmoothStep(0.f,.10f,S.TraverseT));
            }
            else if(LeavingDeck)
            {
                // Release the last solved tread offset over ankle extension.
                // The lower of the actual two soles bounds travel in world Z.
                const double MinLift=YardFloorOffset+M.LastDeck-N.Pos.Z;
                YardFloorOffset=FMath::Max(MinLift,
                    M.TakeoffFit*(1.-FMath::SmoothStep(0.f,.115f,S.AirTime)));
            }
            else if(!N.Sneak && S.Strike<=0 && (S.Dash<=0 || S.DashRun) && S.Stun<=0 && S.StandFromLedge<=0)
            {
                // YardFloorOffset already cancels the measured sole height.
                // Replace that height with a single continuous flight arc.
                // Discarding the correction added the swing to the arc.
                const Orra::FYardStride Cycle(N.Vel,Orra::Forward(N.Yaw),S.StrideCrouch);
                const double Flight=DashStrideLift*Orra::RunClearance(S.Gait,float(N.Vel.Size2D()),Cycle)*
                    Orra::StrideFlightWeight(S.SpringLeft,S.Landing);
                // During the first flight after a running landing, both
                // soles can lift while the pelvis is still compressing.
                // Release the previous correction over ankle extension.
                // Any rise needed for clearance still applies immediately.
                if(!CutPose && Flight>0 && S.Landing>0 && S.StrideArrival>0)
                {
                    const double Release=S.StrideArrival*FMath::SmoothStep(0.,1.,Flight)*
                        FMath::Exp(-MotionDt*32.);
                    YardFloorOffset+=Release*FMath::Max(0.,M.LastSoleFit-YardFloorOffset);
                }
                M.LastSoleFit=YardFloorOffset;
                YardFloorOffset+=Flight;
            }
            if(N.Grounded)
            {
                M.TakeoffFit=YardFloorOffset;
                M.LastDeck=N.Pos.Z;
            }
            const FVector Lift(0,0,YardFloorOffset);
            for(auto& Piece:R.Parts)Piece.Mesh->AddWorldOffset(Lift);
            if(YardJoints || YardRecord)
            {
                for(auto& Chain:YardChain)for(auto& P:Chain)P+=Lift;
                for(auto& P:YardBack)P+=Lift;
            }
        }
        if(Fanlight && !E && !Dead && !N.Swimming && !S.ShadowTaken())
        {
            #include "OrraYardContactShade.inl"
        }
        if(EyePart)
        {
            if(!E)EyePart->Flex->SkinClimate.Step(Time,S.Effort);
            #include "OrraResolveEyes.inl"
        }
        if(YardRecord && !E && YardFrame>=0 && JointMask==15)
        {
            FQuat Segment[4][3];
            // Sample final scene components after the common sole correction.
            // An earlier solver result would conceal later transform overrides.
            FString Sample;
            if(YardFrame%60==0 || YardFrame==299 || YardFrame==419 || YardFrame==719 || YardFrame==1199)
            {
                for(const auto& Piece:R.Parts)if(Piece.Mesh->IsVisible())
                {
                    for(int Slot=0;Slot<Piece.Mesh->GetNumSections();++Slot)
                    {
                        const auto* Section=Piece.Mesh->GetProcMeshSection(Slot);
                        if(!Section || !Section->bSectionVisible || Section->ProcIndexBuffer.IsEmpty())continue;
                        auto* Material=Piece.Mesh->GetMaterial(Slot);
                        int Key=-1;
                        for(const auto& Item:R.Paints)if(Item.Value==Material)Key=Item.Key;
                        if(Piece.Key==TEXT("head") && (Slot<=8 || Section->ProcVertexBuffer.Num()==1738))
                        {
                            const auto& Indices=Section->ProcIndexBuffer;
                            const uint32 Signature=FCrc::MemCrc32(Indices.GetData(),Indices.Num()*sizeof(uint32));
                            UE_LOG(LogTemp,Display,TEXT("YARD_TOPOLOGY %d %d %d %d %u"),YardFrame,Slot,
                                Section->ProcVertexBuffer.Num(),Indices.Num(),Signature);
                        }
                        UE_LOG(LogTemp,Display,TEXT("YARD_MATERIAL %d %s %d %s %d %d %d"),YardFrame,*Piece.Key,Slot,
                            Material?*Material->GetBaseMaterial()->GetName():TEXT("missing"),Section->ProcVertexBuffer.Num(),
                            Section->ProcIndexBuffer.Num(),Key);
                    }
                    // Keep one slot namespace in the head report. These
                    // additional sections are submitted by the attached
                    // strand component. A hidden or detached one must fail.
                    for(USceneComponent* Child:Piece.Mesh->GetAttachChildren())
                    {
                        auto* Tubes=Cast<UOrraStrandMesh>(Child);
                        if(!Tubes || !Tubes->IsRegistered() || !Tubes->IsVisible() ||
                            !Tubes->GetRelativeTransform().Equals(FTransform::Identity))continue;
                        auto* Surface=Tubes->GetMaterial(0);
                        UE_LOG(LogTemp,Display,TEXT("YARD_STREAM %d %llu %llu"),YardFrame,
                            (unsigned long long)Tubes->Stats->UpdatedVertices.load(),
                            (unsigned long long)Tubes->Stats->SubmittedVertices.load());
                        UE_LOG(LogTemp,Display,TEXT("YARD_HAIR_HISTORY %d %llu"),YardFrame,
                            (unsigned long long)Tubes->Stats->HistoryVertices.load());
                        int Key=-1,Slot=Piece.Mesh->GetNumSections();
                        for(const auto& Item:R.Paints)if(Item.Value==Surface)Key=Item.Key;
                        for(int32 Group=0;Group<Tubes->Sections.Num();++Group)
                        {
                            const auto& Draw=Tubes->Sections[Group];
                            UE_LOG(LogTemp,Display,TEXT("YARD_GROUP %d %d %d %llu %llu"),YardFrame,Group,Draw.Frame->Points.Num(),
                                (unsigned long long)Tubes->Stats->Updates[Group].load(),
                                (unsigned long long)Tubes->Stats->Draws[Group].load());
                            UE_LOG(LogTemp,Display,TEXT("YARD_MATERIAL %d %s %d %s %d %d %d"),YardFrame,*Piece.Key,Slot,
                                Surface?*Surface->GetBaseMaterial()->GetName():TEXT("missing"),
                                Draw.Frame->Points.Num(),Draw.Indices->Num(),Key);
                            ++Slot;
                        }
                    }
                }
            }
            for(const auto& Piece:R.Parts)
            {
                if(Piece.Key==TEXT("armL") || Piece.Key==TEXT("armR"))
                {
                    // Sample the rendered finger surface after world contact,
                    // so a wrist socket alone can't hide a mesh discontinuity.
                    const int SideId=Piece.Key==TEXT("armL")?0:1;
                    for(int Slot=0;Slot<Piece.Mesh->GetNumSections();++Slot)
                    {
                        const auto* Section=Piece.Mesh->GetProcMeshSection(Slot);
                        auto* Material=Piece.Mesh->GetMaterial(Slot);
                        if(!Material || !Section || !Section->bSectionVisible ||
                            Material->GetBaseMaterial()->GetFName()!=TEXT("M_HandSkin") ||
                            Section->ProcIndexBuffer.IsEmpty())continue;
                        const auto& V=Section->ProcVertexBuffer[Section->ProcIndexBuffer[0]];
                        const FVector At=Piece.Mesh->GetComponentTransform().TransformPosition(V.Position)-N.Pos;
                        UE_LOG(LogTemp,Display,TEXT("YARD_HAND %d %d %.6f %.6f %.6f"),YardFrame,SideId,At.X,At.Y,At.Z);
                        break;
                    }
                }
                if(Piece.Flex && Piece.Flex->NightSkirt && Piece.Flex->NightSkirt->Weight>0.)
                {
                    const auto& Skirt=*Piece.Flex->NightSkirt;
                    const auto Final=Piece.Mesh->GetRelativeTransform();
                    for(const auto& Strip:Piece.Flex->Strips)
                    {
                        const auto* Published=Piece.Mesh->GetProcMeshSection(Strip.Slot);
                        for(const auto& Vertex:Strip.Bind)
                        {
                            const int Id=Skirt.Site(Strip.Slot,Vertex.Index);
                            switch(Id) {
                                case 76557: case 96467: case 56794: case 75283: case 21154: case 14128:
                                case 1183: case 12993: case 78118: case 35335: case 35429: break;
                                default: continue;
                            }
                            const FVector At=Final.TransformPosition(Published->ProcVertexBuffer[Vertex.Index].Position)-N.Pos;
                            UE_LOG(LogTemp,Display,TEXT("YARD_SKIRT %d %d %.6f %.6f %.6f %.6f"),
                                YardFrame,Id,At.X,At.Y,At.Z,Skirt.Gesture);
                        }
                    }
                }
                if(Piece.Flex && Piece.Flex->Yoke)
                {
                    // Read rendered garment vertices after the sole correction.
                    // Stable NY01 indices denote two collar edges, both
                    // armholes and the top of the front panel.
                    const auto Final=Piece.Mesh->GetRelativeTransform();
                    for(const auto& Strip:Piece.Flex->Strips)
                    {
                        const auto* Published=Piece.Mesh->GetProcMeshSection(Strip.Slot);
                        for(const auto& Site:Strip.Bind)
                        {
                            const int Id=Site.Yoke;
                            if(Id!=9957 && Id!=9952 && Id!=11457 && Id!=11387 && Id!=35271
                                && Id!=51464 && Id!=51103 && Id!=51450 && Id!=48760 && Id!=45819)continue;
                            const auto& V=Published->ProcVertexBuffer[Site.Index];
                            const FVector At=Final.TransformPosition(V.Position)-N.Pos;
                            UE_LOG(LogTemp,Display,TEXT("YARD_YOKE %d %d %.6f %.6f %.6f %.6f"),
                                YardFrame,Id,At.X,At.Y,At.Z,Piece.Flex->Yoke->Gesture);
                        }
                    }
                }
                if(Piece.Key==TEXT("head") && Piece.Flex)
                {
                    if(const auto* Rims=Piece.Flex->LidShadow.Get())
                    {
                        const FVector2D L=Rims->MarginGaps[Rims->Pupil[0]];
                        const FVector2D RSide=Rims->MarginGaps[Rims->Pupil[1]];
                        UE_LOG(LogTemp,Display,TEXT("YARD_LIDS %d %.8f %.5f %.5f %.5f %.5f"),
                            YardFrame,R.Mind.FaceTrack,L.X,L.Y,RSide.X,RSide.Y);
                    }
                    const auto Final=Piece.Mesh->GetRelativeTransform();
                    for(const auto& Srf:Piece.Flex->Strips)if(Srf.Night)
                    {
                        const auto* Published=Piece.Mesh->GetProcMeshSection(Srf.Slot);
                        if(Srf.Membrane)
                            UE_LOG(LogTemp,Display,TEXT("YARD_MEMBRANE %d %d %.8f %.8f"),
                                YardFrame,Srf.Night->Count,R.Mind.FaceTrack,
                                R.Mind.FaceTrack<1.f?Srf.Membrane->PeakMm:0.f);
                        auto Emit=[&](int Id)
                        {
                            const auto& V=Published->ProcVertexBuffer[Id];
                            const FVector At=Final.TransformPosition(V.Position)-N.Pos;
                            UE_LOG(LogTemp,Display,TEXT("YARD_SKIN %d %d %d %.6f %.6f %.6f %.6f"),
                                YardFrame,Srf.Night->Count,Id,At.X,At.Y,At.Z,double(V.UV1.X));
                        };
                        if(Srf.Night->Count==95735)for(int Id:{25185,25755,46042,10433,59922,24586})Emit(Id);
                        if(Srf.Night->Count==68793)for(int Id:{68626,68718,6072,28695})Emit(Id);
                    }
                }
                if(Piece.Key==TEXT("head"))
                {
                    const FQuat Q=Piece.Mesh->GetRelativeTransform().GetRotation();
                    UE_LOG(LogTemp,Display,TEXT("YARD_HEAD_ROT %d %.8f %.8f %.8f %.8f"),YardFrame,Q.W,-Q.X,Q.Y,-Q.Z);
                }
                const bool Leg=Piece.Key.StartsWith(TEXT("leg"));
                if(!Leg && !Piece.Key.StartsWith(TEXT("arm")))continue;
                const int Side=Piece.Key.EndsWith(TEXT("L"))?0:1;
                // Ankle and wrist positions alone lose forearm pronation,
                // shin rotation and the orientation of the shoe or palm.
                auto& Axes=Segment[2*int(Leg)+Side];
                Axes[0]=Piece.Mesh->GetRelativeTransform().GetRotation();
                Axes[1]=(Axes[0]*Piece.Flex->LastJoint).GetNormalized();
                Axes[2]=(Axes[1]*Piece.Flex->LastTip).GetNormalized();
                for(auto& P:FinalJoints[2*int(Leg)+Side])
                    P=Piece.Mesh->GetRelativeTransform().TransformPosition(P)-N.Pos;
            }
            FString Turns;
            for(const auto& SegmentChain:Segment)
                for(const FQuat& B:SegmentChain)
                    Turns+=FString::Printf(TEXT(" %.8f %.8f %.8f %.8f"),B.W,-B.X,B.Y,-B.Z);
            UE_LOG(LogTemp,Display,TEXT("YARD_SEGMENT %d%s"),YardFrame,*Turns);
            for(const auto& Chain:FinalJoints)for(const auto& P:Chain)
                Sample+=FString::Printf(TEXT(" %.6f %.6f %.6f"),P.X,P.Y,P.Z);
            UE_LOG(LogTemp,Display,TEXT("YARD_REST %d %.6f%s"),YardFrame,ListeningAlpha,*Sample);
            {
                FString Pins;
                for(int I=0;I<5;++I)
                {
                    const FVector At=BodyPins[I]-N.Pos;
                    Pins+=FString::Printf(TEXT(" %.6f %.6f %.6f"),At.X,At.Y,At.Z);
                }
                UE_LOG(LogTemp,Display,TEXT("YARD_ATTACH %d %.5f%s"),YardFrame,double(R.Mind.Frame),*Pins);
                FString Axis;
                for(const auto& P:YardBack)
                {
                    const FVector A=P-N.Pos;
                    Axis+=FString::Printf(TEXT(" %.5f %.5f %.5f"),A.X,A.Y,A.Z);
                }
                UE_LOG(LogTemp,Display,TEXT("YARD_AXIS %d %.7f%s"),YardFrame,YokeAlpha,*Axis);
            }
        }
        if(YardRecord && !E && YardFrame>=0)
            UE_LOG(LogTemp,Display,TEXT("YARD_HIPS %d %.6f %.3f"),YardFrame,
                FVector::Distance(YardChain[2][0],YardChain[3][0]),YardFloorOffset>-1.e4?YardFloorOffset:0.);
        if(YardRecord && !E && YardFrame>=0 && S.Traverse==FOrraSim::ETraverse::Vault)
        {
            // Check the final wrist after the common floor correction.
            UE_LOG(LogTemp,Display,TEXT("YARD_SUPPORT %d %.5f %.5f %.5f %.4f %.4f"),
                YardFrame,S.TraverseT,S.PalmLoad(true),S.PalmLoad(false),
                FVector::Distance(YardChain[0][2],S.VaultWristWorld(true)),
                FVector::Distance(YardChain[1][2],S.VaultWristWorld(false)));
        }
        if(YardRecord && !E && YardFrame>=0 && S.Traverse==FOrraSim::ETraverse::Vault && S.FastVault())
        {
            const FBox& Box=S.Walls[S.GripWall].Bounds;
            for(const auto& Piece:R.Parts)
            {
                if(!Piece.Key.StartsWith(TEXT("leg")) && Piece.Key!=TEXT("skirt"))continue;
                const auto Xf=Piece.Mesh->GetComponentTransform();
                double Gap=1000.;
                for(int Index=0;Index<Piece.Mesh->GetNumSections();Index++)
                    if(const auto* Sec=Piece.Mesh->GetProcMeshSection(Index))
                        for(const auto& V:Sec->ProcVertexBuffer)
                        {
                            const FVector P=Xf.TransformPosition(V.Position);
                            if(P.X>Box.Min.X && P.X<Box.Max.X && P.Y>Box.Min.Y && P.Y<Box.Max.Y)
                                Gap=FMath::Min(Gap,P.Z-Box.Max.Z);
                        }
                UE_LOG(LogTemp,Display,TEXT("YARD_OVER %d %s %.3f %.3f"),YardFrame,*Piece.Key,S.TraverseT,Gap);
            }
        }
        if(YardRecord && !E && YardFrame>=0 && N.Grounded && !S.Attached())
        {
            // Measure the output vertices after IK and flex in the actual Unreal pose.
            double FootZ=1.e5, HemZ=1.e5;
            for(const auto& Limb:R.Parts)
            {
                const bool Boot=Limb.Key.StartsWith(TEXT("leg"));
                if(!Boot && Limb.Key!=TEXT("skirt"))continue;
                const auto Transform=Limb.Mesh->GetComponentTransform();
                const FVector Up=Transform.GetRotation().UnrotateVector(FVector::UpVector);
                const double Gap=Transform.GetLocation().Z-N.Pos.Z;
                double& Low=Boot?FootZ:HemZ;
                for(int jx=0;jx<Limb.Mesh->GetNumSections();jx++)
                    if(const auto* Section=Limb.Mesh->GetProcMeshSection(jx))
                        for(const auto& Vertex:Section->ProcVertexBuffer)
                            Low=FMath::Min(Low,(Up|Vertex.Position)+Gap);
            }
            UE_LOG(LogTemp,Display,TEXT("YARD_SOLE %d %.3f %.3f %.1f %d %d"),YardFrame,FootZ,HemZ,
                N.Vel.Size2D(),S.Dash>0,S.Strike>0);
        }
        if(!E && PortraitTake && MotionFrame==34)
            SavePortrait(R,N.Pos,TakeFolder()/TEXT("Nell.pose"));
        if(!E && FaceStudy)
        {
            // Keep every frame through the lash sweep, seal and recovery.
            // The rest of the editable Blender study uses sparse poses.
            static const int Frames[]={0,21,45,56,64,77,98,123,167,191,207,239};
            const bool BlinkFrame=(MotionFrame>=30 && MotionFrame<=44) ||
                                  (MotionFrame>=143 && MotionFrame<=164);
            if(BlinkFrame || Algo::Find(Frames,MotionFrame))
                SavePortrait(R,N.Pos,TakeFolder()/FString::Printf(TEXT("head%04d.pose"),MotionFrame),true);
        }
        #include "OrraRunoff.inl"
        if(E && !Dead && !Statue)
        {
            #include "OrraHaunt.inl"
            #include "OrraPrincipalFX.inl"
            #include "OrraWitnessFX.inl"
        }
        if(E && (Wind||Swing))
        {
            #include "OrraSignal.inl"
            FLinearColor Col=E->Parryable?Gold:Red;
            Col.A=FullWarnings?(Swing?.093f:.18f+.06f*T):.027f+.024f*T;
            if(!FullWarnings && E->Shape==EShape::Arc)continue;
            if(!FullWarnings){Col.R*=.48f;Col.G*=.43f;Col.B*=.35f;}
            FVector Base=E->Pos;
            Base.Z+=24;
            if(E->Shape==EShape::Line)
            {
                FVector Offset=FVector(0,0,9);
                FVector Side=((E->Aim-E->Origin).GetSafeNormal2D()^FVector::UpVector)*E->Width;
                if(FullWarnings)for(int s:{-1,1})G.Line(E->Origin+Side*s+Offset,E->Aim+Side*s+Offset,2.1,Col);
                // Keep the charge lane clear. Ranged strikes carry a
                // single moving streak across the marked footprint.
                if(Swing && (E->Kind==EKind::Vesper || E->Kind==EKind::Plate))
                {
                    const FVector A=E->Origin+FVector(0,0,142), B=E->Aim+FVector(0,0,92);
                    G.Line(FMath::Lerp(A,B,FMath::Max(0.f,T-.24f)),FMath::Lerp(A,B,T),2.1,Col);
                }
            }
            else if(E->Shape==EShape::Arc)
            {
                G.Ring(Base,E->Reach,2.1,Col,E->Yaw-E->Width,E->Yaw+E->Width);
                G.Line(Base,Base+Forward(E->Yaw-E->Width)*E->Reach,3,Col);
                G.Line(Base,Base+Forward(E->Yaw+E->Width)*E->Reach,3,Col);
            }
            else
            {
                FVector Center=E->Aim+FVector(0,0,18);
                G.Ring(Center,E->Reach+E->Width,FullWarnings?2.3f:1.04f,Col);
                G.Ring(Center,FMath::Max(E->Reach*T,E->Reach-E->Width-(E->Width==0?E->Reach:0)),1.5,Col);
                if(E->Kind==EKind::Vesper)
                    for(int k=-1;k<=1;k++)
                    {
                        FVector Weight=Center+FVector(0,124*k,Wind?540*(1-T):5);
                        G.Line(Weight,Weight+FVector(0,0,1200),2,Gold);
                        G.Box(Weight,{30,30,51},FRotator(0,45,0),Gold);
                    }
            }
        }
    }
    if(SignalRange>=2300.*2300.)ThreatLamp->SetIntensity(0);
    if(S.Strike>0 && !S.Yard)
    {
        // The trail follows the cutting phase only, with a fading tip.
        const float U=1-S.Strike/S.StrikeTime, HitTime=S.StrikeHeavy?.53f:.34f;
        const float V=(U-HitTime)*3.1f;
        if(V>-.39f && V<.77f)
        {
            const float Arc=N.Yaw+(S.Combo==1 && !S.StrikeHeavy?-1:1)*V*129;
            for(int i=0;i<6;i++)
            {
                float Fade=(1-i/6.f)*FMath::Max(0.f,1-FMath::Abs(V)*1.31f);
                const float A=Arc+(S.Combo==1 && !S.StrikeHeavy?1:-1)*i*7;
                G.Ring(N.Pos+FVector(0,0,106-V*36+i*1.7),S.StrikeHeavy?150:126,.04f+Fade*1.62f,
                    {.68,.56,.41,Fade*.18f},A-4,A+4);
            }
        }
    }
    if(S.HookLeft>0 && !S.Mantle)
    {
        float T=1-S.HookLeft/S.HookTime;
        FVector Hand=N.Pos+FVector(0,0,117)+Forward(N.Yaw)*29, Ring=S.HookEnd+FVector(0,0,150);
        FVector Last=Hand;
        for(int k=1;k<=16;k++)
        {
            float U=k/16.f;
            float Slack=FMath::Square(1-T)*49+FMath::Sin(19*T)*(1-T)*9;
            FVector Next=FMath::Lerp(Hand,Ring,U)-FVector(0,0,Slack*4*U*(1-U));
            G.Line(Last,Next,1.5,{.54,.26,.05,.078});
            Last=Next;
        }
    }
    if(FullWarnings && S.Parry>0)G.Ring(N.Pos+FVector(0,0,96)+Forward(N.Yaw)*48,49,3,White,0,360,true,N.Yaw);

    for(const auto& Fx:S.Events)
        if(Fx.Text==TEXT("TONIC") || Fx.Text==TEXT("CLINK"))for(int k=0;k<10;k++)
        {
            FVector A=Fx.Pos+Forward(k*137)*(1+(.7+Time-Fx.End)*133);
            A.Z+=53*FMath::Sin(k*2.4+Time-Fx.End);
            G.Line(A,A+Forward(k*137)*14,1.55,Fx.Color);
        }
    if(!S.Yard)
    {
    #include "OrraFront.inl"
    }
    if(S.Filled)
        for(int k=0;k<4;k++) G.Ring({5850,-5370,944.+k*74},112,3,{.09,.62,.68,.4});
    if(S.Valve)
        for(int k=0;k<9;k++)
        {
            FVector B=FVector(4270,1600,-532)+Forward(k*137)*55;
            B.Z+=FMath::Fmod(Time*101+k*112,446.f);
            G.Ring(B,7,1,White,0,360,true,k*44);
        }
    Mist.Apply(Vapor);
    Shade.Apply(Shadows);
    G.Apply(Effects);
}

