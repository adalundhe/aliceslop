#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_MODAL_VIBRO_ACOUSTICS_H
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_MODAL_VIBRO_ACOUSTICS_H

// ============================================================================
// ModalVibroAcoustics.h — Shared CPU (C++20) <-> Metal 3.1 ABI & Exact IIR
// Complex-Phasor Modal Oscillator Math.
//
// Features:
//   - Up to 64 modes per body (eigenfrequency omega_k, Rayleigh damping zeta_k,
//     effective mass m_k, stiffness K_k = m_k * omega_k^2, 3D spatial mode shape)
//   - Strike-position sensitivity via analytical 3D mode-shape evaluation phi_k(x)
//   - Exact impulse-invariant complex-phasor IIR oscillator q_k(t) driven by
//     external acoustic pressure waves (sympathetic resonance & shatter!)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_MODAL_CONST static constant constexpr
#define ORRA_MODAL_THREAD thread
#define ORRA_MODAL_DEVICE device
#define ORRA_MODAL_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_MODAL_CONST inline constexpr
#define ORRA_MODAL_THREAD
#define ORRA_MODAL_DEVICE
#ifdef __clang__
#define ORRA_MODAL_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_MODAL_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

ORRA_MODAL_CONST uint32_t kModalMaxModesPerBody = 64u;
ORRA_MODAL_CONST float kModalPi = 3.14159265358979323846f;
ORRA_MODAL_CONST float kModalTwoPi = 6.28318530717958647692f;
ORRA_MODAL_CONST float kModalRefPressurePa = 2.0e-5f; // 0 dB SPL reference = 20 uPa

enum ModalMaterialPreset : uint32_t {
	ModalPresetTemperedSteelBlade = 0u,
	ModalPresetCastBronzeBell = 1u,
	ModalPresetPlateArmor = 2u,
	ModalPresetTemperedGlassPane = 3u,
	ModalPresetTimberPlank = 4u,
	ModalPresetTautAcousticString = 5u,
};

enum ModalShapeKind : uint32_t {
	ModalShapeString1D = 0u,        // sin(nx * pi * u)
	ModalShapePlate2D = 1u,         // sin(nx * pi * u) * sin(ny * pi * v)
	ModalShapeBeamCantilever = 2u,  // sin((nx - 0.5) * pi * u)
	ModalShapeCylindricalBell = 3u, // sin(ny * pi * v) * cos(nx * 2*pi * u)
	ModalShapeBox3D = 4u,           // sin(nx * pi * u) * sin(ny * pi * v) * sin(nz * pi * w)
	ModalShapeDirectTable = 5u,     // Generalized FEM eigenvector table (spatialGainScale)
};

enum ModalBodyFlags : uint32_t {
	ModalBodyFlagNone = 0u,
	ModalBodyFlagShatterEnabled = 1u << 0u,
	ModalBodyFlagPressureCoupled = 1u << 1u,
};

// 64-byte per-mode physical & precomputed IIR complex-phasor parameters.
struct alignas( 16 ) ModalModeGpu {
	float omegaRadS;              // Undamped eigenfrequency omega_k (rad/s)
	float omegaDampedRadS;        // Damped frequency omega_{d,k} = omega_k * sqrt(1 - zeta_k^2)
	float dampingRatio;           // Rayleigh damping ratio zeta_k in (0, 0.99)
	float decaySigmaPerS;         // Exponential decay rate sigma_k = zeta_k * omega_k (1/s)
	float effectiveMassKg;        // Effective modal mass m_k (kg)
	float stiffnessNPerM;         // Modal stiffness K_k = m_k * omega_k^2 (N/m)
	float poleCos;                // r_k * cos(omega_{d,k} * dt)
	float poleSin;                // r_k * sin(omega_{d,k} * dt)
	float forceToImScale;         // (A_eff_k * dt) / (m_k * omega_{d,k}) [m / Pa]
	float radiationGain;          // Acoustic surface-velocity radiation gain
	float spatialGainScale;       // Mode-shape normalization / direct gain
	float acousticCouplingAreaM2; // Effective acoustic pressure reception area A_eff_k (m^2)
	uint32_t shapeKind;           // ModalShapeKind
	uint32_t modeNx;              // Spatial wave index nx (>= 1)
	uint32_t modeNy;              // Spatial wave index ny (>= 1)
	uint32_t modeNz;              // Spatial wave index nz (>= 1)
};
static_assert( sizeof( ModalModeGpu ) == 64u, "ModalModeGpu ABI must be 64 bytes" );
static_assert( alignof( ModalModeGpu ) == 16u, "ModalModeGpu ABI must be 16-byte aligned" );

