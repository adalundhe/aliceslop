#include "Game/Lighting/Updates.hpp"
#include "Game/Lighting/Rays/RayPrograms.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
using namespace orra::lighting;
struct TestBatch {
	uint32_t count = 0;
};

int main() {
	std::array lamps{ V4{ 0, 100, 100, 1 }, V4{ 400, 0, 100, 1 }, V4{ 800, 0, 100, 1 } };
	Receiver receiver;
	const V3 centre{ 0, 0, 100 };
	const auto& a = receiver.bind( lamps, {}, centre );
	assert( a.ids[0] == 0 && a.ids[1] == 1 );
	for ( int i = 0; i < 2000; ++i )
		assert( &receiver.bind( lamps, {}, centre ) == &a );
	assert( receiver.changes == 1 );
	assert( receiver.bind( lamps, {}, V3{ 800, 0, 100 } ).ids[0] == 2 && receiver.changes == 2 );
	auto retained = receiver;
	receiver = Receiver{};
	std::swap( lamps[2], lamps[0] );
	assert( receiver.bind( lamps, {}, V3{ 800, 0, 100 } ).ids[0] == 0 );
	assert( retained.changes == 2 );
	Views lists;
	// Each projection targets the first parcel in its own twelve-element
	// worker slice. Leave a partial tail to exercise a non-full slice too.
	constexpr size_t count = ( viewCount - 1 ) * 12 + 5;
	static_assert( count <= City::capacity / 2 );
	std::array<RenderTiles, count + 1> tiles;
	std::array<TestBatch, count + 1> batches{};
	std::array<City::Parcel, count> parcels{};
	Skyline<TestBatch> sky;
	Mesh mesh;
	mesh.vertices.resize( 3 );
	mesh.vertices[0].p = { -.2f, -.2f, .5f, 0 };
	mesh.vertices[1].p = { .2f, -.2f, .5f, 0 };
	mesh.vertices[2].p = { 0, .2f, .5f, 0 };
	mesh.indices = { 0, 1, 2 };
	for ( size_t i = 0; i < count; ++i ) {
		auto& p = parcels[i];
		p.origin = { 100.f * float( i ), 0, 0 };
		p.low = { -.2f, -.2f, .5f };
		p.high = { .2f, .2f, .5f };
		p.slot = i + 1;
		batches[p.slot].count = 3;
		tiles[p.slot].build( mesh, p.origin );
	}
	Projections requests{};
	for ( unsigned i = 0; i < requests.size(); ++i ) {
		auto clip = matrix_identity_float4x4;
		clip.columns[3].x = -float( i ) * 1200.f;
		requests[i] = { clip, true };
	}
	auto update = [&]( Views& v, uint64_t revision = 1, bool all = false, jobs::StopToken stop = {} ) {
		return v.prepare( requests, revision, all, parcels, V3{}, batches, tiles, sky, stop );
	};
	auto verify = [&]( Views& v, uint64_t revision, bool all = false ) {
		for ( unsigned i = 0; i < requests.size(); ++i ) {
			unsigned seen = 0;
			v.submit( LightView( i ), revision, parcels, V3{}, batches, sky,
					  [&]( const TestBatch& batch, V3 shift, uint32_t start, uint32_t length ) {
						  assert( start == 0 && length == 3 );
						  const auto slot = unsigned( &batch - batches.data() );
						  if ( all )
							  assert( slot == parcels[seen].slot );
						  else
							  assert( slot == i * 12 + 1 );
						  assert( shift.x == float( slot - 1 ) * 100.f );
						  ++seen;
					  } );
			assert( seen == ( all ? count : 1 ) );
		}
	};
	for ( int i = 0; i < 2000; ++i ) {
		assert( update( lists ) );
		verify( lists, 1 );
	}
	assert( lists.uses( LightView::Primary ) == 2000 && lists.builds( LightView::Primary ) == 1 );
	assert( lists.batches == 1 && lists.chunks == viewCount * ( 1 + ( count + 11 ) / 12 ) );
	Views retainedViews = lists;
	// A failed worker or stopped group cannot leave half of the new frame committed.
	jobs::StopSource stop;
	stop.requestStop();
	assert( !update( lists, 2, true, stop.token() ) );
	verify( lists, 1 );
	batches[37].count = 6;
	bool caught = false;
	try {
		(void)update( lists, 2 );
	} catch ( const std::logic_error& ) {
		caught = true;
	}
	assert( caught && lists.batches == 1 );
	batches[37].count = 3;
	verify( lists, 1 );
	std::reverse( parcels.begin(), parcels.end() );
	assert( update( lists, 2, true ) );
	verify( lists, 2, true );
	assert( update( lists, 2, false ) );
	verify( lists, 2 );
	std::reverse( parcels.begin(), parcels.end() );
	verify( retainedViews, 1 );
	assert( retainedViews.builds( LightView::Window ) == 1 );
	requests[unsigned( LightView::Window )].active = false;
	requests[unsigned( LightView::Camera )].clip.columns[3].x = -99'900.f;
	assert( update( lists, 3 ) );
	unsigned draws = 0;
	auto check = [&]( LightView id, uint64_t generation ) {
		lists.submit( id, generation, parcels, V3{}, batches, sky,
					  [&]( const TestBatch&, V3, uint32_t, uint32_t ) { ++draws; } );
	};
	check( LightView::Camera, 3 );
	assert( !draws );
	try {
		check( LightView::Primary, 2 );
		assert( false );
	} catch ( const std::logic_error& ) {
	}
	try {
		check( LightView::Window, 3 );
		assert( false );
	} catch ( const std::logic_error& ) {
	}
	assert( lists.builds( LightView::Window ) == 3 && lists.builds( LightView::Camera ) == 4 );
	assert( update( lists, 3 ) && lists.batches == 4 );
	auto& camera = requests[unsigned( LightView::Camera )];
	camera.pixels = V2{ 3840, 2160 };
	camera.nearCm = 2.f;
	assert( update( lists, 3 ) && lists.batches == 5 );
	assert( update( lists, 3 ) && lists.batches == 5 );
	camera.eye.x = 100.f;
	assert( update( lists, 3 ) && lists.batches == 6 );
	assert( lists.builds( LightView::Primary ) == 4 );
	try {
		lists.submit( LightView::Camera, 3, parcels, V3{ 100, 0, 0 }, batches, sky,
					  []( const TestBatch&, V3, uint32_t, uint32_t ) {} );
		assert( false );
	} catch ( const std::logic_error& ) {
	}
	// An otherwise rejected submerged parcel reaches the clip prism
	// on a crest. Its paired dry fixture must not grow with the water.
	for ( float z : { -6.f, 7.f } ) {
		Views wet;
		Projections tide{};
		auto& camera = tide[unsigned( LightView::Camera )];
		camera = { matrix_identity_float4x4, true };
		std::array<City::Parcel, 2> banks{};
		for ( unsigned i = 0; i < 2; ++i ) {
			banks[i].slot = i;
			banks[i].low = { -.2f, -.2f, z };
			banks[i].high = { .2f, .2f, z };
			for ( auto& v : mesh.vertices ) {
				v.p.z = z;
				v.p.w = i ? 44.f : 48.f;
			}
			batches[i].count = 3;
			tiles[i].build( mesh, {} );
			auto checkRange = [&]( float envelope ) {
				bool traced = false;
				const V3 eye{ 0, 0, z + RayReceiverCm + 4.f };
				RayPrograms::compile( mesh ).visit(
					eye, RayPrograms::Deposit::Dry, 0, 3,
					[&]( uint32_t, uint32_t n, bool query ) {
						assert( n == 3 );
						traced = query;
					},
					envelope );
				return traced;
			};
			assert( !checkRange( 0.f ) && checkRange( 7.f ) == ( i == 0 ) );
		}
		auto countVisible = [&]( float bound ) {
			camera.waterCm = bound;
			assert( wet.prepare( tide, 10, false, banks, {}, batches, tiles, sky ) );
			unsigned n = 0;
			wet.submit( LightView::Camera, 10, banks, {}, batches, sky,
						[&]( const TestBatch& b, V3, uint32_t first, uint32_t indices ) {
							assert( &b == &batches[0] && !first && indices == 3 );
							++n;
						} );
			return n;
		};
		assert( countVisible( 0.f ) == 0 && countVisible( 2.f ) == 0 && countVisible( 7.f ) == 1 );
		assert( wet.builds( LightView::Camera ) == 3 );
		assert( countVisible( 6.f ) == 1 && wet.builds( LightView::Camera ) == 3 );
		for ( float bad : { -1.f, INFINITY, NAN } ) {
			try {
				(void)countVisible( bad );
				assert( false );
			} catch ( const std::invalid_argument& ) {
			}
		}
		assert( countVisible( 7.f ) == 1 && wet.builds( LightView::Camera ) == 3 );
		// A dry packet within a wet page stays out of the prism even
		// when both primitives cover exactly the same metre tiles.
		Mesh mixed;
		for ( unsigned i = 0; i < 128; ++i ) {
			for ( auto v : mesh.vertices ) {
				v.p.w = i < 64 ? 48.f : 44.f;
				mixed.indices.push_back( uint32_t( mixed.vertices.size() ) );
				mixed.vertices.push_back( v );
			}
		}
		const auto page = RenderTiles::compile( mixed, {} );
		const auto prism = Visibility( matrix_identity_float4x4 );
		const auto plan = page.plan( prism, {}, false, 384, 7.f );
		assert( plan.size == 1 && plan.draws[0].first == 0 && plan.draws[0].count == 192 );
		assert( !page.plan( prism, {}, false, 384 ).size );
	}
	printf( "Receiver and %zu independent parallel views. Held, reorder, copies, cancellation, stale, worker "
			"failure, inactive, empty and republish passed. %zu bytes\n",
			viewCount, sizeof( lists ) );
}
