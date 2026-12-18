#include "Game/Combat/Cases.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <variant>
#include <vector>

namespace {
thread_local uint64_t gAllocCalls = 0u;
} // namespace

void* operator new( std::size_t n ) {
	++gAllocCalls;
	if ( void* p = std::malloc( n ? n : 1u ) )
		return p;
	throw std::bad_alloc();
}
void* operator new( std::size_t n, const std::nothrow_t& ) noexcept {
	++gAllocCalls;
	return std::malloc( n ? n : 1u );
}
void* operator new( std::size_t n, std::align_val_t al ) {
	++gAllocCalls;
	const std::size_t a = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, a, n ? n : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}
void* operator new( std::size_t n, std::align_val_t al, const std::nothrow_t& ) noexcept {
	++gAllocCalls;
	const std::size_t a = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, a, n ? n : 1u ) == 0 )
		return p;
	return nullptr;
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, const std::nothrow_t& ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t, const std::nothrow_t& ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::ecs;
using namespace engine::combat;
using namespace engine::world::destruction;
using namespace engine::events;
using namespace engine::tick;
namespace fx = engine::fx;
namespace events = engine::events;

// Permanently guards against the 2.20 MiB DestructionWorld stack overflow on 512 KiB worker threads!
static_assert( sizeof( DestructionWorld ) <= 4096 );

// ============================================================================
// 1. Multi-Modality Biomechanical Physics & Exact Energy Conservation
// ============================================================================
void testMultiModalityPhysicsAndConservation() {
	const GuardGeometryState noGuard{};
	const EnvironmentContactContext dryEnv{};
	const auto style = StylizationProfile::realismDefault();

	// 1A. Verify exact energy conservation across all 8 modalities!
	const ArmorTissueStack coatStack = ArmorTissueStack::lightTailoredCoat();
	const ArmorTissueStack plateStack = ArmorTissueStack::plateKnight();
	const ArmorTissueStack mailStack = ArmorTissueStack::mailAndGambeson();

	auto makeBaseStrike = []( HitModality mod ) {
		StrikeInput s{};
		s.modality = mod;
		s.hitZone = HitZone::Torso;
		s.worldPosCm = V3{ 100.f, 0.f, 120.f };
		s.impactNormal = V3{ -1.f, 0.f, 0.f };
		s.incomingVelMps = V3{ 12.f, 0.f, 0.f };
		s.bladeEdgeDir = V3{ 1.f, 0.f, 0.f };
		s.weapon = WeaponProfile::armingSword();
		s.contactDurationSec = 0.005f;
		s.contactAreaCm2 = 16.f;
		s.blastOverpressurePa = 65000.f;
		s.blastPositivePhaseSec = 0.015f;
		s.blastDecayB = 1.8f;
		s.thermalFluxWm2 = 95000.f;
		s.acousticPressurePa = 14000.f;
		return s;
	};

	const HitModality allModalities[8] = {
		HitModality::Cut,		HitModality::Thrust,  HitModality::Blunt, HitModality::Sweep,
		HitModality::Shockwave, HitModality::Thermal, HitModality::Cryo,  HitModality::Acoustic,
	};
	for ( HitModality mod : allModalities ) {
		const auto strike = makeBaseStrike( mod );
		const auto res = resolveStrikeDirect( strike, noGuard, coatStack, dryEnv, style );
		assert( res );
		assert( res.value().energy.inputJ > 0.f );
		assert( res.value().energy.conservedErrorJ() < 1.e-3f );
	}

	// 1B. Atkins Slice-Push Draw-Cut vs Push-Cut & Edge Alignment!
	StrikeInput pushCut = makeBaseStrike( HitModality::Cut );
	pushCut.explicitEnergyJ = 95.f;
	pushCut.tangentialDrawMps = 0.f;

	StrikeInput drawCut = pushCut;
	drawCut.tangentialDrawMps = 9.5f; // Strong tangential draw across fabric/skin

	StrikeInput flatSlap = pushCut;
	flatSlap.bladeEdgeDir = V3{ 0.f, 1.f, 0.f }; // 90 deg misaligned -> flat of blade!

	const auto rPush = resolveStrikeDirect( pushCut, noGuard, coatStack, dryEnv, style );
	const auto rDraw = resolveStrikeDirect( drawCut, noGuard, coatStack, dryEnv, style );
	const auto rFlat = resolveStrikeDirect( flatSlap, noGuard, coatStack, dryEnv, style );
	assert( rPush && rDraw && rFlat );
	assert( rDraw.value().slicePushRatio > rPush.value().slicePushRatio );
	assert( rDraw.value().physicalDamage > rPush.value().physicalDamage );
	assert( rFlat.value().edgeAlignmentCos < 0.05f );
	assert( rFlat.value().physicalDamage < rPush.value().physicalDamage * 0.55f );
	assert( rFlat.value().energy.elasticReflectedJ > rPush.value().energy.elasticReflectedJ );

	// 1C. Oblique Thrust Glacis Deflection on Plate vs Straight Thrust vs Cut on Mail
	StrikeInput obliqueThrust = makeBaseStrike( HitModality::Thrust );
	obliqueThrust.weapon = WeaponProfile::rapier();
	obliqueThrust.incomingVelMps = V3{ 5.5f, 11.0f, 0.f }; // Steep oblique incidence (~63 deg)
	const auto rOblique = resolveStrikeDirect( obliqueThrust, noGuard, plateStack, dryEnv, style );
	assert( rOblique );
	assert( rOblique.value().defense == DefenseOutcome::GlancingDeflect );
	assert( rOblique.value().energy.elasticReflectedJ > rOblique.value().energy.inputJ * 0.60f );
	assert( rOblique.value().energy.conservedErrorJ() < 1.e-3f );

	// Rapier thrust wedges riveted mail better than broad cut of equal energy
	StrikeInput mailCut = makeBaseStrike( HitModality::Cut );
	mailCut.explicitEnergyJ = 110.f;
	StrikeInput mailThrust = makeBaseStrike( HitModality::Thrust );
	mailThrust.weapon = WeaponProfile::rapier();
	mailThrust.explicitEnergyJ = 110.f;
	const auto rMailCut = resolveStrikeDirect( mailCut, noGuard, mailStack, dryEnv, style );
	const auto rMailThrust = resolveStrikeDirect( mailThrust, noGuard, mailStack, dryEnv, style );
	assert( rMailCut && rMailThrust );
	assert( rMailThrust.value().tipPressureMPa > 100.f );
	assert( rMailThrust.value().physicalDamage > rMailCut.value().physicalDamage );

	// 1D. Blunt Shockwave Transmission & Quilted Padding Hysteresis Damping
	ArmorTissueStack unpaddedPlate = plateStack;
	unpaddedPlate.layer( ArmorLayerKind::Padding ).present = false;
	unpaddedPlate.layer( ArmorLayerKind::Mail ).present = false;

	StrikeInput maceBlow = makeBaseStrike( HitModality::Blunt );
	maceBlow.weapon = WeaponProfile::warhammer();
	maceBlow.incomingVelMps = V3{ 13.f, 0.f, 0.f };
	const auto rPaddedBlunt = resolveStrikeDirect( maceBlow, noGuard, plateStack, dryEnv, style );
	const auto rUnpaddedBlunt = resolveStrikeDirect( maceBlow, noGuard, unpaddedPlate, dryEnv, style );
	assert( rPaddedBlunt && rUnpaddedBlunt );
	assert( rPaddedBlunt.value().energy.paddingDampedJ > 20.f );
	assert( rUnpaddedBlunt.value().physicalDamage > rPaddedBlunt.value().physicalDamage * 1.4f );
	assert( rPaddedBlunt.value().energy.conservedErrorJ() < 1.e-3f );

	// 1E. Friedlander Blast Overpressure Analytical Verification
	const float specImp = friedlanderSpecificImpulse( 100000.f, 0.02f, 2.0f );
	const float expectedImp = 100000.f * 0.02f * ( 2.0f - 1.0f + std::exp( -2.0f ) ) / 4.0f;
	assert( std::fabs( specImp - expectedImp ) < 1.e-3f );
	const auto rBlast =
		resolveStrikeDirect( makeBaseStrike( HitModality::Shockwave ), noGuard, coatStack, dryEnv );
	assert( rBlast && rBlast.value().acousticStunSec > 0.f &&
			simd_length( rBlast.value().defenderImpulseNs ) > 10.f );

	// 1F. Wetness-Coupled Cryo, Thermal Latent Heat Buffer & Plate Acoustic Resonance
	ArmorTissueStack dryWool = ArmorTissueStack::lightTailoredCoat();
	ArmorTissueStack wetWool = dryWool;
	wetWool.layer( ArmorLayerKind::OuterCoat ).wetness = 1.0f;
	wetWool.layer( ArmorLayerKind::Padding ).wetness = 1.0f;
	wetWool.layer( ArmorLayerKind::TissueBone ).wetness = 0.85f;
	EnvironmentContactContext soakedEnv = dryEnv;
	soakedEnv.surfaceWetness = 1.0f;

	StrikeInput cryoHit = makeBaseStrike( HitModality::Cryo );
	cryoHit.explicitEnergyJ = 160.f;
	const auto rDryCryo = resolveStrikeDirect( cryoHit, noGuard, dryWool, dryEnv, style );
	const auto rWetCryo = resolveStrikeDirect( cryoHit, noGuard, wetWool, soakedEnv, style );
	assert( rDryCryo && rWetCryo );
	assert( rWetCryo.value().thermalLoadC < rDryCryo.value().thermalLoadC ); // More negative (colder) when wet!
	assert( rWetCryo.value().physicalDamage > rDryCryo.value().physicalDamage * 1.6f );
	assert( rWetCryo.value().limbDisabilityDelta > rDryCryo.value().limbDisabilityDelta );

	// Acoustic ringing inside steel plate vs soft coat
	StrikeInput bellWave = makeBaseStrike( HitModality::Acoustic );
	bellWave.acousticPressurePa = 18000.f;
	bellWave.explicitEnergyJ = 25.f;
	const auto rAcousticCoat = resolveStrikeDirect( bellWave, noGuard, coatStack, dryEnv, style );
	const auto rAcousticPlate = resolveStrikeDirect( bellWave, noGuard, unpaddedPlate, dryEnv, style );
	assert( rAcousticCoat && rAcousticPlate );
	assert( rAcousticPlate.value().acousticStunSec > rAcousticCoat.value().acousticStunSec );

	// 1G. Armor Wear Degradation Across Repeated Hits
	ArmorTissueStack mutableArmor = ArmorTissueStack::lightTailoredCoat();
	StrikeInput repeatCut = makeBaseStrike( HitModality::Cut );
	repeatCut.explicitEnergyJ = 80.f;
	const auto hit1 = resolveStrikeDirect( repeatCut, noGuard, mutableArmor, dryEnv, style );
	assert( hit1 && hit1.value().armorWearDelta[0] > 0.f );
	applyArmorWear( mutableArmor, hit1.value() );
	assert( mutableArmor.layer( ArmorLayerKind::OuterCoat ).integrity < 1.f );
	const auto hit2 = resolveStrikeDirect( repeatCut, noGuard, mutableArmor, dryEnv, style );
	assert( hit2 && hit2.value().physicalDamage >= hit1.value().physicalDamage );

	std::printf(
		"[PASS] Multi-modality combat physics (8 modalities), wetness coupling & exact energy conservation\n" );
}

