#include "OrraStrandMesh.h"
#include "Async/ParallelFor.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveUniformShaderParametersBuilder.h"
#include "PrimitiveViewRelevance.h"
#include "RenderResource.h"
#include "RHIResourceUtils.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "StaticMeshResources.h"
#if RHI_RAYTRACING
#include "HAL/IConsoleManager.h"
#include "RayTracingGeometry.h"
#include "RayTracingInstance.h"
#include "RenderUtils.h"
#endif

namespace
{
// Keep the same immutable CPU topology across proxy and RHI rebuilds.
// A retiring proxy can outlive its component on the render thread.
struct FTubeIndexBuffer final : FIndexBuffer
{
    FOrraStrandSection::FIndices Indices;
    EBufferUsageFlags UsageFlags=EBufferUsageFlags::Static;

    explicit FTubeIndexBuffer(const FOrraStrandSection::FIndices& InIndices) : Indices(InIndices) {}

    virtual void InitRHI(FRHICommandListBase& Cmd) override
    {
        IndexBufferRHI=UE::RHIResourceUtils::CreateIndexBufferFromArray(
            Cmd,TEXT("OrraStrandIndices"),UsageFlags,MakeConstArrayView(*Indices));
    }
};

// UV0/1 and colour describe the original rings. On moving sections UV2/3
// carry local deformation for the previous frame of the velocity pass.
struct FTubeBuffers
{
    FStaticMeshVertexBuffers Data;
    FTubeIndexBuffer Index;
    FLocalVertexFactory Factory;
    bool HasPrevious=false;
#if RHI_RAYTRACING
    FRayTracingGeometry Geometry;

