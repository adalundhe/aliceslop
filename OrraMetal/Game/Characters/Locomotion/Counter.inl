// Resolve both moving endpoints in the animated chest frame. This is
// presentation only. No extra eligibility, clock or event survives a turn.
struct Counter : combat::Sequence {
	struct Offer {
		float cuff = 0, lift = 0, upper = 0, lower = 0, breadth = 0;
		FVector intercept{}, balance{};
		void gesture( const M4& chest, FVector& high, FVector& low ) const {
			if ( upper > 0.f )
				high = FMath::Lerp( high, FaceDrive::at( chest, intercept ), upper );
			if ( lower > 0.f )
				low = FMath::Lerp( low, FaceDrive::at( chest, balance ), lower );
		}
	};

	static Offer endpoint( const combat::Sequence& s, combat::Entry path = combat::Entry::Free ) {
		Offer v;
		const bool free = s.move == combat::Command::Return;
		if ( !free && s.move != combat::Command::HighReturn )
			return v;
		v.breadth = s.breadth;
		v.lift = ease( s.high, .18f, .65f );
		const float near = free ? ease( s.side, 0.f, .65f ) : 0.f;
		const float shell = near + ( 1.f - near ) * v.lift;
		if ( shell && s.phase != Phase::Empty ) {
			const float rise = path == combat::Entry::Joined ? 1.f : combat::approach( s.age, 18.f + v.lift );
			const float hold = s.phase == Phase::Interrupted
								   ? combat::retreat( s ) * releaseGather( combat::gestureTime( s ) )
							   : s.age < 16 ? 1.f
											: s.gather;
			v.cuff = shell * rise * hold * s.clearance();
		}
		if ( !free )
			return v;
		const float w = 1.f - ( 1.f - s.gather ) * ( 1.f - s.extension );
		v.upper = w * ( 1.f - shell );
		v.lower = w * .87f;
		v.intercept = FVector( 25.4 + 15.7 * s.extension - 6.6 * s.loaded + 7.3 * s.answer,
							   -18.9 - 6.8 * s.extension * s.side - 21.6 * s.answer * s.side - 3.7 * s.loaded,
							   139.4 + 14.8 * s.extension + 9.4 * s.high - 13.8 * s.answer - 4.7 * s.loaded );
		v.balance =
			FVector( 14.9 + 5.2 * s.extension + 10.6 * s.answer, 29.6 + 3.8 * s.gather + 10.4 * s.answer,
					 114.1 + 11. * s.gather - 4.6 * s.extension + 6.2 * s.answer );
		return v;
	}
};
Counter counter{};
// A transient geometric plan. Neither endpoint contains a caller,
// receipt, clock, step function or authority over the collision sweep.
struct ArmPlan {
	combat::Pose task;
	Counter::Offer offer;
};
struct ArmTransition {
	ArmPlan from, to;
	float u;
};
std::optional<ArmTransition> bridge;
Counter::Offer supportArm{};
bool parrying() const {
	return counter.parrying();
}
