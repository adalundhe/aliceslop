#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::geometry::procedural {

// Typed Error & Result Contract (Zero-Allocation Error Path)

struct ProceduralError {
	ProceduralErrorCode code = kProcOk;
	const char* message = "";

	[[nodiscard]] constexpr bool operator==( const ProceduralError& rhs ) const noexcept {
		return code == rhs.code;
	}
};

template <class T> using ProcResult = engine::fx::Result<T, ProceduralError>;

template <class T> [[nodiscard]] inline ProcResult<T> procOk( T value ) {
	return ProcResult<T>::success( std::move( value ) );
}

template <class T>
[[nodiscard]] inline ProcResult<T> procErr( ProceduralErrorCode code, const char* msg ) noexcept {
	return ProcResult<T>::failure( ProceduralError{ code, msg } );
}

// Strict Mirrored Config Schema
// Mirrored path: OrraMetal/Engine/Config/Geometry/runtime_procedural_geometry_config.json

struct RuntimeProceduralGeometryConfig {
	bool enabled = true;
	double csgPlaneEpsilon = 1e-5;
	double csgWeldEpsilon = 1e-5;
	uint32_t csgMaxBspDepth = 96u;
	uint32_t csgMaxOutputTriangles = 262144u;
	uint32_t subdMaxLevels = 6u;
	float subdCreaseSharpnessCap = 10.0f;
	double nurbsAdaptiveFlatnessEpsilon = 1e-3;
	uint32_t nurbsMaxSubdivisionDepth = 8u;
	uint32_t nurbsMinCurveSamples = 16u;
	double nurbsDerivativeStepEpsilon = 1e-6;
	uint32_t dcDefaultGridResolution = 24u;
	double dcGradientEpsilon = 1e-4;
	double dcQefSvdTolerance = 1e-6;
	uint32_t dcHermiteBisectionSteps = 12u;
	double dcCellClampMargin = 0.0;
	float uvChartNormalAngleDeg = 45.0f;
	float uvMaxChartDistortion = 1.35f;
	uint32_t uvAtlasResolution = 1024u;
	uint32_t uvGutterPixels = 4u;
	uint32_t uvLscmMaxIterations = 256u;
	double uvLscmConvergenceEpsilon = 1e-6;
	double qemBoundaryPenaltyWeight = 1000.0;
	double qemMaxNormalFlipCos = 0.25;
	double weldDefaultEpsilon = 1e-5;
	double manifoldMinTriangleArea = 1e-12;

	[[nodiscard]] bool operator==( const RuntimeProceduralGeometryConfig& ) const noexcept = default;

	[[nodiscard]] bool isValid() const noexcept {
		return std::isfinite( csgPlaneEpsilon ) && csgPlaneEpsilon > 0.0 && std::isfinite( csgWeldEpsilon ) &&
			   csgWeldEpsilon > 0.0 && csgMaxBspDepth >= 8u && subdMaxLevels >= 1u &&
			   std::isfinite( subdCreaseSharpnessCap ) && subdCreaseSharpnessCap >= 0.0f &&
			   std::isfinite( nurbsAdaptiveFlatnessEpsilon ) && nurbsAdaptiveFlatnessEpsilon > 0.0 &&
			   nurbsMaxSubdivisionDepth >= 1u && nurbsMinCurveSamples >= 2u &&
			   std::isfinite( nurbsDerivativeStepEpsilon ) && nurbsDerivativeStepEpsilon > 0.0 &&
			   dcDefaultGridResolution >= 4u && dcDefaultGridResolution <= 256u &&
			   std::isfinite( dcGradientEpsilon ) && dcGradientEpsilon > 0.0 &&
			   std::isfinite( dcQefSvdTolerance ) && dcQefSvdTolerance > 0.0 && dcHermiteBisectionSteps >= 1u &&
			   std::isfinite( dcCellClampMargin ) && dcCellClampMargin >= 0.0 &&
			   std::isfinite( uvChartNormalAngleDeg ) && uvChartNormalAngleDeg > 0.0f &&
			   uvChartNormalAngleDeg < 180.0f && std::isfinite( uvMaxChartDistortion ) &&
			   uvMaxChartDistortion >= 1.0f && uvAtlasResolution >= 64u && uvLscmMaxIterations >= 16u &&
			   std::isfinite( uvLscmConvergenceEpsilon ) && uvLscmConvergenceEpsilon > 0.0 &&
			   std::isfinite( qemBoundaryPenaltyWeight ) && qemBoundaryPenaltyWeight >= 0.0 &&
			   std::isfinite( qemMaxNormalFlipCos ) && qemMaxNormalFlipCos >= -1.0 &&
			   qemMaxNormalFlipCos <= 1.0 && std::isfinite( weldDefaultEpsilon ) && weldDefaultEpsilon > 0.0 &&
			   std::isfinite( manifoldMinTriangleArea ) && manifoldMinTriangleArea >= 0.0;
	}

	[[nodiscard]] static engine::core::ConfigResult<RuntimeProceduralGeometryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( kProceduralSchemaVersion );
		RuntimeProceduralGeometryConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.csgPlaneEpsilon = r.requireDouble( "csg_plane_epsilon", 1e-9, 1e-1 );
		cfg.csgWeldEpsilon = r.requireDouble( "csg_weld_epsilon", 1e-9, 1e-1 );
		cfg.csgMaxBspDepth = r.requireUint( "csg_max_bsp_depth", 8u, 1024u );
		cfg.csgMaxOutputTriangles = r.requireUint( "csg_max_output_triangles", 0u, 16777216u );
		cfg.subdMaxLevels = r.requireUint( "subd_max_levels", 1u, 10u );
		cfg.subdCreaseSharpnessCap = r.requireFloat( "subd_crease_sharpness_cap", 0.0f, 64.0f );
		cfg.nurbsAdaptiveFlatnessEpsilon = r.requireDouble( "nurbs_adaptive_flatness_epsilon", 1e-7, 1.0 );
		cfg.nurbsMaxSubdivisionDepth = r.requireUint( "nurbs_max_subdivision_depth", 1u, 16u );
		cfg.nurbsMinCurveSamples = r.requireUint( "nurbs_min_curve_samples", 2u, 4096u );
		cfg.nurbsDerivativeStepEpsilon = r.requireDouble( "nurbs_derivative_step_epsilon", 1e-10, 1e-2 );
		cfg.dcDefaultGridResolution = r.requireUint( "dc_default_grid_resolution", 4u, 256u );
		cfg.dcGradientEpsilon = r.requireDouble( "dc_gradient_epsilon", 1e-8, 1e-1 );
		cfg.dcQefSvdTolerance = r.requireDouble( "dc_qef_svd_tolerance", 1e-12, 1e-1 );
		cfg.dcHermiteBisectionSteps = r.requireUint( "dc_hermite_bisection_steps", 1u, 32u );
		cfg.dcCellClampMargin = r.requireDouble( "dc_cell_clamp_margin", 0.0, 0.5 );
		cfg.uvChartNormalAngleDeg = r.requireFloat( "uv_chart_normal_angle_deg", 1.0f, 179.0f );
		cfg.uvMaxChartDistortion = r.requireFloat( "uv_max_chart_distortion", 1.0f, 100.0f );
		cfg.uvAtlasResolution = r.requireUint( "uv_atlas_resolution", 64u, 16384u );
		cfg.uvGutterPixels = r.requireUint( "uv_gutter_pixels", 0u, 128u );
		cfg.uvLscmMaxIterations = r.requireUint( "uv_lscm_max_iterations", 16u, 4096u );
		cfg.uvLscmConvergenceEpsilon = r.requireDouble( "uv_lscm_convergence_epsilon", 1e-10, 1e-1 );
		cfg.qemBoundaryPenaltyWeight = r.requireDouble( "qem_boundary_penalty_weight", 0.0, 1e9 );
		cfg.qemMaxNormalFlipCos = r.requireDouble( "qem_max_normal_flip_cos", -1.0, 1.0 );
		cfg.weldDefaultEpsilon = r.requireDouble( "weld_default_epsilon", 1e-9, 1.0 );
		cfg.manifoldMinTriangleArea = r.requireDouble( "manifold_min_triangle_area", 0.0, 1e-2 );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<RuntimeProceduralGeometryConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<RuntimeProceduralGeometryConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RuntimeProceduralGeometryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RuntimeProceduralGeometryConfig>( "Geometry/RuntimeProceduralGeometry" );
	}
};

// Portable Pure-C++20 Public Geometry Data Structures

struct Vec2 {
	float x = 0.0f;
	float y = 0.0f;
};

struct Vec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct Bounds3 {
	Vec3 min{};
	Vec3 max{};
};

struct CreaseEdge {
	uint32_t v0 = 0u;
	uint32_t v1 = 0u;
	float sharpness = 0.0f;
};

struct ProceduralMesh {
	std::vector<ProceduralVertexGpu> vertices{};
	std::vector<uint32_t> indices{};
	uint32_t flags = kProcFlagNone;

	[[nodiscard]] uint32_t vertexCount() const noexcept { return static_cast<uint32_t>( vertices.size() ); }
	[[nodiscard]] uint32_t triangleCount() const noexcept {
		return static_cast<uint32_t>( indices.size() / 3u );
	}
	[[nodiscard]] bool empty() const noexcept { return vertices.empty() || indices.size() < 3u; }

