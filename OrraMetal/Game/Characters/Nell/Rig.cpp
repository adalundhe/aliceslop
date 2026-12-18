#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Locomotion/QuietWatch.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Character/CharacterControllerOrchestrator.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Combat/ForcePath.hpp"
#include "Game/Characters/Locomotion/VisualIntent.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Locomotion/VisualResponse.hpp"
#include "Game/Characters/Garments/ArmResponse.hpp"
#include "Game/Characters/Locomotion/SupportStep.hpp"
#include "Game/Graphs/Generated/EffortExpression.hpp"
#include "Game/Graphs/Generated/GazeBlend.hpp"
#include "Game/Graphs/Generated/ArmReadiness.hpp"
#include "Game/Characters/Garments/ArmReach.hpp"
#include "Game/Characters/Garments/ArmArrival.hpp"
#include "Game/Physics/FlightCourse.hpp"
#include "Game/Physics/TravelCapture.hpp"
#include "Game/Physics/Air.hpp"
#include "Game/Physics/ClothContact.hpp"
#include "Game/Physics/HangingCarrier.hpp"
#include "Game/Physics/HangingSection.hpp"
#include "Game/Characters/Nell/RigComponents.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Resources/Generated/HandSupport.hpp"
#include "Game/Characters/Garments/FreeHand.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include <array>
#include "Game/Characters/Garments/PalmSeat.hpp"
#include "Resources/Generated/NellStride.hpp"
#include "Resources/Generated/NellPalm.hpp"
#include "Game/Combat/CombatPose.hpp"
#include "Game/Combat/CombatAttachment.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/HairMotion.hpp"
#include "Game/Characters/Nell/StrandMotion.hpp"
#include "Game/Characters/Nell/TempleMotion.hpp"
#include "Game/Characters/Nell/SkinRun.hpp"
#include "Game/Characters/Garments/Pendants.hpp"
#include "Game/Characters/Garments/Jewellery.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/Characters/Locomotion/LowCarriage.hpp"
#include "Game/Characters/Locomotion/Jete.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "OrraGround.h"
#include "Game/Characters/Locomotion/RecoveryAccess.hpp"
#include "OrraLeg.h"
#include "OrraNightIdle.h"
#include "OrraNightStage.h"
#include "OrraNightColumn.h"
#include "OrraSpine.h"
#include "OrraMoisture.h"
#include "OrraPrecipitation.h"
#include "Game/Combat/ImpactSpray.hpp"
#include "Game/Combat/HitMotion.hpp"
#include "Game/Combat/Recoil.hpp"
#include "Game/Combat/GuardLoad.hpp"
#include "Game/Combat/Contact.hpp"
#include "OrraGloveData.h"
#include "OrraWindowData.h"
#include "OrraTearFilm.h"

#include <bit>
#include <cstring>
#include <stdexcept>

namespace orra {
namespace {
constexpr float tick = SimulationTick;
constexpr double degree = M_PI / 180.;
constexpr FVector hipCentre{ 0, 0, 86 }, waist{ 0, 0, 99 };
constexpr FVector rib{ -.39483, 2.51842, 117.61814 }, collar{ -2.32545, .83349, 134.38424 };
constexpr FVector skull{ 0, 0, 151.8 };

M4 transform( FVector bind, FVector target, FQuat rotation ) {
	rotation.Normalize();
	const auto shift = target - rotation.RotateVector( bind );
	auto matrix = simd_matrix4x4( simd_quaternion(
		simd_float4{ float( rotation.X ), float( rotation.Y ), float( rotation.Z ), float( rotation.W ) } ) );
	matrix.columns[3] = { float( shift.X ), float( shift.Y ), float( shift.Z ), 1 };
	return matrix;
}

// Context for OrraWork. Ground support, launch, free flight and impact
// use the same controller and calibrated tables as ordinary walking,
// so no second metabolic model can be selected by the renderer.
struct FOrraSim {
	struct Walker {
		FVector Vel{};
		bool Grounded = true, Swimming = false, Block = false, Sneak = false;
	} Nell;
	enum class ETraverse { Free, Vault, Ladder, Ledge };
	enum class EDodge { Step, Roll };
	ETraverse Traverse = ETraverse::Free;
	EDodge DodgeStyle = EDodge::Step;
	bool Mantle = false;
	bool DashRun = false, DashJump = false;
	float HookLeft = 0, HookTime = 0;
	const float DashRollTime = -1;
	float Dash = 0, DodgeTime = 0;
	float SpringLeft = 0, SpringTime = 0, Landing = 0, LandingSpeed = 0;
	static constexpr float YardLanding = .38f;
	const float RailSpeed = 0, SlideSpeed = 0, Stun = 0;
	float Strike = 0, StrikeTime = 0;
	float Parry = 0;
	weather::Coating skin;
	float YardAmbientC = 18, SurfaceFilm = 0, BootWater = 0;
	void exposure( const weather::Exposure& air, float speed ) {
		skin.advance( air, tick, speed / 602.f );
		const float relativeCmPerSec = simd_length(
			air.windMps * 100.f - V3{ float( Nell.Vel.X ), float( Nell.Vel.Y ), float( Nell.Vel.Z ) } );
		// Exposure.rain has already combined the available liquid fractions.
		const float supply = std::max( air.rain, .49f * air.spray );
		runoff.kg = 0;
		if ( Fabric.NeedsStep( supply, air.immersion ) ) {
			const auto water = Fabric.Advance( { tick, supply, air.immersion, relativeCmPerSec,
												 float( Effort.Breath ), air.airC, air.relativeHumidity } );
			if ( !water.Accepted )
				throw std::invalid_argument( "Invalid fabric exposure" );
			if ( water.RunoffKg > 0 ) {
				++runoff.serial;
				runoff.kg = water.RunoffKg;
			}
		}
		YardAmbientC = air.airC;
		SurfaceFilm = skin.water;
		BootWater = skin.bootWater;
	}
	bool Attached() const { return Traverse != ETraverse::Free; }
	bool SharedMotion() const { return true; }
	float gripLoad[2]{};
	float SupportDemand( bool, bool left ) const { return gripLoad[left ? 0 : 1]; }
	float guardLoad[2]{};
	float PalmLoad( bool left ) const { return std::max( guardLoad[left ? 0 : 1], gripLoad[left ? 0 : 1] ); }
	FVector LastTravel;
	float FacingRate = 0, SkinFlush = 0;
	FOrraMoisture Fabric;
	Rig::Drain runoff;
	Orra::FExertion Effort;
	Orra::FGroundRecruitment SupportForce;
	struct FPathLoad {
		Orra::FMotorUnit Motor;
		Orra::FLocalFatigue Local;
	};
	static constexpr int LimbCount = UE_ARRAY_COUNT( OrraTissue::Limb ) * 2;
	static constexpr int AxialCount = UE_ARRAY_COUNT( OrraTissue::Axial );
	static constexpr int PathCount = LimbCount + AxialCount + UE_ARRAY_COUNT( OrraTissue::Wall ) * 2;
	static_assert( PathCount == 112 );
	TArray<FPathLoad> MuscleWork;
#include "Game/Characters/Nell/NellInjury.inl"
	// OrraWork uses +cos for right support. Physical phase zero
	// loads the left leg. Preserve sin for excursion and axial twist.
	void driveEffort( float dt, float contactPhase ) {
		Gait = float( M_PI ) - contactPhase;
		UpdateEffort( dt );
	}

private:
	float Gait = 0;
	void UpdateEffort( float Dt );

public:
	float PathCapacity( int i ) const {
		const auto loss = MuscleWork.IsValidIndex( i ) ? MuscleWork[i].Local.Load : 0.f;
		return pathFunction( i ) * ( 1.f - loss ) * Effort.CentralDrive() * ( 1.f - .065f * Effort.Cold() );
	}
	float sprintFraction( const Orra::FExertion& budget ) const {
		float weakest = 1;
		for ( int group : { OrraMuscle::Calf, OrraMuscle::Vastus, OrraMuscle::GluteMax } )
			weakest = std::min( { weakest, PathCapacity( 2 * group ), PathCapacity( 2 * group + 1 ) } );
		return budget.SprintScale() * FMath::SmoothStep( .16f, .94f, weakest );
	}
};
#include "OrraWork.inl"

// Frontier Engine character controller & physiology runtime owned by Rig::Impl.
// Pre-reserves all SceneQueryWorld workspaces across construction and replay
// copy-on-write so steady-state simulation ticks allocate zero heap memory.
struct EngineCharacterRuntime {
	using Orchestrator = ::engine::character::CharacterControllerOrchestrator;
	using SceneQueryWorld = ::engine::physics::collision::frontier::SceneQueryWorld;
	using ScrewCcdConfig = ::engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig;

	Orchestrator orchestrator{};

	static const SceneQueryWorld& groundWorld() {
		static const SceneQueryWorld world = [] {
			SceneQueryWorld w{};
			w.addBox( 1u, V3{ 0.0f, 0.0f, -50.0f }, V4{ 0.0f, 0.0f, 0.0f, 1.0f },
					  V3{ 5.0e5f, 5.0e5f, 50.0f } );
			w.rebuildSpatialIndex();
			return w;
		}();
		return world;
	}

	static ::engine::character::CharacterArchetypeProfile nellProfile() noexcept {
		auto profile = ::engine::character::CharacterArchetypeProfile::agileDancer();
		profile.bodyMassKg = float( OrraTissue::BodyKg );
		profile.carriedMassKg = float( OrraTissue::CarriedKg );
		profile.standingHeightCm = 169.0f;
		profile.crouchedHeightCm = 112.0f;
		profile.capsuleRadiusCm = 28.0f;
		profile.walkSpeedCmS = Orra::YardWalkSpeed;
		profile.jogSpeedCmS = 320.0f;
		profile.runSpeedCmS = 540.0f;
		profile.dashSpeedCmS = 720.0f;
		return profile;
	}

	EngineCharacterRuntime() {
		::engine::biomechanics::PhysiologyExertionConfig physCfg{};
		physCfg.initialCompartmentCapacity = 4u;
		orchestrator.initializeDirect( ::engine::character::CharacterControllerOrchestratorConfig{},
									   ::engine::character::CharacterMovementControllerConfig{},
									   ::engine::character::TraversalDetectorConfig{},
									   ::engine::character::KineticParkourAndFlowConfig{}, physCfg,
									   ::engine::combat::ActionTimelineConfig{}, nellProfile(), 4u );
		const auto specs = gesture::QuietWatch::authoredSpecs();
		orchestrator.calmRest().configure( gesture::QuietWatch::firstPause, gesture::QuietWatch::blendInSec,
										   gesture::QuietWatch::baseInterruptDecaySec );
		orchestrator.calmRest().setBeats( specs );
		orchestrator.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true, false );
		(void)groundWorld();
	}

	EngineCharacterRuntime( const EngineCharacterRuntime& other ) : orchestrator( other.orchestrator ) {
		reserveWorkspaces();
	}
	EngineCharacterRuntime& operator=( const EngineCharacterRuntime& other ) {
		if ( this != &other ) {
			orchestrator = other.orchestrator;
			reserveWorkspaces();
		}
		return *this;
	}
	EngineCharacterRuntime( EngineCharacterRuntime&& ) noexcept = default;
	EngineCharacterRuntime& operator=( EngineCharacterRuntime&& ) noexcept = default;

	void reserveWorkspaces() {
		const ScrewCcdConfig physQueryCfg{};
		orchestrator.movement().reserveWorkspace( physQueryCfg );
		orchestrator.kineticFlow().reserveWorkspace( physQueryCfg );
	}

	void resetForStationChange( float yawRad ) noexcept {
		// Preserve live physiological exertion across station changes (AGENTS.md).
		orchestrator.reset( V3{ 0.0f, 0.0f, 0.0f }, yawRad, true, false );
	}

	static uint64_t fnv1a64( const uint8_t* data, std::size_t len ) noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( std::size_t i = 0u; i < len; ++i ) {
			h ^= uint64_t( data[i] );
			h *= 1099511628211ull;
		}
		return h;
	}

	void restoreFromRecovery( const Recovery& saved, float legCap01, float leftArmCap01, float rightArmCap01,
							  float coreGripCap01 ) {
		using ::engine::biomechanics::CardiopulmonaryThermalState;
		using ::engine::biomechanics::CompartmentMetabolicState;
		using ::engine::biomechanics::PhysiologyExertionSystem;
		constexpr uint32_t kComps = 4u;

		const auto& phys = orchestrator.physiology();
		const auto& cfg = phys.config();
		const auto existingComps = phys.compartments();
		if ( existingComps.size() != kComps )
			throw std::logic_error( "Unexpected physiology compartment count" );

		CardiopulmonaryThermalState st = phys.state();
		const float hrFrac = std::clamp( saved.heartReserve, 0.0f, 1.0f );
		st.heartRateBpm = cfg.restingHeartRateBpm + ( cfg.maxHeartRateBpm - cfg.restingHeartRateBpm ) * hrFrac;
		const float svCurve = std::min( 1.0f, hrFrac / 0.50f );
		st.strokeVolumeMl = cfg.strokeVolumeRestMl +
							( cfg.strokeVolumeMaxMl - cfg.strokeVolumeRestMl ) * ( svCurve * ( 2.0f - svCurve ) );
		st.cardiacOutputLPerMin = ( st.heartRateBpm * st.strokeVolumeMl ) * 0.001f;
		st.vo2Fraction01 = std::clamp( saved.oxygen, 0.0f, 1.0f );
		st.vo2MlKgMin = cfg.restingVo2MlKgMin + ( cfg.vo2MaxMlKgMin - cfg.restingVo2MlKgMin ) * st.vo2Fraction01;
		st.oxygenDebtLiters = std::clamp( float( saved.recoveryOxygen ) * 6.0f, 0.0f, 18.0f );
		const float respDrive = std::clamp( saved.breath, 0.0f, 1.0f );
		st.respiratoryRateBpm =
			cfg.restingRespRateBpm + ( cfg.maxRespRateBpm - cfg.restingRespRateBpm ) * respDrive;
		st.tidalVolumeL = cfg.restingTidalVolumeL +
						  ( cfg.maxTidalVolumeL - cfg.restingTidalVolumeL ) * std::pow( respDrive, 0.85f );
		st.minuteVentilationLPerMin = st.respiratoryRateBpm * st.tidalVolumeL;
		st.coreTempC = std::clamp( cfg.coreTempRestC + float( saved.thermalLoad ) *
														   ( cfg.coreTempMaxC - cfg.coreTempRestC ),
								   cfg.coreTempRestC - 1.5f, cfg.coreTempMaxC );
		st.vasodilation01 = std::clamp( saved.skinFlush, 0.0f, 1.0f );
		st.skinTempC = cfg.skinTempRestC + 1.8f * st.vasodilation01;
		st.wholeBodyExertion01 = std::clamp( std::max( saved.breath, saved.oxygen ), 0.0f, 1.0f );

		const std::array<float, kComps> limbCaps{
			std::clamp( legCap01, 0.0f, 1.0f ),
			std::clamp( leftArmCap01, 0.0f, 1.0f ),
			std::clamp( rightArmCap01, 0.0f, 1.0f ),
			std::clamp( coreGripCap01, 0.0f, 1.0f ),
		};
		const float pcr01 = std::clamp( saved.burst, 0.0f, 1.0f );
		const float lactMmol =
			::engine::biomechanics::kRestingLactateMmolL +
			std::clamp( saved.lactate, 0.0f, 1.0f ) *
				( cfg.lactateMaxMmolL - ::engine::biomechanics::kRestingLactateMmolL );

		std::array<CompartmentMetabolicState, kComps> comps{};
		float weightedFatigue = 0.0f;
		float totalMass = 0.0f;
		for ( uint32_t i = 0u; i < kComps; ++i ) {
			CompartmentMetabolicState cm = existingComps[i];
			cm.atpPcr01 = pcr01;
			cm.glycolyticLactateMmolL = lactMmol;
			cm.localFatigue01 = std::clamp( 1.0f - limbCaps[i], 0.0f, 1.0f );
			cm.forceCapacity01 = std::clamp(
				std::max( cfg.fatigueForceFloor, 1.0f - ( 1.0f - cfg.fatigueForceFloor ) * cm.localFatigue01 ),
				cfg.fatigueForceFloor, 1.0f );
			comps[i] = cm;
			weightedFatigue += cm.localFatigue01 * cm.muscleMassKg;
			totalMass += cm.muscleMassKg;
		}
		st.totalMuscleMassKg = totalMass;
		st.wholeBodyFatigue01 = totalMass > 0.0f ? ( weightedFatigue / totalMass ) : 0.0f;
		st.meanLactateMmolL = lactMmol;
		st.minAtpPcr01 = pcr01;
		for ( auto& rs : st.regionSignals ) {
			rs.vascularBlush01 = st.vasodilation01;
			rs.skinTempC = st.skinTempC + 0.6f * rs.vascularBlush01;
		}

		constexpr std::size_t kHeaderBytes = sizeof( PhysiologyExertionSystem::SerializedHeader );
		constexpr std::size_t kStateBytes = sizeof( CardiopulmonaryThermalState );
		constexpr std::size_t kCompBytes = kComps * sizeof( CompartmentMetabolicState );
		std::array<uint8_t, kHeaderBytes + kStateBytes + kCompBytes> blob{};
		uint8_t* payload = blob.data() + kHeaderBytes;
		std::memcpy( payload, &st, kStateBytes );
		std::memcpy( payload + kStateBytes, comps.data(), kCompBytes );
		PhysiologyExertionSystem::SerializedHeader hdr{};
		hdr.compartmentCount = kComps;
		hdr.payloadChecksum = fnv1a64( payload, kStateBytes + kCompBytes );
		std::memcpy( blob.data(), &hdr, kHeaderBytes );
		if ( !orchestrator.deserializeExertionState( blob ) )
			throw std::logic_error( "Failed to synchronize physiology recovery state" );
	}

	void visit( const auto& add ) const {
		const auto& r = orchestrator.lastResult();
		add( r.physiology.heartRateBpm );
		add( r.physiology.vo2MlKgMin );
		add( r.physiology.oxygenDebtLiters );
		add( r.physiology.meanLactateMmolL );
		add( r.physiology.minAtpPcr01 );
		add( r.physiology.coreTempC );
		add( r.physiology.vasodilation01 );
		add( r.physiology.wholeBodyExertion01 );
		add( r.physiology.wholeBodyFatigue01 );
		add( r.legCapacity01 );
		add( r.leftArmCapacity01 );
		add( r.rightArmCapacity01 );
		add( r.gripCapacity01 );
		add( r.loadBalance.instability01 );
		add( r.loadBalance.effectiveSpeedScale01 );
		add( r.kinetic.flowMomentum01 );
		add( r.movement.mechanicalPowerDemandW );
	}
};

FVector forward( double yaw ) {
	return { std::cos( yaw ), std::sin( yaw ), 0 };
}
FVector local( FVector v, double yaw ) {
	return { v | forward( yaw ), v | forward( yaw + M_PI_2 ), v.Z };
}

// XZ support hull of the lower ORR2 vertices, relative to the ankle. For
// a rolling sole, d(ankle X)/d(pitch) is minus the ankle height. Integrate
// that lever on each face. Simply changing the pivot at the face boundary
// would move the entire shoe by the spacing between the two tread points.
FVector rocker( double pitch ) {
	auto at = []( int j ) {
		const auto& t = boot::tread[j];
		return FVector( t.x, 0, t.z );
	};
	double angle = 0, x = 0;
	for ( int j = pitch > 0 ? 0 : 1;; ++j ) {
		const auto p = at( j ) - FVector( -.8, 0, 10 );
		double next = pitch;
		if ( j > 0 && j + 1 < UE_ARRAY_COUNT( boot::tread ) ) {
			const auto edge = at( j + 1 ) - at( j );
			next = std::max( pitch, -std::atan2( edge.Z, edge.X ) );
		}
		x += p.X * ( std::cos( angle ) - std::cos( next ) ) + p.Z * ( std::sin( next ) - std::sin( angle ) );
		if ( next == pitch )
			return { x, 0, -p.X * std::sin( next ) - p.Z * std::cos( next ) };
		angle = next;
	}
}

