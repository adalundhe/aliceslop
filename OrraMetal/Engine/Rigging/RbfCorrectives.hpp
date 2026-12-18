#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::rigging {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal Pose-Space RBF Corrective Driver & Sparse Blendshape Evaluator
//
// Matches Blender/Maya pose-space sculpt correctives vertex-for-vertex:
//   - Multi-dimensional RBF interpolation in quaternion geodesic OR
//     swing-twist pose space across arbitrary multi-bone drivers.
//   - 4 analytical RBF kernels:
//       * Gaussian          : exp(-(r / sigma)^2)
//       * Multiquadric      : sqrt(r^2 + sigma^2)
//       * ThinPlateSpline   : r^2 * ln(r + eps)
//       * CompactWendlandC2 : (1 - r / sigma)_+^4 * (4 * r / sigma + 1)
//   - Build-time double-precision regularized Cholesky / pivoted-LU solver.
//   - Zero-allocation ARM64 NEON runtime evaluation across corrective channels.
//   - SparseDeltaMesh (SoA packed non-zero deltas + ARM64 NEON accumulation)
//     for shoulder, hip, knee, glove, and facial correctives!
// ============================================================================

enum class RbfKernel : uint8_t {
	Gaussian = 0,
	Multiquadric = 1,
	ThinPlateSpline = 2,
	CompactWendlandC2 = 3,
};

enum class RbfDistanceMetric : uint8_t {
	QuaternionGeodesic = 0,
	SwingTwistEuclidean = 1,
};

enum class RbfError : uint8_t {
	None = 0,
	EmptyPoseLibrary = 1,
	DimensionMismatch = 2,
	SingularSystem = 3,
	InvalidParameter = 4,
	VertexCountMismatch = 5,
};

struct RbfCorrectivesConfig {
	RbfKernel defaultKernel = RbfKernel::CompactWendlandC2;
	RbfDistanceMetric defaultDistanceMetric = RbfDistanceMetric::QuaternionGeodesic;
	uint32_t maxPoses = 512u;
	uint32_t maxDrivers = 128u;
	uint32_t maxTargets = 512u;
	float defaultRadius = 1.25f;
	float tikhonovRegularization = 1e-6f;
	float minOutputWeight = 0.0f;
	float maxOutputWeight = 1.0f;
	float activationEpsilon = 1e-4f;
	float sparseDeltaEpsilon = 1e-5f;
	bool renormalizeNormals = true;

	[[nodiscard]] static engine::core::ConfigResult<RbfCorrectivesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RbfCorrectivesConfig cfg{};
		const std::string kStr = r.requireString( "default_kernel" );
		if ( kStr == "gaussian" ) {
			cfg.defaultKernel = RbfKernel::Gaussian;
		} else if ( kStr == "multiquadric" ) {
			cfg.defaultKernel = RbfKernel::Multiquadric;
		} else if ( kStr == "thin_plate_spline" ) {
			cfg.defaultKernel = RbfKernel::ThinPlateSpline;
		} else if ( kStr == "wendland_c2" ) {
			cfg.defaultKernel = RbfKernel::CompactWendlandC2;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_kernel",
					"expected gaussian, multiquadric, thin_plate_spline, or wendland_c2" );
		}

		const std::string mStr = r.requireString( "default_distance_metric" );
		if ( mStr == "quaternion_geodesic" ) {
			cfg.defaultDistanceMetric = RbfDistanceMetric::QuaternionGeodesic;
		} else if ( mStr == "swing_twist_euclidean" ) {
			cfg.defaultDistanceMetric = RbfDistanceMetric::SwingTwistEuclidean;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_distance_metric",
					"expected quaternion_geodesic or swing_twist_euclidean" );
		}

		cfg.maxPoses = r.requireUint( "max_poses", 1u, 16384u );
		cfg.maxDrivers = r.requireUint( "max_drivers", 1u, 4096u );
		cfg.maxTargets = r.requireUint( "max_targets", 1u, 65535u );
		cfg.defaultRadius = r.requireFloat( "default_radius", 1e-4f, 10000.f );
		cfg.tikhonovRegularization = r.requireFloat( "tikhonov_regularization", 0.f, 100.f );
		cfg.minOutputWeight = r.requireFloat( "min_output_weight", -100.f, 0.f );
		cfg.maxOutputWeight = r.requireFloat( "max_output_weight", 0.01f, 100.f );
		cfg.activationEpsilon = r.requireFloat( "activation_epsilon", 0.f, 1.f );
		cfg.sparseDeltaEpsilon = r.requireFloat( "sparse_delta_epsilon", 0.f, 10.f );
		cfg.renormalizeNormals = r.requireBool( "renormalize_normals" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<RbfCorrectivesConfig>( std::move( st ).error() );
		return engine::core::configOk<RbfCorrectivesConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RbfCorrectivesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RbfCorrectivesConfig>( "Rigging/RbfCorrectives" );
	}
};

