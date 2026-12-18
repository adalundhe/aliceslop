#include "Game/Physics/World.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/IntegrationJobs.hpp"
#include "Game/Physics/SheetContact.hpp"
#include "Game/Physics/RainAtlas.hpp"
#include "Game/Physics/MovingIron.hpp"
#include "Game/Physics/AirColumn.hpp"
#include "Game/Physics/AirCargo.hpp"
#include "Game/Physics/RoofDrip.hpp"
#include "Game/Physics/Mains.hpp"
#include "Game/Physics/WaterReceipts.hpp"
#include "Game/Physics/BenchFlood.hpp"
#include "Game/Physics/BenchPacket.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/Press.hpp"
#include "Game/Physics/SoleContact.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/FracturePersistence.hpp"
#include "Game/Physics/SurfaceUpload.hpp"
#include "Game/Physics/Afterglow.hpp"
#include "Game/Physics/MarkerProjection.hpp"
#include "Resources/Generated/ParticleOptics.hpp"
#include "Game/Physics/District.hpp"
#include "Game/Physics/StreetAddress.hpp"
#include "Game/Physics/GrateImpact.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/Submission.hpp"
#include "Game/Physics/DriveFrame.hpp"
#include "Game/Physics/PassageWater.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra::physics {
void attachTreads( Registry& world, Entity owner, const Mesh& mesh ) {
	// The leg ranges use the boot link through 8 cm in Glass::bone.
	// Only the rigid outsole region participates in liquid contact.
	tread::bind( world, owner, mesh, { 5, 6 }, resources::TreadResponse::Welted );
}
namespace {
// A pose is a set of named sites. Index correspondence survives
// disappearance of a neighbour, hand separation and camera cuts.
struct Samples {
	static constexpr unsigned slots = 1024;
	std::array<unsigned short, slots> index{};
	std::array<Probe, District::dynamicLimit> probes{};
	unsigned count = 0;
	unsigned slot( uint64_t id ) const {
		unsigned k = unsigned( ( id * 0x9e3779b97f4a7c15ull ) >> 54 );
		while ( index[k] && probes[index[k] - 1].id != id )
			k = ( k + 1 ) & ( slots - 1 );
		return k;
	}
	const Probe* get( uint64_t id ) const {
		unsigned i = index[slot( id )];
		return i ? &probes[i - 1] : nullptr;
	}
	void clear() {
		index.fill( 0 );
		count = 0;
	}
	void add( Probe p ) {
		if ( count == probes.size() )
			throw std::length_error( "Driven contact limit" );
		if ( !p.id || ( p.observePassage && ( !p.displaces || !p.instance ) ) ||
			 !( p.radiusCm > .004f && p.radiusCm <= 1.e4f && p.halfSpineCm >= 0 && p.halfSpineCm <= 1.e4f &&
				( !p.halfSpineCm || !p.displaces ) && p.coupledKg >= 0.f && p.coupledKg <= 1.e6f &&
				simd_length_squared( p.localCm ) < 1.e14f ) )
			throw std::invalid_argument( "Invalid driven site" );
		auto k = slot( p.id );
		if ( index[k] )
			throw std::invalid_argument( "Duplicate driven site" );
		probes[count++] = p;
		index[k] = static_cast<unsigned short>( count );
	}
	void shift( V3 d ) {
		for ( unsigned i = 0; i < count; ++i )
			probes[i].localCm += d;
	}
	std::span<const Probe> visible() const { return { probes.data(), count }; }
};
// Scenery is rebuilt on a residency event. A sweep visits the same
// ordered contact accumulator for both trees, including fraction ties.
class FlightIndex {
	RigidIndex scenery{ RigidIndex::Resident{} };
	RigidIndex mobile{ RigidIndex::Capture{} };

public:
	const RigidIndex& fixedAtEntry() const { return scenery; }
	void install( std::span<const Collider> fixed ) { scenery.build( fixed ); }
	rigid::Travel& recording() { return mobile.recording(); }
	void update( std::span<const Collider> driven, std::span<const Body> bodies, bool solved ) {
		if ( solved )
			mobile.buildSolved( driven, bodies );
		else
			mobile.build( driven, bodies );
	}
	Collision sweepSphere( V3 p, V3 end, float r, uint32_t mask, uint64_t skip, float lo, float hi ) const {
		rigid::Cast sweep( p, end, r, mask, skip, lo, hi );
		scenery.consider( sweep );
		mobile.consider( sweep );
		return sweep.hit;
	}
};
} // namespace

