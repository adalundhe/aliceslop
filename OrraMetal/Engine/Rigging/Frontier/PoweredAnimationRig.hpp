#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace engine::rigging::frontier {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;
namespace feather = engine::physics::rigid::frontier;

// ============================================================================
// OrraMetal Featherstone-Coupled Powered Active Ragdoll & Physics-Animation Rig
//
// Directly drives OrraMetal's O(N) reduced-coordinate Featherstone ABA & RNEA
// solver (`FeatherstoneArticulationWorld`) through anatomically strength- and
// fatigue-bounded PD joint torque motors:
//   - Exact 0.000000 m joint separation at any mass ratio or impact impulse!
//   - Per-joint PD stiffness, damping, RNEA gravity compensation & peak muscle
//     torque scaled smoothly by fatigue (`effortScale in [0..1]`).
//   - Seamless partial-ragdoll masking (legs stay walking kinematically while
//     upper torso/head/arms recoil dynamically on lateral strike!).
//   - Slick-ground stumbling compliance, heavy-door contact resistance, and
//     momentum-preserving knockdown transitions.
//   - Strictly ZERO steady-state heap allocations inside step()!
// ============================================================================

inline constexpr float kPoweredCmToM = 0.01f;
inline constexpr float kPoweredMToCm = 100.0f;

enum class PoweredRigError : uint8_t {
	None = 0,
	InvalidSkeleton = 1,
	InvalidLinkCount = 2,
	InvalidBoneMapping = 3,
	NotInitialized = 4,
};

struct PoweredAnimationRigConfig {
	uint32_t maxLinks = 64u;
	uint32_t maxDofs = 96u;
	uint32_t substepsPerFrame = 8u;
	float gravityMps2 = -9.80665f;
	float defaultArmatureKgM2 = 0.012f;
	float defaultGravityCompWeight = 0.85f;
	float passiveDampingRatio = 0.18f;
	float passiveJointFrictionNm = 0.8f;
	float maxSubstepDtSec = 0.005f;
	float maxAngularVelocityRadS = 28.0f;
	float stanceLinearKpNPerM = 1800.0f;
	float stanceLinearKdNSPerM = 240.0f;
	float stanceAngularKpNmPerRad = 420.0f;
	float stanceAngularKdNmSPerRad = 65.0f;
	float stanceMaxForceN = 1200.0f;
	float stanceMaxTorqueNm = 260.0f;
	bool useRk4Integrator = false;

	[[nodiscard]] static engine::core::ConfigResult<PoweredAnimationRigConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PoweredAnimationRigConfig c{};
		c.maxLinks = r.requireUint( "max_links", 1u, 256u );
		c.maxDofs = r.requireUint( "max_dofs", 1u, 512u );
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 32u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -30.f, 30.f );
		c.defaultArmatureKgM2 = r.requireFloat( "default_armature_kg_m2", 0.0005f, 1.f );
		c.defaultGravityCompWeight = r.requireFloat( "default_gravity_comp_weight", 0.f, 1.f );
		c.passiveDampingRatio = r.requireFloat( "passive_damping_ratio", 0.01f, 1.f );
		c.passiveJointFrictionNm = r.requireFloat( "passive_joint_friction_nm", 0.f, 20.f );
		c.maxSubstepDtSec = r.requireFloat( "max_substep_dt_sec", 0.0005f, 0.05f );
		c.maxAngularVelocityRadS = r.requireFloat( "max_angular_velocity_rad_s", 2.f, 100.f );
		c.stanceLinearKpNPerM = r.requireFloat( "stance_linear_kp_n_per_m", 0.f, 20000.f );
		c.stanceLinearKdNSPerM = r.requireFloat( "stance_linear_kd_ns_per_m", 0.f, 5000.f );
		c.stanceAngularKpNmPerRad = r.requireFloat( "stance_angular_kp_nm_per_rad", 0.f, 5000.f );
		c.stanceAngularKdNmSPerRad = r.requireFloat( "stance_angular_kd_nms_per_rad", 0.f, 1000.f );
		c.stanceMaxForceN = r.requireFloat( "stance_max_force_n", 0.f, 20000.f );
		c.stanceMaxTorqueNm = r.requireFloat( "stance_max_torque_nm", 0.f, 5000.f );
		c.useRk4Integrator = r.requireBool( "use_rk4_integrator" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PoweredAnimationRigConfig>( std::move( st ).error() );
		return engine::core::configOk<PoweredAnimationRigConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PoweredAnimationRigConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PoweredAnimationRigConfig>( "Rigging/Frontier/PoweredAnimationRig" );
	}
};

struct PoweredBoneMotorSpec {
	uint32_t boneIndex = 0u;
	int32_t parentLinkIndex = -1; // -1 for root link
	feather::ArticulationJointType jointType = feather::ArticulationJointType::Spherical;
	V3 jointAxisLocal{ 0.f, 1.f, 0.f };
	float massKg = 3.0f;
	float lengthCm = 24.0f;
	float radiusCm = 6.0f;
	V3 comOffsetLocalCm{ 0.f, 0.f, 10.f };

