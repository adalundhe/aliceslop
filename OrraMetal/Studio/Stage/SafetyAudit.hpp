#pragma once

// Automatic WCAG 2.3.1 / ITU-R BT.1702 photosensitive & vestibular safety audit.
//
// Evaluates every performed stage frame sequence across show automation, lighting rigs, gaffer rigs,
// DI power windows, and cameras for:
//   1. WCAG 2.3.1 / ITU-R BT.1702 luminance flash rate (> maxFlashesPerSec, default 3.0 Hz opposing
//      relative-luminance transitions >= threshold with darker state < 0.80 in any 1.0 s window).
//   2. Excessive strobe frequency (> maxFlashesPerSec, default 3.0 Hz).
//   3. Reduced-motion & comfort camera roll / FOV-warp / trauma spikes.
//
// Appends clear, actionable faults to `faults` (surfaced as `wrong` in MCP) and records `"safety"`
// events at the first offending frame (surfaced as `happened` in MCP).

#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace orra::stage {

namespace detail {

[[nodiscard]] inline std::string safetyNum( double value, int decimals = 2 ) {
	char buf[64]{};
	std::snprintf( buf, sizeof( buf ), "%.*f", decimals, value );
	return std::string( buf );
}

[[nodiscard]] inline const std::vector<float>*
findSafetyCurve( const std::map<std::string, std::vector<float>>& curves, const std::string& name ) noexcept {
	const auto it = curves.find( name );
	return ( it != curves.end() && !it->second.empty() ) ? &it->second : nullptr;
}

[[nodiscard]] inline double sampleSafetyCurve( const std::vector<float>* curve, uint32_t frame,
											   double fallback ) noexcept {
	if ( !curve || curve->empty() )
		return fallback;
	const size_t idx = std::min<size_t>( frame, curve->size() - 1u );
	const double v = double( ( *curve )[idx] );
	return std::isfinite( v ) ? v : fallback;
}

struct WcagFlashAnalysis {
	double peakFlashesPerSec = 0.;
	uint32_t peakTransitionsInWindow = 0u;
	uint32_t totalTransitions = 0u;
	uint32_t firstViolationFrame = 0u;
	bool violated = false;
};

// WCAG 2.3.1 / ITU-R BT.1702 general-flash opposing-transition detector.
// A general flash is a pair of opposing transitions in relative luminance L in [0, 1] where
// |delta L| >= lumThreshold (default 0.10) and the darker of the two states is < 0.80.
// More than maxFlashesPerSec flash pairs (i.e. > 2 * maxFlashesPerSec opposing transitions) in any
// half-open 1.0-second window violates WCAG 2.3.1 / ITU-R BT.1702.
[[nodiscard]] inline WcagFlashAnalysis evaluateWcagFlashSeries( const std::vector<double>& lum01, double rate,
																double lumThreshold, double maxFlashesPerSec ) {
	WcagFlashAnalysis out{};
	if ( lum01.size() < 2u || rate <= 0. )
		return out;

	static constexpr double kDarkStateCeiling = 0.80;
	const double thresh = std::clamp( lumThreshold, 0.02, 0.50 );
	const double limitHz = std::clamp( maxFlashesPerSec, 0.5, 10.0 );

	std::vector<uint32_t> transitionFrames;
	transitionFrames.reserve( lum01.size() / 2u + 1u );

	const double firstL = std::clamp( lum01[0], 0., 1. );
	int dir = 0; // 0 = undecided, +1 = last confirmed transition was rising, -1 = falling
	double minL = firstL;
	double maxL = firstL;
	double extremeL = firstL;

	for ( uint32_t i = 1u; i < uint32_t( lum01.size() ); ++i ) {
		const double curL = std::clamp( lum01[i], 0., 1. );
		if ( dir == 0 ) {
			if ( curL - minL >= thresh && minL < kDarkStateCeiling ) {
				transitionFrames.push_back( i );
				dir = 1;
				extremeL = curL;
			} else if ( maxL - curL >= thresh && curL < kDarkStateCeiling ) {
				transitionFrames.push_back( i );
				dir = -1;
				extremeL = curL;
			} else {
				minL = std::min( minL, curL );
				maxL = std::max( maxL, curL );
			}
		} else if ( dir > 0 ) {
			if ( curL > extremeL ) {
				extremeL = curL;
			} else if ( extremeL - curL >= thresh && curL < kDarkStateCeiling ) {
				transitionFrames.push_back( i );
				dir = -1;
				extremeL = curL;
			}
		} else {
			if ( curL < extremeL ) {
				extremeL = curL;
			} else if ( curL - extremeL >= thresh && extremeL < kDarkStateCeiling ) {
				transitionFrames.push_back( i );
				dir = 1;
				extremeL = curL;
			}
		}
	}

	out.totalTransitions = uint32_t( transitionFrames.size() );
	if ( transitionFrames.empty() )
		return out;

	// Sliding half-open 1.0-second window [t_start, t_start + 1.0) over opposing transitions.
	size_t head = 0u;
	for ( size_t tail = 0u; tail < transitionFrames.size(); ++tail ) {
		const double tTail = double( transitionFrames[tail] ) / rate;
		while ( head < tail && ( tTail - double( transitionFrames[head] ) / rate ) >= 1.0 - 1.e-6 )
			++head;
		const uint32_t count = uint32_t( tail - head + 1u );
		const double flashesPerSec = 0.5 * double( count );
		if ( count > out.peakTransitionsInWindow ) {
			out.peakTransitionsInWindow = count;
			out.peakFlashesPerSec = flashesPerSec;
		}
		if ( flashesPerSec > limitHz + 1.e-6 && !out.violated ) {
			out.violated = true;
			out.firstViolationFrame = transitionFrames[tail];
		}
	}
	return out;
}

} // namespace detail

