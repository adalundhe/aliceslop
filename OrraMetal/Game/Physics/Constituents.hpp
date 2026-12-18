#pragma once
#include "Game/Physics/BasinTransport.hpp"
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/RainTemperature.hpp"
#include "Game/Physics/LiquidFlux.hpp"
#include <map>
namespace orra::physics::water {
// A hydraulic face carries a signed volume. Its resident contents
// cross with the donor, including sensible heat, salinity and age.
// Only deliveries across a system boundary count as fresh supply.
class Constituents {
	using Map = FluidWorld::Map;
	using Point = FluidWorld::Endpoint;
	using Edge = FluidWorld::FaceTransfer;
	using Flux = FluidWorld::Exchange;
	using Supply = FluidWorld::Supply;
	using Content = basin::Cohort;
	using Profile = liquids::Profile;
	struct Reach {
		Map key{};
		const Profile* profile{};
		int count() const { return key.nx * key.ny; }
	};
	struct Site {
		basin::Column water{};
		double area{}, sky{};
		double arrivedM3{}, suppliedM3{}, evaporatedKg{}, seconds{};
		double gross{}, renewal{}, vapor{};
		double last{};
		V3 position{};
	};
	struct Advection {
		basin::Incoming f{};
		double before{};
		bool queued{};
	};

public:
	struct Quantities {
		liquids::Charge opening{}, in{}, out{};
		double vaporKg{}, vaporJ{}, heatJ{}, rejectedJ{}, solarJ{};
		double precipitationKg{}, dryingKg{}, escapedKg{}, exchangedM3{};
		double signedMassKg() const { return opening.massKg + in.massKg - out.massKg - vaporKg; }
		double signedHeatJ() const {
			return opening.enthalpyJ + in.enthalpyJ - out.enthalpyJ + heatJ - vaporJ - rejectedJ;
		}
	};
	struct Check {
		liquids::Charge held{};
		double volumeM3{}, mobileM3{}, maxMismatch{}, saltError{}, massError{}, energyError{};
		int wet{}, dry{}, solid{};
	};

private:
	std::vector<Reach> channels;
	std::vector<Site> cells;
	std::vector<Advection> faces;
	std::vector<int> touched;
	Quantities q{};
	double now{}, rainK = 293.15;
	bool live{};
	const Reach* channel( uint64_t id ) const {
		const auto it = std::lower_bound( channels.begin(), channels.end(), id,
										  []( auto& g, uint64_t r ) { return g.key.name < r; } );
		return it != channels.end() && it->key.name == id ? &*it : nullptr;
	}
	int slot( uint64_t id, int j ) const {
		const auto* g = channel( id );
		return g && j >= 0 && j < g->count() ? g->key.first + j : -1;
	}
	static double clip( double volume, double stock ) {
		if ( !( stock >= 0 && volume >= 0 && std::isfinite( volume ) ) ||
			 volume > stock + std::max( 1e-14, 1.e-10 * stock ) )
			throw std::domain_error( "Unfunded liquid withdrawal" );
		return std::min( volume, stock );
	}
	static Content take( Site& a, double volume ) {
		auto& c = a.water;
		if ( volume == 0 )
			return {};
		const double given = clip( volume, c.mobileM3 );
		if ( !given )
			return {};
		const double f = given / c.mobileM3;
		const auto released = c.mobile.portion( f );
		c.mobile = c.mobile.portion( 1. - f );
		c.mobileM3 -= given;
		return released;
	}
	static void give( Site& a, const Content& cargo, double volume, bool external ) {
		if ( !( a.area > 0. && volume > 0. && cargo.quantity.massKg > 0. &&
				std::isfinite( volume + cargo.quantity.massKg ) ) )
			throw std::invalid_argument( "Unoccupied or closed hydraulic receipt" );
		a.water.mobile += cargo;
		a.water.mobileM3 += volume;
		a.arrivedM3 += volume;
		if ( external )
			a.suppliedM3 += volume;
	}

public:
	bool bound() const { return live; }
	const Quantities& sums() const { return q; }
	void connect( const FluidWorld& world, double seconds ) {
		if ( !touched.empty() || !tide.empty() )
			throw std::logic_error( "A liquid chart changed during a pressure solve" );
		std::vector<Reach> next;
		size_t size = 0;
		world.inventoryMap( [&]( Map key ) {
			const auto* profile = ::engine::physics::thermo::catalog::find( key.condition.material );
			if ( !profile )
				throw std::domain_error( "Missing mobile composition" );
			next.push_back( { key, profile } );
			size = std::max( size, size_t( key.first + key.nx * key.ny ) );
		} );
		std::vector<Site> active( size );
		std::vector<uint8_t> linked( cells.size(), 0 );
		liquids::Charge addedIn{}, addedOpening{};
		for ( auto& g : next ) {
			const auto& b = g.key;
			const auto* old = channel( b.name );
			const bool copy =
				old && old->key.nx == b.nx && old->key.ny == b.ny && old->key.condition == b.condition;
			for ( int j = 0; j < g.count(); ++j ) {
				const auto h = world.cellAt( b.name, j % b.nx, j / b.nx );
				auto& a = active[b.first + j];
				if ( h.areaM2 <= 0. )
					continue;
				if ( copy ) {
					const size_t priorIndex = size_t( old->key.first + j );
					const auto& prior = cells.at( priorIndex );
					if ( prior.area > 0. ) {
						if ( std::abs( prior.water.mobileM3 - h.mobileM3 ) > 1.e-10 )
							throw std::domain_error( "Unpaid remap of resident water" );
						a = prior;
						linked[priorIndex] = 1;
					}
				}
				if ( !a.area ) {
					a.last = seconds;
					a.water = basin::Column::filled( *g.profile, b.condition.kelvin, b.condition.surfacePa,
													 h.mobileM3, seconds );
					if ( live )
						addedIn += a.water.mobile.quantity;
					else
						addedOpening += a.water.mobile.quantity;
				}
				a.area = h.areaM2;
				a.sky = h.exposedM2;
				a.position = h.supportCm;
			}
		}
		std::vector<Advection> nextFaces( size );
		for ( size_t i = 0; i < cells.size(); ++i )
			if ( !linked[i] && cells[i].area > 0. )
				q.out += cells[i].water.total().quantity;
		q.in += addedIn;
		q.opening += addedOpening;
		now = seconds;
		edgeAt.clear();
		channels.swap( next );
		cells.swap( active );
		faces.swap( nextFaces );
		live = true;
	}
	void interval( double seconds, double precipitationK ) {
		if ( !( seconds >= now && std::isfinite( seconds + precipitationK ) && precipitationK > 0. ) )
			throw std::domain_error( "Invalid mobile weather interval" );
		now = seconds;
		rainK = precipitationK;
	}
	basin::Cohort reserveProvenance( uint64_t id, int j, double m3 ) const {
		const int i = slot( id, j );
		if ( i < 0 || !( m3 > 0. ) )
			return {};
		const auto& c = cells[i].water;
		if ( !( c.mobileM3 > 0. ) || !( c.mobile.quantity.massKg > 0. ) )
			return {};
		return c.mobile.portion( std::min( 1., m3 / c.mobileM3 ) );
	}
	liquids::Portion portion( uint64_t id, int j, double m3 ) const {
		int i = slot( id, j );
		if ( i < 0 || m3 <= 0. )
			return {};
		const auto& c = cells[i].water;
		if ( !c.mobileM3 || !c.mobile.quantity.massKg )
			return {};
		const auto& g = *channel( id );
		return { g.profile, reserveProvenance( id, j, m3 ).quantity, g.key.condition.surfacePa, c.density() };
	}
	const basin::Column& read( uint64_t id, int j ) const { return cells.at( slot( id, j ) ).water; }
	void paid( uint64_t id, int j, const Content& incoming, double volume, bool newWater ) {
		if ( !live || !volume )
			return;
		const int i = slot( id, j );
		if ( i < 0 )
			throw std::logic_error( "Unsurveyed water deposit" );
		give( cells[i], incoming, volume, newWater );
		q.in += incoming.quantity;
	}
	void rain( const Flux& event ) {
		if ( !live )
			return;
		const auto* r = channel( event.reach );
		if ( !r )
			return;
		if ( event.source != Supply::Precipitation || !( event.signedM3 > 0. ) ||
			 !std::isfinite( event.signedM3 ) || !basin::compatible( *r->profile, liquids::fresh ) )
			throw std::invalid_argument( "Unsupported atmospheric composition" );
		auto cargo = Content::stamped( liquids::charge( liquids::fresh, rainK, r->key.condition.surfacePa,
														event.signedM3 * r->key.rainDensityKgM3 ),
									   now );
		if ( event.site >= 0 ) {
			const int i = slot( event.reach, event.site );
			if ( i < 0 )
				throw std::out_of_range( "Precipitation site outside hydraulic reach" );
			give( cells[i], cargo, event.signedM3, true );
		} else {
			double area = 0.;
			for ( int j = 0; j < r->count(); ++j )
				area += cells[r->key.first + j].area;
			if ( !( area > 0. ) )
				return;
			for ( int j = 0; j < r->count(); ++j ) {
				auto& h = cells[r->key.first + j];
				if ( h.area > 0. )
					give( h, cargo.portion( h.area / area ), event.signedM3 * ( h.area / area ), true );
			}
		}
		q.in += cargo.quantity;
		q.precipitationKg += cargo.quantity.massKg;
	}

private:
	Advection& mark( int i ) {
		if ( i < 0 || size_t( i ) >= cells.size() || cells[i].area <= 0. )
			throw std::logic_error( "Motion across an unregistered liquid cell" );
		auto& a = faces[i];
		if ( !a.queued ) {
			a.queued = true;
			touched.push_back( i );
			a.before = cells[i].water.mobileM3;
		}
		return a;
	}
	struct Passage {
		Point lower, upper;
		double flow{};
	};
	// A pressure solve and an imposed head gradient may contribute
	// opposite signs on the very same face. Combine before upwinding.
	std::vector<Passage> tide;
	std::vector<int> edgeAt;
	static size_t key( const Point& a, bool north ) { return 2 * size_t( a.index ) + north; }
	void send( const Point& a, const Point& b, double volume ) {
		if ( !volume )
			return;
		if ( volume < 0. ) {
			send( b, a, -volume );
			return;
		}
		auto& out = mark( a.index );
		auto& in = mark( b.index );
		if ( a.reach != b.reach ) {
			const auto *l = channel( a.reach ), *r = channel( b.reach );
			if ( !l || !r || !basin::compatible( *l->profile, *r->profile ) )
				throw std::domain_error( "Flow across unlike liquid interface" );
		}
		const auto& c = cells[a.index].water;
		if ( !( c.mobileM3 > 0. && c.mobile.quantity.massKg > 0. ) )
			throw std::logic_error( "Unfunded current from a dry cell" );
		const double measured = clip( volume, c.mobileM3 * ( 1. - out.f.leaving ) );
		basin::advect( c, out.f, in.f, measured, c.mobileM3 );
		q.exchangedM3 += measured;
	}

public:
	void carry( const Edge& e ) {
		if ( !live || !e.signedM3 )
			return;
		if ( !tide.empty() && e.lower.index >= 0 ) {
			const auto address = key( e.lower, e.north );
			const int i = address < edgeAt.size() ? edgeAt[address] : -1;
			if ( i >= 0 ) {
				auto& c = tide[i];
				if ( c.upper.index != e.upper.index )
					throw std::logic_error( "Hydraulic face identity changed" );
				c.flow += e.signedM3;
				return;
			}
		}
		send( e.lower, e.upper, e.signedM3 );
	}
	void current( const FluidWorld::CurrentTransfer& f, const auto& upstream ) {
		if ( !live || f.signedM3 == 0. )
			return;
		if ( !f.port ) {
			if ( f.lower.index < 0 || size_t( f.lower.index ) >= cells.size() )
				throw std::logic_error( "Motion across an unregistered liquid cell" );
			if ( edgeAt.empty() )
				edgeAt.resize( 2 * cells.size(), -1 );
			auto& ref = edgeAt.at( key( f.lower, f.north ) );
			if ( ref >= 0 )
				throw std::logic_error( "Repeated passage" );
			ref = int( tide.size() );
			tide.push_back( { f.lower, f.upper, f.signedM3 } );
			return;
		}
		const auto* dest = channel( f.upper.reach );
		if ( !dest || slot( f.upper.reach, f.upper.site ) != f.upper.index )
			throw std::invalid_argument( "Port transfer targets an unknown liquid cell" );
		if ( f.signedM3 > 0. ) {
			const auto a = upstream( f );
			if ( !a || !( a.charge.massKg > 0. && a.densityKgM3 > 0. ) ||
				 !basin::compatible( *a.profile, *dest->profile ) ||
				 std::abs( a.charge.massKg - a.densityKgM3 * f.signedM3 ) > 1e-8 )
				throw std::invalid_argument( "An incoming port requires a measured liquid" );
			auto& local = mark( f.upper.index );
			local.f.add( Content::stamped( a.charge, now ), f.signedM3 );
			cells[f.upper.index].suppliedM3 += f.signedM3;
			q.in += a.charge;
		} else {
			const bool wasQueued = faces[f.upper.index].queued;
			auto& local = mark( f.upper.index );
			try {
				auto& src = cells[f.upper.index].water;
				basin::Incoming outside;
				basin::advect( src, local.f, outside, -f.signedM3, src.mobileM3 );
				q.out += outside.cargo.quantity;
			} catch ( ... ) {
				if ( !wasQueued ) {
					local = {};
					touched.pop_back();
				}
				throw;
			}
		}
	}
	void finish() {
		struct Cleanup {
			Constituents& self;
			bool committed = false;
			~Cleanup() {
				if ( committed )
					return;
				for ( const auto& t : self.tide ) {
					if ( t.lower.index >= 0 ) {
						const size_t base = 2 * size_t( t.lower.index );
						if ( base + 1 < self.edgeAt.size() ) {
							self.edgeAt[base] = -1;
							self.edgeAt[base + 1] = -1;
						}
					}
				}
				self.tide.clear();
				for ( int i : self.touched )
					if ( i >= 0 && size_t( i ) < self.faces.size() )
						self.faces[i] = {};
				self.touched.clear();
			}
		} cleanup{ *this };
		for ( const auto& t : tide ) {
			send( t.lower, t.upper, t.flow );
			if ( t.lower.index >= 0 ) {
				const size_t base = 2 * size_t( t.lower.index );
				if ( base + 1 < edgeAt.size() ) {
					edgeAt[base] = -1;
					edgeAt[base + 1] = -1;
				}
			}
		}
		tide.clear();
		for ( int i : touched ) {
			auto& a = cells[i];
			auto& d = faces[i];
			a.water.commit( d.f );
			a.arrivedM3 += d.f.M3;
			d = {};
		}
		touched.clear();
		cleanup.committed = true;
	}
	void markOff( const Flux& e ) {
		if ( !live )
			return;
		if ( e.source == Supply::Precipitation ) {
			rain( e );
			return;
		}
		if ( e.signedM3 < 0. ) {
			const int i = slot( e.reach, e.site );
			auto share = take( cells.at( i ), -e.signedM3 );
			q.out += share.quantity;
			return;
		}
		if ( e.signedM3 > 0. )
			throw std::logic_error( "Untyped atmospheric arrival" );
	}
	Check check( const FluidWorld& world ) const {
		Check a;
		for ( const Reach& r : channels ) {
			const auto& key = r.key;
			for ( int j = 0; j < r.count(); ++j ) {
				const auto& h = cells[key.first + j];
				if ( !h.area ) {
					++a.solid;
					continue;
				}
				const auto f = world.cellAt( key.name, j % key.nx, j / key.nx );
				a.volumeM3 += f.mobileM3;
				a.mobileM3 += h.water.mobileM3;
				a.held += h.water.total().quantity;
				a.maxMismatch = std::max( a.maxMismatch, std::abs( f.mobileM3 - h.water.mobileM3 ) );
				if ( h.water.mobileM3 > 0. )
					++a.wet;
				else
					++a.dry;
			}
		}
		a.massError = q.signedMassKg() - a.held.massKg;
		a.saltError = q.opening.saltKg + q.in.saltKg - q.out.saltKg - a.held.saltKg;
		a.energyError = q.signedHeatJ() - a.held.enthalpyJ;
		return a;
	}
	void describe( FluidSample& sample, Point p ) const {
		if ( !live || !p.reach || slot( p.reach, p.site ) != p.index )
			return;
		if ( p.index < 0 || size_t( p.index ) >= cells.size() )
			return;
		const Site& a = cells[p.index];
		if ( !a.area )
			return;
		sample.hasTransport = true;
		sample.exposure = float( a.sky / a.area );
		sample.meanAgeSeconds = a.water.mobile.age( now );
		sample.fractionOriginal = float( a.water.mobile.original() );
		sample.inflowPerS = float( a.gross );
		sample.renewalPerS = float( a.renewal );
		sample.iceFraction = float( a.water.iceFraction() );
		sample.evaporatedKgM2s = float( a.vapor );
		if ( a.water.massKg() > 0. )
			sample.temperatureK = a.water.kelvin;
		// At a submerged point pressure and compressed density are
		// coupled outputs of the same thermodynamic column.
		if ( a.water.mobileM3 > 0. && sample.depthCm <= 0 )
			sample.localDensityKgM3 = a.water.density();
	}

