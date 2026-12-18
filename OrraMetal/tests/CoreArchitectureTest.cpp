#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace fx = engine::fx;
namespace jobs = engine::jobs;
using namespace engine::ecs;
using namespace engine::core;

namespace {

struct DamageableTrait {};
struct ThermalTrait {};

enum class MsgErr : uint8_t { Immune };
struct HitServices {
	float scale;
};
struct HitReply {
	float damage;
	int handlersVisited;
};
struct OpenHitMsg {
	using Reply = HitReply;
	using Error = MsgErr;
	using Services = HitServices;
	float baseDamage;
	Reply initial() const { return { baseDamage, 0 }; }
};

struct ArmorComp {
	using Traits = TraitsList<DamageableTrait>;
	using Handles = Messages<OpenHitMsg>;
	float reduction;
	auto receive( const OpenHitMsg&, const HitReply& prior ) const {
		return fx::defer<HitReply, MsgErr, HitServices>( [prior, r = reduction]( const HitServices& svc ) {
			if ( r >= 1.f )
				return fx::Result<HitReply, MsgErr>::failure( MsgErr::Immune );
			return fx::Result<HitReply, MsgErr>::success(
				{ prior.damage * ( 1.f - r ) * svc.scale, prior.handlersVisited + 1 } );
		} );
	}
};

struct VulnerabilityComp {
	using Traits = TraitsList<DamageableTrait, ThermalTrait>;
	using Handles = Messages<OpenHitMsg>;
	float multiplier;
	auto receive( const OpenHitMsg&, const HitReply& prior ) const {
		return fx::succeed<MsgErr, HitServices>(
			HitReply{ prior.damage * multiplier, prior.handlersVisited + 1 } );
	}
};

struct UnrelatedComp {
	int value;
};

void testOpenTraitsAndEcs() {
	static_assert( HasTrait<ArmorComp, DamageableTrait> );
	static_assert( !HasTrait<ArmorComp, ThermalTrait> );
	static_assert( HasTrait<VulnerabilityComp, ThermalTrait> );

	Registry reg;
	reg.registerComponent<ArmorComp>( 10 );
	reg.registerComponent<VulnerabilityComp>( 20 );

	int attachedCount = 0, removedCount = 0, destroyedCount = 0;
	reg.onAttach<ArmorComp>( [&]( Entity, const ArmorComp& ) { ++attachedCount; } );
	reg.onRemove<ArmorComp>( [&]( Entity, const ArmorComp& ) { ++removedCount; } );
	reg.onDestroy<ArmorComp>( [&]( Entity, const ArmorComp& ) { ++destroyedCount; } );

	Entity e1 = reg.create();
	Entity e2 = reg.create();
	const bool attached1 = reg.attach( e1, ArmorComp{ 0.25f } );
	const bool attached2 = reg.attach( e1, VulnerabilityComp{ 2.0f } );
	const bool attached3 = reg.attach( e2, UnrelatedComp{ 42 } );
	assert( attached1 && attached2 && attached3 );
	(void)attached1;
	(void)attached2;
	(void)attached3;
	assert( attachedCount == 1 );
	assert( reg.has<ArmorComp>( e1 ) && !reg.has<ArmorComp>( e2 ) );
	assert( reg.hasTrait<DamageableTrait>( e1 ) && reg.hasTrait<ThermalTrait>( e1 ) );
	assert( !reg.hasTrait<DamageableTrait>( e2 ) );

	const Context<HitServices> ctx{ reg, { 1.5f } };
	// Open dispatch: Armor (priority 10) -> Vulnerability (priority 20)
	auto r1 = e1.dispatch( OpenHitMsg{ 100.f } ).run( ctx );
	assert( r1 && r1.value().handlersVisited == 2 );
	assert( std::abs( r1.value().damage - 225.f ) < 1e-4f );

	// Unhandled O(1) bitmask rejection on e2
	auto r2 = e2.dispatch( OpenHitMsg{ 100.f } ).run( ctx );
	assert( !r2 && std::get<Delivery>( r2.error() ) == Delivery::Unhandled );

	// Move-qualified zero-copy fx combinators + ensure + tap
	float tapped = 0.f;
	auto piped = e1.dispatch( OpenHitMsg{ 100.f } )
					 .map( []( const HitReply& h ) { return h.damage; } )
					 .tap( [&]( float d ) { tapped = d; } )
					 .run( ctx );
	assert( piped && std::abs( piped.value() - 225.f ) < 1e-4f && std::abs( tapped - 225.f ) < 1e-4f );

	// In-place mutable edit + multi-component view join
	const bool edited = reg.edit<ArmorComp>( e1, []( ArmorComp& a ) { a.reduction = 0.5f; } );
	assert( edited );
	int joined = 0;
	reg.view<ArmorComp, VulnerabilityComp>( [&]( Entity e, const ArmorComp& a, const VulnerabilityComp& v ) {
		assert( e == e1 && a.reduction == 0.5f && v.multiplier == 2.0f );
		++joined;
	} );
	assert( joined == 1 );

	// Destroy fires both onDestroy and onRemove and clears bitmask cleanly
	const bool destroyed = reg.destroy( e1 );
	assert( destroyed );
	assert( destroyedCount == 1 && removedCount == 1 );
	auto stale = e1.dispatch( OpenHitMsg{ 100.f } ).run( ctx );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
}

void testMemoryArenasAndDefrag() {
	// 1. Arena with scoped rewind
	Arena arena( 256 * 1024 );
	{
		ArenaScope scope( arena );
		auto* arr = arena.allocArray<float>( 1024 );
		for ( int i = 0; i < 1024; ++i )
			arr[i] = float( i );
		assert( arena.used() >= 4096 );
	}
	assert( arena.used() == 0 && arena.peak() >= 4096 );

	// 2. Fixed 64 KiB SlabPool
	SlabPool<kStreamBlock64K, 4096> pool( 8 );
	void* blocks[8]{};
	for ( int i = 0; i < 8; ++i ) {
		blocks[i] = pool.acquire();
		assert( blocks[i] != nullptr && ( reinterpret_cast<uintptr_t>( blocks[i] ) % 4096 ) == 0 );
	}
	assert( pool.acquire() == nullptr && pool.usedBlocks() == 8 );
	for ( int i = 0; i < 8; ++i ) {
		const bool released = pool.release( blocks[i] );
		assert( released );
		(void)released;
	}
	assert( pool.usedBlocks() == 0 );

	// 3. RelocatableHeap + incremental defragmentation preserving payloads
	RelocatableHeap heap( 1024 * 1024 );
	std::vector<RelocatableHandle> handles;
	for ( uint32_t i = 0; i < 32; ++i ) {
		auto h = heap.allocate( 8192, 64 );
		assert( h );
		std::memset( heap.resolve( h ), int( i + 1 ), 8192 );
		handles.push_back( h );
	}
	// Free every even block to induce heavy checkerboard fragmentation
	for ( size_t i = 0; i < handles.size(); i += 2 ) {
		const bool freed = heap.free( handles[i] );
		assert( freed );
		(void)freed;
		handles[i] = {};
	}
	const auto before = heap.stats();
	assert( before.freeHoleCount > 8 && before.fragmentationRatio > 0.1 );

	size_t totalMoved = 0;
	for ( int step = 0; step < 32; ++step )
		totalMoved += heap.defragmentStep( 32768 );
	const auto after = heap.stats();
	assert( totalMoved > 0 && after.freeHoleCount == 1 && after.fragmentationRatio < 1e-6 );

	// Verify every surviving handle still resolves to its exact byte payload!
	for ( size_t i = 1; i < handles.size(); i += 2 ) {
		const auto* bytes = static_cast<const uint8_t*>( heap.resolve( handles[i] ) );
		assert( bytes != nullptr );
		for ( size_t b = 0; b < 8192; ++b )
			assert( bytes[b] == uint8_t( i + 1 ) );
	}
}

struct PolyResource {
	virtual ~PolyResource() = default;
	virtual float evaluate( float x ) const = 0;
};
struct LinearPoly final : PolyResource {
	float slope = 0.f;
	float bias = 0.f;
	float evaluate( float x ) const override { return slope * x + bias; }
};
struct ParentAsset {
	OffsetPtr<uint32_t> inlinePayload;
	UuidLink leafDependency;
	uint32_t count;
};

void testCoreFileInPlaceAndBottomUpStreaming() {
	constexpr uint64_t kLinearPolyType = typeIdOf( "orra::test::LinearPoly" );
	VTableRegistry vtables;
	vtables.registerType<LinearPoly>( kLinearPolyType );

	const Uuid leafFileId{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 1 } };
	const Uuid leafExportId{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 2 } };
	const Uuid parentFileId{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 3 } };
	const Uuid parentExportId{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 4 } };

	// Build leaf CoreFile containing a polymorphic C++ resource (zero runtime new!)
	CoreFileBuilder leafBuilder( leafFileId );
	LinearPoly poly;
	poly.slope = 3.5f;
	poly.bias = 1.25f;
	leafBuilder.writeObject( poly, leafExportId, kLinearPolyType );
	const auto leafBlob = leafBuilder.build();

	// Build parent CoreFile containing an OffsetPtr<uint32_t> AND UuidLink to leafExportId
	CoreFileBuilder parentBuilder( parentFileId );
	ParentAsset parent{};
	parent.count = 4;
	const uint32_t parentOff = parentBuilder.writeObject( parent, parentExportId );
	const uint32_t arrOff = parentBuilder.reserveBytes( 4 * sizeof( uint32_t ), 16 );
	const uint32_t vals[4] = { 10, 20, 30, 40 };
	for ( uint32_t i = 0; i < 4; ++i ) {
		const uint32_t elemOff = parentBuilder.writeObject( vals[i] );
		if ( i == 0 )
			parentBuilder.linkOffset( parentOff + uint32_t( offsetof( ParentAsset, inlinePayload ) ), elemOff );
	}
	(void)arrOff;
	parentBuilder.addImport( parentOff + uint32_t( offsetof( ParentAsset, leafDependency ) ), leafExportId );
	const auto parentBlob = parentBuilder.build();

	RelocatableHeap heap( 1024 * 1024 );
	GlobalUuidTable uuidTable( 64 );
	CoreStreamer streamer( heap, uuidTable, vtables );

	// Negative control: mounting parent BEFORE its leaf dependency MUST fail!
	bool rejectedOutOfOrder = false;
	try {
		(void)streamer.mountInPlace( parentBlob );
	} catch ( const std::runtime_error& ) {
		rejectedOutOfOrder = true;
	}
	assert( rejectedOutOfOrder );

	// Negative control: single bit flip in CoreFile MUST fail CRC32 check!
	auto corrupt = leafBlob;
	corrupt[corrupt.size() - 3] ^= 0x40;
	bool rejectedCorrupt = false;
	try {
		(void)streamer.mountInPlace( corrupt );
	} catch ( const std::invalid_argument& ) {
		rejectedCorrupt = true;
	}
	assert( rejectedCorrupt );

	// Compute strict bottom-up load order
	auto order =
		CoreStreamer::bottomUpOrder( parentExportId, [&]( const Uuid& id ) -> std::span<const uint8_t> {
			if ( id == parentExportId || id == parentFileId )
				return parentBlob;
			if ( id == leafExportId || id == leafFileId )
				return leafBlob;
			return {};
		} );
	assert( order.size() == 2 && order[0] == leafExportId && order[1] == parentExportId );

	// Mount strictly bottom-up
	const RelocatableHandle leafHandle = streamer.mountInPlace( leafBlob );
	const RelocatableHandle parentHandle = streamer.mountInPlace( parentBlob );
	assert( leafHandle && parentHandle );
	(void)leafHandle;
	(void)parentHandle;

	// Verify O(1) UUID lookup + polymorphic vtable call + self-relative OffsetPtr!
	const auto* resolvedLeaf = streamer.resolve<PolyResource>( leafExportId );
	assert( resolvedLeaf != nullptr );
	assert( std::abs( resolvedLeaf->evaluate( 2.0f ) - 8.25f ) < 1e-6f );

	const auto* resolvedParent = streamer.resolve<ParentAsset>( parentExportId );
	assert( resolvedParent != nullptr && resolvedParent->count == 4 );
	assert( resolvedParent->inlinePayload && *resolvedParent->inlinePayload == 10u );
	assert( resolvedParent->leafDependency.resolved );

	// Trigger heap defragmentation AFTER mounting: OffsetPtr MUST stay valid!
	auto dummy = heap.allocate( 4096, 64 );
	const bool freedDummy = heap.free( dummy );
	assert( freedDummy );
	(void)freedDummy;
	heap.defragmentStep( 65536 );
	const auto* afterDefrag = streamer.resolve<ParentAsset>( parentExportId );
	assert( afterDefrag && *afterDefrag->inlinePayload == 10u );

	const bool unmountedParent = streamer.unmount( parentFileId );
	assert( unmountedParent );
	(void)unmountedParent;
	assert( streamer.resolve<ParentAsset>( parentExportId ) == nullptr );
	const bool unmountedLeaf = streamer.unmount( leafFileId );
	assert( unmountedLeaf );
	(void)unmountedLeaf;
}

