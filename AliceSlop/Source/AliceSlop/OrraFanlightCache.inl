// The generated cut stone is the raster surface. Its procedural sections
// have no offline cards. Use the same box transforms and colours on
// card-bearing engine meshes solely for indirect lighting and reflections.
UStaticMesh* Block=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
UMaterialInterface* Return=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_YardBounce.M_YardBounce"));
if(!Block || !Return)UE_LOG(LogTemp,Fatal,TEXT("Missing Fanlight indirect surfaces. Run Tools/nell-fanlight-assets-mac.sh"));
int32 Count=0,Glazing=0;
TMap<uint64,UMaterialInstanceDynamic*> Finishes;
for(const auto& Cut:Sim.Set)
{
    const bool Pane=Cut.Asset==TEXT("yardpane");
    if((!Pane && Cut.Asset!=TEXT("box")) || Cut.Gate!=0)continue;
    // Trim and minor ornament share the surrounding stone's indirect response.
    // Keep piers, window panes, decks and the full wall and paving courses.
    if(!Pane && (Cut.Size.GetMin()<10. || Cut.Size.GetMax()<115.))continue;
    if(Pane && Cut.Size.Z<29.)continue;
    const uint64 Tag=uint64(Cut.Tint.ToFColor(false).ToPackedRGBA())+(uint64(Pane)<<32);
    auto*& Material=Finishes.FindOrAdd(Tag);
    if(!Material)
    {
        Material=UMaterialInstanceDynamic::Create(Return,this);
        const FLinearColor BaseColour=Cut.Tint*(Pane?.16f:.56f);
        const FLinearColor LightOut=Pane?Cut.Tint*(8.2f*.56f*Cut.Tint.A):FLinearColor::Black;
        Material->SetVectorParameterValue(TEXT("Reflectance"),BaseColour);
        Material->SetVectorParameterValue(TEXT("Radiance"),LightOut);
    }
    auto* Tile=NewObject<UStaticMeshComponent>(this);
    Tile->SetMobility(EComponentMobility::Movable);
    Tile->SetStaticMesh(Block);
    Tile->SetMaterial(0,Material);
    Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tile->SetGenerateOverlapEvents(false);
    Tile->SetCanEverAffectNavigation(false);
    Tile->SetCastShadow(false);
    Tile->SetAffectDynamicIndirectLighting(true);
    Tile->SetAffectIndirectLightingWhileHidden(true);
    Tile->SetVisibleInRayTracing(true);
    Tile->SetHiddenInGame(true);
    Tile->SetupAttachment(RootComponent);
    Tile->SetRelativeLocationAndRotation(Cut.Pos,Cut.Rot);
    Tile->SetRelativeScale3D(Cut.Size*.01);
    Tile->RegisterComponent();
    ++Count;
    Glazing+=int32(Pane);
}
UE_LOG(LogTemp,Display,TEXT("FANLIGHT cache %d blocks, %d panes, %d materials"),Count,Glazing,Finishes.Num());
