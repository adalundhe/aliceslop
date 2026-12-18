#pragma once

#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace orra::combat {

struct SyncedClashAlignment {
	::engine::animation::Transform defenderRoot{};
	::engine::animation::Transform attackerRoot{};
	::engine::core::V3 defenderContactCm{};
	::engine::core::V3 attackerContactCm{};
	float contactErrorCm = 0.f;
	float bladeSeparationCm = 0.f;
	bool valid = false;
};

namespace detail {

struct SyncedClashRig {
	::engine::animation::SkeletonData skeleton{};
	::engine::animation::AnimationClipData clip{};
	::engine::animation::frontier::LimbChainDef armChain{};
	::engine::core::V3 weaponContactOffsetCm{ 24.f, 0.f, 0.f };
	bool ready = false;
};

inline const SyncedClashRig& saintOrraClashRig() {
	static const SyncedClashRig rig = [] {
		using ::engine::core::V3;
		SyncedClashRig r{};
		// 4-bone topological upper-limb chain matching Nell's measured arm lengths:
		// Pelvis(0) -> Shoulder(1) -> Elbow(2, 28.718 cm) -> Wrist(3, 22.942 cm).
		r.skeleton.parentIndex = { -1, 0, 1, 2 };
		r.skeleton.bindPos = {
			V3{ 0.f, 0.f, 86.f },
			V3{ -1.f, 15.75f, 49.6f },
			V3{ 18.f, 6.f, -21.55f },
			V3{ 21.f, -4.f, 8.3f },
		};
		const ::engine::animation::Quat idQ = ::engine::animation::Quat::identity();
		r.skeleton.bindRot = { idQ, idQ, idQ, idQ };
		r.skeleton.bindScale = {
			V3{ 1.f, 1.f, 1.f },
			V3{ 1.f, 1.f, 1.f },
			V3{ 1.f, 1.f, 1.f },
			V3{ 1.f, 1.f, 1.f },
		};
		r.skeleton.computeInverseBindPose();

		constexpr uint32_t kBones = 4u;
		constexpr uint32_t kFrames = 2u;
		std::vector<::engine::animation::Transform> frames( size_t( kBones ) * size_t( kFrames ) );
		for ( uint32_t f = 0u; f < kFrames; ++f ) {
			for ( uint32_t b = 0u; b < kBones; ++b ) {
				frames[size_t( f ) * kBones + b] = ::engine::animation::Transform{
					r.skeleton.bindPos[b], r.skeleton.bindRot[b], r.skeleton.bindScale[b] };
			}
		}
		auto compressed = ::engine::animation::compressClip( frames, kBones, kFrames, 120.f, false );
		if ( compressed ) {
			r.clip = std::move( compressed ).value();
			r.armChain = ::engine::animation::frontier::LimbChainDef{
				1u, 2u, 3u, V3{ -1.f, 0.f, -0.4f }, true };
			r.ready = true;
		}
		return r;
	}();
	return rig;
}

struct SyncedClashScratch {
	::engine::animation::frontier::SyncedInteractionSolver solver;
	::engine::animation::PoseBuffer scratch;
	::engine::animation::PoseBuffer defenderPose;
	::engine::animation::PoseBuffer attackerPose;
	bool initialized = false;

	void ensure( uint32_t boneCount ) {
		if ( initialized && scratch.boneCount >= boneCount )
			return;
		::engine::animation::frontier::SyncedInteractionWarpConfig cfg{};
		solver = ::engine::animation::frontier::SyncedInteractionSolver( cfg );
		solver.prepare();
		scratch.resize( boneCount );
		defenderPose.resize( boneCount );
		attackerPose.resize( boneCount );
		initialized = true;
	}
};

} // namespace detail

// Align defender and attacker onto a shared world contact frame through Frontier
// SyncedInteractionSolver (zero steady-state heap allocations, zero locks).
inline SyncedClashAlignment solveSyncedClash( ::engine::core::V3 clashPointCm, float clashAxisYawRad,
											  ::engine::core::V3 defenderPosCm, float defenderYawRad,
											  ::engine::core::V3 attackerPosCm, float attackerYawRad,
											  float syncNormalizedTime = 0.5f ) {
	SyncedClashAlignment out{};
	if ( !std::isfinite( simd_length_squared( clashPointCm ) ) ||
		 !std::isfinite( simd_length_squared( defenderPosCm ) ) ||
		 !std::isfinite( simd_length_squared( attackerPosCm ) ) || !std::isfinite( clashAxisYawRad ) ||
		 !std::isfinite( defenderYawRad ) || !std::isfinite( attackerYawRad ) )
		return out;

	const auto& rig = detail::saintOrraClashRig();
	if ( !rig.ready )
		return out;

	thread_local detail::SyncedClashScratch workspace{};
	workspace.ensure( rig.skeleton.boneCount() );

	constexpr float kPi = 3.14159265358979323846f;
	const std::array<::engine::animation::frontier::SyncedActorDesc, 2> actors{ {
		::engine::animation::frontier::SyncedActorDesc{
			&rig.skeleton,
			&rig.clip,
			defenderPosCm,
			defenderYawRad,
			rig.armChain,
			rig.weaponContactOffsetCm,
			0.0f,
		},
		::engine::animation::frontier::SyncedActorDesc{
			&rig.skeleton,
			&rig.clip,
			attackerPosCm,
			attackerYawRad,
			rig.armChain,
			rig.weaponContactOffsetCm,
			kPi,
		},
	} };

	const auto prepared = workspace.solver.prepareInteraction( clashPointCm, clashAxisYawRad,
															   syncNormalizedTime, actors, workspace.scratch );
	if ( !prepared )
		return out;

	const float evalT = std::clamp( syncNormalizedTime, 0.05f, 0.95f );
	const auto defRes = workspace.solver.evaluateActor( 0u, evalT, workspace.defenderPose );
	const auto atkRes = workspace.solver.evaluateActor( 1u, evalT, workspace.attackerPose );

	ORRA_MARK_MODULE_RAN( "Animation/Frontier/SyncedInteractionWarp" );

	out.defenderRoot = defRes.rootWorldTransform;
	out.attackerRoot = atkRes.rootWorldTransform;
	out.defenderContactCm = defRes.contactPointWorldPosCm;
	out.attackerContactCm = atkRes.contactPointWorldPosCm;
	out.contactErrorCm = std::max( defRes.contactErrorCm, atkRes.contactErrorCm );
	out.bladeSeparationCm = simd_length( defRes.contactPointWorldPosCm - atkRes.contactPointWorldPosCm );
	out.valid = true;
	return out;
}

} // namespace orra::combat
