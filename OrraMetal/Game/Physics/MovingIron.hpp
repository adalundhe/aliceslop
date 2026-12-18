#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/GatePose.hpp"
#include "Game/City/City.hpp"
#include "Game/Environment/StormRelief.hpp"
#include <algorithm>
#include <array>
#include <vector>
#include <stdexcept>
#include <limits>
#include <tuple>
#include <span>
namespace orra::physics::fittings {
// Decompose a closed orthogonal casting once, from its submitted skin.
// Every grid cut comes from the actual mesh. Opposite scans must agree
// on every occupied interval, including holes and rebates.
struct Piece {
	V3 lo{}, hi{};
	V3 centre() const { return ( lo + hi ) * .5f; }
	V3 half() const { return ( hi - lo ) * .5f; }
	double cc() const {
		const auto d = hi - lo;
		return double( d.x ) * double( d.y ) * double( d.z );
	}
};
class Casting {
	using Triplet = std::array<int, 3>;
	static constexpr int maxAxis = 128;
	struct Columns {
		std::array<std::vector<float>, 3> planes{};
		Triplet n{};
		int total = 0;
		int index( int a, float p ) const {
			const auto& cuts = planes[a];
			auto it = std::lower_bound( cuts.begin(), cuts.end(), p );
			if ( it == cuts.end() || *it != p )
				throw std::logic_error( "Missing ironwork plane" );
			return int( it - cuts.begin() );
		}
		V3 corner( Triplet c ) const { return { planes[0][c[0]], planes[1][c[1]], planes[2][c[2]] }; }
		int at( Triplet c ) const { return ( c[2] * n[1] + c[1] ) * n[0] + c[0]; }
		template <class F> void visit( Triplet lo, Triplet hi, F fn ) const {
			for ( int z = lo[2]; z < hi[2]; ++z )
				for ( int y = lo[1]; y < hi[1]; ++y )
					for ( int x = lo[0]; x < hi[0]; ++x )
						fn( Triplet{ x, y, z }, at( { x, y, z } ) );
		}
		explicit Columns( const Mesh& mesh ) {
			if ( mesh.indices.empty() || mesh.indices.size() % 3 )
				throw std::invalid_argument( "Empty or incomplete casting" );
			for ( const auto index : mesh.indices ) {
				if ( index >= mesh.vertices.size() )
					throw std::domain_error( "Invalid plate vertex" );
				const V3 v = mesh.vertices[index].p.xyz;
				if ( !( simd_length_squared( v ) < 1.e8f ) )
					throw std::domain_error( "Invalid hinge offset" );
				for ( int i = 0; i < 3; ++i )
					planes[i].push_back( v[i] );
			}
			for ( int i = 0; i < 3; ++i ) {
				auto& cuts = planes[i];
				std::sort( cuts.begin(), cuts.end() );
				cuts.erase( std::unique( cuts.begin(), cuts.end() ), cuts.end() );
				n[i] = int( cuts.size() ) - 1;
				if ( n[i] < 1 || n[i] > maxAxis )
					throw std::length_error( "Invalid casting subdivision" );
			}
			total = n[0] * n[1] * n[2];
			if ( total > 65536 )
				throw std::length_error( "Too many plate cells" );
		}
		// Intersect from each orthogonal direction, charging signed
		// area on both sides of a face. An internal duplicated surface,
		// incomplete face or winding inversion is an error.
		std::vector<unsigned char> fill( const Mesh& mesh ) const {
			const auto point = [&]( size_t k ) -> V3 { return mesh.vertices[mesh.indices[k]].p.xyz; };
			std::vector<std::array<double, 6>> faces( total );
			for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
				const V3 a = point( k ), b = point( k + 1 ), c = point( k + 2 );
				const V3 lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
				int normal = -1;
				for ( int t = 0; t < 3; ++t )
					if ( lo[t] == hi[t] ) {
						if ( normal >= 0 )
							throw std::domain_error( "Degenerate iron face" );
						normal = t;
					}
				if ( normal < 0 )
					throw std::domain_error( "An oblique fitting needs a convex collider" );
				const int u = ( normal + 1 ) % 3, v = ( normal + 2 ) % 3;
				const int i = index( u, lo[u] ), j = index( v, lo[v] );
				// Tessellation must end at each change of section. Both
				// submitted cuts satisfy this; reject a bridged hole.
				if ( index( u, hi[u] ) != i + 1 || index( v, hi[v] ) != j + 1 )
					throw std::domain_error( "Unresolved iron face" );
				const double cross = ( double( b[u] ) - a[u] ) * ( double( c[v] ) - a[v] ) -
									 ( double( b[v] ) - a[v] ) * ( double( c[u] ) - a[u] );
				const double ratio = .5 * cross / ( ( double( hi[u] ) - lo[u] ) * ( double( hi[v] ) - lo[v] ) );
				Triplet cell{};
				cell[u] = i;
				cell[v] = j;
				const int p = index( normal, lo[normal] );
				if ( p > 0 ) {
					cell[normal] = p - 1;
					faces[at( cell )][2 * normal + 1] += ratio;
				}
				if ( p < n[normal] ) {
					cell[normal] = p;
					faces[at( cell )][2 * normal] += ratio;
				}
			}
			std::vector<unsigned char> solid( total, 0 );
			for ( int axis = 0; axis < 3; ++axis ) {
				const int u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
				for ( int a = 0; a < n[u]; ++a )
					for ( int b = 0; b < n[v]; ++b ) {
						int parity = 0;
						Triplet cell{};
						cell[u] = a;
						cell[v] = b;
						for ( int k = 0; k < n[axis]; ++k ) {
							cell[axis] = k;
							auto i = at( cell );
							auto face = [&]( int side ) {
								const auto f = faces[i][2 * axis + side];
								if ( std::abs( f - std::round( f ) ) > 1.e-7 || std::abs( f ) > 1.0000001 )
									throw std::domain_error( "Open or repeated face" );
								parity -= int( std::round( f ) );
								if ( parity < 0 || parity > 1 )
									throw std::domain_error( "Winding error in moving fitting" );
							};
							face( 0 );
							if ( axis && solid[i] != parity )
								throw std::domain_error( "Inconsistent axial section" );
							solid[i] = static_cast<unsigned char>( parity );
							if ( k + 1 == n[axis] )
								face( 1 );
						}
						if ( parity )
							throw std::domain_error( "Open iron cavity" );
					}
			}
			return solid;
		}
		std::vector<Piece> coalesce( std::vector<unsigned char> mask, Triplet order ) const {
			std::vector<Piece> found;
			visit( {}, n, [&]( Triplet p, int i ) {
				if ( !mask[i] )
					return;
				Triplet end = p;
				for ( int& k : end )
					++k;
				for ( int a : order )
					while ( end[a] < n[a] ) {
						Triplet next = p, last = end;
						next[a] = end[a];
						++last[a];
						bool clear = true;
						visit( next, last, [&]( Triplet, int j ) {
							if ( !mask[j] )
								clear = false;
						} );
						if ( !clear )
							break;
						++end[a];
					}
				visit( p, end, [&]( Triplet, int j ) { mask[j] = 0; } );
				found.push_back( { corner( p ), corner( end ) } );
			} );
			return found;
		}
	};

public:
	static std::vector<Piece> divide( const Mesh& mesh ) {
		Columns chart( mesh );
		const auto mask = chart.fill( mesh );
		std::vector<Piece> best;
		Triplet order{ 0, 1, 2 };
		do {
			auto fit = chart.coalesce( mask, order );
			if ( best.empty() || fit.size() < best.size() )
				best = std::move( fit );
		} while ( std::next_permutation( order.begin(), order.end() ) );
		if ( best.empty() || best.size() > 255 )
			throw std::length_error( "Unusable hinge section" );
		return best;
	}
};

