#include "Engine/Core/Jobs.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Visibility/PageSource.hpp"
#include "Game/Lighting/Rays/RayPrograms.hpp"
#include <cassert>
#include <cstdio>
#include <climits>
#include <set>

namespace {
using namespace orra;
struct Packet {
	uint32_t count = 0;
	lighting::RayPrograms programs;
};
template <class Exception, class Run> void rejects( Run run ) {
	try {
		run();
	} catch ( const Exception& ) {
		return;
	}
	throw std::logic_error( "Invalid page accepted" );
}
void triangle( Mesh& m, float material, float x = 0 ) {
	const auto vertex = uint32_t( m.vertices.size() );
	for ( auto p : { V4{ x, 0, 0, material }, V4{ x + 2, 0, 0, material }, V4{ x, 1, 0, material } } )
		m.vertices.push_back( { p, { 0, 0, 1, .2f }, { 1, 0, 0, 0 }, {} } );
	m.indices.insert( m.indices.end(), { vertex, vertex + 1, vertex + 2 } );
}
void identity() {
	using namespace pages;
	auto here = Address::at( -1, 0, 50, 0, Address::Street );
	// Synthetic namespace + known vector, independent of the asset label.
	here.atlas = Uuid{ { 201, 23, 196, 134, 236, 77, 79, 204, 134, 5, 182, 36, 109, 221, 26, 126 } };
	const Uuid known{ { 37, 140, 150, 82, 212, 79, 143, 24, 187, 88, 166, 177, 180, 59, 18, 45 } };
	assert( here.uuid() == known );
	here.atlas.bytes[0] ^= 1;
	assert( here.uuid() != known );
	std::set<Uuid> names;
	for ( int x : { -1, 0 } )
		for ( int y : { -1, 0 } ) {
			for ( int level = 0; level < 4; ++level ) {
				City::Parcel p{ x, y, level, 0, {}, {}, {} };
				const auto k = Address::near( p );
				assert( k.low.x == 50 * x && k.low.y == 50 * y && k.atlas == City::source.uuid );
				assert( names.insert( k.uuid() ).second );
			}
			assert( names.insert( Address::distant( x, y, 5 ).uuid() ).second );
			assert( names.insert( Address::distant( x, y, 1 ).uuid() ).second );
		}
	assert( names.size() == 24 );
	for ( int x : { -200, 199 } )
		for ( int y : { -150, 149 } )
			assert( Address::at( x, y, 50, 3, Address::Street ).low.inside() );
	rejects<std::out_of_range>( [] { Address::at( 200, 0, 50, 0, Address::Street ); } );
	rejects<std::out_of_range>( [] { Address::at( INT_MIN, 0, 50, 0, Address::Street ); } );
	rejects<std::invalid_argument>( [] { Address::at( 0, 0, 50, -1, Address::Street ); } );
	rejects<std::invalid_argument>( [] { Address::at( 0, 0, 50, 0, Address::Street, {} ); } );
}
void binding() {
	pages::Streets<Packet> pages;
	City::Parcel p{ 0, 0, 0, 0, {}, {}, {} };
	int uploads = 0;
	auto upload = [&]( const Mesh& src ) {
		++uploads;
		return Packet{ uint32_t( src.indices.size() ), lighting::RayPrograms::compile( src ) };
	};
	Mesh m;
	triangle( m, 41 );
	triangle( m, 44 );
	auto original = m;
	assert( pages.bind( p, m, upload ) && uploads == 1 );
	auto copy = pages;
	const auto& page = copy.source( 0 );
	assert( !pages.bind( p, m, upload ) && uploads == 1 && &pages.source( 0 ) == &page );
	m.vertices[1].uv.y = 1.f;
	assert( pages.bind( p, m, upload ) && uploads == 2 && &pages.source( 0 ) != &page );
	assert( pages.source( 0 ).uuid == page.uuid && pages.source( 0 ).data.revision != page.data.revision );
	assert( !pages.tiles().at( 0 ).sharesStorageWith( copy.tiles().at( 0 ) ) );
	std::swap( m.indices[0], m.indices[1] );
	assert( pages.bind( p, m, upload ) && uploads == 3 );
	auto changed = pages;
	p.lod = 1;
	rejects<std::logic_error>( [&] { pages.bind( p, m, []( const Mesh& ) { return Packet{}; } ); } );
	assert( &pages.source( 0 ) == &changed.source( 0 ) );
	assert( pages.bind( p, m, upload ) && pages.source( 0 ).uuid != page.uuid );
	assert( pages.bind( p, {}, upload ) && pages[0].count == 0 && pages.tileBytes() == 0 && uploads == 4 );
	pages.release( 0 );
	rejects<std::logic_error>( [&] { pages.at( 0 ); } );
	assert( copy.at( 0 ).count == 6 && copy.source( 0 ).data.revision == pages::geometry( original, {} ) );
}
// Stream real street geometry. A nested call may get just its caller,
// even when the hardware could have supplied all three tasks.
void nestedPages() {
	auto& team = ::engine::core::allCoreTeam();
	size_t near = 0, far = 0, groups = 0, panels = 0, bad = 0;
	for ( V3 location : { V3{}, V3{ 10545, 2470, 0 }, V3{ -36800, -1600, 0 } } ) {
		auto city = std::make_unique<City>();
		unsigned nearSite = 0, farSite = 0;
		city->stream( location, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( m.indices.size() < 1500 || ( p.lod < 2 ? nearSite : farSite ) >= 3u )
				return;
			const auto serial = RenderTiles::compile( m, p.origin, []( size_t n, const auto& build ) {
				for ( size_t k = 0; k < n; ++k )
					build( k );
			} );
			const auto occluders =
				p.lod < 2 ? VisibilityPanels::compile( m, City::opaqueForCamera ) : VisibilityPanels{};
			if ( !serial.runCount() || ( p.lod < 2 && !occluders.size() ) )
				return;
			if ( p.lod < 2 ) {
				++nearSite;
				++near;
			} else {
				++farSite;
				++far;
			}
			groups += serial.runCount();
			panels += occluders.size();
			const auto id = pages::geometry( m, p.origin );
			auto compare = [&]() {
				pages::Streets<Packet> incoming;
				unsigned uploads = 0;
				const auto upload = [&]( const Mesh& s ) {
					++uploads;
					return Packet{ uint32_t( s.indices.size() ), {} };
				};
				if ( !incoming.bind( p, m, upload ) )
					throw std::logic_error( "Lost fresh street" );
				const auto& d = incoming.source( p.slot ).data;
				bool wrong = d.revision != id || d.tiles.runCount() != serial.runCount() ||
							 d.panels.size() != occluders.size();
				const auto anchor = StaticTile::at( p.origin.xy );
				for ( size_t n = 0; n < m.indices.size(); n += std::max<size_t>( 1, m.indices.size() / 7 ) ) {
					const auto v = StaticTile::at( m.vertices[m.indices[n]].p.xy );
					const StaticTile tile{ anchor.x + v.x, anchor.y + v.y };
					auto ranges = [&]( const RenderTiles& t ) {
						std::vector<std::pair<uint32_t, uint32_t>> x;
						t.each( tile,
								[&]( uint32_t begin, uint32_t count ) { x.emplace_back( begin, count ); } );
						return x;
					};
					if ( ranges( serial ) != ranges( d.tiles ) )
						wrong = true;
				}
				if ( incoming.bind( p, m, upload ) || uploads != 1 )
					wrong = true;
				bad += wrong;
			};
			compare();
			// A quick sibling could retire before the page dispatch. Hold
			// the other workers in the parent until the nested build finishes.
			const uint32_t width = team.resolveThreads( 0u );
			for ( unsigned free = 0; free < std::min( 2u, width ); ++free ) {
				const uint32_t request = width - free;
				team.runWithBarrier( request, [&]( uint32_t worker, uint32_t active, auto& parent ) {
					if ( worker + 1 == active ) {
						if ( active != request || team.idleWorkers() + active != team.maxThreads() )
							throw std::logic_error( "Incorrect nested page test occupancy" );
						compare();
					}
					uint32_t epoch = 0;
					(void)parent.wait( epoch );
				} );
			}
		} );
	}
	std::fprintf( stderr, "Street tasks workers=%u near=%zu far=%zu ranges=%zu panels=%zu incomplete=%zu\n",
				  team.maxThreads(), near, far, groups, panels, bad );
	if ( !near || !far || !groups || !panels || bad )
		throw std::logic_error( "Incomplete nested static submission" );
}
void runoff() {
	using R = lighting::RayPrograms;
	using D = R::Deposit;
	const V4 dry{};
	assert( R::deposit( dry, false ) == D::Dry );
	assert( R::deposit( dry, true ) == D::Paving );
	assert( R::deposit( { 0, 0, 0, 1 }, false ) == D::Weather );
	assert( R::deposit( { 0, 0, 1, 0 }, true ) == D::Weather );
	Mesh m;
	for ( float mat : { 41.f, 45.f, 41.f, 48.f, 43.f } )
		triangle( m, mat );
	for ( int k = 0; k < 3; ++k )
		m.vertices[k].uv.w = -3.f;
	const auto r = R::compile( m );
	const auto mask = [&]( D d, float z = 10.f ) {
		unsigned result = 0, next = 0;
		r.visit( V3{ 0, 0, z }, d, 0, 15, [&]( unsigned first, unsigned length, bool traced ) {
			assert( first == next );
			next += length;
			if ( traced )
				for ( unsigned i = first; i < next; i += 3 )
					result |= 1u << ( i / 3 );
		} );
		assert( next == 15 );
		return result;
	};
	assert( mask( D::Dry ) == 0b01010 );
	assert( mask( D::Paving ) == 0b01011 );
	assert( mask( D::Weather ) == 0b11111 );
	assert( mask( D::Paving, 4000.f ) == 0 );
}
size_t cover() {
	Mesh m;
	for ( int i = 0; i < 85; ++i )
		triangle( m, float( 40 + ( i % 10 ) ), float( i ) );
	m.vertices[9].p.w = 48;
	m.vertices[69].p.w = 43.1f;
	auto programs = lighting::RayPrograms::compile( m );
	const auto n = uint32_t( m.indices.size() );
	size_t checks = 0, full = 0, plain = 0;
	for ( uint32_t i = 0; i <= n; i += 3 )
		for ( uint32_t j = i; j <= n; j += 3 )
			for ( float distance : { 0.f, 3599.f, 3601.f, 3900.f } )
				for ( bool moisture : { false, true } ) {
					unsigned next = i, calls = 0;
					programs.visit( V3{ 0, 0, distance },
									lighting::RayPrograms::deposit( { 0, 0, float( moisture ), 0 }, false ), i,
									j - i, [&]( unsigned begin, unsigned count, bool query ) {
										assert( begin == next && count && count % 3 == 0 &&
												begin + count <= j );
										next += count;
										++calls;
										for ( auto k = begin; k < next; k += 3 ) {
											++checks;
											if ( distance > 3800.f )
												assert( !query );
											if ( query ) {
												++full;
												continue;
											}
											++plain;
											if ( distance >= 3600.f )
												continue;
											assert( !moisture );
											const float t = m.vertices[m.indices[k]].p.w;
											for ( auto e : { 0, 1, 2 } )
												assert( m.vertices[m.indices[k + e]].p.w == t );
											assert( t == 40 || t == 41 || t == 42 || t == 43 || t == 46 ||
													t == 47 || t == 49 );
										}
									} );
					assert( next == j && calls <= 25 );
				}
	rejects<std::out_of_range>(
		[&] { programs.visit( {}, lighting::RayPrograms::Deposit::Dry, 0, n + 3, []( auto... ) {} ); } );
	rejects<std::invalid_argument>( [&] { lighting::RayPrograms::compile( m, {}, {} ); } );
	assert( full && plain );
	return checks;
}
} // namespace
int main() {
	auto session = ::game::orra::runtime::projectRegistry( nullptr, "OrraMetal" );
	auto& registry = *session;
	const auto* teamConfig = ::engine::core::requireConfigOrThrow(
		::engine::core::AllCoreRuntimeConfig::loadDefaultConfig( registry ) );
	const auto* jobsConfig =
		::engine::core::requireConfigOrThrow( ::engine::jobs::JobsConfig::loadDefaultConfig( registry ) );
	::engine::core::allCoreTeam( teamConfig );
	::engine::jobs::globalScheduler( jobsConfig );
	nestedPages();
	runoff();
	identity();
	binding();
	auto count = cover();
	std::printf( "Canonical UUIDs, 4 rebased seams, LOD changes, stale geometry, failed delivery, snapshot "
				 "copies and %zu ordered ray decisions passed\n",
				 count );
}