void testStaticTileQBVH4AndRingStreaming() {
	std::vector<PackedStaticVertex> verts( 64 );
	std::vector<uint32_t> indices( 96 );
	std::iota( indices.begin(), indices.end(), 0u );
	std::vector<TileClusterBatch> clusters;
	for ( int i = 0; i < 16; ++i ) {
		TileClusterBatch c{};
		c.boundsMin = { float( i * 100 ), 0.f, 0.f };
		c.boundsMax = { float( i * 100 + 80 ), 80.f, 80.f };
		c.firstIndex = uint32_t( i * 6 );
		c.indexCount = 6;
		c.filterBits = 0x3u;
		clusters.push_back( c );
	}
	const auto cooked = StaticTileCooker::cook( 1, 2, 0, { 100, 200, 0 }, verts, indices, clusters );
	const auto* hdr = reinterpret_cast<const StaticTileHeader*>( cooked.data() );
	assert( hdr->magic == kStaticTileMagic && hdr->clusterCount == 16 && hdr->bvhNodeCount > 0 );

	// Frustum box enclosing only x in [200..600]
	const simd_float4 planes[6] = {
		{ 1.f, 0.f, 0.f, -200.f }, // x >= 200
		{ -1.f, 0.f, 0.f, 600.f }, // x <= 600
		{ 0.f, 1.f, 0.f, 100.f },  // y >= -100
		{ 0.f, -1.f, 0.f, 200.f }, // y <= 200
		{ 0.f, 0.f, 1.f, 100.f },  // z >= -100
		{ 0.f, 0.f, -1.f, 200.f }, // z <= 200
	};
	int visible = 0;
	cullTileFrustumNEON( *hdr, planes, simd_float3{ 0, 0, 0 }, 0x1u, [&]( const TileClusterBatch& b ) {
		assert( b.boundsMax.x >= 200.f && b.boundsMin.x <= 600.f );
		++visible;
	} );
	assert( visible == 5 ); // clusters 2, 3, 4, 5, 6

	// Async ring streamer test
	RelocatableHeap heap( 16 * 1024 * 1024 );
	jobs::Scheduler scheduler( 4 );
	SpatialRingStreamer::RingConfig cfg{};
	cfg.lod0Radius = 1;
	cfg.lod1Radius = 1;
	cfg.lod2Radius = 2;
	cfg.maxCommitsPerFrame = 8;
	SpatialRingStreamer streamer( heap, scheduler, cfg );
	auto fetch = [&]( SpatialRingStreamer::TileKey k ) {
		return StaticTileCooker::cook( k.x, k.y, k.lod, { float( k.x * 5000 ), float( k.y * 5000 ), 0 }, verts,
									   indices, clusters );
	};
	streamer.update( 0, 0, fetch );
	streamer.drain( 0, 0, fetch );
	assert( streamer.tiles().size() == 25 ); // 5x5 outer ring

	// Move camera far away -> old ring evicted cleanly as whole arena blocks!
	streamer.update( 20, 20, fetch );
	streamer.drain( 20, 20, fetch );
	assert( streamer.tiles().size() == 25 );
	for ( const auto& t : streamer.tiles() )
		assert( std::abs( t.key.x - 20 ) <= 2 && std::abs( t.key.y - 20 ) <= 2 );
}

