#pragma once
#include "Engine/Persistence/Frontier/AtomicFile.hpp"
#include "Engine/Core/Config.hpp"
#include "Game/Characters/Locomotion/Recovery.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Enemies/Applause.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <bitset>
#include <cstddef>
#include <optional>
#include <string_view>

namespace game::orra::enemies {

struct CastConfig {
	static constexpr int minimumSupportedSeconds = 60;
	int32_t encounterCount = 21;
	int32_t bellWidowIndex = 5;
	int32_t provostIndex = 20;
	int32_t widowActionId = 36;
	int32_t afterimageTicks = 192;
	int32_t minimumCampaignSeconds = 7200;
	float autosaveIntervalSeconds = 60.f;
	double strokeAccentPhase = 0.65;
	float witnessHalfHeightCm = 215.f;
	float incidentalRangeCapCm = 1000.f;
	float sightStepCm = 40.f;
	float strokeReleaseHoldScale = 0.56f;
	uint32_t crossingsWidth = 400u;
	uint32_t crossingsHeight = 300u;

	[[nodiscard]] static ::engine::core::ConfigResult<CastConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		CastConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.encounterCount = r.requireInt( "encounter_count", 1, 128 );
		cfg.bellWidowIndex = r.requireInt( "bell_widow_index", 0, 127 );
		cfg.provostIndex = r.requireInt( "provost_index", 0, 127 );
		cfg.widowActionId = r.requireInt( "widow_action_id", 0, 127 );
		cfg.afterimageTicks = r.requireInt( "afterimage_ticks", 1, 2400 );
		cfg.minimumCampaignSeconds = r.requireInt( "minimum_campaign_seconds", minimumSupportedSeconds, 86400 );
		cfg.autosaveIntervalSeconds = r.requireFloat( "autosave_interval_seconds", 5.f, 600.f );
		cfg.strokeAccentPhase = r.requireDouble( "stroke_accent_phase", 0.1, 0.95 );
		cfg.witnessHalfHeightCm = r.requireFloat( "witness_half_height_cm", 1.f, 3800.f );
		cfg.incidentalRangeCapCm = r.requireFloat( "incidental_range_cap_cm", 1.f, 3800.f );
		cfg.sightStepCm = r.requireFloat( "sight_step_cm", 1.f, 165.f );
		cfg.strokeReleaseHoldScale = r.requireFloat( "stroke_release_hold_scale", 0.1f, 1.f );
		cfg.crossingsWidth = r.requireUint( "crossings_width", 16u, 4096u );
		cfg.crossingsHeight = r.requireUint( "crossings_height", 16u, 4096u );
		// Roster, action and ORCP grid identities belong to the authored assets.
		constexpr CastConfig schema{};
		auto identity = [&]( bool matches, const char* key ) {
			if ( !matches )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, key,
						"Value conflicts with the authored performance or campaign format" );
		};
		identity( cfg.encounterCount == schema.encounterCount, "encounter_count" );
		identity( cfg.bellWidowIndex == schema.bellWidowIndex, "bell_widow_index" );
		identity( cfg.provostIndex == schema.provostIndex, "provost_index" );
		identity( cfg.widowActionId == schema.widowActionId, "widow_action_id" );
		// The answer opens at the join in widowPose, including on a repeated call.
		identity( cfg.strokeAccentPhase == schema.strokeAccentPhase, "stroke_accent_phase" );
		identity( cfg.crossingsWidth == schema.crossingsWidth, "crossings_width" );
		identity( cfg.crossingsHeight == schema.crossingsHeight, "crossings_height" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<CastConfig>( std::move( status ).error() );
		return ::engine::core::configOk<CastConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const CastConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<CastConfig>( "Enemies/Cast" );
	}
};

} // namespace game::orra::enemies

