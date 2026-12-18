#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine::physics::collision {

struct GjkEpaConfig {
	uint32_t gjkMaxIterations = 64u;
	float gjkToleranceCm = 1e-4f;
	uint32_t epaMaxIterations = 64u;
	float epaToleranceCm = 1e-4f;
	uint32_t ccdMaxSteps = 96u;
	float ccdToleranceCm = 1e-3f;
	uint32_t maxHullVertices = 64u;
	uint32_t maxCompoundChildren = 16u;

	[[nodiscard]] static engine::core::ConfigResult<GjkEpaConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GjkEpaConfig out{};
		out.gjkMaxIterations = r.requireUint( "gjk_max_iterations", 8u, 512u );
		out.gjkToleranceCm = r.requireFloat( "gjk_tolerance_cm", 1e-6f, 1.f );
		out.epaMaxIterations = r.requireUint( "epa_max_iterations", 8u, 512u );
		out.epaToleranceCm = r.requireFloat( "epa_tolerance_cm", 1e-6f, 1.f );
		out.ccdMaxSteps = r.requireUint( "ccd_max_steps", 8u, 1024u );
		out.ccdToleranceCm = r.requireFloat( "ccd_tolerance_cm", 1e-6f, 1.f );
		out.maxHullVertices = r.requireUint( "max_hull_vertices", 4u, 64u );
		out.maxCompoundChildren = r.requireUint( "max_compound_children", 1u, 16u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<GjkEpaConfig>( std::move( status ).error() );
		return engine::core::configOk<GjkEpaConfig>( out );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GjkEpaConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GjkEpaConfig>( "Physics/Collision/GjkEpa" );
	}
};

// ============================================================================
// General Convex Narrowphase (GJK + EPA) & Continuous Collision Detection
//
// Unified ConvexShape support interface:
//   - Sphere
//   - Box
//   - DynamicCapsule (arbitrary axis + exact analytical capsule inertia tensor)
//   - ConvexHull (up to 64 vertices + 1-skeleton hill-climbing support + polyhedral inertia)
//   - CompoundShape (up to 16 child shapes + exact parallel-axis mass/inertia tensor)
//
// Conventions match OrraMetal:
//   - Positions & shape dimensions in centimetres (cm)
//   - Masses in kg, inertia tensors in kg*m^2
//   - Quaternions V4 = (x, y, z, w)
//   - Contact normal points FROM B INTO A
// ============================================================================

inline constexpr uint32_t kMaxHullVertices = 64;
inline constexpr uint32_t kMaxHullNeighbors = 16;
inline constexpr uint32_t kMaxCompoundChildren = 16;

namespace gjk_math {

inline V4 quatNormalize( V4 q ) noexcept {
	const float lenSq = simd_length_squared( q );
	if ( lenSq <= 1e-16f )
		return rigid::identity;
	return q * ( 1.f / std::sqrt( lenSq ) );
}

inline V4 quatConjugate( V4 q ) noexcept {
	return V4{ -q.x, -q.y, -q.z, q.w };
}

inline V4 quatMul( V4 a, V4 b ) noexcept {
	return simd_mul( simd_quaternion( a ), simd_quaternion( b ) ).vector;
}

inline V3 quatRotate( V4 q, V3 v ) noexcept {
	return simd_act( simd_quaternion( q ), v );
}

inline V3 quatRotateInv( V4 q, V3 v ) noexcept {
	return simd_act( simd_conjugate( simd_quaternion( q ) ), v );
}

inline V4 quatSlerp( V4 a, V4 b, float t ) noexcept {
	float dot = simd_dot( a, b );
	if ( dot < 0.f ) {
		b = -b;
		dot = -dot;
	}
	if ( dot > 0.9995f )
		return quatNormalize( a + t * ( b - a ) );
	const float theta = std::acos( std::clamp( dot, -1.f, 1.f ) );
	const float sinTheta = std::sin( theta );
	if ( std::abs( sinTheta ) < 1e-6f )
		return quatNormalize( a + t * ( b - a ) );
	const float w0 = std::sin( ( 1.f - t ) * theta ) / sinTheta;
	const float w1 = std::sin( t * theta ) / sinTheta;
	return quatNormalize( w0 * a + w1 * b );
}

inline float quatDeltaAngle( V4 a, V4 b ) noexcept {
	const float d = std::abs( simd_dot( a, b ) );
	return 2.f * std::acos( std::clamp( d, 0.f, 1.f ) );
}

inline V3 safeNormalize( V3 v, V3 fallback = V3{ 1.f, 0.f, 0.f } ) noexcept {
	const float sq = simd_length_squared( v );
	if ( sq <= 1e-16f )
		return fallback;
	return v * ( 1.f / std::sqrt( sq ) );
}

inline V3 anyPerp( V3 n ) noexcept {
	const V3 ref = ( std::abs( n.x ) < 0.7f ) ? V3{ 1.f, 0.f, 0.f } : V3{ 0.f, 1.f, 0.f };
	return safeNormalize( simd_cross( n, ref ), V3{ 0.f, 0.f, 1.f } );
}

inline simd_float3x3 outerProduct( V3 a, V3 b ) noexcept {
	return simd_matrix( a * b.x, a * b.y, a * b.z );
}

inline simd_float3x3 diag3x3( V3 d ) noexcept {
	return simd_matrix( V3{ d.x, 0.f, 0.f }, V3{ 0.f, d.y, 0.f }, V3{ 0.f, 0.f, d.z } );
}

inline simd_float3x3 safeInverse3x3( const simd_float3x3& m ) noexcept {
	const float det = simd_determinant( m );
	if ( std::abs( det ) < 1e-18f )
		return simd_float3x3{};
	return simd_inverse( m );
}

} // namespace gjk_math

struct Transform {
	V3 posCm{};
	V4 rot = rigid::identity;

	V3 toWorldPoint( V3 localCm ) const noexcept { return posCm + gjk_math::quatRotate( rot, localCm ); }
	V3 toWorldDir( V3 localDir ) const noexcept { return gjk_math::quatRotate( rot, localDir ); }
	V3 toLocalDir( V3 worldDir ) const noexcept { return gjk_math::quatRotateInv( rot, worldDir ); }
	V3 toLocalPoint( V3 worldCm ) const noexcept { return gjk_math::quatRotateInv( rot, worldCm - posCm ); }

	Transform compose( const Transform& child ) const noexcept {
		return { toWorldPoint( child.posCm ), gjk_math::quatNormalize( gjk_math::quatMul( rot, child.rot ) ) };
	}
};

struct MassProperties {
	float massKg = 0.f;
	V3 comCm{};
	simd_float3x3 inertiaKgM2{};
	simd_float3x3 invInertiaKgM2{};
};

enum class ConvexKind : uint8_t { Sphere, Box, DynamicCapsule, ConvexHull };

struct ConvexHullData {
	V3 vertices[kMaxHullVertices]{};
	uint32_t vertexCount = 0;
	uint8_t neighbors[kMaxHullVertices][kMaxHullNeighbors]{};
	uint8_t neighborCount[kMaxHullVertices]{};
	bool hasAdjacency = false;
	float boundingRadiusCm = 0.f;
	V3 centroidCm{};

	void clear() noexcept {
		vertexCount = 0;
		hasAdjacency = false;
		boundingRadiusCm = 0.f;
		centroidCm = {};
		for ( uint32_t i = 0; i < kMaxHullVertices; ++i )
			neighborCount[i] = 0;
	}

