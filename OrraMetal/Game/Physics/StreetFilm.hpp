#pragma once
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/LiquidFlux.hpp"
#include "Game/Physics/WaterStress.hpp"
#include "Game/Physics/StreetFilm.h"
#include "Game/Physics/PavementTile.hpp"
#include "Game/Physics/PavementStorm.hpp"
#include "Game/Physics/PavementTransport.hpp"
#include "Game/Physics/StreetReservoir.hpp"
#include "Game/Physics/StreetDrain.hpp"
#include "Game/City/StreetBed.h"
#include "Game/City/StaticTile.hpp"
#include "Resources/Generated/FluidResponse.hpp"
#include "Resources/Generated/StreetFlow.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>
#include <type_traits>

namespace orra::physics {
namespace street_film {
using Data = resources::StreetFlow::Data;
using Profile = Resource<Data>;
inline constexpr float density = surface_flux::density;
inline constexpr float viscosity = resources::FluidResponse::QuayWater.data.viscosityPaS / density;
inline constexpr float dx = .01f * spacingCm();
inline constexpr double area = double( dx ) * dx;

// An implicit solve for the stronger of thin-film shear (linear in q)
// and Manning resistance (quadratic in q). At equilibrium a shallow
// uniform film recovers the viscous plane solution. q is m²/s per face.
inline float resist( float q, float h, float gravityN2, float dt, float viscosity = street_film::viscosity ) {
	if ( !( h > 0 ) )
		return 0;
	const float h2 = h * h;
	const float viscous = q * ( h2 / ( h2 + 3.f * viscosity * dt ) );
	// Test the Manning term at the viscous root. The cube root of
	// depth is only needed when roughness actually controls the result.
	const float x = gravityN2 * std::abs( viscous ) / ( 3.f * viscosity );
	if ( x * x * x <= h )
		return viscous;
	return 2.f * q /
		   ( 1.f + std::sqrt( 1.f + 4.f * dt * gravityN2 * std::abs( q ) / ( h2 * std::cbrt( h ) ) ) );
}
struct Rate {
	double rainMps{}, dryMps{}, stillDryMps{};
	V2 stress{}, lateral{};
	float gravity{};
	Rate& operator+=( const Rate& x ) {
		rainMps += x.rainMps;
		dryMps += x.dryMps;
		stillDryMps += x.stillDryMps;
		stress += x.stress;
		lateral += x.lateral;
		gravity += x.gravity;
		return *this;
	}
	bool operator==( const Rate& x ) const {
		return rainMps == x.rainMps && dryMps == x.dryMps && stillDryMps == x.stillDryMps &&
			   simd_all( stress == x.stress ) && simd_all( lateral == x.lateral ) && gravity == x.gravity;
	}
};
inline Rate weatherRate( const weather::Exposure& air, V3 gravity, const Data& d,
						 std::optional<surface_flux::Rain> measured = {} ) {
	if ( !air.valid() )
		throw std::invalid_argument( "Invalid street forcing" );
	const auto water =
		surface_flux::supply( measured && air.sheltered ? 0.f : air.rain, air.airC, air.relativeHumidity,
							  air.windMps, gravity, d.dryingScale, measured );
	Rate r;
	r.gravity = water.gravity;
	r.lateral = gravity.xy;
	r.rainMps = water.rainMps;
	r.dryMps = water.dryMps;
	r.stillDryMps = water.stillDryMps;
	const float ratio = resources::FluidResponse::QuayWater.data.frictionVelocityRatio;
	r.stress =
		water::shearM2s2( air.windMps.xy, ratio, airDensityKgM3( air.airC, air.relativeHumidity ), density );
	return r;
}
// Contact owner supplies the residual tangential velocity *after*
// Coulomb constraints and the corresponding directional inverse mass.
// Zero inverse mass denotes prescribed motion. No extra normal force.
struct Shear {
	V3 localCm{}, postContactMps{};
	float footprintM2{}, normalNs{}, inverseKg{}, seconds{ SimulationTick };
};
struct Receipt {
	V3 bodyNs{}, filmNs{};
	float pressurePa{}, coupledKg{};
	double lossJ{};
};
struct Column {
	bool valid{};
	double depthM{};
	V2 velocityMps{};
	double densityKgM3 = street_film::density,
		   viscosityPaS = resources::FluidResponse::QuayWater.data.viscosityPaS,
		   tensionNm = resources::FluidResponse::QuayWater.data.tensionNm;
	double availableM3{};
	float levelCm{};
};
inline double squeezeRoot( double pressurePa, double spanS, double depthM, double areaM2, double loadFraction,
						   double mu = resources::FluidResponse::QuayWater.data.viscosityPaS ) {
	const double x =
		4. * std::numbers::pi * loadFraction * pressurePa * spanS * depthM * depthM / ( 3. * mu * areaM2 );
	return std::sqrt( 1. + x );
}
// One loaded patch. The receiver owns all liquid after any accepted
// airborne issue. Both positions are in the signed local street frame.
struct Squeeze {
	V3 cellCm{}, centreCm{};
	double footprintM2{}, mobileM3{}, availableJ{};
	float gravity{}, seconds{};
};
struct Redistribution {
	// retainedM3 is the part of routedM3 pinned in recipient depressions.
	// Momentum carried by that fraction stops at the receiving support.
	double routedM3{}, retainedM3{}, workJ{}, lossJ{};
	V2 supportNs{};
	double pendingJ{};
};

struct Balance {
	// Volumes in cubic metres. Sheltered cells can receive a delivered
	// drip or a wetting front without also receiving direct weather.
	double initialM3{}, dripM3{}, incidentM3{}, infiltratedM3{}, evaporatedM3{};
	double drainedM3{}, overflowM3{}, departedM3{}, ejectedM3{};
	double storedM3{}, mobileM3{}, exposedM2{}, changeM3{};
	// Diagnostic partition, already included in storage.
	// Pore water remains on the site. Only percolation crosses the bottom.
	double poreM3{};
	double surfaceCoatM3() const { return storedM3 - mobileM3 - poreM3; }

	double errorM3() const {
		return initialM3 + dripM3 + incidentM3 + changeM3 -
			   ( infiltratedM3 + evaporatedM3 + drainedM3 + overflowM3 + departedM3 + ejectedM3 + storedM3 );
	}
};
// Phase boundaries run on the joining thread. Dispatchers without
// an observer incur no clock read, allocation or shared state.
enum class JoinPhase : unsigned { Begin, Setup, Pressure, Flux, Carriers, Exchange, Merge };
template <class Batch> inline void checkpoint( const Batch& batch, JoinPhase step ) {
	if constexpr ( requires { batch.filmPhase( step ); } )
		batch.filmPhase( step );
}
} // namespace street_film

class StreetFilm {
	static constexpr int side = street_film::width(), count = side * side;
	static constexpr float pitch = street_film::spacingCm(), dx = street_film::dx;
	static constexpr double area = street_film::area;
	static constexpr int divisions = 2, band = 4, groups = side / band;
	static constexpr uint64_t fullRow = ( 1ull << groups ) - 1;
	static_assert( groups < 64 && groups * band == side && divisions * pitch == StaticTile::centimetres );
	using Mask = std::array<uint64_t, groups>;
	using Data = street_film::Data;
	using Profile = street_film::Profile;
	using Rate = street_film::Rate;
	using Balance = street_film::Balance;
	enum Tag : unsigned { Road = 1, Obstruction = 2, WallX = 4, WallY = 8, Valid = 16 };
	struct Cell {
		double totalM{};
		V2 discharge{}; // east and north face discharge m²/s
		V2 pendingNs{}; // resolved immediately, delivered once at next hydraulic join
		float bedM{}, holdM{}, infiltrationMps{}, roughness2{};
		float perimeterM{}, openingM2{};
		float poreMm{};
		// Integer opening counts on the same horizontal quadrature that
		// receives the rain. The default flat survey retains its four samples.
		uint8_t flags{}, skySamples{}, skySites{ 4 };
		uint16_t intake{};
		float open() const { return float( skySamples ) / skySites; }
		bool valid() const { return ( flags & Valid ) != 0; }
		float mobile() const { return float( std::max( 0., totalM - holdM ) ); }
	};
	struct alignas( 128 ) Band {
		uint64_t wet{}, moving{}, flow{}, hash{};
		double rain{}, infiltrated{}, evaporated{}, drain{}, overflow{};
		street_film::Accounts accounts{};
		double changeM3{};
		uint64_t thermalHash{}, changed{};
		// A volume sink at the end of the solve can create a gradient
		// across a previously level face, even when this owner dries.
		uint64_t depleted{};
	};
	// Inputs to the surface solve are frozen after the pressure and
	// bulk inventory steps. Only a resolved surface writes percolation.
	struct Exchange {
		double depthM{}, receivedM{}, evaporationMps{}, passedM{};
		bool moving{}, drying{}, active{};
	};
	struct State {
		std::vector<Exchange> exchanges;
		std::vector<Cell> cell;
		std::vector<V2> proposed;
		std::vector<V4> output;
		std::vector<pavement::Tile> tiles;
		wetting::Fluid reference{}, solvent{};
		Mask sky{}, wet{}, moving{}, subscriptions{};
		street_film::Bank bank{};
		drainage::Map ducts{};
		// Only cells with actual intake openings need bypass accounting.
		// Entry zero represents the unaffected majority. The index lives
		// in the existing tail padding of the column.
		std::vector<drainage::Volume> intercepted{ {} };
		using ApertureDraw = std::array<double, street_film::maximumSide() * street_film::maximumSide()>;
		std::vector<ApertureDraw> bypass;
		std::vector<uint64_t> skyAtlas;
		int pavingOrder{};
		pavement::storm::Clock clock{};
		pavement::storm::Account before{};
		// A conservative cache, derived from the columns and their face flux.
		// Never a source of events. An occupied band may still be asleep.
		Mask flow{};
		uint64_t sceneHash{}, cellHash{}, revision{};
		Balance ledger{};
		Rate rate{}, pending{};
		// Physical normal acceleration of the interval that launched
		// the current surface. An observer never samples a later load.
		float launchedMps2 = float( wetting::gravity );
		pavement::Catchment now{}, skyfall{};
		pavement::Transport left;
		uint64_t interval{};
		V3 originCm{};
		unsigned elapsed{};
		drainage::Destination scheduled{};
		bool attached{}, exposed{}, active{}, occupied{}, impulses{}, forcingChanged{};
	};
	Instance<Data, State> field;
	const Data& data() const { return field.base->data; }
	State& state() { return field.state; }
	const State& state() const { return field.state; }
	static constexpr int index( int x, int y ) { return x + y * side; }
	static void mark( Mask& rows, int i ) { rows[( i / side ) / band] |= 1ull << ( ( i % side ) / band ); }
	static uint64_t fold( uint64_t hash, uint64_t n ) { return ( hash ^ n ) * 1099511628211ull; }
	static uint64_t cellHash( int i, const Cell& c ) {
		if ( c.totalM == 0 && simd_all( c.discharge == V2{} ) && simd_all( c.pendingNs == V2{} ) )
			return 0;
		const auto v = std::bit_cast<uint64_t>( c.discharge );
		const auto h =
			fold( fold( std::bit_cast<uint64_t>( c.totalM ), v ), std::bit_cast<uint64_t>( c.pendingNs ) );
		return std::rotl( fold( h, unsigned( i ) ), i );
	}
	static uint64_t shapeHash( uint64_t h, const Cell& c ) {
		h = fold( h, c.flags );
		for ( float f :
			  { c.bedM, c.holdM, c.roughness2, c.infiltrationMps, c.open(), c.perimeterM, c.openingM2 } )
			h = fold( h, std::bit_cast<uint32_t>( f ) );
		return h;
	}
	static int locate( V3 local ) {
		constexpr float half = side * .5f * pitch;
		const auto at = street_film::cellAddress( V4{ -half, -half, 0, 1 }, local );
		return at.x < 0 ? -1 : index( at.x, at.y );
	}
	V4 header( V3 offset = {} ) const {
		constexpr float half = side * .5f * pitch;
		return { offset.x - half, offset.y - half, offset.z, -1.f / data().saturationMm };
	}
	static constexpr float maximum = dx * .25f * street_film::exchangeHz();
	static float densityAt( const State& s, int i ) {
		return float( s.bank.densityAt( i, street_film::density ) );
	}
	static uint64_t address( const State& s, int i ) {
		const auto x = int( s.originCm.x / pitch ) + i % side - side / 2;
		const auto y = int( s.originCm.y / pitch ) + i / side - side / 2;
		return ( 5ull << 60 ) | ( uint64_t( uint32_t( x ) & 0x3fffffffu ) << 30 ) |
			   ( uint32_t( y ) & 0x3fffffffu );
	}
	static V4 record( const State& s, const Cell& c, V2 meanFlux ) {
		if ( !c.valid() )
			return { -1, 0, 0, 0 };
		const float h = c.mobile();
		V2 velocity{};
		if ( h > 0 ) {
			velocity = meanFlux / std::max( h, 1.e-7f );
			// A newly wetted control volume can be much shallower than
			// the donor. Report no faster than one face crossing budget.
			velocity = simd_clamp( velocity, V2{ -maximum, -maximum }, V2{ maximum, maximum } );
			if ( simd_any( c.pendingNs != V2{} ) )
				velocity += c.pendingNs / ( densityAt( s, int( &c - s.cell.data() ) ) * float( area ) * h );
		}
		const float heldMm = 1000.f * float( std::min( c.totalM, double( c.holdM ) ) );
		const unsigned blocked = ( c.flags & WallX ? 1u : 0u ) | ( c.flags & WallY ? 2u : 0u );
		const float retention = street_film::markFaces( heldMm, blocked );
		if ( h > 0 )
			return { 100.f * h, retention, velocity.x, velocity.y };
		// At pore saturation, subtracting the base from the rounded
		// holdM threshold can report a false positive. Use the pore
		// product directly. Immobile water carries no momentum.
		if ( c.totalM <= .001 * double( c.poreMm ) || heldMm <= c.poreMm )
			return { 0, retention, 0, 0 };
		return { 0, retention, std::min( heldMm - c.poreMm, s.output[count].x ), 0 };
	}
	static V2 incoming( const State& s, int i ) {
		return { i % side ? s.proposed[i - 1].x : 0.f, i >= side ? s.proposed[i - side].y : 0.f };
	}
	static bool any( const Mask& m ) {
		return std::any_of( m.begin(), m.end(), []( uint64_t w ) { return w != 0; } );
	}
	// A change of forcing can affect settled water. Keep its mask
	// separately so isolated deliveries touch only their local halo.
	static void wakeWater( State& s ) {
		if ( !s.occupied )
			return;
		for ( int j = 0; j < groups; ++j )
			s.moving[j] |= s.wet[j];
		s.active = true;
	}
	struct Serial {
		template <class F> void operator()( size_t n, const F& fn ) const {
			for ( size_t j = 0; j < n; ++j )
				fn( j );
		}
	};

