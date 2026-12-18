// Keep the same two authored seats for the material chart and the
// final accessory. Raised work may settle slightly during seam fitting.
static std::array<unsigned, 2> sashBedSites( const Mesh& m, std::span<const uint16_t> tags ) {
	std::array<unsigned, 2> support{};
	nellGilt::visit(
		m,
		[&]( auto panel, auto raised ) {
			support[0] = panel[3 * 26564 + 2];
			// Rib 3 after the two rolled bands. Ring 6, radial point 1.
			constexpr unsigned rib = 3 * ( 2 * 3486 + 3 * 364 );
			support[1] = raised[rib + ( 6 * 4 + 1 ) * 6];
		},
		tags );
	return support;
}
static std::array<V3, 2> sashBedPoints( const Mesh& m, std::span<const uint16_t> tags ) {
	const auto index = sashBedSites( m, tags );
	return { V3( m.vertices.at( index[0] ).p.xyz ), V3( m.vertices.at( index[1] ).p.xyz ) };
}
// NS01 is a separate garment ornament. Its vertices enter the same hip,
// history, reflection, depth and shadow paths as the existing fitted skirt.
// Check the two actual 771 binding sites before appending any new geometry.
void readSash( Nell& nell, const string& dir, const vector<uint16_t>& tags ) {
	File f( dir + "nell_sash.orra", false, false, "NS01" );
	auto demand = [&]( bool ok, const char* why ) {
		if ( !ok )
			throw runtime_error( "Nell import: " + f.name + " " + why );
	};
	f.tag( "NS01" );
	constexpr B identity[] = { 0x5c, 0xc3, 0xe9, 0x52, 0x7c, 0x3e, 0x4b, 0xc2,
							   0x9b, 0x93, 0x5d, 0x36, 0xf0, 0x6b, 0x5f, 0x2e };
	demand( !memcmp( f.take( sizeof( identity ) ), identity, sizeof( identity ) ), "wrong accessory UUID" );
	constexpr unsigned sites = 1704, triangles = 3360;
	demand( f.read<uint32_t>() == sites && f.read<uint32_t>() == triangles, "unexpected topology" );
	auto checksum = f.read<uint32_t>();
	size_t bytes = f.data.size() - f.cursor;
	demand( bytes == 36 * sites + 6 * triangles &&
				crc32( 0, f.data.data() + f.cursor, uInt( bytes ) ) == checksum,
			"damaged accessory" );

	auto& m = nell.mesh;
	const auto start = uint32_t( m.vertices.size() );
	demand( tags.size() == start && nell.faceMap.size() == start, "tagged site count" );
	constexpr V3 root[] = { { -6.836404f, 13.528646f, 101.404312f }, { -7.507155f, 11.746895f, 102.200439f } };
	// The outer foot is sewn directly to the silk. The other rests
	// on a raised rib. Read the same material station after the fit,
	// without weakening the checks on the original NS01 data.
	const auto support = sashBedPoints( m, tags );
	demand( simd_distance( support[0], root[0] ) < .001f && simd_distance( support[1], root[1] ) < .03f,
			"displaced sash bed" );
	const V3 shift = support[1] - root[1];
	auto seats = [&]( V3 p, const V3* sites ) {
		return unsigned( simd_distance_squared( p, sites[0] ) < .000001f ) |
			   ( unsigned( simd_distance_squared( p, sites[1] ) < .000001f ) << 1 );
	};
	unsigned cloth = 0, feet = 0, fitted = 0;
	for ( unsigned k = 0; k < start && cloth != 3; ++k )
		if ( tags[k] == 771 && m.vertices[k].uv.w == 7.f && m.vertices[k].p.w == 3.f )
			cloth |= seats( m.vertices[k].p.xyz, support.data() );
	demand( cloth == 3, "missing silk support" );
	V3 tip{ -9.01f, 14.19f, 102.47f };
	V3 plane = simd_normalize( V3{ .26f, .96f, .07f } );
	float edge = 10.f, dark = 1.f, bright = 0.f;
	auto vector3 = [&]() { return V3{ f.read<float>(), f.read<float>(), f.read<float>() }; };
	for ( unsigned k = 0; k < sites; ++k ) {
		V3 p = vector3(), n = vector3(), c = vector3();
		demand( simd_distance_squared( tip, p ) < 16.f && simd_dot( p - tip, plane ) <= .02f &&
					abs( simd_length_squared( n ) - 1.f ) < .001f && simd_all( c > 0.f ) &&
					simd_all( c < 1.f ) && c.x > c.y && c.y > c.z,
				"invalid site, normal or pigment" );
		feet |= seats( p, root );
		// The complete fluted bed and rolled lip move together. Fade
		// the small offset along the chased leaf before its free boss.
		// Transform the normal by the inverse transpose of the same map.
		const V3 r = p - root[1];
		const float d = simd_length( r );
		constexpr float bed = .36f, span = 1.20f;
		if ( d < bed + span ) {
			const float t = std::clamp( ( d - bed ) / span, 0.f, 1.f );
			const float weight = 1.f - t * t * ( 3.f - 2.f * t );
			if ( t > 0.f ) {
				const V3 grad = ( 6.f * t * ( t - 1.f ) / ( span * d ) ) * r;
				n = simd_normalize( n - grad * ( simd_dot( n, shift ) / ( 1.f + simd_dot( grad, shift ) ) ) );
			}
			p += weight * shift;
		}
		fitted |= seats( p, support.data() );
		edge = min( edge, simd_distance( p, tip ) );
		dark = min( dark, c.x );
		bright = max( bright, c.x );
		// A fixed waist (part 7) follows bone 0. Negative c.w remains
		// reserved for the independently simulated settings palette.
		m.vertices.push_back( { simd_make_float4( p, 7.f ),
								simd_make_float4( n, .28f ),
								simd_make_float4( c, 0.f ),
								{ 0.f, 0.f, -5.f, 7.f } } );
		nell.faceMap.push_back( 0 );
	}
	demand( feet == 3 && fitted == 3 && edge < .04f && dark < .12f && bright > .53f,
			"attachment, relief or wear missing" );
	array<bool, sites> used{};
	for ( unsigned k = 0; k < triangles; ++k ) {
		uint16_t ids[] = { f.read<uint16_t>(), f.read<uint16_t>(), f.read<uint16_t>() };
		V3 p[3], normal{};
		for ( unsigned j = 0; j < 3; ++j ) {
			demand( ids[j] < sites, "triangle outside ornament" );
			used[ids[j]] = true;
			const auto& v = m.vertices[start + ids[j]];
			p[j] = v.p.xyz;
			normal += v.n.xyz;
			m.indices.push_back( start + ids[j] );
		}
		V3 area = simd_cross( p[2] - p[0], p[1] - p[0] );
		demand( simd_dot( area, normal ) > 1.e-8f, "collapsed or inverted ornament" );
	}
	demand( find( used.begin(), used.end(), false ) == used.end(), "omitted relief" );
	f.end();
	fprintf( stderr, "NS01 %u sites, %u triangles. Linear red %.4f to %.4f\n", sites, triangles, dark, bright );
}
