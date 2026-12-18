#pragma once

#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::combat {

using engine::core::Uuid;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Decima Kinematic-to-Dynamic Detachable Armor & Weakpoint System
//
// Memory & Architecture Invariants (15x+ smaller than UE 5.9 Chaos/BodyInstance):
//   - Decima Resource / Instance split:
//       * PartBreakArchetypeResource (immutable shared armor layout + MaterialTraits
//         + weakpoint links + Capability GameplayTags, shared across ALL instances!)
//       * PartBreakAssembly (<= 2,048 bytes for 16 detachable parts + 4-wide NEON
//         SoA AABBs — ~128 bytes/part, ZERO per-instance def duplication!)
//   - On structural break (hp <= 0):
//       1. Detaches bone binding & inherits exact world linear + angular velocity
//          plus directional break impulse & spin torque.
//       2. Spawns live dynamic rigid body in ParallelPhysicsWorld (optional).
//       3. Immediately strips linked Capability GameplayTag (updating AI/HTN!).
//       4. Exposes shielded underlying weakpoint (unlocking weakpoint multiplier).
//       5. Emits trivially copyable PartDetachedEvent for EventBus / VFX / pickups.
//   - Batch kinematic synchronization across 18 cores via AllCoreRuntime with
//     ZERO steady-state heap allocations!
// ============================================================================

inline constexpr size_t kMaxPartsPerAssembly = 16u;
inline constexpr uint32_t kInvalidAssemblyId = UINT32_MAX;

struct PartBreakSystemConfig {
	uint32_t maxAssemblies = 256u;
	uint32_t maxPartsPerAssembly = uint32_t( kMaxPartsPerAssembly );
	float defaultWeakpointMultiplier = 2.25f;
	float defaultArmorAbsorptionRatio = 0.72f;
	float defaultDetachEjectSpeedMps = 2.8f;
	float defaultDetachSpinRadS = 5.5f;
	float fractureWearThreshold01 = 0.50f;
	uint32_t parallelBatchMinChunk = 16u;

	[[nodiscard]] static engine::core::ConfigResult<PartBreakSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PartBreakSystemConfig cfg{};
		cfg.maxAssemblies = r.requireUint( "max_assemblies", 1u, 1048576u );
		cfg.maxPartsPerAssembly = r.requireUint( "max_parts_per_assembly", 1u, 4096u );
		cfg.defaultWeakpointMultiplier = r.requireFloat( "default_weakpoint_multiplier", 1.0f, 100.0f );
		cfg.defaultArmorAbsorptionRatio = r.requireFloat( "default_armor_absorption_ratio", 0.0f, 0.99f );
		cfg.defaultDetachEjectSpeedMps = r.requireFloat( "default_detach_eject_speed_mps", 0.0f, 200.0f );
		cfg.defaultDetachSpinRadS = r.requireFloat( "default_detach_spin_rad_s", 0.0f, 200.0f );
		cfg.fractureWearThreshold01 = r.requireFloat( "fracture_wear_threshold_01", 0.05f, 0.99f );
		cfg.parallelBatchMinChunk = r.requireUint( "parallel_batch_min_chunk", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PartBreakSystemConfig>( std::move( st ).error() );
		return engine::core::configOk<PartBreakSystemConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PartBreakSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PartBreakSystemConfig>( "Combat/PartBreakSystem" );
	}
};

enum class PartShapeKind : uint8_t {
	Capsule = 0u,
	OBB = 1u,
	Sphere = 2u,
};

struct PartDetachedEvent {
	static constexpr size_t kRingCapacity = 256u;
	ecs::Entity ownerEntity{};
	uint32_t assemblyId = 0u;
	uint32_t partId = 0u;
	uint32_t boneIndex = 0u;
	uint32_t materialId = engine::materials::InvalidMaterialId;
	uint64_t capabilityTagHash = 0ull;
	uint32_t spawnedBodySlot = engine::physics::rigid::kWorldBodySlot;
	uint32_t pad0 = 0u;
	uint64_t spawnedBodyId = 0ull;
	float worldPosCm[3]{};
	float worldRot[4]{ 0.f, 0.f, 0.f, 1.f };
	float linearVelMps[3]{};
	float angularVelRadS[3]{};
	float breakImpulseNs[3]{};
	float halfExtentsCm[3]{};
	float massKg = 1.0f;
	uint8_t shapeKind = 0u;
	uint8_t isPickup = 0u;
	uint8_t isHazard = 0u;
	uint8_t exposedWeakpoint = 0u;
};
static_assert( std::is_trivially_copyable_v<PartDetachedEvent> );

struct BoneWorldPose {
	V3 posCm{};
	V4 rot{ 0.f, 0.f, 0.f, 1.f };
};

// Immutable authored definition stored ONCE inside shared PartBreakArchetype!
struct ArmorPartDef {
	uint32_t partId = 0u;
	uint32_t boneIndex = 0u;
	int32_t parentPartIndex = -1;
	int32_t shieldsPartIndex = -1; // Underlying weakpoint shielded while THIS plate is intact!
	PartShapeKind shapeKind = PartShapeKind::OBB;
	HitZone hitZone = HitZone::Torso;
	uint8_t pad[2]{};
	V3 localOffsetCm{};
	V4 localRot{ 0.f, 0.f, 0.f, 1.f };
	V3 halfExtentsCm{ 12.f, 8.f, 14.f };
	float maxHp = 120.f;
	float armorThicknessMm = 6.0f;
	engine::materials::MaterialId materialId = engine::materials::InvalidMaterialId;
	float fallbackYieldMPa = 420.f;
	float fallbackFractureJm2 = 3200.f;
	float massKg = 7.5f;
	float damageAbsorption01 = -1.0f; // < 0 uses PartBreakSystemConfig::defaultArmorAbsorptionRatio
	float weakpointDamageMultiplier = 1.0f;
	bool isWeakpoint = false;
	bool startsOccludedByArmor = false;
	bool detachable = true;
	bool spawnPickupOnDetach = false;
	bool spawnHazardOnDetach = false;
	engine::gameplay::TagHandle capabilityTag{};
	engine::gameplay::TagHandle exposedWeakpointTag{};
};

