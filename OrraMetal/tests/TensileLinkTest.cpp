#include "Game/City/Loom.hpp"
#include <bit>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
using namespace orra::weave;
void check( bool truth, const char* issue ) {
	if ( !truth )
		throw std::logic_error( issue );
}
constexpr float dt = 1.f / 120;
using Frames = std::array<Support, 4>;

// Two independent neighbouring pieces in the same solve. The mobile
// site in each is carried by a spring and joined to a fixed site.
struct Fixture {
	Panel panel;
	Frames start{};
	Fixture( Material material, Axis mode ) {
		for ( unsigned i = 0; i < 4; ++i ) {
			Guide g{};
			g.fabric = material;
			g.freeM = ( i % 2 ) ? .032f : 0;
			g.pressCm = ( i % 2 ) ? 4.f : 0.f;
			g.normal = V3{ 0, 0, 1 };
			g.areaM2 = .0025f;
			g.follow = 18.f;
			g.drive = .6f;
			g.restCm = V3{ float( i % 2 ) * 5, float( i / 2 ) * 7, 70 };
			panel.guide.push_back( g );
			start[i] = { g.restCm, g.normal };
		}
		panel.link( 0, 1, mode );
		panel.link( 2, 3, mode );
		panel.finish();
	}
};
bool same( const Mark& a, const Mark& b ) {
	return simd_all( a.point == b.point ) && simd_all( a.displacement == b.displacement ) &&
		   simd_all( a.speed == b.speed ) && simd_all( a.baseSpeed == b.baseSpeed ) &&
		   simd_all( a.priorCm == b.priorCm ) && a.strain == b.strain && a.buckle == b.buckle &&
		   a.tensionN == b.tensionN && a.shortening == b.shortening && a.inverseKg == b.inverseKg &&
		   a.softening == b.softening && a.loaded == b.loaded;
}

