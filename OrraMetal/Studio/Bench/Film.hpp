#pragma once

// Photographic film and the glass in front of it: how a stock answers light, and what development does to it.

#include "Bench.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace orra::bench {

namespace photo = ::engine::camera::lab;

class FilmLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "film", "Film and filters",
				 "the film laboratory: eight stocks, their development, and twenty-seven glass filters.",
				 "OrraMetal/Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		std::vector<std::string> stocks, filters{ "none" };
		const auto& lab = photo::FilmEmulsionLab::defaultLab();
		for ( uint32_t i = 0; i < lab.stockCount(); ++i )
			stocks.push_back( lab.get( i ).name );
		const auto& glass = photo::PhysicalFilterCatalog::defaultCatalog();
		for ( uint32_t i = 0; i < uint32_t( photo::PhysicalFilterId::Count ); ++i )
			filters.push_back( std::string( glass.get( photo::PhysicalFilterId( i ) ).name ) );
		stock_ = stocks.front();
		knobs.choice( "stock", stock_, stocks, "The film." );
		knobs.number( "exposureStops", exposure_, -4., 4.,
					  "Light added or taken away before it reaches the film." );
		knobs.number( "pushStops", push_, -2., 2., "Longer or shorter development." );
		knobs.number( "bleachBypass", bleach_, 0., 1.,
					  "Silver left in the film, which takes out colour and deepens shadow." );
		knobs.number( "contrast", contrast_, .5, 2., "Contrast of the print, where 1 is the stock's own." );
		knobs.number( "saturation", saturation_, 0., 2., "Colour of the print, where 1 is the stock's own." );
		knobs.choice( "filter", filter_, filters, "A glass filter in front of the lens." );
		knobs.flag( "timed", timed_,
					"Whether the print is timed as a laboratory would, so that middle grey comes out as middle "
					"grey. Off shows what the film itself gives." );
	}

	void results( Json& out ) const override {
		const photo::PhotochemicalEmulsion& film = chosen();
		std::array<Curve, 3> layers{ Curve{ "Red", {}, "red" }, Curve{ "Green", {}, "green" },
									 Curve{ "Blue", {}, "blue" } };
		for ( double stops = -8.; stops <= 8.; stops += .5 ) {
			const float light = .18f * float( std::exp2( stops ) );
			const simd_float3 seen = exposed( { light, light, light }, film );
			for ( int i = 0; i < 3; ++i )
				layers[size_t( i )].points.push_back( { stops, seen[i] } );
		}
		std::array<Curve, 3> sense{ Curve{ "Red layer", {}, "red" }, Curve{ "Green layer", {}, "green" },
									Curve{ "Blue layer", {}, "blue" } };
		for ( uint32_t i = 0; i < photo::kLabSpectralBins; ++i ) {
			const double nm = photo::labBinCenterNm( i );
			sense[0].points.push_back( { nm, film.sensitivityRed32[i] } );
			sense[1].points.push_back( { nm, film.sensitivityGreen32[i] } );
			sense[2].points.push_back( { nm, film.sensitivityBlue32[i] } );
		}
		Json charts = Json::array()
						  .push( chart( "How grey is recorded", "Stops from middle grey", "Print, linear",
										{ layers[0], layers[1], layers[2] } ) )
						  .push( chart( "What each layer sees", "Nanometres", "Sensitivity",
										{ sense[0], sense[1], sense[2] } ) );
		out.set( "process", process( film.chemistry ) )
			.set( "iso", film.nativeIso )
			.set( "balanceKelvin", film.colorBalanceKelvin );
		if ( const photo::PhysicalFilterSpec* glass = filter() ) {
			Curve through{ std::string( glass->name ), {} };
			for ( uint32_t i = 0; i < photo::kLabSpectralBins; ++i )
				through.points.push_back( { photo::labBinCenterNm( i ), glass->transmission32[i] } );
			charts.push( chart( "Light the filter lets through", "Nanometres", "Share", { through } ) );
			out.set( "filterStopsLost", rounded( glass->computePhotometricStopLoss(), 100. ) );
		}
		Json patches = Json::array();
		for ( const Patch& patch : patchTable )
			patches.push( Json::object()
							  .set( "name", patch.name )
							  .set( "before", hex( patch.linear ) )
							  .set( "after", hex( exposed( patch.linear, film ) ) ) );
		out.set( "charts", std::move( charts ) ).set( "swatches", std::move( patches ) );
	}

