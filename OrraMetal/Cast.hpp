#pragma once
#include "Recovery.hpp"
#include "Scene.hpp"
#include "Physics/RigidQuery.hpp"
#include "Applause.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <bitset>
#include <cstddef>
#include <optional>
#include <string_view>

namespace orra {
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
	void release( float dt, float seconds ) {
		if ( !instance )
			return;
		// Losing sight during preparation unwinds toward rest. A stroke
		// already past its accent continues through its own follow-through.
		interrupted = true;
		phase += ( phase >= .65f ? .35f : -.65f ) * dt / seconds;
		if ( phase <= 0 || phase >= 1 )
			*this = {};
	}
	void advance( uint32_t key, float age, float hold, float reply, bool next, float dt ) {
		if ( instance != key )
			*this = {};
		if ( age < hold && ( phase >= .65f || interrupted ) ) {
			release( dt, std::min( reply, hold * .56f ) );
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
		phase = age < hold ? .65f * ( age - start ) / ( hold - start ) : .65f + .35f * ( age - hold ) / reply;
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
inline constexpr int WidowAction = 36;
struct Actor {
	uint32_t start, count; // index offset and number of indices
	V3 pos;
	float yaw;
	std::string name;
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
	static constexpr int encounters = 21;
	static constexpr int bellWidow = 5;
	static constexpr int afterimageTicks = 192; // 1.6 s at 120 Hz
	static constexpr int provost = 20;
	static constexpr int minimumSeconds = 2 * 60 * 60;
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
			   std::optional<TravelState> travel = std::nullopt, const Recovery* recovery = nullptr ) const;
	std::optional<TravelState> restore( const std::string& path, Procession* procession = nullptr,
										std::optional<Recovery>* recovery = nullptr );
	bool dirty() const { return !review && ( changed || active - savedTime >= 60 ); }
	Mesh mesh;
	std::vector<Actor> visible;

private:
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
