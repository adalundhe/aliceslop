#pragma once
#include "Game/Lighting/Fixture.h"
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace orra::fixture {
// A district keeps one compact profile index per source. Selection,
// position offsets, shadows and culling retain the original City ordinal.
// Engine snapshots can share the indices and the compiled catalog.
class Palette {
	using Indices = std::vector<uint16_t>;
	std::shared_ptr<const Indices> indices;
	uint16_t index( unsigned slot ) const {
		if ( !indices )
			throw std::out_of_range( "Empty fixture palette" );
		return indices->at( slot );
	}

public:
	Palette() = default;
	Palette( std::span<const V4> lights, std::span<const Source* const> fixtures ) {
		if ( lights.size() != fixtures.size() || lights.size() > std::numeric_limits<unsigned>::max() )
			throw std::invalid_argument( "A light needs exactly one fixture" );
		if ( lights.empty() )
			return;
		auto active = std::make_shared<Indices>();
		active->reserve( fixtures.size() );
		for ( const auto* source : fixtures ) {
			if ( !source )
				throw std::invalid_argument( "Missing light fixture" );
			active->push_back( detail::slot( *source ) );
		}
		(void)detail::table();
		indices = std::move( active );
	}
	unsigned count() const { return indices ? unsigned( indices->size() ) : 0u; }
	size_t bytes() const { return indices ? sizeof( uint16_t ) * indices->capacity() : 0; }
	V4 at( unsigned slot ) const { return __builtin_convertvector( detail::table()[index( slot )], V4 ); }
	Uuid uuid( unsigned slot ) const { return resources::Fixture::all[index( slot )].uuid; }

	// Keep the original float4 prefix unmodified. An empty grid has
	// either an empty span or FineLights' single unlit placeholder.
	std::vector<uint8_t> attach( std::span<const V4> local ) const {
		if ( !count() && ( local.empty() || ( local.size() == 1 && simd_all( local[0] == 0.f ) ) ) )
			return std::vector<uint8_t>( sizeof( V4 ) );
		if ( local.size() != count() )
			throw std::invalid_argument( "Fixture ordinal count changed" );
		const auto& table = detail::table();
		const size_t prefix = local.size_bytes();
		std::vector<uint8_t> data( prefix + local.size() * sizeof( Packed ) );
		std::memcpy( data.data(), local.data(), prefix );
		for ( size_t i = 0; i < local.size(); i++ ) {
			const auto& item = table[( *indices )[i]];
			std::memcpy( data.data() + prefix + i * sizeof( Packed ), &item, sizeof( Packed ) );
		}
		return data;
	}
};
} // namespace orra::fixture
