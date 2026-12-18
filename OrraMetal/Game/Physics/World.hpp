#pragma once
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Engine/Physics/Rigid/IslandRows.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Game/Physics/Passage.hpp"
#include "Game/Physics/StreetFilm.h"
#include "Game/Physics/SurfaceHistory.hpp"
#include "Game/Physics/GatePose.hpp"
#include "Game/Physics/Arrivals.hpp"
#include "Game/Physics/SurfaceDraw.h"
#include "Game/Physics/SurfaceService.hpp"
#include "Game/Physics/SurfaceLens.hpp"
#include "Game/Physics/ParticleFrame.h"
#include "Game/Physics/FieldKind.h"
#include "Game/City/Exposure.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include "Game/Physics/LightTransfer.hpp"
#include <memory>

namespace orra {
class City;
class Rig;
class Cast;
class Procession;
struct Receiver;
namespace physics {
namespace liquids {
struct LiquidSurface;
}
namespace street_film {
struct Balance;
}
class Submission;
class WaterHistory;
namespace field {
struct Column;
struct Carrier;
struct Balance;
} // namespace field
namespace roof {
struct Parcel;
struct Account;
struct Balance;
} // namespace roof
namespace water {
struct WindSample;
}
struct Counts;
class Particles;

// Local, persistent address for each driven site. The evaluator gives
// the ending position. Physics keeps the previous one independently
// of rendering. World-space origins are subtracted before bone offsets.
struct Probe {
	uint64_t id{};
	V3 localCm{};
	float radiusCm{}, coupledKg{};
	bool displaces = false;
	uint32_t instance = 0;
	uint8_t part = UINT8_MAX;
	bool observePassage = false;
	// Axial half-length exclusive of the two endcaps. Measured bound
	// contacts remain vertical, like their Cast::Body provider.
	float halfSpineCm{};
	V3 extentCm() const { return { radiusCm, radiusCm, radiusCm + halfSpineCm }; }
	V3 spineStation( V3 relative ) const {
		return { 0, 0, std::clamp( relative.z, -halfSpineCm, halfSpineCm ) };
	}
};
struct Interface {
	std::span<const Probe> sites;
	const impact::Events& applied;
	const impact::Events& returned;
	const weather::Exposure& air;
	float sleet = 0, snow = 0, rain = -1;
	const weather::Exposure* exterior = nullptr;
	float wetness = 0, snowCover = 0;
	// A borrowed publication for the duration of this solve only. Pure
	// contact clients supply no city emission or hydrology service.
	const City* sources = nullptr;
	float storm{};
};
// Bound once to the loaded support surfaces before GPU upload.
void attachTreads( Registry& world, Entity owner, const Mesh& mesh );
struct Support {
	V3 pointCm{};
	float gapCm{}, downMps{}, waterCm{};
	bool onGround = false;
};
struct Report {
	uint64_t step{}, births{}, rigidSteps{}, waterSteps{}, fixtureWrites{}, fixedBuilds{}, dynamicBuilds{};
	unsigned scenery{}, moving{}, fixed{}, free{}, particles{}, rejected{}, contacts{}, wetContacts{}, broken{};
	Support feet[2]{};
	uint64_t blockedMarks = 0, expiredArrivals = 0;
	unsigned marks = 0;
	unsigned parked = 0, pending = 0;
	uint64_t shearContacts{}, wetPatches{}, rimPairs{}, heldPairs{};
	double sweptM3{}, pushedM3{}, footWorkJ{}, footLaunchJ{}, footShearJ{};
	V3 supportNs{};
	double shearLossJ{};
	double heldPowderKg = 0, scouredKg = 0, surfaceWorkJ = 0;
	passage::Totals passages{};
};
// One copyable owner for both gameplay and input replay. Poses are
// gathered from current assets, while the core accepts arbitrary probes.
class World {
public:
	using SolverSettings = ::engine::physics::rigid::ParallelSolverConfig;
	World();
	explicit World( const SolverSettings& settings );
	World( const World& );
	World& operator=( const World& );
	World( World&& ) noexcept;
	World& operator=( World&& ) noexcept;
	~World();
	void reset( const City& city, V3 centreCm, Cast& cast, Registry& entities );
	void step( const City& city, const Rig& rig, const Receiver& recipient, Cast& cast,
			   const Procession& procession, Registry& entities );
	void stream( const City& city, V3 focusWorldCm, Registry& entities );
	void advance( const Interface& input, Registry& entities );
	// Deliver committed feedback once at the owner barrier before advancing again.
	unsigned deliver( auto&& visit ) { return arrivals().deliver( visit ); }
	void lateEffects( Registry& entities, const impact::Events& events );
	void setGravity( V3 accelerationMps2 );
	V3 gravity() const;
	V3 originCm() const;
	bool rainBlocked( V3 fromWorldCm, V3 toWorldCm ) const;
	uint64_t rainRevision() const;
	uint64_t rainStaticKey() const;
	size_t rainFixedWords() const;
	std::span<const V4> rainPage() const;
	// Body and query coordinates use the current simulation origin.
	Entity member( uint64_t id ) const;
	void add( const Body& body, Registry& entities );
	[[nodiscard]] FilterResult refilter( uint64_t id, CollisionFilter expected, CollisionFilter next,
										 Registry& entities );
	bool push( uint64_t id, V3 impulseNs, V3 atCm, Registry& entities );
	std::span<const Body> bodies() const;
	std::span<const Collider> fixtures() const;
	std::span<const Collider> surfaces() const;
	// Frontier Engine scene-query world in the current simulation-origin frame
	// (`originCm()`), populated with live city scenery, intact fixtures,
	// moving iron fittings, and dynamic rigid bodies (excluding driven probes).
	const ::engine::physics::collision::frontier::SceneQueryWorld& sceneQueries() const;
	// What the rigid solver settled in the last tick. Empty while every body sleeps.
	std::span<const Collision> contacts() const;
	std::span<const Probe> drivenSites() const;
	std::span<const passage::Change> passages() const;
	const Particles& particles() const;
	FluidSample fluid( V3 localCm ) const;
	// A gate belongs to a surveyed inlet. Index changes on page reload
	// are not identities. Missing or incomplete surveys publish no pose.
	drainage::GatePose stormGate( uint32_t portId ) const;
	const Report& report() const;
	const surface::Service& surfaceService() const;
	water::WindSample waterWind( V3 localCm ) const;
	uint64_t waterRevision() const;
	uint64_t benchRevision() const;
	size_t packBench( std::span<V4> output, V3 renderOriginCm ) const;
	size_t liquidSurfaces( std::span<liquids::LiquidSurface>, V3 renderOriginCm ) const;
	float waterBoundCm() const noexcept;
	uint64_t filmRevision() const;
	bool hasPavingFilm() const;
	size_t streetWords() const;
	// The placement and material must still own this world point. Missing
	// or unloaded geometry has no known physical history.
	std::optional<SurfaceHistory> surfaceHistory( V3 worldCm, uint64_t layer, Uuid material ) const;
	// This sample is per registered grain species on a live street site.
	// Zero means a resolved site holds no such grains. An absent site,
	// unsupported catalogue entry or out-of-plane point returns empty.
	std::optional<SurfaceGrains> surfaceGrains( V3 worldCm, Uuid material ) const;
	size_t packFilm( std::span<V4> dst, V3 renderOriginCm ) const;
	street_film::Balance filmBalance() const;
	street_film::Sample streetWater( V3 worldCm ) const;
	const field::Column& atmosphere() const;
	std::span<const impact::Carrier> afterglow() const;
	const light_transfer::Account& glowBalance() const;
	std::span<const Glow> glows() const;
	uint64_t glowRevision() const;
	std::span<const field::Carrier> airborne() const;
	const field::Balance& airBalance() const;
	std::span<const roof::Parcel> runoff() const;
	const roof::Account& runoffAccount() const;
	roof::Balance catchmentBalance() const;
	SurfacePage packSurfaces( V3 renderOriginCm ) const;
	size_t packWater( std::span<V4> output, V3 renderOriginCm, WaterHistory* history = nullptr,
					  bool cut = false ) const;
	Counts submit( Submission& cache, std::span<ParticleInstance> output, V3 renderOriginCm, bool cut,
				   SurfaceDraw* marks = nullptr, bool weatherField = false,
				   const surface::Lens* lens = nullptr ) const;
	uint64_t digest() const;

private:
	struct State;
	Arrivals& arrivals();
	std::unique_ptr<State> state;
};
} // namespace physics
} // namespace orra
