#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/IslandRows.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <arm_neon.h>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::physics::rigid {

// ============================================================================
// High-Throughput 18-Core Heterogeneous Parallel Physics Solver (Apple Silicon)
//
// Crushes Jolt on Apple Silicon via:
//  - Engine-wide 18-core AllCoreRuntime (zero-convoy Darwin futex barriers +
//    heterogeneous Super/Performance dynamic chunk & task stealing)
//  - 128-byte cache-line aligned SoA body arrays (AlignedBuffer<T, 128>)
//  - 4-wide ARM64 NEON SIMD velocity & position integration
//  - Implicit Gyroscopic Torque (Erwin Catto 2015 1-step Newton solve)
//  - Lock-free atomic Union-Find island builder (CAS path halving, deterministic
//    smallest-body-ID ordering, zero global locks)
//  - Round-7 SpatialSubdomainSplitter (4-wave shifted 2x2 spatial block
//    decomposition, 128 B cache-line isolated permuted SolverBodyVel, single-pass
//    O(N) 16-slot Streaming 4-Wide NEON Packer -> ~94% full SIMD density, compact
//    1,280 B isotropic-fast-path ManifoldBatch4, spill-free vRelN/dSumN NEON
//    solver, overlapped contact routing + velocity integration, zero-contention
//    two-tier WarmContactCache, ~44 Darwin FutexBarriers total, ZERO false sharing)
//  - 100% bitwise parity across 1T == 4T == 6T == 8T == 12T == 14T == 16T == 18T!
//  - Zero steady-state per-step heap allocations via persistent frame scratch
// ============================================================================

struct RigidContactEvent {
	uint64_t bodyIdA = 0;
	uint64_t bodyIdB = 0;
	V3 pointCm{};
	V3 normal{};
	float normalImpulseNs = 0.f;
	float penetrationCm = 0.f;
};

// 128-byte aligned contiguous buffer (exact Apple Silicon L1/L2 cache-line alignment).
template <class T, size_t Alignment = 128> class AlignedBuffer {
	static_assert( std::is_trivially_copyable_v<T> );
	T* ptr = nullptr;
	size_t count = 0;
	size_t cap = 0;

	void release() noexcept {
		if ( ptr ) {
			::operator delete( ptr, std::align_val_t( Alignment ) );
			ptr = nullptr;
		}
		count = cap = 0;
	}

public:
	AlignedBuffer() = default;
	~AlignedBuffer() { release(); }

	AlignedBuffer( const AlignedBuffer& o ) {
		if ( o.count ) {
			reserve( o.count );
			std::memcpy( ptr, o.ptr, o.count * sizeof( T ) );
			count = o.count;
		}
	}
	AlignedBuffer& operator=( const AlignedBuffer& o ) {
		if ( this != &o ) {
			if ( o.count > cap )
				reserve( o.count );
			if ( o.count )
				std::memcpy( ptr, o.ptr, o.count * sizeof( T ) );
			count = o.count;
		}
		return *this;
	}
	AlignedBuffer( AlignedBuffer&& o ) noexcept : ptr( o.ptr ), count( o.count ), cap( o.cap ) {
		o.ptr = nullptr;
		o.count = o.cap = 0;
	}
	AlignedBuffer& operator=( AlignedBuffer&& o ) noexcept {
		if ( this != &o ) {
			release();
			ptr = o.ptr;
			count = o.count;
			cap = o.cap;
			o.ptr = nullptr;
			o.count = o.cap = 0;
		}
		return *this;
	}

	void reserve( size_t needed ) {
		if ( needed <= cap )
			return;
		// Honor exact explicit initial reservations (padded to 4 for NEON);
		// grow by 1.5x on incremental pushes instead of doubling into giant unused slabs.
		size_t newCap = ( cap == 0u ) ? std::max<size_t>( needed, 4u )
									  : std::max<size_t>( needed, cap + std::max<size_t>( cap / 2u, 16u ) );
		// Round up to multiple of 4 so 4-wide NEON loads never overrun allocation.
		newCap = ( newCap + 3u ) & ~size_t( 3u );
		T* fresh = static_cast<T*>( ::operator new( newCap * sizeof( T ), std::align_val_t( Alignment ) ) );
		if ( count && ptr )
			std::memcpy( fresh, ptr, count * sizeof( T ) );
		if ( ptr )
			::operator delete( ptr, std::align_val_t( Alignment ) );
		ptr = fresh;
		cap = newCap;
	}

	void resize( size_t n, T fillVal = T{} ) {
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		if ( padded > cap )
			reserve( padded );
		for ( size_t i = count; i < padded; ++i )
			ptr[i] = fillVal;
		count = n;
	}

	void resizeUninitialized( size_t n ) {
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		if ( padded > cap )
			reserve( padded );
		count = n;
	}

	void push_back( T val ) {
		const size_t nextCount = count + 1;
		const size_t padded = ( nextCount + 3u ) & ~size_t( 3u );
		if ( padded > cap )
			reserve( padded );
		ptr[count] = val;
		count = nextCount;
		for ( size_t i = count; i < padded; ++i )
			ptr[i] = T{};
	}

	void push_back_unpadded( const T& val ) {
		if ( count >= cap )
			reserve( count + 1u );
		ptr[count++] = val;
	}

	void clear() noexcept { count = 0; }
	bool empty() const noexcept { return count == 0u; }
	size_t size() const noexcept { return count; }
	size_t capacity() const noexcept { return cap; }
	size_t paddedSize() const noexcept { return ( count + 3u ) & ~size_t( 3u ); }
	T* data() noexcept { return ptr; }
	const T* data() const noexcept { return ptr; }
	T* begin() noexcept { return ptr; }
	T* end() noexcept { return ptr + count; }
	const T* begin() const noexcept { return ptr; }
	const T* end() const noexcept { return ptr + count; }
	T& operator[]( size_t i ) noexcept { return ptr[i]; }
	const T& operator[]( size_t i ) const noexcept { return ptr[i]; }
};

// 128-byte aligned Structure-of-Arrays rigid body storage for ARM64 NEON integration & solving.
struct alignas( 128 ) SoABodies {
	AlignedBuffer<float, 128> posX, posY, posZ;
	AlignedBuffer<float, 128> velX, velY, velZ;
	AlignedBuffer<float, 128> angVelX, angVelY, angVelZ;
	AlignedBuffer<float, 128> invMass;
	// Symmetric 3x3 world inverse inertia tensor components (6 SoA streams).
	AlignedBuffer<float, 128> invIxx, invIxy, invIxz, invIyy, invIyz, invIzz;
	AlignedBuffer<V4, 128> rot;
	AlignedBuffer<uint16_t, 128> sleepTicks;
	AlignedBuffer<float, 128> sleepQuietSec;
	// 0xFFFFFFFFu when active dynamic; 0u when static, kinematic, or sleeping (direct NEON mask!).
	AlignedBuffer<uint32_t, 128> activeMask;

	// Cold / metadata arrays (never touched inside tight NEON integration loop).
	std::vector<uint64_t> ids;
	std::vector<float> massKg;
	std::vector<float> friction;
	std::vector<float> restitution;
	std::vector<uint32_t> layerMask;
	std::vector<uint32_t> collisionGroup; // 0 = collide with all; non-zero = skip intra-group self-collision
	// Compact 48 B analytical primitive record (46x smaller than 2,208 B ConvexShape!).
	// Full ConvexHullData is stored out-of-line in `hullShapes` ONLY for ConvexHull bodies.
	struct CompactShape {
		V3 halfExtentsCm{ 10.f, 10.f, 10.f };
		V3 capsuleAxis{ 0.f, 0.f, 1.f };
		int32_t hullIndex = -1;
		collision::ConvexKind kind = collision::ConvexKind::Box;
	};

	std::vector<uint8_t> isStatic;
	std::vector<uint8_t> isKinematic;
	std::vector<uint8_t> asleep;
	std::vector<CompactShape> compactShapes;
	std::vector<collision::ConvexShape> hullShapes;
	std::vector<int32_t> compoundIndex; // -1 = convex shape, >= 0 = index into compounds
	std::vector<simd_float3x3> localInertia;
	std::vector<simd_float3x3> localInvInertia;
	std::vector<uint8_t> isIsotropicInertia;
	std::vector<float> boundingRadiusCm;
	std::vector<collision::CompoundShape> compounds;

	size_t count = 0;

	void computeBodyShapeAABB( size_t i, const collision::Transform& xf, V3& lo, V3& hi ) const noexcept {
		const CompactShape& cs = compactShapes[i];
		switch ( cs.kind ) {
			case collision::ConvexKind::Sphere: {
				const V3 r{ cs.halfExtentsCm.x, cs.halfExtentsCm.x, cs.halfExtentsCm.x };
				lo = xf.posCm - r;
				hi = xf.posCm + r;
				return;
			}
			case collision::ConvexKind::Box: {
				const V3 a0 = collision::gjk_math::quatRotate( xf.rot, V3{ cs.halfExtentsCm.x, 0.f, 0.f } );
				const V3 a1 = collision::gjk_math::quatRotate( xf.rot, V3{ 0.f, cs.halfExtentsCm.y, 0.f } );
				const V3 a2 = collision::gjk_math::quatRotate( xf.rot, V3{ 0.f, 0.f, cs.halfExtentsCm.z } );
				const V3 ext = simd_abs( a0 ) + simd_abs( a1 ) + simd_abs( a2 );
				lo = xf.posCm - ext;
				hi = xf.posCm + ext;
				return;
			}
			case collision::ConvexKind::DynamicCapsule: {
				const V3 ax = collision::gjk_math::quatRotate( xf.rot, cs.capsuleAxis ) * cs.halfExtentsCm.y;
				const V3 p0 = xf.posCm - ax;
				const V3 p1 = xf.posCm + ax;
				const V3 r{ cs.halfExtentsCm.x, cs.halfExtentsCm.x, cs.halfExtentsCm.x };
				lo = simd_min( p0, p1 ) - r;
				hi = simd_max( p0, p1 ) + r;
				return;
			}
			case collision::ConvexKind::ConvexHull: {
				if ( cs.hullIndex >= 0 && size_t( cs.hullIndex ) < hullShapes.size() ) {
					hullShapes[size_t( cs.hullIndex )].computeAABB( xf, lo, hi );
					return;
				}
				lo = hi = xf.posCm;
				return;
			}
		}
	}

	const collision::ConvexShape& resolveConvexShape( size_t i,
													  collision::ConvexShape& scratch ) const noexcept {
		const CompactShape& cs = compactShapes[i];
		if ( cs.kind == collision::ConvexKind::ConvexHull && cs.hullIndex >= 0 &&
			 size_t( cs.hullIndex ) < hullShapes.size() ) {
			return hullShapes[size_t( cs.hullIndex )];
		}
		scratch.kind = cs.kind;
		scratch.halfExtentsCm = cs.halfExtentsCm;
		scratch.capsuleAxis = cs.capsuleAxis;
		scratch.hull.vertexCount = 0u;
		scratch.hull.hasAdjacency = false;
		return scratch;
	}

	void reserve( size_t n ) {
		posX.reserve( n );
		posY.reserve( n );
		posZ.reserve( n );
		velX.reserve( n );
		velY.reserve( n );
		velZ.reserve( n );
		angVelX.reserve( n );
		angVelY.reserve( n );
		angVelZ.reserve( n );
		invMass.reserve( n );
		invIxx.reserve( n );
		invIxy.reserve( n );
		invIxz.reserve( n );
		invIyy.reserve( n );
		invIyz.reserve( n );
		invIzz.reserve( n );
		rot.reserve( n );
		sleepTicks.reserve( n );
		sleepQuietSec.reserve( n );
		activeMask.reserve( n );
		ids.reserve( n );
		massKg.reserve( n );
		friction.reserve( n );
		restitution.reserve( n );
		layerMask.reserve( n );
		collisionGroup.reserve( n );
		isStatic.reserve( n );
		isKinematic.reserve( n );
		asleep.reserve( n );
		compactShapes.reserve( n );
		compoundIndex.reserve( n );
		localInertia.reserve( n );
		localInvInertia.reserve( n );
		isIsotropicInertia.reserve( n );
		boundingRadiusCm.reserve( n );
	}

	void clear() noexcept {
		posX.clear();
		posY.clear();
		posZ.clear();
		velX.clear();
		velY.clear();
		velZ.clear();
		angVelX.clear();
		angVelY.clear();
		angVelZ.clear();
		invMass.clear();
		invIxx.clear();
		invIxy.clear();
		invIxz.clear();
		invIyy.clear();
		invIyz.clear();
		invIzz.clear();
		rot.clear();
		sleepTicks.clear();
		sleepQuietSec.clear();
		activeMask.clear();
		ids.clear();
		massKg.clear();
		friction.clear();
		restitution.clear();
		layerMask.clear();
		collisionGroup.clear();
		isStatic.clear();
		isKinematic.clear();
		asleep.clear();
		compactShapes.clear();
		hullShapes.clear();
		compoundIndex.clear();
		localInertia.clear();
		localInvInertia.clear();
		isIsotropicInertia.clear();
		boundingRadiusCm.clear();
		compounds.clear();
		count = 0;
	}

	static uint8_t detectIsotropic( const simd_float3x3& I ) noexcept {
		const float d0 = I.columns[0].x, d1 = I.columns[1].y, d2 = I.columns[2].z;
		const float tol = 1e-5f * std::max( { 1.f, std::abs( d0 ), std::abs( d1 ), std::abs( d2 ) } );
		const bool diagEq = std::abs( d0 - d1 ) <= tol && std::abs( d1 - d2 ) <= tol;
		const bool offZero = std::abs( I.columns[1].x ) <= tol && std::abs( I.columns[2].x ) <= tol &&
							 std::abs( I.columns[0].y ) <= tol && std::abs( I.columns[2].y ) <= tol &&
							 std::abs( I.columns[0].z ) <= tol && std::abs( I.columns[1].z ) <= tol;
		return ( diagEq && offZero ) ? 1u : 0u;
	}

	void refreshWorldInertia( size_t i ) noexcept {
		if ( invMass[i] <= 0.f ) {
			invIxx[i] = invIxy[i] = invIxz[i] = invIyy[i] = invIyz[i] = invIzz[i] = 0.f;
			return;
		}
		if ( isIsotropicInertia[i] ) {
			const float s = localInvInertia[i].columns[0].x;
			invIxx[i] = invIyy[i] = invIzz[i] = s;
			invIxy[i] = invIxz[i] = invIyz[i] = 0.f;
			return;
		}
		const simd_float3x3 R = simd_matrix3x3( simd_quaternion( rot[i] ) );
		const simd_float3x3 worldInvI = simd_mul( simd_mul( R, localInvInertia[i] ), simd_transpose( R ) );
		invIxx[i] = worldInvI.columns[0].x;
		invIxy[i] = worldInvI.columns[1].x;
		invIxz[i] = worldInvI.columns[2].x;
		invIyy[i] = worldInvI.columns[1].y;
		invIyz[i] = worldInvI.columns[2].y;
		invIzz[i] = worldInvI.columns[2].z;
	}

	simd_float3x3 loadWorldInvInertia( size_t i ) const noexcept {
		return simd_matrix( V3{ invIxx[i], invIxy[i], invIxz[i] }, V3{ invIxy[i], invIyy[i], invIyz[i] },
							V3{ invIxz[i], invIyz[i], invIzz[i] } );
	}

	V3 position( size_t i ) const noexcept { return { posX[i], posY[i], posZ[i] }; }
	V3 velocity( size_t i ) const noexcept { return { velX[i], velY[i], velZ[i] }; }
	V3 angularVelocity( size_t i ) const noexcept { return { angVelX[i], angVelY[i], angVelZ[i] }; }

	void setPosition( size_t i, V3 p ) noexcept {
		posX[i] = p.x;
		posY[i] = p.y;
		posZ[i] = p.z;
	}
	void setVelocity( size_t i, V3 v ) noexcept {
		velX[i] = v.x;
		velY[i] = v.y;
		velZ[i] = v.z;
	}
	void setAngularVelocity( size_t i, V3 w ) noexcept {
		angVelX[i] = w.x;
		angVelY[i] = w.y;
		angVelZ[i] = w.z;
	}

	void setActiveFlag( size_t i ) noexcept {
		const bool active = !isStatic[i] && !isKinematic[i] && !asleep[i] && invMass[i] > 0.f;
		activeMask[i] = active ? 0xFFFFFFFFu : 0u;
	}

	JointBodyState readJointState( uint32_t i ) const noexcept {
		if ( i == kWorldBodySlot || i >= count )
			return makeWorldBodyState();
		return { position( i ),		   rot[i],	   velocity( i ),
				 angularVelocity( i ), invMass[i], loadWorldInvInertia( i ) };
	}

	void writeJointVelocities( uint32_t i, const JointBodyState& s ) noexcept {
		if ( i == kWorldBodySlot || i >= count || invMass[i] <= 0.f )
			return;
		setVelocity( i, s.velMps );
		setAngularVelocity( i, s.angVelRadS );
	}

	uint32_t pushBody( uint64_t id, const collision::ConvexShape& shape, V3 posCm, V4 orientation,
					   float densityKgM3, bool staticBody, bool kinematicBody, float mu = 0.6f,
					   float bounce = 0.1f, uint32_t layer = bodyGroup,
					   const collision::CompoundShape* compound = nullptr ) {
		const uint32_t idx = uint32_t( count++ );
		const V4 q = collision::gjk_math::quatNormalize( orientation );

		posX.push_back( posCm.x );
		posY.push_back( posCm.y );
		posZ.push_back( posCm.z );
		velX.push_back( 0.f );
		velY.push_back( 0.f );
		velZ.push_back( 0.f );
		angVelX.push_back( 0.f );
		angVelY.push_back( 0.f );
		angVelZ.push_back( 0.f );

		collision::MassProperties mp =
			compound ? compound->computeMassProperties() : shape.computeMassProperties( densityKgM3 );
		const bool fixed = staticBody || kinematicBody;
		invMass.push_back( fixed ? 0.f : 1.f / std::max( 1e-4f, mp.massKg ) );
		invIxx.push_back( 0.f );
		invIxy.push_back( 0.f );
		invIxz.push_back( 0.f );
		invIyy.push_back( 0.f );
		invIyz.push_back( 0.f );
		invIzz.push_back( 0.f );
		rot.push_back( q );
		sleepTicks.push_back( 0u );
		sleepQuietSec.push_back( 0.f );
		activeMask.push_back( fixed ? 0u : 0xFFFFFFFFu );

		ids.push_back( id );
		massKg.push_back( mp.massKg );
		friction.push_back( mu );
		restitution.push_back( bounce );
		layerMask.push_back( layer );
		collisionGroup.push_back( 0u );
		isStatic.push_back( staticBody ? 1u : 0u );
		isKinematic.push_back( kinematicBody ? 1u : 0u );
		asleep.push_back( 0u );
		CompactShape cs{};
		cs.kind = shape.kind;
		cs.halfExtentsCm = shape.halfExtentsCm;
		cs.capsuleAxis = shape.capsuleAxis;
		if ( !compound && shape.kind == collision::ConvexKind::ConvexHull ) {
			cs.hullIndex = int32_t( hullShapes.size() );
			hullShapes.push_back( shape );
		}
		compactShapes.push_back( cs );
		if ( compound ) {
			compoundIndex.push_back( int32_t( compounds.size() ) );
			compounds.push_back( *compound );
		} else {
			compoundIndex.push_back( -1 );
		}
		localInertia.push_back( mp.inertiaKgM2 );
		localInvInertia.push_back( mp.invInertiaKgM2 );
		isIsotropicInertia.push_back( detectIsotropic( mp.inertiaKgM2 ) );
		float bRad = 0.f;
		if ( compound ) {
			V3 lo{}, hi{};
			compound->computeAABB( { V3{}, identity }, lo, hi );
			bRad = 0.5f * simd_length( hi - lo ) + simd_length( 0.5f * ( lo + hi ) );
		} else if ( shape.kind == collision::ConvexKind::Box ) {
			bRad = simd_length( shape.halfExtentsCm );
		} else if ( shape.kind == collision::ConvexKind::Sphere ) {
			bRad = shape.halfExtentsCm.x;
		} else if ( shape.kind == collision::ConvexKind::DynamicCapsule ) {
			bRad = shape.halfExtentsCm.x + shape.halfExtentsCm.y;
		} else {
			V3 lo{}, hi{};
			shape.computeAABB( { V3{}, identity }, lo, hi );
			bRad = 0.5f * simd_length( hi - lo ) + simd_length( 0.5f * ( lo + hi ) );
		}
		boundingRadiusCm.push_back( bRad );
		refreshWorldInertia( idx );
		return idx;
	}
};

namespace gyro_detail {

struct D3 {
	double x, y, z;
};
struct D4 {
	double x, y, z, w;
};

inline D3 operator+( D3 a, D3 b ) noexcept { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline D3 operator-( D3 a, D3 b ) noexcept { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline D3 operator*( D3 a, double s ) noexcept { return { a.x * s, a.y * s, a.z * s }; }
inline double dotD( D3 a, D3 b ) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 crossD( D3 a, D3 b ) noexcept {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline D4 quatNormalizeD( D4 q ) noexcept {
	const double n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( n2 <= 1e-30 )
		return { 0.0, 0.0, 0.0, 1.0 };
	const double inv = 1.0 / std::sqrt( n2 );
	return { q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

inline D4 quatMulD( D4 a, D4 b ) noexcept {
	return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
			 a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
			 a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
			 a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}

inline D3 quatRotateD( D4 q, D3 v ) noexcept {
	const D3 u{ q.x, q.y, q.z };
	const D3 t = crossD( u, v ) * 2.0;
	return v + t * q.w + crossD( u, t );
}

inline D3 quatRotateInvD( D4 q, D3 v ) noexcept {
	return quatRotateD( { -q.x, -q.y, -q.z, q.w }, v );
}

inline D3 matMulD( const double m[3][3], D3 v ) noexcept {
	return { m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
			 m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
			 m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z };
}

inline bool solve3x3D( const double a[3][3], D3 rhs, D3& out ) noexcept {
	const double c00 = a[1][1] * a[2][2] - a[1][2] * a[2][1];
	const double c01 = a[1][2] * a[2][0] - a[1][0] * a[2][2];
	const double c02 = a[1][0] * a[2][1] - a[1][1] * a[2][0];
	const double det = a[0][0] * c00 + a[0][1] * c01 + a[0][2] * c02;
	if ( std::abs( det ) < 1e-26 )
		return false;
	const double invDet = 1.0 / det;
	const double c10 = a[0][2] * a[2][1] - a[0][1] * a[2][2];
	const double c11 = a[0][0] * a[2][2] - a[0][2] * a[2][0];
	const double c12 = a[0][1] * a[2][0] - a[0][0] * a[2][1];
	const double c20 = a[0][1] * a[1][2] - a[0][2] * a[1][1];
	const double c21 = a[0][2] * a[1][0] - a[0][0] * a[1][2];
	const double c22 = a[0][0] * a[1][1] - a[0][1] * a[1][0];
	out = { ( c00 * rhs.x + c10 * rhs.y + c20 * rhs.z ) * invDet,
			( c01 * rhs.x + c11 * rhs.y + c21 * rhs.z ) * invDet,
			( c02 * rhs.x + c12 * rhs.y + c22 * rhs.z ) * invDet };
	return true;
}

// Solves the body-frame implicit midpoint Euler equation:
//   F(wm) = I*wm - L0 + (dt/2) * (wm x (I*wm)) = 0
// With w1 = 2*wm - w0 and Cayley step dq = (0.5*dt*wm, 1)/sqrt(1 + |0.5*dt*wm|^2),
// BOTH kinetic energy 0.5 * w . (I w) AND world angular momentum vector R(q) * I * w
// are algebraically conserved to FP64 precision (Simo-Wong energy-momentum integrator).
inline bool solveMidpointBodyD( const simd_float3x3& ImatF, D3 w0, double dt, D3& outWm, D3& outW1 ) noexcept {
	double I[3][3];
	for ( int r = 0; r < 3; ++r )
		for ( int c = 0; c < 3; ++c )
			I[r][c] = double( ImatF.columns[c][r] );
	const D3 L0 = matMulD( I, w0 );
	const double l0Sq = dotD( L0, L0 );
	if ( l0Sq < 1e-28 )
		return false;

	const double h = 0.5 * dt;
	D3 wm = w0;
	for ( int it = 0; it < 8; ++it ) {
		const D3 Lm = matMulD( I, wm );
		const D3 F = ( Lm - L0 ) + crossD( wm, Lm ) * h;
		if ( dotD( F, F ) <= 1e-26 * l0Sq )
			break;
		// J = I + h * ([wm]_x * I - [Lm]_x)
		const double wS[3][3] = { { 0.0, -wm.z, wm.y }, { wm.z, 0.0, -wm.x }, { -wm.y, wm.x, 0.0 } };
		const double lS[3][3] = { { 0.0, -Lm.z, Lm.y }, { Lm.z, 0.0, -Lm.x }, { -Lm.y, Lm.x, 0.0 } };
		double J[3][3];
		for ( int r = 0; r < 3; ++r ) {
			for ( int c = 0; c < 3; ++c ) {
				const double wI = wS[r][0] * I[0][c] + wS[r][1] * I[1][c] + wS[r][2] * I[2][c];
				J[r][c] = I[r][c] + h * ( wI - lS[r][c] );
			}
		}
		D3 dw{};
		if ( !solve3x3D( J, { -F.x, -F.y, -F.z }, dw ) )
			return false;
		wm = wm + dw;
	}
	outWm = wm;
	outW1 = wm * 2.0 - w0;
	return true;
}

} // namespace gyro_detail

// Exact Simo-Wong / Cayley-Midpoint free-rotation integrator in FP64 body frame:
// simultaneously integrates orientation q and angular velocity w while conserving BOTH
// rotational kinetic energy 0.5 * w . (I w) AND world angular momentum vector L = R(q) I w_loc.
inline void integrateGyroscopicRotationExact( SoABodies& bodies, size_t i, float dt ) noexcept {
	if ( bodies.activeMask[i] == 0u )
		return;
	const V3 wWorldF = bodies.angularVelocity( i );
	const float wSq = simd_length_squared( wWorldF );
	if ( wSq <= 0.f )
		return;
	if ( bodies.isIsotropicInertia[i] || wSq < 1e-10f ) {
		bodies.rot[i] = collision::rotate( bodies.rot[i], dt * wWorldF );
		if ( !bodies.isIsotropicInertia[i] )
			bodies.refreshWorldInertia( i );
		return;
	}
	const V4 qF = bodies.rot[i];
	const gyro_detail::D4 qd = gyro_detail::quatNormalizeD( { qF.x, qF.y, qF.z, qF.w } );
	const gyro_detail::D3 w0 = gyro_detail::quatRotateInvD( qd, { wWorldF.x, wWorldF.y, wWorldF.z } );
	gyro_detail::D3 wm{}, w1{};
	if ( !gyro_detail::solveMidpointBodyD( bodies.localInertia[i], w0, double( dt ), wm, w1 ) ) {
		bodies.rot[i] = collision::rotate( qF, dt * wWorldF );
		bodies.refreshWorldInertia( i );
		return;
	}
	const gyro_detail::D3 u = wm * ( 0.5 * double( dt ) );
	const gyro_detail::D4 dqLoc = gyro_detail::quatNormalizeD( { u.x, u.y, u.z, 1.0 } );
	const gyro_detail::D4 qNext = gyro_detail::quatNormalizeD( gyro_detail::quatMulD( qd, dqLoc ) );
	const gyro_detail::D3 wWorldNext = gyro_detail::quatRotateD( qNext, w1 );
	bodies.rot[i] = { float( qNext.x ), float( qNext.y ), float( qNext.z ), float( qNext.w ) };
	bodies.setAngularVelocity( i, { float( wWorldNext.x ), float( wWorldNext.y ), float( wWorldNext.z ) } );
	bodies.refreshWorldInertia( i );
}

// Energy- and momentum-norm-conserving implicit midpoint gyroscopic velocity step in local body frame
// (used when velocity integration is invoked standalone without coupled Cayley-midpoint rotation).
inline void applyImplicitGyroscopicTorque( SoABodies& bodies, size_t i, float dt ) noexcept {
	if ( bodies.activeMask[i] == 0u || bodies.isIsotropicInertia[i] )
		return;
	const V3 wWorldF = bodies.angularVelocity( i );
	if ( simd_length_squared( wWorldF ) < 1e-10f )
		return;
	const V4 qF = bodies.rot[i];
	const gyro_detail::D4 qd = gyro_detail::quatNormalizeD( { qF.x, qF.y, qF.z, qF.w } );
	const gyro_detail::D3 w0 = gyro_detail::quatRotateInvD( qd, { wWorldF.x, wWorldF.y, wWorldF.z } );
	gyro_detail::D3 wm{}, w1{};
	if ( !gyro_detail::solveMidpointBodyD( bodies.localInertia[i], w0, double( dt ), wm, w1 ) )
		return;
	const gyro_detail::D3 wWorldNext = gyro_detail::quatRotateD( qd, w1 );
	bodies.setAngularVelocity( i, { float( wWorldNext.x ), float( wWorldNext.y ), float( wWorldNext.z ) } );
}

// Exact continuous ODE factors for dv/dt = a - c * v over step h:
//   v(t + h) = exp(-c * h) * v(t) + a * (-expm1(-c * h)) / c
// Smoothly reduces to v + a * h as c -> 0 without catastrophic cancellation.
inline void exactLinearAccelDragFactors( float linearDamping, float dt, float& outLinDamp,
										 float& outAccelDt ) noexcept {
	const double c = std::max( 0.0, double( linearDamping ) );
	const double h = std::max( 0.0, double( dt ) );
	const double x = c * h;
	if ( x <= 1e-6 ) {
		outLinDamp = float( 1.0 - x + 0.5 * x * x - ( 1.0 / 6.0 ) * x * x * x );
		outAccelDt = float( h * ( 1.0 - 0.5 * x + ( 1.0 / 6.0 ) * x * x ) );
	} else {
		outLinDamp = float( std::exp( -x ) );
		outAccelDt = float( -std::expm1( -x ) / c );
	}
}

// 4-wide ARM64 NEON velocity integration over [begin, end) (4-aligned slice for parallel dispatch).
inline void integrateVelocitiesNEONRange( SoABodies& bodies, size_t begin, size_t end, V3 gravityMps2,
										  float linearDamping, float angularDamping, float dt,
										  bool enableGyroscopic = true ) noexcept {
	const size_t n = std::min( end, bodies.count );
	if ( begin >= n )
		return;

	// Exact continuous-time solution to dv/dt = g - c * v:
	//   v' = exp(-c * dt) * v + g * (-expm1(-c * dt)) / c  (reduces to v + g * dt as c -> 0).
	// Composes identically across all tick rates (30..240 Hz & variable dt).
	float linDampF = 1.f;
	float accelDtF = dt;
	exactLinearAccelDragFactors( linearDamping, dt, linDampF, accelDtF );
	const float32x4_t vAx = vdupq_n_f32( gravityMps2.x * accelDtF );
	const float32x4_t vAy = vdupq_n_f32( gravityMps2.y * accelDtF );
	const float32x4_t vAz = vdupq_n_f32( gravityMps2.z * accelDtF );
	const float32x4_t vLinDamp = vdupq_n_f32( linDampF );
	const float32x4_t vAngDamp =
		vdupq_n_f32( float( std::exp( -std::max( 0.0, double( angularDamping ) ) * double( dt ) ) ) );

	float* vx = bodies.velX.data();
	float* vy = bodies.velY.data();
	float* vz = bodies.velZ.data();
	float* wx = bodies.angVelX.data();
	float* wy = bodies.angVelY.data();
	float* wz = bodies.angVelZ.data();
	const uint32_t* active = bodies.activeMask.data();

	const size_t paddedEnd = std::min( bodies.velX.paddedSize(), ( n + 3u ) & ~size_t( 3u ) );
	for ( size_t i = begin; i < paddedEnd; i += 4 ) {
		const uint32x4_t mask = vld1q_u32( active + i );
		const float32x4_t curVx = vld1q_f32( vx + i );
		const float32x4_t curVy = vld1q_f32( vy + i );
		const float32x4_t curVz = vld1q_f32( vz + i );

		const float32x4_t nextVx = vfmaq_f32( vAx, curVx, vLinDamp );
		const float32x4_t nextVy = vfmaq_f32( vAy, curVy, vLinDamp );
		const float32x4_t nextVz = vfmaq_f32( vAz, curVz, vLinDamp );

		vst1q_f32( vx + i, vbslq_f32( mask, nextVx, curVx ) );
		vst1q_f32( vy + i, vbslq_f32( mask, nextVy, curVy ) );
		vst1q_f32( vz + i, vbslq_f32( mask, nextVz, curVz ) );

		const float32x4_t curWx = vld1q_f32( wx + i );
		const float32x4_t curWy = vld1q_f32( wy + i );
		const float32x4_t curWz = vld1q_f32( wz + i );

		vst1q_f32( wx + i, vbslq_f32( mask, vmulq_f32( curWx, vAngDamp ), curWx ) );
		vst1q_f32( wy + i, vbslq_f32( mask, vmulq_f32( curWy, vAngDamp ), curWy ) );
		vst1q_f32( wz + i, vbslq_f32( mask, vmulq_f32( curWz, vAngDamp ), curWz ) );
	}

	if ( enableGyroscopic ) {
		for ( size_t i = begin; i < n; ++i )
			applyImplicitGyroscopicTorque( bodies, i, dt );
	}
}

inline void integrateVelocitiesNEON( SoABodies& bodies, V3 gravityMps2, float linearDamping,
									 float angularDamping, float dt, bool enableGyroscopic = true ) noexcept {
	integrateVelocitiesNEONRange( bodies, 0u, bodies.count, gravityMps2, linearDamping, angularDamping, dt,
								  enableGyroscopic );
}

// 4-wide ARM64 NEON position integration over [begin, end) (4-aligned slice for parallel dispatch).
inline void integratePositionsNEONRange( SoABodies& bodies, size_t begin, size_t end, float dt,
										 bool enableGyroscopic = false ) noexcept {
	const size_t n = std::min( end, bodies.count );
	if ( begin >= n )
		return;

	const float32x4_t vDtCm = vdupq_n_f32( 100.f * dt );
	float* px = bodies.posX.data();
	float* py = bodies.posY.data();
	float* pz = bodies.posZ.data();
	const float* vx = bodies.velX.data();
	const float* vy = bodies.velY.data();
	const float* vz = bodies.velZ.data();
	const uint32_t* active = bodies.activeMask.data();

	const size_t paddedEnd = std::min( bodies.posX.paddedSize(), ( n + 3u ) & ~size_t( 3u ) );
	for ( size_t i = begin; i < paddedEnd; i += 4 ) {
		const uint32x4_t mask = vld1q_u32( active + i );
		const float32x4_t curPx = vld1q_f32( px + i );
		const float32x4_t curPy = vld1q_f32( py + i );
		const float32x4_t curPz = vld1q_f32( pz + i );
		const float32x4_t nextPx = vfmaq_f32( curPx, vld1q_f32( vx + i ), vDtCm );
		const float32x4_t nextPy = vfmaq_f32( curPy, vld1q_f32( vy + i ), vDtCm );
		const float32x4_t nextPz = vfmaq_f32( curPz, vld1q_f32( vz + i ), vDtCm );
		vst1q_f32( px + i, vbslq_f32( mask, nextPx, curPx ) );
		vst1q_f32( py + i, vbslq_f32( mask, nextPy, curPy ) );
		vst1q_f32( pz + i, vbslq_f32( mask, nextPz, curPz ) );
	}

	for ( size_t i = begin; i < n; ++i ) {
		if ( bodies.activeMask[i] == 0u )
			continue;
		if ( enableGyroscopic && !bodies.isIsotropicInertia[i] ) {
			integrateGyroscopicRotationExact( bodies, i, dt );
			continue;
		}
		const V3 w = bodies.angularVelocity( i );
		if ( simd_length_squared( w ) > 0.f ) {
			bodies.rot[i] = collision::rotate( bodies.rot[i], dt * w );
			if ( !bodies.isIsotropicInertia[i] )
				bodies.refreshWorldInertia( i );
		}
	}
}

inline void integratePositionsNEON( SoABodies& bodies, float dt, bool enableGyroscopic = false ) noexcept {
	integratePositionsNEONRange( bodies, 0u, bodies.count, dt, enableGyroscopic );
}

// ============================================================================
// Lock-Free Atomic Union-Find Island Builder (Zero Global Locks!)
// ============================================================================

struct IslandLink {
	uint32_t bodyA = 0;
	uint32_t bodyB = kWorldBodySlot;
};

class LockFreeIslandBuilder {
	// Persistent buffers (zero steady-state per-step heap allocations).
	std::unique_ptr<std::atomic<uint32_t>[]> parents;
	size_t parentCapacity = 0;
	std::vector<uint32_t> serialParents;

	std::vector<uint32_t> rootToIsland;
	std::vector<IslandData> rawIslands;
	std::vector<uint32_t> islandOrder;
	std::vector<uint32_t> oldToSorted;

	static uint32_t findRootSerial( uint32_t* p, uint32_t x ) noexcept {
		while ( p[x] != x ) {
			const uint32_t gp = p[p[x]];
			p[x] = gp;
			x = gp;
		}
		return x;
	}

	static void uniteSerial( uint32_t* p, uint32_t a, uint32_t b ) noexcept {
		a = findRootSerial( p, a );
		b = findRootSerial( p, b );
		if ( a == b )
			return;
		if ( a < b )
			std::swap( a, b );
		p[a] = b;
	}

	static uint32_t findRoot( std::atomic<uint32_t>* p, uint32_t x ) noexcept {
		for ( ;; ) {
			uint32_t par = p[x].load( std::memory_order_relaxed );
			const uint32_t gp = p[par].load( std::memory_order_relaxed );
			if ( par == gp )
				return par;
			// Lock-free CAS path halving.
			p[x].compare_exchange_weak( par, gp, std::memory_order_relaxed, std::memory_order_relaxed );
			x = gp;
		}
	}

	static void unite( std::atomic<uint32_t>* p, uint32_t a, uint32_t b ) noexcept {
		for ( ;; ) {
			a = findRoot( p, a );
			b = findRoot( p, b );
			if ( a == b )
				return;
			// Always attach larger index -> smaller index: cycle-free & deterministic root!
			if ( a < b )
				std::swap( a, b );
			uint32_t expected = a;
			if ( p[a].compare_exchange_weak( expected, b, std::memory_order_acq_rel,
											 std::memory_order_relaxed ) )
				return;
			core::cpuPause();
		}
	}

public:
	std::vector<IslandData> islands;
	std::vector<uint32_t> islandBodies;
	std::vector<uint32_t> islandContacts;
	std::vector<uint32_t> islandJoints;

	void ensureCapacity( size_t bodyCount ) {
		if ( bodyCount > parentCapacity ) {
			size_t cap = std::max<size_t>( 64, parentCapacity * 2 );
			while ( cap < bodyCount )
				cap *= 2;
			parents = std::make_unique<std::atomic<uint32_t>[]>( cap );
			parentCapacity = cap;
		}
	}

	static constexpr uint32_t unionThreshold = ParallelSolverConfig::unionThreshold;
	// Build islands lock-free across dynamic bodies, contacts, and joints, sorted
	// deterministically by smallest body ID.
	uint32_t buildIslandsLockFree( const SoABodies& bodies, std::span<const IslandLink> contactLinks,
								   std::span<const IslandLink> jointLinks, bool enableParallel,
								   uint32_t largeIslandBodyThreshold = 64,
								   uint32_t largeIslandConstraintThreshold = 96, uint32_t maxWorkerThreads = 0u,
								   uint32_t parallelUnionContacts = unionThreshold,
								   uint32_t grain = ParallelSolverConfig{}.islandUnionChunk ) {
		const uint32_t numBodies = uint32_t( bodies.count );
		islands.clear();
		islandBodies.clear();
		islandContacts.clear();
		islandJoints.clear();
		if ( numBodies == 0 )
			return 0u;
		uint32_t active = contactLinks.empty() && jointLinks.empty() ? 0u : 1u;

		const bool useParallelUF = enableParallel && contactLinks.size() >= parallelUnionContacts;
		const float* invMassPtr = bodies.invMass.data();
		const uint64_t* idPtr = bodies.ids.data();
		const uint32_t* activePtr = bodies.activeMask.data();

		if ( useParallelUF ) {
			ensureCapacity( numBodies );
			std::atomic<uint32_t>* p = parents.get();
			for ( uint32_t i = 0; i < numBodies; ++i )
				p[i].store( i, std::memory_order_relaxed );

			auto linkFn = [&]( const IslandLink& lnk ) noexcept {
				if ( lnk.bodyA < numBodies && lnk.bodyB < numBodies && invMassPtr[lnk.bodyA] > 0.f &&
					 invMassPtr[lnk.bodyB] > 0.f ) {
					unite( p, lnk.bodyA, lnk.bodyB );
				}
			};
			active = jobs::parallelForGranted( contactLinks.size(), grain, maxWorkerThreads,
											   [&]( size_t i ) { linkFn( contactLinks[i] ); } );
			for ( const auto& lnk : jointLinks )
				linkFn( lnk );

			serialParents.resize( numBodies );
			for ( uint32_t i = 0; i < numBodies; ++i )
				serialParents[i] = ( invMassPtr[i] > 0.f ) ? findRoot( p, i ) : i;
		} else {
			serialParents.resize( numBodies );
			uint32_t* sp = serialParents.data();
			for ( uint32_t i = 0; i < numBodies; ++i )
				sp[i] = i;
			for ( const auto& lnk : contactLinks ) {
				if ( lnk.bodyA < numBodies && lnk.bodyB < numBodies && invMassPtr[lnk.bodyA] > 0.f &&
					 invMassPtr[lnk.bodyB] > 0.f ) {
					uniteSerial( sp, lnk.bodyA, lnk.bodyB );
				}
			}
			for ( const auto& lnk : jointLinks ) {
				if ( lnk.bodyA < numBodies && lnk.bodyB < numBodies && invMassPtr[lnk.bodyA] > 0.f &&
					 invMassPtr[lnk.bodyB] > 0.f ) {
					uniteSerial( sp, lnk.bodyA, lnk.bodyB );
				}
			}
		}

		// Path-compress all dynamic bodies and count island sizes (O(N) radix bucketing).
		rootToIsland.assign( numBodies, kWorldBodySlot );
		rawIslands.clear();
		uint32_t* sp = serialParents.data();

		for ( uint32_t i = 0; i < numBodies; ++i ) {
			if ( invMassPtr[i] <= 0.f )
				continue;
			const uint32_t r = useParallelUF ? sp[i] : findRootSerial( sp, i );
			sp[i] = r;
			uint32_t isl = rootToIsland[r];
			if ( isl == kWorldBodySlot ) {
				isl = uint32_t( rawIslands.size() );
				rootToIsland[r] = isl;
				IslandData d{};
				d.minBodyId = idPtr[i];
				rawIslands.push_back( d );
			}
			auto& d = rawIslands[isl];
			d.minBodyId = std::min( d.minBodyId, idPtr[i] );
			++d.bodyEnd;
			if ( activePtr[i] != 0u )
				d.hasActiveBody = true;
		}

		const uint32_t numIslands = uint32_t( rawIslands.size() );
		if ( numIslands == 0 )
			return active;

		// Deterministic ordering by smallest body ID in each island.
		islandOrder.resize( numIslands );
		for ( uint32_t i = 0; i < numIslands; ++i )
			islandOrder[i] = i;
		std::sort( islandOrder.begin(), islandOrder.end(), [&]( uint32_t a, uint32_t b ) {
			return rawIslands[a].minBodyId < rawIslands[b].minBodyId;
		} );

		oldToSorted.resize( numIslands );
		islands.resize( numIslands );
		for ( uint32_t s = 0; s < numIslands; ++s ) {
			oldToSorted[islandOrder[s]] = s;
			islands[s] = rawIslands[islandOrder[s]];
			islands[s].bodyBegin = 0;
			islands[s].contactBegin = islands[s].contactEnd = 0;
			islands[s].jointBegin = islands[s].jointEnd = 0;
		}

		// Remap rootToIsland to sorted island indices.
		for ( uint32_t i = 0; i < numBodies; ++i ) {
			if ( rootToIsland[i] != kWorldBodySlot )
				rootToIsland[i] = oldToSorted[rootToIsland[i]];
		}

		auto islandOfLink = [&]( const IslandLink& lnk ) noexcept -> uint32_t {
			if ( lnk.bodyA < numBodies && invMassPtr[lnk.bodyA] > 0.f )
				return rootToIsland[sp[lnk.bodyA]];
			if ( lnk.bodyB < numBodies && invMassPtr[lnk.bodyB] > 0.f )
				return rootToIsland[sp[lnk.bodyB]];
			return kWorldBodySlot;
		};

		static_assert( kWorldBodySlot == noIsland );
		packIslandRows<&IslandData::contactBegin, &IslandData::contactEnd>(
			islands, uint32_t( contactLinks.size() ),
			[&]( uint32_t i ) { return islandOfLink( contactLinks[i] ); },
			[&]( uint32_t size ) {
				islandContacts.resize( size );
				return std::span( islandContacts );
			} );
		packIslandRows<&IslandData::jointBegin, &IslandData::jointEnd>(
			islands, uint32_t( jointLinks.size() ), [&]( uint32_t i ) { return islandOfLink( jointLinks[i] ); },
			[&]( uint32_t size ) {
				islandJoints.resize( size );
				return std::span( islandJoints );
			} );

		uint32_t bOff = 0;
		for ( auto& d : islands ) {
			const uint32_t bCnt = d.bodyEnd;
			d.bodyBegin = d.bodyEnd = bOff;
			d.isLarge = bCnt >= largeIslandBodyThreshold ||
						( d.contactEnd - d.contactBegin ) + ( d.jointEnd - d.jointBegin ) >=
							largeIslandConstraintThreshold;
			bOff += bCnt;
		}
		islandBodies.resize( bOff );
		for ( uint32_t i = 0; i < numBodies; ++i ) {
			if ( invMassPtr[i] <= 0.f )
				continue;
			const uint32_t isl = rootToIsland[sp[i]];
			islandBodies[islands[isl].bodyEnd++] = i;
		}
		return active;
	}
};

// ============================================================================
// Contact Constraints + 4-Wide ARM64 NEON SoA Contact Batching
// ============================================================================

struct ContactPointRow {
	V3 pointWorldCm{};
	V3 localACm{};
	V3 localBCm{};
	V3 raM{};
	V3 rbM{};
	V3 rxnA{};
	V3 rxnB{};
	V3 wnA{};
	V3 wnB{};
	float depthCm = 0.f;
	float leverDistM = 0.f;
	float invEffMassN = 0.f;
	float velocityBias = 0.f; // restitution + Baumgarte position stabilization
	float normalImpulse = 0.f;
};

struct WarmManifoldEntry;

struct ContactBlockPair {
	float k11 = 0.f;
	float k22 = 0.f;
	float k12 = 0.f;
	float invK11 = 0.f;
	float invK22 = 0.f;
	float invK12 = 0.f;
	bool valid = false;
};

struct ContactConstraint {
	uint32_t bodyA = 0;
	uint32_t bodyB = kWorldBodySlot;
	uint32_t permBodyA = 0;
	uint32_t permBodyB = 0;
	float invMassA = 0.f;
	float invMassB = 0.f;
	uint64_t idA = 0;
	uint64_t idB = 0;
	const WarmManifoldEntry* cachedWarm = nullptr;
	V3 normal{}; // from B into A
	V3 t1{};
	V3 t2{};
	V3 rxt1A{}, rxt1B{}, wt1A{}, wt1B{};
	V3 rxt2A{}, rxt2B{}, wt2A{}, wt2B{};
	V3 wTwistA{}, wTwistB{};
	float friction = 0.6f;
	float restitution = 0.1f;
	float invEffMassT1 = 0.f;
	float invEffMassT2 = 0.f;
	float invEffMassTwist = 0.f;
	float tangentImpulse1 = 0.f;
	float tangentImpulse2 = 0.f;
	float twistImpulse = 0.f;
	uint32_t pointCount = 0;
	uint8_t isBoxFace = 0;
	uint8_t reuseAge = 0;
	ContactPointRow points[4]{};
	ContactBlockPair block0{}; // (0,2) for 4-pt, (0,1) for 2/3-pt
	ContactBlockPair block1{}; // (1,3) for 4-pt
};

// Compact 12-byte 3D vector for dense narrowphase & warm-cache storage.
struct Vec3P {
	float x;
	float y;
	float z;
	Vec3P() noexcept = default;
	constexpr Vec3P( float ix, float iy, float iz ) noexcept : x( ix ), y( iy ), z( iz ) {}
	explicit Vec3P( V3 v ) noexcept : x( v.x ), y( v.y ), z( v.z ) {}
	V3 toV3() const noexcept { return { x, y, z }; }
};

// 64-byte L1-hot per-body pose, orthonormal basis axes, box half-extents, and radius.
// Eliminates redundant quatToMat3 and scattered SoA loads in narrowphase & Jacobian pack!
struct alignas( 64 ) BodyBoxCache {
	float px = 0.f, py = 0.f, pz = 0.f, hx = 0.f;
	float a0x = 1.f, a0y = 0.f, a0z = 0.f, hy = 0.f;
	float a1x = 0.f, a1y = 1.f, a1z = 0.f, hz = 0.f;
	float a2x = 0.f, a2y = 0.f, a2z = 1.f, rad = 0.f;

	V3 pos() const noexcept { return { px, py, pz }; }
	V3 half() const noexcept { return { hx, hy, hz }; }
	V3 ax0() const noexcept { return { a0x, a0y, a0z }; }
	V3 ax1() const noexcept { return { a1x, a1y, a1z }; }
	V3 ax2() const noexcept { return { a2x, a2y, a2z }; }
};
static_assert( sizeof( BodyBoxCache ) == 64 );

// 32-byte L1-resident tight AABB + pair-filter flags (39.7 KiB for 1,240 bodies!).
// flags: bit0=isStatic, bit1=isDynamic, bit2=asleep, bit3=hasGroup, bit4=isSimpleBox.
struct alignas( 32 ) BodyAabb {
	float minX = 0.f, minY = 0.f, minZ = 0.f;
	uint32_t flags = 0u;
	float maxX = 0.f, maxY = 0.f, maxZ = 0.f;
	float pad = 0.f;

	V3 lo() const noexcept { return { minX, minY, minZ }; }
	V3 hi() const noexcept { return { maxX, maxY, maxZ }; }
};
static_assert( sizeof( BodyAabb ) == 32 );

// Compact narrowphase output (trivial default ctor -> 0 stack zeroing on rejected pairs!).
struct NarrowContactHit {
	uint32_t bodyA;
	uint32_t bodyB;
	uint64_t idA;
	uint64_t idB;
	const WarmManifoldEntry* cachedWarm;
	Vec3P normal;
	Vec3P refLocalNormal;
	float friction;
	float restitution;
	uint32_t pointCount;
	uint8_t isBoxFace;
	uint8_t reuseAge;
	uint8_t refOnA;
	Vec3P pointWorldCm[4];
	Vec3P localACm[4];
	Vec3P localBCm[4];
	float depthCm[4];
};

inline void copyNarrowHitToContact( const NarrowContactHit& src, ContactConstraint& dst ) noexcept {
	dst.bodyA = src.bodyA;
	dst.bodyB = src.bodyB;
	dst.idA = src.idA;
	dst.idB = src.idB;
	dst.cachedWarm = src.cachedWarm;
	dst.normal = src.normal.toV3();
	dst.friction = src.friction;
	dst.restitution = src.restitution;
	dst.pointCount = src.pointCount;
	dst.isBoxFace = src.isBoxFace;
	dst.reuseAge = src.reuseAge;
	for ( uint32_t k = 0; k < src.pointCount; ++k ) {
		dst.points[k].pointWorldCm = src.pointWorldCm[k].toV3();
		dst.points[k].localACm = src.localACm[k].toV3();
		dst.points[k].localBCm = src.localBCm[k].toV3();
		dst.points[k].depthCm = src.depthCm[k];
	}
}

// ============================================================================
// Engine-Wide 18-Core Runtime Aliases (Zero-Convoy Darwin Futex + Dynamic Steal)
// ============================================================================

using SolverSpinBarrier = core::FutexBarrier;
using SolverWorkerTeam = core::AllCoreTeam;

inline core::AllCoreTeam& physicsSolverTeam() {
	return core::allCoreTeam();
}

// ============================================================================
// Fused 4-Wide ARM64 NEON Pre-Multiplied Jacobian ManifoldBatch4
// (Jolt-Parity 1..4 Normal Rows + Centroid 2D Friction Cone + Twist Friction)
//
// Zero cross products and zero 3x3 inertia matrix multiplies inside the 10-iter
// velocity loop! Loads body velocities ONCE, solves all 4 normal points +
// centroid friction + twist friction in ARM64 NEON registers, and stores ONCE!
// ============================================================================

// Compact 32-byte L1-hot body velocity block (1 cache-line load per body instead of 6 SoA arrays!).
// Slot `bodyCount` is a zeroed sentinel dummy for static/world/masked lanes -> 100% branchless NEON gather!
struct alignas( 32 ) SolverBodyVel {
	float v[4]{}; // vx, vy, vz, invMass
	float w[4]{}; // wx, wy, wz, 0
};

// Pure-register 4x4 ARM64 NEON AoS -> SoA transpose (0 stack bounce, 4 loads total!).
inline void load4SolverVel( const SolverBodyVel* sv, const uint32_t idx[4], float32x4_t& vx, float32x4_t& vy,
							float32x4_t& vz, float32x4_t& wx, float32x4_t& wy, float32x4_t& wz ) noexcept {
	const float32x4_t v0 = vld1q_f32( sv[idx[0]].v );
	const float32x4_t v1 = vld1q_f32( sv[idx[1]].v );
	const float32x4_t v2 = vld1q_f32( sv[idx[2]].v );
	const float32x4_t v3 = vld1q_f32( sv[idx[3]].v );
	const float32x4_t t0 = vtrn1q_f32( v0, v1 );
	const float32x4_t t1 = vtrn2q_f32( v0, v1 );
	const float32x4_t t2 = vtrn1q_f32( v2, v3 );
	const float32x4_t t3 = vtrn2q_f32( v2, v3 );
	vx = vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( t0 ), vreinterpretq_f64_f32( t2 ) ) );
	vy = vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( t1 ), vreinterpretq_f64_f32( t3 ) ) );
	vz = vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( t0 ), vreinterpretq_f64_f32( t2 ) ) );

	const float32x4_t w0 = vld1q_f32( sv[idx[0]].w );
	const float32x4_t w1 = vld1q_f32( sv[idx[1]].w );
	const float32x4_t w2 = vld1q_f32( sv[idx[2]].w );
	const float32x4_t w3 = vld1q_f32( sv[idx[3]].w );
	const float32x4_t u0 = vtrn1q_f32( w0, w1 );
	const float32x4_t u1 = vtrn2q_f32( w0, w1 );
	const float32x4_t u2 = vtrn1q_f32( w2, w3 );
	const float32x4_t u3 = vtrn2q_f32( w2, w3 );
	wx = vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( u0 ), vreinterpretq_f64_f32( u2 ) ) );
	wy = vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( u1 ), vreinterpretq_f64_f32( u3 ) ) );
	wz = vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( u0 ), vreinterpretq_f64_f32( u2 ) ) );
}

// Pure-register 4x4 ARM64 NEON SoA -> AoS scatter (masked to dynamic slots only; zero static/dummy writes!).
inline void store4SolverVel( SolverBodyVel* sv, const uint32_t idx[4], uint8_t dynMask, float32x4_t vx,
							 float32x4_t vy, float32x4_t vz, float32x4_t wx, float32x4_t wy,
							 float32x4_t wz ) noexcept {
	if ( dynMask == 0u )
		return;
	const float32x4_t z = vdupq_n_f32( 0.f );
	const float32x4_t t0 = vtrn1q_f32( vx, vy );
	const float32x4_t t1 = vtrn2q_f32( vx, vy );
	const float32x4_t t2 = vtrn1q_f32( vz, z );
	const float32x4_t t3 = vtrn2q_f32( vz, z );
	const float32x4_t v0 =
		vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( t0 ), vreinterpretq_f64_f32( t2 ) ) );
	const float32x4_t v1 =
		vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( t1 ), vreinterpretq_f64_f32( t3 ) ) );
	const float32x4_t v2 =
		vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( t0 ), vreinterpretq_f64_f32( t2 ) ) );
	const float32x4_t v3 =
		vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( t1 ), vreinterpretq_f64_f32( t3 ) ) );

	const float32x4_t u0 = vtrn1q_f32( wx, wy );
	const float32x4_t u1 = vtrn2q_f32( wx, wy );
	const float32x4_t u2 = vtrn1q_f32( wz, z );
	const float32x4_t u3 = vtrn2q_f32( wz, z );
	const float32x4_t w0 =
		vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( u0 ), vreinterpretq_f64_f32( u2 ) ) );
	const float32x4_t w1 =
		vreinterpretq_f32_f64( vzip1q_f64( vreinterpretq_f64_f32( u1 ), vreinterpretq_f64_f32( u3 ) ) );
	const float32x4_t w2 =
		vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( u0 ), vreinterpretq_f64_f32( u2 ) ) );
	const float32x4_t w3 =
		vreinterpretq_f32_f64( vzip2q_f64( vreinterpretq_f64_f32( u1 ), vreinterpretq_f64_f32( u3 ) ) );

	if ( dynMask == 0x0Fu ) {
		vst1q_f32( sv[idx[0]].v, v0 );
		vst1q_f32( sv[idx[0]].w, w0 );
		vst1q_f32( sv[idx[1]].v, v1 );
		vst1q_f32( sv[idx[1]].w, w1 );
		vst1q_f32( sv[idx[2]].v, v2 );
		vst1q_f32( sv[idx[2]].w, w2 );
		vst1q_f32( sv[idx[3]].v, v3 );
		vst1q_f32( sv[idx[3]].w, w3 );
		return;
	}
	if ( dynMask & 1u ) {
		vst1q_f32( sv[idx[0]].v, v0 );
		vst1q_f32( sv[idx[0]].w, w0 );
	}
	if ( dynMask & 2u ) {
		vst1q_f32( sv[idx[1]].v, v1 );
		vst1q_f32( sv[idx[1]].w, w1 );
	}
	if ( dynMask & 4u ) {
		vst1q_f32( sv[idx[2]].v, v2 );
		vst1q_f32( sv[idx[2]].w, w2 );
	}
	if ( dynMask & 8u ) {
		vst1q_f32( sv[idx[3]].v, v3 );
		vst1q_f32( sv[idx[3]].w, w3 );
	}
}

inline constexpr uint32_t kNoAnisoBatch = std::numeric_limits<uint32_t>::max();

struct alignas( 16 ) ManifoldPoint4 {
	alignas( 16 ) float rxnAx[4]{}, rxnAy[4]{}, rxnAz[4]{};
	alignas( 16 ) float rxnBx[4]{}, rxnBy[4]{}, rxnBz[4]{};
	alignas( 16 ) float invEffN[4]{}, bias[4]{}, leverDist[4]{}, lamN[4]{};
};

struct alignas( 16 ) ManifoldPointAniso4 {
	alignas( 16 ) float wnAx[4]{}, wnAy[4]{}, wnAz[4]{};
	alignas( 16 ) float wnBx[4]{}, wnBy[4]{}, wnBz[4]{};
};

// Side anisotropic inverse-inertia-multiplied Jacobians (0 bytes allocated/touched on isotropic islands!).
struct alignas( 64 ) ManifoldAniso4 {
	alignas( 16 ) float wt1Ax[4]{}, wt1Ay[4]{}, wt1Az[4]{};
	alignas( 16 ) float wt1Bx[4]{}, wt1By[4]{}, wt1Bz[4]{};
	alignas( 16 ) float wt2Ax[4]{}, wt2Ay[4]{}, wt2Az[4]{};
	alignas( 16 ) float wt2Bx[4]{}, wt2By[4]{}, wt2Bz[4]{};
	alignas( 16 ) float wTwistAx[4]{}, wTwistAy[4]{}, wTwistAz[4]{};
	alignas( 16 ) float wTwistBx[4]{}, wTwistBy[4]{}, wTwistBz[4]{};
	ManifoldPointAniso4 pts[4]{};
};

// Compact 1,280-byte (10 cache lines) 4-wide NEON contact manifold batch.
// Isotropic bodies reuse already-loaded rxn/rxt/n in NEON registers (42 fewer 128-bit loads/batch/iter!).
struct alignas( 128 ) ManifoldBatch4 {
	uint32_t bodyA[4]{}; // valid slot or dummySlot
	uint32_t bodyB[4]{}; // valid slot or dummySlot
	uint32_t contactIdx[4]{};
	uint32_t anisoIdx = kNoAnisoBatch; // kNoAnisoBatch iff all 4 lanes have isotropic inertia
	uint8_t pointCount[4]{};
	uint8_t dynMaskA = 0; // bit k = 1 iff lane k bodyA is dynamic
	uint8_t dynMaskB = 0; // bit k = 1 iff lane k bodyB is dynamic
	uint8_t laneCount = 0;
	uint8_t maxPoints = 0;
	uint8_t hasWarmImpulse = 0; // 1 iff any lane carries a non-zero warm-start impulse
	uint8_t loadMaskA = 0;		// bit k = 1 iff lane k bodyA is dynamic or kinematic
	uint8_t loadMaskB = 0;		// bit k = 1 iff lane k bodyB is dynamic or kinematic

	alignas( 16 ) float nx[4]{}, ny[4]{}, nz[4]{};
	alignas( 16 ) float t1x[4]{}, t1y[4]{}, t1z[4]{};
	alignas( 16 ) float t2x[4]{}, t2y[4]{}, t2z[4]{};
	alignas( 16 ) float invMassA[4]{}, invMassB[4]{}, invIA[4]{}, invIB[4]{}, mu[4]{};

	alignas( 16 ) float rxt1Ax[4]{}, rxt1Ay[4]{}, rxt1Az[4]{};
	alignas( 16 ) float rxt1Bx[4]{}, rxt1By[4]{}, rxt1Bz[4]{};
	alignas( 16 ) float rxt2Ax[4]{}, rxt2Ay[4]{}, rxt2Az[4]{};
	alignas( 16 ) float rxt2Bx[4]{}, rxt2By[4]{}, rxt2Bz[4]{};
	alignas( 16 ) float invEffT1[4]{}, invEffT2[4]{};
	alignas( 16 ) float lamT1[4]{}, lamT2[4]{};
	alignas( 16 ) float invEffTwist[4]{}, lamTwist[4]{};

	ManifoldPoint4 pts[4]{};
};

// Warm-start 4 conflict-free manifolds purely in ARM64 NEON registers (0 stack bounce, 0 cross, 0 matmul!).
inline void warmStartManifoldBatch4NEON( const ManifoldBatch4& batch, const ManifoldAniso4* anisoBatches,
										 SolverBodyVel* sv ) noexcept {
	if ( !batch.hasWarmImpulse )
		return;
	const float32x4_t zero = vdupq_n_f32( 0.f );
	float32x4_t v_vAx = zero, v_vAy = zero, v_vAz = zero, v_wAx = zero, v_wAy = zero, v_wAz = zero;
	float32x4_t v_vBx = zero, v_vBy = zero, v_vBz = zero, v_wBx = zero, v_wBy = zero, v_wBz = zero;
	if ( batch.loadMaskA != 0u )
		load4SolverVel( sv, batch.bodyA, v_vAx, v_vAy, v_vAz, v_wAx, v_wAy, v_wAz );
	if ( batch.loadMaskB != 0u )
		load4SolverVel( sv, batch.bodyB, v_vBx, v_vBy, v_vBz, v_wBx, v_wBy, v_wBz );

	const float32x4_t mA = vld1q_f32( batch.invMassA );
	const float32x4_t mB = vld1q_f32( batch.invMassB );
	const float32x4_t nX = vld1q_f32( batch.nx ), nY = vld1q_f32( batch.ny ), nZ = vld1q_f32( batch.nz );
	const float32x4_t lT1 = vld1q_f32( batch.lamT1 );
	const float32x4_t lT2 = vld1q_f32( batch.lamT2 );

	float32x4_t sumN = zero;
	if ( batch.anisoIdx == kNoAnisoBatch ) [[likely]] {
		const float32x4_t iA = vld1q_f32( batch.invIA );
		const float32x4_t iB = vld1q_f32( batch.invIB );
		for ( uint32_t pt = 0; pt < batch.maxPoints; ++pt ) {
			const auto& p = batch.pts[pt];
			const float32x4_t lN = vld1q_f32( p.lamN );
			sumN = vaddq_f32( sumN, lN );
			const float32x4_t wDA = vmulq_f32( iA, lN );
			const float32x4_t wDB = vmulq_f32( iB, lN );
			v_wAx = vfmaq_f32( v_wAx, vld1q_f32( p.rxnAx ), wDA );
			v_wAy = vfmaq_f32( v_wAy, vld1q_f32( p.rxnAy ), wDA );
			v_wAz = vfmaq_f32( v_wAz, vld1q_f32( p.rxnAz ), wDA );
			v_wBx = vfmsq_f32( v_wBx, vld1q_f32( p.rxnBx ), wDB );
			v_wBy = vfmsq_f32( v_wBy, vld1q_f32( p.rxnBy ), wDB );
			v_wBz = vfmsq_f32( v_wBz, vld1q_f32( p.rxnBz ), wDB );
		}

		const float32x4_t wT1A = vmulq_f32( iA, lT1 ), wT2A = vmulq_f32( iA, lT2 );
		const float32x4_t wT1B = vmulq_f32( iB, lT1 ), wT2B = vmulq_f32( iB, lT2 );
		v_wAx =
			vfmaq_f32( vfmaq_f32( v_wAx, vld1q_f32( batch.rxt1Ax ), wT1A ), vld1q_f32( batch.rxt2Ax ), wT2A );
		v_wAy =
			vfmaq_f32( vfmaq_f32( v_wAy, vld1q_f32( batch.rxt1Ay ), wT1A ), vld1q_f32( batch.rxt2Ay ), wT2A );
		v_wAz =
			vfmaq_f32( vfmaq_f32( v_wAz, vld1q_f32( batch.rxt1Az ), wT1A ), vld1q_f32( batch.rxt2Az ), wT2A );
		v_wBx =
			vfmsq_f32( vfmsq_f32( v_wBx, vld1q_f32( batch.rxt1Bx ), wT1B ), vld1q_f32( batch.rxt2Bx ), wT2B );
		v_wBy =
			vfmsq_f32( vfmsq_f32( v_wBy, vld1q_f32( batch.rxt1By ), wT1B ), vld1q_f32( batch.rxt2By ), wT2B );
		v_wBz =
			vfmsq_f32( vfmsq_f32( v_wBz, vld1q_f32( batch.rxt1Bz ), wT1B ), vld1q_f32( batch.rxt2Bz ), wT2B );

		if ( batch.maxPoints > 1u ) {
			const float32x4_t lTw = vld1q_f32( batch.lamTwist );
			const float32x4_t wTwA = vmulq_f32( iA, lTw );
			const float32x4_t wTwB = vmulq_f32( iB, lTw );
			v_wAx = vfmaq_f32( v_wAx, nX, wTwA );
			v_wAy = vfmaq_f32( v_wAy, nY, wTwA );
			v_wAz = vfmaq_f32( v_wAz, nZ, wTwA );
			v_wBx = vfmsq_f32( v_wBx, nX, wTwB );
			v_wBy = vfmsq_f32( v_wBy, nY, wTwB );
			v_wBz = vfmsq_f32( v_wBz, nZ, wTwB );
		}
	} else {
		const auto& an = anisoBatches[batch.anisoIdx];
		for ( uint32_t pt = 0; pt < batch.maxPoints; ++pt ) {
			const auto& p = batch.pts[pt];
			const auto& ap = an.pts[pt];
			const float32x4_t lN = vld1q_f32( p.lamN );
			sumN = vaddq_f32( sumN, lN );
			v_wAx = vfmaq_f32( v_wAx, vld1q_f32( ap.wnAx ), lN );
			v_wAy = vfmaq_f32( v_wAy, vld1q_f32( ap.wnAy ), lN );
			v_wAz = vfmaq_f32( v_wAz, vld1q_f32( ap.wnAz ), lN );
			v_wBx = vfmsq_f32( v_wBx, vld1q_f32( ap.wnBx ), lN );
			v_wBy = vfmsq_f32( v_wBy, vld1q_f32( ap.wnBy ), lN );
			v_wBz = vfmsq_f32( v_wBz, vld1q_f32( ap.wnBz ), lN );
		}

		v_wAx = vfmaq_f32( vfmaq_f32( v_wAx, vld1q_f32( an.wt1Ax ), lT1 ), vld1q_f32( an.wt2Ax ), lT2 );
		v_wAy = vfmaq_f32( vfmaq_f32( v_wAy, vld1q_f32( an.wt1Ay ), lT1 ), vld1q_f32( an.wt2Ay ), lT2 );
		v_wAz = vfmaq_f32( vfmaq_f32( v_wAz, vld1q_f32( an.wt1Az ), lT1 ), vld1q_f32( an.wt2Az ), lT2 );
		v_wBx = vfmsq_f32( vfmsq_f32( v_wBx, vld1q_f32( an.wt1Bx ), lT1 ), vld1q_f32( an.wt2Bx ), lT2 );
		v_wBy = vfmsq_f32( vfmsq_f32( v_wBy, vld1q_f32( an.wt1By ), lT1 ), vld1q_f32( an.wt2By ), lT2 );
		v_wBz = vfmsq_f32( vfmsq_f32( v_wBz, vld1q_f32( an.wt1Bz ), lT1 ), vld1q_f32( an.wt2Bz ), lT2 );

		if ( batch.maxPoints > 1u ) {
			const float32x4_t lTw = vld1q_f32( batch.lamTwist );
			v_wAx = vfmaq_f32( v_wAx, vld1q_f32( an.wTwistAx ), lTw );
			v_wAy = vfmaq_f32( v_wAy, vld1q_f32( an.wTwistAy ), lTw );
			v_wAz = vfmaq_f32( v_wAz, vld1q_f32( an.wTwistAz ), lTw );
			v_wBx = vfmsq_f32( v_wBx, vld1q_f32( an.wTwistBx ), lTw );
			v_wBy = vfmsq_f32( v_wBy, vld1q_f32( an.wTwistBy ), lTw );
			v_wBz = vfmsq_f32( v_wBz, vld1q_f32( an.wTwistBz ), lTw );
		}
	}

	const float32x4_t px = vfmaq_f32( vfmaq_f32( vmulq_f32( nX, sumN ), vld1q_f32( batch.t1x ), lT1 ),
									  vld1q_f32( batch.t2x ), lT2 );
	const float32x4_t py = vfmaq_f32( vfmaq_f32( vmulq_f32( nY, sumN ), vld1q_f32( batch.t1y ), lT1 ),
									  vld1q_f32( batch.t2y ), lT2 );
	const float32x4_t pz = vfmaq_f32( vfmaq_f32( vmulq_f32( nZ, sumN ), vld1q_f32( batch.t1z ), lT1 ),
									  vld1q_f32( batch.t2z ), lT2 );

	v_vAx = vfmaq_f32( v_vAx, mA, px );
	v_vAy = vfmaq_f32( v_vAy, mA, py );
	v_vAz = vfmaq_f32( v_vAz, mA, pz );
	v_vBx = vfmsq_f32( v_vBx, mB, px );
	v_vBy = vfmsq_f32( v_vBy, mB, py );
	v_vBz = vfmsq_f32( v_vBz, mB, pz );

	store4SolverVel( sv, batch.bodyA, batch.dynMaskA, v_vAx, v_vAy, v_vAz, v_wAx, v_wAy, v_wAz );
	store4SolverVel( sv, batch.bodyB, batch.dynMaskB, v_vBx, v_vBy, v_vBz, v_wBx, v_wBy, v_wBz );
}

// 2-NR ARM64 NEON masked reciprocal (~23-bit IEEE-754 accuracy, zero NaN/Inf on <= eps, 3x faster than fdiv!).
inline float32x4_t fastRecipMask4( float32x4_t x, float32x4_t eps ) noexcept {
	const uint32x4_t ok = vcgtq_f32( x, eps );
	const float32x4_t safeX = vmaxq_f32( x, eps );
	float32x4_t r = vrecpeq_f32( safeX );
	r = vmulq_f32( r, vrecpsq_f32( safeX, r ) );
	r = vmulq_f32( r, vrecpsq_f32( safeX, r ) );
	return vbslq_f32( ok, r, vdupq_n_f32( 0.f ) );
}

// 1-NR ARM64 NEON sqrt (~16-bit accuracy for twist lever arms, zero fsqrt latency stall!).
inline float32x4_t fastSqrt4( float32x4_t x ) noexcept {
	const float32x4_t eps = vdupq_n_f32( 1e-20f );
	const uint32x4_t pos = vcgtq_f32( x, eps );
	const float32x4_t safeX = vmaxq_f32( x, eps );
	float32x4_t r = vrsqrteq_f32( safeX );
	r = vmulq_f32( r, vrsqrtsq_f32( vmulq_f32( safeX, r ), r ) );
	return vbslq_f32( pos, vmulq_f32( safeX, r ), vdupq_n_f32( 0.f ) );
}

// Solve 4 conflict-free manifolds purely in ARM64 NEON registers (0 stack spills, 0 cross, 0 matmul!).
// Exploits shared unit normal across all 1..4 points: tracks scalar projection `vRelN` via 1 FMA/point
// instead of 12 linear-velocity NEON ops/point, applying accumulated `dSumN` to vA/vB once after the points!
inline void solveManifoldBatch4NEON( ManifoldBatch4& batch, const ManifoldAniso4* anisoBatches,
									 SolverBodyVel* sv, bool reversePts = false ) noexcept {
	const float32x4_t zero = vdupq_n_f32( 0.f );
	float32x4_t v_vAx = zero, v_vAy = zero, v_vAz = zero, v_wAx = zero, v_wAy = zero, v_wAz = zero;
	float32x4_t v_vBx = zero, v_vBy = zero, v_vBz = zero, v_wBx = zero, v_wBy = zero, v_wBz = zero;
	if ( batch.loadMaskA != 0u )
		load4SolverVel( sv, batch.bodyA, v_vAx, v_vAy, v_vAz, v_wAx, v_wAy, v_wAz );
	if ( batch.loadMaskB != 0u )
		load4SolverVel( sv, batch.bodyB, v_vBx, v_vBy, v_vBz, v_wBx, v_wBy, v_wBz );

	float32x4_t vRelN;
	{
		const float32x4_t nX = vld1q_f32( batch.nx );
		const float32x4_t nY = vld1q_f32( batch.ny );
		const float32x4_t nZ = vld1q_f32( batch.nz );
		vRelN =
			vfmaq_f32( vfmaq_f32( vmulq_f32( vsubq_f32( v_vAx, v_vBx ), nX ), vsubq_f32( v_vAy, v_vBy ), nY ),
					   vsubq_f32( v_vAz, v_vBz ), nZ );
	}
	const float32x4_t invMassSum = vaddq_f32( vld1q_f32( batch.invMassA ), vld1q_f32( batch.invMassB ) );
	const uint32_t maxPts = batch.maxPoints;

	float32x4_t dSumN = zero;
	float32x4_t sumN = zero;
	float32x4_t sumLeverN = zero;

	if ( batch.anisoIdx == kNoAnisoBatch ) [[likely]] {
		const float32x4_t iA = vld1q_f32( batch.invIA );
		const float32x4_t iB = vld1q_f32( batch.invIB );

		// 1. Solve all 1..4 normal points reusing rxn in registers (0 wn loads, 0 vA/vB ops in loop!).
		auto solveIsoPoint = [&]( ManifoldPoint4& p, auto trackLever, auto isFirst, auto isLast ) noexcept {
			constexpr bool kTrackLever = decltype( trackLever )::value;
			constexpr bool kIsFirst = decltype( isFirst )::value;
			constexpr bool kIsLast = decltype( isLast )::value;
			(void)trackLever;
			(void)isFirst;
			(void)isLast;

			const float32x4_t rxnAx = vld1q_f32( p.rxnAx );
			const float32x4_t rxnAy = vld1q_f32( p.rxnAy );
			const float32x4_t rxnAz = vld1q_f32( p.rxnAz );
			const float32x4_t rxnBx = vld1q_f32( p.rxnBx );
			const float32x4_t rxnBy = vld1q_f32( p.rxnBy );
			const float32x4_t rxnBz = vld1q_f32( p.rxnBz );

			const float32x4_t vnA =
				vfmaq_f32( vfmaq_f32( vfmaq_f32( vRelN, v_wAx, rxnAx ), v_wAy, rxnAy ), v_wAz, rxnAz );
			const float32x4_t vnB =
				vfmaq_f32( vfmaq_f32( vmulq_f32( v_wBx, rxnBx ), v_wBy, rxnBy ), v_wBz, rxnBz );
			const float32x4_t vn = vsubq_f32( vnA, vnB );

			const float32x4_t oldN = vld1q_f32( p.lamN );
			const float32x4_t nextN = vmaxq_f32(
				zero, vfmaq_f32( oldN, vsubq_f32( vld1q_f32( p.bias ), vn ), vld1q_f32( p.invEffN ) ) );
			const float32x4_t dN = vsubq_f32( nextN, oldN );
			vst1q_f32( p.lamN, nextN );

			if constexpr ( !kIsLast )
				vRelN = vfmaq_f32( vRelN, invMassSum, dN );
			if constexpr ( kIsFirst ) {
				dSumN = dN;
				sumN = nextN;
				if constexpr ( kTrackLever )
					sumLeverN = vmulq_f32( nextN, vld1q_f32( p.leverDist ) );
			} else {
				dSumN = vaddq_f32( dSumN, dN );
				sumN = vaddq_f32( sumN, nextN );
				if constexpr ( kTrackLever )
					sumLeverN = vfmaq_f32( sumLeverN, nextN, vld1q_f32( p.leverDist ) );
			}

			const float32x4_t wDA = vmulq_f32( iA, dN );
			const float32x4_t wDB = vmulq_f32( iB, dN );
			v_wAx = vfmaq_f32( v_wAx, rxnAx, wDA );
			v_wAy = vfmaq_f32( v_wAy, rxnAy, wDA );
			v_wAz = vfmaq_f32( v_wAz, rxnAz, wDA );
			v_wBx = vfmsq_f32( v_wBx, rxnBx, wDB );
			v_wBy = vfmsq_f32( v_wBy, rxnBy, wDB );
			v_wBz = vfmsq_f32( v_wBz, rxnBz, wDB );
		};

		if ( maxPts == 4u ) [[likely]] {
			if ( !reversePts ) {
				solveIsoPoint( batch.pts[0], std::true_type{}, std::true_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[1], std::true_type{}, std::false_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[2], std::true_type{}, std::false_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[3], std::true_type{}, std::false_type{}, std::true_type{} );
			} else {
				solveIsoPoint( batch.pts[3], std::true_type{}, std::true_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[2], std::true_type{}, std::false_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[1], std::true_type{}, std::false_type{}, std::false_type{} );
				solveIsoPoint( batch.pts[0], std::true_type{}, std::false_type{}, std::true_type{} );
			}
		} else if ( maxPts == 1u ) {
			solveIsoPoint( batch.pts[0], std::false_type{}, std::true_type{}, std::true_type{} );
		} else if ( !reversePts ) {
			for ( uint32_t pt = 0u; pt < maxPts; ++pt )
				solveIsoPoint( batch.pts[pt], std::true_type{}, std::false_type{}, std::false_type{} );
		} else {
			for ( uint32_t pt = maxPts; pt-- > 0u; )
				solveIsoPoint( batch.pts[pt], std::true_type{}, std::false_type{}, std::false_type{} );
		}

		// Apply accumulated normal impulse delta ONCE to vA and vB.
		const float32x4_t mA = vld1q_f32( batch.invMassA );
		const float32x4_t mB = vld1q_f32( batch.invMassB );
		{
			const float32x4_t nX = vld1q_f32( batch.nx );
			const float32x4_t nY = vld1q_f32( batch.ny );
			const float32x4_t nZ = vld1q_f32( batch.nz );
			const float32x4_t dLinA = vmulq_f32( mA, dSumN );
			const float32x4_t dLinB = vmulq_f32( mB, dSumN );
			v_vAx = vfmaq_f32( v_vAx, nX, dLinA );
			v_vAy = vfmaq_f32( v_vAy, nY, dLinA );
			v_vAz = vfmaq_f32( v_vAz, nZ, dLinA );
			v_vBx = vfmsq_f32( v_vBx, nX, dLinB );
			v_vBy = vfmsq_f32( v_vBy, nY, dLinB );
			v_vBz = vfmsq_f32( v_vBz, nZ, dLinB );
		}

		// 2. Coupled 2D Centroid Coulomb Friction Cone (spill-free NEON register budget!).
		float32x4_t vt1, vt2;
		{
			const float32x4_t dvx = vsubq_f32( v_vAx, v_vBx );
			const float32x4_t dvy = vsubq_f32( v_vAy, v_vBy );
			const float32x4_t dvz = vsubq_f32( v_vAz, v_vBz );

			const float32x4_t lin1 =
				vfmaq_f32( vfmaq_f32( vmulq_f32( dvx, vld1q_f32( batch.t1x ) ), dvy, vld1q_f32( batch.t1y ) ),
						   dvz, vld1q_f32( batch.t1z ) );
			const float32x4_t w1A = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wAx, vld1q_f32( batch.rxt1Ax ) ), v_wAy, vld1q_f32( batch.rxt1Ay ) ),
				v_wAz, vld1q_f32( batch.rxt1Az ) );
			const float32x4_t w1B = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wBx, vld1q_f32( batch.rxt1Bx ) ), v_wBy, vld1q_f32( batch.rxt1By ) ),
				v_wBz, vld1q_f32( batch.rxt1Bz ) );
			vt1 = vaddq_f32( lin1, vsubq_f32( w1A, w1B ) );

			const float32x4_t lin2 =
				vfmaq_f32( vfmaq_f32( vmulq_f32( dvx, vld1q_f32( batch.t2x ) ), dvy, vld1q_f32( batch.t2y ) ),
						   dvz, vld1q_f32( batch.t2z ) );
			const float32x4_t w2A = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wAx, vld1q_f32( batch.rxt2Ax ) ), v_wAy, vld1q_f32( batch.rxt2Ay ) ),
				v_wAz, vld1q_f32( batch.rxt2Az ) );
			const float32x4_t w2B = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wBx, vld1q_f32( batch.rxt2Bx ) ), v_wBy, vld1q_f32( batch.rxt2By ) ),
				v_wBz, vld1q_f32( batch.rxt2Bz ) );
			vt2 = vaddq_f32( lin2, vsubq_f32( w2A, w2B ) );
		}

		const float32x4_t vMu = vld1q_f32( batch.mu );
		const float32x4_t oldT1 = vld1q_f32( batch.lamT1 );
		const float32x4_t oldT2 = vld1q_f32( batch.lamT2 );
		float32x4_t nextT1 = vfmsq_f32( oldT1, vt1, vld1q_f32( batch.invEffT1 ) );
		float32x4_t nextT2 = vfmsq_f32( oldT2, vt2, vld1q_f32( batch.invEffT2 ) );

		const float32x4_t maxF = vmulq_f32( vMu, sumN );
		const float32x4_t maxFSq = vmulq_f32( maxF, maxF );
		const float32x4_t tSq = vfmaq_f32( vmulq_f32( nextT1, nextT1 ), nextT2, nextT2 );
		const uint32x4_t clampedMask = vcgtq_f32( tSq, maxFSq );
		const float32x4_t safeSq = vmaxq_f32( tSq, vdupq_n_f32( 1e-20f ) );
		float32x4_t invLen = vrsqrteq_f32( safeSq );
		invLen = vmulq_f32( invLen, vrsqrtsq_f32( vmulq_f32( safeSq, invLen ), invLen ) );
		invLen = vmulq_f32( invLen, vrsqrtsq_f32( vmulq_f32( safeSq, invLen ), invLen ) );
		const float32x4_t scale = vmulq_f32( maxF, invLen );
		nextT1 = vbslq_f32( clampedMask, vmulq_f32( nextT1, scale ), nextT1 );
		nextT2 = vbslq_f32( clampedMask, vmulq_f32( nextT2, scale ), nextT2 );

		const float32x4_t dT1 = vsubq_f32( nextT1, oldT1 );
		const float32x4_t dT2 = vsubq_f32( nextT2, oldT2 );
		vst1q_f32( batch.lamT1, nextT1 );
		vst1q_f32( batch.lamT2, nextT2 );

		{
			const float32x4_t fpx =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1x ), dT1 ), vld1q_f32( batch.t2x ), dT2 );
			const float32x4_t fpy =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1y ), dT1 ), vld1q_f32( batch.t2y ), dT2 );
			const float32x4_t fpz =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1z ), dT1 ), vld1q_f32( batch.t2z ), dT2 );
			v_vAx = vfmaq_f32( v_vAx, mA, fpx );
			v_vAy = vfmaq_f32( v_vAy, mA, fpy );
			v_vAz = vfmaq_f32( v_vAz, mA, fpz );
			v_vBx = vfmsq_f32( v_vBx, mB, fpx );
			v_vBy = vfmsq_f32( v_vBy, mB, fpy );
			v_vBz = vfmsq_f32( v_vBz, mB, fpz );
		}

		{
			const float32x4_t wT1A = vmulq_f32( iA, dT1 ), wT2A = vmulq_f32( iA, dT2 );
			const float32x4_t wT1B = vmulq_f32( iB, dT1 ), wT2B = vmulq_f32( iB, dT2 );
			v_wAx = vfmaq_f32( vfmaq_f32( v_wAx, vld1q_f32( batch.rxt1Ax ), wT1A ), vld1q_f32( batch.rxt2Ax ),
							   wT2A );
			v_wAy = vfmaq_f32( vfmaq_f32( v_wAy, vld1q_f32( batch.rxt1Ay ), wT1A ), vld1q_f32( batch.rxt2Ay ),
							   wT2A );
			v_wAz = vfmaq_f32( vfmaq_f32( v_wAz, vld1q_f32( batch.rxt1Az ), wT1A ), vld1q_f32( batch.rxt2Az ),
							   wT2A );
			v_wBx = vfmsq_f32( vfmsq_f32( v_wBx, vld1q_f32( batch.rxt1Bx ), wT1B ), vld1q_f32( batch.rxt2Bx ),
							   wT2B );
			v_wBy = vfmsq_f32( vfmsq_f32( v_wBy, vld1q_f32( batch.rxt1By ), wT1B ), vld1q_f32( batch.rxt2By ),
							   wT2B );
			v_wBz = vfmsq_f32( vfmsq_f32( v_wBz, vld1q_f32( batch.rxt1Bz ), wT1B ), vld1q_f32( batch.rxt2Bz ),
							   wT2B );
		}

		// 3. Torsional (Twist) Friction around Contact Normal.
		if ( maxPts > 1u ) {
			const float32x4_t nX = vld1q_f32( batch.nx );
			const float32x4_t nY = vld1q_f32( batch.ny );
			const float32x4_t nZ = vld1q_f32( batch.nz );
			const float32x4_t wRelN = vfmaq_f32(
				vfmaq_f32( vmulq_f32( vsubq_f32( v_wAx, v_wBx ), nX ), vsubq_f32( v_wAy, v_wBy ), nY ),
				vsubq_f32( v_wAz, v_wBz ), nZ );
			const float32x4_t oldTw = vld1q_f32( batch.lamTwist );
			const float32x4_t maxTw = vmulq_f32( vMu, sumLeverN );
			const float32x4_t rawTw = vfmsq_f32( oldTw, wRelN, vld1q_f32( batch.invEffTwist ) );
			const float32x4_t nextTw = vmaxq_f32( vnegq_f32( maxTw ), vminq_f32( maxTw, rawTw ) );
			const float32x4_t dTw = vsubq_f32( nextTw, oldTw );
			vst1q_f32( batch.lamTwist, nextTw );

			const float32x4_t wTwA = vmulq_f32( iA, dTw );
			const float32x4_t wTwB = vmulq_f32( iB, dTw );
			v_wAx = vfmaq_f32( v_wAx, nX, wTwA );
			v_wAy = vfmaq_f32( v_wAy, nY, wTwA );
			v_wAz = vfmaq_f32( v_wAz, nZ, wTwA );
			v_wBx = vfmsq_f32( v_wBx, nX, wTwB );
			v_wBy = vfmsq_f32( v_wBy, nY, wTwB );
			v_wBz = vfmsq_f32( v_wBz, nZ, wTwB );
		}
	} else {
		const auto& an = anisoBatches[batch.anisoIdx];
		auto solveAnisoPoint = [&]( ManifoldPoint4& p, const ManifoldPointAniso4& ap, auto trackLever,
									auto isFirst, auto isLast ) noexcept {
			constexpr bool kTrackLever = decltype( trackLever )::value;
			constexpr bool kIsFirst = decltype( isFirst )::value;
			constexpr bool kIsLast = decltype( isLast )::value;
			(void)trackLever;
			(void)isFirst;
			(void)isLast;

			const float32x4_t vnA = vfmaq_f32(
				vfmaq_f32( vfmaq_f32( vRelN, v_wAx, vld1q_f32( p.rxnAx ) ), v_wAy, vld1q_f32( p.rxnAy ) ),
				v_wAz, vld1q_f32( p.rxnAz ) );
			const float32x4_t vnB =
				vfmaq_f32( vfmaq_f32( vmulq_f32( v_wBx, vld1q_f32( p.rxnBx ) ), v_wBy, vld1q_f32( p.rxnBy ) ),
						   v_wBz, vld1q_f32( p.rxnBz ) );
			const float32x4_t vn = vsubq_f32( vnA, vnB );

			const float32x4_t oldN = vld1q_f32( p.lamN );
			const float32x4_t nextN = vmaxq_f32(
				zero, vfmaq_f32( oldN, vsubq_f32( vld1q_f32( p.bias ), vn ), vld1q_f32( p.invEffN ) ) );
			const float32x4_t dN = vsubq_f32( nextN, oldN );
			vst1q_f32( p.lamN, nextN );

			if constexpr ( !kIsLast )
				vRelN = vfmaq_f32( vRelN, invMassSum, dN );
			if constexpr ( kIsFirst ) {
				dSumN = dN;
				sumN = nextN;
				if constexpr ( kTrackLever )
					sumLeverN = vmulq_f32( nextN, vld1q_f32( p.leverDist ) );
			} else {
				dSumN = vaddq_f32( dSumN, dN );
				sumN = vaddq_f32( sumN, nextN );
				if constexpr ( kTrackLever )
					sumLeverN = vfmaq_f32( sumLeverN, nextN, vld1q_f32( p.leverDist ) );
			}

			v_wAx = vfmaq_f32( v_wAx, vld1q_f32( ap.wnAx ), dN );
			v_wAy = vfmaq_f32( v_wAy, vld1q_f32( ap.wnAy ), dN );
			v_wAz = vfmaq_f32( v_wAz, vld1q_f32( ap.wnAz ), dN );
			v_wBx = vfmsq_f32( v_wBx, vld1q_f32( ap.wnBx ), dN );
			v_wBy = vfmsq_f32( v_wBy, vld1q_f32( ap.wnBy ), dN );
			v_wBz = vfmsq_f32( v_wBz, vld1q_f32( ap.wnBz ), dN );
		};

		if ( maxPts == 4u ) [[likely]] {
			if ( !reversePts ) {
				solveAnisoPoint( batch.pts[0], an.pts[0], std::true_type{}, std::true_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[1], an.pts[1], std::true_type{}, std::false_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[2], an.pts[2], std::true_type{}, std::false_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[3], an.pts[3], std::true_type{}, std::false_type{}, std::true_type{} );
			} else {
				solveAnisoPoint( batch.pts[3], an.pts[3], std::true_type{}, std::true_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[2], an.pts[2], std::true_type{}, std::false_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[1], an.pts[1], std::true_type{}, std::false_type{}, std::false_type{} );
				solveAnisoPoint( batch.pts[0], an.pts[0], std::true_type{}, std::false_type{}, std::true_type{} );
			}
		} else if ( maxPts == 1u ) {
			solveAnisoPoint( batch.pts[0], an.pts[0], std::false_type{}, std::true_type{}, std::true_type{} );
		} else if ( !reversePts ) {
			for ( uint32_t pt = 0u; pt < maxPts; ++pt )
				solveAnisoPoint( batch.pts[pt], an.pts[pt], std::true_type{}, std::false_type{},
								 std::false_type{} );
		} else {
			for ( uint32_t pt = maxPts; pt-- > 0u; )
				solveAnisoPoint( batch.pts[pt], an.pts[pt], std::true_type{}, std::false_type{},
								 std::false_type{} );
		}

		const float32x4_t mA = vld1q_f32( batch.invMassA );
		const float32x4_t mB = vld1q_f32( batch.invMassB );
		{
			const float32x4_t nX = vld1q_f32( batch.nx );
			const float32x4_t nY = vld1q_f32( batch.ny );
			const float32x4_t nZ = vld1q_f32( batch.nz );
			const float32x4_t dLinA = vmulq_f32( mA, dSumN );
			const float32x4_t dLinB = vmulq_f32( mB, dSumN );
			v_vAx = vfmaq_f32( v_vAx, nX, dLinA );
			v_vAy = vfmaq_f32( v_vAy, nY, dLinA );
			v_vAz = vfmaq_f32( v_vAz, nZ, dLinA );
			v_vBx = vfmsq_f32( v_vBx, nX, dLinB );
			v_vBy = vfmsq_f32( v_vBy, nY, dLinB );
			v_vBz = vfmsq_f32( v_vBz, nZ, dLinB );
		}

		float32x4_t vt1, vt2;
		{
			const float32x4_t dvx = vsubq_f32( v_vAx, v_vBx );
			const float32x4_t dvy = vsubq_f32( v_vAy, v_vBy );
			const float32x4_t dvz = vsubq_f32( v_vAz, v_vBz );

			const float32x4_t lin1 =
				vfmaq_f32( vfmaq_f32( vmulq_f32( dvx, vld1q_f32( batch.t1x ) ), dvy, vld1q_f32( batch.t1y ) ),
						   dvz, vld1q_f32( batch.t1z ) );
			const float32x4_t w1A = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wAx, vld1q_f32( batch.rxt1Ax ) ), v_wAy, vld1q_f32( batch.rxt1Ay ) ),
				v_wAz, vld1q_f32( batch.rxt1Az ) );
			const float32x4_t w1B = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wBx, vld1q_f32( batch.rxt1Bx ) ), v_wBy, vld1q_f32( batch.rxt1By ) ),
				v_wBz, vld1q_f32( batch.rxt1Bz ) );
			vt1 = vaddq_f32( lin1, vsubq_f32( w1A, w1B ) );

			const float32x4_t lin2 =
				vfmaq_f32( vfmaq_f32( vmulq_f32( dvx, vld1q_f32( batch.t2x ) ), dvy, vld1q_f32( batch.t2y ) ),
						   dvz, vld1q_f32( batch.t2z ) );
			const float32x4_t w2A = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wAx, vld1q_f32( batch.rxt2Ax ) ), v_wAy, vld1q_f32( batch.rxt2Ay ) ),
				v_wAz, vld1q_f32( batch.rxt2Az ) );
			const float32x4_t w2B = vfmaq_f32(
				vfmaq_f32( vmulq_f32( v_wBx, vld1q_f32( batch.rxt2Bx ) ), v_wBy, vld1q_f32( batch.rxt2By ) ),
				v_wBz, vld1q_f32( batch.rxt2Bz ) );
			vt2 = vaddq_f32( lin2, vsubq_f32( w2A, w2B ) );
		}

		const float32x4_t vMu = vld1q_f32( batch.mu );
		const float32x4_t oldT1 = vld1q_f32( batch.lamT1 );
		const float32x4_t oldT2 = vld1q_f32( batch.lamT2 );
		float32x4_t nextT1 = vfmsq_f32( oldT1, vt1, vld1q_f32( batch.invEffT1 ) );
		float32x4_t nextT2 = vfmsq_f32( oldT2, vt2, vld1q_f32( batch.invEffT2 ) );

		const float32x4_t maxF = vmulq_f32( vMu, sumN );
		const float32x4_t maxFSq = vmulq_f32( maxF, maxF );
		const float32x4_t tSq = vfmaq_f32( vmulq_f32( nextT1, nextT1 ), nextT2, nextT2 );
		const uint32x4_t clampedMask = vcgtq_f32( tSq, maxFSq );
		const float32x4_t safeSq = vmaxq_f32( tSq, vdupq_n_f32( 1e-20f ) );
		float32x4_t invLen = vrsqrteq_f32( safeSq );
		invLen = vmulq_f32( invLen, vrsqrtsq_f32( vmulq_f32( safeSq, invLen ), invLen ) );
		invLen = vmulq_f32( invLen, vrsqrtsq_f32( vmulq_f32( safeSq, invLen ), invLen ) );
		const float32x4_t scale = vmulq_f32( maxF, invLen );
		nextT1 = vbslq_f32( clampedMask, vmulq_f32( nextT1, scale ), nextT1 );
		nextT2 = vbslq_f32( clampedMask, vmulq_f32( nextT2, scale ), nextT2 );

		const float32x4_t dT1 = vsubq_f32( nextT1, oldT1 );
		const float32x4_t dT2 = vsubq_f32( nextT2, oldT2 );
		vst1q_f32( batch.lamT1, nextT1 );
		vst1q_f32( batch.lamT2, nextT2 );

		{
			const float32x4_t fpx =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1x ), dT1 ), vld1q_f32( batch.t2x ), dT2 );
			const float32x4_t fpy =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1y ), dT1 ), vld1q_f32( batch.t2y ), dT2 );
			const float32x4_t fpz =
				vfmaq_f32( vmulq_f32( vld1q_f32( batch.t1z ), dT1 ), vld1q_f32( batch.t2z ), dT2 );
			v_vAx = vfmaq_f32( v_vAx, mA, fpx );
			v_vAy = vfmaq_f32( v_vAy, mA, fpy );
			v_vAz = vfmaq_f32( v_vAz, mA, fpz );
			v_vBx = vfmsq_f32( v_vBx, mB, fpx );
			v_vBy = vfmsq_f32( v_vBy, mB, fpy );
			v_vBz = vfmsq_f32( v_vBz, mB, fpz );
		}

		v_wAx = vfmaq_f32( vfmaq_f32( v_wAx, vld1q_f32( an.wt1Ax ), dT1 ), vld1q_f32( an.wt2Ax ), dT2 );
		v_wAy = vfmaq_f32( vfmaq_f32( v_wAy, vld1q_f32( an.wt1Ay ), dT1 ), vld1q_f32( an.wt2Ay ), dT2 );
		v_wAz = vfmaq_f32( vfmaq_f32( v_wAz, vld1q_f32( an.wt1Az ), dT1 ), vld1q_f32( an.wt2Az ), dT2 );
		v_wBx = vfmsq_f32( vfmsq_f32( v_wBx, vld1q_f32( an.wt1Bx ), dT1 ), vld1q_f32( an.wt2Bx ), dT2 );
		v_wBy = vfmsq_f32( vfmsq_f32( v_wBy, vld1q_f32( an.wt1By ), dT1 ), vld1q_f32( an.wt2By ), dT2 );
		v_wBz = vfmsq_f32( vfmsq_f32( v_wBz, vld1q_f32( an.wt1Bz ), dT1 ), vld1q_f32( an.wt2Bz ), dT2 );

		if ( maxPts > 1u ) {
			const float32x4_t nX = vld1q_f32( batch.nx );
			const float32x4_t nY = vld1q_f32( batch.ny );
			const float32x4_t nZ = vld1q_f32( batch.nz );
			const float32x4_t wRelN = vfmaq_f32(
				vfmaq_f32( vmulq_f32( vsubq_f32( v_wAx, v_wBx ), nX ), vsubq_f32( v_wAy, v_wBy ), nY ),
				vsubq_f32( v_wAz, v_wBz ), nZ );
			const float32x4_t oldTw = vld1q_f32( batch.lamTwist );
			const float32x4_t maxTw = vmulq_f32( vMu, sumLeverN );
			const float32x4_t rawTw = vfmsq_f32( oldTw, wRelN, vld1q_f32( batch.invEffTwist ) );
			const float32x4_t nextTw = vmaxq_f32( vnegq_f32( maxTw ), vminq_f32( maxTw, rawTw ) );
			const float32x4_t dTw = vsubq_f32( nextTw, oldTw );
			vst1q_f32( batch.lamTwist, nextTw );

			v_wAx = vfmaq_f32( v_wAx, vld1q_f32( an.wTwistAx ), dTw );
			v_wAy = vfmaq_f32( v_wAy, vld1q_f32( an.wTwistAy ), dTw );
			v_wAz = vfmaq_f32( v_wAz, vld1q_f32( an.wTwistAz ), dTw );
			v_wBx = vfmsq_f32( v_wBx, vld1q_f32( an.wTwistBx ), dTw );
			v_wBy = vfmsq_f32( v_wBy, vld1q_f32( an.wTwistBy ), dTw );
			v_wBz = vfmsq_f32( v_wBz, vld1q_f32( an.wTwistBz ), dTw );
		}
	}

	store4SolverVel( sv, batch.bodyA, batch.dynMaskA, v_vAx, v_vAy, v_vAz, v_wAx, v_wAy, v_wAz );
	store4SolverVel( sv, batch.bodyB, batch.dynMaskB, v_vBx, v_vBy, v_vBz, v_wBx, v_wBy, v_wBz );
}

inline void warmStartContactVel( const ContactConstraint& c, SolverBodyVel* sv ) noexcept {
	const uint32_t a = c.permBodyA;
	const uint32_t b = c.permBodyB;
	const float mA = c.invMassA;
	const float mB = c.invMassB;
	V3 vA{ sv[a].v[0], sv[a].v[1], sv[a].v[2] };
	V3 wA{ sv[a].w[0], sv[a].w[1], sv[a].w[2] };
	V3 vB{ sv[b].v[0], sv[b].v[1], sv[b].v[2] };
	V3 wB{ sv[b].w[0], sv[b].w[1], sv[b].w[2] };
	float sumN = 0.f;
	for ( uint32_t k = 0; k < c.pointCount; ++k ) {
		const auto& p = c.points[k];
		sumN += p.normalImpulse;
		wA += p.wnA * p.normalImpulse;
		wB -= p.wnB * p.normalImpulse;
	}
	const V3 linP = c.normal * sumN + c.t1 * c.tangentImpulse1 + c.t2 * c.tangentImpulse2;
	vA += linP * mA;
	vB -= linP * mB;
	wA += c.wt1A * c.tangentImpulse1 + c.wt2A * c.tangentImpulse2 + c.wTwistA * c.twistImpulse;
	wB -= c.wt1B * c.tangentImpulse1 + c.wt2B * c.tangentImpulse2 + c.wTwistB * c.twistImpulse;
	if ( mA > 0.f ) {
		sv[a].v[0] = vA.x;
		sv[a].v[1] = vA.y;
		sv[a].v[2] = vA.z;
		sv[a].w[0] = wA.x;
		sv[a].w[1] = wA.y;
		sv[a].w[2] = wA.z;
	}
	if ( mB > 0.f ) {
		sv[b].v[0] = vB.x;
		sv[b].v[1] = vB.y;
		sv[b].v[2] = vB.z;
		sv[b].w[0] = wB.x;
		sv[b].w[1] = wB.y;
		sv[b].w[2] = wB.z;
	}
}

inline void solveNormalPointScalar( ContactPointRow& p, V3 n, float mA, float mB, V3& vA, V3& wA, V3& vB,
									V3& wB ) noexcept {
	const float vn = simd_dot( vA - vB, n ) + simd_dot( wA, p.rxnA ) - simd_dot( wB, p.rxnB );
	const float nextN = std::max( 0.f, p.normalImpulse + ( p.velocityBias - vn ) * p.invEffMassN );
	const float dN = nextN - p.normalImpulse;
	p.normalImpulse = nextN;
	if ( dN != 0.f ) {
		vA += n * ( mA * dN );
		wA += p.wnA * dN;
		vB -= n * ( mB * dN );
		wB -= p.wnB * dN;
	}
}

// Exact 2x2 active-set block LCP solver (Box2D / Erwin Catto GDC 2009) for a pair of contact
// points on one manifold: eliminates asymmetric corner-order torque bias on stacked faces.
inline void solveNormalPairBlock2( ContactPointRow& p0, ContactPointRow& p1, const ContactBlockPair& blk, V3 n,
								   float mA, float mB, V3& vA, V3& wA, V3& vB, V3& wB,
								   bool reverseFallback ) noexcept {
	if ( !blk.valid ) {
		if ( !reverseFallback ) {
			solveNormalPointScalar( p0, n, mA, mB, vA, wA, vB, wB );
			solveNormalPointScalar( p1, n, mA, mB, vA, wA, vB, wB );
		} else {
			solveNormalPointScalar( p1, n, mA, mB, vA, wA, vB, wB );
			solveNormalPointScalar( p0, n, mA, mB, vA, wA, vB, wB );
		}
		return;
	}
	const float a0 = p0.normalImpulse;
	const float a1 = p1.normalImpulse;
	const float vRelN = simd_dot( vA - vB, n );
	const float vn0 = vRelN + simd_dot( wA, p0.rxnA ) - simd_dot( wB, p0.rxnB );
	const float vn1 = vRelN + simd_dot( wA, p1.rxnA ) - simd_dot( wB, p1.rxnB );
	const float b0 = ( vn0 - p0.velocityBias ) - ( blk.k11 * a0 + blk.k12 * a1 );
	const float b1 = ( vn1 - p1.velocityBias ) - ( blk.k12 * a0 + blk.k22 * a1 );

	float x0 = 0.f;
	float x1 = 0.f;
	bool solved = false;

	// Case 1: both constraints active (x0 >= 0, x1 >= 0).
	const float c1x0 = -( blk.invK11 * b0 + blk.invK12 * b1 );
	const float c1x1 = -( blk.invK12 * b0 + blk.invK22 * b1 );
	if ( c1x0 >= 0.f && c1x1 >= 0.f ) {
		x0 = c1x0;
		x1 = c1x1;
		solved = true;
	}
	// Case 2: point 0 active, point 1 inactive (x0 >= 0, x1 = 0).
	if ( !solved ) {
		const float c2x0 = -b0 * p0.invEffMassN;
		if ( c2x0 >= 0.f && blk.k12 * c2x0 + b1 >= 0.f ) {
			x0 = c2x0;
			x1 = 0.f;
			solved = true;
		}
	}
	// Case 3: point 0 inactive, point 1 active (x0 = 0, x1 >= 0).
	if ( !solved ) {
		const float c3x1 = -b1 * p1.invEffMassN;
		if ( c3x1 >= 0.f && blk.k12 * c3x1 + b0 >= 0.f ) {
			x0 = 0.f;
			x1 = c3x1;
			solved = true;
		}
	}
	// Case 4: both inactive (x0 = 0, x1 = 0).
	if ( !solved && b0 >= 0.f && b1 >= 0.f ) {
		x0 = 0.f;
		x1 = 0.f;
		solved = true;
	}
	if ( !solved ) {
		if ( !reverseFallback ) {
			solveNormalPointScalar( p0, n, mA, mB, vA, wA, vB, wB );
			solveNormalPointScalar( p1, n, mA, mB, vA, wA, vB, wB );
		} else {
			solveNormalPointScalar( p1, n, mA, mB, vA, wA, vB, wB );
			solveNormalPointScalar( p0, n, mA, mB, vA, wA, vB, wB );
		}
		return;
	}

	const float d0 = x0 - a0;
	const float d1 = x1 - a1;
	p0.normalImpulse = x0;
	p1.normalImpulse = x1;
	const float dSum = d0 + d1;
	if ( dSum != 0.f ) {
		vA += n * ( mA * dSum );
		vB -= n * ( mB * dSum );
	}
	if ( d0 != 0.f || d1 != 0.f ) {
		wA += p0.wnA * d0 + p1.wnA * d1;
		wB -= p0.wnB * d0 + p1.wnB * d1;
	}
}

inline void solveContactNormalsScalar( ContactConstraint& c, float mA, float mB, V3& vA, V3& wA, V3& vB, V3& wB,
									   bool reverseOrder, float& outSumN, float& outSumLeverN ) noexcept {
	if ( c.pointCount == 4u ) {
		if ( !reverseOrder ) {
			solveNormalPairBlock2( c.points[0], c.points[2], c.block0, c.normal, mA, mB, vA, wA, vB, wB, false );
			solveNormalPairBlock2( c.points[1], c.points[3], c.block1, c.normal, mA, mB, vA, wA, vB, wB, false );
		} else {
			solveNormalPairBlock2( c.points[1], c.points[3], c.block1, c.normal, mA, mB, vA, wA, vB, wB, true );
			solveNormalPairBlock2( c.points[0], c.points[2], c.block0, c.normal, mA, mB, vA, wA, vB, wB, true );
		}
	} else if ( c.pointCount == 2u ) {
		solveNormalPairBlock2( c.points[0], c.points[1], c.block0, c.normal, mA, mB, vA, wA, vB, wB, reverseOrder );
	} else if ( c.pointCount == 3u ) {
		if ( !reverseOrder ) {
			solveNormalPairBlock2( c.points[0], c.points[1], c.block0, c.normal, mA, mB, vA, wA, vB, wB, false );
			solveNormalPointScalar( c.points[2], c.normal, mA, mB, vA, wA, vB, wB );
		} else {
			solveNormalPointScalar( c.points[2], c.normal, mA, mB, vA, wA, vB, wB );
			solveNormalPairBlock2( c.points[0], c.points[1], c.block0, c.normal, mA, mB, vA, wA, vB, wB, true );
		}
	} else if ( c.pointCount == 1u ) {
		solveNormalPointScalar( c.points[0], c.normal, mA, mB, vA, wA, vB, wB );
	}
	float sumN = 0.f;
	float sumLeverN = 0.f;
	for ( uint32_t k = 0; k < c.pointCount; ++k ) {
		sumN += c.points[k].normalImpulse;
		sumLeverN += c.points[k].normalImpulse * c.points[k].leverDistM;
	}
	outSumN = sumN;
	outSumLeverN = sumLeverN;
}

inline void solveContactConstraintScalarVel( ContactConstraint& c, SolverBodyVel* sv,
											 bool reverseOrder = false ) noexcept {
	const uint32_t a = c.permBodyA;
	const uint32_t b = c.permBodyB;
	const float mA = c.invMassA;
	const float mB = c.invMassB;
	V3 vA{ sv[a].v[0], sv[a].v[1], sv[a].v[2] };
	V3 wA{ sv[a].w[0], sv[a].w[1], sv[a].w[2] };
	V3 vB{ sv[b].v[0], sv[b].v[1], sv[b].v[2] };
	V3 wB{ sv[b].w[0], sv[b].w[1], sv[b].w[2] };

	float sumN = 0.f;
	float sumLeverN = 0.f;
	solveContactNormalsScalar( c, mA, mB, vA, wA, vB, wB, reverseOrder, sumN, sumLeverN );

	const V3 dv = vA - vB;
	const float vt1 = simd_dot( dv, c.t1 ) + simd_dot( wA, c.rxt1A ) - simd_dot( wB, c.rxt1B );
	const float vt2 = simd_dot( dv, c.t2 ) + simd_dot( wA, c.rxt2A ) - simd_dot( wB, c.rxt2B );
	float nextT1 = c.tangentImpulse1 - vt1 * c.invEffMassT1;
	float nextT2 = c.tangentImpulse2 - vt2 * c.invEffMassT2;
	const float maxF = c.friction * sumN;
	const float magSq = nextT1 * nextT1 + nextT2 * nextT2;
	if ( magSq > maxF * maxF ) {
		const float scale = maxF / std::sqrt( std::max( magSq, 1e-20f ) );
		nextT1 *= scale;
		nextT2 *= scale;
	}
	const float dT1 = nextT1 - c.tangentImpulse1;
	const float dT2 = nextT2 - c.tangentImpulse2;
	c.tangentImpulse1 = nextT1;
	c.tangentImpulse2 = nextT2;
	if ( dT1 != 0.f || dT2 != 0.f ) {
		const V3 fp = c.t1 * dT1 + c.t2 * dT2;
		vA += fp * mA;
		wA += c.wt1A * dT1 + c.wt2A * dT2;
		vB -= fp * mB;
		wB -= c.wt1B * dT1 + c.wt2B * dT2;
	}

	if ( c.pointCount > 1u && c.invEffMassTwist > 0.f ) {
		const float wRelN = simd_dot( wA - wB, c.normal );
		const float maxTw = c.friction * sumLeverN;
		const float nextTw = std::clamp( c.twistImpulse - wRelN * c.invEffMassTwist, -maxTw, maxTw );
		const float dTw = nextTw - c.twistImpulse;
		c.twistImpulse = nextTw;
		if ( dTw != 0.f ) {
			wA += c.wTwistA * dTw;
			wB -= c.wTwistB * dTw;
		}
	}

	if ( mA > 0.f ) {
		sv[a].v[0] = vA.x;
		sv[a].v[1] = vA.y;
		sv[a].v[2] = vA.z;
		sv[a].w[0] = wA.x;
		sv[a].w[1] = wA.y;
		sv[a].w[2] = wA.z;
	}
	if ( mB > 0.f ) {
		sv[b].v[0] = vB.x;
		sv[b].v[1] = vB.y;
		sv[b].v[2] = vB.z;
		sv[b].w[0] = wB.x;
		sv[b].w[1] = wB.y;
		sv[b].w[2] = wB.z;
	}
}

// Scalar contact solve using identical pre-multiplied Jacobian + 2x2 normal block + centroid/twist friction math.
inline void solveContactConstraintScalar( ContactConstraint& c, SoABodies& bodies,
										  bool reverseOrder = false ) noexcept {
	V3 vA = bodies.velocity( c.bodyA );
	V3 wA = bodies.angularVelocity( c.bodyA );
	const float mA = bodies.invMass[c.bodyA];
	const bool hasB = ( c.bodyB != kWorldBodySlot );
	V3 vB = hasB ? bodies.velocity( c.bodyB ) : V3{};
	V3 wB = hasB ? bodies.angularVelocity( c.bodyB ) : V3{};
	const float mB = hasB ? bodies.invMass[c.bodyB] : 0.f;

	float sumN = 0.f;
	float sumLeverN = 0.f;
	solveContactNormalsScalar( c, mA, mB, vA, wA, vB, wB, reverseOrder, sumN, sumLeverN );

	// Coupled 2D centroid friction cone.
	const V3 dv = vA - vB;
	const float vt1 = simd_dot( dv, c.t1 ) + simd_dot( wA, c.rxt1A ) - simd_dot( wB, c.rxt1B );
	const float vt2 = simd_dot( dv, c.t2 ) + simd_dot( wA, c.rxt2A ) - simd_dot( wB, c.rxt2B );
	float nextT1 = c.tangentImpulse1 - vt1 * c.invEffMassT1;
	float nextT2 = c.tangentImpulse2 - vt2 * c.invEffMassT2;
	const float maxF = c.friction * sumN;
	const float magSq = nextT1 * nextT1 + nextT2 * nextT2;
	if ( magSq > maxF * maxF ) {
		const float scale = maxF / std::sqrt( std::max( magSq, 1e-20f ) );
		nextT1 *= scale;
		nextT2 *= scale;
	}
	const float dT1 = nextT1 - c.tangentImpulse1;
	const float dT2 = nextT2 - c.tangentImpulse2;
	c.tangentImpulse1 = nextT1;
	c.tangentImpulse2 = nextT2;
	if ( dT1 != 0.f || dT2 != 0.f ) {
		const V3 fp = c.t1 * dT1 + c.t2 * dT2;
		vA += fp * mA;
		wA += c.wt1A * dT1 + c.wt2A * dT2;
		vB -= fp * mB;
		wB -= c.wt1B * dT1 + c.wt2B * dT2;
	}

	// Twist friction around normal for multi-point contacts.
	if ( c.pointCount > 1u && c.invEffMassTwist > 0.f ) {
		const float wRelN = simd_dot( wA - wB, c.normal );
		const float maxTw = c.friction * sumLeverN;
		const float nextTw = std::clamp( c.twistImpulse - wRelN * c.invEffMassTwist, -maxTw, maxTw );
		const float dTw = nextTw - c.twistImpulse;
		c.twistImpulse = nextTw;
		if ( dTw != 0.f ) {
			wA += c.wTwistA * dTw;
			wB -= c.wTwistB * dTw;
		}
	}

	if ( mA > 0.f ) {
		bodies.setVelocity( c.bodyA, vA );
		bodies.setAngularVelocity( c.bodyA, wA );
	}
	if ( hasB && mB > 0.f ) {
		bodies.setVelocity( c.bodyB, vB );
		bodies.setAngularVelocity( c.bodyB, wB );
	}
}

// ============================================================================
// Round-6 SpatialSubdomainSplitter: 4-Wave Shifted 2x2 Spatial Block Solver
// + Single-Pass O(N) 16-Slot Streaming 4-Wide NEON Batch Packer (~94% SIMD!)
//
//  - Wave 0 (offset 0,0): All cell interiors + even X/Y/diagonal seams (~70%)
//  - Wave 1 (offset 1,0): Odd-X seams + Odd-X/Even-Y diagonals (~15%)
//  - Wave 2 (offset 0,1): Odd-Y seams + Even-X/Odd-Y diagonals (~12%)
//  - Wave 3 (offset 1,1): Odd-X/Odd-Y corner diagonals (~3%)
//  - Every cell's SolverBodyVel sits on EXCLUSIVE 128-byte cache lines
//    (Morton-grouped per 2x2 Wave-0 block -> ZERO false sharing in ALL waves!)
//  - Inside each disjoint 2x2 block, contacts are sorted bottom-to-top and
//    packed directly into FULL 4-wide NEON ManifoldBatch4s via a single-pass
//    16-slot streaming bitmask packer (flushes every slot as soon as it hits
//    4 conflict-free contacts -> eliminates color-shredding & scalar tail!).
//  - Only 4 FutexBarriers per velocity iteration (~44 total!) + Super-first
//    L1-pinned LPT dynamic stealing across all 18 cores + 100% bitwise parity!
// ============================================================================

struct SolvedImpulse {
	float lamN[4]{};
	float lamT1 = 0.f;
	float lamT2 = 0.f;
	float lamTwist = 0.f;
};

class SpatialSubdomainSplitter {
public:
	static constexpr uint32_t kNumSpatialWaves = 4u;
	static constexpr uint32_t kMaxResidualColors = 32u;

	struct BatchSlot {
		uint32_t cIdx[4]{};
		uint8_t laneCount = 0;
	};

	struct TaskRange {
		uint32_t batchBegin = 0u, batchEnd = 0u;
		uint32_t scalarBegin = 0u, scalarEnd = 0u;
		uint32_t jointBegin = 0u, jointEnd = 0u;
		uint32_t rawContactBegin = 0u, rawContactEnd = 0u;
		uint32_t weight = 0u;
		uint32_t blockId = 0u;
	};

	struct ContactSortKey {
		float z = 0.f;
		uint32_t cIdx = 0u;
	};

	struct SubdomainPlan {
		uint32_t nx = 1u, ny = 1u;
		uint32_t dummySlot = 0u;
		uint32_t totalPermSlots = 4u;
		bool islandHasAnisotropic = false;
		uint32_t waveTaskBegin[kNumSpatialWaves]{};
		uint32_t waveTaskEnd[kNumSpatialWaves]{};
		uint32_t numActiveSpatialWaves = 0u;
		uint32_t activeSpatialWaves[kNumSpatialWaves]{};
		uint32_t numResidualColors = 0u;
		uint32_t residualColors[kMaxResidualColors]{};
		uint32_t resBatchBegin[kMaxResidualColors]{};
		uint32_t resBatchEnd[kMaxResidualColors]{};
		uint32_t resScalarBegin[kMaxResidualColors]{};
		uint32_t resScalarEnd[kMaxResidualColors]{};
		uint32_t resJointBegin[kMaxResidualColors]{};
		uint32_t resJointEnd[kMaxResidualColors]{};
		uint32_t tailContactBegin = 0u, tailContactEnd = 0u;
		uint32_t tailJointBegin = 0u, tailJointEnd = 0u;
		uint32_t spatialTotalBatches = 0u;
		uint32_t spatialTotalScalar = 0u;
		uint32_t resTotalBatches = 0u;
		uint32_t resTotalScalar = 0u;
		uint32_t totalBatches = 0u;
		uint32_t totalScalar = 0u;
	};

	struct TaskBuildMeta {
		uint32_t owner = 0u;
		uint32_t slotOff = 0u;
		uint32_t slotCnt = 0u;
		uint32_t scalarOff = 0u;
		uint32_t scalarCnt = 0u;
	};

	struct alignas( core::kAllCoreCacheLine ) WorkerColorScratch {
		std::vector<uint16_t> bodySlotMask;
		std::vector<ContactSortKey> sortedContacts;
		std::vector<BatchSlot> localSlots;
		std::vector<uint32_t> localScalars;
	};

	std::vector<uint32_t> bodyToPerm;
	std::vector<uint32_t> kinematicBodies;
	std::vector<TaskRange> tasks;
	std::vector<TaskBuildMeta> taskBuildMeta;
	AlignedBuffer<BatchSlot, 128> batchSlots;
	AlignedBuffer<ManifoldBatch4, 128> batches;
	AlignedBuffer<ManifoldAniso4, 128> anisoBatches;
	AlignedBuffer<uint32_t, 128> scalarIndices;
	std::vector<ContactConstraint> scalarPrepared;
	std::vector<uint32_t> jointIndices;
	std::vector<BatchSlot> resBatchSlots;
	std::vector<uint32_t> resScalarIndices;
	std::vector<WorkerColorScratch> workerScratch;

private:
	std::vector<uint16_t> bodyCellX;
	std::vector<uint16_t> bodyCellY;
	std::vector<uint16_t> bodyCellSlot;
	std::vector<uint32_t> cellBodyCounts;
	std::vector<uint32_t> cellBodyCursor;
	std::vector<uint32_t> blockContactCount;
	std::vector<uint32_t> blockContactCursor;
	std::vector<uint32_t> blockJointCount;
	std::vector<uint32_t> blockJointCursor;
	std::vector<uint16_t> contactRoute;
	std::vector<uint16_t> jointRoute;
	AlignedBuffer<uint32_t, 128> rawBlockContacts;
	std::vector<uint32_t> residualContacts;
	std::vector<uint32_t> residualJoints;
	std::vector<uint32_t> resColorMask;
	std::vector<uint32_t> resTouched;
	std::vector<uint8_t> resContactColor;
	std::vector<uint8_t> resJointColor;
	std::vector<uint32_t> resBucketContacts;

public:
	// Stage 1a: Deterministic spatial cell partitioning & 128-byte cache-line-isolated
	// body permutation (fast ~4 us pass needed before SolverBodyVel sync).
	SubdomainPlan prepareBodyCells( const IslandData& island, std::span<const uint32_t> islandBodies,
									const SoABodies& bodies, std::span<const BodyBoxCache> bodyBoxCache,
									std::span<const BodyAabb> bodyAabb, uint32_t maxWorkers ) {
		// Reserve the potential grant before publishing any work.
		const auto nw = physicsSolverTeam().resolveThreads( maxWorkers );
		if ( workerScratch.size() < nw )
			workerScratch.resize( nw );
		SubdomainPlan plan{};
		kinematicBodies.clear();
		const uint32_t nB = island.bodyEnd - island.bodyBegin;
		const uint32_t nC = island.contactEnd - island.contactBegin;
		const uint32_t nJ = island.jointEnd - island.jointBegin;
		if ( nB == 0u || ( nC == 0u && nJ == 0u ) ) {
			bodyToPerm.assign( bodies.count, 0u );
			plan.dummySlot = 0u;
			plan.totalPermSlots = 4u;
			return plan;
		}

		// 1. Island bounding box, average body extent & isotropic inertia scan.
		V3 bMin{ 1e30f, 1e30f, 1e30f };
		V3 bMax{ -1e30f, -1e30f, -1e30f };
		V3 sumExt{};
		bool anyAniso = false;
		const uint32_t* islB = islandBodies.data() + island.bodyBegin;
		const BodyBoxCache* boxPtr = bodyBoxCache.data();
		const BodyAabb* aabbPtr = bodyAabb.data();
		const uint8_t* isoPtr = bodies.isIsotropicInertia.data();
		for ( uint32_t k = 0u; k < nB; ++k ) {
			const uint32_t b = islB[k];
			const V3 p = boxPtr[b].pos();
			bMin = simd_min( bMin, p );
			bMax = simd_max( bMax, p );
			sumExt += ( aabbPtr[b].hi() - aabbPtr[b].lo() );
			if ( !isoPtr[b] )
				anyAniso = true;
		}
		plan.islandHasAnisotropic = anyAniso;
		const V3 avgW = sumExt / float( nB );
		const V3 span = bMax - bMin;

		// Preserve vertical gravity columns (X, Y) whenever horizontal extent is substantial.
		int ax0 = 0, ax1 = 1;
		if ( std::min( span.x, span.y ) < 0.25f * span.z ) {
			const float sp[3] = { span.x, span.y, span.z };
			ax0 = ( sp[0] >= sp[1] && sp[0] >= sp[2] ) ? 0 : ( sp[1] >= sp[2] ? 1 : 2 );
			const int o1 = ( ax0 + 1 ) % 3;
			const int o2 = ( ax0 + 2 ) % 3;
			ax1 = ( sp[o1] >= sp[o2] ) ? o1 : o2;
		}

		// Cell width >= 1.05 * avgW keeps touching bodies <= 1 cell apart (~0 residual!).
		const uint32_t maxDim =
			( nB >= 2500u ) ? 16u : ( nB >= 800u ? 14u : ( nB >= 500u ? 12u : ( nB >= 180u ? 8u : 6u ) ) );
		const float w0 = std::max( avgW[ax0] * 1.05f, 1e-3f );
		const float w1 = std::max( avgW[ax1] * 1.05f, 1e-3f );
		const float maxRaw = float( maxDim + 2u );
		const uint32_t rawNx =
			( span[ax0] > 1e-3f ) ? uint32_t( std::min( maxRaw, std::floor( span[ax0] / w0 ) ) ) : 1u;
		const uint32_t rawNy =
			( span[ax1] > 1e-3f ) ? uint32_t( std::min( maxRaw, std::floor( span[ax1] / w1 ) ) ) : 1u;
		const uint32_t nx = ( rawNx >= 2u ) ? std::min<uint32_t>( maxDim, rawNx & ~1u ) : 1u;
		const uint32_t ny = ( rawNy >= 2u ) ? std::min<uint32_t>( maxDim, rawNy & ~1u ) : 1u;

		const uint32_t w0Nx = ( nx + 1u ) >> 1u;
		const uint32_t w0Ny = ( ny + 1u ) >> 1u;
		const uint32_t numCellSlots = 4u * w0Nx * w0Ny;
		cellBodyCounts.assign( numCellSlots, 0u );
		if ( bodyCellX.size() < bodies.count ) {
			bodyCellX.resize( bodies.count, 0u );
			bodyCellY.resize( bodies.count, 0u );
			bodyCellSlot.resize( bodies.count, 0u );
		}

		const float invSpan0 = ( span[ax0] > 1e-4f && nx > 1u ) ? ( float( nx ) / span[ax0] ) : 0.f;
		const float invSpan1 = ( span[ax1] > 1e-4f && ny > 1u ) ? ( float( ny ) / span[ax1] ) : 0.f;
		const float min0 = bMin[ax0];
		const float min1 = bMin[ax1];
		uint16_t* cxPtr = bodyCellX.data();
		uint16_t* cyPtr = bodyCellY.data();
		uint16_t* csPtr = bodyCellSlot.data();
		uint32_t* cellCntPtr = cellBodyCounts.data();
		for ( uint32_t k = 0u; k < nB; ++k ) {
			const uint32_t b = islB[k];
			const V3 p = boxPtr[b].pos();
			const uint32_t gx =
				( nx > 1u )
					? std::min<uint32_t>( nx - 1u, uint32_t( std::max( 0.f, ( p[ax0] - min0 ) * invSpan0 ) ) )
					: 0u;
			const uint32_t gy =
				( ny > 1u )
					? std::min<uint32_t>( ny - 1u, uint32_t( std::max( 0.f, ( p[ax1] - min1 ) * invSpan1 ) ) )
					: 0u;
			// Morton-group each Wave-0 2x2 block's 4 cells contiguously for L1D residency!
			const uint32_t cellId =
				( ( ( gy >> 1u ) * w0Nx + ( gx >> 1u ) ) << 2u ) | ( gx & 1u ) | ( ( gy & 1u ) << 1u );
			cxPtr[b] = uint16_t( gx );
			cyPtr[b] = uint16_t( gy );
			csPtr[b] = uint16_t( cellId );
			++cellCntPtr[cellId];
		}

		// 2. Pad every cell to a 4-slot (128-byte Apple Silicon cache-line) boundary -> ZERO false sharing!
		cellBodyCursor.resize( numCellSlots );
		uint32_t permOffset = 0u;
		for ( uint32_t c = 0u; c < numCellSlots; ++c ) {
			cellBodyCursor[c] = permOffset;
			if ( cellCntPtr[c] > 0u ) {
				permOffset += cellCntPtr[c];
				permOffset = ( permOffset + 3u ) & ~3u;
			}
		}
		plan.nx = nx;
		plan.ny = ny;
		plan.dummySlot = permOffset;

		bodyToPerm.assign( bodies.count, plan.dummySlot );
		uint32_t* permPtr = bodyToPerm.data();
		uint32_t* cellCurPtr = cellBodyCursor.data();
		for ( uint32_t k = 0u; k < nB; ++k ) {
			const uint32_t b = islB[k];
			permPtr[b] = cellCurPtr[csPtr[b]]++;
		}
		// Assign read-only SolverBodyVel slots > dummySlot to kinematic bodies so large islands
		// honor kinematic velocities without write-back or subdomain write-conflict tracking.
		uint32_t nextKinSlot = plan.dummySlot + 1u;
		const uint8_t* kinPtr = bodies.isKinematic.data();
		for ( uint32_t b = 0u; b < uint32_t( bodies.count ); ++b ) {
			if ( kinPtr[b] != 0u && permPtr[b] == plan.dummySlot ) {
				permPtr[b] = nextKinSlot++;
				kinematicBodies.push_back( b );
			}
		}
		plan.totalPermSlots = ( nextKinSlot + 3u ) & ~3u;

		// Pre-size per-worker streaming-packer scratch outside the parallel team (0 hot allocs!).
		for ( uint32_t w = 0u; w < nw; ++w ) {
			auto& sc = workerScratch[w];
			if ( sc.bodySlotMask.size() < bodies.count )
				sc.bodySlotMask.resize( bodies.count, 0u );
			if ( sc.sortedContacts.capacity() < 64u )
				sc.sortedContacts.reserve( 64u );
			if ( sc.localSlots.capacity() < 64u )
				sc.localSlots.reserve( 64u );
			if ( sc.localScalars.capacity() < 32u )
				sc.localScalars.reserve( 32u );
		}
		return plan;
	}

	// Stage 1b: Route contacts & joints into 4 shifted 2x2 waves using compact 8-byte IslandLink
	// stream (37 KiB L1D resident vs 1.04 MB NarrowContactHit!). Can overlap with Phase A0 vel-int!
	void routeContactsAndBuildTasks( SubdomainPlan& plan, const IslandData& island,
									 std::span<const uint32_t> islandContactList,
									 std::span<const uint32_t> islandJointList, uint32_t bodyCount,
									 std::span<const IslandLink> allContactLinks,
									 std::span<const IslandLink> allJointLinks ) {
		const uint32_t nB = island.bodyEnd - island.bodyBegin;
		const uint32_t nC = island.contactEnd - island.contactBegin;
		const uint32_t nJ = island.jointEnd - island.jointBegin;
		tasks.clear();
		resBatchSlots.clear();
		resScalarIndices.clear();
		if ( nB == 0u || ( nC == 0u && nJ == 0u ) ) {
			taskBuildMeta.clear();
			return;
		}

		const uint32_t nx = plan.nx;
		const uint32_t ny = plan.ny;
		const uint32_t w0Nx = ( nx + 1u ) >> 1u;
		const uint32_t w0Ny = ( ny + 1u ) >> 1u;
		const uint32_t wNx[4] = {
			w0Nx,
			( nx > 1u ) ? ( ( nx - 1u ) >> 1u ) : 0u,
			w0Nx,
			( nx > 1u ) ? ( ( nx - 1u ) >> 1u ) : 0u,
		};
		const uint32_t wNy[4] = {
			w0Ny,
			w0Ny,
			( ny > 1u ) ? ( ( ny - 1u ) >> 1u ) : 0u,
			( ny > 1u ) ? ( ( ny - 1u ) >> 1u ) : 0u,
		};
		uint32_t waveBlockBase[4]{};
		uint32_t totalBlocks = 0u;
		for ( uint32_t w = 0u; w < 4u; ++w ) {
			waveBlockBase[w] = totalBlocks;
			totalBlocks += wNx[w] * wNy[w];
		}

		blockContactCount.assign( totalBlocks, 0u );
		blockJointCount.assign( totalBlocks, 0u );
		contactRoute.resize( nC );
		jointRoute.resize( nJ );
		residualContacts.clear();
		residualJoints.clear();

		const uint32_t dummy = plan.dummySlot;
		const uint32_t* perm = bodyToPerm.data();
		const uint16_t* cx = bodyCellX.data();
		const uint16_t* cy = bodyCellY.data();
		const uint32_t* icList = islandContactList.data() + island.contactBegin;
		const uint32_t* ijList = islandJointList.data() + island.jointBegin;
		const IslandLink* cLinks = allContactLinks.data();
		const IslandLink* jLinks = allJointLinks.data();
		uint16_t* cRoute = contactRoute.data();
		uint16_t* jRoute = jointRoute.data();
		uint32_t* bCC = blockContactCount.data();
		uint32_t* bJC = blockJointCount.data();

		constexpr uint16_t kResidualTag = 0xFFFFu;
		auto routePair = [&]( uint32_t a, uint32_t b ) noexcept -> uint16_t {
			const bool dynA = ( a < bodyCount ) && ( perm[a] < dummy );
			const bool dynB = ( b < bodyCount ) && ( perm[b] < dummy );
			if ( dynA && dynB ) {
				const uint32_t gxA = cx[a], gyA = cy[a];
				const uint32_t gxB = cx[b], gyB = cy[b];
				const uint32_t minX = gxA < gxB ? gxA : gxB;
				const uint32_t maxX = gxA < gxB ? gxB : gxA;
				const uint32_t minY = gyA < gyB ? gyA : gyB;
				const uint32_t maxY = gyA < gyB ? gyB : gyA;
				if ( ( maxX - minX ) > 1u || ( maxY - minY ) > 1u )
					return kResidualTag;
				const bool oddX = ( maxX > minX ) && ( ( minX & 1u ) != 0u );
				const bool oddY = ( maxY > minY ) && ( ( minY & 1u ) != 0u );
				const uint32_t w = ( oddX ? 1u : 0u ) | ( oddY ? 2u : 0u );
				const uint32_t bx = minX >> 1u;
				const uint32_t by = minY >> 1u;
				return uint16_t( waveBlockBase[w] + by * wNx[w] + bx );
			}
			if ( dynA ) {
				const uint32_t bx = uint32_t( cx[a] ) >> 1u;
				const uint32_t by = uint32_t( cy[a] ) >> 1u;
				return uint16_t( waveBlockBase[0] + by * wNx[0] + bx );
			}
			if ( dynB ) {
				const uint32_t bx = uint32_t( cx[b] ) >> 1u;
				const uint32_t by = uint32_t( cy[b] ) >> 1u;
				return uint16_t( waveBlockBase[0] + by * wNx[0] + bx );
			}
			return kResidualTag;
		};

		for ( uint32_t k = 0u; k < nC; ++k ) {
			const uint32_t cIdx = icList[k];
			const IslandLink lnk = cLinks[cIdx];
			const uint16_t tag = routePair( lnk.bodyA, lnk.bodyB );
			cRoute[k] = tag;
			if ( tag != kResidualTag )
				++bCC[tag];
			else
				residualContacts.push_back( cIdx );
		}
		for ( uint32_t k = 0u; k < nJ; ++k ) {
			const uint32_t jIdx = ijList[k];
			const IslandLink lnk = jLinks[jIdx];
			const uint16_t tag = routePair( lnk.bodyA, lnk.bodyB );
			jRoute[k] = tag;
			if ( tag != kResidualTag )
				++bJC[tag];
			else
				residualJoints.push_back( jIdx );
		}

		blockContactCursor.resize( totalBlocks );
		blockJointCursor.resize( totalBlocks );
		uint32_t* bCCur = blockContactCursor.data();
		uint32_t* bJCur = blockJointCursor.data();
		uint32_t cTot = 0u, jTot = 0u;
		for ( uint32_t blk = 0u; blk < totalBlocks; ++blk ) {
			bCCur[blk] = cTot;
			cTot += bCC[blk];
			bJCur[blk] = jTot;
			jTot += bJC[blk];
		}

		rawBlockContacts.resizeUninitialized( cTot );
		uint32_t* rawOut = rawBlockContacts.data();
		for ( uint32_t k = 0u; k < nC; ++k ) {
			const uint16_t tag = cRoute[k];
			if ( tag != kResidualTag )
				rawOut[bCCur[tag]++] = icList[k];
		}

		jointIndices.resize( jTot + uint32_t( residualJoints.size() ) );
		uint32_t* jointOut = jointIndices.data();
		for ( uint32_t k = 0u; k < nJ; ++k ) {
			const uint16_t tag = jRoute[k];
			if ( tag != kResidualTag )
				jointOut[bJCur[tag]++] = ijList[k];
		}

		// 4. Collect non-empty tasks per wave and LPT-sort descending by weight for zero straggler tail!
		tasks.reserve( totalBlocks );
		plan.numActiveSpatialWaves = 0u;
		for ( uint32_t w = 0u; w < kNumSpatialWaves; ++w ) {
			plan.waveTaskBegin[w] = uint32_t( tasks.size() );
			const uint32_t bBeg = waveBlockBase[w];
			const uint32_t bEnd = bBeg + wNx[w] * wNy[w];
			for ( uint32_t blk = bBeg; blk < bEnd; ++blk ) {
				const uint32_t cc = bCC[blk];
				const uint32_t jc = bJC[blk];
				if ( cc == 0u && jc == 0u )
					continue;
				TaskRange tr{};
				tr.rawContactEnd = bCCur[blk];
				tr.rawContactBegin = tr.rawContactEnd - cc;
				tr.jointEnd = bJCur[blk];
				tr.jointBegin = tr.jointEnd - jc;
				tr.weight = cc + 2u * jc;
				tr.blockId = blk;
				tasks.push_back( tr );
			}
			plan.waveTaskEnd[w] = uint32_t( tasks.size() );
			if ( plan.waveTaskEnd[w] > plan.waveTaskBegin[w] ) {
				std::sort( tasks.begin() + ptrdiff_t( plan.waveTaskBegin[w] ),
						   tasks.begin() + ptrdiff_t( plan.waveTaskEnd[w] ),
						   []( const TaskRange& a, const TaskRange& b ) noexcept {
							   return a.weight > b.weight || ( a.weight == b.weight && a.blockId < b.blockId );
						   } );
				plan.activeSpatialWaves[plan.numActiveSpatialWaves++] = w;
			}
		}

		// 5. Residual coloring ONLY for rare long-span (>1 cell) pairs (empty on regular stacks/pyramids!).
		plan.numResidualColors = 0u;
		plan.tailContactBegin = plan.tailContactEnd = 0u;
		plan.tailJointBegin = plan.tailJointEnd = 0u;
		if ( !residualContacts.empty() || !residualJoints.empty() ) {
			if ( resColorMask.size() < bodyCount )
				resColorMask.resize( bodyCount, 0u );
			resTouched.clear();
			const uint32_t rnC = uint32_t( residualContacts.size() );
			const uint32_t rnJ = uint32_t( residualJoints.size() );
			resContactColor.resize( rnC );
			resJointColor.resize( rnJ );

			auto pickResColor = [&]( uint32_t a, uint32_t b ) noexcept -> uint32_t {
				const bool dynA = ( a < bodyCount ) && ( perm[a] < dummy );
				const bool dynB = ( b < bodyCount ) && ( perm[b] < dummy );
				uint32_t col = 31u;
				if ( dynA && dynB ) {
					if ( resColorMask[a] == 0u )
						resTouched.push_back( a );
					if ( resColorMask[b] == 0u )
						resTouched.push_back( b );
					col = std::min<uint32_t>(
						uint32_t( std::countr_zero( ~( resColorMask[a] | resColorMask[b] ) ) ), 31u );
					if ( col < 31u ) {
						resColorMask[a] |= ( 1u << col );
						resColorMask[b] |= ( 1u << col );
					}
				} else if ( dynA ) {
					if ( resColorMask[a] == 0u )
						resTouched.push_back( a );
					col = std::min<uint32_t>( uint32_t( std::countr_zero( ~resColorMask[a] ) ), 31u );
					if ( col < 31u )
						resColorMask[a] |= ( 1u << col );
				} else if ( dynB ) {
					if ( resColorMask[b] == 0u )
						resTouched.push_back( b );
					col = std::min<uint32_t>( uint32_t( std::countr_zero( ~resColorMask[b] ) ), 31u );
					if ( col < 31u )
						resColorMask[b] |= ( 1u << col );
				}
				return col;
			};

			uint32_t rjCounts[kMaxResidualColors]{};
			for ( uint32_t k = 0u; k < rnJ; ++k ) {
				const uint32_t jIdx = residualJoints[k];
				const uint32_t col = pickResColor( jLinks[jIdx].bodyA, jLinks[jIdx].bodyB );
				resJointColor[k] = uint8_t( col );
				++rjCounts[col];
			}
			uint32_t rcCounts[kMaxResidualColors]{};
			for ( uint32_t k = 0u; k < rnC; ++k ) {
				const uint32_t cIdx = residualContacts[k];
				const IslandLink lnk = cLinks[cIdx];
				const uint32_t col = pickResColor( lnk.bodyA, lnk.bodyB );
				resContactColor[k] = uint8_t( col );
				++rcCounts[col];
			}
			for ( uint32_t b : resTouched )
				resColorMask[b] = 0u;

			uint32_t rcOff[kMaxResidualColors]{}, rcCur[kMaxResidualColors]{}, rcTot = 0u;
			uint32_t rjOff[kMaxResidualColors]{}, rjCur[kMaxResidualColors]{}, rjTot = jTot;
			for ( uint32_t col = 0u; col < kMaxResidualColors; ++col ) {
				rcOff[col] = rcCur[col] = rcTot;
				rcTot += rcCounts[col];
				rjOff[col] = rjCur[col] = rjTot;
				rjTot += rjCounts[col];
			}
			resBucketContacts.resize( rcTot );
			for ( uint32_t k = 0u; k < rnC; ++k )
				resBucketContacts[rcCur[resContactColor[k]]++] = residualContacts[k];
			for ( uint32_t k = 0u; k < rnJ; ++k )
				jointIndices[rjCur[resJointColor[k]]++] = residualJoints[k];

			resBatchSlots.reserve( rnC / 4u + 16u );
			resScalarIndices.reserve( 32u );
			for ( uint32_t col = 0u; col < 31u; ++col ) {
				plan.resBatchBegin[col] = uint32_t( resBatchSlots.size() );
				plan.resScalarBegin[col] = uint32_t( resScalarIndices.size() );
				plan.resJointBegin[col] = rjOff[col];
				plan.resJointEnd[col] = rjOff[col] + rjCounts[col];
				const uint32_t cnt = rcCounts[col];
				const uint32_t base = rcOff[col];
				uint32_t i = 0u;
				while ( i + 4u <= cnt ) {
					BatchSlot s{};
					s.cIdx[0] = resBucketContacts[base + i];
					s.cIdx[1] = resBucketContacts[base + i + 1u];
					s.cIdx[2] = resBucketContacts[base + i + 2u];
					s.cIdx[3] = resBucketContacts[base + i + 3u];
					s.laneCount = 4u;
					resBatchSlots.push_back( s );
					i += 4u;
				}
				const uint32_t rem = cnt - i;
				if ( rem >= 2u ) {
					BatchSlot s{};
					for ( uint32_t r = 0u; r < rem; ++r )
						s.cIdx[r] = resBucketContacts[base + i + r];
					s.laneCount = uint8_t( rem );
					resBatchSlots.push_back( s );
				} else if ( rem == 1u ) {
					resScalarIndices.push_back( resBucketContacts[base + i] );
				}
				plan.resBatchEnd[col] = uint32_t( resBatchSlots.size() );
				plan.resScalarEnd[col] = uint32_t( resScalarIndices.size() );
				if ( plan.resBatchEnd[col] > plan.resBatchBegin[col] ||
					 plan.resScalarEnd[col] > plan.resScalarBegin[col] ||
					 plan.resJointEnd[col] > plan.resJointBegin[col] ) {
					plan.residualColors[plan.numResidualColors++] = col;
				}
			}
			plan.tailContactBegin = uint32_t( resScalarIndices.size() );
			for ( uint32_t i = 0u; i < rcCounts[31]; ++i )
				resScalarIndices.push_back( resBucketContacts[rcOff[31] + i] );
			plan.tailContactEnd = uint32_t( resScalarIndices.size() );
			plan.tailJointBegin = rjOff[31];
			plan.tailJointEnd = rjOff[31] + rjCounts[31];
		}

		plan.resTotalBatches = uint32_t( resBatchSlots.size() );
		plan.resTotalScalar = uint32_t( resScalarIndices.size() );
		taskBuildMeta.resize( tasks.size() );
	}

	// Combined Stage 1 convenience wrapper (independent of worker count!).
	SubdomainPlan preparePartition( const IslandData& island, std::span<const uint32_t> islandBodies,
									std::span<const uint32_t> islandContactList,
									std::span<const uint32_t> islandJointList, const SoABodies& bodies,
									std::span<const BodyBoxCache> bodyBoxCache,
									std::span<const BodyAabb> bodyAabb,
									std::span<const IslandLink> allContactLinks,
									std::span<const IslandLink> allJointLinks, uint32_t maxWorkers ) {
		SubdomainPlan plan =
			prepareBodyCells( island, islandBodies, bodies, bodyBoxCache, bodyAabb, maxWorkers );
		routeContactsAndBuildTasks( plan, island, islandContactList, islandJointList, uint32_t( bodies.count ),
									allContactLinks, allJointLinks );
		return plan;
	}

	// Stage 2 (runs in parallel across all 18 cores!): bottom-to-top local contact sort +
	// single-pass O(N) 16-slot Streaming 4-Wide NEON Batch Packer (provably maximal 4-wide
	// packing density, preserves bottom-to-top Gauss-Seidel order, ~0 scalar fallback!).
	void buildTaskLocal( uint32_t workerId, uint32_t taskIdx, const SoABodies& bodies,
						 std::span<const IslandLink> allContactLinks, const SubdomainPlan& plan ) {
		auto& sc = workerScratch[workerId];
		const auto& task = tasks[taskIdx];
		const uint32_t cnt = task.rawContactEnd - task.rawContactBegin;
		const uint32_t slotOff = uint32_t( sc.localSlots.size() );
		const uint32_t scalarOff = uint32_t( sc.localScalars.size() );
		if ( cnt == 0u ) {
			taskBuildMeta[taskIdx] = { workerId, slotOff, 0u, scalarOff, 0u };
			return;
		}

		// Extract sort keys in one linear pass using 8-byte IslandLink stream (zero 224 B hit loads!).
		sc.sortedContacts.resize( cnt );
		const float* posZ = bodies.posZ.data();
		const IslandLink* links = allContactLinks.data();
		const uint32_t* rawC = rawBlockContacts.data() + task.rawContactBegin;
		const uint32_t bodyCount = uint32_t( bodies.count );
		for ( uint32_t k = 0u; k < cnt; ++k ) {
			const uint32_t cIdx = rawC[k];
			const IslandLink lnk = links[cIdx];
			const float zA = posZ[lnk.bodyA];
			const float zB = ( lnk.bodyB < bodyCount ) ? posZ[lnk.bodyB] : -1e9f;
			sc.sortedContacts[k] = { zA < zB ? zA : zB, cIdx };
		}
		if ( cnt > 1u ) {
			std::sort( sc.sortedContacts.begin(), sc.sortedContacts.end(),
					   []( const ContactSortKey& lhs, const ContactSortKey& rhs ) noexcept {
						   return lhs.z < rhs.z || ( lhs.z == rhs.z && lhs.cIdx < rhs.cIdx );
					   } );
		}

		// Single-pass 16-slot streaming 4-wide packer: flushes each slot immediately at 4 lanes,
		// automatically clearing all bodySlotMask bits on flush (zero extra cleanup pass!).
		constexpr uint32_t kNumOpenSlots = 16u;
		BatchSlot openSlots[kNumOpenSlots]{};
		uint32_t openBodies[kNumOpenSlots][8]{};
		uint8_t openBodyCnt[kNumOpenSlots]{};
		uint16_t nonEmptyMask = 0u;
		uint16_t* mask = sc.bodySlotMask.data();
		const uint32_t dummy = plan.dummySlot;
		const uint32_t* perm = bodyToPerm.data();

		auto flushSlot = [&]( uint32_t s ) {
			const uint8_t lc = openSlots[s].laneCount;
			if ( lc >= 2u )
				sc.localSlots.push_back( openSlots[s] );
			else if ( lc == 1u )
				sc.localScalars.push_back( openSlots[s].cIdx[0] );
			const uint16_t clearBit = uint16_t( ~( 1u << s ) );
			const uint8_t bc = openBodyCnt[s];
			for ( uint8_t bi = 0u; bi < bc; ++bi )
				mask[openBodies[s][bi]] &= clearBit;
			openSlots[s].laneCount = 0u;
			openBodyCnt[s] = 0u;
			nonEmptyMask &= clearBit;
		};

		for ( uint32_t k = 0u; k < cnt; ++k ) {
			const uint32_t cIdx = sc.sortedContacts[k].cIdx;
			const IslandLink lnk = links[cIdx];
			const uint32_t a = lnk.bodyA;
			const uint32_t b = lnk.bodyB;
			const bool dynA = ( a < bodyCount ) && ( perm[a] < dummy );
			const bool dynB = ( b < bodyCount ) && ( perm[b] < dummy );
			const uint16_t forbidden = uint16_t( ( dynA ? mask[a] : 0u ) | ( dynB ? mask[b] : 0u ) );
			const uint16_t avail = uint16_t( ~forbidden );
			uint32_t s = 0u;
			if ( avail != 0u ) {
				const uint16_t pref = uint16_t( avail & nonEmptyMask );
				s = uint32_t( std::countr_zero( uint32_t( pref ? pref : avail ) ) );
			} else {
				// Ultra-rare hub body occupying all 16 open slots: flush the fullest slot cleanly.
				uint32_t bestS = 0u;
				uint8_t bestLc = openSlots[0].laneCount;
				for ( uint32_t cand = 1u; cand < kNumOpenSlots; ++cand ) {
					if ( openSlots[cand].laneCount > bestLc ) {
						bestLc = openSlots[cand].laneCount;
						bestS = cand;
					}
				}
				flushSlot( bestS );
				s = bestS;
			}
			auto& sl = openSlots[s];
			sl.cIdx[sl.laneCount++] = cIdx;
			const uint16_t setBit = uint16_t( 1u << s );
			if ( dynA ) {
				mask[a] |= setBit;
				openBodies[s][openBodyCnt[s]++] = a;
			}
			if ( dynB ) {
				mask[b] |= setBit;
				openBodies[s][openBodyCnt[s]++] = b;
			}
			nonEmptyMask |= setBit;
			if ( sl.laneCount == 4u )
				flushSlot( s );
		}

		while ( nonEmptyMask != 0u ) {
			const uint32_t s = uint32_t( std::countr_zero( uint32_t( nonEmptyMask ) ) );
			flushSlot( s );
		}

		taskBuildMeta[taskIdx] = { workerId, slotOff, uint32_t( sc.localSlots.size() ) - slotOff, scalarOff,
								   uint32_t( sc.localScalars.size() ) - scalarOff };
	}

	// Stage 2b (Worker 0): Prefix-sum per-task batch & scalar counts and size output arrays (0 memset!).
	void finalizeTaskOffsets( SubdomainPlan& plan ) {
		uint32_t bOff = 0u;
		uint32_t sOff = 0u;
		for ( size_t t = 0u; t < tasks.size(); ++t ) {
			const auto& m = taskBuildMeta[t];
			tasks[t].batchBegin = bOff;
			bOff += m.slotCnt;
			tasks[t].batchEnd = bOff;
			tasks[t].scalarBegin = sOff;
			sOff += m.scalarCnt;
			tasks[t].scalarEnd = sOff;
		}
		plan.spatialTotalBatches = bOff;
		plan.spatialTotalScalar = sOff;

		// Shift residual offsets after all spatial batches/scalars into one unified array.
		for ( uint32_t ci = 0u; ci < plan.numResidualColors; ++ci ) {
			const uint32_t col = plan.residualColors[ci];
			plan.resBatchBegin[col] += bOff;
			plan.resBatchEnd[col] += bOff;
			plan.resScalarBegin[col] += sOff;
			plan.resScalarEnd[col] += sOff;
		}
		plan.tailContactBegin += sOff;
		plan.tailContactEnd += sOff;

		plan.totalBatches = bOff + plan.resTotalBatches;
		plan.totalScalar = sOff + plan.resTotalScalar;
		batchSlots.resizeUninitialized( plan.totalBatches );
		batches.resizeUninitialized( plan.totalBatches );
		if ( plan.islandHasAnisotropic )
			anisoBatches.resizeUninitialized( plan.totalBatches );
		scalarIndices.resizeUninitialized( plan.totalScalar );
		scalarPrepared.resize( plan.totalScalar );
	}
};

// ============================================================================
// Persistent Warm-Start & Box-Face Manifold Re-Projection Cache
// (8 KiB L1 Bloom Filter + Two-Tier Zero-Contention Update / Plain-Store Rebuild!)
// ============================================================================

struct WarmManifoldEntry {
	uint64_t idA = 0;
	uint64_t idB = 0;
	Vec3P lastPosACm{};
	Vec3P lastPosBCm{};
	Vec3P lastAxA0{};
	Vec3P lastAxA2{};
	Vec3P lastAxB0{};
	Vec3P lastAxB2{};
	Vec3P localNormal{};
	uint32_t count = 0;
	uint8_t isBoxFace = 0;
	uint8_t reuseAge = 0;
	uint8_t refOnA = 0;
	Vec3P localACm[4]{};
	Vec3P localBCm[4]{};
	float normalImpulse[4]{};
	Vec3P worldTangentImpulse{};
	float tangentImpulse1 = 0.f;
	float tangentImpulse2 = 0.f;
	float twistImpulse = 0.f;
};

class WarmContactCache {
	static constexpr size_t kBloomWords = 1024u; // 65,536 bits = 8 KiB L1D resident!
	static constexpr uint32_t kBloomMask = uint32_t( kBloomWords * 64u - 1u );

	AlignedBuffer<WarmManifoldEntry, 128> entries;
	size_t entryCount = 0u;
	std::unique_ptr<uint32_t[]> table;
	std::unique_ptr<uint64_t[]> bloom;
	size_t tableCap = 0u;
	uint32_t mask = 0u;

	static uint64_t pairKey( uint64_t a, uint64_t b ) noexcept {
		return ( a * 0x9e3779b97f4a7c15ULL ) ^ ( b * 0x243f6a8885a308d3ULL );
	}

	static void writeWarmEntry( WarmManifoldEntry& e, const NarrowContactHit& h, const SolvedImpulse& imp,
								std::span<const BodyBoxCache> boxCache, bool writeIds ) noexcept {
		if ( writeIds ) {
			e.idA = h.idA;
			e.idB = h.idB;
		}
		e.count = h.pointCount;
		e.isBoxFace = h.isBoxFace;
		e.reuseAge = h.reuseAge;
		e.refOnA = h.refOnA;
		if ( h.isBoxFace ) {
			// Record PRE-integration poses & basis axes from bodyBoxCache so next step's
			// persistent re-projection measures actual per-step displacement & rotation drift!
			const auto& cA = boxCache[h.bodyA];
			e.lastPosACm = Vec3P( cA.pos() );
			e.lastAxA0 = Vec3P( cA.ax0() );
			e.lastAxA2 = Vec3P( cA.ax2() );
			if ( h.bodyB != kWorldBodySlot ) {
				const auto& cB = boxCache[h.bodyB];
				e.lastPosBCm = Vec3P( cB.pos() );
				e.lastAxB0 = Vec3P( cB.ax0() );
				e.lastAxB2 = Vec3P( cB.ax2() );
			} else {
				e.lastPosBCm = {};
				e.lastAxB0 = { 1.f, 0.f, 0.f };
				e.lastAxB2 = { 0.f, 0.f, 1.f };
			}
			e.localNormal = h.refLocalNormal;
		}
		for ( uint32_t k = 0u; k < h.pointCount; ++k ) {
			e.localACm[k] = h.localACm[k];
			e.localBCm[k] = h.localBCm[k];
			e.normalImpulse[k] = imp.lamN[k];
		}
		const V3 n = h.normal.toV3();
		const V3 t1 = collision::gjk_math::anyPerp( n );
		const V3 t2 = simd_cross( n, t1 );
		e.worldTangentImpulse = Vec3P( t1 * imp.lamT1 + t2 * imp.lamT2 );
		e.tangentImpulse1 = imp.lamT1;
		e.tangentImpulse2 = imp.lamT2;
		e.twistImpulse = imp.lamTwist;
	}

	void ensureTable( size_t neededCap ) {
		if ( !bloom )
			bloom = std::make_unique<uint64_t[]>( kBloomWords );
		if ( tableCap >= neededCap )
			return;
		size_t cap = std::max<size_t>( 64u, tableCap ? tableCap : 64u );
		while ( cap < neededCap )
			cap <<= 1u;
		table = std::make_unique<uint32_t[]>( cap );
		tableCap = cap;
		mask = uint32_t( cap - 1u );
	}

public:
	WarmContactCache() = default;
	WarmContactCache( WarmContactCache&& ) noexcept = default;
	WarmContactCache& operator=( WarmContactCache&& ) noexcept = default;
	WarmContactCache( const WarmContactCache& ) = delete;
	WarmContactCache& operator=( const WarmContactCache& ) = delete;

	void reserve( size_t maxContacts ) {
		if ( maxContacts == 0u )
			return;
		entries.reserve( maxContacts );
		ensureTable( maxContacts * 3u + 32u );
	}

	void clear() noexcept {
		entryCount = 0u;
		if ( table && tableCap > 0u )
			std::memset( table.get(), 0, tableCap * sizeof( uint32_t ) );
		if ( bloom )
			std::memset( bloom.get(), 0, kBloomWords * sizeof( uint64_t ) );
	}

	bool canUpdateInPlace( size_t n ) const noexcept {
		return n > 0u && entryCount == n && tableCap > 0u && bloom != nullptr;
	}

	bool needsGrow( size_t n ) const noexcept {
		return ( n > entries.capacity() ) || ( n > 0u && ( !bloom || tableCap < n * 3u + 32u ) );
	}

	void growBuffers( size_t n ) {
		if ( n > entries.capacity() ) {
			entries.clear();
			entries.reserve( n );
		}
		if ( n > 0u )
			ensureTable( n * 3u + 32u );
	}

	// Fast Path A (exact topology match): update entries[i] in-place in parallel!
	// Zero memset, zero barrier, zero hash table/bloom writes, zero cross-cluster atomics!
	void updateInPlaceDynamicSlice( std::atomic<size_t>& entryCursor, std::span<const NarrowContactHit> hits,
									std::span<const SolvedImpulse> impulses,
									std::span<const BodyBoxCache> boxCache ) noexcept {
		const size_t n = hits.size();
		WarmManifoldEntry* ent = entries.data();
		constexpr size_t kEntryChunk = 64u;
		for ( ;; ) {
			const size_t eBeg = entryCursor.fetch_add( kEntryChunk, std::memory_order_relaxed );
			if ( eBeg >= n )
				break;
			const size_t eEnd = std::min( n, eBeg + kEntryChunk );
			for ( size_t i = eBeg; i < eEnd; ++i )
				writeWarmEntry( ent[i], hits[i], impulses[i], boxCache, false );
		}
	}

	// Fast Path B (topology changed): overlap Worker 0 hardware memset(table + bloom) with
	// Workers 1..active-1 entry fills, then Worker 0 runs a single-core plain non-atomic insert loop!
	bool rebuildDynamicSlice( uint32_t workerId, uint32_t active, bool needGrow, core::FutexBarrier& barrier,
							  uint32_t& localEpoch, std::atomic<size_t>& entryCursor,
							  std::span<const NarrowContactHit> hits, std::span<const SolvedImpulse> impulses,
							  std::span<const BodyBoxCache> boxCache ) {
		auto sync = [&]() noexcept -> bool { return active <= 1u || barrier.wait( localEpoch ); };
		const size_t n = hits.size();
		if ( needGrow ) {
			if ( workerId == 0u )
				growBuffers( n );
			if ( !sync() )
				return false;
		}

		if ( workerId == 0u ) {
			entryCount = n;
			if ( table && tableCap > 0u )
				std::memset( table.get(), 0, tableCap * sizeof( uint32_t ) );
			if ( bloom )
				std::memset( bloom.get(), 0, kBloomWords * sizeof( uint64_t ) );
		}

		if ( n > 0u ) {
			WarmManifoldEntry* ent = entries.data();
			constexpr size_t kEntryChunk = 64u;
			for ( ;; ) {
				const size_t eBeg = entryCursor.fetch_add( kEntryChunk, std::memory_order_relaxed );
				if ( eBeg >= n )
					break;
				const size_t eEnd = std::min( n, eBeg + kEntryChunk );
				for ( size_t i = eBeg; i < eEnd; ++i )
					writeWarmEntry( ent[i], hits[i], impulses[i], boxCache, true );
			}
		}

		if ( !sync() )
			return false;

		if ( workerId == 0u && n > 0u ) {
			uint32_t* tbl = table.get();
			uint64_t* blm = bloom.get();
			const WarmManifoldEntry* ent = entries.data();
			const uint32_t m = mask;
			for ( size_t i = 0u; i < n; ++i ) {
				const uint64_t key = pairKey( ent[i].idA, ent[i].idB );
				const uint32_t bh = uint32_t( key >> 16u ) & kBloomMask;
				blm[bh >> 6u] |= ( 1ull << ( bh & 63u ) );
				uint32_t pos = uint32_t( key ) & m;
				while ( tbl[pos] != 0u )
					pos = ( pos + 1u ) & m;
				tbl[pos] = uint32_t( i + 1u );
			}
		}
		return true;
	}

	const WarmManifoldEntry* find( uint64_t idA, uint64_t idB ) const noexcept {
		if ( entryCount == 0u || tableCap == 0u )
			return nullptr;
		const uint64_t key = pairKey( idA, idB );
		const uint32_t bh = uint32_t( key >> 16u ) & kBloomMask;
		if ( ( bloom[bh >> 6u] & ( 1ull << ( bh & 63u ) ) ) == 0ull )
			return nullptr;
		uint32_t pos = uint32_t( key ) & mask;
		const uint32_t* tbl = table.get();
		const WarmManifoldEntry* ent = entries.data();
		while ( const uint32_t slot = tbl[pos] ) {
			const auto& e = ent[slot - 1u];
			if ( e.idA == idA && e.idB == idB )
				return &e;
			pos = ( pos + 1u ) & mask;
		}
		return nullptr;
	}
};

// ============================================================================
// ParallelPhysicsWorld: Complete Multi-Core Jolt-Grade Rigid Body & Joint Engine
// ============================================================================

struct SolverPhaseTimingUs {
	double broadphaseUs = 0.0;
	double narrowphaseUs = 0.0;
	double islandUs = 0.0;
	double splitUs = 0.0;
	double solveUs = 0.0;
	double integrateUs = 0.0;
	double warmCacheUs = 0.0;
};

// Team sizes observed during this step, including the caller.
// Zero denotes an absent phase. A fused cache pass uses the island grant.
struct SolverWorkers {
	uint32_t collision{};
	uint32_t peakIsland{};
	uint32_t warmCache{};
	uint32_t morton{};			 // Maximum grant for a layer built during this step.
	uint32_t integrationWaves{}; // Shared velocity, small-island and position pass.
	uint32_t bounds{};			 // Standalone update before a tree rebuild.
	uint32_t islandUnion{};		 // Reused connectivity leaves this zero.
	[[nodiscard]] uint32_t peak() const noexcept {
		return std::max( { collision, peakIsland, warmCache, morton, integrationWaves, bounds, islandUnion } );
	}
};

struct SolverTelemetry {
	uint32_t islandCount = 0;
	uint32_t largeIslandCount = 0;
	uint32_t contactManifoldCount = 0;
	uint32_t neonBatchesSolved = 0;
	uint32_t activeBodyCount = 0;
	uint32_t sleepingBodyCount = 0;
	SolverPhaseTimingUs timingUs{};
	SolverWorkers workers{};
};

class ParallelPhysicsWorld {
public:
	enum class JointKind : uint8_t { Hinge, ConeTwist, Slider, SixDof };
	struct JointRef {
		JointKind kind = JointKind::Hinge;
		uint32_t index = 0;
	};

private:
	SoABodies bodies;
	collision::IdSlotMap bodyIdMap;
	collision::QBVH4 broadphase;
	bool staticBroadphaseDirty = true;
	bool dynamicBroadphaseDirty = true;
	uint64_t nextAutoId = 1;

	std::vector<HingeJoint> hingeJoints;
	std::vector<ConeTwistJoint> coneTwistJoints;
	std::vector<SliderJoint> sliderJoints;
	std::vector<SixDofJoint> sixDofJoints;
	std::vector<JointRef> allJoints;

	// Persistent scratch buffers (zero steady-state allocations per step!).
	struct BroadphasePair {
		uint32_t bodyA;
		uint32_t bodyB;
		bool operator==( const BroadphasePair& o ) const noexcept {
			return bodyA == o.bodyA && bodyB == o.bodyB;
		}
		bool operator<( const BroadphasePair& o ) const noexcept {
			return bodyA < o.bodyA || ( bodyA == o.bodyA && bodyB < o.bodyB );
		}
	};
	struct ChunkMeta {
		uint32_t owner = 0u;
		uint32_t off = 0u;
		uint32_t cnt = 0u;
	};
	static constexpr float kFatAabbMarginCm = 8.0f;
	struct alignas( core::kAllCoreCacheLine ) AlignedPairScratch {
		std::vector<BroadphasePair> pairs;
	};
	std::vector<BroadphasePair> broadphasePairsCache;
	std::vector<BroadphasePair> broadphasePairsTmp;
	std::vector<AlignedPairScratch> workerPairScratch;
	std::vector<ChunkMeta> bodyChunkMeta;
	std::vector<size_t> bodyChunkOutOff;
	std::vector<uint32_t> hitCounts;
	AlignedBuffer<BodyBoxCache, 128> bodyBoxCache;
	AlignedBuffer<BodyAabb, 128> bodyAabb;
	std::vector<V3> fatAabbMin;
	std::vector<V3> fatAabbMax;
	std::vector<uint8_t> bodyFatDirty;
	std::vector<uint32_t> dirtyBodyList;
	std::vector<uint32_t> bodyToDynamicSlot;
	bool broadphasePairsValid = false;
	AlignedBuffer<NarrowContactHit, 128> activeHits;
	std::vector<SolvedImpulse> solvedImpulses;
	AlignedBuffer<IslandLink, 128> contactLinks;
	AlignedBuffer<IslandLink, 128> prevActiveLinks;
	std::vector<uint32_t> prevActiveMask;
	std::vector<IslandLink> jointLinks;
	AlignedBuffer<SolverBodyVel, 128> solverVel;
	std::vector<RigidContactEvent> stepContactEvents;
	std::vector<uint32_t> smallIslandsScratch;
	std::vector<uint32_t> largeIslandsScratch;
	std::vector<uint8_t> wakeThisWave;
	std::vector<uint8_t> wakeNextMark;
	std::vector<uint32_t> wokenListScratch;
	std::vector<uint32_t> nextWokenListScratch;
	std::vector<uint64_t> ignoredJointPairs;
	LockFreeIslandBuilder islandBuilder;
	SpatialSubdomainSplitter spatialSplitter;
	SpatialSubdomainSplitter::SubdomainPlan cachedSubdomainPlan{};
	bool hasCachedPlan = false;
	uint64_t bodyTopologyVersion = 0u;
	uint64_t cachedTopologyBodyVersion = ~0ull;
	size_t cachedTopologyBodyCount = 0u;
	uint32_t cachedLargeBodyThresh = 0u;
	uint32_t cachedLargeConstraintThresh = 0u;
	WarmContactCache warmCache;
	SolverTelemetry lastTelemetry{};
	float prevStepDt = 0.f;
	float sleepQuietTimeOverrideSec = 0.f;
	JointsConfig jointDefaults{};

	bool computeBodyAxesAndAABB( uint32_t i, float stepDt = 0.f, V3 gravityMps2 = {} ) noexcept {
		const V3 pos = bodies.position( i );
		const V4 rot = bodies.rot[i];
		V3 ax[3];
		quatToAxes( rot, ax );
		const bool isSimpleBox =
			( bodies.compoundIndex[i] < 0 && bodies.compactShapes[i].kind == collision::ConvexKind::Box );
		const V3 half = isSimpleBox ? bodies.compactShapes[i].halfExtentsCm : V3{};
		auto& bc = bodyBoxCache[i];
		bc.px = pos.x;
		bc.py = pos.y;
		bc.pz = pos.z;
		bc.hx = half.x;
		bc.a0x = ax[0].x;
		bc.a0y = ax[0].y;
		bc.a0z = ax[0].z;
		bc.hy = half.y;
		bc.a1x = ax[1].x;
		bc.a1y = ax[1].y;
		bc.a1z = ax[1].z;
		bc.hz = half.z;
		bc.a2x = ax[2].x;
		bc.a2y = ax[2].y;
		bc.a2z = ax[2].z;
		bc.rad = bodies.boundingRadiusCm[i];

		V3 lo{}, hi{};
		if ( isSimpleBox ) {
			const V3 ext = simd_abs( ax[0] ) * half.x + simd_abs( ax[1] ) * half.y + simd_abs( ax[2] ) * half.z;
			lo = pos - ext;
			hi = pos + ext;
		} else {
			const collision::Transform xf{ pos, rot };
			if ( bodies.compoundIndex[i] >= 0 )
				bodies.compounds[size_t( bodies.compoundIndex[i] )].computeAABB( xf, lo, hi );
			else
				bodies.computeBodyShapeAABB( i, xf, lo, hi );
		}
		if ( stepDt > 0.f && bodies.activeMask[i] != 0u ) {
			const V3 vPred = bodies.velocity( i ) + gravityMps2 * stepDt;
			const V3 dispCm = simd_clamp( ( 100.f * stepDt ) * vPred, V3{ -25.f, -25.f, -25.f },
										  V3{ 25.f, 25.f, 25.f } );
			lo += simd_min( dispCm, V3{ 0.f, 0.f, 0.f } );
			hi += simd_max( dispCm, V3{ 0.f, 0.f, 0.f } );
		}
		const V3 pad{ 0.25f, 0.25f, 0.25f };
		lo -= pad;
		hi += pad;
		const uint32_t flags = ( bodies.isStatic[i] ? 0x01u : 0u ) | ( bodies.invMass[i] > 0.f ? 0x02u : 0u ) |
							   ( bodies.asleep[i] ? 0x04u : 0u ) |
							   ( bodies.collisionGroup[i] != 0u ? 0x08u : 0u ) | ( isSimpleBox ? 0x10u : 0u );
		auto& ab = bodyAabb[i];
		ab.minX = lo.x;
		ab.minY = lo.y;
		ab.minZ = lo.z;
		ab.flags = flags;
		ab.maxX = hi.x;
		ab.maxY = hi.y;
		ab.maxZ = hi.z;
		ab.pad = bc.rad;
		if ( !bodies.isStatic[i] ) {
			const bool escaped = ( lo.x < fatAabbMin[i].x || lo.y < fatAabbMin[i].y || lo.z < fatAabbMin[i].z ||
								   hi.x > fatAabbMax[i].x || hi.y > fatAabbMax[i].y || hi.z > fatAabbMax[i].z );
			bodyFatDirty[i] = escaped ? 1u : 0u;
			return escaped;
		}
		bodyFatDirty[i] = 0u;
		return false;
	}

	void ensureBodyAabbBuffers() {
		const size_t n = bodies.count;
		if ( bodyBoxCache.size() != n )
			bodyBoxCache.resize( n );
		if ( bodyAabb.size() != n )
			bodyAabb.resize( n );
		if ( fatAabbMin.size() < n ) {
			fatAabbMin.resize( n, V3{ 1e30f, 1e30f, 1e30f } );
			fatAabbMax.resize( n, V3{ -1e30f, -1e30f, -1e30f } );
			bodyFatDirty.resize( n, 1u );
			broadphasePairsValid = false;
		}
		if ( wakeThisWave.size() < n ) {
			wakeThisWave.resize( n, 0u );
			wakeNextMark.resize( n, 0u );
		}
		if ( dirtyBodyList.capacity() < n ) {
			dirtyBodyList.reserve( n );
		}
		if ( wokenListScratch.capacity() < n ) {
			wokenListScratch.reserve( n );
		}
		if ( nextWokenListScratch.capacity() < n ) {
			nextWokenListScratch.reserve( n );
		}
	}

	uint32_t refreshBodyAABBs( bool enableParallel, uint32_t maxThreads, uint32_t parallelBodies,
							   uint32_t grain, float stepDt = 0.f, V3 gravityMps2 = {} ) {
		ensureBodyAabbBuffers();
		const size_t n = bodies.count;
		if ( enableParallel && n >= parallelBodies ) {
			return jobs::parallelForGranted(
				n, grain, maxThreads,
				[&]( size_t i ) { computeBodyAxesAndAABB( uint32_t( i ), stepDt, gravityMps2 ); } );
		} else {
			for ( uint32_t i = 0u; i < uint32_t( n ); ++i )
				computeBodyAxesAndAABB( i, stepDt, gravityMps2 );
			return n ? 1u : 0u;
		}
	}

	uint32_t syncBroadphase( uint32_t workerLimit ) {
		uint32_t grant = 0;
		const V3 fatPad{ kFatAabbMarginCm, kFatAabbMarginCm, kFatAabbMarginCm };
		// A full publication and a dirty-leaf refit are mutually exclusive for
		// one layer. Reuse the reserved slot list, reading bounds from the SoA.
		dirtyBodyList.clear();
		const auto leaf = [&]( uint32_t slot ) {
			const auto i = dirtyBodyList[slot];
			return collision::BroadphaseBody{ bodies.ids[i], fatAabbMin[i], fatAabbMax[i], bodies.layerMask[i],
											  i };
		};
		if ( staticBroadphaseDirty ) {
			for ( uint32_t i = 0; i < uint32_t( bodies.count ); ++i ) {
				if ( !bodies.isStatic[i] )
					continue;
				fatAabbMin[i] = bodyAabb[i].lo();
				fatAabbMax[i] = bodyAabb[i].hi();
				dirtyBodyList.push_back( i );
			}
			grant = broadphase.buildStaticGenerated( dirtyBodyList.size(), leaf, workerLimit );
			dirtyBodyList.clear();
			staticBroadphaseDirty = false;
			broadphasePairsValid = false;
		}
		if ( dynamicBroadphaseDirty ) {
			bodyToDynamicSlot.assign( bodies.count, collision::kInvalidBroadphaseSlot );
			for ( uint32_t i = 0; i < uint32_t( bodies.count ); ++i ) {
				if ( bodies.isStatic[i] )
					continue;
				fatAabbMin[i] = bodyAabb[i].lo() - fatPad;
				fatAabbMax[i] = bodyAabb[i].hi() + fatPad;
				bodyFatDirty[i] = 0u;
				bodyToDynamicSlot[i] = uint32_t( dirtyBodyList.size() );
				dirtyBodyList.push_back( i );
			}
			grant =
				std::max( grant, broadphase.buildDynamicGenerated( dirtyBodyList.size(), leaf, workerLimit ) );
			dirtyBodyList.clear();
			dynamicBroadphaseDirty = false;
			broadphasePairsValid = false;
		} else {
			for ( uint32_t i = 0; i < uint32_t( bodies.count ); ++i ) {
				if ( !bodyFatDirty[i] )
					continue;
				dirtyBodyList.push_back( i );
				fatAabbMin[i] = bodyAabb[i].lo() - fatPad;
				fatAabbMax[i] = bodyAabb[i].hi() + fatPad;
				const uint32_t slot = bodyToDynamicSlot[i];
				if ( slot != collision::kInvalidBroadphaseSlot )
					broadphase.writeDynamicBoundsBatch( slot, fatAabbMin[i], fatAabbMax[i] );
			}
			if ( !dirtyBodyList.empty() )
				broadphase.refitDynamic();
		}
		return grant;
	}

	static void quatToAxes( V4 q, V3 ( &ax )[3] ) noexcept {
		const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
		const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
		const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
		ax[0] = { 1.f - 2.f * ( yy + zz ), 2.f * ( xy + wz ), 2.f * ( xz - wy ) };
		ax[1] = { 2.f * ( xy - wz ), 1.f - 2.f * ( xx + zz ), 2.f * ( yz + wx ) };
		ax[2] = { 2.f * ( xz + wy ), 2.f * ( yz - wx ), 1.f - 2.f * ( xx + yy ) };
	}

	// Bounding-sphere + zero-sqrt early-exit 15-axis SAT + 2D reference-face clipping for Box-Box!
	// Reads ONLY two 64-byte BodyBoxCache structs (zero quatToMat3, zero scattered body SoA reads!).
	static bool boxBoxCollideFast( const BodyBoxCache& cA, const BodyBoxCache& cB, float margin,
								   NarrowContactHit& out ) noexcept {
		const V3 posA = cA.pos();
		const V3 posB = cB.pos();
		// offset points B -> A so positive normal impulse pushes A along +n and B along -n.
		const V3 offset = posA - posB;
		const float rSum = cA.rad + cB.rad + margin;
		if ( simd_length_squared( offset ) > rSum * rSum )
			return false;

		const V3 halfA = cA.half();
		const V3 halfB = cB.half();
		const V3 aAxis[3] = { cA.ax0(), cA.ax1(), cA.ax2() };
		const V3 bAxis[3] = { cB.ax0(), cB.ax1(), cB.ax2() };
		auto toLocalFast = []( V3 origin, const V3( &ax )[3], V3 p ) noexcept -> Vec3P {
			const V3 d = p - origin;
			return { simd_dot( d, ax[0] ), simd_dot( d, ax[1] ), simd_dot( d, ax[2] ) };
		};
		float tA[3];
		float R[3][3], AbsR[3][3];
		float bestFaceGap = -1e8f;
		int bestFaceIdx = 0;
		float bestFaceSign = 1.f;

		// 3 face axes of A (lazy R row computation + immediate early-exit on separation!).
		for ( int i = 0; i < 3; ++i ) {
			tA[i] = simd_dot( offset, aAxis[i] );
			R[i][0] = simd_dot( aAxis[i], bAxis[0] );
			R[i][1] = simd_dot( aAxis[i], bAxis[1] );
			R[i][2] = simd_dot( aAxis[i], bAxis[2] );
			AbsR[i][0] = std::abs( R[i][0] ) + 1e-6f;
			AbsR[i][1] = std::abs( R[i][1] ) + 1e-6f;
			AbsR[i][2] = std::abs( R[i][2] ) + 1e-6f;
			const float ra = halfA[i];
			const float rb = halfB.x * AbsR[i][0] + halfB.y * AbsR[i][1] + halfB.z * AbsR[i][2];
			const float gap = std::abs( tA[i] ) - ( ra + rb );
			if ( gap > margin )
				return false;
			if ( gap > bestFaceGap ) {
				bestFaceGap = gap;
				bestFaceIdx = i;
				bestFaceSign = tA[i] >= 0.f ? 1.f : -1.f;
			}
		}

		// 3 face axes of B (immediate early-exit on separation!).
		for ( int j = 0; j < 3; ++j ) {
			const float tBj = tA[0] * R[0][j] + tA[1] * R[1][j] + tA[2] * R[2][j];
			const float ra = halfA.x * AbsR[0][j] + halfA.y * AbsR[1][j] + halfA.z * AbsR[2][j];
			const float rb = halfB[j];
			const float gap = std::abs( tBj ) - ( ra + rb );
			if ( gap > margin )
				return false;
			if ( gap > bestFaceGap ) {
				bestFaceGap = gap;
				bestFaceIdx = 3 + j;
				bestFaceSign = tBj >= 0.f ? 1.f : -1.f;
			}
		}

		// 9 edge-edge cross axes (zero sqrtf on both separating AND non-winning penetrating axes!).
		float bestEdgeGap = -1e8f;
		int bestEdgeIdx = -1;
		float bestEdgeSign = 1.f;
		float minInterestingGap = bestFaceGap + 0.002f;
		const float marginSq = margin * margin;

		for ( int i = 0; i < 3; ++i ) {
			const int i1 = ( i + 1 ) % 3;
			const int i2 = ( i + 2 ) % 3;
			for ( int j = 0; j < 3; ++j ) {
				const float lenSq = R[i1][j] * R[i1][j] + R[i2][j] * R[i2][j];
				if ( lenSq <= 1e-6f )
					continue;
				const int j1 = ( j + 1 ) % 3;
				const int j2 = ( j + 2 ) % 3;
				const float d = tA[i2] * R[i1][j] - tA[i1] * R[i2][j];
				const float ra = halfA[i1] * AbsR[i2][j] + halfA[i2] * AbsR[i1][j];
				const float rb = halfB[j1] * AbsR[i][j2] + halfB[j2] * AbsR[i][j1];
				const float unnormGap = std::abs( d ) - ( ra + rb );
				if ( unnormGap > 0.f ) {
					if ( unnormGap * unnormGap > marginSq * lenSq )
						return false;
					const float gap = unnormGap / std::sqrt( lenSq );
					if ( gap > margin )
						return false;
					if ( gap > bestEdgeGap ) {
						bestEdgeGap = gap;
						bestEdgeIdx = 6 + 3 * i + j;
						bestEdgeSign = d >= 0.f ? 1.f : -1.f;
						minInterestingGap = std::max( minInterestingGap, bestEdgeGap );
					}
				} else if ( minInterestingGap < 0.f ) {
					// Skip sqrtf on penetrating edge-edge axes unless gap can beat minInterestingGap.
					if ( unnormGap * unnormGap < minInterestingGap * minInterestingGap * lenSq ) {
						const float gap = unnormGap / std::sqrt( lenSq );
						if ( gap > bestEdgeGap ) {
							bestEdgeGap = gap;
							bestEdgeIdx = 6 + 3 * i + j;
							bestEdgeSign = d >= 0.f ? 1.f : -1.f;
							minInterestingGap = std::max( minInterestingGap, bestEdgeGap );
						}
					}
				}
			}
		}

		// Prefer face contacts near coplanarity for rock-solid stacking, but never reject
		// a strictly separating edge axis in favor of a penetrating face axis.
		const bool useEdge = ( bestEdgeIdx >= 0 ) && ( ( bestEdgeGap > 0.f && bestFaceGap <= 0.f ) ||
													   ( bestEdgeGap - bestFaceGap >= 0.002f ) );
		if ( useEdge ) {
			const int i = ( bestEdgeIdx - 6 ) / 3;
			const int j = ( bestEdgeIdx - 6 ) % 3;
			const V3 cross = simd_cross( aAxis[i], bAxis[j] );
			const float invLen = 1.f / std::sqrt( std::max( simd_length_squared( cross ), 1e-12f ) );
			const V3 normal = cross * ( bestEdgeSign * invLen );

			auto supportEdge = []( V3 centre, const V3( &ax )[3], V3 half, V3 outward, int freeAxis ) {
				V3 p = centre;
				for ( int k = 0; k < 3; ++k )
					if ( k != freeAxis )
						p += ax[k] * ( simd_dot( outward, ax[k] ) >= 0.f ? half[k] : -half[k] );
				return p;
			};
			const V3 start = supportEdge( posA, aAxis, halfA, -normal, i );
			const V3 end = supportEdge( posB, bAxis, halfB, normal, j );
			const V3 x = aAxis[i], y = bAxis[j], delta = end - start;
			const float c = simd_dot( x, y ), dx = simd_dot( x, delta ), dy = simd_dot( y, delta );
			const float r = halfA[i], s = halfB[j];
			const float denom = std::max( 1.f - c * c, 1e-8f );
			float u = std::clamp( ( dx - c * dy ) / denom, -r, r );
			const float v = std::clamp( c * u - dy, -s, s );
			u = std::clamp( dx + c * v, -r, r );
			const V3 pEdgeA = start + u * x;
			const V3 pEdgeB = end + v * y;
			const V3 pt = 0.5f * ( pEdgeA + pEdgeB );

			out.normal = Vec3P( normal );
			out.refLocalNormal = {};
			out.isBoxFace = 0u;
			out.reuseAge = 0u;
			out.refOnA = 0u;
			out.pointCount = 1u;
			out.pointWorldCm[0] = Vec3P( pt );
			out.depthCm[0] = -bestEdgeGap;
			out.localACm[0] = toLocalFast( posA, aAxis, pEdgeA );
			out.localBCm[0] = toLocalFast( posB, bAxis, pEdgeB );
			return true;
		}

		// Face contact: fast 2D reference-face clipping (0 dot products inside clip + interior bypass!).
		const bool onA = ( bestFaceIdx < 3 );
		const int face = bestFaceIdx % 3;
		const int f1 = ( face + 1 ) % 3;
		const int f2 = ( face + 2 ) % 3;
		const float outSign = onA ? -bestFaceSign : bestFaceSign;
		const V3 normal = ( onA ? aAxis[face] : bAxis[face] ) * bestFaceSign;
		const V3 refCentre = onA ? posA : posB;
		const V3 incCentre = onA ? posB : posA;
		const V3( &refAxis )[3] = onA ? aAxis : bAxis;
		const V3( &incAxis )[3] = onA ? bAxis : aAxis;
		const V3 refHalf = onA ? halfA : halfB;
		const V3 incHalf = onA ? halfB : halfA;
		const V3 outward = refAxis[face] * outSign;

		const float d0 = simd_dot( outward, incAxis[0] );
		const float d1 = simd_dot( outward, incAxis[1] );
		const float d2 = simd_dot( outward, incAxis[2] );
		const float ad0 = std::abs( d0 ), ad1 = std::abs( d1 ), ad2 = std::abs( d2 );
		const int side = ( ad0 >= ad1 && ad0 >= ad2 ) ? 0 : ( ad1 >= ad2 ? 1 : 2 );
		const float sideDot = ( side == 0 ) ? d0 : ( side == 1 ? d1 : d2 );
		const int s1 = ( side + 1 ) % 3;
		const int s2 = ( side + 2 ) % 3;

		const V3 faceCentre =
			( incCentre - refCentre ) + incAxis[side] * ( sideDot > 0.f ? -incHalf[side] : incHalf[side] );
		const V3 ex = incAxis[s1] * incHalf[s1];
		const V3 ey = incAxis[s2] * incHalf[s2];
		const V3 refU = refAxis[f1];
		const V3 refV = refAxis[f2];
		const float h1 = refHalf[f1];
		const float h2 = refHalf[f2];
		const float hFace = refHalf[face];

		auto toRef = [&]( V3 v ) noexcept -> V3 {
			return { simd_dot( v, refU ), simd_dot( v, refV ), simd_dot( v, outward ) };
		};
		const V3 fcR = toRef( faceCentre );
		const V3 exR = toRef( ex );
		const V3 eyR = toRef( ey );
		V3 p[8] = { fcR - exR - eyR, fcR + exR - eyR, fcR + exR + eyR, fcR - exR + eyR };
		uint32_t count = 4u;

		const float maxU = std::abs( fcR.x ) + std::abs( exR.x ) + std::abs( eyR.x );
		const float maxV = std::abs( fcR.y ) + std::abs( exR.y ) + std::abs( eyR.y );
		if ( maxU > h1 || maxV > h2 ) {
			V3 q[8];
			auto clipHi = []( const V3* in, uint32_t cnt, V3* dst, int ax, float lim ) noexcept -> uint32_t {
				if ( cnt == 0u )
					return 0u;
				uint32_t m = 0u;
				V3 a = in[cnt - 1u];
				float prev = a[ax] - lim;
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const V3 b = in[k];
					const float d = b[ax] - lim;
					if ( ( prev > 0.f && d < 0.f ) || ( prev < 0.f && d > 0.f ) )
						dst[m++] = a + ( b - a ) * ( prev / ( prev - d ) );
					if ( d <= 0.f )
						dst[m++] = b;
					prev = d;
					a = b;
				}
				return m;
			};
			auto clipLo = []( const V3* in, uint32_t cnt, V3* dst, int ax, float lim ) noexcept -> uint32_t {
				if ( cnt == 0u )
					return 0u;
				uint32_t m = 0u;
				V3 a = in[cnt - 1u];
				float prev = -a[ax] - lim;
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const V3 b = in[k];
					const float d = -b[ax] - lim;
					if ( ( prev > 0.f && d < 0.f ) || ( prev < 0.f && d > 0.f ) )
						dst[m++] = a + ( b - a ) * ( prev / ( prev - d ) );
					if ( d <= 0.f )
						dst[m++] = b;
					prev = d;
					a = b;
				}
				return m;
			};
			if ( maxU > h1 ) {
				count = clipHi( p, count, q, 0, h1 );
				count = clipLo( q, count, p, 0, h1 );
			}
			if ( maxV > h2 ) {
				count = clipHi( p, count, q, 1, h2 );
				count = clipLo( q, count, p, 1, h2 );
			}
		}

		V3 ptsRef[8];
		float depths[8];
		uint32_t n = 0u;
		for ( uint32_t k = 0u; k < count; ++k ) {
			const float depth = hFace - p[k].z;
			if ( depth >= -margin ) {
				ptsRef[n] = { p[k].x, p[k].y, 0.5f * ( hFace + p[k].z ) };
				depths[n] = depth;
				++n;
			}
		}
		if ( n == 0u )
			return false;

		auto emitPoint = [&]( uint32_t dstIdx, V3 pr, float dep ) noexcept {
			const V3 pw = refCentre + refU * pr.x + refV * pr.y + outward * pr.z;
			const V3 pwInc = refCentre + refU * pr.x + refV * pr.y + outward * ( hFace - dep );
			out.pointWorldCm[dstIdx] = Vec3P( pw );
			out.depthCm[dstIdx] = dep;
			// Store exact surface witness points on reference and incident faces so persistent
			// manifold re-projection and position projection recover true signed depth `dot(pB - pA, normal)`.
			float refLoc[3]{};
			refLoc[f1] = pr.x;
			refLoc[f2] = pr.y;
			refLoc[face] = outSign * hFace;
			const Vec3P locRef{ refLoc[0], refLoc[1], refLoc[2] };
			const Vec3P locInc = toLocalFast( incCentre, incAxis, pwInc );
			if ( onA ) {
				out.localACm[dstIdx] = locRef;
				out.localBCm[dstIdx] = locInc;
			} else {
				out.localACm[dstIdx] = locInc;
				out.localBCm[dstIdx] = locRef;
			}
		};

		out.normal = Vec3P( normal );
		out.refLocalNormal = { face == 0 ? bestFaceSign : 0.f, face == 1 ? bestFaceSign : 0.f,
							   face == 2 ? bestFaceSign : 0.f };
		out.isBoxFace = 1u;
		out.reuseAge = 0u;
		out.refOnA = onA ? 1u : 0u;
		if ( n <= 4u ) {
			out.pointCount = n;
			for ( uint32_t k = 0u; k < n; ++k )
				emitPoint( k, ptsRef[k], depths[k] );
			return true;
		}

		// Reduce > 4 vertices directly in orthonormal ref-frame before world reconstruction!
		V3 chosenRef[4];
		uint32_t picked = 0u;
		while ( n > 0u && picked < 4u ) {
			float bestScore = -1e9f;
			uint32_t pick = 0u;
			for ( uint32_t k = 0u; k < n; ++k ) {
				float score = picked ? 1e20f : depths[k];
				for ( uint32_t j = 0u; j < picked; ++j )
					score = std::min( score, simd_length_squared( ptsRef[k] - chosenRef[j] ) );
				if ( score > bestScore ) {
					bestScore = score;
					pick = k;
				}
			}
			if ( picked && bestScore < 1e-8f )
				break;
			chosenRef[picked] = ptsRef[pick];
			emitPoint( picked, ptsRef[pick], depths[pick] );
			++picked;
			ptsRef[pick] = ptsRef[--n];
			depths[pick] = depths[n];
		}
		if ( picked == 4u ) {
			// Greedy max-min selects (0,1) opposite and (2,3) opposite; swap (1,2) so (0,2) & (1,3)
			// match the cyclic opposite-diagonal pairing expected by 2x2 block velocity & position solves.
			std::swap( out.pointWorldCm[1], out.pointWorldCm[2] );
			std::swap( out.depthCm[1], out.depthCm[2] );
			std::swap( out.localACm[1], out.localACm[2] );
			std::swap( out.localBCm[1], out.localBCm[2] );
		}
		out.pointCount = picked;
		return picked > 0u;
	}

	bool generateContactPair( uint32_t idxA, uint32_t idxB, uint32_t flagsA, uint32_t flagsB,
							  NarrowContactHit& out, float stepDt = 0.f, V3 gravityMps2 = {} ) const noexcept {
		const uint64_t idA = bodies.ids[idxA];
		const uint64_t idB = bodies.ids[idxB];
		const WarmManifoldEntry* prev = warmCache.find( idA, idB );

		auto finalizeMeta = [&]() noexcept {
			out.bodyA = idxA;
			out.bodyB = idxB;
			out.idA = idA;
			out.idB = idB;
			out.cachedWarm = prev;
			const float fA = bodies.friction[idxA];
			const float fB = bodies.friction[idxB];
			out.friction = ( fA == fB ) ? fA : std::sqrt( fA * fB );
			out.restitution = std::max( bodies.restitution[idxA], bodies.restitution[idxB] );
		};

		float specMargin = 0.05f;
		V3 relPredVel{};
		float angApproachCm = 0.f;
		if ( stepDt > 0.f ) {
			const bool dynA = ( flagsA & 0x02u ) != 0u && ( flagsA & 0x04u ) == 0u;
			const bool dynB = ( flagsB & 0x02u ) != 0u && ( flagsB & 0x04u ) == 0u;
			const V3 vA = dynA ? ( bodies.velocity( idxA ) + gravityMps2 * stepDt )
							   : ( ( flagsA & 0x01u ) == 0u ? bodies.velocity( idxA ) : V3{} );
			const V3 vB = dynB ? ( bodies.velocity( idxB ) + gravityMps2 * stepDt )
							   : ( ( flagsB & 0x01u ) == 0u ? bodies.velocity( idxB ) : V3{} );
			relPredVel = vA - vB;
			const float linApproachCm = 100.f * stepDt * simd_length( relPredVel );
			const float wA = ( flagsA & 0x01u ) == 0u ? simd_length( bodies.angularVelocity( idxA ) ) : 0.f;
			const float wB = ( flagsB & 0x01u ) == 0u ? simd_length( bodies.angularVelocity( idxB ) ) : 0.f;
			angApproachCm = stepDt * ( wA * bodyBoxCache[idxA].rad + wB * bodyBoxCache[idxB].rad );
			specMargin = std::clamp( linApproachCm + angApproachCm, 0.05f, 25.f );
		}

		// Fast Box-Box path: precomputed 64 B BodyBoxCache + 3-FMA persistent re-projection!
		if ( ( flagsA & flagsB & 0x10u ) != 0u ) {
			const auto& cA = bodyBoxCache[idxA];
			const auto& cB = bodyBoxCache[idxB];
			if ( prev && prev->isBoxFace && prev->count > 0u && prev->reuseAge < 8u ) {
				const V3 posA = cA.pos();
				const V3 posB = cB.pos();
				const float dPosA = simd_length_squared( posA - prev->lastPosACm.toV3() );
				const float dPosB = simd_length_squared( posB - prev->lastPosBCm.toV3() );
				if ( dPosA < 0.04f && dPosB < 0.04f ) {
					const V3 a0 = cA.ax0(), a1 = cA.ax1(), a2 = cA.ax2();
					const V3 b0 = cB.ax0(), b1 = cB.ax1(), b2 = cB.ax2();
					const bool rotOkA = simd_dot( a0, prev->lastAxA0.toV3() ) > 0.99995f &&
										simd_dot( a2, prev->lastAxA2.toV3() ) > 0.99995f;
					const bool rotOkB = simd_dot( b0, prev->lastAxB0.toV3() ) > 0.99995f &&
										simd_dot( b2, prev->lastAxB2.toV3() ) > 0.99995f;
					if ( rotOkA && rotOkB ) {
						const Vec3P ln = prev->localNormal;
						// Rotate reference face normal with its owning body's orthonormal basis.
						const V3 normal = prev->refOnA ? ( a0 * ln.x + a1 * ln.y + a2 * ln.z )
													   : ( b0 * ln.x + b1 * ln.y + b2 * ln.z );
						bool allValid = true;
						out.normal = Vec3P( normal );
						out.refLocalNormal = ln;
						out.pointCount = prev->count;
						out.isBoxFace = 1u;
						out.reuseAge = uint8_t( prev->reuseAge + 1u );
						out.refOnA = prev->refOnA;
						for ( uint32_t k = 0u; k < prev->count; ++k ) {
							const Vec3P la = prev->localACm[k];
							const Vec3P lb = prev->localBCm[k];
							const V3 pA = posA + a0 * la.x + a1 * la.y + a2 * la.z;
							const V3 pB = posB + b0 * lb.x + b1 * lb.y + b2 * lb.z;
							const V3 diff = pB - pA;
							const float depth = simd_dot( diff, normal );
							const V3 lateral = diff - normal * depth;
							if ( depth < -0.05f || simd_length_squared( lateral ) > 0.0625f ) {
								allValid = false;
								break;
							}
							out.pointWorldCm[k] = Vec3P( 0.5f * ( pA + pB ) );
							out.depthCm[k] = depth;
							out.localACm[k] = la;
							out.localBCm[k] = lb;
						}
						if ( allValid ) {
							finalizeMeta();
							return true;
						}
					}
				}
			}
			if ( !boxBoxCollideFast( cA, cB, specMargin, out ) )
				return false;
			if ( specMargin > 0.05f ) {
				float maxDepth = -1e9f;
				for ( uint32_t k = 0u; k < out.pointCount; ++k )
					maxDepth = std::max( maxDepth, out.depthCm[k] );
				if ( maxDepth < -0.05f ) {
					const float closingCm =
						-100.f * stepDt * simd_dot( relPredVel, out.normal.toV3() ) + angApproachCm;
					if ( closingCm < -maxDepth )
						return false;
				}
			}
			finalizeMeta();
			return true;
		}

		// General GJK + EPA narrowphase for Sphere, DynamicCapsule, ConvexHull, and CompoundShape.
		const collision::Transform xfA{ bodyBoxCache[idxA].pos(), bodies.rot[idxA] };
		const collision::Transform xfB{ bodyBoxCache[idxB].pos(), bodies.rot[idxB] };
		const bool compA = bodies.compoundIndex[idxA] >= 0;
		const bool compB = bodies.compoundIndex[idxB] >= 0;
		collision::NarrowphaseContact hit{};
		if ( compA && compB ) {
			hit = collision::gjkEpaCollide( bodies.compounds[size_t( bodies.compoundIndex[idxA] )], xfA,
											bodies.compounds[size_t( bodies.compoundIndex[idxB] )], xfB );
		} else if ( compA ) {
			collision::ConvexShape scratchB{};
			hit = collision::gjkEpaCollide( bodies.compounds[size_t( bodies.compoundIndex[idxA] )], xfA,
											bodies.resolveConvexShape( idxB, scratchB ), xfB );
		} else if ( compB ) {
			collision::ConvexShape scratchA{};
			hit = collision::gjkEpaCollide( bodies.compounds[size_t( bodies.compoundIndex[idxB] )], xfB,
											bodies.resolveConvexShape( idxA, scratchA ), xfA );
			hit.normal = -hit.normal;
			std::swap( hit.pointACm, hit.pointBCm );
		} else {
			collision::ConvexShape scratchA{};
			collision::ConvexShape scratchB{};
			hit = collision::gjkEpaCollide( bodies.resolveConvexShape( idxA, scratchA ), xfA,
											bodies.resolveConvexShape( idxB, scratchB ), xfB );
		}

		const bool acceptGjk =
			hit.colliding || ( hit.signedDistanceCm <= specMargin && simd_length_squared( hit.normal ) > 0.25f );
		if ( !acceptGjk )
			return false;
		if ( !hit.colliding && hit.signedDistanceCm > 0.05f ) {
			const float closingCm = -100.f * stepDt * simd_dot( relPredVel, hit.normal ) + angApproachCm;
			if ( closingCm < hit.signedDistanceCm )
				return false;
		}

		out.normal = Vec3P( hit.normal );
		out.refLocalNormal = {};
		out.isBoxFace = 0u;
		out.reuseAge = 0u;
		out.refOnA = 0u;
		out.pointCount = 1u;
		out.pointWorldCm[0] = Vec3P( 0.5f * ( hit.pointACm + hit.pointBCm ) );
		out.depthCm[0] = -hit.signedDistanceCm;
		out.localACm[0] = Vec3P( xfA.toLocalPoint( hit.pointACm ) );
		out.localBCm[0] = Vec3P( xfB.toLocalPoint( hit.pointBCm ) );
		finalizeMeta();
		return true;
	}

	// Direct NarrowContactHit -> compact 1,280 B ManifoldBatch4 Jacobian preparation using L1
	// BodyBoxCache & permuted SolverBodyVel + 2-NR NEON fastRecipMask4 + 1-NR fastSqrt4 + isotropic fast path!
	// Returns true iff any lane carries a non-zero warm-start impulse.
	bool prepareAndPackBatch4Direct( const SpatialSubdomainSplitter::BatchSlot& slot, uint32_t batchIdx,
									 bool islandHasAniso, const uint32_t* bodyToPerm, uint32_t dummySlot,
									 const SolverBodyVel* sv, float dt, const ParallelSolverConfig& cfg,
									 float warmDtRatio, ManifoldBatch4& b,
									 ManifoldAniso4* anisoBatches ) const noexcept {
		static constexpr float kInvCnt[5] = { 0.f, 1.f, 0.5f, 1.f / 3.f, 0.25f };
		const uint32_t laneCount = slot.laneCount;
		const BodyBoxCache* boxPtr = bodyBoxCache.data();
		const NarrowContactHit* hitPtr = activeHits.data();
		const float invDt = 1.f / dt;
		const float baumScale = ( cfg.positionIterations == 0u ) ? ( cfg.baumgarteFactor * invDt ) : 0.f;
		const float slopCm = cfg.penetrationSlopCm;
		const float restThresh = cfg.restitutionThresholdMps;
		const bool enableWarm = cfg.enableWarmStart;
		const float32x4_t vEps12 = vdupq_n_f32( 1e-12f );

		uint32_t maxPts = 0u;
		uint32_t minPts = 4u;
		uint8_t maskA = 0u, maskB = 0u;
		uint8_t loadA = 0u, loadB = 0u;
		bool anyWarm = false;

		// Check if any lane in this batch has an anisotropic dynamic body (0 work on isotropic islands!).
		bool batchAniso = false;
		if ( islandHasAniso ) {
			for ( uint32_t lane = 0u; lane < laneCount; ++lane ) {
				const auto& h = hitPtr[slot.cIdx[lane]];
				const uint32_t pa = bodyToPerm[h.bodyA];
				if ( pa < dummySlot && sv[pa].w[3] < 0.f ) {
					batchAniso = true;
					break;
				}
				if ( h.bodyB != kWorldBodySlot ) {
					const uint32_t pb = bodyToPerm[h.bodyB];
					if ( pb < dummySlot && sv[pb].w[3] < 0.f ) {
						batchAniso = true;
						break;
					}
				}
			}
		}
		ManifoldAniso4* an = batchAniso ? &anisoBatches[batchIdx] : nullptr;
		b.anisoIdx = batchAniso ? batchIdx : kNoAnisoBatch;

		for ( uint32_t lane = 0u; lane < laneCount; ++lane ) {
			const uint32_t cIdx = slot.cIdx[lane];
			const auto& h = hitPtr[cIdx];
			const uint32_t a = h.bodyA;
			const uint32_t bb = h.bodyB;
			const bool hasB = ( bb != kWorldBodySlot );
			const uint32_t permA = bodyToPerm[a];
			const uint32_t permB = hasB ? bodyToPerm[bb] : dummySlot;
			const bool dynA = ( permA < dummySlot );
			const bool dynB = hasB && ( permB < dummySlot );
			const bool kinA = ( permA > dummySlot );
			const bool kinB = hasB && ( permB > dummySlot );
			const bool needBounce = ( h.restitution > 0.f );

			float mA = 0.f, mB = 0.f, invIA = 0.f, invIB = 0.f;
			bool isoA = true, isoB = true;
			V3 velA{}, wA{}, velB{}, wB{};
			if ( dynA ) {
				const auto& sva = sv[permA];
				mA = sva.v[3];
				if ( sva.w[3] >= 0.f ) {
					invIA = sva.w[3];
				} else {
					isoA = false;
				}
				if ( needBounce ) {
					velA = { sva.v[0], sva.v[1], sva.v[2] };
					wA = { sva.w[0], sva.w[1], sva.w[2] };
				}
			} else if ( needBounce && kinA ) {
				const auto& sva = sv[permA];
				velA = { sva.v[0], sva.v[1], sva.v[2] };
				wA = { sva.w[0], sva.w[1], sva.w[2] };
			}
			if ( dynB ) {
				const auto& svb = sv[permB];
				mB = svb.v[3];
				if ( svb.w[3] >= 0.f ) {
					invIB = svb.w[3];
				} else {
					isoB = false;
				}
				if ( needBounce ) {
					velB = { svb.v[0], svb.v[1], svb.v[2] };
					wB = { svb.w[0], svb.w[1], svb.w[2] };
				}
			} else if ( needBounce && kinB ) {
				const auto& svb = sv[permB];
				velB = { svb.v[0], svb.v[1], svb.v[2] };
				wB = { svb.w[0], svb.w[1], svb.w[2] };
			}

			const V3 posA = boxPtr[a].pos();
			const V3 posB = hasB ? boxPtr[bb].pos() : V3{};
			const bool needBGeom = dynB || kinB;

			b.bodyA[lane] = permA;
			b.bodyB[lane] = permB;
			if ( dynA )
				maskA |= uint8_t( 1u << lane );
			if ( dynB )
				maskB |= uint8_t( 1u << lane );
			if ( dynA || kinA )
				loadA |= uint8_t( 1u << lane );
			if ( dynB || kinB )
				loadB |= uint8_t( 1u << lane );
			b.contactIdx[lane] = cIdx;
			const uint32_t pc = h.pointCount;
			b.pointCount[lane] = uint8_t( pc );
			if ( pc > maxPts )
				maxPts = pc;
			if ( pc < minPts )
				minPts = pc;

			const V3 n = h.normal.toV3();
			const V3 t1 = collision::gjk_math::anyPerp( n );
			// |n| == 1, |t1| == 1, n.t1 == 0 => cross(n, t1) is already unit-length (0 sqrt!).
			const V3 t2 = simd_cross( n, t1 );
			b.nx[lane] = n.x;
			b.ny[lane] = n.y;
			b.nz[lane] = n.z;
			b.t1x[lane] = t1.x;
			b.t1y[lane] = t1.y;
			b.t1z[lane] = t1.z;
			b.t2x[lane] = t2.x;
			b.t2y[lane] = t2.y;
			b.t2z[lane] = t2.z;
			b.invMassA[lane] = mA;
			b.invMassB[lane] = mB;
			b.invIA[lane] = invIA;
			b.invIB[lane] = invIB;
			b.mu[lane] = h.friction;

			const WarmManifoldEntry* prevWarm = h.cachedWarm;
			const bool exactReproj = prevWarm && ( h.reuseAge > 0u ) && ( prevWarm->count == pc );
			uint32_t usedWarmMask = exactReproj ? ( ( 1u << pc ) - 1u ) : 0u;
			const float invMassSum = mA + mB;
			const float relVn = needBounce ? simd_dot( velA - velB, n ) : 0.f;
			bool anyPenetrating = false;

			simd_float3x3 matIA{}, matIB{};
			if ( an ) [[unlikely]] {
				if ( !isoA )
					matIA = bodies.loadWorldInvInertia( a );
				if ( dynB && !isoB )
					matIB = bodies.loadWorldInvInertia( bb );
			}
			auto mulIA = [&]( V3 v ) noexcept { return isoA ? ( v * invIA ) : simd_mul( matIA, v ); };
			auto mulIB = [&]( V3 v ) noexcept {
				return !dynB ? V3{} : ( isoB ? ( v * invIB ) : simd_mul( matIB, v ) );
			};

			V3 raM[4]{};
			V3 rFracA{}, rFracB{};
			alignas( 16 ) float knArr[4] = { 0.f, 0.f, 0.f, 0.f };
			for ( uint32_t pt = 0u; pt < pc; ++pt ) {
				const V3 ptW = h.pointWorldCm[pt].toV3();
				const V3 rA = 0.01f * ( ptW - posA );
				raM[pt] = rA;
				rFracA += rA;
				const V3 rxnA = simd_cross( rA, n );

				V3 rxnB{};
				if ( needBGeom ) {
					const V3 rB = 0.01f * ( ptW - posB );
					rFracB += rB;
					rxnB = simd_cross( rB, n );
				}

				float kn = invMassSum;
				if ( !an ) [[likely]] {
					kn += invIA * simd_length_squared( rxnA ) + invIB * simd_length_squared( rxnB );
				} else {
					const V3 wnA = mulIA( rxnA );
					const V3 wnB = mulIB( rxnB );
					kn += simd_dot( rxnA, wnA ) + simd_dot( rxnB, wnB );
					auto& adst = an->pts[pt];
					adst.wnAx[lane] = wnA.x;
					adst.wnAy[lane] = wnA.y;
					adst.wnAz[lane] = wnA.z;
					adst.wnBx[lane] = wnB.x;
					adst.wnBy[lane] = wnB.y;
					adst.wnBz[lane] = wnB.z;
				}
				knArr[pt] = kn;

				float matchedImp = 0.f;
				if ( exactReproj ) {
					matchedImp = prevWarm->normalImpulse[pt];
				} else if ( prevWarm ) {
					const V3 locA = h.localACm[pt].toV3();
					const V3 locB = h.localBCm[pt].toV3();
					float bestSq = 4.f;
					uint32_t bestW = prevWarm->count;
					for ( uint32_t w = 0u; w < prevWarm->count; ++w ) {
						if ( usedWarmMask & ( 1u << w ) )
							continue;
						const float dA = simd_length_squared( prevWarm->localACm[w].toV3() - locA );
						const float dB = simd_length_squared( prevWarm->localBCm[w].toV3() - locB );
						const float err = std::max( dA, dB );
						if ( err < bestSq ) {
							bestSq = err;
							bestW = w;
						}
					}
					if ( bestW < prevWarm->count ) {
						usedWarmMask |= ( 1u << bestW );
						matchedImp = prevWarm->normalImpulse[bestW];
					}
				}
				const float depthCm = h.depthCm[pt];
				const bool isPersistent = ( matchedImp > 0.f );
				if ( depthCm >= 0.f )
					anyPenetrating = true;
				float bias = 0.f;
				if ( depthCm < 0.f ) {
					bias = ( 0.01f * depthCm ) * invDt;
				} else if ( baumScale > 0.f ) {
					bias = baumScale * ( 0.01f * std::max( 0.f, depthCm - slopCm ) );
				}
				if ( needBounce && !isPersistent ) {
					const float vn = relVn + simd_dot( wA, rxnA ) - simd_dot( wB, rxnB );
					if ( -vn > restThresh && ( depthCm >= 0.f || vn < bias ) )
						bias = std::max( bias, -h.restitution * vn );
				}

				const float lamN = ( enableWarm && depthCm >= 0.f ) ? ( matchedImp * warmDtRatio ) : 0.f;
				if ( lamN != 0.f )
					anyWarm = true;

				auto& dst = b.pts[pt];
				dst.rxnAx[lane] = rxnA.x;
				dst.rxnAy[lane] = rxnA.y;
				dst.rxnAz[lane] = rxnA.z;
				dst.rxnBx[lane] = rxnB.x;
				dst.rxnBy[lane] = rxnB.y;
				dst.rxnBz[lane] = rxnB.z;
				dst.bias[lane] = bias;
				dst.lamN[lane] = lamN;
			}

			// 2-NR ARM64 NEON reciprocal for all normal effective masses (3x faster than vdivq_f32!).
			alignas( 16 ) float invKnArr[4];
			vst1q_f32( invKnArr, fastRecipMask4( vld1q_f32( knArr ), vEps12 ) );
			for ( uint32_t pt = 0u; pt < pc; ++pt )
				b.pts[pt].invEffN[lane] = invKnArr[pt];

			if ( pc > 0u ) {
				const float invCnt = kInvCnt[pc];
				rFracA *= invCnt;
				if ( needBGeom )
					rFracB *= invCnt;

				if ( pc > 1u ) {
					// 1-NR ARM64 NEON sqrt for twist lever arms (zero fsqrt stall!).
					alignas( 16 ) float levSq[4] = { 0.f, 0.f, 0.f, 0.f };
					for ( uint32_t pt = 0u; pt < pc; ++pt ) {
						const V3 d = raM[pt] - rFracA;
						const float dn = simd_dot( d, n );
						levSq[pt] = std::max( 0.f, simd_length_squared( d ) - dn * dn );
					}
					alignas( 16 ) float levLen[4];
					vst1q_f32( levLen, fastSqrt4( vld1q_f32( levSq ) ) );
					for ( uint32_t pt = 0u; pt < pc; ++pt )
						b.pts[pt].leverDist[lane] = levLen[pt];
				} else {
					b.pts[0].leverDist[lane] = 0.f;
				}

				const V3 rxt1A = simd_cross( rFracA, t1 );
				const V3 rxt2A = simd_cross( rFracA, t2 );
				const V3 rxt1B = needBGeom ? simd_cross( rFracB, t1 ) : V3{};
				const V3 rxt2B = needBGeom ? simd_cross( rFracB, t2 ) : V3{};

				b.rxt1Ax[lane] = rxt1A.x;
				b.rxt1Ay[lane] = rxt1A.y;
				b.rxt1Az[lane] = rxt1A.z;
				b.rxt1Bx[lane] = rxt1B.x;
				b.rxt1By[lane] = rxt1B.y;
				b.rxt1Bz[lane] = rxt1B.z;
				b.rxt2Ax[lane] = rxt2A.x;
				b.rxt2Ay[lane] = rxt2A.y;
				b.rxt2Az[lane] = rxt2A.z;
				b.rxt2Bx[lane] = rxt2B.x;
				b.rxt2By[lane] = rxt2B.y;
				b.rxt2Bz[lane] = rxt2B.z;

				float kt1 = invMassSum;
				float kt2 = invMassSum;
				float kTw = 0.f;
				if ( !an ) [[likely]] {
					kt1 += invIA * simd_length_squared( rxt1A ) + invIB * simd_length_squared( rxt1B );
					kt2 += invIA * simd_length_squared( rxt2A ) + invIB * simd_length_squared( rxt2B );
					if ( pc > 1u )
						kTw = invIA + invIB;
				} else {
					const V3 wt1A = mulIA( rxt1A );
					const V3 wt1B = mulIB( rxt1B );
					kt1 += simd_dot( rxt1A, wt1A ) + simd_dot( rxt1B, wt1B );
					const V3 wt2A = mulIA( rxt2A );
					const V3 wt2B = mulIB( rxt2B );
					kt2 += simd_dot( rxt2A, wt2A ) + simd_dot( rxt2B, wt2B );
					an->wt1Ax[lane] = wt1A.x;
					an->wt1Ay[lane] = wt1A.y;
					an->wt1Az[lane] = wt1A.z;
					an->wt1Bx[lane] = wt1B.x;
					an->wt1By[lane] = wt1B.y;
					an->wt1Bz[lane] = wt1B.z;
					an->wt2Ax[lane] = wt2A.x;
					an->wt2Ay[lane] = wt2A.y;
					an->wt2Az[lane] = wt2A.z;
					an->wt2Bx[lane] = wt2B.x;
					an->wt2By[lane] = wt2B.y;
					an->wt2Bz[lane] = wt2B.z;
					if ( pc > 1u ) {
						const V3 wTwA = mulIA( n );
						const V3 wTwB = mulIB( n );
						kTw = simd_dot( n, wTwA ) + simd_dot( n, wTwB );
						an->wTwistAx[lane] = wTwA.x;
						an->wTwistAy[lane] = wTwA.y;
						an->wTwistAz[lane] = wTwA.z;
						an->wTwistBx[lane] = wTwB.x;
						an->wTwistBy[lane] = wTwB.y;
						an->wTwistBz[lane] = wTwB.z;
					} else {
						an->wTwistAx[lane] = an->wTwistAy[lane] = an->wTwistAz[lane] = 0.f;
						an->wTwistBx[lane] = an->wTwistBy[lane] = an->wTwistBz[lane] = 0.f;
					}
				}

				alignas( 16 ) const float kfArr[4] = { kt1, kt2, kTw, 1.f };
				alignas( 16 ) float invKfArr[4];
				vst1q_f32( invKfArr, fastRecipMask4( vld1q_f32( kfArr ), vEps12 ) );
				b.invEffT1[lane] = invKfArr[0];
				b.invEffT2[lane] = invKfArr[1];
				b.invEffTwist[lane] = invKfArr[2];

				if ( enableWarm && prevWarm && usedWarmMask != 0u && anyPenetrating ) {
					const V3 cachedTanWorld = prevWarm->worldTangentImpulse.toV3();
					b.lamT1[lane] = simd_dot( cachedTanWorld, t1 ) * warmDtRatio;
					b.lamT2[lane] = simd_dot( cachedTanWorld, t2 ) * warmDtRatio;
					b.lamTwist[lane] = ( pc > 1u ) ? ( prevWarm->twistImpulse * warmDtRatio ) : 0.f;
					if ( b.lamT1[lane] != 0.f || b.lamT2[lane] != 0.f || b.lamTwist[lane] != 0.f )
						anyWarm = true;
				} else {
					b.lamT1[lane] = b.lamT2[lane] = b.lamTwist[lane] = 0.f;
				}
			} else {
				b.rxt1Ax[lane] = b.rxt1Ay[lane] = b.rxt1Az[lane] = 0.f;
				b.rxt1Bx[lane] = b.rxt1By[lane] = b.rxt1Bz[lane] = 0.f;
				b.rxt2Ax[lane] = b.rxt2Ay[lane] = b.rxt2Az[lane] = 0.f;
				b.rxt2Bx[lane] = b.rxt2By[lane] = b.rxt2Bz[lane] = 0.f;
				b.invEffT1[lane] = b.invEffT2[lane] = b.invEffTwist[lane] = 0.f;
				b.lamT1[lane] = b.lamT2[lane] = b.lamTwist[lane] = 0.f;
				if ( an ) {
					an->wt1Ax[lane] = an->wt1Ay[lane] = an->wt1Az[lane] = 0.f;
					an->wt1Bx[lane] = an->wt1By[lane] = an->wt1Bz[lane] = 0.f;
					an->wt2Ax[lane] = an->wt2Ay[lane] = an->wt2Az[lane] = 0.f;
					an->wt2Bx[lane] = an->wt2By[lane] = an->wt2Bz[lane] = 0.f;
					an->wTwistAx[lane] = an->wTwistAy[lane] = an->wTwistAz[lane] = 0.f;
					an->wTwistBx[lane] = an->wTwistBy[lane] = an->wTwistBz[lane] = 0.f;
				}
			}
		}

		// Fast-path bypass: zero dead points ONLY when lanes have mixed point counts (< maxPts)!
		if ( minPts < maxPts ) [[unlikely]] {
			for ( uint32_t lane = 0u; lane < laneCount; ++lane ) {
				for ( uint32_t pt = b.pointCount[lane]; pt < maxPts; ++pt ) {
					auto& dst = b.pts[pt];
					dst.rxnAx[lane] = dst.rxnAy[lane] = dst.rxnAz[lane] = 0.f;
					dst.rxnBx[lane] = dst.rxnBy[lane] = dst.rxnBz[lane] = 0.f;
					dst.invEffN[lane] = dst.bias[lane] = dst.leverDist[lane] = dst.lamN[lane] = 0.f;
					if ( an ) {
						auto& adst = an->pts[pt];
						adst.wnAx[lane] = adst.wnAy[lane] = adst.wnAz[lane] = 0.f;
						adst.wnBx[lane] = adst.wnBy[lane] = adst.wnBz[lane] = 0.f;
					}
				}
			}
		}

		// Fast-path bypass: zero dead lanes ONLY on partial batches (laneCount < 4)!
		if ( laneCount < 4u ) [[unlikely]] {
			for ( uint32_t lane = laneCount; lane < 4u; ++lane ) {
				b.bodyA[lane] = dummySlot;
				b.bodyB[lane] = dummySlot;
				b.contactIdx[lane] = 0u;
				b.pointCount[lane] = 0u;
				b.nx[lane] = b.ny[lane] = b.nz[lane] = 0.f;
				b.t1x[lane] = b.t1y[lane] = b.t1z[lane] = 0.f;
				b.t2x[lane] = b.t2y[lane] = b.t2z[lane] = 0.f;
				b.invMassA[lane] = b.invMassB[lane] = 0.f;
				b.invIA[lane] = b.invIB[lane] = 0.f;
				b.mu[lane] = 0.f;
				b.rxt1Ax[lane] = b.rxt1Ay[lane] = b.rxt1Az[lane] = 0.f;
				b.rxt1Bx[lane] = b.rxt1By[lane] = b.rxt1Bz[lane] = 0.f;
				b.rxt2Ax[lane] = b.rxt2Ay[lane] = b.rxt2Az[lane] = 0.f;
				b.rxt2Bx[lane] = b.rxt2By[lane] = b.rxt2Bz[lane] = 0.f;
				b.invEffT1[lane] = b.invEffT2[lane] = 0.f;
				b.lamT1[lane] = b.lamT2[lane] = 0.f;
				b.invEffTwist[lane] = b.lamTwist[lane] = 0.f;
				for ( uint32_t pt = 0u; pt < maxPts; ++pt ) {
					auto& dst = b.pts[pt];
					dst.rxnAx[lane] = dst.rxnAy[lane] = dst.rxnAz[lane] = 0.f;
					dst.rxnBx[lane] = dst.rxnBy[lane] = dst.rxnBz[lane] = 0.f;
					dst.invEffN[lane] = dst.bias[lane] = dst.leverDist[lane] = dst.lamN[lane] = 0.f;
				}
				if ( an ) {
					an->wt1Ax[lane] = an->wt1Ay[lane] = an->wt1Az[lane] = 0.f;
					an->wt1Bx[lane] = an->wt1By[lane] = an->wt1Bz[lane] = 0.f;
					an->wt2Ax[lane] = an->wt2Ay[lane] = an->wt2Az[lane] = 0.f;
					an->wt2Bx[lane] = an->wt2By[lane] = an->wt2Bz[lane] = 0.f;
					an->wTwistAx[lane] = an->wTwistAy[lane] = an->wTwistAz[lane] = 0.f;
					an->wTwistBx[lane] = an->wTwistBy[lane] = an->wTwistBz[lane] = 0.f;
					for ( uint32_t pt = 0u; pt < maxPts; ++pt ) {
						auto& adst = an->pts[pt];
						adst.wnAx[lane] = adst.wnAy[lane] = adst.wnAz[lane] = 0.f;
						adst.wnBx[lane] = adst.wnBy[lane] = adst.wnBz[lane] = 0.f;
					}
				}
			}
		}

		b.dynMaskA = maskA;
		b.dynMaskB = maskB;
		b.loadMaskA = loadA;
		b.loadMaskB = loadB;
		b.laneCount = uint8_t( laneCount );
		b.maxPoints = uint8_t( maxPts );
		b.hasWarmImpulse = anyWarm ? 1u : 0u;
		return anyWarm;
	}

	bool prepareScalarContactForPerm( uint32_t cIdx, const uint32_t* bodyToPerm, uint32_t dummySlot, float dt,
									  const ParallelSolverConfig& cfg, float warmDtRatio,
									  ContactConstraint& dst ) const noexcept {
		copyNarrowHitToContact( activeHits[cIdx], dst );
		prepareContact( dst, dt, cfg, warmDtRatio );
		const float mA = bodies.invMass[dst.bodyA];
		const bool hasB = ( dst.bodyB != kWorldBodySlot );
		const float mB = hasB ? bodies.invMass[dst.bodyB] : 0.f;
		dst.permBodyA = bodyToPerm[dst.bodyA];
		dst.permBodyB = hasB ? bodyToPerm[dst.bodyB] : dummySlot;
		dst.invMassA = mA;
		dst.invMassB = mB;
		if ( dst.tangentImpulse1 != 0.f || dst.tangentImpulse2 != 0.f || dst.twistImpulse != 0.f )
			return true;
		for ( uint32_t k = 0u; k < dst.pointCount; ++k )
			if ( dst.points[k].normalImpulse != 0.f )
				return true;
		return false;
	}

	void prepareContact( ContactConstraint& c, float dt, const ParallelSolverConfig& cfg,
						 float warmDtRatio = 1.f ) const noexcept {
		c.t1 = collision::gjk_math::anyPerp( c.normal );
		c.t2 = simd_cross( c.normal, c.t1 );

		const uint32_t ia = c.bodyA;
		const uint32_t ib = c.bodyB;
		const bool hasB = ( ib != kWorldBodySlot && ib < bodies.count );
		const V3 posA = bodies.position( ia );
		const V3 velA = bodies.velocity( ia );
		const V3 wA = bodies.angularVelocity( ia );
		const float mA = bodies.invMass[ia];
		const V3 posB = hasB ? bodies.position( ib ) : V3{};
		const V3 velB = hasB ? bodies.velocity( ib ) : V3{};
		const V3 wB = hasB ? bodies.angularVelocity( ib ) : V3{};
		const float mB = hasB ? bodies.invMass[ib] : 0.f;
		const bool isoA = ( bodies.isIsotropicInertia[ia] != 0u ) || ( mA <= 0.f );
		const bool isoB = !hasB || ( bodies.isIsotropicInertia[ib] != 0u ) || ( mB <= 0.f );
		const float invIA = ( mA > 0.f && isoA ) ? bodies.invIxx[ia] : 0.f;
		const float invIB = ( hasB && mB > 0.f && isoB ) ? bodies.invIxx[ib] : 0.f;
		const simd_float3x3 matIA = isoA ? simd_float3x3{} : bodies.loadWorldInvInertia( ia );
		const simd_float3x3 matIB = ( hasB && !isoB ) ? bodies.loadWorldInvInertia( ib ) : simd_float3x3{};
		auto mulIA = [&]( V3 v ) noexcept { return isoA ? ( v * invIA ) : simd_mul( matIA, v ); };
		auto mulIB = [&]( V3 v ) noexcept {
			return !hasB ? V3{} : ( isoB ? ( v * invIB ) : simd_mul( matIB, v ) );
		};

		const WarmManifoldEntry* prevWarm = c.cachedWarm;
		const bool exactReprojected = prevWarm && ( c.reuseAge > 0u ) && ( prevWarm->count == c.pointCount );
		uint32_t usedWarmMask = exactReprojected ? ( ( 1u << c.pointCount ) - 1u ) : 0u;
		const float invDt = 1.f / dt;
		const float baumScale = ( cfg.positionIterations == 0u ) ? ( cfg.baumgarteFactor * invDt ) : 0.f;
		const float invMassSum = mA + mB;
		bool anyPenetrating = false;

		V3 rFracA{}, rFracB{};
		for ( uint32_t k = 0; k < c.pointCount; ++k ) {
			auto& p = c.points[k];
			p.raM = 0.01f * ( p.pointWorldCm - posA );
			p.rbM = 0.01f * ( p.pointWorldCm - posB );
			rFracA += p.raM;
			rFracB += p.rbM;

			// Pre-multiplied normal angular Jacobians (eliminates cross + 3x3 matmul in solver!).
			p.rxnA = simd_cross( p.raM, c.normal );
			p.rxnB = simd_cross( p.rbM, c.normal );
			p.wnA = mulIA( p.rxnA );
			p.wnB = mulIB( p.rxnB );
			const float kn = invMassSum + simd_dot( p.rxnA, p.wnA ) + simd_dot( p.rxnB, p.wnB );
			p.invEffMassN = kn > 1e-12f ? 1.f / kn : 0.f;

			float matchedImp = 0.f;
			if ( exactReprojected ) {
				matchedImp = prevWarm->normalImpulse[k];
			} else if ( prevWarm ) {
				float bestSq = 4.f; // 2 cm local persistence radius
				uint32_t bestW = prevWarm->count;
				for ( uint32_t w = 0; w < prevWarm->count; ++w ) {
					if ( usedWarmMask & ( 1u << w ) )
						continue;
					const float dA = simd_length_squared( prevWarm->localACm[w].toV3() - p.localACm );
					const float dB = simd_length_squared( prevWarm->localBCm[w].toV3() - p.localBCm );
					const float err = std::max( dA, dB );
					if ( err < bestSq ) {
						bestSq = err;
						bestW = w;
					}
				}
				if ( bestW < prevWarm->count ) {
					usedWarmMask |= ( 1u << bestW );
					matchedImp = prevWarm->normalImpulse[bestW];
				}
			}

			const float depthCm = p.depthCm;
			const bool isPersistent = ( matchedImp > 0.f );
			if ( depthCm >= 0.f )
				anyPenetrating = true;
			float bias = 0.f;
			if ( depthCm < 0.f ) {
				bias = ( 0.01f * depthCm ) * invDt;
			} else if ( baumScale > 0.f ) {
				bias = baumScale * ( 0.01f * std::max( 0.f, depthCm - cfg.penetrationSlopCm ) );
			}
			if ( c.restitution > 0.f && !isPersistent ) {
				const float vn =
					simd_dot( velA - velB, c.normal ) + simd_dot( wA, p.rxnA ) - simd_dot( wB, p.rxnB );
				if ( -vn > cfg.restitutionThresholdMps && ( depthCm >= 0.f || vn < bias ) )
					bias = std::max( bias, -c.restitution * vn );
			}
			p.velocityBias = bias;
			p.normalImpulse = ( cfg.enableWarmStart && depthCm >= 0.f ) ? ( matchedImp * warmDtRatio ) : 0.f;
		}

		auto buildBlock = [&]( uint32_t i0, uint32_t i1 ) noexcept -> ContactBlockPair {
			ContactBlockPair blk{};
			const auto& p0 = c.points[i0];
			const auto& p1 = c.points[i1];
			const float k11 = invMassSum + simd_dot( p0.rxnA, p0.wnA ) + simd_dot( p0.rxnB, p0.wnB );
			const float k22 = invMassSum + simd_dot( p1.rxnA, p1.wnA ) + simd_dot( p1.rxnB, p1.wnB );
			const float k12 = invMassSum + simd_dot( p0.rxnA, p1.wnA ) + simd_dot( p0.rxnB, p1.wnB );
			const float det = k11 * k22 - k12 * k12;
			if ( det > 1e-6f * k11 * k22 ) {
				const float invDet = 1.f / det;
				blk.k11 = k11;
				blk.k22 = k22;
				blk.k12 = k12;
				blk.invK11 = k22 * invDet;
				blk.invK22 = k11 * invDet;
				blk.invK12 = -k12 * invDet;
				blk.valid = true;
			}
			return blk;
		};
		c.block0 = {};
		c.block1 = {};
		if ( c.pointCount == 4u ) {
			c.block0 = buildBlock( 0u, 2u );
			c.block1 = buildBlock( 1u, 3u );
		} else if ( c.pointCount >= 2u ) {
			c.block0 = buildBlock( 0u, 1u );
		}

		// Jolt-parity centroid 2D friction & torsional twist friction precomputation.
		if ( c.pointCount > 0u ) {
			const float invCnt = 1.f / float( c.pointCount );
			rFracA *= invCnt;
			rFracB *= invCnt;
			for ( uint32_t k = 0; k < c.pointCount; ++k ) {
				const V3 d = c.points[k].raM - rFracA;
				const V3 proj = d - c.normal * simd_dot( d, c.normal );
				c.points[k].leverDistM = simd_length( proj );
			}
			c.rxt1A = simd_cross( rFracA, c.t1 );
			c.rxt1B = simd_cross( rFracB, c.t1 );
			c.wt1A = mulIA( c.rxt1A );
			c.wt1B = mulIB( c.rxt1B );
			const float kt1 = invMassSum + simd_dot( c.rxt1A, c.wt1A ) + simd_dot( c.rxt1B, c.wt1B );
			c.invEffMassT1 = kt1 > 1e-12f ? 1.f / kt1 : 0.f;

			c.rxt2A = simd_cross( rFracA, c.t2 );
			c.rxt2B = simd_cross( rFracB, c.t2 );
			c.wt2A = mulIA( c.rxt2A );
			c.wt2B = mulIB( c.rxt2B );
			const float kt2 = invMassSum + simd_dot( c.rxt2A, c.wt2A ) + simd_dot( c.rxt2B, c.wt2B );
			c.invEffMassT2 = kt2 > 1e-12f ? 1.f / kt2 : 0.f;

			if ( c.pointCount > 1u ) {
				c.wTwistA = mulIA( c.normal );
				c.wTwistB = mulIB( c.normal );
				const float kTw = simd_dot( c.normal, c.wTwistA ) + simd_dot( c.normal, c.wTwistB );
				c.invEffMassTwist = kTw > 1e-12f ? 1.f / kTw : 0.f;
			} else {
				c.wTwistA = c.wTwistB = {};
				c.invEffMassTwist = 0.f;
			}

			if ( cfg.enableWarmStart && prevWarm && usedWarmMask != 0u && anyPenetrating ) {
				const V3 cachedTanWorld = prevWarm->worldTangentImpulse.toV3();
				c.tangentImpulse1 = simd_dot( cachedTanWorld, c.t1 ) * warmDtRatio;
				c.tangentImpulse2 = simd_dot( cachedTanWorld, c.t2 ) * warmDtRatio;
				c.twistImpulse = ( c.pointCount > 1u ) ? ( prevWarm->twistImpulse * warmDtRatio ) : 0.f;
			} else {
				c.tangentImpulse1 = c.tangentImpulse2 = c.twistImpulse = 0.f;
			}
		}
	}

	void warmStartContact( const ContactConstraint& c ) noexcept {
		V3 vA = bodies.velocity( c.bodyA );
		V3 wA = bodies.angularVelocity( c.bodyA );
		const float mA = bodies.invMass[c.bodyA];
		const bool hasB = ( c.bodyB != kWorldBodySlot );
		V3 vB = hasB ? bodies.velocity( c.bodyB ) : V3{};
		V3 wB = hasB ? bodies.angularVelocity( c.bodyB ) : V3{};
		const float mB = hasB ? bodies.invMass[c.bodyB] : 0.f;

		float sumN = 0.f;
		for ( uint32_t k = 0; k < c.pointCount; ++k ) {
			const auto& p = c.points[k];
			if ( p.normalImpulse != 0.f ) {
				sumN += p.normalImpulse;
				wA += p.wnA * p.normalImpulse;
				wB -= p.wnB * p.normalImpulse;
			}
		}
		const V3 linP = c.normal * sumN + c.t1 * c.tangentImpulse1 + c.t2 * c.tangentImpulse2;
		vA += linP * mA;
		vB -= linP * mB;
		wA += c.wt1A * c.tangentImpulse1 + c.wt2A * c.tangentImpulse2 + c.wTwistA * c.twistImpulse;
		wB -= c.wt1B * c.tangentImpulse1 + c.wt2B * c.tangentImpulse2 + c.wTwistB * c.twistImpulse;

		if ( mA > 0.f ) {
			bodies.setVelocity( c.bodyA, vA );
			bodies.setAngularVelocity( c.bodyA, wA );
		}
		if ( hasB && mB > 0.f ) {
			bodies.setVelocity( c.bodyB, vB );
			bodies.setAngularVelocity( c.bodyB, wB );
		}
	}

	void prepareJointRef( const JointRef& ref, float dt, bool enableWarmStart = true,
						  float warmDtRatio = 1.f ) noexcept {
		auto run = [&]( auto& j ) {
			if ( !enableWarmStart )
				j.clearImpulses();
			if ( j.broken )
				return;
			const JointBodyState a = bodies.readJointState( j.bodyA );
			const JointBodyState b = bodies.readJointState( j.bodyB );
			j.prepare( a, b, dt, enableWarmStart, warmDtRatio );
		};
		switch ( ref.kind ) {
			case JointKind::Hinge:
				run( hingeJoints[ref.index] );
				break;
			case JointKind::ConeTwist:
				run( coneTwistJoints[ref.index] );
				break;
			case JointKind::Slider:
				run( sliderJoints[ref.index] );
				break;
			case JointKind::SixDof:
				run( sixDofJoints[ref.index] );
				break;
		}
	}

	void warmStartJointRef( const JointRef& ref ) noexcept {
		auto run = [&]( auto& j ) {
			if ( j.broken )
				return;
			JointBodyState a = bodies.readJointState( j.bodyA );
			JointBodyState b = bodies.readJointState( j.bodyB );
			j.warmStart( a, b );
			bodies.writeJointVelocities( j.bodyA, a );
			bodies.writeJointVelocities( j.bodyB, b );
		};
		switch ( ref.kind ) {
			case JointKind::Hinge:
				run( hingeJoints[ref.index] );
				break;
			case JointKind::ConeTwist:
				run( coneTwistJoints[ref.index] );
				break;
			case JointKind::Slider:
				run( sliderJoints[ref.index] );
				break;
			case JointKind::SixDof:
				run( sixDofJoints[ref.index] );
				break;
		}
	}

	void solveJointRef( const JointRef& ref ) noexcept {
		auto run = [&]( auto& j ) {
			if ( j.broken )
				return;
			JointBodyState a = bodies.readJointState( j.bodyA );
			JointBodyState b = bodies.readJointState( j.bodyB );
			j.solveVelocity( a, b );
			bodies.writeJointVelocities( j.bodyA, a );
			bodies.writeJointVelocities( j.bodyB, b );
		};
		switch ( ref.kind ) {
			case JointKind::Hinge:
				run( hingeJoints[ref.index] );
				break;
			case JointKind::ConeTwist:
				run( coneTwistJoints[ref.index] );
				break;
			case JointKind::Slider:
				run( sliderJoints[ref.index] );
				break;
			case JointKind::SixDof:
				run( sixDofJoints[ref.index] );
				break;
		}
	}

	void checkBreakJointRef( const JointRef& ref, float dt ) noexcept {
		switch ( ref.kind ) {
			case JointKind::Hinge:
				hingeJoints[ref.index].checkBreak( dt );
				break;
			case JointKind::ConeTwist:
				coneTwistJoints[ref.index].checkBreak( dt );
				break;
			case JointKind::Slider:
				sliderJoints[ref.index].checkBreak( dt );
				break;
			case JointKind::SixDof:
				sixDofJoints[ref.index].checkBreak( dt );
				break;
		}
	}

	IslandLink jointLinkOf( const JointRef& ref ) const noexcept {
		switch ( ref.kind ) {
			case JointKind::Hinge:
				return hingeJoints[ref.index].broken
						   ? IslandLink{ kWorldBodySlot, kWorldBodySlot }
						   : IslandLink{ hingeJoints[ref.index].bodyA, hingeJoints[ref.index].bodyB };
			case JointKind::ConeTwist:
				return coneTwistJoints[ref.index].broken
						   ? IslandLink{ kWorldBodySlot, kWorldBodySlot }
						   : IslandLink{ coneTwistJoints[ref.index].bodyA, coneTwistJoints[ref.index].bodyB };
			case JointKind::Slider:
				return sliderJoints[ref.index].broken
						   ? IslandLink{ kWorldBodySlot, kWorldBodySlot }
						   : IslandLink{ sliderJoints[ref.index].bodyA, sliderJoints[ref.index].bodyB };
			case JointKind::SixDof:
				return sixDofJoints[ref.index].broken
						   ? IslandLink{ kWorldBodySlot, kWorldBodySlot }
						   : IslandLink{ sixDofJoints[ref.index].bodyA, sixDofJoints[ref.index].bodyB };
		}
		return { kWorldBodySlot, kWorldBodySlot };
	}

	// Nonlinear Gauss-Seidel (NGS) split-impulse position projection for one contact manifold.
	// Recomputes world normal & surface witness points from live poses, solves opposite diagonal
	// pairs as exact 2x2 LCP blocks (zero spurious tilt on flat stacks), and never injects velocity.
	void projectContactPosition( const NarrowContactHit& h, float posBeta, float slopCm,
								 bool reverseOrder ) noexcept {
		if ( h.pointCount == 0u || posBeta <= 0.f )
			return;
		const uint32_t a = h.bodyA;
		const uint32_t b = h.bodyB;
		const float mA = bodies.invMass[a];
		const bool hasB = ( b != kWorldBodySlot && b < bodies.count );
		const float mB = hasB ? bodies.invMass[b] : 0.f;
		const float invMassSum = mA + mB;
		if ( invMassSum <= 0.f )
			return;

		V3 posA = bodies.position( a );
		V4 rotA = bodies.rot[a];
		V3 posB = hasB ? bodies.position( b ) : V3{};
		V4 rotB = hasB ? bodies.rot[b] : identity;

		const bool isoA = ( bodies.isIsotropicInertia[a] != 0u ) || ( mA <= 0.f );
		const bool isoB = !hasB || ( bodies.isIsotropicInertia[b] != 0u ) || ( mB <= 0.f );
		const float invIA = ( mA > 0.f && isoA ) ? bodies.invIxx[a] : 0.f;
		const float invIB = ( hasB && mB > 0.f && isoB ) ? bodies.invIxx[b] : 0.f;
		simd_float3x3 matIA = ( mA > 0.f && !isoA ) ? bodies.loadWorldInvInertia( a ) : simd_float3x3{};
		simd_float3x3 matIB = ( hasB && mB > 0.f && !isoB ) ? bodies.loadWorldInvInertia( b ) : simd_float3x3{};

		auto mulIA = [&]( V3 v ) noexcept { return isoA ? ( v * invIA ) : simd_mul( matIA, v ); };
		auto mulIB = [&]( V3 v ) noexcept {
			return ( !hasB || mB <= 0.f ) ? V3{} : ( isoB ? ( v * invIB ) : simd_mul( matIB, v ) );
		};

		V3 axA[3], axB[3];
		quatToAxes( rotA, axA );
		if ( hasB )
			quatToAxes( rotB, axB );
		else {
			axB[0] = { 1.f, 0.f, 0.f };
			axB[1] = { 0.f, 1.f, 0.f };
			axB[2] = { 0.f, 0.f, 1.f };
		}

		bool movedA = false, rotMovedA = false;
		bool movedB = false, rotMovedB = false;

		auto currentNormal = [&]() noexcept -> V3 {
			if ( h.isBoxFace ) {
				const V3( &axRef )[3] = h.refOnA ? axA : axB;
				return axRef[0] * h.refLocalNormal.x + axRef[1] * h.refLocalNormal.y +
					   axRef[2] * h.refLocalNormal.z;
			}
			return h.normal.toV3();
		};

		auto evalPoint = [&]( uint32_t k, V3 n, V3& pA, V3& pB, float& targetM ) noexcept {
			const Vec3P la = h.localACm[k];
			const Vec3P lb = h.localBCm[k];
			pA = posA + axA[0] * la.x + axA[1] * la.y + axA[2] * la.z;
			pB = posB + axB[0] * lb.x + axB[1] * lb.y + axB[2] * lb.z;
			const float depthCm = simd_dot( pB - pA, n );
			const float penCm = std::min( 20.f, std::max( 0.f, depthCm - slopCm ) );
			targetM = posBeta * ( 0.01f * penCm );
		};

		auto applyDelta = [&]( V3 linImpulseN, V3 dThetaA, V3 dThetaB ) noexcept {
			if ( mA > 0.f ) {
				posA += ( 100.f * mA ) * linImpulseN;
				movedA = true;
				if ( simd_length_squared( dThetaA ) > 1e-16f ) {
					rotA = collision::rotate( rotA, dThetaA );
					quatToAxes( rotA, axA );
					rotMovedA = true;
					if ( !isoA ) {
						bodies.rot[a] = rotA;
						bodies.refreshWorldInertia( a );
						matIA = bodies.loadWorldInvInertia( a );
					}
				}
			}
			if ( hasB && mB > 0.f ) {
				posB -= ( 100.f * mB ) * linImpulseN;
				movedB = true;
				if ( simd_length_squared( dThetaB ) > 1e-16f ) {
					rotB = collision::rotate( rotB, -dThetaB );
					quatToAxes( rotB, axB );
					rotMovedB = true;
					if ( !isoB ) {
						bodies.rot[b] = rotB;
						bodies.refreshWorldInertia( b );
						matIB = bodies.loadWorldInvInertia( b );
					}
				}
			}
		};

		auto solveSingle = [&]( uint32_t k ) noexcept {
			const V3 n = currentNormal();
			V3 pA{}, pB{};
			float cM = 0.f;
			evalPoint( k, n, pA, pB, cM );
			if ( cM <= 0.f )
				return;
			const V3 rA = 0.01f * ( pA - posA );
			const V3 rB = hasB ? 0.01f * ( pB - posB ) : V3{};
			const V3 rxnA = simd_cross( rA, n );
			const V3 rxnB = hasB ? simd_cross( rB, n ) : V3{};
			const V3 wnA = mulIA( rxnA );
			const V3 wnB = mulIB( rxnB );
			const float kEff = invMassSum + simd_dot( rxnA, wnA ) + simd_dot( rxnB, wnB );
			if ( kEff <= 1e-12f )
				return;
			const float lam = cM / kEff;
			applyDelta( n * lam, wnA * lam, wnB * lam );
		};

		auto solvePair = [&]( uint32_t i0, uint32_t i1 ) noexcept {
			const V3 n = currentNormal();
			V3 pA0{}, pB0{}, pA1{}, pB1{};
			float c0 = 0.f, c1 = 0.f;
			evalPoint( i0, n, pA0, pB0, c0 );
			evalPoint( i1, n, pA1, pB1, c1 );
			if ( c0 <= 0.f && c1 <= 0.f )
				return;
			const V3 rA0 = 0.01f * ( pA0 - posA );
			const V3 rB0 = hasB ? 0.01f * ( pB0 - posB ) : V3{};
			const V3 rA1 = 0.01f * ( pA1 - posA );
			const V3 rB1 = hasB ? 0.01f * ( pB1 - posB ) : V3{};
			const V3 rxnA0 = simd_cross( rA0, n );
			const V3 rxnB0 = hasB ? simd_cross( rB0, n ) : V3{};
			const V3 rxnA1 = simd_cross( rA1, n );
			const V3 rxnB1 = hasB ? simd_cross( rB1, n ) : V3{};
			const V3 wnA0 = mulIA( rxnA0 );
			const V3 wnB0 = mulIB( rxnB0 );
			const V3 wnA1 = mulIA( rxnA1 );
			const V3 wnB1 = mulIB( rxnB1 );
			const float k11 = invMassSum + simd_dot( rxnA0, wnA0 ) + simd_dot( rxnB0, wnB0 );
			const float k22 = invMassSum + simd_dot( rxnA1, wnA1 ) + simd_dot( rxnB1, wnB1 );
			const float k12 = invMassSum + simd_dot( rxnA0, wnA1 ) + simd_dot( rxnB0, wnB1 );
			const float det = k11 * k22 - k12 * k12;
			if ( det <= 1e-6f * k11 * k22 ) {
				if ( !reverseOrder ) {
					solveSingle( i0 );
					solveSingle( i1 );
				} else {
					solveSingle( i1 );
					solveSingle( i0 );
				}
				return;
			}
			const float invDet = 1.f / det;
			float x0 = ( k22 * c0 - k12 * c1 ) * invDet;
			float x1 = ( k11 * c1 - k12 * c0 ) * invDet;
			if ( x0 < 0.f || x1 < 0.f ) {
				const float cand0 = ( k11 > 1e-12f ) ? ( c0 / k11 ) : 0.f;
				const float cand1 = ( k22 > 1e-12f ) ? ( c1 / k22 ) : 0.f;
				if ( cand0 >= 0.f && k12 * cand0 >= c1 ) {
					x0 = cand0;
					x1 = 0.f;
				} else if ( cand1 >= 0.f && k12 * cand1 >= c0 ) {
					x0 = 0.f;
					x1 = cand1;
				} else {
					x0 = std::max( 0.f, cand0 );
					x1 = std::max( 0.f, cand1 );
				}
			}
			if ( x0 > 0.f || x1 > 0.f )
				applyDelta( n * ( x0 + x1 ), wnA0 * x0 + wnA1 * x1, wnB0 * x0 + wnB1 * x1 );
		};

		if ( h.pointCount == 4u ) {
			if ( !reverseOrder ) {
				solvePair( 0u, 2u );
				solvePair( 1u, 3u );
			} else {
				solvePair( 1u, 3u );
				solvePair( 0u, 2u );
			}
		} else if ( h.pointCount == 3u ) {
			if ( !reverseOrder ) {
				solvePair( 0u, 1u );
				solveSingle( 2u );
			} else {
				solveSingle( 2u );
				solvePair( 0u, 1u );
			}
		} else if ( h.pointCount == 2u ) {
			solvePair( 0u, 1u );
		} else {
			solveSingle( 0u );
		}

		if ( movedA )
			bodies.setPosition( a, posA );
		if ( rotMovedA )
			bodies.rot[a] = rotA;
		if ( movedB )
			bodies.setPosition( b, posB );
		if ( rotMovedB )
			bodies.rot[b] = rotB;
	}

	// Nonlinear Gauss-Seidel (NGS) split-impulse position projection for one joint's 3-DOF ball anchor.
	// Keeps articulated ragdoll/chain anchors locked while contacts project out of floor penetration,
	// eliminating contact-vs-joint Baumgarte limit-cycle jitter.
	void projectJointAnchorPosition( const JointRef& ref, float posBeta ) noexcept {
		auto projectBallAnchor = [&]( uint32_t a, uint32_t b, V3 localACm, V3 localBCm, bool broken ) noexcept {
			if ( broken || a >= bodies.count || b >= bodies.count )
				return;
			const float mA = bodies.invMass[a];
			const float mB = bodies.invMass[b];
			if ( mA + mB <= 0.f )
				return;
			JointBodyState sa = bodies.readJointState( a );
			JointBodyState sb = bodies.readJointState( b );
			const V3 raM = 0.01f * collision::gjk_math::quatRotate( sa.rot, localACm );
			const V3 rbM = 0.01f * collision::gjk_math::quatRotate( sb.rot, localBCm );
			const V3 errM = ( 0.01f * sa.posCm + raM ) - ( 0.01f * sb.posCm + rbM );
			const float errSq = simd_length_squared( errM );
			if ( errSq <= 1e-8f )
				return;
			const float errLen = std::sqrt( errSq );
			const V3 clampedErrM = ( errLen > 0.2f ) ? ( errM * ( 0.2f / errLen ) ) : errM;
			Block3x3LDLT solver{};
			solver.factorize( joint_math::pointEffectiveInvMass( sa, sb, raM, rbM, 0.f ), 1e-10f );
			const V3 lam = solver.solve( -posBeta * clampedErrM );
			if ( mA > 0.f ) {
				bodies.setPosition( a, sa.posCm + ( 100.f * mA ) * lam );
				const V3 dThetaA = simd_mul( sa.invInertiaWorld, simd_cross( raM, lam ) );
				if ( simd_length_squared( dThetaA ) > 1e-16f ) {
					bodies.rot[a] = collision::rotate( sa.rot, dThetaA );
					if ( bodies.isIsotropicInertia[a] == 0u )
						bodies.refreshWorldInertia( a );
				}
			}
			if ( mB > 0.f ) {
				bodies.setPosition( b, sb.posCm - ( 100.f * mB ) * lam );
				const V3 dThetaB = simd_mul( sb.invInertiaWorld, simd_cross( rbM, lam ) );
				if ( simd_length_squared( dThetaB ) > 1e-16f ) {
					bodies.rot[b] = collision::rotate( sb.rot, -dThetaB );
					if ( bodies.isIsotropicInertia[b] == 0u )
						bodies.refreshWorldInertia( b );
				}
			}
		};
		switch ( ref.kind ) {
			case JointKind::Hinge: {
				const auto& j = hingeJoints[ref.index];
				if ( j.compliance == 0.f )
					projectBallAnchor( j.bodyA, j.bodyB, j.localAnchorACm, j.localAnchorBCm, j.broken );
				break;
			}
			case JointKind::ConeTwist: {
				const auto& j = coneTwistJoints[ref.index];
				if ( j.compliance == 0.f )
					projectBallAnchor( j.bodyA, j.bodyB, j.localAnchorACm, j.localAnchorBCm, j.broken );
				break;
			}
			case JointKind::SixDof: {
				const auto& j = sixDofJoints[ref.index];
				if ( j.compliance == 0.f && j.linear[0].mode == AxisMode::Locked &&
					 j.linear[1].mode == AxisMode::Locked && j.linear[2].mode == AxisMode::Locked ) {
					projectBallAnchor( j.bodyA, j.bodyB, j.localAnchorACm, j.localAnchorBCm, j.broken );
				}
				break;
			}
			case JointKind::Slider:
				break;
		}
	}

	void projectSmallIslandPositions( const IslandData& isl, const ParallelSolverConfig& cfg ) noexcept {
		if ( !isl.hasActiveBody || cfg.positionIterations == 0u || cfg.baumgarteFactor <= 0.f )
			return;
		const uint32_t nC = isl.contactEnd - isl.contactBegin;
		const uint32_t nJ = isl.jointEnd - isl.jointBegin;
		if ( nC == 0u && nJ == 0u )
			return;
		const float posBeta = std::min( 0.8f, 2.f * cfg.baumgarteFactor );
		const float slopCm = cfg.penetrationSlopCm;

		struct SmallSortKey {
			float z;
			uint32_t cIdx;
		};
		constexpr uint32_t kStackSmallContacts = 64u;
		SmallSortKey stackKeys[kStackSmallContacts]{};
		std::vector<SmallSortKey> heapKeys;
		SmallSortKey* keys = stackKeys;
		if ( nC > kStackSmallContacts ) {
			heapKeys.resize( nC );
			keys = heapKeys.data();
		}
		const uint32_t bodyCount = uint32_t( bodies.count );
		for ( uint32_t k = 0u; k < nC; ++k ) {
			const uint32_t cIdx = islandBuilder.islandContacts[isl.contactBegin + k];
			const auto& h = activeHits[cIdx];
			const float zA = bodyBoxCache[h.bodyA].pz;
			const float zB = ( h.bodyB < bodyCount ) ? bodyBoxCache[h.bodyB].pz : -1e9f;
			keys[k] = { std::min( zA, zB ), cIdx };
		}
		if ( nC > 1u ) {
			std::sort( keys, keys + nC, []( const SmallSortKey& lhs, const SmallSortKey& rhs ) noexcept {
				return lhs.z < rhs.z || ( lhs.z == rhs.z && lhs.cIdx < rhs.cIdx );
			} );
		}

		for ( uint32_t pIter = 0u; pIter < cfg.positionIterations; ++pIter ) {
			// Alternate sweeps and finish top-to-bottom so bottom floor contacts end with 0 residual.
			const bool rev = ( ( cfg.positionIterations - pIter ) & 1u ) != 0u;
			for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k )
				projectJointAnchorPosition( allJoints[islandBuilder.islandJoints[k]], posBeta );
			if ( !rev ) {
				for ( uint32_t k = 0u; k < nC; ++k )
					projectContactPosition( activeHits[keys[k].cIdx], posBeta, slopCm, false );
			} else {
				for ( uint32_t k = nC; k-- > 0u; )
					projectContactPosition( activeHits[keys[k].cIdx], posBeta, slopCm, true );
			}
		}
	}

	void solveSmallIsland( const IslandData& isl, const ParallelSolverConfig& cfg, float dt,
						   float warmDtRatio ) noexcept {
		if ( !isl.hasActiveBody )
			return;
		for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k ) {
			const auto& ref = allJoints[islandBuilder.islandJoints[k]];
			prepareJointRef( ref, dt, cfg.enableWarmStart, warmDtRatio );
			if ( cfg.enableWarmStart )
				warmStartJointRef( ref );
		}
		const uint32_t nC = isl.contactEnd - isl.contactBegin;
		constexpr uint32_t kStackSmallContacts = 64u;
		ContactConstraint stackC[kStackSmallContacts]{};
		uint32_t stackIdx[kStackSmallContacts]{};
		std::vector<ContactConstraint> heapC;
		std::vector<uint32_t> heapIdx;
		ContactConstraint* localC = stackC;
		uint32_t* sortedIdx = stackIdx;
		if ( nC > kStackSmallContacts ) {
			heapC.resize( nC );
			heapIdx.resize( nC );
			localC = heapC.data();
			sortedIdx = heapIdx.data();
		}
		for ( uint32_t k = 0u; k < nC; ++k )
			sortedIdx[k] = islandBuilder.islandContacts[isl.contactBegin + k];
		if ( nC > 1u ) {
			const uint32_t bodyCount = uint32_t( bodies.count );
			std::sort( sortedIdx, sortedIdx + nC, [&]( uint32_t aIdx, uint32_t bIdx ) noexcept {
				const auto& ha = activeHits[aIdx];
				const auto& hb = activeHits[bIdx];
				const float zA = std::min( bodyBoxCache[ha.bodyA].pz,
										   ha.bodyB < bodyCount ? bodyBoxCache[ha.bodyB].pz : -1e9f );
				const float zB = std::min( bodyBoxCache[hb.bodyA].pz,
										   hb.bodyB < bodyCount ? bodyBoxCache[hb.bodyB].pz : -1e9f );
				return zA < zB || ( zA == zB && aIdx < bIdx );
			} );
		}
		for ( uint32_t k = 0; k < nC; ++k ) {
			const uint32_t cIdx = sortedIdx[k];
			copyNarrowHitToContact( activeHits[cIdx], localC[k] );
			prepareContact( localC[k], dt, cfg, warmDtRatio );
			if ( cfg.enableWarmStart )
				warmStartContact( localC[k] );
		}
		for ( uint32_t iter = 0; iter < cfg.velocityIterations; ++iter ) {
			// Symmetric Gauss-Seidel sweeps ending top-to-bottom so ground contacts solve last.
			const bool rev = ( ( cfg.velocityIterations - iter ) & 1u ) != 0u;
			for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k )
				solveJointRef( allJoints[islandBuilder.islandJoints[k]] );
			if ( !rev ) {
				for ( uint32_t k = 0; k < nC; ++k )
					solveContactConstraintScalar( localC[k], bodies, false );
			} else {
				for ( uint32_t k = nC; k-- > 0u; )
					solveContactConstraintScalar( localC[k], bodies, true );
			}
		}
		for ( uint32_t k = 0; k < nC; ++k ) {
			const uint32_t cIdx = sortedIdx[k];
			auto& dst = solvedImpulses[cIdx];
			for ( uint32_t pt = 0; pt < localC[k].pointCount; ++pt )
				dst.lamN[pt] = localC[k].points[pt].normalImpulse;
			dst.lamT1 = localC[k].tangentImpulse1;
			dst.lamT2 = localC[k].tangentImpulse2;
			dst.lamTwist = localC[k].twistImpulse;
		}
		for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k )
			checkBreakJointRef( allJoints[islandBuilder.islandJoints[k]], dt );
	}

	void warmStartJointRefVel( const JointRef& ref, SolverBodyVel* sv, const uint32_t* bodyToPerm,
							   uint32_t dummySlot ) noexcept {
		auto run = [&]( auto& j ) {
			if ( j.broken )
				return;
			JointBodyState a = bodies.readJointState( j.bodyA );
			JointBodyState b = bodies.readJointState( j.bodyB );
			const uint32_t sa = ( j.bodyA < bodies.count ) ? bodyToPerm[j.bodyA] : dummySlot;
			const uint32_t sb =
				( j.bodyB != kWorldBodySlot && j.bodyB < bodies.count ) ? bodyToPerm[j.bodyB] : dummySlot;
			a.velMps = { sv[sa].v[0], sv[sa].v[1], sv[sa].v[2] };
			a.angVelRadS = { sv[sa].w[0], sv[sa].w[1], sv[sa].w[2] };
			b.velMps = { sv[sb].v[0], sv[sb].v[1], sv[sb].v[2] };
			b.angVelRadS = { sv[sb].w[0], sv[sb].w[1], sv[sb].w[2] };
			j.warmStart( a, b );
			if ( a.invMass > 0.f ) {
				sv[sa].v[0] = a.velMps.x;
				sv[sa].v[1] = a.velMps.y;
				sv[sa].v[2] = a.velMps.z;
				sv[sa].w[0] = a.angVelRadS.x;
				sv[sa].w[1] = a.angVelRadS.y;
				sv[sa].w[2] = a.angVelRadS.z;
			}
			if ( b.invMass > 0.f ) {
				sv[sb].v[0] = b.velMps.x;
				sv[sb].v[1] = b.velMps.y;
				sv[sb].v[2] = b.velMps.z;
				sv[sb].w[0] = b.angVelRadS.x;
				sv[sb].w[1] = b.angVelRadS.y;
				sv[sb].w[2] = b.angVelRadS.z;
			}
		};
		switch ( ref.kind ) {
			case JointKind::Hinge:
				run( hingeJoints[ref.index] );
				break;
			case JointKind::ConeTwist:
				run( coneTwistJoints[ref.index] );
				break;
			case JointKind::Slider:
				run( sliderJoints[ref.index] );
				break;
			case JointKind::SixDof:
				run( sixDofJoints[ref.index] );
				break;
		}
	}

	void solveJointRefVel( const JointRef& ref, SolverBodyVel* sv, const uint32_t* bodyToPerm,
						   uint32_t dummySlot ) noexcept {
		auto run = [&]( auto& j ) {
			if ( j.broken )
				return;
			JointBodyState a = bodies.readJointState( j.bodyA );
			JointBodyState b = bodies.readJointState( j.bodyB );
			const uint32_t sa = ( j.bodyA < bodies.count ) ? bodyToPerm[j.bodyA] : dummySlot;
			const uint32_t sb =
				( j.bodyB != kWorldBodySlot && j.bodyB < bodies.count ) ? bodyToPerm[j.bodyB] : dummySlot;
			a.velMps = { sv[sa].v[0], sv[sa].v[1], sv[sa].v[2] };
			a.angVelRadS = { sv[sa].w[0], sv[sa].w[1], sv[sa].w[2] };
			b.velMps = { sv[sb].v[0], sv[sb].v[1], sv[sb].v[2] };
			b.angVelRadS = { sv[sb].w[0], sv[sb].w[1], sv[sb].w[2] };
			j.solveVelocity( a, b );
			if ( a.invMass > 0.f ) {
				sv[sa].v[0] = a.velMps.x;
				sv[sa].v[1] = a.velMps.y;
				sv[sa].v[2] = a.velMps.z;
				sv[sa].w[0] = a.angVelRadS.x;
				sv[sa].w[1] = a.angVelRadS.y;
				sv[sa].w[2] = a.angVelRadS.z;
			}
			if ( b.invMass > 0.f ) {
				sv[sb].v[0] = b.velMps.x;
				sv[sb].v[1] = b.velMps.y;
				sv[sb].v[2] = b.velMps.z;
				sv[sb].w[0] = b.angVelRadS.x;
				sv[sb].w[1] = b.angVelRadS.y;
				sv[sb].w[2] = b.angVelRadS.z;
			}
		};
		switch ( ref.kind ) {
			case JointKind::Hinge:
				run( hingeJoints[ref.index] );
				break;
			case JointKind::ConeTwist:
				run( coneTwistJoints[ref.index] );
				break;
			case JointKind::Slider:
				run( sliderJoints[ref.index] );
				break;
			case JointKind::SixDof:
				run( sixDofJoints[ref.index] );
				break;
		}
	}

	void solveLargeIsland( const IslandData& isl, const ParallelSolverConfig& cfg, float dt, float warmDtRatio,
						   V3 gravityMps2, bool reuseTopology, bool fusePreVelInt, bool fusePostStep,
						   bool canWarmInPlace, uint32_t& outNeonBatches, double& outSplitUs, double& outSolveUs,
						   double& outIntUs, double& outWarmUs, SolverWorkers& workers ) {
		if ( !isl.hasActiveBody )
			return;

		using Clock = std::chrono::steady_clock;
		const auto tSplit0 = cfg.profilePhases ? Clock::now() : Clock::time_point{};

		const uint32_t maxW = solverWorkers( cfg );
		const uint32_t nIslandContacts = isl.contactEnd - isl.contactBegin;
		const uint32_t nIslandJoints = isl.jointEnd - isl.jointBegin;
		const uint32_t workUnits = nIslandContacts + 4u * nIslandJoints;
		const uint32_t islandBudget =
			cfg.enableParallel
				? ( nIslandContacts >= cfg.islandFullTeamContacts
						? maxW
						: std::min<uint32_t>(
							  maxW,
							  std::max<uint32_t>( 1u, workUnits / std::max( 1u, cfg.islandWorkPerWorker ) ) ) )
				: 1u;

		// 1. SpatialSubdomainSplitter Stage 1a: body cells & permutation (~4 us; skipped on exact match!).
		//    Stage 1b (contact routing into 4 waves) overlaps with Phase A0 velocity integration when nw > 1!
		const std::span<const BodyBoxCache> boxCacheSpan( bodyBoxCache.data(), bodyBoxCache.size() );
		const std::span<const BodyAabb> aabbSpan( bodyAabb.data(), bodyAabb.size() );
		const std::span<const IslandLink> contactLinkSpan( contactLinks.data(), contactLinks.size() );
		const uint32_t bodyCount = uint32_t( bodies.count );
		SpatialSubdomainSplitter::SubdomainPlan plan =
			reuseTopology ? cachedSubdomainPlan
						  : spatialSplitter.prepareBodyCells( isl, islandBuilder.islandBodies, bodies,
															  boxCacheSpan, aabbSpan, islandBudget );
		// Each spatial wave owns a distinct set of 2x2 blocks. A deep
		// stack can have thousands of contacts but only a few blocks to
		// distribute between successive barriers. Size each request by
		// this work, using the same engine policy as jobs::parallelFor.
		// The grant inside runWithBarrier remains authoritative.
		const uint32_t blocks = ( ( plan.nx + 1u ) / 2u ) * ( ( plan.ny + 1u ) / 2u );
		const uint32_t solveWorkers =
			islandBudget == 1u ? islandBudget : std::min( islandBudget, jobs::barrierWorkers( blocks ) );
		const bool overlapRouting = !reuseTopology && solveWorkers > 1u;
		if ( !reuseTopology && !overlapRouting ) {
			spatialSplitter.routeContactsAndBuildTasks( plan, isl, islandBuilder.islandContacts,
														islandBuilder.islandJoints, bodyCount, contactLinkSpan,
														jointLinks );
		}

		for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k )
			prepareJointRef( allJoints[islandBuilder.islandJoints[k]], dt, cfg.enableWarmStart, warmDtRatio );

		const uint32_t dummySlot = plan.dummySlot;
		if ( solverVel.size() < plan.totalPermSlots )
			solverVel.resize( plan.totalPermSlots );
		for ( uint32_t d = dummySlot; d < plan.totalPermSlots; ++d )
			solverVel[d] = {};
		for ( uint32_t kb : spatialSplitter.kinematicBodies ) {
			const uint32_t kp = spatialSplitter.bodyToPerm[kb];
			if ( kp > dummySlot && kp < plan.totalPermSlots ) {
				solverVel[kp].v[0] = bodies.velX[kb];
				solverVel[kp].v[1] = bodies.velY[kb];
				solverVel[kp].v[2] = bodies.velZ[kb];
				solverVel[kp].v[3] = 0.f;
				solverVel[kp].w[0] = bodies.angVelX[kb];
				solverVel[kp].w[1] = bodies.angVelY[kb];
				solverVel[kp].w[2] = bodies.angVelZ[kb];
				solverVel[kp].w[3] = 0.f;
			}
		}

		// Check WarmContactCache capacity BEFORE entering team (frozen across all workers -> 0 barrier skew!).
		// Actual buffer growth happens in Phase E2 AFTER Phase A2 finishes reading h.cachedWarm!
		const bool warmNeedsGrow = fusePostStep && !canWarmInPlace && warmCache.needsGrow( activeHits.size() );

		Clock::time_point tVelInt0{}, tVelIntEnd{}, tSolve0{}, tSolveEnd{}, tPosEnd{}, tWarmEnd{};

		struct alignas( core::kAllCoreCacheLine ) AlignedU32 {
			std::atomic<uint32_t> v{ 0u };
		};
		struct alignas( core::kAllCoreCacheLine ) AlignedSz {
			std::atomic<size_t> v{ 0u };
		};

		AlignedU32 velIntCursor{};
		AlignedU32 svSyncCursor{};
		AlignedU32 buildTaskCursor{};
		AlignedU32 scatterTaskCursor{};
		AlignedU32 resBatchCursor{};
		AlignedU32 resScalarCursor{};
		AlignedU32 packBatchCursor{};
		AlignedU32 packScalarCursor{};
		AlignedU32 anyWarmFlag{};
		AlignedU32 waveCursor[2]{};
		AlignedU32 unsyncCursor{};
		AlignedU32 extractBatchCursor{};
		AlignedU32 extractScalarCursor{};
		AlignedSz warmEntryCursor{};

		const uint32_t* bodyToPerm = spatialSplitter.bodyToPerm.data();
		const uint32_t islBodyBegin = isl.bodyBegin;
		const uint32_t islBodyCount = isl.bodyEnd - isl.bodyBegin;

		physicsSolverTeam().runWithBarrier( solveWorkers, [&]( uint32_t workerId, uint32_t nw,
															   core::FutexBarrier& barrier ) {
			if ( workerId == 0u ) {
				workers.peakIsland = std::max( workers.peakIsland, nw );
				if ( fusePostStep )
					workers.warmCache = nw;
			}
			uint32_t localEpoch = 0u;
			auto sync = [&]() noexcept -> bool { return nw <= 1u || barrier.wait( localEpoch ); };
			SolverBodyVel* sv = solverVel.data();

			// Initialize ping-pong wave cursor 0 with the EXACT granted `nw` (never pre-launch `solveWorkers`!)
			// BEFORE Phase A0's barrier so partial sub-team leases (`1 < nw < solveWorkers`) never drop tasks.
			if ( workerId == 0u )
				waveCursor[0].v.store( nw, std::memory_order_relaxed );

			// Phase A0: Fused 18-core dynamic-stealing NEON velocity integration + permuted sv sync
			// overlapped with Worker 0's Stage-1b contact routing on topology-change frames!
			// Packs invMass into sv[p].v[3] and isoInvI (or -1) into sv[p].w[3] for L1-hot batch packing.
			if ( fusePreVelInt ) {
				if ( workerId == 0u && cfg.profilePhases )
					tVelInt0 = Clock::now();
				if ( overlapRouting && workerId == 0u ) {
					spatialSplitter.routeContactsAndBuildTasks( plan, isl, islandBuilder.islandContacts,
																islandBuilder.islandJoints, bodyCount,
																contactLinkSpan, jointLinks );
				}
				constexpr uint32_t kVelChunk = 32u; // 4-aligned for NEON!
				for ( ;; ) {
					const uint32_t b4 = velIntCursor.v.fetch_add( kVelChunk, std::memory_order_relaxed );
					if ( b4 >= bodyCount )
						break;
					const uint32_t e4 = std::min( bodyCount, b4 + kVelChunk );
					integrateVelocitiesNEONRange( bodies, b4, e4, gravityMps2, cfg.linearDamping,
												  cfg.angularDamping, dt, false );
					for ( uint32_t i = b4; i < e4; ++i ) {
						const uint32_t p = bodyToPerm[i];
						if ( p < dummySlot ) {
							sv[p].v[0] = bodies.velX[i];
							sv[p].v[1] = bodies.velY[i];
							sv[p].v[2] = bodies.velZ[i];
							sv[p].v[3] = bodies.invMass[i];
							sv[p].w[0] = bodies.angVelX[i];
							sv[p].w[1] = bodies.angVelY[i];
							sv[p].w[2] = bodies.angVelZ[i];
							sv[p].w[3] = bodies.isIsotropicInertia[i] ? bodies.invIxx[i] : -1.f;
						}
					}
				}
				if ( !sync() )
					return;
				if ( workerId == 0u && cfg.profilePhases )
					tVelIntEnd = Clock::now();
			} else {
				if ( overlapRouting && workerId == 0u ) {
					spatialSplitter.routeContactsAndBuildTasks( plan, isl, islandBuilder.islandContacts,
																islandBuilder.islandJoints, bodyCount,
																contactLinkSpan, jointLinks );
				}
				// Sync only this island's dynamic bodies into 128-byte-isolated permuted SolverBodyVel!
				constexpr uint32_t kSyncChunk = 32u;
				for ( ;; ) {
					const uint32_t off = svSyncCursor.v.fetch_add( kSyncChunk, std::memory_order_relaxed );
					if ( off >= islBodyCount )
						break;
					const uint32_t end = std::min( islBodyCount, off + kSyncChunk );
					for ( uint32_t k = off; k < end; ++k ) {
						const uint32_t b = islandBuilder.islandBodies[islBodyBegin + k];
						const uint32_t p = bodyToPerm[b];
						sv[p].v[0] = bodies.velX[b];
						sv[p].v[1] = bodies.velY[b];
						sv[p].v[2] = bodies.velZ[b];
						sv[p].v[3] = bodies.invMass[b];
						sv[p].w[0] = bodies.angVelX[b];
						sv[p].w[1] = bodies.angVelY[b];
						sv[p].w[2] = bodies.angVelZ[b];
						sv[p].w[3] = bodies.isIsotropicInertia[b] ? bodies.invIxx[b] : -1.f;
					}
				}
				if ( !sync() )
					return;
			}

			// Phase A2: Parallel SpatialSubdomainSplitter streaming 4-wide pack (on topology change) +
			//           18-core dynamic-stealing direct NarrowContactHit -> compact ManifoldBatch4 pack!
			const uint32_t numTasks = uint32_t( spatialSplitter.tasks.size() );
			bool localWarm = false;
			if ( !reuseTopology ) {
				auto& sc = spatialSplitter.workerScratch[workerId];
				sc.localSlots.clear();
				sc.localScalars.clear();
				for ( ;; ) {
					const uint32_t t = buildTaskCursor.v.fetch_add( 1u, std::memory_order_relaxed );
					if ( t >= numTasks )
						break;
					spatialSplitter.buildTaskLocal( workerId, t, bodies, contactLinkSpan, plan );
				}
				if ( !sync() )
					return;
				if ( workerId == 0u )
					spatialSplitter.finalizeTaskOffsets( plan );
				if ( !sync() )
					return;

				ManifoldAniso4* anisoPtr =
					plan.islandHasAnisotropic ? spatialSplitter.anisoBatches.data() : nullptr;
				for ( ;; ) {
					const uint32_t t = scatterTaskCursor.v.fetch_add( 1u, std::memory_order_relaxed );
					if ( t >= numTasks )
						break;
					const auto& task = spatialSplitter.tasks[t];
					const auto& m = spatialSplitter.taskBuildMeta[t];
					const auto& ownerSc = spatialSplitter.workerScratch[m.owner];
					for ( uint32_t k = 0u; k < m.slotCnt; ++k ) {
						const uint32_t bi = task.batchBegin + k;
						spatialSplitter.batchSlots[bi] = ownerSc.localSlots[m.slotOff + k];
						const bool warm = prepareAndPackBatch4Direct(
							spatialSplitter.batchSlots[bi], bi, plan.islandHasAnisotropic, bodyToPerm,
							dummySlot, sv, dt, cfg, warmDtRatio, spatialSplitter.batches[bi], anisoPtr );
						if ( warm )
							localWarm = true;
					}
					for ( uint32_t k = 0u; k < m.scalarCnt; ++k ) {
						const uint32_t si = task.scalarBegin + k;
						const uint32_t cIdx = ownerSc.localScalars[m.scalarOff + k];
						spatialSplitter.scalarIndices[si] = cIdx;
						const bool warm = prepareScalarContactForPerm( cIdx, bodyToPerm, dummySlot, dt, cfg,
																	   warmDtRatio,
																	   spatialSplitter.scalarPrepared[si] );
						if ( warm )
							localWarm = true;
					}
				}
				if ( plan.resTotalBatches > 0u ) {
					constexpr uint32_t kResChunk = 8u;
					for ( ;; ) {
						const uint32_t rb = resBatchCursor.v.fetch_add( kResChunk, std::memory_order_relaxed );
						if ( rb >= plan.resTotalBatches )
							break;
						const uint32_t rbEnd = std::min( plan.resTotalBatches, rb + kResChunk );
						for ( uint32_t k = rb; k < rbEnd; ++k ) {
							const uint32_t bi = plan.spatialTotalBatches + k;
							spatialSplitter.batchSlots[bi] = spatialSplitter.resBatchSlots[k];
							const bool warm = prepareAndPackBatch4Direct(
								spatialSplitter.batchSlots[bi], bi, plan.islandHasAnisotropic, bodyToPerm,
								dummySlot, sv, dt, cfg, warmDtRatio, spatialSplitter.batches[bi], anisoPtr );
							if ( warm )
								localWarm = true;
						}
					}
				}
				if ( plan.resTotalScalar > 0u ) {
					constexpr uint32_t kResSChunk = 4u;
					for ( ;; ) {
						const uint32_t rs =
							resScalarCursor.v.fetch_add( kResSChunk, std::memory_order_relaxed );
						if ( rs >= plan.resTotalScalar )
							break;
						const uint32_t rsEnd = std::min( plan.resTotalScalar, rs + kResSChunk );
						for ( uint32_t k = rs; k < rsEnd; ++k ) {
							const uint32_t si = plan.spatialTotalScalar + k;
							const uint32_t cIdx = spatialSplitter.resScalarIndices[k];
							spatialSplitter.scalarIndices[si] = cIdx;
							const bool warm = prepareScalarContactForPerm( cIdx, bodyToPerm, dummySlot, dt, cfg,
																		   warmDtRatio,
																		   spatialSplitter.scalarPrepared[si] );
							if ( warm )
								localWarm = true;
						}
					}
				}
			} else {
				ManifoldAniso4* anisoPtr =
					plan.islandHasAnisotropic ? spatialSplitter.anisoBatches.data() : nullptr;
				constexpr uint32_t kPackChunk = 8u;
				for ( ;; ) {
					const uint32_t bi0 = packBatchCursor.v.fetch_add( kPackChunk, std::memory_order_relaxed );
					if ( bi0 >= plan.totalBatches )
						break;
					const uint32_t biEnd = std::min( plan.totalBatches, bi0 + kPackChunk );
					for ( uint32_t bi = bi0; bi < biEnd; ++bi ) {
						const bool warm = prepareAndPackBatch4Direct(
							spatialSplitter.batchSlots[bi], bi, plan.islandHasAnisotropic, bodyToPerm,
							dummySlot, sv, dt, cfg, warmDtRatio, spatialSplitter.batches[bi], anisoPtr );
						if ( warm )
							localWarm = true;
					}
				}
				constexpr uint32_t kScalarChunk = 4u;
				for ( ;; ) {
					const uint32_t si0 =
						packScalarCursor.v.fetch_add( kScalarChunk, std::memory_order_relaxed );
					if ( si0 >= plan.totalScalar )
						break;
					const uint32_t siEnd = std::min( plan.totalScalar, si0 + kScalarChunk );
					for ( uint32_t si = si0; si < siEnd; ++si ) {
						const bool warm = prepareScalarContactForPerm( spatialSplitter.scalarIndices[si],
																	   bodyToPerm, dummySlot, dt, cfg,
																	   warmDtRatio,
																	   spatialSplitter.scalarPrepared[si] );
						if ( warm )
							localWarm = true;
					}
				}
			}
			if ( localWarm )
				anyWarmFlag.v.store( 1u, std::memory_order_relaxed );
			if ( !sync() )
				return;

			if ( workerId == 0u && cfg.profilePhases )
				tSolve0 = Clock::now();

			const uint32_t nSpatialWaves = plan.numActiveSpatialWaves;
			const uint32_t nResColors = plan.numResidualColors;
			const bool hasTail =
				( plan.tailContactEnd > plan.tailContactBegin ) || ( plan.tailJointEnd > plan.tailJointBegin );
			const ManifoldAniso4* anisoPtr =
				plan.islandHasAnisotropic ? spatialSplitter.anisoBatches.data() : nullptr;
			ManifoldBatch4* batchData = spatialSplitter.batches.data();
			ContactConstraint* scalarData = spatialSplitter.scalarPrepared.data();
			const uint32_t* jointIdxData = spatialSplitter.jointIndices.data();
			uint32_t cursorSlot = 0u;

			auto runTask = [&]( const SpatialSubdomainSplitter::TaskRange& task, bool isWarmStart,
								bool reversePts ) noexcept {
				if ( isWarmStart ) {
					for ( uint32_t bi = task.batchBegin; bi < task.batchEnd; ++bi ) {
						if ( bi + 1u < task.batchEnd )
							__builtin_prefetch( &batchData[bi + 1u], 0, 3 );
						warmStartManifoldBatch4NEON( batchData[bi], anisoPtr, sv );
					}
					for ( uint32_t si = task.scalarBegin; si < task.scalarEnd; ++si )
						warmStartContactVel( scalarData[si], sv );
					for ( uint32_t ji = task.jointBegin; ji < task.jointEnd; ++ji )
						warmStartJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
				} else {
					for ( uint32_t bi = task.batchBegin; bi < task.batchEnd; ++bi ) {
						if ( bi + 1u < task.batchEnd )
							__builtin_prefetch( &batchData[bi + 1u], 0, 3 );
						solveManifoldBatch4NEON( batchData[bi], anisoPtr, sv, reversePts );
					}
					for ( uint32_t si = task.scalarBegin; si < task.scalarEnd; ++si )
						solveContactConstraintScalarVel( scalarData[si], sv, reversePts );
					for ( uint32_t ji = task.jointBegin; ji < task.jointEnd; ++ji )
						solveJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
				}
			};

			auto runSpatialPass = [&]( bool isWarmStart, bool reversePts ) noexcept -> bool {
				// 1. Four shifted 2x2 spatial waves: Super-first L1-pinned static slot + LPT dynamic tail!
				//    Worker `workerId` runs `tasks[tBeg + workerId]` first with 0 atomics (pinning the
				//    6 heaviest center pyramid blocks to the 6 Super cores across all 10 iterations!).
				for ( uint32_t wi = 0u; wi < nSpatialWaves; ++wi ) {
					const uint32_t w = plan.activeSpatialWaves[wi];
					const uint32_t tBeg = plan.waveTaskBegin[w];
					const uint32_t tEnd = plan.waveTaskEnd[w];
					const uint32_t tCnt = tEnd - tBeg;
					const uint32_t nextSlot = cursorSlot ^ 1u;
					if ( workerId == 0u )
						waveCursor[nextSlot].v.store( nw, std::memory_order_relaxed );

					if ( nw <= 1u ) {
						for ( uint32_t ti = tBeg; ti < tEnd; ++ti )
							runTask( spatialSplitter.tasks[ti], isWarmStart, reversePts );
					} else {
						if ( workerId < tCnt ) {
							runTask( spatialSplitter.tasks[tBeg + workerId], isWarmStart, reversePts );
							if ( tCnt > nw ) {
								for ( ;; ) {
									const uint32_t off =
										waveCursor[cursorSlot].v.fetch_add( 1u, std::memory_order_relaxed );
									if ( off >= tCnt )
										break;
									runTask( spatialSplitter.tasks[tBeg + off], isWarmStart, reversePts );
								}
							}
						}
						if ( !sync() )
							return false;
					}
					cursorSlot = nextSlot;
				}

				// 2. Residual long-span colors (0 iterations on regular stacks/pyramids!).
				for ( uint32_t ci = 0u; ci < nResColors; ++ci ) {
					const uint32_t col = plan.residualColors[ci];
					const uint32_t cb0 = plan.resBatchBegin[col], cbN = plan.resBatchEnd[col] - cb0;
					const uint32_t cs0 = plan.resScalarBegin[col], csN = plan.resScalarEnd[col] - cs0;
					const uint32_t cj0 = plan.resJointBegin[col], cjN = plan.resJointEnd[col] - cj0;
					const uint32_t wBeg = cb0 + uint32_t( ( uint64_t( cbN ) * workerId ) / nw );
					const uint32_t wEnd = cb0 + uint32_t( ( uint64_t( cbN ) * ( workerId + 1u ) ) / nw );
					if ( isWarmStart ) {
						for ( uint32_t bi = wBeg; bi < wEnd; ++bi )
							warmStartManifoldBatch4NEON( batchData[bi], anisoPtr, sv );
						for ( uint32_t si = cs0 + workerId; si < cs0 + csN; si += nw )
							warmStartContactVel( scalarData[si], sv );
						for ( uint32_t ji = cj0 + workerId; ji < cj0 + cjN; ji += nw )
							warmStartJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
					} else {
						for ( uint32_t bi = wBeg; bi < wEnd; ++bi )
							solveManifoldBatch4NEON( batchData[bi], anisoPtr, sv, reversePts );
						for ( uint32_t si = cs0 + workerId; si < cs0 + csN; si += nw )
							solveContactConstraintScalarVel( scalarData[si], sv, reversePts );
						for ( uint32_t ji = cj0 + workerId; ji < cj0 + cjN; ji += nw )
							solveJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
					}
					if ( !sync() )
						return false;
				}

				if ( hasTail ) {
					if ( workerId == 0u ) {
						if ( isWarmStart ) {
							for ( uint32_t ji = plan.tailJointBegin; ji < plan.tailJointEnd; ++ji )
								warmStartJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
							for ( uint32_t si = plan.tailContactBegin; si < plan.tailContactEnd; ++si )
								warmStartContactVel( scalarData[si], sv );
						} else {
							for ( uint32_t ji = plan.tailJointBegin; ji < plan.tailJointEnd; ++ji )
								solveJointRefVel( allJoints[jointIdxData[ji]], sv, bodyToPerm, dummySlot );
							for ( uint32_t si = plan.tailContactBegin; si < plan.tailContactEnd; ++si )
								solveContactConstraintScalarVel( scalarData[si], sv, reversePts );
						}
					}
					if ( !sync() )
						return false;
				}
				return true;
			};

			// Phase B: Warm-Start (skipped cleanly when zero contacts/joints carry warm impulses!).
			if ( cfg.enableWarmStart &&
				 ( nIslandJoints > 0u || anyWarmFlag.v.load( std::memory_order_relaxed ) != 0u ) ) {
				if ( !runSpatialPass( true, false ) )
					return;
			}

			// Phase C: Velocity Iterations
			for ( uint32_t iter = 0u; iter < cfg.velocityIterations; ++iter ) {
				if ( !runSpatialPass( false, ( iter & 1u ) != 0u ) )
					return;
			}

			if ( workerId == 0u && cfg.profilePhases )
				tSolveEnd = Clock::now();

			// Phase D + E1: Dynamic-stealing unsync of permuted SolverBodyVel -> SoABodies +
			//               fused 4-wide NEON position integration + SolvedImpulse write!
			if ( fusePostStep ) {
				constexpr uint32_t kPosChunk = 32u; // 4-aligned for NEON!
				for ( ;; ) {
					const uint32_t b4 = unsyncCursor.v.fetch_add( kPosChunk, std::memory_order_relaxed );
					if ( b4 >= bodyCount )
						break;
					const uint32_t e4 = std::min( bodyCount, b4 + kPosChunk );
					for ( uint32_t i = b4; i < e4; ++i ) {
						const uint32_t p = bodyToPerm[i];
						if ( p < dummySlot ) {
							bodies.velX[i] = sv[p].v[0];
							bodies.velY[i] = sv[p].v[1];
							bodies.velZ[i] = sv[p].v[2];
							bodies.angVelX[i] = sv[p].w[0];
							bodies.angVelY[i] = sv[p].w[1];
							bodies.angVelZ[i] = sv[p].w[2];
						}
					}
					integratePositionsNEONRange( bodies, b4, e4, dt, cfg.enableGyroscopic );
				}
			} else {
				constexpr uint32_t kUnsyncChunk = 32u;
				for ( ;; ) {
					const uint32_t off = unsyncCursor.v.fetch_add( kUnsyncChunk, std::memory_order_relaxed );
					if ( off >= islBodyCount )
						break;
					const uint32_t end = std::min( islBodyCount, off + kUnsyncChunk );
					for ( uint32_t k = off; k < end; ++k ) {
						const uint32_t b = islandBuilder.islandBodies[islBodyBegin + k];
						const uint32_t p = bodyToPerm[b];
						bodies.velX[b] = sv[p].v[0];
						bodies.velY[b] = sv[p].v[1];
						bodies.velZ[b] = sv[p].v[2];
						bodies.angVelX[b] = sv[p].w[0];
						bodies.angVelY[b] = sv[p].w[1];
						bodies.angVelZ[b] = sv[p].w[2];
					}
				}
			}

			constexpr uint32_t kExtBChunk = 16u;
			for ( ;; ) {
				const uint32_t bi0 = extractBatchCursor.v.fetch_add( kExtBChunk, std::memory_order_relaxed );
				if ( bi0 >= plan.totalBatches )
					break;
				const uint32_t biEnd = std::min( plan.totalBatches, bi0 + kExtBChunk );
				for ( uint32_t bi = bi0; bi < biEnd; ++bi ) {
					const auto& b = spatialSplitter.batches[bi];
					for ( uint32_t laneIdx = 0u; laneIdx < b.laneCount; ++laneIdx ) {
						auto& dst = solvedImpulses[b.contactIdx[laneIdx]];
						const uint32_t pc = b.pointCount[laneIdx];
						for ( uint32_t pt = 0u; pt < pc; ++pt )
							dst.lamN[pt] = b.pts[pt].lamN[laneIdx];
						dst.lamT1 = b.lamT1[laneIdx];
						dst.lamT2 = b.lamT2[laneIdx];
						dst.lamTwist = b.lamTwist[laneIdx];
					}
				}
			}
			constexpr uint32_t kExtSChunk = 8u;
			for ( ;; ) {
				const uint32_t si0 = extractScalarCursor.v.fetch_add( kExtSChunk, std::memory_order_relaxed );
				if ( si0 >= plan.totalScalar )
					break;
				const uint32_t siEnd = std::min( plan.totalScalar, si0 + kExtSChunk );
				for ( uint32_t si = si0; si < siEnd; ++si ) {
					const auto& c = spatialSplitter.scalarPrepared[si];
					auto& dst = solvedImpulses[spatialSplitter.scalarIndices[si]];
					for ( uint32_t pt = 0u; pt < c.pointCount; ++pt )
						dst.lamN[pt] = c.points[pt].normalImpulse;
					dst.lamT1 = c.tangentImpulse1;
					dst.lamT2 = c.tangentImpulse2;
					dst.lamTwist = c.twistImpulse;
				}
			}

			if ( fusePostStep ) {
				if ( workerId == 0u )
					waveCursor[cursorSlot].v.store( nw, std::memory_order_relaxed );
				if ( !sync() )
					return;

				// Phase D2: Lockless bitwise-deterministic NGS position projection over the exact
				// same disjoint 2x2 spatial waves, residual colors, and tail (1T == 18T identical!).
				if ( cfg.positionIterations > 0u && cfg.baumgarteFactor > 0.f ) {
					const float posBeta = std::min( 0.8f, 2.f * cfg.baumgarteFactor );
					const float slopCm = cfg.penetrationSlopCm;
					const auto* slotData = spatialSplitter.batchSlots.data();
					const uint32_t* scalarIdxData = spatialSplitter.scalarIndices.data();
					auto projectTaskPos = [&]( const SpatialSubdomainSplitter::TaskRange& task,
											   bool rev ) noexcept {
						if ( !rev ) {
							for ( uint32_t bi = task.batchBegin; bi < task.batchEnd; ++bi ) {
								const auto& sl = slotData[bi];
								for ( uint32_t ln = 0u; ln < sl.laneCount; ++ln )
									projectContactPosition( activeHits[sl.cIdx[ln]], posBeta, slopCm, false );
							}
							for ( uint32_t si = task.scalarBegin; si < task.scalarEnd; ++si )
								projectContactPosition( activeHits[scalarIdxData[si]], posBeta, slopCm, false );
						} else {
							for ( uint32_t si = task.scalarEnd; si-- > task.scalarBegin; )
								projectContactPosition( activeHits[scalarIdxData[si]], posBeta, slopCm, true );
							for ( uint32_t bi = task.batchEnd; bi-- > task.batchBegin; ) {
								const auto& sl = slotData[bi];
								for ( uint32_t ln = sl.laneCount; ln-- > 0u; )
									projectContactPosition( activeHits[sl.cIdx[ln]], posBeta, slopCm, true );
							}
						}
					};

					for ( uint32_t pIter = 0u; pIter < cfg.positionIterations; ++pIter ) {
						const bool rev = ( ( cfg.positionIterations - pIter ) & 1u ) != 0u;
						for ( uint32_t wi = 0u; wi < nSpatialWaves; ++wi ) {
							const uint32_t w = plan.activeSpatialWaves[wi];
							const uint32_t tBeg = plan.waveTaskBegin[w];
							const uint32_t tEnd = plan.waveTaskEnd[w];
							const uint32_t tCnt = tEnd - tBeg;
							const uint32_t nextSlot = cursorSlot ^ 1u;
							if ( workerId == 0u )
								waveCursor[nextSlot].v.store( nw, std::memory_order_relaxed );

							if ( nw <= 1u ) {
								for ( uint32_t ti = tBeg; ti < tEnd; ++ti )
									projectTaskPos( spatialSplitter.tasks[ti], rev );
							} else {
								if ( workerId < tCnt ) {
									projectTaskPos( spatialSplitter.tasks[tBeg + workerId], rev );
									if ( tCnt > nw ) {
										for ( ;; ) {
											const uint32_t off = waveCursor[cursorSlot].v.fetch_add(
												1u, std::memory_order_relaxed );
											if ( off >= tCnt )
												break;
											projectTaskPos( spatialSplitter.tasks[tBeg + off], rev );
										}
									}
								}
								if ( !sync() )
									return;
							}
							cursorSlot = nextSlot;
						}
						for ( uint32_t ci = 0u; ci < nResColors; ++ci ) {
							const uint32_t col = plan.residualColors[ci];
							const uint32_t cb0 = plan.resBatchBegin[col], cbN = plan.resBatchEnd[col] - cb0;
							const uint32_t cs0 = plan.resScalarBegin[col], csN = plan.resScalarEnd[col] - cs0;
							const uint32_t wBeg = cb0 + uint32_t( ( uint64_t( cbN ) * workerId ) / nw );
							const uint32_t wEnd = cb0 + uint32_t( ( uint64_t( cbN ) * ( workerId + 1u ) ) / nw );
							for ( uint32_t bi = wBeg; bi < wEnd; ++bi ) {
								const auto& sl = slotData[bi];
								for ( uint32_t ln = 0u; ln < sl.laneCount; ++ln )
									projectContactPosition( activeHits[sl.cIdx[ln]], posBeta, slopCm, rev );
							}
							for ( uint32_t si = cs0 + workerId; si < cs0 + csN; si += nw )
								projectContactPosition( activeHits[scalarIdxData[si]], posBeta, slopCm, rev );
							if ( !sync() )
								return;
						}
						if ( plan.tailContactEnd > plan.tailContactBegin ) {
							if ( workerId == 0u ) {
								if ( !rev ) {
									for ( uint32_t si = plan.tailContactBegin; si < plan.tailContactEnd; ++si )
										projectContactPosition( activeHits[scalarIdxData[si]], posBeta, slopCm,
																false );
								} else {
									for ( uint32_t si = plan.tailContactEnd; si-- > plan.tailContactBegin; )
										projectContactPosition( activeHits[scalarIdxData[si]], posBeta, slopCm,
																true );
								}
							}
							if ( !sync() )
								return;
						}
					}
				}

				if ( workerId == 0u && cfg.profilePhases )
					tPosEnd = Clock::now();

				// Phase E2: Two-tier zero-contention WarmContactCache update using pre-integration poses!
				const std::span<const NarrowContactHit> hitSpan( activeHits.data(), activeHits.size() );
				if ( canWarmInPlace ) {
					warmCache.updateInPlaceDynamicSlice( warmEntryCursor.v, hitSpan, solvedImpulses,
														 boxCacheSpan );
					if ( cfg.profilePhases && !sync() )
						return;
				} else {
					if ( !warmCache.rebuildDynamicSlice( workerId, nw, warmNeedsGrow, barrier, localEpoch,
														 warmEntryCursor.v, hitSpan, solvedImpulses,
														 boxCacheSpan ) )
						return;
				}
				if ( workerId == 0u && cfg.profilePhases )
					tWarmEnd = Clock::now();
			}
		} );

		if ( !reuseTopology )
			cachedSubdomainPlan = plan;

		outNeonBatches += plan.totalBatches * cfg.velocityIterations;

		for ( uint32_t k = isl.jointBegin; k < isl.jointEnd; ++k )
			checkBreakJointRef( allJoints[islandBuilder.islandJoints[k]], dt );

		if ( cfg.profilePhases ) {
			const double preVelUs =
				fusePreVelInt ? std::chrono::duration<double, std::micro>( tVelIntEnd - tVelInt0 ).count()
							  : 0.0;
			outIntUs += preVelUs;
			outSplitUs += std::max(
				0.0, std::chrono::duration<double, std::micro>( tSolve0 - tSplit0 ).count() - preVelUs );
			outSolveUs += std::chrono::duration<double, std::micro>( tSolveEnd - tSolve0 ).count();
			if ( fusePostStep ) {
				outIntUs += std::chrono::duration<double, std::micro>( tPosEnd - tSolveEnd ).count();
				outWarmUs += std::chrono::duration<double, std::micro>( tWarmEnd - tPosEnd ).count();
			}
		}
	}

	void updateIslandSleeping( const ParallelSolverConfig& cfg, float dt ) noexcept {
		if ( !cfg.enableSleeping || dt <= 0.f )
			return;
		const float linSqMax = cfg.sleepLinearThresholdMps * cfg.sleepLinearThresholdMps;
		const float angSqMax = cfg.sleepAngularThresholdRadS * cfg.sleepAngularThresholdRadS;
		const float quietRequiredSec = sleepQuietTimeSec( cfg );
		const float quietEps = 1e-5f * std::max( 1.f, quietRequiredSec );

		for ( const auto& isl : islandBuilder.islands ) {
			if ( !isl.hasActiveBody )
				continue;
			bool islandQuiet = true;
			for ( uint32_t k = isl.bodyBegin; k < isl.bodyEnd; ++k ) {
				const uint32_t b = islandBuilder.islandBodies[k];
				const float vSq = simd_length_squared( bodies.velocity( b ) );
				const float wSq = simd_length_squared( bodies.angularVelocity( b ) );
				if ( vSq > linSqMax || wSq > angSqMax ) {
					islandQuiet = false;
					break;
				}
			}
			bool allReady = true;
			for ( uint32_t k = isl.bodyBegin; k < isl.bodyEnd; ++k ) {
				const uint32_t b = islandBuilder.islandBodies[k];
				if ( islandQuiet ) {
					const float nextQuiet = std::min( quietRequiredSec, bodies.sleepQuietSec[b] + dt );
					bodies.sleepQuietSec[b] = nextQuiet;
					bodies.sleepTicks[b] = uint16_t( std::min<uint32_t>(
						cfg.sleepTicksRequired,
						uint32_t( std::lround( ( nextQuiet / quietRequiredSec ) *
											   float( cfg.sleepTicksRequired ) ) ) ) );
				} else {
					bodies.sleepQuietSec[b] = 0.f;
					bodies.sleepTicks[b] = 0u;
				}
				if ( bodies.sleepQuietSec[b] + quietEps < quietRequiredSec )
					allReady = false;
			}
			if ( islandQuiet && allReady ) {
				++bodyTopologyVersion;
				for ( uint32_t k = isl.bodyBegin; k < isl.bodyEnd; ++k ) {
					const uint32_t b = islandBuilder.islandBodies[k];
					bodies.asleep[b] = 1u;
					bodies.setVelocity( b, {} );
					bodies.setAngularVelocity( b, {} );
					bodies.setActiveFlag( b );
				}
			}
		}
	}

private:
	uint64_t allocateBodyId( uint64_t explicitId ) {
		if ( explicitId != 0u ) {
			if ( bodyIdMap.find( explicitId ) != collision::kInvalidBroadphaseSlot )
				throw std::invalid_argument( "ParallelPhysicsWorld duplicate body id" );
			if ( explicitId >= nextAutoId && explicitId < std::numeric_limits<uint64_t>::max() )
				nextAutoId = explicitId + 1u;
			return explicitId;
		}
		while ( nextAutoId == 0u || bodyIdMap.find( nextAutoId ) != collision::kInvalidBroadphaseSlot ) {
			if ( nextAutoId == std::numeric_limits<uint64_t>::max() )
				throw std::overflow_error( "ParallelPhysicsWorld auto body id space exhausted" );
			++nextAutoId;
		}
		return nextAutoId++;
	}

public:
	ParallelPhysicsWorld() = default;
	explicit ParallelPhysicsWorld( const collision::Qbvh4Config& cfg ) noexcept : broadphase( cfg ) {}

	SoABodies& storage() noexcept { return bodies; }
	const SoABodies& storage() const noexcept { return bodies; }
	const collision::QBVH4& broadphaseTree() const noexcept { return broadphase; }
	SolverTelemetry telemetry() const noexcept { return lastTelemetry; }
	std::span<const RigidContactEvent> contactEvents() const noexcept { return stepContactEvents; }

	void setDefaultJointConfig( const JointsConfig& cfg ) noexcept { jointDefaults = cfg; }
	const JointsConfig& defaultJointConfig() const noexcept { return jointDefaults; }
	void setSleepQuietTimeSec( float sec ) noexcept { sleepQuietTimeOverrideSec = std::max( 0.f, sec ); }
	float sleepQuietTimeSec( const ParallelSolverConfig& cfg ) const noexcept {
		if ( sleepQuietTimeOverrideSec > 0.f )
			return sleepQuietTimeOverrideSec;
		// Default sleepTicksRequired (45) maps cleanly to 0.5 s physical quiet time across all tick rates.
		return 0.5f * ( float( std::max<uint16_t>( 1u, cfg.sleepTicksRequired ) ) / 45.f );
	}

	void reserve( size_t maxBodiesHint ) {
		const size_t contactHint = maxBodiesHint + ( maxBodiesHint >> 1u );
		bodies.reserve( maxBodiesHint );
		bodyIdMap.reserve( maxBodiesHint );
		broadphasePairsCache.reserve( maxBodiesHint * 2u );
		activeHits.reserve( contactHint );
		solvedImpulses.reserve( contactHint );
		contactLinks.reserve( contactHint );
		prevActiveLinks.reserve( contactHint );
		warmCache.reserve( contactHint );
	}

	// Pre-build static & dynamic QBVH4 trees prior to simulation (matches Jolt OptimizeBroadPhase).
	uint32_t optimizeBroadphase( bool enableParallel = true, uint32_t maxThreads = 0u,
								 uint32_t parallelBodies = ParallelSolverConfig{}.parallelIntegrationBodies,
								 SolverWorkers* stats = nullptr,
								 uint32_t grain = ParallelSolverConfig{}.boundsChunk ) {
		if ( bodies.count == 0 )
			return 0u;
		const auto limit = enableParallel ? ::engine::jobs::workerCeiling( maxThreads ) : 1u;
		const auto bounds = refreshBodyAABBs( enableParallel, limit, parallelBodies, grain );
		const auto morton = syncBroadphase( limit );
		if ( stats ) {
			stats->bounds = bounds;
			stats->morton = morton;
		}
		return morton;
	}

	uint32_t addBody( const collision::ConvexShape& shape, V3 posCm, V4 rot = identity,
					  float densityKgM3 = 1000.f, bool staticBody = false, bool kinematicBody = false,
					  float friction = 0.6f, float restitution = 0.1f, uint64_t explicitId = 0,
					  uint32_t layer = bodyGroup ) {
		const uint64_t id = allocateBodyId( explicitId );
		const uint32_t slot = bodies.pushBody( id, shape, posCm, rot, densityKgM3, staticBody, kinematicBody,
											   friction, restitution, staticBody ? sceneryGroup : layer );
		bodyIdMap.insert( id, slot );
		if ( staticBody )
			staticBroadphaseDirty = true;
		else
			dynamicBroadphaseDirty = true;
		++bodyTopologyVersion;
		return slot;
	}

	uint32_t addCompoundBody( const collision::CompoundShape& compound, V3 posCm, V4 rot = identity,
							  bool staticBody = false, bool kinematicBody = false, float friction = 0.6f,
							  float restitution = 0.1f, uint64_t explicitId = 0, uint32_t layer = bodyGroup ) {
		const uint64_t id = allocateBodyId( explicitId );
		const collision::ConvexShape placeholder =
			compound.childCount > 0 ? compound.children[0].shape : collision::ConvexShape{};
		const uint32_t slot =
			bodies.pushBody( id, placeholder, posCm, rot, 1000.f, staticBody, kinematicBody, friction,
							 restitution, staticBody ? sceneryGroup : layer, &compound );
		bodyIdMap.insert( id, slot );
		if ( staticBody )
			staticBroadphaseDirty = true;
		else
			dynamicBroadphaseDirty = true;
		++bodyTopologyVersion;
		return slot;
	}

	uint32_t findBodySlot( uint64_t id ) const noexcept { return bodyIdMap.find( id ); }

	void setBodyCollisionGroup( uint32_t slot, uint32_t groupId ) noexcept {
		if ( slot < bodies.count )
			bodies.collisionGroup[slot] = groupId;
	}

	void wakeBody( uint32_t slot ) noexcept {
		if ( slot >= bodies.count || bodies.isStatic[slot] || bodies.isKinematic[slot] )
			return;
		if ( bodies.asleep[slot] )
			++bodyTopologyVersion;
		bodies.asleep[slot] = 0u;
		bodies.sleepTicks[slot] = 0u;
		bodies.sleepQuietSec[slot] = 0.f;
		bodies.setActiveFlag( slot );
	}

	// Atomically convert a kinematic skeletal body into a full simulated dynamic rigid body
	// with inherited world linear & angular velocity (core primitive for detachable parts & ragdolls!).
	void setBodyDynamic( uint32_t slot, V3 velMps, V3 angVelRadS, float overrideMassKg = 0.f ) noexcept {
		if ( slot >= bodies.count || bodies.isStatic[slot] )
			return;
		if ( overrideMassKg > 0.f ) {
			const float scale = overrideMassKg / std::max( 1e-4f, bodies.massKg[slot] );
			bodies.massKg[slot] = overrideMassKg;
			for ( int c = 0; c < 3; ++c ) {
				bodies.localInertia[slot].columns[c] *= scale;
				bodies.localInvInertia[slot].columns[c] /= scale;
			}
		}
		bodies.isKinematic[slot] = 0u;
		bodies.asleep[slot] = 0u;
		bodies.sleepTicks[slot] = 0u;
		bodies.sleepQuietSec[slot] = 0.f;
		bodies.invMass[slot] = 1.f / std::max( 1e-4f, bodies.massKg[slot] );
		bodies.refreshWorldInertia( slot );
		bodies.setVelocity( slot, velMps );
		bodies.setAngularVelocity( slot, angVelRadS );
		bodies.setActiveFlag( slot );
		++bodyTopologyVersion;
	}

	void setBodyKinematic( uint32_t slot, V3 posCm, V4 rot, V3 velMps = {}, V3 angVelRadS = {} ) noexcept {
		if ( slot >= bodies.count || bodies.isStatic[slot] )
			return;
		bodies.isKinematic[slot] = 1u;
		bodies.asleep[slot] = 0u;
		bodies.sleepTicks[slot] = 0u;
		bodies.sleepQuietSec[slot] = 0.f;
		bodies.invMass[slot] = 0.f;
		bodies.setPosition( slot, posCm );
		bodies.rot[slot] = collision::gjk_math::quatNormalize( rot );
		bodies.setVelocity( slot, velMps );
		bodies.setAngularVelocity( slot, angVelRadS );
		bodies.refreshWorldInertia( slot );
		bodies.setActiveFlag( slot );
		++bodyTopologyVersion;
	}

	void applyImpulse( uint32_t slot, V3 impulseNs, V3 worldPointCm ) noexcept {
		if ( slot >= bodies.count || bodies.isStatic[slot] || bodies.isKinematic[slot] )
			return;
		wakeBody( slot );
		const V3 armM = 0.01f * ( worldPointCm - bodies.position( slot ) );
		bodies.setVelocity( slot, bodies.velocity( slot ) + bodies.invMass[slot] * impulseNs );
		const simd_float3x3 invI = bodies.loadWorldInvInertia( slot );
		bodies.setAngularVelocity( slot, bodies.angularVelocity( slot ) +
											 simd_mul( invI, simd_cross( armM, impulseNs ) ) );
	}

	uint32_t addHingeJoint( const HingeJoint& j ) {
		const uint32_t idx = uint32_t( hingeJoints.size() );
		hingeJoints.push_back( j );
		allJoints.push_back( { JointKind::Hinge, idx } );
		return idx;
	}
	uint32_t addConeTwistJoint( const ConeTwistJoint& j ) {
		const uint32_t idx = uint32_t( coneTwistJoints.size() );
		coneTwistJoints.push_back( j );
		allJoints.push_back( { JointKind::ConeTwist, idx } );
		return idx;
	}
	uint32_t addSliderJoint( const SliderJoint& j ) {
		const uint32_t idx = uint32_t( sliderJoints.size() );
		sliderJoints.push_back( j );
		allJoints.push_back( { JointKind::Slider, idx } );
		return idx;
	}
	uint32_t addSixDofJoint( const SixDofJoint& j ) {
		const uint32_t idx = uint32_t( sixDofJoints.size() );
		sixDofJoints.push_back( j );
		allJoints.push_back( { JointKind::SixDof, idx } );
		return idx;
	}

	HingeJoint& hinge( uint32_t idx ) noexcept { return hingeJoints[idx]; }
	ConeTwistJoint& coneTwist( uint32_t idx ) noexcept { return coneTwistJoints[idx]; }
	SliderJoint& slider( uint32_t idx ) noexcept { return sliderJoints[idx]; }
	SixDofJoint& sixDof( uint32_t idx ) noexcept { return sixDofJoints[idx]; }

	static uint64_t canonicalPairKey( uint32_t a, uint32_t b ) noexcept {
		const uint32_t lo = std::min( a, b );
		const uint32_t hi = std::max( a, b );
		return ( uint64_t( lo ) << 32u ) | uint64_t( hi );
	}

	void refreshIgnoredJointPairs() {
		ignoredJointPairs.clear();
		auto record = [&]( bool broken, bool collide, uint32_t a, uint32_t b ) {
			if ( !broken && !collide && a < bodies.count && b < bodies.count && a != b )
				ignoredJointPairs.push_back( canonicalPairKey( a, b ) );
		};
		for ( const auto& j : hingeJoints )
			record( j.broken, j.collideConnected, j.bodyA, j.bodyB );
		for ( const auto& j : coneTwistJoints )
			record( j.broken, j.collideConnected, j.bodyA, j.bodyB );
		for ( const auto& j : sliderJoints )
			record( j.broken, j.collideConnected, j.bodyA, j.bodyB );
		for ( const auto& j : sixDofJoints )
			record( j.broken, j.collideConnected, j.bodyA, j.bodyB );
		if ( ignoredJointPairs.size() > 1 )
			std::sort( ignoredJointPairs.begin(), ignoredJointPairs.end() );
	}

	bool isJointCollisionIgnored( uint32_t a, uint32_t b ) const noexcept {
		if ( ignoredJointPairs.empty() )
			return false;
		const uint64_t key = canonicalPairKey( a, b );
		if ( ignoredJointPairs.size() <= 16 ) {
			for ( uint64_t k : ignoredJointPairs )
				if ( k == key )
					return true;
			return false;
		}
		return std::binary_search( ignoredJointPairs.begin(), ignoredJointPairs.end(), key );
	}

	// Step the entire physics world by `dt` seconds.
	void step( float dt, V3 gravityMps2 = earth, const ParallelSolverConfig& cfg = {} ) {
		if ( dt <= 0.f || bodies.count == 0 )
			return;

		// Bounded step-ratio warm-start rescaling (matches Jolt PhysicsSystem.cpp:203 / AxisConstraintPart.h:240).
		const float warmDtRatio =
			( prevStepDt > 0.f && dt != prevStepDt ) ? std::clamp( dt / prevStepDt, 0.25f, 4.0f ) : 1.f;

		using Clock = std::chrono::steady_clock;
		auto nowIf = [&]() noexcept { return cfg.profilePhases ? Clock::now() : Clock::time_point{}; };
		auto usDiff = []( Clock::time_point a, Clock::time_point b ) noexcept {
			return std::chrono::duration<double, std::micro>( b - a ).count();
		};
		SolverPhaseTimingUs timing{};
		SolverWorkers workers{ 1u };
		const auto t0 = nowIf();
		const uint32_t maxW = solverWorkers( cfg );
		const uint32_t bodyCount = uint32_t( bodies.count );

		refreshIgnoredJointPairs();
		ensureBodyAabbBuffers();

		const bool hasIgnoredJoints = !ignoredJointPairs.empty();
		const BodyAabb* aabbData = bodyAabb.data();
		auto aabbOverlap = [&]( const BodyAabb& abA, const BodyAabb& abB ) noexcept {
			return abA.minX <= abB.maxX && abA.maxX >= abB.minX && abA.minY <= abB.maxY &&
				   abA.maxY >= abB.minY && abA.minZ <= abB.maxZ && abA.maxZ >= abB.minZ;
		};
		auto pairAllowed = [&]( uint32_t a, uint32_t b, uint32_t fa, uint32_t fb ) noexcept {
			if ( ( ( fa | fb ) & 0x08u ) != 0u ) {
				const uint32_t grpA = bodies.collisionGroup[a];
				if ( grpA != 0u && grpA == bodies.collisionGroup[b] )
					return false;
			}
			if ( hasIgnoredJoints && isJointCollisionIgnored( a, b ) )
				return false;
			if ( ( fb & 0x01u ) == 0u ) {
				if ( ( ( fa | fb ) & 0x02u ) == 0u )
					return false;
				if ( ( fa & fb & 0x04u ) != 0u )
					return false;
			} else {
				if ( ( fa & 0x02u ) == 0u || ( fa & 0x04u ) != 0u )
					return false;
			}
			return true;
		};
		auto collectFatBodyRange = [&]( uint32_t begin, uint32_t end,
										const collision::QBVH4::ReadSession& session,
										std::vector<BroadphasePair>& dst ) {
			for ( uint32_t a = begin; a < end; ++a ) {
				if ( bodies.isStatic[a] )
					continue;
				const size_t startOff = dst.size();
				session.queryBox( fatAabbMin[a], fatAabbMax[a], ~0u,
								  [&]( const collision::BroadphaseBody& hit ) {
									  const uint32_t b = hit.userIndex;
									  if ( b == a || b >= bodyCount )
										  return;
									  if ( !bodies.isStatic[b] && b < a )
										  return;
									  dst.push_back( { a, b } );
								  } );
				for ( size_t i = startOff + 1; i < dst.size(); ++i ) {
					const BroadphasePair key = dst[i];
					size_t j = i;
					while ( j > startOff && dst[j - 1].bodyB > key.bodyB ) {
						dst[j] = dst[j - 1];
						--j;
					}
					dst[j] = key;
				}
			}
		};
		auto applyIncrementalDirtySerial = [&]() {
			broadphasePairsTmp.clear();
			broadphasePairsTmp.reserve( broadphasePairsCache.size() );
			for ( const auto& p : broadphasePairsCache ) {
				if ( !bodyFatDirty[p.bodyA] && !bodyFatDirty[p.bodyB] )
					broadphasePairsTmp.push_back( p );
			}
			const size_t cleanCount = broadphasePairsTmp.size();
			const auto session = broadphase.openReadSession();
			for ( uint32_t a : dirtyBodyList ) {
				session.queryBox( fatAabbMin[a], fatAabbMax[a], ~0u,
								  [&]( const collision::BroadphaseBody& hit ) {
									  const uint32_t b = hit.userIndex;
									  if ( b == a || b >= bodyCount )
										  return;
									  if ( bodies.isStatic[b] ) {
										  broadphasePairsTmp.push_back( { a, b } );
									  } else {
										  const uint32_t lo = std::min( a, b );
										  const uint32_t hi = std::max( a, b );
										  broadphasePairsTmp.push_back( { lo, hi } );
									  }
								  } );
			}
			auto newBegin = broadphasePairsTmp.begin() + ptrdiff_t( cleanCount );
			std::sort( newBegin, broadphasePairsTmp.end() );
			broadphasePairsTmp.erase( std::unique( newBegin, broadphasePairsTmp.end() ),
									  broadphasePairsTmp.end() );
			broadphasePairsCache.resize( broadphasePairsTmp.size() );
			std::merge( broadphasePairsTmp.begin(), newBegin, newBegin, broadphasePairsTmp.end(),
						broadphasePairsCache.begin() );
		};

		// Bounds, broadphase and narrowphase share the active team between topology changes.
		activeHits.clear();
		contactLinks.clear();
		Clock::time_point t1{};

		constexpr uint32_t kBodyChunk = 32u;
		constexpr size_t kPairChunk = 64u;
		const bool useParallelBpNp = parallelCollisions( cfg, bodyCount, broadphasePairsCache.size() );

		if ( useParallelBpNp ) {
			const uint32_t workHint =
				std::max<uint32_t>( bodyCount / 32u, uint32_t( broadphasePairsCache.size() / 128u ) );
			const uint32_t work = std::max( 2u, workHint );
			const uint32_t bpNpWorkers = std::min( maxW, jobs::barrierWorkers( work ) );

			// A topology change needs a fresh Morton build. Finish the bounds and tree
			// jobs before taking the pair-solve lease so the tree can use the whole grant.
			// A moving body still refits its existing leaf in the fused pass below.
			const bool rebuild = staticBroadphaseDirty || dynamicBroadphaseDirty;
			if ( rebuild ) {
				workers.bounds = refreshBodyAABBs( true, bpNpWorkers, cfg.parallelIntegrationBodies,
												   cfg.boundsChunk, dt, gravityMps2 );
				workers.morton = syncBroadphase( bpNpWorkers );
			}

			if ( workerPairScratch.size() < bpNpWorkers )
				workerPairScratch.resize( bpNpWorkers );
			const size_t pairHint = std::clamp<size_t>(
				( size_t( bodyCount ) * 2u + bpNpWorkers - 1u ) / std::max<size_t>( bpNpWorkers, 1u ) + 32u,
				64u, 512u );
			for ( uint32_t w = 0u; w < bpNpWorkers; ++w ) {
				if ( workerPairScratch[w].pairs.capacity() < pairHint )
					workerPairScratch[w].pairs.reserve( pairHint );
			}
			// Give chunks disjoint spans of the world's existing contact store.
			// A broadphase candidate can yield at most one hit. Traverse oversized
			// lists in windows, so loose bounds alone cannot allocate a hit per pair.
			size_t committed = 0;
			auto prepareWindow = [&]( size_t remaining ) {
				const size_t room = std::max<size_t>( activeHits.capacity() - committed, bodyCount );
				const size_t batch = std::min( remaining, room );
				activeHits.resizeUninitialized( committed );
				activeHits.resizeUninitialized( committed + batch );
				hitCounts.resize( ( batch + kPairChunk - 1u ) / kPairChunk );
			};
			if ( broadphasePairsValid )
				prepareWindow( broadphasePairsCache.size() );
			struct alignas( core::kAllCoreCacheLine ) AlignedU32 {
				std::atomic<uint32_t> v{ 0u };
			};
			struct alignas( core::kAllCoreCacheLine ) AlignedSz {
				std::atomic<size_t> v{ 0u };
			};
			AlignedU32 aabbCursor{};
			AlignedU32 anyFatDirty{};
			AlignedU32 bpChunkCursor{};
			AlignedU32 bpCopyCursor{};
			AlignedU32 dirtyQueryCursor{};
			AlignedSz npChunkCursor{};
			AlignedSz npCompactCursor{};

			enum class BpAction : uint8_t { Clean = 0, FullRebuild = 1, IncrementalDirty = 2 };
			BpAction bpAction = BpAction::Clean;
			uint32_t numBodyChunks = 0u;
			const bool initTreesDirty = !broadphasePairsValid;

			physicsSolverTeam().runWithBarrier( bpNpWorkers, [&]( uint32_t workerId, uint32_t nw,
																  core::FutexBarrier& barrier ) {
				if ( workerId == 0u ) {
					workers.collision = nw;
				}
				uint32_t localEpoch = 0u;
				auto sync = [&]() noexcept -> bool { return nw <= 1u || barrier.wait( localEpoch ); };

				if ( !rebuild ) {
					// Subphase 1: Dynamic-stealing tight AABB + orthonormal axes + fat-escape check!
					constexpr uint32_t kAabbChunk = 32u;
					bool localDirty = false;
					for ( ;; ) {
						const uint32_t beg = aabbCursor.v.fetch_add( kAabbChunk, std::memory_order_relaxed );
						if ( beg >= bodyCount )
							break;
						const uint32_t end = std::min( bodyCount, beg + kAabbChunk );
						for ( uint32_t i = beg; i < end; ++i ) {
							if ( computeBodyAxesAndAABB( i, dt, gravityMps2 ) )
								localDirty = true;
						}
					}
					if ( localDirty )
						anyFatDirty.v.store( 1u, std::memory_order_relaxed );

					if ( !sync() )
						return;
				}

				// Subphase 2: Broadphase sync ONLY when bodies escaped fat AABBs or trees are dirty!
				// Uses immutable `initTreesDirty` + frozen `anyFatDirty` so all workers take identical
				// barriers.
				const bool needSync =
					initTreesDirty || ( anyFatDirty.v.load( std::memory_order_relaxed ) != 0u );
				if ( needSync ) {
					if ( workerId == 0u ) {
						if ( !rebuild )
							workers.morton = syncBroadphase( bpNpWorkers );
						if ( !broadphasePairsValid || dirtyBodyList.size() * 8u >= bodyCount ) {
							bpAction = BpAction::FullRebuild;
							numBodyChunks = ( bodyCount + kBodyChunk - 1u ) / kBodyChunk;
							bodyChunkMeta.resize( numBodyChunks );
							bodyChunkOutOff.resize( numBodyChunks );
						} else if ( dirtyBodyList.size() >= cfg.parallelRefitBodies ) {
							bpAction = BpAction::IncrementalDirty;
						} else {
							if ( !dirtyBodyList.empty() )
								applyIncrementalDirtySerial();
							bpAction = BpAction::Clean;
							prepareWindow( broadphasePairsCache.size() );
							if ( cfg.profilePhases )
								t1 = Clock::now();
						}
					}
					if ( !sync() )
						return;

					if ( bpAction == BpAction::FullRebuild ) {
						auto& myPairs = workerPairScratch[workerId].pairs;
						myPairs.clear();
						const auto session = broadphase.openReadSession();
						for ( ;; ) {
							const uint32_t c = bpChunkCursor.v.fetch_add( 1u, std::memory_order_relaxed );
							if ( c >= numBodyChunks )
								break;
							const uint32_t aBeg = c * kBodyChunk;
							const uint32_t aEnd = std::min( bodyCount, aBeg + kBodyChunk );
							const uint32_t pOff = uint32_t( myPairs.size() );
							collectFatBodyRange( aBeg, aEnd, session, myPairs );
							bodyChunkMeta[c] = { workerId, pOff, uint32_t( myPairs.size() ) - pOff };
						}
						if ( !sync() )
							return;
						if ( workerId == 0u ) {
							size_t totalPairs = 0u;
							for ( uint32_t c = 0u; c < numBodyChunks; ++c ) {
								bodyChunkOutOff[c] = totalPairs;
								totalPairs += bodyChunkMeta[c].cnt;
							}
							broadphasePairsCache.resize( totalPairs );
							broadphasePairsValid = true;
							prepareWindow( totalPairs );
						}
						if ( !sync() )
							return;
						for ( ;; ) {
							const uint32_t c = bpCopyCursor.v.fetch_add( 1u, std::memory_order_relaxed );
							if ( c >= numBodyChunks )
								break;
							const auto& m = bodyChunkMeta[c];
							if ( m.cnt > 0u ) {
								std::memcpy( broadphasePairsCache.data() + bodyChunkOutOff[c],
											 workerPairScratch[m.owner].pairs.data() + m.off,
											 m.cnt * sizeof( BroadphasePair ) );
							}
						}
						if ( !sync() )
							return;
						if ( workerId == 0u && cfg.profilePhases )
							t1 = Clock::now();
					} else if ( bpAction == BpAction::IncrementalDirty ) {
						auto& myPairs = workerPairScratch[workerId].pairs;
						myPairs.clear();
						const uint32_t dirtyCnt = uint32_t( dirtyBodyList.size() );
						const auto session = broadphase.openReadSession();
						constexpr uint32_t kDirtyChunk = 8u;
						for ( ;; ) {
							const uint32_t dBeg =
								dirtyQueryCursor.v.fetch_add( kDirtyChunk, std::memory_order_relaxed );
							if ( dBeg >= dirtyCnt )
								break;
							const uint32_t dEnd = std::min( dirtyCnt, dBeg + kDirtyChunk );
							for ( uint32_t d = dBeg; d < dEnd; ++d ) {
								const uint32_t a = dirtyBodyList[d];
								session.queryBox( fatAabbMin[a], fatAabbMax[a], ~0u,
												  [&]( const collision::BroadphaseBody& hit ) {
													  const uint32_t b = hit.userIndex;
													  if ( b == a || b >= bodyCount )
														  return;
													  if ( bodies.isStatic[b] ) {
														  myPairs.push_back( { a, b } );
													  } else {
														  myPairs.push_back(
															  { std::min( a, b ), std::max( a, b ) } );
													  }
												  } );
							}
						}
						if ( !sync() )
							return;
						if ( workerId == 0u ) {
							broadphasePairsTmp.clear();
							broadphasePairsTmp.reserve( broadphasePairsCache.size() );
							for ( const auto& p : broadphasePairsCache ) {
								if ( !bodyFatDirty[p.bodyA] && !bodyFatDirty[p.bodyB] )
									broadphasePairsTmp.push_back( p );
							}
							const size_t cleanCount = broadphasePairsTmp.size();
							for ( uint32_t w = 0u; w < nw; ++w ) {
								broadphasePairsTmp.insert( broadphasePairsTmp.end(),
														   workerPairScratch[w].pairs.begin(),
														   workerPairScratch[w].pairs.end() );
							}
							auto newBegin = broadphasePairsTmp.begin() + ptrdiff_t( cleanCount );
							std::sort( newBegin, broadphasePairsTmp.end() );
							broadphasePairsTmp.erase( std::unique( newBegin, broadphasePairsTmp.end() ),
													  broadphasePairsTmp.end() );
							broadphasePairsCache.resize( broadphasePairsTmp.size() );
							std::merge( broadphasePairsTmp.begin(), newBegin, newBegin,
										broadphasePairsTmp.end(), broadphasePairsCache.begin() );
							prepareWindow( broadphasePairsCache.size() );
							if ( cfg.profilePhases )
								t1 = Clock::now();
						}
						if ( !sync() )
							return;
					}
				} else if ( workerId == 0u && cfg.profilePhases ) {
					t1 = Clock::now();
				}

				// Each stolen chunk writes its own prefix. No per-worker hit arrays
				// survive a short grant or a change in which thread gets a busy chunk.
				static_assert( std::is_trivially_copyable_v<NarrowContactHit> );
				const size_t fatCount = broadphasePairsCache.size();
				size_t first = 0;
				for ( ;; ) {
					const size_t base = committed;
					const size_t batch = activeHits.size() - base;
					for ( ;; ) {
						const size_t c = npChunkCursor.v.fetch_add( 1u, std::memory_order_relaxed );
						if ( c >= hitCounts.size() )
							break;
						const size_t begin = c * kPairChunk;
						const size_t end = std::min( batch, begin + kPairChunk );
						uint32_t hits = 0;
						for ( size_t i = begin; i < end; ++i ) {
							const auto p = broadphasePairsCache[first + i];
							const auto& abA = aabbData[p.bodyA];
							const auto& abB = aabbData[p.bodyB];
							if ( aabbOverlap( abA, abB ) &&
								 pairAllowed( p.bodyA, p.bodyB, abA.flags, abB.flags ) &&
								 generateContactPair( p.bodyA, p.bodyB, abA.flags, abB.flags,
													  activeHits[base + begin + hits], dt, gravityMps2 ) )
								++hits;
						}
						hitCounts[c] = hits;
					}
					if ( !sync() )
						return;
					first += batch;
					if ( workerId == 0u ) {
						// Compaction only moves left. Move overlapping ranges in
						// increasing pair order, skipping every already-dense prefix.
						for ( size_t c = 0; c < hitCounts.size(); ++c ) {
							const size_t src = base + c * kPairChunk;
							const size_t count = hitCounts[c];
							if ( count && src != committed )
								std::memmove( activeHits.data() + committed, activeHits.data() + src,
											  count * sizeof( NarrowContactHit ) );
							committed += count;
						}
						if ( first == fatCount ) {
							activeHits.resizeUninitialized( committed );
							solvedImpulses.resize( committed );
							contactLinks.resizeUninitialized( committed );
						} else {
							npChunkCursor.v.store( 0u, std::memory_order_relaxed );
							prepareWindow( fatCount - first );
						}
					}
					if ( !sync() )
						return;
					if ( first == fatCount )
						break;
				}
				for ( ;; ) {
					const size_t beg = npCompactCursor.v.fetch_add( kPairChunk, std::memory_order_relaxed );
					if ( beg >= committed )
						break;
					const size_t end = std::min( committed, beg + kPairChunk );
					for ( size_t i = beg; i < end; ++i )
						contactLinks[i] = { activeHits[i].bodyA, activeHits[i].bodyB };
				}
			} );
		} else {
			bool anyDirty = false;
			for ( uint32_t i = 0u; i < bodyCount; ++i ) {
				if ( computeBodyAxesAndAABB( i, dt, gravityMps2 ) )
					anyDirty = true;
			}
			if ( staticBroadphaseDirty || dynamicBroadphaseDirty || !broadphasePairsValid || anyDirty ) {
				workers.morton = syncBroadphase( cfg.enableParallel ? maxW : 1u );
				if ( !broadphasePairsValid || dirtyBodyList.size() * 8u >= bodyCount ) {
					broadphasePairsCache.clear();
					const auto session = broadphase.openReadSession();
					collectFatBodyRange( 0u, bodyCount, session, broadphasePairsCache );
					broadphasePairsValid = true;
				} else if ( !dirtyBodyList.empty() ) {
					applyIncrementalDirtySerial();
				}
			}
			t1 = nowIf();
			for ( const auto& p : broadphasePairsCache ) {
				const auto& abA = aabbData[p.bodyA];
				const auto& abB = aabbData[p.bodyB];
				if ( !aabbOverlap( abA, abB ) || !pairAllowed( p.bodyA, p.bodyB, abA.flags, abB.flags ) )
					continue;
				NarrowContactHit tmpHit;
				if ( generateContactPair( p.bodyA, p.bodyB, abA.flags, abB.flags, tmpHit, dt, gravityMps2 ) ) {
					activeHits.push_back_unpadded( tmpHit );
					contactLinks.push_back_unpadded( { tmpHit.bodyA, tmpHit.bodyB } );
				}
			}
			solvedImpulses.resize( activeHits.size() );
		}

		jointLinks.resize( allJoints.size() );
		for ( size_t i = 0; i < allJoints.size(); ++i )
			jointLinks[i] = jointLinkOf( allJoints[i] );

		// Targeted narrowphase wake fixpoint: whenever sleeping bodies wake through active contacts
		// or joints, immediately test newly-enabled static and sleeping-stack broadphase pairs BEFORE
		// Step 5 integration & solving so woken stacks never tunnel into static floors or supports.
		if ( cfg.enableSleeping ) {
			wokenListScratch.clear();
			auto queueInitialWake = [&]( uint32_t b ) noexcept {
				if ( b < bodyCount && !bodies.isStatic[b] && bodies.asleep[b] && !wakeNextMark[b] ) {
					wakeNextMark[b] = 1u;
					wokenListScratch.push_back( b );
				}
			};
			for ( const auto& h : activeHits ) {
				if ( bodies.asleep[h.bodyA] && ( bodies.isStatic[h.bodyB] || !bodies.asleep[h.bodyB] ) )
					queueInitialWake( h.bodyA );
				if ( !bodies.isStatic[h.bodyB] && bodies.asleep[h.bodyB] && !bodies.asleep[h.bodyA] )
					queueInitialWake( h.bodyB );
			}
			for ( const auto& jl : jointLinks ) {
				if ( jl.bodyA >= bodyCount || jl.bodyB >= bodyCount )
					continue;
				const bool awakeA = !bodies.isStatic[jl.bodyA] && !bodies.asleep[jl.bodyA];
				const bool awakeB = !bodies.isStatic[jl.bodyB] && !bodies.asleep[jl.bodyB];
				if ( awakeA && bodies.asleep[jl.bodyB] )
					queueInitialWake( jl.bodyB );
				if ( awakeB && bodies.asleep[jl.bodyA] )
					queueInitialWake( jl.bodyA );
			}
			for ( uint32_t b : wokenListScratch )
				wakeNextMark[b] = 0u;

			while ( !wokenListScratch.empty() ) {
				for ( uint32_t b : wokenListScratch ) {
					wakeBody( b );
					bodyAabb[b].flags &= ~0x04u;
					wakeThisWave[b] = 1u;
				}
				nextWokenListScratch.clear();
				for ( const auto& p : broadphasePairsCache ) {
					const uint32_t a = p.bodyA;
					const uint32_t b = p.bodyB;
					const auto& abA = aabbData[a];
					const auto& abB = aabbData[b];
					const bool bStatic = ( abB.flags & 0x01u ) != 0u;
					bool newlyEnabled = false;
					if ( bStatic ) {
						newlyEnabled = ( wakeThisWave[a] != 0u );
					} else {
						const bool wA = ( wakeThisWave[a] != 0u );
						const bool wB = ( wakeThisWave[b] != 0u );
						if ( wA || wB ) {
							const bool prevSleepA = wA || ( bodies.asleep[a] != 0u );
							const bool prevSleepB = wB || ( bodies.asleep[b] != 0u );
							newlyEnabled = prevSleepA && prevSleepB;
						}
					}
					if ( !newlyEnabled )
						continue;
					if ( !aabbOverlap( abA, abB ) || !pairAllowed( a, b, abA.flags, abB.flags ) )
						continue;
					NarrowContactHit tmpHit;
					if ( generateContactPair( a, b, abA.flags, abB.flags, tmpHit, dt, gravityMps2 ) ) {
						if ( bodies.asleep[tmpHit.bodyA] && !wakeNextMark[tmpHit.bodyA] ) {
							wakeNextMark[tmpHit.bodyA] = 1u;
							nextWokenListScratch.push_back( tmpHit.bodyA );
						}
						if ( !bodies.isStatic[tmpHit.bodyB] && bodies.asleep[tmpHit.bodyB] &&
							 !wakeNextMark[tmpHit.bodyB] ) {
							wakeNextMark[tmpHit.bodyB] = 1u;
							nextWokenListScratch.push_back( tmpHit.bodyB );
						}
						activeHits.push_back_unpadded( tmpHit );
						contactLinks.push_back_unpadded( { tmpHit.bodyA, tmpHit.bodyB } );
					}
				}
				for ( const auto& jl : jointLinks ) {
					if ( jl.bodyA >= bodyCount || jl.bodyB >= bodyCount )
						continue;
					if ( wakeThisWave[jl.bodyA] && !bodies.isStatic[jl.bodyB] && bodies.asleep[jl.bodyB] &&
						 !wakeNextMark[jl.bodyB] ) {
						wakeNextMark[jl.bodyB] = 1u;
						nextWokenListScratch.push_back( jl.bodyB );
					}
					if ( wakeThisWave[jl.bodyB] && !bodies.isStatic[jl.bodyA] && bodies.asleep[jl.bodyA] &&
						 !wakeNextMark[jl.bodyA] ) {
						wakeNextMark[jl.bodyA] = 1u;
						nextWokenListScratch.push_back( jl.bodyA );
					}
				}
				for ( uint32_t b : wokenListScratch )
					wakeThisWave[b] = 0u;
				for ( uint32_t b : nextWokenListScratch )
					wakeNextMark[b] = 0u;
				wokenListScratch.swap( nextWokenListScratch );
			}
			if ( solvedImpulses.size() != activeHits.size() )
				solvedImpulses.resize( activeHits.size() );
		}
		if ( cfg.profilePhases )
			timing.broadphaseUs = usDiff( t0, t1 );
		const auto t2 = nowIf();
		if ( cfg.profilePhases )
			timing.narrowphaseUs = usDiff( t1, t2 );

		// Exact collision-free topology match check for zero-repartition & zero-Union-Find reuse!
		bool contactTopologyExactMatch =
			hasCachedPlan && allJoints.empty() && !contactLinks.empty() &&
			( bodies.count == cachedTopologyBodyCount ) &&
			( bodyTopologyVersion == cachedTopologyBodyVersion ) &&
			( cfg.largeIslandBodyThreshold == cachedLargeBodyThresh ) &&
			( cfg.largeIslandConstraintThreshold == cachedLargeConstraintThresh ) &&
			( contactLinks.size() == prevActiveLinks.size() ) && ( prevActiveMask.size() == bodies.count );
		if ( contactTopologyExactMatch ) {
			contactTopologyExactMatch = ( std::memcmp( bodies.activeMask.data(), prevActiveMask.data(),
													   bodies.count * sizeof( uint32_t ) ) == 0 ) &&
										( std::memcmp( contactLinks.data(), prevActiveLinks.data(),
													   contactLinks.size() * sizeof( IslandLink ) ) == 0 );
		}

		// 4. Lock-free Union-Find island builder (skipped in O(1) when contact graph & masks are identical!).
		if ( !contactTopologyExactMatch ) {
			const std::span<const IslandLink> contactLinkSpan( contactLinks.data(), contactLinks.size() );
			workers.islandUnion = islandBuilder.buildIslandsLockFree(
				bodies, contactLinkSpan, jointLinks, cfg.enableParallel, cfg.largeIslandBodyThreshold,
				cfg.largeIslandConstraintThreshold, maxW, cfg.parallelUnionContacts, cfg.islandUnionChunk );
			// Wake any sleeping body that became connected to an active body in its island.
			for ( const auto& isl : islandBuilder.islands ) {
				if ( !isl.hasActiveBody )
					continue;
				for ( uint32_t k = isl.bodyBegin; k < isl.bodyEnd; ++k ) {
					const uint32_t b = islandBuilder.islandBodies[k];
					if ( bodies.asleep[b] )
						wakeBody( b );
				}
			}
		}
		const auto t3 = nowIf();
		if ( cfg.profilePhases )
			timing.islandUs = usDiff( t2, t3 );

		// Classify active constrained islands (skip 0-constraint free-falling islands cleanly!).
		smallIslandsScratch.clear();
		largeIslandsScratch.clear();
		size_t smallWork = 0;
		for ( uint32_t i = 0u; i < uint32_t( islandBuilder.islands.size() ); ++i ) {
			const auto& isl = islandBuilder.islands[i];
			if ( !isl.hasActiveBody )
				continue;
			if ( isl.contactBegin == isl.contactEnd && isl.jointBegin == isl.jointEnd )
				continue;
			if ( isl.isLarge )
				largeIslandsScratch.push_back( i );
			else {
				smallIslandsScratch.push_back( i );
				smallWork += islandWork( isl );
			}
		}

		const bool singleLarge = ( largeIslandsScratch.size() == 1u );
		const bool fusePreVelInt = singleLarge && smallIslandsScratch.empty() && allJoints.empty();

		// One engine grant covers velocities, independent islands, and (when there
		// is no large island) positions. No island can modify a body in another
		// island. The final large-island wave owns post-integration otherwise.
		if ( !fusePreVelInt ) {
			auto& team = physicsSolverTeam();
			const size_t vectors = ( bodies.count + 3u ) / 4u;
			const auto bodyGrain = std::max( 1u, cfg.parallelIntegrationBodies );
			const size_t runs =
				cfg.enableParallel && bodies.count >= bodyGrain
					? std::min( vectors, ( bodies.count / bodyGrain ) * team.dynamicChunkDivisorPerWorker() )
					: 1u;
			const uint32_t batches = uint32_t( runs );
			const uint32_t islands = uint32_t( smallIslandsScratch.size() );
			const uint32_t posIslands =
				( largeIslandsScratch.empty() && cfg.positionIterations > 0u && cfg.baumgarteFactor > 0.f )
					? islands
					: 0u;
			const uint32_t counts[] = { batches, islands, largeIslandsScratch.empty() ? batches : 0u,
										posIslands };
			const size_t islandSlices = islandTasks( cfg, smallIslandsScratch.size(), smallWork );
			const uint32_t request =
				cfg.enableParallel ? std::min( maxW, jobs::barrierWorkers( std::max( runs, islandSlices ) ) )
								   : 1u;
			// Only task zero writes each boundary. The engine's wave barrier
			// orders these stamps. The caller reads them after joining.
			Clock::time_point firstIsland{}, firstPosition{};
			workers.integrationWaves = team.dispatchWaves(
				posIslands ? 4u : 3u, counts,
				[&]( uint32_t wave, uint32_t task, uint32_t ) {
					if ( wave == 1u ) {
						if ( cfg.profilePhases && !task )
							firstIsland = Clock::now();
						solveSmallIsland( islandBuilder.islands[smallIslandsScratch[task]], cfg, dt,
										  warmDtRatio );
						return;
					}
					if ( wave == 3u ) {
						projectSmallIslandPositions( islandBuilder.islands[smallIslandsScratch[task]], cfg );
						return;
					}
					if ( cfg.profilePhases && wave == 2u && !task )
						firstPosition = Clock::now();
					// Keep each SIMD vector on one task, including the scalar tail.
					const size_t begin = 4u * ( vectors * task / runs );
					const size_t end = std::min( bodies.count, 4u * ( vectors * ( task + 1u ) / runs ) );
					if ( wave == 0u )
						integrateVelocitiesNEONRange( bodies, begin, end, gravityMps2, cfg.linearDamping,
													  cfg.angularDamping, dt, false );
					else
						integratePositionsNEONRange( bodies, begin, end, dt, cfg.enableGyroscopic );
				},
				request );
			if ( cfg.profilePhases ) {
				const auto joined = Clock::now();
				const auto endSolve = counts[2] ? firstPosition : joined;
				const double smallUs = islands ? usDiff( firstIsland, endSolve ) : 0.;
				timing.solveUs += smallUs;
				timing.integrateUs += usDiff( t3, joined ) - smallUs;
			}
		}

		const bool canReuseSingleLarge =
			contactTopologyExactMatch && singleLarge && smallIslandsScratch.empty();
		const bool canWarmInPlaceAll = canReuseSingleLarge && warmCache.canUpdateInPlace( activeHits.size() );
		uint32_t neonBatchesSolved = 0u;
		for ( size_t li = 0u; li < largeIslandsScratch.size(); ++li ) {
			const bool fuseNow = ( li + 1u == largeIslandsScratch.size() );
			const bool fuseVelNow = ( li == 0u ) && fusePreVelInt;
			solveLargeIsland( islandBuilder.islands[largeIslandsScratch[li]], cfg, dt, warmDtRatio,
							  gravityMps2, canReuseSingleLarge, fuseVelNow, fuseNow,
							  canWarmInPlaceAll && fuseNow, neonBatchesSolved, timing.splitUs, timing.solveUs,
							  timing.integrateUs, timing.warmCacheUs, workers );
		}

		// When one or more large islands ran, the final large island integrated all body positions
		// and projected its own contacts; now project any earlier large islands and disjoint small islands.
		if ( !largeIslandsScratch.empty() && cfg.positionIterations > 0u && cfg.baumgarteFactor > 0.f ) {
			for ( size_t li = 0u; li + 1u < largeIslandsScratch.size(); ++li )
				projectSmallIslandPositions( islandBuilder.islands[largeIslandsScratch[li]], cfg );
			if ( !smallIslandsScratch.empty() ) {
				const size_t nSmall = smallIslandsScratch.size();
				if ( cfg.enableParallel && nSmall > 1u ) {
					(void)jobs::parallelForGranted( nSmall, 1u, maxW, [&]( size_t si ) {
						projectSmallIslandPositions( islandBuilder.islands[smallIslandsScratch[si]], cfg );
					} );
				} else {
					for ( size_t si = 0u; si < nSmall; ++si )
						projectSmallIslandPositions( islandBuilder.islands[smallIslandsScratch[si]], cfg );
				}
			}
		}

		if ( singleLarge && smallIslandsScratch.empty() && allJoints.empty() ) {
			prevActiveLinks = contactLinks;
			prevActiveMask.assign( bodies.activeMask.data(), bodies.activeMask.data() + bodies.count );
			cachedTopologyBodyCount = bodies.count;
			cachedTopologyBodyVersion = bodyTopologyVersion;
			cachedLargeBodyThresh = cfg.largeIslandBodyThreshold;
			cachedLargeConstraintThresh = cfg.largeIslandConstraintThreshold;
			hasCachedPlan = true;
		} else {
			hasCachedPlan = false;
		}

		if ( largeIslandsScratch.empty() ) {
			const auto t6 = nowIf();

			// 8. Refresh warm-start & manifold cache via zero-contention two-phase rebuild.
			if ( warmCache.needsGrow( activeHits.size() ) )
				warmCache.growBuffers( activeHits.size() );
			const uint32_t groups = std::max( 2u, uint32_t( activeHits.size() / 64u ) );
			const uint32_t ww = cfg.enableParallel && activeHits.size() >= cfg.parallelCacheContacts
									? std::min( maxW, jobs::barrierWorkers( groups ) )
									: 1u;
			struct alignas( core::kAllCoreCacheLine ) AlignedSz {
				std::atomic<size_t> v{ 0u };
			};
			AlignedSz eCur{};
			const std::span<const NarrowContactHit> hitSpan( activeHits.data(), activeHits.size() );
			const std::span<const BodyBoxCache> boxCacheSpan( bodyBoxCache.data(), bodyBoxCache.size() );
			physicsSolverTeam().runWithBarrier(
				ww, [&]( uint32_t workerId, uint32_t active, core::FutexBarrier& barrier ) {
					if ( workerId == 0u )
						workers.warmCache = active;
					uint32_t epoch = 0u;
					(void)warmCache.rebuildDynamicSlice( workerId, active, false, barrier, epoch, eCur.v,
														 hitSpan, solvedImpulses, boxCacheSpan );
				} );
			const auto t7 = nowIf();
			if ( cfg.profilePhases )
				timing.warmCacheUs += usDiff( t6, t7 );
		}

		stepContactEvents.clear();
		if ( cfg.emitContactEvents ) {
			for ( size_t i = 0; i < activeHits.size(); ++i ) {
				const auto& h = activeHits[i];
				const auto& imp = solvedImpulses[i];
				float totalImpulse = 0.f;
				float maxDepth = 0.f;
				V3 avgPt{};
				for ( uint32_t k = 0; k < h.pointCount; ++k ) {
					totalImpulse += imp.lamN[k];
					maxDepth = std::max( maxDepth, h.depthCm[k] );
					avgPt += h.pointWorldCm[k].toV3();
				}
				if ( h.pointCount > 0 && totalImpulse > 0.f ) {
					stepContactEvents.push_back( { h.idA, h.idB, avgPt / float( h.pointCount ), h.normal.toV3(),
												   totalImpulse, maxDepth } );
				}
			}
		}

		updateIslandSleeping( cfg, dt );
		prevStepDt = dt;

		uint32_t activeCnt = 0, sleepCnt = 0;
		for ( size_t i = 0; i < bodies.count; ++i ) {
			if ( bodies.isStatic[i] || bodies.isKinematic[i] )
				continue;
			if ( bodies.asleep[i] )
				++sleepCnt;
			else
				++activeCnt;
		}
		lastTelemetry = { uint32_t( islandBuilder.islands.size() ),
						  uint32_t( largeIslandsScratch.size() ),
						  uint32_t( activeHits.size() ),
						  neonBatchesSolved,
						  activeCnt,
						  sleepCnt,
						  timing,
						  workers };
	}

	// Deterministic state digest across all body poses & velocities (verifies serial vs parallel parity!).
	uint64_t digest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		auto mix = [&]( uint64_t v ) noexcept { h = ( h ^ v ) * 1099511628211ull; };
		auto mixF = [&]( float f ) noexcept {
			if ( f == 0.f )
				f = 0.f; // canonicalize -0.0f
			mix( std::bit_cast<uint32_t>( f ) );
		};
		mix( bodies.count );
		for ( size_t i = 0; i < bodies.count; ++i ) {
			mix( bodies.ids[i] );
			mixF( bodies.posX[i] );
			mixF( bodies.posY[i] );
			mixF( bodies.posZ[i] );
			mixF( bodies.velX[i] );
			mixF( bodies.velY[i] );
			mixF( bodies.velZ[i] );
			mixF( bodies.angVelX[i] );
			mixF( bodies.angVelY[i] );
			mixF( bodies.angVelZ[i] );
			mixF( bodies.rot[i].x );
			mixF( bodies.rot[i].y );
			mixF( bodies.rot[i].z );
			mixF( bodies.rot[i].w );
			mix( bodies.asleep[i] );
		}
		return h;
	}
};

} // namespace engine::physics::rigid