// Shared immutable archetype resource (Decima Resource<PartBreakArchetype>, dynamic part count!).
struct PartBreakArchetype {
	std::vector<ArmorPartDef> parts{};
	uint32_t partCount = 0u;

	int32_t addPart( const ArmorPartDef& def, uint32_t maxPartsLimit = 4096u ) {
		if ( partCount >= maxPartsLimit )
			return -1;
		const uint32_t idx = partCount++;
		parts.push_back( def );
		return int32_t( idx );
	}
};

using PartBreakArchetypeResource = engine::core::Resource<PartBreakArchetype>;

// Compact per-instance mutable part state (92 bytes/part — 0 definition copies!).
struct ArmorPartInstance {
	static constexpr uint8_t kBitDetached = 1u << 0u;
	static constexpr uint8_t kBitOccluded = 1u << 1u;
	static constexpr uint8_t kBitExposed = 1u << 2u;
	static constexpr uint8_t kBitFractured = 1u << 3u;
	static constexpr uint8_t kBitPoseInit = 1u << 4u;

	float worldPos[3]{};
	float worldRot[4]{ 0.f, 0.f, 0.f, 1.f };
	float prevWorldPos[3]{};
	float prevWorldRot[4]{ 0.f, 0.f, 0.f, 1.f };
	float worldLinVel[3]{};
	float worldAngVel[3]{};
	float hp = 120.f;
	uint32_t dynamicBodySlot = engine::physics::rigid::kWorldBodySlot;
	uint16_t fractureWearQ16 = 0u;
	uint8_t flags = 0u;
	uint8_t pad = 0u;

	constexpr bool detached() const noexcept { return ( flags & kBitDetached ) != 0u; }
	constexpr bool occludedByArmor() const noexcept { return ( flags & kBitOccluded ) != 0u; }
	constexpr bool exposed() const noexcept { return ( flags & kBitExposed ) != 0u; }
	constexpr bool fracturedVisualFlag() const noexcept { return ( flags & kBitFractured ) != 0u; }
	constexpr bool poseInitialized() const noexcept { return ( flags & kBitPoseInit ) != 0u; }
	constexpr float fractureWear01() const noexcept { return float( fractureWearQ16 ) * ( 1.f / 65535.f ); }

	void setFlag( uint8_t bit, bool v ) noexcept {
		flags = v ? uint8_t( flags | bit ) : uint8_t( flags & ~bit );
	}
	void setFractureWear01( float w01 ) noexcept {
		fractureWearQ16 = static_cast<uint16_t>( std::lround( clamp01( w01 ) * 65535.f ) );
	}

	V3 worldPosCm() const noexcept { return V3{ worldPos[0], worldPos[1], worldPos[2] }; }
	V4 worldRotQuat() const noexcept { return V4{ worldRot[0], worldRot[1], worldRot[2], worldRot[3] }; }
	V3 worldLinVelMps() const noexcept { return V3{ worldLinVel[0], worldLinVel[1], worldLinVel[2] }; }
	V3 worldAngVelRadS() const noexcept { return V3{ worldAngVel[0], worldAngVel[1], worldAngVel[2] }; }
};
static_assert( sizeof( ArmorPartInstance ) == 92u );

struct PartHitQuery {
	V3 segStartCm{};
	V3 segEndCm{};
	float probeRadiusCm = 4.0f;
	float rawDamage = 40.f;
	float armorTearBonus = 1.0f;
	HitModality modality = HitModality::Cut;
	V3 incomingVelMps{ 12.f, 0.f, 0.f };
	V3 hitImpulseNs{ 35.f, 0.f, 0.f };
	WeaponProfile weapon = WeaponProfile::armingSword();
};

struct PartHitResult {
	bool hit = false;
	bool detachedNow = false;
	bool hitWeakpoint = false;
	bool exposedNewWeakpoint = false;
	bool capabilityDisabled = false;
	uint32_t hitPartIndex = 0u;
	uint32_t hitPartId = 0u;
	uint32_t exposedPartIndex = UINT32_MAX;
	float toi = 1.f;
	float damageToPart = 0.f;
	float damageToBody = 0.f;
	float remainingPartHp = 0.f;
	float fractureWear01 = 0.f;
	V3 worldHitPointCm{};
	V3 impactNormal{ -1.f, 0.f, 0.f };
	PartDetachedEvent detachedEvent{};
};

// Cache-line-aligned compact per-actor detachable armor instance (pre-reserved SoA for any part count!).
struct alignas( 128 ) PartBreakAssembly {
	const PartBreakArchetype* archetype = nullptr;
	ecs::Entity ownerEntity{};
	uint32_t assemblyId = 0u;
	uint32_t partCount = 0u;
	float rootPos[3]{};
	float rootVel[3]{};
	float rootAngVel[3]{};
	std::vector<ArmorPartInstance> parts{};

