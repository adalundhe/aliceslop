// Verification suite for OrraMetal's Runtime Procedural Geometry Engine:
//   - OrraMetal/Engine/Geometry/RuntimeProceduralGeometry.h
//   - OrraMetal/Engine/Geometry/RuntimeProceduralGeometry.hpp
//   - OrraMetal/Engine/Config/Geometry/runtime_procedural_geometry_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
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

constexpr double kPi = 3.14159265358979323846;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

[[nodiscard]] double exactBoxSdf( double x, double y, double z, double hx, double hy, double hz ) noexcept {
	const double qx = std::abs( x ) - hx;
	const double qy = std::abs( y ) - hy;
	const double qz = std::abs( z ) - hz;
	const double ox = std::max( qx, 0.0 );
	const double oy = std::max( qy, 0.0 );
	const double oz = std::max( qz, 0.0 );
	const double outside = std::sqrt( ox * ox + oy * oy + oz * oz );
	const double inside = std::min( std::max( { qx, qy, qz } ), 0.0 );
	return outside + inside;
}

[[nodiscard]] bool meshesBitIdentical( const engine::geometry::procedural::ProceduralMesh& a,
									   const engine::geometry::procedural::ProceduralMesh& b ) noexcept {
	if ( a.vertices.size() != b.vertices.size() || a.indices.size() != b.indices.size() ) {
		return false;
	}
	if ( !a.vertices.empty() &&
		 std::memcmp( a.vertices.data(), b.vertices.data(),
					  a.vertices.size() * sizeof( engine::geometry::procedural::ProceduralVertexGpu ) ) != 0 ) {
		return false;
	}
	if ( !a.indices.empty() &&
		 std::memcmp( a.indices.data(), b.indices.data(), a.indices.size() * sizeof( uint32_t ) ) != 0 ) {
		return false;
	}
	return true;
}

// 1. Shared POD ABI sizes & live Metal 3.1 GPU round-trip.
void testAbiAndMetalGpu() {
	using namespace engine::geometry::procedural;

	static_assert( sizeof( ProceduralVertexGpu ) == 48 );
	static_assert( sizeof( ProceduralUvChartGpu ) == 32 );
	static_assert( sizeof( ProceduralMeshSummaryGpu ) == 48 );
	static_assert( std::is_trivially_copyable_v<ProceduralVertexGpu> );
	static_assert( std::is_trivially_copyable_v<ProceduralUvChartGpu> );
	static_assert( std::is_trivially_copyable_v<ProceduralMeshSummaryGpu> );

	CHECK( hasProceduralFlag( kProcFlagWatertight | kProcFlagManifold, kProcFlagWatertight ) );
	CHECK( !hasProceduralFlag( kProcFlagManifold, kProcFlagWatertight ) );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "Geometry" / "RuntimeProceduralGeometry.h";
		std::ifstream ifs( headerPath );
		CHECK( ifs.good() );
		std::ostringstream srcStream;
		std::string line;
		while ( std::getline( ifs, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			srcStream << line << "\n";
		}
		srcStream << R"METAL(
kernel void verifyProceduralGeometryAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device engine::geometry::procedural::ProceduralVertexGpu* outVert [[buffer(1)]],
	device engine::geometry::procedural::ProceduralUvChartGpu* outChart [[buffer(2)]],
	device engine::geometry::procedural::ProceduralMeshSummaryGpu* outSummary [[buffer(3)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::geometry::procedural;
	outSizes[0] = uint32_t( sizeof( ProceduralVertexGpu ) );
	outSizes[1] = uint32_t( sizeof( ProceduralUvChartGpu ) );
	outSizes[2] = uint32_t( sizeof( ProceduralMeshSummaryGpu ) );

	ProceduralVertexGpu v;
	v.px = 1.5f; v.py = -2.25f; v.pz = 3.75f;
	v.nx = 0.0f; v.ny = 1.0f; v.nz = 0.0f;
	v.tx = 1.0f; v.ty = 0.0f; v.tz = 0.0f; v.tw = -1.0f;
	v.u = 0.25f; v.v = 0.75f;
	outVert[0] = v;

	ProceduralUvChartGpu c;
	c.chartId = 7u; c.triangleCount = 42u;
	c.minU = 0.1f; c.minV = 0.2f; c.maxU = 0.6f; c.maxV = 0.8f;
	c.areaDistortion = 1.02f; c.angleDistortion = 1.05f;
	outChart[0] = c;

	ProceduralMeshSummaryGpu s;
	s.vertexCount = 128u; s.triangleCount = 252u;
	s.boundaryEdgeCount = 0u; s.nonManifoldEdgeCount = 0u;
	s.eulerCharacteristic = 2;
	s.flags = kProcFlagWatertight | kProcFlagManifold | kProcFlagHasUvs;
	s.signedVolume = 7.25f; s.surfaceArea = 24.5f;
	s.boundsMinX = -1.0f; s.boundsMinY = -1.0f; s.boundsMinZ = -1.0f; s.boundsMaxExtent = 2.0f;
	outSummary[0] = s;
}
)METAL";

		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		NSError* err = nil;
		NSString* nsSrc = [NSString stringWithUTF8String:srcStream.str().c_str()];
		id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyProceduralGeometryAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}

		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 4u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> vertBuf = [device newBufferWithLength:sizeof( ProceduralVertexGpu )
													options:MTLResourceStorageModeShared];
		id<MTLBuffer> chartBuf = [device newBufferWithLength:sizeof( ProceduralUvChartGpu )
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> sumBuf = [device newBufferWithLength:sizeof( ProceduralMeshSummaryGpu )
												   options:MTLResourceStorageModeShared];

		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:vertBuf offset:0 atIndex:1];
		[enc setBuffer:chartBuf offset:0 atIndex:2];
		[enc setBuffer:sumBuf offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( gpuSizes[0] == 48u );
		CHECK( gpuSizes[1] == 32u );
		CHECK( gpuSizes[2] == 48u );

		const auto* v = static_cast<const ProceduralVertexGpu*>( vertBuf.contents );
		CHECK_NEAR( v->px, 1.5f, 1e-6f );
		CHECK_NEAR( v->py, -2.25f, 1e-6f );
		CHECK_NEAR( v->pz, 3.75f, 1e-6f );
		CHECK_NEAR( v->tw, -1.0f, 1e-6f );
		CHECK_NEAR( v->u, 0.25f, 1e-6f );
		CHECK_NEAR( v->v, 0.75f, 1e-6f );

		const auto* c = static_cast<const ProceduralUvChartGpu*>( chartBuf.contents );
		CHECK( c->chartId == 7u );
		CHECK( c->triangleCount == 42u );
		CHECK_NEAR( c->maxV, 0.8f, 1e-6f );

		const auto* s = static_cast<const ProceduralMeshSummaryGpu*>( sumBuf.contents );
		CHECK( s->vertexCount == 128u );
		CHECK( s->triangleCount == 252u );
		CHECK( s->eulerCharacteristic == 2 );
		CHECK( hasProceduralFlag( s->flags, kProcFlagWatertight | kProcFlagManifold | kProcFlagHasUvs ) );
		CHECK_NEAR( s->signedVolume, 7.25f, 1e-6f );
	}
	std::cout << "[PASS] 1. ABI static_asserts (48/32/48B) + Metal 3.1 live GPU round-trip\n";
}

