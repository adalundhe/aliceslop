// Included inside Nell.cpp's anonymous namespace. The file format stores
// full tag and draw order only on triangles. Classify there, *before* the
// leaves and ribbon split vertices are deduplicated. Never infer an island
// from a range of submitted vertex numbers.
struct SettingRead {
	using Study = SettingStudy;
	using Station = Study::Station;
	shared_ptr<Study> study = make_shared<Study>();
	unsigned collar = 0, hip = 0, stones = 0;

	int triangle( int part, unsigned tag, Point p ) {
		int slot = -1;
		if ( part == 4 && ( tag == 263 || tag == 264 ) )
			++study->comb[tag - 263];
		if ( part == 3 ) {
			if ( tag == 1543 )
				slot = int( collar++ / 84 );
			else if ( tag == 8 || ( tag == 7 && p.z > 136.f && p.x > 8.f && abs( p.y ) < 2.2f ) )
				slot = 137;
			else if ( tag == 7 && p.z > 137.f && abs( p.y ) > 12.f )
				slot = p.y > 0.f ? 135 : 136;
		}
		if ( part == 7 ) {
			if ( tag == 1543 ) {
				// 196 shell and 166 rim triangles on each raised socket.
				auto i = hip++;
				slot = i < 724 ? 138 + int( i / 362 ) : 56 + int( ( i - 724 ) / 84 );
			}
			if ( tag == 1544 )
				slot = 138 + int( stones++ / 100 );
		}
		if ( slot >= 0 ) {
			check( slot < 140, "setting topology" );
			++study->mount[slot].triangles;
		}
		return slot;
	}
	struct Sample {
		unsigned index;
		float weight;
	};

	int track( const Nell& n, const vector<Sample>& points ) {
		const auto index = int( study->takes.size() );
		auto& take = study->takes.emplace_back();
		auto limit = []( float a, float b ) {
			return a * b > 0.f ? copysign( min( .5f * abs( a + b ), 2.f * min( abs( a ), abs( b ) ) ), a )
							   : 0.f;
		};
		for ( auto point : points ) {
			auto& v = n.mesh.vertices[point.index];
			check( v.uv.w == 3.f && v.uv.z >= float( n.stride - FittedCount ) &&
					   v.uv.z < float( n.stride - FittedCount + YokeCount ),
				   "missing NY01 setting row" );
			auto sample = [&]( int i ) {
				const auto& d = n.samples[uint32_t( v.uv.z ) + n.stride * ( i % 192 )];
				return V3{ float( d.x ), float( d.y ), float( d.z ) };
			};
			const float scale = point.weight * .001f;
			auto a = sample( 191 ), b = sample( 0 );
			for ( int i = 0; i < 192; ++i ) {
				auto c = sample( i + 1 ), l = b - a, r = c - b;
				take.frame[i].displacement += scale * b;
				take.frame[i].derivative +=
					scale * V3{ limit( l.x, r.x ), limit( l.y, r.y ), limit( l.z, r.z ) };
				a = b;
				b = c;
			}
		}
		return index;
	}

	// Barycentric closest point, including a closest edge or vertex.
	// The garment has pleats where a single radial cast misses the cloth.
	struct Patch {
		V3 point{};
		unsigned ids[3]{};
		V3 weights{};
		float distance = 10000.f;
		void test( V3 pos, V3 a, V3 b, V3 c, unsigned x, unsigned y, unsigned z ) {
			auto l = b - a, r = c - a, v = pos - a;
			auto axis = simd_cross( l, r );
			float area = simd_length_squared( axis );
			if ( area < 1.e-15f )
				return;
			auto accept = [&]( V3 weight ) {
				auto p = a + l * weight.y + r * weight.z;
				float d = simd_length_squared( p - pos );
				if ( d >= distance )
					return;
				distance = d;
				weights = weight;
				point = p;
				ids[0] = x;
				ids[1] = y;
				ids[2] = z;
			};
			float u = simd_dot( simd_cross( v, r ), axis ) / area;
			float w = simd_dot( simd_cross( l, v ), axis ) / area;
			if ( u >= 0.f && w >= 0.f && u + w <= 1.f )
				accept( V3{ 1.f - u - w, u, w } );
			else {
				auto along = [&]( V3 p, V3 q ) {
					return clamp( simd_dot( pos - p, q - p ) / simd_length_squared( q - p ), 0.f, 1.f );
				};
				float ab = along( a, b ), bc = along( b, c ), ca = along( c, a );
				accept( V3{ 1.f - ab, ab, 0 } );
				accept( V3{ 0, 1.f - bc, bc } );
				accept( V3{ ca, 0, 1.f - ca } );
			}
		}
	};