	static wetting::Fluid surfaceMedium( const State& s, int i ) {
		if ( s.bank && s.bank.pools[i].phase.liquidKg > 0 )
			return wetting::Fluid::at( s.bank.pools[i] );
		return s.solvent;
	}
	// The directory follows the conservative liquid owner through each
	// replacement or step. Its final two lanes were reserved. Use the
	// properties of the phase that supplied this particular settlement.
	static wetting::Fluid publishMedium( State& s, int i ) {
		const auto f = surfaceMedium( s, i );
		s.output[count + 1 + i].zw = V2{ float( 1.e6 * f.nu() ), float( 1.e9 * f.tensionNm / f.densityKgM3 ) };
		return f;
	}
	static V2 floorCorner( const State& s, int i ) {
		return s.originCm.xy + pitch * V2{ float( i % side - side / 2 ), float( i / side - side / 2 ) };
	}
	static void reflect( Cell& c, const pavement::ParcelReading& t, double target ) {
		const auto h = std::max( 0., target - t.passed );
		c.holdM = float( std::min( t.held, h ) );
		// A film held entirely in pores must not reappear on the next pass.
		if ( t.mobile == 0 && c.holdM < h )
			c.holdM = std::nextafter( c.holdM, INFINITY );
		c.poreMm = float( 1000. * t.pore );
		c.roughness2 = float( t.roughN2 );
	}
	// Freeze all donor inventories before moving either carrier. A face
	// only reaches its immediate neighbour. Sources three rows apart
	// therefore have disjoint write sets, including across page cuts.
	// Keep the same three sweeps even with a single worker.
	template <class Batch> static void convey( State& s, double dt, const Batch& run ) {
		if ( s.tiles.empty() )
			return;
		run( side, [&]( size_t row ) {
			for ( int x = 0; x < side; x++ )
				s.tiles[index( x, int( row ) )].gas.prepare();
		} );
		for ( int phase = 0; phase < 3; ++phase ) {
			run( ( side + 2 - phase ) / 3, [&]( size_t row ) {
				const auto y = phase + 3 * int( row );
				for ( int x = 0; x < side; x++ ) {
					const int i = index( x, y );
					auto& t = s.tiles[i];
					const bool air = !t.gas.prior.empty(), grit = !t.sediment.stocks.empty();
					if ( !( air || grit ) )
						continue;
					auto adjacent = [&]( int step ) -> pavement::Tile* {
						const int a = step > 0 ? i : i + step;
						return passage( s, a, std::abs( step ) ) ? &s.tiles[i + step] : nullptr;
					};
					auto* w = adjacent( -1 );
					auto* e = adjacent( 1 );
					auto* low = adjacent( -side );
					auto* high = adjacent( side );
					auto* west = w ? &w->surface : nullptr;
					auto* south = low ? &low->surface : nullptr;
					if ( grit )
						t.sediment.scatter( t.surface, west, south, w ? &w->sediment : nullptr,
											e ? &e->sediment : nullptr, low ? &low->sediment : nullptr,
											high ? &high->sediment : nullptr, dt );
					if ( air )
						t.gas.scatter( t.surface, west, south, w ? &w->gas : nullptr, e ? &e->gas : nullptr,
									   low ? &low->gas : nullptr, high ? &high->gas : nullptr, dt );
				}
			} );
		}
		run( side, [&]( size_t row ) {
			for ( int x = 0; x < side; x++ )
				s.tiles[index( x, int( row ) )].sediment.gather();
		} );
	}
	static int localSite( const State& s, int i, V3 local ) {
		auto n = s.tiles[i].surface.n;
		auto p = ( local.xy - ( floorCorner( s, i ) - s.originCm.xy ) ) * ( float( n ) / pitch );
		return std::clamp( int( p.x ), 0, n - 1 ) + n * std::clamp( int( p.y ), 0, n - 1 );
	}
	// Reuse the exact triangles clipped for the current hydraulic site.
	// At a rounded world/page boundary the requested physical coordinate
	// may belong to the next absolute page. In that case ask the original
	// surface locator at that coordinate, never a neighbouring water cell.
	static float measuredBed( const State& s, int i, int k, V2 point ) {
		const auto& tile = s.tiles[i];
		if ( auto z = tile.rainBed.find( k, point - floorCorner( s, i ) ) )
			return *z;
		return street::paviors::bed( point );
	}
	static void changeFilm( State& s, int i, const V3* local = nullptr, V2 impulse = {} ) {
		if ( s.tiles.empty() )
			return;
		auto& a = s.tiles[i];
		if ( !a.live() )
			return;
		auto& c = s.cell[i];
		int where = -1;
		const auto n = a.surface.n;
		if ( local ) {
			auto p = ( local->xy - ( floorCorner( s, i ) - s.originCm.xy ) ) * ( float( n ) / pitch );
			where = std::clamp( int( p.x ), 0, n - 1 ) + n * std::clamp( int( p.y ), 0, n - 1 );
		}
		auto t = a.settle( s.output.data() + a.first, s.reference, publishMedium( s, i ), 0., wetting::gravity,
						   c.totalM, std::max( 0., c.totalM - a.chargeM ), c.open(), 0., nullptr, nullptr,
						   where, impulse );
		a.reportPores( s.output.data() );
		reflect( c, t, c.totalM );
	}
	static int markerOffset( const State& s, const pavement::Tile& t ) {
		return street_film::wakeOffset( int( s.output[count].z ), t.surface.n, int( t.first ) );
	}
	static const pavement::Block* flowAt( const State& s, int i ) {
		return i >= 0 && i < count && s.tiles[i].live() ? &s.tiles[i].surface : nullptr;
	}
	static bool passage( const State& s, int i, int step ) {
		if ( i < 0 || i + step >= count || ( step == 1 && i % side == side - 1 ) )
			return false;
		return s.cell[i].valid() && s.cell[i + step].valid() &&
			   !( s.cell[i].flags & ( step == 1 ? WallX : WallY ) );
	}
	template <class Batch>
	void tileDomain( State& s, State& old, int sx, int sy, int n, double seconds, const Batch& run,
					 const pavement::storm::Window* prior, const std::vector<pavement::storm::Dose>& history ) {
		if ( n <= 0 || n > street_film::maximumSide() || n % 2 )
			throw std::invalid_argument( "Invalid paving subdivisions" );
		if ( !s.bank )
			throw std::invalid_argument( "Surveyed paving requires an actual liquid inventory" );
		s.reference = wetting::Fluid::at( liquids::evaluate( liquids::fresh, 293.15, liquids::atmospherePa ) );
		s.solvent = wetting::Fluid::at(
			liquids::evaluate( *s.bank.source.solvent, s.bank.source.seedK, s.bank.source.pressurePa ) );
		s.tiles.resize( count );
		s.exchanges.resize( count );
		std::vector<double> percolation( prior ? count : 0 );
		const int offset = 2 * count + 1;
		size_t end = offset;
		std::vector<int> owners( count, -1 );
		for ( int i = 0; i < count; i++ ) {
			const auto& c = s.cell[i];
			if ( !c.valid() )
				continue;
			auto& t = s.tiles[i];
			const int x = i % side + sx, y = i / side + sy;
			if ( !old.tiles.empty() && x >= 0 && y >= 0 && x < side && y < side &&
				 old.tiles[index( x, y )].surface.n == n )
				owners[i] = index( x, y );
			t.first = unsigned( end );
			end += street_film::localWords() * n * n;
		}
		if ( end > street_film::surveyLimit() )
			throw std::length_error( "Paving packet overflow" );
		const auto pool = ( end - offset ) / ( street_film::localWords() * n * n );
		s.output.resize( end + pool * ( street_film::wakeCount( n ) + street_film::rimWords( n ) ) );
		s.output[count] =
			V4{ data().baseRetentionMm, -float( s.output.size() ), float( end ), street_film::surveyTag() };
		const auto prepare = [&]( size_t row ) {
			pavement::Bed::Raster survey( n );
			for ( int x = 0; x < side; x++ ) {
				const auto i = index( x, int( row ) );
				auto& cell = s.cell[i];
				if ( !cell.valid() )
					continue;
				auto& tile = s.tiles[i];
				const auto first = tile.first;
				s.output[count + 1 + i] = V4{ float( first ), float( n ), 0, 0 };
				if ( owners[i] < 0 ) {
					tile.survey( survey, floorCorner( s, i ) );
				} else {
					tile = std::move( old.tiles[owners[i]] );
					std::copy_n( old.output.data() + tile.first, street_film::localWords() * n * n,
								 s.output.data() + first );
					std::copy_n( old.output.data() + markerOffset( old, tile ), street_film::wakeCount( n ),
								 s.output.data() + street_film::wakeOffset( int( end ), n, int( first ) ) );
					const int was = street_film::rimOffset( int( old.output[count].z ), n, int( tile.first ) );
					const int now = street_film::rimOffset( int( end ), n, int( first ) );
					std::copy_n( old.output.data() + was, street_film::rimWords( n ), s.output.data() + now );
					tile.first = first;
				}
				tile.weather.exposed = s.skyAtlas[i];
				for ( int v = 0; v < n; v++ )
					for ( int u = 0; u < n; u++ ) {
						tile.surface.film[u + n * v].sky = tile.weather.sky( u, v, n );
					}
				const bool newSite = owners[i] < 0;
				const auto dt = !newSite ? 0. : prior ? history[i].contactSeconds : seconds;
				const auto a = tile.settle(
					s.output.data() + first, s.reference, publishMedium( s, i ), dt,
					prior ? prior->normal() : wetting::gravity, cell.totalM, newSite ? cell.totalM : 0.,
					cell.open(), prior && newSite ? std::numeric_limits<double>::infinity() : 0., nullptr,
					nullptr, -1, {}, false,
					prior && newSite && cell.intake ? s.bypass[cell.intake].data() : nullptr );
				if ( prior )
					percolation[i] = a.passed;
				reflect( cell, a, cell.totalM );
			}
		};
		run( side, prepare );
		// Publish variable, exact contact spans after all workers have
		// clipped their triangles. Every local station, including a dry
		// one, owns its own range. The sentinel closes the last station.
		const int directory = street_film::poreStart( int( end ), n );
		const int sites = street_film::siteCount( int( end ), n );
		size_t next = street_film::poreFirst( int( end ), n );
		for ( auto& tile : s.tiles ) {
			if ( !tile.live() )
				continue;
			tile.poreFirst = unsigned( next );
			next += tile.bed.contacts.size();
			if ( next > street_film::packetLimit() )
				throw std::length_error( "Pore record overflow" );
		}
		s.output.resize( next );
		s.output[count].y = -float( next );
		s.output[directory + sites / 4][sites % 4] = float( next );
		// A tile has an even number of sites on each side. Separate
		// tiles therefore never write the same packed directory word.
		run( side, [&]( size_t row ) {
			for ( int x = 0; x < side; ++x ) {
				const auto& tile = s.tiles[index( x, int( row ) )];
				if ( !tile.live() )
					continue;
				tile.bindPores( s.output.data(), directory,
								( int( tile.first ) - offset ) / street_film::localWords() );
			}
		} );
		if ( prior ) {
			for ( int i = 0; i < count; ++i ) {
				if ( !( percolation[i] > 0 ) )
					continue;
				auto& c = s.cell[i];
				s.cellHash ^= cellHash( i, c );
				withdraw( s, i, percolation[i], s.bank.ledger.infiltrated, s.bank.inventoryHash );
				s.ledger.infiltratedM3 += percolation[i] * area;
				c.totalM = s.bank.pools[i].volume() / area;
				s.cellHash ^= cellHash( i, c );
			}
			for ( auto& cut : s.bypass )
				cut = {};
		}
		for ( int i = 0; i < count; i++ ) {
			auto& c = s.cell[i];
			if ( !c.valid() )
				continue;
			auto& tile = s.tiles[i];
			tile.connect( passage( s, i, 1 ) ? &s.tiles[i + 1] : nullptr,
						  passage( s, i, side ) ? &s.tiles[i + side] : nullptr );
			const auto first = street_film::rimOffset( int( end ), n, int( tile.first ) );
			const auto code = []( const pavement::Gate& gate ) {
				return gate.size ? street_film::sillCode( 100.f * gate.bottomM ) : street_film::closedSill();
			};
			for ( int k = 0; k < n * n; ++k ) {
				const auto& face = tile.surface.mesh.patches[k];
				auto& row = s.output[first + k / 4];
				const unsigned age = owners[i] < 0 ? 0u : street_film::rimContents( row[k % 4] ) & 0x3f000000u;
				row[k % 4] = street_film::rimLane( age | code( face.east ) | ( code( face.north ) << 12 ) );
			}
			if ( c.mobile() > 0. )
				mark( s.flow, i );
		}
	}