namespace rbf_math {

inline double evalKernel( RbfKernel k, double r, double radius ) noexcept {
	const double sigma = std::max( radius, 1e-5 );
	switch ( k ) {
		case RbfKernel::Gaussian: {
			const double u = r / sigma;
			return std::exp( -( u * u ) );
		}
		case RbfKernel::Multiquadric:
			return std::sqrt( r * r + sigma * sigma );
		case RbfKernel::ThinPlateSpline: {
			if ( r <= 1e-12 )
				return 0.0;
			return r * r * std::log( r + 1e-9 );
		}
		case RbfKernel::CompactWendlandC2: {
			const double u = r / sigma;
			if ( u >= 1.0 )
				return 0.0;
			const double om = 1.0 - u;
			const double om2 = om * om;
			return ( om2 * om2 ) * ( 4.0 * u + 1.0 );
		}
	}
	return 0.0;
}

inline V3 swingTwistCoords( Quat q, V3 twistAxis ) noexcept {
	Quat swing{}, twist{};
	float twistAng = 0.f;
	ik_math::decomposeSwingTwist( q, twistAxis, swing, twist, twistAng );
	V3 ax{}, ay{}, az{};
	ik_math::makeJointFrame( twistAxis, V3{ 0.f, 1.f, 0.f }, ax, ay, az );
	const V3 sv = engine::animation::quatToRotVec( swing );
	return V3{ simd_dot( sv, ay ), simd_dot( sv, az ), twistAng };
}

// General double-precision linear solver A * X = B (n x n matrix A, n x m RHS B)
// using Cholesky fast-path when SPD, falling back cleanly to partial-pivoting LU!
inline bool solveLinearSystemMultiRhs( std::span<const double> A, std::span<const double> B,
									   std::span<double> X, uint32_t n, uint32_t m ) {
	// Attempt Cholesky first (exact for SPD kernels like Gaussian and CompactWendlandC2).
	std::vector<double> L( size_t( n ) * size_t( n ), 0.0 );
	bool spd = true;
	for ( uint32_t i = 0u; i < n && spd; ++i ) {
		for ( uint32_t j = 0u; j <= i; ++j ) {
			double sum = A[size_t( i ) * n + j];
			for ( uint32_t k = 0u; k < j; ++k )
				sum -= L[size_t( i ) * n + k] * L[size_t( j ) * n + k];
			if ( i == j ) {
				if ( !( sum > 1e-12 && std::isfinite( sum ) ) ) {
					spd = false;
					break;
				}
				L[size_t( i ) * n + j] = std::sqrt( sum );
			} else {
				L[size_t( i ) * n + j] = sum / L[size_t( j ) * n + j];
			}
		}
	}
	if ( spd ) {
		std::vector<double> y( n, 0.0 );
		for ( uint32_t col = 0u; col < m; ++col ) {
			for ( uint32_t i = 0u; i < n; ++i ) {
				double sum = B[size_t( i ) * m + col];
				for ( uint32_t k = 0u; k < i; ++k )
					sum -= L[size_t( i ) * n + k] * y[k];
				y[i] = sum / L[size_t( i ) * n + i];
			}
			for ( uint32_t i = n; i-- > 0u; ) {
				double sum = y[i];
				for ( uint32_t k = i + 1u; k < n; ++k )
					sum -= L[size_t( k ) * n + i] * X[size_t( k ) * m + col];
				X[size_t( i ) * m + col] = sum / L[size_t( i ) * n + i];
			}
		}
		return true;
	}

	// Partial-pivoting LU decomposition (exact for Multiquadric & ThinPlateSpline!).
	std::vector<double> lu( A.begin(), A.end() );
	std::vector<uint32_t> piv( n );
	for ( uint32_t i = 0u; i < n; ++i )
		piv[i] = i;

	for ( uint32_t k = 0u; k < n; ++k ) {
		uint32_t bestRow = k;
		double bestVal = std::fabs( lu[size_t( k ) * n + k] );
		for ( uint32_t i = k + 1u; i < n; ++i ) {
			const double v = std::fabs( lu[size_t( i ) * n + k] );
			if ( v > bestVal ) {
				bestVal = v;
				bestRow = i;
			}
		}
		if ( !( bestVal > 1e-12 && std::isfinite( bestVal ) ) )
			return false;
		if ( bestRow != k ) {
			std::swap( piv[k], piv[bestRow] );
			for ( uint32_t j = 0u; j < n; ++j )
				std::swap( lu[size_t( k ) * n + j], lu[size_t( bestRow ) * n + j] );
		}
		const double diag = lu[size_t( k ) * n + k];
		for ( uint32_t i = k + 1u; i < n; ++i ) {
			lu[size_t( i ) * n + k] /= diag;
			const double factor = lu[size_t( i ) * n + k];
			for ( uint32_t j = k + 1u; j < n; ++j )
				lu[size_t( i ) * n + j] -= factor * lu[size_t( k ) * n + j];
		}
	}

	std::vector<double> y( n, 0.0 );
	for ( uint32_t col = 0u; col < m; ++col ) {
		for ( uint32_t i = 0u; i < n; ++i ) {
			double sum = B[size_t( piv[i] ) * m + col];
			for ( uint32_t k = 0u; k < i; ++k )
				sum -= lu[size_t( i ) * n + k] * y[k];
			y[i] = sum;
		}
		for ( uint32_t i = n; i-- > 0u; ) {
			double sum = y[i];
			for ( uint32_t k = i + 1u; k < n; ++k )
				sum -= lu[size_t( i ) * n + k] * X[size_t( k ) * m + col];
			X[size_t( i ) * m + col] = sum / lu[size_t( i ) * n + i];
		}
	}
	return true;
}

} // namespace rbf_math

// ============================================================================
// Pose-Space RBF Corrective Solver (Build-Time Solve + Zero-Alloc NEON Eval)
// ============================================================================

