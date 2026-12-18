#pragma once

// Interactive vegetation and foliage: Pivot-Painter multi-level canopy sway and snow droop,
// spring-damper grass trampling and recovery, Rothermel wildfire propagation and botanical SSS.

#include "Bench.hpp"
#include "Engine/World/Foliage/FoliageAndVegetationEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class FoliageLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "foliage", "Foliage and fire",
				 "hierarchical Pivot-Painter wind sway, snow droop, spring-damper grass trampling, "
				 "Rothermel wildfire ignition/spread and botanical backlit SSS.",
				 "OrraMetal/Engine/World/Foliage/FoliageAndVegetationEngine.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "windSpeedMps", windSpeed_, 0., 35., "Steady horizontal wind speed in metres a second." );
		knobs.number( "gustStrength", gustStrength_, 0., 2., "Harmonic wind gust turbulence amplitude." );
		knobs.number( "soilMoisture", moisture_, 0., 1.,
					  "Fuel and soil moisture controlling Rothermel fire damping." );
		knobs.number( "trampleForce", trampleForce_, 0., 1.,
					  "Crush intensity applied when trampling meadow underbrush." );
		knobs.number( "ignitionTempK", ignitionTempK_, 400., 1300.,
					  "Thermal ignition temperature in Kelvin applied on ignite." );
		knobs.number( "snowLoadKgM2", snowLoad_, 0., 40., "Canopy snow load in kg/m^2 causing branch droop." );
		knobs.number( "leafThicknessMm", leafThicknessMm_, .1, 2.,
					  "Leaf blade thickness in millimetres for Beer-Lambert chlorophyll SSS." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		applyEnvironment();
		evaluateAll();
	}

	void results( Json& out ) const override {
		Json charts =
			Json::array()
				.push( chart( "Canopy sway vs wind speed", "Wind m/s", "Deg / cm",
							  { windBendCurve_, windDeflectCurve_ } ) )
				.push( chart( "Trample and wildfire across meadow", "Metres east", "Fraction",
							  { trampleCurve_, charCurve_, fuelCurve_ } ) )
				.push( chart( "Botanical backlit SSS vs leaf thickness", "Leaf thickness mm", "Transmittance",
							  { sssRCurve_, sssGCurve_, sssBCurve_ } ) );

		const uint32_t mid = sys_.gridDim() / 2u;
		const auto& cell = sys_.cellAt( mid, mid );
		const auto& fire = sys_.fireEnvAt( mid, mid );
		uint32_t burningCells = 0u;
		for ( const auto& f : sys_.fireEnvCells() )
			if ( f.burnIntensity01 > 0.05f )
				++burningCells;

		out.set( "simTimeSec", rounded( sys_.timeSec(), 100. ) )
			.set( "canopyTipDeflectionCm", rounded( tipDeflectM_ * 100., 100. ) )
			.set( "canopyBendDeg", rounded( canopyBendDeg_, 100. ) )
			.set( "snowDroopDeg", rounded( snowDroopDeg_, 100. ) )
			.set( "centerTrampleBend", rounded( cell.bendMagnitude01, 1000. ) )
			.set( "centerPermanentCrush", rounded( cell.crushPermanent01, 1000. ) )
			.set( "centerTempK", rounded( cell.temperatureK, 10. ) )
			.set( "centerCharFraction", rounded( cell.scorchChar01, 1000. ) )
			.set( "centerFuelRemaining", rounded( fire.fuelRemaining01, 1000. ) )
			.set( "centerBurnIntensity", rounded( fire.burnIntensity01, 1000. ) )
			.set( "burningCells", burningCells )
			.set( "sssBacklitR", rounded( centerShade_.backlitSssR, 1000. ) )
			.set( "sssBacklitG", rounded( centerShade_.backlitSssG, 1000. ) )
			.set( "sssBacklitB", rounded( centerShade_.backlitSssB, 1000. ) )
			.set( "charDarkening", rounded( centerShade_.charDarkening, 1000. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", canopyFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".step", "Advances trample spring recovery, wildfire spread and canopy wind sway.",
			Access::Write,
			schema::object( { { "seconds", from( schema::number( .05, 30., "Seconds to step." ), 1. ), false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const float dt = float( params.at( "seconds" ).number( 1. ) );
				sys_.clearStampers();
				sys_.stepTrampleAndFireCpu( dt );
				syncInstanceBurnFromCenter();
				evaluateAll();
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".trample", "Stamps a heavy footstep or roll across the meadow centre and evaluates crush.",
			Access::Write,
			schema::object( { { "radiusM", from( schema::number( .5, 6., "Trample footprint radius in m." ), 2.2 ),
								false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				namespace fv = ::engine::world::foliage;
				const float r = float( params.at( "radiusM" ).number( 2.2 ) );
				sys_.clearStampers();
				(void)sys_.pushStamper( fv::makeTrampleStamper(
					0.f, 0.f, 0.f, r, 3.2f, 0.f, float( trampleForce_ ), 0.f, fv::kFoliageAmbientTempKelvin,
					fv::kStamperFlagActive | fv::kStamperFlagPermanentCrush ) );
				sys_.stepTrampleAndFireCpu( 0.20f );
				sys_.clearStampers();
				evaluateAll();
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".ignite", "Applies an ignition heat pulse at the meadow centre and advances Rothermel fire.",
			Access::Write,
			schema::object(
				{ { "seconds", from( schema::number( .1, 15., "Seconds of combustion spread to simulate." ), 1.5 ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const float dt = float( params.at( "seconds" ).number( 1.5 ) );
				const uint32_t mid = sys_.gridDim() / 2u;
				sys_.igniteCell( mid, mid, float( ignitionTempK_ ) );
				sys_.igniteCell( mid - 1u, mid, float( ignitionTempK_ * 0.95 ) );
				sys_.igniteCell( mid + 1u, mid, float( ignitionTempK_ * 0.95 ) );
				sys_.stepTrampleAndFireCpu( dt );
				syncInstanceBurnFromCenter();
				evaluateAll();
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets meadow grid, tree canopy, trample crush and fire.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using FoliageSys = ::engine::world::foliage::FoliageAndVegetationSystem;

	void reset() {
		namespace fv = ::engine::world::foliage;
		fv::FoliageAndVegetationConfig cfg{};
		cfg.budgets.maxFoliageInstances = 16u;
		cfg.budgets.maxPivotNodes = 16u;
		cfg.budgets.maxEvaluatedVertices = 64u;
		cfg.budgets.trampleGridDim = 24u;
		cfg.budgets.maxTrampleStampers = 16u;
		cfg.trampleAndBlast.gridSpanM = 24.f;
		sys_.init( cfg );

		// Build a 3-level Pivot-Painter tree: Trunk (0) -> Primary Branch (1) -> Leaf Cluster (2).
		fv::PivotHierarchyNodeGpu trunk{};
		trunk.pivotX = 0.f;
		trunk.pivotY = 0.f;
		trunk.pivotZ = 0.f;
		trunk.extentM = 4.2f;
		trunk.axisX = 0.f;
		trunk.axisY = 0.f;
		trunk.axisZ = 1.f;
		trunk.bendStiffnessEI = 1800.f;
		trunk.hierarchyLevel = fv::kPivotLevelTrunk;
		trunk.parentIndex = fv::kFoliageInvalidParentIndex;
		trunk.massKg = 140.f;
		(void)sys_.addPivotNode( trunk );

		fv::PivotHierarchyNodeGpu branch{};
		branch.pivotX = 0.f;
		branch.pivotY = 0.f;
		branch.pivotZ = 3.2f;
		branch.extentM = 2.4f;
		branch.axisX = 0.7071f;
		branch.axisY = 0.f;
		branch.axisZ = 0.7071f;
		branch.bendStiffnessEI = 220.f;
		branch.hierarchyLevel = fv::kPivotLevelPrimaryBough;
		branch.parentIndex = 0u;
		branch.massKg = 18.f;
		(void)sys_.addPivotNode( branch );

		fv::PivotHierarchyNodeGpu leaves{};
		leaves.pivotX = 1.6f;
		leaves.pivotY = 0.f;
		leaves.pivotZ = 4.8f;
		leaves.extentM = 1.1f;
		leaves.axisX = 0.85f;
		leaves.axisY = 0.f;
		leaves.axisZ = 0.52f;
		leaves.bendStiffnessEI = 32.f;
		leaves.hierarchyLevel = fv::kPivotLevelLeafCard;
		leaves.parentIndex = 1u;
		leaves.massKg = 2.5f;
		(void)sys_.addPivotNode( leaves );

		fv::FoliageInstanceGpu tree{};
		tree.worldX = 0.f;
		tree.worldY = 0.f;
		tree.worldZ = 0.f;
		tree.scale = 1.f;
		tree.canopyRadiusM = 3.f;
		tree.leafThicknessMm = float( leafThicknessMm_ );
		tree.snowLoadKgM2 = float( snowLoad_ );
		tree.moisture01 = float( moisture_ );
		tree.pivotRootIndex = 0u;
		tree.flags = fv::kFoliageInstanceFlagActive | fv::kFoliageInstanceFlagColliderEnabled;
		(void)sys_.addInstance( tree );

		// Add 11 vertices along trunk -> branch -> leaf tip.
		for ( int i = 0; i <= 10; ++i ) {
			const float t = float( i ) / 10.f;
			fv::PivotVertexInputGpu v{};
			if ( i <= 5 ) {
				v.restX = 0.f;
				v.restZ = float( i ) * 0.64f;
				v.nodeIndex = 0u;
				v.bendWeight01 = float( i ) / 5.f;
			} else if ( i <= 8 ) {
				const float b = float( i - 5 ) / 3.f;
				v.restX = 1.6f * b;
				v.restZ = 3.2f + 1.6f * b;
				v.nodeIndex = 1u;
				v.bendWeight01 = b;
			} else {
				const float l = float( i - 8 ) / 2.f;
				v.restX = 1.6f + 0.9f * l;
				v.restZ = 4.8f + 0.6f * l;
				v.nodeIndex = 2u;
				v.bendWeight01 = l;
			}
			v.normalZ = 1.f;
			v.flutterPhase = t * 6.28318f;
			v.instanceIndex = 0u;
			(void)sys_.addVertex( v );
		}

		sys_.setSun( 0.f, 0.866f, 0.5f, 1.2f );
		sys_.setCamera( 0.f, -8.f, 2.f );
		sys_.resetGrid( float( moisture_ ), 0.f );
		initialized_ = true;
		applyEnvironment();
		evaluateAll();
	}

	void applyEnvironment() {
		sys_.setWind( float( windSpeed_ ), 0.f, 0.f );
		sys_.setGust( 0.65f, float( gustStrength_ ) );
		sys_.setWeather( 293.15f, float( moisture_ ), 0.f );
		const uint32_t dim = sys_.gridDim();
		for ( uint32_t y = 0u; y < dim; ++y )
			for ( uint32_t x = 0u; x < dim; ++x )
				sys_.setCellMoisture( x, y, float( moisture_ ) );
		if ( auto* inst = sys_.mutableInstance( 0u ) ) {
			inst->snowLoadKgM2 = float( snowLoad_ );
			inst->moisture01 = float( moisture_ );
			inst->leafThicknessMm = float( leafThicknessMm_ );
		}
	}

	void syncInstanceBurnFromCenter() {
		const uint32_t mid = sys_.gridDim() / 2u;
		const auto& cell = sys_.cellAt( mid, mid );
		const auto& fire = sys_.fireEnvAt( mid, mid );
		if ( auto* inst = sys_.mutableInstance( 0u ) ) {
			inst->burnState01 = cell.scorchChar01;
			inst->fuelRemaining01 = fire.fuelRemaining01;
		}
	}

	void evaluateAll() {
		namespace fv = ::engine::world::foliage;
		sys_.evaluatePivotVerticesCpu();
		sys_.evaluateImpostorAndSssCpu();

		const auto vouts = sys_.vertexOutputs();
		const auto vins = sys_.vertices();
		if ( !vouts.empty() && !vins.empty() ) {
			const auto& tip = vouts.back();
			const auto& tipIn = vins.back();
			tipDeflectM_ = double( tip.totalDeflectionM );
			snowDroopDeg_ = double( tip.droopAngleRad ) * 180. / M_PI;
			const double dx = double( tip.worldX - tipIn.restX );
			const double h = std::max( 0.5, double( tipIn.restZ ) );
			canopyBendDeg_ = std::atan2( std::abs( dx ), h ) * 180. / M_PI;
		}
		if ( !sys_.shadingSamples().empty() )
			centerShade_ = sys_.shadingSamples().front();

		// 1. Canopy sway curve across wind 0..30 m/s.
		windBendCurve_ = Curve{ "Canopy bend (deg)", {}, "first" };
		windDeflectCurve_ = Curve{ "Tip deflection (cm)", {}, "second" };
		const float savedWind = float( windSpeed_ );
		for ( int w = 0; w <= 30; w += 2 ) {
			sys_.setWind( float( w ), 0.f, 0.f );
			sys_.evaluatePivotVerticesCpu();
			const auto& tip = sys_.vertexOutputs().back();
			const auto& tipIn = sys_.vertices().back();
			const double bendDeg =
				std::atan2( std::abs( double( tip.worldX - tipIn.restX ) ), std::max( 0.5, double( tipIn.restZ ) ) ) *
				180. / M_PI;
			windBendCurve_.points.push_back( { double( w ), bendDeg } );
			windDeflectCurve_.points.push_back( { double( w ), double( tip.totalDeflectionM ) * 100. } );
		}
		sys_.setWind( savedWind, 0.f, 0.f );
		sys_.evaluatePivotVerticesCpu();

		// 2. Meadow trample, char and fuel cross-section along y = mid.
		trampleCurve_ = Curve{ "Trample bend", {}, "first" };
		charCurve_ = Curve{ "Scorch char", {}, "red" };
		fuelCurve_ = Curve{ "Fuel remaining", {}, "green" };
		const uint32_t dim = sys_.gridDim();
		const uint32_t mid = dim / 2u;
		for ( uint32_t x = 0u; x < dim; ++x ) {
			const auto [wx, wy] = sys_.cellWorldCenterXY( x, mid );
			(void)wy;
			const auto& c = sys_.cellAt( x, mid );
			const auto& f = sys_.fireEnvAt( x, mid );
			trampleCurve_.points.push_back( { double( wx ), double( c.bendMagnitude01 ) } );
			charCurve_.points.push_back( { double( wx ), double( c.scorchChar01 ) } );
			fuelCurve_.points.push_back( { double( wx ), double( f.fuelRemaining01 ) } );
		}

		// 3. Botanical Beer-Lambert SSS curve vs leaf thickness 0.1..2.0 mm.
		sssRCurve_ = Curve{ "Red SSS", {}, "red" };
		sssGCurve_ = Curve{ "Green SSS", {}, "green" };
		sssBCurve_ = Curve{ "Blue SSS", {}, "blue" };
		const auto u = sys_.buildUniforms( 0.f );
		const auto p = sys_.buildPhysicsParams();
		fv::FoliageInstanceGpu probe = sys_.instances().front();
		for ( int i = 1; i <= 20; ++i ) {
			const float thMm = float( i ) * 0.1f;
			probe.leafThicknessMm = thMm;
			fv::BotanicalShadingSample sh{};
			fv::OctahedralImpostorSampleGpu imp{};
			fv::evalBotanicalShadingAndImpostor( probe, 0.f, -0.5f, 0.866f, u, p, sh, imp );
			sssRCurve_.points.push_back( { double( thMm ), double( sh.backlitSssR ) } );
			sssGCurve_.points.push_back( { double( thMm ), double( sh.backlitSssG ) } );
			sssBCurve_.points.push_back( { double( thMm ), double( sh.backlitSssB ) } );
		}
	}

	[[nodiscard]] Json canopyFigure() const {
		Figure fig( "m" );
		fig.box( "ground", { -4., -0.5 }, { 6., 0. } );
		std::vector<Point> restPts, livePts;
		const auto vins = sys_.vertices();
		const auto vouts = sys_.vertexOutputs();
		for ( size_t i = 0; i < vins.size() && i < vouts.size(); ++i ) {
			restPts.push_back( { double( vins[i].restX ), double( vins[i].restZ ) } );
			livePts.push_back( { double( vouts[i].worldX ), double( vouts[i].worldZ ) } );
		}
		if ( restPts.size() > 1 )
			fig.line( "quiet", restPts, "Rest skeleton" );
		if ( livePts.size() > 1 )
			fig.line( "third", livePts, "Deformed canopy" );
		return std::move( fig ).json();
	}

	double windSpeed_ = 8., gustStrength_ = .45, moisture_ = .28, trampleForce_ = .75, ignitionTempK_ = 820.,
		   snowLoad_ = 0., leafThicknessMm_ = .35;
	bool initialized_ = false;
	FoliageSys sys_{};

	double tipDeflectM_ = 0., canopyBendDeg_ = 0., snowDroopDeg_ = 0.;
	::engine::world::foliage::BotanicalShadingSample centerShade_{};
	Curve windBendCurve_{ "Canopy bend (deg)", {} };
	Curve windDeflectCurve_{ "Tip deflection (cm)", {} };
	Curve trampleCurve_{ "Trample bend", {} };
	Curve charCurve_{ "Scorch char", {} };
	Curve fuelCurve_{ "Fuel remaining", {} };
	Curve sssRCurve_{ "Red SSS", {}, "red" };
	Curve sssGCurve_{ "Green SSS", {}, "green" };
	Curve sssBCurve_{ "Blue SSS", {}, "blue" };
};

} // namespace orra::bench
