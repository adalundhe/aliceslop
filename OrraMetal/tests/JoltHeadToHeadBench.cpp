// Standalone & Optional Same-Hardware Baseline Rigid Physics Benchmark:
//   - Scene 1 (PyramidScene):
//       Static floor 100 m x 100 m x 2 m at z = -1.0 m (Z-up cm frame) +
//       15-level pyramid: sum_{n=1}^{15} n^2 = 1,240 dynamic 2 m x 2 m x 2 m boxes
//       with 0.5 m vertical separation, allowSleeping = false, dt = 1/60 s, 500 steps,
//       10 velocity iterations, friction = 0.2, restitution = 0.0, gravity = -9.81 m/s^2.
//   - Scene 2 (ChaoticDynamicBurst):
//       1,024 dynamic boxes in 4 colliding towers + 16 heavy high-speed wrecking spheres
//       forcing continuous broadphase dirty refits & SpatialSubdomainSplitter rebuilds
//       every step across all Super + Performance cores.
//
// Build & run serially via Tools/orra lock:
//   Tools/orra lock -- make -f OrraMetal/Makefile Saved/OrraMetal/JoltHeadToHeadBench
//   Tools/orra lock -- Saved/OrraMetal/JoltHeadToHeadBench [--baseline-json=/path/to/baseline.json]

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace engine::core;
using namespace engine::physics::rigid;
using namespace engine::physics::collision;

