// Mason. All four silhouettes use the same ledger footprint. The profile
// supplies both the visible termination and the height of its contact.
void memorial( V3 foot, float side, float height, uint32_t key, bool planted, bool close ) {
	namespace stone = resources::Monument;
	const unsigned type = ( key >> 10 ) & 3;
	const auto& record = type == 0	 ? stone::Portland
						 : type == 1 ? stone::Peterhead
						 : type == 2 ? stone::Rubislaw
									 : stone::Carrara;
	const float shade = .69f + .047f * ( ( key >> 4 ) % 8 );
	const V3 mass = record.data.stone * shade, trim = record.data.trim * shade;
	const V3 up{ 0, 0, 1 }, across{ 1, 0, 0 }, front{ 0, -side, 0 };
	// Keep the flat flower seat and the 141 by 256 cm kerb at both levels.
	const auto bed = mesh.indices.size();
	ledger( foot, front, mass, trim, key, planted, close );
	meshSolid( bed, foot + 15 * up, { 141, 256, 30 } );
	const V3 root = foot - 93 * front, head = root + height * up;
	const auto start = mesh.indices.size();
	const auto firstStone = mesh.vertices.size();
	const float shoulder = height - 34;
	box( root + 34 * up, { 91, 34, 10 }, trim, District );
	box( root + ( 36 + .5f * shoulder ) * up, { 75, 24, shoulder }, mass, District );
	box( head + 2 * up, { 89, 34, 7 }, trim, District );
	if ( close ) {
		// Recessed tablet between pilasters. No synthetic epitaph.
		box( root + ( 34 + shoulder * .5f ) * up + 12 * front, { 48, 2, shoulder - 16 }, mass * .48f,
			 District );
		for ( float sign : { -1.f, 1.f } ) {
			const V3 pier = root + sign * 32 * across + 11 * front;
			spindle( pier + 38 * up, 5, 4, shoulder - 4, trim, District, 6 );
			box( pier + ( height - 4 ) * up, { 13, 12, 7 }, trim, District );
		}
	}
	const float cap = record.data.crownCm;
	if ( type == 0 ) {
		// Splayed foot with shouldered arms and a pierced stone wheel.
		box( head + 12 * up, { 43, 23, 14 }, mass, District );
		box( head + ( .5f * cap + 8 ) * up, { 12, 12, cap - 16 }, trim, District );
		box( head + .643f * cap * up, { 54, 11, 10 }, trim, District );
		if ( close ) {
			V3 centre = head + .643f * cap * up;
			auto rim = [&]( int i ) {
				float a = i * pi / 8;
				return centre + 18.f * ( cosf( a ) * across + sinf( a ) * up );
			};
			for ( int j = 0; j < 16; ++j )
				beam( rim( j ), rim( j + 1 ), 4, trim * .85f, District );
		}
	} else if ( type == 1 ) {
		const V3 peak = head + cap * up, centre = head + 5 * up;
		for ( float sign : { -1.f, 1.f } ) {
			const V3 corner = centre + sign * 40 * across;
			const V3 f = 11 * front;
			V3 first = centre + f, second = corner + f;
			if ( side * sign < 0 )
				std::swap( first, second );
			face( first, second, peak + f, peak + f, mass, District );
			face( second - 2 * f, first - 2 * f, peak - f, peak - f, mass, District );
			beam( corner, peak, 7, trim, District );
			face( corner + f, corner - f, peak - f, peak + f, trim, District );
		}
		if ( close ) {
			const V3 centreline = centre + 14 * up + 12 * front;
			cuboid( centreline, V3{ 7, 0, 7 }, V3{ 0, 1.5f, 0 }, V3{ -7, 0, 7 }, trim, District );
		}
	} else if ( type == 2 ) {
		// Four tapering sides, separate pyramidion and stepped neck.
		box( head + 9 * up, { 47, 30, 9 }, mass, District );
		auto point = [&]( int j, float z, float r ) {
			return head + up * z + V3{ j == 0 || j == 3 ? -r : r, j < 2 ? -r : r, 0 };
		};
		for ( int j = 0; j < 4; ++j ) {
			int k = ( j + 1 ) % 4;
			const V3 a = point( j, cap - 15, 9 ), b = point( k, cap - 15, 9 ), tip = head + up * cap;
			face( point( j, 12, 14 ), point( k, 12, 14 ), b, a, mass, District );
			face( a, b, tip, tip, trim, District );
		}
	} else {
		// Lidded urn, continuous rings from plinth through waist to finial.
		struct Ring {
			float z, radius;
		};
		const Ring profile[] = { { 5, 14 },	 { 10, 14 }, { 13, 8 },	 { 19, 6 }, { 24, 14 }, { 31, 17 },
								 { 43, 12 }, { 45, 16 }, { 48, 16 }, { 55, 4 }, { 58, 5 },	{ cap, 0 } };
		for ( size_t i = 1; i < std::size( profile ); ++i ) {
			const auto a = profile[i - 1], b = profile[i];
			spindle( head + up * a.z, a.radius, b.radius, b.z - a.z, i == 5 || i == 6 ? mass : trim, District,
					 close ? 10 : 6 );
		}
	}
	gravePatina( firstStone, height, key );
	const float total = height + cap;
	meshSolid( start, root + up * ( total * .5f ), { 91, 34, total } );
	if ( close && !planted && ( key % 5 ) == 0 ) {
		// A votive in a small metal holder. Limit the luminous area to the wick.
		const V3 stand = foot + 30 * up + 78 * front - 38 * across;
		spindle( stand, 8, 7, 3, zinc, Metal );
		spindle( stand + 2 * up, 5, 4, 11, { .51f, .32f, .158f }, District );
		box( stand + 15 * up, { 2, 2, 5 }, gold, Glass, false, 1.8f );
		spindle( stand + 19 * up, 8, 1, 6, iron, Metal );
		for ( float sign : { -1.f, 1.f } )
			beam( stand + sign * 6 * across, stand + sign * 6 * across + 20 * up, 1, zinc, Metal );
	}
}