// ============================================================================
// 2. Center-of-Percussion Parry, Directional Guard & Environmental Coupling
// ============================================================================
void testParryCenterOfPercussionAndEnvironment() {
	const ArmorTissueStack coat = ArmorTissueStack::lightTailoredCoat();
	const EnvironmentContactContext dryEnv{};
	const auto style = StylizationProfile::realismDefault();

	StrikeInput slash{};
	slash.modality = HitModality::Cut;
	slash.hitZone = HitZone::Torso;
	slash.worldPosCm = V3{ 0.f, 0.f, 125.f };
	slash.impactNormal = V3{ -1.f, 0.f, 0.f };
	slash.incomingVelMps = V3{ 13.f, 0.f, 0.f };
	slash.bladeEdgeDir = V3{ 1.f, 0.f, 0.f };
	slash.weapon = WeaponProfile::longsword();

	// 2A. Center-of-Percussion (CoP) Perfect Deflect vs Foible Contact
	GuardGeometryState copParry{};
	copParry.active = true;
	copParry.weapon = WeaponProfile::armingSword();
	copParry.guardNormal = V3{ -1.f, 0.f, 0.f };
	copParry.bladeContactFraction = copParry.weapon.centerOfPercussionFraction();
	copParry.timingDeltaSec = 0.020f; // Inside 55 ms PerfectDeflect window
	copParry.postureReserve = 100.f;
	copParry.armCapacity = 1.0f;

	const auto rPerfect = resolveStrikeDirect( slash, copParry, coat, dryEnv, style );
	assert( rPerfect );
	assert( rPerfect.value().defense == DefenseOutcome::PerfectDeflect );
	assert( rPerfect.value().contactBladeZone == BladeZone::CenterOfPercussion );
	assert( rPerfect.value().handPercussionFactor < 0.03f ); // Zero hand jar at CoP!
	assert( rPerfect.value().physicalDamage == 0.f );
	assert( rPerfect.value().attackerPostureDamage > 30.f );
	assert( rPerfect.value().energy.conservedErrorJ() < 1.e-3f );

	// 2B. Forte SolidBlock vs Foible GuardBreak under heavy Warhammer blow!
	StrikeInput heavyMace = slash;
	heavyMace.modality = HitModality::Blunt;
	heavyMace.weapon = WeaponProfile::warhammer();
	heavyMace.incomingVelMps = V3{ 14.f, 0.f, 0.f };

	GuardGeometryState forteBlock = copParry;
	forteBlock.timingDeltaSec = 0.45f;		 // Held guard (not timed parry)
	forteBlock.bladeContactFraction = 0.22f; // Forte: huge leverage!
	forteBlock.postureReserve = 60.f;

	GuardGeometryState foibleBlock = forteBlock;
	foibleBlock.bladeContactFraction = 0.94f; // Foible near tip: huge wrenching wrist torque!

	const auto rForte = resolveStrikeDirect( heavyMace, forteBlock, coat, dryEnv, style );
	const auto rFoible = resolveStrikeDirect( heavyMace, foibleBlock, coat, dryEnv, style );
	assert( rForte && rFoible );
	assert( rForte.value().contactBladeZone == BladeZone::Forte );
	assert( rFoible.value().contactBladeZone == BladeZone::Foible );
	assert( rForte.value().defense == DefenseOutcome::SolidBlock );
	assert( rFoible.value().defense == DefenseOutcome::GuardBreak );
	assert( rFoible.value().defenderPostureDamage > rForte.value().defenderPostureDamage );
	assert( rFoible.value().physicalDamage > rForte.value().physicalDamage );

	// 2C. Saint Orra Defense.md rule: TimedParry with exhausted posture STILL turns the blade
	//     while recording defenderGuardBrokenAfterTurn = true!
	GuardGeometryState tiredParry = copParry;
	tiredParry.timingDeltaSec = 0.095f; // TimedParry window
	tiredParry.postureReserve = 5.f;
	tiredParry.armCapacity = 0.35f;
	const auto rTired = resolveStrikeDirect( heavyMace, tiredParry, coat, dryEnv, style );
	assert( rTired );
	assert( rTired.value().defense == DefenseOutcome::TimedParry );
	assert( rTired.value().defenderGuardBrokenAfterTurn );
	assert( rTired.value().physicalDamage == 0.f );

	// 2D. Wall Rebound (swing arc clips adjacent stone pillar!)
	EnvironmentContactContext tightAlley = dryEnv;
	tightAlley.attackerWallDistanceCm = 18.f;
	tightAlley.attackerWallNormal = V3{ -1.f, 0.f, 0.f };
	const auto rRebound = resolveStrikeDirect( slash, GuardGeometryState{}, coat, tightAlley, style );
	assert( rRebound );
	assert( rRebound.value().defense == DefenseOutcome::WallRebound );
	assert( rRebound.value().wallReboundTriggered );
	assert( rRebound.value().physicalDamage == 0.f );
	assert( rRebound.value().attackerPostureDamage > 15.f );
	assert( rRebound.value().energy.conservedErrorJ() < 1.e-3f );

	// 2E. Footing Friction Coupling (DryStone vs WetCobble vs Ice on Sweep!)
	StrikeInput sweep = slash;
	sweep.modality = HitModality::Sweep;
	sweep.impactHeightCm = 42.f;
	sweep.incomingVelMps = V3{ 8.5f, 0.f, 0.f };

	EnvironmentContactContext wetEnv = dryEnv;
	wetEnv.footing = FootingSurface::WetCobble;
	wetEnv.surfaceWetness = 0.8f;
	EnvironmentContactContext iceEnv = dryEnv;
	iceEnv.footing = FootingSurface::Ice;

	const auto rDrySweep = resolveStrikeDirect( sweep, GuardGeometryState{}, coat, dryEnv, style );
	const auto rWetSweep = resolveStrikeDirect( sweep, GuardGeometryState{}, coat, wetEnv, style );
	const auto rIceSweep = resolveStrikeDirect( sweep, GuardGeometryState{}, coat, iceEnv, style );
	assert( rDrySweep && rWetSweep && rIceSweep );
	assert( rIceSweep.value().lostFooting );
	assert( rIceSweep.value().slipDistanceCm > rWetSweep.value().slipDistanceCm );
	assert( rWetSweep.value().slipDistanceCm >= rDrySweep.value().slipDistanceCm );
	assert( rIceSweep.value().defenderPostureDamage > rDrySweep.value().defenderPostureDamage );

	// 2F. Cornered Wall Crush + Surface Puddle Disturbance
	EnvironmentContactContext cornerPuddle = dryEnv;
	cornerPuddle.defenderBackWallDistanceCm = 6.f;
	cornerPuddle.defenderBackWallNormal = V3{ -1.f, 0.f, 0.f };
	cornerPuddle.medium = EnvironmentMedium::WaterPuddle;
	cornerPuddle.mediumDepthCm = 4.5f;

	const auto rOpen = resolveStrikeDirect( heavyMace, GuardGeometryState{}, coat, dryEnv, style );
	const auto rCorner = resolveStrikeDirect( heavyMace, GuardGeometryState{}, coat, cornerPuddle, style );
	assert( rOpen && rCorner );
	assert( rCorner.value().corneredCrushTriggered );
	assert( rCorner.value().energy.environmentalCrushJ > 0.f );
	assert( rCorner.value().physicalDamage > rOpen.value().physicalDamage );
	assert( rCorner.value().hasSurfaceDisturbance );
	assert( rCorner.value().disturbanceMedium == EnvironmentMedium::WaterPuddle );
	assert( rCorner.value().energy.conservedErrorJ() < 1.e-3f );

	std::printf(
		"[PASS] Center-of-percussion parry, Forte/Foible leverage, wall rebound, footing & corner crush\n" );
}

// ============================================================================
// 3. StylizationProfile Freedom Without Corrupting Physical Invariants
// ============================================================================
void testStylizationProfilePreservesPhysics() {
	const ArmorTissueStack coat = ArmorTissueStack::lightTailoredCoat();
	const EnvironmentContactContext env{};
	GuardGeometryState parry{};
	parry.active = true;
	parry.guardNormal = V3{ -1.f, 0.f, 0.f };
	parry.bladeContactFraction = parry.weapon.centerOfPercussionFraction();
	parry.timingDeltaSec = 0.015f;

	StrikeInput hit{};
	hit.modality = HitModality::Blunt;
	hit.worldPosCm = V3{ 0.f, 0.f, 110.f };
	hit.impactNormal = V3{ -1.f, 0.f, 0.f };
	hit.incomingVelMps = V3{ 11.f, 0.f, 0.f };
	hit.weapon = WeaponProfile::warhammer();

	const auto rReal =
		resolveStrikeDirect( hit, GuardGeometryState{}, coat, env, StylizationProfile::realismDefault() );
	const auto rCine =
		resolveStrikeDirect( hit, GuardGeometryState{}, coat, env, StylizationProfile::cinematicAction() );
	const auto rAnim =
		resolveStrikeDirect( hit, GuardGeometryState{}, coat, env, StylizationProfile::stylizedAnime() );
	assert( rReal && rCine && rAnim );

	// Core physical invariants MUST be identical across realism / cinematic / stylizedAnime!
	assert( rReal.value().energy.inputJ == rCine.value().energy.inputJ );
	assert( rReal.value().energy.inputJ == rAnim.value().energy.inputJ );
	assert( rReal.value().physicalDamage == rCine.value().physicalDamage );
	assert( rReal.value().physicalDamage == rAnim.value().physicalDamage );
	assert( simd_all( rReal.value().defenderImpulseNs == rAnim.value().defenderImpulseNs ) );
	assert( rAnim.value().energy.conservedErrorJ() < 1.e-3f );

	// Stylized presentation outputs MUST scale cleanly!
	assert( rAnim.value().hitstopSeconds > rCine.value().hitstopSeconds );
	assert( rCine.value().hitstopSeconds > rReal.value().hitstopSeconds );
	assert( simd_length( rAnim.value().stylizedKnockbackImpulseNs ) >
			simd_length( rReal.value().stylizedKnockbackImpulseNs ) * 2.0f );

	// Check parry spark & shockwave stylization scaling
	const auto pReal = resolveStrikeDirect( hit, parry, coat, env, StylizationProfile::realismDefault() );
	const auto pAnim = resolveStrikeDirect( hit, parry, coat, env, StylizationProfile::stylizedAnime() );
	assert( pReal && pAnim );
	assert( pAnim.value().parrySparkIntensity > pReal.value().parrySparkIntensity * 3.0f );
	assert( pAnim.value().parryShockwaveRadiusCm > pReal.value().parryShockwaveRadiusCm * 3.0f );

	std::printf(
		"[PASS] StylizationProfile scales feel/sparks/hitstop while preserving physical conservation\n" );
}

