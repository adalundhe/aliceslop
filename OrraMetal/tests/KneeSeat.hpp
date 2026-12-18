#pragma once
#include "tests/FacingTest.hpp"
#include <array>
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>
#include <cmath>
#include "Game/Runtime/Shared.h"

namespace orra::reachChecks {
// Independent of the guide radii and local camera. Look for strict
// interior triangle crossings, reporting both materials and the skin
// region of the first pair. A touching rim alone is not an intersection.
class KneeSeat {
	using Triangle = facingTest::Triangle;
	struct Face {
		unsigned a, b, c, first, body, zone;
	};
	struct Node {
		unsigned first, end, left = 0, right = 0;
		V3 lo{}, hi{};
	};
	std::vector<Face> leg, skirt;
	// Separate body groups for the carried item, and the two rigid
	// mount charts. The NS01 bed belongs to the skirt, not to these.
	std::array<std::vector<unsigned>, 3> sites;
	float worst[3]{}, swapped[3]{};
	static unsigned worn( V4 uv ) { return uv.w == 8.f ? 2u : mountChart( uv ) ? unsigned( uv.w ) + 2u : 0u; }
	struct Contact {
		unsigned wool = 0, silk = 0, cotton = 0, other = 0, setting = 0, bed = 0;
		unsigned item = UINT32_MAX, panel = UINT32_MAX, material = UINT32_MAX, trim = UINT32_MAX;
		void record( const Mesh& mesh, const Face& a, const Face& b ) {
			const auto& v = mesh.vertices[b.a];
			if ( v.p.w == 7.f && v.uv.z == -5.f ) {
				++bed;
				return;
			}
			if ( ( v.p.w == 7.f || v.p.w == 8.f ) && v.c.w < 0.f )
				++setting;
			else if ( v.p.w == 2.f )
				++wool;
			else if ( v.p.w == 3.f )
				++silk;
			else if ( v.p.w == 4.f )
				++cotton;
			else
				++other;
			if ( item == UINT32_MAX ) {
				item = a.first;
				panel = b.first;
				material = unsigned( v.p.w );
				trim = unsigned( mesh.vertices[a.a].p.w );
			}
		}
	};
	std::vector<Node> tree;
	std::vector<Triangle> posed;
	// Only strict intersections are retained. All sites are drawn, not
	// conservative cage points. Keep native float precision and explicit
	// triangle identities in each history for independent reconstruction.
	std::ofstream cuts;
	uint32_t records = 0;
	unsigned split( unsigned first, unsigned end, const Mesh& mesh ) {
		const unsigned k = unsigned( tree.size() );
		tree.push_back( { first, end } );
		if ( end - first <= 8 )
			return k;
		auto ctr = [&]( const Face& t ) {
			return mesh.vertices[t.a].p.xyz + mesh.vertices[t.b].p.xyz + mesh.vertices[t.c].p.xyz;
		};
		V3 lo = ctr( leg[first] ), hi = lo;
		for ( unsigned i = first + 1; i < end; ++i ) {
			const V3 q = ctr( leg[i] );
			lo = simd_min( lo, q );
			hi = simd_max( hi, q );
		}
		const V3 d = hi - lo;
		int axis = d.y > d.x ? 1 : 0;
		if ( d.z > d[axis] )
			axis = 2;
		const unsigned middle = first + ( end - first ) / 2;
		std::nth_element( leg.begin() + first, leg.begin() + middle, leg.begin() + end,
						  [&]( const Face& a, const Face& b ) {
							  const V3 x = ctr( a ), y = ctr( b );
							  return x[axis] < y[axis] || ( x[axis] == y[axis] && a.first < b.first );
						  } );
		const auto left = split( first, middle, mesh ), right = split( middle, end, mesh );
		tree[k].left = left;
		tree[k].right = right;
		return k;
	}
	void refit() {
		for ( auto n = tree.rbegin(); n != tree.rend(); ++n ) {
			if ( n->left ) {
				n->lo = simd_min( tree[n->left].lo, tree[n->right].lo );
				n->hi = simd_max( tree[n->left].hi, tree[n->right].hi );
			} else {
				n->lo = posed[n->first].lo;
				n->hi = posed[n->first].hi;
				for ( unsigned i = n->first + 1; i < n->end; ++i ) {
					n->lo = simd_min( n->lo, posed[i].lo );
					n->hi = simd_max( n->hi, posed[i].hi );
				}
			}
		}
	}
	void query( unsigned k, const Triangle& target, const auto& hit ) const {
		const auto& n = tree[k];
		if ( !target.overlaps( n.lo, n.hi ) )
			return;
		if ( n.left ) {
			query( n.left, target, hit );
			query( n.right, target, hit );
		} else {
			for ( unsigned i = n.first; i < n.end; ++i ) {
				const auto& t = posed[i];
				if ( t.overlaps( target.lo, target.hi ) && ( t.cuts( target ) || target.cuts( t ) ) )
					hit( leg[i] );
			}
		}
	}

public:
	void capture( const char* path ) {
		if ( !path )
			return;
		if ( !*path || std::filesystem::exists( path ) )
			throw std::runtime_error( "Missing or previously used knee record path" );
		cuts.open( path, std::ios::binary );
		if ( !cuts )
			throw std::runtime_error( "Cannot open knee records" );
		const uint32_t header[3] = { 0x3157434eu, 176u, 0u };
		cuts.write( reinterpret_cast<const char*>( header ), sizeof( header ) );
	}
	void finish() {
		for ( unsigned i = 0; i < sites.size(); ++i )
			std::printf( "WornHistory %u %zu %.8g %.8g\n", i + 2, sites[i].size(), worst[i], swapped[i] );
		if ( !cuts.is_open() )
			return;
		cuts.seekp( 8 );
		cuts.write( reinterpret_cast<const char*>( &records ), sizeof( records ) );
		cuts.close();
		if ( !cuts )
			throw std::runtime_error( "Incomplete knee records" );
		std::printf( "Puncture %u pairs\n", records );
	}
	void bind( const Mesh& mesh ) {
		if ( mesh.indices.empty() || mesh.indices.size() % 3 || !tree.empty() )
			throw std::runtime_error( "Invalid knee witness input" );
		unsigned groups[2][5]{};
		std::vector<Face> items;
		std::vector<bool> seen( mesh.vertices.size() );
		for ( unsigned i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
			const auto& v = mesh.vertices.at( a );
			const unsigned group = worn( v.uv );
			if ( group || worn( mesh.vertices.at( b ).uv ) || worn( mesh.vertices.at( c ).uv ) ) {
				if ( !group || worn( mesh.vertices[b].uv ) != group || worn( mesh.vertices[c].uv ) != group )
					throw std::runtime_error( "Mixed carried or mount corners" );
				items.push_back( { a, b, c, i, group, 0 } );
				for ( unsigned id : { a, b, c } )
					if ( !seen[id] ) {
						sites[group - 2].push_back( id );
						seen[id] = true;
					}
				continue;
			}
			if ( v.uv.w != 5.f && v.uv.w != 6.f && v.uv.w != 7.f )
				continue;
			const auto& w = mesh.vertices.at( b );
			const auto& u = mesh.vertices.at( c );
			if ( w.uv.w != v.uv.w || u.uv.w != v.uv.w )
				throw std::runtime_error( "Mixed shell or leg vertices" );
			if ( v.uv.w == 7.f ) {
				const unsigned cut = v.p.w == 2.f ? 0 : v.p.w == 3.f ? 1 : v.p.w == 4.f ? 2 : 3;
				skirt.push_back( { a, b, c, i, 7, cut } );
				continue;
			}
			const float z = ( v.p.z + w.p.z + u.p.z ) / 3.f;
			const unsigned side = unsigned( v.uv.w ) - 5;
			const unsigned zone = z < 17.f ? 0 : z < 38.f ? 1 : z < 55.f ? 2 : z < 76.f ? 3 : 4;
			leg.push_back( { a, b, c, i, side, zone } );
			++groups[side][zone];
		}
		for ( auto& side : groups )
			for ( unsigned n : side )
				if ( !n )
					throw std::runtime_error( "Missing leg region" );
		if ( skirt.empty() )
			throw std::runtime_error( "No skirt in knee witness" );
		for ( const auto& ids : sites )
			if ( ids.empty() )
				throw std::runtime_error( "Missing carried or mount chart" );
		// Keep the original leg order and the NCW1 stream identical.
		const unsigned legs = unsigned( leg.size() );
		leg.insert( leg.end(), items.begin(), items.end() );
		tree.push_back( { 0, unsigned( leg.size() ) } );
		const unsigned lower = split( 0, legs, mesh );
		const unsigned carried = split( legs, unsigned( leg.size() ), mesh );
		tree[0].left = lower;
		tree[0].right = carried;
		posed.reserve( leg.size() );
		// Send an actual piercing and a disjoint triangle down the same
		// acceleration path, with every leaf loaded, before posing.
		for ( size_t i = 0; i < leg.size(); ++i )
			posed.emplace_back( V3{ 0, 0, 0 }, V3{ 2, 0, 0 }, V3{ 0, 2, 0 } );
		refit();
		unsigned on = 0, off = 0;
		query( 0, Triangle( V3{ .3f, .3f, -1 }, V3{ .3f, .3f, 1 }, V3{ 1.2f, .3f, 1 } ),
			   [&]( const Face& ) { ++on; } );
		query( 0, Triangle( V3{ .3f, .3f, 2 }, V3{ .3f, .3f, 1 }, V3{ 1.2f, .3f, 1 } ),
			   [&]( const Face& ) { ++off; } );
		if ( on != leg.size() || off )
			throw std::runtime_error( "Failed knee witness positive or negative control" );
	}
	void inspect( unsigned tick, const auto* live, bool prior, const Mesh& mesh, const auto& gpu ) {
		const auto point = [&]( unsigned id ) -> V3 { return prior ? live[id].prior.xyz : live[id].pos.xyz; };
		Contact contacts[3];
		for ( unsigned k = 0; k < sites.size(); ++k ) {
			const auto matrix = [&]( bool old ) -> const M4& {
				if ( !k )
					return old ? gpu.neck.prev.carried : gpu.neck.now.carried;
				const auto& v = old ? gpu.view.prev : gpu.view.now;
				return v.bones[k == 1 ? 4 : 7];
			};
			const auto& fit = matrix( prior );
			const auto& wrong = matrix( !prior );
			for ( unsigned id : sites[k] ) {
				const V4 p = simd_make_float4( mesh.vertices[id].p.xyz, 1.f );
				const V3 q = point( id );
				const float error = simd_distance( simd_mul( fit, p ).xyz, q );
				const float stale = simd_distance( simd_mul( wrong, p ).xyz, q );
				if ( !( error < .0002f ) || !std::isfinite( stale ) )
					throw std::runtime_error( "Bad carried or mount history" );
				worst[k] = std::max( worst[k], error );
				swapped[k] = std::max( swapped[k], stale );
			}
		}
		posed.clear();
		for ( const auto& t : leg )
			posed.emplace_back( point( t.a ), point( t.b ), point( t.c ) );
		refit();
		struct Row {
			unsigned zones[5]{}, cuts[4]{}, first = UINT32_MAX, other = UINT32_MAX;
		};
		Row rows[2];
		for ( const auto& f : skirt ) {
			const Triangle shell( point( f.a ), point( f.b ), point( f.c ) );
			query( 0, shell, [&]( const Face& t ) {
				if ( t.body >= 2 ) {
					contacts[t.body - 2].record( mesh, t, f );
					return;
				}
				auto& row = rows[t.body];
				++row.zones[t.zone];
				++row.cuts[f.zone];
				if ( cuts.is_open() ) {
					const uint32_t ids[8] = { tick,	   unsigned( prior ),
											  t.first, f.first,
											  t.body,  t.zone,
											  f.zone,  unsigned( mesh.vertices[f.a].p.w ) };
					std::array<float, 36> values{};
					size_t k = 0;
					for ( unsigned id : { t.a, t.b, t.c, f.a, f.b, f.c } ) {
						const V3 bind = mesh.vertices[id].p.xyz;
						const V3 pos = point( id );
						for ( V3 p : { bind, pos } ) {
							values[k++] = p.x;
							values[k++] = p.y;
							values[k++] = p.z;
						}
					}
					cuts.write( reinterpret_cast<const char*>( ids ), sizeof( ids ) );
					cuts.write( reinterpret_cast<const char*>( values.data() ), sizeof( values ) );
					if ( !cuts || records == UINT32_MAX )
						throw std::runtime_error( "Cannot write knee records" );
					++records;
				}
				if ( row.first == UINT32_MAX ) {
					row.first = t.first;
					row.other = f.first;
				}
			} );
		}
		// Keep the first non-bed pair and both material codes. A rigid
		// contact is evidence for review, not a required clearance gap.
		for ( unsigned i = 0; i < 3; ++i ) {
			const auto& w = contacts[i];
			std::printf( "WornFit %u %u %u %u %u %u %u %u %u %u %u %u %u\n", tick, unsigned( prior ), i + 2,
						 w.wool, w.silk, w.cotton, w.other, w.setting, w.bed, w.item, w.panel, w.trim,
						 w.material );
		}
		for ( unsigned i = 0; i < 2; ++i ) {
			const auto& r = rows[i];
			const auto& c = r.cuts;
			const auto& z = r.zones;
			std::printf( "KneeSeat %u %u %c %u %u %u %u %u %u %u %u %u %u %u\n", tick, unsigned( prior ),
						 i ? 'R' : 'L', z[0], z[1], z[2], z[3], z[4], c[0], c[1], c[2], c[3], r.first,
						 r.other );
		}
	}
};
} // namespace orra::reachChecks
