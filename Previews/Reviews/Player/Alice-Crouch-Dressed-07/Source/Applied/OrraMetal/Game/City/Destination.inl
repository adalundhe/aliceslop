// One voluntary point after the support solve. The sighted threat
// and independent lashes remain the responsibility of FaceDrive.
static VisualIntent prefer( V3 eye, VisualIntent high, VisualIntent low ) {
	if ( !( high.influence > 0.f ) )
		return low;
	if ( !( low.influence > 0.f ) || high.influence >= 1.f )
		return high;
	const float share = ( 1.f - high.influence ) * low.influence;
	const float amount = share + high.influence;
	const auto a = high.pointCm - eye, b = low.pointCm - eye;
	const float nearA = std::max( 1.f, simd_length( a ) );
	const float nearB = std::max( 1.f, simd_length( b ) );
	const float t = share / amount;
	// Mixing positions would pull a short glance across the frame
	// as soon as a distant mark acquired a sliver of influence.
	const auto ray = a * ( ( 1.f - t ) / nearA ) + b * ( t / nearB );
	const float distance = std::lerp( nearA, nearB, t );
	return { eye + ray * ( distance / std::max( .1f, simd_length( ray ) ) ), amount };
}

VisualIntent supportSight( const Rig& rig ) const {
	if ( escape.active() ) {
		// Landing is relative to the departure. Retain the displacement
		// already lost to a contact, including a blocked final step.
		const auto spot = simd_make_float3( escape.origin.xy + escape.landing, escape.floorZ );
		float look = escape.shape.look;
		if ( escape.roll() ) {
			// Break the line of sight while the head turns underneath.
			const float turn = escape.shape.rotate;
			look *= 1.f - FaceDrive::ramp( turn, .014f, .207f ) + FaceDrive::ramp( turn, .72f, .94f );
		}
		return VisualIntent::landing( rig, spot, look );
	}
	if ( jump.airborne() || jump.recovering() ) {
		const float weight = float( jump.weight( flights ) ) * landingLook();
		if ( !( weight > 0.f ) )
			return {};
		// Use the same floor and vertical speed as the ballistic step,
		// including a truncated flight after meeting a low ceiling.
		const double g = physics::gravityCm;
		const double rise = std::max( 0., double( rig.position.z - jump.floor ) );
		const double v = jump.vertical;
		const double eta = jump.airborne() ? ( v + std::sqrt( v * v + 2. * g * rise ) ) / g : 0.;
		const V3 spot{ rig.position.x + float( Nell.Vel.X * eta ), rig.position.y + float( Nell.Vel.Y * eta ),
					   jump.floor };
		return VisualIntent::landing( rig, spot, weight );
	}
	const auto& shape = traversal.shape();
	if ( !( shape.weight > 0.f ) )
		return {};
	// On landing the moving root returns to the gait in one
	// sample. The support shape continues through the whole settle.
	if ( traversal.vaulting() || !traversal.engaged() || traversal.phase == Traversal::Phase::Receive )
		return VisualIntent::landing( rig, traversal.receivingSupport(), shape.weight );
	// Look between the palms on the ledge. During a transfer favour
	// the reaching hand over the other one that is already loaded.
	const auto& a = shape.hand[0];
	const auto& b = shape.hand[1];
	const float left = a.weight * ( 1.f - .6f * a.load );
	const float right = b.weight * ( 1.f - .6f * b.load );
	const float total = left + right;
	const V3 point = total > 0.f ? ( a.at * left + b.at * right ) / total : V3{};
	const auto grip = VisualIntent::landing( rig, point, shape.weight * std::min( 1.f, total ) );
	if ( traversal.phase != Traversal::Phase::Fall )
		return grip;
	const float fall = FaceDrive::ramp( traversal.fraction(), 0.f, .54f );
	const auto floor = VisualIntent::landing( rig, traversal.receivingSupport(), shape.weight * fall );
	return prefer( eyeCentre( rig ), floor, grip );
}
float landingLook() const {
	return jump.airborne() ? float( ease( ( jump.arc() - .34 ) / .51 ) ) : jump.recovering() ? 1.f : 0.f;
}
static V3 eyeCentre( const Rig& rig ) {
	return simd_mul( rig.bones[2], V4{ 6.15764f, 0, 154.921f, 1.f } ).xyz;
}
VisualIntent destination( const Rig& rig ) const {
    auto support = supportSight( rig );
    const auto low = lowTransfer();
    if ( low.sight() > 0. && !traversal.engaged() && !jump.active() ) {
        // An unopposed low step looks down the route in actor space.
        // Keep threat, manual focus and the actual landing in priority.
        const VisualIntent travel{ V3{float( low.target( low.line.sightCm ) ), 0.f, 0.f},
                                   float( low.sight() ) };
        const auto centre = eyeCentre( rig );
        return prefer( centre, support, prefer( centre, gearFocus( rig ),
                       prefer( centre, expression.action.sight, travel ) ) );
    }
	const auto carry = gearFocus( rig );
	if ( !( support.influence > 0 || carry.influence > 0 ) )
		return expression.action.sight;
	const auto centre = eyeCentre( rig );
	return prefer( centre, support, prefer( centre, carry, expression.action.sight ) );
}
