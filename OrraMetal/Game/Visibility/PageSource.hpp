#pragma once
#include "Game/City/City.hpp"
#include "Game/Visibility/RenderTiles.hpp"
#include "Game/Visibility/Occlusion.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <bit>
#include <memory>
#include <algorithm>
#include <type_traits>

namespace orra::pages {
// Use the signed southwest corner, not the floating origin. In each axis
// the pages immediately either side of zero share their rendering origin.
struct Address {
	Uuid atlas;
	StaticTile low;
	uint16_t metres;
	uint8_t lod;
	enum Kind : uint8_t { Street, Skyline } kind;
	bool operator==( const Address& ) const = default;

	static Address at( int x, int y, int width, int lod, Kind kind, Uuid source = City::source.uuid ) {
		if ( !source || width <= 0 || width > UINT16_MAX || lod < 0 || lod > 3 ||
			 ( kind != Street && kind != Skyline ) )
			throw std::invalid_argument( "Invalid static source" );
		int64_t left = int64_t( x ) * width, bottom = int64_t( y ) * width;
		if ( left < -StaticTile::halfWidth || bottom < -StaticTile::halfDepth ||
			 left + width > StaticTile::halfWidth || bottom + width > StaticTile::halfDepth )
			throw std::out_of_range( "Static page outside the atlas" );
		return { source, { int( left ), int( bottom ) }, uint16_t( width ), uint8_t( lod ), kind };
	}
	static Address near( const City::Parcel& p ) {
		return at( p.x, p.y, City::source.data.parcelMetres, p.lod, Street );
	}
	static Address distant( int x, int y, int side ) {
		constexpr auto m = City::source.data.parcelMetres;
		if ( side < 1 || side > UINT16_MAX / m )
			throw std::invalid_argument( "Invalid distant page size" );
		return at( x, y, side * m, 3, Skyline );
	}
	Uuid uuid() const {
		// RFC 9562 §5.8 and Appendix B.2. Canonical namespace bytes, a
		// domain tag/version, then big-endian signed metre coordinates,
		// width, level and page class. Content changes preserve the name.
		std::array<uint8_t, 32> name{};
		std::copy( atlas.bytes.begin(), atlas.bytes.end(), name.begin() );
		name[16] = 'O';
		name[17] = 'R';
		name[18] = 'P';
		name[19] = 1;
		for ( unsigned i = 0; i < 4; ++i ) {
			name[20 + i] = uint8_t( uint32_t( low.x ) >> ( 24 - i * 8 ) );
			name[24 + i] = uint8_t( uint32_t( low.y ) >> ( 24 - i * 8 ) );
		}
		name[28] = uint8_t( metres >> 8 );
		name[29] = uint8_t( metres );
		name[30] = lod;
		name[31] = kind;
		std::array<uint8_t, CC_SHA256_DIGEST_LENGTH> digest;
		CC_SHA256( name.data(), CC_LONG( name.size() ), digest.data() );
		Uuid id{};
		std::copy_n( digest.begin(), id.bytes.size(), id.bytes.begin() );
		id.bytes[6] = uint8_t( ( id.bytes[6] & 15u ) | 128u );
		id.bytes[8] = uint8_t( ( id.bytes[8] & 63u ) | 128u );
		return id;
	}
};

// The runtime product includes the immutable render origin and the
// original, unsorted buffers. The source vertex carries no SIMD padding.
// Apple platform asset streams and the device are little endian.
using Digest = std::array<uint8_t, CC_SHA256_DIGEST_LENGTH>;
inline Digest geometry( const Mesh& mesh, V3 origin ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 16 * sizeof( float ) &&
				   std::is_trivially_copyable_v<Vertex> );
	if ( mesh.indices.size() > UINT32_MAX || mesh.indices.size() % 3 || mesh.vertices.size() > UINT32_MAX )
		throw std::length_error( "Invalid static render geometry" );
	CC_SHA256_CTX h;
	CC_SHA256_Init( &h );
	auto add = [&]( const void* src, size_t bytes ) {
		const auto* data = static_cast<const uint8_t*>( src );
		while ( bytes ) {
			const auto n = CC_LONG( std::min<size_t>( bytes, UINT32_MAX ) );
			CC_SHA256_Update( &h, data, n );
			bytes -= n;
			data += n;
		}
	};
	const uint32_t fields[] = { 1, uint32_t( mesh.vertices.size() ), uint32_t( mesh.indices.size() ) };
	add( fields, sizeof fields );
	add( &origin, 3 * sizeof( float ) );
	add( mesh.vertices.data(), mesh.vertices.size() * sizeof( Vertex ) );
	add( mesh.indices.data(), mesh.indices.size() * sizeof( uint32_t ) );
	Digest result;
	CC_SHA256_Final( result.data(), &h );
	return result;
}

// One immutable source owns both GPU buffers and CPU visibility membership.
// A replay copies references. A failed build never changes a published slot.
template <class Batch> class Streets {
public:
	struct MeshData {
		Address address;
		Digest revision;
		Batch batch;
		RenderTiles tiles;
		VisibilityPanels panels;
	};
	using Asset = Resource<MeshData>;
	static constexpr size_t size() { return City::capacity; }
	const auto& source( size_t i ) const {
		if ( !slots.at( i ) )
			throw std::logic_error( "Missing static render page" );
		return *slots[i];
	}
	const Batch& at( size_t i ) const { return source( i ).data.batch; }
	const Batch& operator[]( size_t i ) const { return at( i ); }
	void release( size_t i ) { slots.at( i ).reset(); }
	struct Tiles {
		const Streets& pages;
		const VisibilityPanels& panels( size_t i ) const { return pages.source( i ).data.panels; }
		const RenderTiles& at( size_t i ) const { return pages.source( i ).data.tiles; }
	};
	Tiles tiles() const { return { *this }; }
	size_t tileBytes() const {
		size_t total = 0;
		for ( auto& page : slots )
			if ( page )
				total += page->data.tiles.bytes() + page->data.panels.bytes();
		return total;
	}
	template <class Upload> bool bind( const City::Parcel& p, const Mesh& src, Upload&& upload ) {
		auto& slot = slots.at( p.slot );
		const auto address = Address::near( p );
		Digest digest{};
		const bool resident = slot && slot->data.address == address;
		if ( resident ) {
			digest = geometry( src, p.origin );
			if ( slot->data.revision == digest )
				return false;
		}
		// Tile ranges, visibility panels and the mesh digest only read the
		// source. Publish one set of independent tasks to the shared team.
		// The uploader sees all products, even when only its caller is free.
		VisibilityPanels panels;
		const bool needsPanels = p.lod < 2;
		auto membership = RenderTiles::compile( src, p.origin, [&]( size_t chunks, const auto& compile ) {
			const size_t peers = size_t( !resident ) + size_t( needsPanels );
			RenderTiles::compileTasks( peers + chunks, [&]( size_t task ) {
				if ( task >= peers )
					compile( task - peers );
				else if ( !resident && task == 0 )
					digest = geometry( src, p.origin );
				else
					panels = VisibilityPanels::compile( src, City::opaqueForCamera );
			} );
		} );
		Batch batch{};
		if ( !src.indices.empty() )
			batch = upload( src );
		if ( batch.count != src.indices.size() )
			throw std::logic_error( "Incomplete static batch" );
		MeshData data{ address, digest, std::move( batch ), std::move( membership ), std::move( panels ) };
		slot = std::make_shared<const Asset>( address.uuid(), std::move( data ) );
		return true;
	}

private:
	std::array<std::shared_ptr<const Asset>, City::capacity> slots;
};
} // namespace orra::pages
