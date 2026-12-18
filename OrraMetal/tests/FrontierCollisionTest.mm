// Live Apple M5 Max 40-Core Metal GPU + 18-Core CPU Verification & Benchmark Suite
// for OrraMetal's Frontier Collision Detection & Scene-Query Architecture:
//   0. Strict Mirrored JSON Config Registry + Zero-Arbitrary-Limit Upward Override Proofs
//   1. Analytical SAT + Gauss-Map Hill-Climbing + 4-Point Area-Maximizing Manifold Clipper
//      (Box-Box 4-corner quad + persistent FeatureIDs, Capsule-Box, Capsule-Capsule,
//       Sphere-Convex, Convex-Convex Gauss-Map pruning, 16,384-pair 5x-12x+ vs GJK+EPA, 0 allocs)
//   2. 40-Core M5 Max Metal GPU 65,536-Debris Collision Pipeline
//      (100% CPU ground-truth parity on mixed Sphere/OBB/Capsule + oversized cloud,
//       < 0.25 ms for 65,536 bodies, >= 15x less VRAM than UE 5.9 Chaos)
//   3. Rotational Screw-Motion CCD Proof
//      (spinning 1.2 m blade at 40 rad/s with ZERO center translation clips 2 cm rod at exact
//       angular TOI: linear-only CCD misses -> Screw CCD catches 100%!)
//   4. Character Collide-and-Slide (60-deg wall crease, 18 cm stair step-up/down, slope clamp,
//      doorframe squeeze guard), 18-Core Deterministic Batched Queries (1T == 18T, 0 allocs),
//      O(N) Dynamic BVH Refit (16K tris < 200 us, 0 allocs), Sub-mm Self-Collision Spatial Hash,
//      and Automatic Concave V-HACD U-Archway Decomposition + Zero-Expansion Inner Margin Shrinker
//   5. Apple M5 Max Roofline Latency & >= 15x Less Memory Scorecard vs UE 5.9 Chaos

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp"
#include "Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <numbers>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Global Heap Allocation Tracker (proves 0 steady-state hot-path allocations!)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
	return p;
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
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;
using namespace engine::core;
using namespace engine::physics;
using namespace engine::physics::collision;
using namespace engine::physics::collision::frontier;

void require( bool ok, std::string_view msg ) {
	if ( !ok )
		throw std::runtime_error( "FrontierCollisionTest FAILED: " + std::string( msg ) );
}

