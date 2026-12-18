#include "Game/Combat/Delivery.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace engine::core;
using namespace engine::ecs;
using namespace engine::fx;
using namespace engine::jobs;
using namespace engine::physics::rigid;
using namespace engine::physics::collision;
using namespace engine::physics::ragdoll;
using namespace engine::physics::ik;

namespace {

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}

void near( float actual, float expected, float eps, const char* msg ) {
	if ( !( std::abs( actual - expected ) <= eps ) ) {
		std::fprintf( stderr, "FAIL %s: actual=%.6g expected=%.6g eps=%.6g\n", msg, actual, expected, eps );
		throw std::runtime_error( msg );
	}
}

void nearV3( V3 a, V3 b, float eps, const char* msg ) {
	near( a.x, b.x, eps, msg );
	near( a.y, b.y, eps, msg );
	near( a.z, b.z, eps, msg );
}

V4 axisAngle( float rad, V3 axis ) {
	return simd_quaternion( rad, gjk_math::safeNormalize( axis ) ).vector;
}

// ============================================================================
// 1. QBVH4 Dual-Layer NEON SIMD Broadphase vs Brute-Force Oracle + Concurrency
// ============================================================================
// An equal-size Morton rebuild may move every leaf without changing
// the node count. A point update after either refit buffer becomes current
// must expand the parents of the newly published tree.
void testRebuiltParentLinks() {
	for ( bool reverse : { false, true } )
		for ( unsigned pass = 0; pass < 4; ++pass ) {
			QuadTree4 tree( true );
			constexpr unsigned n = 257;
			std::vector<BroadphaseBody> entries( n );
			for ( unsigned k = 0; k < 2; ++k ) {
				for ( unsigned i = 0; i < n; ++i ) {
					const V3 p = { 10.f * ( k && reverse ? n - 1 - i : i ), 0, 0 };
					entries[i] = { ( 1ull << 63 ) + i, p - 1.f, p + 1.f, 1u << ( i % 7 ), i };
				}
				tree.build( entries );
			}
			for ( unsigned i = 0; i < pass; ++i )
				tree.refit();
			for ( const auto& e : entries ) {
				const V3 p = { -10.f - 10.f * e.userIndex, 44.f, 0.f };
				require( tree.updateBounds( e.id, p - 1.f, p + 1.f ), "refit lost the active id" );
				unsigned hits = 0;
				tree.queryBox( p, p, e.layerMask, [&]( const auto& leaf ) { hits += leaf.id == e.id; } );
				require( hits == 1, "rebuild and refit published stale parent links" );
			}
		}
	std::puts( "[QBVH4] 2056 post-rebuild leaf moves, both refit buffers, no missing or duplicate hits" );
}

// Query scheduling is independent of fitted envelopes. Body leaves alone
// receive the configured broadphase skin.
void testQBVH4Profile() {
	Qbvh4Config config;
	config.parallelMortonThreshold = 16;
	config.parallelMortonChunk = 3;
	config.parallelQueryMinCount = 2;
	config.parallelQueryMinChunk = 1;
	config.maxWorkerThreads = 2;
	config.defaultLeafMarginCm = .4f;
	QBVH4 index( config );
	config.defaultLeafMarginCm = 0.f;
	require( index.staticLayer().getConfig() == index.dynamicLayer().getConfig() &&
				 index.getConfig().defaultLeafMarginCm == .4f,
			 "Tree lost its immutable profile" );
	std::array<engine::physics::rigid::Body, 67> bodies{};
	std::array<std::pair<V3, V3>, 67> boxes{};
	for ( unsigned i = 0; i < bodies.size(); ++i ) {
		bodies[i].id = i + 1;
		bodies[i].positionCm = V3{ 6.f * i, 0, 0 };
		const V3 point = bodies[i].positionCm + V3{ 1.25f, 0.f, 0.f };
		boxes[i] = { point, point };
	}
	index.buildDynamic( bodies );
	for ( uint32_t workers : { 1u, 0u, 4u } ) {
		std::array<std::atomic<unsigned>, 67> visits{};
		const auto granted = index.queryBoxBatchParallel(
			boxes, ~0u,
			[&]( size_t i, const BroadphaseBody& body ) {
				require( visits.at( i ).fetch_add( 1u ) == 0u && body.id == bodies[i].id,
						 "Incorrect profile candidate" );
			},
			workers );
		const unsigned limit = workers == 1u ? 1u : 2u;
		require( granted >= 1u && granted <= limit, "Batch exceeded the profile or caller's limit" );
		for ( const auto& n : visits )
			require( n.load() == 1u, "Missing profile candidate" );
	}
	bool threw = false;
	try {
		index.queryBoxBatchParallel( boxes, ~0u, []( size_t i, const BroadphaseBody& ) {
			if ( i == 0u )
				throw std::domain_error( "stop" );
		} );
	} catch ( const std::domain_error& ) {
		threw = true;
	}
	require( threw, "Lost visitor failure" );
	const std::span<const std::pair<V3, V3>> none;
	require( index.queryBoxBatchParallel( none, ~0u, []( size_t, const BroadphaseBody& ) {} ) == 0u,
			 "Empty query received workers" );
	auto single = index.getConfig();
	single.maxWorkerThreads = 1u;
	QBVH4 serial( single );
	serial.buildDynamic( bodies );
	const auto owner = std::this_thread::get_id();
	std::atomic<unsigned> hits{};
	const auto actual = serial.queryBoxBatchParallel(
		boxes, ~0u,
		[&]( size_t, const BroadphaseBody& ) {
			require( std::this_thread::get_id() == owner, "One-worker tree escaped its owner" );
			++hits;
		},
		18u );
	require( actual == 1u && hits == boxes.size(), "Caller request bypassed the configured tree cap" );
	const std::array<BroadphaseBody, 1> fitted = { { { 1, { -1, -1, -1 }, { 1, 1, 1 }, ~0u, 0 } } };
	index.buildDynamic( fitted );
	index.buildDynamic( fitted );
	require( !index.queryBoxAny( boxes[0].first, boxes[0].second, ~0u,
								 []( const BroadphaseBody& ) { return true; } ),
			 "Expanded explicit body bounds" );
}

