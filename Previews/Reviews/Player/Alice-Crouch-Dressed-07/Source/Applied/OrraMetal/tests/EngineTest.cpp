#include "Game/Runtime/LightGrid.hpp"
#include "Game/Visibility/LightBins.hpp"
#include "Game/Characters/Garments/FibreDensity.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Runtime/Visibility.hpp"
#include <cassert>
#include <cstdio>
using namespace orra;

struct RouteCamera {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void answer() { assert( false ); }
	void setPortrait( bool ) { assert( false ); }
	void reviewMark( uint16_t ) { assert( false ); }
};

// Compare the same Bell Street run from a side view at each draw rate
// against the commands replay consumes in pairs for 60 fps export.
static void jumpTape( bool dash ) {
	std::vector<uint64_t> tape( dash ? 660 : 480 );
	for ( unsigned hz : { 10, 60, 120 } ) {
		Controls controls;
		RouteCamera camera{ 1.57f, .128f, 1.13f };
		controls.start( 0, 0 );
		JumpRoute( dash ? "dash" : "run" ).queue( controls );
		uint64_t tick = 0;
		for ( unsigned i = 1; i <= tape.size() * hz / 120; ++i ) {
			const auto due = controls.due( double( i ) / hz, tick );
			for ( ; tick < due; ++tick ) {
				const auto cmd = controls.consume( tick, camera );
				const auto wish = worldWish( 0, cmd.forward, cmd.side );
				const auto stamp = commandStamp( tick, wish, cmd.sprint, cmd.jump, cmd.dash, 0, camera.yaw,
												 camera.pitch, camera.zoom, !tick );
				if ( hz == 10 )
					tape.at( tick ) = stamp;
				else
					assert( tape.at( tick ) == stamp );
			}
		}
		assert( tick == tape.size() );
	}
	for ( size_t i = 0; i < tape.size(); i += 2 )
		for ( size_t tick : { i, i + 1 } ) {
			const bool moving = tick >= 24 && tick < ( dash ? 360u : 240u );
			const V2 wish{ float( moving ), 0.f };
			const auto stamp = [&]( bool jumpEdge, bool dashEdge ) {
				return commandStamp( tick, wish, moving, jumpEdge, dashEdge, 0, 1.57f, .128f, 1.13f, !tick );
			};
			const bool jumpEdge = tick == ( dash ? 191u : 120u );
			const bool dashEdge = dash && tick == 122;
			assert( tape[tick] == stamp( jumpEdge, dashEdge ) );
			assert( tape[tick] != stamp( !jumpEdge, dashEdge ) );
			assert( tape[tick] != stamp( jumpEdge, !dashEdge ) );
		}
}

static void poseReplay() {
	M4 bones[18]{};
	V4 muscles[28]{}, skirt[48]{}, hair[6]{};
	const auto stamp = [&]() { return poseStamp( bones, muscles, skirt, hair ); };
	const auto start = stamp();
	bones[17].columns[3].y = 1;
	assert( stamp() != start );
	bones[17].columns[3].y = 0;
	muscles[27].w = .5f;
	assert( stamp() != start );
	muscles[27].w = 0;
	skirt[47].z = 1;
	assert( stamp() != start );
	skirt[47].z = 0;
	hair[5].x = 1;
	assert( stamp() != start );
	hair[5].x = 0;
	assert( stamp() == start );
}