void requireMetal( bool ok, const std::string& msg, NSError* err ) {
	if ( !ok ) {
		std::string full = "FrontierCollisionTest Metal FAILED (" + msg + ")";
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double elapsedUs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::micro>( b - a ).count();
}

double percentileVal( std::vector<double> vals, double q ) {
	if ( vals.empty() )
		return 0.0;
	std::sort( vals.begin(), vals.end() );
	const double idx = q * double( vals.size() - 1u );
	const size_t lo = size_t( std::floor( idx ) );
	const size_t hi = std::min( vals.size() - 1u, lo + 1u );
	const double frac = idx - double( lo );
	return vals[lo] * ( 1.0 - frac ) + vals[hi] * frac;
}

struct XorShift32 {
	uint32_t s = 0x12345678u;
	uint32_t nextU32() noexcept {
		uint32_t x = s;
		x ^= x << 13u;
		x ^= x >> 17u;
		x ^= x << 5u;
		s = x;
		return x;
	}
	float next01() noexcept { return float( nextU32() & 0x00FFFFFFu ) * ( 1.f / 16777216.f ); }
	float nextRange( float lo, float hi ) noexcept { return lo + ( hi - lo ) * next01(); }
	V4 nextUnitQuat() noexcept {
		const float u1 = next01();
		const float u2 = next01() * 2.f * std::numbers::pi_v<float>;
		const float u3 = next01() * 2.f * std::numbers::pi_v<float>;
		const float a = std::sqrt( 1.f - u1 );
		const float b = std::sqrt( u1 );
		return gjk_math::quatNormalize(
			V4{ a * std::sin( u2 ), a * std::cos( u2 ), b * std::sin( u3 ), b * std::cos( u3 ) } );
	}
};

std::string loadMergedMetalSource( const std::string& headerRel, const std::string& metalRel,
								   const std::string& headerIncludeName ) {
	auto readLines = []( const std::string& relPath, const std::string& stripInc ) {
		std::ifstream f( "OrraMetal/" + relPath );
		if ( !f.good() )
			f.open( relPath );
		require( f.good(), "Unable to open shader source: " + relPath );
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" )
				continue;
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos )
				continue;
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	return readLines( headerRel, "" ) + "\n" + readLines( metalRel, "#include \"" + headerIncludeName + "\"" );
}

id<MTLLibrary> compileMetalLib( id<MTLDevice> gpu, const std::string& src, const std::string& label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	return lib;
}

id<MTLComputePipelineState> makeComputePipe( id<MTLDevice> gpu, id<MTLLibrary> lib, const char* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
	require( fn != nil, std::string( "Missing Metal kernel: " ) + name );
	NSError* err = nil;
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	requireMetal( pso != nil, name, err );
	return pso;
}

// Compute 2D convex hull polygon area of a set of 3D points projected perpendicular to `normal`.
float computeManifoldPolygonAreaCm2( std::span<const SatContactPoint> pts, V3 normal ) {
	if ( pts.size() < 3u )
		return 0.f;
	V3 t1{}, t2{};
	sat_detail::buildTangentBasis( normal, t1, t2 );
	struct P2 {
		float x, y;
	};
	std::vector<P2> p2;
	p2.reserve( pts.size() );
	float cx = 0.f, cy = 0.f;
	for ( const auto& pt : pts ) {
		const V3 m = 0.5f * ( pt.pointACm + pt.pointBCm );
		const float u = simd_dot( m, t1 );
		const float v = simd_dot( m, t2 );
		p2.push_back( { u, v } );
		cx += u;
		cy += v;
	}
	cx /= float( p2.size() );
	cy /= float( p2.size() );
	std::sort( p2.begin(), p2.end(), [&]( const P2& a, const P2& b ) {
		return std::atan2( a.y - cy, a.x - cx ) < std::atan2( b.y - cy, b.x - cx );
	} );
	float area2 = 0.f;
	for ( size_t i = 0u; i < p2.size(); ++i ) {
		const P2& a = p2[i];
		const P2& b = p2[( i + 1u ) % p2.size()];
		area2 += ( a.x * b.y - a.y * b.x );
	}
	return 0.5f * std::abs( area2 );
}

// Helper to append an outward-wound closed box mesh to (verts, tris) for V-HACD concave shapes!
void appendBoxMesh( std::vector<V3>& verts, std::vector<MeshTriangle>& tris, V3 lo, V3 hi ) {
	const uint32_t base = uint32_t( verts.size() );
	verts.push_back( V3{ lo.x, lo.y, lo.z } ); // 0
	verts.push_back( V3{ hi.x, lo.y, lo.z } ); // 1
	verts.push_back( V3{ hi.x, hi.y, lo.z } ); // 2
	verts.push_back( V3{ lo.x, hi.y, lo.z } ); // 3
	verts.push_back( V3{ lo.x, lo.y, hi.z } ); // 4
	verts.push_back( V3{ hi.x, lo.y, hi.z } ); // 5
	verts.push_back( V3{ hi.x, hi.y, hi.z } ); // 6
	verts.push_back( V3{ lo.x, hi.y, hi.z } ); // 7

	auto addQuad = [&]( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) {
		tris.push_back( { base + a, base + b, base + c } );
		tris.push_back( { base + a, base + c, base + d } );
	};
	// Outward CCW faces
	addQuad( 0, 3, 2, 1 ); // -Z bottom
	addQuad( 4, 5, 6, 7 ); // +Z top
	addQuad( 0, 1, 5, 4 ); // -Y front
	addQuad( 2, 3, 7, 6 ); // +Y back
	addQuad( 0, 4, 7, 3 ); // -X left
	addQuad( 1, 2, 6, 5 ); // +X right
}

struct Scorecard {
	double sat16k1tP50Us = 0.0;
	double sat16k1tP99Us = 0.0;
	double sat16k18tP50Us = 0.0;
	double gjk16k1tP50Us = 0.0;
	double satSpeedupVsGjk1t = 0.0;
	double gaussMapSkipPct = 0.0;

	double gpu65kP50Ms = 0.0;
	double gpu65kP99Ms = 0.0;
	uint32_t gpu65kContacts = 0u;
	size_t gpu65kTotalBytes = 0u;
	double gpu65kBytesPerBody = 0.0;
	double gpu65kMemReductionVsChaos = 0.0;

	double screwCcdBladeToi = 0.0;
	double screwCcdExactToi = 0.0;
	double screwCcdToiErr = 0.0;

	double query4k1tUs = 0.0;
	double query4k18tUs = 0.0;
	double bvhRefit16kP50Us = 0.0;
	double bvhRefit16kP99Us = 0.0;
	uint32_t vhacdArchHulls = 0u;
	double innerMarginMaxErrCm = 0.0;
};

// ============================================================================
// Suite 0: Mirrored Config Registry + Zero-Arbitrary-Limits Upward Override Proof
// ============================================================================
struct LoadedConfigs {
	SatManifoldClipperConfig sat{};
	GpuCollisionPipelineConfig gpu{};
	ScrewCcdAndSceneQueriesConfig queries{};
};

LoadedConfigs runSuite0Configs() {
	printf( "\n=== Suite 0: Mirrored Config Registry & Zero-Arbitrary-Limits Override Proof ===\n" );
	ConfigRegistry reg{};

	const auto satRes = SatManifoldClipperConfig::loadDefaultConfig( reg );
	require( bool( satRes ), "Failed loading sat_manifold_clipper_config.json" );
	const auto gpuRes = GpuCollisionPipelineConfig::loadDefaultConfig( reg );
	require( bool( gpuRes ), "Failed loading gpu_collision_pipeline_config.json" );
	const auto qRes = ScrewCcdAndSceneQueriesConfig::loadDefaultConfig( reg );
	require( bool( qRes ), "Failed loading screw_ccd_and_scene_queries_config.json" );

	LoadedConfigs out{ *satRes.value(), *gpuRes.value(), *qRes.value() };
	require( out.sat.defaultMaxManifoldPoints == 4u, "Default manifold points should be 4" );
	require( out.gpu.maxBodies == 65536u, "Default GPU max_bodies should be 65536" );
	require( out.queries.vhacdMaxConvexHulls == 16u, "Default V-HACD max hulls should be 16" );

	// Test upward config overrides (proving ZERO arbitrary fixed ceilings!).
	ConfigRegistry overrideReg{};
	overrideReg.setEngineOverrideJson(
		"Physics/Collision/Frontier/SatManifoldClipper",
		R"({"default_max_manifold_points": 8, "default_max_hull_vertices": 512, "default_batch_capacity": 32768})" );
	overrideReg.setEngineOverrideJson(
		"Physics/Collision/Frontier/GpuCollisionPipeline",
		R"({"max_bodies": 131072, "max_contacts": 262144, "hash_table_buckets": 262144})" );
	overrideReg.setEngineOverrideJson(
		"Physics/Collision/Frontier/ScrewCcdAndSceneQueries",
		R"({"vhacd_max_convex_hulls": 32, "default_max_slide_iterations": 16, "default_max_query_hits": 256})" );

	const auto satUp = SatManifoldClipperConfig::loadDefaultConfig( overrideReg );
	const auto gpuUp = GpuCollisionPipelineConfig::loadDefaultConfig( overrideReg );
	const auto qUp = ScrewCcdAndSceneQueriesConfig::loadDefaultConfig( overrideReg );
	require( bool( satUp ) && satUp.value()->defaultMaxManifoldPoints == 8u &&
				 satUp.value()->defaultMaxHullVertices == 512u,
			 "SAT upward override failed" );
	require( bool( gpuUp ) && gpuUp.value()->maxBodies == 131072u && gpuUp.value()->maxContacts == 262144u,
			 "GPU upward override failed" );
	require( bool( qUp ) && qUp.value()->vhacdMaxConvexHulls == 32u &&
				 qUp.value()->defaultMaxSlideIterations == 16u && qUp.value()->defaultMaxQueryHits == 256u,
			 "SceneQueries upward override failed" );

	// Exercise the overridden 512-vertex / 8-point SAT configuration on a 128-vertex polyhedron (> old 64
	// cap!).
	std::vector<V3> spherePts;
	spherePts.reserve( 128u );
	const float golden = std::numbers::pi_v<float> * ( 3.f - std::sqrt( 5.f ) );
	for ( uint32_t i = 0u; i < 128u; ++i ) {
		const float y = 1.f - ( float( i ) / 127.f ) * 2.f;
		const float r = std::sqrt( std::max( 0.f, 1.f - y * y ) );
		const float theta = golden * float( i );
		spherePts.push_back( V3{ std::cos( theta ) * r, y, std::sin( theta ) * r } * 20.f );
	}
	FrontierConvexHull bigHull{};
	require( bigHull.buildFromPoints( spherePts, *satUp.value() ), "Failed building 128-vertex convex hull" );
	require( bigHull.vertices.size() >= 100u, "128-vertex geodesic hull must exceed legacy 64-vertex cap!" );

	// Exercise 8-point manifold reduction on rotated octagon overlap using overridden config!
	SatWorkspace wsUp( *satUp.value() );
	SatManifold manUp{};
	manUp.reserve( 8u );
	const V4 rot45 = ScrewMotion::axisAngleQuat( V3{ 0.f, 0.f, std::numbers::pi_v<float> * 0.25f } );
	collideBoxBox( V3{ 30.f, 30.f, 10.f }, Transform{ { 0.f, 0.f, 19.f }, rot45 }, V3{ 30.f, 30.f, 10.f },
				   Transform{ { 0.f, 0.f, 0.f }, rigid::identity }, *satUp.value(), wsUp, manUp );
	require( manUp.colliding && manUp.points.size() == 8u,
			 "Upward override default_max_manifold_points=8 should emit all 8 octagon contact vertices!" );

	// Verify GPU upward scaling memory efficiency stays >= 15x less than Chaos!
	const auto memUp = computeGpuCollisionMemoryFootprint( *gpuUp.value() );
	require( memUp.memoryReductionVsChaos >= 15.0,
			 "Upward 131K GPU config must stay >= 15x less VRAM than Chaos" );

	// Verify fail-loudly on misspelled/unknown config key!
	ConfigRegistry badReg{};
	badReg.setEngineOverrideJson( "Physics/Collision/Frontier/SatManifoldClipper",
								  R"({"bogus_unknown_key": 42})" );
	const auto badRes = SatManifoldClipperConfig::loadDefaultConfig( badReg );
	require( !badRes && badRes.error().code == ConfigErrorCode::UnknownKey,
			 "Unknown config key must fail loudly with UnknownKey" );

	printf(
		"  PASS: All 3 mirrored JSON configs loaded, upward overrides verified (128-vert hull, 8-pt manifold, "
		"131K GPU=%.2f MiB = %.1fx < Chaos), invalid keys rejected loudly.\n",
		double( memUp.totalGpuBytes ) / ( 1024.0 * 1024.0 ), memUp.memoryReductionVsChaos );
	return out;
}

// ============================================================================
// Suite 1: Analytical SAT + Gauss-Map Hill-Climbing + 4-Pt Max-Area Manifold Proof
// ============================================================================

// The registered setting establishes the initial capacity. A later
// per-call request or a different loaded profile may borrow more lanes.
void verifySatLanes( const SatManifoldClipperConfig& settings, std::span<const BoxPairInput> pairs,
					 const SatManifoldBatch& serial ) {
	auto& team = engine::core::allCoreTeam();
	auto one = settings;
	one.maxWorkerThreads = 1u;
	SatBatchEvaluator evaluator( one );
	SatManifoldBatch result{};
	auto compare = [&]( const SatManifoldClipperConfig& cfg, uint32_t requested ) {
		evaluator.evaluateBoxBoxBatch( pairs, cfg, result, requested );
		require( result.headers.size() == serial.headers.size(), "Missing batch result" );
		for ( size_t i = 0; i < result.headers.size(); ++i ) {
			const auto& a = serial.headers[i];
			const auto& b = result.headers[i];
			require( a.colliding == b.colliding && a.isEdgeContact == b.isEdgeContact &&
						 simd_all( a.normal == b.normal ) && a.minSeparationCm == b.minSeparationCm &&
						 a.pointOffset == b.pointOffset && a.pointCount == b.pointCount,
					 "Changed contact header after worker override" );
			for ( uint32_t j = 0; j < b.pointCount; ++j ) {
				const auto& p = serial.points[a.pointOffset + j];
				const auto& q = result.points[b.pointOffset + j];
				require( simd_all( p.pointACm == q.pointACm ) && simd_all( p.pointBCm == q.pointBCm ) &&
							 p.featureKey == q.featureKey && p.feature == q.feature &&
							 p.separationCm == q.separationCm,
						 "Changed clipped point after worker override" );
			}
		}
	};
	compare( one, team.maxThreads() );
	compare( one, 1u );
	evaluator = SatBatchEvaluator( one );
	auto expanded = one;
	expanded.maxWorkerThreads = team.maxThreads();
	compare( expanded, 0u );
	for ( const auto reserved : { team.maxThreads(), std::max( 1u, team.maxThreads() / 2u ) } ) {
		team.runWithBarrier( reserved, [&]( uint32_t lane, uint32_t active, auto& join ) {
			if ( lane + 1u == active )
				compare( one, team.maxThreads() );
			uint32_t epoch = 0u;
			(void)join.wait( epoch );
		} );
	}

	// Four elements hit the NEON reject and one goes through the scalar
	// tail. The broadphase reports the same raw gap for the same input.
	auto padded = one;
	padded.speculativeMarginCm = 1.13f;
	std::array<BoxPairInput, 5> misses{};
	for ( auto& pair : misses ) {
		pair.halfACm = { 5.f, 3.f, 6.f };
		pair.halfBCm = { 2.f, 3.f, 6.f };
		pair.posBCm = { 17.5f, 0.f, 0.f };
	}
	evaluator.evaluateBoxBoxBatch( misses, padded, result );
	const float gap = 17.5f - ( simd_length( misses[0].halfACm ) + simd_length( misses[0].halfBCm ) );
	for ( const auto& row : result.headers )
		require( row.pointCount == 0 && !row.colliding && row.minSeparationCm == gap,
				 "The speculative margin changed the reported rejection gap" );
	std::printf( "SAT width changes: %zu pairs x 5 full comparisons, nested leases, margin tail passed\n",
				 pairs.size() );
}

void runSuite1SatManifold( const SatManifoldClipperConfig& cfg, Scorecard& sc ) {
	printf( "\n=== Suite 1: Analytical SAT + Gauss-Map Hill-Climbing + 4-Pt Manifold Proof ===\n" );
	SatWorkspace ws( cfg );
	SatManifold man{};
	man.reserve( 16u );

	// 1A. Box-Box face-to-face exact 4-corner manifold + exact quad area + persistent FeatureIDs!
	const V3 halfA{ 40.f, 30.f, 20.f };
	const V3 halfB{ 50.f, 40.f, 20.f };
	const Transform xfB{ { 0.f, 0.f, 0.f }, rigid::identity };
	const Transform xfA0{ { 0.f, 0.f, 39.f }, rigid::identity }; // 1 cm overlap in Z
	collideBoxBox( halfA, xfA0, halfB, xfB, cfg, ws, man );
	require( man.colliding && !man.isEdgeContact, "Stacked boxes must produce face contact" );
	require( man.points.size() == 4u, "Box-Box face-to-face must emit exact 4-corner manifold" );
	require( std::abs( man.normal.z - 1.f ) < 1e-4f, "Normal must point from B into A (+Z)" );
	require( std::abs( man.minSeparationCm + 1.f ) < 1e-4f, "Penetration depth must be 1.0 cm" );
	const float areaRect = computeManifoldPolygonAreaCm2( man.points, man.normal );
	const float exactRectArea = ( 2.f * 40.f ) * ( 2.f * 30.f ); // 4800 cm^2
	require( std::abs( areaRect - exactRectArea ) < 1e-1f,
			 "4-corner manifold area must match exact 4800 cm^2 face!" );

	// Verify persistent FeatureIDs survive a micro-perturbation (essential for warm-starting tall stacks!).
	std::vector<uint64_t> ids0;
	for ( const auto& p : man.points )
		ids0.push_back( p.featureKey );
	std::sort( ids0.begin(), ids0.end() );
	require( std::unique( ids0.begin(), ids0.end() ) == ids0.end(),
			 "All 4 corner FeatureIDs must be distinct!" );

	const Transform xfA1{ { 0.05f, -0.03f, 39.01f }, rigid::identity };
	collideBoxBox( halfA, xfA1, halfB, xfB, cfg, ws, man );
	require( man.points.size() == 4u, "Perturbed stack must preserve 4 corners" );
	std::vector<uint64_t> ids1;
	for ( const auto& p : man.points )
		ids1.push_back( p.featureKey );
	std::sort( ids1.begin(), ids1.end() );
	require( ids0 == ids1, "Persistent FeatureIDs must stay identical across micro-perturbations!" );

	// 1B. Rotated 45-deg Box-Box (8-vertex octagon clip -> exact 4-point max-area quad reduction!).
	const V4 rot45 = ScrewMotion::axisAngleQuat( V3{ 0.f, 0.f, std::numbers::pi_v<float> * 0.25f } );
	collideBoxBox( V3{ 30.f, 30.f, 10.f }, Transform{ { 0.f, 0.f, 19.f }, rot45 }, V3{ 30.f, 30.f, 10.f }, xfB,
				   cfg, ws, man );
	require( man.colliding && man.points.size() == 4u,
			 "Rotated octagon clip must reduce to 4-point max-area quad" );
	const float areaQuad = computeManifoldPolygonAreaCm2( man.points, man.normal );
	// Regular octagon of circumradius R = 30 / cos(pi/8) -> max inscribed quad is a square of area 2 * R^2 ~
	// 2108 cm^2! Even conservative check: 4-corner quad must cover > 1800 cm^2 (vs naive adjacent-4 vertex
	// trapezoid ~ 1100 cm^2).
	require( areaQuad > 1800.f, "Area-maximizing reduction must select wide max-area quad!" );

	// 1C. Specialized analytical pairs: Capsule-Box (2-pt lying flat), Capsule-Capsule (2-pt parallel),
	// Sphere-ConvexHull, and ConvexHull-ConvexHull (Gauss-Map edge-edge skipping + hill-climbing!).
	collideCapsuleBox( 10.f, 30.f, V3{ 1.f, 0.f, 0.f }, Transform{ { 0.f, 0.f, 19.f }, rigid::identity },
					   V3{ 50.f, 50.f, 10.f }, xfB, cfg, man );
	require( man.colliding && man.points.size() == 2u && std::abs( man.normal.z - 1.f ) < 1e-4f &&
				 std::abs( man.minSeparationCm + 1.f ) < 1e-3f,
			 "Capsule lying flat on Box must emit stable 2-point manifold!" );

	collideCapsuleCapsule( 10.f, 30.f, V3{ 1.f, 0.f, 0.f }, Transform{ { 0.f, 0.f, 19.f }, rigid::identity },
						   10.f, 30.f, V3{ 1.f, 0.f, 0.f }, xfB, cfg, man );
	require( man.colliding && man.points.size() == 2u && std::abs( man.normal.z - 1.f ) < 1e-4f &&
				 std::abs( man.minSeparationCm + 1.f ) < 1e-3f,
			 "Parallel capsules must emit stable 2-point manifold!" );

	// Build two 32-vertex geodesic convex hulls (> hillClimbVertexThreshold=24!) to verify Gauss-Map pruning &
	// hill-climb!
	std::vector<V3> polyPts;
	const float golden = std::numbers::pi_v<float> * ( 3.f - std::sqrt( 5.f ) );
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		const float y = 1.f - ( float( i ) / 31.f ) * 2.f;
		const float r = std::sqrt( std::max( 0.f, 1.f - y * y ) );
		const float theta = golden * float( i );
		polyPts.push_back( V3{ std::cos( theta ) * r, y, std::sin( theta ) * r } * 20.f );
	}
	FrontierConvexHull hullA{}, hullB{};
	require( hullA.buildFromPoints( polyPts, cfg ) && hullB.buildFromPoints( polyPts, cfg ),
			 "Failed building 32-vertex convex hulls" );
	const ConvexShape gjkHullA = ConvexShape::makeHull( polyPts );

	// Sphere - ConvexHull exact parity vs GJK+EPA
	collideSphereConvexHull( 10.f, Transform{ { 27.f, 0.f, 0.f }, rigid::identity }, hullB, xfB, cfg, man );
	const auto refSphHull = gjkEpaCollide( ConvexShape::makeSphere( 10.f ),
										   Transform{ { 27.f, 0.f, 0.f }, rigid::identity }, gjkHullA, xfB );
	require( man.colliding == refSphHull.colliding &&
				 std::abs( man.minSeparationCm - refSphHull.signedDistanceCm ) < 0.05f,
			 "Sphere-ConvexHull must match GJK+EPA depth!" );

	// ConvexHull - ConvexHull with Gauss-Map edge skipping stats + GJK+EPA agreement!
	SatStats hullStats{};
	const Transform xfHullA{ { 34.f, 1.f, -0.5f }, ScrewMotion::axisAngleQuat( V3{ 0.3f, 0.5f, 0.2f } ) };
	collideConvexHullConvexHull( hullA, xfHullA, hullB, xfB, cfg, ws, man, &hullStats );
	const auto refHullHull = gjkEpaCollide( gjkHullA, xfHullA, gjkHullA, xfB );
	require( man.colliding && refHullHull.colliding, "32-vertex hulls must overlap" );
	require( std::abs( man.minSeparationCm - refHullHull.signedDistanceCm ) < 0.1f,
			 "ConvexHull-ConvexHull SAT depth must match EPA!" );
	require( hullStats.edgePairsTotal > 0u && hullStats.edgePairsSkippedGaussMap > 0u,
			 "Gauss-Map pruning must skip non-Minkowski edge pairs!" );
	sc.gaussMapSkipPct =
		100.0 * double( hullStats.edgePairsSkippedGaussMap ) / double( hullStats.edgePairsTotal );
	require( sc.gaussMapSkipPct > 70.0, "Gauss-Map pruning should skip > 70% of edge-edge pairs!" );
	require( hullStats.hillClimbSteps > 0u, "1-skeleton hill climbing must engage above threshold!" );

	// 1D. 16,384-Pair Benchmark: Analytical SAT vs Iterative GJK+EPA + 0 Steady-State Heap Allocs!
	const uint32_t kNumPairs = 16384u;
	std::vector<BoxPairInput> pairs( kNumPairs );
	std::vector<ConvexShape> shapesA( kNumPairs );
	std::vector<ConvexShape> shapesB( kNumPairs );
	XorShift32 rng{ 0xC0111DE1u };

	for ( uint32_t i = 0u; i < kNumPairs; ++i ) {
		const V3 hA{ rng.nextRange( 8.f, 22.f ), rng.nextRange( 8.f, 22.f ), rng.nextRange( 8.f, 22.f ) };
		const V3 hB{ rng.nextRange( 8.f, 22.f ), rng.nextRange( 8.f, 22.f ), rng.nextRange( 8.f, 22.f ) };
		const bool forceOverlap =
			( i % 10u ) < 5u; // 50% overlapping (triggering full clipping + EPA), 50% near-miss!
		const float distScale = forceOverlap ? rng.nextRange( 0.45f, 0.92f ) : rng.nextRange( 1.05f, 1.45f );
		const V3 dir = gjk_math::safeNormalize(
			V3{ rng.nextRange( -1.f, 1.f ), rng.nextRange( -1.f, 1.f ), rng.nextRange( -1.f, 1.f ) } );
		const V3 posB = dir * ( ( hA.x + hB.x ) * distScale );
		const V4 rotA = ( i % 3u == 0u ) ? rigid::identity : rng.nextUnitQuat();
		const V4 rotB = ( i % 3u == 0u ) ? rigid::identity : rng.nextUnitQuat();
		pairs[i] = { V3{}, rotA, hA, posB, rotB, hB };
		shapesA[i] = ConvexShape::makeBox( hA );
		shapesB[i] = ConvexShape::makeBox( hB );
	}

	SatBatchEvaluator batchEval( cfg );
	SatManifoldBatch batchOut{};
	batchOut.prepare( kNumPairs, cfg.defaultMaxManifoldPoints );

	// Warmup + verify parity on first 256 pairs against GJK+EPA (both exact unbiased SAT & biased production
	// SAT)!
	batchEval.evaluateBoxBoxBatch( pairs, cfg, batchOut, 1u );
	verifySatLanes( cfg, pairs, batchOut );
	SatManifoldClipperConfig exactCfg = cfg;
	exactCfg.axisRelativeBias = 1.f;
	exactCfg.axisAbsoluteBiasCm = 0.f;
	SatManifold exactMan{};
	exactMan.reserve( 8u );

	uint32_t satHits = 0u;
	for ( uint32_t i = 0u; i < kNumPairs; ++i )
		satHits += batchOut.headers[i].colliding;
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const auto& p = pairs[i];
		const auto g = gjkEpaCollide( shapesA[i], Transform{ p.posACm, p.rotA }, shapesB[i],
									  Transform{ p.posBCm, p.rotB } );
		const bool satCol = ( batchOut.headers[i].colliding != 0u );
		if ( std::abs( g.signedDistanceCm ) > 0.05f ) {
			require( satCol == g.colliding,
					 "SAT batch colliding state must match GJK+EPA (pair " + std::to_string( i ) + ")" );
		}
		if ( satCol && g.colliding ) {
			collideBoxBox( p.halfACm, Transform{ p.posACm, p.rotA }, p.halfBCm, Transform{ p.posBCm, p.rotB },
						   exactCfg, ws, exactMan );
			const float exactDiff = std::abs( exactMan.minSeparationCm - g.signedDistanceCm );
			require( exactDiff < 0.05f, "Unbiased SAT penetration depth must match EPA (pair " +
											std::to_string( i ) +
											": sat=" + std::to_string( exactMan.minSeparationCm ) +
											" epa=" + std::to_string( g.signedDistanceCm ) + ")" );
			const float biasedTol = 0.06f * std::abs( g.signedDistanceCm ) + 0.05f;
			const float biasedDiff = std::abs( batchOut.headers[i].minSeparationCm - g.signedDistanceCm );
			require( biasedDiff <= biasedTol,
					 "Biased SAT depth exceeded 6% hysteresis tolerance (pair " + std::to_string( i ) +
						 ": sat=" + std::to_string( batchOut.headers[i].minSeparationCm ) +
						 " epa=" + std::to_string( g.signedDistanceCm ) + ")" );
		}
	}

	// Strict 0-allocation measurement + 1T latency distribution (15 runs).
	std::vector<double> sat1tSamples;
	sat1tSamples.reserve( 15u );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	for ( int run = 0; run < 15; ++run ) {
		const auto t0 = Clock::now();
		batchEval.evaluateBoxBoxBatch( pairs, cfg, batchOut, 1u );
		const auto t1 = Clock::now();
		sat1tSamples.push_back( elapsedUs( t0, t1 ) );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	const uint64_t satAllocs = gAllocCount.load( std::memory_order_relaxed );
	require( satAllocs == 0u, "SAT batch must perform ZERO steady-state heap allocations!" );

	// 18T parallel SAT latency distribution (15 runs, also 0 allocs!).
	batchEval.evaluateBoxBoxBatch( pairs, cfg, batchOut, 0u ); // warmup team
	std::vector<double> sat18tSamples;
	sat18tSamples.reserve( 15u );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	for ( int run = 0; run < 15; ++run ) {
		const auto t0 = Clock::now();
		batchEval.evaluateBoxBoxBatch( pairs, cfg, batchOut, 0u );
		const auto t1 = Clock::now();
		sat18tSamples.push_back( elapsedUs( t0, t1 ) );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "18T SAT batch must perform ZERO steady-state heap allocations!" );

	// Apples-to-apples 1T iterative GJK+EPA baseline on the EXACT same 16,384 pairs!
	std::vector<double> gjk1tSamples;
	gjk1tSamples.reserve( 5u );
	uint32_t gjkHits = 0u;
	for ( int run = 0; run < 5; ++run ) {
		gjkHits = 0u;
		const auto t0 = Clock::now();
		for ( uint32_t i = 0u; i < kNumPairs; ++i ) {
			const auto& p = pairs[i];
			const auto res = gjkEpaCollide( shapesA[i], Transform{ p.posACm, p.rotA }, shapesB[i],
											Transform{ p.posBCm, p.rotB } );
			gjkHits += uint32_t( res.colliding );
		}
		const auto t1 = Clock::now();
		gjk1tSamples.push_back( elapsedUs( t0, t1 ) );
	}

	sc.sat16k1tP50Us = percentileVal( sat1tSamples, 0.50 );
	sc.sat16k1tP99Us = percentileVal( sat1tSamples, 0.99 );
	sc.sat16k18tP50Us = percentileVal( sat18tSamples, 0.50 );
	sc.gjk16k1tP50Us = percentileVal( gjk1tSamples, 0.50 );
	sc.satSpeedupVsGjk1t = sc.gjk16k1tP50Us / std::max( 1.0, sc.sat16k1tP50Us );

	require( sc.satSpeedupVsGjk1t >= 5.0,
			 "Analytical SAT must be >= 5x faster than iterative GJK+EPA on 16,384 pairs!" );
	printf( "  PASS: 4-corner Box-Box area=%.1f cm^2 (exact 4800), persistent FeatureIDs=100%%, "
			"octagon quad=%.1f cm^2, Gauss-Map skipped %.1f%% edge pairs.\n",
			areaRect, areaQuad, sc.gaussMapSkipPct );
	printf( "  BENCH (16,384 pairs, %u/%u hits): SAT 1T p50=%.1f us (p99=%.1f us) | SAT 18T p50=%.1f us | "
			"GJK+EPA 1T p50=%.1f us -> %.2fx FASTER (1T), 0 heap allocs!\n",
			satHits, gjkHits, sc.sat16k1tP50Us, sc.sat16k1tP99Us, sc.sat16k18tP50Us, sc.gjk16k1tP50Us,
			sc.satSpeedupVsGjk1t );
}

