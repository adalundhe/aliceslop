#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Profiler.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Test-Only Zero-Allocation Guard (covers normal, array, and over-aligned new)
// ============================================================================
namespace {
thread_local bool gTrackHeapAllocs = false;
thread_local uint64_t gHeapAllocCount = 0;

void* allocRaw( std::size_t size, std::size_t alignment ) {
	if ( gTrackHeapAllocs )
		++gHeapAllocCount;
	const std::size_t req = size ? size : 1u;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) )
			return p;
		throw std::bad_alloc();
	}
	const std::size_t effAlign = alignment < sizeof( void* ) ? sizeof( void* ) : alignment;
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p )
		throw std::bad_alloc();
	return p;
}
} // namespace

void* operator new( std::size_t size ) {
	return allocRaw( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return allocRaw( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return allocRaw( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return allocRaw( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

namespace fx = engine::fx;
namespace events = engine::events;
using engine::core::Uuid;
using namespace engine::ecs;
using namespace engine::cooker;
using namespace engine::telemetry;
using namespace engine::gameplay;
using namespace engine::gameplay::literals;
using namespace engine::netsync;

#define ORRA_CHECK( expr )                                                                                     \
	do {                                                                                                       \
		if ( !( expr ) ) {                                                                                     \
			std::fprintf( stderr, "[FAIL] %s:%d: check failed: %s\n", __FILE__, __LINE__, #expr );             \
			std::abort();                                                                                      \
		}                                                                                                      \
	} while ( 0 )

struct ZeroAllocScope {
	uint64_t startAllocs = 0;
	bool prevTrack = false;

	ZeroAllocScope() noexcept : startAllocs( gHeapAllocCount ), prevTrack( gTrackHeapAllocs ) {
		gTrackHeapAllocs = true;
	}
	~ZeroAllocScope() noexcept { gTrackHeapAllocs = prevTrack; }

	uint64_t allocations() const noexcept { return gHeapAllocCount - startAllocs; }
};

Uuid makeTestUuid( uint8_t tag ) noexcept {
	Uuid u{};
	for ( size_t i = 0; i < 16u; ++i )
		u.bytes[i] = uint8_t( ( tag * 31u + i * 17u + 1u ) & 0xFFu );
	return u;
}

// ============================================================================
// 1. Offline Asset Cooker Runtime Reader & Negative Controls
// ============================================================================
void testCookerBundleReader() {
	const Uuid bundleId = makeTestUuid( 1 );
	const Uuid meshId = makeTestUuid( 2 );
	const Uuid texId = makeTestUuid( 3 );
	const Uuid matId = makeTestUuid( 4 );

	CookBundleBuilder builder( bundleId );

	std::array<CookVertex, 4> quadVerts{};
	quadVerts[0] = { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f };
	quadVerts[1] = { 100.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 1.f, 0.f };
	quadVerts[2] = { 100.f, 100.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f };
	quadVerts[3] = { 0.f, 100.f, 0.f, 0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 1.f };

	std::array<uint32_t, 4> localVIdx = { 0u, 1u, 2u, 3u };
	std::array<uint8_t, 6> localPrims = { 0u, 1u, 2u, 0u, 2u, 3u };
	CookMeshletDesc ml{};
	ml.vertexOffset = 0u;
	ml.vertexCount = 4u;
	ml.primitiveOffset = 0u;
	ml.triangleCount = 2u;
	ml.boundCenter[0] = 50.f;
	ml.boundCenter[1] = 50.f;
	ml.boundCenter[2] = 0.f;
	ml.boundRadius = 70.72f;
	ml.coneApex[0] = 50.f;
	ml.coneApex[1] = 50.f;
	ml.coneApex[2] = 0.f;
	ml.coneAxis[0] = 0.f;
	ml.coneAxis[1] = 0.f;
	ml.coneAxis[2] = 1.f;
	ml.coneCutoff = 0.05f;
	ml.materialIndex = 0u;
	std::array<CookMeshletDesc, 1> mls = { ml };

	builder.addMesh( "YardCobbleQuad", meshId, quadVerts, mls, localVIdx, localPrims, 0u );

	std::array<uint8_t, 16> mip0Pixels{};
	mip0Pixels.fill( 200u );
	std::array<uint8_t, 4> mip1Pixels = { 200u, 200u, 200u, 255u };
	std::array<std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>, 2> mips = {
		std::make_pair( std::make_pair( 2u, 2u ), std::span<const uint8_t>( mip0Pixels ) ),
		std::make_pair( std::make_pair( 1u, 1u ), std::span<const uint8_t>( mip1Pixels ) ),
	};
	builder.addTexture( "CobbleAlbedo", texId, 2u, 2u, CookTextureFormat::Rgba8Srgb, CookMipFilter::Kaiser,
						mips );
	builder.addMaterial( "CobblePBR", matId, texId, Uuid{}, std::array<float, 4>{ 0.9f, 0.9f, 0.92f, 1.f },
						 0.6f, 0.05f, 0u );
	builder.addDependency( meshId, matId, CookDependencyKind::Material );
	builder.addDependency( matId, texId, CookDependencyKind::Texture );

	const std::vector<uint8_t> blob = builder.build();
	ORRA_CHECK( blob.size() >= sizeof( CookBundleHeader ) );

	// Zero-copy open + full validation must perform 0 heap allocations!
	{
		ZeroAllocScope guard;
		auto opened = CookBundleView::open( blob );
		ORRA_CHECK( opened );
		const auto& view = opened.value();
		ORRA_CHECK( view.header().bundleUuid == bundleId );
		ORRA_CHECK( view.meshes().size() == 1u );
		ORRA_CHECK( view.meshletsOf( 0u ).size() == 1u );
		ORRA_CHECK( view.vertices().size() == 4u );
		ORRA_CHECK( view.textures().size() == 1u );
		ORRA_CHECK( view.mipsOf( 0u ).size() == 2u );
		ORRA_CHECK( view.mipPixels( view.mipsOf( 0u )[1] ).size() == 4u );
		ORRA_CHECK( view.materials().size() == 1u );
		ORRA_CHECK( view.dependencies().size() == 2u );
		ORRA_CHECK( view.stringAt( view.meshes()[0].nameOffset ) == "YardCobbleQuad" );

		auto found = view.findAsset( meshId );
		ORRA_CHECK( found && found.value().kind == uint32_t( CookAssetKind::Mesh ) );
		auto missing = view.findAsset( makeTestUuid( 99 ) );
		ORRA_CHECK( !missing && missing.error() == CookError::AssetNotFound );

		// Bridge straight into GpuVisibility QueryInstance ABI
		const auto qi = CookBundleView::makeVisibilityInstance(
			view.meshletsOf( 0u )[0], simd_make_int3( 1, 2, 0 ), simd_make_float3( 10.f, 20.f, 0.f ), 3u, 7u );
		ORRA_CHECK( std::fabs( qi.localBoundsCenterRadius.w - 70.72f ) < 1e-4f );
		ORRA_CHECK( std::fabs( qi.normalConeAxisCutoff.w - 0.05f ) < 1e-5f );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Negative Control 1: Single bit flip -> CorruptChecksum
	{
		std::vector<uint8_t> corrupt = blob;
		corrupt.back() ^= 0x40u;
		auto res = CookBundleView::open( corrupt );
		ORRA_CHECK( !res && res.error() == CookError::CorruptChecksum );
	}

	// Negative Control 2: Bad magic
	{
		std::vector<uint8_t> badMagic = blob;
		badMagic[0] ^= 0xFFu;
		auto res = CookBundleView::open( badMagic );
		ORRA_CHECK( !res && res.error() == CookError::BadMagic );
	}

	// Negative Control 3: Truncated buffer
	{
		auto res = CookBundleView::open( std::span<const uint8_t>( blob.data(), 32u ) );
		ORRA_CHECK( !res && res.error() == CookError::TruncatedHeader );
	}

	// Negative Control 4: Meshlet exceeding 64-vertex cap with valid CRC32 -> InvalidMeshlet
	{
		std::vector<uint8_t> badMeshlet = blob;
		CookBundleHeader h{};
		std::memcpy( &h, badMeshlet.data(), sizeof( h ) );
		uint32_t illegalVertCount = 65u;
		std::memcpy( badMeshlet.data() + h.meshletsOffset + offsetof( CookMeshletDesc, vertexCount ),
					 &illegalVertCount, sizeof( illegalVertCount ) );
		const uint32_t newCrc = CookBundleView::computeBundleCrc32( badMeshlet );
		std::memcpy( badMeshlet.data() + offsetof( CookBundleHeader, crc32 ), &newCrc, sizeof( newCrc ) );
		auto res = CookBundleView::open( badMeshlet );
		ORRA_CHECK( !res && res.error() == CookError::InvalidMeshlet );
	}

	// Negative Control 5: SceneConfig max_vertices_per_mesh / max_indices_per_mesh enforcement in both
	// CookBundleBuilder::tryAddMesh and zero-allocation CookBundleView::open.
	{
		engine::core::SceneConfig exactScene{};
		exactScene.maxVerticesPerMesh = 4u;
		exactScene.maxIndicesPerMesh = 6u;
		{
			ZeroAllocScope guard;
			auto okExact = CookBundleView::open( blob, AssetCookerConfig{}, exactScene );
			ORRA_CHECK( okExact && guard.allocations() == 0u );
		}

		engine::core::SceneConfig tightVerts{};
		tightVerts.maxVerticesPerMesh = 3u;
		auto rejVertsOpen = CookBundleView::open( blob, AssetCookerConfig{}, tightVerts );
		ORRA_CHECK( !rejVertsOpen && rejVertsOpen.error() == CookError::LimitExceeded );

		engine::core::SceneConfig tightIndices{};
		tightIndices.maxIndicesPerMesh = 5u;
		auto rejIndicesOpen = CookBundleView::open( blob, AssetCookerConfig{}, tightIndices );
		ORRA_CHECK( !rejIndicesOpen && rejIndicesOpen.error() == CookError::LimitExceeded );

		CookBundleBuilder cappedBuilder( bundleId, AssetCookerConfig{}, tightVerts );
		auto rejVertsBuild =
			cappedBuilder.tryAddMesh( "TooManyVerts", meshId, quadVerts, mls, localVIdx, localPrims, 0u );
		ORRA_CHECK( !rejVertsBuild && rejVertsBuild.error() == CookError::LimitExceeded );

		cappedBuilder.setSceneConfig( tightIndices );
		auto rejIndicesBuild =
			cappedBuilder.tryAddMesh( "TooManyIndices", meshId, quadVerts, mls, localVIdx, localPrims, 0u );
		ORRA_CHECK( !rejIndicesBuild && rejIndicesBuild.error() == CookError::LimitExceeded );

		cappedBuilder.setSceneConfig( exactScene );
		auto okBuild =
			cappedBuilder.tryAddMesh( "ExactFit", meshId, quadVerts, mls, localVIdx, localPrims, 0u );
		ORRA_CHECK( okBuild && okBuild.value() == 0u );
	}

	std::printf(
		"[PASS] Cooker/AssetCooker.hpp zero-copy binary reader, GpuVisibility bridge & negative controls\n" );
}

// ============================================================================
// 2. Lock-Free Ring Profiler, Roofline, Causal Trace & Perfetto JSON Export
// ============================================================================
void testProfilerAndPerfettoExport() {
	Profiler prof( 8u, 16384u );
	ScopedProfilerThread bind( prof, "M5Max-Main" );

	// 100,000 nested ORRA_PROFILE_SCOPE calls with strictly 0 heap allocations!
	constexpr uint32_t kOuterIters = 50000u;
	uint64_t elapsedTicks = 0;
	{
		ZeroAllocScope guard;
		const uint64_t t0 = readHardwareCounter();
		for ( uint32_t i = 0; i < kOuterIters; ++i ) {
			ORRA_PROFILE_SCOPE( "FrameTick" );
			{
				ORRA_PROFILE_SCOPE( "PhysicsStep" );
			}
		}
		elapsedTicks = readHardwareCounter() - t0;
		ORRA_CHECK( guard.allocations() == 0u );
	}

	ORRA_CHECK( prof.totalCpuSamplesRecorded() == kOuterIters * 2u );
	const double totalNs = ticksToNsDouble( elapsedTicks );
	const double nsPerScope = totalNs / double( kOuterIters * 2u );

	// GPU pass ingestion + Roofline + Causal fx::Effect trace (0 allocs on hot path!)
	{
		ZeroAllocScope guard;
		prof.recordGpuPass( "HiZVisibility", 100000ull, 420000ull, 0u );
		prof.recordGpuPass( "DeferredLighting", 430000ull, 1850000ull, 0u );

		// Memory-bound kernel (AI = 1 FLOP/Byte < M5 Max ridge ~5.86 FLOP/Byte)
		const auto memKernel = prof.recordRoofline( "FluidAdvect", 1e8, 1e8, 5e5, false );
		ORRA_CHECK( memKernel.memoryBound );
		ORRA_CHECK( memKernel.achievedBandwidthGBs > 190.0 && memKernel.utilizationPct > 30.0 );

		// Compute-bound kernel (AI = 64 FLOP/Byte > ridge)
		const auto compKernel = prof.recordRoofline( "SkinningAMX", 6.4e9, 1e8, 4e6, false );
		ORRA_CHECK( !compKernel.memoryBound );
		ORRA_CHECK( compKernel.achievedGflops > 1500.0 );

		// Causal fx::Effect tracing wrapper
		struct DummySvc {
			int multiplier = 3;
		};
		const DummySvc svc{ 3 };
		const Entity hero{ 7u, 1u };
		auto eff = prof.traceEffect(
			42ull, "CombatDomain", "CombatImpact", hero,
			fx::fromService<int, int, DummySvc>( []( const DummySvc& s ) { return s.multiplier * 10; } ), 1u,
			100u );
		const auto r = eff.run( svc );
		ORRA_CHECK( r && r.value() == 30 );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Verify p50 / p95 / p99 / max / budget% stats
	const auto stats = prof.computeScopeStats();
	ORRA_CHECK( stats.size() == 2u );
	for ( const auto& st : stats ) {
		ORRA_CHECK( st.callCount > 0u );
		ORRA_CHECK( st.minNs <= st.p50Ns + 1e-6 );
		ORRA_CHECK( st.p50Ns <= st.p95Ns + 1e-6 );
		ORRA_CHECK( st.p95Ns <= st.p99Ns + 1e-6 );
		ORRA_CHECK( st.p99Ns <= st.maxNs + 1e-6 );
		ORRA_CHECK( st.budgetPct60Hz >= 0.0 && st.budgetPct120Hz >= 0.0 );
	}

	// Recording replays one command sequence three times. Select
	// the visual pass without resetting or rebinding the session ring.
	{
		Profiler replay( 1, 64 );
		ScopedProfilerThread lane( replay, "capture" );
		{
			ORRA_PROFILE_SCOPE( "play" );
		}
		uint64_t begin{}, end{};
		{
			ORRA_PROFILE_SCOPE( "crosses" );
			const auto left = readHardwareCounter();
			do {
				begin = readHardwareCounter();
			} while ( begin == left );
			for ( int i = 0; i < 17; ++i ) {
				ORRA_PROFILE_SCOPE( "play" );
			}
			end = readHardwareCounter();
			while ( readHardwareCounter() == end ) {
			}
		}
		{
			ORRA_PROFILE_SCOPE( "play" );
		}
		const auto window = replay.computeScopeStats( begin, end );
		ORRA_CHECK( window.size() == 1u && window.front().name == "play" && window.front().callCount == 17u );
		uint64_t retained = 0;
		for ( const auto& s : replay.computeScopeStats() )
			retained += s.callCount;
		ORRA_CHECK( retained == 20u );
	}

	// Verify Profiler honors configured frameBudget60HzNs / frameBudget120HzNs in computeScopeStats()!
	{
		engine::core::ConfigRegistry profReg{};
		auto pCfgRes = ProfilerConfig::loadDefaultConfig( profReg );
		ORRA_CHECK( static_cast<bool>( pCfgRes ) );
		ProfilerConfig customCfg = *pCfgRes.value();
		customCfg.threadCapacity = 2u;
		customCfg.perThreadSamples = 128u;
		customCfg.frameBudget60HzNs = 20'000'000.0;
		customCfg.frameBudget120HzNs = 10'000'000.0;
		Profiler customProf( customCfg );
		ORRA_CHECK( customProf.frameBudget60HzNs() == 20'000'000.0 &&
					customProf.frameBudget120HzNs() == 10'000'000.0 );
		ScopedProfilerThread customLane( customProf, "BudgetCheck" );
		{
			ORRA_PROFILE_SCOPE( "BudgetedWork" );
			const auto start = readHardwareCounter();
			while ( readHardwareCounter() - start < 200ull ) {
			}
		}
		const auto bStats = customProf.computeScopeStats();
		ORRA_CHECK( bStats.size() == 1u && bStats[0].name == "BudgetedWork" && bStats[0].totalNs > 0.0 );
		const double exp60 = ( bStats[0].totalNs / 20'000'000.0 ) * 100.0;
		const double exp120 = ( bStats[0].totalNs / 10'000'000.0 ) * 100.0;
		const double default60 = ( bStats[0].totalNs / kFrameBudget60HzNs ) * 100.0;
		ORRA_CHECK( std::abs( bStats[0].budgetPct60Hz - exp60 ) < 1e-9 );
		ORRA_CHECK( std::abs( bStats[0].budgetPct120Hz - exp120 ) < 1e-9 );
		ORRA_CHECK( std::abs( bStats[0].budgetPct60Hz - default60 ) > 1e-9 );
	}
	const auto causal = prof.snapshotCausalTrace();
	ORRA_CHECK( causal.size() == 1u && causal[0].tick == 42ull && causal[0].targetEntity.index == 7u &&
				causal[0].succeeded == 1u );

	// Validate Chrome / Perfetto Trace JSON structure & file export
	std::string json;
	prof.formatChromeTraceJson( json );
	ORRA_CHECK( json.find( "\"traceEvents\":[" ) != std::string::npos );
	ORRA_CHECK( json.find( "\"Apple M5 Max\"" ) != std::string::npos );
	ORRA_CHECK( json.find( "\"FrameTick\"" ) != std::string::npos );
	ORRA_CHECK( json.find( "\"HiZVisibility\"" ) != std::string::npos );
	ORRA_CHECK( json.find( "\"CombatImpact\"" ) != std::string::npos );
	// Verify balanced JSON braces/brackets outside string literals
	int braceDepth = 0, bracketDepth = 0;
	bool inStr = false, escape = false;
	for ( char ch : json ) {
		if ( inStr ) {
			if ( escape )
				escape = false;
			else if ( ch == '\\' )
				escape = true;
			else if ( ch == '"' )
				inStr = false;
		} else {
			if ( ch == '"' )
				inStr = true;
			else if ( ch == '{' )
				++braceDepth;
			else if ( ch == '}' )
				--braceDepth;
			else if ( ch == '[' )
				++bracketDepth;
			else if ( ch == ']' )
				--bracketDepth;
		}
	}
	ORRA_CHECK( !inStr && braceDepth == 0 && bracketDepth == 0 );

	const std::string tracePath = "/tmp/orra_tier3_perfetto_test.json";
	auto written = prof.exportChromeTraceJson( tracePath );
	ORRA_CHECK( written && written.value() == json.size() );
	std::remove( tracePath.c_str() );

	std::printf( "[PASS] Telemetry/Profiler.hpp: 100k nested scopes = %.2f ns/scope (0 heap allocs), "
				 "Roofline + Causal fx::Effect + Perfetto JSON verified\n",
				 nsPerScope );
}

// ============================================================================
// 3. DebugDraw & Typed CVar Console
// ============================================================================
void testDebugDrawAndConsole() {
	// --- DebugDraw ---
	DebugDraw dd( DebugDrawConfig{ 4096u, 1024u, 128u } );
	{
		ZeroAllocScope guard;
		// Immediate physics AABB (12 lines)
		dd.addAabb( simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 100.f, 100.f, 100.f ), kColorGreen,
					DebugCategory::Physics, 0.f );
		// Retained combat sphere + capsule + frustum + stress tensor + NavMesh polygon + text
		dd.addSphere( simd_make_float3( 10.f, 20.f, 30.f ), 50.f, kColorYellow, DebugCategory::Combat, 12u,
					  0.5f );
		dd.addCapsule( simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 0.f, 0.f, 160.f ), 25.f, kColorCyan,
					   DebugCategory::Physics, 8u, 0.5f );
		const simd_float3 axes[3] = { { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 0.f, 1.f } };
		dd.addObb( simd_make_float3( 5.f, 5.f, 5.f ), simd_make_float3( 10.f, 20.f, 30.f ), axes, kColorWhite,
				   DebugCategory::AI, 0.f );
		dd.addFrustumFromInvViewProj( simd_diagonal_matrix( simd_make_float4( 1.f, 1.f, 1.f, 1.f ) ),
									  kColorMagenta, DebugCategory::Rendering, 0.f );
		const float mpa[3] = { 12.f, -8.f, 4.f };
		dd.addStressTensor( simd_make_float3( 0.f, 0.f, 50.f ), axes, mpa, 2.f, 0.5f );
		const std::array<simd_float3, 4> navQuad = {
			simd_make_float3( 0.f, 0.f, 0.f ),
			simd_make_float3( 200.f, 0.f, 0.f ),
			simd_make_float3( 200.f, 200.f, 0.f ),
			simd_make_float3( 0.f, 200.f, 0.f ),
		};
		dd.addNavMeshPolygon( navQuad, rgba8( 40, 200, 120, 90 ), kColorGreen, 0.5f );
		dd.addText( simd_make_float3( 0.f, 0.f, 180.f ), "Nell::ParryWindow", kColorYellow,
					DebugCategory::Combat, 0.5f );

		// Filter exclusively to Nav category -> 2 solid tris (6 verts) + 4 border lines (8 verts)
		dd.buildDrawLists( categoryBit( DebugCategory::Nav ) );
		ORRA_CHECK( dd.solidVertices().size() == 6u );
		ORRA_CHECK( dd.lineVertices().size() == 8u );
		ORRA_CHECK( dd.textAnchors().empty() );

		// Filter to Combat -> includes text anchor
		dd.buildDrawLists( categoryBit( DebugCategory::Combat ) );
		ORRA_CHECK( dd.textAnchors().size() == 1u );
		ORRA_CHECK( dd.textAnchors()[0].label() == "Nell::ParryWindow" );
		ORRA_CHECK( dd.lineVertices().size() == 12u * 3u * 2u );

		// Advance 0.3s -> immediate primitives cleared, 0.5s retained primitives stay alive
		dd.tick( 0.3f );
		dd.buildDrawLists( categoryBit( DebugCategory::AI ) );
		ORRA_CHECK( dd.lineVertices().empty() );
		dd.buildDrawLists( categoryBit( DebugCategory::Nav ) );
		ORRA_CHECK( dd.solidVertices().size() == 6u );

		// Advance another 0.3s -> retained primitives expire cleanly
		dd.tick( 0.3f );
		dd.buildDrawLists( categoryBit( DebugCategory::All ) );
		ORRA_CHECK( dd.lineVertices().empty() );
		ORRA_CHECK( dd.solidVertices().empty() );
		ORRA_CHECK( dd.textAnchors().empty() );
		ORRA_CHECK( dd.retainedLineCount() == 0u && dd.retainedTriangleCount() == 0u );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// --- Console & Typed CVars ---
	Console console;
	int callbackHits = 0;
	auto cShadow = console.registerBool( "r.shadows", true, "Enable shadow maps" );
	auto cLodBias = console.registerFloat( "r.lodBias", 1.0f, 0.25f, 4.0f, "Meshlet LOD bias",
										   [&]( float, float ) { ++callbackHits; } );
	auto cAgents = console.registerInt( "ai.maxAgents", 64, 1, 256, "Max concurrent HTN agents" );
	auto cProfile = console.registerString( "r.qualityPreset", "High", "Active visual preset" );
	ORRA_CHECK( cShadow && cLodBias && cAgents && cProfile );
	auto cCmd = console.registerCommand(
		"r.dumpStats", "Print renderer stats",
		[]( std::span<const std::string_view> args ) -> fx::Result<std::string, ConsoleError> {
			return fx::Result<std::string, ConsoleError>::success( args.empty() ? "summary"
																				: std::string( args[0] ) );
		} );
	ORRA_CHECK( cCmd );

	// Range clamping & change callback verification
	auto rClampHigh = console.execute( "r.lodBias 99.5" );
	ORRA_CHECK( rClampHigh && std::fabs( cLodBias.value().get() - 4.0f ) < 1e-5f );
	ORRA_CHECK( callbackHits == 1 && cLodBias.value().isModified() );

	auto rClampLow = console.execute( "set ai.maxAgents -50" );
	ORRA_CHECK( rClampLow && cAgents.value().get() == 1 );

	// Non-finite float & invalid syntax negative controls
	auto rNan = console.execute( "r.lodBias nan" );
	ORRA_CHECK( !rNan && rNan.error() == ConsoleError::NonFiniteFloat );
	auto rBadInt = console.execute( "ai.maxAgents notanumber" );
	ORRA_CHECK( !rBadInt && rBadInt.error() == ConsoleError::InvalidArgument );

	// Prefix autocomplete & command history
	const auto ac = console.autocomplete( "r." );
	ORRA_CHECK( ac.size() == 4u );
	ORRA_CHECK( ac[0] == "r.dumpStats" && ac[1] == "r.lodBias" && ac[2] == "r.qualityPreset" &&
				ac[3] == "r.shadows" );
	ORRA_CHECK( console.history().size() == 4u );
	ORRA_CHECK( console.historyPrev() == "ai.maxAgents notanumber" );
	ORRA_CHECK( console.historyPrev() == "r.lodBias nan" );
	ORRA_CHECK( console.historyNext() == "ai.maxAgents notanumber" );

	auto cmdRes = console.execute( "r.dumpStats meshlets" );
	ORRA_CHECK( cmdRes && cmdRes.value() == "meshlets" );

	// Zero-allocation guarantee on hot-path CVar::get() and CVar::set()!
	const CVar<float> lod = cLodBias.value();
	const CVar<int32_t> agents = cAgents.value();
	const CVar<bool> shadows = cShadow.value();
	const CVar<std::string> preset = cProfile.value();
	{
		ZeroAllocScope guard;
		float acc = 0.f;
		for ( int i = 0; i < 100000; ++i ) {
			acc += lod.get() + float( agents.get() ) + ( shadows.get() ? 1.f : 0.f ) +
				   float( preset.view().size() );
		}
		ORRA_CHECK( acc > 0.f );
		ORRA_CHECK( lod.set( 2.5f ) );
		ORRA_CHECK( std::fabs( lod.get() - 2.5f ) < 1e-5f );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	auto resetRes = console.execute( "reset r.lodBias" );
	ORRA_CHECK( resetRes && !lod.isModified() && std::fabs( lod.get() - 1.0f ) < 1e-5f );

	// Finite float32 overflow literals clamp consistently with integer overflow,
	// while explicit non-finite literals (nan/inf/-inf/infinity) remain rejected.
	auto rFloatOverflowPos = console.execute( "r.lodBias 1e39" );
	ORRA_CHECK( rFloatOverflowPos && std::fabs( lod.get() - 4.0f ) < 1e-5f );
	auto rFloatOverflowNeg = console.execute( "r.lodBias -1e39" );
	ORRA_CHECK( rFloatOverflowNeg && std::fabs( lod.get() - 0.25f ) < 1e-5f );
	auto rIntOverflowPos = console.execute( "ai.maxAgents 99999999999999999999" );
	ORRA_CHECK( rIntOverflowPos && agents.get() == 256 );
	auto rInf = console.execute( "r.lodBias inf" );
	ORRA_CHECK( !rInf && rInf.error() == ConsoleError::NonFiniteFloat );
	auto rNegInf = console.execute( "r.lodBias -infinity" );
	ORRA_CHECK( !rNegInf && rNegInf.error() == ConsoleError::NonFiniteFloat );
	ORRA_CHECK( !lod.set( std::numeric_limits<float>::infinity() ) );
	ORRA_CHECK( !lod.set( std::numeric_limits<float>::quiet_NaN() ) );

	std::printf( "[PASS] Telemetry/DebugDraw.hpp & Telemetry/Console.hpp (0-alloc hot reads, clamping, "
				 "autocomplete)\n" );
}

// ============================================================================
// 4. Reusable Gameplay Framework (Tags, Attributes, Triggers, Prefabs)
// ============================================================================
struct PatrolBrainComp {
	float alertRadiusCm = 800.f;
	uint32_t patrolRouteId = 1u;
};

void testGameplayFramework() {
	// Compile-time hierarchical tag prefix matching (zero runtime strings!)
	static_assert( "Combat.State.Parrying"_gtag.matches( "Combat.State"_gtag ) );
	static_assert( "Combat.State.Parrying"_gtag.matches( "Combat"_gtag ) );
	static_assert( "Combat.State.Parrying"_gtag.matches( "Combat.State.Parrying"_gtag ) );
	static_assert( !"Combat.State"_gtag.matches( "Combat.State.Parrying"_gtag ) );
	static_assert( !"Combat.State.Parrying"_gtag.matches( "Status.Wet"_gtag ) );

	GameplayTagRegistry tagReg;
	const auto tParry = tagReg.registerTag( "Combat.State.Parrying" ).value();
	const auto tAttack = tagReg.registerTag( "Combat.State.Attacking" ).value();
	const auto tCombatState = tagReg.find( "Combat.State"_gtag );
	const auto tCombatRoot = tagReg.find( "Combat"_gtag );
	const auto tWetHeavy = tagReg.registerTag( "Status.Wet.Heavy" ).value();
	const auto tWet = tagReg.find( "Status.Wet"_gtag );
	ORRA_CHECK( tParry && tAttack && tCombatState && tCombatRoot && tWetHeavy && tWet );

	GameplayTagContainer tags;
	{
		ZeroAllocScope guard;
		ORRA_CHECK( tags.add( tagReg, tParry ) );
		ORRA_CHECK( tags.hasExact( tParry ) );
		ORRA_CHECK( !tags.hasExact( tCombatState ) );
		ORRA_CHECK( tags.hasTag( tCombatState ) ); // O(1) ancestor match!
		ORRA_CHECK( tags.hasTag( tagReg, "Combat"_gtag ) );
		ORRA_CHECK( !tags.hasTag( tWet ) );

		ORRA_CHECK( tags.add( tagReg, tAttack ) );
		ORRA_CHECK( tags.remove( tagReg, tParry ) );
		ORRA_CHECK( !tags.hasExact( tParry ) );
		ORRA_CHECK( tags.hasTag( tCombatState ) ); // Still implied by Combat.State.Attacking!
		ORRA_CHECK( tags.remove( tagReg, tAttack ) );
		ORRA_CHECK( !tags.hasTag( tCombatState ) );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Composable AttributeSet: Flat + Percent + Tag-Gated Compound + Timed Override + fx::Effect Events
	constexpr AttributeId kPosture = 0u;
	constexpr AttributeId kConductance = 1u;
	AttributeSet attrs;
	ORRA_CHECK( attrs.defineAttribute( kPosture, 100.f, 0.f, 500.f ) );
	ORRA_CHECK( attrs.defineAttribute( kConductance, 10.f, 0.f, 100.f ) );

	events::EventBus bus;
	bus.registerEvent<AttributeChangedEvent>();
	bus.registerEvent<TriggerTransitionEvent>();
	auto attrCursor = bus.subscribe<AttributeChangedEvent>();
	auto trigCursor = bus.subscribe<TriggerTransitionEvent>();

	Registry world;
	const Entity nell = world.create();

	{
		ZeroAllocScope guard;
		// Base 100 + Flat 20 = 120; * (1 + 0.50) = 180
		AttributeModifier mFlat{};
		mFlat.attributeId = kPosture;
		mFlat.op = ModifierOp::AddFlat;
		mFlat.magnitude = 20.f;
		ORRA_CHECK( attrs.addModifier( mFlat ) );

		AttributeModifier mPct{};
		mPct.attributeId = kPosture;
		mPct.op = ModifierOp::MultiplyPercent;
		mPct.magnitude = 0.50f;
		ORRA_CHECK( attrs.addModifier( mPct ) );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 180.f ) < 1e-4f );

		// Tag-gated compound x2 requiring "Status.Wet" (matched by adding "Status.Wet.Heavy"!)
		AttributeModifier mWet{};
		mWet.attributeId = kPosture;
		mWet.op = ModifierOp::MultiplyCompound;
		mWet.magnitude = 2.0f;
		mWet.requiredTags.set( tWet.bit );
		ORRA_CHECK( attrs.addModifier( mWet ) );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 180.f ) < 1e-4f );

		tags.add( tagReg, tWetHeavy );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 360.f ) < 1e-4f );

		// Timed Override (50.0 for 0.5s, priority 10)
		AttributeModifier mOverride{};
		mOverride.attributeId = kPosture;
		mOverride.op = ModifierOp::Override;
		mOverride.priority = 10;
		mOverride.magnitude = 50.f;
		mOverride.remainingSec = 0.5f;
		ORRA_CHECK( attrs.addModifier( mOverride ) );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 50.f ) < 1e-4f );

		// Emit AttributeChangedEvent via pure fx::Effect
		const events::EventRuntime rt{ &bus, 1'000'000ull, 0u, 0u };
		auto emitted = attrs.commitChangesEffect( nell, &tags ).run( rt );
		ORRA_CHECK( emitted && emitted.value() == 1u );

		// Tick 0.3s -> override remains; tick another 0.3s -> expires back to 360.f
		ORRA_CHECK( attrs.tick( 0.3f ) == 0u );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 50.f ) < 1e-4f );
		ORRA_CHECK( attrs.tick( 0.3f ) == 1u );
		ORRA_CHECK( std::fabs( attrs.getCurrent( kPosture, &tags ) - 360.f ) < 1e-4f );
		auto emitted2 = attrs.commitChangesEffect( nell, &tags ).run( rt );
		ORRA_CHECK( emitted2 && emitted2.value() == 1u );

		ORRA_CHECK( guard.allocations() == 0u );
	}

	bus.flush();
	const auto attrSlice = bus.drain<AttributeChangedEvent>( attrCursor );
	ORRA_CHECK( attrSlice.size() == 2u );
	ORRA_CHECK( std::fabs( attrSlice[0].payload.newValue - 50.f ) < 1e-4f );
	ORRA_CHECK( std::fabs( attrSlice[1].payload.newValue - 360.f ) < 1e-4f );

	// SpatialTriggerWorld: AABB w/ hysteresis + Capsule + Tag-Filtered Sphere (0 allocs!)
	SpatialTriggerWorld triggers( 16u, 64u );
	TriggerVolumeDesc aabbVol{};
	aabbVol.shape = VolumeShape::AABB;
	aabbVol.p0 = simd_make_float3( 0.f, 0.f, 0.f );
	aabbVol.p1 = simd_make_float3( 100.f, 100.f, 100.f );
	aabbVol.exitHysteresisCm = 20.f;
	const uint32_t vAabb = triggers.addVolume( aabbVol );

	TriggerVolumeDesc capVol{};
	capVol.shape = VolumeShape::Capsule;
	capVol.p0 = simd_make_float3( 300.f, 0.f, 0.f );
	capVol.p1 = simd_make_float3( 300.f, 0.f, 200.f );
	capVol.radiusCm = 40.f;
	capVol.requiredTags.set( tWet.bit );
	const uint32_t vCap = triggers.addVolume( capVol );
	triggers.prepareBroadphase();

	{
		ZeroAllocScope guard;
		// Step 1: Enter AABB at (50, 50, 50)
		const std::array<TriggerActorSample, 1> s1 = {
			{ { nell, simd_make_float3( 50.f, 50.f, 50.f ), 5.f, &tags } } };
		triggers.update( s1 );
		ORRA_CHECK( triggers.transitions().size() == 1u );
		ORRA_CHECK( triggers.transitions()[0].volumeId == vAabb &&
					triggers.transitions()[0].phase == TriggerPhase::Enter );

		// Step 2: Move to x = 115 (outside 100, but inside 100 + 20 hysteresis + 5 radius!) -> must Stay!
		const std::array<TriggerActorSample, 1> s2 = {
			{ { nell, simd_make_float3( 115.f, 50.f, 50.f ), 5.f, &tags } } };
		triggers.update( s2 );
		ORRA_CHECK( triggers.transitions().size() == 1u &&
					triggers.transitions()[0].phase == TriggerPhase::Stay );

		// Step 3: Move to x = 310, z = 120 -> Exit AABB and Enter tag-gated Capsule!
		const std::array<TriggerActorSample, 1> s3 = {
			{ { nell, simd_make_float3( 310.f, 0.f, 120.f ), 5.f, &tags } } };
		triggers.update( s3 );
		ORRA_CHECK( triggers.transitions().size() == 2u );
		ORRA_CHECK( triggers.transitions()[0].volumeId == vAabb &&
					triggers.transitions()[0].phase == TriggerPhase::Exit );
		ORRA_CHECK( triggers.transitions()[1].volumeId == vCap &&
					triggers.transitions()[1].phase == TriggerPhase::Enter );

		const events::EventRuntime rt{ &bus, 2'000'000ull, 0u, 0u };
		auto trigEmitted = triggers.emitTransitionsEffect().run( rt );
		ORRA_CHECK( trigEmitted && trigEmitted.value() == 2u );
		ORRA_CHECK( guard.allocations() == 0u );
	}
	bus.flush();
	ORRA_CHECK( bus.drain<TriggerTransitionEvent>( trigCursor ).size() == 2u );

	// Decima-Style Archetype Prefab Spawner
	PrefabRegistry prefabs;
	const Uuid guardPrefabId = makeTestUuid( 42 );
	PrefabResource guardRes( guardPrefabId, "NightWatchGuard" );
	guardRes.transform().posCm = simd_make_float3( 10.f, 20.f, 0.f );
	guardRes.tags().add( tagReg, tAttack );
	ORRA_CHECK( guardRes.attributes().defineAttribute( kPosture, 120.f, 0.f, 300.f ) );
	guardRes.addComponent( PatrolBrainComp{ 950.f, 7u } );
	ORRA_CHECK( prefabs.registerPrefab( std::move( guardRes ) ) );

	SpawnOverrides ov{};
	ov.overrideTransform = true;
	ov.transform.posCm = simd_make_float3( 500.f, 600.f, 0.f );
	ov.extraExactTags.set( tWetHeavy.bit );
	ORRA_CHECK( ov.addAttributeOverride( kPosture, 200.f ) );

	const auto e1 = prefabs.spawn( world, guardPrefabId, &tagReg );
	const auto e2 = prefabs.spawn( world, guardPrefabId, &tagReg, ov );
	ORRA_CHECK( e1 && e2 && prefabs.liveInstanceCount( guardPrefabId ) == 2u );
	const auto* brain1 = world.get<PatrolBrainComp>( e1.value() );
	const auto* xform2 = world.get<TransformComp>( e2.value() );
	const auto* tags2 = world.get<GameplayTagContainer>( e2.value() );
	const auto* attrs2 = world.get<AttributeSet>( e2.value() );
	ORRA_CHECK( brain1 != nullptr && brain1->patrolRouteId == 7u );
	ORRA_CHECK( xform2 != nullptr && std::fabs( xform2->posCm.x - 500.f ) < 1e-4f );
	ORRA_CHECK( tags2 != nullptr && tags2->hasTag( tWet ) );
	ORRA_CHECK( attrs2 != nullptr && std::fabs( attrs2->evaluate( kPosture ) - 200.f ) < 1e-4f );
	ORRA_CHECK( prefabs.despawn( world, e1.value() ) && prefabs.liveInstanceCount( guardPrefabId ) == 1u );

	std::printf(
		"[PASS] Gameplay/GameplayFramework.hpp (O(1) hierarchical tags, GAS attributes, NEON triggers, "
		"Decima prefabs)\n" );
}

