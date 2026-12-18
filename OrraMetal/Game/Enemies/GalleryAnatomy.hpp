#pragma once
#include "Game/Enemies/GallerySkin.h"
#include "Game/Combat/Injuries.hpp"

namespace orra::fall {
// Coupled masses, yield and articulation are authored response controls.
// The left hand wears a glove. Only the narrow metal circlet can separate.
inline impact::Part anatomy( unsigned k ) {
	using enum impact::Medium;
	constexpr impact::Part parts[]{
		{ Skin, 1.6f, 1.37f, 1.69f },	{ Skin, 2.2f, 1.33f, 1.57f },	   { Skin, 2.51f, 1.31f, 1.56f },
		{ Skin, 2.28f, 1.34f, 1.54f },	{ Skin, 3.47f, 1.18f, 1.27f },	   { Skin, 8.1f, 1.12f, 1.23f },
		{ Skin, 9.3f, 1.08f, 1.39f },	{ Iron, 4.2f, 1.38f, .26f, true }, { Skin, 11.4f, .92f, 1.34f },
		{ Skin, 15.2f, .91f, 1.09f },	{ Hide, 8.f, .82f, .74f },		   { Skin, 12.7f, .91f, 1.16f },
		{ Hide, 11.f, .69f, .87f },		{ Skin, 13.f, .98f, 1.23f },	   { Skin, 19.f, .91f, 1.12f },
		{ Textile, 8.7f, 1.08f, .22f }, { Textile, 3.7f, 1.3f, .34f },	   { Skin, 10.1f, 1.11f, 1.3f },
		{ Textile, 1.9f, 1.18f, .36f }, { Skin, 34.f, .89f, .81f },		   { Porcelain, .85f, 1.7f, .13f },
		{ Textile, 2.4f, 1.24f, .22f }, { Textile, 2.1f, 1.35f, .22f },	   { Textile, 4.9f, 1.04f, .41f } };
	static_assert( std::size( parts ) == GalleryCount && GalleryCount <= impact::Location::capacity );
	if ( k >= GalleryCount )
		throw std::invalid_argument( "Unknown Balcony part" );
	return parts[k];
}

struct Impairment {
	V4 support{};
	float train = 0, tangle = 0, throat = 0;
	unsigned grip = 0, disabled = 0;
	bool interrupted = false;
	bool permits( unsigned site ) const {
		if ( interrupted )
			return false;
		if ( site <= GalleryThumb )
			return !( disabled & ( 1u << site ) );
		return site != GalleryBracelet || !( grip & ( 1u << 20 ) );
	}
};
// Four floor contacts have separate load limits. A single disabled finger
// can no longer strike. Three lost fingers or a compromised chain make
// the reach fail. The opposite palm still arrests the fall.
inline Impairment impairment( const impact::Injuries& body ) {
	if ( !body.active() )
		return {};
	const auto& p = body.parts();
	auto lost = [&]( unsigned slot ) { return p[slot].inhibition; };
	Impairment r;
	r.support.x = std::max( lost( GalleryBoot ), .21f * lost( GalleryStocking ) );
	r.support.y = std::max( lost( GallerySole ), lost( GalleryShin ) );
	r.support.z =
		std::max( { lost( GalleryGlove ), lost( GallerySupport ), .23f * lost( GallerySleeveLeft ) } );
	r.support.w = std::max( { lost( GalleryPalm ), lost( GalleryWrist ), lost( GalleryForearm ),
							  lost( GalleryUpper ), .23f * lost( GallerySleeveRight ) } );
	float digits = 0;
	int unusable = 0;
	for ( unsigned d = 0; d <= GalleryThumb; ++d ) {
		const float loss = lost( d );
		const unsigned w = unsigned( loss * 15.f + .5f );
		if ( p[d].disabled )
			r.disabled |= 1u << d;
		r.grip |= w << ( 4 * d );
		digits += loss * ( d == GalleryThumb ? .28f : .18f );
		unusable += p[d].disabled;
	}
	if ( p[GalleryBracelet].detached )
		r.grip |= 1u << 20;
	r.support.w = impact::unionOf( r.support.w, std::max( .73f * digits, .69f * lost( GallerySupport ) ) );
	r.interrupted = unusable >= 3 || p[GalleryPalm].disabled || p[GalleryWrist].disabled ||
					p[GalleryForearm].disabled || p[GalleryUpper].disabled || p[GallerySupport].disabled;
	r.train = std::max( lost( GalleryTrain ), .27f * lost( GalleryBodice ) );
	r.tangle = lost( GalleryHair );
	r.throat = std::max( { lost( GalleryFace ), lost( GalleryChest ), .12f * lost( GalleryPearls ) } );
	return r;
}
} // namespace orra::fall