	[[nodiscard]] bool allFinite() const noexcept {
		for ( const auto& v : vertices ) {
			if ( !std::isfinite( v.px ) || !std::isfinite( v.py ) || !std::isfinite( v.pz ) ||
				 !std::isfinite( v.nx ) || !std::isfinite( v.ny ) || !std::isfinite( v.nz ) ||
				 !std::isfinite( v.tx ) || !std::isfinite( v.ty ) || !std::isfinite( v.tz ) ||
				 !std::isfinite( v.tw ) || !std::isfinite( v.u ) || !std::isfinite( v.v ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] Bounds3 bounds() const noexcept {
		if ( vertices.empty() ) {
			return Bounds3{};
		}
		Bounds3 b{
			Vec3{ vertices[0].px, vertices[0].py, vertices[0].pz },
			Vec3{ vertices[0].px, vertices[0].py, vertices[0].pz },
		};
		for ( const auto& v : vertices ) {
			b.min.x = std::min( b.min.x, v.px );
			b.min.y = std::min( b.min.y, v.py );
			b.min.z = std::min( b.min.z, v.pz );
			b.max.x = std::max( b.max.x, v.px );
			b.max.y = std::max( b.max.y, v.py );
			b.max.z = std::max( b.max.z, v.pz );
		}
		return b;
	}

	[[nodiscard]] double signedVolume() const noexcept {
		double sum6 = 0.0;
		const size_t nTri = indices.size() / 3u;
		for ( size_t t = 0u; t < nTri; ++t ) {
			const uint32_t ia = indices[t * 3u + 0u];
			const uint32_t ib = indices[t * 3u + 1u];
			const uint32_t ic = indices[t * 3u + 2u];
			if ( ia >= vertices.size() || ib >= vertices.size() || ic >= vertices.size() ) {
				continue;
			}
			const auto& a = vertices[ia];
			const auto& b = vertices[ib];
			const auto& c = vertices[ic];
			const double cx = static_cast<double>( b.py ) * static_cast<double>( c.pz ) -
							  static_cast<double>( b.pz ) * static_cast<double>( c.py );
			const double cy = static_cast<double>( b.pz ) * static_cast<double>( c.px ) -
							  static_cast<double>( b.px ) * static_cast<double>( c.pz );
			const double cz = static_cast<double>( b.px ) * static_cast<double>( c.py ) -
							  static_cast<double>( b.py ) * static_cast<double>( c.px );
			sum6 += static_cast<double>( a.px ) * cx + static_cast<double>( a.py ) * cy +
					static_cast<double>( a.pz ) * cz;
		}
		return sum6 / 6.0;
	}

	[[nodiscard]] double surfaceArea() const noexcept {
		double area = 0.0;
		const size_t nTri = indices.size() / 3u;
		for ( size_t t = 0u; t < nTri; ++t ) {
			const uint32_t ia = indices[t * 3u + 0u];
			const uint32_t ib = indices[t * 3u + 1u];
			const uint32_t ic = indices[t * 3u + 2u];
			if ( ia >= vertices.size() || ib >= vertices.size() || ic >= vertices.size() ) {
				continue;
			}
			const auto& a = vertices[ia];
			const auto& b = vertices[ib];
			const auto& c = vertices[ic];
			const double ux = static_cast<double>( b.px ) - static_cast<double>( a.px );
			const double uy = static_cast<double>( b.py ) - static_cast<double>( a.py );
			const double uz = static_cast<double>( b.pz ) - static_cast<double>( a.pz );
			const double vx = static_cast<double>( c.px ) - static_cast<double>( a.px );
			const double vy = static_cast<double>( c.py ) - static_cast<double>( a.py );
			const double vz = static_cast<double>( c.pz ) - static_cast<double>( a.pz );
			const double cx = uy * vz - uz * vy;
			const double cy = uz * vx - ux * vz;
			const double cz = ux * vy - uy * vx;
			area += 0.5 * std::sqrt( cx * cx + cy * cy + cz * cz );
		}
		return area;
	}

	void recomputeSmoothNormals() {
		std::vector<double> accX( vertices.size(), 0.0 );
		std::vector<double> accY( vertices.size(), 0.0 );
		std::vector<double> accZ( vertices.size(), 0.0 );
		const size_t nTri = indices.size() / 3u;
		for ( size_t t = 0u; t < nTri; ++t ) {
			const uint32_t ia = indices[t * 3u + 0u];
			const uint32_t ib = indices[t * 3u + 1u];
			const uint32_t ic = indices[t * 3u + 2u];
			if ( ia >= vertices.size() || ib >= vertices.size() || ic >= vertices.size() ) {
				continue;
			}
			const auto& a = vertices[ia];
			const auto& b = vertices[ib];
			const auto& c = vertices[ic];
			const double ux = static_cast<double>( b.px ) - static_cast<double>( a.px );
			const double uy = static_cast<double>( b.py ) - static_cast<double>( a.py );
			const double uz = static_cast<double>( b.pz ) - static_cast<double>( a.pz );
			const double vx = static_cast<double>( c.px ) - static_cast<double>( a.px );
			const double vy = static_cast<double>( c.py ) - static_cast<double>( a.py );
			const double vz = static_cast<double>( c.pz ) - static_cast<double>( a.pz );
			const double cx = uy * vz - uz * vy;
			const double cy = uz * vx - ux * vz;
			const double cz = ux * vy - uy * vx;
			accX[ia] += cx;
			accY[ia] += cy;
			accZ[ia] += cz;
			accX[ib] += cx;
			accY[ib] += cy;
			accZ[ib] += cz;
			accX[ic] += cx;
			accY[ic] += cy;
			accZ[ic] += cz;
		}
		for ( size_t i = 0u; i < vertices.size(); ++i ) {
			const double len = std::sqrt( accX[i] * accX[i] + accY[i] * accY[i] + accZ[i] * accZ[i] );
			if ( len > 1e-15 ) {
				const double inv = 1.0 / len;
				vertices[i].nx = static_cast<float>( accX[i] * inv );
				vertices[i].ny = static_cast<float>( accY[i] * inv );
				vertices[i].nz = static_cast<float>( accZ[i] * inv );
			} else {
				vertices[i].nx = 0.0f;
				vertices[i].ny = 0.0f;
				vertices[i].nz = 1.0f;
			}
		}
		flags |= kProcFlagHasNormals;
	}

	void recomputeTangents() {
		const size_t nv = vertices.size();
		std::vector<double> tanX( nv, 0.0 );
		std::vector<double> tanY( nv, 0.0 );
		std::vector<double> tanZ( nv, 0.0 );
		std::vector<double> bitX( nv, 0.0 );
		std::vector<double> bitY( nv, 0.0 );
		std::vector<double> bitZ( nv, 0.0 );

		const size_t nTri = indices.size() / 3u;
		for ( size_t t = 0u; t < nTri; ++t ) {
			const uint32_t ia = indices[t * 3u + 0u];
			const uint32_t ib = indices[t * 3u + 1u];
			const uint32_t ic = indices[t * 3u + 2u];
			if ( ia >= nv || ib >= nv || ic >= nv ) {
				continue;
			}
			const auto& a = vertices[ia];
			const auto& b = vertices[ib];
			const auto& c = vertices[ic];
			const double e1x = static_cast<double>( b.px ) - static_cast<double>( a.px );
			const double e1y = static_cast<double>( b.py ) - static_cast<double>( a.py );
			const double e1z = static_cast<double>( b.pz ) - static_cast<double>( a.pz );
			const double e2x = static_cast<double>( c.px ) - static_cast<double>( a.px );
			const double e2y = static_cast<double>( c.py ) - static_cast<double>( a.py );
			const double e2z = static_cast<double>( c.pz ) - static_cast<double>( a.pz );
			const double du1 = static_cast<double>( b.u ) - static_cast<double>( a.u );
			const double dv1 = static_cast<double>( b.v ) - static_cast<double>( a.v );
			const double du2 = static_cast<double>( c.u ) - static_cast<double>( a.u );
			const double dv2 = static_cast<double>( c.v ) - static_cast<double>( a.v );
			const double det = du1 * dv2 - dv1 * du2;
			if ( std::abs( det ) <= 1e-15 ) {
				continue;
			}
			const double invDet = 1.0 / det;
			const double tx = ( dv2 * e1x - dv1 * e2x ) * invDet;
			const double ty = ( dv2 * e1y - dv1 * e2y ) * invDet;
			const double tz = ( dv2 * e1z - dv1 * e2z ) * invDet;
			const double bx = ( -du2 * e1x + du1 * e2x ) * invDet;
			const double by = ( -du2 * e1y + du1 * e2y ) * invDet;
			const double bz = ( -du2 * e1z + du1 * e2z ) * invDet;
			for ( const uint32_t idx : { ia, ib, ic } ) {
				tanX[idx] += tx;
				tanY[idx] += ty;
				tanZ[idx] += tz;
				bitX[idx] += bx;
				bitY[idx] += by;
				bitZ[idx] += bz;
			}
		}

		for ( size_t i = 0u; i < nv; ++i ) {
			const double nx = static_cast<double>( vertices[i].nx );
			const double ny = static_cast<double>( vertices[i].ny );
			const double nz = static_cast<double>( vertices[i].nz );
			const double ndot = nx * tanX[i] + ny * tanY[i] + nz * tanZ[i];
			double ox = tanX[i] - nx * ndot;
			double oy = tanY[i] - ny * ndot;
			double oz = tanZ[i] - nz * ndot;
			double len = std::sqrt( ox * ox + oy * oy + oz * oz );
			double handedness = 1.0;
			if ( len > 1e-12 ) {
				ox /= len;
				oy /= len;
				oz /= len;
				const double cx = ny * oz - nz * oy;
				const double cy = nz * ox - nx * oz;
				const double cz = nx * oy - ny * ox;
				handedness = ( cx * bitX[i] + cy * bitY[i] + cz * bitZ[i] ) < 0.0 ? -1.0 : 1.0;
			} else {
				const double ax = std::abs( nx );
				const double ay = std::abs( ny );
				const double az = std::abs( nz );
				double rx = 0.0;
				double ry = 0.0;
				double rz = 0.0;
				if ( ax <= ay && ax <= az ) {
					rx = 1.0;
				} else if ( ay <= az ) {
					ry = 1.0;
				} else {
					rz = 1.0;
				}
				ox = ny * rz - nz * ry;
				oy = nz * rx - nx * rz;
				oz = nx * ry - ny * rx;
				len = std::sqrt( ox * ox + oy * oy + oz * oz );
				if ( len > 1e-12 ) {
					ox /= len;
					oy /= len;
					oz /= len;
				} else {
					ox = 1.0;
					oy = 0.0;
					oz = 0.0;
				}
			}
			vertices[i].tx = static_cast<float>( ox );
			vertices[i].ty = static_cast<float>( oy );
			vertices[i].tz = static_cast<float>( oz );
			vertices[i].tw = static_cast<float>( handedness );
		}
		flags |= kProcFlagHasTangents;
	}
};

struct PolygonMesh {
	std::vector<Vec3> positions{};
	std::vector<Vec3> normals{};
	std::vector<uint32_t> faceOffsets{};
	std::vector<uint32_t> faceIndices{};
	std::vector<CreaseEdge> creases{};

	[[nodiscard]] uint32_t vertexCount() const noexcept { return static_cast<uint32_t>( positions.size() ); }
	[[nodiscard]] uint32_t faceCount() const noexcept {
		return faceOffsets.size() >= 2u ? static_cast<uint32_t>( faceOffsets.size() - 1u ) : 0u;
	}

	[[nodiscard]] bool allFinite() const noexcept {
		for ( const auto& p : positions ) {
			if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) ) {
				return false;
			}
		}
		for ( const auto& n : normals ) {
			if ( !std::isfinite( n.x ) || !std::isfinite( n.y ) || !std::isfinite( n.z ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] ProceduralMesh toTriangleMesh( bool useStoredNormals = true ) const {
		ProceduralMesh out{};
		out.vertices.resize( positions.size() );
		const bool hasNormals = useStoredNormals && normals.size() == positions.size();
		for ( size_t i = 0u; i < positions.size(); ++i ) {
			out.vertices[i].px = positions[i].x;
			out.vertices[i].py = positions[i].y;
			out.vertices[i].pz = positions[i].z;
			if ( hasNormals ) {
				out.vertices[i].nx = normals[i].x;
				out.vertices[i].ny = normals[i].y;
				out.vertices[i].nz = normals[i].z;
			}
		}
		const uint32_t nFaces = faceCount();
		out.indices.reserve( static_cast<size_t>( nFaces ) * 6u );
		for ( uint32_t f = 0u; f < nFaces; ++f ) {
			const uint32_t begin = faceOffsets[f];
			const uint32_t end = faceOffsets[f + 1u];
			if ( end < begin || end > faceIndices.size() || ( end - begin ) < 3u ) {
				continue;
			}
			const uint32_t count = end - begin;
			if ( count == 4u ) {
				const uint32_t i0 = faceIndices[begin + 0u];
				const uint32_t i1 = faceIndices[begin + 1u];
				const uint32_t i2 = faceIndices[begin + 2u];
				const uint32_t i3 = faceIndices[begin + 3u];
				if ( i0 >= positions.size() || i1 >= positions.size() || i2 >= positions.size() ||
					 i3 >= positions.size() ) {
					continue;
				}
				const double d02x = static_cast<double>( positions[i2].x ) - positions[i0].x;
				const double d02y = static_cast<double>( positions[i2].y ) - positions[i0].y;
				const double d02z = static_cast<double>( positions[i2].z ) - positions[i0].z;
				const double d13x = static_cast<double>( positions[i3].x ) - positions[i1].x;
				const double d13y = static_cast<double>( positions[i3].y ) - positions[i1].y;
				const double d13z = static_cast<double>( positions[i3].z ) - positions[i1].z;
				const double len02Sq = d02x * d02x + d02y * d02y + d02z * d02z;
				const double len13Sq = d13x * d13x + d13y * d13y + d13z * d13z;
				if ( len02Sq <= len13Sq ) {
					out.indices.push_back( i0 );
					out.indices.push_back( i1 );
					out.indices.push_back( i2 );
					out.indices.push_back( i0 );
					out.indices.push_back( i2 );
					out.indices.push_back( i3 );
				} else {
					out.indices.push_back( i0 );
					out.indices.push_back( i1 );
					out.indices.push_back( i3 );
					out.indices.push_back( i1 );
					out.indices.push_back( i2 );
					out.indices.push_back( i3 );
				}
			} else {
				const uint32_t root = faceIndices[begin];
				for ( uint32_t k = 1u; k + 1u < count; ++k ) {
					out.indices.push_back( root );
					out.indices.push_back( faceIndices[begin + k] );
					out.indices.push_back( faceIndices[begin + k + 1u] );
				}
			}
		}
		if ( !hasNormals ) {
			out.recomputeSmoothNormals();
		} else {
			out.flags |= kProcFlagHasNormals;
		}
		out.recomputeTangents();
		if ( !creases.empty() ) {
			out.flags |= kProcFlagHasCreases;
		}
		return out;
	}
};

struct ManifoldAuditResult {
	uint32_t vertexCount = 0u;
	uint32_t usedVertexCount = 0u;
	uint32_t triangleCount = 0u;
	uint32_t edgeCount = 0u;
	uint32_t boundaryEdgeCount = 0u;
	uint32_t nonManifoldEdgeCount = 0u;
	uint32_t nonManifoldVertexCount = 0u;
	uint32_t degenerateTriangleCount = 0u;
	uint32_t nonFiniteCount = 0u;
	int32_t eulerCharacteristic = 0;
	bool isManifold = false;
	bool isWatertight = false;
	bool hasConsistentWinding = false;
	double signedVolume = 0.0;
	double surfaceArea = 0.0;
	Bounds3 bounds{};

	[[nodiscard]] ProceduralMeshSummaryGpu toGpuSummary() const noexcept {
		ProceduralMeshSummaryGpu gpu{};
		gpu.vertexCount = vertexCount;
		gpu.triangleCount = triangleCount;
		gpu.boundaryEdgeCount = boundaryEdgeCount;
		gpu.nonManifoldEdgeCount = nonManifoldEdgeCount;
		gpu.eulerCharacteristic = eulerCharacteristic;
		uint32_t mask = kProcFlagNone;
		if ( isWatertight ) {
			mask |= kProcFlagWatertight;
		}
		if ( isManifold ) {
			mask |= kProcFlagManifold;
		}
		gpu.flags = mask;
		gpu.signedVolume = static_cast<float>( signedVolume );
		gpu.surfaceArea = static_cast<float>( surfaceArea );
		gpu.boundsMinX = bounds.min.x;
		gpu.boundsMinY = bounds.min.y;
		gpu.boundsMinZ = bounds.min.z;
		const float ex = bounds.max.x - bounds.min.x;
		const float ey = bounds.max.y - bounds.min.y;
		const float ez = bounds.max.z - bounds.min.z;
		gpu.boundsMaxExtent = std::max( { ex, ey, ez, 0.0f } );
		return gpu;
	}
};

struct CsgResult {
	ProceduralMesh mesh{};
	ManifoldAuditResult audit{};
	uint32_t inputPolygonsA = 0u;
	uint32_t inputPolygonsB = 0u;
	uint32_t bspMaxDepthReached = 0u;
};

struct LoopSubdResult {
	ProceduralMesh mesh{};
	std::vector<CreaseEdge> remainingCreases{};
	ManifoldAuditResult audit{};
	uint32_t levelsApplied = 0u;
};

struct CatmullClarkResult {
	PolygonMesh quadMesh{};
	ProceduralMesh triangleMesh{};
	ManifoldAuditResult audit{};
	uint32_t levelsApplied = 0u;
};

struct NurbsControlPoint {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
	double w = 1.0;
};

struct NurbsCurve {
	uint32_t degree = 0u;
	std::vector<double> knots{};
	std::vector<NurbsControlPoint> controlPoints{};
};

struct NurbsSurface {
	uint32_t degreeU = 0u;
	uint32_t degreeV = 0u;
	uint32_t countU = 0u;
	uint32_t countV = 0u;
	std::vector<double> knotsU{};
	std::vector<double> knotsV{};
	std::vector<NurbsControlPoint> controlPoints{};
};

struct NurbsCurveSample {
	double u = 0.0;
	Vec3 position{};
	Vec3 derivative{};
	Vec3 tangent{};
};

struct NurbsSurfaceSample {
	double u = 0.0;
	double v = 0.0;
	Vec3 position{};
	Vec3 du{};
	Vec3 dv{};
	Vec3 normal{};
};

struct NurbsCurveTessellation {
	std::vector<NurbsCurveSample> samples{};
	uint32_t maxDepthReached = 0u;
};

struct NurbsSurfaceTessellation {
	ProceduralMesh mesh{};
	uint32_t gridCountU = 0u;
	uint32_t gridCountV = 0u;
	ManifoldAuditResult audit{};
};

struct HermiteSample {
	double sdf = 0.0;
	Vec3 normal{ 0.0f, 0.0f, 1.0f };
	bool hasAnalyticNormal = false;
};

struct DualContouringParams {
	Bounds3 bounds{};
	uint32_t resX = 0u;
	uint32_t resY = 0u;
	uint32_t resZ = 0u;
};

struct DualContouringResult {
	PolygonMesh quadMesh{};
	ProceduralMesh triangleMesh{};
	ManifoldAuditResult audit{};
	uint32_t activeCells = 0u;
	uint32_t clampedQefCells = 0u;
	double maxQefResidual = 0.0;
};

struct UvUnwrapResult {
	ProceduralMesh mesh{};
	std::vector<ProceduralUvChartGpu> charts{};
	uint32_t outOfBoundsUvCount = 0u;
	uint32_t overlappingChartPairs = 0u;
	float atlasEfficiency = 0.0f;
	float maxAreaDistortion = 1.0f;
	float maxAngleDistortion = 1.0f;
};

struct QemDecimateResult {
	ProceduralMesh mesh{};
	ManifoldAuditResult audit{};
	uint32_t originalTriangles = 0u;
	uint32_t finalTriangles = 0u;
	uint32_t collapsesPerformed = 0u;
	double maxCollapseError = 0.0;
};

// Internal Double-Precision Geometric Kernels

namespace proc_detail {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 6.28318530717958647692;
inline constexpr double kDegToRad = 0.01745329251994329577;
inline constexpr double kInvSqrt2 = 0.70710678118654752440;
inline constexpr double kNormEps = 1e-15;

struct D2 {
	double x = 0.0;
	double y = 0.0;

	[[nodiscard]] constexpr D2 operator+( D2 r ) const noexcept { return { x + r.x, y + r.y }; }
	[[nodiscard]] constexpr D2 operator-( D2 r ) const noexcept { return { x - r.x, y - r.y }; }
	[[nodiscard]] constexpr D2 operator*( double s ) const noexcept { return { x * s, y * s }; }
};

struct D3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr D3 operator+( D3 r ) const noexcept { return { x + r.x, y + r.y, z + r.z }; }
	[[nodiscard]] constexpr D3 operator-( D3 r ) const noexcept { return { x - r.x, y - r.y, z - r.z }; }
	[[nodiscard]] constexpr D3 operator-() const noexcept { return { -x, -y, -z }; }
	[[nodiscard]] constexpr D3 operator*( double s ) const noexcept { return { x * s, y * s, z * s }; }
	[[nodiscard]] constexpr D3 operator/( double s ) const noexcept { return { x / s, y / s, z / s }; }
	constexpr D3& operator+=( D3 r ) noexcept {
		x += r.x;
		y += r.y;
		z += r.z;
		return *this;
	}
	constexpr D3& operator-=( D3 r ) noexcept {
		x -= r.x;
		y -= r.y;
		z -= r.z;
		return *this;
	}
};

struct D4 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
	double w = 1.0;

	[[nodiscard]] constexpr D4 operator+( D4 r ) const noexcept {
		return { x + r.x, y + r.y, z + r.z, w + r.w };
	}
	[[nodiscard]] constexpr D4 operator*( double s ) const noexcept { return { x * s, y * s, z * s, w * s }; }
};

[[nodiscard]] inline D3 toD3( const ProceduralVertexGpu& v ) noexcept {
	return { static_cast<double>( v.px ), static_cast<double>( v.py ), static_cast<double>( v.pz ) };
}

[[nodiscard]] inline D3 toD3( const Vec3& v ) noexcept {
	return { static_cast<double>( v.x ), static_cast<double>( v.y ), static_cast<double>( v.z ) };
}

[[nodiscard]] inline Vec3 toVec3( D3 v ) noexcept {
	return { static_cast<float>( v.x ), static_cast<float>( v.y ), static_cast<float>( v.z ) };
}

[[nodiscard]] inline bool isFiniteD3( D3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline constexpr double dot( D3 a, D3 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline constexpr D3 cross( D3 a, D3 b ) noexcept {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

[[nodiscard]] inline constexpr double lenSq( D3 v ) noexcept {
	return dot( v, v );
}

[[nodiscard]] inline double len( D3 v ) noexcept {
	return std::sqrt( lenSq( v ) );
}

[[nodiscard]] inline D3 normalizeOr( D3 v, D3 fallback = { 0.0, 0.0, 1.0 } ) noexcept {
	const double l = len( v );
	if ( l > kNormEps && std::isfinite( l ) ) {
		return v / l;
	}
	return fallback;
}

[[nodiscard]] inline bool lexLess( D3 a, D3 b ) noexcept {
	if ( a.x != b.x ) {
		return a.x < b.x;
	}
	if ( a.y != b.y ) {
		return a.y < b.y;
	}
	return a.z < b.z;
}

[[nodiscard]] inline uint64_t undirectedEdgeKey( uint32_t a, uint32_t b ) noexcept {
	const uint32_t lo = std::min( a, b );
	const uint32_t hi = std::max( a, b );
	return ( static_cast<uint64_t>( lo ) << 32u ) | static_cast<uint64_t>( hi );
}

[[nodiscard]] inline uint64_t directedEdgeKey( uint32_t a, uint32_t b ) noexcept {
	return ( static_cast<uint64_t>( a ) << 32u ) | static_cast<uint64_t>( b );
}

// 3x3 Symmetric Jacobi Eigendecomposition (Double Precision)

struct Eigen3 {
	double values[3]{ 0.0, 0.0, 0.0 };
	D3 vectors[3]{ { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { 0.0, 0.0, 1.0 } };
};

[[nodiscard]] inline Eigen3 symmetricJacobi3x3( const double aIn[3][3] ) noexcept {
	double a[3][3]{
		{ aIn[0][0], aIn[0][1], aIn[0][2] },
		{ aIn[1][0], aIn[1][1], aIn[1][2] },
		{ aIn[2][0], aIn[2][1], aIn[2][2] },
	};
	double v[3][3]{
		{ 1.0, 0.0, 0.0 },
		{ 0.0, 1.0, 0.0 },
		{ 0.0, 0.0, 1.0 },
	};

	constexpr uint32_t kJacobiSweeps = 32u;
	for ( uint32_t sweep = 0u; sweep < kJacobiSweeps; ++sweep ) {
		uint32_t p = 0u;
		uint32_t q = 1u;
		double maxOff = std::abs( a[0][1] );
		if ( std::abs( a[0][2] ) > maxOff ) {
			maxOff = std::abs( a[0][2] );
			p = 0u;
			q = 2u;
		}
		if ( std::abs( a[1][2] ) > maxOff ) {
			maxOff = std::abs( a[1][2] );
			p = 1u;
			q = 2u;
		}
		if ( maxOff <= kNormEps ) {
			break;
		}
		const double app = a[p][p];
		const double aqq = a[q][q];
		const double apq = a[p][q];
		const double tau = ( aqq - app ) / ( 2.0 * apq );
		const double t = ( tau >= 0.0 ) ? ( 1.0 / ( tau + std::sqrt( 1.0 + tau * tau ) ) )
										: ( -1.0 / ( -tau + std::sqrt( 1.0 + tau * tau ) ) );
		const double c = 1.0 / std::sqrt( 1.0 + t * t );
		const double s = t * c;

		a[p][p] = app - t * apq;
		a[q][q] = aqq + t * apq;
		a[p][q] = 0.0;
		a[q][p] = 0.0;
		const uint32_t r = 3u - p - q;
		const double arp = a[r][p];
		const double arq = a[r][q];
		a[r][p] = c * arp - s * arq;
		a[p][r] = a[r][p];
		a[r][q] = s * arp + c * arq;
		a[q][r] = a[r][q];

		for ( uint32_t i = 0u; i < 3u; ++i ) {
			const double vip = v[i][p];
			const double viq = v[i][q];
			v[i][p] = c * vip - s * viq;
			v[i][q] = s * vip + c * viq;
		}
	}

	Eigen3 out{};
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		out.values[i] = a[i][i];
		out.vectors[i] = { v[0][i], v[1][i], v[2][i] };
	}
	return out;
}

// Manifold Audit & Spatial Vertex Welding Helpers

[[nodiscard]] inline ManifoldAuditResult auditMeshImpl( const ProceduralMesh& mesh, double minTriangleArea ) {
	ManifoldAuditResult res{};
	res.vertexCount = mesh.vertexCount();
	res.triangleCount = mesh.triangleCount();
	res.bounds = mesh.bounds();

	for ( const auto& v : mesh.vertices ) {
		const float fields[12] = { v.px, v.py, v.pz, v.nx, v.ny, v.nz, v.tx, v.ty, v.tz, v.tw, v.u, v.v };
		for ( const float f : fields ) {
			if ( !std::isfinite( f ) ) {
				++res.nonFiniteCount;
			}
		}
	}

	if ( mesh.empty() ) {
		return res;
	}

	struct EdgeIncidence {
		uint32_t fwd = 0u;
		uint32_t rev = 0u;
	};
	std::unordered_map<uint64_t, EdgeIncidence> edges;
	edges.reserve( static_cast<size_t>( res.triangleCount ) * 2u );

	std::vector<uint8_t> vertUsed( mesh.vertices.size(), 0u );
	std::vector<std::vector<uint32_t>> vertTris( mesh.vertices.size() );
	uint32_t validTriangles = 0u;
	double vol6 = 0.0;
	double areaSum = 0.0;

	for ( uint32_t t = 0u; t < res.triangleCount; ++t ) {
		const uint32_t ia = mesh.indices[t * 3u + 0u];
		const uint32_t ib = mesh.indices[t * 3u + 1u];
		const uint32_t ic = mesh.indices[t * 3u + 2u];
		if ( ia >= mesh.vertices.size() || ib >= mesh.vertices.size() || ic >= mesh.vertices.size() ||
			 ia == ib || ib == ic || ic == ia ) {
			++res.degenerateTriangleCount;
			continue;
		}
		const D3 a = toD3( mesh.vertices[ia] );
		const D3 b = toD3( mesh.vertices[ib] );
		const D3 c = toD3( mesh.vertices[ic] );
		const double area = 0.5 * len( cross( b - a, c - a ) );
		if ( !std::isfinite( area ) || area <= minTriangleArea ) {
			++res.degenerateTriangleCount;
			continue;
		}

		++validTriangles;
		areaSum += area;
		vol6 += dot( a, cross( b, c ) );
		vertUsed[ia] = 1u;
		vertUsed[ib] = 1u;
		vertUsed[ic] = 1u;
		vertTris[ia].push_back( t );
		vertTris[ib].push_back( t );
		vertTris[ic].push_back( t );

		const std::array<std::pair<uint32_t, uint32_t>, 3> triEdges{
			std::pair<uint32_t, uint32_t>{ ia, ib },
			std::pair<uint32_t, uint32_t>{ ib, ic },
			std::pair<uint32_t, uint32_t>{ ic, ia },
		};
		for ( const auto& [u, v] : triEdges ) {
			auto& inc = edges[undirectedEdgeKey( u, v )];
			if ( u < v ) {
				++inc.fwd;
			} else {
				++inc.rev;
			}
		}
	}

	uint32_t usedVerts = 0u;
	for ( const uint8_t u : vertUsed ) {
		usedVerts += u;
	}

	bool consistentWinding = true;
	for ( const auto& [k, inc] : edges ) {
		(void)k;
		const uint32_t total = inc.fwd + inc.rev;
		if ( total == 1u ) {
			++res.boundaryEdgeCount;
		} else if ( total == 2u ) {
			if ( inc.fwd != 1u || inc.rev != 1u ) {
				++res.nonManifoldEdgeCount;
				consistentWinding = false;
			}
		} else if ( total > 2u ) {
			++res.nonManifoldEdgeCount;
			consistentWinding = false;
		}
	}

	// Verify vertex umbrella connectivity (detects pinch / bowtie non-manifold vertices).
	for ( uint32_t v = 0u; v < mesh.vertices.size(); ++v ) {
		const auto& incident = vertTris[v];
		if ( incident.size() <= 1u ) {
			continue;
		}
		std::vector<uint8_t> visited( incident.size(), 0u );
		std::vector<size_t> stack;
		stack.push_back( 0u );
		visited[0u] = 1u;
		size_t visitedCount = 1u;

		auto otherVerts = [&]( uint32_t triIdx ) -> std::pair<uint32_t, uint32_t> {
			const uint32_t i0 = mesh.indices[triIdx * 3u + 0u];
			const uint32_t i1 = mesh.indices[triIdx * 3u + 1u];
			const uint32_t i2 = mesh.indices[triIdx * 3u + 2u];
			if ( i0 == v ) {
				return { i1, i2 };
			}
			if ( i1 == v ) {
				return { i2, i0 };
			}
			return { i0, i1 };
		};

		while ( !stack.empty() ) {
			const size_t curIdx = stack.back();
			stack.pop_back();
			const auto [ca, cb] = otherVerts( incident[curIdx] );
			for ( size_t j = 0u; j < incident.size(); ++j ) {
				if ( visited[j] ) {
					continue;
				}
				const auto [oa, ob] = otherVerts( incident[j] );
				if ( oa == ca || oa == cb || ob == ca || ob == cb ) {
					visited[j] = 1u;
					++visitedCount;
					stack.push_back( j );
				}
			}
		}
		if ( visitedCount != incident.size() ) {
			++res.nonManifoldVertexCount;
		}
	}

	res.usedVertexCount = usedVerts;
	res.edgeCount = static_cast<uint32_t>( edges.size() );
	res.eulerCharacteristic = static_cast<int32_t>( usedVerts ) - static_cast<int32_t>( res.edgeCount ) +
							  static_cast<int32_t>( validTriangles );
	res.hasConsistentWinding = consistentWinding;
	res.isManifold = validTriangles > 0u && res.nonManifoldEdgeCount == 0u &&
					 res.nonManifoldVertexCount == 0u && res.nonFiniteCount == 0u;
	res.isWatertight = res.isManifold && res.boundaryEdgeCount == 0u && res.degenerateTriangleCount == 0u;
	res.signedVolume = vol6 / 6.0;
	res.surfaceArea = areaSum;
	return res;
}

struct CellHash3 {
	size_t operator()( const std::array<int64_t, 3>& k ) const noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( int64_t v : k ) {
			h ^= static_cast<uint64_t>( v );
			h *= 1099511628211ull;
		}
		return static_cast<size_t>( h );
	}
};

[[nodiscard]] inline ProceduralMesh weldVerticesImpl( const ProceduralMesh& in, double eps,
													  double minTriangleArea ) {
	if ( in.empty() ) {
		return ProceduralMesh{};
	}
	const double invCell = 1.0 / std::max( eps, 1e-12 );
	const double epsSq = eps * eps;

	std::unordered_map<std::array<int64_t, 3>, std::vector<uint32_t>, CellHash3> grid;
	grid.reserve( in.vertices.size() );

	std::vector<ProceduralVertexGpu> weldedVerts;
	std::vector<D3> weldedPos;
	weldedVerts.reserve( in.vertices.size() );
	weldedPos.reserve( in.vertices.size() );

	std::vector<uint32_t> remap( in.vertices.size(), kProceduralInvalidIndex );
	for ( uint32_t i = 0u; i < in.vertices.size(); ++i ) {
		const D3 p = toD3( in.vertices[i] );
		const int64_t gx = static_cast<int64_t>( std::floor( p.x * invCell ) );
		const int64_t gy = static_cast<int64_t>( std::floor( p.y * invCell ) );
		const int64_t gz = static_cast<int64_t>( std::floor( p.z * invCell ) );

		uint32_t match = kProceduralInvalidIndex;
		for ( int64_t dx = -1; dx <= 1; ++dx ) {
			for ( int64_t dy = -1; dy <= 1; ++dy ) {
				for ( int64_t dz = -1; dz <= 1; ++dz ) {
					const auto it = grid.find( { gx + dx, gy + dy, gz + dz } );
					if ( it == grid.end() ) {
						continue;
					}
					for ( const uint32_t cand : it->second ) {
						if ( lenSq( p - weldedPos[cand] ) <= epsSq ) {
							if ( cand < match ) {
								match = cand;
							}
						}
					}
				}
			}
		}

		if ( match != kProceduralInvalidIndex ) {
			remap[i] = match;
		} else {
			const uint32_t newId = static_cast<uint32_t>( weldedVerts.size() );
			weldedVerts.push_back( in.vertices[i] );
			weldedPos.push_back( p );
			grid[{ gx, gy, gz }].push_back( newId );
			remap[i] = newId;
		}
	}

	std::vector<uint32_t> rawIndices;
	rawIndices.reserve( in.indices.size() );
	const size_t nTri = in.indices.size() / 3u;
	for ( size_t t = 0u; t < nTri; ++t ) {
		const uint32_t ia = in.indices[t * 3u + 0u];
		const uint32_t ib = in.indices[t * 3u + 1u];
		const uint32_t ic = in.indices[t * 3u + 2u];
		if ( ia >= remap.size() || ib >= remap.size() || ic >= remap.size() ) {
			continue;
		}
		const uint32_t a = remap[ia];
		const uint32_t b = remap[ib];
		const uint32_t c = remap[ic];
		if ( a == b || b == c || c == a ) {
			continue;
		}
		const double area = 0.5 * len( cross( weldedPos[b] - weldedPos[a], weldedPos[c] - weldedPos[a] ) );
		if ( area <= minTriangleArea ) {
			continue;
		}
		rawIndices.push_back( a );
		rawIndices.push_back( b );
		rawIndices.push_back( c );
	}

	// Compact unused vertices deterministically.
	std::vector<uint32_t> compactMap( weldedVerts.size(), kProceduralInvalidIndex );
	ProceduralMesh out{};
	out.vertices.reserve( weldedVerts.size() );
	out.indices.reserve( rawIndices.size() );
	for ( const uint32_t idx : rawIndices ) {
		if ( compactMap[idx] == kProceduralInvalidIndex ) {
			compactMap[idx] = static_cast<uint32_t>( out.vertices.size() );
			out.vertices.push_back( weldedVerts[idx] );
		}
		out.indices.push_back( compactMap[idx] );
	}
	out.flags = in.flags;
	if ( !out.empty() ) {
		out.recomputeSmoothNormals();
		out.recomputeTangents();
	}
	return out;
}

// Capability 1: Exact BSP / Clipped-Polygon CSG Booleans

struct BspPlane {
	D3 n{ 0.0, 0.0, 1.0 };
	double d = 0.0;

	void flip() noexcept {
		n = -n;
		d = -d;
	}
};

struct BspPolygon {
	std::vector<D3> verts{};
	BspPlane plane{};

	void flip() noexcept {
		std::reverse( verts.begin(), verts.end() );
		plane.flip();
	}
};

[[nodiscard]] inline bool makeBspPlane( const std::vector<D3>& verts, BspPlane& outPlane ) noexcept {
	if ( verts.size() < 3u ) {
		return false;
	}
	D3 nSum{ 0.0, 0.0, 0.0 };
	for ( size_t i = 1u; i + 1u < verts.size(); ++i ) {
		nSum += cross( verts[i] - verts[0], verts[i + 1u] - verts[0] );
	}
	const double l = len( nSum );
	if ( !( l > kNormEps ) || !std::isfinite( l ) ) {
		return false;
	}
	outPlane.n = nSum / l;
	double dSum = 0.0;
	for ( const D3& p : verts ) {
		dSum += dot( outPlane.n, p );
	}
	outPlane.d = dSum / static_cast<double>( verts.size() );
	return true;
}

inline void splitBspPolygon( const BspPlane& plane, const BspPolygon& poly, double eps,
							 std::vector<BspPolygon>& coplanarFront, std::vector<BspPolygon>& coplanarBack,
							 std::vector<BspPolygon>& front, std::vector<BspPolygon>& back ) {
	constexpr uint8_t kCoplanar = 0u;
	constexpr uint8_t kFront = 1u;
	constexpr uint8_t kBack = 2u;
	constexpr uint8_t kSpanning = 3u;

	uint8_t polyType = 0u;
	std::vector<uint8_t> types( poly.verts.size(), kCoplanar );
	for ( size_t i = 0u; i < poly.verts.size(); ++i ) {
		const double t = dot( plane.n, poly.verts[i] ) - plane.d;
		const uint8_t vt = ( t < -eps ) ? kBack : ( ( t > eps ) ? kFront : kCoplanar );
		polyType |= vt;
		types[i] = vt;
	}

	switch ( polyType ) {
		case kCoplanar:
			if ( dot( plane.n, poly.plane.n ) >= 0.0 ) {
				coplanarFront.push_back( poly );
			} else {
				coplanarBack.push_back( poly );
			}
			return;
		case kFront:
			front.push_back( poly );
			return;
		case kBack:
			back.push_back( poly );
			return;
		case kSpanning:
		default:
			break;
	}

	const double dedupEpsSq = ( eps * 0.05 ) * ( eps * 0.05 );
	auto appendUnique = [dedupEpsSq]( std::vector<D3>& dst, D3 p ) {
		if ( !dst.empty() && lenSq( dst.back() - p ) <= dedupEpsSq ) {
			return;
		}
		dst.push_back( p );
	};

	std::vector<D3> fVerts;
	std::vector<D3> bVerts;
	const size_t n = poly.verts.size();
	fVerts.reserve( n + 1u );
	bVerts.reserve( n + 1u );

	for ( size_t i = 0u; i < n; ++i ) {
		const size_t j = ( i + 1u ) % n;
		const uint8_t ti = types[i];
		const uint8_t tj = types[j];
		const D3 vi = poly.verts[i];
		const D3 vj = poly.verts[j];
		if ( ti != kBack ) {
			appendUnique( fVerts, vi );
		}
		if ( ti != kFront ) {
			appendUnique( bVerts, vi );
		}
		if ( ( ti | tj ) == kSpanning ) {
			// Canonical endpoint order guarantees bit-identical intersection across opposite shared edges.
			const bool swapOrder = lexLess( vj, vi );
			const D3 p0 = swapOrder ? vj : vi;
			const D3 p1 = swapOrder ? vi : vj;
			const double denom = dot( plane.n, p1 - p0 );
			double t = 0.5;
			if ( std::abs( denom ) > kNormEps ) {
				t = std::clamp( ( plane.d - dot( plane.n, p0 ) ) / denom, 0.0, 1.0 );
			}
			const D3 mid = p0 + ( p1 - p0 ) * t;
			appendUnique( fVerts, mid );
			appendUnique( bVerts, mid );
		}
	}

	if ( fVerts.size() >= 2u && lenSq( fVerts.front() - fVerts.back() ) <= dedupEpsSq ) {
		fVerts.pop_back();
	}
	if ( bVerts.size() >= 2u && lenSq( bVerts.front() - bVerts.back() ) <= dedupEpsSq ) {
		bVerts.pop_back();
	}

	if ( fVerts.size() >= 3u ) {
		BspPolygon fp{ std::move( fVerts ), poly.plane };
		front.push_back( std::move( fp ) );
	}
	if ( bVerts.size() >= 3u ) {
		BspPolygon bp{ std::move( bVerts ), poly.plane };
		back.push_back( std::move( bp ) );
	}
}

struct BspNode {
	bool hasPlane = false;
	BspPlane plane{};
	std::unique_ptr<BspNode> front{};
	std::unique_ptr<BspNode> back{};
	std::vector<BspPolygon> polygons{};

	void invert() noexcept {
		for ( auto& p : polygons ) {
			p.flip();
		}
		if ( hasPlane ) {
			plane.flip();
		}
		if ( front ) {
			front->invert();
		}
		if ( back ) {
			back->invert();
		}
		std::swap( front, back );
	}

	[[nodiscard]] std::vector<BspPolygon> clipPolygons( const std::vector<BspPolygon>& input,
														double eps ) const {
		if ( !hasPlane ) {
			return input;
		}
		std::vector<BspPolygon> fList;
		std::vector<BspPolygon> bList;
		fList.reserve( input.size() );
		bList.reserve( input.size() );
		for ( const auto& p : input ) {
			splitBspPolygon( plane, p, eps, fList, bList, fList, bList );
		}
		if ( front ) {
			fList = front->clipPolygons( fList, eps );
		}
		if ( back ) {
			bList = back->clipPolygons( bList, eps );
		} else {
			bList.clear();
		}
		fList.insert( fList.end(), std::make_move_iterator( bList.begin() ),
					  std::make_move_iterator( bList.end() ) );
		return fList;
	}

	void clipTo( const BspNode& other, double eps ) {
		polygons = other.clipPolygons( polygons, eps );
		if ( front ) {
			front->clipTo( other, eps );
		}
		if ( back ) {
			back->clipTo( other, eps );
		}
	}

	void collectPolygons( std::vector<BspPolygon>& out ) const {
		out.insert( out.end(), polygons.begin(), polygons.end() );
		if ( front ) {
			front->collectPolygons( out );
		}
		if ( back ) {
			back->collectPolygons( out );
		}
	}

	[[nodiscard]] bool build( std::vector<BspPolygon> input, double eps, uint32_t depth, uint32_t maxDepth,
							  uint32_t& maxDepthReached ) {
		if ( input.empty() ) {
			return true;
		}
		maxDepthReached = std::max( maxDepthReached, depth );
		if ( depth >= maxDepth ) {
			return false;
		}

		if ( !hasPlane ) {
			// Deterministic balanced splitter selection over up to 16 strided candidates.
			constexpr size_t kMaxSplitterCandidates = 16u;
			const size_t n = input.size();
			const size_t stride = std::max<size_t>( 1u, n / kMaxSplitterCandidates );
			size_t bestIdx = 0u;
			size_t bestScore = std::numeric_limits<size_t>::max();
			size_t bestFront = 0u;
			size_t bestBack = 0u;
			for ( size_t ci = 0u; ci < n; ci += stride ) {
				const BspPlane& cand = input[ci].plane;
				size_t fCnt = 0u;
				size_t bCnt = 0u;
				size_t sCnt = 0u;
				for ( size_t j = 0u; j < n; ++j ) {
					uint8_t mask = 0u;
					for ( const D3& v : input[j].verts ) {
						const double d = dot( cand.n, v ) - cand.d;
						if ( d > eps ) {
							mask |= 1u;
						} else if ( d < -eps ) {
							mask |= 2u;
						}
					}
					if ( mask == 1u ) {
						++fCnt;
					} else if ( mask == 2u ) {
						++bCnt;
					} else if ( mask == 3u ) {
						++sCnt;
					}
				}
				const size_t balance = ( fCnt > bCnt ) ? ( fCnt - bCnt ) : ( bCnt - fCnt );
				const size_t score = sCnt * 4u + balance;
				if ( score < bestScore ) {
					bestScore = score;
					bestIdx = ci;
					bestFront = fCnt;
					bestBack = bCnt;
				}
			}
			BspPlane chosen = input[bestIdx].plane;
			if ( n > kMaxSplitterCandidates && ( bestFront == 0u || bestBack == 0u ) ) {
				// Convex/one-sided face sets degrade polygon-only BSPs to O(N) depth; bisect spatially.
				std::vector<D3> centroids;
				centroids.reserve( n );
				double bMin[3]{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(),
								std::numeric_limits<double>::max() };
				double bMax[3]{ -std::numeric_limits<double>::max(), -std::numeric_limits<double>::max(),
								-std::numeric_limits<double>::max() };
				for ( const auto& poly : input ) {
					D3 c{ 0.0, 0.0, 0.0 };
					for ( const D3& v : poly.verts ) {
						c += v;
					}
					c = c / static_cast<double>( poly.verts.size() );
					centroids.push_back( c );
					bMin[0] = std::min( bMin[0], c.x );
					bMin[1] = std::min( bMin[1], c.y );
					bMin[2] = std::min( bMin[2], c.z );
					bMax[0] = std::max( bMax[0], c.x );
					bMax[1] = std::max( bMax[1], c.y );
					bMax[2] = std::max( bMax[2], c.z );
				}
				const double ext[3]{ bMax[0] - bMin[0], bMax[1] - bMin[1], bMax[2] - bMin[2] };
				std::array<uint32_t, 3> axes{ 0u, 1u, 2u };
				std::sort( axes.begin(), axes.end(), [&]( uint32_t a, uint32_t b ) {
					if ( ext[a] != ext[b] ) {
						return ext[a] > ext[b];
					}
					return a < b;
				} );
				std::vector<double> axisCoords( n );
				for ( const uint32_t ax : axes ) {
					if ( ext[ax] <= eps * 4.0 ) {
						continue;
					}
					for ( size_t j = 0u; j < n; ++j ) {
						axisCoords[j] =
							( ax == 0u ) ? centroids[j].x : ( ( ax == 1u ) ? centroids[j].y : centroids[j].z );
					}
					std::sort( axisCoords.begin(), axisCoords.end() );
					const double med = axisCoords[n / 2u];
					size_t fCnt = 0u;
					size_t bCnt = 0u;
					size_t sCnt = 0u;
					for ( const auto& poly : input ) {
						uint8_t mask = 0u;
						for ( const D3& v : poly.verts ) {
							const double coord = ( ax == 0u ) ? v.x : ( ( ax == 1u ) ? v.y : v.z );
							const double d = coord - med;
							if ( d > eps ) {
								mask |= 1u;
							} else if ( d < -eps ) {
								mask |= 2u;
							}
						}
						if ( mask == 1u ) {
							++fCnt;
						} else if ( mask == 2u ) {
							++bCnt;
						} else if ( mask == 3u ) {
							++sCnt;
						}
					}
					if ( fCnt > 0u && bCnt > 0u && std::max( fCnt + sCnt, bCnt + sCnt ) < n ) {
						chosen.n = ( ax == 0u ) ? D3{ 1.0, 0.0, 0.0 }
												: ( ( ax == 1u ) ? D3{ 0.0, 1.0, 0.0 } : D3{ 0.0, 0.0, 1.0 } );
						chosen.d = med;
						break;
					}
				}
			}
			plane = chosen;
			hasPlane = true;
		}

		std::vector<BspPolygon> fList;
		std::vector<BspPolygon> bList;
		for ( const auto& p : input ) {
			splitBspPolygon( plane, p, eps, polygons, polygons, fList, bList );
		}
		if ( !fList.empty() ) {
			if ( !front ) {
				front = std::make_unique<BspNode>();
			}
			if ( !front->build( std::move( fList ), eps, depth + 1u, maxDepth, maxDepthReached ) ) {
				return false;
			}
		}
		if ( !bList.empty() ) {
			if ( !back ) {
				back = std::make_unique<BspNode>();
			}
			if ( !back->build( std::move( bList ), eps, depth + 1u, maxDepth, maxDepthReached ) ) {
				return false;
			}
		}
		return true;
	}
};

// Eliminates T-junctions on welded CSG triangle meshes so shared split edges match topologically.
[[nodiscard]] inline ProceduralMesh splitTJunctionsImpl( const ProceduralMesh& mesh, double eps,
														 double minTriangleArea ) {
	if ( mesh.empty() ) {
		return mesh;
	}
	const uint32_t nv = mesh.vertexCount();
	std::vector<D3> pos( nv );
	for ( uint32_t i = 0u; i < nv; ++i ) {
		pos[i] = toD3( mesh.vertices[i] );
	}

	const double epsSq = eps * eps;
	const uint32_t nTri = mesh.triangleCount();

	// Compute average edge length to size a fast spatial bucket grid over welded vertices.
	double edgeSum = 0.0;
	for ( uint32_t t = 0u; t < nTri; ++t ) {
		const D3 a = pos[mesh.indices[t * 3u + 0u]];
		const D3 b = pos[mesh.indices[t * 3u + 1u]];
		const D3 c = pos[mesh.indices[t * 3u + 2u]];
		edgeSum += len( b - a ) + len( c - b ) + len( a - c );
	}
	const double avgEdge = ( nTri > 0u ) ? ( edgeSum / static_cast<double>( nTri * 3u ) ) : 1.0;
	const double cellSize = std::max( avgEdge * 0.5, eps * 4.0 );
	const double invCell = 1.0 / cellSize;

	std::unordered_map<std::array<int64_t, 3>, std::vector<uint32_t>, CellHash3> buckets;
	buckets.reserve( nv );
	for ( uint32_t i = 0u; i < nv; ++i ) {
		const int64_t gx = static_cast<int64_t>( std::floor( pos[i].x * invCell ) );
		const int64_t gy = static_cast<int64_t>( std::floor( pos[i].y * invCell ) );
		const int64_t gz = static_cast<int64_t>( std::floor( pos[i].z * invCell ) );
		buckets[{ gx, gy, gz }].push_back( i );
	}

	std::unordered_map<uint64_t, std::vector<uint32_t>> edgeSplitCache;
	auto findInteriorVerticesOnEdge = [&]( uint32_t u, uint32_t v ) -> const std::vector<uint32_t>& {
		const uint64_t key = directedEdgeKey( u, v );
		auto it = edgeSplitCache.find( key );
		if ( it != edgeSplitCache.end() ) {
			return it->second;
		}
		std::vector<std::pair<double, uint32_t>> hits;
		const D3 pu = pos[u];
		const D3 pv = pos[v];
		const D3 dir = pv - pu;
		const double segLenSq = lenSq( dir );
		if ( segLenSq > epsSq ) {
			const int64_t minX =
				static_cast<int64_t>( std::floor( ( std::min( pu.x, pv.x ) - eps ) * invCell ) );
			const int64_t maxX =
				static_cast<int64_t>( std::floor( ( std::max( pu.x, pv.x ) + eps ) * invCell ) );
			const int64_t minY =
				static_cast<int64_t>( std::floor( ( std::min( pu.y, pv.y ) - eps ) * invCell ) );
			const int64_t maxY =
				static_cast<int64_t>( std::floor( ( std::max( pu.y, pv.y ) + eps ) * invCell ) );
			const int64_t minZ =
				static_cast<int64_t>( std::floor( ( std::min( pu.z, pv.z ) - eps ) * invCell ) );
			const int64_t maxZ =
				static_cast<int64_t>( std::floor( ( std::max( pu.z, pv.z ) + eps ) * invCell ) );

			const double tMargin = std::min( 0.01, eps / std::sqrt( segLenSq ) );
			for ( int64_t gx = minX; gx <= maxX; ++gx ) {
				for ( int64_t gy = minY; gy <= maxY; ++gy ) {
					for ( int64_t gz = minZ; gz <= maxZ; ++gz ) {
						const auto bit = buckets.find( { gx, gy, gz } );
						if ( bit == buckets.end() ) {
							continue;
						}
						for ( const uint32_t w : bit->second ) {
							if ( w == u || w == v ) {
								continue;
							}
							const double t = dot( pos[w] - pu, dir ) / segLenSq;
							if ( t <= tMargin || t >= 1.0 - tMargin ) {
								continue;
							}
							const D3 proj = pu + dir * t;
							if ( lenSq( pos[w] - proj ) <= epsSq ) {
								hits.emplace_back( t, w );
							}
						}
					}
				}
			}
			std::sort( hits.begin(), hits.end(), []( const auto& lhs, const auto& rhs ) {
				if ( lhs.first != rhs.first ) {
					return lhs.first < rhs.first;
				}
				return lhs.second < rhs.second;
			} );
		}
		std::vector<uint32_t> ordered;
		ordered.reserve( hits.size() );
		for ( const auto& [t, w] : hits ) {
			(void)t;
			ordered.push_back( w );
		}
		return edgeSplitCache.emplace( key, std::move( ordered ) ).first->second;
	};

	ProceduralMesh out{};
	out.vertices = mesh.vertices;
	out.indices.reserve( mesh.indices.size() );

	std::vector<uint32_t> loop;
	for ( uint32_t t = 0u; t < nTri; ++t ) {
		const uint32_t a = mesh.indices[t * 3u + 0u];
		const uint32_t b = mesh.indices[t * 3u + 1u];
		const uint32_t c = mesh.indices[t * 3u + 2u];
		const auto& sab = findInteriorVerticesOnEdge( a, b );
		const auto& sbc = findInteriorVerticesOnEdge( b, c );
		const auto& sca = findInteriorVerticesOnEdge( c, a );
		if ( sab.empty() && sbc.empty() && sca.empty() ) {
			out.indices.push_back( a );
			out.indices.push_back( b );
			out.indices.push_back( c );
			continue;
		}
		loop.clear();
		loop.push_back( a );
		loop.insert( loop.end(), sab.begin(), sab.end() );
		loop.push_back( b );
		loop.insert( loop.end(), sbc.begin(), sbc.end() );
		loop.push_back( c );
		loop.insert( loop.end(), sca.begin(), sca.end() );

		// Pick a triangle corner whose opposite edge has splits (or vertex a) to fan without collinear slivers.
		size_t pivotIdx = 0u;
		if ( !sab.empty() && sbc.empty() && sca.empty() ) {
			pivotIdx = loop.size() - 1u; // vertex c
		} else if ( !sbc.empty() && sab.empty() && sca.empty() ) {
			pivotIdx = 0u; // vertex a
		} else if ( !sca.empty() && sab.empty() && sbc.empty() ) {
			pivotIdx = 1u; // vertex b
		} else {
			// Multiple split edges: ear-clip convex loop skipping collinear triples.
			std::vector<uint32_t> poly = loop;
			const D3 refN = normalizeOr( cross( pos[b] - pos[a], pos[c] - pos[a] ) );
			size_t guard = poly.size() * poly.size() + 4u;
			while ( poly.size() > 3u && guard > 0u ) {
				--guard;
				bool clipped = false;
				for ( size_t i = 0u; i < poly.size(); ++i ) {
					const uint32_t p0 = poly[( i + poly.size() - 1u ) % poly.size()];
					const uint32_t p1 = poly[i];
					const uint32_t p2 = poly[( i + 1u ) % poly.size()];
					const D3 cr = cross( pos[p1] - pos[p0], pos[p2] - pos[p0] );
					const double area = 0.5 * len( cr );
					if ( area > minTriangleArea && dot( cr, refN ) > 0.0 ) {
						out.indices.push_back( p0 );
						out.indices.push_back( p1 );
						out.indices.push_back( p2 );
						poly.erase( poly.begin() + static_cast<std::ptrdiff_t>( i ) );
						clipped = true;
						break;
					}
				}
				if ( !clipped ) {
					break;
				}
			}
			if ( poly.size() == 3u ) {
				const double area =
					0.5 * len( cross( pos[poly[1]] - pos[poly[0]], pos[poly[2]] - pos[poly[0]] ) );
				if ( area > minTriangleArea ) {
					out.indices.push_back( poly[0] );
					out.indices.push_back( poly[1] );
					out.indices.push_back( poly[2] );
				}
			}
			continue;
		}

		const uint32_t pivot = loop[pivotIdx];
		const size_t m = loop.size();
		for ( size_t k = 1u; k + 1u < m; ++k ) {
			const uint32_t v1 = loop[( pivotIdx + k ) % m];
			const uint32_t v2 = loop[( pivotIdx + k + 1u ) % m];
			const double area = 0.5 * len( cross( pos[v1] - pos[pivot], pos[v2] - pos[pivot] ) );
			if ( area > minTriangleArea ) {
				out.indices.push_back( pivot );
				out.indices.push_back( v1 );
				out.indices.push_back( v2 );
			}
		}
	}

	// Cancel exact opposing duplicate triangles and drop exact duplicate triangles.
	struct TriKey {
		uint32_t a, b, c;
		bool operator<( const TriKey& o ) const noexcept {
			return std::tie( a, b, c ) < std::tie( o.a, o.b, o.c );
		}
	};
	std::map<TriKey, std::pair<int32_t, std::array<uint32_t, 3>>> triBalance;
	const size_t outTriCount = out.indices.size() / 3u;
	for ( size_t t = 0u; t < outTriCount; ++t ) {
		const uint32_t i0 = out.indices[t * 3u + 0u];
		const uint32_t i1 = out.indices[t * 3u + 1u];
		const uint32_t i2 = out.indices[t * 3u + 2u];
		std::array<uint32_t, 3> sorted{ i0, i1, i2 };
		int32_t sign = 1;
		if ( sorted[0] > sorted[1] ) {
			std::swap( sorted[0], sorted[1] );
			sign = -sign;
		}
		if ( sorted[1] > sorted[2] ) {
			std::swap( sorted[1], sorted[2] );
			sign = -sign;
		}
		if ( sorted[0] > sorted[1] ) {
			std::swap( sorted[0], sorted[1] );
			sign = -sign;
		}
		auto& entry = triBalance[TriKey{ sorted[0], sorted[1], sorted[2] }];
		entry.first += sign;
		entry.second = { i0, i1, i2 };
	}

	std::vector<uint32_t> compactMap( out.vertices.size(), kProceduralInvalidIndex );
	std::vector<ProceduralVertexGpu> compactVerts;
	compactVerts.reserve( out.vertices.size() );
	out.indices.clear();
	auto emitVertex = [&]( uint32_t origIdx ) -> uint32_t {
		if ( compactMap[origIdx] == kProceduralInvalidIndex ) {
			compactMap[origIdx] = static_cast<uint32_t>( compactVerts.size() );
			compactVerts.push_back( out.vertices[origIdx] );
		}
		return compactMap[origIdx];
	};
	for ( const auto& [key, val] : triBalance ) {
		if ( val.first > 0 ) {
			out.indices.push_back( emitVertex( key.a ) );
			out.indices.push_back( emitVertex( key.b ) );
			out.indices.push_back( emitVertex( key.c ) );
		} else if ( val.first < 0 ) {
			out.indices.push_back( emitVertex( key.a ) );
			out.indices.push_back( emitVertex( key.c ) );
			out.indices.push_back( emitVertex( key.b ) );
		}
	}
	out.vertices = std::move( compactVerts );

	if ( !out.empty() ) {
		out.recomputeSmoothNormals();
		out.recomputeTangents();
	}
	return out;
}

// Capability 2: Subdivision Surface Helpers (Loop & Catmull-Clark)

[[nodiscard]] inline double loopBeta( uint32_t valence ) noexcept {
	if ( valence == 3u ) {
		return 3.0 / 16.0;
	}
	const double n = static_cast<double>( valence );
	const double c = 0.375 + 0.25 * std::cos( kTwoPi / n );
	return ( 0.625 - c * c ) / n;
}

inline void computeLoopLimitNormals( ProceduralMesh& mesh,
									 const std::unordered_map<uint64_t, float>& creaseMap ) {
	const uint32_t nv = mesh.vertexCount();
	const uint32_t nTri = mesh.triangleCount();
	mesh.recomputeSmoothNormals();
	if ( nv == 0u || nTri == 0u ) {
		return;
	}

	std::vector<std::unordered_map<uint32_t, uint32_t>> nextAround( nv );
	std::vector<uint32_t> triDegree( nv, 0u );
	std::vector<uint32_t> sharpDegree( nv, 0u );
	std::unordered_map<uint64_t, uint32_t> edgeCount;
	edgeCount.reserve( static_cast<size_t>( nTri ) * 2u );

	for ( uint32_t t = 0u; t < nTri; ++t ) {
		const uint32_t a = mesh.indices[t * 3u + 0u];
		const uint32_t b = mesh.indices[t * 3u + 1u];
		const uint32_t c = mesh.indices[t * 3u + 2u];
		if ( a >= nv || b >= nv || c >= nv ) {
			continue;
		}
		++edgeCount[undirectedEdgeKey( a, b )];
		++edgeCount[undirectedEdgeKey( b, c )];
		++edgeCount[undirectedEdgeKey( c, a )];
		nextAround[a][b] = c;
		nextAround[b][c] = a;
		nextAround[c][a] = b;
		++triDegree[a];
		++triDegree[b];
		++triDegree[c];
	}

	for ( const auto& [ek, cnt] : edgeCount ) {
		const bool isBoundary = ( cnt == 1u );
		const auto cit = creaseMap.find( ek );
		const bool isCrease = ( cit != creaseMap.end() && cit->second > 0.0f );
		if ( isBoundary || isCrease ) {
			const uint32_t u = static_cast<uint32_t>( ek >> 32u );
			const uint32_t v = static_cast<uint32_t>( ek & 0xffffffffu );
			if ( u < nv ) {
				++sharpDegree[u];
			}
			if ( v < nv ) {
				++sharpDegree[v];
			}
		}
	}

	for ( uint32_t v = 0u; v < nv; ++v ) {
		if ( sharpDegree[v] >= 2u || triDegree[v] < 3u || nextAround[v].size() != triDegree[v] ) {
			continue;
		}
		uint32_t startNb = kProceduralInvalidIndex;
		for ( const auto& [nb, nxt] : nextAround[v] ) {
			(void)nxt;
			if ( nb < startNb ) {
				startNb = nb;
			}
		}
		std::vector<uint32_t> ring;
		ring.reserve( triDegree[v] );
		uint32_t cur = startNb;
		bool closed = true;
		for ( uint32_t step = 0u; step < triDegree[v]; ++step ) {
			if ( cur >= nv ) {
				closed = false;
				break;
			}
			ring.push_back( cur );
			const auto it = nextAround[v].find( cur );
			if ( it == nextAround[v].end() ) {
				closed = false;
				break;
			}
			cur = it->second;
		}
		if ( !closed || cur != startNb || ring.size() != triDegree[v] ) {
			continue;
		}

		const double invN = kTwoPi / static_cast<double>( ring.size() );
		D3 t1{ 0.0, 0.0, 0.0 };
		D3 t2{ 0.0, 0.0, 0.0 };
		for ( size_t j = 0u; j < ring.size(); ++j ) {
			const double angle = invN * static_cast<double>( j );
			const D3 p = toD3( mesh.vertices[ring[j]] );
			t1 += p * std::cos( angle );
			t2 += p * std::sin( angle );
		}
		D3 limitN =
			normalizeOr( cross( t1, t2 ), D3{ mesh.vertices[v].nx, mesh.vertices[v].ny, mesh.vertices[v].nz } );
		const D3 smoothN{ mesh.vertices[v].nx, mesh.vertices[v].ny, mesh.vertices[v].nz };
		if ( dot( limitN, smoothN ) < 0.0 ) {
			limitN = -limitN;
		}
		mesh.vertices[v].nx = static_cast<float>( limitN.x );
		mesh.vertices[v].ny = static_cast<float>( limitN.y );
		mesh.vertices[v].nz = static_cast<float>( limitN.z );
	}
	mesh.flags |= kProcFlagHasNormals;
}

inline void computeCatmullClarkLimitNormals( PolygonMesh& mesh,
											 const std::unordered_map<uint64_t, float>& creaseMap ) {
	const uint32_t nv = mesh.vertexCount();
	const uint32_t nf = mesh.faceCount();
	mesh.normals.assign( nv, Vec3{ 0.0f, 0.0f, 1.0f } );
	if ( nv == 0u || nf == 0u || mesh.faceOffsets.size() < 2u ) {
		return;
	}

	// Baseline area-weighted face normals for orientation & crease/corner fallback.
	std::vector<D3> avgNorm( nv, D3{ 0.0, 0.0, 0.0 } );
	std::vector<std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>>> quadFan( nv );
	std::vector<uint32_t> faceDeg( nv, 0u );
	std::vector<uint8_t> allQuadsAround( nv, 1u );
	std::unordered_map<uint64_t, uint32_t> edgeCount;

	for ( uint32_t f = 0u; f < nf; ++f ) {
		const uint32_t begin = mesh.faceOffsets[f];
		const uint32_t end = mesh.faceOffsets[f + 1u];
		if ( begin > end || static_cast<size_t>( end ) > mesh.faceIndices.size() ) {
			continue;
		}
		const uint32_t cnt = end - begin;
		if ( cnt < 3u ) {
			continue;
		}
		bool faceValid = true;
		for ( uint32_t k = 0u; k < cnt; ++k ) {
			if ( mesh.faceIndices[begin + k] >= nv ) {
				faceValid = false;
				break;
			}
		}
		if ( !faceValid ) {
			continue;
		}
		D3 fn{ 0.0, 0.0, 0.0 };
		const D3 p0 = toD3( mesh.positions[mesh.faceIndices[begin]] );
		for ( uint32_t k = 1u; k + 1u < cnt; ++k ) {
			const D3 p1 = toD3( mesh.positions[mesh.faceIndices[begin + k]] );
			const D3 p2 = toD3( mesh.positions[mesh.faceIndices[begin + k + 1u]] );
			fn += cross( p1 - p0, p2 - p0 );
		}
		for ( uint32_t k = 0u; k < cnt; ++k ) {
			const uint32_t vk = mesh.faceIndices[begin + k];
			const uint32_t vNext = mesh.faceIndices[begin + ( k + 1u ) % cnt];
			const uint32_t vPrev = mesh.faceIndices[begin + ( k + cnt - 1u ) % cnt];
			avgNorm[vk] += fn;
			++faceDeg[vk];
			++edgeCount[undirectedEdgeKey( vk, vNext )];
			if ( cnt == 4u ) {
				const uint32_t vDiag = mesh.faceIndices[begin + ( k + 2u ) % 4u];
				quadFan[vk][vNext] = { vPrev, vDiag };
			} else {
				allQuadsAround[vk] = 0u;
			}
		}
	}

	std::vector<uint32_t> sharpDegree( nv, 0u );
	for ( const auto& [ek, cnt] : edgeCount ) {
		const bool isBoundary = ( cnt == 1u );
		const auto cit = creaseMap.find( ek );
		const bool isCrease = ( cit != creaseMap.end() && cit->second > 0.0f );
		if ( isBoundary || isCrease ) {
			const uint32_t u = static_cast<uint32_t>( ek >> 32u );
			const uint32_t v = static_cast<uint32_t>( ek & 0xffffffffu );
			if ( u < nv ) {
				++sharpDegree[u];
			}
			if ( v < nv ) {
				++sharpDegree[v];
			}
		}
	}

	for ( uint32_t v = 0u; v < nv; ++v ) {
		const D3 fallbackN = normalizeOr( avgNorm[v] );
		mesh.normals[v] = toVec3( fallbackN );
		if ( !allQuadsAround[v] || sharpDegree[v] >= 2u || faceDeg[v] < 3u ||
			 quadFan[v].size() != faceDeg[v] ) {
			continue;
		}
		uint32_t startEdge = kProceduralInvalidIndex;
		for ( const auto& [eNb, pairInfo] : quadFan[v] ) {
			(void)pairInfo;
			if ( eNb < startEdge ) {
				startEdge = eNb;
			}
		}
		std::vector<uint32_t> edgeRing;
		std::vector<uint32_t> diagRing;
		edgeRing.reserve( faceDeg[v] );
		diagRing.reserve( faceDeg[v] );

		uint32_t cur = startEdge;
		bool closed = true;
		for ( uint32_t step = 0u; step < faceDeg[v]; ++step ) {
			const auto it = quadFan[v].find( cur );
			if ( it == quadFan[v].end() || cur >= nv || it->second.second >= nv ) {
				closed = false;
				break;
			}
			edgeRing.push_back( cur );
			diagRing.push_back( it->second.second );
			cur = it->second.first;
		}
		if ( !closed || cur != startEdge || edgeRing.size() != faceDeg[v] ) {
			continue;
		}

		// Exact Catmull-Clark subdominant Fourier left-eigenvector tangent stencil for valence n.
		const double n = static_cast<double>( edgeRing.size() );
		const double theta = kTwoPi / n;
		const double a = 0.375 + 0.125 * std::cos( theta );
		const double b = 0.125 * std::cos( 0.5 * theta );
		const double disc = ( a - 0.25 ) * ( a - 0.25 ) + 16.0 * b * b;
		const double lam = 0.5 * ( a + 0.25 + std::sqrt( std::max( 0.0, disc ) ) );
		const double uE = 4.0 * b;
		const double uC = lam - a;

		D3 t1{ 0.0, 0.0, 0.0 };
		D3 t2{ 0.0, 0.0, 0.0 };
		for ( size_t j = 0u; j < edgeRing.size(); ++j ) {
			const double angE = theta * static_cast<double>( j );
			const double angC = theta * ( static_cast<double>( j ) + 0.5 );
			const D3 pe = toD3( mesh.positions[edgeRing[j]] );
			const D3 pc = toD3( mesh.positions[diagRing[j]] );
			t1 += pe * ( uE * std::cos( angE ) ) + pc * ( uC * std::cos( angC ) );
			t2 += pe * ( uE * std::sin( angE ) ) + pc * ( uC * std::sin( angC ) );
		}
		D3 limitN = normalizeOr( cross( t1, t2 ), fallbackN );
		if ( dot( limitN, fallbackN ) < 0.0 ) {
			limitN = -limitN;
		}
		mesh.normals[v] = toVec3( limitN );
	}
}

// Capability 3: Cox-de Boor NURBS Basis, Derivatives & Boehm Knot Insertion

[[nodiscard]] inline bool validateKnotVector( uint32_t degree, uint32_t ctrlCount,
											  const std::vector<double>& knots ) noexcept {
	if ( degree == 0u || ctrlCount < degree + 1u ) {
		return false;
	}
	if ( knots.size() != static_cast<size_t>( ctrlCount ) + static_cast<size_t>( degree ) + 1u ) {
		return false;
	}
	for ( size_t i = 0u; i < knots.size(); ++i ) {
		if ( !std::isfinite( knots[i] ) ) {
			return false;
		}
		if ( i > 0u && knots[i] < knots[i - 1u] ) {
			return false;
		}
	}
	return knots[ctrlCount] > knots[degree];
}

[[nodiscard]] inline uint32_t findNurbsSpan( uint32_t nLastCtrl, uint32_t p, double u,
											 const std::vector<double>& U ) noexcept {
	if ( u >= U[nLastCtrl + 1u] ) {
		uint32_t span = nLastCtrl;
		while ( span > p && U[span] >= U[nLastCtrl + 1u] ) {
			--span;
		}
		return span;
	}
	if ( u <= U[p] ) {
		uint32_t span = p;
		while ( span < nLastCtrl && U[span + 1u] <= U[p] ) {
			++span;
		}
		return span;
	}
	uint32_t lo = p;
	uint32_t hi = nLastCtrl + 1u;
	uint32_t mid = ( lo + hi ) / 2u;
	while ( u < U[mid] || u >= U[mid + 1u] ) {
		if ( u < U[mid] ) {
			hi = mid;
		} else {
			lo = mid;
		}
		mid = ( lo + hi ) / 2u;
	}
	return mid;
}

// Piegl & Tiller Algorithm A2.3: evaluates basis functions N and derivatives up to order dMax.
inline void dersBasisFuns( uint32_t span, double u, uint32_t p, uint32_t dMax, const std::vector<double>& U,
						   std::vector<double>& outDers ) {
	const size_t stride = static_cast<size_t>( p ) + 1u;
	outDers.assign( ( static_cast<size_t>( dMax ) + 1u ) * stride, 0.0 );

	std::vector<double> ndu( stride * stride, 0.0 );
	std::vector<double> left( stride, 0.0 );
	std::vector<double> right( stride, 0.0 );
	ndu[0] = 1.0;

	for ( uint32_t j = 1u; j <= p; ++j ) {
		left[j] = u - U[span + 1u - j];
		right[j] = U[span + j] - u;
		double saved = 0.0;
		for ( uint32_t r = 0u; r < j; ++r ) {
			ndu[j * stride + r] = right[r + 1u] + left[j - r];
			const double denom = ndu[j * stride + r];
			const double temp =
				( std::abs( denom ) > kNormEps ) ? ( ndu[r * stride + ( j - 1u )] / denom ) : 0.0;
			ndu[r * stride + j] = saved + right[r + 1u] * temp;
			saved = left[j - r] * temp;
		}
		ndu[j * stride + j] = saved;
	}

	for ( uint32_t j = 0u; j <= p; ++j ) {
		outDers[j] = ndu[j * stride + p];
	}

	if ( dMax == 0u ) {
		return;
	}

	std::vector<double> a( 2u * stride, 0.0 );
	for ( uint32_t r = 0u; r <= p; ++r ) {
		uint32_t s1 = 0u;
		uint32_t s2 = 1u;
		a[0] = 1.0;
		for ( uint32_t k = 1u; k <= dMax; ++k ) {
			double d = 0.0;
			const int32_t rk = static_cast<int32_t>( r ) - static_cast<int32_t>( k );
			const int32_t pk = static_cast<int32_t>( p ) - static_cast<int32_t>( k );
			if ( static_cast<int32_t>( r ) >= static_cast<int32_t>( k ) ) {
				const double denom =
					ndu[( static_cast<size_t>( pk ) + 1u ) * stride + static_cast<size_t>( rk )];
				a[s2 * stride + 0u] = ( std::abs( denom ) > kNormEps ) ? ( a[s1 * stride + 0u] / denom ) : 0.0;
				d = a[s2 * stride + 0u] * ndu[static_cast<size_t>( rk ) * stride + static_cast<size_t>( pk )];
			}
			const uint32_t j1 = ( rk >= -1 ) ? 1u : static_cast<uint32_t>( -rk );
			const uint32_t j2 = ( static_cast<int32_t>( r ) - 1 <= pk ) ? ( k - 1u ) : ( p - r );
			for ( uint32_t j = j1; j <= j2; ++j ) {
				const double denom = ndu[( static_cast<size_t>( pk ) + 1u ) * stride +
										 static_cast<size_t>( rk + static_cast<int32_t>( j ) )];
				a[s2 * stride + j] = ( std::abs( denom ) > kNormEps )
										 ? ( ( a[s1 * stride + j] - a[s1 * stride + ( j - 1u )] ) / denom )
										 : 0.0;
				d += a[s2 * stride + j] * ndu[static_cast<size_t>( rk + static_cast<int32_t>( j ) ) * stride +
											  static_cast<size_t>( pk )];
			}
			if ( static_cast<int32_t>( r ) <= pk ) {
				const double denom = ndu[( static_cast<size_t>( pk ) + 1u ) * stride + r];
				a[s2 * stride + k] =
					( std::abs( denom ) > kNormEps ) ? ( -a[s1 * stride + ( k - 1u )] / denom ) : 0.0;
				d += a[s2 * stride + k] * ndu[r * stride + static_cast<size_t>( pk )];
			}
			outDers[k * stride + r] = d;
			std::swap( s1, s2 );
		}
	}

	uint32_t factor = p;
	for ( uint32_t k = 1u; k <= dMax; ++k ) {
		for ( uint32_t j = 0u; j <= p; ++j ) {
			outDers[k * stride + j] *= static_cast<double>( factor );
		}
		if ( p > k ) {
			factor *= ( p - k );
		}
	}
}

[[nodiscard]] inline D4 toHomogeneous( const NurbsControlPoint& cp ) noexcept {
	return { cp.x * cp.w, cp.y * cp.w, cp.z * cp.w, cp.w };
}

[[nodiscard]] inline NurbsControlPoint fromHomogeneous( D4 h ) noexcept {
	const double invW = ( std::abs( h.w ) > kNormEps ) ? ( 1.0 / h.w ) : 1.0;
	return { h.x * invW, h.y * invW, h.z * invW, h.w };
}

// Piegl & Tiller Algorithm A5.1 (Boehm knot insertion on a 1D rational control point sequence).
inline void insertKnot1D( uint32_t p, const std::vector<double>& U, const std::vector<NurbsControlPoint>& PwIn,
						  double uNew, uint32_t rTimes, std::vector<double>& UOut,
						  std::vector<NurbsControlPoint>& PwOut ) {
	const uint32_t np = static_cast<uint32_t>( PwIn.size() ) - 1u;
	const uint32_t k = findNurbsSpan( np, p, uNew, U );
	uint32_t s = 0u;
	for ( const double kv : U ) {
		if ( std::abs( kv - uNew ) <= 1e-12 ) {
			++s;
		}
	}
	const uint32_t r = ( s < p ) ? std::min( rTimes, p - s ) : 0u;
	if ( r == 0u ) {
		UOut = U;
		PwOut = PwIn;
		return;
	}

	const uint32_t mp = np + p + 1u;
	UOut.resize( static_cast<size_t>( mp ) + 1u + static_cast<size_t>( r ) );
	for ( uint32_t i = 0u; i <= k; ++i ) {
		UOut[i] = U[i];
	}
	for ( uint32_t i = 1u; i <= r; ++i ) {
		UOut[k + i] = uNew;
	}
	for ( uint32_t i = k + 1u; i <= mp; ++i ) {
		UOut[i + r] = U[i];
	}

	std::vector<D4> P( PwIn.size() );
	for ( size_t i = 0u; i < PwIn.size(); ++i ) {
		P[i] = toHomogeneous( PwIn[i] );
	}
	std::vector<D4> Q( PwIn.size() + r );
	std::vector<D4> R( static_cast<size_t>( p ) + 1u );

	for ( uint32_t i = 0u; i <= k - p; ++i ) {
		Q[i] = P[i];
	}
	for ( uint32_t i = k - s; i <= np; ++i ) {
		Q[i + r] = P[i];
	}
	for ( uint32_t i = 0u; i <= p - s; ++i ) {
		R[i] = P[k - p + i];
	}

	uint32_t L = k - p;
	for ( uint32_t j = 1u; j <= r; ++j ) {
		L = k - p + j;
		for ( uint32_t i = 0u; i <= p - j - s; ++i ) {
			const double denom = U[i + k + 1u] - U[L + i];
			const double alpha = ( std::abs( denom ) > kNormEps ) ? ( ( uNew - U[L + i] ) / denom ) : 0.0;
			R[i] = R[i + 1u] * alpha + R[i] * ( 1.0 - alpha );
		}
		Q[L] = R[0];
		Q[k + r - j - s] = R[p - j - s];
	}
	for ( uint32_t i = L + 1u; i < k - s; ++i ) {
		Q[i] = R[i - L];
	}

	PwOut.resize( Q.size() );
	for ( size_t i = 0u; i < Q.size(); ++i ) {
		PwOut[i] = fromHomogeneous( Q[i] );
	}
}

// Capability 4: Hermite Dual-Contouring QEF (Givens QR + Truncated Jacobi SVD)

class QefSolver {
	double r_[4][4]{};
	D3 massSum_{ 0.0, 0.0, 0.0 };
	uint32_t count_ = 0u;

	void givensAddRow( double row[4] ) noexcept {
		for ( uint32_t c = 0u; c < 4u; ++c ) {
			const double x = row[c];
			if ( std::abs( x ) <= kNormEps ) {
				continue;
			}
			const double diag = r_[c][c];
			const double hyp = std::hypot( diag, x );
			const double cosG = diag / hyp;
			const double sinG = x / hyp;
			r_[c][c] = hyp;
			row[c] = 0.0;
			for ( uint32_t j = c + 1u; j < 4u; ++j ) {
				const double rcj = r_[c][j];
				const double rj = row[j];
				r_[c][j] = cosG * rcj + sinG * rj;
				row[j] = -sinG * rcj + cosG * rj;
			}
		}
	}

public:
	void addPlane( D3 p, D3 n ) noexcept {
		massSum_ += p;
		++count_;
		double row[4]{ n.x, n.y, n.z, dot( n, p ) };
		givensAddRow( row );
	}

	[[nodiscard]] double evaluateError( D3 x ) const noexcept {
		double err = r_[3][3] * r_[3][3];
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			const double res = r_[i][0] * x.x + r_[i][1] * x.y + r_[i][2] * x.z - r_[i][3];
			err += res * res;
		}
		return err;
	}

	[[nodiscard]] bool solve( D3 cellMin, D3 cellMax, double clampMargin, double svdTol, D3& outPos,
							  double& outResidual, bool& outClamped ) const noexcept {
		outClamped = false;
		if ( count_ == 0u ) {
			outPos = ( cellMin + cellMax ) * 0.5;
			outResidual = 0.0;
			return false;
		}
		const D3 massPoint = massSum_ / static_cast<double>( count_ );

		// Form shifted normal equations centered at massPoint: A^T A (x - m) = A^T (b - A m).
		double ata[3][3]{};
		double atb[3]{ 0.0, 0.0, 0.0 };
		for ( uint32_t k = 0u; k < 3u; ++k ) {
			const double rhsShift =
				r_[k][3] - ( r_[k][0] * massPoint.x + r_[k][1] * massPoint.y + r_[k][2] * massPoint.z );
			for ( uint32_t i = 0u; i < 3u; ++i ) {
				atb[i] += r_[k][i] * rhsShift;
				for ( uint32_t j = 0u; j < 3u; ++j ) {
					ata[i][j] += r_[k][i] * r_[k][j];
				}
			}
		}

		const Eigen3 eig = symmetricJacobi3x3( ata );
		const double maxEval = std::max(
			{ std::abs( eig.values[0] ), std::abs( eig.values[1] ), std::abs( eig.values[2] ), 0.0 } );
		const double thresh = svdTol * std::max( 1.0, maxEval );

		const D3 rhsVec{ atb[0], atb[1], atb[2] };
		D3 delta{ 0.0, 0.0, 0.0 };
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			if ( eig.values[i] > thresh ) {
				delta += eig.vectors[i] * ( dot( eig.vectors[i], rhsVec ) / eig.values[i] );
			}
		}

		D3 candidate = massPoint + delta;
		const D3 ext = cellMax - cellMin;
		const D3 lo = cellMin - ext * clampMargin;
		const D3 hi = cellMax + ext * clampMargin;

		auto inBox = [&]( D3 p ) noexcept {
			constexpr double kBoxEps = 1e-12;
			return p.x >= lo.x - kBoxEps && p.x <= hi.x + kBoxEps && p.y >= lo.y - kBoxEps &&
				   p.y <= hi.y + kBoxEps && p.z >= lo.z - kBoxEps && p.z <= hi.z + kBoxEps;
		};

		if ( !isFiniteD3( candidate ) || !inBox( candidate ) ) {
			outClamped = true;
			const D3 clamped{
				std::clamp( isFiniteD3( candidate ) ? candidate.x : massPoint.x, lo.x, hi.x ),
				std::clamp( isFiniteD3( candidate ) ? candidate.y : massPoint.y, lo.y, hi.y ),
				std::clamp( isFiniteD3( candidate ) ? candidate.z : massPoint.z, lo.z, hi.z ),
			};
			// Also test ray-segment intersection from massPoint to unconstrained candidate against cell AABB.
			D3 rayCand = clamped;
			if ( isFiniteD3( candidate ) && inBox( massPoint ) ) {
				const D3 d = candidate - massPoint;
				double tMax = 1.0;
				auto slab = [&]( double origin, double dir, double bLo, double bHi ) {
					if ( std::abs( dir ) > kNormEps ) {
						const double bound = ( dir > 0.0 ) ? bHi : bLo;
						tMax = std::min( tMax, ( bound - origin ) / dir );
					}
				};
				slab( massPoint.x, d.x, lo.x, hi.x );
				slab( massPoint.y, d.y, lo.y, hi.y );
				slab( massPoint.z, d.z, lo.z, hi.z );
				tMax = std::clamp( tMax, 0.0, 1.0 );
				rayCand = {
					std::clamp( massPoint.x + d.x * tMax, lo.x, hi.x ),
					std::clamp( massPoint.y + d.y * tMax, lo.y, hi.y ),
					std::clamp( massPoint.z + d.z * tMax, lo.z, hi.z ),
				};
			}
			const double errClamped = evaluateError( clamped );
			const double errRay = evaluateError( rayCand );
			const double errMass = evaluateError( massPoint );
			candidate = clamped;
			double bestErr = errClamped;
			if ( errRay < bestErr ) {
				candidate = rayCand;
				bestErr = errRay;
			}
			if ( inBox( massPoint ) && errMass < bestErr ) {
				candidate = massPoint;
			}
		}

		outPos = candidate;
		outResidual = evaluateError( outPos );
		return true;
	}
};

// Capability 5: Automatic UV Unwrapping (Planar + LSCM) & Skyline Packing

struct ChartUvEvaluation {
	bool valid = false;
	std::vector<D2> localUvs{};
	double areaDistortion = 1e9;
	double angleDistortion = 1e9;
	double width = 0.0;
	double height = 0.0;
};

struct ChartLocalTopology {
	std::vector<uint32_t> triIndices{};
	std::vector<uint32_t> localVertToOrig{};
	std::vector<std::array<uint32_t, 3>> localTris{};
	std::vector<uint32_t> boundaryLocalVerts{};
	D3 avgNormal{ 0.0, 0.0, 1.0 };
	double surfaceArea3D = 0.0;
};

[[nodiscard]] inline ChartLocalTopology buildChartTopology( const ProceduralMesh& mesh,
															const std::vector<uint32_t>& chartTris ) {
	ChartLocalTopology topo{};
	topo.triIndices = chartTris;
	std::unordered_map<uint32_t, uint32_t> origToLocal;
	origToLocal.reserve( chartTris.size() * 2u );
	topo.localTris.reserve( chartTris.size() );

	std::unordered_map<uint64_t, uint32_t> localEdgeCounts;
	localEdgeCounts.reserve( chartTris.size() * 2u );

	D3 nSum{ 0.0, 0.0, 0.0 };
	for ( const uint32_t t : chartTris ) {
		std::array<uint32_t, 3> lt{};
		for ( uint32_t k = 0u; k < 3u; ++k ) {
			const uint32_t orig = mesh.indices[t * 3u + k];
			auto it = origToLocal.find( orig );
			if ( it == origToLocal.end() ) {
				const uint32_t lid = static_cast<uint32_t>( topo.localVertToOrig.size() );
				origToLocal.emplace( orig, lid );
				topo.localVertToOrig.push_back( orig );
				lt[k] = lid;
			} else {
				lt[k] = it->second;
			}
		}
		topo.localTris.push_back( lt );
		++localEdgeCounts[undirectedEdgeKey( lt[0], lt[1] )];
		++localEdgeCounts[undirectedEdgeKey( lt[1], lt[2] )];
		++localEdgeCounts[undirectedEdgeKey( lt[2], lt[0] )];

		const D3 a = toD3( mesh.vertices[topo.localVertToOrig[lt[0]]] );
		const D3 b = toD3( mesh.vertices[topo.localVertToOrig[lt[1]]] );
		const D3 c = toD3( mesh.vertices[topo.localVertToOrig[lt[2]]] );
		const D3 cr = cross( b - a, c - a );
		nSum += cr;
		topo.surfaceArea3D += 0.5 * len( cr );
	}
	topo.avgNormal = normalizeOr( nSum );

	std::vector<uint8_t> isBoundary( topo.localVertToOrig.size(), 0u );
	for ( const auto& [ek, cnt] : localEdgeCounts ) {
		if ( cnt == 1u ) {
			isBoundary[static_cast<uint32_t>( ek >> 32u )] = 1u;
			isBoundary[static_cast<uint32_t>( ek & 0xffffffffu )] = 1u;
		}
	}
	for ( uint32_t i = 0u; i < isBoundary.size(); ++i ) {
		if ( isBoundary[i] ) {
			topo.boundaryLocalVerts.push_back( i );
		}
	}
	return topo;
}

inline void orthonormalBasisFromNormal( D3 n, D3& outT, D3& outB ) noexcept {
	const D3 axis =
		( std::abs( n.x ) <= std::abs( n.y ) && std::abs( n.x ) <= std::abs( n.z ) )
			? D3{ 1.0, 0.0, 0.0 }
			: ( ( std::abs( n.y ) <= std::abs( n.z ) ) ? D3{ 0.0, 1.0, 0.0 } : D3{ 0.0, 0.0, 1.0 } );
	outT = normalizeOr( cross( axis, n ), { 1.0, 0.0, 0.0 } );
	outB = normalizeOr( cross( n, outT ), { 0.0, 1.0, 0.0 } );
}

// Normalizes UV chart to exact 3D surface area, PCA-aligns its bounding box, and evaluates distortion.
[[nodiscard]] inline ChartUvEvaluation
finalizeAndScoreChartUvs( const ProceduralMesh& mesh, const ChartLocalTopology& topo, std::vector<D2> rawUvs ) {
	ChartUvEvaluation eval{};
	if ( rawUvs.size() != topo.localVertToOrig.size() || topo.localTris.empty() ) {
		return eval;
	}
	for ( const D2& p : rawUvs ) {
		if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) ) {
			return eval;
		}
	}

	// Ensure overall positive winding in UV space; reject any individually flipped triangles.
	double uvAreaSum = 0.0;
	for ( const auto& lt : topo.localTris ) {
		const D2 a = rawUvs[lt[0]];
		const D2 b = rawUvs[lt[1]];
		const D2 c = rawUvs[lt[2]];
		uvAreaSum += 0.5 * ( ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x ) );
	}
	if ( std::abs( uvAreaSum ) <= kNormEps ) {
		return eval;
	}
	if ( uvAreaSum < 0.0 ) {
		for ( D2& p : rawUvs ) {
			p.x = -p.x;
		}
		uvAreaSum = -uvAreaSum;
	}