private:
	struct Patch {
		const char* name;
		simd_float3 linear;
	};
	// Surfaces a picture is judged by, in linear light under a neutral lamp.
	static constexpr std::array<Patch, 12> patchTable{ {
		{ "Dark skin", { .172f, .083f, .057f } },
		{ "Light skin", { .539f, .302f, .220f } },
		{ "Sky", { .120f, .195f, .337f } },
		{ "Leaf", { .096f, .149f, .054f } },
		{ "Brick", { .349f, .085f, .048f } },
		{ "Sodium lamp", { .900f, .420f, .040f } },
		{ "Red", { .430f, .030f, .041f } },
		{ "Green", { .060f, .290f, .065f } },
		{ "Blue", { .031f, .048f, .290f } },
		{ "White", { .880f, .880f, .880f } },
		{ "Middle grey", { .180f, .180f, .180f } },
		{ "Shadow", { .020f, .020f, .020f } },
	} };

	[[nodiscard]] const photo::PhotochemicalEmulsion& chosen() const {
		const auto& lab = photo::FilmEmulsionLab::defaultLab();
		for ( uint32_t i = 0; i < lab.stockCount(); ++i )
			if ( lab.get( i ).name == stock_ )
				return lab.get( i );
		return lab.get( 0u );
	}

	[[nodiscard]] const photo::PhysicalFilterSpec* filter() const {
		const auto& glass = photo::PhysicalFilterCatalog::defaultCatalog();
		for ( uint32_t i = 0; i < uint32_t( photo::PhysicalFilterId::Count ); ++i )
			if ( glass.get( photo::PhysicalFilterId( i ) ).name == filter_ )
				return &glass.get( photo::PhysicalFilterId( i ) );
		return nullptr;
	}

	[[nodiscard]] simd_float3 exposed( simd_float3 light, const photo::PhotochemicalEmulsion& film ) const {
		simd_float3 lamps{ 1.f, 1.f, 1.f };
		if ( timed_ ) {
			// What a laboratory does with its printing lamps, from the stock's own middle grey, so that a
			// change of exposure or development still shows.
			const simd_float3 grey =
				photo::FilmEmulsionLab::evaluateSpectralFilmRgb( { .18f, .18f, .18f }, film ).linearRgb;
			lamps = .18f / simd_max( grey, simd_float3{ 1.e-4f, 1.e-4f, 1.e-4f } );
		}
		if ( const photo::PhysicalFilterSpec* glass = filter() )
			light *= glass->computeLinearRgbTransmission();
		photo::LabProcessOverrides process;
		process.useOverrides = true;
		process.pushPullStops = float( push_ );
		process.bleachBypassMix = float( bleach_ );
		process.contrastScale = float( contrast_ );
		process.saturationScale = float( saturation_ );
		return lamps * photo::FilmEmulsionLab::evaluateSpectralFilmRgb( light * float( std::exp2( exposure_ ) ),
																		film, process )
						   .linearRgb;
	}

	// A colour as a screen shows it.
	[[nodiscard]] static std::string hex( simd_float3 linear ) {
		const auto level = []( float value ) {
			const double v = std::clamp( double( value ), 0., 1. );
			return unsigned(
				std::lround( 255. * ( v <= .0031308 ? 12.92 * v : 1.055 * std::pow( v, 1. / 2.4 ) - .055 ) ) );
		};
		char text[8];
		std::snprintf( text, sizeof text, "#%02x%02x%02x", level( linear.x ), level( linear.y ),
					   level( linear.z ) );
		return text;
	}

	[[nodiscard]] static const char* process( photo::ProcessChemistry chemistry ) {
		using enum photo::ProcessChemistry;
		switch ( chemistry ) {
			case ECN2_CinemaNeg:
				return "cinema negative";
			case C41_ColorNeg:
				return "colour negative";
			case E6_SlideReversal:
				return "slide";
			case SilverGelatin_BW:
				return "black and white";
			case Technicolor_3Strip_DyeTransfer:
				return "three-strip dye transfer";
		}
		return "unknown";
	}

	std::string stock_, filter_ = "none";
	double exposure_ = 0., push_ = 0., bleach_ = 0., contrast_ = 1., saturation_ = 1.;
	bool timed_ = true;
};

} // namespace orra::bench
