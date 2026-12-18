#pragma once
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Garments/ShinSection.hpp"
#include "Game/Physics/UpperContact.hpp"
#include "Game/Characters/Garments/TrimTies.hpp"
#include <span>

namespace orra::weave {
// Immutable physical cut data. Query contacts in the same frame as the
// submitted garment. Ground clearance is signed after the seat transform.
class FloorReach {
public:
	using Cap = physics::cloth::UpperContact;
	using Moving = std::array<Cap::Posed, 2>;
	Moving forefeet( const auto& bones ) const {
		return { upper[0].place( bones[11] ), upper[1].place( bones[14] ) };
	}
	static constexpr unsigned lanes = 16;
	struct Hit {
		unsigned site = 0, layer = 0;
		V3 bind{}, vertical{};
		float clearanceCm = std::numeric_limits<float>::infinity();
		bool moving = false;
	};
	struct Contacts {
		std::array<Hit, lanes> hit{};
		unsigned mask = 0;
	};
	ShinSection shin;

private:
	std::array<Cap, 2> upper{};
	// Keep a pin index, not a pointer into a mutable actor or render array.
	struct Site {
		float x, y, z;
		unsigned slot;
		V3 rest() const { return { x, y, z }; }
	};
	struct Rail {
		unsigned key, first;
		unsigned a, b, c;
		unsigned stitch = ~0u;
	};
	struct Span {
		StitchBridge bridge;
		StitchTie neighbour;
	};
	std::vector<Span> spans;
	struct Range {
		V3 lo{ 1.e6f, 1.e6f, 1.e6f }, hi{ -1.e6f, -1.e6f, -1.e6f };
		void add( V3 p ) {
			lo = simd_min( lo, p );
			hi = simd_max( hi, p );
		}
		float least( V3 up ) const {
			const V3 b = simd_min( lo * up, hi * up );
			return b.x + b.y + b.z;
		}
	};
	struct Bundle {
		Range bounds;
		std::vector<unsigned> plain;
		std::vector<Rail> sewn;
		float overhang = 0, extrapolation = 0;
	};
	std::vector<Site> sites;
	std::vector<unsigned> radial;
	std::array<Bundle, lanes * 9> groups;
	size_t guides = 0;
	Bundle& group( V3 p ) {
		unsigned band = unsigned( std::clamp( int( p.z / 10 ), 0, 8 ) );
		return groups[band * lanes + ShinSection::station( p )];
	}
	// Actual coefficients of the live hanging chart. One unit applied
	// all around a row gives exactly its share at this material station.
	static V3 shares( V3 p ) {
		static const auto basis = [] {
			std::array<V4, 48> b{};
			for ( unsigned i = 0; i < b.size(); ++i )
				b[i][i / lanes] = 1;
			return b;
		}();
		return clothSurface( basis.data(), p ).cm - p;
	}
	static unsigned layer( const auto& owner, unsigned slot ) {
		const auto pin = owner.pins[slot].tap( 0 );
		for ( unsigned k = 0; k < owner.Cuts; ++k ) {
			const auto& cut = owner.cut[k];
			if ( pin >= cut.base && pin < cut.base + cut.columns * cut.rows )
				return k;
		}
		throw std::invalid_argument( "Floor site outside material" );
	}
	template <class Study>
	Contacts test( const Study& owner, M4 seat, std::span<const V3, 48> proposed, float floorCm,
				   float clearanceCm, std::span<const V4> fine, std::span<const V4, 48> pressure,
				   std::span<const Cap::Posed> moving = {} ) const {
		if ( sites.empty() || guides != owner.panel.guide.size() ||
			 ( !fine.empty() && fine.size() != guides ) || !std::isfinite( floorCm + clearanceCm ) )
			throw std::invalid_argument( "Missing floor support profile" );
		const V3 up{ seat.columns[0].z, seat.columns[1].z, seat.columns[2].z };
		const float origin = seat.columns[3].z - floorCm;
		std::array<V4, 48> offsets;
		float lo = 0, hi = 0;
		for ( unsigned j = 0; j < proposed.size(); ++j ) {
			offsets[j] = simd_make_float4( proposed[j], pressure[j].w );
			float z = simd_dot( up, proposed[j] );
			lo = std::min( lo, z );
			hi = std::max( hi, z );
		}
		// On each cardinal axis the negative weights total at most 1/8.
		// Enclose both cubic passes before rejecting a whole height group.
		float pad = .28125f * ( hi - lo );
		lo -= pad;
		hi += pad;
		float minFine = 0, maxFine = 0;
		for ( V4 f : fine ) {
			minFine = std::min( minFine, float( f.z ) );
			maxFine = std::max( maxFine, float( f.z ) );
		}
		// A support displaces only along its posed unit normal. At
		// the back taper it can move at most 2.5 radii plus the seat
		// gap. Include those signed extrema before rejecting a bundle.
		for ( unsigned i = 0; i < ClothSupport::slots; ++i ) {
			const auto pad = ClothSupport::at( pressure.data(), i );
			if ( pad.load <= 0.f )
				continue;
			// The distal flare changes the front cap only.
			const float cuff = i % 3 == 2 ? pad.cuffRise() : 0.f;
			const float extent = simd_dot( up, pad.normal ) * pad.load * ( 2.5f * pad.radius + .6f + cuff );
			lo += std::min( 0.f, extent );
			hi += std::max( 0.f, extent );
		}
		lo += minFine;
		hi += maxFine;
		auto pose = [&]( unsigned id ) -> V3 {
			const Site& s = sites[id];
			V3 p = clothSurface( offsets.data(), s.rest() ).cm;
			auto q = simd_mul( seat, simd_make_float4( p, 1.f ) ).xyz;
			if ( !fine.empty() )
				q += owner.pins[s.slot].read( fine ).xyz;
			return q;
		};
		Contacts result;
		float ceiling = clearanceCm;
		for ( const auto& s : moving )
			if ( s.weight > 0.f )
				ceiling = std::max( ceiling, s.high.z - floorCm );
		auto inspect = [&]( unsigned id, V3 point ) {
			if ( !std::isfinite( simd_length_squared( point ) ) )
				throw std::runtime_error( "Nonfinite floor witness" );
			float gap = point.z - floorCm;
			bool toe = false;
			if ( point.z < floorCm + ceiling ) {
				for ( const auto& s : moving ) {
					const auto rise = s.lift( point );
					if ( rise > 0.f && clearanceCm - rise < gap ) {
						gap = clearanceCm - rise;
						toe = true;
					}
				}
			}
			if ( gap >= clearanceCm )
				return;
			auto& s = sites[id];
			V3 p = s.rest();
			unsigned column = ShinSection::station( p );
			auto& hit = result.hit[column];
			if ( hit.clearanceCm > gap ) {
				result.mask |= 1u << column;
				hit = { owner.pins[s.slot].site, layer( owner, s.slot ), p, shares( p ), gap, toe };
			}
		};
		for ( const auto& g : groups ) {
			if ( g.plain.empty() && g.sewn.empty() )
				continue;
			const float minimum = origin + g.bounds.least( up ) + lo;
			if ( minimum < ceiling + .0001f )
				for ( unsigned id : g.plain )
					inspect( id, pose( id ) );
			if ( g.sewn.empty() || minimum >= ceiling + g.overhang + g.extrapolation * ( hi - lo ) + .0001f )
				continue;
			for ( auto& rail : g.sewn ) {
				const auto& row = owner.ties.rows[rail.key];
				auto copy = [&]( unsigned j ) { return radial[rail.first + j]; };
				auto centre = [&]( const auto& at ) -> V3 {
					return .25f * ( at( copy( 0 ) ) + at( copy( 1 ) ) + at( copy( 2 ) ) + at( copy( 3 ) ) );
				};
				const V3 a = pose( rail.a ), b = pose( rail.b ) - a, c = pose( rail.c ) - a;
				const V3 n = simd_normalize( simd_cross( b, c ) );
				V3 target = a + row.s * b + row.t * c + row.heightCm * n;
				if ( rail.stitch != ~0u ) {
					const auto& link = spans[rail.stitch];
					target = tailoring::TrimTies::draw( target, link.bridge, link.neighbour, pose );
				}
				if ( row.profile == LaidThread ) {
					const V3 delta = target - centre( pose );
					for ( unsigned j = 0; j < row.count; ++j )
						inspect( copy( j ), pose( copy( j ) ) + delta );
					continue;
				}
				// Match the polar transport of rolled piping in sewTrim.
				auto rest = [&]( unsigned i ) { return sites[i].rest(); };
				V3 r = rest( rail.a ), u = rest( rail.b ) - r, v = rest( rail.c ) - r;
				V3 x = simd_normalize( u ), z = simd_normalize( simd_cross( u, v ) ), y = simd_cross( z, x );
				V3 dx = b / simd_dot( u, x ), dy = ( c - dx * simd_dot( v, x ) ) / simd_dot( v, y );
				V3 ex = simd_normalize( dx + simd_cross( dy, n ) ), ey = simd_cross( n, ex );
				const V3 root = centre( rest );
				for ( unsigned j = 0; j < row.count; ++j ) {
					const auto d = rest( copy( j ) ) - root;
					inspect( copy( j ),
							 target + ex * simd_dot( d, x ) + ey * simd_dot( d, y ) + n * simd_dot( d, z ) );
				}
			}
		}
		return result;
	}

public:
	Contacts coarse( const auto& owner, M4 seat, std::span<const V3, 48> proposed, float floorCm,
					 float clearanceCm, std::span<const V4, 48> pressure,
					 std::span<const Cap::Posed> moving = {} ) const {
		return test( owner, seat, proposed, floorCm, clearanceCm, {}, pressure, moving );
	}
	Contacts contact( const auto& owner, M4 seat, std::span<const V3, 48> proposed, float floorCm,
					  float clearanceCm, std::span<const V4> fine, std::span<const V4, 48> pressure ) const {
		if ( fine.empty() )
			throw std::invalid_argument( "Missing resolved cloth field" );
		return test( owner, seat, proposed, floorCm, clearanceCm, fine, pressure );
	}
	size_t size() const { return sites.size(); }
	// Call once after the actual reverse-facing, trim and pin corrections.
	void fit( const Mesh& mesh, const auto& owner, const auto& active, const auto& interior ) {
		if ( !sites.empty() )
			throw std::invalid_argument( "Duplicate floor profile" );
		// ORR2 feet remain rigid through z=8 in Glass. The cuff and
		// stockings use distinct material and transform paths. Fit each
		// side independently so a mirrored sole cannot erase asymmetry.
		for ( unsigned side = 0; side < 2; ++side )
			upper[side].fit( [&]( const auto& accept ) {
				for ( const auto& v : mesh.vertices ) {
					if ( v.uv.w != 5.f + side || v.p.z > 8.f || v.p.x < 7.f )
						continue;
					if ( v.p.w != 6.f || ( side ? v.p.y <= 0.f : v.p.y >= 0.f ) )
						throw std::invalid_argument( "Unexpected rigid forefoot material or side" );
					accept( v.p.xyz );
				}
			} );
		guides = owner.panel.guide.size();
		std::vector<unsigned> index( mesh.vertices.size(), ~0u );
		for ( unsigned k = 0; k < owner.pins.size(); ++k ) {
			unsigned id = owner.pins[k].site;
			if ( !active( id ) )
				continue;
			const V3 p = mesh.vertices.at( id ).p.xyz;
			if ( !std::isfinite( simd_length_squared( p ) ) || index.at( id ) != ~0u )
				throw std::invalid_argument( "Invalid or repeated site in floor profile" );
			index[id] = unsigned( sites.size() );
			sites.push_back( { p.x, p.y, p.z, k } );
		}
		if ( sites.empty() || mesh.indices.size() % 3 )
			throw std::invalid_argument( "Missing floor geometry" );
		std::vector<bool> sewn( sites.size() );
		auto lookup = [&]( unsigned id ) {
			if ( index.at( id ) == ~0u )
				throw std::invalid_argument( "Detached sewn site in floor profile" );
			return index[id];
		};
		const auto& ties = owner.ties;
		for ( unsigned i = 0; i < ties.rows.size(); ++i ) {
			const auto& r = ties.rows[i];
			if ( !active( ties.copies.at( r.first ) ) )
				continue;
			if ( r.count < 4 || ( r.profile != LaidThread && r.profile != RolledPiping ) )
				throw std::invalid_argument( "Missing floor trim profile" );
			auto point = [&]( unsigned id ) { return sites[lookup( id )].rest(); };
			const V3 center = ties.center( r, point );
			auto& g = group( center );
			g.sewn.push_back( { i, unsigned( radial.size() ), lookup( r.a ), lookup( r.b ), lookup( r.c ) } );
			const auto* bridge = ties.span( i );
			if ( bridge ) {
				auto local = [&]( auto t ) {
					t.a = lookup( t.a );
					t.b = lookup( t.b );
					t.c = lookup( t.c );
					return t;
				};
				g.sewn.back().stitch = unsigned( spans.size() );
				spans.push_back( { local( *bridge ), local( ties.rows.at( bridge->other ) ) } );
			}
			float turn = 0;
			for ( unsigned k = 0; k < r.count; ++k ) {
				unsigned j = lookup( ties.copies.at( r.first + k ) );
				if ( sewn[j] )
					throw std::invalid_argument( "Duplicate trim on floor" );
				sewn[j] = true;
				radial.push_back( j );
				V3 p = sites[j].rest();
				g.bounds.add( p );
				turn = std::max( turn, simd_distance( p, center ) );
			}
			// Extrapolating a seat beyond the backing triangle can carry
			// the root farther than the coarsest displacement. A translated
			// strip also subtracts its own four-point root motion.
			float outside = std::max( 0.f, r.s + r.t - 1.f ) + std::max( 0.f, -r.s ) + std::max( 0.f, -r.t );
			bool rolled = r.profile == RolledPiping;
			g.extrapolation = std::max( g.extrapolation, outside + ( rolled ? 0.f : 1.f ) );
			g.overhang = std::max( g.overhang, 2.f * ( std::abs( r.heightCm ) + ( rolled ? turn : 0.f ) ) +
												   ( bridge ? bridge->travelCm : 0.f ) );
		}
		for ( unsigned i = 0; i < sites.size(); ++i )
			if ( !sewn[i] ) {
				auto& g = group( sites[i].rest() );
				g.bounds.add( sites[i].rest() );
				g.plain.push_back( i );
			}
		interior( [&]( std::span<const uint32_t> sheet ) {
			if ( sheet.empty() || sheet.size() % 3 )
				throw std::invalid_argument( "Partial lining sheet" );
			for ( size_t j = 0; j < sheet.size(); j += 3 ) {
				auto a = lookup( sheet[j] ), b = lookup( sheet[j + 1] ), c = lookup( sheet[j + 2] );
				if ( sewn[a] || sewn[b] || sewn[c] )
					throw std::invalid_argument( "Thread in lining sheet" );
				shin.add( sites[a].rest(), sites[b].rest(), sites[c].rest() );
			}
		} );
	}
};
} // namespace orra::weave