	// Scale uniformly so chart 2D UV area equals its true 3D surface area (uniform texel density).
	const double scaleToWorldArea = std::sqrt( std::max( topo.surfaceArea3D, kNormEps ) / uvAreaSum );
	for ( D2& p : rawUvs ) {
		p = p * scaleToWorldArea;
	}

	// Rotate into 2D PCA principal axes for compact rectangular packing.
	D2 mean{ 0.0, 0.0 };
	for ( const D2& p : rawUvs ) {
		mean = mean + p;
	}
	mean = mean * ( 1.0 / static_cast<double>( rawUvs.size() ) );
	double cxx = 0.0;
	double cxy = 0.0;
	double cyy = 0.0;
	for ( const D2& p : rawUvs ) {
		const D2 d = p - mean;
		cxx += d.x * d.x;
		cxy += d.x * d.y;
		cyy += d.y * d.y;
	}
	const double angle = 0.5 * std::atan2( 2.0 * cxy, cxx - cyy );
	const double ca = std::cos( -angle );
	const double sa = std::sin( -angle );
	double minU = std::numeric_limits<double>::max();
	double minV = std::numeric_limits<double>::max();
	double maxU = -std::numeric_limits<double>::max();
	double maxV = -std::numeric_limits<double>::max();
	for ( D2& p : rawUvs ) {
		const D2 d = p - mean;
		p = { ca * d.x - sa * d.y, sa * d.x + ca * d.y };
		minU = std::min( minU, p.x );
		minV = std::min( minV, p.y );
		maxU = std::max( maxU, p.x );
		maxV = std::max( maxV, p.y );
	}
	for ( D2& p : rawUvs ) {
		p.x -= minU;
		p.y -= minV;
	}

