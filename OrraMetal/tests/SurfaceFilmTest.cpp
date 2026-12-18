#include "Game/Physics/SurfaceUpload.hpp"
#include "Game/Physics/AirCargo.hpp"
#include "Game/Physics/Particles.hpp"
#include "Game/Physics/SheetContact.hpp"
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
constexpr V3 stream{ 2500, -2500, 0 };
constexpr V3 open{ -25, 25, 0 }, covered{ 25, 25, 0 };
constexpr double packetKg = 2.e-7;
void need( bool passed, const char* reason ) {
	if ( !passed )
		throw std::logic_error( reason );
}
void equal( double a, double b, const char* reason ) {
	need( std::abs( a - b ) <= 1.e-18 + std::abs( b ) * 1.e-8, reason );
}
sf::Parcel ash( float closing = .42f ) {
	constexpr auto kind = FieldKind::Ash;
	return { kind, packetKg, 0., sf::settled::referenceM( kind ), closing, 0 };
}
sf::Parcel ember() {
	constexpr auto kind = FieldKind::Ember;
	return { kind, packetKg, packetKg * grain( kind ).heatJkgK * 1150., sf::settled::referenceM( kind ) };
}
struct Road {
	using Matter = City::Matter;
	using Source = City::Source;
	static constexpr float shelterFloorCm = -80;
	City::Parcel parcel{};
	City::Boundary floor{};
	bool covered = true;
	explicit Road( bool cover ) : covered( cover ) {
		floor.centre = { 50, 25, -12 };
		floor.half = { 150, 25, 12 };
		floor.streetReceiver = true;
		floor.matter = Matter::Stone;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
	template <class F> void forEachBoundary( StaticTile tile, const F& fn ) const {
		const V2 centre = tile.lowCm() + 50.f - parcel.origin.xy;
		if ( simd_all( simd_abs( centre - floor.centre.xy ) <= floor.half.xy + 50.f ) )
			fn( parcel, 0u, floor );
	}
	template <class F, class G> void forEachShelter( F emit, G ) const {
		if ( covered )
			emit( V2{ 0, -100 }, V2{ 500, 200 }, 170.f, 0.f );
	}
};

struct Scene {
	Road road{ true };
	Registry registry;
	Members members;
	District district;
	StreetFilm film;
	RigidWorld world;
	Coating coat;
	V3 origin{};
	const uint64_t ground = boundaryId( road.parcel, 0 );
	Coating::Commit capture{ coat, district, world, members, registry, 3, 0, 18, nullptr, &film };

