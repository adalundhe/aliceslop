// A retired charity supply beside the parish lamp. The cup still hangs
// under the return on some castings. A lost cup cannot produce a drip.
void parishWell() {
	const auto grant = placement( designs::WellNear.uuid, { 3470, 504, 0 }, 1 );
	const float side = grant.pick( 0x524f4144, 2 ) ? 1.f : -1.f;
	const V3 foot{ 3470 + side * ( 223.f + float( grant.pick( 0x44495354, 48 ) ) ),
				   430.f + float( grant.pick( 0x53495445, 42 ) ), 0 };
	const float yaw = -pi * .5f - side * ( .18f + .42f * grant.unit( 0x5455524e ) );
	const auto first = mesh.indices.size();
	fitting( designs::WellNear, designs::WellStreet, foot, yaw );
	// The player collides with the basin. Trace the real, open crown for
	// lighting instead of carrying this iron wall up to the finial.
	meshSolid( first, foot + V3{ 0, 0, 47 }, { 100, 100, 94 }, 0, Metal );
	// One radial capture plane per side, running up from the grate to
	// the rim. The upper scrolls are permeable like other fine ironwork.
	const int sides = detail ? 10 : 20;
	const V3 drain = foot + V3{ 0, 0, 79.5f };
	auto edge = [&]( int i ) {
		const float a = yaw - pi * .25f + ( 2.f * pi / sides ) * ( i % sides );
		return V3{ 49.5f * cosf( a ), 49.5f * sinf( a ), detail ? 13.5f : 14.5f };
	};
	for ( int i = 0; i < sides; ++i )
		canopy( drain, edge( i ), edge( i + 1 ), true );
}