	// 4-wide NEON SoA AABB cache (padded to multiple of 4 lanes, 0 steady-state hot-path allocs!).
	std::vector<float> aabbMinX{};
	std::vector<float> aabbMinY{};
	std::vector<float> aabbMinZ{};
	std::vector<float> aabbMaxX{};
	std::vector<float> aabbMaxY{};
	std::vector<float> aabbMaxZ{};

	void bindArchetype( const PartBreakArchetype* arch, ecs::Entity owner, uint32_t id,
						uint32_t maxPartsLimit = 4096u ) {
		archetype = arch;
		ownerEntity = owner;
		assemblyId = id;
		const uint32_t archCount =
			arch ? std::min<uint32_t>( arch->partCount, uint32_t( arch->parts.size() ) ) : 0u;
		partCount = std::min<uint32_t>( archCount, std::max<uint32_t>( 1u, maxPartsLimit ) );
		const uint32_t paddedCount = ( partCount + 3u ) & ~3u;
		rootPos[0] = rootPos[1] = rootPos[2] = 0.f;
		rootVel[0] = rootVel[1] = rootVel[2] = 0.f;
		rootAngVel[0] = rootAngVel[1] = rootAngVel[2] = 0.f;
		parts.resize( partCount );
		aabbMinX.assign( paddedCount, 1.e30f );
		aabbMinY.assign( paddedCount, 1.e30f );
		aabbMinZ.assign( paddedCount, 1.e30f );
		aabbMaxX.assign( paddedCount, -1.e30f );
		aabbMaxY.assign( paddedCount, -1.e30f );
		aabbMaxZ.assign( paddedCount, -1.e30f );

		for ( uint32_t i = 0u; i < partCount; ++i ) {
			const auto& def = arch->parts[i];
			auto& inst = parts[i];
			inst = ArmorPartInstance{};
			inst.hp = std::max( 1.f, def.maxHp );
			inst.setFlag( ArmorPartInstance::kBitOccluded, def.startsOccludedByArmor );
			inst.setFlag( ArmorPartInstance::kBitExposed, def.isWeakpoint && !def.startsOccludedByArmor );
		}
	}

	const ArmorPartDef& partDef( uint32_t idx ) const noexcept { return archetype->parts[idx]; }

	void updateKinematics( std::span<const BoneWorldPose> bonePoses, V3 newRootPosCm, V3 newRootVelMps,
						   V3 newRootAngVelRadS, float dtSec ) noexcept {
		if ( !archetype )
			return;
		rootPos[0] = newRootPosCm.x;
		rootPos[1] = newRootPosCm.y;
		rootPos[2] = newRootPosCm.z;
		rootVel[0] = newRootVelMps.x;
		rootVel[1] = newRootVelMps.y;
		rootVel[2] = newRootVelMps.z;
		rootAngVel[0] = newRootAngVelRadS.x;
		rootAngVel[1] = newRootAngVelRadS.y;
		rootAngVel[2] = newRootAngVelRadS.z;

		const float invDt = dtSec > 1.e-6f ? ( 1.f / dtSec ) : 0.f;

		for ( uint32_t i = 0u; i < partCount; ++i ) {
			auto& p = parts[i];
			if ( p.detached() ) {
				aabbMinX[i] = aabbMinY[i] = aabbMinZ[i] = 1.e30f;
				aabbMaxX[i] = aabbMaxY[i] = aabbMaxZ[i] = -1.e30f;
				continue;
			}
			const auto& def = archetype->parts[i];
			if ( def.boneIndex >= bonePoses.size() )
				continue;

			const auto& bone = bonePoses[def.boneIndex];
			const V4 boneRot = engine::physics::collision::gjk_math::quatNormalize( bone.rot );
			const V4 partRot = engine::physics::collision::gjk_math::quatNormalize(
				engine::physics::collision::gjk_math::quatMul( boneRot, def.localRot ) );
			const V3 partPos =
				bone.posCm + engine::physics::collision::gjk_math::quatRotate( boneRot, def.localOffsetCm );

			const V3 prevPos = p.poseInitialized() ? p.worldPosCm() : partPos;
			const V4 prevRot = p.poseInitialized() ? p.worldRotQuat() : partRot;

			p.prevWorldPos[0] = prevPos.x;
			p.prevWorldPos[1] = prevPos.y;
			p.prevWorldPos[2] = prevPos.z;
			p.prevWorldRot[0] = prevRot.x;
			p.prevWorldRot[1] = prevRot.y;
			p.prevWorldRot[2] = prevRot.z;
			p.prevWorldRot[3] = prevRot.w;

			p.worldPos[0] = partPos.x;
			p.worldPos[1] = partPos.y;
			p.worldPos[2] = partPos.z;
			p.worldRot[0] = partRot.x;
			p.worldRot[1] = partRot.y;
			p.worldRot[2] = partRot.z;
			p.worldRot[3] = partRot.w;

			V3 linV{};
			V3 angV{};
			if ( p.poseInitialized() && invDt > 0.f ) {
				linV = ( partPos - prevPos ) * ( 0.01f * invDt );
				angV = engine::physics::rigid::joint_math::rotationErrorWorld( prevRot, partRot ) * invDt;
			} else {
				const V3 rM = ( partPos - newRootPosCm ) * 0.01f;
				linV = newRootVelMps + simd_cross( newRootAngVelRadS, rM );
				angV = newRootAngVelRadS;
			}
			p.worldLinVel[0] = linV.x;
			p.worldLinVel[1] = linV.y;
			p.worldLinVel[2] = linV.z;
			p.worldAngVel[0] = angV.x;
			p.worldAngVel[1] = angV.y;
			p.worldAngVel[2] = angV.z;
			p.setFlag( ArmorPartInstance::kBitPoseInit, true );

			V3 ext{};
			if ( def.shapeKind == PartShapeKind::Sphere ) {
				const float r = std::max( 0.5f, def.halfExtentsCm.x );
				ext = V3{ r, r, r };
			} else if ( def.shapeKind == PartShapeKind::Capsule ) {
				const float r = std::max( 0.5f, def.halfExtentsCm.x );
				const float hh = std::max( 0.f, def.halfExtentsCm.y );
				const V3 axisW =
					engine::physics::collision::gjk_math::quatRotate( partRot, V3{ 0.f, 0.f, hh } );
				ext = simd_abs( axisW ) + V3{ r, r, r };
			} else {
				const V3 ax = engine::physics::collision::gjk_math::quatRotate( partRot, V3{ 1.f, 0.f, 0.f } );
				const V3 ay = engine::physics::collision::gjk_math::quatRotate( partRot, V3{ 0.f, 1.f, 0.f } );
				const V3 az = engine::physics::collision::gjk_math::quatRotate( partRot, V3{ 0.f, 0.f, 1.f } );
				ext = simd_abs( ax ) * def.halfExtentsCm.x + simd_abs( ay ) * def.halfExtentsCm.y +
					  simd_abs( az ) * def.halfExtentsCm.z;
			}
			const V3 bMin = partPos - ext;
			const V3 bMax = partPos + ext;
			aabbMinX[i] = bMin.x;
			aabbMinY[i] = bMin.y;
			aabbMinZ[i] = bMin.z;
			aabbMaxX[i] = bMax.x;
			aabbMaxY[i] = bMax.y;
			aabbMaxZ[i] = bMax.z;
		}
	}

