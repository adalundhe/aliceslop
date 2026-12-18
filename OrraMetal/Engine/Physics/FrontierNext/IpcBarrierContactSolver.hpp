#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_HPP
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_HPP

// ============================================================================
// OrraMetal Incremental Potential Contact (IPC) Barrier Contact Solver
// Pure C++20 CPU Reference + Tight-Inclusion CCD + Live Metal 3.1 Dispatcher
//
// Guarantees:
//   - Provably intersection-free trajectories via Tight-Inclusion CCD
//     (Wang et al., SIGGRAPH 2021) multilinear corner-bound interval filter
//     returning conservative alpha_toi in (0, 1] with strict d(x + a*dx) > 0.
//   - Smooth C^2 IPC log-barrier b(d, dHat) = -(d - dHat)^2 * ln(d / dHat)
//     with exact analytical b'(d), b''(d), and SPD-projected Hessians.
//   - Smooth C^1/C^2 lagged Coulomb friction mollifier f0(u) eliminating
//     stick-slip jitter.
//   - Zero steady-state heap allocations during step() and evaluateContacts().
//   - Exact CPU <-> Metal 3.1 GPU parity (< 1e-4 across 100% of elements).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/IpcBarrierContactSolver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::physics::frontier {

// Strict mirrored schema for OrraMetal/Engine/Config/Physics/FrontierNext/ipc_barrier_contact_solver_config.json.
struct IpcBarrierContactSolverConfig {
	bool enabled = true;
	float dHatM = 0.005f;
	float barrierStiffness = 1.0e5f;
	float frictionCoeff = 0.45f;
	float frictionEpsVMps = 0.01f;
	float ccdSafetyFactor = 0.8f;
	float ccdToiTolerance = 1.0e-6f;
	float edgeMollifierEps = 1.0e-3f;
	float spdFloor = 1.0e-6f;
	float minDistanceFloorM = 1.0e-7f;
	float spatialHashCellSizeM = 0.05f;
	uint32_t substepsPerFrame = 4u;
	uint32_t newtonIterations = 8u;
	uint32_t maxCcdSubdivisions = 256u;
	uint32_t maxVertices = 8192u;
	uint32_t maxTriangles = 16384u;
	uint32_t maxEdges = 24576u;
	uint32_t maxContactPairs = 32768u;
	uint32_t hashBucketCount = 4096u;
	uint32_t bucketCapacity = 32u;
	uint32_t maxCellSpan = 8u;
	bool enableFriction = true;
	bool enableEdgeMollifier = true;
	bool enableSelfCollision = true;
	bool verifyExactAllPairsClearance = false;

	[[nodiscard]] bool operator==( const IpcBarrierContactSolverConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return dHatM > 0.0f && barrierStiffness >= 0.0f && frictionCoeff >= 0.0f && frictionEpsVMps > 0.0f &&
			   ccdSafetyFactor > 0.0f && ccdSafetyFactor < 1.0f && ccdToiTolerance > 0.0f &&
			   edgeMollifierEps >= 0.0f && spdFloor >= 0.0f && minDistanceFloorM > 0.0f &&
			   spatialHashCellSizeM > 0.0f && substepsPerFrame >= 1u && newtonIterations >= 1u &&
			   maxCcdSubdivisions >= 16u && maxVertices >= 16u && maxTriangles >= 1u && maxEdges >= 1u &&
			   maxContactPairs >= 16u && hashBucketCount >= 64u &&
			   ( hashBucketCount & ( hashBucketCount - 1u ) ) == 0u && bucketCapacity >= 4u && maxCellSpan >= 1u;
	}

	[[nodiscard]] static engine::core::ConfigResult<IpcBarrierContactSolverConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		IpcBarrierContactSolverConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.dHatM = r.requireFloat( "d_hat_m", 1.0e-6f, 2.0f );
		c.barrierStiffness = r.requireFloat( "barrier_stiffness", 0.0f, 1.0e12f );
		c.frictionCoeff = r.requireFloat( "friction_coeff", 0.0f, 5.0f );
		c.frictionEpsVMps = r.requireFloat( "friction_eps_v_mps", 1.0e-6f, 10.0f );
		c.ccdSafetyFactor = r.requireFloat( "ccd_safety_factor", 0.1f, 0.99f );
		c.ccdToiTolerance = r.requireFloat( "ccd_toi_tolerance", 1.0e-9f, 1.0e-2f );
		c.edgeMollifierEps = r.requireFloat( "edge_mollifier_eps", 0.0f, 1.0f );
		c.spdFloor = r.requireFloat( "spd_floor", 0.0f, 1.0e5f );
		c.minDistanceFloorM = r.requireFloat( "min_distance_floor_m", 1.0e-9f, 1.0e-2f );
		c.spatialHashCellSizeM = r.requireFloat( "spatial_hash_cell_size_m", 1.0e-4f, 100.0f );
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 128u );
		c.newtonIterations = r.requireUint( "newton_iterations", 1u, 256u );
		c.maxCcdSubdivisions = r.requireUint( "max_ccd_subdivisions", 16u, 8192u );
		c.maxVertices = r.requireUintAtLeast( "max_vertices", 16u );
		c.maxTriangles = r.requireUintAtLeast( "max_triangles", 1u );
		c.maxEdges = r.requireUintAtLeast( "max_edges", 1u );
		c.maxContactPairs = r.requireUintAtLeast( "max_contact_pairs", 16u );
		c.hashBucketCount = r.requirePowerOfTwoUint( "hash_bucket_count", 64u, 1048576u );
		c.bucketCapacity = r.requireUint( "bucket_capacity", 4u, 128u );
		c.maxCellSpan = r.requireUint( "max_cell_span", 1u, 64u );
		c.enableFriction = r.requireBool( "enable_friction" );
		c.enableEdgeMollifier = r.requireBool( "enable_edge_mollifier" );
		c.enableSelfCollision = r.requireBool( "enable_self_collision" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<IpcBarrierContactSolverConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<IpcBarrierContactSolverConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const IpcBarrierContactSolverConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<IpcBarrierContactSolverConfig>( "Physics/FrontierNext/IpcBarrierContactSolver" );
	}
};

struct IpcElasticSpring {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	float restLengthM = 0.01f;
	float stiffnessNpm = 1000.0f;
};

struct IpcCcdQueryResult {
	bool hit = false;
	float toi = 1.0f;
	uint32_t subdivisionsUsed = 0u;
};

struct IpcStepTelemetry {
	uint32_t activePtPairs = 0u;
	uint32_t activeEePairs = 0u;
	uint32_t totalActivePairs = 0u;
	uint32_t overflowPairs = 0u;
	uint32_t interpenetrationCount = 0u;
	float minCcdToi = 1.0f;
	float minObservedDistanceM = std::numeric_limits<float>::infinity();
	float totalBarrierEnergyJ = 0.0f;
	float maxBarrierForceN = 0.0f;
	float maxFrictionForceN = 0.0f;
	uint32_t hashBucketOverflowCount = 0u;
};

// ============================================================================
// Tight-Inclusion Continuous Collision Detection (Wang et al., SIGGRAPH 2021)
// Exact double-precision multilinear corner-bound inclusion test + fixed-stack
// earliest-TOI min-heap (zero heap allocations, provably conservative!).
// ============================================================================

namespace ipc_ccd_detail {

struct IpcVec3d {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
};

[[nodiscard]] inline IpcVec3d toIpcVec3d( simd_float3 v ) noexcept {
	return IpcVec3d{ static_cast<double>( v.x ), static_cast<double>( v.y ), static_cast<double>( v.z ) };
}

[[nodiscard]] inline IpcVec3d operator+( IpcVec3d a, IpcVec3d b ) noexcept {
	return IpcVec3d{ a.x + b.x, a.y + b.y, a.z + b.z };
}

[[nodiscard]] inline IpcVec3d operator-( IpcVec3d a, IpcVec3d b ) noexcept {
	return IpcVec3d{ a.x - b.x, a.y - b.y, a.z - b.z };
}

[[nodiscard]] inline IpcVec3d operator*( IpcVec3d a, double s ) noexcept {
	return IpcVec3d{ a.x * s, a.y * s, a.z * s };
}

[[nodiscard]] inline double maxInfNorm( IpcVec3d a, IpcVec3d b ) noexcept {
	return std::max( { std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ) } );
}

template <typename NodeT, size_t kCap> class FixedMinTHeap {
public:
	[[nodiscard]] bool empty() const noexcept { return size_ == 0u; }
	[[nodiscard]] size_t size() const noexcept { return size_; }
	[[nodiscard]] bool canPush( size_t extra ) const noexcept { return size_ + extra <= kCap; }
	[[nodiscard]] double minT0() const noexcept { return size_ > 0u ? data_[0].t0 : 1.0; }

	void push( const NodeT& node ) noexcept {
		if ( size_ >= kCap ) {
			return;
		}
		size_t idx = size_++;
		data_[idx] = node;
		while ( idx > 0u ) {
			const size_t parent = ( idx - 1u ) >> 1u;
			if ( lessNode( data_[idx], data_[parent] ) ) {
				std::swap( data_[idx], data_[parent] );
				idx = parent;
			} else {
				break;
			}
		}
	}

	[[nodiscard]] NodeT pop() noexcept {
		const NodeT top = data_[0];
		--size_;
		if ( size_ > 0u ) {
			data_[0] = data_[size_];
			size_t idx = 0u;
			for ( ;; ) {
				const size_t left = ( idx << 1u ) + 1u;
				const size_t right = left + 1u;
				size_t smallest = idx;
				if ( left < size_ && lessNode( data_[left], data_[smallest] ) ) {
					smallest = left;
				}
				if ( right < size_ && lessNode( data_[right], data_[smallest] ) ) {
					smallest = right;
				}
				if ( smallest != idx ) {
					std::swap( data_[idx], data_[smallest] );
					idx = smallest;
				} else {
					break;
				}
			}
		}
		return top;
	}

private:
	// Strict min-heap on earliest t0 (preserving exact conservative lower bound minT0()),
	// with depth-first tie-breaking on narrower time/spatial boxes to prevent breadth-first stall.
	[[nodiscard]] static bool lessNode( const NodeT& a, const NodeT& b ) noexcept {
		if ( a.t0 != b.t0 ) {
			return a.t0 < b.t0;
		}
		if ( a.t1 != b.t1 ) {
			return a.t1 < b.t1;
		}
		return a.spatialSpan() < b.spatialSpan();
	}

	std::array<NodeT, kCap> data_{};
	size_t size_ = 0u;
};

// Axis-aligned (u, v) barycentric box clipped against the simplex constraint u + v <= 1
// (Wang et al., SIGGRAPH 2021 Tight Inclusion CCD). Avoids needle-triangle fan blowup when an
// impact falls on a subdivision vertex.
struct PtBox {
	double t0 = 0.0, t1 = 1.0;
	double u0 = 0.0, u1 = 1.0;
	double v0 = 0.0, v1 = 1.0;

	[[nodiscard]] double spatialSpan() const noexcept { return std::max( u1 - u0, v1 - v0 ); }
};

struct EeBox {
	double t0 = 0.0, t1 = 1.0;
	double s0 = 0.0, s1 = 1.0;
	double u0 = 0.0, u1 = 1.0;

	[[nodiscard]] double spatialSpan() const noexcept { return std::max( s1 - s0, u1 - u0 ); }
};

} // namespace ipc_ccd_detail