// ============================================================================
// 4. Decima Entity / Traits / Open ResolveStrikeMsg / fx::Effect & Negative Controls
// ============================================================================
void testDecimaEntityEffectPipelineAndNegativeControls() {
	static_assert( HasTrait<GuardComponent, BlockableTrait> );
	static_assert( HasTrait<ArmorStackComponent, ArmoredTrait> );
	static_assert( HasTrait<CombatantComponent, CombatantTrait> );
	static_assert( HasTrait<EnvironmentalHazardComponent, EnvironmentalHazardTrait> );

	Registry world;
	registerCombatComponents( world );

	const Entity attacker = world.create();
	const Entity defender = world.create();
	assert( world.attach( defender, GuardComponent{ {} } ) );
	assert( world.attach( defender, EnvironmentalHazardComponent{ EnvironmentMedium::DeepSnow, 18.f, 0.4f } ) );
	assert( world.attach( defender, ArmorStackComponent{ ArmorTissueStack::unarmoredFlesh() } ) );
	assert( world.attach( defender, CombatantComponent{ 62.f, 0.24f, 120.f, 2 } ) );

	assert( world.hasTrait<BlockableTrait>( defender ) );
	assert( world.hasTrait<ArmoredTrait>( defender ) );
	assert( world.hasTrait<CombatantTrait>( defender ) );
	assert( world.hasTrait<EnvironmentalHazardTrait>( defender ) );

	// Non-combatant decorative entity (O(1) Unhandled rejection!)
	struct PillarProp {
		int ornament = 3;
	};
	const Entity prop = world.create();
	assert( world.attach( prop, PillarProp{ 3 } ) );

	// Destroyed stale entity!
	const Entity ghost = world.create();
	assert( world.attach( ghost, CombatantComponent{} ) );
	assert( world.destroy( ghost ) );

	EventBus bus;
	preRegisterCombatEvents( bus );
	auto impactCur = bus.subscribe<CombatImpactEvent>();
	auto alertCur = bus.subscribe<HtnAlertEvent>();
	auto detachCur = bus.subscribe<MemberDetachedEvent>();
	auto surfCur = bus.subscribe<SurfaceDisturbanceEvent>();

	const CombatResolveServices svc{ StylizationProfile::cinematicAction(), EnvironmentContactContext{}, 1.0f };
	const Context<CombatResolveServices> entityCtx{ world, svc };
	const EventRuntime rt{ &bus, 10'000'000ull, domainId( Domain::InputControl ), 0 };
	const auto env = fx::makeEnv( rt, entityCtx );

	// Lethal high-energy cut to RightHand -> triggers MemberDetachedEvent + CombatImpactEvent + HtnAlertEvent +
	// SurfaceDisturbanceEvent!
	StrikeInput severStrike{};
	severStrike.attacker = attacker;
	severStrike.modality = HitModality::Cut;
	severStrike.hitZone = HitZone::RightHand;
	severStrike.worldPosCm = V3{ 250.f, 40.f, 105.f };
	severStrike.impactNormal = V3{ -1.f, 0.f, 0.f };
	severStrike.incomingVelMps = V3{ 16.f, 0.f, 0.f };
	severStrike.bladeEdgeDir = V3{ 1.f, 0.f, 0.f };
	severStrike.tangentialDrawMps = 6.f;
	severStrike.explicitEnergyJ = 240.f;

	const auto okRes = resolveStrikeEffect( defender, severStrike ).run( env );
	assert( okRes );
	assert( okRes.value().shouldDetachLimb );
	assert( okRes.value().hasSurfaceDisturbance );
	assert( okRes.value().disturbanceMedium == EnvironmentMedium::DeepSnow );
	assert( okRes.value().energy.conservedErrorJ() < 1.e-3f );

	bus.flush();
	const auto impacts = bus.drain( impactCur );
	const auto alerts = bus.drain( alertCur );
	const auto detaches = bus.drain( detachCur );
	const auto surfaces = bus.drain( surfCur );
	assert( impacts.size() == 1 && impacts[0].target == defender );
	assert( alerts.size() == 1 && alerts[0].payload.sourceEntity == attacker );
	assert( detaches.size() == 1 && detaches[0].payload.boneIndex == uint32_t( HitZone::RightHand ) );
	assert( surfaces.size() == 1 && surfaces[0].payload.medium == uint8_t( EnvironmentMedium::DeepSnow ) );

	// Negative Controls:
	// 1) Stale entity -> CombatError::TargetStale
	const auto rStale = resolveStrikeEffect( ghost, severStrike ).run( env );
	assert( !rStale && rStale.error() == CombatError::TargetStale );

	// 2) Unhandled non-combatant entity -> CombatError::TargetUnhandled
	const auto rUnhandled = resolveStrikeEffect( prop, severStrike ).run( env );
	assert( !rUnhandled && rUnhandled.error() == CombatError::TargetUnhandled );

	// 3) Negative explicit energy -> CombatError::NegativeEnergy
	StrikeInput negEnergy = severStrike;
	negEnergy.explicitEnergyJ = -42.f;
	const auto rNeg = resolveStrikeEffect( defender, negEnergy ).run( env );
	assert( !rNeg && rNeg.error() == CombatError::NegativeEnergy );

	// 4) NaN velocity -> CombatError::NonFiniteVector
	StrikeInput nanStrike = severStrike;
	nanStrike.incomingVelMps.x = std::numeric_limits<float>::quiet_NaN();
	const auto rNan = resolveStrikeEffect( defender, nanStrike ).run( env );
	assert( !rNan && rNan.error() == CombatError::NonFiniteVector );

	// 5) Zero / non-unit normal -> CombatError::InvalidNormal
	StrikeInput badNorm = severStrike;
	badNorm.impactNormal = V3{ 0.f, 0.f, 0.f };
	const auto rBadNorm = resolveStrikeEffect( defender, badNorm ).run( env );
	assert( !rBadNorm && rBadNorm.error() == CombatError::InvalidNormal );

	// 6) Invalid StylizationProfile -> CombatError::InvalidStylization
	CombatResolveServices badStyleSvc = svc;
	badStyleSvc.style.hitstopScale = -2.f;
	const Context<CombatResolveServices> badCtx{ world, badStyleSvc };
	const auto badEnv = fx::makeEnv( rt, badCtx );
	const auto rBadStyle = resolveStrikeEffect( defender, severStrike ).run( badEnv );
	assert( !rBadStyle && rBadStyle.error() == CombatError::InvalidStylization );

	// 7) Explicit Zero-Work Control (0 J -> zero damage, zero wear, zero posture loss!)
	StrikeInput zeroWork = severStrike;
	zeroWork.explicitEnergyJ = 0.f;
	const auto rZero = resolveStrikeEffect( defender, zeroWork ).run( env );
	assert( rZero && rZero.value().energy.inputJ == 0.f && rZero.value().physicalDamage == 0.f &&
			rZero.value().defenderPostureDamage == 0.f );

	std::printf(
		"[PASS] Decima Entity::dispatch, pure fx::Effect EventBus pipeline & all negative controls\n" );
}

// ============================================================================
// 5. Anisotropic Fracture, Cantilever Collapse, Ductile Iron, Orthotropic Timber & Weibull
// ============================================================================
void testDestructionMaterialsAndCantileverCollapse() {
	// 5A. All 5 procedural architectural structures MUST be statically stable when untouched!
	auto pillar = buildMasonryPillar( 1, V3{ 0.f, 0.f, 0.f } );
	auto arch = buildStoneArchway( 2, V3{ 500.f, 0.f, 0.f } );
	auto gallery = buildTimberGallery( 3, V3{ 1000.f, 0.f, 0.f } );
	auto rail = buildCastIronBalustrade( 4, V3{ 1500.f, 0.f, 0.f } );
	auto window = buildLeadedGlassWindow( 5, V3{ 2000.f, 0.f, 0.f } );

	assert( pillar.bondCount >= 7 );
	assert( arch.bondCount >= 12 );
	assert( gallery.bondCount >= 20 );
	assert( rail.bondCount >= 14 );
	assert( window.bondCount >= 30 );

	assert( pillar.checkStaticEquilibrium() == 0 );
	assert( arch.checkStaticEquilibrium() == 0 );
	assert( gallery.checkStaticEquilibrium() == 0 );
	assert( rail.checkStaticEquilibrium() == 0 );
	assert( window.checkStaticEquilibrium() == 0 );

	// 5B. Zero-work control & negative controls on DestructionSystem
	StructuralImpact zeroImp{};
	zeroImp.worldPosCm = V3{ 0.f, 0.f, 120.f };
	zeroImp.normal = V3{ -1.f, 0.f, 0.f };
	zeroImp.impulseNs = V3{ 900.f, 0.f, 0.f };
	zeroImp.energyJ = 0.f;
	const auto rZero = pillar.applyImpact( zeroImp );
	assert( rZero && rZero.value().brokenBonds == 0 && rZero.value().detachedCells == 0 );

	StructuralImpact negImp = zeroImp;
	negImp.energyJ = -5.f;
	const auto rNeg = pillar.applyImpact( negImp );
	assert( !rNeg && rNeg.error() == DestructionError::NegativeEnergy );

	StructuralImpact nanImp = zeroImp;
	nanImp.impulseNs.y = std::numeric_limits<float>::quiet_NaN();
	nanImp.energyJ = 50.f;
	const auto rNan = pillar.applyImpact( nanImp );
	assert( !rNan && rNan.error() == DestructionError::NonFiniteInput );

	// 5C. Progressive Masonry Fatigue -> Repeated Strikes Weaken & Fracture Pillar!
	StructuralImpact modPillarHit{};
	modPillarHit.worldPosCm = V3{ 0.f, 0.f, 140.f };
	modPillarHit.normal = V3{ -1.f, 0.f, 0.f };
	modPillarHit.impulseNs = V3{ 340.f, 0.f, 0.f };
	modPillarHit.energyJ = 60.f;
	modPillarHit.modality = HitModality::Blunt;

	uint32_t totalBroken = 0;
	uint32_t totalFatigued = 0;
	for ( int hit = 0; hit < 16 && totalBroken == 0; ++hit ) {
		const auto r = pillar.applyImpact( modPillarHit );
		assert( r );
		totalFatigued += r.value().fatiguedBonds;
		totalBroken += r.value().brokenBonds;
		// Strict energy conservation under DestructionStyle::realismDefault():
		const float spent =
			r.value().fractureWorkJ + r.value().plasticWorkJ + r.value().dustWorkJ + r.value().debrisKineticJ;
		assert( spent <= modPillarHit.energyJ + 1.e-2f );
	}
	assert( totalFatigued > 0 && totalBroken > 0 );
	assert( pillar.intactCellCount() < pillar.cellCount );

	// 5D. Orthotropic Timber Grain: Splitting ALONG grain vs Cutting ACROSS grain!
	DestructibleStructure splitAlong{};
	splitAlong.id = 50;
	splitAlong.seed = 777;
	splitAlong.addCell( StructuralMaterialKind::Timber, V3{ -8.f, 0.f, 16.f }, V3{ 16.f, 16.f, 32.f }, true,
						V3{ 0.f, 0.f, 1.f } ); // Grain Z perpendicular to X bond normal!
	splitAlong.addCell( StructuralMaterialKind::Timber, V3{ 8.f, 0.f, 16.f }, V3{ 16.f, 16.f, 32.f }, false,
						V3{ 0.f, 0.f, 1.f } );
	splitAlong.finalizeGraph();

	DestructibleStructure cutAcross{};
	cutAcross.id = 51;
	cutAcross.seed = 777;
	cutAcross.addCell( StructuralMaterialKind::Timber, V3{ -8.f, 0.f, 16.f }, V3{ 16.f, 16.f, 32.f }, true,
					   V3{ 1.f, 0.f, 0.f } ); // Grain X parallel to X bond normal!
	cutAcross.addCell( StructuralMaterialKind::Timber, V3{ 8.f, 0.f, 16.f }, V3{ 16.f, 16.f, 32.f }, false,
					   V3{ 1.f, 0.f, 0.f } );
	cutAcross.finalizeGraph();

	assert( cutAcross.bonds[0].fractureWorkJ > splitAlong.bonds[0].fractureWorkJ * 10.f );

	StructuralImpact axeHit{};
	axeHit.worldPosCm = V3{ 8.f, 0.f, 24.f };
	axeHit.normal = V3{ 0.f, -1.f, 0.f };
	axeHit.impulseNs = V3{ 0.f, 420.f, 0.f };
	axeHit.energyJ = 65.f;
	axeHit.modality = HitModality::Cut;

	const auto rAlong = splitAlong.applyImpact( axeHit );
	const auto rAcross = cutAcross.applyImpact( axeHit );
	assert( rAlong && rAcross );
	assert( rAlong.value().brokenBonds == 1 && rAlong.value().detachedCells == 1 );
	assert( rAcross.value().brokenBonds == 0 && rAcross.value().detachedCells == 0 );

	// 5E. Cast/Wrought Iron Ductile Plastic Bending BEFORE Ultimate Tear!
	StructuralImpact ironBlow{};
	ironBlow.worldPosCm = V3{ 1500.f - 25.f, 0.f, 102.f };
	ironBlow.normal = V3{ 0.f, -1.f, 0.f };
	ironBlow.impulseNs = V3{ 0.f, 240.f, 0.f };
	ironBlow.energyJ = 420.f;
	ironBlow.modality = HitModality::Blunt;

	const auto rIron1 = rail.applyImpact( ironBlow );
	assert( rIron1 );
	assert( rIron1.value().yieldedBonds > 0 );
	assert( rIron1.value().plasticWorkJ > 0.f );
	assert( rIron1.value().brokenBonds == 0 ); // Bends plastically FIRST without snapping!
	float maxBend = 0.f;
	for ( uint32_t i = 0; i < rail.cellCount; ++i )
		maxBend = std::max( maxBend, rail.cells[i].plasticBendRad );
	assert( maxBend > 0.f );

	// Repeated heavy blows drive ductile plastic strain to ultimate tear!
	uint32_t ironTorn = 0;
	for ( int k = 0; k < 10 && ironTorn == 0; ++k ) {
		const auto rk = rail.applyImpact( ironBlow );
		assert( rk );
		ironTorn += rk.value().brokenBonds;
	}
	assert( ironTorn > 0 );

	// 5F. Exact Gravitational Cantilever Collapse on Stone Archway + v_cm + omega x r verification!
	StructuralImpact pierSmash{};
	pierSmash.worldPosCm = V3{ 500.f + 120.f, 0.f, 137.5f }; // Right pier course 2
	pierSmash.normal = V3{ -1.f, 0.f, 0.f };
	pierSmash.impulseNs = V3{ 1650.f, 0.f, 0.f };
	pierSmash.energyJ = 1100.f;
	pierSmash.modality = HitModality::Blunt;

	const auto rArch = arch.applyImpact( pierSmash );
	assert( rArch );
	assert( rArch.value().cantileverCollapseBonds > 0 );
	assert( rArch.value().detachedCells >= 5 ); // Overhanging arch span collapsed!
	assert( rArch.value().detachedIslandCount >= 1 );
	assert( rArch.value().breached && rArch.value().breachEvent.openingAreaM2 > 0.5f );

	// Verify exact rigid kinematics v_i == v_cm + omega x r_i on detached island cells!
	const auto& isl = rArch.value().detachedIslands[0];
	const V3 islCom{ isl.worldPosCm[0], isl.worldPosCm[1], isl.worldPosCm[2] };
	const V3 islV{ isl.linearVelMps[0], isl.linearVelMps[1], isl.linearVelMps[2] };
	const V3 islW{ isl.angularVelRadS[0], isl.angularVelRadS[1], isl.angularVelRadS[2] };
	assert( simd_length( islW ) > 1.e-3f ); // Genuine rotational tumble!
	for ( uint16_t k = 0; k < rArch.value().detachedCells; ++k ) {
		const auto& cm = rArch.value().detachedCellMotion[k];
		if ( cm.islandId != uint16_t( isl.islandId & 0xFFFFu ) )
			continue;
		const V3 rM = ( cm.worldPosCm - islCom ) * 0.01f;
		const V3 expectedV = islV + simd_cross( islW, rM );
		assert( simd_length( cm.linearVelMps - expectedV ) < 1.e-3f );
	}

	// 5G. Timber Gallery Cantilever Collapse when front support posts are severed!
	const float bayW = 100.f;
	const float postXs[3] = { -bayW, 0.f, bayW };
	uint32_t galleryCantilever = 0;
	for ( int p = 0; p < 3; ++p ) {
		StructuralImpact cutPost{};
		cutPost.worldPosCm = V3{ 1000.f + postXs[p], 180.f, 115.f };
		cutPost.normal = V3{ 0.f, -1.f, 0.f };
		cutPost.impulseNs = V3{ 0.f, 1800.f, 0.f };
		cutPost.energyJ = 950.f;
		cutPost.modality = HitModality::Blunt;
		const auto rg = gallery.applyImpact( cutPost );
		assert( rg );
		galleryCantilever += rg.value().cantileverCollapseBonds;
	}
	assert( galleryCantilever > 0 );
	assert( gallery.intactCellCount() < gallery.cellCount / 2 );

	// 5H. Leaded Glass Window Spiderweb Shatter + Environmental Breach + Stylization Scaling!
	auto windowAnime = buildLeadedGlassWindow( 6, V3{ 2000.f, 0.f, 0.f } );
	StructuralImpact glassHit{};
	glassHit.worldPosCm = V3{ 2000.f, 0.f, 95.f };
	glassHit.normal = V3{ 0.f, -1.f, 0.f };
	glassHit.impulseNs = V3{ 0.f, 55.f, 0.f };
	glassHit.energyJ = 65.f;
	glassHit.modality = HitModality::Blunt;

	const auto rWinReal = window.applyImpact( glassHit, DestructionStyle::realismDefault() );
	const auto rWinAnim = windowAnime.applyImpact( glassHit, DestructionStyle::stylizedAnime() );
	assert( rWinReal && rWinAnim );
	assert( rWinReal.value().brokenBonds >= 4 && rWinReal.value().detachedCells >= 2 );
	assert( rWinReal.value().breached );
	assert( rWinReal.value().breachEvent.shelterLossDelta > 0.f );
	assert( rWinReal.value().breachEvent.gasVentilationDelta > 0.f );
	assert( rWinReal.value().dustEventCount == 1 && rWinReal.value().dustEvents[0].isSplinter == 1 );
	assert( rWinAnim.value().dustEvents[0].plumeRadiusCm >
			rWinReal.value().dustEvents[0].plumeRadiusCm * 2.0f );

	// 5I. Weibull Flaw Seed Determinism vs Variation
	const auto pA1 = buildMasonryPillar( 10, V3{}, 60.f, 320.f, 8, 12345u );
	const auto pA2 = buildMasonryPillar( 10, V3{}, 60.f, 320.f, 8, 12345u );
	const auto pB = buildMasonryPillar( 10, V3{}, 60.f, 320.f, 8, 99999u );
	assert( pA1.bonds[2].strengthScale == pA2.bonds[2].strengthScale );
	assert( pA1.bonds[2].strengthScale != pB.bonds[2].strengthScale );

	std::printf(
		"[PASS] Anisotropic fracture (Masonry/Timber/Iron/Glass), cantilever collapse & rigid v+w x r\n" );
}

