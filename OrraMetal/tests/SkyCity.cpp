#include "Game/Lighting/Sky/Access.h"
#include "Game/Lighting/Bake/Bounce.hpp"
#include "Game/Lighting/Sky/Visibility.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
namespace sk = orra::daylight;
using Clock = std::chrono::steady_clock;
using bake::transfer::Geometry;
double cost( Clock::time_point a ) {
	return std::chrono::duration<double, std::micro>( Clock::now() - a ).count();
}

// This oracle uses the gas solver's finite-plane traversal. Continuous
// rectangle tests independent of both paths live in SkyOracle.
void compareCity( const Geometry& g, const sk::Volume& sky ) {
	using namespace bake::transfer;
	constexpr int n = 768;
	std::array<V3, n> direction{};
	for ( int i = 0; i < n; ++i ) {
		const double z = ( i + .5 ) / n, r = std::sqrt( 1. - z * z ), a = i * 2.39996322972865332;
		direction[i] = { float( std::cos( a ) * r ), float( std::sin( a ) * r ), float( z ) };
	}
	double total = 0., peak = 0., leak = 0., bright = 0., gross = 0., side = 0., unlit = 0.;
	int observations = 0, black = 0;
	for ( int x = 23; x < 42; x += 3 )
		for ( int y = 23; y < 42; y += 3 )
			for ( int z : { 6, 9, 10, 12, 16 } ) {
				const auto key = address( x, y, z );
				const V3 p = probe( key );
				double upward = 0., mean = 0., wall = 0., sumX = 0.;
				for ( const auto& w : direction ) {
					const auto hit = g.trace<false>( Immediate{ nullptr }, p, w, 1.e6f, V4{} );
					sumX += std::max( w.x, 0.f );
					if ( hit.distance > 0.f || hit.panel )
						continue;
					mean += 1. / n;
					upward += 2. * w.z / n;
					wall += std::max( w.x, 0.f );
				}
				++observations;
				auto texel = sky.at( key );
				double z0 = texel[2] / 255., m = texel[3] / 255.;
				V4 packed{ float( texel[0] ), float( texel[1] ), float( texel[2] ), float( texel[3] ) };
				double lateral = sk::access( packed / 255.f, V3{ 1, 0, 0 } );
				const double error = std::abs( z0 - upward );
				total += error;
				peak = std::max( peak, error );
				gross += std::abs( m - mean );
				side += std::abs( lateral - wall / sumX );
				bright += z0;
				if ( mean <= 0. ) {
					++black;
					leak = std::max( z0, leak );
					unlit += z0;
				}
			}
	std::fprintf( stderr,
				  "City oracle %d samples, upward mean %.6f MAE %.6f maximum %.6f, side %.6f access %.6f "
				  "enclosed %d mean leak %.6f peak %.6f\n",
				  observations, bright / observations, total / observations, peak, side / observations,
				  gross / observations, black, unlit / std::max( 1, black ), leak );
}
void compareGas( const bake::Prepared& gas, const bake::Prepared& sky ) {
	using namespace bake;
	const V3 fraction{ .43f, .6f, .245f };
	int lit = 0, changed = 0;
	for ( int z = 0; z < Height - 1; ++z )
		for ( int y = 0; y < Width - 1; ++y )
			for ( int x = 0; x < Width - 1; ++x ) {
				bool emits = false;
				for ( unsigned j = 0; j < 8; ++j ) {
					const auto corner = lookup::donor( j );
					auto key =
						transfer::address( x + int( corner.x ), y + int( corner.y ), z + int( corner.z ) );
					emits |= std::bit_cast<uint64_t>( gas.field[key] ) != 0;
				}
				if ( !emits )
					continue;
				lit++;
				auto taps = [&]( const Prepared& light ) {
					auto mask = light.visibility.data();
					auto id = lookup::code( mask, x, y, z );
					auto p =
						lookup::evaluate( mask, id, transfer::probe( transfer::address( x, y, z ) ), fraction );
					return p;
				};
				const auto old = taps( gas ), current = taps( sky );
				bool equal = old.n == current.n;
				if ( equal )
					for ( unsigned j = 0; j < old.n; ++j )
						equal &= simd_all( old.tap[j] == current.tap[j] );
				changed += !equal;
			}
	std::fprintf( stderr, "Lit gas receiver taps, %d of %d changed\n", changed, lit );
	assert( !changed );
}

