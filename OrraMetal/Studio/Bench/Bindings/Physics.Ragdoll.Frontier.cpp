// Physics: bodies that give at the joints as bodies do, keep their feet when they can, and get up again.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include "Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"

using namespace engine::physics::ragdoll::frontier;
using engine::core::V3;
using engine::core::V4;

namespace {

// A config the page does not show, as the engine's own loader reads it from the engine's file.
template <class C> [[nodiscard]] C engineConfig() {
	engine::core::ConfigRegistry registry;
	const auto loaded = C::loadDefaultConfig( registry );
	if ( !loaded )
		throw std::runtime_error( loaded.error().format() );
	return *loaded.value();
}

// Where a body stands or lies: the engine's analytic floor, slope or stairs, and one wall across the way.
struct Ground {
	TerrainMode mode = TerrainMode::Flat;
	float slopeX = 0.f, stairStartXCm = 15.f, stairRunCm = 32.f, stairRiseCm = 16.f;
	// Where a wall stands along the way, facing back to where the body is. There is none at nothing.
	float wallXCm = 0.f;
};

[[nodiscard]] EnvironmentSurfaceQuery surfaceOf( const Ground& in ) {
	EnvironmentSurfaceQuery out{};
	out.mode = in.mode;
	out.slopeX = in.slopeX;
	out.stairStartXCm = in.stairStartXCm;
	out.stairRunCm = in.stairRunCm;
	out.stairRiseCm = in.stairRiseCm;
	if ( in.wallXCm != 0.f )
		out.walls.push_back(
			WallPlaneDesc{ V3{ in.wallXCm, 0.f, 100.f }, V3{ in.wallXCm > 0.f ? -1.f : 1.f, 0.f, 0.f }, 300.f, 0.f, 300.f } );
	return out;
}

[[nodiscard]] std::vector<simd_float3> bonesOf( const RagdollPoseSoA& pose ) {
	std::vector<simd_float3> out;
	for ( uint32_t i = 0; i < pose.boneCount; ++i )
		out.push_back( pose.pos( i ) );
	return out;
}

// --- Joints ------------------------------------------------------------------------------------------

enum class Joint { Shoulder, Hip, Knee, Elbow, Spine, Neck, Ankle, Wrist };

// How far a joint is turned from its bind pose: swung about its second and third axes and twisted about its
// first, which for a hinge is the one way it bends.
struct Bend {
	Joint joint = Joint::Shoulder;
	bool leftSide = true;
	float swingYDeg = -55.f, swingZDeg = 0.f, twistDeg = 0.f;
	simd_float3 relOmegaParentRadS{};
};

// EnvelopeEvaluation, with how far towards its limit the joint is before the angles that went in.
struct Stop {
	float swingRatio = 0.f, twistRatio = 0.f;
	simd_float3 ligamentTorqueParentNm{};
	float viscousDampingParentNms = 0.f, violationRad = 0.f;
	bool inSoftZone = false, violated = false;
	float swingYRad = 0.f, swingZRad = 0.f, twistRad = 0.f;
	simd_float3 limitNormalParent{};
	simd_float4 clampedRelRot{};
};

[[nodiscard]] AsymmetricJointEnvelope envelopeOf( Joint joint, bool left ) {
	switch ( joint ) {
		case Joint::Hip:
			return AsymmetricJointEnvelope::makeHipPreset( left );
		case Joint::Knee:
			return AsymmetricJointEnvelope::makeKneePreset();
		case Joint::Elbow:
			return AsymmetricJointEnvelope::makeElbowPreset();
		case Joint::Spine:
			return AsymmetricJointEnvelope::makeSpinePreset();
		case Joint::Neck:
			return AsymmetricJointEnvelope::makeNeckPreset();
		case Joint::Ankle:
			return AsymmetricJointEnvelope::makeAnklePreset();
		case Joint::Wrist:
			return AsymmetricJointEnvelope::makeWristPreset();
		default:
			return AsymmetricJointEnvelope::makeShoulderPreset( left );
	}
}

// --- Nerves ------------------------------------------------------------------------------------------

struct Nerves {
	ConsciousnessState consciousness = ConsciousnessState::Alert;
	float exertion01 = 0.f, leftKneeInjury01 = .92f;
	// Less than nothing leaves how late a dazed reflex is to the config.
	float dazedLatencyS = -1.f;
	// A fall that is felt from the moment this is set.
	bool fallThreat = false;
};

struct Nervous {
	RagdollArchetype arch;
	BiomechanicalToneSolver tone;
	bool threatened = false;
	float stimulusTimeS = -1.f, reflexTimeS = -1.f;
};

struct Tone {
	float globalTone = 0.f, spasmAmplitude = 0.f, activeReflexLatencyS = 0.f;
	bool reflexesEnabled = false;
	BoneToneState leftKnee{}, leftHip{}, rightKnee{};
	// When the fall was felt and when the reflex to it came, by the solver's own clock.
	float stimulusTimeS = -1.f, reflexTimeS = -1.f;
};

// --- One body ----------------------------------------------------------------------------------------

// A body with its nerves and its balance, stepped in the order the engine's crowd pool steps a hero.
struct Body {
	AnatomicalRagdollConstraintsConfig limits;
	RagdollArchetype arch;
	EnvironmentSurfaceQuery ground;
	RagdollPoseSoA pose;
	BiomechanicalToneSolver tone;
	EuphoriaBalanceController balance;
	RagdollControlBuffer control;
	RagdollSolverScratch scratch;
	SelfCollisionStats counted{};