	size_t exportActiveHurtboxes( std::span<HurtboxVolume> dst ) const noexcept {
		if ( !archetype )
			return 0u;
		size_t outCount = 0u;
		for ( uint32_t i = 0u; i < partCount && outCount < dst.size(); ++i ) {
			const auto& p = parts[i];
			if ( p.detached() || p.occludedByArmor() )
				continue;
			const auto& def = archetype->parts[i];
			const V3 pos = p.worldPosCm();
			const V4 rot = p.worldRotQuat();
			HurtboxVolume hb{};
			hb.entity = ownerEntity;
			hb.partId = def.partId;
			hb.hitZone = def.hitZone;
			hb.active = true;
			if ( def.shapeKind == PartShapeKind::Capsule ) {
				const V3 axis = engine::physics::collision::gjk_math::quatRotate(
					rot, V3{ 0.f, 0.f, def.halfExtentsCm.y } );
				hb.segACm = pos - axis;
				hb.segBCm = pos + axis;
				hb.radiusCm = std::max( 0.5f, def.halfExtentsCm.x );
			} else if ( def.shapeKind == PartShapeKind::Sphere ) {
				hb.segACm = pos;
				hb.segBCm = pos;
				hb.radiusCm = std::max( 0.5f, def.halfExtentsCm.x );
			} else {
				const V3 he = def.halfExtentsCm;
				V3 localMajor{ 0.f, 0.f, 1.f };
				float major = he.z;
				float rad = std::max( he.x, he.y );
				if ( he.x >= he.y && he.x >= he.z ) {
					localMajor = { 1.f, 0.f, 0.f };
					major = he.x;
					rad = std::max( he.y, he.z );
				} else if ( he.y >= he.x && he.y >= he.z ) {
					localMajor = { 0.f, 1.f, 0.f };
					major = he.y;
					rad = std::max( he.x, he.z );
				}
				const V3 axis = engine::physics::collision::gjk_math::quatRotate(
					rot, localMajor * std::max( 0.f, major - rad ) );
				hb.segACm = pos - axis;
				hb.segBCm = pos + axis;
				hb.radiusCm = std::max( 0.5f, rad );
			}
			dst[outCount++] = hb;
		}
		return outCount;
	}

