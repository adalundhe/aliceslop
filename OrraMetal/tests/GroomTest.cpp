#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Nell/FibreDetail.hpp"
#include "Game/Characters/Nell/HairMotion.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <stdexcept>

using namespace orra;

static Groom straight( float group ) {
	Groom g;
	for ( int i = 0; i < 4; ++i )
		g.knots.push_back(
			{ { float( i ), 0, 155, .005f }, { 1, 0, 0, i / 3.f }, { .035f, .013f, .005f, group } } );
	return g;
}

static void movingLock() {
	Groom g;
	for ( int i = 0; i <= 120; ++i )
		g.knots.push_back(
			{ { -18, 5, 157 - .25f * i, .005f }, { 0, 0, -1, i / 120.f }, { .05f, .02f, .01f, 1 } } );
	// Only the explicit attachments determine movement. A run of
	// immutable knots above and below the row can still use long chords.
	g.links.resize( g.knots.size() );
	for ( unsigned i = 10; i < 89; ++i )
		g.links[i] = 4 * ( i - 9 );
	g.buildIndices();
	const auto& indices = g.distant;
	uint32_t first = 0, skipped = 0;
	for ( size_t i = 0; i < indices.size(); i += 6 ) {
		assert( indices[i] == 2 * first );
		const uint32_t last = indices[i + 1] / 2;
		if ( last - first > 1 ) {
			for ( unsigned k = first; k <= last; ++k )
				assert( !g.links[k] );
			skipped += last - first - 1;
		}
		first = last;
	}
	assert( first == 120 && skipped > 0 );
	g.links.pop_back();
	bool missing = false;
	try {
		g.buildIndices();
	} catch ( const std::exception& ) {
		missing = true;
	}
	assert( missing );
}

static void density() {
	constexpr uint32_t outer[] = { 2, 2, 2, 2, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4 };
	constexpr uint32_t inner[] = { 3, 7, 6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4 };
	for ( uint32_t i = 0; i < 16; ++i ) {
		for ( uint32_t rank : { i << 28, ( i << 28 ) | 0x0fffffffu } ) {
			assert( Groom::densityGroup( rank, false ) == outer[i] );
			assert( Groom::densityGroup( rank, true ) == inner[i] );
		}
	}
	// Interleave source strands and shorten the last one. All draw counts
	// must end on whole curves and every original triangle must occur once.
	Groom g;
	for ( int group : { 5, 2, 7, 1, 4, 6, 3, 7, 0, 4 } ) {
		auto line = straight( group );
		g.knots.insert( g.knots.end(), line.knots.begin(), line.knots.end() );
	}
	g.knots.erase( g.knots.end() - 2 );
	g.buildIndices();
	constexpr std::array<uint32_t, 4> counts = { 174, 144, 126, 108 };
	for ( unsigned stage = 0; stage < counts.size(); ++stage ) {
		uint32_t next = 0;
		g.layout.visit( stage, false, [&]( RibbonMotion mode, uint32_t first, uint32_t count ) {
			assert( mode == RibbonRear && first == next );
			next += count;
		} );
		assert( next == counts[stage] );
	}
	std::vector<uint32_t> full, wide;
	for ( uint32_t source : { 1, 3, 6, 8, 2, 7, 5, 0, 4, 9 } ) {
		const auto a = 8 * source;
		for ( uint32_t k = a; k < a + ( source == 9 ? 4 : 6 ); k += 2 )
			full.insert( full.end(), { k, k + 2, k + 1, k + 1, k + 2, k + 3 } );
		if ( source == 1 || source == 3 || source == 6 || source == 8 )
			wide.insert( wide.end(), { a, a + 6, a + 1, a + 1, a + 6, a + 7 } );
	}
	assert( g.indices == full && g.distant == wide );
	g.knots[1].d.w = 4;
	try {
		g.buildIndices();
		assert( false );
	} catch ( const std::runtime_error& e ) {
		assert( std::string( e.what() ).find( "mixed ribbon groups" ) != std::string::npos );
	}
}