// ============================================================================
// 6. Event-Driven 0 Hz Execution (Domain::FractureDeformation) & Falling Debris Combat Impact
// ============================================================================
void testZeroHzEventDrivenAndFallingDebrisCombat() {
	EventBus bus;
	preRegisterCombatEvents( bus );
	preRegisterDestructionEvents( bus );

	SystemScheduler sched( bus, false );
	sched.wireEvent<CombatImpactEvent>( Domain::InputControl, Domain::FractureDeformation, "CombatImpact",
										true );

	DestructionWorld dWorld;
	assert( dWorld.addStructure( buildStoneArchway( 77, V3{ 0.f, 0.f, 0.f } ) ) );

	auto combatCur = bus.subscribe<CombatImpactEvent>();
	auto rigidCur = bus.subscribe<RigidContactEvent>();
	auto breachCur = bus.subscribe<StructureBreachedEvent>();
	auto debrisCur = bus.subscribe<DebrisDetachedEvent>();
	auto dustCur = bus.subscribe<DestructionDustEvent>();
	auto alertCur = bus.subscribe<HtnAlertEvent>();

	bool fireImpactNow = false;
	SimTimeNs firedTimeNs = 0;

	// 120 Hz InputCombat stays quiet for 0.5 s, then emits ONE heavy impact into the archway pier!
	sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
								fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
									if ( fireImpactNow ) {
										fireImpactNow = false;
										firedTimeNs = env.get<TickClockView>().simTimeNs;
										CombatImpactEvent ev{};
										ev.worldPosCm[0] = 120.f;
										ev.worldPosCm[1] = 0.f;
										ev.worldPosCm[2] = 137.5f;
										ev.normal[0] = -1.f;
										ev.normal[1] = 0.f;
										ev.normal[2] = 0.f;
										ev.impulseNs = 1750.f;
										ev.energyJ = 1200.f;
										auto r = inTick( events::emit( ev ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
									}
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	// 0 Hz EventDriven FractureDeformation domain!
	const DestructionStyle dStyle = DestructionStyle::realismDefault();
	const DebrisLodBudget dBudget{};
	uint64_t handledImpacts = 0;
	const DestructionTickBinding bind{ &dWorld, &combatCur, &rigidCur, &dStyle, &dBudget, &handledImpacts };
	sched.registerContractDomain<DestructionContract>( Domain::FractureDeformation,
													   SystemScheduler::preset( Domain::FractureDeformation ),
													   makeFractureTickEffect( bind ) );

	// Phase 1: 0.5 seconds idle -> FractureDeformation MUST execute 0 ticks (0 CPU cost!)
	for ( uint64_t f = 1; f <= 30; ++f )
		sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );
	assert( sched.stats( Domain::InputControl ).ticksExecuted == 60 );
	assert( sched.stats( Domain::FractureDeformation ).ticksExecuted == 0 );
	assert( handledImpacts == 0 );

	// Phase 2: Fire one impact -> FractureDeformation wakes at EXACT causal nanosecond!
	fireImpactNow = true;
	sched.advanceTo( TickRate::hz( 60 ).timeForTick( 31 ) );
	assert( sched.stats( Domain::FractureDeformation ).ticksExecuted == 1 );
	assert( sched.stats( Domain::FractureDeformation ).eventWakeups == 1 );
	assert( sched.stats( Domain::FractureDeformation ).lastTickNs == firedTimeNs );
	assert( handledImpacts == 1 );

	const auto breaches = bus.drain( breachCur );
	const auto debris = bus.drain( debrisCur );
	const auto dust = bus.drain( dustCur );
	const auto alerts = bus.drain( alertCur );
	assert( breaches.size() == 1 && breaches[0].payload.structureId == 77 );
	assert( debris.size() >= 1 && debris[0].payload.massKg > 300.f );
	assert( dust.size() >= 1 && dust[0].payload.fractureWorkJ > 10.f );
	assert( alerts.size() >= 1 );

	// Phase 3: Falling Masonry Debris Strikes a Combatant Entity Standing Below!
	Registry combatWorld;
	registerCombatComponents( combatWorld );
	const Entity unluckyGuard = combatWorld.create();
	assert( combatWorld.attach( unluckyGuard, ArmorStackComponent{ ArmorTissueStack::mailAndGambeson() } ) );
	assert( combatWorld.attach( unluckyGuard, CombatantComponent{ 78.f, 0.25f, 150.f, 3 } ) );

	const CombatResolveServices cSvc{ StylizationProfile::realismDefault(), EnvironmentContactContext{}, 1.0f };
	const Context<CombatResolveServices> cCtx{ combatWorld, cSvc };
	const EventRuntime cRt{ &bus, sched.nowNs(), domainId( Domain::RigidPhysics ), 0 };
	const auto cEnv = fx::makeEnv( cRt, cCtx );

	const auto crushRes = resolveFallingDebrisEffect( unluckyGuard, debris[0].payload, 0.65f,
													  V3{ 40.f, 0.f, 165.f }, HitZone::Head )
							  .run( cEnv );
	assert( crushRes );
	assert( crushRes.value().energy.inputJ > 5000.f ); // Heavy falling masonry chunk!
	assert( crushRes.value().physicalDamage > 500.f );
	assert( crushRes.value().fatalTrauma );
	assert( crushRes.value().energy.conservedErrorJ() < 1.e-1f );

	// Phase 4: Phase 3's debris strike emitted a CombatImpactEvent that wakes FractureDeformation
	// once more on frame 32 (ticksExecuted == 2), then stays completely asleep (0 idle CPU!) for 0.5 s!
	sched.advanceTo( TickRate::hz( 60 ).timeForTick( 32 ) );
	assert( sched.stats( Domain::FractureDeformation ).ticksExecuted == 2 );
	for ( uint64_t f = 33; f <= 62; ++f )
		sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );
	assert( sched.stats( Domain::FractureDeformation ).ticksExecuted == 2 );

	// Phase 5: DestructionSystemConfig::loadDefaultConfig() + CombatImpactEvent::modality mapping
	{
		engine::core::ConfigRegistry cfgReg{};
		auto dCfgRes = DestructionSystemConfig::loadDefaultConfig( cfgReg );
		assert( dCfgRes );
		const DestructionSystemConfig dDef{};
		assert(
			std::abs( dCfgRes.value()->style.debrisVelocityScale - dDef.style.debrisVelocityScale ) < 1e-6f &&
			dCfgRes.value()->debrisBudget.maxActiveRigidIslands == dDef.debrisBudget.maxActiveRigidIslands &&
			dCfgRes.value()->debrisBudget.maxDustEventsPerImpact == dDef.debrisBudget.maxDustEventsPerImpact );

		// Stand a masonry pillar at origin (half-width = 30 cm). Place an impact at x = 100 cm
		// (70 cm outside pillar surface: outside Blunt's 45 cm reach, inside Shockwave's 120 cm blast radius!).
		EventBus modBus;
		preRegisterCombatEvents( modBus );
		preRegisterDestructionEvents( modBus );
		DestructionWorld modWorld;
		assert( modWorld.addStructure( buildMasonryPillar( 88, V3{ 0.f, 0.f, 0.f }, 60.f, 320.f, 8, 303u ) ) );
		auto modCombatCur = modBus.subscribe<CombatImpactEvent>();
		auto modRigidCur = modBus.subscribe<RigidContactEvent>();
		auto modBreachCur = modBus.subscribe<StructureBreachedEvent>();
		uint64_t modHandled = 0;
		const DestructionTickBinding modBind{ &modWorld, &modCombatCur, &modRigidCur,
											  &dStyle,	 &dBudget,		&modHandled };
		auto fracEff = makeFractureTickEffect( modBind );
		const EventRuntime modRt{ &modBus, 1000, domainId( Domain::FractureDeformation ), 0 };
		const engine::tick::TickClockView clockView{};
		const engine::tick::TickEnv modEnv = fx::makeEnv( clockView, modRt );

		// (A) Blunt CombatImpactEvent at 70 cm offset -> 0 breaches (Blunt reach is 45 cm)
		CombatImpactEvent bluntEv{};
		bluntEv.worldPosCm[0] = 100.f;
		bluntEv.worldPosCm[1] = 0.f;
		bluntEv.worldPosCm[2] = 120.f;
		bluntEv.normal[0] = -1.f;
		bluntEv.impulseNs = 3500.f;
		bluntEv.energyJ = 2500.f;
		bluntEv.modality = static_cast<uint8_t>( HitModality::Blunt );
		modBus.publishImmediate( 1000, domainId( Domain::InputControl ), bluntEv );
		assert( fracEff.run( modEnv ) );
		modBus.flush();
		assert( modHandled == 1 && modBus.drain( modBreachCur ).empty() );

		// (B) RigidContactEvent at same 70 cm offset -> stays Blunt, 0 breaches
		RigidContactEvent rigidEv{};
		rigidEv.worldPosCm[0] = 100.f;
		rigidEv.worldPosCm[1] = 0.f;
		rigidEv.worldPosCm[2] = 120.f;
		rigidEv.normal[0] = -1.f;
		rigidEv.impulseNs = 3500.f;
		rigidEv.energyJ = 2500.f;
		modBus.publishImmediate( 2000, domainId( Domain::RigidPhysics ), rigidEv );
		assert( fracEff.run( modEnv ) );
		modBus.flush();
		assert( modHandled == 2 && modBus.drain( modBreachCur ).empty() );

		// (C) Shockwave CombatImpactEvent at same 70 cm offset -> mapped to HitModality::Shockwave, breaches!
		CombatImpactEvent blastEv = bluntEv;
		blastEv.modality = static_cast<uint8_t>( HitModality::Shockwave );
		modBus.publishImmediate( 3000, domainId( Domain::InputControl ), blastEv );
		assert( fracEff.run( modEnv ) );
		modBus.flush();
		assert( modHandled == 3 && !modBus.drain( modBreachCur ).empty() );

		// (D) emitStrikeEventsEffect propagates strike.modality into CombatImpactEvent::modality
		StrikeInput blastStrike{};
		blastStrike.modality = HitModality::Shockwave;
		blastStrike.worldPosCm = V3{ 100.f, 0.f, 120.f };
		blastStrike.impactNormal = V3{ -1.f, 0.f, 0.f };
		StrikeResolution dummyRes{};
		dummyRes.energy.inputJ = 500.f;
		auto verifyCur = modBus.subscribe<CombatImpactEvent>();
		assert( emitStrikeEventsEffect( Entity{}, blastStrike, dummyRes ).run( modRt ) );
		modBus.flush();
		const auto emitted = modBus.drain( verifyCur );
		assert( emitted.size() == 1 &&
				emitted[0].payload.modality == static_cast<uint8_t>( HitModality::Shockwave ) );
	}

	std::printf( "[PASS] 0 Hz EventDriven FractureDeformation (0 idle CPU) & falling debris combat impact\n" );
}

