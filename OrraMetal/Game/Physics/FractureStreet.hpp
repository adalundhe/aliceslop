#pragma once
#include "Game/Physics/FractureGraph.hpp"
#include "Game/City/City.hpp"
#include "Resources/Generated/Breakable.hpp"
#include "Resources/Generated/BreakablePart.hpp"

namespace orra::physics::fracture {
using Blueprint = Resource<resources::Breakable::Data>;
using Member = Resource<resources::BreakablePart::Data>;

// Explicit variant slots preserve the seeded layout when rows move.
// The same resource UUID owns the compiled pattern used by each site.
inline constexpr auto variants = []() {
	std::array<const Blueprint*, resources::Breakable::all.size()> out{};
	for ( const auto& model : resources::Breakable::all ) {
		const auto& d = model.data;
		if ( !model.uuid || d.variant >= out.size() || out[d.variant] || !d.memberCount ||
			 d.memberCount > pieceLimit ||
			 !(d.laneCm >= 0 && d.edgeCm >= 0 && d.laneStepCm >= 0 && d.edgeStepCm >= 0 &&
			   d.laneCm + 3 * d.laneStepCm < .5f * City::block &&
			   d.edgeCm + 3 * d.edgeStepCm < .5f * City::block && d.yawRad >= -std::numbers::pi_v<float> &&
			   d.yawRad <= std::numbers::pi_v<float>))
			throw std::invalid_argument( "Invalid breakable variant" );
		out[d.variant] = &model;
	}
	return out;
}();

// Validate all references before publishing the graph. An ordinal is
// part of the persisted member ID. Never compact missing input rows.
inline Pattern assemble( const Blueprint& model, std::span<const Member> parts ) {
	const auto count = model.data.memberCount;
	if ( !count || count > pieceLimit || !model.uuid )
		throw std::invalid_argument( "Invalid breakable size" );
	std::array<const Member*, pieceLimit> ordered{};
	for ( const auto& part : parts ) {
		const auto& d = part.data;
		if ( !part.uuid || !resources::Breakable::find( d.assembly ) )
			throw std::invalid_argument( "Unknown breakable parent" );
		if ( d.assembly != model.uuid )
			continue;
		if ( d.ordinal >= count || ordered[d.ordinal] )
			throw std::invalid_argument( "Invalid breakable ordinal" );
		ordered[d.ordinal] = &part;
	}
	Pattern out;
	for ( unsigned i = 0; i < count; ++i ) {
		if ( !ordered[i] )
			throw std::invalid_argument( "Missing breakable ordinal" );
		const auto& d = ordered[i]->data;
		const auto* material = resources::Matter::find( d.substance );
		if ( !material )
			throw std::invalid_argument( "Missing breakable material" );
		out.member( Material( material->data.materialSlot ), d.centreCm, d.sizeCm, d.anchored );
	}
	out.validate();
	return out;
}

struct Street {
	static constexpr int columns = int( City::width / City::block ), rows = int( City::depth / City::block );
	static constexpr unsigned perCrossing = 2, addresses = columns * rows * perCrossing;
	static constexpr unsigned maxSites = 9 * perCrossing;
	static_assert( variants.size() == perCrossing );

	static Region locate( V3 focus ) {
		auto crossing = []( float cm, int span ) {
			return std::clamp( int( std::round( cm / City::block ) ), -span / 2, span / 2 );
		};
		return { crossing( focus.x, columns ), crossing( focus.y, rows ) };
	}
	static void visit( Region region, auto offer ) {
		for ( int y = region.y - 1; y <= region.y + 1; ++y )
			for ( int x = region.x - 1; x <= region.x + 1; ++x ) {
				if ( x < -columns / 2 || x >= columns / 2 || y < -rows / 2 || y >= rows / 2 )
					continue;
				const unsigned index = ( y + rows / 2 ) * columns + x + columns / 2;
				for ( unsigned side = 0; side < perCrossing; ++side )
					offer( index * perCrossing + side );
			}
	}
	static Placement place( unsigned address ) {
		// The fronts turn towards the intersection. Leave the compass,
		// street channels, lamps and stair approaches unobstructed.
		const unsigned index = address / perCrossing, side = address % perCrossing;
		const int x = int( index % columns ) - columns / 2, y = int( index / columns ) - rows / 2;
		const unsigned seed = unsigned( mix( index ) );
		const float sign = side ? 1.f : -1.f;
		const unsigned variant = side == ( ( seed >> 9 ) & 1 );
		const auto& d = variants[variant]->data;
		const float lane = d.laneCm + d.laneStepCm * ( ( seed >> ( side * 4 ) ) & 3 );
		const float edge = d.edgeCm + d.edgeStepCm * ( ( seed >> ( side * 4 + 2 ) ) & 3 );
		const V3 base{ x * City::block + lane, y * City::block + sign * edge, 0 };
		return { variant, base, simd_quaternion( -sign * d.yawRad, V3{ 0, 0, 1 } ).vector };
	}
	static const Resource<Pattern>& resource( unsigned type ) {
		static const auto catalogue = []<size_t... I>( std::index_sequence<I...> ) {
			return std::array<Resource<Pattern>, sizeof...( I )>{ Resource<Pattern>{
				variants[I]->uuid, assemble( *variants[I], resources::BreakablePart::all ) }... };
		}( std::make_index_sequence<variants.size()>{} );
		return catalogue.at( type );
	}
	static const Pattern& pattern( unsigned type ) { return resource( type ).data; }
};
} // namespace orra::physics::fracture
