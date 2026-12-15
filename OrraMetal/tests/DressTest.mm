// Sample the submitted dry character after the carrier, pin pass and
// smoothed normal update. Deliberately drop both histories on draw B.
// CarbonCore exports an unrelated NumberFormatting struct named FVector.
#define FVector CarbonFormattingVector
#include "SurfaceProbe.hpp"
#undef FVector
#include "Observe.hpp"
#include "FacingTest.hpp"
#include "LayerChecks.hpp"
#include "FinishChecks.hpp"
#include "CouchingChecks.hpp"
#include "TrimChecks.hpp"
#include "PickupChecks.hpp"
#include "ThreadChecks.hpp"
#include <string_view>
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
void require( bool x, const char* what ) {
	if ( !x )
		throw std::runtime_error( what );
}
void rejects( auto test, const char* what ) {
	try {
		test();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::runtime_error( what );
}
using S = DressStudy;
struct Review {
	SurfaceProbe gpu;
	const S& dress = *gpu.hero.dress;
	const Mesh& mesh = gpu.hero.mesh;
	using Sample = SurfaceProbe::Sample;
	std::vector<Sample> held;
	std::vector<V4> previous;
	std::vector<unsigned> index;
	struct Stat {
		float shift = 0, change = 0, stretch = 0, fold = 0, normal = 0;
		float minZ = 1.e6f;
		unsigned pins = 0;
	} stats[S::Cuts];
	unsigned shots = 0;
	bool dense = false;
	cordCheck::Report threads;
	trimCheck::Report trim;
	pickupChecks::Report pickups;
	threadChecks::Report direction, preceding;
	unsigned facingChecks = 0, sceneNumber = 0, ablated = 0;
	unsigned peak[3]{};
	float gapMm[3] = { 1, 1, 1 };
	std::vector<unsigned> mounts;
	unsigned flips = 0;
	float mountError = 0;

	float field = 0, prior = 0, strain = 0, pinError = 0;
	void validate() {
		dress.validate( mesh );
		facingTest::pattern();
		cordCheck::swatch();
		threadChecks::negative();
		threadChecks::validate( mesh, static_cast<const Vertex*>( gpu.vertices.contents ) );
		threadChecks::probe( gpu );
		layerChecks::exercise();
		auto rest = [&]( unsigned id ) { return mesh.vertices[id].p.xyz; };
		threadChecks::Report stand;
		stand.inspect( mesh, rest, [&]( unsigned id ) { return mesh.vertices[id].n.xyz; } );
		stand.finish( "bind", 1 );
		trim.prepare( mesh, dress );
		trim.inspect( dress.ties, rest );
		const auto fitted = cordCheck::inspect( mesh, rest, 8 );
		const auto atBind = fitted.total();
		const auto& band = fitted.part[unsigned( nellCouching::Detail::Piping )];
		require( band.samples == 1188 &&
					 std::max( band.outer, band.inner ) <= resources::Couching::Night.data.guardMm,
				 "Insufficient clearance reserve at a band fold" );
		require( atBind.samples == 10340 && !atBind.above && !atBind.below, "Unseated embroidery at rest" );
		require( !facingTest::crossings( mesh, dress.pleatIndex, rest ), "Lining pierces silk at rest" );
		require( dress.woolIndex != SIZE_MAX &&
					 !facingTest::crossings( mesh, dress.pleatIndex, rest, dress.woolIndex ),
				 "Lining pierces wool at rest" );
		auto copy = dress;
		copy.ties.rows.pop_back();
		rejects( [&] { copy.validate( mesh ); }, "missing trim survived" );
		copy.ties = dress.ties;
		copy.ties.rows.front().a = copy.ties.copies.front();
		rejects( [&] { copy.validate( mesh ); }, "circular trim survived" );
		copy.ties = dress.ties;
		copy.layers.contacts.clear();
		rejects( [&] { copy.validate( mesh ); }, "missing support pairs survived" );
		copy.layers = dress.layers;
		copy.fold.join.clear();
		rejects( [&] { copy.validate( mesh ); }, "Missing fold closure survived" );
		copy.fold = dress.fold;
		copy.fold.stops.clear();
		rejects( [&] { copy.validate( mesh ); }, "Missing fold contact survived" );
		copy.fold = dress.fold;
		copy.fold.taps.front().weight += 1.f;
		rejects( [&] { copy.validate( mesh ); }, "Unbalanced fold survived" );
		copy.fold = dress.fold;
		copy.pins[20].ab = 0xffffffffu;
		rejects( [&] { copy.validate( mesh ); }, "invalid chart survived" );
		copy.pins[20] = dress.pins[20];
		copy.pins.pop_back();
		rejects( [&] { copy.validate( mesh ); }, "partial binding survived" );
		rejects(
			[&] {
				Rig r;
				r.attachDress( nullptr );
			},
			"detached rig survived" );
		rejects( [&] { S::fit( gpu.hero.mesh, {}, gpu.hero.samples, gpu.hero.stride ); },
				 "absent material survived" );
		rejects(
			[] {
				ClothFrames f;
				f.update( {}, false );
			},
			"empty history survived" );
		std::vector<unsigned> piece( dress.panel.guide.size(), S::Cuts );
		for ( unsigned i = 0; i < S::Cuts; ++i ) {
			auto& c = dress.cut[i];
			for ( unsigned k = 0; k < c.rows * c.columns; ++k )
				piece.at( k + c.base ) = i;
		}
		std::vector<bool> found( mesh.vertices.size() );
		for ( const auto& p : dress.pins ) {
			unsigned i = piece.at( p.tap( 0 ) );
			index.push_back( i );
			++stats[i].pins;
			found.at( p.site ) = true;
		}
		for ( unsigned i = 0; i < gpu.hero.hands.first; ++i ) {
			const auto& v = mesh.vertices[i];
			if ( mountChart( v.uv ) )
				mounts.push_back( i );
			require( found[i] || v.p.w < 2 || v.p.w > 4, "cloth site without a chart" );
		}
		pickups.prepare( mesh, dress, index );
		pickups.rest( rest );
		finishChecks::placement();
		finishChecks::upload( gpu.hero, static_cast<const Vertex*>( gpu.vertices.contents ), index );
		held.resize( index.size() );
	}
	// The angle between each authored normal and its own welded area
	// survives the transfer. Inspect positions from the final dispatch
	// and use this invariant rather than repeating the shader rotation.
	float normalError = 0;
	size_t bent = 0, checked = 0;
	void verifySkirt( const Sample* submitted ) {
		const auto* rows = static_cast<const SurfaceFan::Row*>( gpu.surface.rows.contents );
		const auto* pairs = static_cast<const SurfaceFan::Pair*>( gpu.surface.pairs.contents );
		const auto hip = gpu.view.now.bones[0];
		const auto axis = [&]( V3 n ) {
			return simd_normalize( simd_mul( hip, simd_make_float4( n, 0.f ) ).xyz );
		};
		for ( size_t i = 0; i < gpu.surface.rowCount; ++i ) {
			const auto& row = rows[i];
			const auto& v = mesh.vertices[row.site];
			if ( v.uv.w != 7.f || row.material < 2 || row.material > 4 )
				continue;
			const auto& site = submitted[row.site];
			V3 sum{};
			for ( unsigned k = row.first; k < row.first + row.count; ++k ) {
				const auto& edge = pairs[k];
				sum += simd_cross( submitted[edge.a].pos.xyz - site.pos.xyz,
								   submitted[edge.b].pos.xyz - site.pos.xyz );
			}
			if ( simd_length( sum ) < row.rest.w * .0002f )
				continue;
			const V3 moved = simd_normalize( sum );
			const V3 bind = axis( row.rest.xyz );
			const float turn = simd_dot( moved, bind );
			if ( turn < -.995f )
				continue;
			float delta = std::abs( simd_dot( site.normal.xyz, moved ) - simd_dot( axis( v.n.xyz ), bind ) );
			require( std::isfinite( delta ), "nonfinite skirt normal" );
			normalError = std::max( normalError, delta );
			++checked;
			if ( turn < .985f )
				++bent;
		}
	}
	void sample( const Rig& r, unsigned tick, bool cut, bool complete = true ) {
		auto state = r.digest();
		auto values = r.clothField();
		gpu.update( r, tick, cut );
		if ( cut )
			previous.assign( values.begin(), values.end() );
		require( clothStamp( gpu.cloth ) == clothStamp( values ), "history stamp" );
		auto before = gpu.read();
		const bool history =
			tick == 0 || tick == 31 || tick == 102 || tick == 103 || tick == 109 || tick == 172 || tick == 443;
		if ( history || dense ) {
			for ( bool past : { false, true } ) {
				if ( past && !history )
					continue;
				auto point = [&]( unsigned id ) { return past ? before[id].prior.xyz : before[id].pos.xyz; };
				pickups.checkEdge( point );
				if ( history ) {
					// The prior buffer carries positions only. Its independent
					// geometric normal comes from the actual previous triangle.
					if ( past )
						preceding.inspect( mesh, point, []( unsigned ) { return V3{}; } );
					else
						direction.inspect( mesh, point, [&]( unsigned id ) { return before[id].normal.xyz; } );
					trim.inspect( dress.ties, point );
					pickups.inspect( point );
					auto actual = cordCheck::inspect( mesh, point );
					auto gap = actual.total();
					threads.merge( actual );
					if ( gap.above || gap.below )
						std::fprintf( stderr, "Thread route %u tick %u %s high %u/%u buried. %.4f / %.4f mm\n",
									  sceneNumber, tick, past ? "prior" : "now", gap.above, gap.below,
									  gap.outer, gap.inner );
				}
				for ( unsigned kind = 0; kind < 3; ++kind ) {
					float mm = 0;
					auto count = facingTest::crossings( mesh, dress.pleatIndex, point,
														kind ? dress.woolIndex : SIZE_MAX, kind == 2, &mm );
					if ( count > peak[kind] || !( mm > 0 ) ) {
						std::fprintf( stderr, "Garment %s %u pairs, gap %.6f mm at route %u tick %u %s\n",
									  kind == 0	  ? "return/silk"
									  : kind == 1 ? "return/wool"
												  : "silk/wool",
									  count, mm, sceneNumber, tick, past ? "prior" : "now" );
					}
					peak[kind] = std::max( peak[kind], count );
					gapMm[kind] = std::min( gapMm[kind], mm );
				}
				++facingChecks;
			}
		}
		if ( !complete ) {
			previous.assign( values.begin(), values.end() );
			require( r.digest() == state, "intermediate draw drove simulation" );
			return;
		}
		if ( tick == 31 || tick == 109 || tick == 172 || tick == 443 )
			verifySkirt( before );
		for ( auto id : mounts ) {
			const auto& v = mesh.vertices[id];
			auto q = simd_mul( r.bones[v.uv.w == 1 ? 4 : 7], simd_make_float4( v.p.xyz, 1.f ) ).xyz;
			mountError = std::max( mountError, simd_distance( q, before[id].pos.xyz ) );
		}
		for ( unsigned i = 0; i < index.size(); ++i )
			held[i] = before[dress.pins[i].site];
		auto saved = gpu.cloth;
		for ( auto& p : gpu.cloth.data )
			p = {};
		auto erased = gpu.read();
		if ( !tick ) {
			auto without = [&]( unsigned id ) { return erased[id].pos.xyz; };
			const auto cuts = facingTest::crossings( mesh, dress.pleatIndex, without, dress.woolIndex, true );
			require( cuts > 0, "Removing the real support had no effect on the unseated outer pleat" );
			ablated += cuts;
		}
		gpu.cloth = std::move( saved );
		trim.compare( dress, held, erased, values, previous );
		for ( unsigned i = 0; i < index.size(); ++i ) {
			const auto& p = dress.pins[i];
			auto& st = stats[index[i]];
			auto now = p.read( values ), prev = p.read( previous );
			const auto& a = held[i];
			const auto& b = erased[p.site];
			V3 d = a.pos.xyz - b.pos.xyz;
			V3 e = a.prior.xyz - b.prior.xyz;
			require( std::isfinite( simd_length( d ) + simd_length( e ) + a.normal.w + now.w +
									simd_length( a.normal.xyz ) ),
					 "nonfinite output" );
			if ( trim.sewn( i ) )
				trim.check( i, d - now.xyz, e - prev.xyz );
			else {
				field = std::max( field, simd_distance( d, now.xyz ) );
				prior = std::max( prior, simd_distance( e, prev.xyz ) );
			}
			strain = std::max( strain, std::abs( a.normal.w - 1.f - now.w ) );
			st.minZ = std::min( st.minZ, float( a.pos.z ) );
			st.shift = std::max( st.shift, simd_length( d ) );
			st.change = std::max( st.change, simd_distance( d, e ) );
			if ( simd_dot( a.normal.xyz, b.normal.xyz ) < 0.f && flips++ < 25 ) {
				const auto& v = mesh.vertices[p.site];
				std::printf( "Flip %u tick %u pin %u rest %.4f %.4f %.4f row %.0f dot %.4f\n", index[i], tick,
							 p.site, v.p.x, v.p.y, v.p.z, v.uv.z, simd_dot( a.normal.xyz, b.normal.xyz ) );
			}
			st.normal = std::max( st.normal, simd_distance( a.normal.xyz, b.normal.xyz ) );
			st.stretch = std::max( st.stretch, float( now.w ) );
			st.fold = std::max( st.fold, -float( now.w ) );
			if ( cut )
				require( simd_distance( a.pos.xyz, a.prior.xyz ) < .00008f, "fabric failed cut" );
		}
		previous.assign( values.begin(), values.end() );
		++shots;
		require( r.digest() == state, "draw drove simulation" );
	}
	void run( bool everyPose ) {
		dense = everyPose;
		validate();
		City city;
		city.stream( V3{} );
		Cast cast;
		cast.load();
		Procession game;
		game.load();
		constexpr float dt = SimulationTick;
		for ( int scene = 0; scene < 2; ++scene ) {
			sceneNumber = unsigned( scene );
			Rig r;
			r.attachEyes( gpu.study );
			r.attachDress( gpu.hero.dress );
			r.attachSettings( gpu.hero.settings );
			gpu.attachContact( r );
			game.review( scene == 0 ? -1 : 21 );
			game.step( 0, r.position );
			cast.step( 0, r.position, city );
			game.RegisterContact( cast );
			sample( r, 0, true );
			for ( unsigned t = 1; t <= ( scene == 0 ? 962u : 592u ); ++t ) {
				V2 wish{};
				if ( !scene && t > 30 && t < 172 )
					wish = t < 87 ? V2{ 1, 0 } : t < 114 ? V2{ .55f, -.85f } : V2{ 0, -1 };
				const auto cue = scene ? perceive( r, city, cast, game ) : Perception{};
				r.stepTick( wish, !scene && t < 158, city, cast, !scene && t == 73, false, cue );
				game.step( dt, r.position, receiver( r, r.parryTarget() ) );
				cast.step( dt, r.position, city );
				game.RegisterContact( cast );
				auto f = r.clothField();
				require( f.size() == dress.panel.guide.size(), "missing live panel" );
				pickups.checkField( dress, f );
				for ( size_t k = 0; k < f.size(); ++k ) {
					auto& g = dress.panel.guide[k];
					float dist = simd_length( f[k].xyz );
					require( std::isfinite( dist + f[k].w ), "nonfinite state" );
					pinError = std::max( pinError, dist - 100.f * g.freeM );
				}
				if ( t == 1 || t == 30 || t == 31 || t == 72 || t == 73 || t == 74 || t == 87 || t == 102 ||
					 t == 103 || t == 109 || t == 110 || t == 125 || t == 151 || t == 171 || t == 172 ||
					 t == 220 || t == 221 || t == 230 || t == 342 || t == 441 || t == 443 || t == 446 ||
					 t == 526 || t == 527 || t == 552 || t == 589 || t == 959 || t == 960 || t == 961 )
					sample( r, t, t == 151 );
				else if ( dense )
					sample( r, t, false, false );
			}
		}
		std::printf(
			"Metal cloth %zu pins x %u poses. Position %.7f cm previous %.7f strain %.7f cap excess %.7f cm\n",
			index.size(), shots, field, prior, strain, pinError );
		for ( unsigned i = 0; i < S::Cuts; ++i ) {
			auto& a = stats[i];
			std::printf( "%2u material %d %6u sites, %.4f cm, change %.4f, strain -%.4f +%.4f, normal %.5f, "
						 "low %.3f cm\n",
						 i, int( dress.cut[i].material ), a.pins, a.shift, a.change, a.fold, a.stretch,
						 a.normal, a.minZ );
		}
		std::printf( "Mounts %zu worst %.7f cm. %u normal flips\n", mounts.size(), mountError, flips );
		std::printf( "Final skirt normals %zu checked, %zu bends above ten degrees, max cosine error %.7f\n",
					 checked, bent, normalError );
		std::printf( "Final garment %u histories. Return/silk, return/wool, silk/wool peak %u/%u/%u pairs. "
					 "Minimum gap %.5f/%.5f/%.5f mm capped at 1. Erased %u pairs.\n",
					 facingChecks, peak[0], peak[1], peak[2], gapMm[0], gapMm[1], gapMm[2], ablated );
		threads.print();
		trim.finish( shots );
		pickups.finish();
		direction.finish( "current", 14 );
		preceding.finish( "previous", 14 );
		const auto stitch = threads.total();
		require( stitch.samples == 28 * 7788 && !stitch.above && !stitch.below,
				 "Final facing lost or swallowed thread" );
		require( facingChecks == ( dense ? 1570u : 28u ), "Missing prior or present silk facing" );
		for ( unsigned i = 0; i < 3; ++i )
			require( !peak[i] && gapMm[i] > 0, "Submitted garment layers meet or cross" );
		require( checked > 1000 && bent > 100 && normalError < .0005f,
				 "Skirt inclination lost after final fan" );
		require( flips == 0, "Fabric folded through its support normal" );
		require( mounts.size() > 20000 && mountError < .00005f, "Rigid trim missed correction" );
		require( field < .00003f && prior < .00003f && strain < .00001f && pinError < .0001f,
				 "cloth history or attachment out of bounds" );
		for ( const auto& a : stats ) {
			require( a.shift > .0001f && a.change > .0001f && a.normal > .00001f,
					 "dead textile or surface normal" );
			require( a.minZ >= -.01f, "cloth below ground" );
		}
	}
};
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			bool dense = argc == 2 && std::string_view( argv[1] ) == "--layers";
			require( argc == 1 || dense, "Usage DressTest [--layers]" );
			Review review;
			review.run( dense );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "DressTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
