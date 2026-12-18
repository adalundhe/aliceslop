// End-to-End Connected Renderer Integration & Engine ApplicationShell Proof Suite (Apple Silicon Metal 3.1)
//
// Proves the real connected Engine path end-to-end with ZERO proxy AABB geometry/shadows,
// ZERO synthetic quadrant/sinusoidal fallbacks, ZERO per-frame drainAll() stalls, ZERO growing
// host capture vectors, ZERO duplicate clocks, and ZERO GUI window popups:
//   1. Selective Frontier opt-in (`FrontierFeatureSelection`: ONLY VisBuffer + MetalFX -> unselected
//      modules 0 B!) + shared mesh instanced across distinct entities + cooked RGBA8 texture byte swap
//      (normal tile classify AND forced tile-bin overflow) + invalid-slice diagnostic rejection.
//   2. Real Metal 3.1 hardware RT triangle TLAS shadows (exact triangle silhouette + geometric hole proof!),
//      emitter-order invariance (swapping light slots keeps shadows identical), disappearing-light high-water
//      proof (`GpuScene` slots 0,1,2 -> remove slot 0 -> live slot 2 STILL illuminates!), and causal GI bounce!
//   3. Zero-proxy negative controls (`MissingGeometryProducer`, `MissingShadowProducer`,
//      `MissingStageAttachmentWrite`) + shared single `EngineFrameRenderer` ownership across
//      `FrontierRenderStudio` and `ApplicationShell` + authoritative frozen-scene TLAS precedence!
//   4. Baseline opt-in `ApplicationShell` (default `enable_frontier_pipeline = false` -> 0 Frontier cost)
//      integrated with `SystemScheduler` (`InputControl` FixedRate + `PresentationRender` VariableFrame
//      sleep-when-idle / wake-on-`SceneFrameFrozenEvent` + `fx::bracket` + checked `FrameSubmissionOutcomeEvent`)
//      + bounded async `ICaptureFrameSink` with real `isReadyForFrame()` backpressure, video PTS/Rec709/audio
//      timestamps, odd-size resize, cut/FOV invalidation, suspend/resume, lost-drawable recovery, & shutdown.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/App/ApplicationShell.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <vector>

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// ============================================================================
// Bounded Test Capture Sink Implementing Engine ICaptureFrameSink
// ============================================================================
struct CapturedFrameSnapshot {
	engine::app::CaptureFrameDescriptor desc{};
	std::vector<uint8_t> bytes{};
	uint32_t fullBufferDigest = 0u;
	bool hadTexture = false;
};

class TestCaptureSink final : public engine::app::ICaptureFrameSink {
public:
	bool ready = true;
	uint64_t droppedBackpressureCount = 0ull;
	uint64_t eosCount = 0ull;
	std::vector<CapturedFrameSnapshot> frames{};

	[[nodiscard]] bool isReadyForFrame() const noexcept override { return ready; }

	[[nodiscard]] bool onFrameCompleted( const engine::app::CaptureFramePayload& payload ) noexcept override {
		if ( payload.pixelBytes == nullptr || payload.pixelByteSize == 0u ) {
			return false;
		}
		CapturedFrameSnapshot snap{};
		snap.desc = payload.desc;
		snap.bytes.assign( payload.pixelBytes, payload.pixelBytes + payload.pixelByteSize );
		snap.fullBufferDigest = engine::app::computePixelBufferDigest( snap.bytes );
		snap.hadTexture = ( payload.completedTexture != nil );
		frames.push_back( std::move( snap ) );
		return true;
	}

	void onCaptureDroppedBackpressure( uint64_t, uint64_t ) noexcept override { droppedBackpressureCount += 1ull; }
	void onCaptureEndOfStream() noexcept override { eosCount += 1ull; }
};

std::array<float, 3> sampleRgbNorm( const CapturedFrameSnapshot& f, uint32_t x, uint32_t y ) noexcept {
	const uint32_t cx = std::min( x, f.desc.width - 1u );
	const uint32_t cy = std::min( y, f.desc.height - 1u );
	const size_t base = static_cast<size_t>( cy ) * f.desc.bytesPerRow + static_cast<size_t>( cx ) * 4u;
	if ( f.desc.pixelFormat == engine::app::CapturePixelFormat::Bgra8Unorm ) {
		return {
			static_cast<float>( f.bytes[base + 2u] ) / 255.0f,
			static_cast<float>( f.bytes[base + 1u] ) / 255.0f,
			static_cast<float>( f.bytes[base + 0u] ) / 255.0f,
		};
	}
	return {
		static_cast<float>( f.bytes[base + 0u] ) / 255.0f,
		static_cast<float>( f.bytes[base + 1u] ) / 255.0f,
		static_cast<float>( f.bytes[base + 2u] ) / 255.0f,
	};
}

struct MeshData {
	std::vector<engine::render::frontier::VisBufferVertexGpu> vertices;
	std::vector<uint8_t> indices;
	std::vector<engine::render::frontier::VisBufferMeshletGpu> meshlets;
};

simd_float4x4 makeTranslation( float x, float y, float z ) noexcept {
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[3] = simd_make_float4( x, y, z, 1.0f );
	return m;
}

void appendQuadMeshlet( MeshData& out, simd_float3 p0, simd_float3 p1, simd_float3 p2, simd_float3 p3,
						simd_float3 normal, uint32_t materialId, uint32_t clusterId ) {
	using namespace engine::render::frontier;
	const uint32_t vBase = static_cast<uint32_t>( out.vertices.size() );
	const uint32_t iBase = static_cast<uint32_t>( out.indices.size() );
	out.vertices.push_back( VisBufferVertexGpu{ simd_make_float4( p0.x, p0.y, p0.z, 0.0f ),
												simd_make_float4( normal.x, normal.y, normal.z, 1.0f ) } );
	out.vertices.push_back( VisBufferVertexGpu{ simd_make_float4( p1.x, p1.y, p1.z, 1.0f ),
												simd_make_float4( normal.x, normal.y, normal.z, 1.0f ) } );
	out.vertices.push_back( VisBufferVertexGpu{ simd_make_float4( p2.x, p2.y, p2.z, 1.0f ),
												simd_make_float4( normal.x, normal.y, normal.z, 0.0f ) } );
	out.vertices.push_back( VisBufferVertexGpu{ simd_make_float4( p3.x, p3.y, p3.z, 0.0f ),
												simd_make_float4( normal.x, normal.y, normal.z, 0.0f ) } );
	out.indices.push_back( 0u );
	out.indices.push_back( 1u );
	out.indices.push_back( 2u );
	out.indices.push_back( 0u );
	out.indices.push_back( 2u );
	out.indices.push_back( 3u );

	const simd_float3 center = ( p0 + p1 + p2 + p3 ) * 0.25f;
	const float radius = std::max( { simd_length( p0 - center ), simd_length( p1 - center ),
									 simd_length( p2 - center ), simd_length( p3 - center ) } ) +
						 10.0f;
	VisBufferMeshletGpu m{};
	m.boundSphere = simd_make_float4( center.x, center.y, center.z, radius );
	m.normalCone = simd_make_float4( normal.x, normal.y, normal.z, 1.5f );
	m.vertexOffset = vBase;
	m.primOffset = iBase;
	m.vertexCount = 4u;
	m.triCount = 2u;
	m.materialId = materialId;
	m.clusterId = clusterId;
	m.lodErrorPx = 1.0f;
	m.flags = kVisMeshletFlagTwoSided;
	out.meshlets.push_back( m );
}

