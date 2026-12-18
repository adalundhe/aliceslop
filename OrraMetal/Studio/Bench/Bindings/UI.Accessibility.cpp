// UI: text that can be read against what is behind it, sound that can be seen, and panels that stand in the world.

#include "Studio/Bench/Bind.hpp"
#include "Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace engine::ui::frontier;

namespace {

// --- Contrast -----------------------------------------------------------------------------------------

// A colour in sRGB, each part from 0 to 1.
struct Colour {
	float red01 = 0.f, green01 = 0.f, blue01 = 0.f, alpha01 = 1.f;

	[[nodiscard]] UiRgba rgba() const noexcept { return { red01, green01, blue01, alpha01 }; }
};

// Text of one colour on another. As it stands it is the engine test's pair that fails: slate on near-black.
struct Text {
	Colour foreground{ .28f, .30f, .42f, 1.f }, background{ .08f, .09f, .12f, 1.f };
	WcagConformanceLevel level = kWcagLevelAAA;
	bool largeText = false;
};

// What the check says of the pair, and the pair the engine makes of it to meet the ratio the level asks for.
struct Checked {
	WcagContrastReport report;
	WcagAdjustedPair adjusted;
};

// --- Captions and the sound radar ---------------------------------------------------------------------

// Somebody standing where the engine test stands, turned by yawDeg from facing along -z towards +x. The alarm to the
// left sounds again whenever alarm is switched on.
struct Listener {
	float yawDeg = 0.f;
	bool alarm = false;
};

struct Hearing {
	ClosedCaptionAndSoundRadar radar;
	bool alarmHeld = false;
};

struct CaptionShown {
	std::string speaker, caption;
	uint32_t priority = 0;
	float azimuthDeg = 0.f, remainingSec = 0.f;
};

struct Heard {
	uint32_t captionsShown = 0, captionsQueued = 0, arcsActive = 0;
	// The caption on top: the one of highest priority, and of those the latest.
	std::string topSpeaker;
	uint32_t topPriority = 0;
	float topAzimuthDeg = 0.f, topRemainingSec = 0.f;
	std::vector<CaptionShown> captions;
	std::vector<SoundRadarArcGpu> arcs;
};

[[nodiscard]] SpatialSoundCue cue( uint32_t speakerId, SoundRadarCategory category, uint32_t priority, UiVec3 at,
								   float durationSec, std::string_view speaker, std::string_view caption ) {
	SpatialSoundCue made{};
	made.speakerId = speakerId;
	made.category = category;
	made.priority = priority;
	made.worldPosition = at;
	made.loudness01 = .9f;
	made.durationSec = durationSec;
	made.speakerTag.assign( speaker );
	made.captionText.assign( caption );
	return made;
}

const SpatialSoundCue alarmCue = cue( 3u, kSoundCategoryHazard, 10u, UiVec3{ 0.f, 1.7f, 5.f }, 2.5f, "Alarm", "Incoming mortar!" );

// --- A panel in the world -----------------------------------------------------------------------------

// The engine test's two panels, two metres in front of the origin: a flat one of 2 by 1 m, and a curved one of 1 m
// high on a cylinder of 2 m radius over a quarter turn. Somebody looks at the chosen one from eyeM, turned by yawDeg
// to the right and pitchDeg up from looking along -z. As it stands they look at the flat panel's (0.3, 0.3).
struct Look {
	DiegeticSurfaceShape shape = kDiegeticShapePlanar;
	UiVec3 eyeM{ 0.f, 1.5f, 1.f };
	float yawDeg = -7.595f, pitchDeg = 3.776f;
	float accessibilityUiScale = 1.f;
};

[[nodiscard]] DiegeticUiWorld panels( const AccessibilityHapticsInputAndDiegeticUiConfig& config ) {
	DiegeticUiWorld world;
	world.configure( config );
	DiegeticPanelSpec flat{};
	flat.shape = kDiegeticShapePlanar;
	flat.centerY = 1.5f;
	flat.centerZ = -2.f;
	flat.widthMeters = 2.f;
	flat.heightMeters = 1.f;
	flat.pixelWidth = 1000.f;
	flat.pixelHeight = 500.f;
	const uint32_t first = world.registerPanel( flat );
	(void)world.addWidget( first, DiegeticWidgetRect{ 100u, UiRect2D{ 0.f, 0.f, 1000.f, 500.f }, 1, true, true } );
	(void)world.addWidget( first, DiegeticWidgetRect{ 200u, UiRect2D{ 200.f, 100.f, 200.f, 100.f }, 5, true, true } );
	DiegeticPanelSpec curved{};
	curved.shape = kDiegeticShapeCurvedCylinder;
	curved.centerY = 1.5f;
	curved.centerZ = -2.f;
	curved.heightMeters = 1.f;
	curved.cylinderRadiusMeters = 2.f;
	curved.arcAngleRad = kAhidUiHalfPi;
	curved.pixelWidth = 1200.f;
	curved.pixelHeight = 600.f;
	const uint32_t second = world.registerPanel( curved );
	(void)world.addWidget( second, DiegeticWidgetRect{ 77u, UiRect2D{ 800.f, 100.f, 200.f, 120.f }, 2, true, true } );
	return world;
}

const orra::bench::Bound accessibility{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp";

	bind.at( header, "WCAG 2.1 contrast check and foreground adjustment" )
		.config<AccessibilityHapticsInputAndDiegeticUiConfig>()
		.input<Text>()
		.answer( []( const Text& in, const AccessibilityHapticsInputAndDiegeticUiConfig& config ) {
			Checked out;
			out.report = WcagContrastEngine::verify( in.foreground.rgba(), in.background.rgba(), in.level, in.largeText, config );
			out.adjusted = WcagContrastEngine::autoAdjust( in.foreground.rgba(), in.background.rgba(), out.report.requiredRatio );
			return out;
		} )
		.sweep( "foreground.green01", 0., 1. );

	bind.at( header, "Closed captions and directional sound radar by priority", "Radar" )
		.config<AccessibilityHapticsInputAndDiegeticUiConfig>()
		.input<Listener>()
		.limit( "yawDeg", -180., 180. )
		.make( []( const AccessibilityHapticsInputAndDiegeticUiConfig& config ) {
			auto made = std::make_unique<Hearing>();
			made->radar.configure( config );
			return made;
		} )
		.step( []( Hearing& hearing, const Listener& in, const orra::bench::Moment& now ) {
			const float yaw = in.yawDeg * kAhidUiDegToRad;
			const UiVec3 at{ 10.f, 1.7f, 5.f }, forward{ std::sin( yaw ), 0.f, -std::cos( yaw ) },
				right{ std::cos( yaw ), 0.f, std::sin( yaw ) };
			// The engine test's four sounds, heard at once: wind to the right, a scout ahead, the alarm to the left
			// and boots behind.
			if ( now.step == 0 ) {
				for ( const SpatialSoundCue& each :
					  { cue( 1u, kSoundCategoryAmbient, 1u, UiVec3{ 15.f, 1.7f, 5.f }, 1.2f, "Wind", "Gust blows" ),
						cue( 2u, kSoundCategorySpeech, 6u, UiVec3{ 10.f, 1.7f, -3.f }, 4.f, "Scout", "Hold position!" ), alarmCue,
						cue( 4u, kSoundCategoryFootstep, 3u, UiVec3{ 10.f, 1.7f, 12.f }, 1.f, "Guard", "Heavy boots" ) } )
					hearing.radar.submitSoundEvent( each, at, forward, right );
			}
			if ( in.alarm && !std::exchange( hearing.alarmHeld, true ) )
				hearing.radar.submitSoundEvent( alarmCue, at, forward, right );
			hearing.alarmHeld = in.alarm;
			hearing.radar.tick( float( now.dt ) );

			Heard out;
			const auto shown = hearing.radar.visibleCaptions();
			out.captionsShown = uint32_t( shown.size() );
			out.captionsQueued = uint32_t( hearing.radar.allActiveCaptions().size() );
			out.arcsActive = uint32_t( hearing.radar.activeRadarArcs().size() );
			for ( const ActiveCaptionEntry& each : shown )
				out.captions.push_back( { std::string( each.speakerTag.view() ), std::string( each.captionText.view() ), each.priority,
										  each.azimuthDeg, each.remainingSec } );
			if ( !out.captions.empty() ) {
				out.topSpeaker = out.captions.front().speaker;
				out.topPriority = out.captions.front().priority;
				out.topAzimuthDeg = out.captions.front().azimuthDeg;
				out.topRemainingSec = out.captions.front().remainingSec;
			}
			const auto arcs = hearing.radar.activeRadarArcs();
			out.arcs.assign( arcs.begin(), arcs.end() );
			return out;
		} )
		// Somebody turns half towards the alarm once the first captions have gone, and it sounds again.
		.over( "yawDeg", { { 0., 0. }, { 1.5, 0. }, { 2.8, -45. } } )
		.over( "alarm", { { 0., 0. }, { 3., 0. }, { 3., 1. }, { 3.2, 1. }, { 3.2, 0. } } )
		.during( 5., 60. );

	bind.at( header, "Ray hit on a flat or curved world-space panel", "Panel" )
		.config<AccessibilityHapticsInputAndDiegeticUiConfig>()
		.input<Look>()
		.limit( "yawDeg", -90., 90. )
		.limit( "pitchDeg", -60., 60. )
		.limit( "accessibilityUiScale", .25, 4. )
		.make( []( const AccessibilityHapticsInputAndDiegeticUiConfig& config ) { return panels( config ); } )
		.answer( []( const DiegeticUiWorld& world, const Look& in ) {
			const float yaw = in.yawDeg * kAhidUiDegToRad, pitch = in.pitchDeg * kAhidUiDegToRad;
			const UiVec3 direction{ std::cos( pitch ) * std::sin( yaw ), std::sin( pitch ), -std::cos( pitch ) * std::cos( yaw ) };
			return world.raycastPanel( in.shape == kDiegeticShapePlanar ? 0u : 1u, in.eyeM, direction, in.accessibilityUiScale );
		} )
		.sweep( "yawDeg", -25., 25. );
} };

} // namespace
