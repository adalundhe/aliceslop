#pragma once

// A lens on the optical bench: its elements, where light goes through them, and how sharp it is.

#include "Bench.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"

#include <algorithm>
#include <cmath>

namespace orra::bench {

namespace optics = ::engine::camera::lab;

class LensLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "lens", "Optical bench",
				 "the lens laboratory: real glass, traced ray by ray, with its sharpness, colour and flaws.",
				 "OrraMetal/Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice(
			"design", design_, { "singlet", "doublet", "doubleGauss", "petzval", "anamorphic" },
			"The lens: one element, a cemented pair, a six-element prime, a portrait lens with curved "
			"focus, or one that squeezes the picture." );
		knobs.number( "fNumber", fNumber_, 1.4, 16., "The aperture. A smaller number lets in more light." );
		knobs.number( "fieldDeg", field_, 0., 20., "How far off the axis the edge measurements are taken." );
		knobs.choice( "coating", coating_,
					  { "uncoated", "single_layer_mgf2", "broadband_ar_3layer_qhq", "cinema_multicoat_5layer",
						"vintage_amber_single_coat" },
					  "The coating on every glass to air surface." );
		knobs.number( "decentreMm", decentre_, 0., .5, "How far one element sits off the axis." );
		knobs.number( "tiltDeg", tilt_, 0., 2., "How far that element leans." );
		knobs.number( "haze", haze_, 0., 1., "Ageing of the cement between elements." );
	}

	void changed() override {
		optics::OpticalBenchAndMtfLabConfig settings;
		settings.offAxisFieldAngleDeg = float( field_ );
		bench_.setConfig( settings );
		lens_ = made( fNumber_ );
		report_ = bench_.analyze( lens_ );
		apertures_.clear();
		for ( const double stop : { 1.4, 2., 2.8, 4., 5.6, 8., 11., 16. } ) {
			const optics::OpticalBenchReport at = bench_.analyze( made( stop ) );
			apertures_.push_back( { stop, at.onAxisMtf.mtf50LpMm, at.offAxisTangentialMtf.mtf50LpMm } );
		}
	}

	void results( Json& out ) const override {
		const auto sharp = []( const char* name, const optics::MtfBandMetrics& at ) {
			return Curve{ name,
						  { { 0., 1. },
							{ 10., at.mtf10LpMm },
							{ 30., at.mtf30LpMm },
							{ 50., at.mtf50LpMm },
							{ 100., at.mtf100LpMm } } };
		};
		Curve middle{ "On the axis", {} }, edge{ "Off the axis", {} };
		for ( const auto& [stop, axis, off] : apertures_ ) {
			middle.points.push_back( { stop, axis } );
			edge.points.push_back( { stop, off } );
		}
		out.set( "focalLengthMm", rounded( report_.effectiveFocalLengthMm, 100. ) )
			.set( "backFocusMm", rounded( report_.backFocalLengthMm, 100. ) )
			.set( "tStop", rounded( report_.effectiveTStop, 100. ) )
			.set( "transmission", rounded( report_.meanCoatingTransmission, 1000. ) )
			.set( "sphericalMm", rounded( report_.longitudinalSphericalMm, 1000. ) )
			.set( "chromaticMm", rounded( report_.longitudinalChromaticMm, 1000. ) )
			.set( "spotUm", rounded( report_.rmsSpotRadiusOnAxisUm, 10. ) )
			.set( "comaUm", rounded( report_.comaAsymmetryUm, 10. ) )
			.set( "raysTraced", report_.raysTraced )
			.set( "raysThrough", report_.raysTransmitted )
			.set(
				"charts",
				Json::array()
					.push( chart( "Contrast kept, by fineness of detail", "Line pairs a millimetre", "Contrast",
								  { sharp( "On the axis", report_.onAxisMtf ),
									sharp( "Off axis, outwards", report_.offAxisTangentialMtf ),
									sharp( "Off axis, across", report_.offAxisSagittalMtf ) } ) )
					.push( chart( "Contrast at 50 line pairs, by aperture", "f-number", "Contrast",
								  { middle, edge } ) )
					.push( chart( "Light the coating throws back", "Nanometres", "Share", { reflected() } ) ) )
			.set( "figure", section() );
	}