	Scene() {
		members.reserve( registry );
		district.fixed = district.still = district.total = 1;
		district.streets[0] = ground;
		district.streetCount = 1;
		location( {} );
		weather::Exposure air{};
		air.relativeHumidity = 1;
		air.airC = 18.f;
		film.setWeather( air, earth );
		need( !district.shelter.blocked( open ) && district.shelter.blocked( covered ), "Incorrect shelter" );
	}
	void location( V3 next ) {
		world.shift( origin - next );
		origin = next;
		district.shapes[0] = boundaryCollider( road.parcel, 0, road.floor, origin );
		district.shelter.load( road, origin );
		film.setDomain( road, district.shelter, origin, 0, []( V2 p ) {
			street::Profile bed{};
			bed.heightCm = -.02f * p.x;
			bed.grade = { -.02f, 0 };
			return bed;
		} );
	}
	V3 local( V3 point ) const { return point - road.floor.centre; }
	sf::Receipt land( V3 point, sf::Parcel q = ash() ) {
		const auto digest = film.digest();
		const auto r = capture.deposit( ground, local( point ), q );
		equal( r.retainedKg + r.rejectedKg, q.kg, "Mass lost" );
		equal( r.retainedHeatJ + r.rejectedHeatJ, q.heatJ, "Packet heat lost" );
		need( film.digest() == digest, "Capture charged the carrier twice" );
		return r;
	}
	void soak( V3 p, double volume = .001 ) {
		need( film.deposit( p - origin, volume ), "Rejected water" );
		const auto w = film.sample( p - origin );
		need( w.valid && w.wetness == 1, "No physical film" );
	}
	float wet( V3 point ) {
		float w = -1;
		capture.target( ground, local( point ),
						[&]( Entity, const sf::Site&, const auto&, sf::Climate c ) { w = c.wetness; } );
		need( w >= 0 && w <= 1, "Missing physical receiver" );
		return w;
	}
	SurfaceStamp read( V3 toRender = {} ) const {
		const auto state = coat.ledger.digest(), water = film.digest();
		const auto page = coat.pack( district, world, -origin, toRender, nullptr, capture.step, capture.wetness,
									 capture.airC, nullptr, nullptr, capture.film );
		auto draw = std::make_unique<SurfaceDraw>();
		SurfaceUpload up( draw.get(), coat, district, world, -origin, toRender, capture.step, capture.wetness,
						  capture.airC, nullptr, capture.film );
		up.finish( 1 );
		need( state == coat.ledger.digest() && water == film.digest(), "Observer modified simulation" );
		need( page.count == 1 && draw->page.count == 1 && up.bindings().owners[0] == ground &&
				  !std::memcmp( page.rows, draw->page.rows, sizeof( SurfaceStamp ) ),
			  "Upload and probe disagree" );
		return page.rows[0];
	}
};

void authority() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	const auto empty = s.coat.ledger.digest();
	need( s.film.sample( open ).valid && s.wet( open ) == 0 && s.land( open ).status == sf::Status::Unchanged,
		  "Dry control captured" );
	s.capture.wetness = 1;
	need( s.wet( open ) == 0 && s.land( open ).status == sf::Status::Unchanged &&
			  s.coat.ledger.digest() == empty,
		  "Ambient rain overrode a valid dry film" );
	s.capture.film = nullptr;
	need( s.wet( open ) == 1 && !s.wet( covered ), "Fallback weather" );
	s.capture.film = &s.film;
	s.capture.wetness = 0;
	s.soak( covered );
	need( s.wet( covered ) == 1 && s.wet( open ) == 0, "Shared roof or crossed the street" );
	s.capture.film = nullptr;
	need( s.land( covered ).status == sf::Status::Unchanged, "Legacy covered control" );
	s.capture.film = &s.film;
	s.district.streetCount = 0;
	need( !s.wet( covered ) && s.land( covered ).status == sf::Status::Unchanged,
		  "Untagged support borrowed water" );
	s.district.streetCount = 1;
	const auto r = s.land( covered );
	const double retained = sf::settled::response( ash(), 1 ).retention;
	need( r.status == sf::Status::Partial && std::abs( retained - 20. / 27. ) < .00001,
		  "Unexpected binding law" );
	equal( r.retainedKg, retained * packetKg, "Covered wet ash" );
	std::printf( "Covered capture dry 0, no-film 0, wet %.8f, resident %.11g kg\n", retained, r.retainedKg );
	auto& floor = s.district.shapes[0];
	floor.positionCm.z += street_film::contactToleranceCm();
	need( s.wet( covered ) == 1, "Missed inclusive grade boundary" );
	floor.positionCm.z += .01f;
	need( !s.wet( covered ), "Leaked water over grade boundary" );
	s.capture.wetness = 1;
	need( !s.wet( covered ) && s.wet( open ) == 1, "No-data fallback ignored shelter" );
	s.capture.wetness = 0;
	floor.positionCm = s.road.floor.centre;
	s.soak( V3{ -75, 25, 0 } );
	const V3 side{ -100, 25, -1 };
	need( s.film.sample( side ).wetness > 0 && s.wet( side ) == 0, "Vertical side borrowed street water" );
}
void lateral() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	s.soak( open, .0025 );
	need( !s.wet( covered ) && s.land( covered ).status == sf::Status::Unchanged,
		  "Dry neighbor accepted prematurely" );
	s.location( stream );
	need( !s.wet( covered ) && s.wet( open ) == 1, "Shift exchanged signed cell contents" );
	unsigned elapsed = 0;
	for ( ; elapsed < 20 * StreetFilm::intervals && s.wet( covered ) < .95f; ++elapsed )
		s.film.step();
	const auto w = s.film.sample( covered - stream );
	const auto r = s.land( covered );
	need( w.valid && w.wetness >= .95f && s.wet( covered ) == w.wetness && r.retainedKg > 0,
		  "Runoff across a roof edge failed to alter ash" );
	equal( r.retainedKg, packetKg * sf::settled::response( ash(), w.wetness ).retention, "Wrong local amount" );
	const auto stamp = s.read( stream );
	s.location( {} );
	need( s.wet( covered ) == w.wetness && simd_all( s.read().centreRadiusCm == stamp.centreRadiusCm ),
		  "Reverse shift detached receiver" );
	std::printf( "Runoff reached cover at %u intervals, wet %.6g, held %.10g kg\n", elapsed, w.wetness,
				 r.retainedKg );
}
void observer() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	need( s.land( covered, ash( 0 ) ).retainedKg == packetKg, "Dry ash" );
	const auto before = s.read();
	const auto history = s.coat.ledger.digest();
	s.soak( covered );
	const auto after = s.read();
	need( simd_all( before.response == after.response ) && history == s.coat.ledger.digest(),
		  "Runoff rewrote powder mass" );
	const auto dark = sf::settled::profile( FieldKind::Ash )->data.wetBrightness;
	const float brightness = float( after.pigment.colorRough.x ) / float( before.pigment.colorRough.x );
	need( std::abs( brightness - dark ) < .001f, "Pigment ignored wetness" );
	std::printf( "Wet/dry linear red %.8g target %.8g\n", brightness, dark );

	auto nearEdge = std::make_unique<Scene>();
	auto& edge = *nearEdge;
	edge.soak( covered );
	edge.capture.project = []( uint64_t, const sf::Site& site ) {
		return sf::Anchor::shell( site.pointCm + V3{ .2f, 0, 0 }, site.normal, 1.f );
	};
	const V3 left{ -.0009765625f, 25, 0 };
	const V3 toRender{ 50000, 0, 0 };
	need( edge.film.sample( left ).wetness == 0 &&
			  edge.film.sample( ( left + toRender ) - toRender ).wetness > 0,
		  "Inexact eye offset was not exercised" );
	need( edge.land( left, ash( 0 ) ).retainedKg > 0, "Signed dry receiver" );
	const auto local = edge.read();
	const auto shifted = edge.read( toRender );
	need( local.centreRadiusCm.x > 0 && local.pigment.colorRough.x == before.pigment.colorRough.x &&
			  shifted.pigment.colorRough.x == before.pigment.colorRough.x,
		  "Render shell or eye shift borrowed the neighboring liquid" );
}
void release() {
	auto exercise = []( bool wet ) {
		auto scene = std::make_unique<Scene>();
		auto& s = *scene;
		need( s.land( covered, ash( 0 ) ).retainedKg == packetKg, "Failed to seed release" );
		if ( wet )
			s.soak( covered );
		const auto digest = s.film.digest();
		Collision c{};
		c.b = s.ground;
		c.localPointBCm = s.local( covered );
		c.dissipatedJ = c.slidingJ = .6f;
		c.workAtContact = true;
		c.pointCm = covered;
		c.fraction = .43f;
		unsigned accepted = 0;
		sf::Lift lifted;
		s.capture.pair( c, 0, [&]( const sf::Lift& packet ) {
			lifted = packet;
			++accepted;
			return true;
		} );
		need( s.film.digest() == digest && accepted == 1 && lifted.receiver == s.ground &&
				  lifted.birthFraction == c.fraction && lifted.kg > 0 && lifted.kg < packetKg,
			  "Release did not preserve receiver, source volume, or birth" );
		equal( s.coat.heldKg + lifted.kg, packetKg, "Lift mass" );
		equal( s.coat.workJ + lifted.workJ + lifted.detachmentJ, c.slidingJ * .5, "Lift work" );
		return lifted.kg;
	};
	const double dry = exercise( false ), wet = exercise( true );
	need( dry > wet && wet > 0, "Wet ash detached as if dry" );
	std::printf( "Lift dry %.9g kg, wet %.9g kg\n", dry, wet );
}
void thermal() {
	auto exercise = []( bool wet ) {
		auto scene = std::make_unique<Scene>();
		auto& s = *scene;
		if ( wet )
			s.soak( covered );
		const auto q = ember();
		need( s.land( covered, q ).retainedHeatJ == q.heatJ, "Ember landing" );
		s.capture.step += 12;
		const auto& b = s.district.shapes[0];
		const auto site = sf::localSite( s.ground, b.material, b.shape, s.local( covered ) );
		const auto value = s.coat.ledger.grains( site, { s.capture.step, float( wet ), 18 } );
		need( value.heat() > 0 && value.heat() < q.heatJ, "Thermal loss" );
		const auto cooled = s.land( covered, ash( 0 ) );
		equal( value.heat() + cooled.cooledJ, q.heatJ, "Cooling counted twice" );
		return cooled.cooledJ;
	};
	const auto dry = exercise( false ), wet = exercise( true );
	need( wet > dry && dry > 0, "Wet conduction ignored at contact" );
	std::printf( "Heat lost after 12 intervals dry %.8g J, wet %.8g J\n", dry, wet );
}
constexpr V3 corner{ -100, 25, 0 };
constexpr V3 upDominant{ -.6f, 0, .8f };
constexpr V3 sideDominant{ -.8f, 0, .6f };
constexpr V3 noNormal{};
constexpr uint64_t moving = ( 4ull << 60 ) | 24;