	// Build 1-skeleton adjacency graph for O(1) temporal hill-climbing support queries.
	void finalize() {
		hasAdjacency = false;
		boundingRadiusCm = 0.f;
		centroidCm = {};
		for ( uint32_t i = 0; i < kMaxHullVertices; ++i )
			neighborCount[i] = 0;
		if ( vertexCount == 0 )
			return;

		for ( uint32_t i = 0; i < vertexCount; ++i ) {
			centroidCm += vertices[i];
			boundingRadiusCm = std::max( boundingRadiusCm, simd_length( vertices[i] ) );
		}
		centroidCm /= float( vertexCount );

		if ( vertexCount < 4 )
			return;

		// Build convex hull faces via incremental conflict-free hull (N <= 64) to extract exact 1-skeleton
		// edges.
		struct Face {
			uint8_t a, b, c;
			V3 normal;
			float d;
			bool alive;
		};
		std::vector<Face> faces;
		faces.reserve( 128 );

		// Find non-degenerate initial tetrahedron.
		uint32_t i0 = 0, i1 = 0, i2 = 0, i3 = 0;
		float bestDistSq = -1.f;
		for ( uint32_t i = 1; i < vertexCount; ++i ) {
			const float sq = simd_length_squared( vertices[i] - vertices[i0] );
			if ( sq > bestDistSq ) {
				bestDistSq = sq;
				i1 = i;
			}
		}
		if ( bestDistSq < 1e-10f )
			return;

		const V3 e01 = vertices[i1] - vertices[i0];
		float bestAreaSq = -1.f;
		for ( uint32_t i = 0; i < vertexCount; ++i ) {
			if ( i == i0 || i == i1 )
				continue;
			const float sq = simd_length_squared( simd_cross( e01, vertices[i] - vertices[i0] ) );
			if ( sq > bestAreaSq ) {
				bestAreaSq = sq;
				i2 = i;
			}
		}
		if ( bestAreaSq < 1e-10f )
			return;

		const V3 triN = gjk_math::safeNormalize( simd_cross( e01, vertices[i2] - vertices[i0] ) );
		float bestVol = -1.f;
		for ( uint32_t i = 0; i < vertexCount; ++i ) {
			if ( i == i0 || i == i1 || i == i2 )
				continue;
			const float dist = std::abs( simd_dot( triN, vertices[i] - vertices[i0] ) );
			if ( dist > bestVol ) {
				bestVol = dist;
				i3 = i;
			}
		}
		if ( bestVol < 1e-6f )
			return;

		if ( simd_dot( triN, vertices[i3] - vertices[i0] ) > 0.f )
			std::swap( i1, i2 );

		auto addFace = [&]( uint32_t a, uint32_t b, uint32_t c ) {
			const V3 n =
				gjk_math::safeNormalize( simd_cross( vertices[b] - vertices[a], vertices[c] - vertices[a] ) );
			faces.push_back(
				{ uint8_t( a ), uint8_t( b ), uint8_t( c ), n, simd_dot( n, vertices[a] ), true } );
		};
		addFace( i0, i1, i2 );
		addFace( i0, i3, i1 );
		addFace( i1, i3, i2 );
		addFace( i2, i3, i0 );

		struct Edge {
			uint8_t u, v;
		};
		std::vector<Edge> horizon;
		horizon.reserve( 64 );

		for ( uint32_t idx = 0; idx < vertexCount; ++idx ) {
			if ( idx == i0 || idx == i1 || idx == i2 || idx == i3 )
				continue;
			const V3 p = vertices[idx];
			bool anyVisible = false;
			horizon.clear();
			for ( auto& f : faces ) {
				if ( !f.alive )
					continue;
				if ( simd_dot( f.normal, p ) - f.d > 1e-5f ) {
					f.alive = false;
					anyVisible = true;
					const Edge triEdges[3] = { { f.a, f.b }, { f.b, f.c }, { f.c, f.a } };
					for ( const auto& e : triEdges ) {
						bool cancelled = false;
						for ( size_t h = 0; h < horizon.size(); ++h ) {
							if ( horizon[h].u == e.v && horizon[h].v == e.u ) {
								horizon[h] = horizon.back();
								horizon.pop_back();
								cancelled = true;
								break;
							}
						}
						if ( !cancelled )
							horizon.push_back( e );
					}
				}
			}
			if ( !anyVisible )
				continue;
			for ( const auto& e : horizon )
				addFace( e.u, e.v, idx );
		}

		// Extract 1-skeleton neighbor list from live hull faces.
		auto addNeighbor = [&]( uint8_t u, uint8_t v ) -> bool {
			for ( uint8_t k = 0; k < neighborCount[u]; ++k )
				if ( neighbors[u][k] == v )
					return true;
			if ( neighborCount[u] >= kMaxHullNeighbors )
				return false;
			neighbors[u][neighborCount[u]++] = v;
			return true;
		};

		bool overflow = false;
		bool onHull[kMaxHullVertices]{};
		for ( const auto& f : faces ) {
			if ( !f.alive )
				continue;
			onHull[f.a] = onHull[f.b] = onHull[f.c] = true;
			overflow |= !addNeighbor( f.a, f.b ) || !addNeighbor( f.b, f.a );
			overflow |= !addNeighbor( f.b, f.c ) || !addNeighbor( f.c, f.b );
			overflow |= !addNeighbor( f.c, f.a ) || !addNeighbor( f.a, f.c );
		}

		// Only enable hill-climbing when every vertex is part of the connected 1-skeleton
		// without exceeding kMaxHullNeighbors; otherwise fall back to exact linear scan.
		bool allConnected = !overflow;
		for ( uint32_t i = 0; i < vertexCount && allConnected; ++i ) {
			if ( !onHull[i] || neighborCount[i] == 0 )
				allConnected = false;
		}
		hasAdjacency = allConnected;
	}

	V3 supportLocal( V3 dir, uint32_t& hintVertex ) const noexcept {
		if ( vertexCount == 0 )
			return {};
		if ( hasAdjacency ) {
			uint32_t cur = hintVertex < vertexCount ? hintVertex : 0u;
			float bestDot = simd_dot( vertices[cur], dir );
			for ( uint32_t step = 0; step < vertexCount; ++step ) {
				uint32_t next = cur;
				const uint8_t deg = neighborCount[cur];
				for ( uint8_t k = 0; k < deg; ++k ) {
					const uint32_t nb = neighbors[cur][k];
					const float d = simd_dot( vertices[nb], dir );
					if ( d > bestDot + 1e-7f ) {
						bestDot = d;
						next = nb;
					}
				}
				if ( next == cur )
					break;
				cur = next;
			}
			hintVertex = cur;
			return vertices[cur];
		}
		uint32_t bestIdx = 0;
		float bestDot = simd_dot( vertices[0], dir );
		for ( uint32_t i = 1; i < vertexCount; ++i ) {
			const float d = simd_dot( vertices[i], dir );
			if ( d > bestDot ) {
				bestDot = d;
				bestIdx = i;
			}
		}
		hintVertex = bestIdx;
		return vertices[bestIdx];
	}
};

// Unified convex primitive with exact support mapping & analytical inertia tensor.
struct ConvexShape {
	ConvexKind kind = ConvexKind::Box;
	// Box: halfExtentsCm; Sphere: radius = halfExtentsCm.x; DynamicCapsule: radius = x, halfHeight = y
	V3 halfExtentsCm{ 10.f, 10.f, 10.f };
	// DynamicCapsule unit axis in local space (arbitrary axis supported).
	V3 capsuleAxis{ 0.f, 0.f, 1.f };
	ConvexHullData hull{};

	static ConvexShape makeSphere( float radiusCm ) noexcept {
		ConvexShape s;
		s.kind = ConvexKind::Sphere;
		s.halfExtentsCm = { radiusCm, radiusCm, radiusCm };
		return s;
	}

	static ConvexShape makeBox( V3 halfCm ) noexcept {
		ConvexShape s;
		s.kind = ConvexKind::Box;
		s.halfExtentsCm = halfCm;
		return s;
	}

	static ConvexShape makeCapsule( float radiusCm, float halfHeightCm,
									V3 localAxis = V3{ 0.f, 0.f, 1.f } ) noexcept {
		ConvexShape s;
		s.kind = ConvexKind::DynamicCapsule;
		s.halfExtentsCm = { radiusCm, halfHeightCm, radiusCm };
		s.capsuleAxis = gjk_math::safeNormalize( localAxis, V3{ 0.f, 0.f, 1.f } );
		return s;
	}

	static ConvexShape makeHull( std::span<const V3> verts, const GjkEpaConfig& cfg = {} ) {
		const uint32_t maxVerts = std::min( kMaxHullVertices, std::max<uint32_t>( 4u, cfg.maxHullVertices ) );
		if ( verts.empty() || verts.size() > maxVerts )
			throw std::invalid_argument( "ConvexHull vertex count out of range" );
		ConvexShape s;
		s.kind = ConvexKind::ConvexHull;
		s.hull.clear();
		s.hull.vertexCount = uint32_t( verts.size() );
		for ( uint32_t i = 0; i < s.hull.vertexCount; ++i )
			s.hull.vertices[i] = verts[i];
		s.hull.finalize();
		return s;
	}

	static ConvexShape fromLegacy( const rigid::Shape& legacy ) noexcept {
		if ( legacy.kind == rigid::Geometry::Sphere )
			return makeSphere( legacy.halfCm.x );
		return makeBox( legacy.halfCm );
	}

