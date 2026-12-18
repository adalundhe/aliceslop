#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.h"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::rigging::frontier {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// Compact Real-Time Neural Tissue & Garment ML-Deformer
// (ARM64 NEON CPU + 40-Core Metal GPU + Built-in Offline PCA+MLP Trainer)
//
// Zero hardcoded dimension ceilings: inputDim, hidden1Dim, hidden2Dim, and
// pcaModeCount all scale dynamically from `neural_tissue_deformer_config.json`
// while keeping strictly 0 steady-state heap allocations via `ws.prepare()`!
// ============================================================================

enum class NeuralDeformerError : uint8_t {
	None = 0,
	InvalidDimensions = 1,
	InsufficientSamples = 2,
	VertexCountMismatch = 3,
	NotInitialized = 4,
	ThreadgroupMemoryExceeded = 5,
};

struct NeuralTissueDeformerConfig {
	uint32_t maxInputDim = 128u;
	uint32_t maxHiddenDim = 128u;
	uint32_t maxPcaModes = 64u;
	uint32_t defaultHidden1Dim = 48u;
	uint32_t defaultHidden2Dim = 48u;
	uint32_t defaultPcaModes = 12u;
	uint32_t maxMemoryBudgetBytes = 262144u; // 256 KiB default budget (overridable upward in config!)
	uint32_t trainEpochs = 450u;
	float trainLearningRate = 0.012f;
	float trainWeightDecay = 1e-4f;
	float defaultGlobalBlend = 1.0f;
	bool useNeonAcceleration = true;

	[[nodiscard]] static engine::core::ConfigResult<NeuralTissueDeformerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NeuralTissueDeformerConfig c{};
		c.maxInputDim = r.requireUint( "max_input_dim", 1u, 4096u );
		c.maxHiddenDim = r.requireUint( "max_hidden_dim", 4u, 4096u );
		c.maxPcaModes = r.requireUint( "max_pca_modes", 1u, 2048u );
		c.defaultHidden1Dim = r.requireUint( "default_hidden1_dim", 4u, 4096u );
		c.defaultHidden2Dim = r.requireUint( "default_hidden2_dim", 4u, 4096u );
		c.defaultPcaModes = r.requireUint( "default_pca_modes", 1u, 2048u );
		c.maxMemoryBudgetBytes = r.requireUint( "max_memory_budget_bytes", 4096u, 67108864u );
		c.trainEpochs = r.requireUint( "train_epochs", 10u, 20000u );
		c.trainLearningRate = r.requireFloat( "train_learning_rate", 1e-5f, 1.f );
		c.trainWeightDecay = r.requireFloat( "train_weight_decay", 0.f, 0.1f );
		c.defaultGlobalBlend = r.requireFloat( "default_global_blend", 0.f, 1.f );
		c.useNeonAcceleration = r.requireBool( "use_neon_acceleration" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<NeuralTissueDeformerConfig>( std::move( st ).error() );
		return engine::core::configOk<NeuralTissueDeformerConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NeuralTissueDeformerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NeuralTissueDeformerConfig>( "Rigging/Frontier/NeuralTissueDeformer" );
	}
};

struct NeuralDriverJointSpec {
	uint32_t boneIndex = 0u;
	V3 twistAxisLocal{ 0.f, 0.f, 1.f };
	float featureScale = 1.0f;
};

struct NeuralTissueFitMetrics {
	float pcaVarianceCaptured = 0.f;
	float trainRmseCm = 0.f;
	float maxTrainErrorCm = 0.f;
	size_t modelTotalBytes = 0u;
};

// Immutable compact asset (64-256 KiB typical!) uploaded directly to Metal GPU or evaluated on ARM64 NEON.
struct NeuralTissueAsset {
	NeuralTissueUniforms uniforms{};
	std::vector<NeuralDriverJointSpec> driverJoints{};

	std::vector<int8_t> mlpWeightsInt8{};
	std::vector<float> mlpScaleBias{};

	std::vector<NeuralChar4> meanDeltaQ{};
	std::vector<NeuralChar4> pcaBasisQ{};
	std::vector<float> modeScales{};

	bool valid() const noexcept {
		if ( uniforms.inputDim == 0u || uniforms.hidden1Dim == 0u || uniforms.hidden2Dim == 0u ||
			 uniforms.pcaModeCount == 0u || uniforms.vertexCount == 0u ) {
			return false;
		}
		const uint64_t vCnt = uint64_t( uniforms.vertexCount );
		const uint64_t kModes = uint64_t( uniforms.pcaModeCount );
		if ( meanDeltaQ.size() != vCnt || pcaBasisQ.size() != vCnt * kModes || modeScales.size() != kModes ) {
			return false;
		}
		auto spanInBounds = []( uint64_t off, uint64_t count, uint64_t total ) noexcept -> bool {
			return off <= total && count <= ( total - off );
		};
		const uint64_t h1 = uint64_t( uniforms.hidden1Dim );
		const uint64_t h2 = uint64_t( uniforms.hidden2Dim );
		const uint64_t dIn = uint64_t( uniforms.inputDim );
		const uint64_t wSize = uint64_t( mlpWeightsInt8.size() );
		if ( !spanInBounds( uniforms.w0OffsetBytes, h1 * dIn, wSize ) ||
			 !spanInBounds( uniforms.w1OffsetBytes, h2 * h1, wSize ) ||
			 !spanInBounds( uniforms.w2OffsetBytes, kModes * h2, wSize ) ) {
			return false;
		}
		const uint64_t sbSize = uint64_t( mlpScaleBias.size() );
		if ( !spanInBounds( uniforms.s0OffsetFloats, h1, sbSize ) ||
			 !spanInBounds( uniforms.b0OffsetFloats, h1, sbSize ) ||
			 !spanInBounds( uniforms.s1OffsetFloats, h2, sbSize ) ||
			 !spanInBounds( uniforms.b1OffsetFloats, h2, sbSize ) ||
			 !spanInBounds( uniforms.s2OffsetFloats, kModes, sbSize ) ||
			 !spanInBounds( uniforms.b2OffsetFloats, kModes, sbSize ) ) {
			return false;
		}
		return true;
	}