class MovingIron {
	using S = environment::StormRelief;
	struct Gate {
		uint32_t key{};
		V3 pivot{};
		size_t begin{}, count{};
		float angle{};
	};
	std::vector<Gate> gates;
	std::vector<Piece> stock;
	std::vector<Collider> contacts;
	static float read( const drainage::GatePose& pose ) {
		if ( !pose.valid )
			return S::closedRad;
		if ( !( pose.angleRad >= S::openRad - 1.e-5f && pose.angleRad <= S::closedRad + 1.e-5f ) )
			throw std::logic_error( "Hydraulic motion outside mechanical stops" );
		// The hard stop has one representation regardless of approach.
		return pose.angleRad == 0.f ? 0.f : pose.angleRad;
	}
	void place( const Gate& gate, float angle, float finish ) {
		const auto q = simd_quaternion( angle, S::axis );
		const auto& friction = substance( Material::Iron );
		const auto velocity = S::axis * ( ( finish - angle ) * SimulationHz );
		for ( size_t i = 0; i < gate.count; ++i ) {
			const auto& piece = stock[gate.begin + i];
			const auto radius = simd_act( q, piece.centre() );
			auto& c = contacts[gate.begin + i];
			c = {};
			// The owner is the persistent valve, not the changing raw
			// slot, rendering draw index or position of this parcel.
			c.id = ( uint64_t( 13 ) << 60 ) | ( uint64_t( gate.key ) << 8 ) | uint64_t( i + 1 );
			c.shape = { Geometry::Box, piece.half() };
			c.positionCm = gate.pivot + radius;
			c.rotation = q.vector;
			c.angularRadS = velocity;
			c.pivotArmCm = radius;
			c.material = Material::Iron;
			c.friction = friction.friction;
			c.restitution = friction.restitution;
		}
	}

public:
	void publish( const City& city, V3 origin, const auto& stage ) {
		gates.clear();
		stock.clear();
		for ( const auto& p : city.parcels() ) {
			const auto* marker = city.stormPort( p );
			if ( !marker )
				continue;
			const V3 pivot = ( V3{ City::block * p.x, City::block * p.y, 0 } - origin ) + S::shaft;
			const auto pieces = Casting::divide( city.stormLeaf( p ) );
			Gate g{ marker->portId, pivot, stock.size(), pieces.size(), read( stage( marker->portId ) ) };
			gates.push_back( g );
			stock.insert( stock.end(), pieces.begin(), pieces.end() );
		}
		contacts.resize( stock.size() );
		for ( const auto& gate : gates )
			place( gate, gate.angle, gate.angle );
	}
	size_t size() const { return gates.size(); }
	std::span<const Collider> committed() const { return contacts; }
	// Sweeps use the exact angular interval just paid by the sluice.
	// The renderer, optical precipitation and next tick use its endpoint.
	bool advance( const auto& stage, const auto& submit ) {
		bool changed = false;
		for ( auto& g : gates ) {
			const float end = read( stage( g.key ) );
			if ( end != g.angle ) {
				place( g, g.angle, end );
				changed = true;
			}
			for ( size_t i = 0; i < g.count; ++i )
				submit( contacts[g.begin + i] );
			if ( end != g.angle ) {
				place( g, end, end );
				g.angle = end;
			}
		}
		return changed;
	}
};
} // namespace orra::physics::fittings