struct RbfDriverBone {
	uint32_t boneIndex = 0u;
	float weight = 1.0f;
	V3 twistAxisLocal{ 1.f, 0.f, 0.f };
};

struct RbfPoseSample {
	std::string name{};
	std::vector<Quat> driverLocalRots; // Same count as driverBones (relative to bind pose or local)
	std::vector<float> targetWeights;  // Same count as outputTargets
};

class RbfCorrectiveSolver {
	RbfKernel kernel_ = RbfKernel::CompactWendlandC2;
	RbfDistanceMetric metric_ = RbfDistanceMetric::QuaternionGeodesic;
	float radius_ = 1.25f;
	float minWeight_ = 0.f;
	float maxWeight_ = 1.f;

	std::vector<RbfDriverBone> drivers_;
	std::vector<std::string> targetNames_;
	uint32_t poseCount_ = 0u;
	uint32_t targetCount_ = 0u;
	uint32_t paddedTargetCount_ = 0u;

	// Pose centers: [poseIdx * drivers.size() + driverIdx]
	std::vector<Quat> centerRots_;
	std::vector<V3> centerSwingTwist_;

	// Solved interpolation weight matrix W: [poseIdx * paddedTargetCount + targetIdx]
	// (4-wide aligned rows for ARM64 NEON FMA accumulation!)
	std::vector<float> weightMatrix_;
	// Optional constant polynomial bias C0: [targetIdx] (used by ThinPlateSpline for constant reproduction).
	std::vector<float> constantBias_;

	float poseDistance( std::span<const Quat> queryRots, uint32_t poseIdx ) const noexcept {
		const size_t dCount = drivers_.size();
		const size_t base = size_t( poseIdx ) * dCount;
		float sumSq = 0.f;
		if ( metric_ == RbfDistanceMetric::QuaternionGeodesic ) {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const float ang = engine::animation::quatAngleBetween( queryRots[d], centerRots_[base + d] );
				const float w = drivers_[d].weight;
				sumSq += w * ang * ang;
			}
		} else {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const V3 qSt = rbf_math::swingTwistCoords( queryRots[d], drivers_[d].twistAxisLocal );
				const V3 diff = qSt - centerSwingTwist_[base + d];
				sumSq += drivers_[d].weight * simd_length_squared( diff );
			}
		}
		return std::sqrt( std::max( 0.f, sumSq ) );
	}

	static double centerDistance( const RbfCorrectiveSolver& s, uint32_t i, uint32_t j ) noexcept {
		const size_t dCount = s.drivers_.size();
		const size_t baseI = size_t( i ) * dCount;
		const size_t baseJ = size_t( j ) * dCount;
		double sumSq = 0.0;
		if ( s.metric_ == RbfDistanceMetric::QuaternionGeodesic ) {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const double ang = double(
					engine::animation::quatAngleBetween( s.centerRots_[baseI + d], s.centerRots_[baseJ + d] ) );
				sumSq += double( s.drivers_[d].weight ) * ang * ang;
			}
		} else {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const V3 diff = s.centerSwingTwist_[baseI + d] - s.centerSwingTwist_[baseJ + d];
				sumSq += double( s.drivers_[d].weight ) * double( simd_length_squared( diff ) );
			}
		}
		return std::sqrt( std::max( 0.0, sumSq ) );
	}