// ============================================================================
// 5. GGPO Rollback NetSync + Quantized Delta Codec + Bandwidth Interest Manager
// ============================================================================
struct SimInput {
	int8_t moveX = 0;
	int8_t moveY = 0;
	uint8_t buttons = 0;
	uint8_t pad = 0;
	bool operator==( const SimInput& ) const = default;
};

struct FighterWorldState {
	std::array<int32_t, 2> xMm{};
	std::array<int32_t, 2> yMm{};
	std::array<int32_t, 2> vxMm{};
	std::array<int32_t, 2> parryTicks{};
	uint32_t clashCount = 0;
	bool operator==( const FighterWorldState& ) const = default;
};

uint64_t digestFighterState( const FighterWorldState& st ) noexcept {
	uint64_t h = 14695981039346656037ull;
	auto mix = [&]( uint64_t v ) {
		h ^= v;
		h *= 1099511628211ull;
	};
	for ( int i = 0; i < 2; ++i ) {
		mix( uint32_t( st.xMm[i] ) );
		mix( uint32_t( st.yMm[i] ) );
		mix( uint32_t( st.vxMm[i] ) );
		mix( uint32_t( st.parryTicks[i] ) );
	}
	mix( st.clashCount );
	return h;
}

void stepFighterWorld( FighterWorldState& st, uint64_t /*tick*/, std::span<const SimInput> inputs ) noexcept {
	for ( size_t p = 0; p < 2u; ++p ) {
		const auto& in = inputs[p];
		st.vxMm[p] = ( st.vxMm[p] * 7 ) / 8 + int32_t( in.moveX ) * 40;
		st.xMm[p] += st.vxMm[p];
		st.yMm[p] += int32_t( in.moveY ) * 25;
		if ( ( in.buttons & 1u ) != 0u )
			st.parryTicks[p] = 6;
		else if ( st.parryTicks[p] > 0 )
			--st.parryTicks[p];
	}
	const int32_t dx = st.xMm[0] - st.xMm[1];
	const int32_t dy = st.yMm[0] - st.yMm[1];
	if ( dx * dx + dy * dy < 40000 &&
		 ( ( inputs[0].buttons & 2u ) != 0u || ( inputs[1].buttons & 2u ) != 0u ) ) {
		++st.clashCount;
		st.vxMm[0] -= 120;
		st.vxMm[1] += 120;
	}
}