	// Stagger heat exchange over actual stations. The final interval
	// can always be drained before changing the forcing or a chart.
	void thermal( FluidWorld& world, const auto& weather, int residue = 0, int parts = 1 ) {
		if ( parts < 1 || residue < 0 || residue >= parts || !touched.empty() || !tide.empty() )
			throw std::invalid_argument( "Thermal phase" );
		for ( const auto& g : channels ) {
			for ( int j = residue; j < g.count(); j += parts ) {
				Site& s = cells[g.key.first + j];
				if ( !s.area )
					continue;
				const double dt = now - s.last;
				if ( !( dt > 0. ) )
					continue;
				auto& c = s.water;
				const double quantity = c.mobileM3;
				const double scale = std::max( quantity, s.arrivedM3 );
				s.gross = scale > 0. ? s.arrivedM3 / ( scale * dt ) : 0.;
				s.renewal = scale > 0. ? s.suppliedM3 / ( scale * dt ) : 0.;
				s.last = now;
				s.suppliedM3 = s.arrivedM3 = s.vapor = 0.;
				if ( !c.massKg() )
					continue;
				const auto state = world.cellAt( g.key.name, j % g.key.nx, j / g.key.nx );
				auto changes = weather( *g.profile, g.key, c, state, dt );
				const auto change = c.equilibrate( *g.profile, g.key.condition.surfacePa, changes );
				q.vaporJ += change.vaporJ;
				q.vaporKg += change.vaporKg;
				q.rejectedJ += change.rejectedJ;
				q.heatJ += changes.heatJ;
				s.vapor = change.vaporKg / ( dt * s.area );
				if ( change.liquidM3 != 0. ) {
					const double transfer = world.phaseTransfer( g.key.name, j, change.liquidM3 );
					if ( std::abs( transfer - change.liquidM3 ) > 2.e-11 )
						throw std::logic_error( "Closed liquid refused phase adjustment" );
				}
				const auto phase = c.state();
				const auto properties = phase.liquidKg > 0.
											? liquids::atPhase( *g.profile, g.key.condition.surfacePa, phase )
											: liquids::Properties{};
				world.equilibrated( g.key.name, j, properties, phase.salinityGkg );
			}
		}
	}
	struct Boundary {
		gas::Ambient air;
		basin::Sky sky;
		V3 wind, direction, gravity;
		template <class Cover> auto read( const Cover& screen ) const {
			return [this, &screen]( const Profile& p, const Map& g, const basin::Column& c,
									const FluidWorld::CellSample& site, double dt ) {
				// The vertical aperture is a rain measurement. Solar and
				// long wave directions are independent of that mask.
				const V3 start = site.supportCm + V3{ 0, 0, .02f };
				const bool below = start.z < screen.base();
				const bool sunlit = !below && sky.globalWm2 > 0. && direction.z > 0. &&
									!screen.crosses( start, start + direction * 5000.f );
				double visible = 0.;
				if ( !below ) {
					for ( float a : { -1.f, 1.f } )
						for ( float b : { -1.f, 1.f } )
							if ( !screen.crosses( start, start + V3{ 2500.f * a, 2500.f * b, 3535.5339f } ) )
								visible += .25;
				}
				auto slip = site.velocityMps;
				if ( !below ) {
					const auto v = simd_length( wind );
					if ( v > 0 && !screen.crosses( start, start - wind * ( 1200.f / v ) ) )
						slip -= wind;
				}
				auto local = air;
				if ( local.pressurePa != g.condition.surfacePa )
					throw std::invalid_argument( "Atmospheric pressure differs from vessel" );
				const basin::Patch bed{ g.lengthM,
										c.mobileM3 / site.areaM2,
										simd_length( slip.xy ),
										simd_length( gravity ),
										{ sunlit ? 1. : 0., visible, air.kelvin } };
				return basin::exchange( p, c.state(), local, sky, bed ).over( site.areaM2, dt );
			};
		}
	};
};
} // namespace orra::physics::water