struct World::State {
	Members members;
	static_assert( maxPairEvents == rigid::maxEvents );
	Arrivals responses;
	uint64_t lastLanding = 0;
	Coating coating;
	float surfaceWetness{}, surfaceAirC = 18;
	RigidWorld rigid;
	FluidWorld fluid;
	passage::Water waterline;
	static constexpr auto initialWater = liquids::Placement( resources::LiquidFill::Temperate );
	StreetFilm film{ &resources::StreetFlow::Setts, initialWater };
	drainage::Mains mains;
	water::Receipts receipts;
	water::BenchFlood walkWater;
	static_assert( StreetFilm::reachCm == District::reachCm );
	FractureWorld fracture;
	DetachedStore dormant{ District::reachCm };
	static constexpr float terminalCm = -1600.f;
	void retire( Registry& entities, uint64_t id ) {
		members.retire( entities, id );
		fluid.removeBody( id );
		if ( !rigid.remove( id ) )
			throw std::logic_error( "Lost detached rigid" );
	}
	unsigned archive( Registry& entities, V3 next ) {
		const auto result = dormant.depart( entities, members, fracture, rigid.bodies(), origin, next,
											terminalCm, [&]( uint64_t id ) { retire( entities, id ); } );
		if ( !result )
			throw std::logic_error( "Detached archive rejected active member" );
		return result.count;
	}
	void restore( Registry& entities ) {
		const auto result = dormant.restore(
			members, fracture, origin, maxBodies - unsigned( rigid.bodies().size() ), [&]( const Body& b ) {
				members.add( entities, b, origin );
				rigid.add( b );
				detached::bind( entities, members, fracture, b, rigid );
			} );
		if ( !result )
			throw std::logic_error( "Detached archive rejected resident member" );
	}
	Particles particles;
	field::Column column;
	field::AirCargo cargo;
	light_transfer::Scatter scatter;
	field::Vents vents;
	roof::Catchments catchments;
	roof::Flights runoff;
	tread::Sweep pressure;
	tread::Pose treadContact( const Registry& owner, const Rig& rig ) {
		tread::Pose pose;
		pose.owner = owner.resolve( impact::nell );
		pose.originCm = origin;
		pose.valid = true;
		for ( int k = 0; k < 2; ++k )
			pose.link[k] = tread::facing( rig.bones[11 + 3 * k], rig.yaw, rig.position - origin );
		const V2 kg = { anatomy::tissue( anatomy::FootL ).coupledKg,
						anatomy::tissue( anatomy::FootR ).coupledKg };
		pressure.commit( owner, pose, film, runoff, kg, std::max( 0.f, -gravity.z ) );
		const auto& v = pressure.total;
		counts.wetPatches = v.contacts;
		counts.rimPairs = v.pairs;
		counts.heldPairs = v.blocked;
		counts.sweptM3 = v.sweptM3;
		counts.pushedM3 = v.displacedM3;
		counts.footWorkJ = v.workJ;
		counts.footLaunchJ = v.launchJ;
		counts.footShearJ = v.viscousJ;
		counts.supportNs = v.boundaryNs;
		return pose;
	}
	// A paid spray remains independent of optical precipitation. The
	// planning pass may only read bed ownership. The joined pass resolves
	// actual gas, inventory and incoming material on the current district.
	struct SprayPath {
		State& s;
		Registry& owner;
		bool ownsBed( uint64_t reach, uint64_t solid ) const { return s.district.ownsBed( reach, solid ); }
		uint32_t roofAt( V3 point, V3 normal ) const {
			return s.catchments.receiver( owner, point, 0, 1.f, normal, s.origin );
		}
		liquids::Portion portion( uint64_t reach, int site, double m3 ) const {
			return std::as_const( s.receipts ).portion( reach, site, m3 );
		}
		liquids::Portion operator()( uint64_t reach, int site, double m3 ) const {
			return portion( reach, site, m3 );
		}
		basin::Cohort reserveProvenance( uint64_t reach, int site, double m3 ) const {
			return std::as_const( s.receipts ).reserveProvenance( reach, site, m3 );
		}
		unsigned drain( const auto& emit, water::AdmissionBudget& budget ) const {
			if ( !s.fluid.hasSplashOffers() ) {
				s.fluid.clearWallReceipts();
				return 0;
			}
			const auto debit = [&]( const FluidWorld::Exchange& e ) {
				if ( e.source != FluidWorld::Supply::Spray || !( e.signedM3 < 0. ) || !e.reach || e.site < 0 )
					throw std::logic_error( "Invalid paid spray debit" );
				s.receipts.markOff( e );
			};
			return s.fluid.withExchanges(
				debit, [&] { return s.fluid.drainSplashes( s.gravity, emit, *this, budget ); } );
		}
		void operator()( const water::ThermalReceipt& r ) const { s.receipts.gas( r ); }
		water::Disposition operator()( const water::SettlementArrival& a ) const {
			if ( a.landing != water::Landing::Roof )
				return s.receipts.admit( a );
			// Roof stores accept only an aqueous charge. Preserve incoming
			// mass, salinity, heat and specific volume through the named lip.
			const auto incoming = a.incoming();
			if ( !incoming || !basin::compatible( *incoming.profile, liquids::fresh ) || !a.receiver ||
				 a.receiver != roofAt( a.pointCm, a.normal ) )
				return water::Disposition::Denied;
			const auto m3 = incoming.charge.massKg / incoming.densityKgM3;
			return s.catchments.deposit( owner, uint32_t( a.receiver ), m3, incoming.charge )
					   ? water::Disposition::Transfer
					   : water::Disposition::Denied;
		}
	};

