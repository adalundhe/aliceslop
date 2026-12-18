#pragma once
// Host C++20 ARM64 NEON Coupled Vortex-Particle Aerodynamics &
// Friedlander Shockwave Field Solver + Strict Config Schema & Wake Shedding Helpers.

#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::frontier {

struct AeroVortexFieldConfig {
	uint32_t maxVortexParticles = 4096u;
	uint32_t maxShockwaves = 32u;
	float airDensityKgM3 = 1.225f;
	float airKinematicViscosityM2S = 1.5e-5f;
	float eddyViscosityM2S = 0.008f;
	float speedOfSoundMps = 343.f;
	float minCoreRadiusM = 0.04f;
	float maxCoreRadiusM = 2.5f;
	float vortexStretchingScale = 1.f;
	float vortexDecayRatePerS = 0.18f;
	float curlNoiseAmplitudeMps = 0.35f;
	float curlNoiseFrequencyInvM = 0.85f;
	float curlNoiseTimeScale = 0.6f;
	float friedlanderDecayB = 1.6f;
	float shockReferenceRadiusM = 1.f;
	float swordShedCirculationCoeff = 0.42f;
	float bodyShedCirculationCoeff = 0.28f;
	float stylizeVortexGain = 1.f;
	float stylizeShockwaveExaggeration = 1.f;
	float stylizeCurlTurbulenceScale = 1.f;
	uint32_t cpuQueryChunk = 64u;
	uint32_t cpuStepChunk = 32u;

	[[nodiscard]] static engine::core::ConfigResult<AeroVortexFieldConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AeroVortexFieldConfig c{};
		if ( obj.contains( "cpu_query_chunk" ) )
			c.cpuQueryChunk = r.requireUint( "cpu_query_chunk", 1u, 65536u );
		if ( obj.contains( "cpu_step_chunk" ) )
			c.cpuStepChunk = r.requireUint( "cpu_step_chunk", 1u, 65536u );
		c.maxVortexParticles = r.requireUint( "max_vortex_particles", 16u, 262144u );
		c.maxShockwaves = r.requireUint( "max_shockwaves", 1u, 256u );
		c.airDensityKgM3 = r.requireFloat( "air_density_kg_m3", 0.05f, 20.f );
		c.airKinematicViscosityM2S = r.requireFloat( "air_kinematic_viscosity_m2_s", 1.e-7f, 1.f );
		c.eddyViscosityM2S = r.requireFloat( "eddy_viscosity_m2_s", 0.f, 2.f );
		c.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 50.f, 2000.f );
		c.minCoreRadiusM = r.requireFloat( "min_core_radius_m", 0.005f, 1.f );
		c.maxCoreRadiusM = r.requireFloat( "max_core_radius_m", 0.05f, 25.f );
		c.vortexStretchingScale = r.requireFloat( "vortex_stretching_scale", 0.f, 5.f );
		c.vortexDecayRatePerS = r.requireFloat( "vortex_decay_rate_per_s", 0.f, 10.f );
		c.curlNoiseAmplitudeMps = r.requireFloat( "curl_noise_amplitude_mps", 0.f, 30.f );
		c.curlNoiseFrequencyInvM = r.requireFloat( "curl_noise_frequency_inv_m", 0.01f, 20.f );
		c.curlNoiseTimeScale = r.requireFloat( "curl_noise_time_scale", 0.f, 10.f );
		c.friedlanderDecayB = r.requireFloat( "friedlander_decay_b", 0.1f, 10.f );
		c.shockReferenceRadiusM = r.requireFloat( "shock_reference_radius_m", 0.05f, 20.f );
		c.swordShedCirculationCoeff = r.requireFloat( "sword_shed_circulation_coeff", 0.f, 5.f );
		c.bodyShedCirculationCoeff = r.requireFloat( "body_shed_circulation_coeff", 0.f, 5.f );
		c.stylizeVortexGain = r.requireFloat( "stylize_vortex_gain", 0.f, 10.f );
		c.stylizeShockwaveExaggeration = r.requireFloat( "stylize_shockwave_exaggeration", 0.f, 10.f );
		c.stylizeCurlTurbulenceScale = r.requireFloat( "stylize_curl_turbulence_scale", 0.f, 10.f );
		if ( r.ok() && c.minCoreRadiusM > c.maxCoreRadiusM )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_core_radius_m",
					"min_core_radius_m must be <= max_core_radius_m" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AeroVortexFieldConfig>( std::move( st ).error() );
		return engine::core::configOk<AeroVortexFieldConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AeroVortexFieldConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AeroVortexFieldConfig>( "Physics/Frontier/AeroVortexField" );
	}
};

struct AeroMemoryFootprint {
	size_t vortexBufferBytes = 0u;
	size_t shockwaveBufferBytes = 0u;
	size_t neonSoaCacheBytes = 0u;
	size_t barnesHutTreeBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t totalCpuBytes = 0u;
	size_t bytesPerVortex = sizeof( AeroVortexParticle );
};

struct AeroDynamicPressureSample {
	AeroVec3 velocityMps{ 0.f, 0.f, 0.f };
	float dynamicPressurePa = 0.f;
	float bernoulliSuctionPa = 0.f;
	float shockOverpressurePa = 0.f;
	float totalGaugePressurePa = 0.f;
	float vorticityMagPerS = 0.f;
};

// Compact 1st-order FMM / Barnes-Hut multipole node over 30-bit Morton Z-order sorted vortices.
struct alignas( 16 ) AeroBarnesHutNode {
	float cx = 0.f, cy = 0.f, cz = 0.f, radiusSq = 0.f;
	float m0x = 0.f, m0y = 0.f, m0z = 0.f, meanSigma2 = 0.01f;
	float dcx = 0.f, dcy = 0.f, dcz = 0.f, weightSum = 0.f;
	float qxx = 0.f, qxy = 0.f, qxz = 0.f;
	float qyx = 0.f, qyy = 0.f, qyz = 0.f;
	float qzx = 0.f, qzy = 0.f, qzz = 0.f;
	uint32_t left = 0xFFFFFFFFu;
	uint32_t right = 0xFFFFFFFFu;
	uint32_t begin = 0u;
	uint32_t end = 0u;
};

// ===========================================================================
// AeroVortexFieldSolver — CPU/NEON + GPU-Ready Aero Field
// ===========================================================================
class AeroVortexFieldSolver {
	AeroVortexFieldConfig cfg_{};
	std::vector<AeroVortexParticle> vortices_{};
	std::vector<AeroVortexParticle> scratchVortices_{};
	std::vector<AeroShockwave> shockwaves_{};

	// Compact contiguous active-vortex SoA arrays for 4-wide ARM64 NEON Biot-Savart evaluation.
	// Pre-reserved to maxVortexParticles -> 0 steady-state heap allocations!
	std::vector<float> soaPx_{};
	std::vector<float> soaPy_{};
	std::vector<float> soaPz_{};
	std::vector<float> soaSigma_{};
	std::vector<float> soaSigma2_{};
	std::vector<float> soaAx_{};
	std::vector<float> soaAy_{};
	std::vector<float> soaAz_{};
	std::vector<uint32_t> activeSlots_{};
	std::vector<int32_t> slotToSoa_{};
	uint32_t activeVortexCount_ = 0u;
	uint32_t writeCursor_ = 0u;
	uint32_t shockCursor_ = 0u;
	float simTimeS_ = 0.f;
	AeroVec3 ambientWindMps_{ 0.f, 0.f, 0.f };

	// Pre-allocated O(N log N) 30-bit Morton Z-order octree Barnes-Hut / 1st-order FMM buffers (0 steady
	// allocs).
	static constexpr uint32_t kBhLeafSize = 32u;
	mutable std::vector<uint32_t> bhMortonA_{};
	mutable std::vector<uint32_t> bhMortonB_{};
	mutable std::vector<uint32_t> bhOrderA_{};
	mutable std::vector<uint32_t> bhOrderB_{};
	mutable std::vector<float> bhPx_{};
	mutable std::vector<float> bhPy_{};
	mutable std::vector<float> bhPz_{};
	mutable std::vector<float> bhSigma_{};
	mutable std::vector<float> bhSigma2_{};
	mutable std::vector<float> bhAx_{};
	mutable std::vector<float> bhAy_{};
	mutable std::vector<float> bhAz_{};
	mutable std::vector<float> bhMinX_{};
	mutable std::vector<float> bhMaxX_{};
	mutable std::vector<float> bhMinY_{};
	mutable std::vector<float> bhMaxY_{};
	mutable std::vector<float> bhMinZ_{};
	mutable std::vector<float> bhMaxZ_{};
	mutable std::vector<AeroBarnesHutNode> bhNodes_{};
	mutable uint32_t bhNodeCount_ = 0u;
	mutable std::atomic<bool> bhTreeDirty_{ true };
	mutable std::atomic<uint32_t> bhBuildSpin_{ 0u };
	bool useBarnesHut_ = true;
	uint32_t bhAutoThreshold_ = 384u;
	float bhOpeningTheta_ = 0.55f;

	engine::core::fields::PhysicalFieldBus* boundBus_ = nullptr;
	engine::core::fields::ProducerHandle busHandle_ = engine::core::fields::kInvalidProducerHandle;

