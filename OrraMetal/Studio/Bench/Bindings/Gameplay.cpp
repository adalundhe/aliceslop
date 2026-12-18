// Gameplay: what abilities, statuses and places do to somebody, and how two machines agree on it.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"

using namespace engine::gameplay;
using engine::ecs::Entity;
namespace events = engine::events;
namespace fx = engine::fx;

namespace {

// --- An ability ---------------------------------------------------------------------------------------

constexpr AttributeId kHealth = 0u, kFocus = 1u;
constexpr uint32_t kAbility = 101u;

// The effect an ability puts on its target, and what it costs to use. Fire, as in the engine's own test.
struct Effect {
	ElementKind element = ElementKind::Fire;
	EffectDurationPolicy durationPolicy = EffectDurationPolicy::Periodic;
	StackingPolicy stackingPolicy = StackingPolicy::None;
	float damage = 10.f, durationSec = 3.f, maxDurationSec = 12.f, periodSec = 1.f;
	uint32_t maxStacks = 3;
	float cooldownSec = 1.f, costAmount = 20.f;
	// What the target is covered in when it begins.
	bool oilSoaked = true, wet = false;
};

struct Caster {
	bool cast = false;
};

// A caster with a hundred focus and a target with three hundred health.
struct Duel {
	GameplayTagRegistry registry;
	StatusTagBindings status = StatusTagBindings::registerDefaults( registry );
	AbilityCatalog catalog;
	events::EventBus bus;
	AbilityComponent caster, target;
	GameplayTagContainer casterTags, targetTags;
	AttributeSet casterAttributes, targetAttributes;
	uint16_t effect = kInvalidCatalogIndex;
	bool held = false;

