// Independently read the NG03 carriers without loading the cast, generating
// millions of follower knots or starting a renderer. Run from the repo root.
#include "Game/Characters/Garments/Drape.hpp"
#include "OrraNightStage.h"
#include "OrraNightTurn.h"
#include <cstdio>
#include <zlib.h>

using namespace orra;

namespace {
void require( bool ok, const char* detail ) {
	if ( !ok )
		throw std::runtime_error( detail );
}

// Compare the live collision transform with the source frame of each ND01
// ellipsoid. The game exports register the arm pivots through the sleeve
// cloth. The independent stage exports retain the original armature axes.
void registration( const StrandStudy& g ) {
	struct Anchor {
		float x, y, z;
		V3 cm() const { return V3{ x, y, z } * 100.f; }
	} bind[5];
	struct Volume {
		uint32_t slot;
		Anchor offset, radii;
	} raw[15];
	static_assert( sizeof( Volume ) == 28 );
	std::ifstream d( "AliceSlop/Content/Orra/nell_drape.orra", std::ios::binary );
	d.seekg( 56 );
	d.read( reinterpret_cast<char*>( bind ), sizeof bind );
	d.read( reinterpret_cast<char*>( raw ), sizeof raw );
	require( bool( d ) && std::size( raw ) == g.contacts.size(), "Invalid ND01 contact sample" );
	constexpr uint32_t bone[] = { 2, 15, 3, 6, 1 };
	for ( unsigned i = 0; i < std::size( raw ); ++i ) {
		const uint32_t b = raw[i].slot;
		const auto& c = g.contacts[i];
		require( b < std::size( bone ) && c.bone == bone[b], "Wrong collision joint" );
		const auto authored = V3{ 0, 0, 151.8f } + bind[b].cm() + raw[i].offset.cm();
		require( simd_distance( c.centre, authored ) < .00005f && simd_all( c.radii == raw[i].radii.cm() ),
				 "Registration changed the author's contact fit" );
		if ( b != 2 && b != 3 )
			require( simd_all( c.bindOffsetCm == V3{} ) && simd_all( c.bindRotation == V4{ 0, 0, 0, 1 } ),
					 "Unrelated volume reoriented" );
	}
	auto source = [&]<size_t N>( const OrraNightStage::FStage( &stage )[N],
								 const OrraNightIdle::FFrame( &skin )[N] ) {
		float deviation = 0, axes = 0, original[2]{};
		auto point = []( FVector p ) { return V3{ float( p.X ), float( p.Y ), float( p.Z ) }; };
		for ( unsigned i = 0; i < N; ++i ) {
			const auto& s = stage[i];
			const FVector centre[] = { s.Skull, s.Collar, s.Left, s.Right, s.Chest };
			const FQuat turn[] = { s.Head, s.Neck, s.SleeveL, s.SleeveR, s.Ribs };
			for ( unsigned j = 0; j < std::size( raw ); ++j ) {
				const auto b = raw[j].slot;
				const auto& c = g.contacts[j];
				const bool arm = b == 2 || b == 3;
				const auto& a = skin[i].Side[b == 3];
				const V3 origin = arm ? point( a.Shoulder ) : point( centre[b] );
				const V3 pivot =
					arm ? V3{ -1, b == 2 ? -15.75f : 15.75f, 135.6f } : V3{ 0, 0, 151.8f } + bind[b].cm();
				const auto q = ( arm ? a.Upper : turn[b] ).GetNormalized();
				auto m = simd_matrix4x4(
					simd_quaternion( V4{ float( q.X ), float( q.Y ), float( q.Z ), float( q.W ) } ) );
				m.columns[3].xyz = origin - simd_mul( m, simd_make_float4( pivot, 0.f ) ).xyz;
				auto actual = c.pose( m );
				const auto offset = raw[j].offset.cm();
				const auto target =
					point( centre[b] + turn[b].RotateVector( { offset.x, offset.y, offset.z } ) );
				deviation = std::max( deviation, simd_distance( target, actual.columns[3].xyz ) );
				if ( arm )
					original[b - 2] = std::max(
						original[b - 2],
						simd_distance( target, simd_mul( m, simd_make_float4( c.centre, 1.f ) ).xyz ) );
				for ( int k = 0; k < 3; ++k ) {
					const auto basis =
						turn[b].RotateVector( { double( k == 0 ), double( k == 1 ), double( k == 2 ) } );
					axes = std::max( axes, simd_distance( point( basis ), actual.columns[k].xyz ) );
				}
			}
		}
		std::printf( "ND01 %zu poses, uncorrected arm errors %.5f %.5f cm, registered %.8f cm, axis %.8f\n", N,
					 original[0], original[1], deviation, axes );
		require( original[0] > 4.f && original[1] > 9.f, "Missing shoulder offset control" );
		require( deviation < .0001f && axes < .000002f, "Contact frame diverged from armature" );
	};
	source( OrraNightStage::Listening, OrraNightIdle::Frames );
	source( OrraNightStage::Turn, OrraNightTurn::Frames );

	for ( int fault = 0; fault < 2; ++fault ) {
		auto invalid = g;
		if ( fault )
			invalid.contacts.front().bindRotation = {};
		else
			invalid.contacts.front().bindOffsetCm.x = NAN;
		try {
			invalid.validate();
		} catch ( const std::invalid_argument& ) {
			continue;
		}
		throw std::runtime_error( "Invalid contact registration accepted" );
	}
}

class GroomSource {
public:
	GroomSource() {
		require( bool( file.seekg( 4 ) ) && inflateInit( &stream ) == Z_OK, "Could not open NG03" );
	}
	~GroomSource() { inflateEnd( &stream ); }
	void read( void* dest, unsigned n ) {
		stream.next_out = static_cast<Bytef*>( dest );
		stream.avail_out = n;
		while ( stream.avail_out ) {
			if ( !stream.avail_in ) {
				file.read( reinterpret_cast<char*>( input ), sizeof input );
				require( file.gcount() > 0, "Short NG03 read" );
				stream.next_in = input;
				stream.avail_in = unsigned( file.gcount() );
			}
			require( inflate( &stream, Z_NO_FLUSH ) == Z_OK, "Unexpected NG03 stream end" );
		}
	}
	void skip( unsigned n ) {
		Bytef scratch[32768];
		while ( n ) {
			const unsigned part = std::min( unsigned( sizeof scratch ), n );
			read( scratch, part );
			n -= part;
		}
	}

private:
	std::ifstream file{ "AliceSlop/Content/Orra/nell_groom.orra", std::ios::binary };
	z_stream stream{};
	Bytef input[32768];
};

void verify( const Drape& drape, int layer, const std::vector<V3>& raw ) {
	auto fitted = raw;
	std::vector<uint32_t> keys;
	drape.apply( layer, fitted, &keys );
	require( keys.size() == raw.size(), "Guide keys omitted" );
	if ( layer == 2 ) {
		const auto study = drape.study();
		for ( unsigned i = 0; i < 762; ++i ) {
			const auto& c = study->curves.at( 341 + i );
			require( c.wetFamily == 1 + i % 127 && c.wetSlot == i / 127 && c.wetCount == 6,
					 "Wrong wet family" );
			const auto original = study->curves.at( 341 + i % 127 ).first;
			// The six authored splines have independently jittered roots.
			// A swapped family must not remap across the head.
			require( simd_distance( study->samples[c.first].calm, study->samples[original].calm ) < .25f,
					 "Detached wet family root" );
			for ( unsigned j = 0; j < 28; ++j )
				require( keys[28 * i + j] == ( j < c.pin ? 0 : guideKey( c.first + j ) ),
						 "Free carrier linked to wrong guide" );
		}
		for ( unsigned i = 21336; i < keys.size(); ++i )
			require( !keys[i], "Feathered roots entered the guide solve" );
	}
	unsigned moving = 0;
	for ( size_t i = 0; i < raw.size(); ++i ) {
		const float shift = simd_distance( fitted[i], raw[i] );
		require( shift < 26.f, "Nonfinite or excessive displacement" );
		if ( layer == 2 && ( i >= 21336 || i % 28 < 2 ) )
			require( shift == 0, "Shifted a loose root or a feathered strand" );
		moving += shift > .001f;
	}
	constexpr unsigned expected[] = { 101368, 26017, 15542 };
	require( moving == expected[layer] && simd_all( fitted[0] == raw[0] ),
			 "Incorrect attachment count or pin" );
	// Independent centred tangent and Rodrigues calculation from ND01.
	// Check both hidden NG03 carriers and visible split NL01 corners.
	const auto check = [&]( int i, V3 point ) {
		require( simd_distance( fitted[i], point ) < .0002f, "Wrong settled carrier position" );
	};
	if ( layer == 0 ) {
		check( 57703, V3{ -10.408894f, -7.401049f, 103.57343f } );
		check( 85053, V3{ -16.538269f, 12.623574f, 98.65023f } );  // 3.84 cm from translation alone
		check( 146882, V3{ -18.001104f, -.027021f, 147.82413f } ); // fitted tie tension
		check( 179937, V3{ -9.896626f, 16.50309f, 114.11057f } );
	} else if ( layer == 1 ) {
		check( 227773, V3{ -3.799499f, -8.383339f, 153.11082f } );
		check( 281525, V3{ -14.08548f, 5.34703f, 135.79395f } );
	} else {
		check( 5375, V3{ -10.821385f, -9.489791f, 133.1078f } );
		check( 21335, V3{ -2.791545f, 9.767685f, 141.47688f } );
	}
	// A second application or a removed attachment must fail atomically.
	for ( int fault = 0; fault < 2; ++fault ) {
		auto bad = fault ? raw : fitted;
		constexpr int last[] = { 180486, 294701, 21335 };
		constexpr int first[] = { 34426, 103887, 13 };
		if ( fault )
			bad[last[layer]] = {};
		const auto before = bad[first[layer]];
		try {
			drape.apply( layer, bad );
		} catch ( const std::runtime_error& e ) {
			require( std::string_view( e.what() ).find( "NG03 does not match ND01" ) !=
							 std::string_view::npos &&
						 simd_all( before == bad[first[layer]] ),
					 "Unexpected error or partial application" );
			continue;
		}
		throw std::runtime_error( "Invalid attachment bank accepted" );
	}
	std::printf( "ND01 layer %d, %u moving carriers of %zu fitted rows\n", layer, moving, raw.size() );
}
} // namespace