// Exact Tight-Inclusion Point-Triangle CCD on linear trajectory t in [0, 1].
// Guarantees conservative lower bound toi <= t_impact (0 false negatives, 0 heap allocs).
[[nodiscard]] inline IpcCcdQueryResult
ipcTightInclusionCcdPT( simd_float3 pStart, simd_float3 pEnd, simd_float3 aStart, simd_float3 aEnd,
						simd_float3 bStart, simd_float3 bEnd, simd_float3 cStart, simd_float3 cEnd,
						float minSeparationM = 0.0f, float toiTolerance = 1.0e-6f,
						uint32_t maxSubdivisions = 256u ) noexcept {
	using namespace ipc_ccd_detail;
	IpcCcdQueryResult result{};

	const IpcVec3d p0 = toIpcVec3d( pStart );
	const IpcVec3d dp = toIpcVec3d( pEnd ) - p0;
	const IpcVec3d a0 = toIpcVec3d( aStart );
	const IpcVec3d da = toIpcVec3d( aEnd ) - a0;
	const IpcVec3d b0 = toIpcVec3d( bStart );
	const IpcVec3d db = toIpcVec3d( bEnd ) - b0;
	const IpcVec3d c0 = toIpcVec3d( cStart );
	const IpcVec3d dc = toIpcVec3d( cEnd ) - c0;

	const double ms = std::max( 0.0, static_cast<double>( minSeparationM ) );
	const double tolT = std::max( 1.0e-12, static_cast<double>( toiTolerance ) );

	// O(1) swept AABB quick-reject.
	const double pMinX = std::min( p0.x, p0.x + dp.x ) - ms;
	const double pMaxX = std::max( p0.x, p0.x + dp.x ) + ms;
	const double tMinX = std::min( { a0.x, a0.x + da.x, b0.x, b0.x + db.x, c0.x, c0.x + dc.x } );
	const double tMaxX = std::max( { a0.x, a0.x + da.x, b0.x, b0.x + db.x, c0.x, c0.x + dc.x } );
	if ( pMaxX < tMinX - 1.0e-12 || pMinX > tMaxX + 1.0e-12 ) {
		return result;
	}
	const double pMinY = std::min( p0.y, p0.y + dp.y ) - ms;
	const double pMaxY = std::max( p0.y, p0.y + dp.y ) + ms;
	const double tMinY = std::min( { a0.y, a0.y + da.y, b0.y, b0.y + db.y, c0.y, c0.y + dc.y } );
	const double tMaxY = std::max( { a0.y, a0.y + da.y, b0.y, b0.y + db.y, c0.y, c0.y + dc.y } );
	if ( pMaxY < tMinY - 1.0e-12 || pMinY > tMaxY + 1.0e-12 ) {
		return result;
	}
	const double pMinZ = std::min( p0.z, p0.z + dp.z ) - ms;
	const double pMaxZ = std::max( p0.z, p0.z + dp.z ) + ms;
	const double tMinZ = std::min( { a0.z, a0.z + da.z, b0.z, b0.z + db.z, c0.z, c0.z + dc.z } );
	const double tMaxZ = std::max( { a0.z, a0.z + da.z, b0.z, b0.z + db.z, c0.z, c0.z + dc.z } );
	if ( pMaxZ < tMinZ - 1.0e-12 || pMinZ > tMaxZ + 1.0e-12 ) {
		return result;
	}

	auto evalF = [&]( double t, double u, double v ) noexcept -> IpcVec3d {
		const double w = 1.0 - u - v;
		const IpcVec3d pt = p0 + dp * t;
		const IpcVec3d at = a0 + da * t;
		const IpcVec3d bt = b0 + db * t;
		const IpcVec3d ct = c0 + dc * t;
		const IpcVec3d triPt = at * w + bt * u + ct * v;
		return pt - triPt;
	};

	auto tightenBox = []( PtBox& box ) noexcept -> bool {
		if ( box.u0 + box.v0 > 1.0 + 1.0e-15 ) {
			return false;
		}
		box.u1 = std::min( box.u1, 1.0 - box.v0 );
		box.v1 = std::min( box.v1, 1.0 - box.u0 );
		if ( box.u1 < box.u0 - 1.0e-15 || box.v1 < box.v0 - 1.0e-15 ) {
			return false;
		}
		box.u1 = std::max( box.u0, box.u1 );
		box.v1 = std::max( box.v0, box.v1 );
		return true;
	};

	auto boxContainsOrigin = [&]( const PtBox& box, IpcVec3d corners[10], int& outVertCount ) noexcept -> bool {
		// Exact convex polygon K = [u0, u1] x [v0, v1] intersect { u + v <= 1 } has 3..5 vertices.
		double uvU[5];
		double uvV[5];
		int nv = 0;
		uvU[nv] = box.u0;
		uvV[nv] = box.v0;
		++nv;
		uvU[nv] = box.u1;
		uvV[nv] = box.v0;
		++nv;
		if ( box.u1 + box.v1 <= 1.0 + 1.0e-15 ) {
			uvU[nv] = box.u1;
			uvV[nv] = box.v1;
			++nv;
			uvU[nv] = box.u0;
			uvV[nv] = box.v1;
			++nv;
		} else {
			const double vCut = 1.0 - box.u1;
			if ( vCut > box.v0 + 1.0e-15 ) {
				uvU[nv] = box.u1;
				uvV[nv] = vCut;
				++nv;
			}
			const double uCut = 1.0 - box.v1;
			if ( uCut > box.u0 + 1.0e-15 ) {
				uvU[nv] = uCut;
				uvV[nv] = box.v1;
				++nv;
			}
			uvU[nv] = box.u0;
			uvV[nv] = box.v1;
			++nv;
		}
		outVertCount = nv;
		for ( int i = 0; i < nv; ++i ) {
			corners[i] = evalF( box.t0, uvU[i], uvV[i] );
			corners[nv + i] = evalF( box.t1, uvU[i], uvV[i] );
		}
		const int totalC = 2 * nv;

		double mnX = corners[0].x, mxX = corners[0].x, maX = std::fabs( corners[0].x );
		double mnY = corners[0].y, mxY = corners[0].y, maY = std::fabs( corners[0].y );
		double mnZ = corners[0].z, mxZ = corners[0].z, maZ = std::fabs( corners[0].z );
		for ( int i = 1; i < totalC; ++i ) {
			mnX = std::min( mnX, corners[i].x );
			mxX = std::max( mxX, corners[i].x );
			maX = std::max( maX, std::fabs( corners[i].x ) );
			mnY = std::min( mnY, corners[i].y );
			mxY = std::max( mxY, corners[i].y );
			maY = std::max( maY, std::fabs( corners[i].y ) );
			mnZ = std::min( mnZ, corners[i].z );
			mxZ = std::max( mxZ, corners[i].z );
			maZ = std::max( maZ, std::fabs( corners[i].z ) );
		}
		constexpr double kEps = 16.0 * std::numeric_limits<double>::epsilon();
		const double rX = kEps * std::max( 1.0, maX ) + ms;
		const double rY = kEps * std::max( 1.0, maY ) + ms;
		const double rZ = kEps * std::max( 1.0, maZ ) + ms;
		if ( !( ( mnX <= rX && mxX >= -rX ) && ( mnY <= rY && mxY >= -rY ) && ( mnZ <= rZ && mxZ >= -rZ ) ) ) {
			return false;
		}
		// Exact multilinear separating-axis tests along mid-interval triangle face normal and in-plane
		// edge normals (prunes parallel slide and skewed (u,v) parallelogram false positives conservatively).
		const double tm = 0.5 * ( box.t0 + box.t1 );
		const IpcVec3d e1 = ( b0 + db * tm ) - ( a0 + da * tm );
		const IpcVec3d e2 = ( c0 + dc * tm ) - ( a0 + da * tm );
		const IpcVec3d nx{ e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x };
		const double nLen = std::sqrt( nx.x * nx.x + nx.y * nx.y + nx.z * nx.z );
		if ( nLen > 1.0e-12 ) {
			const double rN = 2.0 * kEps * std::max( { 1.0, maX, maY, maZ } ) + ms;
			auto axisSeparates = [&]( IpcVec3d axis ) noexcept -> bool {
				const double aLen = std::sqrt( axis.x * axis.x + axis.y * axis.y + axis.z * axis.z );
				if ( aLen <= 1.0e-12 ) {
					return false;
				}
				const IpcVec3d uAxis = axis * ( 1.0 / aLen );
				double mnA = corners[0].x * uAxis.x + corners[0].y * uAxis.y + corners[0].z * uAxis.z;
				double mxA = mnA;
				for ( int i = 1; i < totalC; ++i ) {
					const double proj = corners[i].x * uAxis.x + corners[i].y * uAxis.y + corners[i].z * uAxis.z;
					mnA = std::min( mnA, proj );
					mxA = std::max( mxA, proj );
				}
				return ( mnA > rN || mxA < -rN );
			};
			const IpcVec3d nUnit = nx * ( 1.0 / nLen );
			if ( axisSeparates( nUnit ) ) {
				return false;
			}
			const IpcVec3d nU{ e2.y * nUnit.z - e2.z * nUnit.y, e2.z * nUnit.x - e2.x * nUnit.z,
							   e2.x * nUnit.y - e2.y * nUnit.x };
			if ( axisSeparates( nU ) ) {
				return false;
			}
			const IpcVec3d nV{ nUnit.y * e1.z - nUnit.z * e1.y, nUnit.z * e1.x - nUnit.x * e1.z,
							   nUnit.x * e1.y - nUnit.y * e1.x };
			if ( axisSeparates( nV ) ) {
				return false;
			}
		}
		return true;
	};

	PtBox root{};
	IpcVec3d corners[10];
	int vertCount = 0;
	if ( !boxContainsOrigin( root, corners, vertCount ) ) {
		return result;
	}

	FixedMinTHeap<PtBox, 512u> heap{};
	heap.push( root );

	uint32_t iters = 0u;
	while ( !heap.empty() && iters < maxSubdivisions ) {
		++iters;
		const PtBox cur = heap.pop();
		if ( !boxContainsOrigin( cur, corners, vertCount ) ) {
			continue;
		}

		double wT = 0.0;
		for ( int i = 0; i < vertCount; ++i ) {
			wT = std::max( wT, maxInfNorm( corners[i], corners[vertCount + i] ) );
		}
		const double eU0 = maxInfNorm( b0 + db * cur.t0, a0 + da * cur.t0 );
		const double eU1 = maxInfNorm( b0 + db * cur.t1, a0 + da * cur.t1 );
		const double eV0 = maxInfNorm( c0 + dc * cur.t0, a0 + da * cur.t0 );
		const double eV1 = maxInfNorm( c0 + dc * cur.t1, a0 + da * cur.t1 );
		const double wU = ( cur.u1 - cur.u0 ) * std::max( eU0, eU1 );
		const double wV = ( cur.v1 - cur.v0 ) * std::max( eV0, eV1 );
		const double wTri = std::max( wU, wV );

		const double spatialTol = std::max( 1.0e-5, ms * 2.0 + tolT );
		if ( ( cur.t1 - cur.t0 ) <= tolT && wTri <= spatialTol ) {
			result.hit = true;
			result.toi = static_cast<float>( cur.t0 );
			result.subdivisionsUsed = iters;
			return result;
		}
		if ( !heap.canPush( 2u ) ) {
			result.hit = true;
			result.toi = static_cast<float>( std::min( cur.t0, heap.minT0() ) );
			result.subdivisionsUsed = iters;
			return result;
		}

		PtBox cA = cur;
		PtBox cB = cur;
		if ( ( cur.t1 - cur.t0 ) > tolT && ( wT >= 0.25 * wTri || wTri <= spatialTol ) ) {
			const double tm = 0.5 * ( cur.t0 + cur.t1 );
			cA.t1 = tm;
			cB.t0 = tm;
		} else if ( wU >= wV ) {
			const double um = 0.5 * ( cur.u0 + cur.u1 );
			cA.u1 = um;
			cB.u0 = um;
		} else {
			const double vm = 0.5 * ( cur.v0 + cur.v1 );
			cA.v1 = vm;
			cB.v0 = vm;
		}

		IpcVec3d tmp[10];
		int tmpNv = 0;
		if ( tightenBox( cA ) && boxContainsOrigin( cA, tmp, tmpNv ) ) {
			heap.push( cA );
		}
		if ( tightenBox( cB ) && boxContainsOrigin( cB, tmp, tmpNv ) ) {
			heap.push( cB );
		}
	}

	if ( !heap.empty() ) {
		result.hit = true;
		result.toi = static_cast<float>( heap.minT0() );
		result.subdivisionsUsed = iters;
	} else {
		result.subdivisionsUsed = iters;
	}
	return result;
}

// Exact Tight-Inclusion Edge-Edge CCD on linear trajectory t in [0, 1].
// Guarantees conservative lower bound toi <= t_impact (0 false negatives, 0 heap allocs).
[[nodiscard]] inline IpcCcdQueryResult
ipcTightInclusionCcdEE( simd_float3 a0Start, simd_float3 a0End, simd_float3 a1Start, simd_float3 a1End,
						simd_float3 b0Start, simd_float3 b0End, simd_float3 b1Start, simd_float3 b1End,
						float minSeparationM = 0.0f, float toiTolerance = 1.0e-6f,
						uint32_t maxSubdivisions = 256u ) noexcept {
	using namespace ipc_ccd_detail;
	IpcCcdQueryResult result{};

	const IpcVec3d a0 = toIpcVec3d( a0Start );
	const IpcVec3d da0 = toIpcVec3d( a0End ) - a0;
	const IpcVec3d a1 = toIpcVec3d( a1Start );
	const IpcVec3d da1 = toIpcVec3d( a1End ) - a1;
	const IpcVec3d b0 = toIpcVec3d( b0Start );
	const IpcVec3d db0 = toIpcVec3d( b0End ) - b0;
	const IpcVec3d b1 = toIpcVec3d( b1Start );
	const IpcVec3d db1 = toIpcVec3d( b1End ) - b1;

	const double ms = std::max( 0.0, static_cast<double>( minSeparationM ) );
	const double tolT = std::max( 1.0e-12, static_cast<double>( toiTolerance ) );

	// O(1) swept AABB quick-reject.
	const double aMinX = std::min( { a0.x, a0.x + da0.x, a1.x, a1.x + da1.x } ) - ms;
	const double aMaxX = std::max( { a0.x, a0.x + da0.x, a1.x, a1.x + da1.x } ) + ms;
	const double bMinX = std::min( { b0.x, b0.x + db0.x, b1.x, b1.x + db1.x } );
	const double bMaxX = std::max( { b0.x, b0.x + db0.x, b1.x, b1.x + db1.x } );
	if ( aMaxX < bMinX - 1.0e-12 || aMinX > bMaxX + 1.0e-12 ) {
		return result;
	}
	const double aMinY = std::min( { a0.y, a0.y + da0.y, a1.y, a1.y + da1.y } ) - ms;
	const double aMaxY = std::max( { a0.y, a0.y + da0.y, a1.y, a1.y + da1.y } ) + ms;
	const double bMinY = std::min( { b0.y, b0.y + db0.y, b1.y, b1.y + db1.y } );
	const double bMaxY = std::max( { b0.y, b0.y + db0.y, b1.y, b1.y + db1.y } );
	if ( aMaxY < bMinY - 1.0e-12 || aMinY > bMaxY + 1.0e-12 ) {
		return result;
	}
	const double aMinZ = std::min( { a0.z, a0.z + da0.z, a1.z, a1.z + da1.z } ) - ms;
	const double aMaxZ = std::max( { a0.z, a0.z + da0.z, a1.z, a1.z + da1.z } ) + ms;
	const double bMinZ = std::min( { b0.z, b0.z + db0.z, b1.z, b1.z + db1.z } );
	const double bMaxZ = std::max( { b0.z, b0.z + db0.z, b1.z, b1.z + db1.z } );
	if ( aMaxZ < bMinZ - 1.0e-12 || aMinZ > bMaxZ + 1.0e-12 ) {
		return result;
	}

	auto evalF = [&]( double t, double s, double u ) noexcept -> IpcVec3d {
		const IpcVec3d pa0 = a0 + da0 * t;
		const IpcVec3d pa1 = a1 + da1 * t;
		const IpcVec3d pb0 = b0 + db0 * t;
		const IpcVec3d pb1 = b1 + db1 * t;
		const IpcVec3d pA = pa0 * ( 1.0 - s ) + pa1 * s;
		const IpcVec3d pB = pb0 * ( 1.0 - u ) + pb1 * u;
		return pA - pB;
	};

	auto boxContainsOrigin = [&]( const EeBox& box, IpcVec3d corners[8] ) noexcept -> bool {
		corners[0] = evalF( box.t0, box.s0, box.u0 );
		corners[1] = evalF( box.t0, box.s0, box.u1 );
		corners[2] = evalF( box.t0, box.s1, box.u0 );
		corners[3] = evalF( box.t0, box.s1, box.u1 );
		corners[4] = evalF( box.t1, box.s0, box.u0 );
		corners[5] = evalF( box.t1, box.s0, box.u1 );
		corners[6] = evalF( box.t1, box.s1, box.u0 );
		corners[7] = evalF( box.t1, box.s1, box.u1 );

		double mnX = corners[0].x, mxX = corners[0].x, maX = std::fabs( corners[0].x );
		double mnY = corners[0].y, mxY = corners[0].y, maY = std::fabs( corners[0].y );
		double mnZ = corners[0].z, mxZ = corners[0].z, maZ = std::fabs( corners[0].z );
		for ( int i = 1; i < 8; ++i ) {
			mnX = std::min( mnX, corners[i].x );
			mxX = std::max( mxX, corners[i].x );
			maX = std::max( maX, std::fabs( corners[i].x ) );
			mnY = std::min( mnY, corners[i].y );
			mxY = std::max( mxY, corners[i].y );
			maY = std::max( maY, std::fabs( corners[i].y ) );
			mnZ = std::min( mnZ, corners[i].z );
			mxZ = std::max( mxZ, corners[i].z );
			maZ = std::max( maZ, std::fabs( corners[i].z ) );
		}
		constexpr double kEps = 16.0 * std::numeric_limits<double>::epsilon();
		const double rX = kEps * std::max( 1.0, maX ) + ms;
		const double rY = kEps * std::max( 1.0, maY ) + ms;
		const double rZ = kEps * std::max( 1.0, maZ ) + ms;
		if ( !( ( mnX <= rX && mxX >= -rX ) && ( mnY <= rY && mxY >= -rY ) && ( mnZ <= rZ && mxZ >= -rZ ) ) ) {
			return false;
		}
		// Exact multilinear separating-axis test along mid-interval cross normal dA x dB.
		const double tm = 0.5 * ( box.t0 + box.t1 );
		const IpcVec3d eA = ( a1 + da1 * tm ) - ( a0 + da0 * tm );
		const IpcVec3d eB = ( b1 + db1 * tm ) - ( b0 + db0 * tm );
		const IpcVec3d nx{ eA.y * eB.z - eA.z * eB.y, eA.z * eB.x - eA.x * eB.z, eA.x * eB.y - eA.y * eB.x };
		const double nLen = std::sqrt( nx.x * nx.x + nx.y * nx.y + nx.z * nx.z );
		if ( nLen > 1.0e-12 ) {
			const IpcVec3d nUnit = nx * ( 1.0 / nLen );
			double mnN = corners[0].x * nUnit.x + corners[0].y * nUnit.y + corners[0].z * nUnit.z;
			double mxN = mnN;
			for ( int i = 1; i < 8; ++i ) {
				const double proj = corners[i].x * nUnit.x + corners[i].y * nUnit.y + corners[i].z * nUnit.z;
				mnN = std::min( mnN, proj );
				mxN = std::max( mxN, proj );
			}
			const double rN = 2.0 * kEps * std::max( { 1.0, maX, maY, maZ } ) + ms;
			if ( mnN > rN || mxN < -rN ) {
				return false;
			}
		}
		return true;
	};

	EeBox root{};
	IpcVec3d corners[8];
	if ( !boxContainsOrigin( root, corners ) ) {
		return result;
	}

	FixedMinTHeap<EeBox, 512u> heap{};
	heap.push( root );

	uint32_t iters = 0u;
	while ( !heap.empty() && iters < maxSubdivisions ) {
		++iters;
		const EeBox cur = heap.pop();
		if ( !boxContainsOrigin( cur, corners ) ) {
			continue;
		}

		const double wT = std::max( { maxInfNorm( corners[0], corners[4] ), maxInfNorm( corners[1], corners[5] ),
									  maxInfNorm( corners[2], corners[6] ), maxInfNorm( corners[3], corners[7] ) } );
		const double wS = std::max( { maxInfNorm( corners[0], corners[2] ), maxInfNorm( corners[1], corners[3] ),
									  maxInfNorm( corners[4], corners[6] ), maxInfNorm( corners[5], corners[7] ) } );
		const double wU = std::max( { maxInfNorm( corners[0], corners[1] ), maxInfNorm( corners[2], corners[3] ),
									  maxInfNorm( corners[4], corners[5] ), maxInfNorm( corners[6], corners[7] ) } );
		const double wSpatial = std::max( wS, wU );

		if ( ( cur.t1 - cur.t0 ) <= tolT && wSpatial <= std::max( 1.0e-5, ms * 2.0 + tolT ) ) {
			result.hit = true;
			result.toi = static_cast<float>( cur.t0 );
			result.subdivisionsUsed = iters;
			return result;
		}
		if ( !heap.canPush( 2u ) ) {
			result.hit = true;
			result.toi = static_cast<float>( std::min( cur.t0, heap.minT0() ) );
			result.subdivisionsUsed = iters;
			return result;
		}

		EeBox cA = cur;
		EeBox cB = cur;
		if ( ( cur.t1 - cur.t0 ) > tolT && ( wT >= 0.5 * wSpatial || wSpatial <= 1.0e-6 ) ) {
			const double tm = 0.5 * ( cur.t0 + cur.t1 );
			cA.t1 = tm;
			cB.t0 = tm;
		} else if ( wS >= wU ) {
			const double sm = 0.5 * ( cur.s0 + cur.s1 );
			cA.s1 = sm;
			cB.s0 = sm;
		} else {
			const double um = 0.5 * ( cur.u0 + cur.u1 );
			cA.u1 = um;
			cB.u0 = um;
		}

		IpcVec3d tmp[8];
		if ( boxContainsOrigin( cA, tmp ) ) {
			heap.push( cA );
		}
		if ( boxContainsOrigin( cB, tmp ) ) {
			heap.push( cB );
		}
	}

	if ( !heap.empty() ) {
		result.hit = true;
		result.toi = static_cast<float>( heap.minT0() );
		result.subdivisionsUsed = iters;
	} else {
		result.subdivisionsUsed = iters;
	}
	return result;
}

