#pragma once
#include "Game/Physics/Grating.hpp"
#include "Game/Physics/StreetFilm.h"
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <type_traits>
#include <optional>
#include <limits>
#include <span>
#include <vector>
#include <utility>

namespace orra::physics::drainage {
struct Patch {
	int cell{};
	float pitchCm{};
	V2 offsetCm{};
	opening::Measure face{};
	unsigned region{};
};
struct Row {
	uint32_t port{};
	V3 centreCm{};
	V2 axis{};
	double sillM{};
	std::vector<Patch> cells{};
	unsigned count{};
	bool dirty{ true };
	double transmission = 1.;
	bool screened{};
};
using Casting = Instance<resources::StreetGrate::Data, Row>;
struct Bed {
	uint32_t port{};
	Solid grains{};
	bool released{};
};
struct Balance {
	double toSumpM3{}, toRoadM3{}, suppliedKg{}, scouredKg{}, suppliedSolidM3{}, scouredM3{};
	liquids::Charge toSump{}, toRoad{};
	// A subset of toSump. A slot intercepts precipitation before it
	// can enter a pore or mix with runoff.
	double throughM3{};
	liquids::Charge through{};
	uint64_t forward{}, reverse{}, refused{}, admitted{};
	// Subset of toSump from paid airborne parcels. Distinct from sky
	// forcing through the same opening and from the pressure-driven share.
	double airborneM3{};
	liquids::Charge airborne{};
	Advection arrested{};
	// Gross inflow from the film. The same receiver also takes intercepted
	// rain and already airborne water, and may return liquid under surcharge.
	double overlandM3() const { return toSumpM3 - throughM3 - airborneM3; }
};
struct Volume {
	double signedM3{};
	liquids::Charge charge{};
};
struct Direct {
	Stage stage( uint32_t ) const { return { -1.e6, 1.e6, 0., {} }; }
	void receive( uint32_t, double, const liquids::Charge& ) const {}
};
// The service boundary is part of a pending pressure solve. It cannot
// turn a connection into a free outlet during stream replacement. The
// world may reconstruct an adapter after a copy, so do not cache pointers.
template <class T>
concept Receiver = requires( T& out, uint32_t port, double volume, const liquids::Charge& charge ) {
	{ std::as_const( out ).stage( port ) } -> std::convertible_to<Stage>;
	out.receive( port, volume, charge );
};
template <class T>
concept GrateReceiver = Receiver<T> && requires( T& out, uint32_t port, double volume,
												 const liquids::Charge& charge, const Advection& load ) {
	{ std::as_const( out ).grateStage( port ) } -> std::convertible_to<Stage>;
	out.receive( port, volume, charge, load );
};
enum class Destination : uint8_t { None, Free, Mounted };
template <Receiver T>
inline constexpr Destination destination =
	std::is_same_v<std::remove_cvref_t<T>, Direct> ? Destination::Free : Destination::Mounted;
struct Stream {
	double areaM2{}, durationS{}, depthM{}, speedMps{}, densityKgM3{}, viscosityPaS{}, roughness2{};
};
struct Contact {
	double bedM{}, depthM{}, remainingM3{};
	Stream skin{};
	double availableM3 = std::numeric_limits<double>::infinity();
};
// Only loose noncohesive stock can leave by this path. The receiving
// chamber accepts the entire serial once. Signed backflow cannot clear
// a cover or implicitly spawn a second parcel of solids.
inline bool entrained( const Solid& item, const Stream& s, double gravity ) {
	const auto d = item.diameterM;
	if ( !( d > 0. && s.depthM >= d && s.durationS * s.speedMps >= d && s.densityKgM3 > 0. &&
			s.viscosityPaS > 0. && gravity > 0. ) )
		return false;
	const double rel = item.dryKg / ( item.volumeM3 * s.densityKgM3 ) - 1.;
	if ( !( rel > 0. ) )
		return false;
	const double nu = s.viscosityPaS / s.densityKgM3;
	const double star = d * std::cbrt( rel * gravity / ( nu * nu ) );
	const double critical = .30 / ( 1. + 1.2 * star ) - .055 * std::expm1( -.020 * star );
	const double tau =
		std::max( 3. * s.viscosityPaS * s.speedMps / s.depthM,
				  s.densityKgM3 * gravity * s.roughness2 * s.speedMps * s.speedMps / std::cbrt( s.depthM ) );
	return tau > critical * rel * gravity * s.densityKgM3 * d;
}
inline bool valid( const Stage& s ) {
	const auto& q = s.offer;
	if ( !( std::isfinite( s.levelM ) && s.acceptM3 >= 0. && std::isfinite( s.acceptM3 ) && s.offerM3 >= 0. &&
			std::isfinite( s.offerM3 ) && std::isfinite( q.enthalpyJ ) && std::isfinite( q.massKg ) &&
			q.saltKg >= 0. && q.saltKg <= liquids::enthalpy::maxSalt * q.massKg * ( 1. + 2.e-14 ) ) )
		return false;
	return s.offerM3 > 0. ? q.massKg > 0. : ( !q.massKg && !q.saltKg && !q.enthalpyJ );
}
inline double transfer( const opening::Measure& face, double groundM, double mobileM, double sillM,
						double levelM, double gravity, double dt, double weir, double orifice ) {
	if ( !( gravity > 0. && dt > 0. && face.clearM2 > 0. && face.clearEdgeM > 0. ) )
		return 0.;
	const double bottom = std::max( groundM, sillM );
	const double road = std::max( bottom, groundM + mobileM ), sump = std::max( bottom, levelM );
	const double delta = road - sump;
	if ( !delta )
		return 0.;
	const double depth = std::max( road, sump ) - bottom;
	const double aperture = std::min( weir * face.clearEdgeM * depth, orifice * face.clearM2 );
	return std::copysign( dt * std::sqrt( 2. * gravity * std::abs( delta ) ) * aperture, delta );
}
class Map {
	static constexpr unsigned maxFaces = 16 * street_film::maximumSide() * street_film::maximumSide();
	static constexpr unsigned layers = 64, maxCovers = 512, maxSolids = 4096;
	std::vector<Casting> meshes;
	std::vector<Aperture> open;
	std::vector<Cover> masks;
	std::vector<Bed> grains;
	Balance totals{};
	uint64_t changes{};
	static constexpr size_t missing = ~size_t{};
	template <class T> static auto find( std::vector<T>& rows, uint64_t id ) {
		return std::lower_bound( rows.begin(), rows.end(), id, []( const auto& a, uint64_t b ) {
			if constexpr ( std::is_same_v<T, Cover> )
				return a.id < b;
			else
				return a.grains.id < b;
		} );
	}
	void refresh( size_t k ) {
		auto& casting = meshes[k];
		auto& row = casting.state;
		auto& answer = open[k];
		std::array<opening::Pane, layers> cover;
		unsigned n = 0;
		for ( const auto& c : masks )
			if ( c.portId == row.port ) {
				if ( n >= cover.size() )
					throw std::logic_error( "Too many covers" );
				cover[n++] = opening::shadow( c, row.centreCm, street_film::contactToleranceCm() );
			}
		// Independently distributed spherical grains have projected area
		// 3 V / (2 d). Their uncovered fraction is a Poisson estimate.
		double occupied = 0.;
		for ( const auto& b : grains )
			if ( b.port == row.port && !b.released )
				occupied += 1.5 * b.grains.volumeM3 / b.grains.diameterM;
		double attenuation = 1.;
		if ( occupied > 0. && answer.areaM2 > 0. )
			attenuation = std::exp( -occupied / answer.areaM2 );
		row.transmission = attenuation;
		row.screened = n > 0;
		answer.areaM2 = answer.edgeM = answer.clearM2 = answer.clearEdgeM = 0.;
		for ( unsigned i = 0; i < row.count; ++i ) {
			auto& p = row.cells[i];
			const auto patch = opening::Pane::cell( { p.offsetCm.x, p.offsetCm.y }, .5 * p.pitchCm );
			p.face = opening::measure( casting.base->data, row.axis, patch, { cover.data(), n } );
			p.face.clearM2 *= attenuation;
			p.face.clearEdgeM *= attenuation;
			answer.areaM2 += p.face.areaM2;
			answer.edgeM += p.face.edgeM;
			answer.clearM2 += p.face.clearM2;
			answer.clearEdgeM += p.face.clearEdgeM;
		}
		row.dirty = true;
		++changes;
	}

public:
	Map() = default;
	Map( const Map& q )
		: meshes( q.meshes ), open( q.open ), masks( q.masks ), grains( q.grains ), totals( q.totals ),
		  changes( q.changes ) {
		if ( !meshes.empty() || !masks.empty() )
			masks.reserve( maxCovers );
		if ( !meshes.empty() || !grains.empty() )
			grains.reserve( maxSolids );
	}
	Map( Map&& ) noexcept = default;
	Map& operator=( const Map& q ) {
		if ( this != &q )
			*this = Map( q );
		return *this;
	}
	Map& operator=( Map&& ) noexcept = default;
	std::span<const Aperture> intakes() const { return open; }
	const auto& account() const { return totals; }
	size_t index( uint32_t port ) const {
		const auto k = std::lower_bound( open.begin(), open.end(), port,
										 []( const auto& a, uint32_t id ) { return a.id < id; } );
		return k == open.end() || k->id != port ? missing : size_t( k - open.begin() );
	}
	const Row* at( uint32_t port ) const {
		const auto k = index( port );
		return k == missing ? nullptr : &meshes[k].state;
	}
	void add( const street_grate::Face& shape, uint32_t port, V3 centreCm, double sill, double pitch,
			  const auto& locate, unsigned divisions = 1 ) {
		if ( !port || !opening::valid( shape ) || !std::isfinite( sill ) || !( pitch >= 50. ) ||
			 !( simd_length_squared( centreCm ) < 1.e14f ) )
			throw std::invalid_argument( "Invalid intake placement" );
		if ( !divisions || divisions > street_film::maximumSide() )
			throw std::invalid_argument( "Unsupported slot subdivision" );
		pitch /= divisions;
		Row r{ port, centreCm, shape.axis, sill };
		const auto& m = shape.base->data;
		const double radius = .5 * std::hypot( double( m.spanCm ), double( m.depthCm ) );
		const int left = int( std::floor( ( centreCm.x - radius ) / pitch ) );
		const int right = int( std::floor( ( centreCm.x + radius ) / pitch ) );
		const int low = int( std::floor( ( centreCm.y - radius ) / pitch ) );
		const int high = int( std::floor( ( centreCm.y + radius ) / pitch ) );
		for ( int y = low; y <= high; ++y )
			for ( int x = left; x <= right; ++x ) {
				const V2 p{ float( ( x + .5 ) * pitch ), float( ( y + .5 ) * pitch ) };
				const int i = locate( p );
				if ( i < 0 )
					continue;
				const auto local = p - centreCm.xy;
				const auto face =
					opening::measure( m, r.axis, opening::Pane::cell( { local.x, local.y }, .5 * pitch ), {} );
				if ( !face.areaM2 )
					continue;
				if ( r.count >= maxFaces )
					throw std::length_error( "Grate exceeds hydraulic chart" );
				auto offset = [&]( int value ) {
					return unsigned( ( value % int( divisions ) + int( divisions ) ) % int( divisions ) );
				};
				r.cells.push_back( { i, float( pitch ), local, face, offset( x ) + divisions * offset( y ) } );
				++r.count;
			}
		if ( r.count )
			meshes.emplace_back( shape.base, r );
	}
	void publish( const Map& prior ) {
		std::sort( meshes.begin(), meshes.end(),
				   []( const Casting& a, const Casting& b ) { return a.state.port < b.state.port; } );
		masks = prior.masks;
		grains = prior.grains;
		totals = prior.totals;
		changes = prior.changes;
		open.reserve( meshes.size() );
		uint32_t last = 0;
		for ( auto& m : meshes ) {
			auto& r = m.state;
			if ( r.port == last )
				throw std::invalid_argument( "Duplicate drain identity" );
			last = r.port;
			Aperture q{ r.port, r.centreCm, r.sillM };
			q.centreCm.z = float( 100. * r.sillM );
			for ( unsigned i = 0; i < r.count; ++i ) {
				const auto& f = r.cells[i].face;
				q.areaM2 += f.areaM2;
				q.edgeM += f.edgeM;
			}
			q.clearM2 = q.areaM2;
			q.clearEdgeM = q.edgeM;
			open.push_back( q );
			if ( !masks.empty() || !grains.empty() )
				refresh( open.size() - 1 );
		}
		if ( !meshes.empty() || !masks.empty() )
			masks.reserve( maxCovers );
		if ( !meshes.empty() || !grains.empty() )
			grains.reserve( maxSolids );
	}
	void resume( const Map& prior ) { totals = prior.totals; }
	uint32_t covered( uint64_t id ) const {
		auto i = std::lower_bound( masks.begin(), masks.end(), id,
								   []( const Cover& q, uint64_t v ) { return q.id < v; } );
		return i != masks.end() && i->id == id ? i->portId : 0;
	}
	bool cover( const Cover& c ) {
		const auto k = index( c.portId );
		if ( k == missing || !opening::valid( c ) )
			return false;
		const auto& grate = meshes[k];
		const auto& d = grate.base->data;
		const auto delta = c.worldCm.xy - grate.state.centreCm.xy;
		if ( 2. * simd_length( delta ) >
			 std::hypot( d.spanCm, d.depthCm ) + std::hypot( c.lengthCm, c.widthCm ) )
			return false;
		const auto projected = opening::shadow( c, grate.state.centreCm, street_film::contactToleranceCm() );
		if ( !opening::supported( d, grate.state.axis, projected ) )
			return false;
		auto i = find( masks, c.id );
		const bool known = i != masks.end() && i->id == c.id;
		const auto old = known ? index( i->portId ) : missing;
		if ( known && old == k && simd_all( i->worldCm == c.worldCm ) && simd_all( i->major == c.major ) &&
			 simd_all( i->normal == c.normal ) && i->lengthCm == c.lengthCm && i->widthCm == c.widthCm &&
			 i->areaCm2 == c.areaCm2 && i->occlusion == c.occlusion && i->dryMassG == c.dryMassG )
			return true;
		if ( !known && masks.size() == maxCovers )
			return false;
		if ( old != k && std::count_if( masks.begin(), masks.end(),
										[&]( const Cover& v ) { return v.portId == c.portId; } ) >= layers )
			return false;
		if ( known )
			*i = c;
		else
			masks.insert( i, c );
		if ( old != missing && old != k )
			refresh( old );
		refresh( k );
		return true;
	}
	bool uncover( uint64_t id ) {
		auto i = find( masks, id );
		if ( i == masks.end() || i->id != id )
			return false;
		const auto k = index( i->portId );
		masks.erase( i );
		if ( k != missing )
			refresh( k );
		else
			++changes;
		return true;
	}
	bool sediment( uint32_t port, const Solid& s ) {
		const auto k = index( port );
		if ( k == missing || !s.id ||
			 !( s.dryKg > 0. && s.volumeM3 > 0. && s.diameterM > 0. &&
				std::isfinite( s.dryKg + s.volumeM3 + s.diameterM ) &&
				std::isfinite( s.dryKg / s.volumeM3 ) ) ||
			 grains.size() == maxSolids )
			return false;
		auto i = find( grains, s.id );
		if ( i != grains.end() && i->grains.id == s.id )
			return false;
		grains.insert( i, Bed{ port, s, false } );
		totals.suppliedKg += s.dryKg;
		totals.suppliedSolidM3 += s.volumeM3;
		refresh( k );
		return true;
	}
	uint64_t revision() const { return changes; }
	uint64_t topology() const {
		uint64_t h = 0;
		auto add = [&]( uint64_t x ) { h = ( h ^ x ) * 1099511628211ull; };
		for ( const auto& c : meshes ) {
			add( c.state.port );
			for ( auto b : c.base->uuid.bytes )
				add( b );
			for ( float v : { c.state.centreCm.x, c.state.centreCm.y, c.state.centreCm.z, c.state.axis.x,
							  c.state.axis.y } )
				add( std::bit_cast<uint32_t>( v ) );
			add( std::bit_cast<uint64_t>( c.state.sillM ) );
		}
		return h;
	}
	uint64_t digest() const {
		auto h = topology();
		if ( !h && !changes )
			return 0;
		auto add = [&]( uint64_t x ) { h = ( h ^ x ) * 1099511628211ull; };
		add( changes );
		for ( const auto& c : masks ) {
			add( c.id );
			add( c.portId );
			for ( auto v : { c.worldCm, c.normal, c.major } )
				for ( int j = 0; j < 3; ++j )
					add( std::bit_cast<uint32_t>( v[j] ) );
			for ( float x : { c.lengthCm, c.widthCm, c.areaCm2, c.occlusion, c.dryMassG } )
				add( std::bit_cast<uint32_t>( x ) );
		}
		for ( const auto& b : grains ) {
			add( b.port );
			add( b.grains.id );
			add( b.released );
			for ( double d : { b.grains.dryKg, b.grains.volumeM3, b.grains.diameterM } )
				add( std::bit_cast<uint64_t>( d ) );
		}
		for ( const auto& q : { totals.toSump, totals.toRoad } )
			for ( double d : { q.massKg, q.saltKg, q.enthalpyJ } )
				add( std::bit_cast<uint64_t>( d ) );
		for ( double d : { totals.toSumpM3, totals.toRoadM3, totals.suppliedKg, totals.scouredKg,
						   totals.suppliedSolidM3, totals.scouredM3 } )
			add( std::bit_cast<uint64_t>( d ) );
		if ( totals.airborneM3 > 0. ) {
			for ( double d : { totals.airborneM3, totals.airborne.massKg, totals.airborne.saltKg,
							   totals.airborne.enthalpyJ, totals.arrested.kineticJ } )
				add( std::bit_cast<uint64_t>( d ) );
			for ( int i = 0; i < 3; ++i )
				add( std::bit_cast<uint32_t>( float( totals.arrested.impulseNs[i] ) ) );
		}
		add( totals.forward );
		add( totals.reverse );
		add( totals.refused );
		add( totals.admitted );
		return h;
	}
	// Changes to a band's wet depths also drive any mounted grates.
	void forEachCell( const auto& visit ) const {
		for ( const auto& casting : meshes ) {
			const auto& row = casting.state;
			for ( unsigned i = 0; i < row.count; ++i )
				visit( row.cells[i].cell );
		}
	}
	void touched( const auto& selected ) {
		for ( auto& casting : meshes ) {
			auto& r = casting.state;
			for ( unsigned i = 0; i < r.count && !r.dirty; ++i )
				r.dirty = selected( r.cells[i].cell );
		}
	}
	bool wake( uint32_t port, const auto& mark ) {
		const auto k = index( port );
		if ( k == missing )
			return false;
		auto& r = meshes[k].state;
		r.dirty = true;
		for ( unsigned i = 0; i < r.count; ++i )
			mark( r.cells[i].cell );
		return true;
	}
	// Resolve a real paid packet rather than a sky sample. The vertical
	// minimum slot profile is the same one integrated by measure(). The
	// sweeping centre meets the top a radius later than a box witness.
	template <GrateReceiver Sink>
	GrateReceipt admit( uint32_t id, int cell, V3 originCm, V3 surfaceCm, double thicknessCm,
						const GrateStrike& p, Sink& sink ) {
		GrateReceipt out{ surfaceCm };
		const auto k = index( id );
		if ( k == missing || !( open[k].clearM2 > 0. ) )
			return out;
		auto& slot = meshes[k];
		auto& row = slot.state;
		bool supported = false;
		for ( unsigned j = 0; j < row.count; ++j )
			if ( row.cells[j].cell == cell && row.cells[j].face.clearM2 > 0. ) {
				supported = true;
				break;
			}
		if ( !supported )
			return out;
		const auto v = p.velocityMps;
		if ( !( v.z < 0.f && p.radiusCm > 0.f && thicknessCm > 0. && simd_length_squared( v ) < 1.e12f ) )
			return out;
		const auto q = p.pointCm - ( row.centreCm - originCm );
		const opening::Point slope{ double( v.x ) / -double( v.z ), double( v.y ) / -double( v.z ) };
		const opening::Point witness{ q.x, q.y };
		const auto cap = witness + slope * p.radiusCm;
		const opening::Sweep path{ cap, cap + slope * thicknessCm, slope, p.radiusCm };
		if ( !opening::clears( slot.base->data, row.axis, path ) )
			return out;
		double transmission = row.transmission;
		if ( row.screened ) {
			for ( const auto& item : masks )
				if ( item.portId == id ) {
					const auto cover = opening::shadow( item, row.centreCm, street_film::contactToleranceCm() );
					if ( !path.clearOf( cover ) )
						transmission *= 1. - cover.opacity;
				}
		}
		if ( !( transmission > 0. ) )
			return out;
		const auto start = std::as_const( sink ).grateStage( id );
		if ( !valid( start ) )
			throw std::domain_error( "Invalid impact chamber" );
		if ( !( start.acceptM3 > 0. ) || start.levelM >= row.sillM )
			return out;
		const double amount = std::min( start.acceptM3, p.volumeM3 * transmission );
		if ( !( amount > 0. ) )
			return out;
		const auto charge = p.water.portion( amount / p.volumeM3 );
		if ( !( charge.massKg > 0. ) || ( amount < p.volumeM3 && !( charge.massKg < p.water.massKg ) ) )
			return out;
		const Advection load{ float( charge.massKg ) * v,
							  .5 * charge.massKg * double( simd_length_squared( v ) ) };
		if ( !( load.impulseNs.z < 0.f ) )
			return out;
		sink.receive( id, amount, charge, load );
		totals.toSumpM3 += amount;
		totals.toSump += charge;
		totals.airborneM3 += amount;
		totals.airborne += charge;
		totals.arrested.impulseNs += load.impulseNs;
		totals.arrested.kineticJ += load.kineticJ;
		++totals.forward;
		row.dirty = true;
		return { surfaceCm, amount, charge, load };
	}
	// Integrate each aperture once per physical weather sample. A cover
	// arriving inside a slower film interval cannot capture older rain.
	// A full or submerged opening leaves its share with the street.
	template <Receiver Sink, class Read, class Debit>
	void intercept( Sink& sink, const Volume& rain, double cellM2, const Read& openSky, const Debit& debit ) {
		if ( !( rain.signedM3 > 0. ) )
			return;
		for ( size_t k = 0; k < meshes.size(); ++k ) {
			auto& r = meshes[k].state;
			if ( !( open[k].clearM2 > 0. ) )
				continue;
			std::array<double, maxFaces> wanted;
			double sum = 0.;
			for ( unsigned j = 0; j < r.count; ++j ) {
				const auto& p = r.cells[j];
				double exposed;
				if constexpr ( requires { openSky( p.cell, r.sillM, p.region ); } )
					exposed = openSky( p.cell, r.sillM, p.region );
				else
					exposed = openSky( p.cell, r.sillM );
				const double f = exposed * p.face.clearM2 / cellM2;
				wanted[j] = f;
				sum += f;
			}
			if ( !( sum > 0. ) )
				continue;
			const Stage start = std::as_const( sink ).stage( r.port );
			if ( !valid( start ) )
				throw std::domain_error( "Invalid chamber for precipitation" );
			if ( !( start.acceptM3 > 0. ) || start.levelM >= r.sillM )
				continue;
			const double offered = rain.signedM3 * sum;
			const double accepted = std::min( start.acceptM3, offered );
			const double weight = accepted / rain.signedM3;
			const auto q = rain.charge;
			const Volume paid{ accepted, { weight * q.massKg, weight * q.saltKg, weight * q.enthalpyJ } };
			sink.receive( r.port, paid.signedM3, std::as_const( paid.charge ) );
			for ( unsigned j = 0; j < r.count; ++j )
				if ( wanted[j] > 0. ) {
					const auto& patch = r.cells[j];
					double part = ( wanted[j] / sum ) * ( accepted / rain.signedM3 );
					if constexpr ( requires { debit( patch.cell, part, patch.region ); } )
						debit( patch.cell, part, patch.region );
					else
						debit( patch.cell, part );
				}
			totals.toSumpM3 += paid.signedM3;
			totals.throughM3 += paid.signedM3;
			totals.toSump += paid.charge;
			totals.through += paid.charge;
			++totals.forward;
			r.dirty = true;
		}
	}
	template <Receiver Sink, class Read, class Apply>
	void service( Sink& sink, double gravity, double dt, double area, double weir, double orifice,
				  const Read& read, const Apply& move ) {
		for ( size_t k = 0; k < meshes.size(); ++k ) {
			auto& r = meshes[k].state;
			if ( !r.dirty )
				continue;
			r.dirty = false;
			if ( !open[k].clearM2 || !open[k].clearEdgeM )
				continue;
			const Stage start = std::as_const( sink ).stage( r.port );
			if ( !valid( start ) )
				throw std::domain_error( "Invalid chamber stage" );
			if ( !start.offerM3 && !start.acceptM3 )
				continue;
			const auto gate = std::max( r.sillM, start.levelM );
			const auto observe = [&]( const Patch& p ) {
				if constexpr ( requires { read( p.cell, p.region, gate ); } )
					return read( p.cell, p.region, gate );
				else
					return read( p.cell );
			};
			const auto exchange = [&]( const Patch& p, const Volume& q ) {
				if constexpr ( requires { move( p.cell, q, p.region ); } )
					return move( p.cell, q, p.region );
				else
					return move( p.cell, q );
			};
			const auto evaluate = [&]( const Patch& p ) {
				const auto c = observe( p );
				const double local = std::min( area, .0001 * p.pitchCm * p.pitchCm );
				const auto depth = c.depthM;
				const double dz = c.bedM + depth - std::max( { r.sillM, c.bedM, start.levelM } );
				// The weir perimeter is an inlet-scale constraint. A small
				// fragment inside a slot has real throat area, but may own
				// none of the outer perimeter. Apportion its capacity by
				// clear area so dividing a level grate cannot change its flow
				// or disable an interior opening. Retain the surveyed physical
				// perimeter on the original patch for inspection and covers.
				auto hydraulic = p.face;
				hydraulic.clearEdgeM = open[k].clearEdgeM * ( hydraulic.clearM2 / open[k].clearM2 );
				const double wanted =
					transfer( hydraulic, c.bedM, depth, r.sillM, start.levelM, gravity, dt, weir, orifice );
				if ( wanted > 0. )
					return std::min( { wanted, local * std::max( 0., dz ), c.availableM3 } );
				return -std::min( { -wanted, c.remainingM3, local * std::max( 0., -dz ) } );
			};
			// Read every initial head before any write. Opposed crossings
			// are separate conserved transfers, even if net volume is zero.
			std::array<double, maxFaces> proposed;
			double down = 0., up = 0.;
			for ( unsigned j = 0; j < r.count; ++j ) {
				const double want = evaluate( r.cells[j] );
				proposed[j] = want;
				( want > 0. ? down : up ) += std::abs( want );
			}
			const double fwd = down > 0. ? std::min( 1., start.acceptM3 / down ) : 0.;
			const double rev = up > 0. ? std::min( 1., start.offerM3 / up ) : 0.;
			Volume taken{}, given{};
			std::array<Stream, maxFaces> skin{};
			unsigned running = 0;
			for ( unsigned j = 0; j < r.count; ++j ) {
				const auto& p = r.cells[j];
				if ( proposed[j] > 0. && fwd ) {
					const auto issue = std::min( proposed[j] * fwd, start.acceptM3 - taken.signedM3 );
					if ( !( issue > 0. ) )
						continue;
					const auto before = observe( p ).skin;
					const auto accepted = exchange( p, Volume{ issue, {} } );
					if ( !accepted.signedM3 )
						continue;
					taken.signedM3 += accepted.signedM3;
					taken.charge += accepted.charge;
					skin[running++] = before;
				} else if ( proposed[j] < 0. && rev ) {
					const auto issue = std::min( -proposed[j] * rev, start.offerM3 + given.signedM3 );
					if ( !( issue > 0. ) )
						continue;
					const auto accepted =
						exchange( p, Volume{ -issue, start.offer.portion( issue / start.offerM3 ) } );
					given.signedM3 += accepted.signedM3;
					given.charge += accepted.charge;
				}
			}
			// Remove the offered chamber parcel before paying any new inflow.
			if ( given.signedM3 < 0. ) {
				totals.toRoadM3 -= given.signedM3;
				totals.toRoad += given.charge;
				sink.receive( r.port, given.signedM3, std::as_const( given.charge ) );
				++totals.reverse;
			}
			if ( taken.signedM3 > 0. ) {
				totals.toSumpM3 += taken.signedM3;
				totals.toSump += taken.charge;
				sink.receive( r.port, taken.signedM3, std::as_const( taken.charge ) );
				++totals.forward;
			}
			if constexpr ( requires( const Solid& d ) { sink.trySediment( r.port, d ); } ) {
				if ( grains.empty() || !running )
					continue;
				bool changed = false;
				double carrier = taken.signedM3;
				for ( auto& s : grains ) {
					if ( s.port != r.port || s.released || s.grains.volumeM3 > carrier )
						continue;
					const auto& stock = s.grains;
					const auto& plate = meshes[k].base->data;
					const auto gap = .01 * ( plate.spanCm / plate.ribsPerBank - plate.footCm );
					if ( stock.diameterM > gap ||
						 !std::any_of( skin.begin(), skin.begin() + running,
									   [&]( const auto& v ) { return entrained( stock, v, gravity ); } ) )
						continue;
					if ( !sink.trySediment( r.port, stock ) ) {
						++totals.refused;
						continue;
					}
					s.released = changed = true;
					totals.scouredKg += stock.dryKg;
					totals.scouredM3 += stock.volumeM3;
					carrier -= stock.volumeM3;
					++totals.admitted;
				}
				if ( changed )
					refresh( k );
			}
		}
	}
};
} // namespace orra::physics::drainage