void testGeneratedLayers() {
	Qbvh4Config cfg;
	cfg.parallelMortonThreshold = 16;
	cfg.parallelMortonChunk = 5;
	cfg.maxWorkerThreads = 3;
	QBVH4 index( cfg );
	unsigned access = 0, generation = 0;
	auto leaf = []( uint32_t slot, unsigned layer, unsigned epoch ) {
		const float x = 6.f * float( slot );
		const float y = 10.f * float( layer );
		return BroadphaseBody{ ( uint64_t( epoch + 1 ) << 32 ) + layer * 5000 + slot,
							   { x, y, -1.f },
							   { x + 2.f, y + 2.f, 1.f },
							   1u << layer,
							   slot * 7u + layer };
	};
	auto place = [&]( bool active, unsigned size ) {
		access = 0;
		const unsigned stamp = generation;
		auto emit = [&]( uint32_t slot ) {
			require( slot == access++, "Generated leaf visited twice or out of slot order" );
			return leaf( slot, active, stamp );
		};
		const uint32_t grant = active ? index.buildDynamicGenerated( size, emit, 1u )
									  : index.buildStaticGenerated( size, emit, 4u );
		require( access == size && ( size ? ( grant > 0 && grant <= ( active ? 1u : 3u ) ) : grant == 0u ),
				 "Invalid generator dispatch" );
	};
	auto verify = [&]( bool active, unsigned size, unsigned stamp ) {
		const uint32_t layer = 1u << unsigned( active );
		std::vector<unsigned> visits( size, 0u );
		index.queryBox( V3{ -1.f, -1.f, -2.f }, V3{ 4096.f, 20.f, 2.f }, layer, [&]( const BroadphaseBody& b ) {
			const unsigned slot = b.userIndex / 7u;
			require( slot < size && ++visits.at( slot ) == 1u, "Stale or duplicate generated body" );
			const auto expected = leaf( slot, active, stamp );
			require( b.id == expected.id && b.layerMask == layer && b.userIndex == expected.userIndex &&
						 b.minCm.x == expected.minCm.x && b.maxCm.y == expected.maxCm.y,
					 "Generator changed the fitted envelope or identity" );
			const auto found = index.findBody( expected.id );
			require( found.found && found.isDynamic == active && found.slot == slot &&
						 found.body.userIndex == b.userIndex,
					 "Generated lookup lost the opposite layer" );
		} );
		for ( auto v : visits )
			require( v == 1, "Generated layer lost a body" );
	};
	place( false, 121 );
	place( true, 372 );
	verify( false, 121, 0 );
	verify( true, 372, 0 );
	++generation;
	place( false, 43 );
	require( !index.findBody( leaf( 4, 0, 0 ).id ).found, "Replaced static body still present" );
	verify( false, 43, 1 );
	verify( true, 372, 0 );
	++generation;
	place( true, 113 );
	verify( false, 43, 1 );
	verify( true, 113, 2 );
	require( !index.findBody( leaf( 0, 1, 0 ).id ).found, "Replaced dynamic body still present" );
	bool oversized = false;
	try {
		index.buildDynamicGenerated( size_t( 1 ) << 31, [&]( uint32_t i ) { return leaf( i, 1, 2 ); } );
	} catch ( const std::length_error& ) {
		oversized = true;
	}
	require( oversized, "Accepted empty lane as a dynamic leaf" );
	oversized = false;
	try {
		index.buildStaticGenerated( size_t( 1 ) << 31, [&]( uint32_t i ) { return leaf( i, 0, 0 ); } );
	} catch ( const std::length_error& ) {
		oversized = true;
	}
	require( oversized, "Accepted empty lane as a static leaf" );
	verify( true, 113, 2 );
	place( true, 0 );
	verify( false, 43, 1 );
	verify( true, 0, 0 );
	for ( auto invalid : { 0u, 1u } ) {
		QBVH4 fresh( cfg );
		bool rejected = false;
		try {
			fresh.buildDynamicGenerated( 2, [&]( uint32_t i ) {
				auto b = leaf( i, 1, 0 );
				b.id = invalid;
				return b;
			} );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		require( rejected, "Generated zero or duplicate body ID accepted" );
		require( !fresh.dynamicCount() && !fresh.dynamicLayer().getBody( invalid ) &&
					 !fresh.findBody( invalid ).found,
				 "Rejected roster left a partial identity" );
		std::array<BroadphaseBody, 1> real{ leaf( 0, 1, 7 ) };
		fresh.buildDynamic( real );
		require( fresh.dynamicCount() == 1 && fresh.findBody( real[0].id ).found,
				 "Valid replacement after rejection lost" );
	}
	// A body may still be in the previous moving roster when its resting
	// layer is installed. Both publication orders must give the same handoff.
	auto moving = leaf( 2, 1, 1 );
	moving.id = leaf( 3, 0, 1 ).id;
	const auto checkPlacement = [&]( bool active ) {
		const auto found = index.findBody( moving.id );
		require( found.found && found.isDynamic == active && found.slot == ( active ? 0u : 3u ) &&
					 found.body.userIndex == ( active ? moving.userIndex : 21u ),
				 "Incorrect layer after handoff" );
	};
	for ( int order = 0; order < 2; ++order ) {
		index.clear();
		const std::array mobile{ moving };
		if ( order )
			index.buildDynamic( mobile );
		index.buildStaticGenerated( 11, [&]( uint32_t i ) { return leaf( i, 0, 1 ); } );
		if ( !order )
			index.buildDynamic( mobile );
		checkPlacement( true );
		index.buildDynamic( std::span<const BroadphaseBody>{} );
		checkPlacement( false );
		index.insertDynamic( moving );
		checkPlacement( true );
		require( index.removeDynamic( moving.id ), "Published body missing on removal" );
		checkPlacement( false );
		bool failed = false;
		try {
			index.buildDynamicGenerated( 6, [&]( uint32_t i ) {
				if ( i == 3 )
					throw std::runtime_error( "Cancelled producer" );
				return leaf( i, 1, 3 );
			} );
		} catch ( const std::runtime_error& ) {
			failed = true;
		}
		require( failed && !index.dynamicCount() && !index.findBody( leaf( 0, 1, 3 ).id ).found,
				 "Failed producer published a partial dynamic layer" );
		checkPlacement( false );
	}
	std::puts(
		"[QBVH4] Generated layers verified through independent replacement, empty, invalid and overflow" );
}

// Tight pairs can overflow the contact reservation or occupy only a few
// separated slots. Vary the reservation and the thread grant independently.
void testPackedContacts() {
	const auto build = []( ParallelPhysicsWorld& w, unsigned n, bool loose ) {
		w.addBody( ConvexShape::makeBox( { 600, 600, 4 } ), { 0, 0, -4 }, identity, 1000.f, true );
		const auto box = ConvexShape::makeBox( { 3, 3, 3 } );
		for ( unsigned i = 0; i < n; ++i ) {
			const float pitch = loose ? 12.f : 5.999f;
			const V3 p{ pitch * float( i % 7 ), pitch * float( i / 7 % 7 ), 2.999f + pitch * float( i / 49 ) };
			w.addBody( box, p, identity, 680.f, false, false, .5f, .08f, 0x100000000ULL + 7u * ( n - i ) );
		}
	};
	auto equal = []( const RigidContactEvent& a, const RigidContactEvent& b ) {
		return a.bodyIdA == b.bodyIdA && a.bodyIdB == b.bodyIdB && simd_all( a.pointCm == b.pointCm ) &&
			   simd_all( a.normal == b.normal ) && a.normalImpulseNs == b.normalImpulseNs &&
			   a.penetrationCm == b.penetrationCm;
	};
	uint64_t events = 0;
	for ( unsigned n : { 63u, 64u, 65u, 217u } ) {
		for ( bool loose : { false, true } ) {
			ParallelSolverConfig serial{};
			serial.enableParallel = false;
			serial.emitContactEvents = true;
			ParallelPhysicsWorld reference;
			build( reference, n, loose );
			std::array<std::vector<RigidContactEvent>, 8> history;
			std::array<uint64_t, 8> states;
			auto advance = [&]( auto& w, auto& cfg, unsigned k ) {
				if ( k == 3 )
					w.setBodyKinematic( 3, { 62, 7, 3 }, identity );
				if ( k == 5 )
					w.setBodyDynamic( 3, { .05f, .01f, 0 }, {} );
				w.step( 1.f / 120.f, earth, cfg );
			};
			for ( unsigned k = 0; k < states.size(); ++k ) {
				advance( reference, serial, k );
				states[k] = reference.digest();
				auto h = reference.contactEvents();
				history[k].assign( h.begin(), h.end() );
			}
			require( loose ? history[0].size() < n : history[0].size() > n,
					 "Contact pressure case lost its load" );
			for ( unsigned limit : { 1u, 2u, 0u } ) {
				ParallelPhysicsWorld trial;
				if ( limit )
					trial.reserve( limit == 1u ? n : 4 * n );
				build( trial, n, loose );
				auto cfg = serial;
				cfg.parallelCollisionBodies = 1u;
				cfg.enableParallel = true;
				cfg.maxWorkerThreads = limit;
				for ( unsigned k = 0; k < states.size(); ++k ) {
					advance( trial, cfg, k );
					auto h = trial.contactEvents();
					require( trial.digest() == states[k] && h.size() == history[k].size(),
							 "Contact allocation changed the body state or hit count" );
					const auto grant = trial.telemetry().workers.collision;
					require( grant && ( !limit || grant <= limit ), "Collision ignored the thread grant" );
					require( std::equal( h.begin(), h.end(), history[k].begin(), equal ),
							 "Contact order, patch or impulse changed" );
					events += h.size();
				}
			}
		}
	}
	std::printf( "[Contacts] %llu dense and sparse events matched through a kinematic change\n",
				 static_cast<unsigned long long>( events ) );
}

void testDensePublication() {
	std::array<BroadphaseBody, 65> state;
	for ( uint32_t i = 0; i < state.size(); ++i ) {
		const float x = 10.f * i;
		state[i] = { 0x10000004full + 5u * i, { x, -1, -2 }, { x + 2, 1, 2 }, 2u, 500u + i };
	}
	QuadTree4 tree( true );
	StaticQBVH4 fixed;
	const auto read = [&]( uint32_t slot ) noexcept -> const BroadphaseBody& { return state[slot]; };
	auto expect = [&]( size_t n, bool rebuild ) {
		const auto built = tree.rebuildCount(), refit = tree.refitCount();
		const auto grant = tree.publishDense( n, read, 1u );
		if ( n ) {
			require( tree.rebuildCount() == built + unsigned( rebuild ) &&
						 tree.refitCount() == refit + unsigned( !rebuild ),
					 "Wrong tree publication lifetime" );
			require( grant == unsigned( rebuild ), "Refit re-entered a Morton build" );
		}
		unsigned scans = 0;
		fixed.buildGenerated( n, [&]( uint32_t i ) {
			require( i == scans++, "Static source revisited" );
			return read( i );
		} );
		require( scans == n && tree.bodyCount() == n, "Dropped generated source" );
		auto verify = [&]( const auto& layer ) {
			unsigned found = 0;
			std::array<bool, 65> visited{};
			layer.queryBox( V3{ -2, -5, -5 }, V3{ 1000, 5, 5 }, ~0u, [&]( const BroadphaseBody& b ) {
				auto it = std::find_if( state.begin(), state.begin() + n,
										[&]( const BroadphaseBody& s ) { return b.id == s.id; } );
				require( it != state.begin() + n && it->userIndex == b.userIndex &&
							 it->layerMask == b.layerMask && simd_all( b.minCm == it->minCm ) &&
							 simd_all( b.maxCm == it->maxCm ),
						 "Reused stale leaf or layer mask" );
				require( !visited[it - state.begin()], "Duplicate leaf after refit" );
				visited[it - state.begin()] = true;
				++found;
			} );
			require( found == n, "Lost leaf in dense publication" );
		};
		verify( tree );
		verify( fixed );
	};
	expect( 65, true );
	for ( auto& b : state ) {
		b.minCm.x += 3;
		b.maxCm.x += 3;
	}
	expect( 65, false );
	state.back().userIndex += 1;
	expect( 65, true );
	state.back().layerMask = 1u;
	expect( 65, true );
	state.back().id += 43;
	expect( 65, true );
	std::swap( state.front(), state.back() );
	expect( 65, true );
	expect( 1, true );
	expect( 0, true );
	expect( 65, true );
	expect( 65, false );
	bool refused = false;
	try {
		fixed.buildGenerated( size_t( 1 ) << 31, read );
	} catch ( const std::length_error& ) {
		refused = true;
	}
	require( refused, "Static tree accepted sentinel as leaf" );
	bool failed = false;
	try {
		fixed.buildGenerated( 6, [&]( uint32_t i ) {
			if ( i == 3 )
				throw std::runtime_error( "Cancelled stationary producer" );
			return state[i];
		} );
	} catch ( const std::runtime_error& ) {
		failed = true;
	}
	require( failed && fixed.empty() && !fixed.size(), "Failed producer published a partial static layer" );
	std::puts( "[QBVH4] Dense casts match static geometry after reorder, layer, ID, bounds and removal" );
}

void testQBVH4Broadphase() {
	std::mt19937 rng( 20260401u );
	std::uniform_real_distribution<float> posDist( -4000.f, 4000.f );
	std::uniform_real_distribution<float> halfDist( 8.f, 90.f );

	constexpr uint32_t kNumStatic = 2048;
	constexpr uint32_t kNumDynamic = 256;

	std::vector<BroadphaseBody> staticBodies;
	std::vector<BroadphaseBody> dynamicBodies;
	staticBodies.reserve( kNumStatic );
	dynamicBodies.reserve( kNumDynamic );

	for ( uint32_t i = 0; i < kNumStatic; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ halfDist( rng ), halfDist( rng ), halfDist( rng ) };
		staticBodies.push_back( { uint64_t( i + 1 ), c - h, c + h, sceneryGroup, i } );
	}
	for ( uint32_t i = 0; i < kNumDynamic; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ halfDist( rng ), halfDist( rng ), halfDist( rng ) };
		dynamicBodies.push_back( { uint64_t( 100000 + i + 1 ), c - h, c + h, bodyGroup, i } );
	}

	QBVH4 bvh;
	bvh.buildStatic( staticBodies );
	bvh.buildDynamic( dynamicBodies );
	require( bvh.staticBuildCount() == 1, "Static QBVH4 should build exactly once" );
	require( bvh.staticCount() == kNumStatic && bvh.dynamicCount() == kNumDynamic, "QBVH4 counts mismatch" );

	// O(1) body ID lookup across both static and dynamic layers.
	for ( uint32_t i = 0; i < 64; ++i ) {
		const auto sLook = bvh.findBody( staticBodies[i * 17].id );
		require( sLook.found && !sLook.isDynamic && sLook.body.id == staticBodies[i * 17].id,
				 "Static O(1) lookup failed" );
		const auto dLook = bvh.findBody( dynamicBodies[i * 3].id );
		require( dLook.found && dLook.isDynamic && dLook.body.id == dynamicBodies[i * 3].id,
				 "Dynamic O(1) lookup failed" );
	}
	require( !bvh.findBody( 999999999ull ).found, "Unknown body ID must not be found" );

	// Move dynamic bodies over 12 frames using lock-free atomic expansion + refit: staticTree rebuilds MUST
	// stay 1!
	for ( int frame = 0; frame < 12; ++frame ) {
		for ( auto& d : dynamicBodies ) {
			const V3 delta{ 5.f, -3.f, 2.f };
			d.minCm += delta;
			d.maxCm += delta;
			require( bvh.updateDynamicBounds( d.id, d.minCm, d.maxCm ), "Dynamic bounds update failed" );
		}
		if ( frame % 4 == 3 )
			bvh.refitDynamic();
	}
	require( bvh.staticBuildCount() == 1, "Static QBVH4 must have ZERO per-tick rebuilds" );
	require( bvh.dynamicRefitCount() == 3, "Expected 3 dynamic refits" );

	// Exhaustive box-overlap verification vs brute-force oracle (0 misses, 0 extras!).
	std::vector<std::pair<V3, V3>> boxQueries;
	boxQueries.reserve( 200 );
	for ( int q = 0; q < 200; ++q ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ 150.f, 150.f, 150.f };
		boxQueries.push_back( { c - h, c + h } );
	}

	std::vector<uint64_t> qbvhIds;
	std::vector<uint64_t> bruteIds;
	qbvhIds.reserve( 128 );
	bruteIds.reserve( 128 );

	const auto t0 = std::chrono::steady_clock::now();
	size_t totalQbvhHits = 0;
	for ( const auto& [lo, hi] : boxQueries ) {
		qbvhIds.clear();
		bvh.queryBox( lo, hi, ~0u, [&]( const BroadphaseBody& b ) { qbvhIds.push_back( b.id ); } );
		totalQbvhHits += qbvhIds.size();
	}
	const auto t1 = std::chrono::steady_clock::now();

	size_t totalBruteHits = 0;
	for ( const auto& [lo, hi] : boxQueries ) {
		qbvhIds.clear();
		bruteIds.clear();
		bvh.queryBox( lo, hi, ~0u, [&]( const BroadphaseBody& b ) { qbvhIds.push_back( b.id ); } );
		for ( const auto& s : staticBodies )
			if ( qbvh_detail::scalarBoxOverlap( s.minCm, s.maxCm, lo, hi ) )
				bruteIds.push_back( s.id );
		for ( const auto& d : dynamicBodies )
			if ( qbvh_detail::scalarBoxOverlap( d.minCm, d.maxCm, lo, hi ) )
				bruteIds.push_back( d.id );
		std::sort( qbvhIds.begin(), qbvhIds.end() );
		std::sort( bruteIds.begin(), bruteIds.end() );
		require( qbvhIds == bruteIds, "QBVH4 box query diverged from brute-force oracle (misses or extras)" );
		totalBruteHits += bruteIds.size();
	}
	const auto t2 = std::chrono::steady_clock::now();
	require( totalQbvhHits == totalBruteHits && totalQbvhHits > 0, "QBVH4 total box hits mismatch" );

	// Exhaustive raycast slab verification (including axis-parallel rays) vs brute-force oracle.
	std::uniform_real_distribution<float> dirDist( -1.f, 1.f );
	for ( int r = 0; r < 200; ++r ) {
		const V3 orig{ posDist( rng ), posDist( rng ), posDist( rng ) };
		V3 dir = ( r < 12 ) ? V3{ float( r % 3 == 0 ), float( r % 3 == 1 ), float( r % 3 == 2 ) }
							: gjk_math::safeNormalize( V3{ dirDist( rng ), dirDist( rng ), dirDist( rng ) } );
		const float maxT = 2500.f;

		qbvhIds.clear();
		bruteIds.clear();
		bvh.queryRay( orig, dir, maxT, ~0u, [&]( const BroadphaseRayHit& h ) { qbvhIds.push_back( h.id ); } );
		for ( const auto& s : staticBodies ) {
			float te = 0.f, tx = 0.f;
			if ( qbvh_detail::scalarRayBox( orig, dir, maxT, s.minCm, s.maxCm, te, tx ) )
				bruteIds.push_back( s.id );
		}
		for ( const auto& d : dynamicBodies ) {
			float te = 0.f, tx = 0.f;
			if ( qbvh_detail::scalarRayBox( orig, dir, maxT, d.minCm, d.maxCm, te, tx ) )
				bruteIds.push_back( d.id );
		}
		std::sort( qbvhIds.begin(), qbvhIds.end() );
		std::sort( bruteIds.begin(), bruteIds.end() );
		require( qbvhIds == bruteIds, "QBVH4 ray query diverged from brute-force oracle" );
	}

	// Sphere-sweep verification vs brute-force Minkowski-expanded AABB oracle.
	for ( int s = 0; s < 100; ++s ) {
		const V3 from{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 to = from + V3{ dirDist( rng ) * 900.f, dirDist( rng ) * 900.f, dirDist( rng ) * 900.f };
		const float rad = 35.f;
		const V3 pad{ rad, rad, rad };

		qbvhIds.clear();
		bruteIds.clear();
		bvh.querySphereSweep( from, to, rad, ~0u,
							  [&]( const BroadphaseRayHit& h ) { qbvhIds.push_back( h.id ); } );
		for ( const auto& b : staticBodies ) {
			float te = 0.f, tx = 0.f;
			if ( qbvh_detail::scalarRayBox( from, to - from, 1.f, b.minCm - pad, b.maxCm + pad, te, tx ) )
				bruteIds.push_back( b.id );
		}
		for ( const auto& b : dynamicBodies ) {
			float te = 0.f, tx = 0.f;
			if ( qbvh_detail::scalarRayBox( from, to - from, 1.f, b.minCm - pad, b.maxCm + pad, te, tx ) )
				bruteIds.push_back( b.id );
		}
		std::sort( qbvhIds.begin(), qbvhIds.end() );
		std::sort( bruteIds.begin(), bruteIds.end() );
		require( qbvhIds == bruteIds, "QBVH4 sphere-sweep diverged from brute-force oracle" );
	}

	// Lock-free concurrent readers while dynamic tree rebuilds and swaps in background!
	std::atomic<bool> readerStarted{ false };
	std::atomic<bool> stopReaders{ false };
	std::atomic<uint64_t> concurrentReads{ 0 };
	std::thread readerThread( [&] {
		readerStarted.store( true, std::memory_order_release );
		do {
			for ( size_t i = 0; i < 32; ++i ) {
				bvh.queryBox( boxQueries[i].first, boxQueries[i].second, ~0u, [&]( const BroadphaseBody& ) {
					concurrentReads.fetch_add( 1, std::memory_order_relaxed );
				} );
			}
		} while ( !stopReaders.load( std::memory_order_acquire ) );
	} );
	while ( !readerStarted.load( std::memory_order_acquire ) )
		std::this_thread::yield();
	for ( int swapIter = 0; swapIter < 6; ++swapIter ) {
		bvh.prepareDynamicRebuild();
		bvh.commitDynamicRebuild();
	}
	stopReaders.store( true, std::memory_order_release );
	readerThread.join();
	require( concurrentReads.load() > 0, "Concurrent lock-free readers did not execute" );

	// Verify Qbvh4Config live wiring (defaultLeafMarginCm, parallel thresholds, worker cap).
	{
		Qbvh4Config customCfg{};
		customCfg.parallelMortonThreshold = 32u;
		customCfg.parallelMortonChunk = 8u;
		customCfg.parallelQueryMinCount = 16u;
		customCfg.parallelQueryMinChunk = 4u;
		customCfg.maxWorkerThreads = 1u;
		customCfg.defaultLeafMarginCm = 2.5f;
		QBVH4 cfgBvh( customCfg );
		engine::physics::rigid::Body b{};
		b.id = 777u;
		b.positionCm = V3{ 0.f, 0.f, 0.f };
		b.shape = { engine::physics::rigid::Geometry::Box, V3{ 10.f, 10.f, 10.f } };
		b.rotation = identity;
		b.group = bodyGroup;
		cfgBvh.buildDynamic( std::span<const engine::physics::rigid::Body>( &b, 1u ) );
		const auto look = cfgBvh.findBody( 777u );
		require( look.found, "Qbvh4Config custom tree lost body" );
		near( look.body.maxCm.x, 12.5f, 1e-3f, "Qbvh4Config defaultLeafMarginCm did not take effect" );
		near( look.body.minCm.x, -12.5f, 1e-3f, "Qbvh4Config defaultLeafMarginCm min bound mismatch" );
	}

	const double qbvhUs = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
	const double bruteUs = std::chrono::duration<double, std::micro>( t2 - t1 ).count() - qbvhUs;
	std::printf(
		"QBVH4 ok: 2048 static + 256 dynamic, 200 box queries=%.1f us (vs brute %.1f us, %.1fx speedup), "
		"staticBuilds=%llu concurrentHits=%llu\n",
		qbvhUs, std::max( 1.0, bruteUs ), std::max( 1.0, bruteUs ) / std::max( 0.1, qbvhUs ),
		(unsigned long long)bvh.staticBuildCount(), (unsigned long long)concurrentReads.load() );
}

