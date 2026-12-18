#pragma once
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
using M4 = float4x4;
using V4 = float4;
#else
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
#endif
// ORR2 arm surfaces and NH01 share side codes. Keep the rigid row
// strictly between the fixed sleeve (-1) and all glove keys (-2-k).
inline float mountRow() {
	return -1.5f;
}
inline bool mountChart( V4 uv ) {
	return ( uv.w == 1.f || uv.w == 2.f ) && uv.z == mountRow();
}
inline bool gloveChart( V4 uv ) {
	return ( uv.w == 1.f || uv.w == 2.f ) && uv.z <= -2.f;
}

// Bin the full resident district in local centimetres. A fixture is present
// in every tile that its radius overlaps. No top-N changes at tile edges.
#ifdef __METAL_VERSION__
constant int
#else
inline constexpr int LightGridSide = 128, LightPitchCm = 512;
inline constexpr int
#endif
	LightReachCm = 1250,
	// Skull-local centimetres. Covers the brow, temples and crown.
	CrownSide = 64, CrownCm = 32, CrownBaseCm = 140, LengthsCm = 96, LengthsBaseCm = 78, WindowReachCm = 3200;

inline float lightFalloff( float t ) {
	if ( t <= 0.f )
		return 1.f;
	if ( t >= 1.f )
		return 0.f;
	return 1.f - t * t * ( 3.f - 2.f * t );
}
// Distance between fixture and eye, positive when the light is above.
// Feather inside the height limits, over several 16 cm choir treads.
inline float gasHeightGain( float dz ) {
	return lightFalloff( ( dz - 250.f ) / 160.f ) * lightFalloff( ( -dz - 97.f ) / 128.f );
}
// The simulation evaluates the same attenuation as the shader. Visibility
// comes from the streamed solids on CPU and the depth projection on GPU.
inline float windowPower( float distanceCm, float cosine, float edge ) {
	if ( cosine <= 0.f || distanceCm <= 0.f )
		return 0.f;
	float fade = lightFalloff( ( edge - .67f ) / .33f ) *
				 lightFalloff( ( distanceCm - 2300.f ) / ( WindowReachCm - 2300.f ) );
	return cosine * fade * 3100000.f / ( distanceCm * distanceCm + 650000.f );
}
// Projector coordinates are square NDC. The reciprocal depth of a
// plane is affine there, even with the reversed-Z depth range.
#ifdef __METAL_VERSION__
constant float
#else
inline constexpr float
#endif
	WindowNearCm = 28.f,
	WindowFarCm = 3500.f, WindowScale = .84f;

inline float windowDepthSlope( float normalProjection, float planeDotCm ) {
	if ( planeDotCm > -.01f && planeDotCm < .01f )
		return 0.f;
	return ( WindowNearCm * WindowFarCm / ( ( WindowFarCm - WindowNearCm ) * WindowScale ) ) *
		   normalProjection / planeDotCm;
}

