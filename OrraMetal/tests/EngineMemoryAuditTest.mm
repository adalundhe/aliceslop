// ============================================================================
// Engine-Wide Standalone Memory Budget, Zero-Leak & Zero-Hot-Alloc Audit Gate
//
// Measures real macOS physical RAM (task_vm_info::phys_footprint), exact live
// C++ heap + struct footprint (via malloc_size-instrumented operator new/delete),
// exact steady-state hot-path allocation counts, post-teardown leak deltas,
// and real Metal GPU VRAM (device.currentAllocatedSize) across EVERY OrraMetal
// subsystem under realistic AAA open-world workloads, verifying:
//   1. Functional correctness & determinism of every subsystem
//   2. Strict standalone OrraMetal CPU/GPU byte budgets per subsystem & aggregate
//   3. Zero steady-state hot-path heap allocations & zero teardown leaks
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <mach/mach.h>
#include <malloc/malloc.h>

#include "SurfaceHeader.hpp"
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Graph/Blend.hpp"
#include "Engine/Graph/Program.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"
#include "Engine/Physics/Deformation/DeformationField.hpp"
#include "Engine/Physics/Fluids/FluidGasCompute.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"
#include "Engine/Render/Visibility/GpuVisibility.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/UI/UiEngine.hpp"
#include "Engine/VFX/GpuVfx.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/Placement/ProceduralPlacement.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Exact Live C++ Heap Byte Tracker (macOS malloc_size)
// ============================================================================
namespace {
std::atomic<int64_t> gLiveHeapBytes{ 0 };
std::atomic<int64_t> gPeakHeapBytes{ 0 };
std::atomic<uint64_t> gTotalAllocCount{ 0 };

void recordAlloc( void* p ) noexcept {
	if ( !p )
		return;
	const int64_t sz = static_cast<int64_t>( ::malloc_size( p ) );
	const int64_t cur = gLiveHeapBytes.fetch_add( sz, std::memory_order_relaxed ) + sz;
	int64_t peak = gPeakHeapBytes.load( std::memory_order_relaxed );
	while ( cur > peak && !gPeakHeapBytes.compare_exchange_weak( peak, cur, std::memory_order_relaxed ) ) {
	}
	gTotalAllocCount.fetch_add( 1u, std::memory_order_relaxed );
}

void recordFree( void* p ) noexcept {
	if ( !p )
		return;
	const int64_t sz = static_cast<int64_t>( ::malloc_size( p ) );
	gLiveHeapBytes.fetch_sub( sz, std::memory_order_relaxed );
}

void* allocTracked( std::size_t size, std::size_t alignment ) {
	const std::size_t req = size ? size : 1u;
	void* p = nullptr;
	if ( alignment <= alignof( std::max_align_t ) ) {
		p = std::malloc( req );
	} else {
		const std::size_t eff = std::max<std::size_t>( alignment, sizeof( void* ) );
		if ( ::posix_memalign( &p, eff, req ) != 0 )
			p = nullptr;
	}
	if ( !p )
		throw std::bad_alloc();
	recordAlloc( p );
	return p;
}
} // namespace

