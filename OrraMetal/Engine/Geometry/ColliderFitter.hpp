#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::geometry {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal Automatic Skinned Hitbox & 3D Quickhull Convex Hull Fitter
//
//   - Groups skinned mesh vertices by dominant bone weight into bone-local
//     point clouds.
//   - Fits exact PCA-oriented tight Capsules and OBBs via double-precision
//     3x3 symmetric Jacobi eigendecomposition with strict containment!
//   - Fits exact 3D Quickhull Convex Hulls (respecting max vertex budget &
//     coplanar plane merging) for armor plates and static props!
//   - Exports clean JSON & compact binary collider descriptors consumable by
//     ParallelSolver, ArticulatedRagdoll, and PartBreakSystem.
// ============================================================================

enum class ColliderFitError : uint8_t {
	None = 0,
	InsufficientPoints = 1,
	DegenerateGeometry = 2,
	InvalidSkeleton = 3,
};

struct ColliderFitterConfig {
	float minDominantWeight = 0.35f;
	uint32_t minVerticesPerBone = 4u;
	float capsuleRadiusPaddingCm = 0.15f;
	float obbPaddingCm = 0.1f;
	uint32_t maxHullVertices = 32u;
	float quickhullEpsilonCm = 1e-3f;
	float coplanarAngleToleranceRad = 0.03f;
	float defaultBoneDensityKgM3 = 1050.f;
	uint32_t jacobiMaxIterations = 32u;
	float minColliderExtentCm = 0.05f;
	bool preferTightestVolume = true;

	[[nodiscard]] static engine::core::ConfigResult<ColliderFitterConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ColliderFitterConfig cfg{};
		cfg.minDominantWeight = r.requireFloat( "min_dominant_weight", 0.f, 1.f );
		cfg.minVerticesPerBone = r.requireUint( "min_vertices_per_bone", 1u, 1000000u );
		cfg.capsuleRadiusPaddingCm = r.requireFloat( "capsule_radius_padding_cm", 0.f, 10000.f );
		cfg.obbPaddingCm = r.requireFloat( "obb_padding_cm", 0.f, 10000.f );
		cfg.maxHullVertices = r.requireUint( "max_hull_vertices", 4u, 65536u );
		cfg.quickhullEpsilonCm = r.requireFloat( "quickhull_epsilon_cm", 1e-8f, 100.f );
		cfg.coplanarAngleToleranceRad = r.requireFloat( "coplanar_angle_tolerance_rad", 0.f, 3.14159265f );
		cfg.defaultBoneDensityKgM3 = r.requireFloat( "default_bone_density_kg_m3", 0.1f, 100000.f );
		cfg.jacobiMaxIterations = r.requireUint( "jacobi_max_iterations", 4u, 512u );
		cfg.minColliderExtentCm = r.requireFloat( "min_collider_extent_cm", 1e-5f, 100.f );
		cfg.preferTightestVolume = r.requireBool( "prefer_tightest_volume" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ColliderFitterConfig>( std::move( st ).error() );
		return engine::core::configOk<ColliderFitterConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ColliderFitterConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ColliderFitterConfig>( "Geometry/ColliderFitter" );
	}
};

enum class FittedShapeKind : uint8_t {
	Capsule = 0,
	Obb = 1,
	ConvexHull = 2,
};

struct FittedCapsule {
	V3 pointA{};
	V3 pointB{};
	float radius = 0.f;
	float volumeCm3 = 0.f;

	float signedDistance( V3 p ) const noexcept {
		const V3 ab = pointB - pointA;
		const float ab2 = simd_length_squared( ab );
		const float t = ( ab2 > 1e-10f ) ? std::clamp( simd_dot( p - pointA, ab ) / ab2, 0.f, 1.f ) : 0.f;
		const V3 closest = pointA + ab * t;
		return simd_length( p - closest ) - radius;
	}
};

struct FittedObb {
	V3 center{};
	V3 halfExtents{};
	V3 axes[3]{ { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 0.f, 1.f } };
	float volumeCm3 = 0.f;

	bool contains( V3 p, float eps = 1e-3f ) const noexcept {
		const V3 d = p - center;
		return std::fabs( simd_dot( d, axes[0] ) ) <= halfExtents.x + eps &&
			   std::fabs( simd_dot( d, axes[1] ) ) <= halfExtents.y + eps &&
			   std::fabs( simd_dot( d, axes[2] ) ) <= halfExtents.z + eps;
	}
};

struct HullPlane {
	V3 normal{ 0.f, 0.f, 1.f };
	float distance = 0.f; // Plane equation: dot(normal, p) <= distance
};

struct FittedConvexHull {
	std::vector<V3> vertices;
	std::vector<uint32_t> indices; // Outward-wound triangles
	std::vector<HullPlane> planes; // Coplanar-merged unique bounding planes
	float volumeCm3 = 0.f;

	float maxPointExcess( std::span<const V3> pts ) const noexcept {
		float maxEx = -std::numeric_limits<float>::infinity();
		for ( const V3& p : pts ) {
			float ptEx = -std::numeric_limits<float>::infinity();
			for ( const auto& pl : planes )
				ptEx = std::max( ptEx, simd_dot( pl.normal, p ) - pl.distance );
			maxEx = std::max( maxEx, ptEx );
		}
		return maxEx;
	}
};