// ============================================================================
// 7. Cases + MarkExpiry Pool-Growth UAF Negative-Control Test
// ============================================================================
void testCasesMarkExpiryPoolGrowthNoUaf() {
	namespace imp = orra::impact;

	// 7A. Direct MarkExpiry handle stability across std::vector<Alarm> reallocation & owner destruction
	{
		std::vector<imp::MarkExpiry::Alarm> alarms;
		alarms.reserve( 4 );
		imp::MarkExpiry expiry;
		expiry.reserve( 128 );

		for ( uint32_t k = 0; k < 4; ++k ) {
			alarms.emplace_back();
			const bool armed = expiry.arm( alarms.back(), 100u + k, 50.0 + double( 3u - k ) * 10.0 );
			assert( armed && alarms.back().armed() );
		}
		// Force multiple std::vector<Alarm> reallocations (4 -> 8 -> 16 -> 32 -> 64 -> 128) while armed!
		for ( uint32_t k = 4; k < 100; ++k ) {
			alarms.emplace_back();
			assert( expiry.arm( alarms.back(), 100u + k, 100.0 + double( k ) ) );
		}
		for ( uint32_t k = 0; k < 100; ++k )
			assert( alarms[k].armed() );
		// Cancel half of the relocated pre-growth and post-growth alarms cleanly
		assert( expiry.cancel( alarms[1] ) && !alarms[1].armed() );
		assert( expiry.cancel( alarms[3] ) && !alarms[3].armed() );
		assert( expiry.due( 50.0 ) == 0u );	  // id 103 was at 50.0 and cancelled
		assert( expiry.due( 60.0 ) == 102u ); // id 102 at 60.0 survived reallocation
		assert( expiry.cancel( alarms[2] ) );
		assert( expiry.due( 79.9 ) == 0u );
		assert( expiry.due( 80.0 ) == 100u ); // id 100 at 80.0 survived reallocation

		// Destroying MarkExpiry before surviving Alarm must disarm safely with zero UAF
		imp::MarkExpiry::Alarm survivor;
		{
			imp::MarkExpiry temp;
			temp.reserve( 4 );
			assert( temp.arm( survivor, 777u, 12.5 ) && survivor.armed() );
		}
		assert( !survivor.armed() );
	}

	// 7B. Full Cases::pool reallocation stress while MarkExpiry alarms & suspended MarkTime are live!
	Registry world;
	auto admit = [&]( uint32_t id ) {
		const Entity e = world.create();
		assert( world.bind( id, e ) );
		imp::attachContact( world, e, id );
		return e;
	};
	admit( imp::nell );
	constexpr uint32_t kSeedActor = 4207u;
	const Entity seedEnt = admit( kSeedActor );

	imp::Cases seedCases;
	imp::ContactBook book;
	imp::Events evs;
	const imp::Hit h{ 1,
					  imp::nell,
					  kSeedActor,
					  { imp::Object::Stone, imp::Action::Strike, 2, { 3, 3 } },
					  { {}, { 1, 0, 0 }, { 8, 0, 0 } },
					  { {}, { 1, 0, 0 }, 0 } };
	const auto write = imp::prepare( world, seedCases.get( kSeedActor ), h, { imp::Medium::Iron, 10 } );
	assert( write && write.value().effective() );
	auto& seedRecip = seedCases.open( kSeedActor, seedEnt );
	assert( write.value().publish( world, seedRecip, evs ) && evs.size() == 1u );
	assert( world.destroy( seedEnt ) );

	auto stepCases = [&]( imp::Cases& c, float dt ) {
		c.advance( dt, []( uint32_t, orra::combat::AnchorResponse& ) { assert( false ); }, book, &world, {}, {},
				   {} );
	};
	stepCases( seedCases, 60.f );
	const auto settled = seedCases.get( kSeedActor ).snapshot();
	assert( !settled.parts[0].changing() && settled.parts[0].integrityLoss > 0 );
	assert( settled.surface.front().active() && std::fabs( settled.surface.front().age - 60.f ) < 1.e-3f );

	// Open 6 initial actors (pool capacity = 8) with staggered initial mark ages -> distinct deadlines!
	imp::Cases cases;
	constexpr uint32_t kBaseActor = 5000u;
	const float initAges[6] = { 60.f, 360.f, 660.f, 960.f, 1260.f, 1500.f };
	for ( uint32_t k = 0; k < 6u; ++k ) {
		auto snap = settled;
		snap.surface.front().age = initAges[k];
		cases.open( kBaseActor + k, {} ).wounds = imp::Injuries( snap );
	}
	// Advance 60 s -> all 6 rows park & arm alarms inside MarkExpiry::heap while pool.capacity() == 8!
	stepCases( cases, 60.f );
	assert( cases.size() == 6u && cases.pending() == 0u );

	float elapsed = 60.f;
	for ( uint32_t k = 0; k < 6u; ++k ) {
		const float age = cases.get( kBaseActor + k ).marks().front().age;
		assert( std::fabs( age - ( initAges[k] + elapsed ) ) < 1.e-2f );
	}

	// Force 4 consecutive pool reallocations (8 -> 16 -> 32 -> 64 -> 128) while the 6 alarms are armed,
	// advancing mark clocks after each growth wave to catch any dangling Alarm* or unbound MarkTime!
	const uint32_t waveEnds[4] = { 20u, 40u, 72u, 110u };
	uint32_t nextExtra = 10u;
	for ( uint32_t w = 0; w < 4u; ++w ) {
		for ( ; nextExtra < waveEnds[w]; ++nextExtra ) {
			auto snap = settled;
			snap.surface.front().age = 60.f + float( nextExtra % 5u ) * 300.f;
			cases.open( kBaseActor + nextExtra, {} ).wounds = imp::Injuries( snap );
		}
		stepCases( cases, 30.f );
		elapsed += 30.f;
		assert( cases.pending() == 0u );
		for ( uint32_t k = 0; k < 6u; ++k ) {
			const float expected = std::min( 1800.f, initAges[k] + elapsed );
			const float age = cases.get( kBaseActor + k ).marks().front().age;
			assert( std::fabs( age - expected ) < 1.e-2f );
		}
	}
	assert( cases.size() == 6u + ( 110u - 10u ) );

	// Clone Cases while 106 relocated alarms are armed, then test O(1) dismiss on BOTH parked & hot rows!
	imp::Cases shadow = cases;
	assert( shadow.digest() == cases.digest() );

	// Dismiss pre-reallocation parked actor kBaseActor + 1 (exercises unschedule on relocated handle)
	cases.dismiss( kBaseActor + 1u );
	shadow.dismiss( kBaseActor + 1u );
	assert( shadow.digest() == cases.digest() );

	// Open two hot actors and dismiss the first while hot (exercises O(1) hotIndex swap-and-pop)
	for ( imp::Cases* c : { &cases, &shadow } ) {
		auto sHot = settled;
		sHot.surface.front().age = 120.f;
		c->open( kBaseActor + 500u, {} ).wounds = imp::Injuries( sHot );
		c->open( kBaseActor + 501u, {} ).wounds = imp::Injuries( sHot );
		c->dismiss( kBaseActor + 500u );
	}
	assert( cases.pending() == 1u && shadow.pending() == 1u );
	assert( shadow.digest() == cases.digest() );

	// Force one more pool reallocation (128 -> 256) on both original and shadow!
	for ( uint32_t j = 0; j < 60u; ++j ) {
		auto snap = settled;
		snap.surface.front().age = 180.f + float( j % 4u ) * 300.f;
		cases.open( kBaseActor + 600u + j, {} ).wounds = imp::Injuries( snap );
		shadow.open( kBaseActor + 600u + j, {} ).wounds = imp::Injuries( snap );
	}

	// Advance time cleanly across EVERY single armed deadline through 1800 s saturation!
	for ( int step = 0; step < 16; ++step ) {
		stepCases( cases, 120.f );
		stepCases( shadow, 120.f );
		elapsed += 120.f;
		assert( cases.pending() == 0u );
		assert( cases.digest() == shadow.digest() );
		for ( uint32_t k = 0; k < 6u; ++k ) {
			if ( k == 1u )
				continue; // dismissed
			const float expected = std::min( 1800.f, initAges[k] + elapsed );
			const float age = cases.get( kBaseActor + k ).marks().front().age;
			assert( std::fabs( age - expected ) < 1.e-2f );
		}
	}

	// All surviving original actors saturated cleanly to 1800 s with zero UAF / stale slots
	for ( uint32_t k = 0; k < 6u; ++k ) {
		if ( k == 1u )
			continue;
		assert( std::fabs( cases.get( kBaseActor + k ).marks().front().age - 1800.f ) < 1.e-3f );
	}
	assert( cases.digest() == shadow.digest() );

	// Re-open earliest pre-reallocation actor cleanly after full expiry & multiple pool reallocations
	const Entity reborn = admit( kBaseActor );
	stepCases( cases, SimulationTick );
	stepCases( shadow, SimulationTick );
	assert( cases.get( kBaseActor ).vitals().life > settled.vitals.life );
	assert( cases.digest() == shadow.digest() );
	assert( world.destroy( reborn ) );

	std::printf( "[PASS] Cases + MarkExpiry pool-growth UAF negative control & O(1) dismiss/advance\n" );
}

// ============================================================================
// 8. 4-Wide ARM64 NEON SoA vs Scalar Parity Across All Modalities, Guards & Remainders
// ============================================================================
bool nearScalarNeon( float a, float b, float tol = 1.e-4f ) noexcept {
	const float diff = std::fabs( a - b );
	const float scale = std::max( { 1.f, std::fabs( a ), std::fabs( b ) } );
	return diff <= tol * scale;
}