// Audits every performed frame sequence against WCAG 2.3.1 / ITU-R BT.1702 photosensitive bounds,
// strobe-rate ceilings, and reduced-motion / vestibular camera roll & FOV-warp spike limits.
inline void auditStageSafety( const Document& document, const Show& show, Recorder& record, double rate,
							  Faults& faults ) {
	const uint32_t frames = record.frameCount();
	if ( frames < 2u || rate <= 0. )
		return;

	const automation::SafetyGovernorProfile& safety = show.safetyProfile();
	const double maxFlashesHz = std::clamp( double( safety.maxFlashesPerSec ), 0.5, 10.0 );
	const double lumThresh = std::clamp( double( safety.flashLuminanceDeltaThreshold ), 0.02, 0.50 );
	const bool reducedMotion = ( safety.reducedMotionEnabled != 0u );
	const double rmMaxRollDeg = std::clamp( double( safety.reducedMotionMaxDutchRollDeg ), 0.0, 30.0 );
	const double rmMaxFovWarp = std::clamp( double( safety.reducedMotionMaxFovWarpDelta ), 0.0, 0.50 );
	const double rmMaxTrauma = std::clamp( double( safety.reducedMotionMaxTrauma01 ), 0.0, 1.0 );

	// Always-on severe vestibular comfort spike thresholds (applied even when reduced-motion is off).
	static constexpr double kSpikeRollStepDeg = 15.0;
	static constexpr double kSpikeRollVelDps = 180.0;
	static constexpr double kSpikeFovWarpStep = 0.25;

	const auto& allValues = record.recordedValues();

	const auto emitSafety = [&]( const std::string& thingId, const std::string& path, const std::string& eventTag,
								 uint32_t firstFrame, std::string message ) {
		faults.push_back( { thingId, path, std::move( message ) } );
		record.eventAt( firstFrame, "safety", thingId, eventTag );
	};

	// --- 1. Show (UniversalAutomationDirector) audit ------------------------------------------------
	{
		const auto showIt = allValues.find( "show" );
		const std::map<std::string, std::vector<float>>* showCurves =
			( showIt != allValues.end() ) ? &showIt->second : nullptr;

		// 1a. Strobe frequency ceiling (> maxFlashesHz).
		double peakStrobeHz = 0.;
		uint32_t firstStrobeFrame = show.firstStrobeClampFrame();
		bool strobeViolated = ( show.strobeClampFrames() > 0u );
		if ( showCurves ) {
			if ( const auto* strobeCurve = detail::findSafetyCurve( *showCurves, "LightingStrobeRateHz" ) ) {
				for ( uint32_t f = 0u; f < frames; ++f ) {
					const double hz = detail::sampleSafetyCurve( strobeCurve, f, 0. );
					if ( hz > peakStrobeHz )
						peakStrobeHz = hz;
					if ( hz > maxFlashesHz + 1.e-4 && !strobeViolated ) {
						strobeViolated = true;
						firstStrobeFrame = f;
					}
				}
			}
		}
		if ( strobeViolated ) {
			std::string msg = "WCAG 2.3.1 / ITU-R BT.1702 strobe frequency violation: ";
			if ( peakStrobeHz > maxFlashesHz + 1.e-4 ) {
				msg += "peak " + detail::safetyNum( peakStrobeHz ) + " Hz exceeds " + detail::safetyNum( maxFlashesHz ) +
					   " Hz limit";
			} else {
				msg += "strobe command exceeded " + detail::safetyNum( maxFlashesHz ) + " Hz limit (" +
					   std::to_string( show.strobeClampFrames() ) + " frame(s) clamped by safety governor)";
			}
			msg += " (first at " + detail::safetyNum( double( firstStrobeFrame ) / rate ) +
				   " s); keep LightingStrobeRateHz <= " + detail::safetyNum( maxFlashesHz ) + " Hz";
			emitSafety( "show", "safety.strobe_rate", "strobe_rate", firstStrobeFrame, std::move( msg ) );
		}

		// 1b. Show composite luminance & key dimmer WCAG 2.3.1 / ITU-R BT.1702 flash rate.
		detail::WcagFlashAnalysis showFlash{};
		if ( showCurves ) {
			const auto* keyC = detail::findSafetyCurve( *showCurves, "LightingKeyDimmer01" );
			const auto* fillC = detail::findSafetyCurve( *showCurves, "LightingFillDimmer01" );
			const auto* rimC = detail::findSafetyCurve( *showCurves, "LightingRimDimmer01" );
			const auto* wallC = detail::findSafetyCurve( *showCurves, "LedWallBrightnessScale" );
			const auto* ceilC = detail::findSafetyCurve( *showCurves, "LedCeilingSoftbox01" );
			const auto* beamC = detail::findSafetyCurve( *showCurves, "VolumetricBeamIntensity01" );
			const auto* expC = detail::findSafetyCurve( *showCurves, "CameraExposureBiasEv" );
			const auto* isoC = detail::findSafetyCurve( *showCurves, "CinemaDualIsoGainEv" );

			std::vector<double> compositeLum( frames, 0.5 );
			std::vector<double> keyLum( frames, 1.0 );
			for ( uint32_t f = 0u; f < frames; ++f ) {
				const double k = std::max( 0., detail::sampleSafetyCurve( keyC, f, 1.0 ) );
				const double fi = std::max( 0., detail::sampleSafetyCurve( fillC, f, 1.0 ) );
				const double r = std::max( 0., detail::sampleSafetyCurve( rimC, f, 1.0 ) );
				const double w = std::max( 0., detail::sampleSafetyCurve( wallC, f, 1.0 ) );
				const double c = std::max( 0., detail::sampleSafetyCurve( ceilC, f, 0.0 ) );
				const double b = std::max( 0., detail::sampleSafetyCurve( beamC, f, 0.0 ) );
				const double ev = detail::sampleSafetyCurve( expC, f, 0.0 ) + detail::sampleSafetyCurve( isoC, f, 0.0 );
				const double rawBase = 0.65 * k + 0.20 * fi + 0.15 * w + 0.08 * r + 0.08 * c + 0.08 * b;
				const double energy = std::max( 0., rawBase * std::exp2( std::clamp( ev, -12., 12. ) ) );
				compositeLum[f] = energy / ( 1.0 + energy );
				keyLum[f] = std::clamp( k, 0., 1. );
			}
			const detail::WcagFlashAnalysis compRes =
				detail::evaluateWcagFlashSeries( compositeLum, rate, lumThresh, maxFlashesHz );
			const detail::WcagFlashAnalysis keyRes =
				detail::evaluateWcagFlashSeries( keyLum, rate, lumThresh, maxFlashesHz );
			showFlash = ( keyRes.peakFlashesPerSec > compRes.peakFlashesPerSec ) ? keyRes : compRes;
		}
		if ( showFlash.violated || show.flashClampFrames() > 0u ) {
			const uint32_t firstFrame = showFlash.violated ? showFlash.firstViolationFrame : show.firstFlashClampFrame();
			std::string msg = "WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash violation: ";
			if ( showFlash.violated ) {
				msg += "peak " + detail::safetyNum( showFlash.peakFlashesPerSec ) + " flashes/s (" +
					   std::to_string( showFlash.peakTransitionsInWindow ) + " opposing transitions/s) exceeds " +
					   detail::safetyNum( maxFlashesHz ) + " Hz limit";
			} else {
				msg += "attempted luminance transitions exceeded " + detail::safetyNum( maxFlashesHz ) + " Hz limit (" +
					   std::to_string( show.flashClampFrames() ) + " frame(s) clamped by safety governor)";
			}
			msg += " (first at " + detail::safetyNum( double( firstFrame ) / rate ) +
				   " s); reduce flash rate to <= " + detail::safetyNum( maxFlashesHz ) +
				   " Hz or keep luminance delta below " + detail::safetyNum( lumThresh * 100., 0 ) + "%";
			emitSafety( "show", "safety.wcag_flash", "wcag_flash", firstFrame, std::move( msg ) );
		}

		// 1c. Show reduced-motion / roll / FOV-warp comfort checks.
		if ( show.reducedMotionClampFrames() > 0u ) {
			const uint32_t firstFrame = show.firstReducedMotionClampFrame();
			emitSafety( "show", "safety.reduced_motion", "reduced_motion", firstFrame,
						"reduced-motion safety limit exceeded on show automation (" +
							std::to_string( show.reducedMotionClampFrames() ) +
							" frame(s) clamped, first at " + detail::safetyNum( double( firstFrame ) / rate ) +
							" s); keep Dutch roll <= " + detail::safetyNum( rmMaxRollDeg, 1 ) +
							" deg, FOV warp delta <= " + detail::safetyNum( rmMaxFovWarp * 100., 0 ) +
							"%, and trauma <= " + detail::safetyNum( rmMaxTrauma ) );
		}
		if ( showCurves ) {
			if ( const auto* rollC = detail::findSafetyCurve( *showCurves, "CameraDutchRollDeg" ) ) {
				double peakStep = 0., peakVel = 0.;
				uint32_t firstSpikeFrame = 0u;
				bool spiked = false;
				double prev = detail::sampleSafetyCurve( rollC, 0u, 0. );
				for ( uint32_t f = 1u; f < frames; ++f ) {
					const double cur = detail::sampleSafetyCurve( rollC, f, prev );
					const double step = std::abs( cur - prev );
					const double vel = step * rate;
					if ( step > peakStep )
						peakStep = step;
					if ( vel > peakVel )
						peakVel = vel;
					if ( ( step > kSpikeRollStepDeg || vel > kSpikeRollVelDps ) && !spiked ) {
						spiked = true;
						firstSpikeFrame = f;
					}
					prev = cur;
				}
				if ( spiked ) {
					emitSafety( "show", "safety.camera_roll", "camera_roll", firstSpikeFrame,
								"camera roll comfort spike on show: " + detail::safetyNum( peakStep, 1 ) +
									" deg single-frame jump (" + detail::safetyNum( peakVel, 0 ) +
									" deg/s, first at " + detail::safetyNum( double( firstSpikeFrame ) / rate ) +
									" s); ramp CameraDutchRollDeg smoothly" );
				}
			}
			if ( const auto* warpC = detail::findSafetyCurve( *showCurves, "CameraFovWarpFactor" ) ) {
				double peakStep = 0.;
				uint32_t firstSpikeFrame = 0u;
				bool spiked = false;
				double prev = detail::sampleSafetyCurve( warpC, 0u, 1. );
				for ( uint32_t f = 1u; f < frames; ++f ) {
					const double cur = detail::sampleSafetyCurve( warpC, f, prev );
					const double step = std::abs( cur - prev );
					if ( step > peakStep )
						peakStep = step;
					if ( step > kSpikeFovWarpStep && !spiked ) {
						spiked = true;
						firstSpikeFrame = f;
					}
					prev = cur;
				}
				if ( spiked ) {
					emitSafety( "show", "safety.fov_warp", "fov_warp", firstSpikeFrame,
								"camera FOV-warp comfort spike on show: " + detail::safetyNum( peakStep * 100., 1 ) +
									"% single-frame FOV warp jump exceeds " +
									detail::safetyNum( kSpikeFovWarpStep * 100., 0 ) + "% limit (first at " +
									detail::safetyNum( double( firstSpikeFrame ) / rate ) +
									" s); smooth CameraFovWarpFactor transitions" );
				}
			}
		}
	}

	// --- 2. Per-item audits (lights, gaffer rigs, DI power windows, cameras) -----------------------
	for ( const Item& item : document.items ) {
		const auto thingIt = allValues.find( item.id );
		if ( thingIt == allValues.end() )
			continue;
		const auto& curves = thingIt->second;

		// 2a. Lighting rigs: strobe rate + WCAG 2.3.1 / ITU-R BT.1702 luminance flash rate.
		if ( item.kind == "light.light" ) {
			if ( const auto* strobeC = detail::findSafetyCurve( curves, "strobeRateHz" ) ) {
				double peakHz = 0.;
				uint32_t firstFrame = 0u;
				bool violated = false;
				for ( uint32_t f = 0u; f < frames; ++f ) {
					const double hz = detail::sampleSafetyCurve( strobeC, f, 0. );
					if ( hz > peakHz )
						peakHz = hz;
					if ( hz > maxFlashesHz + 1.e-4 && !violated ) {
						violated = true;
						firstFrame = f;
					}
				}
				if ( violated ) {
					emitSafety( item.id, "safety.strobe_rate", "strobe_rate", firstFrame,
								"WCAG 2.3.1 / ITU-R BT.1702 strobe violation on light '" + item.id + "': peak " +
									detail::safetyNum( peakHz ) + " Hz exceeds " + detail::safetyNum( maxFlashesHz ) +
									" Hz limit (first at " + detail::safetyNum( double( firstFrame ) / rate ) +
									" s); lower strobeRateHz to <= " + detail::safetyNum( maxFlashesHz ) + " Hz" );
				}
			}

			detail::WcagFlashAnalysis best{};
			if ( const auto* dimC = detail::findSafetyCurve( curves, "dimmerCommand01" ) ) {
				std::vector<double> lum( frames, 0. );
				for ( uint32_t f = 0u; f < frames; ++f )
					lum[f] = std::clamp( detail::sampleSafetyCurve( dimC, f, 0. ), 0., 1. );
				best = detail::evaluateWcagFlashSeries( lum, rate, lumThresh, maxFlashesHz );
			}
			if ( const auto* nitsC = detail::findSafetyCurve( curves, "luminanceNits" ) ) {
				double peakNits = 0.;
				for ( uint32_t f = 0u; f < frames; ++f )
					peakNits = std::max( peakNits, std::max( 0., detail::sampleSafetyCurve( nitsC, f, 0. ) ) );
				if ( peakNits > 1.e-3 ) {
					const double scale = std::max( peakNits, 100. );
					std::vector<double> lum( frames, 0. );
					for ( uint32_t f = 0u; f < frames; ++f )
						lum[f] = std::clamp( std::max( 0., detail::sampleSafetyCurve( nitsC, f, 0. ) ) / scale, 0., 1. );
					const detail::WcagFlashAnalysis nitsRes =
						detail::evaluateWcagFlashSeries( lum, rate, lumThresh, maxFlashesHz );
					if ( nitsRes.peakFlashesPerSec > best.peakFlashesPerSec )
						best = nitsRes;
				}
			}
			if ( best.violated ) {
				emitSafety( item.id, "safety.wcag_flash", "wcag_flash", best.firstViolationFrame,
							"WCAG 2.3.1 / ITU-R BT.1702 flash violation on light '" + item.id + "': peak " +
								detail::safetyNum( best.peakFlashesPerSec ) + " flashes/s (" +
								std::to_string( best.peakTransitionsInWindow ) + " opposing transitions/s) exceeds " +
								detail::safetyNum( maxFlashesHz ) + " Hz limit (first at " +
								detail::safetyNum( double( best.firstViolationFrame ) / rate ) +
								" s); slow dimmer modulation to <= " + detail::safetyNum( maxFlashesHz ) +
								" Hz or keep luminance delta below " + detail::safetyNum( lumThresh * 100., 0 ) + "%" );
			}
			continue;
		}

		// 2b. Gaffer rigs: subject illuminance (key + fill lux) flash rate.
		if ( item.kind == "gaffer.rig" ) {
			const auto* keyLuxC = detail::findSafetyCurve( curves, "achievedKeyLux" );
			const auto* fillLuxC = detail::findSafetyCurve( curves, "achievedFillLux" );
			if ( keyLuxC || fillLuxC ) {
				double peakLux = 0.;
				std::vector<double> totalLux( frames, 0. );
				for ( uint32_t f = 0u; f < frames; ++f ) {
					const double lux = std::max( 0., detail::sampleSafetyCurve( keyLuxC, f, 0. ) ) +
									   std::max( 0., detail::sampleSafetyCurve( fillLuxC, f, 0. ) );
					totalLux[f] = lux;
					peakLux = std::max( peakLux, lux );
				}
				if ( peakLux > 1.e-3 ) {
					const double scale = std::max( peakLux, 100. );
					std::vector<double> lum( frames, 0. );
					for ( uint32_t f = 0u; f < frames; ++f )
						lum[f] = std::clamp( totalLux[f] / scale, 0., 1. );
					const detail::WcagFlashAnalysis res =
						detail::evaluateWcagFlashSeries( lum, rate, lumThresh, maxFlashesHz );
					if ( res.violated ) {
						emitSafety( item.id, "safety.wcag_flash", "wcag_flash", res.firstViolationFrame,
									"WCAG 2.3.1 / ITU-R BT.1702 flash violation on gaffer rig '" + item.id + "': peak " +
										detail::safetyNum( res.peakFlashesPerSec ) + " flashes/s exceeds " +
										detail::safetyNum( maxFlashesHz ) + " Hz limit (first at " +
										detail::safetyNum( double( res.firstViolationFrame ) / rate ) + " s)" );
					}
				}
			}
			continue;
		}

		// 2c. DI power windows: graded IRE luminance flash rate.
		if ( item.kind == "di.power_window" ) {
			if ( const auto* ireC = detail::findSafetyCurve( curves, "lumaIre" ) ) {
				std::vector<double> lum( frames, 0. );
				for ( uint32_t f = 0u; f < frames; ++f )
					lum[f] = std::clamp( detail::sampleSafetyCurve( ireC, f, 0. ) / 100., 0., 1. );
				const detail::WcagFlashAnalysis res =
					detail::evaluateWcagFlashSeries( lum, rate, lumThresh, maxFlashesHz );
				if ( res.violated ) {
					emitSafety( item.id, "safety.wcag_flash", "wcag_flash", res.firstViolationFrame,
								"WCAG 2.3.1 / ITU-R BT.1702 flash violation on DI window '" + item.id + "': peak " +
									detail::safetyNum( res.peakFlashesPerSec ) + " flashes/s exceeds " +
									detail::safetyNum( maxFlashesHz ) + " Hz limit (first at " +
									detail::safetyNum( double( res.firstViolationFrame ) / rate ) + " s)" );
				}
			}
			continue;
		}

		// 2c-bis. Director intents: strobe rate ceiling on expanded intent targets.
		if ( item.kind == "show.intent" ) {
			if ( const auto* strobeC = detail::findSafetyCurve( curves, "LightingStrobeRateHz" ) ) {
				double peakHz = 0.;
				uint32_t firstFrame = 0u;
				bool violated = false;
				for ( uint32_t f = 0u; f < frames; ++f ) {
					const double hz = detail::sampleSafetyCurve( strobeC, f, 0. );
					if ( hz > peakHz )
						peakHz = hz;
					if ( hz > maxFlashesHz + 1.e-4 && !violated ) {
						violated = true;
						firstFrame = f;
					}
				}
				if ( violated ) {
					emitSafety( item.id, "safety.strobe_rate", "strobe_rate", firstFrame,
								"WCAG 2.3.1 / ITU-R BT.1702 strobe violation on intent '" + item.id + "': peak " +
									detail::safetyNum( peakHz ) + " Hz exceeds " + detail::safetyNum( maxFlashesHz ) +
									" Hz limit (first at " + detail::safetyNum( double( firstFrame ) / rate ) + " s)" );
				}
			}
			continue;
		}

		// 2d. Cameras: reduced-motion bounds + severe vestibular roll & FOV-warp spike checks.
		if ( item.kind == "camera.camera" ) {
			// Dutch roll checks.
			if ( const auto* rollC = detail::findSafetyCurve( curves, "dutchRollDeg" ) ) {
				double peakAbsRoll = 0., peakStep = 0., peakVel = 0.;
				uint32_t firstRmFrame = 0u, firstSpikeFrame = 0u;
				bool rmViolated = false, spikeViolated = false;
				double prev = detail::sampleSafetyCurve( rollC, 0u, 0. );
				for ( uint32_t f = 0u; f < frames; ++f ) {
					const double cur = detail::sampleSafetyCurve( rollC, f, prev );
					const double absRoll = std::abs( cur );
					if ( absRoll > peakAbsRoll )
						peakAbsRoll = absRoll;
					if ( reducedMotion && absRoll > rmMaxRollDeg + 1.e-4 && !rmViolated ) {
						rmViolated = true;
						firstRmFrame = f;
					}
					if ( f > 0u ) {
						const double step = std::abs( cur - prev );
						const double vel = step * rate;
						if ( step > peakStep )
							peakStep = step;
						if ( vel > peakVel )
							peakVel = vel;
						if ( ( step > kSpikeRollStepDeg || vel > kSpikeRollVelDps ) && !spikeViolated ) {
							spikeViolated = true;
							firstSpikeFrame = f;
						}
					}
					prev = cur;
				}
				if ( rmViolated ) {
					emitSafety( item.id, "safety.camera_roll", "camera_roll", firstRmFrame,
								"reduced-motion camera roll violation on '" + item.id + "': peak " +
									detail::safetyNum( peakAbsRoll, 1 ) + " deg exceeds " +
									detail::safetyNum( rmMaxRollDeg, 1 ) + " deg limit (first at " +
									detail::safetyNum( double( firstRmFrame ) / rate ) +
									" s); keep DutchRollDeg within +/-" + detail::safetyNum( rmMaxRollDeg, 1 ) + " deg" );
				} else if ( spikeViolated ) {
					emitSafety( item.id, "safety.camera_roll", "camera_roll", firstSpikeFrame,
								"camera roll comfort spike on '" + item.id + "': " +
									detail::safetyNum( peakStep, 1 ) + " deg single-frame jump (" +
									detail::safetyNum( peakVel, 0 ) + " deg/s, first at " +
									detail::safetyNum( double( firstSpikeFrame ) / rate ) +
									" s); smooth DutchRollDeg transitions to <= " +
									detail::safetyNum( kSpikeRollVelDps, 0 ) + " deg/s" );
				}
			}

			// FOV-warp checks from focal length & sensor width.
			const auto* focalC = detail::findSafetyCurve( curves, "effectiveFocalLengthMm" );
			if ( !focalC )
				focalC = detail::findSafetyCurve( curves, "focalLengthMm" );
			if ( focalC ) {
				const auto* sensorC = detail::findSafetyCurve( curves, "sensorWidthMm" );
				const auto tanHalfFov = [&]( uint32_t f ) {
					const double fl = std::max( 1.0, detail::sampleSafetyCurve( focalC, f, 35.0 ) );
					const double sw = std::max( 1.0, detail::sampleSafetyCurve( sensorC, f, 36.0 ) );
					return sw / ( 2.0 * fl );
				};
				const double baseFov = tanHalfFov( 0u );
				double prevFov = baseFov;
				double peakRmDelta = 0., peakStepDelta = 0.;
				uint32_t firstRmFrame = 0u, firstSpikeFrame = 0u;
				bool rmViolated = false, spikeViolated = false;

				for ( uint32_t f = 1u; f < frames; ++f ) {
					const double curFov = tanHalfFov( f );
					const double deltaFromBase = std::abs( curFov / std::max( baseFov, 1.e-6 ) - 1.0 );
					const double stepDelta = std::abs( curFov / std::max( prevFov, 1.e-6 ) - 1.0 );
					if ( deltaFromBase > peakRmDelta )
						peakRmDelta = deltaFromBase;
					if ( stepDelta > peakStepDelta )
						peakStepDelta = stepDelta;
					if ( reducedMotion && deltaFromBase > rmMaxFovWarp + 1.e-4 && !rmViolated ) {
						rmViolated = true;
						firstRmFrame = f;
					}
					if ( stepDelta > kSpikeFovWarpStep && !spikeViolated ) {
						spikeViolated = true;
						firstSpikeFrame = f;
					}
					prevFov = curFov;
				}
				if ( rmViolated ) {
					emitSafety( item.id, "safety.fov_warp", "fov_warp", firstRmFrame,
								"reduced-motion FOV-warp violation on '" + item.id + "': peak " +
									detail::safetyNum( peakRmDelta * 100., 1 ) + "% FOV shift exceeds " +
									detail::safetyNum( rmMaxFovWarp * 100., 0 ) + "% limit (first at " +
									detail::safetyNum( double( firstRmFrame ) / rate ) +
									" s); limit zoom/FOV warp under reduced-motion mode" );
				} else if ( spikeViolated ) {
					emitSafety( item.id, "safety.fov_warp", "fov_warp", firstSpikeFrame,
								"camera FOV-warp comfort spike on '" + item.id + "': " +
									detail::safetyNum( peakStepDelta * 100., 1 ) +
									"% single-frame FOV jump exceeds " +
									detail::safetyNum( kSpikeFovWarpStep * 100., 0 ) + "% limit (first at " +
									detail::safetyNum( double( firstSpikeFrame ) / rate ) +
									" s); ramp focalLengthMm smoothly across frames" );
				}
			}

			// Reduced-motion handheld trauma check.
			if ( reducedMotion ) {
				if ( const auto* traumaC = detail::findSafetyCurve( curves, "handheldTraumaAmplitude" ) ) {
					double peakTrauma = 0.;
					uint32_t firstFrame = 0u;
					bool violated = false;
					for ( uint32_t f = 0u; f < frames; ++f ) {
						const double t = detail::sampleSafetyCurve( traumaC, f, 0. );
						if ( t > peakTrauma )
							peakTrauma = t;
						if ( t > rmMaxTrauma + 1.e-4 && !violated ) {
							violated = true;
							firstFrame = f;
						}
					}
					if ( violated ) {
						emitSafety( item.id, "safety.reduced_motion", "reduced_motion", firstFrame,
									"reduced-motion handheld trauma violation on '" + item.id + "': peak " +
										detail::safetyNum( peakTrauma ) + " exceeds " + detail::safetyNum( rmMaxTrauma ) +
										" limit (first at " + detail::safetyNum( double( firstFrame ) / rate ) + " s)" );
					}
				}
			}
		}
	}
}

} // namespace orra::stage