// 2. Strict mirrored JSON config, positive overrides, negative controls & opt-in zero-cost paths.
void testMirroredConfigAndZeroCost() {
	using namespace engine::core;
	using namespace engine::geometry::procedural;

	ConfigRegistry reg;
	auto defRes = RuntimeProceduralGeometryConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}

	const RuntimeProceduralGeometryConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK_NEAR( defCfg.csgPlaneEpsilon, 1e-5, 1e-12 );
	CHECK( defCfg.csgMaxBspDepth == 96u );
	CHECK( defCfg.subdMaxLevels == 6u );
	CHECK( defCfg.dcDefaultGridResolution == 24u );
	CHECK( defCfg.uvAtlasResolution == 1024u );
	CHECK( defCfg.uvGutterPixels == 4u );
	CHECK_NEAR( defCfg.qemBoundaryPenaltyWeight, 1000.0, 1e-9 );

	// Valid positive runtime override.
	reg.setEngineOverrideJson(
		"Geometry/RuntimeProceduralGeometry",
		R"({"dc_default_grid_resolution": 32, "uv_gutter_pixels": 6, "nurbs_adaptive_flatness_epsilon": 5e-4})" );
	auto upRes = reg.reloadIfModified( "Engine/Geometry/RuntimeProceduralGeometry" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& cfg = reg.get<RuntimeProceduralGeometryConfig>();
		CHECK( cfg.dcDefaultGridResolution == 32u );
		CHECK( cfg.uvGutterPixels == 6u );
		CHECK_NEAR( cfg.nurbsAdaptiveFlatnessEpsilon, 5e-4, 1e-12 );
	}

	// Negative overrides: must fail with exact typed ConfigErrorCode and preserve previous valid generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"csg_max_bsp_depth": 2})", ConfigErrorCode::RangeViolation },
		{ R"({"subd_max_levels": 99})", ConfigErrorCode::RangeViolation },
		{ R"({"dc_default_grid_resolution": 2})", ConfigErrorCode::RangeViolation },
		{ R"({"uv_max_chart_distortion": 0.5})", ConfigErrorCode::RangeViolation },
		{ R"({"qem_max_normal_flip_cos": 2.0})", ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"dc_default_grid_resolution": 24.5})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_procedural_key": true})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Geometry/RuntimeProceduralGeometry", patch );
		auto bad = reg.reloadIfModified( "Engine/Geometry/RuntimeProceduralGeometry" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<RuntimeProceduralGeometryConfig>().dcDefaultGridResolution == 32u );
	}

	// Missing required key negative control.
	auto parsedMissing = parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_proc.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = RuntimeProceduralGeometryConfig::fromConfig( parsedMissing.value().asObject(),
																   "missing_proc.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Opt-in zero-cost: constructing idle engine & invoking every API while disabled allocates 0 bytes.
	const ProceduralMesh unitBox = makeBoxMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	const PolygonMesh unitQuadBox = makeBoxQuadMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	const NurbsCurve unitCircle = makeNurbsCircle( 1.0 );
	const NurbsSurface unitCyl = makeNurbsCylinder( 1.0, 2.0 );
	const DualContouringParams dcParams{ Bounds3{ { -1.5f, -1.5f, -1.5f }, { 1.5f, 1.5f, 1.5f } }, 8u, 8u, 8u };

	RuntimeProceduralGeometryConfig disabledCfg = defCfg;
	disabledCfg.enabled = false;
	uint64_t zeroCostAllocs = 999ull;
	bool allDisabledTyped = false;
	{
		ScopedZeroAllocProbe probe;
		RuntimeProceduralGeometryEngine idleEngine( defCfg );
		RuntimeProceduralGeometryEngine offEngine( disabledCfg );
		const auto rCsg = offEngine.booleanCsg( unitBox, unitBox, kCsgUnion );
		const auto rLoop = offEngine.subdivideLoop( unitBox, 1u );
		const auto rCc = offEngine.subdivideCatmullClark( unitQuadBox, 1u );
		const auto rNc = offEngine.evaluateNurbsCurve( unitCircle, 0.5 );
		const auto rNs = offEngine.evaluateNurbsSurface( unitCyl, 0.5, 0.5 );
		const auto rDc = offEngine.dualContourSdf(
			[]( double x, double y, double z ) { return exactBoxSdf( x, y, z, 1.0, 1.0, 1.0 ); }, dcParams );
		const auto rUv = offEngine.unwrapAndPackUvs( unitBox );
		const auto rAud = offEngine.auditMesh( unitBox );
		const auto rWeld = offEngine.weldVertices( unitBox );
		const auto rQem = offEngine.decimateQem( unitBox, 6u );

		allDisabledTyped =
			( idleEngine.isEnabled() && !offEngine.isEnabled() && !rCsg && rCsg.error().code == kProcDisabled &&
			  !rLoop && rLoop.error().code == kProcDisabled && !rCc && rCc.error().code == kProcDisabled &&
			  !rNc && rNc.error().code == kProcDisabled && !rNs && rNs.error().code == kProcDisabled && !rDc &&
			  rDc.error().code == kProcDisabled && !rUv && rUv.error().code == kProcDisabled && !rAud &&
			  rAud.error().code == kProcDisabled && !rWeld && rWeld.error().code == kProcDisabled && !rQem &&
			  rQem.error().code == kProcDisabled );
		zeroCostAllocs = probe.allocations();
	}
	CHECK( allDisabledTyped );
	CHECK( zeroCostAllocs == 0ull );

	// Typed boundary error checks on invalid inputs.
	RuntimeProceduralGeometryEngine eng( defCfg );
	ProceduralMesh emptyMesh{};
	CHECK( !eng.booleanCsg( emptyMesh, unitBox, kCsgDifference ) );
	CHECK( eng.booleanCsg( emptyMesh, unitBox, kCsgDifference ).error().code == kProcEmptyInput );

	ProceduralMesh nanMesh = unitBox;
	nanMesh.vertices[0].px = std::numeric_limits<float>::quiet_NaN();
	auto nanCsg = eng.booleanCsg( nanMesh, unitBox, kCsgUnion );
	CHECK( !nanCsg && nanCsg.error().code == kProcNonFiniteInput );
	auto tooDeepSubd = eng.subdivideLoop( unitBox, defCfg.subdMaxLevels + 1u );
	CHECK( !tooDeepSubd && tooDeepSubd.error().code == kProcBudgetExceeded );

	std::cout << "[PASS] 2. Mirrored JSON config + 10 negative controls + zero-cost disabled ("
			  << zeroCostAllocs << " allocs)\n";
}