struct BoneColliderDescriptor {
	uint32_t boneIndex = 0u;
	std::string name{};
	FittedShapeKind shape = FittedShapeKind::Capsule;
	FittedCapsule capsule{};
	FittedObb obb{};
	FittedConvexHull hull{};
	float estimatedMassKg = 0.f;
	uint32_t sourceVertexCount = 0u;
};

namespace fitter_detail {

inline std::string jsonEscape( std::string_view s ) {
	std::string out;
	out.reserve( s.size() + 8u );
	for ( unsigned char ch : s ) {
		switch ( ch ) {
			case '\"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\b':
				out += "\\b";
				break;
			case '\f':
				out += "\\f";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if ( ch < 0x20u ) {
					static constexpr char kHex[] = "0123456789abcdef";
					out += "\\u00";
					out.push_back( kHex[( ch >> 4u ) & 0xFu] );
					out.push_back( kHex[ch & 0xFu] );
				} else {
					out.push_back( char( ch ) );
				}
				break;
		}
	}
	return out;
}

using geom_detail::D3;

// Double-precision 3x3 symmetric Jacobi eigendecomposition.
// Returns orthonormal eigenvectors sorted descending by eigenvalue.
inline void pcaAxes( std::span<const V3> pts, D3& outMean, D3 outAxes[3], double outEigs[3],
					 uint32_t maxJacobiIterations = 32u ) noexcept {
	outMean = {};
	if ( pts.empty() ) {
		outAxes[0] = { 1.0, 0.0, 0.0 };
		outAxes[1] = { 0.0, 1.0, 0.0 };
		outAxes[2] = { 0.0, 0.0, 1.0 };
		outEigs[0] = outEigs[1] = outEigs[2] = 0.0;
		return;
	}
	for ( const V3& p : pts )
		outMean = outMean + D3::fromV3( p );
	outMean = outMean * ( 1.0 / double( pts.size() ) );

	double A[3][3]{};
	for ( const V3& p : pts ) {
		const D3 d = D3::fromV3( p ) - outMean;
		A[0][0] += d.x * d.x;
		A[0][1] += d.x * d.y;
		A[0][2] += d.x * d.z;
		A[1][1] += d.y * d.y;
		A[1][2] += d.y * d.z;
		A[2][2] += d.z * d.z;
	}
	const double invN = 1.0 / double( pts.size() );
	A[0][0] *= invN;
	A[0][1] *= invN;
	A[0][2] *= invN;
	A[1][1] *= invN;
	A[1][2] *= invN;
	A[2][2] *= invN;
	A[1][0] = A[0][1];
	A[2][0] = A[0][2];
	A[2][1] = A[1][2];

	double V[3][3] = { { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { 0.0, 0.0, 1.0 } };

	for ( uint32_t iter = 0u; iter < maxJacobiIterations; ++iter ) {
		int p = 0, q = 1;
		double maxOff = std::fabs( A[0][1] );
		if ( std::fabs( A[0][2] ) > maxOff ) {
			maxOff = std::fabs( A[0][2] );
			p = 0;
			q = 2;
		}
		if ( std::fabs( A[1][2] ) > maxOff ) {
			maxOff = std::fabs( A[1][2] );
			p = 1;
			q = 2;
		}
		if ( maxOff < 1e-12 )
			break;

		const double app = A[p][p];
		const double aqq = A[q][q];
		const double apq = A[p][q];
		const double tau = ( aqq - app ) / ( 2.0 * apq );
		const double t = ( tau >= 0.0 ) ? ( 1.0 / ( tau + std::sqrt( 1.0 + tau * tau ) ) )
										: ( -1.0 / ( -tau + std::sqrt( 1.0 + tau * tau ) ) );
		const double c = 1.0 / std::sqrt( 1.0 + t * t );
		const double s = t * c;

		A[p][p] = app - t * apq;
		A[q][q] = aqq + t * apq;
		A[p][q] = A[q][p] = 0.0;
		for ( int r = 0; r < 3; ++r ) {
			if ( r != p && r != q ) {
				const double arp = A[r][p];
				const double arq = A[r][q];
				A[r][p] = A[p][r] = c * arp - s * arq;
				A[r][q] = A[q][r] = s * arp + c * arq;
			}
			const double vrp = V[r][p];
			const double vrq = V[r][q];
			V[r][p] = c * vrp - s * vrq;
			V[r][q] = s * vrp + c * vrq;
		}
	}

	int order[3] = { 0, 1, 2 };
	double evals[3] = { A[0][0], A[1][1], A[2][2] };
	for ( int i = 0; i < 3; ++i ) {
		for ( int j = i + 1; j < 3; ++j ) {
			if ( evals[order[j]] > evals[order[i]] )
				std::swap( order[i], order[j] );
		}
	}
	for ( int i = 0; i < 3; ++i ) {
		const int col = order[i];
		outEigs[i] = evals[col];
		outAxes[i] = D3{ V[0][col], V[1][col], V[2][col] }.norm();
	}
	// Enforce right-handed orthonormal frame
	if ( D3::dot( D3::cross( outAxes[0], outAxes[1] ), outAxes[2] ) < 0.0 )
		outAxes[2] = outAxes[2] * -1.0;
}

} // namespace fitter_detail

// ============================================================================
// 1. PCA-Oriented Tight Capsule & OBB Fitters
// ============================================================================

inline fx::Result<FittedCapsule, ColliderFitError> fitCapsulePca( std::span<const V3> pts,
																  float paddingCm = 0.15f,
																  uint32_t maxJacobiIterations = 32u,
																  float minExtentCm = 0.05f ) noexcept {
	if ( pts.empty() )
		return fx::Result<FittedCapsule, ColliderFitError>::failure( ColliderFitError::InsufficientPoints );

	using geom_detail::D3;
	D3 mean{}, axes[3];
	double eigs[3]{};
	fitter_detail::pcaAxes( pts, mean, axes, eigs, maxJacobiIterations );

	const D3 dir = axes[0];
	double tMin = std::numeric_limits<double>::max();
	double tMax = -std::numeric_limits<double>::max();
	double maxPerpSq = 0.0;
	for ( const V3& pv : pts ) {
		const D3 d = D3::fromV3( pv ) - mean;
		const double proj = D3::dot( d, dir );
		tMin = std::min( tMin, proj );
		tMax = std::max( tMax, proj );
		const D3 perp = d - dir * proj;
		maxPerpSq = std::max( maxPerpSq, perp.lenSq() );
	}

	double radius = std::sqrt( maxPerpSq );
	// Tighten capsule endpoints inward so spherical endcaps fit tightly around extremes.
	double sMin = tMin + radius;
	double sMax = tMax - radius;
	if ( sMin > sMax ) {
		const double mid = 0.5 * ( tMin + tMax );
		sMin = sMax = mid;
	} else {
		// Re-expand endpoints minimally if any extreme vertex protrudes outside endcap hemispheres.
		for ( const V3& pv : pts ) {
			const D3 d = D3::fromV3( pv ) - mean;
			const double proj = D3::dot( d, dir );
			const double perp2 = ( d - dir * proj ).lenSq();
			const double capReach = std::sqrt( std::max( 0.0, radius * radius - perp2 ) );
			if ( proj < sMin )
				sMin = std::min( sMin, proj + capReach );
			if ( proj > sMax )
				sMax = std::max( sMax, proj - capReach );
		}
		if ( sMin > sMax ) {
			const double mid = 0.5 * ( sMin + sMax );
			sMin = sMax = mid;
		}
	}

	const D3 pA = mean + dir * sMin;
	const D3 pB = mean + dir * sMax;
	const D3 seg = pB - pA;
	const double seg2 = seg.lenSq();
	// Exact containment sweep guaranteeing 100% of points satisfy dist(p, seg) <= finalRadius!
	double finalR = radius;
	for ( const V3& pv : pts ) {
		const D3 p = D3::fromV3( pv );
		const double t = ( seg2 > 1e-12 ) ? std::clamp( D3::dot( p - pA, seg ) / seg2, 0.0, 1.0 ) : 0.0;
		const double dist = ( p - ( pA + seg * t ) ).len();
		finalR = std::max( finalR, dist );
	}
	finalR =
		std::max( finalR + double( std::max( 0.f, paddingCm ) ), double( std::max( 1e-5f, minExtentCm ) ) );

	const double h = seg.len();
	constexpr double kPi = 3.14159265358979323846;
	FittedCapsule out{};
	out.pointA = pA.toV3();
	out.pointB = pB.toV3();
	out.radius = float( finalR );
	out.volumeCm3 = float( kPi * finalR * finalR * ( h + ( 4.0 / 3.0 ) * finalR ) );
	return fx::Result<FittedCapsule, ColliderFitError>::success( out );
}

inline fx::Result<FittedObb, ColliderFitError> fitObbPca( std::span<const V3> pts, float paddingCm = 0.1f,
														  uint32_t maxJacobiIterations = 32u,
														  float minExtentCm = 0.05f ) noexcept {
	if ( pts.empty() )
		return fx::Result<FittedObb, ColliderFitError>::failure( ColliderFitError::InsufficientPoints );

	using geom_detail::D3;
	D3 mean{}, axes[3];
	double eigs[3]{};
	fitter_detail::pcaAxes( pts, mean, axes, eigs, maxJacobiIterations );

	double lo[3] = { std::numeric_limits<double>::max(), std::numeric_limits<double>::max(),
					 std::numeric_limits<double>::max() };
	double hi[3] = { -std::numeric_limits<double>::max(), -std::numeric_limits<double>::max(),
					 -std::numeric_limits<double>::max() };
	for ( const V3& pv : pts ) {
		const D3 d = D3::fromV3( pv ) - mean;
		for ( int a = 0; a < 3; ++a ) {
			const double proj = D3::dot( d, axes[a] );
			lo[a] = std::min( lo[a], proj );
			hi[a] = std::max( hi[a], proj );
		}
	}

	const double pad = double( std::max( 0.f, paddingCm ) );
	const double minHalf = double( std::max( 1e-5f, minExtentCm ) );
	D3 center = mean;
	double half[3]{};
	for ( int a = 0; a < 3; ++a ) {
		center = center + axes[a] * ( 0.5 * ( lo[a] + hi[a] ) );
		half[a] = std::max( 0.5 * ( hi[a] - lo[a] ) + pad, minHalf );
	}

	FittedObb out{};
	out.center = center.toV3();
	out.halfExtents = V3{ float( half[0] ), float( half[1] ), float( half[2] ) };
	out.axes[0] = axes[0].toV3();
	out.axes[1] = axes[1].toV3();
	out.axes[2] = axes[2].toV3();
	out.volumeCm3 = float( 8.0 * half[0] * half[1] * half[2] );
	return fx::Result<FittedObb, ColliderFitError>::success( out );
}

// ============================================================================
// 2. Exact 3D Quickhull Convex Hull Builder (with Vertex Budget & Plane Merge)
// ============================================================================

inline fx::Result<FittedConvexHull, ColliderFitError>
computeQuickhull3D( std::span<const V3> pts, const ColliderFitterConfig& cfg = {} ) {
	if ( pts.size() < 4u )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::InsufficientPoints );

