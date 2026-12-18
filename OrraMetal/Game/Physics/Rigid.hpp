#pragma once
#include "Game/Physics/RigidSolver.hpp"
#include <type_traits>
#include <utility>
#include <functional>

namespace orra::physics {
class RigidWorld {
public:
	RigidWorld() = default;
	explicit RigidWorld( const rigid::engine_rows::ParallelSolverConfig& solver ) {
		if ( !solver.sleepTicksRequired || !solver.velocityIterations || !solver.positionIterations )
			throw std::invalid_argument( "Missing solver iterations or sleep interval" );
		state->solver = solver;
	}
	const auto& solverSettings() const noexcept { return state->solver; }
	RigidWorld( const RigidWorld& other ) : state( std::make_unique<rigid::State>( *other.state ) ) {}
	RigidWorld& operator=( const RigidWorld& other ) {
		*state = *other.state;
		return *this;
	}
	std::span<Body> bodies() { return { state->bodies, state->count }; }
	std::span<const Body> bodies() const { return { state->bodies, state->count }; }
	std::span<const Collision> contacts() const { return { state->events, state->eventCount }; }
	std::span<const DistanceConstraint> constraints() const { return { state->joints, state->jointCount }; }
	std::span<const uint64_t> newlySlept() const { return { state->slept, state->sleepCount }; }
	// Valid only until the next solver operation. At a sleep edge these
	// are the final support impulses after every provisional release.
	std::span<const rigid::Support> sleepContacts() const {
		if ( !state->sleepCount )
			return {};
		return { state->warm, state->warmCount };
	}
	std::span<const uint64_t> broken() const { return { state->broken, state->brokenCount }; }
	// A scene owner with explicit scenery, gravity and fluid events can
	// leave a sleeping world dormant. Call clearEvents on that path to
	// retire the preceding interval's collision and break reports.
	bool needsStep() const {
		for ( unsigned i = 0; i < state->count; ++i ) {
			const auto& body = state->bodies[i];
			if ( !state->solver.enableSleeping || !body.asleep || !state->islands[i] ||
				 simd_any( body.velocityMps != V3{} ) || simd_any( body.angularRadS != V3{} ) )
				return true;
		}
		return false;
	}
	bool hasSleepingBodies() const {
		for ( const auto& body : bodies() )
			if ( body.asleep )
				return true;
		return false;
	}
	bool wake( uint64_t id ) {
		const auto i = state->index( id );
		if ( i == rigid::fixed )
			return false;
		const bool changed = state->bodies[i].asleep;
		state->wakeIsland( i );
		return changed;
	}
	// A sleeping source changed mass. Recheck every support in the island.
	// Preserve its quiet duration if the full solve still certifies rest.
	bool wakeExchange( uint64_t id ) {
		const auto i = state->index( id );
		if ( i == rigid::fixed || !state->bodies[i].asleep )
			return false;
		state->wakeIsland( i, true );
		return true;
	}
	// Water and other external forces have no collision membership.
	bool wake( rigid::Bounds area ) {
		return wakeArea( area, []( const Body& ) { return true; } );
	}
	bool wakeInfluenced( rigid::Bounds area, CollisionFilter source ) {
		return wakeArea( area, [source]( const Body& body ) { return acceptsPair( source, body ); } );
	}
	// Call at the state barrier. A mask edit can remove a supporting
	// contact from an entire sleeping stack. Check admission before
	// touching caches or publishing any member of that island.
	[[nodiscard]] FilterResult refilter( uint64_t id, CollisionFilter expected, CollisionFilter next,
										 const auto& admit, const auto& publish ) {
		const auto i = state->index( id );
		if ( i == rigid::fixed )
			return FilterResult::Missing;
		auto& body = state->bodies[i];
		if ( CollisionFilter::of( body ) != expected )
			return FilterResult::Stale;
		if ( next == expected )
			return FilterResult::Unchanged;
		bool allowed = true;
		state->island( i, [&]( unsigned j ) { allowed &= admit( std::as_const( state->bodies[j] ) ); } );
		if ( !allowed )
			return FilterResult::Rejected;
		body.group = next.group;
		body.mask = next.mask;
		state->forgetSupport( id );
		state->island( i, [&]( unsigned j ) {
			state->wake( j );
			publish( std::as_const( state->bodies[j] ) );
		} );
		return FilterResult::Changed;
	}
	[[nodiscard]] FilterResult refilter( uint64_t id, CollisionFilter expected, CollisionFilter next ) {
		return refilter( id, expected, next, []( const Body& ) { return true; }, []( const Body& ) {} );
	}

private:
	bool wakeArea( rigid::Bounds area, const auto& eligible ) {
		if ( !rigid::bounded( area.low, 2.e7f ) || !rigid::bounded( area.high, 2.e7f ) ||
			 simd_any( area.low > area.high ) )
			throw std::invalid_argument( "Invalid rigid wake area" );
		bool changed = false;
		for ( unsigned i = 0; i < state->count; ++i ) {
			const auto& body = state->bodies[i];
			if ( !body.asleep || !eligible( body ) )
				continue;
			const auto f = rigid::frame( body.positionCm, body.shape, body.rotation );
			if ( area.meets( rigid::swept( f.centre, f.centre, f.extent() + rigid::skinCm ) ) ) {
				state->wakeIsland( i );
				changed = true;
			}
		}
		return changed;
	}

public:
	void wakeAll() {
		for ( unsigned i = 0; i < state->count; ++i )
			state->wake( i );
	}
	void clearEvents() {
		state->eventCount = state->brokenCount = state->sleepCount = 0;
		if ( !needsStep() )
			state->warmCount = 0;
	}
	Body* find( uint64_t id ) {
		auto i = state->index( id );
		return i == rigid::fixed ? nullptr : state->bodies + i;
	}
	const Body* find( uint64_t id ) const {
		auto i = state->index( id );
		return i == rigid::fixed ? nullptr : state->bodies + i;
	}
	// Install a member pose after admission or split. The smallest live
	// member ID is the component root. Complete an entire group before
	// advancing. Independent distance or point links remain installed.
	const Weld* weld( uint64_t id ) const {
		const unsigned i = state->index( id );
		return i != rigid::fixed && state->welds[i].group ? &state->welds[i] : nullptr;
	}
	unsigned welded() const { return state->weldCount; }
	// Reactions belong to the current immutable contact span only.
	WeldReaction reaction( const Collision& event, bool first ) const {
		const auto before = std::less<const Collision*>{};
		if ( !state->materialLoads || before( &event, state->events ) ||
			 !before( &event, state->events + state->eventCount ) )
			throw std::invalid_argument( "Weld reaction needs a live contact" );
		const auto* values = state->reactions[&event - state->events] + ( first ? 0 : 2 );
		return { values[0].vector(), values[1].vector() };
	}
	void weld( uint64_t id, const Weld& binding ) {
		const auto i = state->index( id );
		if ( i == rigid::fixed || binding.group > id || !rigid::bounded( binding.centreCm, 1.e6f ) ||
			 !( std::abs( simd_length_squared( binding.rotation ) - 1.f ) < .0002f ) )
			throw std::invalid_argument( "Invalid welded member frame" );
		const auto& old = state->welds[i];
		if ( old.group == binding.group && simd_all( old.centreCm == binding.centreCm ) &&
			 simd_all( old.rotation == binding.rotation ) )
			return;
		state->wakeIsland( i );
		if ( old.group )
			--state->weldCount;
		if ( binding.group )
			++state->weldCount;
		state->welds[i] = binding;
	}
	RigidPointResponse pointResponse( uint64_t id, V3 pointCm ) const {
		const auto index = state->index( id );
		if ( index == rigid::fixed || !rigid::bounded( pointCm, 1.e7f ) )
			throw std::invalid_argument( "Unknown receiver or invalid application point" );
		if ( state->welds[index].group ) {
			rigid::PointGroup selected;
			selected.resolve( *state, index );
			return selected.response( pointCm );
		}
		const Body& b = state->bodies[index];
		rigid::Motion m;
		m.set( b, rigid::frame( b.positionCm, b.shape, b.rotation ) );
		return { m.invKg, .01f * ( pointCm - b.positionCm ), m.inverse };
	}
	// Resolve an external push as one transaction. Validate every recipient
	// before any wake, then publish only after all velocities are committed.
	// Admission and publication are local owner operations and may not
	// modify the solver or its membership.
	[[nodiscard]] bool applyImpulse( uint64_t id, V3 impulseNs, V3 pointCm, const auto& admit,
									 const auto& publish ) {
		const auto index = state->index( id );
		if ( index == rigid::fixed || !rigid::bounded( pointCm, 1.e7f ) ||
			 !rigid::bounded( impulseNs, 1.e10f ) )
			throw std::invalid_argument( "Invalid receiver or point impulse" );
		if ( simd_all( impulseNs == V3{} ) )
			return admit( std::as_const( state->bodies[index] ) );
		if ( !state->welds[index].group ) {
			auto b = state->bodies[index];
			if ( !admit( std::as_const( b ) ) )
				return false;
			orra::physics::impulse( b, impulseNs, pointCm );
			state->wakeIsland( index );
			state->bodies[index] = b;
			publish( std::as_const( b ) );
			return true;
		}
		rigid::PointGroup selected;
		selected.resolve( *state, index );
		const auto dv = rigid::wideCoordinates( impulseNs ) / selected.mass.kg;
		const auto dw = selected.mass.spin( pointCm, rigid::wideCoordinates( impulseNs ) );
		auto delta = [&]( const Body& b ) {
			return rigid::narrow( dv + simd_cross( dw, selected.mass.arm( b.positionCm ) ) );
		};
		// Validate the complete transaction before waking or mutating anything.
		for ( unsigned i = 0; i < selected.count; ++i ) {
			const auto& b = state->bodies[selected.order[i]];
			if ( !admit( b ) )
				return false;
			if ( !rigid::bounded( b.velocityMps + delta( b ), 1.e4f ) ||
				 !rigid::bounded( b.angularRadS + rigid::narrow( dw ), 1.e4f ) )
				throw std::invalid_argument( "Rigid group impulse exceeds motion range" );
		}
		state->wakeIsland( index );
		for ( unsigned i = 0; i < selected.count; ++i ) {
			auto& b = state->bodies[selected.order[i]];
			b.asleep = false;
			b.sleepTicks = 0;
			b.velocityMps += delta( b );
			b.angularRadS += rigid::narrow( dw );
		}
		for ( unsigned i = 0; i < selected.count; ++i )
			publish( std::as_const( state->bodies[selected.order[i]] ) );
		return true;
	}
	void impulse( uint64_t id, V3 impulseNs, V3 pointCm ) {
		(void)applyImpulse( id, impulseNs, pointCm, []( const Body& ) { return true; }, []( const Body& ) {} );
	}
	Body& add( const Body& body ) {
		rigid::checkBody( body );
		if ( find( body.id ) )
			throw std::invalid_argument( "Duplicate rigid id" );
		if ( state->count == maxBodies )
			throw std::length_error( "Rigid body capacity" );
		const unsigned slot = state->count++;
		state->supports[slot] = state->islands[slot] = 0;
		state->welds[slot] = {};
		state->bodies[slot] = body;
		state->indexInsert( body.id, slot );
		return state->bodies[slot];
	}
	// Dense erase can move the tail. Reacquire references by id afterwards.
	bool remove( uint64_t id ) {
		const auto index = state->index( id );
		if ( index == rigid::fixed )
			return false;
		state->wakeIsland( index );
		for ( unsigned j = 0; j < state->jointCount; ) {
			const auto& link = state->joints[j];
			if ( link.a == id || link.b == id )
				detach( link.id );
			else
				++j;
		}
		if ( const uint64_t group = state->welds[index].group ) {
			--state->weldCount;
			// A member can be retired independently by the generic solver.
			// Keep the rest frame, re-root by stable ID, or release a lone survivor.
			uint64_t root = UINT64_MAX;
			unsigned remaining = 0;
			for ( unsigned i = 0; i < state->count; ++i )
				if ( i != index && state->welds[i].group == group ) {
					root = std::min( root, state->bodies[i].id );
					++remaining;
				}
			if ( remaining == 1 || root != group )
				for ( unsigned i = 0; i < state->count; ++i )
					if ( i != index && state->welds[i].group == group ) {
						if ( remaining == 1 ) {
							state->welds[i] = {};
							--state->weldCount;
						} else
							state->welds[i].group = root;
					}
		}
		const unsigned last = state->count - 1;
		state->indexErase( id, index );
		if ( index < last ) {
			const uint64_t tailId = state->bodies[last].id;
			state->indexErase( tailId, last );
			state->bodies[index] = state->bodies[last];
			state->welds[index] = state->welds[last];
			state->supports[index] = state->supports[last];
			state->islands[index] = state->islands[last];
			--state->count;
			state->indexInsert( tailId, index );
		} else {
			--state->count;
		}
		state->forgetSupport( id );
		if ( !state->count )
			state->gravity = {};
		return true;
	}
	void attach( const DistanceConstraint& link ) {
		if ( !link.id || !find( link.a ) || link.a == link.b || ( link.b && !find( link.b ) ) ||
			 !rigid::bounded( link.anchorACm, 1.e7f ) || !rigid::bounded( link.anchorBCm, 1.e7f ) ||
			 !( link.distanceCm >= 0 && link.distanceCm < 1.e7f && link.breakImpulseNs >= 0 &&
				link.breakImpulseNs < 1.e10f ) ||
			 ( link.tensionOnly && !link.distanceCm ) )
			throw std::invalid_argument( "Invalid rigid constraint" );
		for ( const auto& x : constraints() )
			if ( x.id == link.id )
				throw std::invalid_argument( "Duplicate rigid constraint" );
		if ( state->jointCount == maxBodies )
			throw std::length_error( "Rigid constraint capacity" );
		state->joints[state->jointCount++] = link;
		state->wakeIsland( state->index( link.a ) );
		state->wakeIsland( state->index( link.b ) );
	}
	bool detach( uint64_t id ) {
		for ( unsigned i = 0; i < state->jointCount; ++i ) {
			auto& link = state->joints[i];
			if ( link.id == id ) {
				state->wakeIsland( state->index( link.a ) );
				state->wakeIsland( state->index( link.b ) );
				link = state->joints[--state->jointCount];
				return true;
			}
		}
		return false;
	}
	void shift( V3 deltaCm ) {
		if ( !rigid::bounded( deltaCm, 1.e7f ) )
			throw std::invalid_argument( "Invalid rigid origin shift" );
		for ( auto& body : bodies() )
			body.positionCm += deltaCm;
		for ( unsigned i = 0; i < state->eventCount; ++i )
			state->events[i].pointCm += deltaCm;
		for ( unsigned i = 0; i < state->jointCount; ++i )
			if ( !state->joints[i].b )
				state->joints[i].anchorBCm += deltaCm;
	}
	void step( std::span<const Collider> colliders, V3 gravity = earth ) {
		step( colliders, gravity, []( Body& ) {} );
	}
	// A continuous force source receives a copy at tick start. Apply
	// its whole-tick velocity increments there once, including on sleepers.
	// The integrator owns the two half kicks and the resulting drift.
	template <class Forces> void step( std::span<const Collider> colliders, V3 gravity, Forces&& apply ) {
		integrate( colliders, gravity, apply, false );
	}
	// For event-driven owners only. Wake dirty static surfaces and fluid
	// regions first. A sweep from an awake body can wake a dormant island.
	template <class Forces> void stepActive( std::span<const Collider> colliders, V3 gravity, Forces&& apply ) {
		integrate( colliders, gravity, apply, true );
	}
	// run(chunkCount, work) must join before returning. Task completion
	// order cannot change contact order or impulse accumulation.
	template <class Forces, class Batch>
	void stepActive( std::span<const Collider> colliders, V3 gravity, Forces&& apply, Batch&& run ) {
		integrate( colliders, gravity, apply, true, run );
	}