	uint32_t requiredGpuThreadgroupBytes() const noexcept {
		return neural_detail::mlpThreadgroupScratchBytes( uniforms.inputDim, uniforms.hidden1Dim,
														  uniforms.hidden2Dim );
	}

	fx::Result<fx::Unit, NeuralDeformerError>
	validateForGpu( uint32_t maxThreadgroupMemoryBytes = kNeuralAppleGpuMaxThreadgroupBytes ) const noexcept {
		if ( requiredGpuThreadgroupBytes() > maxThreadgroupMemoryBytes ) {
			return fx::Result<fx::Unit, NeuralDeformerError>::failure(
				NeuralDeformerError::ThreadgroupMemoryExceeded );
		}
		if ( !valid() ) {
			return fx::Result<fx::Unit, NeuralDeformerError>::failure( NeuralDeformerError::InvalidDimensions );
		}
		return fx::Result<fx::Unit, NeuralDeformerError>::success( fx::Unit{} );
	}

	size_t totalMemoryBytes() const noexcept {
		return sizeof( NeuralTissueUniforms ) + mlpWeightsInt8.size() * sizeof( int8_t ) +
			   mlpScaleBias.size() * sizeof( float ) + meanDeltaQ.size() * sizeof( NeuralChar4 ) +
			   pcaBasisQ.size() * sizeof( NeuralChar4 ) + modeScales.size() * sizeof( float ) +
			   driverJoints.size() * sizeof( NeuralDriverJointSpec );
	}
};

// Dynamically sized zero-steady-state-allocation runtime workspace (prepare once -> 0 allocs forever!).
struct NeuralTissueWorkspace {
	std::vector<float> poseFeatures{};
	std::vector<float> h1{};
	std::vector<float> h2{};
	std::vector<float> modeWeights{};
	std::vector<float> effModeScales{};

	void prepare( uint32_t inputDim, uint32_t hidden1Dim, uint32_t hidden2Dim, uint32_t pcaModes ) {
		poseFeatures.assign( inputDim, 0.f );
		h1.assign( hidden1Dim, 0.f );
		h2.assign( hidden2Dim, 0.f );
		modeWeights.assign( pcaModes, 0.f );
		effModeScales.assign( pcaModes, 0.f );
	}

	void prepare( const NeuralTissueAsset& asset ) {
		prepare( asset.uniforms.inputDim, asset.uniforms.hidden1Dim, asset.uniforms.hidden2Dim,
				 asset.uniforms.pcaModeCount );
	}

	bool isPreparedFor( const NeuralTissueAsset& asset ) const noexcept {
		return poseFeatures.size() >= asset.uniforms.inputDim && h1.size() >= asset.uniforms.hidden1Dim &&
			   h2.size() >= asset.uniforms.hidden2Dim && modeWeights.size() >= asset.uniforms.pcaModeCount &&
			   effModeScales.size() >= asset.uniforms.pcaModeCount;
	}
};

class NeuralTissueDeformer {
	NeuralTissueDeformerConfig cfg_{};

	static float dotInt8RowNeon( const int8_t* wRow, const float* x, uint32_t dim ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		float32x4_t acc = vdupq_n_f32( 0.f );
		uint32_t i = 0u;
		for ( ; i + 8u <= dim; i += 8u ) {
			const int8x8_t w8 = vld1_s8( wRow + i );
			const int16x8_t w16 = vmovl_s8( w8 );
			const float32x4_t wf0 = vcvtq_f32_s32( vmovl_s16( vget_low_s16( w16 ) ) );
			const float32x4_t wf1 = vcvtq_f32_s32( vmovl_s16( vget_high_s16( w16 ) ) );
			acc = vfmaq_f32( acc, wf0, vld1q_f32( x + i ) );
			acc = vfmaq_f32( acc, wf1, vld1q_f32( x + i + 4u ) );
		}
		float sum = vaddvq_f32( acc );
		for ( ; i < dim; ++i )
			sum += float( wRow[i] ) * x[i];
		return sum;
#else
		float sum = 0.f;
		for ( uint32_t i = 0u; i < dim; ++i )
			sum += float( wRow[i] ) * x[i];
		return sum;
#endif
	}

public:
	NeuralTissueDeformer() = default;
	explicit NeuralTissueDeformer( const NeuralTissueDeformerConfig& cfg ) noexcept : cfg_( cfg ) {}

	const NeuralTissueDeformerConfig& config() const noexcept { return cfg_; }
	void setConfig( const NeuralTissueDeformerConfig& cfg ) noexcept { cfg_ = cfg; }