// This broad art direction term must not react to self-shadowing or
// the occlusion of a different light by a moving object.
inline float windowLampGain( float unshadowedPower ) {
	return .55f + .45f * lightFalloff( unshadowedPower / .42f );
}
// Known before drawing. A shader can discard impossible material branches
// without changing either the light model or the order of the triangles.
enum SurfaceDomain : unsigned { StreetDomain, CharacterDomain, ComplexionDomain, CastDomain, SurfaceDomains };
// These select the vertex function for whole paths. No per-frame
// change of draw order, even as the support comes under load.
enum RibbonMotion : unsigned { RibbonRear, RibbonSupport, RibbonFree, RibbonModes };
// See Temple.h for the root pin, exact pigment address, arc and guide.
// No position, width, tangent or colour quantisation.
struct FibreKnot {
	V4 p;
	float tangent[3];
	unsigned dyeAndRoot;
};
static_assert( sizeof( FibreKnot ) == 32 );
// Four original lid curves in skull-local cm. In each pair the lower
// precedes the upper. Positive Y comes first, as in the source take.
struct LidFrame {
	V4 line[4][41];
	V4 rotation[2][3]; // columns of NP01 globe rotation
	V4 axis[2];		   // pupil direction from Blender globe pivot
	V4 film[2];		   // freshness, rise in mm, aperture in mm, reserved
};
static_assert( sizeof( LidFrame ) == 174 * 16 );
// One radial section carried by a triangle of the finished backing.
// The first four indices in the span sample its independent corners.
// A thread accepts local strain. A full piping cord turns with the
// backing as a single section, keeping the filler round through shear.
enum StitchProfile : unsigned short { LaidThread, RolledPiping };
struct StitchTie {
	unsigned first;
	unsigned short count;
	StitchProfile profile;
	unsigned a, b, c;
	float s, t, heightCm;
};
static_assert( sizeof( StitchTie ) == 32 );
// Optional intermediate stitch. At rest the measured material point
// coincides with the first third of the chord to the neighbouring ring.
struct StitchBridge {
	unsigned other, a, b, c;
	float s, t, heightCm, travelCm;
};
static_assert( sizeof( StitchBridge ) == 32 );
struct SurfacePin {
	unsigned site, a, b, c;
	V4 seat; // barycentrics u,v, signed height in cm, slip fraction
};
static_assert( sizeof( SurfacePin ) == 32 );
// One instance per Blender fibre. Each ring carries all four submitted
// sites in centimetres, in root to tip order. No rest-space stand-ins.
struct Lash {
	unsigned row[5][4];
	V4 pigment;
};
static_assert( sizeof( Lash ) == 96 );
struct LashSeed {
	unsigned guide, adjacent;
	float width, uptake;
	V4 style; // axial scale, root blend, outward curl and lateral splay (cm)
	V4 root;  // local offset (cm), reserved
	unsigned leader;
	float gathering; // maximum convergence along the last third
	float spread;	 // terminal divergence (cm)
	float lift;		 // extra upward curvature in the follicle frame (cm)
};
static_assert( sizeof( LashSeed ) == 64 );
// The source head uses positive Y for Blender R and negative Y for L.
// NTF5 0..32 and their skeletal controls 33..55 share one sparse stream.
// Cm / 10000 for translation, signed 1/8192 for unit normal differences.
struct FaceDelta {
	short x, y, z, layer;
	short nx, ny, nz, pad;
};
static_assert( sizeof( FaceDelta ) == 16 );
// 56..59 upper and lower lash turns, then local fitted contact.
enum { ContactLead = 60, ContactBands = 44, FaceChannels = ContactLead + ContactBands };
struct FacePose {
	V4 channel[FaceChannels / 4];
	V4 globe[2]; // relative XYZW rotations from this tick's NP01 pupil
	V4 stress;	 // gathered brow, anatomical L/R orbital pressure, lip tension
	V4 gate;	 // active, R and L protective closure, focus
};