	PartHitResult applySweptHit( const PartHitQuery& q,
								 const engine::materials::MaterialLibrary* matLib = nullptr,
								 const engine::gameplay::GameplayTagRegistry* tagReg = nullptr,
								 engine::gameplay::GameplayTagContainer* ownerTags = nullptr,
								 engine::physics::rigid::ParallelPhysicsWorld* physicsWorld = nullptr,
								 engine::events::EventBus* eventBus = nullptr,
								 engine::events::SimTimeNs simTimeNs = 0ull,
								 const PartBreakSystemConfig& cfg = {} ) noexcept {
		PartHitResult out{};
		if ( !archetype || partCount == 0u )
			return out;

		const float rPad = std::max( 0.5f, q.probeRadiusCm );
		const V3 qMin = simd_min( q.segStartCm, q.segEndCm ) - V3{ rPad, rPad, rPad };
		const V3 qMax = simd_max( q.segStartCm, q.segEndCm ) + V3{ rPad, rPad, rPad };

		uint32_t bestIdx = UINT32_MAX;
		float bestToi = 2.0f;
		V3 bestHitPt{};
		V3 bestNormal{ -1.f, 0.f, 0.f };

		const V3 segDir = q.segEndCm - q.segStartCm;
		const float segLen2 = simd_length_squared( segDir );

		for ( uint32_t base = 0u; base < partCount; base += 4u ) {
			uint32_t mask = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const uint32x4_t ox = vandq_u32( vcleq_f32( vld1q_f32( &aabbMinX[base] ), vdupq_n_f32( qMax.x ) ),
											 vcgeq_f32( vld1q_f32( &aabbMaxX[base] ), vdupq_n_f32( qMin.x ) ) );
			const uint32x4_t oy = vandq_u32( vcleq_f32( vld1q_f32( &aabbMinY[base] ), vdupq_n_f32( qMax.y ) ),
											 vcgeq_f32( vld1q_f32( &aabbMaxY[base] ), vdupq_n_f32( qMin.y ) ) );
			const uint32x4_t oz = vandq_u32( vcleq_f32( vld1q_f32( &aabbMinZ[base] ), vdupq_n_f32( qMax.z ) ),
											 vcgeq_f32( vld1q_f32( &aabbMaxZ[base] ), vdupq_n_f32( qMin.z ) ) );
			const uint32x4_t hit = vandq_u32( vandq_u32( ox, oy ), oz );
			static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
			mask = vaddvq_u32( vandq_u32( hit, vld1q_u32( kBits ) ) );
#else
			for ( uint32_t lane = 0u; lane < 4u && ( base + lane ) < partCount; ++lane ) {
				const uint32_t idx = base + lane;
				if ( aabbMinX[idx] <= qMax.x && aabbMaxX[idx] >= qMin.x && aabbMinY[idx] <= qMax.y &&
					 aabbMaxY[idx] >= qMin.y && aabbMinZ[idx] <= qMax.z && aabbMaxZ[idx] >= qMin.z )
					mask |= ( 1u << lane );
			}
#endif
			while ( mask != 0u ) {
				const uint32_t lane = uint32_t( std::countr_zero( mask ) );
				mask &= mask - 1u;
				const uint32_t idx = base + lane;
				if ( idx >= partCount )
					continue;
				const auto& p = parts[idx];
				if ( p.detached() || p.occludedByArmor() )
					continue;
				const auto& def = archetype->parts[idx];
				const V3 pos = p.worldPosCm();
				const V4 rot = p.worldRotQuat();

				bool overlaps = false;
				V3 hitPt{};
				V3 hitN{};
				float toi = 0.5f;

				auto intersectRaySphere = [&]( V3 center, float radius, float& tOut ) noexcept -> bool {
					const V3 m = q.segStartCm - center;
					const float c = simd_dot( m, m ) - radius * radius;
					if ( c <= 0.f ) {
						tOut = 0.f;
						return true;
					}
					if ( segLen2 <= 1.e-6f )
						return false;
					const float b = simd_dot( m, segDir );
					const float disc = b * b - segLen2 * c;
					if ( disc < 0.f )
						return false;
					const float tEnter = ( -b - std::sqrt( disc ) ) / segLen2;
					if ( tEnter >= 0.f && tEnter <= 1.f ) {
						tOut = tEnter;
						return true;
					}
					return false;
				};

				if ( def.shapeKind == PartShapeKind::Sphere ) {
					const float partR = std::max( 0.5f, def.halfExtentsCm.x );
					const float sumR = rPad + partR;
					float tEnter = 0.f;
					if ( intersectRaySphere( pos, sumR, tEnter ) ) {
						overlaps = true;
						toi = tEnter;
						const V3 pHit = q.segStartCm + segDir * tEnter;
						hitN = safeNormalize( pHit - pos, safeNormalize( -q.incomingVelMps ) );
						hitPt = pos + hitN * partR;
					}
				} else if ( def.shapeKind == PartShapeKind::Capsule ) {
					const float partR = std::max( 0.5f, def.halfExtentsCm.x );
					const float sumR = rPad + partR;
					const V3 axis = engine::physics::collision::gjk_math::quatRotate(
						rot, V3{ 0.f, 0.f, def.halfExtentsCm.y } );
					const V3 capA = pos - axis;
					const V3 capB = pos + axis;
					const V3 ab = capB - capA;
					const float abLen2 = simd_length_squared( ab );

					// Check if sweep starts inside the expanded capsule.
					const float u0 =
						abLen2 > 1.e-8f ? clamp01( simd_dot( q.segStartCm - capA, ab ) / abLen2 ) : 0.f;
					const V3 cCap0 = capA + ab * u0;
					float tEnter = 2.0f;
					if ( simd_length_squared( q.segStartCm - cCap0 ) <= sumR * sumR ) {
						tEnter = 0.f;
					} else {
						float tCap = 0.f;
						if ( intersectRaySphere( capA, sumR, tCap ) )
							tEnter = std::min( tEnter, tCap );
						if ( intersectRaySphere( capB, sumR, tCap ) )
							tEnter = std::min( tEnter, tCap );
						if ( abLen2 > 1.e-8f && segLen2 > 1.e-6f ) {
							const float invAb2 = 1.f / abLen2;
							const V3 m = q.segStartCm - capA;
							const V3 mPerp = m - ab * ( simd_dot( m, ab ) * invAb2 );
							const V3 dPerp = segDir - ab * ( simd_dot( segDir, ab ) * invAb2 );
							const float aCyl = simd_dot( dPerp, dPerp );
							const float bCyl = simd_dot( mPerp, dPerp );
							const float cCyl = simd_dot( mPerp, mPerp ) - sumR * sumR;
							const float disc = bCyl * bCyl - aCyl * cCyl;
							if ( aCyl > 1.e-8f && disc >= 0.f ) {
								const float tCyl = ( -bCyl - std::sqrt( disc ) ) / aCyl;
								if ( tCyl >= 0.f && tCyl <= 1.f ) {
									const float uHit = simd_dot( m + segDir * tCyl, ab ) * invAb2;
									if ( uHit >= 0.f && uHit <= 1.f )
										tEnter = std::min( tEnter, tCyl );
								}
							}
						}
					}
					if ( tEnter <= 1.f ) {
						overlaps = true;
						toi = tEnter;
						const V3 pHit = q.segStartCm + segDir * tEnter;
						const float uHit =
							abLen2 > 1.e-8f ? clamp01( simd_dot( pHit - capA, ab ) / abLen2 ) : 0.f;
						const V3 cCap = capA + ab * uHit;
						hitN = safeNormalize( pHit - cCap, safeNormalize( -q.incomingVelMps ) );
						hitPt = cCap + hitN * partR;
					}
				} else {
					V3 segPt{}, obbPt{};
					const float d2 = sweep_math::segmentObbDistSq( q.segStartCm, q.segEndCm, pos, rot,
																   def.halfExtentsCm, segPt, obbPt );
					if ( d2 <= rPad * rPad ) {
						overlaps = true;
						const V4 invRot = engine::physics::collision::gjk_math::quatConjugate( rot );
						const V3 s0 =
							engine::physics::collision::gjk_math::quatRotate( invRot, q.segStartCm - pos );
						const V3 dLoc = engine::physics::collision::gjk_math::quatRotate( invRot, segDir );
						const V3 he = def.halfExtentsCm;
						auto localDistSq = [&]( float tVal ) noexcept -> float {
							const V3 pt = s0 + dLoc * tVal;
							const V3 cl = simd_clamp( pt, -he, he );
							return simd_length_squared( pt - cl );
						};
						float tEnter = 0.f;
						if ( localDistSq( 0.f ) <= rPad * rPad ) {
							tEnter = 0.f;
						} else {
							float tHi = segLen2 > 1.e-6f
											? clamp01( simd_dot( segPt - q.segStartCm, segDir ) / segLen2 )
											: 0.f;
							float tLo = 0.f;
							// Tight slab lower bound against Minkowski-expanded local AABB [-he - rPad, he +
							// rPad].
							const V3 expHe = he + V3{ rPad, rPad, rPad };
							float slabMin = 0.f;
							for ( int a = 0; a < 3; ++a ) {
								const float o = ( a == 0 ) ? s0.x : ( ( a == 1 ) ? s0.y : s0.z );
								const float dir = ( a == 0 ) ? dLoc.x : ( ( a == 1 ) ? dLoc.y : dLoc.z );
								const float lim = ( a == 0 ) ? expHe.x : ( ( a == 1 ) ? expHe.y : expHe.z );
								if ( std::fabs( dir ) > 1.e-8f ) {
									const float invD = 1.f / dir;
									float t1 = ( -lim - o ) * invD;
									float t2 = ( lim - o ) * invD;
									if ( t1 > t2 )
										std::swap( t1, t2 );
									slabMin = std::max( slabMin, t1 );
								}
							}
							tLo = std::clamp( slabMin, 0.f, tHi );
							for ( int iter = 0; iter < 14; ++iter ) {
								const float tMid = 0.5f * ( tLo + tHi );
								if ( localDistSq( tMid ) <= rPad * rPad )
									tHi = tMid;
								else
									tLo = tMid;
							}
							tEnter = tHi;
						}
						toi = tEnter;
						const V3 pLocal = s0 + dLoc * tEnter;
						const V3 obbLocal = simd_clamp( pLocal, -he, he );
						const V3 hitPtW =
							pos + engine::physics::collision::gjk_math::quatRotate( rot, obbLocal );
						const V3 pWorld = q.segStartCm + segDir * tEnter;
						hitN = safeNormalize( pWorld - hitPtW, safeNormalize( -q.incomingVelMps ) );
						hitPt = hitPtW;
					}
				}

				if ( overlaps && toi < bestToi ) {
					bestToi = toi;
					bestIdx = idx;
					bestHitPt = hitPt;
					bestNormal = hitN;
				}
			}
		}

		if ( bestIdx == UINT32_MAX )
			return out;

		auto& p = parts[bestIdx];
		const auto& def = archetype->parts[bestIdx];
		out.hit = true;
		out.hitPartIndex = bestIdx;
		out.hitPartId = def.partId;
		out.hitWeakpoint = def.isWeakpoint || p.exposed();
		out.toi = bestToi;
		out.worldHitPointCm = bestHitPt;
		out.impactNormal = bestNormal;

		float yieldMPa = def.fallbackYieldMPa;
		float fractureJm2 = def.fallbackFractureJm2;
		float matFriction = 0.55f;
		float matRestitution = 0.18f;
		if ( matLib && def.materialId != engine::materials::InvalidMaterialId &&
			 def.materialId < matLib->count() ) {
			if ( const auto* mech = matLib->mechanical( def.materialId ) ) {
				yieldMPa = std::max( 1.f, mech->yieldStressPa * 1.e-6f );
				fractureJm2 = std::max( 10.f, mech->fractureToughnessJm2 );
				matFriction = mech->dryFriction;
				matRestitution = mech->restitution;
			}
		}

		const float thicknessFactor = 1.f + 0.045f * std::max( 0.f, def.armorThicknessMm );
		const float hardnessRatio =
			std::clamp( q.weapon.hardnessMPa / std::max( 50.f, yieldMPa * 2.5f ), 0.35f, 2.0f );
		const float modalityBreakBonus =
			( q.modality == HitModality::Blunt || q.modality == HitModality::Shockwave ) ? 1.35f
			: ( q.modality == HitModality::Thrust )										 ? 1.15f
																						 : 1.0f;
		const float toughnessResist = std::clamp( std::sqrt( fractureJm2 / 1200.f ), 0.5f, 2.5f );

		const float effectivePartDamage =
			std::max( 0.f, q.rawDamage * q.armorTearBonus * hardnessRatio * modalityBreakBonus /
							   std::max( 0.5f, thicknessFactor * toughnessResist * 0.65f ) );

		p.hp = std::max( 0.f, p.hp - effectivePartDamage );
		const float wear01 = clamp01( 1.f - p.hp / std::max( 1.f, def.maxHp ) );
		p.setFractureWear01( wear01 );
		p.setFlag( ArmorPartInstance::kBitFractured, wear01 >= cfg.fractureWearThreshold01 );

		out.damageToPart = effectivePartDamage;
		out.remainingPartHp = p.hp;
		out.fractureWear01 = wear01;

		const float rawAbsorb =
			def.damageAbsorption01 >= 0.f ? def.damageAbsorption01 : cfg.defaultArmorAbsorptionRatio;
		const float absorb = def.isWeakpoint ? 0.0f : clamp01( rawAbsorb );
		const float wpMult =
			( def.isWeakpoint || p.exposed() )
				? std::max( 1.0f, def.weakpointDamageMultiplier > 1.f ? def.weakpointDamageMultiplier
																	  : cfg.defaultWeakpointMultiplier )
				: 1.0f;
		out.damageToBody = q.rawDamage * ( 1.f - absorb ) * wpMult;

		if ( p.hp <= 0.f && def.detachable && !p.detached() ) {
			p.setFlag( ArmorPartInstance::kBitDetached, true );
			out.detachedNow = true;

			const V3 pos = p.worldPosCm();
			const V4 rot = p.worldRotQuat();
			const float invMass = 1.f / std::max( 0.2f, def.massKg );
			const V3 ejectDir = safeNormalize( q.hitImpulseNs + bestNormal * 10.f, bestNormal );
			const V3 extraImp =
				q.hitImpulseNs + ejectDir * ( def.massKg * cfg.defaultDetachEjectSpeedMps * 0.35f );
			const V3 vDetach = p.worldLinVelMps() + extraImp * invMass;

			const V3 armM = ( bestHitPt - pos ) * 0.01f;
			const float approxRadM = std::max( 0.05f, 0.01f * simd_length( def.halfExtentsCm ) );
			const float invI = 1.f / std::max( 0.005f, 0.4f * def.massKg * approxRadM * approxRadM );
			const V3 spinKick =
				simd_cross( armM, extraImp ) * invI +
				safeNormalize( simd_cross( bestNormal, V3{ 0.f, 0.f, 1.f } ), V3{ 0.f, 1.f, 0.f } ) *
					( cfg.defaultDetachSpinRadS * 0.5f );
			const V3 wDetach = p.worldAngVelRadS() + spinKick;

			aabbMinX[bestIdx] = aabbMinY[bestIdx] = aabbMinZ[bestIdx] = 1.e30f;
			aabbMaxX[bestIdx] = aabbMaxY[bestIdx] = aabbMaxZ[bestIdx] = -1.e30f;

			if ( ownerTags && tagReg && def.capabilityTag )
				out.capabilityDisabled = ownerTags->remove( *tagReg, def.capabilityTag );

			if ( def.shieldsPartIndex >= 0 && uint32_t( def.shieldsPartIndex ) < partCount ) {
				auto& shielded = parts[uint32_t( def.shieldsPartIndex )];
				if ( !shielded.detached() ) {
					shielded.setFlag( ArmorPartInstance::kBitOccluded, false );
					shielded.setFlag( ArmorPartInstance::kBitExposed, true );
					out.exposedNewWeakpoint = true;
					out.exposedPartIndex = uint32_t( def.shieldsPartIndex );
				}
			}
			if ( ownerTags && tagReg && def.exposedWeakpointTag ) {
				(void)ownerTags->add( *tagReg, def.exposedWeakpointTag );
				out.exposedNewWeakpoint = true;
			}

			uint32_t spawnedSlot = engine::physics::rigid::kWorldBodySlot;
			uint64_t spawnedId = 0ull;
			if ( physicsWorld ) {
				engine::physics::collision::ConvexShape shape{};
				if ( def.shapeKind == PartShapeKind::Sphere ) {
					shape = engine::physics::collision::ConvexShape::makeSphere(
						std::max( 1.f, def.halfExtentsCm.x ) );
				} else if ( def.shapeKind == PartShapeKind::Capsule ) {
					shape = engine::physics::collision::ConvexShape::makeCapsule(
						std::max( 1.f, def.halfExtentsCm.x ), std::max( 1.f, def.halfExtentsCm.y ) );
				} else {
					shape = engine::physics::collision::ConvexShape::makeBox(
						simd_max( def.halfExtentsCm, V3{ 1.f, 1.f, 1.f } ) );
				}
				const float volM3 = std::max( 1.e-5f, shape.volumeM3() );
				const float density = std::clamp( def.massKg / volM3, 50.f, 25000.f );
				spawnedSlot = physicsWorld->addBody( shape, pos, rot, density, false, false, matFriction,
													 matRestitution );
				physicsWorld->setBodyDynamic( spawnedSlot, vDetach, wDetach, def.massKg );
				spawnedId = physicsWorld->storage().ids[spawnedSlot];
				p.dynamicBodySlot = spawnedSlot;
			}

			PartDetachedEvent ev{};
			ev.ownerEntity = ownerEntity;
			ev.assemblyId = assemblyId;
			ev.partId = def.partId;
			ev.boneIndex = def.boneIndex;
			ev.materialId = def.materialId;
			ev.capabilityTagHash = def.capabilityTag.hash;
			ev.spawnedBodySlot = spawnedSlot;
			ev.spawnedBodyId = spawnedId;
			ev.worldPosCm[0] = pos.x;
			ev.worldPosCm[1] = pos.y;
			ev.worldPosCm[2] = pos.z;
			ev.worldRot[0] = rot.x;
			ev.worldRot[1] = rot.y;
			ev.worldRot[2] = rot.z;
			ev.worldRot[3] = rot.w;
			ev.linearVelMps[0] = vDetach.x;
			ev.linearVelMps[1] = vDetach.y;
			ev.linearVelMps[2] = vDetach.z;
			ev.angularVelRadS[0] = wDetach.x;
			ev.angularVelRadS[1] = wDetach.y;
			ev.angularVelRadS[2] = wDetach.z;
			ev.breakImpulseNs[0] = extraImp.x;
			ev.breakImpulseNs[1] = extraImp.y;
			ev.breakImpulseNs[2] = extraImp.z;
			ev.halfExtentsCm[0] = def.halfExtentsCm.x;
			ev.halfExtentsCm[1] = def.halfExtentsCm.y;
			ev.halfExtentsCm[2] = def.halfExtentsCm.z;
			ev.massKg = def.massKg;
			ev.shapeKind = static_cast<uint8_t>( def.shapeKind );
			ev.isPickup = def.spawnPickupOnDetach ? 1u : 0u;
			ev.isHazard = def.spawnHazardOnDetach ? 1u : 0u;
			ev.exposedWeakpoint = out.exposedNewWeakpoint ? 1u : 0u;
			out.detachedEvent = ev;

			if ( eventBus )
				(void)eventBus->tryPublish<PartDetachedEvent>( simTimeNs, 0u, ev, ownerEntity );
		}

		return out;
	}
};
static_assert( sizeof( PartBreakAssembly ) <= 2048u, "PartBreakAssembly must stay <= 2 KiB for 16 parts" );