// 3. Runtime CSG Booleans: Box-minus-Box, Box-minus-Sphere, Union, Intersection, Coplanar Tie-Breaking.
void testCsgBooleans( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	const ProceduralMesh boxA = makeBoxMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } ); // [-1,1]^3, V = 8
	const ProceduralMesh boxCorner =
		makeBoxMesh( { 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f } ); // [0,1]^3, V = 1 (3 coplanar faces!)

	// A. Box minus Corner Box: exact volume = 8 - 1 = 7.0.
	const auto diffCorner = eng.booleanCsg( boxA, boxCorner, kCsgDifference );
	CHECK( static_cast<bool>( diffCorner ) );
	if ( diffCorner ) {
		const auto& r = diffCorner.value();
		const double relErr = std::abs( r.audit.signedVolume - 7.0 ) / 7.0;
		CHECK( relErr < 0.001 );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.isManifold );
		CHECK( r.audit.boundaryEdgeCount == 0u );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 2 );
		CHECK( r.audit.nonFiniteCount == 0u );
		std::cout << "[PASS] 3A. CSG Box-minus-CornerBox: vol=" << std::fixed << std::setprecision( 6 )
				  << r.audit.signedVolume << " (exact=7.0, err=" << ( relErr * 100.0 )
				  << "%), watertight=" << r.audit.isWatertight << ", chi=" << r.audit.eulerCharacteristic
				  << "\n";
	}

	// B. Box minus Through-Hole Prism: exact volume = 8 - (1*1*2) = 6.0, genus-1 torus (chi = 0).
	const ProceduralMesh prismHole = makeBoxMesh( { 0.0f, 0.0f, 0.0f }, { 0.5f, 0.5f, 1.5f } );
	const auto diffHole = eng.booleanCsg( boxA, prismHole, kCsgDifference );
	CHECK( static_cast<bool>( diffHole ) );
	if ( diffHole ) {
		const auto& r = diffHole.value();
		const double relErr = std::abs( r.audit.signedVolume - 6.0 ) / 6.0;
		CHECK( relErr < 0.001 );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 0 );
		CHECK( r.audit.nonFiniteCount == 0u );
		std::cout << "[PASS] 3B. CSG Box-minus-ThroughHole: vol=" << r.audit.signedVolume
				  << " (exact=6.0, err=" << ( relErr * 100.0 ) << "%), watertight=" << r.audit.isWatertight
				  << ", chi=" << r.audit.eulerCharacteristic << "\n";
	}

	// C. Box minus Hemisphere-Carving Sphere centered at (1, 0, 0), R = 0.7:
	// Exact analytical volume = 8 - (2/3)*pi*(0.7^3) = 7.2816224799...
	const double rSphere = 0.7;
	const double exactBoxMinusSphereVol = 8.0 - ( 2.0 / 3.0 ) * kPi * rSphere * rSphere * rSphere;
	const ProceduralMesh sphere = makeIcoSphereMesh( { 1.0f, 0.0f, 0.0f }, static_cast<float>( rSphere ), 3u );
	const auto diffSphere = eng.booleanCsg( boxA, sphere, kCsgDifference );
	CHECK( static_cast<bool>( diffSphere ) );
	if ( diffSphere ) {
		const auto& r = diffSphere.value();
		const double relErr =
			std::abs( r.audit.signedVolume - exactBoxMinusSphereVol ) / exactBoxMinusSphereVol;
		CHECK( relErr < 0.01 );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.nonFiniteCount == 0u );
		CHECK( r.mesh.allFinite() );
		std::cout << "[PASS] 3C. CSG Box-minus-Sphere: vol=" << r.audit.signedVolume
				  << " (exact=" << exactBoxMinusSphereVol << ", err=" << ( relErr * 100.0 )
				  << "%), nonManifold=" << r.audit.nonManifoldEdgeCount << ", tris=" << r.mesh.triangleCount()
				  << "\n";
	}

	// D. Union (adjacent touching boxes + identical boxes coplanar tie-break) & Intersection.
	const ProceduralMesh boxRight = makeBoxMesh( { 2.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	const auto unionAdj = eng.booleanCsg( boxA, boxRight, kCsgUnion );
	CHECK( static_cast<bool>( unionAdj ) );
	if ( unionAdj ) {
		const auto& r = unionAdj.value();
		CHECK_NEAR( r.audit.signedVolume, 16.0, 1e-2 );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.eulerCharacteristic == 2 );
	}

	const auto unionIdentical = eng.booleanCsg( boxA, boxA, kCsgUnion );
	CHECK( static_cast<bool>( unionIdentical ) );
	if ( unionIdentical ) {
		CHECK_NEAR( unionIdentical.value().audit.signedVolume, 8.0, 1e-2 );
		CHECK( unionIdentical.value().audit.isWatertight );
	}

	const ProceduralMesh boxShifted = makeBoxMesh( { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f } );
	const auto interBoxes = eng.booleanCsg( boxA, boxShifted, kCsgIntersection );
	CHECK( static_cast<bool>( interBoxes ) );
	if ( interBoxes ) {
		const auto& r = interBoxes.value();
		CHECK_NEAR( r.audit.signedVolume, 1.0, 1e-2 );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.eulerCharacteristic == 2 );
	}

	// Determinism check.
	const auto diffCornerRepeat = eng.booleanCsg( boxA, boxCorner, kCsgDifference );
	CHECK( static_cast<bool>( diffCornerRepeat ) && static_cast<bool>( diffCorner ) );
	if ( diffCorner && diffCornerRepeat ) {
		CHECK( meshesBitIdentical( diffCorner.value().mesh, diffCornerRepeat.value().mesh ) );
	}
	std::cout
		<< "[PASS] 3D. CSG Union (adjacent & identical coplanar) + Intersection + bit-exact determinism\n";
}

