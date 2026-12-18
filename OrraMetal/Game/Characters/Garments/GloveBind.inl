// Art/export_yard_hands.py and export_glove_binding.py. Resolve all six
// sidecars before appending the first surface. Split material coordinates,
// shared pressure and joint records. Keep the upper ORR2 sleeves and cuffs.
struct HandSource {
	struct Pigment {
		B r, g, b;
	};
	struct Chart {
		unsigned site;
		float u, v, flush, arc, depth, branch, amount;
		B pigment[4];
	};
	struct Weight {
		unsigned short packed, mix, wrist, count;
	};
	struct Field {
		float distance[6], amplitude[6];
	};
	static_assert( sizeof( Pigment ) == 3 && sizeof( Chart ) == 36 && sizeof( Weight ) == 8 &&
				   sizeof( Field ) == 48 );
	vector<Point> points, climate;
	vector<Delta> normals;
	vector<Pigment> pigment;
	vector<unsigned> ids;
	vector<unsigned short> tags;
	vector<Chart> chart;
	vector<V2> leather;
	vector<Field> lines;
	vector<HandBind> bind;
	vector<unsigned> first;
	template <class T> void block( File& file, vector<T>& out, size_t length ) {
		size_t bytes = length * sizeof( T );
		auto data = file.take( bytes );
		out.resize( length );
		memcpy( out.data(), data, bytes );
	}
	void read( unsigned arm, int side, File& mesh, File& binding, File& uv, File& rest, File& folds, File& oil,
			   vector<HandDelta>& changes ) {
		const unsigned expected = mesh.read<unsigned>(), count = mesh.read<unsigned>(),
					   faces = mesh.read<unsigned>();
		check( expected == arm && count && count <= 140000 && faces && faces <= 280000, "NH01 arm mismatch" );
		block( mesh, points, count );
		block( mesh, normals, count );
		block( mesh, pigment, count );
		block( mesh, ids, 3 * faces );
		block( mesh, tags, faces );
		first.assign( count, UINT32_MAX );
		unsigned skin = 0, limit = 0;
		for ( unsigned i = 0; i < faces; i++ ) {
			unsigned material = tags[i] & 255u, path = unsigned( tags[i] ) >> 8u;
			check( material == 5 || material == 6 || material == 9, "NH01 finish" );
			check( ( path >= 10 && path <= 14 ) || ( path == 0 && material == 6 ), "NH01 digit" );
			for ( unsigned j = 3 * i; j < 3 * i + 3; ++j ) {
				check( ids[j] < count, "NH01 index" );
				if ( material != 6 ) {
					check( j == skin++, "NH01 skin run" );
					limit = max( limit, ids[j] + 1 );
				}
			}
		}
		check( skin > 0 && skin < ids.size() && limit < count && uv.read<unsigned>() == skin, "HC01 topology" );
		block( uv, chart, skin );
		block( oil, climate, limit );
		block( folds, lines, limit );
		for ( unsigned i = 0; i < limit; i++ ) {
			auto c = climate[i];
			check( c.x >= 0 && c.x <= 1 && c.y >= 0 && c.y <= 1 && c.z >= 0 && c.z <= 1, "NW01 climate" );
			for ( int k = 0; k < 6; k++ )
				check( isfinite( lines[i].distance[k] ) && isfinite( lines[i].amplitude[k] ) &&
						   lines[i].amplitude[k] >= 0,
					   "NF01 fold" );
		}
		for ( unsigned i = 0; i < skin; i++ ) {
			auto& c = chart[i];
			check( c.site == ids[i] && c.u >= 0 && c.u <= 1 && c.v >= 0 && c.v <= 1 && c.flush >= 0 &&
					   c.flush <= 1 && isfinite( c.arc + c.depth + c.branch + c.amount ),
				   "HC01 corner" );
		}
		const unsigned length = rest.read<unsigned>(), indexCrc = rest.read<unsigned>(),
					   uvCrc = rest.read<unsigned>();
		check( length == ids.size() - skin &&
				   indexCrc ==
					   crc32( 0, reinterpret_cast<const B*>( ids.data() + skin ), length * sizeof( unsigned ) ),
			   "GR01 index integrity" );
		block( rest, leather, length );
		check( uvCrc == crc32( 0, reinterpret_cast<const B*>( leather.data() ), length * sizeof( V2 ) ),
			   "GR01 UV integrity" );
		for ( unsigned i = 0; i < length; i++ ) {
			auto xy = leather[i];
			check( ids[i + skin] >= limit && xy.x >= 0 && xy.x <= 1 && xy.y >= 0 && xy.y <= 1, "GR01 seam" );
		}
		const unsigned n = binding.read<unsigned>(), deltaCount = binding.read<unsigned>();
		check( n == count && deltaCount && deltaCount <= 8 * count, "NG01 dimensions" );
		vector<Point> reference;
		vector<Weight> weights;
		vector<HandDelta> deltas;
		block( binding, reference, n );
		block( binding, weights, n );
		block( binding, deltas, deltaCount );
		for ( const auto& d : deltas )
			check( d.channel >= 0 && d.channel < 26, "NG01 channel" );
		// The exporter guarantees exact rest positions but a sidecar with
		// repeated rows is ambiguous even when the two counts agree.
		unordered_map<Point, unsigned, Key> byPosition;
		byPosition.reserve( n );
		unsigned cursor = 0;
		vector<HandBind> source( n );
		for ( unsigned i = 0; i < n; ++i ) {
			auto p = reference[i];
			check( isfinite( p.x + p.y + p.z ) && p.x * p.x + p.y * p.y + p.z * p.z <= 40000.f &&
					   ( ( p.y > 0 ) == bool( side ) ) && byPosition.emplace( p, i ).second,
				   "NG01 position" );
			auto w = weights[i];
			unsigned short a = w.packed & 255u, b = w.packed >> 8u;
			check( a < 20 && b < 20 && w.count <= 8 && cursor + w.count <= deltaCount, "NG01 joint" );
			if ( w.wrist != 65535 ) {
				check( !a && !b && !w.mix, "wrist applied twice" );
				// Blend directly from forearm to wrist, with the original
				// 16-bit weight. Never apply the generic sleeve blend here.
				a = 20;
				b = 0;
				w.mix = w.wrist;
			}
			source[i] = { unsigned( changes.size() ) + cursor, 0, a, b, w.mix, w.count };
			cursor += w.count;
		}
		check( cursor == deltaCount, "NG01 orphan changes" );
		changes.insert( changes.end(), deltas.begin(), deltas.end() );
		bind.resize( n );
		for ( unsigned i = 0; i < n; i++ ) {
			auto it = byPosition.find( points[i] );
			check( it != byPosition.end(), "unbound NH01 point" );
			bind[i] = source[it->second];
			bind[i].source = i;
			const auto& normal = normals[i];
			int64_t sq = int64_t( normal.x ) * normal.x + int64_t( normal.y ) * normal.y +
						 int64_t( normal.z ) * normal.z;
			check( sq > 32764ll * 32764 && sq < 32770ll * 32770, "NH01 normal" );
			byPosition.erase( it );
		}
	}
	struct Split {
		unsigned id;
		float u, v, arc, depth, branch, amount;
		bool operator==( const Split& ) const = default;
	};
	struct SplitHash {
		size_t operator()( const Split& key ) const {
			size_t value = key.id;
			for ( float f : { key.u, key.v, key.arc, key.depth, key.branch, key.amount } )
				value = ( value ^ hash<float>{}( f ) ) * 1099511628211ull;
			return value;
		}
	};
	void submit( Nell& nell, int side, bool skin ) {
		auto& h = nell.hands;
		auto& out = nell.mesh;
		unordered_map<Split, unsigned, SplitHash> split;
		split.reserve( skin ? climate.size() : points.size() - climate.size() );
		unsigned start = skin ? 0 : unsigned( chart.size() ),
				 end = skin ? unsigned( chart.size() ) : unsigned( ids.size() );
		for ( unsigned i = start; i < end; ++i ) {
			unsigned id = ids[i];
			auto p = points[id];
			Split edge{ id, 0, 0, 0, 0, 0, 0 };
			auto c = pigment[id];
			V4 color = V4{ float( c.r ), float( c.g ), float( c.b ), 0 } * ( 1.f / 255.f );
			if ( skin ) {
				const auto& t = chart[i];
				edge = { id, t.u, t.v, t.arc, t.depth, t.branch, t.amount };
				color = V4{ float( t.pigment[0] ), float( t.pigment[1] ), float( t.pigment[2] ),
							float( t.pigment[3] ) } *
						( 1.f / 255.f );
			} else {
				auto xy = leather[i - start];
				edge.u = xy.x;
				edge.v = xy.y;
			}
			auto [entry, added] = split.emplace( edge, unsigned( out.vertices.size() ) );
			out.indices.push_back( entry->second );
			if ( !added )
				continue;
			if ( first[id] == UINT32_MAX )
				first[id] = entry->second;
			if ( skin ) {
				auto field = climate[id];
				h.paint.push_back( { { edge.arc, edge.depth, edge.branch, edge.amount },
									 { chart[i].flush, field.x, field.y, field.z } } );
				KnuckleSite site{};
				memcpy( site.distance, lines[id].distance, sizeof site.distance );
				memcpy( site.amplitude, lines[id].amplitude, sizeof site.amplitude );
				h.skin.push_back( site );
			}
			auto n = normals[id];
			float mat = float( tags[i / 3] & 255u );
			float rough = mat == 5 ? .49f : mat == 6 ? .53f : .33f;
			Vertex v = {
				{ p.x, p.y, p.z, mat },
				simd_make_float4( V3{ float( n.x ), float( n.y ), float( n.z ) } * ( 1.f / 32767.f ), rough ),
				color,
				{ edge.u, edge.v, -2.f - float( h.bind.size() ), float( side + 1 ) } };
			out.vertices.push_back( v );
			nell.faceMap.push_back( 0 );
			h.bind.push_back( bind[id] );
		}
	}
	void neighbours( Nell& nell, int side ) {
		check( find( first.begin(), first.end(), UINT32_MAX ) == first.end(), "unused NH01 vertex" );
		// Ring dimensions are part of the Blender authoring contract in
		// export_yard_hands.py. A nail is a separate 19 by 17 shell.
		constexpr unsigned rays = 40, rings = 93, stride = rays * rings + 19 * 17;
		check( climate.size() == 5 * stride, "unexpected Night finger layout" );
		auto& h = nell.hands;
		auto& m = nell.mesh.vertices;
		for ( unsigned i = 0; i < h.skin.size(); i++ ) {
			const Vertex& v = m[h.first + i];
			if ( int( v.uv.w ) != side + 1 )
				continue;
			auto id = h.bind[i].source, row = ( id % stride ) / rays;
			if ( !row || row >= rings - 1 )
				continue;
			auto& k = h.skin[i];
			k.lower = first[id - rays];
			k.upper = first[id + rays];
			float a = simd_distance( m[k.lower].p.xyz, v.p.xyz ),
				  b = simd_distance( m[k.upper].p.xyz, v.p.xyz );
			check( a > .000001f && b > .000001f, "collapsed NF01 span" );
			k.inverseLower = 1.f / a;
			k.inverseUpper = 1.f / b;
		}
		h.sites[side] = unsigned( points.size() );
	}
};
void readHands( Nell& nell, const string& dir, const array<unsigned, 2>& arms ) {
	File mesh( dir + "nell_hands.orra" ), binding( dir + "nell_glove_binding.orra" ),
		rest( dir + "nell_glove_rest.orra" );
	File uv( dir + "nell_hand_chart.orra", false, false, "HC01" ),
		folds( dir + "nell_digit_folds.orra", false, false, "NF01" ),
		oil( dir + "nell_hand_weather.orra", false, false, "NW01" );
	mesh.tag( "NH01" );
	binding.tag( "NG01" );
	rest.tag( "GR01" );
	uv.tag( "HC01" );
	folds.tag( "NF01" );
	oil.tag( "NW01" );
	array<HandSource, 2> parts;
	auto& h = nell.hands;
	h = {};
	for ( int i = 0; i < 2; ++i )
		parts[i].read( arms[i], i, mesh, binding, uv, rest, folds, oil, h.fields );
	for ( File* file : { &mesh, &binding, &rest, &uv, &folds, &oil } )
		file->end();
	h.first = unsigned( nell.mesh.vertices.size() );
	for ( bool skin : { true, false } )
		for ( int i = 0; i < 2; ++i )
			parts[i].submit( nell, i, skin );
	for ( int i = 0; i < 2; i++ )
		parts[i].neighbours( nell, i );
	check( h.first + h.bind.size() == nell.mesh.vertices.size() &&
			   nell.faceMap.size() == nell.mesh.vertices.size() && h.skin.size() == h.paint.size() &&
			   !h.skin.empty() && !h.fields.empty(),
		   "incomplete Night glove" );
	fprintf( stderr, "NH01 %u + %u sites, %zu split, %zu HC01, %zu NG01 displacement and normal fields\n",
			 h.sites[0], h.sites[1], h.bind.size(), h.paint.size(), h.fields.size() );
}
