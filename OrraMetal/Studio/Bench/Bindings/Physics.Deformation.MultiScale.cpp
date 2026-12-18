// Physics: dents and cuts in things, and ground that keeps its tracks when it is left behind.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using namespace engine::physics::deformation::multiscale;

namespace {

// --- SurfaceDentGouge ------------------------------------------------------------------------------------

// A blow square to a flat face, its cut running along x. The engine's own test: a sword slash of 380 J, 55 by
// 3.2 mm, on a steel shield. A strike after the first falls in the same cut and starts from the stratum the one
// before laid open, as the test's second slash on an oak door does.
struct Strike {
	float impactEnergyJ = 380.f;
	float gougeLengthMm = 55.f, gougeWidthMm = 3.2f;
	SurfaceDentArchetype archetype = DentArchetypeSteelArmor;
	SurfaceDentShape shape = DentShapeSwordGouge;
	uint32_t strikes = 1;
};

// What the field gives in the middle of the cut, and across it.
struct Gouge {
	float heightMm = 0.f, exposedStratumMm = 0.f, plasticStrain01 = 0.f, stressConcentrationKt = 0.f;
	uint32_t stampCount = 0;
	// From a centimetre on one side of the cut to a centimetre on the other, every tenth of a millimetre.
	std::vector<float> heightAcrossMm, exposedStratumAcrossMm;
};

constexpr uint32_t acrossSamples = 201;
constexpr float acrossFirstCm = -1.f, acrossStepCm = .01f;

// A point of the face, which looks up along z, so far across the cut.
[[nodiscard]] SurfaceDentQueryInput faceAt( float acrossCm ) {
	return { DentF4{ 0.f, acrossCm, 0.f, 0.f }, DentF4{ 0.f, 0.f, 1.f, 0.f } };
}

// --- NestedDeformationClipmap ----------------------------------------------------------------------------

// Where the anchor of the three windows was, and where it goes. The engine's test walks 100 m away along x.
struct Move {
	simd_float2 fromCm{ 120.f, 80.f }, toCm{ 10120.f, 80.f };
};

// What one window does about it, in tiles of 16 by 16 cells.
struct WindowMove {
	uint32_t tilesToEvict = 0, tilesToRestore = 0;
	int32_t newOriginTileX = 0, newOriginTileY = 0;
};

// The windows finest first, of 1.5, 6 and 24 cm cells by default, and what all three hold on the GPU.
struct Scroll {
	WindowMove micro, mid, macro;
	uint64_t residentVramBytes = 0;
};

// Where the anchor is: it runs out along x and comes back.
struct Anchor {
	simd_float2 anchorCm{ 120.f, 80.f };
};

// What every tile of the finest window held when the anchor left it: how many of its 256 cells were pressed,
// how deep, and how high the rim of each stands.
struct Ground {
	uint32_t pressedCells = 64;
	float plasticDepthMm = 12.f, rimHeightMm = 3.f;
};

struct Trail {
	NestedDeformationClipmapSystem system;
	float restoredDepthMm = 0.f, restoredRimMm = 0.f;
};

// What the finest window did in this step, and what the page cache holds after it.
struct Kept {
	uint32_t tilesEvicted = 0, tilesRestored = 0;
	PersistentCacheStats cache{};
	// The first cell of the last tile that came back from the cache.
	float restoredDepthMm = 0.f, restoredRimMm = 0.f;
};

[[nodiscard]] WindowMove moved( const CascadeScrollPlan& plan ) {
	return { uint32_t( plan.tilesToEvict.size() ), uint32_t( plan.tilesToRestore.size() ), plan.newOriginTileX,
			 plan.newOriginTileY };
}

const orra::bench::Bound deformation{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp",
			 "Dent depth, rim heave, exposed stratum and notch K_t" )
		.config<SurfaceDentGougeConfig>()
		.input<Strike>()
		.limit( "impactEnergyJ", 0., 10000. )
		.limit( "gougeLengthMm", 1., 1000. )
		.limit( "gougeWidthMm", .5, 200. )
		.limit( "strikes", 1, 64 )
		.answer( []( const SurfaceDentGougeConfig& config, const Strike& in ) {
			ObjectSurfaceDentField field( config );
			float stratumMm = 0.f;
			for ( uint32_t i = 0; i < in.strikes; ++i ) {
				(void)field.recordStrike( DentF3{ 0.f, 0.f, 0.f }, DentF3{ 0.f, 0.f, 1.f }, DentF3{ 1.f, 0.f, 0.f },
										  in.impactEnergyJ, in.gougeLengthMm, in.gougeWidthMm, in.archetype, in.shape,
										  stratumMm );
				stratumMm = field.evaluatePointCpu( faceAt( 0.f ) ).perturbedNormalAndStratumMm.w;
			}
			const SurfaceDentEvalOutput middle = field.evaluatePointCpu( faceAt( 0.f ) );
			Gouge out{ middle.displacedPosLocalAndHeightMm.w,
					   middle.perturbedNormalAndStratumMm.w,
					   middle.strainKtRimDent.x,
					   middle.strainKtRimDent.y,
					   field.stampCount(),
					   {},
					   {} };
			std::vector<SurfaceDentQueryInput> across( acrossSamples );
			for ( uint32_t i = 0; i < acrossSamples; ++i )
				across[i] = faceAt( acrossFirstCm + acrossStepCm * float( i ) );
			std::vector<SurfaceDentEvalOutput> seen( acrossSamples );
			field.evaluateBatchCpu( across, seen );
			for ( const SurfaceDentEvalOutput& each : seen ) {
				out.heightAcrossMm.push_back( each.displacedPosLocalAndHeightMm.w );
				out.exposedStratumAcrossMm.push_back( each.perturbedNormalAndStratumMm.w );
			}
			return out;
		} )
		.line( "heightAcrossMm", "acrossCm", -1., 1. )
		.line( "exposedStratumAcrossMm", "acrossCm", -1., 1. )
		.sweep( "impactEnergyJ", 0., 1000. );