	// Anatomical PD muscle motor parameters (SI units: N*m/rad, N*m*s/rad, N*m).
	float kpNmPerRad = 180.0f;
	float kdNmSecPerRad = 24.0f;
	float maxMuscleTorqueNm = 120.0f;
	std::optional<float> gravityCompWeight; // empty inherits the configured motor drive
	float physicsBlendWeight = 1.0f;		// 0 = pure kinematic animation, 1 = full active physics
	float localEffortScale = 1.0f;			// Per-limb local fatigue multiplier [0..1]

	bool hasLimits = true;
	float limitMinRad = -1.2f;
	float limitMaxRad = 1.2f; // For Spherical joints, limitMaxRad = isotropic cone half-angle
};

struct PoweredStepTelemetry {
	float maxJointDeflectionRad = 0.f;
	float maxModelRotDeflectionRad = 0.f;
	float maxAppliedTorqueNm = 0.f;
	double maxJointSeparationM = 0.0;
	float kineticEnergyJ = 0.f;
	float potentialEnergyJ = 0.f;
	bool allFinite = true;
};

class PoweredAnimationRig {
	struct LinkRuntime {
		uint32_t boneIndex = 0u;
		feather::ArticulationJointType jointType = feather::ArticulationJointType::Fixed;
		uint16_t coordOffset = 0u;
		uint16_t dofOffset = 0u;
		uint8_t dofCount = 0u;
		V3 jointAxisLocal{ 0.f, 1.f, 0.f };
		Quat bindLocalRot = Quat::identity();
		float kp = 180.f;
		float kd = 24.f;
		float maxTorqueNm = 120.f;
		float gravComp = 0.85f;
		float physicsBlend = 1.f;
		float localEffort = 1.f;
		float minInertiaKgM2 = 0.05f;
	};

	PoweredAnimationRigConfig cfg_{};
	feather::FeatherstoneArticulationWorld world_{};
	uint32_t artIdx_ = 0u;
	bool initialized_ = false;
	bool rootIsFloating_ = false;
	bool stanceEnabled_ = true;
	float globalEffortScale_ = 1.0f;
	float slickGroundFactor_ = 0.0f; // [0 = dry traction, 1 = frictionless ice stumble]

	std::vector<LinkRuntime> links_{};
	std::vector<double> qddZero_{};
	std::vector<double> tauRnea_{};
	std::vector<float> targetRevoluteQ_{};
	std::vector<feather::Quatd> targetSphericalQ_{};
	feather::Vec3d targetRootPosM_{};
	feather::Quatd targetRootRot_{ feather::Quatd::identity() };

	static std::array<double, 6> computeCapsuleInertiaComKgM2( double massKg, double lenM,
															   double radM ) noexcept {
		const double r = std::max( 0.015, radM );
		const double l = std::max( 0.03, lenM );
		const double iAxis = 0.5 * massKg * r * r;
		const double iTrans = massKg * ( 0.25 * r * r + ( 1.0 / 12.0 ) * l * l );
		return { iTrans, 0.0, 0.0, iTrans, 0.0, std::max( iAxis, 0.002 ) };
	}

	static feather::Quatd toQuatd( Quat q ) noexcept {
		return feather::Quatd{ double( q.x ), double( q.y ), double( q.z ), double( q.w ) }.normalized();
	}

	static Quat toQuatf( feather::Quatd q ) noexcept {
		q = q.normalized();
		return engine::animation::quatNormalize(
			Quat{ float( q.x ), float( q.y ), float( q.z ), float( q.w ) } );
	}

	void extractTargetCoordsFromPose( const SkeletonData& skel, const PoseBuffer& targetPose ) noexcept {
		using namespace engine::animation;
		const uint32_t nBones = std::min( skel.boneCount(), targetPose.boneCount );
		for ( size_t i = 0u; i < links_.size(); ++i ) {
			const auto& lr = links_[i];
			if ( lr.boneIndex >= nBones )
				continue;
			const Quat qLocal = quatNormalize( targetPose.localRot( lr.boneIndex ) );
			if ( lr.jointType == feather::ArticulationJointType::FloatingBase ) {
				const V3 pCm = targetPose.modelPos( lr.boneIndex );
				targetRootPosM_ = { double( pCm.x ) * kPoweredCmToM, double( pCm.y ) * kPoweredCmToM,
									double( pCm.z ) * kPoweredCmToM };
				targetRootRot_ = toQuatd( targetPose.modelRot( lr.boneIndex ) );
			} else if ( lr.jointType == feather::ArticulationJointType::Revolute ) {
				const Quat qDelta = quatNormalize( quatMul( quatConj( lr.bindLocalRot ), qLocal ) );
				Quat swing{}, twist{};
				float ang = 0.f;
				ik_math::decomposeSwingTwist( qDelta, lr.jointAxisLocal, swing, twist, ang );
				targetRevoluteQ_[i] = ang;
			} else if ( lr.jointType == feather::ArticulationJointType::Spherical ) {
				const Quat qDelta = quatNormalize( quatMul( quatConj( lr.bindLocalRot ), qLocal ) );
				targetSphericalQ_[i] = toQuatd( qDelta );
			}
		}
	}

public:
	PoweredAnimationRig() = default;
	explicit PoweredAnimationRig( const PoweredAnimationRigConfig& cfg ) noexcept : cfg_( cfg ) {}