// Deliberately leave room on the machine. A free job must see the installed
// process profile, even before the first use of the scheduler's background pool.
void testSharedJobBudget() {
	auto check = []( bool ok ) {
		if ( !ok )
			throw std::runtime_error( "Incorrect job cap or incomplete shared wave" );
	};
	auto empty = []( size_t ) { throw std::logic_error( "Invoked empty job" ); };
	jobs::StopSource cancelled;
	cancelled.requestStop();
	check( jobs::parallelWorkers( 0 ) == 0 && jobs::barrierWorkers( 0 ) == 0 );
	check( jobs::workerCeiling( 1u ) == 1u );
	check( jobs::parallelFor( 0, 1, empty ) );
	check( jobs::parallelForGranted( 0, 0, 1, empty ) == 0u );
	check( !jobs::parallelForNested( 1, 1, empty, cancelled.token() ) );
	ConfigRegistry registry( "OrraMetal" );
	registry.setEngineOverrideJson(
		"Core/Jobs", R"({"max_worker_threads":3,"default_thread_count":2,"max_nested_parallel_for_depth":1})" );
	const auto* settings = requireConfigOrThrow( jobs::JobsConfig::loadDefaultConfig( registry ) );
	auto& scheduler = jobs::globalScheduler( settings );
	const auto count = 4096u;
	const auto cap = std::min( allCoreTeam().maxThreads(), 2u );
	check( scheduler.workerCount() == 2 && jobs::parallelWorkers( count ) <= cap &&
		   jobs::barrierWorkers( count ) <= cap );
	check( jobs::workerCeiling( 0u, ExecutionTier::AllCores ) == cap && jobs::workerCeiling( 1u ) == 1u &&
		   jobs::workerCeiling( 3u ) <= cap );
	std::array<std::atomic<unsigned>, count> seen{};
	auto visit = [&]( size_t i ) {
		const int slot = jobs::currentWorkerIndex();
		check( slot >= 0 && unsigned( slot ) < cap && i < count );
		seen[i].fetch_add( 1, std::memory_order_relaxed );
	};
	check( jobs::parallelFor( count, 1, visit ) );
	check( jobs::parallelForNested( count, 1, visit ) );
	// Multiple parents submit disjoint child ranges. Retain caller identity
	// even when some children borrow free lanes and others run inline.
	allCoreTeam().run( 4, [&]( uint32_t slot, uint32_t width ) {
		const auto parent = jobs::currentWorkerIndex();
		check( jobs::parallelForNested( ( count + width - 1 - slot ) / width, 1,
										[&]( size_t i ) { visit( i * width + slot ); } ) );
		check( jobs::currentWorkerIndex() == parent );
	} );
	for ( auto& n : seen )
		check( n.load( std::memory_order_relaxed ) == 3 );
	const auto granted = jobs::parallelForGranted( count, 8, 0, [&]( size_t i ) {
		const auto parent = jobs::currentWorkerIndex();
		check( parent >= 0 && unsigned( parent ) < cap );
		check( jobs::workerCeiling() == 1u && jobs::workerCeiling( 3u ) == 1u );
		const auto inner = jobs::parallelForGranted( 21, 1, 0, [&]( size_t j ) {
			check( jobs::currentWorkerIndex() == 0 );
			if ( j == 0 )
				visit( i );
		} );
		check( inner == 1 && jobs::currentWorkerIndex() == parent );
	} );
	check( granted > 0 && granted <= cap );
	check( jobs::workerCeiling() == cap );
	check( jobs::parallelForGranted( count, 1, 1, visit ) == 1 );
	for ( auto& n : seen )
		check( n.load( std::memory_order_relaxed ) == 5 );
	bool exited = false;
	try {
		(void)jobs::parallelForGranted( count, 1, 0, empty );
	} catch ( const std::logic_error& ) {
		exited = true;
	}
	check( exited );
	check( jobs::currentWorkerIndex() == jobs::kExternalWorker );
}