	Body( const AnatomicalRagdollConstraintsConfig& limits, const EuphoriaBalanceControllerConfig& reflexes,
		  const Ground& on, V3 offsetCm = {} )
		: limits( limits ), arch( buildStandardHumanoidArchetype( limits ) ), ground( surfaceOf( on ) ) {
		const uint32_t bones = uint32_t( arch.bones.size() );
		pose.resize( bones );
		pose.initFromArchetype( arch, offsetCm );
		tone.configure( limits, arch );
		balance.configure( reflexes, arch );
		control.resize( bones );
		scratch.reserve( bones, limits.initialCapsuleCapacity );
	}

	void feel( ConsciousnessState state, float exertion01, float leftKneeInjury01, float dt ) {
		tone.setConsciousness( state );
		tone.setExertion( exertion01 );
		tone.setZoneInjury( AnatomicalZone::LeftKnee, leftKneeInjury01 );
		tone.step( dt );
	}

	// The joints, the floor and the body's own limbs, with a force on one bone laid over what the motors ask for.
	void move( uint32_t bone, V3 forceN, float dt, bool selfCollision = true ) {
		control.extForceN[bone] += forceN;
		counted = stepAnatomicalRagdoll( pose, arch, limits, ground, &tone, &control, scratch, dt, selfCollision );
	}
};

// A body that is pushed at the chest.
struct Shove {
	simd_float3 pushForceN{};
	ConsciousnessState consciousness = ConsciousnessState::Alert;
	float exertion01 = 0.f, leftKneeInjury01 = 0.f;
};

// A body that loses its tone and is pushed over.
struct Fall {
	ConsciousnessState consciousness = ConsciousnessState::Alert;
	simd_float3 pushForceN{};
	bool selfCollision = true;
};

struct Fallen {
	simd_float3 headPosCm{}, headVelMps{}, pelvisPosCm{};
	float globalTone = 0.f, maxSelfPenetrationMm = 0.f;
	SelfCollisionStats step{};
	std::vector<simd_float3> bonePosCm;
};

// The engine test's railing beside the hands of a body that is let fall, and what pulls at the body afterwards.
struct Rail {
	float railHeightCm = 166.f, railAheadCm = 8.f, maxGripForceOverrideN = 1200.f;
	float startHeightCm = 80.f;
	simd_float3 startVelMps{ 1.4f, 0.f, -1.2f }, pullForceN{};
};

struct Grip {
	uint32_t activeGrabHands = 0;
	bool anyReleasedByOverload = false;
	GrabHandState left{}, right{};
	simd_float3 pelvisPosCm{};
};

// --- Lying and rising --------------------------------------------------------------------------------

// The standing body pitched forward about its pelvis, rolled about the way it then lies, and set down.
struct Lying {
	float pitchDeg = 90.f, rollDeg = 0.f, pelvisXCm = 0.f, pelvisHeightCm = 16.f;
};

// The bind pose turned about the pelvis and laid on the ground, as the engine's test lays its six postures.
[[nodiscard]] RagdollPoseSoA laid( const RagdollArchetype& arch, const EnvironmentSurfaceQuery& ground, const Lying& in ) {
	RagdollPoseSoA pose{};
	pose.resize( uint32_t( arch.bones.size() ) );
	const V4 turn = ragdoll_math::quatMul( ragdoll_math::quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, in.rollDeg * kRagdollDegToRad ),
										   ragdoll_math::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, in.pitchDeg * kRagdollDegToRad ) );
	const V3 pelvis = arch.bones[arch.map.pelvis].bindPosWorldCm;
	const V3 root{ in.pelvisXCm, 0.f, ground.sampleGround( in.pelvisXCm, 0.f ).heightZCm + in.pelvisHeightCm };
	for ( uint32_t i = 0; i < pose.boneCount; ++i ) {
		V3 at = root + ragdoll_math::quatRotate( turn, arch.bones[i].bindPosWorldCm - pelvis );
		at.z = std::max( at.z, ground.sampleGround( at.x, at.y ).heightZCm + arch.bones[i].capsule.radiusCm + 1.f );
		pose.setPos( i, at );
		pose.setRot( i, ragdoll_math::quatNormalize( ragdoll_math::quatMul( turn, arch.bones[i].bindRotWorld ) ) );
		pose.setVel( i, V3{} );
		pose.setAngVel( i, V3{} );
	}
	return pose;
}