void assertStrikeResolutionParity( const StrikeResolution& ref, const StrikeResolution& got ) {
	assert( ref.defense == got.defense );
	assert( ref.contactBladeZone == got.contactBladeZone );
	assert( ref.modality == got.modality );
	assert( ref.hitZone == got.hitZone );
	assert( ref.defenderGuardBrokenAfterTurn == got.defenderGuardBrokenAfterTurn );
	assert( ref.lostFooting == got.lostFooting );
	assert( ref.corneredCrushTriggered == got.corneredCrushTriggered );
	assert( ref.wallReboundTriggered == got.wallReboundTriggered );
	assert( ref.shouldDetachLimb == got.shouldDetachLimb );
	assert( ref.fatalTrauma == got.fatalTrauma );
	assert( ref.hasSurfaceDisturbance == got.hasSurfaceDisturbance );
	assert( ref.disturbanceMedium == got.disturbanceMedium );

	assert( nearScalarNeon( ref.bladeContactFraction, got.bladeContactFraction ) );
	assert( nearScalarNeon( ref.incidentAngleRad, got.incidentAngleRad ) );
	assert( nearScalarNeon( ref.edgeAlignmentCos, got.edgeAlignmentCos ) );
	assert( nearScalarNeon( ref.slicePushRatio, got.slicePushRatio ) );
	assert( nearScalarNeon( ref.tipPressureMPa, got.tipPressureMPa ) );
	assert( nearScalarNeon( ref.handPercussionFactor, got.handPercussionFactor ) );

	assert( nearScalarNeon( ref.energy.inputJ, got.energy.inputJ ) );
	assert( nearScalarNeon( ref.energy.elasticReflectedJ, got.energy.elasticReflectedJ ) );
	assert( nearScalarNeon( ref.energy.guardDeflectWorkJ, got.energy.guardDeflectWorkJ ) );
	assert( nearScalarNeon( ref.energy.plasticArmorJ, got.energy.plasticArmorJ ) );
	assert( nearScalarNeon( ref.energy.cutWorkJ, got.energy.cutWorkJ ) );
	assert( nearScalarNeon( ref.energy.paddingDampedJ, got.energy.paddingDampedJ ) );
	assert( nearScalarNeon( ref.energy.tissueTraumaJ, got.energy.tissueTraumaJ ) );
	assert( nearScalarNeon( ref.energy.weaponVibrationJ, got.energy.weaponVibrationJ ) );
	assert( nearScalarNeon( ref.energy.recoilKineticJ, got.energy.recoilKineticJ ) );
	assert( nearScalarNeon( ref.energy.environmentalCrushJ, got.energy.environmentalCrushJ ) );
	assert( nearScalarNeon( ref.energy.residualUnassignedJ, got.energy.residualUnassignedJ ) );
	assert( got.energy.conservedErrorJ() < 1.e-3f );

	assert( nearScalarNeon( ref.physicalDamage, got.physicalDamage ) );
	for ( size_t k = 0; k < ArmorTissueStack::kLayerCount; ++k )
		assert( nearScalarNeon( ref.armorWearDelta[k], got.armorWearDelta[k] ) );
	assert( nearScalarNeon( ref.limbDisabilityDelta, got.limbDisabilityDelta ) );
	assert( nearScalarNeon( ref.bleedRatePerSec, got.bleedRatePerSec ) );
	assert( nearScalarNeon( ref.thermalLoadC, got.thermalLoadC ) );
	assert( nearScalarNeon( ref.acousticStunSec, got.acousticStunSec ) );
	assert( nearScalarNeon( ref.weaponEdgeWearDelta, got.weaponEdgeWearDelta ) );
	assert( nearScalarNeon( ref.weaponHarmonicAmp, got.weaponHarmonicAmp ) );
	assert( nearScalarNeon( ref.defenderPostureDamage, got.defenderPostureDamage ) );
	assert( nearScalarNeon( ref.attackerPostureDamage, got.attackerPostureDamage ) );

	assert( nearScalarNeon( ref.defenderImpulseNs.x, got.defenderImpulseNs.x ) );
	assert( nearScalarNeon( ref.defenderImpulseNs.y, got.defenderImpulseNs.y ) );
	assert( nearScalarNeon( ref.defenderImpulseNs.z, got.defenderImpulseNs.z ) );
	assert( nearScalarNeon( ref.attackerRecoilImpulseNs.x, got.attackerRecoilImpulseNs.x ) );
	assert( nearScalarNeon( ref.attackerRecoilImpulseNs.y, got.attackerRecoilImpulseNs.y ) );
	assert( nearScalarNeon( ref.attackerRecoilImpulseNs.z, got.attackerRecoilImpulseNs.z ) );
	assert( nearScalarNeon( ref.slipDistanceCm, got.slipDistanceCm ) );
	assert( nearScalarNeon( ref.disturbanceEnergyJ, got.disturbanceEnergyJ ) );
	assert( nearScalarNeon( ref.disturbanceRadiusCm, got.disturbanceRadiusCm ) );

	assert( nearScalarNeon( ref.hitstopSeconds, got.hitstopSeconds ) );
	assert( nearScalarNeon( ref.stylizedKnockbackImpulseNs.x, got.stylizedKnockbackImpulseNs.x ) );
	assert( nearScalarNeon( ref.stylizedKnockbackImpulseNs.y, got.stylizedKnockbackImpulseNs.y ) );
	assert( nearScalarNeon( ref.stylizedKnockbackImpulseNs.z, got.stylizedKnockbackImpulseNs.z ) );
	assert( nearScalarNeon( ref.stylizedAttackerRecoilNs.x, got.stylizedAttackerRecoilNs.x ) );
	assert( nearScalarNeon( ref.stylizedAttackerRecoilNs.y, got.stylizedAttackerRecoilNs.y ) );
	assert( nearScalarNeon( ref.stylizedAttackerRecoilNs.z, got.stylizedAttackerRecoilNs.z ) );
	assert( nearScalarNeon( ref.parrySparkIntensity, got.parrySparkIntensity ) );
	assert( nearScalarNeon( ref.parryShockwaveRadiusCm, got.parryShockwaveRadiusCm ) );
	assert( nearScalarNeon( ref.staggerArcMultiplier, got.staggerArcMultiplier ) );
	assert( nearScalarNeon( ref.cameraShakeIntensity, got.cameraShakeIntensity ) );
}

void testNeonBatchSoAParity() {
	const ArmorTissueStack stacks[4] = {
		ArmorTissueStack::unarmoredFlesh(),
		ArmorTissueStack::lightTailoredCoat(),
		ArmorTissueStack::mailAndGambeson(),
		ArmorTissueStack::plateKnight(),
	};

	EnvironmentContactContext envs[5]{};
	envs[0] = EnvironmentContactContext{}; // Dry stone
	envs[1].footing = FootingSurface::WetCobble;
	envs[1].surfaceWetness = 0.75f;
	envs[1].medium = EnvironmentMedium::WaterPuddle;
	envs[1].mediumDepthCm = 6.f;
	envs[2].footing = FootingSurface::Ice;
	envs[2].surfaceWetness = 0.4f;
	envs[2].defenderBackWallDistanceCm = 12.f;
	envs[2].defenderBackWallNormal = V3{ -1.f, 0.f, 0.f }; // Back-wall crush
	envs[3].footing = FootingSurface::DryStone;
	envs[3].attackerWallDistanceCm = 18.f;
	envs[3].attackerWallNormal = V3{ -1.f, 0.f, 0.f }; // Tight alley wall rebound!
	envs[4].footing = FootingSurface::Airborne;
	envs[4].medium = EnvironmentMedium::DeepSnow;
	envs[4].mediumDepthCm = 12.f;

	const StylizationProfile styles[3] = {
		StylizationProfile::realismDefault(),
		StylizationProfile::cinematicAction(),
		StylizationProfile::stylizedAnime(),
	};

	const WeaponProfile weapons[4] = {
		WeaponProfile::armingSword(),
		WeaponProfile::rapier(),
		WeaponProfile::longsword(),
		WeaponProfile::warhammer(),
	};

	// Build a rich deterministic scenario generator hitting all 8 modalities & all 7 DefenseOutcomes!
	auto makeCase = [&]( uint32_t idx, StrikeInput& s, GuardGeometryState& g ) {
		s = StrikeInput{};
		g = GuardGeometryState{};
		s.modality = static_cast<HitModality>( idx & 7u );
		s.hitZone = static_cast<HitZone>( idx % 13u );
		s.worldPosCm = V3{ 100.f + float( idx ), 0.f, 120.f };
		s.impactNormal = V3{ -1.f, 0.f, 0.f };
		s.incomingVelMps = ( s.modality == HitModality::Thrust && ( idx % 3u == 0u ) )
							   ? V3{ 5.5f, 11.0f, 0.f } // Oblique plate glacis deflect
							   : V3{ 11.5f + float( idx % 5u ), 1.5f * float( int( idx % 3u ) - 1 ), -0.5f };
		s.bladeEdgeDir = ( idx % 7u == 0u ) ? V3{ 0.f, 1.f, 0.f } : V3{ 0.96f, 0.28f, 0.f };
		s.tangentialDrawMps = ( s.modality == HitModality::Cut ) ? float( ( idx % 4u ) * 3u ) : 0.f;
		s.contactDurationSec = 0.005f;
		s.contactAreaCm2 = 16.f + float( idx % 3u ) * 4.f;
		s.impactHeightCm = 40.f + float( idx % 5u ) * 25.f;
		s.explicitEnergyJ = ( idx == 19u ) ? 0.f : ( ( idx % 11u == 0u ) ? 130.f : -1.f );
		s.weapon = weapons[idx & 3u];
		s.blastOverpressurePa = 42000.f + float( idx % 4u ) * 18000.f;
		s.blastPositivePhaseSec = 0.015f;
		s.blastDecayB = ( idx % 3u == 0u ) ? 0.12f : ( 0.8f + float( idx % 4u ) * 0.5f );
		s.thermalFluxWm2 = 70000.f + float( idx % 3u ) * 25000.f;
		s.acousticPressurePa = 8000.f + float( idx % 5u ) * 4000.f;

		// Cycle all guard states so Unblocked, PerfectDeflect, TimedParry, SolidBlock,
		// GlancingDeflect, and GuardBreak are all exercised!
		const uint32_t gMode = idx % 6u;
		g.active = ( gMode != 0u );
		g.guardNormal = ( gMode == 4u ) ? safeNormalize( V3{ -0.45f, 0.89f, 0.f } ) : V3{ -1.f, 0.f, 0.f };
		g.bladeContactFraction = ( gMode == 5u ) ? 0.92f : ( gMode == 1u ? 0.67f : 0.30f );
		g.timingDeltaSec = ( gMode == 1u ) ? 0.02f : ( gMode == 2u ? 0.09f : 0.35f );
		g.postureReserve = ( gMode == 5u ) ? 4.f : 120.f;
		g.armCapacity = 1.f;
		g.weapon = WeaponProfile::armingSword();
	};

	uint32_t seenDefenseMask = 0u;
	uint32_t seenModalityMask = 0u;

	// 8A. Remainder & length sweep N = 0 .. 37 across mixed modalities + zero-alloc guard!
	StrikeBatchSoA strikes;
	GuardBatchSoA guards;
	StrikeResultBatchSoA batchOut;
	strikes.reserve( 64u );
	guards.reserve( 64u );
	batchOut.resize( 64u );

	for ( uint32_t n = 0; n <= 37u; ++n ) {
		strikes.clear();
		guards.clear();
		for ( uint32_t i = 0; i < n; ++i ) {
			StrikeInput s{};
			GuardGeometryState g{};
			makeCase( i, s, g );
			strikes.push( s );
			guards.push( g );
		}
		const auto& stack = stacks[n & 3u];
		const auto& env = envs[n % 5u];
		const auto& style = styles[n % 3u];

		gAllocCalls = 0u;
		const auto br = resolveStrikeBatchSoA( strikes, guards, stack, env, batchOut, style );
		assert( br );
		assert( gAllocCalls == 0u );
		assert( batchOut.count == n && batchOut.invalidCount == 0u );

		for ( uint32_t i = 0; i < n; ++i ) {
			assert( batchOut.valid[i] == 1u );
			const StrikeInput s = strikes.extract( i );
			const GuardGeometryState g = guards.extract( i );
			StrikeResolution scalarRes{};
			const auto sr = resolveStrikeDirectInto( s, g, stack, env, scalarRes, style );
			assert( sr );
			const StrikeResolution neonRes = batchOut.extract( i );
			assertStrikeResolutionParity( scalarRes, neonRes );
			seenDefenseMask |= ( 1u << static_cast<uint32_t>( neonRes.defense ) );
			seenModalityMask |= ( 1u << static_cast<uint32_t>( neonRes.modality ) );
		}
	}
	assert( seenModalityMask == 0xFFu ); // All 8 modalities verified!
	assert( seenDefenseMask == 0x7Fu ); // All 7 DefenseOutcomes verified (incl. WallRebound & GlancingDeflect)!

	// 8B. Homogeneous contiguous 4-wide fast-path test for every single modality (8 strikes each)
	for ( uint32_t m = 0; m < 8u; ++m ) {
		strikes.clear();
		guards.clear();
		for ( uint32_t i = 0; i < 8u; ++i ) {
			StrikeInput s{};
			GuardGeometryState g{};
			makeCase( i * 8u + m, s, g );
			s.modality = static_cast<HitModality>( m );
			strikes.push( s );
			guards.push( g );
		}
		gAllocCalls = 0u;
		const auto br = resolveStrikeBatchSoA( strikes, guards, stacks[3], envs[1], batchOut, styles[1] );
		assert( br && gAllocCalls == 0u && batchOut.invalidCount == 0u );
		for ( uint32_t i = 0; i < 8u; ++i ) {
			StrikeResolution scalarRes{};
			assert( resolveStrikeDirectInto( strikes.extract( i ), guards.extract( i ), stacks[3], envs[1],
											 scalarRes, styles[1] ) );
			assertStrikeResolutionParity( scalarRes, batchOut.extract( i ) );
		}
	}

	// 8C. Per-lane & batch-level negative controls inside resolveStrikeBatchSoA
	strikes.clear();
	guards.clear();
	for ( uint32_t i = 0; i < 6u; ++i ) {
		StrikeInput s{};
		GuardGeometryState g{};
		makeCase( i, s, g );
		if ( i == 1u )
			s.incomingVelMps.x = std::numeric_limits<float>::quiet_NaN();
		else if ( i == 2u )
			s.explicitEnergyJ = -25.f;
		else if ( i == 3u )
			s.impactNormal = V3{ 0.f, 0.f, 0.f };
		else if ( i == 4u )
			s.weapon.massKg = 0.f;
		strikes.push( s );
		guards.push( g );
	}
	const auto negRes = resolveStrikeBatchSoA( strikes, guards, stacks[1], envs[0], batchOut, styles[0] );
	assert( negRes );
	assert( batchOut.invalidCount == 4u );
	assert( batchOut.valid[0] == 1u && batchOut.valid[5] == 1u );
	assert( batchOut.valid[1] == 0u && batchOut.errorCode[1] == uint8_t( CombatError::NonFiniteVector ) );
	assert( batchOut.valid[2] == 0u && batchOut.errorCode[2] == uint8_t( CombatError::NegativeEnergy ) );
	assert( batchOut.valid[3] == 0u && batchOut.errorCode[3] == uint8_t( CombatError::InvalidNormal ) );
	assert( batchOut.valid[4] == 0u && batchOut.errorCode[4] == uint8_t( CombatError::InvalidWeapon ) );

	StylizationProfile badStyle = styles[0];
	badStyle.hitstopScale = -1.f;
	const auto badStyleRes = resolveStrikeBatchSoA( strikes, guards, stacks[1], envs[0], batchOut, badStyle );
	assert( !badStyleRes && badStyleRes.error() == CombatError::InvalidStylization );

	std::printf(
		"[PASS] 4-wide ARM64 NEON SoA vs scalar parity (all 8 modalities, 7 defenses, N=0..37, 0 allocs)\n" );
}