	static float face( const Cell& a, const Cell& b, float old, float normal, float tangent, float wind,
					   float dt, float nu ) {
		if ( !b.valid() )
			return 0.f;
		const float left = a.mobile(), right = b.mobile();
		if ( !( left > 0 || right > 0 ) )
			return 0.f;
		const float dz = a.bedM - b.bedM;
		// Highest surface minus highest bed. Evaluate in local relief
		// to keep a thin film on elevated or almost-level paving.
		const float h = dz >= 0 ? std::max( left, right - dz ) : std::max( left + dz, right );
		if ( !( h > 0 ) )
			return 0.f;
		const float acceleration = normal * ( ( dz + left - right ) / dx ) + tangent;
		const float pressure = dt * ( h * acceleration + .5f * ( a.open() + b.open() ) * wind );
		const float raw =
			street_film::resist( old + pressure, h, normal * .5f * ( a.roughness2 + b.roughness2 ), dt, nu );
		// The four outgoing faces cannot consume more than the donor.
		// Limit the edge discharge once. Both cells use this exact value.
		const float limit = .2499999f * dx / dt;
		const float q = std::clamp( raw, -right * limit, left * limit );
		return std::abs( q ) < 1.e-11f ? 0.f : q;
	}
	template <class F> static void visitBand( int j, uint64_t bits, const F& fn ) {
		while ( bits ) {
			const int x = std::countr_zero( bits ) * band;
			for ( int y = j * band; y < ( j + 1 ) * band; ++y )
				for ( int k = 0; k < band; ++k )
					fn( index( x + k, y ), x + k, y );
			bits &= bits - 1;
		}
	}
	// Split a volume after phase reconstruction. Ice and salt retained
	// outside the departing liquid fraction stay in this cell.
	static void withdraw( State& s, int i, double metres, liquids::Charge& out, uint64_t& hash ) {
		auto p = s.bank.pools[i];
		out += p.extract( metres * area );
		hash ^= s.bank.update( i, p );
	}
	static double exchangeColumn( State& s, int i, V2 q, V2 previous, double movement, double received,
								  float scale, double infiltration, bool& continuing, Band& bandResult,
								  street_film::RowCache& cache ) {
		auto& bank = s.bank;

		const auto& c = s.cell[i];
		const auto& src = bank.source;
		const auto& before = bank.pools[i];
		auto inventory = before.held;
		const auto transfer = [&]( double into, int donor ) {
			if ( !into )
				return;
			const int from = into > 0. ? donor : i;
			inventory += street_film::scaled( bank.donors[from], into * double( scale ) * area );
		};
		if ( s.tiles.empty() ) {
			transfer( previous.x, i - 1 );
			transfer( previous.y, i - side );
			transfer( -double( q.x ), i + 1 );
			transfer( -double( q.y ), i + side );
		} else {
			auto gross = [&]( int owner, int stride, int axis, double signedNet, bool toward ) {
				if ( !passage( s, owner, stride ) )
					return;
				const auto positive = double( s.tiles[owner].grossOut[axis] );
				const auto reverse = signedNet - positive;
				const auto other = toward ? owner : owner + stride;
				transfer( toward ? positive : -positive, other );
				transfer( toward ? reverse : -reverse, other );
			};
			gross( i - 1, 1, 0, previous.x, true );
			gross( i - side, side, 1, previous.y, true );
			gross( i, 1, 0, q.x, false );
			gross( i, side, 1, q.y, false );
		}
		auto& ledger = bandResult.accounts;
		auto rain = street_film::scaled( bank.pending, c.open() );
		if ( c.intake ) {
			rain += street_film::scaled( s.intercepted[c.intake].charge, -1. );
			if ( rain.massKg <= 0. )
				rain = {};
		}
		ledger.incident += rain;
		inventory += rain;
		auto p = before;
		if ( !street_film::sameCharge( inventory, before.held ) ) {
			const auto mixed = cache.solve( *src.solvent, src.pressurePa, inventory );
			mixed.count( ledger );
			p = mixed.pool;
			// Physical liquid volume changes with density and freezing. Book
			// it at the mixing operation, independent of the mass residual.
			const double displaced =
				mixed.vaporKg / ( before.densityKgM3 > 0. ? before.densityKgM3 : street_film::density );
			bandResult.evaporated += displaced / area;
			bandResult.changeM3 += p.volume() + displaced - before.volume() - area * ( movement + received );
		}
		if ( infiltration > 0. && p.phase.liquidKg > 0. ) {
			const double intakeDensity = p.densityKgM3;
			const auto intake = p.extract( area * infiltration );
			ledger.infiltrated += intake;
			bandResult.infiltrated += intake.massKg / intakeDensity / area;
		}
		if ( p.held.massKg > 0. && bank.atmosphere.size ) {
			// Hidden pores have no free air interface. Approximate ice area
			// by liquid-equivalent storage, never as an available liquid mass.
			const double cover = ( p.volume() + p.phase.iceKg / street_film::density ) / area;
			const double accessible = std::max( 0., cover - .001 * c.poreMm );
			const double base = s.output[count].x * .001;
			const double wet = base > 0. ? std::min( 1., accessible / base ) : double( accessible > 0. );
			const auto speed = street_film::velocity( s.output[i] );
			const auto air = bank.atmosphere.contact( *src.solvent, p.phase, dx, wet * area, c.open(), speed );
			if ( air.heatJ || air.evaporationKg ) {
				const auto stage =
					cache.solve( *src.solvent, src.pressurePa, p.held, air.evaporationKg, air.heatJ );
				stage.count( ledger );
				ledger.heatJ += air.heatJ;
				const double displaced =
					stage.vaporKg / ( p.densityKgM3 > 0. ? p.densityKgM3 : street_film::density );
				bandResult.evaporated += displaced / area;
				bandResult.changeM3 += stage.pool.volume() + displaced - p.volume();
				continuing = !street_film::sameCharge( p.held, stage.pool.held ) && stage.pool.held.massKg > 0.;
				p = stage.pool;
			}
		}
		bandResult.thermalHash ^= bank.update( i, p );
		return p.volume() / area;
	}
	template <class Batch> void solve( const Batch& run ) {
		auto& s = state();
		if ( !s.elapsed )
			return;
		auto markPhase = [&]( street_film::JoinPhase step ) { street_film::checkpoint( run, step ); };
		using Phase = street_film::JoinPhase;
		markPhase( Phase::Begin );
		const Rate r = s.pending;
		const float inv = 1.f / s.elapsed;
		const float dt = float( s.elapsed ) / SimulationHz;
		const float normal = r.gravity * inv;
		if ( !s.tiles.empty() ) {
			s.launchedMps2 = normal;
			// Keep one preceding physical lap so a wave can leave the
			// centre. Never present a partial flush as a full interval.
			// Sleeping sites also advance, preventing replay after drying.
			const int n = s.pavingOrder, lap = street_film::siteWords( n );
			const int tiles = street_film::tileCount( int( s.output[count].z ), n );
			auto begin = s.output.begin() + size_t( s.output[count].z );
			auto rims = begin + 2 * lap * tiles;
			for ( int j = 0; j < tiles; ++j, begin += 2 * lap ) {
				if ( s.elapsed == intervals )
					std::copy_n( begin, lap, begin + lap );
				else
					std::fill_n( begin + lap, lap, V4{} );
				std::fill_n( begin, lap, V4{} );
				// Shift the two sub-interval timestamps with the pulses,
				// including dormant sites. Untimed rims need no writes.
				for ( int k = 0; k < lap; ++k ) {
					auto& word = rims[j * lap + k];
					if ( !simd_any( word < 0.f ) )
						continue;
					for ( int l = 0; l < 4; ++l ) {
						if ( !( word[l] < 0.f ) )
							continue;
						const auto packed = street_film::rimContents( word[l] );
						const auto prev = s.elapsed == intervals ? ( packed & 0x07000000u ) << 3 : 0u;
						word[l] = street_film::rimLane( ( packed & 0xffffffu ) | prev );
					}
				}
			}
		}
		const V2 lateral = r.lateral * inv, wind = r.stress * inv;
		constexpr double unit = 1. / SimulationHz;
		const double rainM = r.rainMps * unit, dryM = r.dryMps * unit, stillDryM = r.stillDryMps * unit;
		const auto& d = data();
		const float scale = dt / std::sqrt( float( area ) );
		const float inlet = dt * std::sqrt( 2.f * normal ) / float( area );
		const double maxDepth = .001 * d.maximumDepthMm;
		// Each live 2 m square holds sixteen hydraulic cells. Include
		// one neighbour block for the incoming west and south faces and
		// for the receiving dry edge of a wetting front.
		Mask touched{};
		for ( int j = 0; j < groups; ++j ) {
			const uint64_t wet = s.moving[j];
			touched[j] |= ( wet | ( wet << 1 ) | ( wet >> 1 ) ) & fullRow;
			if ( j )
				touched[j - 1] |= wet;
			if ( j + 1 < groups )
				touched[j + 1] |= wet;
			if ( rainM > 0 )
				touched[j] |= s.sky[j];
		}
		s.ducts.touched( [&]( int i ) {
			return ( touched[( i / side ) / band] & ( 1ull << ( ( i % side ) / band ) ) ) != 0;
		} );
		// Face proposals need a mobile donor or an old discharge to
		// settle. East and north fluxes live at the lower address. A
		// source on a band edge also requires its west and south owners.
		// Keep the full storage pass for rain, uptake and drying.
		Mask offers{};
		std::array<int, groups> rows, faces;
		int countRows = 0, countFaces = 0;
		for ( int j = 0; j < groups; ++j ) {
			if ( !touched[j] )
				continue;
			rows[countRows++] = j;
			const uint64_t north = j + 1 < groups ? s.flow[j + 1] : 0;
			offers[j] = touched[j] & ( s.flow[j] | ( s.flow[j] >> 1 ) | north );
			if ( offers[j] )
				faces[countFaces++] = j;
		}
		const auto dispatch = [&]( int n, const auto& fn ) {
			if ( n < 4 )
				Serial{}( n, fn );
			else
				run( n, fn );
		};
		markPhase( Phase::Setup );
		if ( !s.tiles.empty() )
			dispatch( countFaces, [&]( size_t task ) {
				const auto j = faces[task];
				visitBand( j, offers[j], [&]( int i, int, int ) {
					if ( !s.cell[i].valid() )
						return;
					auto& t = s.tiles[i];
					t.surface.pressure( passage( s, i - 1, 1 ) ? flowAt( s, i - 1 ) : nullptr,
										passage( s, i, 1 ) ? flowAt( s, i + 1 ) : nullptr,
										passage( s, i - side, side ) ? flowAt( s, i - side ) : nullptr,
										passage( s, i, side ) ? flowAt( s, i + side ) : nullptr );
				} );
			} );
		markPhase( Phase::Pressure );
		// An omitted owner already stores zero flux. Clear old nonzero
		// faces with the ordinary solve, even if a lift emptied the donor.
		dispatch( countFaces, [&]( size_t task ) {
			const int j = faces[task];
			visitBand( j, offers[j], [&]( int i, int x, int y ) {
				const auto& c = s.cell[i];
				if ( s.bank )
					s.bank.donors[i] = s.bank.pools[i].carrier();
				V2 q{};
				if ( c.valid() ) {
					if ( !s.tiles.empty() ) {
						const pavement::Forcing weather{
							dt, normal, street_film::viscosity, normal * c.roughness2, lateral, wind };
						s.proposed[i] =
							s.tiles[i].propose( weather, passage( s, i, 1 ) ? flowAt( s, i + 1 ) : nullptr,
												passage( s, i, side ) ? flowAt( s, i + side ) : nullptr );
						return;
					}
					const auto directed = [&]( int axis, int next ) {
						if ( !s.impulses )
							return c.discharge[axis];
						const float right = std::max( 0.f, c.pendingNs[axis] );
						const float left = std::min( 0.f, s.cell[next].pendingNs[axis] );
						if ( s.bank )
							return c.discharge[axis] +
								   ( right / densityAt( s, i ) + left / densityAt( s, next ) ) / float( area );
						return c.discharge[axis] + ( right + left ) / ( street_film::density * float( area ) );
					};
					const auto stress = [&]( int k, float w ) {
						if ( !s.bank )
							return w;
						const bool left = c.mobile() > 0, right = s.cell[k].mobile() > 0;
						const auto m = ( left && right ) ? .5f * ( densityAt( s, i ) + densityAt( s, k ) )
														 : densityAt( s, left ? i : k );
						return w * street_film::density / m;
					};
					if ( x + 1 < side && !( c.flags & WallX ) )
						q.x = face( c, s.cell[i + 1], directed( 0, i + 1 ), normal, lateral.x,
									stress( i + 1, wind.x ), dt,
									s.bank.kinematic( i, i + 1, street_film::viscosity ) );
					if ( y + 1 < side && !( c.flags & WallY ) )
						q.y = face( c, s.cell[i + side], directed( 1, i + side ), normal, lateral.y,
									stress( i + side, wind.y ), dt,
									s.bank.kinematic( i, i + side, street_film::viscosity ) );
				}
				s.proposed[i] = q;
			} );
		} );
		markPhase( Phase::Flux );
		convey( s, dt, run );
		markPhase( Phase::Carriers );
		const auto rain = s.skyfall.read( s.interval, 0., street_film::density * simd_length( wind ) );
		std::array<Band, groups> results{};
		const auto publish = [&]( int i, uint64_t mask, Band& b, const Exchange& exchange ) {
			auto& c = s.cell[i];
			const auto old = cellHash( i, c );
			const auto q = s.proposed[i], other = incoming( s, i );
			double h = exchange.depthM;
			if ( exchange.passedM > 0. ) {
				if ( s.bank )
					withdraw( s, i, exchange.passedM, b.accounts.infiltrated, b.thermalHash );
				b.infiltrated += exchange.passedM;
				h = s.bank ? s.bank.pools[i].volume() / area : h - exchange.passedM;
			}
			if ( c.totalM > c.holdM && h <= c.holdM )
				b.depleted |= mask;
			c.totalM = h;
			c.discharge = q;
			c.pendingNs = {};
			b.hash ^= old ^ cellHash( i, c );
			if ( h > c.holdM || simd_any( q != V2{} ) )
				b.flow |= mask;
			if ( h > 0. || ( s.bank && s.bank.pools[i].held.massKg > 0. ) )
				b.wet |= mask;
			if ( exchange.moving || ( h > 0 && exchange.drying ) || ( exchange.receivedM > 0 && h > c.holdM ) ||
				 simd_any( q != V2{} ) )
				b.moving |= mask;
			s.output[i] = record( s, c, .5f * ( q + other ) );
		};
		// Resolve the bulk inventory in canonical row order, including
		// rain diverted into each grate and the evaporation for this step.
		dispatch( countRows, [&]( size_t task ) {
			const int j = rows[task];
			Band b{};
			street_film::RowCache cache{};
			visitBand( j, touched[j], [&]( int i, int x, int ) {
				auto& c = s.cell[i];
				if ( !s.tiles.empty() )
					s.exchanges[i].active = false;
				if ( !c.valid() )
					return;
				const V2 q = s.proposed[i], other = incoming( s, i );
				const double movement = ( double( other.x ) + other.y - double( q.x ) - q.y ) * scale;
				const double oldEvaporated = b.evaporated;
				const double received =
					std::max( 0., rainM * c.open() - s.intercepted[c.intake].signedM3 / area );
				if ( !c.totalM && !received && !movement && simd_all( c.discharge == V2{} ) &&
					 ( !s.bank || !s.bank.pools[i].held.massKg ) )
					return;
				const uint64_t mask = 1ull << ( x / band );
				b.rain += received;
				double h = std::max( 0., c.totalM + movement ) + received;
				// Competing sinks draw from a single finite store.
				const double evaporation = stillDryM + c.open() * ( dryM - stillDryM );
				const double infiltration = s.tiles.empty() ? double( c.infiltrationMps ) * dt : 0.;
				const double total = evaporation + infiltration;
				const double loss = std::min( h, total );
				bool exchanging = false;
				if ( s.bank ) {
					h = exchangeColumn( s, i, q, other, movement, received, scale, infiltration, exchanging, b,
										cache );
				} else if ( loss > 0 ) {
					const double vapour = loss * ( evaporation / total );
					b.evaporated += vapour;
					b.infiltrated += loss - vapour;
					h -= loss;
				}
				if ( c.perimeterM > 0 && h > c.holdM ) {
					const double depth = h - c.holdM;
					const double gate = std::min( d.weirDischarge * c.perimeterM * depth,
												  double( d.orificeDischarge * c.openingM2 ) );
					const double drained = std::min( depth, inlet * std::sqrt( depth ) * gate );
					if ( s.bank && drained > 0. )
						withdraw( s, i, drained, b.accounts.drained, b.thermalHash );
					h -= drained;
					b.drain += drained;
					if ( drained > 0 && h > c.holdM )
						b.moving |= mask;
				}
				if ( h > maxDepth ) {
					if ( s.bank )
						withdraw( s, i, h - maxDepth, b.accounts.overflow, b.thermalHash );
					b.overflow += h - maxDepth;
					h = maxDepth;
				}
				if ( s.bank ) {
					h = s.bank.pools[i].volume() / area;
					auto& note = s.bank.observers[i];
					note.epoch = s.revision + 1;
					if ( note.watched )
						b.changed |= mask;
				}
				const Exchange exchange{ h,
										 received,
										 std::max( 0., ( b.evaporated - oldEvaporated ) / dt ),
										 0.,
										 exchanging || movement != 0,
										 total > 0,
										 true };
				if ( s.tiles.empty() )
					publish( i, mask, b, exchange );
				else
					s.exchanges[i] = exchange;
			} );
			results[j] = b;
		} );
		if ( !s.tiles.empty() && countRows ) {
			// A street band may contain hundreds of detailed columns.
			// The support, pore and grain work is independent in each
			// touched square. Neighbours read the frozen face transfers.
			struct Square {
				int row;
				uint64_t bit;
			};
			std::array<Square, groups * groups> squares;
			int active = 0;
			for ( int j = 0; j < groups; ++j )
				for ( auto bits = touched[j]; bits; bits &= bits - 1 )
					squares[active++] = { j, bits & ( 0ull - bits ) };
			dispatch( active, [&]( size_t task ) {
				const auto [row, bit] = squares[task];
				visitBand( row, bit, [&]( int i, int, int ) {
					auto& exchange = s.exchanges[i];
					if ( !exchange.active )
						return;
					auto& c = s.cell[i];
					const double h = exchange.depthM, received = exchange.receivedM;
					auto& t = s.tiles[i];
					auto v =
						t.settle( s.output.data() + t.first, s.reference, publishMedium( s, i ), dt, normal, h,
								  received, c.open(), std::numeric_limits<double>::infinity(),
								  passage( s, i - 1, 1 ) ? flowAt( s, i - 1 ) : nullptr,
								  passage( s, i - side, side ) ? flowAt( s, i - side ) : nullptr, -1, {}, true,
								  c.intake ? s.bypass[c.intake].data() : nullptr, rain, exchange.evaporationMps,
								  s.output.data() + markerOffset( s, t ), floorCorner( s, i ),
								  s.output.data() + street_film::rimOffset( int( s.output[count].z ),
																			t.surface.n, int( t.first ) ) );
					t.reportPores( s.output.data() );
					reflect( c, v, h );
					exchange.passedM = v.passed;
					exchange.moving |= v.changing;
				} );
			} );
			// Combine losses and wake masks in the same site order as
			// the charge step regardless of the worker assignment.
			dispatch( countRows, [&]( size_t task ) {
				const auto j = rows[task];
				visitBand( j, touched[j], [&]( int i, int x, int ) {
					const auto& exchange = s.exchanges[i];
					if ( exchange.active )
						publish( i, 1ull << ( x / band ), results[j], exchange );
				} );
			} );
		}
		markPhase( Phase::Exchange );
		for ( int j = 0; j < groups; ++j ) {
			const Band& b = results[j];
			s.ledger.incidentM3 += b.rain * area;
			s.ledger.infiltratedM3 += b.infiltrated * area;
			s.ledger.evaporatedM3 += b.evaporated * area;
			s.ledger.drainedM3 += b.drain * area;
			s.ledger.overflowM3 += b.overflow * area;
			if ( s.bank ) {
				s.ledger.changeM3 += b.changeM3;
				s.bank.ledger.add( b.accounts );
				s.bank.inventoryHash ^= b.thermalHash;
				s.subscriptions[j] |= b.changed;
			}
			s.cellHash ^= b.hash;
			s.wet[j] = ( s.wet[j] & ~touched[j] ) | b.wet;
			s.flow[j] = ( s.flow[j] & ~touched[j] ) | b.flow;
			s.moving[j] = b.moving;
		}
		// Consult neighbours only after their new inventories have joined.
		// Preserve a single follow-up halo only where an open face still
		// has a mobile donor. An isolated or sealed dry cell stays dormant.
		for ( int j = 0; j < groups; ++j ) {
			const auto lost = results[j].depleted & ~s.moving[j];
			if ( !lost )
				continue;
			const auto adjacent = s.flow[j] | ( s.flow[j] << 1 ) | ( s.flow[j] >> 1 ) |
								  ( j ? s.flow[j - 1] : 0 ) | ( j + 1 < groups ? s.flow[j + 1] : 0 );
			visitBand( j, lost & adjacent, [&]( int i, int x, int y ) {
				const auto& c = s.cell[i];
				if ( !c.valid() || c.mobile() > 0.f )
					return;
				if ( ( x && !( s.cell[i - 1].flags & WallX ) && s.cell[i - 1].mobile() > 0.f ) ||
					 ( x + 1 < side && !( c.flags & WallX ) && s.cell[i + 1].mobile() > 0.f ) ||
					 ( y && !( s.cell[i - side].flags & WallY ) && s.cell[i - side].mobile() > 0.f ) ||
					 ( y + 1 < side && !( c.flags & WallY ) && s.cell[i + side].mobile() > 0.f ) )
					mark( s.moving, i );
			} );
		}
		s.active = any( s.moving );
		s.occupied = any( s.wet );
		if ( s.forcingChanged )
			wakeWater( s );
		s.forcingChanged = false;
		s.pending = {};
		s.skyfall = {};
		s.bank.pending = {};
		for ( auto& b : s.bypass )
			b.fill( 0. );
		std::fill( s.intercepted.begin() + 1, s.intercepted.end(), drainage::Volume{} );
		s.bank.atmosphere.size = 0;
		s.impulses = false;
		s.elapsed = 0;
		if ( countRows )
			++s.revision;
		markPhase( Phase::Merge );
	}