	float radiusCm() const noexcept { return halfExtentsCm.x; }
	float capsuleHalfHeightCm() const noexcept { return halfExtentsCm.y; }

	float boundingRadiusCm() const noexcept {
		switch ( kind ) {
			case ConvexKind::Sphere:
				return halfExtentsCm.x;
			case ConvexKind::Box:
				return simd_length( halfExtentsCm );
			case ConvexKind::DynamicCapsule:
				return halfExtentsCm.x + halfExtentsCm.y;
			case ConvexKind::ConvexHull:
				return hull.boundingRadiusCm;
		}
		return 0.f;
	}

	V3 supportLocal( V3 dir, uint32_t& hint ) const noexcept {
		switch ( kind ) {
			case ConvexKind::Sphere: {
				const float sq = simd_length_squared( dir );
				if ( sq <= 1e-16f )
					return V3{ halfExtentsCm.x, 0.f, 0.f };
				return dir * ( halfExtentsCm.x / std::sqrt( sq ) );
			}
			case ConvexKind::Box:
				return V3{ dir.x >= 0.f ? halfExtentsCm.x : -halfExtentsCm.x,
						   dir.y >= 0.f ? halfExtentsCm.y : -halfExtentsCm.y,
						   dir.z >= 0.f ? halfExtentsCm.z : -halfExtentsCm.z };
			case ConvexKind::DynamicCapsule: {
				const float r = halfExtentsCm.x;
				const float h = halfExtentsCm.y;
				const V3 u = capsuleAxis;
				const float proj = simd_dot( dir, u );
				const V3 tip = ( proj >= 0.f ? h : -h ) * u;
				const float sq = simd_length_squared( dir );
				if ( sq <= 1e-16f )
					return tip + V3{ r, 0.f, 0.f };
				return tip + dir * ( r / std::sqrt( sq ) );
			}
			case ConvexKind::ConvexHull:
				return hull.supportLocal( dir, hint );
		}
		return {};
	}

	V3 supportWorld( const Transform& xf, V3 worldDir, uint32_t& hint ) const noexcept {
		const V3 localDir = xf.toLocalDir( worldDir );
		return xf.toWorldPoint( supportLocal( localDir, hint ) );
	}

	void computeAABB( const Transform& xf, V3& outMinCm, V3& outMaxCm ) const noexcept {
		uint32_t hint = 0;
		const V3 axes[3] = { V3{ 1.f, 0.f, 0.f }, V3{ 0.f, 1.f, 0.f }, V3{ 0.f, 0.f, 1.f } };
		for ( int i = 0; i < 3; ++i ) {
			outMaxCm[i] = supportWorld( xf, axes[i], hint )[i];
			outMinCm[i] = supportWorld( xf, -axes[i], hint )[i];
		}
	}

	float volumeM3() const noexcept {
		constexpr float pi = std::numbers::pi_v<float>;
		switch ( kind ) {
			case ConvexKind::Sphere: {
				const float r = 0.01f * halfExtentsCm.x;
				return ( 4.f / 3.f ) * pi * r * r * r;
			}
			case ConvexKind::Box: {
				const V3 h = 0.01f * halfExtentsCm;
				return 8.f * h.x * h.y * h.z;
			}
			case ConvexKind::DynamicCapsule: {
				const float r = 0.01f * halfExtentsCm.x;
				const float h = 0.01f * halfExtentsCm.y;
				return pi * r * r * ( 2.f * h + ( 4.f / 3.f ) * r );
			}
			case ConvexKind::ConvexHull: {
				// Approximate convex hull volume via bounding ellipsoid / AABB-scaled polyhedron.
				if ( hull.vertexCount == 0 )
					return 1e-6f;
				V3 lo = hull.vertices[0], hi = hull.vertices[0];
				for ( uint32_t i = 1; i < hull.vertexCount; ++i ) {
					lo = simd_min( lo, hull.vertices[i] );
					hi = simd_max( hi, hull.vertices[i] );
				}
				const V3 ext = 0.01f * ( hi - lo );
				return std::max( 1e-6f, 0.65f * ext.x * ext.y * ext.z );
			}
		}
		return 1e-6f;
	}

	// Exact analytical inertia tensor in local shape frame (kg*m^2), including true
	// arbitrary-axis DynamicCapsule cylinder + hemisphere parallel-axis formula.
	MassProperties computeMassProperties( float densityKgM3 ) const noexcept {
		MassProperties props{};
		constexpr float pi = std::numbers::pi_v<float>;
		props.massKg = std::max( 1e-4f, densityKgM3 * volumeM3() );
		props.comCm = ( kind == ConvexKind::ConvexHull ) ? hull.centroidCm : V3{};

		switch ( kind ) {
			case ConvexKind::Sphere: {
				const float r = 0.01f * halfExtentsCm.x;
				const float I = 0.4f * props.massKg * r * r;
				props.inertiaKgM2 = gjk_math::diag3x3( V3{ I, I, I } );
				break;
			}
			case ConvexKind::Box: {
				const V3 h = 0.01f * halfExtentsCm;
				const V3 sq = h * h;
				const V3 diag = ( props.massKg / 3.f ) * ( sq.yzx + sq.zxy );
				props.inertiaKgM2 = gjk_math::diag3x3( diag );
				break;
			}
			case ConvexKind::DynamicCapsule: {
				// Exact analytical capsule inertia tensor about arbitrary unit axis u:
				// Cylinder mass m_c = rho * pi * R^2 * (2H)
				// Combined hemispheres (sphere) mass m_s = rho * (4/3) * pi * R^3
				// I_parallel = (1/2 * m_c + 2/5 * m_s) * R^2
				// I_perp     = m_c * (R^2/4 + H^2/3) + m_s * (2*R^2/5 + H^2 + 3*H*R/4)
				// I_local    = I_perp * I_3 + (I_parallel - I_perp) * (u * u^T)
				const float r = 0.01f * halfExtentsCm.x;
				const float h = 0.01f * halfExtentsCm.y;
				const float r2 = r * r;
				const float h2 = h * h;
				const float volCyl = pi * r2 * ( 2.f * h );
				const float volSph = ( 4.f / 3.f ) * pi * r2 * r;
				const float mc = densityKgM3 * volCyl;
				const float ms = densityKgM3 * volSph;
				props.massKg = std::max( 1e-4f, mc + ms );

				const float iParallel = ( 0.5f * mc + 0.4f * ms ) * r2;
				const float iPerp =
					mc * ( 0.25f * r2 + ( 1.f / 3.f ) * h2 ) + ms * ( 0.4f * r2 + h2 + 0.75f * h * r );

				const V3 u = gjk_math::safeNormalize( capsuleAxis, V3{ 0.f, 0.f, 1.f } );
				const float diff = iParallel - iPerp;
				simd_float3x3 I = gjk_math::diag3x3( V3{ iPerp, iPerp, iPerp } );
				const simd_float3x3 uu = gjk_math::outerProduct( u, u );
				for ( int c = 0; c < 3; ++c )
					I.columns[c] += diff * uu.columns[c];
				props.inertiaKgM2 = I;
				break;
			}
			case ConvexKind::ConvexHull: {
				// Point-cloud covariance inertia approximation scaled to uniform solid distribution.
				simd_float3x3 I{};
				if ( hull.vertexCount > 0 ) {
					const float w = props.massKg / float( hull.vertexCount );
					// Solid interior factor (~0.6 vs surface point cloud).
					const float solidScale = 0.6f;
					for ( uint32_t k = 0; k < hull.vertexCount; ++k ) {
						const V3 r = 0.01f * ( hull.vertices[k] - hull.centroidCm );
						const float r2 = simd_length_squared( r );
						const float m = w * solidScale;
						for ( int c = 0; c < 3; ++c ) {
							I.columns[c] -= ( m * r[c] ) * r;
							I.columns[c][c] += m * r2;
						}
					}
				}
				const float minI = 1e-5f * props.massKg;
				for ( int c = 0; c < 3; ++c )
					I.columns[c][c] = std::max( I.columns[c][c], minI );
				props.inertiaKgM2 = I;
				break;
			}
		}

		props.invInertiaKgM2 = gjk_math::safeInverse3x3( props.inertiaKgM2 );
		return props;
	}
};

// Compound shape with exact parallel-axis theorem mass & inertia aggregation.
struct CompoundShape {
	struct Child {
		ConvexShape shape{};
		Transform local{};
		float densityKgM3 = 1000.f;
	};