	[[nodiscard]] static uint32_t expandBits10( uint32_t v ) noexcept {
		v &= 0x3FFu;
		v = ( v | ( v << 16u ) ) & 0x030000FFu;
		v = ( v | ( v << 8u ) ) & 0x0300F00Fu;
		v = ( v | ( v << 4u ) ) & 0x030C30C3u;
		v = ( v | ( v << 2u ) ) & 0x09249249u;
		return v;
	}

	[[nodiscard]] static uint32_t encodeMorton30( float ux, float uy, float uz ) noexcept {
		const uint32_t ix = static_cast<uint32_t>( std::clamp( ux * 1023.f, 0.f, 1023.f ) );
		const uint32_t iy = static_cast<uint32_t>( std::clamp( uy * 1023.f, 0.f, 1023.f ) );
		const uint32_t iz = static_cast<uint32_t>( std::clamp( uz * 1023.f, 0.f, 1023.f ) );
		return ( expandBits10( ix ) << 2u ) | ( expandBits10( iy ) << 1u ) | expandBits10( iz );
	}

	void allocateBarnesHutBuffers( uint32_t maxV ) {
		bhMortonA_.assign( maxV, 0u );
		bhMortonB_.assign( maxV, 0u );
		bhOrderA_.assign( maxV, 0u );
		bhOrderB_.assign( maxV, 0u );
		bhPx_.assign( maxV, 0.f );
		bhPy_.assign( maxV, 0.f );
		bhPz_.assign( maxV, 0.f );
		bhSigma_.assign( maxV, 0.1f );
		bhSigma2_.assign( maxV, 0.01f );
		bhAx_.assign( maxV, 0.f );
		bhAy_.assign( maxV, 0.f );
		bhAz_.assign( maxV, 0.f );
		const uint32_t maxNodes = std::max<uint32_t>( 128u, ( maxV / 4u ) + 128u );
		bhMinX_.assign( maxNodes, 0.f );
		bhMaxX_.assign( maxNodes, 0.f );
		bhMinY_.assign( maxNodes, 0.f );
		bhMaxY_.assign( maxNodes, 0.f );
		bhMinZ_.assign( maxNodes, 0.f );
		bhMaxZ_.assign( maxNodes, 0.f );
		bhNodes_.assign( maxNodes, AeroBarnesHutNode{} );
		bhNodeCount_ = 0u;
		bhTreeDirty_.store( true, std::memory_order_release );
	}

	void buildBarnesHutTreeLocked() const noexcept {
		const uint32_t n = activeVortexCount_;
		bhNodeCount_ = 0u;
		if ( n == 0u || bhNodes_.empty() ) {
			bhTreeDirty_.store( false, std::memory_order_release );
			return;
		}

		// 1. Compute tight bounding box of active vortices.
		float minX = soaPx_[0], maxX = soaPx_[0];
		float minY = soaPy_[0], maxY = soaPy_[0];
		float minZ = soaPz_[0], maxZ = soaPz_[0];
		for ( uint32_t i = 1u; i < n; ++i ) {
			minX = std::min( minX, soaPx_[i] );
			maxX = std::max( maxX, soaPx_[i] );
			minY = std::min( minY, soaPy_[i] );
			maxY = std::max( maxY, soaPy_[i] );
			minZ = std::min( minZ, soaPz_[i] );
			maxZ = std::max( maxZ, soaPz_[i] );
		}
		const float invSpanX = 1.f / std::max( 1.e-5f, maxX - minX );
		const float invSpanY = 1.f / std::max( 1.e-5f, maxY - minY );
		const float invSpanZ = 1.f / std::max( 1.e-5f, maxZ - minZ );

		// 2. Encode 30-bit Morton Z-order keys.
		for ( uint32_t i = 0u; i < n; ++i ) {
			bhMortonA_[i] = encodeMorton30( ( soaPx_[i] - minX ) * invSpanX, ( soaPy_[i] - minY ) * invSpanY,
											( soaPz_[i] - minZ ) * invSpanZ );
			bhOrderA_[i] = i;
		}

		// 3. 3-pass 10-bit LSD radix sort in O(N) with zero heap allocations!
		std::array<uint32_t, 1024u> counts{};
		uint32_t* keySrc = bhMortonA_.data();
		uint32_t* keyDst = bhMortonB_.data();
		uint32_t* ordSrc = bhOrderA_.data();
		uint32_t* ordDst = bhOrderB_.data();
		for ( uint32_t pass = 0u; pass < 3u; ++pass ) {
			const uint32_t shift = pass * 10u;
			counts.fill( 0u );
			for ( uint32_t i = 0u; i < n; ++i ) {
				++counts[( keySrc[i] >> shift ) & 0x3FFu];
			}
			uint32_t sum = 0u;
			for ( uint32_t b = 0u; b < 1024u; ++b ) {
				const uint32_t c = counts[b];
				counts[b] = sum;
				sum += c;
			}
			for ( uint32_t i = 0u; i < n; ++i ) {
				const uint32_t bucket = ( keySrc[i] >> shift ) & 0x3FFu;
				const uint32_t dst = counts[bucket]++;
				keyDst[dst] = keySrc[i];
				ordDst[dst] = ordSrc[i];
			}
			std::swap( keySrc, keyDst );
			std::swap( ordSrc, ordDst );
		}
		// After 3 passes (odd), sorted data is in keySrc (=bhMortonB_) and ordSrc (=bhOrderB_).
		// Scatter Morton-sorted particles into spatially coherent SoA arrays.
		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t src = ordSrc[i];
			bhMortonA_[i] = keySrc[i];
			bhOrderA_[i] = src;
			bhPx_[i] = soaPx_[src];
			bhPy_[i] = soaPy_[src];
			bhPz_[i] = soaPz_[src];
			bhSigma_[i] = soaSigma_[src];
			bhSigma2_[i] = soaSigma2_[src];
			bhAx_[i] = soaAx_[src];
			bhAy_[i] = soaAy_[src];
			bhAz_[i] = soaAz_[src];
		}

		// 4. Build compressed 30-bit Morton octree/BVH iteratively (zero recursion, zero heap allocs).
		const uint32_t maxNodes = static_cast<uint32_t>( bhNodes_.size() );
		struct BuildTask {
			uint32_t nodeIdx;
			uint32_t begin;
			uint32_t end;
		};
		std::array<BuildTask, 128u> stack{};
		uint32_t sp = 0u;
		bhNodeCount_ = 1u;
		bhNodes_[0] = AeroBarnesHutNode{};
		bhNodes_[0].begin = 0u;
		bhNodes_[0].end = n;
		stack[sp++] = BuildTask{ 0u, 0u, n };

		while ( sp > 0u ) {
			const BuildTask t = stack[--sp];
			const uint32_t count = t.end - t.begin;
			if ( count <= kBhLeafSize || bhNodeCount_ + 2u > maxNodes || sp + 2u > stack.size() ) {
				bhNodes_[t.nodeIdx].left = 0xFFFFFFFFu;
				bhNodes_[t.nodeIdx].right = 0xFFFFFFFFu;
				continue;
			}
			const uint32_t firstKey = bhMortonA_[t.begin];
			const uint32_t lastKey = bhMortonA_[t.end - 1u];
			uint32_t split = ( t.begin + t.end ) >> 1u;
			if ( firstKey != lastKey ) {
				const uint32_t diff = firstKey ^ lastKey;
				const uint32_t highBit = 31u - static_cast<uint32_t>( std::countl_zero( diff ) );
				const uint32_t mask = 1u << highBit;
				uint32_t lo = t.begin;
				uint32_t hi = t.end - 1u;
				while ( lo < hi ) {
					const uint32_t mid = ( lo + hi ) >> 1u;
					if ( ( bhMortonA_[mid] & mask ) == 0u ) {
						lo = mid + 1u;
					} else {
						hi = mid;
					}
				}
				split = lo;
				if ( split <= t.begin || split >= t.end ) {
					split = ( t.begin + t.end ) >> 1u;
				}
			}

			const uint32_t leftIdx = bhNodeCount_++;
			const uint32_t rightIdx = bhNodeCount_++;
			bhNodes_[t.nodeIdx].left = leftIdx;
			bhNodes_[t.nodeIdx].right = rightIdx;
			bhNodes_[leftIdx] = AeroBarnesHutNode{};
			bhNodes_[leftIdx].begin = t.begin;
			bhNodes_[leftIdx].end = split;
			bhNodes_[rightIdx] = AeroBarnesHutNode{};
			bhNodes_[rightIdx].begin = split;
			bhNodes_[rightIdx].end = t.end;

			stack[sp++] = BuildTask{ rightIdx, split, t.end };
			stack[sp++] = BuildTask{ leftIdx, t.begin, split };
		}