	// Compute exact per-triangle Jacobian singular values (angle & area distortion) + flip guard.
	double weightedAngle = 0.0;
	double weightedArea = 0.0;
	double total3D = 0.0;
	for ( const auto& lt : topo.localTris ) {
		const D3 p0 = toD3( mesh.vertices[topo.localVertToOrig[lt[0]]] );
		const D3 p1 = toD3( mesh.vertices[topo.localVertToOrig[lt[1]]] );
		const D3 p2 = toD3( mesh.vertices[topo.localVertToOrig[lt[2]]] );
		const D3 e1 = p1 - p0;
		const D3 e2 = p2 - p0;
		const double e1Len = len( e1 );
		const double area3D = 0.5 * len( cross( e1, e2 ) );
		if ( e1Len <= kNormEps || area3D <= kNormEps ) {
			continue;
		}

		// Local isometric 2D coordinates of 3D triangle.
		const double x1 = e1Len;
		const double x2 = dot( e2, e1 ) / e1Len;
		const double y2 = ( 2.0 * area3D ) / e1Len;

		const D2 q0 = rawUvs[lt[0]];
		const D2 q1 = rawUvs[lt[1]];
		const D2 q2 = rawUvs[lt[2]];
		const double du1 = q1.x - q0.x;
		const double dv1 = q1.y - q0.y;
		const double du2 = q2.x - q0.x;
		const double dv2 = q2.y - q0.y;
		const double uvArea = 0.5 * ( du1 * dv2 - dv1 * du2 );
		if ( uvArea <= kNormEps ) {
			return eval; // Flipped or collapsed triangle in UV space.
		}

		// 2x2 Jacobian J mapping isometric 3D frame (x, y) -> UV (u, v).
		const double j00 = du1 / x1;
		const double j10 = dv1 / x1;
		const double j01 = ( du2 - j00 * x2 ) / y2;
		const double j11 = ( dv2 - j10 * x2 ) / y2;

		// Singular values of 2x2 J from J^T J.
		const double g00 = j00 * j00 + j10 * j10;
		const double g11 = j01 * j01 + j11 * j11;
		const double g01 = j00 * j01 + j10 * j11;
		const double tr = g00 + g11;
		const double disc = std::sqrt( std::max( 0.0, ( g00 - g11 ) * ( g00 - g11 ) + 4.0 * g01 * g01 ) );
		const double sMax = std::sqrt( std::max( kNormEps, 0.5 * ( tr + disc ) ) );
		const double sMin = std::sqrt( std::max( kNormEps, 0.5 * ( tr - disc ) ) );

		const double angDist = sMax / sMin;
		const double areaRatio = uvArea / area3D;
		const double areaDist = ( areaRatio >= 1.0 ) ? areaRatio : ( 1.0 / std::max( areaRatio, kNormEps ) );

		weightedAngle += angDist * area3D;
		weightedArea += areaDist * area3D;
		total3D += area3D;
	}

	if ( total3D <= kNormEps ) {
		return eval;
	}
	eval.valid = true;
	eval.localUvs = std::move( rawUvs );
	eval.angleDistortion = weightedAngle / total3D;
	eval.areaDistortion = weightedArea / total3D;
	eval.width = std::max( maxU - minU, 1e-5 );
	eval.height = std::max( maxV - minV, 1e-5 );
	return eval;
}

[[nodiscard]] inline ChartUvEvaluation projectChartPlanar( const ProceduralMesh& mesh,
														   const ChartLocalTopology& topo ) {
	D3 tangent{};
	D3 bitangent{};
	orthonormalBasisFromNormal( topo.avgNormal, tangent, bitangent );
	std::vector<D2> uvs( topo.localVertToOrig.size() );
	for ( size_t i = 0u; i < topo.localVertToOrig.size(); ++i ) {
		const D3 p = toD3( mesh.vertices[topo.localVertToOrig[i]] );
		uvs[i] = { dot( p, tangent ), dot( p, bitangent ) };
	}
	return finalizeAndScoreChartUvs( mesh, topo, std::move( uvs ) );
}

// Matrix-free Least Squares Conformal Maps (Levy et al. 2002) solved via Conjugate Gradient.
[[nodiscard]] inline ChartUvEvaluation projectChartLscm( const ProceduralMesh& mesh,
														 const ChartLocalTopology& topo, uint32_t maxIterations,
														 double convEps ) {
	const size_t nv = topo.localVertToOrig.size();
	if ( nv < 3u || topo.boundaryLocalVerts.size() < 2u ) {
		return ChartUvEvaluation{};
	}
	if ( nv == 3u ) {
		return projectChartPlanar( mesh, topo );
	}

	// Pin the two farthest boundary vertices (deterministic tie-break by local vertex index).
	uint32_t pinA = topo.boundaryLocalVerts[0];
	uint32_t pinB = topo.boundaryLocalVerts[1];
	double bestDistSq = -1.0;
	for ( size_t i = 0u; i < topo.boundaryLocalVerts.size(); ++i ) {
		const uint32_t va = topo.boundaryLocalVerts[i];
		const D3 pa = toD3( mesh.vertices[topo.localVertToOrig[va]] );
		for ( size_t j = i + 1u; j < topo.boundaryLocalVerts.size(); ++j ) {
			const uint32_t vb = topo.boundaryLocalVerts[j];
			const D3 pb = toD3( mesh.vertices[topo.localVertToOrig[vb]] );
			const double dSq = lenSq( pb - pa );
			if ( dSq > bestDistSq ) {
				bestDistSq = dSq;
				pinA = va;
				pinB = vb;
			}
		}
	}
	if ( bestDistSq <= kNormEps ) {
		return ChartUvEvaluation{};
	}

	D3 tangent{};
	D3 bitangent{};
	orthonormalBasisFromNormal( topo.avgNormal, tangent, bitangent );

	std::vector<D2> initUv( nv );
	for ( size_t i = 0u; i < nv; ++i ) {
		const D3 p = toD3( mesh.vertices[topo.localVertToOrig[i]] );
		initUv[i] = { dot( p, tangent ), dot( p, bitangent ) };
	}

	// Precompute per-triangle conformal Cauchy-Riemann weights W_k = (dx, dy) / sqrt(2 * area).
	struct TriWeights {
		uint32_t v[3];
		double wx[3];
		double wy[3];
	};
	std::vector<TriWeights> twList;
	twList.reserve( topo.localTris.size() );
	for ( const auto& lt : topo.localTris ) {
		const D3 p0 = toD3( mesh.vertices[topo.localVertToOrig[lt[0]]] );
		const D3 p1 = toD3( mesh.vertices[topo.localVertToOrig[lt[1]]] );
		const D3 p2 = toD3( mesh.vertices[topo.localVertToOrig[lt[2]]] );
		const D3 e1 = p1 - p0;
		const D3 e2 = p2 - p0;
		const double e1Len = len( e1 );
		const double area2 = len( cross( e1, e2 ) );
		if ( e1Len <= kNormEps || area2 <= kNormEps ) {
			continue;
		}
		const double x0 = 0.0;
		const double y0 = 0.0;
		const double x1 = e1Len;
		const double y1 = 0.0;
		const double x2 = dot( e2, e1 ) / e1Len;
		const double y2 = area2 / e1Len;
		const double invScale = 1.0 / std::sqrt( area2 );

		TriWeights tw{};
		tw.v[0] = lt[0];
		tw.v[1] = lt[1];
		tw.v[2] = lt[2];
		tw.wx[0] = ( x2 - x1 ) * invScale;
		tw.wy[0] = ( y2 - y1 ) * invScale;
		tw.wx[1] = ( x0 - x2 ) * invScale;
		tw.wy[1] = ( y0 - y2 ) * invScale;
		tw.wx[2] = ( x1 - x0 ) * invScale;
		tw.wy[2] = ( y1 - y0 ) * invScale;
		twList.push_back( tw );
	}
	if ( twList.empty() ) {
		return ChartUvEvaluation{};
	}

	// Map unpinned vertices into compact CG vector [u_0, v_0, u_1, v_1, ...].
	std::vector<int32_t> freeSlot( nv, -1 );
	uint32_t freeCount = 0u;
	for ( uint32_t i = 0u; i < nv; ++i ) {
		if ( i != pinA && i != pinB ) {
			freeSlot[i] = static_cast<int32_t>( freeCount++ );
		}
	}
	const size_t dim = static_cast<size_t>( freeCount ) * 2u;
	if ( dim == 0u ) {
		return finalizeAndScoreChartUvs( mesh, topo, std::move( initUv ) );
	}

	auto applyMtM = [&]( const std::vector<double>& x, std::vector<double>& out ) {
		out.assign( dim, 0.0 );
		for ( const auto& tw : twList ) {
			double re = 0.0;
			double im = 0.0;
			for ( uint32_t a = 0u; a < 3u; ++a ) {
				const int32_t slot = freeSlot[tw.v[a]];
				if ( slot < 0 ) {
					continue;
				}
				const double ua = x[static_cast<size_t>( slot ) * 2u + 0u];
				const double va = x[static_cast<size_t>( slot ) * 2u + 1u];
				re += tw.wx[a] * ua - tw.wy[a] * va;
				im += tw.wx[a] * va + tw.wy[a] * ua;
			}
			for ( uint32_t a = 0u; a < 3u; ++a ) {
				const int32_t slot = freeSlot[tw.v[a]];
				if ( slot < 0 ) {
					continue;
				}
				out[static_cast<size_t>( slot ) * 2u + 0u] += tw.wx[a] * re + tw.wy[a] * im;
				out[static_cast<size_t>( slot ) * 2u + 1u] += -tw.wy[a] * re + tw.wx[a] * im;
			}
		}
	};

	// Build RHS b = -M_f^T (M_p x_p).
	std::vector<double> rhs( dim, 0.0 );
	for ( const auto& tw : twList ) {
		double reP = 0.0;
		double imP = 0.0;
		for ( uint32_t a = 0u; a < 3u; ++a ) {
			if ( freeSlot[tw.v[a]] >= 0 ) {
				continue;
			}
			const double ua = initUv[tw.v[a]].x;
			const double va = initUv[tw.v[a]].y;
			reP += tw.wx[a] * ua - tw.wy[a] * va;
			imP += tw.wx[a] * va + tw.wy[a] * ua;
		}
		for ( uint32_t a = 0u; a < 3u; ++a ) {
			const int32_t slot = freeSlot[tw.v[a]];
			if ( slot < 0 ) {
				continue;
			}
			rhs[static_cast<size_t>( slot ) * 2u + 0u] -= tw.wx[a] * reP + tw.wy[a] * imP;
			rhs[static_cast<size_t>( slot ) * 2u + 1u] -= -tw.wy[a] * reP + tw.wx[a] * imP;
		}
	}

	std::vector<double> x( dim, 0.0 );
	for ( uint32_t i = 0u; i < nv; ++i ) {
		if ( freeSlot[i] >= 0 ) {
			x[static_cast<size_t>( freeSlot[i] ) * 2u + 0u] = initUv[i].x;
			x[static_cast<size_t>( freeSlot[i] ) * 2u + 1u] = initUv[i].y;
		}
	}

	std::vector<double> ax;
	applyMtM( x, ax );
	std::vector<double> r( dim, 0.0 );
	double rDotR = 0.0;
	for ( size_t i = 0u; i < dim; ++i ) {
		r[i] = rhs[i] - ax[i];
		rDotR += r[i] * r[i];
	}
	std::vector<double> pDir = r;
	std::vector<double> ap;

	const double tolSq = convEps * convEps * std::max( 1.0, rDotR );
	for ( uint32_t iter = 0u; iter < maxIterations && rDotR > tolSq; ++iter ) {
		applyMtM( pDir, ap );
		double pDotAp = 0.0;
		for ( size_t i = 0u; i < dim; ++i ) {
			pDotAp += pDir[i] * ap[i];
		}
		if ( pDotAp <= kNormEps ) {
			break;
		}
		const double alpha = rDotR / pDotAp;
		double nextRDotR = 0.0;
		for ( size_t i = 0u; i < dim; ++i ) {
			x[i] += alpha * pDir[i];
			r[i] -= alpha * ap[i];
			nextRDotR += r[i] * r[i];
		}
		if ( nextRDotR <= tolSq ) {
			break;
		}
		const double beta = nextRDotR / rDotR;
		for ( size_t i = 0u; i < dim; ++i ) {
			pDir[i] = r[i] + beta * pDir[i];
		}
		rDotR = nextRDotR;
	}

	std::vector<D2> solvedUv = initUv;
	for ( uint32_t i = 0u; i < nv; ++i ) {
		if ( freeSlot[i] >= 0 ) {
			solvedUv[i] = {
				x[static_cast<size_t>( freeSlot[i] ) * 2u + 0u],
				x[static_cast<size_t>( freeSlot[i] ) * 2u + 1u],
			};
		}
	}
	return finalizeAndScoreChartUvs( mesh, topo, std::move( solvedUv ) );
}

struct SkylineSegment {
	double x = 0.0;
	double y = 0.0;
	double width = 1.0;
};

struct PackedRectPlacement {
	uint32_t chartIdx = 0u;
	double x = 0.0;
	double y = 0.0;
	double w = 0.0;
	double h = 0.0;
	bool rotated = false;
};

[[nodiscard]] inline bool trySkylinePack( const std::vector<std::pair<double, double>>& chartDims,
										  const std::vector<uint32_t>& order, double scale, double gutter,
										  std::vector<PackedRectPlacement>& outPlacements ) {
	std::vector<SkylineSegment> sky{ SkylineSegment{ 0.0, 0.0, 1.0 } };
	outPlacements.clear();
	outPlacements.reserve( order.size() );

	constexpr double kPackEps = 1e-12;
	for ( const uint32_t ci : order ) {
		const double rw0 = chartDims[ci].first * scale + gutter;
		const double rh0 = chartDims[ci].second * scale + gutter;

		bool found = false;
		double bestTop = std::numeric_limits<double>::max();
		double bestY = std::numeric_limits<double>::max();
		double bestX = std::numeric_limits<double>::max();
		double chosenW = rw0;
		double chosenH = rh0;
		bool chosenRot = false;

		for ( int rot = 0; rot < 2; ++rot ) {
			const double rw = ( rot == 0 ) ? rw0 : rh0;
			const double rh = ( rot == 0 ) ? rh0 : rw0;
			if ( rw > 1.0 + kPackEps || rh > 1.0 + kPackEps ) {
				continue;
			}
			for ( size_t s = 0u; s < sky.size(); ++s ) {
				const double x0 = sky[s].x;
				const double x1 = x0 + rw;
				if ( x1 > 1.0 + kPackEps ) {
					continue;
				}
				double yMax = 0.0;
				for ( size_t k = s; k < sky.size(); ++k ) {
					if ( sky[k].x >= x1 - kPackEps ) {
						break;
					}
					yMax = std::max( yMax, sky[k].y );
				}
				const double yTop = yMax + rh;
				if ( yTop <= 1.0 + kPackEps ) {
					if ( yTop < bestTop - kPackEps ||
						 ( std::abs( yTop - bestTop ) <= kPackEps &&
						   ( yMax < bestY - kPackEps ||
							 ( std::abs( yMax - bestY ) <= kPackEps && x0 < bestX ) ) ) ) {
						found = true;
						bestTop = yTop;
						bestY = yMax;
						bestX = x0;
						chosenW = rw;
						chosenH = rh;
						chosenRot = ( rot == 1 );
					}
				}
			}
		}

		if ( !found ) {
			return false;
		}

		outPlacements.push_back( PackedRectPlacement{ ci, bestX, bestY, chosenW, chosenH, chosenRot } );

		// Update skyline by replacing span [bestX, bestX + chosenW] with height bestTop.
		const double spanStart = bestX;
		const double spanEnd = std::min( 1.0, bestX + chosenW );
		std::vector<SkylineSegment> nextSky;
		nextSky.reserve( sky.size() + 2u );
		bool inserted = false;
		for ( const auto& seg : sky ) {
			const double segStart = seg.x;
			const double segEnd = seg.x + seg.width;
			if ( segEnd <= spanStart + kPackEps ) {
				nextSky.push_back( seg );
			} else if ( segStart >= spanEnd - kPackEps ) {
				if ( !inserted ) {
					nextSky.push_back( SkylineSegment{ spanStart, bestTop, spanEnd - spanStart } );
					inserted = true;
				}
				nextSky.push_back( seg );
			} else {
				if ( segStart < spanStart - kPackEps ) {
					nextSky.push_back( SkylineSegment{ segStart, seg.y, spanStart - segStart } );
				}
				if ( !inserted ) {
					nextSky.push_back( SkylineSegment{ spanStart, bestTop, spanEnd - spanStart } );
					inserted = true;
				}
				if ( segEnd > spanEnd + kPackEps ) {
					nextSky.push_back( SkylineSegment{ spanEnd, seg.y, segEnd - spanEnd } );
				}
			}
		}
		if ( !inserted ) {
			nextSky.push_back( SkylineSegment{ spanStart, bestTop, spanEnd - spanStart } );
		}

		// Merge contiguous equal-height skyline segments.
		sky.clear();
		for ( const auto& seg : nextSky ) {
			if ( seg.width <= kPackEps ) {
				continue;
			}
			if ( !sky.empty() && std::abs( sky.back().y - seg.y ) <= kPackEps ) {
				sky.back().width += seg.width;
			} else {
				sky.push_back( seg );
			}
		}
	}
	return true;
}

// Capability 6: Garland-Heckbert Symmetric 4x4 Quadric Matrix

struct SymMat4 {
	double m[10]{};

	constexpr SymMat4() noexcept = default;

	static constexpr SymMat4 fromPlane( double a, double b, double c, double d ) noexcept {
		SymMat4 q{};
		q.m[0] = a * a;
		q.m[1] = a * b;
		q.m[2] = a * c;
		q.m[3] = a * d;
		q.m[4] = b * b;
		q.m[5] = b * c;
		q.m[6] = b * d;
		q.m[7] = c * c;
		q.m[8] = c * d;
		q.m[9] = d * d;
		return q;
	}

	[[nodiscard]] constexpr SymMat4 operator+( const SymMat4& o ) const noexcept {
		SymMat4 r{};
		for ( int i = 0; i < 10; ++i ) {
			r.m[i] = m[i] + o.m[i];
		}
		return r;
	}

	constexpr SymMat4& operator+=( const SymMat4& o ) noexcept {
		for ( int i = 0; i < 10; ++i ) {
			m[i] += o.m[i];
		}
		return *this;
	}

	[[nodiscard]] constexpr SymMat4 operator*( double s ) const noexcept {
		SymMat4 r{};
		for ( int i = 0; i < 10; ++i ) {
			r.m[i] = m[i] * s;
		}
		return r;
	}

	[[nodiscard]] constexpr double evaluate( D3 p ) const noexcept {
		const double val = m[0] * p.x * p.x + 2.0 * m[1] * p.x * p.y + 2.0 * m[2] * p.x * p.z +
						   2.0 * m[3] * p.x + m[4] * p.y * p.y + 2.0 * m[5] * p.y * p.z + 2.0 * m[6] * p.y +
						   m[7] * p.z * p.z + 2.0 * m[8] * p.z + m[9];
		return ( val > 0.0 ) ? val : 0.0;
	}

