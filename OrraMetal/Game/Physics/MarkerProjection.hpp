#pragma once
#include "Game/Physics/Marker.hpp"
#include "Game/Physics/SurfaceProjection.hpp"

namespace orra::physics::marker {
inline surface::Anchor faceAnchor( unsigned index, const Table& mesh, const surface::Site& site ) {
	if ( index >= slots || !index || !members[index] || mesh.count[index] > stride )
		return {};
	const auto* profile = surface::finish( site.material );
	if ( !profile || profile->data.substance != members[index]->data.substance )
		return {};
	const auto triangles = std::span<const Corner>( mesh.corners ).subspan( index * stride, mesh.count[index] );
	return surface::projectShell( site, triangles, []( const Corner& c ) -> V3 { return c.p.xyz; } );
}
inline surface::Anchor project( uint64_t id, const surface::Site& site ) {
	if ( !id || site.receiver != id )
		return {};
	// Analytic glass and unrelated district shapes retain native charts.
	const auto index = slot( id );
	return index ? faceAnchor( index, table(), site ) : surface::Anchor::native();
}
} // namespace orra::physics::marker