    void InitRayTracing(FRHICommandListBase& Cmd)
    {
        FRayTracingGeometryInitializer Initializer;
        Initializer.DebugName=FName(TEXT("OrraStrands"));
        Initializer.IndexBuffer=Index.IndexBufferRHI;
        Initializer.IndexBufferStride=Index.IndexBufferRHI->GetStride();
        Initializer.TotalPrimitiveCount=Index.Indices->Num()/3;
        Initializer.GeometryType=RTGT_Triangles;
        Initializer.bFastBuild=true;
        Initializer.bAllowUpdate=true;
        Initializer.bAllowCompaction=false;
        auto& Segment=Initializer.Segments.AddDefaulted_GetRef();
        Segment.VertexBuffer=Data.PositionVertexBuffer.VertexBufferRHI;
        Segment.VertexBufferStride=Data.PositionVertexBuffer.GetStride();
        Segment.MaxVertices=Data.PositionVertexBuffer.GetNumVertices();
        Segment.NumPrimitives=Initializer.TotalPrimitiveCount;
        Geometry.SetInitializer(MoveTemp(Initializer));
        Geometry.InitResource(Cmd);
        // All sections must be built before the first dynamic instance gather.
        if(Geometry.HasPendingBuildRequest())Geometry.BoostBuildPriority(1.f);
    }
#endif
    FTubeBuffers(ERHIFeatureLevel::Type Level,const FOrraStrandSection& Section)
        : Index(Section.Indices), Factory(Level,"OrraStrands")
    {
        const auto& Motion=*Section.Frame;
        const int32 Count=Motion.Points.Num();
        auto& Tangents=Data.StaticMeshVertexBuffer;
        Data.PositionVertexBuffer.Init(Count);
        Tangents.Init(Count,4);
        Data.ColorVertexBuffer.Init(Count);
        check(Data.PositionVertexBuffer.GetStride()==sizeof(FVector3f));
        check(!Tangents.GetUseHighPrecisionTangentBasis() && Motion.Axes.Num()==Count);
        check(Tangents.GetTangentSize()==int32(sizeof(FOrraStrandFrame::FAxes))*Count);
        FMemory::Memcpy(Data.PositionVertexBuffer.GetVertexData(),Motion.Points.GetData(),sizeof(FVector3f)*Count);
        FMemory::Memcpy(Tangents.GetTangentData(),Motion.Axes.GetData(),Tangents.GetTangentSize());
        for(int32 I=0;I<Count;++I)
        {
            const auto& Ring=Section.Rings[I/3];
            Data.ColorVertexBuffer.VertexColor(I)=Ring.Dye;
            Tangents.SetVertexUV(I,0,FVector2f(float(I%3)/3.f,Ring.U));
            Tangents.SetVertexUV(I,1,FVector2f(Ring.Width,1.f));
            Tangents.SetVertexUV(I,2,FVector2f::ZeroVector);
            Tangents.SetVertexUV(I,3,FVector2f::ZeroVector);
        }
#if RHI_RAYTRACING
        if(IsRayTracingAllowed())EnumAddFlags(Index.UsageFlags,EBufferUsageFlags::ShaderResource);
#endif
        BeginInitResource(&Data.PositionVertexBuffer);
        BeginInitResource(&Data.StaticMeshVertexBuffer);
        BeginInitResource(&Data.ColorVertexBuffer);
        BeginInitResource(&Index);
        ENQUEUE_RENDER_COMMAND(OrraBindHair)(
            [this](FRHICommandListImmediate& Cmd)
            {
                FLocalVertexFactory::FDataType Bindings;
                Data.InitComponentVF(&Factory,0,false,Bindings);
                Factory.SetData(Cmd,Bindings);
            });
        BeginInitResource(&Factory);
    }
    ~FTubeBuffers()
    {
#if RHI_RAYTRACING
        Geometry.ReleaseResource();
#endif
        Factory.ReleaseResource();
        Index.ReleaseResource();
        Data.ColorVertexBuffer.ReleaseResource();
        Data.StaticMeshVertexBuffer.ReleaseResource();
        Data.PositionVertexBuffer.ReleaseResource();
    }
    void UploadUVs(FRHICommandListBase& Cmd)
    {
        auto& Tangents=Data.StaticMeshVertexBuffer;
        const int32 Size=Tangents.GetTexCoordSize();
        auto& Buffer=Tangents.TexCoordVertexBuffer.VertexBufferRHI;
        void* Dest=Cmd.LockBuffer(Buffer,0,Size,RLM_WriteOnly);
        FMemory::Memcpy(Dest,Tangents.GetTexCoordData(),Size);
        Cmd.UnlockBuffer(Buffer);
    }
    void Hold(FRHICommandListBase& Cmd)
    {
        if(!HasPrevious)return;
        auto& Tangents=Data.StaticMeshVertexBuffer;
        for(uint32 I=0;I<Data.PositionVertexBuffer.GetNumVertices();++I)
        {
            Tangents.SetVertexUV(I,2,FVector2f::ZeroVector);
            Tangents.SetVertexUV(I,3,FVector2f::ZeroVector);
        }
        UploadUVs(Cmd);
        // Keep Positions as the reference for the first step after pause.
    }
    bool Upload(FRHICommandListBase& Cmd,const FOrraStrandFrame& Motion,bool NeedHistory)
    {
        auto& Positions=Data.PositionVertexBuffer;
        auto& Tangents=Data.StaticMeshVertexBuffer;
        check(Motion.Points.Num()==Motion.Axes.Num());
        check(Positions.GetNumVertices()==uint32(Motion.Points.Num()));
        check(Positions.GetStride()==sizeof(FVector3f));
        check(!Tangents.GetUseHighPrecisionTangentBasis());
        check(Tangents.GetTangentSize()==int32(sizeof(FOrraStrandFrame::FAxes))*Motion.Axes.Num());
        auto Write=[&](FRHIBuffer* Buffer,const void* Source,uint32 Size)
        {
            void* Dest=Cmd.LockBuffer(Buffer,0,Size,RLM_WriteOnly);
            FMemory::Memcpy(Dest,Source,Size);
            Cmd.UnlockBuffer(Buffer);
        };
        const bool UseHistory=NeedHistory && HasPrevious && !Motion.ResetHistory;
        if(NeedHistory)
        {
            // The local vertex factory already applies the previous head
            // transform. Store only the relative displacement of each
            // follower. A cut or a new proxy starts with zero deformation.
            const auto* Current=Motion.Points.GetData();
            const int32 Count=Motion.Points.Num();
            constexpr int32 Chunk=4096;
            ParallelFor((Count+Chunk-1)/Chunk,[&](int32 Block)
            {
                const int32 End=FMath::Min(Count,(Block+1)*Chunk);
                for(int32 I=Block*Chunk;I<End;++I)
                {
                    FVector3f& Previous=Positions.VertexPosition(I);
                    const FVector3f D=UseHistory?Previous-Current[I]:FVector3f::ZeroVector;
                    Tangents.SetVertexUV(I,2,FVector2f(-1.f,D.X));
                    Tangents.SetVertexUV(I,3,FVector2f(D.Y,D.Z));
                    Previous=Current[I];
                }
            });
            UploadUVs(Cmd);
        }
        HasPrevious=NeedHistory;
        Write(Positions.VertexBufferRHI,Motion.Points.GetData(),Motion.Points.Num()*sizeof(FVector3f));
        Write(Tangents.TangentsVertexBuffer.VertexBufferRHI,Motion.Axes.GetData(),Tangents.GetTangentSize());
#if RHI_RAYTRACING
        // A pending initial build already reads the latest positions.
        if(Geometry.IsInitialized() && !Geometry.HasPendingBuildRequest())Geometry.SetRequiresUpdate(true);
#endif
        return UseHistory;
    }
};

class FOrraStrandProxy final : public FPrimitiveSceneProxy
{
    TArray<TUniquePtr<FTubeBuffers>> Streams;
    FMaterialRenderProxy* Surface;
    // The fibre material is masked and offsets vertices, which keeps the
    // tubes on the full material path in every light's shadow pass. Its
    // shadow depth is the unwidened tube at full coverage, so the plain
    // depth material draws the same occluder from positions alone.
    FMaterialRenderProxy* Occluder;
    FMaterialRelevance Relevance;
    TSharedRef<FOrraStrandStats,ESPMode::ThreadSafe> Stats;

