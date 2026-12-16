#pragma once
#include "PavementBed.hpp"
#include "StreetFilm.h"
#include "SurfaceWake.hpp"

namespace orra::physics::pavement {
// A tile carries a single salt and enthalpy account. Independent
// hydraulic sites below that address share geometric edge fluxes.
struct Border {
	std::vector<Span> contour;
	std::vector<unsigned> starts;
	void trace( const Grid& g ) {
		const int n = g.n;
		contour.clear();
		starts.clear();
		for ( int b = 0; b < 4; b++ )
			for ( int i = 0; i < n; ++i ) {
				int site = b == Patch::West	   ? n * i
						   : b == Patch::East  ? n * i + n - 1
						   : b == Patch::South ? i
											   : n * ( n - 1 ) + i;
				auto& a = g.part[site].edge[b];
				starts.push_back( unsigned( contour.size() ) );
				contour.insert( contour.end(), a.begin(), a.end() );
			}
		starts.push_back( unsigned( contour.size() ) );
	}
	auto edge( int n, int side, int i ) const {
		auto k = side * n + i;
		return std::span<const Span>{ contour.data() + starts[k], starts[k + 1] - starts[k] };
	}
};
struct ParcelReading {
	double held{}, pore{}, passed{}, roughN2{}, mobile{}, visible{}, motion{};
	bool changing{};
};
struct Tile {
	Block surface;
	Bed bed;
	Sediment sediment;
	Aeration gas;
	uint64_t rainSeed{};
	WeatherFootprint weather;
	Border rim;
	unsigned first{}, edgeStart{};
	V2 grossOut{}; // positive east and north transfers, before cancellation
	double chargeM{};
	uint64_t fingerprint{};
	bool live() const { return surface.n > 0; }
	void survey( Bed::Raster& r, V2 low ) {
		rainSeed = rainKey( low );
		r.survey( low );
		surface.survey( r.ground );
		rim.trace( r.ground );
		bed.finish( r );
		edgeStart = unsigned( surface.mesh.rim.lines.size() );
	}
	void connect( const Tile* east, const Tile* north ) {
		auto& shape = surface.mesh;
		auto& traces = shape.rim;
		traces.lines.resize( edgeStart );
		const int n = surface.n;
		for ( int j = 0; j < n; ++j ) {
			auto& x = shape.patches[n * j + n - 1].east;
			auto& y = shape.patches[n * ( n - 1 ) + j].north;
			x = east ? Gate::stitch( traces, rim.edge( n, Patch::East, j ), east->rim.edge( n, Patch::West, j ),
									 50. / n )
					 : Gate{};
			y = north ? Gate::stitch( traces, rim.edge( n, Patch::North, j ),
									  north->rim.edge( n, Patch::South, j ), 50. / n )
					  : Gate{};
			if ( !east )
				surface.film[n * j + n - 1].flow.x = 0;
			if ( !north )
				surface.film[n * ( n - 1 ) + j].flow.y = 0;
		}
	}
	// Positive gross discharge and signed net discharge are both needed
	// to transport different mobile compositions on the same edge.
	V2 propose( const Forcing& r, const Block* east, const Block* north ) {
		auto net = surface.propose( r, east, north );
		const int n = surface.n;
		V2 q{};
		for ( int i = 0; i < n; i++ ) {
			q.x += std::max( 0.f, surface.next[n * i + n - 1].x );
			q.y += std::max( 0.f, surface.next[n * ( n - 1 ) + i].y );
		}
		grossOut = simd_max( q / float( n ), net );
		return net;
	}
	// The visible material only reads the solved water. The first word is
	// the signed local hydraulic head in centimetres, not the mean depth.
	// The second word measures retained liquid here, without interpolation
	// through a dry contact, solid wall, or adjacent pore field.
	ParcelReading settle( V4* output, wetting::Fluid ref, wetting::Fluid f, double dt, double normal,
						  double target, double supply, double open, double credit, const Block* west = nullptr,
						  const Block* south = nullptr, int source = -1, V2 impulseNs = {},
						  bool resolve = false, const double* bypass = nullptr, const Shower& rain = {},
						  double evaporation = 0. ) {
		constexpr int maxSites = street_film::maximumSide() * street_film::maximumSide();
		const int n = surface.n;
		const double count = n * n, scale = 1. / count;
		const double dx = surface.pitchM();
		const auto relative = wetting::InterfaceScale::at( ref, f, normal );
		ParcelReading sums{};
		std::array<double, maxSites> prior, delivered;
		double held = 0, demand = 0;
		// Intake fluxes and ejected droplets must debit their own patch.
		// A neighbouring depression can only drain through an actual edge.
		const double draw = source >= 0 ? count * std::max( 0., chargeM - target ) : 0.;
		double gross = supply;
		if ( bypass )
			for ( int j = 0; j < n * n; ++j )
				gross += bypass[j];
		// Each visual and mechanical event is paid for by rain that reached
		// this part of the actual street. Only redistribute what remains
		// after the measured strike through an open grating.
		Pours impacts;
		const auto shareM = [&]( unsigned k ) {
			const auto& a = surface.film[k];
			return open > 0. ? std::max( 0., gross * a.sky / open - ( bypass ? count * bypass[k] : 0. ) ) : 0.;
		};
		const bool raining = resolve && supply > 0 && rain.fraction > 0 && source < 0;
		if ( raining )
			weather.deliver( rain, rainSeed, n, supply * rain.fraction, shareM,
							 [&]( int k, const Landing& drop, double charge ) {
								 const auto& a = surface.film[k];
								 impacts.drops[k].impact( drop, charge, f, normal, a.depthM, a.covered,
														  rain.capture );
							 } );

		for ( int y = 0; y < n; ++y )
			for ( int x = 0; x < n; ++x ) {
				const int k = x + n * y;
				auto& a = surface.film[k];
				if ( resolve ) {
					const auto reaction = surface.support( x, y, west, south );
					bed.circulate( k, a, reaction, f, normal, dt, sediment );
					const auto incoming = surface.incoming( x, y, west, south );
					const auto out = surface.next[k];
					const auto dh =
						( dt / dx ) * ( ( double( incoming.x ) + incoming.y ) - ( double( out.x ) + out.y ) );
					a.depthM = float( std::max( 0., double( a.depthM ) + dh ) );
					a.flow = out;
					a.aperture = surface.passage[k];
					a.pending = {};
					a.radialJm2 = 0;
				}
				const auto cap = bed.storedKgM2( k ) / f.densityKgM3;
				// A deposited amount enters the receiver under its own centre.
				// Direct rain sees precisely the subareas exposed to the sky.
				if ( k == source && draw > 0 )
					a.depthM = float( std::max( 0., a.depthM - draw ) );
				const double incoming =
					source >= 0 ? ( source == k ? supply * count : 0. )
								: ( raining ? impacts.drops[k].receivedM + ( 1. - rain.fraction ) * shareM( k )
											: shareM( k ) );
				delivered[k] = incoming;
				prior[k] = cap;
				held += cap;
				demand += a.depthM + incoming;
			}
		// Solved rain mass may contract, evaporate or freeze in the bulk
		// balance. Mobile water is exhausted before drawing from the backing.
		const double volume = target * count;
		const double keep = held > volume ? volume / held : 1.;
		const double mobile = std::max( 0., volume - held );
		const double factor = demand > 0 ? mobile / demand : 0.;
		const double otherwise = demand > 0 ? 0. : mobile * scale;
		uint64_t hash = 0;
		for ( int y = 0; y < n; ++y )
			for ( int x = 0; x < n; ++x ) {
				const int k = x + n * y;
				auto& a = surface.film[k];
				const double direct = factor * delivered[k] + otherwise;
				const double total = prior[k] * keep + a.depthM * factor + direct;
				const auto share = bed.accept( k, a, relative, f, total, dt, direct, credit );
				sums.held += share.held();
				sums.pore += share.pore;
				sums.mobile += share.mobile;
				sums.roughN2 += share.n2;
				sums.visible += share.coatFraction;
				sums.passed += share.percolated;
				sums.changing |= std::abs( prior[k] - share.held() ) > 1.e-12 || share.percolated > 0;
				surface.place( k, share.mobile );
				if ( a.depthM <= 0 ) {
					a.pending = {};
					if ( !sediment.stocks.empty() )
						sediment.process( k, f, normal, 0., 0., 0., 0., 0. );
				}
				if ( resolve ) {
					a.skin.gaugePa = 0;
					if ( !gas.at.empty() )
						gas.advance( k, a, f, normal, dt, rain, evaporation );
					if ( raining )
						gas.admit( k, n * n, a, impacts.drops[k] );
				}
				V2 velocity{};
				if ( a.depthM > 0 ) {
					sums.changing |= a.radialJm2 > 0;
					if ( resolve )
						velocity = surface.centreVelocity( x, y, west, south );
					else if ( output && output[2 * k].y > 0 )
						velocity = output[2 * k].zw;
					if ( !resolve && source == k && simd_any( impulseNs != V2{} ) ) {
						const auto area = dx * dx;
						const double available = std::max( share.mobile, direct );
						if ( available > 0. ) {
							const V2 dv = impulseNs / float( area * f.densityKgM3 * available );
							velocity += dv;
							a.pending += dv * a.depthM;
						}
					}
					sums.motion += simd_length_squared( a.flow );
				} else if ( !resolve )
					a.flow = {};
				if ( output ) {
					output[2 * k] = V4{ 100.f * a.headM, a.covered, velocity.x, velocity.y };
					output[2 * k + 1] = V4{ float( 1000. * share.held() ), float( 1000. * share.coat ),
											street_film::markCoating( float( share.coatFraction ), a.sky,
																	  1000.f * a.skin.asperityM ),
											gas.show( k, a.covered ) };
				}
				const uint64_t v =
					std::bit_cast<uint64_t>( a.flow ) ^ std::rotl( std::bit_cast<uint64_t>( a.pending ), 7 );
				const uint64_t h = std::bit_cast<uint32_t>( a.depthM ) |
								   ( uint64_t( std::bit_cast<uint32_t>( float( share.pore ) ) ) << 32 );
				hash =
					( hash ^ ( h + std::rotl( v, 25 ) +
							   uint64_t( std::bit_cast<uint32_t>( a.radialJm2 ) ) * 0xa24baed4963ee407ull ) ) *
					1099511628211ull;
			}
		sums.held *= scale;
		sums.mobile *= scale;
		sums.pore *= scale;
		sums.passed *= scale;
		sums.roughN2 *= scale;
		sums.visible *= scale;
		if ( gas.active ) {
			gas.active = gas.gasM() > 0.;
			sums.changing |= gas.active;
		}
		sums.changing |= sums.motion > 0.;
		chargeM = target - sums.passed;
		fingerprint = hash;
		if ( !sediment.stocks.empty() )
			sediment.clean();
		return sums;
	}
};
} // namespace orra::physics::pavement