public:
	static fx::Result<RbfCorrectiveSolver, RbfError>
	build( std::span<const RbfDriverBone> drivers, std::span<const std::string> targetNames,
		   std::span<const RbfPoseSample> poses, RbfCorrectivesConfig cfg = {}, float overrideRadius = -1.f,
		   RbfKernel overrideKernel = RbfKernel::CompactWendlandC2, bool useOverrideKernel = false ) {
		if ( drivers.empty() || targetNames.empty() || poses.empty() )
			return fx::Result<RbfCorrectiveSolver, RbfError>::failure( RbfError::EmptyPoseLibrary );

		const uint32_t nPoses = uint32_t( poses.size() );
		const uint32_t nDrivers = uint32_t( drivers.size() );
		const uint32_t nTargets = uint32_t( targetNames.size() );
		if ( nPoses > cfg.maxPoses || nDrivers > cfg.maxDrivers || nTargets > cfg.maxTargets )
			return fx::Result<RbfCorrectiveSolver, RbfError>::failure( RbfError::InvalidParameter );

		for ( const auto& p : poses ) {
			if ( p.driverLocalRots.size() != nDrivers || p.targetWeights.size() != nTargets )
				return fx::Result<RbfCorrectiveSolver, RbfError>::failure( RbfError::DimensionMismatch );
		}

		RbfCorrectiveSolver solver{};
		solver.kernel_ = useOverrideKernel ? overrideKernel : cfg.defaultKernel;
		solver.metric_ = cfg.defaultDistanceMetric;
		solver.radius_ = ( overrideRadius > 0.f ) ? overrideRadius : cfg.defaultRadius;
		solver.minWeight_ = cfg.minOutputWeight;
		solver.maxWeight_ = cfg.maxOutputWeight;
		solver.drivers_.assign( drivers.begin(), drivers.end() );
		solver.targetNames_.assign( targetNames.begin(), targetNames.end() );
		solver.poseCount_ = nPoses;
		solver.targetCount_ = nTargets;
		solver.paddedTargetCount_ = ( nTargets + 3u ) & ~3u;

		solver.centerRots_.resize( size_t( nPoses ) * nDrivers );
		solver.centerSwingTwist_.resize( size_t( nPoses ) * nDrivers );
		for ( uint32_t i = 0u; i < nPoses; ++i ) {
			for ( uint32_t d = 0u; d < nDrivers; ++d ) {
				const Quat q = engine::animation::quatNormalize( poses[i].driverLocalRots[d] );
				solver.centerRots_[size_t( i ) * nDrivers + d] = q;
				solver.centerSwingTwist_[size_t( i ) * nDrivers + d] =
					rbf_math::swingTwistCoords( q, drivers[d].twistAxisLocal );
			}
		}

		const double reg = double( std::max( 0.f, cfg.tikhonovRegularization ) );

		if ( solver.kernel_ == RbfKernel::ThinPlateSpline ) {
			// Order-0 polynomial augmentation: f(x) = sum_i w_i * phi(||x - x_i||) + c0, sum_i w_i = 0.
			// Guarantees exact constant reproduction (including single-sample pose libraries!).
			const uint32_t augN = nPoses + 1u;
			std::vector<double> AugPhi( size_t( augN ) * augN, 0.0 );
			std::vector<double> AugY( size_t( augN ) * nTargets, 0.0 );
			std::vector<double> AugW( size_t( augN ) * nTargets, 0.0 );

			for ( uint32_t i = 0u; i < nPoses; ++i ) {
				for ( uint32_t j = 0u; j < nPoses; ++j ) {
					const double dist = ( i == j ) ? 0.0 : centerDistance( solver, i, j );
					double phi = rbf_math::evalKernel( solver.kernel_, dist, double( solver.radius_ ) );
					if ( i == j )
						phi += reg;
					AugPhi[size_t( i ) * augN + j] = phi;
				}
				AugPhi[size_t( i ) * augN + nPoses] = 1.0;
				AugPhi[size_t( nPoses ) * augN + i] = 1.0;
				for ( uint32_t t = 0u; t < nTargets; ++t )
					AugY[size_t( i ) * nTargets + t] = double( poses[i].targetWeights[t] );
			}

			if ( !rbf_math::solveLinearSystemMultiRhs( AugPhi, AugY, AugW, augN, nTargets ) )
				return fx::Result<RbfCorrectiveSolver, RbfError>::failure( RbfError::SingularSystem );

			solver.weightMatrix_.assign( size_t( nPoses ) * solver.paddedTargetCount_, 0.f );
			for ( uint32_t i = 0u; i < nPoses; ++i ) {
				for ( uint32_t t = 0u; t < nTargets; ++t )
					solver.weightMatrix_[size_t( i ) * solver.paddedTargetCount_ + t] =
						float( AugW[size_t( i ) * nTargets + t] );
			}
			solver.constantBias_.assign( solver.paddedTargetCount_, 0.f );
			for ( uint32_t t = 0u; t < nTargets; ++t )
				solver.constantBias_[t] = float( AugW[size_t( nPoses ) * nTargets + t] );
			return fx::Result<RbfCorrectiveSolver, RbfError>::success( std::move( solver ) );
		}

		// Assemble symmetric N x N RBF kernel matrix Phi + lambda * I and N x M RHS Y.
		std::vector<double> Phi( size_t( nPoses ) * nPoses, 0.0 );
		std::vector<double> Y( size_t( nPoses ) * nTargets, 0.0 );
		std::vector<double> W( size_t( nPoses ) * nTargets, 0.0 );

		for ( uint32_t i = 0u; i < nPoses; ++i ) {
			for ( uint32_t j = 0u; j < nPoses; ++j ) {
				const double dist = ( i == j ) ? 0.0 : centerDistance( solver, i, j );
				double phi = rbf_math::evalKernel( solver.kernel_, dist, double( solver.radius_ ) );
				if ( i == j )
					phi += reg;
				Phi[size_t( i ) * nPoses + j] = phi;
			}
			for ( uint32_t t = 0u; t < nTargets; ++t )
				Y[size_t( i ) * nTargets + t] = double( poses[i].targetWeights[t] );
		}

		if ( !rbf_math::solveLinearSystemMultiRhs( Phi, Y, W, nPoses, nTargets ) )
			return fx::Result<RbfCorrectiveSolver, RbfError>::failure( RbfError::SingularSystem );

		solver.weightMatrix_.assign( size_t( nPoses ) * solver.paddedTargetCount_, 0.f );
		for ( uint32_t i = 0u; i < nPoses; ++i ) {
			for ( uint32_t t = 0u; t < nTargets; ++t )
				solver.weightMatrix_[size_t( i ) * solver.paddedTargetCount_ + t] =
					float( W[size_t( i ) * nTargets + t] );
		}
		return fx::Result<RbfCorrectiveSolver, RbfError>::success( std::move( solver ) );
	}

	uint32_t poseCount() const noexcept { return poseCount_; }
	uint32_t targetCount() const noexcept { return targetCount_; }
	uint32_t driverCount() const noexcept { return uint32_t( drivers_.size() ); }
	std::span<const std::string> targetNames() const noexcept { return targetNames_; }
	std::span<const RbfDriverBone> drivers() const noexcept { return drivers_; }
	RbfKernel kernel() const noexcept { return kernel_; }

	size_t memoryBytes() const noexcept {
		return sizeof( RbfCorrectiveSolver ) + drivers_.size() * sizeof( RbfDriverBone ) +
			   centerRots_.size() * sizeof( Quat ) + centerSwingTwist_.size() * sizeof( V3 ) +
			   weightMatrix_.size() * sizeof( float ) + constantBias_.size() * sizeof( float );
	}

