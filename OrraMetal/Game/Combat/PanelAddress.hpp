#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include <limits>
#include "Resources/Generated/FabricResponse.hpp"

namespace orra::fabric {
// A worn panel has a stable authored cut. The owner and its binding
// generation live on the contact endpoint, never in this static adapter.
using Profile = resources::FabricResponse::Data;
inline constexpr const Resource<Profile>& profile( weave::Material k ) {
	namespace f = resources::FabricResponse;
	switch ( k ) {
		case weave::Broadcloth:
			return f::Broadcloth;
		case weave::Taffeta:
			return f::Taffeta;
		case weave::Lawn:
			return f::Lawn;
		case weave::Scallop:
			return f::Scallop;
		case weave::Velvet:
			return f::Velvet;
		case weave::Twill:
			return f::Twill;
		case weave::SilkTape:
			return f::SilkTape;
		case weave::Knit:
			return f::Knit;
		case weave::Canvas:
			return f::Canvas;
		case weave::Gauze:
			return f::Gauze;
		case weave::Hide:
			return f::Hide;
		case weave::Count:
			break;
	}
	throw std::invalid_argument( "Unknown textile profile" );
}
struct PanelAddress {
	uint64_t cut; // one-based within the binding
	Uuid material;
	V2 grid; // column along fill, row along warp
	float roomCm;
	bool circular;
};
inline PanelAddress atGuide( const DressStudy& s, unsigned index ) {
	if ( index >= s.panel.guide.size() )
		throw std::invalid_argument( "Missing garment guide" );
	const auto& g = s.panel.guide[index];
	for ( unsigned k = 0; k < DressStudy::Cuts; ++k ) {
		const auto& f = s.cut[k];
		if ( index < f.base )
			continue;
		const auto rel = index - f.base;
		const auto count = uint64_t( f.columns ) * f.rows;
		if ( rel >= count )
			continue;
		if ( f.columns < 2 || f.rows < 2 || f.base + count > s.panel.guide.size() || f.material != g.fabric ||
			 !( g.freeM >= 0 && std::isfinite( 100.f * g.freeM ) ) )
			throw std::invalid_argument( "Invalid garment guide" );
		return { k + 1,
				 profile( f.material ).uuid,
				 { float( rel % f.columns ), float( rel / f.columns ) },
				 100.f * g.freeM,
				 f.pattern != DressStudy::Fan };
	}
	throw std::invalid_argument( "Unregistered garment guide" );
}
inline PanelAddress atPin( const DressStudy& s, size_t slot ) {
	if ( slot >= s.pins.size() )
		throw std::invalid_argument( "Missing garment pin" );
	const auto& p = s.pins[slot];
	auto loc = atGuide( s, p.tap( 0 ) );
	const auto& f = s.cut[loc.cut - 1];
	const auto a = p.tap( 0 ), u = unsigned( loc.grid.x );
	const auto b = u + 1 < f.columns ? a + 1 : loc.circular ? a - u : a;
	if ( loc.grid.y >= f.rows - 1 || p.tap( 1 ) != b || p.tap( 2 ) != a + f.columns ||
		 p.tap( 3 ) != b + f.columns )
		throw std::invalid_argument( "Pin crosses a cut or loses a guide" );
	if ( a != b )
		loc.grid.x += ( p.st & 65535u ) / 65535.f;
	if ( loc.circular && loc.grid.x >= f.columns )
		loc.grid.x -= f.columns;
	loc.grid.y += ( p.st >> 16 ) / 65535.f;
	loc.roomCm = weave::LayerSite::from( p ).reachCm( s.panel.guide );
	if ( !( loc.roomCm >= 0 && std::isfinite( loc.roomCm ) ) )
		throw std::invalid_argument( "Invalid textile allowance" );
	return loc;
}
// For material triangle receipts only. Interpolate across the short
// side of a periodic chart. There is no implicit sewn edge at the wrap.
inline PanelAddress onTriangle( const DressStudy& s, std::array<uint32_t, 3> sites, V3 weights ) {
	const float sum = weights.x + weights.y + weights.z;
	if ( sites[0] == sites[1] || sites[0] == sites[2] || sites[1] == sites[2] ||
		 !( simd_all( weights >= 0.f ) &&
			std::abs( sum - 1.f ) <= 8.f * std::numeric_limits<float>::epsilon() ) )
		throw std::invalid_argument( "Invalid textile interpolation" );
	weights /= sum;
	auto find = [&]( unsigned site ) {
		auto it = std::lower_bound( s.pins.begin(), s.pins.end(), site,
									[]( const DressPin& p, unsigned key ) { return p.site < key; } );
		if ( it == s.pins.end() || it->site != site )
			throw std::invalid_argument( "Unbound textile corner" );
		return atPin( s, size_t( it - s.pins.begin() ) );
	};
	auto p = find( sites[0] );
	const float period = float( s.cut[p.cut - 1].columns );
	V2 offset{};
	float allowance = p.roomCm * weights.x;
	float first = 0, last = 0;
	for ( unsigned k = 1; k < 3; ++k ) {
		const auto q = find( sites[k] );
		if ( q.cut != p.cut )
			throw std::invalid_argument( "Triangle crosses panels" );
		auto delta = q.grid - p.grid;
		if ( p.circular ) {
			delta.x = std::remainder( delta.x, period );
			first = std::min( first, float( delta.x ) );
			last = std::max( last, float( delta.x ) );
			if ( last - first >= .5f * period )
				throw std::invalid_argument( "Ambiguous periodic face" );
		}
		offset += delta * weights[k];
		allowance += q.roomCm * weights[k];
	}
	p.grid += offset;
	if ( p.circular ) {
		if ( p.grid.x < 0 )
			p.grid.x += period;
		if ( p.grid.x >= period )
			p.grid.x -= period;
	}
	p.roomCm = allowance;
	return p;
}
inline const weave::Edge& stitch( const DressStudy& s, unsigned edge ) {
	if ( edge >= s.panel.edge.size() || s.panel.edge[edge].axis != weave::Axis::Stitch )
		throw std::invalid_argument( "Missing stitch witness" );
	const auto& pair = s.panel.edge[edge];
	if ( pair.a >= s.panel.guide.size() || pair.b >= s.panel.guide.size() || pair.a == pair.b )
		throw std::invalid_argument( "Lost stitch anchor" );
	return pair;
}
} // namespace orra::fabric