// ============================================================================
// IpcBarrierContactSolver — Zero-Steady-State-Alloc CPU Reference & Stepper
// ============================================================================

class IpcBarrierContactSolver {
public:
	IpcBarrierContactSolver() = default;

	explicit IpcBarrierContactSolver( const IpcBarrierContactSolverConfig& cfg ) { configure( cfg ); }

	void configure( const IpcBarrierContactSolverConfig& cfg ) {
		cfg_ = cfg;
		clearScene();
		if ( !cfg_.enabled ) {
			releaseStorage();
			return;
		}
		vertices_.reserve( cfg_.maxVertices );
		triangles_.reserve( cfg_.maxTriangles );
		edges_.reserve( cfg_.maxEdges );
		springs_.reserve( cfg_.maxEdges );

		triBucketCounts_.assign( cfg_.hashBucketCount, 0u );
		edgeBucketCounts_.assign( cfg_.hashBucketCount, 0u );
		const size_t totalBucketSlots =
			static_cast<size_t>( cfg_.hashBucketCount ) * static_cast<size_t>( cfg_.bucketCapacity );
		triBucketItems_.assign( totalBucketSlots, 0u );
		edgeBucketItems_.assign( totalBucketSlots, 0u );

		activePairs_.assign( cfg_.maxContactPairs, IpcContactPairGpu{} );
		pairEvalOut_.assign( cfg_.maxContactPairs, IpcPairEvalOutputGpu{} );
		vertexAccum_.assign( cfg_.maxVertices, IpcVertexForceHessGpu{} );

		startPos_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		targetPos_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		disp_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		trialPos_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		elasticForce_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		elasticHessDiag_.assign( cfg_.maxVertices, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	}

	void releaseStorage() noexcept {
		std::vector<IpcVertexGpu>().swap( vertices_ );
		std::vector<IpcTriangleGpu>().swap( triangles_ );
		std::vector<IpcEdgeGpu>().swap( edges_ );
		std::vector<IpcElasticSpring>().swap( springs_ );
		std::vector<uint32_t>().swap( triBucketCounts_ );
		std::vector<uint32_t>().swap( edgeBucketCounts_ );
		std::vector<uint32_t>().swap( triBucketItems_ );
		std::vector<uint32_t>().swap( edgeBucketItems_ );
		std::vector<IpcContactPairGpu>().swap( activePairs_ );
		std::vector<IpcPairEvalOutputGpu>().swap( pairEvalOut_ );
		std::vector<IpcVertexForceHessGpu>().swap( vertexAccum_ );
		std::vector<simd_float3>().swap( startPos_ );
		std::vector<simd_float3>().swap( targetPos_ );
		std::vector<simd_float3>().swap( disp_ );
		std::vector<simd_float3>().swap( trialPos_ );
		std::vector<simd_float3>().swap( elasticForce_ );
		std::vector<simd_float3>().swap( elasticHessDiag_ );
		counters_ = IpcPairCountersGpu{};
		cpuOverflowTel_ = IpcOverflowTelemetryGpu{};
		lastBroadphaseMinDistM_ = std::numeric_limits<float>::infinity();
		lastBroadphaseZeroCrossings_ = 0u;
		lastTelemetry_ = IpcStepTelemetry{};
	}

	void clearScene() noexcept {
		vertices_.clear();
		triangles_.clear();
		edges_.clear();
		springs_.clear();
		counters_ = IpcPairCountersGpu{};
		cpuOverflowTel_ = IpcOverflowTelemetryGpu{};
		lastBroadphaseMinDistM_ = std::numeric_limits<float>::infinity();
		lastBroadphaseZeroCrossings_ = 0u;
		lastTelemetry_ = IpcStepTelemetry{};
	}

	void setVerifyExactAllPairsClearance( bool enable ) noexcept { cfg_.verifyExactAllPairsClearance = enable; }
	void setAutoGrowOnOverflow( bool enable ) noexcept { autoGrowOnOverflow_ = enable; }
	[[nodiscard]] IpcOverflowTelemetryGpu lastOverflowTelemetry() const noexcept { return cpuOverflowTel_; }
	[[nodiscard]] uint32_t lastHashBucketOverflowCount() const noexcept {
		return cpuOverflowTel_.triHashBucketOverflowCount + cpuOverflowTel_.edgeHashBucketOverflowCount;
	}
	[[nodiscard]] uint32_t lastContactPairOverflowCount() const noexcept {
		return cpuOverflowTel_.contactPairOverflowCount;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const IpcBarrierContactSolverConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return vertices_.capacity() * sizeof( IpcVertexGpu ) +
			   triangles_.capacity() * sizeof( IpcTriangleGpu ) + edges_.capacity() * sizeof( IpcEdgeGpu ) +
			   springs_.capacity() * sizeof( IpcElasticSpring ) +
			   ( triBucketCounts_.capacity() + edgeBucketCounts_.capacity() + triBucketItems_.capacity() +
				 edgeBucketItems_.capacity() ) *
				   sizeof( uint32_t ) +
			   activePairs_.capacity() * sizeof( IpcContactPairGpu ) +
			   pairEvalOut_.capacity() * sizeof( IpcPairEvalOutputGpu ) +
			   vertexAccum_.capacity() * sizeof( IpcVertexForceHessGpu ) +
			   ( startPos_.capacity() + targetPos_.capacity() + disp_.capacity() + trialPos_.capacity() +
				 elasticForce_.capacity() + elasticHessDiag_.capacity() ) *
				   sizeof( simd_float3 );
	}

	[[nodiscard]] uint32_t addVertex( simd_float3 posM, simd_float3 velMps, float invMass, uint32_t bodyId,
									  uint32_t flags = kIpcVertDynamic | kIpcVertDeformable ) noexcept {
		if ( !cfg_.enabled || vertices_.size() >= cfg_.maxVertices ) {
			return kIpcInvalidIndex;
		}
		IpcVertexGpu v{};
		v.posX = posM.x;
		v.posY = posM.y;
		v.posZ = posM.z;
		v.invMass = std::max( 0.0f, invMass );
		v.velX = velMps.x;
		v.velY = velMps.y;
		v.velZ = velMps.z;
		v.bodyId = bodyId;
		v.prevPosX = posM.x;
		v.prevPosY = posM.y;
		v.prevPosZ = posM.z;
		v.flags = flags;
		const uint32_t id = static_cast<uint32_t>( vertices_.size() );
		vertices_.push_back( v );
		return id;
	}

	[[nodiscard]] uint32_t addTriangle( uint32_t i0, uint32_t i1, uint32_t i2, uint32_t bodyId ) noexcept {
		if ( !cfg_.enabled || triangles_.size() >= cfg_.maxTriangles || i0 >= vertices_.size() ||
			 i1 >= vertices_.size() || i2 >= vertices_.size() ) {
			return kIpcInvalidIndex;
		}
		IpcTriangleGpu t{};
		t.i0 = i0;
		t.i1 = i1;
		t.i2 = i2;
		t.bodyId = bodyId;
		const uint32_t id = static_cast<uint32_t>( triangles_.size() );
		triangles_.push_back( t );
		return id;
	}

	[[nodiscard]] uint32_t addEdge( uint32_t i0, uint32_t i1, uint32_t bodyId, uint32_t flags = 0u ) noexcept {
		if ( !cfg_.enabled || edges_.size() >= cfg_.maxEdges || i0 >= vertices_.size() ||
			 i1 >= vertices_.size() ) {
			return kIpcInvalidIndex;
		}
		IpcEdgeGpu e{};
		e.i0 = i0;
		e.i1 = i1;
		e.bodyId = bodyId;
		e.flags = flags;
		const uint32_t id = static_cast<uint32_t>( edges_.size() );
		edges_.push_back( e );
		return id;
	}

	bool addElasticSpring( uint32_t i0, uint32_t i1, float restLengthM, float stiffnessNpm ) noexcept {
		if ( !cfg_.enabled || springs_.size() >= springs_.capacity() || i0 >= vertices_.size() ||
			 i1 >= vertices_.size() || restLengthM <= 0.0f || stiffnessNpm < 0.0f ) {
			return false;
		}
		springs_.push_back( IpcElasticSpring{ i0, i1, restLengthM, stiffnessNpm } );
		return true;
	}

	[[nodiscard]] IpcUniformsGpu makeUniforms( float dtS, uint32_t explicitActivePairCount = 0u ) const noexcept {
		IpcUniformsGpu u{};
		u.vertexCount = static_cast<uint32_t>( vertices_.size() );
		u.triangleCount = static_cast<uint32_t>( triangles_.size() );
		u.edgeCount = static_cast<uint32_t>( edges_.size() );
		u.hashBucketCount = cfg_.hashBucketCount;
		u.hashBucketMask = ( cfg_.hashBucketCount > 0u ) ? ( cfg_.hashBucketCount - 1u ) : 0u;
		u.bucketCapacity = cfg_.bucketCapacity;
		u.maxPairs = cfg_.maxContactPairs;
		u.maxCellSpan = cfg_.maxCellSpan;
		u.dHatM = cfg_.dHatM;
		u.barrierStiffness = cfg_.barrierStiffness;
		u.cellSizeM = cfg_.spatialHashCellSizeM;
		u.invCellSizeM = ( cfg_.spatialHashCellSizeM > 0.0f ) ? ( 1.0f / cfg_.spatialHashCellSizeM ) : 0.0f;
		u.frictionCoeff = cfg_.frictionCoeff;
		u.frictionEpsVMps = cfg_.frictionEpsVMps;
		u.dtS = dtS;
		u.spdFloor = cfg_.spdFloor;
		u.edgeMollifierEps = cfg_.edgeMollifierEps;
		u.minDistanceFloorM = cfg_.minDistanceFloorM;
		u.ccdSafetyFactor = cfg_.ccdSafetyFactor;
		u.flags = ( cfg_.enableFriction ? kIpcFlagEnableFriction : 0u ) |
				  ( cfg_.enableEdgeMollifier ? kIpcFlagEnableEdgeMollifier : 0u ) |
				  ( cfg_.enableSelfCollision ? kIpcFlagEnableSelfCollision : 0u );
		u.activePairCount = explicitActivePairCount;
		u.pad0 = 0u;
		u.pad1 = 0u;
		u.pad2 = 0u;
		return u;
	}

	// Exact CPU mirror of the Metal 3.1 compute passes (zero steady-state heap allocations when non-overflowing!).
	void collectAndEvaluateContactsCpu( float dtS ) noexcept {
#ifdef __clang__
#pragma clang fp contract(off)
#endif
		using namespace ipc_detail;
		counters_ = IpcPairCountersGpu{};
		cpuOverflowTel_ = IpcOverflowTelemetryGpu{};
		lastBroadphaseMinDistM_ = std::numeric_limits<float>::infinity();
		lastBroadphaseZeroCrossings_ = 0u;
		if ( !cfg_.enabled || vertices_.empty() ) {
			return;
		}

		constexpr uint32_t kMaxGrowRetries = 4u;
		constexpr uint32_t kMaxBucketCapCeiling = 1024u;
		constexpr uint32_t kMaxPairsCeiling = 4194304u;

		for ( uint32_t attempt = 0u; attempt < kMaxGrowRetries; ++attempt ) {
			counters_ = IpcPairCountersGpu{};
			cpuOverflowTel_ = IpcOverflowTelemetryGpu{};
			lastBroadphaseMinDistM_ = std::numeric_limits<float>::infinity();
			lastBroadphaseZeroCrossings_ = 0u;

			const IpcUniformsGpu u = makeUniforms( dtS, 0u );

			// Pass 0: Clear hash buckets & vertex accumulators.
			std::fill( triBucketCounts_.begin(), triBucketCounts_.end(), 0u );
			std::fill( edgeBucketCounts_.begin(), edgeBucketCounts_.end(), 0u );
			for ( uint32_t i = 0u; i < u.vertexCount; ++i ) {
				vertexAccum_[i] = IpcVertexForceHessGpu{};
			}

			// Pass 1: Insert triangles into spatial hash.
			for ( uint32_t t = 0u; t < u.triangleCount; ++t ) {
				const IpcTriangleGpu tri = triangles_[t];
				const IpcVertexGpu& v0 = vertices_[tri.i0];
				const IpcVertexGpu& v1 = vertices_[tri.i1];
				const IpcVertexGpu& v2 = vertices_[tri.i2];
				const IpcF3 bMin = ipcMakeF3( ipcMin( v0.posX, ipcMin( v1.posX, v2.posX ) ),
											  ipcMin( v0.posY, ipcMin( v1.posY, v2.posY ) ),
											  ipcMin( v0.posZ, ipcMin( v1.posZ, v2.posZ ) ) );
				const IpcF3 bMax = ipcMakeF3( ipcMax( v0.posX, ipcMax( v1.posX, v2.posX ) ),
											  ipcMax( v0.posY, ipcMax( v1.posY, v2.posY ) ),
											  ipcMax( v0.posZ, ipcMax( v1.posZ, v2.posZ ) ) );
				int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
				if ( ipcComputeCellBoundsChecked( bMin, bMax, u.dHatM, u.invCellSizeM, u.maxCellSpan, minX, minY,
												  minZ, maxX, maxY, maxZ ) ) {
					++cpuOverflowTel_.cellSpanClippedCount;
				}
				for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
					for ( int32_t cy = minY; cy <= maxY; ++cy ) {
						for ( int32_t cx = minX; cx <= maxX; ++cx ) {
							const uint32_t b = ipcHashCell( cx, cy, cz, u.hashBucketMask );
							const uint32_t slot = triBucketCounts_[b]++;
							if ( slot < u.bucketCapacity ) {
								triBucketItems_[b * u.bucketCapacity + slot] = t;
							} else {
								++cpuOverflowTel_.triHashBucketOverflowCount;
							}
						}
					}
				}
			}

			// Pass 2: Insert edges into spatial hash.
			for ( uint32_t e = 0u; e < u.edgeCount; ++e ) {
				const IpcEdgeGpu edge = edges_[e];
				const IpcVertexGpu& v0 = vertices_[edge.i0];
				const IpcVertexGpu& v1 = vertices_[edge.i1];
				const IpcF3 bMin =
					ipcMakeF3( ipcMin( v0.posX, v1.posX ), ipcMin( v0.posY, v1.posY ), ipcMin( v0.posZ, v1.posZ ) );
				const IpcF3 bMax =
					ipcMakeF3( ipcMax( v0.posX, v1.posX ), ipcMax( v0.posY, v1.posY ), ipcMax( v0.posZ, v1.posZ ) );
				int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
				if ( ipcComputeCellBoundsChecked( bMin, bMax, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan, minX,
												  minY, minZ, maxX, maxY, maxZ ) ) {
					++cpuOverflowTel_.cellSpanClippedCount;
				}
				for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
					for ( int32_t cy = minY; cy <= maxY; ++cy ) {
						for ( int32_t cx = minX; cx <= maxX; ++cx ) {
							const uint32_t b = ipcHashCell( cx, cy, cz, u.hashBucketMask );
							const uint32_t slot = edgeBucketCounts_[b]++;
							if ( slot < u.bucketCapacity ) {
								edgeBucketItems_[b * u.bucketCapacity + slot] = e;
							} else {
								++cpuOverflowTel_.edgeHashBucketOverflowCount;
							}
						}
					}
				}
			}

			// Pass 3: Collect PT pairs.
			for ( uint32_t vid = 0u; vid < u.vertexCount; ++vid ) {
				const IpcVertexGpu& v = vertices_[vid];
				const IpcF3 p = ipcMakeF3( v.posX, v.posY, v.posZ );
				const int32_t cx = ipcQuantizeCoord( p.x, u.invCellSizeM );
				const int32_t cy = ipcQuantizeCoord( p.y, u.invCellSizeM );
				const int32_t cz = ipcQuantizeCoord( p.z, u.invCellSizeM );
				const uint32_t b = ipcHashCell( cx, cy, cz, u.hashBucketMask );
				const uint32_t count = std::min( triBucketCounts_[b], u.bucketCapacity );
				const uint32_t base = b * u.bucketCapacity;

				for ( uint32_t s = 0u; s < count; ++s ) {
					const uint32_t triIdx = triBucketItems_[base + s];
					bool dup = false;
					for ( uint32_t prev = 0u; prev < s; ++prev ) {
						if ( triBucketItems_[base + prev] == triIdx ) {
							dup = true;
							break;
						}
					}
					if ( dup || triIdx >= u.triangleCount ) {
						continue;
					}
					const IpcTriangleGpu tri = triangles_[triIdx];
					if ( vid == tri.i0 || vid == tri.i1 || vid == tri.i2 ) {
						continue;
					}
					if ( v.bodyId == tri.bodyId ) {
						if ( ( u.flags & kIpcFlagEnableSelfCollision ) == 0u ||
							 ( v.flags & kIpcVertDeformable ) == 0u ) {
							continue;
						}
					}
					const IpcVertexGpu& vt0 = vertices_[tri.i0];
					const IpcVertexGpu& vt1 = vertices_[tri.i1];
					const IpcVertexGpu& vt2 = vertices_[tri.i2];
					if ( v.invMass <= 0.0f && vt0.invMass <= 0.0f && vt1.invMass <= 0.0f && vt2.invMass <= 0.0f ) {
						continue;
					}
					const float minX = ipcMin( vt0.posX, ipcMin( vt1.posX, vt2.posX ) ) - u.dHatM;
					const float maxX = ipcMax( vt0.posX, ipcMax( vt1.posX, vt2.posX ) ) + u.dHatM;
					const float minY = ipcMin( vt0.posY, ipcMin( vt1.posY, vt2.posY ) ) - u.dHatM;
					const float maxY = ipcMax( vt0.posY, ipcMax( vt1.posY, vt2.posY ) ) + u.dHatM;
					const float minZ = ipcMin( vt0.posZ, ipcMin( vt1.posZ, vt2.posZ ) ) - u.dHatM;
					const float maxZ = ipcMax( vt0.posZ, ipcMax( vt1.posZ, vt2.posZ ) ) + u.dHatM;
					if ( p.x < minX || p.x > maxX || p.y < minY || p.y > maxY || p.z < minZ || p.z > maxZ ) {
						continue;
					}

					const IpcPtDistanceResult pt = ipcClosestPointTriangle(
						p, ipcMakeF3( vt0.posX, vt0.posY, vt0.posZ ), ipcMakeF3( vt1.posX, vt1.posY, vt1.posZ ),
						ipcMakeF3( vt2.posX, vt2.posY, vt2.posZ ) );
					lastBroadphaseMinDistM_ = std::min( lastBroadphaseMinDistM_, pt.distanceM );
					if ( pt.distanceM <= 1.0e-9f ) {
						++lastBroadphaseZeroCrossings_;
					}
					if ( pt.distanceM >= u.dHatM ) {
						continue;
					}
					const uint32_t slot = counters_.totalPairCount++;
					if ( slot < u.maxPairs ) {
						++counters_.ptPairCount;
						IpcContactPairGpu pair{};
						pair.kind = kIpcPairPointTriangle;
						pair.i0 = vid;
						pair.i1 = tri.i0;
						pair.i2 = tri.i1;
						pair.i3 = tri.i2;
						pair.distanceM = pt.distanceM;
						pair.laggedNormalForceN = 0.0f;
						pair.frictionCoeff = u.frictionCoeff;
						pair.w0 = 1.0f;
						pair.w1 = -pt.bary0;
						pair.w2 = -pt.bary1;
						pair.w3 = -pt.bary2;
						pair.normalX = pt.normal.x;
						pair.normalY = pt.normal.y;
						pair.normalZ = pt.normal.z;
						pair.mollifierWeight = 1.0f;
						activePairs_[slot] = pair;
					} else {
						++counters_.overflowCount;
						++cpuOverflowTel_.contactPairOverflowCount;
					}
				}
			}

			// Pass 4: Collect EE pairs (canonical-cell duplicate-free).
			for ( uint32_t eAIdx = 0u; eAIdx < u.edgeCount; ++eAIdx ) {
				const IpcEdgeGpu eA = edges_[eAIdx];
				const IpcVertexGpu& va0 = vertices_[eA.i0];
				const IpcVertexGpu& va1 = vertices_[eA.i1];
				const IpcF3 a0 = ipcMakeF3( va0.posX, va0.posY, va0.posZ );
				const IpcF3 a1 = ipcMakeF3( va1.posX, va1.posY, va1.posZ );
				const IpcF3 minA = ipcMakeF3( ipcMin( a0.x, a1.x ), ipcMin( a0.y, a1.y ), ipcMin( a0.z, a1.z ) );
				const IpcF3 maxA = ipcMakeF3( ipcMax( a0.x, a1.x ), ipcMax( a0.y, a1.y ), ipcMax( a0.z, a1.z ) );
				int32_t minAX = 0, minAY = 0, minAZ = 0, maxAX = 0, maxAY = 0, maxAZ = 0;
				ipcComputeCellBounds( minA, maxA, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan, minAX, minAY, minAZ,
									  maxAX, maxAY, maxAZ );

				for ( int32_t cz = minAZ; cz <= maxAZ; ++cz ) {
					for ( int32_t cy = minAY; cy <= maxAY; ++cy ) {
						for ( int32_t cx = minAX; cx <= maxAX; ++cx ) {
							const uint32_t b = ipcHashCell( cx, cy, cz, u.hashBucketMask );
							const uint32_t count = std::min( edgeBucketCounts_[b], u.bucketCapacity );
							const uint32_t base = b * u.bucketCapacity;

							for ( uint32_t s = 0u; s < count; ++s ) {
								const uint32_t eBIdx = edgeBucketItems_[base + s];
								if ( eBIdx <= eAIdx || eBIdx >= u.edgeCount ) {
									continue;
								}
								bool dup = false;
								for ( uint32_t prev = 0u; prev < s; ++prev ) {
									if ( edgeBucketItems_[base + prev] == eBIdx ) {
										dup = true;
										break;
									}
								}
								if ( dup ) {
									continue;
								}
								const IpcEdgeGpu eB = edges_[eBIdx];
								if ( eA.i0 == eB.i0 || eA.i0 == eB.i1 || eA.i1 == eB.i0 || eA.i1 == eB.i1 ) {
									continue;
								}
								if ( eA.bodyId == eB.bodyId ) {
									if ( ( u.flags & kIpcFlagEnableSelfCollision ) == 0u ||
										 ( va0.flags & kIpcVertDeformable ) == 0u ) {
										continue;
									}
								}
								const IpcVertexGpu& vb0 = vertices_[eB.i0];
								const IpcVertexGpu& vb1 = vertices_[eB.i1];
								if ( va0.invMass <= 0.0f && va1.invMass <= 0.0f && vb0.invMass <= 0.0f &&
									 vb1.invMass <= 0.0f ) {
									continue;
								}
								const IpcF3 b0 = ipcMakeF3( vb0.posX, vb0.posY, vb0.posZ );
								const IpcF3 b1 = ipcMakeF3( vb1.posX, vb1.posY, vb1.posZ );
								const IpcF3 minB =
									ipcMakeF3( ipcMin( b0.x, b1.x ), ipcMin( b0.y, b1.y ), ipcMin( b0.z, b1.z ) );
								const IpcF3 maxB =
									ipcMakeF3( ipcMax( b0.x, b1.x ), ipcMax( b0.y, b1.y ), ipcMax( b0.z, b1.z ) );
								int32_t minBX = 0, minBY = 0, minBZ = 0, maxBX = 0, maxBY = 0, maxBZ = 0;
								ipcComputeCellBounds( minB, maxB, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan,
													  minBX, minBY, minBZ, maxBX, maxBY, maxBZ );

								const int32_t ovMinX = std::max( minAX, minBX );
								const int32_t ovMinY = std::max( minAY, minBY );
								const int32_t ovMinZ = std::max( minAZ, minBZ );
								const int32_t ovMaxX = std::min( maxAX, maxBX );
								const int32_t ovMaxY = std::min( maxAY, maxBY );
								const int32_t ovMaxZ = std::min( maxAZ, maxBZ );
								if ( ovMinX > ovMaxX || ovMinY > ovMaxY || ovMinZ > ovMaxZ ) {
									continue;
								}
								if ( cx != ovMinX || cy != ovMinY || cz != ovMinZ ) {
									continue;
								}

								const IpcEeDistanceResult ee = ipcClosestEdgeEdge( a0, a1, b0, b1 );
								lastBroadphaseMinDistM_ = std::min( lastBroadphaseMinDistM_, ee.distanceM );
								if ( ee.distanceM <= 1.0e-9f ) {
									++lastBroadphaseZeroCrossings_;
								}
								if ( ee.distanceM >= u.dHatM ) {
									continue;
								}
								const float mol =
									( ( u.flags & kIpcFlagEnableEdgeMollifier ) != 0u )
										? ipcEdgeEdgeMollifierWeight( a0, a1, b0, b1, u.edgeMollifierEps )
										: 1.0f;
								const uint32_t slot = counters_.totalPairCount++;
								if ( slot < u.maxPairs ) {
									++counters_.eePairCount;
									IpcContactPairGpu pair{};
									pair.kind = kIpcPairEdgeEdge;
									pair.i0 = eA.i0;
									pair.i1 = eA.i1;
									pair.i2 = eB.i0;
									pair.i3 = eB.i1;
									pair.distanceM = ee.distanceM;
									pair.laggedNormalForceN = 0.0f;
									pair.frictionCoeff = u.frictionCoeff;
									pair.w0 = 1.0f - ee.s;
									pair.w1 = ee.s;
									pair.w2 = -( 1.0f - ee.t );
									pair.w3 = -ee.t;
									pair.normalX = ee.normal.x;
									pair.normalY = ee.normal.y;
									pair.normalZ = ee.normal.z;
									pair.mollifierWeight = mol;
									activePairs_[slot] = pair;
								} else {
									++counters_.overflowCount;
									++cpuOverflowTel_.contactPairOverflowCount;
								}
							}
						}
					}
				}
			}

			const bool hashOv =
				( cpuOverflowTel_.triHashBucketOverflowCount > 0u ||
				  cpuOverflowTel_.edgeHashBucketOverflowCount > 0u );
			const bool pairOv = ( cpuOverflowTel_.contactPairOverflowCount > 0u );
			if ( !hashOv && !pairOv ) {
				evaluateActivePairsCpu( u );
				return;
			}
			if ( !autoGrowOnOverflow_ || attempt + 1u >= kMaxGrowRetries ) {
				evaluateActivePairsCpu( u );
				return;
			}
			bool grew = false;
			if ( hashOv && cfg_.bucketCapacity < kMaxBucketCapCeiling ) {
				uint32_t peakCount = cfg_.bucketCapacity;
				for ( uint32_t c : triBucketCounts_ ) {
					peakCount = std::max( peakCount, c );
				}
				for ( uint32_t c : edgeBucketCounts_ ) {
					peakCount = std::max( peakCount, c );
				}
				const uint32_t newCap =
					std::min( kMaxBucketCapCeiling, std::max( cfg_.bucketCapacity * 2u, peakCount + 8u ) );
				if ( newCap > cfg_.bucketCapacity ) {
					cfg_.bucketCapacity = newCap;
					const size_t totalSlots =
						static_cast<size_t>( cfg_.hashBucketCount ) * static_cast<size_t>( cfg_.bucketCapacity );
					triBucketItems_.assign( totalSlots, 0u );
					edgeBucketItems_.assign( totalSlots, 0u );
					grew = true;
				}
			}
			if ( pairOv && cfg_.maxContactPairs < kMaxPairsCeiling ) {
				const uint32_t newMaxPairs =
					std::min( kMaxPairsCeiling,
							  std::max( cfg_.maxContactPairs * 2u, counters_.totalPairCount + 1024u ) );
				if ( newMaxPairs > cfg_.maxContactPairs ) {
					cfg_.maxContactPairs = newMaxPairs;
					activePairs_.assign( cfg_.maxContactPairs, IpcContactPairGpu{} );
					pairEvalOut_.assign( cfg_.maxContactPairs, IpcPairEvalOutputGpu{} );
					grew = true;
				}
			}
			if ( !grew ) {
				evaluateActivePairsCpu( u );
				return;
			}
		}
	}

	// Evaluates the currently populated activePairs_ slice (used both directly and for GPU parity).
	void evaluateActivePairsCpu( const IpcUniformsGpu& u ) noexcept {
#ifdef __clang__
#pragma clang fp contract(off)
#endif
		using namespace ipc_detail;
		const uint32_t pairCount =
			std::min( ( u.activePairCount > 0u ) ? u.activePairCount : counters_.totalPairCount, u.maxPairs );
		for ( uint32_t i = 0u; i < u.vertexCount; ++i ) {
			vertexAccum_[i] = IpcVertexForceHessGpu{};
		}
		for ( uint32_t p = 0u; p < pairCount; ++p ) {
			const IpcContactPairGpu& pair = activePairs_[p];
			const uint32_t idx[4] = { pair.i0, pair.i1, pair.i2, pair.i3 };
			if ( idx[0] >= u.vertexCount || idx[1] >= u.vertexCount || idx[2] >= u.vertexCount ||
				 idx[3] >= u.vertexCount ) {
				continue;
			}
			const IpcVertexGpu& v0 = vertices_[idx[0]];
			const IpcVertexGpu& v1 = vertices_[idx[1]];
			const IpcVertexGpu& v2 = vertices_[idx[2]];
			const IpcVertexGpu& v3 = vertices_[idx[3]];
			IpcF3 forces[4];
			IpcF3 hessDiag[4];
			IpcPairEvalOutputGpu evalOut{};
			ipcEvaluatePairForceAndHessDiag(
				pair, ipcMakeF3( v0.posX, v0.posY, v0.posZ ), ipcMakeF3( v1.posX, v1.posY, v1.posZ ),
				ipcMakeF3( v2.posX, v2.posY, v2.posZ ), ipcMakeF3( v3.posX, v3.posY, v3.posZ ),
				ipcMakeF3( v0.velX, v0.velY, v0.velZ ), ipcMakeF3( v1.velX, v1.velY, v1.velZ ),
				ipcMakeF3( v2.velX, v2.velY, v2.velZ ), ipcMakeF3( v3.velX, v3.velY, v3.velZ ), u, forces,
				hessDiag, evalOut );
			pairEvalOut_[p] = evalOut;
			if ( evalOut.activeFlag > 0.5f ) {
				const float energyShare = 0.25f * evalOut.barrierValue;
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					IpcVertexForceHessGpu& dst = vertexAccum_[idx[k]];
					dst.forceX += forces[k].x;
					dst.forceY += forces[k].y;
					dst.forceZ += forces[k].z;
					dst.energyContribJ += energyShare;
					dst.hessDiagX += hessDiag[k].x;
					dst.hessDiagY += hessDiag[k].y;
					dst.hessDiagZ += hessDiag[k].z;
					++dst.contactCount;
				}
			}
		}
	}

	// Computes global provably conservative Tight-Inclusion CCD step limit alpha_toi in [0, 1]
	// across all swept PT and EE pairs. Dynamically adapts cell size to displacement and falls back
	// to exact all-pairs swept AABB check on bucket saturation -> 0 missed collisions, 0 heap allocs!
	[[nodiscard]] float computeGlobalCcdToi( std::span<const simd_float3> xStart,
											 std::span<const simd_float3> dx ) noexcept {
		using namespace ipc_detail;
		const uint32_t nv = static_cast<uint32_t>( vertices_.size() );
		const uint32_t nt = static_cast<uint32_t>( triangles_.size() );
		const uint32_t ne = static_cast<uint32_t>( edges_.size() );
		if ( nv == 0u ) {
			return 1.0f;
		}

		float maxDisp = 0.0f;
		for ( uint32_t i = 0u; i < nv; ++i ) {
			maxDisp = std::max( maxDisp, simd_length( dx[i] ) );
		}
		if ( maxDisp <= 1.0e-12f ) {
			return 1.0f;
		}

		// Adapt swept cell size so moving primitives never clip against maxCellSpan.
		const float sweptCellSize = std::max( cfg_.spatialHashCellSizeM, maxDisp * 0.55f + cfg_.dHatM );
		const float invCell = 1.0f / sweptCellSize;
		const uint32_t bucketMask = cfg_.hashBucketCount - 1u;
		const uint32_t cap = cfg_.bucketCapacity;
		const uint32_t span = std::max<uint32_t>( cfg_.maxCellSpan, 8u );

		std::fill( triBucketCounts_.begin(), triBucketCounts_.end(), 0u );
		std::fill( edgeBucketCounts_.begin(), edgeBucketCounts_.end(), 0u );
		bool triOverflow = false;
		bool edgeOverflow = false;

		for ( uint32_t t = 0u; t < nt; ++t ) {
			const IpcTriangleGpu& tri = triangles_[t];
			const simd_float3 a0 = xStart[tri.i0], a1 = a0 + dx[tri.i0];
			const simd_float3 b0 = xStart[tri.i1], b1 = b0 + dx[tri.i1];
			const simd_float3 c0 = xStart[tri.i2], c1 = c0 + dx[tri.i2];
			const IpcF3 bMin = simd_min( simd_min( a0, a1 ), simd_min( simd_min( b0, b1 ), simd_min( c0, c1 ) ) );
			const IpcF3 bMax = simd_max( simd_max( a0, a1 ), simd_max( simd_max( b0, b1 ), simd_max( c0, c1 ) ) );
			int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
			ipcComputeCellBounds( bMin, bMax, 1.0e-4f, invCell, span, minX, minY, minZ, maxX, maxY, maxZ );
			if ( static_cast<uint32_t>( maxX - minX + 1 ) >= span ||
				 static_cast<uint32_t>( maxY - minY + 1 ) >= span ||
				 static_cast<uint32_t>( maxZ - minZ + 1 ) >= span ) {
				triOverflow = true;
			}
			for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
				for ( int32_t cy = minY; cy <= maxY; ++cy ) {
					for ( int32_t cx = minX; cx <= maxX; ++cx ) {
						const uint32_t b = ipcHashCell( cx, cy, cz, bucketMask );
						const uint32_t slot = triBucketCounts_[b]++;
						if ( slot < cap ) {
							triBucketItems_[b * cap + slot] = t;
						} else {
							triOverflow = true;
						}
					}
				}
			}
		}

		for ( uint32_t e = 0u; e < ne; ++e ) {
			const IpcEdgeGpu& edge = edges_[e];
			const simd_float3 p0 = xStart[edge.i0], p1 = p0 + dx[edge.i0];
			const simd_float3 q0 = xStart[edge.i1], q1 = q0 + dx[edge.i1];
			const IpcF3 bMin = simd_min( simd_min( p0, p1 ), simd_min( q0, q1 ) );
			const IpcF3 bMax = simd_max( simd_max( p0, p1 ), simd_max( q0, q1 ) );
			int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
			ipcComputeCellBounds( bMin, bMax, 1.0e-4f, invCell, span, minX, minY, minZ, maxX, maxY, maxZ );
			if ( static_cast<uint32_t>( maxX - minX + 1 ) >= span ||
				 static_cast<uint32_t>( maxY - minY + 1 ) >= span ||
				 static_cast<uint32_t>( maxZ - minZ + 1 ) >= span ) {
				edgeOverflow = true;
			}
			for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
				for ( int32_t cy = minY; cy <= maxY; ++cy ) {
					for ( int32_t cx = minX; cx <= maxX; ++cx ) {
						const uint32_t b = ipcHashCell( cx, cy, cz, bucketMask );
						const uint32_t slot = edgeBucketCounts_[b]++;
						if ( slot < cap ) {
							edgeBucketItems_[b * cap + slot] = e;
						} else {
							edgeOverflow = true;
						}
					}
				}
			}
		}

		float globalToi = 1.0f;

		auto checkPtPair = [&]( uint32_t vid, uint32_t triIdx ) noexcept {
			const IpcTriangleGpu& tri = triangles_[triIdx];
			if ( vid == tri.i0 || vid == tri.i1 || vid == tri.i2 ) {
				return;
			}
			const IpcVertexGpu& v = vertices_[vid];
			if ( v.bodyId == tri.bodyId &&
				 ( !cfg_.enableSelfCollision || ( v.flags & kIpcVertDeformable ) == 0u ) ) {
				return;
			}
			if ( v.invMass <= 0.0f && vertices_[tri.i0].invMass <= 0.0f && vertices_[tri.i1].invMass <= 0.0f &&
				 vertices_[tri.i2].invMass <= 0.0f ) {
				return;
			}
			const IpcCcdQueryResult r = ipcTightInclusionCcdPT(
				xStart[vid], xStart[vid] + dx[vid] * globalToi, xStart[tri.i0],
				xStart[tri.i0] + dx[tri.i0] * globalToi, xStart[tri.i1], xStart[tri.i1] + dx[tri.i1] * globalToi,
				xStart[tri.i2], xStart[tri.i2] + dx[tri.i2] * globalToi, 0.0f, cfg_.ccdToiTolerance,
				cfg_.maxCcdSubdivisions );
			if ( r.hit ) {
				globalToi = std::min( globalToi, globalToi * r.toi );
			}
		};

		auto checkEePair = [&]( uint32_t eAIdx, uint32_t eBIdx ) noexcept {
			if ( eBIdx <= eAIdx ) {
				return;
			}
			const IpcEdgeGpu& eA = edges_[eAIdx];
			const IpcEdgeGpu& eB = edges_[eBIdx];
			if ( eA.i0 == eB.i0 || eA.i0 == eB.i1 || eA.i1 == eB.i0 || eA.i1 == eB.i1 ) {
				return;
			}
			const IpcVertexGpu& va0 = vertices_[eA.i0];
			if ( eA.bodyId == eB.bodyId &&
				 ( !cfg_.enableSelfCollision || ( va0.flags & kIpcVertDeformable ) == 0u ) ) {
				return;
			}
			if ( va0.invMass <= 0.0f && vertices_[eA.i1].invMass <= 0.0f && vertices_[eB.i0].invMass <= 0.0f &&
				 vertices_[eB.i1].invMass <= 0.0f ) {
				return;
			}
			const IpcCcdQueryResult r = ipcTightInclusionCcdEE(
				xStart[eA.i0], xStart[eA.i0] + dx[eA.i0] * globalToi, xStart[eA.i1],
				xStart[eA.i1] + dx[eA.i1] * globalToi, xStart[eB.i0], xStart[eB.i0] + dx[eB.i0] * globalToi,
				xStart[eB.i1], xStart[eB.i1] + dx[eB.i1] * globalToi, 0.0f, cfg_.ccdToiTolerance,
				cfg_.maxCcdSubdivisions );
			if ( r.hit ) {
				globalToi = std::min( globalToi, globalToi * r.toi );
			}
		};

		// PT swept CCD queries.
		if ( triOverflow ) {
			for ( uint32_t vid = 0u; vid < nv && globalToi > 0.0f; ++vid ) {
				for ( uint32_t t = 0u; t < nt && globalToi > 0.0f; ++t ) {
					checkPtPair( vid, t );
				}
			}
		} else {
			for ( uint32_t vid = 0u; vid < nv && globalToi > 0.0f; ++vid ) {
				const simd_float3 p0 = xStart[vid], p1 = p0 + dx[vid];
				const IpcF3 bMin = simd_min( p0, p1 );
				const IpcF3 bMax = simd_max( p0, p1 );
				int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
				ipcComputeCellBounds( bMin, bMax, 1.0e-4f, invCell, span, minX, minY, minZ, maxX, maxY, maxZ );
				for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
					for ( int32_t cy = minY; cy <= maxY; ++cy ) {
						for ( int32_t cx = minX; cx <= maxX; ++cx ) {
							const uint32_t b = ipcHashCell( cx, cy, cz, bucketMask );
							const uint32_t count = std::min( triBucketCounts_[b], cap );
							const uint32_t base = b * cap;
							for ( uint32_t s = 0u; s < count; ++s ) {
								checkPtPair( vid, triBucketItems_[base + s] );
							}
						}
					}
				}
			}
		}

		// EE swept CCD queries.
		if ( edgeOverflow ) {
			for ( uint32_t eA = 0u; eA < ne && globalToi > 0.0f; ++eA ) {
				for ( uint32_t eB = eA + 1u; eB < ne && globalToi > 0.0f; ++eB ) {
					checkEePair( eA, eB );
				}
			}
		} else {
			for ( uint32_t eA = 0u; eA < ne && globalToi > 0.0f; ++eA ) {
				const IpcEdgeGpu& edge = edges_[eA];
				const simd_float3 p0 = xStart[edge.i0], p1 = p0 + dx[edge.i0];
				const simd_float3 q0 = xStart[edge.i1], q1 = q0 + dx[edge.i1];
				const IpcF3 bMin = simd_min( simd_min( p0, p1 ), simd_min( q0, q1 ) );
				const IpcF3 bMax = simd_max( simd_max( p0, p1 ), simd_max( q0, q1 ) );
				int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
				ipcComputeCellBounds( bMin, bMax, 1.0e-4f, invCell, span, minX, minY, minZ, maxX, maxY, maxZ );
				for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
					for ( int32_t cy = minY; cy <= maxY; ++cy ) {
						for ( int32_t cx = minX; cx <= maxX; ++cx ) {
							const uint32_t b = ipcHashCell( cx, cy, cz, bucketMask );
							const uint32_t count = std::min( edgeBucketCounts_[b], cap );
							const uint32_t base = b * cap;
							for ( uint32_t s = 0u; s < count; ++s ) {
								checkEePair( eA, edgeBucketItems_[base + s] );
							}
						}
					}
				}
			}
		}

		return std::clamp( globalToi, 0.0f, 1.0f );
	}

	// Exact all-pairs minimum unsigned clearance across eligible non-incident PT and EE pairs.
	[[nodiscard]] float computeMinClearanceM( uint32_t* outZeroCrossings = nullptr ) const noexcept {
		using namespace ipc_detail;
		const uint32_t nv = static_cast<uint32_t>( vertices_.size() );
		const uint32_t nt = static_cast<uint32_t>( triangles_.size() );
		const uint32_t ne = static_cast<uint32_t>( edges_.size() );
		float minDist = std::numeric_limits<float>::infinity();
		uint32_t zeroHits = 0u;

		for ( uint32_t vid = 0u; vid < nv; ++vid ) {
			const IpcVertexGpu& v = vertices_[vid];
			const IpcF3 p = ipcMakeF3( v.posX, v.posY, v.posZ );
			for ( uint32_t t = 0u; t < nt; ++t ) {
				const IpcTriangleGpu& tri = triangles_[t];
				if ( vid == tri.i0 || vid == tri.i1 || vid == tri.i2 ) {
					continue;
				}
				if ( v.bodyId == tri.bodyId &&
					 ( !cfg_.enableSelfCollision || ( v.flags & kIpcVertDeformable ) == 0u ) ) {
					continue;
				}
				const IpcVertexGpu& a = vertices_[tri.i0];
				const IpcVertexGpu& b = vertices_[tri.i1];
				const IpcVertexGpu& c = vertices_[tri.i2];
				if ( v.invMass <= 0.0f && a.invMass <= 0.0f && b.invMass <= 0.0f && c.invMass <= 0.0f ) {
					continue;
				}
				const IpcPtDistanceResult pt = ipcClosestPointTriangle(
					p, ipcMakeF3( a.posX, a.posY, a.posZ ), ipcMakeF3( b.posX, b.posY, b.posZ ),
					ipcMakeF3( c.posX, c.posY, c.posZ ) );
				minDist = std::min( minDist, pt.distanceM );
				if ( pt.distanceM <= 1.0e-9f ) {
					++zeroHits;
				}
			}
		}
		for ( uint32_t eAIdx = 0u; eAIdx < ne; ++eAIdx ) {
			const IpcEdgeGpu& eA = edges_[eAIdx];
			const IpcVertexGpu& va0 = vertices_[eA.i0];
			const IpcVertexGpu& va1 = vertices_[eA.i1];
			const IpcF3 a0 = ipcMakeF3( va0.posX, va0.posY, va0.posZ );
			const IpcF3 a1 = ipcMakeF3( va1.posX, va1.posY, va1.posZ );
			for ( uint32_t eBIdx = eAIdx + 1u; eBIdx < ne; ++eBIdx ) {
				const IpcEdgeGpu& eB = edges_[eBIdx];
				if ( eA.i0 == eB.i0 || eA.i0 == eB.i1 || eA.i1 == eB.i0 || eA.i1 == eB.i1 ) {
					continue;
				}
				if ( eA.bodyId == eB.bodyId &&
					 ( !cfg_.enableSelfCollision || ( va0.flags & kIpcVertDeformable ) == 0u ) ) {
					continue;
				}
				const IpcVertexGpu& vb0 = vertices_[eB.i0];
				const IpcVertexGpu& vb1 = vertices_[eB.i1];
				if ( va0.invMass <= 0.0f && va1.invMass <= 0.0f && vb0.invMass <= 0.0f && vb1.invMass <= 0.0f ) {
					continue;
				}
				const IpcEeDistanceResult ee = ipcClosestEdgeEdge(
					a0, a1, ipcMakeF3( vb0.posX, vb0.posY, vb0.posZ ), ipcMakeF3( vb1.posX, vb1.posY, vb1.posZ ) );
				minDist = std::min( minDist, ee.distanceM );
				if ( ee.distanceM <= 1.0e-9f ) {
					++zeroHits;
				}
			}
		}
		if ( outZeroCrossings != nullptr ) {
			*outZeroCrossings = zeroHits;
		}
		return minDist;
	}

	// Full intersection-free substepped IPC Projected-Newton + Tight-Inclusion CCD step (0 steady-state allocs!).
	[[nodiscard]] IpcStepTelemetry step( float dtS, simd_float3 gravityMps2 = simd_make_float3( 0.0f, 0.0f, -9.80665f ),
										 float velocityDampingPerS = 0.25f ) noexcept {
		IpcStepTelemetry tel{};
		if ( !cfg_.enabled || dtS <= 0.0f || vertices_.empty() ) {
			lastTelemetry_ = tel;
			return tel;
		}

		const uint32_t nv = static_cast<uint32_t>( vertices_.size() );
		const float h = dtS / static_cast<float>( cfg_.substepsPerFrame );
		const float invH = 1.0f / std::max( h, 1.0e-6f );
		const float invH2 = invH * invH;
		const float dampFactor = std::exp( -std::max( 0.0f, velocityDampingPerS ) * h );

		for ( uint32_t sub = 0u; sub < cfg_.substepsPerFrame; ++sub ) {
			// Save start-of-substep positions and build unconstrained predictor targets xTilde.
			for ( uint32_t i = 0u; i < nv; ++i ) {
				IpcVertexGpu& v = vertices_[i];
				v.prevPosX = v.posX;
				v.prevPosY = v.posY;
				v.prevPosZ = v.posZ;
				const simd_float3 x0 = simd_make_float3( v.posX, v.posY, v.posZ );
				simd_float3 vel = simd_make_float3( v.velX, v.velY, v.velZ );
				if ( v.invMass > 0.0f ) {
					vel = ( vel + gravityMps2 * h ) * dampFactor;
				}
				startPos_[i] = x0;
				targetPos_[i] = x0 + vel * h;
			}

			// Projected-Newton iterations guarded by Tight-Inclusion CCD at every single step.
			for ( uint32_t it = 0u; it < cfg_.newtonIterations; ++it ) {
				// Update instantaneous trial velocity for smooth lagged friction evaluation.
				for ( uint32_t i = 0u; i < nv; ++i ) {
					IpcVertexGpu& v = vertices_[i];
					if ( v.invMass > 0.0f ) {
						const simd_float3 cur = simd_make_float3( v.posX, v.posY, v.posZ );
						const simd_float3 vInst = ( it == 0u ) ? ( ( targetPos_[i] - startPos_[i] ) * invH )
															   : ( ( cur - startPos_[i] ) * invH );
						v.velX = vInst.x;
						v.velY = vInst.y;
						v.velZ = vInst.z;
					}
				}

				collectAndEvaluateContactsCpu( h );
				evaluateElasticSpringsCpu();

				// Build SPD-preconditioned Newton search direction dx.
				float maxStepMag = 0.0f;
				for ( uint32_t i = 0u; i < nv; ++i ) {
					const IpcVertexGpu& v = vertices_[i];
					const simd_float3 cur = simd_make_float3( v.posX, v.posY, v.posZ );
					if ( v.invMass <= 0.0f ) {
						disp_[i] = targetPos_[i] - cur;
					} else {
						const float mass = 1.0f / v.invMass;
						const float mOverH2 = mass * invH2;
						const simd_float3 fInert = ( targetPos_[i] - cur ) * mOverH2;
						const IpcVertexForceHessGpu& c = vertexAccum_[i];
						const simd_float3 fTotal =
							fInert + elasticForce_[i] + simd_make_float3( c.forceX, c.forceY, c.forceZ );
						const simd_float3 hTotal = simd_make_float3( mOverH2, mOverH2, mOverH2 ) +
												   elasticHessDiag_[i] +
												   simd_make_float3( c.hessDiagX, c.hessDiagY, c.hessDiagZ );
						const simd_float3 rawDx = simd_make_float3(
							fTotal.x / std::max( hTotal.x, 1.0e-6f ), fTotal.y / std::max( hTotal.y, 1.0e-6f ),
							fTotal.z / std::max( hTotal.z, 1.0e-6f ) );
						// Under-relax strongly coupled barrier iterations for monotone Jacobi-Newton stability.
						const float relax = ( c.contactCount > 0u ) ? 0.65f : 0.85f;
						disp_[i] = rawDx * relax;
					}
					maxStepMag = std::max( maxStepMag, simd_length( disp_[i] ) );
				}

				if ( maxStepMag <= 1.0e-8f ) {
					break;
				}

				for ( uint32_t i = 0u; i < nv; ++i ) {
					trialPos_[i] = simd_make_float3( vertices_[i].posX, vertices_[i].posY, vertices_[i].posZ );
				}

				const float toi = computeGlobalCcdToi(
					std::span<const simd_float3>( trialPos_.data(), nv ),
					std::span<const simd_float3>( disp_.data(), nv ) );
				tel.minCcdToi = std::min( tel.minCcdToi, toi );

				float alpha = ( toi < 1.0f ) ? ( cfg_.ccdSafetyFactor * toi ) : 1.0f;

				// Backtracking line search verifying strict incremental potential decrease & strict d > 0.
				const double baseEnergy = evaluateIncrementalPotentialCpu( h );
				bool accepted = false;
				for ( uint32_t ls = 0u; ls < 12u; ++ls ) {
					for ( uint32_t i = 0u; i < nv; ++i ) {
						const simd_float3 cand = trialPos_[i] + disp_[i] * alpha;
						vertices_[i].posX = cand.x;
						vertices_[i].posY = cand.y;
						vertices_[i].posZ = cand.z;
					}
					collectAndEvaluateContactsCpu( h );
					const double trialEnergy = evaluateIncrementalPotentialCpu( h );
					bool anyZeroDist = false;
					const uint32_t activeN = std::min( counters_.totalPairCount, cfg_.maxContactPairs );
					for ( uint32_t p = 0u; p < activeN; ++p ) {
						if ( pairEvalOut_[p].distanceM <= cfg_.minDistanceFloorM * 0.5f ) {
							anyZeroDist = true;
							break;
						}
					}
					if ( !anyZeroDist && trialEnergy <= baseEnergy * ( 1.0 + 1.0e-5 ) + 1.0e-6 ) {
						accepted = true;
						break;
					}
					alpha *= 0.5f;
				}
				if ( !accepted ) {
					for ( uint32_t i = 0u; i < nv; ++i ) {
						vertices_[i].posX = trialPos_[i].x;
						vertices_[i].posY = trialPos_[i].y;
						vertices_[i].posZ = trialPos_[i].z;
					}
					collectAndEvaluateContactsCpu( h );
				}
			}

			// Finalize substep velocities from intersection-free positions.
			for ( uint32_t i = 0u; i < nv; ++i ) {
				IpcVertexGpu& v = vertices_[i];
				if ( v.invMass > 0.0f ) {
					v.velX = ( v.posX - startPos_[i].x ) * invH;
					v.velY = ( v.posY - startPos_[i].y ) * invH;
					v.velZ = ( v.posZ - startPos_[i].z ) * invH;
				}
			}
		}

		collectAndEvaluateContactsCpu( h );
		tel.activePtPairs = counters_.ptPairCount;
		tel.activeEePairs = counters_.eePairCount;
		tel.totalActivePairs = std::min( counters_.totalPairCount, cfg_.maxContactPairs );
		tel.overflowPairs = counters_.overflowCount;
		tel.hashBucketOverflowCount =
			cpuOverflowTel_.triHashBucketOverflowCount + cpuOverflowTel_.edgeHashBucketOverflowCount;
		if ( cfg_.verifyExactAllPairsClearance ) {
			tel.minObservedDistanceM = computeMinClearanceM( &tel.interpenetrationCount );
		} else {
			float minDist = lastBroadphaseMinDistM_;
			for ( uint32_t p = 0u; p < tel.totalActivePairs; ++p ) {
				minDist = std::min( minDist, pairEvalOut_[p].distanceM );
			}
			tel.minObservedDistanceM = minDist;
			tel.interpenetrationCount = lastBroadphaseZeroCrossings_;
		}

		double energySum = 0.0;
		for ( uint32_t p = 0u; p < tel.totalActivePairs; ++p ) {
			const IpcPairEvalOutputGpu& po = pairEvalOut_[p];
			energySum += static_cast<double>( po.barrierValue );
			tel.maxBarrierForceN = std::max( tel.maxBarrierForceN, po.normalForceMagN );
			tel.maxFrictionForceN = std::max( tel.maxFrictionForceN, po.frictionForceMagN );
		}
		tel.totalBarrierEnergyJ = static_cast<float>( energySum );
		lastTelemetry_ = tel;
		return tel;
	}

	[[nodiscard]] std::span<const IpcVertexGpu> vertices() const noexcept { return vertices_; }
	[[nodiscard]] std::span<IpcVertexGpu> verticesMutable() noexcept { return vertices_; }
	[[nodiscard]] std::span<const IpcTriangleGpu> triangles() const noexcept { return triangles_; }
	[[nodiscard]] std::span<const IpcEdgeGpu> edges() const noexcept { return edges_; }
	[[nodiscard]] std::span<const IpcContactPairGpu> activePairs() const noexcept {
		return std::span<const IpcContactPairGpu>(
			activePairs_.data(), std::min<size_t>( counters_.totalPairCount, cfg_.maxContactPairs ) );
	}
	[[nodiscard]] std::span<const IpcPairEvalOutputGpu> pairEvalOutputs() const noexcept {
		return std::span<const IpcPairEvalOutputGpu>(
			pairEvalOut_.data(), std::min<size_t>( counters_.totalPairCount, cfg_.maxContactPairs ) );
	}
	[[nodiscard]] std::span<const IpcVertexForceHessGpu> vertexAccumulators() const noexcept {
		return std::span<const IpcVertexForceHessGpu>( vertexAccum_.data(), vertices_.size() );
	}
	[[nodiscard]] IpcPairCountersGpu pairCounters() const noexcept { return counters_; }
	[[nodiscard]] IpcStepTelemetry lastTelemetry() const noexcept { return lastTelemetry_; }

