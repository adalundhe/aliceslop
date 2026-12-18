#pragma once

#include "Engine/Camera/CameraOptics.h"
#include <stdexcept>
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <string>
#include <string_view>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ResidentPrograms.hpp"
#endif

namespace engine::camera {

// ============================================================================
// Composable Matte-Box Optical Filter Stack (Inline <= 8 Filters, 0 Allocs)
// & Photochemical Film Stock / Digital Cinema Sensor Emulation
// ============================================================================

inline constexpr uint32_t kMaxOpticalFilters = 8u;

enum class FilterKind : uint8_t {
	None = 0,
	NeutralDensity = 1,		// Uniform ND 0.3 .. 3.0 / Variable ND
	GraduatedND = 2,		// Horizon GND with roll tilt & feather
	Polarizer = 3,			// Linear / Circular Polarizer (Malus + Fresnel Brewster + Rayleigh sky)
	DiffusionGlass = 4,		// Black Pro-Mist 1/8..1, Glimmerglass, Hollywood Blackmagic
	ColorConversionGel = 5, // 85B, 80A, 81EF, FL-D, CC Magenta/Green spectral matrix
	InfraredUvPass = 6,		// 720 nm / 850 nm Wood-Effect IR & 365 nm UV-pass
	StreakStarburst = 7,	// Anamorphic streak & N-point diffraction starburst
	SplitDiopter = 8,		// Dual simultaneous near + far focal planes with soft optical seam
};

enum class DiffusionPreset : uint8_t {
	BlackProMist_1_8 = 0,
	BlackProMist_1_4 = 1,
	BlackProMist_1_2 = 2,
	BlackProMist_1 = 3,
	Glimmerglass = 4,
	HollywoodBlackmagic = 5,
};

enum class ColorGelPreset : uint8_t {
	Wratten85B = 0,		 // Daylight 5500K -> Tungsten 3200K warm amber (+131 mired)
	Wratten80A = 1,		 // Tungsten 3200K -> Daylight 5500K cool blue (-131 mired)
	Wratten81EF = 2,	 // Subtle golden skin warming (+52 mired)
	FluorescentFL_D = 3, // Absorbs green mercury-vapor fluorescent spike
	CC_MagentaGreen = 4, // Arbitrary color-compensating green/magenta axis
	CustomTint = 5,		 // Explicit RGB spectral transmission gains
};

enum class IrUvPreset : uint8_t {
	IR_720nm_Wood = 0,
	IR_850nm_Mono = 1,
	UV_Pass_365nm = 2,
};

enum class StreakPreset : uint8_t {
	AnamorphicBlue = 0,
	AnamorphicAmber = 1,
	AnamorphicNeutral = 2,
	Starburst4Pt = 3,
	Starburst6Pt = 4,
	Starburst8Pt = 5,
};

enum class FilmStockId : uint8_t {
	KodakVision3_500T = 0,	// 5219 Tungsten cinema negative
	KodakVision3_250D = 1,	// 5207 Daylight cinema negative
	KodakDoubleX_5222 = 2,	// Classic panchromatic B&W cinema negative
	FujiEterna_500T = 3,	// 8573 Pastel greens, soft skin highlight rolloff
	Kodachrome_64 = 4,		// Iconic high-contrast reversal slide film
	Technicolor_3Strip = 5, // 3-strip dye-transfer crimson/teal/gold look
	ArriLogC4 = 6,			// ARRI Alexa 35 LogC4 digital cinema sensor
	RedIPP2 = 7,			// RED IPP2 smooth highlight rolloff
	NeutralLinear = 8,		// Neutral linear digital sensor passthrough
};

// ============================================================================
// Single Matte-Box Filter Slot (32 bytes POD, zero heap allocations)
// ============================================================================
struct OpticalFilterSlot {
	FilterKind kind = FilterKind::None;
	uint8_t subtype = 0u;
	uint8_t enabled = 1u;
	uint8_t flags = 0u;
	float p0 = 0.0f;
	float p1 = 0.0f;
	float p2 = 0.0f;
	float p3 = 0.0f;
	float p4 = 0.0f;
	float p5 = 0.0f;
	float p6 = 0.0f;