static void packedKnots() {
	auto g = straight( 1 );
	g.knots[1].t.w = .08f;
	g.knots[2].t.w = std::nextafter( .08f, 1.f );
	g.knots[2].d.x = std::nextafter( g.knots[1].d.x, 1.f );
	g.knots[3].d = g.knots[2].d;
	g.knots[3].d.w = 3.f;
	std::array<FibreKnot, 4> packed;
	const auto dyes = g.pack( packed );
	assert( dyes.size() == 3 );
	constexpr V4 guides[6] = { { 1, 0, 0, 1 }, { -1, 0, 0 }, { 4, 0, 0 },
							   { -4, 0, 0 },   { 7, 0, 0 },	 { -7, 0, 0, 129 } };
	for ( size_t i = 0; i < packed.size(); ++i ) {
		const auto& k = g.knots[i];
		const auto& p = packed[i];
		const V4 dye = dyes.at( fibreDye( p.dyeAndRoot ) );
		assert( !std::memcmp( &k.d, &dye, sizeof( V4 ) ) );
		assert( !std::memcmp( &k.p, &p.p, sizeof( V4 ) ) );
		assert( !std::memcmp( &k.t, p.tangent, 3 * sizeof( float ) ) );
		assert( !fibreVariant( p.dyeAndRoot ) && fibrePinned( p.dyeAndRoot ) == ( i < 2 ) );
		for ( V3 at : { V3{ -15, 0, 113 }, V3{ 2, 0, 110 }, V3{ -11, 0, 156 } } ) {
			V3 a = k.t.xyz, b = a;
			const V3 before = hairPoint( guides, at, k.t.w, a );
			const V3 after = hairPoint( guides, at, fibrePinned( p.dyeAndRoot ) ? 0.f : 1.f, b );
			assert( simd_distance( before, after ) == 0.f && simd_distance( a, b ) == 0.f );
		}
	}
	try {
		g.pack( std::span( packed ).first( 3 ) );
		assert( false );
	} catch ( const std::runtime_error& e ) {
		assert( std::string( e.what() ).find( "invalid GPU knot count" ) != std::string::npos );
	}
}

static void coordinatePacking() {
	Groom g;
	// Include both unassigned and a true randomly sampled zero.
	for ( unsigned code = 0; code <= 65536; ++code ) {
		g.paths.push_back( { 0, 0, code } );
		g.knots.push_back( { { 0, 0, 155.f, .003f }, { 0, 1, 0, 0 }, { .045f, .013f, .006f, 7.f } } );
	}
	std::vector<FibreKnot> buffer( g.knots.size() );
	const auto dyes = g.pack( buffer );
	assert( dyes.size() == g.paths.size() );
	for ( unsigned j = 0; j < buffer.size(); ++j ) {
		const auto entry = dyes.at( fibreDye( buffer[j].dyeAndRoot ) );
		assert( simd_all( entry.xyz == g.knots[j].d.xyz ) && unsigned( entry.w ) == 7u );
		assert( ( entry.w - 7.f ) * 131072.f == float( j ) );
	}
	auto rejects = [&] {
		try {
			g.pack( buffer );
			assert( false );
		} catch ( const std::runtime_error& ) {
		}
	};
	g.paths.back().randomCode++;
	rejects();
	g.paths.back().randomCode--;
	g.ngCurves = 65536 + 1928;
	g.pack( buffer );
	g.paths[1].randomCode = 0;
	rejects();
	g.paths[1].randomCode = 1;
	g.flyaways = 1;
	rejects();
}

static void manyPigments() {
	Groom g;
	constexpr size_t count = 65537;
	g.knots.resize( count );
	for ( size_t i = 0; i < count; ++i ) {
		g.knots[i].d = { .125f, .25f + float( i / 2 ) * 1.e-6f, i % 2 ? .125f : .25f, 3.f };
	}
	// Consecutive knots may vary in just green or just blue.
	g.knots[1].d.y = g.knots[0].d.y;
	g.knots[1].d.z = .375f;
	g.knots[2].d.z = g.knots[1].d.z;
	std::vector<FibreKnot> buffer( count );
	const auto dyes = g.pack( buffer );
	assert( dyes.size() == count );
	for ( size_t i = 0; i < count; ++i ) {
		assert( fibreDye( buffer[i].dyeAndRoot ) == i );
		assert( !std::memcmp( &g.knots[i].d, &dyes[i], sizeof( V4 ) ) );
	}
}

