#include "Game/City/Filament.hpp"
#include "Game/Characters/Garments/FibreDensity.hpp"
#include <cassert>

namespace {
using namespace orra;
constexpr V4 tint{ .081f, .013f, .009f, 0.f };
constexpr FibreProfile shape{ .011f, .011f, .03f };
constexpr std::array<V3, 3> cap{ V3{ .02f, 0, 0 }, V3{ -.01f, .01732f, 0 }, V3{ -.01f, -.01732f, 0 } };
using Lock = std::array<FibreSection, 6>;
Lock source() {
	Lock a{};
	for ( unsigned i = 0; i < a.size(); i++ )
		a[i] = { i ? guideKey( i ) : 0u, V3{ i > 1 ? .51f * ( i - 1 ) : 0.f, .03f * i, float( i ) }, .016f,
				 tint };
	return a;
}
void section() {
	Filament fit;
	const auto stem = source();
	Groom g;
	const auto count = fit.append( g, stem, cap, shape, 77 );
	assert( count == 4 && g.paths.size() == 4 );
	const unsigned stride = unsigned( g.knots.size() ) / count;
	assert( stride > stem.size() );
	for ( unsigned j = 0; j < stride; ++j ) {
		const float w = g.knots[j].t.w;
		const auto i = unsigned( std::round( 20.f * w ) );
		const auto key = i == 0 ? 0u : guideKey( i / 4 ) + ( i % 4 );
		if ( i % 4 == 0 )
			assert( simd_all( g.knots[j].p.xyz == stem[i / 4].p ) );
		for ( unsigned l = 0; l <= 16; ++l ) {
			const FibreDensity density( l / 16.f );
			float radius = 0;
			for ( unsigned f = 0; f < count; ++f ) {
				unsigned k = f * stride + j;
				auto a = g.knots[k];
				assert( g.paths[f].bank == 0 && g.links[k] == key && a.t.w == w );
				assert( simd_all( a.d.xyz == tint.xyz ) && std::abs( 1.f - simd_length( a.t.xyz ) ) < .0001f );
				if ( j == 0 && f )
					assert( simd_length( a.p.xyz ) > .01f && simd_length( a.p.xyz ) < .02f );
				radius += a.p.w * density.width[unsigned( a.d.w )];
			}
			assert( std::abs( radius - .016f ) < .000001f );
		}
	}
}
void control() {
	auto a = source();
	for ( unsigned i = 0; i < a.size(); ++i )
		a[i] = { 0, V3{ 0, 0, float( i ) }, .003f, tint };
	Groom g;
	Filament fit;
	assert( fit.append( g, a, cap, shape, 11 ) == 1 );
	assert( g.knots.size() == a.size() );
	for ( unsigned i = 0; i < a.size(); ++i ) {
		assert( simd_all( g.knots[i].p.xyz == a[i].p ) && g.knots[i].p.w == a[i].radius );
		assert( simd_all( g.knots[i].d == a[i].dye ) && g.links[i] == 0 );
	}
}
void loose() {
	constexpr FibreProfile mobile{ .012f, .012f, .055f, .0025f, .094f, .34f };
	Lock a{};
	constexpr V3 root{ 6.45f, -5.10f, 159.84f };
	const std::array<V3, 3> seat{ root + cap[0], root + cap[1], root + cap[2] };
	for ( unsigned i = 0; i < a.size(); ++i ) {
		const V3 delta{ i == 2 ? .7f : 0.f, -.26f * i, -2.2f * i };
		a[i] = { i > 1 ? guideKey( i ) : 0u, root + delta, .016f - .001f * i, tint };
	}
	Groom original, detail;
	Filament f;
	const auto bare = f.append( original, a, seat, shape, 379 );
	assert( bare == 1 && original.knots.size() == a.size() );
	const auto central = f.append( detail, a, seat, mobile, 379 );
	assert( central == 1 && detail.paths.size() == 1 && detail.paths[0].bank == original.paths[0].bank );
	const auto stride = unsigned( detail.knots.size() );
	assert( stride > a.size() && detail.paths[0].bank >= 1 && detail.paths[0].bank <= 3 );
	f.attach( detail );
	assert( detail.paths.size() == 4 && detail.knots.size() == 4 * stride && detail.companions == 3 );
	auto packed = []( const Groom& view ) {
		const auto size = unsigned( view.knots.size() / view.paths.size() );
		std::vector<unsigned> result( view.knots.size() );
		for ( unsigned i = 0; i < view.paths.size(); ++i ) {
			const auto& info = view.paths[i];
			const TempleRange r{ i * size, ( i + 1 ) * size, info.bank, info.materialCm };
			r.visit( view.knots, [&]( unsigned j, unsigned word ) { result[j] = word; } );
		}
		return result;
	};
	const auto old = packed( original ), fit = packed( detail );
	unsigned ramp = 0;
	for ( unsigned j = 0; j < stride; ++j ) {
		const auto key = detail.links[j];
		if ( !guideExtent( key ) )
			continue;
		++ramp;
		assert( !guideToPin( key ) && guideStation( key ) == guideKey( 1 ) + ramp );
	}
	assert( ramp == 3 );
	// A second material profile with identical neighbouring controls,
	// ending in a fixed tip. Check exact station identities on both ends.
	auto other = a;
	other[3].link = other[2].link;
	other[4].link = guideKey( 3 );
	other[5].link = 0;
	Filament mirrored;
	Groom second;
	mirrored.append( second, other, seat, mobile, 317 );
	unsigned entry = 0, exit = 0;
	for ( auto k : second.links )
		if ( guideExtent( k ) )
			++( guideToPin( k ) ? exit : entry );
	assert( entry == 3 && exit == 3 && !second.links.front() && !second.links.back() );
	bool fractional = false, offset = false;
	unsigned restored = 0;
	for ( unsigned j = 0; j < stride; ++j ) {
		const auto& p = detail.knots[j];
		float radius = 0;
		for ( unsigned i = 0; i < 4; ++i ) {
			const auto k = j + stride * i;
			const auto& q = detail.knots[k];
			assert( fit[k] == fit[j] && detail.links[k] == detail.links[j] );
			assert( detail.paths[i].parent == ( i ? 1u : 0u ) );
			assert( q.t.w == p.t.w && simd_all( q.d.xyz == tint.xyz ) );
			assert( fibrePinned( fit[k] ) == ( j == 0 ) );
			if ( j == 0 )
				assert( simd_all( q.p.xyz == root ) );
			if ( i && simd_distance( q.p.xyz, p.p.xyz ) > .04f )
				offset = true;
			radius += q.p.w;
		}
		fractional |= ( detail.links[j] & 3u ) != 0;
		if ( restored < a.size() && simd_all( p.p.xyz == a[restored].p ) ) {
			assert( fit[j] == old[restored] && detail.links[j] == a[restored].link );
			assert( std::abs( radius - a[restored].radius ) < 1.e-7f );
			++restored;
		}
	}
	assert( restored == a.size() && fractional && offset );
	// The old approximation silently retimed articulated guide keys.
	auto unbound = detail;
	for ( auto& p : unbound.paths )
		p.materialCm = 0.f;
	assert( packed( unbound ) != fit );
	detail.knots[1].t.w = 0.f;
	try {
		(void)packed( detail );
	} catch ( const std::exception& ) {
		return;
	}
	assert( false );
}
// The trial with only subdivision applied all of the guide's motion
// at the first quarter. Check both transitions and the derivative of
// an independently evaluated moving point, including re-quantization.
void transfers() {
	const auto none = guideTransfer( 0 );
	assert( none.weight == 0.f && none.slope == 0.f );
	const auto full = guideTransfer( guideKey( 2 ) );
	assert( full.weight == 1.f && full.slope == 0.f );
	const auto id = StrandFrame::identity();
	for ( bool exiting : { false, true } ) {
		for ( float offset : { -.39f, .17f } ) {
			std::array<StrandFrame, 2> frames{ id, id };
			frames[!exiting].offset.x = offset;
			const V3 origin{ 1, -2, 4 }, run{ 0, 0, -1 };
			const auto base = guideKey( 0 );
			const unsigned span = 85;
			const float length = span / 128.f;
			auto point = [&]( float t ) {
				const float u = exiting ? 1.f - t : t;
				return origin + length * t * run + V3{ offset * u * u * u * ( 3.f - 2.f * u ), 0, 0 };
			};
			for ( unsigned q = 1; q <= 3; ++q ) {
				const unsigned key = ( exiting ? 1u << 31 : 0u ) | ( span << 19 ) | ( base + q );
				assert( guideStation( key ) == base + q && guideExtent( key ) == span );
				const auto influence = guideTransfer( key );
				assert( influence.weight > 0.f && influence.weight < 1.f );
				assert( exiting == ( influence.slope < 0.f ) );
				const float t = .25f * q;
				const V3 p = origin + length * t * run;
				V3 dir = run;
				const auto applied = followGuide( frames.data(), key, p, dir );
				const auto diff = applied - p;
				const auto actual = p + influence.weight * diff;
				const auto along = run + influence.weight * ( dir - run ) + influence.slope * diff;
				const auto finite = ( point( t + .002f ) - point( t - .002f ) ) / ( .004f * length );
				assert( simd_distance( point( t ), actual ) < 1.e-6f );
				assert( simd_distance( finite, along ) < .0003f );
				assert( simd_distance( applied, actual ) > .01f );
			}
			V3 dir = run;
			const auto pin = followGuide( frames.data(), 0, origin, dir );
			assert( simd_all( pin == origin ) && simd_all( dir == run ) );
		}
	}
	assert( interiorGuide( 12, 12, 2 ) == 12 && !interiorGuide( 0, 0, 2 ) );
	try {
		(void)interiorGuide( 12, 8, 2 );
	} catch ( const std::invalid_argument& ) {
		return;
	}
	assert( false );
}
void rejects() {
	auto broken = []( Lock a ) {
		Groom g;
		try {
			Filament{}.append( g, a, cap, shape, 21 );
		} catch ( const std::exception& ) {
			return;
		}
		assert( false );
	};
	auto link = source();
	link[1].link = guideKey( 41 );
	broken( link );
	auto bad = source();
	bad[2].p = bad[1].p;
	broken( bad );
	auto r = source();
	r[2].radius = -1.f;
	broken( r );
}
} // namespace
int main() {
	section();
	loose();
	transfers();
	control();
	rejects();
}
