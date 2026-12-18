// Full imported material chart against the submitted and collision surfaces.
#include "tests/SurfaceProbe.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Resources/Generated/LipStriae.hpp"
#include <array>
#include <cstdio>
#include <exception>

namespace {
using namespace orra;
void expect( bool ok, const char* what, unsigned tick = 0 ) {
	if ( !ok )
		throw std::runtime_error( std::string( what ) + " at tick " + std::to_string( tick ) );
}

void controls() {
	const furrow::Gauge g{ 0, 1, 2, 3, 4, 10.f, .002f, 4.f };
	auto z = [&]( float sx, float sy, float shear ) {
		return furrow::shift( g, { .1f * sx, shear, 0 }, { 0, .1f * sy, 0 } );
	};
	expect( simd_length( z( 1.f, 1.f, 0.f ) ) < 1.e-8f, "Unloaded sheet moved" );
	expect( simd_length( z( 1.f, 1.6f, .07f ) ) < 1.e-8f, "Longitudinal shear gathered tissue" );
	const V3 squeezed = z( .8f, 1.25f, 0.f ), drawn = z( 1.25f, .8f, 0.f );
	expect( squeezed.z > .001f && drawn.z < -.001f, "Area-preserving strain lost" );
	expect( simd_length( z( 11.f, .8f, 0.f ) ) <= .002f, "Unbounded strain" );
	auto rotation = simd_quaternion( 1.1549f, simd_normalize( V3{ .9f, 1.f, -.5f } ) );
	auto spun = furrow::shift( g, simd_act( rotation, V3{ .08f, 0.f, 0.f } ),
							   simd_act( rotation, V3{ 0.f, .125f, 0.f } ) );
	expect( simd_distance( spun, simd_act( rotation, squeezed ) ) < 1.e-8f, "Untransported fold" );
	auto q = g;
	q.limitCm = -g.limitCm;
	expect( simd_distance( furrow::shift( q, { .08f, 0.f, 0.f }, { 0.f, .125f, 0.f } ), -squeezed ) < 1.e-8f,
			"Ridge and trough translated together" );
	expect( simd_length( furrow::shift( g, V3{}, V3{} ) ) == 0.f, "Collapsed sheet was normalized" );
}

struct Verify {
	SurfaceProbe probe;
	std::vector<unsigned> dense, area;
	std::vector<V3> before, prior;
	std::vector<std::array<unsigned, 3>> ties;
	unsigned observed = 0, loaded = 0, opened = 0, closed = 0, turned = 0, restricted = 0;
	float maxError = 0.f, lag = 0.f, omitted = 0.f, closest = 1.f, worstNormal = 0.f;
	explicit Verify( Rig& rig ) {
		auto& n = probe.hero;
		auto& gauges = n.labial;
		const auto& m = n.mesh;
		const auto count = m.vertices.size();
		expect( gauges.roots == resources::LipStriae::Nell.data.points && gauges.rows.size() >= gauges.roots,
				"Missing strain chart" );
		auto reject = [&]( const furrow::Field& trial ) {
			bool refused = false;
			try {
				trial.validate( m );
			} catch ( const std::exception& ) {
				refused = true;
			}
			expect( refused, "Damaged fibre binding admitted" );
		};
		auto bad = gauges;
		bad.rows.clear();
		reject( bad );
		bad = gauges;
		bad.rows[1].site = bad.rows.front().site;
		reject( bad );
		bad = gauges;
		bad.rows[7].inverseCm *= .94f;
		reject( bad );
		bad = gauges;
		bad.rows.front().along0 = bad.rows.front().along1;
		reject( bad );
		probe.attachContact( rig );
		const auto& skin = *probe.contactSkin;
		dense.assign( count, UINT32_MAX );
		for ( unsigned i = 0; i < skin.size(); ++i )
			if ( skin.material( i ) == 13 )
				dense.at( skin.source( i ) ) = i;
		before.resize( count );
		prior.resize( gauges.rows.size() );
		auto fan = static_cast<const SurfaceFan::Row*>( probe.surface.rows.contents );
		std::vector<bool> mask( count );
		for ( const auto& g : gauges.rows )
			mask[g.site] = true;
		for ( unsigned j = 0; j < probe.surface.rowCount; ++j )
			if ( mask.at( fan[j].site ) )
				area.push_back( j );
		for ( size_t j = 0; j < m.indices.size(); j += 3 ) {
			const auto* ids = &m.indices[j];
			if ( mask.at( ids[0] ) || mask.at( ids[1] ) || mask.at( ids[2] ) )
				ties.push_back( { ids[0], ids[1], ids[2] } );
		}
		expect( !ties.empty() && !area.empty(), "No incident faces for lip relief" );
	}
	void submit( const Rig& r, unsigned tick, bool cut, bool remove ) {
		const auto& n = probe.hero;
		const auto& m = n.mesh;
		const auto& rows = n.labial.rows;
		probe.update( r, tick, cut );
		const auto* live = probe.read();
		combat::ReceivingPose stage{};
		stage.key = probe.view.now.frame.x;
		stage.head = r.bones[2];
		stage.face = r.face;
		const auto raw = [&]( unsigned id ) -> V3 {
			const auto& v = m.vertices.at( id );
			expect( v.p.w == 13.f && v.uv.z >= 0.f && v.uv.w == 4.f, "Tissue support on the wrong layer",
					tick );
			auto delta = quietDelta(
				stage.key, [&]( unsigned f ) { return n.samples.at( f * n.stride + unsigned( v.uv.z ) ); } );
			auto p = v.p.xyz + delta;
			auto range = n.faceMap[id];
			V3 normal{};
			if ( stage.face.gate.x > 0 && range )
				p = flexSite( stage.face, range, n.fields.data(), v.p.xyz, delta, false, normal );
			return simd_mul( stage.head, simd_make_float4( p, 1.f ) ).xyz;
		};
		for ( size_t j = 0; j < rows.size(); ++j ) {
			const auto& g = rows[j];
			expect( dense[g.site] != UINT32_MAX, "Unbound posed lip", tick );
			const auto actual = probe.contactSkin->at( dense[g.site], stage );
			const auto flat = raw( g.site );
			auto& q = live[g.site];
			before[g.site] = q.pos.xyz - flat;
			float e = simd_distance( actual, q.pos.xyz ),
				  h = simd_distance( cut ? actual : prior[j], q.prior.xyz );
			expect( e < .00011f && h < .00011f, "CPU or submitted history mismatch", tick );
			maxError = std::max( maxError, e );
			lag = std::max( lag, h );
			expect( simd_length( before[g.site] ) <= std::abs( g.limitCm ) + .00011f, "Overstretched furrow",
					tick );
			if ( simd_length( before[g.site] ) > .00012f ) {
				const float sense = simd_dot( before[g.site], q.normal.xyz ) * g.limitCm;
				if ( sense > 0.f )
					++closed;
				else
					++opened;
			}
			prior[j] = q.pos.xyz;
		}
		auto fan = static_cast<const SurfaceFan::Row*>( probe.surface.rows.contents );
		auto pair = static_cast<const SurfaceFan::Pair*>( probe.surface.pairs.contents );
		for ( auto j : area ) {
			const auto& s = fan[j];
			V3 sum{};
			for ( unsigned k = s.first; k < s.first + s.count; ++k ) {
				auto p = live[s.site].pos.xyz;
				sum += simd_cross( live[pair[k].a].pos.xyz - p, live[pair[k].b].pos.xyz - p );
			}
			if ( simd_length( sum ) < .0001f * s.rest.w )
				continue;
			auto n0 =
				simd_normalize( simd_mul( stage.head, simd_make_float4( m.vertices[s.site].n.xyz, 0.f ) ).xyz );
			auto src = simd_normalize( simd_mul( stage.head, simd_make_float4( s.rest.xyz, 0.f ) ).xyz );
			auto dst = simd_normalize( sum );
			if ( simd_dot( src, dst ) < -.999f )
				continue;
			auto want = simd_act( simd_quaternion( src, dst ), n0 );
			auto error = simd_distance( want, live[s.site].normal.xyz );
			expect( error < .001f, "Fold normal came from an earlier pose", tick );
			worstNormal = std::max( worstNormal, error );
		}
		for ( auto at : ties ) {
			const auto a = at[0], b = at[1], c = at[2];
			const V3 u = live[b].pos.xyz - live[a].pos.xyz, v = live[c].pos.xyz - live[a].pos.xyz;
			const V3 flat = simd_cross( u + before[a] - before[b], v + before[a] - before[c] );
			const float s = simd_length_squared( flat );
			if ( s < 1.e-17f ) {
				++restricted;
				continue;
			}
			float ratio = simd_dot( flat, simd_cross( u, v ) ) / s;
			if ( !( ratio > 0.f ) ) {
				if ( !turned )
					std::fprintf( stderr, "Fold inversion %u %u %u at %u\n", a, b, c, tick );
				++turned;
			}
			closest = std::min( closest, ratio );
		}
		if ( remove ) {
			auto gpu = static_cast<furrow::Gauge*>( probe.surface.furrowSupport.contents );
			for ( size_t j = 0; j < rows.size(); ++j )
				gpu[j].limitCm = 0;
			const auto* flat = probe.read();
			for ( size_t j = 0; j < rows.size(); ++j ) {
				auto id = rows[j].site;
				omitted = std::max( omitted, simd_distance( prior[j], flat[id].pos.xyz ) );
				expect( simd_distance( flat[id].pos.xyz, raw( id ) ) < .00011f, "Omitted fold still moving",
						tick );
				gpu[j] = rows[j];
			}
		}
		++observed;
		loaded += r.face.gate.x > 0.f;
	}
};
void run() {
	controls();
	Rig rig;
	Verify check( rig );
	rig.attachEyes( check.probe.study );
	rig.attachDress( check.probe.hero.dress );
	rig.attachSettings( check.probe.hero.settings );
	City street;
	street.stream( V3{} );
	const Cast cast;
	for ( unsigned k = 1; k <= 360; ++k ) {
		Perception cue{};
		if ( k > 60 && k < 213 ) {
			cue.target = 101;
			cue.markCm = V3{ 170, -109, 166 };
			cue.interest = .86f;
			if ( k > 109 && k <= 149 )
				cue.loom = ( k - 109 ) / 40.f;
			if ( k > 149 ) {
				cue.serial = 0x21;
				cue.contact = std::max( 0.f, 1.f - ( k - 150 ) * ( 4.5f / 120.f ) );
				cue.press = k < 181 ? 1.f : 0.f;
				cue.impulse = V2{ -.86f, -.42f };
			}
			if ( k == 150 ) {
				auto reserved = cue;
				reserved.serial = 61;
				expect( !reserved.valid(), "Accepted reserved contact class", k );
			}
		}
		expect( cue.valid(), "Invalid facial input", k );
		rig.stepTick( V2{}, false, street, cast, false, false, cue );
		if ( k == 1 || k % 8 == 0 || ( k >= 146 && k <= 185 ) || k == 217 )
			check.submit( rig, k, k == 1 || k == 160 || k == 217, k == 56 || k == 158 || k == 176 );
	}
	std::printf(
		"%u draws, %u active, %zu gauges with %zu normal fans. Errors in cm now %.8f prior %.8f, normal %.8f. "
		"Omission %.7f cm. Open %u gather %u. Minimum signed ratio %.7f, reversed %u unresolved %u\n",
		check.observed, check.loaded, check.prior.size(), check.area.size(), check.maxError, check.lag,
		check.worstNormal, check.omitted, check.opened, check.closed, check.closest, check.turned,
		check.restricted );
	expect( check.loaded && check.opened && check.closed, "No live tension response" );
	expect( !check.turned, "Furrow reversed a triangle" );
	expect( check.omitted > .00018f, "Erased dynamic fold went undetected" );
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			run();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "FurrowTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
