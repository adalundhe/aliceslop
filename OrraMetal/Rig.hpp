#pragma once
#include "Scene.hpp"
#include "Physics/Touchdown.hpp"
#include "Physics/TravelTrace.hpp"
#include "CombatSample.hpp"
#include "PlayerIntent.hpp"
#include "MotionEvents.hpp"
#include "Fingers.hpp"
#include "StrandFrame.h"
#include "Temple.h"
#include "SettingStudy.hpp"
#include "Dress.hpp"
#include "Perception.hpp"
#include "EyeStudy.hpp"
#include "Recovery.hpp"
#include "ContactEvents.hpp"
#include "Exposure.hpp"
#include <memory>

namespace orra {
class City;
class Registry;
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
	V3 digitCm( int side, int digit, int joint ) const;
	LidFrame eyes{};
	void attachDress( std::shared_ptr<const DressStudy> study );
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