namespace orra {
using WitnessSettings = ::game::orra::enemies::CastConfig;
class City;
class Procession;

struct TravelState {
	V3 positionCm;
	float yawRadians;
};

// Views point only at immutable names and instructions. The title can
// keep a snapshot after an encounter ends or a different actor appears.
struct EncounterCue {
	std::string_view name, instruction;
	int count = 0, total = 0;
	bool apparition = false;
	bool operator==( const EncounterCue& ) const = default;
	std::string text() const;
};

// A window stays open across movement in and out of the permitted area.
// Instance zero means this encounter has no claim on the reply control.
struct ReplyCue {
	uint32_t instance = 0;
	V2 sourceCm{};
	bool open = false, eligible = false;
};

// Advance the same physical stroke through an early reply. A new
// preparation can use less of the next listen interval, but its accent
// must coincide with that interval's actual opening.
struct Stroke {
	uint32_t instance = 0;
	float phase = 0;
	bool second = false, interrupted = false;
	float start = 0;
	void release( float dt, float seconds, const WitnessSettings& settings = {} ) {
		if ( !instance )
			return;
		// Losing sight during preparation unwinds toward rest. A stroke
		// already past its accent continues through its own follow-through.
		interrupted = true;
		const float accent = float( settings.strokeAccentPhase );
		phase += ( phase >= accent ? float( 1. - settings.strokeAccentPhase ) : -accent ) * dt / seconds;
		if ( phase <= 0 || phase >= 1 )
			*this = {};
	}
	void advance( uint32_t key, float age, float hold, float reply, bool next, float dt,
				  const WitnessSettings& settings = {} ) {
		const float accent = float( settings.strokeAccentPhase );
		if ( instance != key )
			*this = {};
		if ( age < hold && ( phase >= accent || interrupted ) ) {
			release( dt, std::min( reply, hold * settings.strokeReleaseHoldScale ), settings );
			if ( instance ) {
				start = age;
				return;
			}
			start = age;
		} else if ( !instance || start > age ) {
			start = 0;
		}
		instance = key;
		second = next;
		interrupted = false;
		phase = age < hold ? accent * ( age - start ) / ( hold - start )
						   : accent + float( 1. - settings.strokeAccentPhase ) * ( age - hold ) / reply;
		phase = std::clamp( phase, 0.f, 1.f );
	}
	float frame() const { return phase + float( second ); }
	uint64_t digest() const {
		if ( !instance )
			return 0;
		uint64_t v = ( uint64_t( instance ) << 32 ) | std::bit_cast<uint32_t>( phase );
		return ( v ^ ( uint64_t( second ) << 63 ) ^ ( uint64_t( interrupted ) << 62 ) ) * 1099511628211ull ^
			   std::bit_cast<uint32_t>( start );
	}
};
inline constexpr int WidowAction = WitnessSettings{}.widowActionId;
struct Actor {
	uint32_t start, count; // index offset and number of indices
	V3 pos;
	float yaw;
	std::string_view name;
	float glow;
	uint32_t instance = 0; // stable across rendered frames
	bool bellCue = false;  // restrict glow to the bell mask in Vertex.uv.z
	int action = -1;	   // 0..35 procession type, 36 Bell Widow, -1 rigid
	float phase = 0;
	applause::Aim aim{};
	BodyLoad load{};
};

// A draw only. The original actor has already left the encounter and contact lists.
struct Afterimage {
	Actor actor;
	float elapsed; // fraction of the departure, [0,1)
};

// Marks 0–15 are witnesses. 16–19 are the four main encounters. The Bell
// Provost (20) is a separate sub-boss using the Bell Widow's authored model.
class Cast {
public:
	Cast() = default;
	explicit Cast( const WitnessSettings& profile ) : settings( profile ) {}
	static constexpr int encounters = WitnessSettings{}.encounterCount;
	static constexpr int bellWidow = WitnessSettings{}.bellWidowIndex;
	static constexpr int afterimageTicks = WitnessSettings{}.afterimageTicks;
	static constexpr int provost = WitnessSettings{}.provostIndex;
	int campaignSeconds() const { return settings.minimumCampaignSeconds; }
	bool campaignLocked() const { return active < campaignSeconds(); }
	static V3 sight( int index );
	static const char* title( int index );
	// World bounds of the named encounter, including both leads at the theatre.
	struct Framing {
		V3 centreCm, sizeCm;
	};
	static int reviewFrames( int index );
	Framing framing( int index ) const;
	static bool storyBlock( int x, int y );
	void load( const std::string& directory = "AliceSlop/Content/Orra/" );
	void step( float dt, V3 player, const City& city );
	V3 collide( V3 from, V3 to, float radius ) const;
	void setFixtures( std::span<const physics::Collider> boxes, V3 origin, V3 focus );
	bool needsFixtures() const { return !fixturesValid; }
	// Preserve owner and feature across changes in the number or order
	// of moving supports. Anonymous bounds belong to movement-only tests.
	struct Body {
		V3 centre, halfSize;
		uint32_t instance = 0;
		uint16_t site = 0;
	};
	std::span<const Body> contactBounds() const { return bodies; }
	void AddApparition( V3 feet, float radius, float height, uint32_t owner = 0, uint16_t site = 0 ) {
		if ( bool( owner ) != bool( site ) )
			throw std::invalid_argument( "Incomplete physical address" );
		bodies.push_back(
			{ feet + V3{ 0, 0, height * .5f }, V3{ radius, radius, height * .5f }, owner, site } );
	}
	bool interact( V3 player ); // press once during a supernatural reply
	const Afterimage* afterimage() const { return departure ? &*departure : nullptr; }
	EncounterCue prompt() const;
	ReplyCue replyCue() const;
	std::string status() const;
	bool announcing() const { return call.present || feedback > 0; }
	bool awaitingReply( int index ) const { return call.present && call.kind == index && call.waiting; }
	bool cleared( int index ) const;
	int objective() const;
	uint64_t digest() const;
	float activeSeconds() const { return float( active ); }
	void setReview( bool enabled );
	// Windowed play owns the path. Filming and tests never touch the user's save.
	// A partial write cannot discard an existing ledger, location or physiology.
	// ORCP 5 through 8 require both the Procession and recovery output. Older and
	// missing files clear it. A failed read leaves all three owners untouched.
	void save( const std::string& path, const Procession* procession = nullptr,
			   std::optional<TravelState> travel = std::nullopt, const Recovery* recovery = nullptr,
			   const ::engine::persistence::frontier::AtomicSaveJournalConfig& io = {} ) const;
	std::vector<uint8_t> serializeProgress( const std::string& path, const Procession* procession = nullptr,
											std::optional<TravelState> travel = std::nullopt,
											const Recovery* recovery = nullptr ) const;
	void markSaved() const noexcept {
		savedTime = active;
		changed = false;
	}
	std::optional<TravelState> restore( const std::string& path, Procession* procession = nullptr,
										std::optional<Recovery>* recovery = nullptr );
	bool dirty() const {
		return !review && ( changed || active - savedTime >= settings.autosaveIntervalSeconds );
	}
	Mesh mesh;
	std::vector<Actor> visible;

private:
	WitnessSettings settings;
	struct Model {
		uint32_t start = 0, count = 0;
		uint16_t parts = 0;
		V3 low{ 1e6f, 1e6f, 1e6f }, high{ -1e6f, -1e6f, -1e6f };
	};
	std::array<Model, 21> models{};
	void archive( const std::string& path, unsigned library );
	std::vector<Body> bodies;
	std::optional<physics::RigidIndex> fixtures;
	V3 fixtureOrigin{};
	bool fixturesValid = false;
	void invalidateFixtures() {
		fixtures.reset();
		fixturesValid = false;
	}
	Stroke ringing;
	std::optional<Afterimage> departure;
	double departureSeconds = 0;
	// A street crossing has a stable address. Only cleared encounters need
	// permanent state. Losing sight breaks a call after a short grace period.
	static constexpr std::size_t crossings = 400 * 300;
	std::bitset<crossings> silenced, reviewed;
	uint64_t ledgerDigest = 0, reviewDigest = 0;
	mutable bool changed = false;
	double active = 0;
	mutable double savedTime = 0;
	V3 previous{};
	bool tracking = false, review = false;
	void credit( double seconds );
	struct Call {
		int address = -1, kind = -1, answered = 0;
		float age = 0, lost = 0;
		V3 source{}, mark{}, player{};
		double attending = 0;
		bool waiting = false, present = false, early = false;
	} call;
	float feedback = 0;
	EncounterCue event;
	bool loaded = false;
};
} // namespace orra
