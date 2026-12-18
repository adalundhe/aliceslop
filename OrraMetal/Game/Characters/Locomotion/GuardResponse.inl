// Inertial movement relative to the planted skeleton. Only advance on
// the simulation path. Sampling a pose never consumes a second reply.
struct GuardResponse {
	// Feed a velocity change to the same critically damped coordinates
	// as the hip and shoulder solves. Position and old velocity survive.
	struct Mode {
		Carriage::Signal axis[3];
		V3 value() const { return { axis[0].x, axis[1].x, axis[2].x }; }
		void kick( V3 velocity, float maxSpeed ) {
			// Soft travel limit along the measured direction. Independent
			// component clipping would turn an oblique receipt.
			velocity *= maxSpeed / std::hypot( maxSpeed, simd_length( velocity ) );
			for ( int i = 0; i < 3; ++i )
				axis[i].v.rate += velocity[i];
		}
		bool advance( float rate ) {
			bool active = false;
			for ( auto& a : axis ) {
				if ( !a.x && !a.v.rate )
					continue;
				a.aim( 0.f, rate );
				active |= bool( a.x || a.v.rate );
			}
			return active;
		}
		void visit( const auto& add ) const {
			for ( const auto& a : axis )
				a.visit( add );
		}
	};
	Mode arm[2], centre, rotation;
	// Only the unfinished part of a carried reach can be resisted.
	// Shoulder translation, contact recoil and the return arc continue.
	struct Opposition {
		Carriage::Signal fraction;
		float onArrival = 0.f;
		void engage( const combat::Sequence& s, const combat::Pose& pose, const combat::GuardImpact& hit,
					 V3 impulseNs ) {
			*this = {};
			if ( hit.site != anatomy::Carried || hit.broken || s.linked() || !( pose.amount > 0.f ) )
				return;
			// The previous completed sample earned the receipt. Its
			// phase speed comes from the same simulation samples.
			const float t = s.age - 1.f;
			const float at = combat::approach( t, s.rise() );
			const float step = at - combat::approach( t - 1.f, s.rise() );
			if ( step <= 0.f )
				return;
			// Project onto the authored reach in the facing frame. The
			// hand and fitting move with the wrist. Approximate the
			// forearm as a point mass at its estimated centre fraction.
			const V3 pathM = .01f * ( pose.right - V3{ 8.015f, 26.673f, 88.668f } );
			constexpr float kg = float( OrraTissue::BodyKg ) * ( .0056f + .0138f * .4559f * .4559f ) + 1.08f;
			const float against = -simd_dot( impulseNs, pathM );
			if ( !( against > 0.f ) )
				return;
			// Cancel the common path length in the ratio of projected
			// impulse to requested momentum. Only opposition can brake.
			const float request = kg * step * simd_length_squared( pathM ) / tick;
			fraction.x = std::min( 1.f, against / request );
			onArrival = at;
		}
		void apply( combat::Pose& p ) const {
			if ( p.amount > onArrival )
				p.amount = std::lerp( p.amount, onArrival, fraction.x );
		}
	} opposition;
	bool awake = false;

	void visit( const auto& add ) const {
		if ( !awake )
			return;
		if ( opposition.fraction.x ) {
			add( opposition.onArrival );
			opposition.fraction.visit( add );
		}
		for ( const Mode* m : { &arm[0], &arm[1], &centre, &rotation } )
			m->visit( add );
	}

	void advance( const combat::Sequence& action, const combat::Pose& pose, const Perception& cue, V3 originCm,
				  float yaw, V3 hipCm, float massKg ) {
		const auto& event = cue.guardImpact;
		// The accepted sequence owns deduplication and the original
		// emitter. Its first returned sample survives a same-tick tap.
		if ( event.serial && event.serial == action.observed && action.received( cue ) )
			receive( action, pose, event, originCm, yaw, hipCm, massKg );
		if ( !awake )
			return;
		// The arm yields first. Ribs follow before the hips collect.
		constexpr float armRate = 15.6f;
		awake = arm[0].advance( armRate );
		if ( opposition.fraction.x ) {
			opposition.fraction.aim( 0.f, armRate );
			awake |= opposition.fraction.x != 0.f;
		}
		awake |= arm[1].advance( armRate );
		awake |= rotation.advance( 12.f );
		awake |= centre.advance( 9.2f );
	}

private:
	void receive( const combat::Sequence& action, const combat::Pose& pose, const combat::GuardImpact& event,
				  V3 originCm, float yaw, V3 hipCm, float massKg ) {
		const float c = cosf( yaw ), s = sinf( yaw );
		auto local = [&]( V3 v ) { return V3{ c * v.x + s * v.y, c * v.y - s * v.x, v.z }; };
		const auto j = local( event.impulseNs );
		opposition.engage( action, pose, event, j );
		const auto point = local( event.pointCm - originCm );
		const int side = anatomy::armSide( event.site );
		const auto leverM = .01f * ( point - hipCm );
		// Segment fractions and separate fitting masses come from
		// Carriage. Coupling, travel and damping are animation choices.
		const float coupled = event.broken ? 1.f : event.load;
		const float armKg =
			float( OrraTissue::BodyKg ) * ( .0255f + .0138f + .0056f ) + ( side ? 1.08f : .82f );
		const float share = armKg + ( 1.f - coupled ) * 4.1f;
		// A contact beyond the wrist moves through a longer arc. Keep the
		// entire moment on the ribs while scaling only the local give.
		constexpr float chainCm = combat::MotionLimits{}.armCm;
		const auto armBase = hipCm + V3{ -1.f, side ? 15.75f : -15.75f, 49.6f };
		const float reach = chainCm / std::max( chainCm, simd_distance( point, armBase ) );
		arm[side].kick( j * ( 100.f * reach / share ), ( 290.f + 92.f * coupled ) * reach );
		centre.kick( j * ( 100.f / massKg ), 177.f );
		// Approximate the supported trunk as an effective rotational
		// inertia about the hip ring. This is angular impulse in N m s.
		const V3 moment = simd_cross( leverM, j );
		const V3 inertiaKgM2{ 4.6f, 5.1f, 1.7f };
		rotation.kick( moment * ( float( 1. / degree ) / inertiaKgM2 ), 330.f );
		awake = true;
	}
} returned;

void reactToGuard( const Perception& cue, V3 originCm, float yaw, float massKg ) {
	const auto hip = V3{ sit, shift, float( hipCentre.Z ) - dip };
	returned.advance( counter, action, cue, originCm, yaw, hip, massKg );
	// On a linked input keep resistance on the outgoing goal only.
	// The next admitted action has its own path and full authority.
	if ( returned.opposition.fraction.x ) {
		if ( bridge && counter.tail.resultAge )
			returned.opposition.apply( bridge->from.task );
		else if ( !bridge && counter.phase == Counter::Phase::Return )
			returned.opposition.apply( action );
	}
}
