#pragma once
#include "Game/Characters/Nell/StrandStudy.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Resources/Generated/DrapeBind.hpp"
#include <memory>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace orra {
// ND01 contains a still-air settle from Art/export_yard_drape.py. Apply
// that single equilibrium in bind space before constructing any strands.
// Animation and current/previous poses remain owned by the live rig.
class Drape {
public:
	std::shared_ptr<const StrandStudy> study() const { return strands; }
	Drape() {
		std::ifstream file( "AliceSlop/Content/Orra/nell_drape.orra", std::ios::binary );
		check( file.is_open(), "missing nell_drape.orra" );
		const auto read = [&]( auto* p, size_t n = 1 ) {
			check( bool( file.read( reinterpret_cast<char*>( p ), sizeof( *p ) * n ) ), "truncated packet" );
		};
		struct Header {
			char tag[4];
			uint32_t chains, points, bones, volumes;
			float parameters[6];
			Triple gravity;
		} header;
		read( &header );
		check( std::string_view( header.tag, 4 ) == "ND01" && header.chains == 1103 && header.points == 31640 &&
				   header.bones == 5 && header.volumes == 15 && header.gravity.z < 0,
			   "wrong guide bank" );
		check( header.parameters[5] >= 0.f && std::isfinite( header.parameters[5] ), "invalid gravity scale" );
		auto data = std::make_shared<StrandStudy>();
		data->curves.reserve( header.chains );
		data->samples.reserve( header.points );
		auto& m = header.parameters;
		data->material = { m[1], m[2], m[3], m[4] };
		data->gravity = 100.f * m[5] * header.gravity.vec();
		data->windMps = m[0] * V3{ -.64f, -.76f, .10f };
		// Art/nell_drape.py orders anchors as skull, collar, left and right
		// upper arm, ribs. Only the arms differ from the skin's bind axes.
		constexpr auto& anchors = resources::DrapeBind::Night.data;
		constexpr V3 origin = anchors.originCm;
		constexpr uint32_t bone[] = { 2, 15, 3, 6, 1 };
		// Rest registration from export_yard_idle.bind (Wine silk).
		// inverse(game upper) * source sleeve is constant over both source
		// banks. DrapeTest checks every independent stage axis and pivot.
		const V4 armBind[] = { simd_make_float4( anchors.leftAxisXYZ, anchors.leftAxisW ),
							   simd_make_float4( anchors.rightAxisXYZ, anchors.rightAxisW ) };
		Triple bind[5];
		read( bind, 5 );
		constexpr V3 pivot[] = { origin, anchors.collarCm, anchors.leftArmCm, anchors.rightArmCm,
								 anchors.chestCm };
		for ( unsigned i = 0; i < 5; ++i )
			check( simd_distance( origin + 100.f * bind[i].vec(), pivot[i] ) < .001f,
				   "unregistered collision skeleton" );
		for ( unsigned j = 0; j < header.volumes; ++j ) {
			struct Volume {
				uint32_t slot;
				Triple offset, radii;
			} item;
			static_assert( sizeof( item ) == 28 );
			read( &item );
			check( item.slot < 5, "unknown collision anchor" );
			const V3 centre = origin + 100.f * ( bind[item.slot].vec() + item.offset.vec() );
			auto& shape = data->contacts.emplace_back(
				StrandStudy::Collider{ bone[item.slot], centre, 100.f * item.radii.vec() } );
			if ( item.slot == 2 || item.slot == 3 ) {
				const unsigned side = item.slot - 2;
				const V3 socket = skeleton::side( side ).shoulder;
				const auto q = simd_quaternion( armBind[side] );
				// Keep the source centre and its registration distinct.
				shape.bindOffsetCm = socket + simd_act( q, 100.f * item.offset.vec() ) - centre;
				shape.bindRotation = q.vector;
			}
		}
		struct Sample {
			Triple rest;
			float radius;
			Triple settled, velocity;
		} points[128];
		static_assert( sizeof( Sample ) == 40 );
		struct Station {
			V3 rest, shift;
			simd_quatf rotation;
			uint32_t kind;
			bool free, used;
		};
		std::vector<Station> stations( header.points );
		uint32_t first = 0;
		constexpr unsigned familyCount = 127, members = 6;
		constexpr uint32_t freeStart = 31640 - 28 * familyCount * members;
		for ( uint32_t i = 0; i < header.chains; ++i ) {
			struct Chain {
				uint32_t count, pinned, tip, kind;
			} chain;
			read( &chain );
			const auto [n, pin, tip, kind] = chain;
			check( n >= 4 && n <= 128 && pin >= 2 && pin < n && tip < n - pin && first + n <= header.points &&
					   ( i < 341 ? kind < 6 : kind == 6 && n == 28 ),
				   "invalid guide" );
			read( points, n );
			// Styles are local to this exporter. Frictional shelter is a design
			// choice. Bend gains follow the construction in Art/nell_drape.cpp.
			constexpr float memory[] = { 1, 1, 2.2f, 5.4f, 3.4f, 1, 1 };
			constexpr float shelter[] = { .8f, .46f, .25f, .52f, .88f, .65f, .12f };
			data->curves.push_back( { first, n, pin, tip, memory[kind], shelter[kind] } );
			if ( kind == 6 ) {
				// Art/nell_individual.py emits one full set of drawn paths
				// per pass. ND01 preserves this order before follower LODs.
				auto& curve = data->curves.back();
				const unsigned id = i - 341;
				check( first == freeStart + 28 * id, "misordered free guide bank" );
				curve.wetFamily = 1 + id % familyCount;
				curve.wetSlot = uint8_t( id / familyCount );
				curve.wetCount = members;
			}
			for ( uint32_t j = 0; j < n; ++j ) {
				const auto& p = points[j];
				const auto rest = p.rest.vec(), warm = p.settled.vec();
				check( simd_length_squared( rest ) < 2.25f && simd_length_squared( warm ) < 2.25f,
					   "invalid guide station" );
				// Velocity in the packet estimates the next recorded film sample.
				// Begin live in equilibrium without borrowing a recorded motion.
				data->samples.push_back( { origin + 100.f * warm, 100.f * p.radius } );
				if ( j < pin || j >= n - tip ) {
					check( simd_distance( warm, rest ) < 1.e-6f, "displaced pin" );
					continue;
				}
				// Blender's station_pose uses centred tangents, with a
				// one-sided difference at the last free station.
				const auto& a = points[j - 1];
				const auto& b = points[std::min( j + 1, n - 1 )];
				const auto t = simd_normalize( b.rest.vec() - a.rest.vec() );
				const auto d = simd_normalize( b.settled.vec() - a.settled.vec() );
				check( simd_dot( t, d ) > -.99999f, "collapsed guide tangent" );
				stations[first + j] = { 100.f * rest + origin,
										100.f * ( warm - rest ),
										simd_quaternion( t, d ),
										kind,
										true,
										false };
			}
			first += n;
		}
		check( first == header.points, "missing stations" );
		for ( int layer = 0; layer < 3; ++layer ) {
			constexpr uint32_t moving[] = { 101368, 26017, 15542 };
			uint32_t size, count;
			read( &size );
			read( &count );
			check( size == sizes[layer] && count == moving[layer], "incomplete binding table" );
			struct Binding {
				uint32_t vertex, station;
			};
			std::vector<Binding> ids( count );
			std::vector<Triple> radial( count );
			read( ids.data(), count );
			read( radial.data(), count );
			std::vector<bool> seen( size );
			auto& rows = layers[layer];
			rows.reserve( count );
			for ( uint32_t j = 0; j < count; ++j ) {
				const auto [vertex, index] = ids[j];
				check( vertex < size && !seen[vertex] && index < first, "invalid attachment" );
				auto& s = stations[index];
				const auto r = radial[j].vec(); // Already centimetres in reflected game axes.
				check( s.free && ( s.kind == 6 ) == ( layer == 2 ) && simd_length_squared( r ) < 100.f,
					   "invalid moving station" );
				if ( layer == 2 )
					check( index == freeStart + vertex, "misordered free station" );
				seen[vertex] = s.used = true;
				const auto change = s.shift + ( simd_act( s.rotation, r ) - r );
				// NG03 includes Nape · Tie tension on the twist family only.
				rows.push_back( { vertex, guideKey( index ), s.kind == 4 ? 1.7f : .001f, s.rest + r, change } );
			}
		}
		for ( const auto& s : stations )
			check( s.used == s.free, "unbound guide station" );
		check( file.peek() == std::char_traits<char>::eof(), "unexpected trailing data" );
		data->validate();
		strands = std::move( data );
	}

