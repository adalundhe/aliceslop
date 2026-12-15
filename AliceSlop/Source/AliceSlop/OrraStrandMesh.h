#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "PackedNormal.h"
#include <atomic>
#include "OrraStrandMesh.generated.h"

struct FOrraStrandFrame
{
    struct FAxes { FPackedNormal Along,Out; };
    TArray<FVector3f> Points;
    TArray<FAxes> Axes;
    FBox3f Bounds{ForceInit};
    bool ResetHistory=true;
};

// A count in the importer cannot prove that a render command ran.
// Survives a proxy rebuild and never dereferences a UObject off-thread.
struct FOrraStrandStats
{
    std::atomic<uint64> UpdatedVertices{0}, SubmittedVertices{0};
    std::atomic<uint64> HistoryVertices{0};
    // Three outer sections and at most two inner sections per carrier.
    std::atomic<uint64> Updates[7]{}, Draws[7]{};
};

struct FOrraStrandSection
{
    struct FRing { float U,Width; FColor Dye; };
    using FIndices=TSharedRef<const TArray<uint32>,ESPMode::ThreadSafe>;
    TArray<FRing> Rings;
    FIndices Indices;
    TSharedPtr<const FOrraStrandFrame,ESPMode::ThreadSafe> Frame;
};

// The evaluated NG03 tubes share a rigid transform with the face. Only
// moving groups publish geometry and the previous-frame displacement.
UCLASS(Transient)
class UOrraStrandMesh final : public UMeshComponent
{
    GENERATED_BODY()
public:
    TArray<FOrraStrandSection> Sections;
    TSharedRef<FOrraStrandStats,ESPMode::ThreadSafe> Stats=MakeShared<FOrraStrandStats,ESPMode::ThreadSafe>();
    virtual int32 GetNumMaterials() const override { return 1; }
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    void Submit(int32 Slot,TSharedRef<const FOrraStrandFrame,ESPMode::ThreadSafe> Frame);
    void FinishFrame();
    void HoldPose();
private:
    bool bHasMotion=false;
};
