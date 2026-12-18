#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Game/City/City.hpp"
#include "Game/Runtime/Visibility.hpp"
#include "Game/Visibility/PageSource.hpp"
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <vector>

namespace orra {
struct SkylineMask {
	std::array<uint32_t, 49> bits{};
};
// Batch the city's existing coarsest building geometry. No separate
// placement rules, contacts, fixtures or animated objects live here.
// Pages stay immutable so a copied replay can stream independently.
template <class Batch> class Skyline {
public:
	static constexpr int pageSide = 5;
	static constexpr int radius = 3;
	static constexpr int window = 2 * radius + 1;
	static_assert( window * window == SkylineMask{}.bits.size() );
	static constexpr float pageCm = City::block * pageSide;
	static constexpr int cacheSide = window + 1; // one page of reversal

	// Invoke after the simulation's active parcels change, including
	// crossings within one skyline page. A bit per occupied parcel removes
	// the exact overlap, even when its near mesh happens to be empty.
	template <class Upload> void stream( V3 origin, std::span<const City::Parcel> near, Upload&& upload ) {
		if ( near.empty() || !( std::abs( origin.x ) <= .5f * City::width ) ||
			 !( std::abs( origin.y ) <= .5f * City::depth ) )
			throw std::invalid_argument( "Invalid skyline district" );
		const int cx = int( std::floor( origin.x / pageCm ) ), cy = int( std::floor( origin.y / pageCm ) );
		// Publish a new window only once all its missing pages are bound.
		auto next = pages;
		Window selected;
		struct Missing {
			int x, y;
			uint8_t slot;
			orra::pages::Address key;
		};
		std::array<Missing, window * window> misses{};
		unsigned missCount = 0;
		for ( int y = cy - radius; y <= cy + radius; ++y )
			for ( int x = cx - radius; x <= cx + radius; ++x ) {
				if ( x * pageSide >= limitX || ( x + 1 ) * pageSide <= -limitX || y * pageSide >= limitY ||
					 ( y + 1 ) * pageSide <= -limitY )
					continue;
				const auto slot = index( x, y );
				const auto& page = next[slot];
				const auto key = orra::pages::Address::distant( x, y, pageSide );
				if ( !page || page->data.address != key )
					misses[missCount++] = { x, y, slot, key };
				selected.slots[selected.size++] = slot;
			}
		if ( missCount > 0 ) {
			struct Built {
				Page page{};
				Mesh mesh;
				Uuid id{};
			};
			std::vector<Built> built( missCount );
			auto buildOne = [&]( size_t i ) {
				const auto& m = misses[i];
				auto& dst = built[i];
				dst.page.address = m.key;
				dst.page.build( m.x, m.y, dst.mesh );
				dst.page.revision = orra::pages::geometry( dst.mesh, dst.page.origin );
				dst.id = m.key.uuid();
			};
			if ( missCount >= 2 )
				engine::core::allCoreTeam().parallelForRangesDynamic(
					missCount, 1u, [&]( size_t begin, size_t end, uint32_t ) {
						for ( size_t i = begin; i < end; ++i )
							buildOne( i );
					} );
			else
				buildOne( 0 );
			for ( unsigned i = 0; i < missCount; ++i ) {
				auto& dst = built[i];
				if ( !dst.mesh.indices.empty() )
					dst.page.batch = upload( std::as_const( dst.mesh ) );
				dst.mesh = Mesh{};
				next[misses[i].slot] = std::make_shared<const Resource<Page>>( dst.id, std::move( dst.page ) );
			}
		}
		for ( unsigned i = 0; i < selected.size; ++i )
			selected.indices += next[selected.slots[i]]->data.indices;
		for ( const auto& p : near ) {
			checkParcel( p.x, p.y );
			const int x = pageFor( p.x ), y = pageFor( p.y );
			const auto slot = index( x, y );
			const int cell = ( p.y - y * pageSide ) * pageSide + p.x - x * pageSide;
			const uint32_t bit = 1u << cell;
			if ( std::abs( x - cx ) > radius || std::abs( y - cy ) > radius || ( selected.hidden[slot] & bit ) )
				throw std::logic_error( "Inconsistent skyline overlap" );
			selected.hidden[slot] |= bit;
			selected.indices -= next[slot]->data.pieces[cell].count;
		}
		pages.swap( next );
		active = selected;
	}

	uint32_t indexCount() const { return active.indices; }

	// Far page and parcel broad phases preserve the exact near/far mask.
	// View workers compute bits only. Encoding uses the published order.
	SkylineMask visible( const auto& volume, V3 origin, bool all ) const {
		SkylineMask mask{};
		for ( unsigned i = 0; i < active.size; ++i ) {
			const auto slot = active.slots[i];
			const auto& page = pages[slot]->data;
			const V3 delta = page.origin - origin;
			if ( !page.indices || ( !all && !volume.intersects( page.low + delta, page.high + delta ) ) )
				continue;
			const auto spans = page.tiles.plan( volume, delta, all, page.indices );
			for ( unsigned j = 0; j < page.pieces.size(); ++j ) {
				const auto& piece = page.pieces[j];
				if ( !piece.count || ( active.hidden[slot] & ( 1u << j ) ) ||
					 ( !all && !volume.intersects( piece.low + delta, piece.high + delta ) ) )
					continue;
				for ( auto r : spans )
					if ( r.first < piece.first + piece.count && piece.first < r.first + r.count ) {
						mask.bits[i] |= 1u << j;
						break;
					}
			}
		}
		return mask;
	}
	template <class Draw> void emit( const SkylineMask& mask, V3 origin, Draw&& draw ) const {
		for ( unsigned i = 0; i < active.size; ++i ) {
			if ( !mask.bits[i] )
				continue;
			const auto& page = pages[active.slots[i]]->data;
			const V3 delta = page.origin - origin;
			uint32_t first = 0, length = 0;
			for ( unsigned j = 0; j < page.pieces.size(); ++j ) {
				if ( !( mask.bits[i] & ( 1u << j ) ) )
					continue;
				const auto& piece = page.pieces[j];
				if ( length && first + length != piece.first ) {
					draw( page.batch, delta, first, length );
					length = 0;
				}
				if ( !length )
					first = piece.first;
				length += piece.count;
			}
			if ( length )
				draw( page.batch, delta, first, length );
		}
	}
	template <class Draw> void submit( const auto& volume, V3 origin, bool all, Draw&& draw ) const {
		emit( visible( volume, origin, all ), origin, draw );
	}
	size_t tileBytes() const {
		size_t n = 0;
		for ( const auto& page : pages )
			if ( page )
				n += page->data.tiles.bytes();
		return n;
	}

private:
	static constexpr int limitX = int( City::width / ( 2.f * City::block ) );
	static constexpr int limitY = int( City::depth / ( 2.f * City::block ) );
	static constexpr int capacity = cacheSide * cacheSide;
	static_assert( pageSide * pageSide <= 32 && capacity <= 256 && ( cacheSide & ( cacheSide - 1 ) ) == 0 );

	static int pageFor( int block ) { return block < 0 ? -1 - ( -1 - block ) / pageSide : block / pageSide; }
	static uint8_t index( int x, int y ) {
		return uint8_t( ( unsigned( y ) % cacheSide ) * cacheSide + unsigned( x ) % cacheSide );
	}
	static bool inside( int x, int y ) { return x >= -limitX && x < limitX && y >= -limitY && y < limitY; }
	static void checkParcel( int x, int y ) {
		if ( !inside( x, y ) )
			throw std::invalid_argument( "Invalid skyline parcel" );
	}
	struct Piece {
		V3 low{}, high{};
		uint32_t first = 0, count = 0;
	};
	struct Page {
		orra::pages::Address address{};
		orra::pages::Digest revision{};
		V3 origin{}, low{}, high{};
		uint32_t indices = 0;
		std::array<Piece, pageSide * pageSide> pieces{};
		Batch batch{};
		RenderTiles tiles;

		void build( int px, int py, Mesh& mesh ) {
			const int x = px, y = py;
			origin = { ( x + ( x < 0 ) ) * pageCm, ( y + ( y < 0 ) ) * pageCm, 0 };
			mesh.vertices.clear();
			mesh.indices.clear();
			mesh.vertices.reserve( 4096 );
			mesh.indices.reserve( 12288 );
			for ( int k = 0; k < pageSide * pageSide; ++k ) {
				const int bx = x * pageSide + k % pageSide, by = y * pageSide + k / pageSide;
				if ( !inside( bx, by ) )
					continue;
				auto& piece = pieces[k];
				const size_t begin = mesh.vertices.size();
				piece.first = indices;
				City::appendSkyline( mesh, bx, by );
				indices = uint32_t( mesh.indices.size() );
				piece.count = indices - piece.first;
				if ( !piece.count )
					continue;
				piece.low = piece.high = mesh.vertices.at( begin ).p.xyz - origin;
				for ( size_t i = begin; i < mesh.vertices.size(); ++i ) {
					auto& v = mesh.vertices[i];
					v.p.xyz -= origin;
					piece.low = simd_min( piece.low, v.p.xyz );
					piece.high = simd_max( piece.high, v.p.xyz );
				}
				piece.low -= 1.f;
				piece.high += 1.f;
				low = piece.first ? simd_min( low, piece.low ) : piece.low;
				high = piece.first ? simd_max( high, piece.high ) : piece.high;
			}
			tiles.build( mesh, origin );
		}
	};
	struct Window {
		std::array<uint8_t, window * window> slots{};
		std::array<uint32_t, capacity> hidden{};
		unsigned size = 0;
		uint32_t indices = 0;
	};
	std::array<std::shared_ptr<const Resource<Page>>, capacity> pages{};
	Window active;
};
} // namespace orra