	static uint32_t extractPoseFeatures( const SkeletonData& skel, const PoseBuffer& pose,
										 std::span<const NeuralDriverJointSpec> drivers,
										 std::span<float> outFeatures ) noexcept {
		using namespace engine::animation;
		const uint32_t maxDrivers =
			std::min<uint32_t>( uint32_t( drivers.size() ), uint32_t( outFeatures.size() / 3u ) );
		const uint32_t nBones = std::min( skel.boneCount(), pose.boneCount );
		for ( uint32_t d = 0u; d < maxDrivers; ++d ) {
			const uint32_t b = drivers[d].boneIndex;
			V3 coords{ 0.f, 0.f, 0.f };
			if ( b < nBones ) {
				const Quat qDelta = quatNormalize( quatMul( quatConj( skel.bindRot[b] ), pose.localRot( b ) ) );
				Quat swing{}, twist{};
				float twistAng = 0.f;
				ik_math::decomposeSwingTwist( qDelta, drivers[d].twistAxisLocal, swing, twist, twistAng );
				V3 ax{}, ay{}, az{};
				ik_math::makeJointFrame( drivers[d].twistAxisLocal, V3{ 0.f, 1.f, 0.f }, ax, ay, az );
				const V3 sv = quatToRotVec( swing );
				coords = V3{ simd_dot( sv, ay ), simd_dot( sv, az ), twistAng } * drivers[d].featureScale;
			}
			outFeatures[d * 3u + 0u] = coords.x;
			outFeatures[d * 3u + 1u] = coords.y;
			outFeatures[d * 3u + 2u] = coords.z;
		}
		return maxDrivers * 3u;
	}

	// Zero-allocation quantized INT8 MLP forward pass (ARM64 NEON accelerated!).
	void evaluateMlpCpu( const NeuralTissueAsset& asset, std::span<const float> features,
						 NeuralTissueWorkspace& ws ) const noexcept {
		const auto& u = asset.uniforms;
		if ( !asset.valid() || !ws.isPreparedFor( asset ) || features.size() < u.inputDim )
			return;

		for ( uint32_t i = 0u; i < u.inputDim; ++i )
			ws.poseFeatures[i] = features[i];

		const int8_t* w0 = asset.mlpWeightsInt8.data() + u.w0OffsetBytes;
		const int8_t* w1 = asset.mlpWeightsInt8.data() + u.w1OffsetBytes;
		const int8_t* w2 = asset.mlpWeightsInt8.data() + u.w2OffsetBytes;
		const float* sb = asset.mlpScaleBias.data();

		for ( uint32_t o = 0u; o < u.hidden1Dim; ++o ) {
			const float dot =
				cfg_.useNeonAcceleration
					? dotInt8RowNeon( w0 + size_t( o ) * u.inputDim, ws.poseFeatures.data(), u.inputDim )
					: [&]() noexcept {
						  float s = 0.f;
						  for ( uint32_t i = 0u; i < u.inputDim; ++i )
							  s += float( w0[size_t( o ) * u.inputDim + i] ) * ws.poseFeatures[i];
						  return s;
					  }();
			ws.h1[o] = neural_detail::nLeakyRelu( sb[u.b0OffsetFloats + o] + dot * sb[u.s0OffsetFloats + o] );
		}

		for ( uint32_t o = 0u; o < u.hidden2Dim; ++o ) {
			const float dot =
				cfg_.useNeonAcceleration
					? dotInt8RowNeon( w1 + size_t( o ) * u.hidden1Dim, ws.h1.data(), u.hidden1Dim )
					: [&]() noexcept {
						  float s = 0.f;
						  for ( uint32_t i = 0u; i < u.hidden1Dim; ++i )
							  s += float( w1[size_t( o ) * u.hidden1Dim + i] ) * ws.h1[i];
						  return s;
					  }();
			ws.h2[o] = neural_detail::nLeakyRelu( sb[u.b1OffsetFloats + o] + dot * sb[u.s1OffsetFloats + o] );
		}

		for ( uint32_t o = 0u; o < u.pcaModeCount; ++o ) {
			const float dot =
				cfg_.useNeonAcceleration
					? dotInt8RowNeon( w2 + size_t( o ) * u.hidden2Dim, ws.h2.data(), u.hidden2Dim )
					: [&]() noexcept {
						  float s = 0.f;
						  for ( uint32_t i = 0u; i < u.hidden2Dim; ++i )
							  s += float( w2[size_t( o ) * u.hidden2Dim + i] ) * ws.h2[i];
						  return s;
					  }();
			ws.modeWeights[o] = sb[u.b2OffsetFloats + o] + dot * sb[u.s2OffsetFloats + o];
		}
	}

