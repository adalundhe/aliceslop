#pragma once
#include "Boundary.hpp"
#include "LiquidFlux.hpp"
#include "WaterStress.hpp"
#include "StreetFilm.h"
#include "StreetBed.h"
#include "StaticTile.hpp"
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
inline float resist( float q, float h, float gravityN2, float dt ) {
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
inline Rate weatherRate( const weather::Exposure& air, V3 gravity, const Data& d ) {
	if ( !air.valid() )
		throw std::invalid_argument( "Invalid street forcing" );
	const auto water =
		surface_flux::supply( air.rain, air.airC, air.relativeHumidity, air.windMps, gravity, d.dryingScale );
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
};
inline double squeezeRoot( double pressurePa, double spanS, double depthM, double areaM2,
						   double loadFraction ) {
	constexpr double mu = resources::FluidResponse::QuayWater.data.viscosityPaS;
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
};

struct Balance {
	// Volumes in cubic metres. Sheltered cells can receive a delivered
	// drip or a wetting front without also receiving direct weather.
	double initialM3{}, dripM3{}, incidentM3{}, infiltratedM3{}, evaporatedM3{};
	double drainedM3{}, overflowM3{}, departedM3{}, ejectedM3{};
	double storedM3{}, mobileM3{}, exposedM2{};
	double errorM3() const {
		return initialM3 + dripM3 + incidentM3 -
			   ( infiltratedM3 + evaporatedM3 + drainedM3 + overflowM3 + departedM3 + ejectedM3 + storedM3 );
	}
};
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
		// Four binary sky samples are exact quarter steps. Keep the
		// original cell stride while retaining the solved pore reserve.
		uint8_t flags{}, skySamples{};
		float open() const { return .25f * skySamples; }
		bool valid() const { return ( flags & Valid ) != 0; }
		float mobile() const { return float( std::max( 0., totalM - holdM ) ); }
	};
	struct Band {
		uint64_t wet{}, moving{}, flow{}, hash{};
		double rain{}, infiltrated{}, evaporated{}, drain{}, overflow{};
	};
	struct State {
		std::vector<Cell> cell;
		std::vector<V2> proposed;
		std::vector<V4> output;
		Mask sky{}, wet{}, moving{};
		// A conservative cache, derived from the columns and their face flux.
		// Never a source of events. An occupied band may still be asleep.
		Mask flow{};
		uint64_t sceneHash{}, cellHash{}, revision{};
		Balance ledger{};
		Rate rate{}, pending{};
		V3 originCm{};
		unsigned elapsed{};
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
	static constexpr float maximum = dx * .25f * 15.f;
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
				velocity += c.pendingNs / ( street_film::density * float( area ) * h );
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

	static float face( const Cell& a, const Cell& b, float old, float normal, float tangent, float wind,
					   float dt ) {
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
			street_film::resist( old + pressure, h, normal * .5f * ( a.roughness2 + b.roughness2 ), dt );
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
	template <class Batch> void solve( const Batch& run ) {
		auto& s = state();
		if ( !s.elapsed )
			return;
		const Rate r = s.pending;
		const float inv = 1.f / s.elapsed;
		const float dt = float( s.elapsed ) / SimulationHz;
		const float normal = r.gravity * inv;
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
		// An omitted owner already stores zero flux. Clear old nonzero
		// faces with the ordinary solve, even if a lift emptied the donor.
		dispatch( countFaces, [&]( size_t task ) {
			const int j = faces[task];
			visitBand( j, offers[j], [&]( int i, int x, int y ) {
				const auto& c = s.cell[i];
				V2 q{};
				if ( c.valid() ) {
					const auto directed = [&]( int axis, int next ) {
						if ( !s.impulses )
							return c.discharge[axis];
						const float right = std::max( 0.f, c.pendingNs[axis] );
						const float left = std::min( 0.f, s.cell[next].pendingNs[axis] );
						return c.discharge[axis] + ( right + left ) / ( street_film::density * float( area ) );
					};
					if ( x + 1 < side && !( c.flags & WallX ) )
						q.x = face( c, s.cell[i + 1], directed( 0, i + 1 ), normal, lateral.x, wind.x, dt );
					if ( y + 1 < side && !( c.flags & WallY ) )
						q.y =
							face( c, s.cell[i + side], directed( 1, i + side ), normal, lateral.y, wind.y, dt );
				}
				s.proposed[i] = q;
			} );
		} );
		std::array<Band, groups> results{};
		// Read only joined face fluxes and the current cell. Workers
		// produce disjoint results, including ledgers and wake masks.
		dispatch( countRows, [&]( size_t task ) {
			const int j = rows[task];
			Band b{};
			visitBand( j, touched[j], [&]( int i, int x, int ) {
				auto& c = s.cell[i];
				if ( !c.valid() )
					return;
				const V2 q = s.proposed[i], other = incoming( s, i );
				const double movement = ( double( other.x ) + other.y - double( q.x ) - q.y ) * scale;
				const double received = rainM * c.open();
				if ( !c.totalM && !received && !movement && simd_all( c.discharge == V2{} ) )
					return;
				const uint64_t mask = 1ull << ( x / band );
				const auto old = cellHash( i, c );
				b.rain += received;
				double h = std::max( 0., c.totalM + movement ) + received;
				// Competing sinks draw from a single finite store.
				const double evaporation = stillDryM + c.open() * ( dryM - stillDryM );
				const double infiltration = double( c.infiltrationMps ) * dt;
				const double total = evaporation + infiltration;
				const double loss = std::min( h, total );
				if ( loss > 0 ) {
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
					h -= drained;
					b.drain += drained;
					if ( drained > 0 && h > c.holdM )
						b.moving |= mask;
				}
				if ( h > maxDepth ) {
					b.overflow += h - maxDepth;
					h = maxDepth;
				}
				c.totalM = h;
				c.discharge = q;
				c.pendingNs = {};
				b.hash ^= old ^ cellHash( i, c );
				if ( h > c.holdM || simd_any( q != V2{} ) )
					b.flow |= mask;
				if ( h > 0 )
					b.wet |= mask;
				if ( ( h > 0 && total > 0 ) || ( received > 0 && h > c.holdM ) || movement != 0 ||
					 simd_any( q != V2{} ) )
					b.moving |= mask;
				s.output[i] = record( s, c, .5f * ( q + other ) );
			} );
			results[j] = b;
		} );
		for ( int j = 0; j < groups; ++j ) {
			const Band& b = results[j];
			s.ledger.incidentM3 += b.rain * area;
			s.ledger.infiltratedM3 += b.infiltrated * area;
			s.ledger.evaporatedM3 += b.evaporated * area;
			s.ledger.drainedM3 += b.drain * area;
			s.ledger.overflowM3 += b.overflow * area;
			s.cellHash ^= b.hash;
			s.wet[j] = ( s.wet[j] & ~touched[j] ) | b.wet;
			s.flow[j] = ( s.flow[j] & ~touched[j] ) | b.flow;
			s.moving[j] = b.moving;
		}
		s.active = any( s.moving );
		s.occupied = any( s.wet );
		if ( s.forcingChanged )
			wakeWater( s );
		s.forcingChanged = false;
		s.pending = {};
		s.impulses = false;
		s.elapsed = 0;
		if ( countRows )
			++s.revision;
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
					const bool floor = b.streetReceiver && !liquid && std::abs( top ) < .01f;
					const bool barrier = bottom <= .01f && ( liquid ? top >= -.01f : top > .01f );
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
						for ( float u : { -.25f, .25f } )
							for ( float v : { -.25f, .25f } )
								if ( !shelter.blocked( V3{ local.x + u * pitch, local.y + v * pitch, 0 } ) )
									++c.skySamples;
						if ( c.open() > 0 )
							mark( s.sky, k );
						s.ledger.exposedM2 += area * c.open();
					}
			}
		for ( const auto& p : city.parcels() ) {
			for ( const auto& port : city.outlets( p ) ) {
				if ( port.source != Site::Source::Drain )
					continue;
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
	static V2 absorb( Cell& c, V2 before, V2 wanted ) {
		const float mass = street_film::density * float( area ) * c.mobile();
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
	static void refresh( State& s, int i ) {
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
	static void replaceColumn( State& s, int i, double depth, V2 velocity ) {
		auto& c = s.cell[i];
		s.cellHash ^= cellHash( i, c );
		c.totalM = depth;
		c.pendingNs = {};
		const V2 current = street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
		c.pendingNs = ( velocity - current ) * ( street_film::density * float( area ) * c.mobile() );
		s.cellHash ^= cellHash( i, c );
		refresh( s, i );
	}

public:
	static constexpr size_t maxWords = count + 2;
	static constexpr int intervals = SimulationHz / 15;
	static constexpr float reachCm = side * .5f * pitch;
	static_assert( intervals * 15 == SimulationHz );
	explicit StreetFilm( const Profile* source = &resources::StreetFlow::Setts ) : field( source ) {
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
	// World coordinates identify immutable support. The origin is a signed
	// integer metre corner, shared with the physical shelter query.
	template <class Site, class Cover, class Terrain>
	void setDomain( const Site& city, const Cover& shelter, V3 originCm, float initialWetness,
					const Terrain& profile ) {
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
		build( s, city, shelter, profile );
		auto& previous = state();
		if ( previous.attached && previous.sceneHash == s.sceneHash &&
			 simd_all( previous.originCm == originCm ) )
			return;
		// Finish pending exposure against the old roof mask. Newly
		// uncovered cells cannot receive earlier rain.
		solve( Serial{} );
		const auto exposed = s.ledger.exposedM2;
		s.ledger = previous.ledger;
		s.ledger.exposedM2 = exposed;
		s.revision = previous.revision + 1;
		s.rate = previous.rate;
		const int shiftX = int( ( originCm.x - previous.originCm.x ) / pitch );
		const int shiftY = int( ( originCm.y - previous.originCm.y ) / pitch );
		const auto inside = []( int x, int y ) { return x >= 0 && x < side && y >= 0 && y < side; };
		const double seed = double( initialWetness ) * data().initialSupplySeconds *
							FOrraPrecipitation::LiquidKgM2S( 1.f ) / street_film::density;
		for ( int y = 0; y < side; ++y )
			for ( int x = 0; x < side; ++x ) {
				const int i = index( x, y );
				auto& c = s.cell[i];
				if ( previous.attached && previous.cell[i].totalM > 0 &&
					 ( !inside( x - shiftX, y - shiftY ) || !s.cell[index( x - shiftX, y - shiftY )].valid() ) )
					s.ledger.departedM3 += previous.cell[i].totalM * area;
				if ( !c.valid() )
					continue;
				const int a = x + shiftX, b = y + shiftY;
				if ( previous.attached && inside( a, b ) && previous.cell[index( a, b )].valid() ) {
					const auto& old = previous.cell[index( a, b )];
					c.totalM = old.totalM;
					c.pendingNs = old.pendingNs;
					s.impulses |= simd_any( c.pendingNs != V2{} );
					if ( x + 1 < side && a + 1 < side && !( c.flags & WallX ) && s.cell[i + 1].valid() )
						c.discharge.x = old.discharge.x;
					if ( y + 1 < side && b + 1 < side && !( c.flags & WallY ) && s.cell[i + side].valid() )
						c.discharge.y = old.discharge.y;
				} else {
					c.totalM = std::min( .001 * data().maximumDepthMm, seed * c.open() );
					s.ledger.initialM3 += c.totalM * area;
				}
				s.proposed[i] = c.discharge;
				if ( c.totalM > 0 )
					mark( s.wet, i );
				if ( c.totalM > c.holdM || simd_any( c.discharge != V2{} ) )
					mark( s.flow, i );
				if ( simd_any( c.discharge != V2{} ) )
					mark( s.moving, i );
				s.cellHash ^= cellHash( i, c );
			}
		s.occupied = any( s.wet );
		s.active = any( s.moving );
		wakeWater( s );
		for ( int i = 0; i < count; ++i )
			s.output[i] = record( s, s.cell[i], .5f * ( s.proposed[i] + incoming( s, i ) ) );
		previous = std::move( s );
	}

	void setWeather( const weather::Exposure& exterior, V3 gravity ) {
		auto& s = state();
		const Rate rate = street_film::weatherRate( exterior, gravity, data() );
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
	bool deposit( V3 localCm, double m3, V3 impulseNs = {} ) {
		if ( !( m3 > 0 && m3 <= 1.e3 && simd_length_squared( impulseNs ) <= 1.e16f ) )
			return false;
		auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() )
			return false;
		auto& c = s.cell[i];
		s.cellHash ^= cellHash( i, c );
		const double old = c.totalM;
		c.totalM = std::min( .001 * data().maximumDepthMm, old + m3 / area );
		const double accepted = ( c.totalM - old ) * area;
		const float share = float( std::clamp( accepted / m3, 0., 1. ) );
		s.ledger.dripM3 += m3;
		s.ledger.overflowM3 += std::max( 0., m3 - accepted );
		if ( simd_any( impulseNs.xy != V2{} ) && c.mobile() > 0 ) {
			const auto v = street_film::velocity( record( s, c, .5f * ( s.proposed[i] + incoming( s, i ) ) ) );
			absorb( c, v, share * impulseNs.xy );
		}
		s.cellHash ^= cellHash( i, c );
		refresh( s, i );
		return true;
	}
	// Physics owns the material control volume. A filtered render
	// sample can overlap a wall or a neighbouring wet cell.
	street_film::Column column( V3 localCm ) const {
		const auto& s = state();
		const int i = locate( localCm );
		if ( !s.attached || i < 0 || !s.cell[i].valid() )
			return {};
		const auto& c = s.cell[i];
		return { true, std::max( 0., c.totalM - double( c.holdM ) ), street_film::velocity( s.output[i] ) };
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
		if ( !( volumeM3 > 0 && volumeM3 <= ( old - double( c.holdM ) ) * area ) )
			return false;
		const double next = std::max( double( c.holdM ), old - volumeM3 / area );
		const double removed = ( old - next ) * area;
		const V2 velocity = street_film::velocity( s.output[i] );
		if ( !( removed > 0 ) || !offer( removed, velocity ) )
			return false;
		replaceColumn( s, i, next, velocity );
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
		constexpr double rho = street_film::density;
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
		for ( int k = 0; k < n; ++k ) {
			const auto& o = offer[k];
			if ( !( o.volume > 0 ) )
				continue;
			const auto& c = s.cell[o.target];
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
		const double h = c.mobile();
		if ( !( h > 0 ) )
			return {};
		const V2 velocity = street_film::velocity( s.output[i] ), slip = hit.postContactMps.xy - velocity;
		if ( !simd_any( slip != V2{} ) )
			return {};
		const double patch = std::min( area, double( hit.footprintM2 ) );
		const double pressure = double( hit.normalNs ) / ( double( hit.footprintM2 ) * hit.seconds );
		const double mass = street_film::density * patch * h;
		if ( !( pressure <= std::numeric_limits<float>::max() && float( mass ) > 0 ) )
			return {};
		// Squeeze under constant force on the equivalent disk. Integrate
		// mu A / gap(t) without subtracting nearly equal powers. Use the
		// drained fraction of nominal load solely to estimate drag.
		constexpr double mu = resources::FluidResponse::QuayWater.data.viscosityPaS;
		const double root =
			street_film::squeezeRoot( pressure, hit.seconds, h, patch, data().squeezeLoadFraction );
		const double gapRatio = ( 2. / 3. ) * ( root + 1. / ( root + 1. ) );
		const double support = pressure / ( pressure + street_film::density * s.rate.gravity * h );
		const double lambda = support * mu * patch * hit.seconds / h * gapRatio;
		// Analytically damp relative velocity at finite patch mass.
		// The subcell packet then mixes with the rest of this cell.
		const double inverse = hit.inverseKg + 1. / mass;
		const V2 wanted = slip * float( -std::expm1( -inverse * lambda ) / inverse );
		const auto prior = cellHash( i, c );
		const auto old = c.pendingNs;
		const V2 impulse = absorb( c, velocity, wanted );
		if ( !simd_any( impulse != V2{} ) )
			return {};
		const double influence = hit.inverseKg + 1. / ( street_film::density * area * h );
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
		refresh( s, i );
		const V3 sheet{ impulse.x, impulse.y, 0 };
		return { -sheet, sheet, float( pressure ), float( mass ), work - .5 * influence * magnitude2 };
	}
	// A motionless film still changes optics after precipitation ends.
	bool hasPavingFilm() const {
		const auto& s = state();
		return s.attached && s.occupied;
	}
	bool needsStep() const {
		const auto& s = state();
		return s.attached && ( s.elapsed || s.active || ( s.exposed && s.rate.rainMps > 0 ) );
	}
	template <class Batch> void step( const Batch& run ) {
		if ( !needsStep() )
			return;
		auto& s = state();
		s.pending += s.rate;
		if ( ++s.elapsed >= intervals )
			solve( run );
	}
	void step() { step( Serial{} ); }
	Balance balance() const {
		auto receipt = state().ledger;
		for ( const auto& c : state().cell ) {
			receipt.storedM3 += c.totalM * area;
			receipt.mobileM3 += std::max( 0., c.totalM - c.holdM ) * area;
		}
		return receipt;
	}
	street_film::Sample sample( V3 localCm ) const {
		if ( !state().attached )
			return {};
		return street_film::readFilm( state().output.data(), header(), localCm );
	}
	uint64_t revision() const { return state().revision; }
	size_t pack( std::span<V4> dst, V3 renderOffsetCm = {} ) const {
		const auto& s = state();
		if ( dst.empty() || !( simd_length_squared( renderOffsetCm ) < 1.e14f ) )
			return 0;
		if ( !s.attached ) {
			dst[0] = V4{};
			return 1;
		}
		if ( dst.size() < maxWords )
			return 0;
		dst[0] = header( renderOffsetCm );
		std::memcpy( dst.data() + 1, s.output.data(), ( count + 1 ) * sizeof( V4 ) );
		return maxWords;
	}
	uint64_t digest() const {
		const auto& s = state();
		uint64_t h = fold( s.sceneHash, s.cellHash );
		for ( auto v : field.base->uuid.bytes )
			h = fold( h, v );
		const auto real = [&]( float v ) { h = fold( h, std::bit_cast<uint32_t>( v ) ); };
		const auto wide = [&]( double v ) { h = fold( h, std::bit_cast<uint64_t>( v ) ); };
		real( s.originCm.x );
		real( s.originCm.y );
		h = fold( h, s.elapsed );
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
		wide( b.initialM3 );
		wide( b.dripM3 );
		if ( b.ejectedM3 )
			wide( b.ejectedM3 );
		wide( b.incidentM3 );
		wide( b.infiltratedM3 );
		wide( b.evaporatedM3 );
		wide( b.drainedM3 );
		wide( b.overflowM3 );
		wide( b.departedM3 );
		return h;
	}
};
} // namespace orra::physics