	// Tag projected street support and real walls at ground level.
	// A barrier between two samples also closes the face it crosses.
	// A bounding box is repeated on all touched tiles, so test both
	// halves of a face for an obstruction crossing a tile boundary.
	template <class Site, class Cover, class Terrain>
	void build( State& s, const Site& city, const Cover& shelter, const Terrain& profile ) const {
		const auto& d = data();
		const auto start = StaticTile::at( s.originCm.xy - float( side / 2 ) * pitch );
		for ( int j = 0; j < side; j += divisions )
			for ( int i = 0; i < side; i += divisions ) {
				const StaticTile tile{ start.x + i / divisions, start.y + j / divisions };
				if ( !tile.inside() )
					continue;
				const V2 low = tile.lowCm();
				city.forEachBoundary( tile, [&]( const auto& p, uint32_t, const auto& b ) {
					const bool liquid = b.matter == Site::Matter::Water;
					// Mesh pages may use the opposite corner on a negative axis.
					// Match rigid contacts in tile-local cm before testing support.
					const V3 local = boundaryCentre( p, b, V3{ low.x, low.y, 0 } );
					const float top = local.z + b.half.z;
					const float bottom = local.z - b.half.z;
					// A body can bear on the crowns, while surface water crosses
					// the frame and drains through the measured open spaces.
					// Other metal, wettable paving and adjacent walls keep
					// their own occupancy even in the same tile.
					bool grate = false;
					if constexpr ( requires { b.streetGrate; } )
						grate = b.streetGrate && !liquid && bottom <= .01f && top >= -.01f;
					const bool floor = grate || ( b.streetReceiver && !liquid && std::abs( top ) < .01f );
					const bool barrier = !grate && bottom <= .01f && ( liquid ? top >= -.01f : top > .01f );
					if ( !floor && !barrier )
						return;
					const V2 offset = -local.xy;
					for ( int y = j; y < j + divisions; ++y )
						for ( int x = i; x < i + divisions; ++x ) {
							const V2 delta = offset + pitch * V2{ .5f + ( x - i ), .5f + ( y - j ) };
							const V2 gap = simd_abs( delta ) - b.half.xy;
							auto& c = s.cell[index( x, y )];
							if ( simd_all( gap <= 0.f ) )
								c.flags |= floor ? Road : Obstruction;
							if ( !barrier )
								continue;
							if ( gap.y <= 0 && gap.x <= pitch ) {
								if ( delta.x <= 0 )
									c.flags |= WallX;
								if ( delta.x >= 0 && x )
									s.cell[index( x - 1, y )].flags |= WallX;
							}
							if ( gap.x <= 0 && gap.y <= pitch ) {
								if ( delta.y <= 0 )
									c.flags |= WallY;
								if ( delta.y >= 0 && y )
									s.cell[index( x, y - 1 )].flags |= WallY;
							}
						}
				} );
				for ( int y = j; y < j + divisions; ++y )
					for ( int x = i; x < i + divisions; ++x ) {
						const int k = index( x, y );
						auto& c = s.cell[k];
						if ( ( c.flags & ( Road | Obstruction ) ) != Road )
							continue;
						const V2 world = low + pitch * V2{ .5f + ( x - i ), .5f + ( y - j ) };
						const auto bed = profile( world );
						if ( !( std::abs( bed.heightCm ) <= 500 && bed.porosity >= 0 && bed.porosity <= 1 &&
								bed.permeabilityMmH >= 0 && bed.permeabilityMmH <= 1.e6f &&
								std::isfinite( simd_length_squared( bed.grade ) ) ) )
							throw std::domain_error( "Invalid street bed" );
						c.flags |= Valid;
						c.bedM = .01f * bed.heightCm;
						c.poreMm = d.porousRetentionMm * bed.porosity;
						c.holdM = .001f * ( d.baseRetentionMm + d.porousRetentionMm * bed.porosity );
						c.infiltrationMps = bed.permeabilityMmH / 3600000.f;
						const float n = d.roughnessN + d.sedimentN * bed.porosity;
						c.roughness2 = n * n;
						const V2 local = world - s.originCm.xy;
						if constexpr ( requires { profile.subdivisions; } ) {
							static_assert( street_film::maximumSide() * street_film::maximumSide() <= 64 );
							constexpr int n = pavement::WeatherFootprint::side;
							const float step = pitch / n;
							c.skySites = uint8_t( n * n );
							uint64_t mask = 0;
							for ( int v = 0; v < n; ++v )
								for ( int u = 0; u < n; ++u ) {
									const V2 p = local + V2{ u + .5f, v + .5f } * step - .5f * pitch;
									// Shelter is surveyed in simulation coordinates at the grade
									// datum. The signed inset into the bed cannot become a roof.
									if ( !shelter.blocked( V3{ p.x, p.y, 0 } ) )
										mask |= 1ull << ( v * n + u );
								}
							c.skySamples = uint8_t( std::popcount( mask ) );
							s.skyAtlas[k] = mask;
							s.sceneHash = fold( s.sceneHash, mask );
						} else {
							for ( float u : { -.25f, .25f } )
								for ( float v : { -.25f, .25f } )
									if ( !shelter.blocked( V3{ local.x + u * pitch, local.y + v * pitch, 0 } ) )
										++c.skySamples;
						}
						if ( c.open() > 0 )
							mark( s.sky, k );
						s.ledger.exposedM2 += area * c.open();
					}
			}
		for ( const auto& p : city.parcels() ) {
			for ( const auto& port : city.outlets( p ) ) {
				if ( port.source != Site::Source::Drain )
					continue;
				if constexpr ( requires { port.inlet; } ) {
					if ( port.inlet ) {
						unsigned divisions = 1;
						if constexpr ( requires { profile.subdivisions; } )
							divisions = unsigned( profile.subdivisions );
						const auto origin = p.origin + port.centre;
						const V2 centre = origin.xy + port.inlet.centreOffsetCm;
						const double sill =
							.01 * ( double( profile( centre ).heightCm ) + port.inlet.base->data.lipCm );
						s.ducts.add(
							port.inlet, port.id, V3{ centre.x, centre.y, origin.z }, sill, pitch,
							[&]( V2 world ) {
								const int k = locate( V3{ world.x - s.originCm.x, world.y - s.originCm.y, 0 } );
								return k >= 0 && s.cell[k].valid() ? k : -1;
							},
							divisions );
						continue;
					}
				}
				// Legacy, explicitly round openings have no cast grate.
				const int i = locate( ( p.origin - s.originCm ) + port.centre );
				if ( i < 0 || !s.cell[i].valid() )
					continue;
				if ( !( port.radiusCm > 0 && port.radiusCm <= 100.f ) )
					throw std::domain_error( "Invalid street inlet" );
				const float r = .01f * port.radiusCm;
				s.cell[i].perimeterM += 2.f * std::numbers::pi_v<float> * r;
				s.cell[i].openingM2 += std::numbers::pi_v<float> * r * r;
			}
		}
		s.exposed = any( s.sky );
		for ( const auto& c : s.cell )
			s.sceneHash = shapeHash( s.sceneHash, c );
	}
	// Resolve one finite momentum increment without rotating it.
	// The unresolved excess at the velocity limit remains with the contact.
	static V2 absorb( Cell& c, V2 before, V2 wanted, float density, double measuredMass = 0. ) {
		const float mass = measuredMass > 0 ? float( measuredMass ) : density * float( area ) * c.mobile();
		if ( !( mass > 0 ) )
			return {};
		float scale = 1;
		for ( int j = 0; j < 2; ++j ) {
			const float magnitude = std::abs( wanted[j] );
			if ( !magnitude )
				continue;
			const float room = std::max( 0.f, maximum - std::copysign( 1.f, wanted[j] ) * before[j] );
			scale = std::min( scale, room * mass / magnitude );
		}
		const V2 old = c.pendingNs;
		c.pendingNs += wanted * scale;
		return c.pendingNs - old;
	}
	static void refresh( State& s, int i, const V3* local = nullptr, V2 impulse = {} ) {
		changeFilm( s, i, local, impulse );
		if ( s.bank ) {
			auto& note = s.bank.observers[i];
			note.epoch = s.revision + 1;
			if ( note.watched )
				mark( s.subscriptions, i );
		}
		const auto& c = s.cell[i];
		mark( s.wet, i );
		mark( s.moving, i );
		// Immediate contact mutation may wet a previously parked band.
		// Clearing is deferred to the next joined storage pass.
		if ( c.totalM > c.holdM || simd_any( c.discharge != V2{} ) )
			mark( s.flow, i );
		s.occupied = s.active = true;
		s.impulses |= simd_any( c.pendingNs != V2{} );
		s.output[i] = record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) );
		++s.revision;
	}

	// A departing fraction carries its share of the current velocity.
	// Staggered fluxes belong to both neighbours. Change only the local
	// pending momentum after a surface transfer at this barrier.
	static void replaceColumn( State& s, int i, double depth, V2 velocity, const V3* receiver = nullptr ) {
		auto& c = s.cell[i];
		s.cellHash ^= cellHash( i, c );
		c.totalM = depth;
		c.pendingNs = {};
		const V2 current = street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
		c.pendingNs = ( velocity - current ) * ( densityAt( s, i ) * float( area ) * c.mobile() );
		s.cellHash ^= cellHash( i, c );
		refresh( s, i, receiver );
	}