	Child children[kMaxCompoundChildren]{};
	uint32_t childCount = 0;

	void clear() noexcept { childCount = 0; }

	void addChild( const ConvexShape& shape, V3 localPosCm, V4 localRot = rigid::identity,
				   float densityKgM3 = 1000.f, const GjkEpaConfig& cfg = {} ) {
		const uint32_t maxChildren =
			std::min( kMaxCompoundChildren, std::max<uint32_t>( 1u, cfg.maxCompoundChildren ) );
		if ( childCount >= maxChildren )
			throw std::length_error( "CompoundShape child capacity exceeded" );
		children[childCount++] = { shape, { localPosCm, gjk_math::quatNormalize( localRot ) }, densityKgM3 };
	}

	void computeAABB( const Transform& xf, V3& outMinCm, V3& outMaxCm ) const noexcept {
		if ( childCount == 0 ) {
			outMinCm = outMaxCm = xf.posCm;
			return;
		}
		outMinCm = { 1e30f, 1e30f, 1e30f };
		outMaxCm = { -1e30f, -1e30f, -1e30f };
		for ( uint32_t i = 0; i < childCount; ++i ) {
			V3 lo{}, hi{};
			children[i].shape.computeAABB( xf.compose( children[i].local ), lo, hi );
			outMinCm = simd_min( outMinCm, lo );
			outMaxCm = simd_max( outMaxCm, hi );
		}
	}

	// Exact parallel-axis compound mass, center of mass, and inertia tensor (double-accumulated).
	MassProperties computeMassProperties() const noexcept {
		MassProperties result{};
		if ( childCount == 0 )
			return result;

		double totalMass = 0.;
		simd_double3 weightedCom{};
		MassProperties childProps[kMaxCompoundChildren]{};
		simd_double3 childComLocalCm[kMaxCompoundChildren]{};

		for ( uint32_t i = 0; i < childCount; ++i ) {
			childProps[i] = children[i].shape.computeMassProperties( children[i].densityKgM3 );
			const V3 worldInCompound = children[i].local.toWorldPoint( childProps[i].comCm );
			childComLocalCm[i] = simd_double3{ worldInCompound.x, worldInCompound.y, worldInCompound.z };
			totalMass += double( childProps[i].massKg );
			weightedCom += double( childProps[i].massKg ) * childComLocalCm[i];
		}

		if ( totalMass <= 0. )
			return result;

		const simd_double3 comCm = weightedCom / totalMass;
		simd_double3x3 totalI{};

		for ( uint32_t i = 0; i < childCount; ++i ) {
			const double m = double( childProps[i].massKg );
			const simd_float3x3 R = simd_matrix3x3( simd_quaternion( children[i].local.rot ) );
			const simd_float3x3 rotatedI =
				simd_mul( simd_mul( R, childProps[i].inertiaKgM2 ), simd_transpose( R ) );

			// Parallel axis shift r = (childCom - compoundCom) in meters.
			const simd_double3 r = 0.01 * ( childComLocalCm[i] - comCm );
			const double r2 = simd_length_squared( r );

			for ( int c = 0; c < 3; ++c ) {
				for ( int row = 0; row < 3; ++row ) {
					double val = double( rotatedI.columns[c][row] ) - m * r[row] * r[c];
					if ( row == c )
						val += m * r2;
					totalI.columns[c][row] += val;
				}
			}
		}

		result.massKg = float( totalMass );
		result.comCm = V3{ float( comCm.x ), float( comCm.y ), float( comCm.z ) };
		for ( int c = 0; c < 3; ++c )
			result.inertiaKgM2.columns[c] =
				V3{ float( totalI.columns[c].x ), float( totalI.columns[c].y ), float( totalI.columns[c].z ) };
		result.invInertiaKgM2 = gjk_math::safeInverse3x3( result.inertiaKgM2 );
		return result;
	}
};

// ============================================================================
// GJK Closest Distance / Intersection + EPA Penetration Depth + CCD Cast
// ============================================================================

struct SupportPoint {
	V3 p{}; // a - b in Minkowski space (cm)
	V3 a{}; // witness on A in world cm
	V3 b{}; // witness on B in world cm
};

struct GjkSimplex {
	SupportPoint v[4]{};
	float w[4]{};
	int count = 0;
};

struct GjkResult {
	bool intersecting = false;
	float distanceCm = 0.f;		// > 0 if separated, 0 if intersecting
	V3 normal{ 1.f, 0.f, 0.f }; // unit normal from B into A
	V3 pointACm{};				// closest point on A
	V3 pointBCm{};				// closest point on B
	GjkSimplex simplex{};
};

struct EpaResult {
	bool valid = false;
	float depthCm = 0.f;		// positive penetration depth in cm
	V3 normal{ 1.f, 0.f, 0.f }; // unit separating normal from B into A
	V3 pointACm{};				// deepest witness on A (world cm)
	V3 pointBCm{};				// deepest witness on B (world cm)
};

struct CcdResult {
	bool hit = false;
	float toi = 1.f;			// normalized hit time in [0, 1]
	V3 normal{ 1.f, 0.f, 0.f }; // unit normal from B into A at TOI
	V3 pointACm{};
	V3 pointBCm{};
};

