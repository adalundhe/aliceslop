// Check the aperture at both wet margins and the skin actually submitted
// to the camera and shadow passes, including the previous draw. Recording
// can skip a tick. The motor, tear film and blink count cannot.
#include "tests/SurfaceProbe.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/FineGroom.hpp"
#include "Game/Characters/Nell/LashGroom.hpp"
#include <cstring>
#include <array>
#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
void check( bool ok, const char* message, int tick = 0 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( tick ) );
}
#include "tests/FineMeasure.inl"
struct Inspect {
	SurfaceProbe probe;
	FineMeasure hairs{ probe };
	std::vector<unsigned> rows;
	std::vector<int> pinIndex;
	float released = 0, rootError = 0;
	unsigned brow = 0;
	float mismatch = 0, history = 0, normal = 0, omitted = 0;
	unsigned checks = 0, lashes = 0;
	std::vector<V3> past;
	Inspect() {
		const auto* pins = static_cast<const SurfacePin*>( probe.surface.fibrePins.contents );
		pinIndex.resize( probe.hero.mesh.vertices.size(), -1 );
		for ( unsigned i = 0; i < probe.surface.fibreCount; ++i ) {
			check( pinIndex.at( pins[i].site ) < 0, "Double-mounted hair" );
			pinIndex[pins[i].site] = int( i );
		}
		const auto* fan = static_cast<const SurfaceFan::Row*>( probe.surface.rows.contents );
		for ( unsigned i = 0; i < probe.surface.rowCount; ++i ) {
			const auto& row = fan[i];
			auto p = probe.hero.mesh.vertices[row.site].p;
			if ( pinIndex[row.site] >= 0 || ( p.x > 6.4f && std::abs( p.z - 155.f ) < 1.54f &&
											  std::abs( std::abs( p.y ) - 3.f ) < 1.49f ) ) {
				brow += pinIndex[row.site] >= 0;
				rows.push_back( i );
				lashes += row.material == 14 && pinIndex[row.site] < 0;
			}
		}
		check( lashes > 100 && rows.size() > 2000, "Missing eyelid or lash sites" );
		past.resize( rows.size() );
	}
	void draw( const Rig& rig, unsigned t, bool cut, bool remove ) {
		probe.update( rig, t, cut );
		auto gpu = probe.read();
		hairs.sample( probe, gpu, t, cut, false );
		hairs.sample( probe, gpu, t, cut, true );
		const auto& h = probe.hero;
		const auto& f = probe.view.now.frame;
		const auto& skull = probe.view.now.bones[2];
		const auto* fan = static_cast<const SurfaceFan::Row*>( probe.surface.rows.contents );
		const auto* pairs = static_cast<const SurfaceFan::Pair*>( probe.surface.pairs.contents );
		for ( unsigned j = 0; j < rows.size(); ++j ) {
			const auto& row = fan[rows[j]];
			unsigned id = row.site;
			auto& v = h.mesh.vertices[id];
			V3 q{};
			if ( v.uv.z >= 0 )
				q = quietDelta( f.x, [&]( int i ) { return h.samples[i * h.stride + unsigned( v.uv.z )]; } );
			V3 local = v.p.xyz + q, n = v.n.xyz;
			if ( rig.face.gate.x && h.faceMap[id] )
				local = flexSite( rig.face, h.faceMap[id], h.fields.data(), v.p.xyz, q, true, n );
			if ( row.material == 11 )
				local = supportLid( local, v.p.xyz, probe.lids.now );
			V3 expected = simd_mul( skull, simd_make_float4( local, 1.f ) ).xyz;
			V3 point = gpu[id].pos.xyz;
			if ( pinIndex[id] >= 0 ) {
				const auto& pin =
					static_cast<const SurfacePin*>( probe.surface.fibrePins.contents )[pinIndex[id]];
				for ( auto v : { pin.a, pin.b, pin.c } )
					check( h.mesh.vertices[v].p.w == 11, "Foreign support triangle", t );
				auto a = gpu[pin.a].pos.xyz, b = gpu[pin.b].pos.xyz, c = gpu[pin.c].pos.xyz;
				V3 target =
					a + pin.seat.x * ( b - a ) + pin.seat.y * ( c - a ) +
					pin.seat.z *
						simd_mul( skull, simd_make_float4( simd_normalize( V3{ v.p.x, v.p.y, 0.f } ), 0.f ) )
							.xyz;
				auto axis = simd_normalize( simd_cross( b - a, c - a ) );
				V3 free = expected - target;
				released = std::max( released, 10.f * simd_length( free ) );
				rootError = std::max( rootError, 10.f * std::abs( simd_dot( point - target, axis ) ) );
				auto tangent = free - axis * simd_dot( axis, free );
				expected =
					target + tangent * pin.seat.w / std::sqrt( 1.f + 400.f * simd_length_squared( tangent ) );
			}
			check( std::isfinite( simd_dot( point, point ) ) && std::isfinite( simd_length( gpu[id].normal ) ),
				   "Non-finite live lid", t );
			mismatch = std::max( mismatch, 10.f * simd_distance( point, expected ) );
			history = std::max( history, 10.f * simd_distance( gpu[id].prior.xyz, cut ? point : past[j] ) );
			past[j] = point;
			V3 area{};
			for ( unsigned i = row.first; i < row.first + row.count; ++i )
				area += simd_cross( gpu[pairs[i].a].pos.xyz - point, gpu[pairs[i].b].pos.xyz - point );
			float span = simd_length( area );
			if ( span < row.rest.w * .0001f )
				continue;
			V3 rest = simd_normalize( simd_mul( skull, simd_make_float4( row.rest.xyz, 0.f ) ).xyz );
			V3 bind = simd_normalize( simd_mul( skull, simd_make_float4( v.n.xyz, 0.f ) ).xyz );
			V3 actual = area / span;
			if ( simd_dot( rest, actual ) > .0f ) {
				V3 moved = simd_act( simd_quaternion( rest, actual ), bind );
				normal = std::max( normal, simd_distance( moved, gpu[id].normal.xyz ) );
			}
			check( std::abs( gpu[id].normal.w - span / row.rest.w ) <
					   .0002f * std::max( 1.f, span / row.rest.w ),
				   "Incorrect lid stretch", t );
		}
		if ( remove ) {
			const auto* noSupport = probe.read( true );
			float diff = 0, browRelease = 0;
			for ( unsigned j = 0; j < rows.size(); ++j ) {
				auto& r = fan[rows[j]];
				float d = simd_distance( past[j], noSupport[r.site].pos.xyz );
				if ( r.material == 11 )
					diff = std::max( diff, 10.f * d );
				else if ( pinIndex[r.site] >= 0 )
					browRelease = std::max( browRelease, 10.f * d );
				else
					check( d < .00002f, "Lid support changed a wet margin or lash", t );
			}
			check( browRelease > .1f, "Brow did not follow the released skin", t );
			check( diff > .12f, "Omitted lid support went undetected", t );
			omitted = std::max( omitted, diff );
		}
		++checks;
	}
};
void run() {
	Inspect inspect;
	auto& study = *inspect.probe.study;
	Rig rig;
	rig.attachEyes( inspect.probe.study );
	rig.attachDress( inspect.probe.hero.dress );
	rig.attachSettings( inspect.probe.hero.settings );
	City city;
	city.stream( V3{} );
	const Cast cast;
	std::vector<int> closed;
	constexpr int minute = 120 * 60, duration = 4 * minute;
	int first = 0, low = 999, high = 0, lastDraw = -1, totalSource = 0;
	bool was = false, natural = false;
	float gapMin = 100.f, gapMax = 0;
	for ( int t = 1; t <= duration; ++t ) {
		rig.stepTick( V2{}, false, city, cast );
		const auto& film = rig.eyes.film;
		auto& g = study.baseline[t % ListeningTicks].film;
		bool shut = std::max( film[0].z, film[1].z ) < 1.3f;
		bool source = std::max( g[0].z, g[1].z ) < 1.3f;
		if ( source && !natural )
			++totalSource;
		natural = source;
		if ( source )
			check( shut, "Lost a source closure", t );
		if ( shut && !was ) {
			if ( !closed.empty() ) {
				float interval = ( t - closed.back() ) / 120.f;
				gapMin = std::min( gapMin, interval );
				gapMax = std::max( gapMax, interval );
			}
			closed.push_back( t );
			if ( t < 2400 )
				std::printf( "Both margins at %.3fs, %s\n", t / 120.f, source ? "independent" : "attention" );
		}
		was = shut;
		while ( first < int( closed.size() ) && closed[first] <= t - minute )
			++first;
		if ( t >= minute ) {
			int rate = int( closed.size() ) - first;
			low = std::min( low, rate );
			high = std::max( high, rate );
		}
		// Two short attention changes, two independent closures, then
		// a closer reaction to the passing fingers. First and last
		// sample of every selected stretch also exercise a camera cut.
		if ( ( t >= 58 && t <= 103 ) || ( t >= 418 && t <= 468 ) || ( t >= 859 && t <= 904 ) ||
			 ( t >= 1040 && t <= 1098 ) ) {
			if ( t % 2 && t % 5 != 0 )
				continue;
			inspect.draw( rig, t, t - lastDraw > 2, ( t == 74 || t == 438 || t == 880 || t == 1068 ) && shut );
			lastDraw = t;
		}
	}
	std::printf(
		"Watch %zu closures, %d source over four min. Rolling %d..%d, onset spacing %.3f..%.3f s. GPU %u frame "
		"pairs x %zu sites incl %u lash. Position/previous mm %.5f/%.5f, normal %.6f, omitted %.4f mm.\n",
		closed.size(), totalSource, low, high, gapMin, gapMax, inspect.checks, inspect.rows.size(),
		inspect.lashes, inspect.mismatch, inspect.history, inspect.normal, inspect.omitted );
	std::printf(
		"Brow %u pins submitted maximum normal drift %.5f mm. Missing support would release %.3f mm.\n",
		inspect.brow, inspect.rootError, inspect.released );
	inspect.hairs.finish();
	check( inspect.brow >= 570 * 16 && inspect.rootError < .001f && inspect.released > .1f, "Brow contact" );
	check( totalSource == 60 && closed.size() > 60 && low < high, "Watch blink cadence" );
	check( gapMin > .355f && gapMax > 3.f && gapMax < 4.7f, "Bundled or suspended watch blink" );
	check( inspect.checks > 100 && inspect.mismatch < .001f && inspect.history < .001f &&
			   inspect.normal < .0005f && inspect.omitted > .2f,
		   "Submitted lid mismatch" );
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			run();
		} catch ( const std::exception& err ) {
			std::fprintf( stderr, "BlinkTest failed %s\n", err.what() );
			return 1;
		}
	}
	return 0;
}