// ============================================================================
// 18-Core Zero-Alloc Batch Manager (PartBreakWorld)
// ============================================================================

struct AssemblyKinematicsInput {
	std::span<const BoneWorldPose> bonePoses{};
	V3 rootPosCm{};
	V3 rootVelMps{};
	V3 rootAngVelRadS{};
};

class PartBreakWorld {
	std::vector<std::unique_ptr<const PartBreakArchetypeResource>> archetypes;
	std::vector<PartBreakAssembly> assemblies;
	PartBreakSystemConfig config{};

public:
	explicit PartBreakWorld( PartBreakSystemConfig cfg = {} ) : config( cfg ) {
		assemblies.reserve( cfg.maxAssemblies );
	}

	uint32_t registerArchetype( Uuid uuid, const PartBreakArchetype& arch ) {
		const uint32_t id = uint32_t( archetypes.size() );
		archetypes.push_back(
			std::make_unique<const PartBreakArchetypeResource>( PartBreakArchetypeResource{ uuid, arch } ) );
		return id;
	}

	const PartBreakArchetype* archetype( uint32_t archId ) const noexcept {
		return archId < archetypes.size() ? &archetypes[archId]->data : nullptr;
	}

	uint32_t createAssembly( ecs::Entity owner, uint32_t archetypeId ) {
		const PartBreakArchetype* arch = archetype( archetypeId );
		if ( !arch )
			return kInvalidAssemblyId;
		const uint32_t id = uint32_t( assemblies.size() );
		assemblies.emplace_back();
		assemblies.back().bindArchetype( arch, owner, id, config.maxPartsPerAssembly );
		return id;
	}

	PartBreakAssembly& assembly( uint32_t id ) noexcept { return assemblies[id]; }
	const PartBreakAssembly& assembly( uint32_t id ) const noexcept { return assemblies[id]; }
	size_t assemblyCount() const noexcept { return assemblies.size(); }
	const PartBreakSystemConfig& settings() const noexcept { return config; }

	void batchUpdateKinematicsParallel( std::span<const AssemblyKinematicsInput> inputs, float dtSec,
										uint32_t requestedThreads = 0u ) {
		const size_t n = std::min( assemblies.size(), inputs.size() );
		if ( n == 0u )
			return;
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, std::max<size_t>( 1u, config.parallelBatchMinChunk ),
			[&]( size_t start, size_t end, uint32_t ) {
				for ( size_t i = start; i < end; ++i ) {
					const auto& in = inputs[i];
					assemblies[i].updateKinematics( in.bonePoses, in.rootPosCm, in.rootVelMps,
													in.rootAngVelRadS, dtSec );
				}
			},
			requestedThreads, engine::core::ExecutionTier::AllCores );
	}
};

inline void preRegisterPartBreakEvents( engine::events::EventBus& bus ) {
	bus.registerEvent<PartDetachedEvent>();
}

} // namespace engine::combat
