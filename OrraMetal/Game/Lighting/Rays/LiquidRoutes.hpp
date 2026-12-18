#pragma once
#include "Game/Lighting/Rays/LiquidPublisher.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <vector>

namespace orra::lighting {
// The district visible to the camera is wider than the moving simulation.
// A rendered liquid always has an authored fill. Within the simulation
// it must read the current surface condition from the same hydraulic ID.
// Streaming changes the packed addresses, not their identities. Index 0
// is reserved so missing skin tags cannot select the next parcel's fill.
class LiquidRoutes {
	using Condition = physics::liquids::Condition;
	using Surface = physics::liquids::LiquidSurface;
	struct Reach {
		uint64_t id;
		unsigned row;
		V3 low, high;
	};
	std::array<unsigned, City::capacity> starts{};
	std::array<DistrictMedia, LiquidFillCount> cold{};
	std::vector<Reach> reaches;
	std::vector<unsigned> authored;

public:
	static_assert( ::engine::physics::thermo::fills::all.size() <= LiquidFillCount );
	unsigned start( const City::Parcel& p ) const { return starts.at( p.slot ); }
	size_t count() const { return reaches.size(); }
	void stream( const City& city, V3 origin, LiquidPublisher& publisher, const DistrictMedia& district ) {
		starts.fill( 0 );
		std::array<bool, LiquidFillCount> initialized{};
		reaches.clear();
		authored.clear();
		for ( const auto& p : city.parcels() ) {
			starts.at( p.slot ) = unsigned( reaches.size() );
			const auto b = city.boundaries( p );
			for ( size_t raw = 0; raw < b.size(); ++raw ) {
				const auto& v = b[raw];
				if ( v.matter != City::Matter::Water )
					continue;
				if ( reaches.size() >= LiquidRouteCount )
					throw std::length_error( "Too many rendered liquid boundaries" );
				const auto& source = v.liquid.fromWater();
				const auto key = physics::liquidId( city, p, uint32_t( raw ) );
				const auto& fills = ::engine::physics::thermo::fills::all;
				const auto slot = size_t( &source - fills.data() );
				const auto center = physics::boundaryCentre( p, v, origin );
				if ( !initialized.at( slot ) ) {
					const auto condition = Condition::from( source );
					const auto* profile = ::engine::physics::thermo::catalog::find( condition.material );
					if ( !profile )
						throw std::invalid_argument( "Unknown rendered fill" );
					const auto at =
						physics::liquids::evaluate( *profile, condition.kelvin, condition.surfacePa );
					const Surface sample{ key, center - v.half, center + v.half, profile, at };
					cold.at( slot ) = publisher.material( district, coating( sample ) );
					initialized[slot] = true;
				}
				reaches.push_back( { key, unsigned( authored.size() ), center - v.half, center + v.half } );
				authored.push_back( LiquidFillFirst + unsigned( slot ) );
			}
		}
		std::sort( reaches.begin(), reaches.end(),
				   []( const Reach& a, const Reach& b ) { return a.id < b.id; } );
		for ( size_t i = 1; i < reaches.size(); ++i )
			if ( reaches[i].id == reaches[i - 1].id )
				throw std::logic_error( "Repeated liquid identity in district" );
	}
	// The leased table is a frame snapshot. A later camera cut or change
	// in source order must not change anything the GPU is still reading.
	void bind( MediumBank& bank, std::span<const Surface> active ) const {
		if ( active.size() != size_t( bank.count.x ) )
			throw std::logic_error( "Incomplete surface publication" );
		std::copy( cold.begin(), cold.end(), bank.records + LiquidFillFirst );
		std::copy( authored.begin(), authored.end(), bank.routes );
		unsigned current = 0;
		for ( size_t i = 0; i < active.size(); ++i ) {
			const auto& a = active[i];
			auto it = std::lower_bound( reaches.begin(), reaches.end(), a.id,
										[]( const Reach& r, uint64_t id ) { return r.id < id; } );
			if ( it == reaches.end() || it->id != a.id )
				continue; // e.g. streamed out or non-city receiver
			if ( simd_any( simd_abs( a.lowerCm - it->low ) > .01f ) ||
				 simd_any( simd_abs( a.upperCm - it->high ) > .01f ) )
				throw std::logic_error( "Liquid identity changed vessel dimensions" );
			const auto slot = unsigned( bank.bodies[i].surface.y );
			if ( !slot || slot > unsigned( bank.count.y ) )
				throw std::logic_error( "Missing optical surface" );
			bank.routes[it->row] = slot;
			++current;
		}
		bank.count.z = float( authored.size() );
		bank.count.w = float( current );
	}
};
} // namespace orra::lighting