public:
	static constexpr size_t maxWords = count + 2;
	static constexpr size_t maxSurveyWords = street_film::packetLimit() + 1;
	static constexpr int intervals = SimulationHz / street_film::exchangeHz();
	static constexpr float reachCm = side * .5f * pitch;
	static_assert( intervals * street_film::exchangeHz() == SimulationHz );
	static_assert( intervals == pavement::ArrivalTimes::ticks && intervals == street_film::timeSlots() );
	explicit StreetFilm( const Profile* source = &resources::StreetFlow::Setts, liquids::Placement liquid = {} )
		: field( source ) {
		state().bank.source.bind( liquid );
		const auto& d = data();
		if ( !( d.roughnessN > 0 && d.roughnessN <= .5f && d.sedimentN >= 0 && d.sedimentN <= .5f &&
				d.baseRetentionMm >= 0 && d.porousRetentionMm >= 0 &&
				d.baseRetentionMm + d.porousRetentionMm < d.maximumDepthMm && d.maximumDepthMm > 0 &&
				d.maximumDepthMm <= 100 && d.saturationMm >= .001f && d.saturationMm <= 100 &&
				d.initialSupplySeconds >= 0 && d.initialSupplySeconds <= 3600 && d.weirDischarge >= 0 &&
				d.weirDischarge <= 1 && d.orificeDischarge >= 0 && d.orificeDischarge <= 1 &&
				d.dryingScale >= 0 && d.dryingScale <= 1000 && d.squeezeLoadFraction >= 0 &&
				d.squeezeLoadFraction <= 1 ) )
			throw std::invalid_argument( "Invalid street flow response" );
	}
	const Profile& source() const { return *field.base; }
	template <class Site, class Cover>
	void setDomain( const Site& city, const Cover& shelter, V3 originCm, float initialWetness = 0 ) {
		setDomain( city, shelter, originCm, initialWetness, []( V2 p ) { return orra::street::profile( p ); } );
	}

	struct Survey {
		int subdivisions;
		auto operator()( V2 p ) const {
			auto b = orra::street::profile( p );
			b.heightCm = orra::street::paviors::bed( p );
			return b;
		}
	};
	template <class Site, class Cover, class Batch>
	void setPavedDomain( const Site& city, const Cover& shelter, V3 originCm, float wet, const Batch& batch,
						 int divisions = street_film::maximumSide() ) {
		setDomain( city, shelter, originCm, wet, Survey{ divisions }, batch );
	}

	template <class Site, class Cover, class Batch>
	void setForecastDomain( const Site& city, const Cover& shelter, V3 originCm, V3 gravity, const Batch& batch,
							int divisions = street_film::maximumSide() ) {
		const pavement::storm::Window window( city.weatherDate(), city.sky.trial, gravity, data().dryingScale );
		setDomain( city, shelter, originCm, 0.f, Survey{ divisions }, batch, &window );
	}
	const pavement::storm::Account& antecedent() const { return state().before; }

	// World coordinates identify immutable support. The origin is a signed
	// integer metre corner, shared with the physical shelter query.
	template <class Site, class Cover, class Terrain, class Parallel = Serial>
	void setDomain( const Site& city, const Cover& shelter, V3 originCm, float initialWetness,
					const Terrain& profile, const Parallel& schedule = Serial{},
					const pavement::storm::Window* prior = nullptr ) {
		if ( !( initialWetness >= 0 && initialWetness <= 1 && originCm.z == 0 &&
				simd_all( simd_abs( originCm.xy ) < 2.e6f ) &&
				std::floor( originCm.x / 100.f ) * 100.f == originCm.x &&
				std::floor( originCm.y / 100.f ) * 100.f == originCm.y ) )
			throw std::invalid_argument( "Invalid street domain" );
		State s;
		s.originCm = originCm;
		s.cell.resize( count );
		s.proposed.resize( count );
		s.output.resize( count + 1 );
		s.output[count] = V4{ data().baseRetentionMm, 0, 0, 0 };
		s.attached = true;
		if constexpr ( requires { profile.subdivisions; } ) {
			if ( profile.subdivisions < 2 || profile.subdivisions > street_film::maximumSide() ||
				 profile.subdivisions % 2 )
				throw std::invalid_argument( "Invalid paving subdivisions" );
			s.skyAtlas.resize( count );
		}
		build( s, city, shelter, profile );
		if constexpr ( requires { profile.subdivisions; } )
			s.sceneHash = fold( s.sceneHash, profile.subdivisions );
		auto& previous = state();
		if ( prior )
			s.clock = prior->clock;
		if ( previous.attached && previous.clock != s.clock )
			throw std::logic_error( "Reset required to change street clock" );
		s.before = previous.before;
		if ( previous.attached ) {
			// Relocating a wet district preserves every subarea. A resolution
			// change would otherwise reseed both solid history and gas.
			if constexpr ( requires { profile.subdivisions; } ) {
				if ( previous.pavingOrder != profile.subdivisions )
					throw std::logic_error( "Rebuild required to change street quadrature" );
				s.pavingOrder = profile.subdivisions;
			} else if ( previous.pavingOrder )
				throw std::logic_error( "Cannot drop exposed street contacts" );
		} else if constexpr ( requires { profile.subdivisions; } )
			s.pavingOrder = profile.subdivisions;
		s.ducts.publish( previous.ducts );
		s.ducts.forEachCell( [&]( int i ) {
			auto& index = s.cell[i].intake;
			if ( index )
				return;
			if ( s.intercepted.size() > 65535 )
				throw std::length_error( "Too many grated cells" );
			index = uint16_t( s.intercepted.size() );
			s.intercepted.emplace_back();
		} );
		if ( const auto shape = s.ducts.topology() )
			s.sceneHash = fold( s.sceneHash, shape );
		if ( previous.attached && previous.sceneHash == s.sceneHash &&
			 simd_all( previous.originCm == originCm ) )
			return;
		// Finish pending exposure against the old roof mask. Newly
		// uncovered cells cannot receive earlier rain.
		drainage::Direct out;
		join( Serial{}, out );
		s.ducts.resume( previous.ducts );
		if constexpr ( requires { profile.subdivisions; } )
			s.bypass.resize( s.intercepted.size() );
		if ( prior ) {
			// Only the true sky-facing opening bypasses the stone. A
			// historic transfer leaves this model before the live first
			// step. It must never be re-offered to the new sump.
			for ( const auto& port : s.ducts.intakes() ) {
				const auto* row = s.ducts.at( port.id );
				if ( !row )
					throw std::logic_error( "Unregistered storm inlet" );
				for ( unsigned j = 0; j < row->count; j++ ) {
					const auto& cut = row->cells[j];
					const auto& cell = s.cell[cut.cell];
					if ( !cell.intake )
						throw std::logic_error( "Missing street grate contact" );
					pavement::WeatherFootprint footprint{ s.skyAtlas[cut.cell] };
					const unsigned n = s.pavingOrder;
					const auto sky = footprint.sky( cut.region % n, cut.region / n, n );
					s.bypass[cell.intake][cut.region] += cut.face.clearM2 * sky / area;
				}
			}
		}
		const auto exposed = s.ledger.exposedM2;
		s.ledger = previous.ledger;
		s.bank.allocate( previous.bank, count );
		street_film::RowCache seedCache;
		liquids::Charge initial{};
		if ( s.bank )
			initial =
				liquids::charge( *s.bank.source.solvent, s.bank.source.seedK, s.bank.source.pressurePa, 1. );
		s.ledger.exposedM2 = exposed;
		s.revision = previous.revision + 1;
		s.rate = previous.rate;
		s.launchedMps2 = previous.launchedMps2;
		s.now = previous.now;
		s.interval = previous.interval;
		s.left = previous.left;
		// A mounted film still belongs to the chamber network after
		// a complete interval, even on a temporarily uncharted page.
		if ( previous.scheduled == drainage::Destination::Mounted )
			s.scheduled = previous.scheduled;
		const int shiftX = int( ( originCm.x - previous.originCm.x ) / pitch );
		const int shiftY = int( ( originCm.y - previous.originCm.y ) / pitch );
		const auto inside = []( int x, int y ) { return x >= 0 && x < side && y >= 0 && y < side; };
		std::vector<pavement::storm::Dose> history( prior ? count : 0 );
		if ( prior ) {
			schedule( side, [&]( size_t y ) {
				for ( int x = 0; x < side; x++ ) {
					const int i = index( x, int( y ) );
					if ( !s.cell[i].valid() || !s.cell[i].skySamples )
						continue;
					const int ox = x + shiftX, oy = int( y ) + shiftY;
					if ( previous.attached && inside( ox, oy ) && previous.cell[index( ox, oy )].valid() )
						continue;
					history[i] = prior->at( floorCorner( s, i ) + .5f * pitch );
				}
			} );
		}
		const double seed = double( initialWetness ) * data().initialSupplySeconds *
							FOrraPrecipitation::LiquidKgM2S( 1.f ) / street_film::density;
		for ( int y = 0; y < side; ++y )
			for ( int x = 0; x < side; ++x ) {
				const int i = index( x, y );
				auto& c = s.cell[i];
				if ( s.bank && previous.attached ) {
					if ( previous.bank.observers[i].watched )
						s.bank.previousWatch.push_back( address( previous, i ) );
					if ( !inside( x - shiftX, y - shiftY ) || !s.cell[index( x - shiftX, y - shiftY )].valid() )
						s.bank.ledger.departed += previous.bank.pools[i].held;
				}
				if ( !previous.tiles.empty() && previous.tiles[i].live() &&
					 ( !inside( x - shiftX, y - shiftY ) || !s.cell[index( x - shiftX, y - shiftY )].valid() ) )
					s.left.count( previous.tiles[i], true );
				if ( previous.attached && previous.cell[i].totalM > 0 &&
					 ( !inside( x - shiftX, y - shiftY ) || !s.cell[index( x - shiftX, y - shiftY )].valid() ) )
					s.ledger.departedM3 += previous.cell[i].totalM * area;
				if ( !c.valid() )
					continue;
				const int a = x + shiftX, b = y + shiftY;
				if ( previous.attached && inside( a, b ) && previous.cell[index( a, b )].valid() ) {
					const auto& old = previous.cell[index( a, b )];
					c.totalM = old.totalM;
					if ( s.bank )
						s.bank.pools[i] = previous.bank.pools[index( a, b )];
					c.pendingNs = old.pendingNs;
					s.impulses |= simd_any( c.pendingNs != V2{} );
					if ( x + 1 < side && a + 1 < side && !( c.flags & WallX ) && s.cell[i + 1].valid() )
						c.discharge.x = old.discharge.x;
					if ( y + 1 < side && b + 1 < side && !( c.flags & WallY ) && s.cell[i + side].valid() )
						c.discharge.y = old.discharge.y;
				} else {
					if ( prior ) {
						const auto& q = history[i];
						const double received = q.heldM * c.open();
						double through = 0.;
						if ( c.intake ) {
							auto& patches = s.bypass[c.intake];
							for ( auto& patch : patches ) {
								patch *= q.heldM;
								through += patch;
							}
							if ( through > received + 1.e-9 )
								throw std::logic_error( "Overlapping storm apertures" );
							through = std::min( received, through );
						}
						c.totalM = std::min( .001 * data().maximumDepthMm, received - through );
						s.before.rainM3 += q.rainM * c.open() * area;
						s.before.vaporM3 += q.evaporatedM * c.open() * area;
						s.before.bypassM3 += through * area;
						s.before.initialM3 += c.totalM * area;
						s.before.excessM3 += ( received - through - c.totalM ) * area;
						if ( s.bank && c.totalM > 0. )
							initial = liquids::charge( liquids::fresh, q.kelvin( s.bank.source.pressurePa ),
													   s.bank.source.pressurePa, 1. );
					} else
						c.totalM = std::min( .001 * data().maximumDepthMm, seed * c.open() );
					s.ledger.initialM3 += c.totalM * area;
					if ( s.bank && c.totalM > 0. ) {
						const auto q = street_film::scaled( initial, c.totalM * area * street_film::density );
						const auto mixed =
							seedCache.solve( *s.bank.source.solvent, s.bank.source.pressurePa, q );
						s.bank.ledger.initial += q;
						mixed.count( s.bank.ledger );
						s.bank.pools[i] = mixed.pool;
						const double vapor = mixed.vaporKg / street_film::density;
						s.ledger.evaporatedM3 += vapor;
						s.ledger.changeM3 += mixed.pool.volume() + vapor - c.totalM * area;
						c.totalM = mixed.pool.volume() / area;
					}
				}
				if ( s.bank ) {
					s.bank.inventoryHash ^= street_film::Bank::hash( i, s.bank.pools[i].held );
					s.bank.observers[i].epoch = s.revision;
				}
				s.proposed[i] = c.discharge;
				if ( c.totalM > 0. || ( s.bank && s.bank.pools[i].held.massKg > 0. ) )
					mark( s.wet, i );
				if ( c.totalM > c.holdM || simd_any( c.discharge != V2{} ) )
					mark( s.flow, i );
				if ( simd_any( c.discharge != V2{} ) )
					mark( s.moving, i );
				s.cellHash ^= cellHash( i, c );
			}
		if constexpr ( requires { profile.subdivisions; } )
			tileDomain( s, previous, shiftX, shiftY, profile.subdivisions, data().initialSupplySeconds,
						schedule, prior, history );
		s.occupied = any( s.wet );
		s.active = any( s.moving );
		wakeWater( s );
		for ( const auto& port : s.ducts.intakes() )
			s.ducts.wake( port.id, [&]( int i ) {
				mark( s.moving, i );
				s.active = true;
			} );
		for ( int i = 0; i < count; ++i )
			s.output[i] = record( s, s.cell[i], .5f * ( s.proposed[i] + incoming( s, i ) ) );
		previous = std::move( s );
	}

	void setWeather( const weather::Exposure& exterior, V3 gravity, std::optional<double> measuredK = {},
					 std::optional<surface_flux::Rain> measuredRain = {},
					 const field::Column* airColumn = nullptr ) {
		auto& s = state();
		Rate rate = street_film::weatherRate( exterior, gravity, data(), measuredRain );
		if ( !s.tiles.empty() ) {
			s.now = {};
			if ( airColumn )
				s.now.accept( *airColumn, rate.rainMps / SimulationHz );
			else {
				s.now.density = airDensityKgM3( exterior.airC, exterior.relativeHumidity );
				s.now.incident = rate.rainMps / SimulationHz;
			}
		}
		// Resolve the physical impact ledger first. An accelerated rain
		// budget must never amplify the speed of a drop or a measured pour.
		if ( !measuredRain && s.clock == pavement::storm::Clock::Forecast )
			rate.rainMps *= pavement::storm::scale;
		if ( s.bank ) {
			auto& b = s.bank;
			// The measured bank owns evaporation. No second Penman depletion.
			rate.dryMps = rate.stillDryMps = 0.;
			const street_film::Air air{
				gas::ambient( exterior.airC, exterior.relativeHumidity, b.source.pressurePa ),
				exterior.windMps.xy };
			if ( !( air == b.atmosphere.now ) ) {
				wakeWater( s );
				s.forcingChanged |= s.elapsed > 0;
				b.atmosphere.now = air;
			}
			b.rain = {};
			if ( rate.rainMps > 0. ) {
				const auto wet = rainfall::temperature( exterior.airC, exterior.relativeHumidity,
														b.source.pressurePa, measuredK );
				b.rain = liquids::charge( liquids::fresh, wet.kelvin, b.source.pressurePa,
										  rate.rainMps * street_film::density * area / SimulationHz );
			}
		}
		if ( s.rate == rate )
			return;
		// Surface input already has a dedicated sky mask. A change
		// of gravity, wind stress or drying must revisit parked pools.
		auto previous = s.rate;
		previous.rainMps = rate.rainMps;
		if ( !( previous == rate ) ) {
			wakeWater( s );
			// A partial interval may average to zero even though the
			// current forcing alone will move a previously level pond.
			s.forcingChanged |= s.elapsed > 0;
		}
		s.rate = rate;
	}
	// A positive receipt transfers ownership immediately. Ineligible
	// contacts retain the entire parcel with the caller. Only tangential
	// momentum enters the sheet, the solid support takes the normal load.
	bool deposit( V3 localCm, double m3, V3 impulseNs = {}, std::optional<liquids::Charge> matter = {} ) {
		if ( !( m3 > 0 && m3 <= 1.e3 && simd_length_squared( impulseNs ) <= 1.e16f ) )
			return false;
		auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() )
			return false;
		auto& c = s.cell[i];
		if ( bool( s.bank ) != matter.has_value() )
			return false;
		if ( s.bank ) {
			const auto q = *matter;
			if ( !( q.massKg > 0. && q.saltKg >= 0. &&
					q.saltKg <= liquids::enthalpy::maxSalt * q.massKg * ( 1. + 2.e-14 ) &&
					std::isfinite( q.massKg + q.saltKg + q.enthalpyJ ) ) )
				return false;
			auto& b = s.bank;
			const auto& before = b.pools[i];
			auto combined = before.held;
			combined += q;
			const auto result = liquids::advance( *b.source.solvent, b.source.pressurePa, combined );
			auto p = street_film::materialize( *b.source.solvent, b.source.pressurePa, result ).pool;
			const double vapor = result.vaporKg / b.densityAt( i, street_film::density );
			b.ledger.drip += q;
			b.ledger.exhaust( result );
			s.ledger.dripM3 += m3;
			s.ledger.evaporatedM3 += vapor;
			s.ledger.changeM3 += p.volume() + vapor - before.volume() - m3;
			const double overflow = std::max( 0., p.volume() - .001 * data().maximumDepthMm * area );
			const auto lost = p.extract( overflow );
			b.ledger.overflow += lost;
			s.ledger.overflowM3 += overflow;
			const auto prior = cellHash( i, c );
			const double mobile = std::max( 0., p.volume() - double( c.holdM ) * area ) * p.densityKgM3;
			const double last = std::min( mobile, std::max( 0., before.volume() - double( c.holdM ) * area ) *
													  before.densityKgM3 );
			const double share = std::clamp( ( mobile - last ) / q.massKg, 0., 1. );
			const auto old = street_film::velocity( s.output[i] );
			b.inventoryHash ^= b.update( i, p );
			c.totalM = p.volume() / area;
			c.pendingNs = {};
			const auto v = street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
			c.pendingNs = ( mobile > 0. ? ( old * float( last ) - v * float( mobile ) ) : V2{} );
			V2 paid{};
			if ( share > 0. && simd_any( impulseNs.xy != V2{} ) ) {
				const auto current =
					street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
				paid = absorb( c, current, float( share ) * impulseNs.xy, densityAt( s, i ) );
			}
			s.cellHash ^= prior ^ cellHash( i, c );
			refresh( s, i, &localCm, paid );
			return true;
		}
		s.cellHash ^= cellHash( i, c );
		const double old = c.totalM;
		c.totalM = std::min( .001 * data().maximumDepthMm, old + m3 / area );
		const double accepted = ( c.totalM - old ) * area;
		const float share = float( std::clamp( accepted / m3, 0., 1. ) );
		s.ledger.dripM3 += m3;
		s.ledger.overflowM3 += std::max( 0., m3 - accepted );
		if ( simd_any( impulseNs.xy != V2{} ) && c.mobile() > 0 ) {
			const auto v = street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
			absorb( c, v, share * impulseNs.xy, street_film::density );
		}
		s.cellHash ^= cellHash( i, c );
		refresh( s, i, &localCm, impulseNs.xy );
		return true;
	}
	// Physics owns the material control volume. A filtered render
	// sample can overlap a wall or a neighbouring wet cell.
	// Origin and pitch only index the hydraulic subcolumns. The wet solid
	// comes from the same clipped faces as the volume law.
	int subdivisions() const { return state().pavingOrder; }
	V2 pavingOriginCm() const { return state().originCm.xy; }
	std::optional<float> waterlineCm( V2 xy ) const {
		const auto& s = state();
		const V3 p{ xy.x, xy.y, 0.f };
		const int i = locate( p );
		if ( !s.attached || i < 0 || s.tiles.empty() || !s.tiles[i].live() )
			return {};
		const auto& site = s.tiles[i].surface.film[localSite( s, i, p )];
		if ( !( site.depthM > 0 && site.covered > 0 ) )
			return {};
		return 100.f * site.headM;
	}
	// Return volume times lift height. The caller pays density and gravity.
	double liftMomentM4( V3 p, double volumeM3 ) const {
		if ( !std::isfinite( volumeM3 ) || volumeM3 < 0. )
			throw std::domain_error( "Invalid lifted volume" );
		const auto& s = state();
		if ( s.tiles.empty() )
			return .5 * volumeM3 * volumeM3 / area;
		const int i = locate( p );
		if ( i < 0 || !s.tiles[i].live() )
			throw std::domain_error( "No profile to lift water from" );
		const auto& b = s.tiles[i].surface;
		const auto k = localSite( s, i, p );
		const double width = b.pitchM(), plan = width * width;
		const double v = b.film[k].depthM;
		// A committed slice can differ from a proposed volume by a few
		// double ulps when the larger inventory loses its portion.
		if ( volumeM3 >
			 v * plan + 8. * std::numeric_limits<double>::epsilon() * std::max( 1., s.cell[i].totalM * area ) )
			throw std::domain_error( "Lift outside wet storage" );
		return plan * b.mesh.patches[k].bed.liftMomentM2( b.mesh.storage, v, std::min( v, volumeM3 / plan ) );
	}
	street_film::Column column( V3 localCm ) const {
		const auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() )
			return {};
		const auto& c = s.cell[i];
		street_film::Column result{ true, std::max( 0., c.totalM - double( c.holdM ) ),
									street_film::velocity( s.output[i] ) };
		result.availableM3 = result.depthM * area;
		result.levelCm = float( 100. * result.depthM );
		if ( !s.tiles.empty() ) {
			const auto& t = s.tiles[i];
			if ( !t.live() )
				return {};
			auto point = sample( localCm );
			result.depthM = .01 * point.depthCm;
			result.velocityMps = point.velocityMps;
			result.levelCm = point.levelCm;
			const double w = t.surface.pitchM();
			result.availableM3 =
				point.depthCm > 0 ? double( t.surface.film[localSite( s, i, localCm )].depthM ) * w * w : 0.;
		}
		if ( s.bank && s.bank.pools[i].phase.liquidKg > 0. ) {
			const auto& p = s.bank.pools[i];
			result.densityKgM3 = p.densityKgM3;
			result.viscosityPaS = p.viscosityPaS;
			result.tensionNm = p.tensionNm;
		}
		return result;
	}
	// Pass a single bounded offer to the flight owner. Backpressure
	// leaves all storage, history, masks and momentum untouched.
	template <class Accept> bool lift( V3 localCm, double volumeM3, const Accept& offer ) {
		auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() )
			return false;
		auto& c = s.cell[i];
		const double old = c.totalM;
		if ( !s.tiles.empty() ) {
			auto& t = s.tiles[i];
			auto k = localSite( s, i, localCm );
			const auto size = t.surface.pitchM();
			if ( volumeM3 > t.surface.film[k].depthM * double( size ) * size ||
				 !( sample( localCm ).depthCm > 0 ) )
				return false;
		}
		if ( !( volumeM3 > 0 && volumeM3 <= ( old - double( c.holdM ) ) * area ) )
			return false;
		const double next = std::max( double( c.holdM ), old - volumeM3 / area );
		const double removed = ( old - next ) * area;
		const V2 velocity =
			s.tiles.empty() ? street_film::velocity( s.output[i] ) : sample( localCm ).velocityMps;
		if ( !( removed > 0. ) )
			return false;
		if ( s.bank ) {
			if constexpr ( std::is_invocable_r_v<bool, decltype( offer ), double, V2, liquids::Charge> ) {
				auto p = s.bank.pools[i];
				const auto cargo = p.extract( removed );
				if ( !( cargo.massKg > 0. ) || !offer( removed, velocity, cargo ) )
					return false;
				s.bank.inventoryHash ^= s.bank.update( i, p );
				s.bank.ledger.ejected += cargo;
				replaceColumn( s, i, p.volume() / area, velocity, &localCm );
			} else
				return false;
		} else {
			if constexpr ( std::is_invocable_r_v<bool, decltype( offer ), double, V2> ) {
				if ( !offer( removed, velocity ) )
					return false;
			} else if ( !offer( removed, velocity, liquids::Charge{} ) )
				return false;
			replaceColumn( s, i, next, velocity, &localCm );
		}
		s.ledger.ejectedM3 += removed;
		return true;
	}
	// Four local face transfers. Leave the unresolved central portion in
	// its original cell. An impulse may reach a dry edge only through
	// a real footprint, never by activating the whole surrounding ring.
	street_film::Redistribution squeeze( const street_film::Squeeze& hit ) {
		street_film::Redistribution result;
		auto& s = state();
		const int i = locate( hit.cellCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() ||
			 !( hit.mobileM3 > 0 && std::isfinite( hit.mobileM3 ) && hit.availableJ > 0 &&
				std::isfinite( hit.availableJ ) && hit.footprintM2 > 0 && std::isfinite( hit.footprintM2 ) &&
				hit.gravity >= 0 && hit.gravity < 1.e5f && hit.seconds > 0 && hit.seconds <= SimulationTick &&
				std::abs( hit.centreCm.z ) <= street_film::contactToleranceCm() ) )
			return result;
		if ( !s.tiles.empty() ) {
			// Charge a radial pressure release at this footprint. The next
			// staggered solve spends at most a quarter on each open sector.
			// No liquid has left the donor yet. Report ordered work separately
			// from a confirmed transfer across a particular opening.
			auto& t = s.tiles[i];
			if ( !t.live() ||
				 !simd_all( simd_abs( hit.cellCm.xy - hit.centreCm.xy ) <= 100.f * t.surface.pitchM() ) ||
				 locate( hit.centreCm ) != i ||
				 localSite( s, i, hit.cellCm ) != localSite( s, i, hit.centreCm ) )
				return result;
			const auto c = column( hit.cellCm );
			if ( !( c.depthM > 0 && c.availableM3 > 0 ) )
				return result;
			const double w = t.surface.pitchM(), plan = w * w;
			auto& site = t.surface.film[localSite( s, i, hit.cellCm )];
			const double accepted = std::min( hit.mobileM3, c.availableM3 );
			const double allot = hit.availableJ * ( accepted / hit.mobileM3 );
			const auto before = site.radialJm2;
			const double requested = double( before ) + allot / plan;
			if ( !( requested > before && requested <= std::numeric_limits<float>::max() ) )
				return result;
			float next = float( requested );
			if ( ( double( next ) - before ) * plan > allot )
				next = std::nextafter( next, before );
			if ( !( next > before ) )
				return result;
			site.radialJm2 = next;
			result.pendingJ = ( double( next ) - before ) * plan;
			refresh( s, i );
			return result;
		}
		const int x = i % side, y = i / side;
		const V2 reference{ pitch * ( x - side / 2 + .5f ), pitch * ( y - side / 2 + .5f ) };
		const V2 delta = hit.centreCm.xy - reference;
		if ( !simd_all( simd_abs( delta ) <= .5f * pitch ) )
			return result;
		const auto& donor = s.cell[i];
		const double h = donor.totalM - donor.holdM;
		const double volume = std::min( hit.mobileM3, area * h );
		if ( !( volume > 0 ) )
			return result;
		const double rho = s.bank.densityAt( i, street_film::density );
		const double specific = hit.availableJ / ( rho * volume );
		const double reach = std::sqrt( std::min( area, hit.footprintM2 ) / std::numbers::pi ) +
							 hit.seconds * std::min( double( maximum ), std::sqrt( 2. * specific ) );
		const double capacity = .001 * data().maximumDepthMm;
		struct Offer {
			int target;
			double volume, rise;
		};
		std::array<Offer, 4> offer{};
		int n = 0;
		double demand = 0.;
		const auto faceShare = [&]( int j, unsigned wall, float alongCm ) {
			const auto& receiver = s.cell[j];
			if ( !receiver.valid() || ( s.cell[std::min( i, j )].flags & wall ) ||
				 !( receiver.totalM < capacity ) )
				return;
			const double b = std::max( 0., receiver.totalM - receiver.holdM );
			const double dz = double( receiver.bedM ) - donor.bedM;
			const double rise = dz + b - h;
			if ( hit.gravity * rise > specific )
				return;
			// Locate the circular-segment portion of the pressure footprint
			// across this face. The four radial sectors have equal budgets.
			const double distance = .01 * ( .5 * pitch - alongCm );
			double fraction = 0.;
			if ( distance < reach ) {
				const double r = std::max( 0., distance / reach );
				fraction = std::min( .25, ( std::acos( r ) - r * std::sqrt( 1. - r * r ) ) / std::numbers::pi );
			}
			// A connected sheet can carry a shallow-water disturbance
			// before the actual rim touches this face. Upwind cell share
			// over the event only. Do not add the two displacements.
			if ( b > 0 && h > dz && b > -dz )
				fraction =
					std::max( fraction, .25 * std::min( 1., hit.seconds * std::sqrt( hit.gravity * b ) / dx ) );
			const double v = std::min( fraction * volume, ( capacity - receiver.totalM ) * area );
			if ( !( v > 0 ) )
				return;
			offer[n++] = { j, v, rise };
			demand += v;
		};
		if ( x > 0 )
			faceShare( i - 1, WallX, -delta.x );
		if ( x + 1 < side )
			faceShare( i + 1, WallX, delta.x );
		if ( y > 0 )
			faceShare( i - side, WallY, -delta.y );
		if ( y + 1 < side )
			faceShare( i + side, WallY, delta.y );
		if ( !n )
			return result;

		// Upper bound on uphill work. Assume all arrivals remain mobile.
		// Positive increments alone consume work. Scaling every request
		// down also lowers the final free-surface difference.
		double charge = 0;
		for ( int k = 0; k < n; ++k ) {
			const auto& o = offer[k];
			const double dz = o.rise + .5 * ( demand + o.volume ) / area;
			charge += rho * hit.gravity * o.volume * std::max( 0., dz );
		}
		const double scale = charge > hit.availableJ ? hit.availableJ / charge : 1.;
		for ( int k = 0; k < n; ++k ) {
			auto& o = offer[k];
			const auto& receiver = s.cell[o.target];
			const double next = std::min( capacity, receiver.totalM + o.volume * scale / area );
			o.volume = ( next - receiver.totalM ) * area;
			result.routedM3 += o.volume;
		}
		const double remaining = std::max( double( donor.holdM ), donor.totalM - result.routedM3 / area );
		if ( !( remaining < donor.totalM ) )
			return {};

		const V2 flow = street_film::velocity( s.output[i] );
		const auto length2 = []( V2 v ) { return double( v.x ) * v.x + double( v.y ) * v.y; };
		auto inventory = s.bank ? s.bank.pools[i] : street_film::Pool{};
		for ( int k = 0; k < n; ++k ) {
			const auto& o = offer[k];
			if ( !( o.volume > 0 ) )
				continue;
			const auto& c = s.cell[o.target];
			if ( s.bank ) {
				auto& b = s.bank;
				const auto& previous = b.pools[o.target];
				const auto sent = inventory.extract( o.volume );
				if ( !( sent.massKg > 0. ) )
					continue;
				auto combined = previous.held;
				combined += sent;
				const auto mixed = liquids::advance( *b.source.solvent, b.source.pressurePa, combined );
				auto target = street_film::materialize( *b.source.solvent, b.source.pressurePa, mixed ).pool;
				const double vapor = mixed.vaporKg / rho;
				b.ledger.exhaust( mixed );
				s.ledger.evaporatedM3 += vapor;
				s.ledger.changeM3 += target.volume() + vapor - previous.volume() - sent.massKg / rho;
				const double overflow = std::max( 0., target.volume() - capacity * area );
				b.ledger.overflow += target.extract( overflow );
				s.ledger.overflowM3 += overflow;
				const auto old = street_film::velocity( s.output[o.target] );
				const double prior = std::max( 0., previous.volume() - double( c.holdM ) * area );
				const double initial = prior * previous.densityKgM3;
				const double total =
					std::max( 0., target.volume() - double( c.holdM ) * area ) * target.densityKgM3;
				const double resident = std::min( total, initial );
				const double moved = std::min( total - resident, sent.massKg );
				const double caught = sent.massKg - moved;
				const V2 mix =
					total > 0. ? ( old * float( resident / total ) + flow * float( moved / total ) ) : V2{};
				result.retainedM3 += caught / rho;
				result.supportNs += flow * float( caught ) + old * float( initial - resident );
				const double available = length2( flow ) * sent.massKg + length2( old ) * initial;
				result.lossJ += .5 * std::max( 0., available - length2( mix ) * total );
				const double head =
					o.volume * ( double( c.bedM ) - donor.bedM - h + .5 * result.routedM3 / area ) +
					( moved / rho ) * ( prior + .5 * ( moved / rho ) ) / area;
				const double work = rho * hit.gravity * head;
				result.workJ += std::max( 0., work );
				result.lossJ += std::max( 0., -work );
				b.inventoryHash ^= b.update( o.target, target );
				replaceColumn( s, o.target, target.volume() / area, mix );
				continue;
			}
			const double pinned = std::min( o.volume, std::max( 0., c.holdM - c.totalM ) * area );
			const double mobile = o.volume - pinned;
			const double prior = std::max( 0., c.totalM - c.holdM ) * area;
			const double combined = prior + mobile;
			const V2 old = street_film::velocity( s.output[o.target] );
			const V2 mix = combined > 0 ? old + ( flow - old ) * float( mobile / combined ) : V2{};
			const double reduced = combined > 0 ? prior * mobile / combined : 0.;
			result.retainedM3 += pinned;
			result.supportNs += flow * float( rho * pinned );
			result.lossJ += .5 * rho * ( reduced * length2( flow - old ) + pinned * length2( flow ) );

			// Integrate the exact mobile free-surface head of both columns.
			// Newly retained water ends at the bed with no horizontal speed.
			const double dz = double( c.bedM ) - donor.bedM;
			const double headVolume =
				o.volume * ( dz - h + .5 * result.routedM3 / area ) + mobile * ( prior + .5 * mobile ) / area;
			const double energy = rho * hit.gravity * headVolume;
			result.workJ += std::max( 0., energy );
			result.lossJ += std::max( 0., -energy );
			replaceColumn( s, o.target, c.totalM + o.volume / area, mix );
		}
		if ( s.bank ) {
			s.bank.inventoryHash ^= s.bank.update( i, inventory );
			replaceColumn( s, i, inventory.volume() / area, flow );
		} else
			replaceColumn( s, i, remaining, flow );
		return result;
	}

	// Applies a single post-contact tangential transfer immediately.
	// The caller applies bodyNs once at the contact. No pressure impulse
	// or Coulomb friction term is generated by this sheet.
	street_film::Receipt shear( const street_film::Shear& hit ) {
		auto& s = state();
		const int i = locate( hit.localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() ||
			 !( hit.footprintM2 > 0 && std::isfinite( hit.footprintM2 ) && hit.normalNs > 0 &&
				std::isfinite( hit.normalNs ) && hit.inverseKg >= 0 && std::isfinite( hit.inverseKg ) &&
				hit.seconds > 0 && hit.seconds <= float( intervals ) / SimulationHz &&
				simd_length_squared( hit.postContactMps ) <= 1.e16f ) )
			return {};
		auto& c = s.cell[i];
		const auto wet = sample( hit.localCm );
		const bool fine = !s.tiles.empty();
		auto* target = fine ? &s.tiles[i] : nullptr;
		auto* site = target ? &target->surface.film[localSite( s, i, hit.localCm )] : nullptr;
		const double h = fine ? ( wet.depthCm > 0 ? .01 * wet.depthCm : 0. ) : c.mobile();
		if ( !( h > 0 ) )
			return {};
		const V2 velocity = fine ? wet.velocityMps : street_film::velocity( s.output[i] );
		const V2 slip = hit.postContactMps.xy - velocity;
		if ( !simd_any( slip != V2{} ) )
			return {};
		const double available =
			site ? site->depthM * double( target->surface.pitchM() ) * target->surface.pitchM() : area * h;
		const double patch = std::min( available / h, double( hit.footprintM2 ) );
		const double pressure = double( hit.normalNs ) / ( double( hit.footprintM2 ) * hit.seconds );
		const double rho = s.bank.densityAt( i, street_film::density );
		const double mass = rho * patch * h;
		if ( !( pressure <= std::numeric_limits<float>::max() && float( mass ) > 0 ) )
			return {};
		// Squeeze under constant force on the equivalent disk. Integrate
		// mu A / gap(t) without subtracting nearly equal powers. Use the
		// drained fraction of nominal load solely to estimate drag.
		const double mu = s.bank.viscosityAt( i, resources::FluidResponse::QuayWater.data.viscosityPaS );
		const double root =
			street_film::squeezeRoot( pressure, hit.seconds, h, patch, data().squeezeLoadFraction, mu );
		const double gapRatio = ( 2. / 3. ) * ( root + 1. / ( root + 1. ) );
		const double support =
			pressure /
			( pressure +
			  ( s.bank ? rho * s.rate.gravity : double( street_film::density * s.rate.gravity ) ) * h );
		const double lambda = support * mu * patch * hit.seconds / h * gapRatio;
		// Analytically damp relative velocity at finite patch mass.
		// The subcell packet then mixes with the rest of this cell.
		const double inverse = hit.inverseKg + 1. / mass;
		const V2 wanted = slip * float( -std::expm1( -inverse * lambda ) / inverse );
		const auto prior = cellHash( i, c );
		const auto old = c.pendingNs;
		const V2 impulse = absorb( c, velocity, wanted, float( rho ), fine ? rho * available : 0. );
		if ( !simd_any( impulse != V2{} ) )
			return {};
		const double influence = hit.inverseKg + 1. / ( rho * available );
		const double work = double( impulse.x ) * slip.x + double( impulse.y ) * slip.y;
		const double magnitude2 = double( impulse.x ) * impulse.x + double( impulse.y ) * impulse.y;
		// A tiny request added to a much larger pending impulse can round
		// to one full representable increment. Refuse it if even that
		// would reverse slip along the applied direction.
		if ( work < inverse * magnitude2 * ( 1. - 4. * std::numeric_limits<float>::epsilon() ) ) {
			c.pendingNs = old;
			return {};
		}
		s.cellHash ^= prior ^ cellHash( i, c );
		refresh( s, i, &hit.localCm, impulse );
		const V3 sheet{ impulse.x, impulse.y, 0 };
		return { -sheet, sheet, float( pressure ), float( mass ), work - .5 * influence * magnitude2 };
	}
	// A motionless film still changes optics after precipitation ends.
	struct Reading {
		uint64_t channel{}, epoch{};
		const liquids::Profile* profile{};
		double pressurePa{}, contactM{};
		street_film::Pool pool{};
		V2 velocityMps{};
		explicit operator bool() const { return channel != 0; }
	};
	bool measured() const { return bool( state().bank ); }
	street_film::Accounts inventory() const { return state().bank.balance(); }
	Reading read( V3 localCm ) const {
		const auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || !s.bank || i < 0 || !s.cell[i].valid() )
			return {};
		const auto& c = s.cell[i];
		const auto& b = s.bank;
		return { address( s, i ),
				 b.observers[i].epoch,
				 b.source.solvent,
				 b.source.pressurePa,
				 std::max( 0., c.totalM - .001 * c.poreMm ),
				 b.pools[i],
				 street_film::velocity( s.output[i] ) };
	}
	Reading observe( V3 localCm ) {
		auto q = read( localCm );
		if ( q )
			state().bank.observers[locate( localCm )].watched = true;
		return q;
	}
	// Called on receiver activation or the end of a real hydraulic change.
	// Channel addresses remain absolute during a signed district shift.
	void notify( const auto& changed ) {
		auto& s = state();
		if ( !s.bank )
			return;
		for ( auto key : s.bank.previousWatch )
			changed( key );
		s.bank.previousWatch.clear();
		for ( int j = 0; j < groups; ++j ) {
			if ( !s.subscriptions[j] )
				continue;
			visitBand( j, s.subscriptions[j], [&]( int i, int, int ) {
				auto& record = s.bank.observers[i];
				if ( record.watched ) {
					changed( address( s, i ) );
					record.watched = false;
				}
			} );
			s.subscriptions[j] = 0;
		}
	}
	struct Receipt {
		bool valid{};
		double acceptedJ{}, rejectedJ{}, vaporKg{}, vaporJ{};
	};

