#pragma once
#include "Game/Physics/LiquidStorage.hpp"
#include "Game/Physics/GasTransfer.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/RainTemperature.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::physics::street_film {
using liquids::Charge;
using liquids::Exchange;
using liquids::Phase;
using liquids::storage::materialize;
using liquids::storage::Pool;
using liquids::storage::Resolution;
using liquids::storage::sameCharge;
using liquids::storage::scaled;
using liquids::storage::Source;
// Extensive balances in SI. Volume is a derived quantity when density or
// phase changes. Rejected heat is signed and belongs to the sender.
struct Accounts {
	Charge initial{}, incident{}, drip{}, infiltrated{}, drained{}, overflow{}, departed{}, ejected{}, stored{};
	double vaporKg{}, vaporJ{}, heatJ{}, rejectedJ{}, iceKg{};
	Charge residual() const {
		auto q = initial;
		q += incident;
		q += drip;
		for ( const auto& out : { infiltrated, drained, overflow, departed, ejected, stored } )
			q += scaled( out, -1. );
		q.massKg -= vaporKg;
		q.enthalpyJ += heatJ - vaporJ - rejectedJ;
		return q;
	}
	void add( const Accounts& b ) {
		initial += b.initial;
		incident += b.incident;
		drip += b.drip;
		infiltrated += b.infiltrated;
		drained += b.drained;
		overflow += b.overflow;
		departed += b.departed;
		ejected += b.ejected;
		vaporKg += b.vaporKg;
		vaporJ += b.vaporJ;
		heatJ += b.heatJ;
		rejectedJ += b.rejectedJ;
	}
	void exhaust( const Exchange& result ) {
		vaporKg += result.vaporKg;
		vaporJ += result.vaporJ;
		rejectedJ += result.rejectedJ;
	}
};
// Exact memoization is local to one owner row and hydraulic join. Rain
// often supplies many identical inputs. Different charges never share
// a curve evaluation by putting temperatures in a coarse bin.
struct RowCache {
	struct Item {
		Charge input{};
		double demand{}, heat{};
		Resolution reply{};
	};
	std::array<Item, 8> entries{};
	Resolution solve( const liquids::Profile& p, double pa, Charge q, double demand = 0., double heat = 0. ) {
		if ( !q.massKg && !q.saltKg && !q.enthalpyJ )
			return { {}, 0., 0., heat };
		const auto bits = std::bit_cast<uint64_t>( q.massKg ) ^
						  std::rotl( std::bit_cast<uint64_t>( q.enthalpyJ ), 17 ) ^
						  std::rotl( std::bit_cast<uint64_t>( demand ), 39 ) ^ std::bit_cast<uint64_t>( heat );
		auto& r = entries[( bits * 0x9e3779b97f4a7c15ull ) >> 61];
		if ( !sameCharge( r.input, q ) || r.demand != demand || r.heat != heat ) {
			const auto x =
				demand > 0. ? liquids::evaporate( p, pa, q, demand, heat ) : liquids::advance( p, pa, q, heat );
			r = { q, demand, heat, materialize( p, pa, x ) };
		}
		return r.reply;
	}
};
struct Air {
	gas::Ambient air{};
	V2 wind{};
	bool operator==( const Air& b ) const {
		return air.kelvin == b.air.kelvin && air.pressurePa == b.air.pressurePa &&
			   air.waterPa == b.air.waterPa && air.densityKgM3 == b.air.densityKgM3 &&
			   simd_all( wind == b.wind );
	}
};
struct Climate {
	struct Run {
		Air air{};
		unsigned steps{};
	};
	Air now{};
	std::array<Run, SimulationHz / 15> data{};
	unsigned size{};
	void append() {
		if ( !now.air.kelvin )
			return;
		if ( size && data[size - 1].air == now ) {
			++data[size - 1].steps;
			return;
		}
		if ( size == data.size() )
			throw std::logic_error( "Hydraulic weather interval" );
		data[size++] = { now, 1 };
	}
	gas::Demand contact( const liquids::Profile& profile, const Phase& phase, double lengthM, double areaM2,
						 double open, V2 speed ) const {
		gas::Demand sum{};
		if ( !( areaM2 > 0. ) )
			return sum;
		for ( unsigned k = 0; k < size; ++k ) {
			const auto& q = data[k];
			const auto sample = [&]( double surface, V2 relative ) {
				if ( !( surface > 0. ) )
					return;
				const auto d = gas::demand( profile, phase, q.air.air,
											{ lengthM, surface, simd_length( relative ), gas::Geometry::Film },
											double( q.steps ) / SimulationHz );
				sum.heatJ += d.heatJ;
				sum.evaporationKg += d.evaporationKg;
			};
			sample( areaM2 * open, q.air.wind - speed );
			sample( areaM2 * ( 1. - open ), -speed );
		}
		return sum;
	}
};
struct Bank {
	Source source;
	std::vector<Pool> pools;
	// Joined donor state for each face. Hydraulic workers only write
	// their own cell's inventory and never read a neighbour's live stock.
	std::vector<Charge> donors;
	struct Observation {
		uint64_t epoch{};
		bool watched{};
	};
	std::vector<Observation> observers;
	std::vector<uint64_t> previousWatch;
	uint64_t inventoryHash{};
	static uint64_t hash( int i, Charge q ) {
		if ( !q.massKg )
			return 0;
		uint64_t h = std::bit_cast<uint64_t>( q.massKg );
		h = ( h ^ std::bit_cast<uint64_t>( q.saltKg ) ) * 1099511628211ull;
		h = ( h ^ std::bit_cast<uint64_t>( q.enthalpyJ ) ) * 1099511628211ull;
		return std::rotl( h ^ ( uint64_t( i ) * 0x9e3779b97f4a7c15ull ), i );
	}
	uint64_t update( int i, Pool p ) {
		const auto change = hash( i, pools[i].held ) ^ hash( i, p.held );
		pools[i] = p;
		return change;
	}
	Accounts ledger{};
	Charge rain{}, pending{};
	Climate atmosphere;
	unsigned count() const { return unsigned( pools.size() ); }
	explicit operator bool() const { return bool( source ); }
	void allocate( const Bank& previous, unsigned n ) {
		source = previous.source;
		if ( !source )
			return;
		ledger = previous.ledger;
		rain = previous.rain;
		atmosphere.now = previous.atmosphere.now;
		pools.resize( n );
		donors.resize( n );
		observers.resize( n );
		previousWatch = previous.previousWatch;
	}
	double densityAt( int i, double fallback ) const {
		return source && pools[i].phase.liquidKg > 0. ? pools[i].densityKgM3 : fallback;
	}
	double viscosityAt( int i, double fallback ) const {
		return source && pools[i].phase.liquidKg > 0. ? pools[i].viscosityPaS : fallback;
	}
	// Adjacent liquid halves oppose the same film flow in series.
	// Use the donor alone for a moving wet front.
	float kinematic( int a, int b, float fallback ) const {
		if ( !source )
			return fallback;
		const auto& x = pools[a];
		const auto& y = pools[b];
		const bool l = x.phase.liquidKg > 0., r = y.phase.liquidKg > 0.;
		if ( !l && !r )
			return fallback;
		const double left = l ? x.viscosityPaS / x.densityKgM3 : 0.;
		const double right = r ? y.viscosityPaS / y.densityKgM3 : 0.;
		return float( ( left + right ) / ( l && r ? 2. : 1. ) );
	}
	Accounts balance() const {
		auto result = ledger;
		for ( const auto& p : pools ) {
			result.stored += p.held;
			result.iceKg += p.phase.iceKg;
		}
		return result;
	}
};
} // namespace orra::physics::street_film
