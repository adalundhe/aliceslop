#pragma once
#include "Game/Enemies/KilnRig.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/City/Exposure.hpp"

namespace orra::kiln {
// Two live chains serve the mechanical sleeve stop. Only Exchange can
// decide whether a moving crown, casting or fore-shoe made contact.
constexpr float legRadius( bool lower ) {
	return lower ? 5.78f : 7.84f;
}
struct Legs {
	std::array<V3, 6> sites{}; // hip, knee and ankle per side
	bool present = false;
	void check() const {
		for ( auto p : sites )
			if ( !std::isfinite( simd_length_squared( p ) ) || ( !present && simd_length_squared( p ) > 0 ) )
				throw std::invalid_argument( "Invalid Kiln Maw leg site" );
		if ( !present )
			return;
		for ( int i : { 0, 1, 3, 4 } ) {
			const float length = simd_distance( sites[i], sites[i + 1] );
			if ( !( length >= 17 && length <= 60 ) )
				throw std::invalid_argument( "Incomplete Kiln Maw leg chain" );
		}
	}
};
struct Trace {
	V3 aim{};
	Legs legs{};
};
inline Trace local( V3 offset, Legs legs ) {
	constexpr V3 flip{ -1, -1, 1 };
	if ( legs.present )
		for ( auto& p : legs.sites )
			p = ( p + offset ) * flip;
	return { offset * flip, legs };
}
inline Trace mixTrace( const Trace& a, const Trace& b, float u ) {
	auto out = b;
	out.aim = a.aim + ( b.aim - a.aim ) * u;
	out.legs.present = a.legs.present && b.legs.present;
	for ( int i = 0; i < 6; i++ ) {
		auto start = a.legs.sites[i];
		out.legs.sites[i] = out.legs.present ? start + ( b.legs.sites[i] - start ) * u : V3{};
	}
	return out;
}
inline Legs pivots( const applause::Receipt& body ) {
	using R = applause::Receipt;
	const unsigned first = body.start[R::Legs], count = body.start[R::Count];
	if ( count == first )
		return {};
	if ( first > R::capacity - 20 || count != first + 20 )
		throw std::invalid_argument( "Missing Kiln Maw leg chain" );
	Legs result{};
	result.present = true;
	for ( int i = 0; i < 2; ++i ) {
		const unsigned base = first + 10 * i;
		for ( int k = 0; k < 10; ++k ) {
			const int part = ( k < 4 ? anatomy::ThighL : k == 9 ? anatomy::FootL : anatomy::CalfL ) + 3 * i;
			if ( body.parts[base + k] != part )
				throw std::invalid_argument( "Misbound Kiln Maw leg chain" );
		}
		result.sites[3 * i] = body.sites[base].xyz;
		result.sites[3 * i + 1] = body.sites[base + 4].xyz;
		result.sites[3 * i + 2] = body.sites[base + 9].xyz;
	}
	result.check();
	return result;
}

enum Mount : uint8_t { Brow = 12, Mandible, ForeL, ForeR };
constexpr V3 halfTurn{ -1, -1, 1 };

struct Witness {
	impact::Location source{};
	V4 uv{};
	uint32_t index = 0;
	bool tooth() const { return source.part < Brow; }
	bool paw() const { return source.part >= ForeL; }
	V3 posed( const Fingers& f ) const { return kilnPoint( source.bindCm, uv, f, false ); }
	float radius() const { return tooth() ? .32f : paw() ? .86f : 1.31f; }
	bool armed( const Fingers& f ) const {
		unsigned mask = 1u << source.part;
		if ( tooth() )
			mask |= 1u << ( uv.z == 5 ? Mandible : Brow );
		return ( ( f.disabled | f.detached ) & mask ) == 0;
	}
	impact::Shape shape( const Fingers& f ) const {
		using impact::Action;
		using impact::Object;
		const float drive = 1.f - .49f * f.sheet[0].w;
		if ( tooth() )
			return { Object::Porcelain, Action::Pierce, ( uv.z == 4 ? 9.8f : 6.4f ) * drive, { .92f, .58f } };
		if ( paw() )
			return { Object::Claw, Action::Pin, 16.5f * drive, { 4.3f, 2.1f } };
		if ( source.part == Brow )
			return { Object::Steel, Action::Strike, 26.f * drive, { 14.6f, 8.9f } };
		return { Object::Steel, Action::Sweep, 12.4f * drive, { 8.f, 3.8f } };
	}
	impact::Part material() const {
		using impact::Medium;
		if ( tooth() )
			return { Medium::Porcelain, uv.z == 4 ? 5.2f : 3.4f, 1.89f, 1.24f, true };
		if ( paw() )
			return { Medium::Iron, 15.1f, 1.13f, 1.72f, false };
		if ( uv.x == 7 || uv.x == 8 )
			return { Medium::Porcelain, 12.8f, .93f, .91f, false };
		return source.part == Brow ? impact::Part{ Medium::Iron, 28.4f, .93f, .81f, false }
								   : impact::Part{ Medium::Iron, 10.7f, 1.07f, 1.61f, false };
	}
};
struct Bite {
	static constexpr unsigned features = 32, cells = 384;
	std::array<Witness, features> sites{};
	std::array<Witness, cells> contour{};
	const Witness& cast( unsigned k ) const { return k < features ? sites[k] : contour.at( k - features ); }
	struct Guard {
		V3 point{};
		int link = 0;
		uint32_t chip = 0;
		V3 behind{};
		uint32_t index = 0;
	};
	std::array<Guard, cells> guards{};
	int fitted = 0;
	bool ready = false;
	void bind( const Mesh& mesh, uint32_t start, uint32_t count ) {
		*this = {};
		if ( !count || count % 3 || size_t( start ) + count > mesh.indices.size() )
			throw std::invalid_argument( "Missing Kiln Maw teeth" );
		int upper = 0, left = 0;
		std::array<Guard, 24 * 20 * 2> chart{};
		std::array<float, 32> reach{};
		for ( size_t i = start; i < size_t( start ) + count; i++ ) {
			const auto id = mesh.indices[i];
			const auto& v = mesh.vertices.at( id );
			const auto link = int( v.uv.z ), slot = kilnSite( v.uv );
			if ( slot < 0 )
				continue;
			auto set = [&]( unsigned k ) {
				impact::Location loc{ v.p.xyz, v.n.xyz, uint8_t( slot ) };
				if ( !loc.valid() )
					throw std::runtime_error( "Invalid Kiln Maw witness" );
				sites.at( k ) = { loc, v.uv, id };
				reach[k] = v.p.x;
			};
			if ( ( link == 4 || link == 5 ) && v.p.x >= 24.f && kilnSlice( v.uv ) != 2 ) {
				if ( !( std::abs( v.p.y ) < 64.f && std::abs( v.p.z ) < 64.f && v.p.x < 64.f ) )
					throw std::runtime_error( "Invalid Kiln Maw stop" );
				const int y = std::clamp( int( floorf( .666667f * v.p.y ) ) + 12, 0, 23 );
				const int z = std::clamp( int( floorf( .4f * v.p.z ) ) + 10, 0, 19 );
				auto& best = chart[y + 24 * z + ( link - 4 ) * 480];
				const bool tip = kilnSlice( v.uv ) == 1;
				if ( !tip && v.p.x > best.behind.x )
					best.behind = v.p.xyz;
				if ( v.p.x > best.point.x )
					best = { v.p.xyz, link, tip ? 1u << slot : 0u, best.behind, id };
			}
			if ( v.uv.x == 9 ) {
				if ( v.uv.y != 1 )
					continue;
				if ( slot >= Brow || kilnSlice( v.uv ) != 1 || link != ( slot < 7 ? 4 : 5 ) || v.p.w != 35 ||
					 !( v.p.x >= 15 && v.p.x <= 54 ) )
					throw std::runtime_error( "Invalid Kiln Maw dental attachment" );
				if ( reach[slot] > 0 ) {
					if ( sites[slot].index != id )
						throw std::runtime_error( "Duplicate Kiln Maw tooth" );
					continue;
				}
				upper += link == 4;
				left += v.p.y < 0;
				set( slot );
				continue;
			}
			// Six lateral witnesses on each jaw, four on each overhanging
			// fore-shoe. The crown, flame and sole never count as cast iron.
			if ( v.uv.y == 0 || v.p.w == 34 )
				continue;
			const bool paw = slot >= ForeL;
			const int first = paw ? 24 + 4 * ( slot - ForeL ) : 12 + 6 * ( slot - Brow );
			const float spacing = link == 4 ? 3.71f : 2.37f;
			const int bin = paw ? ( v.p.y < -2.65f	? 0
									: v.p.y > 2.65f ? 3
									: v.p.z < 0.f	? 1
													: 2 )
								: std::clamp( int( floorf( v.p.y / spacing ) ) + 3, 0, 5 );
			if ( v.p.x > reach[first + bin] )
				set( first + bin );
		}
		// An oblique casting can reach a turning leg between the crown
		// tips. Share the indexed contour with the sleeve constraint.
		// Only actual sweeps of the surface can initiate an exchange.
		for ( const auto& q : chart ) {
			if ( !q.link )
				continue;
			auto& v = mesh.vertices.at( q.index );
			impact::Location loc{ v.p.xyz, v.n.xyz, uint8_t( kilnSite( v.uv ) ) };
			if ( !loc.valid() )
				throw std::runtime_error( "Invalid Kiln Maw contour" );
			contour.at( fitted ) = { loc, v.uv, q.index };
			guards.at( fitted++ ) = q;
		}
		if ( fitted < 200 )
			throw std::runtime_error( "Incomplete Kiln Maw muzzle" );
		if ( left != 5 || upper != 7 )
			throw std::runtime_error( "Incomplete Kiln Maw bite" );
		for ( unsigned k = 0; k < sites.size(); ++k )
			if ( reach[k] < ( k < 12 ? 15.f : k < 24 ? 33.f : 11.f ) )
				throw std::runtime_error( "Incomplete Kiln Maw contact surface" );
		ready = true;
	}
	// Intersect the retracting sleeve axis with the cylindrical part
	// of the leg segment and its round endcaps. In each case retain
	// the exit furthest along the return. Coordinates and travel in cm.
	struct Contact {
		V3 direction, a, b, d, v;
		float span, slope, r2;
		Contact( V3 direction, V3 a, V3 b, float radius )
			: direction( direction ), a( a ), b( b ), d( b - a ),
			  v( direction - d * ( simd_dot( d, direction ) / simd_length_squared( d ) ) ),
			  span( 1.f / simd_length_squared( d ) ), slope( simd_length_squared( v ) ), r2( radius * radius ) {
		}
		float withdraw( V3 p ) const {
			float stroke = 0;
			auto cap = [&]( V3 r ) {
				const float along = simd_dot( r, direction ),
							h = r2 - simd_length_squared( r - direction * along );
				if ( h >= 0 )
					stroke = std::max( stroke, along + sqrtf( h ) );
			};
			cap( p - a );
			cap( p - b );
			const V3 q = ( p - a ) - d * ( simd_dot( p - a, d ) * span );
			const float axis = simd_dot( q, v );
			const float det = axis * axis - slope * ( simd_length_squared( q ) - r2 );
			if ( slope > .00001f && det >= 0 ) {
				const float retreat = ( axis + sqrtf( det ) ) / slope;
				const float u = simd_dot( p - a - retreat * direction, d ) * span;
				if ( u >= 0 && u <= 1 )
					stroke = std::max( stroke, retreat );
			}
			return stroke;
		}
	};
	float stop( const Fingers& pose, const Legs& legs, V3 direction ) const {
		// The outer guard margin bounds the error of the chart cells.
		// A clearance correction by itself can never inflict damage.
		if ( !ready )
			throw std::logic_error( "Unbound Kiln Maw stop" );
		float retreat = 0;
		for ( int k : { 0, 1, 3, 4 } ) {
			const Contact leg( direction, legs.sites[k], legs.sites[k + 1], legRadius( k % 3 ) + .917f );
			for ( int i = 0; i < fitted; ++i ) {
				auto q = guards[i];
				const auto local = ( pose.detached & q.chip ) ? q.behind : q.point;
				if ( local.x <= 0 )
					continue;
				const auto p = site( pose, q.link, local );
				retreat = std::max( retreat, leg.withdraw( p ) );
			}
		}
		return retreat;
	}
};

// The common history owns the damage and its recovery. These four outputs
// are the mechanical consequences for this species, including at rest.
inline BodyLoad parked( const impact::Injuries& damage ) {
	if ( !damage.active() )
		return {};
	auto wear = [&]( unsigned k ) { return damage.part( k ).inhibition; };
	float upper = 0, lower = 0;
	for ( unsigned k = 0; k < Brow; ++k )
		( k < 7 ? upper : lower ) += wear( k );
	BodyLoad out{};
	out.impairment = { impact::unit( wear( Brow ) + upper * .046f ),
					   impact::unit( wear( Mandible ) + lower * .071f ), wear( ForeL ), wear( ForeR ) };
	const auto a = out.impairment;
	out.loss = { float( damage.disabled() & 0xffff ), float( damage.detached() & 0xfff ), 0,
				 .21f * a.x + .23f * a.y + .28f * ( a.z + a.w ) };
	return out;
}
inline void receiveCast( impact::Exchange& exchange, const Receiver& recipient, uint32_t id, V3 origin,
						 const Fingers& pose, const Bite& contact ) {
	static_assert( Bite::features <= impact::DirectedPath::capacity );
	if ( !contact.ready )
		throw std::logic_error( "Unbound directed cast" );
	exchange.direct(
		recipient, id,
		[&]( auto& scan ) {
			for ( unsigned i = 0; i < Bite::features; ++i ) {
				const auto& w = contact.cast( i );
				scan.probe( i, origin + halfTurn * w.posed( pose ), w.radius(),
							!( pose.detached & ( 1u << w.source.part ) ) );
			}
		},
		[&]( unsigned i ) {
			const auto& w = contact.cast( i );
			const auto map = impact::inverseChart(
				w.source.bindCm, [&]( V3 p ) { return halfTurn * kilnPoint( p, w.uv, pose, false ); } );
			return impact::Exchange::Surface{ w.source, w.material(), map };
		} );
}
struct Encounter {
	impact::Exchange& exchange;
	const Receiver& recipient;
	uint32_t actor;
	V3 root;
	const weather::Coating& coating;
};
struct Arrest {
	V3 impulseNs{}; // Into the mechanism, hound axes
	V3 pointCm{};
	uint8_t slot = 0;
	bool delivered = false;
	bool answered = false;
	bool iron = false;
	explicit operator bool() const { return delivered || answered; }
};

// History only spans an uninterrupted approach. Store indexed world
// samples before the sleeve stop. Reconstructing velocity from corrected
// jaws would assign the next hit the speed of the preceding arrest.
struct Approach {
	struct Point {
		V3 first{}, last{};
	};
	std::array<Point, Bite::features + Bite::cells> points{};
	uint32_t actor = 0;
	V3 root{};
	float period = 0;
	unsigned depth = 0;
	void clear() { depth = 0; }
	Arrest visit( float dt, float phase, const Fingers& f, const Bite& bite, const Encounter& fight ) {
		if ( !bite.ready || !fight.actor )
			throw std::logic_error( "Unbound Kiln Maw contact" );
		auto& x = fight.exchange;
		const auto& r = fight.recipient;
		if ( actor != fight.actor || period != dt || simd_distance( root, fight.root ) > 120.f || !x.ready() )
			clear();
		actor = fight.actor;
		period = dt;
		root = fight.root;
		const float time = seconds( phase );
		impact::Crossing first{};
		for ( unsigned i = 0; i < Bite::features + bite.fitted; ++i ) {
			auto& p = points[i];
			const auto& w = bite.cast( i );
			const V3 now = root + halfTurn * w.posed( f );
			// A landing shoe sweeps down before the cast jaws arrive.
			// Release on the first planted sample. Never attack on retreat.
			const bool moving = w.paw()
									? ( time >= lift && time <= ( w.source.part == ForeL ? 2.191f : 2.247f ) )
									: time > 1.807f && time <= kiln::first;
			if ( depth && moving && w.armed( f ) ) {
				const impact::Trace trace{ p.last, now, p.first, depth == 2 };
				if ( i < Bite::features )
					x.gather( first, trace, w.radius(), i );
				using R = applause::Receipt;
				const auto& body = r.gloves.body;
				const unsigned begin = body.start[R::Legs];
				if ( !w.paw() && body.start[R::Count] == begin + 20 && time > 2.035f ) {
					for ( unsigned side : { begin, begin + 10 } ) {
						x.gatherSpan( first, trace, w.radius(), i, side, side + 4, legRadius( false ) );
						x.gatherSpan( first, trace, w.radius(), i, side + 4, side + 9, legRadius( true ) );
					}
				}
			}
			p = { p.last, now };
		}
		depth = std::min( depth + 1, 2u );
		if ( !first.arrived() )
			return {};
		const auto& w = bite.cast( first.probe );
		const bool turn = r.intercepts( fight.actor, first.station );
		const auto inverse = impact::inverseChart(
			w.source.bindCm, [&]( V3 p ) { return halfTurn * kilnPoint( p, w.uv, f, false ); } );
		const auto delivered = x.delivered().count, answered = x.returns().size();
		x.commit( r, w.shape( f ), first, w.source, w.material(), turn, &inverse );
		Arrest out{};
		out.slot = w.source.part;
		out.iron = w.material().surface == impact::Medium::Iron;
		if ( x.delivered().count > delivered ) {
			const auto& h = x.delivered().lastContact();
			out.impulseNs =
				-halfTurn * impact::evaluate( h, anatomy::tissue( h.site.part ) ).transfer.impulseNs;
			out.pointCm = halfTurn * ( h.contact.pointCm - root );
			out.delivered = true;
		}
		if ( x.returns().size() > answered ) {
			const auto& e = x.returns().begin()[answered];
			out.impulseNs = halfTurn * e.response.transfer.impulseNs;
			out.pointCm = halfTurn * ( e.hit.contact.pointCm - root );
			out.answered = true;
		}
		return out;
	}
	uint64_t digest() const {
		if ( !depth )
			return 0;
		uint64_t key = ( uint64_t( actor ) << 16 ) ^ depth ^ std::bit_cast<uint32_t>( period );
		auto mix = [&]( V3 v ) {
			for ( float f : { v.x, v.y, v.z } )
				key = ( key ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		};
		mix( root );
		for ( auto p : points ) {
			if ( depth == 2 )
				mix( p.first );
			mix( p.last );
		}
		return key;
	}
};
} // namespace orra::kiln