private:
	void evaluateElasticSpringsCpu() noexcept {
		const uint32_t nv = static_cast<uint32_t>( vertices_.size() );
		for ( uint32_t i = 0u; i < nv; ++i ) {
			elasticForce_[i] = simd_make_float3( 0.0f, 0.0f, 0.0f );
			elasticHessDiag_[i] = simd_make_float3( 0.0f, 0.0f, 0.0f );
		}
		for ( const IpcElasticSpring& sp : springs_ ) {
			const IpcVertexGpu& v0 = vertices_[sp.i0];
			const IpcVertexGpu& v1 = vertices_[sp.i1];
			const simd_float3 d = simd_make_float3( v1.posX - v0.posX, v1.posY - v0.posY, v1.posZ - v0.posZ );
			const float len = simd_length( d );
			if ( len <= 1.0e-8f ) {
				continue;
			}
			const simd_float3 dir = d / len;
			const float stretch = len - sp.restLengthM;
			const simd_float3 f = dir * ( sp.stiffnessNpm * stretch );
			const float k = sp.stiffnessNpm;
			const float kOrtho = ( stretch > 0.0f ) ? ( k * ( stretch / len ) ) : 0.0f;
			const simd_float3 dSq = simd_make_float3( dir.x * dir.x, dir.y * dir.y, dir.z * dir.z );
			const simd_float3 hDiag =
				simd_make_float3( k * dSq.x + kOrtho * ( 1.0f - dSq.x ), k * dSq.y + kOrtho * ( 1.0f - dSq.y ),
								  k * dSq.z + kOrtho * ( 1.0f - dSq.z ) );
			elasticForce_[sp.i0] += f;
			elasticForce_[sp.i1] -= f;
			elasticHessDiag_[sp.i0] += hDiag;
			elasticHessDiag_[sp.i1] += hDiag;
		}
	}

	[[nodiscard]] double evaluateIncrementalPotentialCpu( float h ) const noexcept {
		const uint32_t nv = static_cast<uint32_t>( vertices_.size() );
		const double invH2 = 1.0 / std::max( static_cast<double>( h ) * static_cast<double>( h ), 1.0e-12 );
		double totalE = 0.0;
		for ( uint32_t i = 0u; i < nv; ++i ) {
			const IpcVertexGpu& v = vertices_[i];
			if ( v.invMass <= 0.0f ) {
				continue;
			}
			const double mass = 1.0 / static_cast<double>( v.invMass );
			const double dx = static_cast<double>( v.posX ) - static_cast<double>( targetPos_[i].x );
			const double dy = static_cast<double>( v.posY ) - static_cast<double>( targetPos_[i].y );
			const double dz = static_cast<double>( v.posZ ) - static_cast<double>( targetPos_[i].z );
			totalE += 0.5 * mass * invH2 * ( dx * dx + dy * dy + dz * dz );
		}
		for ( const IpcElasticSpring& sp : springs_ ) {
			const IpcVertexGpu& v0 = vertices_[sp.i0];
			const IpcVertexGpu& v1 = vertices_[sp.i1];
			const double dx = static_cast<double>( v1.posX ) - static_cast<double>( v0.posX );
			const double dy = static_cast<double>( v1.posY ) - static_cast<double>( v0.posY );
			const double dz = static_cast<double>( v1.posZ ) - static_cast<double>( v0.posZ );
			const double stretch = std::sqrt( dx * dx + dy * dy + dz * dz ) - static_cast<double>( sp.restLengthM );
			totalE += 0.5 * static_cast<double>( sp.stiffnessNpm ) * stretch * stretch;
		}
		const uint32_t activeN = std::min( counters_.totalPairCount, cfg_.maxContactPairs );
		for ( uint32_t p = 0u; p < activeN; ++p ) {
			totalE += static_cast<double>( pairEvalOut_[p].barrierValue );
		}
		return totalE;
	}

	IpcBarrierContactSolverConfig cfg_{};
	std::vector<IpcVertexGpu> vertices_{};
	std::vector<IpcTriangleGpu> triangles_{};
	std::vector<IpcEdgeGpu> edges_{};
	std::vector<IpcElasticSpring> springs_{};

	std::vector<uint32_t> triBucketCounts_{};
	std::vector<uint32_t> edgeBucketCounts_{};
	std::vector<uint32_t> triBucketItems_{};
	std::vector<uint32_t> edgeBucketItems_{};
	std::vector<IpcContactPairGpu> activePairs_{};
	std::vector<IpcPairEvalOutputGpu> pairEvalOut_{};
	std::vector<IpcVertexForceHessGpu> vertexAccum_{};

	std::vector<simd_float3> startPos_{};
	std::vector<simd_float3> targetPos_{};
	std::vector<simd_float3> disp_{};
	std::vector<simd_float3> trialPos_{};
	std::vector<simd_float3> elasticForce_{};
	std::vector<simd_float3> elasticHessDiag_{};

	IpcPairCountersGpu counters_{};
	IpcOverflowTelemetryGpu cpuOverflowTel_{};
	float lastBroadphaseMinDistM_ = std::numeric_limits<float>::infinity();
	uint32_t lastBroadphaseZeroCrossings_ = 0u;
	bool autoGrowOnOverflow_ = true;
	IpcStepTelemetry lastTelemetry_{};
};