void testJobSchedulerDAG() {
	jobs::Scheduler sched( 4 );
	std::atomic<int> phase{ 0 };
	std::vector<jobs::JobHandle> fanout;
	for ( int i = 0; i < 8; ++i ) {
		fanout.push_back( sched.submit( [&]() {
			// Nested submission + work-helping wait
			auto inner = sched.submit( [&]() { phase.fetch_add( 1, std::memory_order_relaxed ); } );
			sched.wait( inner );
		} ) );
	}
	auto joined = sched.whenAll( fanout );
	int finalSum = 0;
	std::atomic<int> ioRan{ 0 };
	auto after = sched.after( joined, [&]() { finalSum = phase.load( std::memory_order_acquire ) * 2; } );
	auto ioDone = sched.submitIO( [&]() { ioRan.fetch_add( 100, std::memory_order_relaxed ); } );
	sched.wait( after );
	sched.wait( ioDone );
	assert( finalSum == 16 && phase.load() == 8 && ioRan.load() == 100 );
}

constexpr uint32_t referenceBitwiseCrc32( std::span<const uint8_t> bytes ) noexcept {
	uint32_t crc = 0xffffffffu;
	for ( uint8_t b : bytes ) {
		crc ^= b;
		for ( int i = 0; i < 8; ++i )
			crc = ( crc >> 1 ) ^ ( ( 0u - ( crc & 1u ) ) & 0xedb88320u );
	}
	return ~crc;
}

template <size_t N> consteval uint32_t compileTimeChecksum( std::array<uint8_t, N> data ) {
	return resources::checksum( std::span<const uint8_t>( data ) );
}