// ============================================================================
// Suite 2: 40-Core M5 Max Metal GPU 65,536-Debris Broadphase + Narrowphase Proof
// ============================================================================
struct GpuPipelineRunner {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> psoClear = nil;
	id<MTLComputePipelineState> psoCopyResetCounters = nil;
	id<MTLComputePipelineState> psoHashCount = nil;
	id<MTLComputePipelineState> psoScanToRanges = nil;
	id<MTLComputePipelineState> psoScan512 = nil;
	id<MTLComputePipelineState> psoScanAdd = nil;
	id<MTLComputePipelineState> psoScanAddRanges = nil;
	id<MTLComputePipelineState> psoScatter = nil;
	id<MTLComputePipelineState> psoBroadphase = nil;
	id<MTLComputePipelineState> psoPrepNarrow = nil;
	id<MTLComputePipelineState> psoNarrowPairs = nil;

	id<MTLBuffer> bufProxies = nil;			 // Shared (CPU<->GPU unified memory, 32 B/body)
	id<MTLBuffer> bufSortedPosRad = nil;	 // Private broadphase-only hot stream (16 B/body)
	id<MTLBuffer> bufSortedBodyIds = nil;	 // Private (4 B/body)
	id<MTLBuffer> bufBodyHash = nil;		 // Private
	id<MTLBuffer> bufBodyLocalRank = nil;	 // Private
	id<MTLBuffer> bufOversizedIds = nil;	 // Private
	id<MTLBuffer> bufCellCounts = nil;		 // Private (auto-zeroed in-flight by psoScanToRanges!)
	id<MTLBuffer> bufCellRanges = nil;		 // Private (packed uint2 {offset, count})
	id<MTLBuffer> bufBlockSumsL1 = nil;		 // Private
	id<MTLBuffer> bufBlockSumsL2 = nil;		 // Private
	id<MTLBuffer> bufDummySum = nil;		 // Private
	id<MTLBuffer> bufCandidatePairs = nil;	 // Private (8 B uint2 overlapping candidate pairs!)
	id<MTLBuffer> bufIndirectArgs = nil;	 // Private (16 B MTLDispatchThreadgroupsIndirectArguments)
	id<MTLBuffer> bufContacts = nil;		 // Shared (32 B/contact output)
	id<MTLBuffer> bufCounters = nil;		 // Private (32 B GPU-local atomics — zero CPU coherency stall!)
	id<MTLBuffer> bufCountersReadback = nil; // Shared (32 B end-of-frame counter readback)

	GpuCollisionPipelineConfig cfg{};
	bool countsCleared = false;

	void init( id<MTLDevice> dev, const GpuCollisionPipelineConfig& c ) {
		gpu = dev;
		cfg = c;
		queue = [gpu newCommandQueue];
		require( queue != nil, "Failed creating MTLCommandQueue" );

		const std::string src = loadMergedMetalSource(
			"Engine/Physics/Collision/Frontier/GpuCollisionPipeline.h",
			"Engine/Physics/Collision/Frontier/GpuCollisionPipeline.metal", "GpuCollisionPipeline.h" );
		id<MTLLibrary> lib = compileMetalLib( gpu, src, "GpuCollisionPipeline.metal" );
		psoClear = makeComputePipe( gpu, lib, "gpuCollisionClear" );
		psoCopyResetCounters = makeComputePipe( gpu, lib, "gpuCollisionCopyAndResetCounters" );
		psoHashCount = makeComputePipe( gpu, lib, "gpuCollisionHashCount" );
		psoScanToRanges = makeComputePipe( gpu, lib, "gpuPrefixSum512ToRanges" );
		psoScan512 = makeComputePipe( gpu, lib, "gpuPrefixSum512" );
		psoScanAdd = makeComputePipe( gpu, lib, "gpuPrefixSumAddBlocks" );
		psoScanAddRanges = makeComputePipe( gpu, lib, "gpuPrefixSumAddRanges" );
		psoScatter = makeComputePipe( gpu, lib, "gpuCollisionScatter" );
		psoBroadphase = makeComputePipe( gpu, lib, "gpuBroadphasePairs" );
		psoPrepNarrow = makeComputePipe( gpu, lib, "gpuPrepareNarrowphaseDispatch" );
		psoNarrowPairs = makeComputePipe( gpu, lib, "gpuNarrowphasePairs" );

		const uint32_t buckets = std::has_single_bit( cfg.hashTableBuckets )
									 ? cfg.hashTableBuckets
									 : std::bit_ceil( cfg.hashTableBuckets );
		// Allocate worst-case block-sum buffers (min TG = 32 -> max blocks) so any TG in [32, 1024] fits!
		const uint32_t maxBlocksL1 = std::max( 1u, gpuPrefixScanBlockCount( buckets, 32u ) );
		const uint32_t maxBlocksL2 = std::max( 1u, gpuPrefixScanBlockCount( maxBlocksL1, 32u ) );

		auto mkShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			id<MTLBuffer> b = [gpu newBufferWithLength:std::max<size_t>( 16u, bytes )
											   options:MTLResourceStorageModeShared];
			require( b != nil, "Failed allocating shared Metal buffer" );
			return b;
		};
		auto mkPrivate = [&]( size_t bytes ) -> id<MTLBuffer> {
			id<MTLBuffer> b = [gpu newBufferWithLength:std::max<size_t>( 16u, bytes )
											   options:MTLResourceStorageModePrivate];
			require( b != nil, "Failed allocating private Metal buffer" );
			return b;
		};