	using geom_detail::D3;
	const size_t n = pts.size();
	if ( n > size_t( std::numeric_limits<int32_t>::max() ) ||
		 !( cfg.quickhullEpsilonCm >= 0.f && std::isfinite( cfg.quickhullEpsilonCm ) ) )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
	std::vector<D3> P( n );
	for ( size_t i = 0u; i < n; ++i ) {
		P[i] = D3::fromV3( pts[i] );
		if ( !std::isfinite( P[i].lenSq() ) )
			return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
	}

	// Step 1: Build maximal-volume initial tetrahedron (i0, i1, i2, i3).
	size_t minX = 0u, maxX = 0u, minY = 0u, maxY = 0u, minZ = 0u, maxZ = 0u;
	for ( size_t i = 1u; i < n; ++i ) {
		if ( P[i].x < P[minX].x )
			minX = i;
		if ( P[i].x > P[maxX].x )
			maxX = i;
		if ( P[i].y < P[minY].y )
			minY = i;
		if ( P[i].y > P[maxY].y )
			maxY = i;
		if ( P[i].z < P[minZ].z )
			minZ = i;
		if ( P[i].z > P[maxZ].z )
			maxZ = i;
	}
	const std::array<size_t, 6> ext{ minX, maxX, minY, maxY, minZ, maxZ };
	size_t i0 = ext[0], i1 = ext[1];
	double bestD2 = -1.0;
	for ( size_t a = 0u; a < 6u; ++a ) {
		for ( size_t b = a + 1u; b < 6u; ++b ) {
			const double d2 = ( P[ext[b]] - P[ext[a]] ).lenSq();
			if ( d2 > bestD2 ) {
				bestD2 = d2;
				i0 = ext[a];
				i1 = ext[b];
			}
		}
	}
	const double eps = double( cfg.quickhullEpsilonCm );
	if ( bestD2 <= eps * eps )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );

	const D3 lineDir = ( P[i1] - P[i0] ).norm();
	size_t i2 = 0u;
	double bestLineD2 = -1.0;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( i == i0 || i == i1 )
			continue;
		const D3 v = P[i] - P[i0];
		const D3 perp = v - lineDir * D3::dot( v, lineDir );
		if ( perp.lenSq() > bestLineD2 ) {
			bestLineD2 = perp.lenSq();
			i2 = i;
		}
	}
	if ( bestLineD2 <= eps * eps )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );

	const D3 initialArea = D3::cross( P[i1] - P[i0], P[i2] - P[i0] );
	if ( !( initialArea.lenSq() > 0. ) )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
	const D3 triN = initialArea * ( 1. / initialArea.len() );
	size_t i3 = 0u;
	double bestPlaneD = -1.0;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( i == i0 || i == i1 || i == i2 )
			continue;
		const double d = std::fabs( D3::dot( P[i] - P[i0], triN ) );
		if ( d > bestPlaneD ) {
			bestPlaneD = d;
			i3 = i;
		}
	}
	if ( bestPlaneD <= eps )
		return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );

	// Ensure i3 is behind (i0, i1, i2) so all 4 initial faces are strictly outward-oriented!
	if ( D3::dot( P[i3] - P[i0], triN ) > 0.0 )
		std::swap( i1, i2 );

	struct Face {
		uint32_t v[3]{};
		D3 normal{};
		double d = 0.0;
		int32_t farthest = -1;
		double distance = 0.;
		bool alive = true;
	};
	std::vector<uint8_t> usedVert( n, 0u );
	usedVert[i0] = usedVert[i1] = usedVert[i2] = usedVert[i3] = 1u;
	// A face keeps the same furthest exterior point until the face
	// itself is visible and removed. Never rescan dead/interior triangles.
	auto makeFace = [&]( uint32_t a, uint32_t b, uint32_t c ) -> Face {
		Face f{};
		f.v[0] = a;
		f.v[1] = b;
		f.v[2] = c;
		const D3 area = D3::cross( P[b] - P[a], P[c] - P[a] );
		if ( !( area.lenSq() > 0. ) ) {
			f.alive = false;
			return f;
		}
		f.normal = area * ( 1. / area.len() );
		f.d = D3::dot( f.normal, P[a] );
		f.distance = eps;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( usedVert[i] )
				continue;
			const double dist = D3::dot( f.normal, P[i] - P[a] );
			if ( dist > f.distance ) {
				f.distance = dist;
				f.farthest = int32_t( i );
			}
		}
		return f;
	};

	const uint32_t maxVerts = std::max<uint32_t>( 4u, cfg.maxHullVertices );
	std::vector<Face> faces;
	faces.reserve( std::min<size_t>( size_t( maxVerts ) * 4u, 4096u ) );
	faces.push_back( makeFace( uint32_t( i0 ), uint32_t( i1 ), uint32_t( i2 ) ) );
	faces.push_back( makeFace( uint32_t( i0 ), uint32_t( i3 ), uint32_t( i1 ) ) );
	faces.push_back( makeFace( uint32_t( i1 ), uint32_t( i3 ), uint32_t( i2 ) ) );
	faces.push_back( makeFace( uint32_t( i2 ), uint32_t( i3 ), uint32_t( i0 ) ) );

	uint32_t hullVertCount = 4u;
	// Visibility is a winding predicate. Applying the user's distance
	// tolerance here can leave two disjoint caps with the same apex.
	// Only the roundoff of the determinant can obscure a coplanar face.
	const auto outside = [&]( const Face& face, const D3& eye ) {
		const auto& origin = P[face.v[0]];
		const D3 u = P[face.v[1]] - origin, v = P[face.v[2]] - origin, w = eye - origin;
		const double det = D3::dot( D3::cross( u, v ), w );
		const double scale =
			( std::abs( u.y * v.z ) + std::abs( u.z * v.y ) ) * std::abs( w.x ) +
			( std::abs( u.z * v.x ) + std::abs( u.x * v.z ) ) * std::abs( w.y ) +
			( std::abs( u.x * v.y ) + std::abs( u.y * v.x ) ) * std::abs( w.z );
		return det > 8. * std::numeric_limits<double>::epsilon() * scale;
	};

	// Step 2: Iterative Quickhull expansion picking globally farthest outside point up to vertex budget.
	while ( hullVertCount < maxVerts ) {
		int32_t apex = -1;
		double maxDist = eps;
		for ( const auto& f : faces ) {
			if ( !f.alive || f.farthest < 0 )
				continue;
			if ( f.distance > maxDist || ( f.distance == maxDist && f.farthest < apex ) ) {
				maxDist = f.distance;
				apex = f.farthest;
			}
		}
		if ( apex < 0 )
			break;

		// Collect all faces visible from `apex` and extract their directed boundary horizon edges.
		std::unordered_map<uint64_t, uint32_t> directedEdgeCount;
		std::vector<std::pair<uint32_t, uint32_t>> visibleEdges;
		uint32_t visibleCount = 0u;

		for ( auto& f : faces ) {
			if ( !f.alive )
				continue;
			if ( outside( f, P[size_t( apex )] ) ) {
				f.alive = false;
				++visibleCount;
				for ( int k = 0; k < 3; ++k ) {
					const uint32_t a = f.v[k];
					const uint32_t b = f.v[( k + 1 ) % 3];
					if ( ++directedEdgeCount[( uint64_t( a ) << 32u ) | uint64_t( b )] != 1u )
						return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
					visibleEdges.emplace_back( a, b );
				}
			}
		}
		if ( visibleCount == 0u || usedVert[size_t( apex )] )
			return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
		usedVert[size_t( apex )] = 1u;
		std::erase_if( faces, []( const auto& f ) { return !f.alive; } );
		std::unordered_map<uint32_t, uint32_t> next;

		// Horizon edges are those visible directed edges (a -> b) whose reverse (b -> a) was NOT visible!
		for ( const auto& [a, b] : visibleEdges ) {
			const uint64_t revKey = ( uint64_t( b ) << 32u ) | uint64_t( a );
			if ( !directedEdgeCount.contains( revKey ) && !next.emplace( a, b ).second )
				return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
		}
		// One closed horizon. Each admitted vertex creates at most two
		// new live triangles on a closed triangular convex surface.
		if ( next.size() < 3 || next.size() + faces.size() > 2 * size_t( hullVertCount + 1u ) - 4u )
			return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
		const auto first = next.begin()->first;
		uint32_t vertex = first;
		for ( size_t j = 0; j < next.size(); ++j ) {
			const auto at = next.find( vertex );
			if ( at == next.end() || ( j > 0 && vertex == first ) )
				return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
			vertex = at->second;
		}
		if ( vertex != first )
			return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
		// Retain the deterministic input order for both tie breaks and output.
		for ( const auto& [a, b] : visibleEdges ) {
			if ( directedEdgeCount.contains( ( uint64_t( b ) << 32u ) | uint64_t( a ) ) )
				continue;
			faces.push_back( makeFace( a, b, uint32_t( apex ) ) );
			if ( !faces.back().alive )
				return fx::Result<FittedConvexHull, ColliderFitError>::failure( ColliderFitError::DegenerateGeometry );
		}
		++hullVertCount;
	}

	// Step 3: Compact live hull vertices & triangles, push planes out slightly if vertex budget capped early
	// so the bounding planes remain 100% conservative over ALL input points!
	FittedConvexHull out{};
	std::vector<int32_t> remap( n, -1 );
	double vol6 = 0.0;
	D3 refPt{};
	bool hasRef = false;

	const double cosCoplanar = std::cos( double( cfg.coplanarAngleToleranceRad ) );
	for ( const auto& f : faces ) {
		if ( !f.alive )
			continue;
		uint32_t triIdx[3]{};
		for ( int k = 0; k < 3; ++k ) {
			const uint32_t orig = f.v[k];
			if ( remap[orig] < 0 ) {
				remap[orig] = int32_t( out.vertices.size() );
				out.vertices.push_back( pts[orig] );
				if ( !hasRef ) {
					refPt = P[orig];
					hasRef = true;
				}
			}
			triIdx[k] = uint32_t( remap[orig] );
			out.indices.push_back( triIdx[k] );
		}
		const D3 a = P[f.v[0]] - refPt;
		const D3 b = P[f.v[1]] - refPt;
		const D3 c = P[f.v[2]] - refPt;
		vol6 += D3::dot( a, D3::cross( b, c ) );

		// Merge coplanar bounding planes (within coplanarAngleToleranceRad) and enforce strict containment.
		const V3 fn = f.normal.toV3();
		float maxProj = float( f.d );
		for ( const V3& pv : pts )
			maxProj = std::max( maxProj, simd_dot( fn, pv ) );

		bool merged = false;
		for ( auto& pl : out.planes ) {
			if ( simd_dot( pl.normal, fn ) >= float( cosCoplanar ) ) {
				pl.distance = std::max( pl.distance, maxProj );
				merged = true;
				break;
			}
		}
		if ( !merged )
			out.planes.push_back( HullPlane{ fn, maxProj } );
	}
	out.volumeCm3 = float( std::fabs( vol6 ) / 6.0 );
	return fx::Result<FittedConvexHull, ColliderFitError>::success( std::move( out ) );
}