// 4. Loop Triangle SubD & Catmull-Clark Quad SubD with Sharp Creases & Smooth Limit Normals.
void testSubdivisionSurfaces( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	// A. Loop SubD on icosahedron -> smooth sphere convergence with 0 non-manifold edges.
	const ProceduralMesh ico = makeIcoSphereMesh( { 0.0f, 0.0f, 0.0f }, 1.0f, 0u );
	auto radialCv = []( const ProceduralMesh& m ) -> double {
		double sum = 0.0;
		for ( const auto& v : m.vertices ) {
			sum += std::sqrt( static_cast<double>( v.px ) * v.px + static_cast<double>( v.py ) * v.py +
							  static_cast<double>( v.pz ) * v.pz );
		}
		const double mean = sum / static_cast<double>( m.vertices.size() );
		double var = 0.0;
		for ( const auto& v : m.vertices ) {
			const double r =
				std::sqrt( static_cast<double>( v.px ) * v.px + static_cast<double>( v.py ) * v.py +
						   static_cast<double>( v.pz ) * v.pz );
			var += ( r - mean ) * ( r - mean );
		}
		return std::sqrt( var / static_cast<double>( m.vertices.size() ) ) / std::max( mean, 1e-9 );
	};

	auto meanRadius = []( const ProceduralMesh& m ) -> double {
		double sum = 0.0;
		for ( const auto& v : m.vertices ) {
			sum += std::sqrt( static_cast<double>( v.px ) * v.px + static_cast<double>( v.py ) * v.py +
							  static_cast<double>( v.pz ) * v.pz );
		}
		return sum / static_cast<double>( m.vertices.size() );
	};

	const auto loop1 = eng.subdivideLoop( ico, 1u );
	const auto loop2 = eng.subdivideLoop( ico, 2u );
	const auto loop3 = eng.subdivideLoop( ico, 3u );
	CHECK( static_cast<bool>( loop1 ) && static_cast<bool>( loop2 ) && static_cast<bool>( loop3 ) );
	if ( loop1 && loop2 && loop3 ) {
		const auto& r1 = loop1.value();
		const auto& r2 = loop2.value();
		const auto& r3 = loop3.value();
		CHECK( r1.mesh.triangleCount() == 80u );
		CHECK( r2.mesh.triangleCount() == 320u );
		CHECK( r3.mesh.triangleCount() == 1280u );
		CHECK( r3.audit.isWatertight );
		CHECK( r3.audit.nonManifoldEdgeCount == 0u );
		CHECK( r3.audit.boundaryEdgeCount == 0u );
		CHECK( r3.audit.eulerCharacteristic == 2 );
		CHECK( r3.audit.nonFiniteCount == 0u );

		const double cv1 = radialCv( r1.mesh );
		const double cv2 = radialCv( r2.mesh );
		const double cv3 = radialCv( r3.mesh );
		const double meanR1 = meanRadius( r1.mesh );
		const double meanR2 = meanRadius( r2.mesh );
		const double meanR3 = meanRadius( r3.mesh );
		CHECK( cv3 < 0.005 );
		CHECK( std::abs( cv3 - cv2 ) < 0.5 * std::abs( cv2 - cv1 ) );
		CHECK( std::abs( meanR3 - meanR2 ) < 0.3 * std::abs( meanR2 - meanR1 ) );

		double minNormalAlign = 1.0;
		for ( const auto& v : r3.mesh.vertices ) {
			const double r =
				std::sqrt( static_cast<double>( v.px ) * v.px + static_cast<double>( v.py ) * v.py +
						   static_cast<double>( v.pz ) * v.pz );
			const double nLen =
				std::sqrt( static_cast<double>( v.nx ) * v.nx + static_cast<double>( v.ny ) * v.ny +
						   static_cast<double>( v.nz ) * v.nz );
			CHECK_NEAR( nLen, 1.0, 1e-4 );
			const double dotR = ( v.px * v.nx + v.py * v.ny + v.pz * v.nz ) / std::max( r, 1e-9 );
			minNormalAlign = std::min( minNormalAlign, dotR );
		}
		CHECK( minNormalAlign > 0.998 );
		std::cout << "[PASS] 4A. Loop SubD (ico L3): tris=" << r3.mesh.triangleCount()
				  << ", nonManifold=" << r3.audit.nonManifoldEdgeCount << ", radialCV=" << cv3
				  << ", minLimitNormalDot=" << minNormalAlign << "\n";
	}

	// B. Catmull-Clark SubD on coarse quad torus (8x6 -> L3) -> smooth torus with 0 non-manifold edges.
	const PolygonMesh coarseTorus = makeTorusQuadMesh( 2.0f, 0.5f, 8u, 6u );
	const auto ccTorus = eng.subdivideCatmullClark( coarseTorus, 3u );
	CHECK( static_cast<bool>( ccTorus ) );
	if ( ccTorus ) {
		const auto& r = ccTorus.value();
		CHECK( r.quadMesh.faceCount() == 48u * 64u );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.boundaryEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 0 );
		CHECK( r.audit.nonFiniteCount == 0u );

		// Compare Catmull-Clark eigen-limit normals against analytic torus outward normals
		// about the exact cubic B-spline limit major centerline R_lim = R * (2 + cos(2*pi/N)) / 3.
		const double rMajorLimit = 2.0 * ( 2.0 + std::cos( 2.0 * kPi / 8.0 ) ) / 3.0;
		double meanAlign = 0.0;
		for ( size_t i = 0u; i < r.quadMesh.positions.size(); ++i ) {
			const auto& p = r.quadMesh.positions[i];
			const auto& n = r.quadMesh.normals[i];
			const double nLen = std::sqrt( static_cast<double>( n.x ) * n.x + static_cast<double>( n.y ) * n.y +
										   static_cast<double>( n.z ) * n.z );
			CHECK_NEAR( nLen, 1.0, 1e-4 );
			const double rho = std::hypot( static_cast<double>( p.x ), static_cast<double>( p.y ) );
			const double cx = ( rho > 1e-9 ) ? ( rMajorLimit * p.x / rho ) : rMajorLimit;
			const double cy = ( rho > 1e-9 ) ? ( rMajorLimit * p.y / rho ) : 0.0;
			const double dx = p.x - cx;
			const double dy = p.y - cy;
			const double dz = p.z;
			const double dl = std::sqrt( dx * dx + dy * dy + dz * dz );
			meanAlign += ( dx * n.x + dy * n.y + dz * n.z ) / std::max( dl, 1e-9 );
		}
		meanAlign /= static_cast<double>( r.quadMesh.positions.size() );
		CHECK( meanAlign > 0.99 );
		std::cout << "[PASS] 4B. Catmull-Clark SubD (torus L3): quads=" << r.quadMesh.faceCount()
				  << ", nonManifold=" << r.audit.nonManifoldEdgeCount << ", chi=" << r.audit.eulerCharacteristic
				  << ", meanLimitNormalDot=" << meanAlign << "\n";
	}

	// C. Sharp crease weights: creased cube top rim stays strictly at z=+1.0, corners pinned at (±1,±1,+1).
	const PolygonMesh smoothBox = makeBoxQuadMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	PolygonMesh creasedBox = smoothBox;
	// Top loop + vertical corner edges infinitely sharp -> 4 top corners pinned at exact (±1,±1,+1).
	creasedBox.creases = {
		{ 4u, 5u, 10.0f }, { 5u, 6u, 10.0f }, { 6u, 7u, 10.0f }, { 7u, 4u, 10.0f }, { 0u, 4u, 10.0f },
		{ 1u, 5u, 10.0f }, { 2u, 6u, 10.0f }, { 3u, 7u, 10.0f }, { 0u, 1u, 1.5f }, // Semi-sharp crease that
																				   // softens after 2 levels.
	};
	const auto ccSmooth = eng.subdivideCatmullClark( smoothBox, 2u );
	const auto ccSmoothL3 = eng.subdivideCatmullClark( smoothBox, 3u );
	const auto ccCreased = eng.subdivideCatmullClark( creasedBox, 2u );
	CHECK( static_cast<bool>( ccSmooth ) && static_cast<bool>( ccSmoothL3 ) && static_cast<bool>( ccCreased ) );
	if ( ccSmooth && ccSmoothL3 && ccCreased ) {
		const auto& rs = ccSmooth.value();
		const auto& rs3 = ccSmoothL3.value();
		const auto& rc = ccCreased.value();
		CHECK( rs.audit.isWatertight && rs.audit.nonManifoldEdgeCount == 0u );
		CHECK( rs3.audit.isWatertight && rs3.audit.nonManifoldEdgeCount == 0u );
		CHECK( rc.audit.isWatertight && rc.audit.nonManifoldEdgeCount == 0u );
		const Bounds3 smoothBounds = rs.triangleMesh.bounds();
		const Bounds3 smoothBoundsL3 = rs3.triangleMesh.bounds();
		const Bounds3 creasedBounds = rc.triangleMesh.bounds();
		CHECK_NEAR( smoothBounds.max.z, 253.0 / 288.0, 1e-4 );
		CHECK( smoothBoundsL3.max.z < 0.85f );
		CHECK_NEAR( creasedBounds.max.z, 1.0, 1e-4 );
		// Original vertices 4,5,6,7 stay at exact corners (±1,±1,+1).
		for ( uint32_t vi = 4u; vi <= 7u; ++vi ) {
			const auto& p = rc.quadMesh.positions[vi];
			CHECK_NEAR( std::abs( p.x ), 1.0, 1e-4 );
			CHECK_NEAR( std::abs( p.y ), 1.0, 1e-4 );
			CHECK_NEAR( p.z, 1.0, 1e-4 );
		}
		CHECK( !rc.quadMesh.creases.empty() );
		std::cout << "[PASS] 4C. Catmull-Clark sharp creases: smoothMaxZ=" << smoothBounds.max.z
				  << ", creasedMaxZ=" << creasedBounds.max.z
				  << ", propagatedCreaseEdges=" << rc.quadMesh.creases.size() << "\n";
	}
}

