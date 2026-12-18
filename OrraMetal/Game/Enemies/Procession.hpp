#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Characters/Nell/HandReceiver.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/Combat/Carrier.hpp"
#include "Game/Enemies/AshContact.hpp"
#include "Game/Enemies/VowDrive.hpp"
#include "Game/Enemies/PillarContact.hpp"
#include "Game/Enemies/CourtContact.hpp"
#include "Game/Enemies/GalleryContact.hpp"
#include "Game/Enemies/FerryContact.hpp"
#include "Game/Enemies/KilnDrive.hpp"
#include "Game/Enemies/RookDrive.hpp"
#include <array>
#include <bitset>

namespace orra {
namespace weather {
class Residents;
}
const char* mournerName( int i );
std::array<M4, 4> mournerPose( int i, float phase, bool reverse = false );
std::array<M4, 4> deepPose( int i, float phase, bool reverse = false );
void makeMourner( int i, Mesh& mesh );
const char* playerName( int i );
void makePlayer( int i, Mesh& mesh );
std::array<M4, 4> playerPose( int i, float phase, bool reverse = false );
const char* deepName( int i );
void makeDeep( int i, Mesh& mesh );
class Procession {
public:
	static constexpr int types = 36;
	// One row-major 400 x 300 grid per level, street first. Isolated
	// review encounters have no campaign address.
	static constexpr int crossings = 400 * 300;
	using VictoryBits = std::bitset<2 * crossings>;
	struct ReplayState {
		uint64_t campaignDigest = 0, reviewedMask = 0;
		int encounter = -1;
		int8_t type = -1, isolated = -1;
		uint8_t beat = 0; // Answers accepted in the current rite.
		bool eligible = false;
		int campaignVictories = 0;
		float beatSeconds = 0, pauseSeconds = 0, pressure = 0;
		std::array<float, 3> markCm{}, previousCm{};
		bool operator==( const ReplayState& ) const = default;
	};
	ReplayState Snapshot() const;
	uint64_t motionDigest() const;
	// After a final answer there is no further selection or collision.
	// Only the drawing of the unravelling court remains.
	static constexpr int dismissalTicks = 216;
	const Afterimage* afterimage() const { return departure ? &*departure : nullptr; }
	uint64_t dismissalDigest() const;
	const VictoryBits& CampaignVictories() const { return silenced; }
	void RestoreCampaignVictories( const VictoryBits& bits );
	static const char* name( int type );
	static std::array<M4, 4> pose( int type, float phase );
	static int reviewFrames( int type );
	static V3 reviewStart( int type );
	static float reviewYaw( int type );
	void load();
	void prepareContact( const combat::ReceivingSkin& skin ) { pursuit.prepare( pressPatch, skin ); }
	Mesh mesh;
	std::vector<Actor> visible;
	void step( float dt, V3 player, const Receiver& recipient = {},
			   const weather::Residents* residents = nullptr, const City* world = nullptr,
			   const combat::Cover* cover = nullptr, const Registry* entities = nullptr );
	void RegisterContact( Cast& cast ) const;
	// The world owns event consumption. Publish each shell interval at
	// the same barrier, including quiet intervals, so the next contact
	// can be fitted against the actual prior simulation pose.
	void resolveEnvironment( const Registry& world, auto& dynamics, const Receiver& recipient, V3 root,
							 const impact::Injuries& player, const physics::travel::Stops& stops = {} ) {
		dynamics.deliver( [&]( const physics::Arrival& a ) {
			environment( world, a, dynamics.drivenSites(), recipient, root, player );
		} );
		exchange.resolveStops( world, stops, recipient, root, player );
		rememberPalm();
	}
	bool interact( V3 player );
	EncounterCue prompt() const;
	ReplyCue replyCue() const;
	std::string status() const;
	void review( int i );
	bool release( const impact::Release& effect ) { return exchange.release( effect ); }
	bool inFlight() const { return exchange.inFlight(); }
	std::span<const impact::Carrier> carriers() const noexcept { return {}; }
	std::span<const impact::Departure> departures() const noexcept { return {}; }
	const impact::Intercept& intercept() const { return exchange.intercept(); }
	std::optional<combat::GuardSeat> settlement( const Registry& world ) const;
	bool refreshSettlement( const Registry& world, const combat::GuardSeat& seat, const Receiver& endpoint );
	const impact::Batch& incoming() const { return exchange.delivered(); }
	const impact::Events& enemyEvents() const { return exchange.returns(); }
	const impact::Injuries& injuries( uint32_t id ) const { return exchange.injuries( id ); }
	V2 handRecoil() const { return pursuit.stepAside(); }
	const GalleryLocks* locks( uint32_t instance ) const {
		if ( departure && departure->actor.action == 23 && departure->actor.instance == instance )
			return &lastBearing.locks();
		return instance && loadedInstance == instance ? &bearing.locks() : nullptr;
	}
	KilnCloud exhaust( V3 origin, V3 eye ) const {
		if ( !dog.running || !loadedInstance )
			return {};
		for ( const auto& actor : visible )
			if ( actor.action == 12 && actor.instance == loadedInstance )
				return dog.plume.field( actor.pos - origin, eye );
		return {};
	}
	bool struckPlayer() const { return struck; }
	bool pendingWave() const { return ferry.available(); }
	// Uncorrected source trajectories for checking a receipt against the
	// posed skin. An observed trajectory alone does not grant a return.
	const auto& palmTouches() const { return pursuit.touches; }
	float handShock() const { return pursuit.shock; }
	uint8_t handSound() const { return pursuit.sound; }
	float dread() const { return pressure; }
	int current() const { return selected; }
	float heightCm( int type ) const { return forms.at( type ).height; }
	int victories() const { return campaignCount + int( reviewed.count() ); }

private:
	struct Form {
		uint32_t start, count;
		float radius, height;
	};
	std::array<Form, types> forms{};
	VictoryBits silenced;
	std::bitset<types> reviewed;
	uint64_t campaignDigest = 0;
	int campaignCount = 0;
	impact::HandReceiver handReceiver;
	impact::Exchange exchange;
	struct PriorPalm {
		Entity owner{};
		V3 root{};
		float yaw = 0, phase = 0;
		applause::Aim aim{};
		BodyLoad load{};
	} palmFrame;
	void rememberPalm();
	void environment( const Registry&, const physics::Arrival&, std::span<const physics::Probe>,
					  const Receiver&, V3, const impact::Injuries& );
	uint64_t settledSerial = 0;
	Stroke stroke;
	applause::Pursuit pursuit;
	applause::PressPatch pressPatch;
	applause::PalmarDrive lastHands;
	AshDrive swarm;
	carrion::Contacts swarmContacts;
	double ashSeconds = 0;
	vow::Drive vowDrive;
	pillar::Drive effigy, lastEffigy;
	pillar::Face highShoulder;
	pillar::Ruins ruins;
	uint32_t loadedInstance = 0;
	CourtDrive courtier, lastCourtier;
	court::Landing landing;
	fall::Catch balcony;
	GalleryLoad bearing, lastBearing;
	bool struck = false;
	FerryDrive ferry, lastFerry;
	quay::Crest crest;
	bool finishCrossing = false;
	kiln::Drive dog, lastDog;
	kiln::Bite teeth;
	rook::Drive flight, lastFlight;
	void unload();
	void collectContacts( float dt, V3 p, const Receiver& recipient, const weather::Residents* residents,
						  const City* world, const combat::Cover* cover );
	void advanceLoad( Actor& actor, float dt, bool retreat, V3 player, const Receiver& recipient,
					  const weather::Coating& coating );
	std::optional<Afterimage> departure;
	double dismissalSeconds = 0;
	int isolate = -1, selected = -1, token = -1, round = 0;
	float clock = 0, pressure = 0, pause = 0;
	V3 centre{}, memory{}, previous{};
	bool eligible = false;
};
} // namespace orra