private:
	float poseDistanceFromPose( const PoseBuffer& pose, uint32_t poseIdx ) const noexcept {
		const size_t dCount = drivers_.size();
		const size_t base = size_t( poseIdx ) * dCount;
		float sumSq = 0.f;
		if ( metric_ == RbfDistanceMetric::QuaternionGeodesic ) {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const uint32_t b = drivers_[d].boneIndex;
				const Quat q = ( b < pose.boneCount ) ? pose.localRot( b ) : Quat::identity();
				const float ang = engine::animation::quatAngleBetween( q, centerRots_[base + d] );
				sumSq += drivers_[d].weight * ang * ang;
			}
		} else {
			for ( size_t d = 0u; d < dCount; ++d ) {
				const uint32_t b = drivers_[d].boneIndex;
				const Quat q = ( b < pose.boneCount ) ? pose.localRot( b ) : Quat::identity();
				const V3 qSt = rbf_math::swingTwistCoords( q, drivers_[d].twistAxisLocal );
				const V3 diff = qSt - centerSwingTwist_[base + d];
				sumSq += drivers_[d].weight * simd_length_squared( diff );
			}
		}
		return std::sqrt( std::max( 0.f, sumSq ) );
	}

	template <class DistFn>
	void evaluateWithDistanceFn( DistFn&& distFn, std::span<float> outWeights,
								 bool clampOutputs ) const noexcept {
		const uint32_t nOut = targetCount_;
		if ( !constantBias_.empty() ) {
			for ( uint32_t t = 0u; t < nOut; ++t )
				outWeights[t] = constantBias_[t];
		} else {
			std::fill( outWeights.begin(), outWeights.begin() + nOut, 0.f );
		}

		for ( uint32_t i = 0u; i < poseCount_; ++i ) {
			const float dist = distFn( i );
			const float phi = float( rbf_math::evalKernel( kernel_, double( dist ), double( radius_ ) ) );
			if ( phi == 0.f )
				continue;
			const float* wRow = &weightMatrix_[size_t( i ) * paddedTargetCount_];
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const float32x4_t vPhi = vdupq_n_f32( phi );
			uint32_t t = 0u;
			const uint32_t simdEnd = nOut & ~3u;
			for ( ; t < simdEnd; t += 4u ) {
				const float32x4_t acc = vld1q_f32( outWeights.data() + t );
				const float32x4_t wv = vld1q_f32( wRow + t );
				vst1q_f32( outWeights.data() + t, vfmaq_f32( acc, wv, vPhi ) );
			}
			for ( ; t < nOut; ++t )
				outWeights[t] += wRow[t] * phi;
#else
			for ( uint32_t t = 0u; t < nOut; ++t )
				outWeights[t] += wRow[t] * phi;
#endif
		}

		if ( clampOutputs ) {
			for ( uint32_t t = 0u; t < nOut; ++t )
				outWeights[t] = std::clamp( outWeights[t], minWeight_, maxWeight_ );
		}
	}

public:
	// Zero-heap-allocation NEON evaluation from driver rotations into caller-owned output span!
	// Caller must pass `outWeights.size() >= paddedTargetCount()` (or >= targetCount() for scalar tail).
	void evaluateRots( std::span<const Quat> queryRots, std::span<float> outWeights,
					   bool clampOutputs = true ) const noexcept {
		if ( poseCount_ == 0u || targetCount_ == 0u || queryRots.size() < drivers_.size() ||
			 outWeights.size() < targetCount_ ) {
			return;
		}
		evaluateWithDistanceFn( [&]( uint32_t i ) noexcept { return poseDistance( queryRots, i ); }, outWeights,
								clampOutputs );
	}

	// Zero-heap-allocation, thread-safe evaluation directly from a live PoseBuffer for ARBITRARY driver counts!
	void evaluate( const PoseBuffer& pose, std::span<float> outWeights,
				   bool clampOutputs = true ) const noexcept {
		if ( poseCount_ == 0u || targetCount_ == 0u || outWeights.size() < targetCount_ )
			return;
		evaluateWithDistanceFn( [&]( uint32_t i ) noexcept { return poseDistanceFromPose( pose, i ); },
								outWeights, clampOutputs );
	}
};

// ============================================================================
// Vertex-Exact Sparse Blendshape / Corrective Delta Mesh (SoA + ARM64 NEON)
// ============================================================================

struct SparseDeltaTarget {
	std::string name{};
	uint32_t baseVertexCount = 0u;
	uint32_t activeCount = 0u;
	// Packed non-zero vertex deltas (padded to multiple of 4 for NEON streaming).
	std::vector<uint32_t> vertexIndices;
	std::vector<float> dx, dy, dz;
	std::vector<float> dnx, dny, dnz;
	bool hasNormalDeltas = false;
	bool contiguousSpan = false; // True when vertexIndices[k] == firstVertex + k (enables direct NEON vfma!)
	uint32_t firstContiguousVertex = 0u;