private:
	Receipt commitEnergy( int i, double joules, const liquids::Exchange& result ) {
		auto& s = state();
		auto& b = s.bank;
		const auto& before = b.pools[i];
		auto p = street_film::materialize( *b.source.solvent, b.source.pressurePa, result ).pool;
		const double vapor = result.vaporKg / b.densityAt( i, street_film::density );
		b.ledger.heatJ += joules;
		b.ledger.exhaust( result );
		s.ledger.evaporatedM3 += vapor;
		s.ledger.changeM3 += p.volume() + vapor - before.volume();
		const double spill = std::max( 0., p.volume() - area * .001 * data().maximumDepthMm );
		b.ledger.overflow += p.extract( spill );
		s.ledger.overflowM3 += spill;
		const double stored = std::max( 0., before.volume() - area * s.cell[i].holdM ) * before.densityKgM3;
		const double after = std::max( 0., p.volume() - area * s.cell[i].holdM ) * p.densityKgM3;
		const auto speed = street_film::velocity( s.output[i] ) *
						   ( after > 0. ? float( std::min( stored / after, 1. ) ) : 0.f );
		if ( !street_film::sameCharge( before.held, p.held ) ) {
			b.inventoryHash ^= b.update( i, p );
			replaceColumn( s, i, p.volume() / area, speed );
		}
		return { true, joules - result.rejectedJ, result.rejectedJ, result.vaporKg, result.vaporJ };
	}