// ============================================================================
// 2. GJK + EPA Narrowphase (All Shape Pairs + Inertia Tensors) + CCD Cast
// ============================================================================
void testGjkEpaAndCcd() {
	// 2A. Verify true DynamicCapsule analytical inertia tensor (both Z-aligned & tilted axis!).
	const ConvexShape zCap = ConvexShape::makeCapsule( 10.f, 20.f, V3{ 0.f, 0.f, 1.f } );
	const MassProperties zMp = zCap.computeMassProperties( 1000.f );
	const float rM = 0.1f, hM = 0.2f;
	constexpr float pi = std::numbers::pi_v<float>;
	const float mc = 1000.f * pi * rM * rM * ( 2.f * hM );
	const float ms = 1000.f * ( 4.f / 3.f ) * pi * rM * rM * rM;
	const float expectIPar = ( 0.5f * mc + 0.4f * ms ) * rM * rM;
	const float expectIPerp =
		mc * ( 0.25f * rM * rM + hM * hM / 3.f ) + ms * ( 0.4f * rM * rM + hM * hM + 0.75f * hM * rM );
	near( zMp.massKg, mc + ms, 1e-4f, "Capsule exact mass" );
	near( zMp.inertiaKgM2.columns[2].z, expectIPar, 1e-5f, "Capsule axial inertia" );
	near( zMp.inertiaKgM2.columns[0].x, expectIPerp, 1e-5f, "Capsule transverse inertia" );

	// Arbitrary axis (45 deg in XZ): eigenvalues along u and perp(u) must match exact I_par and I_perp!
	const V3 tiltAxis = gjk_math::safeNormalize( V3{ 1.f, 0.f, 1.f } );
	const V3 perpAxis = gjk_math::safeNormalize( V3{ -1.f, 0.f, 1.f } );
	const ConvexShape tiltCap = ConvexShape::makeCapsule( 10.f, 20.f, tiltAxis );
	const MassProperties tMp = tiltCap.computeMassProperties( 1000.f );
	near( simd_dot( tiltAxis, simd_mul( tMp.inertiaKgM2, tiltAxis ) ), expectIPar, 1e-5f,
		  "Arbitrary-axis capsule axial inertia" );
	near( simd_dot( perpAxis, simd_mul( tMp.inertiaKgM2, perpAxis ) ), expectIPerp, 1e-5f,
		  "Arbitrary-axis capsule transverse inertia" );

	// 2B. Verify CompoundShape exact parallel-axis theorem inertia!
	CompoundShape barbell;
	const ConvexShape weightBall = ConvexShape::makeSphere( 10.f );
	barbell.addChild( weightBall, V3{ -50.f, 0.f, 0.f }, identity, 1000.f );
	barbell.addChild( weightBall, V3{ +50.f, 0.f, 0.f }, identity, 1000.f );
	const MassProperties bMp = barbell.computeMassProperties();
	const MassProperties singleMp = weightBall.computeMassProperties( 1000.f );
	near( bMp.massKg, 2.f * singleMp.massKg, 1e-4f, "Compound total mass" );
	nearV3( bMp.comCm, V3{ 0.f, 0.f, 0.f }, 1e-4f, "Compound COM" );
	const float expectBarbellIZ = 2.f * ( singleMp.inertiaKgM2.columns[2].z + singleMp.massKg * 0.5f * 0.5f );
	near( bMp.inertiaKgM2.columns[2].z, expectBarbellIZ, 1e-4f, "Compound parallel-axis inertia Z" );
	near( bMp.inertiaKgM2.columns[0].x, 2.f * singleMp.inertiaKgM2.columns[0].x, 1e-4f,
		  "Compound parallel-axis inertia X" );

	// 2C. Build 18-vertex ConvexHull (truncated octahedron / crystal) & verify hill-climbing adjacency!
	std::vector<V3> hullVerts;
	for ( float sx : { -1.f, 1.f } )
		for ( float sy : { -1.f, 1.f } )
			for ( float sz : { -1.f, 1.f } )
				hullVerts.push_back( V3{ sx * 8.f, sy * 8.f, sz * 8.f } );
	hullVerts.push_back( V3{ 12.f, 0.f, 0.f } );
	hullVerts.push_back( V3{ -12.f, 0.f, 0.f } );
	hullVerts.push_back( V3{ 0.f, 12.f, 0.f } );
	hullVerts.push_back( V3{ 0.f, -12.f, 0.f } );
	hullVerts.push_back( V3{ 0.f, 0.f, 12.f } );
	hullVerts.push_back( V3{ 0.f, 0.f, -12.f } );
	const ConvexShape hull = ConvexShape::makeHull( hullVerts );
	require( hull.hull.hasAdjacency, "ConvexHull 1-skeleton adjacency failed to build" );

	// Verify hill-climbing support matches brute-force scan across 64 directions.
	uint32_t hint = 0;
	for ( int i = 0; i < 64; ++i ) {
		const float th = float( i ) * 0.37f;
		const float ph = float( i ) * 0.61f;
		const V3 dir{ std::cos( th ) * std::cos( ph ), std::sin( th ) * std::cos( ph ), std::sin( ph ) };
		const V3 hc = hull.supportLocal( dir, hint );
		float maxDot = -1e30f;
		for ( const V3& v : hullVerts )
			maxDot = std::max( maxDot, simd_dot( v, dir ) );
		near( simd_dot( hc, dir ), maxDot, 1e-4f, "ConvexHull hill-climbing missed global support" );
	}

	// 2D. Exercise GJK + EPA across ALL pairs of Sphere, Box, DynamicCapsule, ConvexHull!
	const ConvexShape shapes[4] = {
		ConvexShape::makeSphere( 10.f ),
		ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ),
		ConvexShape::makeCapsule( 6.f, 8.f, V3{ 0.f, 0.f, 1.f } ),
		hull,
	};
	const float xHalfSpan[4] = { 10.f, 10.f, 6.f, 12.f };

	for ( int i = 0; i < 4; ++i ) {
		for ( int j = i; j < 4; ++j ) {
			const float touchDist = xHalfSpan[i] + xHalfSpan[j];
			// Separated by exactly 4.0 cm along +X (A is at +x, B is at 0 -> normal B->A must be +X!).
			const auto sep = gjkEpaCollide( shapes[i], { V3{ touchDist + 4.f, 0.f, 0.f }, identity }, shapes[j],
											{ V3{}, identity } );
			require( !sep.colliding, "Separated shapes reported colliding" );
			near( sep.signedDistanceCm, 4.f, 0.05f, "GJK separated distance" );
			near( sep.normal.x, 1.f, 0.02f, "GJK separated normal B->A" );

			// Penetrating by 2.5 cm along +X:
			// For CrystalHull-vs-CrystalHull (i == 3 && j == 3), the exact Minkowski MTD exits
			// perpendicularly through the slanted 2:1 crystal facet n=(2,1,0)/sqrt(5),
			// depth=2.5*2/sqrt(5)=sqrt(5)! For Box-vs-CrystalHull, the box corner widens the
			// slanted-normal support to 30/sqrt(5), so the true MTD stays along +X at 2.5 cm.
			const bool slantedCrystalMtd = ( i == 3 && j == 3 );
			const float invSqrt5 = 1.f / std::sqrt( 5.f );
			const float expectedDepth = slantedCrystalMtd ? ( 2.5f * 2.f * invSqrt5 ) : 2.5f;
			const float expectedNx = slantedCrystalMtd ? ( 2.f * invSqrt5 ) : 1.f;
			const auto pen = gjkEpaCollide( shapes[i], { V3{ touchDist - 2.5f, 0.f, 0.f }, identity },
											shapes[j], { V3{}, identity } );
			require( pen.colliding, "Overlapping shapes reported separated" );
			near( -pen.signedDistanceCm, expectedDepth, 0.08f, "EPA penetration depth" );
			near( pen.normal.x, expectedNx, 0.05f, "EPA separating normal B->A" );
		}
	}

	// Compound vs Box and Compound vs Compound narrowphase.
	const auto compHit = gjkEpaCollide( barbell, { V3{ 0.f, 0.f, 0.f }, identity }, shapes[1],
										{ V3{ 68.f, 0.f, 0.f }, identity } );
	require( compHit.colliding, "Compound vs Box overlap missed" );
	near( -compHit.signedDistanceCm, 2.f, 0.08f, "Compound vs Box EPA depth" );

	// Coincident-center degenerate EPA blow-up check.
	const auto coind = gjkEpaCollide( shapes[1], { V3{}, identity }, shapes[0], { V3{}, identity } );
	require( coind.colliding && -coind.signedDistanceCm > 19.f, "Coincident-center EPA blowup failed" );

	// 2E. Continuous Collision Detection (GJK-Cast / Conservative Advancement) exact TOI!
	const ConvexShape bullet = ConvexShape::makeSphere( 2.f );
	const ConvexShape wall = ConvexShape::makeBox( V3{ 5.f, 50.f, 50.f } );
	// Sphere starts at x=-50 (right edge -48), moves to x=+50 (travel 100 cm). Wall left face at x=-5.
	// Distance to close = 43 cm -> exact TOI = 0.43!
	const CcdResult hit1 =
		gjkCast( bullet, { V3{ -50.f, 0.f, 0.f }, identity }, { V3{ +50.f, 0.f, 0.f }, identity }, wall,
				 { V3{}, identity }, { V3{}, identity } );
	require( hit1.hit, "CCD missed fast bullet through thin wall" );
	near( hit1.toi, 0.43f, 0.001f, "CCD exact TOI" );
	nearV3( hit1.normal, V3{ -1.f, 0.f, 0.f }, 1e-3f, "CCD exact impact normal B->A" );

	// Rotating capsule vs box CCD sweep.
	const CcdResult hitRot = gjkCast( zCap, { V3{ -40.f, 0.f, 0.f }, identity },
									  { V3{ +40.f, 0.f, 0.f }, axisAngle( 1.2f, V3{ 0.f, 1.f, 0.f } ) }, wall,
									  { V3{}, identity }, { V3{}, identity } );
	require( hitRot.hit && hitRot.toi > 0.f && hitRot.toi < 0.6f, "Rotational capsule CCD failed" );

	// Grazing miss must NOT falsely hit.
	const CcdResult miss =
		gjkCast( bullet, { V3{ -50.f, 60.f, 0.f }, identity }, { V3{ +50.f, 60.f, 0.f }, identity }, wall,
				 { V3{}, identity }, { V3{}, identity } );
	require( !miss.hit, "CCD false positive on clear pass" );

	// 2F. Compound rotational orbital-arc CCD sweep + GjkEpaConfig live wiring!
	{
		const ConvexShape orbSphere = ConvexShape::makeSphere( 1.f );
		CompoundShape rotor;
		rotor.addChild( orbSphere, V3{ 10.f, 0.f, 0.f } );
		const float s45 = std::sqrt( 0.5f );
		const Transform start{ V3{}, identity };
		const Transform end{ V3{}, V4{ 0.f, 0.f, s45, s45 } };
		const Transform targetXf{ V3{ 10.f * s45, 10.f * s45, 0.f }, identity };
		const CcdResult arcHit = gjkCast( rotor, start, end, orbSphere, targetXf, targetXf );
		require( arcHit.hit && arcHit.toi > 0.3f && arcHit.toi <= 0.5001f,
				 "Compound orbital-arc gjkCast missed target along circular arc!" );

		// Verify GjkEpaConfig takes live effect (strict 256-step CCD succeeds while 1-step budget stops early).
		GjkEpaConfig strictCfg{};
		strictCfg.gjkMaxIterations = 128u;
		strictCfg.gjkToleranceCm = 1e-5f;
		strictCfg.epaMaxIterations = 128u;
		strictCfg.epaToleranceCm = 1e-5f;
		strictCfg.ccdMaxSteps = 256u;
		strictCfg.ccdToleranceCm = 1e-4f;
		const CcdResult strictHit = gjkCast( rotor, start, end, orbSphere, targetXf, targetXf, strictCfg );
		require( strictHit.hit && strictHit.toi > 0.3f && strictHit.toi <= 0.5001f,
				 "GjkEpaConfig strict CCD preset failed on orbital sweep!" );

		GjkEpaConfig oneStepCfg = strictCfg;
		oneStepCfg.ccdMaxSteps = 1u;
		const CcdResult oneStep = gjkCast( rotor, start, end, orbSphere, targetXf, targetXf, oneStepCfg );
		require( !oneStep.hit, "GjkEpaConfig ccdMaxSteps=1 did not take live effect in gjkCast!" );
	}

	std::printf(
		"GjkEpa + CCD ok: all 10 convex pairs + compound + orbital arc + GjkEpaConfig + exact TOI=%.4f\n",
		hit1.toi );
}