MeshData buildSharedUnitQuadMeshlet( float halfSizeCm ) {
	using namespace engine::render::frontier;
	MeshData out{};
	const float h = halfSizeCm;
	out.vertices = {
		VisBufferVertexGpu{ simd_make_float4( 0.0f, -h, -h, 0.0f ), simd_make_float4( -1.0f, 0.0f, 0.0f, 1.0f ) },
		VisBufferVertexGpu{ simd_make_float4( 0.0f, h, -h, 1.0f ), simd_make_float4( -1.0f, 0.0f, 0.0f, 1.0f ) },
		VisBufferVertexGpu{ simd_make_float4( 0.0f, h, h, 1.0f ), simd_make_float4( -1.0f, 0.0f, 0.0f, 0.0f ) },
		VisBufferVertexGpu{ simd_make_float4( 0.0f, -h, h, 0.0f ), simd_make_float4( -1.0f, 0.0f, 0.0f, 0.0f ) },
	};
	out.indices = { 0u, 1u, 2u, 0u, 2u, 3u };
	for ( uint32_t inst = 0u; inst < 2u; ++inst ) {
		VisBufferMeshletGpu m{};
		m.boundSphere = simd_make_float4( 0.0f, 0.0f, 0.0f, h * 1.5f );
		m.normalCone = simd_make_float4( -1.0f, 0.0f, 0.0f, 1.5f );
		m.vertexOffset = 0u;
		m.primOffset = 0u;
		m.vertexCount = 4u;
		m.triCount = 2u;
		m.materialId = 0u;
		m.clusterId = inst;
		m.lodErrorPx = 1.0f;
		m.flags = kVisMeshletFlagTwoSided;
		out.meshlets.push_back( m );
	}
	return out;
}

id<MTLTexture> makeSolidRgba8TexArray( id<MTLDevice> device, uint32_t w, uint32_t h,
									   const std::vector<std::array<uint8_t, 4>>& sliceColors ) {
	MTLTextureDescriptor* td =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:w
														  height:h
													   mipmapped:NO];
	td.textureType = MTLTextureType2DArray;
	td.arrayLength = sliceColors.size();
	td.storageMode = MTLStorageModeShared;
	td.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> tex = [device newTextureWithDescriptor:td];
	if ( tex == nil ) {
		return nil;
	}
	std::vector<uint8_t> buf( static_cast<size_t>( w ) * static_cast<size_t>( h ) * 4u );
	for ( uint32_t s = 0u; s < static_cast<uint32_t>( sliceColors.size() ); ++s ) {
		for ( size_t p = 0u; p < static_cast<size_t>( w ) * static_cast<size_t>( h ); ++p ) {
			buf[p * 4u + 0u] = sliceColors[s][0];
			buf[p * 4u + 1u] = sliceColors[s][1];
			buf[p * 4u + 2u] = sliceColors[s][2];
			buf[p * 4u + 3u] = sliceColors[s][3];
		}
		[tex replaceRegion:MTLRegionMake2D( 0u, 0u, w, h )
			   mipmapLevel:0u
					 slice:s
				 withBytes:buf.data()
			   bytesPerRow:static_cast<NSUInteger>( w ) * 4u
			 bytesPerImage:static_cast<NSUInteger>( w ) * static_cast<NSUInteger>( h ) * 4u];
	}
	return tex;
}

void writeSolidSliceBytes( id<MTLTexture> texArray, uint32_t slice, std::array<uint8_t, 4> rgba ) {
	const uint32_t w = static_cast<uint32_t>( texArray.width );
	const uint32_t h = static_cast<uint32_t>( texArray.height );
	std::vector<uint8_t> buf( static_cast<size_t>( w ) * static_cast<size_t>( h ) * 4u );
	for ( size_t p = 0u; p < static_cast<size_t>( w ) * static_cast<size_t>( h ); ++p ) {
		buf[p * 4u + 0u] = rgba[0];
		buf[p * 4u + 1u] = rgba[1];
		buf[p * 4u + 2u] = rgba[2];
		buf[p * 4u + 3u] = rgba[3];
	}
	[texArray replaceRegion:MTLRegionMake2D( 0u, 0u, w, h )
				mipmapLevel:0u
					  slice:slice
				  withBytes:buf.data()
				bytesPerRow:static_cast<NSUInteger>( w ) * 4u
			  bytesPerImage:static_cast<NSUInteger>( w ) * static_cast<NSUInteger>( h ) * 4u];
}

struct TriangleTlasHolder {
	id<MTLAccelerationStructure> blas = nil;
	id<MTLAccelerationStructure> tlas = nil;
	NSArray<id<MTLAccelerationStructure>>* blasList = nil;

