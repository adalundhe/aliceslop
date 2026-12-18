#pragma once
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/Rigid.hpp"
#include <memory>
#include <variant>

namespace orra::physics {
namespace detached {
// The authored shape and density live on the construction and material.
// Keep the local chart separate to avoid quantizing it at a distant origin.
// Support, sleep counters and cached impulses belong to the loaded scene.
using Construction = Resource<fracture::Pattern>;
struct Pose {
	V3 originCm, localCm, velocityMps, angularRadS;
	V4 rotation;
	uint64_t id;
	const MatterResource* matter;
	float wetness, friction, restitution;
	uint32_t group, mask;
	double poreKg;
	uint16_t component = 0;
	Body at( const Construction& asset, V3 origin ) const {
		const auto& piece = asset.data.pieces[id & 15];
		Body b;
		b.id = id;
		b.shape = { Geometry::Box, piece.halfCm };
		b.positionCm = localCm + ( originCm - origin );
		b.rotation = rotation;
		b.velocityMps = velocityMps;
		b.angularRadS = angularRadS;
		b.densityKgM3 = matter->data.densityKgM3;
		b.material = piece.material;
		b.wetness = wetness;
		b.poreKg = poreKg;
		b.friction = friction;
		b.restitution = restitution;
		b.group = group;
		b.mask = mask;
		return b;
	}
};
using Saved = Instance<fracture::Pattern, Pose>;
enum class Fault : uint8_t { None, Stale, Unhandled, WrongMember, Invalid, Duplicate, Capacity, Cancelled };
struct Outcome {
	Fault fault;
	unsigned count = 0;
	explicit operator bool() const { return fault == Fault::None; }
};
struct Read {
	const Registry& registry;
	Entity actor;
	const Construction* resource;
	uint16_t component = 0;
};
struct ImpactRead {
	const Registry& registry;
	Entity actor;
	const RigidWorld& world;
	fracture::Branch branch;
};
inline bool matches( const Construction& resource, const Body& body ) {
	const unsigned ordinal = unsigned( body.id & 15 );
	if ( ordinal >= resource.data.count || body.shape.kind != Geometry::Box )
		return false;
	const auto& part = resource.data.pieces[ordinal];
	return part.material == body.material && simd_all( part.halfCm == body.shape.halfCm ) &&
		   substance( part.material ).densityKgM3 == body.densityKgM3;
}
struct Layer {
	Instance<fracture::Pattern, uint64_t> member;
	bool structural = false;
	auto receive( const auto& request, const fracture::Damage& ) const {
		using Result = fx::Result<fracture::Damage, Fault>;
		return fx::defer<fracture::Damage, Fault, ImpactRead>(
			[self = member, active = structural, hit = request]( const ImpactRead& r ) {
				const auto& group = r.branch;
				const auto* motion = r.registry.get<Motion>( r.actor );
				if ( !active || self.state != hit.id || self.base != group.source || !motion ||
					 motion->state.id != hit.id || r.registry.get<Fastening>( r.actor ) )
					return Result::failure( Fault::WrongMember );
				const auto part = [&]( unsigned k ) { return r.world.find( group.base | k ); };
				for ( unsigned bits = group.mask; bits; bits &= bits - 1 ) {
					const auto* b = part( std::countr_zero( bits ) );
					if ( !b || !matches( *self.base, *b ) )
						return Result::failure( Fault::WrongMember );
					const auto* bond = r.world.weld( b->id );
					if ( !bond || bond->group != group.binding( b->id ).group )
						return Result::failure( Fault::WrongMember );
				}
				return Result::success(
					fracture::stress( group, unsigned( hit.id & 15 ), hit.reaction, hit.availableJ,
									  [&]( unsigned k ) -> const Body& { return *part( k ); } ) );
			} );
	}
	auto receive( const auto& request, const std::optional<Saved>& ) const {
		using Plan = fx::Result<std::optional<Saved>, Fault>;
		return fx::defer<std::optional<Saved>, Fault, Read>(
			[self = member, b = request.body, origin = request.originCm]( const Read& r ) {
				const auto* identity = r.registry.get<Mechanical>( r.actor );
				const auto* pose = r.registry.get<Motion>( r.actor );
				if ( !identity || !pose || r.registry.get<Fastening>( r.actor ) || self.state != b.id ||
					 pose->state.id != b.id || identity->matter.state.id != b.id || r.resource != self.base ||
					 !matches( *self.base, b ) || identity->matter.base != &matterResource( b.material ) ||
					 identity->matter.state.shape.kind != b.shape.kind ||
					 simd_any( identity->matter.state.shape.halfCm != b.shape.halfCm ) )
					return Plan::failure( Fault::WrongMember );
				try {
					rigid::check( b );
					(void)massKg( b );
				} catch ( const std::invalid_argument& ) {
					return Plan::failure( Fault::Invalid );
				}
				if ( !( b.wetness >= 0 && b.wetness <= 1 ) || !rigid::bounded( origin, 1.e7f ) )
					return Plan::failure( Fault::Invalid );
				return Plan::success(
					Saved( self.base, Pose{ origin, b.positionCm, b.velocityMps, b.angularRadS, b.rotation,
											b.id, identity->matter.base, b.wetness, b.friction, b.restitution,
											b.group, b.mask, b.poreKg, r.component } ) );
			} );
	}
};
struct Suspend {
	using Receivers = Components<Layer>;
	using Reply = std::optional<Saved>;
	using Error = Fault;
	using Services = Read;
	Body body;
	V3 originCm;
	Reply initial() const { return {}; }
};
struct Impact {
	using Receivers = Components<Layer>;
	using Reply = fracture::Damage;
	using Error = Fault;
	using Services = ImpactRead;
	uint64_t id;
	WeldReaction reaction;
	float availableJ;
	Reply initial() const { return {}; }
};

inline void bind( Registry& registry, const Members& members, const auto& scene, const Body& b,
				  RigidWorld* world = nullptr ) {
	const auto e = members.find( b.id );
	const auto* asset = scene.detachedResource( b.id );
	if ( !asset || !matches( *asset, b ) || !registry.get<Motion>( e ) ||
		 !registry.attach( e, Layer{ { asset, b.id }, world != nullptr } ) )
		throw std::logic_error( "Unbound detached member" );
	if constexpr ( requires { scene.branch( b.id ); } ) {
		if ( world )
			world->weld( b.id, scene.branch( b.id ).binding( b.id ) );
	} else if ( world )
		throw std::logic_error( "Missing fracture component support" );
}
inline void bind( Registry& registry, const Members& members, const auto& scene, const Body& b,
				  RigidWorld& world ) {
	bind( registry, members, scene, b, &world );
}

// The existing World collision pass delivers at most one impulse to
// each participating component. A brittle interface can claim only the
// part of measured work not already spent on fastened construction.
[[nodiscard]] inline float impact( const Registry& registry, const Members& members, auto& scene,
								   RigidWorld& world, const Collision& c, float priorJ ) {
	if ( !world.welded() || !( c.dissipatedJ > priorJ ) || -simd_dot( c.relativeMps, c.normal ) < 1.f ||
		 !( simd_dot( c.impulseNs, c.normal ) > 0.f ) )
		return 0.f;
	const auto linked = [&]( uint64_t id ) { return FractureWorld::owns( id ) && world.weld( id ); };
	const bool first = linked( c.a ), second = linked( c.b );
	if ( !first && !second )
		return 0.f;
	const float remaining = c.dissipatedJ - priorJ;
	const float budget = first && second ? .5f * remaining : remaining;
	auto deliver = [&]( bool side ) {
		const uint64_t id = side ? c.a : c.b;
		const auto branch = scene.branch( id );
		const auto e = members.find( id );
		const ImpactRead read{ registry, e, world, branch };
		const auto result = e.send( Impact{ id, world.reaction( c, side ), budget } )
								.run( Context<ImpactRead>{ registry, read } );
		if ( !result )
			throw std::logic_error( "Welded contact lost a member" );
		const auto change = result.value();
		if ( change.wear == branch.wear )
			return 0.f;
		scene.commit( id, branch, change.wear );
		if ( branch.source->data.component( unsigned( id & 15 ), change.wear ) != branch.mask ) {
			for ( unsigned mask = branch.mask; mask; mask &= mask - 1 ) {
				const auto who = branch.base | unsigned( std::countr_zero( mask ) );
				world.weld( who, scene.branch( who ).binding( who ) );
			}
		}
		return change.spentJ;
	};
	float charged = first ? deliver( true ) : 0.f;
	if ( second )
		charged += deliver( false );
	return std::min( charged, remaining );
}

inline uint64_t signature( const Saved& record ) {
	const auto& p = record.state;
	uint64_t key = fracture::mix( p.id );
	if ( p.component )
		key = fracture::mix( key ^ p.component );
	auto add = [&]( uint64_t a ) { key = fracture::mix( key ^ a ); };
	auto scalar = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
	for ( const auto& uuid : { record.base->uuid, p.matter->uuid } )
		for ( auto word : std::bit_cast<std::array<uint64_t, 2>>( uuid ) )
			add( word );
	for ( V3 field : { p.originCm, p.localCm, p.velocityMps, p.angularRadS, p.rotation.xyz } )
		for ( unsigned i = 0; i < 3; ++i )
			scalar( field[i] );
	for ( float x : { p.rotation.w, p.wetness, p.friction, p.restitution } )
		scalar( x );
	add( ( uint64_t( p.group ) << 32 ) | p.mask );
	if ( p.poreKg != 0. )
		add( std::bit_cast<uint64_t>( p.poreKg ) );
	return key;
}
} // namespace detached

// One archive per simulation, including independent recording snapshots.
// Both indices, the pending list and joined job output have fixed capacity.
// Empty and sleeping frames never visit this archive.
template <unsigned Limit> class DetachedArchive {
	using Fault = detached::Fault;
	using Outcome = detached::Outcome;
	using Saved = detached::Saved;
	using Slot = uint16_t;
	static_assert( Limit && Limit < UINT16_MAX && std::has_single_bit( Limit ) );
	static constexpr unsigned buckets = 2 * Limit;
	struct Index {
		std::array<Slot, buckets> first{};
		std::array<Slot, Limit + 1> next{};
		static unsigned bucket( uint64_t value ) {
			return unsigned( fracture::mix( value ) ) & ( buckets - 1 );
		}
		void insert( uint64_t value, Slot i ) {
			auto& head = first[bucket( value )];
			next[i] = head;
			head = i;
		}
		void erase( uint64_t value, Slot i ) {
			auto* link = &first[bucket( value )];
			while ( *link && *link != i )
				link = &next[*link];
			if ( !*link )
				throw std::logic_error( "Detached index mismatch" );
			*link = next[i];
		}
	};
	struct Storage {
		std::array<std::optional<Saved>, Limit + 1> slots{};
		Index ids, cells;
		std::array<Slot, Limit> ready{};
		// Workers only write their numbered slot. These are scratch and
		// may be discarded on any validation failure or cancellation.
		std::array<std::variant<Fault, Saved, Body>, maxBodies> plans{};
		Slot fresh = 0, free = 0;
	};
	std::unique_ptr<Storage> data;
	float reachCm;
	unsigned occupied = 0, waiting = 0;
	uint64_t hash = 0;
	V3 selected{};
	bool resident = false;
	static uint64_t key( int x, int y ) { return ( uint64_t( uint32_t( x ) ) << 32 ) | uint32_t( y ); }
	int cell( double x ) const { return int( std::floor( x / reachCm ) ); }
	uint64_t cell( const detached::Pose& p ) const {
		return key( cell( double( p.originCm.x ) + p.localCm.x ),
					cell( double( p.originCm.y ) + p.localCm.y ) );
	}
	bool inside( V3 local, V3 old, V3 next ) const {
		for ( unsigned i = 0; i < 2; ++i )
			if ( !( std::abs( ( double( old[i] ) - next[i] ) + local[i] ) <= reachCm ) )
				return false;
		return true;
	}
	const Saved& at( Slot i ) const { return *data->slots[i]; }
	Slot slot( uint64_t id ) const {
		const auto& table = data->ids;
		for ( Slot i = table.first[Index::bucket( id )]; i; i = table.next[i] )
			if ( at( i ).state.id == id )
				return i;
		return 0;
	}
	void insert( const Saved& s ) {
		const Slot slot = data->free ? data->free : ++data->fresh;
		if ( data->free )
			data->free = data->ids.next[slot];
		data->slots[slot] = s;
		data->ids.insert( s.state.id, slot );
		data->cells.insert( cell( s.state ), slot );
		++occupied;
		hash ^= detached::signature( s );
	}
	void erase( Slot i ) {
		const Saved& s = at( i );
		data->ids.erase( s.state.id, i );
		data->cells.erase( cell( s.state ), i );
		hash ^= detached::signature( s );
		data->slots[i].reset();
		data->ids.next[i] = data->free;
		data->free = i;
		--occupied;
	}

	// A zero mask is an independently simulated legacy receiver. Every
	// member of a welded component must be inside the new region.
	bool fits( const Saved& s, V3 origin ) const {
		const auto& pose = s.state;
		const auto mask = unsigned( pose.component );
		if ( !inside( pose.localCm, pose.originCm, origin ) )
			return false;
		if ( !mask )
			return true;
		if ( ( pose.id & 15 ) != unsigned( std::countr_zero( mask ) ) )
			return false;
		for ( unsigned bits = mask; bits; bits &= bits - 1 ) {
			const auto k = slot( ( pose.id & ~uint64_t( 15 ) ) | unsigned( std::countr_zero( bits ) ) );
			if ( !k || at( k ).state.component != mask || at( k ).base != s.base )
				throw std::logic_error( "Incomplete archived component" );
			const auto& part = at( k ).state;
			if ( !inside( part.localCm, part.originCm, origin ) )
				return false;
		}
		return true;
	}
	// Build the pending list only on an origin change. A later vacancy
	// consumes its next stable ID without another spatial query.
	void select( V3 origin ) {
		if ( resident && simd_all( origin == selected ) )
			return;
		selected = origin;
		resident = true;
		waiting = 0;
		if ( !occupied )
			return;
		const auto& table = data->cells;
		for ( int y = cell( double( origin.y ) - reachCm ); y <= cell( double( origin.y ) + reachCm ); ++y )
			for ( int x = cell( double( origin.x ) - reachCm ); x <= cell( double( origin.x ) + reachCm );
				  ++x ) {
				const auto address = key( x, y );
				for ( Slot i = table.first[Index::bucket( address )]; i; i = table.next[i] ) {
					const auto& p = at( i ).state;
					if ( cell( p ) == address && fits( at( i ), origin ) )
						data->ready[waiting++] = i;
				}
			}
		std::sort( data->ready.begin(), data->ready.begin() + waiting,
				   [&]( Slot a, Slot b ) { return at( a ).state.id > at( b ).state.id; } );
		const auto roots = waiting;
		for ( unsigned j = 0; j < roots; ++j ) {
			const auto bits = at( data->ready[j] ).state.component;
			if ( bits )
				waiting += unsigned( std::popcount( bits ) ) - 1;
		}
		if ( waiting > occupied )
			throw std::logic_error( "Duplicate archived component" );
		// Expand the roots in place from the end. Every adjacent packet
		// is in stable ordinal order when consumed from the back.
		unsigned write = waiting;
		for ( unsigned j = roots; j-- > 0; ) {
			const auto index = data->ready[j];
			const auto& part = at( index ).state;
			if ( !part.component )
				data->ready[--write] = index;
			else
				for ( unsigned bits = part.component; bits; bits &= bits - 1 )
					data->ready[--write] =
						slot( ( part.id & ~uint64_t( 15 ) ) | unsigned( std::countr_zero( bits ) ) );
		}
	}

public:
	static constexpr unsigned capacity = Limit;
	static constexpr size_t heapBytes = sizeof( Storage );
	explicit DetachedArchive( float halfWidthCm )
		: data( std::make_unique<Storage>() ), reachCm( halfWidthCm ) {
		if ( !( reachCm >= 1 && reachCm <= 1.e7f ) )
			throw std::invalid_argument( "Invalid detached residency width" );
	}
	DetachedArchive( const DetachedArchive& src )
		: data( std::make_unique<Storage>( *src.data ) ), reachCm( src.reachCm ), occupied( src.occupied ),
		  waiting( src.waiting ), hash( src.hash ), selected( src.selected ), resident( src.resident ) {}
	DetachedArchive( DetachedArchive&& ) noexcept = default;
	DetachedArchive& operator=( DetachedArchive&& ) noexcept = default;
	DetachedArchive& operator=( const DetachedArchive& src ) {
		if ( this != &src )
			*this = DetachedArchive( src );
		return *this;
	}
	unsigned size() const { return occupied; }
	unsigned pending() const { return waiting; }
	uint64_t digest() const { return hash; }
	// Reserve one backing row for every detached live body. Admission
	// happens before a bond commits, never halfway through an island.
	unsigned room( std::span<const Body> live ) const {
		if ( live.size() >= maxBodies )
			return 0;
		const unsigned freeBodies = maxBodies - unsigned( live.size() );
		const unsigned spare = Limit - occupied;
		if ( spare >= maxBodies )
			return freeBodies;
		const unsigned active = unsigned( std::count_if(
			live.begin(), live.end(), []( const auto& b ) { return FractureWorld::owns( b.id ); } ) );
		return active < spare ? std::min( spare - active, freeBodies ) : 0;
	}
	// On rebase the old chart still contains the accurate poses. On a
	// motion boundary old == next. Terminal falls and caller-owned free
	// objects retain World policy. The callback also removes fluid history.
	[[nodiscard]] Outcome depart( const Registry& registry, const Members& members, const auto& scene,
								  std::span<const Body> live, V3 old, V3 next, float floorCm, auto retire,
								  jobs::StopToken stop = {} ) {
		if ( live.size() > maxBodies || !rigid::bounded( old, 1.e7f ) || !rigid::bounded( next, 1.e7f ) ||
			 !std::isfinite( floorCm ) )
			return { Fault::Invalid };
		struct Departure {
			const Body* body;
			uint16_t component;
			bool terminal;
		};
		std::array<Departure, maxBodies> moved;
		std::array<bool, maxBodies> selectedBodies{};
		unsigned n = 0, stored = 0;
		for ( unsigned i = 0; i < live.size(); ++i ) {
			const auto& b = live[i];
			if ( selectedBodies[i] || !FractureWorld::owns( b.id ) ||
				 ( !( b.positionCm.z < floorCm ) && inside( b.positionCm, old, next ) ) )
				continue;
			unsigned component = 0;
			if constexpr ( requires { scene.branch( b.id ); } ) {
				const auto e = members.find( b.id );
				const auto* layer = e ? registry.get<detached::Layer>( e ) : nullptr;
				if ( layer && layer->structural )
					component = scene.branch( b.id ).mask;
			}
			if ( std::popcount( component ) < 2 ) {
				if ( b.positionCm.z < floorCm )
					continue;
				selectedBodies[i] = true;
				moved[n++] = { &b, 0, false };
				++stored;
				continue;
			}
			const auto base = b.id & ~uint64_t( 15 );
			const unsigned begin = n;
			bool terminal = false;
			unsigned found = 0;
			for ( unsigned j = 0; j < live.size(); ++j ) {
				const auto& peer = live[j];
				const auto bit = 1u << ( peer.id & 15 );
				if ( ( peer.id & ~uint64_t( 15 ) ) != base || !( component & bit ) )
					continue;
				if ( ( found & bit ) || selectedBodies[j] )
					return { Fault::Duplicate };
				found |= bit;
				selectedBodies[j] = true;
				terminal |= peer.positionCm.z < floorCm;
				moved[n++] = { &peer, uint16_t( component ), false };
			}
			if ( found != component )
				return { Fault::WrongMember };
			if ( terminal )
				for ( unsigned k = begin; k < n; ++k )
					moved[k].terminal = true;
			else
				stored += n - begin;
		}
		if ( stored > Limit - occupied )
			return { Fault::Capacity };
		if ( !n )
			return { Fault::None };
		std::sort( moved.begin(), moved.begin() + n,
				   []( const auto& a, const auto& b ) { return a.body->id < b.body->id; } );
		for ( unsigned i = 0; i < n; ++i )
			if ( ( i && moved[i - 1].body->id == moved[i].body->id ) || slot( moved[i].body->id ) )
				return { Fault::Duplicate };
		// Snapshot the solved body, not the previous published pose. Do
		// not write the entity registry or the solver until every job joins.
		const bool complete = jobs::parallelFor(
			n, 32,
			[&]( size_t i ) {
				const auto& b = *moved[i].body;
				const auto e = members.find( b.id );
				const detached::Read read{ registry, e, scene.detachedResource( b.id ), moved[i].component };
				const auto plan =
					e.send( detached::Suspend{ b, old } ).run( Context<detached::Read>{ registry, read } );
				auto& slot = data->plans[i];
				if ( plan && plan.value() )
					slot = *plan.value();
				else if ( !plan ) {
					const auto& err = plan.error();
					slot = err.index() == 1								  ? std::get<Fault>( err )
						   : std::get<Delivery>( err ) == Delivery::Stale ? Fault::Stale
																		  : Fault::Unhandled;
				} else
					slot = Fault::Invalid;
			},
			stop );
		if ( !complete )
			return { Fault::Cancelled };
		for ( unsigned i = 0; i < n; ++i )
			if ( auto fault = std::get_if<Fault>( &data->plans[i] ) )
				return { *fault };
		for ( unsigned i = 0; i < n; ++i ) {
			const auto& s = std::get<Saved>( data->plans[i] );
			if ( !moved[i].terminal )
				insert( s );
			retire( s.state.id );
		}
		if ( simd_any( selected != next ) ) {
			resident = false;
			waiting = 0;
		}
		return { Fault::None, n };
	}

	[[nodiscard]] Outcome restore( const Members& members, const auto& scene, V3 origin, unsigned freeBodies,
								   auto activate, jobs::StopToken stop = {} ) {
		if ( !rigid::bounded( origin, 1.e7f ) || freeBodies > maxBodies )
			return { Fault::Invalid };
		if ( stop.stopped() )
			return { Fault::Cancelled };
		select( origin );
		// A large waiting group may not starve a later single member.
		std::array<Slot, maxBodies> eligible;
		unsigned n = 0, left = waiting;
		while ( left && n < freeBodies ) {
			const auto& next = at( data->ready[left - 1] ).state;
			const unsigned size = next.component ? unsigned( std::popcount( next.component ) ) : 1;
			if ( size > left )
				return { Fault::WrongMember };
			if ( size <= freeBodies - n )
				for ( unsigned j = 0; j < size; ++j )
					eligible[n++] = data->ready[left - 1 - j];
			left -= size;
		}
		if ( !n )
			return { Fault::None };
		const bool complete = jobs::parallelFor(
			n, 32,
			[&]( size_t i ) {
				const auto& s = at( eligible[i] );
				auto& plan = data->plans[i];
				const auto id = s.state.id;
				if ( members.find( id ) )
					plan = Fault::Duplicate;
				else if ( scene.detachedResource( id ) != s.base ||
						  &matterResource( s.base->data.pieces[id & 15].material ) != s.state.matter )
					plan = Fault::WrongMember;
				else {
					if constexpr ( requires { scene.branch( id ); } ) {
						if ( s.state.component && scene.branch( id ).mask != s.state.component ) {
							plan = Fault::WrongMember;
							return;
						}
					}
					plan = s.state.at( *s.base, origin );
				}
			},
			stop );
		if ( !complete )
			return { Fault::Cancelled };
		for ( unsigned i = 0; i < n; ++i )
			if ( auto fault = std::get_if<Fault>( &data->plans[i] ) )
				return { *fault };
		for ( unsigned i = 0; i < n; ++i ) {
			const auto& b = std::get<Body>( data->plans[i] );
			activate( b );
			erase( eligible[i] );
		}
		if ( left + n != waiting ) {
			unsigned next = left, remove = n;
			for ( unsigned i = left; i < waiting; ++i )
				if ( remove && eligible[remove - 1] == data->ready[i] )
					--remove;
				else
					data->ready[next++] = data->ready[i];
		}
		waiting -= n;
		return { Fault::None, n };
	}
};
using DetachedStore = DetachedArchive<4096>;
} // namespace orra::physics