// 16-byte per-mode complex phasor oscillator state.
struct alignas( 16 ) ModalOscillatorStateGpu {
	float qRe;         // Physical modal displacement q_k(t) (m)
	float qIm;         // Quadrature state: qDot_k = -sigma_k * qRe - omega_d * qIm
	float peakEnergyJ; // Peak elastic strain energy reached by this mode (J)
	float active;      // 1.0f if active, 0.0f if inactive
};
static_assert( sizeof( ModalOscillatorStateGpu ) == 16u, "ModalOscillatorStateGpu ABI must be 16 bytes" );
static_assert( alignof( ModalOscillatorStateGpu ) == 16u, "ModalOscillatorStateGpu ABI must be 16-byte aligned" );

// 48-byte per-body modal bank descriptor.
struct alignas( 16 ) ModalBodyDescGpu {
	uint32_t modeOffset;         // Starting slot in global mode/state buffer
	uint32_t modeCount;          // Active modes for this body (<= 64)
	uint32_t presetId;           // ModalMaterialPreset
	uint32_t flags;              // ModalBodyFlags bitmask
	float fractureStrainEnergyJ; // Total modal strain energy fracture threshold (J)
	float surfaceAreaM2;         // Exposed surface area (m^2)
	float masterGain;            // Audio output gain
	float pressureGain;          // Incident acoustic wave coupling multiplier
	float rayleighAlpha;         // Mass-proportional Rayleigh damping alpha_R (1/s)
	float rayleighBeta;          // Stiffness-proportional Rayleigh damping beta_R (s)
	float pad0;
	float pad1;
};
static_assert( sizeof( ModalBodyDescGpu ) == 48u, "ModalBodyDescGpu ABI must be 48 bytes" );
static_assert( alignof( ModalBodyDescGpu ) == 16u, "ModalBodyDescGpu ABI must be 16-byte aligned" );

// 32-byte per-body live resonance & acoustic shatter status.
struct alignas( 16 ) ModalBodyStatusGpu {
	float currentStrainEnergyJ;     // Total modal strain energy at end of last block (J)
	float peakStrainEnergyJ;        // Running peak total modal strain energy (J)
	float rmsAudioAmplitude;        // RMS output audio of last synthesized block
	float peakAudioAmplitude;       // Peak |audio| of last synthesized block
	uint32_t shatterTriggered;      // 0 = intact, 1 = fractured/shattered
	uint32_t shatterSampleIndex;    // Global sample index of first shatter trigger
	uint32_t dominantModeIndex;     // Local mode index with largest peak energy in block
	uint32_t totalSamplesProcessed; // Cumulative samples integrated
};
static_assert( sizeof( ModalBodyStatusGpu ) == 32u, "ModalBodyStatusGpu ABI must be 32 bytes" );
static_assert( alignof( ModalBodyStatusGpu ) == 16u, "ModalBodyStatusGpu ABI must be 16-byte aligned" );

