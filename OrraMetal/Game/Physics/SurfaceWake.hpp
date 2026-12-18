#pragma once
#include "Game/Physics/RainLanding.hpp"
#include "Game/Physics/PavementFlow.hpp"
#include <vector>

namespace orra::physics::pavement {
// Entrained air and surface bubbles move with the same signed parcel
// as the liquid. Air volumes here are per unit of projected area.
// No moisture is added when a bubble is formed or removed.
struct Aeration {
	using Gas = interface_air::Gas;
	std::vector<Gas> at;
	double captured{}, vented{}, drained{};
	double impactJm2{}, outgoingJm2{}, surfaceJm2{}, heatJm2{};
	bool active = false;
	double gasM() const {
		double s = 0;
		for ( auto& a : at )
			s += a.volume();
		return s;
	}
	void remove( unsigned k, double portion ) {
		if ( at.empty() )
			return;
		auto& a = at[k];
		drained += a.volume() * portion;
		a = a.fraction( 1. - portion );
	}
	float show( unsigned k, double wet ) const {
		return wet > 0 && !at.empty() ? float( at[k].coverage( wet ) / wet ) : 0.f;
	}
	// The transient array is a second store until all old sources have
	// been read. At most one preparation and commit per accepted liquid
	// step. Surface state outside a moving front is unchanged.
	std::vector<Gas> prior;
	void prepare() {
		if ( !active )
			return;
		prior.swap( at );
		at.assign( prior.size(), {} );
		active = false;
	}
	void scatter( Block const& v, const Block* w, const Block* s, Aeration* west, Aeration* east,
				  Aeration* south, Aeration* north, double dt ) {
		const auto n = v.n;
		for ( int i = 0; i < int( prior.size() ); i++ ) {
			const auto& a = prior[i];
			if ( !( a.volume() > 0 ) )
				continue;
			const int x = i % n, y = i / n;
			const auto in = v.incoming( x, y, w, s ), out = v.next[i];
			const double h = v.film[i].depthM;
			const double scale = h > 0 ? dt / ( v.pitchM() * h ) : 0.;
			double remaining = 1.;
			auto send = [&]( Aeration* to, int j, float q ) {
				if ( !( q > 0 && to ) )
					return;
				const auto fraction = std::min( remaining, q * scale );
				if ( !( fraction > 0 ) )
					return;
				remaining -= fraction;
				if ( to->at.empty() )
					to->at.resize( v.film.size() );
				to->at[j].add( a.fraction( fraction ) );
				to->active = true;
			};
			if ( x )
				send( this, i - 1, -in.x );
			else
				send( west, i + n - 1, -in.x );
			if ( x + 1 < n )
				send( this, i + 1, out.x );
			else
				send( east, i + 1 - n, out.x );
			if ( y )
				send( this, i - n, -in.y );
			else
				send( south, x + n * ( n - 1 ), -in.y );
			if ( y + 1 < n )
				send( this, i + n, out.y );
			else
				send( north, x, out.y );
			if ( remaining > 0 ) {
				at[i].add( a.fraction( remaining ) );
				active = true;
			}
		}
		prior.clear();
	}
	void advance( int i, const Site& a, wetting::Fluid f, double g, double dt, const Shower& r,
				  double evaporationMps ) {
		if ( at.empty() || !( at[i].volume() > 0 ) )
			return;
		vented += at[i].advance( f, a.depthM, a.covered, g, r.airKgM3, dt, evaporationMps, a.sky * r.stressPa,
								 r.capture.capMobilitySeconds );
	}
	void admit( int i, int size, Site& a, const RainShare& q ) {
		if ( !( q.receivedM > 0 ) )
			return;
		impactJm2 += q.normalJm2;
		if ( !( a.depthM > 0 && a.covered > 0 ) ) {
			heatJm2 += q.normalJm2;
			return;
		}
		surfaceJm2 += q.surfaceJm2;
		outgoingJm2 += q.outgoingJm2;
		heatJm2 += q.lostJm2;
		if ( q.gas.metres > 0 ) {
			if ( at.empty() )
				at.resize( size );
			at[i].immersed.add( q.gas );
			captured += q.gas.metres;
			active = true;
		}
		const auto ratio = std::min( 1., a.depthM / q.receivedM );
		a.pending += float( ratio ) * q.arrivingM2s;
		a.radialJm2 += float( q.outgoingJm2 );
	}
};
} // namespace orra::physics::pavement