	static SparseDeltaTarget buildFromDense( std::string targetName, std::span<const V3> posDeltas,
											 std::span<const V3> normDeltas = {}, float eps = 1e-5f ) {
		SparseDeltaTarget out{};
		out.name = std::move( targetName );
		out.baseVertexCount = uint32_t( posDeltas.size() );
		out.hasNormalDeltas = ( normDeltas.size() == posDeltas.size() );

		const float epsSq = eps * eps;
		for ( uint32_t i = 0u; i < out.baseVertexCount; ++i ) {
			const float p2 = simd_length_squared( posDeltas[i] );
			const float n2 = out.hasNormalDeltas ? simd_length_squared( normDeltas[i] ) : 0.f;
			if ( p2 > epsSq || n2 > epsSq ) {
				out.vertexIndices.push_back( i );
				out.dx.push_back( posDeltas[i].x );
				out.dy.push_back( posDeltas[i].y );
				out.dz.push_back( posDeltas[i].z );
				if ( out.hasNormalDeltas ) {
					out.dnx.push_back( normDeltas[i].x );
					out.dny.push_back( normDeltas[i].y );
					out.dnz.push_back( normDeltas[i].z );
				}
			}
		}

		out.activeCount = uint32_t( out.vertexIndices.size() );
		if ( out.activeCount > 0u ) {
			out.contiguousSpan = true;
			out.firstContiguousVertex = out.vertexIndices[0];
			for ( uint32_t k = 1u; k < out.activeCount; ++k ) {
				if ( out.vertexIndices[k] != out.firstContiguousVertex + k ) {
					out.contiguousSpan = false;
					break;
				}
			}
		}

		// Pad delta arrays to multiple of 4 with zeros so NEON loads never read out of bounds.
		const uint32_t padded = ( out.activeCount + 3u ) & ~3u;
		out.dx.resize( padded, 0.f );
		out.dy.resize( padded, 0.f );
		out.dz.resize( padded, 0.f );
		if ( out.hasNormalDeltas ) {
			out.dnx.resize( padded, 0.f );
			out.dny.resize( padded, 0.f );
			out.dnz.resize( padded, 0.f );
		}
		return out;
	}
};

struct SoADeformMesh {
	uint32_t vertexCount = 0u;
	uint32_t paddedCount = 0u;
	std::vector<float> posX, posY, posZ;
	std::vector<float> normX, normY, normZ;

	void resize( uint32_t count ) {
		vertexCount = count;
		paddedCount = ( count + 3u ) & ~3u;
		posX.assign( paddedCount, 0.f );
		posY.assign( paddedCount, 0.f );
		posZ.assign( paddedCount, 0.f );
		normX.assign( paddedCount, 0.f );
		normY.assign( paddedCount, 0.f );
		normZ.assign( paddedCount, 1.f );
	}

	V3 position( uint32_t i ) const noexcept { return V3{ posX[i], posY[i], posZ[i] }; }
	V3 normal( uint32_t i ) const noexcept { return V3{ normX[i], normY[i], normZ[i] }; }
};

class SparseDeltaMesh {
	uint32_t vertexCount_ = 0u;
	std::vector<SparseDeltaTarget> targets_;

public:
	explicit SparseDeltaMesh( uint32_t vertexCount = 0u ) noexcept : vertexCount_( vertexCount ) {}

	fx::Result<uint32_t, RbfError> addTarget( SparseDeltaTarget target ) {
		if ( vertexCount_ == 0u )
			vertexCount_ = target.baseVertexCount;
		if ( target.baseVertexCount != vertexCount_ )
			return fx::Result<uint32_t, RbfError>::failure( RbfError::VertexCountMismatch );
		if ( target.activeCount > vertexCount_ )
			return fx::Result<uint32_t, RbfError>::failure( RbfError::InvalidParameter );
		if ( target.dx.size() < target.activeCount || target.dy.size() < target.activeCount ||
			 target.dz.size() < target.activeCount ) {
			return fx::Result<uint32_t, RbfError>::failure( RbfError::DimensionMismatch );
		}
		if ( target.hasNormalDeltas &&
			 ( target.dnx.size() < target.activeCount || target.dny.size() < target.activeCount ||
			   target.dnz.size() < target.activeCount ) ) {
			return fx::Result<uint32_t, RbfError>::failure( RbfError::DimensionMismatch );
		}
		if ( target.activeCount > 0u ) {
			if ( !target.vertexIndices.empty() ) {
				if ( target.vertexIndices.size() < target.activeCount )
					return fx::Result<uint32_t, RbfError>::failure( RbfError::DimensionMismatch );
				for ( uint32_t k = 0u; k < target.activeCount; ++k ) {
					if ( target.vertexIndices[k] >= vertexCount_ )
						return fx::Result<uint32_t, RbfError>::failure( RbfError::InvalidParameter );
				}
				target.contiguousSpan = true;
				target.firstContiguousVertex = target.vertexIndices[0];
				for ( uint32_t k = 1u; k < target.activeCount; ++k ) {
					if ( uint64_t( target.vertexIndices[k] ) !=
						 uint64_t( target.firstContiguousVertex ) + uint64_t( k ) ) {
						target.contiguousSpan = false;
						break;
					}
				}
			} else if ( target.contiguousSpan ) {
				if ( uint64_t( target.firstContiguousVertex ) + uint64_t( target.activeCount ) >
					 uint64_t( vertexCount_ ) ) {
					return fx::Result<uint32_t, RbfError>::failure( RbfError::InvalidParameter );
				}
				target.vertexIndices.resize( target.activeCount );
				for ( uint32_t k = 0u; k < target.activeCount; ++k )
					target.vertexIndices[k] = target.firstContiguousVertex + k;
			} else {
				return fx::Result<uint32_t, RbfError>::failure( RbfError::DimensionMismatch );
			}
			const uint64_t padded64 = ( uint64_t( target.activeCount ) + 3ull ) & ~3ull;
			if ( padded64 > uint64_t( std::numeric_limits<uint32_t>::max() ) )
				return fx::Result<uint32_t, RbfError>::failure( RbfError::InvalidParameter );
			const size_t padded = size_t( padded64 );
			if ( target.dx.size() < padded )
				target.dx.resize( padded, 0.f );
			if ( target.dy.size() < padded )
				target.dy.resize( padded, 0.f );
			if ( target.dz.size() < padded )
				target.dz.resize( padded, 0.f );
			if ( target.hasNormalDeltas ) {
				if ( target.dnx.size() < padded )
					target.dnx.resize( padded, 0.f );
				if ( target.dny.size() < padded )
					target.dny.resize( padded, 0.f );
				if ( target.dnz.size() < padded )
					target.dnz.resize( padded, 0.f );
			}
		}
		const uint32_t idx = uint32_t( targets_.size() );
		targets_.push_back( std::move( target ) );
		return fx::Result<uint32_t, RbfError>::success( idx );
	}