// 5. NURBS Curves & Surfaces: Rational Circle, Analytic Derivatives, Boehm Knot Insertion, Adaptive
// Tessellation.
void testNurbsCurvesAndSurfaces( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	// A. Rational quadratic NURBS unit circle -> exact unit radius (< 1e-5) & analytic tangent.
	const NurbsCurve circle = makeNurbsCircle( 1.0 );
	double maxRadiusErr = 0.0;
	double maxOrthoErr = 0.0;
	double maxDerivFdErr = 0.0;
	double maxDerivAnalyticErr = 0.0;
	const double h = std::max( eng.config().nurbsDerivativeStepEpsilon, 1e-4 );
	const double wArc = 1.0 / std::sqrt( 2.0 );

	for ( int k = 0; k <= 200; ++k ) {
		const double u = static_cast<double>( k ) / 200.0;
		const auto sRes = eng.evaluateNurbsCurve( circle, u );
		CHECK( static_cast<bool>( sRes ) );
		if ( !sRes ) {
			continue;
		}
		const auto& s = sRes.value();
		const double r = std::hypot( static_cast<double>( s.position.x ), static_cast<double>( s.position.y ) );
		maxRadiusErr = std::max( maxRadiusErr, std::abs( r - 1.0 ) );
		const double ortho = std::abs( static_cast<double>( s.position.x ) * s.tangent.x +
									   static_cast<double>( s.position.y ) * s.tangent.y );
		maxOrthoErr = std::max( maxOrthoErr, ortho );
		CHECK_NEAR( s.position.z, 0.0, 1e-6 );

		// Independent closed-form rational derivative on first quadrant u in (0, 0.25).
		if ( u > 0.005 && u < 0.245 ) {
			const double t = 4.0 * u;
			const double b0 = ( 1.0 - t ) * ( 1.0 - t );
			const double b1 = 2.0 * t * ( 1.0 - t );
			const double b2 = t * t;
			const double db0 = -8.0 * ( 1.0 - t );
			const double db1 = 8.0 * ( 1.0 - 2.0 * t );
			const double db2 = 8.0 * t;
			const double ax = b0 + wArc * b1;
			const double ay = wArc * b1 + b2;
			const double ww = b0 + wArc * b1 + b2;
			const double dax = db0 + wArc * db1;
			const double day = wArc * db1 + db2;
			const double dww = db0 + wArc * db1 + db2;
			const double px = ax / ww;
			const double py = ay / ww;
			const double exDx = ( dax - px * dww ) / ww;
			const double exDy = ( day - py * dww ) / ww;
			const double aErr = std::hypot( static_cast<double>( s.derivative.x ) - exDx,
											static_cast<double>( s.derivative.y ) - exDy );
			maxDerivAnalyticErr = std::max( maxDerivAnalyticErr, aErr );
		}

		// Finite-difference derivative check strictly inside C^1 spans (away from C^0 double knots).
		if ( u > 0.02 && u < 0.98 && std::abs( std::fmod( u, 0.25 ) ) > 0.01 &&
			 std::abs( std::fmod( u, 0.25 ) - 0.25 ) > 0.01 ) {
			const auto sp = eng.evaluateNurbsCurve( circle, u + h );
			const auto sm = eng.evaluateNurbsCurve( circle, u - h );
			if ( sp && sm ) {
				const double fdx =
					( static_cast<double>( sp.value().position.x ) - sm.value().position.x ) / ( 2.0 * h );
				const double fdy =
					( static_cast<double>( sp.value().position.y ) - sm.value().position.y ) / ( 2.0 * h );
				const double err = std::hypot( static_cast<double>( s.derivative.x ) - fdx,
											   static_cast<double>( s.derivative.y ) - fdy );
				maxDerivFdErr = std::max( maxDerivFdErr, err );
			}
		}
	}
	CHECK( maxRadiusErr < 1e-5 );
	CHECK( maxOrthoErr < 1e-5 );
	CHECK( maxDerivAnalyticErr < 1e-5 );
	CHECK( maxDerivFdErr < 1e-3 );

	// B. Boehm's knot insertion preserves exact circle geometry.
	const auto ins1 = eng.insertNurbsCurveKnot( circle, 0.125, 1u );
	CHECK( static_cast<bool>( ins1 ) );
	const auto ins2 = ins1 ? eng.insertNurbsCurveKnot( ins1.value(), 0.625, 2u )
						   : procErr<NurbsCurve>( kProcInvalidParameter, "" );
	CHECK( static_cast<bool>( ins2 ) );
	double maxBoehmErr = 0.0;
	if ( ins2 ) {
		CHECK( ins2.value().controlPoints.size() == circle.controlPoints.size() + 3u );
		CHECK( ins2.value().knots.size() == circle.knots.size() + 3u );
		for ( int k = 0; k <= 100; ++k ) {
			const double u = static_cast<double>( k ) / 100.0;
			const auto a = eng.evaluateNurbsCurve( circle, u );
			const auto b = eng.evaluateNurbsCurve( ins2.value(), u );
			if ( a && b ) {
				const double d = std::sqrt(
					std::pow( static_cast<double>( a.value().position.x ) - b.value().position.x, 2.0 ) +
					std::pow( static_cast<double>( a.value().position.y ) - b.value().position.y, 2.0 ) +
					std::pow( static_cast<double>( a.value().position.z ) - b.value().position.z, 2.0 ) );
				maxBoehmErr = std::max( maxBoehmErr, d );
			}
		}
		CHECK( maxBoehmErr < 1e-5 );
	}

	// C. Adaptive curvature tessellation: tighter flatness epsilon produces strictly more curve samples.
	const auto coarseTess = eng.tessellateNurbsCurve( circle );
	RuntimeProceduralGeometryConfig fineCfg = eng.config();
	fineCfg.nurbsAdaptiveFlatnessEpsilon = 1e-4;
	RuntimeProceduralGeometryEngine fineEng( fineCfg );
	const auto fineTess = fineEng.tessellateNurbsCurve( circle );
	CHECK( static_cast<bool>( coarseTess ) && static_cast<bool>( fineTess ) );
	if ( coarseTess && fineTess ) {
		CHECK( fineTess.value().samples.size() > coarseTess.value().samples.size() );
	}

	// D. Tensor-product NURBS torus surface evaluation, analytic normals, knot insertion U/V & tessellation.
	const NurbsSurface torus = makeNurbsTorus( 2.0, 0.5 );
	const auto insU = eng.insertNurbsSurfaceKnotU( torus, 0.125, 1u );
	const auto insUV = insU ? eng.insertNurbsSurfaceKnotV( insU.value(), 0.375, 1u )
							: procErr<NurbsSurface>( kProcInvalidParameter, "" );
	CHECK( static_cast<bool>( insUV ) );
	double maxSurfImplicitErr = 0.0;
	double maxSurfNormalErr = 0.0;
	double maxSurfBoehmErr = 0.0;
	for ( int iu = 0; iu <= 16; ++iu ) {
		for ( int iv = 0; iv <= 16; ++iv ) {
			const double u = static_cast<double>( iu ) / 16.0;
			const double v = static_cast<double>( iv ) / 16.0;
			const auto sA = eng.evaluateNurbsSurface( torus, u, v );
			CHECK( static_cast<bool>( sA ) );
			if ( !sA ) {
				continue;
			}
			const auto& p = sA.value().position;
			const auto& n = sA.value().normal;
			const double rho = std::hypot( static_cast<double>( p.x ), static_cast<double>( p.y ) );
			const double tubeR = std::hypot( rho - 2.0, static_cast<double>( p.z ) );
			maxSurfImplicitErr = std::max( maxSurfImplicitErr, std::abs( tubeR - 0.5 ) );
			const double cx = 2.0 * p.x / std::max( rho, 1e-9 );
			const double cy = 2.0 * p.y / std::max( rho, 1e-9 );
			const double anx = ( p.x - cx ) / 0.5;
			const double any = ( p.y - cy ) / 0.5;
			const double anz = p.z / 0.5;
			const double nDot = anx * n.x + any * n.y + anz * n.z;
			maxSurfNormalErr = std::max( maxSurfNormalErr, std::abs( 1.0 - nDot ) );

			if ( insUV ) {
				const auto sB = eng.evaluateNurbsSurface( insUV.value(), u, v );
				if ( sB ) {
					const double d =
						std::sqrt( std::pow( static_cast<double>( p.x ) - sB.value().position.x, 2.0 ) +
								   std::pow( static_cast<double>( p.y ) - sB.value().position.y, 2.0 ) +
								   std::pow( static_cast<double>( p.z ) - sB.value().position.z, 2.0 ) );
					maxSurfBoehmErr = std::max( maxSurfBoehmErr, d );
				}
			}
		}
	}
	CHECK( maxSurfImplicitErr < 1e-5 );
	CHECK( maxSurfNormalErr < 1e-4 );
	CHECK( maxSurfBoehmErr < 1e-5 );

	const auto surfTess = eng.tessellateNurbsSurface( torus );
	CHECK( static_cast<bool>( surfTess ) );
	if ( surfTess ) {
		CHECK( surfTess.value().mesh.allFinite() );
		CHECK( surfTess.value().audit.nonManifoldEdgeCount == 0u );
		CHECK( surfTess.value().mesh.triangleCount() >= 128u );
	}
	std::cout << "[PASS] 5. NURBS circle maxRadiusErr=" << std::scientific << maxRadiusErr
			  << ", boehmErr=" << maxBoehmErr << ", torusSurfErr=" << maxSurfImplicitErr
			  << ", torusNormalErr=" << maxSurfNormalErr << std::fixed << "\n";
}