// A footprint locates the ankle with the sole flat. Its heading and position
// belong to the ground even when Nell turns over it. Only a free boot can
// change the print. Roll and pitch are radians about the boot's own axes.
struct Footprint {
	FVector mark;
	double yaw = 0, roll = 0, pitch = 0, clearance = 0;

	static Footprint listening( int side, FVector origin, double heading ) {
		const auto& src = OrraNightIdle::Frames[0].Side[side];
		const auto q = src.Boot.Rotator();
		const double yaw = heading + degree * q.Yaw;
		const auto offset = FQuat( { 0, 0, 1 }, heading ).RotateVector( src.Ankle );
		return { origin + FVector( offset.X, offset.Y, 0 ) - forward( yaw ) * rocker( degree * q.Pitch ).X, yaw,
				 degree * q.Roll, degree * q.Pitch, 0. };
	}
	void target( FVector origin, double heading, FVector& ankle, FQuat& sole ) const {
		const auto drift = rocker( pitch );
		ankle = local( mark + forward( yaw ) * drift.X - origin, heading );
		ankle.Z = drift.Z + clearance;
		sole = FQuat( { 0, 0, 1 }, yaw - heading ) * FQuat( { 0, 1, 0 }, -pitch ) * FQuat( { 1, 0, 0 }, -roll );
	}
};

double ease( double u ) {
	return FMath::SmoothStep( 0., 1., u );
}

// A planted print belongs to the world. Load travels over the metatarsals
// before the heel lifts, even as the pelvis turns toward another heading.
double heelPitch( FVector origin, const Footprint& planted ) {
	const double travel = ( origin - planted.mark ) | forward( planted.yaw );
	return -34. * degree * ease( ( travel - 13. ) / 46. );
}

struct Walk {
	enum class Step { Rest, Start, Travel, Brake, Gather, Balance };
	Step step = Step::Rest;
	bool leavingStance = false;
	Footprint feet[2], from, goal, rest[2];
	int moving = 0;
	double elapsed = 0, duration = 0, hold = 0, peel = 0, loadPitch = 0;
	FVector velocity, tangent;
	bool threadRear = false;
	bool active() const { return step != Step::Rest; }
	bool stopping() const { return step == Step::Brake || step == Step::Gather || step == Step::Balance; }

	// Use the streamed stone for both speed selection and placement.
	// The capsule keeps the discrete floor needed by collision and saves.
	// Each boot and the weight-bearing pelvis have their own elevation.
	City::Flight flight{};
	bool onRun = false;
	double fromZ = 0, supportZ = 0, toZ = 0, level = 0, swingZ = 0;
	double load = 0;
	double along( FVector p ) const {
		return ( p.X - flight.start.x ) * flight.axis.x + ( p.Y - flight.start.y ) * flight.axis.y;
	}
	double height( FVector p ) const { return flight.height( int( std::floor( along( p ) / flight.run ) ) ); }
	// Plant on the actual horizontal part of a tread. A new landing
	// or a restored save must agree on the shoe's distance to its edge.
	double anchor( int facing ) const {
		const double offset = flight.rise * facing > 0 ? 9.38 : 7.18;
		return facing > 0 ? offset : flight.run - offset;
	}
	bool clearLanding( FVector p ) const {
		const double x = along( p );
		return x < -45. || x > flight.run * flight.count + 32.;
	}
	bool redirect( FVector wish ) const {
		return onRun && step != Step::Balance && ( wish | ( goal.mark - from.mark ) ) < -1.;
	}
	bool plan( FVector origin, FVector wish, bool first ) {
		if ( !flight.count )
			return false;
		const double projection = wish.X * flight.axis.x + wish.Y * flight.axis.y;
		const int direction = projection >= 0 ? 1 : -1;
		// A reversal backs down or up the flight. Rotate the feet only
		// after a new support accepts weight on the landing.
		const auto bearing = forward( feet[1 - moving].yaw );
		const double face = bearing.X * flight.axis.x + bearing.Y * flight.axis.y;
		const int facing = std::abs( face ) < .5 ? direction : ( face > 0 ? 1 : -1 );
		const bool toeHigh = flight.rise * facing > 0;
		const bool up = flight.rise * direction > 0;
		const double run = flight.run;
		const auto& support = feet[1 - moving];
		// ORR2 outsole extends 6.7 cm back from the ankle. On
		// ascent, seat the forefoot and roll the heel over the 7 mm
		// brass edging. Downhill, stay inboard of the upper riser.
		const double centre = anchor( facing );
		const double axis = along( origin );
		// On the approaches, leave one or two shortened prints on level
		// stone before the first weight transfer. Never skip a loaded tread.
		const double towards = direction > 0 ? axis : run * flight.count - axis;
		if ( towards < -132 || towards > run * flight.count + 48 )
			return false;
		const int planted = int( std::round( ( along( support.mark ) - centre ) / run ) );
		int next = planted + direction;
		const double lead = up ? 14. : 13.;
		const double speed = std::abs( projection );
		const FVector across( -facing * flight.axis.y, facing * flight.axis.x, 0 );
		const double lateralSpeed = wish | across;
		const bool shuffle = speed < 26. || std::abs( lateralSpeed ) > speed;
		if ( shuffle ) {
			// A sideways transfer or a partial stick can keep both shoes
			// on one tread. Bound the forecast even at exactly zero ascent.
			const double look = axis + projection * .49;
			next = planted + ( direction * ( look - ( planted * run + centre ) ) > run * .55 ? direction : 0 );
		} else if ( towards < -65 ) {
			const double reach = first ? 33. : run + lead;
			next = int( std::round( ( axis + direction * reach - centre ) / run ) );
		}
		const double landing = next * run + centre;
		const double travel = ( landing - axis ) * direction;
		if ( travel > 100. || travel < -64. )
			return false;
		const double side = moving ? 6.5 : -6.5;
		const FVector ahead( direction * flight.axis.x, direction * flight.axis.y, 0 );
		duration =
			shuffle ? .39 : std::clamp( ( travel - lead ) / speed, .34, std::max( .76, run / speed + .22 ) );
		if ( first )
			duration = .52;
		const double lateral = std::clamp( lateralSpeed * duration, -run, run );
		goal = { origin + ahead * travel + across * ( side + lateral ),
				 std::atan2( facing * flight.axis.y, facing * flight.axis.x ), 0, 0, 0 };
		// Adjust the next landing time using actual progress. At ordinary
		// pace a new boot accepts weight every 60 ticks.
		if ( toeHigh && next >= 0 && next < flight.count )
			goal.pitch = -degree * 2.15;

		hold = .075;
		fromZ = height( from.mark );
		supportZ = height( support.mark );
		toZ = height( goal.mark );
		level = std::min( fromZ, supportZ );
		swingZ = fromZ;
		return true;
	}
	void treadPose( double u ) {
		auto& swing = feet[moving];
		auto& support = feet[1 - moving];
		const bool up = toZ > fromZ;
		const double mid = supportZ;
		// During a side step the support can share the departure or
		// arrival tread. The first edge still requires complete clearance.
		const double crest =
			std::min( std::max( fromZ, toZ ), std::min( fromZ, toZ ) + std::abs( flight.rise ) );
		const double arch = std::sin( M_PI * u );
		// Lift clear before drawing a toe across a vertical face. When
		// lowering, the rear heel must cross the edge before the ankle sinks.
		const bool flat = toZ == fromZ;
		const double sweep = flat ? ease( u ) : up ? ease( ( u - .27 ) / .69 ) : ease( u / .71 );
		const auto prior = swing.mark;
		swing.mark = FMath::Lerp( from.mark, goal.mark, sweep );
		velocity = ( swing.mark - prior ) / tick;
		swing.yaw = from.yaw + std::remainder( goal.yaw - from.yaw, 2. * M_PI ) * ease( u );
		swing.roll = from.roll * ( 1. - ease( u ) );
		swing.pitch =
			FMath::Lerp( from.pitch, goal.pitch, ease( u ) ) - degree * ( up ? 6. : 3. ) * arch * arch;
		support.pitch = supportZ > std::min( flight.start.z, flight.height( flight.count ) )
							? loadPitch
							: loadPitch * ( 1. - ease( elapsed / .095 ) );
		swing.clearance = from.clearance * ( 1. - ease( u ) ) + ( flat ? 5. : 6.5 ) * arch * arch;
		if ( flat ) {
			// When the request reverses on the edge, the lifted boot may
			// return to its own tread above the supporting foot.
			swingZ = fromZ;
			level = std::min( fromZ, mid );
		} else if ( up ) {
			swingZ = fromZ + ( crest - fromZ ) * ease( u / .27 ) + ( toZ - crest ) * ease( ( u - .24 ) / .32 );
			level = FMath::Lerp( fromZ, mid, ease( ( u - .04 ) / .88 ) );
		} else {
			swingZ = fromZ + ( crest - fromZ ) * ease( ( u - .35 ) / .31 ) +
					 ( toZ - crest ) * ease( ( u - .70 ) / .30 );
			level = FMath::Lerp( std::min( fromZ, mid ), std::min( mid, toZ ), ease( ( u - .10 ) / .88 ) );
		}
	}

	void begin( Step next, int side, Footprint destination, double seconds, double shared ) {
		onRun = false;
		// The trailing shoe still faces the resting pose until it
		// leaves for the first time. Its facing is not a reversal.
		leavingStance = step == Step::Start && next == Step::Travel;
		step = next;
		moving = side;
		from = feet[side];
		loadPitch = feet[1 - side].pitch;
		goal = destination;
		// Unwrap both endpoints around the loaded foot. The shortest arc
		// from the free toe alone can turn it against the pelvis at pi.
		const double anchor = feet[1 - side].yaw;
		const double arc =
			std::remainder( goal.yaw - anchor, 2. * M_PI ) - std::remainder( from.yaw - anchor, 2. * M_PI );
		goal.yaw = from.yaw + arc;
		// When leaving the far side of a turn, the free toe can
		// pass behind the loaded heel. Commit to one side before
		// toe-off so an input reversal cannot flip the route.
		const auto chord = ( goal.mark - from.mark ).GetSafeNormal2D();
		const auto normal = FVector( -chord.Y, chord.X, 0. ) * ( moving ? 1. : -1. );
		const double offset = ( from.mark - feet[1 - side].mark ) | normal;
		const auto crossing = ( feet[1 - side].mark - from.mark ) | chord;
		const auto heel = ( goal.mark - feet[1 - side].mark ) | chord;
		// The feet approach on separate sides of the ankle. Once
		// the new stride runs past the loaded foot, carry the free
		// heel behind that foot first and bring the toe up on its
		// own side. Select the other arc only on a retreat or when
		// the fixed heel lies at one end of the stride.
		const double along = chord | forward( anchor );
		const double behind = ( from.mark - feet[1 - side].mark ) | forward( anchor );
		const double arrive = ( goal.mark - feet[1 - side].mark ) | forward( anchor );
		const bool straddles = behind < -6.7 && arrive > 6.7 && along > 0.;
		threadRear = !straddles && offset < -12. && ( crossing < 12. || heel < 12. || offset < -20. );
		duration = seconds;
		hold = shared;
		elapsed = 0;
		const double gap = ( goal.mark - from.mark ).Size2D();
		const double rise = next == Step::Travel ? 25. : next == Step::Start ? 10. : 17.5;
		peel = std::min( from.pitch, -degree * rise * ease( gap / 61. ) );
		tangent = {};
	}

#include "Game/Characters/Locomotion/DirectedWalk.inl"
#include "Game/Characters/Locomotion/WalkLevel.inl"

	void advance( FVector origin, double yaw, FVector wish, FVector actual, const City::Flight& candidate ) {
		const bool walk = !wish.IsNearlyZero();
		if ( !onRun || step == Step::Balance )
			flight = candidate;
		if ( onRun && step != Step::Balance && elapsed <= hold && ( !walk || redirect( wish ) ) ) {
			// Neither shoe has lifted. The next request chooses the free side.
			step = Step::Balance;
			toZ = swingZ = fromZ;
			velocity = {};
		}
		if ( step == Step::Balance && !walk && clearLanding( origin ) && swingZ == supportZ ) {
			placeRest( origin, yaw );
			begin( Step::Gather, moving, rest[moving], .32, .065 );
		}
		if ( !active() ) {
			if ( !walk )
				return;
			if ( !poised )
				for ( int i = 0; i < 2; i++ )
					feet[i] = Footprint::listening( i, origin, yaw );
			stride( origin, yaw, wish, true );
		} else if ( step == Step::Balance ) {
			if ( !walk )
				return;
			stride( origin, yaw, wish, false );
		} else if ( stopping() && walk ) {
			// Resume on the actual free side, even during a gathering step.
			const double left = duration - elapsed;
			moving = 1 - moving;
			stride( origin, yaw, wish, false );
			if ( !onRun && facingStep ) {
				hold = from.clearance > .05 ? 0. : .045;
				tangent = ( velocity * ( duration - hold ) )
							  .GetClampedToMaxSize( 1.85 * ( goal.mark - from.mark ).Size2D() );
			} else if ( !onRun ) {
				hold = from.clearance > .05 ? 0. : .06;
				duration = std::clamp( left, .31, .48 );
				goal.mark = origin + wish * duration + wish.GetSafeNormal2D() * landingLead( wish.Size2D() ) +
							( actual - wish ) * .21 + forward( goal.yaw + M_PI_2 ) * ( moving ? 6.3 : -6.3 );
				tangent = ( velocity * ( duration - hold ) )
							  .GetClampedToMaxSize( 2.4 * ( goal.mark - from.mark ).Size2D() );
			}
		}
		if ( walk )
			poised = false;
		elapsed = std::min( duration, elapsed + tick );
		auto& swing = feet[moving];
		const double u = std::max( 0., ( elapsed - hold ) / ( duration - hold ) );
		if ( onRun ) {
			treadPose( u );
			if ( elapsed >= duration ) {
				swing = goal;
				velocity = {};
				if ( walk ) {
					flight = candidate;
					stride( origin, yaw, wish, false );
				} else {
					// Always finish the current transfer. A release can leave the
					// boots one riser apart for an arbitrary number of idle ticks.
					step = Step::Balance;
					fromZ = swingZ = toZ;
				}
			}
			return;
		}
		aim( origin, yaw, wish, actual );
		flat( origin, yaw, u );
		if ( elapsed < duration )
			return;
		swing = goal;
		if ( walk ) {
			stride( origin, yaw, wish, false );
			velocity = {};
			return;
		}
		for ( int i : { 1 - moving, moving } ) {
			const double gap = ( feet[i].mark - rest[i].mark ).Size2D();
			if ( gap > .04 || std::abs( std::remainder( feet[i].yaw - rest[i].yaw, 2. * M_PI ) ) > .003 ) {
				const double seconds = std::clamp( .175 + .024 * std::sqrt( gap ), .20, .39 );
				begin( Step::Gather, i, rest[i], seconds, .056 );
				return;
			}
		}
		step = Step::Rest;
	}
};
#include "Game/Characters/Locomotion/Footfall.inl"
#include "Game/Characters/Locomotion/GroundCarriage.inl"

// An impulse belongs to one support interval. Treat the root as the
// ballistic reference in flight and keep a separate floor for stacked
// streets. Durations and trajectory choices are documented in Jump.md.
struct Leap {
	bool linked = false;
	// Once support or headroom changes, time the remaining pose against
	// the new ballistic intersection. Never rewind an airborne leg.
	bool retimed = false;
	double airPhase = 0, interruptedAt = -1;
	enum class Phase { Ground, Load, Air, Catch };
	Phase phase = Phase::Ground;
	double elapsed = 0, bendTime = 0, vertical = 0, launch = 0;
	float floor = 0;
	int lead = 0;
	FVector initial{}, velocity{}, bearing{}, launchHip{};
	double moving = 0, reach = 0, run = 0, landingTime = 0;
	FVector departure[2];
	FQuat sole[2];

	bool active() const { return phase != Phase::Ground; }
	bool preparing() const { return phase == Phase::Load; }
	bool airborne() const { return phase == Phase::Air; }
	bool recovering() const { return phase == Phase::Catch; }
	double progress() const { return preparing() ? elapsed / bendTime : 1.; }
	double extensionFraction() const { return .39 + .19 * run; }

