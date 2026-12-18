// Hold the rig fixed between submissions. The control has the same live
// motion, environment, guides and skin, with just the hand input removed
// from an independent temple simulation. This executable has no save path.
#include "tests/SurfaceProbe.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Nell/TempleMotion.hpp"
#include "Game/Characters/Nell/StrandHistory.hpp"
#include "tests/TouchVisibility.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <bit>
#include <cstdio>
#include <cstring>
#include <span>
#include <unordered_map>
#include <string_view>

namespace orra::touchTest {
struct Edge {
	V4 clip, prior, tangent, color, attributes;
};
struct Buffer {
	id<MTLBuffer> data = nil;
	void size( id<MTLDevice> gpu, size_t bytes ) {
		require( bytes != 0, "Missing brush data" );
		if ( !data || data.length < bytes )
			data = [gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		require( data, "Cannot prepare brush test" );
	}
	template <class A> void send( id<MTLDevice> gpu, const A& a ) {
		const auto bytes = sizeof( a.front() ) * a.size();
		size( gpu, bytes );
		std::memcpy( data.contents, a.data(), bytes );
	}
};

struct Portrait {
	static void match( View& view, unsigned frame, bool cut ) {
		auto& p = view.now;
		constexpr float yaw = 3.141592654f - .01f + .065f, tilt = .048f, mm = 96.f;
		const V3 target = point( p.bones[2], V3{ 6.16f, 0, 154.92f } ) - V3{ 0, 0, 3 };
		V3 f = simd_normalize(
			V3{ std::cos( tilt ) * std::cos( yaw ), std::cos( tilt ) * std::sin( yaw ), -std::sin( tilt ) } );
		V3 eye = target - f * 152.f, x = simd_normalize( simd_cross( V3{ 0, 0, 1 }, f ) ),
		   z = simd_cross( f, x );
		auto row = [&]( V3 d ) { return simd_make_float4( d, -simd_dot( eye, d ) ); };
		auto camera = simd_transpose( simd_matrix( row( x ), row( z ), row( f ), V4{ 0, 0, 0, 1 } ) );
		constexpr V2 phase[] = { { 0, -.1667f },	  { -.25f, .1667f }, { .25f, -.389f },
								 { -.375f, -.0556f }, { .125f, .2778f }, { -.125f, -.2778f },
								 { .375f, .0556f },	  { -.4375f, .389f } };
		auto jitter = phase[frame % 8] * V2{ 2.f / width, 2.f / height };
		constexpr float q = -2.f / ( 100000.f - 2.f );
		p.clip = simd_mul( simd_matrix( V4{ mm / 18.f, 0, 0, 0 }, V4{ 0, mm / 18.f * width / height, 0, 0 },
										V4{ jitter.x, jitter.y, q, 1 }, V4{ 0, 0, -100000.f * q, 0 } ),
						   camera );
		p.eyes = simd_make_float4( eye, width * mm / 36.f );
		if ( cut )
			view.prev = p;
		std::fill_n( view.radius, 8, 1.f );
		std::fill_n( view.priorRadius, 8, 1.f );
	}
};

struct Ribbon {
	V3 live, empty, prior;
	V3 edge[2];
	float alpha;
};
struct Range {
	unsigned first, last, owner, bank;
	bool linked;
};
struct Band {
	std::vector<uint32_t> vertex;
	std::vector<Range> runs;
};
struct Ribbons {
	SurfaceProbe model;
	std::shared_ptr<const StrandStudy> study;
	std::vector<FibreKnot> knots;
	std::vector<unsigned> original;
	unsigned paths = 0;
	std::array<Band, RibbonModes> bands;
	id<MTLComputePipelineState> pipeline[RibbonModes];
	Buffer fixed[3], previous, current, selection, output;
	StrandHistory history;
	TempleFrames contact{}, control{};

