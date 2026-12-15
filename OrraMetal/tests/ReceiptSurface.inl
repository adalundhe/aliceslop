V3 pt( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}
struct Bounds {
	std::vector<V3> scalpSites, trimSites, sleeveSites;
	std::array<std::vector<V3>, 2> gloveSites, cuffSites;
	V3 crown = { 0, 0, -1e4f };
	V3 palm[2]{};
	float spacing = 1e4f, hem = 1e4f, sole[2]{ 1e4f, 1e4f };
	float trimGap = 1e4f, trimHigh = -1e4f, trimLow = 1e4f;
	float tip[2]{ -1e4f, -1e4f };
};
struct Sample {
	std::vector<unsigned> scalp, glove, boot, trim, sleeves;
	std::array<std::vector<unsigned>, 2> cuffs;
	std::array<size_t, 2> gloveCount{};
	std::vector<DressPin> pins;
	struct Edge {
		V3 p;
		unsigned id;
	};
	std::vector<Edge> skirt;
	explicit Sample( const Nell& n ) : pins( n.hands.first ) {
		n.dress->validate( n.mesh );
		for ( auto& p : n.dress->pins )
			pins.at( p.site ) = p;

		for ( unsigned i = 0; i < n.mesh.vertices.size(); ++i ) {
			auto& v = n.mesh.vertices[i];
			auto part = int( v.uv.w );
			V3 p = v.p.xyz;
			if ( part == 4 && v.p.w == 11 && p.z > 154 )
				scalp.push_back( i );
			if ( i >= n.hands.first ) {
				require( v.uv.w == 1.f || v.uv.w == 2.f, "Glove missing hand identity" );
				require( nellSites( v.p, v.uv ) == markBit( part == 1 ? anatomy::HandL : anatomy::HandR ),
						 "Hand vertex assigned to another mark chart" );
				glove.push_back( i );
				++gloveCount[part - 1];
				continue;
			}
			// Nell.cpp tags rigid mounts. Glass.metal binds these to the
			// forearm before evaluating the fitted sleeve.
			if ( part == 1 || part == 2 ) {
				if ( mountChart( v.uv ) ) {
					require( nellSites( v.p, v.uv ) == markBit( part == 1 ? anatomy::CuffL : anatomy::CuffR ),
							 "Rigid mount lost its mark chart" );
					cuffs[part - 1].push_back( i );
				} else if ( p.z <= 115.f )
					sleeves.push_back( i );
			}
			if ( part == 8 )
				trim.push_back( i );
			if ( ( part == 5 || part == 6 ) && p.z < 2 )
				boot.push_back( i );
			if ( part == 7 && p.z < 36 )
				skirt.push_back( { p, i } );
		}
		require( glove.size() == n.hands.bind.size() && !n.hands.skin.empty() &&
					 n.hands.skin.size() <= glove.size() && !n.hands.fields.empty(),
				 "Missing fitted glove data" );
		std::printf( "Receipt vertices %zu scalp, %zu/%zu glove L/R, %zu/%zu rigid cuff L/R, %zu sleeve, "
					 "%zu trim, %zu sole, %zu hem\n",
					 scalp.size(), gloveCount[0], gloveCount[1], cuffs[0].size(), cuffs[1].size(),
					 sleeves.size(), trim.size(), boot.size(), skirt.size() );
		require( !cuffs[0].empty() && !cuffs[1].empty() && !trim.empty(), "Missing a rigid receiver" );
		require( !scalp.empty() && !glove.empty() && !sleeves.empty() && !boot.empty() && !skirt.empty(),
				 "Probe lost a surface" );
	}
	Bounds measure( const Nell& n, const Rig& r, int tick ) const {
		Bounds b;
		auto delta = [&]( float row ) {
			if ( row < 0.f )
				return V3{};
			return quietDelta( listeningKey( tick ),
							   [&]( int t ) { return n.samples[t * n.stride + unsigned( row )]; } );
		};
		for ( auto id : scalp ) {
			auto& v = n.mesh.vertices[id];
			V3 normal = v.n.xyz, d = delta( v.uv.z );
			V3 p = v.p.xyz + d;
			if ( r.face.gate.x > 0 && n.faceMap[id] )
				p = flexSite( r.face, n.faceMap[id], n.fields.data(), v.p.xyz, d, false, normal );
			auto q = pt( r.bones[2], p );
			b.scalpSites.push_back( q );
			if ( q.z > b.crown.z )
				b.crown = q;
		}
		auto head = simd_inverse( r.bones[2] );
		int count[2]{};
		// Reconstruct the delivered hand in facing space. Measure strain
		// from the same immutable pre-gather neighbours as the GPU.
		const auto& h = n.hands;
		std::vector<V3> raw( h.skin.size() ), oriented( raw.size() );
		for ( unsigned k = 0; k < raw.size(); k++ ) {
			const auto& v = n.mesh.vertices[h.first + k];
			auto normal = v.n.xyz;
			raw[k] = glovePoint( r.hands.side[int( v.uv.w ) - 1], h.bind[k], h.fields.data(), v.p.xyz, normal );
			oriented[k] = simd_normalize( normal );
		}
		for ( int k = 0; k < 2; ++k )
			b.gloveSites[k].reserve( gloveCount[k] );
		for ( auto id : glove ) {
			const auto& v = n.mesh.vertices[id];
			const int side = int( v.uv.w ) - 1;
			auto k = id - h.first;
			V3 hand;
			if ( k < raw.size() ) {
				hand = raw[k];
				auto& site = h.skin[k];
				if ( site.inverseLower > 0.f ) {
					auto gather = gloveGather( site, simd_distance( raw[site.lower - h.first], hand ),
											   simd_distance( raw[site.upper - h.first], hand ) );
					hand += oriented[k] * gather.shift;
				}
			} else {
				auto normal = v.n.xyz;
				hand = glovePoint( r.hands.side[side], h.bind[k], h.fields.data(), v.p.xyz, normal );
			}
			b.gloveSites[side].push_back( hand );
			b.palm[side] += hand;
			++count[side];
			b.tip[side] = std::max( b.tip[side], float( hand.z ) );
			// A conservative ellipsoid is a diagnostic, not a collision mesh.
			V3 rel = ( pt( head, hand ) - V3{ .5f, 0, 153.8f } ) / V3{ 10, 9.5f, 11.4f };
			b.spacing = std::min( b.spacing, ( simd_length( rel ) - 1.f ) * 9.5f );
		}
		const auto cloth = r.clothField();
		require( cloth.size() == n.dress->panel.guide.size(), "Missing live garment", tick );
		const auto fabric = [&]( unsigned id ) {
			const auto& p = pins.at( id );
			return p.site == id ? V3( p.read( cloth ).xyz ) : V3{};
		};
		for ( int side = 0; side < 2; ++side ) {
			b.cuffSites[side].reserve( cuffs[side].size() );
			const auto& bone = r.bones[anatomy::limb( anatomy::ForearmL, side )];
			for ( auto id : cuffs[side] )
				b.cuffSites[side].push_back( pt( bone, n.mesh.vertices[id].p.xyz ) + fabric( id ) );
		}
		b.sleeveSites.reserve( sleeves.size() );
		for ( auto id : sleeves ) {
			auto& v = n.mesh.vertices[id];
			V3 p = v.p.xyz;
			b.sleeveSites.push_back( pt( DressMotion::carrier( r, int( v.uv.w ), p ), p ) + fabric( id ) );
		}
		b.trimSites.reserve( trim.size() );
		for ( auto id : trim ) {
			auto p = n.mesh.vertices[id].p.xyz;
			auto q = pt( r.bones[8], p );
			V3 rel = ( pt( head, q ) - V3{ .5f, 0, 153.8f } ) / V3{ 10, 9.5f, 11.4f };
			b.trimSites.push_back( q );
			b.trimGap = std::min( b.trimGap, ( simd_length( rel ) - 1.f ) * 9.5f );
			b.trimHigh = std::max( b.trimHigh, float( q.z - b.crown.z ) );
			b.trimLow = std::min( b.trimLow, float( q.z ) );
		}
		for ( int k = 0; k < 2; ++k ) {
			require( count[k] > 0, "Missing left or right glove", tick );
			b.palm[k] /= float( count[k] );
		}
		for ( auto id : boot ) {
			auto& v = n.mesh.vertices[id];
			int side = int( v.uv.w ) - 5;
			auto p = pt( r.bones[11 + 3 * side], v.p.xyz + delta( v.uv.z ) );
			b.sole[side] = std::min( b.sole[side], float( p.z ) );
		}
		for ( auto e : skirt ) {
			auto p = pt( r.bones[0], clothSurface( r.skirt, e.p ).cm );
			p += fabric( e.id );
			b.hem = std::min( b.hem, float( p.z ) );
		}
		return b;
	}
};