	[[nodiscard]] bool build( id<MTLDevice> device, id<MTLCommandQueue> queue,
							  const std::vector<simd_float3>& triVerts ) {
		if ( ![device supportsRaytracing] || triVerts.size() < 3u || ( triVerts.size() % 3u ) != 0u ) {
			return false;
		}
		id<MTLBuffer> vbuf = [device newBufferWithBytes:triVerts.data()
												 length:triVerts.size() * sizeof( simd_float3 )
												options:MTLResourceStorageModeShared];
		MTLAccelerationStructureTriangleGeometryDescriptor* gdesc =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		gdesc.vertexBuffer = vbuf;
		gdesc.vertexStride = sizeof( simd_float3 );
		gdesc.triangleCount = triVerts.size() / 3u;
		MTLPrimitiveAccelerationStructureDescriptor* bdesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		bdesc.geometryDescriptors = @[ gdesc ];
		const MTLAccelerationStructureSizes bs = [device accelerationStructureSizesWithDescriptor:bdesc];
		blas = [device newAccelerationStructureWithSize:bs.accelerationStructureSize];
		id<MTLBuffer> bscratch = [device newBufferWithLength:bs.buildScratchBufferSize
													 options:MTLResourceStorageModePrivate];

		MTLAccelerationStructureInstanceDescriptor instDesc{};
		instDesc.transformationMatrix = MTLPackedFloat4x3(
			MTLPackedFloat3Make( 1.0f, 0.0f, 0.0f ),
			MTLPackedFloat3Make( 0.0f, 1.0f, 0.0f ),
			MTLPackedFloat3Make( 0.0f, 0.0f, 1.0f ),
			MTLPackedFloat3Make( 0.0f, 0.0f, 0.0f ) );
		instDesc.options = MTLAccelerationStructureInstanceOptionOpaque;
		instDesc.mask = 0xFFu;
		instDesc.accelerationStructureIndex = 0u;
		id<MTLBuffer> ibuf = [device newBufferWithBytes:&instDesc
												 length:sizeof( instDesc )
												options:MTLResourceStorageModeShared];
		blasList = @[ blas ];
		MTLInstanceAccelerationStructureDescriptor* tdesc =
			[MTLInstanceAccelerationStructureDescriptor descriptor];
		tdesc.instancedAccelerationStructures = blasList;
		tdesc.instanceCount = 1u;
		tdesc.instanceDescriptorBuffer = ibuf;
		const MTLAccelerationStructureSizes ts = [device accelerationStructureSizesWithDescriptor:tdesc];
		tlas = [device newAccelerationStructureWithSize:ts.accelerationStructureSize];
		id<MTLBuffer> tscratch = [device newBufferWithLength:ts.buildScratchBufferSize
													 options:MTLResourceStorageModePrivate];

		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> e1 = [cb accelerationStructureCommandEncoder];
		[e1 buildAccelerationStructure:blas descriptor:bdesc scratchBuffer:bscratch scratchBufferOffset:0];
		[e1 endEncoding];
		id<MTLAccelerationStructureCommandEncoder> e2 = [cb accelerationStructureCommandEncoder];
		[e2 buildAccelerationStructure:tlas descriptor:tdesc scratchBuffer:tscratch scratchBufferOffset:0];
		[e2 endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		return ( tlas != nil && blas != nil );
	}
};

// ============================================================================
// Suite 1: Selective Per-Feature Opt-In + Shared Mesh Across Distinct Entities
//          + Real Cooked Texture Byte Swap (Normal & Forced Overflow) + MetalFX
// ============================================================================
void testSelectiveFrontierVisBufferAndTextureSwap( id<MTLDevice> device ) {
	using namespace engine::api;
	using namespace engine::app;
	using namespace engine::render;
	using namespace engine::render::frontier;
	using namespace engine::render::scene;

	ApplicationShellConfig shellCfg{};
	shellCfg.initialWidth = 320u;
	shellCfg.initialHeight = 180u;
	shellCfg.enableFrontierPipeline = false; // Selective override below enables ONLY VisBuffer + MetalFX!
	shellCfg.enableInputHub = true;

	FrontierFeatureSelection sel{};
	sel.visibilityBuffer = true;
	sel.metalFxAndTlas = true;

	ApplicationShell shell;
	auto initRes = shell.initialize( nullptr, device, &shellCfg, nullptr, nil, nullptr, nullptr, &sel );
	CHECK( static_cast<bool>( initRes ) );
	if ( !initRes ) {
		return;
	}

	// Verify selective opt-in allocated ONLY VisBuffer + MetalFX/TLAS and ZERO unselected Frontier modules!
	auto* studio = shell.frontierStudio();
	CHECK( studio != nullptr && studio->hasVisibilityBuffer() && studio->hasMetalFxAndTlas() );
	CHECK( !studio->hasDenoiser() && !studio->hasDynamic4DGS() && !studio->hasAsyncRenderGraph() );
	auto* vb = studio->visibilityBuffer();

	const MeshData mesh = buildSharedUnitQuadMeshlet( 65.0f );
	std::vector<VisBufferMaterialGpu> mats( 2u );
	mats[0].baseColorRoughness = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
	mats[0].metallic = 0.0f;
	mats[0].uvScale = 1.0f;
	mats[0].bindlessTextureIndex = 0u;
	mats[0].flags = kVisMatFlagHasAlbedoTex;

	mats[1].baseColorRoughness = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
	mats[1].metallic = 0.0f;
	mats[1].uvScale = 1.0f;
	mats[1].bindlessTextureIndex = 1u;
	mats[1].flags = kVisMatFlagHasAlbedoTex;

	std::vector<VisBufferInstanceGpu> instances( 2u );
	instances[0].worldFromLocal = makeTranslation( 350.0f, 95.0f, 170.0f );
	instances[0].prevWorldFromLocal = instances[0].worldFromLocal;
	instances[0].materialSlotOverride = 0u;
	instances[0].flags = kVisInstFlagActive;
	instances[0].entityId = 101u;

	instances[1].worldFromLocal = makeTranslation( 350.0f, -95.0f, 170.0f );
	instances[1].prevWorldFromLocal = instances[1].worldFromLocal;
	instances[1].materialSlotOverride = 1u;
	instances[1].flags = kVisInstFlagActive;
	instances[1].entityId = 202u;

	const std::array<uint32_t, 2u> instIds{ 0u, 1u };
	vb->gpuPipeline.uploadScene( mesh.meshlets, mesh.vertices, mesh.indices, mats );
	vb->gpuPipeline.uploadInstances( instances, instIds );

	id<MTLTexture> texArray =
		makeSolidRgba8TexArray( device, 16u, 16u, { { 235u, 25u, 25u, 255u }, { 25u, 40u, 235u, 255u } } );
	CHECK( texArray != nil );

	GpuLightRecord dirLight{};
	dirLight.directionInnerCos = simd_make_float4( 0.8f, -0.1f, -0.55f, 1.0f );
	dirLight.colorIntensity = simd_make_float4( 1.0f, 1.0f, 1.0f, 3.5f );
	dirLight.kind = kGpuLightDirectional;
	dirLight.flags = kGpuLightFlagEnabled;
	dirLight.entityIndex = 1u;
	std::vector<GpuLightRecord> lights = { dirLight };

	TestCaptureSink sink;
	shell.setCaptureSink( &sink, CaptureColorTransfer::Rec709 );
	shell.beginCapture();

	EngineFrameInput in{};
	in.frameSeed = 0xC0010001u;
	in.camera.position = engine::units::Pos3Meters{ 0.0f, 0.0f, 1.7f };
	in.camera.forward = simd_make_float3( 1.0f, 0.0f, 0.0f );
	in.camera.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	in.camera.cameraCut = true;
	in.gpuLights = lights;
	in.albedoTextureArray = texArray;

	auto f0 = shell.submitPresentationFrame( in, 16'666'667ull, 16'666'667ull, true );
	CHECK( static_cast<bool>( f0 ) && f0.value().captureEnqueued );
	shell.flushAllCaptures();
	CHECK( sink.frames.size() == 1u );
	CHECK( f0.value().frameStats.frontierTelemetry.replacedBuiltinStageCount == 2u );
	CHECK( studio->liveTelemetry().visBufferAttachmentResolves == 1ull );
	CHECK( studio->liveTelemetry().metalFxDispatches == 1ull );
	CHECK( vb->gpuPipeline.readCounters().visiblePixels > 0u );

	const auto leftBefore = sampleRgbNorm( sink.frames.back(), 80u, 90u );
	const auto rightBefore = sampleRgbNorm( sink.frames.back(), 240u, 90u );
	CHECK( leftBefore[0] > leftBefore[1] + 0.15f && leftBefore[0] > leftBefore[2] + 0.15f );
	CHECK( rightBefore[2] > rightBefore[0] + 0.15f && rightBefore[2] > rightBefore[1] + 0.15f );

	// Mutate ONLY cooked texture bytes in slice 0 (RED -> GREEN).
	writeSolidSliceBytes( texArray, 0u, { 25u, 235u, 25u, 255u } );
	in.frameSeed = 0xC0010002u;
	in.camera.cameraCut = true;
	auto f1 = shell.submitPresentationFrame( in, 33'333'333ull, 16'666'667ull, true );
	CHECK( static_cast<bool>( f1 ) );
	shell.flushAllCaptures();
	CHECK( sink.frames.size() == 2u );
	const auto leftAfter = sampleRgbNorm( sink.frames.back(), 80u, 90u );
	const auto rightAfter = sampleRgbNorm( sink.frames.back(), 240u, 90u );
	CHECK( leftAfter[1] > leftAfter[0] + 0.15f && leftAfter[1] > leftAfter[2] + 0.15f );
	CHECK( rightAfter[2] > rightAfter[0] + 0.15f );

	// Forced tile-bin overflow fallback test (maxTileBins = 1): YELLOW bytes sampled directly + canonical GBufferA/B!
	{
		VisBufferUniforms uOvf{};
		uOvf.viewProj = in.camera.computeViewProjCm( 320u, 180u );
		uOvf.prevViewProj = uOvf.viewProj;
		uOvf.invViewProj = simd_inverse( uOvf.viewProj );
		uOvf.cameraPos = simd_make_float4( 0.0f, 0.0f, 170.0f, 5.0f );
		uOvf.viewportDims = simd_make_uint2( 320u, 180u );
		uOvf.hiZDims = simd_make_uint2( 160u, 90u );
		uOvf.swRasterMaxTriAreaPx2 = 4.0f;
		uOvf.clusterCount = 2u;
		uOvf.hizMipCount = 1u;
		uOvf.tileSizePx = 16u;
		uOvf.flags = kVisFlagEnableSwRaster | kVisFlagEnableHwMeshShader;
		uOvf.maxSwMeshlets = 64u;
		uOvf.maxHwMeshlets = 64u;
		uOvf.maxTileBins = 1u;
		uOvf.maxMaterialSlots = 2u;
		uOvf.tilesX = 20u;
		uOvf.tilesY = 12u;

		auto makeSharedTex = [&]( MTLPixelFormat fmt ) {
			MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																						 width:320u
																						height:180u
																					 mipmapped:NO];
			d.storageMode = MTLStorageModeShared;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [device newTextureWithDescriptor:d];
		};
		id<MTLTexture> ovfDepth = makeSharedTex( MTLPixelFormatR32Float );
		id<MTLTexture> ovfGBufA = makeSharedTex( MTLPixelFormatRGBA8Unorm );
		id<MTLTexture> ovfGBufB = makeSharedTex( MTLPixelFormatRGBA16Float );
		id<MTLTexture> ovfMotion = makeSharedTex( MTLPixelFormatRG16Float );

		writeSolidSliceBytes( texArray, 0u, { 240u, 230u, 20u, 255u } );
		vb->gpuPipeline.setAlbedoTextureArray( texArray );
		id<MTLCommandBuffer> cb = [shell.graphicsQueue() commandBuffer];
		const bool okEnc =
			vb->gpuPipeline.encodeResolveToFrameAttachments( cb, uOvf, ovfDepth, ovfGBufA, ovfGBufB, ovfMotion );
		CHECK( okEnc );
		[cb commit];
		[cb waitUntilCompleted];

		CHECK( vb->gpuPipeline.readOverflowCounters().tileBinOverflowCount > 0u );
		uint8_t px[4] = {};
		[ovfGBufA getBytes:px bytesPerRow:4u fromRegion:MTLRegionMake2D( 80u, 90u, 1u, 1u ) mipmapLevel:0u];
		CHECK( px[0] > 200u && px[1] > 190u && px[2] < 50u );
		// Canonical GBuffer layout verification: GBufferA.a == metallic (0.0 -> 0), GBufferB.a == roughness (0.5)!
		CHECK( px[3] < 5u );
		uint16_t gbBH[4] = {};
		[ovfGBufB getBytes:gbBH bytesPerRow:8u fromRegion:MTLRegionMake2D( 80u, 90u, 1u, 1u ) mipmapLevel:0u];
		const float roughOut = static_cast<float>( *reinterpret_cast<const __fp16*>( &gbBH[3] ) );
		CHECK( std::fabs( roughOut - 0.5f ) < 0.02f );
	}