// 6. Hermite Dual-Contouring SDF Mesher: Sharp 90-Degree Cube Corners (< 1e-3) + Curved SDF.
void testDualContouringSdf( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	// A. Sharp cube [-1, 1]^3 on misaligned grid [-1.55, 1.55]^3 (corners sit strictly inside cells!).
	const DualContouringParams cubeParams{
		Bounds3{ { -1.55f, -1.55f, -1.55f }, { 1.55f, 1.55f, 1.55f } },
		16u,
		16u,
		16u,
	};
	const auto dcCube = eng.dualContourSdf(
		[]( double x, double y, double z ) { return exactBoxSdf( x, y, z, 1.0, 1.0, 1.0 ); }, cubeParams );
	CHECK( static_cast<bool>( dcCube ) );
	if ( dcCube ) {
		const auto& r = dcCube.value();
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.isManifold );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.boundaryEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 2 );
		CHECK( r.audit.nonFiniteCount == 0u );
		CHECK( std::abs( r.audit.signedVolume - 8.0 ) / 8.0 < 0.005 );

		// Verify ALL 8 sharp 90-degree corners (±1, ±1, ±1) are recovered within < 1e-3!
		double worstCornerErr = 0.0;
		for ( int sx : { -1, 1 } ) {
			for ( int sy : { -1, 1 } ) {
				for ( int sz : { -1, 1 } ) {
					double bestDist = std::numeric_limits<double>::max();
					for ( const auto& v : r.quadMesh.positions ) {
						const double d = std::sqrt( std::pow( static_cast<double>( v.x ) - sx, 2.0 ) +
													std::pow( static_cast<double>( v.y ) - sy, 2.0 ) +
													std::pow( static_cast<double>( v.z ) - sz, 2.0 ) );
						bestDist = std::min( bestDist, d );
					}
					worstCornerErr = std::max( worstCornerErr, bestDist );
				}
			}
		}
		CHECK( worstCornerErr < 1e-3 );
		std::cout << "[PASS] 6A. Dual-Contouring sharp cube (misaligned): worstCornerErr=" << std::scientific
				  << worstCornerErr << std::fixed << ", vol=" << r.audit.signedVolume
				  << " (exact=8.0), watertight=" << r.audit.isWatertight << ", quads=" << r.quadMesh.faceCount()
				  << "\n";
	}

	// B. Grid-aligned sharp cube [-1, 1]^3 inside [-2, 2]^3 with analytic HermiteSample gradients.
	const DualContouringParams alignedParams{
		Bounds3{ { -2.0f, -2.0f, -2.0f }, { 2.0f, 2.0f, 2.0f } },
		16u,
		16u,
		16u,
	};
	const auto dcAligned = eng.dualContourSdf(
		[]( double x, double y, double z ) -> HermiteSample {
			HermiteSample hs{};
			hs.sdf = exactBoxSdf( x, y, z, 1.0, 1.0, 1.0 );
			const double ax = std::abs( x );
			const double ay = std::abs( y );
			const double az = std::abs( z );
			if ( ax >= ay && ax >= az ) {
				hs.normal = { x >= 0.0 ? 1.0f : -1.0f, 0.0f, 0.0f };
			} else if ( ay >= az ) {
				hs.normal = { 0.0f, y >= 0.0 ? 1.0f : -1.0f, 0.0f };
			} else {
				hs.normal = { 0.0f, 0.0f, z >= 0.0 ? 1.0f : -1.0f };
			}
			hs.hasAnalyticNormal = true;
			return hs;
		},
		alignedParams );
	CHECK( static_cast<bool>( dcAligned ) );
	if ( dcAligned ) {
		const auto& r = dcAligned.value();
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		double worstCornerErr = 0.0;
		for ( int sx : { -1, 1 } ) {
			for ( int sy : { -1, 1 } ) {
				for ( int sz : { -1, 1 } ) {
					double bestDist = std::numeric_limits<double>::max();
					for ( const auto& v : r.quadMesh.positions ) {
						const double d = std::sqrt( std::pow( static_cast<double>( v.x ) - sx, 2.0 ) +
													std::pow( static_cast<double>( v.y ) - sy, 2.0 ) +
													std::pow( static_cast<double>( v.z ) - sz, 2.0 ) );
						bestDist = std::min( bestDist, d );
					}
					worstCornerErr = std::max( worstCornerErr, bestDist );
				}
			}
		}
		CHECK( worstCornerErr < 1e-3 );
		std::cout << "[PASS] 6B. Dual-Contouring sharp cube (grid-aligned Hermite): worstCornerErr="
				  << std::scientific << worstCornerErr << std::fixed << ", vol=" << r.audit.signedVolume
				  << "\n";
	}

	// C. Curved implicit sphere SDF (R = 1.0): watertight, chi = 2, volume within < 1% of 4/3 pi.
	const auto dcSphere = eng.dualContourSdf(
		[]( double x, double y, double z ) -> HermiteSample {
			const double r = std::sqrt( x * x + y * y + z * z );
			HermiteSample hs{};
			hs.sdf = r - 1.0;
			if ( r > 1e-9 ) {
				hs.normal = { static_cast<float>( x / r ), static_cast<float>( y / r ),
							  static_cast<float>( z / r ) };
				hs.hasAnalyticNormal = true;
			}
			return hs;
		},
		DualContouringParams{ Bounds3{ { -1.4f, -1.4f, -1.4f }, { 1.4f, 1.4f, 1.4f } }, 24u, 24u, 24u } );
	CHECK( static_cast<bool>( dcSphere ) );
	if ( dcSphere ) {
		const auto& r = dcSphere.value();
		const double exactSphereVol = ( 4.0 / 3.0 ) * kPi;
		const double relErr = std::abs( r.audit.signedVolume - exactSphereVol ) / exactSphereVol;
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 2 );
		CHECK( relErr < 0.01 );
		std::cout << "[PASS] 6C. Dual-Contouring sphere SDF: vol=" << r.audit.signedVolume
				  << " (exact=" << exactSphereVol << ", err=" << ( relErr * 100.0 )
				  << "%), chi=" << r.audit.eulerCharacteristic << "\n";
	}
}