// ============================================================================
// 3. Articulated Joints: Hinge Motor, ConeTwist Clamp, Slider, Breakable 6-DOF
// ============================================================================
void testArticulatedJoints() {
	ParallelSolverConfig cfg{};
	cfg.velocityIterations = 16;
	cfg.enableSleeping = false;
	cfg.enableParallel = false;

	// 3A. Hinge motor reaching target angle +0.8 rad against gravity!
	{
		ParallelPhysicsWorld w;
		const uint32_t anchor = w.addBody( ConvexShape::makeBox( V3{ 5.f, 5.f, 5.f } ), V3{ 0.f, 0.f, 100.f },
										   identity, 1000.f, true );
		const uint32_t arm = w.addBody( ConvexShape::makeBox( V3{ 25.f, 4.f, 4.f } ), V3{ 25.f, 0.f, 100.f },
										identity, 500.f, false );

		HingeJoint hj{};
		hj.id = 101;
		hj.bodyA = anchor;
		hj.bodyB = arm;
		hj.localAnchorACm = V3{ 0.f, 0.f, 0.f };
		hj.localAnchorBCm = V3{ -25.f, 0.f, 0.f };
		hj.localAxisA = V3{ 0.f, 1.f, 0.f };
		hj.localAxisB = V3{ 0.f, 1.f, 0.f };
		hj.localRefA = V3{ 1.f, 0.f, 0.f };
		hj.localRefB = V3{ 1.f, 0.f, 0.f };
		hj.enableLimits = true;
		hj.minAngleRad = -1.2f;
		hj.maxAngleRad = 1.2f;
		hj.motor.mode = MotorMode::Position;
		hj.motor.targetPosition = -0.8f; // lift arm upward against -Z gravity!
		hj.motor.stiffness = 240.f;
		hj.motor.damping = 28.f;
		hj.motor.maxForceOrTorque = 250.f;
		const uint32_t jIdx = w.addHingeJoint( hj );

		for ( int t = 0; t < 240; ++t )
			w.step( SimulationTick, earth, cfg );

		near( w.hinge( jIdx ).currentAngleRad, -0.8f, 0.04f,
			  "Hinge PD motor failed to hold target under gravity" );
		// Verify 3x3 LDLT anchor stays locked within 2 mm.
		const V3 armAnchorWorld =
			w.storage().position( arm ) + gjk_math::quatRotate( w.storage().rot[arm], V3{ -25.f, 0.f, 0.f } );
		nearV3( armAnchorWorld, V3{ 0.f, 0.f, 100.f }, 0.35f, "Hinge LDLT anchor drifted" );
	}

	// 3B. ConeTwist elliptical swing cone + twist clamp!
	{
		ParallelPhysicsWorld w;
		const uint32_t torso = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 15.f } ), V3{ 0.f, 0.f, 120.f },
										  identity, 1000.f, true );
		const uint32_t limb = w.addBody( ConvexShape::makeCapsule( 5.f, 15.f, V3{ 1.f, 0.f, 0.f } ),
										 V3{ 25.f, 0.f, 120.f }, identity, 500.f, false );

		ConeTwistJoint cj{};
		cj.id = 202;
		cj.bodyA = torso;
		cj.bodyB = limb;
		cj.localAnchorACm = V3{ 10.f, 0.f, 0.f };
		cj.localAnchorBCm = V3{ -15.f, 0.f, 0.f };
		cj.enableSwingLimit = true;
		cj.swingLimitYRad = 0.55f;
		cj.swingLimitZRad = 0.45f;
		cj.enableTwistLimit = true;
		cj.twistMinRad = -0.35f;
		cj.twistMaxRad = 0.35f;
		const uint32_t cIdx = w.addConeTwistJoint( cj );

		// Apply strong spin to test both swing cone and twist limits!
		w.storage().setAngularVelocity( limb, V3{ 14.f, 12.f, 10.f } );
		for ( int t = 0; t < 180; ++t )
			w.step( SimulationTick, earth, cfg );

		const auto& j = w.coneTwist( cIdx );
		const float ellip =
			std::hypot( j.currentSwingYRad / cj.swingLimitYRad, j.currentSwingZRad / cj.swingLimitZRad );
		require( ellip <= 1.15f, "ConeTwist swing cone limit violated" );
		require( j.currentTwistRad >= cj.twistMinRad - 0.1f && j.currentTwistRad <= cj.twistMaxRad + 0.1f,
				 "ConeTwist twist limit violated" );
	}

	// 3C. SliderJoint linear motor & limits!
	{
		ParallelPhysicsWorld w;
		const uint32_t rail = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ), V3{ 0.f, 0.f, 100.f },
										 identity, 1000.f, true );
		const uint32_t sled = w.addBody( ConvexShape::makeBox( V3{ 8.f, 8.f, 8.f } ), V3{ 0.f, 0.f, 100.f },
										 identity, 500.f, false );

		SliderJoint sj{};
		sj.id = 303;
		sj.bodyA = rail;
		sj.bodyB = sled;
		sj.localAxisA = V3{ 1.f, 0.f, 0.f };
		sj.enableLimits = true;
		sj.minDistM = -0.1f;
		sj.maxDistM = 0.6f;
		sj.motor.mode = MotorMode::Position;
		sj.motor.targetPosition = 0.35f;
		sj.motor.stiffness = 220.f;
		sj.motor.damping = 30.f;
		sj.motor.maxForceOrTorque = 300.f;
		const uint32_t sIdx = w.addSliderJoint( sj );

		for ( int t = 0; t < 240; ++t )
			w.step( SimulationTick, earth, cfg );

		near( w.slider( sIdx ).currentDistM, 0.35f, 0.02f, "Slider linear motor failed to reach target" );
		near( w.storage().position( sled ).z, 100.f, 0.4f, "Slider perpendicular lock sagged under gravity" );
	}

	// 3D. Breakable SixDofJoint threshold check!
	{
		ParallelPhysicsWorld w;
		const uint32_t base = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ), V3{ 0.f, 0.f, 100.f },
										 identity, 1000.f, true );
		const uint32_t plate = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 5.f } ), V3{ 0.f, 0.f, 80.f },
										  identity, 500.f, false );

		SixDofJoint j{};
		j.id = 404;
		j.bodyA = base;
		j.bodyB = plate;
		j.localAnchorACm = V3{ 0.f, 0.f, -10.f };
		j.localAnchorBCm = V3{ 0.f, 0.f, +10.f };
		for ( int a = 0; a < 3; ++a ) {
			j.linear[a].mode = AxisMode::Locked;
			j.angular[a].mode = AxisMode::Locked;
		}
		j.breakForceN = 1200.f;
		const uint32_t jIdx = w.addSixDofJoint( j );

		// Gentle gravity (19.6 N) hangs safely (< 1200 N).
		for ( int t = 0; t < 20; ++t )
			w.step( SimulationTick, earth, cfg );
		require( !w.sixDof( jIdx ).broken, "SixDofJoint broke prematurely under mild load" );

		// Massive shock impulse (-80 N*s @ 120 Hz -> 9600 N) exceeds breakForceN and clears stored impulse!
		w.applyImpulse( plate, V3{ 0.f, 0.f, -80.f }, w.storage().position( plate ) );
		w.step( SimulationTick, earth, cfg );
		require( w.sixDof( jIdx ).broken, "SixDofJoint failed to break above breakForceN" );
		near( simd_length( w.sixDof( jIdx ).linImpulseNs ), 0.f, 1e-6f,
			  "SixDofJoint failed to clear linImpulseNs on break" );
	}

	// 3E. Rate-independent break force across 60/120/240 Hz (#30) + exact XPBD compliance deflection (#31)!
	{
		auto runBreakRate = [&]( float hz, float pullN ) -> bool {
			ParallelPhysicsWorld w;
			const uint32_t base = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ),
											 V3{ 0.f, 0.f, 100.f }, identity, 1000.f, true );
			const uint32_t plate = w.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 5.f } ),
											  V3{ 0.f, 0.f, 85.f }, identity, 500.f, false );
			SixDofJoint j{};
			j.bodyA = base;
			j.bodyB = plate;
			j.localAnchorACm = V3{ 0.f, 0.f, -10.f };
			j.localAnchorBCm = V3{ 0.f, 0.f, +5.f };
			for ( int a = 0; a < 3; ++a )
				j.linear[a].mode = j.angular[a].mode = AxisMode::Locked;
			j.breakForceN = 400.f;
			const uint32_t jIdx = w.addSixDofJoint( j );
			const float dt = 1.f / hz;
			ParallelSolverConfig c{};
			c.enableSleeping = false;
			c.linearDamping = c.angularDamping = 0.f;
			for ( int t = 0; t < int( hz * 0.25f ); ++t ) {
				w.applyImpulse( plate, V3{ 0.f, 0.f, -pullN * dt }, w.storage().position( plate ) );
				w.step( dt, earth, c );
			}
			return w.sixDof( jIdx ).broken;
		};
		for ( float hz : { 60.f, 120.f, 240.f } ) {
			require( !runBreakRate( hz, 300.f ), "Breakable joint broke below breakForceN" );
			require( runBreakRate( hz, 500.f ), "Breakable joint failed to break above breakForceN" );
		}

		// XPBD compliance = 1e-6 m/N under 1000 N + 19.6 N weight -> sag ~1.02 mm (0.102 cm), not 5x softer!
		ParallelPhysicsWorld cw;
		const uint32_t base = cw.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ),
										  V3{ 0.f, 0.f, 100.f }, identity, 1000.f, true );
		const uint32_t plate = cw.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 5.f } ),
										   V3{ 0.f, 0.f, 85.f }, identity, 500.f, false );
		SixDofJoint cj{};
		cj.bodyA = base;
		cj.bodyB = plate;
		cj.localAnchorACm = V3{ 0.f, 0.f, -10.f };
		cj.localAnchorBCm = V3{ 0.f, 0.f, +5.f };
		cj.erp = 0.2f;
		cj.compliance = 1e-6f;
		for ( int a = 0; a < 3; ++a )
			cj.linear[a].mode = cj.angular[a].mode = AxisMode::Locked;
		(void)cw.addSixDofJoint( cj );
		ParallelSolverConfig cc{};
		cc.enableSleeping = false;
		cc.linearDamping = cc.angularDamping = 0.f;
		for ( int t = 0; t < 180; ++t ) {
			cw.applyImpulse( plate, V3{ 0.f, 0.f, -1000.f * SimulationTick }, cw.storage().position( plate ) );
			cw.step( SimulationTick, earth, cc );
		}
		const float sagMm = ( 85.f - cw.storage().position( plate ).z ) * 10.f;
		near( sagMm, 1.0196f, 0.08f, "XPBD compliance static sag must equal compliance * F (no 1/erp softening)" );
	}

	std::printf( "Joints ok: Hinge PD motor, ConeTwist swing/twist clamp, Slider motor, Breakable 6-DOF\n" );
}

