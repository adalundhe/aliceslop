#pragma once
#include "Game/Physics/PavementFlow.hpp"
#include "Game/Physics/SurfaceWork.hpp"
#include "Game/Physics/SurfaceHistory.hpp"
#include "Game/Physics/StreetFilm.h"
#include <array>
#include <numbers>
#include <vector>

namespace orra::physics::pavement {
// Each mobile lot lives on a hydraulic site. Stores are dry mass
// per square metre of projected site. Erosion remains a permanent
// debit to the identified layer, not undone by loose material returning.
struct Particles {
	unsigned site{};
	Uuid material{};
	wetting::Grain kind{};
	double carried{}, settled{};
	// The small-load flux integrator counts expected crossings below
	// the representative grain mass. It is a phase, never more mass.
	std::array<double, 2> travel{};
	unsigned previous{};
	double amount() const { return carried + settled; }
	double quantum( double area ) const {
		const auto d = kind.diameterM;
		return std::numbers::pi / 6. * d * d * d * kind.particleKgM3 / area;
	}
	bool same( const Particles& b ) const {
		return material == b.material && kind.particleKgM3 == b.kind.particleKgM3 &&
			   kind.diameterM == b.kind.diameterM;
	}
	void mix( const Particles& b ) {
		// After release, like grains in one patch share their mass-weighted
		// adhesive and sorting history. Different settling speeds stay apart.
		const auto w = b.amount() / ( amount() + b.amount() );
		auto blend = [w]( double& x, double y ) { x = std::lerp( x, y, w ); };
		blend( kind.criticalPa, b.kind.criticalPa );
		blend( kind.depositPa, b.kind.depositPa );
		blend( kind.specificWorkJkg, b.kind.specificWorkJkg );
		blend( kind.erodeKgM2SPa, b.kind.erodeKgM2SPa );
		carried += b.carried;
		settled += b.settled;
	}
};
struct Sediment {
	static constexpr unsigned capacity = street_film::maximumSide() * street_film::maximumSide();
	std::array<unsigned, capacity> first{};
	std::vector<Particles> stocks, incoming;
	double eroded{}, toGrate{}, exported{};
	GrainLoad read( unsigned k, const Uuid& material ) const {
		GrainLoad result{};
		for ( auto j = first.at( k ); j; j = stocks[j - 1].previous ) {
			const auto& p = stocks[j - 1];
			if ( p.material != material )
				continue;
			const double areaPerKg = 1.5 / ( p.kind.diameterM * p.kind.particleKgM3 );
			result.carriedKgM2 += p.carried;
			result.settledKgM2 += p.settled;
			result.carriedSection += areaPerKg * p.carried;
			result.settledSection += areaPerKg * p.settled;
		}
		return result;
	}
	void merge( Particles lot ) {
		if ( !( lot.amount() > 0 ) )
			return;
		auto& head = first.at( lot.site );
		for ( auto j = head; j; j = stocks[j - 1].previous ) {
			auto& q = stocks[j - 1];
			if ( q.same( lot ) ) {
				q.mix( lot );
				return;
			}
		}
		lot.previous = head;
		stocks.push_back( lot );
		head = unsigned( stocks.size() );
	}
	void release( unsigned k, const Uuid& id, const wetting::Grain& kind, double kgM2 ) {
		if ( !( kgM2 >= 0 && std::isfinite( kgM2 ) && kind.valid() ) )
			throw std::domain_error( "Unfunded grain" );
		merge( { k, id, kind, kgM2 } );
		eroded += kgM2;
	}
	double drain( unsigned k, double fraction ) {
		if ( !( fraction >= 0 && fraction <= 1 ) )
			throw std::domain_error( "Invalid sediment fraction" );
		double m = 0;
		for ( auto j = first.at( k ); j; j = stocks[j - 1].previous ) {
			auto& q = stocks[j - 1];
			double amount = q.carried * fraction;
			q.carried -= amount;
			m += amount;
		}
		toGrate += m;
		return m;
	}
	// Gather after every donor has scattered using its pre-transfer
	// inventory. Volume fractions are computed from the accepted discharge.
	void scatter( const Block& v, const Block* w, const Block* s, Sediment* west, Sediment* east,
				  Sediment* south, Sediment* north, double dt ) {
		const int n = v.n;
		const double side = v.pitchM();
		for ( auto& a : stocks ) {
			const int i = int( a.site ), x = i % n, y = i / n;
			if ( !( a.carried > 0 && v.film[i].depthM > 0 ) )
				continue;
			const auto out = v.next[i], in = v.incoming( x, y, w, s );
			const double scale = dt / ( side * v.film[i].depthM );
			const double denominator =
				std::max( 1., scale * ( double( std::max( 0.f, -in.x ) ) + std::max( 0.f, out.x ) +
										std::max( 0.f, -in.y ) + std::max( 0.f, out.y ) ) );
			const double suspended = a.carried;
			const double parcel = std::min( suspended, a.quantum( side * side ) );
			auto send = [&]( Sediment* to, int index, double flow, int sign ) {
				if ( !( to && flow > 0 && a.carried > 0 ) )
					return;
				double amount = flow * scale / denominator * suspended;
				// A continuum flux far below one grain used to replicate a
				// material at every reachable site. Integrate it until the
				// original grain can cross. A trace smaller than one equivalent
				// grain travels together. No cutoff, deletion or borrowed mass.
				if ( amount < parcel ) {
					double& along = a.travel[std::abs( sign ) - 1];
					const auto dir = sign > 0 ? 1. : -1.;
					along += dir * amount / parcel;
					if ( along * dir < 1. )
						return;
					along -= dir;
					amount = parcel;
				}
				amount = std::min( a.carried, amount );
				to->incoming.push_back( { unsigned( index ), a.material, a.kind, amount } );
				a.carried -= amount;
			};
			if ( x )
				send( this, i - 1, -in.x, -1 );
			else
				send( west, i + n - 1, -in.x, -1 );
			if ( x + 1 < n )
				send( this, i + 1, out.x, 1 );
			else
				send( east, i + 1 - n, out.x, 1 );
			if ( y )
				send( this, i - n, -in.y, -2 );
			else
				send( south, x + n * ( n - 1 ), -in.y, -2 );
			if ( y + 1 < n )
				send( this, i + n, out.y, 2 );
			else
				send( north, x, out.y, 2 );
		}
	}
	void gather() {
		for ( const auto& q : incoming )
			merge( q );
		incoming.clear();
	}
	double process( unsigned k, wetting::Fluid f, double g, double h, double wet, double pa, double work,
					double dt ) {
		double spare = work;
		for ( auto j = first.at( k ); j; j = stocks[j - 1].previous ) {
			auto& a = stocks[j - 1];
			wetting::Stock p{ 0., a.settled, a.carried };
			const auto changed = p.exchange( a.kind, f, g, h, wet, pa, spare, dt );
			a.settled = p.loose;
			a.carried = p.suspended;
			if ( !a.carried )
				a.travel = {};
			spare = std::max( 0., spare - changed.workJm2 );
		}
		return spare;
	}
	void clean() {
		if ( std::erase_if( stocks, []( const auto& a ) { return !a.settled && !a.carried; } ) ) {
			first.fill( 0 );
			unsigned j = 0;
			for ( auto& a : stocks ) {
				a.previous = first[a.site];
				first[a.site] = ++j;
			}
		}
	}
};
} // namespace orra::physics::pavement
