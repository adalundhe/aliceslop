#pragma once
// The production interface is a stream of final positions and normals.
// Keep the source mesh intact for the existing sleeve and neck controls.
struct OrnamentMonitor {
	Mesh dressed;
	unsigned start = 0, calls = 0;
	float maxGap = 0, maxHistory = 0, maxNormal = 0, leastArea = 1.f, widest = 0;
	size_t outliers = 0, flipped = 0;
	std::vector<Triangle> child;
	std::vector<V3> old;
	ReliefSet mount( const Mesh& m ) {
		tailoring::Ornament piece( m );
		start = unsigned( m.vertices.size() );
		dressed.vertices = m.vertices;
		piece.install( dressed );
		old.resize( piece.mounts.principal.size() );
		for ( size_t i = 0; i < dressed.indices.size(); i += 3 ) {
			const auto* a = &dressed.indices[i];
			if ( std::max( { a[0], a[1], a[2] } ) >= start )
				child.push_back( { a[0], a[1], a[2] } );
		}
		require( child.size() > 275000 && old.size() > 150000, "Missing resolved lace and jewellery" );
		return std::move( piece.mounts );
	}
	void take( const SurfaceProbe& probe, const SurfaceProbe::Sample* sites, unsigned tick, bool cut ) {
		const auto* mount = static_cast<const ReliefMount*>( probe.surface.anchors.contents );
		require( probe.surface.ornamentCount == old.size() && mount, "Missing GPU ornament chart", tick );
		for ( size_t j = 0; j < old.size(); ++j ) {
			const auto& q = mount[j];
			const auto& s = sites[start + j];
			const V3 a = sites[q.a].pos.xyz, x = sites[q.b].pos.xyz - a, y = sites[q.c].pos.xyz - a;
			V3 n = simd_normalize( simd_cross( x, y ) ), u = simd_normalize( x );
			V3 expected = a + q.place.x * x + q.place.y * y + q.place.z * n;
			V3 facing = simd_normalize( q.grain.x * u + q.grain.y * simd_cross( n, u ) + q.grain.z * n );
			if ( q.place.w > 0.f ) {
				size_t slot = size_t( q.place.w );
				require( slot >= old.size() && slot < probe.surface.anchors.length / sizeof( ReliefMount ),
						 "Orphaned moving yarn", tick );
				const auto& r = mount[slot];
				const V3 p = sites[r.a].pos.xyz, x1 = sites[r.b].pos.xyz - p, y1 = sites[r.c].pos.xyz - p;
				V3 w = simd_normalize( simd_cross( x1, y1 ) ), t = simd_normalize( x1 );
				const V3 here = p + r.place.x * x1 + r.place.y * y1 + r.place.z * w;
				V3 next = simd_normalize( r.grain.x * t + r.grain.y * simd_cross( w, t ) + r.grain.z * w );
				expected += ( here - expected ) * q.grain.w;
				facing = simd_normalize( facing + ( next - facing ) * q.grain.w );
			}
			float gap = simd_distance( expected, s.pos.xyz );
			float past = simd_distance( cut ? s.pos.xyz : old[j], s.prior.xyz );
			float normal = simd_distance( facing, s.normal.xyz );
			require( std::isfinite( gap + past + normal ), "Non-finite fitted trim", tick );
			old[j] = s.pos.xyz;
			maxGap = std::max( maxGap, gap );
			maxHistory = std::max( maxHistory, past );
			maxNormal = std::max( maxNormal, normal );
		}
		for ( const auto& q : child ) {
			const auto& v = dressed.vertices;
			auto a = v[q[0]].p.xyz, b = v[q[1]].p.xyz, c = v[q[2]].p.xyz;
			auto p = sites[q[0]].pos.xyz, r = sites[q[1]].pos.xyz, s = sites[q[2]].pos.xyz;
			V3 before = simd_cross( b - a, c - a ), now = simd_cross( r - p, s - p );
			float area = simd_length( now ) / simd_length( before );
			require( std::isfinite( area ), "Invalid trim area", tick );
			leastArea = std::min( leastArea, area );
			widest = std::max( widest, area );
			outliers += area < .25f || area > 4.f;
			// Compare to the same moving normals, allowing sharp silhouette
			// splits. An inversion needs a sign reversal at every corner.
			int crossed = 0;
			for ( unsigned k : q ) {
				float dot0 = simd_dot( v[k].n.xyz, before );
				float dot1 = simd_dot( sites[k].normal.xyz, now );
				if ( dot0 * dot1 < -.08f * simd_length( before ) * simd_length( now ) )
					++crossed;
			}
			if ( crossed == 3 && flipped++ < 5 )
				printf( "Inversion %u %u %u %u material %.0f area %.3f\n", tick, q[0], q[1], q[2], v[q[0]].p.w,
						area );
		}
		++calls;
	}
	void finish() {
		printf( "Detailed collar %u paired poses, %zu additions, %zu refined faces each. Current %.8f cm, "
				"history %.8f cm, normal %.7f. Min/max area %.5f / %.5f. Outliers %zu inversions %zu\n",
				calls, old.size(), child.size(), maxGap, maxHistory, maxNormal, leastArea, widest, outliers,
				flipped );
		require( calls >= 69 && maxGap < .0003f && maxNormal < .002f && maxHistory < .0007f, "Detached trim" );
		require( !outliers && !flipped, "Collapsed or folded detailed trim" );
	}
};
