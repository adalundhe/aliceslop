#pragma once

// Strand hair and groom simulation: XPBD inextensible guide physics, wetness clumping,
// capsule collision, 4-harmonic Fourier Opacity Map (FOM) self-shadowing and Marschner
// dual-scattering angular lobes.

#include "Bench.hpp"
#include "Engine/Rigging/Groom/GroomAndHairEngine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class GroomLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "groom", "Hair and groom",
				 "XPBD strand guide physics, wetness clumping, 4-harmonic FOM self-shadowing and "
				 "Marschner R/TT/TRT dual-scattering.",
				 "OrraMetal/Engine/Rigging/Groom/GroomAndHairEngine.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "windSpeedMps", windSpeed_, 0., 30., "Lateral wind speed blowing across the hair crown." );
		knobs.number( "wetness", wetness_, 0., 1., "Water saturation driving clumping, mass droop and darkening." );
		knobs.number( "curlAmplitudeMm", curlMm_, 0., 20., "Helical curl amplitude in millimetres." );
		knobs.number( "melanin", melanin_, .02, 1., "Eumelanin pigment concentration (blonde to black)." );
		knobs.number( "pheomelanin", pheomelanin_, 0., 1., "Pheomelanin pigment concentration (auburn/red)." );
		knobs.number( "roughness", roughness_, .05, .8, "Longitudinal hair cuticle roughness." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		rebuildConfigPreservingMotion();
		evaluateMetrics();
	}

	void results( Json& out ) const override {
		Json charts =
			Json::array()
				.push( chart( "FOM layer transmittance vs optical depth", "Normalized depth", "Transmittance",
							  { fomCurve_ } ) )
				.push( chart( "Marschner R / TT / TRT angular lobes", "Azimuthal angle deg", "Luminance",
							  { lobeRCurve_, lobeTTCurve_, lobeTRTCurve_ } ) );

		const auto vram100k = ::engine::rigging::groom::GroomAndHairEngineConfig{}.computeVramBudgetReport( 100000u );
		out.set( "simTimeSec", rounded( sim_.simTimeSec(), 1000. ) )
			.set( "guideStrands", sim_.guideCount() )
			.set( "renderedStrands", sim_.activeRenderedStrandCount() )
			.set( "maxStretchErrorPercent", rounded( double( sim_.maxInextensibilityRelativeError() ) * 100., 1.e5 ) )
			.set( "wetTipDroopCm", rounded( tipDroopM_ * 100., 100. ) )
			.set( "meanTipDeflectionCm", rounded( tipDeflectM_ * 100., 100. ) )
			.set( "minCapsuleClearanceMm", rounded( double( sim_.minCapsuleSignedDistance() ) * 1000., 100. ) )
			.set( "fomMidDepthTransmittance", rounded( fomMidTrans_, 1000. ) )
			.set( "peakRLobe", rounded( peakR_, 1000. ) )
			.set( "peakTTLobe", rounded( peakTT_, 1000. ) )
			.set( "peakTRTLobe", rounded( peakTRT_, 1000. ) )
			.set( "vram100kStrandsMb", rounded( double( vram100k.residentTotalBytes ) / ( 1024. * 1024. ), 100. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", strandsFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".step", "Steps XPBD strand simulation, guide expansion, FOM shadows and Marschner shading.",
			Access::Write,
			schema::object( { { "frames", from( schema::integer( 1, 180, "How many 60 Hz frames to step." ), 20 ),
								false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const int64_t frames = params.at( "frames" ).integer( 20 );
				for ( int64_t i = 0; i < frames; ++i )
					sim_.step( 1.f / 60.f );
				sim_.interpolateRenderedStrands();
				sim_.accumulateFomShadows();
				sim_.evaluateDualScatterShading();
				evaluateMetrics();
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".shake", "Applies a lateral whip impulse to hair strands and steps recovery.", Access::Write,
			schema::object(
				{ { "impulseMps", from( schema::number( .5, 10., "Lateral velocity kick in m/s." ), 3. ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const float kick = float( params.at( "impulseMps" ).number( 3. ) );
				auto verts = sim_.mutableGuideVertices();
				for ( const auto& h : sim_.guideHeaders() ) {
					for ( uint32_t k = 1u; k < h.vertexCount; ++k ) {
						auto& v = verts[h.firstVertex + k];
						const float frac = float( k ) / float( h.vertexCount - 1u );
						v.velX += kick * frac;
					}
				}
				for ( int i = 0; i < 12; ++i )
					sim_.step( 1.f / 60.f );
				sim_.interpolateRenderedStrands();
				sim_.accumulateFomShadows();
				sim_.evaluateDualScatterShading();
				evaluateMetrics();
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets hair crown to rest pose and re-evaluates shading.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using Sim = ::engine::rigging::groom::GroomAndHairSimulator;
	using Config = ::engine::rigging::groom::GroomAndHairEngineConfig;

	[[nodiscard]] Config makeConfig() const noexcept {
		Config cfg{};
		cfg.maxGuideStrands = 64u;
		cfg.maxVerticesPerStrand = 12u;
		cfg.renderedStrandsPerGuide = 4u;
		cfg.maxExpandedRenderedVertices = 4096u;
		cfg.maxClumps = 8u;
		cfg.xpbdSubsteps = 4u;
		cfg.constraintIterations = 4u;
		cfg.fomShadowWidth = 32u;
		cfg.fomShadowHeight = 32u;
		cfg.voxelSelfCollisionDim = 8u;
		cfg.curlAmplitudeM = float( curlMm_ * 1.e-3 );
		cfg.hairRoughness = float( roughness_ );
		return cfg;
	}

	void buildCrownGroom( Sim& target ) const {
		namespace gr = ::engine::rigging::groom;
		gr::BlenderCurveGroomData data{};
		constexpr uint32_t kGuides = 20u;
		constexpr uint32_t kVerts = 10u;
		constexpr float kHeadR = 0.095f;
		constexpr float kStrandLen = 0.30f;

		data.curveOffsets.reserve( kGuides + 1u );
		data.curveOffsets.push_back( 0u );
		for ( uint32_t g = 0u; g < kGuides; ++g ) {
			const float ring = ( g < 10u ) ? 0.f : 1.f;
			const float az = float( g % 10u ) * ( 2.f * float( M_PI ) / 10.f ) + ring * 0.31f;
			const float polar = 0.32f + ring * 0.30f;
			const float rx = kHeadR * std::sin( polar ) * std::cos( az );
			const float ry = kHeadR * std::sin( polar ) * std::sin( az );
			const float rz = 0.14f + kHeadR * std::cos( polar );

			data.clumpIds.push_back( g % 4u );
			data.melanin01.push_back( float( melanin_ ) );
			data.pheomelanin01.push_back( float( pheomelanin_ ) );
			data.wetness01.push_back( float( wetness_ ) );

			for ( uint32_t k = 0u; k < kVerts; ++k ) {
				const float t = float( k ) / float( kVerts - 1u );
				const float out = 0.03f * std::sin( t * float( M_PI ) * 0.65f );
				const float px = rx + out * std::cos( az );
				const float py = ry + out * std::sin( az );
				const float pz = rz - t * kStrandLen;
				data.positionsM.push_back( simd_float3{ px, py, pz } );
			}
			data.curveOffsets.push_back( uint32_t( data.positionsM.size() ) );
		}
		(void)target.ingestBlenderCurveGroom( data );
		(void)target.addCollisionCapsule(
			gr::makeGroomCapsule( simd_float3{ 0.f, 0.f, 0.02f }, 0.082f, simd_float3{ 0.f, 0.f, 0.14f }, 0.088f ) );
		target.setWind( simd_float3{ float( windSpeed_ ), 0.f, 0.f } );
		target.setLightDir( simd_float3{ 0.35f, -0.45f, 0.82f } );
		target.setViewDir( simd_float3{ 0.f, -1.f, 0.15f } );
	}

	void reset() {
		sim_ = Sim( makeConfig() );
		buildCrownGroom( sim_ );
		for ( int i = 0; i < 18; ++i )
			sim_.step( 1.f / 60.f );
		sim_.interpolateRenderedStrands();
		sim_.accumulateFomShadows();
		sim_.evaluateDualScatterShading();
		initialized_ = true;
		evaluateMetrics();
	}

	void rebuildConfigPreservingMotion() {
		// Rebuild cleanly with updated roughness/curl/melanin and settle under new wind/wetness.
		sim_ = Sim( makeConfig() );
		buildCrownGroom( sim_ );
		sim_.setUniformWetness( float( wetness_ ) );
		sim_.setWind( simd_float3{ float( windSpeed_ ), 0.f, 0.f } );
		for ( int i = 0; i < 18; ++i )
			sim_.step( 1.f / 60.f );
		sim_.interpolateRenderedStrands();
		sim_.accumulateFomShadows();
		sim_.evaluateDualScatterShading();
	}

	void evaluateMetrics() {
		namespace gr = ::engine::rigging::groom;

		// Measure tip droop (Z drop vs rest) and wind deflection (X displacement vs rest).
		double sumDroop = 0., sumDeflect = 0.;
		const auto verts = sim_.guideVertices();
		const auto rests = sim_.restVertices();
		const auto hdrs = sim_.guideHeaders();
		for ( const auto& h : hdrs ) {
			const uint32_t tipIdx = h.firstVertex + h.vertexCount - 1u;
			const auto& v = verts[tipIdx];
			const auto& r = rests[tipIdx];
			sumDroop += double( r.restPosZ - v.posZ );
			sumDeflect += std::hypot( double( v.posX - r.restPosX ), double( v.posY - r.restPosY ) );
		}
		const double nGuides = std::max( 1., double( hdrs.size() ) );
		tipDroopM_ = sumDroop / nGuides;
		tipDeflectM_ = sumDeflect / nGuides;

		// Find densest populated FOM texel and sample transmittance curve across depth 0..1.
		const auto fomGrid = sim_.fomGrid();
		gr::GroomFomTexelGpu densest = gr::makeEmptyFomTexel();
		for ( const auto& tex : fomGrid )
			if ( tex.a0 > densest.a0 )
				densest = tex;

		fomCurve_ = Curve{ "FOM transmittance", {}, "first" };
		const float extScale = sim_.config().fomExtinctionScale;
		for ( int i = 0; i <= 25; ++i ) {
			const float d = float( i ) / 25.f;
			const float tr = gr::groomEvaluateFomTransmittance( densest, d, extScale );
			fomCurve_.points.push_back( { double( d ), double( tr ) } );
		}
		fomMidTrans_ = double( gr::groomEvaluateFomTransmittance( densest, 0.5f, extScale ) );

		// Evaluate Marschner R / TT / TRT angular lobes over azimuthal angle phi in [0, 180] deg.
		lobeRCurve_ = Curve{ "R (surface specular)", {}, "first" };
		lobeTTCurve_ = Curve{ "TT (transmission)", {}, "second" };
		lobeTRTCurve_ = Curve{ "TRT (secondary glint)", {}, "third" };
		peakR_ = peakTT_ = peakTRT_ = 0.;
		const auto sp = sim_.makeShadingParams();
		const uint32_t flags = sim_.config().featureFlags();
		const simd_float3 T{ 0.f, 0.f, -1.f };
		const float elev = 22.f * float( M_PI ) / 180.f;
		const simd_float3 L{ std::cos( elev ), 0.f, std::sin( elev ) };
		for ( int deg = 0; deg <= 180; deg += 5 ) {
			const float phi = float( deg ) * float( M_PI ) / 180.f;
			const simd_float3 V{ std::cos( elev ) * std::cos( phi ), std::cos( elev ) * std::sin( phi ),
								 -std::sin( elev ) };
			const auto s = gr::groomEvaluateMarschnerDualScatter( T, V, L, float( melanin_ ), float( pheomelanin_ ),
																  float( wetness_ ), float( fomMidTrans_ ), sp, flags );
			lobeRCurve_.points.push_back( { double( deg ), double( s.lobeRLum ) } );
			lobeTTCurve_.points.push_back( { double( deg ), double( s.lobeTTLum ) } );
			lobeTRTCurve_.points.push_back( { double( deg ), double( s.lobeTRTLum ) } );
			peakR_ = std::max( peakR_, double( s.lobeRLum ) );
			peakTT_ = std::max( peakTT_, double( s.lobeTTLum ) );
			peakTRT_ = std::max( peakTRT_, double( s.lobeTRTLum ) );
		}
	}

	[[nodiscard]] Json strandsFigure() const {
		Figure fig( "cm" );
		// Draw head capsule silhouette in X-Z plane.
		std::vector<Point> head;
		for ( int i = 0; i <= 20; ++i ) {
			const double a = 2. * M_PI * double( i ) / 20.;
			head.push_back( { 8.5 * std::cos( a ), 8. + 10. * std::sin( a ) } );
		}
		fig.area( "solid", head, "Head collider" );

		const auto verts = sim_.guideVertices();
		const auto hdrs = sim_.guideHeaders();
		static constexpr std::array tones{ "first", "second", "third", "fourth" };
		for ( size_t g = 0; g < hdrs.size(); g += 2 ) {
			const auto& h = hdrs[g];
			std::vector<Point> pts;
			pts.reserve( h.vertexCount );
			for ( uint32_t k = 0u; k < h.vertexCount; ++k ) {
				const auto& v = verts[h.firstVertex + k];
				pts.push_back( { double( v.posX ) * 100., double( v.posZ ) * 100. } );
			}
			fig.line( tones[( g / 2 ) % tones.size()], pts );
		}
		return std::move( fig ).json();
	}

	double windSpeed_ = 4.5, wetness_ = .15, curlMm_ = 4.5, melanin_ = .55, pheomelanin_ = .15,
		   roughness_ = .28;
	bool initialized_ = false;
	Sim sim_{};

	double tipDroopM_ = 0., tipDeflectM_ = 0., fomMidTrans_ = 1., peakR_ = 0., peakTT_ = 0., peakTRT_ = 0.;
	Curve fomCurve_{ "FOM transmittance", {} };
	Curve lobeRCurve_{ "R (surface specular)", {} };
	Curve lobeTTCurve_{ "TT (transmission)", {} };
	Curve lobeTRTCurve_{ "TRT (secondary glint)", {} };
};

} // namespace orra::bench