	void begin( FVector before, FVector wish, float yaw, float scale, float gait, int freeSide, bool longJump,
				const Run& support ) {
		*this = {};
		phase = Phase::Load;
		linked = longJump;
		initial = before;
		const double speed = before.Size2D();
		moving = ease( speed / 110. );
		run = ease( ( speed - 135. ) / 360. );
		const FVector intent = local( wish, yaw );
		const double push = scale * ( 224. - 52. * std::max( 0., -intent.X ) - 28. * std::abs( intent.Y ) );
		// Preserve the incoming stride. Even an opposite input cannot
		// reverse a running body in a single support.
		velocity = linked ? before : FMath::Lerp( wish * push, before * .94 + wish * ( 22. * scale ), moving );
		bearing = local( velocity.GetSafeNormal2D(), yaw );
		reach = ease( velocity.Size2D() / 140. );
		lead = freeSide >= 0 ? freeSide : int( bearing.Y > .12 );
		bendTime = ( linked ? .235 : .45 - .18 * moving - .105 * run ) * ( 1. + .23 * ( 1. - scale ) );
		launch = ( linked ? 325. : 210. + 12. * reach + 34. * run ) * scale;
		if ( speed > 175. && freeSide < 0 ) {
			const Footfall cycle( before );
			const double rate = M_PI / cycle.stepSeconds;
			const double release = gait + rate * bendTime;
			const double toe = .76 * cycle.loadAngle();
			int foot = int( std::round( ( release - toe ) / M_PI ) );
			const double planned = ( foot * M_PI + toe - gait ) / rate;
			const double minimum = linked ? .18 : .107;
			bendTime = planned;
			if ( planned < minimum ) {
				// A running leg can already be carrying weight. Count its
				// remaining support through the last grounded simulation tick.
				// An incoming heel still needs the full preparation interval.
				const bool next = ( foot & 1 ) != support.side;
				const bool held = !next && support.boot[support.side].planted;
				const double left =
					( double( next ) + cycle.contactFraction - support.through ) * cycle.stepSeconds;
				const double last = std::floor( left / tick ) * tick;
				// At constant acceleration from rest the extension alone
				// takes 2*depth/launch. Reserve its share of the loaded pose.
				const double pushTime = 2. * depth() / ( launch * extensionFraction() );
				if ( support.active && !linked && planned > 0. && ( next || held ) &&
					 last >= ( held ? pushTime : std::max( minimum, pushTime ) ) ) {
					bendTime = last;
				} else {
					++foot;
					bendTime += cycle.stepSeconds;
				}
			}
			lead = 1 - ( foot & 1 );
		}
		bendTime = std::round( bendTime / tick ) * tick;
	}
	FVector drive() const { return FMath::Lerp( initial, velocity, ease( ( progress() - .69 ) / .31 ) ); }
	void snapshot( const Rig& rig ) {
		const auto p = simd_mul( rig.bones[0], V4{ 0, 0, 86, 1 } );
		launchHip = FVector( p.x, p.y, p.z );
		for ( int i = 0; i < 2; ++i ) {
			const auto& m = rig.bones[11 + i * 3];
			const auto p = simd_mul( m, V4{ -.8f, i ? 8.8f : -8.8f, 10, 1 } );
			departure[i] = FVector( p.x, p.y, p.z );
			const auto q = simd_quaternion( m ).vector;
			sole[i] = FQuat( q.x, q.y, q.z, q.w ).GetNormalized();
		}
	}
	void depart( const Rig& rig ) {
		snapshot( rig );
		phase = Phase::Air;
		elapsed = 0;
		vertical = launch;
		floor = rig.position.z;
	}
	// One fixed step of an analytic parabola, without air steering.
	// A rising tread can arrive before the nominal end of flight.
	physics::FlightInterval advance( V3 old, V3& next, const City& city ) {
		const auto path = physics::overGround( city, old, next.xy, floor, vertical, tick );
		const auto& motion = path.motion;
		next = path.endCm;
		retimed |= path.floorCm != floor || motion.capped;
		floor = path.floorCm;
		if ( !motion.landed ) {
			vertical = motion.velocityCmps;
			elapsed += tick;
			if ( retimed ) {
				const double left = physics::timeToFloor( double( next.z ) - floor, vertical );
				airPhase += ( 1. - airPhase ) * tick / ( tick + left );
			} else {
				airPhase = std::min( 1., elapsed / ( 2. * launch / physics::gravityCm ) );
			}
		} else {
			phase = Phase::Catch;
			vertical = motion.descendingCmps;
			elapsed = std::max( 0., double( tick ) - motion.firstFloorS );
			landingTime = .48 - .21 * run + .08 * ease( ( -vertical - 270. ) / 210. );
		}
		return motion;
	}
	double arc() const {
		if ( !airborne() )
			return recovering() ? 1. : 0.;
		return airPhase;
	}
	double weight() const {
		if ( !active() )
			return 0;
		if ( preparing() )
			return ease( progress() / .62 );
		if ( recovering() )
			return 1. - ease( ( elapsed / landingTime - .27 ) / .73 );
		return 1.;
	}
	double depth() const {
		if ( preparing() )
			return ( linked || interruptedAt >= 0 ) ? 10.5 : 16.5 - 11. * run;
		return linked ? 13. : 13.8 - 7. * run;
	}
	double compression() const {
		if ( preparing() ) {
			// End the supported extension at takeoff speed. A smoothstep
			// ending at rest introduces a pause before ballistic motion.
			const bool burst = linked || interruptedAt >= 0;
			// If the requested leg has already left, spend the extra
			// interval approaching support. Stretching the push itself
			// leaves the hip nearly still on the last loaded frame.
			const double load = burst ? .58 : extensionFraction();
			const double drive = 2.65 * depth() / ( ( interruptedAt >= 0 ? 325. : launch ) * bendTime );
			const double span = burst || run > 0. ? std::min( load, drive ) : load;
			const double u = std::clamp( ( progress() - ( 1. - span ) ) / span, 0., 1. );
			const double slope = std::clamp( launch * bendTime * span / depth(), 0., 2.8 );
			return ease( progress() / ( 1. - span ) ) * ( 1. - ease( u ) + slope * u * u * ( 1. - u ) );
		}
		if ( recovering() ) {
			// Match incoming pelvis velocity, then brake to rest at the bottom of the catch.
			const double duration = .139 - .058 * run;
			const double u = std::clamp( elapsed / duration, 0., 1. );
			const double slope = std::clamp( -vertical * duration / depth(), 0., 2.95 );
			return ( ease( u ) + slope * u * ( 1. - u ) * ( 1. - u ) ) * weight();
		}
		return 0;
	}
	double fold() const {
		if ( linked && airborne() )
			return ease( ( arc() - .11 ) / .42 ) * ( 1. - ease( ( arc() - .63 ) / .37 ) );
		return airborne() ? ease( arc() / .38 ) * ( 1. - ease( ( arc() - .46 ) / .54 ) ) : 0.;
	}
	double driveArm() const {
		if ( preparing() )
			return ease( ( progress() - ( .52 - .27 * run ) ) / ( .48 + .27 * run ) );
		return ( 1. - ease( ( arc() - .18 ) / .72 ) ) * weight();
	}
	Footprint arrival( int i, FVector origin, double yaw ) const {
		auto foot = Footprint::listening( i, origin, yaw );
		const bool first = i == lead;
		const auto side = i ? 1. : -1.;
		const double along = first ? 16. + 10. * run : -7. - 12. * run;
		const auto offset = FVector( -.8 + bearing.X * along, side * 10. + bearing.Y * along, 0 );
		const auto neutral = origin + FQuat( { 0, 0, 1 }, yaw ).RotateVector( offset );
		foot.mark = FMath::Lerp( foot.mark, neutral, reach );
		foot.pitch = FMath::Lerp( foot.pitch, degree * ( first ? -7. : -19. ), reach );
		foot.roll *= 1. - reach;
		foot.clearance = first ? 0. : reach * ( 4. + 10. * run );
		return foot;
	}
	void feet( int i, FVector& ankle, FQuat& boot ) const {
		const bool first = i == lead;
		const double u = arc(), side = i ? 1. : -1.;
		const double spread = ( first ? 1. : -1. ) * reach;
		const double width = ( first ? 16. : 11. ) + run * 7.;
		const double split = first ? ( 20. + run * 13. ) : ( -23. - run * 19. );
		FVector gather( -6. + reach * ( bearing.X * split - 5. * ( first ? 0 : 1 ) ),
						side * 10.2 + bearing.Y * reach * width * ( first ? 1. : -1. ),
						24. + reach * ( first ? 11. : 6. ) + run * ( first ? -1. : 12. ) );
		const double pitch = -24. + spread * 11. - run * 6.;
		auto middle = FRotator( pitch, side * 6. + bearing.Y * 8., 0 ).Quaternion();
		FVector end;
		FQuat orientation;
		arrival( i, {}, 0 ).target( {}, 0, end, orientation );
		if ( linked ) {
			// The free thigh comes up while the supporting leg trails. The
			// heel then folds under, and both shins reach past the pelvis.
			// Time the trailing side separately so it overtakes gradually.
			const auto point = [&]( double x, double z ) {
				return FVector( x * bearing.X, side * 11. + x * bearing.Y, z );
			};
			const auto swing = first ? point( 35., 45. ) : point( -50., 28. );
			const auto tuck = first ? point( 21., 58. ) : point( 11., 55. );
			const auto extend = first ? point( 56., 46. ) : point( 48., 43. );
			// Preserve rearward motion at toe-off before easing into the split.
			const double pass = std::clamp( u / ( first ? .235 : .24 ), 0., 1. );
			const double splitTime =
				ease( pass ) + ( first ? 0. : 1.25 ) * pass * ( 1. - pass ) * ( 1. - pass );
			const double close = ease( ( u - ( first ? .22 : .245 ) ) / .28 );
			const double unfold = ease( ( u - ( first ? .49 : .52 ) ) / .215 );
			const double retract = ease( ( u - .73 ) / .27 );
			const auto leg = FMath::Lerp( FMath::Lerp( departure[i], swing, splitTime ), tuck, close );
			ankle = FMath::Lerp( FMath::Lerp( leg, extend, unfold ), end, retract );
			const auto raised =
				FRotator( ( first ? -17. : -48. ) + close * ( first ? -7. : 19. ), side * 4., 0 ).Quaternion();
			const auto toes = FRotator( first ? 8. : 4., side * 4., 0 ).Quaternion();
			boot = FQuat::Slerp( FQuat::Slerp( FQuat::Slerp( sole[i], raised, splitTime ), toes, unfold ),
								 orientation, retract );
			return;
		}
		const double pull = ease( u / ( first ? .38 : .48 ) );
		const double open = ease( ( u - ( first ? .46 : .56 ) ) / ( first ? .54 : .44 ) );
		ankle = FMath::Lerp( FMath::Lerp( departure[i], gather, pull ), end, open );
		boot = FQuat::Slerp( FQuat::Slerp( sole[i], middle, pull ), orientation, open );
	}
};

#include "Game/Physics/Skirt.inl"
#include "Game/Characters/Nell/FaceDrive.inl"
} // namespace

struct Rig::Impl : FOrraSim {
	Registry solo;
	// Hostless probes exercise the same components. Never create a local
	// actor when an engine registry supplied an invalid binding.
	Registry& performance( Registry* engine ) {
		if ( engine )
			return *engine;
		if ( !solo.resolve( impact::nell ) ) {
			auto player = solo.create();
			if ( !solo.bind( impact::nell, player ) )
				throw std::logic_error( "Missing solo player" );
			attachPerformance( solo, player );
		}
		return solo;
	}
	player::Signals signals;
	FaceDrive expression;
	EngineCharacterRuntime engineRuntime;
	DressMotion dress;
	std::shared_ptr<const EyeStudy> eyes;
	std::shared_ptr<const combat::ReceivingSkin> surfaces;
	float contactPhase = 0;
	// Allocate the live and forecast motor banks before the first tick.
	// Size, rather than reserve, keeps this true for a replay copy as well.
	Orra::FGroundRecruitment forecast;
	Impl() {
		digits::check();
		digits::checkSeats();
		MuscleWork.SetNum( PathCount );
		SupportForce.Stance.SetNum( UE_ARRAY_COUNT( SupportForce.Available ) );
		forecast.Stance.SetNum( UE_ARRAY_COUNT( forecast.Available ) );
		// Pre-initialize the standalone hostless registry and FaceDrive cut prototype
		// at construction time so unshared simulation ticks (e.g., TickCost) execute
		// strictly zero heap allocations.
		(void)performance( nullptr );
		(void)FaceDrive::initial();
	}
	double accumulated = 0;
	V2 residue{};
	combat::Recoil recoil;
	combat::GuardImpact receivedGuard{};
	Walk walk;
	Run stride;
	Leap jump;
	physics::Lift lift;
	physics::Touchdown touchdown;
	physics::travel::Stops wallStops;
	combat::ForcePath traced;
	uint64_t landings = 0;
	int burstTicks = 0;
	FVector burstDirection{};
	FRotator attention;
	FVector launchPoint;
	// Shared performance phase for the 24 Hz take, dense facial samples and fittings.
	// Sleeping, resetting or removing a cloth solver cannot change the take.
	unsigned listening = 0;
	Skirt skirt;
	HairMotion hairMotion;
	StrandMotion strands;
	std::shared_ptr<const std::vector<HairSampleCache>> strandHairCache;
	static StrandMotion::Mount mount( const Rig& rig ) {
		return { rig.bones[2], rig.bones, rig.position, rig.yaw };
	}
	void advanceStrands( const Rig& rig, bool relocated, float airKgM3, const fibre::Touch& touch ) {
		if ( !strands.attached() )
			return;
		auto pose = mount( rig );
		pose.touch = &touch;
		if ( relocated ) {
			strands.reset( pose );
			return;
		}
		const HairBulkField bulk{ HairField::prepare( rig.hair ), strandHairCache->data() };
		strands.stepActive( pose, { skin.local.windMps, skin.water, airKgM3 }, rig.hair, bulk );
	}
	TempleMotion templeMotion;
	film::Runs rainTrace;
	Pendants pendants;
	Jewellery jewels;
	bool strolling = true;
	V3 lastPosition{};
	FVector drive, strideDrive, strideVelocity;
	physics::traction::Drive purchase{};
	Orra::FYardSpine column;
	Orra::FPerformance response;
	FVector centre, lowShift{};
	Orra::FResponse unfolding;
	gesture::LowPace lowPace;
	float travel = 0, bodyWeight = 0, armWeight = 0;
	gesture::Handoff handoff{};
	bool initialized = false;
#include "Game/Characters/Locomotion/TraversalPose.inl"
	player::Gear gear;
#include "Game/Characters/Locomotion/GearPose.inl"
#include "Game/Characters/Locomotion/Evasion.inl"
	// The incoming flight belongs to the previous stride. Once a load
	// actually arrests it, shorten the next reach while preserving the
	// duration for which a planted shoe can remain under the travelling hip.
	Footfall approachCycle( FVector v ) const {
		Footfall step( v, traversal.low );
		if ( !escape.request.collecting || !stride.active )
			return step;
		const double support = step.stepSeconds * step.contactFraction;
		const double horizon = std::clamp( 1.6 * support, .60 * step.stepSeconds, step.stepSeconds );
		step.stepSeconds = horizon;
		step.contactFraction = support / horizon;
		return step;
	}

#include "Game/Characters/Locomotion/EvasionPose.inl"
#include "Game/Characters/Garments/ArmDeparture.inl"
#include "Game/City/Destination.inl"

	float coreReserve() const {
		float weakest = 1.f;
		for ( int i = LimbCount; i < PathCount; ++i )
			weakest = std::min( weakest, PathCapacity( i ) );
		return weakest;
	}
	void fitting( Registry* entities, PlayerIntent input, bool free, bool cut, float speed ) {
		if ( !gear.busy() && !input.tap( ActionKey::Stow ) && !cut )
			return;
		auto& world = performance( entities );
		auto player = world.resolve( impact::nell );
		const bool admit = free && input.tap( ActionKey::Stow ) && !input.tap( ActionKey::Traverse ) &&
						   !input.tap( ActionKey::Crouch ) &&
						   combat::read( input, false ) == combat::Command::None &&
						   !combat::heldGuard( input ) && expression.counter.queued == combat::Command::None;
		float arm = 1.f;
		if ( admit )
			for ( int group : { OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm } )
				arm = std::min( arm, PathCapacity( 2 * group + 1 ) );
		const bool wasStowed = gear.stowed();
		gear = player::changeCarry( world, player, { input.tap( ActionKey::Stow ), admit, cut },
									{ speed, arm, admit ? coreReserve() : 1.f } );
		if ( gear.stowed() != wasStowed )
			signals.record( gear.stowed() ? player::Change::Stowed : player::Change::Drawn, ActionKey::Stow,
							2 );
	}

	double supportedMassKg() const { return OrraTissue::BodyKg + OrraTissue::CarriedKg + Fabric.WaterKg(); }
	// The stance motors bound exertion. The last committed support
	// bounds the resulting tangential impulse before an external push.
	FVector velocity( FVector before, FVector goal, bool sprint, bool braking, FVector& acceleration,
					  Orra::FGroundRecruitment& support, physics::traction::Drive& shoe,
					  double traction = HUGE_VAL, bool launching = false ) const {
		const double limit = strolling && !launching
								 ? Orra::WalkDrive( before.Size2D(), goal.Size2D(), braking )
							 : braking ? std::clamp( before.Size2D() * 5.8, 770., 1710. )
							 : sprint  ? 1230.
									   : 686.;
		const auto error = goal - before;
		const double target = std::min( { limit, error.Size() * 16., traction } );
		const double mass = supportedMassKg();
		// Average work per horizontal metre on the measured grade is
		// m g |rise/run|. Reserve a share of the stance effort for lifting
		// or controlled lowering. It does not add horizontal thrust.
		const double grade =
			walk.onRun && walk.fromZ != walk.toZ ? std::abs( walk.flight.rise / walk.flight.run ) : 0.;
		const double request = target * mass * .01;
		const double vertical = grade * mass * physics::gravitySI * std::min( before.Size2D() / 36., 1. );
		const double force = support.Capacity( request + vertical, before.Size2D(),
											   braking || ( vertical > 0 && walk.toZ < walk.fromZ ), tick );
		const double share = vertical > 0. ? request / ( request + vertical ) : 1.;
		const double available = 100. * ( force * share ) / mass;
		const auto requested = error.GetSafeNormal() * std::min( available, target );
		static const double brakeAlpha = 1. - std::exp( -tick * 48. );
		static const double driveAlpha = 1. - std::exp( -tick * 35. );
		acceleration = FMath::Lerp( acceleration, requested, braking ? brakeAlpha : driveAlpha );
		if ( std::isfinite( traction ) )
			acceleration = acceleration.GetClampedToMaxSize( traction );
		const auto result = before + acceleration * tick;
		const bool snap = ( ( goal - result ) | error ) <= 0 ||
						  ( error.SizeSquared() < .25 && acceleration.SizeSquared() < 9. );
		if ( shoe.active() ) {
			const double fraction = Footfall( before, traversal.low ).contactFraction;
			const double load = std::max( 1., 1. / std::max( .01, fraction ) );
			return shoe.transmit( before, goal, acceleration, snap, load, tick, traction );
		}
		if ( snap ) {
			acceleration = {};
			return goal;
		}
		return result;
	}

	// Forecast once at release, using the same support and drive lag
	// on a private copy. No live actuator or effort state advances here.
	FVector stoppingPoint( FVector origin ) { return stoppingPoint( origin, Nell.Vel ); }
	FVector stoppingPoint( FVector origin, FVector v ) {
		forecast = SupportForce;
		auto shoe = purchase;
		auto acceleration = drive;
		for ( int i = 0; i < 120 && !v.IsNearlyZero(); ++i ) {
			v = velocity( v, {}, false, true, acceleration, forecast, shoe );
			origin += v * tick;
		}
		return origin;
	}

	// The stick may be turning away from an obstacle while the body is
	// still travelling into it. Probe the actual proposed first step on
	// the same private stance bank used for braking. Pay only on success.
	void beginBurst( V3 old, float yaw, FVector before, const City& city, const Cast& cast ) {
		constexpr double cone = .9238795;
		const double speed = before.Size2D();
		const auto facing = forward( yaw );
		// The dash edge can recruit a standing start. With no direction,
		// follow the body facing. Existing momentum must still agree.
		const auto direction = LastTravel.IsNearlyZero() ? facing : LastTravel;
		if ( ( before | direction ) < speed * cone || ( before | facing ) < speed * cone ||
			 ( direction | facing ) < cone )
			return;
		auto budget = Effort;
		if ( !budget.Dash() )
			return;
		auto acceleration = drive;
		forecast = SupportForce;
		const float top = FMath::Lerp( Orra::YardWalkSpeed, 720.f, sprintFraction( budget ) );
		auto shoe = purchase;
		// The stance motor may still be recruiting on the first tick
		// from rest. Follow the private copy to a short, measurable
		// displacement before charging the burst. Do not advance time
		// or pre-load a motor on the live rig.
		auto first = before;
		FVector travel{};
		constexpr double clearanceCm = 2.;
		for ( int i = 0; i < 30 && travel.Size2D() < clearanceCm; ++i ) {
			first =
				velocity( first, direction * top, true, false, acceleration, forecast, shoe, HUGE_VAL, true );
			if ( ( first | direction ) < first.Size2D() * cone )
				return;
			travel += first * tick;
		}
		if ( travel.Size2D() < clearanceCm )
			return;
		V3 ahead = old;
		ahead.xy += V2{ float( travel.X ), float( travel.Y ) } + residue;
		const auto result = city.collide( old, cast.collide( old, ahead, 28 ), 28 );
		if ( simd_any( result.xy != ahead.xy ) )
			return;
		Effort = budget;
		burstTicks = 115;
		burstDirection = direction;
	}