    FDynamicPrimitiveUniformBuffer& MakeUniform(FMeshElementCollector& Collector) const
    {
        auto& Uniform=Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
        FPrimitiveUniformShaderParametersBuilder Parameters;
        BuildUniformShaderParameters(Parameters);
        Uniform.Set(Collector.GetRHICommandList(),Parameters);
        return Uniform;
    }
    void BindBatch(FMeshBatch& Batch,const FTubeBuffers& Stream,const FDynamicPrimitiveUniformBuffer& Uniform) const
    {
        Batch.Type=PT_TriangleList;
        Batch.ReverseCulling=IsLocalToWorldDeterminantNegative();
        Batch.VertexFactory=&Stream.Factory;
        Batch.MaterialRenderProxy=Surface;
        Batch.DepthPriorityGroup=SDPG_World;
        Batch.bCanApplyViewModeOverrides=false;
        auto& Draw=Batch.Elements[0];
        Draw.PrimitiveUniformBufferResource=&Uniform.UniformBuffer;
        Draw.IndexBuffer=&Stream.Index;
        Draw.FirstIndex=Draw.MinVertexIndex=0;
        Draw.MaxVertexIndex=Stream.Data.PositionVertexBuffer.GetNumVertices()-1;
        Draw.NumPrimitives=Stream.Index.Indices->Num()/3;
    }
public:
    explicit FOrraStrandProxy(UOrraStrandMesh* Source)
        : FPrimitiveSceneProxy(Source), Surface(Source->GetMaterial(0)->GetRenderProxy()),
          Occluder(UMaterial::GetDefaultMaterial(MD_Surface)->GetRenderProxy()),
          Relevance(Source->GetMaterialRelevance(GetScene().GetShaderPlatform())),Stats(Source->Stats)
    {
        check(Source->Sections.Num()<=int32(UE_ARRAY_COUNT(Stats->Draws)));
        bAlwaysHasVelocity=Relevance.bUsesWorldPositionOffset;
        for(const auto& Section:Source->Sections)
            Streams.Add(MakeUnique<FTubeBuffers>(GetScene().GetFeatureLevel(),Section));
    }
    void Publish(FRHICommandListBase& Cmd,int32 Slot,const FOrraStrandFrame& Frame)
    {
        if(Streams[Slot]->Upload(Cmd,Frame,Relevance.bUsesWorldPositionOffset))
            Stats->HistoryVertices.fetch_add(Frame.Points.Num(),std::memory_order_relaxed);
        Stats->Updates[Slot].fetch_add(1,std::memory_order_relaxed);
        Stats->UpdatedVertices.fetch_add(Frame.Points.Num(),std::memory_order_relaxed);
    }
    void Hold(FRHICommandListBase& Cmd)
    {
        for(auto& Stream:Streams)Stream->Hold(Cmd);
    }
    virtual SIZE_T GetTypeHash() const override
    {
        static char TypeId;
        return reinterpret_cast<SIZE_T>(&TypeId);
    }
    virtual uint32 GetMemoryFootprint() const override
    {
        uint32 Used=sizeof(*this)+Streams.GetAllocatedSize()+FPrimitiveSceneProxy::GetAllocatedSize();
        for(const auto& Stream:Streams)Used+=sizeof(FTubeBuffers)+Stream->Index.Indices->GetAllocatedSize()+
            Stream->Data.PositionVertexBuffer.GetAllocatedSize()+Stream->Data.StaticMeshVertexBuffer.GetResourceSize()+
            Stream->Data.ColorVertexBuffer.GetAllocatedSize();
        return Used;
    }
    virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
    {
        FPrimitiveViewRelevance R;
        R.bDrawRelevance=IsShown(View);
        R.bShadowRelevance=IsShadowCast(View);
        R.bDynamicRelevance=true;
        R.bRenderInMainPass=ShouldRenderInMainPass();
        R.bRenderCustomDepth=ShouldRenderCustomDepth();
        R.bUsesLightingChannels=GetLightingChannelMask()!=GetDefaultLightingChannelMask();
        Relevance.SetPrimitiveViewRelevance(R);
        R.bVelocityRelevance=DrawsVelocity() && R.bOpaque && R.bRenderInMainPass;
        return R;
    }
    virtual bool CanBeOccluded() const override {return !Relevance.bDisableDepthTest;}
#if RHI_RAYTRACING
    virtual bool IsRayTracingRelevant() const override {return true;}
    virtual bool HasRayTracingRepresentation() const override {return IsVisibleInRayTracing();}
    virtual void CreateRenderThreadResources(FRHICommandListBase& Cmd) override
    {
        if(!IsRayTracingAllowed() || !IsVisibleInRayTracing())return;
        for(const auto& Stream:Streams)Stream->InitRayTracing(Cmd);
    }
    virtual void GetDynamicRayTracingInstances(FRayTracingInstanceCollector& Collector) override
    {
        static const auto* ProceduralMeshes=IConsoleManager::Get().FindTConsoleVariableDataInt(
            TEXT("r.RayTracing.Geometry.ProceduralMeshes"));
        const uint32 Visible=Collector.GetVisibilityMap();
        if(!Visible || !IsVisibleInRayTracing() || (ProceduralMeshes && !ProceduralMeshes->GetValueOnRenderThread()))return;
        const auto Views=Collector.GetViews();
        const int32 FirstView=FMath::CountTrailingZeros(Visible);
        const auto& Uniform=MakeUniform(Collector);
        for(const auto& Stream:Streams)
        {
            auto& Geometry=Stream->Geometry;
            if(!Geometry.IsInitialized() || Geometry.HasPendingBuildRequest())continue;
            Collector.AddReferencedGeometry(Geometry.GetGeometryHandle());
            if(Geometry.GetRequiresUpdate() || Geometry.GetRequiresBuild() || !Geometry.IsValid() || Geometry.IsEvicted())
            {
                // Geometry-only updates refit once for all views. The CPU has
                // already written the raster position stream, so no WPO pass.
                FRayTracingDynamicGeometryUpdateParams Update;
                Update.Geometry=&Geometry;
                Collector.AddRayTracingGeometryUpdate(FirstView,MoveTemp(Update));
            }
            for(int32 View=0;View<Views.Num();++View)
            {
                if(!(Visible & (1u<<View)))continue;
                FRayTracingInstance Instance;
                Instance.Geometry=&Geometry;
                Instance.InstanceTransforms.Add(GetLocalToWorld());
                auto& Batch=Instance.Materials.AddDefaulted_GetRef();
                BindBatch(Batch,*Stream,Uniform);
                Batch.SegmentIndex=0;
                Batch.CastRayTracedShadow=IsShadowCast(Views[View]);
                Collector.AddRayTracingInstance(View,MoveTemp(Instance));
            }
        }
    }
#endif
    virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views,
        const FSceneViewFamily&,uint32 Visible,FMeshElementCollector& Collector) const override
    {
        for(int32 View=0;View<Views.Num();++View)
        {
            if(!(Visible & (1u<<View)))continue;
            const auto& Uniform=MakeUniform(Collector);
            for(int32 Slot=0;Slot<Streams.Num();++Slot)
            {
                const auto& Stream=Streams[Slot];
                FMeshBatch& Batch=Collector.AllocateMesh();
                BindBatch(Batch,*Stream,Uniform);
                Batch.CastShadow=false;
                Collector.AddMesh(View,Batch);
                FMeshBatch& Shadow=Collector.AllocateMesh();
                BindBatch(Shadow,*Stream,Uniform);
                Shadow.MaterialRenderProxy=Occluder;
                Shadow.bUseForMaterial=false;
                Shadow.bUseForDepthPass=false;
                Shadow.bUseAsOccluder=false;
                Collector.AddMesh(View,Shadow);
                Stats->Draws[Slot].fetch_add(1,std::memory_order_relaxed);
                Stats->SubmittedVertices.fetch_add(Stream->Data.PositionVertexBuffer.GetNumVertices(),std::memory_order_relaxed);
            }
        }
    }
};
}

