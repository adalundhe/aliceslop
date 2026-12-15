// A fixed blind is part of the static architecture. Top, folds, bound
// edge and the physical release span come from one pattern in centimetres.
void blind( V3 centre, V3 half, V3 run, unsigned key, bool stripe ) {
	const auto& cloth = resources::Awning::OiledDuck;
	const auto& d = cloth.data;
	const auto dye = placement( cloth.uuid, centre );
	const auto injury = environment::Upkeep::existing( dye );
	const V3 up{ 0, 0, 1 }, out = simd_make_float3( -simd_normalize( run.xy ), 0.f ),
							along = simd_normalize( half );
	const V3 seam = up * 4.f, nose = centre - run + seam;
	const float halfSpan = simd_length( half );
	const float skew = d.biasCm * ( 2 * dye.unit( 2 ) - 1.f );
	const float radius = .5f * std::lerp( d.tongueMinCm, d.tongueMaxCm, dye.unit( 3 ) );
	const float drop = std::lerp( d.dropMinCm, d.dropMaxCm, dye.unit( 4 ) );
	const float curl = 2.4f + 3.2f * dye.unit( 5 );
	const V3 body = ( stripe ? d.dye : d.faded ) * ( .78f + .41f * dye.unit( 6 ) );
	const V3 trim = d.braid * ( .57f + .37f * dye.unit( 7 ) );
	const bool missing = dye.pick( 8, 5 ) == 0;
	const float fold = 1.4f + 2.7f * dye.unit( 9 );
	const float depth = drop - 46.f;
	if ( !( halfSpan > radius + std::abs( skew ) + 7.f && depth > 4 &&
			std::abs( simd_dot( out, along ) ) < .00001f ) )
		throw std::logic_error( "Invalid valance pattern" );
	const auto first = mesh.vertices.size();
	canopy( centre - half + run + seam, 2.f * half, -2.f * run );
	cuboid( centre, half, -run, seam, body, District );
	// The top is behind the signboard. Gather the cloth in columns below
	// its lower bead. A torn half has less braid and a blunter corner.
	const float edge[] = { -halfSpan,	  -halfSpan + 3.f,	   -radius - 5.f + skew, -radius + skew,
						   radius + skew, radius + 5.f + skew, halfSpan - 3,		 halfSpan };
	const float length[] = { 45.f, 47.f, drop - .3f * depth,
							 drop, drop, missing ? drop - .79f * depth : drop - .37f * depth,
							 47.f, 45.f };
	const float hem[] = { 0, .34f, 1.18f, 1, 1, .81f, .22f, 0 };
	const float trough[] = { 0, -.08f, -.37f, .12f, .29f, -.44f, .19f, 0 };
	auto point = [&]( int j, int row ) {
		const float z[] = { 5, 42, length[j] - 2.3f, length[j] - 1.05f, length[j] };
		const float forward[] = { 0, trough[j] * fold, hem[j] * curl - .32f, hem[j] * curl - .08f,
								  hem[j] * curl };
		return nose + along * edge[j] - up * z[row] + out * forward[row];
	};
	const V3 backing = out * .24f;
	for ( int side : { -1, 1 } ) {
		const int j = side < 0 ? 0 : 7;
		for ( int row = 0; row < 4; ++row ) {
			const V3 a = point( j, row ), b = point( j, row + 1 );
			const V3 p = side < 0 ? a : b, q = side < 0 ? b : a;
			face( p, q, q - backing, p - backing, body * .58f, District );
		}
	}
	for ( int j = 0; j < 7; ++j ) {
		const float dark = .96f - .22f * std::abs( trough[j] ) - .25f * injury.deposit;
		for ( int row = 0; row < 4; ++row ) {
			const V3 a = point( j, row ), b = point( j + 1, row ), c = point( j + 1, row + 1 ),
					 e = point( j, row + 1 );
			const V3 pigment = row == 2 && ( !missing || j < 4 ) ? trim : body * ( row == 3 ? .57f : dark );
			face( a, b, c, e, pigment, District );
			face( b - backing, a - backing, e - backing, c - backing, body * .45f, District );
			if ( row == 3 )
				face( e, c, c - backing, e - backing, body * .37f, District );
		}
	}
	// Painted half-round edge on the paired return at the old stitch.
	// A missing segment exposes the darker selvage.
	if ( !missing ) {
		const V3 a = point( 1, 1 ), b = point( 1, 3 );
		beam( a, b, d.beadCm, trim * .78f, District );
	}
	const V2 phase{ dye.unit( 12 ), dye.unit( 13 ) };
	for ( auto j = first; j < mesh.vertices.size(); ++j ) {
		auto& v = mesh.vertices[j];
		const V3 local = v.p.xyz - origin - nose;
		const float length = std::abs( v.n.z ) > .5f ? -simd_dot( out, local ) : -local.z;
		v.uv.xy = phase + V2{ simd_dot( along, local ), length } * .01f;
		v.uv.w = 13;
		v.n.w = .52f + .14f * injury.deposit + .12f * dye.unit( 11 );
	}
	// Only the short level edge of the hanging tongue can feed this
	// outlet. The upper plan remains the entire panel.
	catchment( nose - half, nose + half, 2.f * run, key, point( 3, 4 ), point( 4, 4 ) );
}