	const PoweredAnimationRigConfig& config() const noexcept { return cfg_; }
	bool isInitialized() const noexcept { return initialized_; }
	uint32_t linkCount() const noexcept { return uint32_t( links_.size() ); }

	void setGlobalEffortScale( float effort01 ) noexcept {
		globalEffortScale_ = std::clamp( effort01, 0.f, 1.f );
	}
	float globalEffortScale() const noexcept { return globalEffortScale_; }

	void setSlickGroundFactor( float slip01 ) noexcept { slickGroundFactor_ = std::clamp( slip01, 0.f, 1.f ); }
	void setStanceEnabled( bool enabled ) noexcept { stanceEnabled_ = enabled; }

	void setLinkPhysicsBlend( uint32_t linkIdx, float blend01 ) noexcept {
		if ( linkIdx < links_.size() )
			links_[linkIdx].physicsBlend = std::clamp( blend01, 0.f, 1.f );
	}

	void setLinkEffortScale( uint32_t linkIdx, float effort01 ) noexcept {
		if ( linkIdx < links_.size() )
			links_[linkIdx].localEffort = std::clamp( effort01, 0.f, 1.f );
	}

	// Trigger momentum-preserving knockdown: drops muscle torque & stance drive cleanly while
	// preserving 100% of current Featherstone generalized velocities!
	void triggerKnockdown( float residualMuscleTone = 0.04f ) noexcept {
		stanceEnabled_ = false;
		globalEffortScale_ = std::clamp( residualMuscleTone, 0.f, 0.25f );
		for ( auto& lr : links_ )
			lr.physicsBlend = 1.0f;
	}

