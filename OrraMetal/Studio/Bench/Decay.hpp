#pragma once

// 48-mode multi-scale surface decay deformation coupled with porous 3D surface liquid flow:
// evaluates DecayAndAgingDeformation and SurfaceLiquidField on CPU.

#include "Bench.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

class DecayLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "decay", "Surface decay",
				 "48-mode physical decay deformation (Avrami kinetics, spalling, flaking, rot, moss, "
				 "devitrification) coupled with surface liquid rivulets and porous seepage.",
				 "OrraMetal/Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		std::vector<std::string> names;
		names.reserve( catalog_.count() );
		for ( uint32_t i = 0u; i < catalog_.count(); ++i )
			names.emplace_back( catalog_.nameOf( i ) );
		knobs.choice( "mechanism", mechanism_, names, "Built-in physical decay mechanism (48 modes)." );
		knobs.number( "yearsElapsed", years_, 0., 250., "Exposure age in years driving Avrami progression." );
		knobs.number( "moisture", moisture_, 0., 1., "Environmental wetness and humidity catalyst." );
		knobs.number( "temperatureC", tempC_, -30., 120., "Ambient surface temperature in Celsius." );
		knobs.number( "salinity", salinity_, 0., 1., "Salt exposure catalyst for corrosion and subflorescence." );
		knobs.number( "acidity", acidity_, 0., 1., "Acid rain or chemical corrosion catalyst." );
		knobs.number( "freezeThawCycles", freezeThaw_, 0., 100., "Cumulative freeze-thaw cycle count." );
		knobs.choice( "liquidSpecies", liquidSpecies_, { "water", "brine", "acid", "oil", "blood" },
					  "Liquid poured onto the porous surface patch." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		rebuildDecayField();
		updateLiquidForcing();
		evaluateProfiles();
	}

	void results( Json& out ) const override {
		namespace dm = ::engine::physics::deformation::multiscale;
		const uint32_t mechId = selectedMechanismId();
		const auto& desc = catalog_.get( mechId );
		const auto fam = dm::DecayFamilyKind( desc.familyProfileFlags & 0xFFu );
		const double stageProg =
			!field_.stamps().empty() ? double( field_.stamps().front().stageProgress01 ) : 0.;

		const auto& midOpt = liquid_.opticalAt( 12u, 12u );
		const auto& midCell = liquid_.cellAt( 12u, 12u );

		Json charts =
			Json::array()
				.push( chart( "3D geometric deformation profile", "Centimetres", "Millimetres",
							  { dispCurve_, crackCurve_ } ) )
				.push( chart( "Exposed stratum and structural weakening", "Centimetres", "mm / Kt",
							  { stratumCurve_, ktCurve_ } ) )
				.push( chart( "Surface liquid film and porous seepage", "Centimetres", "Millimetres",
							  { filmCurve_, seepCurve_ } ) );

		out.set( "family", std::string( dm::decayFamilyName( fam ) ) )
			.set( "mechanismId", mechId )
			.set( "stageProgress", rounded( stageProg, 1000. ) )
			.set( "centerDisplacementMm", rounded( centerEval_.displacementMm, 1000. ) )
			.set( "peakAbsDisplacementMm", rounded( peakAbsDispMm_, 1000. ) )
			.set( "crackDepthMm", rounded( centerEval_.crackDepthMm, 1000. ) )
			.set( "curlLiftMm", rounded( centerEval_.curlLiftMm, 1000. ) )
			.set( "exposedStratumDepthMm", rounded( centerEval_.exposedStratumDepthMm, 1000. ) )
			.set( "structuralKtMultiplier", rounded( centerEval_.structuralKtMultiplier, 1000. ) )
			.set( "albedoBlend", rounded( centerEval_.albedoBlend01, 1000. ) )
			.set( "albedoTintRgb",
				  remote::vector( simd_float3{ centerEval_.albedoTintR, centerEval_.albedoTintG,
											   centerEval_.albedoTintB },
								  1000. ) )
			.set( "roughnessDelta", rounded( centerEval_.roughnessDelta, 1000. ) )
			.set( "metallicDelta", rounded( centerEval_.metallicDelta, 1000. ) )
			.set( "frictionMultiplier", rounded( centerEval_.frictionMultiplier, 1000. ) )
			.set( "thinFilmNm", rounded( centerEval_.thinFilmNm, 10. ) )
			.set( "liquidFilmTotalMm", rounded( liquid_.totalFilmColumnM() * 1000., 1000. ) )
			.set( "liquidSubsurfaceTotalMm", rounded( liquid_.totalSubsurfaceColumnM() * 1000., 1000. ) )
			.set( "liquidCenterFilmMm", rounded( double( midCell.hFilmM ) * 1000., 1000. ) )
			.set( "liquidCenterRoughness", rounded( midOpt.roughness01, 1000. ) )
			.set( "liquidCenterFriction", rounded( midOpt.frictionMultiplier, 1000. ) )
			.set( "liquidClearcoat", rounded( midOpt.clearcoatWeight01, 1000. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", profileFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".advanceYears", "Advances irreversible Avrami decay kinetics by years.", Access::Write,
			schema::object(
				{ { "years", from( schema::number( .05, 200., "Additional years to advance." ), 5. ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const double addY = params.at( "years" ).number( 5. );
				years_ = std::clamp( years_ + addY, 0., 250. );
				const float dtSec = float( addY * 365.25 * 86400. );
				field_.advanceAge( dtSec, currentCatalyst(), catalog_ );
				liquid_.stepCpu( 2.f );
				evaluateProfiles();
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".pourLiquid", "Pours liquid onto the porous surface patch and simulates rivulet spread.",
			Access::Write,
			schema::object(
				{ { "thicknessMm",
					from( schema::number( .2, 15., "Initial deposited film thickness in millimetres." ), 2.5 ),
					false },
				  { "species",
					schema::choice( { "water", "brine", "acid", "oil", "blood" }, "Liquid species to pour." ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const float thickM = float( params.at( "thicknessMm" ).number( 2.5 ) * 1.e-3 );
				const std::string_view spWord = params.at( "species" ).string();
				if ( !spWord.empty() )
					liquidSpecies_ = std::string( spWord );
				liquid_.depositCircle( 10.f, 12.f, 4.f, speciesId( liquidSpecies_ ), thickM );
				for ( int i = 0; i < 6; ++i )
					liquid_.stepCpu( 0.25f );
				evaluateProfiles();
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets decay age, stamps and surface liquid patch.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using Catalog = ::engine::physics::deformation::multiscale::DecayMechanismCatalog;
	using DecayField = ::engine::physics::deformation::multiscale::DecayDeformationField;
	using LiquidField = ::engine::physics::fluids::frontier::SurfaceLiquidField;

	[[nodiscard]] uint32_t selectedMechanismId() const noexcept {
		for ( uint32_t i = 0u; i < catalog_.count(); ++i )
			if ( catalog_.nameOf( i ) == mechanism_ )
				return i;
		return 0u;
	}

	[[nodiscard]] static uint32_t speciesId( std::string_view name ) noexcept {
		namespace th = ::engine::physics::thermo;
		if ( name == "brine" )
			return th::kLiquidSpeciesSeawaterBrine;
		if ( name == "acid" )
			return th::kLiquidSpeciesCorrosiveAcid;
		if ( name == "oil" )
			return th::kLiquidSpeciesCrudeMotorOil;
		if ( name == "blood" )
			return th::kLiquidSpeciesArterialBlood;
		return th::kLiquidSpeciesFreshWater;
	}

	[[nodiscard]] ::engine::physics::deformation::multiscale::DecayEnvironmentCatalyst
	currentCatalyst() const noexcept {
		::engine::physics::deformation::multiscale::DecayEnvironmentCatalyst env{};
		env.wetness01 = float( moisture_ );
		env.salinity01 = float( salinity_ );
		env.acidity01 = float( acidity_ );
		env.temperatureC = float( tempC_ );
		env.freezeThawCycles = float( freezeThaw_ );
		env.uvExposure01 = 0.55f;
		env.shadeMoisture01 = float( moisture_ * 0.85 );
		env.coatingBreach01 = 0.65f;
		return env;
	}

	void reset() {
		namespace slf = ::engine::physics::fluids::frontier;
		slf::SurfaceLiquidFieldConfig lcfg{};
		lcfg.gridDimX = 24u;
		lcfg.gridDimY = 24u;
		lcfg.cellSizeM = 0.02f;
		lcfg.substepsPerFrame = 2u;
		liquid_.initialize( lcfg );
		// Slightly inclined sandstone slab (12 deg slope along +U) so poured liquids form downhill rivulets.
		const float tilt = 12.f * float( M_PI ) / 180.f;
		liquid_.configurePlanarSurface( simd_float3{ -0.24f, -0.24f, 0.f },
										simd_float3{ std::cos( tilt ), 0.f, -std::sin( tilt ) },
										simd_float3{ 0.f, 1.f, 0.f }, slf::kSubstrateRoughSandstone );
		updateLiquidForcing();
		liquid_.depositCircle( 10.f, 12.f, 3.5f, speciesId( liquidSpecies_ ), 0.002f );
		for ( int i = 0; i < 4; ++i )
			liquid_.stepCpu( 0.2f );

		initialized_ = true;
		rebuildDecayField();
		evaluateProfiles();
	}

	void updateLiquidForcing() {
		liquid_.setUniformForcing( 0.8f, 0.f, float( tempC_ ), float( moisture_ ) );
	}

	void rebuildDecayField() {
		namespace dm = ::engine::physics::deformation::multiscale;
		dm::DecayAndAgingDeformationConfig cfg{};
		cfg.maxStampsPerSurface = 16u;
		field_.reset( cfg );
		const float ageSec = float( years_ * 365.25 * 86400. );
		(void)field_.addDecayZone( simd_float3{ 0.f, 0.f, 0.f }, simd_float3{ 0.f, 0.f, 1.f }, 0.f, 0.25f,
								   selectedMechanismId(), catalog_, ageSec, 1.f, 1.f, currentCatalyst(),
								   1337u );
	}

	void evaluateProfiles() {
		namespace dm = ::engine::physics::deformation::multiscale;
		dispCurve_ = Curve{ "Signed displacement", {}, "first" };
		crackCurve_ = Curve{ "Crack depth", {}, "second" };
		stratumCurve_ = Curve{ "Exposed stratum (mm)", {}, "third" };
		ktCurve_ = Curve{ "Structural Kt", {}, "fourth" };
		peakAbsDispMm_ = 0.;

		const float liveMoist = float( std::clamp( moisture_ + liquid_.totalFilmColumnM() * 40., 0., 1. ) );
		const float liveTherm = float( std::clamp( ( tempC_ + 50. ) / 650., 0., 1. ) );

		for ( int i = -24; i <= 24; ++i ) {
			const float xm = float( i ) * 0.01f;
			dm::DecayQueryInput q{};
			q.posX = xm;
			q.posY = 0.015f;
			q.posZ = 0.f;
			q.normalX = 0.f;
			q.normalY = 0.f;
			q.normalZ = 1.f;
			q.spatialScale = 1.f;
			const auto ev = field_.evaluatePointCpu( q, catalog_, liveTherm, liveMoist );
			if ( i == 0 )
				centerEval_ = ev;
			const double cm = double( xm ) * 100.;
			dispCurve_.points.push_back( { cm, double( ev.displacementMm ) } );
			crackCurve_.points.push_back( { cm, double( ev.crackDepthMm ) } );
			stratumCurve_.points.push_back( { cm, double( ev.exposedStratumDepthMm ) } );
			ktCurve_.points.push_back( { cm, double( ev.structuralKtMultiplier ) } );
			peakAbsDispMm_ = std::max( peakAbsDispMm_, std::abs( double( ev.displacementMm ) ) );
		}

		filmCurve_ = Curve{ "Surface film", {}, "blue" };
		seepCurve_ = Curve{ "Porous seepage", {}, "second" };
		for ( uint32_t x = 0u; x < liquid_.dimX(); ++x ) {
			const double cm = ( double( x ) - 12. ) * 2.;
			const auto& c = liquid_.cellAt( x, 12u );
			filmCurve_.points.push_back( { cm, double( c.hFilmM ) * 1000. } );
			seepCurve_.points.push_back( { cm, double( c.hSubM ) * 1000. } );
		}
	}

	[[nodiscard]] Json profileFigure() const {
		Figure fig( "cm" );
		fig.box( "ground", { -25., -3. }, { 25., 0. }, "Substrate" );
		std::vector<Point> surface;
		surface.reserve( dispCurve_.points.size() );
		for ( const auto& p : dispCurve_.points )
			surface.push_back( { p[0], p[1] * 0.1 } );
		fig.line( "first", surface, "Deformed surface" );
		return std::move( fig ).json();
	}

	Catalog catalog_{};
	DecayField field_{};
	LiquidField liquid_{};

	std::string mechanism_ = "IronRedRustFlaking", liquidSpecies_ = "water";
	double years_ = 8., moisture_ = .72, tempC_ = 14., salinity_ = .25, acidity_ = .15, freezeThaw_ = 12.;
	bool initialized_ = false;

	::engine::physics::deformation::multiscale::DecayDeformationEval centerEval_{};
	double peakAbsDispMm_ = 0.;
	Curve dispCurve_{ "Signed displacement", {} };
	Curve crackCurve_{ "Crack depth", {} };
	Curve stratumCurve_{ "Exposed stratum (mm)", {} };
	Curve ktCurve_{ "Structural Kt", {} };
	Curve filmCurve_{ "Surface film", {} };
	Curve seepCurve_{ "Porous seepage", {} };
};

} // namespace orra::bench