void edges() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	s.soak( V3{ -75, 25, 0 } );
	need( s.film.sample( corner ).wetness == 1, "Edge wetness" );
	const auto& floor = s.district.shapes[0];
	const auto frame = rigid::frame( floor.positionCm, floor.shape, floor.rotation );
	auto selected = [&]( V3 point, V3 normal, bool expected ) {
		const auto chart = sf::site( s.ground, floor.material, frame, point, normal );
		need( street_film::upperFace( chart.normal ) == expected &&
				  street_film::upperContact( frame, point, normal ) == expected,
			  "Manifold and selected chart disagree" );
		float wet = -1;
		s.capture.target(
			s.ground, s.local( point ),
			[&]( Entity, const sf::Site& at, const auto&, sf::Climate climate ) {
				need( sf::key( at ) == sf::key( chart ), "Coating changed the face" );
				wet = climate.wetness;
			},
			nullptr, normal );
		need( wet == float( expected ), "Face used the wrong climate" );
	};
	selected( corner, upDominant, true );
	selected( corner, sideDominant, false );
	selected( corner, noNormal, false );
	selected( corner, simd_normalize( V3{ -1, 0, 1 } ), false );
	selected( corner + V3{ 0, 0, -.5f * rigid::skinCm }, upDominant, true );
	selected( corner + V3{ 0, 0, -2.f * rigid::skinCm }, upDominant, false );
	selected( corner + V3{ 2.f * rigid::skinCm, 0, 0 }, sideDominant, true );
	selected( corner + V3{ 0, 0, -24.f }, upDominant, false );
	const V3 local = s.local( corner );
	const auto side = s.capture.deposit( s.ground, local, ash(), sideDominant );
	const auto absent = s.capture.deposit( s.ground, local, ash() );
	const auto top = s.capture.deposit( s.ground, local, ash(), upDominant );
	need( side.status == sf::Status::Unchanged && absent.status == sf::Status::Unchanged &&
			  top.retainedKg > 0 && s.coat.ledger.size() == 1,
		  "Normal witness lost or guessed a top contact" );
	need( s.capture( s.ground, local, 1.e-8f, sideDominant ) > 0 && s.coat.ledger.size() == 2 &&
			  s.capture( s.ground, local, 1.e-8f, upDominant ) > 0 && s.coat.ledger.size() == 2,
		  "Dust aliased adjacent face addresses" );
	const auto sphere = rigid::frame( V3{}, { Geometry::Sphere, { 1, 1, 1 } }, identity );
	need( !street_film::upperContact( sphere, V3{ 0, 0, 1 }, V3{ 0, 0, 1 } ), "Sphere accepted sheet" );
	std::printf( "Edge zero normal, tied, diagonal, skin, underside and true top checked\n" );
}