static void crown() {
	auto g = straight( 0 );
	auto sum = [&]() {
		const auto cells = g.crownDensity();
		assert( cells.size() == CrownSide * CrownSide * CrownSide );
		double total = 0.;
		for ( float x : cells ) {
			assert( x >= 0.f && std::isfinite( x ) );
			total += x;
		}
		const double pitch = double( CrownCm ) / CrownSide;
		return total * pitch * pitch * pitch;
	};
	// A three centimetre fibre, .01 cm diameter. Integrate a second
	// one across a root boundary without connecting their endpoints.
	assert( std::abs( sum() - .03 ) < 1.e-6 );
	auto other = straight( 2 );
	for ( auto& k : other.knots ) {
		k.p.y += 5.5f;
		k.p.w *= 2.f;
	}
	g.knots.insert( g.knots.end(), other.knots.begin(), other.knots.end() );
	assert( std::abs( sum() - .09 ) < 1.e-6 );
	for ( auto& k : g.knots ) {
		k.p.x -= 10.f;
		k.p.z = 146.f;
	}
	g.links.assign( g.knots.size(), 4u );
	assert( sum() == 0. ); // mobile rear locks cannot leave a frozen shadow
	for ( auto& k : g.knots )
		k.p.x += 14.f;
	g.links.assign( g.knots.size(), 0u );
	assert( std::abs( sum() - .09 ) < 1.e-6 ); // front curls stay fixed
	for ( auto& k : g.knots )
		k.p.x += 40.f;
	assert( sum() == 0. );
}

static void temple() {
	Groom g;
	for ( unsigned j = 0; j < 24; ++j )
		g.knots.push_back(
			{ { 5.6f, -6.1f, 160.f - .8f * j, .005f }, { 0, 0, -1, j / 23.f }, { .04f, .01f, .01f, 1.f } } );
	g.buildIndices();
	assert( g.temples.size() == 1 && g.temples[0].bank == 2 && g.distant.size() == g.indices.size() );
	const auto fixed = g.crownDensity();
	for ( auto c : fixed )
		assert( c == 0.f );
	std::array<FibreKnot, 24> packed;
	const auto dyes = g.pack( packed );
	assert( dyes.size() == 1 );
	for ( unsigned j = 0; j < packed.size(); ++j ) {
		const auto word = packed[j].dyeAndRoot;
		assert( fibreDye( word ) == 0 && templeBank( word ) == 2 );
		assert( ( templeArcCm( word ) == 0.f ) == ( j == 0 ) );
		assert( !fibreVariant( word ) && fibrePinned( word ) == ( j == 0 ) );
	}
	assert( fibreDye( 0xffffffffu ) == 131071u && templeBank( 0xffffffffu ) == 7u );
	assert( std::abs( templeArcCm( packed.back().dyeAndRoot ) - 18.4f ) < .008f );
}