		// 5. Bottom-up exact monopole + 1st-order dipole tensor aggregation via parallel-axis shift,
		// with exact union-AABB tight bounding spheres (zero multi-level triangle-inequality inflation!).
		for ( int ni = int( bhNodeCount_ ) - 1; ni >= 0; --ni ) {
			const uint32_t uNi = uint32_t( ni );
			AeroBarnesHutNode& nd = bhNodes_[uNi];
			if ( nd.left == 0xFFFFFFFFu ) {
				float bx0 = bhPx_[nd.begin], bx1 = bx0;
				float by0 = bhPy_[nd.begin], by1 = by0;
				float bz0 = bhPz_[nd.begin], bz1 = bz0;
				for ( uint32_t i = nd.begin + 1u; i < nd.end; ++i ) {
					bx0 = std::min( bx0, bhPx_[i] );
					bx1 = std::max( bx1, bhPx_[i] );
					by0 = std::min( by0, bhPy_[i] );
					by1 = std::max( by1, bhPy_[i] );
					bz0 = std::min( bz0, bhPz_[i] );
					bz1 = std::max( bz1, bhPz_[i] );
				}
				bhMinX_[uNi] = bx0;
				bhMaxX_[uNi] = bx1;
				bhMinY_[uNi] = by0;
				bhMaxY_[uNi] = by1;
				bhMinZ_[uNi] = bz0;
				bhMaxZ_[uNi] = bz1;
				const float cx = 0.5f * ( bx0 + bx1 );
				const float cy = 0.5f * ( by0 + by1 );
				const float cz = 0.5f * ( bz0 + bz1 );
				nd.cx = cx;
				nd.cy = cy;
				nd.cz = cz;
				float maxR2 = 0.f;
				float m0x = 0.f, m0y = 0.f, m0z = 0.f;
				float dcx = 0.f, dcy = 0.f, dcz = 0.f;
				float qxx = 0.f, qxy = 0.f, qxz = 0.f;
				float qyx = 0.f, qyy = 0.f, qyz = 0.f;
				float qzx = 0.f, qzy = 0.f, qzz = 0.f;
				float wSum = 0.f, sig2Acc = 0.f;
				for ( uint32_t i = nd.begin; i < nd.end; ++i ) {
					const float dx = bhPx_[i] - cx;
					const float dy = bhPy_[i] - cy;
					const float dz = bhPz_[i] - cz;
					maxR2 = std::max( maxR2, dx * dx + dy * dy + dz * dz );
					const float ax = bhAx_[i];
					const float ay = bhAy_[i];
					const float az = bhAz_[i];
					m0x += ax;
					m0y += ay;
					m0z += az;
					dcx += ay * dz - az * dy;
					dcy += az * dx - ax * dz;
					dcz += ax * dy - ay * dx;
					qxx += dx * ax;
					qxy += dx * ay;
					qxz += dx * az;
					qyx += dy * ax;
					qyy += dy * ay;
					qyz += dy * az;
					qzx += dz * ax;
					qzy += dz * ay;
					qzz += dz * az;
					const float w = std::sqrt( ax * ax + ay * ay + az * az ) + 1.e-6f;
					wSum += w;
					sig2Acc += w * bhSigma2_[i];
				}
				nd.radiusSq = maxR2;
				nd.m0x = m0x;
				nd.m0y = m0y;
				nd.m0z = m0z;
				nd.dcx = dcx;
				nd.dcy = dcy;
				nd.dcz = dcz;
				nd.qxx = qxx;
				nd.qxy = qxy;
				nd.qxz = qxz;
				nd.qyx = qyx;
				nd.qyy = qyy;
				nd.qyz = qyz;
				nd.qzx = qzx;
				nd.qzy = qzy;
				nd.qzz = qzz;
				nd.weightSum = wSum;
				nd.meanSigma2 = ( wSum > 0.f ) ? ( sig2Acc / wSum ) : 0.01f;
			} else {
				const AeroBarnesHutNode& L = bhNodes_[nd.left];
				const AeroBarnesHutNode& R = bhNodes_[nd.right];
				const float bMinX = std::min( bhMinX_[nd.left], bhMinX_[nd.right] );
				const float bMaxX = std::max( bhMaxX_[nd.left], bhMaxX_[nd.right] );
				const float bMinY = std::min( bhMinY_[nd.left], bhMinY_[nd.right] );
				const float bMaxY = std::max( bhMaxY_[nd.left], bhMaxY_[nd.right] );
				const float bMinZ = std::min( bhMinZ_[nd.left], bhMinZ_[nd.right] );
				const float bMaxZ = std::max( bhMaxZ_[nd.left], bhMaxZ_[nd.right] );
				bhMinX_[uNi] = bMinX;
				bhMaxX_[uNi] = bMaxX;
				bhMinY_[uNi] = bMinY;
				bhMaxY_[uNi] = bMaxY;
				bhMinZ_[uNi] = bMinZ;
				bhMaxZ_[uNi] = bMaxZ;

				const float wSum = L.weightSum + R.weightSum;
				const float invW = ( wSum > 1.e-12f ) ? ( 1.f / wSum ) : 0.5f;
				const float wL = ( wSum > 1.e-12f ) ? ( L.weightSum * invW ) : 0.5f;
				const float wR = 1.f - wL;
				const float cx = wL * L.cx + wR * R.cx;
				const float cy = wL * L.cy + wR * R.cy;
				const float cz = wL * L.cz + wR * R.cz;
				nd.cx = cx;
				nd.cy = cy;
				nd.cz = cz;
				const float ex = std::max( cx - bMinX, bMaxX - cx );
				const float ey = std::max( cy - bMinY, bMaxY - cy );
				const float ez = std::max( cz - bMinZ, bMaxZ - cz );
				nd.radiusSq = ex * ex + ey * ey + ez * ez;

				const float sLx = L.cx - cx, sLy = L.cy - cy, sLz = L.cz - cz;
				const float sRx = R.cx - cx, sRy = R.cy - cy, sRz = R.cz - cz;

				// Exact O(1) parallel-axis shift of monopole + 1st-order dipole moments!
				nd.m0x = L.m0x + R.m0x;
				nd.m0y = L.m0y + R.m0y;
				nd.m0z = L.m0z + R.m0z;
				nd.dcx = L.dcx + ( L.m0y * sLz - L.m0z * sLy ) + R.dcx + ( R.m0y * sRz - R.m0z * sRy );
				nd.dcy = L.dcy + ( L.m0z * sLx - L.m0x * sLz ) + R.dcy + ( R.m0z * sRx - R.m0x * sRz );
				nd.dcz = L.dcz + ( L.m0x * sLy - L.m0y * sLx ) + R.dcz + ( R.m0x * sRy - R.m0y * sRx );

				nd.qxx = L.qxx + sLx * L.m0x + R.qxx + sRx * R.m0x;
				nd.qxy = L.qxy + sLx * L.m0y + R.qxy + sRx * R.m0y;
				nd.qxz = L.qxz + sLx * L.m0z + R.qxz + sRx * R.m0z;

				nd.qyx = L.qyx + sLy * L.m0x + R.qyx + sRy * R.m0x;
				nd.qyy = L.qyy + sLy * L.m0y + R.qyy + sRy * R.m0y;
				nd.qyz = L.qyz + sLy * L.m0z + R.qyz + sRy * R.m0z;

				nd.qzx = L.qzx + sLz * L.m0x + R.qzx + sRz * R.m0x;
				nd.qzy = L.qzy + sLz * L.m0y + R.qzy + sRz * R.m0y;
				nd.qzz = L.qzz + sLz * L.m0z + R.qzz + sRz * R.m0z;

				nd.weightSum = wSum;
				nd.meanSigma2 = wL * L.meanSigma2 + wR * R.meanSigma2;
			}
		}
		bhTreeDirty_.store( false, std::memory_order_release );
	}

	void ensureBarnesHutBuilt() const noexcept {
		if ( !bhTreeDirty_.load( std::memory_order_acquire ) ) {
			return;
		}
		uint32_t expected = 0u;
		while ( !bhBuildSpin_.compare_exchange_weak( expected, 1u, std::memory_order_acquire,
													 std::memory_order_relaxed ) ) {
			expected = 0u;
		}
		if ( bhTreeDirty_.load( std::memory_order_relaxed ) ) {
			buildBarnesHutTreeLocked();
		}
		bhBuildSpin_.store( 0u, std::memory_order_release );
	}

	[[nodiscard]] AeroVec3 evalDirectRangeNeon( AeroVec3 qPos, const float* px, const float* py,
												const float* pz, const float* sig2, const float* ax,
												const float* ay, const float* az, uint32_t begin,
												uint32_t end ) const noexcept {
		AeroVec3 uSwirl{ 0.f, 0.f, 0.f };
		uint32_t j = begin;
#if defined( __aarch64__ )
		const float32x4_t qx = vdupq_n_f32( qPos.x );
		const float32x4_t qy = vdupq_n_f32( qPos.y );
		const float32x4_t qz = vdupq_n_f32( qPos.z );
		const float32x4_t vInv4Pi = vdupq_n_f32( aero_detail::kInvFourPi );
		float32x4_t accX = vdupq_n_f32( 0.f );
		float32x4_t accY = vdupq_n_f32( 0.f );
		float32x4_t accZ = vdupq_n_f32( 0.f );
		for ( ; j + 4u <= end; j += 4u ) {
			const float32x4_t rx = vsubq_f32( qx, vld1q_f32( &px[j] ) );
			const float32x4_t ry = vsubq_f32( qy, vld1q_f32( &py[j] ) );
			const float32x4_t rz = vsubq_f32( qz, vld1q_f32( &pz[j] ) );
			const float32x4_t s2 =
				vfmaq_f32( vfmaq_f32( vfmaq_f32( vld1q_f32( &sig2[j] ), rx, rx ), ry, ry ), rz, rz );
			const float32x4_t invS = vdivq_f32( vdupq_n_f32( 1.f ), vsqrtq_f32( s2 ) );
			const float32x4_t scale = vmulq_f32( vInv4Pi, vmulq_f32( invS, vmulq_f32( invS, invS ) ) );
			const float32x4_t vax = vld1q_f32( &ax[j] );
			const float32x4_t vay = vld1q_f32( &ay[j] );
			const float32x4_t vaz = vld1q_f32( &az[j] );
			const float32x4_t cx = vfmsq_f32( vmulq_f32( vay, rz ), vaz, ry );
			const float32x4_t cy = vfmsq_f32( vmulq_f32( vaz, rx ), vax, rz );
			const float32x4_t cz = vfmsq_f32( vmulq_f32( vax, ry ), vay, rx );
			accX = vfmaq_f32( accX, cx, scale );
			accY = vfmaq_f32( accY, cy, scale );
			accZ = vfmaq_f32( accZ, cz, scale );
		}
		uSwirl = AeroVec3{ vaddvq_f32( accX ), vaddvq_f32( accY ), vaddvq_f32( accZ ) };
#endif
		for ( ; j < end; ++j ) {
			const AeroVec3 r = qPos - AeroVec3{ px[j], py[j], pz[j] };
			const float s2 = simd_dot( r, r ) + sig2[j];
			const float invS = 1.f / std::sqrt( s2 );
			const float scale = aero_detail::kInvFourPi * invS * invS * invS;
			const AeroVec3 alpha{ ax[j], ay[j], az[j] };
			uSwirl += simd_cross( alpha, r ) * scale;
		}
		return uSwirl;
	}

	static bool busSampleVelPressure( void* ctx, simd_float3 worldPosM,
									  engine::core::fields::VelocityPressureSample& outSample ) noexcept {
		const auto* self = static_cast<const AeroVortexFieldSolver*>( ctx );
		if ( !self ) {
			return false;
		}
		const AeroDynamicPressureSample dp = self->queryDynamicPressure( worldPosM );
		outSample.velX = dp.velocityMps.x;
		outSample.velY = dp.velocityMps.y;
		outSample.velZ = dp.velocityMps.z;
		outSample.overpressurePa = dp.totalGaugePressurePa;
		outSample.densityKgM3 = self->cfg_.airDensityKgM3;
		outSample.temperatureK = engine::core::fields::kAmbientTemperatureKelvin;
		outSample.vorticityMagPerS = dp.vorticityMagPerS;
		outSample.mediumFlags = engine::core::fields::kMediumGas;
		if ( std::fabs( dp.shockOverpressurePa ) > 1.f ) {
			outSample.mediumFlags |= engine::core::fields::kMediumShockFront;
		}
		return true;
	}

	[[nodiscard]] static bool isFiniteVec3( AeroVec3 v ) noexcept {
		return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
	}

	[[nodiscard]] float clampCoreRadius( float radiusM ) const noexcept {
		const float loR = std::min( cfg_.minCoreRadiusM, cfg_.maxCoreRadiusM );
		const float hiR = std::max( cfg_.minCoreRadiusM, cfg_.maxCoreRadiusM );
		return std::clamp( radiusM, loR, hiR );
	}

	void ensureAllocated() {
		if ( !vortices_.empty() || !shockwaves_.empty() )
			return;
		const uint32_t maxV = cfg_.maxVortexParticles;
		const uint32_t maxS = cfg_.maxShockwaves;
		vortices_.assign( maxV, AeroVortexParticle{} );
		scratchVortices_.assign( maxV, AeroVortexParticle{} );
		shockwaves_.assign( maxS, AeroShockwave{} );
		soaPx_.assign( maxV, 0.f );
		soaPy_.assign( maxV, 0.f );
		soaPz_.assign( maxV, 0.f );
		soaSigma_.assign( maxV, 0.1f );
		soaSigma2_.assign( maxV, 0.01f );
		soaAx_.assign( maxV, 0.f );
		soaAy_.assign( maxV, 0.f );
		soaAz_.assign( maxV, 0.f );
		activeSlots_.assign( maxV, 0u );
		slotToSoa_.assign( maxV, -1 );
		allocateBarnesHutBuffers( maxV );
	}

	void rebuildNeonSoa() noexcept {
		activeVortexCount_ = 0u;
		const uint32_t cap = static_cast<uint32_t>( vortices_.size() );
		std::fill( slotToSoa_.begin(), slotToSoa_.end(), -1 );
		for ( uint32_t slot = 0u; slot < cap; ++slot ) {
			const auto& v = vortices_[slot];
			if ( v.velAndLifetimeS.w <= 0.f )
				continue;
			const float sigma = clampCoreRadius( v.posAndCoreRadiusM.w );
			const uint32_t k = activeVortexCount_++;
			activeSlots_[k] = slot;
			slotToSoa_[slot] = static_cast<int32_t>( k );
			soaPx_[k] = v.posAndCoreRadiusM.x;
			soaPy_[k] = v.posAndCoreRadiusM.y;
			soaPz_[k] = v.posAndCoreRadiusM.z;
			soaSigma_[k] = sigma;
			soaSigma2_[k] = sigma * sigma;
			soaAx_[k] = v.strengthAndAgeS.x;
			soaAy_[k] = v.strengthAndAgeS.y;
			soaAz_[k] = v.strengthAndAgeS.z;
		}
		bhTreeDirty_.store( true, std::memory_order_release );
	}

