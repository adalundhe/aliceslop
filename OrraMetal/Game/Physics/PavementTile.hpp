#pragma once
#include "Game/Physics/PavementBed.hpp"
#include "Game/Physics/StreetFilm.h"
#include "Game/Physics/SurfaceWake.hpp"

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

// One unresolved pressure centre per receiving site per exchange. Its
// work is bounded by this site's outgoing share. It is a read of the
// physical response, never another debit, gas release or water source.
inline float marker( const Block& block, int site, V2 lowCm, wetting::Fluid f, double gravity, uint64_t key,
					 uint64_t interval, const RainShare& q, const RainBed* rainBed = nullptr ) {
	const auto& a = block.film[site];
	if ( !( q.outgoingJm2 > 0. && q.outgoingRadiusM > 0. && a.radialJm2 > 0.f && a.depthM > 0.f &&
			a.covered > 0.f && gravity > 0. && f.densityKgM3 > 0. ) )
		return 0.f;
	const auto choice =
		diffuse( key + 0x9e3779b97f4a7c15ull * interval + 0xd6e8feb86659fd93ull * uint64_t( site + 1 ) );
	const unsigned bits = unsigned( choice & 1023u );
	const int n = block.n;
	// If even the high point is deeply immersed, use that lower bound.
	// Otherwise use the actual triangular bed at this fixed quadrature
	// point. A dry landing isn't moved to a neighbouring puddle.
	float wetMm = 1000.f * ( a.headM - block.mesh.storage[block.mesh.patches[site].bed].back().z );
	if ( a.covered < 1.f || wetMm < 250.f * a.depthM ) {
		const V2 offset = ( V2{ float( bits & 31u ), float( bits >> 5 ) } + .5f ) / 32.f;
		const V2 home = V2{ float( site % n ), float( site / n ) } + offset;
		const auto point = lowCm + home * ( 50.f / n );
		const auto z = rainBed ? rainBed->sample( site, lowCm, point ) : street::paviors::bed( point );
		wetMm = 1000.f * a.headM - 10.f * z;
	}
	if ( !( wetMm > 0.f ) )
		return 0.f;
	const unsigned load = std::min( 127u, unsigned( 128. * wetMm / ( 2. + wetMm ) ) );
	if ( !load )
		return 0.f;
	const double radius = q.outgoingRadiusM / q.outgoingJm2;
	const double length =
		1000. * std::max( 2. * radius, std::sqrt( f.tensionNm / ( f.densityKgM3 * gravity ) ) );
	const unsigned scale = unsigned( std::clamp( 4. * length + .5, 1., 32. ) ) - 1u;
	const double scaleMm = street_film::capillaryLengthMm( scale );
	const double k = 1000. / scaleMm;
	// Integrate gravity + capillarity over a disk of radius pitch/2
	// at peak height. Clip the packet toward zero after rounding its
	// wave number. This leaves an upper bound even on partial cuts.
	const double cost = f.densityKgM3 * gravity + f.tensionNm * k * k;
	const double work = std::min( q.outgoingJm2, double( a.radialJm2 ) );
	const double upper = .25 * std::min( scaleMm, double( street_film::loadMm( load ) ) );
	const double paidMm = 1000. * std::sqrt( 8. * work / ( cost * std::numbers::pi ) );
	const unsigned amp = unsigned( 255. * std::min( 1., paidMm / upper ) );
	if ( !amp )
		return 0.f;
	const auto packed = bits | ( scale << 10 ) | ( load << 15 ) | ( amp << 22 );
	return std::bit_cast<float>( street_film::positiveBase() + packed );
}

