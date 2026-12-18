// Streaming: what is resident around a camera as it moves, and what is let go behind it.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"

#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace engine::streaming;
using orra::bench::Gpu;
namespace fx = engine::fx;

namespace {

// The ids of the engine's own test.
[[nodiscard]] Uuid uuid( uint32_t domain, uint32_t id ) {
	Uuid out{};
	std::memcpy( out.bytes.data(), &domain, 4 );
	std::memcpy( out.bytes.data() + 4, &id, 4 );
	const uint64_t tag = 0x4F5252415354524DULL ^ ( uint64_t( domain ) << 32 ) ^ uint64_t( id );
	std::memcpy( out.bytes.data() + 8, &tag, 8 );
	return out;
}

constexpr uint32_t sharedLeaves = 4;

// A row of tiles along x, as in the engine's fly-through test. Each is a zone with one asset of its own, which
// needs one of four that the tiles share.
struct Tiles {
	uint32_t tileCount = 32;
	float tileSpacingCm = 4000.f, zoneRadiusCm = 1800.f;
	uint32_t assetKiB = 256;
};

// Where the camera is and how fast it says it is going, which is what the engine looks ahead by.
struct Camera {
	float cameraXCm = 0.f, cameraYCm = 0.f, cameraVelXCmPerSec = 16000.f;
	bool forceFullScan = false;
};

// The engine, with its pack mounted and its zones registered. Its zones hold assets and neither textures nor
// pipelines, so nothing of a tick waits for a disk or a compiler, and the GPU is only asked for at the start.
struct World {
	ResourceStreamEngine engine;
	std::vector<Uuid> zones;
	std::vector<simd_float3> centers;
};

// A StreamTickReport, without how long the tick took.
struct Tick {
	uint32_t activeZones = 0, zonesActivated = 0, zonesEvicted = 0, assetsMounted = 0, assetsEvicted = 0;
	uint64_t assetBytesMounted = 0, residentAssetBytes = 0;
	size_t defragBytesMoved = 0;
	bool budgetPressure = false, usedSafeZoneFastOut = false;
};

struct Zone {
	simd_float3 centerCm{};
	bool active = false, assetsResident = false;
};

struct Resident {
	float safeTravelMarginCm = 0.f;
	size_t residentAssetCount = 0;
	// How many active zones hold the first of the shared assets.
	uint32_t sharedAssetRefCount = 0;
	size_t totalZoneBytes = 0;
	std::vector<Zone> zones;
};

const orra::bench::Bound engine_{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Streaming/ResourceStreamEngine.hpp", "Zone activation ahead of a camera, hysteresis and eviction" )
		.also( "OrraMetal/Engine/Streaming/AssetBundlePack.hpp" )
		.config<ResourceStreamEngineConfig>()
		.input<Tiles>()
		.input<Camera>()
		.limit( "tileCount", 1, 600 )
		.limit( "tileSpacingCm", 500., 20000. )
		.limit( "zoneRadiusCm", 1., 10000. )
		.limit( "assetKiB", 1, 2048 )
		.limit( "cameraXCm", -20000., 2500000. )
		.limit( "cameraYCm", -50000., 50000. )
		.limit( "cameraVelXCmPerSec", -60000., 60000. )
		.make( []( Gpu& gpu, const ResourceStreamEngineConfig& config, const Tiles& in,
				   orra::bench::Scratch& scratch ) -> fx::Result<std::unique_ptr<World>, StreamError> {
			using Made = fx::Result<std::unique_ptr<World>, StreamError>;
			AssetBundleWriter writer;
			std::vector<uint8_t> bytes( size_t( in.assetKiB ) * 1024 );
			for ( size_t i = 0; i < bytes.size(); ++i )
				bytes[i] = uint8_t( i / 16 );
			for ( uint32_t leaf = 0; leaf < sharedLeaves; ++leaf )
				if ( const auto added = writer.addAsset( uuid( 40, leaf + 1 ), AssetKind::RawBlob,
														 std::span( bytes ).first( 1024 ), AssetCompression::Lz4 );
					 !added )
					return Made::failure( added.error() );
			for ( uint32_t tile = 0; tile < in.tileCount; ++tile ) {
				const Uuid needs[1] = { uuid( 40, tile % sharedLeaves + 1 ) };
				if ( const auto added = writer.addAsset( uuid( 42, tile + 1 ), AssetKind::Geometry, bytes,
														 AssetCompression::Lz4, needs, tile );
					 !added )
					return Made::failure( added.error() );
			}
			const std::string path = ( scratch.folder() / "tiles.orrapak" ).string();
			if ( const auto written = writer.writeToFile( path ); !written )
				return Made::failure( written.error() );

			auto made = std::make_unique<World>();
			if ( const auto ready = made->engine.initialize(
					 gpu.device(), gpu.library( "OrraMetal/Engine/Streaming/StreamingFeedback.metal" ), config );
				 !ready )
				return Made::failure( ready.error() );
			if ( const auto mounted = made->engine.mountPack( path, true ); !mounted )
				return Made::failure( mounted.error() );
			for ( uint32_t tile = 0; tile < in.tileCount; ++tile ) {
				ZoneStreamingDescriptor zone;
				zone.zoneUuid = uuid( 44, tile + 1 );
				zone.centerCm = { float( tile ) * in.tileSpacingCm, 0.f, 0.f };
				zone.radiusCm = in.zoneRadiusCm;
				zone.rootAssetUuids = { uuid( 42, tile + 1 ) };
				if ( const auto registered = made->engine.registerZone( zone ); !registered )
					return Made::failure( registered.error() );
				made->zones.push_back( zone.zoneUuid );
				made->centers.push_back( zone.centerCm );
			}
			return Made::success( std::move( made ) );
		} )
		.step( []( World& world, const Camera& camera, const ResourceStreamEngineConfig& config,
				   const orra::bench::Moment& moment ) -> fx::Result<Tick, StreamError> {
			const auto ticked = world.engine.tick( { camera.cameraXCm, camera.cameraYCm, 200.f },
												   { camera.cameraVelXCmPerSec, 0.f, 0.f }, nullptr, config.defaultFrameBudget,
												   uint64_t( ( moment.seconds + moment.dt ) * 1.e9 ), camera.forceFullScan );
			if ( !ticked )
				return fx::Result<Tick, StreamError>::failure( ticked.error() );
			const StreamTickReport& told = ticked.value();
			return fx::Result<Tick, StreamError>::success(
				Tick{ told.activeZones, told.zonesActivated, told.zonesEvicted, told.assetsMounted, told.assetsEvicted,
					  told.assetBytesMounted, told.residentAssetBytes, told.defragBytesMoved, told.budgetPressure,
					  told.usedSafeZoneFastOut } );
		} )
		.answer( []( const World& world ) {
			Resident out{ world.engine.currentSafeTravelMarginCm(), world.engine.residentAssetCount(),
						  world.engine.assetRefCount( uuid( 40, 1 ) ), world.engine.memoryFootprint().totalZoneBytes, {} };
			for ( size_t i = 0; i < world.zones.size(); ++i )
				out.zones.push_back( { world.centers[i], world.engine.isZoneActive( world.zones[i] ),
									   world.engine.isZoneAssetsResident( world.zones[i] ) } );
			return out;
		} )
		// The engine test's flight at 160 m/s past two dozen tiles and a stop, which lets go of what was only looked
		// ahead for. Then a step back and forth over the edge at which the thirtieth tile is loaded: it is loaded once.
		.over( "cameraXCm", { { 0., 0. },		  { 6., 96000. },	  { 7., 96000. },	  { 7.5, 101900. },	 { 7.75, 102500. },
							  { 8., 101900. },	  { 8.25, 102500. }, { 8.5, 101900. },  { 8.75, 102500. }, { 9., 101900. },
							  { 9.25, 102500. }, { 9.5, 101900. },  { 9.75, 102500. }, { 10., 101900. } } )
		.over( "cameraVelXCmPerSec", { { 0., 16000. }, { 6., 16000. }, { 6., 0. } } )
		.during( 10., 60. );
} };

} // namespace
