#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/Coating.hpp"
#include <cstdio>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
constexpr uint64_t groundId = ( 1ull << 60 ) | 13, blockId = ( 4ull << 60 ) | 9;
void expect( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}

// A small flat bed with a roof over the right end. A tilted gravity
// vector exercises the onset of slip independently of local hydraulics.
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
struct Floor : District {
	bool tagged = true;
	bool street( uint64_t id ) const { return tagged && id == groundId; }
};
struct Run {
	Road road;
	Floor district;
	StreetFilm film;
	RigidWorld world;
	Coating coat;
	V3 origin{}, force;
	unsigned queries = 0, loaded = 0;
	std::optional<float> wet( V3 p ) {
		++queries;
		auto h = film.sample( p );
		if ( !h.valid )
			return std::nullopt;
		if ( h.wetness > 0 )
			++loaded;
		return h.wetness;
	}
	void location( V3 next ) {
		world.shift( origin - next );
		origin = next;
		district.shapes[0].positionCm = V3{ 50, 25, -1 } - origin;
		district.shelter.load( road, origin );
		film.setDomain( road, district.shelter, origin, 0, []( V2 p ) {
			street::Profile bed{};
			bed.heightCm = -.02f * p.x;
			bed.grade = { -.02f, 0 };
			return bed;
		} );
	}
	explicit Run( bool shelter = true, bool tagged = true, float demand = .45f )
		: road( shelter ), force{ demand * gravityMps2, 0, -gravityMps2 } {
		district.tagged = tagged;
		district.fixed = district.still = district.total = 1;
		auto& floor = district.shapes[0];
		floor.id = groundId;
		floor.shape.halfCm = { 150, 25, 1 };
		floor.material = Material::Glass;
		floor.friction = .5f;
		floor.restitution = 0;
		location( {} );
		weather::Exposure air{};
		air.relativeHumidity = 1;
		air.airC = 18.f;
		film.setWeather( air, earth );
		Body b;
		b.id = blockId;
		b.positionCm = { 25, 25, 2 };
		b.shape.halfCm = { 9, 6, 2 };
		b.material = Material::Glass;
		b.densityKgM3 = substance( b.material ).densityKgM3;
		b.friction = .5f;
		b.restitution = 0;
		world.add( b );
		for ( int i = 0; i < 180 && world.needsStep(); ++i )
			advance();
		expect( !world.needsStep() && world.find( blockId )->asleep, "Slope did not sleep" );
		expect( bool( coat.traction.tracked() ) == bool( demand ), "Incorrect traction eligibility" );
		queries = loaded = 0;
	}
	void advance() {
		world.stepActive(
			district.scene(), force, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& site ) {
				const float water = district.street( site.b ) ? wet( site.pointCm ).value_or( 0.f ) : 0.f;
				return surface::grip( coat.ledger, site, water, 0 );
			} );
		coat.rememberGrip( district, world, 0, 0, film.revision(), [&]( V3 p ) { return wet( p ); } );
	}
	unsigned wake( float rain = 0 ) {
		return coat.wakeGrip( world, rain, 0, film.revision(), [&]( V3 p ) { return wet( p ); } );
	}
};
void coveredRunoff() {
	auto r = std::make_unique<Run>();
	const auto resting = r->world.digest();
	for ( unsigned i = 0; i < 100; ++i )
		expect( !r->wake( 1 ), "Shelter leaked ambient weather" );
	expect( !r->queries && r->world.digest() == resting, "No-change hydraulic polling" );
	expect( r->film.deposit( { -25, 25, 0 }, .0025 ), "Unaccepted runoff" );
	expect( !r->wake() && r->queries && !r->loaded, "Adjacent cell woke a dry support" );
	const auto reads = r->queries;
	expect( !r->wake() && r->queries == reads, "Repeated revision sampled a sleeping contact" );
	r->location( { 100, 0, 0 } );
	expect( !r->wake() && !r->loaded, "Rebase borrowed another cell" );
	unsigned edge = 0;
	for ( unsigned i = 0; i < 12 * StreetFilm::intervals && !edge; ++i ) {
		const auto before = r->film.revision();
		const auto count = r->queries;
		r->film.step();
		edge = r->wake();
		if ( before == r->film.revision() )
			expect( count == r->queries, "Non-hydraulic step polled dormant contact" );
	}
	expect( edge == 1 && r->loaded && r->world.needsStep(), "Under-cover wetness failed to release traction" );
	const auto touched = r->loaded;
	// A changed corner requests a new solve. Other contacts can still
	// hold the block until the wetting front traverses the footprint.
	auto range = [&]() {
		V2 coverage{ 1, 0 };
		const auto& b = *r->world.find( blockId );
		for ( float x : { -9.f, 9.f } )
			for ( float y : { -6.f, 6.f } ) {
				const auto hit =
					r->film.sample( b.positionCm + simd_act( simd_quaternion( b.rotation ), V3{ x, y, -2 } ) );
				if ( !hit.valid )
					continue;
				coverage.x = std::min( coverage.x, hit.wetness );
				coverage.y = std::max( coverage.y, hit.wetness );
			}
		return coverage;
	};
	const auto first = range();
	float v = 0;
	auto low = std::numeric_limits<float>::max();
	unsigned samples = 0;
	for ( unsigned i = 0; i < 8 * StreetFilm::intervals; ++i ) {
		if ( i ) {
			r->film.step();
			r->wake();
		}
		const auto prior = r->world.find( blockId )->velocityMps.x;
		const auto coverage = range();
		if ( r->world.needsStep() )
			r->advance();
		v = r->world.find( blockId )->velocityMps.x;
		if ( i == 2 )
			std::printf( "film grip first coverage %.8g to %.8g, speed after 3 ticks %.9g m/s\n", first.x,
						 first.y, v );
		if ( coverage.x == 1.f ) {
			low = std::min( low, ( v - prior ) / SimulationTick );
			++samples;
			if ( samples == 3 )
				break;
		}
		if ( i % StreetFilm::intervals == 0 )
			std::printf( "film grip tick %u wet %.8g to %.8g v %.8g m/s\n", i, coverage.x, coverage.y, v );
	}
	const auto expected = ( .45f - .5f * surface::finish( Material::Glass )->data.wetGripRatio ) * gravityMps2;
	std::printf( "film grip saturated samples %u, minimum %.8g expected %.8g m/s2\n", samples, low, expected );
	expect( v > 0 && samples >= 3 && std::abs( low - expected ) < .01f,
			"Released support ignored physical film" );
	std::printf( "film grip covered records %u wet %u, downhill %.8g m/s, cache %zu B\n", r->queries, touched,
				 v, sizeof( surface::Grip ) );
}
void unchanged() {
	auto exposed = std::make_unique<Run>( false );
	expect( !exposed->wake( 1 ) && exposed->queries && !exposed->loaded,
			"Rain overrode an authoritative dry sample" );
	expect( exposed->film.deposit( { 25, 25, 0 }, .001 ) && exposed->wake() == 1,
			"Same street ignored direct deposition" );
	auto untagged = std::make_unique<Run>( false, false );
	expect( untagged->film.deposit( { 25, 25, 0 }, .001 ) && !untagged->wake() && !untagged->queries,
			"Wet street reached untagged floor" );
	expect( untagged->wake( 1 ) == 1 && !untagged->queries, "Non-street lost ambient weather" );
	auto flat = std::make_unique<Run>( true, true, 0 );
	expect( flat->film.deposit( { 25, 25, 0 }, .001 ) && !flat->wake() && !flat->queries,
			"No shear retained a hydraulic poll" );
	auto noData = std::make_unique<Run>( false );
	expect( noData->coat.wakeGrip( noData->world, 1, 0, noData->film.revision(),
								   []( V3 ) { return std::optional<float>{}; } ) == 1,
			"Missing chart suppressed atmospheric response" );
}
} // namespace
int main() {
	coveredRunoff();
	unchanged();
	std::printf( "Film grip passed\n" );
	return 0;
}