void testCrc32HardwareParity() {
	// 1. Compile-time constexpr checks (IEEE 802.3 standard vector "123456789" == 0xCBF43926).
	constexpr std::array<uint8_t, 9> kCheckVec{ '1', '2', '3', '4', '5', '6', '7', '8', '9' };
	constexpr std::array<uint8_t, 0> kEmptyVec{};
	constexpr std::array<uint8_t, 1> kLen1{ 0x5Au };
	constexpr std::array<uint8_t, 7> kLen7{ 1, 2, 3, 4, 5, 6, 7 };
	constexpr std::array<uint8_t, 8> kLen8{ 1, 2, 3, 4, 5, 6, 7, 8 };
	constexpr std::array<uint8_t, 15> kLen15{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
	constexpr std::array<uint8_t, 33> kLen33{ 0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10,
											  11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
											  22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32 };

	constexpr uint32_t kCtCheck = compileTimeChecksum( kCheckVec );
	constexpr uint32_t kCtEmpty = compileTimeChecksum( kEmptyVec );
	constexpr uint32_t kCt1 = compileTimeChecksum( kLen1 );
	constexpr uint32_t kCt7 = compileTimeChecksum( kLen7 );
	constexpr uint32_t kCt8 = compileTimeChecksum( kLen8 );
	constexpr uint32_t kCt15 = compileTimeChecksum( kLen15 );
	constexpr uint32_t kCt33 = compileTimeChecksum( kLen33 );

	static_assert( kCtCheck == 0xCBF43926u );
	static_assert( kCtEmpty == 0u );
	static_assert( kCt1 == referenceBitwiseCrc32( kLen1 ) );
	static_assert( kCt7 == referenceBitwiseCrc32( kLen7 ) );
	static_assert( kCt8 == referenceBitwiseCrc32( kLen8 ) );
	static_assert( kCt15 == referenceBitwiseCrc32( kLen15 ) );
	static_assert( kCt33 == referenceBitwiseCrc32( kLen33 ) );

	// Runtime hardware __crc32d must match compile-time constexpr BIT FOR BIT!
	assert( resources::checksum( kCheckVec ) == kCtCheck );
	assert( resources::checksum( kEmptyVec ) == kCtEmpty );
	assert( resources::checksum( kLen1 ) == kCt1 );
	assert( resources::checksum( kLen7 ) == kCt7 );
	assert( resources::checksum( kLen8 ) == kCt8 );
	assert( resources::checksum( kLen15 ) == kCt15 );
	assert( resources::checksum( kLen33 ) == kCt33 );

	// 2. Exhaustive lengths 0..257 across all 8 base pointer alignments 0..7.
	std::vector<uint8_t> buf( 257 + 8 );
	for ( size_t i = 0; i < buf.size(); ++i )
		buf[i] = uint8_t( ( i * 131u + 17u ) ^ ( i >> 2 ) );

	for ( size_t alignOff = 0; alignOff < 8; ++alignOff ) {
		for ( size_t len = 0; len <= 257; ++len ) {
			const std::span<const uint8_t> slice( buf.data() + alignOff, len );
			const uint32_t hw = resources::checksum( slice );
			const uint32_t ref = referenceBitwiseCrc32( slice );
			assert( hw == ref );
			(void)hw;
			(void)ref;
		}
	}

	// 3. 64 KiB single-shot AND multi-span streaming parity check.
	std::vector<uint8_t> big( 65536 );
	uint32_t rng = 0x12345678u;
	for ( auto& b : big ) {
		rng = rng * 1664525u + 1013904223u;
		b = uint8_t( rng >> 24 );
	}
	const uint32_t refBig = referenceBitwiseCrc32( big );
	const uint32_t hwBig = resources::checksum( big );
	assert( hwBig == refBig );
	(void)hwBig;

	// Stream across irregular unaligned chunks (including 0-length spans).
	const size_t splits[] = { 0, 1, 7, 13, 64, 68, 255, 1023, 8192, 32771, big.size() };
	uint32_t streamed = 0u;
	for ( size_t s = 0; s + 1 < std::size( splits ); ++s ) {
		streamed = resources::checksumUpdate( streamed, big.data() + splits[s], splits[s + 1] - splits[s] );
	}
	assert( streamed == refBig );
	(void)streamed;
	(void)refBig;
}

void testFlatMapAndFlatHashMap() {
	// 1. SoA FlatMap edge sizes 0..17 + branchless binary search correctness
	for ( uint32_t n = 0; n <= 17; ++n ) {
		FlatMap<uint32_t, uint32_t> fm;
		for ( uint32_t k = 0; k < n; ++k ) {
			const uint32_t key = ( ( n - 1u - k ) * 2u ) + 10u; // reverse insert order
			const auto [it, inserted] = fm.emplace( key, key * 3u );
			assert( inserted && it->first == key && it->second == key * 3u );
			(void)it;
			(void)inserted;
		}
		assert( fm.size() == n );
		assert( fm.keys().size() == n && fm.values().size() == n );
		// Verify strictly sorted keys and exact lookups on hits + misses
		uint32_t prev = 0;
		for ( const auto& [k, v] : fm ) {
			assert( k > prev && v == k * 3u );
			prev = k;
		}
		(void)prev;
		for ( uint32_t probe = 0; probe < 50; ++probe ) {
			const bool shouldExist =
				( probe >= 10u ) && ( ( probe - 10u ) % 2u == 0u ) && ( ( probe - 10u ) / 2u < n );
			assert( fm.contains( probe ) == shouldExist );
			const auto it = fm.find( probe );
			const FlatMap<uint32_t, uint32_t>& cfm = fm;
			const auto cit = cfm.find( probe );
			assert( it == cit && cit == it );
			assert( ( it == fm.end() ) == !shouldExist );
			if ( shouldExist ) {
				assert( it->second == probe * 3u && cit->second == probe * 3u );
				assert( fm.at( probe ) == probe * 3u );
				assert( fm.findPtr( probe ) && *fm.findPtr( probe ) == probe * 3u );
			}
			(void)cit;
			(void)cfm;
		}
	}

	// 2. Non-trivial value + pair key (GasService pattern) + erase + operator==
	using IdPair = std::pair<uint64_t, uint64_t>;
	FlatMap<IdPair, std::string> pairMap;
	pairMap.reserve( 64 );
	const auto rA = pairMap.insert_or_assign( IdPair{ 2, 10 }, "alpha" );
	const auto rB = pairMap.insert_or_assign( IdPair{ 1, 20 }, "beta" );
	const auto rA2 = pairMap.insert_or_assign( IdPair{ 2, 10 }, "alpha2" );
	assert( rA.second && rB.second && !rA2.second );
	(void)rA;
	(void)rB;
	(void)rA2;
	assert( pairMap.at( IdPair{ 2, 10 } ) == "alpha2" );
	const bool initiallyEmpty = pairMap[IdPair{ 3, 5 }].empty();
	assert( initiallyEmpty );
	(void)initiallyEmpty;
	pairMap[IdPair{ 3, 5 }] = "gamma";
	const FlatMap<IdPair, std::string> copyPairMap( pairMap );
	assert( copyPairMap == pairMap );
	(void)copyPairMap;
	const size_t erasedOne = pairMap.erase( IdPair{ 1, 20 } );
	assert( erasedOne == 1 && !pairMap.contains( IdPair{ 1, 20 } ) && pairMap.size() == 2 );
	(void)erasedOne;

	// 3. FlatHashMap & FlatHashSet: 4,096 inserts + 2,048 backward-shift erases + re-inserts
	FlatHashMap<uint64_t, uint64_t> hm;
	FlatHashSet<uint64_t> hs;
	for ( uint64_t i = 0; i < 4096; ++i ) {
		const uint64_t key = i * 2654435761ULL + 7ULL;
		const auto [it, ins] = hm.emplace( key, i * 11u + 3u );
		const bool setIns = hs.insert( key );
		assert( ins && setIns && it->second == i * 11u + 3u );
		(void)it;
		(void)ins;
		(void)setIns;
	}
	assert( hm.size() == 4096 && hs.size() == 4096 );
	for ( uint64_t i = 1; i < 4096; i += 2 ) {
		const uint64_t key = i * 2654435761ULL + 7ULL;
		const size_t e1 = hm.erase( key );
		const size_t e2 = hs.erase( key );
		assert( e1 == 1 && e2 == 1 );
		(void)e1;
		(void)e2;
	}
	assert( hm.size() == 2048 && hs.size() == 2048 );
	for ( uint64_t i = 0; i < 4096; ++i ) {
		const uint64_t key = i * 2654435761ULL + 7ULL;
		const bool expected = ( i % 2u ) == 0u;
		assert( hm.contains( key ) == expected && hs.contains( key ) == expected );
		if ( expected ) {
			const uint64_t* vp = hm.findPtr( key );
			assert( vp != nullptr && *vp == i * 11u + 3u );
			(void)vp;
		}
	}
	// Non-trivial string values, copy/move, and iterator iteration
	FlatHashMap<uint32_t, std::string> strMap;
	for ( uint32_t i = 0; i < 128; ++i )
		strMap.insert_or_assign( i, "val_" + std::to_string( i ) );
	FlatHashMap<uint32_t, std::string> strCopy( strMap );
	FlatHashMap<uint32_t, std::string> strMoved( std::move( strCopy ) );
	assert( strMoved.size() == 128 );
	size_t visited = 0;
	for ( const auto& [k, v] : strMoved ) {
		assert( v == "val_" + std::to_string( k ) );
		++visited;
	}
	assert( visited == 128 );
	(void)visited;
	strMoved.clear();
	assert( strMoved.empty() );
}

void testRelocatableHeapTlsfAndStaticTileNeon() {
	// 1. Mixed-size, mixed-alignment TLSF allocation, pin/unpin, onRelocate callback, exact OOM boundary
	RelocatableHeap heap( 2u * 1024u * 1024u );
	const uint32_t alignments[6] = { 16, 32, 64, 128, 256, 4096 };
	std::vector<RelocatableHandle> handles;
	std::vector<uint8_t> tags;
	handles.reserve( 256 );
	tags.reserve( 256 );

	for ( uint32_t i = 0; i < 256; ++i ) {
		const size_t sz = 32u + ( ( i * 97u ) % 2048u );
		const uint32_t align = alignments[i % 6u];
		const RelocatableHandle h = heap.allocate( sz, align );
		assert( h );
		auto* ptr = static_cast<uint8_t*>( heap.resolve( h ) );
		assert( ptr != nullptr && ( reinterpret_cast<uintptr_t>( ptr ) % align ) == 0u );
		const uint8_t tag = uint8_t( ( i % 251u ) + 1u );
		std::memset( ptr, tag, heap.sizeOf( h ) );
		handles.push_back( h );
		tags.push_back( tag );
	}
	assert( heap.usedBytes() > 0 && heap.usedBytes() + heap.freeBytes() == heap.capacityBytes() );

	// Pin handle 23 (23 % 6 == 5 -> 4096B aligned, with multiple freed blocks below it)
	// so it cannot relocate during first defrag pass, then slides cleanly on unpin.
	constexpr size_t kPinnedIdx = 23u;
	heap.pin( handles[kPinnedIdx], true );
	const void* pinnedAddr = heap.resolve( handles[kPinnedIdx] );

	// Free half of the blocks
	for ( size_t i = 0; i < handles.size(); i += 2 ) {
		const bool freed = heap.free( handles[i] );
		assert( freed );
		(void)freed;
		handles[i] = {};
	}
	assert( heap.fragmentCount() > 16 );
	const auto beforeCompact = heap.stats();

	size_t callbackCount = 0;
	for ( int step = 0; step < 64; ++step ) {
		heap.defragmentStep( 65536, [&]( RelocatableHandle h, void* newAddr, ptrdiff_t delta ) {
			assert( h != handles[kPinnedIdx] && newAddr == heap.resolve( h ) && delta < 0 );
			(void)h;
			(void)newAddr;
			(void)delta;
			++callbackCount;
		} );
	}
	assert( callbackCount > 0 && heap.resolve( handles[kPinnedIdx] ) == pinnedAddr );
	(void)callbackCount;

	// Unpin handle 23 and compact again (mixed alignments up to 4096 may retain alignment preGaps,
	// while dramatically reducing fragmentation and relocating handle 23 cleanly on a 4096B boundary).
	heap.pin( handles[kPinnedIdx], false );
	for ( int step = 0; step < 64; ++step )
		heap.defragmentStep( 65536 );
	const auto compacted = heap.stats();
	assert( heap.resolve( handles[kPinnedIdx] ) != pinnedAddr );
	assert( ( reinterpret_cast<uintptr_t>( heap.resolve( handles[kPinnedIdx] ) ) % 4096u ) == 0u );
	assert( compacted.largestFreeBlock > beforeCompact.largestFreeBlock );
	assert( compacted.fragmentationRatio < beforeCompact.fragmentationRatio );
	(void)pinnedAddr;
	(void)beforeCompact;
	(void)compacted;

	// Verify all surviving payloads & alignments are byte-exact after mixed-alignment defragmentation
	for ( size_t i = 1; i < handles.size(); i += 2 ) {
		const auto* p = static_cast<const uint8_t*>( heap.resolve( handles[i] ) );
		const size_t sz = heap.sizeOf( handles[i] );
		const uint32_t align = alignments[i % 6u];
		assert( p != nullptr && sz > 0 && ( reinterpret_cast<uintptr_t>( p ) % align ) == 0u );
		for ( size_t b = 0; b < sz; ++b )
			assert( p[b] == tags[i] );
		(void)p;
		(void)align;
	}

	// Free all surviving blocks -> verify 100% coalescing back to 1 span, then exact-fit full allocation!
	for ( size_t i = 1; i < handles.size(); i += 2 ) {
		const bool freed = heap.free( handles[i] );
		assert( freed );
		(void)freed;
	}
	assert( heap.usedBytes() == 0 && heap.freeBytes() == heap.capacityBytes() && heap.fragmentCount() == 1 );
	const size_t fullCap = heap.capacityBytes();
	const RelocatableHandle exact = heap.allocate( fullCap, 4096 );
	assert( exact && heap.freeBytes() == 0 && heap.fragmentCount() == 0 );
	const bool freedExact = heap.free( exact );
	assert( freedExact && heap.freeBytes() == fullCap && heap.fragmentCount() == 1 );
	(void)freedExact;
	(void)fullCap;

	// Near-OOM exact-hole reuse test (verifies zero false OOM from TLSF bin rounding)
	const RelocatableHandle bA = heap.allocate( 16384, 64 );
	const RelocatableHandle bMid = heap.allocate( 8192, 64 );
	const RelocatableHandle bRest = heap.allocate( heap.freeBytes(), 64 );
	assert( bA && bMid && bRest && heap.freeBytes() == 0 );
	const bool freedMid = heap.free( bMid );
	assert( freedMid && heap.freeBytes() == 8192 );
	(void)freedMid;
	const RelocatableHandle tooBig = heap.allocate( 8208, 64 );
	assert( !tooBig );
	(void)tooBig;
	const RelocatableHandle exactHole = heap.allocate( 8192, 64 );
	assert( exactHole && heap.freeBytes() == 0 );
	const bool f1 = heap.free( exactHole );
	const bool f2 = heap.free( bRest );
	const bool f3 = heap.free( bA );
	assert( f1 && f2 && f3 && heap.fragmentCount() == 1 );
	(void)f1;
	(void)f2;
	(void)f3;

	// 2. Direct NEON vaddvq_u32 4-bit mask extraction test on testQBVH4BoxNEON
	QBVH4Node node{};
	for ( int k = 0; k < 4; ++k ) {
		node.minX[k] = float( k * 10 );
		node.maxX[k] = float( k * 10 + 5 );
		node.minY[k] = 0.f;
		node.maxY[k] = 10.f;
		node.minZ[k] = 0.f;
		node.maxZ[k] = 10.f;
		node.child[k] = -k - 1;
		node.clusterCount[k] = 1;
	}
	assert( testQBVH4BoxNEON( node, simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 40.f, 10.f, 10.f ) ) ==
			0b1111u );
	assert( testQBVH4BoxNEON( node, simd_make_float3( 11.f, 0.f, 0.f ),
							  simd_make_float3( 22.f, 10.f, 10.f ) ) == 0b0110u );
	node.child[1] = INT32_MIN; // empty lane must be masked out!
	assert( testQBVH4BoxNEON( node, simd_make_float3( 11.f, 0.f, 0.f ),
							  simd_make_float3( 22.f, 10.f, 10.f ) ) == 0b0100u );
	node.child[3] = INT32_MIN;
	assert( testQBVH4BoxNEON( node, simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 40.f, 10.f, 10.f ) ) ==
			0b0101u );
}