	shared_ptr<const Study> finish( const Nell& n ) {
		check( collar == 4704 && hip == 7360 && stones == 200, "omitted metal chain" );
		const auto& sites = n.mesh.vertices;
		vector<unsigned> members[140];
		vector<Sample> rows;
		study->takes.reserve( 118 + Study::crestCount );
		unsigned crest[Study::crestCount]{};
		float height[Study::crestCount]{};
		for ( unsigned i = 0; i < sites.size(); ++i ) {
			const auto& v = sites[i];
			V3 p = v.p.xyz;
			if ( v.uv.w == 3.f && v.p.w == 4.f && p.z > 143.f ) {
				float angle = atan2( p.y, p.x ) * ( .5f / 3.14159265359f );
				int sector = int( ( angle + 1.5f ) * Study::crestCount ) % Study::crestCount;
				float h = p.z + .44f * simd_length( p.xy );
				if ( h > height[sector] ) {
					height[sector] = h;
					crest[sector] = i;
				}
			}
			if ( !( ( v.uv.w == 3.f || v.uv.w == 7.f ) && ( v.p.w == 7.f || v.p.w == 8.f ) && v.c.w < 0.f ) )
				continue;
			int slot = int( -1.f - v.c.w );
			check( slot >= 0 && slot < 140, "bad setting index" );
			auto& group = members[slot];
			if ( none_of( group.begin(), group.end(), [&]( unsigned j ) {
					 return simd_length_squared( V3( sites[j].p.xyz ) - p ) == 0.f;
				 } ) )
				group.push_back( i );
		}
		for ( int i = 0; i < Study::crestCount; ++i ) {
			check( height[i] > 143.f, "incomplete lace crest" );
			study->crest[i] = { sites[crest[i]].p.xyz, 3, 4, track( n, { { crest[i], 1.f } } ) };
		}
		for ( int i = 0; i < 140; ++i ) {
			auto& m = study->mount[i];
			auto& group = members[i];
			check( !group.empty(), "empty link" );
			m.vertices = unsigned( group.size() );
			bool upper = i < 56 || ( i >= 135 && i < 138 );
			V3 lo = sites[group.front()].p.xyz, hi = lo;
			rows.clear();
			for ( auto id : group ) {
				V3 p = sites[id].p.xyz;
				lo = simd_min( lo, p );
				hi = simd_max( hi, p );
				if ( upper )
					rows.push_back( { id, 1.f / float( group.size() ) } );
			}
			study->rows += unsigned( rows.size() );
			m.bind = { .5f * ( lo + hi ), upper ? 3 : 7, 7, upper ? track( n, rows ) : -1 };
			if ( i < 135 )
				check( m.vertices == 44 && simd_length( hi - lo ) < ( upper ? 1.45f : 2.5f ),
					   "link lost its loop" );
			if ( i >= 135 )
				check( m.triangles == ( i < 137 ? 64u : i == 137 ? 2292u : 462u ), "omitted mount" );
		}
		Patch patch[140];
		const auto& indices = n.mesh.indices;
		for ( size_t k = 0; k < indices.size(); k += 3 ) {
			unsigned x = indices[k], y = indices[k + 1], z = indices[k + 2];
			auto& v = sites[x];
			if ( ( v.uv.w != 3.f && v.uv.w != 7.f ) || v.p.w < 2.f || v.p.w > 4.f )
				continue;
			V3 a = v.p.xyz, b = sites[y].p.xyz, c = sites[z].p.xyz;
			V3 lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
			if ( v.uv.w == 3.f ? ( hi.z < 130.f || hi.x < 0.f ) : ( hi.z < 76.f || hi.y < 7.f ) )
				continue;
			for ( int i = 0; i < 140; ++i ) {
				auto& s = study->mount[i].bind;
				if ( float( s.part ) != v.uv.w )
					continue;
				auto d = simd_min( hi, simd_max( lo, s.p ) ) - s.p;
				if ( simd_length_squared( d ) < min( 25.f, patch[i].distance ) )
					patch[i].test( s.p, a, b, c, x, y, z );
			}
		}
		for ( int i = 0; i < 140; ++i ) {
			auto& p = patch[i];
			auto& m = study->mount[i];
			check( p.distance < 25.f && p.distance > 1.e-10f, "detached jewelry support" );
			rows.clear();
			for ( int k = 0; k < 3; ++k )
				rows.push_back( { p.ids[k], float( p.weights[k] ) } );
			m.ground = { p.point, m.bind.part, int( sites[p.ids[0]].p.w ),
						 m.bind.part == 3 ? track( n, rows ) : -1 };
			m.outward = simd_normalize( m.bind.p - p.point );
			m.weight = p.weights;
			for ( int j = 0; j < 3; ++j )
				m.backing[j] = sites[p.ids[j]].p.xyz;
			if ( i < 135 )
				for ( unsigned j = 0; j < 44; ++j ) {
					study->rim[i][j] = m.bind.p - sites[members[i][j]].p.xyz;
					m.radiusCm = std::max( m.radiusCm, simd_length( study->rim[i][j] ) );
				}
			for ( auto id : members[i] )
				m.thickness = max( m.thickness, simd_dot( m.bind.p - sites[id].p.xyz, m.outward ) );
		}
		for ( auto r : Study::route )
			for ( int i = r.first; i <= r.last; ++i ) {
				auto at = [&]( int j ) { return study->mount[clamp( j, r.first, r.last )].bind.p; };
				auto& m = study->mount[i];
				m.tangent = simd_normalize( at( i + 1 ) - at( i - 1 ) );
				m.pitch = simd_length( at( i + 1 ) - at( i ) );
			}
		check( bool( n.dress ), "no fitted cloth for hip chains" );
		study->stock = n.dress->stock;
		check( bool( study->stock ), "missing fitted knit" );
		check( study->complete(), "invalid jewel study" );
		return study;
	}
};