struct Skeleton {
	RagdollArchetype arch;
};

struct Riser {
	RagdollArchetype arch;
	EnvironmentSurfaceQuery ground;
	RagdollPoseSoA pose;
	ContactAwareGetUpController getUp;
	ExtendedGetUpClassification begun{};
};

struct Risen {
	simd_float3 pelvisPosCm{}, standOriginCm{}, leftHandPushTargetCm{}, rightHandPushTargetCm{};
	float worldYawRad = 0.f;
	std::vector<simd_float3> bonePosCm;
};

// --- Many --------------------------------------------------------------------------------------------

// Bodies eight to a row, each shoved at the chest when it is put down, and a blast among them later.
struct Crowd {
	uint32_t ragdolls = 24, heroes = 8;
	float spacingCm = 160.f;
	simd_float3 shoveImpulseNs{ 28.f, 0.f, 0.f }, blastCentreCm{ 0.f, 0.f, 60.f };
	float blastRadiusCm = 400.f, blastImpulseNs = 0.f;
};

struct Pool {
	EnvironmentSurfaceQuery ground{};
	CrowdRagdollPool pool;
	uint32_t wokenByBlast = 0;
	bool blasted = false;

	Pool( const PoseMatchedGetUpAndCrowdConfig& config, const Crowd& in ) {
		const auto limits = engineConfig<AnatomicalRagdollConstraintsConfig>();
		pool.configure( config, limits, engineConfig<EuphoriaBalanceControllerConfig>() );
		const uint32_t kind = pool.registerArchetype( buildStandardHumanoidArchetype( limits ) );
		for ( uint32_t i = 0; i < in.ragdolls; ++i ) {
			const uint32_t id =
				pool.spawnRagdoll( kind, i < in.heroes ? RagdollLodTier::Tier0_Hero : RagdollLodTier::Tier1_Mid,
								   V3{ float( i % 8 ) * in.spacingCm, float( i / 8 ) * in.spacingCm, 0.f } );
			// On the chest, as the engine's test shoves them.
			(void)pool.applyImpulse( id, 2u, in.shoveImpulseNs );
		}
	}
};

