// Sample the submitted dry character after the carrier, pin pass and
// smoothed normal update. Deliberately drop both histories on draw B.
// CarbonCore exports an unrelated NumberFormatting struct named FVector.
#define FVector CarbonFormattingVector
#include "tests/SurfaceProbe.hpp"
#undef FVector
#include "Game/Runtime/Observe.hpp"
#include "tests/FacingTest.hpp"
#include "tests/LayerChecks.hpp"
#include "tests/FinishChecks.hpp"
#include "tests/CouchingChecks.hpp"
#include "tests/TrimChecks.hpp"
#include "tests/PickupChecks.hpp"
#include "tests/ThreadChecks.hpp"
#include "tests/PressureCheck.hpp"
#include <string_view>
#include <cstdio>
#include <stdexcept>
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "tests/ReachChecks.hpp"
#include "tests/LegWitness.hpp"
#include "tests/HemWitness.hpp"
#include "tests/BootScreen.hpp"
#include "tests/DropWitness.hpp"
#include "tests/KneeSeat.hpp"
#include "tests/ClothSupportChecks.hpp"
#include "tests/UpperCheck.hpp"
#include "Game/City/Tape.hpp"
#include "Engine/Core/SimulationTime.hpp"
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
		pressureCheck::exercise();
		pressureCheck::attachments( dress, mesh );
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
		copy.woolEdge = {};
		rejects( [&] { copy.validate( mesh ); }, "Missing fitted wool edge survived" );
		copy.woolEdge = dress.woolEdge;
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
	// Private witness. Consume the original player controls at their authored
	// delivery times. Positions in SurfaceProbe are actor-local and in cm.
	void folded( bool flight = false, const char* cutPath = nullptr ) {
		struct Camera {
			float yaw = 0, pitch = .128f, zoom = 1;
			bool portrait = false;
			void answer() { throw std::logic_error( "Unexpected answer on lower-body route" ); }
			void reviewMark( uint16_t ) { throw std::logic_error( "Unexpected cut on lower-body route" ); }
			void setPortrait( bool ) {
				throw std::logic_error( "Unexpected orbit change on lower-body route" );
			}
		} camera;
		struct Readout {
			float low = 10000, before = 10000, carrier = 10000, pivot = 10000;
			float spread = 0;
			unsigned count = 0, below = 0, site = 0, earlier = 0;
			V3 point{};
		};
		validate();
		City city;
		city.stream( V3{} );
		Cast cast;
		cast.load();
		Procession game;
		game.load();
		Rig r;
		r.attachEyes( gpu.study );
		r.attachDress( gpu.hero.dress );
		r.attachSettings( gpu.hero.settings );
		gpu.attachContact( r );
		game.review( -1 );
		game.step( 0, r.position );
		cast.step( 0, r.position, city );
		game.RegisterContact( cast );
		PlayerRoute plan( flight ? "footwork" : "crouch" );
		auto expected = flight ? PlayerRoute::Move::Footwork : PlayerRoute::Move::Low;
		require( plan.plan.mark == StartMark::Street && plan.plan.test == expected, "Expected street route" );
		Controls controls;
		plan.enqueue( controls );
		gpu.update( r, 0, true );
		uint64_t cursor = 0;
		unsigned misses = 0, samples = 0, crouching = 0, stepping = 0;
		reachChecks::Check reach;
		reach.setup( dress );
		reachChecks::UpperCheck toe;
		toe.fit( mesh );
		reachChecks::LegWitness legs;
		legs.bind( mesh );
		reachChecks::HemWitness hem;
		hem.bind( mesh, dress, index );
		reachChecks::BootScreen boots;
		boots.bind( mesh );
		reachChecks::DropWitness drop;
		drop.bind( boots, mesh );
		reachChecks::KneeSeat knees;
		knees.bind( mesh );
		knees.capture( cutPath );
		reachChecks::SupportCheck pressure;
		pressure.controls();
		pressureCheck::Travel travel( dress );
		travel.observe( r );
		boots.follow( r, city, camera, true );
		float previousPlane = r.supportZ() - r.position.z;
		auto submit = [&]( unsigned t, float plane ) {
			const auto* live = gpu.read();
			hem.check( live );
			toe.see( live, gpu.view );
			reachChecks::UpperCheck::Sample contact{ dress.reach.forefeet( gpu.view.now.bones ) };
			reachChecks::UpperCheck::Sample priorContact{ dress.reach.forefeet( gpu.view.prev.bones ) };
			knees.inspect( t, live, false, mesh, gpu );
			if ( t )
				knees.inspect( t, live, true, mesh, gpu );
			boots.observe( t, live, false );
			if ( t )
				boots.observe( t, live, true );
			drop.observe( t, false, mesh, live, gpu.view.now );
			if ( t )
				drop.observe( t, true, mesh, live, gpu.view.prev );
			// Projected frames already queued on the real surface, before
			// neutralising the fine field for the existing negative control.
			if ( !t ) {
				for ( unsigned j = 0; j <= 180; ++j ) {
					std::printf( "ShinCut %u", j );
					for ( unsigned c = 0; c < 16; ++c )
						std::printf( " %.9g", dress.reach.shin.lining( c, .5f * j ).value_or( -1.f ) );
					std::printf( "\n" );
				}
			}
			auto trace = [&]( bool past ) {
				const auto& frame = past ? gpu.view.prev : gpu.view.now;
				const auto& support = past ? gpu.neck.prev : gpu.neck.now;
				std::printf( "ShinPose %u %u %.9g", t, unsigned( past ), past ? previousPlane : plane );
				auto point = []( V3 p ) { std::printf( " %.9g %.9g %.9g", p.x, p.y, p.z ); };
				for ( unsigned id : { 0u, 9u, 10u, 11u, 12u, 13u, 14u } )
					for ( const auto& col : frame.bones[id].columns )
						point( col.xyz );
				for ( unsigned i = 0; i < 48; ++i )
					point( support.skirt[i].xyz );
				std::printf( "\n" );
				if ( cutPath ) {
					std::printf( "CutPads %u %u", t, unsigned( past ) );
					for ( const auto& site : support.skirt )
						std::printf( " %.9g", site.w );
					std::printf( "\n" );
				}
			};
			trace( false );
			trace( true );
			auto nowShoe = legs.inspect( gpu.view.now, live, plane, false );
			auto oldShoe = legs.inspect( gpu.view.prev, live, previousPlane, true );
			for ( unsigned i = 0; i < index.size(); ++i )
				if ( index[i] >= S::Skirt )
					held[i] = live[dress.pins[i].site];
			const auto saved = gpu.cloth;
			for ( auto& b : gpu.cloth.data )
				b = {};
			const auto* carrier = gpu.read();
			gpu.cloth = saved;
			pressure.observe( t, mesh, dress, gpu, carrier );
			Readout rows[S::Cuts]{};
			reachChecks::Check::Heights current, past;
			for ( unsigned i = 0; i < index.size(); ++i ) {
				if ( index[i] < S::Skirt )
					continue;
				const unsigned id = dress.pins[i].site;
				const V3 point = mesh.vertices[id].p.xyz;
				auto& row = rows[index[i]];
				auto z = float( held[i].pos.z ) - plane;
				auto prev = float( held[i].prior.z ) - previousPlane;
				auto coarse = float( carrier[id].pos.z ) - plane;
				if ( index[i] == S::Under ) {
					nowShoe.cotton( id, held[i].pos.xyz, carrier[id].pos.xyz, plane );
					oldShoe.cotton( id, held[i].prior.xyz, carrier[id].prior.xyz, previousPlane );
				}
				contact.observe( held[i].pos.xyz, carrier[id].pos.xyz );
				priorContact.observe( held[i].prior.xyz, carrier[id].prior.xyz );
				current.see( point, z, coarse );
				past.see( point, prev, float( carrier[id].prior.z ) - previousPlane );
				auto rigid = simd_mul( r.bones[0], simd_make_float4( point, 1.f ) );
				require( std::isfinite( z + prev + coarse + rigid.z ), "Missing folded surface" );
				if ( z < row.low ) {
					row.point = point;
					row.site = id;
					row.low = z;
				}
				++row.count;
				row.below += unsigned( z < -.01f );
				row.earlier += unsigned( prev < -.01f );
				row.before = std::min( row.before, prev );
				row.carrier = std::min( row.carrier, coarse );
				row.pivot = std::min( row.pivot, float( rigid.z ) - plane );
				row.spread = std::max( row.spread, simd_distance( held[i].pos.xyz, carrier[id].pos.xyz ) );
			}
			contact.report( t, false );
			if ( t )
				priorContact.report( t, true );
			legs.report( t, nowShoe, false );
			legs.report( t, oldShoe, true );
			reach.compare( t, dress, gpu, false, current, plane );
			reach.compare( t, dress, gpu, true, past, previousPlane );
			auto hip = simd_mul( r.bones[0], V4{ 0, 0, 86, 1 } );
			std::printf( "Seat %u hip %.4f floor %.4f ground %.4f\n", t, hip.z, plane,
						 r.bodyLevelCm() - r.position.z );
			for ( unsigned k = S::Skirt; k < S::Cuts; ++k ) {
				const auto& v = rows[k];
				require( v.count > 0, "Missing lower cut" );
				misses += v.below + v.earlier;
				std::printf( "Low %u cut %u below %u %u of %u min %.5f prior %.5f coarse %.5f seat %.5f "
							 "maxdelta %.5f site %u at %.3f %.3f %.3f\n",
							 t, k, v.below, v.earlier, v.count, v.low, v.before, v.carrier, v.pivot, v.spread,
							 v.site, v.point.x, v.point.y, v.point.z );
			}
			++samples;
		};
		hem.step( r, 0, previousPlane );
		submit( 0, previousPlane );
		for ( int frame = 1; frame <= plan.frames(); ++frame ) {
			const auto due = controls.due( double( frame ) / 60., cursor );
			while ( cursor < due ) {
				const auto input = controls.consume( cursor, camera );
				auto wish = worldWish( 0.f, input.forward, input.side );
				if ( simd_length_squared( wish ) > 1.f )
					wish = simd_normalize( wish );
				const auto sight = perceive( r, city, cast, game );
				r.stepTick( wish, input.sprint, city, cast, input.jump, input.dash, sight, input.parry,
							input.intent );
				game.step( SimulationTick, r.position, receiver( r, r.parryTarget() ) );
				cast.step( SimulationTick, r.position, city );
				game.RegisterContact( cast );
				stepping += unsigned( ( r.actions() & PlayerIntent::bit( ActionKey::Step ) ) != 0 );
				crouching += unsigned( ( r.actions() & PlayerIntent::bit( ActionKey::Crouch ) ) != 0 );
				++cursor;
				travel.observe( r );
				gpu.update( r, unsigned( cursor ), false );
				const float plane = r.supportZ() - r.position.z;
				boots.follow( r, city, camera );
				const bool edge = hem.step( r, unsigned( cursor ), plane );
				const bool low = !flight && ( cursor == 54 || cursor == 653 ||
											  ( cursor % 12 == 0 && ( ( cursor >= 54 && cursor <= 132 ) ||
																	  ( cursor >= 648 && cursor <= 732 ) ) ) );
				// Inspect the inward and outward passes of both lower legs.
				const bool crossed =
					flight && ( ( cursor >= 110 && cursor <= 119 ) || ( cursor >= 285 && cursor <= 294 ) );
				if ( legs.needs( r, plane ) || cursor % 48 == 0 || low || edge || crossed ||
					 cursor == uint64_t( plan.plan.seconds ) * SimulationHz )
					submit( unsigned( cursor ), plane );
				previousPlane = plane;
			}
		}
		if ( flight ) {
			std::printf( "Bound %u poses, %u committed step, %u below now and prior\n", samples, stepping,
						 misses );
			require( cursor == uint64_t( plan.plan.seconds ) * SimulationHz && samples && stepping,
					 "Missing step control or incomplete pose evidence" );
		} else {
			std::printf( "Folded %u poses, %u committed low, %u below now and prior\n", samples, crouching,
						 misses );
			require( cursor == uint64_t( plan.plan.seconds ) * SimulationHz && samples && crouching,
					 "Missing crouch control or incomplete pose evidence" );
			legs.finish();
		}
		travel.report();
		require( travel.errorCm < .0001f, "Footwork or low cloth out of bounds" );
		knees.finish();
		pressure.finish( !flight );
		hem.finish( flight );
		reach.finish();
		toe.finish();
		std::fflush( stdout );
		require( misses == 0, "Folded garment below support" );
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
			pressureCheck::Travel travel( dress );
			travel.observe( r );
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
				travel.observe( r );
				if ( t == 1 || t == 30 || t == 31 || t == 72 || t == 73 || t == 74 || t == 87 || t == 102 ||
					 t == 103 || t == 109 || t == 110 || t == 125 || t == 151 || t == 171 || t == 172 ||
					 t == 220 || t == 221 || t == 230 || t == 342 || t == 441 || t == 443 || t == 446 ||
					 t == 526 || t == 527 || t == 552 || t == 589 || t == 959 || t == 960 || t == 961 )
					sample( r, t, t == 151 );
				else if ( dense )
					sample( r, t, false, false );
			}
			travel.report();
			pinError = std::max( pinError, travel.errorCm );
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
			const bool record = argc == 4 && std::string_view( argv[2] ) == "--cuts";
			if ( ( argc == 2 || record ) &&
				 ( std::string_view( argv[1] ) == "--folded" || std::string_view( argv[1] ) == "--bound" ) ) {
				Review review;
				review.folded( std::string_view( argv[1] ) == "--bound", record ? argv[3] : nullptr );
				return 0;
			}
			bool dense = argc == 2 && std::string_view( argv[1] ) == "--layers";
			require( argc == 1 || dense,
					 "Usage DressTest [--layers | (--folded | --bound) [--cuts new-file]]" );
			Review review;
			review.run( dense );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "DressTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