	void prepare() {
		Groom g;
		g.load( model.hero.mesh );
		g.validateLinks();
		study = g.study;
		std::vector<FibreKnot> source( g.knots.size() );
		auto dyes = g.pack( source );
		std::vector<uint32_t> keys, owner( source.size() );
		for ( unsigned i = 0; i < source.size(); ++i ) {
			if ( g.knots[i].t.w == 0.f )
				++paths;
			owner[i] = paths - 1;
		}
		require( paths == g.paths.size(), "Missing strand identity" );
		// Full-density portrait. Keep *every* submitted edge crossing the
		// near-hand half of the head, including no-link and zero-bank runs.
		// This is an anatomical bound in skull cm, not a screenshot crop.
		constexpr Bounds region{ { -6.f, -23.f, 139.f }, { 15.f, -1.f, 166.f } };
		size_t expected = 0;
		auto push = [&]( Band& set, unsigned i ) {
			unsigned slot = unsigned( knots.size() );
			set.vertex.push_back( 2 * slot );
			set.vertex.push_back( 2 * slot + 1 );
			knots.push_back( source[i] );
			keys.push_back( g.links[i] );
			original.push_back( i );
		};
		g.layout.visit( 0, true, [&]( RibbonMotion motion, unsigned first, unsigned count ) {
			require( count % 6 == 0, "Truncated strand band" );
			auto& set = bands[motion];
			unsigned last = UINT32_MAX;
			for ( unsigned j = first; j < first + count; j += 6 ) {
				unsigned a = g.indices[j] / 2, b = g.indices[j + 1] / 2;
				require( b == a + 1 && owner[b] == owner[a], "Broken strand adjacency" );
				++expected;
				Bounds span{ simd_min( source[a].p.xyz, source[b].p.xyz ),
							 simd_max( source[a].p.xyz, source[b].p.xyz ) };
				if ( span.squared( region ) > 0 )
					continue;
				if ( last != a ) {
					set.runs.push_back(
						{ unsigned( knots.size() ), 0, owner[a], g.paths[owner[a]].bank, false } );
					push( set, a );
				}
				push( set, b );
				set.runs.back().linked |= ( g.links[a] || g.links[b] );
				set.runs.back().last = unsigned( knots.size() );
				last = b;
			}
		} );
		require( expected + paths == source.size(), "Incomplete full density draw list" );
		auto gpu = model.gpu;
		fixed[0].send( gpu, knots );
		fixed[1].send( gpu, dyes );
		fixed[2].send( gpu, keys );
		NSError* problem = nil;
		auto library = [gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
										error:&problem];
		require( library, "No Metal brush library" );
		for ( unsigned i = 0; i < RibbonModes; ++i ) {
			auto constants = [MTLFunctionConstantValues new];
			[constants setConstantValue:&i type:MTLDataTypeUInt atIndex:0];
			auto fn = [library newFunctionWithName:@"sampleFibre" constantValues:constants error:&problem];
			require( fn, problem ? problem.localizedDescription.UTF8String : "No ribbon probe" );
			pipeline[i] = [gpu newComputePipelineStateWithFunction:fn error:&problem];
			require( pipeline[i], problem ? problem.localizedDescription.UTF8String : "Missing ribbon mode" );
			std::printf( "Band %u runs %zu knots %zu\n", i, bands[i].runs.size(), bands[i].vertex.size() / 2 );
		}
		std::printf( "Brush skull window %zu/%zu source knots, %u identities\n", knots.size(), source.size(),
					 paths );
	}
	const Edge* dispatch( std::span<const unsigned> ids, unsigned band, const TempleFrames& frames ) {
		const bool loaded = crownActive( frames.now.support ) || crownActive( frames.prev.support );
		const auto mode = band == RibbonSupport && !loaded ? unsigned( RibbonRear ) : band;
		auto& v = model.view;
		selection.send( model.gpu, ids );
		output.size( model.gpu, ids.size() * sizeof( Edge ) );
		auto cmd = [model.queue commandBuffer];
		auto e = [cmd computeCommandEncoder];
		[e setComputePipelineState:pipeline[mode]];
		[e setBuffer:fixed[0].data offset:0 atIndex:0];
		[e setBytes:&v length:sizeof( v ) atIndex:1];
		[e setBuffer:fixed[1].data offset:0 atIndex:2];
		[e setBytes:static_cast<const TemplePose*>( &frames.now ) length:sizeof( TemplePose ) atIndex:3];
		[e setBuffer:fixed[2].data offset:0 atIndex:4];
		[e setBytes:static_cast<const TemplePose*>( &frames.prev ) length:sizeof( TemplePose ) atIndex:5];
		[e setBytes:&frames.now.support length:sizeof( CrownPair ) atIndex:6];
		[e setBytes:&frames.prev.support length:sizeof( CrownPair ) atIndex:7];
		[e setBuffer:current.data offset:0 atIndex:8];
		[e setBuffer:previous.data offset:0 atIndex:9];
		[e setBuffer:selection.data offset:0 atIndex:10];
		[e setBuffer:output.data offset:0 atIndex:11];
		[e dispatchThreads:MTLSizeMake( ids.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[e endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted,
				 cmd.error ? cmd.error.localizedDescription.UTF8String : "Incomplete brush samples" );
		return static_cast<const Edge*>( output.data.contents );
	}

	void sample( const Rig& rig, const TempleState& empty, unsigned frame, bool cut,
				 std::vector<Ribbon>& result ) {
		model.update( rig, 2 * frame, cut );
		Portrait::match( model.view, frame, cut );
		auto update = [&]( TempleFrames& target, const TempleState& pose ) {
			target.prev = cut ? pose : target.now;
			target.now = pose;
		};
		update( contact, rig.temple );
		update( control, empty );
		history.update( rig.strandFrames(), cut );
		current.send( model.gpu, history.current() );
		previous.send( model.gpu, history.previous() );
		result.resize( knots.size() );
		auto inverse = []( const Pose& p ) { return simd_inverse( simd_mul( p.clip, p.bones[2] ) ); };
		auto now = inverse( model.view.now ), past = inverse( model.view.prev );
		auto middle = []( M4 m, V4 a, V4 b ) -> V3 {
			V4 p = simd_mul( m, .5f * ( a + b ) );
			return p.xyz / p.w;
		};
		constexpr size_t batch = 2 * 131072;
		for ( unsigned i = 0; i < RibbonModes; ++i ) {
			std::span<const unsigned> all = bands[i].vertex;
			for ( size_t start = 0; start < all.size(); start += batch )
				@autoreleasepool {
					auto ids = all.subspan( start, std::min( batch, all.size() - start ) );
					auto actual = dispatch( ids, i, contact );
					for ( size_t j = 0; j < ids.size(); j += 2 ) {
						auto& r = result[ids[j] / 2];
						const auto& a = actual[j];
						const auto& b = actual[j + 1];
						r.live = middle( now, a.clip, b.clip );
						r.prior = middle( past, a.prior, b.prior );
						r.edge[0] = screen( a.clip );
						r.edge[1] = screen( b.clip );
						r.alpha = .5f * ( a.attributes.x + b.attributes.x );
					}
					auto blank = dispatch( ids, i, control );
					for ( size_t j = 0; j < ids.size(); j += 2 ) {
						auto& r = result[ids[j] / 2];
						r.empty = middle( now, blank[j].clip, blank[j + 1].clip );
						require( std::isfinite( simd_length_squared( r.live ) + simd_length_squared( r.prior ) +
												simd_length_squared( r.empty ) + r.alpha ),
								 "Invalid final hair site" );
					}
				}
		}
	}
};

struct Skin {
	using Sample = SurfaceProbe::Sample;
	std::array<Surface, 5> digit;
	std::array<Surface, 2> head;
	std::array<float, 2> gap{ 50.f, 50.f };
	std::array<unsigned, 2> piercing{};
	M4 clip;
	std::vector<V3> screenPoint, skull;
	std::vector<int> finger;
	std::unique_ptr<Visibility> image;
	Skin( const SurfaceProbe& mesh, const Sample* sites ) {
		const auto& actor = mesh.hero.mesh;
		const auto& glove = mesh.hero.hands;
		const auto& p = mesh.view.now;
		const auto toHead = simd_inverse( p.bones[2] ), priorHead = simd_inverse( mesh.view.prev.bones[2] );
		clip = simd_mul( p.clip, p.bones[2] );
		Bounds bounds;
		screenPoint.resize( actor.vertices.size() );
		skull.resize( actor.vertices.size() );
		finger.assign( actor.vertices.size(), -1 );
		for ( unsigned i = 0; i < actor.vertices.size(); ++i ) {
			const auto& site = sites[i];
			screenPoint[i] = screen( simd_mul( p.clip, simd_make_float4( site.pos.xyz, 1.f ) ) );
			skull[i] = point( toHead, site.pos.xyz );
			const auto& v = actor.vertices[i];
			if ( i < glove.first || i >= glove.first + glove.skin.size() || v.uv.w != 1.f )
				continue;
			require( v.p.w == 5.f || v.p.w == 9.f, "Non-skin part in digit chart" );
			const auto& bind = glove.bind.at( i - glove.first );
			unsigned bone = bind.weight > 32767 ? bind.b : bind.a;
			if ( !bone || bone > 19 )
				continue;
			finger[i] = int( bone / 4 );
			if ( finger[i] > 0 )
				bounds.add( screenPoint[i] );
		}
		require( bounds.low.x < bounds.high.x, "Missing independent final digits" );
		image = std::make_unique<Visibility>( bounds, p.eyes.w );
		auto delta = [&]( unsigned id ) { return skull[id] - point( priorHead, sites[id].prior.xyz ); };
		for ( size_t j = 0; j < actor.indices.size(); j += 3 ) {
			const auto a = actor.indices[j], b = actor.indices[j + 1], c = actor.indices[j + 2];
			int d = finger[a];
			if ( d != finger[b] && d != finger[c] )
				d = finger[b] == finger[c] ? finger[b] : -1;
			image->opaque( screenPoint[a], screenPoint[b], screenPoint[c], d );
			const auto& v = actor.vertices[a];
			if ( d >= 0 ) {
				digit[d].faces.push_back( { skull[a], skull[b], skull[c], unsigned( d ), v.p.w == 9.f,
											( delta( a ) + delta( b ) + delta( c ) ) / 3.f } );
			} else if ( v.uv.w == 4.f && v.p.w == 11.f && v.p.y < -.5f && v.p.z > 143.f && v.p.z < 161.f ) {
				// Bind-space regional labels only. Distances use the submitted
				// face, not the classification volumes or motion solver.
				const bool ear = v.p.x < 1.6f && v.p.y < -5.9f && v.p.z < 155.8f && v.p.z > 147.f;
				if ( ear || v.p.x >= 1.6f )
					head[ear].faces.push_back( { skull[a], skull[b], skull[c], 0, false } );
			}
		}
		image->gaps();
		for ( auto& d : digit )
			d.finish();
		for ( unsigned k = 0; k < 2; ++k ) {
			auto& face = head[k];
			face.finish();
			for ( const auto& d : digit ) {
				auto inspect = [&]( const Surface& source, const Surface& target ) {
					for ( const auto& tri : source.faces ) {
						auto check = [&]( V3 a, V3 b ) {
							auto h = target.nearest( a, b, std::max( .001f, gap[k] ) );
							if ( h.face >= 0 )
								gap[k] = std::min( gap[k], std::sqrt( h.squared ) );
							piercing[k] += h.piercing;
						};
						check( tri.a, tri.b );
						check( tri.b, tri.c );
						check( tri.c, tri.a );
					}
				};
				inspect( d, face );
				inspect( face, d );
			}
		}
	}
	V3 project( V3 p ) const { return screen( simd_mul( clip, simd_make_float4( p, 1 ) ) ); }
};

struct Progress {
	unsigned first = 0, last = 0, samples = 0, backSteps = 0;
	float t = 0, initialX = 0, digitTravel = 0;
	V3 previous{};
};
struct Landing {
	float nearest = 50.f, visible = 50.f, peak = 0, transport = 0, byHand = 0;
	unsigned cut = 0, erased = 0, touch = 0, onNail = 0, front = 0, carried = 0, sustain = 0;
};
struct Witness {
	std::array<Landing, 5> d;
	std::array<unsigned, 10> banks{}, held{};
	unsigned dormant = 0, changed = 0, gaps = 0, through = 0, carriedGap = 0;
	unsigned tissue[2]{}, priorCount = 0;
	float history = 0.f;
};
struct Trace {
	std::unordered_map<uint64_t, Progress> tracks;
	unsigned previousFrame = 0;
	unsigned everContact = 0, everVisible = 0, everHeld = 0, interleaved = 0, threaded = 0, stationary = 0;
	float bestTransport = 0.f;
	unsigned recordPath = 0, recordKnot = 0, begin = 0, end = 0;
	float recordParam = 0;

	void shaft( const Ribbons& gpu, const std::vector<Ribbon>& h, const Skin& surface, const Range& range,
				unsigned k, unsigned frame, Witness& report, Footprint& trace ) {
		const auto& a = h[k];
		const auto& b = h[k + 1];
		const float shift = std::max( simd_distance( a.live, a.empty ), simd_distance( b.live, b.empty ) );
		trace.moved = std::max( trace.moved, shift );
		const float radius = std::max( float( gpu.knots[k].p.w ), float( gpu.knots[k + 1].p.w ) );
		const Bounds span{ simd_min( a.live, b.live ), simd_max( a.live, b.live ) };
		for ( int d = 0; d < 5; ++d ) {
			const auto& surfaceD = surface.digit[d];
			auto& stat = report.d[d];
			if ( shift > .001f && surfaceD.nearest( a.empty, b.empty, .0001f ).piercing )
				++stat.erased;
			const float cap = std::max( .12f, stat.nearest ) + radius;
			if ( span.squared( surfaceD.bounds() ) > cap * cap )
				continue;
			auto hit = surfaceD.nearest( a.live, b.live, cap );
			if ( hit.face < 0 )
				continue;
			const auto& tri = surfaceD.faces[hit.face];
			float gap = std::sqrt( hit.squared ) -
						std::lerp( float( gpu.knots[k].p.w ), float( gpu.knots[k + 1].p.w ), hit.t );
			stat.nearest = std::min( stat.nearest, gap );
			stat.cut += hit.piercing;
			if ( gap > .10f )
				continue;
			const auto here = along( a.live, b.live, hit.t );
			if ( surface.image->exposed( surface.project( here ) ) )
				stat.visible = std::min( stat.visible, gap );
			auto off = along( a.empty, b.empty, hit.t );
			stat.peak = std::max( stat.peak, simd_distance( here, off ) );
			if ( hit.piercing ) {
				trace.contact |= 1u << d;
				continue;
			}
			if ( gap > .05f )
				continue;
			trace.contact |= 1u << d;
			if ( tri.nail )
				++stat.onNail;
			// Keep a fixed material station on the same edge. Never
			// reselect a closer knot or let a moving minimum prove carry.
			uint64_t key = ( uint64_t( k ) << 3 ) | unsigned( d );
			auto& contact = tracks[key];
			bool keep = contact.samples && contact.last == previousFrame && frame - previousFrame <= 4;
			if ( keep ) {
				auto sample = along( a.live, b.live, contact.t );
				keep = surfaceD.nearest( sample, sample, .075f + radius ).face >= 0;
			}
			if ( !keep ) {
				contact = { frame, frame, 1, 0, hit.t, here.x, 0, here };
				continue;
			}
			const auto sample = along( a.live, b.live, contact.t );
			const auto prior = along( a.prior, b.prior, contact.t );
			auto empty = along( a.empty, b.empty, contact.t );
			report.history = std::max( report.history, simd_distance( prior, contact.previous ) );
			++report.priorCount;
			contact.last = frame;
			++contact.samples;
			contact.previous = sample;
			contact.digitTravel -= tri.step.x;
			contact.backSteps += ( prior.x - sample.x > .002f && tri.step.x < -.002f );
			const float rear = contact.initialX - sample.x, induced = empty.x - sample.x;
			stat.sustain = std::max( stat.sustain, contact.samples );
			stat.transport = std::max( stat.transport, rear );
			stat.byHand = std::max( stat.byHand, induced );
			if ( contact.samples >= 3 && contact.backSteps >= 2 && contact.digitTravel > .1f && rear > .2f &&
				 induced > .08f ) {
				trace.carried |= 1u << d;
				if ( rear > bestTransport ) {
					bestTransport = rear;
					recordPath = range.owner;
					recordKnot = gpu.original[k];
					begin = contact.first;
					end = frame;
					recordParam = contact.t;
				}
			}
		}
		if ( shift > .05f )
			for ( unsigned j = 0; j < 2; ++j )
				if ( surface.head[j].nearest( a.live, b.live, .0001f ).piercing &&
					 !surface.head[j].nearest( a.empty, b.empty, .0001f ).piercing )
					++report.tissue[j];
	}

	void inspect( const Ribbons& gpu, const std::vector<Ribbon>& h, const Skin& skin, unsigned frame ) {
		std::vector<Footprint> trace( gpu.paths );
		Witness report{};
		auto& image = *skin.image;
		for ( const auto& band : gpu.bands )
			for ( const auto& run : band.runs ) {
				auto& p = trace[run.owner];
				p.bank = run.bank;
				p.dormant |= !run.linked && !run.bank;
				for ( unsigned k = run.first; k + 1 < run.last; ++k ) {
					const auto& a = h[k];
					const auto& b = h[k + 1];
					if ( std::max( a.alpha, b.alpha ) > .02f )
						image.ribbon( a.edge, b.edge, run.owner, p );
				}
			}
		image.collect( [&]( const Pixel& pixel ) {
			auto& f = trace[pixel.slot];
			++f.visible;
			if ( pixel.finger > 0 && pixel.opaque - pixel.nearest < 1.6f )
				f.ahead |= 1u << pixel.finger;
			if ( pixel.gap && std::abs( pixel.bridge - pixel.nearest ) < 1.2f )
				f.gap |= pixel.gap;
		} );
		for ( const auto& band : gpu.bands )
			for ( const auto& run : band.runs ) {
				auto& p = trace[run.owner];
				for ( unsigned k = run.first; k + 1 < run.last; ++k )
					shaft( gpu, h, skin, run, k, frame, report, p );
			}
		for ( const auto& f : trace ) {
			if ( !f.contact )
				continue;
			++report.banks.at( f.bank );
			if ( f.dormant ) {
				++report.dormant;
				++stationary;
			}
			if ( f.moved > .08f )
				++report.changed;
			if ( f.gap )
				++report.gaps;
			if ( f.throughGap() && f.moved > .08f )
				++report.through;
			if ( f.gap && f.carried && f.ahead )
				++report.carriedGap;
			if ( f.carried )
				++report.held.at( f.bank );
			for ( unsigned i = 0; i < 5; ++i )
				if ( f.contact & ( 1u << i ) ) {
					auto& stat = report.d[i];
					++stat.touch;
					if ( f.ahead & ( 1u << i ) )
						++stat.front;
					if ( f.carried & ( 1u << i ) )
						++stat.carried;
				}
		}
		previousFrame = frame;
		interleaved += report.through;
		threaded += report.carriedGap;
		std::printf( "F%u cheek/ear mm %.4f %.4f skin cuts %u %u new hair cuts %u %u dormant %u changed %u gap "
					 "%u threaded %u carried-gap %u previous %u error %.6f cm\n",
					 frame, 10 * skin.gap[0], 10 * skin.gap[1], skin.piercing[0], skin.piercing[1],
					 report.tissue[0], report.tissue[1], report.dormant, report.changed, report.gaps,
					 report.through, report.carriedGap, report.priorCount, report.history );
		std::printf( "F%u bank touch/hold", frame );
		for ( unsigned i = 0; i < 10; ++i )
			std::printf( " %u/%u", report.banks[i], report.held[i] );
		std::printf( "\n" );
		constexpr const char* name[] = { "thumb", "index", "middle", "ring", "little" };
		for ( unsigned i = 0; i < 5; ++i ) {
			const auto& s = report.d[i];
			std::printf( "F%u %s gap %.3f mm exposed %.3f mm paths %u nail %u cuts %u blank %u ahead %u held "
						 "%u samples %u shift %.3f rear %.3f byHand %.3f cm\n",
						 frame, name[i], s.nearest * 10, s.visible >= 50 ? -1.f : 10 * s.visible, s.touch,
						 s.onNail, s.cut, s.erased, s.front, s.carried, s.sustain, s.peak, s.transport,
						 s.byHand );
			if ( i && s.touch )
				everContact |= 1u << i;
			if ( i && s.visible <= .05f )
				everVisible |= 1u << i;
			if ( i && s.carried )
				everHeld |= 1u << i;
		}
		std::fflush( stdout );
		require( report.history < .002f, "Material site jumped between submitted frames" );
	}
	void finish() {
		std::printf( "Brush contact %02x visible %02x held %02x threaded %u carried-gap %u resting-band "
					 "touches %u best %.3f cm path %u knot %u fraction %.4f frames %u through %u\n",
					 everContact, everVisible, everHeld, interleaved, threaded, stationary, bestTransport,
					 recordPath, recordKnot, recordParam, begin, end );
		require( std::popcount( everHeld ) >= 2, "No sustained rearward transport on two independent digits" );
		require( everVisible != 0 && ( interleaved || threaded ),
				 "No visible hair worked through the fingers" );
	}
};
void run( bool dense ) {
	geometryControls();
	visibilityControls();
	Ribbons gpu;
	gpu.prepare();
	Rig actor;
	actor.attachStrands( gpu.study );
	actor.attachEyes( gpu.model.study );
	actor.attachDress( gpu.model.hero.dress );
	actor.attachSettings( gpu.model.hero.settings );
	City city;
	city.stream( {} );
	Cast cast;
	TempleMotion unloaded;
	TempleState empty{};
	Trace trace;
	std::vector<Ribbon> ribbon;
	for ( unsigned tick = 0; tick <= 1200; ++tick ) {
		if ( tick )
			actor.stepTick( {}, false, city, cast );
		const auto& skin = actor.surface();
		unloaded.step( actor.bones[2], actor.bones[1], actor.position, actor.yaw, TempleHand{}, actor.neckline,
					   tick == 0, empty, skin.local.windMps, skin.water );
		const unsigned frame = tick / 2;
		if ( tick % 2 || frame < 500 )
			continue;
		if ( !dense && frame != 500 && frame != 510 && frame != 519 && frame != 525 && frame != 531 &&
			 frame != 536 && !( frame >= 540 && frame <= 576 && frame % 3 == 0 ) && frame != 579 &&
			 frame != 588 && frame != 600 )
			continue;
		@autoreleasepool {
			auto before = actor.digest();
			gpu.sample( actor, empty, frame, frame == 500, ribbon );
			Skin surface( gpu.model, gpu.model.read() );
			trace.inspect( gpu, ribbon, surface, frame );
			require( before == actor.digest(), "Diagnostic changed live response" );
		}
	}
	trace.finish();
}
} // namespace orra::touchTest
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			bool dense = argc == 2 && std::string_view( argv[1] ) == "--dense";
			orra::touchTest::require( argc == 1 || dense, "Usage TouchTest [--dense]" );
			orra::touchTest::run( dense );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "TouchTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