	[[nodiscard]] static OpticalFilterSlot makeNeutralDensity( float opticalDensity ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::NeutralDensity;
		s.p0 = std::clamp( opticalDensity, 0.0f, 5.0f );
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeGraduatedNd( float opticalDensity, float horizonElevation = 0.0f,
															float rollRad = 0.0f,
															float featherWidth = 0.18f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::GraduatedND;
		s.p0 = std::clamp( opticalDensity, 0.0f, 3.0f );
		s.p1 = std::clamp( horizonElevation, -1.0f, 1.0f );
		s.p2 = rollRad;
		s.p3 = std::clamp( featherWidth, 0.01f, 1.0f );
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makePolarizer( float rotationAngleRad, float efficiency = 0.94f,
														  float skyPolarizationStrength = 0.65f,
														  float surfaceGlareStrength = 0.90f,
														  float surfaceIor = 1.333f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::Polarizer;
		s.p0 = rotationAngleRad;
		s.p1 = std::clamp( efficiency, 0.0f, 1.0f );
		s.p2 = std::clamp( skyPolarizationStrength, 0.0f, 1.0f );
		s.p3 = std::clamp( surfaceGlareStrength, 0.0f, 1.0f );
		s.p4 = std::clamp( surfaceIor, 1.05f, 2.5f );
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeDiffusion( DiffusionPreset preset,
														  float strengthScale = 1.0f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::DiffusionGlass;
		s.subtype = static_cast<uint8_t>( preset );
		const float k = std::clamp( strengthScale, 0.0f, 2.0f );
		switch ( preset ) {
			case DiffusionPreset::BlackProMist_1_8:
				s.p0 = 0.14f * k; // strength
				s.p1 = 0.85f;	  // threshold
				s.p2 = 0.0f;	  // shadow lift (BPM preserves blacks!)
				s.p3 = 0.60f;	  // radius scale
				break;
			case DiffusionPreset::BlackProMist_1_4:
				s.p0 = 0.28f * k;
				s.p1 = 0.75f;
				s.p2 = 0.0f;
				s.p3 = 0.80f;
				break;
			case DiffusionPreset::BlackProMist_1_2:
				s.p0 = 0.48f * k;
				s.p1 = 0.65f;
				s.p2 = 0.0f;
				s.p3 = 1.00f;
				break;
			case DiffusionPreset::BlackProMist_1:
				s.p0 = 0.72f * k;
				s.p1 = 0.55f;
				s.p2 = 0.02f;
				s.p3 = 1.25f;
				break;
			case DiffusionPreset::Glimmerglass:
				s.p0 = 0.36f * k;
				s.p1 = 0.60f;
				s.p2 = 0.25f * k; // subtle shadow glow lift
				s.p3 = 0.90f;
				break;
			case DiffusionPreset::HollywoodBlackmagic:
				s.p0 = 0.42f * k;
				s.p1 = 0.70f;
				s.p2 = 0.08f * k;
				s.p3 = 1.10f;
				break;
		}
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeColorGel( ColorGelPreset preset, float strength = 1.0f,
														 float ccMagentaGreen = 0.0f,
														 bool applyFilterFactorLoss = false ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::ColorConversionGel;
		s.subtype = static_cast<uint8_t>( preset );
		s.flags = applyFilterFactorLoss ? 1u : 0u;
		s.p0 = std::clamp( strength, 0.0f, 1.0f );
		s.p1 = std::clamp( ccMagentaGreen, -1.0f, 1.0f ); // >0 magenta, <0 green
		s.p2 = 1.0f;
		s.p3 = 1.0f;
		s.p4 = 1.0f;
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeCustomColorGel( simd_float3 rgbTransmission,
															   float strength = 1.0f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::ColorConversionGel;
		s.subtype = static_cast<uint8_t>( ColorGelPreset::CustomTint );
		s.p0 = std::clamp( strength, 0.0f, 1.0f );
		s.p2 = std::max( rgbTransmission.x, 0.0f );
		s.p3 = std::max( rgbTransmission.y, 0.0f );
		s.p4 = std::max( rgbTransmission.z, 0.0f );
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeInfraredUv( IrUvPreset preset, float mixStrength = 1.0f,
														   float woodEffectGain = 1.65f,
														   float skyDarkening = 0.85f,
														   float falseColorShift = 0.5f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::InfraredUvPass;
		s.subtype = static_cast<uint8_t>( preset );
		s.p0 = std::clamp( mixStrength, 0.0f, 1.0f );
		s.p1 = std::clamp( woodEffectGain, 0.0f, 4.0f );
		s.p2 = std::clamp( skyDarkening, 0.0f, 1.5f );
		s.p3 = std::clamp( falseColorShift, -1.0f, 1.0f );
		return s;
	}

	[[nodiscard]] static OpticalFilterSlot makeStreakOrStarburst( StreakPreset preset, float intensity = 0.45f,
																  float angleRad = 0.0f,
																  float streakLength = 3.5f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::StreakStarburst;
		s.subtype = static_cast<uint8_t>( preset );
		s.p0 = std::clamp( intensity, 0.0f, 4.0f );
		s.p1 = angleRad;
		s.p2 = std::clamp( streakLength, 0.5f, 12.0f );
		switch ( preset ) {
			case StreakPreset::AnamorphicBlue:
				s.p3 = 0.32f;
				s.p4 = 0.68f;
				s.p5 = 1.00f;
				s.p6 = 0.0f;
				break;
			case StreakPreset::AnamorphicAmber:
				s.p3 = 1.00f;
				s.p4 = 0.62f;
				s.p5 = 0.22f;
				s.p6 = 0.0f;
				break;
			case StreakPreset::AnamorphicNeutral:
				s.p3 = 1.00f;
				s.p4 = 0.98f;
				s.p5 = 0.95f;
				s.p6 = 0.0f;
				break;
			case StreakPreset::Starburst4Pt:
				s.p3 = 1.0f;
				s.p4 = 0.98f;
				s.p5 = 0.92f;
				s.p6 = 4.0f;
				break;
			case StreakPreset::Starburst6Pt:
				s.p3 = 1.0f;
				s.p4 = 0.98f;
				s.p5 = 0.92f;
				s.p6 = 6.0f;
				break;
			case StreakPreset::Starburst8Pt:
				s.p3 = 1.0f;
				s.p4 = 0.98f;
				s.p5 = 0.92f;
				s.p6 = 8.0f;
				break;
		}
		return s;
	}

	// Real Cinema Split-Diopter: near focal plane = 1 / (1/s_far + diopterPower).
	[[nodiscard]] static OpticalFilterSlot
	makeSplitDiopter( float diopterPower = 2.0f, float splitPosition = 0.0f, float splitAngleRad = 0.0f,
					  float seamSoftness = 0.06f, float nearSideSign = -1.0f ) noexcept {
		OpticalFilterSlot s{};
		s.kind = FilterKind::SplitDiopter;
		s.p0 = std::clamp( diopterPower, 0.25f, 6.0f );
		s.p1 = std::clamp( splitPosition, -0.75f, 0.75f );
		s.p2 = splitAngleRad;
		s.p3 = std::clamp( seamSoftness, 0.01f, 0.35f );
		s.p4 = ( nearSideSign >= 0.0f ) ? 1.0f : -1.0f; // -1 = left half near, +1 = right half near
		s.p5 = 2.5f;									// subtle optical seam blur px
		return s;
	}
};
static_assert( sizeof( OpticalFilterSlot ) == 32u );

// ============================================================================
// Composable Matte-Box Optical Filter Stack (264 bytes, 0 heap allocs)
// ============================================================================
struct OpticalFilterStack {
	std::array<OpticalFilterSlot, kMaxOpticalFilters> slots{};
	uint8_t count = 0u;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;
	uint8_t pad2 = 0u;
	float masterBlendWeight = 1.0f;

	void clear() noexcept {
		count = 0u;
		for ( auto& s : slots ) {
			s = OpticalFilterSlot{};
		}
	}

	bool push( const OpticalFilterSlot& slot ) noexcept {
		if ( count >= kMaxOpticalFilters || slot.kind == FilterKind::None ) {
			return false;
		}
		slots[count++] = slot;
		return true;
	}

	[[nodiscard]] const OpticalFilterSlot* findFirst( FilterKind kind ) const noexcept {
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( slots[i].enabled != 0u && slots[i].kind == kind ) {
				return &slots[i];
			}
		}
		return nullptr;
	}

	[[nodiscard]] OpticalFilterSlot* findFirstMutable( FilterKind kind ) noexcept {
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( slots[i].kind == kind ) {
				return &slots[i];
			}
		}
		return nullptr;
	}

	// Cumulative uniform ND optical density (stacks multiple ND filters physically by adding OD).
	[[nodiscard]] float totalNeutralDensityOd() const noexcept {
		float od = 0.0f;
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( slots[i].enabled != 0u && slots[i].kind == FilterKind::NeutralDensity ) {
				od += std::max( slots[i].p0, 0.0f );
			}
		}
		return od * std::clamp( masterBlendWeight, 0.0f, 1.0f );
	}

	[[nodiscard]] float totalNeutralDensityStops() const noexcept {
		return PhysicalLensState::ndStopsFromOpticalDensity( totalNeutralDensityOd() );
	}
};
static_assert( sizeof( OpticalFilterStack ) == 264u );

// Smooth zero-allocation blend of two matte-box optical filter stacks.
[[nodiscard]] inline OpticalFilterStack
blendOpticalFilterStacks( const OpticalFilterStack& a, const OpticalFilterStack& b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	if ( u <= 1e-5f ) {
		return a;
	}
	if ( u >= 1.0f - 1e-5f ) {
		return b;
	}
	OpticalFilterStack out{};
	out.masterBlendWeight = a.masterBlendWeight + ( b.masterBlendWeight - a.masterBlendWeight ) * u;

	auto mixParam = [&]( float x, float y ) noexcept { return x + ( y - x ) * u; };

	// Interpolate matching filter kinds from A->B, fade out A-only filters, fade in B-only filters.
	uint8_t usedB = 0u;
	for ( uint32_t i = 0u; i < a.count && out.count < kMaxOpticalFilters; ++i ) {
		const auto& sa = a.slots[i];
		if ( sa.enabled == 0u || sa.kind == FilterKind::None ) {
			continue;
		}
		int32_t matchIdx = -1;
		for ( uint32_t j = 0u; j < b.count; ++j ) {
			if ( ( usedB & ( 1u << j ) ) == 0u && b.slots[j].enabled != 0u && b.slots[j].kind == sa.kind ) {
				matchIdx = static_cast<int32_t>( j );
				break;
			}
		}
		if ( matchIdx >= 0 ) {
			usedB |= static_cast<uint8_t>( 1u << matchIdx );
			const auto& sb = b.slots[static_cast<uint32_t>( matchIdx )];
			OpticalFilterSlot m = ( u < 0.5f ) ? sa : sb;
			m.p0 = mixParam( sa.p0, sb.p0 );
			m.p1 = mixParam( sa.p1, sb.p1 );
			m.p2 = mixParam( sa.p2, sb.p2 );
			m.p3 = mixParam( sa.p3, sb.p3 );
			m.p4 = mixParam( sa.p4, sb.p4 );
			m.p5 = mixParam( sa.p5, sb.p5 );
			m.p6 = mixParam( sa.p6, sb.p6 );
			out.push( m );
		} else {
			OpticalFilterSlot faded = sa;
			const float keep = 1.0f - u;
			if ( faded.kind == FilterKind::Polarizer ) {
				faded.p1 *= keep;
			} else if ( faded.kind == FilterKind::SplitDiopter ) {
				faded.p0 *= keep;
			} else {
				faded.p0 *= keep;
			}
			if ( keep > 1e-3f ) {
				out.push( faded );
			}
		}
	}

	for ( uint32_t j = 0u; j < b.count && out.count < kMaxOpticalFilters; ++j ) {
		if ( ( usedB & ( 1u << j ) ) != 0u || b.slots[j].enabled == 0u ||
			 b.slots[j].kind == FilterKind::None ) {
			continue;
		}
		OpticalFilterSlot faded = b.slots[j];
		if ( faded.kind == FilterKind::Polarizer ) {
			faded.p1 *= u;
		} else if ( faded.kind == FilterKind::SplitDiopter ) {
			faded.p0 *= u;
		} else {
			faded.p0 *= u;
		}
		if ( u > 1e-3f ) {
			out.push( faded );
		}
	}
	return out;
}

// ============================================================================
// Exact Analytical Optical Physics Helpers (CPU Reference & Verification)
// ============================================================================

// Exact split-diopter near focal plane distance: 1 / s_near = 1 / s_far + D.
[[nodiscard]] inline float splitDiopterNearFocusM( float farFocusM, float diopterPower ) noexcept {
	const float farDiopter = 1.0f / std::max( farFocusM, 0.1f );
	return 1.0f / std::max( farDiopter + std::max( diopterPower, 0.0f ), 1e-4f );
}

// Exact Malus's law transmission for linearly polarized light through analyzer at angle thetaRad.
[[nodiscard]] inline float polarizerMalusTransmission( float angleRad, float efficiency = 1.0f ) noexcept {
	const float c = std::cos( angleRad );
	const float eff = std::clamp( efficiency, 0.0f, 1.0f );
	return ( 1.0f - eff ) + eff * ( c * c );
}

// Exact Brewster angle in radians for dielectric interface air (n=1) -> surface (n=ior).
[[nodiscard]] inline float brewsterAngleRad( float surfaceIor ) noexcept {
	return std::atan( std::max( surfaceIor, 1.01f ) );
}

// Exact unpolarized Fresnel degree of linear polarization DoLP = (R_s - R_p) / (R_s + R_p).
// Equals exact 1.0000 at thetaI == atan(surfaceIor) (Brewster's angle)!
[[nodiscard]] inline float fresnelSurfaceDolp( float incidenceAngleRad, float surfaceIor ) noexcept {
	const float cosI = std::clamp( std::cos( incidenceAngleRad ), 1e-5f, 1.0f );
	const float n = std::max( surfaceIor, 1.01f );
	const float sin2I = std::max( 1.0f - cosI * cosI, 0.0f );
	const float sin2T = sin2I / ( n * n );
	const float cosT = std::sqrt( std::max( 1.0f - sin2T, 0.0f ) );
	const float rs = ( cosI - n * cosT ) / std::max( cosI + n * cosT, 1e-6f );
	const float rp = ( n * cosI - cosT ) / std::max( n * cosI + cosT, 1e-6f );
	const float Rs = rs * rs;
	const float Rp = rp * rp;
	return std::clamp( ( Rs - Rp ) / std::max( Rs + Rp, 1e-6f ), 0.0f, 1.0f );
}

// Exact Rayleigh scattering degree of polarization for view-to-sun scattering angle theta.
[[nodiscard]] inline float rayleighSkyDolp( simd_float3 viewDir, simd_float3 sunDir ) noexcept {
	const float cosTheta =
		std::clamp( simd_dot( simd_normalize( viewDir ), simd_normalize( sunDir ) ), -1.0f, 1.0f );
	const float sin2 = std::max( 1.0f - cosTheta * cosTheta, 0.0f );
	return sin2 / ( 1.0f + cosTheta * cosTheta );
}

// 3x3 CIE/Linear-Rec709 Spectral Color Conversion Gel Matrix + Optical Filter Factor Gain.
struct ColorGelMatrix {
	simd_float3 row0{ 1.0f, 0.0f, 0.0f };
	simd_float3 row1{ 0.0f, 1.0f, 0.0f };
	simd_float3 row2{ 0.0f, 0.0f, 1.0f };
	float filterFactorGain = 1.0f;
};

[[nodiscard]] inline ColorGelMatrix buildColorGelMatrix( const OpticalFilterSlot& slot ) noexcept {
	ColorGelMatrix m{};
	const float str = std::clamp( slot.p0, 0.0f, 1.0f );
	const auto preset = static_cast<ColorGelPreset>( slot.subtype );
	simd_float3 r0{ 1.0f, 0.0f, 0.0f };
	simd_float3 r1{ 0.0f, 1.0f, 0.0f };
	simd_float3 r2{ 0.0f, 0.0f, 1.0f };
	float stopsLoss = 0.0f;

	switch ( preset ) {
		case ColorGelPreset::Wratten85B:
			// Warm daylight-to-tungsten amber conversion (+131 mired, ~2/3 stop factor)
			r0 = simd_float3{ 1.18f, 0.08f, -0.02f };
			r1 = simd_float3{ 0.03f, 0.95f, 0.02f };
			r2 = simd_float3{ -0.01f, 0.04f, 0.56f };
			stopsLoss = 0.67f;
			break;
		case ColorGelPreset::Wratten80A:
			// Cool tungsten-to-daylight blue conversion (-131 mired, ~2 stops factor)
			r0 = simd_float3{ 0.58f, 0.04f, 0.01f };
			r1 = simd_float3{ 0.02f, 0.94f, 0.04f };
			r2 = simd_float3{ -0.02f, 0.07f, 1.38f };
			stopsLoss = 2.0f;
			break;
		case ColorGelPreset::Wratten81EF:
			// Golden warming gel (+52 mired, ~2/3 stop factor)
			r0 = simd_float3{ 1.10f, 0.04f, 0.00f };
			r1 = simd_float3{ 0.02f, 0.97f, 0.01f };
			r2 = simd_float3{ 0.00f, 0.02f, 0.78f };
			stopsLoss = 0.67f;
			break;
		case ColorGelPreset::FluorescentFL_D:
			// Magenta notch suppressing green 546 nm mercury fluorescent spike (~1 stop factor)
			r0 = simd_float3{ 1.08f, 0.02f, 0.02f };
			r1 = simd_float3{ 0.01f, 0.76f, 0.02f };
			r2 = simd_float3{ 0.02f, 0.03f, 1.10f };
			stopsLoss = 1.0f;
			break;
		case ColorGelPreset::CC_MagentaGreen: {
			// p1 > 0 shifts magenta (reduces green), p1 < 0 shifts green (boosts green)
			const float mg = std::clamp( slot.p1, -1.0f, 1.0f );
			r0 = simd_float3{ 1.0f + 0.14f * mg, 0.0f, 0.0f };
			r1 = simd_float3{ 0.0f, 1.0f - 0.28f * mg, 0.0f };
			r2 = simd_float3{ 0.0f, 0.0f, 1.0f + 0.14f * mg };
			stopsLoss = std::abs( mg ) * 0.5f;
			break;
		}
		case ColorGelPreset::CustomTint:
			r0 = simd_float3{ slot.p2, 0.0f, 0.0f };
			r1 = simd_float3{ 0.0f, slot.p3, 0.0f };
			r2 = simd_float3{ 0.0f, 0.0f, slot.p4 };
			stopsLoss = 0.0f;
			break;
	}

	m.row0 = simd_float3{ 1.0f, 0.0f, 0.0f } * ( 1.0f - str ) + r0 * str;
	m.row1 = simd_float3{ 0.0f, 1.0f, 0.0f } * ( 1.0f - str ) + r1 * str;
	m.row2 = simd_float3{ 0.0f, 0.0f, 1.0f } * ( 1.0f - str ) + r2 * str;
	m.filterFactorGain = ( slot.flags != 0u ) ? std::exp2( -stopsLoss * str ) : 1.0f;
	return m;
}

// ============================================================================
// Photochemical Film Stock Sensitometric Profile & Compact Runtime State
// ============================================================================
struct FilmStockProfile {
	uint32_t transferMode = kFilmTransferHD;
	bool isMonochrome = false;
	simd_float3 gammaRgb{ 0.68f, 0.70f, 0.72f };
	float dMin = 0.008f;
	simd_float3 dMaxRgb{ 1.02f, 1.00f, 0.99f };
	float midLogE = -0.35f;
	float toeStrength = 0.75f;
	float shoulderStrength = 0.95f;
	float printContrast = 1.12f;
	float saturation = 1.04f;
	simd_float3 matRow0{ 1.04f, -0.02f, -0.02f };
	simd_float3 matRow1{ -0.02f, 1.03f, -0.01f };
	simd_float3 matRow2{ -0.01f, -0.02f, 1.03f };
	simd_float3 monoWeights{ 0.26f, 0.56f, 0.18f }; // Panchromatic silver-halide sensitivity
	float defaultHalationStrength = 0.22f;
	float defaultHalationThreshold = 1.15f;
	simd_float3 halationRgb{ 1.0f, 0.24f, 0.04f };
	float defaultGrainAmplitude = 0.032f;
	float defaultGrainScalePx = 1.6f;
	float nativeIso = 500.0f;
};

[[nodiscard]] inline FilmStockProfile filmStockProfile( FilmStockId id ) noexcept {
	FilmStockProfile p{};
	switch ( id ) {
		case FilmStockId::KodakVision3_500T:
			p.transferMode = kFilmTransferHD;
			p.gammaRgb = simd_float3{ 0.68f, 0.70f, 0.73f };
			p.dMin = 0.006f;
			p.dMaxRgb = simd_float3{ 1.03f, 1.01f, 0.99f };
			p.midLogE = -0.40f;
			p.toeStrength = 0.70f;
			p.shoulderStrength = 0.95f;
			p.printContrast = 1.14f;
			p.saturation = 1.06f;
			p.matRow0 = simd_float3{ 1.06f, -0.04f, -0.02f };
			p.matRow1 = simd_float3{ -0.02f, 1.04f, -0.02f };
			p.matRow2 = simd_float3{ -0.01f, 0.02f, 0.99f };
			p.defaultHalationStrength = 0.28f;
			p.defaultHalationThreshold = 1.10f;
			p.halationRgb = simd_float3{ 1.00f, 0.08f, 0.008f };
			p.defaultGrainAmplitude = 0.036f;
			p.defaultGrainScalePx = 1.75f;
			p.nativeIso = 500.0f;
			break;
		case FilmStockId::KodakVision3_250D:
			p.transferMode = kFilmTransferHD;
			p.gammaRgb = simd_float3{ 0.72f, 0.73f, 0.74f };
			p.dMin = 0.004f;
			p.dMaxRgb = simd_float3{ 1.01f, 1.01f, 1.00f };
			p.midLogE = -0.32f;
			p.toeStrength = 0.62f;
			p.shoulderStrength = 0.90f;
			p.printContrast = 1.10f;
			p.saturation = 1.03f;
			p.matRow0 = simd_float3{ 1.03f, -0.02f, -0.01f };
			p.matRow1 = simd_float3{ -0.01f, 1.02f, -0.01f };
			p.matRow2 = simd_float3{ -0.01f, -0.01f, 1.02f };
			p.defaultHalationStrength = 0.16f;
			p.defaultHalationThreshold = 1.30f;
			p.halationRgb = simd_float3{ 1.00f, 0.10f, 0.010f };
			p.defaultGrainAmplitude = 0.022f;
			p.defaultGrainScalePx = 1.35f;
			p.nativeIso = 250.0f;
			break;
		case FilmStockId::KodakDoubleX_5222:
			p.transferMode = kFilmTransferHD;
			p.isMonochrome = true;
			p.gammaRgb = simd_float3{ 0.82f, 0.82f, 0.82f };
			p.dMin = 0.003f;
			p.dMaxRgb = simd_float3{ 1.02f, 1.02f, 1.02f };
			p.midLogE = -0.38f;
			p.toeStrength = 0.55f;
			p.shoulderStrength = 0.80f;
			p.printContrast = 1.24f;
			p.saturation = 0.0f;
			p.monoWeights = simd_float3{ 0.26f, 0.56f, 0.18f };
			p.defaultHalationStrength = 0.10f;
			p.defaultHalationThreshold = 1.25f;
			p.halationRgb = simd_float3{ 0.85f, 0.85f, 0.85f };
			p.defaultGrainAmplitude = 0.042f;
			p.defaultGrainScalePx = 1.85f;
			p.nativeIso = 250.0f;
			break;
		case FilmStockId::FujiEterna_500T:
			p.transferMode = kFilmTransferHD;
			p.gammaRgb = simd_float3{ 0.64f, 0.66f, 0.67f };
			p.dMin = 0.012f;
			p.dMaxRgb = simd_float3{ 0.99f, 1.01f, 1.01f };
			p.midLogE = -0.42f;
			p.toeStrength = 0.88f;
			p.shoulderStrength = 1.15f;
			p.printContrast = 1.02f;
			p.saturation = 0.94f;
			p.matRow0 = simd_float3{ 0.98f, 0.03f, -0.01f };
			p.matRow1 = simd_float3{ -0.02f, 1.04f, -0.02f };
			p.matRow2 = simd_float3{ -0.01f, 0.04f, 0.97f };
			p.defaultHalationStrength = 0.18f;
			p.defaultHalationThreshold = 1.20f;
			p.halationRgb = simd_float3{ 1.00f, 0.11f, 0.012f };
			p.defaultGrainAmplitude = 0.028f;
			p.defaultGrainScalePx = 1.55f;
			p.nativeIso = 500.0f;
			break;
		case FilmStockId::Kodachrome_64:
			p.transferMode = kFilmTransferHD;
			p.gammaRgb = simd_float3{ 0.90f, 0.88f, 0.86f };
			p.dMin = 0.001f;
			p.dMaxRgb = simd_float3{ 1.04f, 1.01f, 0.98f };
			p.midLogE = -0.28f;
			p.toeStrength = 0.40f;
			p.shoulderStrength = 0.70f;
			p.printContrast = 1.28f;
			p.saturation = 1.18f;
			p.matRow0 = simd_float3{ 1.10f, -0.06f, -0.04f };
			p.matRow1 = simd_float3{ -0.02f, 1.04f, -0.02f };
			p.matRow2 = simd_float3{ -0.03f, -0.02f, 1.05f };
			p.defaultHalationStrength = 0.06f;
			p.defaultHalationThreshold = 1.60f;
			p.halationRgb = simd_float3{ 1.00f, 0.25f, 0.04f };
			p.defaultGrainAmplitude = 0.014f;
			p.defaultGrainScalePx = 1.05f;
			p.nativeIso = 64.0f;
			break;
		case FilmStockId::Technicolor_3Strip:
			p.transferMode = kFilmTransferHD;
			p.gammaRgb = simd_float3{ 0.86f, 0.82f, 0.84f };
			p.dMin = 0.004f;
			p.dMaxRgb = simd_float3{ 1.05f, 1.00f, 1.02f };
			p.midLogE = -0.30f;
			p.toeStrength = 0.50f;
			p.shoulderStrength = 0.78f;
			p.printContrast = 1.22f;
			p.saturation = 1.24f;
			// Iconic 3-strip dye-transfer crimson/teal/gold crosstalk separation
			p.matRow0 = simd_float3{ 1.16f, -0.10f, -0.06f };
			p.matRow1 = simd_float3{ -0.05f, 1.02f, 0.03f };
			p.matRow2 = simd_float3{ -0.06f, 0.14f, 0.92f };
			p.defaultHalationStrength = 0.12f;
			p.defaultHalationThreshold = 1.35f;
			p.halationRgb = simd_float3{ 1.00f, 0.35f, 0.08f };
			p.defaultGrainAmplitude = 0.024f;
			p.defaultGrainScalePx = 1.30f;
			p.nativeIso = 100.0f;
			break;
		case FilmStockId::ArriLogC4:
			p.transferMode = kFilmTransferArriLogC4;
			p.printContrast = 1.0f;
			p.saturation = 1.0f;
			p.defaultHalationStrength = 0.0f;
			p.defaultGrainAmplitude = 0.008f;
			p.defaultGrainScalePx = 1.0f;
			p.nativeIso = 800.0f;
			break;
		case FilmStockId::RedIPP2:
			p.transferMode = kFilmTransferRedIPP2;
			p.printContrast = 1.12f;
			p.saturation = 1.04f;
			p.defaultHalationStrength = 0.0f;
			p.defaultGrainAmplitude = 0.010f;
			p.defaultGrainScalePx = 1.0f;
			p.nativeIso = 800.0f;
			break;
		case FilmStockId::NeutralLinear:
			p.transferMode = kFilmTransferLinear;
			p.printContrast = 1.0f;
			p.saturation = 1.0f;
			p.defaultHalationStrength = 0.0f;
			p.defaultGrainAmplitude = 0.0f;
			p.defaultGrainScalePx = 1.0f;
			p.nativeIso = 800.0f;
			break;
	}
	return p;
}

// Compact runtime film stock & emulation state (52 bytes, 0 heap allocs).
struct FilmStockState {
	FilmStockId stockId = FilmStockId::KodakVision3_500T;
	uint8_t outputDisplayP3 = 0u;
	uint8_t enableHalation = 1u;
	uint8_t enableGrain = 1u;

	float blendWeight = 1.0f;		 // 0 = neutral linear, 1 = full film stock response
	float grainStrength = 1.0f;		 // Multiplier on stock grain amplitude (also scales with ISO)
	float grainScale = 1.0f;		 // Multiplier on dye-cloud clump size
	float halationStrength = 1.0f;	 // Multiplier on stock red-base halation
	float halationThreshold = 1.15f; // Linear luminance threshold for emulsion reflection
	float gateWeaveStrength = 0.0f;	 // 0 = locked digital gate, 0.2..1.0 = subtle 24fps mechanical weave
	float printContrastScale = 1.0f;
	float saturationScale = 1.0f;
	float edrHeadroom = 1.0f; // 1.0 SDR, >1.0 Apple XDR EDR headroom
	float dMinOffset = 0.0f;
	float midExposureShiftEv = 0.0f;
	float pad0 = 0.0f;

	[[nodiscard]] static FilmStockState preset( FilmStockId id, float blend = 1.0f ) noexcept {
		FilmStockState s{};
		s.stockId = id;
		s.blendWeight = std::clamp( blend, 0.0f, 1.0f );
		const FilmStockProfile prof = filmStockProfile( id );
		s.halationThreshold = prof.defaultHalationThreshold;
		s.enableHalation = ( prof.defaultHalationStrength > 1e-4f ) ? 1u : 0u;
		s.enableGrain = ( prof.defaultGrainAmplitude > 1e-4f ) ? 1u : 0u;
		return s;
	}
};
static_assert( sizeof( FilmStockState ) == 52u );

[[nodiscard]] inline FilmStockState blendFilmStockState( const FilmStockState& a, const FilmStockState& b,
														 float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	auto mixF = [&]( float x, float y ) noexcept { return x + ( y - x ) * u; };
	FilmStockState out = ( u < 0.5f ) ? a : b;
	out.blendWeight = mixF( a.blendWeight, b.blendWeight );
	out.grainStrength = mixF( a.grainStrength, b.grainStrength );
	out.grainScale = mixF( a.grainScale, b.grainScale );
	out.halationStrength = mixF( a.halationStrength, b.halationStrength );
	out.halationThreshold = mixF( a.halationThreshold, b.halationThreshold );
	out.gateWeaveStrength = mixF( a.gateWeaveStrength, b.gateWeaveStrength );
	out.printContrastScale = mixF( a.printContrastScale, b.printContrastScale );
	out.saturationScale = mixF( a.saturationScale, b.saturationScale );
	out.edrHeadroom = mixF( a.edrHeadroom, b.edrHeadroom );
	out.dMinOffset = mixF( a.dMinOffset, b.dMinOffset );
	out.midExposureShiftEv = mixF( a.midExposureShiftEv, b.midExposureShiftEv );
	return out;
}

// Deterministic mechanical film-gate weave (sub-pixel registration jitter at cinema frame cadence).
[[nodiscard]] inline simd_float2 computeGateWeaveUv( uint32_t frameIndex, float weaveStrength,
													 uint32_t viewportW, uint32_t viewportH ) noexcept {
	if ( weaveStrength <= 1e-5f || viewportW == 0u || viewportH == 0u ) {
		return simd_float2{ 0.0f, 0.0f };
	}
	auto hashF = []( uint32_t n ) noexcept -> float {
		uint32_t h = n * 747796405u + 2891336453u;
		h = ( ( h >> ( ( h >> 28u ) + 4u ) ) ^ h ) * 277803737u;
		h = ( h >> 22u ) ^ h;
		return ( static_cast<float>( h & 0x00ffffffu ) * ( 2.0f / 16777216.0f ) ) - 1.0f;
	};
	// Smooth low-pass mechanical shuttle jitter (<= 0.5 px at strength = 1.0)
	const float dxPx = ( 0.65f * hashF( frameIndex * 2u + 11u ) + 0.35f * hashF( frameIndex * 2u + 9u ) ) *
					   0.45f * weaveStrength;
	const float dyPx = ( 0.65f * hashF( frameIndex * 2u + 23u ) + 0.35f * hashF( frameIndex * 2u + 21u ) ) *
					   0.35f * weaveStrength;
	return simd_float2{ dxPx / static_cast<float>( viewportW ), dyPx / static_cast<float>( viewportH ) };
}

// Exact CPU analytical H&D sensitometric curve (mirrors CameraOptics.metal bit-for-bit behavior).
[[nodiscard]] inline simd_float3 evaluateFilmStockCpu( simd_float3 linearRgb,
													   const FilmStockState& state ) noexcept {
	const FilmStockProfile prof = filmStockProfile( state.stockId );
	const float blend = std::clamp( state.blendWeight, 0.0f, 1.0f );
	if ( prof.transferMode == kFilmTransferLinear || blend <= 1e-5f ) {
		return simd_max( linearRgb, simd_float3{ 0.0f, 0.0f, 0.0f } );
	}

	simd_float3 filmIn = simd_max( linearRgb, simd_float3{ 0.0f, 0.0f, 0.0f } );
	if ( prof.isMonochrome ) {
		const float monoE = std::max( simd_dot( filmIn, prof.monoWeights ), 0.0f );
		filmIn = simd_float3{ monoE, monoE, monoE };
	}

	simd_float3 out = filmIn;
	const float contrast = prof.printContrast * std::clamp( state.printContrastScale, 0.25f, 3.0f );
	const float headroom = std::max( state.edrHeadroom, 1.0f );

	if ( prof.transferMode == kFilmTransferHD ) {
		const float midLogE = prof.midLogE - state.midExposureShiftEv * kOpticsLog10Of2;
		const float dMin = std::max( prof.dMin + state.dMinOffset, 0.0f );
		auto evalChan = [&]( float e, float g, float dMax ) noexcept -> float {
			const float logE = std::log2( std::max( e, 1e-6f ) ) * kOpticsLog10Of2;
			const float rel = logE - midLogE;
			const float slopeMod = ( rel >= 0.0f ) ? ( 1.0f / ( 1.0f + prof.shoulderStrength * rel * 0.35f ) )
												   : ( 1.0f / ( 1.0f + prof.toeStrength * ( -rel ) * 0.35f ) );
			const float x = std::clamp( rel * g * contrast * slopeMod * 2.3025851f, -20.0f, 20.0f );
			const float sig = 1.0f / ( 1.0f + std::exp( -x ) );
			return dMin + ( dMax - dMin ) * sig;
		};
		simd_float3 filmed{ evalChan( filmIn.x, prof.gammaRgb.x, prof.dMaxRgb.x ),
							evalChan( filmIn.y, prof.gammaRgb.y, prof.dMaxRgb.y ),
							evalChan( filmIn.z, prof.gammaRgb.z, prof.dMaxRgb.z ) };
		if ( !prof.isMonochrome ) {
			filmed = simd_float3{ simd_dot( prof.matRow0, filmed ), simd_dot( prof.matRow1, filmed ),
								  simd_dot( prof.matRow2, filmed ) };
			const float luma = simd_dot( filmed, simd_float3{ 0.2126f, 0.7152f, 0.0722f } );
			const float sat = prof.saturation * std::clamp( state.saturationScale, 0.0f, 2.5f );
			filmed = simd_float3{ luma, luma, luma } * ( 1.0f - sat ) + filmed * sat;
		} else {
			const float m = simd_dot( filmed, simd_float3{ 0.2126f, 0.7152f, 0.0722f } );
			filmed = simd_float3{ m, m, m };
		}
		out = simd_max( filmed, simd_float3{ 0.0f, 0.0f, 0.0f } );
	} else if ( prof.transferMode == kFilmTransferArriLogC4 ) {
		constexpr float a = 2231.8263090676883f;
		constexpr float b = 0.9071358748778103f;
		constexpr float cOff = 0.09286412512218964f;
		auto logC = [&]( float v ) noexcept -> float {
			const float l = ( ( std::log2( a * std::max( v, 0.0f ) + 64.0f ) - 6.0f ) / 14.0f ) * b + cOff;
			const float t = std::clamp( ( l - 0.09286f ) / 0.90714f, 0.0f, 1.0f );
			const float s = t * t * ( 3.0f - 2.0f * t );
			return t * 0.45f + s * 0.55f;
		};
		out = simd_float3{ logC( filmIn.x ), logC( filmIn.y ), logC( filmIn.z ) };
	} else if ( prof.transferMode == kFilmTransferRedIPP2 ) {
		auto ipp = [&]( float v ) noexcept -> float {
			const float sc = std::pow( std::max( v, 1e-6f ), contrast );
			return ( sc / ( sc + 0.55f ) ) * 1.05f;
		};
		out = simd_float3{ ipp( filmIn.x ), ipp( filmIn.y ), ipp( filmIn.z ) };
	}

	if ( headroom > 1.001f ) {
		const float lIn = simd_dot( linearRgb, simd_float3{ 0.2126f, 0.7152f, 0.0722f } );
		const float excess = std::max( lIn - 1.0f, 0.0f );
		out *= 1.0f + ( headroom - 1.0f ) * ( excess / ( excess + headroom ) );
	}
	return simd_clamp( linearRgb * ( 1.0f - blend ) + out * blend, simd_float3{ 0.0f, 0.0f, 0.0f },
					   simd_float3{ headroom, headroom, headroom } );
}

// ============================================================================
// Zero-Allocation Uniform Packet Compiler (CPU -> Metal GPU ABI)
// ============================================================================
struct CameraOpticsGpuPacket {
	CameraOpticsPrefilterUniforms prefilter{};
	CameraOpticsBlurUniforms blurEighth{};
	CameraOpticsBlurUniforms blurSixteenth{};
	CameraOpticsUniforms composite{};
	bool needsQuarterPass = false;
	bool needsGlarePyramid = false;
};

struct CameraOpticsSceneContext {
	simd_float3 cameraForward{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraRight{ 0.0f, -1.0f, 0.0f };
	simd_float3 cameraUp{ 0.0f, 0.0f, 1.0f };
	simd_float3 unitSunDir{ 0.4f, 0.3f, 0.866f };
	simd_float3 camAngularVelRadPerSec{ 0.0f, 0.0f, 0.0f };
	float exposureOverrideGain = 0.0f; // >0 uses explicit linear exposure gain (else physical EV100 * ND)
	float dofMaxCocPx = 12.0f;
	uint32_t frameIndex = 0u;
	bool enableDof = true;
	// Zero selects reversed Z. Otherwise use the magnitude of the resolved
	// alpha channel, with this many centimetres per unit.
	float signedDepthUnitCm = 0.0f;
	uint32_t glarePyramidDivisor = 4u;
};

[[nodiscard]] inline CameraOpticsGpuPacket
buildCameraOpticsGpuPacket( const PhysicalLensState& lens, const OpticalFilterStack& filters,
							const FilmStockState& film, uint32_t width, uint32_t height,
							const CameraOpticsSceneContext& ctx = {} ) noexcept {
	CameraOpticsGpuPacket pkt{};
	auto& u = pkt.composite;
	const uint32_t safeW = std::max( width, 4u );
	const uint32_t safeH = std::max( height, 4u );
	const float aspect = static_cast<float>( safeW ) / static_cast<float>( safeH );

	u.width = safeW;
	u.height = safeH;
	u.frameIndex = ctx.frameIndex;
	uint32_t flags = 0u;

	if ( lens.useInfiniteFarPlane != 0u ) {
		flags |= kOpticsFlagInfiniteFar;
	}

	// 1. Distortion + Rolling Shutter + Gate Weave
	const simd_float2 skewUv = lens.rollingShutterSkewUv( ctx.camAngularVelRadPerSec, aspect );
	const simd_float2 weaveUv = computeGateWeaveUv( ctx.frameIndex, film.gateWeaveStrength, safeW, safeH );
	const bool hasDistortion =
		( std::abs( lens.distortionK1 ) > 1e-6f || std::abs( lens.distortionK2 ) > 1e-6f ||
		  std::abs( lens.distortionK3 ) > 1e-6f || std::abs( lens.distortionP1 ) > 1e-6f ||
		  std::abs( lens.distortionP2 ) > 1e-6f || std::abs( skewUv.x ) > 1e-6f ||
		  std::abs( skewUv.y ) > 1e-6f || std::abs( weaveUv.x ) > 1e-6f || std::abs( weaveUv.y ) > 1e-6f );
	if ( hasDistortion ) {
		flags |= kOpticsFlagDistortion;
	}
	u.distortion0 = simd_float4{ lens.distortionK1, lens.distortionK2, lens.distortionK3, lens.distortionP1 };
	u.distortion1 = simd_float4{ lens.distortionP2, skewUv.x, skewUv.y, aspect };

	// 2. Abbe-Number Lateral CA
	const simd_float3 caRgb = lens.lateralCaScaleRgb();
	if ( std::abs( caRgb.x - 1.0f ) > 1e-5f || std::abs( caRgb.z - 1.0f ) > 1e-5f ) {
		flags |= kOpticsFlagChromaticAberration;
	}
	u.caAndWeave = simd_float4{ caRgb.x, caRgb.z, weaveUv.x, weaveUv.y };

	// 3. Physical CoC & Polygonal/Anamorphic DoF (CPU pre-bakes invDepth = fma(revZ, A, B) -> 0 GPU divs!)
	const float nearCm = std::max( lens.nearPlaneCm, 0.1f );
	const float farCm = std::max( lens.farPlaneCm, nearCm + 1.0f );
	const float invDepthA =
		( lens.useInfiniteFarPlane != 0u ) ? ( 1.0f / nearCm ) : ( ( farCm - nearCm ) / ( nearCm * farCm ) );
	const float invDepthB = ( lens.useInfiniteFarPlane != 0u ) ? 0.0f : ( 1.0f / farCm );
	const float fEff = lens.effectiveFocalMm();
	const float focusMm = std::max( lens.focusDistanceM * 1000.0f, fEff * 1.05f );
	const float dofCoeffPx = ( fEff / std::max( lens.apertureFStop, 0.5f ) ) * ( fEff / ( focusMm - fEff ) ) *
							 ( static_cast<float>( safeW ) / std::max( lens.sensor.widthMm, 1.0f ) ) * 0.5f;
	u.lensDof0 = simd_float4{ invDepthA, invDepthB, focusMm * 0.1f, dofCoeffPx };
	if ( ctx.signedDepthUnitCm > 0.f ) {
		flags |= kOpticsFlagSignedDepthAlpha;
		u.lensDof0.x = 1.f / ctx.signedDepthUnitCm;
	}
	u.lensDof1 = simd_float4{ std::max( ctx.dofMaxCocPx, 0.0f ), lens.bokehAspectRatio(),
							  static_cast<float>( lens.irisBladeCount ), lens.irisBladeCurvature };
	if ( ctx.enableDof && ctx.dofMaxCocPx >= 0.75f && dofCoeffPx > 1e-3f ) {
		flags |= kOpticsFlagDof;
	}

	// 4. Physical Vignetting (cos^4 + Cat's-Eye)
	const float halfDiagOverF = ( 0.5f * lens.sensor.diagonalMm() ) / std::max( fEff, 1.0f );
	const float catsEyeScale = ( lens.exitPupilOffsetMm / 30.0f ) *
							   ( 2.0f / std::max( lens.apertureFStop, 1.0f ) ) *
							   std::clamp( lens.mechanicalVignetteStrength, 0.0f, 1.5f );
	u.vignetteParams = simd_float4{ lens.naturalVignetteStrength, lens.mechanicalVignetteStrength,
									halfDiagOverF, catsEyeScale };
	if ( lens.naturalVignetteStrength > 1e-4f || lens.mechanicalVignetteStrength > 1e-4f ) {
		flags |= kOpticsFlagVignette;
	}

	// 5. Uniform ND + Physical EV100 Exposure Gain
	const float ndOd = filters.totalNeutralDensityOd();
	const float ndAtten = std::exp2( -PhysicalLensState::ndStopsFromOpticalDensity( ndOd ) );
	const float exposureGain = ( ctx.exposureOverrideGain > 0.0f ) ? ( ctx.exposureOverrideGain * ndAtten )
																   : lens.linearExposureMultiplier( ndOd );

	u.exposureAndSplit0 = simd_float4{ exposureGain, focusMm * 0.1f, dofCoeffPx, 0.0f };
	u.splitDiopter1 = simd_float4{ 1.0f, 0.0f, 16.0f, -1.0f };

	// Camera basis (pre-scaled by tanHalfFoV -> 0 extra per-pixel multiplies!) & Sun direction for Polarizer
	const float tanHalfH = std::tan( 0.5f * lens.horizontalFovRad() );
	const float tanHalfV = std::tan( 0.5f * lens.verticalFovRad( aspect ) );
	u.camForwardAndTanH = simd_make_float4( simd_normalize( ctx.cameraForward ), tanHalfH );
	u.camRightAndTanV = simd_make_float4( simd_normalize( ctx.cameraRight ) * tanHalfH, tanHalfV );
	u.camUpAndEdr =
		simd_make_float4( simd_normalize( ctx.cameraUp ) * tanHalfV, std::max( film.edrHeadroom, 1.0f ) );
	u.sunDirAndSpace =
		simd_make_float4( simd_normalize( ctx.unitSunDir ), ( film.outputDisplayP3 != 0u ) ? 1.0f : 0.0f );

	// 6. Compile Active Matte-Box Filter Stack into Compact Uniforms
	const float stackWeight = std::clamp( filters.masterBlendWeight, 0.0f, 1.0f );
	float glareThreshold = 1.0f;
	float diffusionLift = 0.0f;
	float gelFilterFactorGain = 1.0f;
	uint32_t streakMode = kStreakNone;
	uint32_t starPoints = 4u;
	float streakAngle = 0.0f;
	float streakLength = 3.0f;
	float streakBoost = 0.0f;

	if ( stackWeight > 1e-4f ) {
		for ( uint32_t i = 0u; i < filters.count; ++i ) {
			const auto& f = filters.slots[i];
			if ( f.enabled == 0u ) {
				continue;
			}
			switch ( f.kind ) {
				case FilterKind::GraduatedND: {
					const float stops = PhysicalLensState::ndStopsFromOpticalDensity( f.p0 ) * stackWeight;
					if ( stops > 1e-4f ) {
						flags |= kOpticsFlagGraduatedNd;
						u.gndParams = simd_float4{ stops, f.p1, std::cos( f.p2 ), std::sin( f.p2 ) };
						u.gndAndPol0.x = 1.0f / std::max( f.p3, 0.01f );
					}
					break;
				}
				case FilterKind::Polarizer: {
					const float eff = std::clamp( f.p1 * stackWeight, 0.0f, 1.0f );
					if ( eff > 1e-4f ) {
						flags |= kOpticsFlagPolarizer;
						const float cPol = std::cos( f.p0 );
						const float cos2Pol = cPol * cPol;
						const float sin2Pol = 1.0f - cos2Pol;
						const float ior = std::max( f.p4, 1.05f );
						u.gndAndPol0.y = cos2Pol;
						u.gndAndPol0.z = 1.0f / ( ior * ior ); // Precomputed 1/n^2 -> 0 GPU div in Fresnel!
						u.gndAndPol0.w = eff * std::clamp( f.p2, 0.0f, 1.0f ) * cos2Pol; // Pre-baked sky factor
						u.pol1.x = eff * std::clamp( f.p3, 0.0f, 1.0f ) * sin2Pol; // Pre-baked glare factor
						u.pol1.y = ior;
					}
					break;
				}
				case FilterKind::DiffusionGlass: {
					const float diffStr = std::clamp( f.p0 * stackWeight, 0.0f, 2.0f );
					if ( diffStr > 1e-4f ) {
						flags |= kOpticsFlagDiffusion;
						u.gelRow1.w = diffStr;
						u.gelRow2.w = std::clamp( f.p2 * stackWeight, 0.0f, 1.0f );
						const float rScale = std::clamp( f.p3, 0.3f, 2.0f );
						u.glareWeights.x = 0.35f;
						u.glareWeights.y = 0.40f * std::min( rScale, 1.3f );
						u.glareWeights.z = 0.25f * rScale;
						glareThreshold = std::min( glareThreshold, std::max( f.p1, 0.05f ) );
						diffusionLift = std::max( diffusionLift, 0.05f * diffStr );
					}
					break;
				}
				case FilterKind::ColorConversionGel: {
					OpticalFilterSlot scaled = f;
					scaled.p0 *= stackWeight;
					if ( scaled.p0 > 1e-4f ) {
						flags |= kOpticsFlagColorGel;
						const ColorGelMatrix gm = buildColorGelMatrix( scaled );
						gelFilterFactorGain = gm.filterFactorGain;
						const float combinedGain = std::max( exposureGain, 1e-6f ) * gm.filterFactorGain;
						u.gelRow0 = simd_make_float4( gm.row0 * combinedGain, gm.filterFactorGain );
						u.gelRow1.x = gm.row1.x * combinedGain;
						u.gelRow1.y = gm.row1.y * combinedGain;
						u.gelRow1.z = gm.row1.z * combinedGain;
						u.gelRow2.x = gm.row2.x * combinedGain;
						u.gelRow2.y = gm.row2.y * combinedGain;
						u.gelRow2.z = gm.row2.z * combinedGain;
					}
					break;
				}
				case FilterKind::InfraredUvPass: {
					const float irStr = std::clamp( f.p0 * stackWeight, 0.0f, 1.0f );
					if ( irStr > 1e-4f ) {
						flags |= kOpticsFlagIrUv;
						const auto preset = static_cast<IrUvPreset>( f.subtype );
						uint32_t m = kIrUv720nmWood;
						if ( preset == IrUvPreset::IR_850nm_Mono ) {
							m = kIrUv850nmMono;
						} else if ( preset == IrUvPreset::UV_Pass_365nm ) {
							m = kIrUv365nmUvPass;
						}
						u.pol1.z = static_cast<float>( m );
						u.pol1.w = irStr;
						u.irUvParams.x = f.p1;
						u.irUvParams.y = f.p2;
						u.irUvParams.z = f.p3;
					}
					break;
				}
				case FilterKind::StreakStarburst: {
					const float strInt = std::max( f.p0 * stackWeight, 0.0f );
					if ( strInt > 1e-4f ) {
						flags |= kOpticsFlagStreakStar;
						u.glareWeights.w = strInt;
						u.streakTintAndHalStr.x = f.p3;
						u.streakTintAndHalStr.y = f.p4;
						u.streakTintAndHalStr.z = f.p5;
						streakAngle = f.p1;
						streakLength = std::max( f.p2, 0.5f );
						streakBoost = std::min( 0.85f * strInt, 2.0f );
						if ( f.p6 >= 3.5f ) {
							streakMode = kStreakStarburst;
							starPoints = static_cast<uint32_t>( f.p6 + 0.5f );
						} else {
							streakMode = kStreakAnamorphic;
						}
					}
					break;
				}
				case FilterKind::SplitDiopter: {
					const float diopter = f.p0 * stackWeight;
					if ( diopter > 0.05f ) {
						flags |= kOpticsFlagSplitDiopter;
						if ( ctx.enableDof && ctx.dofMaxCocPx >= 0.75f ) {
							flags |= kOpticsFlagDof;
						}
						const float nearFocusM = splitDiopterNearFocusM( lens.focusDistanceM, diopter );
						const float nearFocusMm = std::max( nearFocusM * 1000.0f, fEff * 1.05f );
						const float nearDofCoeff =
							( fEff / std::max( lens.apertureFStop, 0.5f ) ) *
							( fEff / ( nearFocusMm - fEff ) ) *
							( static_cast<float>( safeW ) / std::max( lens.sensor.widthMm, 1.0f ) ) * 0.5f;
						u.exposureAndSplit0.y = nearFocusMm * 0.1f;
						u.exposureAndSplit0.z = nearDofCoeff;
						u.exposureAndSplit0.w = f.p1;
						u.splitDiopter1 = simd_float4{ std::cos( f.p2 ), std::sin( f.p2 ),
													   1.0f / std::max( f.p3, 0.01f ), f.p4 };
						u.filmExtras.w = std::clamp( f.p5, 0.0f, 12.0f );
					}
					break;
				}
				case FilterKind::NeutralDensity:
				case FilterKind::None:
					break;
			}
		}
	}

	// 7. Photochemical Film Stock, Multi-Layer Halation & Silver-Halide Grain
	const FilmStockProfile prof = filmStockProfile( film.stockId );
	const float filmBlend = std::clamp( film.blendWeight, 0.0f, 1.0f );
	u.irUvParams.w = filmBlend;
	if ( filmBlend > 1e-4f && prof.transferMode != kFilmTransferLinear ) {
		flags |= kOpticsFlagFilmStock;
		if ( prof.isMonochrome ) {
			flags |= kOpticsFlagMonochromeStock;
		}
	}

	const float halStrength =
		( film.enableHalation != 0u )
			? ( prof.defaultHalationStrength * std::max( film.halationStrength, 0.0f ) * filmBlend )
			: 0.0f;
	if ( halStrength > 1e-4f ) {
		flags |= kOpticsFlagHalation;
	}
	u.streakTintAndHalStr.w = halStrength;
	u.halTintAndGrainAmp.x = prof.halationRgb.x;
	u.halTintAndGrainAmp.y = prof.halationRgb.y;
	u.halTintAndGrainAmp.z = prof.halationRgb.z;

	// ISO-responsive silver-halide grain amplitude scales as sqrt(ISO / nativeISO)
	const float isoRatio = std::sqrt( std::max( lens.iso, 25.0f ) / std::max( prof.nativeIso, 25.0f ) );
	const float grainAmp = ( film.enableGrain != 0u )
							   ? ( prof.defaultGrainAmplitude * std::max( film.grainStrength, 0.0f ) *
								   std::clamp( isoRatio, 0.35f, 3.5f ) * filmBlend )
							   : 0.0f;
	if ( grainAmp > 1e-5f ) {
		flags |= kOpticsFlagFilmGrain;
	}
	// Pre-bake log2-space H&D constants & saturation-fused 3x3 emulsion matrix on CPU (exact identity!)
	const float printContrast = prof.printContrast * std::clamp( film.printContrastScale, 0.25f, 3.0f );
	const float dMin = std::max( prof.dMin + film.dMinOffset, 0.0f );
	const float sat = prof.saturation * std::clamp( film.saturationScale, 0.0f, 2.5f );
	const float midLog2E = ( prof.midLogE - film.midExposureShiftEv * kOpticsLog10Of2 ) * 3.32192809f;
	const float toeSlopeLog2 = prof.toeStrength * 0.35f * kOpticsLog10Of2;
	const float shoulderSlopeLog2 = prof.shoulderStrength * 0.35f * kOpticsLog10Of2;

	const simd_float3 lumaMixRow =
		( 1.0f - sat ) * ( prof.matRow0 * 0.2126f + prof.matRow1 * 0.7152f + prof.matRow2 * 0.0722f );
	const simd_float3 bakedMatRow0 = prof.matRow0 * sat + lumaMixRow;
	const simd_float3 bakedMatRow1 = prof.matRow1 * sat + lumaMixRow;
	const simd_float3 bakedMatRow2 = prof.matRow2 * sat + lumaMixRow;

	u.halTintAndGrainAmp.w = grainAmp;
	u.grainAndFilm0 = simd_float4{ std::max( prof.defaultGrainScalePx * film.grainScale, 0.5f ), midLog2E,
								   toeSlopeLog2, shoulderSlopeLog2 };
	u.filmGammaAndDmin = simd_make_float4( prof.gammaRgb * printContrast, dMin );
	u.filmDmaxAndSat = simd_make_float4( prof.dMaxRgb - simd_float3{ dMin, dMin, dMin }, sat );
	u.filmMatRow0 = simd_make_float4( bakedMatRow0, static_cast<float>( prof.transferMode ) );
	u.filmMatRow1 = simd_make_float4( bakedMatRow1, prof.monoWeights.x );
	u.filmMatRow2 = simd_make_float4( bakedMatRow2, prof.monoWeights.y );
	u.filmExtras.x = prof.monoWeights.z;
	u.filmExtras.y = printContrast;
	u.filmExtras.z = std::max( film.halationThreshold, 0.1f );

	u.activeFlags = flags;

	// Precompute 8 angular N-blade polygonal iris support radii on CPU (0 GPU SFU trig!)
	{
		std::array<float, 8> w{};
		const float blades = static_cast<float>( lens.irisBladeCount );
		const float curv = std::clamp( lens.irisBladeCurvature, 0.0f, 1.0f );
		const float sector = ( blades >= 3.0f ) ? ( ( 2.0f * kOpticsPi ) / blades ) : ( 2.0f * kOpticsPi );
		const float halfSec = 0.5f * sector;
		const float cosHalfSec = std::cos( halfSec );
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			if ( blades < 3.0f || curv >= 0.99f ) {
				w[i] = 1.0f;
			} else {
				const float ang = ( static_cast<float>( i ) / 8.0f ) * ( 2.0f * kOpticsPi ) - lens.irisRotationRad;
				const float local = std::fmod( std::abs( ang ), sector ) - halfSec;
				const float polyRad = cosHalfSec / std::max( std::cos( local ), 0.1f );
				w[i] = polyRad * ( 1.0f - curv ) + curv;
			}
		}
		u.irisWeights0 = simd_float4{ w[0], w[1], w[2], w[3] };
		u.irisWeights1 = simd_float4{ w[4], w[5], w[6], w[7] };
	}

	// Downsample once at the configured pitch. Scratch allocation uses the same divisor.
	const uint32_t divisor = std::clamp( ctx.glarePyramidDivisor, 2u, 8u );
	const uint32_t qW = std::max( safeW / divisor, 1u );
	const uint32_t qH = std::max( safeH / divisor, 1u );
	const uint32_t eW = std::max( qW / 2u, 1u );
	const uint32_t eH = std::max( qH / 2u, 1u );
	const uint32_t sW = std::max( eW / 2u, 1u );
	const uint32_t sH = std::max( eH / 2u, 1u );

	pkt.needsGlarePyramid =
		( ( flags & ( kOpticsFlagDiffusion | kOpticsFlagStreakStar | kOpticsFlagHalation ) ) != 0u );
	pkt.needsQuarterPass = pkt.needsGlarePyramid || ( ( flags & kOpticsFlagDof ) != 0u );

	pkt.prefilter.srcWidth = safeW;
	pkt.prefilter.srcHeight = safeH;
	pkt.prefilter.dstWidth = qW;
	pkt.prefilter.dstHeight = qH;
	pkt.prefilter.activeFlags = flags;

	pkt.blurEighth.dstWidth = eW;
	pkt.blurEighth.dstHeight = eH;
	pkt.blurEighth.streakMode = streakMode;
	pkt.blurEighth.starPointCount = starPoints;
	pkt.blurEighth.invSrcSize = simd_float2{ 1.0f / float( qW ), 1.0f / float( qH ) };
	pkt.blurEighth.blurRadius = 1.35f;
	pkt.blurEighth.streakLength = streakLength;
	pkt.blurEighth.cosStreakAngle = std::cos( streakAngle );
	pkt.blurEighth.sinStreakAngle = std::sin( streakAngle );
	pkt.blurEighth.streakBoost = streakBoost;
	pkt.blurEighth.applyExtractFlags = flags;
	pkt.blurEighth.linearExposureGain = exposureGain * gelFilterFactorGain;
	pkt.blurEighth.glareThreshold = glareThreshold;
	pkt.blurEighth.halationThreshold = u.filmExtras.z;
	pkt.blurEighth.diffusionLift = diffusionLift;

	pkt.blurSixteenth.dstWidth = sW;
	pkt.blurSixteenth.dstHeight = sH;
	pkt.blurSixteenth.streakMode = streakMode;
	pkt.blurSixteenth.starPointCount = starPoints;
	pkt.blurSixteenth.invSrcSize = simd_float2{ 1.0f / float( eW ), 1.0f / float( eH ) };
	pkt.blurSixteenth.blurRadius = 1.65f;
	pkt.blurSixteenth.streakLength = streakLength * 1.4f;
	pkt.blurSixteenth.cosStreakAngle = std::cos( streakAngle );
	pkt.blurSixteenth.sinStreakAngle = std::sin( streakAngle );
	pkt.blurSixteenth.streakBoost = streakBoost * 0.65f;
	pkt.blurSixteenth.applyExtractFlags = 0u;
	pkt.blurSixteenth.linearExposureGain = 1.0f;
	pkt.blurSixteenth.glareThreshold = 0.0f;
	pkt.blurSixteenth.halationThreshold = 0.0f;
	pkt.blurSixteenth.diffusionLift = 0.0f;

	return pkt;
}

// ============================================================================
// Strict Mirrored Config: Engine/Config/Camera/optical_filters_and_film_config.json
// ============================================================================
struct OpticalFiltersAndFilmConfig {
	FilmStockState defaultFilm{};
	float defaultNdOpticalDensity = 0.0f;
	float defaultPolarizerEfficiency = 0.94f;
	float defaultPolarizerSkyStrength = 0.65f;
	float defaultPolarizerGlareStrength = 0.90f;
	float defaultPolarizerIor = 1.333f;
	float defaultSplitDiopterPower = 2.0f;
	float defaultSplitDiopterSeamSoftness = 0.06f;
	float defaultDofMaxCocPx = 12.0f;
	uint32_t glarePyramidDivisor = 4u;

	[[nodiscard]] static FilmStockId parseFilmStock( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "kodak_vision3_500t" )
			return FilmStockId::KodakVision3_500T;
		if ( s == "kodak_vision3_250d" )
			return FilmStockId::KodakVision3_250D;
		if ( s == "kodak_double_x_5222" )
			return FilmStockId::KodakDoubleX_5222;
		if ( s == "fuji_eterna_500t" )
			return FilmStockId::FujiEterna_500T;
		if ( s == "kodachrome_64" )
			return FilmStockId::Kodachrome_64;
		if ( s == "technicolor_3strip" )
			return FilmStockId::Technicolor_3Strip;
		if ( s == "arri_logc4" )
			return FilmStockId::ArriLogC4;
		if ( s == "red_ipp2" )
			return FilmStockId::RedIPP2;
		if ( s == "neutral_linear" )
			return FilmStockId::NeutralLinear;
		ok = false;
		return FilmStockId::NeutralLinear;
	}

	[[nodiscard]] static engine::core::ConfigResult<OpticalFiltersAndFilmConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		OpticalFiltersAndFilmConfig cfg{};

		r.requireObject( "film_stock", [&]( engine::core::ConfigReader& f ) {
			const std::string stockStr = f.requireString( "default_stock" );
			bool stockOk = false;
			const FilmStockId id = parseFilmStock( stockStr, stockOk );
			if ( !stockOk && f.ok() ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "default_stock",
						"unknown film stock '" + stockStr + "'" );
			}
			cfg.defaultFilm = FilmStockState::preset( id, f.requireFloat( "blend_weight", 0.0f, 1.0f ) );
			cfg.defaultFilm.enableHalation = f.requireBool( "enable_halation" ) ? 1u : 0u;
			cfg.defaultFilm.halationStrength = f.requireFloat( "halation_strength", 0.0f, 4.0f );
			cfg.defaultFilm.halationThreshold = f.requireFloat( "halation_threshold", 0.1f, 32.0f );
			cfg.defaultFilm.enableGrain = f.requireBool( "enable_grain" ) ? 1u : 0u;
			cfg.defaultFilm.grainStrength = f.requireFloat( "grain_strength", 0.0f, 4.0f );
			cfg.defaultFilm.grainScale = f.requireFloat( "grain_scale", 0.5f, 4.0f );
			cfg.defaultFilm.gateWeaveStrength = f.requireFloat( "gate_weave_strength", 0.0f, 2.0f );
			cfg.defaultFilm.printContrastScale = f.requireFloat( "print_contrast_scale", 0.25f, 3.0f );
			cfg.defaultFilm.saturationScale = f.requireFloat( "saturation_scale", 0.0f, 2.5f );
			cfg.defaultFilm.edrHeadroom = f.requireFloat( "edr_headroom", 1.0f, 16.0f );
			cfg.defaultFilm.outputDisplayP3 = f.requireBool( "output_display_p3" ) ? 1u : 0u;
		} );

		r.requireObject( "matte_box_defaults", [&]( engine::core::ConfigReader& m ) {
			cfg.defaultNdOpticalDensity = m.requireFloat( "nd_optical_density", 0.0f, 3.0f );
			cfg.defaultPolarizerEfficiency = m.requireFloat( "polarizer_efficiency", 0.0f, 1.0f );
			cfg.defaultPolarizerSkyStrength = m.requireFloat( "polarizer_sky_strength", 0.0f, 1.0f );
			cfg.defaultPolarizerGlareStrength = m.requireFloat( "polarizer_glare_strength", 0.0f, 1.0f );
			cfg.defaultPolarizerIor = m.requireFloat( "polarizer_surface_ior", 1.05f, 2.5f );
			cfg.defaultSplitDiopterPower = m.requireFloat( "split_diopter_power", 0.25f, 6.0f );
			cfg.defaultSplitDiopterSeamSoftness = m.requireFloat( "split_diopter_seam_softness", 0.01f, 0.35f );
		} );

		r.requireObject( "gpu_budget", [&]( engine::core::ConfigReader& g ) {
			cfg.defaultDofMaxCocPx = g.requireFloat( "dof_max_coc_px", 0.0f, 48.0f );
			cfg.glarePyramidDivisor = g.requireUint( "glare_pyramid_divisor", 2u, 8u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OpticalFiltersAndFilmConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OpticalFiltersAndFilmConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OpticalFiltersAndFilmConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OpticalFiltersAndFilmConfig>( "Camera/OpticalFiltersAndFilm" );
	}
};

#ifdef __OBJC__

// ============================================================================
// CameraOpticsPipeline: Zero-Alloc 4K Apple Silicon Metal Compute Stack
//   Uses ONE private MTLHeap holding a 1/4-res + 1/8-res + 1/16-res RG11B10Float
//   glare/halation/streak pyramid (~2.7 MiB @ 4K vs UE 5.9's ~160+ MiB!).
// ============================================================================
class CameraOpticsPipeline {
public:
	CameraOpticsPipeline() = default;

	bool initialize( ::engine::streaming::ResidentPrograms& programs, uint32_t width, uint32_t height,
					 std::string* errorOut = nullptr, uint32_t glarePyramidDivisor = 4u ) {
		id<MTLDevice> dev = programs.device();
		if ( glarePyramidDivisor < 2u || glarePyramidDivisor > 8u ) {
			setError( errorOut, "Invalid glare pyramid divisor" );
			return false;
		}
		if ( width < 4u || height < 4u ) {
			setError( errorOut, "CameraOpticsPipeline requires valid device, library, and dimensions >= 4" );
			return false;
		}
		device_ = dev;
		width_ = width;
		height_ = height;

		psoPrefilter_ = programs.request( @"cameraOpticsPrefilter", errorOut );
		psoBuildMipPyramid_ = programs.request( @"cameraOpticsBuildMipPyramid", errorOut );
		psoQuarterBokeh_ = programs.request( @"cameraOpticsQuarterBokeh", errorOut );
		psoGlareFused_ = programs.request( @"cameraOpticsGlareFused", errorOut );
		psoCompositeFull_ = programs.request( @"cameraOpticsComposite", errorOut,
				{ ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeExtendedModes, true ),
				  ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeCinemaLayers, true ) } );
		psoCompositeCinema_ = programs.request( @"cameraOpticsComposite", errorOut,
				{ ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeExtendedModes, false ),
				  ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeCinemaLayers, true ) } );
		psoCompositeLean_ = programs.request( @"cameraOpticsComposite", errorOut,
				{ ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeExtendedModes, false ),
				  ::engine::streaming::FunctionConstantSpec::makeBool( kCameraSpecializeCinemaLayers, false ) } );
		if ( psoPrefilter_ == nil || psoBuildMipPyramid_ == nil || psoQuarterBokeh_ == nil ||
			 psoGlareFused_ == nil || psoCompositeFull_ == nil || psoCompositeCinema_ == nil ||
			 psoCompositeLean_ == nil ) {
			return false;
		}

