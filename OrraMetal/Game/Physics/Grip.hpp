#pragma once
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/Surface.hpp"
#include <optional>

// A sleeping island is absent from active manifolds. Preserve only the
// supports that a future change in the material response could unseat.
namespace orra::physics::surface {
// A planar pressure patch can carry the same force and yaw moment
// with less local shear than an ordered point solve. Keep pressures fixed,
// retain the original witness if the patch is nonplanar or if the result
// would exceed any site's original cone. This computes a certificate only.
struct TractionPatch {
	std::array<float, 4> demand{}, redistributed{};
	float largest{};
	bool alternative{};
	TractionPatch( const rigid::Support& support, V4 rotation, float dry ) {
		V3 t[4], r[4], centre{}, force{};
		float p[4], load = 0;
		const V3 n = support.normal;
		const auto q = simd_quaternion( rotation );
		for ( unsigned i = 0; i < support.count; ++i ) {
			const auto& sample = support.samples[i];
			const V3 j = sample.impulse.vector();
			const float normal = simd_dot( n, j );
			if ( !( normal > 0.f ) )
				return;
			p[i] = normal;
			t[i] = j - normal * n;
			r[i] = simd_act( q, sample.localAM.vector() );
			demand[i] = simd_length_squared( t[i] / normal ) / dry;
			largest = std::max( largest, demand[i] );
			load += normal;
			centre += normal * r[i];
			force += t[i];
		}
		if ( support.count < 2 || largest == 0.f )
			return;
		centre /= load;
		const auto mean = force / load;
		float twist = 0, inertia = 0;
		for ( unsigned i = 0; i < support.count; ++i ) {
			const auto d = r[i] - centre;
			const float size = std::max( simd_length( r[i] ), simd_length( centre ) );
			if ( std::abs( simd_dot( d, n ) ) > 64.f * std::numeric_limits<float>::epsilon() * size )
				return;
			r[i] = simd_cross( n, d );
			twist += simd_dot( r[i], t[i] - p[i] * mean );
			inertia += p[i] * simd_length_squared( r[i] );
		}
		if ( !( inertia > 0.f ) )
			return;
		const float spin = twist / inertia;
		float peak = 0;
		for ( unsigned i = 0; i < support.count; ++i ) {
			redistributed[i] = simd_length_squared( mean + spin * r[i] ) / dry;
			peak = std::max( peak, redistributed[i] );
		}
		alternative = peak < largest;
	}
};

struct NoFilm {
	std::optional<float> operator()( V3 ) const { return std::nullopt; }
};
struct NoStreet {
	bool operator()( uint64_t ) const { return false; }
};

class Grip {
public:
	static constexpr unsigned capacity = rigid::maxPairs * 4;

private:
	static_assert( 2 * capacity < UINT16_MAX );
	static constexpr unsigned buckets = 2048;
	struct Load {
		uint64_t id[2];
		int u[2], v[2];
		float wet[2], required;
		uint16_t next[2];
		Material finish[2];
		uint8_t face[2];
		bool sheltered, pending, street;
		uint16_t hint;
		rigid::Support::Triplet localCm;
		Key address( unsigned end ) const { return { id[end], u[end], v[end], face[end] }; }
		float available( const Ledger& ledger, float rain, float snow, std::optional<float> sheet ) const {
			if ( sheet && !( *sheet >= 0.f && *sheet <= 1.f ) )
				throw std::invalid_argument( "Invalid contact liquid coverage" );
			// An authoritative dry hydraulic sample supersedes a rain signal.
			const float film = sheet.value_or( sheltered ? 0.f : rain );
			auto read = [&]( unsigned end ) {
				return ledger
					.sampleChart( address( end ), finish[end], std::max( film, wet[end] ),
								  sheltered ? 0.f : snow )
					.gripRatio;
			};
			return read( 0 ) * read( 1 );
		}
	};
	static_assert( sizeof( Load ) <= 72 );
	std::array<Load, capacity> rows{};
	std::array<uint16_t, buckets> heads{};
	std::array<uint16_t, capacity> pending{};
	unsigned count{}, exposed{}, streets{}, queued{};
	uint64_t filmRevision{};
	float weather{}, cover{};
	uint64_t history{}, changes{};
	// Sequentially sleeping islands can in principle have more aggregate
	// contacts than one active solver pass. Retain their explicit IDs for a
	// conservative wake on the next edit. Flat contacts need no rows at all.
	std::array<uint64_t, maxBodies> uncached{};
	unsigned fallback{};
	bool unknownDirty{};
	static uint64_t mix( uint64_t v ) {
		v ^= v >> 30;
		v *= 0xbf58476d1ce4e5b9ULL;
		v ^= v >> 27;
		v *= 0x94d049bb133111ebULL;
		return v ^ ( v >> 31 );
	}
	static unsigned bucket( const Key& k ) {
		return unsigned( mix( k.receiver ^ ( uint64_t( uint32_t( k.u ) ) << 32 ) ^ uint32_t( k.v ) ^
							  k.face * 0x9e3779b97f4a7c15ULL ) ) &
			   ( buckets - 1 );
	}
	static float minimum( Material m ) {
		const auto* base = finish( m );
		if ( !base )
			return 1;
		const auto& d = base->data;
		return std::min( 1.f, d.wetGripRatio ) * std::min( 1.f, d.wornGripRatio ) *
			   std::min( { 1.f, d.dryDustGripRatio, d.wetDustGripRatio } );
	}
	void append( Load load ) {
		if ( count == capacity ) {
			if ( std::find( uncached.begin(), uncached.begin() + fallback, load.id[0] ) ==
				 uncached.begin() + fallback ) {
				if ( fallback == maxBodies )
					throw std::logic_error( "Invalid sleeping contact membership" );
				uncached[fallback++] = load.id[0];
			}
			return;
		}
		uint64_t h = std::bit_cast<uint32_t>( load.required );
		for ( unsigned e = 0; e < 2; ++e ) {
			const Key k = load.address( e );
			auto& head = heads[bucket( k )];
			load.next[e] = head;
			head = uint16_t( 2 * count + e + 1 );
			h = mix( h ^ k.receiver );
			h = mix( h ^ uint32_t( k.u ) ^ ( uint64_t( uint32_t( k.v ) ) << 32 ) );
			h = mix( h ^ std::bit_cast<uint32_t>( load.wet[e] ) ^ ( uint64_t( k.face ) << 32 ) ^
					 ( uint64_t( load.finish[e] ) << 40 ) );
		}
		if ( load.street ) {
			++streets;
			const auto v = load.localCm.vector();
			for ( int k = 0; k < 3; ++k )
				h = mix( h ^ std::bit_cast<uint32_t>( v[k] ) );
		}
		if ( load.pending ) {
			pending[queued++] = uint16_t( count );
			changes ^= mix( count + 1 );
		}
		if ( !load.sheltered )
			++exposed;
		history = mix( history ^ h ^ uint64_t( load.sheltered ) );
		rows[count++] = load;
	}
	void retain( const RigidWorld& world, std::span<const uint64_t> replaced = {} ) {
		if ( !count && !fallback )
			return;
		std::array<uint64_t, maxBodies> ids{};
		unsigned n = 0;
		for ( const auto& b : world.bodies() )
			if ( b.asleep && !std::binary_search( replaced.begin(), replaced.end(), b.id ) )
				ids[n++] = b.id;
		std::sort( ids.begin(), ids.begin() + n );
		auto keep = [&]( uint64_t id ) { return std::binary_search( ids.begin(), ids.begin() + n, id ); };
		const auto old = count;
		heads.fill( 0 );
		queued = count = exposed = streets = 0;
		history = changes = 0;
		unsigned next = 0;
		for ( unsigned k = 0; k < fallback; ++k )
			if ( keep( uncached[k] ) )
				uncached[next++] = uncached[k];
		fallback = next;
		for ( unsigned i = 0; i < old; ++i )
			if ( keep( rows[i].id[0] ) )
				append( rows[i] );
	}

public:
	unsigned tracked() const { return count; }
	unsigned untracked() const { return fallback; }
	unsigned dirty() const { return queued; }
	uint64_t digest() const {
		if ( !count && !fallback )
			return 0;
		auto hash = history ^ changes ^ uint64_t( unknownDirty );
		if ( streets || fallback )
			hash = mix( hash ^ filmRevision );
		for ( unsigned i = 0; i < fallback; ++i )
			hash = mix( hash ^ uncached[i] );
		return mix( hash ^ std::bit_cast<uint32_t>( weather ) ^
					( uint64_t( std::bit_cast<uint32_t>( cover ) ) << 32 ) );
	}
	void changed( const Site& site ) {
		if ( fallback )
			unknownDirty = true;
		if ( !count )
			return;
		const auto k = key( site );
		for ( unsigned node = heads[bucket( k )]; node; ) {
			const auto i = ( node - 1 ) >> 1, e = ( node - 1 ) & 1u;
			auto& r = rows[i];
			node = r.next[e];
			if ( r.pending || r.address( e ) != k )
				continue;
			r.pending = true;
			pending[queued++] = uint16_t( i );
			changes ^= mix( i + 1 );
		}
	}
	// Consume asynchronous chart edits at the next pre-solve barrier. A
	// material edit can affect another sleeping island through a fixed floor.
	template <class Probe = NoFilm>
	unsigned wake( RigidWorld& world, const Ledger& ledger, float wetness, float snow, uint64_t revision = 0,
				   const Probe& probe = {} ) {
		if ( !count && !fallback )
			return 0;
		const bool climate = weather != wetness || cover != snow;
		const bool sheet = revision != filmRevision && ( streets || fallback );
		if ( !queued && !unknownDirty && !sheet && !( climate && ( exposed || fallback ) ) )
			return 0;
		weather = wetness;
		cover = snow;
		filmRevision = revision;
		unsigned woken = 0;
		bool stale = false;
		auto wake = [&]( uint64_t id ) {
			const auto* b = world.find( id );
			if ( b && b->asleep && world.wake( id ) )
				++woken;
		};
		const auto evaluate = [&]( Load& row ) {
			row.pending = false;
			std::optional<float> coverage;
			if ( row.street ) {
				// Dense membership may change during streaming. The index is
				// a hint. Only a matching body can locate the material arm.
				const auto a = world.bodies();
				const auto* b =
					row.hint < a.size() && a[row.hint].id == row.id[0] ? &a[row.hint] : world.find( row.id[0] );
				if ( !b || !b->asleep ) {
					stale = true;
					return;
				}
				row.hint = uint16_t( b - a.data() );
				coverage =
					probe( b->positionCm + simd_act( simd_quaternion( b->rotation ), row.localCm.vector() ) );
			}
			const float available = row.available( ledger, weather, cover, coverage );
			if ( available < row.required * ( 1.f - 16.f * std::numeric_limits<float>::epsilon() ) )
				wake( row.id[0] );
		};
		if ( ( climate && exposed ) || sheet ) {
			for ( unsigned i = 0; i < count; ++i )
				if ( ( climate && !rows[i].sheltered ) || ( sheet && rows[i].street ) || rows[i].pending )
					evaluate( rows[i] );
		} else {
			for ( unsigned i = 0; i < queued; ++i )
				evaluate( rows[pending[i]] );
		}
		if ( unknownDirty || climate || sheet )
			for ( unsigned i = 0; i < fallback; ++i )
				wake( uncached[i] );
		unknownDirty = false;
		queued = 0;
		changes = 0;
		if ( woken || stale )
			retain( world );
		return woken;
	}