	uint32_t vertexCount() const noexcept { return vertexCount_; }
	uint32_t targetCount() const noexcept { return uint32_t( targets_.size() ); }
	std::span<const SparseDeltaTarget> targets() const noexcept { return targets_; }

	// Exact sparse float32 memory bytes vs UE 5.9 dense morph target baseline (24 B/vert/target: pos+norm).
	size_t memoryBytes() const noexcept {
		size_t bytes = sizeof( SparseDeltaMesh );
		for ( const auto& t : targets_ ) {
			bytes += sizeof( SparseDeltaTarget ) + t.name.size();
			bytes += t.vertexIndices.size() * sizeof( uint32_t );
			bytes += ( t.dx.size() + t.dy.size() + t.dz.size() ) * sizeof( float );
			if ( t.hasNormalDeltas )
				bytes += ( t.dnx.size() + t.dny.size() + t.dnz.size() ) * sizeof( float );
		}
		return bytes;
	}

	// Compact int16-quantized sparse storage size (6 B/active vert contiguous, 10 B/active vert indexed).
	size_t quantizedSparseBytes() const noexcept {
		size_t bytes = sizeof( SparseDeltaMesh );
		for ( const auto& t : targets_ ) {
			bytes += sizeof( uint32_t ) * 4u + sizeof( float ) * 3u; // scale + header
			const size_t perVert = t.contiguousSpan ? 6u : 10u;
			bytes += size_t( t.activeCount ) * perVert;
		}
		return bytes;
	}

	// UE 5.9 dense morph target baseline: 12 B position delta + 12 B normal delta = 24 B * totalVerts *
	// targets.
	size_t denseBaselineBytes() const noexcept { return size_t( vertexCount_ ) * targets_.size() * 24u; }

	float compressionRatioVsDense() const noexcept {
		const size_t sparse = std::max<size_t>( 1u, memoryBytes() );
		return float( denseBaselineBytes() ) / float( sparse );
	}

