// Project real ORR2 triangles onto a one-pixel diagnostic. Use the
// production solveSite and projectSurface paths, including prior motion, sparse
// controls, NP01 interpolation and actual deformed vertex normals.
struct TriangleSample {
	Vertex v[3]{};
	Delta take[3 * 192]{};
	FaceDelta fields[3 * 31]{};
	uint32_t links[3]{};
	int layer = 0;
};
constexpr int surfaces[][2] = { { 11, 36 }, { 11, 40 }, { 13, 33 }, { 13, 24 },
								{ 14, 15 }, { 14, 20 }, { 5, 33 } };
using FaceSet = std::array<TriangleSample, std::size( surfaces )>;
FaceSet triangles( const Nell& nell ) {
	FaceSet chosen{};
	float score[std::size( surfaces )]{};
	const auto& m = nell.mesh;
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto* id = m.indices.data() + i;
		auto first = m.vertices[id[0]];
		if ( first.uv.w != 4.f )
			continue;
		for ( size_t j = 0; j < chosen.size(); ++j ) {
			if ( first.p.w != surfaces[j][0] )
				continue;
			V3 p[3]{};
			float dz = 0;
			bool legal = true;
			for ( int k = 0; k < 3; ++k ) {
				const auto& v = m.vertices[id[k]];
				legal &= v.uv.w == 4.f && v.p.w == first.p.w;
				p[k] = v.p.xyz;
				auto row = nell.faceMap.at( id[k] );
				for ( unsigned q = 0; q < faceCount( row ); ++q ) {
					auto d = nell.fields.at( faceStart( row ) + q );
					if ( d.layer == surfaces[j][1] )
						dz += d.z;
				}
			}
			if ( !legal || std::abs( dz ) < 45.f )
				continue;
			V3 a = p[1] - p[0], b = p[2] - p[0];
			float area = simd_length( simd_cross( a, b ) );
			float merit = std::abs( dz ) * std::min( area, .003f ) /
						  std::max( .003f, simd_length_squared( a ) + simd_length_squared( b ) );
			if ( merit <= score[j] )
				continue;
			score[j] = merit;
			auto& group = chosen[j];
			group.layer = surfaces[j][1];
			unsigned head = 0;
			for ( int k = 0; k < 3; ++k ) {
				auto& v = group.v[k];
				v = m.vertices[id[k]];
				auto range = nell.faceMap.at( id[k] );
				group.links[k] = ( range & 0xf800001fu ) | ( head << 5 );
				for ( unsigned q = 0; q < faceCount( range ); ++q )
					group.fields[head++] = nell.fields.at( faceStart( range ) + q );
				if ( v.uv.z >= 0 ) {
					for ( unsigned s = 0; s < 192; ++s )
						group.take[3 * s + k] = nell.samples.at( s * nell.stride + unsigned( v.uv.z ) );
					v.uv.z = float( k );
				}
			}
		}
	}
	for ( float peak : score )
		require( peak > 0, "Missing sampled facial triangle" );
	return chosen;
}

V4 drawTriangle( id<MTLRenderCommandEncoder> encoder, const TriangleSample& source, size_t pixel, bool omit ) {
	View view{};
	NeckFrames history{};
	Object object{ matrix_identity_float4x4, matrix_identity_float4x4, { 1, 0, 1, 0 }, {} };
	uint32_t ranges[3]{};
	if ( !omit )
		std::copy_n( source.links, 3, ranges );
	V4 expected{};
	V3 triangle[3]{};
	for ( int t = 0; t < 2; ++t ) {
		auto& pose = t ? view.prev : view.now;
		auto& neck = t ? history.prev : history.now;
		pose.model = pose.clip = matrix_identity_float4x4;
		for ( auto& b : pose.bones )
			b = matrix_identity_float4x4;
		pose.frame = V4{ t ? 34.2f : 34.6f, 3, 0, 0 };
		float activation = t ? .16f : .81f;
		auto& f = neck.face;
		f.channel[source.layer / 4][source.layer % 4] = activation;
		f.gate = V4{ 1, activation, activation, 0 };
		for ( int k = 0; k < 3; ++k ) {
			auto v = source.v[k];
			V3 quiet{};
			if ( v.uv.z >= 0 )
				quiet = quietDelta( pose.frame.x, [&]( int frame ) { return source.take[3 * frame + k]; } );
			V3 n = v.n.xyz;
			auto p = flexSite( f, ranges[k], source.fields, v.p.xyz, quiet, true, n );
			expected[t] += p.z / 3.f;
			if ( !t ) {
				triangle[k] = p;
				expected.zw += simd_normalize( n ).xz / 3.f;
			}
		}
	}
	// Map the actual centroid onto pixel centre with independent edge
	// coordinates. No expansion or editing of the production vertices.
	V3 a = triangle[1] - triangle[0], b = triangle[2] - triangle[0];
	V3 n = simd_cross( a, b );
	float inv = 3.f / simd_length_squared( n );
	require( std::isfinite( inv ), "Degenerate facial projection" );
	V3 u = simd_cross( b, n ) * inv, v = simd_cross( n, a ) * inv;
	auto row = [&]( V3 dir ) { return simd_make_float4( dir, -1.f - simd_dot( dir, triangle[0] ) ); };
	view.now.clip = simd_transpose( simd_matrix( row( u ), row( v ), V4{ 0, 0, 0, .5f }, V4{ 0, 0, 0, 1 } ) );
	[encoder setVertexBytes:source.v length:sizeof source.v atIndex:0];
	[encoder setVertexBytes:&view length:sizeof view atIndex:1];
	[encoder setVertexBytes:&object length:sizeof object atIndex:2];
	[encoder setVertexBytes:source.take length:sizeof source.take atIndex:3];
	[encoder setVertexBytes:&history length:sizeof history atIndex:4];
	[encoder setVertexBytes:ranges length:sizeof ranges atIndex:7];
	[encoder setVertexBytes:source.fields length:sizeof source.fields atIndex:8];
	const MTLViewport viewport{ double( pixel ), 0, 1, 1, 0, 1 };
	[encoder setViewport:viewport];
	[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
	return expected;
}