// ============================================================================
// 4. ParallelSolver + LargeIslandSplitter: 512-Body Stack Parity + Benchmark
// ============================================================================
// Combine disconnected towers, a non-vector tail and an optional large pile.
// A changed grant may change partitions, never the simulation or the contact order.
void testIntegrationWaves() {
	for ( bool mixed : { false, true } ) {
		const auto fill = [&]( ParallelPhysicsWorld& world ) {
			world.addBody( ConvexShape::makeBox( V3{ 2200.f, 2200.f, 25.f } ), V3{ 0, 0, -25 }, identity, 0.f,
						   true );
			auto box = ConvexShape::makeBox( V3{ 10, 10, 10 } );
			for ( int x = 0; x < 33; ++x )
				for ( int z = 0; z < ( mixed && x == 0 ? 64 : 8 ); ++z )
					world.addBody( box, V3{ 90.f * float( x - 16 ), 0, 9.9f + 19.99f * z }, identity, 650.f );
		};
		ParallelPhysicsWorld reference, scheduled;
		fill( reference );
		fill( scheduled );
		ParallelSolverConfig a{}, b{};
		a.enableParallel = false;
		b.profilePhases = true;
		for ( int tick = 0; tick < 18; ++tick ) {
			b.maxWorkerThreads = uint32_t( 1 + tick % 3 );
			reference.step( SimulationTick, earth, a );
			scheduled.step( SimulationTick, earth, b );
			auto s = scheduled.telemetry();
			require( s.workers.integrationWaves && s.workers.integrationWaves <= b.maxWorkerThreads &&
						 reference.telemetry().workers.integrationWaves == 1u,
					 "Missing or excessive integration grant" );
			if ( !tick )
				require( bool( s.largeIslandCount ) == mixed && s.islandCount > 1 &&
							 s.contactManifoldCount >= 256u,
						 "Intended mixed or disconnected fixture not exercised" );
			require( s.timingUs.solveUs >= 0 && s.timingUs.integrateUs >= 0,
					 "Invalid integration wave timing" );
			require( reference.digest() == scheduled.digest(), "Integration changed the body state" );
			const auto x = reference.contactEvents(), y = scheduled.contactEvents();
			require( !x.empty() && x.size() == y.size(), "Changed tower contacts" );
			for ( size_t i = 0; i < x.size(); ++i )
				require( x[i].bodyIdA == y[i].bodyIdA && x[i].bodyIdB == y[i].bodyIdB &&
							 simd_all( x[i].pointCm == y[i].pointCm ) &&
							 simd_all( x[i].normal == y[i].normal ) &&
							 x[i].normalImpulseNs == y[i].normalImpulseNs &&
							 x[i].penetrationCm == y[i].penetrationCm,
						 "Changed tower event" );
		}
	}
}