	void apply( int layer, std::vector<V3>& fitted, std::vector<uint32_t>* keys = nullptr ) const {
		// The last NG03 bank appends 1,166 feathered roots to the 762 free
		// paths. Leave those, pinned sections and all facial data untouched.
		check( layer >= 0 && layer < 3 && fitted.size() == ( layer == 2 ? 31830 : sizes[layer] ),
			   "wrong fitted bank" );
		for ( const auto& row : layers[layer] )
			check( simd_distance( fitted[row.id], row.rest ) < row.tolerance, "NG03 does not match ND01" );
		if ( keys )
			keys->assign( fitted.size(), 0 );
		for ( const auto& row : layers[layer] ) {
			fitted[row.id] += row.change;
			if ( keys )
				( *keys )[row.id] = row.key;
		}
	}

private:
	struct Triple {
		float x, y, z;
		V3 vec() const { return V3{ x, y, z }; }
	};
	struct Row {
		uint32_t id, key;
		float tolerance;
		V3 rest, change;
	};
	static constexpr uint32_t sizes[] = { 180487, 416322, 21336 };
	std::vector<Row> layers[3];
	std::shared_ptr<const StrandStudy> strands;

	static void check( bool ok, const char* message ) {
		if ( !ok )
			throw std::runtime_error( std::string( "Nell ND01: " ) + message );
	}
};
} // namespace orra