struct CollarPose {
	// Recorded skull basis transported on the two lower links.
	M4 root, bend;
	V4 swing[2]; // hinge rotation in skull space
	V4 stone[2]; // posed stone centres in facing cm
};
static_assert( sizeof( CollarPose ) == 192 );
struct NeckPose {
	V4 spin[7], dual[7];
	V4 weights;		 // x = garment / cervical influence
	M4 transport[4]; // recorded pelvis, chest and two shoulder frames to live actor cm
	V4 skirt[48];	 // xyz hanging guides, w six ClothSupport records
	FacePose face;
	CollarPose collar;
	M4 carried;
};
struct NeckFrames {
	NeckPose now, prev;
};
struct NeckSite {
	V4 restore, lower, upper;
};
struct Pose {
	M4 clip;
	M4 model;
	M4 bones[18];
	V4 eyes;  // camera xyz, focal distance in pixels
	V4 frame; // take sample, sample stride, effort, flush
	V4 muscle[28];
	V4 stress; // shared expression pressure in the portrait shader
};
// Additional per-frame shadow data. Keep the shared view under Metal's
// 4 KiB inline byte limit. Only fragment stages need these transforms.
struct KilnCloud {
	V4 bounds;	 // Local cm. A zero radius disables the volume.
	V4 steam[4]; // centre and normalized lifetime
};
#ifdef __METAL_VERSION__
constant float KilnBaseRadiusCm = 6.9f;
#else
inline constexpr float KilnBaseRadiusCm = 6.9f;
#endif
inline float kilnRadius( float age ) {
	return KilnBaseRadiusCm + age * ( 36.f - 11.f * age );
}
struct LightBranch {
	V4 sphere;
	V4 node[9];
};
struct StrikeLight {
	M4 projection;
	V4 incident, cloud, source, shape, footprint;
	LightBranch branch[12];
	V4 angular[8]; // compact lightning plume directions and visible solid angle/pi
};
struct LocalShadows {
	V4 weather; // outdoor horizontal wind m/s, sleet and snow
	StrikeLight strike;
	KilnCloud kiln;
	unsigned lampIDs[6]; // ordinals in both City::lights and the district gas depth atlas
	unsigned fixtureCount;
	unsigned serviceOffset; // float index for linked glass, zero for authored output
	M4 other, moon, window;
	V4 weights;			   // gas weights, local moon and window strengths
	V4 hair;			   // xy directional gains, z fibre diffuse return, w portrait diffuse return
	V4 optics[6], beam[6]; // selected aperture spectra, axes and angular response
};
// The display grid is fixed. The offset describes the location of this
// exposure's sample in display pixels with positive Y down.
struct TemporalGate {
	V4 planes;
	V4 sampleOffsetPx;
	V4 contactRadius; // xy radii (cm), zw projected bounds (px)
	V4 contactResponse; // xy depth rejection interval (cm), z horizon bias, w strength
	V4 contactFade; // xy distance (cm), zw defocus radius (px)
};
struct View {
	Pose now, prev;
	M4 sun, moon, windowShadow;
	V4 windowSource, windowTint; // xyz, relative output and linear colour, half-width in cm
	V4 bolt;					 // unit axis from the local receiver toward the discharge, green air radiance
	V4 moonDirection;			 // xyz lunar axis, w precipitation from the shared weather sample
	V4 direct;					 // directional RGB and overcast fraction
	V4 climate;					 // daylight, fog, persistent wetness and snow cover
	V4 rainSigma;				 // unresolved extinction at four distances, m^-1
	V4 light[6];
	V4 viewport;	// size, history weight, lens aperture in pixels*cm
	V4 originDelta; // current origin minus previous rendered origin in cm
	float radius[8], priorRadius[8];
	V4 strandLod; // density, diagnostic, camera jitter delta (UV)
	V4 focus;	  // focal depth in cm, iris aperture, exposure, change since submitted pulse
};
// Per-instance simulation output. Each species defines the physical
// quantities in these channels. Neither projection nor light owns a clock.
struct BodyLoad {
	V4 pressure, strain;
	// Local motor loss and structural change. Every species defines its own four
	// axes. Preserve both samples for visibility, velocity and shadow passes.
	V4 impairment{}, loss{};
};
struct Joints {
	M4 now[4], prev[4];
	V4 info; // x = active local links, y = action ID
	V4 tissue, priorTissue;
	BodyLoad load, priorLoad;
	V4 response, priorResponse; // Cheek lift, chest, blindfold lag and gaze or lid motion
};
struct Object {
	M4 model, prior; // prior includes the previous origin when valid
	V4 state;		 // X scenery 0, Nell 1, cast 2. Y echo. Street Z 0 static, -1 reset rigid, +1 moving rigid.
			  // W selects bell, liquid base or the attached liquid on a rigid member.
	Joints joints;
	V4 exposure{}, absorbed{};
};
#ifndef __METAL_VERSION__
static_assert( sizeof( LocalShadows ) < 4096 );
static_assert( sizeof( View ) % 16 == 0 && sizeof( View ) < 4096 && sizeof( NeckFrames ) < 4096 );
}

