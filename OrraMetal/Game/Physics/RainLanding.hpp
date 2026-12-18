#pragma once
#include "Game/Physics/AirColumn.hpp"
#include "Game/Physics/EntrainedAir.hpp"
#include "Game/City/Exposure.hpp"
#include "Resources/Generated/InterfaceTransfer.hpp"
#include "Game/Physics/StreetFilm.h"
#include <numbers>

namespace orra::physics::pavement {
// A weather interval can straddle the beginning or end of a shower.
// Integrate flux, signed momentum and the second velocity moment
// separately. Opposed gusts may cancel in momentum, never in energy.
// Distribution of normal work in one physical exchange. A band's
// receiver already paid its local outgoing work. This only chooses
// a representative launch time for that share, including dry gaps.
struct ArrivalTimes {
	static constexpr unsigned ticks = 8;
	std::array<double, ticks> energy{};
	unsigned count{};
	unsigned age( double unit ) const {
		double sum = 0;
		for ( unsigned i = 0; i < count; ++i )
			sum += energy[i];
		if ( !( sum > 0. ) )
			return 0u;
		double draw = unit * sum;
		unsigned last = 0;
		for ( unsigned i = 0; i < count; ++i ) {
			if ( !( energy[i] > 0. ) )
				continue;
			last = count - 1 - i;
			if ( draw < energy[i] )
				return last;
			draw -= energy[i];
		}
		return last;
	}
};
struct Landing {
	double metres{}, radiusM{};
	V2 horizontalMps{};
	double downSquared{}, lateralSquared{};
	unsigned band{};
	double particleM3() const { return ( 4. * std::numbers::pi / 3. ) * radiusM * radiusM * radiusM; }
};
struct Shower {
	static constexpr auto bands = field::rainBins.size();
	std::array<Landing, bands> input{};
	std::array<ArrivalTimes, bands> times{};
	double supply{}, fraction{}, airKgM3{}, evaporatingMps{}, stressPa{};
	uint64_t interval{};
	interface_air::Yield capture{};
};
struct Catchment {
	struct Moment {
		double metres{}, mx{}, my{}, downSquared{}, lateralSquared{};
	};
	std::array<Moment, Shower::bands> moments{};
	std::array<ArrivalTimes, Shower::bands> times{};
	void appendTick( const Catchment& one ) {
		if ( times.front().count >= ArrivalTimes::ticks )
			throw std::logic_error( "Rain history exceeds exchange interval" );
		for ( unsigned j = 0; j < times.size(); ++j ) {
			auto& t = times[j];
			t.energy[t.count++] = one.moments[j].downSquared;
		}
		add( one );
	}
	double incident{}, charged{}, airMass{}, density{};
	// depth is the authoritative incident quantity for a horizontal,
	// fully exposed surface. The column determines its distribution.
	void accept( const field::Column& column, double depth ) {
		if ( !( depth >= 0 && std::isfinite( depth ) ) )
			throw std::invalid_argument( "Invalid rainfall" );
		density = airDensityKgM3( column.air.airC, column.air.humidity );
		if ( !depth )
			return;
		incident += depth;
		// The surface supply already includes phase-weighted sleet and snow.
		// Keep that volume, but do not let melt spend a raindrop's impulse.
		weather::Climate received{};
		received.rain = column.air.rain;
		received.sleet = column.air.sleet;
		received.snow = column.air.snow;
		if ( !( received.rain > 0 ) )
			return;
		depth *= double( received.rain ) / received.liquid();
		double sum = 0.;
		for ( size_t i = 0; i < moments.size(); i++ )
			sum += column.bands[i].fluxKgM2S();
		if ( !( sum > 0 ) )
			return;
		const auto rho = density;
		for ( size_t i = 0; i < moments.size(); i++ ) {
			const auto& b = column.bands[i];
			auto& z = moments[i];
			const double w = depth * b.fluxKgM2S() / sum;
			if ( !w )
				continue;
			const auto v = b.velocityMps;
			const double normal = std::max( 0., -double( v.z ) );
			z.metres += w;
			z.mx += w * v.x;
			z.my += w * v.y;
			z.downSquared += w * normal * normal;
			z.lateralSquared += w * ( double( v.x ) * v.x + double( v.y ) * v.y );
		}
		charged += depth;
		airMass += rho * depth;
	}
	void add( const Catchment& a ) {
		density = a.density;
		incident += a.incident;
		charged += a.charged;
		airMass += a.airMass;
		for ( unsigned i = 0; i < moments.size(); ++i ) {
			auto& p = moments[i];
			const auto& q = a.moments[i];
			p.metres += q.metres;
			p.mx += q.mx;
			p.my += q.my;
			p.downSquared += q.downSquared;
			p.lateralSquared += q.lateralSquared;
		}
	}
	Shower read( uint64_t interval, double evaporation, double stress ) const {
		const auto& c = resources::InterfaceTransfer::FreeSurface.data;
		Shower result;
		result.interval = interval;
		result.times = times;
		result.capture = { c.aerationFraction, c.outgoingFraction, c.volumeLimit, c.radiusRatio,
						   c.capMobilitySeconds };
		if ( !result.capture.valid() ||
			 !( evaporation >= 0 && stress >= 0 && std::isfinite( evaporation + stress ) ) )
			throw std::domain_error( "Unresolved capture properties" );
		result.supply = charged;
		result.fraction = incident > 0 ? std::clamp( charged / incident, 0., 1. ) : 0.;
		result.airKgM3 = charged > 0 ? airMass / charged : density;
		result.evaporatingMps = evaporation;
		result.stressPa = stress;
		for ( size_t i = 0; i < moments.size(); i++ ) {
			const auto& a = moments[i];
			if ( a.metres > 0 )
				result.input[i] = Landing{ a.metres,
										   .001 * field::rainBins[i].radiusMm,
										   { float( a.mx / a.metres ), float( a.my / a.metres ) },
										   a.downSquared / a.metres,
										   a.lateralSquared / a.metres,
										   unsigned( i ) };
		}
		return result;
	}
};
struct RainShare {
	std::array<double, Shower::bands> outgoingByBand{};
	unsigned age( const Shower& r, double unit ) const {
		// Inverse transform on the joint band/time distribution.
		double draw = unit * outgoingJm2;
		unsigned last = 0;
		for ( unsigned i = 0; i < outgoingByBand.size(); ++i ) {
			const auto portion = outgoingByBand[i];
			if ( !( portion > 0. ) )
				continue;
			last = i;
			if ( draw < portion )
				return r.times[i].age( draw / portion );
			draw -= portion;
		}
		return outgoingJm2 > 0 ? r.times[last].age( 1. ) : 0u;
	}
	double receivedM{}, normalJm2{}, lateralJm2{}, surfaceJm2{}, outgoingJm2{}, lostJm2{};
	double outgoingRadiusM{}; // first moment, J/m² times m
	V2 arrivingM2s{};
	interface_air::Bubbles gas{};
	void impact( const Landing& event, double amount, wetting::Fluid f, double normal, double depthM,
				 double wetArea, const interface_air::Yield& capture ) {
		receivedM += amount;
		const double energy = .5 * f.densityKgM3 * amount * event.downSquared;
		normalJm2 += energy;
		lateralJm2 += .5 * f.densityKgM3 * amount * event.lateralSquared;
		arrivingM2s += float( amount ) * event.horizontalMps;
		if ( !( depthM > 0 && wetArea > 0 ) ) {
			lostJm2 += energy;
			return;
		}
		const auto change = interface_air::collision(
			{ depthM, wetArea, amount, event.radiusM, std::sqrt( event.downSquared ), energy }, f, normal,
			capture );
		gas.add( change.captured );
		surfaceJm2 += change.surfaceJm2 + change.hydrostaticJm2;
		outgoingJm2 += change.waveJm2;
		if ( event.band >= outgoingByBand.size() )
			throw std::domain_error( "Rain band outside spectrum" );
		outgoingByBand[event.band] += change.waveJm2;
		outgoingRadiusM += change.waveJm2 * event.radiusM;
		lostJm2 += change.lossJm2;
	}
};
// Counter-based landing sequence. Its identity is the absolute
// physical area and time interval. It does not use scene order,
// frame rate, residency, camera, or any visual marks.
inline uint64_t diffuse( uint64_t v ) {
	v ^= v >> 30;
	v *= 0xbf58476d1ce4e5b9ull;
	v ^= v >> 27;
	v *= 0x94d049bb133111ebull;
	return v ^ ( v >> 31 );
}
inline uint64_t rainKey( V2 lowCm ) {
	const auto x = uint32_t( int32_t( lowCm.x / 50.f ) ), y = uint32_t( int32_t( lowCm.y / 50.f ) );
	return diffuse( uint64_t( x ) | ( uint64_t( y ) << 32 ) );
}
struct Pours {
	static constexpr unsigned maximum = street_film::maximumSide() * street_film::maximumSide();
	std::array<RainShare, maximum> drops{};
	// Fine drops below the moving front redistribute across exposed area.
	// This is conditional sampling of a measured volume, so changing the
	// mesh, or removing an entire covered part, cannot create rain.
	template <class Exposure, class Accept>
	static void distribute( const Shower& rain, uint64_t key, unsigned sites, double totalM, Exposure weight,
							Accept transfer ) {
		if ( !( sites && sites <= maximum && totalM >= 0 && std::isfinite( totalM ) ) )
			throw std::invalid_argument( "Invalid rain patch" );
		if ( !( totalM > 0 && rain.supply > 0 ) )
			return;
		std::array<unsigned, maximum> address;
		std::array<double, maximum> boundary;
		unsigned live = 0;
		double sum = 0.;
		bool regular = true;
		double first = 0;
		for ( unsigned i = 0; i < sites; i++ ) {
			const double a = weight( i );
			if ( !( a >= 0 && std::isfinite( a ) ) )
				throw std::domain_error( "Invalid rainfall measure" );
			if ( !( a > 0 ) )
				continue;
			if ( !live )
				first = a;
			regular &= a == first;
			address[live] = i;
			sum += a;
			boundary[live++] = sum;
		}
		if ( !live )
			return;
		const double area = .25 / sites;
		uint64_t seed = diffuse( key + 0x9e3779b97f4a7c15ull * rain.interval );
		for ( const auto& event : rain.input ) {
			if ( !( event.metres > 0 ) )
				continue;
			const double perSite = totalM * sites * event.metres / rain.supply;
			const double expected = perSite * area / event.particleM3();
			// Do not emit millions of identical droplets at high rates.
			// Sample the resolvable variation and spread the residual in
			// proportion to the available area. This preserves both the
			// mean and binomial variance at the receiver for integer counts.
			const double packets = std::min( double( 2 * live ), std::max( 1., std::ceil( expected ) ) );
			const auto trials = unsigned( packets );
			const double randomShare = expected > packets ? std::sqrt( packets / expected ) : 1.;
			if ( randomShare < 1 ) {
				double lo = 0;
				for ( unsigned j = 0; j < live; j++ ) {
					transfer( address[j], event, ( 1. - randomShare ) * perSite * ( boundary[j] - lo ) / sum );
					lo = boundary[j];
				}
			}
			const double amount = perSite * randomShare / trials;
			for ( unsigned j = 0; j < trials; ++j ) {
				seed += 0x9e3779b97f4a7c15ull;
				const auto choice = double( diffuse( seed ) >> 11 ) * 0x1p-53;
				const unsigned k = regular
									   ? unsigned( choice * live )
									   : unsigned( std::upper_bound( boundary.begin(), boundary.begin() + live,
																	 choice * sum ) -
												   boundary.begin() );
				transfer( address[std::min( k, live - 1 )], event, amount );
			}
		}
	}
};
// Exposure is measured once on the weather support. Changing the
// hydraulic resolution must not shift shelter, move a raindrop, or
// change its arrival time. Work in integer units of 1/(side*n) pages
// so overlap also holds when a sixth crosses two eighths.
struct WeatherFootprint {
	static constexpr int side = street_film::maximumSide();
	static_assert( side == 8 );
	uint64_t exposed = ~uint64_t{};
	template <class Visit> static void overlap( int u, int v, int from, int to, Visit visit ) {
		const int x = u * to, y = v * to;
		const int loX = x / from, loY = y / from;
		for ( int j = loY; j * from < y + to; ++j )
			for ( int i = loX; i * from < x + to; ++i ) {
				const int w = std::min( x + to, ( i + 1 ) * from ) - std::max( x, i * from );
				const int h = std::min( y + to, ( j + 1 ) * from ) - std::max( y, j * from );
				visit( i + j * to, w * h );
			}
	}
	float sky( int u, int v, int n ) const {
		if ( n == side )
			return float( ( exposed >> ( u + v * side ) ) & 1u );
		if ( !exposed || exposed == ~uint64_t{} )
			return exposed ? 1.f : 0.f;
		int sum = 0;
		overlap( u, v, n, side, [&]( int k, int a ) {
			if ( exposed & ( 1ull << k ) )
				sum += a;
		} );
		return float( sum ) / float( side * side );
	}
	template <class Exposure, class Accept>
	void deliver( const Shower& rain, uint64_t key, int n, double totalM, Exposure weight,
				  Accept transfer ) const {
		if ( n == side ) {
			Pours::distribute( rain, key, n * n, totalM, weight, transfer );
			return;
		}
		if ( n <= 0 || n > side || n % 2 )
			throw std::invalid_argument( "Unknown storm footprint" );
		constexpr int count = side * side;
		std::array<double, count> through{};
		for ( int k = 0; k < n * n; ++k ) {
			const auto seen = sky( k % n, k / n, n );
			if ( seen > 0. )
				through[k] = weight( k ) / seen;
		}
		// Carry the fractions of the drop that still reach the street
		// after an open grate has intercepted its share of the shower.
		if ( side % n == 0 ) {
			auto owner = [&]( int j ) { return ( j % side ) * n / side + n * ( ( j / side ) * n / side ); };
			Pours::distribute(
				rain, key, count, totalM,
				[&]( int j ) { return ( exposed & ( 1ull << j ) ) ? through[owner( j )] : 0.; },
				[&]( int j, const Landing& drop, double q ) {
					transfer( owner( j ), drop, q * ( n * n ) / count );
				} );
			return;
		}
		std::array<double, count> left{};
		for ( int j = 0; j < count; ++j ) {
			if ( !( exposed & ( 1ull << j ) ) )
				continue;
			overlap( j % side, j / side, side, n, [&]( int k, int a ) { left[j] += through[k] * a; } );
		}
		Pours::distribute(
			rain, key, count, totalM, [&]( int j ) { return left[j]; },
			[&]( int j, const Landing& event, double q ) {
				overlap( j % side, j / side, side, n, [&]( int k, int a ) {
					if ( through[k] > 0. )
						transfer( k, event, q * ( n * n ) / count * ( through[k] * a / left[j] ) );
				} );
			} );
	}
};
} // namespace orra::physics::pavement
