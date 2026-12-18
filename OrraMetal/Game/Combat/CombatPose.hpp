#pragma once
#include "Game/Combat/Combat.hpp"
#include "Game/Characters/Locomotion/VisualIntent.hpp"
#include "Game/Graphs/Generated/NellGuard.hpp"

namespace orra::combat {
// All amounts are original avatar controls. Positions use the existing
// facing coordinates, in cm. +Y is the occupied side. Rib rotations are
// pitch, yaw, roll in degrees. Both hand goals travel on the moving chest.
struct Pose {
	V3 centre{}, ribs{}, right{}, left{}, focus{};
	float amount = 0, grip = 0, round = 0;
	// The cuff task is sustained by its own arm. A released cuff can
	// still carry residual load, never collision authority.
	float coverLeft = 0, coverRight = 0;
	VisualIntent sight{};
	// Relative demand on the unoccupied side. A quiet side is still
	// attached to the turning chest and to its own supporting shoulder.
	float counterweight = 1.f;
	float armWeight( int side ) const { return side ? amount : amount * counterweight; }
	float palmLoad( bool freeSide ) const {
		return std::max( grip * ( freeSide ? .31f : .86f ), .62f * ( freeSide ? coverLeft : coverRight ) );
	}
};

// Shape-preserving Hermite. Do not stop the moving arm at a contact key.
// Retain the sign of each component and settle at each true extremum.
inline V3 slope( V3 a, V3 b ) {
	V3 out{};
	for ( int i = 0; i < 3; ++i )
		if ( a[i] * b[i] > 0 )
			out[i] = 2.f * a[i] * b[i] / ( a[i] + b[i] );
	return out;
}
inline V3 curve( const Trajectory& p, const Plan& span, Channel field, float tick ) {
	const auto a = p.*field.sample[0], b = p.*field.sample[1];
	const auto c = p.*field.sample[2], d = p.*field.sample[3];
	// Begin opening the arc while weight is still arriving. Give
	// the hands time beyond crossing to decelerate before collection.
	const float first = .84f * span.prepare;
	const float centre = .5f * ( span.open + span.close );
	const float far = std::lerp( float( span.close ), float( span.release ), .37f );
	const float home = std::lerp( float( span.release ), float( span.end ), .19f );
	if ( tick <= first )
		return a;
	if ( tick >= home )
		return d;
	const auto bc = ( c - b ) / ( far - centre );
	const auto m = slope( ( b - a ) / ( centre - first ), bc );
	const auto n = slope( bc, ( d - c ) / ( home - far ) );
	auto arc = [&]( float start, float end, V3 x, V3 y, V3 dx, V3 dy ) {
		const float u = ( tick - start ) / ( end - start );
		const float v = 1.f - u;
		return x + ( y - x ) * ( u * u * ( 1.f + 2.f * v ) ) +
			   ( dx * v - dy * u ) * ( u * v * ( end - start ) );
	};
	if ( tick < centre )
		return arc( first, centre, a, b, {}, m );
	if ( tick < far )
		return arc( centre, far, b, c, m, n );
	return arc( far, home, c, d, n, {} );
}

inline float gestureTime( const Sequence& s ) {
	if ( s.phase != Sequence::Phase::Interrupted )
		return s.age;
	const float t = s.resultAge;
	return s.age - t + 6.f * ( 1.f - expf( -t / 6.f ) );
}

// Direct an admitted gesture toward its intended point before the
// torso reaches preparation. On interruption let only the established
// line of sight recede. No advancing goal or sensory claim can survive.
inline VisualIntent destination( const Sequence& s ) {
	if ( !directed( s.move ) || !s.performance )
		return {};
	const auto span = plan( s.move );
	const float prior = s.age - s.resultAge;
	const float lead = Sequence::arc( prior, 0, .44f * span.prepare, span.close + 3, span.end - 2 );
	const float release = 1.f - Sequence::ease( s.resultAge, 0, 18 );
	return { s.trajectory().lookAheadCm, lead * release };
}

// Weight release, foot clearance and turn share simulation time with the
// arms. On cancellation the airborne boot coasts before collecting.
struct Support {
	float fraction, lift, pitch, weight, tip, unload;
};
inline Support support( const Sequence& s ) {
	const auto span = plan( s.move );
	const float t = gestureTime( s );
	const float r = s.resultAge;
	const float travel = Sequence::ease( t, .27f * span.prepare, span.open );
	const float collect =
		std::max( Sequence::ease( t, span.close + 4, span.end - 5 ), Sequence::ease( r, 5, 36 ) );
	const float u = travel * ( 1.f - collect );
	const float air = 4.f * u * ( 1.f - u );
	const float weight = Sequence::arc( t, 0, span.prepare - 5, span.end - 14, span.end - 1 ) *
						 ( 1.f - Sequence::ease( r, 20, 42 ) );
	const float arrive = Sequence::ease( t, span.prepare - 6, span.open + 3 );
	const float load =
		arrive * ( 1.f - Sequence::ease( t, span.close, span.release ) ) * ( 1.f - Sequence::ease( r, 0, 17 ) );
	const float back =
		std::max( Sequence::ease( t, span.close - 5, span.close + 7 ), Sequence::ease( r, 0, 11 ) );
	return { u, air, air * ( 7.f * travel - 3.f - 11.f * back ), weight, load, air * ( .22f + .44f * back ) };
}

// Accelerate and decelerate into the initial pose while keeping a
// near-constant middle velocity. Zero speed and acceleration at both ends.
inline float approach( float t, float duration, float a = .30f ) {
	const float u = Sequence::unit( t / duration );
	const float q = std::min( u, 1.f - u );
	const float k = q / a;
	const float x = ( q > a ? q - .5f * a : a * k * k * k * ( 1.f - .5f * k ) ) / ( 1.f - a );
	return u > .5f ? 1.f - x : x;
}
// A lost offer cannot supply authority. Let both arms finish
// collecting on the same interval before the interrupted pose retires.
inline float retreat( const Sequence& s ) {
	return 1.f - approach( s.resultAge, 44.f );
}
// The ordinary catch already belongs to the receiving solve. Both new
// returns keep an explicit pose on a miss, and only load on acknowledgment.
enum class Entry : uint8_t { Free, Joined };
inline Pose targetPose( const Sequence& s, Entry path = Entry::Free ) {
	if ( !s.active() || s.move == Command::Return || s.phase == Sequence::Phase::Empty )
		return {};
	// A failed sustained hold has no outgoing gesture. The damped
	// guard and the actual contact response still own both arms.
	if ( s.phase == Sequence::Phase::Interrupted && s.move == Command::None )
		return {};
	const auto span = plan( s.move );
	const float r = s.resultAge;
	float fade = 1.f;
	if ( s.phase == Sequence::Phase::Interrupted ) {
		fade = s.parrying() ? retreat( s ) : 1.f - Sequence::ease( r, 0, 25 );
	}
	if ( s.parrying() ) {
		const bool top = s.move == Command::HighReturn;
		if ( s.voluntary ) {
			// Prepare the same authored stance that accepts a sustained
			// hold. A tap still rises and returns through the full arc.
			// Perception remains free to interrupt the motion. It cannot
			// attach a new caller retroactively to this input.
			const auto goal = graph::NellGuard::evaluate( { top ? 1.f : 0.f, top ? 0.f : 1.f, 0.f, 1.f } );
			const float t = gestureTime( s );
			const float ready = approach( t, span.close );
			const float weight = fade * ready * ( 1.f - Sequence::ease( t, span.close, span.end - 1 ) );
			return { goal.centre * weight,
					 goal.ribs * weight,
					 goal.occupied,
					 goal.freeHand,
					 simd_normalize( goal.facing ),
					 weight,
					 goal.grip * weight };
		}
		const float load = s.loaded, release = s.answer;
		const float retain = s.phase == Sequence::Phase::Return
								 ? Sequence::ease( r, 0, 15 ) * ( 1.f - approach( r - 29.f, 54.f ) )
								 : 0.f;
		// A linked arm is interpolated at the joints. Applying the
		// preparation twice would compress the travel into a few steps.
		const float lift = path == Entry::Joined ? 1.f : approach( s.age, s.rise() );
		const float weight =
			fade *
			( 1.f - ( 1.f - lift * ( 1.f - Sequence::ease( gestureTime( s ), span.close, span.end - 1 ) ) ) *
						( 1.f - retain ) );
		const float side = s.side;
		const V3 right = top ? V3{ 26 + 10 * release, 17 - 8 * release, 158 - 7 * load - 23 * release }
							 : V3{ 32 - 9 * load, 26 + 11 * side - 15 * release, 128 + 4 * load + 7 * release };
		const V3 left = top ? V3{ 23, -32, 144 - 8 * release } : V3{ 15 + 8 * release, -35, 132 - 9 * release };
		const V3 axis =
			top ? V3{ .65f, -.47f, .61f - .47f * release } : V3{ .85f, .49f * side, .20f + .37f * release };
		return { V3{ -2, top ? -2.f : 3.f * side, 2 } * weight,
				 V3{ top ? 8.f : -4.f, top ? 9.f : -12.f * side, top ? -6.f : 12.f * side } * weight,
				 right,
				 left,
				 simd_normalize( axis ),
				 weight,
				 weight,
				 load * 4.f };
	}

	const auto& p = s.trajectory();
	// On interruption take velocity into a short release arc, while
	// revoking eligibility immediately. Do not finish the whole gesture.
	const float t = gestureTime( s );
	// The loaded side can recruit before much wrist travel. Make the
	// preparation legible through an earlier low-amplitude trunk shift.
	// The four physical goals and admission interval remain independent.
	const float ready = .8f * span.prepare + .2f * span.open;
	const float release = fade * ( 1.f - approach( t - span.release + 2, span.end - span.release + 2, .24f ) );
	const float delay = float( p.pelvisLeadTicks );
	// Reserve the first part of the preparation for the weight shift
	// without creating a second speed peak just before arrival.
	const float margin = std::min( span.open - ready, std::max( 0.f, delay - 3.f ) );
	const float handTime = margin > 0.f ? t * t / ( t + margin ) : t;
	const float weight = release * approach( handTime, ready, .26f );
	const float lift = release * approach( t, ready - 1.7f * p.ribsLeadTicks, .28f );
	const float support = fade * Sequence::arc( t, 0, std::max( 8.f, span.prepare - 5.f - 1.25f * delay ),
												span.release - 5, span.end - 2 );
	const float grip = fade * Sequence::arc( t, 0, span.prepare - 6, span.close, span.end - 5 );
	// The shoulders do not both leave neutral with the same intent.
	// Keep the supporting side quiet until the weight is moving.
	const float answer = p.freeReach * Sequence::ease( t, p.freeLagTicks, span.prepare );
	// The centre begins the transfer. The free wrist settles last.
	return { curve( p, span, centreLine, t + p.pelvisLeadTicks ) * support,
			 curve( p, span, ribLine, t + p.ribsLeadTicks ) * lift,
			 curve( p, span, rightLine, t ),
			 curve( p, span, leftLine, t - p.freeLagTicks ),
			 simd_normalize( curve( p, span, focusLine, t - p.focusLagTicks ) ),
			 weight,
			 grip,
			 p.backDeg * support,
			 0,
			 0,
			 destination( s ),
			 answer };
}
// Carry momentum into the new direction. Accelerate more gently
// while the old shoulder is loaded and finish before another tap can
// be admitted. Endpoints use current chain geometry, never a held frame.
inline float handoff( const Sequence& s ) {
	const float u = approach( s.age, s.handoff(), .12f );
	// Ease the bias as the second arm accepts the load. Keeping
	// it constant peaks at release while the torso is already turning.
	const float lag = .42f * ( 1.f - .5f * u * u );
	return u * ( 1.f - lag * ( 1.f - u ) );
}
// Premultiply each goal by the actual load left on that arm.
inline Pose between( const Pose& from, const Pose& to, float u ) {
	const float old = from.amount * ( 1.f - u );
	const float next = to.amount * u;
	const float total = old + next;
	if ( total <= 0.f )
		return {};
	auto point = [&]( V3 a, V3 b ) { return ( a * old + b * next ) / total; };
	return { from.centre + ( to.centre - from.centre ) * u,
			 from.ribs + ( to.ribs - from.ribs ) * u,
			 point( from.right, to.right ),
			 point( from.left, to.left ),
			 simd_normalize( point( from.focus, to.focus ) ),
			 total,
			 std::lerp( from.grip, to.grip, u ),
			 std::lerp( from.round, to.round, u ) };
}
inline Pose pose( const Sequence& s ) {
	if ( !s.linked() )
		return targetPose( s );
	return between( targetPose( s.outgoing() ), targetPose( s.incoming(), Entry::Joined ), handoff( s ) );
}
// Presentation outlives held protection. These weights are driven by
// the same two critically damped signals as the rest of the carriage.
inline uint8_t sustained( const Sequence& s ) {
	return !s.active() || s.age >= plan( s.move ).close ? s.guard : 0;
}
inline Pose withGuard( Pose v, float left, float right ) {
	if ( left + right < .00001f )
		return v;
	// A pair of held cuffs cannot double the load on the same shoulders.
	const float held = left + right - left * right;
	const auto pose = graph::NellGuard::evaluate( { left, right, v.amount, held } );
	auto blend = [&]( V3 a, V3 b ) { return ( a * v.amount + b * pose.residual ) / pose.amount; };
	v.coverLeft = pose.leftLoad;
	v.coverRight = pose.rightLoad;
	v.right = blend( v.right, pose.occupied );
	const float freeArm = v.armWeight( 0 ) + pose.residual;
	if ( freeArm > 0 )
		v.left = ( v.left * v.armWeight( 0 ) + pose.freeHand * pose.residual ) / freeArm;
	v.focus = simd_normalize( blend( v.focus, pose.facing ) );
	v.ribs += pose.ribs * pose.residual;
	v.centre += pose.centre * pose.residual;
	v.grip = std::max( v.grip, pose.grip * pose.residual );
	if ( v.counterweight < 1.f )
		v.counterweight = freeArm / pose.amount;
	v.amount = pose.amount;
	return v;
}
} // namespace orra::combat
