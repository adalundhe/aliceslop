// The carpenter supplies the visible joinery, boundary solids and the
// support frame together. The parcel coordinate and authored order remain
// stable when rotating the streaming cache or rebuilding at another LOD.
void purchase( TravelSurface::Form form, V3 lip, V2 inward, float width, float depth, float bottom,
			   float spacing = 0, TravelSurface::Bracing brace = {} ) {
	const auto cell = []( float q ) { return uint64_t( uint16_t( int( q / span ) ) ); };
	auto id = ( cell( origin.x ) << 48 ) | ( cell( origin.y ) << 32 ) | ( record.sites.size() + 1 );
	const TravelSurface site{ id,	   form, origin + lip, inward, width * .5f, depth, origin.z + bottom,
							  spacing, brace };
	if ( !site.valid() )
		throw std::logic_error( "Invalid traversal surface" );
	record.sites.push_back( site );
}

void choirAccess() {
	using Kind = TravelSurface::Form;
	const auto& c = choirCase;
	const float depth = c.back - c.front, width = c.end - c.start;
	const float midX = ( c.back + c.front ) * .5f, midY = ( c.start + c.end ) * .5f;
	// A pine music press under the organ case. The recessed base and
	// turned pulls sit behind the front rail. Posts carry the deck above.
	box( { midX + 3, midY, ( c.top - 8 ) * .5f }, { depth - 6, width, c.top - 8 }, oak, Wood, true );
	box( { midX, midY, c.top - 4 }, { depth, width, 8 }, oak * .8f, Wood, true );
	box( { c.back + 5, midY, ( c.top + loft ) * .5f }, { 10, width, loft - c.top }, oak, Wood, true );
	for ( float z : { 9.f, c.top - 16, c.top + 8, loft - 35 } ) {
		const float faceX = z < c.top ? c.front + 3 : c.back;
		box( { faceX + 1, midY, z }, { 4, width, 6 }, oak * .68f, Wood );
		box( { faceX - 1, midY, z + 2 }, { 1, width - 6, .8f }, copper, Metal );
	}
	for ( int j = 0; j < 6; ++j ) {
		const float w = width / 6, y = c.start + w * ( .5f + j );
		for ( int tier = 0; tier < 2; ++tier ) {
			float z = tier ? c.top + 79 : c.top * .5f;
			float x = tier ? c.back : c.front + 6;
			const float h = tier ? 129.f : c.top - 38;
			box( { x - .75f, y, z }, { 1.5f, w - 9, h }, oak * ( .7f + .05f * ( j % 3 ) ), Wood );
			for ( float s : { -1.f, 1.f } ) {
				box( { x - 2, y + s * ( w * .5f - 6 ), z }, { 2, 4, h + 3 }, oak, Wood );
				box( { x - 2, y, z + s * h * .5f }, { 2, w - 8, 3 }, oak, Wood );
			}
			box( { x - 2.5f, y, z + 13 }, { 2, 16, 6 }, zinc, Metal );
			box( { x - 4.f, y, z + 13 }, { 2, 8, 2 }, copper, Metal );
		}
	}
	// Worn kick rails protect the lower panels of each press.
	// Their face is also the forefoot support below the cornice.
	constexpr TravelSurface::Bracing brace{ choirHardware.kickProjectionCm, choirHardware.upperRailDropCm,
											choirHardware.lowerRailDropCm };
	for ( int tier = 0; tier < 2; ++tier ) {
		const float x = tier ? c.back : c.front;
		const float top = tier ? loft : c.top;
		const float thickness = brace.projection + ( tier ? 2.f : 7.f );
		for ( float drop : { brace.high, brace.low } ) {
			const float z = top - drop, face = x - brace.projection;
			contactBox( { face + thickness * .5f, midY, z }, { thickness, width - 4, 4.4f }, iron * .82f,
						Metal );
			box( { face + 1.2f, midY, z + 2.4f }, { 1.65f, width - 6, .4f }, zinc * .65f, Metal );
		}
		purchase( Kind::Lip, { x, midY, top }, { 1, 0 }, width, tier ? 250.f : depth, tier ? c.top : 0.f, 0,
				  brace );
	}

	// Recessed iron service ladder. Rung spacing and top boarding use
	// the same measured deck height as the floor query.
	constexpr float pitch = loft / choirHardware.ladderRungs, half = choirHardware.ladderPostOffsetCm;
	constexpr float x = choirCase.back - choirHardware.ladderStandOffCm, y = choirCase.ladder;
	constexpr float bracket = choirHardware.ladderStandOffCm + 2;
	for ( float side : { -1.f, 1.f } ) {
		float v = y + side * half;
		box( { x, v, loft * .5f + 36 }, { 7, 6, loft + 72 }, zinc, Metal, true );
		for ( float z : { 8.f, loft - 12, loft + 62 } ) {
			box( { x, v, z }, { 9, 8, 6 }, copper, Metal );
			box( { x + bracket * .5f, v, z }, { bracket, 5, 4 }, iron, Metal );
		}
	}
	for ( uint32_t j = 1; j <= choirHardware.ladderRungs; ++j ) {
		float z = pitch * j;
		contactBox( { x, y, z - 2 }, { 6, 2 * half, 4 }, iron, Metal );
		// The central copper wear strip is let 2 mm into the iron.
		// Keep its projecting face out of the bare ends and tread.
		contactBox( { x - 3, y, z - 2 }, { .4f, 55, 2 }, copper, Metal );
	}
	walkExclusion( { x, y, loft * .5f }, { 6, 2 * half, loft } );
	purchase( Kind::Ladder, { x, y, loft }, { 1, 0 }, 2 * half - 6, c.back - x, 0, pitch );
}