SimInput scriptedPlayerInput( uint32_t peerId, uint64_t tick ) noexcept {
	SimInput in{};
	const uint64_t phase = ( tick + peerId * 13u ) % 24u;
	in.moveX = phase < 8u ? int8_t( 1 ) : ( phase < 16u ? int8_t( -1 ) : int8_t( 0 ) );
	in.moveY = ( ( tick / 7u + peerId ) & 1u ) ? int8_t( 1 ) : int8_t( -1 );
	in.buttons = uint8_t( ( ( tick % 11u == peerId * 3u ) ? 1u : 0u ) | ( ( tick % 5u == 0u ) ? 2u : 0u ) );
	return in;
}

void testDeterministicNetSync() {
	// 1. BitWriter / BitReader: VarUint, ZigZag VarInt, Quantized Float & Smallest-Three Quaternion
	{
		ZeroAllocScope guard;
		std::array<uint8_t, 256> rawBuf{};
		BitWriter w( rawBuf );
		ORRA_CHECK( w.writeVarUint( 0ull ) );
		ORRA_CHECK( w.writeVarUint( 300500ull ) );
		ORRA_CHECK( w.writeVarInt( -123456789ll ) );
		ORRA_CHECK( w.writeVarInt( 987654321ll ) );
		ORRA_CHECK( w.writeQuantizedFloat( 1234.5f, -10000.f, 10000.f, 18u ) );

		const simd_quatf qRef = simd_quaternion( 0.73f, simd_normalize( simd_make_float3( 1.f, -2.f, 0.5f ) ) );
		const size_t bitsBeforeQuat = w.bitsWritten();
		ORRA_CHECK( w.writeSmallestThreeQuat( qRef, 10u ) );
		ORRA_CHECK( w.bitsWritten() - bitsBeforeQuat == 32u );

		BitReader r( std::span<const uint8_t>( rawBuf.data(), w.bytesWritten() ) );
		uint64_t u0 = 99, u1 = 0;
		int64_t s0 = 0, s1 = 0;
		float f0 = 0.f;
		simd_quatf qDec{};
		ORRA_CHECK( r.readVarUint( u0 ) && u0 == 0ull );
		ORRA_CHECK( r.readVarUint( u1 ) && u1 == 300500ull );
		ORRA_CHECK( r.readVarInt( s0 ) && s0 == -123456789ll );
		ORRA_CHECK( r.readVarInt( s1 ) && s1 == 987654321ll );
		ORRA_CHECK( r.readQuantizedFloat( -10000.f, 10000.f, 18u, f0 ) );
		ORRA_CHECK( std::fabs( f0 - 1234.5f ) < 0.08f );
		ORRA_CHECK( r.readSmallestThreeQuat( qDec, 10u ) );
		const float qDot = std::fabs( simd_dot( qRef.vector, qDec.vector ) );
		ORRA_CHECK( qDot > 0.99999f );

		// Delta snapshot encoding: only position + health dirty -> skips vel/rot/anim/tags!
		EntityNetState base{};
		base.netId = 17u;
		base.posCm = simd_make_float3( 100.f, 200.f, 0.f );
		base.rot = qRef;
		base.healthQ = 1000u;
		base.tagBits = 0xCAFEBABEu;
		EntityNetState cur = base;
		cur.posCm = simd_make_float3( 150.f, 225.f, 10.f );
		cur.healthQ = 875u;

		const uint8_t dirty = DeltaSnapshotCodec::computeDirtyMask( cur, base );
		ORRA_CHECK( dirty == ( kDeltaFieldPos | kDeltaFieldHealth ) );
		BitWriter dw( rawBuf );
		ORRA_CHECK( DeltaSnapshotCodec::encodeEntityDelta( dw, cur, dirty ) );
		ORRA_CHECK( dw.bytesWritten() <= 12u ); // Ultra-compact bit-packed delta!
		BitReader dr( std::span<const uint8_t>( rawBuf.data(), dw.bytesWritten() ) );
		EntityNetState decoded{};
		auto decMask = DeltaSnapshotCodec::decodeEntityDelta( dr, base, decoded );
		ORRA_CHECK( decMask && decMask.value() == dirty );
		ORRA_CHECK( decoded.healthQ == 875u && decoded.tagBits == 0xCAFEBABEu );
		ORRA_CHECK( simd_length( decoded.posCm - cur.posCm ) < 1.5f );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// 2. GGPO Rollback Convergence: 5-frame input delay + 20% packet loss + 6..9 tick transport delay!
	constexpr uint32_t kInputDelay = 5u;
	constexpr uint32_t kMaxRollback = 16u;
	constexpr uint64_t kTotalTicks = 120u;

	FighterWorldState initState{};
	initState.xMm = { -500, 500 };

	RollbackSession<FighterWorldState, SimInput, 2u, 128u> peer0{};
	RollbackSession<FighterWorldState, SimInput, 2u, 128u> peer1{};
	ORRA_CHECK( peer0.initialize( { 2u, 0u, kInputDelay, kMaxRollback }, initState, digestFighterState ) );
	ORRA_CHECK( peer1.initialize( { 2u, 1u, kInputDelay, kMaxRollback }, initState, digestFighterState ) );

	struct InFlight {
		uint64_t deliverAtTick = 0;
		RedundantInputPacket<SimInput, 8u> pkt{};
		bool active = false;
	};
	std::array<InFlight, 64u> pipe0To1{};
	std::array<InFlight, 64u> pipe1To0{};
	uint32_t prng = 0x12345678u;
	auto nextRand = [&]() noexcept -> uint32_t {
		prng ^= prng << 13u;
		prng ^= prng >> 17u;
		prng ^= prng << 5u;
		return prng;
	};

	uint32_t consecDrops0 = 0u;
	uint32_t consecDrops1 = 0u;
	auto enqueue = [&]( std::array<InFlight, 64u>& pipe, uint32_t& consecDrops, uint64_t nowTick,
						const RedundantInputPacket<SimInput, 8u>& pkt ) noexcept {
		// 20% bursty packet loss (capped at 3 consecutive drops within the 8-input redundancy window)
		if ( nowTick < kTotalTicks - 2u && consecDrops < 3u && ( nextRand() % 5u ) == 0u ) {
			++consecDrops;
			return;
		}
		consecDrops = 0u;
		const uint64_t latency =
			6u + ( nextRand() % 4u ); // 6..9 frames (> 5-frame input delay -> real rollbacks!)
		for ( auto& slot : pipe ) {
			if ( !slot.active ) {
				slot = InFlight{ nowTick + latency, pkt, true };
				return;
			}
		}
	};

	// Run entire 120-tick rollback match under strict 0-allocation guard!
	{
		ZeroAllocScope guard;
		for ( uint64_t tick = 1u; tick <= kTotalTicks; ++tick ) {
			for ( auto& msg : pipe0To1 ) {
				if ( msg.active && msg.deliverAtTick <= tick ) {
					peer1.receiveRedundantPacket( msg.pkt );
					msg.active = false;
				}
			}
			for ( auto& msg : pipe1To0 ) {
				if ( msg.active && msg.deliverAtTick <= tick ) {
					peer0.receiveRedundantPacket( msg.pkt );
					msg.active = false;
				}
			}

			const SimInput in0 = scriptedPlayerInput( 0u, tick );
			const SimInput in1 = scriptedPlayerInput( 1u, tick );
			auto r0 = peer0.advanceTick( in0, stepFighterWorld, digestFighterState );
			auto r1 = peer1.advanceTick( in1, stepFighterWorld, digestFighterState );
			ORRA_CHECK( r0 && r1 );

			enqueue( pipe0To1, consecDrops0, tick,
					 peer0.buildLocalRedundantPacket<8u>( r0.value().localInputTargetTick ) );
			enqueue( pipe1To0, consecDrops1, tick,
					 peer1.buildLocalRedundantPacket<8u>( r1.value().localInputTargetTick ) );
		}

		// Deliver any packets still in transit and flush final rollbacks
		for ( auto& msg : pipe0To1 ) {
			if ( msg.active ) {
				peer1.receiveRedundantPacket( msg.pkt );
				msg.active = false;
			}
		}
		for ( auto& msg : pipe1To0 ) {
			if ( msg.active ) {
				peer0.receiveRedundantPacket( msg.pkt );
				msg.active = false;
			}
		}
		ORRA_CHECK( peer0.flushPendingRollback( stepFighterWorld, digestFighterState ) );
		ORRA_CHECK( peer1.flushPendingRollback( stepFighterWorld, digestFighterState ) );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Build zero-latency omniscient reference simulation to prove BOTH peers match ground truth!
	FighterWorldState golden = initState;
	for ( uint64_t t = 1u; t <= kTotalTicks; ++t ) {
		std::array<SimInput, 2u> ins{};
		if ( t > kInputDelay ) {
			ins[0] = scriptedPlayerInput( 0u, t - kInputDelay );
			ins[1] = scriptedPlayerInput( 1u, t - kInputDelay );
		}
		stepFighterWorld( golden, t, ins );
	}
	const uint64_t goldenDigest = digestFighterState( golden );

	ORRA_CHECK( peer0.telemetry().rollbackCount > 0u );
	ORRA_CHECK( peer1.telemetry().rollbackCount > 0u );
	ORRA_CHECK( peer0.telemetry().mispredictionsDetected > 0u );
	ORRA_CHECK( peer0.digest() == peer1.digest() );
	ORRA_CHECK( peer0.digest() == goldenDigest );
	ORRA_CHECK( peer0.state() == peer1.state() && peer0.state() == golden );

	// Negative control: exceeding maxRollbackFrames returns RollbackWindowExceeded
	{
		RollbackSession<FighterWorldState, SimInput, 2u, 64u> tight{};
		ORRA_CHECK( tight.initialize( { 2u, 0u, 0u, 4u }, initState, digestFighterState ) );
		for ( uint64_t t = 1u; t <= 8u; ++t )
			ORRA_CHECK( tight.advanceTick( SimInput{ 1, 0, 0, 0 }, stepFighterWorld, digestFighterState ) );
		// Late misprediction 6 frames ago (> maxRollbackFrames=4)
		ORRA_CHECK( tight.receiveRemoteInput( 1u, 2u, SimInput{ -1, 0, 1, 0 } ) );
		auto overflowRes = tight.advanceTick( SimInput{}, stepFighterWorld, digestFighterState );
		ORRA_CHECK( !overflowRes && overflowRes.error() == NetSyncError::RollbackWindowExceeded );
	}

	// 3. Bandwidth-Capped Spatial Interest Management (0 allocs, zero starvation!)
	InterestManager interest( 64u );
	for ( uint32_t i = 0; i < 32u; ++i ) {
		EntityNetState s{};
		s.netId = i + 1u;
		// First 20 relevant (close/mid), last 12 culled far beyond 10000 cm
		const float dist = i < 20u ? float( ( i + 1u ) * 300u ) : 25000.f;
		s.posCm = simd_make_float3( dist, float( i % 4u ) * 40.f, 0.f );
		s.velMps = simd_make_float3( 2.f, 0.f, 0.f );
		s.healthQ = uint16_t( 100u + i );
		interest.upsertEntity( s, 40.f, i < 5u ? 2.f : 1.f );
	}

	ObserverView obs{};
	obs.eyePosCm = simd_make_float3( 0.f, 0.f, 0.f );
	obs.maxRelevancyDistCm = 10000.f;
	obs.useFrustum = false;

	std::array<uint8_t, 256u> pktBuf{};
	std::array<bool, 33u> replicated{};
	constexpr size_t kStrictBudget = 96u;
	uint32_t totalDecoded = 0u;
	{
		ZeroAllocScope guard;
		for ( uint64_t tick = 1u; tick <= 12u; ++tick ) {
			auto rep = interest.buildBudgetedPacket( tick, obs, kStrictBudget, pktBuf );
			ORRA_CHECK( rep );
			ORRA_CHECK( rep.value().bytesWritten <= kStrictBudget );
			ORRA_CHECK( rep.value().entitiesCulled == 12u );
			if ( tick == 1u )
				ORRA_CHECK( rep.value().entitiesDeferred > 0u ); // Budget forced prioritization!

			auto dec = InterestManager::decodeBudgetedPacket(
				std::span<const uint8_t>( pktBuf.data(), rep.value().bytesWritten ),
				[]( uint32_t id ) {
					EntityNetState b{};
					b.netId = id;
					return b;
				},
				[&]( const EntityNetState& decoded, uint8_t ) {
					if ( decoded.netId < replicated.size() )
						replicated[decoded.netId] = true;
					++totalDecoded;
				} );
			ORRA_CHECK( dec && dec.value() == rep.value().entitiesIncluded );
		}
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Verify all 20 spatially relevant entities replicated (zero starvation) & all 12 culled stayed excluded!
	for ( uint32_t id = 1u; id <= 20u; ++id )
		ORRA_CHECK( replicated[id] );
	for ( uint32_t id = 21u; id <= 32u; ++id )
		ORRA_CHECK( !replicated[id] );
	ORRA_CHECK( totalDecoded == 20u );

	std::printf( "[PASS] Gameplay/DeterministicNetSync.hpp (GGPO rollbacks=%llu/%llu, bitwise-exact digest "
				 "0x%016llx, 96B interest cap, 0 allocs)\n",
				 static_cast<unsigned long long>( peer0.telemetry().rollbackCount ),
				 static_cast<unsigned long long>( peer1.telemetry().rollbackCount ),
				 static_cast<unsigned long long>( goldenDigest ) );
}

} // namespace

int main() {
	testCookerBundleReader();
	testProfilerAndPerfettoExport();
	testDebugDrawAndConsole();
	testGameplayFramework();
	testDeterministicNetSync();
	std::printf( "ALL TIER-3 TOOLING, CONTENT PIPELINE & GAMEPLAY FRAMEWORK TESTS PASSED!\n" );
	return 0;
}