	[[nodiscard]] bool solveOptimalPoint( D3& out ) const noexcept {
		double a[3][4]{
			{ m[0], m[1], m[2], -m[3] },
			{ m[1], m[4], m[5], -m[6] },
			{ m[2], m[5], m[7], -m[8] },
		};
		for ( int col = 0; col < 3; ++col ) {
			int pivot = col;
			double best = std::abs( a[col][col] );
			for ( int row = col + 1; row < 3; ++row ) {
				if ( std::abs( a[row][col] ) > best ) {
					best = std::abs( a[row][col] );
					pivot = row;
				}
			}
			if ( best <= 1e-12 ) {
				return false;
			}
			if ( pivot != col ) {
				for ( int j = col; j < 4; ++j ) {
					std::swap( a[col][j], a[pivot][j] );
				}
			}
			const double invDiag = 1.0 / a[col][col];
			for ( int row = col + 1; row < 3; ++row ) {
				const double f = a[row][col] * invDiag;
				for ( int j = col + 1; j < 4; ++j ) {
					a[row][j] -= f * a[col][j];
				}
			}
		}
		double sol[3]{ 0.0, 0.0, 0.0 };
		for ( int row = 2; row >= 0; --row ) {
			double rhs = a[row][3];
			for ( int j = row + 1; j < 3; ++j ) {
				rhs -= a[row][j] * sol[j];
			}
			sol[row] = rhs / a[row][row];
		}
		out = { sol[0], sol[1], sol[2] };
		return isFiniteD3( out );
	}
};

} // namespace proc_detail

// Deterministic Analytic Primitive & NURBS Constructors

[[nodiscard]] inline PolygonMesh makeBoxQuadMesh( Vec3 center, Vec3 halfExtents ) {
	PolygonMesh m{};
	const float hx = std::abs( halfExtents.x );
	const float hy = std::abs( halfExtents.y );
	const float hz = std::abs( halfExtents.z );
	m.positions = {
		{ center.x - hx, center.y - hy, center.z - hz }, // 0
		{ center.x + hx, center.y - hy, center.z - hz }, // 1
		{ center.x + hx, center.y + hy, center.z - hz }, // 2
		{ center.x - hx, center.y + hy, center.z - hz }, // 3
		{ center.x - hx, center.y - hy, center.z + hz }, // 4
		{ center.x + hx, center.y - hy, center.z + hz }, // 5
		{ center.x + hx, center.y + hy, center.z + hz }, // 6
		{ center.x - hx, center.y + hy, center.z + hz }, // 7
	};
	// Outward CCW faces.
	m.faceIndices = {
		0u, 3u, 2u, 1u, // -Z
		4u, 5u, 6u, 7u, // +Z
		0u, 1u, 5u, 4u, // -Y
		2u, 3u, 7u, 6u, // +Y
		0u, 4u, 7u, 3u, // -X
		1u, 2u, 6u, 5u, // +X
	};
	m.faceOffsets = { 0u, 4u, 8u, 12u, 16u, 20u, 24u };
	return m;
}

[[nodiscard]] inline ProceduralMesh makeBoxMesh( Vec3 center, Vec3 halfExtents ) {
	ProceduralMesh m = makeBoxQuadMesh( center, halfExtents ).toTriangleMesh( false );
	m.flags |= kProcFlagWatertight | kProcFlagManifold;
	return m;
}

[[nodiscard]] inline ProceduralMesh makeIcoSphereMesh( Vec3 center, float radius, uint32_t subdivisions ) {
	const double phi = 0.5 * ( 1.0 + std::sqrt( 5.0 ) );
	std::vector<proc_detail::D3> verts = {
		{ -1.0, phi, 0.0 }, { 1.0, phi, 0.0 }, { -1.0, -phi, 0.0 }, { 1.0, -phi, 0.0 },
		{ 0.0, -1.0, phi }, { 0.0, 1.0, phi }, { 0.0, -1.0, -phi }, { 0.0, 1.0, -phi },
		{ phi, 0.0, -1.0 }, { phi, 0.0, 1.0 }, { -phi, 0.0, -1.0 }, { -phi, 0.0, 1.0 },
	};
	for ( auto& v : verts ) {
		v = proc_detail::normalizeOr( v );
	}
	std::vector<std::array<uint32_t, 3>> tris = {
		{ 0u, 11u, 5u }, { 0u, 5u, 1u },  { 0u, 1u, 7u },	{ 0u, 7u, 10u }, { 0u, 10u, 11u },
		{ 1u, 5u, 9u },	 { 5u, 11u, 4u }, { 11u, 10u, 2u }, { 10u, 7u, 6u }, { 7u, 1u, 8u },
		{ 3u, 9u, 4u },	 { 3u, 4u, 2u },  { 3u, 2u, 6u },	{ 3u, 6u, 8u },	 { 3u, 8u, 9u },
		{ 4u, 9u, 5u },	 { 2u, 4u, 11u }, { 6u, 2u, 10u },	{ 8u, 6u, 7u },	 { 9u, 8u, 1u },
	};

	const uint32_t clampedSubs = std::min( subdivisions, 6u );
	for ( uint32_t s = 0u; s < clampedSubs; ++s ) {
		std::unordered_map<uint64_t, uint32_t> midpointCache;
		midpointCache.reserve( tris.size() * 2u );
		auto midpoint = [&]( uint32_t a, uint32_t b ) -> uint32_t {
			const uint64_t key = proc_detail::undirectedEdgeKey( a, b );
			auto it = midpointCache.find( key );
			if ( it != midpointCache.end() ) {
				return it->second;
			}
			const uint32_t id = static_cast<uint32_t>( verts.size() );
			verts.push_back( proc_detail::normalizeOr( ( verts[a] + verts[b] ) * 0.5 ) );
			midpointCache.emplace( key, id );
			return id;
		};

		std::vector<std::array<uint32_t, 3>> nextTris;
		nextTris.reserve( tris.size() * 4u );
		for ( const auto& t : tris ) {
			const uint32_t ab = midpoint( t[0], t[1] );
			const uint32_t bc = midpoint( t[1], t[2] );
			const uint32_t ca = midpoint( t[2], t[0] );
			nextTris.push_back( { t[0], ab, ca } );
			nextTris.push_back( { t[1], bc, ab } );
			nextTris.push_back( { t[2], ca, bc } );
			nextTris.push_back( { ab, bc, ca } );
		}
		tris = std::move( nextTris );
	}

	ProceduralMesh mesh{};
	mesh.vertices.resize( verts.size() );
	const double r = static_cast<double>( std::abs( radius ) );
	for ( size_t i = 0u; i < verts.size(); ++i ) {
		const auto& n = verts[i];
		mesh.vertices[i].px = static_cast<float>( center.x + n.x * r );
		mesh.vertices[i].py = static_cast<float>( center.y + n.y * r );
		mesh.vertices[i].pz = static_cast<float>( center.z + n.z * r );
		mesh.vertices[i].nx = static_cast<float>( n.x );
		mesh.vertices[i].ny = static_cast<float>( n.y );
		mesh.vertices[i].nz = static_cast<float>( n.z );
	}
	mesh.indices.reserve( tris.size() * 3u );
	for ( const auto& t : tris ) {
		mesh.indices.push_back( t[0] );
		mesh.indices.push_back( t[1] );
		mesh.indices.push_back( t[2] );
	}
	mesh.flags = kProcFlagWatertight | kProcFlagManifold | kProcFlagHasNormals;
	mesh.recomputeTangents();
	return mesh;
}

[[nodiscard]] inline PolygonMesh makeTorusQuadMesh( float majorRadius, float minorRadius, uint32_t majorSegs,
													uint32_t minorSegs ) {
	const uint32_t nMaj = std::max( majorSegs, 3u );
	const uint32_t nMin = std::max( minorSegs, 3u );
	const double R = static_cast<double>( std::abs( majorRadius ) );
	const double r = static_cast<double>( std::abs( minorRadius ) );

	PolygonMesh mesh{};
	mesh.positions.reserve( static_cast<size_t>( nMaj ) * static_cast<size_t>( nMin ) );
	for ( uint32_t i = 0u; i < nMaj; ++i ) {
		const double phi = proc_detail::kTwoPi * static_cast<double>( i ) / static_cast<double>( nMaj );
		const double cp = std::cos( phi );
		const double sp = std::sin( phi );
		for ( uint32_t j = 0u; j < nMin; ++j ) {
			const double theta = proc_detail::kTwoPi * static_cast<double>( j ) / static_cast<double>( nMin );
			const double ct = std::cos( theta );
			const double st = std::sin( theta );
			const double rad = R + r * ct;
			mesh.positions.push_back( Vec3{
				static_cast<float>( rad * cp ),
				static_cast<float>( rad * sp ),
				static_cast<float>( r * st ),
			} );
		}
	}

	const uint32_t nFaces = nMaj * nMin;
	mesh.faceOffsets.reserve( static_cast<size_t>( nFaces ) + 1u );
	mesh.faceIndices.reserve( static_cast<size_t>( nFaces ) * 4u );
	mesh.faceOffsets.push_back( 0u );
	for ( uint32_t i = 0u; i < nMaj; ++i ) {
		const uint32_t iNext = ( i + 1u ) % nMaj;
		for ( uint32_t j = 0u; j < nMin; ++j ) {
			const uint32_t jNext = ( j + 1u ) % nMin;
			const uint32_t v00 = i * nMin + j;
			const uint32_t v10 = iNext * nMin + j;
			const uint32_t v11 = iNext * nMin + jNext;
			const uint32_t v01 = i * nMin + jNext;
			mesh.faceIndices.push_back( v00 );
			mesh.faceIndices.push_back( v10 );
			mesh.faceIndices.push_back( v11 );
			mesh.faceIndices.push_back( v01 );
			mesh.faceOffsets.push_back( static_cast<uint32_t>( mesh.faceIndices.size() ) );
		}
	}
	return mesh;
}

// Exact 9-control-point quadratic rational NURBS circle of radius R in the XY plane.
[[nodiscard]] inline NurbsCurve makeNurbsCircle( double radius ) {
	const double r = std::abs( radius );
	const double w = proc_detail::kInvSqrt2;
	NurbsCurve c{};
	c.degree = 2u;
	c.knots = { 0.0, 0.0, 0.0, 0.25, 0.25, 0.5, 0.5, 0.75, 0.75, 1.0, 1.0, 1.0 };
	c.controlPoints = {
		{ r, 0.0, 0.0, 1.0 },  { r, r, 0.0, w },	  { 0.0, r, 0.0, 1.0 },
		{ -r, r, 0.0, w },	   { -r, 0.0, 0.0, 1.0 }, { -r, -r, 0.0, w },
		{ 0.0, -r, 0.0, 1.0 }, { r, -r, 0.0, w },	  { r, 0.0, 0.0, 1.0 },
	};
	return c;
}

// Exact rational quadratic NURBS cylinder (radius R, height H centered at z=0).
[[nodiscard]] inline NurbsSurface makeNurbsCylinder( double radius, double height ) {
	const NurbsCurve circle = makeNurbsCircle( radius );
	const double hz = 0.5 * std::abs( height );
	NurbsSurface s{};
	s.degreeU = 2u;
	s.degreeV = 1u;
	s.countU = static_cast<uint32_t>( circle.controlPoints.size() );
	s.countV = 2u;
	s.knotsU = circle.knots;
	s.knotsV = { 0.0, 0.0, 1.0, 1.0 };
	s.controlPoints.reserve( static_cast<size_t>( s.countU ) * static_cast<size_t>( s.countV ) );
	for ( const auto& cp : circle.controlPoints ) {
		s.controlPoints.push_back( { cp.x, cp.y, -hz, cp.w } );
		s.controlPoints.push_back( { cp.x, cp.y, hz, cp.w } );
	}
	return s;
}

// Exact rational quadratic NURBS torus surface (major radius R, minor radius r).
[[nodiscard]] inline NurbsSurface makeNurbsTorus( double majorRadius, double minorRadius ) {
	const NurbsCurve unitCircle = makeNurbsCircle( 1.0 );
	const uint32_t n = static_cast<uint32_t>( unitCircle.controlPoints.size() );
	const double R = std::abs( majorRadius );
	const double r = std::abs( minorRadius );

	NurbsSurface s{};
	s.degreeU = 2u;
	s.degreeV = 2u;
	s.countU = n;
	s.countV = n;
	s.knotsU = unitCircle.knots;
	s.knotsV = unitCircle.knots;
	s.controlPoints.reserve( static_cast<size_t>( n ) * static_cast<size_t>( n ) );

	for ( uint32_t iu = 0u; iu < n; ++iu ) {
		const auto& pu = unitCircle.controlPoints[iu];
		for ( uint32_t iv = 0u; iv < n; ++iv ) {
			const auto& pv = unitCircle.controlPoints[iv];
			const double radial = R + r * pv.x;
			s.controlPoints.push_back( NurbsControlPoint{
				radial * pu.x,
				radial * pu.y,
				r * pv.y,
				pu.w * pv.w,
			} );
		}
	}
	return s;
}

// Runtime Procedural Geometry Engine (Opt-In, Deterministic, Zero-Cost Idle)

class RuntimeProceduralGeometryEngine {
	RuntimeProceduralGeometryConfig cfg_{};

public:
	constexpr RuntimeProceduralGeometryEngine() noexcept = default;
	explicit constexpr RuntimeProceduralGeometryEngine( const RuntimeProceduralGeometryConfig& cfg ) noexcept
		: cfg_( cfg ) {}

	[[nodiscard]] const RuntimeProceduralGeometryConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	void setConfig( const RuntimeProceduralGeometryConfig& cfg ) noexcept { cfg_ = cfg; }

