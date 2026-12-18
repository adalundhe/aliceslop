#pragma once
#include "Game/Enemies/PillarSkin.h"
#include "Game/Combat/Injuries.hpp"

namespace orra::pillar {
static_assert( PillarCount == impact::Location::capacity );
inline constexpr float archMassKg = 13.8f;

// Effective moving masses and local yield are controls for this cast.
// Thin trim loses its rivets. Heavy plates and loaded hinges can jam
// without erasing the solid contact surface.
inline impact::Part profile( unsigned part ) {
	using enum impact::Medium;
	switch ( part ) {
		case PillarBelt:
			return { Iron, 86, .28f, .62f };
		case PillarRib:
		case PillarFlank:
			return { Iron, 61, .57f, .76f };
		case PillarHelm:
			return { Iron, 15, 1.76f, 2.4f };
		case PillarCollar:
			return { Iron, 27, 1.15f, 1.05f };
		case PillarCup:
		case PillarCounterCup:
			return { Iron, 46, .84f, 1.18f };
		case PillarArm:
		case PillarCounterArm:
			return { Iron, 35, .71f, 1.24f };
		case PillarCuff:
		case PillarCounterCuff:
			return { Iron, 24, 1.08f, 1.36f };
		case PillarHand:
		case PillarCounterHand:
			return { Iron, 17, 1.09f, 1.46f };
		case PillarGrip:
		case PillarCounterGrip:
			return { Iron, 4.8f, 1.78f, 2.4f };
		case PillarThigh:
		case PillarCounterThigh:
			return { Iron, 69, .57f, 1.46f };
		case PillarShin:
		case PillarCounterShin:
			return { Iron, 44, 1.21f, 1.96f };
		case PillarBoot:
		case PillarCounterBoot:
			return { Iron, 27, .55f, 1.31f };
		case PillarArch:
			return { Iron, archMassKg, 3.6f, 1.93f, true };
		case PillarWeb:
			return { Textile, 2.6f, 1.2f, 1.4f };
		case PillarThread:
			return { Textile, .21f, 2.8f, 2.3f };
		default:
			throw std::invalid_argument( "Unbound Broken Pillar anatomy" );
	}
}

inline impact::Shape contactShape( unsigned slot, bool disabled ) {
	using impact::Action;
	using impact::Object;
	const auto sample = [disabled]( Action verb, float kg, V2 patch ) {
		return impact::Shape{ Object::Steel, disabled ? Action::Graze : verb, disabled ? .38f * kg : kg,
							  patch };
	};
	switch ( slot ) {
		case PillarCup:
			return sample( Action::Strike, 68.f, V2{ 32, 26 } );
		case PillarArch:
			return sample( Action::Sweep, archMassKg, V2{ 12, 4.3f } );
		case PillarArm:
			return sample( Action::Sweep, 34.f, V2{ 24, 17 } );
		case PillarRib:
			return sample( Action::Pin, 84.f, V2{ 44, 31 } );
		case PillarHelm:
			return sample( Action::Strike, 13.f, V2{ 24, 17 } );
		case PillarCollar:
			return sample( Action::Pin, 27.f, V2{ 24, 14 } );
		case PillarShin:
			return sample( Action::Strike, 46.f, V2{ 20, 16 } );
		default:
			throw std::invalid_argument( "Unbound Broken Pillar contact" );
	}
}

// Never route a strike through a global damage factor. The knees, high
// shoulder train, loose helm and suspended web each have separate loads.
struct Damage {
	V4 support{};
	float arch = 0, helm = 0, web = 0, thread = 0;
	explicit Damage( const impact::Injuries& wounds ) {
		if ( !wounds.active() )
			return;
		const auto loss = [&]( unsigned n ) { return wounds.part( n ).inhibition; };
		const float belt = loss( PillarBelt );
		const float arm = std::max(
			{ loss( PillarArm ), loss( PillarCuff ), .7f * loss( PillarHand ), .46f * loss( PillarGrip ) } );
		const float near = std::max( { loss( PillarThigh ), loss( PillarShin ), loss( PillarBoot ) } );
		const float far =
			std::max( { loss( PillarCounterThigh ), loss( PillarCounterShin ), loss( PillarCounterBoot ) } );
		const float shoulder = std::max( { loss( PillarCup ), .86f * arm, .66f * loss( PillarRib ) } );
		const float balance =
			std::max( { loss( PillarCounterCup ), loss( PillarCounterArm ), loss( PillarCounterCuff ),
						loss( PillarCounterHand ), loss( PillarCounterGrip ), loss( PillarFlank ) } );
		helm = std::max( loss( PillarHelm ), loss( PillarCollar ) );
		arch = std::min( 1.f, wounds.part( PillarArch ).integrityLoss / .84f );
		web = loss( PillarWeb );
		thread = loss( PillarThread );
		support = {
			std::max( { belt, .81f * shoulder, near, .89f * far, .33f * balance, .47f * helm, .19f * web } ),
			shoulder, near, far };
	}
};
inline V3 world( V3 p ) {
	return { -p.x, -p.y, p.z };
}
} // namespace orra::pillar
