#pragma once
#include "Game/Physics/TreadSurface.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/PavementContact.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include <numbers>

namespace orra::physics::tread {
// Side-specific links in the current solver's cm frame. This is a cache
// of two accepted poses. A reset, missing body or cut starts a new pair.
struct Pose {
	std::array<M4, 2> link{};
	V3 originCm{};
	Entity owner{};
	bool valid{};
};
inline V3 transform( const M4& m, V4 p ) {
	return ( m.columns[3] + m.columns[0] * p.x + m.columns[1] * p.y + m.columns[2] * p.z ).xyz;
}
struct Bounds {
	V3 low, high;
	Bounds( const Panel& f, const M4& m ) {
		const auto c = transform( m, simd_make_float4( .5f * ( f.low + f.high ), 1.f ) );
		const V3 axes = .5f * ( f.high - f.low );
		const V3 half = simd_abs( m.columns[0].xyz ) * axes.x + simd_abs( m.columns[1].xyz ) * axes.y +
						simd_abs( m.columns[2].xyz ) * axes.z;
		low = c - half;
		high = c + half;
	}
};
struct Patch {
	V3 cellCm{}, rim[2]{}, moment{};
	V2 outward{};
	float lo{}, hi{}, start{};
	double footprintM2{}, sweptM3{}, weightedX{}, weightedY{};
	unsigned samples{};
	int x{}, y{};
	double bestM3{};
};
struct Contact {
	// Reserve room for a shoe spanning several fine hydraulic faces.
	// Refuse a discontinuous or oversized sweep before any transfer.
	std::array<Patch, 96> patches{};
	unsigned count{};
	double footprintM2{};
	bool discontinuity{};
};
struct Previous {
	const StreetFilm& water;
	M4 from, to;
};
enum class Fault : uint8_t { Side, Invalid, Extent };
struct Outsole;
struct Inspect {
	using Receivers = Components<Outsole>;
	using Services = Previous;
	using Reply = Contact;
	using Error = Fault;
	unsigned side;
	Reply initial() const { return {}; }
};
inline bool clip( float from, float delta, float a, float b, float& in, float& out ) {
	if ( delta == 0 )
		return from >= a && from < b;
	float ta = ( a - from ) / delta, tb = ( b - from ) / delta;
	in = std::max( in, std::min( ta, tb ) );
	out = std::min( out, std::max( ta, tb ) );
	return in < out;
}
// Split a moving column at hydraulic cell faces. Use only the downward
// part inside the mobile layer. This also handles endpoint tunneling.
inline void overlap( Patch& patch, V3 a, V3 b, float area, float hCm ) {
	const V3 d = b - a;
	if ( d.z >= 0 || a.z <= 0 || b.z >= hCm )
		return;
	float enter = std::max( 0.f, ( a.z - hCm ) / -d.z );
	float exit = std::min( 1.f, a.z / -d.z );
	constexpr float half = street_film::spacingCm() * .5f;
	if ( !( enter < exit ) || !clip( a.x, d.x, patch.cellCm.x - half, patch.cellCm.x + half, enter, exit ) ||
		 !clip( a.y, d.y, patch.cellCm.y - half, patch.cellCm.y + half, enter, exit ) )
		return;
	const float t = .5f * ( enter + exit );
	const auto p = a + d * t;
	const float along = simd_dot( p.xy, patch.outward );
	if ( !patch.samples || along < patch.lo ) {
		patch.lo = along;
		patch.rim[0] = p;
	}
	if ( !patch.samples || along > patch.hi ) {
		patch.hi = along;
		patch.rim[1] = p;
	}
	++patch.samples;
	patch.moment += area * d;
	patch.footprintM2 += area;
	const double swept = .01 * area * double( -d.z ) * ( exit - enter );
	patch.sweptM3 += swept;
	patch.weightedX += swept * ( p.x - patch.cellCm.x );
	patch.weightedY += swept * ( p.y - patch.cellCm.y );
	patch.start = std::max( patch.start, enter );
}
using Sample = fx::Result<Contact, Fault>;
inline Sample contactSurvey( const Panel& f, const Previous& service, V2 right, float coverage ) {
	const auto& [water, old, now] = service;
	pavement::contact::Sweep sweep( water );
	Contact result{};
	for ( const auto& point : f.points ) {
		const V3 a = transform( old, point ), b = transform( now, point );
		const auto covered = sweep.cut( a, b );
		if ( !( covered > 0. ) )
			continue;
		const auto d = b - a;
		const double area = double( point.w ) * coverage;
		// Split the projected area of a quadrature point among its touched
		// wet intervals once. Swept volume uses their actual durations.
		for ( const auto& touch : sweep.pieces ) {
			unsigned i = 0;
			for ( ; i < result.count; ++i )
				if ( result.patches[i].x == touch.x && result.patches[i].y == touch.y )
					break;
			if ( i == result.count ) {
				if ( i >= result.patches.size() )
					return Sample::failure( Fault::Extent );
				auto& p = result.patches[i];
				p.cellCm = touch.witness;
				p.x = touch.x;
				p.y = touch.y;
				p.outward = right;
				++result.count;
			}
			auto& p = result.patches[i];
			const auto rim = simd_make_float3( touch.witness.xy, touch.levelCm );
			const float along = simd_dot( touch.witness.xy, right );
			if ( !p.samples || along < p.lo ) {
				p.lo = along;
				p.rim[0] = rim;
			}
			if ( !p.samples || along > p.hi ) {
				p.hi = along;
				p.rim[1] = rim;
			}
			const double swept = .01 * area * -double( d.z ) * touch.duration();
			if ( swept > p.bestM3 ) {
				p.weightedX += p.sweptM3 * ( p.cellCm.x - touch.witness.x );
				p.weightedY += p.sweptM3 * ( p.cellCm.y - touch.witness.y );
				p.cellCm = touch.witness;
				p.bestM3 = swept;
			}
			const double part = area * ( touch.duration() / covered );
			++p.samples;
			p.moment += float( part ) * d;
			p.footprintM2 += part;
			p.sweptM3 += swept;
			p.weightedX += swept * ( touch.witness.x - p.cellCm.x );
			p.weightedY += swept * ( touch.witness.y - p.cellCm.y );
			p.start = std::max( p.start, float( touch.lower ) );
			result.footprintM2 += part;
		}
	}
	return Sample::success( result );
}

inline Sample inspect( const Panel& f, const Previous& service ) {
	Contact result{};
	const auto& [water, old, now] = service;
	const Bounds a( f, old ), b( f, now );
	const auto low = simd_min( a.low, b.low ), high = simd_max( a.high, b.high );
	if ( !( simd_length_squared( low ) < 1.e14f && simd_length_squared( high ) < 1.e14f ) )
		return Sample::failure( Fault::Invalid );
	if ( simd_distance_squared( old.columns[3].xyz, now.columns[3].xyz ) >= 150.f * 150.f ) {
		result.discontinuity = true;
		return Sample::success( result );
	}
	const float coverage = .5f * ( old.columns[2].z + now.columns[2].z );
	const bool surveyed = water.subdivisions() != 0;
	const float allowance = surveyed ? street_film::contactToleranceCm() : 0.f;
	const float upper = .1f * water.source().data.maximumDepthMm + allowance;
	if ( coverage <= 0 || high.z <= -allowance || ( !surveyed && ( b.low.z >= upper || low.z > upper ) ) ||
		 simd_any( simd_max( low.xy, -high.xy ) > StreetFilm::reachCm ) )
		return Sample::success( result );
	// A translating foot with a stationary vertical chart cannot
	// squeeze liquid. Sliding resistance is a distinct constraint.
	if ( old.columns[3].z <= now.columns[3].z && old.columns[0].z == now.columns[0].z &&
		 old.columns[1].z == now.columns[1].z && old.columns[2].z == now.columns[2].z )
		return Sample::success( result );
	constexpr float pitch = street_film::spacingCm();
	const int x0 = int( std::floor( low.x / pitch ) ), x1 = int( std::floor( high.x / pitch ) );
	const int y0 = int( std::floor( low.y / pitch ) ), y1 = int( std::floor( high.y / pitch ) );
	if ( x1 - x0 > 8 || y1 - y0 > 8 )
		return Sample::failure( Fault::Extent );
	const V2 raw = now.columns[1].xy;
	const V2 right = simd_length_squared( raw ) > 1.e-8f ? simd_normalize( raw ) : V2{ 0, 1 };
	if ( surveyed ) {
		// The maximum stored mean depth of a parent block is not a
		// maximum elevation for a charged groove. Query the actual span.
		const double dx = double( pitch ) / water.subdivisions();
		for ( int y = int( std::floor( low.y / dx ) ); y <= int( std::floor( high.y / dx ) ); ++y )
			for ( int x = int( std::floor( low.x / dx ) ); x <= int( std::floor( high.x / dx ) ); ++x ) {
				auto line = water.waterlineCm( { float( dx * ( x + .5 ) ), float( dx * ( y + .5 ) ) } );
				if ( line && *line > b.low.z )
					return contactSurvey( f, service, right, coverage );
			}
		return Sample::success( result );
	}
	for ( int y = y0; y <= y1; ++y )
		for ( int x = x0; x <= x1; ++x ) {
			Patch candidate{};
			candidate.cellCm = V3{ pitch * ( x + .5f ), pitch * ( y + .5f ), 0 };
			const auto c = water.column( candidate.cellCm );
			if ( !( c.depthM > 0 ) || b.low.z >= 100. * c.depthM )
				continue;
			candidate.outward = right;
			for ( const auto& point : f.points )
				overlap( candidate, transform( old, point ), transform( now, point ), point.w * coverage,
						 float( 100. * c.depthM ) );
			if ( !candidate.samples )
				continue;
			if ( result.count == result.patches.size() )
				return Sample::failure( Fault::Extent );
			result.footprintM2 += candidate.footprintM2;
			result.patches[result.count++] = candidate;
		}
	return Sample::success( result );
}
struct Outsole {
	Instance<Response, std::shared_ptr<const Pair>> shape;
	auto receive( const Inspect& request, const Contact& ) const {
		return fx::defer<Contact, Fault, Previous>(
			[model = shape.state, i = request.side]( const Previous& before ) {
				if ( !model )
					return Sample::failure( Fault::Invalid );
				if ( i >= model->sole.size() )
					return Sample::failure( Fault::Side );
				return inspect( model->sole[i], before );
			} );
	}
};

// Only flow accepted by the flight owner leaves the mobile reservoir.
// The surrounding film and tread still constrain the contact. No extra
// force is applied to the already posed parent.
struct Result {
	double sweptM3{}, displacedM3{}, ejectedM3{}, workJ{}, launchJ{}, viscousJ{};
	V3 boundaryNs{};
	double routedM3{}, retainedM3{}, sheetWorkJ{}, sheetLossJ{}, pressurePendingJ{};
	V2 supportNs{};
	unsigned contacts{}, pairs{}, blocked{};
};
inline void press( StreetFilm& water, roof::Flights& flight, const Contact& contact, const Response& law,
				   float massKg, float gravity, uint32_t source, uint64_t& cursor, Result& total ) {
	if ( !contact.count )
		return;
	if ( !( contact.count <= contact.patches.size() && massKg > 0 && massKg <= 10000 &&
			contact.footprintM2 > 0 && gravity >= 0 && gravity < 1.e5 && source ) )
		throw std::invalid_argument( "Invalid foot load" );
	constexpr double dt = SimulationTick;

	std::array<street_film::Squeeze, std::tuple_size_v<decltype( contact.patches )>> pending;
	unsigned count = 0;
	for ( unsigned j = 0; j < contact.count; ++j ) {
		const auto& q = contact.patches[j];
		const auto sheet = water.column( q.cellCm );
		const double rho = sheet.densityKgM3, tension = sheet.tensionNm;
		if ( !( sheet.depthM > 0 && q.sweptM3 > 0 && q.footprintM2 > 0 ) )
			continue;
		const auto motion = q.moment * float( .01 / ( q.footprintM2 * dt ) );
		const double vn = -motion.z;
		const double effective = double( massKg ) * q.footprintM2 / contact.footprintM2;
		const double normal = effective * vn;
		if ( !( normal > 0 ) )
			continue;
		++total.contacts;
		const auto friction =
			water.shear( { q.cellCm, motion, float( q.footprintM2 ), float( normal ), 0, float( dt ) } );
		total.viscousJ += friction.lossJ;
		total.boundaryNs += friction.bodyNs;
		const double pressure = normal / ( dt * q.footprintM2 );
		const double share = water.source().data.squeezeLoadFraction;
		const double root =
			street_film::squeezeRoot( pressure, dt, sheet.depthM, q.footprintM2, share, sheet.viscosityPaS );
		// The wetted gap cannot expel more than was crossed, squeezed
		// by the load, or present. The subcell remainder stays mobile.
		const double depth = sheet.depthM * ( root - 1. ) / root;
		const double moved = std::min( { q.sweptM3, depth * q.footprintM2, sheet.availableM3 } );
		const double available = std::min( .5 * effective * vn * vn, share * pressure * moved );
		total.sweptM3 += q.sweptM3;
		total.displacedM3 += moved;
		total.workJ += available;
		// Finish every loaded patch's shear and flight admission before
		// exchanging water. A neighbouring contact in this sweep cannot
		// claim a fresh deposit as a second swept volume.
		const auto centre =
			q.cellCm + V3{ float( q.weightedX / q.sweptM3 ), float( q.weightedY / q.sweptM3 ), 0 };
		auto& push = pending[count++];
		push = { q.cellCm, centre, q.footprintM2, moved, available, gravity, float( dt ) };
		const double R = std::sqrt( q.footprintM2 / std::numbers::pi );
		const double we = rho * R * vn * vn / tension;
		if ( !( we > law.onsetWe && available > 0 && q.hi > q.lo ) )
			continue;
		const double fraction = law.breakupFraction * ( 1. - law.onsetWe / we );
		const double capillary = gravity > 0 ? std::sqrt( tension / ( rho * gravity ) ) : sheet.depthM;
		const double r =
			std::max( .0005 * law.minDiameterMm, law.capillaryScale * std::min( capillary, sheet.depthM ) );
		const double up = law.upShare * vn, edge = law.rimShare * vn;
		// Compute the energy increment in the advecting sheet frame.
		// Opposing horizontal impulses cancel. Charge the new surface
		// and the initial lift above the free surface exactly once.
		const double specific = .5 * ( up * up + edge * edge ) + gravity * r + 3. * tension / ( rho * r );
		// Lifting a finite slice to the previous free surface also costs
		// rho*g*V^2/(2*cell area). Use the cancellation-safe volume root.
		const double budget = available / rho;
		const double cap =
			2. * budget /
			( specific + std::sqrt( specific * specific + 2. * gravity * budget / street_film::area ) );
		double issue = std::min( fraction * moved, cap );
		// An opening spanning only part of a sloping joint has a higher
		// lift cost than the flat, fully wet upper bound.
		if ( water.subdivisions() && issue > 0. ) {
			auto fits = [&]( double v ) {
				return specific * v + gravity * water.liftMomentM4( q.cellCm, v ) <= budget;
			};
			if ( !fits( issue ) ) {
				double a = 0., b = issue;
				for ( int i = 0; i < 34; ++i ) {
					double v = .5 * ( a + b );
					if ( fits( v ) )
						a = v;
					else
						b = v;
				}
				issue = a;
			}
		}
		const double minimum = ( 8. / 3. ) * std::numbers::pi * r * r * r;
		if ( !( issue >= minimum ) )
			continue;
		const auto serial = cursor + 1;
		const auto seed = roof::mixSeed( source ^ uint32_t( serial ) ^ uint32_t( serial >> 32 ) );
		const bool accepted =
			water.lift( q.cellCm, issue, [&]( double volume, V2 current, const liquids::Charge& cargo ) {
				if ( volume < minimum * ( 1. - 1.e-6 ) )
					return false;
				auto rim = [&]( unsigned i ) {
					roof::Parcel p;
					p.phase = roof::Phase::Spray;
					p.source = source;
					p.serial = serial;
					p.seed = seed ^ ( i ? 0x6a09e667u : 0u );
					p.volumeM3 = .5 * volume;
					if ( cargo.massKg > 0. )
						p.water = { cargo.portion( .5 ), float( sheet.tensionNm ),
									float( sheet.viscosityPaS ) };
					p.start = q.start;
					p.centreCm = q.rim[i];
					p.centreCm.z = water.subdivisions() ? sheet.levelCm + float( 100. * r )
														: 100.f * float( sheet.depthM + r );
					p.radiusCm = p.inletCm = float( 100. * r );
					p.velocityMps = simd_make_float3( current + ( i ? 1.f : -1.f ) * float( edge ) * q.outward,
													  float( up ) );
					p.inletMps = simd_length( p.velocityMps );
					return p;
				};
				const double spend = volume * rho * specific;
				const double lift = rho * gravity * water.liftMomentM4( q.cellCm, volume );
				if ( spend + lift > available * ( 1. + 1.e-8 ) )
					return false;
				if ( !flight.sprayPair( rim( 0 ), rim( 1 ), spend ) )
					return false;
				push.mobileM3 -= volume;
				push.availableJ -= spend + lift;
				total.sheetWorkJ += lift;
				total.ejectedM3 += volume;
				total.launchJ += spend;
				total.boundaryNs.z -= float( rho * volume * up );
				++total.pairs;
				return true;
			} );
		if ( accepted )
			cursor = serial;
		else
			++total.blocked;
	}
	for ( unsigned j = 0; j < count; ++j ) {
		const auto routed = water.squeeze( pending[j] );
		total.routedM3 += routed.routedM3;
		total.retainedM3 += routed.retainedM3;
		total.sheetWorkJ += routed.workJ;
		total.pressurePendingJ += routed.pendingJ;
		total.sheetLossJ += routed.lossJ;
		total.supportNs += routed.supportNs;
	}
}

// The same bind used by the submitted surface is shared across snapshots.
inline void bind( Registry& world, Entity owner, const Mesh& mesh, std::array<unsigned, 2> parts,
				  const Profile& profile ) {
	const auto& d = profile.data;
	if ( !world.alive( owner ) || !profile.uuid ||
		 !( d.onsetWe > 0 && d.breakupFraction > 0 && d.breakupFraction <= 1 && d.upShare > 0 &&
			d.upShare <= 1 && d.rimShare > 0 && d.rimShare <= 1 && d.capillaryScale > 0 &&
			d.capillaryScale <= 1 && d.minDiameterMm > 0 && d.minDiameterMm < 4 ) )
		throw std::invalid_argument( "Invalid shoe material" );
	Outsole component{ { &profile, fit( mesh, parts, d ) } };
	if ( !world.attach( owner, std::move( component ) ) )
		throw std::logic_error( "Duplicate tread surfaces" );
}
inline M4 facing( const M4& link, float yaw, V3 base ) {
	const float cs = std::cos( yaw ), sn = std::sin( yaw );
	M4 out = link;
	for ( unsigned i = 0; i < 4; ++i ) {
		const V2 v = link.columns[i].xy;
		out.columns[i].xy = V2{ cs * v.x - sn * v.y, sn * v.x + cs * v.y };
	}
	out.columns[3].xyz += base;
	return out;
}
struct Sweep {
	Pose previous{};
	uint64_t sequence{};
	Result total{};
	void commit( const Registry& entities, const Pose& next, StreetFilm& sheet, roof::Flights& flight,
				 V2 massKg, float gravity ) {
		if ( !next.valid || !next.owner )
			throw std::invalid_argument( "Missing support owner" );
		const auto* sole = entities.get<Outsole>( next.owner );
		if ( !sole ) {
			if ( previous.valid && previous.owner == next.owner )
				throw std::logic_error( "Lost bound sole" );
			return; // Probe-only clients with no evaluated shoe component.
		}
		const auto& material = sole->shape.base->data;
		if ( previous.valid && previous.owner == next.owner && sheet.hasPavingFilm() ) {
			const V3 shift = previous.originCm - next.originCm;
			for ( unsigned k : { 0u, 1u } ) {
				auto before = previous.link[k];
				before.columns[3].xyz += shift;
				const auto& after = next.link[k];
				const bool equal = simd_all( before.columns[3] == after.columns[3] ) &&
								   simd_all( before.columns[2] == after.columns[2] ) &&
								   simd_all( before.columns[1] == after.columns[1] ) &&
								   simd_all( before.columns[0] == after.columns[0] );
				if ( equal )
					continue;
				auto resolved = next.owner.send( Inspect{ k } )
									.run( Context<Previous>{ entities, { sheet, before, after } } );
				if ( !resolved )
					throw std::logic_error( "Invalid surface delivery" );
				// Reserve the high bit for material which originated on a
				// support rather than a roof lip. Flight IDs are independent.
				press( sheet, flight, resolved.value(), material, massKg[k], gravity, 0x80000000u | k, sequence,
					   total );
			}
		}
		previous = next;
	}
};
} // namespace orra::physics::tread