	// Zero-heap-allocation vertex-exact sparse corrective accumulation (ARM64 NEON accelerated!).
	void applyDeltasNeon( std::span<const float> weights, SoADeformMesh& meshInOut, float activationEps = 1e-4f,
						  bool renormalizeNormals = true ) const noexcept {
		if ( meshInOut.vertexCount < vertexCount_ )
			return;
		const size_t nTargets = std::min( weights.size(), targets_.size() );
		bool anyNormalModified = false;

		for ( size_t t = 0u; t < nTargets; ++t ) {
			const float w = weights[t];
			if ( !( std::fabs( w ) > activationEps && std::isfinite( w ) ) )
				continue;
			const auto& trg = targets_[t];
			if ( trg.activeCount == 0u )
				continue;

#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const uint64_t n4_64 = ( uint64_t( trg.activeCount ) + 3ull ) & ~3ull;
			if ( trg.contiguousSpan &&
				 ( uint64_t( trg.firstContiguousVertex ) + n4_64 ) <= uint64_t( meshInOut.paddedCount ) &&
				 trg.dx.size() >= n4_64 && trg.dy.size() >= n4_64 && trg.dz.size() >= n4_64 &&
				 ( !trg.hasNormalDeltas ||
				   ( trg.dnx.size() >= n4_64 && trg.dny.size() >= n4_64 && trg.dnz.size() >= n4_64 ) ) ) {
				const float32x4_t vw = vdupq_n_f32( w );
				const uint32_t base = trg.firstContiguousVertex;
				const uint32_t n4 = uint32_t( n4_64 );
				for ( uint32_t k = 0u; k < n4; k += 4u ) {
					vst1q_f32( meshInOut.posX.data() + base + k,
							   vfmaq_f32( vld1q_f32( meshInOut.posX.data() + base + k ),
										  vld1q_f32( trg.dx.data() + k ), vw ) );
					vst1q_f32( meshInOut.posY.data() + base + k,
							   vfmaq_f32( vld1q_f32( meshInOut.posY.data() + base + k ),
										  vld1q_f32( trg.dy.data() + k ), vw ) );
					vst1q_f32( meshInOut.posZ.data() + base + k,
							   vfmaq_f32( vld1q_f32( meshInOut.posZ.data() + base + k ),
										  vld1q_f32( trg.dz.data() + k ), vw ) );
				}
				if ( trg.hasNormalDeltas ) {
					anyNormalModified = true;
					for ( uint32_t k = 0u; k < n4; k += 4u ) {
						vst1q_f32( meshInOut.normX.data() + base + k,
								   vfmaq_f32( vld1q_f32( meshInOut.normX.data() + base + k ),
											  vld1q_f32( trg.dnx.data() + k ), vw ) );
						vst1q_f32( meshInOut.normY.data() + base + k,
								   vfmaq_f32( vld1q_f32( meshInOut.normY.data() + base + k ),
											  vld1q_f32( trg.dny.data() + k ), vw ) );
						vst1q_f32( meshInOut.normZ.data() + base + k,
								   vfmaq_f32( vld1q_f32( meshInOut.normZ.data() + base + k ),
											  vld1q_f32( trg.dnz.data() + k ), vw ) );
					}
				}
				continue;
			}

			// Indexed sparse path: pre-scale 4 deltas at a time in NEON registers, scatter-accumulate.
			const float32x4_t vw = vdupq_n_f32( w );
			uint32_t k = 0u;
			for ( ; k + 4u <= trg.activeCount; k += 4u ) {
				float sx[4], sy[4], sz[4];
				vst1q_f32( sx, vmulq_f32( vld1q_f32( trg.dx.data() + k ), vw ) );
				vst1q_f32( sy, vmulq_f32( vld1q_f32( trg.dy.data() + k ), vw ) );
				vst1q_f32( sz, vmulq_f32( vld1q_f32( trg.dz.data() + k ), vw ) );
				const uint32_t i0 = trg.vertexIndices[k + 0u];
				const uint32_t i1 = trg.vertexIndices[k + 1u];
				const uint32_t i2 = trg.vertexIndices[k + 2u];
				const uint32_t i3 = trg.vertexIndices[k + 3u];
				meshInOut.posX[i0] += sx[0];
				meshInOut.posY[i0] += sy[0];
				meshInOut.posZ[i0] += sz[0];
				meshInOut.posX[i1] += sx[1];
				meshInOut.posY[i1] += sy[1];
				meshInOut.posZ[i1] += sz[1];
				meshInOut.posX[i2] += sx[2];
				meshInOut.posY[i2] += sy[2];
				meshInOut.posZ[i2] += sz[2];
				meshInOut.posX[i3] += sx[3];
				meshInOut.posY[i3] += sy[3];
				meshInOut.posZ[i3] += sz[3];
			}
			for ( ; k < trg.activeCount; ++k ) {
				const uint32_t idx = trg.vertexIndices[k];
				meshInOut.posX[idx] += trg.dx[k] * w;
				meshInOut.posY[idx] += trg.dy[k] * w;
				meshInOut.posZ[idx] += trg.dz[k] * w;
			}
#else
			for ( uint32_t k = 0u; k < trg.activeCount; ++k ) {
				const uint32_t idx = trg.vertexIndices[k];
				meshInOut.posX[idx] += trg.dx[k] * w;
				meshInOut.posY[idx] += trg.dy[k] * w;
				meshInOut.posZ[idx] += trg.dz[k] * w;
			}
#endif
			if ( trg.hasNormalDeltas ) {
				anyNormalModified = true;
				for ( uint32_t k = 0u; k < trg.activeCount; ++k ) {
					const uint32_t idx = trg.vertexIndices[k];
					meshInOut.normX[idx] += trg.dnx[k] * w;
					meshInOut.normY[idx] += trg.dny[k] * w;
					meshInOut.normZ[idx] += trg.dnz[k] * w;
				}
			}
		}

		if ( anyNormalModified && renormalizeNormals ) {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const uint32_t n4 = meshInOut.paddedCount;
			for ( uint32_t i = 0u; i < n4; i += 4u ) {
				const float32x4_t nx = vld1q_f32( meshInOut.normX.data() + i );
				const float32x4_t ny = vld1q_f32( meshInOut.normY.data() + i );
				const float32x4_t nz = vld1q_f32( meshInOut.normZ.data() + i );
				const float32x4_t n2 = vfmaq_f32( vfmaq_f32( vmulq_f32( nx, nx ), ny, ny ), nz, nz );
				const float32x4_t inv = engine::animation::neon_ops::rsqrtAccurate( n2 );
				vst1q_f32( meshInOut.normX.data() + i, vmulq_f32( nx, inv ) );
				vst1q_f32( meshInOut.normY.data() + i, vmulq_f32( ny, inv ) );
				vst1q_f32( meshInOut.normZ.data() + i, vmulq_f32( nz, inv ) );
			}
#else
			for ( uint32_t i = 0u; i < meshInOut.vertexCount; ++i ) {
				const V3 n =
					ik_math::safeNormalize( V3{ meshInOut.normX[i], meshInOut.normY[i], meshInOut.normZ[i] } );
				meshInOut.normX[i] = n.x;
				meshInOut.normY[i] = n.y;
				meshInOut.normZ[i] = n.z;
			}
#endif
		}
	}
};

} // namespace engine::rigging