public:
	// A measured external grant can heat a frozen pool. With no retained
	// inventory all work remains at the source. No default heat gain.
	[[nodiscard]] Receipt energy( V3 localCm, double joules ) {
		auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || !s.bank || i < 0 || !s.cell[i].valid() || !s.bank.pools[i].held.massKg ||
			 !std::isfinite( joules ) )
			return { false, 0., joules };
		if ( !joules )
			return { true };
		const auto& b = s.bank;
		return commitEnergy(
			i, joules, liquids::advance( *b.source.solvent, b.source.pressurePa, b.pools[i].held, joules ) );
	}
	bool hasPavingFilm() const {
		const auto& s = state();
		return s.attached && s.occupied;
	}
	bool needsStep() const {
		const auto& s = state();
		return s.attached && ( s.elapsed || s.active || ( s.exposed && s.rate.rainMps > 0 ) );
	}

private:
	template <drainage::Receiver Drainway> static void verifyDestination( const State& s ) {
		if ( !s.ducts.intakes().empty() && s.scheduled != drainage::Destination::None &&
			 s.scheduled != drainage::destination<Drainway> )
			throw std::logic_error( "Complete pending street flow with its current receiver before rebinding" );
	}
	template <drainage::Receiver Drainway> static void intercept( State& s, Drainway& drains ) {
		const double nominal = s.rate.rainMps * area / SimulationHz;
		drainage::Volume rain{ nominal, {} };
		if ( s.bank ) {
			const auto& b = s.bank;
			// A drop carries its own enthalpy. Only its liquid portion
			// can enter a free opening. Frozen precipitation stays above.
			street_film::RowCache cache;
			auto pool = cache.solve( liquids::fresh, b.source.pressurePa, b.rain ).pool;
			const double v = pool.volume();
			if ( v <= 0. )
				return;
			rain = { v, pool.extract( v ) };
			if ( !( rain.charge.massKg > 0. ) )
				return;
		}
		auto view = [&]( int i, double sill, unsigned region ) {
			if ( !s.tiles.empty() ) {
				const auto& p = s.tiles[i].surface.film[region];
				return p.depthM > 0 && p.headM >= sill ? 0. : double( p.sky );
			}
			const auto& c = s.cell[i];
			// When a pool covers the inlet, the drop lands in the film.
			const double layer = std::max( 0., c.totalM - c.holdM );
			return ( layer > 0. && c.bedM + layer >= sill ) ? 0. : double( c.open() );
		};
		auto take = [&]( int i, double f, unsigned region ) {
			auto& cut = s.intercepted[s.cell[i].intake];
			const auto charge = street_film::scaled( rain.charge, f );
			const double raw = s.bank ? nominal * ( charge.massKg / s.bank.rain.massKg ) : nominal * f;
			cut.signedM3 += raw;
			if ( !s.tiles.empty() )
				s.bypass[s.cell[i].intake][region] += raw / area;
			cut.charge += charge;
			s.ledger.incidentM3 += raw;
			s.ledger.drainedM3 += f * rain.signedM3;
			s.ledger.changeM3 += f * rain.signedM3 - raw;
			if ( s.bank ) {
				s.bank.ledger.incident += charge;
				s.bank.ledger.drained += charge;
			}
		};
		s.ducts.intercept( drains, rain, area, view, take );
	}
	template <class Batch, drainage::Receiver Drainway> void join( const Batch& run, Drainway& drains ) {
		auto& s = state();
		if ( !s.elapsed )
			return;
		verifyDestination<Drainway>( s );
		const double dt = double( s.elapsed ) / SimulationHz;
		const double g = s.pending.gravity / s.elapsed;
		solve( run );
		if ( s.scheduled == drainage::Destination::Free )
			s.scheduled = drainage::Destination::None;
		if ( s.ducts.intakes().empty() )
			return;
		const auto& f = data();
		auto read = [&]( int i, unsigned region, double gate ) {
			const auto& c = s.cell[i];
			const double d = std::max( 0., c.totalM - c.holdM );
			const double mu = s.bank.viscosityAt( i, resources::FluidResponse::QuayWater.data.viscosityPaS );
			const double density = s.bank.densityAt( i, street_film::density );
			if ( !s.tiles.empty() ) {
				// A sill divides one wet patch into storage below the control and
				// a connected volume available for discharge. Backflow uses the same lip.
				const auto& t = s.tiles[i];
				const auto& a = t.surface.film[region];
				const auto& geom = t.surface.mesh;
				const auto& p = geom.patches[region].bed;
				const double dx = t.surface.pitchM(), areaLocal = dx * dx;
				const double available =
					std::max( 0., a.depthM - p.at( geom.storage, gate ).meanM ) * areaLocal;
				const double bed = geom.storage[p].front().z;
				const double h = std::max( 0., a.headM - bed );
				const double speed = simd_length( s.output[t.first + street_film::localWords() * region].zw );
				return drainage::Contact{ bed,
										  h,
										  std::max( 0., area * ( .001 * f.maximumDepthMm - c.totalM ) ),
										  { areaLocal, dt, double( a.depthM ), speed, density, mu, a.skin.n2 },
										  available };
			}
			return drainage::Contact{ c.bedM,
									  d,
									  s.bank ? std::max( 0., area * ( .001 * f.maximumDepthMm - c.totalM ) )
											 : 0.,
									  { area, dt, d, simd_length( street_film::velocity( s.output[i] ) ),
										density, mu, c.roughness2 } };
		};
		auto issue = [&]( int i, drainage::Volume q, unsigned region ) -> drainage::Volume {
			int n = s.tiles.empty() ? 1 : s.tiles[i].surface.n;
			const auto xy = floorCorner( s, i ) - s.originCm.xy;
			const V3 centre{ xy.x + ( region % n + .5f ) * pitch / n, xy.y + ( region / n + .5f ) * pitch / n,
							 0 };
			if ( q.signedM3 < 0. ) {
				if ( !s.bank || !deposit( centre, -q.signedM3, {}, q.charge ) )
					return {};
				return q;
			}
			const auto& c = s.cell[i];
			const auto old = c.totalM;
			const double limited = std::min( q.signedM3, std::max( 0., old - c.holdM ) * area );
			if ( !( limited > 0. ) )
				return {};
			double now = old - limited / area;
			if ( s.bank ) {
				auto p = s.bank.pools[i];
				q.charge = p.extract( limited );
				now = p.volume() / area;
				if ( !( q.charge.massKg > 0. && now < old ) )
					return {};
				s.bank.ledger.drained += q.charge;
				s.bank.inventoryHash ^= s.bank.update( i, p );
			}
			if ( !( now < old ) )
				return {};
			const double moved = area * ( old - now );
			if ( !s.tiles.empty() ) {
				auto& t = s.tiles[i];
				auto l = t.surface.pitchM();
				auto v = t.surface.film[region].depthM * double( l ) * l;
				if ( v > 0 ) {
					const double fraction = std::clamp( moved / v, 0., 1. );
					t.sediment.drain( region, fraction );
					t.gas.remove( region, fraction );
				}
			}
			q.signedM3 = std::min( limited, moved );
			s.ledger.changeM3 += q.signedM3 - moved;
			s.ledger.drainedM3 += q.signedM3;
			replaceColumn( s, i, now, street_film::velocity( s.output[i] ), &centre );
			return q;
		};
		s.ducts.service( drains, g, dt, area, f.weirDischarge, f.orificeDischarge, read, issue );
	}

