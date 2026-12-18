#pragma once
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Game/Characters/Nell/WearerSites.hpp"
#include "Game/Combat/ArmorPresets.hpp"
#include "Game/Combat/Impact.hpp"
#include "Resources/Generated/FabricResponse.hpp"
#include "Game/Graphs/Generated/CombatCover.hpp"
#include "Resources/Generated/CombatProfile.hpp"
#include <array>
#include <string_view>

namespace game::orra::combat {

struct DamageConfig {
	float inhibitionRiseRate = 24.f;
	float inhibitionFallRate = 6.3f;
	float shockFade = 1.03f;
	float stainFade = 0.006f;
	float openingFade = 0.0016f;
	float strainFade = 0.009f;
	float detachDisableThreshold = 0.64f;
	float strainReleaseThreshold = 0.38f;
	float looseFriction = 0.15f;
	float hardFriction = 0.36f;
	float softFriction = 0.61f;
	float hardRestitution = 0.36f;
	float softRestitution = 0.09f;

	[[nodiscard]] static constexpr DamageConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<DamageConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DamageConfig cfg{};
		cfg.inhibitionRiseRate = r.requireFloat( "inhibition_rise_rate", 0.01f, 500.f );
		cfg.inhibitionFallRate = r.requireFloat( "inhibition_fall_rate", 0.01f, 500.f );
		cfg.shockFade = r.requireFloat( "shock_fade", 0.f, 100.f );
		cfg.stainFade = r.requireFloat( "stain_fade", 0.f, 10.f );
		cfg.openingFade = r.requireFloat( "opening_fade", 0.f, 10.f );
		cfg.strainFade = r.requireFloat( "strain_fade", 0.f, 10.f );
		cfg.detachDisableThreshold = r.requireFloat( "detach_disable_threshold", 0.f, 1.f );
		cfg.strainReleaseThreshold = r.requireFloat( "strain_release_threshold", 0.f, 1.f );
		cfg.looseFriction = r.requireFloat( "loose_friction", 0.f, 2.f );
		cfg.hardFriction = r.requireFloat( "hard_friction", 0.f, 2.f );
		cfg.softFriction = r.requireFloat( "soft_friction", 0.f, 2.f );
		cfg.hardRestitution = r.requireFloat( "hard_restitution", 0.f, 1.f );
		cfg.softRestitution = r.requireFloat( "soft_restitution", 0.f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<DamageConfig>( std::move( status ).error() );
		return ::engine::core::configOk<DamageConfig>( cfg );
	}
};

} // namespace game::orra::combat

