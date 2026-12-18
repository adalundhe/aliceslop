#pragma once
#include "Game/City/Loom.hpp"
#include "Game/Physics/FacetContact.hpp"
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
	float pressedCm( std::span<const Guide> guides ) const {
		float limit = 0;
		for ( unsigned i = 0; i < 4; ++i )
			limit += weight[i] * guides[index[i]].excursionCm();
		return limit;
	}
	V3 sample( std::span<const V4> field ) const {
		return weight.x * field[index[0]].xyz + weight.y * field[index[1]].xyz +
			   weight.z * field[index[2]].xyz + weight.w * field[index[3]].xyz;
	}
};
// A layer correction can keep the pressure already present at a
// guide but must not grant a new pressure reserve of its own.
inline V3 correctLayer( const Guide& guide, V3 before, V3 delta ) {
	const float permitted =
		std::max( 100.f * guide.freeM, std::min( simd_length( before ), guide.excursionCm() ) );
	return limited( before + delta, permitted );
}
struct LayerContact {
	LayerSite front, back;
	V3 point, normal;
	V3 from, to; // coarser seam spans travel as straight chords
	float mix, roomCm, compliance;
	uint32_t facet = ~0u, across = ~0u;
};
struct LayerPlane {
	V3 normal;
	float roomCm;
};
// The pressure reserve can bend a cut appreciably within one
// chart cell. Keep the finite backing in its own material coordinates.
// Each corner moves through the same carrier and pins as the draw.
struct LayerFacet {
	std::array<V3, 3> point;
	std::array<LayerSite, 3> site;
	// Exact positions survive a UV split. A coincident point alone
	// cannot bind a second sheet. Require the same oppositely wound edge.
	bool joins( const LayerFacet& b ) const {
		for ( unsigned i = 0; i < 3; ++i )
			for ( unsigned j = 0; j < 3; ++j )
				if ( simd_equal( point[i], b.point[( j + 1 ) % 3] ) &&
					 simd_equal( point[( i + 1 ) % 3], b.point[j] ) &&
					 !simd_equal( point[( i + 2 ) % 3], b.point[( j + 2 ) % 3] ) )
					return true;
		return false;
	}
	void validate( const LayerContact& c, std::span<const Guide> guides ) const {
		const auto n = simd_cross( point[1] - point[0], point[2] - point[0] );
		const float area2 = simd_length_squared( n );
		if ( !( std::isfinite( area2 ) && area2 >= 1.e-14f && c.mix == 0.f ) )
			throw std::invalid_argument( "Invalid layer triangle" );
		for ( const auto& s : site ) {
			if ( !( simd_all( s.weight >= 0.f ) && std::abs( simd_reduce_add( s.weight ) - 1.f ) < 1.e-5f ) )
				throw std::invalid_argument( "Missing backing corner weights" );
			for ( auto id : s.index )
				if ( id >= guides.size() ||
					 std::find( c.front.index.begin(), c.front.index.end(), id ) != c.front.index.end() )
					throw std::invalid_argument( "Unbound backing corner" );
		}
	}
	// Separate along the actual face normal. A narrow band along
	// the rim has a circular section. Beyond the rim the normal
	// cannot act as an infinite wall on the neighbouring fold.
	void separate( const LayerContact& c, std::span<const Guide> guides, const auto& surface, const M4& carrier,
				   std::span<V4> field, std::span<uint8_t> changed, float reserve, float clearance ) const {
		auto placed = [&]( V3 p, const LayerSite& s ) -> V3 {
			return simd_mul( carrier, simd_make_float4( surface( p ).cm, 0.f ) ).xyz + s.sample( field );
		};
		const V3 p = placed( c.point, c.front );
		const V3 a = placed( point[0], site[0] ), b = placed( point[1], site[1] ),
				 d = placed( point[2], site[2] );
		const auto u = b - a, v = d - a, n = simd_cross( u, v );
		const float n2 = simd_length_squared( n );
		if ( !( n2 > 1.e-12f ) )
			return;
		const auto axis = n / std::sqrt( n2 );
		const float gap = simd_dot( p - a, axis );
		if ( gap >= clearance )
			return;
		physics::FacetContact hit( std::abs( gap ) + clearance );
		hit.consider( p, a, b, d );
		if ( !hit.found() )
			return;
		const auto r = hit.point - a;
		const auto lateral = p - hit.point - gap * axis;
		const float target2 = clearance * clearance - simd_length_squared( lateral );
		if ( !( target2 > 0.f ) )
			return;
		const float shortfall = std::min( reserve, std::sqrt( target2 ) - gap );
		if ( shortfall <= 0.f )
			return;
		const float y = simd_dot( simd_cross( r, v ), n ) / n2, z = simd_dot( simd_cross( u, r ), n ) / n2;
		const V3 bary = { 1.f - y - z, y, z };
		// Adjacent corners share pins. Sum their contributions before
		// taking the quadratic mobility, including repeated edge taps.
		struct Tap {
			uint16_t id;
			float value;
		};
		std::array<Tap, 16> taps{};
		unsigned count = 0;
		auto add = [&]( const LayerSite& s, float k ) {
			for ( unsigned j = 0; j < 4; ++j ) {
				const auto id = s.index[j];
				float w = s.weight[j] * k;
				if ( w == 0.f || guides[id].freeM <= 0.f )
					continue;
				unsigned r = 0;
				while ( r < count && taps[r].id != id )
					++r;
				if ( r == count )
					taps[count++] = { id, 0.f };
				taps[r].value += w;
			}
		};
		add( c.front, 1.f );
		for ( unsigned j = 0; j < 3; ++j )
			add( site[j], -bary[j] );
		float mobility = 0;
		for ( unsigned j = 0; j < count; ++j ) {
			const auto [id, w] = taps[j];
			mobility += w * w * guides[id].freeM;
		}
		if ( mobility <= 1.e-8f )
			return;
		const auto delta = axis * ( shortfall / mobility );
		for ( unsigned j = 0; j < count; ++j ) {
			const auto [id, w] = taps[j];
			field[id].xyz = correctLayer( guides[id], field[id].xyz, delta * ( w * guides[id].freeM ) );
			changed[id] = 1;
		}
	}
};
struct Layers {
	std::vector<LayerContact> contacts;
	std::vector<LayerFacet> facets;
	unsigned passes = 0;
	float clearanceCm = 0.f;
	void validate( std::span<const Guide> guides ) const {
		if ( contacts.empty() || passes == 0 || passes > 12 || !( clearanceCm > 0.f && clearanceCm < 1.f ) )
			throw std::invalid_argument( "Missing layer support" );
		for ( auto& c : contacts ) {
			if ( c.facet != ~0u ) {
				if ( c.facet >= facets.size() )
					throw std::invalid_argument( "Missing backing triangle" );
				facets[c.facet].validate( c, guides );
			}
			if ( c.across != ~0u ) {
				if ( c.facet == ~0u || c.across >= facets.size() || !facets[c.facet].joins( facets[c.across] ) )
					throw std::invalid_argument( "Unrelated backing edge" );
				facets[c.across].validate( c, guides );
			}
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
	struct Loaded {
		unsigned contact, facet;
		float cm;
	};
	std::vector<Loaded> loaded;
	std::vector<float> pressure;
	void prepare( const Layers& layers, size_t n ) {
		planes.resize( layers.contacts.size() );
		previousM.resize( n );
		changed.resize( n );
		loaded.reserve( layers.facets.size() );
		pressure.resize( n );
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
		loaded.clear();
		bool active = false;
		if ( !layers.facets.empty() ) {
			for ( unsigned j = 0; j < guides.size(); ++j ) {
				const auto& g = guides[j];
				const float rest = 100.f * g.freeM;
				pressure[j] =
					g.pressCm > rest && rest > 0.f ? std::max( 0.f, simd_length( field[j].xyz ) - rest ) : 0.f;
				active |= pressure[j] > 1.e-5f;
			}
		}
		for ( size_t i = 0; i < planes.size(); ++i ) {
			auto& c = layers.contacts[i];
			if ( active && c.facet != ~0u ) {
				float reserve = 0;
				auto accumulate = [&]( const LayerSite& site ) {
					float excess = 0;
					for ( unsigned j = 0; j < 4; ++j )
						excess += site.weight[j] * pressure[site.index[j]];
					reserve = std::max( reserve, excess );
				};
				accumulate( c.front );
				const float top = reserve;
				for ( auto side : { c.facet, c.across } ) {
					if ( side == ~0u )
						continue;
					reserve = top;
					for ( const auto& s : layers.facets[side].site )
						accumulate( s );
					if ( reserve > 1.e-5f )
						loaded.push_back( { unsigned( i ), side, reserve } );
				}
			}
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
		for ( unsigned pass = 0; pass < layers.passes; ++pass ) {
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
						field[id].xyz =
							correctLayer( guides[id], field[id].xyz, direction * ( site.weight[j] * range ) );
						changed[id] = 1;
					}
				};
				const V3 correction = ( lack * c.compliance ) * plane.normal;
				correct( c.front, correction );
				correct( c.back, -correction );
			}
			for ( const auto& [i, side, cm] : loaded ) {
				const auto& c = layers.contacts[i];
				layers.facets[side].separate( c, guides, surface, carrier, field, changed, cm,
											  layers.clearanceCm );
			}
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
