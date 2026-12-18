#pragma once
#include "Game/City/City.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Fracture.hpp"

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
	// Ownership is explicit. A wall, a trap or a grate may have a
	// coplanar upper face without being a receiving bed.
	std::vector<std::pair<uint64_t, uint64_t>> receivers;
	bool ownsBed( uint64_t reach, uint64_t solid ) const {
		return std::binary_search( receivers.begin(), receivers.end(), std::pair{ reach, solid } );
	}
	std::array<uint64_t, solidLimit> streets{};
	unsigned streetCount = 0;
	struct Grate {
		uint64_t id;
		uint32_t port;
		float thicknessCm;
	};
	std::vector<Grate> grates;
	const Grate* grate( uint64_t id ) const {
		const auto it = std::lower_bound( grates.begin(), grates.end(), id,
										  []( const Grate& g, uint64_t key ) { return g.id < key; } );
		return it == grates.end() || it->id != id ? nullptr : &*it;
	}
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
		grates.clear();
		fixed = still = total = 0;
		std::array<FluidBox, FluidWorld::maxBoxes> liquid{};
		unsigned wet = 0;
		std::vector<water::Skin> sections;
		std::vector<water::Rim> rims;
		struct Bed {
			uint64_t id;
			V3 lo, hi;
		};
		std::vector<Bed> beds;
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
				if ( b.spillDepthCm > 0 )
					rims.push_back( { key, .01 * double( b.spillDepthCm ) } );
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
			if ( b.liquidBed )
				beds.push_back( { source, p - h, p + h } );
			if ( b.streetGrate ) {
				// Pair the actual non-solid casting with the co-authored port in
				// parcel coordinates. Width alone cannot identify an open grate.
				uint32_t port = 0;
				for ( const auto& outlet : city.outlets( parcel ) ) {
					if ( outlet.source != City::Source::Drain || !outlet.inlet )
						continue;
					const auto centre =
						( parcel.origin.xy - origin.xy ) + outlet.centre.xy + outlet.inlet.centreOffsetCm;
					if ( !simd_all( simd_abs( centre - p.xy ) <= .01f ) )
						continue;
					if ( port )
						throw std::logic_error( "Two ports own a grate" );
					port = outlet.id;
				}
				if ( !port || b.streetReceiver )
					throw std::logic_error( "Unregistered or overlapping grate" );
				grates.push_back( { source, port, 2.f * h.z } );
			}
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
		std::sort( grates.begin(), grates.end(), byId );
		std::sort( liquid.begin(), liquid.begin() + wet, byId );
		if ( !fluid.setWater( { liquid.data(), wet } ) )
			throw std::runtime_error( "Invalid streamed water volumes" );
		fluid.setMargins( sections );
		if ( !fluid.setRims( rims ) )
			throw std::logic_error( "Invalid hydraulic rim survey" );
		receivers.clear();
		for ( const auto& slab : beds )
			for ( unsigned i = 0; i < wet; ++i ) {
				const auto& reach = liquid[i];
				const float tol =
					4.f * std::numeric_limits<float>::epsilon() * std::max( 1.f, std::abs( reach.lowCm.z ) );
				if ( std::abs( slab.hi.z - reach.lowCm.z ) <= tol &&
					 simd_all( simd_max( slab.lo.xy, reach.lowCm.xy ) <
							   simd_min( slab.hi.xy, reach.highCm.xy ) ) )
					receivers.emplace_back( reach.id, slab.id );
			}
		std::sort( receivers.begin(), receivers.end() );
	}
};
} // namespace orra::physics
