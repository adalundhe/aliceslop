#include "Game/Characters/Nell/Nell.hpp"
#include "OrraTearFilm.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <stdexcept>
#include <set>

namespace orra {
namespace {
using namespace std;
constexpr int ring = 6, stations = 41;
void require( bool valid ) {
	if ( !valid )
		throw runtime_error( "Listening: invalid eye or disconnected lid margin" );
}

// Evaluate the same bounded cubic as Glass.offset on the original NP01
// sites. A mean of six cubics differs from a cubic of the six means.
V3 posed( const Nell& nell, const Vertex& v, float key ) {
	if ( v.uv.z < 0 )
		return v.p.xyz;
	return v.p.xyz +
		   quietDelta( key, [&]( int i ) { return nell.samples[i * nell.stride + unsigned( v.uv.z )]; } );
}

struct Margins {
	LipContact::Fit lips;
	const Vertex* pupil[2]{};
	const Vertex* back[2]{};
	const Vertex* top[2]{};
	array<vector<const Vertex*>, 4> curve;
	vector<Lash> lashes;
};
Margins bindMargins( const Nell& nell ) {
	const auto& mesh = nell.mesh;
	require( mesh.indices.size() % 3 == 0 && nell.stride && nell.samples.size() == 192ull * nell.stride );
	Margins result;
	float best[2] = { 9, 9 };
	// Only this topology pass welds duplicate shading vertices. Never
	// estimate attachment by proximity between eye, brow and lid.
	map<array<float, 3>, size_t> weld;
	vector<size_t> parent;
	vector<const Vertex*> refs;
	auto root = [&]( size_t i ) {
		while ( parent[i] != i ) {
			parent[i] = parent[parent[i]];
			i = parent[i];
		}
		return i;
	};
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		if ( a.p.w == 13 || a.p.w == 11 ) {
			for ( int k = 0; k < 3; ++k )
				result.lips.offer( mesh.vertices.at( mesh.indices[i + k] ) );
			continue;
		}
		if ( a.p.w != 14 && a.p.w != 12 )
			continue;
		size_t anchor = 0;
		for ( int k = 0; k < 3; k++ ) {
			const auto& v = mesh.vertices.at( mesh.indices[i + k] );
			require( v.p.w == a.p.w && ( v.uv.z == -1 || ( v.uv.z >= 0 && v.uv.z < nell.stride &&
														   truncf( v.uv.z ) == v.uv.z ) ) );
			if ( a.p.w == 12 ) {
				int side = v.p.y < 0;
				if ( !result.back[side] || v.p.x < result.back[side]->p.x )
					result.back[side] = &v;
				if ( !result.top[side] || v.p.z > result.top[side]->p.z )
					result.top[side] = &v;
				if ( v.p.x <= 7 )
					continue;
				V2 target = side ? V2{ 901.894f, 375.427f } : V2{ 373.201f, 375.410f };
				float error = simd_length_squared( v.uv.xy * 1254.f - target );
				if ( error < best[side] ) {
					result.pupil[side] = &v;
					best[side] = error;
				}
				continue;
			}
			auto [it, added] = weld.try_emplace( { v.p.x, v.p.y, v.p.z }, refs.size() );
			if ( added ) {
				refs.push_back( &v );
				parent.push_back( parent.size() );
			}
			if ( !k )
				anchor = root( it->second );
			else
				parent[root( it->second )] = anchor;
		}
	}
	require( result.pupil[0] && result.pupil[1] );
	vector<unsigned> counts( refs.size() );
	for ( size_t i = 0; i < refs.size(); ++i )
		++counts[root( i )];
	for ( size_t j = 0; j < counts.size(); ++j ) {
		if ( counts[j] != stations * ring && counts[j] != 20 )
			continue;
		vector<const Vertex*> group;
		for ( size_t i = 0; i < refs.size(); ++i )
			if ( root( i ) == j )
				group.push_back( refs[i] );
		if ( group.size() == 20 ) {
			// As in nell_blink.fibres, weld the shading splits only for
			// binding. The five cross-sections advance along head X.
			sort( group.begin(), group.end(), []( const auto* a, const auto* b ) { return a->p.x < b->p.x; } );
			auto& lash = result.lashes.emplace_back();
			lash.pigment = group.front()->c;
			V3 last{};
			for ( int r = 0; r < 5; ++r ) {
				V3 centre{};
				for ( int k = 0; k < 4; ++k ) {
					auto* site = group[r * 4 + k];
					require( site->p.x > 7 && abs( site->p.z - 154.85f ) < 1.7f );
					lash.row[r][k] = unsigned( site - mesh.vertices.data() );
					centre += .25f * site->p.xyz;
				}
				require( r == 0 || simd_distance( centre, last ) > .008f );
				for ( auto id : lash.row[r] ) {
					const float radius = simd_distance( centre, mesh.vertices[id].p.xyz );
					require( radius > .00075f && radius < .0092f );
				}
				last = centre;
			}
			continue;
		}
		stable_sort( group.begin(), group.end(),
					 []( const auto* a, const auto* b ) { return abs( a->p.y ) < abs( b->p.y ); } );
		auto mid = group[group.size() / 2]->p;
		unsigned rim = 2 * ( mid.y < 0 ) + ( mid.z > 154.85f );
		require( result.curve[rim].empty() && mid.x > 7 && abs( group.front()->p.y ) < 2 &&
				 abs( group.back()->p.y ) > 4 );
		for ( auto* site : group )
			require( site->p.y * mid.y > 0 && abs( site->p.z - 154.85f ) < .9f );
		result.curve[rim] = std::move( group );
	}
	if ( result.lashes.size() != 162 )
		throw runtime_error( "Listening requires 162 intact lash fibres" );
	for ( const auto& line : result.curve )
		require( line.size() == stations * ring );
	return result;
}

// The exported Upper/Lower sculpt contains both translation and turn.
// Its mean at the root section is pure translation (nell_blink.fields).
// Resolve the remaining rotational lever once, at import. A tarsal slide
// can now carry the follicle without swinging the shaft as far as a
// protective closure. No dependence on screen coordinates or exposure.
void bindLashTurn( Nell& nell ) {
	using namespace std;
	require( nell.faceMap.size() == nell.mesh.vertices.size() );
	auto& fields = nell.fields;
	using Key = array<float, 3>;
	auto key = []( const Vertex& v ) { return Key{ v.p.x, v.p.y, v.p.z }; };
	auto delta = [&]( unsigned range, int layer ) {
		for ( unsigned j = 0; j < faceCount( range ); ++j ) {
			auto d = fields.at( faceStart( range ) + j );
			if ( d.layer == layer )
				return d;
		}
		return FaceDelta{};
	};
	// Duplicate normal splits can share the same sparse range. Each
	// gets the same signed translation, in native 1/10000 cm units.
	struct Origin {
		int layer, drive;
		short x, z;
	};
	map<Key, Origin> origin;
	int count[4]{};
	for ( const auto& lash : nell.lashes ) {
		auto p = nell.mesh.vertices.at( lash.row[0][0] ).p;
		auto tip = nell.mesh.vertices.at( lash.row[4][0] ).p;
		const int side = p.y < 0, lower = tip.z < p.z;
		const int layer = ( side ? 15 : 19 ) + lower, drive = 2 * side + lower;
		++count[drive];
		int x = 0, z = 0;
		for ( auto id : lash.row[0] ) {
			auto d = delta( nell.faceMap[id], layer );
			require( d.y == 0 );
			x += d.x;
			z += d.z;
		}
		Origin root{ layer, drive, short( lround( .25 * x ) ), short( lround( .25 * z ) ) };
		for ( const auto& row : lash.row )
			for ( auto id : row )
				origin.emplace( key( nell.mesh.vertices.at( id ) ), root );
	}
	require( count[0] == 54 && count[1] == 27 && count[2] == 54 && count[3] == 27 );
	map<unsigned, unsigned> resolved;
	for ( size_t i = 0; i < nell.mesh.vertices.size(); ++i ) {
		const auto& v = nell.mesh.vertices[i];
		if ( v.p.w != 14 || v.c.w != -2 )
			continue;
		const auto o = origin.at( key( v ) );
		auto& range = nell.faceMap[i];
		auto found = resolved.find( range );
		if ( found != resolved.end() ) {
			range = found->second;
			continue;
		}
		auto lever = delta( range, o.layer );
		require( lever.layer == o.layer && lever.y == 0 );
		lever.x -= o.x;
		lever.z -= o.z;
		lever.layer = short( 56 + o.drive );
		const auto start = unsigned( fields.size() ), n = faceCount( range );
		require( n < 31 && start < 0x400000u );
		for ( unsigned j = 0; j < n; ++j ) {
			auto d = fields.at( faceStart( range ) + j );
			require( d.layer < 56 );
			fields.push_back( d );
		}
		fields.push_back( lever );
		const unsigned next = ( range & 0xf8000000u ) | ( start << 5 ) | ( n + 1 );
		resolved.emplace( range, next );
		range = next;
	}
}

// Use the same three widely separated sites in both spaces. The fit
// cancels translation (the globes also retract during a blink).
simd_float3x3 basis( V3 pupil, V3 back, V3 top ) {
	V3 x = simd_normalize( pupil - back );
	V3 y = simd_normalize( simd_cross( top - back, x ) );
	require( simd_distance( pupil, back ) > 2.f && simd_length( simd_cross( top - back, x ) ) > 1.f );
	return simd_matrix( x, y, simd_cross( x, y ) );
}

float height( const V4* line, float lateral ) {
	int i = 1;
	while ( i < stations - 1 && lateral > line[i].y )
		++i;
	auto a = line[i - 1], b = line[i];
	return a.z + ( b.z - a.z ) * clamp( ( lateral - a.y ) / ( b.y - a.y ), 0.f, 1.f );
}
} // namespace

