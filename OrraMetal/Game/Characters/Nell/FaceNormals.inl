// Compute oriented area changes once from the final indexed ORR2 mesh.
// Merge the three sorted streams, including corners with no displacement.
// A welded site receives the full fan even when UV or roughness splits it.
void finishFace( Nell& nell ) {
	const auto& mesh = nell.mesh;
	auto& fields = nell.fields;
	const auto& links = nell.faceMap;
	check( links.size() == mesh.vertices.size() && !fields.empty(), "face stream shape" );
	struct Pair {
		Point rest, bent;
	};
	vector<Pair> fan( fields.size() );
	vector<unsigned char> used( fields.size() );
	auto add = []( Point& p, V3 a ) {
		p.x += a.x;
		p.y += a.y;
		p.z += a.z;
	};
	auto unpack = []( Point p ) { return V3{ p.x, p.y, p.z }; };
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto ids = mesh.indices.data() + i;
		unsigned ranges[] = { links[ids[0]], links[ids[1]], links[ids[2]] };
		if ( !( ranges[0] | ranges[1] | ranges[2] ) )
			continue;
		unsigned cursor[3], end[3];
		V3 p[3], n[3];
		for ( int k = 0; k < 3; ++k ) {
			auto& v = mesh.vertices[ids[k]];
			p[k] = v.p.xyz;
			n[k] = v.n.xyz;
			cursor[k] = faceStart( ranges[k] );
			end[k] = cursor[k] + faceCount( ranges[k] );
			if ( end[k] > fields.size() )
				throw runtime_error( "Nell import: invalid facial range" );
		}
		V3 edge = p[1] - p[0], other = p[2] - p[0], rest = simd_cross( edge, other );
		for ( ;; ) {
			short layer = FaceChannels;
			for ( int k = 0; k < 3; ++k )
				if ( cursor[k] < end[k] )
					layer = min( layer, fields[cursor[k]].layer );
			if ( layer == FaceChannels )
				break;
			V3 delta[3]{};
			unsigned index[3]{};
			for ( int k = 0; k < 3; ++k ) {
				if ( cursor[k] == end[k] || fields[cursor[k]].layer != layer )
					continue;
				index[k] = cursor[k] + 1;
				auto d = fields[cursor[k]++];
				delta[k] = .0001f * V3{ float( d.x ), float( d.y ), float( d.z ) };
			}
			V3 bent = simd_cross( edge + delta[1] - delta[0], other + delta[2] - delta[0] );
			for ( int k = 0; k < 3; ++k ) {
				if ( !index[k] )
					continue;
				auto& a = fan[index[k] - 1];
				used[index[k] - 1] = 1;
				float sign = simd_dot( rest, n[k] ) < 0 ? -1.f : 1.f;
				add( a.rest, rest * sign );
				add( a.bent, bent * sign );
			}
		}
	}
	check( find( used.begin(), used.end(), 0 ) == used.end(), "unreferenced face displacement" );
	size_t altered = 0;
	for ( size_t i = 0; i < fan.size(); ++i ) {
		auto a = unpack( fan[i].rest ), b = unpack( fan[i].bent );
		if ( simd_length_squared( a ) < 1.e-21f || simd_length_squared( b ) < 1.e-21f )
			continue;
		V3 dn = ( simd_normalize( b ) - simd_normalize( a ) ) * 8192.f;
		auto& f = fields[i];
		f.nx = short( lroundf( dn.x ) );
		f.ny = short( lroundf( dn.y ) );
		f.nz = short( lroundf( dn.z ) );
		altered += bool( f.nx || f.ny || f.nz );
	}
	check( altered > 0, "face normals missing" );
	fprintf( stderr, "Face: %zu links, %zu bent normals, %zu bytes GPU\n", fields.size(), altered,
			 sizeof( FaceDelta ) * fields.size() + sizeof( uint32_t ) * links.size() );
}