struct Herd {
	uint32_t wokenByBlast = 0;
	uint64_t memoryBytes = 0, slotsMemoryBytes = 0;
	std::vector<simd_float3> pelvisPosCm;
};

// Bodies in a row that leads away from the camera, the nearest at this distance.
struct Camera {
	float distanceM = 0.f, spacingM = 2.f;
	uint32_t ragdolls = 32;
};

struct Kinds {
	AnatomicalRagdollConstraintsConfig limits;
	EuphoriaBalanceControllerConfig reflexes;
	RagdollArchetype arch;
};

const orra::bench::Bound ragdoll{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp",
			 "Asymmetric joint envelope and ligament end-stop torque" )
		.config<AnatomicalRagdollConstraintsConfig>()
		.input<Bend>()
		.limit( "swingYDeg", -200., 200. )
		.limit( "swingZDeg", -200., 200. )
		.limit( "twistDeg", -200., 200. )
		.limit( "relOmegaParentRadS", -20., 20. )
		.answer( []( const Bend& in, const AnatomicalRagdollConstraintsConfig& config ) {
			const AsymmetricJointEnvelope envelope = envelopeOf( in.joint, in.leftSide );
			const V3 third = simd_cross( envelope.primaryAxisLocal, envelope.secondaryAxisLocal );
			const V4 swing = ragdoll_math::rotVecToQuat(
				( envelope.secondaryAxisLocal * in.swingYDeg + third * in.swingZDeg ) * kRagdollDegToRad );
			const V4 twist = ragdoll_math::quatFromAxisAngle( envelope.primaryAxisLocal, in.twistDeg * kRagdollDegToRad );
			const EnvelopeEvaluation found = evaluateAsymmetricEnvelope(
				envelope, ragdoll_math::quatMul( envelope.bindRelRot, ragdoll_math::quatMul( swing, twist ) ),
				in.relOmegaParentRadS, config );
			return Stop{ found.swingRatio, found.twistRatio, found.ligamentTorqueParentNm, found.viscousDampingParentNms,
						 found.violationRad, found.inSoftZone, found.violated, found.swingYRad, found.swingZRad, found.twistRad,
						 found.limitNormalParent, found.clampedRelRot };
		} )
		.sweep( "swingYDeg", -90., 200. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp",
			 "Muscle tone, injury and reflex latency by consciousness", "Tone" )
		.config<AnatomicalRagdollConstraintsConfig>()
		.input<Nerves>()
		.limit( "dazedLatencyS", -1., 1. )
		.make( []( const AnatomicalRagdollConstraintsConfig& config ) {
			Nervous made;
			made.arch = buildStandardHumanoidArchetype( config );
			made.tone.configure( config, made.arch );
			return made;
		} )
		.step( []( Nervous& body, const Nerves& in, float dt ) {
			body.tone.setConsciousness( in.consciousness, in.dazedLatencyS );
			body.tone.setExertion( in.exertion01 );
			body.tone.setZoneInjury( AnatomicalZone::LeftKnee, in.leftKneeInjury01 );
			body.tone.step( dt );
			if ( in.fallThreat && !body.threatened )
				body.tone.submitStimulus( NeuralStimulusKind::FallImpactThreat, V3{}, V3{}, V3{ 0.f, 0.f, -1.f }, 1.f );
			body.threatened = in.fallThreat;
			NeuralReflexEvent felt{};
			if ( body.tone.pollReflex( felt ) ) {
				body.stimulusTimeS = felt.triggerTimeS;
				body.reflexTimeS = body.tone.simTimeS();
			}
		} )
		.answer( []( const Nervous& body ) {
			const HumanoidBoneMap& map = body.arch.map;
			return Tone{ body.tone.globalTone(), body.tone.spasmAmplitude(), body.tone.activeReflexLatencyS(),
						 body.tone.reflexesEnabled(), body.tone.boneTone( map.shinL ), body.tone.boneTone( map.thighL ),
						 body.tone.boneTone( map.shinR ), body.stimulusTimeS, body.reflexTimeS };
		} )
		// Dazed, then a fall is felt, then out cold.
		.over( "consciousness", { { 0., 0. }, { .5, 2. }, { 1.5, 3. } } )
		.over( "fallThreat", { { 0., 0. }, { .8, 1. } } )
		.during( 3.5, 120. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp",
			 "Limp collapse under joint limits and self-collision", "Collapse" )
		.config<AnatomicalRagdollConstraintsConfig>()
		.input<Fall>()
		.input( "ground", Ground{} )
		.limit( "pushForceN", -1500., 1500. )
		.limit( "ground.slopeX", -1., 1. )
		.limit( "ground.stairStartXCm", -200., 200. )
		.limit( "ground.stairRunCm", 10., 80. )
		.limit( "ground.stairRiseCm", 0., 40. )
		.limit( "ground.wallXCm", -300., 300. )
		.make( []( const AnatomicalRagdollConstraintsConfig& config, const Ground& ground ) {
			return Body( config, engineConfig<EuphoriaBalanceControllerConfig>(), ground );
		} )
		.step( []( Body& body, const Fall& in, float dt ) {
			body.feel( in.consciousness, 0.f, 0.f, dt );
			body.control.clearForcesAndResetTargets( body.arch );
			body.move( body.arch.map.thorax, in.pushForceN, dt, in.selfCollision );
		} )
		.answer( []( const Body& body ) {
			const uint32_t head = body.arch.map.head;
			return Fallen{ body.pose.pos( head ), body.pose.vel( head ), body.pose.pos( body.arch.map.pelvis ),
						   body.tone.globalTone(), measureMaxSelfCollisionPenetrationMm( body.pose, body.arch ), body.counted,
						   bonesOf( body.pose ) };
		} )
		// Out cold, and pushed in the chest for a fifth of a second.
		.over( "consciousness", { { 0., 0. }, { .25, 3. } } )
		.over( "pushForceN.x", { { 0., 0. }, { .25, 0. }, { .25, 250. }, { .45, 250. }, { .45, 0. } } )
		.during( 2.5, 60. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp",
			 "Capture-point stumble recovery and fall bracing" )
		.config<EuphoriaBalanceControllerConfig>()
		.input<Shove>()
		.input( "ground", Ground{} )
		.limit( "pushForceN", -3000., 3000. )
		.limit( "ground.slopeX", -1., 1. )
		.limit( "ground.stairStartXCm", -200., 200. )
		.limit( "ground.stairRunCm", 10., 80. )
		.limit( "ground.stairRiseCm", 0., 40. )
		.limit( "ground.wallXCm", -300., 300. )
		.make( []( const EuphoriaBalanceControllerConfig& config, const Ground& ground ) {
			return Body( engineConfig<AnatomicalRagdollConstraintsConfig>(), config, ground );
		} )
		.step( []( Body& body, const Shove& in, float dt ) {
			body.feel( in.consciousness, in.exertion01, in.leftKneeInjury01, dt );
			body.balance.step( body.pose, body.arch, body.ground, body.tone, body.control, dt );
			body.move( body.arch.map.thorax, in.pushForceN, dt );
		} )
		.answer( []( const Body& body ) { return body.balance.telemetry(); } )
		.answer( "bonePosCm", []( const Body& body ) { return bonesOf( body.pose ); } )
		.over( "pushForceN.x", { { 0., 0. }, { .3, 0. }, { .3, 600. }, { .5, 600. }, { .5, 0. } } )
		.during( 3., 60. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp",
			 "Railing grab, hang and overload release", "Grab" )
		.config<EuphoriaBalanceControllerConfig>()
		.input<Rail>()
		.limit( "railHeightCm", 60., 320. )
		.limit( "railAheadCm", -80., 80. )
		.limit( "maxGripForceOverrideN", 0., 5000. )
		.limit( "startHeightCm", 0., 300. )
		.limit( "startVelMps", -10., 10. )
		.limit( "pullForceN", -6000., 6000. )
		.make( []( const EuphoriaBalanceControllerConfig& config, const Rail& in ) {
			Body made( engineConfig<AnatomicalRagdollConstraintsConfig>(), config, Ground{}, V3{ 0.f, 0.f, in.startHeightCm } );
			for ( uint32_t i = 0; i < made.pose.boneCount; ++i )
				made.pose.setVel( i, in.startVelMps );
			GrabAnchor rail{};
			rail.kind = GrabAnchorKind::RailingSegment;
			rail.pointACm = V3{ in.railAheadCm, -60.f, in.railHeightCm };
			rail.pointBCm = V3{ in.railAheadCm, 60.f, in.railHeightCm };
			rail.maxGripForceOverrideN = in.maxGripForceOverrideN;
			(void)made.balance.grabSolver().addAnchor( rail );
			return made;
		} )
		.step( []( Body& body, const Rail& in, float dt ) {
			body.feel( ConsciousnessState::Alert, 0.f, 0.f, dt );
			body.balance.step( body.pose, body.arch, body.ground, body.tone, body.control, dt );
			body.move( body.arch.map.pelvis, in.pullForceN, dt );
		} )
		.answer( []( const Body& body ) {
			const std::span<const GrabHandState> hands = body.balance.grabSolver().hands();
			return Grip{ body.balance.telemetry().activeGrabHands, body.balance.grabSolver().anyReleasedByOverload(), hands[0],
						 hands[1], body.pose.pos( body.arch.map.pelvis ) };
		} )
		// It hangs, and from one second on is pulled down harder and harder.
		.over( "pullForceN.z", { { 0., 0. }, { 1., 0. }, { 3., -3000. } } )
		.during( 3.5, 60. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp",
			 "Contact-aware get-up from a resting posture" )
		.config<PoseMatchedGetUpAndCrowdConfig>()
		.input<Lying>()
		.input( "ground", Ground{ TerrainMode::Flat, 0.f, 0.f, 28.f, 18.f, 0.f } )
		.limit( "pitchDeg", -180., 180. )
		.limit( "rollDeg", -180., 180. )
		.limit( "pelvisXCm", -200., 400. )
		.limit( "pelvisHeightCm", 0., 120. )
		.limit( "ground.slopeX", -1., 1. )
		.limit( "ground.stairStartXCm", -200., 200. )
		.limit( "ground.stairRunCm", 10., 80. )
		.limit( "ground.stairRiseCm", 0., 40. )
		.limit( "ground.wallXCm", -300., 300. )
		.make( []( const PoseMatchedGetUpAndCrowdConfig& config, const Lying& in, const Ground& on ) {
			Riser made;
			made.arch = buildStandardHumanoidArchetype( engineConfig<AnatomicalRagdollConstraintsConfig>() );
			made.ground = surfaceOf( on );
			made.pose = laid( made.arch, made.ground, in );
			made.getUp.configure( config, uint32_t( made.arch.bones.size() ) );
			made.begun = made.getUp.beginGetUp( made.pose, made.arch, made.ground );
			return made;
		} )
		.step( []( Riser& riser, float dt ) { return riser.getUp.step( riser.pose, riser.arch, riser.ground, dt ); } )
		.answer( []( const Riser& riser ) {
			return Risen{ riser.pose.pos( riser.arch.map.pelvis ), riser.begun.standOriginCm, riser.begun.leftHandPushTargetCm,
						  riser.begun.rightHandPushTargetCm, riser.begun.worldYawRad, bonesOf( riser.pose ) };
		} )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp",
			 "Resting posture classification by how a body lies", "Posture" )
		.config<PoseMatchedGetUpAndCrowdConfig>()
		.input<Lying>()
		.input( "ground", Ground{ TerrainMode::Flat, 0.f, 0.f, 28.f, 18.f, 0.f } )
		.limit( "pitchDeg", -180., 180. )
		.limit( "rollDeg", -180., 180. )
		.limit( "pelvisXCm", -200., 400. )
		.limit( "pelvisHeightCm", 0., 120. )
		.limit( "ground.slopeX", -1., 1. )
		.limit( "ground.stairStartXCm", -200., 200. )
		.limit( "ground.stairRunCm", 10., 80. )
		.limit( "ground.stairRiseCm", 0., 40. )
		.limit( "ground.wallXCm", -300., 300. )
		.make( [] { return Skeleton{ buildStandardHumanoidArchetype( engineConfig<AnatomicalRagdollConstraintsConfig>() ) }; } )
		.answer( []( const Skeleton& body, const Lying& in, const Ground& on, const PoseMatchedGetUpAndCrowdConfig& config ) {
			const EnvironmentSurfaceQuery ground = surfaceOf( on );
			return classifyExtendedRestingPosture( laid( body.arch, ground, in ), body.arch, ground, config );
		} )
		.sweep( "rollDeg", -180., 180. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp",
			 "Crowd ragdoll pool tiers, sleep and wake", "Crowd" )
		.config<PoseMatchedGetUpAndCrowdConfig>()
		.input<Crowd>()
		.limit( "ragdolls", 1, 64 )
		.limit( "heroes", 0, 64 )
		.limit( "spacingCm", 60., 400. )
		.limit( "shoveImpulseNs", -200., 200. )
		.limit( "blastCentreCm", -400., 1600. )
		.limit( "blastRadiusCm", 0., 2000. )
		.limit( "blastImpulseNs", 0., 400. )
		.make( []( const PoseMatchedGetUpAndCrowdConfig& config, const Crowd& in ) { return Pool( config, in ); } )
		.step( []( Pool& crowd, const Crowd& in, float dt ) {
			if ( in.blastImpulseNs > 0.f && !crowd.blasted )
				crowd.wokenByBlast = crowd.pool.disturbInRadius( in.blastCentreCm, in.blastRadiusCm, in.blastImpulseNs );
			crowd.blasted = in.blastImpulseNs > 0.f;
			// On one core: the pool answers the same on one as on all of them.
			return crowd.pool.step( crowd.ground, dt, 1u );
		} )
		.answer( []( const Pool& crowd ) {
			Herd out{ crowd.wokenByBlast, crowd.pool.memoryBytes(), crowd.pool.slotsMemoryBytes(), {} };
			for ( uint32_t id = 0; id < crowd.pool.ragdollCount(); ++id )
				out.pelvisPosCm.push_back( crowd.pool.poseOf( id ).pos( 0u ) );
			return out;
		} )
		.over( "blastImpulseNs", { { 0., 0. }, { 4., 0. }, { 4., 90. } } )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp",
			 "Level-of-detail tiers by camera distance", "Lod" )
		.config<PoseMatchedGetUpAndCrowdConfig>()
		.input<Camera>()
		.limit( "distanceM", 0., 200. )
		.limit( "spacingM", .5, 10. )
		.limit( "ragdolls", 1, 64 )
		.make( [] {
			Kinds made{ engineConfig<AnatomicalRagdollConstraintsConfig>(), engineConfig<EuphoriaBalanceControllerConfig>(), {} };
			made.arch = buildStandardHumanoidArchetype( made.limits );
			return made;
		} )
		.answer( []( const Kinds& kinds, const Camera& in, const PoseMatchedGetUpAndCrowdConfig& config ) {
			CrowdRagdollPool pool;
			pool.configure( config, kinds.limits, kinds.reflexes );
			const uint32_t kind = pool.registerArchetype( kinds.arch );
			for ( uint32_t i = 0; i < in.ragdolls; ++i )
				(void)pool.spawnRagdoll( kind, RagdollLodTier::Tier0_Hero, V3{ float( i ) * in.spacingM * kRagdollMToCm, 0.f, 0.f } );
			// At the height of a standing pelvis, so that the distance is the one along the row.
			pool.updateDistanceLods( V3{ -in.distanceM * kRagdollMToCm, 0.f, kinds.arch.standingPelvisHeightCm } );
			// No time passes: the pool only counts what is in which tier.
			return pool.step( EnvironmentSurfaceQuery{}, 0.f, 1u );
		} )
		.sweep( "distanceM", 0., 100. );
} };

} // namespace
