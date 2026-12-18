#pragma once
#include "Engine/Core/Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::reachChecks {
// Test-only depth witness. The live surface already includes the coarse
// cloth guides, finite panel corrections, trim and actual leg palette.
// Report only what the skirt or the opposite leg can hide. The city,
// hair, shade, effects and temporal compositing are outside this probe.
struct BootScreen {
	static constexpr int W = 3840, H = 2160;
	struct Lens {
		V3 right{}, up{}, forward{}, eye{};
		float focal{};
		V3 project( V3 p ) const {
			const V3 q = p - eye;
			const float depth = simd_dot( q, forward );
			if ( !( depth > 2 && std::isfinite( simd_length_squared( q ) ) ) )
				throw std::runtime_error( "Invalid skirt or boot projection" );
			const float iz = 1.f / depth;
			return { W * .5f + focal * simd_dot( q, right ) * iz, H * .5f - focal * simd_dot( q, up ) * iz,
					 iz };
		}
	} view, prior;
	float level = 0;
	struct Node {
		unsigned source;
		V3 screen;
		float x, z;
	};
	struct Face {
		unsigned a, b, c, part;
	};
	struct Pixel {
		float depth[3]{};
		unsigned char band[2]{};
		// A cross in projection can have entirely positive physical clearance.
		// A shared depth is ambiguous. Never count it as exposed.
		int result( int s ) const {
			const float z = 1.f / depth[s];
			const float rival = depth[1 - s] ? 1.f / depth[1 - s] : 1.e8f;
			const float hem = depth[2] ? 1.f / depth[2] : 1.e8f;
			if ( std::abs( z - std::min( rival, hem ) ) < .001f )
				return 3;
			if ( rival < z )
				return 1;
			return hem < z ? 2 : 0;
		}
	};
	struct Tally {
		unsigned total = 0, count[4]{};
		int x0 = W, y0 = H, x1 = -1, y1 = -1;
		void add( int category, int x, int y ) {
			++total;
			++count[category];
			if ( category )
				return;
			x0 = std::min( x, x0 );
			x1 = std::max( x, x1 );
			y0 = std::min( y, y0 );
			y1 = std::max( y, y1 );
		}
	};
	std::vector<Node> nodes;
	std::vector<Face> faces;
	std::vector<Pixel> pixels;
	int x0, y0, x1, y1, width;
	float heel[2]{}, toe[2]{};
	static void require( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( why );
	}
	// Use the same street boom and viewing axis as the loaded fixture.
	// The test has no target-specific Viewfinder mix or camera jitter.
	void follow( const auto& r, const auto& city, const auto& camera, bool cut = false ) {
		prior = view;
		if ( cut )
			level = r.supportZ();
		else
			level += .19f * ( .5f * ( r.position.z + r.supportZ() ) - level );
		const float cp = cosf( camera.pitch ), sp = sinf( camera.pitch );
		const V3 f{ cp * cosf( camera.yaw ), cp * sinf( camera.yaw ), -sp };
		const V3 goal{ r.position.x, r.position.y, level + 93.f };
		const float dist = 152.f + 305.f * camera.zoom;
		const auto eye = city.camera( goal, goal - f * dist );
		const auto inverse = simd_quaternion( -r.yaw, V3{ 0, 0, 1 } );
		view.eye = simd_act( inverse, eye - r.position );
		view.forward = simd_act( inverse, simd_normalize( goal - eye ) );
		view.right = simd_normalize( simd_cross( V3{ 0, 0, 1 }, view.forward ) );
		view.up = simd_cross( view.forward, view.right );
		view.focal = W * ( 96.f - 60.f * std::clamp( camera.zoom, 0.f, 1.f ) ) / 36.f;
		if ( cut )
			prior = view;
	}
	void bind( const Mesh& mesh ) {
		require( !mesh.indices.empty() && mesh.indices.size() % 3 == 0, "Invalid lower-body mesh" );
		std::vector<unsigned> ids( mesh.vertices.size(), UINT32_MAX );
		float minX[2] = { 1.e5f, 1.e5f }, maxX[2] = { -1.e5f, -1.e5f };
		std::array<unsigned, 3> count{};
		auto index = [&]( unsigned k, int part ) {
			auto& i = ids.at( k );
			if ( i == UINT32_MAX ) {
				const auto& v = mesh.vertices.at( k );
				require( v.uv.w == float( 5 + part ), "Mixed boot or skirt part" );
				i = unsigned( nodes.size() );
				nodes.push_back( { k, {}, v.p.x, v.p.z } );
				if ( part < 2 && v.p.z < 3.f ) {
					minX[part] = std::min( minX[part], v.p.x );
					maxX[part] = std::max( maxX[part], v.p.x );
				}
			}
			return i;
		};
		for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
			const auto& f = mesh.indices;
			const float p = mesh.vertices.at( f[k] ).uv.w;
			if ( p != 5.f && p != 6.f && p != 7.f )
				continue;
			int part = int( p ) - 5;
			faces.push_back(
				{ index( f[k], part ), index( f[k + 1], part ), index( f[k + 2], part ), unsigned( part ) } );
			++count[part];
		}
		require( count[0] && count[1] && count[2], "Missing shoe or garment faces" );
		for ( int s = 0; s < 2; ++s ) {
			require( maxX[s] - minX[s] > 10.f, "Empty sole interval" );
			heel[s] = std::lerp( minX[s], maxX[s], .25f );
			toe[s] = std::lerp( minX[s], maxX[s], .75f );
			std::printf( "BootChart %d triangles %u skirt %u sole %.3f %.3f heel %.3f toe %.3f\n", s, count[s],
						 count[2], minX[s], maxX[s], heel[s], toe[s] );
		}
		controls();
	}
	void draw( const Node& a, const Node& b, const Node& c, unsigned id ) {
		const V3 u = a.screen, v = b.screen, w = c.screen;
		auto lo = simd_min( u, simd_min( v, w ) ), hi = simd_max( u, simd_max( v, w ) );
		const int l = std::max( x0, int( ceilf( lo.x - .5f ) ) ),
				  r = std::min( x1, int( floorf( hi.x - .5f ) ) );
		const int t = std::max( y0, int( ceilf( lo.y - .5f ) ) ),
				  d = std::min( y1, int( floorf( hi.y - .5f ) ) );
		if ( l > r || t > d )
			return;
		const auto p = v - u, q = w - u;
		const float area = p.x * q.y - p.y * q.x;
		if ( std::abs( area ) < 1.e-8f )
			return;
		for ( int y = t; y <= d; ++y )
			for ( int x = l; x <= r; ++x ) {
				const float dx = x + .5f - u.x, dy = y + .5f - u.y;
				const float j = ( dx * q.y - dy * q.x ) / area, k = ( dy * p.x - dx * p.y ) / area,
							i = 1.f - j - k;
				if ( i < 0.f || j < 0.f || k < 0.f )
					continue;
				const V3 weight{ i * u.z, j * v.z, k * w.z };
				const float iz = weight.x + weight.y + weight.z;
				auto& pixel = pixels[size_t( y - y0 ) * width + x - x0];
				if ( iz <= pixel.depth[id] )
					continue;
				pixel.depth[id] = iz;
				if ( id < 2 ) {
					const float bx = simd_dot( weight, V3{ a.x, b.x, c.x } ) / iz,
								bz = simd_dot( weight, V3{ a.z, b.z, c.z } ) / iz;
					pixel.band[id] = bz >= 17.f ? 3 : bx <= heel[id] ? 0 : bx >= toe[id] ? 2 : 1;
				}
			}
	}
	void controls() {
		x0 = y0 = 0;
		x1 = y1 = 1;
		width = 2;
		pixels.assign( 4, {} );
		auto sample = [&]( unsigned id, float depth ) {
			const float z = 1.f / depth;
			draw( { 0, { 0, 0, z }, toe[0] + 1.f, 1.f }, { 0, { 2, 0, z }, toe[0] + 1.f, 1.f },
				  { 0, { 0, 2, z }, toe[0] + 1.f, 1.f }, id );
		};
		sample( 0, 5.f );
		require( pixels[0].band[0] == 2 && pixels[0].result( 0 ) == 0, "Lost open toe" );
		sample( 2, 9.f );
		require( pixels[0].result( 0 ) == 0, "Hidden behind rear fabric" );
		sample( 2, 5.f );
		require( pixels[0].result( 0 ) == 3, "Equal-depth ambiguity ignored" );
		sample( 2, 3.f );
		require( pixels[0].result( 0 ) == 2, "Foreground fabric missed" );
		sample( 1, 2.f );
		require( pixels[0].result( 0 ) == 1, "Nearer leg missed" );
		require( !pixels[3].depth[0], "Off-triangle corner received depth" );
	}
	void observe( unsigned tick, const auto* live, bool past ) {
		const auto& lens = past ? prior : view;
		for ( auto& p : nodes ) {
			p.screen = lens.project( past ? live[p.source].prior.xyz : live[p.source].pos.xyz );
		}
		V3 lo{ W, H, 1 }, hi{};
		for ( const auto& f : faces )
			if ( f.part < 2 ) {
				for ( unsigned i : { f.a, f.b, f.c } ) {
					lo = simd_min( lo, nodes[i].screen );
					hi = simd_max( hi, nodes[i].screen );
				}
			}
		x0 = std::max( 0, int( floorf( lo.x ) ) );
		x1 = std::min( W - 1, int( ceilf( hi.x ) ) );
		y0 = std::max( 0, int( floorf( lo.y ) ) );
		y1 = std::min( H - 1, int( ceilf( hi.y ) ) );
		require( x0 <= x1 && y0 <= y1, "Both lower limbs outside the nominal view" );
		width = x1 - x0 + 1;
		pixels.assign( size_t( width ) * ( y1 - y0 + 1 ), {} );
		for ( const auto& f : faces )
			draw( nodes[f.a], nodes[f.b], nodes[f.c], f.part );
		Tally tally[2][4]{};
		for ( int y = y0; y <= y1; ++y )
			for ( int x = x0; x <= x1; ++x ) {
				const auto& p = pixels[size_t( y - y0 ) * width + x - x0];
				for ( int s = 0; s < 2; ++s )
					if ( p.depth[s] )
						tally[s][p.band[s]].add( p.result( s ), x, y );
			}
		for ( int s = 0; s < 2; ++s )
			for ( int j = 0; j < 4; ++j ) {
				const auto& a = tally[s][j];
				const char* names[] = { "Heel", "Mid", "Toe", "High" };
				std::printf( "BootScreen %u %u %c %s %u %u %u %u %u %d %d %d %d\n", tick, unsigned( past ),
							 s ? 'R' : 'L', names[j], a.total, a.count[0], a.count[1], a.count[2], a.count[3],
							 a.count[0] ? a.x0 : -1, a.count[0] ? a.y0 : -1, a.x1, a.y1 );
			}
	}
};
} // namespace orra::reachChecks