void shearFace() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	s.soak( V3{ -75, 25, 0 } );
	Body b;
	b.id = moving;
	b.shape.halfCm = { 2, 2, 2 };
	b.positionCm = corner + V3{ 0, 0, 2 };
	b.velocityMps = { 0, 1, 0 };
	auto& object = s.world.add( b );
	auto push = [&]( V3 n, uint64_t receiver ) {
		Collision h{};
		h.a = moving;
		h.b = receiver;
		h.normal = n;
		h.pointCm = corner;
		h.localPointBCm = s.local( corner );
		h.localPointACm = corner - b.positionCm;
		h.impulseNs = n * .12f;
		return street_film::exchange( s.film, s.world, object, h, s.district.staticBounds() );
	};
	const auto dry = s.film.digest();
	need( !push( sideDominant, s.ground ).coupledKg && !push( noNormal, s.ground ).coupledKg &&
			  !push( upDominant, s.ground + 1 ).coupledKg && dry == s.film.digest() &&
			  simd_all( object.velocityMps == b.velocityMps ),
		  "False sheet impulse" );
	const auto receipt = push( upDominant, s.ground );
	need( receipt.coupledKg > 0 && receipt.lossJ > 0 && object.velocityMps.y < b.velocityMps.y &&
			  simd_all( receipt.bodyNs == -receipt.filmNs ),
		  "Top rejected a tangential exchange" );
	std::printf( "Shear edge accepted %.8g kg, lost %.8g J\n", receipt.coupledKg, receipt.lossJ );
}

