// Longitudinal dock planking. The half-assemblies mate at staggered
// joints over the same bearers. Keep the clear width and actual soffit
// shared by the mesh, contact volume, shelter and bank returns.
static constexpr V3 crossingCentre{ 2500, 2535, -15 };
static constexpr V3 crossingSize{ 405, 1570, 30 };

void crossing( bool nearby ) {
	const auto first = mesh.indices.size();
	for ( float sign : { -1.f, 1.f } ) {
		const V3 root{ crossingCentre.x, crossingCentre.y + sign * crossingSize.y * .25f, 0 };
		fitting( designs::TransomNear, designs::TransomStreet, root, sign < 0 ? 0.f : pi );
	}
	if ( nearby ) {
		boundary( crossingCentre, crossingSize, Wood );
		auto& hull = record.bounds.back();
		hull.opticalFirst = uint32_t( first );
		hull.opticalCount = uint32_t( mesh.indices.size() - first );
		weatherCap( crossingCentre, crossingSize );
	}
}

// A threshold is an interruption in the raised coping. The return
// under the wood still holds the entire water column at that face.
// Keep changes to elevation and the end trimming on the same chart.
void retainingWall( const City::Reach& r, float side, float kerb, float floorZ, bool near ) {
	const float h = .5f * kerb;
	const float waterLeft = r.left + ( r.left > 0 ? h : 0 );
	const float waterRight = r.right - ( r.right < span ? h : 0 );
	const float y = crossingCentre.y + side * .5f * crossingSize.y;
	const float plane = y - h * side;
	const unsigned member = side < 0 ? 1 : 2;
	auto run = [&]( float left, float right, float top ) {
		const V3 centre{ ( left + right ) * .5f, y, ( floorZ + top ) * .5f };
		const V3 size{ right - left, kerb, top - floorZ };
		if ( !near ) {
			box( centre, size, ash );
			return;
		}
		bankWall( centre, size, { 0, -side, 0 } );
		left = std::max( left, waterLeft );
		right = std::min( right, waterRight );
		if ( side < 0 )
			std::swap( left, right );
		waterFace( { left, plane, floorZ }, { right, plane, floorZ }, { left, plane, top },
				   { right, plane, top }, City::Matter::Stone, member );
	};
	const float a = crossingCentre.x - .5f * crossingSize.x;
	const float b = crossingCentre.x + .5f * crossingSize.x;
	run( r.left, a, City::Reach::copingCm );
	run( a, b, crossingCentre.z - .5f * crossingSize.z );
	if ( side < 0 || !near || !reliefServed( r ) ) {
		run( b, r.right, City::Reach::copingCm );
		return;
	}
	// Cut only the opening through the north retaining wall. The plate
	// controls a paid discharge at the channel face. Hydraulic ownership
	// stays continuous during motion and occupies no other length of wall.
	using S = environment::StormRelief;
	const auto left = S::seat.x - .5f * S::clear, right = left + S::clear;
	if ( !( left > b && right < waterRight && S::seat.y == plane && S::seat.z < S::crown ) )
		throw std::logic_error( "Relief outside retaining wall" );
	run( b, left, City::Reach::copingCm );
	auto masonry = [&]( float foot, float top ) {
		if ( top <= foot )
			return;
		const V3 c{ S::seat.x, y, .5f * ( foot + top ) }, size{ S::clear, kerb, top - foot };
		if ( near )
			bankWall( c, size, S::toward );
		else
			box( c, size, ash );
	};
	masonry( floorZ, S::seat.z );
	masonry( S::crown, City::Reach::copingCm );
	if ( near )
		waterFace( { left, plane, S::seat.z }, { right, plane, S::seat.z }, { left, plane, S::crown },
				   { right, plane, S::crown }, City::Matter::Iron, S::member );
	run( right, r.right, City::Reach::copingCm );
}