static void forelock() {
	for ( float sign : { -1.f, 1.f } ) {
		Groom g;
		for ( unsigned j = 0; j < 24; ++j ) {
			float u = j / 23.f;
			const V3 p{ 6.33f, sign * ( 3.35f + std::min( 3.1f, 12.f * u ) ), 160.4f - .8f * j };
			g.knots.push_back(
				{ simd_make_float4( p, .006f ), { 0, 0, -1, u }, { .05f + .001f * j, .03f, .02f, 1.f } } );
		}
		g.buildIndices();
		assert( g.temples.size() == 1 && g.distant == g.indices );
		std::array<FibreKnot, 24> packed;
		const auto dyes = g.pack( packed );
		for ( unsigned j = 0; j < packed.size(); ++j ) {
			auto w = packed[j].dyeAndRoot;
			const unsigned bank = templeBank( w );
			assert( bank >= 1 && bank <= 6 && fibreVariant( w ) && fibrePinned( w ) == ( j == 0 ) );
			assert( ( w & 1u ) == unsigned( j != 0 ) && fibreDye( w ) == j &&
					simd_all( dyes.at( j ) == g.knots[j].d ) );
			assert( templeGuide( bank, g.knots[j].p.xyz, true ) == 11 + bank );
			assert( !fibreVariant( w ^ 1u ) && fibrePinned( w ^ 1u ) == ( j == 0 ) );
		}
		auto reject = [&]() {
			try {
				g.pack( packed );
				assert( false );
			} catch ( const std::runtime_error& ) {
			}
		};
		auto correct = g.knots[1].p;
		g.knots[1].p = g.knots[0].p;
		reject();
		g.knots[1].p.x = NAN;
		reject();
		g.knots[1].p = correct;
		g.knots[1].p.z += 40.f;
		reject();
		g.knots[1].p = correct;
		g.temples[0].end += 1;
		reject();
	}
}
static void backed() {
	forelock();
	for ( unsigned bank : { 7u, 8u, 9u } ) {
		Groom g;
		for ( int i = 0; i < 32; ++i ) {
			const float u = i / 31.f;
			const V3 p = bank == 7	 ? V3{ 6.f - 18.f * u, -7.f, 161.f - 8.f * u }
						 : bank == 8 ? V3{ -.3f - 6.f * u, -9.f, 159.f - 4.f * u }
									 : V3{ 4.f + 2.f * u, -6.2f, 158.8f - 17.5f * u };
			g.knots.push_back( { simd_make_float4( p, .005f ), { 0, 0, -1, u }, { .04f, .01f, .01f, 1.f } } );
		}
		g.buildIndices();
		assert( g.temples.size() == 1 && g.temples[0].bank == bank );
		assert( g.indices == g.distant );
		std::array<FibreKnot, 32> packed;
		const auto colours = g.pack( packed );
		assert( colours.size() == 1 );
		for ( unsigned j = 0; j < packed.size(); ++j ) {
			const auto word = packed[j].dyeAndRoot;
			assert( templeBank( word ) == bank && fibreDye( word ) == 0 && !fibreVariant( word ) );
			if ( bank == 8 )
				assert( fibrePinned( word ) == pinnedHairRoot( g.knots[j].t.w ) );
			if ( bank == 9 )
				assert( fibrePinned( word ) == ( j == 0 ) );
			assert( ( templeArcCm( word ) == 0.f ) == ( j == 0 ) );
			if ( bank == 7 ) {
				const bool tie = !j || j + 1 == packed.size();
				assert( !fibreVariant( word ) && fibrePinned( word ) == tie );
				assert( ( templeArcCm( word ) >= ArchExtent ) == ( j + 1 == packed.size() ) );
			}
		}
	}
}