	struct ReceiverPath {
		State& s;
		Registry& owner;
		auto grate( uint64_t target, const drainage::GrateStrike& p ) const {
			return grateImpact( s.district, s.film, s.mains, target, p );
		}
		std::optional<V3> streetCell( uint64_t target, V3 p, V3 outward ) const {
			return street_film::pavingSite(
				s.district.staticBounds(), s.particleIndex.fixedAtEntry(),
				[&]( uint64_t id ) { return s.district.street( id ); },
				[&]( V3 point ) { return s.film.column( point ).valid; }, target, p, outward );
		}
		bool ownsBed( uint64_t reach, uint64_t solid ) const { return s.district.ownsBed( reach, solid ); }
		bool film( V3 hit, double m3, V3 impulse, const liquids::Charge& cargo ) const {
			return s.film.deposit( hit, m3, impulse, cargo );
		}
		bool roof( V3 hit, uint32_t source, double m3, V3 normal, const liquids::Charge& cargo ) const {
			const auto to = s.catchments.receiver( owner, hit, source, 1.f, normal, s.origin );
			return to && s.catchments.deposit( owner, to, m3, cargo );
		}
		bool water( V3 hit, double m3, V3 impulse, const liquids::Charge& cargo, uint64_t reach,
					float radius ) const {
			return s.receipts.runoff( s.fluid, reach, hit, radius, impulse, cargo, m3, s.mains.seconds() );
		}
		void solid( uint64_t id, V3 hit, V3 momentum, double volumeM3, const liquids::Charge& cargo ) const {
			solid( id, hit, momentum, volumeM3 );
			s.receipts.landed( id, cargo, volumeM3 );
		}
		bool film( V3 hit, double m3, V3 impulse ) const { return s.film.deposit( hit, m3, impulse ); }
		bool roof( V3 hit, uint32_t source, double m3, V3 normal = {} ) const {
			const auto to = s.catchments.receiver( owner, hit, source, 1.f, normal, s.origin );
			return to && s.catchments.deposit( owner, to, m3 );
		}
		void solid( uint64_t id, V3 hit, V3 momentum, double ) const {
			if ( id && s.rigid.find( id ) )
				s.rigid.impulse( id, momentum, hit );
		}
	};
	explicit State( const World::SolverSettings& settings ) : rigid( settings ) {
		catchments.thermal( initialWater );
	}
	bool inventoryDirty = true;
	void sources( Registry& world, const City& city, double seconds ) {
		if ( inventoryDirty ) {
			vents.stream( world, city );
			catchments.stream( world, city );
			inventoryDirty = false;
		}
		catchments.advance( world, city, seconds, gravity,
							[&]( const roof::Release& r ) { return runoff.admit( r, origin ); } );
		vents.advance(
			world, seconds,
			[&]( const field::Mouth& m ) {
				const auto local = city.climate( m.worldCm );
				return field::Supply{ local.airC, local.relativeHumidity, local.wetness, local.sheltered };
			},
			[&]( const field::Release& r ) { cargo.supply( r, origin, r.ambientK ); } );
	}
	FlightIndex particleIndex;
	std::shared_ptr<::engine::physics::collision::frontier::SceneQueryWorld> sceneQuery =
		std::make_shared<::engine::physics::collision::frontier::SceneQueryWorld>();
	bool sceneQueriesDirty = true;
	void syncSceneQueries() {
		if ( !sceneQuery || sceneQuery.use_count() > 1 )
			sceneQuery = std::make_shared<::engine::physics::collision::frontier::SceneQueryWorld>();
		auto& sq = *sceneQuery;
		sq.clear();
		const auto addShape = [&]( uint64_t id, V3 posCm, V4 rot, const Shape& shape, float halfSpineCm,
								   uint32_t group ) {
			if ( halfSpineCm > 0.f ) {
				sq.addCapsule( id, posCm, rot, shape.halfCm.x, halfSpineCm, V3{ 0.f, 0.f, 1.f }, group );
			} else if ( shape.kind == Geometry::Sphere ) {
				sq.addSphere( id, posCm, shape.halfCm.x, group );
			} else {
				sq.addBox( id, posCm, rot, shape.halfCm, group );
			}
		};
		for ( const auto& c : district.staticBounds() )
			addShape( c.id, c.positionCm, c.rotation, c.shape, c.halfSpineCm, c.group );
		for ( const auto& c : fracture.colliders() )
			addShape( c.id, c.positionCm, c.rotation, c.shape, c.halfSpineCm, c.group );
		for ( const auto& c : iron.committed() )
			addShape( c.id, c.positionCm, c.rotation, c.shape, c.halfSpineCm, c.group );
		for ( const auto& b : rigid.bodies() ) {
			if ( b.group != drivenGroup )
				addShape( b.id, b.positionCm, b.rotation, b.shape, 0.f, b.group );
		}
		sq.rebuildSpatialIndex();
		sceneQueriesDirty = false;
		ORRA_MARK_MODULE_RAN( "Physics/Collision/Frontier/ScrewCcdAndSceneQueries" );
		if ( sq.colliderCount() > 0u )
			ORRA_MARK_MODULE_RAN( "Physics/Collision/GjkEpa" );
	}
	District district;
	rain_path::Atlas canopy;
	fittings::MovingIron iron;
	Samples buffers[2];
	PoseContacts gather;
	unsigned latest = 0;
	Report counts{};
	V3 origin{}, focus{}, gravity = earth;
	bool resident = false, fixturesChanged = false;
	uint64_t fractureSequence = 0, soleSequence = 0;
	void publish( Cast& cast, V3 position ) {
		if ( !fixturesChanged && !cast.needsFixtures() )
			return;
		cast.setFixtures( fracture.colliders(), origin, position );
		fixturesChanged = false;
		++counts.fixtureWrites;
	}
	void wakeWater() {
		fluid.drainWakeBounds( [&]( const rigid::Bounds& b ) { rigid.wake( b ); } );
	}
	std::array<float, 2> previousZ{};
	std::array<unsigned, 2> unloaded{};
	unsigned released = 0;
	void refresh() {
		counts.scenery = district.fixed;
		counts.fixed = unsigned( fracture.colliders().size() );
		counts.free = unsigned( rigid.bodies().size() );
		counts.particles = unsigned( particles.active().size() );
		counts.births = particles.births();
		counts.contacts = particles.impacts();
		counts.wetContacts = particles.immersed();
		counts.broken = released;
		counts.marks = coating.ledger.size();
		counts.parked = dormant.size();
		counts.pending = dormant.pending();
		counts.blockedMarks = coating.overflow;
		counts.heldPowderKg = coating.heldKg;
		counts.scouredKg = coating.removedKg;
		counts.surfaceWorkJ = coating.workJ;
	}
	void rebase( V3 next ) {
		const V3 delta = origin - next;
		origin = next;
		rigid.shift( delta );
		fluid.shift( delta );
		fracture.shift( delta );
		particles.shift( delta );
		cargo.shift( delta );
		scatter.frame( next );
		runoff.shift( delta );
		inventoryDirty = true;
		buffers[latest].shift( delta );
	}
	void sole( const Rig& rig, const City& city, int side ) {
		auto& report = counts.feet[side];
		const auto low = gather.low[side];
		const auto world = low + origin;
		const float floor = city.floor( world );
		const float gap = world.z - floor;
		const auto water = fluid.sample( low + V3{ 0, 0, 1 } );
		const float down =
			counts.step ? std::max( 0.f, ( previousZ[side] - world.z ) * ( .01f * SimulationHz ) ) : 0;
		const bool contact = traction::inContact( gap ) && !rig.airborne();
		const float depth = water.valid ? std::max( 0.f, water.surfaceCm - floor ) : 0.f;
		const bool wet = water.valid && depth > 0 && water.surfaceCm <= floor + 36.f;
		report = { world, gap, down, wet ? depth : 0, contact };
		previousZ[side] = world.z;
		const auto& skin = rig.surface();
		// One emission on a reloaded sole. The two independent feet
		// need a real air interval and closing motion, even on stairs.
		if ( contact && unloaded[side] >= 3 && down > .28f ) {
			const float soil = skin.local.dirt;
			// Water absorbed in a boot is not a reservoir of free jets.
			// Basin spray still uses its own driven surface. Mobile street
			// water is charged through the evaluated tread contact above.
			const bool drySoil = soil > .15f && down > 1.15f && !wet && film.sample( low ).wetness <= 0.f;
			if ( wet || drySoil ) {
				const float kg = anatomy::tissue( side ? anatomy::FootR : anatomy::FootL ).coupledKg;
				const float e = .5f * kg * down * down * ( wet ? 1.f : soil * .21f );
				particles.emit( { ( ++soleSequence << 1 ) | side,
								  wet ? Material::Spray : Material::Dust,
								  { low.x, low.y, wet ? water.surfaceCm : floor },
								  { 0, 0, 1 },
								  { 0, 0, -down },
								  e,
								  6,
								  0 } );
			}
		}
		unloaded[side] = contact ? 0 : std::min( 1000u, unloaded[side] + 1 );
	}
	void drive( std::span<const Probe> probes, Registry& entities ) {
		const auto& previous = buffers[latest];
		auto& poses = buffers[1 - latest];
		poses.clear();
		for ( auto p : probes )
			poses.add( p );
		district.total = district.still;
		const bool sleepers = rigid.hasSleepingBodies();
		// Retiring or teleporting a support also changes its old footprint.
		if ( sleepers )
			for ( const auto& old : previous.visible() ) {
				const auto* current = poses.get( old.id );
				if ( !current || simd_distance_squared( current->localCm, old.localCm ) >= 150.f * 150.f )
					rigid.wakeInfluenced( rigid::swept( old.localCm, old.localCm, old.extentCm() ),
										  { drivenGroup, ~0u } );
			}
		for ( const auto& p : poses.visible() ) {
			const Probe* old = previous.get( p.id );
			const bool continuous = old && simd_distance_squared( p.localCm, old->localCm ) < 150.f * 150.f;
			Collider& c = district.shapes[district.total++];
			c = {};
			c.id = p.id;
			c.positionCm = continuous ? old->localCm : p.localCm;
			c.shape = { Geometry::Sphere, { p.radiusCm, p.radiusCm, p.radiusCm } };
			c.halfSpineCm = p.halfSpineCm;
			c.velocityMps = ( p.localCm - c.positionCm ) * ( .01f * SimulationHz );
			c.group = drivenGroup;
			if ( sleepers && ( !continuous || old->radiusCm != p.radiusCm ||
							   old->halfSpineCm != p.halfSpineCm || simd_any( old->localCm != p.localCm ) ) ) {
				const V3 size = continuous ? simd_max( old->extentCm(), p.extentCm() ) : p.extentCm();
				rigid.wakeInfluenced( rigid::swept( c.positionCm, p.localCm, size ), CollisionFilter::of( c ) );
			}
			c.coupledKg = p.coupledKg;
			c.material = Material::None;
			if ( p.displaces ) {
				const auto transit = passage::drive( waterline, fluid, p, old, continuous );
				if ( transit.state == water::TransitState::Capacity )
					throw std::length_error( "Water displacement site limit" );
				if ( transit.state == water::TransitState::Duplicate ||
					 transit.state == water::TransitState::Invalid )
					throw std::logic_error( "Invalid or repeated water displacement site" );
			}
		}
		const auto issue = waterline.commit( entities, [&]( uint64_t id ) {
			const auto* p = poses.get( id );
			return p && p->observePassage;
		} );
		counts.passages = waterline.totals();
		if ( issue != passage::Fault::None && issue != passage::Fault::Capacity )
			throw std::logic_error( "Rejected passage observation" );
		latest = 1 - latest;
		counts.moving = poses.count;
	}
};

