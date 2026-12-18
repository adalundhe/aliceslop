// A flat street and independent bridge isolate shoe traction from walls.
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/SoleContact.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/Physics/World.hpp"
#include "CoreMinimal.h"
#include <cstdio>
#include <memory>
using namespace orra;
using namespace orra::physics;
V3 City::collide( V3, V3 end, float ) const {
	return end;
}
V3 Cast::collide( V3, V3 end, float ) const {
	return end;
}
float City::landingFloor( V3, V2 ) const {
	return 0;
}
float City::ceiling( V3, float ) const {
	return 5000;
}

namespace {
namespace tg = orra::physics::traction;
namespace sf = orra::physics::surface;
constexpr uint64_t id = ( 1ull << 60 ) | 31;
constexpr uint64_t deck = id + 10;
constexpr V3 up{ 0, 0, 1 };
const auto& bootLaw = resources::Footing::Tread.data;
void check( bool condition, const char* message ) {
	if ( !condition )
		throw std::runtime_error( message );
}
void closeTo( double value, double expected, const char* why, double eps = 5.e-5 ) {
	if ( !( std::abs( value - expected ) < eps ) ) {
		std::fprintf( stderr, "%s %.12g versus %.12g\n", why, value, expected );
		throw std::runtime_error( why );
	}
}
struct Street {
	using Matter = City::Matter;
	using Source = City::Source;
	static constexpr float shelterFloorCm = -80;
	City::Parcel parcel{};
	City::Boundary floor{};
	bool covered = true;
	Street() {
		floor.centre = { 50, 25, -12 };
		floor.half = { 150, 25, 12 };
		floor.streetReceiver = true;
		floor.matter = Matter::Stone;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
	template <class F> void forEachBoundary( StaticTile tile, const F& visit ) const {
		const V2 centre = tile.lowCm() + 50.f - parcel.origin.xy;
		if ( simd_all( simd_abs( centre - floor.centre.xy ) <= floor.half.xy + 50.f ) )
			visit( parcel, 0u, floor );
	}
	template <class F, class G> void forEachShelter( F emit, G ) const {
		if ( covered )
			emit( V2{ 0, -100 }, V2{ 500, 200 }, 170.f, 0.f );
	}
};
struct Scene {
	Shelter shelter;
	bool street( uint64_t key ) const { return key == id; }
};
struct Ground {
	Street road;
	Scene scene;
	StreetFilm film;
	RigidIndex scenery;
	sf::Ledger ledger;
	Registry entities;
	Entity e = entities.create(), dirt = entities.create();
	Support feet[2]{};
	std::array<M4, 2> links{};
	tg::Placement at{ e, { 25, 25, 0 }, 0 };
	V3 origin{};
	City city;
	Cast cast;
	Collider sheet{}, raised{};
	Ground() {
		attachSupport( entities, e );
		check( entities.attach( dirt, sf::Layer{} ), "No wear receiver" );
		feet[0] = feet[1] = { V3{ 25, 25, .1f }, .1f, 0, 0, true };
		sheet.id = id;
		sheet.shape.halfCm = { 150, 25, 1 };
		sheet.material = Material::Limestone;
		raised = sheet;
		raised.id = deck;
		raised.material = Material::Wood;
		locate( {} );
	}
	void locate( V3 next ) {
		origin = next;
		sheet.positionCm = V3{ 50, 25, -1 } - origin;
		raised.positionCm = V3{ 50, 25, 39 } - origin;
		scene.shelter.load( road, origin );
		film.setDomain( road, scene.shelter, origin, 0, []( V2 ) { return street::Profile{}; } );
		std::array<Collider, 3> obstacles{ raised, sheet, sheet };
		obstacles[2].id = 4ull << 60;
		obstacles[2].material = Material::Glass;
		scenery.build( obstacles );
		for ( auto& foot : links ) {
			foot = matrix_identity_float4x4;
			foot.columns[3] = simd_make_float4( at.rootCm - origin, 1 );
		}
	}
	void rain() {
		for ( float x : { -25.f, 25.f, 75.f } )
			check( film.deposit( V3{ x, 25, 0 } - origin, .001 ), "Rain not retained" );
	}
	void notice( tg::Environment env = {} ) {
		tg::receivePose( entities, at, scenery, ledger, scene, film, feet, links, origin.z, env );
	}
	tg::Drive open( tg::Drive old = {}, bool cut = false ) {
		return beginGround( entities, e, at.rootCm, at.yaw, cut, old );
	}
	tg::Drive read( tg::Environment env = {} ) {
		notice( env );
		return open();
	}
	SupportTravel move( SupportRequest q ) const { return resolveSupport( entities, e, q, city, cast ); }
};
void stacked() {
	auto a = std::make_unique<Ground>();
	std::array<Collider, 5> stack{ a->sheet, a->sheet, a->sheet, a->sheet, a->raised };
	stack[1].id = id - 1;
	stack[1].mask = bodyGroup;
	stack[2].id = id - 2;
	stack[2].group = 0;
	stack[3].id = id - 3;
	stack[3].mask = 0;
	for ( unsigned i : { 1u, 2u, 3u } )
		stack[i].material = Material::Glass;
	for ( unsigned reverse = 0; reverse < 2; ++reverse ) {
		if ( reverse )
			std::reverse( stack.begin(), stack.end() );
		a->scenery.build( stack );
		const auto surface = tg::atFloor( a->scenery, a->at.rootCm );
		check( surface.receiver == id && surface.material == Material::Limestone, "Trigger paid a reaction" );
		const auto held = a->read( { .5f, .6f, 0 } );
		check( held.prior.foot[0].receiver == id && held.prior.foot[1].receiver == id,
			   "Touchdown and supported footprint selected different surfaces" );
		const auto sensor = a->scenery.sweepSphere( V3{ 25, 25, 3 }, V3{ 25, 25, -3 }, 0 );
		check( sensor.b == id - 3, "One-way geometry query changed" );
	}
	std::array<Collider, 1> absent{ a->sheet };
	absent[0].group = 0;
	a->scenery.build( absent );
	check( !a->read( { .5f, 1, 0 } ).active(), "An absent floor granted grip" );
	std::puts( "Stacked masks, raw geometric selection and reversed order passed" );
}
void localAuthority() {
	auto a = std::make_unique<Ground>();
	check( !a->read().active(), "Dry drive changed" );
	check( !a->read( { 0, 1, 0 } ).active(), "Dry shelter borrowed weather" );
	a->road.covered = false;
	a->locate( {} );
	check( !a->read( { 0, 1, 0 } ).active(), "Valid dry film borrowed weather" );
	const auto retained = a->read( { 1, 0, 0 } );
	closeTo( retained.grip.stick, bootLaw.hold * std::sqrt( bootLaw.wetRatio ), "Retained shoe missed" );
	check( !a->read().active(), "Retained wetness outlasted dry sole" );
	a->road.covered = true;
	a->locate( {} );
	a->rain();
	const auto sample = a->film.sample( { 25, 25, 0 } );
	check( sample.valid && sample.wetness > .99f, "Wet control is not wet" );
	const auto wet = a->read();
	const auto ratio = std::sqrt( bootLaw.wetRatio * sf::finish( Material::Limestone )->data.wetGripRatio );
	closeTo( wet.grip.stick, bootLaw.hold * ratio, "Under-cover film missed grip" );
	closeTo( wet.grip.slip, bootLaw.slide * ratio, "Under-cover film missed slide" );
	auto resting = SupportRequest{};
	resting.massKg = 59;
	resting.supportMask = 3;
	const auto still = a->move( resting );
	check( still.supported && simd_all( still.velocityCmps == V3{} ) && !still.supportWorkJ,
		   "Wet standstill created motion" );
	const auto guard = a->film.digest();
	a->read();
	check( guard == a->film.digest(), "Read-only contact transferred mass" );
	a->locate( { 2500, 0, 0 } );
	closeTo( a->read().grip.slip, wet.grip.slip, "Rebase changed pressure" );
	a->feet[0].onGround = a->feet[1].onGround = false;
	check( !a->read().active(), "Lost support continued to transmit" );
	a->feet[0].onGround = true;
	a->notice();
	check( !a->open( {}, true ).active(), "Cut carried load" );
	a->notice();
	a->at.rootCm.x += 1.f;
	check( !a->open().active(), "Drift accepted" );
	a->at.rootCm.x -= 1.f;
	a->notice();
	a->at.yaw = 1.f;
	check( !a->open().active(), "Old orientation accepted" );
	a->at.yaw = 0;
	check( a->read().active() && !a->open().active(), "A support receipt replayed" );
	const auto old = a->e;
	a->notice();
	check( a->entities.destroy( old ), "Owner retirement" );
	a->at.owner = a->e = a->entities.create();
	attachSupport( a->entities, a->e );
	check( a->e != old && !a->open().active(), "Owner generation leaked" );
	traction::Stamp stale{ old, a->at.rootCm, 0, { { { id, .8f }, {} } } };
	const auto event = a->e.send( GroundObservation{ GroundObservation::Phase::Record, stale } );
	check( !event.run( Context<tg::Placement>{ a->entities, a->at } ), "Wrong emitter accepted" );
	std::printf( "Ground receipt dry neutral, under-cover %.6f %.6f, rebase and retirement valid\n",
				 wet.grip.stick, wet.grip.slip );
}
void contamination() {
	auto a = std::make_unique<Ground>();
	const auto* style = sf::finish( Material::Limestone );
	const tg::Station here{ { 25, 25, 0 }, 1.f }, there{ { 41, 25, 0 }, 1.f };
	const auto floor = tg::atFloor( a->scenery, here.pointCm );
	check( floor.receiver == id && floor.material == Material::Limestone, "Wrong floor" );
	const auto site = sf::site( id, floor.material, floor.frame, here.pointCm, up );
	const auto reply =
		sf::apply( a->entities, a->dirt, a->ledger, { site, 0, 0, site.areaM2() * style->data.dustLimitKgM2 } );
	check( reply.retainedKg > 0, "Missing contamination" );
	const auto before = a->ledger.digest();
	auto read = [&]( std::span<const tg::Station> sites, float z, tg::Local climate ) {
		return tg::footprint( a->scenery, a->ledger, bootLaw, sites, z, 0,
							  [&]( uint64_t, V3 ) { return climate; } );
	};
	const auto dust = read( { &here, 1 }, 0, {} );
	closeTo( dust.ratio, std::sqrt( style->data.dryDustGripRatio ), "Dust missed its chart" );
	closeTo( read( { &there, 1 }, 0, {} ).ratio, 1., "Dust jumped a chart" );
	const std::array<tg::Station, 2> heelToe{ here, there };
	closeTo( read( heelToe, 0, {} ).ratio, ( dust.ratio + 1. ) * .5, "Two contacts doubled the weight" );
	closeTo( read( { &here, 1 }, 0, { 1, 1 } ).ratio, bootLaw.snowRatio, "Snow applied twice" );
	check( !read( { &here, 1 }, 40, { 1, 0 } ).receiver, "Support crossed a level" );
	tg::Station oak{ { 25, 25, 40 }, 1.f };
	const auto wood = read( { &oak, 1 }, 40, { 1, 0 } );
	check( wood.receiver == deck, "Missed bridge" );
	closeTo( wood.ratio, std::sqrt( bootLaw.wetRatio * sf::finish( Material::Wood )->data.wetGripRatio ),
			 "Wrong bridge response" );
	a->raised.material = Material::None;
	a->locate( {} );
	check( !read( { &oak, 1 }, 40, { 1, 0 } ).receiver, "Unknown deck granted grip" );
	check( before == a->ledger.digest(), "Support generated work" );
	a->raised.material = Material::Wood;
	a->locate( {} );
	auto worn = sf::apply( a->entities, a->dirt, a->ledger, { site, 0, 500 } );
	check( worn.changed && read( { &here, 1 }, 0, {} ).ratio < 1, "Abraded surface ignored" );
	std::printf( "Footprint dry dust %.7f, wet oak %.7f, signed receiver isolation\n", dust.ratio, wood.ratio );
}
SupportRequest passive( uint8_t mask ) {
	SupportRequest q;
	q.supportMask = mask;
	q.massKg = 59;
	q.velocityCmps = { 80, 60, 0 };
	q.slipCmps = q.velocityCmps;
	return q;
}
double stop( const Ground& a, uint8_t mask ) {
	auto q = passive( mask );
	double spent = 0;
	V2 reaction{};
	for ( unsigned j = 0; j < 256; ++j ) {
		const auto out = a.move( q );
		const auto d = simd_length( out.velocityCmps.xy );
		check( d < simd_length( q.velocityCmps.xy ) && simd_dot( out.velocityCmps.xy, q.velocityCmps.xy ) >= 0,
			   "Passive drive reversed or gained speed" );
		reaction += out.counterNs.xy;
		spent += out.supportWorkJ;
		if ( !d ) {
			closeTo( spent, .5 * q.massKg, "Support energy counted twice", .0004 );
			closeTo( simd_length( reaction + V2{ 47.2f, 35.4f } ), 0., "Missing reaction", .0004 );
			return simd_length( out.reachedCm );
		}
		q.fromCm = out.reachedCm;
		q.velocityCmps = out.velocityCmps;
		q.slipCmps = out.slipCmps;
		q.residueCm = out.residueCm;
	}
	throw std::runtime_error( "Never arrested slip" );
}
void supportTypes() {
	auto a = std::make_unique<Ground>();
	const double dry = stop( *a, 1 );
	const double palm = stop( *a, 4 ), roll = stop( *a, 32 );
	tg::Stamp source{ a->e, a->at.rootCm, 0, { { { id, .8f }, {} } } };
	changeGround( a->entities, a->at, { GroundObservation::Phase::Record, source } );
	check( a->open().active() && stop( *a, 1 ) > dry && stop( *a, 2 ) == dry,
		   "A tread changed another support" );
	a->feet[1].onGround = false;
	a->rain();
	const auto drive = a->read();
	const double wet = stop( *a, 1 );
	check( wet > dry && dry == stop( *a, 2 ) && palm == stop( *a, 4 ) && roll == stop( *a, 32 ),
		   "Wet tread credit on an unrelated limb" );
	auto q = passive( 1 );
	q.load = 12;
	const auto heavy = a->move( q );
	const auto g = gravityCmS2 * SimulationTick;
	closeTo( 100. - simd_length( heavy.velocityCmps ), drive.grip.slip * bootLaw.peakWeight * g,
			 "Unbounded stance load" );
	q = passive( 1 | 4 | 32 );
	const auto mixed = a->move( q );
	const auto blend =
		( drive.grip.slip + resources::Footing::Palm.data.slide + resources::Footing::Drape.data.slide ) / 3;
	closeTo( 100. - simd_length( mixed.velocityCmps ), blend * g, "Mixed normal budget" );
	q.velocityCmps = {};
	q.desiredDeltaCm = { 5, 0, 0 };
	closeTo( a->move( q ).velocityCmps.x, ( drive.grip.slip + resources::Footing::Palm.data.slide ) * g / 3,
			 "Back supplied positive work" );
	q.supportMask = 0;
	check( !a->move( q ).velocityCmps.x, "Air supplied power" );
	std::printf( "Zero-input 1 m/s arrest clean %.5f cm, wet %.5f, palm %.5f, drape %.5f\n", dry, wet, palm,
				 roll );
}
void commanded() {
	auto a = std::make_unique<Ground>();
	a->rain();
	auto d = a->read();
	const double dt = SimulationTick;
	const auto max = d.grip.slip * gravityCm * dt;
	const FVector before( 80, 60 ), target( 200, 0 );
	FVector acceleration( 240, 0, 0 );
	const auto mild = d.transmit( before, target, acceleration, false, 1, dt, HUGE_VAL );
	check( ( mild - ( before + FVector( 240, 0, 0 ) * dt ) ).SizeSquared() == 0 && !d.sliding,
		   "Sub-threshold acceleration changed" );
	acceleration = { 1500, 0, 0 };
	const auto hard = d.transmit( before, target, acceleration, true, 1, dt, HUGE_VAL );
	closeTo( ( hard - before ).Size2D(), max, "Snap bypassed traction" );
	check( d.sliding && d.used, "No breakaway state" );
	auto trial = d;
	double work = 0.;
	FVector v = before;
	for ( unsigned j = 0; j < 128 && v.Size2D() > 0; ++j ) {
		auto old = v;
		acceleration = { 4500, 900, 0 };
		v = trial.transmit( old, {}, acceleration, false, 1, dt, HUGE_VAL );
		check( v.Size2D() < old.Size2D() && ( v | old ) >= 0., "Released sole performed positive work" );
		work += .00005 * 59. * ( v.SizeSquared() - old.SizeSquared() );
	}
	closeTo( work, -29.5, "Unpriced passive work" );
	check( !trial.sliding && d.sliding, "Forecast mutated live support" );
	a->notice();
	check( a->open( d ).sliding, "Continuous slip cleared early" );
	a->feet[0].onGround = a->feet[1].onGround = false;
	a->notice();
	check( !a->open( d ).sliding, "Slip survived release" );
	std::printf( "Arrest work %.7f J, peak paid %.7f cm/s, drive %zu B, support %zu B\n", work, max,
				 sizeof( d ), sizeof( SupportMotion ) );
}
} // namespace
int main() {
	try {
		stacked();
		localAuthority();
		contamination();
		supportTypes();
		commanded();
		std::puts( "FootingSurface passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FootingSurface failure %s\n", e.what() );
		return 1;
	}
}
