#pragma once
#include "Loom.hpp"
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace orra::weave {
// A layer binds to two existing panel charts. Retain actual guide IDs
// and the quantized material weights, never a draw buffer or world pose.
struct LayerSite {
	std::array<uint16_t, 4> index{};
	V4 weight{};
	template <class Pin> static LayerSite from( const Pin& pin ) {
		LayerSite a;
		for ( int j = 0; j < 4; ++j )
			a.index[j] = uint16_t( pin.tap( j ) );
		const float x = ( pin.st & 65535 ) / 65535.f, y = ( pin.st >> 16 ) / 65535.f;
		a.weight = { ( 1.f - x ) * ( 1.f - y ), x * ( 1.f - y ), ( 1.f - x ) * y, x * y };
		return a;
	}
	float reachCm( std::span<const Guide> guides ) const {
		float limit = 0.f;
		for ( unsigned j = 0; j < 4; ++j )
			limit += weight[j] * guides[index[j]].freeM;
		return 100.f * limit;
	}
	V3 sample( std::span<const V4> field ) const {
		return weight.x * field[index[0]].xyz + weight.y * field[index[1]].xyz +
			   weight.z * field[index[2]].xyz + weight.w * field[index[3]].xyz;
	}
};
struct LayerContact {
	LayerSite front, back;
	V3 point, normal;
	V3 from, to; // coarser seam spans travel as straight chords
	float mix, roomCm, compliance;
};
struct LayerPlane {
	V3 normal;
	float roomCm;
};
struct Layers {
	std::vector<LayerContact> contacts;
	unsigned passes = 0;
	float clearanceCm = 0.f;
	void validate( std::span<const Guide> guides ) const {
		if ( contacts.empty() || passes == 0 || passes > 12 || !( clearanceCm > 0.f && clearanceCm < 1.f ) )
			throw std::invalid_argument( "Missing layer support" );
		for ( auto& c : contacts ) {
			if ( !( std::abs( simd_length_squared( c.normal ) - 1.f ) < .002f && c.compliance > 0.f &&
					std::isfinite( c.compliance + c.roomCm + simd_length_squared( c.point ) +
								   simd_length_squared( c.from ) + simd_length_squared( c.to ) ) &&
					c.mix >= 0.f && c.mix < 1.f ) )
				throw std::invalid_argument( "Invalid layer support plane" );
			for ( auto m : { &c.front, &c.back } ) {
				if ( !( simd_all( m->weight >= 0.f ) &&
						std::abs( simd_reduce_add( m->weight ) - 1.f ) < 1.e-5f ) )
					throw std::invalid_argument( "Invalid layer support weights" );
				for ( auto index : m->index )
					if ( index >= guides.size() )
						throw std::invalid_argument( "Unbound layer support" );
			}
			for ( auto a : c.front.index )
				for ( auto b : c.back.index )
					if ( a == b )
						throw std::invalid_argument( "Layer support spans one chart" );
		}
	}
};

// Scratch is owned by the live instance. Keep it outside the history. A
// new field completely overwrites these temporary values before use.
struct LayerState {
	std::vector<LayerPlane> planes;
	std::vector<V3> previousM;
	std::vector<uint8_t> changed;
	void prepare( const Layers& layers, size_t n ) {
		planes.resize( layers.contacts.size() );
		previousM.resize( n );
		changed.resize( n );
	}
	void begin( std::span<const Mark> marks ) {
		if ( previousM.size() != marks.size() )
			throw std::logic_error( "Stale layer history" );
		for ( size_t i = 0; i < marks.size(); ++i )
			previousM[i] = marks[i].displacement;
	}
	// Project only negative normal separation. The tangential response,
	// strain channels, pinned vertices and independent material tracks
	// remain those of the two input fabrics. Excursion is in metres.
	void project( const Layers& layers, std::span<const Guide> guides, const auto& surface, const M4& carrier,
				  std::span<V4> field ) {
		if ( planes.size() != layers.contacts.size() || changed.size() != field.size() ||
			 guides.size() != field.size() )
			throw std::logic_error( "Stale layer workspace" );
		std::fill( changed.begin(), changed.end(), 0 );
		for ( size_t i = 0; i < planes.size(); ++i ) {
			auto& c = layers.contacts[i];
			const auto a = surface( c.point );
			const auto n = a.carry( c.normal );
			const float size = simd_length( n );
			if ( !( size > 1.e-6f ) )
				throw std::runtime_error( "Degenerate live layer" );
			const auto local = n / size;
			float room = c.roomCm * a.determinant() / size;
			if ( c.mix > 0.f ) {
				auto x = surface( c.from ).cm, y = surface( c.to ).cm;
				room += simd_dot( x + c.mix * ( y - x ) - a.cm, local );
			}
			planes[i] = { simd_mul( carrier, simd_make_float4( local, 0.f ) ).xyz, room - layers.clearanceCm };
		}
		for ( unsigned pass = 0; pass < layers.passes; ++pass )
			for ( size_t k = 0; k < planes.size(); ++k ) {
				const auto& c = layers.contacts[k];
				const auto& plane = planes[k];
				const V3 d = c.front.sample( field ) - c.back.sample( field );
				const float lack = -plane.roomCm - simd_dot( d, plane.normal );
				if ( lack <= 0.f )
					continue;
				auto correct = [&]( const LayerSite& site, V3 direction ) {
					for ( unsigned j = 0; j < 4; ++j ) {
						unsigned id = site.index[j];
						const float range = guides[id].freeM;
						if ( !( range > 0.f && site.weight[j] > 0.f ) )
							continue;
						const auto p = field[id].xyz + direction * ( site.weight[j] * range );
						field[id].xyz = limited( p, 100.f * range );
						changed[id] = 1;
					}
				};
				const V3 correction = ( lack * c.compliance ) * plane.normal;
				correct( c.front, correction );
				correct( c.back, -correction );
			}
	}
	void commit( std::span<Mark> marks, std::span<const Support> support, std::span<const V4> field,
				 simd_quatf yaw, bool reset, float dt ) const {
		if ( !( dt > 0.f ) || support.size() != marks.size() || marks.size() != field.size() ||
			 marks.size() != changed.size() )
			throw std::invalid_argument( "Missing layer integration inputs" );
		for ( size_t id = 0; id < marks.size(); ++id ) {
			if ( !changed[id] )
				continue;
			auto& m = marks[id];
			m.displacement = simd_act( yaw, V3( field[id].xyz ) ) * .01f;
			m.point = support[id].cm * .01f + m.displacement;
			m.speed = reset ? V3{} : limited( ( m.displacement - previousM[id] ) / dt, 3.3f );
		}
	}
};
} // namespace orra::weave
