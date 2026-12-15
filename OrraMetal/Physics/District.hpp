#pragma once
#include "City.hpp"
#include "Boundary.hpp"
#include "Shelter.hpp"
#include "Fluid.hpp"
#include "Fracture.hpp"

namespace orra::physics {
// Simulation coordinates follow the same snapping grid as the streamed
// city. They are independent of camera updates and the offline audio pass.
inline V3 districtOrigin( V3 worldCm ) {
	const float interval = .5f * City::block;
	return { roundf( worldCm.x / interval ) * interval, roundf( worldCm.y / interval ) * interval, 0 };
}
struct District {
	static constexpr unsigned limit = 2048, dynamicLimit = 384;
	static constexpr unsigned solidLimit = limit - dynamicLimit - FractureWorld::maxIntact;
	static constexpr float reachCm = 3900;
	Shelter shelter;
	std::array<uint64_t, solidLimit> streets{};
	unsigned streetCount = 0;
	bool street( uint64_t id ) const {
		return std::binary_search( streets.begin(), streets.begin() + streetCount, id );
	}
	std::array<Collider, limit> shapes{};
	unsigned fixed = 0, still = 0, total = 0;
	std::span<const Collider> scene() const { return { shapes.data(), total }; }
	std::span<const Collider> moving() const { return scene().subspan( still ); }
	std::span<const Collider> staticBounds() const { return { shapes.data(), fixed }; }
	void fixtures( std::span<const Collider> props ) {
		if ( props.size() > FractureWorld::maxIntact )
			throw std::length_error( "Physics fixture budget" );
		std::copy( props.begin(), props.end(), shapes.begin() + fixed );
		still = total = fixed + unsigned( props.size() );
	}
	void load( const City& city, V3 origin, FluidWorld& fluid ) {
		shelter.load( city, origin );
		streetCount = 0;
		fixed = still = total = 0;
		std::array<FluidBox, FluidWorld::maxBoxes> liquid{};
		unsigned wet = 0;
		std::vector<water::Skin> sections;
		const auto profile = []( City::Matter m ) -> const water::WetProfile* {
			using namespace resources::Waterline;
			switch ( m ) {
				case City::Matter::Stone:
					return &Masonry;
				case City::Matter::Iron:
					return &Metal;
				case City::Matter::Glass:
					return &Vitric;
				case City::Matter::Wood:
					return &Timber;
				case City::Matter::Water:
					break;
			}
			throw std::invalid_argument( "Expected waterline solid" );
		};
		// Pages are immutable and shared with City. A wall can occupy
		// hundreds of 1 m tiles. Admit one record per stable source key
		// regardless of the order in which pages became resident.
		std::array<uint64_t, 4096> seen{};
		static_assert( seen.size() >= 2 * ( solidLimit + FluidWorld::maxBoxes ) );
		const auto accept = [&]( const City::Parcel& parcel, uint32_t raw, const City::Boundary& b ) {
			const V3 p = boundaryCentre( parcel, b, origin );
			const V3 h = b.half;
			if ( simd_any( simd_abs( p.xy ) - h.xy > reachCm ) || p.z - h.z > 2650 || p.z + h.z < -1600 )
				return;
			const uint64_t source = boundaryId( parcel, raw );
			unsigned slot = unsigned( ( source * 0x9e3779b97f4a7c15ull ) >> 52 );
			while ( seen[slot] && seen[slot] != source )
				slot = ( slot + 1 ) & 4095;
			if ( seen[slot] )
				return;
			seen[slot] = source;
			if ( !simd_all( h > .004f ) )
				throw std::invalid_argument( "Degenerate city boundary" );
			if ( b.liquid && b.matter != City::Matter::Water )
				throw std::invalid_argument( "Liquid fill on solid boundary" );
			if ( b.matter == City::Matter::Water ) {
				if ( wet >= liquid.size() )
					throw std::length_error( "Physics water budget" );
				// Preserve hydraulic identity if a parcel changes detail
				// and inserts solid records in front of a channel.
				const uint64_t key = liquidId( city, parcel, raw );
				liquid[wet++] = orra::physics::liquids::placed( key, p - h, p + h, b.liquid );
				const V3 offset = parcel.origin - origin;
				// The hydraulic volume is parcel-low relative. Edge positions
				// instead use the page's display origin. Bridge decks above the
				// water may affect the sky mask but never obstruct the wave path.
				for ( const auto& edge : city.waterEdges( parcel ) ) {
					const V3 low =
						offset + simd_min( simd_min( edge.a, edge.b ), simd_min( edge.topA, edge.topB ) );
					const V3 high =
						offset + simd_max( simd_max( edge.a, edge.b ), simd_max( edge.topA, edge.topB ) );
					if ( low.z > p.z + h.z || high.z < p.z + h.z || simd_any( high.xy < p.xy - h.xy ) ||
						 simd_any( low.xy > p.xy + h.xy ) )
						continue;
					sections.push_back( { key, edge.owner, offset + edge.a, offset + edge.b, offset + edge.topA,
										  offset + edge.topB, profile( edge.material ) } );
				}
				return;
			}
			if ( fixed >= solidLimit )
				throw std::length_error( "Physics scenery budget" );
			if ( b.streetReceiver )
				streets[streetCount++] = source;
			shapes[fixed++] = boundaryCollider( parcel, raw, b, origin );
		};
		const auto lo = StaticTile::at( origin.xy - reachCm );
		const auto hi = StaticTile::at( origin.xy + reachCm );
		for ( int y = lo.y - 1; y <= hi.y; ++y )
			for ( int x = lo.x - 1; x <= hi.x; ++x )
				city.forEachBoundary( StaticTile{ x, y }, accept );
		const auto byId = []( const auto& a, const auto& b ) { return a.id < b.id; };
		std::sort( shapes.begin(), shapes.begin() + fixed, byId );
		std::sort( streets.begin(), streets.begin() + streetCount );
		std::sort( liquid.begin(), liquid.begin() + wet, byId );
		if ( !fluid.setWater( { liquid.data(), wet } ) )
			throw std::runtime_error( "Invalid streamed water volumes" );
		fluid.setMargins( sections );
	}
};
} // namespace orra::physics
