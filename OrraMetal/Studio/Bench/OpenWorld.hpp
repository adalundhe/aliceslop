#pragma once

// Open-world terrain layers, river hydraulics around obstacles, desire-path wear
// and Whittaker ecological biome / ecotone composition.

#include "Bench.hpp"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp"
#include "Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp"
#undef ORRA_OW_CONST
#undef ORRA_OW_INIT
#undef ORRA_OW_THREAD
#undef ORRA_OW_DEV_PTR
#undef ORRA_OW_NOEXCEPT
#undef ORRA_OW_NODISCARD
#include "Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp"
#undef ORRA_OW_CONST
#undef ORRA_OW_INIT
#undef ORRA_OW_DEV_PTR
#undef ORRA_OW_NOEXCEPT
#undef ORRA_OW_NODISCARD
#include "Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

class OpenWorldLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "openworld", "Open world",
				 "non-destructive landscape layers, river hydraulics around obstacles, desire-path wear "
				 "and biome ecotone resolution.",
				 "OrraMetal/Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "dischargeM3S", discharge_, 1., 250., "River volumetric discharge in cubic metres a second." );
		knobs.number( "obstacleRadiusM", obstacleRadius_, .5, 8., "Bridge pier obstacle radius in the river." );
		knobs.number( "traversalLoadKg", traversalLoad_, 20., 600.,
					  "Agent or cart mass in kilograms stamped onto the desire path." );
		knobs.number( "altitudeM", altitudeM_, 0., 2600., "Query altitude in metres for Whittaker biome resolution." );
		knobs.number( "moistureMmYr", moistureMmYr_, 100., 3500.,
					  "Annual precipitation in millimetres a year for biome weighting." );
		knobs.number( "stampHeightM", stampHeight_, -15., 25.,
					  "Height delta of the non-destructive mesa landscape stamp." );
		knobs.number( "rainRateMmHr", rainRate_, 0., 50.,
					  "Rainfall rate feeding soil moisture during desire-path steps." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		rebuildDynamicInputs();
		evaluateAll();
	}

	void results( Json& out ) const override {
		Json charts = Json::array()
						  .push( chart( "Terrain height profile", "Metres east", "Elevation m",
										{ terrainCurve_ } ) )
						  .push( chart( "River flow past bridge pier", "Metres downstream", "Speed / Depth",
										{ riverSpeedCurve_, riverDepthCurve_ } ) )
						  .push( chart( "Desire path across trail", "Metres across", "Fraction",
										{ wearCurve_, vegCurve_ } ) )
						  .push( chart( "Biome and ecotone with altitude", "Altitude m", "Weight",
										{ biomePrimaryCurve_, biomeEcotoneCurve_ } ) );

		const auto centerCell = desire_.sampleAtWorldXY( 0.f, 0.f );
		out.set( "simDays", rounded( desire_.currentDay(), 100. ) )
			.set( "terrainCenterHeightM", rounded( terrainCenterH_, 100. ) )
			.set( "terrainPeakHeightM", rounded( terrainPeakH_, 100. ) )
			.set( "dirtyTileCount", landscape_.dirtyTileCount() )
			.set( "riverApproachSpeedMps", rounded( approachSpeed_, 100. ) )
			.set( "riverFlankSpeedMps", rounded( flankSpeed_, 100. ) )
			.set( "riverWakeSpeedMps", rounded( wakeSpeed_, 100. ) )
			.set( "riverCenterDepthM", rounded( centerDepth_, 100. ) )
			.set( "riverWakeFoam", rounded( wakeFoam_, 1000. ) )
			.set( "desireCenterWear", rounded( centerCell.traversalWear01, 1000. ) )
			.set( "desireRutDepthCm", rounded( double( centerCell.rutDepthM ) * 100., 100. ) )
			.set( "desireTraction", rounded( centerCell.tractionMultiplier, 1000. ) )
			.set( "desireSteps", centerCell.cumulativeSteps )
			.set( "desireSurface", surfaceName( centerCell.footstepSurfaceTag ) )
			.set( "primaryBiome", biomeName( biomePoint_.primaryBiomeId ) )
			.set( "secondaryBiome", biomeName( biomePoint_.secondaryBiomeId ) )
			.set( "primaryBiomeWeight", rounded( biomePoint_.primaryWeight01, 1000. ) )
			.set( "secondaryBiomeWeight", rounded( biomePoint_.secondaryWeight01, 1000. ) )
			.set( "ecotoneBlend", rounded( biomePoint_.ecotoneBlend01, 1000. ) )
			.set( "inEcotone", biome_.isInEcotone( biomePoint_ ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", planFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".step", "Advances hydrology swash and desire-path vegetation regrowth.", Access::Write,
			schema::object( { { "days", from( schema::number( .05, 30., "Days to advance." ), .5 ), false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const float days = float( params.at( "days" ).number( .5 ) );
				hydro_.step( days * 60.f );
				(void)desire_.stepRegrowthCpu( days, float( rainRate_ ) );
				evaluateAll();
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".stampFootstep", "Stamps footsteps or wheels along the desire-path corridor.",
			Access::Write,
			schema::object(
				{ { "steps", from( schema::integer( 1, 64, "How many traversal stamps to apply." ), 8 ),
					false },
				  { "xM", from( schema::number( -24., 24., "Centre X position along the corridor." ), 0. ),
					false },
				  { "kind",
					schema::choice( { "foot", "hoof", "wheel", "cart" }, "Type of traveller leaving wear." ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				namespace ow = ::engine::world::openworld;
				const int64_t count = params.at( "steps" ).integer( 8 );
				const float cx = float( params.at( "xM" ).number( 0. ) );
				const std::string_view kWord = params.at( "kind" ).string();
				const ow::TraversalStampKind kind =
					kWord == "hoof"	   ? ow::kStampHoof
					: kWord == "wheel" ? ow::kStampWheel
					: kWord == "cart"  ? ow::kStampCart
									   : ow::kStampFoot;
				const float radius = kind == ow::kStampCart ? 1.1f : kind == ow::kStampWheel ? 0.85f : 0.65f;
				const float wet = float( std::clamp( rainRate_ / 25., 0., 1. ) );
				for ( int64_t i = 0; i < count; ++i ) {
					const float offset = float( i - count / 2 ) * 0.45f;
					(void)desire_.enqueueTraversalStamp( ow::makeTraversalStamp(
						cx + offset, 0.f, radius, float( traversalLoad_ ), 2.6f, wet, kind ) );
				}
				(void)desire_.applyPendingTraversalsCpu( true );
				evaluateAll();
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets terrain layers, river network, desire paths and biomes.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using Landscape = ::engine::world::openworld::LandscapeLayerStackEngine;
	using Hydrology = ::engine::world::openworld::HydrologicalWaterSystem;
	using DesirePaths = ::engine::world::openworld::LivingWorldDesirePathAndCampEngine;
	using BiomeDir = ::engine::world::openworld::OpenWorldCraftingDirector;

	[[nodiscard]] static const char* surfaceName( uint32_t tag ) noexcept {
		namespace ow = ::engine::world::openworld;
		switch ( tag ) {
			case ow::kSurfGrass:
				return "grass";
			case ow::kSurfPackedDirt:
				return "packed dirt";
			case ow::kSurfWornPath:
				return "worn trail";
			case ow::kSurfMud:
				return "mud";
			default:
				return "ground";
		}
	}

	[[nodiscard]] static const char* biomeName( uint32_t id ) noexcept {
		switch ( id ) {
			case 1u:
				return "Riverine Wetland";
			case 2u:
				return "Temperate Forest";
			case 3u:
				return "Alpine Meadow";
			case 4u:
				return "High Crag Tundra";
			default:
				return "Grassland";
		}
	}

	void reset() {
		namespace ow = ::engine::world::openworld;

		ow::LandscapeLayersAndTerrainMeshBlendConfig lcfg{};
		lcfg.budgets.tileRes = 16u;
		lcfg.budgets.worldTilesX = 4u;
		lcfg.budgets.worldTilesY = 4u;
		lcfg.worldLayout.worldOriginXM = -128.f;
		lcfg.worldLayout.worldOriginYM = -128.f;
		lcfg.worldLayout.tileSpanM = 64.f;
		lcfg.worldLayout.baseElevationM = 12.f;
		lcfg.worldLayout.baseNoiseAmpM = 14.f;
		landscape_.configure( lcfg );
		layers_ = landscape_.initDefaultOrderedStack();

		ow::LandscapeStampGpu mesa{};
		mesa.worldCenterX = 0.f;
		mesa.worldCenterY = 0.f;
		mesa.radiusM = 28.f;
		mesa.falloffWidthM = 12.f;
		mesa.heightDeltaM = float( stampHeight_ );
		mesa.layerIndex = layers_.stampsLayerId;
		mesa.blendOp = ow::kBlendAdd;
		mesa.shapeKind = ow::kShapeMesaTerrace;
		mesa.shapeParam = 3.f;
		mesaStampId_ = landscape_.addStamp( mesa );

		ow::WorldDataLayersOfpaConfig dcfg{};
		dcfg.desirePath.gridDim = 32u;
		dcfg.desirePath.worldOriginX = -32.f;
		dcfg.desirePath.worldOriginY = -32.f;
		dcfg.desirePath.worldSpanM = 64.f;
		desire_.init( dcfg );
		// Seed a lightly travelled path along y = 0 so initial wear curve shows a recognizable trail.
		for ( int i = -12; i <= 12; ++i )
			(void)desire_.enqueueTraversalStamp(
				ow::makeTraversalStamp( float( i ) * 1.5f, 0.f, 0.9f, float( traversalLoad_ ), 2.4f, 0.f ) );
		(void)desire_.applyPendingTraversalsCpu( true );

		ow::OpenWorldCraftingConfig bcfg{};
		bcfg.budgets.maxBiomeDefinitions = 16u;
		bcfg.budgets.maxBiomeGridSamples = 256u;
		bcfg.budgets.maxHeightfieldWidth = 16u;
		bcfg.budgets.maxHeightfieldHeight = 16u;
		biome_.init( bcfg );
		registerBiomes();

		initialized_ = true;
		rebuildDynamicInputs();
		evaluateAll();
	}

	void registerBiomes() {
		namespace ow = ::engine::world::openworld;
		auto makeRule = []( uint32_t id, float altMin, float altMax, float tMin, float tMax, float pMin,
							float pMax, float softness, float prio ) {
			ow::BiomeRuleProfileGpu r{};
			r.biomeId = id;
			r.altMinM = altMin;
			r.altMaxM = altMax;
			r.slopeMaxRad = 1.25f;
			r.tempMinK = tMin;
			r.tempMaxK = tMax;
			r.precipMinMmYr = pMin;
			r.precipMaxMmYr = pMax;
			r.ecotoneSoftness = softness;
			r.priority = prio;
			r.flags = ow::kBiomeFlagActive;
			return r;
		};
		(void)biome_.registerBiomeRule( makeRule( 1u, -20.f, 350.f, 276.f, 305.f, 1100.f, 4000.f, 1.4f, 1.1f ) );
		(void)biome_.registerBiomeRule( makeRule( 2u, 120.f, 1250.f, 272.f, 298.f, 650.f, 2800.f, 1.2f, 1.0f ) );
		(void)biome_.registerBiomeRule( makeRule( 3u, 950.f, 1950.f, 264.f, 288.f, 400.f, 2200.f, 1.3f, 1.05f ) );
		(void)biome_.registerBiomeRule( makeRule( 4u, 1650.f, 3500.f, 245.f, 278.f, 150.f, 2000.f, 1.2f, 1.1f ) );
	}

	void rebuildDynamicInputs() {
		namespace ow = ::engine::world::openworld;

		// Update mesa stamp height non-destructively.
		ow::LandscapeStampGpu mesa{};
		mesa.worldCenterX = 0.f;
		mesa.worldCenterY = 0.f;
		mesa.radiusM = 28.f;
		mesa.falloffWidthM = 12.f;
		mesa.heightDeltaM = float( stampHeight_ );
		mesa.layerIndex = layers_.stampsLayerId;
		mesa.blendOp = ow::kBlendAdd;
		mesa.shapeKind = ow::kShapeMesaTerrace;
		mesa.shapeParam = 3.f;
		(void)landscape_.updateStamp( mesaStampId_, mesa );

		// Rebuild river network with updated discharge and pier obstacle radius.
		ow::HydrologicalWaterConfig hcfg{};
		hcfg.budgets.flowmapGridDim = 32u;
		hcfg.budgets.maxRiverNodes = 32u;
		hcfg.budgets.maxObstacles = 16u;
		hcfg.worldBounds.worldOriginX = -64.f;
		hcfg.worldBounds.worldOriginY = -64.f;
		hcfg.worldBounds.worldSpanM = 128.f;
		hcfg.worldBounds.enableOceanCoast = false;
		hydro_.configure( hcfg );
		hydro_.setTerrainFromHeightFunc( []( float, float y ) {
			// Gentle U-shaped valley floor along y = 0.
			return 0.015f * y * y;
		} );

		const uint32_t spline = hydro_.beginRiverSpline();
		const auto addNode = [&]( float x, float z, float width, float depth, float q ) {
			ow::RiverNodeGpu n{};
			n.worldPosM = ow::HydroVec3{ x, 0.f, z };
			n.widthM = width;
			n.bedDepthM = depth;
			n.dischargeM3S = q;
			n.splineId = spline;
			n.bodyKind = ow::kWaterRiver;
			n.flags = ow::kRiverNodeFlagActive;
			return hydro_.addRiverNode( n );
		};
		const float q = float( discharge_ );
		const uint32_t n0 = addNode( -52.f, 3.8f, 18.f, 2.2f, q );
		const uint32_t n1 = addNode( -16.f, 3.2f, 18.f, 2.2f, 0.f );
		const uint32_t n2 = addNode( 18.f, 2.5f, 18.f, 2.2f, 0.f );
		const uint32_t n3 = addNode( 52.f, 1.8f, 18.f, 2.2f, 0.f );
		(void)hydro_.connectRiverNodes( n0, n1 );
		(void)hydro_.connectRiverNodes( n1, n2 );
		(void)hydro_.connectRiverNodes( n2, n3 );

		ow::FlowObstacleGpu pier{};
		pier.centerXY = ow::HydroVec2{ 0.f, 0.f };
		pier.radiusM = float( obstacleRadius_ );
		pier.heightM = 5.f;
		pier.obstacleKind = ow::kObsBridgePier;
		pier.flags = ow::kObstacleFlagActive | ow::kObstacleFlagEmergent;
		(void)hydro_.addFlowObstacle( pier );

		hydro_.solveNetwork();
		hydro_.bakeAllCpu();
	}

	void evaluateAll() {
		namespace ow = ::engine::world::openworld;

		// 1. Terrain elevation profile along x in [-80, 80] m.
		terrainCurve_ = Curve{ "Terrain height", {}, "first" };
		terrainPeakH_ = -1.e6;
		terrainCenterH_ = double( landscape_.samplePointHeightAndSdfCpu( 0.f, 0.f, 0.f ).heightM );
		for ( int i = -32; i <= 32; ++i ) {
			const float x = float( i ) * 2.5f;
			const auto s = landscape_.samplePointHeightAndSdfCpu( x, 0.f, 0.f );
			terrainCurve_.points.push_back( { double( x ), double( s.heightM ) } );
			terrainPeakH_ = std::max( terrainPeakH_, double( s.heightM ) );
		}

		// 2. River flow velocity & depth profile past the pier (x in [-24, 32] m along y = 0.5 m).
		riverSpeedCurve_ = Curve{ "Flow speed (m/s)", {}, "first" };
		riverDepthCurve_ = Curve{ "Water depth (m)", {}, "third" };
		for ( int i = -24; i <= 32; i += 2 ) {
			const float x = float( i );
			const auto cell = hydro_.evaluateAnalyticalFlowAtWorldXY( x, 0.5f );
			const double spd = std::hypot( double( cell.velocityXY.x ), double( cell.velocityXY.y ) );
			riverSpeedCurve_.points.push_back( { double( x ), spd } );
			riverDepthCurve_.points.push_back( { double( x ), double( cell.waterDepthM ) } );
		}
		const auto approach = hydro_.evaluateAnalyticalFlowAtWorldXY( -22.f, 0.f );
		const auto flank = hydro_.evaluateAnalyticalFlowAtWorldXY( 0.f, float( obstacleRadius_ + 1.4 ) );
		const auto wake = hydro_.evaluateAnalyticalFlowAtWorldXY( float( obstacleRadius_ * 2.5 ), 0.f );
		approachSpeed_ = std::hypot( double( approach.velocityXY.x ), double( approach.velocityXY.y ) );
		flankSpeed_ = std::hypot( double( flank.velocityXY.x ), double( flank.velocityXY.y ) );
		wakeSpeed_ = std::hypot( double( wake.velocityXY.x ), double( wake.velocityXY.y ) );
		centerDepth_ = double( approach.waterDepthM );
		wakeFoam_ = double( wake.foamWhitewater01 );

		// 3. Desire-path cross-section across y in [-10, 10] m at x = 0.
		wearCurve_ = Curve{ "Traversal wear", {}, "first" };
		vegCurve_ = Curve{ "Vegetation cover", {}, "green" };
		for ( int i = -10; i <= 10; ++i ) {
			const float y = float( i );
			const auto c = desire_.sampleAtWorldXY( 0.f, y );
			wearCurve_.points.push_back( { double( y ), double( c.traversalWear01 ) } );
			vegCurve_.points.push_back( { double( y ), double( c.vegetationRecovery01 ) } );
		}

		// 4. Whittaker biome & ecotone weights vs altitude 0..2400 m.
		auto evalAtAlt = [this]( double alt ) {
			ow::BiomeTerrainSampleGpu s{};
			s.worldPosM = ow::OpenWorldVec3{ 0.f, 0.f, float( alt ) };
			s.slopeRad = 0.12f;
			s.temperatureK = float( std::clamp( 291.15 - 0.0065 * alt, 245., 310. ) );
			s.precipMmYr = float( moistureMmYr_ );
			s.soilDepthM = float( std::clamp( 1.2 - alt / 2600., 0.15, 1.5 ) );
			s.waterDistM = float( alt < 200. ? 15. : 220. );
			s.roadDistM = 120.f;
			return biome_.resolveBiomeSingleCpu( s );
		};
		biomePoint_ = evalAtAlt( altitudeM_ );
		biomePrimaryCurve_ = Curve{ "Primary weight", {}, "first" };
		biomeEcotoneCurve_ = Curve{ "Ecotone blend", {}, "second" };
		for ( int i = 0; i <= 24; ++i ) {
			const double alt = double( i ) * 100.;
			const auto r = evalAtAlt( alt );
			biomePrimaryCurve_.points.push_back( { alt, double( r.primaryWeight01 ) } );
			biomeEcotoneCurve_.points.push_back( { alt, double( r.ecotoneBlend01 ) } );
		}
	}

	[[nodiscard]] Json planFigure() const {
		Figure fig( "m" );
		fig.box( "ground", { -52., -24. }, { 52., 24. } );
		fig.box( "glass", { -52., -9. }, { 52., 9. }, "River" );
		// Draw circular pier polygon.
		std::vector<Point> pierPoly;
		for ( int i = 0; i <= 16; ++i ) {
			const double a = 2. * M_PI * double( i ) / 16.;
			pierPoly.push_back( { obstacleRadius_ * std::cos( a ), obstacleRadius_ * std::sin( a ) } );
		}
		fig.area( "solid", pierPoly, "Bridge pier" );
		fig.line( "fourth", { { -24., 16. }, { 24., 16. } }, "Desire path" );
		fig.dot( "first", { -22., 0. }, "Approach" )
			.dot( "second", { 0., obstacleRadius_ + 1.4 }, "Flank" )
			.dot( "third", { obstacleRadius_ * 2.5, 0. }, "Wake" );
		return std::move( fig ).json();
	}

	double discharge_ = 28., obstacleRadius_ = 2.5, traversalLoad_ = 85., altitudeM_ = 650.,
		   moistureMmYr_ = 1200., stampHeight_ = 8., rainRate_ = 2.;
	bool initialized_ = false;
	uint32_t mesaStampId_ = 0u;
	::engine::world::openworld::DefaultLandscapeLayerIds layers_{};

	Landscape landscape_;
	Hydrology hydro_;
	DesirePaths desire_;
	BiomeDir biome_;

	Curve terrainCurve_{ "Terrain height", {} };
	Curve riverSpeedCurve_{ "Flow speed (m/s)", {} };
	Curve riverDepthCurve_{ "Water depth (m)", {} };
	Curve wearCurve_{ "Traversal wear", {} };
	Curve vegCurve_{ "Vegetation cover", {} };
	Curve biomePrimaryCurve_{ "Primary weight", {} };
	Curve biomeEcotoneCurve_{ "Ecotone blend", {} };
	double terrainCenterH_ = 0., terrainPeakH_ = 0.;
	double approachSpeed_ = 0., flankSpeed_ = 0., wakeSpeed_ = 0., centerDepth_ = 0., wakeFoam_ = 0.;
	::engine::world::openworld::BiomeResolveResultGpu biomePoint_{};
};

} // namespace orra::bench