// ============================================================================
// 9. Decima StructuralTopologyResource + StructuralInstanceState Parity & Zero-Alloc World
// ============================================================================
void assertFractureResultExact( const FractureResult& a, const FractureResult& b ) {
	assert( a.structureId == b.structureId );
	assert( a.brokenBonds == b.brokenBonds );
	assert( a.yieldedBonds == b.yieldedBonds );
	assert( a.fatiguedBonds == b.fatiguedBonds );
	assert( a.cantileverCollapseBonds == b.cantileverCollapseBonds );
	assert( a.detachedCells == b.detachedCells );
	assert( a.detachedIslandCount == b.detachedIslandCount );
	assert( a.dustEventCount == b.dustEventCount );
	assert( a.breached == b.breached );
	assert( std::fabs( a.inputEnergyJ - b.inputEnergyJ ) < 1.e-5f );
	assert( std::fabs( a.fractureWorkJ - b.fractureWorkJ ) < 1.e-4f );
	assert( std::fabs( a.plasticWorkJ - b.plasticWorkJ ) < 1.e-4f );
	assert( std::fabs( a.dustWorkJ - b.dustWorkJ ) < 1.e-4f );
	assert( std::fabs( a.debrisKineticJ - b.debrisKineticJ ) < 1.e-4f );
	assert( std::fabs( a.breachEvent.openingAreaM2 - b.breachEvent.openingAreaM2 ) < 1.e-5f );
	assert( std::fabs( a.breachEvent.shelterLossDelta - b.breachEvent.shelterLossDelta ) < 1.e-5f );
	assert( std::fabs( a.breachEvent.gasVentilationDelta - b.breachEvent.gasVentilationDelta ) < 1.e-5f );
	for ( uint16_t k = 0; k < a.detachedIslandCount; ++k ) {
		const auto& ia = a.detachedIslands[k];
		const auto& ib = b.detachedIslands[k];
		assert( ia.islandId == ib.islandId && ia.cellCount == ib.cellCount && ia.lodTier == ib.lodTier );
		assert( std::fabs( ia.massKg - ib.massKg ) < 1.e-4f );
		for ( int c = 0; c < 3; ++c ) {
			assert( std::fabs( ia.worldPosCm[c] - ib.worldPosCm[c] ) < 1.e-4f );
			assert( std::fabs( ia.linearVelMps[c] - ib.linearVelMps[c] ) < 1.e-4f );
			assert( std::fabs( ia.angularVelRadS[c] - ib.angularVelRadS[c] ) < 1.e-4f );
			assert( std::fabs( ia.inertiaDiagKgM2[c] - ib.inertiaDiagKgM2[c] ) < 1.e-4f );
		}
	}
	for ( uint16_t k = 0; k < a.detachedCells; ++k ) {
		assert( a.detachedCellMotion[k].cellIndex == b.detachedCellMotion[k].cellIndex );
		assert( a.detachedCellMotion[k].islandId == b.detachedCellMotion[k].islandId );
		assert( simd_length( a.detachedCellMotion[k].linearVelMps - b.detachedCellMotion[k].linearVelMps ) <
				1.e-4f );
		assert( simd_length( a.detachedCellMotion[k].angularVelRadS - b.detachedCellMotion[k].angularVelRadS ) <
				1.e-4f );
	}
}

void testTopologyResourceInstanceParity() {
	FractureResult outSplit{};

	// 9A. Stone Archway: compact < 1 KiB active working set, exact parity & repeated resetFromTopology reuse
	auto archRef = buildStoneArchway( 201, V3{ 500.f, 0.f, 0.f } );
	archRef.setPose( V3{ 500.f, 25.f, 0.f }, 0.7f );
	const StructuralTopologyResource archTopo = StructuralTopologyResource::fromStructure( archRef );
	StructuralInstanceState archInst{};
	archInst.bindFromStructure( archTopo, archRef );
	assert( archInst.activeWorkingSetBytes() < 1024u );
	assert( archInst.checkStaticEquilibrium() == 0u );

	StructuralImpact archSmash{};
	archSmash.worldPosCm = archRef.toWorldPoint( V3{ 120.f, 0.f, 137.5f } );
	archSmash.normal = archRef.toWorldDir( V3{ -1.f, 0.f, 0.f } );
	archSmash.impulseNs = archRef.toWorldDir( V3{ 1650.f, 0.f, 0.f } );
	archSmash.energyJ = 1100.f;
	archSmash.modality = HitModality::Blunt;

	const auto rRefArch = archRef.applyImpact( archSmash );
	assert( rRefArch );
	gAllocCalls = 0u;
	const auto rSplitArch = archInst.applyImpactInto( archSmash, outSplit );
	assert( rSplitArch && gAllocCalls == 0u );
	assertFractureResultExact( rRefArch.value(), outSplit );
	assert( archInst.intactCellCount() == archRef.intactCellCount() );
	assert( archInst.intactBondCount() == archRef.intactBondCount() );

	// Repeated resetFromTopology reuse must reproduce identical fracture with zero heap allocations!
	gAllocCalls = 0u;
	archInst.resetFromTopology( archTopo );
	FractureResult outReuse{};
	assert( archInst.applyImpactInto( archSmash, outReuse ) && gAllocCalls == 0u );
	assertFractureResultExact( rRefArch.value(), outReuse );

	// 9B. Multi-hit Masonry Pillar fatigue parity
	auto pilRef = buildMasonryPillar( 202, V3{ 0.f, 0.f, 0.f } );
	const auto pilTopo = StructuralTopologyResource::fromStructure( pilRef );
	StructuralInstanceState pilInst{};
	pilInst.bindFromStructure( pilTopo, pilRef );
	StructuralImpact pilHit{ V3{ 0.f, 0.f, 140.f }, V3{ -1.f, 0.f, 0.f }, V3{ 340.f, 0.f, 0.f }, 60.f, 120.f,
							 HitModality::Blunt };
	for ( int k = 0; k < 10; ++k ) {
		const auto rr = pilRef.applyImpact( pilHit );
		assert( rr && pilInst.applyImpactInto( pilHit, outSplit ) );
		assertFractureResultExact( rr.value(), outSplit );
		assert( pilInst.intactBondCount() == pilRef.intactBondCount() );
	}

	// 9C. Cast/Wrought Iron Balustrade multi-hit ductile yielding -> ultimate tear parity
	auto ironRef = buildCastIronBalustrade( 203, V3{ 1500.f, 0.f, 0.f } );
	const auto ironTopo = StructuralTopologyResource::fromStructure( ironRef );
	StructuralInstanceState ironInst{};
	ironInst.bindFromStructure( ironTopo, ironRef );
	StructuralImpact ironHit{
		V3{ 1475.f, 0.f, 102.f }, V3{ 0.f, -1.f, 0.f }, V3{ 0.f, 240.f, 0.f }, 420.f, 120.f,
		HitModality::Blunt };
	for ( int k = 0; k < 6; ++k ) {
		const auto rr = ironRef.applyImpact( ironHit );
		assert( rr && ironInst.applyImpactInto( ironHit, outSplit ) );
		assertFractureResultExact( rr.value(), outSplit );
	}

	// 9D. Timber Gallery 3-post cantilever collapse parity
	auto galRef = buildTimberGallery( 204, V3{ 1000.f, 0.f, 0.f } );
	const auto galTopo = StructuralTopologyResource::fromStructure( galRef );
	StructuralInstanceState galInst{};
	galInst.bindFromStructure( galTopo, galRef );
	const float postXs[3] = { -100.f, 0.f, 100.f };
	for ( int p = 0; p < 3; ++p ) {
		StructuralImpact cutPost{ V3{ 1000.f + postXs[p], 180.f, 115.f },
								  V3{ 0.f, -1.f, 0.f },
								  V3{ 0.f, 1800.f, 0.f },
								  950.f,
								  120.f,
								  HitModality::Blunt };
		const auto rr = galRef.applyImpact( cutPost );
		assert( rr && galInst.applyImpactInto( cutPost, outSplit ) );
		assertFractureResultExact( rr.value(), outSplit );
	}

	// 9E. Leaded Glass Window spiderweb shatter parity + DestructionWorld zero-alloc dispatch
	auto winRef = buildLeadedGlassWindow( 205, V3{ 2000.f, 0.f, 0.f } );
	const auto winTopo = StructuralTopologyResource::fromStructure( winRef );
	StructuralInstanceState winInst{};
	winInst.bindFromStructure( winTopo, winRef );
	StructuralImpact glassHit{ V3{ 2000.f, 0.f, 95.f }, V3{ 0.f, -1.f, 0.f }, V3{ 0.f, 55.f, 0.f }, 65.f, 120.f,
							   HitModality::Blunt };
	const auto rrWin = winRef.applyImpact( glassHit, DestructionStyle::stylizedAnime() );
	assert( rrWin && winInst.applyImpactInto( glassHit, outSplit, DestructionStyle::stylizedAnime() ) );
	assertFractureResultExact( rrWin.value(), outSplit );

	// 9F. Heap-backed DestructionWorld copy semantics + zero-allocation dispatchSpatialImpact hot path!
	EventBus bus;
	preRegisterDestructionEvents( bus );
	const EventRuntime rt{ &bus, 1000000ull, domainId( Domain::FractureDeformation ), 1u };
	DestructionWorld w1;
	assert( w1.addStructure( buildStoneArchway( 301, V3{ 0.f, 0.f, 0.f } ) ) );
	DestructionWorld w2 = w1; // Deep copy
	assert( w2.size() == 1u && w2.find( 301 ) != nullptr && w2.find( 301 ) != w1.find( 301 ) );

	StructuralImpact worldSmash{
		V3{ 120.f, 0.f, 137.5f }, V3{ -1.f, 0.f, 0.f }, V3{ 1650.f, 0.f, 0.f }, 1100.f, 120.f,
		HitModality::Blunt };
	gAllocCalls = 0u;
	const auto dispRes =
		w2.dispatchSpatialImpact( worldSmash, DestructionStyle::realismDefault(), DebrisLodBudget{}, rt );
	assert( dispRes && dispRes.value() > 0u );
	assert( gAllocCalls == 0u ); // 0 heap allocations on DestructionWorld hot path!

	std::printf( "[PASS] StructuralTopologyResource/InstanceState exact parity (< 1 KiB set) & 528 B "
				 "DestructionWorld\n" );
}