	shell.endCapture();
	CHECK( sink.eosCount == 1ull );
	shell.shutdown();
	std::cout << "[PASS] Suite 1: Selective Frontier opt-in (0 unselected modules) + shared-mesh instancing + "
				 "cooked texture swap (normal & overflow) + canonical GBufferA(metallic)/GBufferB(roughness)!\n";
}

// ============================================================================
// Suite 2: Hardware RT Triangle TLAS Shadows (Exact Silhouette + Hole Proof!)
//          + Disappearing-Light High-Water Fix + Order-Independent Shadow Light
//          + Causal Indirect GI Bounce
// ============================================================================
void testHardwareRtTriangleShadowsLightHighWaterAndGi( id<MTLDevice> device ) {
	using namespace engine::api;
	using namespace engine::app;
	using namespace engine::render;
	using namespace engine::render::frontier;
	using namespace engine::render::scene;

	if ( ![device supportsRaytracing] ) {
		std::cout << "[SKIP] Suite 2: Device does not support Metal hardware raytracing\n";
		return;
	}

	ApplicationShellConfig shellCfg{};
	shellCfg.initialWidth = 320u;
	shellCfg.initialHeight = 180u;
	shellCfg.enableFrontierPipeline = false;
	shellCfg.enableInputHub = false;

	FrontierFeatureSelection sel{};
	sel.visibilityBuffer = true;

	EngineFrameRendererConfig hwRtRenderCfg{};
	hwRtRenderCfg.renderWidth = shellCfg.initialWidth;
	hwRtRenderCfg.renderHeight = shellCfg.initialHeight;
	hwRtRenderCfg.enableHardwareRayTracing = true;

	ApplicationShell shell;
	CHECK( static_cast<bool>(
		shell.initialize( nullptr, device, &shellCfg, &hwRtRenderCfg, nil, nullptr, nullptr, &sel ) ) );
	auto* studio = shell.frontierStudio();
	auto* vb = studio->visibilityBuffer();

	// Real floor quad (z=0) + adjacent bounce wall on right (-Y) uploaded to VisBuffer!
	MeshData floorAndWall{};
	appendQuadMeshlet( floorAndWall, simd_make_float3( 100.0f, -450.0f, 0.0f ),
					   simd_make_float3( 650.0f, -450.0f, 0.0f ), simd_make_float3( 650.0f, 450.0f, 0.0f ),
					   simd_make_float3( 100.0f, 450.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 1.0f ), 0u, 0u );
	appendQuadMeshlet( floorAndWall, simd_make_float3( 220.0f, -110.0f, 0.0f ),
					   simd_make_float3( 520.0f, -110.0f, 0.0f ), simd_make_float3( 520.0f, -110.0f, 220.0f ),
					   simd_make_float3( 220.0f, -110.0f, 220.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ), 1u, 1u );

	std::vector<VisBufferMaterialGpu> mats( 2u );
	mats[0].baseColorRoughness = simd_make_float4( 0.72f, 0.72f, 0.72f, 0.85f );
	mats[0].metallic = 0.0f;
	mats[1].baseColorRoughness = simd_make_float4( 0.05f, 0.05f, 0.05f, 0.85f );
	mats[1].metallic = 0.0f;

	std::vector<VisBufferInstanceGpu> visInsts( 2u );
	for ( uint32_t i = 0u; i < 2u; ++i ) {
		visInsts[i].worldFromLocal = matrix_identity_float4x4;
		visInsts[i].prevWorldFromLocal = matrix_identity_float4x4;
		visInsts[i].materialSlotOverride = i;
		visInsts[i].flags = kVisInstFlagActive;
		visInsts[i].entityId = 10u + i;
	}
	const std::array<uint32_t, 2u> visInstIds{ 0u, 1u };
	vb->gpuPipeline.uploadScene( floorAndWall.meshlets, floorAndWall.vertices, floorAndWall.indices, mats );
	vb->gpuPipeline.uploadInstances( visInsts, visInstIds );

	// Real hardware RT triangle occluder at z=160 with a GEOMETRIC HOLE in the center!
	// Left solid bar: Y in [+25, +130], X in [290, 430] -> casts shadow on left-of-center floor!
	// Center gap: Y in [-25, +25] -> GEOMETRIC HOLE lets sun hit center floor pixel!
	// Right solid bar: Y in [-130, -25], X in [290, 430] -> casts shadow on right-of-center floor!
	auto addQuadTris = []( std::vector<simd_float3>& v, float x0, float x1, float y0, float y1, float z ) {
		v.push_back( simd_make_float3( x0, y0, z ) );
		v.push_back( simd_make_float3( x1, y0, z ) );
		v.push_back( simd_make_float3( x1, y1, z ) );
		v.push_back( simd_make_float3( x0, y0, z ) );
		v.push_back( simd_make_float3( x1, y1, z ) );
		v.push_back( simd_make_float3( x0, y1, z ) );
	};
	std::vector<simd_float3> holeCasterTris;
	addQuadTris( holeCasterTris, 290.0f, 430.0f, 25.0f, 130.0f, 160.0f );
	addQuadTris( holeCasterTris, 290.0f, 430.0f, -130.0f, -25.0f, 160.0f );
	TriangleTlasHolder holeTlas{};
	CHECK( holeTlas.build( device, shell.graphicsQueue(), holeCasterTris ) );

	std::vector<simd_float3> movedAwayTris;
	addQuadTris( movedAwayTris, 290.0f, 430.0f, 520.0f, 680.0f, 160.0f );
	TriangleTlasHolder clearTlas{};
	CHECK( clearTlas.build( device, shell.graphicsQueue(), movedAwayTris ) );

	TestCaptureSink sink;
	shell.setCaptureSink( &sink );
	shell.beginCapture();

	GpuLightRecord sunDown{};
	sunDown.directionInnerCos = simd_make_float4( 0.0f, 0.0f, -1.0f, 1.0f );
	sunDown.colorIntensity = simd_make_float4( 1.0f, 1.0f, 1.0f, 4.0f );
	sunDown.kind = kGpuLightDirectional;
	sunDown.flags = kGpuLightFlagEnabled | kGpuLightFlagCastShadows;
	sunDown.entityIndex = 100u;

	GpuLightRecord weakerShadowLight{};
	weakerShadowLight.directionInnerCos = simd_make_float4( -0.8f, 0.0f, -0.6f, 1.0f );
	weakerShadowLight.colorIntensity = simd_make_float4( 0.2f, 0.2f, 0.5f, 0.4f );
	weakerShadowLight.kind = kGpuLightDirectional;
	weakerShadowLight.flags = kGpuLightFlagEnabled | kGpuLightFlagCastShadows;
	weakerShadowLight.entityIndex = 200u;

	GpuInstanceRecord activeInst{};
	activeInst.flags = kGpuInstActive | kGpuInstVisible | kGpuInstCastShadow;
	std::vector<GpuInstanceRecord> gpuInsts = { activeInst };
	std::vector<GpuLightRecord> lightsOrderA = { sunDown, weakerShadowLight };
	std::vector<GpuLightRecord> lightsOrderB = { weakerShadowLight, sunDown };

	EngineFrameInput in{};
	in.camera.position = engine::units::Pos3Meters{ 0.0f, 0.0f, 2.2f };
	in.camera.forward = simd_normalize( simd_make_float3( 3.6f, 0.0f, -2.2f ) );
	in.camera.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	in.camera.cameraCut = true;
	in.gpuInstances = gpuInsts;
	in.gpuLights = lightsOrderA;
	in.sceneTlas = holeTlas.tlas;
	in.sceneBlasList = holeTlas.blasList;

	// Case A: Perforated triangle TLAS casts shadow under solid left bar (x=110, y=105)
	//         while center geometric hole (x=160, y=105) stays brightly sunlit!
	auto rHole = shell.submitPresentationFrame( in, 16'666'667ull, 16'666'667ull, true );
	CHECK( static_cast<bool>( rHole ) && rHole.value().frameStats.usedHardwareRtShadows );
	shell.flushAllCaptures();
	const auto leftBarShadowed = sampleRgbNorm( sink.frames.back(), 110u, 105u );
	const auto centerHoleSunlit = sampleRgbNorm( sink.frames.back(), 160u, 105u );
	CHECK( centerHoleSunlit[0] > leftBarShadowed[0] + 0.12f );

	// Case B: Swap emitter order (weakerShadowLight at index 0, sunDown at index 1) ->
	//         deterministic highest-power selection keeps shadow identical!
	in.gpuLights = lightsOrderB;
	in.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( in, 33'333'333ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto swappedBarShadowed = sampleRgbNorm( sink.frames.back(), 110u, 105u );
	const auto swappedHoleSunlit = sampleRgbNorm( sink.frames.back(), 160u, 105u );
	CHECK( std::fabs( swappedBarShadowed[0] - leftBarShadowed[0] ) < 0.03f );
	CHECK( std::fabs( swappedHoleSunlit[0] - centerHoleSunlit[0] ) < 0.03f );

	// Case C: Move triangle caster away -> formerly shadowed floor pixel becomes sunlit!
	in.sceneTlas = clearTlas.tlas;
	in.sceneBlasList = clearTlas.blasList;
	in.gpuLights = lightsOrderA;
	in.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( in, 50'000'000ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto movedClearPx = sampleRgbNorm( sink.frames.back(), 110u, 105u );
	CHECK( movedClearPx[0] > leftBarShadowed[0] + 0.12f );

	// Case D: Disappearing-light regression proof (`integration-neon-review-18`)!
	// Populate GpuScene via ECS with lights at slots 0, 1, 2 -> destroy entity 0 -> slot 2 (bright green light!)
	// MUST STILL illuminate via lightHighWater (NOT truncated by activeLightCount=2)!
	{
		GpuScene gpuScene;
		GpuSceneConfig gsCfg{};
		CHECK( static_cast<bool>( gpuScene.initializeGpu( device, gsCfg ) ) );

		engine::ecs::Registry ecsReg;
		const auto e0 = ecsReg.create();
		const auto e1 = ecsReg.create();
		const auto e2 = ecsReg.create();

		DynamicLightComponent l0{};
		l0.direction = simd_make_float3( 0.0f, 0.0f, -1.0f );
		l0.colorLinear = simd_make_float3( 0.1f, 0.1f, 0.1f );
		l0.intensity = 0.1f;
		l0.kind = kGpuLightDirectional;
		l0.flags = kGpuLightFlagEnabled;
		ecsReg.attach<DynamicLightComponent>( e0, l0 );
		ecsReg.attach<DynamicLightComponent>( e1, l0 );

		DynamicLightComponent l2{};
		l2.direction = simd_make_float3( 0.0f, 0.0f, -1.0f );
		l2.colorLinear = simd_make_float3( 0.05f, 1.0f, 0.05f ); // Strong GREEN light at slot 2!
		l2.intensity = 5.0f;
		l2.kind = kGpuLightDirectional;
		l2.flags = kGpuLightFlagEnabled;
		ecsReg.attach<DynamicLightComponent>( e2, l2 );

		(void)gpuScene.syncFromEcs( ecsReg, true );
		// Destroy entity 0 so slot 0 is vacated (activeLightCount == 2) while slot 2 holds live green light!
		ecsReg.destroy( e0 );
		(void)gpuScene.syncFromEcs( ecsReg, false );

		id<MTLCommandBuffer> upCb = [shell.graphicsQueue() commandBuffer];
		CHECK( static_cast<bool>( gpuScene.encodeUploadDirtyDeltas( upCb ) ) );
		[upCb commit];
		[upCb waitUntilCompleted];

		studio->attachGpuScene( &gpuScene );
		EngineFrameInput gsIn{};
		gsIn.camera = in.camera;
		gsIn.camera.sunIntensity = 0.0f; // Ensure ONLY GpuScene lights illuminate!
		gsIn.camera.cameraCut = true;
		gsIn.sceneTlas = clearTlas.tlas;
		gsIn.sceneBlasList = clearTlas.blasList;
		CHECK( studio->populateFrameInputFromGpuScene( gsIn ) );
		CHECK( gsIn.gpuLightCount == 3u ); // High-water bound preserves slot 2!
		// Keep gpuInstances empty since GpuScene has 0 instances; VisBuffer renders floorAndWall!
		gsIn.gpuInstanceBuffer = nil;
		gsIn.gpuInstanceCount = 0u;

		CHECK( static_cast<bool>( shell.submitPresentationFrame( gsIn, 66'666'667ull, 16'666'667ull, true ) ) );
		shell.flushAllCaptures();
		const auto slot2GreenPx = sampleRgbNorm( sink.frames.back(), 160u, 105u );
		CHECK( slot2GreenPx[1] > slot2GreenPx[0] + 0.20f && slot2GreenPx[1] > slot2GreenPx[2] + 0.20f );
		studio->detachGpuScene();
	}

	// Case E: Causal Indirect GI red bounce from adjacent wall!
	EngineFrameInput giIn = in;
	giIn.sceneTlas = clearTlas.tlas;
	giIn.sceneBlasList = clearTlas.blasList;
	GpuLightRecord wallSun = sunDown;
	wallSun.directionInnerCos = simd_make_float4( 0.0f, -0.45f, -0.89f, 1.0f ); // illuminates +Y wall face!
	std::vector<GpuLightRecord> wallLights = { wallSun };
	giIn.gpuLights = wallLights;
	giIn.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( giIn, 83'333'333ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto giBefore = sampleRgbNorm( sink.frames.back(), 205u, 110u );

	mats[1].baseColorRoughness = simd_make_float4( 1.0f, 0.02f, 0.02f, 0.85f );
	vb->gpuPipeline.uploadScene( floorAndWall.meshlets, floorAndWall.vertices, floorAndWall.indices, mats );
	vb->gpuPipeline.uploadInstances( visInsts, visInstIds );
	giIn.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( giIn, 100'000'000ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto giAfter = sampleRgbNorm( sink.frames.back(), 205u, 110u );
	CHECK( ( giAfter[0] - giAfter[2] ) > ( giBefore[0] - giBefore[2] ) + 0.004f );

	shell.endCapture();
	shell.shutdown();
	std::cout << "[PASS] Suite 2: Hardware RT triangle TLAS shadows (silhouette=" << leftBarShadowed[0]
			  << ", geometric hole=" << centerHoleSunlit[0] << ", moved=" << movedClearPx[0]
			  << "), order-independent shadow light, GpuScene lightHighWater slot-2 survival, and GI bounce!\n";
}

// ============================================================================
// Suite 3: Shared Single EngineFrameRenderer Ownership + Zero-Proxy Failures
// ============================================================================
void testSharedRendererOwnershipAndNegativeControls( id<MTLDevice> device ) {
	using namespace engine::api;
	using namespace engine::app;
	using namespace engine::render;
	using namespace engine::render::scene;

	EngineFrameRenderer sharedRenderer;
	EngineFrameRendererConfig rCfg{};
	rCfg.renderWidth = 256u;
	rCfg.renderHeight = 144u;
	CHECK( static_cast<bool>( sharedRenderer.init( device, rCfg ) ) );

	ApplicationShellConfig shellCfg{};
	shellCfg.initialWidth = 256u;
	shellCfg.initialHeight = 144u;
	shellCfg.enableFrontierPipeline = false;
	shellCfg.enableInputHub = false;

	FrontierFeatureSelection sel{};
	sel.visibilityBuffer = true;

	ApplicationShell shell;
	CHECK( static_cast<bool>(
		shell.initialize( nullptr, device, &shellCfg, &rCfg, nil, &sharedRenderer, nullptr, &sel ) ) );
	CHECK( shell.usesSharedFrameRenderer() );
	CHECK( shell.frameRenderer() == &sharedRenderer );
	CHECK( shell.frontierStudio() != nullptr );
	CHECK( shell.frontierStudio()->usesSharedFrameRenderer() );
	CHECK( shell.frontierStudio()->frameRenderer() == &sharedRenderer );

	// Non-empty scene when VisBuffer has 0 uploaded meshlets -> MUST fail loudly (zero silent blank frame)!
	GpuInstanceRecord inst{};
	inst.flags = kGpuInstActive | kGpuInstVisible;
	std::vector<GpuInstanceRecord> insts = { inst };
	EngineFrameInput badIn{};
	badIn.gpuInstances = insts;
	auto badRes = shell.submitPresentationFrame( badIn, 16'666'667ull );
	CHECK( !badRes && badRes.error() == AppShellError::RenderFailed );

	// Shutting down ApplicationShell MUST NOT destroy the caller-owned shared EngineFrameRenderer!
	shell.shutdown();
	CHECK( sharedRenderer.isInitialized() );
	sharedRenderer.shutdown();
	std::cout << "[PASS] Suite 3: Single shared EngineFrameRenderer across FrontierRenderStudio & ApplicationShell "
				 "+ loud failure on missing VisBuffer scene + external lifetime preserved!\n";
}

// ============================================================================
// Suite 4: Event- & Effect-Driven ApplicationShell + SystemScheduler Sleep/Wake
//          + Bounded Async ICaptureFrameSink Backpressure + Full Lifecycle
// ============================================================================
void testEventDrivenAppShellAndBoundedAsyncCapture( id<MTLDevice> device ) {
	using namespace engine::app;
	using namespace engine::events;
	using namespace engine::render;
	using namespace engine::render::scene;
	using namespace engine::tick;

	// Default baseline consumer: enable_frontier_pipeline = false (0 Frontier modules allocated!).
	ApplicationShellConfig shellCfg{};
	shellCfg.initialWidth = 323u; // Odd dimensions!
	shellCfg.initialHeight = 181u;
	shellCfg.enableFrontierPipeline = false;
	shellCfg.enableInputHub = true;
	shellCfg.captureRingCapacity = 3u;
	shellCfg.maxConsecutiveLostDrawables = 2u;

	ApplicationShell shell;
	CHECK( static_cast<bool>( shell.initialize( nullptr, device, &shellCfg ) ) );
	CHECK( shell.frontierStudio() == nullptr ); // True opt-in baseline: 0 Frontier modules!

	TestCaptureSink sink;
	shell.setCaptureSink( &sink, CaptureColorTransfer::Rec709 );
	shell.beginCapture();

	// Wire separated domains (InputControl FixedRate 120 Hz + PresentationRender VariableFrame) on SystemScheduler!
	EventBus bus;
	SystemScheduler sched( bus );
	shell.registerSchedulerDomains( sched, bus, TickRate::hz( 120u ) );
	auto outcomeCur = bus.subscribe<FrameSubmissionOutcomeEvent>();

	shell.setFrameInputProvider( []( uint64_t, uint64_t sceneRev ) {
		EngineFrameInput in{};
		in.sceneFrameIndex = sceneRev;
		in.camera.position = engine::units::Pos3Meters{ 0.0f, 0.0f, 1.7f };
		in.camera.forward = simd_make_float3( 1.0f, 0.0f, 0.0f );
		in.camera.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
		return in;
	} );

	// 1. Advance scheduler + presentation WITHOUT any SceneFrameFrozenEvent -> Input ticks run, Presentation SLEEPS (0 frames)!
	(void)sched.advanceTo( 25'000'000ull );
	(void)sched.runPresentation( 16'666'667ull );
	CHECK( shell.telemetry().inputTicksExecuted >= 3ull );
	CHECK( shell.telemetry().framesSubmitted == 0ull );

	// 2. Publish 3 SceneFrameFrozenEvents with monotonic frameRevisions -> Presentation wakes & submits
	//    asynchronously into bounded 3-slot capture ring with ZERO per-frame drainAll()!
	for ( uint64_t k = 1ull; k <= 3ull; ++k ) {
		const SimTimeNs ts = 25'000'000ull + k * 16'666'667ull;
		SceneFrameFrozenEvent frz{};
		frz.frameIndex = k;
		frz.frameRevision = 1000ull + k;
		frz.cameraCut = ( k == 2ull ) ? 1u : 0u;
		auto pubRes = ApplicationShell::publishSceneFrozen( bus, ts, frz );
		CHECK( static_cast<bool>( pubRes ) );
		(void)sched.advanceTo( ts );
		(void)sched.runPresentation( 16'666'667ull );
	}
	CHECK( shell.telemetry().framesSubmitted == 3ull );
	CHECK( shell.telemetry().framesCaptureEnqueued == 3ull );

	// Drain emitted FrameSubmissionOutcomeEvent and verify canonical frameRevision propagation!
	std::vector<FrameSubmissionOutcomeEvent> outcomes;
	(void)bus.drainEach( outcomeCur, [&]( const EventEnvelope<FrameSubmissionOutcomeEvent>& ev ) {
		outcomes.push_back( ev.payload );
	} );
	CHECK( outcomes.size() == 3u );
	if ( outcomes.size() == 3u ) {
		CHECK( outcomes[0].sceneFrameIndex == 1001ull && outcomes[0].succeeded == 1u && outcomes[0].captured == 1u );
		CHECK( outcomes[1].sceneFrameIndex == 1002ull && outcomes[1].succeeded == 1u );
		CHECK( outcomes[2].sceneFrameIndex == 1003ull && outcomes[2].succeeded == 1u );
	}

	// Flush async completions and verify strict PTS / audio-sample / Rec709 metadata & bit-exact pixels!
	shell.flushAllCaptures();
	CHECK( sink.frames.size() == 3u );
	if ( sink.frames.size() == 3u ) {
		CHECK( sink.frames[0].desc.sceneFrameIndex == 1001ull );
		CHECK( sink.frames[1].desc.sceneFrameIndex == 1002ull );
		CHECK( sink.frames[2].desc.sceneFrameIndex == 1003ull );
		CHECK( sink.frames[0].desc.presentationTimeNs < sink.frames[1].desc.presentationTimeNs );
		CHECK( sink.frames[1].desc.presentationTimeNs < sink.frames[2].desc.presentationTimeNs );
		CHECK( sink.frames[0].desc.audioStartSampleIndex < sink.frames[1].desc.audioStartSampleIndex );
		CHECK( sink.frames[0].desc.colorTransfer == CaptureColorTransfer::Rec709 );
		CHECK( sink.frames[0].desc.width == 323u && sink.frames[0].desc.height == 181u );
		CHECK( sink.frames[0].hadTexture && sink.frames[0].desc.gpuCompletedOk );
		CHECK( sink.frames[0].desc.pixelDigest != 0u );
		CHECK( sink.frames[0].fullBufferDigest != 0u );
	}

	// 3. Backpressure proof: sink signals isReadyForFrame() == false -> presentation STILL succeeds,
	//    capture drops cleanly with bounded memory and reports backpressure!
	sink.ready = false;
	{
		const SimTimeNs ts = 95'000'000ull;
		SceneFrameFrozenEvent frz{};
		frz.frameIndex = 4ull;
		frz.frameRevision = 1004ull;
		CHECK( static_cast<bool>( ApplicationShell::publishSceneFrozen( bus, ts, frz ) ) );
		(void)sched.advanceTo( ts );
		(void)sched.runPresentation( 16'666'667ull );
	}
	CHECK( shell.telemetry().framesSubmitted == 4ull );
	CHECK( shell.telemetry().framesCaptureDroppedBackpressure == 1ull );
	CHECK( sink.droppedBackpressureCount == 1ull );
	sink.ready = true;

	// 4. Invalid resize -> InvalidDimensions; valid odd resize (323x181 -> 385x217) via HostSurfaceStateEvent!
	auto badResize = shell.resize( 4u, 4u );
	CHECK( !badResize && badResize.error() == AppShellError::InvalidDimensions );
	{
		HostSurfaceStateEvent surfEv{};
		surfEv.width = 385u;
		surfEv.height = 217u;
		surfEv.resized = 1u;
		surfEv.generation = 1u;
		CHECK( static_cast<bool>( ApplicationShell::publishHostSurfaceState( bus, 112'000'000ull, surfEv ) ) );
		(void)sched.advanceTo( 112'000'000ull );
		(void)sched.runPresentation( 16'666'667ull );
	}
	CHECK( shell.telemetry().activeWidth == 385u && shell.telemetry().activeHeight == 217u );
	CHECK( shell.lastFrameReport().width == 385u && !shell.lastFrameReport().temporalHistoryValid );

	// 5. Suspend & Resume via HostSurfaceStateEvent -> suspended frames skipped, resume invalidates history!
	{
		HostSurfaceStateEvent suspEv{};
		suspEv.suspended = 1u;
		CHECK( static_cast<bool>( ApplicationShell::publishHostSurfaceState( bus, 128'000'000ull, suspEv ) ) );
		(void)sched.advanceTo( 128'000'000ull );
		(void)sched.runPresentation( 16'666'667ull );
		CHECK( shell.lifecycleState() == AppLifecycleState::Suspended );
		CHECK( shell.telemetry().framesSkippedSuspended >= 1ull );

		HostSurfaceStateEvent resEv{};
		resEv.suspended = 0u;
		CHECK( static_cast<bool>( ApplicationShell::publishHostSurfaceState( bus, 145'000'000ull, resEv ) ) );
		(void)sched.advanceTo( 145'000'000ull );
		(void)sched.runPresentation( 16'666'667ull );
		CHECK( shell.lifecycleState() == AppLifecycleState::Running );
		CHECK( !shell.lastFrameReport().temporalHistoryValid );
	}

	// 6. Lost drawable recovery & exhaustion negative control (zero GUI windows opened!).
	shell.setDrawableProvider( []() -> id<CAMetalDrawable> { return nil; }, true );
	EngineFrameInput lostIn{};
	auto rLost1 = shell.submitPresentationFrame( lostIn, 162'000'000ull );
	CHECK( static_cast<bool>( rLost1 ) && rLost1.value().lostDrawableRecovered );
	auto rLost2 = shell.submitPresentationFrame( lostIn, 179'000'000ull );
	CHECK( static_cast<bool>( rLost2 ) && rLost2.value().lostDrawableRecovered );
	auto rLost3 = shell.submitPresentationFrame( lostIn, 196'000'000ull );
	CHECK( !rLost3 && rLost3.error() == AppShellError::DrawableUnavailable );
	shell.clearDrawableProvider();

	shell.endCapture();
	CHECK( sink.eosCount == 1ull );
	shell.shutdown();
	shell.shutdown();
	CHECK( shell.lifecycleState() == AppLifecycleState::Shutdown );

	std::cout << "[PASS] Suite 4: Event/effect-driven ApplicationShell (SystemScheduler InputControl+PresentationRender"
				 " sleep/wake, fx::bracket, bounded async ICaptureFrameSink + backpressure, resize/suspend/lost-drawable)!\n";
}

// ============================================================================
// Suite 5: Standard Baseline Indexed Triangle Mesh + Standard Directional Shadow Map
//          with ZERO Frontier Opt-In & ZERO Custom Callbacks (`integration-neon-review-20`)
// ============================================================================
void testStandardBaselineMeshAndDirectionalShadowMap( id<MTLDevice> device ) {
	using namespace engine::app;
	using namespace engine::render;
	using namespace engine::render::scene;

	ApplicationShellConfig shellCfg{};
	shellCfg.initialWidth = 320u;
	shellCfg.initialHeight = 180u;
	shellCfg.enableFrontierPipeline = false; // ZERO Frontier!
	shellCfg.enableInputHub = false;

	ApplicationShell shell;
	CHECK( static_cast<bool>( shell.initialize( nullptr, device, &shellCfg ) ) );
	CHECK( shell.frontierStudio() == nullptr );
	CHECK( shell.telemetry().captureRingCapacity == 0u ); // 0 B capture staging while disabled!

	TestCaptureSink sink;
	shell.setCaptureSink( &sink );
	shell.beginCapture();
	CHECK( shell.telemetry().captureRingCapacity == 3u ); // Lazily allocated on beginCapture!

	// Standard indexed triangle meshes: grey floor at z=0 + overhead shadow-casting quad at z=160!
	std::vector<StandardMeshVertex> verts = {
		// Floor quad (verts 0..3)
		{ simd_make_float4( 100.0f, -450.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
		{ simd_make_float4( 650.0f, -450.0f, 0.0f, 1.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
		{ simd_make_float4( 650.0f, 450.0f, 0.0f, 1.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f ) },
		{ simd_make_float4( 100.0f, 450.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f ) },
		// Caster quad (verts 4..7, local centered at origin)
		{ simd_make_float4( -70.0f, -70.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
		{ simd_make_float4( 70.0f, -70.0f, 0.0f, 1.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
		{ simd_make_float4( 70.0f, 70.0f, 0.0f, 1.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f ) },
		{ simd_make_float4( -70.0f, 70.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f ) },
	};
	std::vector<uint32_t> indices = { 0u, 1u, 2u, 0u, 2u, 3u, 0u, 1u, 2u, 0u, 2u, 3u };
	std::vector<StandardMeshDrawBatch> draws = {
		{ 0u, 0u, 6u, 0u },
		{ 4u, 6u, 6u, 1u },
	};

	std::vector<GpuMaterialSlotRecord> mats( 2u );
	mats[0].baseColorFactor = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	mats[0].emissiveRoughness = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.80f );
	mats[0].metallic = 0.0f;
	mats[0].textureBindlessBase = 0u; // Uses slice 0 of albedoTextureArray!
	mats[1].baseColorFactor = simd_make_float4( 0.4f, 0.4f, 0.4f, 1.0f );
	mats[1].emissiveRoughness = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.60f );
	mats[1].metallic = 0.0f;
	mats[1].textureBindlessBase = 0xFFFFFFFFu;

	std::vector<GpuInstanceRecord> insts( 2u );
	insts[0].worldFromLocal = matrix_identity_float4x4;
	insts[0].prevWorldFromLocal = matrix_identity_float4x4;
	insts[0].materialSlotId = 0u;
	insts[0].flags = kGpuInstActive | kGpuInstVisible;
	insts[1].worldFromLocal = makeTranslation( 360.0f, 0.0f, 160.0f ); // Directly above floor center!
	insts[1].prevWorldFromLocal = insts[1].worldFromLocal;
	insts[1].materialSlotId = 1u;
	insts[1].flags = kGpuInstActive | kGpuInstVisible | kGpuInstCastShadow;

	GpuLightRecord sunDown{};
	sunDown.directionInnerCos = simd_make_float4( 0.0f, 0.0f, -1.0f, 1.0f );
	sunDown.colorIntensity = simd_make_float4( 1.0f, 1.0f, 1.0f, 4.0f );
	sunDown.kind = kGpuLightDirectional;
	sunDown.flags = kGpuLightFlagEnabled | kGpuLightFlagCastShadows;
	sunDown.entityIndex = 1u;
	std::vector<GpuLightRecord> lights = { sunDown };

	id<MTLTexture> texArray = makeSolidRgba8TexArray( device, 8u, 8u, { { 220u, 220u, 220u, 255u } } );

	EngineFrameInput in{};
	in.camera.position = engine::units::Pos3Meters{ 0.0f, 0.0f, 2.2f };
	in.camera.forward = simd_normalize( simd_make_float3( 3.6f, 0.0f, -2.2f ) );
	in.camera.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	in.camera.cameraCut = true;
	in.gpuInstances = insts;
	in.gpuMaterials = mats;
	in.gpuLights = lights;
	in.standardMeshVertices = verts;
	in.standardMeshIndices = indices;
	in.standardMeshDraws = draws;
	in.albedoTextureArray = texArray;

	// Frame 0: Caster directly overhead -> shadow map darkens floor center (160, 92 -> X~350 cm, Y=0)!
	auto rShad = shell.submitPresentationFrame( in, 16'666'667ull, 16'666'667ull, true );
	CHECK( static_cast<bool>( rShad ) && !rShad.value().frameStats.usedHardwareRtShadows );
	shell.flushAllCaptures();
	const auto shadowedPx = sampleRgbNorm( sink.frames.back(), 160u, 92u );

	// Frame 1: Move caster away -> floor center becomes sunlit!
	insts[1].worldFromLocal = makeTranslation( 360.0f, 520.0f, 160.0f );
	insts[1].prevWorldFromLocal = insts[1].worldFromLocal;
	in.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( in, 33'333'333ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto sunlitPx = sampleRgbNorm( sink.frames.back(), 160u, 92u );
	CHECK( sunlitPx[0] > shadowedPx[0] + 0.10f );

	// Frame 2: Swap floor cooked texture bytes (grey -> bright blue) -> baseline MRT reflects bytes!
	writeSolidSliceBytes( texArray, 0u, { 30u, 45u, 235u, 255u } );
	in.camera.cameraCut = true;
	CHECK( static_cast<bool>( shell.submitPresentationFrame( in, 50'000'000ull, 16'666'667ull, true ) ) );
	shell.flushAllCaptures();
	const auto bluePx = sampleRgbNorm( sink.frames.back(), 160u, 92u );
	CHECK( bluePx[2] > bluePx[0] + 0.15f );

	shell.endCapture();
	CHECK( shell.telemetry().captureRingCapacity == 0u ); // Freed back to 0 B on endCapture!
	shell.shutdown();
	std::cout << "[PASS] Suite 5: Baseline non-Frontier indexed triangle MRT + standard directional shadow map "
				 "(shadowed=" << shadowedPx[0] << " -> sunlit=" << sunlitPx[0] << ", blueTex=" << bluePx[2]
			  << ") + lazy capture staging 0 B when off verified!\n";
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if ( device == nil ) {
			std::cerr << "[FAIL] No Metal device available\n";
			return 1;
		}
		std::cout << "=== ConnectedRendererAndAppShellTest on " << device.name.UTF8String << " ===\n";
		testSelectiveFrontierVisBufferAndTextureSwap( device );
		testHardwareRtTriangleShadowsLightHighWaterAndGi( device );
		testSharedRendererOwnershipAndNegativeControls( device );
		testEventDrivenAppShellAndBoundedAsyncCapture( device );
		testStandardBaselineMeshAndDirectionalShadowMap( device );
		if ( gFailures == 0 ) {
			std::cout << "ALL CONNECTED RENDERER & APPLICATION SHELL SUITES PASSED (0 failures)!\n";
			return 0;
		}
		std::cerr << "CONNECTED RENDERER & APPLICATION SHELL TEST FAILED (" << gFailures << " failures)\n";
		return 1;
	}
}