	bind.at( "OrraMetal/Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp",
			 "Tiles evicted and restored as the cascade windows scroll" )
		.config<NestedDeformationClipmapConfig>()
		.input<Move>()
		.limit( "fromCm", -1.e6, 1.e6 )
		.limit( "toCm", -1.e6, 1.e6 )
		.answer( []( const NestedDeformationClipmapConfig& config, const Move& in ) {
			NestedDeformationClipmapSystem system( config, in.fromCm );
			const auto plans = system.updateAnchor( in.toCm );
			return Scroll{ moved( plans[0] ), moved( plans[1] ), moved( plans[2] ),
						   NestedDeformationClipmapSystem::residentVramBytes() };
		} )
		.sweep( "toCm.x", 120., 20120. );

	bind.at( "OrraMetal/Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp",
			 "Persistent page cache over a run out and back", "Pages" )
		.config<NestedDeformationClipmapConfig>()
		.input<Anchor>()
		.input<Ground>()
		.limit( "anchorCm", -1.e6, 1.e6 )
		.limit( "pressedCells", 0, 256 )
		.limit( "plasticDepthMm", 0., 600. )
		.limit( "rimHeightMm", 0., 600. )
		.make( []( const NestedDeformationClipmapConfig& config, const Anchor& in ) {
			return std::make_unique<Trail>( Trail{ NestedDeformationClipmapSystem( config, in.anchorCm ), 0.f, 0.f } );
		} )
		// Every tile the finest window leaves goes to the cache, and every one it comes back to is asked of it, as
		// the engine's test does between its GPU's eviction and restoration of the tiles.
		.step( []( Trail& trail, const Anchor& in, const Ground& ground ) {
			const auto plans = trail.system.updateAnchor( in.anchorCm );
			const CascadeScrollPlan& micro = plans[0];
			std::array<PackedDeformCell, kNestedTileCells> left{}, back{};
			std::fill_n( left.begin(), std::min( ground.pressedCells, kNestedTileCells ),
						 packDeformCell( NdefF4{ ground.plasticDepthMm, 0.f, 0.f, 0.f },
										 NdefF4{ ground.rimHeightMm, 0.f, 0.f, 0.f } ) );
			for ( const PersistentTileKey& key : micro.tilesToEvict )
				(void)trail.system.pageCache().storeTile( key, left );
			for ( const PersistentTileKey& key : micro.tilesToRestore ) {
				if ( trail.system.pageCache().restoreTile( key, back ) ) {
					NdefF4 state{}, aux{};
					unpackDeformCell( back[0], state, aux );
					trail.restoredDepthMm = state.x;
					trail.restoredRimMm = aux.x;
				}
			}
			return Kept{ uint32_t( micro.tilesToEvict.size() ), uint32_t( micro.tilesToRestore.size() ),
						 trail.system.pageCache().stats(), trail.restoredDepthMm, trail.restoredRimMm };
		} )
		// Ninety metres out at a run, and back.
		.over( "anchorCm.x", { { 0., 120. }, { 15., 9120. }, { 30., 120. } } )
		.during( 30., 20. );
} };

} // namespace