void testParallelSolver512BodyStackAndGyro() {
	auto build512Stack = []( ParallelPhysicsWorld& w ) {
		w.reserve( 520 );
		// Static ground floor top at z = 0.
		w.addBody( ConvexShape::makeBox( V3{ 2000.f, 2000.f, 25.f } ), V3{ 0.f, 0.f, -25.f }, identity, 1000.f,
				   true, false, 0.7f, 0.0f );
		// 8 x 8 x 8 = 512 stacked boxes (half-extent 10 cm, full height 20 cm), slightly touching laterally
		// to form ONE giant connected island forcing LargeIslandSplitter + 4-wide NEON ContactBatch4!
		const ConvexShape box = ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } );
		for ( int z = 0; z < 8; ++z ) {
			for ( int y = 0; y < 8; ++y ) {
				for ( int x = 0; x < 8; ++x ) {
					const V3 pos{ ( float( x ) - 3.5f ) * 19.98f, ( float( y ) - 3.5f ) * 19.98f,
								  10.f + float( z ) * 20.f };
					w.addBody( box, pos, identity, 600.f, false, false, 0.65f, 0.0f );
				}
			}
		}
	};

	ParallelPhysicsWorld serialWorld;
	ParallelPhysicsWorld parallelWorld;
	build512Stack( serialWorld );
	build512Stack( parallelWorld );

	ParallelSolverConfig serialCfg{};
	serialCfg.velocityIterations = 8;
	serialCfg.largeIslandBodyThreshold = 48;
	serialCfg.largeIslandConstraintThreshold = 64;
	serialCfg.enableParallel = false;

	ParallelSolverConfig parallelCfg = serialCfg;
	parallelCfg.enableParallel = true;

	// Vary the dispatch thresholds while preserving the installed numerical controls.
	const auto settings = []( const char* overrides ) {
		ConfigRegistry registry;
		registry.setEngineOverrideJson( "Physics/Rigid/ParallelSolver", overrides );
		return *requireConfigOrThrow(
			registry.loadEngine<ParallelSolverConfig>( "Physics/Rigid/ParallelSolver" ) );
	};
	{
		const auto inlineCfg = settings(
			R"({"parallel_collision_bodies":65536,"parallel_collision_pairs":65536,"parallel_union_contacts":65536,"parallel_cache_contacts":65536,"parallel_integration_bodies":65536,"max_worker_threads":1})" );
		const auto distributed = settings(
			R"({"parallel_collision_bodies":1,"parallel_collision_pairs":1,"parallel_union_contacts":1,"parallel_cache_contacts":1,"parallel_integration_bodies":1,"max_worker_threads":2})" );
		require( inlineCfg.parallelCollisionBodies == 65536 && distributed.parallelCollisionBodies == 1,
				 "Project collision thresholds were ignored" );
		ParallelPhysicsWorld first, second;
		build512Stack( first );
		build512Stack( second );
		for ( unsigned t = 0; t < 3; ++t ) {
			if ( t == 1 ) {
				for ( auto* w : { &first, &second } )
					w->addBody( ConvexShape::makeSphere( 10.f ), V3{ 170, 0, 10 }, identity, 600.f, false,
								true );
			}
			first.step( SimulationTick, earth, inlineCfg );
			second.step( SimulationTick, earth, distributed );
			const auto x = first.telemetry().workers;
			const auto y = second.telemetry().workers;
			const auto maxGrant = []( SolverWorkers g ) {
				return std::max( { g.collision, g.peakIsland, g.warmCache, g.morton, g.integrationWaves } );
			};
			require( maxGrant( x ) <= 1u && maxGrant( y ) <= 2u && x.morton == unsigned( t != 2u ) &&
						 bool( y.morton ) == ( t != 2u ),
					 "Tree build did not respect the solver's worker grant" );
			require( first.digest() == second.digest() &&
						 first.contactEvents().size() == second.contactEvents().size(),
					 "Scheduling settings affected the solver result" );
		}
	}

	constexpr int kSteps = 30;
	const auto s0 = std::chrono::steady_clock::now();
	for ( int t = 0; t < kSteps; ++t )
		serialWorld.step( SimulationTick, earth, serialCfg );
	const auto s1 = std::chrono::steady_clock::now();

	const auto p0 = std::chrono::steady_clock::now();
	for ( int t = 0; t < kSteps; ++t )
		parallelWorld.step( SimulationTick, earth, parallelCfg );
	const auto p1 = std::chrono::steady_clock::now();

	const auto pTel = parallelWorld.telemetry();
	require( pTel.largeIslandCount >= 1, "512-body stack must trigger LargeIslandSplitter" );
	require( pTel.neonBatchesSolved > 0, "LargeIslandSplitter must execute 4-wide NEON ContactBatch4" );
	require( !parallelWorld.contactEvents().empty(), "Solver must emit RigidContactEvents" );

	// Bitwise determinism parity check between serial and parallel LargeIslandSplitter!
	float maxPosDiff = 0.f;
	for ( size_t i = 0; i < serialWorld.storage().count; ++i ) {
		const V3 pa = serialWorld.storage().position( i );
		const V3 pb = parallelWorld.storage().position( i );
		maxPosDiff = std::max( maxPosDiff, simd_distance( pa, pb ) );
		// Verify no body tunneled through the floor!
		if ( !parallelWorld.storage().isStatic[i] )
			require( pb.z > 5.f && pb.z < 200.f, "512-body stack exploded or penetrated floor" );
	}
	require( serialWorld.digest() == parallelWorld.digest(),
			 "ParallelSolver serial vs parallel bitwise determinism parity failed!" );
	near( maxPosDiff, 0.f, 0.f, "Zero position delta between serial and parallel" );

	// A worker request is a ceiling. The pool may grant only the caller
	// when another job owns the team, including within this same process.
	for ( const bool singleIsland : { true, false } ) {
		ParallelPhysicsWorld reference, candidate;
		build512Stack( reference );
		build512Stack( candidate );
		auto expected = serialCfg;
		if ( !singleIsland ) {
			expected.largeIslandBodyThreshold = 20000;
			expected.largeIslandConstraintThreshold = 20000;
		}
		auto actual = expected;
		actual.enableParallel = true;
		auto& team = physicsSolverTeam();
		for ( unsigned step = 0; step < 5; ++step ) {
			reference.step( SimulationTick, earth, expected );
			actual.maxWorkerThreads = step == 0 ? 1u : ( step == 1 ? 0u : 256u );
			auto advance = [&] { candidate.step( SimulationTick, earth, actual ); };
			if ( step == 1 || step == 3 ) {
				team.run( 2u, [&]( uint32_t lane, uint32_t workers ) {
					if ( lane == ( step == 1 ? 0u : workers - 1u ) )
						advance();
				} );
			} else {
				advance();
			}
			const auto serialGrant = reference.telemetry().workers.morton;
			const auto actualGrant = candidate.telemetry().workers.morton;
			const uint32_t expectedGrant = step == 0 ? 1u : 0u;
			require( serialGrant == expectedGrant && actualGrant == expectedGrant,
					 "Morton rebuild ignored the serial limit or repeated on a refit" );
			require( reference.digest() == candidate.digest(), "Nested or capped rigid step changed state" );
			const auto a = reference.contactEvents(), b = candidate.contactEvents();
			require( a.size() == b.size() && !a.empty(), "Nested or capped rigid step changed contacts" );
			for ( size_t i = 0; i < a.size(); ++i ) {
				const auto& before = a[i];
				const auto& after = b[i];
				require( before.bodyIdA == after.bodyIdA && before.bodyIdB == after.bodyIdB &&
							 simd_all( before.pointCm == after.pointCm ) &&
							 simd_all( before.normal == after.normal ) &&
							 before.normalImpulseNs == after.normalImpulseNs &&
							 before.penetrationCm == after.penetrationCm,
						 "Nested or capped rigid step changed contact details" );
			}
		}
	}

	// Verify exact Simo-Wong / Cayley-Midpoint gyroscopic integrator conserves BOTH rotational
	// kinetic energy 0.5 * w . (I w) AND world angular momentum vector L over 10 s of Dzhanibekov tumble!
	{
		ParallelPhysicsWorld gw;
		const uint32_t plate = gw.addBody( ConvexShape::makeBox( V3{ 2.f, 15.f, 30.f } ), V3{ 0.f, 0.f, 500.f },
										   axisAngle( 0.4f, V3{ 1.f, 2.f, 3.f } ), 800.f, false );
		gw.storage().setAngularVelocity( plate, V3{ 0.5f, 12.f, 0.5f } ); // intermediate axis (Dzhanibekov)!
		auto worldL = [&]() {
			const V4 q = gw.storage().rot[plate];
			const V3 wLoc = gjk_math::quatRotateInv( q, gw.storage().angularVelocity( plate ) );
			return gjk_math::quatRotate( q, simd_mul( gw.storage().localInertia[plate], wLoc ) );
		};
		auto rotEnergy = [&]() {
			const V4 q = gw.storage().rot[plate];
			const V3 wLoc = gjk_math::quatRotateInv( q, gw.storage().angularVelocity( plate ) );
			return 0.5f * simd_dot( wLoc, simd_mul( gw.storage().localInertia[plate], wLoc ) );
		};
		const V3 l0Vec = worldL();
		const float l0 = simd_length( l0Vec );
		const float e0 = rotEnergy();
		ParallelSolverConfig gCfg{};
		gCfg.linearDamping = 0.f;
		gCfg.angularDamping = 0.f;
		gCfg.enableSleeping = false;
		gCfg.enableGyroscopic = true;
		float maxLVecRelErr = 0.f;
		float maxEnergyRelErr = 0.f;
		for ( int t = 0; t < 1200; ++t ) {
			gw.step( SimulationTick, V3{}, gCfg );
			const V3 lt = worldL();
			const float et = rotEnergy();
			require( std::isfinite( et ) && std::isfinite( simd_length( lt ) ),
					 "Gyroscopic integration produced non-finite state" );
			maxLVecRelErr = std::max( maxLVecRelErr, simd_length( lt - l0Vec ) / std::max( 1e-5f, l0 ) );
			maxEnergyRelErr = std::max( maxEnergyRelErr, std::abs( et - e0 ) / std::max( 1e-5f, e0 ) );
		}
		require( maxLVecRelErr < 1e-3f,
				 "Gyroscopic torque-free rotation failed world angular momentum vector conservation" );
		require( maxEnergyRelErr < 1e-3f,
				 "Gyroscopic torque-free rotation failed rotational kinetic energy conservation" );
	}

	// Verify per-island sleeping & wake, 6-box stack stability at 60/120 Hz (#29),
	// and hard-pressed / fast-landing plate support stability (#32)!
	{
		ParallelPhysicsWorld sw;
		sw.addBody( ConvexShape::makeBox( V3{ 500.f, 500.f, 20.f } ), V3{ 0.f, 0.f, -20.f }, identity, 1000.f,
					true );
		const uint32_t b1 = sw.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ), V3{ 0.f, 0.f, 10.f } );
		const uint32_t b2 = sw.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ), V3{ 0.f, 0.f, 30.f } );
		ParallelSolverConfig sCfg{};
		sCfg.sleepTicksRequired = 25;
		for ( int t = 0; t < 120; ++t )
			sw.step( SimulationTick, earth, sCfg );
		require( sw.storage().asleep[b1] && sw.storage().asleep[b2], "Quiet stack failed to sleep" );
		sw.applyImpulse( b2, V3{ 25.f, 0.f, 0.f }, sw.storage().position( b2 ) );
		sw.step( SimulationTick, earth, sCfg );
		require( !sw.storage().asleep[b1] && !sw.storage().asleep[b2],
				 "Impulse failed to wake sleeping island" );

		// 6-box column stability & sleeping at both 120 Hz and 60 Hz (#29).
		for ( float hz : { 120.f, 60.f } ) {
			ParallelPhysicsWorld col;
			col.addBody( ConvexShape::makeBox( V3{ 500.f, 500.f, 25.f } ), V3{ 0.f, 0.f, -25.f }, identity,
						 1000.f, true, false, 0.65f, 0.f );
			uint32_t topBox = 0;
			for ( int k = 0; k < 6; ++k ) {
				topBox = col.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ),
									  V3{ 0.f, 0.f, 10.f + 20.f * float( k ) }, identity, 600.f, false, false,
									  0.65f, 0.f );
			}
			ParallelSolverConfig colCfg{};
			const float dt = 1.f / hz;
			const int ticks = int( hz * 2.5f );
			for ( int t = 0; t < ticks; ++t )
				col.step( dt, earth, colCfg );
			const V3 topPos = col.storage().position( topBox );
			require( topPos.z > 108.f && topPos.z < 112.f, "6-box column toppled or sank" );
			require( col.storage().asleep[topBox] != 0u, "6-box column failed to settle to sleep" );
		}

		// Hard-pressed 2 kg plate on static ledge + 6 m/s landing (#32).
		{
			ParallelPhysicsWorld pw;
			pw.addBody( ConvexShape::makeBox( V3{ 30.f, 30.f, 5.f } ), V3{ 0.f, 0.f, 74.f }, identity, 1000.f,
						true );
			const uint32_t pl = pw.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 5.f } ),
											V3{ 0.f, 0.f, 85.f }, identity, 1000.f, false );
			pw.setBodyDynamic( pl, V3{ 0.f, 0.f, -6.f }, V3{}, 2.f );
			ParallelSolverConfig pCfg{};
			pCfg.enableSleeping = false;
			pCfg.linearDamping = pCfg.angularDamping = 0.f;
			// Landing at 6 m/s from 1 cm above ledge must not tunnel 4 cm on impact step.
			pw.step( SimulationTick, earth, pCfg );
			require( pw.storage().position( pl ).z >= 83.8f, "Fast-landing plate penetrated ledge" );
			// Pressed by 2500 N at 120 Hz must rest cleanly on the ledge surface (z ~ 84.0 cm).
			for ( int t = 0; t < 60; ++t ) {
				pw.applyImpulse( pl, V3{ 0.f, 0.f, -2500.f * SimulationTick }, pw.storage().position( pl ) );
				pw.step( SimulationTick, earth, pCfg );
			}
			const float zPressed = pw.storage().position( pl ).z;
			require( zPressed >= 83.8f && zPressed <= 84.2f, "Hard-pressed plate sank into ledge" );
		}
	}

	const double serialMs = std::chrono::duration<double, std::milli>( s1 - s0 ).count() / kSteps;
	const double parallelMs = std::chrono::duration<double, std::milli>( p1 - p0 ).count() / kSteps;
	std::printf( "ParallelSolver 512-stack ok: BITWISE PARITY (digest=0x%llx, maxDiff=%.1g), "
				 "serial=%.2f ms/step parallel=%.2f ms/step (%.2fx), largeIslands=%u neonBatches=%u\n",
				 (unsigned long long)parallelWorld.digest(), maxPosDiff, serialMs, parallelMs,
				 serialMs / std::max( 0.01, parallelMs ), pTel.largeIslandCount, pTel.neonBatchesSolved );
}

