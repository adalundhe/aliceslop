#pragma once
#include "Game/Characters/Garments/ClothFinish.hpp"
#include "Game/Characters/Garments/CouchingKey.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "tests/BiasChecks.hpp"
#include "OrraNightLace.h"
#include "Game/Characters/Nell/RigComponents.hpp"
#include <cstdio>
#include <fstream>

namespace orra::finishChecks {
inline void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

inline void placement() {
	using namespace sewing;
	using resources::ClothFinish::Night;
	Registry world;
	auto owner = world.create();
	auto attempt = [&]( Entity id, const auto& source ) { return place( world, id, source, 32, false ); };
	auto reject = [&]( auto call ) {
		try {
			call();
		} catch ( const std::invalid_argument& ) {
			return;
		}
		throw std::runtime_error( "Accepted a broken finish binding" );
	};
	reject( [&] { attempt( owner, Night ); } );
	attachPerformance( world, owner );
	auto a = attempt( owner, Night );
	auto b = place( world, owner, Night, 33, false );
	check( a.variant.key != b.variant.key, "Ignored panel key" );
	check( world.destroy( owner ), "Placement lifetime" );
	reject( [&] { attempt( owner, Night ); } );
	owner = world.create();
	attachPerformance( world, owner );
	auto c = attempt( owner, Night );
	check( a.variant.key == c.variant.key, "Identity changed after reload" );
	auto other = world.create();
	check( world.attach( other, Placement{ 3, 4, 5 } ), "Missing actor" );
	check( attempt( other, Night ).variant.key != a.variant.key, "Reused owner" );
	reject( [&] { attempt( owner, Resource<Finish>{ {}, Night.data } ); } );
	reject( [&] { attempt( owner, Resource<Finish>{ Night.uuid, { 2, 3, 4, 0, 2 } } ); } );
	auto uuid = Night.uuid;
	uuid.bytes[8] ^= 1;
	const Resource<Finish> alt{ uuid, { 6.f, 1.4f, 2.1f, .5f, .5f } };
	auto d = place( world, owner, alt, 32, true );
	check( dimensions( alt.data ) != dimensions( Night.data ) && d.variant.key != a.variant.key,
		   "Mistook an alternate braid for the original" );
	unsigned changed = 0;
	for ( unsigned i = 0; i < 256; ++i ) {
		const uint8_t q[] = { uint8_t( i ), uint8_t( 255 - i ), uint8_t( i ), uint8_t( i ) };
		float first = pack( a, q, false );
		check( first == pack( c, q, false ), "Unstable placed finish" );
		const auto swapped = pack( d, q, true );
		const auto word = unsigned( swapped );
		check( swapped == float( word ) && word >> 22 == 3 && ( word & 63 ) == ( 63 * i + 127 ) / 255 &&
				   ( ( word >> 6 ) & 63 ) == 63 - ( 63 * i + 127 ) / 255 &&
				   ( ( word >> 12 ) & 31 ) == ( 31 * i + 127 ) / 255 &&
				   ( ( word >> 17 ) & 31 ) == ( 31 * i + 255 ) / 510,
			   "Cross-talk or loss of a seam finish field" );
		changed += ( ( unsigned( first ) ^ word ) & ( 31u << 17 ) ) != 0;
	}
	check( changed > 190 && d.state.corners == 256 && b.state.corners == 0, "Unresponsive abrasion" );
	std::printf( "Placed fabric %u changed rub fields. Dimensions CRC %08x\n", changed,
				 dimensions( Night.data ) );
}

// Traverse the actual submitted index stream independently of the import
// cache. Compare each corner's four decoded controls and fitted Rest UV
// to SF01 in cast order, and each tape label to its live fabric panel.
inline void upload( const Nell& hero, const Vertex* buffer, const std::vector<unsigned>& cut ) {
	using Study = DressStudy;
	const auto& mesh = hero.mesh;
	const auto& dress = *hero.dress;
	std::vector<uint8_t> panel( mesh.vertices.size(), Study::Cuts );
	for ( size_t i = 0; i < dress.pins.size(); ++i )
		panel.at( dress.pins[i].site ) = uint8_t( cut.at( i ) );
	std::ifstream file( "AliceSlop/Content/Orra/nell_seams.orra", std::ios::binary );
	auto read = [&]( auto* p, size_t count ) {
		check( bool( file.read( reinterpret_cast<char*>( p ), count * sizeof( *p ) ) ), "SF01 read" );
	};
	uint32_t header[8];
	read( header, 8 );
	const auto source = sewing::dimensions( resources::ClothFinish::Night.data );
	const uint32_t seed = crc32( source, reinterpret_cast<const Bytef*>( "FittedGrain2" ), 12 );
	LowerProof bias;
	const auto actual = nellCouching::finishKey( seed, bias.crc, mesh );
	check( header[6] == 6 && header[5] == actual && actual != seed &&
			   actual != nellCouching::finishKey( source, bias.crc, mesh ) &&
			   actual != nellCouching::finishKey( seed ^ 1u, bias.crc, mesh ) &&
			   actual != nellCouching::finishKey( seed, bias.crc ^ 1u, mesh ),
		   "Stale or unseated finish" );
	std::printf( "SF01 seated stitch checksum %08x\n", actual );
	Registry host;
	const auto dancer = host.create();
	attachPerformance( host, dancer );
	// Original cast labels in the order of the independently built panel.
	constexpr unsigned labels[Study::Cuts] = { 2,	 3,	   4,	 6,	  2,   2,	4,	  4,   2050, 2050, 2051,
											   2051, 2307, 2307, 514, 515, 771, 1028, 516, 1795, 1283 };
	float wear[Study::Cuts];
	for ( int i = 0; i < Study::Cuts; ++i ) {
		const auto key = ( uint64_t( dress.cut[i].part ) << 32 ) | labels[i];
		wear[i] = sewing::place( host, dancer, resources::ClothFinish::Night, key, false ).variant.exposure;
	}
	unsigned index = 0, count = 0, lace = 0, tape = 0, vanished = 0, cotton = 0;
	float max6 = 0, max5 = 0;
	auto next = [&]() -> unsigned {
		while ( index < mesh.indices.size() ) {
			const auto id = mesh.indices[index++];
			if ( id < hero.hands.first && panel[id] != Study::Cuts && panel[id] != Study::Corset )
				return id;
		}
		return UINT32_MAX;
	};
	for ( unsigned section = 0; section < header[6]; ++section ) {
		uint32_t record[3];
		read( record, 3 );
		check( record[2] && record[2] <= mesh.indices.size() / 3, "Bad garment section length" );
		std::vector<std::array<uint8_t, 4>> sample( record[2] * 3 );
		std::vector<V2> chart( sample.size() );
		read( sample.data(), sample.size() );
		read( chart.data(), chart.size() );
		for ( size_t k = 0; k < sample.size(); ++k ) {
			const auto id = next();
			check( id != UINT32_MAX, "Missing textile corner" );
			const auto& v = buffer[id];
			const auto type = panel[id];
			if ( record[0] == 7 )
				bias.sample( v, type );
			const auto& src = sample[k];
			check( v.uv.w == float( record[0] ) && labels[type] % 256 == unsigned( v.p.w ) &&
					   v.uv.x == chart[k].x && v.uv.y == chart[k].y,
				   "Lost Rest, source order or material on upload" );
			check( v.c.w >= 0 && v.c.w < 16777216.f && float( unsigned( v.c.w ) ) == v.c.w,
				   "Invalid packed finish" );
			const unsigned word = unsigned( v.c.w );
			bool isLace = type == Study::Jabots && OrraNightLace::At( int( cotton++ / 3 ) ) != 0;
			const bool isTape = dress.cut[type].material == weave::SilkTape;
			check( word >> 22 == unsigned( isLace ) + 2 * unsigned( isTape ), "Wrong lace or tape" );
			lace += isLace;
			tape += isTape;
			auto delta = [&]( int j, unsigned shift, unsigned mask, float scale = 1.f ) {
				float expected = std::min( 1.f, scale * ( src[j] / 255.f ) ) * mask;
				return std::abs( float( ( word >> shift ) & mask ) - expected );
			};
			max6 = std::max( { max6, delta( 0, 0, 63 ), delta( 1, 6, 63 ) } );
			max5 = std::max( { max5, delta( 2, 12, 31 ), delta( 3, 17, 31, wear[type] ) } );
			vanished += src[1] > 4 && ( word & ( 63u << 6 ) ) != 0;
			++count;
		}
	}
	check( bias.wool && bias.lining && bias.read == bias.samples.size(), "Omitted lower cut" );
	std::printf( "NB02 %u wool and %u lining corners match final upload\n", bias.wool, bias.lining );
	check( next() == UINT32_MAX && file.peek() == EOF && lace == 3 * OrraNightLace::LaceCount &&
			   cotton == 3 * OrraNightLace::Count && tape && max5 <= .50001f && max6 <= .50001f &&
			   vanished > count / 10,
		   "Misbound textile field" );
	std::printf( "SF01 upload %u corners, %u lace %u tape. Peak quantized errors %.6f %.6f. "
				 "Flattening removes %u raised sites\n",
				 count, lace, tape, max6, max5, vanished );
}
} // namespace orra::finishChecks
