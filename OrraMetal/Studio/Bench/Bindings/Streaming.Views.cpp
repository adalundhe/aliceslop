// Streaming: what is worth holding for a camera, by its lens, its turning and the room there is.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Streaming/ViewDependentStreamer.hpp"

#include <cmath>
#include <memory>
#include <numbers>
#include <span>
#include <vector>

using namespace engine::streaming;
namespace fx = engine::fx;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// A camera at eye height that looks along the ground, turned from +x by its yaw. A full-frame sensor of 24 mm.
struct Lens {
	float focalLengthMm = 24.f, yawDeg = 0.f, yawRateDegPerSec = 0.f, forwardSpeedCmPerSec = 0.f;
	simd_float3 eyeCm{ 0.f, 0.f, 200.f };
};

[[nodiscard]] StreamingViewDesc viewOf( const Lens& in ) {
	const simd_float3 forward{ std::cos( in.yawDeg * radians ), std::sin( in.yawDeg * radians ), 0.f };
	return StreamingViewBuilder::makePerspectiveView( in.eyeCm, in.eyeCm + forward * 10000.f, in.focalLengthMm, 24.f, 1920.f,
													  1080.f, 10.f, 2000000.f, kViewKindPrimary, 1.f,
													  forward * in.forwardSpeedCmPerSec,
													  { in.yawRateDegPerSec * radians, 0.f, 0.f } );
}

// --- Pages -------------------------------------------------------------------------------------------

// The pages of the engine's telephoto test: a pinned vista, twelve pages to the sides 250 m ahead, and four chains of
// three down the middle at 1.2 to 1.6 km, which only a long lens makes worth their bytes.
struct Scene {
	uint32_t pageMiB = 8;
	bool asyncLoadMode = false;
};

struct Paged {
	ViewDependentStreamer streamer;
	std::vector<simd_float3> centers;
};

// A ViewStreamTickReport, without how long the tick took.
struct Ticked {
	uint32_t evaluatedPages = 0, residentPageCount = 0, loadingPageCount = 0, pinnedPageCount = 0;
	uint32_t loadedCount = 0, evictedCount = 0, budgetReclaimEvictions = 0;
	uint64_t ioBytesScheduled = 0, residentBytes = 0, vramBudgetBytes = 0;
	uint32_t textureHintCount = 0, psoPrefetchCount = 0;
	ViewStreamerError error{};
	bool budgetConstrained = false;
};

struct Page {
	simd_float3 centerCm{};
	ViewPageState state{};
	PageUrgencyTier urgency{};
	float demandErrorPx = 0.f;
};

struct Pages {
	bool invariantsHold = false;
	std::vector<Page> pages;
};

// --- Cells -------------------------------------------------------------------------------------------

// The engine test's world of eight by eight cells of 1024 m, each with one placement of 6 MiB.
struct Partitioned {
	engine::world::WorldPartitionGrid grid;
	ViewDependentStreamer streamer;
};

struct Cell {
	simd_float3 boundsMinCm{};
	CellResidencyTier tier{};
	engine::world::StreamingRing isotropicRing{};
	uint64_t viewDependentBytes = 0, isotropicBytes = 0;
	bool inRearSafetyShell = false;
};

// A WorldPartitionViewEvalResult, with its counts by the tier they are of.
struct Tiers {
	uint32_t fullMeshletCells = 0, midDetailCells = 0, hlodFarCells = 0, vistaImpostorCells = 0, evictedCells = 0;
	uint32_t rearSafetyShellCells = 0;
	uint64_t viewDependentBytes = 0, isotropicRingBytes = 0;
	double memorySavingsPercent = 0.;
	std::vector<Cell> cells;
};

