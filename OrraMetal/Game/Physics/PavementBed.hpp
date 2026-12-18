#pragma once
#include "Game/Physics/HydraulicLining.hpp"
#include "Game/Physics/PavementSediment.hpp"
#include "Game/Environment/BuildingSkin.hpp"
#include "Game/Physics/PavementLocator.hpp"
#include <cmath>
#include <memory>
#include <limits>

// Clipped court paving. Segments store projected contact area on the
// paired substrate and deposit. Transient water belongs to the film,
// while the solid identity follows the placed body through rebases.
namespace orra::physics::pavement {
struct Receiver {
	uint64_t support{}, cover{};
	Uuid baseMatter{}, coverMatter{};
	bool operator==( const Receiver& ) const = default;
};
struct Finish {
	wetting::Wearing base{}, top{};
};
struct Footprint {
	Receiver receiver{};
	wetting::Lining bond{};
	double areaFraction{};
	Profile outline{};
	Finish wear;
};
struct History {
	wetting::Absorbed liquid{};
	wetting::Memory base{}, top{};
	float coatKgM2{};
	// The forcing is consumed once by accept. Keep that pressure for
	// readback, even after the solver has cleared the incoming load.
	float acceptedPa{};
	double held() const { return liquid.amount() + coatKgM2; }
	// The mean water per footprint stays authoritative. These four
	// numbers retain the difference in pore and coat loading between
	// the lower part of the footprint and the part above the last
	// moving waterline. A uniform direct shower can reach both.
	struct Front {
		float fraction{}, base{}, loose{}, coat{};
	};
	Front front{};
	template <class Intake>
	wetting::SurfaceResponse receive( double fraction, double standing, double rain, double retain,
									  double densityKgM3, Intake&& take ) {
		const auto a = double( front.fraction );
		const auto b = fraction > 0. && fraction < 1. ? fraction : a;
		if ( !( b > 0. && b < 1. ) ) {
			front = {};
			return take( liquid, held() * retain + rain + ( fraction > 0. ? standing : 0. ) );
		}
		// Remap by overlap in order of bed elevation. During a rise the
		// upper mean stays fixed and only the lower mean is diluted.
		// A retreat is the other way round. Do not restart absorption
		// at every tick of a persistent puddle.
		const double share = b > a ? a / b : ( 1. - a ) / ( 1. - b );
		struct Levels {
			double low, high;
		};
		const auto split = [&]( double mean, double jump ) {
			const auto delta = std::clamp( share * jump, -mean / ( 1. - b ), mean / b );
			return Levels{ std::max( 0., mean + ( 1. - b ) * delta ), std::max( 0., mean - b * delta ) };
		};
		const auto rock = split( liquid.baseKgM2, front.base );
		const auto skin = split( liquid.coverKgM2, front.loose );
		const auto film = split( coatKgM2, front.coat );
		wetting::Absorbed low{ float( rock.low ), float( skin.low ) },
			high{ float( rock.high ), float( skin.high ) };
		const auto lower =
			take( low, ( rock.low + skin.low + film.low ) * retain + rain + ( fraction > 0. ? standing : 0. ) );
		const auto upper = take( high, ( rock.high + skin.high + film.high ) * retain + rain +
										   ( fraction == 1. ? standing : 0. ) );
		const auto mean = [&]( float x, float y ) { return float( b * x + ( 1. - b ) * y ); };
		liquid = { mean( low.baseKgM2, high.baseKgM2 ), mean( low.coverKgM2, high.coverKgM2 ) };
		front = { float( b ), low.baseKgM2 - high.baseKgM2, low.coverKgM2 - high.coverKgM2,
				  float( ( lower.coat - upper.coat ) * densityKgM3 ) };
		if ( !( front.base || front.loose || front.coat ) )
			front = {};
		wetting::SurfaceResponse total{};
		total.add( lower, b );
		total.add( upper, 1. - b );
		return total;
	}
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
			Finish wear{};
			double weight{};
			Cut geometry{};
			wetting::Lining wet{};
		};
		std::vector<std::vector<Root>> portion;
		Grid ground;
		RainBed::Draft draft;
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
		template <class At> void facet( V3 u, V3 v, V3 w, const At& at, bool capture = false ) {
			std::array<uint32_t, 3> indices{};
			if ( capture )
				indices = { draft.add( u ), draft.add( v ), draft.add( w ) };
			ground.raster( u, v, w, [&]( int k, const Polygon& q, double area ) {
				if ( capture )
					draft.include( k, indices );
				const auto placed = at( centroid( q ) );
				const Receiver key{ placed.body.id, placed.deposit.id, placed.body.material,
									placed.deposit.material };
				auto& list = portion[k];
				auto it =
					std::find_if( list.begin(), list.end(), [&]( const Root& e ) { return e.key == key; } );
				if ( it == list.end() ) {
					list.push_back(
						{ key,
						  { wetting::Wearing::from( placed.body.data ),
							placed.deposit.thicknessM > 0 ? wetting::Wearing::from( placed.deposit.data )
														  : wetting::Wearing{} } } );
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
		void survey( V2 lowCm, RainBed* out = nullptr ) {
			if ( out )
				draft.clear( unsigned( ground.n ) );
			clear();
			street::paviors::visit( lowCm, [&]( V3 a, V3 b, V3 c ) {
				facet( a, b, c, [&]( V2 p ) { return fabrication::paving( lowCm + p ); }, out != nullptr );
			} );
			ground.seal();
			if ( out )
				out->bind( draft );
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
			// Contacts subdivide the same projected footprint used by the
			// storage integral. Validate gross coverage against the design
			// pitch before dividing by measured, positive clipped areas.
			const double nominalCm2 = r.ground.pitch * r.ground.pitch;
			double clippedCm2 = 0.;
			for ( const auto& part : list ) {
				if ( !( part.weight >= 1. / std::numeric_limits<float>::max() &&
						std::isfinite( part.weight ) ) )
					throw std::domain_error( "Invalid projected contact area" );
				clippedCm2 += part.weight;
			}
			if ( !( std::abs( clippedCm2 / nominalCm2 - 1. ) < 1.e-5 ) )
				throw std::domain_error( "Unpaired solid and hydraulic footprint" );
			for ( const auto& part : list ) {
				wetting::Lining wet{};
				const float inv = float( 1. / part.weight );
				const auto w = part.weight / clippedCm2;
				if ( !( w > 0. && w <= 1. ) )
					throw std::domain_error( "Invalid projected contact fraction" );
				Raster::accumulate( wet.support, part.wet.support, inv );
				Raster::accumulate( wet.loose, part.wet.loose, inv );
				const auto threshold =
					list.size() > 1 ? part.geometry.compile( partitions, part.weight, cuts ) : Profile{};
				contacts.push_back( { part.key, wet, w, threshold, part.wear } );
			}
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
	// Distribute to the portions which were actually wet in the
	// old time slice. A shadow on a dry face receives no paid work.
	// Both pressure and shear are per unit of projected surface.
	void circulate( int k, const Site& a, SupportLoad work, wetting::Fluid f, double g, double dt,
					Sediment& fines ) {
		const auto lo = first[k], hi = first[k + 1];
		const bool loaded = work.workJm2 > 0.;
		if ( !loaded && !( a.depthM > 0 ) && !( a.skin.gaugePa > 0 ) && !fines.first[k] )
			return;
		const double external = std::max( 0., double( a.skin.gaugePa ) );
		// Integrate each placed patch around its own wetted portion. The
		// depth over a joint may be quite different from that over the
		// crown of the stone, even when they share one free surface.
		const auto filled = [&]( const Footprint& x ) -> Filled {
			return a.covered > 0 && x.outline.size ? x.outline.at( partitions, a.headM )
												   : Filled{ a.depthM, a.covered };
		};
		Filled piece[4];
		double wetted = 0.;
		for ( unsigned j = lo; j < hi; ++j ) {
			const auto q = filled( contacts[j] );
			if ( j - lo < 4 )
				piece[j - lo] = q;
			wetted += contacts[j].areaFraction * q.fraction;
		}
		const auto stress = wetted > 0 && dt > 0 ? simd_length( work.impulseNsM2 ) / ( wetted * dt ) : 0.;
		const double spare = fines.first[k]
								 ? fines.process( k, f, g, a.depthM, a.covered, stress, work.workJm2, dt )
								 : work.workJm2;
		for ( unsigned j = lo; j < hi; ++j ) {
			auto& h = phases[j];
			const auto& p = contacts[j];
			const auto q = j - lo < 4 ? piece[j - lo] : filled( p );
			const auto part = q.fraction;
			const double normal =
				external + ( part > 0 ? g * f.densityKgM3 * std::max( 0., q.meanM ) / part : 0. );
			// Quasistatic liquid pressure crosses a thin stationary deposit.
			// It leaves a compressive record in the supporting body. The
			// tangential impulse and dissipated work are still divided once.
			h.base.peakPa = std::max( h.base.peakPa, float( normal ) );
			if ( p.bond.loose.kgM2 > h.top.lossKgM2 )
				h.top.peakPa = std::max( h.top.peakPa, float( normal ) );
			if ( !( part > 0 && wetted > 0 && spare > 0 ) )
				continue;
			const double ratio = part / wetted;
			const auto expose = [&]( wetting::Memory& state, const wetting::SolidContact& bond,
									 const wetting::Wearing& matter, Uuid key, double fraction ) {
				if ( !( bond.kgM2 > 0 && fraction > 0 ) )
					return;
				const double share = ratio * fraction;
				const wetting::Load push{ float( share ) * work.impulseNsM2, spare * share, normal };
				auto change = state.receive( matter, bond.kgM2, bond.failureJm2, push, part * fraction, dt );
				if ( change.massKgM2 > 0 ) {
					auto grains = matter.grain( bond.failureJm2 / double( bond.kgM2 ) );
					fines.release( k, key, grains, p.areaFraction * change.massKgM2 );
				}
			};
			const double cover = h.top.remaining( p.bond.loose.kgM2 );
			expose( h.top, p.bond.loose, p.wear.top, p.receiver.coverMatter, cover );
			expose( h.base, p.bond.support, p.wear.base, p.receiver.baseMatter, 1. - cover );
		}
	}
	std::optional<SurfaceHistory> inspect( int k, V3 p, const Receiver& pair, uint64_t key,
										   const Uuid& material, double densityKgM3 ) const {
		if ( k < 0 || size_t( k ) + 1 >= first.size() || !key ||
			 !( densityKgM3 > 0. && std::isfinite( densityKgM3 ) ) )
			return {};
		for ( unsigned j = first[k]; j < first[k + 1]; ++j ) {
			const auto& part = contacts[j];
			const auto& r = part.receiver;
			if ( !( r == pair ) )
				continue;
			const auto& h = phases[j];
			const bool body = r.support == key && material == r.baseMatter;
			if ( !body && !( r.cover == key && material == r.coverMatter && part.bond.loose.kgM2 > 0 ) )
				return {};
			const auto& memory = body ? h.base : h.top;
			const auto& bond = body ? part.bond.support : part.bond.loose;
			auto out = memory.at( key, material, p, body ? part.wear.base : part.wear.top, bond.kgM2 );
			if ( bond.kgM2 > 0. )
				out.stock = SurfaceStock{ bond.kgM2, std::max( 0., double( bond.kgM2 ) - memory.lossKgM2 ),
										  part.areaFraction };
			const double capacity =
				bond.capacityKgM2( densityKgM3, memory.remaining( bond.kgM2 ), h.acceptedPa );
			if ( capacity > 0. ) {
				out.pore = PoreContent{ body ? h.liquid.baseKgM2 : h.liquid.coverKgM2, capacity, densityKgM3 };
				out.saturation = out.pore->fraction();
			}
			return out;
		}
		return {};
	}
	// All parts see the same rainfall per exposed area. During recession
	// pore water is drawn last. Mobile water can enter dry solids only
	// where the free surface reaches them, or during direct delivery.
	wetting::SurfaceResponse accept( int k, Block& block, wetting::InterfaceScale scale, wetting::Fluid f,
									 double totalM, double dt, double directM, double creditM = 0. ) {
		auto& p = block.film[k];
		const auto from = first[k], to = first[k + 1];
		const double old = storedKgM2( k );
		const double free = std::max( 0., totalM - old / f.densityKgM3 );
		const double rain = std::min( free, directM );
		const double mobile = free - rain;
		const double retain = old > 0 ? std::min( totalM / old, 1. / f.densityKgM3 ) : 0.;
		// The face solve has already moved mobile water. The previous
		// published level belongs only to the old pressure and shear pass.
		// Invert this site's new mobile volume against the same cut bed;
		// direct rain reaches its source area independently of that head.
		const bool shared = mobile > 0. && to > from + 1;
		const auto line =
			mobile > 0. ? block.mesh.patches[k].bed.surface( block.mesh.storage, mobile ) : Surface{};
		const auto wet = [&]( const Footprint& x ) { return x.outline.at( partitions, line.levelM ).fraction; };
		double connected = shared ? 0. : line.coverage;
		double fraction[4];
		if ( shared )
			for ( unsigned i = from; i < to; ++i ) {
				const double q = wet( contacts[i] );
				if ( i - from < 4 )
					fraction[i - from] = q;
				connected += contacts[i].areaFraction * q;
			}
		const double offer = connected > 0. ? mobile / connected : 0.;
		wetting::SurfaceResponse result{};
		for ( unsigned i = from; i < to; i++ ) {
			auto& prior = phases[i];
			const auto& bed = contacts[i];
			const auto reached = shared ? ( i - from < 4 ? fraction[i - from] : wet( bed ) ) : line.coverage;
			const double left = prior.base.remaining( bed.bond.support.kgM2 ),
						 loose = prior.top.remaining( bed.bond.loose.kgM2 );
			auto part = prior.receive( reached, offer, rain, retain, f.densityKgM3,
									   [&]( wetting::Absorbed& pores, double available ) {
										   return pores.respond( bed.bond, scale, f, available, dt, creditM,
																 p.skin.gaugePa, left, loose );
									   } );
			prior.acceptedPa = p.skin.gaugePa;
			prior.base.moisture( prior.liquid.baseKgM2,
								 bed.bond.support.capacityKgM2( f.densityKgM3, left, prior.acceptedPa ) );
			prior.top.moisture( prior.liquid.coverKgM2,
								bed.bond.loose.capacityKgM2( f.densityKgM3, loose, prior.acceptedPa ) );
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