// ============================================================================
// 10. High-Throughput M5 Max CPU Benchmark (Scalar vs NEON Combat & Split Destruction)
// ============================================================================
void runCpuBenchmarks() {
	constexpr uint32_t kBatchSize = 1000u;
	constexpr uint32_t kCombatRepeats = 100u;
	constexpr uint32_t kDestructRepeats = 10u;

	const ArmorTissueStack plate = ArmorTissueStack::plateKnight();
	const EnvironmentContactContext wetEnv{ FootingSurface::WetCobble, 0.7f };
	const auto style = StylizationProfile::cinematicAction();

	// Prepare 1,000 mixed-modality strikes & guards for fair head-to-head Scalar vs NEON comparison
	std::vector<StrikeInput> scalarStrikes( kBatchSize );
	std::vector<GuardGeometryState> scalarGuards( kBatchSize );
	StrikeBatchSoA soaStrikes;
	GuardBatchSoA soaGuards;
	StrikeResultBatchSoA soaOut;
	soaStrikes.reserve( kBatchSize );
	soaGuards.reserve( kBatchSize );
	soaOut.resize( kBatchSize );

	StrikeBatchSoA mechStrikes;
	GuardBatchSoA mechGuards;
	StrikeResultBatchSoA mechOut;
	mechStrikes.reserve( kBatchSize );
	mechGuards.reserve( kBatchSize );
	mechOut.resize( kBatchSize );

	for ( uint32_t i = 0; i < kBatchSize; ++i ) {
		GuardGeometryState guard{};
		guard.active = ( ( i & 3u ) != 0u );
		guard.guardNormal = V3{ -1.f, 0.f, 0.f };
		guard.postureReserve = 85.f;
		guard.timingDeltaSec = ( ( i % 5u ) == 0u ) ? 0.025f : 0.35f;
		guard.bladeContactFraction = 0.25f + 0.65f * float( i & 7u ) / 7.f;

		StrikeInput strike{};
		strike.modality = static_cast<HitModality>( i & 7u );
		strike.hitZone = HitZone::Torso;
		strike.worldPosCm = V3{ 100.f, 0.f, 125.f };
		strike.impactNormal = V3{ -1.f, 0.f, 0.f };
		strike.incomingVelMps = V3{ 12.f, 2.f, -1.f };
		strike.bladeEdgeDir = V3{ 0.98f, 0.20f, 0.f };
		strike.tangentialDrawMps = 4.5f;
		strike.blastOverpressurePa = 48000.f;
		strike.thermalFluxWm2 = 65000.f;
		strike.acousticPressurePa = 12000.f;

		scalarStrikes[i] = strike;
		scalarGuards[i] = guard;
		soaStrikes.push( strike );
		soaGuards.push( guard );

		StrikeInput mech = strike;
		mech.modality = static_cast<HitModality>( i & 3u );
		mechStrikes.push( mech );
		mechGuards.push( guard );
	}
	const PreparedWeapon prepAtk = PreparedWeapon::from( scalarStrikes[0].weapon );
	const PreparedWeapon prepGrd = PreparedWeapon::from( scalarGuards[0].weapon );

	// Benchmark A1: Scalar resolveStrikeDirectInto (zero heap allocations!)
	StrikeResolution scalarOut{};
	double scalarChecksum = 0.0;
	gAllocCalls = 0u;
	const auto tScalar0 = std::chrono::steady_clock::now();
	for ( uint32_t rep = 0; rep < kCombatRepeats; ++rep ) {
		double sum = 0.0;
		for ( uint32_t i = 0; i < kBatchSize; ++i ) {
			const auto r = resolveStrikeDirectInto( scalarStrikes[i], scalarGuards[i], plate, wetEnv, scalarOut,
													style, 62.f, 0.24f, 140.f, &prepAtk, &prepGrd );
			assert( r );
			sum += double( scalarOut.physicalDamage + scalarOut.defenderPostureDamage );
		}
		scalarChecksum = sum;
	}
	const auto tScalar1 = std::chrono::steady_clock::now();
	assert( gAllocCalls == 0u );
	const double scalarNs =
		double( std::chrono::duration_cast<std::chrono::nanoseconds>( tScalar1 - tScalar0 ).count() ) /
		double( kBatchSize * kCombatRepeats );

	// Benchmark A2: 4-Wide ARM64 NEON resolveStrikeBatchSoA (mixed 8-modality batch, zero heap allocs!)
	double neonChecksum = 0.0;
	gAllocCalls = 0u;
	const auto tNeon0 = std::chrono::steady_clock::now();
	for ( uint32_t rep = 0; rep < kCombatRepeats; ++rep ) {
		const auto r = resolveStrikeBatchSoA( soaStrikes, soaGuards, plate, wetEnv, soaOut, style );
		assert( r );
		double sum = 0.0;
		for ( uint32_t i = 0; i < kBatchSize; ++i )
			sum += double( soaOut.physicalDamage[i] + soaOut.defenderPostureDamage[i] );
		neonChecksum = sum;
	}
	const auto tNeon1 = std::chrono::steady_clock::now();
	assert( gAllocCalls == 0u );
	const double neonNs =
		double( std::chrono::duration_cast<std::chrono::nanoseconds>( tNeon1 - tNeon0 ).count() ) /
		double( kBatchSize * kCombatRepeats );
	assert( scalarChecksum > 0.0 && std::fabs( neonChecksum - scalarChecksum ) < 0.25 );

	// Benchmark A3: 4-Wide ARM64 NEON resolveStrikeBatchSoA (mechanical Cut/Thrust/Blunt/Sweep fast path)
	double mechChecksum = 0.0;
	gAllocCalls = 0u;
	const auto tMech0 = std::chrono::steady_clock::now();
	for ( uint32_t rep = 0; rep < kCombatRepeats; ++rep ) {
		const auto r = resolveStrikeBatchSoA( mechStrikes, mechGuards, plate, wetEnv, mechOut, style );
		assert( r );
		double sum = 0.0;
		for ( uint32_t i = 0; i < kBatchSize; ++i )
			sum += double( mechOut.physicalDamage[i] + mechOut.defenderPostureDamage[i] );
		mechChecksum = sum;
	}
	const auto tMech1 = std::chrono::steady_clock::now();
	assert( gAllocCalls == 0u && mechChecksum > 0.0 );
	const double mechNs =
		double( std::chrono::duration_cast<std::chrono::nanoseconds>( tMech1 - tMech0 ).count() ) /
		double( kBatchSize * kCombatRepeats );

	// Benchmark B: Structural Archway Fracture + Cantilever Collapse (reset+solve AND pure solve!)
	const DestructibleStructure archTemplate = buildStoneArchway( 999, V3{ 0.f, 0.f, 0.f } );
	const StructuralTopologyResource archTopo = StructuralTopologyResource::fromStructure( archTemplate );
	StructuralImpact smash{};
	smash.worldPosCm = V3{ 120.f, 0.f, 137.5f };
	smash.normal = V3{ -1.f, 0.f, 0.f };
	smash.impulseNs = V3{ 1650.f, 0.f, 0.f };
	smash.energyJ = 1100.f;
	smash.modality = HitModality::Blunt;

	// B1: Compact StructuralInstanceState resetFromTopology + applyImpactInto (0 heap allocs!)
	StructuralInstanceState inst{};
	inst.bindFromStructure( archTopo, archTemplate );
	FractureResult fracOut{};
	uint64_t resetSolveChecksum = 0;
	gAllocCalls = 0u;
	const auto tReset0 = std::chrono::steady_clock::now();
	for ( uint32_t rep = 0; rep < kDestructRepeats; ++rep ) {
		uint64_t sum = 0;
		for ( uint32_t i = 0; i < kBatchSize; ++i ) {
			inst.resetFromTopology( archTopo );
			const auto r = inst.applyImpactInto( smash, fracOut, DestructionStyle::realismDefault() );
			assert( r );
			sum += fracOut.brokenBonds + fracOut.detachedCells;
		}
		resetSolveChecksum = sum;
	}
	const auto tReset1 = std::chrono::steady_clock::now();
	assert( gAllocCalls == 0u && resetSolveChecksum > 0u );
	const double resetSolveNs =
		double( std::chrono::duration_cast<std::chrono::nanoseconds>( tReset1 - tReset0 ).count() ) /
		double( kBatchSize * kDestructRepeats );

	// B2: Pure applyImpactInto solve over a pre-reset pool of 1,000 StructuralInstanceStates (0 heap allocs!)
	std::vector<StructuralInstanceState> pool( kBatchSize );
	for ( uint32_t i = 0; i < kBatchSize; ++i )
		pool[i].bindFromStructure( archTopo, archTemplate );

	uint64_t pureSolveChecksum = 0;
	gAllocCalls = 0u;
	const auto tPure0 = std::chrono::steady_clock::now();
	for ( uint32_t i = 0; i < kBatchSize; ++i ) {
		const auto r = pool[i].applyImpactInto( smash, fracOut, DestructionStyle::realismDefault() );
		assert( r );
		pureSolveChecksum += fracOut.brokenBonds + fracOut.detachedCells;
	}
	const auto tPure1 = std::chrono::steady_clock::now();
	assert( gAllocCalls == 0u && pureSolveChecksum == resetSolveChecksum );
	const double pureSolveNs =
		double( std::chrono::duration_cast<std::chrono::nanoseconds>( tPure1 - tPure0 ).count() ) /
		double( kBatchSize );

	std::printf(
		"[BENCH] Scalar Combat (resolveStrikeDirectInto): %.2f us/1k (%.2f ns/strike, checksum=%.1f)\n",
		scalarNs, scalarNs, scalarChecksum );
	std::printf( "[BENCH] NEON 4-Wide Combat (mixed 8-mod SoA):    %.2f us/1k (%.2f ns/strike, %.2fx vs "
				 "scalar, checksum=%.1f)\n",
				 neonNs, neonNs, scalarNs / std::max( 0.01, neonNs ), neonChecksum );
	std::printf( "[BENCH] NEON 4-Wide Combat (mechanical fast):    %.2f us/1k (%.2f ns/strike, %.2fx vs "
				 "scalar, checksum=%.1f)\n",
				 mechNs, mechNs, scalarNs / std::max( 0.01, mechNs ), mechChecksum );
	std::printf(
		"[BENCH] Archway Split Instance reset+solve:      %.2f us/1k (%.1f ns/solve, cells+bonds=%llu)\n",
		resetSolveNs, resetSolveNs, static_cast<unsigned long long>( resetSolveChecksum ) );
	std::printf(
		"[BENCH] Archway Split Instance pure solve:       %.2f us/1k (%.1f ns/solve, cells+bonds=%llu)\n",
		pureSolveNs, pureSolveNs, static_cast<unsigned long long>( pureSolveChecksum ) );
}

} // namespace

int main() {
	testMultiModalityPhysicsAndConservation();
	testParryCenterOfPercussionAndEnvironment();
	testStylizationProfilePreservesPhysics();
	testDecimaEntityEffectPipelineAndNegativeControls();
	testDestructionMaterialsAndCantileverCollapse();
	testZeroHzEventDrivenAndFallingDebrisCombat();
	testCasesMarkExpiryPoolGrowthNoUaf();
	testNeonBatchSoAParity();
	testTopologyResourceInstanceParity();
	runCpuBenchmarks();
	std::printf( "ALL COMBAT & DESTRUCTION TESTS PASSED!\n" );
	return 0;
}
