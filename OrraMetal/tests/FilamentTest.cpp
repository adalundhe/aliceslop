#include "../Filament.hpp"
#include "../FibreDensity.hpp"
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
	control();
	rejects();
}