int main() {
	const Drape drape;
	registration( *drape.study() );
	GroomSource ng;
	char tag[4];
	uint32_t count;
	ng.read( tag, 4 );
	ng.read( &count, 4 );
	require( std::string_view( tag, 4 ) == "NG03" && count == 6, "Incorrect groom packet" );
	constexpr uint32_t sizes[] = { 95735, 4242, 4021, 2201, 180487, 416322 };
	for ( int i = 0; i < 6; ++i ) {
		ng.read( &count, 4 );
		require( count == sizes[i], "Mismatch in NG03 sections" );
		ng.skip( 4 );
		if ( i < 4 ) {
			ng.skip( 30 * count );
			continue;
		}
		std::vector<float> xyz( 3 * count );
		std::vector<int16_t> fit( 3 * count );
		ng.read( xyz.data(), count * 12 );
		ng.read( fit.data(), count * 6 );
		ng.skip( count * 12 );
		std::vector<V3> points( count );
		for ( uint32_t j = 0; j < count * 3; ++j )
			points[j / 3][j % 3] = xyz[j] + fit[j] * .0001f;
		verify( drape, i - 4, points );
	}
	ng.skip( sizes[4] + sizes[5] );
	for ( int i = 0; i < 2; ++i ) {
		uint32_t paths, knots;
		ng.read( &paths, 4 );
		ng.read( &knots, 4 );
		require( paths <= 51000 && knots <= 2000000, "Unexpected NG03 bank size" );
		ng.skip( 8 * paths + 36 * knots );
	}
	ng.read( &count, 4 );
	require( count == 31830, "Missing free strands" );
	std::vector<V3> loose( count );
	for ( auto& p : loose )
		ng.read( &p, 12 );
	verify( drape, 2, loose );
}
