// Combat: where the energy of a blow goes, and the armour that comes off.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"

using namespace engine::combat;
using engine::core::Uuid;
namespace fx = engine::fx;

namespace {

// --- A blow -------------------------------------------------------------------------------------------

// The weapons, armours and styles the config keeps.
enum class Weapon { Rapier, ArmingSword, Longsword, Warhammer };
enum class Armor { UnarmoredFlesh, LightTailoredCoat, MailAndGambeson, PlateKnight };
enum class Style { RealismDefault, CinematicAction, StylizedAnime };

[[nodiscard]] const WeaponProfile& profileOf( const DamageModelConfig& config, Weapon weapon ) {
	switch ( weapon ) {
		case Weapon::Rapier:
			return config.rapier;
		case Weapon::Longsword:
			return config.longsword;
		case Weapon::Warhammer:
			return config.warhammer;
		default:
			return config.armingSword;
	}
}

[[nodiscard]] const ArmorTissueStack& stackOf( const DamageModelConfig& config, Armor armor ) {
	switch ( armor ) {
		case Armor::UnarmoredFlesh:
			return config.unarmoredFlesh;
		case Armor::MailAndGambeson:
			return config.mailAndGambeson;
		case Armor::PlateKnight:
			return config.plateKnight;
		default:
			return config.lightTailoredCoat;
	}
}

[[nodiscard]] const StylizationProfile& styleOf( const DamageModelConfig& config, Style style ) {
	return style == Style::CinematicAction ? config.cinematicAction
		   : style == Style::StylizedAnime ? config.stylizedAnime
										   : config.realismDefault;
}

// A StrikeInput by what one would change of it. What a blast, a flame, a frost or a sound needs is only read by
// a blow of that modality.
struct Strike {
	HitModality modality = HitModality::Cut;
	HitZone hitZone = HitZone::Torso;
	Weapon weapon = Weapon::ArmingSword;
	Armor armor = Armor::LightTailoredCoat;
	Style style = Style::RealismDefault;
	simd_float3 incomingVelMps{ 12.f, 0.f, 0.f };
	simd_float3 bladeEdgeDir{ 1.f, 0.f, 0.f };
	float tangentialDrawMps = 0.f, contactDurationSec = .005f, contactAreaCm2 = 16.f, impactHeightCm = 110.f;
	float blastOverpressurePa = 65000.f, blastPositivePhaseSec = .015f, blastDecayB = 1.8f;
	float thermalFluxWm2 = 95000.f, acousticPressurePa = 14000.f;
};

// A GuardGeometryState, with its weapon by name.
struct Guard {
	bool active = false;
	Weapon weapon = Weapon::ArmingSword;
	simd_float3 guardNormal{ -1.f, 0.f, 0.f };
	float bladeContactFraction = .65f, timingDeltaSec = .5f;
	float postureReserve = 100.f, armCapacity = 1.f;
};

// The parry of the engine's own test: a warhammer against an arming sword near its guard.
struct Parry {
	float timingDeltaSec = .095f, bladeContactFraction = .22f;
	float postureReserve = 60.f, armCapacity = 1.f;
	float incomingVelMps = 14.f;
	Weapon attackWeapon = Weapon::Warhammer, guardWeapon = Weapon::ArmingSword;
};

// What the parry came to, for who struck and who was struck.
struct Parried {
	DefenseOutcome defense{};
	BladeZone contactBladeZone{};
	float handPercussionFactor = 0.f;
	float physicalDamage = 0.f, defenderPostureDamage = 0.f, attackerPostureDamage = 0.f;
	bool defenderGuardBrokenAfterTurn = false;
	float guardDeflectWorkJ = 0.f, hitstopSeconds = 0.f, parrySparkIntensity = 0.f, parryShockwaveRadiusCm = 0.f;
};

[[nodiscard]] fx::Result<StrikeResolution, CombatError> struck( const Strike& in, const Guard& guard,
																const EnvironmentContactContext& environment,
																const DamageModelConfig& config ) {
	StrikeInput strike;
	strike.modality = in.modality;
	strike.hitZone = in.hitZone;
	strike.worldPosCm = { 100.f, 0.f, in.impactHeightCm };
	strike.incomingVelMps = in.incomingVelMps;
	strike.bladeEdgeDir = in.bladeEdgeDir;
	strike.tangentialDrawMps = in.tangentialDrawMps;
	strike.contactDurationSec = in.contactDurationSec;
	strike.contactAreaCm2 = in.contactAreaCm2;
	strike.impactHeightCm = in.impactHeightCm;
	strike.weapon = profileOf( config, in.weapon );
	strike.blastOverpressurePa = in.blastOverpressurePa;
	strike.blastPositivePhaseSec = in.blastPositivePhaseSec;
	strike.blastDecayB = in.blastDecayB;
	strike.thermalFluxWm2 = in.thermalFluxWm2;
	strike.acousticPressurePa = in.acousticPressurePa;
	const GuardGeometryState held{ guard.active, profileOf( config, guard.weapon ), guard.guardNormal,
								   guard.bladeContactFraction, guard.timingDeltaSec, guard.postureReserve,
								   guard.armCapacity };
	return resolveStrikeDirectWithConfig( strike, held, stackOf( config, in.armor ), environment, config,
										  &styleOf( config, in.style ) );
}

// --- Parts --------------------------------------------------------------------------------------------

// The plate of the engine's own test, and the core it covers.
struct Plate {
	float maxHp = 180.f, armorThicknessMm = 6.f, damageAbsorption01 = .75f, massKg = 12.f;
	float coreWeakpointDamageMultiplier = 2.5f;
};

struct Blow {
	float rawDamage = 60.f, armorTearBonus = 1.f, probeRadiusCm = 5.f;
	HitModality modality = HitModality::Blunt;
	Weapon weapon = Weapon::Warhammer;
	simd_float3 hitImpulseNs{ -45.f, 15.f, 20.f };
};

// The definition is shared by everything made of it, and stays where it is for as long as they do.
struct Boss {
	std::unique_ptr<PartBreakWorld> world;
	uint32_t id = 0;
	[[nodiscard]] PartBreakAssembly& assembly() const { return world->assembly( id ); }
};

struct Part {
	uint32_t partId = 0;
	simd_float3 posCm{}, halfExtentsCm{};
	float hp = 0.f, fractureWear01 = 0.f;
	bool detached = false, occludedByArmor = false, exposed = false, fractured = false;
};

// What one blow did, and how fast the part that came off flies away.
struct Landed {
	bool hit = false, hitWeakpoint = false, detachedNow = false, exposedNewWeakpoint = false;
	uint32_t hitPartId = 0;
	float damageToPart = 0.f, damageToBody = 0.f;
	simd_float3 worldHitPointCm{}, detachedLinearVelMps{}, detachedAngularVelRadS{};
};

struct Hurt {
	float plateHp = 0.f, coreHp = 0.f, plateWear01 = 0.f;
	uint32_t activeHurtboxes = 0;
	std::vector<Part> parts;
};

[[nodiscard]] WeaponProfile baseline( Weapon weapon ) {
	return weapon == Weapon::Rapier		 ? WeaponProfile::rapier()
		   : weapon == Weapon::Longsword ? WeaponProfile::longsword()
		   : weapon == Weapon::Warhammer ? WeaponProfile::warhammer()
										 : WeaponProfile::armingSword();
}

const orra::bench::Bound combat{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Combat/DamageModel.hpp", "Strike energy partition through armour and tissue" )
		.config<DamageModelConfig>()
		.input<Strike>()
		.input<Guard>( "guard" )
		.input<EnvironmentContactContext>( "environment" )
		.limit( "tangentialDrawMps", 0., 20. )
		.limit( "contactDurationSec", 0., .05 )
		.limit( "guard.bladeContactFraction", 0., 1. )
		.limit( "guard.armCapacity", 0., 1. )
		.limit( "environment.surfaceWetness", 0., 1. )
		.limit( "environment.mediumDepthCm", 0., 30. )
		.answer( []( const Strike& in, const Guard& guard, const EnvironmentContactContext& environment,
					 const DamageModelConfig& config ) { return struck( in, guard, environment, config ); } )
		.sweep( "incomingVelMps.x", 0., 30. );

	bind.at( "OrraMetal/Engine/Combat/DamageModel.hpp", "Deflect, parry, block and guard break by timing", "Parry" )
		.config<DamageModelConfig>()
		.input<Parry>()
		.limit( "bladeContactFraction", 0., 1. )
		.limit( "armCapacity", 0., 1. )
		.limit( "incomingVelMps", 0., 30. )
		.answer( []( const Parry& in, const DamageModelConfig& config ) -> fx::Result<Parried, CombatError> {
			Strike strike;
			strike.modality = HitModality::Blunt;
			strike.weapon = in.attackWeapon;
			strike.incomingVelMps = { in.incomingVelMps, 0.f, 0.f };
			strike.impactHeightCm = 125.f;
			Guard guard;
			guard.active = true;
			guard.weapon = in.guardWeapon;
			guard.timingDeltaSec = in.timingDeltaSec;
			guard.bladeContactFraction = in.bladeContactFraction;
			guard.postureReserve = in.postureReserve;
			guard.armCapacity = in.armCapacity;
			const auto answer = struck( strike, guard, {}, config );
			using Answer = fx::Result<Parried, CombatError>;
			if ( !answer )
				return Answer::failure( answer.error() );
			const StrikeResolution& out = answer.value();
			return Answer::success( { out.defense, out.contactBladeZone, out.handPercussionFactor, out.physicalDamage,
									  out.defenderPostureDamage, out.attackerPostureDamage, out.defenderGuardBrokenAfterTurn,
									  out.energy.guardDeflectWorkJ, out.hitstopSeconds, out.parrySparkIntensity,
									  out.parryShockwaveRadiusCm } );
		} )
		.sweep( "timingDeltaSec", 0., .3 );

	bind.at( "OrraMetal/Engine/Combat/PartBreakSystem.hpp", "Armour part break and weakpoint exposure, blow by blow" )
		.config<PartBreakSystemConfig>()
		.input<Blow>()
		.input<Plate>( "plate" )
		.limit( "rawDamage", 0., 300. )
		.limit( "armorTearBonus", 0., 4. )
		.limit( "plate.armorThicknessMm", 0., 40. )
		.make( []( const PartBreakSystemConfig& config, const Plate& in ) {
			ArmorPartDef plate;
			plate.partId = 10u;
			plate.shieldsPartIndex = 1;
			plate.localOffsetCm = { 20.f, 0.f, 0.f };
			plate.halfExtentsCm = { 14.f, 18.f, 18.f };
			plate.maxHp = in.maxHp;
			plate.armorThicknessMm = in.armorThicknessMm;
			plate.massKg = in.massKg;
			plate.damageAbsorption01 = in.damageAbsorption01;
			ArmorPartDef core;
			core.partId = 20u;
			core.shapeKind = PartShapeKind::Sphere;
			core.localOffsetCm = { 18.f, 0.f, 0.f };
			core.halfExtentsCm = { 12.f, 12.f, 12.f };
			core.maxHp = 500.f;
			core.isWeakpoint = true;
			core.startsOccludedByArmor = true;
			core.detachable = false;
			core.weakpointDamageMultiplier = in.coreWeakpointDamageMultiplier;
			PartBreakArchetype archetype;
			(void)archetype.addPart( plate, config.maxPartsPerAssembly );
			(void)archetype.addPart( core, config.maxPartsPerAssembly );
			Boss boss;
			boss.world = std::make_unique<PartBreakWorld>( config );
			boss.id = boss.world->createAssembly( { 77u, 1u }, boss.world->registerArchetype( Uuid{}, archetype ) );
			const std::array<BoneWorldPose, 1> bones{ BoneWorldPose{ { 0.f, 0.f, 150.f }, { 0.f, 0.f, 0.f, 1.f } } };
			boss.assembly().updateKinematics( bones, bones[0].posCm, {}, {}, 0.f );
			return boss;
		} )
		// One step is one blow, always at the same place.
		.step( []( Boss& boss, const Blow& in, const PartBreakSystemConfig& config ) {
			PartHitQuery query;
			query.segStartCm = { 60.f, 0.f, 150.f };
			query.segEndCm = { 10.f, 0.f, 150.f };
			query.probeRadiusCm = in.probeRadiusCm;
			query.rawDamage = in.rawDamage;
			query.armorTearBonus = in.armorTearBonus;
			query.modality = in.modality;
			query.weapon = baseline( in.weapon );
			query.hitImpulseNs = in.hitImpulseNs;
			const PartHitResult out =
				boss.assembly().applySweptHit( query, nullptr, nullptr, nullptr, nullptr, nullptr, 0ull, config );
			const PartDetachedEvent& off = out.detachedEvent;
			return Landed{ out.hit, out.hitWeakpoint, out.detachedNow, out.exposedNewWeakpoint, out.hitPartId,
						   out.damageToPart, out.damageToBody, out.worldHitPointCm,
						   { off.linearVelMps[0], off.linearVelMps[1], off.linearVelMps[2] },
						   { off.angularVelRadS[0], off.angularVelRadS[1], off.angularVelRadS[2] } };
		} )
		.answer( []( const Boss& boss ) {
			const PartBreakAssembly& assembly = boss.assembly();
			Hurt out;
			std::array<HurtboxVolume, 4> hurtboxes{};
			out.activeHurtboxes = uint32_t( assembly.exportActiveHurtboxes( hurtboxes ) );
			for ( uint32_t i = 0; i < assembly.partCount; ++i ) {
				const ArmorPartInstance& part = assembly.parts[i];
				out.parts.push_back( { assembly.partDef( i ).partId, part.worldPosCm(), assembly.partDef( i ).halfExtentsCm,
									   part.hp, part.fractureWear01(), part.detached(), part.occludedByArmor(),
									   part.exposed(), part.fracturedVisualFlag() } );
			}
			out.plateHp = out.parts[0].hp;
			out.coreHp = out.parts[1].hp;
			out.plateWear01 = out.parts[0].fractureWear01;
			return out;
		} )
		.during( 8., 2. );
} };

} // namespace