	void advance( Rig& rig, V2 wish, bool sprint, const City& city, const Cast& cast, bool press = false,
				  bool burst = false, const Perception& observed = {}, bool parry = false,
				  PlayerIntent intent = {}, Registry* entities = nullptr ) {
		if ( !intent.valid() )
			throw std::invalid_argument( "Invalid Nell action" );
		const Perception cue = receive( observed, tick, entities, float( supportedMassKg() ) );
		// Station changes preserve effort. A planted point from the previous
		// district must not pull either leg back across the city.
		const auto old = rig.position;
		const auto oldYaw = rig.yaw;
		receivedGuard = cue.guardImpact;
		const bool cut = simd_distance( old, lastPosition ) > 1;
		const bool offFloor = rig.airborne();
		touchdown = {};
		if ( wallStops.interval == UINT64_MAX )
			throw std::overflow_error( "Travel sequence" );
		wallStops.count = 0;
		++wallStops.interval;
		if ( traced.active() )
			traced.begin( wallStops.interval, cut );
		if ( cut )
			lift = {};
		signals.begin( intent, cut );
		if ( cut ) {
			auto& world = entities ? *entities : solo;
			auto actor = world.resolve( impact::nell );
			if ( const auto* plan = world.get<TraversalComponent>( actor ) ) {
				auto reset = *plan;
				reset.actor.state.reset();
				world.replace( actor, reset );
			}
		}
		if ( cut ) {
			float phase = expression.breathing;
			const auto lastStroke = expression.counter.stroke;
			const auto observedSerial = expression.counter.observed;
			expression = FaceDrive::initial();
			expression.counter.stroke = lastStroke;
			expression.counter.observed = observedSerial;
			expression.breathing = phase;
			if ( eyes )
				expression.prime( *eyes, listening );
		}
		if ( cut || ( escape.active() && escape.age == escape.path.state.intervals ) ) {
			escape = {};
			Dash = DodgeTime = 0;
		}
		if ( cut ) {
			traversal.reset();
			lowPace = {};
			approach = {};
			walk = {};
			residue = {};
			jump = {};
			burstTicks = 0;
			burstDirection = {};
			attention = {};
			stride = {};
			Nell.Vel = {};
			drive = strideDrive = strideVelocity = launchPoint = {};
			FacingRate = contactPhase = 0;
			strolling = true;
			initialized = false;
			response = {};
			column = {};
			Nell.Grounded = true;
			SpringTime = SpringLeft = Landing = LandingSpeed = 0;
			engineRuntime.resetForStationChange( rig.yaw );
		}
		if ( entities )
			purchase = physics::beginGround( *entities, entities->resolve( impact::nell ), old, rig.yaw,
											 cut || rig.airborne(), purchase );
		else
			purchase = {};
		const FVector before{ Nell.Vel.X, Nell.Vel.Y, 0 };
		const double speed = before.Size2D();
		LastTravel = FVector( wish.x, wish.y, 0 ).GetSafeNormal2D();
		if ( jump.recovering() ) {
			jump.elapsed += tick;
			if ( jump.elapsed >= jump.landingTime )
				jump = {};
		}
		Landing = std::max( 0.f, Landing - tick );
		const auto flight = city.approach( old );
		fitting( entities, intent,
				 !cut && !escape.active() && !parry && !press && !burst && !burstTicks &&
					 !expression.counter.active() && !jump.active() && !traversal.engaged() &&
					 traversal.low < .02f && Nell.Grounded && !expression.transfer.active() &&
					 cue.contact <= 0.f && !health.wounds.depleted(),
				 cut, float( speed ) );
		if ( gear.busy() )
			press = burst = sprint = false;
		admitEscape( rig, wish, intent, city, cast, entities,
					 cut || press || burst || cue.contact > .35f || cue.press, parry, before );
		// Integrate only while commanded, settling, attached, or carrying a
		// contact edge. A hostless rig uses the same component in its own world.
		bool routed = false;
		if ( !escape.active() && traversal.awake( intent, press ) ) {
			const bool interrupt = cue.contact > .58f || health.wounds.depleted();
			const bool allow = !lift.active && !jump.active() && !burstTicks && !expression.transfer.active() &&
							   !parry && !expression.counter.active() && !gear.busy() &&
							   !health.wounds.depleted();
			float legReserve = 1.f, grip[2] = { 1.f, 1.f };
			if ( traversal.needsContact( intent, press ) ) {
				legReserve = Effort.JumpScale();
				for ( int i = 0; i < 2; ++i ) {
					for ( int group : { OrraMuscle::Vastus, OrraMuscle::Calf, OrraMuscle::GluteMax } )
						legReserve = std::min( legReserve, PathCapacity( 2 * group + i ) );
					for ( int group : { OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm } )
						grip[i] = std::min( grip[i], PathCapacity( 2 * group + i ) );
				}
			}
			Registry& world = performance( entities );
			auto actor = world.resolve( impact::nell );
			const auto* component = world.get<TraversalComponent>( actor );
			if ( !component )
				throw std::logic_error( "Missing player traversal component" );
			const unsigned freeHands = gear.freeHands();
			const orra::Traverse command{ { old,
											rig.yaw,
											{ float( before.X ), float( before.Y ), float( Nell.Vel.Z ) },
											wish,
											intent,
											freeHands,
											press,
											Nell.Grounded,
											jump.airborne() || lift.active,
											allow,
											interrupt,
											legReserve,
											{ grip[0], grip[1] },
											runSupport( before, old.z ) } };
			const orra::Traverse::Services scene{ city, cast };
			const auto reply = actor.send( command ).run( { world, scene } );
			if ( !reply )
				throw std::logic_error( "Traversal rejected the command, motion profile or support" );
			const auto& decision = reply.value();
			if ( !world.replace( actor, decision.next ) )
				throw std::logic_error( "Traversal recipient changed" );
			traversal = decision.next.actor.state;
			routed = decision.ownsRoot;
			if ( traversal.waitingForFoot() )
				press = burst = false;
			const auto edge = decision.changes();
			using Change = player::Change;
			if ( edge.grip )
				signals.record( Change::Grip, ActionKey::Traverse, edge.grip );
			if ( edge.letGo )
				signals.record( Change::ReleaseGrip, ActionKey::Traverse, edge.letGo );
			if ( edge.plant )
				signals.record( Change::Plant, ActionKey::Traverse, edge.plant );
			if ( edge.lift )
				signals.record( Change::Lift, ActionKey::Traverse, edge.lift );
			if ( edge.lower )
				signals.record( Change::Lowered, ActionKey::Crouch );
			if ( edge.rise )
				signals.record( Change::Upright, ActionKey::Crouch );
			if ( edge.drop )
				signals.record( Change::Fall, ActionKey::Traverse );
		}
		const bool low = traversal.low > .02f;
		float walkingSpeed = 0.f;
		Nell.Sneak = low;
		Traverse = traversal.vaulting()	   ? ETraverse::Vault
				   : traversal.ladder()	   ? ETraverse::Ladder
				   : traversal.suspended() ? ETraverse::Ledge
										   : ETraverse::Free;
		Mantle = traversal.mantling();
		HookTime = Mantle ? 1.f : 0.f;
		HookLeft = Mantle ? 1.f - traversal.fraction() : 0.f;
		for ( int i = 0; i < 2; ++i )
			gripLoad[i] = traversal.grip( i );
		FVector v;
		bool pushed = false;
		bool jumpAdmitted = false;
		if ( escape.active() ) {
			routed = true;
			v = travelEscape( rig, city, cast, before, pushed, entities, cue.guardImpact );
		} else if ( routed ) {
			if ( traversal.entered ) {
				beginTraversal( rig, cut );
				walk = {};
				jump = {};
				stride = {};
				residue = {};
				burstTicks = 0;
				burstDirection = {};
				DashRun = DashJump = false;
				drive = strideVelocity = launchPoint = {};
				strolling = true;
				SpringTime = SpringLeft = 0;
			}
			if ( traversal.launched )
				Effort.Jump( false );
			rig.position = lastPosition = traversal.position;
			rig.yaw = traversal.yaw;
			FacingRate = float( std::remainder( rig.yaw - oldYaw, 2. * M_PI ) / ( tick * degree ) );
			Nell.Grounded = traversal.grounded();
			v = FVector( traversal.velocity.x, traversal.velocity.y, 0. );
			rig.speed = float( v.Size2D() );
			Nell.Vel = v;
			Nell.Vel.Z = traversal.velocity.z;
			SupportForce.Capacity( 0., speed, false, tick );
			if ( traversal.landed ) {
				Landing = YardLanding;
				LandingSpeed = traversal.landingSpeed;
				Effort.Land( LandingSpeed, rig.speed, float( v.GetSafeNormal2D() | LastTravel ), false );
				resumeAfterVault( rig, v );
			}
		} else {
			const bool quickLow = low && sprint && intent.down( ActionKey::Crouch );
			if ( low )
				sprint = burst = press = false;
			// A press buys one uninterrupted approach. Check actual momentum
			// before processing this tick's input. Space wins simultaneous edges.
			if ( burstTicks > 0 )
				--burstTicks;
			if ( burst && !press && !burstTicks && !jump.active() && Nell.Grounded )
				beginBurst( old, rig.yaw, before, city, cast );
			if ( press && !jump.active() && Nell.Grounded && city.ceiling( old, 28.f ) - old.z > 172.f ) {
				float capacity = 1;
				for ( int group : { OrraMuscle::Vastus, OrraMuscle::Calf, OrraMuscle::GluteMax } )
					for ( int i = 0; i < 2; ++i )
						capacity = std::min( capacity, PathCapacity( group * 2 + i ) );
				const float force = Effort.JumpScale() * FMath::SmoothStep( .13f, .85f, capacity );
				if ( force > .34f ) {
					jumpAdmitted = true;
					launchPoint = FVector( rig.position.x, rig.position.y, 0 );
					jump.begin( before, FVector( wish.x, wish.y, 0 ).GetClampedToMaxSize( 1 ), rig.yaw, force,
								contactPhase, walk.active() ? walk.moving : -1,
								burstTicks > 0 && ( before | forward( rig.yaw ) ) > 260. &&
									( before | forward( rig.yaw ) ) >= speed * .9238795,
								stride );
					SpringTime = float( jump.bendTime );
					Effort.Jump( jump.linked );
					burstTicks = 0;
					FacingRate = 0;
				}
			}
			DashRun = burstTicks > 0;
			DashJump = jump.linked;
			if ( DashRun ) {
				sprint = true;
				LastTravel = burstDirection;
			} else {
				burstDirection = {};
			}
			float stair = 0;
			if ( flight.count && !jump.active() && !DashRun ) {
				const float along = flight.along( old.xy );
				const float outside = std::max( -along, along - flight.count * flight.run );
				stair = float( ease( ( 180.f - outside ) / 90.f ) );
				if ( stair > 0 )
					sprint = false;
			}
			float top =
				sprint ? FMath::Lerp( Orra::YardWalkSpeed, DashRun ? 720.f : 540.f, sprintFraction( Effort ) )
					   : FMath::Lerp( Orra::YardWalkSpeed, 64.f, stair );
			// Shift requests a faster gait without leaving the crouch.
			// Share the same speed request between movement and foot planning.
			if ( low ) {
				const float amount = std::min( 1.f, simd_length( wish ) );
				const auto h = FVector( wish.x, wish.y, 0 ).GetSafeNormal2D();
				const float room = FMath::SmoothStep( 141.f, 169.f, city.ceiling( old, 71.f ) - old.z );
				const float boost = quickLow ? sprintFraction( Effort ) : 0.f;
				const auto lowSpeed = lowPace.ask( traversal.low, amount, boost, stair, room,
												   float( h | forward( rig.yaw ) ), tick );
				if ( amount > 0.f )
					top = std::lerp( top, lowSpeed / amount, FMath::SmoothStep( .02f, .96f, traversal.low ) );
			}
			// The external impulse and voluntary goal are separate.
			// Steering, hearing a hit and playing its tail never supply force.
			const auto requested =
				escape.request.pending()
					? FVector{}
					: ( DashRun ? burstDirection : FVector( wish.x, wish.y, 0 ).GetClampedToMaxSize( 1 ) ) *
						  top;
			auto goal = requested;
			if ( traversal.waitingForFoot() )
				goal = goal.GetClampedToMaxSize( traversal.approachSpeed() );
			const auto footing =
				Nell.Grounded && !jump.airborne() ? combat::Footing::Grounded : combat::Footing::Airborne;
			const auto momentum = !cut && ( damageEvents.loaded() || cue.guardImpact.serial )
									  ? recoil.transport( damageEvents, impact::nell,
														  float( supportedMassKg() ), footing, cue.guardImpact )
									  : combat::Momentum{};
			// A reaction can remove support even when no jump was requested.
			// Never grant a second takeoff while a passive lift is under way.
			if ( momentum.deltaCmps.z != 0 ) {
				if ( jump.airborne() ) {
					jump.vertical += momentum.deltaCmps.z;
					jump.retimed = true;
				} else {
					lift.push( old.z, momentum.deltaCmps.z );
				}
			}
			const bool lifted = lift.active;
			const FVector push{ momentum.deltaCmps.x, momentum.deltaCmps.y, 0 };
			pushed = push.SizeSquared() > 0;
			if ( !lifted && expression.transfer.active() &&
				 ( !requested.IsNearlyZero() || DashRun || ( press && expression.transfer.stroke ) ) ) {
				expression.transfer.handoff( walk, old, rig.yaw );
			}
			// A broad contact can ask for a catch step on this one sample.
			// Forecast the stopping place using the same actuator and mass.
			// Thumb input never inherits the direction of an external push.
			if ( !lifted && pushed && cue.travelSource && !DashRun && !jump.active() && !flight.count &&
				 !expression.transfer.active() && !walk.active() && !stride.active &&
				 requested.IsNearlyZero() && speed < 30. ) {
				const auto origin = FVector( old.x, old.y, 0 );
				const auto landing = stoppingPoint( origin + ( before + push ) * tick, before + push );
				const auto reach = ( landing - origin ).GetClampedToMaxSize( Orra::YardWalkSpeed * .274 );
				if ( reach.SizeSquared() > 1.0 ) {
					for ( int i = 0; i < 2; ++i )
						walk.feet[i] = Footprint::listening( i, origin, rig.yaw );
					auto along = local( reach.GetSafeNormal2D(), rig.yaw );
					int foot = std::abs( along.Y ) > .46 ? int( along.Y > 0. ) : 1;
					auto next = walk.feet[foot];
					next.mark += reach;
					walk.begin( Walk::Step::Start, foot, next, .274, .052 );
				}
			}

			const bool stopForTransfer = !lifted && walk.elapsed > walk.hold && walk.redirect( goal );
			const bool braking = stopForTransfer || goal.IsNearlyZero() || ( goal | before ) < 0;
			if ( !lifted && jump.preparing() ) {
				if ( jump.elapsed >= jump.bendTime - 1.e-6 ) {
					// Never sample a copy last projected by the display clock.
					project( rig, listening / 120.f );
					jump.depart( rig );
					drive = {};
					walk = {};
					stride = {};
				} else
					jump.elapsed += tick;
			}
			SpringLeft = jump.preparing() ? float( std::max( 0., jump.bendTime - jump.elapsed ) ) : 0;
			if ( !jump.active() )
				SpringTime = 0;
			// Walk's cadence and shared support are sized for a maximum
			// 69 cm step. Feed faster analog requests into the running
			// clock as soon as they actually exceed that travel budget.
			const bool wantsStride = goal.Size2D() > Orra::YardWalkSpeed + .01;
			// Return only through an actual contact. Carry the swing's
			// trajectory into the next walking step or a braking catch.
			const bool blocked = speed < .01;
			if ( !lifted && stride.active && ( !wantsStride || blocked ) && speed < 148. && !jump.active() &&
				 !cut ) {
				const int loaded = stride.side;
				const int free = 1 - loaded;
				const auto origin = FVector( old.x, old.y, 0 );
				const auto ahead = ( stride.boot[loaded].pose.mark - origin ) | goal.GetSafeNormal2D();
				if ( stride.boot[loaded].planted && ( braking || blocked || ahead >= -4. ) ) {
					walk = {};
					for ( int i = 0; i < 2; ++i )
						walk.feet[i] = stride.boot[i].pose;
					walk.velocity = stride.boot[free].velocity;
					walk.moving = free;
					const double pause = stride.boot[free].planted ? .052 : 0.;
					if ( braking || blocked ) {
						walk.placeRest( stoppingPoint( origin ), rig.yaw );
						walk.redirectStep( Walk::Step::Brake, walk.rest[free], .33, pause );
					} else {
						const auto along = goal.GetSafeNormal2D();
						const auto lane = FVector( -along.Y, along.X, 0 );
						const double time =
							std::clamp( ( ahead + 28. ) / std::max( 1., goal.Size2D() ), .23, .39 );
						const double sign = free ? 1. : -1.;
						const auto mark = origin + goal * time + along * Walk::landingLead( goal.Size2D() ) +
										  lane * sign * 6.1;
						Footprint next{ mark, std::atan2( goal.Y, goal.X ) + sign * 4.3 * degree, 0.,
										9. * degree };
						walk.redirectStep( Walk::Step::Travel, next, time, pause );
					}
					stride = {};
				}
			}
			if ( wantsStride || ( !low && speed > Orra::YardWalkSpeed + 32. ) )
				strolling = false;
			else if ( !braking || speed < 3 )
				strolling = true;
			if ( escape.request.pending() && !lifted && !jump.active() ) {
				const bool carried = stride.active && !stride.boot[0].planted && !stride.boot[1].planted;
				if ( carried ) {
					// No horizontal reaction before a real landing. Keep
					// external impacts and the common collision sweep below.
					v = before;
					drive = {};
					// Prepare the stance actuators while the ballistic body
					// keeps its momentum. No horizontal work in flight.
					const auto axis = escape.request.axis;
					const V2 planar{ float( before.X ), float( before.Y ) };
					// Aligned excess also needs the stance actuators ready.
					// Keep all horizontal velocity until a supporting tread.
					float carry = std::max( 0.f, simd_dot( planar, axis ) );
					if ( escape.request.edge == ActionKey::Step )
						carry = std::min( carry, escape.request.alongLimit );
					const double stop = simd_length( planar - axis * carry );
					const double prepare = std::min( 1710., stop * 5.8 ) * supportedMassKg() * .01;
					SupportForce.Capacity( prepare, 0., true, tick );
				} else {
					const Registry& world = performance( entities );
					const Footfall gait( before );
					const float load = float( 1. / std::max( .01, gait.contactFraction ) );
					const float grip = player::treadAcceleration(
						world, world.resolve( impact::nell ), std::clamp( BootWater, 0.f, 1.f ),
						std::clamp( city.climate( old ).snowCover, 0.f, 1.f ), std::max( 1.f, load ) );
					const auto axis = escape.request.axis;
					const auto along = FVector{ axis.x, axis.y, 0 };
					const double cap = escape.request.collecting ? escape.request.alongLimit : before.Size2D();
					const auto desired = along * std::clamp( before | along, 0., cap );
					v = velocity( before, desired, false, true, drive, SupportForce, purchase, grip );
				}
			} else {
				v = lifted || jump.airborne() ? before
					: jump.preparing()		  ? jump.drive()
									   : velocity( before, stopForTransfer ? FVector{} : goal, sprint, braking,
												   drive, SupportForce, purchase );
			}
			// The stance motors have memory even when support disappears.
			// Loading recruits against horizontal acceleration. Free flight lets
			// residual tension decay without treating it as propulsive ground force.
			if ( lifted || jump.preparing() || jump.airborne() ) {
				const double kg = supportedMassKg();
				const double thrust =
					!lifted && jump.preparing() ? ( v - before ).Size2D() * .01 * kg / tick : 0.;
				SupportForce.Capacity( thrust, speed, ( ( v - before ) | before ) < 0, tick );
			}
			// Apply external momentum after active thrust, before both collision
			// sweeps. Existing velocity carries it through flight and braking.
			if ( pushed )
				v += push;
			const auto toward = cue.markCm.xy - old.xy;
			const bool followMark = cue.fixed && cue.target && cue.interest > 0.f &&
									simd_length_squared( toward ) > 1.f && !sprint && !jump.active();
			walk.facingMode( low || followMark, traversal.low );
			const bool locked = lifted || jump.preparing() || jump.airborne() || ( low && !followMark );
			// During the opening recruitment delay both Listening soles are
			// still attached to the seat. Turn once the footprints latch.
			const bool backing = walk.onRun && ( goal | forward( walk.goal.yaw ) ) < 0.;
			if ( !locked && !backing && !requested.IsNearlyZero() &&
				 ( stride.active || walk.active() || v.Size2D() > .01 ) ) {
				const double turnIntent =
					std::remainder( ( followMark ? std::atan2( toward.y, toward.x )
												 : std::atan2( requested.Y, requested.X ) ) -
										rig.yaw,
									2. * M_PI ) /
					degree;
				// The torso can follow the command farther during a running
				// release. Walking shares the turn between successive supports.
				const double gap = stride.active ? Walk::turnRoom( rig.yaw, turnIntent, stride.boot[0].pose,
																   stride.boot[1].pose, 100. )
								   : walk.active() && !walk.onRun ? walk.turnOverFeet( rig.yaw, turnIntent )
																  : turnIntent;
				const double limit = sprint ? 412. : 472.;
				const double rate = std::clamp( gap * 9., -limit, limit );
				static const double turnAlpha = 1. - std::exp( -19. * tick );
				FacingRate += ( rate - FacingRate ) * turnAlpha;
				if ( std::abs( gap ) <= std::abs( FacingRate * tick ) && gap * FacingRate >= 0 ) {
					rig.yaw += gap * degree;
					FacingRate = 0;
				}
			} else {
				static const float turnDecay = std::exp( -23.f * tick );
				FacingRate *= turnDecay;
			}
			rig.yaw = FMath::UnwindRadians( rig.yaw + float( FacingRate * tick * degree ) );

			// Keep the fraction below one float ULP over kilometres of travel.
			const V2 proposedVelocity{ float( v.X ), float( v.Y ) };
			const V2 delta = proposedVelocity * tick + residue;
			V3 proposed = old;
			proposed.xy += delta;
			// Keep non-walkable plinths solid for the complete flight. Testing
			// only the elevated root could let the landing finish inside one.
			V3 base = old;
			if ( jump.airborne() )
				base.z = jump.floor;
			else if ( lifted )
				base.z = lift.floorCm;
			physics::travel::Trace observedTravel{};
			observedTravel.old = old;
			observedTravel.proposed = proposed;
			observedTravel.afterCast = cast.collide( old, proposed, 28 );
			observedTravel.dt = tick;
			observedTravel.kg = supportedMassKg();
			observedTravel.aloft = lifted || jump.airborne();
			observedTravel.verticalCmps = lifted ? lift.speedCmps : jump.vertical;
			V3 next = traversal.collideWithEvidence( city, base, observedTravel.afterCast, 28, observedTravel );
			observedTravel.afterTravel = next;
			physics::FlightInterval crossing;
			if ( lifted )
				crossing = lift.move( city, old, next, tick );
			else if ( jump.airborne() )
				crossing = jump.advance( old, next, city );
			const bool landed = crossing.landed;
			// Use the swept displacement up to first support. The vertical
			// displacement is already present in the root of the rig.
			if ( lifted && expression.transfer.active() )
				expression.transfer.transport( old, next, landed ? crossing.firstFloorS / tick : 1. );
			Nell.Grounded = !jump.airborne() && !lift.active;
			residue = delta - ( proposed.xy - old.xy );
			for ( int i = 0; i < 2; i++ )
				if ( next[i] != proposed[i] ) {
					residue[i] = 0;
					double& axis = i == 0 ? v.X : v.Y;
					const double achieved = ( next[i] - old[i] ) / tick;
					const auto closed = std::clamp( achieved, std::min( 0., axis ), std::max( 0., axis ) );
					observedTravel.record( i, next, crossing, v.X, v.Y, closed );
					axis = closed;
				}
			observedTravel.settled.interval = wallStops.interval;
			wallStops = observedTravel.settled;
			if ( !cut && ( momentum.origin.count || traced.active() ) ) {
				const auto owner =
					entities ? combat::ArrestBinding::read( *entities, impact::nell ) : combat::ArrestBinding{};
				traced.advance( owner, momentum, proposedVelocity, V2{ float( v.X ), float( v.Y ) }, wallStops,
								observedTravel.aloft, landed ? landings + 1 : 0 );
			}
			if ( !lifted && jump.preparing() && ( pushed || simd_any( next.xy != proposed.xy ) ) ) {
				// A collision spends momentum even if the obstruction clears on
				// the very next tick. Keep only the surviving components.
				jump.initial = jump.velocity = v;
				jump.bearing = local( v.GetSafeNormal2D(), rig.yaw );
				jump.reach = ease( v.Size2D() / 140. );
				if ( jump.linked && ( ( v | forward( rig.yaw ) ) <= 260. || jump.bearing.X < .9238795 ) ) {
					// Capture once at the fixed clock before changing gait.
					// A display sample can select different Listening keys.
					project( rig, listening / 120.f );
					jump.snapshot( rig );
					jump.interruptedAt = jump.elapsed - tick;
					jump.linked = DashJump = false;
					jump.launch *= ( 210. + 12. * jump.reach ) / 325.;
				}
			}
			rig.position = next;
			if ( Nell.Grounded && !landed )
				rig.position.z = city.floor( next );
			lastPosition = rig.position;
			Nell.Vel = v;
			rig.speed = float( v.Size2D() );
			if ( low && Nell.Grounded && !lifted && !jump.active() && !DashRun ) {
				// Account for real motion after both sweeps. A shove into
				// a wall, a stationary stick or a cut cannot raise the ribs.
				const float progress = float( v | requested.GetSafeNormal2D() );
				walkingSpeed =
					requested.IsNearlyZero() || braking
						? std::min( rig.speed, lowPace.carried.Value )
						: std::clamp( progress, 0.f,
									  std::max( float( requested.Size2D() ), lowPace.carried.Value ) );
			}
			// Losing forward momentum to an obstruction still ends the burst.
			// An accelerating start below long-jump speed is valid.
			const bool arrested =
				v.IsNearlyZero() && ( !before.IsNearlyZero() || simd_any( next.xy != proposed.xy ) );
			if ( DashRun && ( arrested || ( v | burstDirection ) < v.Size2D() * .9238795 ||
							  ( speed > 260. && rig.speed <= 260.f ) ) ) {
				DashRun = false;
				burstTicks = 0;
				burstDirection = {};
			}
			// A wall can remove the entire normal speed in one tick.
			// Keep actual travel and collision response instantaneous. A
			// loaded leg needs several ticks to change its stride amplitude.
			const auto release = v - strideVelocity;
			if ( Nell.Grounded && !jump.preparing() && !landed && strideVelocity.Size2D() > v.Size2D() &&
				 release.Size2D() > 50. )
				strideVelocity += release.GetClampedToMaxSize( 50. );
			else
				strideVelocity = v;
			const auto cycle = approachCycle( strideVelocity );
			// A directed gesture normally gathers its free boot to the
			// departure point. External momentum moves that destination.
			// Retire only the step, retaining both the gesture and the
			// support leg. Walk uses the same actuator forecast as braking.
			auto& transfer = expression.transfer;
			if ( ( lifted && landed && transfer.suspended ) ||
				 ( !lifted && Nell.Grounded && pushed && transfer.stroke ) ) {
				const auto stop = stoppingPoint( { next.x, next.y, 0 }, v );
				transfer.handoff( walk, { float( stop.X ), float( stop.Y ), 0.f }, rig.yaw, true );
			}
			if ( landed ) {
				Landing = YardLanding;
				LandingSpeed = float( -crossing.descendingCmps );
				const float f = float( crossing.firstFloorS / tick );
				const auto point = simd_make_float3( old.xy + f * ( next.xy - old.xy ), next.z );
				touchdown = { ++landings,
							  point,
							  { float( .01 * v.X ), float( .01 * v.Y ), -LandingSpeed * .01f },
							  f,
							  float( supportedMassKg() ) };
				const float alignment = float( v.GetSafeNormal2D() | LastTravel );
				Effort.Land( LandingSpeed, rig.speed, alignment, false );
				if ( !lifted ) {
					const FVector origin( next.x, next.y, 0 );
					const bool flowing = rig.speed > 270.f;
					// Use the same braking law for the footprint forecast and the
					// first grounded step. A walking forecast outlasts a running stop.
					strolling = !flowing && ( !sprint || goal.IsNearlyZero() ) &&
								rig.speed <= Orra::YardWalkSpeed + 32.;
					if ( flowing ) {
						stride.land( cycle, origin, rig.yaw, v.GetSafeNormal2D(), jump.lead );
						contactPhase = stride.phase();
					}
					// A completely blocked running load can land with zero
					// reach. Its final flight pose still owns both foot targets.
					if ( !flowing && ( jump.reach > .01 || jump.interruptedAt >= 0 ) ) {
						walk = {};
						for ( int i = 0; i < 2; ++i )
							walk.feet[i] = jump.arrival( i, origin, rig.yaw );
						if ( LastTravel.IsNearlyZero() ) {
							walk.placeRest( stoppingPoint( origin ), rig.yaw );
							walk.begin( Walk::Step::Brake, 1 - jump.lead, walk.rest[1 - jump.lead], .32, 0 );
						} else {
							walk.moving = jump.lead;
							walk.stride( origin, rig.yaw, LastTravel * Orra::YardWalkSpeed, false );
							walk.hold = 0;
						}
					}
				}
			}
			const bool beginRun =
				!lifted && !stride.active && !walk.onRun && !jump.active() && !braking && wantsStride &&
				( !walk.active() || ( rig.speed > Orra::YardWalkSpeed && !walk.approachingHeel() ) ) &&
				rig.speed > 0.f;
			if ( beginRun ) {
				stride.begin( walk, { old.x, old.y, 0 }, oldYaw, goal, cycle, contactPhase );
				walk = {};
			}
			if ( stride.active && !landed && Nell.Grounded ) {
				stride.advance( cycle, { next.x, next.y, 0 }, rig.yaw, v, before, FacingRate * degree );
				contactPhase = stride.phase();
			}
			if ( !expression.transfer.active() && !landed && Nell.Grounded &&
				 !( jump.preparing() && jump.moving < .5 ) &&
				 ( ( strolling && !stride.active ) || walk.active() ) ) {
				const FVector origin{ old.x, old.y, 0 };
				const auto walkIntent =
					rig.speed > .01 || stopForTransfer
						? ( wantsStride ? goal.GetClampedToMaxSize( Orra::YardWalkSpeed ) : goal )
						: FVector{};
				if ( !jump.active() && !walk.onRun && walkIntent.IsNearlyZero() && rig.speed < .01f )
					walk.prepareRear( city, next, rig.yaw, traversal.lowRate );
				if ( walk.active() && !walk.onRun && walkIntent.IsNearlyZero() ) {
					static const double stopExpm1 = std::expm1( 23. * tick );
					const double yaw = rig.yaw + FacingRate * tick * degree / stopExpm1;
					if ( !walk.stopping() )
						walk.stop( stoppingPoint( { next.x, next.y, 0 } ), yaw );
					// A wall can shorten the stop. Only change the destination
					// of a future step, never overwrite the foot now in support.
					else if ( rig.speed < .01 )
						walk.placeRest( { next.x, next.y, 0 }, yaw );
				}
				walk.advance( origin, oldYaw, walkIntent, v, flight );
				if ( walk.active() ) {
					const bool align =
						walk.step == Walk::Step::Start && walk.elapsed <= tick && !bodyWeight && !armWeight;
					contactPhase = walk.supportPhase( contactPhase, align );
					if ( align )
						response.Facing.Reset( float( contactPhase / degree ) );
				}
			}
			if ( contactPhase < 0 )
				contactPhase += 2 * PI;
			if ( contactPhase >= 2 * PI )
				contactPhase -= 2 * PI;
			rig.phase = contactPhase;
			walk.load += ( ( walk.onRun && walk.fromZ != walk.toZ ? 1. : 0. ) - walk.load ) * .08;
			Nell.Vel.Z = jump.airborne() ? jump.vertical : lift.speedCmps;
		}
		const auto cycle = approachCycle( strideVelocity );
		// Recruit against the previous completed muscle state. No separate
		// work meter and no duplicate effort step for a caught hand.
		// Space and an accepted G launch keep their own movement.
		// Read the existing bilateral reserve once, before charging it.
		const bool combatFree = !escape.active() && !escape.request.pending() && !health.wounds.depleted();
		const bool equipmentReady = !routed && !Attached() && gear.ready();
		const auto edge = combat::read( intent, parry );
		const uint8_t held = combat::heldGuard( intent );
		auto& attempt = expression.counter;
		auto path = [&]( int i ) { return PathCapacity( i ); };
		const bool request = edge != combat::Command::None || held || attempt.queued != combat::Command::None;
		const float arms =
			request ? combat::bilateral( path, OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm )
					: 0.f;
		const float legs =
			request ? combat::bilateral( path, OrraMuscle::Vastus, OrraMuscle::GluteMax, OrraMuscle::Calf )
					: 0.f;
		// The previous high sighting can leave the view cone once it
		// crosses above the brow. Recall only the same observed caller.
		auto offer = cue;
		if ( combat::returning( edge ) && cue.challenger && expression.attended == cue.challenger &&
			 cue.warning == 0.f && expression.overhead > .17f )
			offer.overhead = expression.overhead;
		const auto demand =
			attempt.awake( edge, held )
				? attempt.step( offer, edge,
								{ combatFree && !cut && !press && !DashRun, equipmentReady,
								  Nell.Grounded && !jump.active(), rig.speed, Effort.Burst, Effort.Form, arms,
								  legs, held, entities, combat::Authority{ health.wounds.disabled() } } )
				: 0.f;
		if ( demand > 0.f )
			Effort.Action( demand );
		expression.prepareAction();
		if ( cue.guardImpact.serial || expression.returned.awake )
			expression.reactToGuard( cue, old, oldYaw, float( supportedMassKg() ) );
		lowPace.move( traversal.low, walkingSpeed, tick );
		const auto loss = expression.injury.step(
			damageEvents, combat::ResponseFrame{ old, oldYaw, expression.injury.hipCm }, tick );
		const auto notice = expression.recognition.observe( cue, tick );
		expression.transfer.step(
			cue, notice, city, rig.position, rig.yaw, loss,
			!routed && !cut && !escape.active() && !gear.busy() && !walk.active() && !jump.airborne() &&
				!stride.active && !flight.count && Nell.Grounded &&
				( rig.speed < .5f || expression.transfer.active() || ( pushed && speed < .5 ) ) &&
				!jump.recovering() && ( !jump.active() || expression.transfer.active() ),
			attempt, damageEvents );
		const bool playing = attempt.phase == combat::Sequence::Phase::Play;
		StrikeTime = playing ? combat::plan( attempt.move ).end * tick : 0.f;
		Strike = playing ? StrikeTime - attempt.age * tick : 0.f;
		Parry = attempt.eligible() ? tick : 0.f;
		Nell.Block = attempt.guard || expression.brace > .52f || cue.contact > .25f;
		for ( int i = 0; i < 2; ++i )
			guardLoad[i] =
				std::max( expression.brace * expression.physicalArmPaths( i )[FaceDrive::Brachialis].pull,
						  expression.action.palmLoad( i == 0 ) );
		if ( cue.guardImpact.serial ) {
			const int side = anatomy::armSide( cue.guardImpact.site );
			guardLoad[side] = std::max( guardLoad[side], cue.guardImpact.load );
		}
		exposure( city.exposure( rig.position ), rig.speed );
		driveEffort( tick, contactPhase );
		{
			// Feed Frontier Engine CharacterControllerOrchestrator (and its single owned
			// PhysiologyExertionSystem, CharacterMovementController, TraversalDetector,
			// KineticFlowEngine, LoadBalanceAndFootingSolver) strictly from Nell's
			// admitted simulation state so rejected inputs remain digest-invariant.
			::engine::character::CharacterIntent charIntent{};
			const float horizSpeed = float( v.Size2D() );
			if ( DashRun ) {
				charIntent.moveWorldXY = V2{ float( burstDirection.X ), float( burstDirection.Y ) };
				charIntent.moveMagnitude01 = 1.0f;
				charIntent.sprintHeld = true;
				charIntent.dashPressed = ( burstTicks == 115 );
			} else if ( horizSpeed > 0.5f ) {
				const float mag = std::clamp( horizSpeed / 540.0f, 0.0f, 1.0f );
				charIntent.moveWorldXY = V2{ float( v.X ) / horizSpeed, float( v.Y ) / horizSpeed } * mag;
				charIntent.moveMagnitude01 = mag;
				charIntent.sprintHeld = sprint && !low;
			}
			charIntent.hasExplicitFacing = true;
			charIntent.desiredFacingYawRad = rig.yaw;
			charIntent.crouchHeld = low;
			charIntent.jumpPressed = jumpAdmitted;
			charIntent.jumpHeld = jump.active();
			charIntent.dodgePressed = escape.active() && escape.age == 1;
			charIntent.blockHeld = Nell.Block;
			charIntent.traversalPressed = routed && traversal.entered;
			const unsigned freeHands = gear.freeHands();
			charIntent.handAvailability = freeHands >= 2u
											  ? ::engine::character::HandAvailability::BothFree
											  : ( freeHands == 1u
													  ? ::engine::character::HandAvailability::RightOccupied
													  : ::engine::character::HandAvailability::BothOccupied );

			::engine::character::CharacterTickContext charCtx{};
			charCtx.terrain.wetness01 = std::clamp( BootWater, 0.0f, 1.0f );
			charCtx.terrain.frictionCoeff = std::clamp( 0.92f - 0.35f * charCtx.terrain.wetness01, 0.30f, 1.0f );
			charCtx.physiologyEnv.ambientTempC = skin.local.airC;
			charCtx.physiologyEnv.relativeHumidity01 = std::clamp( skin.local.relativeHumidity, 0.0f, 1.0f );
			charCtx.physiologyEnv.airSpeedMPerS = std::max( 0.05f, simd_length( skin.local.windMps ) );
			charCtx.physiologyEnv.clothingInsulationClo = 0.65f;
			charCtx.physiologyEnv.autonomicThreat01 =
				std::clamp( std::max( { cue.warning, cue.loom, cue.contact } ), 0.0f, 1.0f );
			charCtx.braceLeft01 = std::clamp( guardLoad[0], 0.0f, 1.0f );
			charCtx.braceRight01 = std::clamp( guardLoad[1], 0.0f, 1.0f );
			charCtx.hasInspectableItem = gear.ready();
			charCtx.rootMotion.deltaWorldCm =
				V3{ float( rig.position.x - old.x ), float( rig.position.y - old.y ), 0.0f };
			charCtx.rootMotion.deltaYawRad = float( std::remainder( rig.yaw - oldYaw, 2. * M_PI ) );
			charCtx.rootMotion.translationAuthority01 = 1.0f;
			charCtx.rootMotion.rotationAuthority01 = 1.0f;
			charCtx.rootMotion.ignoreGravity = !Nell.Grounded;
			charCtx.allowRootMotionLock = routed || escape.active();

			(void)engineRuntime.orchestrator.tick( EngineCharacterRuntime::groundWorld(), charIntent, charCtx,
												   tick );
			ORRA_MARK_MODULE_RAN( "Biomechanics/PhysiologyExertion" );
			ORRA_MARK_MODULE_RAN( "Character/CharacterControllerOrchestrator" );
			ORRA_MARK_MODULE_RAN( "Character/CharacterMovementController" );
			ORRA_MARK_MODULE_RAN( "Character/TraversalDetector" );
			ORRA_MARK_MODULE_RAN( "Character/KineticParkourAndFlow" );
		}
		// The preceding interval is already accounted for by receive().
		// These are the actual accepted actions and solved supports for
		// the coming interval. A free or an occupied hand may be quiet.
		if ( health.wounds.active() ) {
			const auto& recipients = contacts.recipients( entities, impact::nell );
			impact::RestGate::Posture activity{};
			activity.supported = Nell.Grounded && !routed && !Attached() && !jump.active();
			activity.moving =
				rig.speed > .5f || !simd_all( wish == V2{} ) || walk.active() || stride.active || DashRun;
			activity.engaged = attempt.active() || attempt.guard != 0 || cue.guardImpact.serial != 0 ||
							   cue.contact > 0.f || cue.press > 0.f;
			activity.threat = cue.warning > 0.f || cue.challenger != 0 || cue.loom > 0.f;
			activity.evading = rig.evading() || DodgeTime > 0.f;
			activity.changingGear = rig.changingGear();
			activity.recovering = cut || expression.transfer.active() || jump.recovering();
			if ( !restGate.update( recipients, health, impact::nell, activity ) )
				throw std::logic_error( "Unbound rest activity" );
		}
		rig.breath = Effort.Breath;
		rig.flush = SkinFlush;
		for ( int i = 0; i < PathCount; i++ )
			rig.muscles[i / 4][i % 4] = float( MuscleWork[i].Motor.Activation ) * pathFunction( i );
		const auto motion = local( v, rig.yaw ), change = local( v - before, rig.yaw );
		integrate( cycle, routed ? FVector{} : motion, routed ? FVector{} : change );
		expression.advance(
			rig, cue, notice, Effort,
			.5f * ( PathCapacity( 2 * OrraMuscle::Vastus ) + PathCapacity( 2 * OrraMuscle::Vastus + 1 ) ),
			eyes.get(), ( listening + 1 ) % ListeningTicks );
		listening = ( listening + 1 ) % ListeningTicks;
		project( rig, listening / 120.f, &handoff, cut );
		if ( escape.active() && escape.roll() )
			escape.observe( rig, city );
		// Commit feedback only from the simulated pose. A fractional render
		// sample can replace the public bone array between ticks.
		expression.injury.capture( rig.bones[anatomy::Pelvis], float( hipCentre.Z ) );
		expression.carriage.armMoment = FaceDrive::Carriage::balance( rig );
		expression.sights( rig, eyes.get(), listening, city, cast, eyes ? performance( entities ) : solo,
						   destination( rig ) );
		skirt.solve( rig, motion, change, float( FacingRate * degree ), cut, dress.study.get() );
		dress.step( rig, listening, cut );
		const auto airKgM3 = physics::airDensityKgM3( skin.local.airC, skin.local.relativeHumidity );
		hairMotion.step( rig.bones[2], rig.bones[1], rig.position, rig.yaw, cut, rig.hair, skin.local.windMps,
						 skin.water, airKgM3 );
		const TempleHand hands[2] = { TempleHand::fromRig( rig ), TempleHand::fromRig( rig, 1 ) };
		const auto& receiver = performance( entities );
		const auto pads = gatherContacts( receiver, receiver.resolve( impact::nell ), hands );
		advanceStrands( rig, cut, airKgM3, pads.touch );
		jewels.step( rig, listening, cut );
		pendants.step( rig.bones[2], rig.position, rig.yaw, cut, rig.neckline, jewels.lace() );
		templeMotion.step( rig.bones[2], rig.bones[1], rig.position, rig.yaw, pads.near, rig.neckline, cut,
						   rig.temple, skin.local.windMps, skin.water, airKgM3 );
		if ( rainTrace.needed( skin ) ) {
			const auto finalFace = combat::ReceivingPose::capture( rig.bones, rig.hands, rig.face, rig.eyes,
																   listening, rig.yokeWeight, rig.neckline );
			rainTrace.step( skin, finalFace, tick );
		}
		signals.active( rig.actions() );
		if ( offFloor != rig.airborne() )
			signals.record( rig.airborne() ? player::Change::Takeoff : player::Change::Touchdown );
		signals.finish( simd_any( old != rig.position ), oldYaw != rig.yaw, rig.supportedForSave() );
	}

