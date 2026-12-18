// The heavy yard retains a loaded sling. The two shorter machines are
// parked. Keep the crank and all ropes clear of the public pavement.
void handling( const environment::Berth& stand, bool close ) {
	using Berth = environment::Berth;
	if ( stand.use == Berth::Use::Lift ) {
		quayDerrick( close );
		return;
	}
	const bool crane = stand.use == Berth::Use::Porter;
	const auto first = mesh.indices.size();
	const auto& near = crane ? designs::PorterNear : designs::CapstanNear;
	const auto& street = crane ? designs::PorterStreet : designs::CapstanStreet;
	const auto& skyline = crane ? designs::PorterSkyline : designs::CapstanSkyline;
	fitting( near, detail < 2 ? street : skyline, stand.anchor, stand.yaw );
	if ( detail >= 2 )
		return;

	const V3 foot = stand.anchor;
	const V3 up{ 0, 0, 1 };
	const float co = std::cos( stand.yaw ), si = std::sin( stand.yaw );
	const V3 across{ co, si, 0 }, along{ -si, co, 0 };
	// The centre upright supplies the opaque and body identity. The
	// plinth and drum need extra plan clearance for feet and shoulders.
	// An exclusion has no sky, water or optical footprint.
	auto seat = [&]( float r, float h ) { walkExclusion( foot + up * ( h * .5f ), { 2 * r, 2 * r, h } ); };
	if ( crane ) {
		meshSolid( first, foot + 92 * up, { 41, 41, 184 }, 0, Metal );
		seat( 66, 39 );
		walkExclusion( foot + along * 52 + up * 153, { 90, 99, 128 } );
		// The working face of the jib is 30 by 33. Its high plane
		// starts half a section above the pivot. Preserve the opening
		// below the iron arms and the void between wire and timber.
		const V3 rise = 341 * along + 337 * up;
		const V3 normal = simd_normalize( 341 * up - 337 * along );
		const V3 heel = foot + 2 * along + 89 * up;
		canopy( heel + normal * 16.5f - across * 15, 30 * across, rise );
		// The balance is chamfered. The central rectangle is flanked
		// by two strips and four triangular cut corners.
		const V3 top = foot - 131 * along + 291 * up;
		canopy( top - 25 * across - 48 * along, 50 * across, 96 * along );
		for ( float side : { -1.f, 1.f } ) {
			const auto out = side * across;
			canopy( top + 25 * out - 42 * along, 6 * out, 84 * along );
			for ( float end : { -1.f, 1.f } )
				canopy( top + 25 * out + 42 * end * along, 6 * out, 6 * end * along, true );
		}
	} else {
		meshSolid( first, foot + 59 * up, { 39, 39, 118 }, 0, Metal );
		seat( 51, 13 );
		// The turning head is a round cap. Bar ends are stowed and
		// the six recesses remain empty for the witness at arm level.
		const V3 crown = foot + up * 110;
		V3 previous = 30 * across;
		for ( unsigned j = 1; j <= 12; ++j ) {
			const float t = j * 2 * pi / 12;
			const V3 next = 30 * ( std::cos( t ) * across + std::sin( t ) * along );
			canopy( crown, previous, next, true );
			previous = next;
		}
	}
}