	// 1. Runtime CSG Booleans (Union, Intersection, Difference)
	[[nodiscard]] ProcResult<CsgResult> booleanCsg( const ProceduralMesh& meshA, const ProceduralMesh& meshB,
													CsgOperation op ) const {
		if ( !cfg_.enabled ) {
			return procErr<CsgResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<CsgResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( meshA.empty() || meshB.empty() ) {
			return procErr<CsgResult>( kProcEmptyInput, "CSG operands must be non-empty meshes" );
		}
		if ( !meshA.allFinite() || !meshB.allFinite() ) {
			return procErr<CsgResult>( kProcNonFiniteInput, "CSG operand contains non-finite values" );
		}

		auto toBspPolys = [&]( const ProceduralMesh& m ) -> std::vector<proc_detail::BspPolygon> {
			std::vector<proc_detail::BspPolygon> polys;
			const uint32_t nTri = m.triangleCount();
			polys.reserve( nTri );
			for ( uint32_t t = 0u; t < nTri; ++t ) {
				const uint32_t ia = m.indices[t * 3u + 0u];
				const uint32_t ib = m.indices[t * 3u + 1u];
				const uint32_t ic = m.indices[t * 3u + 2u];
				if ( ia >= m.vertices.size() || ib >= m.vertices.size() || ic >= m.vertices.size() ) {
					continue;
				}
				proc_detail::BspPolygon p{};
				p.verts = { proc_detail::toD3( m.vertices[ia] ), proc_detail::toD3( m.vertices[ib] ),
							proc_detail::toD3( m.vertices[ic] ) };
				if ( proc_detail::makeBspPlane( p.verts, p.plane ) ) {
					polys.push_back( std::move( p ) );
				}
			}
			return polys;
		};

		auto polysA = toBspPolys( meshA );
		auto polysB = toBspPolys( meshB );
		if ( polysA.empty() || polysB.empty() ) {
			return procErr<CsgResult>( kProcDegenerateGeometry, "CSG operand has zero valid polygons" );
		}

		const uint32_t inA = static_cast<uint32_t>( polysA.size() );
		const uint32_t inB = static_cast<uint32_t>( polysB.size() );
		uint32_t maxDepthReached = 0u;

		proc_detail::BspNode bspA{};
		proc_detail::BspNode bspB{};
		if ( !bspA.build( std::move( polysA ), cfg_.csgPlaneEpsilon, 0u, cfg_.csgMaxBspDepth,
						  maxDepthReached ) ||
			 !bspB.build( std::move( polysB ), cfg_.csgPlaneEpsilon, 0u, cfg_.csgMaxBspDepth,
						  maxDepthReached ) ) {
			return procErr<CsgResult>( kProcBudgetExceeded, "CSG BSP depth exceeded configured limit" );
		}

		std::vector<proc_detail::BspPolygon> combined;
		switch ( op ) {
			case kCsgUnion: {
				bspA.clipTo( bspB, cfg_.csgPlaneEpsilon );
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspB.invert();
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspB.invert();
				bspA.collectPolygons( combined );
				bspB.collectPolygons( combined );
				break;
			}
			case kCsgDifference: {
				bspA.invert();
				bspA.clipTo( bspB, cfg_.csgPlaneEpsilon );
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspB.invert();
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspB.invert();
				bspA.collectPolygons( combined );
				bspB.collectPolygons( combined );
				for ( auto& p : combined ) {
					p.flip();
				}
				break;
			}
			case kCsgIntersection: {
				bspA.invert();
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspB.invert();
				bspA.clipTo( bspB, cfg_.csgPlaneEpsilon );
				bspB.clipTo( bspA, cfg_.csgPlaneEpsilon );
				bspA.collectPolygons( combined );
				bspB.collectPolygons( combined );
				for ( auto& p : combined ) {
					p.flip();
				}
				break;
			}
			default:
				return procErr<CsgResult>( kProcInvalidParameter, "unknown CSG operation" );
		}

		ProceduralMesh raw{};
		for ( const auto& poly : combined ) {
			if ( poly.verts.size() < 3u ) {
				continue;
			}
			const uint32_t base = static_cast<uint32_t>( raw.vertices.size() );
			for ( const auto& v : poly.verts ) {
				ProceduralVertexGpu gv{};
				gv.px = static_cast<float>( v.x );
				gv.py = static_cast<float>( v.y );
				gv.pz = static_cast<float>( v.z );
				gv.nx = static_cast<float>( poly.plane.n.x );
				gv.ny = static_cast<float>( poly.plane.n.y );
				gv.nz = static_cast<float>( poly.plane.n.z );
				raw.vertices.push_back( gv );
			}
			for ( size_t k = 1u; k + 1u < poly.verts.size(); ++k ) {
				const double area =
					0.5 * proc_detail::len( proc_detail::cross( poly.verts[k] - poly.verts[0],
																poly.verts[k + 1u] - poly.verts[0] ) );
				if ( area <= cfg_.manifoldMinTriangleArea ) {
					continue;
				}
				raw.indices.push_back( base );
				raw.indices.push_back( base + static_cast<uint32_t>( k ) );
				raw.indices.push_back( base + static_cast<uint32_t>( k + 1u ) );
				if ( cfg_.csgMaxOutputTriangles > 0u && raw.triangleCount() > cfg_.csgMaxOutputTriangles ) {
					return procErr<CsgResult>( kProcBudgetExceeded,
											   "CSG output exceeded configured triangle budget" );
				}
			}
		}

		ProceduralMesh welded =
			proc_detail::weldVerticesImpl( raw, cfg_.csgWeldEpsilon, cfg_.manifoldMinTriangleArea );
		ProceduralMesh repaired =
			proc_detail::splitTJunctionsImpl( welded, cfg_.csgWeldEpsilon, cfg_.manifoldMinTriangleArea );
		const ManifoldAuditResult audit = proc_detail::auditMeshImpl( repaired, cfg_.manifoldMinTriangleArea );
		if ( audit.isWatertight ) {
			repaired.flags |= kProcFlagWatertight;
		}
		if ( audit.isManifold ) {
			repaired.flags |= kProcFlagManifold;
		}

		CsgResult res{};
		res.mesh = std::move( repaired );
		res.audit = audit;
		res.inputPolygonsA = inA;
		res.inputPolygonsB = inB;
		res.bspMaxDepthReached = maxDepthReached;
		return procOk( std::move( res ) );
	}

	// 2A. Loop Triangle Subdivision with Sharp Creases & Smooth Limit Normals
	[[nodiscard]] ProcResult<LoopSubdResult> subdivideLoop( const ProceduralMesh& input, uint32_t levels,
															std::span<const CreaseEdge> creases = {} ) const {
		if ( !cfg_.enabled ) {
			return procErr<LoopSubdResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<LoopSubdResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( input.empty() ) {
			return procErr<LoopSubdResult>( kProcEmptyInput, "Loop subdivision input mesh is empty" );
		}
		if ( !input.allFinite() ) {
			return procErr<LoopSubdResult>( kProcNonFiniteInput, "Loop input has non-finite values" );
		}
		if ( levels > cfg_.subdMaxLevels ) {
			return procErr<LoopSubdResult>( kProcBudgetExceeded, "Loop levels exceed subd_max_levels" );
		}
		const size_t inputNv = input.vertices.size();
		for ( const uint32_t idx : input.indices ) {
			if ( idx >= inputNv ) {
				return procErr<LoopSubdResult>( kProcInvalidTopology,
												"Loop input mesh has out-of-range vertex index" );
			}
		}

		std::unordered_map<uint64_t, float> creaseMap;
		for ( const auto& c : creases ) {
			if ( c.v0 == c.v1 || c.v0 >= input.vertexCount() || c.v1 >= input.vertexCount() ||
				 !std::isfinite( c.sharpness ) || c.sharpness <= 0.0f ) {
				continue;
			}
			const float clamped = std::min( c.sharpness, cfg_.subdCreaseSharpnessCap );
			auto& slot = creaseMap[proc_detail::undirectedEdgeKey( c.v0, c.v1 )];
			slot = std::max( slot, clamped );
		}

		std::vector<proc_detail::D3> pos( input.vertexCount() );
		for ( uint32_t i = 0u; i < input.vertexCount(); ++i ) {
			pos[i] = proc_detail::toD3( input.vertices[i] );
		}
		std::vector<uint32_t> indices = input.indices;

		for ( uint32_t lvl = 0u; lvl < levels; ++lvl ) {
			const uint32_t nv = static_cast<uint32_t>( pos.size() );
			const uint32_t nTri = static_cast<uint32_t>( indices.size() / 3u );

			struct EdgeInfo {
				uint32_t v0 = 0u;
				uint32_t v1 = 0u;
				uint32_t oppCount = 0u;
				uint32_t opp[2]{ 0u, 0u };
				uint32_t edgeVertIdx = kProceduralInvalidIndex;
				float sharpness = 0.0f;
			};

			std::unordered_map<uint64_t, EdgeInfo> edgeTable;
			edgeTable.reserve( static_cast<size_t>( nTri ) * 2u );
			std::vector<std::vector<uint32_t>> vertNeighbors( nv );

			auto addEdgeTri = [&]( uint32_t a, uint32_t b, uint32_t oppVert ) {
				const uint64_t key = proc_detail::undirectedEdgeKey( a, b );
				auto& ei = edgeTable[key];
				if ( ei.oppCount == 0u ) {
					ei.v0 = std::min( a, b );
					ei.v1 = std::max( a, b );
					const auto cit = creaseMap.find( key );
					if ( cit != creaseMap.end() ) {
						ei.sharpness = cit->second;
					}
					vertNeighbors[ei.v0].push_back( ei.v1 );
					vertNeighbors[ei.v1].push_back( ei.v0 );
				}
				if ( ei.oppCount < 2u ) {
					ei.opp[ei.oppCount] = oppVert;
				}
				++ei.oppCount;
			};

			for ( uint32_t t = 0u; t < nTri; ++t ) {
				const uint32_t a = indices[t * 3u + 0u];
				const uint32_t b = indices[t * 3u + 1u];
				const uint32_t c = indices[t * 3u + 2u];
				addEdgeTri( a, b, c );
				addEdgeTri( b, c, a );
				addEdgeTri( c, a, b );
			}

			// 1. Even (original) vertex positions.
			std::vector<proc_detail::D3> nextPos( nv );
			for ( uint32_t v = 0u; v < nv; ++v ) {
				const auto& nbs = vertNeighbors[v];
				const uint32_t n = static_cast<uint32_t>( nbs.size() );
				if ( n == 0u ) {
					nextPos[v] = pos[v];
					continue;
				}
				uint32_t sharpCount = 0u;
				uint32_t boundaryCount = 0u;
				uint32_t sharpNbs[2]{ 0u, 0u };
				float sharpSum = 0.0f;
				proc_detail::D3 nbSum{ 0.0, 0.0, 0.0 };

				for ( const uint32_t nb : nbs ) {
					nbSum += pos[nb];
					const auto& ei = edgeTable[proc_detail::undirectedEdgeKey( v, nb )];
					const bool isBnd = ( ei.oppCount != 2u );
					if ( isBnd || ei.sharpness > 0.0f ) {
						if ( sharpCount < 2u ) {
							sharpNbs[sharpCount] = nb;
						}
						++sharpCount;
						if ( isBnd ) {
							++boundaryCount;
							sharpSum += cfg_.subdCreaseSharpnessCap;
						} else {
							sharpSum += ei.sharpness;
						}
					}
				}

				const double beta = proc_detail::loopBeta( n );
				const proc_detail::D3 smoothPos =
					pos[v] * ( 1.0 - static_cast<double>( n ) * beta ) + nbSum * beta;

				if ( sharpCount >= 3u ) {
					nextPos[v] = pos[v];
				} else if ( sharpCount == 2u ) {
					const proc_detail::D3 creasePos =
						pos[v] * 0.75 + ( pos[sharpNbs[0]] + pos[sharpNbs[1]] ) * 0.125;
					const float avgSharp =
						( boundaryCount >= 2u ) ? cfg_.subdCreaseSharpnessCap : ( 0.5f * sharpSum );
					if ( avgSharp >= 1.0f ) {
						nextPos[v] = creasePos;
					} else {
						const double s = static_cast<double>( avgSharp );
						nextPos[v] = smoothPos * ( 1.0 - s ) + creasePos * s;
					}
				} else {
					nextPos[v] = smoothPos;
				}
			}

			// 2. Odd (edge) vertex positions & child crease propagation in deterministic key order.
			std::vector<uint64_t> sortedKeys;
			sortedKeys.reserve( edgeTable.size() );
			for ( const auto& [k, ei] : edgeTable ) {
				(void)ei;
				sortedKeys.push_back( k );
			}
			std::sort( sortedKeys.begin(), sortedKeys.end() );

			std::unordered_map<uint64_t, float> nextCreases;
			nextPos.reserve( nv + sortedKeys.size() );
			for ( const uint64_t key : sortedKeys ) {
				auto& ei = edgeTable[key];
				const proc_detail::D3 sharpPos = ( pos[ei.v0] + pos[ei.v1] ) * 0.5;
				proc_detail::D3 ePos = sharpPos;
				if ( ei.oppCount == 2u ) {
					const proc_detail::D3 smoothPos =
						( pos[ei.v0] + pos[ei.v1] ) * 0.375 + ( pos[ei.opp[0]] + pos[ei.opp[1]] ) * 0.125;
					if ( ei.sharpness <= 0.0f ) {
						ePos = smoothPos;
					} else if ( ei.sharpness < 1.0f ) {
						const double s = static_cast<double>( ei.sharpness );
						ePos = smoothPos * ( 1.0 - s ) + sharpPos * s;
					}
				}
				ei.edgeVertIdx = static_cast<uint32_t>( nextPos.size() );
				nextPos.push_back( ePos );

				if ( ei.sharpness > 0.0f ) {
					const float childSharp = ( ei.sharpness >= cfg_.subdCreaseSharpnessCap )
												 ? cfg_.subdCreaseSharpnessCap
												 : std::max( 0.0f, ei.sharpness - 1.0f );
					if ( childSharp > 0.0f ) {
						nextCreases[proc_detail::undirectedEdgeKey( ei.v0, ei.edgeVertIdx )] = childSharp;
						nextCreases[proc_detail::undirectedEdgeKey( ei.edgeVertIdx, ei.v1 )] = childSharp;
					}
				}
			}

			// 3. 1-to-4 triangle split preserving outward winding.
			std::vector<uint32_t> nextIndices;
			nextIndices.reserve( static_cast<size_t>( nTri ) * 12u );
			for ( uint32_t t = 0u; t < nTri; ++t ) {
				const uint32_t a = indices[t * 3u + 0u];
				const uint32_t b = indices[t * 3u + 1u];
				const uint32_t c = indices[t * 3u + 2u];
				const uint32_t ab = edgeTable[proc_detail::undirectedEdgeKey( a, b )].edgeVertIdx;
				const uint32_t bc = edgeTable[proc_detail::undirectedEdgeKey( b, c )].edgeVertIdx;
				const uint32_t ca = edgeTable[proc_detail::undirectedEdgeKey( c, a )].edgeVertIdx;
				nextIndices.insert( nextIndices.end(), { a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca } );
			}

			pos = std::move( nextPos );
			indices = std::move( nextIndices );
			creaseMap = std::move( nextCreases );
		}

		ProceduralMesh outMesh{};
		outMesh.vertices.resize( pos.size() );
		for ( size_t i = 0u; i < pos.size(); ++i ) {
			outMesh.vertices[i].px = static_cast<float>( pos[i].x );
			outMesh.vertices[i].py = static_cast<float>( pos[i].y );
			outMesh.vertices[i].pz = static_cast<float>( pos[i].z );
		}
		outMesh.indices = std::move( indices );
		proc_detail::computeLoopLimitNormals( outMesh, creaseMap );
		outMesh.recomputeTangents();
		if ( !creaseMap.empty() ) {
			outMesh.flags |= kProcFlagHasCreases;
		}

		const ManifoldAuditResult audit = proc_detail::auditMeshImpl( outMesh, cfg_.manifoldMinTriangleArea );
		if ( audit.isWatertight ) {
			outMesh.flags |= kProcFlagWatertight;
		}
		if ( audit.isManifold ) {
			outMesh.flags |= kProcFlagManifold;
		}

		LoopSubdResult res{};
		res.mesh = std::move( outMesh );
		res.audit = audit;
		res.levelsApplied = levels;
		res.remainingCreases.reserve( creaseMap.size() );
		for ( const auto& [k, s] : creaseMap ) {
			res.remainingCreases.push_back( CreaseEdge{
				static_cast<uint32_t>( k >> 32u ),
				static_cast<uint32_t>( k & 0xffffffffu ),
				s,
			} );
		}
		std::sort( res.remainingCreases.begin(), res.remainingCreases.end(),
				   []( const CreaseEdge& a, const CreaseEdge& b ) {
					   return std::tie( a.v0, a.v1 ) < std::tie( b.v0, b.v1 );
				   } );
		return procOk( std::move( res ) );
	}

	// 2B. Catmull-Clark Quad Subdivision with Crease Weights & Limit Normals
	[[nodiscard]] ProcResult<CatmullClarkResult> subdivideCatmullClark( const PolygonMesh& input,
																		uint32_t levels ) const {
		if ( !cfg_.enabled ) {
			return procErr<CatmullClarkResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<CatmullClarkResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( input.positions.empty() || ( input.faceOffsets.empty() && input.faceIndices.empty() ) ) {
			return procErr<CatmullClarkResult>( kProcEmptyInput, "Catmull-Clark input mesh is empty" );
		}
		if ( !input.allFinite() ) {
			return procErr<CatmullClarkResult>( kProcNonFiniteInput,
												"Catmull-Clark input has non-finite values" );
		}
		if ( levels > cfg_.subdMaxLevels ) {
			return procErr<CatmullClarkResult>( kProcBudgetExceeded,
												"Catmull-Clark levels exceed subd_max_levels" );
		}
		if ( input.faceOffsets.size() < 2u ) {
			return procErr<CatmullClarkResult>( kProcInvalidTopology,
												"Catmull-Clark input mesh has invalid face offsets" );
		}
		const size_t inputNv = input.positions.size();
		const size_t inputFiCount = input.faceIndices.size();
		const size_t inputNf = input.faceOffsets.size() - 1u;
		for ( size_t f = 0u; f < inputNf; ++f ) {
			const uint32_t begin = input.faceOffsets[f];
			const uint32_t end = input.faceOffsets[f + 1u];
			if ( begin > end || static_cast<size_t>( end ) > inputFiCount ) {
				return procErr<CatmullClarkResult>( kProcInvalidTopology,
													"Catmull-Clark face offsets out of range" );
			}
			if ( ( end - begin ) < 3u ) {
				return procErr<CatmullClarkResult>( kProcInvalidTopology,
													"polygon face has fewer than 3 vertices" );
			}
		}
		for ( const uint32_t idx : input.faceIndices ) {
			if ( idx >= inputNv ) {
				return procErr<CatmullClarkResult>( kProcInvalidTopology, "polygon face index out of range" );
			}
		}

		std::unordered_map<uint64_t, float> creaseMap;
		for ( const auto& c : input.creases ) {
			if ( c.v0 == c.v1 || c.v0 >= input.vertexCount() || c.v1 >= input.vertexCount() ||
				 !std::isfinite( c.sharpness ) || c.sharpness <= 0.0f ) {
				continue;
			}
			const float clamped = std::min( c.sharpness, cfg_.subdCreaseSharpnessCap );
			auto& slot = creaseMap[proc_detail::undirectedEdgeKey( c.v0, c.v1 )];
			slot = std::max( slot, clamped );
		}

		std::vector<proc_detail::D3> pos( input.positions.size() );
		for ( size_t i = 0u; i < input.positions.size(); ++i ) {
			pos[i] = proc_detail::toD3( input.positions[i] );
		}
		std::vector<uint32_t> faceOffsets = input.faceOffsets;
		std::vector<uint32_t> faceIndices = input.faceIndices;

		for ( uint32_t lvl = 0u; lvl < levels; ++lvl ) {
			const uint32_t nv = static_cast<uint32_t>( pos.size() );
			const uint32_t nf =
				faceOffsets.size() >= 2u ? static_cast<uint32_t>( faceOffsets.size() - 1u ) : 0u;

			// 1. Face points.
			std::vector<proc_detail::D3> facePoints( nf );
			std::vector<std::vector<uint32_t>> vertFaces( nv );
			struct CcEdge {
				uint32_t v0 = 0u;
				uint32_t v1 = 0u;
				uint32_t faceCount = 0u;
				uint32_t faces[2]{ 0u, 0u };
				uint32_t edgeVertIdx = kProceduralInvalidIndex;
				float sharpness = 0.0f;
			};
			std::unordered_map<uint64_t, CcEdge> edgeTable;
			edgeTable.reserve( static_cast<size_t>( nf ) * 3u );
			std::vector<std::vector<uint32_t>> vertNeighbors( nv );

			for ( uint32_t f = 0u; f < nf; ++f ) {
				const uint32_t begin = faceOffsets[f];
				const uint32_t end = faceOffsets[f + 1u];
				if ( begin > end || static_cast<size_t>( end ) > faceIndices.size() ) {
					return procErr<CatmullClarkResult>( kProcInvalidTopology,
														"Catmull-Clark face offsets out of range" );
				}
				const uint32_t cnt = end - begin;
				if ( cnt < 3u ) {
					return procErr<CatmullClarkResult>( kProcInvalidTopology,
														"polygon face has fewer than 3 vertices" );
				}
				proc_detail::D3 sum{ 0.0, 0.0, 0.0 };
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const uint32_t va = faceIndices[begin + k];
					const uint32_t vb = faceIndices[begin + ( k + 1u ) % cnt];
					if ( va >= nv || vb >= nv ) {
						return procErr<CatmullClarkResult>( kProcInvalidTopology,
															"polygon face index out of range" );
					}
					sum += pos[va];
					vertFaces[va].push_back( f );
					const uint64_t key = proc_detail::undirectedEdgeKey( va, vb );
					auto& ce = edgeTable[key];
					if ( ce.faceCount == 0u ) {
						ce.v0 = std::min( va, vb );
						ce.v1 = std::max( va, vb );
						const auto cit = creaseMap.find( key );
						if ( cit != creaseMap.end() ) {
							ce.sharpness = cit->second;
						}
						vertNeighbors[ce.v0].push_back( ce.v1 );
						vertNeighbors[ce.v1].push_back( ce.v0 );
					}
					if ( ce.faceCount < 2u ) {
						ce.faces[ce.faceCount] = f;
					}
					++ce.faceCount;
				}
				facePoints[f] = sum / static_cast<double>( cnt );
			}

			// 2. Updated original vertices.
			std::vector<proc_detail::D3> nextPos;
			nextPos.resize( nv );
			for ( uint32_t v = 0u; v < nv; ++v ) {
				const auto& nbs = vertNeighbors[v];
				const uint32_t n = static_cast<uint32_t>( nbs.size() );
				if ( n == 0u || vertFaces[v].empty() ) {
					nextPos[v] = pos[v];
					continue;
				}

				uint32_t sharpCount = 0u;
				uint32_t boundaryCount = 0u;
				uint32_t sharpNbs[2]{ 0u, 0u };
				float sharpSum = 0.0f;
				proc_detail::D3 midSum{ 0.0, 0.0, 0.0 };

				for ( const uint32_t nb : nbs ) {
					midSum += ( pos[v] + pos[nb] ) * 0.5;
					const auto& ce = edgeTable[proc_detail::undirectedEdgeKey( v, nb )];
					const bool isBnd = ( ce.faceCount != 2u );
					if ( isBnd || ce.sharpness > 0.0f ) {
						if ( sharpCount < 2u ) {
							sharpNbs[sharpCount] = nb;
						}
						++sharpCount;
						if ( isBnd ) {
							++boundaryCount;
							sharpSum += cfg_.subdCreaseSharpnessCap;
						} else {
							sharpSum += ce.sharpness;
						}
					}
				}

				proc_detail::D3 fAvg{ 0.0, 0.0, 0.0 };
				for ( const uint32_t fi : vertFaces[v] ) {
					fAvg += facePoints[fi];
				}
				fAvg = fAvg / static_cast<double>( vertFaces[v].size() );
				const proc_detail::D3 rAvg = midSum / static_cast<double>( n );
				const double dn = static_cast<double>( n );
				const proc_detail::D3 smoothPos = ( fAvg + rAvg * 2.0 + pos[v] * ( dn - 3.0 ) ) / dn;

				if ( sharpCount >= 3u ) {
					nextPos[v] = pos[v];
				} else if ( sharpCount == 2u ) {
					const proc_detail::D3 creasePos =
						pos[v] * 0.75 + ( pos[sharpNbs[0]] + pos[sharpNbs[1]] ) * 0.125;
					const float avgSharp =
						( boundaryCount >= 2u ) ? cfg_.subdCreaseSharpnessCap : ( 0.5f * sharpSum );
					if ( avgSharp >= 1.0f ) {
						nextPos[v] = creasePos;
					} else {
						const double s = static_cast<double>( avgSharp );
						nextPos[v] = smoothPos * ( 1.0 - s ) + creasePos * s;
					}
				} else {
					nextPos[v] = smoothPos;
				}
			}

			// 3. Append face points & edge points in deterministic order.
			const uint32_t faceVertBase = static_cast<uint32_t>( nextPos.size() );
			nextPos.insert( nextPos.end(), facePoints.begin(), facePoints.end() );

			std::vector<uint64_t> sortedKeys;
			sortedKeys.reserve( edgeTable.size() );
			for ( const auto& [k, ce] : edgeTable ) {
				(void)ce;
				sortedKeys.push_back( k );
			}
			std::sort( sortedKeys.begin(), sortedKeys.end() );

			std::unordered_map<uint64_t, float> nextCreases;
			nextPos.reserve( nextPos.size() + sortedKeys.size() );
			for ( const uint64_t key : sortedKeys ) {
				auto& ce = edgeTable[key];
				const proc_detail::D3 sharpPos = ( pos[ce.v0] + pos[ce.v1] ) * 0.5;
				proc_detail::D3 ePos = sharpPos;
				if ( ce.faceCount == 2u ) {
					const proc_detail::D3 smoothPos =
						( pos[ce.v0] + pos[ce.v1] + facePoints[ce.faces[0]] + facePoints[ce.faces[1]] ) * 0.25;
					if ( ce.sharpness <= 0.0f ) {
						ePos = smoothPos;
					} else if ( ce.sharpness < 1.0f ) {
						const double s = static_cast<double>( ce.sharpness );
						ePos = smoothPos * ( 1.0 - s ) + sharpPos * s;
					}
				}
				ce.edgeVertIdx = static_cast<uint32_t>( nextPos.size() );
				nextPos.push_back( ePos );

				if ( ce.sharpness > 0.0f ) {
					const float childSharp = ( ce.sharpness >= cfg_.subdCreaseSharpnessCap )
												 ? cfg_.subdCreaseSharpnessCap
												 : std::max( 0.0f, ce.sharpness - 1.0f );
					if ( childSharp > 0.0f ) {
						nextCreases[proc_detail::undirectedEdgeKey( ce.v0, ce.edgeVertIdx )] = childSharp;
						nextCreases[proc_detail::undirectedEdgeKey( ce.edgeVertIdx, ce.v1 )] = childSharp;
					}
				}
			}

			// 4. Split every m-gon face into m quads preserving outward winding.
			std::vector<uint32_t> nextOffsets;
			std::vector<uint32_t> nextFaceIndices;
			nextOffsets.push_back( 0u );
			for ( uint32_t f = 0u; f < nf; ++f ) {
				const uint32_t begin = faceOffsets[f];
				const uint32_t end = faceOffsets[f + 1u];
				const uint32_t cnt = end - begin;
				const uint32_t fv = faceVertBase + f;
				for ( uint32_t k = 0u; k < cnt; ++k ) {
					const uint32_t vk = faceIndices[begin + k];
					const uint32_t vNext = faceIndices[begin + ( k + 1u ) % cnt];
					const uint32_t vPrev = faceIndices[begin + ( k + cnt - 1u ) % cnt];
					const uint32_t eNext = edgeTable[proc_detail::undirectedEdgeKey( vk, vNext )].edgeVertIdx;
					const uint32_t ePrev = edgeTable[proc_detail::undirectedEdgeKey( vPrev, vk )].edgeVertIdx;
					nextFaceIndices.push_back( vk );
					nextFaceIndices.push_back( eNext );
					nextFaceIndices.push_back( fv );
					nextFaceIndices.push_back( ePrev );
					nextOffsets.push_back( static_cast<uint32_t>( nextFaceIndices.size() ) );
				}
			}

			pos = std::move( nextPos );
			faceOffsets = std::move( nextOffsets );
			faceIndices = std::move( nextFaceIndices );
			creaseMap = std::move( nextCreases );
		}

		PolygonMesh quadMesh{};
		quadMesh.positions.resize( pos.size() );
		for ( size_t i = 0u; i < pos.size(); ++i ) {
			quadMesh.positions[i] = proc_detail::toVec3( pos[i] );
		}
		quadMesh.faceOffsets = std::move( faceOffsets );
		quadMesh.faceIndices = std::move( faceIndices );
		quadMesh.creases.reserve( creaseMap.size() );
		for ( const auto& [k, s] : creaseMap ) {
			quadMesh.creases.push_back( CreaseEdge{
				static_cast<uint32_t>( k >> 32u ),
				static_cast<uint32_t>( k & 0xffffffffu ),
				s,
			} );
		}
		std::sort( quadMesh.creases.begin(), quadMesh.creases.end(),
				   []( const CreaseEdge& a, const CreaseEdge& b ) {
					   return std::tie( a.v0, a.v1 ) < std::tie( b.v0, b.v1 );
				   } );

		proc_detail::computeCatmullClarkLimitNormals( quadMesh, creaseMap );
		ProceduralMesh triMesh = quadMesh.toTriangleMesh( true );
		const ManifoldAuditResult audit = proc_detail::auditMeshImpl( triMesh, cfg_.manifoldMinTriangleArea );
		if ( audit.isWatertight ) {
			triMesh.flags |= kProcFlagWatertight;
		}
		if ( audit.isManifold ) {
			triMesh.flags |= kProcFlagManifold;
		}

		CatmullClarkResult res{};
		res.quadMesh = std::move( quadMesh );
		res.triangleMesh = std::move( triMesh );
		res.audit = audit;
		res.levelsApplied = levels;
		return procOk( std::move( res ) );
	}

	// 3. NURBS Curves & Tensor-Product NURBS Surfaces
	[[nodiscard]] ProcResult<NurbsCurveSample> evaluateNurbsCurve( const NurbsCurve& curve, double u ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsCurveSample>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !std::isfinite( u ) ) {
			return procErr<NurbsCurveSample>( kProcNonFiniteInput, "NURBS parameter u is non-finite" );
		}
		if ( !proc_detail::validateKnotVector(
				 curve.degree, static_cast<uint32_t>( curve.controlPoints.size() ), curve.knots ) ) {
			return procErr<NurbsCurveSample>( kProcInvalidParameter, "invalid NURBS curve definition" );
		}
		for ( const auto& cp : curve.controlPoints ) {
			if ( !std::isfinite( cp.x ) || !std::isfinite( cp.y ) || !std::isfinite( cp.z ) ||
				 !std::isfinite( cp.w ) || cp.w <= 0.0 ) {
				return procErr<NurbsCurveSample>( kProcNonFiniteInput,
												  "invalid NURBS control point or weight" );
			}
		}

		const uint32_t p = curve.degree;
		const uint32_t n = static_cast<uint32_t>( curve.controlPoints.size() ) - 1u;
		const double uClamped = std::clamp( u, curve.knots[p], curve.knots[n + 1u] );
		const uint32_t span = proc_detail::findNurbsSpan( n, p, uClamped, curve.knots );

		std::vector<double> ders;
		proc_detail::dersBasisFuns( span, uClamped, p, 1u, curve.knots, ders );
		const size_t stride = static_cast<size_t>( p ) + 1u;

		proc_detail::D3 A{ 0.0, 0.0, 0.0 };
		double W = 0.0;
		proc_detail::D3 Ad{ 0.0, 0.0, 0.0 };
		double Wd = 0.0;
		for ( uint32_t j = 0u; j <= p; ++j ) {
			const auto& cp = curve.controlPoints[span - p + j];
			const double n0 = ders[j];
			const double n1 = ders[stride + j];
			const proc_detail::D3 wp{ cp.x * cp.w, cp.y * cp.w, cp.z * cp.w };
			A += wp * n0;
			W += cp.w * n0;
			Ad += wp * n1;
			Wd += cp.w * n1;
		}
		if ( !( W > proc_detail::kNormEps ) ) {
			return procErr<NurbsCurveSample>( kProcDegenerateGeometry, "NURBS denominator weight is zero" );
		}

		const proc_detail::D3 pos = A / W;
		const proc_detail::D3 deriv = ( Ad - pos * Wd ) / W;
		const proc_detail::D3 tang = proc_detail::normalizeOr( deriv, { 1.0, 0.0, 0.0 } );

		NurbsCurveSample sample{};
		sample.u = uClamped;
		sample.position = proc_detail::toVec3( pos );
		sample.derivative = proc_detail::toVec3( deriv );
		sample.tangent = proc_detail::toVec3( tang );
		return procOk( sample );
	}

	[[nodiscard]] ProcResult<NurbsCurve> insertNurbsCurveKnot( const NurbsCurve& curve, double uNew,
															   uint32_t times = 1u ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsCurve>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !std::isfinite( uNew ) || times == 0u ) {
			return procErr<NurbsCurve>( kProcInvalidParameter, "invalid knot insertion parameter" );
		}
		if ( !proc_detail::validateKnotVector(
				 curve.degree, static_cast<uint32_t>( curve.controlPoints.size() ), curve.knots ) ) {
			return procErr<NurbsCurve>( kProcInvalidParameter, "invalid NURBS curve definition" );
		}
		const uint32_t p = curve.degree;
		const uint32_t n = static_cast<uint32_t>( curve.controlPoints.size() ) - 1u;
		if ( uNew <= curve.knots[p] || uNew >= curve.knots[n + 1u] ) {
			return procErr<NurbsCurve>( kProcInvalidParameter,
										"inserted knot must lie strictly inside curve domain" );
		}

		NurbsCurve out{};
		out.degree = curve.degree;
		proc_detail::insertKnot1D( p, curve.knots, curve.controlPoints, uNew, times, out.knots,
								   out.controlPoints );
		return procOk( std::move( out ) );
	}

	[[nodiscard]] ProcResult<NurbsCurveTessellation> tessellateNurbsCurve( const NurbsCurve& curve ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsCurveTessellation>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !proc_detail::validateKnotVector(
				 curve.degree, static_cast<uint32_t>( curve.controlPoints.size() ), curve.knots ) ) {
			return procErr<NurbsCurveTessellation>( kProcInvalidParameter, "invalid NURBS curve definition" );
		}
		const uint32_t p = curve.degree;
		const uint32_t n = static_cast<uint32_t>( curve.controlPoints.size() ) - 1u;
		const double uMin = curve.knots[p];
		const double uMax = curve.knots[n + 1u];

		// Collect unique breakpoints plus minimum uniform samples.
		std::vector<double> seeds;
		seeds.reserve( static_cast<size_t>( cfg_.nurbsMinCurveSamples ) + curve.knots.size() );
		for ( uint32_t i = 0u; i <= cfg_.nurbsMinCurveSamples; ++i ) {
			const double t = static_cast<double>( i ) / static_cast<double>( cfg_.nurbsMinCurveSamples );
			seeds.push_back( uMin + ( uMax - uMin ) * t );
		}
		for ( uint32_t i = p; i <= n + 1u; ++i ) {
			seeds.push_back( curve.knots[i] );
		}
		std::sort( seeds.begin(), seeds.end() );
		std::vector<double> uniqueSeeds;
		for ( const double u : seeds ) {
			if ( uniqueSeeds.empty() || std::abs( u - uniqueSeeds.back() ) > 1e-12 ) {
				uniqueSeeds.push_back( u );
			}
		}

		NurbsCurveTessellation out{};
		auto evalSample = [&]( double u, NurbsCurveSample& s ) -> bool {
			auto r = evaluateNurbsCurve( curve, u );
			if ( !r ) {
				return false;
			}
			s = r.value();
			return true;
		};

		const double flatEps = cfg_.nurbsAdaptiveFlatnessEpsilon;
		auto refineSpan = [&]( auto& self, const NurbsCurveSample& s0, const NurbsCurveSample& s1,
							   uint32_t depth ) -> bool {
			out.maxDepthReached = std::max( out.maxDepthReached, depth );
			if ( depth < cfg_.nurbsMaxSubdivisionDepth ) {
				const double uMid = 0.5 * ( s0.u + s1.u );
				NurbsCurveSample sMid{};
				if ( !evalSample( uMid, sMid ) ) {
					return false;
				}
				const proc_detail::D3 p0 = proc_detail::toD3( s0.position );
				const proc_detail::D3 p1 = proc_detail::toD3( s1.position );
				const proc_detail::D3 pm = proc_detail::toD3( sMid.position );
				const proc_detail::D3 chordMid = ( p0 + p1 ) * 0.5;
				const double sagitta = proc_detail::len( pm - chordMid );
				const double tangDot =
					proc_detail::dot( proc_detail::toD3( s0.tangent ), proc_detail::toD3( s1.tangent ) );
				if ( sagitta > flatEps || ( 1.0 - tangDot ) > flatEps ) {
					return self( self, s0, sMid, depth + 1u ) && self( self, sMid, s1, depth + 1u );
				}
			}
			out.samples.push_back( s1 );
			return true;
		};