public:
	std::span<const drainage::Aperture> intakes() const { return state().ducts.intakes(); }
	const drainage::Balance& drainageBalance() const { return state().ducts.account(); }
	// A paid falling parcel already carries mass and enthalpy. It has no
	// share of sky rainfall and never enters pressure storage twice.
	template <drainage::GrateReceiver Sink>
	std::optional<drainage::GrateReceipt> arrive( uint32_t port, V3 surfaceCm, double thicknessCm,
												  const drainage::GrateStrike& p, Sink& sink ) {
		auto& s = state();
		const int i = locate( surfaceCm );
		if ( !s.attached || !s.bank || i < 0 || !s.cell[i].valid() )
			return {};
		const auto* row = s.ducts.at( port );
		if ( !row )
			return {};
		const auto& q = p.water;
		if ( !( p.volumeM3 > 0. && p.volumeM3 < 1. && q.massKg > 0. && q.saltKg >= 0. &&
				q.saltKg <= liquids::enthalpy::maxSalt * q.massKg * ( 1. + 2.e-14 ) &&
				std::isfinite( q.massKg + q.saltKg + q.enthalpyJ ) ) )
			return {};
		verifyDestination<Sink>( s );
		const auto& c = s.cell[i];
		const double layer = std::max( 0., c.totalM - c.holdM );
		if ( layer > 0. && c.bedM + layer >= row->sillM )
			return drainage::GrateReceipt{ surfaceCm };
		const auto phase = liquids::advance( *s.bank.source.solvent, s.bank.source.pressurePa, q );
		if ( phase.phase.iceKg > 0. || phase.vaporKg > 0. || phase.rejectedJ != 0. )
			return drainage::GrateReceipt{ surfaceCm };
		auto out = s.ducts.admit( port, i, s.originCm, surfaceCm, thicknessCm, p, sink );
		if ( out.throughM3 > 0. ) {
			s.bank.ledger.drip += out.passed;
			s.bank.ledger.drained += out.passed;
			s.ledger.dripM3 += out.throughM3;
			s.ledger.drainedM3 += out.throughM3;
		}
		return out;
	}
	bool wakeDrain( uint32_t id ) {
		auto& s = state();
		return s.ducts.wake( id, [&]( int i ) {
			mark( s.moving, i );
			s.active = true;
		} );
	}
	bool cover( const drainage::Cover& c ) {
		auto& map = state().ducts;
		const auto old = map.covered( c.id );
		const auto version = map.revision();
		if ( !map.cover( c ) )
			return false;
		if ( map.revision() != version ) {
			wakeDrain( c.portId );
			if ( old && old != c.portId )
				wakeDrain( old );
		}
		return true;
	}
	bool uncover( uint64_t id ) {
		auto& map = state().ducts;
		const auto port = map.covered( id );
		if ( !map.uncover( id ) )
			return false;
		wakeDrain( port );
		return true;
	}
	bool sediment( uint32_t id, const drainage::Solid& item ) {
		if ( !state().ducts.sediment( id, item ) )
			return false;
		wakeDrain( id );
		return true;
	}
	template <drainage::Receiver Drainway> void flush( Drainway& drains ) { join( Serial{}, drains ); }
	template <class Batch, drainage::Receiver Drainway> void step( const Batch& run, Drainway& drains ) {
		if ( !needsStep() )
			return;
		auto& s = state();
		verifyDestination<Drainway>( s );
		if ( !s.elapsed && !s.ducts.intakes().empty() )
			s.scheduled = drainage::destination<Drainway>;
		if ( s.rate.rainMps > 0. && s.intercepted.size() > 1 )
			intercept( s, drains );
		s.pending += s.rate;
		if ( !s.tiles.empty() ) {
			s.skyfall.appendTick( s.now );
			++s.interval;
		}
		if ( s.bank ) {
			s.bank.pending += s.bank.rain;
			s.bank.atmosphere.append();
		}
		if ( ++s.elapsed >= intervals )
			join( run, drains );
	}
	template <class Batch> void step( const Batch& run ) {
		drainage::Direct out;
		step( run, out );
	}
	void step() { step( Serial{} ); }
	pavement::Transport transport() const {
		const auto& s = state();
		auto accounts = s.left;
		for ( const auto& t : s.tiles )
			accounts.count( t, false );
		return accounts;
	}
	Balance balance() const {
		auto receipt = state().ledger;
		for ( const auto& c : state().cell ) {
			receipt.storedM3 += c.totalM * area;
			receipt.mobileM3 += std::max( 0., c.totalM - c.holdM ) * area;
			receipt.poreM3 +=
				std::max( 0., std::min( { .001 * double( c.poreMm ), c.totalM, double( c.holdM ) } ) ) * area;
		}
		return receipt;
	}
	// A new arrival can have a different mineral UUID from both solids
	// at this point. No contact identity is assigned to loose grains.
	std::optional<SurfaceGrains> surfaceGrains( V3 absoluteCm, Uuid material ) const {
		const auto& s = state();
		if ( !s.attached || s.tiles.empty() || !material || !resources::Fabric::find( material ) )
			return {};
		const V3 local = absoluteCm - s.originCm;
		const int i = locate( local );
		if ( i < 0 || !s.tiles[i].live() )
			return {};
		const auto& tile = s.tiles[i];
		const int k = localSite( s, i, local ), n = tile.surface.n;
		const double width = tile.surface.pitchM();
		auto p = floorCorner( s, i ) + float( 100. * width ) * V2{ float( k % n ) + .5f, float( k / n ) + .5f };
		return SurfaceGrains{ material, V3{ p.x, p.y, measuredBed( s, i, k, p ) }, width * width,
							  tile.sediment.read( k, material ) };
	}
	std::optional<SurfaceHistory> surfaceHistory( V3 absoluteCm, uint64_t key, Uuid material ) const {
		const auto& s = state();
		V3 local = absoluteCm - s.originCm;
		const int i = locate( local );
		if ( i < 0 || s.tiles.empty() || !s.tiles[i].live() )
			return {};
		const auto land = fabrication::paving( absoluteCm.xy );
		if ( !( ( land.body.id == key && material == land.body.material ) ||
				( land.deposit.thicknessM > 0 && land.deposit.id == key &&
				  material == land.deposit.material ) ) )
			return {};

		const auto& tile = s.tiles[i];
		const int k = localSite( s, i, local );
		absoluteCm.z = measuredBed( s, i, k, absoluteCm.xy );
		const pavement::Receiver pair{ land.body.id, land.deposit.id, land.body.material,
									   land.deposit.material };
		return tile.bed.inspect( k, absoluteCm, pair, key, material, tile.surface.film[k].skin.rho );
	}

	street_film::Sample sample( V3 localCm ) const {
		const auto& s = state();
		if ( !s.attached )
			return {};
		if ( !s.tiles.empty() ) {
			const int i = locate( localCm );
			if ( i < 0 || !s.tiles[i].live() )
				return {};
			const auto z = measuredBed( s, i, localSite( s, i, localCm ), s.originCm.xy + localCm.xy );
			return street_film::readFilmAt( s.output.data(), header(), localCm, z );
		}
		return street_film::readFilm( s.output.data(), header(), localCm );
	}
	// Elapsed physical time since the most recent hydraulic exchange.
	// The screen reads it independently of pose sampling or render cadence.
	float ageSeconds() const { return float( state().elapsed ) / SimulationHz; }
	float surfaceGravityMps2() const { return state().launchedMps2; }
	uint64_t revision() const { return state().revision; }
	size_t words() const { return state().attached ? 1 + state().output.size() : 1; }
	size_t pack( std::span<V4> dst, V3 renderOffsetCm = {} ) const {
		const auto& s = state();
		if ( dst.empty() || !( simd_length_squared( renderOffsetCm ) < 1.e14f ) )
			return 0;
		if ( !s.attached ) {
			dst[0] = V4{};
			return 1;
		}
		if ( dst.size() < words() )
			return 0;
		dst[0] = header( renderOffsetCm );
		std::memcpy( dst.data() + 1, s.output.data(), s.output.size() * sizeof( V4 ) );
		return words();
	}
	uint64_t digest() const {
		const auto& s = state();
		uint64_t h = fold( s.sceneHash, s.cellHash );
		if ( !s.tiles.empty() )
			for ( const auto& t : s.tiles )
				if ( t.live() )
					h = fold( h, t.fingerprint );
		if ( const auto key = s.ducts.digest() )
			h = fold( h, key );
		for ( auto v : field.base->uuid.bytes )
			h = fold( h, v );
		const auto real = [&]( float v ) { h = fold( h, std::bit_cast<uint32_t>( v ) ); };
		const auto wide = [&]( double v ) { h = fold( h, std::bit_cast<uint64_t>( v ) ); };
		real( s.originCm.x );
		real( s.originCm.y );
		h = fold( h, s.elapsed );
		if ( s.elapsed )
			for ( size_t k = 1; k < s.intercepted.size(); ++k ) {
				const auto& e = s.intercepted[k];
				if ( e.signedM3 > 0. ) {
					h = fold( h, k );
					wide( e.signedM3 );
					wide( e.charge.massKg );
					wide( e.charge.saltKg );
					wide( e.charge.enthalpyJ );
				}
			}
		if ( s.scheduled == drainage::Destination::Mounted )
			h = fold( h, 0x6d6f756e746564ull );
		h = fold( h, s.attached );
		h = fold( h, s.active );
		h = fold( h, s.forcingChanged );
		if ( s.active )
			for ( auto bits : s.moving )
				h = fold( h, bits );
		for ( const auto& r : { s.rate, s.pending } ) {
			wide( r.rainMps );
			wide( r.dryMps );
			wide( r.stillDryMps );
			real( r.stress.x );
			real( r.stress.y );
			real( r.lateral.x );
			real( r.lateral.y );
			real( r.gravity );
		}
		const auto& b = s.ledger;
		if ( s.clock == pavement::storm::Clock::Forecast ) {
			wide( s.before.rainM3 );
			wide( s.before.bypassM3 );
			wide( s.before.vaporM3 );
			wide( s.before.excessM3 );
			wide( s.before.initialM3 );
		}
		wide( b.initialM3 );
		wide( b.dripM3 );
		if ( b.ejectedM3 )
			wide( b.ejectedM3 );
		wide( b.incidentM3 );
		wide( b.infiltratedM3 );
		wide( b.evaporatedM3 );
		wide( b.drainedM3 );
		wide( b.overflowM3 );
		if ( s.bank ) {
			h = fold( h, s.bank.inventoryHash );
			for ( auto v : s.bank.source.fill->uuid.bytes )
				h = fold( h, v );
			const auto& a = s.bank.ledger;
			for ( const auto& charge : { a.initial, a.incident, a.drip, a.infiltrated, a.drained, a.overflow,
										 a.departed, a.ejected, s.bank.rain, s.bank.pending } ) {
				wide( charge.massKg );
				wide( charge.saltKg );
				wide( charge.enthalpyJ );
			}
			wide( a.vaporKg );
			wide( a.vaporJ );
			wide( a.heatJ );
			wide( a.rejectedJ );
			wide( b.changeM3 );
			const auto exposure = [&]( const street_film::Air& r ) {
				wide( r.air.kelvin );
				wide( r.air.pressurePa );
				wide( r.air.waterPa );
				wide( r.air.densityKgM3 );
				real( r.wind.x );
				real( r.wind.y );
			};
			exposure( s.bank.atmosphere.now );
			for ( unsigned j = 0; j < s.bank.atmosphere.size; ++j ) {
				const auto& pulse = s.bank.atmosphere.data[j];
				exposure( pulse.air );
				h = fold( h, pulse.steps );
			}
		}
		wide( b.departedM3 );
		return h;
	}
};
} // namespace orra::physics