uint64_t history() {
	uint64_t digest = 14695981039346656037ull;
	auto add = [&]( float x ) {
		check( std::isfinite( x ), "Invalid textile state" );
		digest = ( digest ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull;
	};
	for ( auto mat : { Broadcloth, Taffeta, Lawn } )
		for ( auto mode : { Axis::Warp, Axis::Fill, Axis::Bias, Axis::Bend, Axis::Stitch } ) {
			Fixture setup( mat, mode );
			Loom cloth;
			cloth.prepare( setup.panel );
			for ( int k = 0; k < 240; ++k ) {
				auto f = setup.start;
				const float twist = std::sin( .12f * k );
				f[1].cm.x += 2 * twist;
				f[3].cm.z += .3f * twist;
				if ( k == 50 ) {
					cloth.mark[1].loaded = true;
					cloth.mark[1].displacement.z = -.022f;
				}
				cloth.solve( setup.panel, f, V3{ float( k ), .8f * twist, 0 }, V3{ -1, 1, 2 }, dt, k == 140,
							 V4{ 0, 1, .5f, 1 } );
				cloth.measureStrain( setup.panel, [&]( unsigned i ) { return cloth.mark[i].point; } );
				for ( const auto& m : cloth.mark ) {
					for ( unsigned j = 0; j < 3; ++j ) {
						add( m.point[j] );
						add( m.speed[j] );
						add( m.displacement[j] );
					}
					add( m.tensionN );
					add( m.strain );
					add( m.shortening );
					add( m.buckle );
					add( m.loaded );
				}
				for ( auto q : cloth.pull ) {
					add( q.lambda );
					add( q.target );
				}
			}
		}
	return digest;
}

void separate( Material fabric, Axis axis, float wet ) {
	Fixture setup( fabric, axis );
	Loom whole;
	whole.prepare( setup.panel );
	const auto& panel = setup.panel;
	const auto target = panel.edge.front().restM;
	auto frame = setup.start;
	std::array<Bond, 2> links{};
	whole.solve( panel, frame, {}, {}, dt, false );
	Loom attended = whole;
	Loom separated = whole;
	Loom fray = whole;
	unsigned loaded = 0, freed = 0;
	for ( unsigned t = 0; t < 144; ++t ) {
		frame[1].cm.x = frame[3].cm.x = t > 8 && t < 108 ? 6.2f : 4.5f;
		bool reset = t == 80;
		const V4 water = V4{ 1, 1, 1, 1 } * wet;
		whole.solve( panel, frame, {}, {}, dt, reset, water );
		attended.solve( panel, frame, {}, {}, dt, reset, water, links );
		auto local = links;
		if ( t >= 39 )
			local[0].tensile = 0;
		separated.solve( panel, frame, {}, {}, dt, reset, water, local );
		auto partial = links;
		partial[0].tensile = .1f;
		fray.solve( panel, frame, {}, {}, dt, reset, water, partial );
		auto measure = [&]( Loom& cloth, std::span<const Bond> bonds ) {
			cloth.measureStrain( panel, [&]( unsigned i ) { return cloth.mark.at( i ).point; }, bonds );
		};
		measure( whole, {} );
		measure( attended, links );
		measure( separated, local );
		for ( unsigned p = 0; p < 4; ++p ) {
			check( same( whole.mark[p], attended.mark[p] ), "Undamaged bond changed the solution" );
			if ( p >= 2 || t < 39 )
				check( same( whole.mark[p], separated.mark[p] ), "Detached link moved a separate piece" );
		}
		if ( t < 39 && whole.pull[0].lambda < 0 )
			++loaded;
		if ( t >= 39 ) {
			check( separated.pull[0].target == 0 && separated.pull[0].lambda == 0 &&
					   !separated.mark[1].buckle && !separated.mark[1].strain &&
					   !separated.mark[1].shortening && !separated.mark[1].tensionN,
				   "Detached neighbour still transmitted work" );
			if ( t < 108 && separated.mark[1].point.x > whole.mark[1].point.x + .0001f )
				++freed;
		}
		if ( t == 106 )
			check( fray.mark[1].point.x > whole.mark[1].point.x &&
					   fray.mark[1].point.x < separated.mark[1].point.x,
				   "Partial loss did not yield between intact and separated" );
	}
	check( loaded && freed && target == panel.edge.front().restM,
		   "Rest shape changed or trial never carried load" );
	check( !links[0].open() && !links[1].open(), "Solver mutated condition" );
}

void badLinks() {
	Fixture f( Broadcloth, Axis::Warp );
	Loom cloth;
	cloth.prepare( f.panel );
	cloth.solve( f.panel, f.start, {}, {}, dt, false );
	const auto saved = cloth.mark.front();
	auto reject = [&]( auto run ) {
		try {
			run();
		} catch ( const std::invalid_argument& ) {
			check( same( cloth.mark.front(), saved ), "Invalid bond changed history" );
			return;
		}
		throw std::logic_error( "Invalid bond accepted" );
	};
	std::array<Bond, 1> shortView{};
	reject( [&] { cloth.solve( f.panel, f.start, {}, {}, dt, false, {}, shortView ); } );
	reject( [&] { cloth.targets( f.panel, f.start, shortView ); } );
	reject(
		[&] { cloth.measureStrain( f.panel, [&]( unsigned j ) { return cloth.mark[j].point; }, shortView ); } );
	for ( float low :
		  { -.1f, 1.1f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() } ) {
		std::array<Bond, 2> invalid{ { { low }, { 1 } } };
		reject( [&] { cloth.solve( f.panel, f.start, {}, {}, dt, false, {}, invalid ); } );
	}
}
} // namespace
int main() {
	try {
		std::printf( "Unchanged histories %016llx\n", (unsigned long long)history() );
		for ( auto mat : { Broadcloth, Taffeta, Lawn } )
			for ( auto mode : { Axis::Warp, Axis::Fill, Axis::Bias, Axis::Stitch } )
				for ( float wet : { 0.f, 1.f } )
					separate( mat, mode, wet );
		badLinks();
		std::puts( "TensileLinkTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "TensileLinkTest failed %s\n", e.what() );
		return 1;
	}
}