	void integrate( const Footfall&, FVector, FVector );
	void project( Rig&, float time, gesture::Handoff* commit = nullptr, bool cut = false ) const;
};

// The weight transfer, column and arms all advance on the contact tick.
// Projecting the skeleton between ticks is read-only.
void Rig::Impl::integrate( const Footfall& cycle, FVector v, FVector shove ) {
	const bool init = !initialized;
	const float speed = float( v.Size2D() );
	const float pace = FMath::SmoothStep( 0.f, 116.f, speed );
	static const float fastFollow = 1 - std::exp( -tick * 17.f );
	static const float slowFollow = 1 - std::exp( -tick * 11.f );
	const float follow = speed > 12 ? fastFollow : slowFollow;
	strideDrive = FMath::Lerp( strideDrive, v.GetSafeNormal2D() * pace, follow );
	travel = float( strideDrive.Size() );
	auto& r = response;
	if ( init )
		r.Reset( 0, 0, false, false );
	// Engage the torso while the receiving ankle is still rolling.
	// Keep the last transfer until the landing. The chest then follows
	// through while the independent Listening performance takes over.
	const double settling = walk.active() && walk.stopping() ? ease( walk.elapsed / walk.duration ) : 0.;
	const double support = walk.active() && !walk.onRun ? .73 * ( 1. - settling ) : 0.;
	const float action = stride.active ? 1.f : std::max( pace, float( support ) );
	const float rest = r.Rest.Step( 1 - action, action > 0 ? 25.f : 10.f, tick );
	const float seat = FMath::SmoothStep( .004f, .999f, rest );
	r.Transfer( seat, true, init, tick );
	bodyWeight = 1 - r.Supported;
	armWeight = 1 - FMath::SmoothStep( .005f, .98f, r.Yoke.Value );
	const float leap = float( jump.weight() ), dip = float( jump.compression() ),
				liftArm = float( jump.driveArm() );
	const float fold = float( jump.fold() ), sideLead = jump.lead ? 1.f : -1.f;
	// The trailing leg recovers before the feet reach forward. Let its
	// opposite shoulder follow, then carry the chest into the catch.
	const float gatherArms = jump.linked ? float( ease( ( jump.arc() - .22 ) / .35 ) ) * leap : 0.f;
	const float sweep = gatherArms * ( 1.f - float( ease( ( jump.arc() - .72 ) / .28 ) ) );
	const float reachDown = gatherArms * float( ease( ( jump.arc() - .48 ) / .32 ) );
	// Continue the curl as the knees open. Cross-fade to the measured
	// landing compression, so retracting the feet cannot raise the ribs.
	const float catchFold = reachDown * ( 1.f - fold ) * ( 1.f - dip );
	const float direction = float( jump.bearing.X ), lateralJump = float( jump.bearing.Y );
	// Let the focus dip toward the receiving tread before the pelvis
	// catches, then lift the chin as the body comes back underneath.
	const auto accel = shove / tick;
	column.Run.Step( v.X, accel.X, true, tick, init );
	const float sink = FMath::SmoothStep( 0.f, 1500.f, float( -( accel | v.GetSafeNormal2D() ) ) );
	column.Support( accel, FacingRate, sink, tick, init );
	const float side = column.Side.Value, steer = column.Pivot.Value;
	const GroundCarriage ground( r, cycle, walk, stride, contactPhase, strideDrive, column.Fore.Value, side,
								 steer, column.Sink.Value, column.Run.Launch.Value, Effort.Imbalance() );
	FRotator gaze( -6. * walk.load - 3. * leap - 3.5 * dip - 6. * landingLook() * leap,
				   12. * lateralJump * leap, -2. * lateralJump * fold );
	gaze += ground.look * ( 1. - leap );
	// A held rise can reverse while the ribs are still gathered.
	// Carry the unfolding pose through that reversal. Taking the
	// instantaneous derivative as its blend weight sends both arms
	// back towards idle before the legs can accept the next step.
	if ( init || traversal.low == 0.f )
		unfolding.Reset( 0.f );
	const float opening = FMath::SmoothStep( .05f, 1.25f, -traversal.lowRate );
	unfolding.Step( opening, opening > unfolding.Value ? 42.f : 20.f, tick );
	const gesture::LowCarriage low( traversal.low, traversal.lowRate, strideDrive, ground.Support, ground.Turn,
									column.Sink.Value, lowDrive(), ground.Passing, unfolding.Value,
									lowPace.carried.Value );
	lowShift = low.offset();
	traversalLook( gaze, low );
	static const double followEye = 1. - std::exp( -tick * 16. );
	attention = attention * ( 1. - followEye );
	attention += gaze * followEye;
	const float torque = sideLead * float( jump.reach ) * ( dip - 1.3f * liftArm - .6f * fold );
	bodyWeight += leap * ( 1.f - bodyWeight );
	armWeight += leap * ( 1.f - armWeight );
	bodyWeight += traversalWeight() * ( 1.f - bodyWeight );
	armWeight += std::max( low.upperShare(), traversal.shape().weight ) * ( 1.f - armWeight );
	centre = hipCentre + ground.Centre;
	Orra::FTrunkPose pose;
	pose.Lower = ground.Lumbar;
	pose.Ribs = ground.Ribs;
	pose.Lower.Pitch -= 5.f * walk.load;
	pose.Ribs.Pitch -= 3.f * walk.load;
	pose.Brace = .14f * walk.load + armWeight * .22f * travel + .39f * dip + .19f * fold + .11f * leap;
	pose.Shove = shove;
	pose.Slack = std::min( 1.f, Effort.Heavy() + .5f * Effort.Imbalance() );
	pose.Carriage = travel * ( 1 - cycle.Jog ) * ( 1 - leap );
	const float tension = .17f * travel;
	const float pivot = .79f * steer + .45f * ground.Turn;
	const float press = .14f * ground.Compression + .25f * dip + .11f * fold;
	for ( int i = 0; i < 2; i++ ) {
		pose.Clavicle[i] = ground.clavicle[i];
		const float sign = i ? 1 : -1;
		const float hold = sign * ( side - .48f * ground.Support ), coil = sign * pivot;
		pose.WallDrive[0][i] = .49f * pose.Brace + armWeight * ( .16f * hold + .12f * coil );
		pose.WallDrive[1][i] = .31f * pose.Brace + armWeight * ( .32f * press + .11f * hold + .09f * coil );
		pose.WallDrive[2][i] = .27f * pose.Brace - armWeight * .12f * coil;
		pose.Effort[i] = armWeight * ( tension + .09f * hold );
		pose.Effort[2 + i] = armWeight * ( .45f * tension + .69f * hold );
		pose.Effort[4 + i] = armWeight * ( .47f * tension + .82f * coil + .21f * hold + .14f * press );
		pose.Effort[6 + i] = armWeight * ( .5f * tension - .82f * coil + .21f * hold + .14f * press );
		pose.Effort[8 + i] = armWeight * ( .42f * tension + .29f * std::abs( pivot ) );
		pose.Effort[10 + i] = armWeight * ( press + .1f * hold );
	}
	column.CapturedLift = 1 - armWeight;
	column.WalkWeight = travel;
	for ( int i = 0; i < UE_ARRAY_COUNT( column.Muscle.Loss ); i++ )
		column.Muscle.Loss[i] = 1 - PathCapacity( LimbCount + i );
	auto chest = ground.Sternum;
	chest.Pitch -= 2.8f * Effort.Heavy();
	auto pelvisPose = ground.Pelvis;
	if ( jump.active() ) {
		const double bend = jump.depth();
		const double low = jump.recovering() ? 4.5 : jump.airborne() ? 4.5 * jump.arc() : 0.;
		const auto shifted = hipCentre + FVector( -5.3 * dip + 2.8 * liftArm * direction,
												  2.4 * lateralJump * dip, -bend * dip - low * leap );
		centre = FMath::Lerp( centre, shifted, leap );
		if ( jump.airborne() )
			centre = FMath::Lerp( jump.launchHip, centre, ease( jump.arc() / .31 ) );
		pelvisPose = pelvisPose * ( 1. - leap );
		pelvisPose += FRotator( -7. * dip, 6. * torque, 4. * lateralJump * leap );
		pose.Lower = pose.Lower * ( 1. - leap );
		pose.Ribs = pose.Ribs * ( 1. - leap );
		pose.Lower += FRotator( -5. * dip - 2. * fold, 1.6 * torque, 3. * lateralJump * liftArm );
		pose.Ribs += FRotator( -3. * dip - 2. * fold, -3. * torque, 1.8 * lateralJump * dip );
		chest = chest * ( 1. - leap );
		if ( jump.linked ) {
			// The pelvis rolls under the lifted knees. Let the column
			// distribute the opposing curl into the ribs and shoulders.
			if ( jump.airborne() )
				pelvisPose.Pitch += ( 21. + 14. * fold ) * ease( jump.arc() / .205 ) *
									( 1. - ease( ( jump.arc() - .66 ) / .28 ) );
			pose.Lower.Pitch -= 5. * fold + 3. * dip;
			pose.Ribs.Pitch -= 4. * fold + 2. * dip;
			chest.Pitch -= 14. * fold + 10. * dip;
			const double unwind = sideLead * sweep;
			pose.Lower.Yaw -= 3. * unwind;
			pose.Ribs.Yaw -= 8. * unwind;
			pose.Ribs.Pitch -= 3. * reachDown + 5. * catchFold;
			chest.Pitch -= 9. * reachDown + 19. * catchFold;
			chest.Yaw -= 3. * torque + 21. * unwind;
			chest.Roll += 4. * unwind;
		}
		chest += FRotator( -( 24. - 12. * jump.run ) * dip - 8. * fold -
							   ( 4. + 8. * std::max( 0.f, direction ) ) * leap,
						   -8. * torque + 4. * lateralJump * leap, -9. * lateralJump * leap );
		for ( int i = 0; i < 2; ++i ) {
			pose.Clavicle[i] = FRotator( 3. * liftArm, ( i ? 1. : -1. ) * ( 4. * dip - 5. * liftArm ), 0 );
			pose.Effort[4 + i] += .21f * leap + .38f * dip;
			pose.Effort[6 + i] += .21f * leap + .28f * fold;
		}
	}
	traversalSpine( pelvisPose, chest, pose, low );
	column.Solve( pelvisPose.Quaternion(), chest.Quaternion(), leap * .58f, tick, init, pose );

	const float rate = ( 23 + 9 * cycle.Jog ) * ( 1 - .39f * leap );
	for ( int i = 0; i < 2; i++ ) {
		const float sign = i ? -1 : 1;
		const float balance = Effort.Imbalance() * ( 3.5f + 3 * travel );
		float elbow = ground.flexion[i];
		auto upper = ground.humerus[i];
		if ( jump.active() ) {
			// Positive pitch brings the hand forward. Lead with the arm opposite the raised knee.
			const float arm = -sign * sideLead * float( jump.reach );
			const float open = liftArm + .56f * fold;
			const float push = jump.preparing() ? ( -22.f + 16.f * float( jump.run ) ) * dip : 9.f * dip;
			const float arc = 4 + push + ( 26 - 16 * arm ) * liftArm + ( 11 - 10 * arm ) * fold;
			upper = upper * ( 1 - leap );
			upper += FRotator( arc, sign * ( 7. + 6. * open ) - 8. * lateralJump,
							   sign * ( 9. + 14. * open + balance ) - 8. * lateralJump ) *
					 leap;
			elbow = FMath::Lerp( elbow, 19 + 13 * dip + 17 * fold + 12 * liftArm + 6 * arm, leap );
			if ( jump.linked ) {
				// The near-knee elbow opens first. The other arm
				// completes its forward swing before returning under
				// the shoulder. Keep the wrist aligned with the forearm.
				const float release = arm > 0 ? gatherArms : reachDown;
				upper.Pitch += ( 7. - 8. * arm ) * liftArm + 14. * fold + 18. * arm * sweep - 12. * reachDown;
				upper.Roll += sign * ( 9. * sweep + 5. * reachDown );
				elbow += 14.f * liftArm + 6.f * fold - ( 15.f + 11.f * arm ) * release + 6.f * reachDown;
			}
		}
		traversalArm( i, upper, elbow, low );
		auto bend = FRotator( elbow, .15 * sign * elbow, -sign * .075 * elbow ).Quaternion();
		auto wrist = FRotator( -.21 * elbow + 3.8 * ground.hand[i], sign * ( 3 + 2.4 * ground.hand[i] ),
							   -sign * ( 4. + 4.7 * ground.hand[i] ) )
						 .Quaternion();
		const FVector joint( 8.015, -26.673 * sign, 88.668 );
		const auto palm = wrist.RotateVector( OrraGlove::Bones[i][2][1].Head - joint );
		const auto forearm = joint - FVector( -3.88, -21.915 * sign, 107.7 );
		wrist = FQuat::Slerp( FQuat::Identity, FQuat::FindBetweenVectors( palm, forearm ),
							  .68 * std::max( travel, leap ) ) *
				wrist;
		r.Upper[i].Step( upper.Quaternion(), rate, tick, init );
		r.Forearm[i].Step( bend, rate * .93f, tick, init );
		if ( low.weight > 0. && !traversal.engaged() && !escape.active() && !jump.active() &&
			 ( gear.freeHands() & ( 1u << i ) ) ) {
			const digits::LowWrist target{ low.weight, armWeight, low.exchange, low.rate };
			wrist = target.aim( i, wrist, bend );
		}
		r.Wrist[i].Step( wrist, rate * .84f, tick, init );
	}
	initialized = true;
}

