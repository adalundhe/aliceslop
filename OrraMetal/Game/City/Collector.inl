// Architectural surfaces are authored against the same section as
// hydraulic pressure and the load of the wet leaf. Leave the throat
// clear in both the street and the barrel. The steel shoes bear on
// the neighbouring paving. They never span an invisible pavement.
bool connectedDrain() const {
	const int x = int( origin.x / span ), y = int( origin.y / span );
	return detail < 2 && reliefServed( City::reach( x, y ) );
}
void streetGrating( V3 paving, float ya, float yb ) {
	if ( !connectedDrain() ) {
		slab( 0, span, ya, yb, 0, paving );
		return;
	}
	using S = environment::StormRelief;
	const float left = S::catchLow.x, right = S::catchHigh.x, front = S::catchLow.y, back = S::catchHigh.y;
	if ( !( ya < front && back < yb && 0 < left && right < span ) )
		throw std::logic_error( "Storm grate cannot bear on the road" );
	slab( 0, left, ya, yb, 0, paving );
	slab( right, span, ya, yb, 0, paving );
	slab( left, right, ya, front, 0, paving );
	slab( left, right, back, yb, 0, paving );
	const auto first = mesh.indices.size();
	fitting( designs::TwinbankNear, designs::TwinbankStreet, S::grate, 0, 1, true );
	// The street iron has a real non-solid web. Rain and visibility
	// consumers use its triangles or the registered hydraulic profile.
	// A body too large to enter the slots bears on the crowns.
	fixtureContact( first, S::grate + V3{ 0, 0, -.79f }, { 92, 48, 3.02f }, Metal );
	record.bounds.back().streetGrate = true;
}
void fixtureContact( size_t first, V3 centre, V3 size, int material ) {
	auto end = mesh.indices.size();
	if ( !( first < end && first % 3 == 0 && end % 3 == 0 && end <= UINT32_MAX ) )
		throw std::logic_error( "Incomplete contact fitting" );
	boundary( centre, size, material );
	auto& b = record.bounds.back();
	b.opticalFirst = uint32_t( first );
	b.opticalCount = uint32_t( end - first );
}
void collectorLining() {
	using S = environment::StormRelief;
	fitting( designs::CollectorNear, designs::CollectorStreet, S::datum, 0, 1, true );
	// Drop pipe. Four non-overlapping walls leave the clear bore open
	// for both passage and light transfer. These positions are measured
	// at the outer wall, independently of the loaded page origin.
	const auto z = ( S::lip + S::toe ) * .5f;
	const float height = S::lip.z - S::toe.z;
	const float radius = ( S::bore + S::wall ) * .5f;
	for ( float side : { -1.f, 1.f } ) {
		boundary( z + V3{ side * radius, 0, 0 }, { S::wall, S::bore + 2 * S::wall, height }, Metal );
		boundary( z + V3{ 0, side * radius, 0 }, { S::bore, S::wall, height }, Metal );
	}
	const V3 low = S::catchLow, high = S::catchHigh;
	// The approach cuts the high side of the silt pit. The same clear
	// width enters the receiving chamber. Omit the high side across
	// both mouths.
	auto masonry = [&]( V3 a, V3 b ) {
		if ( !simd_all( b > a ) )
			throw std::logic_error( "Inverted interceptor wall" );
		boundary( .5f * ( a + b ), b - a, Brick );
	};
	constexpr float skin = 9;
	const float l = S::approach.y - .5f * S::approachWidth;
	const float r = l + S::approachWidth;
	auto entryReturn = [&]( float x, V3 a, V3 b, float z ) {
		masonry( V3{ x, a.y, a.z }, V3{ x + skin, l, b.z } );
		masonry( V3{ x, r, a.z }, V3{ x + skin, b.y, b.z } );
		masonry( V3{ x, l, a.z }, V3{ x + skin, r, z } );
		masonry( V3{ x, l, S::approachSoffit }, V3{ x + skin, r, b.z } );
	};
	// The road occupies the outer top 24 cm. The lining meets its
	// underside without duplicating the paving receiver.
	masonry( V3{ low.x, low.y, low.z - skin }, V3{ high.x, high.y, low.z } );
	masonry( V3{ low.x - skin, low.y, low.z }, V3{ low.x, high.y, -24 } );
	masonry( V3{ low.x, low.y - skin, low.z }, V3{ high.x, low.y, -24 } );
	masonry( V3{ low.x, high.y, low.z }, V3{ high.x, high.y + skin, -24 } );
	entryReturn( high.x, low, V3{ high.x, high.y, -24 }, S::approach.z );
	const auto a = S::chamberLow, b = S::chamberHigh;
	entryReturn( a.x - skin, a, b, S::entry.z );
	const float h = S::bore * .5f + S::wall;
	masonry( V3{ a.x, a.y, a.z - skin }, V3{ S::lip.x - h, b.y, a.z } );
	masonry( V3{ S::lip.x + h, a.y, a.z - skin }, V3{ b.x, b.y, a.z } );
	masonry( V3{ S::lip.x - h, a.y, a.z - skin }, V3{ S::lip.x + h, S::lip.y - h, a.z } );
	masonry( V3{ S::lip.x - h, S::lip.y + h, a.z - skin }, V3{ S::lip.x + h, b.y, a.z } );
	masonry( V3{ a.x, b.y, a.z }, V3{ b.x, b.y + skin, b.z } );
	masonry( V3{ b.x, a.y, a.z }, V3{ b.x + skin, b.y, b.z } );
	const float west = S::crest.x - S::clear * .5f, east = west + S::clear;
	masonry( V3{ a.x, a.y - skin, a.z }, V3{ west, a.y, b.z } );
	masonry( V3{ east, a.y - skin, a.z }, V3{ b.x, a.y, b.z } );
	masonry( V3{ west, a.y - skin, a.z }, V3{ east, a.y, S::crest.z } );
	// Across the short sloping connections the section itself is
	// authoritative. A flat blocker would create a dam at the lip.
	const float jamb = S::seat.y + S::kerb;
	masonry( V3{ west - skin, jamb, S::seat.z }, V3{ west, a.y - skin, b.z } );
	masonry( V3{ east, jamb, S::seat.z }, V3{ east + skin, a.y - skin, b.z } );
	const float approachA = high.x + skin, approachB = a.x - skin;
	masonry( V3{ approachA, l - skin, S::entry.z }, V3{ approachB, l, S::approachSoffit } );
	masonry( V3{ approachA, r, S::entry.z }, V3{ approachB, r + skin, S::approachSoffit } );
	masonry( V3{ approachA, l, S::approachSoffit }, V3{ approachB, r, S::approachSoffit + skin } );
}
void outletHardware() {
	using S = environment::StormRelief;
	fitting( designs::TideseatNear, designs::TideseatStreet, S::shaft, 0, 1, true );
	// The side rebate lies wholly outside the measured opening.
	for ( float hand : { -1.f, 1.f } )
		boundary( S::shaft + V3{ 45.f * hand, 3, -38 }, { 10, 2, 66 }, Metal );
	// The rotating leaf never contributes triangles to the fixed city
	// nor a second permanent plug. The hydraulic seat retains its owner.
	fitting( designs::TideironNear, designs::TideironStreet, S::shaft, 0, 1, true, &record.lifted );
}
bool cutDrop( bool alongX, int k, V3 a, V3 b, V3 c, V3 d ) {
	using S = environment::StormRelief;
	if ( alongX || !( k == 5 || k == 6 ) || !( a.y < S::toe.y && S::toe.y < b.y ) || !connectedDrain() )
		return false;
	const float h = .5f * S::bore + S::wall;
	const float x = S::toe.x + ( k == 5 ? h : -h );
	const float start = S::toe.y - h, end = S::toe.y + h;
	if ( !( a.y < start && end < b.y && d.x < x && x < a.x ) )
		throw std::logic_error( "Downcomer is not in its surveyed panel" );
	auto p = [&]( V3 from, float y ) {
		from.y = y;
		return from;
	};
	const V3 cut{ x, start, std::lerp( a.z, d.z, ( x - a.x ) / ( d.x - a.x ) ) };
	face( a, d, p( d, start ), p( a, start ), soot, Brick );
	face( p( a, end ), p( d, end ), c, b, soot, Brick );
	const V3 left = k == 5 ? a : cut, right = k == 5 ? cut : d;
	face( p( left, start ), p( right, start ), p( right, end ), p( left, end ), soot, Brick );
	return true;
}
