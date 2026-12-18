#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Touchdown.hpp"
#include "Game/Physics/TravelTrace.hpp"
#include "Game/Combat/CombatSample.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Game/Characters/Locomotion/MotionEvents.hpp"
#include "Game/Characters/Garments/Fingers.hpp"
#include "Game/Characters/Nell/StrandFrame.h"
#include "Game/Characters/Nell/Temple.h"
#include "Game/Characters/Garments/SettingStudy.hpp"
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Characters/Locomotion/Perception.hpp"
#include "Game/Characters/Nell/EyeStudy.hpp"
#include "Game/Characters/Locomotion/Recovery.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include "Game/City/Exposure.hpp"
#include <cmath>
#include <memory>
#include <string_view>

namespace game::orra::characters::nell {

struct RigConfig {
	float capsuleRadiusCm = 28.f;
	float jumpClearanceCm = 172.f;
	float crouchHeadroomMinCm = 141.f;
	float crouchHeadroomMaxCm = 169.f;
	float crouchProbeRadiusCm = 71.f;
	float sprintSpeedCmps = 540.f;
	float dashSpeedCmps = 720.f;
	uint32_t dashCommitTicks = 115u;
	float dashTurnLimitDeg = 22.5f;
	float dashProbeDistanceCm = 2.f;
	uint32_t dashProbeTicks = 30u;
	// Dot threshold is relative to the incoming velocity. Facing is
	// checked separately only for the forward running long jump.
	float dashAlignment() const {
		return std::cos( dashTurnLimitDeg * float( M_PI / 180. ) );
	}
	float stairWalkSpeedCmps = 64.f;
	float jumpForceMin = 0.34f;
	float jumpCapacityLow = 0.13f;
	float jumpCapacityHigh = 0.85f;
	float dashJumpMinSpeedCmps = 260.f;
	uint32_t listeningLoopTicks = 960u;

	[[nodiscard]] static constexpr RigConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<RigConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RigConfig cfg{};
		cfg.capsuleRadiusCm = r.requireFloat( "capsule_radius_cm", 5.f, 120.f );
		cfg.jumpClearanceCm = r.requireFloat( "jump_clearance_cm", 100.f, 300.f );
		cfg.crouchHeadroomMinCm = r.requireFloat( "crouch_headroom_min_cm", 60.f, 250.f );
		cfg.crouchHeadroomMaxCm = r.requireFloat( "crouch_headroom_max_cm", 80.f, 260.f );
		cfg.crouchProbeRadiusCm = r.requireFloat( "crouch_probe_radius_cm", 10.f, 200.f );
		cfg.sprintSpeedCmps = r.requireFloat( "sprint_speed_cmps", 50.f, 2000.f );
		cfg.dashSpeedCmps = r.requireFloat( "dash_speed_cmps", 50.f, 3000.f );
		cfg.dashCommitTicks = r.requireUint( "dash_commit_ticks", 1u, 1200u );
		cfg.dashTurnLimitDeg = r.requireFloat( "dash_turn_limit_deg", .1f, 90.f );
		cfg.dashProbeDistanceCm = r.requireFloat( "dash_probe_distance_cm", .1f, 50.f );
		cfg.dashProbeTicks = r.requireUint( "dash_probe_ticks", 1u, 120u );
		cfg.stairWalkSpeedCmps = r.requireFloat( "stair_walk_speed_cmps", 10.f, 500.f );
		cfg.jumpForceMin = r.requireFloat( "jump_force_min", 0.f, 1.f );
		cfg.jumpCapacityLow = r.requireFloat( "jump_capacity_low", 0.f, 1.f );
		cfg.jumpCapacityHigh = r.requireFloat( "jump_capacity_high", 0.f, 1.f );
		cfg.dashJumpMinSpeedCmps = r.requireFloat( "dash_jump_min_speed_cmps", 0.f, 2000.f );
		cfg.listeningLoopTicks = r.requireUint( "listening_loop_ticks", 1u, 100000u );
		if ( r.ok() && cfg.crouchHeadroomMinCm >= cfg.crouchHeadroomMaxCm ) {
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "crouch_headroom_min_cm",
					"crouch_headroom_min_cm must be strictly less than crouch_headroom_max_cm" );
		}
		if ( r.ok() && cfg.jumpCapacityLow >= cfg.jumpCapacityHigh ) {
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "jump_capacity_low",
					"jump_capacity_low must be strictly less than jump_capacity_high" );
		}
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<RigConfig>( std::move( status ).error() );
		return ::engine::core::configOk<RigConfig>( cfg );
	}
};