// ============================================================================
// Live Apple Silicon Metal 3.1 GPU IPC Barrier Dispatcher (`#ifdef __OBJC__`)
// ============================================================================

#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string loadMergedIpcBarrierMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) -> std::string {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "IpcBarrierGpuDispatcher: missing Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/IpcBarrierContactSolver.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/IpcBarrierContactSolver.metal" );
	return merged;
}

class IpcBarrierGpuDispatcher {
public:
	IpcBarrierGpuDispatcher() = default;

	bool initialize( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
					 const IpcBarrierContactSolverConfig& cfg ) {
		release();
		cfg_ = cfg;
		if ( !cfg_.enabled || dev == nil || queue == nil || lib == nil ) {
			return !cfg_.enabled;
		}
		gpu_ = dev;
		queue_ = queue;

		auto makePso = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				return nil;
			}
			NSError* err = nil;
			return [gpu_ newComputePipelineStateWithFunction:fn error:&err];
		};

		pClear_ = makePso( @"ipcClearSpatialHashAndAccum" );
		pInsertTri_ = makePso( @"ipcInsertTrianglesIntoHash" );
		pInsertEdge_ = makePso( @"ipcInsertEdgesIntoHash" );
		pCollectPt_ = makePso( @"ipcCollectPtPairs" );
		pCollectEe_ = makePso( @"ipcCollectEePairs" );
		pPrepareIndirect_ = makePso( @"ipcPrepareIndirectArgs" );
		pAccum_ = makePso( @"ipcAccumulateBarrierAndFriction" );
		pDequantize_ = makePso( @"ipcDequantizeVertexAccum" );
		if ( pClear_ == nil || pInsertTri_ == nil || pInsertEdge_ == nil || pCollectPt_ == nil ||
			 pCollectEe_ == nil || pPrepareIndirect_ == nil || pAccum_ == nil || pDequantize_ == nil ) {
			release();
			return false;
		}
		const uint32_t rawAccumTg =
			static_cast<uint32_t>( std::min<NSUInteger>( 256u, pAccum_.maxTotalThreadsPerThreadgroup ) );
		accumTgSize_ = std::max<uint32_t>( 32u, ( rawAccumTg / 32u ) * 32u );

		const MTLResourceOptions opt = MTLResourceStorageModeShared;
		const MTLResourceOptions privOpt = MTLResourceStorageModePrivate;
		const size_t bucketSlots =
			static_cast<size_t>( cfg_.hashBucketCount ) * static_cast<size_t>( cfg_.bucketCapacity );

		bufVerts_ = [gpu_ newBufferWithLength:sizeof( IpcVertexGpu ) * cfg_.maxVertices options:opt];
		bufTris_ = [gpu_ newBufferWithLength:sizeof( IpcTriangleGpu ) * cfg_.maxTriangles options:opt];
		bufEdges_ = [gpu_ newBufferWithLength:sizeof( IpcEdgeGpu ) * cfg_.maxEdges options:opt];
		bufTriCounts_ = [gpu_ newBufferWithLength:sizeof( uint32_t ) * cfg_.hashBucketCount options:opt];
		bufEdgeCounts_ = [gpu_ newBufferWithLength:sizeof( uint32_t ) * cfg_.hashBucketCount options:opt];
		bufTriItems_ = [gpu_ newBufferWithLength:sizeof( uint32_t ) * bucketSlots options:opt];
		bufEdgeItems_ = [gpu_ newBufferWithLength:sizeof( uint32_t ) * bucketSlots options:opt];
		bufPairs_ = [gpu_ newBufferWithLength:sizeof( IpcContactPairGpu ) * cfg_.maxContactPairs options:opt];
		bufCounters_ = [gpu_ newBufferWithLength:sizeof( IpcPairCountersGpu ) options:opt];
		bufOverflowTel_ = [gpu_ newBufferWithLength:sizeof( IpcOverflowTelemetryGpu ) options:opt];
		bufIndirectArgs_ = [gpu_ newBufferWithLength:sizeof( IpcIndirectDispatchArgsGpu ) options:privOpt];
		bufVertexFixedAccum_ =
			[gpu_ newBufferWithLength:sizeof( IpcVertexForceHessFixedGpu ) * cfg_.maxVertices options:privOpt];
		bufVertexAccum_ =
			[gpu_ newBufferWithLength:sizeof( IpcVertexForceHessGpu ) * cfg_.maxVertices options:opt];
		bufPairEval_ = [gpu_ newBufferWithLength:sizeof( IpcPairEvalOutputGpu ) * cfg_.maxContactPairs options:opt];

		if ( bufVerts_ == nil || bufTris_ == nil || bufEdges_ == nil || bufTriCounts_ == nil ||
			 bufEdgeCounts_ == nil || bufTriItems_ == nil || bufEdgeItems_ == nil || bufPairs_ == nil ||
			 bufCounters_ == nil || bufOverflowTel_ == nil || bufIndirectArgs_ == nil ||
			 bufVertexFixedAccum_ == nil || bufVertexAccum_ == nil || bufPairEval_ == nil ) {
			release();
			return false;
		}
		std::memset( bufOverflowTel_.contents, 0, sizeof( IpcOverflowTelemetryGpu ) );
		initialized_ = true;
		return true;
	}

	void release() noexcept {
		initialized_ = false;
		accumTgSize_ = 256u;
		gpu_ = nil;
		queue_ = nil;
		pClear_ = nil;
		pInsertTri_ = nil;
		pInsertEdge_ = nil;
		pCollectPt_ = nil;
		pCollectEe_ = nil;
		pPrepareIndirect_ = nil;
		pAccum_ = nil;
		pDequantize_ = nil;
		bufVerts_ = nil;
		bufTris_ = nil;
		bufEdges_ = nil;
		bufTriCounts_ = nil;
		bufEdgeCounts_ = nil;
		bufTriItems_ = nil;
		bufEdgeItems_ = nil;
		bufPairs_ = nil;
		bufCounters_ = nil;
		bufOverflowTel_ = nil;
		bufIndirectArgs_ = nil;
		bufVertexFixedAccum_ = nil;
		bufVertexAccum_ = nil;
		bufPairEval_ = nil;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	void setAutoGrowOnOverflow( bool enable ) noexcept { autoGrowOnOverflow_ = enable; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return bufVerts_.length + bufTris_.length + bufEdges_.length + bufTriCounts_.length +
			   bufEdgeCounts_.length + bufTriItems_.length + bufEdgeItems_.length + bufPairs_.length +
			   bufCounters_.length + bufOverflowTel_.length + bufIndirectArgs_.length +
			   bufVertexFixedAccum_.length + bufVertexAccum_.length + bufPairEval_.length;
	}

	void uploadGeometry( const IpcBarrierContactSolver& solver ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		const auto verts = solver.vertices();
		const auto tris = solver.triangles();
		const auto edges = solver.edges();
		if ( !verts.empty() ) {
			std::memcpy( bufVerts_.contents, verts.data(), verts.size() * sizeof( IpcVertexGpu ) );
		}
		if ( !tris.empty() ) {
			std::memcpy( bufTris_.contents, tris.data(), tris.size() * sizeof( IpcTriangleGpu ) );
		}
		if ( !edges.empty() ) {
			std::memcpy( bufEdges_.contents, edges.data(), edges.size() * sizeof( IpcEdgeGpu ) );
		}
	}

	// Non-blocking fused single-encoder GPU IPC pass (1 MTLComputeCommandEncoder, indirect pAccum_,
	// wait-free 64-bit fixed-point accumulation + dequantize, explicit overflow telemetry).
	bool encodeStep( id<MTLCommandBuffer> cmd, const IpcUniformsGpu& u ) const noexcept {
		if ( !initialized_ || cmd == nil ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}

		auto dispatchGroups1D = []( id<MTLComputeCommandEncoder> e, id<MTLComputePipelineState> pso,
									uint32_t count ) {
			if ( count == 0u ) {
				return;
			}
			const uint32_t rawTg =
				static_cast<uint32_t>( std::min<NSUInteger>( 256u, pso.maxTotalThreadsPerThreadgroup ) );
			const uint32_t tg = std::max<uint32_t>( 32u, ( rawTg / 32u ) * 32u );
			const uint32_t groups = ( count + tg - 1u ) / tg;
			[e setComputePipelineState:pso];
			[e dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		};

		// Pass 0: Clear hash counts, counters, overflow telemetry & 64-bit fixed-point accumulators.
		[enc setBuffer:bufTriCounts_ offset:0u atIndex:0u];
		[enc setBuffer:bufEdgeCounts_ offset:0u atIndex:1u];
		[enc setBuffer:bufCounters_ offset:0u atIndex:2u];
		[enc setBuffer:bufVertexFixedAccum_ offset:0u atIndex:3u];
		[enc setBuffer:bufOverflowTel_ offset:0u atIndex:4u];
		[enc setBytes:&u length:sizeof( u ) atIndex:5u];
		dispatchGroups1D( enc, pClear_, std::max( u.hashBucketCount, std::max( u.vertexCount, 1u ) ) );

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 1 & 2: Insert triangles & edges into spatial hash with TG-aggregated overflow telemetry.
		if ( u.triangleCount > 0u ) {
			[enc setBuffer:bufVerts_ offset:0u atIndex:0u];
			[enc setBuffer:bufTris_ offset:0u atIndex:1u];
			[enc setBuffer:bufTriCounts_ offset:0u atIndex:2u];
			[enc setBuffer:bufTriItems_ offset:0u atIndex:3u];
			[enc setBuffer:bufOverflowTel_ offset:0u atIndex:4u];
			[enc setBytes:&u length:sizeof( u ) atIndex:5u];
			dispatchGroups1D( enc, pInsertTri_, u.triangleCount );
		}
		if ( u.edgeCount > 0u ) {
			[enc setBuffer:bufVerts_ offset:0u atIndex:0u];
			[enc setBuffer:bufEdges_ offset:0u atIndex:1u];
			[enc setBuffer:bufEdgeCounts_ offset:0u atIndex:2u];
			[enc setBuffer:bufEdgeItems_ offset:0u atIndex:3u];
			[enc setBuffer:bufOverflowTel_ offset:0u atIndex:4u];
			[enc setBytes:&u length:sizeof( u ) atIndex:5u];
			dispatchGroups1D( enc, pInsertEdge_, u.edgeCount );
		}

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 3 & 4: Collect PT & EE candidate pairs with SIMD-aggregated reservation & overflow telemetry.
		if ( u.vertexCount > 0u ) {
			[enc setBuffer:bufVerts_ offset:0u atIndex:0u];
			[enc setBuffer:bufTris_ offset:0u atIndex:1u];
			[enc setBuffer:bufTriCounts_ offset:0u atIndex:2u];
			[enc setBuffer:bufTriItems_ offset:0u atIndex:3u];
			[enc setBuffer:bufPairs_ offset:0u atIndex:4u];
			[enc setBuffer:bufCounters_ offset:0u atIndex:5u];
			[enc setBuffer:bufOverflowTel_ offset:0u atIndex:6u];
			[enc setBytes:&u length:sizeof( u ) atIndex:7u];
			dispatchGroups1D( enc, pCollectPt_, u.vertexCount );
		}
		if ( u.edgeCount > 0u ) {
			[enc setBuffer:bufVerts_ offset:0u atIndex:0u];
			[enc setBuffer:bufEdges_ offset:0u atIndex:1u];
			[enc setBuffer:bufEdgeCounts_ offset:0u atIndex:2u];
			[enc setBuffer:bufEdgeItems_ offset:0u atIndex:3u];
			[enc setBuffer:bufPairs_ offset:0u atIndex:4u];
			[enc setBuffer:bufCounters_ offset:0u atIndex:5u];
			[enc setBuffer:bufOverflowTel_ offset:0u atIndex:6u];
			[enc setBytes:&u length:sizeof( u ) atIndex:7u];
			dispatchGroups1D( enc, pCollectEe_, u.edgeCount );
		}

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 4b: Prepare indirect dispatch args sized strictly to actual activePairCount (32-padded TG).
		const uint32_t accumTg = accumTgSize_;
		[enc setComputePipelineState:pPrepareIndirect_];
		[enc setBuffer:bufCounters_ offset:0u atIndex:0u];
		[enc setBuffer:bufIndirectArgs_ offset:0u atIndex:1u];
		[enc setBytes:&u length:sizeof( u ) atIndex:2u];
		[enc setBytes:&accumTg length:sizeof( accumTg ) atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 5: Indirectly evaluate & accumulate C^2 barrier + smooth friction via wait-free 64-bit fixed-point.
		[enc setComputePipelineState:pAccum_];
		[enc setBuffer:bufVerts_ offset:0u atIndex:0u];
		[enc setBuffer:bufPairs_ offset:0u atIndex:1u];
		[enc setBuffer:bufCounters_ offset:0u atIndex:2u];
		[enc setBuffer:bufVertexFixedAccum_ offset:0u atIndex:3u];
		[enc setBuffer:bufPairEval_ offset:0u atIndex:4u];
		[enc setBytes:&u length:sizeof( u ) atIndex:5u];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirectArgs_
							   indirectBufferOffset:0u
							  threadsPerThreadgroup:MTLSizeMake( accumTg, 1u, 1u )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 6: Dequantize 64-bit fixed-point vertex accumulators -> FP32 output buffer.
		if ( u.vertexCount > 0u ) {
			[enc setBuffer:bufVertexFixedAccum_ offset:0u atIndex:0u];
			[enc setBuffer:bufVertexAccum_ offset:0u atIndex:1u];
			[enc setBytes:&u length:sizeof( u ) atIndex:2u];
			dispatchGroups1D( enc, pDequantize_, u.vertexCount );
		}

		[enc endEncoding];
		return true;
	}

	// Grows GPU hash bucket / contact pair buffers if overflow telemetry reports saturation.
	bool growBuffersForOverflow( const IpcOverflowTelemetryGpu& ov, const IpcPairCountersGpu& cnt ) {
		if ( !initialized_ ) {
			return false;
		}
		constexpr uint32_t kMaxBucketCapCeiling = 1024u;
		constexpr uint32_t kMaxPairsCeiling = 4194304u;
		const MTLResourceOptions opt = MTLResourceStorageModeShared;
		bool grew = false;

		if ( ( ov.triHashBucketOverflowCount > 0u || ov.edgeHashBucketOverflowCount > 0u ) &&
			 cfg_.bucketCapacity < kMaxBucketCapCeiling ) {
			uint32_t peakBucket = cfg_.bucketCapacity;
			const auto* triCnts = static_cast<const uint32_t*>( bufTriCounts_.contents );
			const auto* edgeCnts = static_cast<const uint32_t*>( bufEdgeCounts_.contents );
			for ( uint32_t b = 0u; b < cfg_.hashBucketCount; ++b ) {
				peakBucket = std::max( peakBucket, std::max( triCnts[b], edgeCnts[b] ) );
			}
			const uint32_t newCap =
				std::min( kMaxBucketCapCeiling, std::max( cfg_.bucketCapacity * 2u, peakBucket + 8u ) );
			if ( newCap > cfg_.bucketCapacity ) {
				const size_t newSlots =
					static_cast<size_t>( cfg_.hashBucketCount ) * static_cast<size_t>( newCap );
				id<MTLBuffer> newTriItems = [gpu_ newBufferWithLength:sizeof( uint32_t ) * newSlots options:opt];
				id<MTLBuffer> newEdgeItems = [gpu_ newBufferWithLength:sizeof( uint32_t ) * newSlots options:opt];
				if ( newTriItems == nil || newEdgeItems == nil ) {
					return false;
				}
				bufTriItems_ = newTriItems;
				bufEdgeItems_ = newEdgeItems;
				cfg_.bucketCapacity = newCap;
				grew = true;
			}
		}

		if ( ov.contactPairOverflowCount > 0u && cfg_.maxContactPairs < kMaxPairsCeiling ) {
			const uint32_t newMaxPairs =
				std::min( kMaxPairsCeiling, std::max( cfg_.maxContactPairs * 2u, cnt.totalPairCount + 1024u ) );
			if ( newMaxPairs > cfg_.maxContactPairs ) {
				id<MTLBuffer> newPairs =
					[gpu_ newBufferWithLength:sizeof( IpcContactPairGpu ) * newMaxPairs options:opt];
				id<MTLBuffer> newPairEval =
					[gpu_ newBufferWithLength:sizeof( IpcPairEvalOutputGpu ) * newMaxPairs options:opt];
				if ( newPairs == nil || newPairEval == nil ) {
					return false;
				}
				bufPairs_ = newPairs;
				bufPairEval_ = newPairEval;
				cfg_.maxContactPairs = newMaxPairs;
				grew = true;
			}
		}
		return grew;
	}

	// Synchronous wrapper delegating to fused encodeStep() with automatic overflow growth/re-run & loud failure.
	bool dispatchCollectAndAccumulate( const IpcUniformsGpu& u ) {
		if ( !initialized_ ) {
			return false;
		}
		IpcUniformsGpu uEff = u;
		uEff.bucketCapacity = std::min( u.bucketCapacity, cfg_.bucketCapacity );
		uEff.maxPairs = std::min( u.maxPairs, cfg_.maxContactPairs );

		constexpr uint32_t kMaxRetries = 4u;
		for ( uint32_t attempt = 0u; attempt < kMaxRetries; ++attempt ) {
			id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
			if ( cmd == nil || !encodeStep( cmd, uEff ) ) {
				return false;
			}
			[cmd commit];
			[cmd waitUntilCompleted];
			if ( cmd.status != MTLCommandBufferStatusCompleted ) {
				return false;
			}

			const IpcOverflowTelemetryGpu ov = readOverflowTelemetry();
			const bool hashOv =
				( ov.triHashBucketOverflowCount > 0u || ov.edgeHashBucketOverflowCount > 0u );
			const bool pairOv = ( ov.contactPairOverflowCount > 0u );
			if ( !hashOv && !pairOv ) {
				return true;
			}
			if ( !autoGrowOnOverflow_ || attempt + 1u >= kMaxRetries ) {
				return false; // Loud error: never silently drop IPC barrier pairs!
			}
			const IpcPairCountersGpu cnt = readCounters();
			if ( !growBuffersForOverflow( ov, cnt ) ) {
				return false;
			}
			uEff.bucketCapacity = cfg_.bucketCapacity;
			uEff.maxPairs = cfg_.maxContactPairs;
		}
		return false;
	}

	bool stepGpu( const IpcUniformsGpu& u ) { return dispatchCollectAndAccumulate( u ); }

	[[nodiscard]] IpcPairCountersGpu readCounters() const noexcept {
		IpcPairCountersGpu out{};
		if ( initialized_ ) {
			std::memcpy( &out, bufCounters_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] IpcOverflowTelemetryGpu readOverflowTelemetry() const noexcept {
		IpcOverflowTelemetryGpu out{};
		if ( initialized_ && bufOverflowTel_ != nil ) {
			std::memcpy( &out, bufOverflowTel_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] uint32_t lastHashBucketOverflowCount() const noexcept {
		const IpcOverflowTelemetryGpu ov = readOverflowTelemetry();
		return ov.triHashBucketOverflowCount + ov.edgeHashBucketOverflowCount;
	}

	[[nodiscard]] uint32_t lastContactPairOverflowCount() const noexcept {
		return readOverflowTelemetry().contactPairOverflowCount;
	}

	[[nodiscard]] bool hasOverflow() const noexcept {
		const IpcOverflowTelemetryGpu ov = readOverflowTelemetry();
		return ( ov.triHashBucketOverflowCount > 0u || ov.edgeHashBucketOverflowCount > 0u ||
				 ov.contactPairOverflowCount > 0u );
	}

	void readVertexAccumulators( std::span<IpcVertexForceHessGpu> dst ) const noexcept {
		if ( !initialized_ || dst.empty() ) {
			return;
		}
		const size_t n = std::min<size_t>( dst.size(), cfg_.maxVertices );
		std::memcpy( dst.data(), bufVertexAccum_.contents, n * sizeof( IpcVertexForceHessGpu ) );
	}

	void readPairEvals( std::span<IpcPairEvalOutputGpu> dst ) const noexcept {
		if ( !initialized_ || dst.empty() ) {
			return;
		}
		const size_t n = std::min<size_t>( dst.size(), cfg_.maxContactPairs );
		std::memcpy( dst.data(), bufPairEval_.contents, n * sizeof( IpcPairEvalOutputGpu ) );
	}

private:
	IpcBarrierContactSolverConfig cfg_{};
	uint32_t accumTgSize_ = 256u;
	bool initialized_ = false;
	bool autoGrowOnOverflow_ = true;
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pClear_ = nil;
	id<MTLComputePipelineState> pInsertTri_ = nil;
	id<MTLComputePipelineState> pInsertEdge_ = nil;
	id<MTLComputePipelineState> pCollectPt_ = nil;
	id<MTLComputePipelineState> pCollectEe_ = nil;
	id<MTLComputePipelineState> pPrepareIndirect_ = nil;
	id<MTLComputePipelineState> pAccum_ = nil;
	id<MTLComputePipelineState> pDequantize_ = nil;
	id<MTLBuffer> bufVerts_ = nil;
	id<MTLBuffer> bufTris_ = nil;
	id<MTLBuffer> bufEdges_ = nil;
	id<MTLBuffer> bufTriCounts_ = nil;
	id<MTLBuffer> bufEdgeCounts_ = nil;
	id<MTLBuffer> bufTriItems_ = nil;
	id<MTLBuffer> bufEdgeItems_ = nil;
	id<MTLBuffer> bufPairs_ = nil;
	id<MTLBuffer> bufCounters_ = nil;
	id<MTLBuffer> bufOverflowTel_ = nil;
	id<MTLBuffer> bufIndirectArgs_ = nil;
	id<MTLBuffer> bufVertexFixedAccum_ = nil;
	id<MTLBuffer> bufVertexAccum_ = nil;
	id<MTLBuffer> bufPairEval_ = nil;
};

#endif // defined(__OBJC__) && defined(__APPLE__)

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_HPP