		NurbsCurveSample prev{};
		if ( !evalSample( uniqueSeeds[0], prev ) ) {
			return procErr<NurbsCurveTessellation>( kProcDegenerateGeometry,
													"failed to evaluate NURBS curve start" );
		}
		out.samples.push_back( prev );
		for ( size_t i = 1u; i < uniqueSeeds.size(); ++i ) {
			NurbsCurveSample cur{};
			if ( !evalSample( uniqueSeeds[i], cur ) ) {
				return procErr<NurbsCurveTessellation>( kProcDegenerateGeometry,
														"failed to evaluate NURBS curve seed" );
			}
			if ( !refineSpan( refineSpan, prev, cur, 0u ) ) {
				return procErr<NurbsCurveTessellation>( kProcDegenerateGeometry,
														"failed adaptive NURBS curve refinement" );
			}
			prev = cur;
		}
		return procOk( std::move( out ) );
	}

	[[nodiscard]] ProcResult<NurbsSurfaceSample> evaluateNurbsSurface( const NurbsSurface& surface, double u,
																	   double v ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsSurfaceSample>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !std::isfinite( u ) || !std::isfinite( v ) ) {
			return procErr<NurbsSurfaceSample>( kProcNonFiniteInput, "NURBS surface parameter is non-finite" );
		}
		if ( surface.controlPoints.size() !=
				 static_cast<size_t>( surface.countU ) * static_cast<size_t>( surface.countV ) ||
			 !proc_detail::validateKnotVector( surface.degreeU, surface.countU, surface.knotsU ) ||
			 !proc_detail::validateKnotVector( surface.degreeV, surface.countV, surface.knotsV ) ) {
			return procErr<NurbsSurfaceSample>( kProcInvalidParameter, "invalid NURBS surface definition" );
		}
		for ( const auto& cp : surface.controlPoints ) {
			if ( !std::isfinite( cp.x ) || !std::isfinite( cp.y ) || !std::isfinite( cp.z ) ||
				 !std::isfinite( cp.w ) || cp.w <= 0.0 ) {
				return procErr<NurbsSurfaceSample>( kProcNonFiniteInput,
													"invalid NURBS surface control point" );
			}
		}

		const uint32_t pU = surface.degreeU;
		const uint32_t pV = surface.degreeV;
		const uint32_t nU = surface.countU - 1u;
		const uint32_t nV = surface.countV - 1u;
		const double uC = std::clamp( u, surface.knotsU[pU], surface.knotsU[nU + 1u] );
		const double vC = std::clamp( v, surface.knotsV[pV], surface.knotsV[nV + 1u] );
		const uint32_t spanU = proc_detail::findNurbsSpan( nU, pU, uC, surface.knotsU );
		const uint32_t spanV = proc_detail::findNurbsSpan( nV, pV, vC, surface.knotsV );

		std::vector<double> dU;
		std::vector<double> dV;
		proc_detail::dersBasisFuns( spanU, uC, pU, 1u, surface.knotsU, dU );
		proc_detail::dersBasisFuns( spanV, vC, pV, 1u, surface.knotsV, dV );
		const size_t strideU = static_cast<size_t>( pU ) + 1u;
		const size_t strideV = static_cast<size_t>( pV ) + 1u;

		proc_detail::D3 A{ 0.0, 0.0, 0.0 };
		double W = 0.0;
		proc_detail::D3 Au{ 0.0, 0.0, 0.0 };
		double Wu = 0.0;
		proc_detail::D3 Av{ 0.0, 0.0, 0.0 };
		double Wv = 0.0;

		for ( uint32_t i = 0u; i <= pU; ++i ) {
			const uint32_t iu = spanU - pU + i;
			const double nu0 = dU[i];
			const double nu1 = dU[strideU + i];
			for ( uint32_t j = 0u; j <= pV; ++j ) {
				const uint32_t iv = spanV - pV + j;
				const double nv0 = dV[j];
				const double nv1 = dV[strideV + j];
				const auto& cp = surface.controlPoints[static_cast<size_t>( iu ) * surface.countV + iv];
				const proc_detail::D3 wp{ cp.x * cp.w, cp.y * cp.w, cp.z * cp.w };
				const double w00 = nu0 * nv0;
				const double w10 = nu1 * nv0;
				const double w01 = nu0 * nv1;
				A += wp * w00;
				W += cp.w * w00;
				Au += wp * w10;
				Wu += cp.w * w10;
				Av += wp * w01;
				Wv += cp.w * w01;
			}
		}
		if ( !( W > proc_detail::kNormEps ) ) {
			return procErr<NurbsSurfaceSample>( kProcDegenerateGeometry,
												"NURBS surface denominator weight is zero" );
		}

		const proc_detail::D3 pos = A / W;
		const proc_detail::D3 duVec = ( Au - pos * Wu ) / W;
		const proc_detail::D3 dvVec = ( Av - pos * Wv ) / W;
		const proc_detail::D3 nrm =
			proc_detail::normalizeOr( proc_detail::cross( duVec, dvVec ), { 0.0, 0.0, 1.0 } );

		NurbsSurfaceSample sample{};
		sample.u = uC;
		sample.v = vC;
		sample.position = proc_detail::toVec3( pos );
		sample.du = proc_detail::toVec3( duVec );
		sample.dv = proc_detail::toVec3( dvVec );
		sample.normal = proc_detail::toVec3( nrm );
		return procOk( sample );
	}

	[[nodiscard]] ProcResult<NurbsSurface> insertNurbsSurfaceKnotU( const NurbsSurface& surface, double uNew,
																	uint32_t times = 1u ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsSurface>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !std::isfinite( uNew ) || times == 0u ||
			 surface.controlPoints.size() !=
				 static_cast<size_t>( surface.countU ) * static_cast<size_t>( surface.countV ) ||
			 !proc_detail::validateKnotVector( surface.degreeU, surface.countU, surface.knotsU ) ||
			 !proc_detail::validateKnotVector( surface.degreeV, surface.countV, surface.knotsV ) ) {
			return procErr<NurbsSurface>( kProcInvalidParameter, "invalid NURBS surface knot U insertion" );
		}
		if ( uNew <= surface.knotsU[surface.degreeU] || uNew >= surface.knotsU[surface.countU] ) {
			return procErr<NurbsSurface>( kProcInvalidParameter, "uNew outside surface U domain" );
		}

		NurbsSurface out{};
		out.degreeU = surface.degreeU;
		out.degreeV = surface.degreeV;
		out.knotsV = surface.knotsV;
		out.countV = surface.countV;

		std::vector<NurbsControlPoint> colIn( surface.countU );
		std::vector<NurbsControlPoint> colOut;
		std::vector<double> newKnotsU;
		for ( uint32_t iv = 0u; iv < surface.countV; ++iv ) {
			for ( uint32_t iu = 0u; iu < surface.countU; ++iu ) {
				colIn[iu] = surface.controlPoints[static_cast<size_t>( iu ) * surface.countV + iv];
			}
			proc_detail::insertKnot1D( surface.degreeU, surface.knotsU, colIn, uNew, times, newKnotsU, colOut );
			if ( iv == 0u ) {
				out.knotsU = newKnotsU;
				out.countU = static_cast<uint32_t>( colOut.size() );
				out.controlPoints.resize( static_cast<size_t>( out.countU ) *
										  static_cast<size_t>( out.countV ) );
			}
			for ( uint32_t iu = 0u; iu < out.countU; ++iu ) {
				out.controlPoints[static_cast<size_t>( iu ) * out.countV + iv] = colOut[iu];
			}
		}
		return procOk( std::move( out ) );
	}

	[[nodiscard]] ProcResult<NurbsSurface> insertNurbsSurfaceKnotV( const NurbsSurface& surface, double vNew,
																	uint32_t times = 1u ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsSurface>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !std::isfinite( vNew ) || times == 0u ||
			 surface.controlPoints.size() !=
				 static_cast<size_t>( surface.countU ) * static_cast<size_t>( surface.countV ) ||
			 !proc_detail::validateKnotVector( surface.degreeU, surface.countU, surface.knotsU ) ||
			 !proc_detail::validateKnotVector( surface.degreeV, surface.countV, surface.knotsV ) ) {
			return procErr<NurbsSurface>( kProcInvalidParameter, "invalid NURBS surface knot V insertion" );
		}
		if ( vNew <= surface.knotsV[surface.degreeV] || vNew >= surface.knotsV[surface.countV] ) {
			return procErr<NurbsSurface>( kProcInvalidParameter, "vNew outside surface V domain" );
		}

		NurbsSurface out{};
		out.degreeU = surface.degreeU;
		out.degreeV = surface.degreeV;
		out.knotsU = surface.knotsU;
		out.countU = surface.countU;

		std::vector<NurbsControlPoint> rowIn( surface.countV );
		std::vector<NurbsControlPoint> rowOut;
		std::vector<double> newKnotsV;
		for ( uint32_t iu = 0u; iu < surface.countU; ++iu ) {
			for ( uint32_t iv = 0u; iv < surface.countV; ++iv ) {
				rowIn[iv] = surface.controlPoints[static_cast<size_t>( iu ) * surface.countV + iv];
			}
			proc_detail::insertKnot1D( surface.degreeV, surface.knotsV, rowIn, vNew, times, newKnotsV, rowOut );
			if ( iu == 0u ) {
				out.knotsV = newKnotsV;
				out.countV = static_cast<uint32_t>( rowOut.size() );
				out.controlPoints.resize( static_cast<size_t>( out.countU ) *
										  static_cast<size_t>( out.countV ) );
			}
			for ( uint32_t iv = 0u; iv < out.countV; ++iv ) {
				out.controlPoints[static_cast<size_t>( iu ) * out.countV + iv] = rowOut[iv];
			}
		}
		return procOk( std::move( out ) );
	}

	[[nodiscard]] ProcResult<NurbsSurfaceTessellation>
	tessellateNurbsSurface( const NurbsSurface& surface ) const {
		if ( !cfg_.enabled ) {
			return procErr<NurbsSurfaceTessellation>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( surface.controlPoints.size() !=
				 static_cast<size_t>( surface.countU ) * static_cast<size_t>( surface.countV ) ||
			 !proc_detail::validateKnotVector( surface.degreeU, surface.countU, surface.knotsU ) ||
			 !proc_detail::validateKnotVector( surface.degreeV, surface.countV, surface.knotsV ) ) {
			return procErr<NurbsSurfaceTessellation>( kProcInvalidParameter,
													  "invalid NURBS surface definition" );
		}

		const double uMin = surface.knotsU[surface.degreeU];
		const double uMax = surface.knotsU[surface.countU];
		const double vMin = surface.knotsV[surface.degreeV];
		const double vMax = surface.knotsV[surface.countV];

		auto seedAxis = [&]( const std::vector<double>& knots, uint32_t deg, uint32_t cnt, double lo,
							 double hi ) -> std::vector<double> {
			std::vector<double> pts;
			const uint32_t baseDiv = std::max<uint32_t>( 4u, cfg_.nurbsMinCurveSamples / 2u );
			for ( uint32_t i = 0u; i <= baseDiv; ++i ) {
				pts.push_back( lo + ( hi - lo ) * ( static_cast<double>( i ) / baseDiv ) );
			}
			for ( uint32_t i = deg; i <= cnt; ++i ) {
				pts.push_back( knots[i] );
			}
			std::sort( pts.begin(), pts.end() );
			std::vector<double> uniq;
			for ( const double val : pts ) {
				if ( uniq.empty() || std::abs( val - uniq.back() ) > 1e-12 ) {
					uniq.push_back( val );
				}
			}
			return uniq;
		};

		std::vector<double> uParams = seedAxis( surface.knotsU, surface.degreeU, surface.countU, uMin, uMax );
		std::vector<double> vParams = seedAxis( surface.knotsV, surface.degreeV, surface.countV, vMin, vMax );

		// Adaptive curvature refinement along U and V isolines (tensor grid -> zero T-junctions).
		const double flatEps = cfg_.nurbsAdaptiveFlatnessEpsilon;
		for ( uint32_t pass = 0u; pass < cfg_.nurbsMaxSubdivisionDepth; ++pass ) {
			std::vector<double> addU;
			for ( size_t i = 0u; i + 1u < uParams.size(); ++i ) {
				const double u0 = uParams[i];
				const double u1 = uParams[i + 1u];
				const double uMid = 0.5 * ( u0 + u1 );
				bool needsSplit = false;
				for ( size_t j = 0u; j < vParams.size(); ++j ) {
					auto s0 = evaluateNurbsSurface( surface, u0, vParams[j] );
					auto s1 = evaluateNurbsSurface( surface, u1, vParams[j] );
					auto sm = evaluateNurbsSurface( surface, uMid, vParams[j] );
					if ( !s0 || !s1 || !sm ) {
						return procErr<NurbsSurfaceTessellation>( kProcDegenerateGeometry,
																  "NURBS surface eval failed" );
					}
					const proc_detail::D3 midChord = ( proc_detail::toD3( s0.value().position ) +
													   proc_detail::toD3( s1.value().position ) ) *
													 0.5;
					if ( proc_detail::len( proc_detail::toD3( sm.value().position ) - midChord ) > flatEps ) {
						needsSplit = true;
						break;
					}
				}
				if ( needsSplit ) {
					addU.push_back( uMid );
				}
			}

			std::vector<double> addV;
			for ( size_t j = 0u; j + 1u < vParams.size(); ++j ) {
				const double v0 = vParams[j];
				const double v1 = vParams[j + 1u];
				const double vMid = 0.5 * ( v0 + v1 );
				bool needsSplit = false;
				for ( size_t i = 0u; i < uParams.size(); ++i ) {
					auto s0 = evaluateNurbsSurface( surface, uParams[i], v0 );
					auto s1 = evaluateNurbsSurface( surface, uParams[i], v1 );
					auto sm = evaluateNurbsSurface( surface, uParams[i], vMid );
					if ( !s0 || !s1 || !sm ) {
						return procErr<NurbsSurfaceTessellation>( kProcDegenerateGeometry,
																  "NURBS surface eval failed" );
					}
					const proc_detail::D3 midChord = ( proc_detail::toD3( s0.value().position ) +
													   proc_detail::toD3( s1.value().position ) ) *
													 0.5;
					if ( proc_detail::len( proc_detail::toD3( sm.value().position ) - midChord ) > flatEps ) {
						needsSplit = true;
						break;
					}
				}
				if ( needsSplit ) {
					addV.push_back( vMid );
				}
			}

			if ( addU.empty() && addV.empty() ) {
				break;
			}
			uParams.insert( uParams.end(), addU.begin(), addU.end() );
			vParams.insert( vParams.end(), addV.begin(), addV.end() );
			std::sort( uParams.begin(), uParams.end() );
			std::sort( vParams.begin(), vParams.end() );
		}

		const uint32_t nu = static_cast<uint32_t>( uParams.size() );
		const uint32_t nv = static_cast<uint32_t>( vParams.size() );
		ProceduralMesh mesh{};
		mesh.vertices.resize( static_cast<size_t>( nu ) * static_cast<size_t>( nv ) );
		const double invUSpan = 1.0 / std::max( uMax - uMin, proc_detail::kNormEps );
		const double invVSpan = 1.0 / std::max( vMax - vMin, proc_detail::kNormEps );

		for ( uint32_t i = 0u; i < nu; ++i ) {
			for ( uint32_t j = 0u; j < nv; ++j ) {
				auto s = evaluateNurbsSurface( surface, uParams[i], vParams[j] );
				if ( !s ) {
					return procErr<NurbsSurfaceTessellation>( s.error().code, s.error().message );
				}
				const auto& smp = s.value();
				auto& gv = mesh.vertices[static_cast<size_t>( i ) * nv + j];
				gv.px = smp.position.x;
				gv.py = smp.position.y;
				gv.pz = smp.position.z;
				gv.nx = smp.normal.x;
				gv.ny = smp.normal.y;
				gv.nz = smp.normal.z;
				gv.u = static_cast<float>( ( uParams[i] - uMin ) * invUSpan );
				gv.v = static_cast<float>( ( vParams[j] - vMin ) * invVSpan );
			}
		}

		mesh.indices.reserve( static_cast<size_t>( nu - 1u ) * static_cast<size_t>( nv - 1u ) * 6u );
		for ( uint32_t i = 0u; i + 1u < nu; ++i ) {
			for ( uint32_t j = 0u; j + 1u < nv; ++j ) {
				const uint32_t v00 = i * nv + j;
				const uint32_t v10 = ( i + 1u ) * nv + j;
				const uint32_t v11 = ( i + 1u ) * nv + ( j + 1u );
				const uint32_t v01 = i * nv + ( j + 1u );
				mesh.indices.push_back( v00 );
				mesh.indices.push_back( v10 );
				mesh.indices.push_back( v11 );
				mesh.indices.push_back( v00 );
				mesh.indices.push_back( v11 );
				mesh.indices.push_back( v01 );
			}
		}
		mesh.flags = kProcFlagHasNormals | kProcFlagHasUvs;
		mesh.recomputeTangents();

		const ManifoldAuditResult audit = proc_detail::auditMeshImpl( mesh, cfg_.manifoldMinTriangleArea );
		if ( audit.isManifold ) {
			mesh.flags |= kProcFlagManifold;
		}
		if ( audit.isWatertight ) {
			mesh.flags |= kProcFlagWatertight;
		}

		NurbsSurfaceTessellation res{};
		res.mesh = std::move( mesh );
		res.gridCountU = nu;
		res.gridCountV = nv;
		res.audit = audit;
		return procOk( std::move( res ) );
	}

	// 4. Hermite Dual-Contouring SDF Mesher with Sharp-Feature Preservation
	template <class SdfFn>
	[[nodiscard]] ProcResult<DualContouringResult> dualContourSdf( SdfFn&& sdfFn,
																   const DualContouringParams& params ) const {
		if ( !cfg_.enabled ) {
			return procErr<DualContouringResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<DualContouringResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		const uint32_t nx = ( params.resX > 0u ) ? params.resX : cfg_.dcDefaultGridResolution;
		const uint32_t ny = ( params.resY > 0u ) ? params.resY : cfg_.dcDefaultGridResolution;
		const uint32_t nz = ( params.resZ > 0u ) ? params.resZ : cfg_.dcDefaultGridResolution;
		if ( nx < 2u || ny < 2u || nz < 2u ) {
			return procErr<DualContouringResult>( kProcInvalidParameter,
												  "dual contouring resolution must be >= 2" );
		}
		constexpr uint32_t kMaxDcGridDim = 512u;
		constexpr uint64_t kMaxDcCornerBudget = 257ull * 257ull * 257ull;
		if ( nx > kMaxDcGridDim || ny > kMaxDcGridDim || nz > kMaxDcGridDim ) {
			return procErr<DualContouringResult>( kProcBudgetExceeded,
												  "dual contouring grid dimension exceeds maximum" );
		}
		const uint64_t cornerCount = static_cast<uint64_t>( nx + 1u ) * static_cast<uint64_t>( ny + 1u ) *
									 static_cast<uint64_t>( nz + 1u );
		if ( cornerCount > kMaxDcCornerBudget ) {
			return procErr<DualContouringResult>( kProcBudgetExceeded,
												  "dual contouring voxel count exceeds budget" );
		}
		const proc_detail::D3 bMin = proc_detail::toD3( params.bounds.min );
		const proc_detail::D3 bMax = proc_detail::toD3( params.bounds.max );
		if ( !proc_detail::isFiniteD3( bMin ) || !proc_detail::isFiniteD3( bMax ) || bMax.x <= bMin.x ||
			 bMax.y <= bMin.y || bMax.z <= bMin.z ) {
			return procErr<DualContouringResult>( kProcInvalidParameter,
												  "dual contouring bounds are degenerate" );
		}

		using RetT = std::invoke_result_t<SdfFn&, double, double, double>;
		static_assert( std::is_same_v<std::remove_cvref_t<RetT>, HermiteSample> ||
						   std::is_convertible_v<RetT, double>,
					   "SdfFn must accept (double, double, double) and return double or HermiteSample" );

		auto evalSdfOnly = [&]( proc_detail::D3 p ) -> double {
			if constexpr ( std::is_same_v<std::remove_cvref_t<RetT>, HermiteSample> ) {
				return sdfFn( p.x, p.y, p.z ).sdf;
			} else {
				return static_cast<double>( sdfFn( p.x, p.y, p.z ) );
			}
		};

		auto evalHermite = [&]( proc_detail::D3 p ) -> std::pair<double, proc_detail::D3> {
			if constexpr ( std::is_same_v<std::remove_cvref_t<RetT>, HermiteSample> ) {
				const HermiteSample hs = sdfFn( p.x, p.y, p.z );
				if ( hs.hasAnalyticNormal ) {
					return { hs.sdf, proc_detail::normalizeOr( proc_detail::toD3( hs.normal ) ) };
				}
			}
			const double h = cfg_.dcGradientEpsilon;
			const double val = evalSdfOnly( p );
			const double gx = evalSdfOnly( { p.x + h, p.y, p.z } ) - evalSdfOnly( { p.x - h, p.y, p.z } );
			const double gy = evalSdfOnly( { p.x, p.y + h, p.z } ) - evalSdfOnly( { p.x, p.y - h, p.z } );
			const double gz = evalSdfOnly( { p.x, p.y, p.z + h } ) - evalSdfOnly( { p.x, p.y, p.z - h } );
			return { val, proc_detail::normalizeOr( { gx, gy, gz } ) };
		};

		const proc_detail::D3 step{
			( bMax.x - bMin.x ) / static_cast<double>( nx ),
			( bMax.y - bMin.y ) / static_cast<double>( ny ),
			( bMax.z - bMin.z ) / static_cast<double>( nz ),
		};

		const uint32_t sx = nx + 1u;
		const uint32_t sy = ny + 1u;
		const uint32_t sz = nz + 1u;
		auto cornerIdx = [&]( uint32_t ix, uint32_t iy, uint32_t iz ) noexcept -> size_t {
			return ( static_cast<size_t>( iz ) * sy + iy ) * sx + ix;
		};
		auto cornerPos = [&]( uint32_t ix, uint32_t iy, uint32_t iz ) noexcept -> proc_detail::D3 {
			return {
				bMin.x + step.x * static_cast<double>( ix ),
				bMin.y + step.y * static_cast<double>( iy ),
				bMin.z + step.z * static_cast<double>( iz ),
			};
		};

		std::vector<double> gridSdf( static_cast<size_t>( cornerCount ) );
		for ( uint32_t iz = 0u; iz < sz; ++iz ) {
			for ( uint32_t iy = 0u; iy < sy; ++iy ) {
				for ( uint32_t ix = 0u; ix < sx; ++ix ) {
					const double d = evalSdfOnly( cornerPos( ix, iy, iz ) );
					if ( !std::isfinite( d ) ) {
						return procErr<DualContouringResult>( kProcNonFiniteInput,
															  "SDF returned non-finite value" );
					}
					gridSdf[cornerIdx( ix, iy, iz )] = d;
				}
			}
		}

		// Refine Hermite zero crossing along a sign-changing grid edge.
		auto findCrossing = [&]( proc_detail::D3 p0, double s0, proc_detail::D3 p1,
								 double s1 ) -> std::pair<proc_detail::D3, proc_detail::D3> {
			proc_detail::D3 lo = p0;
			proc_detail::D3 hi = p1;
			double fLo = s0;
			double fHi = s1;
			// Linear secant step is exact on planar faces; bisection refines curved SDFs reliably.
			const double denom = fHi - fLo;
			if ( std::abs( denom ) > proc_detail::kNormEps ) {
				const double tLin = std::clamp( -fLo / denom, 0.0, 1.0 );
				const proc_detail::D3 pLin = lo + ( hi - lo ) * tLin;
				const double fLin = evalSdfOnly( pLin );
				if ( std::abs( fLin ) <= 1e-10 ) {
					return { pLin, evalHermite( pLin ).second };
				}
				if ( ( fLin < 0.0 ) == ( fLo < 0.0 ) ) {
					lo = pLin;
					fLo = fLin;
				} else {
					hi = pLin;
					fHi = fLin;
				}
			}
			for ( uint32_t it = 0u; it < cfg_.dcHermiteBisectionSteps; ++it ) {
				const proc_detail::D3 mid = ( lo + hi ) * 0.5;
				const double fMid = evalSdfOnly( mid );
				if ( std::abs( fMid ) <= 1e-12 ) {
					lo = mid;
					hi = mid;
					break;
				}
				if ( ( fMid < 0.0 ) == ( fLo < 0.0 ) ) {
					lo = mid;
					fLo = fMid;
				} else {
					hi = mid;
					fHi = fMid;
				}
			}
			const proc_detail::D3 pCross = ( lo + hi ) * 0.5;
			return { pCross, evalHermite( pCross ).second };
		};

		auto cellIndex = [&]( uint32_t ix, uint32_t iy, uint32_t iz ) noexcept -> size_t {
			return ( static_cast<size_t>( iz ) * ny + iy ) * nx + ix;
		};
		std::vector<proc_detail::QefSolver> cellQefs( static_cast<size_t>( nx ) * ny * nz );
		std::vector<uint8_t> cellActive( static_cast<size_t>( nx ) * ny * nz, 0u );

		// Evaluate all sign-changing edges once and scatter Hermite planes into up to 4 incident cells.
		struct QuadStub {
			uint32_t c[4];
		};
		std::vector<QuadStub> quads;

		// X-aligned edges: (ix, iy, iz) -> (ix + 1, iy, iz)
		for ( uint32_t iz = 0u; iz < sz; ++iz ) {
			for ( uint32_t iy = 0u; iy < sy; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const double s0 = gridSdf[cornerIdx( ix, iy, iz )];
					const double s1 = gridSdf[cornerIdx( ix + 1u, iy, iz )];
					const bool in0 = ( s0 < 0.0 );
					const bool in1 = ( s1 < 0.0 );
					if ( in0 == in1 ) {
						continue;
					}
					const auto [pCross, nCross] =
						findCrossing( cornerPos( ix, iy, iz ), s0, cornerPos( ix + 1u, iy, iz ), s1 );
					for ( int dy = -1; dy <= 0; ++dy ) {
						const int cy = static_cast<int>( iy ) + dy;
						if ( cy < 0 || cy >= static_cast<int>( ny ) ) {
							continue;
						}
						for ( int dz = -1; dz <= 0; ++dz ) {
							const int cz = static_cast<int>( iz ) + dz;
							if ( cz < 0 || cz >= static_cast<int>( nz ) ) {
								continue;
							}
							const size_t ci =
								cellIndex( ix, static_cast<uint32_t>( cy ), static_cast<uint32_t>( cz ) );
							cellQefs[ci].addPlane( pCross, nCross );
							cellActive[ci] = 1u;
						}
					}
					if ( iy >= 1u && iy < ny && iz >= 1u && iz < nz ) {
						const uint32_t c0 = static_cast<uint32_t>( cellIndex( ix, iy - 1u, iz - 1u ) );
						const uint32_t c1 = static_cast<uint32_t>( cellIndex( ix, iy, iz - 1u ) );
						const uint32_t c2 = static_cast<uint32_t>( cellIndex( ix, iy, iz ) );
						const uint32_t c3 = static_cast<uint32_t>( cellIndex( ix, iy - 1u, iz ) );
						if ( in0 ) {
							quads.push_back( QuadStub{ { c0, c1, c2, c3 } } );
						} else {
							quads.push_back( QuadStub{ { c0, c3, c2, c1 } } );
						}
					}
				}
			}
		}

		// Y-aligned edges: (ix, iy, iz) -> (ix, iy + 1, iz)
		for ( uint32_t iz = 0u; iz < sz; ++iz ) {
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				for ( uint32_t ix = 0u; ix < sx; ++ix ) {
					const double s0 = gridSdf[cornerIdx( ix, iy, iz )];
					const double s1 = gridSdf[cornerIdx( ix, iy + 1u, iz )];
					const bool in0 = ( s0 < 0.0 );
					const bool in1 = ( s1 < 0.0 );
					if ( in0 == in1 ) {
						continue;
					}
					const auto [pCross, nCross] =
						findCrossing( cornerPos( ix, iy, iz ), s0, cornerPos( ix, iy + 1u, iz ), s1 );
					for ( int dx = -1; dx <= 0; ++dx ) {
						const int cx = static_cast<int>( ix ) + dx;
						if ( cx < 0 || cx >= static_cast<int>( nx ) ) {
							continue;
						}
						for ( int dz = -1; dz <= 0; ++dz ) {
							const int cz = static_cast<int>( iz ) + dz;
							if ( cz < 0 || cz >= static_cast<int>( nz ) ) {
								continue;
							}
							const size_t ci =
								cellIndex( static_cast<uint32_t>( cx ), iy, static_cast<uint32_t>( cz ) );
							cellQefs[ci].addPlane( pCross, nCross );
							cellActive[ci] = 1u;
						}
					}
					if ( ix >= 1u && ix < nx && iz >= 1u && iz < nz ) {
						const uint32_t c0 = static_cast<uint32_t>( cellIndex( ix - 1u, iy, iz - 1u ) );
						const uint32_t c1 = static_cast<uint32_t>( cellIndex( ix - 1u, iy, iz ) );
						const uint32_t c2 = static_cast<uint32_t>( cellIndex( ix, iy, iz ) );
						const uint32_t c3 = static_cast<uint32_t>( cellIndex( ix, iy, iz - 1u ) );
						if ( in0 ) {
							quads.push_back( QuadStub{ { c0, c1, c2, c3 } } );
						} else {
							quads.push_back( QuadStub{ { c0, c3, c2, c1 } } );
						}
					}
				}
			}
		}

		// Z-aligned edges: (ix, iy, iz) -> (ix, iy, iz + 1)
		for ( uint32_t iz = 0u; iz < nz; ++iz ) {
			for ( uint32_t iy = 0u; iy < sy; ++iy ) {
				for ( uint32_t ix = 0u; ix < sx; ++ix ) {
					const double s0 = gridSdf[cornerIdx( ix, iy, iz )];
					const double s1 = gridSdf[cornerIdx( ix, iy, iz + 1u )];
					const bool in0 = ( s0 < 0.0 );
					const bool in1 = ( s1 < 0.0 );
					if ( in0 == in1 ) {
						continue;
					}
					const auto [pCross, nCross] =
						findCrossing( cornerPos( ix, iy, iz ), s0, cornerPos( ix, iy, iz + 1u ), s1 );
					for ( int dx = -1; dx <= 0; ++dx ) {
						const int cx = static_cast<int>( ix ) + dx;
						if ( cx < 0 || cx >= static_cast<int>( nx ) ) {
							continue;
						}
						for ( int dy = -1; dy <= 0; ++dy ) {
							const int cy = static_cast<int>( iy ) + dy;
							if ( cy < 0 || cy >= static_cast<int>( ny ) ) {
								continue;
							}
							const size_t ci =
								cellIndex( static_cast<uint32_t>( cx ), static_cast<uint32_t>( cy ), iz );
							cellQefs[ci].addPlane( pCross, nCross );
							cellActive[ci] = 1u;
						}
					}
					if ( ix >= 1u && ix < nx && iy >= 1u && iy < ny ) {
						const uint32_t c0 = static_cast<uint32_t>( cellIndex( ix - 1u, iy - 1u, iz ) );
						const uint32_t c1 = static_cast<uint32_t>( cellIndex( ix, iy - 1u, iz ) );
						const uint32_t c2 = static_cast<uint32_t>( cellIndex( ix, iy, iz ) );
						const uint32_t c3 = static_cast<uint32_t>( cellIndex( ix - 1u, iy, iz ) );
						if ( in0 ) {
							quads.push_back( QuadStub{ { c0, c1, c2, c3 } } );
						} else {
							quads.push_back( QuadStub{ { c0, c3, c2, c1 } } );
						}
					}
				}
			}
		}

		DualContouringResult res{};
		std::vector<uint32_t> cellToVert( cellActive.size(), kProceduralInvalidIndex );
		for ( uint32_t iz = 0u; iz < nz; ++iz ) {
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const size_t ci = cellIndex( ix, iy, iz );
					if ( !cellActive[ci] ) {
						continue;
					}
					const proc_detail::D3 cMin = cornerPos( ix, iy, iz );
					const proc_detail::D3 cMax = cornerPos( ix + 1u, iy + 1u, iz + 1u );
					proc_detail::D3 solved{};
					double residual = 0.0;
					bool clamped = false;
					(void)cellQefs[ci].solve( cMin, cMax, cfg_.dcCellClampMargin, cfg_.dcQefSvdTolerance,
											  solved, residual, clamped );
					cellToVert[ci] = static_cast<uint32_t>( res.quadMesh.positions.size() );
					res.quadMesh.positions.push_back( proc_detail::toVec3( solved ) );
					++res.activeCells;
					if ( clamped ) {
						++res.clampedQefCells;
					}
					res.maxQefResidual = std::max( res.maxQefResidual, residual );
				}
			}
		}

		if ( res.quadMesh.positions.empty() || quads.empty() ) {
			return procErr<DualContouringResult>( kProcDegenerateGeometry,
												  "SDF produced no zero-crossing surface inside bounds" );
		}

		res.quadMesh.faceOffsets.reserve( quads.size() + 1u );
		res.quadMesh.faceIndices.reserve( quads.size() * 4u );
		res.quadMesh.faceOffsets.push_back( 0u );
		for ( const auto& q : quads ) {
			const uint32_t v0 = cellToVert[q.c[0]];
			const uint32_t v1 = cellToVert[q.c[1]];
			const uint32_t v2 = cellToVert[q.c[2]];
			const uint32_t v3 = cellToVert[q.c[3]];
			if ( v0 == kProceduralInvalidIndex || v1 == kProceduralInvalidIndex ||
				 v2 == kProceduralInvalidIndex || v3 == kProceduralInvalidIndex ) {
				continue;
			}
			res.quadMesh.faceIndices.push_back( v0 );
			res.quadMesh.faceIndices.push_back( v1 );
			res.quadMesh.faceIndices.push_back( v2 );
			res.quadMesh.faceIndices.push_back( v3 );
			res.quadMesh.faceOffsets.push_back( static_cast<uint32_t>( res.quadMesh.faceIndices.size() ) );
		}

		res.triangleMesh = res.quadMesh.toTriangleMesh( false );
		res.triangleMesh.flags |= kProcFlagSharpFeatures;
		res.audit = proc_detail::auditMeshImpl( res.triangleMesh, cfg_.manifoldMinTriangleArea );
		if ( res.audit.isWatertight ) {
			res.triangleMesh.flags |= kProcFlagWatertight;
		}
		if ( res.audit.isManifold ) {
			res.triangleMesh.flags |= kProcFlagManifold;
		}
		return procOk( std::move( res ) );
	}

	// 5. Automatic UV Chart Segmentation, Planar/LSCM Projection & Skyline Packing
	[[nodiscard]] ProcResult<UvUnwrapResult>
	unwrapAndPackUvs( const ProceduralMesh& input, UvProjectionMode mode = kUvProjectionAutoBest ) const {
		if ( !cfg_.enabled ) {
			return procErr<UvUnwrapResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<UvUnwrapResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( input.empty() ) {
			return procErr<UvUnwrapResult>( kProcEmptyInput, "UV unwrap input mesh is empty" );
		}
		if ( !input.allFinite() ) {
			return procErr<UvUnwrapResult>( kProcNonFiniteInput, "UV unwrap input has non-finite values" );
		}

		const uint32_t nTri = input.triangleCount();
		std::vector<proc_detail::D3> faceNormals( nTri );
		std::vector<double> faceAreas( nTri, 0.0 );
		std::vector<proc_detail::D3> faceCentroids( nTri );
		std::unordered_map<uint64_t, std::vector<uint32_t>> edgeToTris;
		edgeToTris.reserve( static_cast<size_t>( nTri ) * 2u );

		std::vector<uint32_t> validTris;
		validTris.reserve( nTri );
		for ( uint32_t t = 0u; t < nTri; ++t ) {
			const uint32_t ia = input.indices[t * 3u + 0u];
			const uint32_t ib = input.indices[t * 3u + 1u];
			const uint32_t ic = input.indices[t * 3u + 2u];
			if ( ia >= input.vertices.size() || ib >= input.vertices.size() || ic >= input.vertices.size() ||
				 ia == ib || ib == ic || ic == ia ) {
				continue;
			}
			const proc_detail::D3 a = proc_detail::toD3( input.vertices[ia] );
			const proc_detail::D3 b = proc_detail::toD3( input.vertices[ib] );
			const proc_detail::D3 c = proc_detail::toD3( input.vertices[ic] );
			const proc_detail::D3 cr = proc_detail::cross( b - a, c - a );
			const double area = 0.5 * proc_detail::len( cr );
			if ( area <= cfg_.manifoldMinTriangleArea ) {
				continue;
			}
			faceNormals[t] = proc_detail::normalizeOr( cr );
			faceAreas[t] = area;
			faceCentroids[t] = ( a + b + c ) / 3.0;
			validTris.push_back( t );
			edgeToTris[proc_detail::undirectedEdgeKey( ia, ib )].push_back( t );
			edgeToTris[proc_detail::undirectedEdgeKey( ib, ic )].push_back( t );
			edgeToTris[proc_detail::undirectedEdgeKey( ic, ia )].push_back( t );
		}
		if ( validTris.empty() ) {
			return procErr<UvUnwrapResult>( kProcDegenerateGeometry, "no valid triangles to unwrap" );
		}

		// Build manifold triangle adjacency.
		std::vector<std::vector<uint32_t>> triAdj( nTri );
		for ( const auto& [ek, list] : edgeToTris ) {
			(void)ek;
			if ( list.size() == 2u ) {
				triAdj[list[0]].push_back( list[1] );
				triAdj[list[1]].push_back( list[0] );
			}
		}
		for ( auto& adj : triAdj ) {
			std::sort( adj.begin(), adj.end() );
		}

		// Deterministic seed order: largest triangle area first, tie-broken by triangle index.
		std::sort( validTris.begin(), validTris.end(), [&]( uint32_t a, uint32_t b ) {
			if ( std::abs( faceAreas[a] - faceAreas[b] ) > 1e-12 ) {
				return faceAreas[a] > faceAreas[b];
			}
			return a < b;
		} );

		const double cosThresh =
			std::cos( static_cast<double>( cfg_.uvChartNormalAngleDeg ) * proc_detail::kDegToRad );
		std::vector<uint8_t> assigned( nTri, 0u );
		std::vector<std::vector<uint32_t>> rawCharts;

		for ( const uint32_t seed : validTris ) {
			if ( assigned[seed] ) {
				continue;
			}
			std::vector<uint32_t> chart;
			std::queue<uint32_t> q;
			assigned[seed] = 1u;
			q.push( seed );
			proc_detail::D3 nAccum = faceNormals[seed] * faceAreas[seed];

			while ( !q.empty() ) {
				const uint32_t cur = q.front();
				q.pop();
				chart.push_back( cur );
				const proc_detail::D3 chartN = proc_detail::normalizeOr( nAccum );
				for ( const uint32_t nb : triAdj[cur] ) {
					if ( assigned[nb] ) {
						continue;
					}
					if ( proc_detail::dot( faceNormals[nb], chartN ) >= cosThresh &&
						 proc_detail::dot( faceNormals[nb], faceNormals[cur] ) >= cosThresh ) {
						assigned[nb] = 1u;
						nAccum += faceNormals[nb] * faceAreas[nb];
						q.push( nb );
					}
				}
			}
			rawCharts.push_back( std::move( chart ) );
		}

		// Parameterize each chart; deterministically bisect any chart that folds or exceeds distortion bound.
		struct FinalChart {
			proc_detail::ChartLocalTopology topo{};
			proc_detail::ChartUvEvaluation eval{};
		};
		std::vector<FinalChart> finalCharts;
		std::vector<std::vector<uint32_t>> pending = std::move( rawCharts );
		std::reverse( pending.begin(), pending.end() );

		auto tryParameterize =
			[&]( const proc_detail::ChartLocalTopology& topo ) -> proc_detail::ChartUvEvaluation {
			if ( topo.boundaryLocalVerts.size() < 2u ) {
				return proc_detail::ChartUvEvaluation{}; // Closed manifold chart must be cut open.
			}
			proc_detail::ChartUvEvaluation planar = proc_detail::projectChartPlanar( input, topo );
			if ( mode == kUvProjectionPlanar ) {
				return planar;
			}
			proc_detail::ChartUvEvaluation lscm = proc_detail::projectChartLscm(
				input, topo, cfg_.uvLscmMaxIterations, cfg_.uvLscmConvergenceEpsilon );
			if ( mode == kUvProjectionLscm ) {
				return lscm.valid ? lscm : planar;
			}
			if ( planar.valid && lscm.valid ) {
				const double scorePlanar = std::max( planar.angleDistortion, planar.areaDistortion );
				const double scoreLscm = std::max( lscm.angleDistortion, lscm.areaDistortion );
				return ( scoreLscm < scorePlanar ) ? lscm : planar;
			}
			return lscm.valid ? lscm : planar;
		};

		while ( !pending.empty() ) {
			std::vector<uint32_t> tris = std::move( pending.back() );
			pending.pop_back();
			if ( tris.empty() ) {
				continue;
			}
			std::sort( tris.begin(), tris.end() );
			proc_detail::ChartLocalTopology topo = proc_detail::buildChartTopology( input, tris );
			proc_detail::ChartUvEvaluation eval = tryParameterize( topo );

			const double maxDist = static_cast<double>( cfg_.uvMaxChartDistortion );
			const bool acceptable =
				eval.valid && eval.angleDistortion <= maxDist && eval.areaDistortion <= maxDist;
			if ( acceptable || tris.size() == 1u ) {
				if ( !eval.valid ) {
					eval = proc_detail::projectChartPlanar( input, topo );
				}
				if ( eval.valid ) {
					finalCharts.push_back( FinalChart{ std::move( topo ), std::move( eval ) } );
				}
				continue;
			}

			// Deterministic PCA bisection along longest centroid spread axis.
			proc_detail::D3 cMean{ 0.0, 0.0, 0.0 };
			for ( const uint32_t t : tris ) {
				cMean += faceCentroids[t];
			}
			cMean = cMean / static_cast<double>( tris.size() );
			double cov[3][3]{};
			for ( const uint32_t t : tris ) {
				const proc_detail::D3 d = faceCentroids[t] - cMean;
				cov[0][0] += d.x * d.x;
				cov[0][1] += d.x * d.y;
				cov[0][2] += d.x * d.z;
				cov[1][1] += d.y * d.y;
				cov[1][2] += d.y * d.z;
				cov[2][2] += d.z * d.z;
			}
			cov[1][0] = cov[0][1];
			cov[2][0] = cov[0][2];
			cov[2][1] = cov[1][2];
			const proc_detail::Eigen3 eig = proc_detail::symmetricJacobi3x3( cov );
			uint32_t bestAxis = 0u;
			if ( eig.values[1] > eig.values[bestAxis] ) {
				bestAxis = 1u;
			}
			if ( eig.values[2] > eig.values[bestAxis] ) {
				bestAxis = 2u;
			}
			const proc_detail::D3 splitAxis = eig.vectors[bestAxis];

			std::vector<std::pair<double, uint32_t>> scored;
			scored.reserve( tris.size() );
			for ( const uint32_t t : tris ) {
				scored.emplace_back( proc_detail::dot( faceCentroids[t] - cMean, splitAxis ), t );
			}
			std::sort( scored.begin(), scored.end(), []( const auto& a, const auto& b ) {
				if ( a.first != b.first ) {
					return a.first < b.first;
				}
				return a.second < b.second;
			} );

			const size_t half = scored.size() / 2u;
			std::vector<uint32_t> leftHalf;
			std::vector<uint32_t> rightHalf;
			leftHalf.reserve( half );
			rightHalf.reserve( scored.size() - half );
			for ( size_t i = 0u; i < scored.size(); ++i ) {
				if ( i < half ) {
					leftHalf.push_back( scored[i].second );
				} else {
					rightHalf.push_back( scored[i].second );
				}
			}
			auto pushConnectedComponents = [&]( const std::vector<uint32_t>& subset ) {
				std::unordered_map<uint32_t, uint8_t> inSubset;
				inSubset.reserve( subset.size() );
				for ( const uint32_t t : subset ) {
					inSubset.emplace( t, 1u );
				}
				std::vector<std::vector<uint32_t>> comps;
				for ( const uint32_t seed : subset ) {
					auto it = inSubset.find( seed );
					if ( it == inSubset.end() || it->second == 0u ) {
						continue;
					}
					it->second = 0u;
					std::vector<uint32_t> comp;
					std::queue<uint32_t> cq;
					cq.push( seed );
					while ( !cq.empty() ) {
						const uint32_t cur = cq.front();
						cq.pop();
						comp.push_back( cur );
						for ( const uint32_t nb : triAdj[cur] ) {
							auto nit = inSubset.find( nb );
							if ( nit != inSubset.end() && nit->second != 0u ) {
								nit->second = 0u;
								cq.push( nb );
							}
						}
					}
					comps.push_back( std::move( comp ) );
				}
				for ( auto it = comps.rbegin(); it != comps.rend(); ++it ) {
					pending.push_back( std::move( *it ) );
				}
			};
			pushConnectedComponents( rightHalf );
			pushConnectedComponents( leftHalf );
		}

		if ( finalCharts.empty() ) {
			return procErr<UvUnwrapResult>( kProcDegenerateGeometry, "failed to build valid UV charts" );
		}

		// Deterministic chart order for skyline packing: tallest/widest charts first.
		std::vector<std::pair<double, double>> chartDims( finalCharts.size() );
		double totalChartArea = 0.0;
		double maxChartDim = 0.0;
		for ( size_t i = 0u; i < finalCharts.size(); ++i ) {
			chartDims[i] = { finalCharts[i].eval.width, finalCharts[i].eval.height };
			totalChartArea += chartDims[i].first * chartDims[i].second;
			maxChartDim = std::max( { maxChartDim, chartDims[i].first, chartDims[i].second } );
		}

		std::vector<uint32_t> packOrder( finalCharts.size() );
		std::iota( packOrder.begin(), packOrder.end(), 0u );
		std::sort( packOrder.begin(), packOrder.end(), [&]( uint32_t a, uint32_t b ) {
			const double ha = std::max( chartDims[a].first, chartDims[a].second );
			const double hb = std::max( chartDims[b].first, chartDims[b].second );
			if ( std::abs( ha - hb ) > 1e-12 ) {
				return ha > hb;
			}
			const double aa = chartDims[a].first * chartDims[a].second;
			const double ab = chartDims[b].first * chartDims[b].second;
			if ( std::abs( aa - ab ) > 1e-12 ) {
				return aa > ab;
			}
			return a < b;
		} );

		// Effective gutter in [0, 1] UV space (bounded so huge chart counts remain packable).
		double gutterUv =
			static_cast<double>( cfg_.uvGutterPixels ) / static_cast<double>( cfg_.uvAtlasResolution );
		const double gridCellsPerAxis = std::ceil( std::sqrt( static_cast<double>( finalCharts.size() ) ) );
		if ( gridCellsPerAxis * gutterUv >= 0.5 ) {
			gutterUv = 0.25 / std::max( 1.0, gridCellsPerAxis );
		}

		const double avail = std::max( 1e-4, 1.0 - gutterUv );
		double hiScale = std::min( avail / std::max( maxChartDim, 1e-9 ),
								   std::sqrt( 1.0 / std::max( totalChartArea, 1e-12 ) ) );
		double loScale = 0.0;
		std::vector<proc_detail::PackedRectPlacement> bestPlacements;

		// Ensure loScale packs cleanly before binary search.
		constexpr uint32_t kBinarySearchSteps = 32u;
		for ( uint32_t step = 0u; step < kBinarySearchSteps; ++step ) {
			const double mid = 0.5 * ( loScale + hiScale );
			std::vector<proc_detail::PackedRectPlacement> trial;
			if ( proc_detail::trySkylinePack( chartDims, packOrder, mid, gutterUv, trial ) ) {
				loScale = mid;
				bestPlacements = std::move( trial );
			} else {
				hiScale = mid;
			}
		}

		if ( bestPlacements.size() != finalCharts.size() ) {
			return procErr<UvUnwrapResult>( kProcDegenerateGeometry, "UV skyline atlas packing failed" );
		}

		// Build seam-split output mesh and atlas chart descriptors.
		UvUnwrapResult res{};
		res.charts.resize( finalCharts.size() );
		res.mesh.indices.reserve( input.indices.size() );
		double packedUvAreaSum = 0.0;

		for ( const auto& pl : bestPlacements ) {
			const uint32_t ci = pl.chartIdx;
			const auto& fc = finalCharts[ci];
			const double halfGutter = 0.5 * gutterUv;
			const double innerX = pl.x + halfGutter;
			const double innerY = pl.y + halfGutter;
			const double innerW = std::max( 0.0, pl.w - gutterUv );
			const double innerH = std::max( 0.0, pl.h - gutterUv );

			const uint32_t vertBase = static_cast<uint32_t>( res.mesh.vertices.size() );
			for ( size_t lv = 0u; lv < fc.topo.localVertToOrig.size(); ++lv ) {
				ProceduralVertexGpu v = input.vertices[fc.topo.localVertToOrig[lv]];
				const double lu = fc.eval.localUvs[lv].x * loScale;
				const double lvCoord = fc.eval.localUvs[lv].y * loScale;
				double atlasU = pl.rotated ? ( innerX + lvCoord ) : ( innerX + lu );
				double atlasV = pl.rotated ? ( innerY + lu ) : ( innerY + lvCoord );
				atlasU = std::clamp( atlasU, innerX, std::min( 1.0, innerX + innerW ) );
				atlasV = std::clamp( atlasV, innerY, std::min( 1.0, innerY + innerH ) );
				v.u = static_cast<float>( atlasU );
				v.v = static_cast<float>( atlasV );
				if ( v.u < 0.0f || v.u > 1.0f || v.v < 0.0f || v.v > 1.0f ) {
					++res.outOfBoundsUvCount;
				}
				res.mesh.vertices.push_back( v );
			}

			for ( const auto& lt : fc.topo.localTris ) {
				res.mesh.indices.push_back( vertBase + lt[0] );
				res.mesh.indices.push_back( vertBase + lt[1] );
				res.mesh.indices.push_back( vertBase + lt[2] );
			}

			ProceduralUvChartGpu meta{};
			meta.chartId = ci;
			meta.triangleCount = static_cast<uint32_t>( fc.topo.localTris.size() );
			meta.minU = static_cast<float>( innerX );
			meta.minV = static_cast<float>( innerY );
			meta.maxU = static_cast<float>( std::min( 1.0, innerX + innerW ) );
			meta.maxV = static_cast<float>( std::min( 1.0, innerY + innerH ) );
			meta.areaDistortion = static_cast<float>( fc.eval.areaDistortion );
			meta.angleDistortion = static_cast<float>( fc.eval.angleDistortion );
			res.charts[ci] = meta;

			packedUvAreaSum += fc.topo.surfaceArea3D * loScale * loScale;
			res.maxAreaDistortion = std::max( res.maxAreaDistortion, meta.areaDistortion );
			res.maxAngleDistortion = std::max( res.maxAngleDistortion, meta.angleDistortion );
		}

		// Verify pairwise chart AABB disjointness.
		constexpr float kOverlapEps = 1e-6f;
		for ( size_t i = 0u; i < res.charts.size(); ++i ) {
			for ( size_t j = i + 1u; j < res.charts.size(); ++j ) {
				const auto& a = res.charts[i];
				const auto& b = res.charts[j];
				const bool sep = ( a.maxU <= b.minU + kOverlapEps ) || ( b.maxU <= a.minU + kOverlapEps ) ||
								 ( a.maxV <= b.minV + kOverlapEps ) || ( b.maxV <= a.minV + kOverlapEps );
				if ( !sep ) {
					++res.overlappingChartPairs;
				}
			}
		}

		res.atlasEfficiency = static_cast<float>( std::clamp( packedUvAreaSum, 0.0, 1.0 ) );
		res.mesh.flags = input.flags | kProcFlagHasUvs;
		res.mesh.recomputeTangents();
		return procOk( std::move( res ) );
	}

	// 6A. Manifold Audit & Vertex Welding
	[[nodiscard]] ProcResult<ManifoldAuditResult> auditMesh( const ProceduralMesh& mesh ) const {
		if ( !cfg_.enabled ) {
			return procErr<ManifoldAuditResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<ManifoldAuditResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		return procOk( proc_detail::auditMeshImpl( mesh, cfg_.manifoldMinTriangleArea ) );
	}

	[[nodiscard]] ProcResult<ProceduralMesh> weldVertices( const ProceduralMesh& mesh,
														   double epsilonOverride = -1.0 ) const {
		if ( !cfg_.enabled ) {
			return procErr<ProceduralMesh>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<ProceduralMesh>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( mesh.empty() ) {
			return procErr<ProceduralMesh>( kProcEmptyInput, "weld input mesh is empty" );
		}
		if ( !mesh.allFinite() ) {
			return procErr<ProceduralMesh>( kProcNonFiniteInput, "weld input mesh has non-finite values" );
		}
		const size_t nv = mesh.vertices.size();
		for ( const uint32_t idx : mesh.indices ) {
			if ( idx >= nv ) {
				return procErr<ProceduralMesh>( kProcInvalidTopology,
												"weld input mesh has out-of-range vertex index" );
			}
		}
		const double eps = ( epsilonOverride > 0.0 && std::isfinite( epsilonOverride ) )
							   ? epsilonOverride
							   : cfg_.weldDefaultEpsilon;
		return procOk( proc_detail::weldVerticesImpl( mesh, eps, cfg_.manifoldMinTriangleArea ) );
	}

	// 6B. Garland-Heckbert QEM Mesh Decimation with Boundary & Manifold Guards
	[[nodiscard]] ProcResult<QemDecimateResult> decimateQem( const ProceduralMesh& input,
															 uint32_t targetTriangleCount,
															 bool preserveBoundaries = true ) const {
		if ( !cfg_.enabled ) {
			return procErr<QemDecimateResult>( kProcDisabled, "procedural geometry engine disabled" );
		}
		if ( !cfg_.isValid() ) {
			return procErr<QemDecimateResult>( kProcInvalidParameter, "invalid engine configuration" );
		}
		if ( input.empty() ) {
			return procErr<QemDecimateResult>( kProcEmptyInput, "QEM input mesh is empty" );
		}
		if ( !input.allFinite() ) {
			return procErr<QemDecimateResult>( kProcNonFiniteInput, "QEM input has non-finite values" );
		}
		if ( targetTriangleCount == 0u ) {
			return procErr<QemDecimateResult>( kProcInvalidParameter, "target triangle count must be >= 1" );
		}

		const uint32_t origTris = input.triangleCount();
		if ( origTris <= targetTriangleCount ) {
			QemDecimateResult trivial{};
			trivial.mesh = input;
			trivial.audit = proc_detail::auditMeshImpl( trivial.mesh, cfg_.manifoldMinTriangleArea );
			trivial.originalTriangles = origTris;
			trivial.finalTriangles = origTris;
			return procOk( std::move( trivial ) );
		}

		const uint32_t nv = input.vertexCount();
		std::vector<proc_detail::D3> pos( nv );
		for ( uint32_t i = 0u; i < nv; ++i ) {
			pos[i] = proc_detail::toD3( input.vertices[i] );
		}
		std::vector<std::array<uint32_t, 3>> tris( origTris );
		std::vector<uint8_t> triAlive( origTris, 1u );
		std::vector<uint8_t> vertAlive( nv, 1u );
		std::vector<uint8_t> vertBoundary( nv, 0u );
		std::vector<uint32_t> vertVersion( nv, 0u );
		std::vector<std::vector<uint32_t>> vertTris( nv );
		std::vector<proc_detail::SymMat4> quadrics( nv );

		std::unordered_map<uint64_t, std::vector<uint32_t>> initEdgeTris;
		initEdgeTris.reserve( static_cast<size_t>( origTris ) * 2u );

		uint32_t liveTriangles = 0u;
		for ( uint32_t t = 0u; t < origTris; ++t ) {
			const uint32_t a = input.indices[t * 3u + 0u];
			const uint32_t b = input.indices[t * 3u + 1u];
			const uint32_t c = input.indices[t * 3u + 2u];
			tris[t] = { a, b, c };
			if ( a >= nv || b >= nv || c >= nv || a == b || b == c || c == a ) {
				triAlive[t] = 0u;
				continue;
			}
			const proc_detail::D3 cr = proc_detail::cross( pos[b] - pos[a], pos[c] - pos[a] );
			const double area = 0.5 * proc_detail::len( cr );
			if ( area <= cfg_.manifoldMinTriangleArea ) {
				triAlive[t] = 0u;
				continue;
			}
			const proc_detail::D3 n = cr / ( 2.0 * area );
			const double d = -proc_detail::dot( n, pos[a] );
			const proc_detail::SymMat4 q = proc_detail::SymMat4::fromPlane( n.x, n.y, n.z, d ) * area;
			quadrics[a] += q;
			quadrics[b] += q;
			quadrics[c] += q;
			vertTris[a].push_back( t );
			vertTris[b].push_back( t );
			vertTris[c].push_back( t );
			initEdgeTris[proc_detail::undirectedEdgeKey( a, b )].push_back( t );
			initEdgeTris[proc_detail::undirectedEdgeKey( b, c )].push_back( t );
			initEdgeTris[proc_detail::undirectedEdgeKey( c, a )].push_back( t );
			++liveTriangles;
		}

		// Add perpendicular boundary constraint planes to preserve open seams & silhouettes.
		for ( const auto& [ek, tList] : initEdgeTris ) {
			if ( tList.size() == 1u ) {
				const uint32_t u = static_cast<uint32_t>( ek >> 32u );
				const uint32_t v = static_cast<uint32_t>( ek & 0xffffffffu );
				vertBoundary[u] = 1u;
				vertBoundary[v] = 1u;
				if ( preserveBoundaries && cfg_.qemBoundaryPenaltyWeight > 0.0 ) {
					const auto& tri = tris[tList[0]];
					const proc_detail::D3 fn = proc_detail::normalizeOr(
						proc_detail::cross( pos[tri[1]] - pos[tri[0]], pos[tri[2]] - pos[tri[0]] ) );
					const proc_detail::D3 edgeDir = pos[v] - pos[u];
					const double edgeLen = proc_detail::len( edgeDir );
					const proc_detail::D3 bn = proc_detail::normalizeOr( proc_detail::cross( edgeDir, fn ) );
					const double bd = -proc_detail::dot( bn, pos[u] );
					const proc_detail::SymMat4 bq =
						proc_detail::SymMat4::fromPlane( bn.x, bn.y, bn.z, bd ) *
						( cfg_.qemBoundaryPenaltyWeight * std::max( edgeLen, 1e-6 ) );
					quadrics[u] += bq;
					quadrics[v] += bq;
				}
			}
		}

		struct CollapseCandidate {
			double cost = 0.0;
			uint32_t u = 0u;
			uint32_t v = 0u;
			uint32_t verU = 0u;
			uint32_t verV = 0u;
			proc_detail::D3 targetPos{};
		};
		struct CandidateCmp {
			bool operator()( const CollapseCandidate& a, const CollapseCandidate& b ) const noexcept {
				if ( a.cost != b.cost ) {
					return a.cost > b.cost;
				}
				if ( a.u != b.u ) {
					return a.u > b.u;
				}
				return a.v > b.v;
			}
		};

		auto evaluateEdge = [&]( uint32_t uIn, uint32_t vIn ) -> CollapseCandidate {
			const uint32_t u = std::min( uIn, vIn );
			const uint32_t v = std::max( uIn, vIn );
			const proc_detail::SymMat4 q = quadrics[u] + quadrics[v];

			proc_detail::D3 bestPos = ( pos[u] + pos[v] ) * 0.5;
			double bestErr = q.evaluate( bestPos );

			const bool uBnd = ( vertBoundary[u] != 0u );
			const bool vBnd = ( vertBoundary[v] != 0u );
			if ( preserveBoundaries && uBnd != vBnd ) {
				bestPos = uBnd ? pos[u] : pos[v];
				bestErr = q.evaluate( bestPos );
			} else {
				const double eU = q.evaluate( pos[u] );
				if ( eU < bestErr ) {
					bestErr = eU;
					bestPos = pos[u];
				}
				const double eV = q.evaluate( pos[v] );
				if ( eV < bestErr ) {
					bestErr = eV;
					bestPos = pos[v];
				}
				proc_detail::D3 opt{};
				const proc_detail::D3 mid = ( pos[u] + pos[v] ) * 0.5;
				const double maxDisp = 1.5 * std::max( proc_detail::len( pos[v] - pos[u] ), 1e-6 );
				if ( q.solveOptimalPoint( opt ) && proc_detail::len( opt - mid ) <= maxDisp ) {
					const double eOpt = q.evaluate( opt );
					if ( eOpt < bestErr ) {
						bestErr = eOpt;
						bestPos = opt;
					}
				}
			}

			return CollapseCandidate{ bestErr, u, v, vertVersion[u], vertVersion[v], bestPos };
		};

		std::priority_queue<CollapseCandidate, std::vector<CollapseCandidate>, CandidateCmp> heap;
		std::vector<uint64_t> initialEdges;
		initialEdges.reserve( initEdgeTris.size() );
		for ( const auto& [ek, tl] : initEdgeTris ) {
			(void)tl;
			initialEdges.push_back( ek );
		}
		std::sort( initialEdges.begin(), initialEdges.end() );
		for ( const uint64_t ek : initialEdges ) {
			heap.push(
				evaluateEdge( static_cast<uint32_t>( ek >> 32u ), static_cast<uint32_t>( ek & 0xffffffffu ) ) );
		}

		// Strict topological link-condition + manifold edge + normal-flip validator.
		auto canCollapse = [&]( uint32_t u, uint32_t v, proc_detail::D3 targetPos,
								std::vector<uint32_t>& outSharedTris ) -> bool {
			outSharedTris.clear();
			std::vector<uint32_t> nU;
			std::vector<uint32_t> nV;
			std::vector<uint32_t> affected;

			auto addUnique = []( std::vector<uint32_t>& vec, uint32_t val ) {
				if ( std::find( vec.begin(), vec.end(), val ) == vec.end() ) {
					vec.push_back( val );
				}
			};

			for ( const uint32_t ti : vertTris[u] ) {
				if ( !triAlive[ti] ) {
					continue;
				}
				const auto& tr = tris[ti];
				const bool hasV = ( tr[0] == v || tr[1] == v || tr[2] == v );
				if ( hasV ) {
					addUnique( outSharedTris, ti );
				} else {
					addUnique( affected, ti );
				}
				for ( const uint32_t k : tr ) {
					if ( k != u && k != v ) {
						addUnique( nU, k );
					}
				}
			}
			for ( const uint32_t ti : vertTris[v] ) {
				if ( !triAlive[ti] ) {
					continue;
				}
				const auto& tr = tris[ti];
				const bool hasU = ( tr[0] == u || tr[1] == u || tr[2] == u );
				if ( !hasU ) {
					addUnique( affected, ti );
				}
				for ( const uint32_t k : tr ) {
					if ( k != u && k != v ) {
						addUnique( nV, k );
					}
				}
			}

			const size_t sharedCount = outSharedTris.size();
			if ( sharedCount != 1u && sharedCount != 2u ) {
				return false;
			}
			if ( liveTriangles <= targetTriangleCount || ( sharedCount == 2u && liveTriangles - 2u < 4u ) ) {
				return false;
			}
			if ( vertBoundary[u] && vertBoundary[v] && sharedCount != 1u ) {
				return false; // Collapsing an interior chord between two boundaries pinches the mesh.
			}

			// Link condition: |N(u) ∩ N(v)| must equal number of shared triangles.
			size_t commonCount = 0u;
			for ( const uint32_t nu : nU ) {
				if ( std::find( nV.begin(), nV.end(), nu ) != nV.end() ) {
					++commonCount;
				}
			}
			if ( commonCount != sharedCount ) {
				return false;
			}

			// Verify no duplicate/opposing triangle triples, no >2 face edge, and no normal flip.
			std::vector<std::array<uint32_t, 3>> newTriKeys;
			newTriKeys.reserve( affected.size() );
			std::unordered_map<uint64_t, uint32_t> localEdgeCount;
			for ( const uint32_t ti : affected ) {
				const auto& tr = tris[ti];
				const proc_detail::D3 oldN = proc_detail::normalizeOr(
					proc_detail::cross( pos[tr[1]] - pos[tr[0]], pos[tr[2]] - pos[tr[0]] ) );

				std::array<uint32_t, 3> nt{
					( tr[0] == v ) ? u : tr[0],
					( tr[1] == v ) ? u : tr[1],
					( tr[2] == v ) ? u : tr[2],
				};
				if ( nt[0] == nt[1] || nt[1] == nt[2] || nt[2] == nt[0] ) {
					return false;
				}
				const proc_detail::D3 p0 = ( nt[0] == u ) ? targetPos : pos[nt[0]];
				const proc_detail::D3 p1 = ( nt[1] == u ) ? targetPos : pos[nt[1]];
				const proc_detail::D3 p2 = ( nt[2] == u ) ? targetPos : pos[nt[2]];
				const proc_detail::D3 cr = proc_detail::cross( p1 - p0, p2 - p0 );
				const double newArea = 0.5 * proc_detail::len( cr );
				if ( newArea <= cfg_.manifoldMinTriangleArea ) {
					return false;
				}
				const proc_detail::D3 newN = cr / ( 2.0 * newArea );
				if ( proc_detail::dot( oldN, newN ) < cfg_.qemMaxNormalFlipCos ) {
					return false;
				}

				std::array<uint32_t, 3> sortedKey = nt;
				std::sort( sortedKey.begin(), sortedKey.end() );
				if ( std::find( newTriKeys.begin(), newTriKeys.end(), sortedKey ) != newTriKeys.end() ) {
					return false;
				}
				newTriKeys.push_back( sortedKey );

				if ( ++localEdgeCount[proc_detail::undirectedEdgeKey( nt[0], nt[1] )] > 2u ||
					 ++localEdgeCount[proc_detail::undirectedEdgeKey( nt[1], nt[2] )] > 2u ||
					 ++localEdgeCount[proc_detail::undirectedEdgeKey( nt[2], nt[0] )] > 2u ) {
					return false;
				}
			}
			return true;
		};

		uint32_t collapses = 0u;
		double maxErr = 0.0;
		std::vector<uint32_t> sharedTris;

		while ( liveTriangles > targetTriangleCount && !heap.empty() ) {
			const CollapseCandidate top = heap.top();
			heap.pop();
			if ( !vertAlive[top.u] || !vertAlive[top.v] || top.verU != vertVersion[top.u] ||
				 top.verV != vertVersion[top.v] ) {
				continue;
			}
			if ( !canCollapse( top.u, top.v, top.targetPos, sharedTris ) ) {
				continue;
			}

			// Execute collapse: merge v into u.
			for ( const uint32_t st : sharedTris ) {
				if ( triAlive[st] ) {
					triAlive[st] = 0u;
					--liveTriangles;
				}
			}

			pos[top.u] = top.targetPos;
			quadrics[top.u] += quadrics[top.v];
			vertBoundary[top.u] = ( vertBoundary[top.u] || vertBoundary[top.v] ) ? 1u : 0u;
			vertAlive[top.v] = 0u;
			++vertVersion[top.u];
			++vertVersion[top.v];

			std::vector<uint32_t> mergedTris;
			mergedTris.reserve( vertTris[top.u].size() + vertTris[top.v].size() );
			for ( const uint32_t ti : vertTris[top.u] ) {
				if ( triAlive[ti] ) {
					mergedTris.push_back( ti );
				}
			}
			for ( const uint32_t ti : vertTris[top.v] ) {
				if ( !triAlive[ti] ) {
					continue;
				}
				for ( uint32_t& idx : tris[ti] ) {
					if ( idx == top.v ) {
						idx = top.u;
					}
				}
				if ( std::find( mergedTris.begin(), mergedTris.end(), ti ) == mergedTris.end() ) {
					mergedTris.push_back( ti );
				}
			}
			vertTris[top.u] = std::move( mergedTris );
			vertTris[top.v].clear();

			++collapses;
			maxErr = std::max( maxErr, top.cost );

			// Re-evaluate all incident edges of surviving vertex u in deterministic neighbor order.
			std::vector<uint32_t> neighbors;
			for ( const uint32_t ti : vertTris[top.u] ) {
				for ( const uint32_t idx : tris[ti] ) {
					if ( idx != top.u && vertAlive[idx] &&
						 std::find( neighbors.begin(), neighbors.end(), idx ) == neighbors.end() ) {
						neighbors.push_back( idx );
					}
				}
			}
			std::sort( neighbors.begin(), neighbors.end() );
			for ( const uint32_t nb : neighbors ) {
				heap.push( evaluateEdge( top.u, nb ) );
			}
		}

		// Compact surviving mesh deterministically.
		std::vector<uint32_t> compactMap( nv, kProceduralInvalidIndex );
		ProceduralMesh outMesh{};
		outMesh.indices.reserve( static_cast<size_t>( liveTriangles ) * 3u );
		for ( uint32_t t = 0u; t < origTris; ++t ) {
			if ( !triAlive[t] ) {
				continue;
			}
			for ( const uint32_t idx : tris[t] ) {
				if ( compactMap[idx] == kProceduralInvalidIndex ) {
					compactMap[idx] = static_cast<uint32_t>( outMesh.vertices.size() );
					ProceduralVertexGpu gv = input.vertices[idx];
					gv.px = static_cast<float>( pos[idx].x );
					gv.py = static_cast<float>( pos[idx].y );
					gv.pz = static_cast<float>( pos[idx].z );
					outMesh.vertices.push_back( gv );
				}
				outMesh.indices.push_back( compactMap[idx] );
			}
		}
		outMesh.flags = input.flags;
		if ( !outMesh.empty() ) {
			outMesh.recomputeSmoothNormals();
			outMesh.recomputeTangents();
		}

		const ManifoldAuditResult audit = proc_detail::auditMeshImpl( outMesh, cfg_.manifoldMinTriangleArea );
		if ( audit.isWatertight ) {
			outMesh.flags |= kProcFlagWatertight;
		}
		if ( audit.isManifold ) {
			outMesh.flags |= kProcFlagManifold;
		}

		QemDecimateResult res{};
		res.mesh = std::move( outMesh );
		res.audit = audit;
		res.originalTriangles = origTris;
		res.finalTriangles = res.mesh.triangleCount();
		res.collapsesPerformed = collapses;
		res.maxCollapseError = maxErr;
		return procOk( std::move( res ) );
	}
};

} // namespace engine::geometry::procedural
