#pragma once
#include "Engine/Core/Resource.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Environment/Print.hpp"
#include "Game/Environment/StockChart.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra::stockroom {
using Digest = std::array<uint8_t, 32>;
struct Record {
	Uuid id;
	Digest scene, registration;
	Chart chart;
	bool accepts( const print::Info& source ) const {
		constexpr float cm = 1.e-4f;
		return print::valid( source ) && source.id == id.bytes &&
			   std::abs( source.widthCm - chart.widthCm ) <= cm &&
			   std::abs( source.heightCm - chart.heightCm ) <= cm &&
			   std::abs( source.depthCm - chart.spanCm ) <= cm;
	}
	std::optional<float> value( Feature field ) const {
		if ( !chart.has( field ) )
			return {};
		return chart.values[unsigned( field )];
	}
};
struct Header {
	uint32_t tag, revision, count, stride, channels, length, checksum, headerChecksum;
};
static_assert( sizeof( Header ) == 32 && sizeof( Record ) == 208 );
static_assert( offsetof( Record, chart ) == 80 && offsetof( Chart, values ) == 32 );
static_assert( std::is_trivially_copyable_v<Record> && std::endian::native == std::endian::little );

inline bool wellFormed( const Chart& c ) {
	if ( c.authored >> Features || c.reserved || c.coatSharesRoughness > 1 ||
		 ( c.padding[0] | c.padding[1] | c.padding[2] ) != 0 || !( c.coverage >= 0.f && c.coverage <= 1.f ) )
		return false;
	if ( !( c.widthCm > 0.f && c.heightCm > 0.f && c.spanCm > 0.f &&
			c.spanCm <= std::max( c.widthCm, c.heightCm ) && std::max( c.widthCm, c.heightCm ) <= 65536.f ) )
		return false;
	if ( c.section != Section::SurfaceHeight && c.section != Section::OpticalThickness )
		return false;
	if ( c.section == Section::OpticalThickness && !( c.orElse( Transmission, 0.f ) > 0.f ) )
		return false;
	if ( c.coatSharesRoughness && !( c.orElse( Coat, 0.f ) > 0.f ) )
		return false;
	constexpr unsigned yarn =
		( 1u << EndsPerCm ) | ( 1u << PicksPerCm ) | ( 1u << WarpTex ) | ( 1u << WeftTex );
	if ( ( c.authored & yarn ) && ( c.authored & yarn ) != yarn )
		return false;
	for ( unsigned i = 0; i < Features; ++i ) {
		float x = c.values[i];
		if ( !std::isfinite( x ) || x < 0.f )
			return false;
		if ( !c.has( Feature( i ) ) ) {
			if ( x != 0.f )
				return false;
			continue;
		}
		switch ( Feature( i ) ) {
			case SpecularIOR:
			case CoatIOR:
			case ThinFilmIOR:
				if ( x < 1.f )
					return false;
				break;
			case EndsPerCm:
			case PicksPerCm:
			case WarpTex:
			case WeftTex:
				if ( x <= 0.f )
					return false;
				break;
			case ThinWalled:
				if ( x != 0.f && x != 1.f )
					return false;
				break;
			case NapMm:
			case TransmissionDepthCm:
			case ThicknessCm:
			case ThinFilmNm:
			case SubsurfaceScale:
				break;
			default:
				if ( x > 1.f )
					return false;
		}
	}
	return true;
}

// Keep all identities in permanent source order by UUID. Neither input file
// order nor the position in the resident texture cache defines a surface.
class Book {
	std::vector<Record> rows;

public:
	explicit Book( std::span<const uint8_t> bytes ) {
		Header h{};
		if ( bytes.size() < sizeof h )
			throw std::invalid_argument( "No chart header" );
		std::memcpy( &h, bytes.data(), sizeof h );
		const auto body = bytes.subspan( sizeof h );
		if ( h.tag != 0x314b5453u || h.revision != 1 || !h.count || h.count >= ( 1u << 20 ) ||
			 h.stride != sizeof( Record ) || h.channels != Features ||
			 h.length != size_t( h.count ) * sizeof( Record ) || body.size() != h.length ||
			 h.headerChecksum != print::checksum( bytes.data(), offsetof( Header, headerChecksum ) ) ||
			 print::checksum( body.data(), body.size() ) != h.checksum )
			throw std::invalid_argument( "Damaged chart book" );
		rows.resize( h.count );
		std::memcpy( rows.data(), body.data(), body.size() );
		Uuid prior{};
		for ( const Record& r : rows ) {
			if ( !( prior < r.id ) || r.scene == Digest{} || r.registration == Digest{} ||
				 !wellFormed( r.chart ) )
				throw std::invalid_argument( "Invalid stock identity or physical chart" );
			prior = r.id;
		}
	}
	std::span<const Record> all() const { return rows; }
	const Record* find( Uuid key ) const {
		const auto it = std::lower_bound( rows.begin(), rows.end(), key,
										  []( const Record& r, Uuid id ) { return r.id < id; } );
		return it == rows.end() || it->id != key ? nullptr : &*it;
	}
	const Record& at( Uuid key ) const {
		const auto r = find( key );
		if ( !r )
			throw std::out_of_range( "Unregistered material" );
		return *r;
	}
};

// Master pixels keep the original RGB transfer. Height or optical path is
// a 16-bit quantity. Decode before bilinear filtering or constructing mips.
struct Master {
	print::Info info{};
	print::Bytes colour, detail;
	Master( const Record& expected, std::span<const uint8_t> encoded ) {
		print::Bytes source;
		if ( !print::unpack( encoded, expected.id.bytes, info, source ) || !expected.accepts( info ) )
			throw std::invalid_argument( "Wrong material, scale or damaged print" );
		const auto size = size_t( info.width ) * info.height;
		colour.resize( size * 4 );
		detail.resize( size * 4 );
		for ( size_t i = 0; i < size; ++i ) {
			for ( unsigned j = 0; j < 3; ++j )
				colour[4 * i + j] = source[j * size + i];
			colour[i * 4 + 3] = source[i + 6 * size];
			detail[i * 4] = source[i + 4 * size];
			detail[i * 4 + 1] = source[i + 3 * size];
			// A normalized RG16 texture preserves the relief and exact
			// roughness at level zero. Coverage is the colour's alpha.
			detail[i * 4 + 2] = detail[i * 4 + 3] = source[i + 5 * size];
		}
	}
};
} // namespace orra::stockroom
