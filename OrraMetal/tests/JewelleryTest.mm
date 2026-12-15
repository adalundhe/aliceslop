// Read every mounted vertex after the production compute passes. Check
// the handoff between two open-ended paths, adjacent idle seam ticks,
// turns, landing and a live press. No recording or draw drives the rig.
#include "SurfaceProbe.hpp"
#include "Graph/Generated/FibreProfile.hpp"
#include "Observe.hpp"
#include "Pendants.hpp"
#include "Tape.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>
namespace {
using namespace orra;
void require( bool ok, const char* what, int tick = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( what ) + " at tick " + std::to_string( tick ) );
}
using Sample = SurfaceProbe::Sample;
V3 point( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}
V3 predict( const Setting& s, V3 p ) {
	return simd_act( simd_quaternion( s.q ), p ) + s.offset.xyz;
}
V3 rotate( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 0.f ) ).xyz;
}
struct Plane {
	int index = -1;
	V3 weight{};
	// Independently locate the original garment triangle and recover
	// its barycentric weights. The solver does not store its mesh ID.
	void find( const Mesh& mesh, const SettingStudy::Station& s ) {
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			auto& node = mesh.vertices[mesh.indices[i]];
			if ( node.uv.w != float( s.part ) || node.p.w != float( s.material ) )
				continue;
			V3 a = node.p.xyz, b = mesh.vertices[mesh.indices[i + 1]].p.xyz,
			   c = mesh.vertices[mesh.indices[i + 2]].p.xyz;
			if ( simd_length_squared( a - s.p ) > 36.f )
				continue;
			V3 u = b - a, v = c - a, w = s.p - a;
			V3 n = simd_cross( u, v );
			float area = simd_length_squared( n );
			if ( area < 1.e-15f )
				continue;
			float x = simd_dot( simd_cross( w, v ), n ) / area;
			float y = simd_dot( simd_cross( u, w ), n ) / area;
			if ( x < -.002f || y < -.002f || x + y > 1.002f )
				continue;
			if ( simd_length_squared( w - x * u - y * v ) > .00000001f )
				continue;
			index = int( i );
			weight = V3{ 1.f - x - y, x, y };
			return;
		}
		throw std::runtime_error( "Setting support is not on the supplied textile" );
	}
	V3 at( const Mesh& mesh, const Sample* sample ) const {
		V3 p{};
		for ( int k = 0; k < 3; ++k )
			p += float( weight[k] ) * sample[mesh.indices[index + k]].pos.xyz;
		return p;
	}
};
struct Ray {
	V4 normal, view, light, pigment, dx, dy;
};
static_assert( sizeof( Ray ) == 96 );
struct Review {
	SurfaceProbe probe;
	const Nell& hero = probe.hero;
	const Mesh& mesh = hero.mesh;
	const SettingStudy& study = *hero.settings;
	std::vector<unsigned> sites[140], rows[140], comb, ear, sash, optical;
	std::array<unsigned, 2> silk{ UINT32_MAX, UINT32_MAX }, feet{ UINT32_MAX, UINT32_MAX };
	float seatError = 0, ornamentDelta = 0;
	Plane patch[140];
	std::vector<V3> previous, reference;
	float anchor = 0, position = 0, history = 0, normal = 0, cubic = 0;
	float gap[2]{ 100, 100 }, worse[2]{}, stretched[4]{}, travel[4]{};
	float dropped = 0, omitted = 0, forever = 0, tilt = 0, slew = 0;
	unsigned contacts = 0, anchors = 0, poses = 0, hardware = 0, stressTick = 0;
	float peak = 0, reflection = 0, gloss = 0, shadow = 0, antiAlias = 0;
	SettingPose last{};
	int scene = 0, turnTick = 0, turnLink = 0, turnScene = 0, stretchScene[4]{}, stretchLink[4]{},
		stretchTick[4]{};
	struct Fault {
		int slot = -1, route = -1, tick = -1;
		float origin = 0, support = 0, excursion = 0, depth = 0;
	};
	Fault trough[2]{};
	Review() {
		require( study.complete() && study.rows == 3718, "Hardware source incomplete" );
		for ( unsigned i = 0; i < mesh.vertices.size(); ++i ) {
			auto& v = mesh.vertices[i];
			if ( v.uv.w == 7.f ) {
				bool relief = v.p.w == 7.f && v.uv.z == -5.f;
				if ( relief ) {
					require( v.c.w == 0.f && hero.faceMap.at( i ) == 0 && i < hero.hands.first,
							 "Misbound brass" );
					sash.push_back( i );
				}
				if ( relief || v.p.w == 3.f ) {
					// Independent full-precision reference from the fitted ORR2
					// upper panel, face 44296 corner 2 on the second bed.
					constexpr V3 at[] = { { -6.836404f, 13.528646f, 101.404312f },
										  { -7.500759f, 11.739719f, 102.192818f } };
					for ( int k = 0; k < 2; ++k )
						if ( simd_distance_squared( v.p.xyz, at[k] ) < .000001f )
							( relief ? feet : silk )[k] = i;
				}
			}
			if ( v.p.w != 7.f && v.p.w != 8.f )
				continue;
			if ( v.uv.w == 4.f ) {
				if ( v.uv.z == -3.f )
					comb.push_back( i );
				if ( v.uv.z == -2.f )
					ear.push_back( i );
				continue;
			}
			if ( v.c.w >= 0.f || ( v.uv.w != 3.f && v.uv.w != 7.f ) )
				continue;
			int slot = int( -1.f - v.c.w );
			require( slot >= 0 && slot < 140, "Hardware tag outside palette" );
			sites[slot].push_back( i );
			if ( v.uv.w == 3.f )
				rows[slot].push_back( unsigned( v.uv.z ) );
			++hardware;
		}
		unsigned received = 0;
		for ( int i = 0; i < 140; ++i ) {
			require( !sites[i].empty(), "Unused hardware palette entry" );
			auto& unique = rows[i];
			std::sort( unique.begin(), unique.end() );
			unique.erase( std::unique( unique.begin(), unique.end() ), unique.end() );
			received += unsigned( unique.size() );
			patch[i].find( mesh, study.mount[i].ground );
		}
		require( !ear.empty() && !comb.empty() && received == study.rows, "Droplet, comb or NY01 row missing" );
		require( sash.size() == 1704 && feet[0] != UINT32_MAX && feet[1] != UINT32_MAX &&
					 silk[0] != UINT32_MAX && silk[1] != UINT32_MAX,
				 "Sash or fitted silk missing" );
		optical = comb;
		optical.insert( optical.end(), sash.begin(), sash.end() );
		previous.resize( mesh.vertices.size() );
	}
	void damage() {
		auto reject = [&]( const std::shared_ptr<SettingStudy>& broken ) {
			bool refused = false;
			try {
				Rig trial;
				trial.attachSettings( broken );
			} catch ( const std::invalid_argument& ) {
				refused = true;
			}
			require( refused, "Accepted an incomplete setting study" );
		};
		reject( {} );
		auto broken = std::make_shared<SettingStudy>( study );
		--broken->mount[61].triangles;
		reject( broken );
		++broken->mount[61].triangles;
		broken->takes.pop_back();
		reject( broken );
		auto hinge = []( bool lip ) {
			Pendants p;
			CollarPose collar{};
			const M4 head = matrix_identity_float4x4;
			const std::array<V3, 2> crest{ V3{ .22f, 6.84f, 147.f }, V3{ 1.83f, 6.84f, 147.f } };
			p.step( head, V3{}, 0.f, true, collar );
			for ( int j = 0; j < 8; ++j )
				p.step( head, V3{}, 0.f, false, collar,
						lip ? std::span<const V3>( crest ) : std::span<const V3>{} );
			return collar;
		};
		auto free = hinge( false ), blocked = hinge( true );
		require( simd_distance( free.stone[0].xyz, blocked.stone[0].xyz ) < .0001f &&
					 simd_distance( free.stone[1].xyz, blocked.stone[1].xyz ) > .035f,
				 "Earring ignored a one-sided contact" );
	}
	void drive( const Rig& r, unsigned t, bool start ) {
		auto& pose = r.settings;
		unsigned pass = 0;
		for ( auto route : SettingStudy::route ) {
			const auto& from = pose.item[route.from];
			const auto& to = pose.item[route.to];
			V3 prior{};
			for ( int i = route.first; i <= route.last; ++i ) {
				auto& m = study.mount[i];
				const auto& now = pose.item[i];
				auto c = predict( now, m.bind.p );
				require( std::isfinite( simd_length_squared( c ) ) &&
							 std::abs( simd_length_squared( now.q ) - 1.f ) < .0001f,
						 "Nonrigid setting", t );
				auto a = predict( from, m.bind.p ), b = predict( to, m.bind.p );
				if ( i == route.first || i == route.last ) {
					anchor = std::max( anchor, simd_distance( c, i == route.first ? a : b ) );
					++anchors;
				} else {
					auto fixed =
						a + ( b - a ) * ( float( i - route.first ) / float( route.last - route.first ) );
					travel[pass] = std::max( travel[pass], simd_distance( c, fixed ) );
				}
				if ( i != route.first ) {
					const float error = std::abs( simd_distance( prior, c ) - study.mount[i - 1].pitch );
					if ( error > stretched[pass] ) {
						stretched[pass] = error;
						stressTick = t;
						stretchLink[pass] = i;
						stretchScene[pass] = scene;
						stretchTick[pass] = int( t );
					}
				}
				if ( !start ) {
					float dot = std::min( 1.f, std::abs( simd_dot( last.item[i].q, now.q ) ) );
					if ( 2.f * acosf( dot ) > slew ) {
						slew = 2.f * acosf( dot );
						turnTick = int( t );
						turnLink = i;
						turnScene = scene;
					}
				}
				prior = c;
			}
			++pass;
		}
		const V3 axis = { 1, 0, 0 };
		auto tip = simd_act( simd_quaternion( pose.item[137].q ), axis );
		tilt = std::max( tilt, simd_distance( tip, rotate( r.bones[1], axis ) ) );
		last = pose;
	}
	void authored( unsigned t ) {
		float key = listeningKey( t );
		float x = std::clamp( ( key - 186.f ) / 6.f, 0.f, 1.f ), seam = x * x * ( 3.f - 2.f * x );
		for ( int i = 0; i < 140; ++i ) {
			if ( rows[i].empty() )
				continue;
			V3 d{};
			for ( auto row : rows[i] ) {
				auto get = [&]( int j ) { return hero.samples[j * hero.stride + row]; };
				const auto first = get( 0 );
				const auto a = 2.f * quietDelta( key, get );
				const V3 b = .001f * V3{ float( first.x ), float( first.y ), float( first.z ) };
				d += a + seam * ( b - a );
			}
			auto projection = study.takes[study.mount[i].bind.take].at( key );
			cubic = std::max( cubic, simd_distance( d / float( rows[i].size() ), projection ) );
		}
	}