// The recorded Listening head repeats at eight seconds. Sample it once
// at all simulation ticks, including those skipped during presentation.
// A camera cut never dries the eye. Prime the periodic optical response.
std::vector<LidFrame> Nell::prepareEyes( EyeStudy* study ) {
	auto attachments = bindMargins( *this );
	if ( study ) {
		study->rim.clear();
		study->controls.clear();
		study->rim.reserve( 984 );
		require( faceMap.size() == mesh.vertices.size() && !fields.empty() );
		study->lips.bind( attachments.lips, *this, ListeningTicks,
						  [&]( const Vertex& v, unsigned t ) { return posed( *this, v, listeningKey( t ) ); } );
		for ( const auto& curve : attachments.curve )
			for ( const auto* v : curve ) {
				auto& sample = study->rim.emplace_back();
				sample.bind = v->p.xyz;
				if ( v->uv.z >= 0 )
					for ( int t = 0; t < 192; ++t )
						sample.take[t] = samples.at( t * stride + unsigned( v->uv.z ) );
				auto range = faceMap.at( size_t( v - mesh.vertices.data() ) );
				sample.range = ( range & 0xf800001fu ) | ( unsigned( study->controls.size() ) << 5 );
				for ( unsigned j = 0; j < faceCount( range ); ++j )
					study->controls.push_back( fields.at( faceStart( range ) + j ) );
			}
	}

	std::vector<LidFrame> frames( ListeningTicks );
	for ( unsigned i = 0; i < ListeningTicks; ++i ) {
		auto& frame = frames[i];
		float key = listeningKey( i );
		for ( int j = 0; j < 4; j++ ) {
			auto& line = frame.line[j];
			for ( int s = 0; s < stations; s++ ) {
				V3 centre = {};
				float top = 0;
				for ( int k = 0; k < ring; k++ ) {
					auto site = posed( *this, *attachments.curve[j][ring * s + k], key );
					centre += site;
					top = std::max( top, float( site.z ) );
				}
				centre /= float( ring );
				centre.y = std::max( std::abs( centre.y ), s ? line[s - 1].y + .0001f : 0.f );
				line[s] = simd_make_float4( centre, top - centre.z );
			}
		}
		for ( int side = 0; side < 2; side++ ) {
			auto p = posed( *this, *attachments.pupil[side], key );
			const auto& front = *attachments.pupil[side];
			const auto& back = *attachments.back[side];
			const auto& top = *attachments.top[side];
			auto bind = basis( front.p.xyz, back.p.xyz, top.p.xyz );
			auto live = basis( p, posed( *this, back, key ), posed( *this, top, key ) );
			auto delta = simd_mul( live, simd_transpose( bind ) );
			for ( int j = 0; j < 3; j++ )
				frame.rotation[side][j] = simd_make_float4( delta.columns[j], 0.f );
			// Cast pivot from Art/export_yard_performance.py, after head drop.
			float sign = side ? 1.f : -1.f;
			V3 pivot = { 6.15764f, -sign * 3.04519f, 154.921f + sign * .015f };
			frame.axis[side] =
				simd_make_float4( simd_mul( delta, simd_normalize( front.p.xyz - pivot ) ), 0.f );
			float w = std::abs( p.y );
			const auto* pair = frame.line + side * 2;
			frame.film[side].z = 10.f * ( height( pair[1], w ) - height( pair[0], w ) );
		}
	}
	Orra::FTearFilm film[2];
	for ( unsigned i = 0; i < 2 * ListeningTicks; i++ ) {
		for ( int side = 0; side < 2; ++side ) {
			auto& value = frames[i % ListeningTicks].film[side];
			auto& f = film[side];
			f.Step( i / 120., value.z, i == 0 );
			value.x = float( f.Fresh );
			value.y = float( f.RiseMm );
		}
	}
	// In this slot alpha has no paint binding. Label every split of
	// both margins and the shafts, leaving the brow pigment untouched.
	map<array<float, 3>, int> labels;
	for ( int j = 0; j < 4; ++j )
		for ( auto* v : attachments.curve[j] )
			labels[{ v->p.x, v->p.y, v->p.z }] = j & 1 ? -1 : 1;
	lashes = std::move( attachments.lashes );
	for ( const Lash& lash : lashes )
		for ( const auto& row : lash.row )
			for ( auto k : row ) {
				auto p = mesh.vertices[k].p;
				labels[{ p.x, p.y, p.z }] = -2;
			}
	require( labels.size() == 4 * ring * stations + 20 * lashes.size() );
	for ( auto& v : mesh.vertices ) {
		if ( v.p.w != 14 )
			continue;
		auto it = labels.find( { v.p.x, v.p.y, v.p.z } );
		if ( it == labels.end() )
			continue;
		if ( it->second == 1 )
			v.p.w = 15;
		else
			v.c.w = float( it->second );
	}
	bindLashTurn( *this );
	return frames;
}
} // namespace orra