	// Zero-allocation PCA vertex displacement reconstruction matching Metal kernel vertex-for-vertex!
	void evaluateCpu( const NeuralTissueAsset& asset, std::span<const float> features,
					  NeuralTissueWorkspace& ws, std::span<NeuralVec4> outDisplacements,
					  float overrideBlend = -1.f ) const noexcept {
		if ( !asset.valid() || !ws.isPreparedFor( asset ) )
			return;
		evaluateMlpCpu( asset, features, ws );

		const auto& u = asset.uniforms;
		const uint32_t nVerts = std::min<uint32_t>( u.vertexCount, uint32_t( outDisplacements.size() ) );
		const uint32_t kModes = u.pcaModeCount;
		const float blend = ( overrideBlend >= 0.f ) ? overrideBlend : u.globalBlendWeight;

		for ( uint32_t k = 0u; k < kModes; ++k )
			ws.effModeScales[k] = ws.modeWeights[k] * asset.modeScales[k];

		const NeuralChar4* meanQ = asset.meanDeltaQ.data();
		const NeuralChar4* basisQ = asset.pcaBasisQ.data();
		const float meanScale = u.meanDeltaScaleCm;

		for ( uint32_t v = 0u; v < nVerts; ++v ) {
			const NeuralChar4 mq = meanQ[v];
			float dx = float( mq.x ) * meanScale;
			float dy = float( mq.y ) * meanScale;
			float dz = float( mq.z ) * meanScale;
			const NeuralChar4* row = basisQ + size_t( v ) * kModes;
			for ( uint32_t k = 0u; k < kModes; ++k ) {
				const float w = ws.effModeScales[k];
				dx += float( row[k].x ) * w;
				dy += float( row[k].y ) * w;
				dz += float( row[k].z ) * w;
			}
			outDisplacements[v] = NeuralVec4{ dx * blend, dy * blend, dz * blend, 0.f };
		}
	}
};

// ============================================================================
// Built-In Offline PCA + INT8 Tiny MLP Trainer/Fitter (Zero External Deps!)
// ============================================================================

class NeuralTissueTrainer {
	static void jacobiSymmetricEigen( std::vector<double>& A, std::vector<double>& V, uint32_t n,
									  uint32_t maxSweeps = 48u ) {
		V.assign( size_t( n ) * n, 0.0 );
		for ( uint32_t i = 0u; i < n; ++i )
			V[size_t( i ) * n + i] = 1.0;

		for ( uint32_t sweep = 0u; sweep < maxSweeps; ++sweep ) {
			double offDiagMax = 0.0;
			for ( uint32_t p = 0u; p < n; ++p ) {
				for ( uint32_t q = p + 1u; q < n; ++q ) {
					const double apq = A[size_t( p ) * n + q];
					offDiagMax = std::max( offDiagMax, std::fabs( apq ) );
					if ( std::fabs( apq ) <= 1e-13 )
						continue;
					const double app = A[size_t( p ) * n + p];
					const double aqq = A[size_t( q ) * n + q];
					const double tau = ( aqq - app ) / ( 2.0 * apq );
					const double t = ( tau >= 0.0 ) ? ( 1.0 / ( tau + std::sqrt( 1.0 + tau * tau ) ) )
													: ( -1.0 / ( -tau + std::sqrt( 1.0 + tau * tau ) ) );
					const double c = 1.0 / std::sqrt( 1.0 + t * t );
					const double s = t * c;

					A[size_t( p ) * n + p] = app - t * apq;
					A[size_t( q ) * n + q] = aqq + t * apq;
					A[size_t( p ) * n + q] = 0.0;
					A[size_t( q ) * n + p] = 0.0;

					for ( uint32_t r = 0u; r < n; ++r ) {
						if ( r == p || r == q )
							continue;
						const double arp = A[size_t( r ) * n + p];
						const double arq = A[size_t( r ) * n + q];
						A[size_t( r ) * n + p] = c * arp - s * arq;
						A[size_t( p ) * n + r] = A[size_t( r ) * n + p];
						A[size_t( r ) * n + q] = s * arp + c * arq;
						A[size_t( q ) * n + r] = A[size_t( r ) * n + q];
					}
					for ( uint32_t r = 0u; r < n; ++r ) {
						const double vrp = V[size_t( r ) * n + p];
						const double vrq = V[size_t( r ) * n + q];
						V[size_t( r ) * n + p] = c * vrp - s * vrq;
						V[size_t( r ) * n + q] = s * vrp + c * vrq;
					}
				}
			}
			if ( offDiagMax <= 1e-12 )
				break;
		}
	}

