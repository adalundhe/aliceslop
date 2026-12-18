// World: masonry, timber, iron and glass that crack, bend and come down when they are struck.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

using namespace engine::world::destruction;
namespace fx = engine::fx;

namespace {

// The engine's five structures, by the names of their builders. Each stands at the origin.
enum class Built { MasonryPillar, StoneArchway, TimberGallery, CastIronBalustrade, LeadedGlassWindow };

// Each as its builder makes it when nothing is said, but for the seed of its flaws.
[[nodiscard]] DestructibleStructure built( Built which, uint32_t flawSeed ) {
	switch ( which ) {
		case Built::MasonryPillar:
			return buildMasonryPillar( 1, {}, 60.f, 320.f, 8, flawSeed );
		case Built::TimberGallery:
			return buildTimberGallery( 1, {}, 300.f, 180.f, 240.f, flawSeed );
		case Built::CastIronBalustrade:
			return buildCastIronBalustrade( 1, {}, 240.f, 105.f, flawSeed );
		case Built::LeadedGlassWindow:
			return buildLeadedGlassWindow( 1, {}, 140.f, 190.f, 4, 5, flawSeed );
		default:
			return buildStoneArchway( 1, {}, 240.f, 220.f, 55.f, flawSeed );
	}
}

// A StructuralImpact, and what it lands on. The blow of the engine's own test: the right pier of the archway,
// in its second course.
struct Strike {
	Built structure = Built::StoneArchway;
	uint32_t flawSeed = 202;
	simd_float3 worldPosCm{ 120.f, 0.f, 137.5f }, normal{ -1.f, 0.f, 0.f }, impulseNs{ 1650.f, 0.f, 0.f };
	float energyJ = 1100.f, blastRadiusCm = 120.f;
	engine::combat::HitModality modality = engine::combat::HitModality::Blunt;
};

[[nodiscard]] StructuralImpact impactOf( const Strike& in ) {
	StructuralImpact out;
	out.worldPosCm = in.worldPosCm;
	out.normal = in.normal;
	out.impulseNs = in.impulseNs;
	out.energyJ = in.energyJ;
	out.blastRadiusCm = in.blastRadiusCm;
	out.modality = in.modality;
	return out;
}

// A DebrisDetachedEvent and a DestructionDustEvent, by what somebody would look at.
struct Island {
	simd_float3 worldPosCm{}, halfExtCm{}, linearVelMps{}, angularVelRadS{};
	float massKg = 0.f;
	StructuralMaterialKind material{};
	uint32_t lodTier = 0, cellCount = 0;
};
struct Dust {
	simd_float3 worldPosCm{};
	float fractureWorkJ = 0.f, plumeRadiusCm = 0.f, dustMassKg = 0.f, velocityMps = 0.f;
	StructuralMaterialKind material{};
	bool splinters = false;
	uint32_t particleBudgetHint = 0;
};

// What one blow did, as the engine sums it up, and what is left standing.
struct Broken {
	uint32_t brokenBonds = 0, yieldedBonds = 0, fatiguedBonds = 0, cantileverCollapseBonds = 0;
	uint32_t detachedCells = 0, droppedIslands = 0, droppedDustEvents = 0;
	float fractureWorkJ = 0.f, plasticWorkJ = 0.f, dustWorkJ = 0.f, debrisKineticJ = 0.f;
	bool breached = false;
	float openingAreaM2 = 0.f, shelterLossDelta = 0.f, gasVentilationDelta = 0.f, navPermeabilityDelta = 0.f;
	uint32_t intactCells = 0, intactBonds = 0;
	std::vector<Island> islands;
	std::vector<Dust> dust;
};

[[nodiscard]] Broken brokenOf( const FractureResult& from, const DestructibleStructure& left ) {
	Broken out;
	out.brokenBonds = from.brokenBonds;
	out.yieldedBonds = from.yieldedBonds;
	out.fatiguedBonds = from.fatiguedBonds;
	out.cantileverCollapseBonds = from.cantileverCollapseBonds;
	out.detachedCells = from.detachedCells;
	out.droppedIslands = from.droppedIslandCount;
	out.droppedDustEvents = from.droppedDustEventCount;
	out.fractureWorkJ = from.fractureWorkJ;
	out.plasticWorkJ = from.plasticWorkJ;
	out.dustWorkJ = from.dustWorkJ;
	out.debrisKineticJ = from.debrisKineticJ;
	out.breached = from.breached;
	out.openingAreaM2 = from.breachEvent.openingAreaM2;
	out.shelterLossDelta = from.breachEvent.shelterLossDelta;
	out.gasVentilationDelta = from.breachEvent.gasVentilationDelta;
	out.navPermeabilityDelta = from.breachEvent.navPermeabilityDelta;
	out.intactCells = left.intactCellCount();
	out.intactBonds = left.intactBondCount();
	for ( uint32_t i = 0; i < from.detachedIslandCount; ++i ) {
		const DebrisDetachedEvent& each = from.detachedIslands[i];
		out.islands.push_back( { { each.worldPosCm[0], each.worldPosCm[1], each.worldPosCm[2] },
								 { each.halfExtCm[0], each.halfExtCm[1], each.halfExtCm[2] },
								 { each.linearVelMps[0], each.linearVelMps[1], each.linearVelMps[2] },
								 { each.angularVelRadS[0], each.angularVelRadS[1], each.angularVelRadS[2] },
								 each.massKg, StructuralMaterialKind( each.materialKind ), each.lodTier, each.cellCount } );
	}
	for ( uint32_t i = 0; i < from.dustEventCount; ++i ) {
		const DestructionDustEvent& each = from.dustEvents[i];
		out.dust.push_back( { { each.worldPosCm[0], each.worldPosCm[1], each.worldPosCm[2] }, each.fractureWorkJ,
							  each.plumeRadiusCm, each.dustMassKg, each.velocityMps,
							  StructuralMaterialKind( each.materialKind ), each.isSplinter != 0, each.particleBudgetHint } );
	}
	return out;
}

// Every block where it was built: those that still stand, and those that have come off as bodies.
[[nodiscard]] orra::bench::Solids drawn( const DestructibleStructure& structure ) {
	orra::bench::Solids out;
	for ( uint32_t i = 0; i < structure.cellCount; ++i ) {
		const auto& cell = structure.cells[i];
		out.box( structure.toWorldPoint( cell.posCm() ), cell.halfCm(), { 0.f, 0.f, 0.f, 1.f }, !cell.intact() );
	}
	return out;
}

// A structure that is struck again and again, and what the last blow did to it.
struct Struck {
	DestructibleStructure structure;
	Broken last;
};

// The engine test's blows on the pillar: the same one, sixteen times at most, until a seam gives.
[[nodiscard]] Strike pillarBlow() {
	Strike out;
	out.structure = Built::MasonryPillar;
	out.flawSeed = 101;
	out.worldPosCm = { 0.f, 0.f, 140.f };
	out.impulseNs = { 340.f, 0.f, 0.f };
	out.energyJ = 60.f;
	return out;
}

const orra::bench::Bound destruction{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Destruction/DestructionSystem.hpp";
	bind.at( header, "Impact fracture, cantilever collapse and debris by energy" )
		.config<DestructionSystemConfig>()
		.input<Strike>()
		.limit( "worldPosCm", -400., 400. )
		.limit( "normal", -1., 1. )
		.limit( "impulseNs", -5000., 5000. )
		.limit( "energyJ", -100., 20000. )
		.limit( "blastRadiusCm", 0., 1000. )
		.make( []( const Strike& in ) { return built( in.structure, in.flawSeed ); } )
		// By value, a call has its own copy of the structure to break.
		.answer( []( DestructibleStructure structure, const Strike& in,
					 const DestructionSystemConfig& config ) -> fx::Result<Broken, DestructionError> {
			using Answer = fx::Result<Broken, DestructionError>;
			FractureResult told;
			const auto done = structure.applyImpactInto( impactOf( in ), told, config.style, config.debrisBudget );
			if ( !done )
				return Answer::failure( done.error() );
			return Answer::success( brokenOf( told, structure ) );
		} )
		.figure( []( DestructibleStructure structure, const Strike& in, const DestructionSystemConfig& config ) {
			FractureResult told;
			(void)structure.applyImpactInto( impactOf( in ), told, config.style, config.debrisBudget );
			return drawn( structure );
		} )
		.sweep( "energyJ", 0., 300. );

	// A blow a second, each on what the one before it left: six light ones that only tire the seams, then heavy ones.
	bind.at( header, "Fatigue, plastic yield and collapse under repeated blows", "Repeated blows" )
		.config<DestructionSystemConfig>()
		.input<Strike>( pillarBlow() )
		.limit( "worldPosCm", -400., 400. )
		.limit( "normal", -1., 1. )
		.limit( "impulseNs", -5000., 5000. )
		.limit( "energyJ", -100., 20000. )
		.limit( "blastRadiusCm", 0., 1000. )
		.make( []( const Strike& in ) { return Struck{ built( in.structure, in.flawSeed ), {} }; } )
		.step( []( Struck& struck, const Strike& in, const DestructionSystemConfig& config ) {
			FractureResult told;
			const auto done = struck.structure.applyImpactInto( impactOf( in ), told, config.style, config.debrisBudget );
			if ( !done )
				throw std::runtime_error( orra::bench::detail::worded( done.error() ) );
			struck.last = brokenOf( told, struck.structure );
		} )
		.answer( []( const Struck& struck ) { return struck.last; } )
		.figure( []( const Struck& struck ) { return drawn( struck.structure ); } )
		.over( "energyJ", { { 0., 5. }, { 6., 5. }, { 6., 60. } } )
		.during( 16., 1. );
} };

} // namespace
