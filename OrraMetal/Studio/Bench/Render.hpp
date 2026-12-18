#pragma once

// Bindless residency & VisBuffer VRAM architecture, dual-queue async render graph &
// Apple Silicon TBDR subpass fusion, spatiotemporal ray-tracing denoiser, perceptual
// visual-regression gate (SSIM / NVIDIA LDR-FLIP / CIEDE2000) and dynamic 4DGS playback:
// live pure-C++20 CPU oracles of BindlessResidencyAndVisBuffer,
// AsyncRenderGraphTbdrAndProfiling, SpatiotemporalDenoiserAndRayReconstruction and
// Dynamic4DGSAndNeuralEngineRuntime.

#include "Bench.hpp"
#include "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.hpp"
#include "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.hpp"
#include "Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp"
#include "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class RenderLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "render", "Render architecture",
				 "bindless VisBuffer VRAM, async compute & TBDR subpass fusion, spatiotemporal "
				 "denoising, SSIM/FLIP/CIEDE2000 perceptual metrics and dynamic 4DGS playback.",
				 "OrraMetal/Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice( "resolution", resolution_,
					  { "1280x720", "1920x1080", "2560x1440", "3840x2160" },
					  "Display viewport resolution driving VisBuffer, TBDR and VRAM sizing." );
		knobs.whole( "materialCount", materialCount_, 16, 2048,
					 "Active bindless material / texture / buffer residency count." );
		knobs.number( "sampleNoise", sampleNoise_, 0., .6,
					  "Monte Carlo path-traced sample noise standard deviation." );
		knobs.number( "temporalAlpha", temporalAlpha_, .03, 1.,
					  "Temporal accumulation blend weight (smaller accumulates more frames)." );
		knobs.number( "playbackTimeSec", playbackTimeSec_, 0., 8.,
					  "Volumetric 4DGS playback timestamp in seconds (4 s ping-pong loop)." );
		knobs.flag( "checkerboardVis", checkerboardVis_,
					"Enable half-width checkerboard 64-bit Visibility Buffer." );
		knobs.flag( "enableTbdrFusion", enableTbdrFusion_,
					"Fuse compatible Apple Silicon TBDR render subpasses into on-chip tile SRAM." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		planGraph();
		evalMetrics();
	}

	void results( Json& out ) const override {
		Json charts =
			Json::array()
				.push( chart( "Windowed SSIM vs ray sample noise", "Noise sigma", "SSIM",
							  { ssimRawCurve_, ssimDenoisedCurve_ } ) )
				.push( chart( "NVIDIA LDR-FLIP vs ray sample noise", "Noise sigma", "Mean FLIP",
							  { flipRawCurve_, flipDenoisedCurve_ } ) )
				.push( chart( "Sharma CIEDE2000 vs ray sample noise", "Noise sigma", "Mean DeltaE2000",
							  { deltaERawCurve_, deltaEDenoisedCurve_ } ) );

		out.set( "width", uint64_t( renderWidth_ ) )
			.set( "height", uint64_t( renderHeight_ ) )
			.set( "visBufferVramMB", rounded( visBufferVramMB_, 100. ) )
			.set( "denoiserVramMB", rounded( denoiserVramMB_, 100. ) )
			.set( "d4gsVramMB", rounded( d4gsVramMB_, 100. ) )
			.set( "orraTotalVramMB", rounded( orraTotalVramMB_, 100. ) )
			.set( "ue59BaselineVramMB", rounded( ue59BaselineVramMB_, 100. ) )
			.set( "vramSavingsRatio", rounded( vramSavingsRatio_, 100. ) )
			.set( "bindlessActiveHandles", uint64_t( bindlessActiveHandles_ ) )
			.set( "bindlessTableKB", rounded( bindlessTableKB_, 10. ) )
			.set( "rawSsim", rounded( rawPerceptual_.ssim, 10000. ) )
			.set( "denoisedSsim", rounded( denoisedPerceptual_.ssim, 10000. ) )
			.set( "rawMeanFlip", rounded( rawPerceptual_.meanFlip, 10000. ) )
			.set( "denoisedMeanFlip", rounded( denoisedPerceptual_.meanFlip, 10000. ) )
			.set( "denoisedP95Flip", rounded( denoisedPerceptual_.p95Flip, 10000. ) )
			.set( "rawDeltaE2000", rounded( rawPerceptual_.meanDeltaE2000, 1000. ) )
			.set( "denoisedDeltaE2000", rounded( denoisedPerceptual_.meanDeltaE2000, 1000. ) )
			.set( "denoisedPsnrDb", rounded( denoisedPerceptual_.psnrDb, 100. ) )
			.set( "perceptualGatePassed", denoisedPerceptual_.passed != 0u )
			.set( "denoiserSnrGainDb", rounded( denoiserQuality_.snrGainDb, 100. ) )
			.set( "denoiserEdgePreservation", rounded( denoiserQuality_.edgePreservationScore, 1000. ) )
			.set( "fireflyRejectedCount", uint64_t( denoiserQuality_.fireflyRejectedCount ) )
			.set( "graphPassCount", uint64_t( schedReport_.passCount ) )
			.set( "asyncComputePasses", uint64_t( schedReport_.asyncComputePassCount ) )
			.set( "emittedSyncPoints", uint64_t( schedReport_.emittedSyncPointCount ) )
			.set( "prunedBarriers", uint64_t( schedReport_.prunedRedundantBarriers ) )
			.set( "singleQueueUs", rounded( schedReport_.singleQueueTotalUs, 10. ) )
			.set( "dualQueueMakespanUs", rounded( schedReport_.dualQueueMakespanUs, 10. ) )
			.set( "asyncSpeedup", rounded( schedReport_.theoreticalSpeedup, 1000. ) )
			.set( "tbdrEncodersBefore", uint64_t( tbdrReport_.encoderCountBefore ) )
			.set( "tbdrEncodersAfter", uint64_t( tbdrReport_.encoderCountAfter ) )
			.set( "tbdrFusedGroups", uint64_t( tbdrReport_.fusedGroupCount ) )
			.set( "tbdrMemorylessTargets", uint64_t( tbdrReport_.memorylessResourceCount ) )
			.set( "tbdrSavedDramMB", rounded( tbdrReport_.totalSavedDramMB, 100. ) )
			.set( "drsScale", rounded( drsState_.currentScale, 1000. ) )
			.set( "d4gsPlaybackSec", rounded( d4gs_.playbackTimeSec(), 1000. ) )
			.set( "d4gsPlaybackPhase01", rounded( d4gsPlaybackPhase01_, 1000. ) )
			.set( "d4gsActiveSplats", uint64_t( d4gs_.telemetry().activeSplats ) )
			.set( "d4gsVisibleSplats", uint64_t( d4gs_.telemetry().visibleSplats ) )
			.set( "d4gsMeanCoverage", rounded( d4gsMeanCoverage_, 1000. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", scheduleFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{ owner + ".evalMetrics",
							 "Runs spatiotemporal denoising, SSIM/FLIP/CIEDE2000 perceptual sweeps, "
							 "VRAM sizing and 4DGS volumetric evaluation.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 evalMetrics();
								 return remote::ok( state() );
							 } } );
		methods.add( Method{ owner + ".planGraph",
							 "Compiles the dual-queue async compute schedule and Apple Silicon TBDR "
							 "subpass fusion plan.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 planGraph();
								 return remote::ok( state() );
							 } } );
		methods.add( Method{ owner + ".reset",
							 "Resets bindless residency, render graph, denoiser history and 4DGS state.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using BindlessCfg = ::engine::render::frontier::BindlessResidencyAndVisBufferConfig;
	using BindlessMgr = ::engine::render::frontier::BindlessResidencyManager;
	using GraphCfg = ::engine::render::graph::AsyncRenderGraphTbdrAndProfilingConfig;
	using ScheduleCompiler = ::engine::render::graph::AsyncComputeScheduleCompiler;
	using ScheduleReport = ::engine::render::graph::AsyncScheduleReport;
	using TbdrPlanner = ::engine::render::graph::TbdrSubpassFusionPlanner;
	using TbdrReport = ::engine::render::graph::TbdrFusionReport;
	using DrsGov = ::engine::render::graph::DynamicResolutionGovernor;
	using DrsState = ::engine::render::graph::DrsControllerState;
	using PerceptualEval = ::engine::render::graph::PerceptualDiffEvaluator;
	using PerceptualMetrics = ::engine::render::graph::PerceptualDiffMetrics;
	using DenoiserCfg = ::engine::render::denoising::SpatiotemporalDenoiserConfig;
	using DenoiserEngine = ::engine::render::denoising::SpatiotemporalDenoiserEngine;
	using DenoiserMetrics = ::engine::render::denoising::DenoiserQualityMetrics;
	using D4gsCfg = ::engine::render::neural::Dynamic4DGSAndNeuralEngineConfig;
	using D4gsEngine = ::engine::render::neural::Dynamic4DGSAndNeuralEngine;

	static constexpr uint32_t kEvalW = 32u;
	static constexpr uint32_t kEvalH = 24u;

	[[nodiscard]] static float hashSigned( uint32_t seed ) noexcept {
		uint32_t x = seed * 747796405u + 2891336453u;
		x = ( ( x >> ( ( x >> 28u ) + 4u ) ) ^ x ) * 277803737u;
		x = ( x >> 22u ) ^ x;
		const float u0 = float( x & 0xFFFFu ) * ( 1.0f / 65535.0f );
		const float u1 = float( ( x >> 16u ) & 0xFFFFu ) * ( 1.0f / 65535.0f );
		return ( u0 + u1 - 1.0f ) * 2.4494897f; // zero-mean, unit-variance triangular approx
	}

	void parseResolution() noexcept {
		if ( resolution_ == "1280x720" ) {
			renderWidth_ = 1280u;
			renderHeight_ = 720u;
		} else if ( resolution_ == "1920x1080" ) {
			renderWidth_ = 1920u;
			renderHeight_ = 1080u;
		} else if ( resolution_ == "3840x2160" ) {
			renderWidth_ = 3840u;
			renderHeight_ = 2160u;
		} else {
			renderWidth_ = 2560u;
			renderHeight_ = 1440u;
		}
	}

	void reset() {
		initialized_ = true;
		planGraph();
		evalMetrics();
	}

	void evaluateVramAndBindless() {
		parseResolution();
		const uint32_t mats = static_cast<uint32_t>( std::clamp<int64_t>( materialCount_, 16, 2048 ) );

		BindlessCfg bcfg{};
		bcfg.enabled = true;
		bcfg.visbufferWidth = renderWidth_;
		bcfg.visbufferHeight = renderHeight_;
		bcfg.enableCheckerboardHalfWidth = checkerboardVis_;
		bcfg.hizWidth = std::max( renderWidth_ / 4u, 64u );
		bcfg.hizHeight = std::max( renderHeight_ / 4u, 36u );
		bcfg.maxMaterials = mats;
		bcfg.maxBindlessBuffers = std::max( 512u, mats * 2u );
		bcfg.maxBindlessTextures = std::max( 512u, mats * 3u );
		bcfg.maxBindlessSamplers = 128u;
		bcfg.maxBindlessTlas = 16u;

		bindless_.initialize( bcfg );
		for ( uint32_t i = 0u; i < mats; ++i ) {
			(void)bindless_.allocateBuffer( 0x100000ull + uint64_t( i ) * 256ull, 256ull, 256u );
			(void)bindless_.allocateTexture( 0x200000ull + uint64_t( i ) * 4096ull, 65536ull );
		}
		(void)bindless_.allocateSampler( 0x300000ull );
		(void)bindless_.allocateTlas( 0x400000ull, 1024ull * 1024ull );
		bindlessActiveHandles_ = bindless_.totalActiveCount();
		bindlessTableKB_ = double( bindless_.gpuTableBytes() ) / 1024.0;

		const size_t visBytes = bcfg.estimatePipelineVramBytes();
		visBufferVramMB_ = double( visBytes ) / ( 1024.0 * 1024.0 );

		// Denoiser UMA footprint at internal half-resolution (exact engine struct sizes)
		namespace dn = ::engine::render::denoising;
		const size_t denW = std::max<size_t>( renderWidth_ / 2u, 64u );
		const size_t denH = std::max<size_t>( renderHeight_ / 2u, 36u );
		const size_t denPx = denW * denH;
		const size_t denBytes = 2u * denPx * sizeof( dn::DenoiserGBufferSample ) +
								4u * denPx * sizeof( dn::DenoiserSignalSample ) +
								2u * denPx * sizeof( dn::DenoiserHistoryPixel ) +
								sizeof( dn::DenoiserNeuralWeights ) + sizeof( dn::DenoiserPassCounters );
		denoiserVramMB_ = double( denBytes ) / ( 1024.0 * 1024.0 );

		// Dynamic 4DGS footprint at half-res volumetric layer
		D4gsCfg g4cfg{};
		g4cfg.enabled = true;
		g4cfg.renderWidth = std::max( renderWidth_ / 4u, 64u );
		g4cfg.renderHeight = std::max( renderHeight_ / 4u, 36u );
		g4cfg.max4DGaussians = 16384u;
		const auto d4vram = ::engine::render::neural::estimateDynamic4DGSVramBytes( g4cfg );
		d4gsVramMB_ = double( d4vram.totalBytes() ) / ( 1024.0 * 1024.0 );

		orraTotalVramMB_ = visBufferVramMB_ + denoiserVramMB_ + d4gsVramMB_;

		// UE 5.9 baseline reference (full 4-RT G-Buffer 32 B/px + Nanite Vis/HiZ + Lumen/RT denoiser baseline)
		const double resScale =
			( double( renderWidth_ ) * double( renderHeight_ ) ) / ( 1920.0 * 1080.0 );
		const double ueGbufAndVisMB =
			( double( renderWidth_ ) * double( renderHeight_ ) * 48.0 ) / ( 1024.0 * 1024.0 );
		const double ueDenoiserBaselineMB = double( DenoiserCfg{}.referenceBaselineVramMiB ) * resScale;
		const double ueMaterialUniformMB = double( mats ) * 0.04;
		ue59BaselineVramMB_ = ueGbufAndVisMB + ueDenoiserBaselineMB + ueMaterialUniformMB;
		vramSavingsRatio_ = orraTotalVramMB_ > 1.e-4 ? ( ue59BaselineVramMB_ / orraTotalVramMB_ ) : 1.0;
	}

	void planGraph() {
		namespace rg = ::engine::render::graph;
		parseResolution();

		GraphCfg gcfg{};
		gcfg.enableAsyncComputeScheduling = true;
		gcfg.enableTbdrSubpassFusion = enableTbdrFusion_;
		gcfg.enableDrsGovernor = true;
		gcfg.enablePerceptualGate = true;
		compiler_.setConfig( gcfg );
		tbdr_.setConfig( gcfg );
		drs_.configure( gcfg );

		const auto memRgba16 =
			rg::TextureDesc::renderTargetMemoryless( renderWidth_, renderHeight_, rg::TextureFormat::RGBA16Float );
		const auto memRgba8 =
			rg::TextureDesc::renderTargetMemoryless( renderWidth_, renderHeight_, rg::TextureFormat::RGBA8Unorm );
		const auto memDepth =
			rg::TextureDesc::renderTargetMemoryless( renderWidth_, renderHeight_, rg::TextureFormat::Depth32Float );
		const auto shadowDesc =
			rg::TextureDesc::tex2D( 2048u, 2048u, rg::TextureFormat::R32Float,
									rg::kTexUsageShaderRead | rg::kTexUsageShaderWrite );
		const auto aoDesc =
			rg::TextureDesc::tex2D( renderWidth_ / 2u, renderHeight_ / 2u, rg::TextureFormat::R16Float,
									rg::kTexUsageShaderRead | rg::kTexUsageShaderWrite );
		const auto finalDesc =
			rg::TextureDesc::tex2D( renderWidth_, renderHeight_, rg::TextureFormat::BGRA8Unorm,
									rg::kTexUsageRenderTarget | rg::kTexUsageShaderRead );

		// Resources: 0=Depth, 1=GBufAlbedo, 2=GBufNormal, 3=HdrLit, 4=ShadowAtlas, 5=AsyncSsao, 6=Backbuffer
		const std::array<rg::AsyncResourceDesc, 7> resources = { {
			rg::AsyncResourceDesc::make( "SceneDepth", memDepth, false, false, false ),
			rg::AsyncResourceDesc::make( "GBufAlbedo", memRgba8, false, false, false ),
			rg::AsyncResourceDesc::make( "GBufNormal", memRgba16, false, false, false ),
			rg::AsyncResourceDesc::make( "HdrLit", memRgba16, false, false, false ),
			rg::AsyncResourceDesc::make( "ShadowAtlas", shadowDesc, false, false, true ),
			rg::AsyncResourceDesc::make( "AsyncSsao", aoDesc, false, false, true ),
			rg::AsyncResourceDesc::make( "Backbuffer", finalDesc, false, true, false ),
		} };

		const float pixelScale =
			float( ( double( renderWidth_ ) * double( renderHeight_ ) ) / ( 2560.0 * 1440.0 ) );
		const float matScale = 1.0f + float( materialCount_ ) / 1024.0f;

		std::vector<rg::AsyncPassDesc> passes;
		passes.reserve( 7u );
		// 0: Async Compute Shadow & Hi-Z Cull
		passes.push_back(
			rg::AsyncPassDesc::make( "ShadowVsmCull", rg::kQueueAsyncCompute, 950.0f * pixelScale, true )
				.addWrite( 4u ) );
		// 1: Async Compute Volumetric / SSAO Prepass
		passes.push_back(
			rg::AsyncPassDesc::make( "AsyncSsaoFog", rg::kQueueAsyncCompute, 780.0f * pixelScale, true )
				.addWrite( 5u ) );
		// 2: TBDR G-Buffer / VisBuffer Resolve (Graphics)
		passes.push_back(
			rg::AsyncPassDesc::make( "VisGBuffer", rg::kQueueGraphics, 1400.0f * pixelScale * matScale )
				.addWrite( 0u )
				.addWrite( 1u )
				.addWrite( 2u ) );
		// 3: TBDR Deferred Lighting Subpass (fuses with pass 2 on Apple Silicon tile SRAM!)
		passes.push_back(
			rg::AsyncPassDesc::make( "DeferredLighting", rg::kQueueGraphics, 1850.0f * pixelScale )
				.addRead( 0u )
				.addRead( 1u )
				.addRead( 2u )
				.addRead( 4u, true )
				.addRead( 5u, true )
				.addWrite( 3u ) );
		// 4: TBDR Sky & Translucency Subpass (fuses into same tile encoder!)
		passes.push_back(
			rg::AsyncPassDesc::make( "SkyTranslucency", rg::kQueueGraphics, 620.0f * pixelScale )
				.addRead( 0u )
				.addReadWrite( 3u ) );
		// 5: TBDR Tonemap & Composite Subpass (fuses into same tile encoder -> writes Backbuffer)
		passes.push_back(
			rg::AsyncPassDesc::make( "TonemapComposite", rg::kQueueGraphics, 540.0f * pixelScale )
				.addRead( 3u )
				.addWrite( 6u ) );

		if ( const auto res = compiler_.compile( resources, passes ); res ) {
			schedReport_ = res.value();
			tbdrReport_ = tbdr_.plan( resources, passes, compiler_.scheduledPasses() );
		} else {
			schedReport_ = ScheduleReport{};
			tbdrReport_ = TbdrReport{};
		}

		// Feed compiled dual-queue frame time into closed-loop DRS governor
		const float frameMs = std::max( schedReport_.dualQueueMakespanUs * 0.001f, 1.0f );
		for ( int i = 0; i < 4; ++i )
			drsState_ = drs_.update( frameMs );
	}

	void runDenoiserAndPerceptualAtNoise( double sigma, PerceptualMetrics& outRaw,
										  PerceptualMetrics& outDenoised,
										  DenoiserMetrics& outQuality ) {
		namespace dn = ::engine::render::denoising;
		namespace rg = ::engine::render::graph;

		const size_t n = size_t( kEvalW ) * size_t( kEvalH );
		std::vector<dn::DenoiserGBufferSample> gbuf( n );
		std::vector<dn::DenoiserSignalSample> gt( n );
		std::vector<dn::DenoiserSignalSample> raw( n );
		std::vector<dn::DenoiserSignalSample> denoised( n );

		for ( uint32_t y = 0u; y < kEvalH; ++y ) {
			for ( uint32_t x = 0u; x < kEvalW; ++x ) {
				const size_t idx = size_t( y ) * kEvalW + x;
				const float u = ( float( x ) + 0.5f ) / float( kEvalW );
				const float v = ( float( y ) + 0.5f ) / float( kEvalH );
				const bool leftPanel = x < kEvalW / 2u;
				const float depth = leftPanel ? 2.6f : 4.4f;
				const simd_float3 norm = leftPanel ? simd_make_float3( 0.0f, -0.96f, 0.28f )
												   : simd_make_float3( 0.22f, -0.95f, 0.22f );

				gbuf[idx].worldPosLinearDepth =
					simd_make_float4( ( u - 0.5f ) * 3.0f, depth, ( 0.5f - v ) * 2.0f, depth );
				gbuf[idx].normalRoughness = simd_make_float4( norm.x, norm.y, norm.z, leftPanel ? 0.55f : 0.25f );
				gbuf[idx].motionVecXY = simd_make_float2( 0.0f, 0.0f );
				gbuf[idx].hitDistanceM = 1.8f;
				gbuf[idx].meshId = leftPanel ? 1u : 2u;

				const float grad = 0.22f + 0.42f * u + 0.18f * ( 1.0f - v );
				const float diffR = leftPanel ? ( 0.62f * grad ) : ( 0.24f * grad );
				const float diffG = leftPanel ? ( 0.46f * grad ) : ( 0.52f * grad );
				const float diffB = leftPanel ? ( 0.34f * grad ) : ( 0.68f * grad );
				const float spec = leftPanel ? 0.06f : ( 0.20f * grad );
				gt[idx].diffuseRgbHitDist = simd_make_float4( diffR, diffG, diffB, 1.5f );
				gt[idx].specularRgbHitDist = simd_make_float4( spec, spec, spec, 1.8f );
			}
		}

		DenoiserCfg dcfg{};
		dcfg.enabled = true;
		dcfg.defaultWidth = kEvalW;
		dcfg.defaultHeight = kEvalH;
		dcfg.maxAccumFramesDiffuse =
			static_cast<uint32_t>( std::clamp( std::round( 1.0 / std::max( temporalAlpha_, 0.03 ) ), 1.0, 64.0 ) );
		dcfg.maxAccumFramesSpecular = std::max( 1u, dcfg.maxAccumFramesDiffuse / 2u );
		dcfg.atrousPassCount = 3u;
		(void)denoiser_.initialize( dcfg, kEvalW, kEvalH );

		dn::DenoiserCameraFrame cam{};
		cam.prevViewProj = dn::makeDenoiserPerspectiveLookAt(
			simd_make_float3( 0.0f, 0.0f, 1.2f ), simd_make_float3( 0.0f, 4.0f, 1.2f ),
			simd_make_float3( 0.0f, 0.0f, 1.0f ), 0.9f, float( kEvalW ) / float( kEvalH ), 0.1f, 100.0f );
		cam.currInvViewProj = dn::denoiserSafeInverse4x4( cam.prevViewProj );
		cam.cameraPos = simd_make_float3( 0.0f, 0.0f, 1.2f );
		cam.prevCameraPos = cam.cameraPos;

		dn::DenoiserPassCounters counters{};
		const float sigF = float( sigma );
		for ( uint32_t frame = 0u; frame < 4u; ++frame ) {
			for ( size_t i = 0u; i < n; ++i ) {
				const uint32_t base = uint32_t( i ) * 37u + frame * 10007u + 13u;
				const float nr = hashSigned( base + 1u ) * sigF;
				const float ng = hashSigned( base + 2u ) * sigF;
				const float nb = hashSigned( base + 3u ) * sigF;
				const bool firefly = ( sigF > 0.05f ) && ( ( ( i + frame * 7u ) % 97u ) == 0u );
				const float spike = firefly ? 6.5f : 0.0f;
				raw[i].diffuseRgbHitDist = simd_make_float4(
					std::max( 0.0f, gt[i].diffuseRgbHitDist.x + nr + spike ),
					std::max( 0.0f, gt[i].diffuseRgbHitDist.y + ng + spike ),
					std::max( 0.0f, gt[i].diffuseRgbHitDist.z + nb + spike ), gt[i].diffuseRgbHitDist.w );
				raw[i].specularRgbHitDist = simd_make_float4(
					std::max( 0.0f, gt[i].specularRgbHitDist.x + 0.5f * nr ),
					std::max( 0.0f, gt[i].specularRgbHitDist.y + 0.5f * ng ),
					std::max( 0.0f, gt[i].specularRgbHitDist.z + 0.5f * nb ), gt[i].specularRgbHitDist.w );
			}
			(void)denoiser_.denoiseFrame( gbuf, raw, cam, denoised, &counters );
		}

		outQuality = dn::computeDenoiserQualityMetrics( kEvalW, kEvalH, gbuf, raw, denoised, gt, counters, false );

		// Convert linear diffuse+specular to sRGB [0,1] buffers for PerceptualDiffEvaluator
		auto toSrgb = []( float v ) noexcept {
			const float c = std::clamp( v, 0.0f, 1.0f );
			return c <= 0.0031308f ? ( 12.92f * c ) : ( 1.055f * std::pow( c, 1.0f / 2.4f ) - 0.055f );
		};
		std::vector<rg::PerceptualF4> refImg( n );
		std::vector<rg::PerceptualF4> rawImg( n );
		std::vector<rg::PerceptualF4> denImg( n );
		for ( size_t i = 0u; i < n; ++i ) {
			refImg[i] = simd_make_float4( toSrgb( gt[i].diffuseRgbHitDist.x + gt[i].specularRgbHitDist.x ),
										  toSrgb( gt[i].diffuseRgbHitDist.y + gt[i].specularRgbHitDist.y ),
										  toSrgb( gt[i].diffuseRgbHitDist.z + gt[i].specularRgbHitDist.z ), 1.0f );
			rawImg[i] = simd_make_float4( toSrgb( raw[i].diffuseRgbHitDist.x + raw[i].specularRgbHitDist.x ),
										  toSrgb( raw[i].diffuseRgbHitDist.y + raw[i].specularRgbHitDist.y ),
										  toSrgb( raw[i].diffuseRgbHitDist.z + raw[i].specularRgbHitDist.z ), 1.0f );
			denImg[i] =
				simd_make_float4( toSrgb( denoised[i].diffuseRgbHitDist.x + denoised[i].specularRgbHitDist.x ),
								  toSrgb( denoised[i].diffuseRgbHitDist.y + denoised[i].specularRgbHitDist.y ),
								  toSrgb( denoised[i].diffuseRgbHitDist.z + denoised[i].specularRgbHitDist.z ), 1.0f );
		}

		GraphCfg pcfg{};
		pcfg.enablePerceptualGate = true;
		pcfg.perceptualGate.ssimTileSize = 8u;
		perceptual_.setConfig( pcfg );
		outRaw = perceptual_.evaluateCpu( refImg, rawImg, kEvalW, kEvalH, rg::kPerceptualFlagInputSrgb );
		outDenoised = perceptual_.evaluateCpu( refImg, denImg, kEvalW, kEvalH, rg::kPerceptualFlagInputSrgb );
	}

	void evaluate4DgsPlayback() {
		namespace nn = ::engine::render::neural;
		D4gsCfg cfg{};
		cfg.enabled = true;
		cfg.renderWidth = 32u;
		cfg.renderHeight = 24u;
		cfg.max4DGaussians = 64u;
		cfg.temporalHexPlaneResolution = 8u;
		cfg.maxActiveSplatsPerTile = 64u;
		cfg.playbackDurationSec = 4.0f;
		cfg.playbackLoopMode = nn::kPlaybackPingPong;
		(void)d4gs_.initialize( cfg );

		std::array<nn::DynamicGaussian4DGpu, 32> splats{};
		for ( uint32_t i = 0u; i < splats.size(); ++i ) {
			const float ang = float( i ) * ( 6.2831853f / float( splats.size() ) );
			const float rad = 0.35f + 0.12f * std::sin( ang * 3.0f );
			auto& g = splats[i];
			g.canonicalPos[0] = rad * std::cos( ang );
			g.canonicalPos[1] = 2.4f + 0.25f * std::sin( ang * 2.0f );
			g.canonicalPos[2] = 0.2f * std::sin( ang );
			g.temporalCenterT = 2.0f;
			g.temporalVelocity[0] = 0.14f * std::cos( ang + 1.1f );
			g.temporalVelocity[1] = 0.05f * std::sin( ang );
			g.temporalVelocity[2] = 0.10f * std::cos( ang );
			g.temporalInvSigmaT = 0.35f;
			g.temporalAccel[0] = 0.0f;
			g.temporalAccel[1] = 0.0f;
			g.temporalAccel[2] = -0.04f;
			g.opacity = 0.78f;
			g.canonicalRotQuat[0] = 0.0f;
			g.canonicalRotQuat[1] = 0.0f;
			g.canonicalRotQuat[2] = 0.0f;
			g.canonicalRotQuat[3] = 1.0f;
			g.angularVelocity[0] = 0.2f;
			g.angularVelocity[1] = 0.3f;
			g.angularVelocity[2] = 0.6f;
			g.canonicalScaleHalf[0] = nn::d4gsFloatToHalfBits( 0.11f );
			g.canonicalScaleHalf[1] = nn::d4gsFloatToHalfBits( 0.09f );
			g.canonicalScaleHalf[2] = nn::d4gsFloatToHalfBits( 0.11f );
			g.baseColorSH0Half[0] = nn::d4gsFloatToHalfBits( 0.65f + 0.25f * std::cos( ang ) );
			g.baseColorSH0Half[1] = nn::d4gsFloatToHalfBits( 0.45f + 0.20f * std::sin( ang ) );
			g.baseColorSH0Half[2] = nn::d4gsFloatToHalfBits( 0.75f );
			g.normalHintOct = nn::d4gsPackOct28( simd_make_float3( std::cos( ang ), -0.5f, std::sin( ang ) ) );
			g.flags = nn::kGaussianFlagActive;
		}
		(void)d4gs_.uploadGaussians( splats );
		d4gs_.setPlaybackTime( float( playbackTimeSec_ ) );
		d4gsPlaybackPhase01_ = double( d4gs_.playbackTimeSec() ) / double( cfg.playbackDurationSec );

		const simd_float3 eye = simd_make_float3( 0.0f, 0.0f, 0.0f );
		const simd_float3 target = simd_make_float3( 0.0f, 2.4f, 0.0f );
		const simd_float4x4 vp = nn::buildLookAtReversedZViewProj(
			eye, target, simd_make_float3( 0.0f, 0.0f, 1.0f ), 0.95f,
			float( cfg.renderWidth ) / float( cfg.renderHeight ), 0.1f, 50.0f );
		const auto u = nn::makeDefault4DGSUniforms( cfg, vp, eye, d4gs_.playbackTimeSec(),
													static_cast<uint32_t>( splats.size() ) );
		(void)d4gs_.evaluate4DGaussiansCpu( u );
		(void)d4gs_.compositeTilesWithDepthCpu( u );

		double covSum = 0.0;
		const auto px = d4gs_.outputPixels();
		for ( const auto& p : px )
			covSum += double( p.w );
		d4gsMeanCoverage_ = px.empty() ? 0.0 : ( covSum / double( px.size() ) );
	}

	void evalMetrics() {
		evaluateVramAndBindless();

		// Evaluate active noise level
		runDenoiserAndPerceptualAtNoise( sampleNoise_, rawPerceptual_, denoisedPerceptual_, denoiserQuality_ );

		// Sweep noise levels for real SSIM / NVIDIA LDR-FLIP / CIEDE2000 curves
		ssimRawCurve_ = { "Raw noisy SSIM", {} };
		ssimDenoisedCurve_ = { "Denoised SSIM", {} };
		flipRawCurve_ = { "Raw noisy FLIP", {} };
		flipDenoisedCurve_ = { "Denoised FLIP", {} };
		deltaERawCurve_ = { "Raw noisy CIEDE2000", {} };
		deltaEDenoisedCurve_ = { "Denoised CIEDE2000", {} };

		for ( const double sig : { 0.02, 0.08, 0.16, 0.26, 0.38, 0.52 } ) {
			PerceptualMetrics r{}, d{};
			DenoiserMetrics q{};
			runDenoiserAndPerceptualAtNoise( sig, r, d, q );
			ssimRawCurve_.points.push_back( { sig, double( r.ssim ) } );
			ssimDenoisedCurve_.points.push_back( { sig, double( d.ssim ) } );
			flipRawCurve_.points.push_back( { sig, double( r.meanFlip ) } );
			flipDenoisedCurve_.points.push_back( { sig, double( d.meanFlip ) } );
			deltaERawCurve_.points.push_back( { sig, double( r.meanDeltaE2000 ) } );
			deltaEDenoisedCurve_.points.push_back( { sig, double( d.meanDeltaE2000 ) } );
		}

		// Re-run active noise point so engine state matches current knob
		runDenoiserAndPerceptualAtNoise( sampleNoise_, rawPerceptual_, denoisedPerceptual_, denoiserQuality_ );

		evaluate4DgsPlayback();
	}

	[[nodiscard]] Json scheduleFigure() const {
		Figure fig( "us" );
		for ( const auto& sp : compiler_.scheduledPasses() ) {
			const bool isAsync = sp.assignedQueue == ::engine::render::graph::kQueueAsyncCompute;
			const double y0 = isAsync ? 1.30 : 0.25;
			const double y1 = isAsync ? 2.05 : 1.00;
			fig.box( isAsync ? "second" : "first", { double( sp.scheduledStartUs ), y0 },
					 { double( sp.scheduledEndUs ), y1 }, isAsync ? "Async" : "Gfx" );
		}
		return std::move( fig ).json();
	}

	// Knobs
	std::string resolution_ = "2560x1440";
	int64_t materialCount_ = 256;
	double sampleNoise_ = 0.18;
	double temporalAlpha_ = 0.12;
	double playbackTimeSec_ = 1.4;
	bool checkerboardVis_ = true;
	bool enableTbdrFusion_ = true;

	// Engine subsystems
	BindlessMgr bindless_{};
	ScheduleCompiler compiler_{};
	TbdrPlanner tbdr_{};
	DrsGov drs_{};
	PerceptualEval perceptual_{};
	DenoiserEngine denoiser_{};
	D4gsEngine d4gs_{};
	bool initialized_ = false;

	// Telemetry
	uint32_t renderWidth_ = 2560u;
	uint32_t renderHeight_ = 1440u;
	double visBufferVramMB_ = 0.0;
	double denoiserVramMB_ = 0.0;
	double d4gsVramMB_ = 0.0;
	double orraTotalVramMB_ = 0.0;
	double ue59BaselineVramMB_ = 0.0;
	double vramSavingsRatio_ = 1.0;
	uint32_t bindlessActiveHandles_ = 0u;
	double bindlessTableKB_ = 0.0;

	ScheduleReport schedReport_{};
	TbdrReport tbdrReport_{};
	DrsState drsState_{};
	PerceptualMetrics rawPerceptual_{};
	PerceptualMetrics denoisedPerceptual_{};
	DenoiserMetrics denoiserQuality_{};
	double d4gsPlaybackPhase01_ = 0.0;
	double d4gsMeanCoverage_ = 0.0;

	Curve ssimRawCurve_{};
	Curve ssimDenoisedCurve_{};
	Curve flipRawCurve_{};
	Curve flipDenoisedCurve_{};
	Curve deltaERawCurve_{};
	Curve deltaEDenoisedCurve_{};
};

} // namespace orra::bench
