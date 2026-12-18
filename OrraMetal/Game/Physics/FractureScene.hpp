#pragma once
#include "Game/Physics/FractureWeld.hpp"
#include "Game/Graphs/Generated/EmissionYield.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/RigidMass.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include <type_traits>
#include <optional>
#include <tuple>
#include <utility>

namespace orra::physics {
namespace fracture {
inline constexpr Material shedding( Material solid ) {
	switch ( solid ) {
		case Material::Limestone:
			return Material::Dust;
		case Material::Wood:
			return Material::Splinter;
		case Material::Iron:
			return Material::Chip;
		default:
			return solid;
	}
}
} // namespace fracture
struct FractureBurst {
	uint64_t id;
	V3 pointCm, normal, impulseNs; // Surface outward, net impulse into released pieces.
	float energyJ;				   // Total residual after joint cost and rigid motion.
	Material material;
	V3 supportNs; // Residual sent to the foundation.
	V3 incidentMps;
	float fraction;
	float separationJ; // Work irreversibly spent on newly separated interfaces.
	float yieldBasisJ; // Graph input after joint cost. Never add it to energyJ.
	float secondaryJ;  // Upper bound on fine-particle work, already inside energyJ.
};

// Exactly one solved event per unordered pair. Keep its first instant
// to distinguish multiple input samples in offline contact batches.
struct FractureClaim {
	uint64_t lo, hi;
	float fraction, joules;
	auto key() const { return std::tuple{ lo, hi, fraction }; }
};

enum class FractureChange : uint8_t { None = 0, Wear = 1, Fixtures = 2, Denied = 4 };
inline FractureChange operator|( FractureChange a, FractureChange b ) {
	return FractureChange( unsigned( a ) | unsigned( b ) );
}
// A transient post-contact batch. The next dispatch reuses its storage.
// Partial damage never invalidates the walk or rigid geometry.
struct FractureEvents {
	std::span<const Body> released{};
	std::span<const FractureBurst> bursts{};
	unsigned denied = 0;
	FractureChange changes = FractureChange::None;
	std::span<const FractureClaim> allocations{};
	float claimedJ( const Collision& event ) const {
		if ( allocations.empty() || !( event.dissipatedJ > 0 ) )
			return 0;
		const auto key =
			std::tuple{ std::min( event.a, event.b ), std::max( event.a, event.b ), event.fraction };
		const auto it = std::lower_bound( allocations.begin(), allocations.end(), key,
										  []( const auto& a, const auto& b ) { return a.key() < b; } );
		return it != allocations.end() && it->key() == key ? std::min( event.dissipatedJ, it->joules ) : 0.f;
	}
	bool changed( FractureChange mask ) const { return ( unsigned( changes ) & unsigned( mask ) ) != 0; }
};

// Sorted component transitions for one streaming request. A change of
// simulation origin alone affects poses, never entity membership.
class FractureResidency {
public:
	static constexpr unsigned capacity = 240;
	std::span<const uint64_t> activated() const { return { added.data(), in }; }
	std::span<const uint64_t> retired() const { return { removed.data(), out }; }
	void clear() { in = out = 0; }
	void compare( std::span<const uint64_t> previous, std::span<const Collider> now ) {
		clear();
		if ( previous.size() > capacity || now.size() > capacity )
			throw std::length_error( "Fracture residency capacity" );
		size_t i = 0, j = 0;
		while ( i < previous.size() || j < now.size() ) {
			if ( j == now.size() || ( i < previous.size() && previous[i] < now[j].id ) )
				removed[out++] = previous[i++];
			else if ( i == previous.size() || now[j].id < previous[i] )
				added[in++] = now[j++].id;
			else {
				++i;
				++j;
			}
		}
	}

private:
	std::array<uint64_t, capacity> added{}, removed{};
	unsigned in = 0, out = 0;
};

// The source is an immutable, procedural or authored placement catalogue.
// State, contacts and the active set remain owned by the simulation.
template <class Source> class FractureScene {
public:
	static constexpr unsigned maxIntact = FractureResidency::capacity, maxReleased = 112;
	static constexpr bool owns( uint64_t id ) { return id >> 60 == 4; }

	// A dormant member can have travelled well beyond its source site.
	// Resolve its authored address directly, without streaming that site,
	// and require a lost support path in this particular simulation.
	const Resource<fracture::Pattern>* detachedResource( uint64_t id ) const
		requires requires { Source::resource( 0u ); }
	{
		const uint64_t address = ( id & ( ( 1ull << 60 ) - 1 ) ) >> 4;
		const unsigned ordinal = unsigned( id & 15 );
		if ( !owns( id ) || address >= ledger.size() || !ledger[address] )
			return nullptr;
		const auto& asset = Source::resource( Source::place( unsigned( address ) ).pattern );
		if ( ordinal >= asset.data.count || ( asset.data.supported( ledger[address] ) & ( 1u << ordinal ) ) )
			return nullptr;
		return &asset;
	}

	fracture::Branch branch( uint64_t id ) const
		requires requires { Source::resource( 0u ); }
	{
		const auto* asset = detachedResource( id );
		if ( !asset )
			return {};
		const auto address = ( id & ( ( 1ull << 60 ) - 1 ) ) >> 4;
		const auto wear = ledger[address];
		return { asset, id & ~uint64_t( 15 ), wear, asset->data.component( unsigned( id & 15 ), wear ) };
	}
	void commit( uint64_t id, const fracture::Branch& before, fracture::Wear wear )
		requires requires { Source::resource( 0u ); }
	{
		const auto current = branch( id );
		if ( !current.source || current.source != before.source || current.base != before.base ||
			 before.wear != current.wear || before.mask != current.mask )
			throw std::logic_error( "Expired detached graph" );
		const auto& p = before.source->data;
		for ( unsigned i = 0; i < fracture::seamLimit; ++i ) {
			const auto old = fracture::lost( current.wear, i ), next = fracture::lost( wear, i );
			if ( old == next )
				continue;
			if ( i >= p.joints || old > next || !( current.mask & ( 1u << p.seams[i].a ) ) ||
				 !( current.mask & ( 1u << p.seams[i].b ) ) )
				throw std::logic_error( "Foreign detached bond" );
		}
		const auto address = unsigned( ( id & ( ( 1ull << 60 ) - 1 ) ) >> 4 );
		damage ^= stateKey( address, before.wear ) ^ stateKey( address, wear );
		ledger[address] = wear;
	}
	std::span<const Collider> colliders() const { return { fixed.data(), fixedCount }; }
	std::span<const Body> released() const { return { loose.data(), looseCount }; }
	std::span<const FractureBurst> bursts() const { return { debris.data(), burstCount }; }
	unsigned denied() const { return blocked; }

	// Every authored site has one wear word. Incremental
	// hashing keeps event cost independent of streets visited.
	FractureScene() : ledger( Source::addresses ) {}

	bool stream( V3 focusWorldCm, V3 simulationOriginCm ) {
		return updateWindow( focusWorldCm, simulationOriginCm, nullptr );
	}
	bool stream( V3 focusWorldCm, V3 simulationOriginCm, FractureResidency& edges ) {
		return updateWindow( focusWorldCm, simulationOriginCm, &edges );
	}

	void shift( V3 deltaCm ) {
		if ( !rigid::bounded( deltaCm, 1.e7f ) )
			throw std::invalid_argument( "Invalid breakable origin shift" );
		if ( simd_all( deltaCm == V3{} ) )
			return;
		originCm -= deltaCm;
		rebuild();
		for ( unsigned i = 0; i < looseCount; ++i )
			loose[i].positionCm += deltaCm;
		for ( unsigned i = 0; i < burstCount; ++i )
			debris[i].pointCm += deltaCm;
	}

	// Dispatch only a batch of driven sweeps or solved contacts.
	// The caller owns the shared free-body budget.
	FractureEvents step( std::span<const Collider> moving, std::span<const Collision> contacts,
						 unsigned availableBodySlots ) {
		looseCount = burstCount = blocked = claimCount = 0;
		if ( !fixedCount || ( moving.empty() && contacts.empty() ) )
			return {};
		const unsigned capacity = std::min( maxReleased, availableBodySlots );
		for ( unsigned i = 0; i < queued; ++i )
			hits[order[i]].energyJ = 0;
		queued = 0;
		for ( const Collider& c : moving )
			probe( c );
		for ( const Collision& c : contacts )
			contact( c );
		// If a pane is struck before the sill, it has already left
		// the frame by the time the sill fails. Sort only live hits.
		if ( queued > 1 )
			std::sort( order.begin(), order.begin() + queued, [&]( unsigned a, unsigned b ) {
				if ( hits[a].fraction != hits[b].fraction )
					return hits[a].fraction < hits[b].fraction;
				return fixed[a].id < fixed[b].id;
			} );
		auto changes = FractureChange::None;
		unsigned first = siteCount;
		for ( unsigned i = 0; i < queued; ++i ) {
			const unsigned k = order[i], index = owner[k];
			if ( apply( sites[index], fixed[k], hits[k], capacity ) ) {
				changes = changes | FractureChange::Wear;
				if ( sites[index].dirty )
					first = std::min( first, index );
			}
		}
		if ( first < siteCount ) {
			compact( first );
			changes = changes | FractureChange::Fixtures;
		}
		if ( blocked )
			changes = changes | FractureChange::Denied;
		if ( claimCount > 1 )
			std::sort( claims.begin(), claims.begin() + claimCount,
					   []( const auto& a, const auto& b ) { return a.key() < b.key(); } );
		return { released(), bursts(), blocked, changes, { claims.data(), claimCount } };
	}

	uint64_t digest() const {
		uint64_t value = fracture::mix( damage ^ inventory );
		for ( unsigned axis = 0; axis < 3; ++axis )
			value = fracture::mix( value ^ std::bit_cast<uint32_t>( originCm[axis] ) );
		return value;
	}

private:
	static constexpr unsigned siteLimit = Source::maxSites;
	static_assert( siteLimit && siteLimit <= maxIntact && Source::addresses );

	// Authored sources own an immutable pattern resource. A procedural
	// caller may provide only a stable pattern reference. In either case
	// the linked member mask belongs to this resident copy alone.
	static constexpr bool authored = requires { Source::resource( 0u ); };
	struct Procedural {
		const fracture::Pattern* base;
		unsigned state;
	};
	using Binding = std::conditional_t<authored, Instance<fracture::Pattern, unsigned>, Procedural>;
	struct Site {
		std::optional<Binding> construction;
		unsigned address, first, end;
		V3 worldCm, baseCm;
		V4 rotation;
		rigid::Bounds bounds;
		bool dirty = false;
		rigid::Axes axes() const { return simd_matrix3x3( simd_quaternion( rotation ) ); }
		void bind( unsigned pattern ) {
			if constexpr ( authored ) {
				static_assert(
					std::is_same_v<decltype( Source::resource( 0u ) ), const Resource<fracture::Pattern>&> );
				construction.emplace( &Source::resource( pattern ), 0u );
			} else {
				static_assert( std::is_same_v<decltype( Source::pattern( 0u ) ), const fracture::Pattern&> );
				construction.emplace( &Source::pattern( pattern ), 0u );
			}
		}
		unsigned& linked() { return construction->state; }
		const fracture::Pattern& plan() const {
			if constexpr ( authored )
				return construction->base->data;
			else
				return *construction->base;
		}
		uint64_t id( unsigned piece ) const {
			return ( uint64_t( 4 ) << 60 ) | ( uint64_t( address ) << 4 ) | piece;
		}
	};
	struct Hit {
		V3 pointCm, normal, impulseNs;
		float energyJ;
		V3 incidentMps;
		float fraction;
		bool measured;
		uint64_t source;
	};
	std::vector<fracture::Wear> ledger;
	std::array<Site, siteLimit> sites{};
	std::array<Collider, maxIntact> fixed{};
	std::array<Hit, maxIntact> hits{};
	std::array<unsigned, maxIntact> order{}, owner{};
	unsigned queued = 0;
	std::array<Body, maxReleased> loose{};
	std::array<FractureBurst, maxReleased> debris{};
	std::array<FractureClaim, maxIntact> claims{};
	unsigned claimCount = 0;
	unsigned siteCount = 0, fixedCount = 0, looseCount = 0, burstCount = 0, blocked = 0;
	uint64_t damage = 0, inventory = 0;
	V3 originCm{};
	fracture::Region current{};
	bool resident = false;

	bool updateWindow( V3 focusWorldCm, V3 simulationOriginCm, FractureResidency* edges ) {
		if ( edges )
			edges->clear();
		if ( !rigid::bounded( focusWorldCm, 1.e7f ) || !rigid::bounded( simulationOriginCm, 1.e7f ) )
			throw std::invalid_argument( "Invalid breakable streaming centre" );
		const auto next = Source::locate( focusWorldCm );
		if ( resident && next == current && simd_all( simulationOriginCm == originCm ) )
			return false;
		const bool sourceChanged = !resident || !( next == current );
		std::array<uint64_t, maxIntact> old;
		const auto count = fixedCount;
		if ( sourceChanged ) {
			if ( edges )
				for ( unsigned i = 0; i < count; ++i )
					old[i] = fixed[i].id;
			select( next );
		}
		originCm = simulationOriginCm;
		rebuild();
		if ( sourceChanged && edges )
			edges->compare( { old.data(), count }, colliders() );
		return true;
	}

	static uint64_t stateKey( unsigned address, fracture::Wear wear ) {
		using fracture::mix;
		return wear ? mix( mix( uint64_t( address ) + 1 ) ^ wear ) : 0;
	}

	// Validate the complete incoming window before committing it. The
	// original address is independent of the resident slot index.
	void select( fracture::Region next ) {
		std::array<unsigned, siteLimit> keys;
		unsigned count = 0;
		Source::visit( next, [&]( unsigned address ) {
			if ( address >= ledger.size() || count == siteLimit )
				throw std::invalid_argument( "Breakable address or site capacity" );
			keys[count++] = address;
		} );
		std::sort( keys.begin(), keys.begin() + count );
		std::array<Site, siteLimit> staged{};
		unsigned members = 0;
		uint64_t signature = 1;
		const auto add = [&]( uint64_t bits ) { signature = fracture::mix( signature ^ bits ); };
		const auto vec = [&]( V3 v ) {
			for ( unsigned i = 0; i < 3; ++i )
				add( std::bit_cast<uint32_t>( v[i] ) );
		};
		add( uint32_t( next.x ) );
		add( uint32_t( next.y ) );
		add( uint32_t( next.z ) );
		for ( unsigned i = 0; i < count; ++i ) {
			const unsigned key = keys[i];
			if ( i && key == keys[i - 1] )
				throw std::invalid_argument( "Duplicate breakable placement" );
			const fracture::Placement p = Source::place( key );
			if ( !rigid::bounded( p.worldCm, 1.e7f ) ||
				 !( std::abs( simd_length_squared( p.rotation ) - 1.f ) < .0002f ) )
				throw std::invalid_argument( "Invalid breakable placement" );
			auto& site = staged[i];
			site.address = key;
			site.worldCm = p.worldCm;
			site.rotation = p.rotation;
			site.bind( p.pattern );
			const auto& plan = site.plan();
			plan.validate();
			members += plan.count;
			if ( members > maxIntact )
				throw std::length_error( "Breakable member capacity" );
			site.linked() = plan.supported( ledger[key] );
			add( key );
			vec( p.worldCm );
			vec( p.rotation.xyz );
			add( std::bit_cast<uint32_t>( p.rotation.w ) );
			add( plan.anchors );
			add( plan.count );
			for ( unsigned n = 0; n < plan.count; ++n ) {
				const auto& piece = plan.pieces[n];
				add( unsigned( piece.material ) );
				vec( piece.centreCm );
				vec( piece.halfCm );
			}
			add( plan.joints );
			for ( unsigned n = 0; n < plan.joints; ++n ) {
				const auto& seam = plan.seams[n];
				add( seam.a );
				add( seam.b );
				vec( seam.centreCm );
				vec( seam.normal );
				for ( float value : { seam.areaM2, seam.strengthNs, seam.radiusM, seam.workJ } )
					add( std::bit_cast<uint32_t>( value ) );
			}
		}
		std::copy_n( staged.begin(), count, sites.begin() );
		siteCount = count;
		inventory = signature;
		current = next;
		resident = true;
	}
	static Collider part( const Site& site, unsigned piece ) {
		const auto& p = site.plan().pieces[piece];
		const auto f = substance( p.material );
		Collider c;
		c.id = site.id( piece );
		c.shape = { Geometry::Box, p.halfCm };
		c.positionCm = site.baseCm + simd_mul( site.axes(), p.centreCm );
		c.rotation = site.rotation;
		c.material = p.material;
		c.friction = f.friction;
		c.restitution = f.restitution;
		return c;
	}
	void rebuild() {
		fixedCount = 0;
		for ( unsigned i = 0; i < siteCount; ++i ) {
			auto& site = sites[i];
			site.baseCm = site.worldCm - originCm;
			site.first = fixedCount;
			site.bounds = { site.baseCm, site.baseCm };
			for ( unsigned bits = site.linked(); bits; bits &= bits - 1 ) {
				owner[fixedCount] = i;
				auto& c = fixed[fixedCount++];
				c = part( site, std::countr_zero( bits ) );
				site.bounds.include( rigid::path( c ).bounds() );
			}
			site.end = fixedCount;
		}
	}

	// A release removes members without changing any surviving pose.
	// Keep the prefix in place, move the tail once in permanent ID order
	// and recompute only the bounds of sites which lost members.
	void compact( unsigned first ) {
		unsigned out = sites[first].first;
		for ( unsigned i = first; i < siteCount; ++i ) {
			auto& site = sites[i];
			const unsigned begin = site.first;
			site.first = out;
			if ( site.dirty )
				site.bounds = { site.baseCm, site.baseCm };
			for ( unsigned k = begin; k < site.end; ++k ) {
				if ( site.dirty ) {
					if ( !( site.linked() & ( 1u << ( fixed[k].id & 15 ) ) ) )
						continue;
					site.bounds.include( rigid::path( fixed[k] ).bounds() );
				}
				if ( out != k ) {
					fixed[out] = fixed[k];
					owner[out] = i;
				}
				++out;
			}
			site.end = out;
			site.dirty = false;
		}
		fixedCount = out;
	}

	// Permanent address order survives every release and rebase. A
	// detached fragment retains its ID but cannot detach a second time.
	unsigned find( uint64_t id ) const {
		if ( owns( id ) ) {
			auto it = std::lower_bound( fixed.begin(), fixed.begin() + fixedCount, id,
										[]( const Collider& c, uint64_t key ) { return c.id < key; } );
			if ( it != fixed.begin() + fixedCount && it->id == id )
				return unsigned( it - fixed.begin() );
		}
		return fixedCount;
	}
	// Overlapping proxies and manifold samples of one impact must
	// not multiply the incoming work. Resolve ties in stable ID order.
	static bool preferred( const Hit& a, const Hit& b ) {
		if ( a.energyJ != b.energyJ )
			return a.energyJ > b.energyJ;
		if ( a.fraction != b.fraction )
			return a.fraction < b.fraction;
		if ( a.source != b.source )
			return a.source < b.source;
		if ( a.measured != b.measured )
			return a.measured;
		// A source may submit multiple manifold samples at exactly
		// the same time and energy. Resolve all remaining ties by value.
		for ( auto field : { &Hit::pointCm, &Hit::normal, &Hit::impulseNs, &Hit::incidentMps } )
			for ( int i = 0; i < 3; ++i ) {
				const float x = ( a.*field )[i], y = ( b.*field )[i];
				if ( x != y )
					return x < y;
				if ( std::signbit( x ) != std::signbit( y ) )
					return std::signbit( x );
			}
		return false;
	}
	void offer( unsigned k, const Hit& hit ) {
		if ( !( hit.energyJ > 0.f ) )
			return;
		auto& previous = hits[k];
		if ( !previous.energyJ )
			order[queued++] = k;
		if ( preferred( hit, previous ) )
			previous = hit;
	}
	void probe( const Collider& c ) {
		if ( c.coupledKg == 0 )
			return;
		if ( !( c.coupledKg > 0 && c.coupledKg <= 1.e6f ) || c.shape.kind != Geometry::Sphere )
			throw std::invalid_argument( "Invalid fracture probe" );
		rigid::check( c );
		if ( !c.group || !c.mask || simd_length_squared( c.velocityMps ) < 1.f )
			return;
		const V3 start = c.positionCm;
		const V3 end = start + c.velocityMps * ( 100.f * SimulationTick );
		const float radius = c.shape.halfCm.x;
		const auto path = rigid::swept( start, end, c.shape.halfCm );
		rigid::Cast cast( start, end, radius, c.mask, c.id, 0.f, 1.f );
		for ( unsigned i = 0; i < siteCount; ++i ) {
			const auto& site = sites[i];
			if ( !path.meets( site.bounds ) )
				continue;
			const auto pieces = colliders().subspan( site.first, site.end - site.first );
			// Damage transfers physical work. Check both masks on each
			// member before reducing to the first eligible impact.
			for ( const auto& piece : pieces )
				if ( acceptsPair( c, piece ) )
					cast.object( piece );
		}
		const auto& first = cast.hit;
		if ( !first.b )
			return;
		const float speed = -simd_dot( c.velocityMps, first.normal );
		if ( speed < 1.f )
			return;
		const unsigned k = find( first.b );
		// An embedded proxy is already in sustained contact. Do not
		// charge its whole effective mass again at every fixed step.
		if ( first.fraction == 0 &&
			 rigid::distance( rigid::path( c ).initial, rigid::path( fixed[k] ).initial ).cm < -.01f )
			return;
		const float energy = .5f * c.coupledKg * speed * speed;
		offer( k, { first.pointCm, first.normal, -first.normal * ( c.coupledKg * speed ), energy, c.velocityMps,
					first.fraction, false, c.id } );
	}
	void contact( const Collision& c ) {
		const unsigned a = find( c.a );
		const unsigned k = a < fixedCount ? a : find( c.b );
		if ( k == fixedCount )
			return;
		const float sign = k == a ? -1.f : 1.f;
		const float closing = -simd_dot( c.relativeMps, c.normal );
		const float impulse = simd_dot( c.impulseNs, c.normal );
		if ( !rigid::bounded( c.pointCm, 1.e7f ) || !rigid::bounded( c.relativeMps, 1.e5f ) ||
			 !rigid::bounded( c.impulseNs, 1.e10f ) ||
			 !( c.dissipatedJ == -1.f || ( c.dissipatedJ >= 0 && std::isfinite( c.dissipatedJ ) ) ) ||
			 !( c.fraction >= 0.f && c.fraction <= 1.f ) ||
			 !( std::abs( simd_length_squared( c.normal ) - 1.f ) < .001f ) )
			throw std::invalid_argument( "Invalid breakable contact" );
		if ( !( closing >= 1.f && impulse > 0.f ) )
			return;
		// A solved pair already accounts for its restitution, sliding
		// and simultaneous manifold contacts. Only synthetic inputs
		// without a work value use a single-point estimate.
		const float energy =
			c.dissipatedJ >= 0 ? c.dissipatedJ : .5f * closing * impulse * ( 1.f - fixed[k].restitution );
		offer( k, { c.pointCm, sign * c.normal, -sign * c.impulseNs, energy, sign * c.relativeMps, c.fraction,
					c.dissipatedJ >= 0.f, k == a ? c.b : c.a } );
	}
	// Compute the fine-material budget once, before committing a release.
	// A population fraction is not a work fraction. The graph supplies
	// a shared cap for every fine family generated by this contact.
	struct Budget {
		double remainderJ;
		float basisJ, secondaryJ;
	};
	static Budget allocation( const Hit& hit, Material material, float spentJ ) {
		const double remaining = std::max( 0., double( hit.energyJ ) - spentJ );
		if ( !remaining )
			return {};
		const auto debris = fracture::shedding( material );
		const float basis = float( remaining );
		const auto flow = graph::EmissionYield::evaluate(
			{ basis, simd_length( hit.incidentMps ), liquid( debris ), cloud( debris ) } );
		if ( !( flow.workBudgetJ >= 0.f && flow.workBudgetJ <= basis ) )
			throw std::domain_error( "Invalid fracture particle budget" );
		return { remaining, basis, flow.workBudgetJ };
	}

	// A uniform impulse on the whole released group and the same
	// impulse on the struck connected component have identical total momenta.
	// Their difference can therefore separate the pieces without a
	// random kick. Its kinetic cross term with rigid motion is zero.
	struct Transfer {
		V3 impulseNs;
		float residualJ;
	};
	static Transfer separate( std::span<Body> pieces, const fracture::Pattern& plan, const rigid::Axes& axes,
							  unsigned impacted, V3 atCm, V3 impulseNs, const Budget& work ) {
		using D3 = simd_double3;
		auto precise = []( V3 v ) { return __builtin_convertvector( v, D3 ); };
		auto local = [&]( const Body& b ) { return plan.pieces[b.id & 15].centreCm; };
		auto world = [&]( D3 v ) { return simd_mul( axes, rigid::narrow( v ) ); };
		const D3 j = precise( simd_mul( impulseNs, axes ) );
		rigid::CompoundMass group, direct;
		const bool independent = impacted && unsigned( std::popcount( impacted ) ) < pieces.size();
		for ( const auto& b : pieces ) {
			group.add( b, local( b ) );
			if ( independent && ( impacted & ( 1u << ( b.id & 15 ) ) ) )
				direct.add( b, local( b ) );
		}
		group.finish();
		const D3 omega = group.spin( atCm, j );
		auto energy = [&]( const auto& mass, D3 spin ) {
			return .5 *
				   ( simd_length_squared( j ) / mass.kg + simd_dot( spin, simd_cross( mass.arm( atCm ), j ) ) );
		};
		const double groupJ = energy( group, omega );
		D3 directSpin{};
		double directJ = 0;
		if ( direct.kg > 0 && direct.kg < group.kg ) {
			direct.finish();
			directSpin = direct.spin( atCm, j );
			directJ = energy( direct, directSpin );
		}
		// Preserve the same momentum fields and bound their common and
		// relative coefficients by the remaining rigid share only.
		const double available = std::max( 0., work.remainderJ - work.secondaryJ );
		const double share = groupJ > available ? std::sqrt( available / groupJ ) : 1.;
		const double relativeJ = std::max( 0., directJ - groupJ );
		const double contrast = relativeJ > 0 && available > groupJ
									? std::sqrt( std::min( 1., ( available - groupJ ) / relativeJ ) )
									: 0.;
		const double common = share - contrast;
		double peak = 0;
		auto motion = [&]( const Body& b ) {
			const double struck = ( impacted & ( 1u << ( b.id & 15 ) ) ) ? contrast : 0.;
			D3 v = common * ( j / group.kg + simd_cross( omega, group.arm( local( b ) ) ) );
			if ( struck != 0. )
				v += struck * ( j / direct.kg + simd_cross( directSpin, direct.arm( local( b ) ) ) );
			const D3 w = common * omega + struck * directSpin;
			return std::pair{ v, w };
		};
		for ( const auto& b : pieces ) {
			const auto [v, w] = motion( b );
			peak = std::max( { peak, simd_length_squared( v ), simd_length_squared( w ) } );
		}
		// Preserve momentum accounting at the rigid solver's velocity
		// limits, including microscopic members. Scale the whole field.
		const double bound = peak > 9999. * 9999. ? 9999. / std::sqrt( peak ) : 1.;
		for ( auto& b : pieces ) {
			const auto [v, w] = motion( b );
			b.velocityMps = world( v * bound );
			b.angularRadS = world( w * bound );
		}
		const double kinetic = bound * bound * ( share * share * groupJ + contrast * contrast * relativeJ );
		return { impulseNs * float( share * bound ),
				 std::max( work.secondaryJ, float( work.remainderJ - kinetic ) ) };
	}
	bool apply( Site& site, const Collider& target, const Hit& hit, unsigned capacity ) {
		const unsigned index = target.id & 15;
		if ( !( site.linked() & ( 1u << index ) ) )
			return false;
		const auto axes = site.axes();
		const V3 at = simd_mul( hit.pointCm - site.baseCm, axes );
		const V3 j = simd_mul( hit.impulseNs, axes );
		auto& wear = ledger[site.address];
		const auto& plan = site.plan();
		const auto result = plan.strike( wear, index, at, j, hit.energyJ );
		if ( wear == result.wear )
			return false;
		if ( looseCount + std::popcount( result.released ) > capacity ) {
			// Never remove a static shape without its exact successor.
			++blocked;
			return false;
		}
		float spentJ = result.spentJ;
		auto work = result.released ? allocation( hit, target.material, spentJ ) : Budget{};
		damage ^= stateKey( site.address, wear ) ^ stateKey( site.address, result.wear );
		wear = result.wear;
		// A silent crack reserves only the work spent on the joint. A
		// release assigns its entire budget to separation, moving bodies
		// and the residual handed to the particle producer below.
		if ( hit.measured )
			claims[claimCount++] = { std::min( target.id, hit.source ), std::max( target.id, hit.source ),
									 hit.fraction, result.released ? hit.energyJ : result.spentJ };
		if ( !result.released )
			return true;
		site.dirty = true;
		site.linked() &= ~result.released;
		const unsigned begin = looseCount;
		for ( unsigned bits = result.released; bits; bits &= bits - 1 ) {
			const unsigned i = std::countr_zero( bits );
			const auto c = part( site, i );
			auto& b = loose[looseCount++];
			b = Body{};
			b.id = c.id;
			b.positionCm = c.positionCm;
			b.rotation = c.rotation;
			b.shape = c.shape;
			b.friction = c.friction;
			b.restitution = c.restitution;
			b.material = c.material;
			b.densityKgM3 = substance( c.material ).densityKgM3;
		}
		const std::span<Body> pieces{ loose.data() + begin, looseCount - begin };
		const auto branch = plan.component( index, wear );
		auto [incoming, residual] = separate( pieces, plan, axes, branch, at, hit.impulseNs, work );
		// The anchor solve carries no load on a cantilever's free end.
		// Its member inertia can load that seam as the support falls away.
		// Reserve the initial rigid transfer and graph cap first. Never
		// turn unused incident work alone into a separation or free kick.
		if ( ( result.released & ( 1u << index ) ) && !std::has_single_bit( branch ) &&
			 residual > work.secondaryJ ) {
			const V3 applied = simd_mul( incoming, axes );
			const V3 moment = simd_cross( .01f * ( at - plan.pieces[index].centreCm ), applied );
			const auto member = [&]( unsigned k ) -> const Body& {
				return pieces[std::popcount( result.released & ( ( 1u << k ) - 1 ) )];
			};
			const auto load = fracture::stress( plan, branch, wear, index, { applied, moment },
												residual - work.secondaryJ, member );
			if ( load.wear != wear ) {
				damage ^= stateKey( site.address, wear ) ^ stateKey( site.address, load.wear );
				wear = load.wear;
				spentJ = std::min( hit.energyJ, spentJ + load.spentJ );
				work = allocation( hit, target.material, spentJ );
				const auto final =
					separate( pieces, plan, axes, plan.component( index, wear ), at, hit.impulseNs, work );
				incoming = final.impulseNs;
				residual = final.residualJ;
			}
		}
		debris[burstCount++] = { target.id,
								 hit.pointCm,
								 hit.normal,
								 incoming,
								 residual,
								 target.material,
								 hit.impulseNs - incoming,
								 hit.incidentMps,
								 hit.fraction,
								 spentJ,
								 work.basisJ,
								 work.secondaryJ };
		return true;
	}
};
} // namespace orra::physics