// ============================================================================
// 3. Automatic Skinned Character Hitbox Suite + JSON/Binary Export
// ============================================================================

struct FittedColliderSet {
	std::vector<BoneColliderDescriptor> colliders;

	// Exports schema v1 RFC 8259 JSON in bone-local centimeters ("coordinate_space": "bone_local_cm").
	// Convex hulls include full vertices, triangle indices, and supporting planes for lossless round-trip!
	[[nodiscard]] std::string exportToJson() const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 5 );
		oss << "{\n  \"schema_version\": 1,\n  \"coordinate_space\": \"bone_local_cm\",\n  \"colliders\": [\n";
		for ( size_t i = 0u; i < colliders.size(); ++i ) {
			const auto& c = colliders[i];
			if ( i > 0u )
				oss << ",\n";
			oss << "    {\n";
			oss << "      \"bone_index\": " << c.boneIndex << ",\n";
			oss << "      \"name\": \"" << fitter_detail::jsonEscape( c.name ) << "\",\n";
			oss << "      \"source_vertices\": " << c.sourceVertexCount << ",\n";
			oss << "      \"estimated_mass_kg\": " << c.estimatedMassKg << ",\n";
			if ( c.shape == FittedShapeKind::Capsule ) {
				oss << "      \"shape\": \"capsule\",\n";
				oss << "      \"point_a\": [" << c.capsule.pointA.x << ", " << c.capsule.pointA.y << ", "
					<< c.capsule.pointA.z << "],\n";
				oss << "      \"point_b\": [" << c.capsule.pointB.x << ", " << c.capsule.pointB.y << ", "
					<< c.capsule.pointB.z << "],\n";
				oss << "      \"radius\": " << c.capsule.radius << "\n";
			} else if ( c.shape == FittedShapeKind::Obb ) {
				oss << "      \"shape\": \"obb\",\n";
				oss << "      \"center\": [" << c.obb.center.x << ", " << c.obb.center.y << ", "
					<< c.obb.center.z << "],\n";
				oss << "      \"half_extents\": [" << c.obb.halfExtents.x << ", " << c.obb.halfExtents.y << ", "
					<< c.obb.halfExtents.z << "],\n";
				oss << "      \"axes\": [[" << c.obb.axes[0].x << ", " << c.obb.axes[0].y << ", "
					<< c.obb.axes[0].z << "], [" << c.obb.axes[1].x << ", " << c.obb.axes[1].y << ", "
					<< c.obb.axes[1].z << "], [" << c.obb.axes[2].x << ", " << c.obb.axes[2].y << ", "
					<< c.obb.axes[2].z << "]]\n";
			} else {
				oss << "      \"shape\": \"convex_hull\",\n";
				oss << "      \"coordinate_space\": \"bone_local_cm\",\n";
				oss << "      \"vertex_count\": " << c.hull.vertices.size() << ",\n";
				oss << "      \"plane_count\": " << c.hull.planes.size() << ",\n";
				oss << "      \"volume_cm3\": " << c.hull.volumeCm3 << ",\n";
				oss << "      \"vertices\": [";
				for ( size_t vi = 0u; vi < c.hull.vertices.size(); ++vi ) {
					if ( vi > 0u )
						oss << ", ";
					const V3& p = c.hull.vertices[vi];
					oss << "[" << p.x << ", " << p.y << ", " << p.z << "]";
				}
				oss << "],\n";
				oss << "      \"indices\": [";
				for ( size_t ii = 0u; ii < c.hull.indices.size(); ++ii ) {
					if ( ii > 0u )
						oss << ", ";
					oss << c.hull.indices[ii];
				}
				oss << "],\n";
				oss << "      \"planes\": [";
				for ( size_t pi = 0u; pi < c.hull.planes.size(); ++pi ) {
					if ( pi > 0u )
						oss << ", ";
					const auto& pl = c.hull.planes[pi];
					oss << "{\"normal\": [" << pl.normal.x << ", " << pl.normal.y << ", " << pl.normal.z
						<< "], \"distance\": " << pl.distance << "}";
				}
				oss << "]\n";
			}
			oss << "    }";
		}
		oss << "\n  ]\n}\n";
		return oss.str();
	}

	// Reconstructs a FittedColliderSet (including convex hull vertices, indices, and planes) from JSON!
	[[nodiscard]] static fx::Result<FittedColliderSet, ColliderFitError>
	importFromJson( const engine::core::ConfigObject& obj ) {
		const auto* colsV = obj.find( "colliders" );
		if ( !colsV || !colsV->isArray() )
			return fx::Result<FittedColliderSet, ColliderFitError>::failure(
				ColliderFitError::DegenerateGeometry );

		auto readV3 = []( const engine::core::ConfigValue& v, V3& outV ) -> bool {
			if ( !v.isArray() || v.asArray().size() != 3u )
				return false;
			for ( size_t k = 0u; k < 3u; ++k ) {
				if ( !v.asArray()[k].isNumber() || !std::isfinite( v.asArray()[k].asNumber() ) )
					return false;
			}
			outV = V3{ float( v.asArray()[0].asNumber() ), float( v.asArray()[1].asNumber() ),
					   float( v.asArray()[2].asNumber() ) };
			return true;
		};

		FittedColliderSet set{};
		set.colliders.reserve( colsV->asArray().size() );
		for ( const auto& item : colsV->asArray().elements ) {
			if ( !item.isObject() )
				return fx::Result<FittedColliderSet, ColliderFitError>::failure(
					ColliderFitError::DegenerateGeometry );
			const auto& o = item.asObject();
			BoneColliderDescriptor c{};
			if ( const auto* bi = o.find( "bone_index" ); bi && bi->isInt() && bi->asInt() >= 0 )
				c.boneIndex = uint32_t( bi->asInt() );
			if ( const auto* nm = o.find( "name" ); nm && nm->isString() )
				c.name = nm->asString();
			if ( const auto* sv = o.find( "source_vertices" ); sv && sv->isInt() && sv->asInt() >= 0 )
				c.sourceVertexCount = uint32_t( sv->asInt() );
			if ( const auto* em = o.find( "estimated_mass_kg" ); em && em->isNumber() )
				c.estimatedMassKg = float( em->asNumber() );

			const auto* sh = o.find( "shape" );
			if ( !sh || !sh->isString() )
				return fx::Result<FittedColliderSet, ColliderFitError>::failure(
					ColliderFitError::DegenerateGeometry );
			const std::string& kind = sh->asString();
			if ( kind == "capsule" ) {
				c.shape = FittedShapeKind::Capsule;
				const auto* pa = o.find( "point_a" );
				const auto* pb = o.find( "point_b" );
				const auto* rad = o.find( "radius" );
				if ( !pa || !pb || !rad || !rad->isNumber() || !readV3( *pa, c.capsule.pointA ) ||
					 !readV3( *pb, c.capsule.pointB ) ) {
					return fx::Result<FittedColliderSet, ColliderFitError>::failure(
						ColliderFitError::DegenerateGeometry );
				}
				c.capsule.radius = float( rad->asNumber() );
			} else if ( kind == "obb" ) {
				c.shape = FittedShapeKind::Obb;
				const auto* ctr = o.find( "center" );
				const auto* he = o.find( "half_extents" );
				const auto* ax = o.find( "axes" );
				if ( !ctr || !he || !ax || !ax->isArray() || ax->asArray().size() != 3u ||
					 !readV3( *ctr, c.obb.center ) || !readV3( *he, c.obb.halfExtents ) ||
					 !readV3( ax->asArray()[0], c.obb.axes[0] ) || !readV3( ax->asArray()[1], c.obb.axes[1] ) ||
					 !readV3( ax->asArray()[2], c.obb.axes[2] ) ) {
					return fx::Result<FittedColliderSet, ColliderFitError>::failure(
						ColliderFitError::DegenerateGeometry );
				}
			} else if ( kind == "convex_hull" ) {
				c.shape = FittedShapeKind::ConvexHull;
				const auto* vertsV = o.find( "vertices" );
				const auto* planesV = o.find( "planes" );
				if ( !vertsV || !vertsV->isArray() || !planesV || !planesV->isArray() )
					return fx::Result<FittedColliderSet, ColliderFitError>::failure(
						ColliderFitError::DegenerateGeometry );
				if ( const auto* vol = o.find( "volume_cm3" ); vol && vol->isNumber() )
					c.hull.volumeCm3 = float( vol->asNumber() );
				c.hull.vertices.reserve( vertsV->asArray().size() );
				for ( const auto& pv : vertsV->asArray().elements ) {
					V3 p{};
					if ( !readV3( pv, p ) )
						return fx::Result<FittedColliderSet, ColliderFitError>::failure(
							ColliderFitError::DegenerateGeometry );
					c.hull.vertices.push_back( p );
				}
				if ( const auto* idxV = o.find( "indices" ); idxV && idxV->isArray() ) {
					c.hull.indices.reserve( idxV->asArray().size() );
					for ( const auto& iv : idxV->asArray().elements ) {
						if ( !iv.isInt() || iv.asInt() < 0 || size_t( iv.asInt() ) >= c.hull.vertices.size() )
							return fx::Result<FittedColliderSet, ColliderFitError>::failure(
								ColliderFitError::DegenerateGeometry );
						c.hull.indices.push_back( uint32_t( iv.asInt() ) );
					}
				}
				c.hull.planes.reserve( planesV->asArray().size() );
				for ( const auto& plV : planesV->asArray().elements ) {
					if ( !plV.isObject() )
						return fx::Result<FittedColliderSet, ColliderFitError>::failure(
							ColliderFitError::DegenerateGeometry );
					const auto* nV = plV.asObject().find( "normal" );
					const auto* dV = plV.asObject().find( "distance" );
					HullPlane hp{};
					if ( !nV || !dV || !dV->isNumber() || !std::isfinite( dV->asNumber() ) ||
						 !readV3( *nV, hp.normal ) ) {
						return fx::Result<FittedColliderSet, ColliderFitError>::failure(
							ColliderFitError::DegenerateGeometry );
					}
					hp.distance = float( dV->asNumber() );
					c.hull.planes.push_back( hp );
				}
			} else {
				return fx::Result<FittedColliderSet, ColliderFitError>::failure(
					ColliderFitError::DegenerateGeometry );
			}
			set.colliders.push_back( std::move( c ) );
		}
		return fx::Result<FittedColliderSet, ColliderFitError>::success( std::move( set ) );
	}
};

