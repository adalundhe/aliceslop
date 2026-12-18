// Real live poses and two isolated joint fixtures, sampled after the
// production Metal submissions. No comparison-take frames or saved input.
// CarbonCore also exports a NumberFormatting struct named FVector.
#define FVector CarbonFormattingVector
#include "tests/SurfaceProbe.hpp"
#undef FVector
#include "Game/Runtime/Observe.hpp"
#include "Game/City/Tape.hpp"
#include "OrraGloveData.h"
#include <array>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <algorithm>

namespace {
using namespace orra;

void require( bool ok, const char* message, unsigned tick = 0 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( tick ) );
}
V3 xyz( FVector p ) {
	return { float( p.X ), float( p.Y ), float( p.Z ) };
}
V3 point( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}

// An independent scalar-weight path. Use SIMD quaternion operations
// rather than the GPU's expanded cross products.
struct Expected {
	V3 p, n;
};
Expected predict( const HandBasis& h, const HandBind& b, const HandDelta* fields, const Vertex& v ) {
	auto a = h.bone[b.a], other = h.bone[b.b];
	float blend = float( b.weight ) / 65535.f;
	float sign = simd_dot( a.q, other.q ) < 0.f ? -1.f : 1.f;
	V4 q = ( 1.f - blend ) * a.q + sign * blend * other.q;
	auto rotation = simd_quaternion( simd_normalize( q ) );
	V4 dual = ( ( 1.f - blend ) * a.d + sign * blend * other.d ) / simd_length( q );
	auto shift = simd_mul( simd_quaternion( dual ), simd_conjugate( rotation ) ).vector.xyz;
	V3 drive{}, angle{};
	for ( unsigned j = b.first; j < b.first + b.count; j++ ) {
		const auto& c = fields[j];
		float u = h.gain[c.channel / 4][c.channel % 4];
		drive += u * V3{ float( c.x ), float( c.y ), float( c.z ) } / 65536.f;
		angle += u * V3{ float( c.rx ), float( c.ry ), float( c.rz ) } / 8192.f;
	}
	V3 normal = v.n.xyz;
	if ( simd_length( angle ) > 1.e-7f )
		normal = simd_act( simd_quaternion( simd_length( angle ), simd_normalize( angle ) ), normal );
	return { shift + simd_act( rotation, v.p.xyz + drive ), simd_normalize( simd_act( rotation, normal ) ) };
}
struct Review {
	SurfaceProbe probe;
	const Nell& hero = probe.hero;
	const GloveMesh& h = hero.hands;
	const Mesh& mesh = hero.mesh;
	std::vector<unsigned> trim, first;
	std::vector<Expected> predicted;
	std::vector<V3> previous, normals;
	float position = 0, direction = 0, past = 0, rigid = 0, joints = 0, seam = 0;
	float omitted = 0, lostSpin = 0, erasedFold = 0, frozen = 0, absentFinger = 0;
	unsigned samples = 0, splits = 0, nail = 0, cuff = 0;
	Review() {
		require( !h.bind.empty() && !h.skin.empty() && h.first + h.bind.size() == mesh.vertices.size(),
				 "Missing hand range" );
		std::vector<unsigned> rows[2];
		for ( int i = 0; i < 2; i++ )
			rows[i].resize( h.sites[i], UINT32_MAX );
		unsigned mountSites = 0;
		first.resize( h.bind.size() );
		predicted.resize( h.bind.size() );
		previous.resize( h.bind.size() );
		normals.resize( h.bind.size() );
		for ( unsigned i = 0; i < h.first; i++ ) {
			const auto& v = mesh.vertices[i];
			if ( v.uv.w == 8 )
				trim.push_back( i );
			if ( v.uv.w == 1 || v.uv.w == 2 ) {
				if ( mountChart( v.uv ) ) {
					require( !gloveChart( v.uv ) && ( v.p.w == 6.f || v.p.w == 7.f ),
							 "Rigid mount reads the hand palette or lost its material" );
					++mountSites;
				} else {
					require( v.uv.z >= -1 && v.p.w != 5 && v.p.w != 9, "Legacy arm inserts survived" );
				}
				cuff += v.p.w == 7;
			}
		}
		// The importer welds equal corners. Verify material keys on each
		// resulting vertex and coverage in the original triangle stream.
		unsigned corners[2]{};
		for ( const auto id : mesh.indices ) {
			const auto& v = mesh.vertices.at( id );
			if ( mountChart( v.uv ) )
				++corners[int( v.uv.w ) - 1];
		}
		require( mountSites == 21156 && corners[0] == 42408 && corners[1] == 54720,
				 "Missing rigid arm mounts" );
		for ( unsigned k = 0; k < h.bind.size(); ++k ) {
			const auto& v = mesh.vertices[h.first + k];
			require( gloveChart( v.uv ) && !mountChart( v.uv ), "Glove key classified as mount" );
			const auto& b = h.bind[k];
			int side = int( v.uv.w ) - 1;
			require( side >= 0 && side <= 1 && v.uv.z == -2.f - float( k ) && b.source < h.sites[side] &&
						 b.a < 21 && b.b < 21 && b.first + b.count <= h.fields.size(),
					 "Wrong glove ID or palette index" );
			auto& row = rows[side][b.source];
			if ( row == UINT32_MAX )
				row = k;
			else
				++splits;
			first[k] = row;
			if ( k < h.skin.size() ) {
				require( v.p.w == 5 || v.p.w == 9, "Leather in the skin run" );
				nail += v.p.w == 9;
				const auto& f = h.skin[k];
				if ( f.inverseLower > 0 )
					require( f.lower >= h.first && f.lower < h.first + h.skin.size() && f.upper >= h.first &&
								 f.upper < h.first + h.skin.size(),
							 "Off-surface neighbour" );
			} else
				require( v.p.w == 6, "Skin outside the chart" );
		}
		for ( const auto& lookup : rows )
			require( std::find( lookup.begin(), lookup.end(), UINT32_MAX ) == lookup.end(),
					 "Unreferenced original site" );
		require( !trim.empty() && cuff > 100 && splits > 200 && nail > 100,
				 "Binding dropped a seam, cuff, nail or trim" );
	}
	void frame( const Rig& rig, unsigned tick, bool cut ) {
		for ( int i = 0; i < 2; ++i )
			for ( int d = 0; d < 5; ++d )
				for ( int j = 0; j < ( d ? 3 : 2 ); ++j ) {
					auto& bone = OrraGlove::Bones[i][d][j + 1];
					float length = simd_distance( rig.digitCm( i, d, j ), rig.digitCm( i, d, j + 1 ) );
					joints = std::max(
						joints, std::abs( length - simd_distance( xyz( bone.Head ), xyz( bone.Tail ) ) ) );
				}
		probe.update( rig, tick, cut );
		auto gpu = probe.read();
		for ( auto id : trim ) {
			auto p = point( rig.carried, mesh.vertices[id].p.xyz );
			rigid = std::max( rigid, simd_distance( p, gpu[id].pos.xyz ) );
		}
		for ( unsigned k = 0; k < h.bind.size(); ++k ) {
			auto& v = mesh.vertices[h.first + k];
			predicted[k] = predict( rig.hands.side[int( v.uv.w ) - 1], h.bind[k], h.fields.data(), v );
		}
		for ( unsigned k = 0; k < h.bind.size(); ++k ) {
			const auto& delivered = gpu[h.first + k];
			auto expect = predicted[k];
			V3 p = delivered.pos.xyz, n = delivered.normal.xyz;
			if ( k < h.skin.size() ) {
				const auto& f = h.skin[k];
				if ( f.inverseLower > 0.f ) {
					auto gather = gloveGather( f, simd_distance( expect.p, predicted[f.lower - h.first].p ),
											   simd_distance( expect.p, predicted[f.upper - h.first].p ) );
					expect.p += gather.shift * expect.n;
				}
			}
			require( std::isfinite( simd_length( p ) + simd_length( n ) + simd_length( delivered.prior ) ),
					 "Nonfinite Metal glove", tick );
			position = std::max( position, simd_distance( p, expect.p ) );
			direction = std::max( direction, simd_distance( n, expect.n ) );
			past = std::max( past, simd_distance( delivered.prior.xyz, cut ? p : previous[k] ) );
			seam = std::max( seam, simd_distance( p, gpu[h.first + first[k]].pos.xyz ) );
			previous[k] = p;
			normals[k] = n;
		}
		++samples;
	}
	void faults() {
		auto gap = [&]( const SurfaceProbe::Sample* data, float& worst, bool spin = false ) {
			for ( unsigned k = 0; k < h.bind.size(); ++k ) {
				const auto& sample = data[h.first + k];
				worst = std::max( worst, spin ? simd_distance( sample.normal.xyz, normals[k] )
											  : simd_distance( sample.pos.xyz, previous[k] ) );
			}
		};
		auto saved = probe.hands;
		auto honest = probe.read();
		std::vector<V3> history;
		history.reserve( h.bind.size() );
		for ( unsigned k = 0; k < h.bind.size(); ++k )
			history.push_back( honest[h.first + k].prior.xyz );
		probe.hands.previous = probe.hands.now;
		auto stale = probe.read();
		for ( unsigned k = 0; k < h.bind.size(); ++k )
			frozen = std::max( frozen, simd_distance( history[k], stale[h.first + k].prior.xyz ) );
		probe.hands = saved;
		for ( auto& s : probe.hands.now.side )
			for ( unsigned i = 1; i < 20; i++ )
				s.bone[i] = s.bone[0];
		gap( probe.read(), absentFinger );
		probe.hands = saved;
		auto& stage = probe.surface;
		auto empty = [&]( size_t size ) {
			auto result = [probe.gpu newBufferWithLength:size options:MTLResourceStorageModeShared];
			require( result != nil, "Empty fault allocation" );
			std::memset( result.contents, 0, size );
			return result;
		};
		auto before = stage.handFields;
		stage.handFields = empty( before.length );
		auto unbound = probe.read();
		gap( unbound, omitted );
		gap( unbound, lostSpin, true );
		stage.handFields = before;
		before = stage.handLines;
		stage.handLines = empty( before.length );
		gap( probe.read(), erasedFold );
		stage.handLines = before;
	}
	void run() {
		Rig r;
		r.attachEyes( probe.study );
		r.attachDress( probe.hero.dress );
		r.attachSettings( probe.hero.settings );
		City city;
		city.stream( V3{} );
		Cast cast;
		cast.load();
		constexpr unsigned ticks[] = { 0, 1, 103, 104, 239, 240, 686, 958, 959, 960, 961 };
		for ( unsigned t = 0; t <= ticks[std::size( ticks ) - 1]; ++t ) {
			if ( t )
				r.stepTick( V2{}, false, city, cast );
			if ( std::binary_search( std::begin( ticks ), std::end( ticks ), t ) )
				frame( r, t, t == 0 || t == 686 );
		}
		// Diagnostic limits, disconnected from all live actions. Choose
		// unequal signed bends so a uniform wrist palette fails on both sides.
		for ( int pass = 0; pass < 2; ++pass ) {
			for ( int i = 0; i < 2; ++i ) {
				HandKey k{};
				for ( int d = 0; d < 5; ++d ) {
					k.base[d] = pass ? .24f + .071f * d : -.31f;
					k.middle[d] = pass ? .63f - .031f * d : -.53f;
					k.tip[d] = pass ? .3f + .041f * d : -.23f;
					k.spread[d] = .22f - .06f * d;
					k.roll[d] = pass ? .51f : 0;
				}
				k.clear = .33f;
				k.oppose = .08f;
				k.cup = pass ? .29f : 0;
				r.hands.side[i] = poseDigits( i, k, r.bones[4 + 3 * i], r.bones[5 + 3 * i] );
			}
			frame( r, 961, pass == 0 );
		}
		faults();
		std::printf(
			"Metal %u poses x %zu hand vertices (%u split, %u nail, %u cuff, %zu rigid). "
			"Position %.6f cm, normal %.7f, history %.6f cm, seam %.6f cm, joint %.6f cm, rigid %.6f cm. "
			"Omitted digits %.5f cm, sparse fields %.6f cm and %.6f normal, fold %.6f cm, frozen %.4f cm.\n",
			samples, h.bind.size(), splits, nail, cuff, trim.size(), position, direction, past, seam, joints,
			rigid, absentFinger, omitted, lostSpin, erasedFold, frozen );
		require( position < .009f && direction < .002f && past < .0002f && seam < .0002f,
				 "Metal hand mismatch" );
		require( rigid < .0002f && joints < .0002f, "Broken digit link or rigid attachment" );
		require( absentFinger > .8f && omitted > .003f && lostSpin > .002f && erasedFold > .00006f &&
					 frozen > .9f,
				 "A missing skin, joint, fold or prior was undetected" );
	}
};
} // namespace
int main() {
	@autoreleasepool {
		try {
			Review review;
			review.run();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "GloveTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