	static int8_t quantizeInt8( float value, float invScale ) noexcept {
		return int8_t( std::clamp( std::lround( value * invScale ), -127L, 127L ) );
	}

public:
	static fx::Result<std::pair<NeuralTissueAsset, NeuralTissueFitMetrics>, NeuralDeformerError>
	fit( uint32_t sampleCount, uint32_t inputDim, uint32_t vertexCount, std::span<const float> poseFeaturesFlat,
		 std::span<const V3> vertexDeltasFlat, const NeuralTissueDeformerConfig& cfg = {},
		 uint32_t hidden1Dim = 0u, uint32_t hidden2Dim = 0u, uint32_t pcaModes = 0u, uint32_t seed = 0x71550Eu,
		 uint32_t maxGpuThreadgroupBytes = kNeuralAppleGpuMaxThreadgroupBytes ) {
		const uint32_t h1 = ( hidden1Dim > 0u ) ? hidden1Dim : cfg.defaultHidden1Dim;
		const uint32_t h2 = ( hidden2Dim > 0u ) ? hidden2Dim : cfg.defaultHidden2Dim;
		const uint32_t reqK = ( pcaModes > 0u ) ? pcaModes : cfg.defaultPcaModes;

		if ( inputDim == 0u || inputDim > cfg.maxInputDim || h1 == 0u || h1 > cfg.maxHiddenDim || h2 == 0u ||
			 h2 > cfg.maxHiddenDim || reqK == 0u || reqK > cfg.maxPcaModes || vertexCount == 0u ) {
			return fx::Result<std::pair<NeuralTissueAsset, NeuralTissueFitMetrics>,
							  NeuralDeformerError>::failure( NeuralDeformerError::InvalidDimensions );
		}
		if ( maxGpuThreadgroupBytes > 0u &&
			 neural_detail::mlpThreadgroupScratchBytes( inputDim, h1, h2 ) > maxGpuThreadgroupBytes ) {
			return fx::Result<std::pair<NeuralTissueAsset, NeuralTissueFitMetrics>,
							  NeuralDeformerError>::failure( NeuralDeformerError::ThreadgroupMemoryExceeded );
		}
		if ( sampleCount < 2u || poseFeaturesFlat.size() != size_t( sampleCount ) * inputDim ||
			 vertexDeltasFlat.size() != size_t( sampleCount ) * vertexCount ) {
			return fx::Result<std::pair<NeuralTissueAsset, NeuralTissueFitMetrics>,
							  NeuralDeformerError>::failure( NeuralDeformerError::InsufficientSamples );
		}

		const uint32_t kModes = std::min( reqK, sampleCount );

		std::vector<V3> meanDelta( vertexCount, V3{ 0.f, 0.f, 0.f } );
		for ( uint32_t s = 0u; s < sampleCount; ++s ) {
			for ( uint32_t v = 0u; v < vertexCount; ++v )
				meanDelta[v] += vertexDeltasFlat[size_t( s ) * vertexCount + v];
		}
		const float invN = 1.f / float( sampleCount );
		for ( uint32_t v = 0u; v < vertexCount; ++v )
			meanDelta[v] *= invN;

		std::vector<V3> centered( size_t( sampleCount ) * vertexCount );
		for ( uint32_t s = 0u; s < sampleCount; ++s ) {
			for ( uint32_t v = 0u; v < vertexCount; ++v )
				centered[size_t( s ) * vertexCount + v] =
					vertexDeltasFlat[size_t( s ) * vertexCount + v] - meanDelta[v];
		}

		std::vector<double> G( size_t( sampleCount ) * sampleCount, 0.0 );
		double totalVar = 0.0;
		for ( uint32_t i = 0u; i < sampleCount; ++i ) {
			for ( uint32_t j = 0u; j <= i; ++j ) {
				double sum = 0.0;
				const V3* xi = &centered[size_t( i ) * vertexCount];
				const V3* xj = &centered[size_t( j ) * vertexCount];
				for ( uint32_t v = 0u; v < vertexCount; ++v )
					sum += double( xi[v].x ) * double( xj[v].x ) + double( xi[v].y ) * double( xj[v].y ) +
						   double( xi[v].z ) * double( xj[v].z );
				G[size_t( i ) * sampleCount + j] = sum;
				G[size_t( j ) * sampleCount + i] = sum;
			}
			totalVar += G[size_t( i ) * sampleCount + i];
		}

		std::vector<double> eigVecs;
		jacobiSymmetricEigen( G, eigVecs, sampleCount );

		std::vector<std::pair<double, uint32_t>> eigOrder( sampleCount );
		for ( uint32_t i = 0u; i < sampleCount; ++i )
			eigOrder[i] = { G[size_t( i ) * sampleCount + i], i };
		std::sort( eigOrder.begin(), eigOrder.end(),
				   []( const auto& a, const auto& b ) { return a.first > b.first; } );

		std::vector<V3> basisFloat( size_t( kModes ) * vertexCount, V3{ 0.f, 0.f, 0.f } );
		std::vector<float> targetY( size_t( sampleCount ) * kModes, 0.f );
		double capturedVar = 0.0;

		for ( uint32_t k = 0u; k < kModes; ++k ) {
			const double lam = std::max( 0.0, eigOrder[k].first );
			const uint32_t col = eigOrder[k].second;
			capturedVar += lam;
			if ( lam <= 1e-12 )
				continue;
			const double sqrtLam = std::sqrt( lam );
			const double invSqrtLam = 1.0 / sqrtLam;
			for ( uint32_t s = 0u; s < sampleCount; ++s ) {
				const double u = eigVecs[size_t( s ) * sampleCount + col];
				targetY[size_t( s ) * kModes + k] = float( sqrtLam * u );
			}
			for ( uint32_t v = 0u; v < vertexCount; ++v ) {
				double bx = 0.0, by = 0.0, bz = 0.0;
				for ( uint32_t s = 0u; s < sampleCount; ++s ) {
					const double u = eigVecs[size_t( s ) * sampleCount + col];
					const V3& d = centered[size_t( s ) * vertexCount + v];
					bx += u * double( d.x );
					by += u * double( d.y );
					bz += u * double( d.z );
				}
				basisFloat[size_t( k ) * vertexCount + v] =
					V3{ float( bx * invSqrtLam ), float( by * invSqrtLam ), float( bz * invSqrtLam ) };
			}
		}

		NeuralTissueAsset asset{};
		asset.meanDeltaQ.resize( vertexCount );
		float maxMeanAbs = 1e-6f;
		for ( uint32_t v = 0u; v < vertexCount; ++v ) {
			maxMeanAbs = std::max( { maxMeanAbs, std::fabs( meanDelta[v].x ), std::fabs( meanDelta[v].y ),
									 std::fabs( meanDelta[v].z ) } );
		}
		const float meanScale = maxMeanAbs / 127.f;
		const float invMeanScale = 1.f / meanScale;
		for ( uint32_t v = 0u; v < vertexCount; ++v ) {
			asset.meanDeltaQ[v] = NeuralChar4{
				quantizeInt8( meanDelta[v].x, invMeanScale ),
				quantizeInt8( meanDelta[v].y, invMeanScale ),
				quantizeInt8( meanDelta[v].z, invMeanScale ),
				0,
			};
		}

		asset.modeScales.resize( kModes, 0.f );
		asset.pcaBasisQ.resize( size_t( vertexCount ) * kModes );
		for ( uint32_t k = 0u; k < kModes; ++k ) {
			float maxAbs = 1e-7f;
			for ( uint32_t v = 0u; v < vertexCount; ++v ) {
				const V3& b = basisFloat[size_t( k ) * vertexCount + v];
				maxAbs = std::max( { maxAbs, std::fabs( b.x ), std::fabs( b.y ), std::fabs( b.z ) } );
			}
			const float sc = maxAbs / 127.f;
			const float invSc = 1.f / sc;
			asset.modeScales[k] = sc;
			for ( uint32_t v = 0u; v < vertexCount; ++v ) {
				const V3& b = basisFloat[size_t( k ) * vertexCount + v];
				asset.pcaBasisQ[size_t( v ) * kModes + k] = NeuralChar4{
					quantizeInt8( b.x, invSc ),
					quantizeInt8( b.y, invSc ),
					quantizeInt8( b.z, invSc ),
					0,
				};
			}
		}

		std::vector<float> inMean( inputDim, 0.f );
		std::vector<float> inStd( inputDim, 1.f );
		for ( uint32_t i = 0u; i < inputDim; ++i ) {
			double m = 0.0;
			for ( uint32_t s = 0u; s < sampleCount; ++s )
				m += double( poseFeaturesFlat[size_t( s ) * inputDim + i] );
			m /= double( sampleCount );
			double v = 0.0;
			for ( uint32_t s = 0u; s < sampleCount; ++s ) {
				const double d = double( poseFeaturesFlat[size_t( s ) * inputDim + i] ) - m;
				v += d * d;
			}
			inMean[i] = float( m );
			const float sd = float( std::sqrt( v / double( sampleCount ) ) );
			inStd[i] = ( sd > 1e-4f ) ? sd : 1.f;
		}

		std::vector<float> outMean( kModes, 0.f );
		std::vector<float> outStd( kModes, 1.f );
		for ( uint32_t k = 0u; k < kModes; ++k ) {
			double m = 0.0;
			for ( uint32_t s = 0u; s < sampleCount; ++s )
				m += double( targetY[size_t( s ) * kModes + k] );
			m /= double( sampleCount );
			double v = 0.0;
			for ( uint32_t s = 0u; s < sampleCount; ++s ) {
				const double d = double( targetY[size_t( s ) * kModes + k] ) - m;
				v += d * d;
			}
			outMean[k] = float( m );
			const float sd = float( std::sqrt( v / double( sampleCount ) ) );
			outStd[k] = ( sd > 1e-5f ) ? sd : 1.f;
		}

		std::vector<float> Xnorm( size_t( sampleCount ) * inputDim );
		std::vector<float> Ynorm( size_t( sampleCount ) * kModes );
		for ( uint32_t s = 0u; s < sampleCount; ++s ) {
			for ( uint32_t i = 0u; i < inputDim; ++i )
				Xnorm[size_t( s ) * inputDim + i] =
					( poseFeaturesFlat[size_t( s ) * inputDim + i] - inMean[i] ) / inStd[i];
			for ( uint32_t k = 0u; k < kModes; ++k )
				Ynorm[size_t( s ) * kModes + k] =
					( targetY[size_t( s ) * kModes + k] - outMean[k] ) / outStd[k];
		}

		const size_t nW0 = size_t( h1 ) * inputDim;
		const size_t nW1 = size_t( h2 ) * h1;
		const size_t nW2 = size_t( kModes ) * h2;
		const size_t totalParams = nW0 + h1 + nW1 + h2 + nW2 + kModes;

		std::vector<float> params( totalParams, 0.f );
		std::vector<float> grad( totalParams, 0.f );
		std::vector<float> m1( totalParams, 0.f );
		std::vector<float> m2( totalParams, 0.f );

		const size_t offW0 = 0u;
		const size_t offB0 = offW0 + nW0;
		const size_t offW1 = offB0 + h1;
		const size_t offB1 = offW1 + nW1;
		const size_t offW2 = offB1 + h2;
		const size_t offB2 = offW2 + nW2;

		uint32_t rng = seed ? seed : 0x71550Eu;
		auto nextUniform = [&]() noexcept -> float {
			rng ^= rng << 13u;
			rng ^= rng >> 17u;
			rng ^= rng << 5u;
			return float( rng & 0x00FFFFFFu ) * ( 2.f / 16777216.f ) - 1.f;
		};
		const float s0Init = std::sqrt( 2.f / float( inputDim ) );
		const float s1Init = std::sqrt( 2.f / float( h1 ) );
		const float s2Init = std::sqrt( 1.f / float( h2 ) );
		for ( size_t i = 0u; i < nW0; ++i )
			params[offW0 + i] = nextUniform() * s0Init;
		for ( size_t i = 0u; i < nW1; ++i )
			params[offW1 + i] = nextUniform() * s1Init;
		for ( size_t i = 0u; i < nW2; ++i )
			params[offW2 + i] = nextUniform() * s2Init;

		std::vector<float> z1( h1, 0.f ), a1( h1, 0.f ), dz1( h1, 0.f );
		std::vector<float> z2( h2, 0.f ), a2( h2, 0.f ), dz2( h2, 0.f );
		std::vector<float> pred( kModes, 0.f ), dy( kModes, 0.f );

		const uint32_t epochs = cfg.trainEpochs;
		const float baseLr = cfg.trainLearningRate;
		const float wd = cfg.trainWeightDecay;
		const float invSamples = 1.f / float( sampleCount );
		constexpr float kBeta1 = 0.9f;
		constexpr float kBeta2 = 0.999f;
		constexpr float kEps = 1e-8f;
		float b1Pow = 1.f;
		float b2Pow = 1.f;

		for ( uint32_t ep = 0u; ep < epochs; ++ep ) {
			std::fill( grad.begin(), grad.end(), 0.f );
			for ( uint32_t s = 0u; s < sampleCount; ++s ) {
				const float* xs = &Xnorm[size_t( s ) * inputDim];
				const float* ys = &Ynorm[size_t( s ) * kModes];

				for ( uint32_t j = 0u; j < h1; ++j ) {
					float sum = params[offB0 + j];
					const float* wRow = &params[offW0 + size_t( j ) * inputDim];
					for ( uint32_t i = 0u; i < inputDim; ++i )
						sum += wRow[i] * xs[i];
					z1[j] = sum;
					a1[j] = neural_detail::nLeakyRelu( sum );
				}
				for ( uint32_t j = 0u; j < h2; ++j ) {
					float sum = params[offB1 + j];
					const float* wRow = &params[offW1 + size_t( j ) * h1];
					for ( uint32_t i = 0u; i < h1; ++i )
						sum += wRow[i] * a1[i];
					z2[j] = sum;
					a2[j] = neural_detail::nLeakyRelu( sum );
				}
				for ( uint32_t k = 0u; k < kModes; ++k ) {
					float sum = params[offB2 + k];
					const float* wRow = &params[offW2 + size_t( k ) * h2];
					for ( uint32_t i = 0u; i < h2; ++i )
						sum += wRow[i] * a2[i];
					pred[k] = sum;
					const float modeImp = std::clamp( outStd[k] / std::max( outStd[0], 1e-4f ), 0.15f, 1.f );
					dy[k] = 2.f * ( pred[k] - ys[k] ) * modeImp * invSamples;
				}

				std::fill( dz2.begin(), dz2.end(), 0.f );
				for ( uint32_t k = 0u; k < kModes; ++k ) {
					const float dk = dy[k];
					grad[offB2 + k] += dk;
					float* gRow = &grad[offW2 + size_t( k ) * h2];
					const float* wRow = &params[offW2 + size_t( k ) * h2];
					for ( uint32_t i = 0u; i < h2; ++i ) {
						gRow[i] += dk * a2[i];
						dz2[i] += dk * wRow[i];
					}
				}
				for ( uint32_t j = 0u; j < h2; ++j )
					dz2[j] *= ( z2[j] >= 0.f ) ? 1.f : kNeuralLeakyReluSlope;

				std::fill( dz1.begin(), dz1.end(), 0.f );
				for ( uint32_t j = 0u; j < h2; ++j ) {
					const float dj = dz2[j];
					grad[offB1 + j] += dj;
					float* gRow = &grad[offW1 + size_t( j ) * h1];
					const float* wRow = &params[offW1 + size_t( j ) * h1];
					for ( uint32_t i = 0u; i < h1; ++i ) {
						gRow[i] += dj * a1[i];
						dz1[i] += dj * wRow[i];
					}
				}
				for ( uint32_t j = 0u; j < h1; ++j )
					dz1[j] *= ( z1[j] >= 0.f ) ? 1.f : kNeuralLeakyReluSlope;

				for ( uint32_t j = 0u; j < h1; ++j ) {
					const float dj = dz1[j];
					grad[offB0 + j] += dj;
					float* gRow = &grad[offW0 + size_t( j ) * inputDim];
					for ( uint32_t i = 0u; i < inputDim; ++i )
						gRow[i] += dj * xs[i];
				}
			}

			b1Pow *= kBeta1;
			b2Pow *= kBeta2;
			const float cosDecay =
				0.5f * ( 1.f + std::cos( 3.14159265358979323846f * float( ep ) / float( epochs ) ) );
			const float lr = baseLr * ( 0.08f + 0.92f * cosDecay );
			const float inv1B1 = 1.f / ( 1.f - b1Pow );
			const float inv1B2 = 1.f / ( 1.f - b2Pow );
			for ( size_t p = 0u; p < totalParams; ++p ) {
				const float g = grad[p] + wd * params[p];
				m1[p] = kBeta1 * m1[p] + ( 1.f - kBeta1 ) * g;
				m2[p] = kBeta2 * m2[p] + ( 1.f - kBeta2 ) * g * g;
				const float mh = m1[p] * inv1B1;
				const float vh = m2[p] * inv1B2;
				params[p] -= lr * mh / ( std::sqrt( vh ) + kEps );
			}
		}

		for ( uint32_t j = 0u; j < h1; ++j ) {
			float* wRow = &params[offW0 + size_t( j ) * inputDim];
			float bShift = 0.f;
			for ( uint32_t i = 0u; i < inputDim; ++i ) {
				const float invS = 1.f / inStd[i];
				wRow[i] *= invS;
				bShift += wRow[i] * inMean[i];
			}
			params[offB0 + j] -= bShift;
		}
		for ( uint32_t k = 0u; k < kModes; ++k ) {
			float* wRow = &params[offW2 + size_t( k ) * h2];
			for ( uint32_t i = 0u; i < h2; ++i )
				wRow[i] *= outStd[k];
			params[offB2 + k] = params[offB2 + k] * outStd[k] + outMean[k];
		}

		asset.uniforms.inputDim = inputDim;
		asset.uniforms.hidden1Dim = h1;
		asset.uniforms.hidden2Dim = h2;
		asset.uniforms.pcaModeCount = kModes;
		asset.uniforms.vertexCount = vertexCount;
		asset.uniforms.w0OffsetBytes = 0u;
		asset.uniforms.w1OffsetBytes = uint32_t( nW0 );
		asset.uniforms.w2OffsetBytes = uint32_t( nW0 + nW1 );
		asset.uniforms.s0OffsetFloats = 0u;
		asset.uniforms.b0OffsetFloats = h1;
		asset.uniforms.s1OffsetFloats = h1 * 2u;
		asset.uniforms.b1OffsetFloats = h1 * 2u + h2;
		asset.uniforms.s2OffsetFloats = h1 * 2u + h2 * 2u;
		asset.uniforms.b2OffsetFloats = h1 * 2u + h2 * 2u + kModes;
		asset.uniforms.meanDeltaScaleCm = meanScale;
		asset.uniforms.globalBlendWeight = cfg.defaultGlobalBlend;

		asset.mlpWeightsInt8.resize( nW0 + nW1 + nW2, 0 );
		asset.mlpScaleBias.resize( size_t( h1 + h2 + kModes ) * 2u, 0.f );

		auto quantizeLayer = [&]( const float* wSrc, const float* bSrc, uint32_t outD, uint32_t inD,
								  uint32_t wOff, uint32_t sOff, uint32_t bOff ) {
			for ( uint32_t o = 0u; o < outD; ++o ) {
				const float* row = wSrc + size_t( o ) * inD;
				float maxAbs = 1e-7f;
				for ( uint32_t i = 0u; i < inD; ++i )
					maxAbs = std::max( maxAbs, std::fabs( row[i] ) );
				const float sc = maxAbs / 127.f;
				const float invSc = 1.f / sc;
				asset.mlpScaleBias[sOff + o] = sc;
				asset.mlpScaleBias[bOff + o] = bSrc[o];
				int8_t* dst = asset.mlpWeightsInt8.data() + wOff + size_t( o ) * inD;
				for ( uint32_t i = 0u; i < inD; ++i )
					dst[i] = quantizeInt8( row[i], invSc );
			}
		};
		quantizeLayer( &params[offW0], &params[offB0], h1, inputDim, asset.uniforms.w0OffsetBytes,
					   asset.uniforms.s0OffsetFloats, asset.uniforms.b0OffsetFloats );
		quantizeLayer( &params[offW1], &params[offB1], h2, h1, asset.uniforms.w1OffsetBytes,
					   asset.uniforms.s1OffsetFloats, asset.uniforms.b1OffsetFloats );
		quantizeLayer( &params[offW2], &params[offB2], kModes, h2, asset.uniforms.w2OffsetBytes,
					   asset.uniforms.s2OffsetFloats, asset.uniforms.b2OffsetFloats );

		NeuralTissueDeformer eval( cfg );
		NeuralTissueWorkspace ws{};
		ws.prepare( asset );
		std::vector<NeuralVec4> predDisp( vertexCount );
		double sqErrSum = 0.0;
		float maxErr = 0.f;
		for ( uint32_t s = 0u; s < sampleCount; ++s ) {
			eval.evaluateCpu( asset,
							  std::span<const float>( &poseFeaturesFlat[size_t( s ) * inputDim], inputDim ), ws,
							  predDisp, 1.f );
			for ( uint32_t v = 0u; v < vertexCount; ++v ) {
				const V3& gt = vertexDeltasFlat[size_t( s ) * vertexCount + v];
				const float ex = predDisp[v].x - gt.x;
				const float ey = predDisp[v].y - gt.y;
				const float ez = predDisp[v].z - gt.z;
				const float d2 = ex * ex + ey * ey + ez * ez;
				sqErrSum += double( d2 );
				maxErr = std::max( maxErr, std::sqrt( d2 ) );
			}
		}

		NeuralTissueFitMetrics metrics{};
		metrics.pcaVarianceCaptured = ( totalVar > 1e-12 ) ? float( capturedVar / totalVar ) : 1.f;
		metrics.trainRmseCm = float( std::sqrt( sqErrSum / double( size_t( sampleCount ) * vertexCount ) ) );
		metrics.maxTrainErrorCm = maxErr;
		metrics.modelTotalBytes = asset.totalMemoryBytes();

		return fx::Result<std::pair<NeuralTissueAsset, NeuralTissueFitMetrics>, NeuralDeformerError>::success(
			{ std::move( asset ), metrics } );
	}
};

} // namespace engine::rigging::frontier