const orra::bench::Bound views{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Streaming/ViewDependentStreamer.hpp";
	bind.at( header, "Page residency by lens, turning and VRAM budget" )
		.config<ViewDependentStreamerConfig>()
		.input<Scene>()
		.input<Lens>()
		.limit( "pageMiB", 1, 64 )
		.limit( "focalLengthMm", 8., 800. )
		.limit( "yawDeg", -180., 180. )
		.limit( "yawRateDegPerSec", -720., 720. )
		.limit( "forwardSpeedCmPerSec", 0., 60000. )
		.limit( "eyeCm", -200000., 200000. )
		.make( []( const ViewDependentStreamerConfig& config,
				   const Scene& in ) -> fx::Result<std::unique_ptr<Paged>, ViewStreamerError> {
			using Made = fx::Result<std::unique_ptr<Paged>, ViewStreamerError>;
			auto made = std::make_unique<Paged>();
			if ( const auto ready = made->streamer.initialize( config, 1u ); !ready )
				return Made::failure( ready.error() );
			made->streamer.setAsyncLoadMode( in.asyncLoadMode );
			const uint32_t bytes = in.pageMiB << 20;
			const auto page = [&]( simd_float4 centerRadius, uint32_t parent, float errorCm, uint32_t byteSize, uint16_t lod,
								   uint16_t flags ) -> fx::Result<uint32_t, ViewStreamerError> {
				ViewPageDesc desc{};
				desc.centerRadius = centerRadius;
				desc.parentPageId = parent;
				desc.geometricErrorCm = errorCm;
				desc.byteSize = byteSize;
				desc.lodLevel = lod;
				desc.flags = flags;
				made->centers.push_back( centerRadius.xyz );
				return made->streamer.registerPage( desc );
			};
			if ( const auto root = page( simd_float4{ 0.f, 0.f, 0.f, 500000.f }, kViewInvalidParentPage, 500.f, bytes / 2, 3,
										 kViewPagePinnedRoot | kViewPageVistaImpostor );
				 !root )
				return Made::failure( root.error() );
			for ( int i = 0; i < 12; ++i ) {
				const float x = 22000.f + float( i / 2 ) * 3500.f, side = i % 2 ? -1.f : 1.f;
				if ( const auto each = page( simd_float4{ x, side * x * .55f, 0.f, 1500.f }, 0, 45.f, bytes, 1, kViewPageStaticGeometry ); !each )
					return Made::failure( each.error() );
			}
			for ( int chain = 0; chain < 4; ++chain ) {
				uint32_t parent = 0;
				for ( uint16_t depth = 0; depth < 3; ++depth ) {
					const auto each = page( simd_float4{ 120000.f + float( chain ) * 12000.f, float( chain - 1 ) * 200.f, 0.f, 800.f }, parent,
											52.f - float( depth ) * 4.f, bytes, uint16_t( 2 - depth ), kViewPageStaticGeometry );
					if ( !each )
						return Made::failure( each.error() );
					parent = each.value();
				}
			}
			if ( const auto ordered = made->streamer.finalizeHierarchy(); !ordered )
				return Made::failure( ordered.error() );
			return Made::success( std::move( made ) );
		} )
		.step( []( Paged& made, const Lens& in ) {
			const StreamingViewDesc view = viewOf( in );
			const ViewStreamTickReport told = made.streamer.tick( std::span( &view, 1 ) );
			return Ticked{ told.evaluatedPages,	 told.residentPageCount, told.loadingPageCount, told.pinnedPageCount,
						   told.loadedCount,	 told.evictedCount,		 told.budgetReclaimEvictions, told.ioBytesScheduled,
						   told.residentBytes,	 told.vramBudgetBytes,	 told.textureHintCount, told.psoPrefetchCount,
						   told.error,			 told.budgetConstrained };
		} )
		.answer( []( const Paged& made ) {
			Pages out{ made.streamer.verifyInvariants(), {} };
			for ( uint32_t i = 0; i < made.streamer.pageCount(); ++i ) {
				const uint32_t word = made.streamer.pageEffectiveDemandWord( i );
				out.pages.push_back( { made.centers[i], made.streamer.pageState( i ), PageUrgencyTier( viewPriorityTier( word ) ),
									   viewPriorityErrorPx( word ) } );
			}
			return out;
		} )
		// The engine's test: a 24 mm lens, a snap to 200 mm, and back.
		.over( "focalLengthMm", { { 0., 24. }, { 1., 24. }, { 1., 200. }, { 3., 200. }, { 3., 24. } } )
		.during( 5., 30. );

	bind.at( header, "Cell tiers by view against isotropic streaming rings", "World partition" )
		.also( "OrraMetal/Engine/World/WorldPartition.hpp" )
		.config<ViewDependentStreamerConfig>()
		.input<Lens>( [] {
			// The engine test's camera: fifteen metres into a cell, with a 50 mm lens.
			Lens start;
			start.focalLengthMm = 50.f;
			start.eyeCm = { 1500.f, 0.f, 200.f };
			return start;
		}() )
		.limit( "focalLengthMm", 8., 800. )
		.limit( "yawDeg", -180., 180. )
		.limit( "yawRateDegPerSec", -720., 720. )
		.limit( "forwardSpeedCmPerSec", 0., 60000. )
		.limit( "eyeCm", -400000., 400000. )
		.make( []( const ViewDependentStreamerConfig& config ) -> fx::Result<std::unique_ptr<Partitioned>, ViewStreamerError> {
			using Made = fx::Result<std::unique_ptr<Partitioned>, ViewStreamerError>;
			engine::world::WorldPartitionConfig world;
			world.cellSizeMeters = 1024;
			world.gridCellsX = world.gridCellsY = 8;
			world.worldOriginCm = { -409600.f, -409600.f, 0.f };
			auto made = std::make_unique<Partitioned>();
			made->grid.reset( world );
			for ( uint32_t y = 0; y < world.gridCellsY; ++y )
				for ( uint32_t x = 0; x < world.gridCellsX; ++x ) {
					engine::world::WorldPlacement placement;
					placement.placementId = uint64_t( y ) * world.gridCellsX + x + 1;
					placement.positionCm = { world.worldOriginCm.x + ( float( x ) + .5f ) * world.cellSizeCm(),
											 world.worldOriginCm.y + ( float( y ) + .5f ) * world.cellSizeCm(), 100.f };
					placement.textureFootprintBytes = 4ull << 20;
					placement.audioFootprintBytes = 512ull << 10;
					placement.giFootprintBytes = 1ull << 20;
					placement.dynamicReserveBytes = 512ull << 10;
					if ( !made->grid.addPlacement( placement ) )
						return Made::failure( ViewStreamerError::InvalidArgument );
				}
			made->grid.sortCellsDeterministically();
			if ( const auto ready = made->streamer.initialize( config, 1u ); !ready )
				return Made::failure( ready.error() );
			return Made::success( std::move( made ) );
		} )
		.answer( []( const Partitioned& made, const Lens& in ) {
			const StreamingViewDesc view = viewOf( in );
			const WorldPartitionViewEvalResult told = made.streamer.evaluateWorldPartitionCells( made.grid, std::span( &view, 1 ) );
			const auto count = [&]( CellResidencyTier tier ) { return told.tierCounts[size_t( tier )]; };
			Tiers out{ count( CellResidencyTier::FullMeshlet ), count( CellResidencyTier::MidDetail ), count( CellResidencyTier::HlodFar ),
					   count( CellResidencyTier::VistaImpostor ), count( CellResidencyTier::Evicted ), told.rearSafetyShellCells,
					   told.viewDependentBytes, told.isotropicRingBytes, told.memorySavingsPercent, {} };
			for ( const WorldPartitionCellEval& each : told.cells )
				out.cells.push_back( { made.grid.cells()[each.flatIndex].boundsMinCm(), each.tier, each.isotropicRing,
									   each.viewDependentBytes, each.isotropicBytes, each.inRearSafetyShell } );
			return out;
		} )
		.sweep( "focalLengthMm", 12., 400. );
} };

} // namespace