		const uint32_t qW = std::max( width_ / glarePyramidDivisor, 1u );
		const uint32_t qH = std::max( height_ / glarePyramidDivisor, 1u );
		const uint32_t eW = std::max( qW / 2u, 1u );
		const uint32_t eH = std::max( qH / 2u, 1u );

		auto makeDesc = []( MTLPixelFormat fmt, uint32_t w, uint32_t h ) -> MTLTextureDescriptor* {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.hazardTrackingMode = MTLHazardTrackingModeUntracked;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return d;
		};

		// Full-rate 32-bit/16-bit pyramid inside ONE private MTLHeap (~6.27 MiB @ 4K < 6.5 MiB budget!):
		//   texGlareQuarter_     (RG11B10F 1/4-res, 2.11 MiB) -> exact 16/16 raw HDR color
		//   texQuarterCoc_       (R16Float 1/4-res, 1.12 MiB) -> 16-px signed CoC / Split-Diopter
		//   texQuarterBokeh_     (RG11B10F 1/4-res, 2.11 MiB) -> 37-tap Nyquist polygonal anamorphic bokeh
		//   Wave-2 aliased slot  (~0.81 MiB max):
		//     - texBokehHalfPyramid_ (RG11B10F 1/8 + 1/16 2-mip, 0.81 MiB; dead after QuarterBokeh!)
		//     - texGlareCombined_    (RG11B10F 1/8-res, 0.62 MiB; written after QuarterBokeh!)
		MTLTextureDescriptor* dQCol = makeDesc( MTLPixelFormatRG11B10Float, qW, qH );
		MTLTextureDescriptor* dQCoc = makeDesc( MTLPixelFormatR16Float, qW, qH );
		MTLTextureDescriptor* dQBok = makeDesc( MTLPixelFormatRG11B10Float, qW, qH );
		MTLTextureDescriptor* dComb = makeDesc( MTLPixelFormatRG11B10Float, eW, eH );
		MTLTextureDescriptor* dHalfPyr =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
															   width:eW
															  height:eH
														   mipmapped:YES];
		dHalfPyr.mipmapLevelCount = std::min<NSUInteger>( 2u, dHalfPyr.mipmapLevelCount );
		dHalfPyr.storageMode = MTLStorageModePrivate;
		dHalfPyr.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		dHalfPyr.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		const MTLSizeAndAlign saQCol = [device_ heapTextureSizeAndAlignWithDescriptor:dQCol];
		const MTLSizeAndAlign saQCoc = [device_ heapTextureSizeAndAlignWithDescriptor:dQCoc];
		const MTLSizeAndAlign saQBok = [device_ heapTextureSizeAndAlignWithDescriptor:dQBok];
		const MTLSizeAndAlign saComb = [device_ heapTextureSizeAndAlignWithDescriptor:dComb];
		const MTLSizeAndAlign saHalfPyr = [device_ heapTextureSizeAndAlignWithDescriptor:dHalfPyr];

		auto alignUp = []( NSUInteger val, NSUInteger align ) noexcept -> NSUInteger {
			const NSUInteger a = std::max<NSUInteger>( align, 1u );
			return ( val + a - 1u ) & ~( a - 1u );
		};

		const NSUInteger offQCol = 0u;
		const NSUInteger offQCoc = alignUp( offQCol + saQCol.size, saQCoc.align );
		const NSUInteger offQBok = alignUp( offQCoc + saQCoc.size, saQBok.align );
		const NSUInteger combAlign = std::max<NSUInteger>( saComb.align, saHalfPyr.align );
		const NSUInteger offComb = alignUp( offQBok + saQBok.size, combAlign );
		const NSUInteger combSlotSize = std::max<NSUInteger>( saComb.size, saHalfPyr.size );
		const NSUInteger totalHeapBytes = alignUp( offComb + combSlotSize, 4096u );

		MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
		hd.type = MTLHeapTypePlacement;
		hd.storageMode = MTLStorageModePrivate;
		hd.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		hd.size = totalHeapBytes;
		glareHeap_ = [device_ newHeapWithDescriptor:hd];
		if ( glareHeap_ == nil ) {
			setError( errorOut, "Failed to allocate private MTLHeap for 1/4-res optics pyramid" );
			return false;
		}

		texGlareQuarter_ = [glareHeap_ newTextureWithDescriptor:dQCol offset:offQCol];
		texQuarterCoc_ = [glareHeap_ newTextureWithDescriptor:dQCoc offset:offQCoc];
		texQuarterBokeh_ = [glareHeap_ newTextureWithDescriptor:dQBok offset:offQBok];
		texGlareCombined_ = [glareHeap_ newTextureWithDescriptor:dComb offset:offComb];
		texBokehHalfPyramid_ = [glareHeap_ newTextureWithDescriptor:dHalfPyr offset:offComb];
		if ( texGlareQuarter_ == nil || texQuarterCoc_ == nil || texQuarterBokeh_ == nil ||
			 texGlareCombined_ == nil || texBokehHalfPyramid_ == nil ) {
			setError( errorOut, "Failed to sub-allocate optics pyramid textures from private MTLHeap" );
			return false;
		}

		bokehHalfMipCount_ =
			static_cast<uint32_t>( std::min<NSUInteger>( 2u, texBokehHalfPyramid_.mipmapLevelCount ) );
		for ( uint32_t lvl = 0u; lvl < 2u; ++lvl ) {
			texBokehHalfViews_[lvl] = nil;
		}
		for ( uint32_t lvl = 0u; lvl < bokehHalfMipCount_; ++lvl ) {
			texBokehHalfViews_[lvl] =
				[texBokehHalfPyramid_ newTextureViewWithPixelFormat:MTLPixelFormatRG11B10Float
														textureType:MTLTextureType2D
															 levels:NSMakeRange( lvl, 1u )
															 slices:NSMakeRange( 0u, 1u )];
			if ( texBokehHalfViews_[lvl] == nil ) {
				setError( errorOut, "Failed to allocate pre-built mip view for optics bokeh pyramid" );
				return false;
			}
		}

		heapAllocatedBytes_ = static_cast<size_t>( glareHeap_.size );
		logicalPyramidBytes_ = static_cast<size_t>( uint64_t( qW ) * qH * 10u + uint64_t( eW ) * eH * 4u );
		return true;
	}

	// Encodes the entire cinema optical + bokeh + filter + film pipeline in ONE 3-wave concurrent encoder!
	void encode( id<MTLCommandBuffer> cmd, const CameraOpticsGpuPacket& pkt, id<MTLTexture> texHdrIn,
				 id<MTLTexture> texDepthIn, id<MTLTexture> texDisplayOut,
				 MTLComputePassDescriptor* counters = nil ) const {
		if ( cmd == nil || texHdrIn == nil || texDepthIn == nil || texDisplayOut == nil ||
			 texDisplayOut == texHdrIn || texDisplayOut == texDepthIn ||
			 texHdrIn.width != width_ || texHdrIn.height != height_ ||
			 texDepthIn.width != width_ || texDepthIn.height != height_ ||
			 texDisplayOut.width != width_ || texDisplayOut.height != height_ ||
			 pkt.composite.width != width_ || pkt.composite.height != height_ ||
			 pkt.prefilter.dstWidth != texGlareQuarter_.width || pkt.prefilter.dstHeight != texGlareQuarter_.height ) {
			throw std::invalid_argument( "Mismatched camera packet, buffers or optical pyramid" );
		}
		auto* pass = counters ? counters : [MTLComputePassDescriptor computePassDescriptor];
		pass.dispatchType = MTLDispatchTypeConcurrent;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoderWithDescriptor:pass];
		if ( enc == nil ) {
			throw std::runtime_error( "Unable to encode camera optical stages" );
		}
		enc.label = @"Camera optics and film";

		const bool dofActive = ( ( pkt.composite.activeFlags & kOpticsFlagDof ) != 0u );

		// Wave 1: 4K HDR+Depth -> 1/4-res RG11B10F Color + R16F SignedCoC
		if ( pkt.needsQuarterPass ) {
			encodePrefilter( enc, pkt, texHdrIn, texDepthIn );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Wave 2: BokehMipPyramid -> QuarterBokeh (960x540), followed cleanly by GlareFused (480x270)
		// sharing the 1/8-res placement heap slot with zero extra heap blow-up!
		if ( dofActive ) {
			encodeBokehMipPyramid( enc, pkt, texHdrIn, texDepthIn );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			encodeQuarterBokeh( enc, pkt );
			if ( pkt.needsGlarePyramid ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			}
		}
		if ( pkt.needsGlarePyramid ) {
			encodeGlareFused( enc, pkt );
		}

		if ( dofActive || pkt.needsGlarePyramid ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Wave 3: Fused 4K Lens + Matte-Box Filters + Halation + Photochemical Film + Grain Composite
		encodeComposite( enc, pkt, texHdrIn, texDepthIn, texDisplayOut );
		[enc endEncoding];
	}

	// Individual wave encoders (also used for microsecond per-wave roofline telemetry).
	void encodePrefilter( id<MTLComputeCommandEncoder> enc, const CameraOpticsGpuPacket& pkt,
						  id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoPrefilter_];
		[enc setBytes:&pkt.prefilter length:sizeof( pkt.prefilter ) atIndex:0];
		[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:1];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texDepthIn atIndex:1];
		[enc setTexture:texGlareQuarter_ atIndex:2];
		[enc setTexture:texQuarterCoc_ atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.prefilter.dstWidth + 15u ) / 16u,
											   ( pkt.prefilter.dstHeight + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeBokehMipPyramid( id<MTLComputeCommandEncoder> enc, const CameraOpticsGpuPacket& pkt,
								id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn ) const noexcept {
		if ( enc == nil || bokehHalfMipCount_ == 0u || texBokehHalfViews_[0] == nil ) {
			return;
		}
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		const uint32_t eW = static_cast<uint32_t>( texBokehHalfViews_[0].width );
		const uint32_t eH = static_cast<uint32_t>( texBokehHalfViews_[0].height );

		CameraOpticsPrefilterUniforms mp0 = pkt.prefilter;
		mp0.srcWidth = pkt.prefilter.dstWidth;
		mp0.srcHeight = pkt.prefilter.dstHeight;
		mp0.dstWidth = eW;
		mp0.dstHeight = eH;
		mp0.pad0 = 0u;
		[enc setComputePipelineState:psoBuildMipPyramid_];
		[enc setBytes:&mp0 length:sizeof( mp0 ) atIndex:0];
		[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:1];
		[enc setTexture:texGlareQuarter_ atIndex:0];
		[enc setTexture:texQuarterCoc_ atIndex:1];
		[enc setTexture:texBokehHalfViews_[0] atIndex:2];
		[enc setTexture:texHdrIn atIndex:3];
		[enc setTexture:texDepthIn atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( ( eW + 15u ) / 16u, ( eH + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];

		if ( bokehHalfMipCount_ >= 2u && texBokehHalfViews_[1] != nil ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			const uint32_t sW = static_cast<uint32_t>( texBokehHalfViews_[1].width );
			const uint32_t sH = static_cast<uint32_t>( texBokehHalfViews_[1].height );
			CameraOpticsPrefilterUniforms mp1 = mp0;
			mp1.srcWidth = eW;
			mp1.srcHeight = eH;
			mp1.dstWidth = sW;
			mp1.dstHeight = sH;
			mp1.pad0 = 1u;
			[enc setComputePipelineState:psoBuildMipPyramid_];
			[enc setBytes:&mp1 length:sizeof( mp1 ) atIndex:0];
			[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:1];
			[enc setTexture:texBokehHalfViews_[0] atIndex:0];
			[enc setTexture:texQuarterCoc_ atIndex:1];
			[enc setTexture:texBokehHalfViews_[1] atIndex:2];
			[enc setTexture:texHdrIn atIndex:3];
			[enc setTexture:texDepthIn atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( ( sW + 15u ) / 16u, ( sH + 7u ) / 8u, 1u )
				threadsPerThreadgroup:tg];
		}
	}

	void encodeQuarterBokeh( id<MTLComputeCommandEncoder> enc,
							 const CameraOpticsGpuPacket& pkt ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoQuarterBokeh_];
		[enc setBytes:&pkt.prefilter length:sizeof( pkt.prefilter ) atIndex:0];
		[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:1];
		[enc setTexture:texGlareQuarter_ atIndex:0];
		[enc setTexture:texQuarterCoc_ atIndex:1];
		[enc setTexture:texQuarterBokeh_ atIndex:2];
		[enc setTexture:texBokehHalfPyramid_ atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.prefilter.dstWidth + 15u ) / 16u,
											   ( pkt.prefilter.dstHeight + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeGlareFused( id<MTLComputeCommandEncoder> enc, const CameraOpticsGpuPacket& pkt ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoGlareFused_];
		[enc setBytes:&pkt.blurEighth length:sizeof( pkt.blurEighth ) atIndex:0];
		[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:1];
		[enc setTexture:texGlareQuarter_ atIndex:0];
		[enc setTexture:texGlareCombined_ atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.blurEighth.dstWidth + 15u ) / 16u,
											   ( pkt.blurEighth.dstHeight + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeComposite( id<MTLComputeCommandEncoder> enc, const CameraOpticsGpuPacket& pkt,
						  id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn,
						  id<MTLTexture> texDisplayOut ) const noexcept {
		const uint32_t flags = pkt.composite.activeFlags;
		const uint32_t transferMode = static_cast<uint32_t>( pkt.composite.filmMatRow0.w + 0.5f );
		const bool needsExtended =
			( ( flags & ( kOpticsFlagSplitDiopter | kOpticsFlagIrUv | kOpticsFlagMonochromeStock ) ) != 0u ) ||
			( pkt.composite.camUpAndEdr.w > 1.001f ) || ( pkt.composite.sunDirAndSpace.w > 0.5f ) ||
			( ( ( flags & kOpticsFlagFilmStock ) != 0u ) &&
			  ( transferMode == kFilmTransferArriLogC4 || transferMode == kFilmTransferRedIPP2 ) );
		const bool needsCinema =
			( ( flags & ( kOpticsFlagDof | kOpticsFlagPolarizer | kOpticsFlagGraduatedNd | kOpticsFlagColorGel |
						  kOpticsFlagDiffusion | kOpticsFlagStreakStar | kOpticsFlagHalation ) ) != 0u );

		id<MTLComputePipelineState> pso =
			needsExtended ? psoCompositeFull_ : ( needsCinema ? psoCompositeCinema_ : psoCompositeLean_ );

		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:pso];
		[enc setBytes:&pkt.composite length:sizeof( pkt.composite ) atIndex:0];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texDepthIn atIndex:1];
		[enc setTexture:texQuarterBokeh_ atIndex:2];
		[enc setTexture:texGlareCombined_ atIndex:3];
		[enc setTexture:texDisplayOut atIndex:4];
		[enc setTexture:texQuarterCoc_ atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.composite.width + 15u ) / 16u,
											   ( pkt.composite.height + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	[[nodiscard]] size_t heapAllocatedBytes() const noexcept { return heapAllocatedBytes_; }
	[[nodiscard]] size_t logicalPyramidBytes() const noexcept { return logicalPyramidBytes_; }
	[[nodiscard]] id<MTLTexture> quarterCocTexture() const noexcept { return texQuarterCoc_; }
	[[nodiscard]] id<MTLTexture> glareQuarterTexture() const noexcept { return texGlareQuarter_; }
	[[nodiscard]] id<MTLTexture> glareCombinedTexture() const noexcept { return texGlareCombined_; }
	[[nodiscard]] id<MTLTexture> quarterBokehTexture() const noexcept { return texQuarterBokeh_; }

private:
	static void setError( std::string* errOut, const std::string& msg ) {
		if ( errOut != nullptr ) {
			*errOut = msg;
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoPrefilter_ = nil;
	id<MTLComputePipelineState> psoBuildMipPyramid_ = nil;
	id<MTLComputePipelineState> psoQuarterBokeh_ = nil;
	id<MTLComputePipelineState> psoGlareFused_ = nil;
	id<MTLComputePipelineState> psoCompositeFull_ = nil;
	id<MTLComputePipelineState> psoCompositeCinema_ = nil;
	id<MTLComputePipelineState> psoCompositeLean_ = nil;
	id<MTLHeap> glareHeap_ = nil;
	id<MTLTexture> texGlareQuarter_ = nil;
	id<MTLTexture> texQuarterCoc_ = nil;
	id<MTLTexture> texQuarterBokeh_ = nil;
	id<MTLTexture> texGlareCombined_ = nil;
	id<MTLTexture> texBokehHalfPyramid_ = nil;
	id<MTLTexture> texBokehHalfViews_[2] = { nil, nil };
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t bokehHalfMipCount_ = 0u;
	size_t heapAllocatedBytes_ = 0u;
	size_t logicalPyramidBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::camera