void check() {
	City city;
	bake::Cache hybrid, dynamic;
	sk::Volume previous;
	for ( V3 origin : { V3{}, V3{ 2500, 0, 0 }, V3{ 5000, 0, 0 }, V3{ -750000, 550000, 0 } } ) {
		double rich = 0., structure = 0.;
		size_t triangles = 0;
		city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) {
			auto begin = Clock::now();
			dynamic.captureGeometry( p, mesh );
			structure += cost( begin );
			begin = Clock::now();
			hybrid.capture( p, mesh );
			rich += cost( begin );
			if ( p.lod < 2 )
				triangles += mesh.indices.size() / 3;
		} );
		for ( size_t i = 0; i < City::capacity; i++ )
			if ( !city.resident( i ) ) {
				hybrid.release( i );
				dynamic.release( i );
			}
		sk::Volume sky, same;
		std::vector<uint32_t> walls;
		auto start = Clock::now();
		double capture = 0., transfer = 0., metadata = 0.;
		dynamic.withGeometry( city, origin, [&]( const Geometry& g ) {
			capture = cost( start );

			auto begin = Clock::now();
			sky = sk::solve( g );
			transfer = cost( begin );
			begin = Clock::now();
			walls = bake::transfer::Visibility( g ).buildAll();
			metadata = cost( begin );
		} );
		double noGas = cost( start );

		double parallel[2]{};
		for ( auto& us : parallel ) {
			auto begin = Clock::now();
			sk::Prepared batch;
			dynamic.withGeometry( city, origin, [&]( const Geometry& g ) { batch = sk::prepare( g ); } );
			us = cost( begin );
			assert( batch.field == sky && batch.visibility == walls );
		}
		auto serialStart = Clock::now();
		sk::Prepared reference;
		dynamic.withGeometry( city, origin, [&]( const Geometry& g ) {
			reference.field = sk::solve( g );
			reference.visibility = bake::transfer::Visibility( g ).buildAll();
		} );
		const double serial = cost( serialStart );
		assert( reference.field == sky && reference.visibility == walls );
		std::fprintf( stderr, "Sky dynamic serial %.1f, joined %.1f %.1f, serial %.1f us\n", noGas, parallel[0],
					  parallel[1], serial );
		bool rejected = false;
		try {
			dynamic.prepareLight( city, origin );
		} catch ( const std::logic_error& ) {
			rejected = true;
		}
		assert( rejected );
		const auto gasOnly = hybrid.prepareLight( city, origin );
		start = Clock::now();
		const auto gas = hybrid.prepareLight(
			city, origin, nullptr, [&]( const Geometry& g ) { same = sk::solve( g ); },
			bake::transfer::Coverage::All );
		double combined = cost( start );
		assert(
			gasOnly.field.size() == gas.field.size() &&
			!std::memcmp( gasOnly.field.data(), gas.field.data(), gas.field.size() * sizeof( bake::Texel ) ) );
		assert( sky == same && gas.visibility == walls &&
				walls.size() * sizeof( uint32_t ) <= bake::transfer::Visibility::maxBytes );
		unsigned blocked = 0, open = 0;
		double average = 0.;
		for ( auto texel : sky ) {
			blocked += texel == sk::closed;
			open += texel == sk::open;
			average += texel[3] / 255.;
		}
		std::fprintf(
			stderr,
			"Sky activation %.0f: %zu tri, capture %.1f / %.1f us, collect %.1f sky %.1f metadata %.1f. "
			"Dynamic %.1f, hybrid %.1f us. Storage %zu / %zu plus mask %zu vs %zu, open %u shut %u mean %.4f\n",
			origin.x, triangles, structure, rich, capture, transfer, metadata, noGas, combined,
			dynamic.faceBytes(), hybrid.faceBytes(), walls.size() * sizeof( uint32_t ),
			gasOnly.visibility.size() * sizeof( uint32_t ), open, blocked, average / sky.size() );
		if ( !previous.empty() && origin.x > 0 ) {

			int different = 0, n = 0;
			double high = 0;
			for ( int z = 0; z < 20; ++z )
				for ( int y = 22; y < 42; ++y )
					for ( int x = 20; x < 24; ++x ) {
						auto l = previous[bake::transfer::address( x + 20, y, z )],
							 r = sky[bake::transfer::address( x, y, z )];
						++n;
						different += l != r;
						for ( int k = 0; k < 4; k++ )
							high = std::max( high, std::abs( l[k] - r[k] ) / 255. );
					}
			std::fprintf( stderr, "Overlap %d of %d differ, max %.8g\n", different, n, high );
		}
		compareGas( gasOnly, gas );
		dynamic.withGeometry( city, origin, [&]( const Geometry& g ) { compareCity( g, sky ); } );

		if ( previous.empty() ) {
			assert(
				std::any_of( sky.begin(), sky.end(), []( const auto& t ) { return t[3] > 0 && t[3] < 255; } ) );
			// Turn off all bulbs without changing geometry. Independent
			// apertures may remain lit, but sky transport must stay fixed.
			const auto save = city.lights;
			for ( auto& lamp : city.lights )
				lamp.w = 0.f;
			const auto dark = hybrid.prepareLight(
				city, origin, nullptr, [&]( const Geometry& g ) { assert( sky == sk::solve( g ) ); },
				bake::transfer::Coverage::All );
			assert( dark.visibility == walls );
			city.lights = save;
		}
		previous = std::move( sky );
	}
}
} // namespace
int main() {
	check();
}
