#pragma once
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Garments/LayerContact.hpp"
#include "Game/Physics/PressureShell.hpp"
#include <tuple>
#include "Game/Physics/FacetContact.hpp"

namespace orra::weave {
// This chart is immutable, in bind centimetres. Every retained site is
// a fitted garment vertex. Split normals and UVs can share a query only
// if the position and all four chart weights match. Stitched copies
// follow their real backing in sewTrim after projection.
struct ContactCut {
	struct Site {
		V3 point;
		unsigned slot;
	};
	struct Block {
		V3 centre;
		float radiusCm, travelCm;
		unsigned first, count;
	};
	// The front and back are different cuts. Keep separate offsets,
	// friction, mass and support. A local press is allowed to carry
	// both sides of a sewn region through the same additional move.
	std::vector<unsigned> back;
	std::vector<Site> sites;
	void pairLayers( const auto& lining, const auto& shell, std::span<const Guide> guides ) {
		if ( !shell.columns || shell.columns != lining.columns || shell.rows != lining.rows ||
			 lining.bottom != shell.bottom || lining.top != shell.top || shell.base == lining.base ||
			 back.size() != guides.size() )
			throw std::invalid_argument( "Misregistered paired layers" );
		for ( unsigned i = 0; i < shell.columns * shell.rows; i++ ) {
			unsigned a = lining.base + i, b = shell.base + i;
			if ( a >= guides.size() || b >= guides.size() || guides[a].part != guides[b].part )
				throw std::invalid_argument( "Incompatible layer pair" );
			back[a] = b;
			back[b] = a;
		}
	}
	std::vector<Block> blocks;
	void fit( const Mesh& mesh, const auto& study ) {
		back.assign( study.panel.guide.size(), ~0u );
		sites.clear();
		blocks.clear();
		std::vector<uint8_t> thread( mesh.vertices.size() );
		for ( unsigned i : study.ties.copies )
			thread.at( i ) = 1;
		struct Entry {
			std::array<int, 3> cell;
			unsigned slot;
		};
		std::vector<Entry> order;
		auto at = [&]( unsigned i ) { return V3( mesh.vertices[study.pins[i].site].p.xyz ); };
		auto key = [&]( unsigned i ) {
			auto p = at( i );
			const auto& a = study.pins[i];
			return std::tuple( float( p.x ), float( p.y ), float( p.z ), a.ab, a.cd, a.st );
		};
		// Coherent queries within a patch share the boundary mask.
		constexpr float side = 4.5f;
		for ( unsigned i = 0; i < study.pins.size(); ++i ) {
			auto id = study.pins[i].site;
			if ( thread.at( id ) || mesh.vertices[id].uv.w != 7.f )
				continue;
			V3 p = at( i );
			if ( !std::isfinite( simd_length_squared( p ) ) || simd_length_squared( p ) > 1.e8f )
				throw std::invalid_argument( "Invalid pressure chart origin" );
			order.push_back( { { int( std::floor( p.x / side ) ), int( std::floor( p.y / side ) ),
								 int( std::floor( p.z / side ) ) },
							   i } );
		}
		std::sort( order.begin(), order.end(), [&]( const Entry& a, const Entry& b ) {
			if ( a.cell != b.cell )
				return a.cell < b.cell;
			const auto x = key( a.slot ), y = key( b.slot );
			return x != y ? x < y : a.slot < b.slot;
		} );
		for ( unsigned k = 0; k < order.size(); ) {
			auto cell = order[k].cell;
			Block b{};
			b.first = unsigned( sites.size() );
			V3 lo = at( order[k].slot ), hi = lo;
			do {
				auto i = order[k++].slot;
				if ( sites.size() != b.first && key( i ) == key( sites.back().slot ) )
					continue;
				auto point = at( i );
				sites.push_back( { point, i } );
				lo = simd_min( lo, point );
				hi = simd_max( hi, point );
				auto pin = LayerSite::from( study.pins[i] );
				b.travelCm = std::max( b.travelCm, pin.pressedCm( study.panel.guide ) );
			} while ( k < order.size() && order[k].cell == cell );
			b.count = unsigned( sites.size() ) - b.first;
			b.centre = .5f * ( lo + hi );
			b.radiusCm = .5f * simd_length( hi - lo );
			blocks.push_back( b );
		}
		validate( mesh, study );
	}
	void validate( const Mesh& mesh, const auto& study ) const {
		unsigned next = 0;
		for ( const auto& b : blocks ) {
			if ( b.first != next || !b.count || b.count > sites.size() - next ||
				 !( b.travelCm >= 0.f && b.radiusCm >= 0.f ) )
				throw std::invalid_argument( "Broken pressure block" );
			for ( unsigned stop = next + b.count; next < stop; ++next ) {
				const auto& v = sites[next];
				if ( v.slot >= study.pins.size() ||
					 !( simd_length( v.point - b.centre ) <= b.radiusCm + .0001f ) )
					throw std::invalid_argument( "Unbound pressure query" );
				const auto& p = study.pins[v.slot];
				if ( p.site >= mesh.vertices.size() || mesh.vertices[p.site].uv.w != 7.f ||
					 !simd_all( mesh.vertices[p.site].p.xyz == v.point ) )
					throw std::invalid_argument( "Wrong pressure surface" );
				for ( int k = 0; k < 4; ++k )
					if ( p.tap( k ) >= study.panel.guide.size() || study.panel.guide[p.tap( k )].part != 7 )
						throw std::invalid_argument( "Pressure cannot move another panel" );
				if ( LayerSite::from( p ).pressedCm( study.panel.guide ) > b.travelCm + .0001f )
					throw std::invalid_argument( "Stale pressure excursion" );
			}
		}
		if ( !next || next != sites.size() )
			throw std::invalid_argument( "Missing pressure chart" );
	}
};

// The boundary is posed in facing cm. The six leg supports and the
// material path are expressed in pelvis cm. Keep both spaces explicit.
struct ContactState {
	using Boundary = physics::cloth::MovingBoundary<24>;
	using Hit = Boundary::Hit;
	struct Peak {
		float cm{};
		unsigned side{}, source{}, site{};
		void see( float value, unsigned hand, unsigned part, unsigned id ) {
			if ( value > cm )
				*this = { value, hand, part, id };
		}
	};
	struct Report {
		unsigned touched{}, pinned{}, limited{}, protectedByLeg{}, moved{};
		Peak approach, residual;
	};
	std::vector<uint8_t> changed;
	void prepare( size_t size ) { changed.resize( size ); }
	void finish( std::span<uint8_t> flags ) const {
		if ( flags.size() != changed.size() )
			throw std::logic_error( "Stale pressure flags" );
		for ( unsigned i = 0; i < flags.size(); ++i )
			flags[i] |= changed[i];
	}
	static V3 point( const M4& m, V3 p ) { return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz; }
	static V3 vector( const M4& m, V3 p ) { return simd_mul( m, simd_make_float4( p, 0.f ) ).xyz; }
	// Limit travel toward a loaded leg by the change in the same
	// finite support the surface already experiences. Subtracting its
	// current offset avoids pushing a resting knee outward a second time.
	static float room( const V4* controls, float z, V3 p, V3 dp ) {
		const float d2 = simd_length_squared( dp );
		if ( d2 < 1.e-10f )
			return 0.f;
		auto constrained = [&]( V3 x ) { return settleCloth( controls, z, ClothSurface{ x, {}, {}, {} } ).cm; };
		if ( z <= 30.f || z >= 100.5f )
			return 1.f;
		const V3 free = constrained( p + dp ) - constrained( p );
		return std::clamp( simd_dot( dp, free ) / d2, 0.f, 1.f );
	}
	void distribute( const LayerSite& link, std::span<const Guide> guides, std::span<const Mark> marks,
					 const V4* controls, const M4& toSeat, float z, V3 p, const Hit& hit, unsigned side,
					 unsigned site, std::span<const Support> frame, float floorCm, std::span<V4> field,
					 Report& report, std::span<const unsigned> backing, const auto& skin, const M4& seat ) {
		++report.touched;
		report.approach.see( hit.amountCm, side, hit.source, site );
		// A chart edge may represent the same station twice.
		V4 weight = link.weight, mobility{};
		float sum = 0;
		for ( unsigned i = 0; i < 4; ++i ) {
			const auto k = link.index[i];
			for ( unsigned j = i + 1; j < 4; ++j )
				if ( link.index[j] == k ) {
					weight[i] += weight[j];
					weight[j] = 0;
				}
			const auto& g = guides[k];
			// A cut has a fresh zeroed velocity history. Its cold
			// initialization does not yet populate the wet mass terms.
			const float inverse = marks[k].inverseKg > 0.f ? marks[k].inverseKg : g.inverseKg;
			mobility[i] = weight[i] * inverse * g.freeM;
			sum += mobility[i] * weight[i];
		}
		if ( !( sum > 0.f ) ) {
			++report.pinned;
			report.residual.see( hit.amountCm, side, hit.source, site );
			return;
		}
		V3 shift[4]{}, surface{};
		for ( unsigned i = 0; i < 4; ++i )
			if ( mobility[i] > 0.f ) {
				auto k = link.index[i];
				const V3 before = field[k].xyz;
				auto q = limited( before + hit.direction * ( hit.amountCm * mobility[i] / sum ),
								  guides[k].excursionCm() );
				q.z = std::max( float( q.z ), -std::max( 0.f, frame[k].cm.z - floorCm ) );
				shift[i] = q - before;
				surface += weight[i] * shift[i];
			}
		float achieved = simd_dot( surface, hit.direction );
		if ( achieved + .0001f < hit.amountCm )
			++report.limited;
		float admissible = 0.f;
		if ( achieved > 1.e-6f ) {
			const V3 offset = vector( toSeat, link.sample( field ) );
			const V3 carrier = point( toSeat, p ) - offset;
			const V3 delta = vector( toSeat, surface );
			admissible = room( controls, z, carrier + offset, delta );
			if ( admissible < .9999f ) {
				// A single patch can have several split contacts.
				// Bound the total inward motion from the unshifted
				// carrier so repeated contacts cannot eat the same room.
				const float distance = simd_length( delta );
				const auto along = delta / distance;
				const float prior = std::max( 0.f, simd_dot( offset, along ) );
				const auto foot = carrier + offset - along * prior;
				const float requested = prior + distance;
				const float allowance = requested * room( controls, z, foot, requested * along );
				admissible = std::min( admissible, std::max( 0.f, ( allowance - prior ) / distance ) );
			}
			// Use the true post-tissue knit in addition to the finite
			// knee and shank. Limit the contribution towards the local
			// leg before writing either side of a contacted shell.
			const float remaining = simd_length( surface ) * admissible;
			if ( remaining > 1.e-5f ) {
				const auto facet = skin.nearest( p, remaining + .08f );
				if ( facet.found() ) {
					const float along = simd_dot( -surface, facet.normal );
					const float clear = simd_dot( p - facet.point, facet.normal ) - .06f;
					if ( along > 1.e-6f )
						admissible = std::min( admissible, std::max( 0.f, clear / along ) );
				}
			}
			// A pressure site may sit on silk while wool is already
			// against the leg. Respect the seat at each paired guide.
			for ( unsigned i = 0; i < 4 && admissible > 0.f; ++i ) {
				const auto peer = backing[link.index[i]];
				if ( peer == ~0u || mobility[i] == 0.f || guides[peer].freeM <= 0.f )
					continue;
				const auto& g = guides[peer];
				const float proposed = simd_length( shift[i] ) * admissible;
				if ( proposed <= 1.e-5f )
					continue;
				const V3 outer = point( seat, clothSurface( controls, g.restCm ).cm ) + field[peer].xyz;
				const auto b = skin.nearest( outer, proposed + .08f );
				if ( !b.found() )
					continue;
				const float into = -simd_dot( b.normal, shift[i] );
				if ( into > 1.e-6f )
					admissible = std::min(
						admissible, std::max( 0.f, ( simd_dot( outer - b.point, b.normal ) - .06f ) / into ) );
			}
			if ( admissible < .99f )
				++report.protectedByLeg;
		}
		report.residual.see( hit.amountCm - admissible * achieved, side, hit.source, site );
		if ( admissible == 0.f )
			return;
		++report.moved;
		for ( unsigned i = 0; i < 4; ++i )
			if ( mobility[i] > 0.f ) {
				auto k = link.index[i];
				const V3 delta = admissible * shift[i];
				field[k].xyz += delta;
				const unsigned twin = backing[k];
				if ( twin != ~0u && guides[twin].freeM > 0.f ) {
					auto v = limited( field[twin].xyz + delta, guides[twin].excursionCm() );
					v.z = std::max( float( v.z ), -std::max( 0.f, frame[twin].cm.z - floorCm ) );
					field[twin].xyz = v;
					changed[twin] = 1;
				}
				changed[k] = 1;
			}
	}
	Report project( const auto& study, const V4* controls, const M4& seat, std::span<const Support> frame,
					float floorCm, std::span<V4> field, std::span<const Mark> marks, const auto& pair,
					const auto& skin ) {
		if ( study.contact.back.size() != field.size() || changed.size() != field.size() ||
			 frame.size() != field.size() || marks.size() != field.size() ||
			 field.size() != study.panel.guide.size() || study.contact.blocks.empty() )
			throw std::logic_error( "Missing pressure field" );
		std::fill( changed.begin(), changed.end(), 0 );
		std::array<Boundary, 2> boundary;
		for ( unsigned i = 0; i < 2; ++i )
			boundary[i].fit( pair.side[i] );
		Report report{};
		const auto toSeat = simd_inverse( seat );
		// A millimetre working gap for the fabric surface. Test the
		// actual submitted skins independently of this search margin.
		constexpr float gapCm = .10f;
		for ( const auto& b : study.contact.blocks ) {
			const auto bound = clothSurface( controls, b.centre );
			const V3 centre = point( seat, bound.cm );
			float scale = std::sqrt( simd_length_squared( bound.dx ) + simd_length_squared( bound.dy ) +
									 simd_length_squared( bound.dz ) );
			const float radius = gapCm + b.travelCm + b.radiusCm * std::max( 1.f, scale );
			const Boundary::Mask mask[] = { boundary[0].near( centre, radius ),
											boundary[1].near( centre, radius ) };
			if ( !( mask[0] | mask[1] ) )
				continue;
			for ( unsigned i = b.first; i < b.first + b.count; ++i ) {
				auto& s = study.contact.sites[i];
				const auto& pin = study.pins[s.slot];
				const auto base = clothSurface( controls, s.point );
				const auto link = LayerSite::from( pin );
				const auto p = point( seat, base.cm ) + link.sample( field );
				const auto fallback = vector( seat, V3{ -1, 0, 0 } );
				V3 inward{};
				if ( study.contact.back[link.index[0]] != ~0u ) {
					const auto out = base.carry( V3{ s.point.x, s.point.y, 0 } );
					if ( simd_length_squared( out ) > 1.e-8f )
						inward = -vector( seat, simd_normalize( out ) );
				}
				Boundary::Pressure load{};
				for ( unsigned hand = 0; hand < 2; ++hand )
					boundary[hand].gather( p, fallback, mask[hand], gapCm, load, hand, inward );
				const auto hit = load.result();
				const auto side = load.owner;
				if ( hit.amountCm > 0.f )
					distribute( link, study.panel.guide, marks, controls, toSeat, s.point.z, p, hit, side,
								pin.site, frame, floorCm, field, report, study.contact.back, skin, seat );
			}
		}
		return report;
	}
};
} // namespace orra::weave