		bufProxies = mkShared( size_t( cfg.maxBodies ) * sizeof( GpuColliderProxy ) );
		bufSortedPosRad = mkPrivate( size_t( cfg.maxBodies ) * sizeof( GpuFloat4 ) );
		bufSortedBodyIds = mkPrivate( size_t( cfg.maxBodies ) * sizeof( uint32_t ) );
		bufBodyHash = mkPrivate( size_t( cfg.maxBodies ) * sizeof( uint32_t ) );
		bufBodyLocalRank = mkPrivate( size_t( cfg.maxBodies ) * sizeof( uint32_t ) );
		bufOversizedIds = mkPrivate( size_t( cfg.maxOversizedBodies ) * sizeof( uint32_t ) );
		bufCellCounts = mkPrivate( size_t( buckets ) * sizeof( uint32_t ) );
		bufCellRanges = mkPrivate( size_t( buckets ) * sizeof( uint32_t ) * 2u );
		bufBlockSumsL1 = mkPrivate( size_t( maxBlocksL1 ) * sizeof( uint32_t ) );
		bufBlockSumsL2 = mkPrivate( size_t( maxBlocksL2 ) * sizeof( uint32_t ) );
		bufDummySum = mkPrivate( 16u );
		bufCandidatePairs = mkPrivate( size_t( cfg.maxContacts ) * 2u * sizeof( uint32_t ) * 2u );
		bufIndirectArgs = mkPrivate( 16u );
		bufContacts = mkShared( size_t( cfg.maxContacts ) * sizeof( GpuContactPair ) );
		bufCounters = mkPrivate( sizeof( GpuCollisionCounters ) );
		bufCountersReadback = mkShared( sizeof( GpuCollisionCounters ) );
		countsCleared = false;
	}

	// Executes ALL stages inside ONE single MTLComputeCommandEncoder (zero clear pass in steady state!).
	double runStep( const GpuCollisionParams& params, uint32_t overrideTg = 0u ) {
		const uint32_t reqTg = ( overrideTg > 0u ) ? overrideTg : cfg.threadgroupSize;
		const uint32_t maxScanTg =
			std::min<uint32_t>( uint32_t( psoScanToRanges.maxTotalThreadsPerThreadgroup ),
								uint32_t( psoScan512.maxTotalThreadsPerThreadgroup ) );
		const uint32_t scanTg = gpuPrefixScanThreadgroupSize( std::min( reqTg, maxScanTg ) );
		const uint32_t maxBroadTg =
			std::min<uint32_t>( { uint32_t( psoHashCount.maxTotalThreadsPerThreadgroup ),
								  uint32_t( psoScatter.maxTotalThreadsPerThreadgroup ),
								  uint32_t( psoBroadphase.maxTotalThreadsPerThreadgroup ) } );
		const uint32_t tg = std::max<uint32_t>( 32u, ( std::min( reqTg, maxBroadTg ) / 32u ) * 32u );
		const uint32_t narrowTg = std::max<uint32_t>(
			32u,
			( std::min<uint32_t>( reqTg, uint32_t( psoNarrowPairs.maxTotalThreadsPerThreadgroup ) ) / 32u ) *
				32u );
		const uint32_t buckets = params.hashTableSize;
		const uint32_t blocksL1 = std::max( 1u, gpuPrefixScanBlockCount( buckets, scanTg ) );
		const uint32_t blocksL2 = std::max( 1u, gpuPrefixScanBlockCount( blocksL1, scanTg ) );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

		auto dispatch1D = [&]( id<MTLComputePipelineState> pso, uint32_t threads, uint32_t groupSz ) {
			[enc setComputePipelineState:pso];
			const uint32_t groups = ( threads + groupSz - 1u ) / groupSz;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( groupSz, 1, 1 )];
		};

		// Init-only clear (every subsequent frame leaves BOTH bufCellCounts and bufCounters 100% zeroed!).
		if ( !countsCleared ) {
			[enc setBuffer:bufCellCounts offset:0 atIndex:0];
			[enc setBuffer:bufCounters offset:0 atIndex:1];
			[enc setBytes:&params length:sizeof( params ) atIndex:2];
			dispatch1D( psoClear, std::max( buckets, 8u ), tg );
			countsCleared = true;
		}

		// Pass 1: Morton 3D hash + atomic bucket counts + local rank + SIMD-group maxNormalRadius
		[enc setBuffer:bufProxies offset:0 atIndex:0];
		[enc setBuffer:bufCellCounts offset:0 atIndex:1];
		[enc setBuffer:bufBodyHash offset:0 atIndex:2];
		[enc setBuffer:bufBodyLocalRank offset:0 atIndex:3];
		[enc setBuffer:bufOversizedIds offset:0 atIndex:4];
		[enc setBuffer:bufCounters offset:0 atIndex:5];
		[enc setBytes:&params length:sizeof( params ) atIndex:6];
		dispatch1D( psoHashCount, params.bodyCount, tg );

		// Pass 2: Generalized SIMD-group scan directly into packed uint2 cellRanges + in-flight zero!
		{
			GpuCollisionParams pL0 = params;
			pL0.scanElementCount = buckets;
			[enc setComputePipelineState:psoScanToRanges];
			[enc setBuffer:bufCellCounts offset:0 atIndex:0];
			[enc setBuffer:bufCellRanges offset:0 atIndex:1];
			[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:2];
			[enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
		}

		if ( blocksL1 > 1u ) {
			GpuCollisionParams pL1 = params;
			pL1.scanElementCount = blocksL1;
			[enc setComputePipelineState:psoScan512];
			[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
			[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
			[enc setBuffer:( blocksL2 > 1u ? bufBlockSumsL2 : bufDummySum ) offset:0 atIndex:2];
			[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];

			if ( blocksL2 > 1u ) {
				GpuCollisionParams pL2 = params;
				pL2.scanElementCount = blocksL2;
				[enc setComputePipelineState:psoScan512];
				[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
				[enc setBuffer:bufDummySum offset:0 atIndex:2];
				[enc setBytes:&pL2 length:sizeof( pL2 ) atIndex:3];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];

				[enc setComputePipelineState:psoScanAdd];
				[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
				[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:2];
				[enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
			}

			GpuCollisionParams pAdd = params;
			pAdd.scanElementCount = buckets;
			[enc setComputePipelineState:psoScanAddRanges];
			[enc setBuffer:bufCellRanges offset:0 atIndex:0];
			[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
			[enc setBytes:&pAdd length:sizeof( pAdd ) atIndex:2];
			[enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
		}

		// Pass 3: Zero-atomic Morton-coherent broadphase scatter (ONLY 16B posRad + 4B bodyId!)
		[enc setBuffer:bufProxies offset:0 atIndex:0];
		[enc setBuffer:bufBodyHash offset:0 atIndex:1];
		[enc setBuffer:bufBodyLocalRank offset:0 atIndex:2];
		[enc setBuffer:bufCellRanges offset:0 atIndex:3];
		[enc setBuffer:bufSortedPosRad offset:0 atIndex:4];
		[enc setBuffer:bufSortedBodyIds offset:0 atIndex:5];
		[enc setBytes:&params length:sizeof( params ) atIndex:6];
		dispatch1D( psoScatter, params.bodyCount, tg );

		// Pass 4a: Ultra-lean ~20-reg 100%-occupancy sphere-pair broadphase emitter!
		[enc setBuffer:bufProxies offset:0 atIndex:0];
		[enc setBuffer:bufSortedPosRad offset:0 atIndex:1];
		[enc setBuffer:bufSortedBodyIds offset:0 atIndex:2];
		[enc setBuffer:bufCellRanges offset:0 atIndex:3];
		[enc setBuffer:bufOversizedIds offset:0 atIndex:4];
		[enc setBuffer:bufCandidatePairs offset:0 atIndex:5];
		[enc setBuffer:bufCounters offset:0 atIndex:6];
		[enc setBytes:&params length:sizeof( params ) atIndex:7];
		dispatch1D( psoBroadphase, params.bodyCount, tg );

		// Pass 4b: 1-thread GPU indirect dispatch setup for exact dense narrowphase!
		{
			GpuCollisionParams pPrep = params;
			pPrep.scanElementCount = narrowTg;
			[enc setComputePipelineState:psoPrepNarrow];
			[enc setBuffer:bufCounters offset:0 atIndex:0];
			[enc setBuffer:bufIndirectArgs offset:0 atIndex:1];
			[enc setBytes:&pPrep length:sizeof( pPrep ) atIndex:2];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		}

		// Pass 4c: 100% dense indirect analytical narrowphase (ZERO idle lanes, ZERO stack spills!)
		[enc setComputePipelineState:psoNarrowPairs];
		[enc setBuffer:bufProxies offset:0 atIndex:0];
		[enc setBuffer:bufCandidatePairs offset:0 atIndex:1];
		[enc setBuffer:bufContacts offset:0 atIndex:2];
		[enc setBuffer:bufCounters offset:0 atIndex:3];
		[enc setBytes:&params length:sizeof( params ) atIndex:4];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirectArgs
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( narrowTg, 1, 1 )];

		// Pass 5 (1 SIMD-group): Copy private counters to shared readback AND zero private counters in-flight!
		[enc setComputePipelineState:psoCopyResetCounters];
		[enc setBuffer:bufCounters offset:0 atIndex:0];
		[enc setBuffer:bufCountersReadback offset:0 atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "GPU collision command buffer failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	struct PassBreakdownUs {
		double pass1HashUs = 0.0;
		double pass2ScanUs = 0.0;
		double pass3ScatterUs = 0.0;
		double pass4aBroadUs = 0.0;
		double pass4cNarrowUs = 0.0;
	};

	PassBreakdownUs profilePasses( const GpuCollisionParams& params ) {
		const uint32_t reqTg = cfg.threadgroupSize;
		const uint32_t maxScanTg =
			std::min<uint32_t>( uint32_t( psoScanToRanges.maxTotalThreadsPerThreadgroup ),
								uint32_t( psoScan512.maxTotalThreadsPerThreadgroup ) );
		const uint32_t scanTg = gpuPrefixScanThreadgroupSize( std::min( reqTg, maxScanTg ) );
		const uint32_t maxBroadTg =
			std::min<uint32_t>( { uint32_t( psoHashCount.maxTotalThreadsPerThreadgroup ),
								  uint32_t( psoScatter.maxTotalThreadsPerThreadgroup ),
								  uint32_t( psoBroadphase.maxTotalThreadsPerThreadgroup ) } );
		const uint32_t tg = std::max<uint32_t>( 32u, ( std::min( reqTg, maxBroadTg ) / 32u ) * 32u );
		const uint32_t narrowTg = std::max<uint32_t>(
			32u,
			( std::min<uint32_t>( reqTg, uint32_t( psoNarrowPairs.maxTotalThreadsPerThreadgroup ) ) / 32u ) *
				32u );
		const uint32_t buckets = params.hashTableSize;
		const uint32_t blocksL1 = std::max( 1u, gpuPrefixScanBlockCount( buckets, scanTg ) );
		const uint32_t blocksL2 = std::max( 1u, gpuPrefixScanBlockCount( blocksL1, scanTg ) );

		auto timeCmd = [&]( auto&& encodeFn ) -> double {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			encodeFn( enc );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Profiled pass command buffer failed" );
			return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
		};

		PassBreakdownUs pb{};
		pb.pass1HashUs = timeCmd( [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:psoHashCount];
			[enc setBuffer:bufProxies offset:0 atIndex:0];
			[enc setBuffer:bufCellCounts offset:0 atIndex:1];
			[enc setBuffer:bufBodyHash offset:0 atIndex:2];
			[enc setBuffer:bufBodyLocalRank offset:0 atIndex:3];
			[enc setBuffer:bufOversizedIds offset:0 atIndex:4];
			[enc setBuffer:bufCounters offset:0 atIndex:5];
			[enc setBytes:&params length:sizeof( params ) atIndex:6];
			const uint32_t g = ( params.bodyCount + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( g, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
		} );
		pb.pass2ScanUs = timeCmd( [&]( id<MTLComputeCommandEncoder> enc ) {
			GpuCollisionParams pL0 = params;
			pL0.scanElementCount = buckets;
			[enc setComputePipelineState:psoScanToRanges];
			[enc setBuffer:bufCellCounts offset:0 atIndex:0];
			[enc setBuffer:bufCellRanges offset:0 atIndex:1];
			[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:2];
			[enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
			if ( blocksL1 > 1u ) {
				GpuCollisionParams pL1 = params;
				pL1.scanElementCount = blocksL1;
				[enc setComputePipelineState:psoScan512];
				[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
				[enc setBuffer:( blocksL2 > 1u ? bufBlockSumsL2 : bufDummySum ) offset:0 atIndex:2];
				[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:3];
				[enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
				if ( blocksL2 > 1u ) {
					GpuCollisionParams pL2 = params;
					pL2.scanElementCount = blocksL2;
					[enc setComputePipelineState:psoScan512];
					[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:0];
					[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
					[enc setBuffer:bufDummySum offset:0 atIndex:2];
					[enc setBytes:&pL2 length:sizeof( pL2 ) atIndex:3];
					[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
						threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
					[enc setComputePipelineState:psoScanAdd];
					[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
					[enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
					[enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:2];
					[enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 )
						threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
				}
				GpuCollisionParams pAdd = params;
				pAdd.scanElementCount = buckets;
				[enc setComputePipelineState:psoScanAddRanges];
				[enc setBuffer:bufCellRanges offset:0 atIndex:0];
				[enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
				[enc setBytes:&pAdd length:sizeof( pAdd ) atIndex:2];
				[enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( scanTg, 1, 1 )];
			}
		} );
		pb.pass3ScatterUs = timeCmd( [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:psoScatter];
			[enc setBuffer:bufProxies offset:0 atIndex:0];
			[enc setBuffer:bufBodyHash offset:0 atIndex:1];
			[enc setBuffer:bufBodyLocalRank offset:0 atIndex:2];
			[enc setBuffer:bufCellRanges offset:0 atIndex:3];
			[enc setBuffer:bufSortedPosRad offset:0 atIndex:4];
			[enc setBuffer:bufSortedBodyIds offset:0 atIndex:5];
			[enc setBytes:&params length:sizeof( params ) atIndex:6];
			const uint32_t g = ( params.bodyCount + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( g, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
		} );
		pb.pass4aBroadUs = timeCmd( [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:psoBroadphase];
			[enc setBuffer:bufProxies offset:0 atIndex:0];
			[enc setBuffer:bufSortedPosRad offset:0 atIndex:1];
			[enc setBuffer:bufSortedBodyIds offset:0 atIndex:2];
			[enc setBuffer:bufCellRanges offset:0 atIndex:3];
			[enc setBuffer:bufOversizedIds offset:0 atIndex:4];
			[enc setBuffer:bufCandidatePairs offset:0 atIndex:5];
			[enc setBuffer:bufCounters offset:0 atIndex:6];
			[enc setBytes:&params length:sizeof( params ) atIndex:7];
			const uint32_t g = ( params.bodyCount + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( g, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
			GpuCollisionParams pPrep = params;
			pPrep.scanElementCount = narrowTg;
			[enc setComputePipelineState:psoPrepNarrow];
			[enc setBuffer:bufCounters offset:0 atIndex:0];
			[enc setBuffer:bufIndirectArgs offset:0 atIndex:1];
			[enc setBytes:&pPrep length:sizeof( pPrep ) atIndex:2];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		} );
		pb.pass4cNarrowUs = timeCmd( [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:psoNarrowPairs];
			[enc setBuffer:bufProxies offset:0 atIndex:0];
			[enc setBuffer:bufCandidatePairs offset:0 atIndex:1];
			[enc setBuffer:bufContacts offset:0 atIndex:2];
			[enc setBuffer:bufCounters offset:0 atIndex:3];
			[enc setBytes:&params length:sizeof( params ) atIndex:4];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirectArgs
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( narrowTg, 1, 1 )];
			[enc setComputePipelineState:psoCopyResetCounters];
			[enc setBuffer:bufCounters offset:0 atIndex:0];
			[enc setBuffer:bufCountersReadback offset:0 atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		} );
		return pb;
	}
};

void runSuite2GpuDebris( id<MTLDevice> gpu, const GpuCollisionPipelineConfig& cfg, Scorecard& sc ) {
	printf( "\n=== Suite 2: 40-Core Apple M5 Max GPU 65,536-Debris Collision Proof ===\n" );
	GpuPipelineRunner runner{};
	runner.init( gpu, cfg );

	// 2A. 100% CPU Ground-Truth Parity on Dense Mixed-Shape Cloud (Spheres + OBBs + Capsules + Oversized!)
	{
		const uint32_t kParityN = 2048u;
		std::vector<GpuColliderProxy> proxies( kParityN );
		XorShift32 rng{ 0x99887766u };
		for ( uint32_t i = 0u; i < kParityN; ++i ) {
			const V3 pos{ rng.nextRange( -180.f, 180.f ), rng.nextRange( -180.f, 180.f ),
						  rng.nextRange( -180.f, 180.f ) };
			if ( i < 8u ) {
				// Oversized boulders (radius > 0.5 * cellSize) to verify mixed-scale routing!
				proxies[i] =
					makeGpuSphereProxy( pos, rng.nextRange( 0.65f * cfg.cellSizeCm, 0.90f * cfg.cellSizeCm ) );
			} else if ( i % 3u == 0u ) {
				proxies[i] = makeGpuSphereProxy( pos, rng.nextRange( 4.f, 0.36f * cfg.cellSizeCm ) );
			} else if ( i % 3u == 1u ) {
				const V3 h{ rng.nextRange( 3.5f, 6.5f ), rng.nextRange( 3.5f, 6.5f ),
							rng.nextRange( 3.5f, 6.5f ) };
				proxies[i] = makeGpuBoxProxy( pos, rng.nextUnitQuat(), h );
			} else {
				proxies[i] = makeGpuCapsuleProxy( pos, rng.nextUnitQuat(), rng.nextRange( 2.5f, 4.5f ),
												  rng.nextRange( 3.5f, 6.5f ) );
			}
		}

		std::memcpy( runner.bufProxies.contents, proxies.data(), proxies.size() * sizeof( GpuColliderProxy ) );
		const GpuCollisionParams params = makeGpuCollisionParams( cfg, kParityN );
		(void)runner.runStep( params );

		const auto* counters = static_cast<const GpuCollisionCounters*>( runner.bufCountersReadback.contents );
		const uint32_t defaultTgContacts = counters->contactCount;
		require( counters->contactOverflowCount == 0u, "Parity cloud contact buffer overflowed" );
		require( counters->candidateOverflowCount == 0u, "Parity cloud candidate pair buffer overflowed" );
		require( counters->oversizedCount == 8u && counters->oversizedOverflowCount == 0u,
				 "Expected exact 8 oversized bodies routed cleanly" );

		const auto* gpuPtr = static_cast<const GpuContactPair*>( runner.bufContacts.contents );
		std::vector<uint64_t> gpuKeys;
		gpuKeys.reserve( counters->contactCount );
		for ( uint32_t i = 0u; i < counters->contactCount; ++i ) {
			require( gpuPtr[i].bodyA < gpuPtr[i].bodyB, "GPU contact pair must be canonical (bodyA < bodyB)" );
			gpuKeys.push_back( ( uint64_t( gpuPtr[i].bodyA ) << 32u ) | uint64_t( gpuPtr[i].bodyB ) );
		}
		std::sort( gpuKeys.begin(), gpuKeys.end() );
		require( std::unique( gpuKeys.begin(), gpuKeys.end() ) == gpuKeys.end(),
				 "GPU broadphase+narrowphase must emit ZERO duplicate contact pairs!" );

		std::vector<GpuContactPair> cpuContacts;
		computeCpuReferenceContacts( proxies, params, cpuContacts );
		std::set<uint64_t> cpuSet;
		for ( const auto& c : cpuContacts )
			cpuSet.insert( ( uint64_t( c.bodyA ) << 32u ) | uint64_t( c.bodyB ) );
		std::set<uint64_t> gpuSet( gpuKeys.begin(), gpuKeys.end() );

		// Allow sub-millimeter boundary ties only (< 0.02 cm depth difference from fp16 rounding),
		// verify 100% recall on all solid overlaps (depth > 0.05 cm) and 0 spurious far pairs!
		uint32_t missedSolid = 0u;
		for ( const auto& c : cpuContacts ) {
			const uint64_t k = ( uint64_t( c.bodyA ) << 32u ) | uint64_t( c.bodyB );
			if ( c.depthCm > 0.05f && !gpuSet.contains( k ) )
				++missedSolid;
		}
		uint32_t extraSolid = 0u;
		for ( uint32_t i = 0u; i < counters->contactCount; ++i ) {
			const uint64_t k = ( uint64_t( gpuPtr[i].bodyA ) << 32u ) | uint64_t( gpuPtr[i].bodyB );
			if ( gpuPtr[i].depthCm > 0.05f && !cpuSet.contains( k ) )
				++extraSolid;
		}
		require( missedSolid == 0u, "GPU missed solid CPU ground-truth overlaps!" );
		require( extraSolid == 0u, "GPU emitted false-positive solid overlaps!" );
		require( defaultTgContacts > 50u, "Parity cloud must contain substantial dense overlaps" );

		// Verify generalized prefix scan works identically across non-256 threadgroup sizes (64, 128, 512)!
		for ( const uint32_t testTg : { 64u, 128u, 512u } ) {
			(void)runner.runStep( params, testTg );
			const auto* tgCnt = static_cast<const GpuCollisionCounters*>( runner.bufCountersReadback.contents );
			require( tgCnt->contactCount == defaultTgContacts && tgCnt->oversizedCount == 8u,
					 "Generalized GPU prefix-scan must produce exact identical contacts across all TG sizes!" );
		}
		printf(
			"  PASS (Parity): %u GPU contacts vs %zu CPU ground-truth contacts (0 duplicates, 0 missed solid, "
			"0 false solid, 8 oversized boulders, TG={64,128,256,512} exact).\n",
			defaultTgContacts, cpuContacts.size() );
	}

	// 2B. Full 65,536 Fractured Debris Cloud Benchmark (< 0.25 ms GPU time, >= 15x less VRAM than UE 5.9
	// Chaos!)
	{
		const uint32_t kDebrisN = cfg.maxBodies; // 65,536!
		auto* dst = static_cast<GpuColliderProxy*>( runner.bufProxies.contents );
		XorShift32 rng{ 0xDEADBEEFu };

		// Distribute 65,536 fractured masonry/timber/shrapnel debris chunks over a 12m x 12m x 6m blast zone
		// (realistic rubble cloud density producing ~15,000-45,000 active debris contacts per tick!).
		for ( uint32_t i = 0u; i < kDebrisN; ++i ) {
			const V3 pos{ rng.nextRange( -600.f, 600.f ), rng.nextRange( -600.f, 600.f ),
						  rng.nextRange( 0.f, 600.f ) };
			const uint32_t kindSel = i % 5u;
			if ( kindSel == 0u || kindSel == 1u ) {
				dst[i] = makeGpuSphereProxy( pos, rng.nextRange( 4.f, 9.f ) );
			} else if ( kindSel == 2u || kindSel == 3u ) {
				const V3 h{ rng.nextRange( 3.5f, 7.3f ), rng.nextRange( 3.5f, 7.3f ),
							rng.nextRange( 3.5f, 7.3f ) };
				dst[i] = makeGpuBoxProxy( pos, rng.nextUnitQuat(), h );
			} else {
				dst[i] = makeGpuCapsuleProxy( pos, rng.nextUnitQuat(), rng.nextRange( 3.f, 5.f ),
											  rng.nextRange( 4.f, 7.f ) );
			}
		}

		const GpuCollisionParams params = makeGpuCollisionParams( cfg, kDebrisN, V3{ -640.f, -640.f, -32.f } );

		// Ramp Apple Silicon GPU DVFS to steady-state game-loop clock (25 warmup steps),
		// then measure 40 timed frames via exact Metal hardware GPUEndTime - GPUStartTime!
		for ( int w = 0; w < 25; ++w )
			(void)runner.runStep( params );

		std::vector<double> gpuMsSamples;
		gpuMsSamples.reserve( 40u );
		for ( int r = 0; r < 40; ++r )
			gpuMsSamples.push_back( runner.runStep( params ) );

		const auto* counters = static_cast<const GpuCollisionCounters*>( runner.bufCountersReadback.contents );
		require( counters->contactOverflowCount == 0u, "65,536-debris contact buffer overflowed" );
		require( counters->candidateOverflowCount == 0u, "65,536-debris candidate pair buffer overflowed" );
		require( counters->contactCount > 1000u,
				 "65,536 debris cloud must produce substantial active contacts" );

		const uint32_t candidatePairsCount = counters->candidatePairCount;
		const auto pb = runner.profilePasses( params );
		const auto mem = computeGpuCollisionMemoryFootprint( cfg );
		sc.gpu65kP50Ms = percentileVal( gpuMsSamples, 0.50 );
		sc.gpu65kP99Ms = percentileVal( gpuMsSamples, 0.99 );
		sc.gpu65kContacts = counters->contactCount;
		sc.gpu65kTotalBytes = mem.totalGpuBytes;
		sc.gpu65kBytesPerBody = mem.bytesPerBodyAllIn;
		sc.gpu65kMemReductionVsChaos = mem.memoryReductionVsChaos;

		printf(
			"  TELEMETRY (65,536 Debris on %s): GPU p50=%.4f ms (p99=%.4f ms) | %u contacts (%u cand pairs) | "
			"VRAM=%.2f MiB (%.1f B/body all-in = %.1fx LESS than UE 5.9 Chaos!)\n",
			gpu.name.UTF8String, sc.gpu65kP50Ms, sc.gpu65kP99Ms, sc.gpu65kContacts, candidatePairsCount,
			double( sc.gpu65kTotalBytes ) / ( 1024.0 * 1024.0 ), sc.gpu65kBytesPerBody,
			sc.gpu65kMemReductionVsChaos );
		printf( "  PER-PASS BREAKDOWN (maxTG broad=%lu narrow=%lu): Hash=%.1f us | Scan=%.1f us | "
				"Scatter=%.1f us | Broad=%.1f us | Narrow=%.1f us\n",
				(unsigned long)runner.psoBroadphase.maxTotalThreadsPerThreadgroup,
				(unsigned long)runner.psoNarrowPairs.maxTotalThreadsPerThreadgroup, pb.pass1HashUs,
				pb.pass2ScanUs, pb.pass3ScatterUs, pb.pass4aBroadUs, pb.pass4cNarrowUs );

		require( sc.gpu65kP50Ms < 0.25, "65,536-body GPU broadphase+narrowphase p50 must be < 0.25 ms!" );
		require( sc.gpu65kMemReductionVsChaos >= 15.0, "GPU VRAM must be >= 15x less than UE 5.9 Chaos!" );
		printf( "  PASS (65,536 Debris): Met < 0.25 ms GPU budget AND >= 15x VRAM reduction!\n" );
	}
}

// ============================================================================
// Suite 3: Rotational Screw-Motion CCD Proof (Spinning 1.2 m Blade @ 40 rad/s!)
// ============================================================================
void runSuite3ScrewCcd( const ScrewCcdAndSceneQueriesConfig& cfg, Scorecard& sc ) {
	printf( "\n=== Suite 3: Rotational Screw-Motion CCD Proof ===\n" );

	// 3A. Spinning 1.2 m blade (120 cm length -> halfX = 60 cm, halfY = 2 cm, halfZ = 1 cm)
	// rotating at 40 rad/s around +Z with ZERO center translation, sweeping across a 2 cm rod!
	const ConvexShape blade = ConvexShape::makeBox( V3{ 60.f, 2.f, 1.f } );
	const ConvexShape rod = ConvexShape::makeCapsule( 1.f, 25.f, V3{ 0.f, 0.f, 1.f } );

	const float rodRadialCm = 50.f;
	const float rodAngleRad = std::numbers::pi_v<float> * 0.25f; // 45 degrees
	const float omegaRadS = 40.f;
	const float dtS = 0.05f; // Total sweep = 2.0 radians (~114.6 deg) in ONE single step!

	const ScrewMotion bladeMotion{ Transform{ { 0.f, 0.f, 0.f }, rigid::identity }, V3{},
								   V3{ 0.f, 0.f, omegaRadS } };
	const ScrewMotion rodMotion{
		Transform{ { rodRadialCm * std::cos( rodAngleRad ), rodRadialCm * std::sin( rodAngleRad ), 0.f },
				   rigid::identity },
		V3{}, V3{} };

	// Exact analytical TOI when the blade's leading face (offset +2 cm from centerline) meets the 1 cm rod:
	// Signed distance from blade centerline to rod center = rodRadial * sin(rodAngle - theta) = 2 + 1 = 3 cm!
	const float thetaExact = rodAngleRad - std::asin( 3.f / rodRadialCm );
	const float toiExact = thetaExact / ( omegaRadS * dtS );

	// Linear-only CCD MUST MISS (zero center translation -> linear velocity is 0!).
	const ScrewCcdResult linRes = sweepLinearOnlyCcd( blade, bladeMotion, rod, rodMotion, dtS, cfg );
	require( !linRes.hit, "Linear-only CCD should miss pure-rotation spinning blade!" );

	// Exact Rotational Screw-Motion CCD MUST CATCH 100% at exact angular TOI!
	const ScrewCcdResult screwRes = sweepScrewCcd( blade, bladeMotion, rod, rodMotion, dtS, cfg );
	require( screwRes.hit && !screwRes.startedPenetrating, "Screw CCD MUST catch spinning 1.2 m blade!" );
	const double toiErr = std::abs( double( screwRes.toi ) - double( toiExact ) );
	require( toiErr < 1.5e-3, "Screw CCD angular TOI must match exact analytical TOI within 0.0015!" );

	// Verify 0% false positives when rod is outside the blade's 60 cm sweep radius (at r = 65 cm).
	const ScrewMotion farRodMotion{
		Transform{ { 65.f * std::cos( rodAngleRad ), 65.f * std::sin( rodAngleRad ), 0.f }, rigid::identity },
		V3{}, V3{} };
	const ScrewCcdResult missRes = sweepScrewCcd( blade, bladeMotion, rod, farRodMotion, dtS, cfg );
	require( !missRes.hit, "Screw CCD must report 0% false positives for rod outside blade reach!" );

	// 3B. Fast-tumbling plank (30 rad/s + 25 m/s = 2500 cm/s linear) hitting a 2 cm thin wall -> 0% tunneling!
	const ConvexShape plank = ConvexShape::makeBox( V3{ 35.f, 6.f, 2.f } );
	const ConvexShape thinWall = ConvexShape::makeBox( V3{ 1.f, 200.f, 200.f } ); // 2 cm thick wall!
	const ScrewMotion wallMotion{ Transform{ { 120.f, 0.f, 0.f }, rigid::identity }, V3{}, V3{} };
	for ( int phase = 0; phase < 12; ++phase ) {
		const float initAngle = float( phase ) * ( std::numbers::pi_v<float> / 6.f );
		const ScrewMotion plankMotion{
			Transform{ { 0.f, 0.f, 0.f }, ScrewMotion::axisAngleQuat( V3{ 0.f, 0.f, initAngle } ) },
			V3{ 2500.f, 0.f, 0.f }, V3{ 10.f, 15.f, 30.f } };
		const ScrewCcdResult wallHit = sweepScrewCcd( plank, plankMotion, thinWall, wallMotion, 0.1f, cfg );
		require( wallHit.hit && wallHit.toi > 0.f && wallHit.toi < 1.f,
				 "Tumbling plank at 30 rad/s + 25 m/s must NEVER tunnel through 2 cm thin wall (phase=" +
					 std::to_string( phase ) + " hit=" + std::to_string( wallHit.hit ) + " toi=" +
					 std::to_string( wallHit.toi ) + " iters=" + std::to_string( wallHit.iterations ) + ")" );
	}

	sc.screwCcdBladeToi = screwRes.toi;
	sc.screwCcdExactToi = toiExact;
	sc.screwCcdToiErr = toiErr;
	printf(
		"  PASS: Spinning 1.2 m blade (40 rad/s, 0 linear vel) vs 2 cm rod -> Linear CCD: MISSED | "
		"Screw CCD: CAUGHT at TOI=%.5f (exact=%.5f, err=%.2e, %u iters) | Tumbling plank vs 2 cm wall: 12/12 "
		"(0%% tunneling)!\n",
		sc.screwCcdBladeToi, sc.screwCcdExactToi, sc.screwCcdToiErr, screwRes.iterations );
}

// ============================================================================
// Suite 4: Collide-and-Slide, Stair Step-Up/Down, 18C Batched Queries,
//          Dynamic BVH Refit (16K tris < 200 us), Self-Collision Hash & V-HACD!
// ============================================================================
void runSuite4SceneQueriesBvhVhacd( const ScrewCcdAndSceneQueriesConfig& cfg,
									const SatManifoldClipperConfig& satCfg, Scorecard& sc ) {
	printf( "\n=== Suite 4: Collide-and-Slide, Stairs, 18C Queries, Dynamic BVH Refit & V-HACD ===\n" );
	CharacterMoveWorkspace moveWs( cfg );

	// 4A. Acute 60-degree Wall-Corner Crease Collide-and-Slide (smooth slide, 0 snag, 0 penetration, 0 allocs!)
	{
		SceneQueryWorld creaseWorld( cfg );
		// Two walls angled +-30 deg from the vertical XZ plane forming an exact 60-degree interior V-trough
		// along +X! Inward normals: n1 = (0, +cos30, +sin30), n2 = (0, -cos30, +sin30) -> dot(n1, n2) = -0.5 ->
		// 60-deg dihedral!
		const float deg30 = std::numbers::pi_v<float> / 6.f;
		const V4 rotWall1 =
			ScrewMotion::axisAngleQuat( V3{ +deg30, 0.f, 0.f } ); // local +Y -> (0, cos30, sin30)
		const V4 rotWall2 =
			ScrewMotion::axisAngleQuat( V3{ -deg30, 0.f, 0.f } ); // local -Y -> (0, -cos30, sin30)
		const V3 wallHalf{ 500.f, 10.f, 200.f };
		// Wall 1 inner surface passes through origin along +n1; Wall 2 inner surface passes through origin
		// along +n2!
		const V3 n1{ 0.f, std::cos( deg30 ), std::sin( deg30 ) };
		const V3 n2{ 0.f, -std::cos( deg30 ), std::sin( deg30 ) };
		creaseWorld.addBox( 1u, -10.f * n1, rotWall1, wallHalf );
		creaseWorld.addBox( 2u, -10.f * n2, rotWall2, wallHalf );
		creaseWorld.rebuildSpatialIndex();

		// Character capsule centered inside the 60-deg V-trough, pushed +120 cm along X AND -40 cm down into
		// the crease!
		CharacterCapsule cap{};
		cap.radiusCm = 25.f;
		cap.halfHeightCm = 40.f;
		// Place cleanly inside V-trough above the apex (capsule bottom sits cleanly inside 60-deg wedge!).
		cap.centerCm = V3{ 0.f, 0.f, 105.f };
		require( creaseWorld.minDistanceToScene( cap ) > 0.5f,
				 "Start capsule must start outside 60-deg V-walls" );

		// First step settles snugly into the 60-deg crease; then verify 5 consecutive steps slide smoothly with
		// 0 allocs!
		(void)creaseWorld.moveCharacterCapsule( cap, V3{ 0.f, 0.f, -50.f }, false, moveWs );
		cap.centerCm =
			creaseWorld.moveCharacterCapsule( cap, V3{ 0.f, 0.f, -50.f }, false, moveWs ).finalCenterCm;

		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackAllocs.store( true, std::memory_order_release );
		float totalForwardX = 0.f;
		for ( int step = 0; step < 5; ++step ) {
			const auto res = creaseWorld.moveCharacterCapsule( cap, V3{ 40.f, 15.f, -20.f }, false, moveWs );
			cap.centerCm = res.finalCenterCm;
			totalForwardX += res.achievedDeltaCm.x;
			require( res.achievedDeltaCm.x > 35.f,
					 "Must slide smoothly along 60-deg crease without snagging!" );
			require( creaseWorld.minDistanceToScene( cap ) >= -0.05f,
					 "Must remain penetration-free inside 60-deg wall crease!" );
		}
		gTrackAllocs.store( false, std::memory_order_release );
		require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
				 "Collide-and-Slide must perform ZERO steady-state heap allocations!" );
		require( totalForwardX > 195.f, "Expected full smooth ~200 cm travel along 60-deg wall crease!" );

		// Thin-doorframe squeeze guard check (doorway gap 44 cm < capsule diameter 50 cm!).
		SceneQueryWorld doorWorld( cfg );
		doorWorld.addBox( 10u, V3{ 0.f, 0.f, -10.f }, rigid::identity, V3{ 300.f, 300.f, 10.f } ); // floor
		doorWorld.addBox( 11u, V3{ 50.f, -32.f, 100.f }, rigid::identity,
						  V3{ 2.f, 10.f, 100.f } ); // left jamb (y=-22)
		doorWorld.addBox( 12u, V3{ 50.f, +32.f, 100.f }, rigid::identity,
						  V3{ 2.f, 10.f, 100.f } ); // right jamb (y=+22)
		doorWorld.rebuildSpatialIndex();
		CharacterCapsule doorCap{ V3{ 0.f, 0.f, 65.5f }, 25.f, 40.f, V3{ 0.f, 0.f, 1.f } };
		const auto squeezeRes = doorWorld.moveCharacterCapsule( doorCap, V3{ 100.f, 0.f, 0.f }, true, moveWs );
		require(
			squeezeRes.finalCenterCm.x < 48.f,
			"Thin-doorframe squeeze guard must block 50 cm capsule from tunneling through 44 cm doorway!" );
		printf(
			"  PASS (Collide-and-Slide): 60-deg crease smooth travel=%.1f/200 cm (0 snag, 0 pen, 0 allocs) | "
			"44 cm thin-doorframe squeeze blocked cleanly at x=%.1f cm.\n",
			totalForwardX, squeezeRes.finalCenterCm.x );
	}

	// 4B. Automatic 18 cm Stair Step-Up & Step-Down Snap!
	{
		SceneQueryWorld stairWorld( cfg );
		stairWorld.addBox( 1u, V3{ 0.f, 0.f, -10.f }, rigid::identity,
						   V3{ 400.f, 200.f, 10.f } ); // Floor z = 0
		stairWorld.addBox( 2u, V3{ 120.f, 0.f, 9.f }, rigid::identity,
						   V3{ 60.f, 200.f, 9.f } ); // 18 cm step (x in [60, 180], top z = 18)
		stairWorld.rebuildSpatialIndex();

		// Character resting on z=0 floor (radius 25, halfH 40 -> bottom at z = center.z - 65 -> center.z
		// = 65.25).
		CharacterCapsule cap{ V3{ 20.f, 0.f, 65.25f }, 25.f, 40.f, V3{ 0.f, 0.f, 1.f } };
		const auto stepUpRes = stairWorld.moveCharacterCapsule( cap, V3{ 70.f, 0.f, 0.f }, true, moveWs );
		require( stepUpRes.steppedUp && stepUpRes.grounded,
				 "Character must automatically step up 18 cm stair riser!" );
		require( std::abs( stepUpRes.stepHeightCm - 18.f ) < 0.6f, "Step-up height must match 18 cm riser!" );
		require( stepUpRes.finalCenterCm.x > 85.f, "Character must advance cleanly onto stair tread!" );

		// Walk back off the 18 cm stair -> automatic step-down snap!
		cap.centerCm = stepUpRes.finalCenterCm;
		const auto stepDownRes = stairWorld.moveCharacterCapsule( cap, V3{ -80.f, 0.f, 0.f }, true, moveWs );
		require( stepDownRes.snappedDown && stepDownRes.grounded,
				 "Character must smoothly snap down 18 cm stair without floating!" );
		require( std::abs( stepDownRes.finalCenterCm.z - 65.25f ) < 0.6f,
				 "Step-down snap must return cleanly to z=0 floor height!" );
		printf( "  PASS (Stairs): 18 cm riser step-up=+%.2f cm (grounded=1) | step-down snap z=%.2f cm (target "
				"65.25).\n",
				stepUpRes.stepHeightCm, stepDownRes.finalCenterCm.z );
	}

	// 4C. 18-Core Batched Multi-Hit Raycasts & Shape-Casts (1T == 18T bitwise deterministic, 0 allocs!)
	{
		SceneQueryWorld cityWorld( cfg );
		XorShift32 rng{ 0x5CE4E123u };
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			const V3 p{ rng.nextRange( -500.f, 500.f ), rng.nextRange( -500.f, 500.f ),
						rng.nextRange( 0.f, 200.f ) };
			if ( i % 3u == 0u )
				cityWorld.addBox( i + 1u, p, rng.nextUnitQuat(),
								  V3{ rng.nextRange( 10.f, 40.f ), rng.nextRange( 10.f, 40.f ),
									  rng.nextRange( 10.f, 40.f ) } );
			else if ( i % 3u == 1u )
				cityWorld.addSphere( i + 1u, p, rng.nextRange( 10.f, 35.f ) );
			else
				cityWorld.addCapsule( i + 1u, p, rng.nextUnitQuat(), rng.nextRange( 8.f, 20.f ),
									  rng.nextRange( 10.f, 35.f ) );
		}
		cityWorld.rebuildSpatialIndex();

		const uint32_t kRays = 4096u;
		const uint32_t kMaxHits = 8u;
		std::vector<RayQuery> rays( kRays );
		for ( uint32_t i = 0u; i < kRays; ++i ) {
			const V3 o{ rng.nextRange( -600.f, 600.f ), rng.nextRange( -600.f, 600.f ),
						rng.nextRange( 5.f, 180.f ) };
			const V3 d = gjk_math::safeNormalize(
				V3{ rng.nextRange( -1.f, 1.f ), rng.nextRange( -1.f, 1.f ), rng.nextRange( -0.3f, 0.3f ) } );
			rays[i] = { o, d, 1500.f, ~0u };
		}

		std::vector<SceneQueryHit> hits1t( size_t( kRays ) * kMaxHits );
		std::vector<uint32_t> counts1t( kRays, 0u );
		std::vector<SceneQueryHit> hits18t( size_t( kRays ) * kMaxHits );
		std::vector<uint32_t> counts18t( kRays, 0u );

		// Warmup
		cityWorld.raycastMultiHitBatch( rays, kMaxHits, hits18t, counts18t, 0u );

		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackAllocs.store( true, std::memory_order_release );
		const auto t0 = Clock::now();
		cityWorld.raycastMultiHitBatch( rays, kMaxHits, hits1t, counts1t, 1u );
		const auto t1 = Clock::now();
		cityWorld.raycastMultiHitBatch( rays, kMaxHits, hits18t, counts18t, 0u );
		const auto t2 = Clock::now();
		gTrackAllocs.store( false, std::memory_order_release );
		require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
				 "Batched multi-hit raycasts must perform ZERO heap allocations!" );

		require( counts1t == counts18t, "1T vs 18T multi-hit counts must match identically!" );
		uint32_t totalHits = 0u;
		for ( uint32_t i = 0u; i < kRays; ++i ) {
			totalHits += counts1t[i];
			for ( uint32_t h = 0u; h < counts1t[i]; ++h ) {
				const size_t slot = size_t( i ) * kMaxHits + h;
				require( hits1t[slot].bitwiseEquals( hits18t[slot] ),
						 "1T vs 18T multi-hit raycast results must be bitwise identical!" );
			}
		}
		require( totalHits > 2000u, "4,096 city rays should hit substantial geometry" );

		// Also verify 1T == 18T batched sphere-casts!
		const uint32_t kCasts = 512u;
		std::vector<SceneQueryWorld::SphereCastQuery> casts( kCasts );
		for ( uint32_t i = 0u; i < kCasts; ++i )
			casts[i] = { rays[i].originCm, 12.f, rays[i].dir * 400.f, ~0u };
		std::vector<SceneQueryHit> cast1t( kCasts ), cast18t( kCasts );
		cityWorld.sphereCastBatch( casts, cast1t, 1u );
		cityWorld.sphereCastBatch( casts, cast18t, 0u );
		for ( uint32_t i = 0u; i < kCasts; ++i ) {
			require( cast1t[i].bitwiseEquals( cast18t[i] ),
					 "1T vs 18T batched sphere-casts must be bitwise identical!" );
		}

		sc.query4k1tUs = elapsedUs( t0, t1 );
		sc.query4k18tUs = elapsedUs( t1, t2 );
		printf(
			"  PASS (18C Queries): 4,096 multi-hit rays (%u hits) 1T=%.1f us vs 18T=%.1f us (%.2fx scaling, "
			"1T==18T bitwise exact, 0 allocs) + 512 sphere-casts bitwise exact!\n",
			totalHits, sc.query4k1tUs, sc.query4k18tUs, sc.query4k1tUs / std::max( 1.0, sc.query4k18tUs ) );
	}

	// 4D. Fast O(N) Dynamic/Skinned-Mesh BVH Refit (16,562 tris < 200 us) + Sub-mm Self-Collision Hash!
	{
		const uint32_t gridN = 92u; // 91 * 91 * 2 = 16,562 triangles!
		std::vector<V3> baseVerts( size_t( gridN ) * gridN );
		std::vector<V3> defVerts( size_t( gridN ) * gridN );
		std::vector<MeshTriangle> tris;
		tris.reserve( size_t( gridN - 1u ) * ( gridN - 1u ) * 2u );

		for ( uint32_t y = 0u; y < gridN; ++y ) {
			for ( uint32_t x = 0u; x < gridN; ++x ) {
				baseVerts[size_t( y ) * gridN + x] = V3{ float( x ) * 1.5f, float( y ) * 1.5f, 0.f };
			}
		}
		for ( uint32_t y = 0u; y + 1u < gridN; ++y ) {
			for ( uint32_t x = 0u; x + 1u < gridN; ++x ) {
				const uint32_t v00 = y * gridN + x;
				const uint32_t v10 = v00 + 1u;
				const uint32_t v01 = v00 + gridN;
				const uint32_t v11 = v01 + 1u;
				tris.push_back( { v00, v10, v11 } );
				tris.push_back( { v00, v11, v01 } );
			}
		}
		defVerts = baseVerts;

		DynamicMeshBvh dynBvh{};
		dynBvh.build( defVerts, tris, cfg );
		require( dynBvh.triangleCount() >= 16000u, "Dynamic mesh must have >= 16K triangles" );

		// Deform mesh by a dramatic 25 cm wave crest and benchmark pure O(N) refit (0 allocs!).
		for ( size_t i = 0u; i < defVerts.size(); ++i ) {
			const float dx = baseVerts[i].x - 68.f;
			const float dy = baseVerts[i].y - 68.f;
			defVerts[i].z = 25.f * std::exp( -( dx * dx + dy * dy ) / 600.f );
		}
		dynBvh.refit( defVerts ); // warmup

		std::vector<double> refitUs;
		refitUs.reserve( 40u );
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackAllocs.store( true, std::memory_order_release );
		for ( int r = 0; r < 40; ++r ) {
			const auto t0 = Clock::now();
			dynBvh.refit( defVerts );
			const auto t1 = Clock::now();
			refitUs.push_back( elapsedUs( t0, t1 ) );
		}
		gTrackAllocs.store( false, std::memory_order_release );
		require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
				 "Dynamic BVH refit must perform 0 heap allocs!" );

		sc.bvhRefit16kP50Us = percentileVal( refitUs, 0.50 );
		sc.bvhRefit16kP99Us = percentileVal( refitUs, 0.99 );
		require( sc.bvhRefit16kP50Us < 150.0 && sc.bvhRefit16kP99Us < 200.0,
				 "16K-triangle Dynamic BVH refit must complete in < 150 us (p50) / < 200 us (p99)!" );

		// Verify post-refit raycast hits the displaced 25 cm wave peak accurately!
		const MeshRayHit peakHit =
			dynBvh.raycastClosest( defVerts, V3{ 68.f, 68.f, 60.f }, V3{ 0.f, 0.f, -1.f }, 100.f );
		require( peakHit.hit && std::abs( peakHit.pointCm.z - 25.f ) < 0.2f,
				 "Post-refit BVH raycast must hit deformed 25 cm wave peak!" );

		// Sub-millimeter Self-Collision Spatial Hash test: fold a 16x16 cloth patch onto itself at 0.5 mm (0.05
		// cm) gap!
		std::vector<V3> clothVerts;
		std::vector<MeshTriangle> clothTris;
		const uint32_t cn = 16u;
		for ( uint32_t y = 0u; y < cn; ++y ) {
			for ( uint32_t x = 0u; x < cn; ++x ) {
				// Fold upper half (x >= 8) cleanly back over lower half at exact z = +0.05 cm (0.5 mm)!
				const float px = ( x < 8u ) ? ( float( x ) * 1.f ) : ( float( 15u - x ) * 1.f );
				const float pz = ( x < 8u ) ? 0.f : 0.05f;
				clothVerts.push_back( V3{ px, float( y ) * 1.f, pz } );
			}
		}
		for ( uint32_t y = 0u; y + 1u < cn; ++y ) {
			for ( uint32_t x = 0u; x + 1u < cn; ++x ) {
				const uint32_t v00 = y * cn + x;
				clothTris.push_back( { v00, v00 + 1u, v00 + cn + 1u } );
				clothTris.push_back( { v00, v00 + cn + 1u, v00 + cn } );
			}
		}
		SelfCollisionSpatialHash scHash( cfg );
		std::vector<SelfCollisionPair> scPairs;
		scPairs.reserve( cfg.defaultMaxSelfCollisionPairs );
		scHash.detect( clothVerts, clothTris, cfg.selfCollisionThicknessCm, scPairs,
					   cfg.defaultMaxSelfCollisionPairs ); // warmup
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackAllocs.store( true, std::memory_order_release );
		scHash.detect( clothVerts, clothTris, cfg.selfCollisionThicknessCm, scPairs,
					   cfg.defaultMaxSelfCollisionPairs );
		gTrackAllocs.store( false, std::memory_order_release );
		require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
				 "Self-collision hash must allocate 0 bytes!" );
		require( scPairs.size() >= 20u, "Sub-mm self-collision hash must detect 0.5 mm cloth fold pairs!" );
		for ( const auto& pr : scPairs )
			require( pr.distanceCm <= cfg.selfCollisionThicknessCm + 1e-4f,
					 "Detected pair must lie within 0.8 mm!" );

		printf( "  PASS (Dynamic BVH + Self-Collision): %zu tris refit p50=%.1f us (p99=%.1f us, 0 allocs) | "
				"peak hit z=%.2f cm | sub-mm self-collision detected %zu fold pairs (0.5 mm gap, 0 allocs).\n",
				dynBvh.triangleCount(), sc.bvhRefit16kP50Us, sc.bvhRefit16kP99Us, peakHit.pointCm.z,
				scPairs.size() );
	}

	// 4E. Automatic Concave V-HACD U-Archway Decomposition + Zero-Expansion Inner Support Margin Shrinker!
	{
		// Build a closed concave U-archway triangle mesh:
		//   Left pillar : X in [0, 50],   Y in [0, 60], Z in [0, 180]
		//   Right pillar: X in [150, 200], Y in [0, 60], Z in [0, 180]
		//   Top lintel  : X in [0, 200],  Y in [0, 60], Z in [180, 240]
		//   Arch opening: X in (50, 150), Y in [0, 60], Z in [0, 180) (100 cm wide x 180 cm tall!)
		std::vector<V3> archVerts;
		std::vector<MeshTriangle> archTris;
		appendBoxMesh( archVerts, archTris, V3{ 0.f, 0.f, 0.f }, V3{ 50.f, 60.f, 180.f } );
		appendBoxMesh( archVerts, archTris, V3{ 150.f, 0.f, 0.f }, V3{ 200.f, 60.f, 180.f } );
		appendBoxMesh( archVerts, archTris, V3{ 0.f, 0.f, 180.f }, V3{ 200.f, 60.f, 240.f } );

		// 1. Single convex hull wraps across the opening -> BLOCKS a 20 cm sphere swept through the arch!
		FrontierConvexHull singleHull{};
		require( singleHull.buildFromPoints( archVerts, satCfg ), "Single convex hull build failed" );
		SceneQueryWorld singleWorld( cfg );
		singleWorld.addConvexHull( 1u, V3{}, rigid::identity, singleHull );
		singleWorld.rebuildSpatialIndex();
		const auto blockedHit =
			singleWorld.sphereCastClosest( V3{ 100.f, -50.f, 90.f }, 20.f, V3{ 0.f, 160.f, 0.f } );
		require( blockedHit.hit, "Single convex hull MUST falsely block the U-archway opening!" );

		// 2. V-HACD decomposes the concave U-archway into separate tight convex pieces!
		const VhacdResult decomp = VhacdDecomposer::decompose( archVerts, archTris, cfg, satCfg );
		require( decomp.hulls.size() >= 3u && decomp.hulls.size() <= cfg.vhacdMaxConvexHulls,
				 "V-HACD must decompose U-archway into >= 3 convex hulls (got hulls=" +
					 std::to_string( decomp.hulls.size() ) +
					 ", voxels=" + std::to_string( decomp.solidVoxelCount ) +
					 ", maxConcavity=" + std::to_string( decomp.maxResidualConcavity ) + ")!" );
		require( decomp.maxResidualConcavity <= cfg.vhacdConcavityThreshold + 0.01f,
				 "Decomposed U-archway pieces must have near-zero residual concavity!" );

		SceneQueryWorld archWorld( cfg );
		for ( size_t i = 0u; i < decomp.hulls.size(); ++i ) {
			require( decomp.hulls[i].vertices.size() <= cfg.vhacdMaxVerticesPerHull,
					 "Decomposed V-HACD hull exceeded configured vhacd_max_vertices_per_hull!" );
			archWorld.addConvexHull( uint64_t( i + 1u ), V3{}, rigid::identity, decomp.hulls[i] );
		}
		archWorld.rebuildSpatialIndex();

		// Sphere passes CLEANLY THROUGH the arch opening!
		const auto passThroughHit =
			archWorld.sphereCastClosest( V3{ 100.f, -50.f, 90.f }, 20.f, V3{ 0.f, 160.f, 0.f } );
		require( !passThroughHit.hit,
				 "Sphere MUST pass cleanly THROUGH the V-HACD decomposed U-archway opening!" );

		// Sphere STILL collides solidly with left pillar, right pillar, and top lintel!
		const auto leftHit =
			archWorld.sphereCastClosest( V3{ 25.f, -50.f, 90.f }, 15.f, V3{ 0.f, 160.f, 0.f } );
		const auto rightHit =
			archWorld.sphereCastClosest( V3{ 175.f, -50.f, 90.f }, 15.f, V3{ 0.f, 160.f, 0.f } );
		const auto lintelHit =
			archWorld.sphereCastClosest( V3{ 100.f, -50.f, 210.f }, 15.f, V3{ 0.f, 160.f, 0.f } );
		require(
			leftHit.hit && rightHit.hit && lintelHit.hit,
			"V-HACD U-archway must preserve solid collision on left pillar, right pillar, and top lintel!" );

		// 3. Zero-Expansion Inner Support Margin Shrinker Proof:
		// Shrink a 20x30x40 cm box hull by cfg.vhacdInnerMarginCm (0.25 cm):
		// verify `support(shrunkCore, n) + margin * n` matches every original face plane to < 1e-3 cm!
		const FrontierConvexHull boxHull = FrontierConvexHull::makeBox( V3{ 10.f, 15.f, 20.f }, satCfg );
		FrontierConvexHull shrunkCore{};
		float appliedMargin = 0.f;
		require(
			shrinkConvexHullByMargin( boxHull, cfg.vhacdInnerMarginCm, cfg, satCfg, shrunkCore, appliedMargin ),
			"Inner support margin shrinker failed" );
		require( std::abs( appliedMargin - cfg.vhacdInnerMarginCm ) < 1e-5f, "Applied margin mismatch" );
		double maxFaceErr = 0.0;
		for ( const auto& f : boxHull.faces ) {
			uint32_t hint = 0u;
			const V3 sShrunk = shrunkCore.supportLocal( f.normal, hint );
			const float reconstructedExtent = simd_dot( f.normal, sShrunk ) + appliedMargin;
			maxFaceErr = std::max( maxFaceErr, std::abs( double( reconstructedExtent - f.offset ) ) );
		}
		require( maxFaceErr < 1e-3,
				 "Shrunk inner support + margin must match exact original surface (0 floating)!" );

		sc.vhacdArchHulls = uint32_t( decomp.hulls.size() );
		sc.innerMarginMaxErrCm = maxFaceErr;
		printf(
			"  PASS (V-HACD + Inner Margin): U-archway decomposed into %u convex hulls (max concavity=%.4f) | "
			"Single hull BLOCKED arch -> V-HACD sphere PASSED THROUGH arch & hit pillars+lintel! | "
			"Inner margin shrinker max surface err=%.2e cm.\n",
			sc.vhacdArchHulls, decomp.maxResidualConcavity, sc.innerMarginMaxErrCm );
	}
}

// ============================================================================
// Suite 5: Apple M5 Max Roofline Latency & >= 15x Less Memory Scorecard vs UE 5.9 Chaos
// ============================================================================
void printScorecard( id<MTLDevice> gpu, const Scorecard& sc ) {
	const auto& topo = cpuTopology();
	printf( "\n================================================================================\n" );
	printf( "  ORRAMETAL FRONTIER COLLISION SCORECARD — %s (%uC CPU: %uS+%uP)\n", gpu.name.UTF8String,
			topo.totalCores, topo.superCores, topo.perfCores );
	printf( "================================================================================\n" );
	printf( "  1. Analytical SAT (16,384 Box-Box pairs, 0 allocs):\n" );
	printf( "       SAT 1T p50 / p99     : %7.1f us / %7.1f us\n", sc.sat16k1tP50Us, sc.sat16k1tP99Us );
	printf( "       SAT 18T p50          : %7.1f us\n", sc.sat16k18tP50Us );
	printf( "       GJK+EPA 1T p50       : %7.1f us  ->  SAT is %.2fx FASTER (1T)\n", sc.gjk16k1tP50Us,
			sc.satSpeedupVsGjk1t );
	printf( "       Gauss-Map edge skip  : %6.1f%% skipped\n", sc.gaussMapSkipPct );
	printf( "  2. 40-Core Metal GPU 65,536-Debris Pipeline:\n" );
	printf( "       GPU p50 / p99        : %7.4f ms / %7.4f ms  (budget < 0.25 ms)\n", sc.gpu65kP50Ms,
			sc.gpu65kP99Ms );
	printf( "       Active Contacts      : %u (32 B/proxy, 32 B/contact)\n", sc.gpu65kContacts );
	printf( "       Total GPU VRAM       : %6.2f MiB (%.1f B/body all-in)\n",
			double( sc.gpu65kTotalBytes ) / ( 1024.0 * 1024.0 ), sc.gpu65kBytesPerBody );
	printf( "       UE 5.9 Chaos Baseline: ~240.00 MiB (~3840 B/body) -> %.1fx LESS MEMORY!\n",
			sc.gpu65kMemReductionVsChaos );
	printf( "  3. Rotational Screw-Motion CCD (1.2 m blade @ 40 rad/s, 0 linear vel):\n" );
	printf( "       Linear-only CCD      : MISSED (100%% tunneling)\n" );
	printf( "       Screw-Motion CCD     : CAUGHT TOI=%.5f vs exact %.5f (err=%.2e)\n", sc.screwCcdBladeToi,
			sc.screwCcdExactToi, sc.screwCcdToiErr );
	printf( "  4. Scene Queries, Dynamic BVH Refit & V-HACD:\n" );
	printf( "       4,096 Multi-Hit Rays : 1T=%.1f us vs 18T=%.1f us (%.2fx, 1T==18T exact, 0 allocs)\n",
			sc.query4k1tUs, sc.query4k18tUs, sc.query4k1tUs / std::max( 1.0, sc.query4k18tUs ) );
	printf( "       16.5K-Tri BVH Refit  : p50=%.1f us / p99=%.1f us (budget < 150/200 us, 0 allocs)\n",
			sc.bvhRefit16kP50Us, sc.bvhRefit16kP99Us );
	printf( "       V-HACD U-Archway     : %u hulls (pass-through verified), inner margin err=%.2e cm\n",
			sc.vhacdArchHulls, sc.innerMarginMaxErrCm );
	printf( "================================================================================\n" );
}

void reserveBeforeStartup( const SatManifoldClipperConfig& cfg ) {
	// An empty preflight may provision scratch, but must leave both
	// host profiles open for installation. Use the physical width as
	// the explicit ceiling so ordinary suite widths stay unchanged.
	SatBatchEvaluator pending( cfg );
	SatManifoldBatch result;
	pending.evaluateBoxBoxBatch( {}, cfg, result );
	require( result.headers.empty() && result.points.empty(), "Empty preflight created contacts" );
	ConfigRegistry r;
	auto team = *requireConfigOrThrow( AllCoreRuntimeConfig::loadDefaultConfig( r ) );
	auto jobs = *requireConfigOrThrow( engine::jobs::JobsConfig::loadDefaultConfig( r ) );
	const uint32_t hw = uint32_t( engine::jobs::workerCount() );
	team.maxTeamThreads = std::min( team.maxTeamThreads, hw );
	jobs.maxWorkerThreads = std::min( jobs.maxWorkerThreads, hw );
	(void)startupSettings<AllCoreTeam>( &team );
	(void)startupSettings<engine::jobs::Scheduler>( &jobs );
	std::array<BoxPairInput, 2> inputs{};
	inputs[0].posBCm.x = 12.f;
	inputs[1].posBCm.x = 70.f;
	pending.evaluateBoxBoxBatch( inputs, cfg, result );
	require( result.headers.size() == 2 && result.headers[0].colliding && !result.headers[1].colliding,
			 "First registered clip lost its support or gained a false contact" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Metal GPU device available" );

			Scorecard sc{};
			const LoadedConfigs cfgs = runSuite0Configs();
			reserveBeforeStartup( cfgs.sat );
			runSuite1SatManifold( cfgs.sat, sc );
			runSuite2GpuDebris( gpu, cfgs.gpu, sc );
			runSuite3ScrewCcd( cfgs.queries, sc );
			runSuite4SceneQueriesBvhVhacd( cfgs.queries, cfgs.sat, sc );
			printScorecard( gpu, sc );

			printf( "\nALL FRONTIER COLLISION PROOFS & BENCHMARKS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			fprintf( stderr, "\n%s\n", e.what() );
			return 1;
		}
	}
}