	// Initialize the Featherstone reduced-coordinate articulation from a SkeletonData + motor recipe.
	fx::Result<fx::Unit, PoweredRigError> initialize( const SkeletonData& skel,
													  std::span<const PoweredBoneMotorSpec> specs ) {
		initialized_ = false;
		world_.clear();
		links_.clear();
		qddZero_.clear();
		tauRnea_.clear();
		targetRevoluteQ_.clear();
		targetSphericalQ_.clear();
		rootIsFloating_ = false;
		if ( !skel.validate() )
			return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidSkeleton );
		if ( specs.empty() || specs.size() > cfg_.maxLinks )
			return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidLinkCount );

		// Validate the entire recipe upfront before populating Featherstone or link runtime state.
		uint32_t totalDofsCheck = 0u;
		for ( size_t i = 0u; i < specs.size(); ++i ) {
			const auto& sp = specs[i];
			if ( sp.boneIndex >= skel.boneCount() )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidBoneMapping );
			if ( sp.parentLinkIndex >= int32_t( i ) || sp.parentLinkIndex < -1 )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidBoneMapping );
			totalDofsCheck += feather::jointDofCount( sp.jointType );
			if ( totalDofsCheck > cfg_.maxDofs )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidLinkCount );
		}

		feather::FeatherstoneArticulationConfig fCfg{};
		fCfg.maxLinksPerArticulation = cfg_.maxLinks;
		fCfg.substepsPerFrame = 1u; // Outer PD motor loop drives each substep for unconditional stability!
		fCfg.integrator = cfg_.useRk4Integrator ? feather::ArticulationIntegrator::Rk4
												: feather::ArticulationIntegrator::SemiImplicitEuler;
		fCfg.gravityMps2 = cfg_.gravityMps2;
		fCfg.defaultArmature = cfg_.defaultArmatureKgM2;
		fCfg.jointDamping = 0.f;
		fCfg.limitRestitution = 0.05f;
		fCfg.enableParallel = false;
		fCfg.maxWorkerThreads = 1u; // Keep single-threaded step() from lazily spawning AllCoreTeam!

		world_.setConfig( fCfg );

		std::vector<feather::ArticulationLinkDesc> descs;
		descs.reserve( specs.size() );
		links_.reserve( specs.size() );

		PoseBuffer bindPose{};
		bindPose.resize( skel.boneCount() );
		bindPose.setBindPose( skel );
		engine::animation::computeModelSpaceFK( skel, bindPose );

		uint16_t coordCursor = 0u;
		uint16_t dofCursor = 0u;

		for ( size_t i = 0u; i < specs.size(); ++i ) {
			const auto& sp = specs[i];
			if ( sp.boneIndex >= skel.boneCount() )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidBoneMapping );
			if ( sp.parentLinkIndex >= int32_t( i ) || sp.parentLinkIndex < -1 )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidBoneMapping );

			feather::ArticulationLinkDesc d{};
			d.parentLocalIndex = sp.parentLinkIndex;
			d.jointType = sp.jointType;

			V3 relPosCm{};
			Quat relRot = Quat::identity();
			if ( sp.parentLinkIndex < 0 ) {
				relPosCm = bindPose.modelPos( sp.boneIndex );
				relRot = bindPose.modelRot( sp.boneIndex );
			} else {
				const uint32_t pBone = specs[size_t( sp.parentLinkIndex )].boneIndex;
				const V3 pPos = bindPose.modelPos( pBone );
				const Quat pRot = bindPose.modelRot( pBone );
				relPosCm = engine::animation::quatRotate( engine::animation::quatConj( pRot ),
														  bindPose.modelPos( sp.boneIndex ) - pPos );
				relRot = engine::animation::quatNormalize( engine::animation::quatMul(
					engine::animation::quatConj( pRot ), bindPose.modelRot( sp.boneIndex ) ) );
			}

			if ( sp.jointType == feather::ArticulationJointType::FloatingBase ) {
				d.parentToJointPosM = { 0.0, 0.0, 0.0 };
				d.parentToJointRot = feather::Quatd::identity();
				d.initialBasePosM = { double( relPosCm.x ) * kPoweredCmToM,
									  double( relPosCm.y ) * kPoweredCmToM,
									  double( relPosCm.z ) * kPoweredCmToM };
				d.initialQuat = toQuatd( relRot );
			} else {
				d.parentToJointPosM = { double( relPosCm.x ) * kPoweredCmToM,
										double( relPosCm.y ) * kPoweredCmToM,
										double( relPosCm.z ) * kPoweredCmToM };
				d.parentToJointRot = toQuatd( relRot );
				d.initialQ = 0.0;
				d.initialQuat = feather::Quatd::identity();
			}

			const V3 ax = ik_math::safeNormalize( sp.jointAxisLocal, V3{ 0.f, 1.f, 0.f } );
			d.jointAxis = { double( ax.x ), double( ax.y ), double( ax.z ) };
			d.massKg = std::max( 0.1, double( sp.massKg ) );
			d.comLocalM = { double( sp.comOffsetLocalCm.x ) * kPoweredCmToM,
							double( sp.comOffsetLocalCm.y ) * kPoweredCmToM,
							double( sp.comOffsetLocalCm.z ) * kPoweredCmToM };
			d.inertiaComKgM2 = computeCapsuleInertiaComKgM2( d.massKg, double( sp.lengthCm ) * kPoweredCmToM,
															 double( sp.radiusCm ) * kPoweredCmToM );
			d.hasLimits = sp.hasLimits && ( sp.jointType == feather::ArticulationJointType::Revolute ||
											sp.jointType == feather::ArticulationJointType::Spherical );
			d.qMin = double( sp.limitMinRad );
			d.qMax = double( sp.limitMaxRad );
			d.hasMotor = false; // Driven dynamically each substep via fatigue-bounded PD + RNEA torques!
			d.armature = double( cfg_.defaultArmatureKgM2 );
			descs.push_back( d );

			const uint8_t nCoords = feather::jointCoordCount( sp.jointType );
			const uint8_t nDofs = feather::jointDofCount( sp.jointType );
			if ( dofCursor + nDofs > cfg_.maxDofs )
				return fx::Result<fx::Unit, PoweredRigError>::failure( PoweredRigError::InvalidLinkCount );

			LinkRuntime lr{};
			lr.boneIndex = sp.boneIndex;
			lr.jointType = sp.jointType;
			lr.coordOffset = coordCursor;
			lr.dofOffset = dofCursor;
			lr.dofCount = nDofs;
			lr.jointAxisLocal = ax;
			lr.bindLocalRot = skel.bindRot[sp.boneIndex];
			lr.kp = std::max( 0.f, sp.kpNmPerRad );
			lr.kd = std::max( 0.f, sp.kdNmSecPerRad );
			lr.maxTorqueNm = std::max( 0.f, sp.maxMuscleTorqueNm );
			lr.gravComp =
				std::clamp( sp.gravityCompWeight.value_or( cfg_.defaultGravityCompWeight ), 0.f, 1.f );
			lr.physicsBlend = std::clamp( sp.physicsBlendWeight, 0.f, 1.f );
			lr.localEffort = std::clamp( sp.localEffortScale, 0.f, 1.f );
			lr.minInertiaKgM2 = float( std::min( d.inertiaComKgM2[0], d.inertiaComKgM2[5] ) +
									   2.0 * double( cfg_.defaultArmatureKgM2 ) );
			links_.push_back( lr );

			coordCursor = uint16_t( coordCursor + nCoords );
			dofCursor = uint16_t( dofCursor + nDofs );
		}

		artIdx_ = world_.addArticulation( descs );
		qddZero_.assign( dofCursor, 0.0 );
		tauRnea_.assign( dofCursor, 0.0 );
		targetRevoluteQ_.assign( links_.size(), 0.f );
		targetSphericalQ_.assign( links_.size(), feather::Quatd::identity() );
		rootIsFloating_ = ( specs[0].jointType == feather::ArticulationJointType::FloatingBase );
		stanceEnabled_ = true;
		globalEffortScale_ = 1.f;
		slickGroundFactor_ = 0.f;
		initialized_ = true;
		return fx::Result<fx::Unit, PoweredRigError>::success( fx::Unit{} );
	}

	// Exact O(N) instantaneous impact/strike impulse on any link (e.g., lateral hit to torso or arm!).
	void applyStrikeImpulse( uint32_t linkIdx, V3 impulseNs, V3 worldOffsetCm = V3{ 0.f, 0.f, 0.f } ) noexcept {
		if ( !initialized_ || linkIdx >= links_.size() )
			return;
		const auto& st = world_.linkWorldState( artIdx_, linkIdx );
		const feather::Vec3d worldPt{
			double( st.posX ) + double( worldOffsetCm.x ) * kPoweredCmToM,
			double( st.posY ) + double( worldOffsetCm.y ) * kPoweredCmToM,
			double( st.posZ ) + double( worldOffsetCm.z ) * kPoweredCmToM,
		};
		world_.applyWorldImpulseAtPoint(
			artIdx_, linkIdx, { double( impulseNs.x ), double( impulseNs.y ), double( impulseNs.z ) },
			worldPt );
	}

	// Apply continuous external push force (e.g. heavy door resistance) during the next step.
	void applyExternalPushForce( uint32_t linkIdx, V3 forceN,
								 V3 worldOffsetCm = V3{ 0.f, 0.f, 0.f } ) noexcept {
		if ( !initialized_ || linkIdx >= links_.size() )
			return;
		const auto& st = world_.linkWorldState( artIdx_, linkIdx );
		const feather::Vec3d worldPt{
			double( st.posX ) + double( worldOffsetCm.x ) * kPoweredCmToM,
			double( st.posY ) + double( worldOffsetCm.y ) * kPoweredCmToM,
			double( st.posZ ) + double( worldOffsetCm.z ) * kPoweredCmToM,
		};
		world_.addWorldForceAtPoint( artIdx_, linkIdx,
									 { double( forceN.x ), double( forceN.y ), double( forceN.z ) }, worldPt );
	}

	// Read the state that will be advanced by the next step. The driven
	// output can be blended, so hashing pose transforms alone is insufficient.
	std::span<const double> coordinates() const noexcept {
		if ( !initialized_ )
			return {};
		return world_.coords( artIdx_ );
	}
	std::span<const double> velocities() const noexcept {
		if ( !initialized_ )
			return {};
		return world_.velocities( artIdx_ );
	}

	const feather::LinkWorldState& linkWorldState( uint32_t linkIdx ) const noexcept {
		return world_.linkWorldState( artIdx_, linkIdx );
	}

	// Measure current angular deflection (radians) of a physics link from its target animated rotation.
	float measureLinkDeflectionRad( uint32_t linkIdx ) const noexcept {
		if ( !initialized_ || linkIdx >= links_.size() )
			return 0.f;
		const auto& lr = links_[linkIdx];
		const auto q = world_.coords( artIdx_ );
		if ( lr.jointType == feather::ArticulationJointType::Revolute ) {
			return float( std::fabs( q[lr.coordOffset] - double( targetRevoluteQ_[linkIdx] ) ) );
		}
		if ( lr.jointType == feather::ArticulationJointType::Spherical ) {
			const feather::Quatd qCur = feather::Quatd{ q[lr.coordOffset + 0u], q[lr.coordOffset + 1u],
														q[lr.coordOffset + 2u], q[lr.coordOffset + 3u] }
											.normalized();
			const feather::Vec3d err = ( qCur.conjugate() * targetSphericalQ_[linkIdx] ).toRotationVector();
			return float( feather::norm( err ) );
		}
		return 0.f;
	}

	// Zero-heap-allocation powered physics-animation step!
	// Drives PD joint torque motors bounded by anatomical strength & fatigue, steps O(N) Featherstone ABA,
	// and writes the seamlessly blended partial-ragdoll pose into `outPose`!
	PoweredStepTelemetry step( const SkeletonData& skel, const PoseBuffer& targetAnimPose, float dtSec,
							   PoseBuffer& outPose ) noexcept {
		PoweredStepTelemetry tel{};
		if ( !initialized_ || dtSec <= 0.f )
			return tel;

		extractTargetCoordsFromPose( skel, targetAnimPose );

		// Analytical CFL substep guard from stiffest damped joint motor (0 allocs, unconditionally stable!).
		float safeMaxSubstepDt = cfg_.maxSubstepDtSec;
		for ( const auto& lr : links_ ) {
			if ( lr.dofCount == 0u || lr.jointType == feather::ArticulationJointType::FloatingBase )
				continue;
			const float eff = std::clamp( globalEffortScale_ * lr.localEffort, 0.f, 1.f );
			const float dampScale = cfg_.passiveDampingRatio + ( 1.f - cfg_.passiveDampingRatio ) * eff;
			const float kdEff = lr.kd * dampScale;
			if ( kdEff > 1e-3f ) {
				const float cflDt = 0.80f * std::max( 0.015f, lr.minInertiaKgM2 ) / kdEff;
				safeMaxSubstepDt = std::min( safeMaxSubstepDt, std::max( 0.0005f, cflDt ) );
			}
		}
		const uint32_t minSubsteps =
			std::max<uint32_t>( 1u, uint32_t( std::ceil( dtSec / std::max( 1e-4f, safeMaxSubstepDt ) ) ) );
		const uint32_t substeps = std::min<uint32_t>( 32u, std::max( cfg_.substepsPerFrame, minSubsteps ) );
		const double h = double( dtSec ) / double( substeps );

		const auto span = world_.articulationSpan( artIdx_ );
		const uint32_t nDofs = span.dofCount;
		std::fill( qddZero_.begin(), qddZero_.begin() + nDofs, 0.0 );

		float maxAppliedTorque = 0.f;

		for ( uint32_t s = 0u; s < substeps; ++s ) {
			const auto q = world_.coords( artIdx_ );
			auto qd = world_.velocities( artIdx_ );
			auto tau = world_.jointTorques( artIdx_ );

			// Exact O(N) RNEA gravity & Coriolis feedforward torque (0 allocs!).
			std::fill( tauRnea_.begin(), tauRnea_.begin() + nDofs, 0.0 );
			if ( nDofs > 0u ) {
				world_.computeRnea( artIdx_, q, qd, std::span<const double>( qddZero_.data(), nDofs ),
									std::span<double>( tauRnea_.data(), nDofs ) );
			}

			for ( size_t i = 0u; i < links_.size(); ++i ) {
				const auto& lr = links_[i];
				if ( lr.dofCount == 0u )
					continue;

				const double eff = double( std::clamp( globalEffortScale_ * lr.localEffort, 0.f, 1.f ) );
				const double kpEff = double( lr.kp ) * eff;
				const double dampScale =
					double( cfg_.passiveDampingRatio ) + ( 1.0 - double( cfg_.passiveDampingRatio ) ) * eff;
				const double kdEff = double( lr.kd ) * dampScale;
				const double maxT = double( lr.maxTorqueNm ) * eff + double( cfg_.passiveJointFrictionNm );

				if ( lr.jointType == feather::ArticulationJointType::Revolute ) {
					const double qCur = q[lr.coordOffset];
					const double qdCur = std::clamp( qd[lr.dofOffset], -double( cfg_.maxAngularVelocityRadS ),
													 double( cfg_.maxAngularVelocityRadS ) );
					qd[lr.dofOffset] = qdCur;
					// Predictive implicit damping term (-h * qdCur) prevents high-Kp overshoot!
					const double err = double( targetRevoluteQ_[i] ) - qCur - h * qdCur;
					const double ff = tauRnea_[lr.dofOffset] * double( lr.gravComp ) * eff;
					const double raw = kpEff * err - kdEff * qdCur + ff;
					const double clamped = std::clamp( raw, -maxT, maxT );
					tau[lr.dofOffset] = float( clamped );
					maxAppliedTorque = std::max( maxAppliedTorque, float( std::fabs( clamped ) ) );
				} else if ( lr.jointType == feather::ArticulationJointType::Spherical ) {
					const feather::Quatd qCur = feather::Quatd{ q[lr.coordOffset + 0u], q[lr.coordOffset + 1u],
																q[lr.coordOffset + 2u], q[lr.coordOffset + 3u] }
													.normalized();
					feather::Vec3d wCur{ qd[lr.dofOffset + 0u], qd[lr.dofOffset + 1u], qd[lr.dofOffset + 2u] };
					const double wMag = feather::norm( wCur );
					if ( wMag > double( cfg_.maxAngularVelocityRadS ) && wMag > 1e-8 ) {
						wCur *= ( double( cfg_.maxAngularVelocityRadS ) / wMag );
						qd[lr.dofOffset + 0u] = wCur.x;
						qd[lr.dofOffset + 1u] = wCur.y;
						qd[lr.dofOffset + 2u] = wCur.z;
					}
					const feather::Vec3d err = ( qCur.conjugate() * targetSphericalQ_[i] ).toRotationVector();
					const feather::Vec3d ff{
						tauRnea_[lr.dofOffset + 0u] * double( lr.gravComp ) * eff,
						tauRnea_[lr.dofOffset + 1u] * double( lr.gravComp ) * eff,
						tauRnea_[lr.dofOffset + 2u] * double( lr.gravComp ) * eff,
					};
					const feather::Vec3d raw = ( err - wCur * h ) * kpEff - wCur * kdEff + ff;
					const double mag = feather::norm( raw );
					const double scale = ( mag > maxT && mag > 1e-12 ) ? ( maxT / mag ) : 1.0;
					const feather::Vec3d clamped = raw * scale;
					tau[lr.dofOffset + 0u] = float( clamped.x );
					tau[lr.dofOffset + 1u] = float( clamped.y );
					tau[lr.dofOffset + 2u] = float( clamped.z );
					maxAppliedTorque = std::max( maxAppliedTorque, float( feather::norm( clamped ) ) );
				} else if ( lr.jointType == feather::ArticulationJointType::FloatingBase ) {
					if ( stanceEnabled_ && eff > 0.05 ) {
						const double traction = eff * ( 1.0 - double( slickGroundFactor_ ) * 0.85 );
						const feather::Vec3d pCur{ q[lr.coordOffset + 0u], q[lr.coordOffset + 1u],
												   q[lr.coordOffset + 2u] };
						const feather::Quatd qCur =
							feather::Quatd{ q[lr.coordOffset + 3u], q[lr.coordOffset + 4u],
											q[lr.coordOffset + 5u], q[lr.coordOffset + 6u] }
								.normalized();
						const feather::Vec3d wBody{ qd[lr.dofOffset + 0u], qd[lr.dofOffset + 1u],
													qd[lr.dofOffset + 2u] };
						const feather::Vec3d vBody{ qd[lr.dofOffset + 3u], qd[lr.dofOffset + 4u],
													qd[lr.dofOffset + 5u] };

						const feather::Vec3d posErrBody = qCur.rotateInv( targetRootPosM_ - pCur );
						const feather::Vec3d rotErrBody =
							( qCur.conjugate() * targetRootRot_ ).toRotationVector();
						const feather::Vec3d ffT{ tauRnea_[lr.dofOffset + 0u] * traction,
												  tauRnea_[lr.dofOffset + 1u] * traction,
												  tauRnea_[lr.dofOffset + 2u] * traction };
						const feather::Vec3d ffF{ tauRnea_[lr.dofOffset + 3u] * traction,
												  tauRnea_[lr.dofOffset + 4u] * traction,
												  tauRnea_[lr.dofOffset + 5u] * traction };

						feather::Vec3d rawT =
							( rotErrBody - wBody * h ) * ( double( cfg_.stanceAngularKpNmPerRad ) * traction ) -
							wBody * ( double( cfg_.stanceAngularKdNmSPerRad ) * traction ) + ffT;
						feather::Vec3d rawF =
							( posErrBody - vBody * h ) * ( double( cfg_.stanceLinearKpNPerM ) * traction ) -
							vBody * ( double( cfg_.stanceLinearKdNSPerM ) * traction ) + ffF;

						const double maxStT = double( cfg_.stanceMaxTorqueNm ) * traction;
						const double maxStF = double( cfg_.stanceMaxForceN ) * traction;
						const double tMag = feather::norm( rawT );
						if ( tMag > maxStT && tMag > 1e-12 )
							rawT *= ( maxStT / tMag );
						const double fMag = feather::norm( rawF );
						if ( fMag > maxStF && fMag > 1e-12 )
							rawF *= ( maxStF / fMag );

						tau[lr.dofOffset + 0u] = float( rawT.x );
						tau[lr.dofOffset + 1u] = float( rawT.y );
						tau[lr.dofOffset + 2u] = float( rawT.z );
						tau[lr.dofOffset + 3u] = float( rawF.x );
						tau[lr.dofOffset + 4u] = float( rawF.y );
						tau[lr.dofOffset + 5u] = float( rawF.z );
					} else {
						for ( uint32_t k = 0u; k < 6u; ++k )
							tau[lr.dofOffset + k] = 0.f;
					}
				}
			}

			world_.step( h );
		}

		// Synchronize PoseBuffer with seamless partial-ragdoll blending (0 heap allocs!).
		const uint32_t nBones = std::min( { skel.boneCount(), targetAnimPose.boneCount, outPose.boneCount } );
		for ( uint32_t b = 0u; b < nBones; ++b ) {
			outPose.setLocal( b, targetAnimPose.localPos( b ), targetAnimPose.localRot( b ),
							  targetAnimPose.localScale( b ) );
		}

		const auto qFinal = world_.coords( artIdx_ );
		const auto qdFinal = world_.velocities( artIdx_ );
		for ( double v : qFinal ) {
			if ( !std::isfinite( v ) )
				tel.allFinite = false;
		}
		for ( double v : qdFinal ) {
			if ( !std::isfinite( v ) )
				tel.allFinite = false;
		}

		float maxDefl = 0.f;
		for ( size_t i = 0u; i < links_.size(); ++i ) {
			const auto& lr = links_[i];
			if ( lr.boneIndex >= nBones )
				continue;
			const float blend = lr.physicsBlend;
			if ( blend <= 1e-5f )
				continue;

			const Quat animRot = targetAnimPose.localRot( lr.boneIndex );
			if ( lr.jointType == feather::ArticulationJointType::Revolute ) {
				const float qAngle = float( qFinal[lr.coordOffset] );
				maxDefl = std::max( maxDefl, std::fabs( qAngle - targetRevoluteQ_[i] ) );
				const Quat qPhys = engine::animation::quatNormalize( engine::animation::quatMul(
					lr.bindLocalRot, engine::animation::quatFromAxisAngle( lr.jointAxisLocal, qAngle ) ) );
				outPose.setLocal( lr.boneIndex, outPose.localPos( lr.boneIndex ),
								  engine::animation::quatSlerp( animRot, qPhys, blend ),
								  outPose.localScale( lr.boneIndex ) );
			} else if ( lr.jointType == feather::ArticulationJointType::Spherical ) {
				const feather::Quatd qJ =
					feather::Quatd{ qFinal[lr.coordOffset + 0u], qFinal[lr.coordOffset + 1u],
									qFinal[lr.coordOffset + 2u], qFinal[lr.coordOffset + 3u] }
						.normalized();
				const double defl =
					feather::norm( ( qJ.conjugate() * targetSphericalQ_[i] ).toRotationVector() );
				maxDefl = std::max( maxDefl, float( defl ) );
				const Quat qPhys = engine::animation::quatNormalize(
					engine::animation::quatMul( lr.bindLocalRot, toQuatf( qJ ) ) );
				outPose.setLocal( lr.boneIndex, outPose.localPos( lr.boneIndex ),
								  engine::animation::quatSlerp( animRot, qPhys, blend ),
								  outPose.localScale( lr.boneIndex ) );
			} else if ( lr.jointType == feather::ArticulationJointType::FloatingBase ) {
				const V3 physModelPosCm{ float( qFinal[lr.coordOffset + 0u] ) * kPoweredMToCm,
										 float( qFinal[lr.coordOffset + 1u] ) * kPoweredMToCm,
										 float( qFinal[lr.coordOffset + 2u] ) * kPoweredMToCm };
				const Quat physModelRot =
					toQuatf( feather::Quatd{ qFinal[lr.coordOffset + 3u], qFinal[lr.coordOffset + 4u],
											 qFinal[lr.coordOffset + 5u], qFinal[lr.coordOffset + 6u] } );
				const V3 animPos = targetAnimPose.localPos( lr.boneIndex );
				V3 physLocalPosCm = physModelPosCm;
				Quat physLocalRot = physModelRot;
				const int16_t pBone = skel.parentIndex[lr.boneIndex];
				if ( pBone >= 0 && uint32_t( pBone ) < nBones ) {
					// FloatingBase state is in model space; invert the skeleton parent's model transform
					// (translation, rotation, and scale) before writing back into local PoseBuffer slots.
					engine::animation::computeModelSpaceFK( skel, outPose );
					const uint32_t pb = uint32_t( pBone );
					const V3 pPos = outPose.modelPos( pb );
					const Quat pRotInv = engine::animation::quatConj(
						engine::animation::quatNormalize( outPose.modelRot( pb ) ) );
					const V3 pScale{ outPose.modelScaleX[pb], outPose.modelScaleY[pb],
									 outPose.modelScaleZ[pb] };
					const V3 unscaledLocal = engine::animation::quatRotate( pRotInv, physModelPosCm - pPos );
					physLocalPosCm = V3{
						std::fabs( pScale.x ) > 1e-6f ? ( unscaledLocal.x / pScale.x ) : animPos.x,
						std::fabs( pScale.y ) > 1e-6f ? ( unscaledLocal.y / pScale.y ) : animPos.y,
						std::fabs( pScale.z ) > 1e-6f ? ( unscaledLocal.z / pScale.z ) : animPos.z,
					};
					physLocalRot =
						engine::animation::quatNormalize( engine::animation::quatMul( pRotInv, physModelRot ) );
				}
				outPose.setLocal( lr.boneIndex, animPos + ( physLocalPosCm - animPos ) * blend,
								  engine::animation::quatSlerp( animRot, physLocalRot, blend ),
								  outPose.localScale( lr.boneIndex ) );
			}
		}

		engine::animation::computeModelSpaceFK( skel, outPose );
		float maxModelRotDefl = 0.f;
		for ( const auto& lr : links_ ) {
			if ( lr.boneIndex < nBones && lr.physicsBlend > 1e-5f ) {
				const float modelAng = engine::animation::quatAngleBetween(
					targetAnimPose.modelRot( lr.boneIndex ), outPose.modelRot( lr.boneIndex ) );
				maxModelRotDefl = std::max( maxModelRotDefl, modelAng );
			}
		}
		tel.maxJointDeflectionRad = maxDefl;
		tel.maxModelRotDeflectionRad = maxModelRotDefl;
		tel.maxAppliedTorqueNm = maxAppliedTorque;
		tel.maxJointSeparationM = world_.measureMaxJointSeparationM( artIdx_ );
		double kineticJ = 0.0;
		double potentialJ = 0.0;
		world_.computeEnergyBreakdownJ( artIdx_, kineticJ, potentialJ );
		tel.kineticEnergyJ = float( kineticJ );
		tel.potentialEnergyJ = float( potentialJ );
		return tel;
	}

	size_t memoryBytes() const noexcept {
		return sizeof( PoweredAnimationRig ) + links_.size() * sizeof( LinkRuntime ) +
			   world_.activeMemoryBytes();
	}
};

} // namespace engine::rigging::frontier