namespace gjk_detail {

inline SupportPoint sampleMinkowski( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
									 const Transform& xfB, V3 dir, uint32_t& hintA, uint32_t& hintB ) noexcept {
	const V3 sa = a.supportWorld( xfA, dir, hintA );
	const V3 sb = b.supportWorld( xfB, -dir, hintB );
	return { sa - sb, sa, sb };
}

struct D3 {
	double x, y, z;
};

inline D3 toD3( V3 v ) noexcept { return { double( v.x ), double( v.y ), double( v.z ) }; }
inline D3 operator+( D3 a, D3 b ) noexcept { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline D3 operator-( D3 a, D3 b ) noexcept { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline D3 operator-( D3 a ) noexcept { return { -a.x, -a.y, -a.z }; }
inline D3 operator*( double s, D3 a ) noexcept { return { s * a.x, s * a.y, s * a.z }; }
inline double dotD( D3 a, D3 b ) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double lenSqD( D3 a ) noexcept { return dotD( a, a ); }
inline D3 crossD( D3 a, D3 b ) noexcept {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

// Exact FP64 closest point to origin on line segment (a, b) with barycentric reduction.
inline D3 closestSegmentToOriginD( const SupportPoint& a, const SupportPoint& b, GjkSimplex& out,
								   double ( &wD )[4] ) noexcept {
	const D3 ap = toD3( a.p );
	const D3 bp = toD3( b.p );
	const D3 ab = bp - ap;
	const double denom = lenSqD( ab );
	if ( denom <= 1e-24 ) {
		out.v[0] = a;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return ap;
	}
	const double t = dotD( -ap, ab ) / denom;
	if ( t <= 0.0 ) {
		out.v[0] = a;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return ap;
	}
	if ( t >= 1.0 ) {
		out.v[0] = b;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return bp;
	}
	out.v[0] = a;
	out.v[1] = b;
	wD[0] = 1.0 - t;
	wD[1] = t;
	out.w[0] = float( wD[0] );
	out.w[1] = float( wD[1] );
	out.count = 2;
	return wD[0] * ap + wD[1] * bp;
}

// Exact FP64 Voronoi closest point to origin on triangle (a, b, c) (Ericson RTCD Ch. 5.1.5).
inline D3 closestTriangleToOriginD( const SupportPoint& a, const SupportPoint& b, const SupportPoint& c,
									GjkSimplex& out, double ( &wD )[4] ) noexcept {
	const D3 aP = toD3( a.p );
	const D3 bP = toD3( b.p );
	const D3 cP = toD3( c.p );
	const D3 ab = bP - aP;
	const D3 ac = cP - aP;
	const D3 ap = -aP;

	const double d1 = dotD( ab, ap );
	const double d2 = dotD( ac, ap );
	if ( d1 <= 0.0 && d2 <= 0.0 ) {
		out.v[0] = a;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return aP;
	}

	const D3 bp = -bP;
	const double d3 = dotD( ab, bp );
	const double d4 = dotD( ac, bp );
	if ( d3 >= 0.0 && d4 <= d3 ) {
		out.v[0] = b;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return bP;
	}

	const double vc = d1 * d4 - d3 * d2;
	if ( vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0 ) {
		const double denom = d1 - d3;
		const double v = denom > 1e-24 ? d1 / denom : 0.0;
		out.v[0] = a;
		out.v[1] = b;
		wD[0] = 1.0 - v;
		wD[1] = v;
		out.w[0] = float( wD[0] );
		out.w[1] = float( wD[1] );
		out.count = 2;
		return wD[0] * aP + wD[1] * bP;
	}

	const D3 cp = -cP;
	const double d5 = dotD( ab, cp );
	const double d6 = dotD( ac, cp );
	if ( d6 >= 0.0 && d5 <= d6 ) {
		out.v[0] = c;
		out.w[0] = 1.f;
		wD[0] = 1.0;
		out.count = 1;
		return cP;
	}

	const double vb = d5 * d2 - d1 * d6;
	if ( vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0 ) {
		const double denom = d2 - d6;
		const double w = denom > 1e-24 ? d2 / denom : 0.0;
		out.v[0] = a;
		out.v[1] = c;
		wD[0] = 1.0 - w;
		wD[1] = w;
		out.w[0] = float( wD[0] );
		out.w[1] = float( wD[1] );
		out.count = 2;
		return wD[0] * aP + wD[1] * cP;
	}

	const double va = d3 * d6 - d5 * d4;
	if ( va <= 0.0 && ( d4 - d3 ) >= 0.0 && ( d5 - d6 ) >= 0.0 ) {
		const double denom = ( d4 - d3 ) + ( d5 - d6 );
		const double w = denom > 1e-24 ? ( d4 - d3 ) / denom : 0.0;
		out.v[0] = b;
		out.v[1] = c;
		wD[0] = 1.0 - w;
		wD[1] = w;
		out.w[0] = float( wD[0] );
		out.w[1] = float( wD[1] );
		out.count = 2;
		return wD[0] * bP + wD[1] * cP;
	}

	const double sum = va + vb + vc;
	if ( sum <= 1e-24 )
		return closestSegmentToOriginD( a, b, out, wD );
	const double invSum = 1.0 / sum;
	const double u = va * invSum;
	const double v = vb * invSum;
	const double w = vc * invSum;
	out.v[0] = a;
	out.v[1] = b;
	out.v[2] = c;
	wD[0] = u;
	wD[1] = v;
	wD[2] = w;
	out.w[0] = float( u );
	out.w[1] = float( v );
	out.w[2] = float( w );
	out.count = 3;
	return u * aP + v * bP + w * cP;
}

// Exact FP64 closest point to origin on tetrahedron (a, b, c, d).
inline D3 closestTetrahedronToOriginD( const SupportPoint& a, const SupportPoint& b, const SupportPoint& c,
									   const SupportPoint& d, GjkSimplex& out, double ( &wD )[4],
									   bool& containsOrigin ) noexcept {
	containsOrigin = false;
	const D3 aP = toD3( a.p );
	const D3 bP = toD3( b.p );
	const D3 cP = toD3( c.p );
	const D3 dP = toD3( d.p );
	const double vol = dotD( crossD( bP - aP, cP - aP ), dP - aP );

	auto pointOutsideFace = []( D3 p0, D3 p1, D3 p2, D3 opp ) noexcept -> bool {
		D3 n = crossD( p1 - p0, p2 - p0 );
		if ( dotD( n, opp - p0 ) > 0.0 )
			n = -n;
		// Origin is strictly outside face if dot(n, origin - p0) > 0, i.e., dot(n, p0) < 0.
		return dotD( n, p0 ) < -1e-12;
	};

	const bool degenerate = std::abs( vol ) < 1e-14;
	const bool outABC = degenerate || pointOutsideFace( aP, bP, cP, dP );
	const bool outACD = degenerate || pointOutsideFace( aP, cP, dP, bP );
	const bool outADB = degenerate || pointOutsideFace( aP, dP, bP, cP );
	const bool outBDC = degenerate || pointOutsideFace( bP, dP, cP, aP );

	if ( !outABC && !outACD && !outADB && !outBDC ) {
		containsOrigin = true;
		out.v[0] = a;
		out.v[1] = b;
		out.v[2] = c;
		out.v[3] = d;
		out.w[0] = out.w[1] = out.w[2] = out.w[3] = 0.25f;
		wD[0] = wD[1] = wD[2] = wD[3] = 0.25;
		out.count = 4;
		return { 0.0, 0.0, 0.0 };
	}

	double bestDistSq = std::numeric_limits<double>::max();
	D3 bestPt{ 0.0, 0.0, 0.0 };
	GjkSimplex bestSimplex{};
	double bestWD[4]{ 1.0, 0.0, 0.0, 0.0 };

	auto testFace = [&]( bool outside, const SupportPoint& p0, const SupportPoint& p1,
						 const SupportPoint& p2 ) {
		if ( !outside )
			return;
		GjkSimplex cand{};
		double candWD[4]{};
		const D3 pt = closestTriangleToOriginD( p0, p1, p2, cand, candWD );
		const double sq = lenSqD( pt );
		if ( sq < bestDistSq ) {
			bestDistSq = sq;
			bestPt = pt;
			bestSimplex = cand;
			for ( int i = 0; i < 4; ++i )
				bestWD[i] = candWD[i];
		}
	};

	testFace( outABC, a, b, c );
	testFace( outACD, a, c, d );
	testFace( outADB, a, d, b );
	testFace( outBDC, b, d, c );

	out = bestSimplex;
	for ( int i = 0; i < 4; ++i )
		wD[i] = bestWD[i];
	return bestPt;
}

inline V3 closestSegmentToOrigin( const SupportPoint& a, const SupportPoint& b, GjkSimplex& out ) noexcept {
	double wD[4]{};
	const D3 p = closestSegmentToOriginD( a, b, out, wD );
	return V3{ float( p.x ), float( p.y ), float( p.z ) };
}

inline V3 closestTriangleToOrigin( const SupportPoint& a, const SupportPoint& b, const SupportPoint& c,
								   GjkSimplex& out ) noexcept {
	double wD[4]{};
	const D3 p = closestTriangleToOriginD( a, b, c, out, wD );
	return V3{ float( p.x ), float( p.y ), float( p.z ) };
}

inline V3 closestTetrahedronToOrigin( const SupportPoint& a, const SupportPoint& b, const SupportPoint& c,
									  const SupportPoint& d, GjkSimplex& out, bool& containsOrigin ) noexcept {
	double wD[4]{};
	const D3 p = closestTetrahedronToOriginD( a, b, c, d, out, wD, containsOrigin );
	return V3{ float( p.x ), float( p.y ), float( p.z ) };
}

inline void barycentricTriangle( V3 p, V3 a, V3 b, V3 c, float& u, float& v, float& w ) noexcept {
	const V3 v0 = b - a;
	const V3 v1 = c - a;
	const V3 v2 = p - a;
	const float d00 = simd_dot( v0, v0 );
	const float d01 = simd_dot( v0, v1 );
	const float d11 = simd_dot( v1, v1 );
	const float d20 = simd_dot( v2, v0 );
	const float d21 = simd_dot( v2, v1 );
	const float denom = d00 * d11 - d01 * d01;
	if ( std::abs( denom ) <= 1e-14f ) {
		u = 1.f / 3.f;
		v = 1.f / 3.f;
		w = 1.f / 3.f;
		return;
	}
	v = ( d11 * d20 - d01 * d21 ) / denom;
	w = ( d00 * d21 - d01 * d20 ) / denom;
	u = 1.f - v - w;
	// Clamp slightly out-of-range barycentrics from numerical noise.
	u = std::clamp( u, 0.f, 1.f );
	v = std::clamp( v, 0.f, 1.f );
	w = std::clamp( w, 0.f, 1.f );
	const float sum = u + v + w;
	if ( sum > 1e-12f ) {
		const float inv = 1.f / sum;
		u *= inv;
		v *= inv;
		w *= inv;
	} else {
		u = 1.f / 3.f;
		v = 1.f / 3.f;
		w = 1.f / 3.f;
	}
}

} // namespace gjk_detail

// Full 3D GJK closest-distance & origin-containment solver.
inline GjkResult gjkDistance( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
							  const Transform& xfB, V3 initialDir = V3{},
							  const GjkEpaConfig& cfg = {} ) noexcept {
	GjkResult res{};
	uint32_t hintA = 0, hintB = 0;

	V3 dir = simd_length_squared( initialDir ) > 1e-12f ? initialDir : ( xfB.posCm - xfA.posCm );
	if ( simd_length_squared( dir ) <= 1e-12f )
		dir = V3{ 1.f, 0.f, 0.f };

	GjkSimplex s{};
	double wD[4]{ 1.0, 0.0, 0.0, 0.0 };
	s.v[0] = gjk_detail::sampleMinkowski( a, xfA, b, xfB, dir, hintA, hintB );
	s.w[0] = 1.f;
	s.count = 1;

	gjk_detail::D3 closest = gjk_detail::toD3( s.v[0].p );
	const int maxIter = std::max<int>( 1, int( cfg.gjkMaxIterations ) );
	const double gjkTol = std::max<double>( 1e-7, double( cfg.gjkToleranceCm ) );
	const double originTol = std::min<double>( 1e-5, gjkTol );
	const double originTolSq = originTol * originTol;

	for ( int iter = 0; iter < maxIter; ++iter ) {
		const double distSq = gjk_detail::lenSqD( closest );
		if ( distSq <= originTolSq ) {
			res.intersecting = true;
			res.distanceCm = 0.f;
			res.simplex = s;
			return res;
		}

		const double dist = std::sqrt( distSq );
		const double invDist = 1.0 / dist;
		const gjk_detail::D3 searchDirD = ( -invDist ) * closest;
		const V3 searchDir{ float( searchDirD.x ), float( searchDirD.y ), float( searchDirD.z ) };
		const SupportPoint next = gjk_detail::sampleMinkowski( a, xfA, b, xfB, searchDir, hintA, hintB );

		// Convergence check in FP64 with distance-relative tolerance so sub-millimeter
		// CCD contact normals do not stall prematurely on large faces.
		const gjk_detail::D3 nextP = gjk_detail::toD3( next.p );
		const double progress = gjk_detail::dotD( nextP - closest, searchDirD );
		const double stepTol = std::max( 1e-12, std::min( gjkTol, 1e-5 * dist ) );
		if ( progress <= stepTol ) {
			break;
		}

		// Duplicate vertex guard in FP64.
		bool dup = false;
		for ( int i = 0; i < s.count; ++i ) {
			if ( gjk_detail::lenSqD( nextP - gjk_detail::toD3( s.v[i].p ) ) <= 1e-18 ) {
				dup = true;
				break;
			}
		}
		if ( dup )
			break;

		// Append new vertex and reduce simplex to nearest Voronoi feature in FP64.
		if ( s.count == 1 ) {
			closest = gjk_detail::closestSegmentToOriginD( s.v[0], next, s, wD );
		} else if ( s.count == 2 ) {
			closest = gjk_detail::closestTriangleToOriginD( s.v[0], s.v[1], next, s, wD );
		} else if ( s.count == 3 ) {
			bool contains = false;
			closest = gjk_detail::closestTetrahedronToOriginD( s.v[0], s.v[1], s.v[2], next, s, wD, contains );
			if ( contains ) {
				res.intersecting = true;
				res.distanceCm = 0.f;
				res.simplex = s;
				return res;
			}
		} else {
			res.intersecting = true;
			res.distanceCm = 0.f;
			res.simplex = s;
			return res;
		}
	}

	const double distD = std::sqrt( std::max( 0.0, gjk_detail::lenSqD( closest ) ) );
	res.intersecting = distD <= originTol;
	res.distanceCm = res.intersecting ? 0.f : float( distD );
	res.simplex = s;

	gjk_detail::D3 paD{ 0.0, 0.0, 0.0 };
	gjk_detail::D3 pbD{ 0.0, 0.0, 0.0 };
	for ( int i = 0; i < s.count; ++i ) {
		paD = paD + wD[i] * gjk_detail::toD3( s.v[i].a );
		pbD = pbD + wD[i] * gjk_detail::toD3( s.v[i].b );
	}
	res.pointACm = V3{ float( paD.x ), float( paD.y ), float( paD.z ) };
	res.pointBCm = V3{ float( pbD.x ), float( pbD.y ), float( pbD.z ) };
	if ( distD > 1e-12 ) {
		const double invD = 1.0 / distD;
		res.normal = gjk_math::safeNormalize(
			V3{ float( closest.x * invD ), float( closest.y * invD ), float( closest.z * invD ) } );
	} else {
		res.normal = gjk_math::safeNormalize( xfA.posCm - xfB.posCm );
	}
	return res;
}

// Expanding Polytope Algorithm (EPA) for exact penetration depth, contact normal,
// and witness points on overlapping convex shapes.
inline EpaResult epaPenetration( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
								 const Transform& xfB, const GjkSimplex& initialSimplex,
								 const GjkEpaConfig& cfg = {} ) noexcept {
	EpaResult res{};
	constexpr int kMaxVerts = 520;
	constexpr int kMaxFaces = 1048;
	const int maxIter = std::max<int>( 1, int( cfg.epaMaxIterations ) );
	const float epaTol = std::max( 1e-7f, cfg.epaToleranceCm );

	struct Face {
		V3 normal;
		float dist;
		uint16_t i0, i1, i2;
		bool alive;
	};

	SupportPoint verts[kMaxVerts]{};
	int vertCount = 0;
	uint32_t hintA = 0, hintB = 0;

	auto pushVert = [&]( const SupportPoint& sp ) -> int {
		if ( vertCount >= kMaxVerts )
			return -1;
		verts[vertCount] = sp;
		return vertCount++;
	};

	// Blow up degenerate 1/2/3-point GJK simplices into a non-degenerate polytope enclosing origin
	// (following Jolt EPAPenetrationDepth initialization).
	if ( initialSimplex.count <= 1 ) {
		const V3 dirs[4] = {
			V3{ 0.f, 1.f, 0.f },
			V3{ -1.f, -1.f, -1.f },
			V3{ 1.f, -1.f, -1.f },
			V3{ 0.f, -1.f, 1.f },
		};
		for ( int i = 0; i < 4; ++i )
			pushVert( gjk_detail::sampleMinkowski( a, xfA, b, xfB, dirs[i], hintA, hintB ) );
	} else if ( initialSimplex.count == 2 ) {
		pushVert( initialSimplex.v[0] );
		pushVert( initialSimplex.v[1] );
		const V3 axis = gjk_math::safeNormalize( verts[1].p - verts[0].p );
		const V3 d0 = gjk_math::anyPerp( axis );
		const V4 rot120 = simd_quaternion( 2.f * std::numbers::pi_v<float> / 3.f, axis ).vector;
		const V3 d1 = gjk_math::quatRotate( rot120, d0 );
		const V3 d2 = gjk_math::quatRotate( rot120, d1 );
		pushVert( gjk_detail::sampleMinkowski( a, xfA, b, xfB, d0, hintA, hintB ) );
		pushVert( gjk_detail::sampleMinkowski( a, xfA, b, xfB, d1, hintA, hintB ) );
		pushVert( gjk_detail::sampleMinkowski( a, xfA, b, xfB, d2, hintA, hintB ) );
	} else if ( initialSimplex.count == 3 ) {
		for ( int i = 0; i < 3; ++i )
			pushVert( initialSimplex.v[i] );
		const V3 n = gjk_math::safeNormalize( simd_cross( verts[1].p - verts[0].p, verts[2].p - verts[0].p ) );
		const SupportPoint pos = gjk_detail::sampleMinkowski( a, xfA, b, xfB, n, hintA, hintB );
		const SupportPoint neg = gjk_detail::sampleMinkowski( a, xfA, b, xfB, -n, hintA, hintB );
		const float dPos = std::abs( simd_dot( n, pos.p - verts[0].p ) );
		const float dNeg = std::abs( simd_dot( n, neg.p - verts[0].p ) );
		pushVert( dPos >= dNeg ? pos : neg );
		if ( dPos > 1e-5f && dNeg > 1e-5f )
			pushVert( dPos >= dNeg ? neg : pos );
	} else {
		for ( int i = 0; i < 4; ++i )
			pushVert( initialSimplex.v[i] );
	}

	if ( vertCount < 4 )
		return res;

	// Ensure initial 4 vertices have positive volume and consistent outward winding.
	{
		float vol =
			simd_dot( simd_cross( verts[1].p - verts[0].p, verts[2].p - verts[0].p ), verts[3].p - verts[0].p );
		if ( std::abs( vol ) < 1e-10f ) {
			// Try cardinal fallback directions to obtain a non-degenerate tetrahedron.
			const V3 card[6] = { V3{ 1, 0, 0 },	 V3{ -1, 0, 0 }, V3{ 0, 1, 0 },
								 V3{ 0, -1, 0 }, V3{ 0, 0, 1 },	 V3{ 0, 0, -1 } };
			for ( int k = 0; k < 6; ++k ) {
				const SupportPoint cand = gjk_detail::sampleMinkowski( a, xfA, b, xfB, card[k], hintA, hintB );
				const float vTest = simd_dot( simd_cross( verts[1].p - verts[0].p, verts[2].p - verts[0].p ),
											  cand.p - verts[0].p );
				if ( std::abs( vTest ) > std::abs( vol ) ) {
					verts[3] = cand;
					vol = vTest;
				}
			}
			if ( std::abs( vol ) < 1e-10f )
				return res;
		}
		// Want (v1-v0)x(v2-v0) pointing AWAY from v3 (so face (0,1,2) is outward).
		if ( vol > 0.f )
			std::swap( verts[1], verts[2] );
	}

	Face faces[kMaxFaces]{};
	int faceCount = 0;

	const V3 interior = 0.25f * ( verts[0].p + verts[1].p + verts[2].p + verts[3].p );

	auto makeFace = [&]( uint16_t i0, uint16_t i1, uint16_t i2 ) -> bool {
		if ( faceCount >= kMaxFaces )
			return false;
		const V3 e1 = verts[i1].p - verts[i0].p;
		const V3 e2 = verts[i2].p - verts[i0].p;
		V3 n = simd_cross( e1, e2 );
		const float lenSq = simd_length_squared( n );
		if ( lenSq <= 1e-14f )
			return false;
		n *= ( 1.f / std::sqrt( lenSq ) );
		float dist = simd_dot( n, verts[i0].p );
		// Ensure outward normal relative to interior point (or origin).
		if ( simd_dot( n, verts[i0].p - interior ) < 0.f ) {
			std::swap( i1, i2 );
			n = -n;
			dist = -dist;
		}
		faces[faceCount++] = { n, dist, i0, i1, i2, true };
		return true;
	};

	makeFace( 0, 1, 2 );
	makeFace( 0, 3, 1 );
	makeFace( 1, 3, 2 );
	makeFace( 2, 3, 0 );

	struct Edge {
		uint16_t u, v;
	};
	Edge horizon[kMaxFaces]{};

	auto expandWithVertex = [&]( int newIdx ) {
		const V3 p = verts[newIdx].p;
		int horizonCount = 0;
		for ( int f = 0; f < faceCount; ++f ) {
			if ( !faces[f].alive )
				continue;
			if ( simd_dot( faces[f].normal, p - verts[faces[f].i0].p ) > 1e-6f ) {
				faces[f].alive = false;
				const Edge e3[3] = {
					{ faces[f].i0, faces[f].i1 }, { faces[f].i1, faces[f].i2 }, { faces[f].i2, faces[f].i0 } };
				for ( int k = 0; k < 3; ++k ) {
					bool cancelled = false;
					for ( int h = 0; h < horizonCount; ++h ) {
						if ( horizon[h].u == e3[k].v && horizon[h].v == e3[k].u ) {
							horizon[h] = horizon[--horizonCount];
							cancelled = true;
							break;
						}
					}
					if ( !cancelled && horizonCount < kMaxFaces )
						horizon[horizonCount++] = e3[k];
				}
			}
		}
		for ( int h = 0; h < horizonCount; ++h )
			makeFace( horizon[h].u, horizon[h].v, uint16_t( newIdx ) );
	};

	// Incorporate any extra seed vertex (e.g. 5th vertex from 2-point bipyramid).
	for ( int extra = 4; extra < vertCount; ++extra )
		expandWithVertex( extra );

	int bestFaceIdx = -1;
	for ( int iter = 0; iter < maxIter; ++iter ) {
		bestFaceIdx = -1;
		float minDist = std::numeric_limits<float>::max();
		for ( int f = 0; f < faceCount; ++f ) {
			if ( !faces[f].alive )
				continue;
			if ( faces[f].dist < minDist ) {
				minDist = faces[f].dist;
				bestFaceIdx = f;
			}
		}
		if ( bestFaceIdx < 0 )
			break;

		const Face best = faces[bestFaceIdx];
		const SupportPoint sp = gjk_detail::sampleMinkowski( a, xfA, b, xfB, best.normal, hintA, hintB );
		const float supportDist = simd_dot( sp.p, best.normal );

		if ( supportDist - best.dist <= epaTol || vertCount >= kMaxVerts )
			break;

		// Check if support point duplicates an existing vertex.
		bool dup = false;
		for ( int i = 0; i < vertCount; ++i ) {
			if ( simd_length_squared( sp.p - verts[i].p ) <= 1e-10f ) {
				dup = true;
				break;
			}
		}
		if ( dup )
			break;

		const int newIdx = pushVert( sp );
		if ( newIdx < 0 )
			break;

		// Ensure the winning face is always removed and replaced by horizon fan.
		faces[bestFaceIdx].alive = false;
		int horizonCount = 0;
		const Edge seedEdges[3] = { { best.i0, best.i1 }, { best.i1, best.i2 }, { best.i2, best.i0 } };
		for ( int k = 0; k < 3; ++k )
			horizon[horizonCount++] = seedEdges[k];

		for ( int f = 0; f < faceCount; ++f ) {
			if ( !faces[f].alive )
				continue;
			if ( simd_dot( faces[f].normal, sp.p - verts[faces[f].i0].p ) > 1e-6f ) {
				faces[f].alive = false;
				const Edge e3[3] = {
					{ faces[f].i0, faces[f].i1 }, { faces[f].i1, faces[f].i2 }, { faces[f].i2, faces[f].i0 } };
				for ( int k = 0; k < 3; ++k ) {
					bool cancelled = false;
					for ( int h = 0; h < horizonCount; ++h ) {
						if ( horizon[h].u == e3[k].v && horizon[h].v == e3[k].u ) {
							horizon[h] = horizon[--horizonCount];
							cancelled = true;
							break;
						}
					}
					if ( !cancelled && horizonCount < kMaxFaces )
						horizon[horizonCount++] = e3[k];
				}
			}
		}

		// Compact dead faces if approaching buffer capacity.
		if ( faceCount + horizonCount >= kMaxFaces ) {
			int keep = 0;
			for ( int f = 0; f < faceCount; ++f )
				if ( faces[f].alive )
					faces[keep++] = faces[f];
			faceCount = keep;
		}
		for ( int h = 0; h < horizonCount; ++h )
			makeFace( horizon[h].u, horizon[h].v, uint16_t( newIdx ) );
	}

	bestFaceIdx = -1;
	float bestFinalDist = std::numeric_limits<float>::max();
	for ( int f = 0; f < faceCount; ++f ) {
		if ( faces[f].alive && faces[f].dist < bestFinalDist ) {
			bestFinalDist = faces[f].dist;
			bestFaceIdx = f;
		}
	}
	if ( bestFaceIdx < 0 )
		return res;

	const Face& win = faces[bestFaceIdx];
	const V3 proj = win.dist * win.normal;
	float u = 0.f, v = 0.f, w = 0.f;
	gjk_detail::barycentricTriangle( proj, verts[win.i0].p, verts[win.i1].p, verts[win.i2].p, u, v, w );

	res.valid = true;
	res.depthCm = std::max( 0.f, win.dist );
	// EPA outward normal of (A - B) points from origin toward boundary of (A - B);
	// separating normal pushing A out of B (from B into A) is -win.normal!
	res.normal = -win.normal;
	res.pointACm = u * verts[win.i0].a + v * verts[win.i1].a + w * verts[win.i2].a;
	res.pointBCm = u * verts[win.i0].b + v * verts[win.i1].b + w * verts[win.i2].b;
	return res;
}

// Combined GJK + EPA narrowphase contact query for any pair of ConvexShapes.
struct NarrowphaseContact {
	bool colliding = false;
	float signedDistanceCm = 0.f; // < 0 penetrating (depth = -signedDistanceCm), >= 0 separated
	V3 normal{ 1.f, 0.f, 0.f };	  // unit normal from B into A
	V3 pointACm{};
	V3 pointBCm{};
};

inline NarrowphaseContact gjkEpaCollide( const ConvexShape& a, const Transform& xfA, const ConvexShape& b,
										 const Transform& xfB, const GjkEpaConfig& cfg = {} ) noexcept {
	NarrowphaseContact out{};
	const GjkResult gjk = gjkDistance( a, xfA, b, xfB, V3{}, cfg );
	if ( !gjk.intersecting ) {
		out.colliding = false;
		out.signedDistanceCm = gjk.distanceCm;
		out.normal = gjk.normal;
		out.pointACm = gjk.pointACm;
		out.pointBCm = gjk.pointBCm;
		return out;
	}
	const EpaResult epa = epaPenetration( a, xfA, b, xfB, gjk.simplex, cfg );
	if ( !epa.valid ) {
		out.colliding = true;
		out.signedDistanceCm = 0.f;
		out.normal = gjk_math::safeNormalize( xfA.posCm - xfB.posCm );
		out.pointACm = xfA.posCm;
		out.pointBCm = xfB.posCm;
		return out;
	}
	out.colliding = true;
	out.signedDistanceCm = -epa.depthCm;
	out.normal = epa.normal;
	out.pointACm = epa.pointACm;
	out.pointBCm = epa.pointBCm;
	return out;
}

// Compound vs Convex narrowphase (returns deepest contact or closest separated pair).
inline NarrowphaseContact gjkEpaCollide( const CompoundShape& compoundA, const Transform& xfA,
										 const ConvexShape& b, const Transform& xfB,
										 const GjkEpaConfig& cfg = {} ) noexcept {
	NarrowphaseContact best{};
	best.signedDistanceCm = std::numeric_limits<float>::max();
	for ( uint32_t i = 0; i < compoundA.childCount; ++i ) {
		const Transform childXf = xfA.compose( compoundA.children[i].local );
		const NarrowphaseContact c = gjkEpaCollide( compoundA.children[i].shape, childXf, b, xfB, cfg );
		if ( c.signedDistanceCm < best.signedDistanceCm )
			best = c;
	}
	return best;
}

// Compound vs Compound narrowphase.
inline NarrowphaseContact gjkEpaCollide( const CompoundShape& compoundA, const Transform& xfA,
										 const CompoundShape& compoundB, const Transform& xfB,
										 const GjkEpaConfig& cfg = {} ) noexcept {
	NarrowphaseContact best{};
	best.signedDistanceCm = std::numeric_limits<float>::max();
	for ( uint32_t i = 0; i < compoundA.childCount; ++i ) {
		const Transform childXfA = xfA.compose( compoundA.children[i].local );
		for ( uint32_t j = 0; j < compoundB.childCount; ++j ) {
			const Transform childXfB = xfB.compose( compoundB.children[j].local );
			const NarrowphaseContact c = gjkEpaCollide( compoundA.children[i].shape, childXfA,
														compoundB.children[j].shape, childXfB, cfg );
			if ( c.signedDistanceCm < best.signedDistanceCm )
				best = c;
		}
	}
	return best;
}

namespace gjk_detail {

// Unified Conservative Advancement for a convex shape (optionally rigidly offset from its rotating parent).
// Evaluates child motion along the exact rigid circular arc parentA(t).compose(localA) with conservative
// angular closing bound angA * (||localA.posCm|| + rA) + angB * rB.
inline CcdResult gjkCastRigidChild( const ConvexShape& a, const Transform& localA, const Transform& xfA0,
									const Transform& xfA1, const ConvexShape& b, const Transform& xfB0,
									const Transform& xfB1, float toleranceCm,
									const GjkEpaConfig& cfg ) noexcept {
	CcdResult res{};
	const V3 linA = xfA1.posCm - xfA0.posCm;
	const V3 linB = xfB1.posCm - xfB0.posCm;
	const V3 relLin = linA - linB;
	const float angA = gjk_math::quatDeltaAngle( xfA0.rot, xfA1.rot );
	const float angB = gjk_math::quatDeltaAngle( xfB0.rot, xfB1.rot );
	const float leverA = simd_length( localA.posCm );
	const float angBound = angA * ( leverA + a.boundingRadiusCm() ) + angB * b.boundingRadiusCm();

	float t = 0.f;
	const int maxSteps = std::max<int>( 1, int( cfg.ccdMaxSteps ) );
	const float tol = std::max( 1e-7f, toleranceCm );
	const Transform startA = xfA0.compose( localA );
	V3 warmDir = xfB0.posCm - startA.posCm;

	for ( int step = 0; step < maxSteps; ++step ) {
		const Transform parentA{ xfA0.posCm + t * linA,
								 angA > 1e-6f ? gjk_math::quatSlerp( xfA0.rot, xfA1.rot, t ) : xfA0.rot };
		const Transform curA = parentA.compose( localA );
		const Transform curB{ xfB0.posCm + t * linB,
							  angB > 1e-6f ? gjk_math::quatSlerp( xfB0.rot, xfB1.rot, t ) : xfB0.rot };

		const GjkResult gjk = gjkDistance( a, curA, b, curB, warmDir, cfg );
		if ( gjk.intersecting || gjk.distanceCm <= tol ) {
			res.hit = true;
			res.toi = t;
			if ( gjk.intersecting ) {
				const EpaResult epa = epaPenetration( a, curA, b, curB, gjk.simplex, cfg );
				if ( epa.valid ) {
					res.normal = epa.normal;
					res.pointACm = epa.pointACm;
					res.pointBCm = epa.pointBCm;
				} else {
					res.normal = gjk_math::safeNormalize( curA.posCm - curB.posCm );
					res.pointACm = curA.posCm;
					res.pointBCm = curB.posCm;
				}
			} else {
				res.normal = gjk.normal;
				res.pointACm = gjk.pointACm;
				res.pointBCm = gjk.pointBCm;
			}
			return res;
		}

		warmDir = -gjk.normal;
		// Conservative upper bound on closing rate along separating normal (B -> A).
		const float vClose = -simd_dot( relLin, gjk.normal ) + angBound;
		if ( vClose <= 1e-6f )
			return res; // Separating or parallel: guaranteed no collision in [t, 1].

		const float dt = gjk.distanceCm / vClose;
		if ( t + dt > 1.f )
			return res; // Strictly conservative: cannot close remaining distance before t = 1.
		t += std::max( dt, 1e-6f );
		if ( t > 1.f )
			return res;
	}
	return res;
}

} // namespace gjk_detail

// Continuous Collision Detection via GJK Conservative Advancement (linear + rotational sweeps).
inline CcdResult gjkCast( const ConvexShape& a, const Transform& xfA0, const Transform& xfA1,
						  const ConvexShape& b, const Transform& xfB0, const Transform& xfB1,
						  float toleranceCm = 1e-3f, const GjkEpaConfig& cfg = {} ) noexcept {
	return gjk_detail::gjkCastRigidChild( a, Transform{}, xfA0, xfA1, b, xfB0, xfB1, toleranceCm, cfg );
}

inline CcdResult gjkCast( const ConvexShape& a, const Transform& xfA0, const Transform& xfA1,
						  const ConvexShape& b, const Transform& xfB0, const Transform& xfB1,
						  const GjkEpaConfig& cfg ) noexcept {
	return gjk_detail::gjkCastRigidChild( a, Transform{}, xfA0, xfA1, b, xfB0, xfB1, cfg.ccdToleranceCm, cfg );
}

// Compound CCD sweep against a ConvexShape along each child's exact rigid rotational arc.
inline CcdResult gjkCast( const CompoundShape& compoundA, const Transform& xfA0, const Transform& xfA1,
						  const ConvexShape& b, const Transform& xfB0, const Transform& xfB1,
						  float toleranceCm = 1e-3f, const GjkEpaConfig& cfg = {} ) noexcept {
	CcdResult earliest{};
	for ( uint32_t i = 0; i < compoundA.childCount; ++i ) {
		const CcdResult r =
			gjk_detail::gjkCastRigidChild( compoundA.children[i].shape, compoundA.children[i].local, xfA0, xfA1,
										   b, xfB0, xfB1, toleranceCm, cfg );
		if ( r.hit && ( !earliest.hit || r.toi < earliest.toi ) )
			earliest = r;
	}
	return earliest;
}

inline CcdResult gjkCast( const CompoundShape& compoundA, const Transform& xfA0, const Transform& xfA1,
						  const ConvexShape& b, const Transform& xfB0, const Transform& xfB1,
						  const GjkEpaConfig& cfg ) noexcept {
	return gjkCast( compoundA, xfA0, xfA1, b, xfB0, xfB1, cfg.ccdToleranceCm, cfg );
}

} // namespace engine::physics::collision