void benchmarkCoreArchitecture() {
	using Clock = std::chrono::steady_clock;
	using Us = std::chrono::duration<double, std::micro>;

	// 1. RelocatableHeap TLSF: 4,096 alloc + 2,048 free + incremental defragment
	{
		constexpr uint32_t kBlocks = 4096;
		RelocatableHeap heap( 16u * 1024u * 1024u );
		std::vector<RelocatableHandle> handles( kBlocks );

		const auto t0 = Clock::now();
		for ( uint32_t i = 0; i < kBlocks; ++i ) {
			const size_t sz = 256u + ( ( ( i * 37u ) % 24u ) * 64u );
			handles[i] = heap.allocate( sz, 64 );
			assert( handles[i] );
		}
		const auto t1 = Clock::now();
		for ( uint32_t i = 0; i < kBlocks; i += 2 ) {
			const bool freed = heap.free( handles[i] );
			assert( freed );
			(void)freed;
			handles[i] = {};
		}
		const auto t2 = Clock::now();
		size_t totalMovedBytes = 0;
		size_t defragSteps = 0;
		while ( true ) {
			const size_t moved = heap.defragmentStep( 64u * 1024u );
			if ( moved == 0 )
				break;
			totalMovedBytes += moved;
			++defragSteps;
		}
		const auto t3 = Clock::now();
		const auto st = heap.stats();
		assert( st.freeHoleCount == 1 && st.fragmentationRatio < 1e-6 );
		(void)st;

		const double allocUs = Us( t1 - t0 ).count();
		const double freeUs = Us( t2 - t1 ).count();
		const double defragUs = Us( t3 - t2 ).count();
		std::printf( "[BENCH] RelocatableHeap TLSF (4,096 blocks): alloc=%.1f us (%.1f ns/op), "
					 "free 2,048=%.1f us (%.1f ns/op), defrag %.2f MiB in %zu steps=%.1f us\n",
					 allocUs, ( allocUs * 1000.0 ) / kBlocks, freeUs, ( freeUs * 1000.0 ) / ( kBlocks / 2 ),
					 double( totalMovedBytes ) / ( 1024.0 * 1024.0 ), defragSteps, defragUs );
	}

	// 2. CoreFile 1 MiB zero-copy validateBlob + mountInPlace + unmount
	{
		const Uuid fileUuid{ { 0xA1, 0xB2, 0xC3, 0xD4, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 } };
		const Uuid exportUuid{ { 0xA1, 0xB2, 0xC3, 0xD4, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13 } };
		CoreFileBuilder builder( fileUuid );
		const uint32_t kWords = ( 1024u * 1024u ) / sizeof( uint32_t );
		const uint32_t off = builder.reserveBytes( size_t( kWords ) * sizeof( uint32_t ), 64 );
		(void)off;
		uint32_t sentinel = 0xDEADBEEFu;
		builder.writeObject( sentinel, exportUuid );
		const auto blob = builder.build();

		CoreFileHeader hdr{};
		constexpr int kValIters = 64;
		const auto tv0 = Clock::now();
		uint32_t valOk = 0;
		for ( int i = 0; i < kValIters; ++i )
			valOk += CoreStreamer::validateBlob( blob, hdr ) ? 1u : 0u;
		const auto tv1 = Clock::now();
		assert( valOk == uint32_t( kValIters ) );
		(void)valOk;

		const double valUs = Us( tv1 - tv0 ).count() / kValIters;
		const double valMBs = ( double( blob.size() ) / ( 1024.0 * 1024.0 ) ) / ( valUs * 1e-6 );

		RelocatableHeap heap( 8u * 1024u * 1024u );
		GlobalUuidTable uuids( 64 );
		VTableRegistry vt;
		CoreStreamer streamer( heap, uuids, vt );
		constexpr int kMountIters = 16;
		const auto tm0 = Clock::now();
		for ( int i = 0; i < kMountIters; ++i ) {
			const RelocatableHandle h = streamer.mountInPlace( blob );
			assert( h );
			(void)h;
			const bool u = streamer.unmount( fileUuid );
			assert( u );
			(void)u;
		}
		const auto tm1 = Clock::now();
		const double mountUs = Us( tm1 - tm0 ).count() / kMountIters;
		const double mountMBs = ( double( blob.size() ) / ( 1024.0 * 1024.0 ) ) / ( mountUs * 1e-6 );
		std::printf( "[BENCH] CoreFile 1 MiB zero-copy: validateBlob=%.1f us (%.0f MB/s), "
					 "mountInPlace+unmount=%.1f us (%.0f MB/s)\n",
					 valUs, valMBs, mountUs, mountMBs );
	}

	// 3. FlatMap (SoA branchless binary search) & FlatHashMap lookups
	{
		constexpr uint32_t kEntries = 4096;
		constexpr uint32_t kQueries = 65536;
		FlatMap<uint32_t, uint64_t> fm;
		FlatHashMap<uint32_t, uint64_t> hm;
		fm.reserve( kEntries );
		hm.reserve( kEntries );
		std::vector<uint32_t> queryKeys( kQueries );

		for ( uint32_t i = 0; i < kEntries; ++i ) {
			const uint32_t k = i * 7u + 3u;
			fm.emplace( k, uint64_t( k ) * 13u );
			hm.emplace( k, uint64_t( k ) * 13u );
		}
		uint32_t rng = 0xC0FFEE11u;
		for ( uint32_t i = 0; i < kQueries; ++i ) {
			rng = rng * 1664525u + 1013904223u;
			queryKeys[i] = ( rng % kEntries ) * 7u + 3u;
		}

		uint64_t sumFm = 0;
		const auto tf0 = Clock::now();
		for ( uint32_t k : queryKeys ) {
			const uint64_t* v = fm.findPtr( k );
			sumFm += v ? *v : 0u;
		}
		const auto tf1 = Clock::now();

		uint64_t sumHm = 0;
		const auto th0 = Clock::now();
		for ( uint32_t k : queryKeys ) {
			const uint64_t* v = hm.findPtr( k );
			sumHm += v ? *v : 0u;
		}
		const auto th1 = Clock::now();
		assert( sumFm == sumHm && sumFm > 0 );
		(void)sumHm;

		const double fmNs = ( Us( tf1 - tf0 ).count() * 1000.0 ) / kQueries;
		const double hmNs = ( Us( th1 - th0 ).count() * 1000.0 ) / kQueries;
		std::printf( "[BENCH] Lookups (4,096 entries x 65,536 queries): FlatMap SoA=%.2f ns/op, "
					 "FlatHashMap=%.2f ns/op (checksum=%llu)\n",
					 fmNs, hmNs, static_cast<unsigned long long>( sumFm ) );
	}
}

} // namespace

int main() {
	testSharedJobBudget();
	testOpenTraitsAndEcs();
	testMemoryArenasAndDefrag();
	testCoreFileInPlaceAndBottomUpStreaming();
	testStaticTileQBVH4AndRingStreaming();
	testJobSchedulerDAG();
	testCrc32HardwareParity();
	testFlatMapAndFlatHashMap();
	testRelocatableHeapTlsfAndStaticTileNeon();
	benchmarkCoreArchitecture();
	std::puts( "CoreArchitectureTest: open traits/ECS, move-only effects, TLSF Arena/Slab/RelocatableHeap "
			   "defrag, ARM64 __crc32d zero-copy OCF1 CoreFiles + FlatHashMap/OffsetPtr/O(1) UUID/bottom-up "
			   "DAG, NEON vaddvq_u32 QBVH4 StaticTiles + zero-alloc ring streaming, SoA branchless FlatMap, "
			   "and work-stealing DAG JobSystem passed." );
}
