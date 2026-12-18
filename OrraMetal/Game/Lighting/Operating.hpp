#pragma once
#include "Game/Environment/GasView.hpp"
#include "Game/Lighting/FixtureBuffer.hpp"
#include <optional>

namespace orra::fixture {
// The emission history belongs to the service components. A district holds
// an immutable publication for readers on the GPU and the equivalent world
// strengths for the receiver. No borrowed span outlives a service commit.
class Operating {
	std::optional<uint64_t> revision;
	std::vector<V4> strengths;
	uint32_t first = 0;

public:
	// Offset in floats. The ordinary, wholly static table has no tail.
	uint32_t gainOffset() const noexcept { return first; }

	std::span<const V4> incident( std::span<const V4> authored ) const noexcept {
		return first ? std::span<const V4>( strengths ) : authored;
	}

	template <class Publish>
	bool synchronize( gas::View service, std::span<const V4> authored, V3 origin, const Palette& palette,
					  std::span<const Placement> placements, Publish&& publish ) {
		if ( revision == service.revision )
			return false;
		if ( authored.size() != palette.count() || authored.size() != placements.size() ||
			 authored.size() > 65535u )
			throw std::invalid_argument( "Incomplete resident gas table" );
		bool changed = false;
		size_t next = 0;
		for ( const auto& g : service.gains ) {
			if ( g.slot < next || g.slot >= placements.size() ||
				 placements[g.slot].transfer != Transfer::Dynamic || !( g.value >= 0.f && g.value <= 1.f ) )
				throw std::invalid_argument( "Invalid service publication for this gas district" );
			changed |= g.value != 1.f;
			next = size_t( g.slot ) + 1;
		}
		if ( !changed && !first ) {
			revision = service.revision;
			return false;
		}

		// Publish only on the service boundary. Keep static occlusion, fixture
		// direction and the list of potentially contributing slots intact.
		std::vector<V4> world;
		uint32_t offset = 0;
		if ( changed ) {
			world.assign( authored.begin(), authored.end() );
			std::vector<float> scales( world.size(), 1.f );
			for ( const auto& g : service.gains ) {
				world[g.slot].w *= g.value;
				scales[g.slot] = g.value;
			}
			auto local = world;
			for ( auto& l : local )
				l.xyz -= origin;
			auto bytes = encode( palette, local, placements );
			offset = uint32_t( bytes.size() / sizeof( float ) );
			const size_t start = bytes.size();
			bytes.resize( start + scales.size() * sizeof( float ) );
			std::memcpy( bytes.data() + start, scales.data(), scales.size() * sizeof( float ) );
			publish( bytes );
		} else {
			// The district retains the original Metal buffer. Return to it
			// without rebuilding either the CPU grid or the GPU acceleration.
			publish( std::vector<uint8_t>{} );
		}
		strengths = std::move( world );
		first = offset;
		revision = service.revision;
		return true;
	}
};
} // namespace orra::fixture