	// An optional read-only coating query multiplies dry friction at
	// each contact point. The same point can be tested repeatedly.
	template <class Forces, class Batch, class Surface>
	void stepActive( std::span<const Collider> colliders, V3 gravity, Forces&& apply, Batch&& run,
					 const Surface& scale ) {
		integrate( colliders, gravity, apply, true, run, scale );
	}
	// Capture only accepted drift, excluding trial paths, collision repair
	// displacement and changes in velocity with no elapsed time.
	template <class Forces, class Batch, class Surface>
	void stepActive( std::span<const Collider> colliders, V3 gravity, Forces&& apply, Batch&& run,
					 const Surface& scale, rigid::Travel& travel ) {
		travel.begin( bodies() );
		integrate( colliders, gravity, apply, true, run, scale, &travel );
		travel.finish( bodies() );
	}
	void stepActive( std::span<const Collider> colliders, V3 gravity = earth ) {
		stepActive( colliders, gravity, []( Body& ) {} );
	}

private:
	template <class Forces, class Batch = rigid::InlineBatch, class Surface = rigid::DrySurface>
	void integrate( std::span<const Collider> colliders, V3 gravity, Forces& apply, bool activeOnly,
					Batch&& run = {}, const Surface& scale = {}, rigid::Travel* travel = nullptr ) {
		if ( !rigid::bounded( gravity, 1.e4f ) )
			throw std::invalid_argument( "Invalid rigid gravity" );
		state->eventCount = state->brokenCount = state->sleepCount = 0;
		if ( !state->count )
			return;
		if ( activeOnly && simd_all( state->gravity == gravity ) && !needsStep() ) {
			state->warmCount = 0;
			return;
		}
		rigid::Step<Batch, Surface> tick{ *state, *scratch, gravity, activeOnly, run, scale, travel };
		tick.start( colliders );
		for ( unsigned i = 0; i < state->count; ++i ) {
			auto& body = state->bodies[i];
			if ( activeOnly && body.asleep ) {
				scratch->halfKick[i] = { gravity * ( .5f * SimulationTick ), {} };
				continue;
			}
			Body evaluated = body;
			// A mass receipt identifies the velocity immediately after intake,
			// before buoyancy and drag. With an ordinary callback, changed mass
			// and velocity describe a single impulse at the start of the step.
			if constexpr ( std::is_same_v<std::remove_cvref_t<std::invoke_result_t<Forces&, Body&>>,
										  MassExchange> ) {
				const MassExchange receipt = apply( evaluated );
				rigid::checkBody( evaluated );
				const double expected = body.poreKg + receipt.liquidKg + receipt.rainKg - receipt.evaporatedKg;
				const double scale =
					body.poreKg + std::abs( receipt.liquidKg ) + receipt.rainKg + receipt.evaporatedKg;
				if ( !( receipt.rainKg >= 0. && receipt.evaporatedKg >= 0. && std::isfinite( expected ) &&
						std::abs( expected - evaluated.poreKg ) <=
							8. * std::numeric_limits<double>::epsilon() * scale ) ||
					 !rigid::bounded( receipt.velocityMps, 1.e4f ) ||
					 !rigid::bounded( receipt.angularRadS, 1.e4f ) )
					throw std::invalid_argument( "Unbalanced rigid mass exchange" );
				if ( scale > body.poreKg || body.poreKg != evaluated.poreKg ) {
					if ( body.asleep )
						state->wakeIsland( i );
					body.velocityMps = receipt.velocityMps;
					body.angularRadS = receipt.angularRadS;
					body.poreKg = evaluated.poreKg;
				}
			} else {
				apply( evaluated );
				rigid::checkBody( evaluated );
				if ( body.poreKg != evaluated.poreKg ) {
					if ( body.asleep )
						state->wakeIsland( i );
					body.velocityMps = evaluated.velocityMps;
					body.angularRadS = evaluated.angularRadS;
					body.poreKg = evaluated.poreKg;
				}
			}
			const V3 dv = evaluated.velocityMps - body.velocityMps;
			const V3 dw = evaluated.angularRadS - body.angularRadS;
			body.wetness = evaluated.wetness;
			if ( body.asleep && ( !evaluated.asleep || simd_any( dv != V3{} ) || simd_any( dw != V3{} ) ) )
				state->wake( i );
			scratch->halfKick[i] = { .5f * ( gravity * SimulationTick + dv ), .5f * dw };
		}
		state->materialLoads = state->weldCount != 0;
		scratch->weld.build( *state );
		tick.solve( true, false );
		tick.drift();
		tick.solve( true, true );
		tick.finish();
	}

public:
	uint64_t digest() const {
		if ( !state->count && !state->eventCount && !state->brokenCount && !state->sleepCount )
			return 0;
		uint64_t hash = 14695981039346656037ull;
		auto word = [&]( uint64_t n ) { hash = ( hash ^ n ) * 1099511628211ull; };
		auto scalar = [&]( float f ) { word( std::bit_cast<uint32_t>( f ) ); };
		auto vector = [&]( V3 v ) {
			scalar( v.x );
			scalar( v.y );
			scalar( v.z );
		};
		word( state->count );
		vector( state->gravity );
		for ( const auto& body : bodies() ) {
			word( body.id );
			word( uint8_t( body.shape.kind ) );
			vector( body.shape.halfCm );
			vector( body.positionCm );
			vector( body.rotation.xyz );
			scalar( body.rotation.w );
			vector( body.velocityMps );
			vector( body.angularRadS );
			scalar( body.densityKgM3 );
			scalar( body.friction );
			scalar( body.restitution );
			word( uint8_t( body.material ) );
			word( body.group );
			word( body.mask );
			word( body.sleepTicks );
			word( body.asleep );
			scalar( body.wetness );
			if ( body.poreKg != 0. )
				word( std::bit_cast<uint64_t>( body.poreKg ) );
		}
		for ( unsigned i = 0; i < state->count; ++i )
			word( state->supports[i] );
		for ( unsigned i = 0; i < state->count; ++i )
			word( state->islands[i] );
		if ( state->weldCount ) {
			word( state->weldCount );
			for ( unsigned i = 0; i < state->count; ++i ) {
				const auto& w = state->welds[i];
				if ( !w.group )
					continue;
				word( state->bodies[i].id );
				word( w.group );
				vector( w.centreCm );
				vector( w.rotation.xyz );
				scalar( w.rotation.w );
			}
		}
		word( state->jointCount );
		for ( const auto& link : constraints() ) {
			word( link.id );
			word( link.a );
			word( link.b );
			vector( link.anchorACm );
			vector( link.anchorBCm );
			scalar( link.distanceCm );
			scalar( link.breakImpulseNs );
			word( link.tensionOnly );
		}
		word( state->warmCount );
		for ( unsigned i = 0; i < state->warmCount; ++i ) {
			const auto& s = state->warm[i];
			word( s.a );
			word( s.b );
			vector( s.normal );
			word( s.count );
			for ( unsigned j = 0; j < s.count; ++j ) {
				vector( s.samples[j].localAM.vector() );
				vector( s.samples[j].localBM.vector() );
				vector( s.samples[j].impulse.vector() );
			}
		}
		word( state->eventCount );
		for ( const auto& hit : contacts() ) {
			word( hit.a );
			word( hit.b );
			vector( hit.pointCm );
			vector( hit.normal );
			vector( hit.relativeMps );
			vector( hit.impulseNs );
			scalar( hit.fraction );
			scalar( hit.dissipatedJ );
			scalar( hit.slidingJ );
			vector( hit.localPointACm );
			vector( hit.localPointBCm );
			for ( int axis = 0; axis < 4; ++axis ) {
				scalar( hit.firstRotationA[axis] );
				scalar( hit.firstRotationB[axis] );
			}
			word( hit.workAtContact );
			if ( state->materialLoads )
				for ( const auto& v : state->reactions[&hit - state->events] )
					vector( v.vector() );
		}
		word( state->brokenCount );
		for ( auto id : broken() )
			word( id );
		word( state->sleepCount );
		for ( auto id : newlySlept() )
			word( id );
		return hash;
	}

private:
	std::unique_ptr<rigid::State> state = std::make_unique<rigid::State>();
	std::unique_ptr<rigid::Scratch> scratch = std::make_unique<rigid::Scratch>();
};
} // namespace orra::physics