public:
	AeroVortexFieldSolver() = default;
	explicit AeroVortexFieldSolver( const AeroVortexFieldConfig& cfg ) { init( cfg ); }
	~AeroVortexFieldSolver() { detachFromFieldBus(); }
	AeroVortexFieldSolver( const AeroVortexFieldSolver& ) = delete;
	AeroVortexFieldSolver& operator=( const AeroVortexFieldSolver& ) = delete;

	void init( const AeroVortexFieldConfig& cfg ) {
		cfg_ = cfg;
		vortices_.assign( cfg.maxVortexParticles, AeroVortexParticle{} );
		scratchVortices_.assign( cfg.maxVortexParticles, AeroVortexParticle{} );
		shockwaves_.assign( cfg.maxShockwaves, AeroShockwave{} );
		soaPx_.assign( cfg.maxVortexParticles, 0.f );
		soaPy_.assign( cfg.maxVortexParticles, 0.f );
		soaPz_.assign( cfg.maxVortexParticles, 0.f );
		soaSigma_.assign( cfg.maxVortexParticles, 0.1f );
		soaSigma2_.assign( cfg.maxVortexParticles, 0.01f );
		soaAx_.assign( cfg.maxVortexParticles, 0.f );
		soaAy_.assign( cfg.maxVortexParticles, 0.f );
		soaAz_.assign( cfg.maxVortexParticles, 0.f );
		activeSlots_.assign( cfg.maxVortexParticles, 0u );
		slotToSoa_.assign( cfg.maxVortexParticles, -1 );
		allocateBarnesHutBuffers( cfg.maxVortexParticles );
		activeVortexCount_ = 0u;
		writeCursor_ = 0u;
		shockCursor_ = 0u;
		simTimeS_ = 0.f;
	}

	void clear() noexcept {
		for ( auto& v : vortices_ )
			v = AeroVortexParticle{};
		for ( auto& s : shockwaves_ )
			s = AeroShockwave{};
		std::fill( slotToSoa_.begin(), slotToSoa_.end(), -1 );
		activeVortexCount_ = 0u;
		bhNodeCount_ = 0u;
		bhTreeDirty_.store( true, std::memory_order_release );
		writeCursor_ = 0u;
		shockCursor_ = 0u;
		simTimeS_ = 0.f;
	}

	void setConfig( const AeroVortexFieldConfig& cfg ) noexcept {
		cfg_ = cfg;
		for ( uint32_t k = 0u; k < activeVortexCount_; ++k ) {
			const uint32_t slot = activeSlots_[k];
			const float sigma = clampCoreRadius( vortices_[slot].posAndCoreRadiusM.w );
			soaSigma_[k] = sigma;
			soaSigma2_[k] = sigma * sigma;
		}
		bhTreeDirty_.store( true, std::memory_order_release );
	}
	[[nodiscard]] const AeroVortexFieldConfig& config() const noexcept { return cfg_; }
	void setAmbientWind( AeroVec3 windMps ) noexcept {
		if ( isFiniteVec3( windMps ) )
			ambientWindMps_ = windMps;
	}
	void setSimTime( float tS ) noexcept {
		if ( std::isfinite( tS ) )
			simTimeS_ = tS;
	}
	[[nodiscard]] float simTime() const noexcept { return simTimeS_; }

	// Emit a single Lagrangian vortex particle (zero steady-state heap allocations; ring-wraps at
	// maxVortexParticles).
	uint32_t emitVortex( AeroVec3 posM, AeroVec3 strengthM3S, float coreRadiusM, float lifetimeS ) {
		if ( !isFiniteVec3( posM ) || !isFiniteVec3( strengthM3S ) || !std::isfinite( coreRadiusM ) ||
			 !std::isfinite( lifetimeS ) || lifetimeS <= 0.f || cfg_.maxVortexParticles == 0u )
			return 0u;
		ensureAllocated();
		if ( vortices_.empty() )
			return 0u;
		const uint32_t slot = writeCursor_ % static_cast<uint32_t>( vortices_.size() );
		++writeCursor_;
		const float sigma = clampCoreRadius( coreRadiusM );
		vortices_[slot] = AeroVortexParticle{
			AeroVec4{ posM.x, posM.y, posM.z, sigma },
			AeroVec4{ strengthM3S.x, strengthM3S.y, strengthM3S.z, 0.f },
			AeroVec4{ ambientWindMps_.x, ambientWindMps_.y, ambientWindMps_.z, lifetimeS },
		};
		int32_t soaIdx = slotToSoa_[slot];
		if ( soaIdx < 0 ) {
			soaIdx = static_cast<int32_t>( activeVortexCount_++ );
			activeSlots_[static_cast<uint32_t>( soaIdx )] = slot;
			slotToSoa_[slot] = soaIdx;
		}
		const uint32_t k = static_cast<uint32_t>( soaIdx );
		soaPx_[k] = posM.x;
		soaPy_[k] = posM.y;
		soaPz_[k] = posM.z;
		soaSigma_[k] = sigma;
		soaSigma2_[k] = sigma * sigma;
		soaAx_[k] = strengthM3S.x;
		soaAy_[k] = strengthM3S.y;
		soaAz_[k] = strengthM3S.z;
		bhTreeDirty_.store( true, std::memory_order_release );
		return slot;
	}

	// Emit a closed vortex ring (N vortex particles tangent to circle of radius R around axisHat).
	void emitVortexRing( AeroVec3 centerM, AeroVec3 axisHat, float ringRadiusM, float circulationM2S,
						 uint32_t segments = 16u, float coreRadiusM = 0.08f, float lifetimeS = 4.f ) {
		if ( !isFiniteVec3( centerM ) || !isFiniteVec3( axisHat ) || !std::isfinite( ringRadiusM ) ||
			 !std::isfinite( circulationM2S ) || !std::isfinite( coreRadiusM ) || !std::isfinite( lifetimeS ) ||
			 ringRadiusM <= 1.e-6f || lifetimeS <= 0.f )
			return;
		const float axisLen = simd_length( axisHat );
		if ( !( axisLen > 1.e-6f ) || !std::isfinite( axisLen ) )
			return;
		const AeroVec3 n = axisHat / axisLen;
		const AeroVec3 up = std::abs( n.z ) < 0.9f ? AeroVec3{ 0.f, 0.f, 1.f } : AeroVec3{ 1.f, 0.f, 0.f };
		const AeroVec3 rawU = simd_cross( up, n );
		const float uLen = simd_length( rawU );
		if ( !( uLen > 1.e-6f ) || !std::isfinite( uLen ) )
			return;
		const AeroVec3 u = rawU / uLen;
		const AeroVec3 v = simd_cross( n, u );
		const uint32_t segs = std::max( 4u, segments );
		const float segLen = ( 6.2831853f * ringRadiusM ) / float( segs );
		for ( uint32_t i = 0u; i < segs; ++i ) {
			const float phi = ( 6.2831853f * float( i ) ) / float( segs );
			const float c = std::cos( phi );
			const float s = std::sin( phi );
			const AeroVec3 pos = centerM + ( u * c + v * s ) * ringRadiusM;
			const AeroVec3 tangent = -u * s + v * c;
			emitVortex( pos, tangent * ( circulationM2S * segLen ), coreRadiusM, lifetimeS );
		}
	}

	// Shed trailing blade-tip & counter-rotating Karman wake vortices behind a fast sword cut!
	void shedSwordWake( AeroVec3 tipPrevM, AeroVec3 tipCurrM, AeroVec3 hiltCurrM, float dtS,
						float bladeWidthM = 0.045f, float lifetimeS = 1.6f ) {
		if ( !isFiniteVec3( tipPrevM ) || !isFiniteVec3( tipCurrM ) || !isFiniteVec3( hiltCurrM ) ||
			 !std::isfinite( dtS ) || !std::isfinite( bladeWidthM ) || !std::isfinite( lifetimeS ) ||
			 dtS <= 1.e-6f || bladeWidthM <= 0.f || lifetimeS <= 0.f )
			return;
		const AeroVec3 bladeVec = tipCurrM - hiltCurrM;
		const float bladeLen = simd_length( bladeVec );
		if ( !( bladeLen > 1.e-4f ) || !std::isfinite( bladeLen ) )
			return;
		const AeroVec3 tipVel = ( tipCurrM - tipPrevM ) / dtS;
		const float speed = simd_length( tipVel );
		if ( !( speed >= 1.5f ) || !std::isfinite( speed ) )
			return;
		const AeroVec3 bladeDir = bladeVec / bladeLen;
		const AeroVec3 sweepDir = tipVel / speed;
		AeroVec3 wakeNormal = simd_cross( bladeDir, sweepDir );
		const float wnLen = simd_length( wakeNormal );
		if ( !( wnLen >= 1.e-4f ) || !std::isfinite( wnLen ) )
			return;
		wakeNormal /= wnLen;

		// Circulation Gamma = C_shed * speed * bladeWidth; strength alpha = Gamma * segmentLength.
		const float gamma = cfg_.swordShedCirculationCoeff * speed * bladeWidthM;
		const AeroVec3 midPos = 0.5f * ( tipCurrM + hiltCurrM );
		const AeroVec3 tipWakePos = tipCurrM - sweepDir * ( 0.04f );

		// Shed tip vortex (spinning around sweep axis) + bound shear pair along blade span.
		emitVortex( tipWakePos, sweepDir * ( gamma * bladeLen * 0.55f ),
					std::max( cfg_.minCoreRadiusM, bladeWidthM * 1.4f ), lifetimeS );
		emitVortex( midPos + wakeNormal * ( 0.5f * bladeWidthM ), bladeDir * ( gamma * bladeLen * 0.45f ),
					std::max( cfg_.minCoreRadiusM, bladeWidthM * 1.6f ), lifetimeS );
		emitVortex( midPos - wakeNormal * ( 0.5f * bladeWidthM ), -bladeDir * ( gamma * bladeLen * 0.45f ),
					std::max( cfg_.minCoreRadiusM, bladeWidthM * 1.6f ), lifetimeS );
	}

	// Shed trailing aerodynamic wake vortices behind a sprinting/leaping body or tumbling debris.
	void shedBodyWake( AeroVec3 bodyPosM, AeroVec3 bodyVelMps, float bodyRadiusM, float lifetimeS = 2.0f ) {
		if ( !isFiniteVec3( bodyPosM ) || !isFiniteVec3( bodyVelMps ) || !std::isfinite( bodyRadiusM ) ||
			 !std::isfinite( lifetimeS ) || bodyRadiusM <= 1.e-5f || lifetimeS <= 0.f )
			return;
		const float speed = simd_length( bodyVelMps );
		if ( !( speed >= 1.f ) || !std::isfinite( speed ) )
			return;
		const AeroVec3 dir = bodyVelMps / speed;
		const AeroVec3 up = std::abs( dir.z ) < 0.9f ? AeroVec3{ 0.f, 0.f, 1.f } : AeroVec3{ 1.f, 0.f, 0.f };
		const AeroVec3 rawSide = simd_cross( dir, up );
		const float sideLen = simd_length( rawSide );
		if ( !( sideLen > 1.e-6f ) || !std::isfinite( sideLen ) )
			return;
		const AeroVec3 side = rawSide / sideLen;
		const float gamma = cfg_.bodyShedCirculationCoeff * speed * bodyRadiusM;
		const float segLen = bodyRadiusM * 1.5f;
		const AeroVec3 wakePos = bodyPosM - dir * ( bodyRadiusM * 1.2f );
		emitVortex( wakePos + side * ( 0.7f * bodyRadiusM ), up * ( gamma * segLen ),
					std::max( cfg_.minCoreRadiusM, bodyRadiusM * 0.5f ), lifetimeS );
		emitVortex( wakePos - side * ( 0.7f * bodyRadiusM ), -up * ( gamma * segLen ),
					std::max( cfg_.minCoreRadiusM, bodyRadiusM * 0.5f ), lifetimeS );
	}

	// Trigger a compressible radial Friedlander shockwave expanding at acoustic Mach speed (343 m/s).
	uint32_t triggerShockwave( AeroVec3 originM, float peakOverpressurePa, float positivePhaseDurationS,
							   float maxRangeM = 80.f, float machMultiplier = 1.f, float perShockExag = 1.f ) {
		if ( !isFiniteVec3( originM ) || !std::isfinite( peakOverpressurePa ) ||
			 !std::isfinite( positivePhaseDurationS ) || !std::isfinite( maxRangeM ) ||
			 !std::isfinite( machMultiplier ) || !std::isfinite( perShockExag ) || cfg_.maxShockwaves == 0u )
			return 0u;
		ensureAllocated();
		if ( shockwaves_.empty() )
			return 0u;
		const uint32_t slot = shockCursor_ % static_cast<uint32_t>( shockwaves_.size() );
		++shockCursor_;
		shockwaves_[slot] = AeroShockwave{
			AeroVec4{ originM.x, originM.y, originM.z, simTimeS_ },
			AeroVec4{ peakOverpressurePa, std::max( 1.e-3f, positivePhaseDurationS ), cfg_.friedlanderDecayB,
					  cfg_.speedOfSoundMps * std::max( 0.25f, machMultiplier ) },
			AeroVec4{ cfg_.shockReferenceRadiusM, std::max( 1.f, maxRangeM ), 1.f, perShockExag },
		};
		return slot;
	}

	// Build GPU uniform struct matching AeroVortexField.metal.
	[[nodiscard]] AeroFieldParams makeGpuParams( float dtS, uint32_t queryCount = 0u ) const noexcept {
		AeroFieldParams p{};
		p.vortexCount = static_cast<uint32_t>( vortices_.size() );
		p.shockwaveCount = static_cast<uint32_t>( shockwaves_.size() );
		p.queryCount = queryCount;
		p.flags = 0u;
		p.simTimeS = simTimeS_;
		p.dtS = dtS;
		p.airDensityKgM3 = cfg_.airDensityKgM3;
		p.speedOfSoundMps = cfg_.speedOfSoundMps;
		p.effectiveViscosityM2S = cfg_.airKinematicViscosityM2S + cfg_.eddyViscosityM2S;
		p.minCoreRadiusM = cfg_.minCoreRadiusM;
		p.maxCoreRadiusM = cfg_.maxCoreRadiusM;
		p.vortexStretchingScale = cfg_.vortexStretchingScale;
		p.vortexDecayRatePerS = cfg_.vortexDecayRatePerS;
		p.curlNoiseAmpMps = cfg_.curlNoiseAmplitudeMps;
		p.curlNoiseFreqInvM = cfg_.curlNoiseFrequencyInvM;
		p.curlNoiseTimeScale = cfg_.curlNoiseTimeScale;
		p.stylizeVortexGain = cfg_.stylizeVortexGain;
		p.stylizeShockwaveExag = cfg_.stylizeShockwaveExaggeration;
		p.stylizeCurlScale = cfg_.stylizeCurlTurbulenceScale;
		p.ambientWindAndPad = AeroVec4{ ambientWindMps_.x, ambientWindMps_.y, ambientWindMps_.z, 0.f };
		return p;
	}

	// Single-point analytical evaluation (const & thread-safe; auto-dispatches O(N log N) 30-bit Morton
	// Barnes-Hut/FMM for large vortex clouds and exact 4-wide ARM64 NEON direct Biot-Savart for small N!).
	void setBarnesHutEnabled( bool enabled ) noexcept { useBarnesHut_ = enabled; }
	[[nodiscard]] bool isBarnesHutEnabled() const noexcept { return useBarnesHut_; }
	void setBarnesHutTheta( float theta ) noexcept {
		if ( std::isfinite( theta ) ) {
			bhOpeningTheta_ = std::clamp( theta, 0.1f, 1.25f );
		}
	}
	[[nodiscard]] float barnesHutTheta() const noexcept { return bhOpeningTheta_; }
	void setBarnesHutAutoThreshold( uint32_t threshold ) noexcept { bhAutoThreshold_ = threshold; }
	[[nodiscard]] uint32_t barnesHutAutoThreshold() const noexcept { return bhAutoThreshold_; }
	void rebuildBarnesHutTree() const noexcept { ensureBarnesHutBuilt(); }
	[[nodiscard]] uint32_t barnesHutNodeCount() const noexcept { return bhNodeCount_; }

	// Exact O(N) 4-wide NEON direct Biot-Savart vortex-induced velocity oracle (includes stylizeVortexGain).
	[[nodiscard]] AeroVec3 evaluateVelocityDirectCpu( AeroVec3 qPos ) const noexcept {
		if ( activeVortexCount_ == 0u ) {
			return AeroVec3{ 0.f, 0.f, 0.f };
		}
		return evalDirectRangeNeon( qPos, soaPx_.data(), soaPy_.data(), soaPz_.data(), soaSigma2_.data(),
									soaAx_.data(), soaAy_.data(), soaAz_.data(), 0u, activeVortexCount_ ) *
			   cfg_.stylizeVortexGain;
	}

	// O(log N) 30-bit Morton octree Barnes-Hut + 1st-order FMM dipole velocity evaluation (0 heap allocs!).
	[[nodiscard]] AeroVec3 evaluateVelocityBarnesHutCpu( AeroVec3 qPos ) const noexcept {
		if ( activeVortexCount_ == 0u ) {
			return AeroVec3{ 0.f, 0.f, 0.f };
		}
		ensureBarnesHutBuilt();
		if ( bhNodeCount_ == 0u ) {
			return AeroVec3{ 0.f, 0.f, 0.f };
		}

		const float thetaSq = bhOpeningTheta_ * bhOpeningTheta_;
		AeroVec3 uSwirl{ 0.f, 0.f, 0.f };
		std::array<uint32_t, 64u> stack{};
		uint32_t sp = 0u;
		stack[sp++] = 0u;

		while ( sp > 0u ) {
			const AeroBarnesHutNode& nd = bhNodes_[stack[--sp]];
			const float rx = qPos.x - nd.cx;
			const float ry = qPos.y - nd.cy;
			const float rz = qPos.z - nd.cz;
			const float r2 = rx * rx + ry * ry + rz * rz;
			// Check well-separated MAC BEFORE leaf test so distant leaves also take O(1) FMM multipole!
			if ( nd.radiusSq < thetaSq * r2 ) {
				const float s2 = r2 + nd.meanSigma2;
				const float invS = 1.f / std::sqrt( std::max( 1.e-20f, s2 ) );
				const float invS2 = invS * invS;
				const float invS3 = invS * invS2;
				const float invS5 = invS3 * invS2;

				const float mXrX = nd.m0y * rz - nd.m0z * ry;
				const float mXrY = nd.m0z * rx - nd.m0x * rz;
				const float mXrZ = nd.m0x * ry - nd.m0y * rx;

				const float vdx = rx * nd.qxx + ry * nd.qyx + rz * nd.qzx;
				const float vdy = rx * nd.qxy + ry * nd.qyy + rz * nd.qzy;
				const float vdz = rx * nd.qxz + ry * nd.qyz + rz * nd.qzz;

				const float dXrX = vdy * rz - vdz * ry;
				const float dXrY = vdz * rx - vdx * rz;
				const float dXrZ = vdx * ry - vdy * rx;

				const float c3 = aero_detail::kInvFourPi * invS3;
				const float c5 = 3.f * aero_detail::kInvFourPi * invS5;
				uSwirl.x += ( mXrX - nd.dcx ) * c3 + dXrX * c5;
				uSwirl.y += ( mXrY - nd.dcy ) * c3 + dXrY * c5;
				uSwirl.z += ( mXrZ - nd.dcz ) * c3 + dXrZ * c5;
			} else if ( nd.left == 0xFFFFFFFFu ) {
				uSwirl += evalDirectRangeNeon( qPos, bhPx_.data(), bhPy_.data(), bhPz_.data(), bhSigma2_.data(),
											   bhAx_.data(), bhAy_.data(), bhAz_.data(), nd.begin, nd.end );
			} else if ( sp + 2u <= stack.size() ) {
				stack[sp++] = nd.right;
				stack[sp++] = nd.left;
			} else {
				uSwirl += evalDirectRangeNeon( qPos, bhPx_.data(), bhPy_.data(), bhPz_.data(), bhSigma2_.data(),
											   bhAx_.data(), bhAy_.data(), bhAz_.data(), nd.begin, nd.end );
			}
		}
		return uSwirl * cfg_.stylizeVortexGain;
	}

	// Internal combined vortex velocity dispatcher (auto-selects Barnes-Hut for N > bhAutoThreshold_).
	[[nodiscard]] AeroVec3 evaluateVortexVelocityCpu( AeroVec3 qPos ) const noexcept {
		if ( useBarnesHut_ && activeVortexCount_ > bhAutoThreshold_ ) {
			return evaluateVelocityBarnesHutCpu( qPos );
		}
		return evaluateVelocityDirectCpu( qPos );
	}

	// Bernoulli / Venturi dynamic pressure & low-pressure suction + shock overpressure query.
	[[nodiscard]] AeroDynamicPressureSample
	queryDynamicPressure( AeroVec3 qPos, float refFreestreamSpeedMps = -1.f ) const noexcept {
		const AeroVec3 uSwirl = evaluateVortexVelocityCpu( qPos );
		const AeroVec3 uCurl = aero_detail::bridsonCurlNoise(
			qPos, simTimeS_, cfg_.curlNoiseAmplitudeMps * cfg_.stylizeCurlTurbulenceScale,
			cfg_.curlNoiseFrequencyInvM, cfg_.curlNoiseTimeScale );
		float totalDpPa = 0.f;
		AeroVec3 uBlast{ 0.f, 0.f, 0.f };
		for ( const auto& sw : shockwaves_ ) {
			if ( sw.radiiAndActive.z <= 0.f ) {
				continue;
			}
			AeroVec3 sVel{}, rDir{};
			const float dp = aero_detail::evalFriedlanderShockwave(
				qPos, simTimeS_, sw, cfg_.airDensityKgM3, cfg_.stylizeShockwaveExaggeration, sVel, rDir );
			if ( dp != 0.f ) {
				totalDpPa += dp;
				uBlast += sVel;
			}
		}
		const AeroVec3 uTotal = ambientWindMps_ + uSwirl + uCurl + uBlast;
		const float u2 = simd_dot( uTotal, uTotal );
		const float uInf2 = ( refFreestreamSpeedMps >= 0.f ) ? ( refFreestreamSpeedMps * refFreestreamSpeedMps )
															 : simd_dot( ambientWindMps_, ambientWindMps_ );
		const float halfRho = 0.5f * cfg_.airDensityKgM3;

		// Local vorticity magnitude |curl(u_swirl + u_curl)| via compact 6-point finite difference.
		float vortMag = 0.f;
		if ( activeVortexCount_ > 0u || cfg_.curlNoiseAmplitudeMps > 0.f ) {
			const float eps = std::max( 0.02f, cfg_.minCoreRadiusM * 0.5f );
			const float inv2Eps = 0.5f / eps;
			auto sampleSwirlCurl = [&]( AeroVec3 pt ) noexcept {
				return evaluateVortexVelocityCpu( pt ) +
					   aero_detail::bridsonCurlNoise(
						   pt, simTimeS_, cfg_.curlNoiseAmplitudeMps * cfg_.stylizeCurlTurbulenceScale,
						   cfg_.curlNoiseFrequencyInvM, cfg_.curlNoiseTimeScale );
			};
			const AeroVec3 vxP = sampleSwirlCurl( qPos + AeroVec3{ eps, 0.f, 0.f } );
			const AeroVec3 vxM = sampleSwirlCurl( qPos - AeroVec3{ eps, 0.f, 0.f } );
			const AeroVec3 vyP = sampleSwirlCurl( qPos + AeroVec3{ 0.f, eps, 0.f } );
			const AeroVec3 vyM = sampleSwirlCurl( qPos - AeroVec3{ 0.f, eps, 0.f } );
			const AeroVec3 vzP = sampleSwirlCurl( qPos + AeroVec3{ 0.f, 0.f, eps } );
			const AeroVec3 vzM = sampleSwirlCurl( qPos - AeroVec3{ 0.f, 0.f, eps } );
			const AeroVec3 curl{
				( ( vyP.z - vyM.z ) - ( vzP.y - vzM.y ) ) * inv2Eps,
				( ( vzP.x - vzM.x ) - ( vxP.z - vxM.z ) ) * inv2Eps,
				( ( vxP.y - vxM.y ) - ( vyP.x - vyM.x ) ) * inv2Eps,
			};
			vortMag = simd_length( curl );
		}

		AeroDynamicPressureSample out{};
		out.velocityMps = uTotal;
		out.dynamicPressurePa = halfRho * u2;
		out.bernoulliSuctionPa = halfRho * ( uInf2 - u2 );
		out.shockOverpressurePa = totalDpPa;
		out.totalGaugePressurePa = out.bernoulliSuctionPa + totalDpPa;
		out.vorticityMagPerS = vortMag;
		return out;
	}

	// Exact Robins-Magnus / Kutta-Joukowski spinning-body aerodynamic lift force (Newtons):
	//   F_Magnus = 0.5 * rho * C_M * R * A * (omega_spin x (u_air - v_body))
	[[nodiscard]] AeroVec3 computeMagnusForce( AeroVec3 bodyPosM, AeroVec3 bodyVelMps, AeroVec3 spinOmegaRadS,
											   float bodyRadiusM, float crossSectionAreaM2,
											   float magnusCoeff = 1.f ) const noexcept {
		if ( !isFiniteVec3( bodyPosM ) || !isFiniteVec3( bodyVelMps ) || !isFiniteVec3( spinOmegaRadS ) ||
			 !( bodyRadiusM > 0.f ) || !( crossSectionAreaM2 > 0.f ) || !std::isfinite( magnusCoeff ) ) {
			return AeroVec3{ 0.f, 0.f, 0.f };
		}
		AeroQueryPoint q{};
		q.posAndAreaM2 = AeroVec4{ bodyPosM.x, bodyPosM.y, bodyPosM.z, crossSectionAreaM2 };
		const AeroSampleResult sr = evaluatePointCpu( q );
		const AeroVec3 localAirVel{ sr.airVelAndOverpressurePa.x, sr.airVelAndOverpressurePa.y,
									sr.airVelAndOverpressurePa.z };
		const AeroVec3 vRel = localAirVel - bodyVelMps;
		return simd_cross( spinOmegaRadS, vRel ) *
			   ( 0.5f * cfg_.airDensityKgM3 * magnusCoeff * bodyRadiusM * crossSectionAreaM2 );
	}

	// Opt-in PhysicalFieldBus::VelocityAndPressurePort publisher (0 overhead when detached!).
	bool attachToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		detachFromFieldBus();
		busHandle_ = bus.velocityPressure().registerProducer( &busSampleVelPressure, this );
		if ( busHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			boundBus_ = &bus;
			return true;
		}
		return false;
	}

	void detachFromFieldBus() noexcept {
		if ( boundBus_ != nullptr && busHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			boundBus_->velocityPressure().unregisterProducer( busHandle_ );
		}
		boundBus_ = nullptr;
		busHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	uint32_t emitPressureImpulsesToBus( engine::core::fields::PhysicalFieldBus& bus,
										std::span<const AeroVec3> probePositions,
										float minAbsPressurePa = 100.f ) const noexcept {
		uint32_t emitted = 0u;
		for ( const auto& pos : probePositions ) {
			const AeroDynamicPressureSample dp = queryDynamicPressure( pos );
			if ( std::fabs( dp.totalGaugePressurePa ) < minAbsPressurePa ) {
				continue;
			}
			const float speed = simd_length( dp.velocityMps );
			const AeroVec3 dir = ( speed > 1.e-4f ) ? ( dp.velocityMps / speed ) : AeroVec3{ 0.f, 0.f, 1.f };
			const bool isShock = std::fabs( dp.shockOverpressurePa ) >= std::fabs( dp.bernoulliSuctionPa );
			const uint32_t srcKind = isShock ? uint32_t( engine::core::fields::kPressureSourceBlastShock )
											 : uint32_t( engine::core::fields::kPressureSourceVenturiSuction );
			const uint32_t flags = ( dp.totalGaugePressurePa < 0.f )
									   ? uint32_t( engine::core::fields::kPressureFlagNegativeSuction )
									   : uint32_t( engine::core::fields::kPressureFlagNone );
			engine::core::fields::PressureImpulseEventGpu ev{};
			ev.worldX = pos.x;
			ev.worldY = pos.y;
			ev.worldZ = pos.z;
			ev.overpressurePa = dp.totalGaugePressurePa;
			ev.impulseDirX = dir.x;
			ev.impulseDirY = dir.y;
			ev.impulseDirZ = dir.z;
			ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta( srcKind, flags );
			if ( bus.velocityPressure().pushPressureImpulse( ev ) ) {
				++emitted;
			}
		}
		return emitted;
	}

	[[nodiscard]] AeroSampleResult evaluatePointCpu( const AeroQueryPoint& q ) const noexcept {
		const AeroVec3 qPos{ q.posAndAreaM2.x, q.posAndAreaM2.y, q.posAndAreaM2.z };
		const AeroVec3 uSwirl = evaluateVortexVelocityCpu( qPos );
		const AeroVec3 uCurl = aero_detail::bridsonCurlNoise(
			qPos, simTimeS_, cfg_.curlNoiseAmplitudeMps * cfg_.stylizeCurlTurbulenceScale,
			cfg_.curlNoiseFrequencyInvM, cfg_.curlNoiseTimeScale );

		float totalDpPa = 0.f;
		AeroVec3 uBlast{ 0.f, 0.f, 0.f };
		AeroVec3 blastForceN{ 0.f, 0.f, 0.f };
		const float area = std::max( 0.f, q.posAndAreaM2.w );
		for ( const auto& sw : shockwaves_ ) {
			if ( sw.radiiAndActive.z <= 0.f )
				continue;
			AeroVec3 sVel{}, rDir{};
			const float dp = aero_detail::evalFriedlanderShockwave(
				qPos, simTimeS_, sw, cfg_.airDensityKgM3, cfg_.stylizeShockwaveExaggeration, sVel, rDir );
			if ( dp != 0.f ) {
				totalDpPa += dp;
				uBlast += sVel;
				blastForceN += rDir * ( dp * area );
			}
		}

		const AeroVec3 totalAirVel = ambientWindMps_ + uSwirl + uCurl + uBlast;
		const AeroVec3 totalForce =
			aero_detail::computeAeroForces( q, totalAirVel, blastForceN, cfg_.airDensityKgM3 );

		AeroSampleResult out{};
		out.airVelAndOverpressurePa = AeroVec4{ totalAirVel.x, totalAirVel.y, totalAirVel.z, totalDpPa };
		out.totalForceNAndSwirl = AeroVec4{ totalForce.x, totalForce.y, totalForce.z, simd_length( uSwirl ) };
		return out;
	}

	// Build the acceleration structure before helpers start reading it.
	void evaluateBatchCpu( std::span<const AeroQueryPoint> queries, std::span<AeroSampleResult> results,
						   uint32_t requestedThreads = 0u ) const noexcept {
		const size_t n = std::min( queries.size(), results.size() );
		if ( n == 0u )
			return;
		if ( useBarnesHut_ && activeVortexCount_ > bhAutoThreshold_ ) {
			ensureBarnesHutBuilt();
		}
		::engine::jobs::parallelForGranted( n, cfg_.cpuQueryChunk, requestedThreads,
											[&]( size_t i ) { results[i] = evaluatePointCpu( queries[i] ); } );
	}

	// Evaluate each active vortex against the frozen field. Commit after the join.
	void stepCpu( float dtS, uint32_t requestedThreads = 0u ) noexcept {
		if ( !( dtS > 0.f ) || !std::isfinite( dtS ) )
			return;

		const float effNu = cfg_.airKinematicViscosityM2S + cfg_.eddyViscosityM2S;
		const float decay = std::exp( -cfg_.vortexDecayRatePerS * dtS );
		const float hiR = std::max( cfg_.minCoreRadiusM, cfg_.maxCoreRadiusM );
		const uint32_t nAct = activeVortexCount_;
		const bool useTree = useBarnesHut_ && ( nAct > bhAutoThreshold_ );
		if ( useTree ) {
			ensureBarnesHutBuilt();
		}
		const float thetaSq = bhOpeningTheta_ * bhOpeningTheta_;

		if ( nAct > 0u ) {
			::engine::jobs::parallelForGranted( nAct, cfg_.cpuStepChunk, requestedThreads, [&]( size_t a ) {
				const uint32_t slot = activeSlots_[a];
				AeroVortexParticle self = vortices_[slot];
				const float newAge = self.strengthAndAgeS.w + dtS;
				if ( newAge >= self.velAndLifetimeS.w ) {
					scratchVortices_[a] = AeroVortexParticle{};
					return;
				}

				const AeroVec3 selfPos{ soaPx_[a], soaPy_[a], soaPz_[a] };
				const AeroVec3 selfAlpha{ soaAx_[a], soaAy_[a], soaAz_[a] };
				AeroVec3 inducedVel{ 0.f, 0.f, 0.f };
				AeroVec3 stretchRate{ 0.f, 0.f, 0.f };

				if ( useTree && bhNodeCount_ > 0u ) {
					std::array<uint32_t, 64u> stack{};
					uint32_t sp = 0u;
					stack[sp++] = 0u;
					while ( sp > 0u ) {
						const AeroBarnesHutNode& nd = bhNodes_[stack[--sp]];
						if ( nd.left == 0xFFFFFFFFu ) {
							for ( uint32_t j = nd.begin; j < nd.end; ++j ) {
								if ( bhOrderA_[j] == uint32_t( a ) ) {
									continue;
								}
								const AeroVec3 otherPos{ bhPx_[j], bhPy_[j], bhPz_[j] };
								const AeroVec3 otherAlpha{ bhAx_[j], bhAy_[j], bhAz_[j] };
								const float sig = bhSigma_[j];
								const AeroVec3 r = selfPos - otherPos;
								inducedVel +=
									aero_detail::biotSavartVelocity( selfPos, otherPos, otherAlpha, sig );
								stretchRate += aero_detail::biotSavartStretch( r, selfAlpha, otherAlpha, sig );
							}
							continue;
						}
						const float rx = selfPos.x - nd.cx;
						const float ry = selfPos.y - nd.cy;
						const float rz = selfPos.z - nd.cz;
						const float r2 = rx * rx + ry * ry + rz * rz;
						if ( nd.radiusSq < thetaSq * r2 ) {
							const float s2 = r2 + nd.meanSigma2;
							const float invS = 1.f / std::sqrt( std::max( 1.e-20f, s2 ) );
							const float invS2 = invS * invS;
							const float invS3 = invS * invS2;
							const float invS5 = invS3 * invS2;
							const AeroVec3 r{ rx, ry, rz };
							const AeroVec3 m0{ nd.m0x, nd.m0y, nd.m0z };

							const float vdx = rx * nd.qxx + ry * nd.qyx + rz * nd.qzx;
							const float vdy = rx * nd.qxy + ry * nd.qyy + rz * nd.qzy;
							const float vdz = rx * nd.qxz + ry * nd.qyz + rz * nd.qzz;
							const AeroVec3 mXr = simd_cross( m0, r );
							const AeroVec3 dXr = simd_cross( AeroVec3{ vdx, vdy, vdz }, r );
							const AeroVec3 dc{ nd.dcx, nd.dcy, nd.dcz };
							inducedVel += ( mXr - dc ) * ( aero_detail::kInvFourPi * invS3 ) +
										  dXr * ( 3.f * aero_detail::kInvFourPi * invS5 );

							const AeroVec3 t1 = simd_cross( m0, selfAlpha ) * invS3;
							const AeroVec3 t2 = mXr * ( 3.f * simd_dot( selfAlpha, r ) * invS5 );
							stretchRate += ( t1 - t2 ) * aero_detail::kInvFourPi;
						} else if ( sp + 2u <= stack.size() ) {
							stack[sp++] = nd.right;
							stack[sp++] = nd.left;
						} else {
							for ( uint32_t j = nd.begin; j < nd.end; ++j ) {
								if ( bhOrderA_[j] == uint32_t( a ) ) {
									continue;
								}
								const AeroVec3 otherPos{ bhPx_[j], bhPy_[j], bhPz_[j] };
								const AeroVec3 otherAlpha{ bhAx_[j], bhAy_[j], bhAz_[j] };
								const float sig = bhSigma_[j];
								const AeroVec3 r = selfPos - otherPos;
								inducedVel +=
									aero_detail::biotSavartVelocity( selfPos, otherPos, otherAlpha, sig );
								stretchRate += aero_detail::biotSavartStretch( r, selfAlpha, otherAlpha, sig );
							}
						}
					}
				} else {
					for ( uint32_t b = 0u; b < nAct; ++b ) {
						if ( b == a )
							continue;
						const AeroVec3 otherPos{ soaPx_[b], soaPy_[b], soaPz_[b] };
						const AeroVec3 otherAlpha{ soaAx_[b], soaAy_[b], soaAz_[b] };
						const float sigma = soaSigma_[b];
						const AeroVec3 r = selfPos - otherPos;
						inducedVel += aero_detail::biotSavartVelocity( selfPos, otherPos, otherAlpha, sigma );
						stretchRate += aero_detail::biotSavartStretch( r, selfAlpha, otherAlpha, sigma );
					}
				}

				inducedVel *= cfg_.stylizeVortexGain;
				stretchRate *= cfg_.stylizeVortexGain;

				const AeroVec3 uCurl = aero_detail::bridsonCurlNoise(
					selfPos, simTimeS_, cfg_.curlNoiseAmplitudeMps * cfg_.stylizeCurlTurbulenceScale,
					cfg_.curlNoiseFrequencyInvM, cfg_.curlNoiseTimeScale );
				const AeroVec3 vel = ambientWindMps_ + inducedVel + uCurl;

				const float sigma = soaSigma_[a];
				const float newSigma = std::min( hiR, std::sqrt( sigma * sigma + 4.f * effNu * dtS ) );
				AeroVec3 newAlpha = ( selfAlpha + stretchRate * ( cfg_.vortexStretchingScale * dtS ) ) * decay;
				const float oldMag = std::max( 1.e-5f, simd_length( selfAlpha ) );
				const float newMag = simd_length( newAlpha );
				if ( newMag > oldMag * 1.5f )
					newAlpha *= ( oldMag * 1.5f / newMag );

				const AeroVec3 newPos = selfPos + vel * dtS;
				self.posAndCoreRadiusM = AeroVec4{ newPos.x, newPos.y, newPos.z, newSigma };
				self.strengthAndAgeS = AeroVec4{ newAlpha.x, newAlpha.y, newAlpha.z, newAge };
				self.velAndLifetimeS = AeroVec4{ vel.x, vel.y, vel.z, self.velAndLifetimeS.w };
				scratchVortices_[a] = self;
			} );

			for ( uint32_t a = 0u; a < nAct; ++a )
				vortices_[activeSlots_[a]] = scratchVortices_[a];
			rebuildNeonSoa();
		}

		simTimeS_ += dtS;

		// Expire finished shockwaves cleanly.
		for ( auto& sw : shockwaves_ ) {
			if ( sw.radiiAndActive.z <= 0.f )
				continue;
			const float maxElapsed = sw.radiiAndActive.y / std::max( 10.f, sw.peakPressureAndTiming.w ) +
									 12.f * sw.peakPressureAndTiming.y;
			if ( ( simTimeS_ - sw.originAndBirthTimeS.w ) > maxElapsed )
				sw.radiiAndActive.z = 0.f;
		}
	}

	[[nodiscard]] std::span<const AeroVortexParticle> vortices() const noexcept { return vortices_; }
	[[nodiscard]] std::span<const AeroShockwave> shockwaves() const noexcept { return shockwaves_; }
	[[nodiscard]] uint32_t activeVortexCount() const noexcept { return activeVortexCount_; }

	[[nodiscard]] AeroMemoryFootprint memoryFootprint() const noexcept {
		AeroMemoryFootprint m{};
		m.vortexBufferBytes = vortices_.size() * sizeof( AeroVortexParticle );
		m.shockwaveBufferBytes = shockwaves_.size() * sizeof( AeroShockwave );
		m.neonSoaCacheBytes = soaPx_.size() * ( 8u * sizeof( float ) + sizeof( uint32_t ) + sizeof( int32_t ) );
		m.barnesHutTreeBytes = bhNodes_.size() * sizeof( AeroBarnesHutNode ) +
							   bhMortonA_.size() * ( 4u * sizeof( uint32_t ) + 8u * sizeof( float ) );
		// GPU needs double-buffered vortex pool for ping-pong step + shockwaves + params.
		m.totalGpuBytes = 2u * m.vortexBufferBytes + m.shockwaveBufferBytes + sizeof( AeroFieldParams );
		m.totalCpuBytes =
			2u * m.vortexBufferBytes + m.shockwaveBufferBytes + m.neonSoaCacheBytes + m.barnesHutTreeBytes;
		return m;
	}
};

} // namespace engine::physics::frontier