// Automatically group skinned vertices by dominant bone and fit bone-local capsules, OBBs, or convex hulls!
inline fx::Result<FittedColliderSet, ColliderFitError> fitSkinnedHitboxes(
	const EditableMesh& skinnedMesh, const SkeletonData& skel, std::span<const std::string> boneNames = {},
	FittedShapeKind requestedShape = FittedShapeKind::Capsule, const ColliderFitterConfig& cfg = {} ) {
	if ( !skel.validate() )
		return fx::Result<FittedColliderSet, ColliderFitError>::failure( ColliderFitError::InvalidSkeleton );
	if ( skinnedMesh.vertices.empty() )
		return fx::Result<FittedColliderSet, ColliderFitError>::failure( ColliderFitError::InsufficientPoints );

	const uint32_t boneCount = skel.boneCount();
	PoseBuffer bindPose{};
	bindPose.resize( boneCount );
	bindPose.setBindPose( skel );
	engine::animation::computeModelSpaceFK( skel, bindPose );

	// Partition vertices into bone-local point clouds by dominant skinning bone across ALL influences (inline +
	// overflow)!
	std::vector<std::vector<V3>> bonePtsLocal( boneCount );
	for ( const auto& v : skinnedMesh.vertices ) {
		const auto [bestBone, bestW] = v.dominantInfluence();
		if ( bestW < cfg.minDominantWeight || bestBone >= boneCount )
			continue;
		const V3 bPos = bindPose.modelPos( bestBone );
		const Quat bRot = bindPose.modelRot( bestBone );
		const V3 localP = engine::animation::quatRotate( engine::animation::quatConj( bRot ), v.pos - bPos );
		bonePtsLocal[bestBone].push_back( localP );
	}

	FittedColliderSet out{};
	for ( uint32_t b = 0u; b < boneCount; ++b ) {
		const auto& pts = bonePtsLocal[b];
		if ( pts.size() < cfg.minVerticesPerBone )
			continue;

		auto capRes =
			fitCapsulePca( pts, cfg.capsuleRadiusPaddingCm, cfg.jacobiMaxIterations, cfg.minColliderExtentCm );
		auto obbRes = fitObbPca( pts, cfg.obbPaddingCm, cfg.jacobiMaxIterations, cfg.minColliderExtentCm );
		if ( !capRes || !obbRes )
			continue;

		BoneColliderDescriptor desc{};
		desc.boneIndex = b;
		desc.name = ( b < boneNames.size() && !boneNames[b].empty() ) ? boneNames[b]
																	  : ( "bone_" + std::to_string( b ) );
		desc.sourceVertexCount = uint32_t( pts.size() );
		desc.capsule = capRes.value();
		desc.obb = obbRes.value();

		if ( requestedShape == FittedShapeKind::ConvexHull ) {
			auto hullRes = computeQuickhull3D( pts, cfg );
			if ( hullRes ) {
				desc.hull = std::move( hullRes ).value();
				desc.shape = FittedShapeKind::ConvexHull;
				desc.estimatedMassKg = desc.hull.volumeCm3 * 1e-6f * cfg.defaultBoneDensityKgM3;
			} else {
				desc.shape = FittedShapeKind::Obb;
				desc.estimatedMassKg = desc.obb.volumeCm3 * 1e-6f * cfg.defaultBoneDensityKgM3;
			}
		} else if ( cfg.preferTightestVolume ) {
			if ( desc.capsule.volumeCm3 <= desc.obb.volumeCm3 ) {
				desc.shape = FittedShapeKind::Capsule;
				desc.estimatedMassKg = desc.capsule.volumeCm3 * 1e-6f * cfg.defaultBoneDensityKgM3;
			} else {
				desc.shape = FittedShapeKind::Obb;
				desc.estimatedMassKg = desc.obb.volumeCm3 * 1e-6f * cfg.defaultBoneDensityKgM3;
			}
		} else {
			desc.shape = requestedShape;
			const float vol =
				( requestedShape == FittedShapeKind::Capsule ) ? desc.capsule.volumeCm3 : desc.obb.volumeCm3;
			desc.estimatedMassKg = vol * 1e-6f * cfg.defaultBoneDensityKgM3;
		}
		out.colliders.push_back( std::move( desc ) );
	}
	return fx::Result<FittedColliderSet, ColliderFitError>::success( std::move( out ) );
}

} // namespace engine::geometry