private:
	[[nodiscard]] optics::CoatingPresetId coating() const {
		bool known = false;
		return optics::OpticalBenchAndMtfLabConfig::parseCoatingPreset( coating_, known );
	}

	[[nodiscard]] optics::BenchLensDesign made( double stop ) const {
		using Design = optics::BenchLensDesign;
		const float f = float( stop );
		Design lens = design_ == "singlet"		? Design::makeCrownSinglet( 50., f, coating() )
					  : design_ == "doublet"	? Design::makeAchromaticDoublet( 50., f, coating() )
					  : design_ == "petzval"	? Design::makePetzval85mm( f, coating() )
					  : design_ == "anamorphic" ? Design::makeAnamorphic40mm( 2.f, f, coating() )
												: Design::makeDoubleGauss50mm( f, coating() );
		lens.flaws.decenterXMm = float( decentre_ );
		lens.flaws.tiltYRad = float( tilt_ * M_PI / 180. );
		lens.flaws.internalBalsamHaze = float( haze_ );
		lens.flaws.decenteredSurfaceIndex = uint32_t( lens.surfaces.size() / 2 );
		return lens;
	}

	[[nodiscard]] Curve reflected() const {
		Curve out{ "Reflected", {} };
		const double glass =
			optics::OpticalGlassCatalog::defaultCatalog().refractiveIndex( optics::GlassId::N_BK7, 550. );
		const optics::CoatingStack stack = optics::CoatingStack::preset( coating() );
		for ( double nm = 400.; nm <= 700.; nm += 10. )
			out.points.push_back( { nm, stack.evaluate( 1., glass, nm ).reflectanceUnpolarized } );
		return out;
	}

	// The lens cut through its middle, with a fan of green light coming in from the left. The path inside is
	// the same trace stopped after each surface in turn.
	[[nodiscard]] Json section() const {
		Figure cut( "mm" );
		const auto& catalog = optics::OpticalGlassCatalog::defaultCatalog();
		const auto sag = []( double radius, double height ) {
			if ( radius == 0. )
				return 0.;
			const double room = radius * radius - height * height;
			return room > 0. ? radius - std::copysign( std::sqrt( room ), radius ) : radius;
		};
		std::vector<double> at;
		double z = 0.;
		for ( const auto& surface : lens_.surfaces ) {
			at.push_back( z );
			z += surface.thicknessMm;
		}
		for ( size_t i = 0; i + 1 < lens_.surfaces.size(); ++i ) {
			const auto& front = lens_.surfaces[i];
			const auto& back = lens_.surfaces[i + 1];
			if ( front.glassAfter == uint32_t( optics::GlassId::Air ) )
				continue;
			const double high = std::min( front.semiDiameterMm, back.semiDiameterMm );
			std::vector<Point> edge;
			for ( int step = -12; step <= 12; ++step ) {
				const double height = high * step / 12.;
				edge.push_back( { at[i] + sag( front.radiusMm, height ), height } );
			}
			for ( int step = 12; step >= -12; --step ) {
				const double height = high * step / 12.;
				edge.push_back( { at[i + 1] + sag( back.radiusMm, height ), height } );
			}
			cut.area( "glass", edge );
		}
		const double reach = lens_.surfaces.front().semiDiameterMm * .8;
		const double focus = report_.bestFocusImageZMm;
		for ( int step = -3; step <= 3; ++step ) {
			std::vector<Point> path{ { -14., reach * step / 3. } };
			bool through = true;
			optics::BenchLensDesign part = lens_;
			optics::OpticalBenchAnalyzer::Ray3d ray{};
			for ( size_t count = 1; count <= lens_.surfaces.size() && through; ++count ) {
				part.surfaces.assign( lens_.surfaces.begin(),
									  lens_.surfaces.begin() + std::ptrdiff_t( count ) );
				double last = 0.;
				ray = bench_.traceSkewRay( part, catalog, { reach * step / 3., 0., -10. }, { 0., 0., 1. }, 550.,
										   last );
				through = ray.valid;
				if ( through )
					path.push_back( { ray.origin.z, ray.origin.x } );
			}
			if ( through && std::abs( ray.dir.z ) > 1e-6 && focus > path.back()[0] )
				path.push_back( { focus, ray.origin.x + ray.dir.x / ray.dir.z * ( focus - ray.origin.z ) } );
			cut.line( through ? "third" : "quiet", path );
		}
		for ( size_t i = 0; i < lens_.surfaces.size(); ++i )
			if ( lens_.surfaces[i].isStop )
				for ( const double side : { -1., 1. } )
					cut.line( "solid", { { at[i], side * lens_.surfaces[i].semiDiameterMm },
										 { at[i], side * ( lens_.surfaces[i].semiDiameterMm + 8. ) } } );
		cut.line( "quiet", { { focus, -12. }, { focus, 12. } }, "Best focus" );
		return std::move( cut ).json();
	}

	std::string design_ = "doubleGauss", coating_ = "cinema_multicoat_5layer";
	double fNumber_ = 2.8, field_ = 7.5, decentre_ = 0., tilt_ = 0., haze_ = 0.;
	optics::OpticalBenchAnalyzer bench_;
	optics::BenchLensDesign lens_;
	optics::OpticalBenchReport report_;
	std::vector<std::array<double, 3>> apertures_;
};

} // namespace orra::bench