void sleepingFace( bool top ) {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	// Put the face a quarter centimetre inside the hydraulic support
	// to isolate the contact feature from domain edge rounding.
	s.road.floor.centre.x += .25f;
	s.location( {} );
	auto& f = s.district.shapes[0];
	f.friction = .5f;
	f.restitution = 0;
	Body b;
	b.id = moving;
	b.material = Material::Glass;
	b.friction = .5f;
	b.restitution = 0;
	b.shape.halfCm = top ? V3{ 5, 4, 1 } : V3{ 1, 4, 1 };
	b.positionCm = top ? V3{ -75, 25, 1 } : V3{ -100.75f, 25, -1.5f };
	s.world.add( b );
	const V3 force = gravityMps2 * ( top ? V3{ 0, .45f, -1 } : V3{ 1, .45f, 0 } );
	unsigned reads = 0, loaded = 0;
	auto wet = [&]( V3 p ) -> std::optional<float> {
		++reads;
		const auto q = s.film.sample( p );
		if ( !q.valid )
			return std::nullopt;
		loaded += q.wetness > 0;
		return q.wetness;
	};
	unsigned sampled = 0;
	for ( unsigned t = 0; t < 180 && s.world.needsStep(); ++t ) {
		s.world.stepActive(
			s.district.scene(), force, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& site ) {
				const bool eligible = s.district.street( site.b ) &&
									  street_film::upperContact( site.frameB, site.pointCm, site.normal );
				need( eligible == top, "Active face changed" );
				++sampled;
				return sf::grip( s.coat.ledger, site, eligible ? wet( site.pointCm ).value_or( 0.f ) : 0.f,
								 0.f );
			} );
		s.coat.rememberGrip( s.district, s.world, 0, 0, s.film.revision(), wet );
	}
	need( sampled && s.world.find( moving )->asleep && s.coat.traction.tracked() && bool( reads ) == top &&
			  !loaded,
		  "Failed to retain the resting traction margin" );
	reads = 0;
	s.soak( V3{ -75, 25, 0 } );
	const auto woke = s.coat.wakeGrip( s.world, 0, 0, s.film.revision(), wet );
	need( bool( reads ) == top && bool( loaded ) == top && bool( woke ) == top &&
			  s.world.find( moving )->asleep != top,
		  "Dormant and active faces disagree" );
	std::printf( "Dormant %s %u sampled, %u wet lookups, %u wake\n", top ? "top" : "side", sampled, reads,
				 woke );
}