FPrimitiveSceneProxy* UOrraStrandMesh::CreateSceneProxy()
{
    check(GetMaterial(0) && !Sections.IsEmpty());
    return new FOrraStrandProxy(this);
}

FBoxSphereBounds UOrraStrandMesh::CalcBounds(const FTransform& Transform) const
{
    FBox Box(ForceInit);
    for(const auto& Part:Sections)
        Box+=FBox(FVector(Part.Frame->Bounds.Min),FVector(Part.Frame->Bounds.Max));
    return FBoxSphereBounds(Box.ExpandBy(.2)).TransformBy(Transform);
}

void UOrraStrandMesh::Submit(int32 Slot,TSharedRef<const FOrraStrandFrame,ESPMode::ThreadSafe> Frame)
{
    check(Sections[Slot].Rings.Num()*3==Frame->Points.Num());
    Sections[Slot].Frame=Frame;
    if(IsRenderStateDirty())return;
    // A recreated proxy reads the latest frame at construction. Each
    // queued update retains its own arrays until the render thread runs.
    if(auto* Target=static_cast<FOrraStrandProxy*>(GetSceneProxy()))
    {
        bHasMotion=true;
        ENQUEUE_RENDER_COMMAND(OrraStreamHair)(
            [Target,Slot,Frame](FRHICommandListImmediate& Cmd){Target->Publish(Cmd,Slot,*Frame);});
    }
}

void UOrraStrandMesh::HoldPose()
{
    if(!bHasMotion)return;
    bHasMotion=false;
    if(IsRenderStateDirty())return;
    if(auto* Target=static_cast<FOrraStrandProxy*>(GetSceneProxy()))
    {
        ENQUEUE_RENDER_COMMAND(OrraHoldHair)(
            [Target](FRHICommandListImmediate& Cmd){Target->Hold(Cmd);});
    }
}

void UOrraStrandMesh::FinishFrame()
{
    UpdateBounds();
    MarkRenderTransformDirty();
}