// ============================================================================
// 5. ArticulatedRagdoll: ECS Messages, Velocity-Inherited Detachment, Tumble,
//    Additive Hit Recoil, Powered Ragdoll -> Prone/Supine -> Get-Up Blend
// ============================================================================
void testArticulatedRagdollAndDetachment() {
	static_assert( HasTrait<ArticulatedBodyComponent, ArticulatedTrait> );
	static_assert( HasTrait<ArticulatedBodyComponent, RagdollTrait> );
	static_assert( HasTrait<DetachablePartComponent, DetachableTrait> );

	ParallelPhysicsWorld world;
	// Sloped 18-degree terrain ramp (descending along +X so detached armor tumbles visibly down!).
	const float rampAngle = 18.f * std::numbers::pi_v<float> / 180.f;
	const V4 rampRot = axisAngle( rampAngle, V3{ 0.f, 1.f, 0.f } );
	world.addBody( ConvexShape::makeBox( V3{ 800.f, 400.f, 20.f } ), V3{ 200.f, 0.f, -20.f }, rampRot, 1000.f,
				   true, false, 0.45f, 0.15f );

	Registry reg;
	reg.registerComponent<ArticulatedBodyComponent>( 10 );
	reg.registerComponent<DetachablePartComponent>( 20 );

	Entity actor = reg.create();

	// 5-bone rig: 0=pelvis, 1=torso, 2=head, 3=armL, 4=detachable pauldron on torso!
	std::vector<BoneDef> defs( 5 );
	defs[0] = { 0,	   -1, ConvexShape::makeBox( V3{ 12.f, 16.f, 10.f } ), 18.f, 0.7f, 0.05f, {}, {}, false,
				false, 0.f };
	defs[1] = { 1,	   0,  ConvexShape::makeBox( V3{ 13.f, 18.f, 20.f } ), 24.f, 0.7f, 0.05f, {}, {}, false,
				false, 0.f };
	defs[1].joint = { RagdollJointType::ConeTwist, V3{ 0, 0, 17.5f }, V3{ 0, 0, -17.5f } };
	defs[2] = { 2, 1, ConvexShape::makeSphere( 10.f ), 5.f, 0.6f, 0.05f, {}, {}, false, false, 0.f };
	defs[2].joint = { RagdollJointType::ConeTwist, V3{ 0, 0, 22.f }, V3{ 0, 0, -12.f } };
	defs[3] = {
		3,	   1,  ConvexShape::makeCapsule( 5.f, 15.f, V3{ 0, 0, 1 } ), 4.f, 0.6f, 0.05f, {}, {}, false,
		false, 0.f };
	defs[3].joint = { RagdollJointType::Hinge, V3{ 0, 20.f, 13.f }, V3{ 0, -4.f, 15.f } };
	defs[4] = { 4,	  1,	ConvexShape::makeBox( V3{ 10.f, 8.f, 8.f } ), 3.f, 0.5f, 0.25f, {}, {}, true,
				true, 100.f };
	defs[4].joint = { RagdollJointType::ConeTwist, V3{ 0, 22.f, 15.f }, V3{ 0, -8.f, 0.f } };

	const std::vector<Transform> standLocal = {
		{ V3{ 0.f, 0.f, 95.f }, identity },	  { V3{ 0.f, 0.f, 130.f }, identity },
		{ V3{ 0.f, 0.f, 164.f }, identity },  { V3{ 0.f, 24.f, 128.f }, identity },
		{ V3{ 0.f, 30.f, 145.f }, identity }, // 30 cm off torso centerline along +Y!
	};

	ArticulatedRigSystem rigSys;
	const uint32_t rigId = rigSys.createRig( world, actor, defs, standLocal );
	require( reg.attach( actor, ArticulatedBodyComponent{ rigId } ), "Attach ArticulatedBodyComponent" );
	require( reg.attach( actor, DetachablePartComponent{ rigId, 0, 1.f } ), "Attach DetachablePartComponent" );
	require( reg.hasTrait<ArticulatedTrait>( actor ) && reg.hasTrait<DetachableTrait>( actor ),
			 "ECS trait mask missing" );

	// Sync kinematic animation with root velocity (3, 0, 0) m/s & yaw spin (0, 0, 4) rad/s!
	const V3 rootPos{ 0.f, 0.f, 95.f };
	const V3 rootVel{ 3.f, 0.f, 0.f };
	const V3 rootAng{ 0.f, 0.f, 4.f };
	auto* rig = rigSys.findRig( rigId );
	rig->syncKinematicFromAnimation( world, rootPos, identity, rootVel, rootAng, standLocal, 0.f );

	const ArticulatedServices svc{ &world, &reg, &rigSys };
	const Context<ArticulatedServices> ctx{ reg, svc };

	// 5A. Non-lethal damage -> additive hit recoil (no detachment yet!).
	const auto dmg1 =
		actor.dispatch( PartDamageMsg{ 0, 40.f, standLocal[4].posCm, V3{ 15.f, 0.f, 0.f } } ).run( ctx );
	require( dmg1 && dmg1.value().handlersVisited == 2 && !dmg1.value().detachedNow,
			 "Non-lethal PartDamageMsg dispatch failed" );
	near( dmg1.value().remainingHealth, 60.f, 1e-4f, "Part health reduction" );
	rig->stepAdditiveRecoil( SimulationTick );
	std::vector<Transform> recoiled( 5 );
	rig->evaluatePoseWithAdditiveRecoil( standLocal, recoiled );
	require( simd_distance( recoiled[4].posCm, standLocal[4].posCm ) > 0.05f,
			 "Additive hit reaction produced zero recoil offset" );

	// 5B. Lethal damage -> atomic kinematic-to-dynamic detachment inheriting EXACT v + omega x r!
	const auto dmg2 = actor.dispatch( PartDamageMsg{ 0, 80.f, standLocal[4].posCm, V3{} } ).run( ctx );
	require( dmg2 && dmg2.value().detachedNow && dmg2.value().spawnedEntity,
			 "Lethal PartDamageMsg failed to detach & spawn entity" );
	require( reg.has<CollectiblePartComponent>( dmg2.value().spawnedEntity ),
			 "Detached entity missing CollectiblePartComponent" );
	require( rigSys.detachedEventsThisStep().size() == 1, "MemberDetachedEvent not emitted" );

	const auto& detEvent = rigSys.detachedEventsThisStep()[0];
	// Torso is at (0,0,130), pauldron at (0,30,145) -> rBoneM = (0, 0.30, 0.15).
	// omega x r = (0,0,4) x (0, 0.30, 0.15) = (-1.2, 0, 0) m/s!
	// Expected v_part = (3, 0, 0) + (-1.2, 0, 0) = (1.8, 0, 0) m/s!
	nearV3( detEvent.inheritedVelMps, V3{ 1.8f, 0.f, 0.f }, 1e-4f, "Exact v_root + omega x r inheritance" );
	nearV3( detEvent.inheritedAngVelRadS, V3{ 0.f, 0.f, 4.f }, 1e-4f, "Exact omega inheritance" );

	// Step world so detached pauldron falls onto 18-degree sloped terrain and tumbles!
	const V3 startPauldronPos = world.storage().position( detEvent.dynamicBodySlot );
	const V4 startPauldronRot = world.storage().rot[detEvent.dynamicBodySlot];
	for ( int t = 0; t < 180; ++t ) {
		world.step( SimulationTick, earth );
		rigSys.stepAll( world, SimulationTick );
	}
	const V3 endPauldronPos = world.storage().position( detEvent.dynamicBodySlot );
	const V4 endPauldronRot = world.storage().rot[detEvent.dynamicBodySlot];
	require( endPauldronPos.x > startPauldronPos.x + 80.f && endPauldronPos.z < startPauldronPos.z - 60.f,
			 "Detached pauldron failed to fall & tumble down sloped terrain" );
	require( gjk_math::quatDeltaAngle( startPauldronRot, endPauldronRot ) > 0.3f,
			 "Detached pauldron failed to rotate while tumbling" );

	// 5C. Powered Ragdoll Knockdown -> Decay -> Settle -> Prone & Supine Classification -> Get-Up Blend!
	ParallelPhysicsWorld ragWorld;
	ragWorld.addBody( ConvexShape::makeBox( V3{ 1000.f, 1000.f, 20.f } ), V3{ 0.f, 0.f, -20.f }, identity,
					  1000.f, true, false, 0.85f, 0.0f );
	ArticulatedRigSystem ragSys;
	Entity eProne = reg.create();
	Entity eSupine = reg.create();

	const uint32_t proneId = ragSys.createRig( ragWorld, eProne, defs, standLocal );
	// Place second ragdoll 300 cm away along +Y to test Supine (backward knockdown) simultaneously!
	std::vector<Transform> supineInit = standLocal;
	for ( auto& xf : supineInit )
		xf.posCm.y += 300.f;
	const uint32_t supineId = ragSys.createRig( ragWorld, eSupine, defs, supineInit );

	reg.attach( eProne, ArticulatedBodyComponent{ proneId } );
	reg.attach( eSupine, ArticulatedBodyComponent{ supineId } );
	const ArticulatedServices ragSvc{ &ragWorld, &reg, &ragSys };
	const Context<ArticulatedServices> ragCtx{ reg, ragSvc };

	// Tilt prone forward slightly and drive forward knockdown impulse (chest forward -> points down = Prone!).
	auto* rProne = ragSys.findRig( proneId );
	auto* rSupine = ragSys.findRig( supineId );
	rProne->settleDurationRequiredS = 0.15f;
	rSupine->settleDurationRequiredS = 0.15f;
	rProne->settleLinThresholdMps = 0.35f;
	rProne->settleAngThresholdRadS = 0.6f;
	rSupine->settleLinThresholdMps = 0.35f;
	rSupine->settleAngThresholdRadS = 0.6f;

	// Rigidly tilt full skeleton around pelvis (+77 deg forward for Prone, -77 deg backward for Supine)
	// with zero initial joint separation so both fall naturally and settle cleanly onto their landing face!
	auto makeTiltedPose = []( const std::vector<Transform>& base, V4 qTilt, float dropZ ) {
		std::vector<Transform> out = base;
		const V3 pivot = base[0].posCm;
		const V3 newPivot{ pivot.x, pivot.y, pivot.z - dropZ };
		for ( auto& xf : out ) {
			xf.posCm = newPivot + gjk_math::quatRotate( qTilt, xf.posCm - pivot );
			xf.rot = gjk_math::quatNormalize( gjk_math::quatMul( qTilt, xf.rot ) );
		}
		return out;
	};
	const V4 qFwdTilt = axisAngle( +1.35f, V3{ 0.f, 1.f, 0.f } );
	const V4 qBackTilt = axisAngle( -1.35f, V3{ 0.f, 1.f, 0.f } );
	const std::vector<Transform> proneTilt = makeTiltedPose( standLocal, qFwdTilt, 55.f );
	const std::vector<Transform> supineTilt = makeTiltedPose( supineInit, qBackTilt, 55.f );
	rProne->syncKinematicFromAnimation( ragWorld, proneTilt[0].posCm, qFwdTilt, V3{}, V3{}, proneTilt, 0.f );
	rSupine->syncKinematicFromAnimation( ragWorld, supineTilt[0].posCm, qBackTilt, V3{}, V3{}, supineTilt,
										 0.f );

	const auto kd1 = eProne.dispatch( KnockdownMsg{ 1, V3{ 40.f, 0.f, -20.f }, 1.f, 3.5f } ).run( ragCtx );
	const auto kd2 = eSupine.dispatch( KnockdownMsg{ 1, V3{ -40.f, 0.f, -20.f }, 1.f, 3.5f } ).run( ragCtx );
	require( kd1 && kd1.value().enteredRagdoll && kd2 && kd2.value().enteredRagdoll,
			 "KnockdownMsg failed to enter powered ragdoll" );

	ParallelSolverConfig ragCfg{};
	ragCfg.linearDamping = 0.8f;
	ragCfg.angularDamping = 1.2f;
	ragCfg.enableSleeping = false;
	for ( int t = 0; t < 300; ++t ) {
		ragWorld.step( SimulationTick, earth, ragCfg );
		ragSys.stepAll( ragWorld, SimulationTick );
	}
	require( rProne->motorStrength < 0.05f, "Powered ragdoll motor strength failed to decay" );
	require( rProne->state == RagdollState::Settled && rSupine->state == RagdollState::Settled,
			 "Powered ragdolls failed to settle" );
	require( rProne->classification.posture == RestingPosture::Prone, "Prone posture misclassified" );
	require( rSupine->classification.posture == RestingPosture::Supine, "Supine posture misclassified" );

	// Dispatch RecoverStandMsg and verify smooth directional get-up pose synthesis!
	const auto rec = eProne.dispatch( RecoverStandMsg{ 0.4f } ).run( ragCtx );
	require( rec && rec.value().startedRecovery && rec.value().posture == RestingPosture::Prone,
			 "RecoverStandMsg failed" );
	std::vector<Transform> midPose( 5 );
	std::vector<Transform> endPose( 5 );
	for ( int t = 0; t < 24; ++t )
		ragSys.stepAll( ragWorld, SimulationTick );
	const float midAlpha = rProne->sampleRecoveryPose( standLocal, 0.f, midPose );
	require( midAlpha > 0.3f && midAlpha < 0.7f, "Mid-recovery blend alpha out of range" );
	for ( int t = 0; t < 30; ++t )
		ragSys.stepAll( ragWorld, SimulationTick );
	const float endAlpha = rProne->sampleRecoveryPose( standLocal, 0.f, endPose );
	near( endAlpha, 1.f, 1e-4f, "Recovery blend did not reach 1.0" );
	require( rProne->state == RagdollState::Kinematic, "Ragdoll did not return to Kinematic after recovery" );
	near( endPose[0].posCm.z, 95.f, 0.5f, "Recovered pelvis height mismatch" );

	std::printf( "ArticulatedRagdoll ok: ECS dispatch, exact v+wxR detachment, slope tumble, "
				 "Prone/Supine classification & directional get-up blend\n" );
}

