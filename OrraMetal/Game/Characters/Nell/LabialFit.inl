// NP01 and NTF5 are registered on their original authoring coordinates
// before fitting the inner turn. Pad travel still uses those same rows.
void fitLabialSurface( Mesh& mesh, size_t firstSite, size_t firstCorner, StriaeRead& creases,
					   furrow::Field& output ) {
	PadSite::validate();
	const auto& p = resources::LipRelief::Nell.data;
	check( p.startMm > 0.f && p.startMm < p.crestMm && p.crestMm <= p.releaseMm && p.releaseMm < p.endMm &&
			   p.endMm <= 21.f && p.returnMm > 0.f && p.halfHeightMm > 2.f * p.returnMm && p.recessMm >= 0.f &&
			   p.recessMm < p.returnMm && abs( p.incline ) < .5f && p.fullDepthMm > 0.f &&
			   p.fullDepthMm < p.fadeDepthMm && p.fullHeightMm > p.halfHeightMm &&
			   p.fullHeightMm < p.fadeHeightMm && p.fanAltitudeMm > 0.f && p.fanAltitudeMm < p.halfHeightMm,
		   "invalid LipRelief profile" );
	auto fall = []( float a, float b, float t ) { return PadSite::plateau( ( t - a ) / ( b - a ) ); };
	auto offset = [&]( const Vertex& v ) -> V3 {
		if ( v.uv.w != 4 || ( v.p.w != 11 && v.p.w != 13 ) || v.p.x < 7 || v.p.z < 148 || v.p.z > 150 )
			return V3{};
		const float w = 10.f * abs( v.p.y );
		if ( w <= p.startMm )
			return creases.offsetCm( v );
		if ( w >= p.endMm )
			return V3{};
		const auto row = PadSite::section( w );
		const float depth = 10.f * v.p.x - .5f * ( row.depth0 + row.depth1 );
		const float h = ( v.p.z - 148.8f ) * 10.f - row.mid();
		const float weight = ( 1.f - fall( p.startMm, p.crestMm, w ) ) * fall( p.releaseMm, p.endMm, w ) *
							 fall( p.fullHeightMm, p.fadeHeightMm, abs( h ) ) *
							 fall( p.fullDepthMm, p.fadeDepthMm, abs( depth ) );
		if ( weight <= 0.f )
			return V3{};
		if ( v.uv.z < 0 )
			throw runtime_error( "Nell import: unbound oral fold" );
		const float s = clamp( ( h + row.normal.x * p.incline * depth ) / p.halfHeightMm, -1.f, 1.f );
		const float turn = s * ( 1.5f - .5f * s * s );
		const float z = -weight * p.returnMm * turn;
		const float x = p.incline * z - p.recessMm * weight * ( 1.f - turn * turn );
		return .1f * V3{ x, 0.f, z };
	};
	auto fit = relief::bind( mesh, firstSite, firstCorner, .1f * p.fanAltitudeMm, offset,
							 [&]( size_t index, unsigned group, V3 shift ) {
								 creases.group( mesh.vertices[index], unsigned( index ), group, shift );
							 } );
	creases.finish( mesh, firstSite, output );
	check( fit.vertices > 0 && fit.peakCm > 0.f, "missing oral relief" );
	fprintf( stderr, "Labial fit %u sites, %u shared facets, maximum %.5f mm\n", fit.vertices, fit.joined,
			 10.f * fit.peakCm );
}
