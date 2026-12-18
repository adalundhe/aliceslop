// Combat: blows, guards and what they do to whoever takes them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Combat/PostureAndClash.hpp"

using namespace engine::combat;

namespace {

enum class Weapon { Rapier, ArmingSword, Longsword, Warhammer };

[[nodiscard]] WeaponProfile profileOf( Weapon weapon ) {
	switch ( weapon ) {
		case Weapon::Rapier:
			return WeaponProfile::rapier();
		case Weapon::Longsword:
			return WeaponProfile::longsword();
		case Weapon::Warhammer:
			return WeaponProfile::warhammer();
		default:
			return WeaponProfile::armingSword();
	}
}

// A ClashParticipant, and the two things of its posture that the solver weighs.
struct Side {
	Weapon weapon = Weapon::ArmingSword;
	simd_float3 swingVelMps{};
	float bladeContactFraction = .65f, moveElapsedSec = .12f;
	float exertionLoad01 = 0.f, localArmCapacity01 = 1.f;
};

// A longsword near the guard against the point of a rapier, as in the engine's own test.
struct Clash {
	Side sideA{ Weapon::Longsword, { 14.f, 0.f, 0.f }, .30f, .12f };
	Side sideB{ Weapon::Rapier, { -10.f, 0.f, 0.f }, .90f, .13f };
	simd_float3 clashPointCm{ 50.f, 0.f, 120.f };
};

// What the solver returns, and what it left on each side.
struct Clashed : ClashResolution {
	StancePhase phaseA{}, phaseB{};
	float staggerRemainingSecA = 0.f, staggerRemainingSecB = 0.f;
};

const orra::bench::Bound combat{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Combat/PostureAndClash.hpp", "Mutual blade clash momentum and posture damage" )
		.config<PostureAndClashConfig>()
		.input<Clash>()
		.limit( "sideA.bladeContactFraction", 0., 1. )
		.limit( "sideB.bladeContactFraction", 0., 1. )
		.answer( []( const Clash& in, const PostureAndClashConfig& config ) {
			PostureState postureA, postureB;
			postureA.maxPosture = postureB.maxPosture = config.defaultMaxPosture;
			postureA.exertionLoad01 = in.sideA.exertionLoad01;
			postureA.localArmCapacity01 = in.sideA.localArmCapacity01;
			postureB.exertionLoad01 = in.sideB.exertionLoad01;
			postureB.localArmCapacity01 = in.sideB.localArmCapacity01;
			LocalTimeDilationState hitstopA, hitstopB;
			ClashParticipant a{ &postureA, &hitstopA, profileOf( in.sideA.weapon ), in.sideA.swingVelMps,
								in.sideA.bladeContactFraction, in.sideA.moveElapsedSec };
			ClashParticipant b{ &postureB, &hitstopB, profileOf( in.sideB.weapon ), in.sideB.swingVelMps,
								in.sideB.bladeContactFraction, in.sideB.moveElapsedSec };
			PostureAndClashSolver solver;
			Clashed out{ solver.resolveMutualClash( a, b, in.clashPointCm, StylizationProfile::realismDefault(), config ) };
			out.phaseA = postureA.phase;
			out.phaseB = postureB.phase;
			out.staggerRemainingSecA = postureA.staggerRemainingSec;
			out.staggerRemainingSecB = postureB.staggerRemainingSec;
			return out;
		} )
		.sweep( "sideA.swingVelMps.x", 0., 20. );
} };

} // namespace