// Interleave real motion classes inside every density, including the
// independent distant chord list. No change in contact may change which
// triangles are sent, how often, or which pose is applied to each.
static void motionBands() {
	Groom g;
	for ( unsigned group : { 5u, 3u, 7u, 0u, 4u, 6u, 2u, 1u } ) {
		for ( unsigned bank : { 2u, 0u, 8u, 2u, 8u, 0u } ) {
			for ( unsigned j = 0; j < 24; ++j ) {
				const V3 p = bank == 2	 ? V3{ 5.6f, -6.1f, 160.f - .8f * j }
							 : bank == 8 ? V3{ -.3f - .2f * j, -9.f, 159.f - .15f * j }
										 : V3{ -14.f, 0, 157.f - .25f * j };
				g.knots.push_back( { simd_make_float4( p, .005f ),
									 { 0, 0, -1, j / 23.f },
									 { .04f, .01f, .01f, float( group ) } } );
			}
		}
	}
	g.buildIndices();
	std::vector<FibreKnot> packed( g.knots.size() );
	g.pack( packed );
	for ( unsigned stage = 0; stage <= RibbonLayout::wideStage; ++stage ) {
		const auto& indices = stage == RibbonLayout::wideStage ? g.distant : g.indices;
		for ( bool loaded : { true, false } ) {
			std::vector<unsigned> seen( g.knots.size() );
			uint32_t next = 0;
			g.layout.visit( stage, loaded, [&]( RibbonMotion mode, uint32_t first, uint32_t count ) {
				assert( first == next && count && count % 6 == 0 && first + count <= indices.size() );
				for ( uint32_t i = first; i < first + count; i += 6 ) {
					const uint32_t a = indices[i] / 2, b = indices[i + 1] / 2;
					assert( a < b && a / 24 == b / 24 && b < g.knots.size() );
					const auto bank = templeBank( packed[a].dyeAndRoot );
					assert( bank == templeBank( packed[b].dyeAndRoot ) );
					assert( mode == ( !bank || ( bank == 8 && !loaded ) ? RibbonRear
									  : bank == 8						? RibbonSupport
																		: RibbonFree ) );
					if ( bank || stage != RibbonLayout::wideStage )
						assert( b == a + 1 );
					for ( auto j = a; j < b; ++j )
						++seen[j];
				}
				next += count;
			} );
			for ( unsigned j = 0; j < seen.size(); ++j )
				assert( seen[j] ==
						unsigned( j % 24 != 23 && ( g.knots[j].d.w < 4 || g.knots[j].d.w >= 4 + stage ) ) );
			if ( !stage || stage == RibbonLayout::wideStage )
				assert( next == indices.size() );
		}
	}
	try {
		g.layout.visit( 5, false, []( RibbonMotion, uint32_t, uint32_t ) { assert( false ); } );
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
}

static void roundedHair() {
	using P = FibreDetail::Point;
	const V4 pigment{ .033f, .019f, .009f, 1.f };
	P points[4] = { { { 0, -2, 153 }, .0035f, 0 }, { { 0, -2, 152 }, .003f, 8 },
					{ { 0, -2, 151 }, .002f, 12 }, { { 0, -2, 150 }, .0003f, 16 } };
	// Straight shafts must survive without camera-dependent re-sampling.
	Groom straightHair;
	const auto same = FibreDetail::append( straightHair, points, pigment, .004f );
	assert( same.count == 4 && same.first == 0 );
	points[2].p.x = .32f;
	Groom bent;
	const auto fit = FibreDetail::append( bent, points, pigment, .004f );
	assert( fit.count > same.count && bent.links.size() == fit.count );
	unsigned original = 0, quarter = 0;
	for ( unsigned j = 0; j < fit.count; ++j ) {
		const auto& cut = bent.knots[j];
		assert( simd_all( cut.d == pigment ) && std::abs( simd_length( cut.t.xyz ) - 1.f ) < 1.e-5f );
		if ( bent.links[j] & 3 ) {
			++quarter;
			assert( bent.links[j] > 4 && bent.links[j] < 16 );
		} else {
			assert( original < 4 && simd_all( cut.p.xyz == points[original].p ) );
			assert( points[original].link == bent.links[j] && points[original].radius == cut.p.w );
			++original;
		}
	}
	assert( original == 4 && original + quarter == fit.count );
	// A lost intermediate station must not become a different strand.
	points[2].link = 20;
	try {
		Groom bad;
		FibreDetail::append( bad, points, pigment, .004f );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	points[2].link = 12;
	points[2].p = points[1].p;
	try {
		Groom bad;
		FibreDetail::append( bad, points, pigment, .004f );
		assert( false );
	} catch ( const std::runtime_error& ) {
	}
}

int main() {
	roundedHair();
	motionBands();
	backed();
	temple();
	crown();
	manyPigments();
	coordinatePacking();
	packedKnots();
	density();
	Groom all;
	std::vector<uint32_t> expected;
	for ( uint32_t group = 0; group <= 4; ++group ) {
		auto g = straight( group );
		all.knots.insert( all.knots.end(), g.knots.begin(), g.knots.end() );
		if ( group == 4 )
			continue;
		const auto a = 8 * group;
		expected.insert( expected.end(), { a, a + 6, a + 1, a + 1, a + 6, a + 7 } );
		// Check both interior knots of an inflection in every retained group.
		g.knots[1].p.y = .019f;
		g.knots[2].p.y = -.019f;
		g.buildIndices();
		assert( g.distant.size() == 6 );
		g.knots[2].p.y = -.021f;
		g.buildIndices();
		assert( g.distant.size() == 18 );
	}
	all.buildIndices();
	assert( all.distant == expected );
	auto expectKnot = []( auto change ) {
		auto g = straight( 0 );
		change( g.knots[1] );
		g.buildIndices();
		assert( g.distant[1] == 2 );
	};
	expectKnot( []( Knot& k ) { k.d.x += .00001f; } );
	expectKnot( []( Knot& k ) { k.p.w *= .5f; } );
	expectKnot( []( Knot& k ) { k.t.xyz = V3{ 0, 1, 0 }; } );
	expectKnot( []( Knot& k ) { k.p.x = 2.1f; } );
	movingLock();
	// Losing either endpoint must never join two unrelated strands.
	for ( int j : { 3, 4 } ) {
		auto broken = all;
		broken.knots.erase( broken.knots.begin() + j );
		try {
			broken.buildIndices();
			assert( false );
		} catch ( const std::runtime_error& e ) {
			assert( std::string( e.what() ).find( "missing ribbon endpoint" ) != std::string::npos );
		}
	}
}
