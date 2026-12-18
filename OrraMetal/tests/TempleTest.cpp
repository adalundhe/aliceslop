#include "Game/Characters/Nell/TempleMotion.hpp"
#include "Game/Characters/Nell/Crown.hpp"
#include <array>
#include <cstdio>
#include <cstring>

namespace {
using namespace orra;
void require( bool ok, const char* detail ) {
	if ( !ok )
		throw std::runtime_error( detail );
}

struct Fixture {
	TempleMotion drive;
	TempleState pose{};
	CollarPose collar{};
	Fixture() {
		for ( int d = 0; d < 2; ++d )
			collar.stone[d] = { .96f, d ? 7.2f : -7.2f, 147.7f, 1.f };
	}
	void tick( TempleHand hand, float yaw = 0, bool reset = false ) {
		drive.step( matrix_identity_float4x4, matrix_identity_float4x4, {}, yaw, hand, collar, reset, pose );
	}
};
V3 point( const TempleState& pose, int g, int j ) {
	V3 slope{ 0, 0, -1 };
	const bool arch = g == 6 || g == 7;
	const auto bank = g < 6 ? g + 1 : arch ? 7 : g < 12 ? 9 : g - 11;
	return templePoint( pose, bank, j * ( arch ? ArchExtent / 9.f : TempleMotion::spacing ),
						TempleMotion::bind[g][j], slope, g >= 12 );
}
void sweep() {
	Fixture active, away, replay;
	active.tick( {} );
	away.tick( {} );
	replay.tick( {} );
	const float start = point( active.pose, 0, 7 ).x;
	float travel = 0, miss = 0, vel = 0, arch = 0, release = 0;
	for ( int tick = 0; tick < 680; ++tick ) {
		// Synthetic one-pad chord, withdrawal and undisturbed settle.
		TempleHand hand{};
		const float t = std::clamp( ( tick - 20 ) / 70.f, 0.f, 1.f );
		const float y = std::max( 0.f, ( 20 - tick ) * .17f ) + std::max( 0.f, ( tick - 95 ) * .12f );
		hand.tip[1] = { 5.46f - 8.f * t, -6.95f - 1.56f * t - y, 157.35f - 1.3f * t };
		hand.joint[1] = hand.tip[1] + V3{ .55f, -1.35f, -1.4f };
		const auto before = point( active.pose, 0, 7 );
		active.tick( hand );
		replay.tick( hand );
		require( !std::memcmp( &active.pose, &replay.pose, sizeof( TempleState ) ), "Temple replay differs" );
		hand.tip[1].y -= 9.f;
		hand.joint[1].y -= 9.f;
		away.tick( hand );
		const auto after = point( active.pose, 0, 7 );
		require( std::isfinite( simd_length( after ) ), "Nonfinite temple centre" );
		vel = std::max( vel, simd_distance( before, after ) );
		travel = std::max( travel, start - after.x );
		miss = std::max( miss, start - point( away.pose, 0, 7 ).x );
		arch = std::max( arch, simd_length( active.pose.shift[6][2].xyz ) );
		if ( tick == 120 )
			release = start - after.x;
		for ( int g = 0; g < 18; g++ ) {
			require( simd_all( point( active.pose, g, 0 ) == TempleMotion::bind[g][0] ), "Moved temple root" );
			if ( g == 6 || g == 7 )
				require( simd_all( point( active.pose, g, 9 ) == TempleMotion::bind[g][9] ), "Moved arch tie" );
		}
	}
	std::printf( "Temple guide travel %.3f, miss %.3f, residual on peel %.3f, peak %.3f cm, arch %.3f cm\n",
				 travel, miss, release, vel, arch );
	require( travel > 5.f && release > 2.f && vel < .45f && miss < .18f && arch > .02f,
			 "Missed touch, early recoil or snapped lock" );
	require( simd_distance( point( active.pose, 0, 7 ), point( away.pose, 0, 7 ) ) < .05f,
			 "Temple failed to settle" );
	Fixture turn;
	turn.tick( {} );
	for ( int i = 0; i < 25; ++i )
		turn.tick( {}, .025f * i );
	require( simd_length( turn.pose.shift[4][8] ) > .15f, "Skipped rotational drive" );
	turn.tick( {}, .6f, true );
	require( simd_length( turn.pose.shift[4][8] ) == 0.f, "Relocation dragged curl" );
	auto old = turn.pose;
	TempleHand bad{};
	bad.tip[2].x = NAN;
	try {
		turn.tick( bad );
		throw std::runtime_error( "Accepted missing finger" );
	} catch ( const std::invalid_argument& ) {
	}
	require( !std::memcmp( &old, &turn.pose, sizeof( TempleState ) ), "Failed pose leaked to ribbons" );
}

void obliquePad() {
	const V3 a{ 0, 0, 0 }, b{ 4, 0, 0 };
	const auto crossing = closestPad( a, b, V3{ -1, -1, 0 }, V3{ 6, 2, 0 } );
	require( simd_distance( crossing, V2{ .5f, .5f } ) < 1.e-5f, "Missed oblique digit crossing" );
	const auto parallel = closestPad( a, b, V3{ 5, .2f, 0 }, V3{ 2, 0, 0 } );
	require( simd_all( parallel == V2{ 1, 0 } ), "Wrong end of parallel digit" );
	const auto dot = closestPad( a, b, V3{ 3, 1, 0 }, V3{} );
	require( simd_all( dot == V2{ .75f, 0 } ), "Collapsed contact axis" );
	Fixture f;
	f.tick( {} );
	const auto old = f.pose;
	const auto frame = matrix_identity_float4x4;
	for ( unsigned i = 0; i < 4; ++i ) {
		auto attach = frame;
		auto collar = f.collar;
		if ( i == 0 )
			attach.columns[0].x *= 2;
		if ( i == 1 )
			collar.stone[1].y = NAN;
		try {
			f.drive.step( attach, frame, {}, 0, {}, collar, false, f.pose, V3{ 0, i == 2 ? NAN : 0.f, 0 },
						  i == 3 ? -1 : 0 );
			throw std::runtime_error( "Invalid temple input accepted" );
		} catch ( const std::invalid_argument& ) {
			require( !std::memcmp( &old, &f.pose, sizeof( old ) ), "Invalid input changed the temple pose" );
		}
	}
	for ( float angle : { 1.5707963f, 3.14159265f } ) {
		auto tilted = simd_matrix4x4( simd_quaternion( angle, V3{ 1, 0, 0 } ) );
		auto collar = f.collar;
		for ( auto& stone : collar.stone )
			stone = simd_mul( tilted, stone );
		for ( int tick = 0; tick < 120; ++tick )
			f.drive.step( tilted, tilted, {}, 0, {}, collar, tick == 0, f.pose );
		f.drive.visit( [&]( double v ) { require( std::isfinite( v ), "Nonfinite elevated temple" ); } );
		for ( int g = 0; g < 18; ++g ) {
			require( simd_all( f.pose.shift[g][0].xyz == V3{} ), "Released an elevated follicle" );
			if ( g == 6 || g == 7 )
				require( simd_all( f.pose.shift[g][9].xyz == V3{} ), "Elevated arch lost its tie" );
		}
	}
}

void bilateral() {
	// Sweep either temple under the same changing pitch and world yaw.
	// Differencing a no-contact run removes ordinary head inertia.
	using Support = CrownMotion<NellGroom::Side>;
	constexpr V3 pivot{ 0, 0, 147 };
	for ( int side = 0; side < 2; ++side ) {
		const float sign = side ? 1.f : -1.f;
		Fixture hot, cold;
		float front = 0, curl = 0, arch = 0, hanging = 0, backed = 0, other = 0;
		for ( int i = 0; i < 166; ++i ) {
			const float f = std::clamp( ( i - 20 ) / 76.f, 0.f, 1.f );
			const float far = std::max( 0.f, 20.f - i ) * .2f + std::max( 0.f, i - 96.f ) * .14f;
			const float pitch = .19f * std::sin( .022f * i );
			M4 head = simd_matrix4x4( simd_quaternion( pitch, V3{ 0, 1, 0 } ) );
			head.columns[3].xyz = pivot - simd_mul( head, simd_make_float4( pivot, 1.f ) ).xyz;
			TempleHand hand{};
			hand.tip[1] = { 5.6f - 8.f * f, sign * ( 6.85f + 1.72f * f + far ), 157.55f - 1.53f * f };
			hand.joint[1] = hand.tip[1] + V3{ .5f, sign * 1.35f, -1.4f };
			auto step = [&]( Fixture& x, TempleHand pads ) {
				auto collar = x.collar;
				for ( auto& s : collar.stone )
					s = simd_mul( head, s );
				x.drive.step( head, matrix_identity_float4x4, V3{ .03f * i, 0, 0 }, sign * .003f * i, pads,
							  collar, false, x.pose );
			};
			step( hot, hand );
			step( cold, {} );
			require( !crownActive( cold.pose.support ), "Remote motion drove either support" );
			const auto bind = Support::rest( 5, 5, -sign );
			V3 tangent{ 1, 0, 0 };
			backed = std::max( backed, simd_distance( crownPoint( hot.pose, 3.f, bind, tangent ), bind ) );
			for ( int g = 0; g < 18; ++g ) {
				const float travel = simd_distance( point( hot.pose, g, 4 ), point( cold.pose, g, 4 ) );
				require( std::isfinite( travel ), "Non-finite hand response" );
				auto& peak = ( negativeTemple( g ) != ( side == 0 ) ) ? other
							 : g < 6								  ? hanging
							 : g < 8								  ? arch
							 : g < 12								  ? curl
																	  : front;
				peak = std::max( peak, travel );
			}
		}
		std::printf( "Side %d hanging %.3f, arch %.3f, curl %.3f, brow %.3f, backed %.3f, far %.3f cm\n", side,
					 hanging, arch, curl, front, backed, other );
		require( hanging > .5f && arch > .035f && curl > .13f && front > .5f && backed > .15f && other < .002f,
				 "Contact moved a remote lock or missed a near one" );
	}
	Fixture both;
	both.tick( {} );
	for ( int i = 0; i < 90; ++i ) {
		TempleHand hand{};
		for ( int d = 0; d < 2; ++d ) {
			if ( ( d == 0 && i >= 40 ) || ( d == 1 && i < 37 ) )
				continue;
			const float sign = d ? 1.f : -1.f;
			hand.tip[d] = Support::rest( 5, 5, -sign ) + V3{ .08f, sign * .09f, 0.f };
			hand.joint[d] = hand.tip[d] + V3{ .4f, sign * 1.3f, -1.4f };
		}
		both.tick( hand );
		if ( i == 44 )
			require( both.pose.support.left.bounds.w > 0.f && both.pose.support.right.bounds.w > 0.f,
					 "Second approach dropped the first contact's recovery" );
	}
}
void tangent() {
	TempleState pose{};
	for ( int i = 1; i <= 12; ++i )
		pose.shift[0][i] = { -.75f * i, -.16f * i, .24f * i, 0.f };
	const auto shaft = []( float arc ) { return V3{ 5.f, -6.f, 160.f - arc }; };
	const auto inspect = [&]( float arc ) {
		V3 t{ 0, 0, -1 }, a = t, b = t;
		const float h = .01f;
		const auto p = templePoint( pose, 1, arc, shaft( arc ), t );
		const auto back = templePoint( pose, 1, arc - h, shaft( arc - h ), a );
		const auto front = templePoint( pose, 1, arc + h, shaft( arc + h ), b );
		require( simd_distance( t, ( front - back ) / ( 2.f * h ) ) < .003f,
				 "Released temple tangent lost its shaft" );
		return p;
	};
	const auto root = inspect( .47f );
	require( root.x > 4.94f, "Lost temple release taper" );
	for ( float arc : { 2.35f, 4.76f, 10.4f, 12.6f, 16.4f, 23.8f } )
		inspect( arc );
	// A moving pad lifts the very same displaced point checked above.
	constexpr float sample = 4.76f;
	const auto p = inspect( sample );
	pose.finger[0] = simd_make_float4( p + V3{ .5f, -.47f, .26f }, .62f );
	pose.axis[0] = { .3f, -.8f, -1.f, 1.f / 1.09f };
	require( inspect( sample ).y > p.y + .04f, "Missing follower pressure" );
}

void contactDerivative() {
	// Rotate pressure off the head normal on a forelock and sample
	// the same point on each side of an arch and a shorter ear curl.
	for ( int g : { 6, 7, 8, 9, 10, 11, 12, 15 } ) {
		const float sign = negativeTemple( g ) ? -1.f : 1.f;
		const unsigned bank = g < 8 ? 7 : g < 12 ? 9 : g - 11;
		const float step = bank == 7 ? ArchExtent / 9.f : TempleMotion::spacing;
		const V3 first = TempleMotion::bind[g][2], second = TempleMotion::bind[g][3];
		V3 d = ( second - first ) / step;
		const V3 bind = first + .43f * ( second - first );
		TempleState pose{};
		pose.shift[g][2] = { .26f, .05f * sign, .17f, 0 };
		pose.shift[g][3] = { .33f, .21f * sign, -.1f, .25f };
		pose.finger[1] = simd_make_float4( bind + V3{ .17f, .57f * sign, -.22f }, .61f );
		pose.axis[1] = { .35f, sign * .17f, -1.f, 1.f / 1.1225f };
		auto sample = [&]( float h, V3& t ) {
			return templePoint( pose, bank, 2.43f * step + h, bind + h * d, t, g >= 12 );
		};
		V3 a = d, b = d, t = d;
		const auto middle = sample( 0, t );
		constexpr float h = .008f;
		const auto r = sample( h, a ), l = sample( -h, b );
		require( simd_distance( t, ( r - l ) / ( 2.f * h ) ) < .006f,
				 "Lost sloping finger or secondary guide derivative" );
		pose.finger[1] = {};
		auto off = d;
		require( simd_distance( middle, sample( 0, off ) ) > .01f, "Detached finger on a free lock" );
	}
}
void hoop() {
	// A released point reached this gap between the ear and drop during
	// a step out of the brush. Replay the final projection at its hinge.
	TempleState pose{};
	pose.stone[0] = { .872236f, -6.514373f, 147.802887f, 1.f };
	const V3 bind{ 1.12647f, -7.345217f, 148.54471f }, down{ 0, 0, -1 };
	constexpr float arc = 13.359f;
	V3 t = down, a = down, b = down;
	const auto p = templePoint( pose, 2, arc, bind, t );
	const auto radius = simd_length( ( p - V3{ .6f, -7.1f, 149.1f } ) / V3{ .89f, .64f, 1.44f } );
	require( radius >= 1.f, "Released hair entered the hoop" );
	const auto back = templePoint( pose, 2, arc - .01f, bind - .01f * down, a );
	const auto front = templePoint( pose, 2, arc + .01f, bind + .01f * down, b );
	require( simd_distance( t, ( front - back ) / .02f ) < .003f, "Hoop correction lost the hair tangent" );
}

void supported() {
	Fixture hot, cold, replay;
	hot.tick( {} );
	cold.tick( {} );
	replay.tick( {} );
	const auto bind = CrownMotion<NellGroom::Side>::rest( 5, 6, 1.f );
	auto sample = [&]( const TempleState& pose, float arc ) {
		V3 slope{ 1, 0, 0 };
		return crownPoint( pose, arc, bind, slope );
	};
	float deflection = 0, wake = 0, carry = 0, step = 0, first = 0;
	V3 previous = bind;
	for ( int i = 0; i < 350; ++i ) {
		// A reverse pass towards the forehead, followed by a pure
		// normal peel. No brush controller is present in this fixture.
		TempleHand hand{};
		const float u = std::clamp( ( i - 15 ) / 45.f, 0.f, 1.f );
		const float far = std::max( 0.f, ( 15 - i ) * .17f ) + std::max( 0.f, ( i - 60 ) * .13f );
		hand.tip[2] = bind + V3{ -2.8f + 3.3f * u, -.16f - far, .15f };
		hand.joint[2] = hand.tip[2] + V3{ .55f, -1.35f, -1.4f };
		hot.tick( hand );
		replay.tick( hand );
		require( !std::memcmp( &hot.pose, &replay.pose, sizeof( TempleState ) ), "Crown replay differs" );
		hand.tip[2].y -= 9.f;
		hand.joint[2].y -= 9.f;
		cold.tick( hand );
		require( simd_all( sample( hot.pose, 0.f ) == bind ), "Moved a follicle" );
		require( simd_all( sample( cold.pose, 3.f ) == bind ), "Distant pass drove support" );
		auto p = sample( hot.pose, 4.f );
		step = std::max( step, simd_distance( p, previous ) );
		deflection = std::max( deflection, simd_distance( p, bind ) );
		first = std::max( first, simd_distance( sample( hot.pose, .09f ), bind ) );
		carry = std::max( carry, float( p.x - bind.x ) );
		if ( i == 74 ) {
			wake = simd_distance( p, bind );
			auto omitted = hot.pose;
			omitted.support = {};
			require( simd_all( sample( omitted, 4.f ) == bind ), "Lost contact isolation" );
		}
		if ( i == 46 ) {
			const V3 d = simd_normalize( V3{ 1, -.3f, .65f } );
			V3 a = d, b = d, slope = d;
			constexpr float h = .01f;
			crownPoint( hot.pose, 1.4f, bind, slope );
			auto front = crownPoint( hot.pose, 1.4f + h, bind + h * d, a );
			auto back = crownPoint( hot.pose, 1.4f - h, bind - h * d, b );
			require( simd_distance( slope, ( front - back ) / ( 2.f * h ) ) < .004f, "Lost support tangent" );
		}
		previous = p;
	}
	std::printf( "Crown lift %.3f, carry %.3f, residual %.3f, first %.3f, peak %.3f cm\n", deflection, carry,
				 wake, first, step );
	require( deflection > .24f && carry > .10f && wake > .035f && first > .005f && step < .18f,
			 "Missing contact, fixed stripe or snapped support" );
	require( simd_distance( previous, bind ) < .001f, "Support did not recover" );
}

struct Knot {
	V4 p, t;
};
// A separate test asset with a single strand, a smaller support patch,
// no pendant, an unrelated root selector, reduced scalp and short intervals.
// No Nell geometry, attachments or motion controller are required.
struct TestCoil {
	static constexpr unsigned required = 1;
	static constexpr float spacing = 1.3f, gripLimit = 13.f;
	static ContactShape surface() {
		return { { -4, 7, 149, 158 },
				 149.f,
				 1.f,
				 2.f,
				 1.25f,
				 1.75f,
				 spacing,
				 0.f,
				 .1f,
				 .76f,
				 .82f,
				 .05f,
				 { 0, 2, 152 },
				 { 0, 0, 0 },
				 { 1, .7f, 1 },
				 0,
				 0,
				 0,
				 0,
				 false };
	}
	struct Shell {
		V3 center, radii;
		int side;
	};
	static constexpr Shell head[] = { { { 0, 0, 154 }, { 3, 2, 3 }, 0 } };
	static constexpr std::array<Shell, 0> trunk{};
	static constexpr V3 gem{}, handCentre{ 0, 4, 154 };
	static constexpr float shoulder = 144, archSpring = 440, rootSpring = 70, tipSpring = 22, archBend = .015f,
						   looseBend = .004f;
	static constexpr float archDamping = 28, looseDamping = 9, waterDamping = 5, guideDrag = .002f,
						   seatDepth = .31f, releaseDepth = .6f;
	static constexpr float shear = .65f, wetShear = .1f, crownSpring = 280, loadedSpring = 390,
						   crownDamping = 18, wetDamping = 4;
	static constexpr float along = .55f, across = .48f, bias = .1f, nail = .17f, knuckle = .05f, reach = 9.f;
	static constexpr float radius[]{ .42f, .44f, .41f, .39f, .51f };
	static constexpr V3 exitTangent[] = { { 0, 0, -1 } };
	static inline const auto bind = []() {
		std::array<std::array<V3, 13>, 1> p{};
		for ( int i = 0; i <= 12; ++i )
			p[0][i] = { 5.65f, -4.f, 157.f - i * spacing };
		return p;
	}();
	static inline const auto left = []() {
		std::array<std::array<float, 12>, 10> p{};
		for ( auto& row : p )
			row.fill( 4.f );
		return p;
	}();
	static inline const auto right = left;
	static bool overBrow( V3 ) { return false; }
	static unsigned loose( const Knot* k, unsigned ) { return k[0].p.z == 157.f ? 1u : 0u; }
};
struct RaisedSleeve : TestCoil {
	static constexpr Shell trunk[] = { { { 6.15f, -4.f, 139.2f }, { 1.f, 1.f, 1.f }, 0 } };
};
void sideDensity() {
	const auto response = []( float density ) {
		SideLocks<TestCoil> live;
		TempleState pose{};
		const auto frame = matrix_identity_float4x4;
		for ( int i = 0; i < 16; ++i )
			live.step( frame, frame, {}, 0, {}, {}, i == 0, pose, V3{ 2, 0, 0 }, 0, density );
		return float( pose.shift[0][12].x );
	};
	const float a = response( physics::airDensityKgM3( 38, 1 ) );
	const float b = response( physics::referenceAirKgM3 );
	const float c = response( physics::airDensityKgM3( -10, 0 ) );
	std::printf( "Side air-density response %.6f, %.6f, %.6f cm\n", a, b, c );
	require( a > 0 && a < b && b < c, "Side load ignored the shared atmosphere" );
}
void stormContact() {
	SideLocks<TestCoil> drive;
	TempleState state{};
	float ahead = 0, back = 0, peak = 0, strain = 0, span = 0;
	const auto& bind = TestCoil::bind[0];
	float arc = 0;
	for ( int j = 1; j <= 12; ++j )
		arc += simd_distance( bind[j], bind[j - 1] );
	const auto m = matrix_identity_float4x4;
	for ( unsigned i = 0; i < 480; ++i ) {
		const float x = i < 120 ? 13.f : i < 240 ? -13.f : 0.f;
		const auto before = state.shift[0][12].xyz;
		drive.step( m, m, {}, 0, {}, {}, i == 0, state, V3{ x, 0, 0 } );
		const auto now = state.shift[0][12].xyz;
		if ( i < 120 )
			ahead = std::max( ahead, float( now.x ) );
		else if ( i < 240 )
			back = std::min( back, float( now.x ) );
		peak = std::max( peak, simd_distance( now, before ) );
		require( simd_all( state.shift[0][0].xyz == V3{} ), "Wind moved the temple root" );
		span = std::max( span, simd_distance( bind[12] + now, bind[0] ) );
		for ( unsigned j = 1; j <= 12; ++j ) {
			const auto deflected = bind[j] + state.shift[0][j].xyz;
			const auto previous = bind[j - 1] + state.shift[0][j - 1].xyz;
			const auto ratio = simd_distance( deflected, previous ) / simd_distance( bind[j], bind[j - 1] );
			require( std::isfinite( ratio ), "Non-finite side strain" );
			strain = std::max( strain, std::abs( ratio - 1.f ) );
		}
	}
	const auto residual = simd_length( state.shift[0][12].xyz );
	std::printf( "Side gust +%.3f, %.3f, peak %.3f, residual %.4f cm, length %.4f of %.4f, strain %.5f%%\n",
				 ahead, back, peak, residual, span, arc, 100 * strain );
	require( ahead > .1f && back < -.1f && peak < 2.f && residual < .10f,
			 "Unbounded or unresponsive side gust" );
	require( span <= arc + .001f && strain < .003f, "Side gust stretched the guide" );
}
void stormGeometry() {
	Fixture f;
	const auto m = matrix_identity_float4x4;
	float bindDeficit = 0;
	float worst = 0, archWorst = 0, penetration = 0, speed = 0, swing = 0, stretch = 0;
	for ( int i = 0; i < 192; ++i ) {
		const float x = i < 64 ? 13.f : i < 128 ? -13.f : 0.f;
		const auto old = f.pose;
		f.drive.step( m, m, {}, 0, {}, f.collar, i == 0, f.pose, V3{ x, 0, 0 }, i < 64 ? 0.f : .75f );
		for ( int g = 0; g < 18; ++g ) {
			const auto& bind = TempleMotion::bind[g];
			const bool arch = g == 6 || g == 7;
			const float side = negativeTemple( g ) ? -1.f : 1.f;
			const int last = arch ? 9 : 12;
			const auto& nodes = f.pose.shift[g];
			require( simd_all( nodes[0].xyz == V3{} ) && ( !arch || simd_all( nodes[last].xyz == V3{} ) ),
					 "Side root or terminal moved" );
			for ( int j = 1; j <= last; ++j ) {
				const auto end = bind[j] + nodes[j].xyz;
				const auto prev = bind[j - 1] + nodes[j - 1].xyz;
				float ratio = simd_distance( end, prev ) / simd_distance( bind[j], bind[j - 1] );
				require( std::isfinite( ratio ), "Non-finite side link strain" );
				float& maxStrain = arch ? archWorst : worst;
				maxStrain = std::max( maxStrain, std::abs( ratio - 1.f ) );
				speed = std::max( speed, simd_distance( nodes[j].xyz, old.shift[g][j].xyz ) );
				swing = std::max( swing, simd_length( nodes[j].xyz ) );
				if ( arch )
					continue;
				stretch = std::max( stretch, ratio - 1.f );
				for ( const auto& shell : NellGroom::Side::head )
					if ( !shell.side || shell.side == side ) {
						auto d = ( end - shell.center * V3{ 1.f, side, 1.f } ) / shell.radii;
						if ( i == 0 )
							bindDeficit = std::max( bindDeficit, 1.f - simd_length( d ) );
						else
							penetration = std::max( penetration, 1.f - simd_length( d ) );
					}
			}
		}
	}
	std::printf( "Actual temples peak %.5f cm, swing %.5f cm, strain %.5f%%, stretch %.5f%%, arch %.5f%%, "
				 "contact deficit %.5f%%\n",
				 speed, swing, 100 * worst, 100 * stretch, 100 * archWorst, 100 * penetration );
	std::printf( "Bind deficit %.5f%%\n", 100 * bindDeficit );
	require( worst < .003f && archWorst < .003f && speed < 3.f && swing > 2.f,
			 "Side guide moved outside its stretch budget" );
	require( penetration < bindDeficit + .001f, "Loaded side guide entered a head shell" );
}
void sideRest() {
	SideLocks<TestCoil> drive;
	TempleState original{}, next{};
	auto m = matrix_identity_float4x4;
	for ( int t = 0; t < 128; ++t )
		drive.step( m, m, {}, 0, {}, {}, t == 0, original );
	require( drive.sleeping(), "Undisturbed alternate profile did not sleep" );
	const auto quiet = drive;
	next.shift[2][1].x = 2;
	next.support.right.bounds.w = 6;
	drive.step( m, m, {}, 0, {}, {}, false, next );
	require( !std::memcmp( &original, &next, sizeof( TempleState ) ),
			 "Reading a held pose left stale contact data" );
	TempleHand hand;
	hand.base[0].y = .0001f;
	drive.step( m, m, {}, 0, hand, {}, false, next );
	require( !drive.sleeping(), "A moving joint failed to wake a side lock" );
	drive = quiet;
	CollarPose collar{};
	collar.stone[1].z = .01f;
	drive.step( m, m, {}, 0, {}, collar, false, next );
	require( !drive.sleeping(), "A moving ornament failed to wake a side lock" );
	drive = quiet;
	drive.step( m, m, {}, 0, {}, {}, false, next, { 0, .01f, 0 } );
	require( !drive.sleeping(), "A wind change left locks asleep" );
	drive = quiet;
	drive.step( m, m, {}, 0, {}, {}, true, next );
	require( !drive.sleeping(), "A relocation retained stale side lock state" );
}
void elevated() {
	const auto level = []( float rise, float side ) {
		SideLocks<RaisedSleeve> drive;
		TempleState state{};
		auto chest = matrix_identity_float4x4;
		chest.columns[3].z = rise;
		chest.columns[3].x = side;
		for ( int t = 0; t < 40; ++t )
			drive.step( matrix_identity_float4x4, chest, {}, 0, {}, {}, t == 0, state );
		const auto& c = RaisedSleeve::trunk[0];
		const V3 centre = c.center + chest.columns[3].xyz;
		const auto knot = RaisedSleeve::bind[0][6] + state.shift[0][6].xyz;
		std::printf( "Sleeve raised %.2f cm, lateral %.2f cm, clearance %.4f cm, deflection %.4f cm\n", rise,
					 side, simd_distance( centre, knot ) - 1.f, state.shift[0][6].x );
		return knot;
	};
	const auto untouched = RaisedSleeve::bind[0][6];
	const auto hit = level( 10, 0 );
	require( simd_distance( level( 0, 0 ), untouched ) < .001f &&
				 simd_distance( level( 10, 3 ), untouched ) < .001f,
			 "A clear moving sleeve changed the lock" );
	require( simd_distance( hit, V3{ 6.15f, -4, 149.2f } ) > .99f && hit.x < untouched.x - .4f,
			 "Elevated support culled in the head frame" );
}

struct InvalidCoil : TestCoil {
	static ContactShape surface() {
		auto q = TestCoil::surface();
		q.pitch = 0;
		return q;
	}
};
void distinct() {
	using Range = GuideRange<TestCoil>;
	std::array<Knot, 13> knots{};
	for ( int i = 0; i <= 12; ++i )
		knots[i] = { simd_make_float4( TestCoil::bind[0][i], .012f ), { 0, 0, -1, i / 12.f } };
	const auto bank = Range::identify( knots.data(), 13 );
	require( bank == 1 && TempleRange::identify( knots.data(), 13 ) != bank, "Ignored the authored selector" );
	const Range path{ 0, 13, bank };
	GuideLight<TestCoil> light;
	light.prepare( knots, std::span( &path, 1 ), std::vector<float>( CrownSide * CrownSide * CrownSide ) );
	auto moment = [&]( const TempleState& pose ) {
		auto volume = light.sample( pose );
		double area = 0, x = 0;
		for ( size_t i = 0; i < volume.size(); ++i ) {
			area += volume[i];
			x += ( i % CrownSide ) * double( volume[i] );
		}
		return x / area;
	};
	const auto start = moment( {} );
	SideLocks<TestCoil> sim;
	TempleState pose{};
	const auto tick = [&]( auto& solver, const TempleHand& hand ) {
		solver.step( matrix_identity_float4x4, matrix_identity_float4x4, {}, 0, hand, {}, false, pose );
	};
	float peak = 0, crown = 0;
	double optical = 0;
	const auto bind = CrownMotion<TestCoil>::rest( 4, 3, 1.f );
	const auto shape = TestCoil::surface();
	for ( int i = 0; i < 160; ++i ) {
		TempleHand hand{};
		const float far = std::max( 0, 20 - i ) * .13f + std::max( 0, i - 66 ) * .17f;
		hand.tip[0] = { 6.f - std::clamp( ( i - 20 ) / 46.f, 0.f, 1.f ) * 3.4f, -4.13f - far, 153.35f };
		hand.joint[0] = hand.tip[0] + V3{ 0, -1, -1 };
		tick( sim, hand );
		V3 t{ 0, 0, -1 };
		auto p =
			templePoint( pose, pose.support, bank, 3 * TestCoil::spacing, knots[3].p.xyz, t, false, shape );
		peak = std::max( peak, simd_distance( p, knots[3].p.xyz ) );
		t = { 1, 0, 0 };
		crown = std::max( crown, simd_distance( crownPoint( pose, pose.support, 4.f, bind, t, shape ), bind ) );
		if ( i % 16 == 0 )
			optical = std::max( optical, start - moment( pose ) );
		require( simd_length( pose.shift[1][5] ) == 0.f, "Drove an unbound guide" );
	}
	std::printf( "Alternate profile %.3f cm, support %.3f cm, optical %.3f cells\n", peak, crown, optical );
	require( peak > .5f && crown > .08f && optical > .15, "Static or unbound alternate profile" );
	SideLocks<InvalidCoil> invalid;
	try {
		tick( invalid, {} );
		throw std::runtime_error( "Accepted empty contact pitch" );
	} catch ( const std::invalid_argument& ) {
	}
}
void density() {
	std::vector<Knot> source;
	std::vector<TempleRange> ranges;
	for ( unsigned i = 0; i < 18; i++ ) {
		const unsigned first = unsigned( source.size() );
		for ( int j = 0; j < 10; j++ ) {
			const V3 bind = TempleMotion::bind[i][j];
			source.push_back( { simd_make_float4( bind, .012f ), { 0, 0, -1, j / 9.f } } );
		}
		ranges.push_back( { first, first + 10, i < 6 ? i + 1 : i < 8 ? 7u : i < 12 ? 9u : i - 11 } );
	}
	std::vector<float> fixed( CrownSide * CrownSide * CrownSide );
	CrownField volume;
	try {
		volume.prepare( source, std::span( ranges ).first( 17 ), fixed );
		throw std::runtime_error( "Missing forward guide went undetected" );
	} catch ( const std::runtime_error& e ) {
		require( std::string_view( e.what() ) == "Nell missing temple guide", "Wrong missing-input failure" );
	}
	volume.prepare( source, ranges, fixed );
	auto sample = [&]( const TempleState& pose ) {
		const auto grid = volume.sample( pose );
		double area = 0, near = 0;
		for ( size_t i = 0; i < grid.size(); i++ ) {
			const auto x = int( i % CrownSide ), y = int( ( i / CrownSide ) % CrownSide );
			area += grid[i];
			if ( x >= 39 && y < 25 )
				near += grid[i];
		}
		return std::pair{ area, near };
	};
	TempleState pose{};
	const auto a = sample( pose );
	for ( int i : { 0, 1, 2, 8, 10, 12, 13, 14 } )
		for ( int j = 1; j <= 12; ++j )
			pose.shift[i][j].x = -std::min( float( j ), 7.f );
	const auto b = sample( pose ), c = sample( {} );
	require( a.first > 0 && std::abs( a.first - b.first ) / a.first < .002 && b.second < a.second * .62 &&
				 a == c,
			 "Temple density missing, stale, doubled or lost" );
	const unsigned first = unsigned( source.size() );
	for ( int j = 0; j < 30; ++j ) {
		source.push_back( { { 2.9f - j * .26f, -8.f, 156.f, .015f }, { -1.f, 0, 0, j / 29.f } } );
	}
	ranges.push_back( { first, first + 30, 8 } );
	volume.prepare( source, ranges, fixed );
	auto centre = [&]( const TempleState& p ) {
		auto grid = volume.sample( p );
		double area = 0, y = 0;
		for ( size_t i = 0; i < grid.size(); ++i ) {
			area += grid[i];
			y += grid[i] * float( i / CrownSide % CrownSide );
		}
		return std::pair{ area, y / area };
	};
	const auto unloaded = centre( {} );
	TempleState loaded{};
	loaded.support.left.bounds = { -9.f, 7.5f, 149.f, 162.f };
	for ( auto& row : loaded.support.left.shift )
		for ( auto& value : row )
			value.y = .74f;
	const auto compressed = centre( loaded ), restored = centre( {} );
	require( std::abs( unloaded.first - compressed.first ) / unloaded.first < .002 &&
				 compressed.second > unloaded.second + .018 && restored == unloaded,
			 "Supported optical field frozen, duplicated or stale" );
	std::printf( "Temple optical samples %zu, cheek %.3f to %.3f to %.3f\n", volume.samples(), a.second,
				 b.second, c.second );
}
} // namespace
int main() {
	distinct();
	bilateral();
	obliquePad();
	elevated();
	sideRest();
	stormContact();
	stormGeometry();
	sideDensity();
	supported();
	sweep();
	tangent();
	contactDerivative();
	hoop();
	density();
}