namespace orra::impact {
// These describe a game's material response. All wear and sensitivity
// curves below are authored controls, not injury predictions.
enum class Medium : uint8_t {
	Skin,
	Textile,
	Hide,
	Feather,
	Wood,
	Stone,
	Porcelain,
	Iron,
	Glass,
	Cable,
	Mist,
	Brood,
	Water,
	Horn,
	Count
};
enum class Change : uint8_t { Bruise, Puncture, Cut, Tear, Crack, Dent, Scour, Disperse, Flex, Count };
enum class Debris : uint8_t {
	None,
	Blood,
	Thread,
	Pinion,
	Splinter,
	Dust,
	Chip,
	Spark,
	Oil,
	Smoke,
	Spray,
	Count
};
struct Part {
	Medium surface{};
	float coupledKg = 0;
	float compliance = 1;	// local yield multiplier
	float articulation = 1; // motor loss per local insult
	bool detachable = false;
	float armor = 0; // Authored fraction of vitality protected on this chart.
	bool valid() const {
		return surface < Medium::Count && coupledKg > 0.f && coupledKg <= 1.e6f && compliance >= 0.f &&
			   compliance <= 8.f && articulation >= 0.f && articulation <= 8.f && armor >= 0.f && armor <= 1.f;
	}
};
struct Response {
	Transfer transfer{};
	Change change{};
	Debris debris{};
	float body = 0, local = 0, stain = 0, cut = 0, strain = 0, fracture = 0;
	float sizeCm = 0, spanCm = 0;
	combat::Outcome outcome{};
	// A grip or stance can give even while the component stays intact.
	float guardDemand = 0;
	bool gaveWay = false;
	::engine::combat::DefenseOutcome engineDefense = ::engine::combat::DefenseOutcome::Unblocked;
	::engine::combat::BladeZone engineBladeZone = ::engine::combat::BladeZone::CenterOfPercussion;
	float engineHitstopSec = 0.f;
	float engineConservedWorkJ = 0.f;
	bool effective() const { return local > 0.f || outcome.applied != combat::Effect::None; }
};
inline float unit( float x ) {
	return ::engine::combat::clamp01( x );
}
inline float unionOf( float a, float b ) {
	return a + ( 1.f - a ) * unit( b );
}
inline float rise( float x ) {
	return x / ( 1.f + x );
}

inline bool hardSurface( Medium m ) {
	return m == Medium::Iron || m == Medium::Porcelain || m == Medium::Stone || m == Medium::Glass ||
		   m == Medium::Horn;
}
inline bool looseSurface( Medium m ) {
	return m == Medium::Brood || m == Medium::Mist || m == Medium::Water;
}
inline ::engine::materials::MaterialId engineMaterialFor( Medium m ) noexcept {
	const auto& lib = ::engine::materials::MaterialLibrary::standard();
	switch ( m ) {
		case Medium::Skin:
			return lib.findByLegacyMatterSlot( 1u );
		case Medium::Textile:
			return lib.findByLegacyMatterSlot( 2u );
		case Medium::Hide:
			return lib.findByUuid( ::engine::core::Uuid{ { 0x0a, 0xe4, 0x3a, 0xe9, 0x78, 0x7a, 0x48, 0xf3, 0x8f,
														   0x6e, 0x72, 0x2e, 0x0a, 0x7f, 0x76, 0x10 } } );
		case Medium::Feather:
			return lib.findByLegacyMatterSlot( 3u );
		case Medium::Wood:
			return lib.findByLegacyMatterSlot( 14u );
		case Medium::Stone:
			return lib.findByLegacyMatterSlot( 11u );
		case Medium::Porcelain:
			return lib.findByLegacyMatterSlot( 6u );
		case Medium::Iron:
			return lib.findByLegacyMatterSlot( 13u );
		case Medium::Glass:
			return lib.findByLegacyMatterSlot( 12u );
		case Medium::Cable:
			return lib.findByLegacyMatterSlot( 8u );
		case Medium::Mist:
			return lib.findByLegacyMatterSlot( 9u );
		case Medium::Brood:
			return lib.findByLegacyMatterSlot( 16u );
		case Medium::Water:
			return lib.findByLegacyMatterSlot( 15u );
		case Medium::Horn:
			return lib.findByLegacyMatterSlot( 6u );
		case Medium::Count:
			break;
	}
	return ::engine::materials::InvalidMaterialId;
}

inline float friction( Medium m, const ::game::orra::combat::DamageConfig& cfg = {} ) {
	return looseSurface( m ) ? cfg.looseFriction : hardSurface( m ) ? cfg.hardFriction : cfg.softFriction;
}
inline float restitution( Medium m, const ::game::orra::combat::DamageConfig& cfg = {} ) {
	return looseSurface( m ) ? 0.f : hardSurface( m ) ? cfg.hardRestitution : cfg.softRestitution;
}

// Use the moving feature and the struck chart as the sole pair of masses.
// Mix like Physics/RigidSolver.hpp. Equal work shares are an authored
// allocation. Local compliance still controls each chart's own response.
inline Transfer solvePair( const Hit& h, const Part& receiver, const Part& source ) {
	if ( !receiver.valid() || !source.valid() || h.share.active() || h.shape.delivery != Delivery::Contact )
		throw std::invalid_argument( "Invalid connected transfer" );
	return resolve( h, receiver.coupledKg, sqrtf( friction( receiver.surface ) * friction( source.surface ) ),
					std::max( restitution( receiver.surface ), restitution( source.surface ) ) );
}

inline constexpr ::engine::combat::HitModality engineModalityFor( Action action ) noexcept {
	switch ( action ) {
		case Action::Slice:
			return ::engine::combat::HitModality::Cut;
		case Action::Pierce:
			return ::engine::combat::HitModality::Thrust;
		case Action::Sweep:
			return ::engine::combat::HitModality::Sweep;
		case Action::Strike:
		case Action::Pin:
		case Action::Graze:
		case Action::Deflect:
		case Action::Count:
			break;
	}
	return ::engine::combat::HitModality::Blunt;
}

inline constexpr ::engine::combat::HitZone engineHitZoneFor( uint32_t recipient, uint8_t part,
															 Action action ) noexcept {
	if ( action == Action::Deflect )
		return ::engine::combat::HitZone::Weapon;
	if ( recipient != nell )
		return ::engine::combat::HitZone::Torso;
	switch ( part ) {
		case anatomy::Pelvis:
			return ::engine::combat::HitZone::Pelvis;
		case anatomy::Head:
			return ::engine::combat::HitZone::Head;
		case anatomy::Neck:
			return ::engine::combat::HitZone::Neck;
		case anatomy::ArmL:
		case anatomy::ForearmL:
		case anatomy::CuffL:
			return ::engine::combat::HitZone::LeftArm;
		case anatomy::HandL:
			return ::engine::combat::HitZone::LeftHand;
		case anatomy::ArmR:
		case anatomy::ForearmR:
		case anatomy::CuffR:
			return ::engine::combat::HitZone::RightArm;
		case anatomy::HandR:
			return ::engine::combat::HitZone::RightHand;
		case anatomy::Carried:
			return ::engine::combat::HitZone::Weapon;
		case anatomy::ThighL:
		case anatomy::CalfL:
			return ::engine::combat::HitZone::LeftLeg;
		case anatomy::FootL:
			return ::engine::combat::HitZone::LeftFoot;
		case anatomy::ThighR:
		case anatomy::CalfR:
			return ::engine::combat::HitZone::RightLeg;
		case anatomy::FootR:
			return ::engine::combat::HitZone::RightFoot;
		case anatomy::Thorax:
		case anatomy::Lumbar:
		case anatomy::Ribs:
		default:
			return ::engine::combat::HitZone::Torso;
	}
}

inline ::engine::combat::WeaponProfile engineWeaponFor( const Shape& shape, const Transfer& t,
														float surfaceRestitution ) noexcept {
	::engine::combat::WeaponProfile w = ::engine::combat::WeaponProfile::armingSword();
	if ( shape.object == Object::Stone || shape.object == Object::Glass || shape.object == Object::Wood ||
		 shape.object == Object::Porcelain ) {
		const float mass = std::clamp( shape.massKg > 0.f ? shape.massKg : 5.f, 0.1f, 4999.f );
		w = ::engine::combat::WeaponProfile::fallingMasonry( mass, std::max( 100.f, t.areaCm2 * 100.f ) );
	} else if ( shape.object != Object::Sword && shape.object != Object::Guard && shape.object != Object::Claw &&
				shape.object != Object::Beak ) {
		w = ::engine::combat::WeaponProfile::warhammer();
	}
	w.massKg = std::clamp( shape.massKg > 0.f ? shape.massKg : w.massKg, 0.05f, 4999.f );
	w.effectiveArmCouplingKg = 0.f;
	w.tipAreaMm2 = std::max( 1.0f, t.areaCm2 * 100.f );
	w.restitution = ::engine::combat::clamp01( surfaceRestitution );
	w.inertiaAboutGripKgM2 = std::max( 0.01f, w.inertiaAboutGripKgM2 );
	return w;
}

inline ::engine::combat::ArmorTissueStack engineArmorStackFor( const Part& part ) noexcept {
	constexpr auto presets = ::game::orra::combat::ArmorPresetsConfig::defaults();
	if ( hardSurface( part.surface ) )
		return ::engine::combat::ArmorTissueStack::plateKnight();
	if ( part.surface == Medium::Textile || part.surface == Medium::Hide || part.surface == Medium::Feather )
		return presets.nellTailoredCoat();
	if ( part.surface == Medium::Wood || part.surface == Medium::Cable )
		return presets.watchHarness();
	return ::engine::combat::ArmorTissueStack::unarmoredFlesh();
}

inline bool resolveEngineStrike( const Hit& hit, const Part& part, const Transfer& t,
								 ::engine::combat::StrikeResolution& out ) noexcept {
	const float surfaceRest = restitution( part.surface );
	::engine::combat::StrikeInput strike{};
	strike.modality = engineModalityFor( hit.shape.action );
	strike.hitZone = engineHitZoneFor( hit.recipient, hit.site.part, hit.shape.action );
	strike.worldPosCm = hit.contact.pointCm;
	// Engine DamageModel expects outward surface normal; Saint Orra Hit::contact.normal points inward.
	strike.impactNormal = -hit.contact.normal;
	strike.incomingVelMps = hit.contact.velocityMps;
	strike.bladeEdgeDir = ::engine::combat::safeNormalize( hit.contact.velocityMps, hit.contact.normal );
	strike.tangentialDrawMps = std::max( 0.f, t.slipMps );
	strike.contactDurationSec = ::engine::core::SimulationTick;
	strike.contactAreaCm2 = std::max( 0.01f, t.areaCm2 );
	strike.impactHeightCm = std::max( 0.f, float( hit.contact.pointCm.z ) );
	strike.explicitEnergyJ = std::max( 0.f, t.energyJ );
	strike.weapon = engineWeaponFor( hit.shape, t, surfaceRest );

	::engine::combat::GuardGeometryState guardState{};
	guardState.active = hit.guarded || hit.shape.action == Action::Deflect;
	guardState.guardNormal = -hit.contact.normal;
	guardState.timingDeltaSec = hit.shape.action == Action::Deflect ? 0.03f : 0.35f;
	guardState.armCapacity = 1.f;

	const ::engine::combat::ArmorTissueStack armorStack = engineArmorStackFor( part );
	const ::engine::combat::EnvironmentContactContext envCtx{};
	const auto resolved = ::engine::combat::resolveStrikeDirectInto(
		strike, guardState, armorStack, envCtx, out, ::engine::combat::StylizationProfile::realismDefault(),
		std::clamp( part.coupledKg, 10.f, 5000.f ) );
	ORRA_MARK_MODULE_RAN( "Combat/DamageModel" );
	return bool( resolved );
}

inline Response evaluate( const Hit& hit, const Part& part ) {
	if ( !part.valid() )
		throw std::invalid_argument( "Undefined tissue" );
	const Medium m = part.surface;
	const bool hard = hardSurface( m ), loose = looseSurface( m );
	Response r;
	const auto& p = hit.shape;
	// A passing hex carries an effect only. Preserve the real crossing
	// and chart without creating load, marks, particles, or an impulse.
	if ( p.delivery == Delivery::Hex ) {
		if ( !hit.valid() )
			throw std::invalid_argument( "Invalid spell contact" );
		if ( simd_dot( hit.contact.velocityMps, hit.contact.normal ) > 0.f )
			r.outcome.applied = p.effect;
		return r;
	}
	const bool edged = p.action == Action::Pierce || p.action == Action::Slice;
	const bool piercing = p.action == Action::Pierce;
	const bool slide = p.action == Action::Sweep || p.action == Action::Slice;
	const bool press = p.action == Action::Pin;
	const auto t = r.transfer = resolve( hit, part.coupledKg, friction( m ), restitution( m ) );
	if ( !t.moving() )
		return r;
	::engine::combat::StrikeResolution engineRes{};
	if ( resolveEngineStrike( hit, part, t, engineRes ) ) {
		r.engineDefense = engineRes.defense;
		r.engineBladeZone = engineRes.contactBladeZone;
		r.engineHitstopSec = engineRes.hitstopSeconds;
		r.engineConservedWorkJ = engineRes.energy.accountedSumJ();
	}
	// Effective area sets localization, not the impulse. A closing or
	// braking drive changes the loading envelope at equal approach speed.
	// Do not add m*a*dt to momentum already measured at the contact.
	const float drive = t.closingMps2 * .008f;
	const float loading = 1.f + .23f * drive / ( 1.f + t.normalMps + std::abs( drive ) );
	const float glide = rise( t.slideNs * .09f );
	const float compact = 1.f / ( 1.f + sqrtf( t.areaCm2 ) * .115f );
	const float coupling = p.object == Object::Swarm	 ? .52f
						   : p.object == Object::Shade	 ? .68f
						   : p.object == Object::Water	 ? .73f
						   : p.object == Object::Guard	 ? .79f
						   : p.object == Object::Knuckle ? 1.08f
														 : 1.f;
	const float work = t.energyJ * loading * part.compliance * coupling;
	r.body = rise( ( t.normalNs + .75f * t.slideNs ) * ( press ? .037f : .024f ) );
	r.local =
		rise( work * ( .0045f + .063f * compact * compact ) ) * ( p.action == Action::Graze ? .55f : 1.f );
	if ( r.local < .001f ) {
		if ( m == Medium::Textile )
			r.change = Change::Flex;
		r.local = 0.f;
		return r;
	}
	const float opening = edged							? ( piercing ? .86f : .76f ) + .14f * glide
						  : p.action == Action::Graze	? .34f
						  : p.action == Action::Deflect ? .25f
														: ( slide ? .26f : .08f ) * glide;
	r.strain = unit( r.local * part.articulation * ( .21f + .58f * opening + .15f * compact + .15f * glide ) );
	r.stain = r.local * ( edged ? .32f : .93f );
	r.cut = unit( r.local * opening );
	r.sizeCm = .68f + ( edged ? 1.55f : std::min( 9.8f, .43f * sqrtf( t.areaCm2 ) + 1.7f ) ) * sqrtf( r.local );
	r.spanCm = r.sizeCm * ( slide ? 1.42f + glide : piercing ? 1.18f : 1.09f );
	// Moving water loads the recipient and wets the struck layers.
	// Never infer a split seam, an iron spark or an incision from a
	// fluid patch. A reciprocal contact can still disperse a current.
	if ( p.object == Object::Water ) {
		r.change = Change::Disperse;
		r.debris = Debris::Spray;
		r.cut = r.stain = 0.f;
	} else if ( loose ) {
		r.change = Change::Disperse;
		r.debris = m == Medium::Water ? Debris::Spray : Debris::Smoke;
		r.cut = r.stain = 0.f;
		r.fracture = .38f * r.local;
	} else if ( hard || m == Medium::Wood || m == Medium::Cable ) {
		const bool brittle = m == Medium::Glass || m == Medium::Porcelain;
		r.fracture = unit( ( brittle			 ? .96f
							 : m == Medium::Iron ? .28f
												 : .63f ) *
						   r.local * ( .72f + .51f * compact ) );
		r.stain = 0.f;
		r.cut = 0.f;
		r.change = m == Medium::Iron ? Change::Dent : m == Medium::Cable ? Change::Tear : Change::Crack;
		r.debris = m == Medium::Wood	? Debris::Splinter
				   : m == Medium::Stone ? Debris::Dust
				   : m == Medium::Iron	? Debris::Spark
				   : m == Medium::Cable ? Debris::Oil
										: Debris::Chip;
	} else {
		r.change = piercing					   ? Change::Puncture
				   : p.action == Action::Slice ? Change::Cut
				   : r.cut > .087f			   ? Change::Scour
											   : Change::Bruise;
		r.debris = r.cut > .061f ? Debris::Blood : Debris::None;
		// A paid impact can move an intact textile. Uncharted surfaces
		// have no identified seam, weave direction or worn panel.
		if ( m == Medium::Textile ) {
			const auto& cloth = resources::FabricResponse::Encounter.data;
			const bool torn = t.energyJ * part.compliance >= t.areaCm2 * cloth.warpJcm2;
			r.cut = torn ? std::max( r.cut, r.local * ( .32f + .33f * glide ) ) : 0.f;
			r.change = torn ? Change::Tear : Change::Flex;
			r.debris = torn ? Debris::Thread : Debris::None;
			r.stain = 0.f;
		} else if ( m == Medium::Feather ) {
			r.cut = std::max( r.cut, r.local * ( .32f + .33f * glide ) );
			r.change = Change::Tear;
			r.debris = Debris::Pinion;
		}
		r.fracture =
			part.detachable && r.change != Change::Flex ? ( .91f * r.cut + .097f * r.local * glide ) : 0.f;
	}
	return r;
}

// Motion and functional loss have different time scales. Suppression
// attacks quickly. A torn actuator does not mend when effort recovers.
struct Condition {
	float stain = 0, opening = 0, strain = 0, integrityLoss = 0;
	float shock = 0, inhibition = 0, separation = 0;
	bool disabled = false, detached = false;
	float function() const { return 1.f - unit( inhibition ); }
	void load( const Response& r, bool detachable ) {
		stain = unionOf( stain, r.stain );
		opening = unionOf( opening, r.cut );
		strain = unionOf( strain, r.strain );
		integrityLoss = unionOf( integrityLoss, r.fracture );
		shock = unionOf( shock, r.local );
		detached |= detachable && integrityLoss >= .84f;
		disabled |= detached || integrityLoss >= .64f || strain >= .68f;
	}
	bool changing() const {
		if ( shock > 0 || stain > 0 || opening > 0 || strain > 0 || ( detached && separation < 1 ) )
			return true;
		if ( disabled && !detached && integrityLoss < .64f )
			return true;
		return inhibition != ( disabled ? 1.f : .69f * integrityLoss );
	}
	void advance( float dt, const ::game::orra::combat::DamageConfig& cfg = {} ) {
		if ( !changing() )
			return;
		const auto fade = [=]( float& x, float amount ) { x = std::max( 0.f, x - dt * amount ); };
		fade( shock, cfg.shockFade );
		fade( stain, cfg.stainFade );
		fade( opening, cfg.openingFade );
		fade( strain, cfg.strainFade );
		// Release through a separate threshold. An organic part may
		// regain use, a shattered joint stays broken.
		if ( !detached && integrityLoss < cfg.detachDisableThreshold && strain < cfg.strainReleaseThreshold )
			disabled = false;
		float goal = disabled ? 1.f : unit( strain + .24f * opening + .69f * integrityLoss + .19f * shock );
		inhibition = ::engine::graph::expDecay(
			inhibition, goal, goal > inhibition ? cfg.inhibitionRiseRate : cfg.inhibitionFallRate, dt );
		if ( std::abs( goal - inhibition ) < 1.e-5f )
			inhibition = goal;
		if ( detached )
			separation = unit( separation + dt * 6.f );
	}
	bool valid() const {
		for ( float v : { stain, opening, strain, integrityLoss, shock, inhibition, separation } )
			if ( !( v >= 0.f && v <= 1.f ) )
				return false;
		return ( !detached || disabled ) && ( detached || separation == 0.f );
	}
	bool operator==( const Condition& ) const = default;
};
// Apply gameplay loss after the site has taken wear. A blocked hit can
// dent its own surface and move the wearer without a second body contact.
inline combat::Outcome settle( combat::Vitality& vitals, const Hit& hit, const Part& part,
							   const Condition& site, const Response& response,
							   const resources::CombatProfile::Data& profile ) {
	ORRA_MARK_MODULE_RAN( "Combat/DamageModel" );
	using enum combat::Guard;
	const auto policy = graph::CombatCover::evaluate( { .armor = part.armor,
														.wear = site.integrityLoss,
														.disabled = site.disabled,
														.held = hit.guarded,
														.blockScale = profile.blockScale,
														.resistAt = profile.resistAt } );
	const bool block = policy.blocked;
	const auto guard = hit.shape.action == Action::Deflect				? Turned
					   : part.armor == 0.f								? Open
					   : site.disabled || ( block && response.gaveWay ) ? Broken
					   : block											? Blocked
																		: Covered;
	// An isolated elastic cloth response carries its local impulse
	// without declaring a body contact or a status transfer.
	if ( part.surface == Medium::Textile && response.change == Change::Flex )
		return { 0, guard, combat::Effect::None };
	const auto effect = policy.suppress ? combat::Effect::None : hit.shape.effect;
	// These are points in a fictional encounter. Site loading, movement
	// and motor loss are already solved and retain the original response.
	const float scale = policy.scale;
	// The world reports the whole constraint impulse and a separate
	// allocation of irreversible work to the fitted site. Keep the
	// full impulse for balance and presentation. Gate the body term
	// in the game score by the local response so its cost goes to zero
	// with the work, even if a large fitting absorbed the same stop.
	const float bodyCost =
		hit.shape.delivery == Delivery::Environmental ? response.body * response.local : response.body;
	const float cost = profile.localPoints * response.local + profile.bodyPoints * bodyCost +
					   profile.strainPoints * response.strain;
	const auto points = uint32_t( cost * scale + .5f );
	return { vitals.lose( points, effect, block ), guard, effect };
}
} // namespace orra::impact

namespace game::orra::combat {
using ::orra::impact::engineMaterialFor;
} // namespace game::orra::combat
