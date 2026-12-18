// Sparse signed offsets, not a second expression track. The source ID and
// exact unaltered fitted point must both agree with the loaded NP01 row.
class StriaeRead {
	struct Span {
		std::array<unsigned, 4> index;
		float confidence;
	};
	struct Sample {
		unsigned site, group, row;
		V3 shift;
	};
	struct State {
		std::vector<Span> axes;
		std::vector<Sample> sample;
		unsigned first = 0;
		unsigned used = 0;
		vector<V3> displacement;
		vector<bool> seen;
	};
	Instance<resources::LipStriae::Data, State> field{ &resources::LipStriae::Nell };

public:
	void bind( const string& dir, unsigned first, const vector<unsigned>& ids, const vector<Point>& rest ) {
		const auto& p = field.base->data;
		auto& s = field.state;
		const auto path = dir + "nell_labial.orra";
		File f( path, false, false, "NLF2" );
		check( s.displacement.empty() && ids.size() == rest.size() && p.points && p.points <= ids.size(),
			   path + " missing or repeated lip sheet" );
		check( f.data.size() == 120ull + 40ull * p.points &&
				   crc32( 0, f.data.data(), uInt( f.data.size() ) ) == p.assetCrc,
			   path + " wrong extent or unsigned relief" );
		f.tag( "NLF2" );
		check( f.read<Uuid>() == field.base->uuid, path + " mismatched lip resource" );
		f.take( 96 ); // Three SHA-256 digests covered by the resource CRC and checked by the authoring tool.
		check( f.read<unsigned>() == p.points, path + " incomplete relief" );
		s.first = first;
		check( p.gaugeRadiusMm >= .40f && p.gaugeRadiusMm <= .9f && p.responseLimit > 0.f &&
				   p.responseLimit <= .45f && p.strainGain > 0.f && p.strainGain <= 20.f * p.responseLimit,
			   path + " invalid strain law" );
		s.seen.resize( rest.size() );
		s.axes.resize( rest.size() );
		s.displacement.assign( rest.size(), V3{} );
		vector<unsigned> row( ids.size(), Fixed );
		for ( unsigned i = 0; i < ids.size(); ++i )
			row.at( ids[i] ) = i;
		unsigned prior = 0;
		for ( unsigned k = 0; k < p.points; ++k ) {
			auto id = f.read<unsigned>();
			const auto anchor = f.read<Point>();
			if ( ( k && id <= prior ) || id >= row.size() || row[id] == Fixed || anchor != rest[row[id]] )
				throw runtime_error( path + " stale or reordered NP01 site" );
			prior = id;
			const auto v = f.read<array<int16_t, 3>>();
			const V3 d = V3{ float( v[0] ), float( v[1] ), float( v[2] ) } * ( 1.f / 40000.f );
			if ( !( simd_length_squared( d ) > 0.f && simd_length_squared( d ) < .0001f ) ||
				 abs( anchor.y ) * 10.f >= resources::LipRelief::Nell.data.startMm )
				throw runtime_error( path + " excessive or misplaced crease" );
			s.displacement[row[id]] = d;
			auto& a = s.axes[row[id]];
			for ( auto& i : a.index ) {
				const auto other = f.read<unsigned>();
				check( other < row.size() && row[other] != Fixed && other != id,
					   path + " invalid strain supports" );
				i = row[other];
			}
			a.confidence = float( f.read<uint16_t>() ) / 65535.f;
			check( a.confidence > 0.f, path + " missing tissue direction" );
		}
		f.end();
	}
	V3 offsetCm( const Vertex& v ) {
		if ( v.p.w != 13 || v.uv.w != 4 )
			return V3{};
		auto& s = field.state;
		if ( !( v.uv.z >= float( s.first ) && v.uv.z < float( s.first + s.displacement.size() ) ) )
			throw runtime_error( "nell_labial.orra lost active row" );
		const auto i = unsigned( v.uv.z ) - s.first;
		const V3 value = s.displacement[i];
		if ( !simd_equal( value, V3{} ) && !s.seen[i] ) {
			s.seen[i] = true;
			++s.used;
		}
		return value;
	}
	void group( const Vertex& v, unsigned site, unsigned group, V3 shift ) {
		if ( v.p.w != 13.f || v.uv.w != 4.f )
			return;
		auto& s = field.state;
		unsigned t = unsigned( v.uv.z ) - s.first;
		// The independent commissure turn has no groove samples.
		if ( t < s.axes.size() && s.axes[t].confidence > 0.f )
			s.sample.push_back( { site, group, t, shift } );
	}
	void finish( const Mesh& m, size_t first, furrow::Field& out ) const {
		const auto& s = field.state;
		const auto& r = field.base->data;
		check( s.used == r.points, "nell_labial.orra unbound relief sites" );
		vector<unsigned> source( s.axes.size(), Fixed );
		for ( size_t i = first; i < m.vertices.size(); ++i ) {
			const auto& v = m.vertices[i];
			if ( v.p.w != 13.f || v.uv.w != 4.f )
				continue;
			auto& id = source.at( unsigned( v.uv.z ) - s.first );
			if ( id == Fixed )
				id = unsigned( i );
			else
				check( simd_equal( m.vertices[id].p.xyz, v.p.xyz ), "Split strain anchor" );
		}
		out = {};
		out.first = first;
		out.rows.reserve( s.sample.size() );
		// All copies of a UV split or a short seam move together.
		unordered_map<unsigned, furrow::Gauge> shared;
		vector<bool> bound( source.size() );
		for ( const auto& sample : s.sample ) {
			const auto& a = s.axes[sample.row];
			auto [item, added] = shared.try_emplace( sample.group );
			if ( added ) {
				const auto& z = a.index;
				auto& g = item->second;
				g.across0 = source[z[0]];
				g.across1 = source[z[1]];
				g.along0 = source[z[2]];
				g.along1 = source[z[3]];
				auto point = [&]( unsigned k ) -> V3 { return m.vertices.at( k ).p.xyz; };
				V3 across = point( g.across1 ) - point( g.across0 );
				V3 along = point( g.along1 ) - point( g.along0 );
				V3 n = simd_cross( across, along );
				g.inverseCm = simd_length( along ) / simd_length( n );
				g.limitCm = simd_dot( sample.shift, simd_normalize( n ) ) * a.confidence * r.responseLimit;
				g.gain = r.strainGain / r.responseLimit;
			}
			auto g = item->second;
			g.site = sample.site;
			out.rows.push_back( g );
			if ( !bound[sample.row] ) {
				bound[sample.row] = true;
				++out.roots;
			}
		}
		check( out.roots == r.points, "Missing response on posed labial sheet" );
		out.validate( m );
		fprintf( stderr, "NLF2 %u fitted sites, %zu submitted, %zu material frames\n", out.roots,
				 out.rows.size(), shared.size() );
	}
};