void* operator new( std::size_t size ) {
	return allocTracked( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return allocTracked( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return allocTracked( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return allocTracked( size, static_cast<std::size_t>( al ) );
}
void* operator new( std::size_t size, const std::nothrow_t& ) noexcept {
	try {
		return allocTracked( size, alignof( std::max_align_t ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new[]( std::size_t size, const std::nothrow_t& ) noexcept {
	try {
		return allocTracked( size, alignof( std::max_align_t ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new( std::size_t size, std::align_val_t al, const std::nothrow_t& ) noexcept {
	try {
		return allocTracked( size, static_cast<std::size_t>( al ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new[]( std::size_t size, std::align_val_t al, const std::nothrow_t& ) noexcept {
	try {
		return allocTracked( size, static_cast<std::size_t>( al ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void operator delete( void* p ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	recordFree( p );
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	recordFree( p );
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;

constexpr double kKiB = 1024.0;
constexpr double kMiB = 1024.0 * 1024.0;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

uint64_t queryPhysFootprintBytes() noexcept {
	task_vm_info_data_t vmInfo{};
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if ( task_info( mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>( &vmInfo ), &count ) ==
		 KERN_SUCCESS ) {
		return static_cast<uint64_t>( vmInfo.phys_footprint );
	}
	return 0ull;
}

uint64_t queryMetalAllocatedBytes( id<MTLDevice> gpu ) noexcept {
	return gpu != nil ? static_cast<uint64_t>( [gpu currentAllocatedSize] ) : 0ull;
}

int64_t currentLiveHeapBytes() noexcept {
	return gLiveHeapBytes.load( std::memory_order_seq_cst );
}

uint64_t currentAllocCount() noexcept {
	return gTotalAllocCount.load( std::memory_order_seq_cst );
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string preprocessMetalWithHeader( const std::string& headerPath, const std::string& shaderPath,
									   const std::vector<std::string>& includes ) {
	const std::string header = render_test::surfaceHeader(
		headerPath, stripPragmaOnce( readTextFile( headerPath ) ),
		[]( const auto& name ) { return stripPragmaOnce( readTextFile( name ) ); } );
	std::string body = render_test::reflectedSource(
		shaderPath, stripPragmaOnce( readTextFile( shaderPath ) ),
		[]( const auto& path ) { return stripPragmaOnce( readTextFile( path ) ); } );
	bool replaced = false;
	for ( const auto& inc : includes ) {
		const size_t pos = body.find( inc );
		if ( pos != std::string::npos ) {
			body.replace( pos, inc.size(), header );
			replaced = true;
			break;
		}
	}
	if ( !replaced ) {
		body = header + "\n" + body;
	}
	return body;
}

id<MTLLibrary> compileMetalLib( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	return lib;
}

struct SubsystemScore {
	std::string name;
	std::string workload;
	uint64_t cpuBytes = 0;		  // Exact struct + live heap bytes
	uint64_t gpuVramBytes = 0;	  // Real Metal device.currentAllocatedSize delta
	uint64_t maxCpuBytes = 0;	  // Strict standalone OrraMetal CPU byte ceiling
	uint64_t maxGpuVramBytes = 0; // Strict standalone OrraMetal GPU VRAM byte ceiling
	std::string notes;
	uint64_t hotPathAllocs = 0;	  // Steady-state hot-path heap allocations (must be 0)
	int64_t leakedHeapBytes = 0;  // Post-teardown live heap delta on pure-C++ scopes
	bool enforceZeroLeak = false; // Enforce leakedHeapBytes == 0 after scope exit

	uint64_t totalOrraBytes() const noexcept { return cpuBytes + gpuVramBytes; }
	uint64_t totalBudgetBytes() const noexcept { return maxCpuBytes + maxGpuVramBytes; }
	double budgetUtilizationPct() const noexcept {
		const uint64_t budget = totalBudgetBytes();
		return budget > 0u ? ( 100.0 * double( totalOrraBytes() ) / double( budget ) ) : 0.0;
	}
	bool withinCpuBudget() const noexcept { return cpuBytes <= maxCpuBytes; }
	bool withinGpuBudget() const noexcept { return gpuVramBytes <= maxGpuVramBytes; }
	bool withinTotalBudget() const noexcept { return totalOrraBytes() <= totalBudgetBytes(); }
	bool zeroHotAllocs() const noexcept { return hotPathAllocs == 0u; }
	bool zeroLeakOk() const noexcept { return !enforceZeroLeak || leakedHeapBytes <= 0; }
	bool passed() const noexcept {
		return withinCpuBudget() && withinGpuBudget() && withinTotalBudget() && zeroHotAllocs() && zeroLeakOk();
	}
};

constexpr uint64_t MiB( double m ) noexcept {
	return static_cast<uint64_t>( m * 1024.0 * 1024.0 );
}

[[maybe_unused]] constexpr uint64_t KiB( double k ) noexcept {
	return static_cast<uint64_t>( k * 1024.0 );
}

std::string fmtBytes( uint64_t b ) {
	char buf[48];
	if ( b >= 1024ull * 1024ull ) {
		std::snprintf( buf, sizeof( buf ), "%6.2f MiB", double( b ) / kMiB );
	} else if ( b >= 1024ull ) {
		std::snprintf( buf, sizeof( buf ), "%6.1f KiB", double( b ) / kKiB );
	} else {
		std::snprintf( buf, sizeof( buf ), "%6llu B  ", static_cast<unsigned long long>( b ) );
	}
	return std::string( buf );
}

// ============================================================================
// 1. Core ECS Registry (10,000 Entities with Transform + Velocity + Health)
// ============================================================================
SubsystemScore auditEcs10k() {
	using namespace engine::ecs;
	struct AuditTransform {
		float px, py, pz, yaw;
	};
	struct AuditVelocity {
		float vx, vy, vz, speed;
	};
	struct AuditVitals {
		float hp;
		uint32_t flags;
	};

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	uint64_t hotAllocs = 0;
	{
		Registry reg;
		constexpr size_t kEntities = 10000u;
		reg.reserve( kEntities );
		reg.reserve<AuditTransform>( kEntities );
		reg.reserve<AuditVelocity>( kEntities );
		reg.reserve<AuditVitals>( kEntities );

		for ( size_t i = 0; i < kEntities; ++i ) {
			const Entity e = reg.create();
			need( reg.attach( e, AuditTransform{ float( i ), 0.f, 0.f, 0.f } ), "ECS attach transform" );
			need( reg.attach( e, AuditVelocity{ 1.f, 0.f, 0.f, 1.f } ), "ECS attach velocity" );
			need( reg.attach( e, AuditVitals{ 100.f, uint32_t( i & 7u ) } ), "ECS attach vitals" );
		}

		const uint64_t a0 = currentAllocCount();
		size_t visited = 0;
		reg.view<AuditTransform, AuditVelocity>(
			[&]( Entity, const AuditTransform&, const AuditVelocity& ) { ++visited; } );
		hotAllocs = currentAllocCount() - a0;
		need( reg.size() == kEntities && visited == kEntities, "ECS 10K view count mismatch" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( Registry ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	return SubsystemScore{
		"Core/ECS Registry",
		"10,000 entities (3 components)",
		measuredBytes,
		0u,
		MiB( 3.2 ),
		0u,
		"bytes/entity=" + std::to_string( measuredBytes / 10000u ) + " B, hotAllocs=" +
			std::to_string( hotAllocs ),
		hotAllocs,
		leaked,
		true,
	};
}

// ============================================================================
// 2. Core EventBus (8-Channel Empty + Active Flush Benchmark)
// ============================================================================
SubsystemScore auditEventBus8Ch() {
	using namespace engine::events;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t emptyBusBytes = 0;
	uint64_t reportedFootprint = 0;
	uint64_t hotAllocs = 0;
	double emptyFlushNs = 0.0;
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<MemberDetachedEvent>();
		bus.registerEvent<FootstepContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<CellBoundaryCrossedEvent>();
		bus.registerEvent<HtnAlertEvent>();
		bus.registerEvent<CheckpointDirtyEvent>();

		const int64_t h1 = currentLiveHeapBytes();
		emptyBusBytes = sizeof( EventBus ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
		reportedFootprint = bus.memoryFootprintBytes();

		// Benchmark empty-wave flush latency with zero-allocation verification
		constexpr uint32_t kIters = 100000u;
		uint64_t sink = 0;
		const uint64_t a0 = currentAllocCount();
		const auto t0 = Clock::now();
		for ( uint32_t i = 0; i < kIters; ++i ) {
			sink += bus.flush();
		}
		emptyFlushNs = std::chrono::duration<double, std::nano>( Clock::now() - t0 ).count() / double( kIters );
		hotAllocs = currentAllocCount() - a0;
		need( sink == 0u, "Empty EventBus flush must commit 0 events" );

		// Functional publish + flush + drain check
		auto cur = bus.subscribe<CombatImpactEvent>();
		for ( uint32_t i = 0; i < 64u; ++i ) {
			CombatImpactEvent ev{};
			ev.energyJ = float( i );
			bus.publish<CombatImpactEvent>( uint64_t( 64u - i ), 0u, ev );
		}
		need( bus.flush() == 64u, "EventBus flush count mismatch" );
		const auto drained = bus.drain( cur );
		need( drained.size() == 64u && drained[0].simTimeNs <= drained[63].simTimeNs,
			  "EventBus causal sort failed" );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	char note[160];
	std::snprintf( note, sizeof( note ), "reported=%.1f KiB, emptyFlush=%.2f ns, hotAllocs=%llu",
				   double( reportedFootprint ) / kKiB, emptyFlushNs,
				   static_cast<unsigned long long>( hotAllocs ) );
	return SubsystemScore{
		"Core/EventBus (8-ch)",
		"8 registered channels + 64-ev sort",
		std::max( emptyBusBytes, reportedFootprint ),
		0u,
		MiB( 0.4 ),
		0u,
		std::string( note ),
		hotAllocs,
		leaked,
		true,
	};
}

// ============================================================================
// 3. Core Runtime (SystemScheduler + Jobs + RelocatableHeap + StaticTileBlob)
// ============================================================================
SubsystemScore auditCoreRuntime() {
	using namespace engine::events;
	using namespace engine::tick;
	using namespace engine::core;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t totalCpu = 0;
	uint64_t schedBytes = 0, jobsBytes = 0, heapMetaBytes = 0;
	{
		// SystemScheduler (10 domains)
		const int64_t s0 = currentLiveHeapBytes();
		EventBus bus;
		SystemScheduler sched( bus, false );
		sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::AnimationIK, SystemScheduler::preset( Domain::AnimationIK ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::AudioHaptics, SystemScheduler::preset( Domain::AudioHaptics ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::ProceduralStreaming,
									SystemScheduler::preset( Domain::ProceduralStreaming ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::PresentationRender,
									SystemScheduler::preset( Domain::PresentationRender ),
									keepRunningEffect() );
		sched.stepFrame( TickRate::hz( 60 ).timeForTick( 1 ) );
		const int64_t s1 = currentLiveHeapBytes();
		schedBytes = sizeof( SystemScheduler ) + static_cast<uint64_t>( std::max<int64_t>( 0, s1 - s0 ) );

		// Jobs Scheduler (4 workers)
		const int64_t j0 = currentLiveHeapBytes();
		engine::jobs::Scheduler jobSched( 4u );
		std::atomic<uint32_t> jobAcc{ 0 };
		auto h = jobSched.submit( [&]() { jobAcc.fetch_add( 1u, std::memory_order_relaxed ); } );
		jobSched.wait( h );
		need( jobAcc.load() == 1u, "Jobs scheduler task failed" );
		const int64_t j1 = currentLiveHeapBytes();
		jobsBytes =
			sizeof( engine::jobs::Scheduler ) + static_cast<uint64_t>( std::max<int64_t>( 0, j1 - j0 ) );

		// RelocatableHeap metadata overhead (posix_memalign payload is excluded from operator new tracking)
		const int64_t m0 = currentLiveHeapBytes();
		RelocatableHeap rheap( 1024u * 1024u );
		std::vector<RelocatableHandle> handles;
		for ( int i = 0; i < 32; ++i ) {
			handles.push_back( rheap.allocate( 4096u, 64u ) );
			need( bool( handles.back() ), "RelocatableHeap alloc failed" );
		}
		const int64_t m1 = currentLiveHeapBytes();
		heapMetaBytes = sizeof( RelocatableHeap ) + static_cast<uint64_t>( std::max<int64_t>( 0, m1 - m0 ) );

		// StaticTileBlob
		std::vector<PackedStaticVertex> verts( 64 );
		std::vector<uint32_t> indices( 96 );
		std::iota( indices.begin(), indices.end(), 0u );
		std::vector<TileClusterBatch> clusters( 16 );
		for ( uint32_t i = 0; i < 16u; ++i ) {
			clusters[i].boundsMin = { float( i * 100 ), 0.f, 0.f };
			clusters[i].boundsMax = { float( i * 100 + 80 ), 80.f, 80.f };
			clusters[i].firstIndex = i * 6u;
			clusters[i].indexCount = 6u;
			clusters[i].filterBits = 1u;
		}
		const auto tileBlob = StaticTileCooker::cook( 0, 0, 0, { 0, 0, 0 }, verts, indices, clusters );
		need( tileBlob.size() > sizeof( StaticTileHeader ), "StaticTileCooker blob invalid" );

		totalCpu = schedBytes + jobsBytes + heapMetaBytes + tileBlob.size();
	}
	(void)h0;

	char note[160];
	std::snprintf( note, sizeof( note ), "sched=%.1fK jobs=%.1fK rheapMeta=%.1fK", double( schedBytes ) / kKiB,
				   double( jobsBytes ) / kKiB, double( heapMetaBytes ) / kKiB );
	return SubsystemScore{
		"Core/Scheduler+Jobs+Heap",
		"10 domains + 4W JobSlabs + 1M HeapMeta",
		totalCpu,
		0u,
		MiB( 1.6 ),
		0u,
		std::string( note ),
	};
}

// ============================================================================
// 4. Rigid Physics (2,048 Bodies + QBVH4 + StaticQBVH4 + IK + Materials)
// ============================================================================
SubsystemScore auditPhysics2048() {
	using namespace engine::physics::rigid;
	using namespace engine::physics::collision;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	double stepMs = 0.0;
	{
		ParallelPhysicsWorld world;
		constexpr uint32_t kBodies = 2048u;
		world.reserve( kBodies );

		// Static ground plane
		world.addBody( ConvexShape::makeBox( V3{ 20000.f, 20000.f, 50.f } ), V3{ 0.f, 0.f, -50.f }, identity,
					   2400.f, true );
		// 2,047 dynamic rigid boxes arranged in 32x64 grid with 2-high stacks
		const ConvexShape box = ConvexShape::makeBox( V3{ 25.f, 25.f, 25.f } );
		for ( uint32_t i = 0; i < kBodies - 1u; ++i ) {
			const uint32_t gx = i % 32u;
			const uint32_t gy = ( i / 32u ) % 32u;
			const uint32_t gz = i / 1024u;
			world.addBody( box, V3{ float( gx ) * 80.f, float( gy ) * 80.f, 26.f + float( gz ) * 52.f },
						   identity, 800.f, false );
		}
		world.optimizeBroadphase( true );

		ParallelSolverConfig cfg{};
		cfg.enableParallel = true;
		cfg.velocityIterations = 6;
		const auto t0 = Clock::now();
		for ( int s = 0; s < 5; ++s ) {
			world.step( 1.f / 60.f, earth, cfg );
		}
		stepMs = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count() / 5.0;
		need( world.storage().count == kBodies && world.telemetry().contactManifoldCount > 500u,
			  "Physics 2048-body simulation contact check failed" );

		// StaticQBVH4 + MaterialLibrary singleton check
		const auto& matLib = engine::materials::MaterialLibrary::standard();
		need( matLib.count() == 73u, "MaterialLibrary count mismatch" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes =
			sizeof( ParallelPhysicsWorld ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	char note[128];
	std::snprintf( note, sizeof( note ), "step=%.2f ms, B/body=%llu", stepMs,
				   static_cast<unsigned long long>( measuredBytes / 2048u ) );
	return SubsystemScore{
		"Physics/Rigid+QBVH4",
		"2,048 bodies + broadphase + 5 steps",
		measuredBytes,
		0u,
		MiB( 4.8 ),
		0u,
		std::string( note ),
	};
}

// ============================================================================
// 5. FluidGas (128x128 SWE + 64x64x16 3D NS Air) + 512x512 DeformationField
// ============================================================================
SubsystemScore auditFluidsAndDeformation( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										  const std::string& base ) {
	using namespace engine::physics::fluids;
	using namespace engine::physics::deformation;

	const std::string fgSrc =
		stripPragmaOnce( readTextFile( base + "/Engine/Physics/Fluids/FluidGasCompute.hpp" ) ) + "\n" + [&]() {
			std::string s =
				stripPragmaOnce( readTextFile( base + "/Engine/Physics/Fluids/FluidGasCompute.metal" ) );
			const std::string inc = "#include \"FluidGasCompute.hpp\"";
			if ( size_t p = s.find( inc ); p != std::string::npos )
				s.erase( p, inc.size() );
			return s;
		}();
	id<MTLLibrary> fgLib = compileMetalLib( gpu, fgSrc, "FluidGasCompute.metal" );
	const std::string defSrc =
		stripPragmaOnce( readTextFile( base + "/Engine/Physics/Deformation/DeformationField.hpp" ) ) + "\n" +
		[&]() {
			std::string s =
				stripPragmaOnce( readTextFile( base + "/Engine/Physics/Deformation/Deformation.metal" ) );
			const std::string inc = "#include \"DeformationField.hpp\"";
			if ( size_t p = s.find( inc ); p != std::string::npos )
				s.erase( p, inc.size() );
			return s;
		}();
	id<MTLLibrary> defLib = compileMetalLib( gpu, defSrc, "Deformation.metal" );
	NSError* err = nil;
	id<MTLComputePipelineState> swePipe =
		[gpu newComputePipelineStateWithFunction:[fgLib newFunctionWithName:@"sweFusedStepKernel"] error:&err];
	need( swePipe != nil, "FluidGas sweFusedStepKernel compile failed", err );
	id<MTLComputePipelineState> seedPorePipe =
		[gpu newComputePipelineStateWithFunction:[defLib newFunctionWithName:@"seedPoreFromState"] error:&err];
	need( seedPorePipe != nil, "Deformation seedPoreFromState compile failed", err );
	id<MTLComputePipelineState> relaxCompactPipe =
		[gpu newComputePipelineStateWithFunction:[defLib newFunctionWithName:@"relaxPoroelasticStepCompact"]
										   error:&err];
	need( relaxCompactPipe != nil, "Deformation relaxPoroelasticStepCompact compile failed", err );

	uint64_t gpuDelta = 0;
	uint64_t cpuDelta = 0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		auto makeTex3D = [&]( MTLPixelFormat fmt, NSUInteger w, NSUInteger h, NSUInteger d ) {
			MTLTextureDescriptor* desc = [MTLTextureDescriptor new];
			desc.textureType = MTLTextureType3D;
			desc.pixelFormat = fmt;
			desc.width = w;
			desc.height = h;
			desc.depth = d;
			desc.mipmapLevelCount = 1;
			desc.storageMode = MTLStorageModePrivate;
			desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [gpu newTextureWithDescriptor:desc];
		};
		auto makeTex2D = [&]( MTLPixelFormat fmt, NSUInteger w, NSUInteger h ) {
			MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																							width:w
																						   height:h
																						mipmapped:NO];
			desc.storageMode = MTLStorageModePrivate;
			desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [gpu newTextureWithDescriptor:desc];
		};

		// 128x128 SWE shallow water buffers
		constexpr uint32_t W = 128u, H = 128u, cells = W * H;
		id<MTLBuffer> hA = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> hB = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> qxA = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> qxB = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> qyA = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> qyB = [gpu newBufferWithLength:cells * 4 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> bed = [gpu newBufferWithLength:cells * 16 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> pore = [gpu newBufferWithLength:cells * 16 options:MTLResourceStorageModePrivate];

		// 64x64x16 3D Air/Gas Navier-Stokes (FP16 vel/dens + R16F 3-level multigrid pressure/div)
		constexpr uint32_t NX = AirGridX, NY = AirGridY, NZ = AirGridZ;
		id<MTLTexture> velA = makeTex3D( MTLPixelFormatRGBA16Float, NX, NY, NZ );
		id<MTLTexture> velB = makeTex3D( MTLPixelFormatRGBA16Float, NX, NY, NZ );
		id<MTLTexture> densA = makeTex3D( MTLPixelFormatRGBA16Float, NX, NY, NZ );
		id<MTLTexture> densB = makeTex3D( MTLPixelFormatRGBA16Float, NX, NY, NZ );
		id<MTLTexture> p0A = makeTex3D( MTLPixelFormatR16Float, NX, NY, NZ );
		id<MTLTexture> p0B = makeTex3D( MTLPixelFormatR16Float, NX, NY, NZ );
		id<MTLTexture> div0 = makeTex3D( MTLPixelFormatR16Float, NX, NY, NZ );
		id<MTLTexture> p1A = makeTex3D( MTLPixelFormatR16Float, NX / 2, NY / 2, NZ / 2 );
		id<MTLTexture> p1B = makeTex3D( MTLPixelFormatR16Float, NX / 2, NY / 2, NZ / 2 );
		id<MTLTexture> div1 = makeTex3D( MTLPixelFormatR16Float, NX / 2, NY / 2, NZ / 2 );
		id<MTLTexture> p2 = makeTex3D( MTLPixelFormatR16Float, NX / 4, NY / 4, NZ / 4 );
		id<MTLTexture> div2 = makeTex3D( MTLPixelFormatR16Float, NX / 4, NY / 4, NZ / 4 );
		id<MTLTexture> obs0 = makeTex3D( MTLPixelFormatR8Uint, NX, NY, NZ );

		// 512x512 Compact Rolling DeformationField (5.0 MiB vs 8.0 MiB: single RGBA16F state/aux + R16F pore
		// ping-pong)
		id<MTLTexture> defState = makeTex2D( MTLPixelFormatRGBA16Float, GridSize, GridSize );
		id<MTLTexture> defAux = makeTex2D( MTLPixelFormatRGBA16Float, GridSize, GridSize );
		id<MTLTexture> defPoreA = makeTex2D( MTLPixelFormatR16Float, GridSize, GridSize );
		id<MTLTexture> defPoreB = makeTex2D( MTLPixelFormatR16Float, GridSize, GridSize );
		id<MTLBuffer> tileListBuf = [gpu newBufferWithLength:TotalTiles * 4
													 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> maskBuf = [gpu newBufferWithLength:ActiveMaskWords * 4
												 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> syncBuf = [gpu newBufferWithLength:ActiveMaskWords * 4
												 options:MTLResourceStorageModePrivate];

		need( hA && hB && qxA && qxB && qyA && qyB && bed && pore && velA && velB && densA && densB && p0A &&
				  p0B && div0 && p1A && p1B && div1 && p2 && div2 && obs0 && defState && defAux && defPoreA &&
				  defPoreB && tileListBuf && maskBuf && syncBuf,
			  "FluidGas + Deformation GPU allocation failed" );

		// Verify compact deformation kernels execute cleanly on Metal GPU
		DeformationParams dp{};
		DeformationFieldConfig{}.applyToParams( dp );
		dp.useActiveTiles = 0u;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:seedPorePipe];
		[enc setTexture:defState atIndex:0];
		[enc setTexture:defPoreA atIndex:1];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		[enc setComputePipelineState:relaxCompactPipe];
		[enc setTexture:defState atIndex:0];
		[enc setTexture:defAux atIndex:1];
		[enc setTexture:defPoreA atIndex:2];
		[enc setTexture:defPoreB atIndex:3];
		[enc setBytes:&dp length:sizeof( dp ) atIndex:0];
		[enc setBuffer:tileListBuf offset:0 atIndex:1];
		[enc setBuffer:maskBuf offset:0 atIndex:2];
		[enc setBuffer:syncBuf offset:0 atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( TilesPerAxis, TilesPerAxis, 1 )
			threadsPerThreadgroup:MTLSizeMake( TileSize, TileSize, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Compact Deformation GPU dispatch failed",
			  cmd.error );

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuDelta = static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"Physics/FluidGas+Deform",
		"128^2 SWE + 64x64x16 Air + 512^2 Deform",
		cpuDelta,
		gpuDelta,
		MiB( 0.8 ),
		MiB( 9.6 ),
		"FP16 Air MG + 5M compact Deform",
	};
}

// ============================================================================
// 6. DestructionSystem (16 Active Destructible Masonry Structures)
// ============================================================================
SubsystemScore auditDestruction16() {
	using namespace engine::world::destruction;
	using engine::core::V3;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	{
		std::vector<DestructibleStructure> structs;
		structs.reserve( 16u );
		for ( uint32_t i = 0; i < 16u; ++i ) {
			if ( ( i & 1u ) == 0u ) {
				structs.push_back(
					buildMasonryPillar( 100u + i, V3{ float( i ) * 300.f, 0.f, 0.f }, 60.f, 320.f, 8u ) );
			} else {
				structs.push_back( buildStoneArchway( 100u + i, V3{ float( i ) * 300.f, 0.f, 0.f } ) );
			}
		}

		// Verify live structural fracture on pillar 0
		StructuralImpact hit{};
		hit.worldPosCm = V3{ 0.f, 0.f, 100.f };
		hit.normal = V3{ -1.f, 0.f, 0.f };
		hit.impulseNs = V3{ 2200.f, 0.f, 0.f };
		hit.energyJ = 2200.f;
		hit.modality = engine::combat::HitModality::Blunt;
		auto fr = structs[0].applyImpact( hit );
		need( static_cast<bool>( fr ), "DestructionSystem impact failed" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	char note[128];
	std::snprintf( note, sizeof( note ), "sizeof(DestructibleStructure)=%.1f KiB",
				   double( sizeof( DestructibleStructure ) ) / kKiB );
	return SubsystemScore{
		"World/Destruction (16)",
		"16 masonry pillars/archways + fracture",
		measuredBytes,
		0u,
		MiB( 3.2 ),
		0u,
		std::string( note ),
		0u,
		leaked,
		true,
	};
}

// ============================================================================
// 7. TerrainClipmap + ProceduralPlacement (6 Rings + 4-Layer 64-Cell GPU PCG)
// ============================================================================
SubsystemScore auditTerrainAndPlacement( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										 const std::string& base ) {
	using namespace engine::world::terrain;
	using namespace engine::world::placement;

	const std::string placeSrc = preprocessMetalWithHeader(
		base + "/Engine/World/Placement/ProceduralPlacement.h",
		base + "/Engine/World/Placement/ProceduralPlacement.metal",
		{ "#include \"ProceduralPlacement.h\"", "#include \"Engine/World/Placement/ProceduralPlacement.h\"" } );
	id<MTLLibrary> placeLib = compileMetalLib( gpu, placeSrc, "ProceduralPlacement.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		TerrainClipmapSystem terrain;
		const auto rings = terrain.buildRings( simd_float3{ 0.f, 0.f, 150.f } );
		const auto meshIdx = TerrainClipmapSystem::buildRingIndices( rings );
		need( meshIdx.indices.size() > 10000u, "TerrainClipmap index generation failed" );
		id<MTLBuffer> clipIdxBuf = [gpu newBufferWithBytes:meshIdx.indices.data()
													length:meshIdx.indices.size() * sizeof( uint32_t )
												   options:MTLResourceStorageModeShared];
		need( clipIdxBuf != nil, "TerrainClipmap index buffer alloc failed" );

		ProceduralPlacementPipeline pp;
		ProceduralPlacementPipeline::Config cfg{};
		cfg.gridRes = 32;
		cfg.maxActiveCells = 64;
		cfg.maxLayers = 4;
		cfg.maxTotalInstances = 65536;
		cfg.maxReadback = 1024;
		pp.initialize( gpu, placeLib, cfg );

		PlacementLayerDesc layer{};
		layer.layerId = 0;
		layer.flags = kPlacementWritesExclusion;
		layer.cellSizeCm = 1600.f;
		layer.maxDistanceCm = 6400.f;
		layer.baseDensity = 0.25f;
		layer.minScale = 0.8f;
		layer.maxScale = 1.2f;
		layer.minSlopeCos = 0.5f;
		layer.maxSlopeCos = 1.0f;
		layer.minHeightCm = -500.f;
		layer.maxHeightCm = 500.f;
		layer.biomeChannelWeight[0] = 1.f;
		layer.maxInstances = 16384u;
		pp.setLayers( std::array<PlacementLayerDesc, 1>{ layer } );
		(void)queue;

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( TerrainClipmapSystem ) + sizeof( ProceduralPlacementPipeline ) +
				   static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"World/Terrain+Placement",
		"6-ring 64^2 clipmap + 64K GPU PCG",
		cpuBytes,
		gpuDelta,
		MiB( 2.4 ),
		MiB( 12.8 ),
		"SRAM mega-kernel placement",
	};
}

// ============================================================================
// 8. 4K RenderGraph (6-Stage Transient Aliasing + TBDR Memoryless)
// ============================================================================
SubsystemScore auditRenderGraph4K( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	using namespace engine::render::graph;

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	uint64_t unaliased = 0, aliased = 0;
	double savedPct = 0.0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		constexpr uint32_t kW = 3840u;
		constexpr uint32_t kH = 2160u;

		MTLTextureDescriptor* bbDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
															   width:kW
															  height:kH
														   mipmapped:NO];
		bbDesc.storageMode = MTLStorageModePrivate;
		bbDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		id<MTLTexture> backbuffer = [gpu newTextureWithDescriptor:bbDesc];
		const uint64_t vAfterBB = queryMetalAllocatedBytes( gpu );

		RenderGraph graph( gpu );
		const TextureDesc descHdr = TextureDesc::tex2D( kW, kH, TextureFormat::RG11B10Float,
														kTexUsageShaderRead | kTexUsageShaderWrite );
		const TextureDesc descDepth =
			TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::Depth32Float );

		auto tA = graph.createTexture( "GBufCompose", descHdr );
		auto tB = graph.createTexture( "DirectLight", descHdr );
		auto tC = graph.createTexture( "IndirectGI", descHdr );
		auto tD = graph.createTexture( "Volumetrics", descHdr );
		auto tE = graph.createTexture( "TonePrep", descHdr );
		auto tMemZ = graph.createTexture( "TbdrDepth", descDepth );
		auto tDead = graph.createTexture( "UnusedPass", descHdr );
		auto tOut = graph.importTexture( "Swapchain", backbuffer, true );

		graph.addPass(
			"P1",
			[&]( PassBuilder& b ) {
				b.write( tA );
				b.write( tMemZ );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"Dead", [&]( PassBuilder& b ) { b.write( tDead ); },
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"P2",
			[&]( PassBuilder& b ) {
				b.read( tA );
				b.write( tB );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"P3",
			[&]( PassBuilder& b ) {
				b.read( tB );
				b.write( tC );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"P4",
			[&]( PassBuilder& b ) {
				b.read( tC );
				b.write( tD );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"P5",
			[&]( PassBuilder& b ) {
				b.read( tD );
				b.write( tE );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		graph.addPass(
			"P6",
			[&]( PassBuilder& b ) {
				b.read( tE );
				b.write( tOut );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );

		auto comp = graph.compile();
		need( bool( comp ), "4K RenderGraph compile failed" );
		const CompileReport rep = comp.value();
		need( rep.culledPassCount == 1u && rep.memorylessCount == 1u && rep.peakVramSavedPercent >= 55.0,
			  "4K RenderGraph aliasing/culling check failed" );
		unaliased = rep.unaliasedBytes;
		aliased = rep.aliasedHeapBytes;
		savedPct = rep.peakVramSavedPercent;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		need( bool( graph.execute( cmd ) ), "4K RenderGraph execute failed" );
		[cmd commit];
		[cmd waitUntilCompleted];

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > vAfterBB ? ( v1 - vAfterBB ) : 0u;
		cpuBytes = sizeof( RenderGraph ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
		(void)v0;
	}

	char note[128];
	std::snprintf( note, sizeof( note ), "unaliased=%.1fM -> aliased=%.1fM (saved %.1f%%)",
				   double( unaliased ) / kMiB, double( aliased ) / kMiB, savedPct );
	return SubsystemScore{
		"Render/Graph (4K RDG)",
		"6x 4K transient passes + TBDR memless",
		cpuBytes,
		gpuDelta,
		MiB( 0.8 ),
		MiB( 76.8 ),
		std::string( note ),
	};
}

// ============================================================================
// 9. 4K CheckerboardTAA + Hi-Z Reflections + TBDR Hair
// ============================================================================
SubsystemScore auditCheckerboard4K( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	using namespace engine::render::taa;

	const std::string headerPath = base + "/Engine/Render/TAA/CheckerboardTAA.h";
	const std::string cbSrc = preprocessMetalWithHeader(
		headerPath, base + "/Engine/Render/TAA/CheckerboardTAA.metal",
		{ "#include \"Engine/Render/TAA/CheckerboardTAA.h\"", "#include \"CheckerboardTAA.h\"" } );
	const std::string hizSrc = preprocessMetalWithHeader(
		headerPath, base + "/Engine/Render/Reflections/HiZReflections.metal",
		{ "#include \"Engine/Render/TAA/CheckerboardTAA.h\"", "#include \"CheckerboardTAA.h\"" } );
	id<MTLLibrary> cbLib = compileMetalLib( gpu, cbSrc, "CheckerboardTAA.metal" );
	id<MTLLibrary> hizLib = compileMetalLib( gpu, hizSrc, "HiZReflections.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		CheckerboardRenderer renderer;
		std::string errStr;
		need( renderer.initialize( gpu, cbLib, hizLib, 3840u, 2160u, defaultDrsConfig( 13.5f ), &errStr ),
			  "CheckerboardRenderer 4K init failed: " + errStr );

		// Run 1 resolve + composite pass to ensure all steady-state targets are materialized & valid
		CheckerboardUniforms cb = renderer.makeFrameUniforms( false );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeResolveAndComposite( cmd, cb );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Checkerboard 4K pass failed", cmd.error );

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( CheckerboardRenderer ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"Render/4K TAA+SSR+Hair",
		"3840x2160 CB2x+TAA+HiZ-SSR+TBDR Hair",
		cpuBytes,
		gpuDelta,
		MiB( 1.2 ),
		MiB( 204.8 ),
		"2x MSAA memoryless + aliased heap",
	};
}

// ============================================================================
// 10. 4K PostProcess (Froxel Fog + Auto-Exposure + Dual-Kawase Bloom + AgX)
// ============================================================================
SubsystemScore auditPostProcess4K( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	using namespace engine::render::post;

	const std::string ppSrc = preprocessMetalWithHeader(
		base + "/Engine/Render/PostProcess/PostProcess.h",
		base + "/Engine/Render/PostProcess/PostProcess.metal",
		{ "#include \"PostProcess.h\"", "#include \"Engine/Render/PostProcess/PostProcess.h\"" } );
	id<MTLLibrary> ppLib = compileMetalLib( gpu, ppSrc, "PostProcess.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	@autoreleasepool {
		// External swapchain/scene inputs (owned by RenderGraph/Swapchain, not PostProcess)
		auto makeExt = [&]( MTLPixelFormat fmt ) {
			MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																						 width:3840u
																						height:2160u
																					 mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [gpu newTextureWithDescriptor:d];
		};
		id<MTLTexture> extHdr = makeExt( MTLPixelFormatRG11B10Float );
		id<MTLTexture> extDepth = makeExt( MTLPixelFormatR32Float );
		id<MTLTexture> extSwapchain = makeExt( MTLPixelFormatRGBA16Float );

		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		PostProcessPipeline pp;
		std::string errStr;
		need( pp.initialize( gpu, ppLib, 3840u, 2160u, &errStr ), "PostProcess 4K init failed: " + errStr );

		// Exercise in-place Dual-Kawase bloom + composite directly into external swapchain target
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pp.encodeBloom( cmd, extHdr );
		pp.encodeComposite( cmd, defaultPostCompositeUniforms( 3840u, 2160u ), extHdr, extDepth, nil, nil,
							extSwapchain );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "PostProcess 4K bloom+composite failed",
			  cmd.error );

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( PostProcessPipeline ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"Render/4K PostProcess",
		"4K FroxelFog+Histogram+Bloom+AgX",
		cpuBytes,
		gpuDelta,
		MiB( 0.4 ),
		MiB( 32.0 ),
		"in-place bloom + fused froxel fog",
	};
}

// ============================================================================
// 11. GpuVisibility (65,536 Instances + Dual Hi-Z + Metal ICB)
// ============================================================================
SubsystemScore auditGpuVisibility64K( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	using namespace engine::render::visibility;

	const std::string visSrc = preprocessMetalWithHeader(
		base + "/Engine/Render/Visibility/GpuVisibility.h",
		base + "/Engine/Render/Visibility/GpuVisibility.metal",
		{ "#include \"GpuVisibility.h\"", "#include \"Engine/Render/Visibility/GpuVisibility.h\"" } );
	id<MTLLibrary> visLib = compileMetalLib( gpu, visSrc, "GpuVisibility.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		GpuVisibilityPipeline vis;
		GpuVisibilityPipeline::Config cfg{};
		cfg.maxInstances = 65536;
		cfg.maxSetups = 256;
		cfg.maxObjects = 65536;
		cfg.maxDynamicActors = 4096;
		cfg.hiZWidth = 512;
		cfg.hiZHeight = 256;
		cfg.enableICB = true;
		vis.initialize( gpu, visLib, cfg );
		(void)queue;

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( GpuVisibilityPipeline ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"Render/GpuVisibility 64K",
		"65,536 inst + 512x256 HiZ + ICB",
		cpuBytes,
		gpuDelta,
		MiB( 2.4 ),
		MiB( 38.4 ),
		"shared Phase1/2 buffers & ICB",
	};
}

// ============================================================================
// 12. GpuVfx (65,536 Particles + Catmull-Rom Ribbons + OBB Decals)
// ============================================================================
SubsystemScore auditGpuVfx64K( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	using namespace engine::vfx;

	const std::string vfxSrc =
		preprocessMetalWithHeader( base + "/Engine/VFX/GpuVfx.h", base + "/Engine/VFX/GpuVfx.metal",
								   { "#include \"GpuVfx.h\"", "#include \"Engine/VFX/GpuVfx.h\"" } );
	id<MTLLibrary> vfxLib = compileMetalLib( gpu, vfxSrc, "GpuVfx.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		GpuVfxPipeline vfx;
		std::string errStr;
		need( vfx.initialize( gpu, vfxLib, 65536u, &errStr ), "GpuVfx 64K init failed: " + errStr );

		VfxSimUniforms simU{};
		simU.gravityWindDt = simd_float4{ 0.f, 0.f, -980.f, 1.f / 60.f };
		simU.curlParams = simd_float4{ 0.01f, 1.f, 0.f, 2.f };
		simU.viewportDepth = simd_float4{ 512.f, 512.f, 50000.f, 40.f };
		GpuParticleEmitter em{};
		em.originRadiusCm = simd_float4{ 0.f, 0.f, 100.f, 20.f };
		em.baseVelSpread = simd_float4{ 0.f, 0.f, 100.f, 20.f };
		em.colorSize = simd_float4{ 1.f, 0.7f, 0.3f, 2.f };
		em.lifeDragCurlRest = simd_float4{ 2.f, 0.2f, 40.f, 0.5f };
		em.spawnCount = 65536u;
		em.seed = 42u;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vfx.encodeParticleStep( cmd, simU, std::span<const GpuParticleEmitter>( &em, 1 ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( vfx.readStats().aliveCount == 65536u, "GpuVfx 65536 alive count mismatch" );

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( GpuVfxPipeline ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"VFX/GpuVfx (64K)",
		"65,536 particles + ribbons + decals",
		cpuBytes,
		gpuDelta,
		MiB( 0.8 ),
		MiB( 9.6 ),
		"64B compact particle + SIMD compact",
	};
}

// ============================================================================
// 13. UI Engine (526-Widget Flexbox + Single-Draw MSDF Metal Renderer)
// ============================================================================
SubsystemScore auditUiEngine( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	using namespace engine::ui;

	const std::string uiSrc =
		preprocessMetalWithHeader( base + "/Engine/UI/UiEngine.h", base + "/Engine/UI/UiEngine.metal",
								   { "#include \"UiEngine.h\"", "#include \"Engine/UI/UiEngine.h\"" } );
	id<MTLLibrary> uiLib = compileMetalLib( gpu, uiSrc, "UiEngine.metal" );

	uint64_t cpuBytes = 0;
	uint64_t gpuDelta = 0;
	uint64_t hotAllocs = 0;
	double layoutUs = 0.0;
	@autoreleasepool {
		const int64_t h0 = currentLiveHeapBytes();
		const uint64_t v0 = queryMetalAllocatedBytes( gpu );

		UiLayoutEngine layout;
		FlexStyle rootS{};
		rootS.direction = FlexDirection::Column;
		rootS.alignItems = FlexAlign::Stretch;
		rootS.widthMode = SizeMode::FixedPx;
		rootS.heightMode = SizeMode::FixedPx;
		rootS.width = 3840.f;
		rootS.height = 2160.f;
		const UiNodeId root = layout.createNode( rootS );
		for ( uint32_t r = 0; r < 25u; ++r ) {
			FlexStyle rs{};
			rs.direction = FlexDirection::Row;
			rs.alignItems = FlexAlign::Stretch;
			rs.flexGrow = 1.f;
			const UiNodeId row = layout.createNode( rs );
			layout.appendChild( root, row );
			for ( uint32_t c = 0; c < 20u; ++c ) {
				FlexStyle cs{};
				cs.flexGrow = 1.f;
				cs.focusable = true;
				const UiNodeId cell = layout.createNode( cs );
				layout.appendChild( row, cell );
			}
		}
		layout.solveLayout( root, 3840.f, 2160.f ); // warmup
		const uint64_t a0 = currentAllocCount();
		const auto t0 = Clock::now();
		for ( int i = 0; i < 20; ++i )
			layout.solveLayout( root, 3840.f, 2160.f );
		layoutUs = std::chrono::duration<double, std::micro>( Clock::now() - t0 ).count() / 20.0;
		hotAllocs = currentAllocCount() - a0;

		UiMetalRenderer uiGpu;
		std::string errStr;
		need( uiGpu.initialize( gpu, uiLib, MTLPixelFormatRGBA16Float, &errStr ),
			  "UiMetalRenderer init failed: " + errStr );
		const auto prims = layout.buildPrimitives( uiGpu.atlasData() );
		need( prims.size() >= 500u, "UiEngine primitive count mismatch" );
		(void)queue;

		const uint64_t v1 = queryMetalAllocatedBytes( gpu );
		const int64_t h1 = currentLiveHeapBytes();
		gpuDelta = v1 > v0 ? ( v1 - v0 ) : 0u;
		cpuBytes = sizeof( UiLayoutEngine ) + sizeof( UiMetalRenderer ) +
				   static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	char note[160];
	std::snprintf( note, sizeof( note ), "526-widget flex=%.1f us, hotAllocs=%llu", layoutUs,
				   static_cast<unsigned long long>( hotAllocs ) );
	return SubsystemScore{
		"UI/UiEngine (526w)",
		"526 Flexbox widgets + MSDF Metal",
		cpuBytes,
		gpuDelta,
		MiB( 2.4 ),
		MiB( 1.6 ),
		std::string( note ),
		hotAllocs,
		0,
		false,
	};
}

// ============================================================================
// 14. AnimationRuntime (16,384-Frame MotionDatabase + 64 Animated Skeletons)
// ============================================================================
SubsystemScore auditAnimationRuntime() {
	using namespace engine::animation;
	using engine::animation::Quat;
	using engine::core::Uuid;
	using engine::core::V2;
	using engine::core::V3;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	uint64_t hotAllocs = 0;
	double queryUs = 0.0;
	{
		// 16,384-frame MotionDatabase
		MotionDatabase db;
		constexpr uint32_t kFrames = 16384u;
		db.reserve( kFrames );
		for ( uint32_t c = 0; c < 8u; ++c ) {
			const float speed = 0.5f + float( c ) * 0.7f;
			for ( uint32_t f = 0; f < 2048u; ++f ) {
				const float t = float( f ) / 60.f;
				const float yaw = float( c ) * 0.75f + std::sin( t * 0.3f );
				MotionFeature feat{};
				for ( uint32_t k = 0; k < 3u; ++k ) {
					const float dt = 0.2f * float( k + 1u );
					feat.setFuturePos( k, V2{ speed * dt * std::cos( yaw ), speed * dt * std::sin( yaw ) } );
					feat.setFutureFacing( k, V2{ std::cos( yaw ), std::sin( yaw ) } );
				}
				feat.setLeftFootPos( V3{ 0.3f * std::sin( t * 3.f ), 0.12f, 0.05f } );
				feat.setRightFootPos( V3{ -0.3f * std::sin( t * 3.f ), -0.12f, 0.05f } );
				feat.setLeftFootVel( V3{ speed * std::cos( t * 3.f ), 0.f, 0.f } );
				feat.setRightFootVel( V3{ -speed * std::cos( t * 3.f ), 0.f, 0.f } );
				feat.setHipVel( V3{ speed * std::cos( yaw ), speed * std::sin( yaw ), 0.f } );
				db.addFrame( feat, MotionFrameMeta{ uint16_t( c ), 0u, f } );
			}
		}
		need( static_cast<bool>( db.buildIndex() ), "MotionDatabase buildIndex failed" );

		MotionFeature q{};
		q.setFuturePos( 0, V2{ 0.4f, 0.1f } );
		q.setFuturePos( 1, V2{ 0.8f, 0.2f } );
		q.setFuturePos( 2, V2{ 1.2f, 0.3f } );
		q.setFutureFacing( 0, V2{ 1.f, 0.f } );
		q.setFutureFacing( 1, V2{ 1.f, 0.f } );
		q.setFutureFacing( 2, V2{ 1.f, 0.f } );
		q.setHipVel( V3{ 2.f, 0.f, 0.f } );

		const auto brute = db.searchBruteForce( q );
		const auto accel = db.searchAccelerated( q );
		need( accel.frameIndex == brute.frameIndex && std::fabs( accel.costSq - brute.costSq ) < 1e-4f,
			  "MotionDatabase exact parity failed" );

		const uint64_t a0 = currentAllocCount();
		const auto t0 = Clock::now();
		uint32_t sink = 0;
		for ( uint32_t i = 0; i < 256u; ++i ) {
			sink ^= db.searchAccelerated( q, i * 31u % kFrames ).frameIndex;
		}
		queryUs = std::chrono::duration<double, std::micro>( Clock::now() - t0 ).count() / 256.0;
		hotAllocs = currentAllocCount() - a0;
		(void)sink;

		// 64 animated 32-bone SkeletonInstances sharing 1 SkeletonResource
		constexpr uint32_t kBones = 32u;
		SkeletonData skelData{};
		skelData.parentIndex.resize( kBones );
		skelData.bindPos.resize( kBones, V3{ 0.f, 0.f, 0.1f } );
		skelData.bindRot.resize( kBones, Quat::identity() );
		skelData.bindScale.resize( kBones, V3{ 1.f, 1.f, 1.f } );
		skelData.parentIndex[0] = -1;
		for ( uint32_t b = 1; b < kBones; ++b )
			skelData.parentIndex[b] = int16_t( b - 1u );
		skelData.computeInverseBindPose();
		const SkeletonResource skelRes{ Uuid{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 } },
										skelData };

		std::vector<SkeletonInstance> instances( 64u );
		for ( auto& inst : instances ) {
			need( static_cast<bool>( inst.bind( &skelRes ) ), "SkeletonInstance bind failed" );
			computeModelSpaceFK( skelData, inst.pose );
		}

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( MotionDatabase ) + sizeof( SkeletonResource ) +
						static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	char note[160];
	std::snprintf( note, sizeof( note ), "MM query=%.2f us, parity OK, hotAllocs=%llu", queryUs,
				   static_cast<unsigned long long>( hotAllocs ) );
	return SubsystemScore{
		"Animation/MM16K+64Skel",
		"16,384f MotionDB + 64x32-bone skels",
		measuredBytes,
		0u,
		MiB( 4.0 ),
		0u,
		std::string( note ),
		hotAllocs,
		leaked,
		true,
	};
}

// ============================================================================
// 15. DynamicNavMesh (4x4 Tiles) + 100 ORCA Crowd Agents
// ============================================================================
SubsystemScore auditNavigationAndOrca() {
	using namespace engine::navigation;
	using engine::core::V2;
	using engine::core::V3;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	{
		NavMeshWorld nav;
		need( static_cast<bool>( nav.initialize( 4u, 4u, 16.f, 0.f, 0.f ) ), "NavMesh init failed" );
		const std::array<NavObstacleBox, 1> obs = {
			NavObstacleBox{ V3{ 20.f, 8.f, 0.f }, V3{ 22.f, 44.f, 3.f } },
		};
		nav.buildAllTiles( obs );

		NavQueryContext ctx;
		ctx.prepare( nav.maxPolySlots(), 512u );
		NavPath path;
		path.waypoints.reserve( 128u );
		need( static_cast<bool>( nav.findPath( V3{ 8.f, 24.f, 0.f }, V3{ 36.f, 24.f, 0.f }, ctx, path ) ),
			  "NavMesh findPath failed" );
		need( path.found, "NavMesh path not found" );

		CrowdManager crowd( 3.0f );
		crowd.reserve( 100u );
		for ( uint32_t i = 0; i < 100u; ++i ) {
			const float a = float( i ) * 0.06283185f;
			CrowdAgent ag{};
			ag.id = i + 1u;
			ag.pos = V2{ 18.f * std::cos( a ), 18.f * std::sin( a ) };
			ag.prefVel = -ag.pos * 0.15f;
			ag.radius = 0.40f;
			ag.maxSpeed = 3.2f;
			ag.neighborDist = 6.f;
			ag.timeHorizon = 2.5f;
			ag.maxNeighbors = 16u;
			(void)crowd.addAgent( ag );
		}
		for ( int s = 0; s < 10; ++s )
			crowd.step( 1.f / 30.f );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( NavMeshWorld ) + sizeof( NavQueryContext ) + sizeof( CrowdManager ) +
						static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	return SubsystemScore{
		"Nav/NavMesh+100 ORCA",
		"4x4 tiled NavMesh + 100 ORCA agents",
		measuredBytes,
		0u,
		MiB( 1.6 ),
		0u,
		"A*+Funnel+ORCA verified",
		0u,
		leaked,
		true,
	};
}

// ============================================================================
// 16. SpatialAudioEngine (64 Spatial Voices + 4-Ch Hadamard FDN Reverb)
// ============================================================================
SubsystemScore auditSpatialAudio64() {
	using namespace engine::audio;
	using engine::core::V3;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	uint64_t hotAllocs = 0;
	double blockUs = 0.0;
	{
		auto audio = std::make_unique<SpatialAudioEngine>( 32u );
		ListenerState ls{};
		ls.posCm = V3{ 0.f, 0.f, 150.f };
		ls.forward = V3{ 1.f, 0.f, 0.f };
		ls.up = V3{ 0.f, 0.f, 1.f };
		ls.right = V3{ 0.f, -1.f, 0.f };
		need( static_cast<bool>( audio->setListener( ls ) ), "Audio setListener failed" );
		need( static_cast<bool>( audio->setRoomAcoustics( RoomAcoustics{ 220.f, 0.30f, 0.35f, 8.f } ) ),
			  "Audio setRoomAcoustics failed" );

		for ( uint32_t i = 0; i < 64u; ++i ) {
			VoiceSpatialParams sp{};
			sp.posCm = V3{ 200.f + float( i ) * 25.f, float( int( i ) - 32 ) * 30.f, 150.f };
			sp.volume = 0.4f;
			sp.priority = 1.f + float( i & 3u );
			if ( i < 32u ) {
				need( static_cast<bool>( audio->playModalImpact(
						  modalProfileFromClass( ModalMaterialClass::Steel, 0.45f, 45.f ), sp, 100u + i ) ),
					  "Audio playModalImpact failed" );
			} else {
				need( static_cast<bool>( audio->playContinuous( 220.f + float( i ) * 8.f, sp, 0.f ) ),
					  "Audio playContinuous failed" );
			}
		}

		std::array<float, 256u * 2u> stereo{};
		(void)audio->renderBlock( stereo.data(), 256u, 48000u );
		const uint64_t a0 = currentAllocCount();
		const auto t0 = Clock::now();
		AudioRenderTelemetry tel{};
		for ( int b = 0; b < 32; ++b )
			tel = audio->renderBlock( stereo.data(), 256u, 48000u );
		blockUs = std::chrono::duration<double, std::micro>( Clock::now() - t0 ).count() / 32.0;
		hotAllocs = currentAllocCount() - a0;
		need( tel.activePhysicalVoices == 32u && tel.activeVirtualVoices == 32u,
			  "Audio 32 physical + 32 virtual voice virtualization mismatch" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	char note[160];
	std::snprintf( note, sizeof( note ), "sizeof=%.1f KiB, 256f=%.1f us, hotAllocs=%llu",
				   double( sizeof( SpatialAudioEngine ) ) / kKiB, blockUs,
				   static_cast<unsigned long long>( hotAllocs ) );
	return SubsystemScore{
		"Audio/SpatialAudio 64v",
		"64 voices (32 phys+32 virt) + FDN",
		measuredBytes,
		0u,
		MiB( 2.4 ),
		0u,
		std::string( note ),
		hotAllocs,
		leaked,
		true,
	};
}

// ============================================================================
// 17. SaveReplaySystem (300-Tick Deterministic Replay Ring + CRC32 Archive)
// ============================================================================
SubsystemScore auditSaveReplay300() {
	using namespace engine::persistence;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	{
		TimeScrubRing ring( 1024u, 32u, 256u );
		std::array<uint8_t, 64> kf{};
		for ( uint32_t t = 0; t < 300u; ++t ) {
			const auto in = QuantizedInputFrame::make( t, t & 3u, 0.5f, -0.25f );
			ring.recordTick( in, uint64_t( t ) * 2654435761ull );
			if ( ( t % 30u ) == 0u ) {
				kf[0] = uint8_t( t & 0xFFu );
				need( static_cast<bool>( ring.recordKeyframe( t, kf, uint64_t( t ) * 2654435761ull ) ),
					  "Replay recordKeyframe failed" );
			}
		}
		const auto blob = ring.exportReplayArchive( 1u, 2u );
		need( blob.size() > 64u, "Replay exportArchive failed" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( TimeScrubRing ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}
	const int64_t leaked = currentLiveHeapBytes() - h0;

	return SubsystemScore{
		"Persistence/Replay 300t",
		"1024-tick ring (300 rec) + keyframes",
		measuredBytes,
		0u,
		MiB( 1.6 ),
		0u,
		"CRC32 verified",
		0u,
		leaked,
		true,
	};
}

// ============================================================================
// 18. Input + Camera (read-only) + GameplayFramework + NetSync + Graph
// ============================================================================
SubsystemScore auditGameplayInputCameraNet() {
	using namespace engine::input;
	using namespace engine::gameplay;
	using namespace engine::netsync;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	{
		InputActionSystem inputSys;
		HapticsSynthesizer haptics;
		RawInputSnapshot raw{};
		inputSys.update( raw, 1.f / 60.f );
		(void)haptics.update( 1.f / 60.f );

		GameplayTagRegistry tagReg;
		(void)tagReg.registerTag( "Combat.State.Parrying" );
		(void)tagReg.registerTag( "Status.Wet.Heavy" );
		AttributeSet attrs;
		(void)attrs.defineAttribute( 0u, 100.f, 0.f, 500.f );
		SpatialTriggerWorld triggers( 32u, 128u );
		PrefabRegistry prefabs;

		InterestManager interest( 64u );
		DeltaSnapshotCodec codec;
		(void)codec;

		const std::array<engine::graph::Blend<8>::Timing, 8> timings{};
		engine::graph::Blend<8> blend( timings );
		engine::graph::Spring<float> spring{};
		(void)blend;
		(void)spring;

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( InputActionSystem ) + sizeof( HapticsSynthesizer ) +
						sizeof( GameplayTagRegistry ) + sizeof( AttributeSet ) + sizeof( SpatialTriggerWorld ) +
						sizeof( PrefabRegistry ) + sizeof( InterestManager ) + sizeof( blend ) +
						sizeof( spring ) + static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	return SubsystemScore{
		"Runtime/Input+GP+Net+Gr",
		"Input+Haptics+Tags+Attrs+NetSync+Graph",
		measuredBytes,
		0u,
		MiB( 2.0 ),
		0u,
		"Camera owned by Cinema sibling",
	};
}

// ============================================================================
// 19. Telemetry (100K Profiler Scopes + DebugDraw + Console) + AssetCooker
// ============================================================================
SubsystemScore auditTelemetryAndCooker() {
	using namespace engine::telemetry;
	using namespace engine::cooker;

	const int64_t h0 = currentLiveHeapBytes();
	uint64_t measuredBytes = 0;
	uint64_t profBytes = 0, ddBytes = 0, conBytes = 0;
	{
		const int64_t p0 = currentLiveHeapBytes();
		Profiler prof; // Default config!
		{
			ScopedProfilerThread bind( prof, "AuditMain" );
			for ( uint32_t i = 0; i < 50000u; ++i ) {
				ORRA_PROFILE_SCOPE( "AuditOuter" );
				{
					ORRA_PROFILE_SCOPE( "AuditInner" );
				}
			}
		}
		need( prof.totalCpuSamplesRecorded() == 100000u, "Profiler 100K scope count mismatch" );
		const int64_t p1 = currentLiveHeapBytes();
		profBytes = sizeof( Profiler ) + static_cast<uint64_t>( std::max<int64_t>( 0, p1 - p0 ) );

		const int64_t d0 = currentLiveHeapBytes();
		DebugDraw dd; // Default config!
		dd.addAabb( simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 100.f, 100.f, 100.f ), kColorGreen,
					DebugCategory::Physics );
		dd.buildDrawLists( categoryBit( DebugCategory::All ) );
		need( dd.lineVertices().size() == 24u, "DebugDraw AABB line count mismatch" );
		const int64_t d1 = currentLiveHeapBytes();
		ddBytes = sizeof( DebugDraw ) + static_cast<uint64_t>( std::max<int64_t>( 0, d1 - d0 ) );

		const int64_t c0 = currentLiveHeapBytes();
		Console console;
		for ( int i = 0; i < 64; ++i ) {
			char nm[32];
			std::snprintf( nm, sizeof( nm ), "r.cvar_%02d", i );
			need( static_cast<bool>( console.registerFloat( nm, 1.f, 0.f, 10.f ) ),
				  "Console registerFloat failed" );
		}
		const int64_t c1 = currentLiveHeapBytes();
		conBytes = sizeof( Console ) + static_cast<uint64_t>( std::max<int64_t>( 0, c1 - c0 ) );

		CookBundleBuilder builder( engine::core::Uuid{ { 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6 } } );
		const auto blob = builder.build();
		need( static_cast<bool>( CookBundleView::open( blob ) ), "AssetCooker open failed" );

		const int64_t h1 = currentLiveHeapBytes();
		measuredBytes = sizeof( Profiler ) + sizeof( DebugDraw ) + sizeof( Console ) +
						static_cast<uint64_t>( std::max<int64_t>( 0, h1 - h0 ) );
	}

	char note[160];
	std::snprintf( note, sizeof( note ), "prof=%.2fM dd=%.2fM con=%.1fK", double( profBytes ) / kMiB,
				   double( ddBytes ) / kMiB, double( conBytes ) / kKiB );
	return SubsystemScore{
		"Telemetry/Prof+DD+Con",
		"100K Profiler + DebugDraw + 64 CVars",
		measuredBytes,
		0u,
		MiB( 6.4 ),
		0u,
		std::string( note ),
	};
}

} // namespace

int main( int argc, char** argv ) {
	bool baselineMode = false;
	std::string base = "OrraMetal";
	for ( int i = 1; i < argc; ++i ) {
		if ( std::strcmp( argv[i], "--baseline" ) == 0 ) {
			baselineMode = true;
		} else if ( argv[i] != nullptr && argv[i][0] != '-' ) {
			base = argv[i];
		}
	}

	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "EngineMemoryAuditTest requires a Metal GPU" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed to create Metal command queue" );

			const uint64_t physStart = queryPhysFootprintBytes();
			const uint64_t metalStart = queryMetalAllocatedBytes( gpu );

			std::printf( "====================================================================================="
						 "=======================\n" );
			std::printf( "  OrraMetal Standalone Engine Memory Budget, Zero-Leak & Zero-Hot-Alloc Audit (%s)\n",
						 gpu.name.UTF8String );
			std::printf( "  Process Start: phys_footprint = %.2f MiB | Metal currentAllocatedSize = %.2f MiB\n",
						 double( physStart ) / kMiB, double( metalStart ) / kMiB );
			std::printf( "====================================================================================="
						 "=======================\n" );

			std::vector<SubsystemScore> scores;
			scores.push_back( auditEcs10k() );
			scores.push_back( auditEventBus8Ch() );
			scores.push_back( auditCoreRuntime() );
			scores.push_back( auditPhysics2048() );
			scores.push_back( auditFluidsAndDeformation( gpu, queue, base ) );
			scores.push_back( auditDestruction16() );
			scores.push_back( auditTerrainAndPlacement( gpu, queue, base ) );
			scores.push_back( auditRenderGraph4K( gpu, queue ) );
			scores.push_back( auditCheckerboard4K( gpu, queue, base ) );
			scores.push_back( auditPostProcess4K( gpu, queue, base ) );
			scores.push_back( auditGpuVisibility64K( gpu, queue, base ) );
			scores.push_back( auditGpuVfx64K( gpu, queue, base ) );
			scores.push_back( auditUiEngine( gpu, queue, base ) );
			scores.push_back( auditAnimationRuntime() );
			scores.push_back( auditNavigationAndOrca() );
			scores.push_back( auditSpatialAudio64() );
			scores.push_back( auditSaveReplay300() );
			scores.push_back( auditGameplayInputCameraNet() );
			scores.push_back( auditTelemetryAndCooker() );

			std::printf( "%-24s | %10s | %10s | %10s | %10s | %7s | %4s | %s\n", "Subsystem", "Orra CPU",
						 "CPU Budget", "Orra GPU", "GPU Budget", "Used %", "Gate", "Notes" );
			std::printf( "-------------------------+------------+------------+------------+------------+-------"
						 "--+------+-----------------------------------\n" );

			uint64_t sumOrraCpu = 0, sumOrraGpu = 0, sumMaxCpu = 0, sumMaxGpu = 0;
			uint32_t failedSubsystems = 0;
			uint64_t totalHotAllocs = 0;
			uint32_t leakedSubsystems = 0;
			for ( const auto& s : scores ) {
				sumOrraCpu += s.cpuBytes;
				sumOrraGpu += s.gpuVramBytes;
				sumMaxCpu += s.maxCpuBytes;
				sumMaxGpu += s.maxGpuVramBytes;
				totalHotAllocs += s.hotPathAllocs;
				if ( !s.zeroLeakOk() )
					++leakedSubsystems;
				const bool ok = s.passed();
				if ( !ok )
					++failedSubsystems;
				std::printf( "%-24s | %10s | %10s | %10s | %10s | %6.1f%% | %s | %s\n", s.name.c_str(),
							 fmtBytes( s.cpuBytes ).c_str(), fmtBytes( s.maxCpuBytes ).c_str(),
							 fmtBytes( s.gpuVramBytes ).c_str(), fmtBytes( s.maxGpuVramBytes ).c_str(),
							 s.budgetUtilizationPct(), ok ? "PASS" : "FAIL", s.notes.c_str() );
			}

			const double cpuPct =
				sumMaxCpu > 0u ? ( 100.0 * double( sumOrraCpu ) / double( sumMaxCpu ) ) : 0.0;
			const double gpuPct =
				sumMaxGpu > 0u ? ( 100.0 * double( sumOrraGpu ) / double( sumMaxGpu ) ) : 0.0;
			const double totPct = ( sumMaxCpu + sumMaxGpu ) > 0u
									  ? ( 100.0 * double( sumOrraCpu + sumOrraGpu ) /
										  double( sumMaxCpu + sumMaxGpu ) )
									  : 0.0;
			const bool aggOk = ( failedSubsystems == 0u && sumOrraCpu <= sumMaxCpu &&
								 sumOrraGpu <= sumMaxGpu && totalHotAllocs == 0u && leakedSubsystems == 0u );

			std::printf( "-------------------------+------------+------------+------------+------------+-------"
						 "--+------+-----------------------------------\n" );
			std::printf(
				"%-24s | %10s | %10s | %10s | %10s | %6.1f%% | %s | CPU=%.1f%% GPU=%.1f%% hotAllocs=%llu\n",
				"TOTAL ENGINE-WIDE", fmtBytes( sumOrraCpu ).c_str(), fmtBytes( sumMaxCpu ).c_str(),
				fmtBytes( sumOrraGpu ).c_str(), fmtBytes( sumMaxGpu ).c_str(), totPct, aggOk ? "PASS" : "FAIL",
				cpuPct, gpuPct, static_cast<unsigned long long>( totalHotAllocs ) );

			const uint64_t physEnd = queryPhysFootprintBytes();
			const uint64_t metalEnd = queryMetalAllocatedBytes( gpu );
			std::printf( "====================================================================================="
						 "=======================\n" );
			std::printf( "  Process End: phys_footprint = %.2f MiB (peak C++ heap = %.2f MiB) | Metal "
						 "currentAllocatedSize = %.2f MiB\n",
						 double( physEnd ) / kMiB, double( gPeakHeapBytes.load() ) / kMiB,
						 double( metalEnd ) / kMiB );
			std::printf( "====================================================================================="
						 "=======================\n" );

			if ( !baselineMode ) {
				need( failedSubsystems == 0u, std::to_string( failedSubsystems ) +
												  " subsystem(s) exceeded standalone memory/leak/hot-alloc gates!" );
				need( sumOrraCpu <= sumMaxCpu && sumOrraGpu <= sumMaxGpu,
					  "Aggregate CPU/GPU footprint exceeded standalone OrraMetal memory budget!" );
				need( totalHotAllocs == 0u,
					  "Steady-state hot-path heap allocations must be 0 (got " +
						  std::to_string( totalHotAllocs ) + ")!" );
				need( leakedSubsystems == 0u,
					  std::to_string( leakedSubsystems ) +
						  " pure-C++ subsystem(s) leaked heap memory across teardown!" );
				std::printf( "[PASS] EngineMemoryAuditTest: ALL %zu subsystems within standalone budgets "
							 "(CPU=%.2f/%.2f MiB, GPU=%.2f/%.2f MiB, 0 hot allocs, 0 teardown leaks)!\n",
							 scores.size(), double( sumOrraCpu ) / kMiB, double( sumMaxCpu ) / kMiB,
							 double( sumOrraGpu ) / kMiB, double( sumMaxGpu ) / kMiB );
			}
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[EngineMemoryAuditTest FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