static void exerciseTape() {
	bool unknown = false;
	try {
		PlayerRoute invalid( "kerb-extra" );
		(void)invalid;
	} catch ( const std::invalid_argument& ) {
		unknown = true;
	}
	assert( unknown );
	assert( PlayerRoute( "kerb" ).frames() == 360 );
	unsigned all = 0;
	for ( auto item : PlayerRoute::cases ) {
		PlayerRoute route( item.name );
		assert( route.plan.mark == item.mark );
		std::vector<uint64_t> reference( route.frames() * 2 );
		for ( unsigned hz : { 10, 30, 60, 120 } ) {
			Controls controls;
			RouteCamera camera;
			route.enqueue( controls );
			TestRoute test( item.seconds, TestRoute::Action::Player );
			uint64_t tick = 0;
			for ( unsigned frame = 1; frame <= item.seconds * hz; ++frame ) {
				const auto due = controls.due( double( frame ) / hz, tick );
				for ( ; tick < due; tick++ ) {
					auto in = test.consume( controls, tick, camera );
					if ( item.test == PlayerRoute::Move::Wharf ) {
						assert( item.mark == StartMark::Staith && item.seconds == 8 );
						assert( in.forward == 0 && in.side == -( tick >= 34 && tick < 732 ) );
						assert( in.sprint == ( tick >= 84 && tick < 499 ) );
						assert( !in.dash && !in.jump && !in.focus && !in.intent.pressed && !in.intent.held );
						auto samples = [&]( int start, int count ) {
							return std::clamp( int( tick ) + 1 - start, 0, count );
						};
						const float yaw = ( -2 * samples( 7, 131 ) + 3 * samples( 746, 152 ) ) * .006f;
						const float pitch = -( samples( 7, 46 ) + samples( 746, 32 ) ) * .005f;
						assert( std::abs( camera.yaw - yaw ) < 2.e-5f &&
								std::abs( camera.pitch - pitch ) < 1.e-5f && camera.zoom == 1 );
					}
					if ( item.test == PlayerRoute::Move::Staith ) {
						static_assert( unsigned( StartMark::Staith ) == 10 );
						assert( item.mark == StartMark::Staith && item.seconds == 11 &&
								PlayerStart::fixed( item.mark ) );
						auto launch = PlayerStart::station( item.mark );
						assert( simd_all( launch.cm == V3{ 12540, 2540, 0 } ) && launch.yaw == 0 );
						assert( in.forward == ( tick >= 24 && tick < 118 ) );
						assert( in.side == -( tick >= 96 && tick < 1040 ) );
						assert( !in.sprint && !in.dash && !in.jump && !in.focus && !in.intent.pressed &&
								!in.intent.held );
						const float expected = .005f * float( std::clamp( int( tick ) - 34, 0, 70 ) );
						assert( std::abs( camera.pitch - expected ) < 1.e-5f && camera.yaw == 0 &&
								camera.zoom == 1 );
					}
					if ( item.test == PlayerRoute::Move::Kerb ) {
						assert( item.mark == StartMark::Quay && item.seconds == 6 &&
								PlayerStart::fixed( item.mark ) );
						assert( simd_all( PlayerStart::station( item.mark ).cm == V3{ 10545, 2470, 0 } ) );
						assert( in.forward == -( tick >= 30 && tick < 175 ) );
						assert( in.side == ( tick >= 144 && tick < 588 ) );
						assert( !in.sprint && !in.jump && !in.dash && !in.parry && !in.focus &&
								!in.intent.pressed && !in.intent.held );
						const float expected = .005f * float( std::clamp( int( tick ) - 7, 0, 84 ) );
						assert( std::abs( camera.pitch - expected ) < 1.e-5f && camera.yaw == 0 &&
								camera.zoom == 1 );
					}
					if ( item.test == PlayerRoute::Move::Towpath ) {
						static_assert( unsigned( StartMark::GalleryEdge ) == 8 &&
									   unsigned( StartMark::Quay ) == 9 );
						static_assert( !PlayerStart::fixed( StartMark::Applause ) &&
									   !PlayerStart::fixed( StartMark::Count ) );
						assert( item.mark == StartMark::Quay && item.seconds == 6 &&
								PlayerStart::fixed( item.mark ) );
						auto launch = PlayerStart::station( item.mark );
						assert( simd_all( launch.cm == V3{ 10545, 2470, 0 } ) && launch.yaw == 0 );
						assert( in.forward == ( tick >= 30 && tick < 145 ) );
						assert( in.side == ( tick >= 116 && tick < 554 ) );
						assert( !in.sprint && !in.dash && !in.jump && !in.focus && !in.intent.pressed &&
								!in.intent.held );
					}
					using Move = PlayerRoute::Move;
					if ( item.side || item.forward ) {
						assert( item.mark == StartMark::ClearLane );
						const auto active = [&]( unsigned a, unsigned b ) { return tick >= a && tick < b; };
						const bool pace = item.test == Move::Stride || item.test == Move::Sneak;
						const bool dash = item.test == Move::Burst;
						const bool walk = item.test == Move::JumpWalk;
						const bool run = item.test == Move::JumpRun;
						const bool dodge = item.test == Move::Dodge || item.test == Move::Sidestep;
						assert( item.seconds == ( pace ? 7u : 5u ) );
						const bool travel = ( pace && active( 174, 496 ) ) || ( dash && active( 80, 164 ) ) ||
											( walk && active( 65, 215 ) ) || ( run && active( 62, 247 ) ) ||
											( dodge && active( 98, 107 ) );
						const auto sign = []( float value ) { return ( value > 0 ) - ( value < 0 ); };
						assert( sign( in.forward ) == ( travel ? item.forward : 0 ) );
						assert( sign( in.side ) == ( travel ? item.side : 0 ) );
						assert( std::abs( in.side * item.forward - in.forward * item.side ) < 1.e-5f );
						assert( in.sprint == ( ( pace && active( 250, 371 ) ) || ( run && active( 60, 250 ) ) ) );
						assert( in.jump == ( ( walk && tick == 138 ) || ( run && tick == 133 ) ) );
						assert( in.dash == ( dash && tick == 86 ) );
						assert( !in.focus && !in.parry );
						const auto action = PlayerIntent::bit( item.test == Move::Sneak ? ActionKey::Crouch :
															   item.test == Move::Dodge ? ActionKey::Roll :
																						  ActionKey::Step );
						const bool fire = ( item.test == Move::Sneak && tick == 22 ) || ( dodge && tick == 99 );
						const bool hold = ( item.test == Move::Sneak && active( 22, 574 ) ) ||
										  ( dodge && active( 99, 101 ) );
						assert( in.intent.held == ( hold ? action : 0 ) );
						assert( in.intent.pressed == ( fire ? action : 0 ) );
					}
					if ( item.test == Move::JumpUp || item.test == Move::StepBack ) {
						assert( !in.sprint && !in.focus && !in.parry && !in.dash && !in.forward && !in.side );
						assert( in.jump == ( item.test == Move::JumpUp && tick == 138 ) );
						const auto bit = item.test == Move::StepBack ? PlayerIntent::bit( ActionKey::Step ) : 0;
						assert( in.intent.pressed == ( tick == 99 ? bit : 0 ) );
						assert( in.intent.held == ( tick >= 99 && tick < 101 ? bit : 0 ) );
					}
					if ( item.test == Move::VaultRight || item.test == Move::VaultClose ) {
						assert( !in.sprint && !in.jump && !in.dash && !in.focus && !in.parry );
						const bool right = item.test == Move::VaultRight;
						const auto reach = right ? 180u : 230u;
						const bool tilt = right && tick >= reach && tick < reach + 2;
						assert( in.side <= 0 && ( in.side < 0 ) == tilt );
						assert( in.forward >= 0 && ( in.forward > 0 ) ==
													  ( tilt || ( !right && tick >= 103 && tick < 151 ) ) );
						const auto bits = tick == 5 ? PlayerIntent::bit( ActionKey::Stow ) :
										  tick == reach ? PlayerIntent::bit( ActionKey::Traverse ) : 0;
						assert( in.intent.pressed == bits );
					}
					if ( item.test == Move::ApplauseRecall || item.test == Move::ApplauseRelease ||
						 item.test == Move::ApplauseRest || item.test == Move::ApplauseOther ) {
						assert( item.mark == StartMark::Applause && item.seconds == 3 );
						const unsigned edge = item.test == Move::ApplauseRecall	   ? 187u
											  : item.test == Move::ApplauseRelease ? 189u
											  : item.test == Move::ApplauseOther   ? 194u
																				   : 360u;
						const auto bit = PlayerIntent::bit(
							item.test == Move::ApplauseOther ? ActionKey::BackCut : ActionKey::Cut );
						assert( in.parry == ( tick == 87 ) && in.intent.pressed == ( tick == edge ? bit : 0 ) );
						assert( in.intent.held == ( tick >= edge && tick < edge + 2 ? bit : 0 ) );
						assert( !in.forward && !in.side && !in.dash && !in.sprint && !in.jump && !in.focus );
						assert( camera.pitch == 0 && camera.yaw == 0 && camera.zoom == 1 );
					}
					if ( item.test == Move::OpenPace ) {
						assert( item.mark == StartMark::ClearLane && item.seconds == 11 );
						assert( in.forward == float( tick >= 72 && tick < 900 ) && in.side == 0.f );
						assert( in.sprint == ( tick >= 300 && tick < 475 ) && in.dash == ( tick == 681 ) );
						assert( !in.jump && !in.parry && !in.focus && !in.intent.held && !in.intent.pressed );
					}
					if ( item.test == Move::LowPace ) {
						assert( item.mark == StartMark::Street && item.seconds == 14 );
						const auto x = PlayerIntent::bit( ActionKey::Crouch );
						assert( in.intent.held == ( tick >= 54 && tick < 1390 ? x : 0 ) );
						assert( in.intent.pressed == ( tick == 54 ? x : 0 ) );
						const float expected = tick >= 185 && tick < 1280 ? 1.f : 0.f;
						assert( std::abs( in.forward - expected ) < 1.e-6f && in.side == 0.f );
						assert( in.sprint == ( tick >= 498 && tick < 918 ) );
						assert( !in.dash && !in.jump && !in.parry && !in.focus );
					}
					if ( item.test == PlayerRoute::Move::Promenade ) {
						assert( item.mark == StartMark::Street && item.seconds == 24 );
						assert( in.side == -( tick >= 30 && tick < 225 ) );
						assert( in.forward == ( tick >= 194 && tick < 2676 ) );
						assert( in.sprint == ( tick >= 300 && tick < 2496 ) );
						assert( !in.dash && !in.jump && !in.focus && !in.intent.pressed && !in.intent.held );
					}
					auto id = commandStamp( tick, worldWish( 0, in.forward, in.side ), in.sprint, in.jump,
											in.dash, 0, 0, 0, 1, !tick, in.parry, in.focus, in.intent );
					if ( hz == 10 )
						reference.at( tick ) = id;
					else
						assert( reference.at( tick ) == id );
					all |= in.intent.pressed;
				}
			}
			assert( tick == reference.size() );
		}
	}
	assert( all == ( 1u << PlayerIntent::count ) - 1u );
}
int main() {
	exerciseTape();
	jumpTape( false );
	jumpTape( true );
	poseReplay();
	const auto stamp = commandStamp( 445, {}, false, false, false, 0, .10f, .14f, .51f, true );
	assert( stamp != commandStamp( 445, {}, false, true, false, 0, .10f, .14f, .51f, true ) );
	assert( stamp != commandStamp( 445, {}, false, false, true, 0, .10f, .14f, .51f, true ) );
	assert( stamp != commandStamp( 445, {}, false, false, false, 0, .10f, .15f, .51f, true ) );
	assert( stamp != commandStamp( 445, {}, false, false, false, 0, .10f, .14f, .52f, true ) );
	assert( stamp != commandStamp( 445, {}, false, false, false, 0, .10f, .14f, .51f, false ) );
	assert( stamp != commandStamp( 446, {}, false, false, false, 0, .10f, .14f, .51f, true ) );
	PictureHistory history;
	for ( int i = 0; i < 9; ++i ) {
		history.command( i == 4 || i == 8 );
		if ( i % 2 || i == 8 ) {
			const bool cut = i == 1 || i == 5 || i == 8;
			assert( history.accepts( cut ? 0 : .81f ) && !history.accepts( cut ? .81f : 0 ) );
			history.emitted();
		}
	}
	for ( int i = 0; i <= 1024; ++i ) {
		FibreDensity group( i / 1024.f );
		auto& w = group.width;
		assert( w[0] == 1 && w[1] == 1 );
		assert( std::abs( 2 * w[4] + w[5] + w[2] - 4 ) < .00001f );
		assert( std::abs( 8 * w[4] + 4 * w[5] + 2 * w[6] + w[7] + w[3] - 16 ) < .00005f );
		for ( unsigned k = 0; k < 4; ++k )
			assert( ( w[4 + k] == 0 ) == ( k < group.stage ) );
	}
	Visibility volume( matrix_identity_float4x4 );
	assert( volume.intersects( V3{ -2, -2, -2 }, V3{ 2, 2, 2 } ) );
	assert( volume.intersects( V3{ 1, 1, 1 }, V3{ 1, 1, 1 } ) );
	assert( volume.intersects( V3{ -.5f, -.2f, -.3f }, V3{ .3f, .4f, 0 } ) );
	for ( int i = 0; i < 3; ++i )
		for ( float sign : { -1.f, 1.f } ) {
			V3 corner = { 0, 0, .5f };
			corner[i] = sign * 2.f;
			assert( !volume.intersects( corner - .25f, corner + .25f ) );
		}
	for ( int hz : { 10, 30, 60, 120 } ) {
		const TestRoute route( 5 );
		Controls controls;
		controls.start( 0, 0 );
		RouteCamera camera;
		int walking = 0, turns = 0;
		uint64_t ticks = 0;
		for ( int i = 0; i <= 5 * hz; ++i ) {
			if ( i >= hz && i < hz + hz / 4 )
				continue;
			auto due = controls.due( double( i ) / hz, ticks );
			for ( ; ticks < due; ++ticks ) {
				const float yaw = camera.yaw;
				const auto command = route.consume( controls, ticks, camera );
				walking += int( command.forward );
				turns += int( camera.yaw > yaw );
			}
		}
		assert( ticks == 600 && walking == 408 && turns == 300 );
		assert( ticks == route.durationTicks && !controls.stats().outstandingTicks );
		assert( controls.stats().cappedDraws && controls.stats().subframeEvents == 2 );
		assert( std::abs( camera.yaw - .35f ) < 2.e-6f );
	}
	// Reordering fixtures, changing the stream origin and exchanging the
	// two ranks must leave the same weights attached to physical sources.
	const V4 a{ 300, 0, 150, 1 }, b{ -300, 0, 150, 1 };
	std::array<V4, 2> pair{ a, b };
	const V3 receiver{ 0, 0, 150 };
	assert( simd_all( LampPair( {}, {}, receiver ).weight == V2{} ) );
	assert( simd_all( LampPair( std::span( pair ).first( 1 ), {}, receiver ).weight == V2{ 1, 0 } ) );
	float previous = 0.f;
	for ( int cm = -50; cm <= 50; cm++ ) {
		const V3 feet = receiver + V3{ float( cm ), 0, 0 };
		const LampPair one( pair, {}, feet );
		const V3 shift{ 2500, -2500, 0 };
		std::swap( pair[0], pair[1] );
		const LampPair other( pair, shift, feet - shift );
		const float w = one.weight[one.lights[0].x > 0 ? 0 : 1];
		const float again = other.weight[other.lights[0].x + shift.x > 0 ? 0 : 1];
		assert( w == again && w >= previous && w - previous < .05f );
		assert( one.weight.x + one.weight.y == 1.f );
		if ( !cm )
			assert( w == .5f );
		previous = w;
	}
	assert( previous == 1.f );
	std::array<V4, 3> triple{ a, b, V4{ 0, 300, 150, 1 } };
	assert( simd_all( LampPair( triple, {}, receiver ).weight == V2{} ) );
	// Orthogonal lobes must vanish at a three-way tie in either order.
	auto signal = [&]( V3 point ) {
		const LampPair lamps( triple, {}, point );
		V3 value{ 0, 0, lamps.hair.z };
		for ( int j = 0; j < 2; ++j ) {
			const V3 d = lamps.lights[j].xyz - point;
			const float energy =
				lamps.hair[j] * lamps.lights[j].w * 240000.f / ( 32000.f + simd_length_squared( d ) );
			value.xy += energy * simd_normalize( d.xy );
			value.z += energy;
		}
		return value;
	};
	auto last = signal( receiver - V3{ 10, 0, 0 } );
	for ( int i = -99; i <= 100; ++i ) {
		const V3 p = receiver + V3{ float( i ) / 10.f, 0, 0 };
		auto sample = signal( p );
		assert( simd_distance( sample, last ) < .02f && sample.z > 3.8f );
		std::rotate( triple.begin(), triple.begin() + 1, triple.end() );
		assert( simd_distance( sample, signal( p ) ) < .00001f );
		if ( i == 0 )
			assert( simd_length( sample.xy ) < .0001f );
		last = sample;
	}
	std::array<V4, 7> seven;
	seven.fill( a );
	const LampPair full( seven, {}, receiver );
	assert( full.hair.z > 3.8f && full.hair.w > 11.f );
	// A single primary and six runners-up. Selection of the second
	// depth map must not change the first when its colour becomes zero.
	seven.front().w = 1.f / .88f;
	float priorWeight = -1;
	for ( int i = -20; i <= 20; ++i ) {
		seven[1].w = 1.f / ( 1.f + .0001f * i );
		auto reverse = seven;
		std::reverse( reverse.begin(), reverse.end() );
		const LampPair lamps( seven, {}, receiver ), backwards( reverse, {}, receiver );
		assert( lamps.weight.x == backwards.weight.x );
		assert( priorWeight < 0 || std::abs( lamps.weight.x - priorWeight ) < .002f );
		priorWeight = lamps.weight.x;
	}
	assert( gasHeightGain( -225 ) == 0 && gasHeightGain( 410 ) == 0 && gasHeightGain( 0 ) == 1 );
	for ( int cm = -226; cm <= 410; ++cm )
		assert( std::abs( gasHeightGain( cm + 1 ) - gasHeightGain( cm ) ) < .012f );
	FineLights grid;
	V3 origin = { 2500, -2500, 0 };
	std::vector<V4> gas = { V4{ 2500, -2600, 290, 1 }, V4{ 1520, -2900, 190, 2 }, V4{ 2700, -2400, 380, .8f },
							V4{ 1300, -2850, 240, .4f } };
	grid.build( gas, origin );
	for ( int y = -2400; y <= 2400; y += 32 )
		for ( int x = -3200; x <= 3200; x += 32 ) {
			V3 p = { float( x ), float( y ), 160 };
			auto interval = grid.range( p );
			for ( V4 l : gas ) {
				l.xyz -= origin;
				if ( simd_distance( l.xyz, p ) > LightReachCm )
					continue;
				unsigned matches = 0;
				for ( unsigned i = interval.x; i < interval.y; ++i )
					matches += simd_equal( l, grid.lamps[grid.ids[i]] );
				assert( matches == 1 );
			}
		}
	grid.build( {}, origin );
	assert( grid.offsets.back() == 0 && grid.lamps.size() == 1 );
	std::puts( "Fixed test route at 10/30/60/120 Hz and light bins across boundaries passed" );
}