World::World() : World( SolverSettings{} ) {}
World::World( const SolverSettings& settings ) : state( std::make_unique<State>( settings ) ) {}
World::~World() = default;
Arrivals& World::arrivals() {
	return state->responses;
}
void World::lateEffects( Registry& entities, const impact::Events& events ) {
	state->particles.receive( entities, events, state->origin, true );
	state->counts.births = state->particles.births();
	state->counts.particles = unsigned( state->particles.active().size() );
}
World::World( const World& b ) : state( std::make_unique<State>( *b.state ) ) {}
World& World::operator=( const World& b ) {
	if ( this != &b )
		state = std::make_unique<State>( *b.state );
	return *this;
}
World::World( World&& ) noexcept = default;
World& World::operator=( World&& ) noexcept = default;
V3 World::originCm() const {
	return state->origin;
}
void World::setGravity( V3 g ) {
	if ( !( simd_length_squared( g ) <= 1.e6f ) )
		throw std::invalid_argument( "Invalid gravitational acceleration" );
	if ( simd_any( state->gravity != g ) )
		state->rigid.wakeAll();
	state->gravity = g;
}
V3 World::gravity() const {
	return state->gravity;
}
std::span<const Body> World::bodies() const {
	return state->rigid.bodies();
}
std::span<const Collider> World::fixtures() const {
	return state->fracture.colliders();
}
std::span<const passage::Change> World::passages() const {
	return state->waterline.changes();
}
std::span<const Probe> World::drivenSites() const {
	return state->buffers[state->latest].visible();
}
std::span<const Collider> World::surfaces() const {
	return state->district.staticBounds();
}
const ::engine::physics::collision::frontier::SceneQueryWorld& World::sceneQueries() const {
	return *state->sceneQuery;
}
std::span<const Collision> World::contacts() const {
	return state->rigid.contacts();
}
SurfacePage World::packSurfaces( V3 renderOriginCm ) const {
	const auto& s = *state;
	return s.coating.pack( s.district, s.rigid, s.focus, s.origin - renderOriginCm, nullptr, s.counts.step,
						   s.surfaceWetness, s.surfaceAirC, nullptr, nullptr, &s.film );
}
const surface::Service& World::surfaceService() const {
	return state->coating.service;
}
const Report& World::report() const {
	return state->counts;
}
water::WindSample World::waterWind( V3 localCm ) const {
	return state->fluid.windSample( localCm );
}
std::span<const Glow> World::glows() const {
	return state->vents.glow();
}
uint64_t World::glowRevision() const {
	return state->vents.glowRevision();
}
std::span<const impact::Carrier> World::afterglow() const {
	return state->scatter.view();
}
const light_transfer::Account& World::glowBalance() const {
	return state->scatter.account();
}
std::span<const field::Carrier> World::airborne() const {
	return state->cargo.active();
}
const field::Balance& World::airBalance() const {
	return state->cargo.balance();
}
std::span<const roof::Parcel> World::runoff() const {
	return state->runoff.active();
}
const roof::Account& World::runoffAccount() const {
	return state->runoff.account();
}
roof::Balance World::catchmentBalance() const {
	return state->catchments.balance();
}
const field::Column& World::atmosphere() const {
	return state->column;
}
bool World::rainBlocked( V3 fromWorldCm, V3 toWorldCm ) const {
	if ( !state->resident ||
		 !( simd_length_squared( fromWorldCm ) < 1.e16f && simd_length_squared( toWorldCm ) < 1.e16f ) )
		throw std::invalid_argument( "Invalid world precipitation query" );
	return state->canopy.first( fromWorldCm - state->origin, toWorldCm - state->origin ) < 1.f;
}
uint64_t World::rainRevision() const {
	return state->canopy.revision();
}
uint64_t World::rainStaticKey() const {
	return state->canopy.staticKey();
}
size_t World::rainFixedWords() const {
	return state->canopy.fixedWords();
}
std::span<const V4> World::rainPage() const {
	return state->canopy.page();
}
bool World::hasPavingFilm() const {
	return state->film.hasPavingFilm();
}
uint64_t World::filmRevision() const {
	return state->film.revision();
}
std::optional<SurfaceHistory> World::surfaceHistory( V3 worldCm, uint64_t layer, Uuid material ) const {
	return state->film.surfaceHistory( worldCm, layer, material );
}
std::optional<SurfaceGrains> World::surfaceGrains( V3 worldCm, Uuid material ) const {
	return state->film.surfaceGrains( worldCm, material );
}
size_t World::streetWords() const {
	return state->film.words();
}
size_t World::packFilm( std::span<V4> dst, V3 renderOriginCm ) const {
	return state->film.pack( dst, state->origin - renderOriginCm );
}
drainage::GatePose World::stormGate( uint32_t id ) const {
	return state->mains.pose( id );
}
street_film::Balance World::filmBalance() const {
	return state->film.balance();
}
street_film::Sample World::streetWater( V3 worldCm ) const {
	return state->film.sample( worldCm - state->origin );
}
size_t World::liquidSurfaces( std::span<liquids::LiquidSurface> dst, V3 renderOriginCm ) const {
	return state->fluid.liquidSurfaces( dst, state->origin - renderOriginCm );
}
float World::waterBoundCm() const noexcept {
	return state->fluid.gridBoundCm();
}
uint64_t World::benchRevision() const {
	return state->walkWater.revision();
}
size_t World::packBench( std::span<V4> out, V3 origin ) const {
	static_assert( FluidWorld::maxBoxes == bench_skin::maxParcels() );
	return bench_skin::pack( state->walkWater, out, origin );
}
uint64_t World::waterRevision() const {
	return state->fluid.revision();
}
const Particles& World::particles() const {
	return state->particles;
}
FluidSample World::fluid( V3 localCm ) const {
	auto result = state->fluid.sample( localCm );
	if ( !result.valid )
		return state->walkWater.witness( localCm, state->gravity, double( state->counts.step ) / SimulationHz )
			.water;
	state->receipts.describe( result, state->fluid.station( localCm ) );
	return result;
}
size_t World::packWater( std::span<V4> output, V3 renderOriginCm, WaterHistory* history, bool cut ) const {
	return state->fluid.pack( output, state->origin - renderOriginCm, history, cut );
}
Counts World::submit( Submission& cache, std::span<ParticleInstance> output, V3 renderOriginCm, bool cut,
					  SurfaceDraw* marks, bool weatherField, const surface::Lens* lens ) const {
	const auto& s = *state;
	SurfaceUpload layers( marks, s.coating, s.district, s.rigid, s.focus, s.origin - renderOriginCm,
						  s.counts.step, s.surfaceWetness, s.surfaceAirC, lens, &s.film );
	const auto census = cache.write( output, s.origin - renderOriginCm, cut, fixtures(), bodies(),
									 s.particles.active(), s.origin, layers.bindings(), weatherField );
	layers.finish( census.opaque );
	return census;
}
Entity World::member( uint64_t id ) const {
	return state->members.find( id );
}
void World::add( const Body& body, Registry& entities ) {
	if ( !state->resident || ( body.id >> 60 ) != 5 )
		throw std::invalid_argument( "Free scene body needs a loaded world and a domain-five identity" );
	matterResource( body.material );
	state->rigid.add( body );
	state->members.add( entities, body, state->origin );
	state->syncSceneQueries();
	state->refresh();
}
FilterResult World::refilter( uint64_t id, CollisionFilter expected, CollisionFilter next,
							  Registry& entities ) {
	ORRA_MARK_MODULE_RAN( "Physics/Rigid/CollisionFilter" );
	const auto result =
		state->members.refilter( entities, state->rigid, Refilter{ id, expected, next }, state->origin );
	if ( result == FilterResult::Changed )
		state->syncSceneQueries();
	return result;
}
bool World::push( uint64_t id, V3 impulseNs, V3 atCm, Registry& entities ) {
	return state->members.push( entities, state->rigid, Push{ id, impulseNs, atCm }, state->origin );
}
void World::reset( const City& city, V3 focus, Cast& cast, Registry& entities ) {
	if ( state->resident ) {
		if ( state->waterline.retire( entities ) != passage::Fault::None )
			throw std::logic_error( "Could not retire water observations" );
		state->vents.clear( entities );
		state->catchments.clear( entities );
		state->coating.clear( entities );
		state->members.clear( entities );
		const auto sequence = state->responses.sequence();
		state = std::make_unique<State>( state->rigid.solverSettings() );
		state->responses.restoreSequence( sequence );
	}
	beginTransfers( entities );
	stream( city, focus, entities );
	state->sources( entities, city, 0. );
	const auto sky = city.climate( focus, false );
	state->fluid.conditionWind( sky.windMps, state->gravity, airDensityKgM3( sky.airC, sky.relativeHumidity ) );
	state->column.condition( { sky.windMps, state->gravity, sky.rain, sky.sleet, sky.snow, sky.airC,
							   sky.relativeHumidity, sky.storm } );
	if ( sky.precipitation() > 0.f ) {
		weather::Exposure outside;
		outside.airC = sky.airC;
		outside.relativeHumidity = sky.relativeHumidity;
		outside.windMps = sky.windMps;
		outside.rain = sky.liquid();
		const auto gust = state->column.eddy.relative( state->origin );
		state->particles.weather( outside, state->focus, 0x57454154484552ull, sky.sleet, sky.snow, sky.rain,
								  &state->district.shelter, state->gravity,
								  &state->particleIndex.fixedAtEntry(), &gust );
		state->refresh();
	}
	state->publish( cast, focus );
}
void World::stream( const City& city, V3 centre, Registry& entities ) {
	if ( city.parcels().empty() || !( simd_length_squared( centre ) < 1.e14f ) )
		throw std::invalid_argument( "Physics needs a loaded city and finite centre" );
	auto& s = *state;
	if ( !s.resident ) {
		s.members.reserve( entities );
		entities.reserve<detached::Layer>( maxBodies );
	}
	const V3 next = districtOrigin( centre );
	const bool changed = !s.resident || simd_any( s.origin != next );
	if ( changed ) {
		ORRA_MARK_MODULE_RAN( "Physics/Rigid/Types" );
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidCondition" );
		if ( s.resident && !bodies().empty() )
			s.archive( entities, next );
		// The ending hydraulic interval must still see its old local
		// outlets, pressures and chamber credit, including a partial frame.
		if ( s.resident )
			s.film.flush( s.mains );
		s.rebase( next );
		s.district.load( city, s.origin, s.fluid );

		s.fluid.setShelter( s.district.shelter );
		s.receipts.connect( s.fluid, s.mains.seconds() );
		s.walkWater.connect( city, s.origin, s.fluid );
		s.film.setDomain( city, s.district.shelter, s.origin, city.climate( centre, false ).wetness );
		s.mains.connect( city, s.origin, s.fluid, s.film.intakes() );
		s.iron.publish( city, s.origin, [&]( uint32_t port ) { return s.mains.pose( port ); } );
		s.canopy.publish( s.district.shelter, s.district.staticBounds(), s.iron.committed() );
		s.resident = true;
	}
	s.focus = centre - s.origin;
	FractureResidency edges;
	if ( s.fracture.stream( centre, s.origin, edges ) || changed ) {
		s.members.stream( entities, edges, fixtures(), s.origin );
		if ( changed && s.dormant.size() )
			s.restore( entities );
		s.district.fixtures( fixtures() );
		s.particleIndex.install( s.district.scene() );
		++s.counts.fixedBuilds;
		s.fixturesChanged = true;
		s.rigid.wakeAll();
		s.wakeWater();
		for ( const auto& b : bodies() )
			s.members.publish( entities, b, s.origin );
		s.syncSceneQueries();
	}
	s.refresh();
}
void World::step( const City& city, const Rig& rig, const Receiver& recipient, Cast& cast,
				  const Procession& procession, Registry& entities ) {
	ORRA_PROFILE_SCOPE( "Physics.World.Step" );
	stream( city, rig.position, entities );
	auto& s = *state;
	s.gather.capture( entities, rig, recipient, cast, procession, s.origin );
	const auto soles = s.treadContact( entities, rig );
	const auto& turned = procession.intercept().deflection;
	if ( turned.hit.carrier.id )
		s.scatter.accept( entities, turned, false );
	for ( int side : { 0, 1 } )
		s.sole( rig, city, side );
	const auto& exposure = rig.surface().local;
	const auto weather = city.climate( rig.position, false );
	weather::Exposure outside;
	outside.airC = weather.airC;
	outside.relativeHumidity = weather.relativeHumidity;
	outside.windMps = weather.windMps;
	outside.rain = weather.liquid();
	advance( { s.gather.span(), rig.injuryEvents(), procession.enemyEvents(), exposure, weather.sleet,
			   weather.snow, weather.rain, &outside, weather.wetness, weather.snowCover, &city, weather.storm },
			 entities );
	traction::receivePose( entities, { soles.owner, rig.position, rig.yaw }, s.particleIndex.fixedAtEntry(),
						   s.coating.ledger, s.district, s.film, s.counts.feet, soles.link, s.origin.z,
						   { rig.surface().bootWater, weather.wetness, weather.snowCover } );
	// A single root receipt per actual support crossing. No selection of
	// the closest limb from the final pose or second application of force.
	if ( const auto& landing = rig.touchdown(); landing && landing.sequence != s.lastLanding ) {
		uint64_t site = 0;
		for ( const auto& p : drivenSites() )
			if ( p.instance == impact::nell ) {
				site = p.id | uint64_t( 0xffff );
				break;
			}
		if ( !site )
			throw std::logic_error( "Landing without an attached receiver" );
		const auto tile = StaticTile::at( landing.pointCm.xy );
		uint64_t surface = ( uint64_t( 0x1fff ) << 48 ) | ( tile.inside() ? uint64_t( tile.index() ) + 1 : 0 );
		Material m = Material::None;
		const auto local = landing.pointCm - s.origin;
		const auto paving = traction::atFloor( s.particleIndex.fixedAtEntry(), local );
		if ( paving.receiver ) {
			surface = paving.receiver;
			m = paving.material;
		}
		s.responses.landing( impact::nell, site, surface, m, landing );
		s.lastLanding = landing.sequence;
	}
	s.publish( cast, rig.position );
}
void World::advance( const Interface& input, Registry& entities ) {
	ORRA_MARK_MODULE_RAN( "Physics/Rigid/Types" );
	ORRA_MARK_MODULE_RAN( "Physics/Rigid/Gravity" );
	auto& s = *state;
	if ( !s.resident || !input.air.valid() ||
		 !( input.wetness >= 0 && input.wetness <= 1 && input.snowCover >= 0 && input.snowCover <= 1 ) )
		throw std::logic_error( "Physics requires streamed weather and collision" );
	const auto& weatherOutside = input.exterior ? *input.exterior : input.air;
	s.column.condition( { weatherOutside.windMps, s.gravity, input.rain >= 0 ? input.rain : weatherOutside.rain,
						  input.sleet, input.snow, weatherOutside.airC, weatherOutside.relativeHumidity,
						  input.storm } );
	s.column.integrate( 1. / SimulationHz );
	if ( input.sources )
		s.sources( entities, *input.sources, 1. / SimulationHz );
	s.counts.expiredArrivals += s.responses.begin();
	s.drive( input.sites, entities );
	s.surfaceWetness = input.wetness;
	s.surfaceAirC = weatherOutside.airC;
	const Coating::Commit coat{
		s.coating,	   s.district,			s.rigid,		 s.members, entities, s.counts.step + 1,
		input.wetness, weatherOutside.airC, marker::project, &s.film };
	s.particles.receive( entities, input.applied, s.origin, true );
	s.particles.receive( entities, input.returned, s.origin, false );
	for ( const auto& e : input.applied )
		if ( e.hit.carrier.id )
			s.scatter.accept( entities, e, true );
	for ( const auto& e : input.returned )
		if ( e.hit.carrier.id )
			s.scatter.accept( entities, e, false );
	const auto gust = s.column.eddy.relative( s.origin );
	s.particles.weather( input.exterior ? *input.exterior : input.air, s.focus, 0x57454154484552ull,
						 input.sleet, input.snow, input.rain, &s.district.shelter, s.gravity, nullptr, &gust );
	// Keep start poses until all time-of-impact queries have finished.
	// A translating rigid uses its actual displacement through this tick.
	s.wakeWater();
	const auto& exterior = input.exterior ? *input.exterior : input.air;
	const auto air = gas::ambient( exterior.airC, exterior.relativeHumidity );
	const auto climate =
		input.sources ? input.sources->climate( s.focus + s.origin, false ) : weather::Climate{};
	const double cloud = std::clamp(
		std::max( { climate.fog, climate.storm, climate.precipitation(), exterior.rain } ), 0.f, 1.f );
	const water::Constituents::Boundary transfer{ air, basin::sky( air, climate.sineAltitude, cloud ),
												  exterior.windMps, climate.lightDirection, s.gravity };
	s.receipts.interval( double( s.counts.step + 1 ) / SimulationHz,
						 exterior.rain > 0.f
							 ? rainfall::temperature( exterior.airC, exterior.relativeHumidity ).kelvin
							 : air.kelvin );
	s.fluid.setRain( FOrraPrecipitation::LiquidKgM2S( exterior.rain ) );
	s.film.setWeather( exterior, s.gravity, {}, {}, &s.column );
	if ( s.film.needsStep() ) {
		ORRA_PROFILE_SCOPE( "Physics.Street.Step" );
		s.film.step( StreetJobs{}, s.mains );
	}
	s.mains.advance(
		double( s.counts.step + 1 ) / SimulationHz, std::max( 0.f, -s.gravity.z ), s.fluid,
		[&]( uint32_t inlet ) { s.film.wakeDrain( inlet ); },
		[&]( const drainage::Mains::Release& r ) { s.receipts.accept( s.fluid, r ); } );
	// Rigid bodies and paid particles see the whole sweep. Rain
	// and the submitted mesh share the committed end of that sweep.
	if ( s.district.shapes.size() - s.district.total < s.iron.committed().size() )
		throw std::length_error( "Moving weather fittings exceed district capacity" );
	const bool changedIron =
		s.iron.advance( [&]( uint32_t port ) { return s.mains.pose( port ); },
						[&]( const Collider& c ) {
							s.district.shapes[s.district.total++] = c;
							if ( simd_any( c.angularRadS != V3{} ) && s.rigid.hasSleepingBodies() )
								s.rigid.wakeInfluenced( rigid::path( c ).bounds(), CollisionFilter::of( c ) );
						} );
	if ( changedIron )
		s.canopy.swing( s.iron.committed() );
	s.members.wakeExchange( s.rigid, s.counts.step, exterior.rain, exterior.relativeHumidity );
	const auto wetProbe = [&]( V3 p ) -> std::optional<float> {
		const auto q = s.film.sample( p );
		if ( !q.valid )
			return std::nullopt;
		return q.wetness;
	};
	s.coating.wakeGrip( s.rigid, input.wetness, input.snowCover, s.film.revision(), wetProbe );
	const bool integrate = s.rigid.needsStep();
	if ( integrate ) {
		ORRA_PROFILE_SCOPE( "Physics.Rigid.Step" );
		s.rigid.stepActive(
			s.district.scene(), s.gravity,
			[&]( Body& b ) {
				const bool covered =
					exterior.rain > 0 && porous::profile( b.material ) &&
					s.district.shelter.blocked(
						b.positionCm +
						V3{ 0, 0, rigid::frame( b.positionCm, b.shape, b.rotation ).extent().z } );
				return s.fluid.withExchanges(
					[&]( const FluidWorld::Exchange& e ) {
						if ( e.source != FluidWorld::Supply::Pore || e.signedM3 > 0. )
							throw std::logic_error( "Unexpected pore debit" );
						s.receipts.markOff( e );
					},
					[&] {
						return s.members.exchange( entities, b, s.fluid, s.gravity, s.counts.step, exterior,
												   covered );
					} );
			},
			IntegrationJobs{},
			[&]( const rigid::CollisionSite& site ) {
				const bool protectedSite =
					( input.wetness > 0 || input.snowCover > 0 ) && s.district.shelter.blocked( site.pointCm );
				const auto liquid = s.district.street( site.b ) &&
											street_film::upperContact( site.frameB, site.pointCm, site.normal )
										? s.film.sample( site.pointCm )
										: street_film::Sample{};
				const float localWet = liquid.valid ? liquid.wetness : ( protectedSite ? 0.f : input.wetness );
				return surface::grip( s.coating.ledger, site, localWet, protectedSite ? 0.f : input.snowCover );
			},
			s.particleIndex.recording() );
		// Only solved support on tagged paving can transfer tangential
		// momentum. Pair work from the contact solver stays unchanged.
		for ( const auto& event : s.rigid.contacts() ) {
			if ( !s.district.street( event.b ) )
				continue;
			auto* body = s.rigid.find( event.a );
			if ( !body )
				continue;
			auto q = street_film::exchange( s.film, s.rigid, *body, event, s.district.staticBounds() );
			if ( q.coupledKg > 0 ) {
				++s.counts.shearContacts;
				s.counts.shearLossJ += q.lossJ;
			}
		}
		s.coating.rememberGrip( s.district, s.rigid, input.wetness, input.snowCover, s.film.revision(),
								wetProbe );
		for ( auto id : s.rigid.newlySlept() ) {
			s.fluid.sleep( *s.rigid.find( id ) );
			s.members.sleepExchange( id, s.counts.step );
		}
		++s.counts.rigidSteps;
	} else
		s.rigid.clearEvents();
	const auto after = bodies();
	const auto damage =
		s.district.moving().empty() && s.rigid.contacts().empty()
			? FractureEvents{}
			: s.fracture.step( s.district.moving(), s.rigid.contacts(), s.dormant.room( after ) );
	for ( const auto& hit : s.rigid.contacts() ) {
		const float fixedJ = damage.claimedJ( hit );
		const float tornJ = detached::impact( entities, s.members, s.fracture, s.rigid, hit, fixedJ );
		const float claimedJ = fixedJ + tornJ;
		s.responses.contact( hit, s.buffers[s.latest], s.rigid, s.origin, s.gravity, claimedJ );
		coat.pair( hit, claimedJ, [&]( const surface::Lift& offered ) { return s.cargo.lift( offered ); } );
	}
	for ( const auto& burst : damage.bursts ) {
		const auto fine = fracture::shedding( burst.material );
		const float budget = std::min( burst.secondaryJ, burst.energyJ );
		const float dust = burst.material != Material::Limestone && burst.yieldBasisJ > 1.f ? .12f : 0.f;
		const uint64_t seed = burst.id ^ ++s.fractureSequence;
		const float dustWork = budget * dust;
		s.particles.emit( { seed, fine, burst.pointCm, burst.normal, burst.incidentMps,
							burst.yieldBasisJ * ( 1.f - dust ), 2.f, burst.fraction },
						  budget - dustWork );
		if ( dustWork > 0.f )
			s.particles.emit( { seed ^ 0x8afd08874f31a6cbULL, Material::Dust, burst.pointCm, burst.normal,
								burst.incidentMps, burst.yieldBasisJ * dust, 1.5f, burst.fraction },
							  dustWork );
	}
	const State::SprayPath spray{ s, entities };
	water::AdmissionBudget sprayBudget;
	spray.drain( [&]( const water::Splash& e ) { return s.particles.admit( e ); }, sprayBudget );
	const bool carriesWater = !s.runoff.active().empty();
	const bool scatter = s.scatter.active();
	if ( !s.particles.active().empty() || !s.cargo.active().empty() || carriesWater || scatter ) {
		if ( s.particles.needsQueries() || !s.cargo.active().empty() || carriesWater || scatter ) {
			s.particleIndex.update( s.district.moving(), after, integrate );
			++s.counts.dynamicBuilds;
		}
		if ( scatter ) {
			s.scatter.advance( input.air.windMps, [&]( V3 a, V3 b, float from ) {
				// A fitted contact can be inside its coarse driven proxy.
				// Reject crossing the actual static and rigid world here.
				// Character visibility still resolves against submitted skin.
				return s.particleIndex.sweepSphere( a, b, 0.f, ~drivenGroup, 0, from, 1.f ).b != 0;
			} );
		}
		// Both traces use the same frozen swept geometry. Only the serial
		// commits touch receiving stores. Finish runoff (including daughters)
		// before settling airborne material and advancing the spray.
		const auto queries = []( size_t count, const auto& query ) {
			ORRA_PROFILE_SCOPE( "Physics.Air.Traces" );
			ORRA_MARK_MODULE_RAN( "Physics/Collision/QBVH4" );
			::engine::physics::collision::qbvh4Settings().forQueries( count, query );
		};
		const auto fly = [&]( const auto& dispatch ) {
			const roof::Ambient air{ s.gravity, weatherOutside.windMps,
									 airDensityKgM3( weatherOutside.airC, weatherOutside.relativeHumidity ),
									 gust };
			s.runoff.step( dispatch, air, s.particleIndex, s.district.shelter, s.fluid,
						   State::ReceiverPath{ s, entities } );
		};
		if ( !s.cargo.active().empty() ) {
			const auto traces = [&]( size_t carriers, const auto& carrier ) {
				if ( !carriesWater )
					return queries( carriers, carrier );
				fly( [&]( size_t drops, const auto& drop ) {
					queries( drops + carriers, [&]( size_t i ) {
						if ( i < drops )
							drop( i );
						else
							carrier( i - drops );
					} );
				} );
			};
			s.cargo.stepBatch(
				s.particleIndex, s.district.shelter, s.column.air, s.focus,
				[&]( uint64_t id, V3 place, const surface::Parcel& contents, V3 normal ) {
					return coat.deposit( id, place, contents, normal );
				},
				traces );
		} else if ( carriesWater )
			fly( queries );
		if ( !s.particles.active().empty() ) {
			ORRA_PROFILE_SCOPE( "Physics.Particles.Step" );
			s.particles.step( s.particleIndex, s.fluid, input.air, s.gravity, &s.district.shelter,
							  input.exterior, coat, &gust, spray, spray );
		}
	}
	// Linked members remain solid for the producing tick. Release
	// changes membership atomically for the next collision interval.
	if ( damage.changed( FractureChange::Fixtures ) ) {
		for ( const auto& b : damage.released ) {
			const auto f = rigid::frame( b.positionCm, b.shape, b.rotation );
			s.rigid.wake( rigid::swept( f.centre, f.centre, f.extent() ) );
			s.rigid.add( s.members.release( entities, b, s.origin ) );
			detached::bind( entities, s.members, s.fracture, b, s.rigid );
			++s.released;
		}
		s.district.fixtures( fixtures() );
		s.particleIndex.install( s.district.scene() );
		++s.counts.fixedBuilds;
		s.fixturesChanged = true;
	}
	s.counts.rejected += damage.denied;
	s.fluid.setWind( exterior.windMps, airDensityKgM3( exterior.airC, exterior.relativeHumidity ) );
	if ( s.walkWater.needsStep( s.fluid ) )
		s.walkWater.step( s.fluid, s.receipts, s.gravity );
	if ( s.fluid.needsStep( s.gravity ) ) {
		ORRA_PROFILE_SCOPE( "Physics.Fluid.Step" );
		s.fluid.withExchanges(
			[&]( const FluidWorld::Exchange& e ) { s.receipts.rain( e ); },
			[&] {
				s.fluid.step(
					s.gravity, IntegrationJobs{},
					[&]( const FluidWorld::FaceTransfer& e ) { s.receipts.carry( e ); }, nullptr,
					[&]( const FluidWorld::CurrentTransfer& e ) {
						// The game has no prescribed external source here. All
						// arrivals must already have a typed inventory.
						s.receipts.current( e, []( const auto& ) { return liquids::Portion{}; } );
					} );
			} );
		s.receipts.finish();
		++s.counts.waterSteps;
		s.wakeWater();
	}
	// The schedule amortises integration over the stations of
	// each measured chart. dt is the actual time since its last update.
	s.receipts.thermal( s.fluid, transfer.read( s.district.shelter ), int( s.counts.step % SimulationHz ),
						SimulationHz );
	ORRA_MARK_MODULE_RAN( "Physics/Thermo/Enthalpy" );
	bool vacancy =
		( integrate || !damage.released.empty() ) && !bodies().empty() && s.archive( entities, s.origin );
	for ( size_t i = 0; i < bodies().size(); ) {
		const auto& b = bodies()[i];
		if ( ( !FractureWorld::owns( b.id ) && simd_any( simd_abs( b.positionCm.xy ) > District::reachCm ) ) ||
			 b.positionCm.z < State::terminalCm ) {
			s.retire( entities, b.id );
			vacancy = true;
		} else {
			if ( integrate || !b.asleep ) {
				const auto* prior = entities.get<Motion>( s.members.find( b.id ) );
				if ( !prior || !b.asleep || !prior->state.asleep || prior->state.poreKg != b.poreKg ||
					 prior->state.wetness != b.wetness )
					s.members.publish( entities, b, s.origin );
			}
			++i;
		}
	}
	if ( vacancy && s.dormant.pending() )
		s.restore( entities );
	if ( changedIron || integrate || damage.changed( FractureChange::Fixtures ) || vacancy ||
		 s.sceneQueriesDirty )
		s.syncSceneQueries();
	++s.counts.step;
	s.refresh();
}
uint64_t World::digest() const {
	const auto& s = *state;
	uint64_t key = std::rotl( s.waterline.digest(), 29 ) ^ s.counts.step ^
				   std::rotl( s.particles.digest(), 7 ) ^ std::rotl( s.fluid.digest(), 13 ) ^
				   std::rotl( s.dormant.digest(), 23 ) ^ std::rotl( s.fracture.digest(), 37 ) ^
				   std::rotl( s.rigid.digest(), 49 ) ^ std::rotl( s.members.exchangeDigest(), 31 );
	auto add = [&]( uint64_t x ) { key = ( key ^ x ) * 1099511628211ull; };
	auto value = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
	if ( s.column.enabled ) {
		const auto& flow = s.column.eddy;
		if ( flow.amplitude != 0. || flow.target != 0. ) {
			add( std::bit_cast<uint64_t>( flow.amplitude ) );
			add( std::bit_cast<uint64_t>( flow.target ) );
		}
		add( std::bit_cast<uint64_t>( double( flow.advectCm.x ) ) );
		add( std::bit_cast<uint64_t>( double( flow.advectCm.y ) ) );
		for ( const auto& b : s.column.bands )
			if ( b.numberPerM3 > 0 ) {
				add( b.generation );
				value( b.radiusCm );
				value( b.numberPerM3 );
				add( std::bit_cast<uint64_t>( b.seconds ) );
				for ( int k = 0; k < 3; ++k ) {
					add( std::bit_cast<uint64_t>( double( b.driftM[k] ) ) );
					value( b.velocityMps[k] );
				}
			}
	}
	auto vector = [&]( V3 v ) {
		value( v.x );
		value( v.y );
		value( v.z );
	};
	add( s.fractureSequence );
	add( s.soleSequence );
	add( s.coating.ledger.digest() );
	add( s.coating.overflow );
	add( s.film.digest() );
	if ( const auto h = s.walkWater.digest() )
		add( h );
	if ( const auto drainage = s.catchments.digest() )
		add( drainage );
	if ( const auto shed = s.runoff.digest() )
		add( shed );
	if ( const auto light = s.scatter.digest() )
		add( light );
	if ( const auto h = s.cargo.digest() )
		add( h );
	if ( const auto h = s.vents.digest() )
		add( h );
	if ( const auto traction = s.coating.traction.digest() )
		add( traction );
	if ( s.lastLanding )
		add( s.lastLanding );
	if ( const auto serial = s.responses.sequence() )
		add( serial );
	vector( s.gravity );
	vector( s.focus );
	vector( s.origin );
	for ( auto p : s.buffers[s.latest].visible() ) {
		add( p.id );
		vector( p.localCm );
		value( p.radiusCm );
		if ( p.halfSpineCm )
			value( p.halfSpineCm );
		value( p.coupledKg );
		add( p.displaces );
		if ( p.observePassage )
			add( ( uint64_t( p.instance ) << 8 ) | p.part );
	}
	for ( int i : { 0, 1 } ) {
		value( s.previousZ[i] );
		add( s.unloaded[i] );
	}
	if ( s.pressure.previous.valid ) {
		add( s.pressure.sequence );
		vector( s.pressure.previous.originCm );
		for ( const auto& m : s.pressure.previous.link )
			for ( int i = 0; i < 4; ++i )
				vector( m.columns[i].xyz );
	}
	add( s.counts.rejected );
	add( s.released );
	return key;
}
} // namespace orra::physics