struct Tile {
	Block surface;
	Bed bed;
	RainBed rainBed;
	Sediment sediment;
	Aeration gas;
	uint64_t rainSeed{};
	WeatherFootprint weather;
	Border rim;
	unsigned first{}, edgeStart{};
	// Indexed into the owning packet, never into an old buffer across
	// origin changes. The key is immutable until the next terrain survey.
	unsigned poreFirst{};
	static unsigned binding( const Uuid& id ) {
		const auto* r = resources::Fabric::find( id );
		if ( !r || r->data.stockId >= resources::Fabric::all.size() ||
			 &resources::Fabric::all[r->data.stockId] != r || r->data.stockId >= 65535u )
			return 65535u;
		return r->data.stockId;
	}
	static unsigned absorbed( float saturation, const wetting::Memory& history,
							  const wetting::SolidContact& body ) {
		if ( !( body.connectedM > 0.f && body.kgM2 > history.lossKgM2 && saturation >= 0.f &&
				saturation <= 1.f ) )
			return 0u;
		return 1u + unsigned( 4094.f * saturation + .5f );
	}
	static float coded( unsigned lane ) { return std::bit_cast<float>( street_film::positiveBase() + lane ); }
	// The saturations are evaluated by the constitutive update, after
	// compression and loss of material, never inferred from the coat.
	void reportPores( V4* packet ) const {
		if ( !poreFirst )
			return;
		for ( unsigned j = 0; j < bed.contacts.size(); ++j ) {
			const auto& p = bed.contacts[j];
			const auto& h = bed.phases[j];
			const unsigned base = absorbed( h.base.lastSaturation, h.base, p.bond.support );
			const unsigned top = absorbed( h.top.lastSaturation, h.top, p.bond.loose );
			auto& row = packet[poreFirst + j];
			row.w = coded( ( street_film::packedLane( row.w ) & 63u ) | ( base << 6 ) | ( top << 18 ) );
		}
	}
	void bindPores( V4* packet, int directory, int station ) const {
		for ( int k = 0; k < surface.n * surface.n; ++k ) {
			const int index = station + k;
			packet[directory + index / 4][index % 4] = float( poreFirst + bed.first[k] );
		}
		for ( unsigned j = 0; j < bed.contacts.size(); ++j ) {
			const auto& id = bed.contacts[j].receiver;
			const unsigned stock = binding( id.baseMatter ), fines = binding( id.coverMatter );
			const unsigned x = unsigned( id.support ), tagged = unsigned( id.support >> 32 );
			const auto y = tagged & ~0x20000000u;
			const bool joint = stock == fabrication::Pointing || stock == fabrication::Sand;
			auto& row = packet[poreFirst + j];
			if ( !id.support || id.cover != ( id.support | ( uint64_t( 0x40000000u ) << 32 ) ) ||
				 joint != ( tagged != y ) || stock == 65535u || fines == 65535u ) {
				row = {};
				continue;
			}
			row = { coded( x & 0x3fffffffu ), coded( ( x >> 30 ) | ( ( y & 0x0fffffffu ) << 2 ) ),
					coded( ( y >> 28 ) | ( stock << 4 ) | ( ( fines & 1023u ) << 20 ) ), coded( fines >> 10 ) };
		}
		reportPores( packet );
	}

	V2 grossOut{}; // positive east and north transfers, before cancellation
	double chargeM{};
	uint64_t fingerprint{};
	bool live() const { return surface.n > 0; }
	void survey( Bed::Raster& r, V2 low ) {
		rainSeed = rainKey( low );
		r.survey( low, &rainBed );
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
						  double evaporation = 0., V4* launches = nullptr, V2 lowCm = {}, V4* rims = nullptr ) {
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
				const auto share = bed.accept( k, surface, relative, f, total, dt, direct, credit );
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
					if ( launches && raining && impacts.drops[k].outgoingJm2 > 0 ) {
						const auto& drop = impacts.drops[k];
						const auto pulse =
							marker( surface, k, lowCm, f, normal, rainSeed, rain.interval, drop, &rainBed );
						launches[k / 4][k % 4] = pulse;
						if ( rims && pulse > 0.f ) {
							// Use a different counter from the origin address,
							// to keep position independent of launch time.
							const auto z = diffuse( rainSeed + 0x243f6a8885a308d3ull * rain.interval +
													0x13198a2e03707345ull * uint64_t( k + 1 ) );
							const auto age = drop.age( rain, double( z >> 11 ) * 0x1p-53 );
							const auto packed = street_film::rimContents( rims[k / 4][k % 4] );
							rims[k / 4][k % 4] =
								street_film::rimLane( ( packed & 0x38ffffffu ) | ( age << 24 ) );
						}
					}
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