namespace {

struct MeasuredExternalBaseline {
	std::string source{};
	std::string hardware{};
	std::string workload{};
	uint32_t bodyCount = 0u;
	uint32_t steps = 0u;
	double stepsPerSec = 0.0;
};

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "JoltHeadToHeadBench FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

std::optional<MeasuredExternalBaseline> loadBaselineJson( const std::filesystem::path& path ) {
	auto doc = engine::core::parseConfigFile( path );
	if ( !doc || !doc.value().isObject() ) {
		std::fprintf( stderr, "JoltHeadToHeadBench FAILED: cannot parse baseline JSON %s: %s\n",
					  path.c_str(), doc ? "root must be JSON object" : doc.error().format().c_str() );
		std::exit( 1 );
	}
	engine::core::ConfigReader r( doc.value().asObject(), path.string() );
	MeasuredExternalBaseline b{};
	b.source = r.requireString( "source", false );
	b.hardware = r.requireString( "hardware", false );
	b.workload = r.requireString( "workload", false );
	b.bodyCount = r.requireUint( "body_count", 1u, 1000000u );
	b.steps = r.requireUint( "steps", 1u, 1000000u );
	b.stepsPerSec = r.requireDouble( "steps_per_sec", 1e-6, 1e9 );
	auto st = r.finishStrict();
	if ( !st ) {
		std::fprintf( stderr, "JoltHeadToHeadBench FAILED: invalid baseline JSON schema %s: %s\n",
					  path.c_str(), st.error().format().c_str() );
		std::exit( 1 );
	}
	return b;
}

double percentileMs( std::vector<double>& sorted, double p ) noexcept {
	if ( sorted.empty() )
		return 0.0;
	const size_t idx =
		std::min( sorted.size() - 1u, static_cast<size_t>( std::floor( p * double( sorted.size() - 1u ) ) ) );
	return sorted[idx];
}

void formatTierLabel( uint32_t threads, const engine::core::CpuTopology& topo, char ( &buf )[16] ) {
	const uint32_t superUsed = std::min( threads, topo.superCores );
	const uint32_t perfUsed = threads > topo.superCores ? ( threads - topo.superCores ) : 0u;
	if ( perfUsed > 0u )
		std::snprintf( buf, sizeof( buf ), "%uS+%uP", superUsed, perfUsed );
	else
		std::snprintf( buf, sizeof( buf ), "%uS", superUsed );
}

void buildJoltPyramidScene( ParallelPhysicsWorld& world ) {
	world.reserve( 1280 );

	// Static floor matching Jolt PyramidScene: half-extents (50, 50, 1) m at (0, 0, -1) m.
	const ConvexShape floorBox = ConvexShape::makeBox( { 5000.f, 5000.f, 100.f } );
	world.addBody( floorBox, { 0.f, 0.f, -100.f }, identity, 0.f, true, false, 0.2f, 0.f );

	// 15-level pyramid of 2 m x 2 m x 2 m dynamic boxes (1,240 boxes total).
	constexpr float boxSizeM = 2.0f;
	constexpr float boxSepM = 0.5f;
	constexpr float halfBoxM = 0.5f * boxSizeM;
	constexpr int pyramidHeight = 15;
	const ConvexShape cube = ConvexShape::makeBox( { 100.f, 100.f, 100.f } );

	uint32_t dynamicCount = 0;
	for ( int i = 0; i < pyramidHeight; ++i ) {
		for ( int j = i / 2; j < pyramidHeight - ( i + 1 ) / 2; ++j ) {
			for ( int k = i / 2; k < pyramidHeight - ( i + 1 ) / 2; ++k ) {
				const float xM =
					float( -pyramidHeight ) + boxSizeM * float( j ) + ( ( i & 1 ) ? halfBoxM : 0.f );
				const float yM =
					float( -pyramidHeight ) + boxSizeM * float( k ) + ( ( i & 1 ) ? halfBoxM : 0.f );
				const float zM = 1.0f + ( boxSizeM + boxSepM ) * float( i );
				world.addBody( cube, { xM * 100.f, yM * 100.f, zM * 100.f }, identity, 1000.f, false, false,
							   0.2f, 0.f );
				++dynamicCount;
			}
		}
	}
	require( dynamicCount == 1240u, "PyramidScene must spawn exactly 1,240 dynamic boxes" );
}

// High-churn dynamic scene: 4 colliding 4x4x16 box towers (1,024 boxes) + 16 heavy projectiles
// smashing horizontally through them so contact topology & spatial partitioning rebuild every frame!
void buildChaoticBurstScene( ParallelPhysicsWorld& world ) {
	world.reserve( 1100 );

	const ConvexShape floorBox = ConvexShape::makeBox( { 6000.f, 6000.f, 100.f } );
	world.addBody( floorBox, { 0.f, 0.f, -100.f }, identity, 0.f, true, false, 0.45f, 0.05f );

	const ConvexShape brick = ConvexShape::makeBox( { 75.f, 75.f, 75.f } );
	const float towerCenters[4][2] = {
		{ -520.f, -520.f },
		{ +520.f, -520.f },
		{ -520.f, +520.f },
		{ +520.f, +520.f },
	};

	uint32_t boxCount = 0u;
	for ( int t = 0; t < 4; ++t ) {
		const float cx = towerCenters[t][0];
		const float cy = towerCenters[t][1];
		for ( int z = 0; z < 16; ++z ) {
			const float stagger = ( z & 1 ) ? 18.f : 0.f;
			for ( int y = 0; y < 4; ++y ) {
				for ( int x = 0; x < 4; ++x ) {
					const float px = cx + ( float( x ) - 1.5f ) * 151.f + stagger;
					const float py = cy + ( float( y ) - 1.5f ) * 151.f;
					const float pz = 76.f + float( z ) * 152.f;
					const uint32_t slot =
						world.addBody( brick, { px, py, pz }, identity, 800.f, false, false, 0.45f, 0.08f );
					// Slight inward velocity drift so all 4 towers collapse into a single dynamic melee.
					const float vx = ( cx < 0.f ? +1.8f : -1.8f ) + 0.15f * float( z );
					const float vy = ( cy < 0.f ? +1.8f : -1.8f );
					world.storage().setVelocity( slot, { vx, vy, 0.f } );
					++boxCount;
				}
			}
		}
	}
	require( boxCount == 1024u, "ChaoticBurstScene must spawn 1,024 dynamic boxes" );

	// 16 heavy high-speed wrecking balls aimed across the towers from all 4 cardinal directions.
	const ConvexShape ball = ConvexShape::makeBox( { 110.f, 110.f, 110.f } );
	for ( int i = 0; i < 16; ++i ) {
		const int side = i & 3;
		const int lane = i >> 2;
		const float offset = ( float( lane ) - 1.5f ) * 360.f;
		const float height = 220.f + float( lane ) * 340.f;
		V3 pos{};
		V3 vel{};
		if ( side == 0 ) {
			pos = { -1650.f, offset, height };
			vel = { +26.f, 0.f, 1.5f };
		} else if ( side == 1 ) {
			pos = { +1650.f, offset, height };
			vel = { -26.f, 0.f, 1.5f };
		} else if ( side == 2 ) {
			pos = { offset, -1650.f, height };
			vel = { 0.f, +26.f, 1.5f };
		} else {
			pos = { offset, +1650.f, height };
			vel = { 0.f, -26.f, 1.5f };
		}
		const uint32_t slot = world.addBody( ball, pos, identity, 3500.f, false, false, 0.3f, 0.25f );
		world.storage().setVelocity( slot, vel );
		world.storage().setAngularVelocity( slot, { 3.5f, -2.5f, 4.0f } );
	}
}

uint64_t hashWorldState( const ParallelPhysicsWorld& world ) {
	const auto& s = world.storage();
	uint64_t h = 0xcbf29ce484222325ULL;
	auto mixF = [&]( float v ) {
		if ( v == 0.f )
			v = 0.f;
		uint32_t bits = 0;
		std::memcpy( &bits, &v, sizeof( bits ) );
		h ^= bits;
		h *= 0x100000001b3ULL;
	};
	for ( size_t i = 0; i < s.count; ++i ) {
		mixF( s.posX[i] );
		mixF( s.posY[i] );
		mixF( s.posZ[i] );
		mixF( s.velX[i] );
		mixF( s.velY[i] );
		mixF( s.velZ[i] );
	}
	return h;
}

struct RunSummary {
	uint32_t threads = 1;
	double totalSec = 0.0;
	double stepsPerSec = 0.0;
	double msPerStep = 0.0;
	double p50Ms = 0.0;
	double p95Ms = 0.0;
	double p99Ms = 0.0;
	SolverPhaseTimingUs avgPhaseUs{};
	uint32_t finalManifolds = 0;
	uint32_t finalNeonBatchesPerStep = 0;
	uint32_t finalIslands = 0;
	uint32_t finalLargeIslands = 0;
	float maxZCm = 0.f;
	float minZCm = 0.f;
	uint64_t digest = 0;
};

template <class BuildFn>
RunSummary runScene( BuildFn&& buildFn, uint32_t threads, uint32_t steps, bool profilePhases ) {
	ParallelPhysicsWorld world;
	buildFn( world );

	ParallelSolverConfig cfg{};
	cfg.velocityIterations = 10;
	cfg.enableSleeping = false;
	cfg.enableWarmStart = true;
	cfg.enableGyroscopic = true;
	cfg.enableParallel = ( threads > 1u );
	cfg.maxWorkerThreads = threads;
	cfg.emitContactEvents = false;
	cfg.profilePhases = profilePhases;

	constexpr float dt = 1.0f / 60.0f;
	const V3 gravity{ 0.f, 0.f, -9.81f };

	world.optimizeBroadphase( cfg.enableParallel, threads );

	using Clock = std::chrono::high_resolution_clock;
	SolverPhaseTimingUs sumUs{};
	std::vector<double> perStepMs;
	perStepMs.reserve( steps );
	const auto tStart = Clock::now();
	for ( uint32_t s = 0; s < steps; ++s ) {
		const auto s0 = Clock::now();
		world.step( dt, gravity, cfg );
		const auto s1 = Clock::now();
		perStepMs.push_back( std::chrono::duration<double, std::milli>( s1 - s0 ).count() );
		if ( profilePhases ) {
			const auto& p = world.telemetry().timingUs;
			sumUs.broadphaseUs += p.broadphaseUs;
			sumUs.narrowphaseUs += p.narrowphaseUs;
			sumUs.islandUs += p.islandUs;
			sumUs.splitUs += p.splitUs;
			sumUs.solveUs += p.solveUs;
			sumUs.integrateUs += p.integrateUs;
			sumUs.warmCacheUs += p.warmCacheUs;
		}
	}
	const auto tEnd = Clock::now();

	std::sort( perStepMs.begin(), perStepMs.end() );

	RunSummary out{};
	out.threads = threads;
	out.totalSec = std::chrono::duration<double>( tEnd - tStart ).count();
	out.stepsPerSec = double( steps ) / std::max( out.totalSec, 1e-9 );
	out.msPerStep = ( out.totalSec * 1000.0 ) / double( steps );
	out.p50Ms = percentileMs( perStepMs, 0.50 );
	out.p95Ms = percentileMs( perStepMs, 0.95 );
	out.p99Ms = percentileMs( perStepMs, 0.99 );
	const double inv = 1.0 / double( steps );
	out.avgPhaseUs = { sumUs.broadphaseUs * inv, sumUs.narrowphaseUs * inv, sumUs.islandUs * inv,
					   sumUs.splitUs * inv,		 sumUs.solveUs * inv,		sumUs.integrateUs * inv,
					   sumUs.warmCacheUs * inv };
	const auto tel = world.telemetry();
	out.finalManifolds = tel.contactManifoldCount;
	out.finalNeonBatchesPerStep =
		cfg.velocityIterations > 0u ? ( tel.neonBatchesSolved / cfg.velocityIterations ) : 0u;
	out.finalIslands = tel.islandCount;
	out.finalLargeIslands = tel.largeIslandCount;

	const auto& st = world.storage();
	float minZ = 1e9f, maxZ = -1e9f;
	for ( size_t i = 1; i < st.count; ++i ) {
		require( std::isfinite( st.posX[i] ) && std::isfinite( st.posY[i] ) && std::isfinite( st.posZ[i] ),
				 "Non-finite position in simulation" );
		minZ = std::min( minZ, st.posZ[i] );
		maxZ = std::max( maxZ, st.posZ[i] );
	}
	out.minZCm = minZ;
	out.maxZCm = maxZ;
	out.digest = hashWorldState( world );
	return out;
}

} // namespace