// 32-byte dispatch uniforms for Metal 3.1 compute passes.
struct alignas( 16 ) ModalDispatchParamsGpu {
	uint32_t bodyCount;
	uint32_t totalModeCount;
	uint32_t blockSamples;
	uint32_t maxModesPerBody;
	uint32_t sampleBaseIndex;
	float sampleRateHz;
	float invSampleRateS;
	uint32_t usePerBodyPressure;
};
static_assert( sizeof( ModalDispatchParamsGpu ) == 32u, "ModalDispatchParamsGpu ABI must be 32 bytes" );
static_assert( alignof( ModalDispatchParamsGpu ) == 16u, "ModalDispatchParamsGpu ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ModalModeGpu>, "ModalModeGpu must be POD" );
static_assert( std::is_trivially_copyable_v<ModalOscillatorStateGpu>, "ModalOscillatorStateGpu must be POD" );
static_assert( std::is_trivially_copyable_v<ModalBodyDescGpu>, "ModalBodyDescGpu must be POD" );
static_assert( std::is_trivially_copyable_v<ModalBodyStatusGpu>, "ModalBodyStatusGpu must be POD" );
static_assert( std::is_trivially_copyable_v<ModalDispatchParamsGpu>, "ModalDispatchParamsGpu must be POD" );
#endif

namespace modal_detail {

inline float mAbs( float x ) {
	ORRA_MODAL_NO_FP_CONTRACT
	return x < 0.0f ? -x : x;
}

inline float mMax( float a, float b ) {
	ORRA_MODAL_NO_FP_CONTRACT
	return a > b ? a : b;
}

inline float mClamp( float x, float lo, float hi ) {
	ORRA_MODAL_NO_FP_CONTRACT
	return x < lo ? lo : ( x > hi ? hi : x );
}

inline float mSqrt( float x ) {
	ORRA_MODAL_NO_FP_CONTRACT
	const float cx = mMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float mSin( float x ) {
	ORRA_MODAL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

inline float mCos( float x ) {
	ORRA_MODAL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

inline float mDiv( float a, float b ) {
	ORRA_MODAL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

// ---------------------------------------------------------------------------
// Evaluate analytical 3D spatial mode shape phi_k(u, v, w) on [0, 1]^3.
// Striking on a nodal line returns ~0; striking an antinode returns +/-1.
// ---------------------------------------------------------------------------
inline float evaluateModeShape3D( ModalModeGpu mode, float u, float v, float w ) {
	ORRA_MODAL_NO_FP_CONTRACT
	const float cu = mClamp( u, 0.0f, 1.0f );
	const float cv = mClamp( v, 0.0f, 1.0f );
	const float cw = mClamp( w, 0.0f, 1.0f );
	const float nx = static_cast<float>( mode.modeNx );
	const float ny = static_cast<float>( mode.modeNy );
	const float nz = static_cast<float>( mode.modeNz );

	float phi = 1.0f;
	if ( mode.shapeKind == ModalShapeString1D ) {
		phi = mSin( nx * kModalPi * cu );
	} else if ( mode.shapeKind == ModalShapePlate2D ) {
		phi = mSin( nx * kModalPi * cu ) * mSin( ny * kModalPi * cv );
	} else if ( mode.shapeKind == ModalShapeBeamCantilever ) {
		phi = mSin( ( nx - 0.5f ) * kModalPi * cu );
	} else if ( mode.shapeKind == ModalShapeCylindricalBell ) {
		phi = mSin( ny * kModalPi * cv ) * mCos( nx * kModalTwoPi * cu );
	} else if ( mode.shapeKind == ModalShapeBox3D ) {
		phi = mSin( nx * kModalPi * cu ) * mSin( ny * kModalPi * cv ) * mSin( nz * kModalPi * cw );
	} else {
		phi = 1.0f;
	}
	return phi * mode.spatialGainScale;
}

// ---------------------------------------------------------------------------
// Pass 1 Shared Kernel: Advance one complex-phasor modal oscillator across
// `blockSamples` samples driven by incoming acoustic pressure wave (Pa).
// Exact bit-compatible arithmetic across CPU and Metal 3.1 GPU!
// ---------------------------------------------------------------------------
inline void modalAdvanceSingleModeBlock( uint32_t bodyIdx, uint32_t localModeIdx, ModalDispatchParamsGpu p,
										 ORRA_MODAL_DEVICE const ModalBodyDescGpu* bodies,
										 ORRA_MODAL_DEVICE const ModalModeGpu* modes,
										 ORRA_MODAL_DEVICE ModalOscillatorStateGpu* states,
										 ORRA_MODAL_DEVICE const float* pressureWavePa,
										 ORRA_MODAL_DEVICE float* outModeAudioScratch,
										 ORRA_MODAL_DEVICE float* outModeEnergyScratch ) {
	ORRA_MODAL_NO_FP_CONTRACT
	if ( bodyIdx >= p.bodyCount ) {
		return;
	}
	const ModalBodyDescGpu body = bodies[bodyIdx];
	if ( localModeIdx >= body.modeCount ) {
		return;
	}
	const uint32_t flatMode = body.modeOffset + localModeIdx;
	const ModalModeGpu mode = modes[flatMode];
	ModalOscillatorStateGpu st = states[flatMode];

	const uint32_t scratchBase = flatMode * p.blockSamples;
	if ( st.active <= 0.0f ) {
		for ( uint32_t s = 0u; s < p.blockSamples; ++s ) {
			outModeAudioScratch[scratchBase + s] = 0.0f;
			outModeEnergyScratch[scratchBase + s] = 0.0f;
		}
		return;
	}

	const bool coupled = ( body.flags & ModalBodyFlagPressureCoupled ) != 0u;
	const float effPressureGain = coupled ? body.pressureGain : 0.0f;
	const uint32_t pBase = ( p.usePerBodyPressure != 0u ) ? ( bodyIdx * p.blockSamples ) : 0u;

	float qRe = st.qRe;
	float qIm = st.qIm;
	float peakE = st.peakEnergyJ;
	const float halfK = 0.5f * mode.stiffnessNPerM;
	const float forceScale = mode.forceToImScale * effPressureGain;

	for ( uint32_t s = 0u; s < p.blockSamples; ++s ) {
		const float pPa = pressureWavePa[pBase + s];
		const float nextRe = mode.poleCos * qRe - mode.poleSin * qIm;
		const float nextIm = mode.poleSin * qRe + mode.poleCos * qIm - forceScale * pPa;
		qRe = nextRe;
		qIm = nextIm;

		const float qDot = -mode.decaySigmaPerS * qRe - mode.omegaDampedRadS * qIm;
		const float audioSample = mode.radiationGain * qDot;
		const float strainE = halfK * ( qRe * qRe );
		if ( strainE > peakE ) {
			peakE = strainE;
		}
		outModeAudioScratch[scratchBase + s] = audioSample;
		outModeEnergyScratch[scratchBase + s] = strainE;
	}

	st.qRe = qRe;
	st.qIm = qIm;
	st.peakEnergyJ = peakE;
	states[flatMode] = st;
}

// ---------------------------------------------------------------------------
// Pass 2 Shared Kernel: Deterministic ascending-order modal mix + total strain
// energy + acoustic shatter threshold detection for one body across a block.
// ---------------------------------------------------------------------------
inline void modalReduceSingleBodyBlock( uint32_t bodyIdx, ModalDispatchParamsGpu p,
										ORRA_MODAL_DEVICE const ModalBodyDescGpu* bodies,
										ORRA_MODAL_DEVICE const ModalOscillatorStateGpu* states,
										ORRA_MODAL_DEVICE const float* modeAudioScratch,
										ORRA_MODAL_DEVICE const float* modeEnergyScratch,
										ORRA_MODAL_DEVICE float* outBodyAudio,
										ORRA_MODAL_DEVICE float* outBodyEnergy,
										ORRA_MODAL_DEVICE ModalBodyStatusGpu* statuses ) {
	ORRA_MODAL_NO_FP_CONTRACT
	if ( bodyIdx >= p.bodyCount ) {
		return;
	}
	const ModalBodyDescGpu body = bodies[bodyIdx];
	ModalBodyStatusGpu status = statuses[bodyIdx];
	const bool shatterEnabled = ( body.flags & ModalBodyFlagShatterEnabled ) != 0u;

	const uint32_t outBase = bodyIdx * p.blockSamples;
	float sumSqAudio = 0.0f;
	float peakAbsAudio = 0.0f;
	float lastEnergy = 0.0f;

	for ( uint32_t s = 0u; s < p.blockSamples; ++s ) {
		float audioSum = 0.0f;
		float energySum = 0.0f;
		for ( uint32_t k = 0u; k < body.modeCount; ++k ) {
			const uint32_t idx = ( body.modeOffset + k ) * p.blockSamples + s;
			audioSum += modeAudioScratch[idx];
			energySum += modeEnergyScratch[idx];
		}
		const float finalAudio = audioSum * body.masterGain;
		outBodyAudio[outBase + s] = finalAudio;
		outBodyEnergy[outBase + s] = energySum;

		const float absA = mAbs( finalAudio );
		if ( absA > peakAbsAudio ) {
			peakAbsAudio = absA;
		}
		sumSqAudio += finalAudio * finalAudio;
		lastEnergy = energySum;

		if ( energySum > status.peakStrainEnergyJ ) {
			status.peakStrainEnergyJ = energySum;
		}
		if ( shatterEnabled && status.shatterTriggered == 0u && energySum >= body.fractureStrainEnergyJ ) {
			status.shatterTriggered = 1u;
			status.shatterSampleIndex = p.sampleBaseIndex + s;
		}
	}

	uint32_t domIdx = 0u;
	float domEnergy = -1.0f;
	for ( uint32_t k = 0u; k < body.modeCount; ++k ) {
		const float me = states[body.modeOffset + k].peakEnergyJ;
		if ( me > domEnergy ) {
			domEnergy = me;
			domIdx = k;
		}
	}

	status.currentStrainEnergyJ = lastEnergy;
	status.rmsAudioAmplitude =
		( p.blockSamples > 0u ) ? mSqrt( mDiv( sumSqAudio, static_cast<float>( p.blockSamples ) ) ) : 0.0f;
	status.peakAudioAmplitude = peakAbsAudio;
	status.dominantModeIndex = domIdx;
	status.totalSamplesProcessed += p.blockSamples;
	statuses[bodyIdx] = status;
}

} // namespace modal_detail
} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_MODAL_CONST
#undef ORRA_MODAL_THREAD
#undef ORRA_MODAL_DEVICE
#undef ORRA_MODAL_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_MODAL_VIBRO_ACOUSTICS_H