#include "Game/Characters/Garments/Fingers.inl"

void Rig::Impl::project( Rig& rig, float time, gesture::Handoff* commit, bool cut ) const {
	using namespace OrraNightIdle;
	rig.yokeWeight = 1.f - armWeight;
	const double key = std::fmod( std::max( 0., double( time ) ) * Fps, double( Count ) );
	const double frame = FirstFrame + key;
	// Listening was a take, not a loop. Keep the original key timing and
	// bring the end back to the opening position over the final six frames.
	const double seam = FMath::SmoothStep( double( Count - 6 ), double( Count ), key );
	const auto idle = AtFrame( frame, 1. - seam );
	const auto stage = OrraNightStage::At( frame, false );
	const auto& startKey = OrraNightStage::Listening[0];
	const auto spine = OrraNightColumn::AtFrame( frame, false, 1. - seam );
	auto& bone = rig.bones;
	const auto support = FQuat::FindBetweenVectors( idle.Seat.RotateVector( { 0, 1, 0 } ),
													idle.Side[1].Hip - idle.Side[0].Hip ) *
						 idle.Seat;
	auto seat = FQuat::Slerp( support, column.Hip.Basis, bodyWeight );
	auto& transport = rig.transport;
	transport[0] = transform( hipCentre, ( idle.Side[0].Hip + idle.Side[1].Hip ) * .5, support );
	transport[1] = transform( rib, FMath::Lerp( stage.Chest, startKey.Chest, seam ),
							  FQuat::Slerp( stage.Ribs, startKey.Ribs, seam ) );
	auto pelvis = FMath::Lerp( ( idle.Side[0].Hip + idle.Side[1].Hip ) * .5, centre, bodyWeight ) + lowShift;
	const auto cycle = approachCycle( strideVelocity );
	const double running = stride.active && !jump.airborne() ? 1. : 0.;
	FVector target[2];
	FQuat sole[2];
	bool flying[2]{};
	double sink = 0, plantedSink = 0;
	for ( int i = 0; i < 2; i++ ) {
		const auto& src = idle.Side[i];
		target[i] = src.Ankle;
		sole[i] = src.Boot;
		if ( walk.placed() ) {
			walk.feet[i].target( { rig.position.x, rig.position.y, 0 }, rig.yaw, target[i], sole[i] );
			if ( walk.onRun )
				target[i].Z += ( i == walk.moving ? walk.swingZ : walk.supportZ ) - walk.level;
		}
		if ( running > 0 ) {
			const auto& boot = stride.boot[i];
			boot.pose.target( { rig.position.x, rig.position.y, 0 }, rig.yaw, target[i], sole[i] );
			flying[i] = !boot.planted && boot.pose.clearance > .12;
		}
		if ( jump.airborne() ) {
			jump.feet( i, target[i], sole[i] );
			const double gather = jump.linked ? .735 : .59;
			if ( rig.speed > 270.f && jump.arc() > gather ) {
				// Unfold toward the incoming stride before touchdown,
				// including its free leg and heel-first or toe-first attitude.
				const double u =
					i == jump.lead ? 1. : ( 1. - cycle.contactFraction ) / ( 2. - cycle.contactFraction );
				const auto arrival =
					RunFoot::sample( cycle, i, u, {}, rig.yaw, strideVelocity.GetSafeNormal2D() );
				FVector pose;
				FQuat q;
				arrival.target( {}, rig.yaw, pose, q );
				double open = ease( ( jump.arc() - gather ) / ( 1. - gather ) );
				target[i] = FMath::Lerp( target[i], pose, open );
				sole[i] = FQuat::Slerp( sole[i], q, open );
			}
			flying[i] = true;
		} else if ( jump.preparing() && jump.moving < .5 ) {
			const auto origin = FVector( rig.position.x, rig.position.y, 0 );
			auto print = Footprint::listening( i, launchPoint, rig.yaw );
			const double push = ease( ( jump.progress() - .72 ) / .28 );
			print.pitch = FMath::Lerp( print.pitch, degree * ( -17. - 5. * jump.bearing.X ), push );
			print.target( origin, rig.yaw, target[i], sole[i] );
		}
		if ( jump.preparing() && jump.interruptedAt >= 0 ) {
			const double change = ease( ( jump.elapsed - jump.interruptedAt ) / .105 );
			target[i] = FMath::Lerp( jump.departure[i], target[i], change );
			sole[i] = FQuat::Slerp( jump.sole[i], sole[i], change );
		}
		traversalAnkle( rig, i, target[i], sole[i], flying[i] );
		if ( walk.active() || jump.active() || running > 0 ) {
			// Give both knees a small flexion reserve before solving. Bring
			// the entire pelvis down together instead of shortening either
			// loaded step or moving the hip socket away from the pelvic ring.
			const double length = std::hypot( 36.7, 1.2 ) + std::hypot( 39.3, 2. ) - .53;
			const auto delta = pelvis + seat.RotateVector( { 0, i ? 8.8 : -8.8, 0 } ) - target[i];
			const double radius = std::min( length, delta.Size2D() );
			const double drop = delta.Z - std::sqrt( length * length - radius * radius );
			if ( running > 0 ) {
				const double weight = 1. - ease( ( stride.boot[i].pose.clearance - .12 ) / 3.2 );
				plantedSink = std::max( plantedSink, drop * weight );
			}
			const double margin = std::max( 0., .65 - std::abs( drop - sink ) );
			sink = std::max( sink, drop ) + margin * margin / 2.6;
		}
	}
	sink *= jump.airborne() ? 0. : 1. - running;
	sink = std::max( sink, plantedSink );
	// The whole pelvic ring moves as a unit. A crouch never extends a
	// leg or shifts its ankle to compensate for an unreachable hip.
	const auto mobility = [&]( float runningShare ) {
		return ( 1.f - .62f * float( jump.weight() ) - .29f * runningShare ) *
			   ( 1.f - .94f * traversal.shape().weight );
	};
	const auto& action = expression.action;
	double supported = ( 1. - jump.weight() ) * ( 1. - running * ( 1. - .48 * action.amount ) ) *
					   ( 1. - traversal.shape().weight );
	const auto& step = expression.transfer;
	step.project( { rig.position.x, rig.position.y, 0 }, rig.yaw, target, sole, seat );
	const auto& bearing = expression.carriage;
	seat = FQuat::Slerp( FQuat::Identity, bearing.seat(), supported ) * seat;
	if ( action.amount > 0 ) {
		auto drive = FRotator( .24 * action.ribs.x, .31 * action.ribs.y, -.23 * action.ribs.z );
		seat = ( drive * supported ).Quaternion() * seat;
	}
	const auto fittingShift = gearSupport( rig, target, pelvis );
	if ( gear.busy() )
		seat = fittingShift.tilt.Quaternion() * seat;
	const double brace = ( expression.dip + bearing.down.x ) * supported + fittingShift.shift.Z;
	const double legChange = std::max( brace, double( step.support ) );
	FVector seatShift( ( expression.sit + bearing.fore.x ) * supported,
					   ( expression.shift + bearing.across.x ) * supported, 0. );
	seatShift.X += fittingShift.shift.X;
	seatShift.Y += fittingShift.shift.Y;
	pelvis += seatShift;
	// Walk has already reserved vertical reach for the old pelvis.
	// On a receipt the shifted hip ring and its placed heel supersede
	// that estimate. Applying both drops creates a one-tick knee snap.
	// After handoff both soles retain their last world prints. The
	// old transfer's support decays from one. Introduce Walk's sink
	// with zero initial slope while the shifted hip ring is still
	// constrained by both heels below.
	const double walkLoad = step.active() ? 0. : 1. - std::max( step.support, step.previousReach );
	sink = brace + sink * walkLoad * walkLoad;
	if ( legChange > .001 || step.suspended || step.previousReach > 0 ) {
		// Leave room for a flexed knee at each end of the swing.
		// Blend the two limits through a band to avoid the hitch as
		// the supporting leg changes. The bound always holds.
		const double reach = 75.88 - 3.4 * step.support;
		const double band = 4.6 * step.support;
		for ( int i = 0; i < 2; ++i ) {
			auto aim = pelvis + seat.RotateVector( { 0, i ? 8.8 : -8.8, 0 } ) - target[i];
			double radius = std::min( reach, aim.Size2D() );
			const double drop = aim.Z - std::sqrt( reach * reach - radius * radius );
			double margin = std::max( 0., band - std::abs( drop - sink ) );
			sink = std::max( sink, drop );
			if ( margin > 0. )
				sink += .25 * margin * margin / band;
		}
	}
	pelvis.Z -= sink;

	const auto lower = pelvis + seat.RotateVector( waist - hipCentre );
	const auto& chest = column.Sternum;
	const auto surface = [&]( FVector p ) { return lower + column.Arc + chest.RotateVector( p - waist ); };
	const auto yoke = FQuat::Slerp( FQuat::Slerp( stage.Ribs, startKey.Ribs, seam ), chest, armWeight );
	bone[0] = transform( hipCentre, pelvis, seat );
	bone[1] = transform(
		rib, FMath::Lerp( FMath::Lerp( stage.Chest, startKey.Chest, seam ), surface( rib ), armWeight ), yoke );
	for ( int i = 0; i < 2; i++ ) {
		const int k = i ? 10 : 5;
		const auto bind = waist + Orra::FYardSpine::RestAt( k );
		FVector at = bind;
		FQuat q;
		column.Skin( bind.Z, at, q );
		const auto tangent =
			FQuat::FindBetweenVectors( Orra::FYardSpine::RestAt( k + 1 ) - Orra::FYardSpine::RestAt( k - 1 ),
									   spine.Point[k + 1] - spine.Point[k - 1] );
		bone[16 + i] = transform( bind, FMath::Lerp( spine.Point[k], surface( at ), armWeight ),
								  FQuat::Slerp( tangent, chest * q, armWeight ) );
	}
	const auto cranial = attention.Quaternion();
	const auto axis =
		FQuat::Slerp( chest, cranial,
					  std::max( { .34 * jump.weight(), .51 * traversal.shape().weight,
								  gesture::LowCarriage::neckShare( traversal.low, lowPace.carried.Value ) } ) );
	const auto neck = FQuat::Slerp( FQuat::Slerp( stage.Neck, startKey.Neck, seam ), axis, armWeight );
	const auto base =
		FMath::Lerp( FMath::Lerp( stage.Collar, startKey.Collar, seam ), surface( collar ), armWeight );
	bone[15] = transform( collar, base, neck );
	const auto movingLink =
		axis.RotateVector( Frames[0].Chest.Inverse().RotateVector( startKey.Skull - startKey.Collar ) );
	const auto head = cranial * FQuat::Slerp( stage.Head, startKey.Head, seam );
	const auto cradle = FMath::Lerp( FMath::Lerp( stage.Skull, startKey.Skull, seam ),
									 surface( collar ) + movingLink, armWeight );
	bone[2] = transform( skull, cradle, head );
	for ( int i = 0; i < 2; i++ ) {
		const auto& src = idle.Side[i];
		const double sign = i ? 1. : -1.;
		const FVector shoulder( -1, 15.75 * sign, 135.6 ), elbow( -3.88, 21.915 * sign, 107.7 ),
			wrist( 8.015, 26.673 * sign, 88.668 );
		transport[2 + i] = transform( shoulder, src.Shoulder, src.Upper );
		const auto origin = FMath::Lerp( src.Shoulder, surface( column.Socket( i, shoulder ) ), armWeight );
		auto upper = FQuat::Slerp( src.Upper, chest * response.Upper[i].Basis, armWeight );
		auto bend = FQuat::Slerp( src.Upper.Inverse() * src.Forearm, response.Forearm[i].Basis, armWeight );
		auto hand = FQuat::Slerp( src.Forearm.Inverse() * src.Hand, response.Wrist[i].Basis, armWeight );
		Orra::DistributeTwist( true, elbow - shoulder, wrist - elbow, bend, hand, armWeight );
		const gesture::ArmPass moving{ { yoke.Inverse() * upper, bend, hand } };
		const gesture::ArmPass listeningArm{
			{ FQuat::Slerp( stage.Ribs, startKey.Ribs, seam ).Inverse() * src.Upper,
			  src.Upper.Inverse() * src.Forearm, src.Forearm.Inverse() * src.Hand } };
		if ( commit ) {
			// This is a free gait transition. Authoritative grips, deliberate
			// gestures and receiver adjustments are solved downstream as usual.
			const bool eligible = !cut && Nell.Grounded && !jump.active() && !traversal.engaged() &&
								  !escape.active() && !expression.transfer.active() && !gear.busy() &&
								  !expression.pressed && !expression.counter.active() &&
								  !expression.parrying() && expression.impact <= 0.f &&
								  expression.action.amount <= 0.f;
			// The feet can still be braking when a new low posture takes the
			// arms back. Resume from the observed moving-arm offset and its
			// velocity. A stationary fold alone starts no gait transition.
			const bool lowering = traversal.low > 0.f && traversal.lowRate >= 0.f;
			const bool braking =
				!lowering && !stride.active && ( !walk.active() || walk.stopping() ) && armWeight < .87f;
			const bool driving = ( armWeight > .08f && ( walk.active() || stride.active ) ) ||
								 ( lowering && handoff.swing[i].motion.active() );
			commit->swing[i].commit( moving, listeningArm, eligible && driving, eligible && braking );
		}
		if ( handoff.swing[i].motion.active() ) {
			const auto carried = handoff.swing[i].evaluate( moving, listeningArm );
			upper = yoke * carried.q[0];
			bend = carried.q[1];
			hand = carried.q[2];
		}
		const auto forearm = upper * bend;
		const auto hinge = origin + upper.RotateVector( elbow - shoulder );
		const auto tip = hinge + forearm.RotateVector( wrist - elbow );
		bone[3 + i * 3] = transform( shoulder, origin, upper );
		bone[4 + i * 3] = transform( elbow, hinge, forearm );
		bone[5 + i * 3] = transform( wrist, tip, forearm * hand );

		const FVector hip( 0, sign * 8.8, 86 ), knee( 1.2, hip.Y, 49.3 ), ankle( -.8, hip.Y, 10 );
		const int slot = 9 + i * 3;
		if ( bodyWeight <= 0 && !stride.active && !walk.active() && !jump.active() && !step.active() &&
			 legChange < .00001 ) {
			bone[slot] = transform( hip, src.Hip, src.Thigh );
			bone[slot + 1] = transform( knee, src.Knee, src.Shin );
			bone[slot + 2] = transform( ankle, src.Ankle, src.Boot );
			continue;
		}
		const auto legRoot = pelvis + seat.RotateVector( hip - hipCentre );
		// Transport the captured bend plane from its own leg axis. Projecting
		// the whole source thigh onto the new axis lets its long vertical
		// component swamp the bend and flip the knee as Listening returns.
		const auto axis = ( src.Ankle - src.Hip ).GetSafeNormal();
		const auto thigh = src.Knee - src.Hip;
		auto pole = FQuat::FindBetweenVectors( axis, target[i] - legRoot )
						.RotateVector( thigh - axis * ( thigh | axis ) );
		const double facing = bodyWeight;
		// Keep the hinge in front of the hip through a pivot, even when
		// the stationary boot and the new body heading face opposite ways.
		const auto along = sole[i].RotateVector( FVector::ForwardVector );
		// The receiving thigh opens with the free boot. The planted knee
		// remains over the inside edge of its own tread during the transfer.
		if ( step.support > 0.f ) {
			auto turned =
				FVector( 1., ( i ? 1. : -1. ) * ( .18 + .29 * ( i == step.side ) ) + .71 * along.Y, 0. );
			pole = FMath::Lerp( pole.GetSafeNormal(), turned, .83 * step.support );
		}
		pole = FMath::Lerp( pole.GetSafeNormal(), FVector( 1., .3 * along.Y, 0. ), facing );
		const float flinch = expression.injury.side[i].knee.value() * mobility( float( running ) );
		pole = FMath::Lerp( pole, FVector( 1., ( i ? 1. : -1. ) * .62 + .24 * along.Y, 0. ), .69 * flinch );
		traversalKnee( rig, i, target[i] - legRoot, pole );
		Orra::FFootPlant chain(
			hip, knee, ankle, legRoot, target[i], sole[i], flying[i] || jump.airborne(),
			// Blend the free-knee reserve out while the descending
			// heel still has clearance. The incoming stance fixes
			// the tibia endpoint on the same tread as the sole.
			1. - cycle.Jog * ( running > 0. ? ease( ( stride.boot[i].pose.clearance - .12 ) / 3.2 ) : 1. ),
			pole, 1., FQuat::Slerp( src.Thigh, FQuat::Identity, facing ),
			FQuat::Slerp( src.Shin, FQuat::Identity, facing ),
			jump.airborne() || traversal.engaged() ? 1.
			: flying[i]							   ? cycle.Jog
												   : 0 );
		Orra::DistributeTwist( false, knee - hip, ankle - knee, chain.Lower, chain.Boot,
							   std::max( bodyWeight, step.support ) );
		const auto shin = chain.Upper * chain.Lower;
		bone[slot] = transform( hip, chain.Hip, chain.Upper );
		bone[slot + 1] = transform( knee, chain.Knee, shin );
		bone[slot + 2] = transform( ankle, chain.Ankle, shin * chain.Boot );
	}
	// The physical trunk has already followed the displaced seat. Give
	// the remaining Listening contribution the identical translation.
	// The low curve is sampled once, even at the start of a rise.
	for ( int i = 1; i < 18; i++ )
		if ( i < 9 || i >= 15 )
			bone[i].columns[3].xyz += V3{ float( seatShift.X + lowShift.X ), float( seatShift.Y + lowShift.Y ),
										  float( lowShift.Z - sink ) } *
									  ( 1.f - armWeight );
	if ( walk.onRun )
		for ( auto& transform : bone )
			transform.columns[3].z += rig.bodyLevelCm() - rig.position.z;
	const std::optional<double> heldFloor = traversal.engaged() || !gear.ready()
												? std::nullopt
												: std::optional<double>{ rig.supportZ() - rig.position.z };
	// Foot ownership changes on a landing. The supported arm follows
	// the travelling shoulder continuously as the stride shortens.
	const float swing = cycle.Jog * ( 1.f - float( jump.weight() ) );
	expression.carry( bone, mobility( swing ), heldFloor );

	gearBody( rig, bone );
	// Sample at the settled wrists, including socket, body and gesture
	// adjustments. A cut replaces both histories from this one sample.
	HandKey digitKeys[2];
	const auto controls = OrraWindow::AtFrame( float( frame ) );
	static const auto opening = OrraWindow::AtFrame( float( FirstFrame ) );
	for ( int i = 0; i < 2; i++ ) {
		auto& key = digitKeys[i];
		key = listeningHand( idle.Side[i], i ? controls.R : controls.L, i ? opening.R : opening.L,
							 float( seam ), i ? rig.yokeWeight : 1.f );
		const float available = i ? 1.f - gear.sample().grip : 1.f - rig.yokeWeight;
		if ( available > 0.f ) {
			const float bend = digits::extension( i, bone[4 + i * 3], bone[5 + i * 3] );
			digits::loose( key, i, available, bend,
						   { traversal.low, traversal.lowRate, travel, float( strideDrive.Y ),
							 travel * std::sin( contactPhase ) } );
		}
		expression.repose.fingers( i, key, expression.carriage.lift.x, expression.carriage.tuck.x,
								   expression.carriage.gather.x, expression.carriage.fold.x );
		expression.gesture( bone, i, key );
		expression.flinch( i, key );
		traversalHand( rig, bone, i, key );
		gearHand( rig, bone, i, key );
		rollFingers( i, key );
	}
	const auto stepClaim = escapePose( rig, bone, digitKeys );
	leaveArms( rig, bone, commit, cut );
	stepDigits( rig, bone, digitKeys, stepClaim );
	if ( escape.active() ) {
		if ( gear.stowed() )
			rig.carried = Sash::clear( Sash::mount( bone[0] ), bone, 1., sashOrbit( rig ) );
		else
			rig.carried = bone[8];
	}
	for ( int i = 0; i < 2; ++i ) {
		rig.hands.side[i] = poseDigits( i, digitKeys[i], bone[4 + 3 * i], bone[5 + 3 * i] );
	}
	// Strip the recorded support before applying the final skeleton. This
	// carries split-level transfer and the IK drop once on both histories.
	constexpr int joint[] = { 0, 1, 3, 6 };
	for ( int i = 0; i < 4; ++i )
		transport[i] = simd_mul( bone[joint[i]], simd_inverse( transport[i] ) );
	// NC01 motion is relative to the authored head frame. Keep that
	// frame on the settled rib and neck links through the final solve.
	auto restHead = transform( skull, FMath::Lerp( stage.Skull, startKey.Skull, seam ),
							   FQuat::Slerp( stage.Head, startKey.Head, seam ) );
	auto restNeck = transform( collar, FMath::Lerp( stage.Collar, startKey.Collar, seam ),
							   FQuat::Slerp( stage.Neck, startKey.Neck, seam ) );
	rig.neckline.root = simd_mul( transport[1], restHead );
	rig.neckline.bend = simd_mul( bone[15], simd_mul( simd_inverse( restNeck ), restHead ) );
}