	// Only new sleep edges arrive here. Resolve each counterpart once for
	// the final manifold, retaining material keys for individual points.
	template <class Lookup, class Shelter, class Probe = NoFilm, class Street = NoStreet>
	void remember( const RigidWorld& world, const Ledger& ledger, float wetness, float snow, Lookup&& lookup,
				   Shelter&& sheltered, uint64_t revision = 0, const Probe& probe = {},
				   const Street& street = {} ) {
		const auto newly = world.newlySlept();
		if ( newly.empty() )
			return;
		std::array<uint64_t, maxBodies> asleep{};
		std::copy( newly.begin(), newly.end(), asleep.begin() );
		const auto end = asleep.begin() + newly.size();
		std::sort( asleep.begin(), end );
		retain( world, { asleep.data(), newly.size() } );
		weather = wetness;
		cover = snow;
		// Shear can alter the liquid between the pre-solve check and this
		// sleep edge. Retain a pending revision for all older margins.
		if ( !streets && !fallback )
			filmRevision = revision;
		for ( const auto& support : world.sleepContacts() ) {
			if ( !std::binary_search( asleep.begin(), end, support.a ) )
				continue;
			const auto* a = world.find( support.a );
			if ( !a || !a->asleep )
				continue;
			lookup( support.b, [&]( const auto& b ) {
				const float dry = a->friction * b.friction;
				if ( !( dry > 0.f ) )
					return;
				const float minimumGrip = minimum( a->material ) * minimum( b.material );
				const TractionPatch patch( support, a->rotation, dry );
				if ( !( patch.largest > minimumGrip ) )
					return;
				const bool tagged = support.normal.z > 0.f && street( b.id );
				const auto qa = simd_quaternion( a->rotation ), qb = simd_quaternion( b.rotation );
				const V3 n = support.normal;
				std::array<Load, 4> samples{};
				float raw = 0, balanced = 0;
				bool feasible = patch.alternative;
				for ( unsigned i = 0; i < support.count; ++i ) {
					const auto& point = support.samples[i];
					const V3 localA = 100.f * point.localAM.vector(), localB = 100.f * point.localBM.vector();
					const auto x =
						localSite( a->id, a->material, a->shape, localA, simd_act( simd_conjugate( qa ), -n ) );
					const auto y =
						localSite( b.id, b.material, b.shape, localB, simd_act( simd_conjugate( qb ), n ) );
					if ( !x.receiver || !y.receiver ) {
						feasible = false;
						continue;
					}
					const auto ka = key( x ), kb = key( y );
					auto& row = samples[i];
					row.id[0] = ka.receiver;
					row.id[1] = kb.receiver;
					row.u[0] = ka.u;
					row.u[1] = kb.u;
					row.v[0] = ka.v;
					row.v[1] = kb.v;
					row.face[0] = uint8_t( ka.face );
					row.face[1] = uint8_t( kb.face );
					row.finish[0] = x.material;
					row.finish[1] = y.material;
					row.wet[0] = a->wetness;
					if constexpr ( requires { b.wetness; } )
						row.wet[1] = b.wetness;
					const V3 pointCm = a->positionCm + simd_act( qa, localA );
					row.sheltered = sheltered( pointCm );
					row.street = tagged && street_film::upperFace( y.normal );
					std::optional<float> coverage;
					if ( row.street ) {
						row.localCm = localA;
						row.hint = uint16_t( a - world.bodies().data() );
						coverage = probe( pointCm );
					}
					const float supply = row.available( ledger, weather, cover, coverage );
					row.required = std::min( patch.demand[i], supply );
					if ( patch.redistributed[i] > supply )
						feasible = false;
					if ( supply > 0.f ) {
						raw = std::max( raw, row.required / supply );
						balanced = std::max( balanced, patch.redistributed[i] / supply );
					}
				}
				for ( unsigned i = 0; i < support.count; ++i ) {
					auto& row = samples[i];
					if ( feasible && balanced < raw )
						row.required = patch.redistributed[i];
					if ( row.required > minimumGrip )
						append( row );
				}
			} );
		}
	}
};
} // namespace orra::physics::surface