namespace game::orra::runtime {

struct SharedConfig {
	int32_t lightGridSide = ::orra::LightGridSide;
	int32_t lightPitchCm = ::orra::LightPitchCm;
	int32_t lightReachCm = ::orra::LightReachCm;
	int32_t crownSide = ::orra::CrownSide;
	int32_t crownCm = ::orra::CrownCm;
	int32_t crownBaseCm = ::orra::CrownBaseCm;
	int32_t lengthsCm = ::orra::LengthsCm;
	int32_t lengthsBaseCm = ::orra::LengthsBaseCm;
	int32_t windowReachCm = ::orra::WindowReachCm;
	float windowNearCm = ::orra::WindowNearCm;
	float windowFarCm = ::orra::WindowFarCm;
	float windowScale = ::orra::WindowScale;
	float kilnBaseRadiusCm = ::orra::KilnBaseRadiusCm;

	[[nodiscard]] static ::engine::core::ConfigResult<SharedConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		SharedConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.lightGridSide = r.requireInt( "light_grid_side", 16, 1024 );
		cfg.lightPitchCm = r.requireInt( "light_pitch_cm", 64, 4096 );
		cfg.lightReachCm = r.requireInt( "light_reach_cm", 100, 10000 );
		cfg.crownSide = r.requireInt( "crown_side", 16, 256 );
		cfg.crownCm = r.requireInt( "crown_cm", 8, 256 );
		cfg.crownBaseCm = r.requireInt( "crown_base_cm", 50, 300 );
		cfg.lengthsCm = r.requireInt( "lengths_cm", 16, 512 );
		cfg.lengthsBaseCm = r.requireInt( "lengths_base_cm", 10, 250 );
		cfg.windowReachCm = r.requireInt( "window_reach_cm", 200, 20000 );
		cfg.windowNearCm = r.requireFloat( "window_near_cm", 1.f, 500.f );
		cfg.windowFarCm = r.requireFloat( "window_far_cm", 200.f, 50000.f );
		cfg.windowScale = r.requireFloat( "window_scale", 0.1f, 4.f );
		cfg.kilnBaseRadiusCm = r.requireFloat( "kiln_base_radius_cm", 0.5f, 100.f );
		if ( cfg.lightPitchCm < 1 || ( cfg.lightPitchCm & ( cfg.lightPitchCm - 1 ) ) != 0 )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "light_pitch_cm",
					"Expected a power of two for signed light cell addressing" );
		// Only the grid extents and reciprocal pitch travel in the buffer.
		// The other values are shared by native code and the compiled Metal
		// functions. Refuse a mismatched library before either side can draw.
		auto compiled = [&]( bool match, const char* field ) {
			if ( !match )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, field,
						"Value differs from the compiled Shared.h material or projection constant" );
		};
		compiled( cfg.lightReachCm == ::orra::LightReachCm, "light_reach_cm" );
		compiled( cfg.crownSide == ::orra::CrownSide, "crown_side" );
		compiled( cfg.crownCm == ::orra::CrownCm, "crown_cm" );
		compiled( cfg.crownBaseCm == ::orra::CrownBaseCm, "crown_base_cm" );
		compiled( cfg.lengthsCm == ::orra::LengthsCm, "lengths_cm" );
		compiled( cfg.lengthsBaseCm == ::orra::LengthsBaseCm, "lengths_base_cm" );
		compiled( cfg.windowReachCm == ::orra::WindowReachCm, "window_reach_cm" );
		compiled( cfg.windowNearCm == ::orra::WindowNearCm, "window_near_cm" );
		compiled( cfg.windowFarCm == ::orra::WindowFarCm, "window_far_cm" );
		compiled( cfg.windowScale == ::orra::WindowScale, "window_scale" );
		compiled( cfg.kilnBaseRadiusCm == ::orra::KilnBaseRadiusCm, "kiln_base_radius_cm" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<SharedConfig>( std::move( status ).error() );
		return ::engine::core::configOk<SharedConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const SharedConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<SharedConfig>( "Runtime/Shared" );
	}
};

} // namespace game::orra::runtime
#endif