void normalDelivery() {
	auto scene = std::make_unique<Scene>();
	auto& s = *scene;
	s.soak( V3{ -75, 25, 0 } );
	auto index = std::make_unique<RigidIndex>();
	index->build( s.district.scene() );
	Particles particles;
	const V3 down{ 0, 0, -1 };
	particles.emit( { 743, Material::Dust, open + V3{ 0, 0, .4f }, down, down, .2f, .1f, 0 } );
	auto materialOnly = particles;
	auto submerged = particles;
	FluidWorld liquid;
	weather::Exposure dry{};
	unsigned powder = 0;
	auto capture = [&]( uint64_t receiver, V3 local, float kg, V3 n ) {
		need( receiver == s.ground && n.z > .9999f && std::abs( local.z - 12 ) < .01f, "Missing dust witness" );
		++powder;
		return kg;
	};
	for ( unsigned i = 0; i < 24; ++i )
		particles.step( *index, liquid, dry, earth, nullptr, nullptr, capture );
	need( powder > 0, "No dust incidences" );
	unsigned legacy = 0;
	for ( unsigned i = 0; i < 24; ++i )
		materialOnly.step( *index, liquid, dry, earth, nullptr, nullptr, [&]( uint64_t, V3, float kg ) {
			++legacy;
			return kg;
		} );
	need( legacy == powder, "Normal-free powder path changed" );
	// The liquid point formerly occupied a redundant V3 in Flight.
	// Exercise its original recipient with a nonzero displaced point.
	struct Water {
		unsigned count = 0;
		water::Entry entry( V3 a, V3, float ) const { return { 73, a, {}, 0, 1000 }; }
		bool ownsRain() const { return false; }
		void disturb( V3 point, V3, float, double ) {
			need( point.x < -20 && point.y > 20 && point.z > 0, "Lost the liquid entry point" );
			++count;
		}
		bool settle( const water::Cargo&, const water::Entry&, V3 ) { return false; }
	} flooded;
	const auto waterCount = submerged.active().size();
	submerged.step( *index, flooded, dry, earth );
	need( waterCount == flooded.count && submerged.active().empty(), "Liquid did not intercept every grain" );
	namespace air = orra::physics::field;
	air::AirCargo cargo;
	sf::Lift parcel{};
	parcel.receiver = moving;
	parcel.kind = FieldKind::Ash;
	parcel.kg = packetKg;
	parcel.workJ = .5 * packetKg;
	parcel.radiusM = ash().radiusM;
	// A short gravity-free flight keeps the oblique witness on the corner.
	parcel.pointCm = corner + .35f * upDominant;
	parcel.normal = -upDominant;
	need( cargo.lift( parcel ), "No carrier" );
	unsigned offers = 0;
	const air::Forcing airState{ {}, {}, 0, 0, 0, 22.f, .8f };
	for ( unsigned i = 0; i < 16 && !offers; ++i )
		cargo.step( *index, s.district.shelter, airState, {},
					[&]( uint64_t receiver, V3 p, const sf::Parcel& item, V3 n ) {
						need( receiver == s.ground && n.z > .7f && n.x < -.4f && std::abs( p.z - 12 ) < .05f,
							  "Missing carrier witness" );
						++offers;
						return s.capture.deposit( receiver, p, item, n );
					} );
	need( offers == 1, "No diagonal carrier contact" );
	std::printf( "Joined %u dust hits and %u airborne hit with a normal\n", powder, offers );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	authority();
	lateral();
	observer();
	release();
	thermal();
	edges();
	shearFace();
	sleepingFace( false );
	sleepingFace( true );
	normalDelivery();
	std::printf( "Street contact faces passed\n" );
	std::printf( "Surface film passed\n" );
	return 0;
}