struct StrandMotionConfig;
struct SkinFilmConfig {
	float foldSmoothMin = 0.19f;
	float foldSmoothMax = 1.24f;
	float poreRateFace = 10.2f;
	float poreRateDigit = 11.7f;
	float poreRateWitness = 8.45f;
	float poreRateCere = 6.1f;
	float capRateHuman = 4.76f;
	float capRateOther = 2.94f;
	float capRadius = 0.211f;
	float depositCapFace = 0.27f;
	float depositCapHuman = 0.22f;
	float depositCapOther = 0.78f;
	::engine::core::ConfigVec3 wetDarkenRgb{ 0.19f, 0.22f, 0.24f };
	::engine::core::ConfigVec3 depositDarkenRgb{ 0.85f, 0.881f, 0.912f };
	float roughnessMin = 0.173f;
	float roughnessMax = 0.924f;
	float wetCoatBase = 0.65f;
	float wetCoatDropGain = 0.18f;
	float wetWidthBase = 0.187f;
	float wetWidthDropShift = 0.045f;
	float gritScatterLoss = 0.19f;
	// Effective finish under resolved and unresolved water. Lip relief scales
	// the fitted chart slopes only, leaving its moving surface and aperture intact.
	float complexionFilmGain = 1.44f;
	float wetSkinWidthGain = 0.152f;
	float wetCapWidth = 0.238f;
	float wetCapCoverage = 0.83f;
	float lipLineRelief = 1.0f;
	float lipFilmWidthScale = 1.0f;
	float rainLipWidth = 0.219f;
	float rainLipFullWidth = 0.18f;

	[[nodiscard]] static constexpr SkinFilmConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<SkinFilmConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SkinFilmConfig cfg{};
		cfg.foldSmoothMin = r.requireFloat( "fold_smooth_min", 0.f, 10.f );
		cfg.foldSmoothMax = r.requireFloat( "fold_smooth_max", 0.01f, 20.f );
		cfg.poreRateFace = r.requireFloat( "pore_rate_face", 0.1f, 100.f );
		cfg.poreRateDigit = r.requireFloat( "pore_rate_digit", 0.1f, 100.f );
		cfg.poreRateWitness = r.requireFloat( "pore_rate_witness", 0.1f, 100.f );
		cfg.poreRateCere = r.requireFloat( "pore_rate_cere", 0.1f, 100.f );
		cfg.capRateHuman = r.requireFloat( "cap_rate_human", 0.1f, 100.f );
		cfg.capRateOther = r.requireFloat( "cap_rate_other", 0.1f, 100.f );
		cfg.capRadius = r.requireFloat( "cap_radius", 0.01f, 1.f );
		cfg.depositCapFace = r.requireFloat( "deposit_cap_face", 0.f, 1.f );
		cfg.depositCapHuman = r.requireFloat( "deposit_cap_human", 0.f, 1.f );
		cfg.depositCapOther = r.requireFloat( "deposit_cap_other", 0.f, 1.f );
		cfg.wetDarkenRgb = r.requireVec3( "wet_darken_rgb", 0.f, 1.f );
		cfg.depositDarkenRgb = r.requireVec3( "deposit_darken_rgb", 0.f, 1.f );
		cfg.roughnessMin = r.requireFloat( "roughness_min", 0.f, 1.f );
		cfg.roughnessMax = r.requireFloat( "roughness_max", 0.f, 1.f );
		cfg.wetCoatBase = r.requireFloat( "wet_coat_base", 0.f, 1.f );
		cfg.wetCoatDropGain = r.requireFloat( "wet_coat_drop_gain", 0.f, 1.f );
		cfg.wetWidthBase = r.requireFloat( "wet_width_base", 0.f, 1.f );
		cfg.wetWidthDropShift = r.requireFloat( "wet_width_drop_shift", 0.f, 1.f );
		cfg.gritScatterLoss = r.requireFloat( "grit_scatter_loss", 0.f, 1.f );
		cfg.complexionFilmGain = r.requireFloat( "complexion_film_gain", 0.0f, 4.0f );
		cfg.wetSkinWidthGain = r.requireFloat( "wet_skin_width_gain", 0.0f, 2.0f );
		cfg.wetCapWidth = r.requireFloat( "wet_cap_width", 0.02f, 1.0f );
		cfg.wetCapCoverage = r.requireFloat( "wet_cap_coverage", 0.0f, 1.0f );
		cfg.lipLineRelief = r.requireFloat( "lip_line_relief", 0.0f, 3.0f );
		cfg.lipFilmWidthScale = r.requireFloat( "lip_film_width_scale", 0.5f, 3.0f );
		cfg.rainLipWidth = r.requireFloat( "rain_lip_width", 0.02f, 1.0f );
		cfg.rainLipFullWidth = r.requireFloat( "rain_lip_full_width", 0.02f, 1.0f );
		if ( r.ok() && cfg.foldSmoothMin >= cfg.foldSmoothMax )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "fold_smooth_min",
					"fold bounds must increase" );
		if ( r.ok() && cfg.rainLipFullWidth > cfg.rainLipWidth )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "rain_lip_full_width",
					"flooded lip roughness cannot exceed the isolated drops" );
		if ( r.ok() && cfg.wetWidthBase <= cfg.wetWidthDropShift )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "wet_width_drop_shift",
					"wet lobe width must stay positive" );
		if ( r.ok() && cfg.roughnessMin >= cfg.roughnessMax ) {
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "roughness_min",
					"roughness_min must be strictly less than roughness_max" );
		}
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<SkinFilmConfig>( std::move( status ).error() );
		return ::engine::core::configOk<SkinFilmConfig>( cfg );
	}
};

} // namespace game::orra::characters::nell