	Duel( const AbilitySystemConfig& config, const Effect& in ) {
		preRegisterAbilityEvents( bus );
		GameplayEffectDef definition;
		definition.effectId = 1u;
		definition.durationPolicy = in.durationPolicy;
		definition.stackingPolicy = in.stackingPolicy;
		definition.element = in.element;
		definition.durationSec = in.durationSec;
		definition.maxDurationSec = in.maxDurationSec;
		definition.periodSec = in.periodSec;
		definition.maxStacks = uint16_t( in.maxStacks );
		definition.executePeriodicOnApply = true;
		definition.extinguishableByRain = in.element == ElementKind::Fire;
		if ( in.element == ElementKind::Fire )
			definition.grantedTags.set( status.burning.bit );
		if ( in.element == ElementKind::Frost )
			definition.grantedTags.set( status.frosted.bit );
		if ( in.element == ElementKind::Shock )
			definition.grantedTags.set( status.shocked.bit );
		definition.addMod( kHealth, ModifierOp::AddFlat, -in.damage );
		effect = catalog.registerEffect( definition );
		GameplayAbilityDef ability;
		ability.abilityId = kAbility;
		ability.cooldownSec = in.cooldownSec;
		ability.hasAttributeCost = true;
		ability.costAttributeId = kFocus;
		ability.costAmount = in.costAmount;
		ability.effectCatalogIndex = effect;
		caster.reserveForConfig( config );
		target.reserveForConfig( config );
		(void)caster.grantAbility( catalog.registerAbility( ability ), config );
		(void)casterAttributes.defineAttribute( kFocus, 100.f, 0.f, 100.f );
		(void)targetAttributes.defineAttribute( kHealth, 300.f, 0.f, 300.f );
		if ( in.oilSoaked )
			(void)targetTags.add( registry, status.oilSoaked );
		if ( in.wet )
			(void)targetTags.add( registry, status.wet );
	}
};

struct Suffered {
	float health = 0.f, focus = 0.f;
	float effectRemainingSec = 0.f, cooldownRemainingSec = 0.f;
	uint32_t stacks = 0, periodicPulses = 0;
	// What the cast of this step came to: what it set off, or why it was not done.
	SynergyReaction reaction = SynergyReaction::None;
	float magnitudeMultiplier = 0.f;
	AbilityError refused = AbilityError::None;
	bool wet = false, oilSoaked = false, burning = false, frosted = false, brittle = false, shocked = false;
};

// Who is struck, by the tags it carries.
struct Struck {
	ElementKind element = ElementKind::Shock;
	bool wet = false, oilSoaked = false, burning = false, frosted = false, brittle = false;
};

// --- Attributes ---------------------------------------------------------------------------------------

// One modifier of each kind, with the seconds it lasts. The compound one is there while its owner is wet.
struct Modifiers {
	float baseValue = 100.f, minValue = 0.f, maxValue = 500.f;
	float addFlat = 20.f, addFlatSec = 5.f;
	float multiplyPercent = .5f, multiplyPercentSec = 4.f;
	float multiplyCompound = 2.f;
	float overrideValue = 50.f, overrideSec = 1.f;
};

struct Status {
	bool wet = false;
};

struct Sheet {
	GameplayTagRegistry registry;
	TagHandle wet;
	GameplayTagContainer tags;
	AttributeSet attributes;
	events::EventBus bus;
};

struct Valued {
	float currentValue = 0.f, baseValue = 0.f;
	uint32_t activeModifiers = 0, expired = 0, changedEvents = 0;
};

// --- Triggers -----------------------------------------------------------------------------------------

struct Walker {
	simd_float3 posCm{ -80.f, 50.f, 50.f };
	float radiusCm = 5.f;
	bool wet = true;
};

struct Places {
	float boxHalfCm = 50.f, exitHysteresisCm = 20.f;
	float capsuleRadiusCm = 40.f;
};

struct Triggers {
	GameplayTagRegistry registry;
	TagHandle wet;
	SpatialTriggerWorld world{ 16u, 64u };
	uint32_t box = 0, capsule = 0;
};

struct Crossed {
	bool inBox = false, inCapsule = false;
	uint32_t entered = 0, exited = 0;
	std::vector<TriggerTransition> transitions;
};

const orra::bench::Bound gameplay{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Gameplay/AbilitySystem.hpp", "Ability cost, cooldown, periodic effect and elemental synergy" )
		.config<AbilitySystemConfig>()
		.input<Caster>()
		.input<ElementalEnvironment>( "environment" )
		.input<Effect>( "effect" )
		.limit( "environment.ambientTempC", -30., 50. )
		.limit( "effect.periodSec", .05, 10. )
		.limit( "effect.maxStacks", 1, 20 )
		.make( []( const AbilitySystemConfig& config, const Effect& in ) { return std::make_unique<Duel>( config, in ); } )
		.step( []( Duel& duel, const Caster& in, const ElementalEnvironment& environment, const AbilitySystemConfig& config,
				   const orra::bench::Moment& now ) {
			Suffered out;
			const Entity caster{ 10u, 1u }, target{ 20u, 1u };
			const bool held = std::exchange( duel.held, in.cast );
			if ( in.cast && !held ) {
				const events::EventRuntime runtime{ &duel.bus, uint64_t( now.seconds * 1.e9 ), 0u };
				const auto done =
					duel.caster
						.activateAbilityEffect( duel.catalog, kAbility, caster, target, duel.target, duel.registry,
												duel.casterTags, duel.casterAttributes, duel.targetTags,
												duel.targetAttributes, duel.status, environment, config )
						.run( runtime );
				if ( done ) {
					out.reaction = done.value().effectResult.synergy.reaction;
					out.magnitudeMultiplier = done.value().effectResult.synergy.magnitudeMultiplier;
				} else {
					out.refused = done.error();
				}
				duel.bus.flush( []( events::DomainId, events::SimTimeNs ) {} );
			}
			(void)duel.caster.tick( duel.catalog, float( now.dt ), duel.registry, duel.casterTags, duel.casterAttributes,
									duel.status, environment, config );
			out.periodicPulses = duel.target
									 .tick( duel.catalog, float( now.dt ), duel.registry, duel.targetTags,
											duel.targetAttributes, duel.status, environment, config )
									 .periodicPulsesExecuted;
			out.health = duel.targetAttributes.getCurrent( kHealth, &duel.targetTags );
			out.focus = duel.casterAttributes.getCurrent( kFocus, &duel.casterTags );
			out.cooldownRemainingSec = duel.caster.cooldownRemaining( duel.catalog, kAbility );
			if ( const ActiveGameplayEffect* active = duel.target.findEffectByCatalogIndex( duel.effect ) ) {
				out.effectRemainingSec = active->remainingSec;
				out.stacks = active->stacks;
			}
			out.wet = duel.targetTags.hasTag( duel.status.wet );
			out.oilSoaked = duel.targetTags.hasTag( duel.status.oilSoaked );
			out.burning = duel.targetTags.hasTag( duel.status.burning );
			out.frosted = duel.targetTags.hasTag( duel.status.frosted );
			out.brittle = duel.targetTags.hasTag( duel.status.brittle );
			out.shocked = duel.targetTags.hasTag( duel.status.shocked );
			return out;
		} )
		// The first cast sets the oil alight, the second comes too soon, and then the rain sets in.
		.over( "cast", { { 0., 0. }, { .5, 1. }, { .7, 0. }, { 1., 1. }, { 1.2, 0. } } )
		.over( "environment.rainIntensity01", { { 0., 0. }, { 3.5, 0. }, { 4.5, .85 } } )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Gameplay/AbilitySystem.hpp", "Elemental reaction by weather, surface and status", "Synergy" )
		.config<AbilitySystemConfig>()
		.input<Struck>()
		.input<ElementalEnvironment>( "environment" )
		.limit( "environment.ambientTempC", -30., 50. )
		.answer( []( const Struck& in, const ElementalEnvironment& environment, const AbilitySystemConfig& config ) {
			GameplayTagRegistry registry;
			const StatusTagBindings status = StatusTagBindings::registerDefaults( registry );
			GameplayTagContainer tags;
			const std::array<std::pair<bool, TagHandle>, 5> carried{ { { in.wet, status.wet },
																	  { in.oilSoaked, status.oilSoaked },
																	  { in.burning, status.burning },
																	  { in.frosted, status.frosted },
																	  { in.brittle, status.brittle } } };
			for ( const auto& [has, tag] : carried )
				if ( has )
					(void)tags.add( registry, tag );
			return evaluateElementalSynergy( in.element, tags, status, environment, config );
		} )
		.sweep( "environment.rainIntensity01", 0., 1. );

	bind.at( "OrraMetal/Engine/Gameplay/GameplayFramework.hpp", "Timed, tag-gated and override attribute modifiers" )
		.config<GameplayFrameworkConfig>()
		.input<Status>()
		.input<Modifiers>( "modifiers" )
		.limit( "modifiers.maxValue", 0., 2000. )
		.make( []( const GameplayFrameworkConfig& config, const Modifiers& in ) -> fx::Result<std::unique_ptr<Sheet>, GameplayError> {
			using Made = fx::Result<std::unique_ptr<Sheet>, GameplayError>;
			auto sheet = std::make_unique<Sheet>( Sheet{ GameplayTagRegistry( config ), {}, {}, AttributeSet( config ), {} } );
			sheet->bus.registerEvent<AttributeChangedEvent>();
			const auto wet = sheet->registry.registerTag( "Status.Wet" );
			if ( !wet )
				return Made::failure( wet.error() );
			sheet->wet = wet.value();
			if ( const auto defined = sheet->attributes.defineAttribute( kHealth, in.baseValue, in.minValue, in.maxValue ); !defined )
				return Made::failure( defined.error() );
			const auto add = [&]( ModifierOp op, float magnitude, float seconds, bool whenWet = false ) {
				AttributeModifier modifier;
				modifier.attributeId = kHealth;
				modifier.op = op;
				modifier.magnitude = magnitude;
				modifier.remainingSec = seconds;
				if ( whenWet )
					modifier.requiredTags.set( sheet->wet.bit );
				(void)sheet->attributes.addModifier( modifier );
			};
			add( ModifierOp::AddFlat, in.addFlat, in.addFlatSec );
			add( ModifierOp::MultiplyPercent, in.multiplyPercent, in.multiplyPercentSec );
			add( ModifierOp::MultiplyCompound, in.multiplyCompound, -1.f, true );
			add( ModifierOp::Override, in.overrideValue, in.overrideSec );
			return Made::success( std::move( sheet ) );
		} )
		.step( []( Sheet& sheet, const Status& in, const orra::bench::Moment& now ) {
			Valued out;
			if ( in.wet )
				(void)sheet.tags.add( sheet.registry, sheet.wet );
			else
				(void)sheet.tags.remove( sheet.registry, sheet.wet );
			out.expired = sheet.attributes.tick( float( now.dt ) );
			const events::EventRuntime runtime{ &sheet.bus, uint64_t( now.seconds * 1.e9 ), 0u };
			if ( const auto told = sheet.attributes.commitChangesEffect( { 1u, 1u }, &sheet.tags ).run( runtime ) )
				out.changedEvents = told.value();
			sheet.bus.flush( []( events::DomainId, events::SimTimeNs ) {} );
			out.currentValue = sheet.attributes.getCurrent( kHealth, &sheet.tags );
			out.baseValue = sheet.attributes.getBase( kHealth );
			out.activeModifiers = sheet.attributes.activeModifierCount();
			return out;
		} )
		.over( "wet", { { 0., 0. }, { 2., 1. }, { 4.5, 0. } } )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Gameplay/GameplayFramework.hpp", "Trigger volume enter, stay and exit with hysteresis", "Triggers" )
		.config<GameplayFrameworkConfig>()
		.input<Walker>()
		.input<Places>( "volumes" )
		.limit( "radiusCm", 0., 60. )
		.limit( "volumes.exitHysteresisCm", 0., 100. )
		.make( []( const GameplayFrameworkConfig& config, const Places& in ) {
			Triggers made{ GameplayTagRegistry( config ), {}, SpatialTriggerWorld( config.initialTriggerVolumes, config.initialActiveTriggerPairs ) };
			if ( const auto wet = made.registry.registerTag( "Status.Wet" ) )
				made.wet = wet.value();
			TriggerVolumeDesc box;
			box.p0 = simd_float3{ 50.f, 50.f, 50.f } - in.boxHalfCm;
			box.p1 = simd_float3{ 50.f, 50.f, 50.f } + in.boxHalfCm;
			box.exitHysteresisCm = in.exitHysteresisCm;
			made.box = made.world.addVolume( box );
			// Only for whoever is wet.
			TriggerVolumeDesc capsule;
			capsule.shape = VolumeShape::Capsule;
			capsule.p0 = { 300.f, 50.f, 0.f };
			capsule.p1 = { 300.f, 50.f, 200.f };
			capsule.radiusCm = in.capsuleRadiusCm;
			capsule.requiredTags.set( made.wet.bit );
			made.capsule = made.world.addVolume( capsule );
			return made;
		} )
		.step( []( Triggers& triggers, const Walker& in ) {
			GameplayTagContainer tags;
			if ( in.wet )
				(void)tags.add( triggers.registry, triggers.wet );
			const std::array<TriggerActorSample, 1> actor{ TriggerActorSample{ { 1u, 1u }, in.posCm, in.radiusCm, &tags } };
			Crossed out;
			(void)triggers.world.update( actor, [&]( const TriggerTransition& each ) {
				const bool inside = each.phase != TriggerPhase::Exit;
				( each.volumeId == triggers.box ? out.inBox : out.inCapsule ) = inside;
				out.entered += each.phase == TriggerPhase::Enter;
				out.exited += each.phase == TriggerPhase::Exit;
				out.transitions.push_back( each );
			} );
			return out;
		} )
		// Into the box, to and fro over its edge inside the hysteresis, out of it, and on to the capsule.
		.over( "posCm.x", { { 0., -80. }, { 2., 112. }, { 2.5, 92. }, { 3., 118. }, { 3.5, 95. }, { 4.2, 140. }, { 6., 300. } } )
		.during( 6., 60. );
} };

} // namespace