int main( int argc, char** argv ) {
	uint32_t steps = 500u;
	uint32_t chaoticSteps = 200u;
	bool runChaotic = true;
	std::string baselineJsonPath{};
	if ( const char* envPath = std::getenv( "ORRA_PHYSICS_BASELINE_JSON" );
		 envPath != nullptr && *envPath != '\0' ) {
		baselineJsonPath = envPath;
	}
	for ( int i = 1; i < argc; ++i ) {
		if ( std::strncmp( argv[i], "-i=", 3 ) == 0 )
			steps = uint32_t( std::max( 1, std::atoi( argv[i] + 3 ) ) );
		else if ( std::strncmp( argv[i], "-c=", 3 ) == 0 )
			chaoticSteps = uint32_t( std::max( 1, std::atoi( argv[i] + 3 ) ) );
		else if ( std::strcmp( argv[i], "--no-chaotic" ) == 0 )
			runChaotic = false;
		else if ( std::strncmp( argv[i], "--baseline-json=", 16 ) == 0 )
			baselineJsonPath = argv[i] + 16;
	}

	std::optional<MeasuredExternalBaseline> extBaseline{};
	if ( !baselineJsonPath.empty() ) {
		extBaseline = loadBaselineJson( baselineJsonPath );
		require( extBaseline->workload == "PyramidScene",
				 "External baseline workload must match 'PyramidScene' for apples-to-apples comparison" );
		require( extBaseline->bodyCount == 1240u,
				 "External baseline body_count must match 1240 dynamic boxes" );
		require( extBaseline->steps == steps,
				 "External baseline steps must match benchmark step count (-i)" );
	}

	const auto& topo = engine::core::cpuTopology();
	const uint32_t hw = physicsSolverTeam().maxThreads();
	std::printf(
		"=== OrraMetal All-Core Rigid Physics Benchmark (Apple Silicon: %u cores = %u Super @ %u KiB L1D / "
		"%u MiB L2 + %u Perf @ %u KiB L1D / %u MiB L2, %u B line, futex=%s) ===\n",
		topo.totalCores, topo.superCores, topo.superL1DBytes / 1024u, topo.superL2Bytes / ( 1024u * 1024u ),
		topo.perfCores, topo.perfL1DBytes / 1024u, topo.perfL2Bytes / ( 1024u * 1024u ), topo.cacheLineBytes,
		topo.hasDarwinFutex ? "Darwin" : "StdAtomic" );

	// ========================================================================
	// Scene 1: 15-Level PyramidScene (1,240 dynamic boxes, 500 steps)
	// ========================================================================
	std::printf( "\n--- Scene 1: PyramidScene (%u steps, 1240 boxes, 10 vel iters, allowSleeping=false) ---\n",
				 steps );

	// 1. Early bitwise determinism parity check: 1T == SuperCluster == 8T == hw over 40 settling steps.
	const auto det1 = runScene( buildJoltPyramidScene, 1u, 40u, false );
	const auto det6 = runScene( buildJoltPyramidScene, std::min( topo.superCores, hw ), 40u, false );
	const auto det8 = runScene( buildJoltPyramidScene, std::min( 8u, hw ), 40u, false );
	const auto detAll = runScene( buildJoltPyramidScene, hw, 40u, false );
	std::printf( "Bitwise parity (40 steps): 1T=0x%016llx | %uT=0x%016llx | 8T=0x%016llx | %uT=0x%016llx -> "
				 "%s\n",
				 (unsigned long long)det1.digest, std::min( topo.superCores, hw ),
				 (unsigned long long)det6.digest, (unsigned long long)det8.digest, hw,
				 (unsigned long long)detAll.digest,
				 ( det1.digest == det6.digest && det1.digest == det8.digest && det1.digest == detAll.digest )
					 ? "EXACT BITWISE MATCH"
					 : "MISMATCH" );
	require( det1.digest == det6.digest, "1T and SuperCluster PyramidScene must be bitwise identical" );
	require( det1.digest == det8.digest, "1T and 8T PyramidScene must be bitwise identical" );
	require( det1.digest == detAll.digest, "1T and All-Core PyramidScene must be bitwise identical" );

	const uint32_t threadCounts[] = { 1u, 4u, 6u, 8u, 10u, 12u, 14u, 16u, hw };
	RunSummary best{};
	double serialStepsPerSec = 0.0;
	uint64_t serialDigest = 0u;

	std::printf( "\nThreads |  Tier  | Steps/sec | mean ms |  p50 ms |  p95 ms |  p99 ms | vs 1T | BP us | NP us | "
				 "Isl us | Split us | Solve us | Int us | Warm us | Manifolds | Digest\n" );
	std::printf( "--------+--------+-----------+---------+---------+---------+---------+-------+-------+-------+-"
				 "-------+----------+----------+--------+---------+-----------+------------------\n" );

	uint32_t prevT = 0u;
	for ( uint32_t t : threadCounts ) {
		if ( t > hw || t == prevT )
			continue;
		prevT = t;
		const auto r = runScene( buildJoltPyramidScene, t, steps, true );
		if ( t == 1u ) {
			serialStepsPerSec = r.stepsPerSec;
			serialDigest = r.digest;
		}
		if ( r.stepsPerSec > best.stepsPerSec )
			best = r;
		char tier[16]{};
		formatTierLabel( r.threads, topo, tier );
		const double speedup = serialStepsPerSec > 0.0 ? ( r.stepsPerSec / serialStepsPerSec ) : 1.0;
		std::printf( "%7u | %6s | %9.1f | %7.3f | %7.3f | %7.3f | %7.3f | %4.2fx | %5.0f | %5.0f | %6.0f | "
					 "%8.0f | %8.0f | %6.0f | %7.0f | %9u | 0x%016llx\n",
					 r.threads, tier, r.stepsPerSec, r.msPerStep, r.p50Ms, r.p95Ms, r.p99Ms, speedup,
					 r.avgPhaseUs.broadphaseUs, r.avgPhaseUs.narrowphaseUs, r.avgPhaseUs.islandUs,
					 r.avgPhaseUs.splitUs, r.avgPhaseUs.solveUs, r.avgPhaseUs.integrateUs,
					 r.avgPhaseUs.warmCacheUs, r.finalManifolds, (unsigned long long)r.digest );
		require( r.digest == serialDigest,
				 "All thread counts must produce identical PyramidScene state digest" );
		require( r.finalManifolds > 0u, "PyramidScene must maintain active contact manifolds" );
		require( r.minZCm > 50.f && r.maxZCm > 2000.f, "Pyramid must remain standing stably on floor" );
	}

	const double bestScaling = serialStepsPerSec > 0.0 ? ( best.stepsPerSec / serialStepsPerSec ) : 1.0;
	std::printf(
		"\nPeak Standalone OrraMetal PyramidScene: %.1f steps/sec (mean=%.3f ms, p50=%.3f ms, p95=%.3f ms, "
		"p99=%.3f ms, %.2fx vs 1T) on %u threads "
		"(minZ=%.1f cm, maxZ=%.1f cm, islands=%u, large=%u, manifolds=%u, neonBatches/step=%u)\n",
		best.stepsPerSec, best.msPerStep, best.p50Ms, best.p95Ms, best.p99Ms, bestScaling, best.threads,
		best.minZCm, best.maxZCm, best.finalIslands, best.finalLargeIslands, best.finalManifolds,
		best.finalNeonBatchesPerStep );

	if ( extBaseline.has_value() ) {
		const double ratio = best.stepsPerSec / extBaseline->stepsPerSec;
		std::printf( "Optional Same-Hardware External Baseline (%s on %s, %s, %u bodies, %u steps): "
					 "baseline=%.1f sps vs OrraMetal=%.1f sps (ratio=%.2fx)\n",
					 extBaseline->source.c_str(), extBaseline->hardware.c_str(), extBaseline->workload.c_str(),
					 extBaseline->bodyCount, extBaseline->steps, extBaseline->stepsPerSec, best.stepsPerSec,
					 ratio );
	}

	// ========================================================================
	// Scene 2: Dynamic Chaotic Burst (Changing Topology Every Step!)
	// ========================================================================
	if ( runChaotic ) {
		std::printf(
			"\n--- Scene 2: Chaotic Dynamic Burst (%u steps, 1040 bodies, changing topology every step) ---\n",
			chaoticSteps );
		const uint32_t chaoticThreads[] = { 1u, 4u, 6u, 8u, 12u, hw };
		RunSummary chaoticBest{};
		double chaoticSerialSps = 0.0;
		uint64_t chaoticDigest = 0u;

		std::printf( "\nThreads |  Tier  | Steps/sec | ms/step | Speedup | BP us | NP us | Isl us | Split us | "
					 "Solve us | Int us | Warm us | Manifolds | Digest\n" );
		std::printf(
			"--------+--------+-----------+---------+---------+-------+-------+--------+----------+-----"
			"-----+--------+---------+-----------+------------------\n" );

		uint32_t prevC = 0u;
		for ( uint32_t t : chaoticThreads ) {
			if ( t > hw || t == prevC )
				continue;
			prevC = t;
			const auto r = runScene( buildChaoticBurstScene, t, chaoticSteps, true );
			if ( t == 1u ) {
				chaoticSerialSps = r.stepsPerSec;
				chaoticDigest = r.digest;
			}
			if ( r.stepsPerSec > chaoticBest.stepsPerSec )
				chaoticBest = r;
			char tier[16]{};
			formatTierLabel( r.threads, topo, tier );
			const double speedup = chaoticSerialSps > 0.0 ? ( r.stepsPerSec / chaoticSerialSps ) : 1.0;
			std::printf( "%7u | %6s | %9.1f | %7.3f | %6.2fx | %5.0f | %5.0f | %6.0f | %8.0f | %8.0f | %6.0f "
						 "| %7.0f | %9u | 0x%016llx\n",
						 r.threads, tier, r.stepsPerSec, r.msPerStep, speedup, r.avgPhaseUs.broadphaseUs,
						 r.avgPhaseUs.narrowphaseUs, r.avgPhaseUs.islandUs, r.avgPhaseUs.splitUs,
						 r.avgPhaseUs.solveUs, r.avgPhaseUs.integrateUs, r.avgPhaseUs.warmCacheUs,
						 r.finalManifolds, (unsigned long long)r.digest );
			require( r.digest == chaoticDigest,
					 "All thread counts must produce identical ChaoticDynamicBurst state digest" );
			require( r.minZCm > -250.f, "ChaoticDynamicBurst bodies must not tunnel through floor" );
		}
		std::printf( "\nPeak ChaoticDynamicBurst: %.1f steps/sec (%.3f ms/step, %.2fx over 1T) on %u threads "
					 "(islands=%u, large=%u, manifolds=%u, neonBatches/step=%u)\n",
					 chaoticBest.stepsPerSec, chaoticBest.msPerStep,
					 chaoticSerialSps > 0.0 ? ( chaoticBest.stepsPerSec / chaoticSerialSps ) : 1.0,
					 chaoticBest.threads, chaoticBest.finalIslands, chaoticBest.finalLargeIslands,
					 chaoticBest.finalManifolds, chaoticBest.finalNeonBatchesPerStep );
	}
	return 0;
}
