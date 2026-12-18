// Input: triggers that push back, hands that are felt and devices faster than a frame.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"

using namespace engine::input::frontier;
using Config = AdaptiveHapticsAndSubframeInputConfig;

namespace {

// --- A trigger ----------------------------------------------------------------------------------------

struct Pull {
	float travel01 = .5f, travelVelPerSec = 0.f;
	double timeSec = 0.;
};

struct Felt {
	AdaptiveTriggerSample sample{};
	std::vector<float> forceCurve01;
};

// --- A mouse ------------------------------------------------------------------------------------------

struct Hand {
	float velPxPerSec = 0.f, jitterPx = .15f, predictMs = 8.f;
};

struct Mouse {
	SubframeInputStream stream;
	double posPx = 0.;
	uint64_t nowNs = 1'000'000'000;
	uint64_t samples = 0;

	explicit Mouse( const Config& config ) : stream( config ) {}
};

// Where the hand has the cursor, where the filter has it, and where it is said to be by the time it is seen.
struct Tracked {
	float handPx = 0.f, filteredPx = 0.f, predictedPx = 0.f, filteredVelPxPerSec = 0.f;
	uint32_t eventsResolved = 0;
	uint64_t droppedEvents = 0;
};

// --- A voice coil -------------------------------------------------------------------------------------

struct Drive {
	bool impulse = false;
	float carrierAmp01 = 0.f, carrierFreqHz = 145.f;
};

struct Coils {
	HdVoiceCoilHapticsSynth synth;
	bool held = false;
};

struct Waves {
	float left = 0.f, right = 0.f;
	uint32_t activeImpulses = 0;
};

// --- Buttons ------------------------------------------------------------------------------------------

// Two taps inside one frame, by the share of it that is gone.
struct Taps {
	float press01 = .1f, release01 = .2f, secondPress01 = .5f, secondRelease01 = .7f;
	float frameMs = 16.667f;
};

struct Assisted {
	bool held = false;
	float rapidTapHz = 12.f;
};

struct Reached {
	bool direct = false, holdToToggle = false, rapidTap = false;
	bool rapidTapPulse = false;
};

const orra::bench::Bound input{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp";

	bind.at( header, "Adaptive trigger resistance by travel and mode" )
		.config<Config>()
		.input<Pull>()
		.input<AdaptiveTriggerProfile>( "profile", [] {
			// The break wall of the engine's own test.
			AdaptiveTriggerProfile start;
			start.mode = AdaptiveTriggerMode::BreakWallDetent;
			start.baseForce01 = .12f;
			start.peakForce01 = .95f;
			start.postBreakForce01 = .14f;
			return start;
		}() )
		.limit( "travelVelPerSec", 0., 10. )
		.limit( "timeSec", 0., 1. )
		.limit( "profile.curveExponent", .25, 8. )
		.limit( "profile.vibrationFreqHz", .5, 100. )
		.answer( []( const Pull& in, const AdaptiveTriggerProfile& profile, const Config& config ) {
			AdaptiveTriggerSynthesizer synth( config );
			synth.setProfile( TriggerSide::Right, profile );
			Felt out{ synth.evaluate( TriggerSide::Right, in.travel01, in.travelVelPerSec, in.timeSec ), {} };
			out.forceCurve01.resize( synth.configuredLutSamples() );
			(void)synth.sampleForceCurveLut( TriggerSide::Right, out.forceCurve01, in.timeSec, in.travelVelPerSec );
			return out;
		} )
		.line( "forceCurve01", "travel01", 0., 1. )
		.sweep( "travel01", 0., 1. );

	bind.at( header, "Damped Kalman cursor prediction through a flick", "Prediction" )
		.config<Config>()
		.input<Hand>()
		.limit( "velPxPerSec", -4000., 4000. )
		.limit( "jitterPx", 0., 5. )
		.limit( "predictMs", 0., 50. )
		.make( []( const Config& config ) { return Mouse( config ); } )
		// One step is one frame, with as many samples in it as the device sends.
		.step( []( Mouse& mouse, const Hand& in, const Config& config, float dt ) {
			const uint64_t from = mouse.nowNs, to = from + uint64_t( double( dt ) * 1.e9 );
			const uint64_t everyNs = 1'000'000'000ull / config.expectedPollingRateHz;
			while ( mouse.nowNs + everyNs <= to ) {
				mouse.nowNs += everyNs;
				mouse.posPx += double( in.velPxPerSec ) * double( everyNs ) * 1.e-9;
				const float jitter = ( mouse.samples++ & 1 ) ? -in.jitterPx : in.jitterPx;
				(void)mouse.stream.pushEvent( { mouse.nowNs, 1u, 0u, uint8_t( SubframeEventKind::CursorAbsolute ), 0u,
												float( mouse.posPx ) + jitter, 0.f, 0.f, 0u } );
			}
			mouse.nowNs = to;
			Tracked out;
			out.eventsResolved = mouse.stream.resolveFrame( from, to );
			out.handPx = float( mouse.posPx );
			out.filteredPx = mouse.stream.cursorFilteredPos().x;
			out.predictedPx = mouse.stream.predictCursorPos( in.predictMs ).x;
			out.filteredVelPxPerSec = mouse.stream.cursorVelocityPxPerSec().x;
			out.droppedEvents = mouse.stream.droppedEventCount();
			return out;
		} )
		// Still, then a flick of a third of a second, and still again.
		.over( "velPxPerSec", { { 0., 0. }, { .3, 0. }, { .35, 1200. }, { .6, 1200. }, { .65, 0. } } )
		.during( 1.5, 60. );

	bind.at( header, "Voice-coil impact chirp and carrier waveform", "Haptics" )
		.config<Config>()
		.input<Drive>()
		.input<HapticImpulseDesc>( "shape" )
		.limit( "carrierAmp01", 0., 1. )
		.limit( "shape.amplitude01", 0., 2. )
		.limit( "shape.panLR", -1., 1. )
		.make( []( const Config& config ) { return Coils{ HdVoiceCoilHapticsSynth( config ), false }; } )
		// A step renders the samples that fall into it, and the last of them is shown.
		.step( []( Coils& coils, const Drive& in, const HapticImpulseDesc& shape, const Config& config, float dt ) {
			const bool held = std::exchange( coils.held, in.impulse );
			if ( in.impulse && !held )
				coils.synth.triggerImpulse( shape );
			coils.synth.setContinuousCarrier( in.carrierAmp01, in.carrierFreqHz, in.carrierAmp01, in.carrierFreqHz );
			std::vector<float> left( std::max<size_t>( 1, size_t( std::lround( double( dt ) * config.hapticSampleRateHz ) ) ) ), right( left );
			coils.synth.renderStereoBlock( left, right );
			return Waves{ left.back(), right.back(), coils.synth.activeImpulseCount() };
		} )
		.over( "impulse", { { 0., 0. }, { .01, 1. }, { .02, 0. } } )
		.over( "carrierAmp01", { { 0., 0. }, { .1, 0. }, { .1, .25 } } )
		.during( .15, 4000. );

	bind.at( header, "Sub-frame tap timing and duty cycle", "Taps" )
		.config<Config>()
		.input<Taps>()
		.limit( "frameMs", 1., 100. )
		.answer( []( const Taps& in, const Config& config ) {
			SubframeInputStream stream( config );
			const uint64_t from = 1'000'000'000, frame = uint64_t( double( in.frameMs ) * 1.e6 );
			const auto push = [&]( float share, SubframeEventKind kind ) {
				(void)stream.pushEvent( { from + uint64_t( double( share ) * double( frame ) ), 1u, 11u, uint8_t( kind ), 0u, 1.f, 0.f, 0.f, 0u } );
			};
			push( in.press01, SubframeEventKind::ButtonPress );
			push( in.release01, SubframeEventKind::ButtonRelease );
			push( in.secondPress01, SubframeEventKind::ButtonPress );
			push( in.secondRelease01, SubframeEventKind::ButtonRelease );
			(void)stream.resolveFrame( from, from + frame );
			const SubframeButtonTiming* timing = stream.buttonTiming( 11u );
			return timing ? *timing : SubframeButtonTiming{};
		} )
		.sweep( "release01", .1, .5 );

	bind.at( header, "Hold-to-toggle and rapid-tap assist", "Assist" )
		.config<Config>()
		.input<Assisted>()
		.limit( "rapidTapHz", 0., 30. )
		.make( []( const Config& config, const Assisted& in ) {
			MultiDeviceRemapper remapper( config );
			const uint32_t profile = remapper.createProfile( "Assisted" );
			(void)remapper.addRule( profile, { kCtrlFaceSouth, 100u, AccessibilityAssistMode::Direct, 0.f } );
			(void)remapper.addRule( profile, { kCtrlLeftBumper, 101u, AccessibilityAssistMode::HoldToToggle, 0.f } );
			(void)remapper.addRule( profile, { kCtrlDPadDown, 102u, AccessibilityAssistMode::RapidTapAssist, in.rapidTapHz } );
			(void)remapper.setActiveProfile( profile );
			return remapper;
		} )
		.step( []( MultiDeviceRemapper& remapper, const Assisted& in, float dt ) {
			remapper.beginFrame( double( dt ) );
			const RemappedActionState tapped = remapper.evaluateControl( kCtrlDPadDown, in.held );
			return Reached{ remapper.evaluateControl( kCtrlFaceSouth, in.held ).active,
							remapper.evaluateControl( kCtrlLeftBumper, in.held ).active, tapped.active, tapped.pulseTriggered };
		} )
		// One button under three rules: held, let go, bounced and pressed again.
		.over( "held", { { .1, 0. }, { .1, 1. }, { .7, 0. }, { .9, 1. }, { .92, 0. }, { .935, 1. }, { 1.1, 0. }, { 1.3, 1. } } )
		.during( 1.6, 120. );
} };

} // namespace