const weather::Coating& Rig::surface() const {
	return state->skin;
}
void Rig::surfaceTracks( FilmTracks& tracks ) const {
	state->rainTrace.draw( tracks );
}
double Rig::supportedMassKg() const {
	return state->supportedMassKg();
}
Rig::Drain Rig::runoff() const {
	return state->runoff;
}
float Rig::clothGrip( float drop, bool lining ) const {
	return state->Fabric.Friction( drop, lining );
}
V4 Rig::clothWater() const {
	const auto& f = state->Fabric;
	return { f.Upper, f.Waist, f.Middle, f.Hem };
}
const impact::Injuries& Rig::injuries() const {
	return state->health.wounds;
}
combat::GuardImpact Rig::guardImpact() const {
	return state->receivedGuard;
}
const impact::Events& Rig::injuryEvents() const {
	return state->damageEvents;
}
float Rig::pathCapacity( int path ) const {
	if ( path < 0 || path >= Impl::PathCount )
		throw std::out_of_range( "Invalid motor path" );
	return state->PathCapacity( path );
}

Recovery Rig::recovery() const {
	static_assert( Recovery::pathCount == Impl::PathCount );
	auto r = Orra::FRecoveryAccess::Save( state->Effort );
	r.skinFlush = state->SkinFlush;
	r.damage = state->health.wounds.snapshot();
	for ( int i = 0; i < Impl::PathCount; ++i )
		r.paths[i] = Orra::FRecoveryAccess::Save( state->MuscleWork[i].Local );
	return r;
}