// 7. Automatic UV Chart Segmentation, Planar/LSCM Projection & Skyline Packing.
void testAutomaticUvUnwrapping( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	auto verifyAtlas = [&]( const char* label, const ProceduralMesh& mesh, UvProjectionMode mode ) {
		const auto uvRes = eng.unwrapAndPackUvs( mesh, mode );
		CHECK( static_cast<bool>( uvRes ) );
		if ( !uvRes ) {
			return;
		}
		const auto& r = uvRes.value();
		CHECK( r.mesh.triangleCount() == mesh.triangleCount() );
		CHECK( r.mesh.allFinite() );
		CHECK( r.outOfBoundsUvCount == 0u );
		CHECK( r.overlappingChartPairs == 0u );
		CHECK( !r.charts.empty() );
		CHECK( r.atlasEfficiency > 0.20f );

		// Independent brute-force verification of every vertex UV in [0,1]^2 and every chart pair disjoint.
		uint32_t oob = 0u;
		for ( const auto& v : r.mesh.vertices ) {
			if ( !std::isfinite( v.u ) || !std::isfinite( v.v ) || v.u < 0.0f || v.u > 1.0f || v.v < 0.0f ||
				 v.v > 1.0f ) {
				++oob;
			}
		}
		CHECK( oob == 0u );

		uint32_t overlaps = 0u;
		for ( size_t i = 0u; i < r.charts.size(); ++i ) {
			const auto& a = r.charts[i];
			CHECK( a.minU >= 0.0f && a.maxU <= 1.0f && a.minV >= 0.0f && a.maxV <= 1.0f );
			CHECK( a.minU <= a.maxU && a.minV <= a.maxV );
			for ( size_t j = i + 1u; j < r.charts.size(); ++j ) {
				const auto& b = r.charts[j];
				const bool sep = ( a.maxU <= b.minU + 1e-6f ) || ( b.maxU <= a.minU + 1e-6f ) ||
								 ( a.maxV <= b.minV + 1e-6f ) || ( b.maxV <= a.minV + 1e-6f );
				if ( !sep ) {
					++overlaps;
				}
			}
		}
		CHECK( overlaps == 0u );

		// Determinism check.
		const auto uvRepeat = eng.unwrapAndPackUvs( mesh, mode );
		CHECK( static_cast<bool>( uvRepeat ) && meshesBitIdentical( r.mesh, uvRepeat.value().mesh ) );

		std::cout << "[PASS] 7. UV Unwrap (" << label << "): charts=" << r.charts.size() << ", oob=" << oob
				  << ", overlaps=" << overlaps << ", eff=" << r.atlasEfficiency
				  << ", maxAngleDist=" << r.maxAngleDistortion << ", maxAreaDist=" << r.maxAreaDistortion
				  << "\n";
	};

	const ProceduralMesh box = makeBoxMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	const ProceduralMesh sphere = makeIcoSphereMesh( { 0.0f, 0.0f, 0.0f }, 1.0f, 2u );
	const ProceduralMesh torus = makeTorusQuadMesh( 2.0f, 0.5f, 12u, 8u ).toTriangleMesh( false );

	verifyAtlas( "Box/Planar", box, kUvProjectionPlanar );
	verifyAtlas( "Sphere/LSCM", sphere, kUvProjectionLscm );
	verifyAtlas( "Torus/AutoBest", torus, kUvProjectionAutoBest );
}

