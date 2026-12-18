#pragma once
// The same dry surface description travels from Maya to CPU and Metal.
// Coating and sheen are authored. Liquid charge is a separate observation.
#ifdef __METAL_VERSION__
namespace orra::stockroom {
#else
#include <cstdint>
namespace orra::stockroom {
#endif
enum Feature : unsigned {
	SpecularIOR,
	Anisotropy,
	Metalness,
	Coat,
	CoatIOR,
	CoatRoughness,
	Sheen,
	SheenRoughness,
	ThinWalled,
	Transmission,
	TransmissionDepthCm,
	ThicknessCm,
	ThinFilmIOR,
	ThinFilmNm,
	Subsurface,
	SubsurfaceScale,
	EndsPerCm,
	PicksPerCm,
	WarpTex,
	WeftTex,
	NapMm,
	Features
};
enum class Section : unsigned { SurfaceHeight, OpticalThickness };
struct Chart {
	unsigned authored;
	Section section;
	unsigned coatSharesRoughness;
	unsigned reserved;
	float widthCm, heightCm, spanCm, coverage;
	float values[Features];
	unsigned padding[3];
	bool has( Feature f ) const {
		return unsigned( f ) < Features && ( authored & ( 1u << unsigned( f ) ) ) != 0;
	}
	// Callers choose policy for missing fields. In particular an authored
	// zero transmission must remain zero even on a transparent support.
	float orElse( Feature f, float absent ) const { return has( f ) ? values[unsigned( f )] : absent; }
	float coatRoughness( float localRoughness, float absent ) const {
		return coatSharesRoughness ? localRoughness : orElse( CoatRoughness, absent );
	}
	float heightCmAt( float reading ) const {
		return section == Section::SurfaceHeight ? reading * spanCm : 0.f;
	}
	float opticalCmAt( float reading ) const {
		return section == Section::OpticalThickness ? reading * spanCm : 0.f;
	}
};
static_assert( sizeof( Chart ) == 128 );
} // namespace orra::stockroom