Rig::Rig() : Rig( Recovery{} ) {}

Rig::Rig( const Recovery& saved ) : state( std::make_shared<Impl>() ) {
	if ( !saved.valid() )
		throw std::invalid_argument( "Invalid saved physiology" );
	static_assert( Recovery::damageParts == anatomy::Count );
	state->health.wounds = impact::Injuries( saved.damage );
	// A restart restores physiology without a preceding support interval.
	// Keep conditions advancing. Only a new solved posture may grant rest.
	if ( state->health.wounds.active() )
		state->health.wounds.setResting( false );
	Orra::FRecoveryAccess::Restore( saved, state->Effort );
	flush = state->SkinFlush = saved.skinFlush;
	breath = state->Effort.Breath;
	for ( int i = 0; i < Impl::PathCount; ++i )
		Orra::FRecoveryAccess::Restore( saved.paths[i], OrraFastShare( i ), state->MuscleWork[i].Local );

	{
		float legSum = 0.0f, leftArmSum = 0.0f, rightArmSum = 0.0f;
		for ( int group : { OrraMuscle::Vastus, OrraMuscle::Calf, OrraMuscle::GluteMax } )
			legSum += state->PathCapacity( 2 * group ) + state->PathCapacity( 2 * group + 1 );
		for ( int group : { OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm, OrraMuscle::Brachialis } ) {
			leftArmSum += state->PathCapacity( 2 * group );
			rightArmSum += state->PathCapacity( 2 * group + 1 );
		}
		const float gripCap = std::min(
			state->coreReserve(),
			.5f * ( state->PathCapacity( 2 * OrraMuscle::Forearm ) +
					state->PathCapacity( 2 * OrraMuscle::Forearm + 1 ) ) );
		state->engineRuntime.restoreFromRecovery( saved, legSum / 6.0f, leftArmSum / 4.0f, rightArmSum / 4.0f,
												  gripCap );
	}

	// Velocity and launch can query force before the first UpdateEffort.
	auto& support = state->SupportForce;
	static_assert( std::size( Orra::FGroundRecruitment::Groups ) * 2 ==
				   std::extent_v<decltype( support.Available )> );
	for ( int i = 0; i < UE_ARRAY_COUNT( support.Available ); ++i )
		support.Available[i] = state->PathCapacity( 2 * support.Groups[i / 2] + i % 2 );

	state->integrate( Footfall( {} ), {}, {} );
	pose( 0 );
	state->skirt.solve( *this, {}, {}, 0, true );
	state->hairMotion.step( bones[2], bones[1], position, yaw, true, hair );
	state->pendants.step( bones[2], position, yaw, true, neckline );
	state->templeMotion.step( bones[2], bones[1], position, yaw, TempleHand::fromRig( *this ), neckline, true,
							  temple );
}

const player::Signals::Journal& Rig::changes() const {
	return state->signals.journal;
}
bool Rig::evading() const {
	return state->escape.active();
}
bool Rig::gearReady() const {
	return state->gear.ready();
}
bool Rig::gearStowed() const {
	return state->gear.stowed();
}
bool Rig::changingGear() const {
	return state->gear.busy();
}
bool Rig::freeStanding() const {
	const auto& s = *state;
	return !airborne() && !evading() && !s.escape.request.pending() && !s.gear.busy() &&
		   !s.traversal.engaged() && s.traversal.low < .02f;
}
uint16_t Rig::actions() const {
	const auto sample = combatSample();
	uint16_t mask = changingGear() ? PlayerIntent::bit( ActionKey::Stow ) : 0;
	if ( evading() )
		mask |= PlayerIntent::bit( state->escape.key() );
	if ( state->traversal.engaged() )
		mask |= PlayerIntent::bit( ActionKey::Traverse );
	if ( state->traversal.low > .02f )
		mask |= PlayerIntent::bit( ActionKey::Crouch );
	if ( sample.active() ) {
		switch ( sample.move ) {
			case combat::Command::Point:
				mask |= PlayerIntent::bit( ActionKey::Point );
				break;
			case combat::Command::Cut:
				mask |= PlayerIntent::bit( ActionKey::Cut );
				break;
			case combat::Command::BackCut:
				mask |= PlayerIntent::bit( ActionKey::BackCut );
				break;
			case combat::Command::Sweep:
				mask |= PlayerIntent::bit( ActionKey::Sweep );
				break;
			case combat::Command::Lunge:
				mask |= PlayerIntent::bit( ActionKey::Lunge );
				break;
			default:
				break;
		}
	}
	if ( ( sample.guard & 1 ) || ( parryTarget() && sample.move == combat::Command::HighReturn ) )
		mask |= PlayerIntent::bit( ActionKey::GuardLeft );
	if ( ( sample.guard & 2 ) || ( parryTarget() && sample.move == combat::Command::SideReturn ) )
		mask |= PlayerIntent::bit( ActionKey::GuardRight );
	return mask;
}
combat::Sample Rig::combatSample() const {
	return state->expression.counter.sample();
}
const combat::Sequence& Rig::combatSequence() const {
	return state->expression.counter;
}
bool Rig::parrying() const {
	return state->expression.parrying();
}
uint32_t Rig::parryTarget() const {
	return state->expression.counter.eligible();
}
bool Rig::dashing() const {
	return state->DashRun;
}
bool Rig::longJump() const {
	return state->jump.linked;
}
float Rig::burstReserve() const {
	return state->Effort.Burst;
}
const physics::travel::Stops& Rig::wallStops() const {
	return state->wallStops;
}
const combat::ForcePath& Rig::forcePath() const {
	return state->traced;
}
const physics::Touchdown& Rig::touchdown() const {
	return state->touchdown;
}
float Rig::verticalCmps() const {
	return float( state->Nell.Vel.Z );
}
bool Rig::airborne() const {
	return state->lift.active || state->escape.airborne() || state->jump.airborne() ||
		   !state->traversal.grounded();
}
double Rig::supportEnergyJ() const {
	return state->SupportForce.StoredJ;
}
float Rig::supportActivation() const {
	float activation = 0;
	for ( const auto& motor : state->SupportForce.Stance )
		activation = std::max( activation, float( motor.Activation ) );
	return activation;
}
float Rig::bodyLevelCm() const {
	return state->walk.onRun && simd_distance( position, state->lastPosition ) <= 1.f
			   ? float( state->walk.level )
			   : position.z;
}

#include "Game/Characters/Nell/Scalp.inl"

float Rig::supportZ() const {
	if ( state->traversal.engaged() )
		return state->traversal.supportZ();
	if ( evading() )
		return state->escape.floorZ;
	if ( state->lift.active )
		return state->lift.floorCm;
	return airborne() ? state->jump.floor : position.z;
}

void Rig::attachStrands( std::shared_ptr<const StrandStudy> study ) {
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->strands.attach( study, Impl::mount( *this ) );
	auto cache = std::make_shared<std::vector<HairSampleCache>>();
	cache->reserve( study->samples.size() );
	const auto calmField = HairField::prepare( NellGroom::Back::calm );
	for ( const auto& sample : study->samples )
		cache->push_back( HairSampleCache::prepare( sample.calm, calmField ) );
	state->strandHairCache = std::move( cache );
}
std::span<const StrandFrame> Rig::strandFrames() const {
	return state->strands.sample();
}

void Rig::attachDress( std::shared_ptr<const DressStudy> study ) {
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->dress.attach( *this, std::move( study ), state->listening );
}
V3 Rig::clothOffsetCm( int part, int material, V3 p ) const {
	return state->dress.offset( part, material, p );
}
std::span<const V4> Rig::clothField() const {
	return state->dress.history;
}
std::span<const uint8_t> Rig::clothPressure() const {
	return state->dress.contact.changed;
}
void Rig::attachSurfaces( std::shared_ptr<const combat::ReceivingSkin> skin ) {
	if ( !skin || skin->faces.empty() || !skin->size() )
		throw std::invalid_argument( "Missing fitted contact surfaces" );
	if ( skin == state->surfaces )
		return;
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->rainTrace.attach( skin );
	state->surfaces = std::move( skin );
}
const std::shared_ptr<const combat::ReceivingSkin>& Rig::surfaces() const {
	return state->surfaces;
}
void Rig::attachSettings( std::shared_ptr<const SettingStudy> study ) {
	if ( !study || !study->complete() )
		throw std::invalid_argument( "Missing Nell chain, mounts or lace crest" );
	if ( study == state->jewels.study )
		return;
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->jewels.study = std::move( study );
	state->jewels.step( *this, state->listening, true );
}

void Rig::attachEyes( std::shared_ptr<const EyeStudy> study ) {
	if ( !study || !study->ready() )
		throw std::invalid_argument( "Missing Nell wet-margin controls" );
	if ( study == state->eyes )
		return;
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->eyes = std::move( study );
	state->expression.prime( *state->eyes, state->listening );
	eyes = state->eyes->baseline[state->listening];
}

void Rig::stepTick( V2 wish, bool sprint, const City& city, const Cast& cast, bool jump, bool dash,
					const Perception& cue, bool parry, PlayerIntent intent, Registry* entities ) {
	if ( !cue.valid() )
		throw std::invalid_argument( "Invalid Nell perception" );
	if ( !std::isfinite( simd_length_squared( wish ) ) )
		throw std::invalid_argument( "Invalid Nell movement input" );
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->advance( *this, wish, sprint, city, cast, jump, dash, cue, parry, intent, entities );
}
void Rig::step( float dt, V2 wish, bool sprint, const City& city, const Cast& cast ) {
	if ( !( std::isfinite( dt ) && dt >= 0 && dt <= 1 && std::isfinite( simd_length_squared( wish ) ) ) )
		throw std::invalid_argument( "Invalid Nell movement interval or input" );
	if ( state.use_count() != 1 )
		state = std::make_shared<Impl>( *state );
	state->accumulated += double( dt ) * 120.;
	while ( state->accumulated >= 1. ) {
		state->advance( *this, wish, sprint, city, cast );
		state->accumulated -= 1.;
	}
}

unsigned Rig::listeningSample() const {
	return state->listening;
}
void Rig::pose( float time ) {
	if ( !std::isfinite( time ) )
		throw std::invalid_argument( "Invalid Nell performance time" );
	state->project( *this, time );
}

uint64_t Rig::digest() const {
	// Sample named simulation values only. Render-time bones, Listening
	// key selection, storage addresses and fractional caller time are absent.
	const auto& s = *state;
	uint64_t hash = 14695981039346656037ULL ^ std::rotl( s.health.wounds.digest(), 23 ) ^
					std::rotl( s.damageEvents.digest(), 43 );
	hash ^= std::rotl( s.recoil.digest(), 11 ) ^ std::rotl( s.signals.digest(), 37 );
	const auto add = [&]( double value ) {
		hash = ( hash ^ std::bit_cast<uint64_t>( value ) ) * 1099511628211ULL;
		// Pairwise changes of sign would otherwise cancel through the
		// odd multiplier, including a reversal on both planar axes.
		hash ^= hash >> 32;
	};
	const auto vector = [&]( FVector v ) {
		add( v.X );
		add( v.Y );
		add( v.Z );
	};
	const auto basis = [&]( FQuat q ) {
		add( q.X );
		add( q.Y );
		add( q.Z );
		add( q.W );
	};
	const auto footprint = [&]( const Footprint& f ) {
		vector( f.mark );
		add( f.yaw );
		add( f.pitch );
		add( f.roll );
		add( f.clearance );
	};
	vector( { position.x, position.y, position.z } );
	add( yaw );
	add( s.FacingRate );
	add( speed );
	add( phase );
	vector( s.Nell.Vel );
	vector( s.drive );
	if ( s.purchase.used && s.purchase.sliding ) {
		add( s.purchase.wearer.index );
		add( s.purchase.wearer.generation );
		for ( const auto& foot : s.purchase.prior.foot )
			add( foot.receiver );
	}
	add( s.residue.x );
	add( s.residue.y );
	basis( s.attention.Quaternion() );
	add( s.stride.side );
	add( s.stride.fromRest );
	add( s.stride.through );
	add( s.stride.load );
	add( s.stride.releaseClock );
	for ( const auto& heel : s.stride.boot ) {
		footprint( heel.pose );
		footprint( heel.release );
		footprint( heel.last );
		footprint( heel.landing );
		vector( heel.velocity );
		vector( heel.finish );
		add( heel.remaining );
		add( heel.endProgress );
		add( heel.yawRate );
		add( heel.carriedStance );
		add( heel.planted );
		add( heel.first );
	}
	add( s.response.Facing.Value );
	add( s.response.Facing.Rate );
	for ( const auto& channel : s.response.Translation ) {
		add( channel.Value );
		add( channel.Rate );
	}
	const auto& j = s.jump;
	add( s.lift.active );
	add( s.lift.floorCm );
	add( s.lift.speedCmps );
	add( s.landings );
	add( s.touchdown.sequence );
	add( s.touchdown.fraction );
	add( s.touchdown.massKg );
	if ( s.touchdown )
		for ( unsigned i = 0; i < 3; ++i ) {
			add( s.touchdown.pointCm[i] );
			add( s.touchdown.relativeMps[i] );
		}
	vector( s.launchPoint );
	add( s.burstTicks );
	vector( s.burstDirection );
	add( j.linked );
	add( j.interruptedAt );
	add( j.retimed );
	add( j.airPhase );
	add( int( j.phase ) );
	add( j.elapsed );
	add( j.bendTime );
	add( j.vertical );
	add( j.launch );
	add( j.floor );
	add( j.lead );
	add( j.moving );
	add( j.run );
	add( j.reach );
	add( j.landingTime );
	add( s.walk.onRun );
	add( s.walk.directed );
	add( s.walk.facingStep );
	add( s.walk.leavingStance );
	add( s.walk.lowered );
	add( s.walk.poised );
	add( int( s.walk.step ) );
	add( s.walk.moving );
	add( s.walk.elapsed );
	add( s.walk.duration );
	for ( auto& mark : s.walk.feet ) {
		vector( mark.mark );
		add( mark.yaw );
		add( mark.pitch );
		add( mark.roll );
		add( mark.clearance );
	}
	add( s.walk.level );
	add( s.walk.fromZ );
	add( s.walk.toZ );
	add( s.walk.swingZ );
	add( s.walk.supportZ );
	add( s.walk.load );

	vector( j.launchHip );
	vector( j.initial );
	vector( j.velocity );
	vector( j.bearing );
	for ( int i = 0; i < 2; ++i ) {
		vector( j.departure[i] );
		basis( j.sole[i] );
	}
	add( s.SpringTime );
	add( s.SpringLeft );
	add( s.Landing );
	add( s.LandingSpeed );
	const auto& w = s.walk;
	add( int( w.step ) );
	add( w.moving );
	add( w.elapsed );
	add( w.duration );
	add( w.hold );
	footprint( w.from );
	footprint( w.goal );
	vector( w.tangent );
	add( w.threadRear );
	vector( w.velocity );
	const auto& e = s.Effort;
	for ( float value :
		  { e.Burst, e.Legs, e.Form, e.Oxygen, e.Lactate, e.Warmth, e.Breath, e.Rhythm, e.BurstDebt,
			e.HeartRate, e.HeatStress, e.CentralFatigue, e.Fuel, e.Heavy(), e.Imbalance(), s.SkinFlush } )
		add( value );
	add( s.strolling );
	add( s.stride.active );
	add( w.peel );
	add( w.loadPitch );
	add( s.initialized );
	add( s.SupportForce.LastForceN );
	for ( auto available : s.SupportForce.Available )
		add( available );
	for ( const auto& motor : s.SupportForce.Stance ) {
		add( motor.Activation );
		add( motor.Ratio );
		add( motor.Force );
		add( motor.Stretch );
		add( motor.Head );
		add( motor.Accumulator );
		add( motor.FibreRate );
		add( motor.Speed );
		for ( float request : motor.Command )
			add( request );
		for ( float feedback : motor.Feedback )
			add( feedback );
	}
	for ( const auto& m : s.MuscleWork ) {
		add( m.Motor.Activation );
		add( m.Motor.Force );
		add( m.Motor.Stretch );
		add( m.Local.Fast );
		add( m.Local.Slow );
		add( m.Local.Load );
	}
	hash ^= std::rotl( s.skin.digest(), 13 );
	s.Fabric.Visit( add );
	hash ^= std::rotl( s.runoff.serial, 17 );
	add( s.runoff.kg );
	add( s.bodyWeight );
	add( s.armWeight );
	if ( s.traversal.low > 0.f ) {
		add( s.lowPace.request.Value );
		add( s.lowPace.request.Rate );
		add( s.lowPace.carried.Value );
		add( s.lowPace.carried.Rate );
	}
	if ( s.unfolding.Value != 0.f || s.unfolding.Rate != 0.f ) {
		add( s.unfolding.Value );
		add( s.unfolding.Rate );
	}
	for ( const auto& a : s.handoff.swing )
		a.visit( add );
	for ( const auto& a : s.handoff.terminal )
		a.visit( add );
	s.hairMotion.visit( add );
	hash ^= std::rotl( s.strands.digest(), 7 );
	s.templeMotion.visit( add );
	s.rainTrace.visit( add );
	s.pendants.visit( add );
	s.jewels.visit( add );
	s.expression.visit( add );
	s.dress.visit( add );
	s.traversal.visit( add );
	s.approach.visit( add );
	add( s.listening );
	s.gear.visit( add );
	s.escape.visit( add );
	add( s.skirt.spin );
	s.skirt.support.visit( add );
	for ( const auto& guide : skirt )
		add( float( guide.w ) );
	for ( const auto& f : s.skirt.fold ) {
		vector( { f.offset.x, f.offset.y, f.offset.z } );
		vector( { f.velocity.x, f.velocity.y, f.velocity.z } );
	}
	vector( s.centre );
	vector( s.lowShift );
	vector( s.strideDrive );
	vector( s.strideVelocity );
	basis( s.column.Hip.Basis );
	basis( s.column.Lumbar.Basis );
	basis( s.column.Rib.Basis );
	basis( s.column.Sternum );
	vector( s.column.Arc );
	for ( int i = 0; i < 2; i++ ) {
		footprint( w.feet[i] );
		footprint( w.rest[i] );
		basis( s.column.Collar[i].Basis );
		basis( s.response.Upper[i].Basis );
		basis( s.response.Forearm[i].Basis );
		basis( s.response.Wrist[i].Basis );
	}
	s.engineRuntime.visit( add );
	return hash;
}
} // namespace orra