	void illumination( const Sample* sample, unsigned t ) {
		if ( reference.empty() ) {
			for ( auto id : optical )
				reference.push_back( sample[id].normal.xyz );
			return;
		}
		if ( t != 104 && t != 240 && t != 580 && t != 124 )
			return;
		std::vector<Ray> rays;
		unsigned groups[2]{};
		for ( size_t k = 0; k < optical.size(); k += 9 ) {
			auto id = optical[k];
			const auto v = mesh.vertices[id];
			bool gem = v.p.w == 8.f;
			++groups[gem];
			auto n = reference[k];
			V3 edge = std::abs( n.z ) > .8f ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 };
			auto tangent = simd_normalize( simd_cross( n, edge ) );
			auto l = simd_normalize( .4f * n + .85f * tangent );
			const V4 source = simd_make_float4( n, 1.f );
			Ray r{ simd_make_float4( n, gem ? 1.f : 0.f ), source, source, v.c, V4{}, V4{} };
			if ( k >= comb.size() )
				r.view.w = 0.f;
			rays.push_back( r );
			r.light = simd_make_float4( l, 1.f );
			rays.push_back( r );
			r.light = source;
			r.light.w = 0.f;
			rays.push_back( r );
			r.light = source;
			r.dx = simd_make_float4( .64f * tangent, 0.f );
			rays.push_back( r );
			r.dx = V4{};
			r.normal.xyz = sample[id].normal.xyz;
			rays.push_back( r );
		}
		require( groups[0] > 10 && groups[1] > 10, "Missing comb socket or stone", t );
		@autoreleasepool {
			NSError* err = nil;
			auto lib = [probe.gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
											  error:&err];
			auto fn = [lib newFunctionWithName:@"readSetting"];
			require( fn != nil, "Missing Metal setting test", t );
			auto test = [probe.gpu newComputePipelineStateWithFunction:fn error:&err];
			auto input = [probe.gpu newBufferWithBytes:rays.data()
												length:rays.size() * sizeof( Ray )
											   options:MTLResourceStorageModeShared];
			auto output = [probe.gpu newBufferWithLength:rays.size() * sizeof( V4 )
												 options:MTLResourceStorageModeShared];
			require( test != nil && input != nil && output != nil, "Could not create Metal setting test", t );
			auto cmd = [probe.queue commandBuffer];
			auto e = [cmd computeCommandEncoder];
			[e setComputePipelineState:test];
			[e setBuffer:input offset:0 atIndex:0];
			[e setBuffer:output offset:0 atIndex:1];
			[e dispatchThreads:MTLSizeMake( rays.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
			[e endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Metal reflection probe failed", t );
			auto data = static_cast<const V4*>( output.contents );
			for ( size_t j = 0; j < rays.size(); j += 5 ) {
				for ( size_t k = 0; k < 5; ++k )
					require( std::isfinite( simd_length_squared( data[j + k] ) ), "Non-finite reflection", t );
				if ( rays[j].view.w == 0.f ) {
					const float x = std::clamp( ( rays[j].pigment.x - .08f ) / .66f, 0.f, 1.f );
					const float width = .403f - .179f * x * x * ( 3.f - 2.f * x );
					require( std::abs( data[j].w - width ) < .0001f && data[j].x > data[j].y &&
								 data[j].y > data[j].z && simd_length( data[j + 2].xyz ) == 0.f,
							 "Ornament lost polish or shadow", t );
					ornamentDelta = std::max( ornamentDelta, simd_distance( data[j].xyz, data[j + 4].xyz ) );
					require( data[j + 3].w > data[j].w &&
								 simd_length( data[j + 3].xyz ) < simd_length( data[j].xyz ),
							 "Unfiltered ornament", t );
					continue;
				}
				peak = std::max( peak, simd_length( data[j].xyz ) );
				gloss = std::max( gloss, simd_distance( data[j].xyz, data[j + 1].xyz ) );
				shadow = std::max( shadow, simd_length( data[j + 2].xyz ) );
				antiAlias = std::max( antiAlias, float( data[j + 3].w - data[j].w ) );
				reflection = std::max( reflection, simd_distance( data[j].xyz, data[j + 4].xyz ) );
				require( data[j + 3].w > data[j].w &&
							 simd_length( data[j + 3].xyz ) < simd_length( data[j].xyz ),
						 "Subpixel highlight escaped filtering", t );
			}
		}
	}
	void frame( const Rig& r, unsigned t, bool cut ) {
		auto digest = r.digest();
		authored( t );
		probe.update( r, t, cut );
		auto sample = probe.read();
		++poses;
		auto inspect = [&]( unsigned id, V3 p, V3 n ) {
			auto& q = sample[id];
			require( std::isfinite( simd_length_squared( q.pos ) + simd_length_squared( q.prior ) +
									simd_length_squared( q.normal ) ),
					 "Missing metal sample", t );
			position = std::max( position, simd_distance( q.pos.xyz, p ) );
			normal = std::max( normal, simd_distance( q.normal.xyz, simd_normalize( n ) ) );
			history = std::max( history, simd_distance( q.prior.xyz, cut ? V3( q.pos.xyz ) : previous[id] ) );
			if ( !cut )
				forever = std::max( forever, simd_distance( q.pos.xyz, q.prior.xyz ) );
			previous[id] = q.pos.xyz;
		};
		for ( int i = 0; i < 140; ++i ) {
			const auto& x = r.settings.item[i];
			const auto& m = study.mount[i];
			const int band = m.bind.part == 7;
			const auto axis = rotate( r.bones[band ? 0 : 1], m.outward );
			auto support = patch[i].at( mesh, sample );
			float current = 1.e4f;
			for ( auto id : sites[i] ) {
				auto& v = mesh.vertices[id];
				inspect( id, predict( x, v.p.xyz ), simd_act( simd_quaternion( x.q ), V3( v.n.xyz ) ) );
				current = std::min( current, simd_dot( sample[id].pos.xyz - support, axis ) );
			}
			if ( i < 135 ) {
				float source = simd_distance( m.bind.p, m.ground.p ) - m.thickness;
				bool eyelet = false;
				for ( auto route : SettingStudy::route )
					if ( i == route.first || i == route.last )
						eyelet = true;
				if ( !eyelet ) {
					if ( current < gap[band] ) {
						auto centre = predict( x, m.bind.p );
						auto bone = r.bones[band ? 0 : 1];
						auto delta = support - point( bone, m.ground.p );
						trough[band] = { i,
										 scene,
										 int( t ),
										 source,
										 simd_dot( centre - support, axis ),
										 simd_dot( delta, axis ),
										 current };
					}
					gap[band] = std::min( gap[band], current );
					worse[band] = std::max( worse[band], std::min( 0.f, source ) - current );
					if ( current < .07f )
						++contacts;
				}
			}
		}
		for ( auto id : comb ) {
			auto& v = mesh.vertices[id];
			inspect( id, point( r.bones[2], v.p.xyz ), rotate( r.bones[2], v.n.xyz ) );
		}
		for ( auto id : ear ) {
			auto& v = mesh.vertices[id];
			const float side = v.p.y > 0.f ? 1.f : -1.f;
			const V3 pin = { .6f, 7.1f * side, 149.1f };
			auto q = simd_quaternion( r.neckline.swing[side > 0.f] );
			auto p = pin + simd_act( q, v.p.xyz - pin );
			inspect( id, point( r.bones[2], p ), rotate( r.bones[2], simd_act( q, V3( v.n.xyz ) ) ) );
		}
		for ( auto id : sash ) {
			auto& v = mesh.vertices[id];
			inspect( id, point( r.bones[0], v.p.xyz ), rotate( r.bones[0], v.n.xyz ) );
		}
		for ( int k = 0; k < 2; ++k ) {
			const auto& a = sample[feet[k]];
			const auto& b = sample[silk[k]];
			seatError = std::max( { seatError, simd_distance( a.pos.xyz, b.pos.xyz ),
									simd_distance( a.prior.xyz, b.prior.xyz ) } );
		}
		illumination( sample, t );
		if ( t == 104 || t == 580 ) {
			auto saved = probe.settings;
			const auto here = sites[17].front();
			auto desired = sample[here].pos.xyz;
			auto older = sample[here].prior.xyz;
			probe.settings.now.item[17].offset.x += 2.f;
			probe.settings.previous.item[17].offset.y -= 3.f;
			auto faulty = probe.read();
			omitted = std::max( omitted, simd_distance( faulty[here].pos.xyz, desired ) );
			dropped = std::max( dropped, simd_distance( faulty[here].prior.xyz, older ) );
			probe.settings = saved;
		}
		require( digest == r.digest(), "Drawing advanced jewelry", t );
	}
	void route( City& city, Cast& cast, Procession& game, int mode ) {
		scene = mode;
		Rig r;
		r.attachEyes( probe.study );
		r.attachDress( probe.hero.dress );
		r.attachSettings( probe.hero.settings );
		probe.attachContact( r );
		game.review( mode == 2 ? 21 : -1 );
		game.step( 0, r.position );
		cast.step( 0, r.position, city );
		game.RegisterContact( cast );
		constexpr unsigned takes[] = { 0,	1,	 77,  103, 104, 123, 124, 217, 239,
									   240, 380, 577, 580, 585, 958, 959, 960, 961 };
		constexpr float dt = 1.f / 120.f;
		unsigned end = mode == 0 ? 961 : mode == 1 ? 380 : 585;
		for ( unsigned t = 0; t <= end; ++t ) {
			if ( t ) {
				V2 wish{};
				if ( mode == 1 ) {
					if ( t < 102 )
						wish = V2{ 1, 0 };
					else if ( t < 146 )
						wish = V2{ .35f, .8f };
					else if ( t < 202 )
						wish = V2{ 0, 1 };
				}
				const auto cue = mode == 2 ? perceive( r, city, cast, game ) : Perception{};
				auto advance = [&]( Rig& actor ) {
					actor.stepTick( wish, mode == 1 && t < 170, city, cast, mode == 1 && t == 71, false, cue );
				};
				if ( t == 71 || t == 144 || t == 539 ) {
					auto same = r;
					advance( same );
					advance( r );
					require( same.digest() == r.digest(), "Repeat tick changed the replay", t );
					for ( int i = 0; i < 140; ++i )
						require( simd_distance( same.settings.item[i].offset, r.settings.item[i].offset ) ==
										 0.f &&
									 simd_distance( same.settings.item[i].q, r.settings.item[i].q ) == 0.f,
								 "Replay drift", t );
				} else
					advance( r );
				game.step( dt, r.position, receiver( r, r.parryTarget() ) );
				cast.step( dt, r.position, city );
				game.RegisterContact( cast );
			}
			drive( r, t, t == 0 );
			if ( std::binary_search( std::begin( takes ), std::end( takes ), t ) )
				frame( r, t, t == 0 || t == 217 );
		}
	}

	void fibres() {
		struct FibreRay {
			V4 axis, view, light, dye;
		};
		std::vector<FibreRay> rays;
		const V3 front{ .99756405f, 0, .06975647f }, side{ 0, 1, 0 }, back{ -1, 0, 0 };
		const V3 pigment{ .029f, .009f, .005f };
		auto append = [&]( V3 light, float pixels, float coordinate, float loose, float visibility,
						   float alignment, V3 colour ) {
			const auto optic = graph::FibreProfile::evaluate( { pixels, coordinate, loose } );
			rays.push_back( { { 0, 0, optic.moment * alignment, optic.sigma },
							  { 1, 0, 0, 0 },
							  simd_make_float4( light, visibility ),
							  simd_make_float4( colour, 0.f ) } );
		};
		append( front, 3, .5f, 0, 1, 1, pigment );
		append( side, 3, .5f, 0, 1, 1, pigment );
		append( back, 3, .5f, 0, 1, 1, pigment );
		append( front, .1f, .5f, 0, 1, 1, pigment );
		append( front, 3, .5f, 1, 1, 1, pigment );
		append( front, 3, 0, 0, 1, 1, pigment );
		append( front, 3, 1, 0, 1, 1, pigment );
		append( front, 3, .5f, 0, 1, 0, pigment );
		append( front, 3, .5f, 0, 0, 1, pigment );
		append( V3{ 0, 0, 1 }, 3, .5f, 0, 1, 1, pigment );
		append( back, 3, .5f, 0, 1, 1, V3{ .006f, .002f, .001f } );
		append( front, 3, .5f, 0, 1, 1, pigment );
		// Rotate view and axis together about the incident ray frame.
		rays.back().view = { 0, 1, 0, 0 };
		rays.back().light = { 0, front.x, front.z, 1 };
		rays.push_back(
			{ { 0, 0, 1, -.106f }, { 1, 0, 0, 0 }, { 1, 0, 0, 1 }, simd_make_float4( pigment, 0.f ) } );
		@autoreleasepool {
			NSError* error = nil;
			auto lib = [probe.gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
											  error:&error];
			auto fn = [lib newFunctionWithName:@"readFibre"];
			require( fn != nil, "Missing Metal fibre reflection test" );
			auto test = [probe.gpu newComputePipelineStateWithFunction:fn error:&error];
			auto output = [probe.gpu newBufferWithLength:rays.size() * sizeof( V4 )
												 options:MTLResourceStorageModeShared];
			require( test != nil && output != nil, "Could not create Metal fibre reflection test" );
			auto cmd = [probe.queue commandBuffer];
			auto e = [cmd computeCommandEncoder];
			[e setComputePipelineState:test];
			[e setBytes:rays.data() length:rays.size() * sizeof( FibreRay ) atIndex:0];
			[e setBuffer:output offset:0 atIndex:1];
			[e dispatchThreads:MTLSizeMake( rays.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 1, 1 )];
			[e endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Metal fibre reflection read failed" );
			const auto p = static_cast<const V4*>( output.contents );
			for ( unsigned i = 0; i < rays.size(); ++i )
				require( std::isfinite( simd_length_squared( p[i] ) ) && simd_reduce_min( p[i] ) >= 0,
						 "Invalid fibre lighting sample" );
			require( std::abs( p[0].y - .10924f ) < .0004f && std::abs( p[1].y - .06640f ) < .0004f &&
						 std::abs( p[2].y - .04058f ) < .0004f && p[2].x > p[2].z * 2.f,
					 "Lost azimuth or coloured transmission" );
			require( p[0].y > p[3].y * 1.25f && p[0].y > p[4].y * 1.3f && p[5].y > p[6].y * 1.45f &&
						 p[5].w < p[6].w,
					 "Discarded projected size, scattered material or independent random roughness" );
			require( p[7].y < p[0].y * .14f && simd_length( p[8].xyz ) == 0.f &&
						 simd_length( p[9].xyz ) < .0001f && p[10].x < p[2].x * .65f &&
						 simd_distance( p[0], p[11] ) < 1.e-5f,
					 "Crossed fibre, occultation, axial limit, pigment or rotation failure" );
			const float neutral = .26f * ( .032f + .06f * std::sqrt( pigment.x ) );
			const float lashBase = pigment.y * .56f + .44f * std::sqrt( pigment.y ) * .13f;
			const float expected = neutral * std::exp( -.5f * .079f * .079f / ( .106f * .106f ) ) +
								   lashBase * ( .39f + .31f * std::exp( -12.f * .14f * .14f ) );
			require( std::abs( p[12].y - expected ) < .00005f, "Changed the eyelash response" );
			std::printf( "Fibre green front, side, back %.5f %.5f %.5f. Projected %.5f loose %.5f "
						 "sampled %.5f %.5f. Lash %.5f.\n",
						 p[0].y, p[1].y, p[2].y, p[3].y, p[4].y, p[5].y, p[6].y, p[12].y );
		}
	}

	void run() {
		damage();
		fibres();
		City city;
		city.stream( V3{} );
		Cast cast;
		cast.load();
		Procession game;
		game.load();
		for ( int mode = 0; mode < 3; ++mode )
			route( city, cast, game, mode );
		std::printf( "Metal %u poses x %u hardware, %zu comb and %zu earring vertices. "
					 "NY01 %u rows cubic %.6f cm. Position %.6f, history %.6f, normal %.6f. "
					 "Faults %.4f and %.4f cm, live history excursion %.4f cm.\n"
					 "Anchors %u samples %.6f cm. Pitch residual %.5f %.5f %.5f %.5f cm (last peak tick %u). "
					 "Motion %.3f %.3f %.3f %.3f cm, tilt %.4f, fastest %.3f deg/tick. "
					 "Signed backing %.4f %.4f, added depth %.4f %.4f cm, %u contacts. "
					 "Return %.3f, lamp delta %.3f, head delta %.3f, dark %.8f, filter %.4f.\n",
					 poses, hardware, comb.size(), ear.size(), study.rows, cubic, position, history, normal,
					 omitted, dropped, forever, anchors, anchor, stretched[0], stretched[1], stretched[2],
					 stretched[3], stressTick, travel[0], travel[1], travel[2], travel[3], tilt,
					 slew * float( 180. / M_PI ), gap[0], gap[1], worse[0], worse[1], contacts, peak, gloss,
					 reflection, shadow, antiAlias );
		for ( int i = 0; i < 4; ++i )
			std::printf( "Swag %d pitch peak at %d/%d link %d.\n", i, stretchScene[i], stretchTick[i],
						 stretchLink[i] );
		std::printf( "Peak roll at %d/%d link %d.\n", turnScene, turnTick, turnLink );
		for ( auto q : trough )
			std::printf( "Support minimum at %d/%d link %d, bind %.5f centre %.5f support motion %.5f rim gap "
						 "%.5f cm.\n",
						 q.route, q.tick, q.slot, q.origin, q.support, q.excursion, q.depth );
		std::printf( "NS01 %zu vertices. Silk seat error %.6f cm. Reflected change %.6f.\n", sash.size(),
					 seatError, ornamentDelta );
		std::fflush( stdout );
		require( seatError < .005f && ornamentDelta > .01f, "Detached or unlit sash" );
		require( position < .0006f && history < .0006f && normal < .00002f && cubic < .00025f,
				 "Metal or authored row mismatch" );
		require( anchor < .0004f && anchors > 12000, "Loose eyelet" );
		require( omitted > 1.99f && dropped > 2.99f && forever > .35f,
				 "Missed current or prior hardware fault" );
		require( tilt > .01f && travel[0] > .15f && travel[1] > .15f && travel[2] > .3f && travel[3] > .3f,
				 "Rigid drape" );
		require( peak > .03f && gloss > .03f && reflection > .03f && shadow == 0.f && antiAlias > .1f,
				 "Static or emissive stone" );
		require( stretched[0] < .08f && stretched[1] < .08f && stretched[2] < .12f && stretched[3] < .12f,
				 "Separated chain", stressTick );
		require( slew < .53f, "Link orientation snapped", turnTick );
		require( contacts > 0 && worse[0] < .07f && worse[1] < .11f,
				 "New penetration through the fitted support" );
	}
};
} // namespace
int main() {
	@autoreleasepool {
		try {
			Review review;
			review.run();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "JewelleryTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
