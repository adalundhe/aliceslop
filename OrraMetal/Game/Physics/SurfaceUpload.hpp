#pragma once
#include "Game/Physics/Coating.hpp"
#include "Game/Physics/SurfaceDraw.h"
#include "Resources/Generated/ParticleOptics.hpp"
#include <optional>

namespace orra::physics {
// Only the observer owns this transient directory. The solver never
// sees a frame slot, chart rank or camera decision. Capture in stable
// member order and seal only after final instance addresses are known.
class SurfaceUpload {
	SurfaceDraw* draw;
	SurfaceLinks links;
	std::optional<chart_grid::Packing> expanded;

public:
	SurfaceUpload( SurfaceDraw* marks, const Coating& field, const District& district, const RigidWorld& world,
				   V3 focus, V3 toRender, uint64_t step, float wetness, float airC, const surface::Lens* lens,
				   const StreetFilm* film = nullptr )
		: draw( marks ) {
		if ( !draw )
			return;
		draw->filmSeconds = film ? film->ageSeconds() : 0.f;
		draw->gravityMmS2 = film ? 1000.f * film->surfaceGravityMps2() : 0.f;
		draw->page.count = draw->page.dropped = draw->page.spare[0] = draw->page.spare[1] = 0;
		draw->atlas.count = draw->atlas.town = draw->atlas.used = draw->atlas.unbound = 0;
		if ( !field.ledger.size() )
			return;
		if ( field.ledger.size() > links.owners.size() )
			links.expanded = &expanded.emplace( draw->atlas );
		draw->page = field.pack( district, world, focus, toRender, &links.owners, step, wetness, airC, lens,
								 links.expanded, film );
		if ( !draw->page.count )
			return;
		const auto& dust = resources::ParticleOptics::Dust.data;
		if ( dust.matter != matterResource( Material::Dust ).uuid )
			throw std::logic_error( "Incorrect powder optics" );
		draw->powder = simd_make_float4( dust.albedo, dust.roughness );
		std::fill_n( draw->frameSlot, links.owners.size(), 0u );
		links.draw = draw;
	}
	SurfaceUpload( const SurfaceUpload& ) = delete;
	SurfaceUpload& operator=( const SurfaceUpload& ) = delete;
	const SurfaceLinks& bindings() const { return links; }
	void finish( unsigned volumeBase ) {
		if ( expanded )
			expanded->finish();
		if ( draw )
			draw->volumeBase = volumeBase;
	}
};
} // namespace orra::physics