namespace orra {
struct CharacterSetup;
struct DressPose;
struct ThoraxPose;
class City;
class Cast;
struct StrandStudy;
struct FilmTracks;
namespace combat {
struct ReceivingSkin;
class ForcePath;
} // namespace combat

class Rig {
public:
	Rig();
	// A clean restart inherits fatigue without a live contact, motion or momentum credit.
	explicit Rig( const Recovery& saved );
	Rig( const Recovery& saved, const CharacterSetup& settings );
	Recovery recovery() const;
	const impact::Injuries& injuries() const;
	const weather::Coating& surface() const;
	void surfaceTracks( FilmTracks& tracks ) const;
	V4 clothWater() const;
	struct Drain {
		uint64_t serial{};
		double kg{};
	};
	Drain runoff() const;
	float clothGrip( float drop, bool lining ) const;
	double supportedMassKg() const;
	const physics::Touchdown& touchdown() const;
	const physics::travel::Stops& wallStops() const;
	const combat::ForcePath& forcePath() const;
	float verticalCmps() const;
	const impact::Events& injuryEvents() const;
	combat::GuardImpact guardImpact() const;
	float pathCapacity( int path ) const;
	V3 position{};
	float yaw = 0, phase = 0, speed = 0, breath = 0, flush = 0;
	float yokeWeight = 1;
	// Recorded actor space to live actor space. Pelvis, chest and sleeve heads.
	M4 transport[4]{};
	// Bind cm -> facing cm. Apply heading and world offset once after skinning.
	// Seat, chest, head, L/R arm triples, L/R leg triples, neck, lumbar, ribs.
	M4 bones[18]{};
	// Separate part 8 from the wrist. The palm stays articulated while
	// the costume supports the object, including in both render histories.
	M4 carried = matrix_identity_float4x4;
	bool evading() const;
	bool gearReady() const;
	bool gearStowed() const;
	bool changingGear() const;
	V4 muscles[28]{};
	// Bind-space cm before the seat transform. Three rows at Z=70,50,30
	// hang below a fixed waist at 90. Sixteen samples from +X toward +Y.
	V4 skirt[48]{};
	V4 hair[6]{};
	void attachStrands( std::shared_ptr<const StrandStudy> study );
	std::span<const StrandFrame> strandFrames() const;
	TempleState temple{};
	FacePose face{};
	CollarPose neckline{};
	HandPose hands{};
	SettingPose settings{};
	void attachSurfaces( std::shared_ptr<const combat::ReceivingSkin> skin );
	const std::shared_ptr<const combat::ReceivingSkin>& surfaces() const;
	void attachSettings( std::shared_ptr<const SettingStudy> study );
	HandBasis projectDigits( int side, const HandKey&, const M4& forearm, const M4& wrist ) const;
	V3 digitCm( int side, int digit, int joint ) const;
	LidFrame eyes{};
	void attachDress( std::shared_ptr<const DressStudy> study );
	DressPose dressPose() const;
	ThoraxPose thoraxPose() const;
	V3 clothOffsetCm( int part, int material, V3 bindCm ) const;
	std::span<const V4> clothField() const;
	// Current pressure flags in clothField order. Includes the supporting
	// layers actually moved by contact. No retained load or impact credit.
	std::span<const uint8_t> clothPressure() const;
	void attachEyes( std::shared_ptr<const EyeStudy> study );
	// Exactly one fixed simulation quantum. The caller owns the tick count.
	void stepTick( V2 wish, bool sprint, const City&, const Cast&, bool jump = false, bool dash = false,
				   const Perception& cue = {}, bool parry = false, PlayerIntent intent = {},
				   Registry* entities = nullptr );
	combat::Sample combatSample() const;
	// Bit set during an action's committed phase, independent of requested keys.
	uint16_t actions() const;
	const player::Signals::Journal& changes() const;
	bool freeStanding() const;
	bool supportedForSave() const { return freeStanding(); }
	bool parrying() const;
	uint32_t parryTarget() const;
	bool dashing() const;
	bool longJump() const;
	float burstReserve() const;
	bool airborne() const;
	float supportZ() const;
	V3 crownWorldCm() const;   // outer scalp before the groom
	float bodyLevelCm() const; // continuous transfer above the discrete collision surface
	float supportActivation() const;
	double supportEnergyJ() const;
	void step( float dt, V2 wish, bool sprint, const City&, const Cast& );
	unsigned listeningSample() const;
	void pose( float time );
	// Deterministic simulation sample for same-build tick replay.
	uint64_t digest() const;

private:
	struct Impl;
	std::shared_ptr<Impl> state;
};
} // namespace orra