// ============================================================================
// 6. TerrainIK: Bipedal (25 deg slope + curb) + Quadruped 3-Bone FABRIK + Aim
// ============================================================================
void testTerrainIkAndAimTorsion() {
	// Build TerrainProbeScene (QBVH4-backed) with a 25-degree upward ramp along +X AND an 18 cm curb!
	const float slopeDeg = 25.f;
	const float slopeRad = slopeDeg * std::numbers::pi_v<float> / 180.f;
	// Rotating box around +Y by -slopeRad raises +X end upward (surface normal tilts toward -X)!
	const V4 slopeRot = axisAngle( -slopeRad, V3{ 0.f, 1.f, 0.f } );
	const V3 expectedSlopeNormal{ -std::sin( slopeRad ), 0.f, std::cos( slopeRad ) };

	std::vector<TerrainCollider> terrain;
	// Wide flat base floor at z = 0 covering x in [-400, 400], y in [-300, 350].
	terrain.push_back( { 1,
						 ConvexShape::makeBox( V3{ 400.f, 325.f, 10.f } ),
						 { V3{ 0.f, 25.f, -10.f }, identity },
						 sceneryGroup,
						 Material::Limestone } );
	// Lane 1 (y in [-100, +100]): 25-degree ramp passing cleanly through (0, 0, 0) rising along +X.
	const float rampLenHalf = 200.f;
	const float rampThickHalf = 10.f;
	const V3 rampCenter = V3{ rampLenHalf * std::cos( slopeRad ), 0.f, rampLenHalf * std::sin( slopeRad ) } -
						  rampThickHalf * expectedSlopeNormal;
	terrain.push_back( { 2,
						 ConvexShape::makeBox( V3{ rampLenHalf, 100.f, rampThickHalf } ),
						 { rampCenter, slopeRot },
						 sceneryGroup,
						 Material::Limestone } );
	// Lane 2 (y in [120, 320]): 18 cm elevated flat curb covering x in [40, 260], top z = 18 cm.
	terrain.push_back( { 3,
						 ConvexShape::makeBox( V3{ 110.f, 100.f, 9.f } ),
						 { V3{ 150.f, 220.f, 9.f }, identity },
						 sceneryGroup,
						 Material::Limestone } );

	TerrainProbeScene scene;
	scene.buildStatic( terrain );

	// 6A. Bipedal 2-limb IK on 25-degree slope + lookahead!
	{
		TerrainIkSolver solver;
		LimbConfig biped[2]{};
		biped[0] = { LimbTopology::TwoBoneBiped,
					 V3{ 0.f, +11.f, 0.f },
					 44.f,
					 42.f,
					 0.f,
					 6.f,
					 22.f,
					 6.f,
					 16.f,
					 4.f,
					 0.985f,
					 0.65f,
					 0.45f,
					 V3{ 1.f, 0.f, 0.f },
					 true,
					 true };
		biped[1] = biped[0];
		biped[1].hipLocalOffsetCm = V3{ 0.f, -11.f, 0.f };
		biped[1].isLeftLimb = false;

		const float footX = 100.f;
		const float slopeZ = footX * std::tan( slopeRad );
		LimbInput in[2]{};
		in[0] = { V3{ footX + 12.f, +11.f, slopeZ + 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.25f, -0.8f, false };
		in[1] = { V3{ footX - 12.f, -11.f, slopeZ + 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.65f, 0.f, false };

		const V3 pelvisPos{ footX, 0.f, slopeZ + 86.f };
		const TerrainIkOutput out =
			solver.solve( scene, pelvisPos, identity, V3{ 1.2f, 0.f, 0.f }, biped, in, SimulationTick );

		require( out.limbs[0].grounded && out.limbs[1].grounded,
				 "Biped limbs failed to ground on 25 deg slope" );
		require( solver.footstepEvents().size() == 2, "FootstepContactEvent failed to fire on touchdown" );

		for ( int k = 0; k < 2; ++k ) {
			const auto& ls = out.limbs[k];
			near( ls.footPenetrationCm, 0.f, 1e-4f, "Biped foot penetrated 25 deg slope!" );
			near( ls.anklePitchRad, slopeRad, 0.025f,
				  "Biped ankle pitch failed to align with 25 deg slope normal" );
			// Verify exact analytical 2-bone lengths & soft knee-extension reserve!
			near( simd_distance( ls.hipWorldCm, ls.kneeWorldCm ), biped[k].upperLenCm, 0.05f,
				  "Upper leg length" );
			near( simd_distance( ls.kneeWorldCm, ls.ankleWorldCm ), biped[k].middleLenCm, 0.05f,
				  "Lower leg length" );
			require( ls.reachRatio <= 0.99f, "Knee hyperextension reserve violated" );
			// Verify zero clipping of heel & toe below slope plane!
			const float dHeel = simd_dot( ls.heelWorldCm - ls.terrain.pointCm, ls.terrain.normal );
			const float dToe = simd_dot( ls.toeWorldCm - ls.terrain.pointCm, ls.terrain.normal );
			require( dHeel >= -1e-3f && dToe >= -1e-3f, "Heel or toe clipped below 25 deg slope" );
		}
		// Trailing foot at gaitPhase 0.65 must articulate ballet toe-break & ankle-pointe!
		require( out.limbs[1].toeBreakAngleRad > 0.1f && out.limbs[1].anklePointeRad > 0.1f,
				 "Ballet toe-break / ankle-pointe articulation did not engage during toe-off" );
	}

	// 6B. Quadruped 4-limb 3-bone FABRIK across 18 cm curb step!
	{
		TerrainIkSolver solver;
		LimbConfig quad[4]{};
		const V3 offsets[4] = {
			V3{ +40.f, +16.f, 0.f }, // front-left (on 18 cm curb!)
			V3{ +40.f, -16.f, 0.f }, // front-right (on 18 cm curb!)
			V3{ -40.f, +16.f, 0.f }, // rear-left (on flat ground z = 0!)
			V3{ -40.f, -16.f, 0.f }, // rear-right (on flat ground z = 0!)
		};
		for ( int i = 0; i < 4; ++i ) {
			quad[i] = { LimbTopology::ThreeBoneQuadruped,
						offsets[i],
						30.f,
						28.f,
						18.f,
						4.f,
						12.f,
						4.f,
						8.f,
						3.f,
						0.98f,
						0.65f,
						0.45f,
						V3{ 1.f, 0.f, 0.f },
						i < 2,
						( i % 2 ) == 0 };
		}
		// Straddle curb edge at x = 40 (front paws at x = 70 on 18 cm curb, rear paws at x = -10 on z = 0
		// floor!).
		const V3 bodyPos{ 30.f, 220.f, 70.f };
		LimbInput in[4]{};
		for ( int i = 0; i < 4; ++i ) {
			const float px = bodyPos.x + offsets[i].x;
			const float py = bodyPos.y + offsets[i].y;
			in[i] = { V3{ px, py, 4.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.3f, 0.f, false };
		}
		// Run several ticks for smooth hip pitch adaptation.
		TerrainIkOutput out{};
		for ( int t = 0; t < 30; ++t )
			out = solver.solve( scene, bodyPos, identity, V3{ 0.5f, 0.f, 0.f }, quad, in, SimulationTick );

		for ( int i = 0; i < 4; ++i ) {
			const auto& ls = out.limbs[i];
			require( ls.grounded, "Quadruped paw failed to ground" );
			near( ls.footPenetrationCm, 0.f, 1e-4f, "Quadruped paw penetrated curb/floor" );
			// Verify 3-bone FABRIK segment lengths!
			near( simd_distance( ls.hipWorldCm, ls.kneeWorldCm ), quad[i].upperLenCm, 0.1f,
				  "FABRIK femur length" );
			near( simd_distance( ls.kneeWorldCm, ls.hockWorldCm ), quad[i].middleLenCm, 0.1f,
				  "FABRIK tibia length" );
			near( simd_distance( ls.hockWorldCm, ls.ankleWorldCm ), quad[i].lowerLenCm, 0.1f,
				  "FABRIK metatarsus length" );
		}
		// Front paws on 18 cm curb should sit ~18 cm higher than rear paws on z = 0 floor!
		near( out.limbs[0].soleContactCm.z - out.limbs[2].soleContactCm.z, 18.f, 0.5f,
			  "Quadruped front paws did not step cleanly onto 18 cm curb" );
		require( out.pelvisPitchRad < -0.05f, "Quadruped hip pitch did not adapt upward toward elevated curb" );
	}

	// 6C. Reusable Aim-IK / Multi-Segment Spine & Turret Torsion solver!
	{
		std::array<AimSegment, 4> spine{};
		spine[0] = { V3{ 0, 0, 105 }, identity, 0.20f, 0.25f, 0.15f }; // lower spine
		spine[1] = { V3{ 0, 0, 125 }, identity, 0.25f, 0.30f, 0.20f }; // upper spine
		spine[2] = { V3{ 0, 0, 145 }, identity, 0.25f, 0.40f, 0.25f }; // neck
		spine[3] = { V3{ 0, 0, 160 }, identity, 0.30f, 0.60f, 0.40f }; // head

		// Target 65 degrees left (+Y), 20 degrees up (+Z).
		const V3 target{ 100.f, 214.f, 245.f };
		const auto aim = solveAimTorsion( spine, target, V3{ 1, 0, 0 }, V3{ 0, 0, 1 }, 1.f );
		const V3 wantDir = gjk_math::safeNormalize( target - spine[3].posCm );
		const float align = simd_dot( aim.finalAimDirWorld, wantDir );
		require( align > 0.995f, "Aim-IK multi-segment torsion failed to converge on target" );
		for ( const auto& seg : spine ) {
			require( std::abs( seg.solvedYawRad ) <= seg.maxYawRad + 1e-5f, "Aim segment exceeded yaw limit" );
			require( std::abs( seg.solvedPitchRad ) <= seg.maxPitchRad + 1e-5f,
					 "Aim segment exceeded pitch limit" );
		}
	}

	std::printf(
		"TerrainIK ok: Biped 25 deg slope (0 clip, exact normal), Quadruped 3-bone FABRIK curb, Aim-IK\n" );
}

// ============================================================================
// 7. Verify In-Place RigidWorld O(1) Hash Map, Cached BVH, & Indexed Cover
// ============================================================================
void testLegacyOptimizationsParity() {
	// 7A. O(1) State::index hash map churn & copy integrity.
	orra::physics::RigidWorld w;
	for ( uint64_t id = 1; id <= 200; ++id ) {
		Body b{};
		b.id = id * 13 + 7;
		b.positionCm = V3{ float( id ) * 30.f, 0.f, 20.f };
		b.shape.halfCm = V3{ 5.f, 5.f, 5.f };
		w.add( b );
	}
	for ( uint64_t id = 1; id <= 200; id += 2 )
		require( w.remove( id * 13 + 7 ), "RigidWorld remove failed" );
	orra::physics::RigidWorld copy = w;
	for ( uint64_t id = 1; id <= 200; ++id ) {
		const bool present = ( id % 2 ) == 0;
		require( ( copy.find( id * 13 + 7 ) != nullptr ) == present,
				 "O(1) State::index mismatch after churn/copy" );
	}

	// 7B. Cached static scenery BVH + cached Axes/InvInertia deterministic replay!
	std::vector<Collider> scene;
	scene.reserve( 512 );
	Collider floor{};
	floor.id = 1;
	floor.shape.halfCm = V3{ 1000.f, 1000.f, 5.f };
	floor.positionCm = V3{ 0.f, 0.f, -5.f };
	scene.push_back( floor );
	for ( uint32_t i = 0; i < 511; ++i ) {
		Collider wall{};
		wall.id = 1000 + i;
		wall.shape.halfCm = V3{ 10.f, 10.f, 40.f };
		wall.positionCm = V3{ 200.f + float( i % 32 ) * 40.f, float( i / 32 ) * 40.f - 300.f, 40.f };
		scene.push_back( wall );
	}

	orra::physics::RigidWorld rw1, rw2;
	Body box{};
	box.id = 50000;
	box.positionCm = V3{ 0.f, 0.f, 30.f };
	box.shape.halfCm = V3{ 8.f, 8.f, 8.f };
	rw1.add( box );
	rw2.add( box );
	for ( int t = 0; t < 40; ++t ) {
		rw1.step( scene, earth );
		rw2.step( scene, earth );
	}
	require( rw1.digest() == rw2.digest(), "Cached scenery RigidWorld replay diverged" );

	// 7C. Combat::Cover indexed RigidIndex fast path matches brute-force scan across 512 colliders!
	orra::physics::RigidIndex idx;
	idx.build( scene );
	orra::combat::Cover brute{};
	brute.surfaces = scene;
	orra::combat::Cover indexed{};
	indexed.surfaces = scene;
	indexed.surfaceIndex = &idx;

	for ( int q = 0; q < 64; ++q ) {
		const V3 from{ 0.f, -320.f + float( q ) * 10.f, 30.f };
		const V3 to{ 1600.f, -300.f + float( q ) * 11.f, 30.f };
		const float fBrute = brute.first( from, to, 2.f );
		const float fIndexed = indexed.first( from, to, 2.f );
		const float fOverload = brute.first( from, to, 2.f, idx );
		near( fIndexed, fBrute, 1e-6f, "Indexed Cover::first diverged from brute-force" );
		near( fOverload, fBrute, 1e-6f, "Overload Cover::first diverged from brute-force" );
	}

	std::printf( "Legacy RigidWorld + Combat::Cover optimizations ok\n" );
}

} // namespace

int main() {
	try {
		testRebuiltParentLinks();
		testQBVH4Profile();
		testGeneratedLayers();
		testPackedContacts();
		testDensePublication();
		testQBVH4Broadphase();
		testGjkEpaAndCcd();
		testArticulatedJoints();
		testIntegrationWaves();
		testParallelSolver512BodyStackAndGyro();
		testArticulatedRagdollAndDetachment();
		testTerrainIkAndAimTorsion();
		testLegacyOptimizationsParity();
		std::printf( "ALL JoltPhysicsUpgradeTest suites PASSED!\n" );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "JoltPhysicsUpgradeTest FAILED: %s\n", e.what() );
		return 1;
	}
}