// 8. Manifold Audit, Vertex Welding & Garland-Heckbert QEM Mesh Decimation.
void testManifoldAuditWeldAndQem( const engine::geometry::procedural::RuntimeProceduralGeometryEngine& eng ) {
	using namespace engine::geometry::procedural;

	// A. Unwelded box (36 separate verts) -> weldVertices -> exact 8 verts, watertight, chi = 2.
	const ProceduralMesh cleanBox = makeBoxMesh( { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } );
	ProceduralMesh unweldedBox{};
	for ( const uint32_t idx : cleanBox.indices ) {
		unweldedBox.indices.push_back( static_cast<uint32_t>( unweldedBox.vertices.size() ) );
		unweldedBox.vertices.push_back( cleanBox.vertices[idx] );
	}
	const auto preAudit = eng.auditMesh( unweldedBox );
	CHECK( static_cast<bool>( preAudit ) && !preAudit.value().isWatertight &&
		   preAudit.value().boundaryEdgeCount == 36u );

	const auto weldedRes = eng.weldVertices( unweldedBox );
	CHECK( static_cast<bool>( weldedRes ) );
	if ( weldedRes ) {
		const auto postAudit = eng.auditMesh( weldedRes.value() );
		CHECK( static_cast<bool>( postAudit ) );
		if ( postAudit ) {
			CHECK( postAudit.value().usedVertexCount == 8u );
			CHECK( postAudit.value().triangleCount == 12u );
			CHECK( postAudit.value().edgeCount == 18u );
			CHECK( postAudit.value().boundaryEdgeCount == 0u );
			CHECK( postAudit.value().nonManifoldEdgeCount == 0u );
			CHECK( postAudit.value().eulerCharacteristic == 2 );
			CHECK( postAudit.value().isWatertight );
			CHECK_NEAR( postAudit.value().signedVolume, 8.0, 1e-4 );
		}
	}

	// Non-manifold audit detection (3 triangles sharing 1 edge).
	ProceduralMesh nonManifold{};
	nonManifold.vertices.resize( 5u );
	nonManifold.vertices[0].px = 0.0f;
	nonManifold.vertices[0].py = 0.0f;
	nonManifold.vertices[0].pz = 0.0f;
	nonManifold.vertices[1].px = 1.0f;
	nonManifold.vertices[1].py = 0.0f;
	nonManifold.vertices[1].pz = 0.0f;
	nonManifold.vertices[2].px = 0.5f;
	nonManifold.vertices[2].py = 1.0f;
	nonManifold.vertices[2].pz = 0.0f;
	nonManifold.vertices[3].px = 0.5f;
	nonManifold.vertices[3].py = 0.0f;
	nonManifold.vertices[3].pz = 1.0f;
	nonManifold.vertices[4].px = 0.5f;
	nonManifold.vertices[4].py = -1.0f;
	nonManifold.vertices[4].pz = 0.0f;
	nonManifold.indices = { 0u, 1u, 2u, 0u, 1u, 3u, 0u, 1u, 4u };
	const auto nmAudit = eng.auditMesh( nonManifold );
	CHECK( static_cast<bool>( nmAudit ) && nmAudit.value().nonManifoldEdgeCount == 1u &&
		   !nmAudit.value().isManifold );

	// B. QEM decimation on closed watertight sphere (1280 tris -> target 320 tris).
	const ProceduralMesh hiSphere = makeIcoSphereMesh( { 0.0f, 0.0f, 0.0f }, 1.0f, 3u );
	const Bounds3 origBounds = hiSphere.bounds();
	const auto qemSphere = eng.decimateQem( hiSphere, 320u, true );
	CHECK( static_cast<bool>( qemSphere ) );
	if ( qemSphere ) {
		const auto& r = qemSphere.value();
		CHECK( r.originalTriangles == 1280u );
		CHECK( r.finalTriangles <= 320u && r.finalTriangles >= 316u );
		CHECK( r.audit.isWatertight );
		CHECK( r.audit.isManifold );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.nonManifoldVertexCount == 0u );
		CHECK( r.audit.boundaryEdgeCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 2 );
		CHECK( r.audit.nonFiniteCount == 0u );

		const Bounds3 decBounds = r.mesh.bounds();
		CHECK_NEAR( decBounds.min.x, origBounds.min.x, 0.04 );
		CHECK_NEAR( decBounds.max.x, origBounds.max.x, 0.04 );
		CHECK_NEAR( decBounds.min.y, origBounds.min.y, 0.04 );
		CHECK_NEAR( decBounds.max.y, origBounds.max.y, 0.04 );
		CHECK_NEAR( decBounds.min.z, origBounds.min.z, 0.04 );
		CHECK_NEAR( decBounds.max.z, origBounds.max.z, 0.04 );

		const auto qemRepeat = eng.decimateQem( hiSphere, 320u, true );
		CHECK( static_cast<bool>( qemRepeat ) && meshesBitIdentical( r.mesh, qemRepeat.value().mesh ) );
		std::cout << "[PASS] 8A. QEM decimation (sphere 1280 -> " << r.finalTriangles
				  << " tris): watertight=" << r.audit.isWatertight << ", chi=" << r.audit.eulerCharacteristic
				  << ", maxErr=" << std::scientific << r.maxCollapseError << std::fixed << "\n";
	}

	// C. QEM decimation on open-boundary heightfield grid (200 tris -> target 50 tris,
	// preserveBoundaries=true).
	ProceduralMesh patch{};
	constexpr uint32_t kGrid = 10u;
	patch.vertices.resize( ( kGrid + 1u ) * ( kGrid + 1u ) );
	for ( uint32_t iy = 0u; iy <= kGrid; ++iy ) {
		for ( uint32_t ix = 0u; ix <= kGrid; ++ix ) {
			const float x = 2.0f * static_cast<float>( ix ) / static_cast<float>( kGrid );
			const float y = 2.0f * static_cast<float>( iy ) / static_cast<float>( kGrid );
			const float z = 0.25f * std::sin( static_cast<float>( kPi ) * 0.5f * x ) *
							std::sin( static_cast<float>( kPi ) * 0.5f * y );
			auto& gv = patch.vertices[iy * ( kGrid + 1u ) + ix];
			gv.px = x;
			gv.py = y;
			gv.pz = z;
		}
	}
	for ( uint32_t iy = 0u; iy < kGrid; ++iy ) {
		for ( uint32_t ix = 0u; ix < kGrid; ++ix ) {
			const uint32_t v00 = iy * ( kGrid + 1u ) + ix;
			const uint32_t v10 = v00 + 1u;
			const uint32_t v01 = v00 + ( kGrid + 1u );
			const uint32_t v11 = v01 + 1u;
			patch.indices.insert( patch.indices.end(), { v00, v10, v11, v00, v11, v01 } );
		}
	}
	patch.recomputeSmoothNormals();
	patch.recomputeTangents();

	const auto qemPatch = eng.decimateQem( patch, 50u, true );
	CHECK( static_cast<bool>( qemPatch ) );
	if ( qemPatch ) {
		const auto& r = qemPatch.value();
		CHECK( r.finalTriangles <= 50u );
		CHECK( r.audit.isManifold );
		CHECK( r.audit.nonManifoldEdgeCount == 0u );
		CHECK( r.audit.nonManifoldVertexCount == 0u );
		CHECK( r.audit.eulerCharacteristic == 1 );
		CHECK( r.audit.nonFiniteCount == 0u );
		const Bounds3 pb = r.mesh.bounds();
		CHECK_NEAR( pb.min.x, 0.0, 1e-4 );
		CHECK_NEAR( pb.max.x, 2.0, 1e-4 );
		CHECK_NEAR( pb.min.y, 0.0, 1e-4 );
		CHECK_NEAR( pb.max.y, 2.0, 1e-4 );
		std::cout << "[PASS] 8B. QEM decimation (open patch 200 -> " << r.finalTriangles
				  << " tris): manifold=" << r.audit.isManifold << ", chi=" << r.audit.eulerCharacteristic
				  << ", bounds=[" << pb.min.x << "," << pb.max.x << "]x[" << pb.min.y << "," << pb.max.y
				  << "]\n";
	}
}

} // namespace

int main() {
	using namespace engine::core;
	using namespace engine::geometry::procedural;

	testAbiAndMetalGpu();
	testMirroredConfigAndZeroCost();

	ConfigRegistry reg;
	auto cfgRes = RuntimeProceduralGeometryConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		std::cerr << "[FAIL] Cannot load default config: " << cfgRes.error().format() << "\n";
		return 1;
	}

	const RuntimeProceduralGeometryEngine eng( *cfgRes.value() );
	testCsgBooleans( eng );
	testSubdivisionSurfaces( eng );
	testNurbsCurvesAndSurfaces( eng );
	testDualContouringSdf( eng );
	testAutomaticUvUnwrapping( eng );
	testManifoldAuditWeldAndQem( eng );

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] RuntimeProceduralGeometryTest completed with " << gFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "[PASS] RuntimeProceduralGeometryTest: ALL CHECKS PASSED (0 failures)\n";
	return 0;
}
