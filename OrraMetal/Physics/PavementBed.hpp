#pragma once
#include "HydraulicLining.hpp"
#include "PavementFlow.hpp"
#include "Environment/BuildingSkin.hpp"
#include "Environment/Paviors.hpp"
#include <cmath>
#include <memory>

// Clipped court paving. Segments store projected contact area on the
// paired substrate and deposit. Transient water belongs to the film,
// while the solid identity follows the placed body through rebases.
namespace orra::physics::pavement {
struct Receiver {
	uint64_t support{}, cover{};
	Uuid baseMatter{}, coverMatter{};
	bool operator==( const Receiver& ) const = default;
};
struct Footprint {
	Receiver receiver{};
	wetting::Lining bond{};
	double areaFraction{};
	Profile outline{};
};
struct History {
	wetting::Absorbed liquid{};
	float coatKgM2{};
	double held() const { return liquid.amount() + coatKgM2; }
};
struct Bed {
	Profile::Store partitions;
	std::vector<Footprint> contacts;
	std::vector<uint32_t> first;
	std::vector<History> phases;
	static V2 centroid( const Polygon& q ) {
		double x = 0, y = 0, t = 0;
		const auto& a = q.v[0];
		for ( int j = 2; j < q.n; j++ ) {
			const auto& b = q.v[j - 1];
			const auto& c = q.v[j];
			const double area = ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x );
			x += ( a.x + b.x + c.x ) * area;
			y += ( a.y + b.y + c.y ) * area;
			t += area;
		}
		return { float( x / ( 3 * t ) ), float( y / ( 3 * t ) ) };
	}
	struct Raster {
		struct Root {
			Receiver key;
			double weight{};
			Cut geometry{};
			wetting::Lining wet{};
		};
		std::vector<std::vector<Root>> portion;
		Grid ground;
		wetting::Fluid reference;
		explicit Raster( int n )
			: portion( n * n ), ground( n ),
			  reference(
				  wetting::Fluid::at( liquids::evaluate( liquids::fresh, 293.15, liquids::atmospherePa ) ) ) {}
		void clear() {
			ground.reset();
			for ( auto& p : portion )
				p.clear();
		}
		static void accumulate( wetting::SolidContact& a, const wetting::SolidContact& b, float w ) {
			a.connectedM += w * b.connectedM;
			a.capillaryM += w * b.capillaryM;
			a.coatM += w * b.coatM;
			a.wick += w * b.wick;
			a.pass += w * b.pass;
			a.roughM += w * b.roughM;
			a.n2 += w * b.n2;
			a.pin += w * b.pin;
			a.kgM2 += w * b.kgM2;
			a.failureJm2 += w * b.failureJm2;
			a.compliancePaInv += w * b.compliancePaInv;
		}
		template <class At> void facet( V3 u, V3 v, V3 w, const At& at ) {
			ground.raster( u, v, w, [&]( int k, const Polygon& q, double area ) {
				const auto placed = at( centroid( q ) );
				const Receiver key{ placed.body.id, placed.deposit.id, placed.body.material,
									placed.deposit.material };
				auto& list = portion[k];
				auto it =
					std::find_if( list.begin(), list.end(), [&]( const Root& e ) { return e.key == key; } );
				if ( it == list.end() ) {
					list.push_back( { key } );
					it = list.end() - 1;
				}
				auto bond = wetting::Lining::from( placed, reference );
				accumulate( it->wet.support, bond.support, float( area ) );
				accumulate( it->wet.loose, bond.loose, float( area ) );
				it->weight += area;
				for ( int j = 2; j < q.n; j++ )
					it->geometry.insert( q.v[0], q.v[j - 1], q.v[j] );
			} );
		}
		void survey( V2 lowCm ) {
			clear();
			street::paviors::visit( lowCm, [&]( V3 a, V3 b, V3 c ) {
				facet( a, b, c, [&]( V2 p ) { return fabrication::paving( lowCm + p ); } );
			} );
			ground.seal();
		}
	};
	void finish( const Raster& r ) {
		first.clear();
		contacts.clear();
		phases.clear();
		partitions.knots.clear();
		std::vector<double> cuts;
		size_t np = 0;
		for ( const auto& p : r.portion )
			np += p.size();
		contacts.reserve( np );
		for ( const auto& list : r.portion ) {
			first.push_back( uint32_t( contacts.size() ) );
			double area = 0;
			for ( const auto& part : list ) {
				wetting::Lining wet{};
				const float inv = float( 1. / part.weight );
				Raster::accumulate( wet.support, part.wet.support, inv );
				Raster::accumulate( wet.loose, part.wet.loose, inv );
				const auto w = part.weight / ( r.ground.pitch * r.ground.pitch );
				const auto threshold =
					list.size() > 1 ? part.geometry.compile( partitions, part.weight, cuts ) : Profile{};
				contacts.push_back( { part.key, wet, w, threshold } );
				area += w;
			}
			if ( !( std::abs( area - 1. ) < 1.e-5 ) )
				throw std::domain_error( "Unpaired solid and hydraulic footprint" );
		}
		first.push_back( uint32_t( contacts.size() ) );
		phases.resize( contacts.size() );
	}
	double storedKgM2( int k ) const {
		double old = 0;
		for ( unsigned i = first[k]; i < first[k + 1]; i++ )
			old += contacts[i].areaFraction * phases[i].held();
		return old;
	}
	// All parts see the same rainfall per exposed area. During recession
	// pore water is drawn last. Mobile water can enter dry solids only
	// where the free surface reaches them, or during direct delivery.
	wetting::SurfaceResponse accept( int k, Site& p, wetting::InterfaceScale scale, wetting::Fluid f,
									 double totalM, double dt, double directM, double creditM = 0. ) {
		const auto from = first[k], to = first[k + 1];
		const double old = storedKgM2( k );
		const double free = std::max( 0., totalM - old / f.densityKgM3 );
		const double rain = std::min( free, directM );
		const double mobile = free - rain;
		const double retain = old > 0 ? std::min( totalM / old, 1. / f.densityKgM3 ) : 0.;
		const auto wet = [&]( const Footprint& x ) {
			return p.depthM > 0 && x.outline.size ? x.outline.at( partitions, p.headM ).fraction : 1.;
		};
		double connected = 0.;
		if ( mobile > 0. && to != from + 1 )
			for ( unsigned i = from; i < to; i++ )
				connected += contacts[i].areaFraction * wet( contacts[i] );
		wetting::SurfaceResponse result{};
		for ( unsigned i = from; i < to; i++ ) {
			auto& prior = phases[i];
			const auto& bed = contacts[i];
			const double wetShare = connected > 0 ? wet( bed ) / connected : 1.;
			const double available = prior.held() * retain + rain + mobile * wetShare;
			auto part = prior.liquid.respond( bed.bond, scale, f, available, dt, creditM, p.skin.gaugePa );
			prior.coatKgM2 = float( part.coat * f.densityKgM3 );
			result.add( part, bed.areaFraction );
		}
		// Return the residual by difference. The single double bulk charge
		// is authoritative even if a float footprint has round-off error.
		result.mobile = std::max( 0., totalM - result.percolated - result.held() );
		p.skin.rho = float( f.densityKgM3 );
		p.skin.nu = float( f.nu() );
		p.skin.sigma = float( f.tensionNm );
		p.skin.n2 = float( result.n2 );
		p.skin.cosSpan = float( result.pin );
		p.skin.asperityM = float( result.roughM );
		return result;
	}
};
} // namespace orra::physics::pavement
