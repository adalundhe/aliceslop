// Import in the same transaction as NP01. The original controls have
// mm coordinates before the 32 mm head drop. ORR2 reflects the Y axis.
class FaceBind {
	struct Sample {
		uint32_t id;
		Point rest, delta;
	};
	static_assert( sizeof( Sample ) == 28 );
	struct Change {
		short x, y, z, key;
	};
	struct RowFlex {
		Change sculpt[15];
		unsigned n;
	};
	File file;
	vector<RowFlex> rows;
	unsigned seen = 0;
	size_t sourceLinks = 0, sourceSites = 0;
	static short pack( float cm ) {
		if ( !isfinite( cm ) || abs( cm ) > 3.2767f )
			throw runtime_error( "Nell import: NTF5 displacement out of range" );
		return short( lroundf( 10000.f * cm ) );
	}

	static float ramp( float x, float a, float b ) {
		float t = clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	}
	static float bell( float x ) {
		float c = max( 0.f, 1.f - x * x );
		return c * c;
	}

	// Reconstruct Nell's own lip, jaw, arch, cheek and nostril weights
	// at their authored locations. Add medial brow, depressor, chin and
	// neck loads. Keep the neutral armature remainder at partial sites.
	static void controls( vector<FaceDelta>& dst, Point q, int mat, unsigned id, short contactZ ) {
		if ( mat == 5 && id >= 810 )
			return; // upper arcade, caruncles and rigid inserts
		float x = q.x * 10.f, y = -q.y * 10.f, z = q.z * 10.f + 32.f, w = abs( y );
		if ( x < 0.f )
			return;
		auto put = [&]( short layer, V3 t ) {
			short a = pack( t.x ), b = pack( t.y ), c = pack( t.z );
			if ( a || b || c )
				dst.push_back( { a, b, c, layer, 0, 0, 0, 0 } );
		};
		const float sign = y > 0.f ? 1.f : -1.f;
		int side = sign > 0.f ? 1 : 0; // R then L
		float front = ramp( x, 30, 51 );
		float flank = front * ramp( w, -4, 4 );
		float lip =
			1522.4f - 1.43f * ( y * y / 484.f ) + .24f * sinf( .21f * y ) + .27f * expf( -y * y / 16.f );
		float lower = 1.f - ramp( z - lip, -3.5f, 3.5f );
		float seal = front * bell( w / 23.f ) * bell( ( z - lip ) / 9.f );
		float mandible = front * bell( w / 49.f ) * lower * ramp( z, 1460, 1490 );
		float arch = 1592.f + 4.f * ramp( w, 12, 38 ) + .21f * sign;
		float brow = flank * ramp( z, 1587, 1593 ) * bell( ( z - arch ) / 14.f );
		float peak = brow * bell( ( w - 34.f ) / 31.f ), knit = brow * bell( ( w - 16.f ) / 20.f );
		float cheek = flank * ( 1.f - ramp( z, 1569, 1574 ) ) * bell( ( w - 41.f ) / 24.f ) *
					  bell( ( z - 1558.f ) / 18.f );
		float corner = flank * bell( ( w - 21.f ) / 15.f ) * bell( ( z - lip ) / 13.f );
		float flare = flank * bell( ( w - 11.f ) / 8.f ) * bell( ( z - 1544.f ) / 9.f );
		auto fitted = []( float weight ) { return roundf( weight * 512.f ) / 512.f; };
		float sum = fitted( mandible ) + fitted( lower * seal ) + fitted( ( 1.f - lower ) * seal ) +
					fitted( peak ) + fitted( knit ) + fitted( cheek ) + fitted( corner ) + fitted( flare );
		float base = max( 1.f, sum );
		float hinge = mat == 5 ? lower : fitted( mandible ) / base;
		float dx = q.x - 1.2f, dz = q.z - 150.3f;
		put( 33, V3{ dz, 0, -dx } * ( .095f * hinge ) );
		put( 34, V3{ dx, 0, dz } * ( .0045f * hinge ) );
		if ( mat == 5 )
			return;
		// The authored medial lip stroke includes forward roll under load.
		// A separate fitted contact field limits the final travel.
		float roll = ( .018f * fitted( seal * ( 1.f - lower ) ) + .013f * fitted( seal * lower ) ) / base;
		float centre = bell( w / 12.f );
		put( 35, V3{ roll, 0,
					 .0001f * float( contactZ ) * ( .48f * centre ) +
						 PadSite::turnCm( V3{ q.x, q.y, q.z }, mat ) } );
		put( 36 + side, V3{ .018f, -.045f * sign, .385f } * ( fitted( peak ) / base ) );
		put( 38 + side, V3{ .016f, .162f * sign, -.29f } * ( fitted( knit ) / base ) );
		put( 40 + side, V3{ .096f, .038f * sign, .222f } * ( fitted( cheek ) / base ) );
		put( 42 + side, V3{ -.09f, -.225f * sign, .315f } * ( fitted( corner ) / base ) );
		put( 44 + side, V3{ .015f, -.094f * sign, .042f } * ( fitted( flare ) / base ) );
		put( 46 + side, V3{ .035f, .018f * sign, .258f } * ( fitted( knit ) / base ) );
		put( 48 + side, V3{ -.072f, -.049f * sign, -.249f } * ( fitted( corner ) / base ) );
		put( 50, V3{ .114f, 0, .144f } * ( front * bell( w / 18.f ) * bell( ( z - 1501.f ) / 15.f ) ) );
		float cord = ramp( x, 4, 26 ) * bell( ( z - 1464.f ) / 32.f ) *
					 bell( ( w - 29.f - .39f * ( z - 1464.f ) ) / 8.5f );
		put( 51 + side, V3{ .082f, -.047f * sign, -.027f } * cord );
		put( 53 + side, V3{ .055f, -.023f * sign, .096f } *
							( flank * bell( ( z - 1534.f ) / 17.f ) * bell( ( w - 14.f ) / 13.f ) ) );
		put( 55, V3{ -.055f, 0, -.123f } *
					 ( front * bell( ( w - 26.f ) / 28.f ) * bell( ( z - 1481.f ) / 29.f ) ) );
		PadSite::append( V3{ q.x, q.y, q.z }, mat, put );
	}

public:
	explicit FaceBind( const string& dir ) : file( dir + "nell_tissue.orra", false, true ) {
		file.tag( "NTF5" );
	}

	void section( int mat, const vector<Point>& base ) {
		static constexpr unsigned sizes[3][33] = {
			{ 24926, 27446, 10203, 12138, 2314,	 2464,	13104, 10856, 12131, 2245, 2420,
			  13249, 10607, 26481, 26927, 3288,	 3187,	3180,  0,	  3315,	 3166, 3192,
			  0,	 31968, 28229, 28157, 30223, 16327, 16312, 17980, 17966, 5202, 5186 },
			{ 68793, 68793, 67242, 32563, 0,	 0,		0,	   13812, 32570, 0, 0,
			  0,	 13953, 58136, 68793, 0,	 0,		0,	   0,	  0,	 0, 0,
			  0,	 68793, 68793, 68793, 68793, 36688, 36695, 40101, 40108, 0, 0 },
			{ 0,	0,	  0,	0,	  0,	0,	  0, 0, 0, 0, 0, 0, 0, 0, 0,	 3372, 1937,
			  3372, 2873, 3302, 1938, 3302, 2809, 0, 0, 0, 0, 0, 0, 0, 0, 11683, 11743 } };
		rows.clear();
		if ( mat == 5 || mat == 12 )
			return;
		unsigned chart = mat == 11 ? 0 : mat == 13 ? 1 : 2;
		check( chart == seen++ && file.read<unsigned>() == base.size() && file.read<unsigned>() == 33,
			   "NTF5 layout" );
		rows.resize( base.size() );
		for ( short layer = 0; layer < 33; ++layer ) {
			const unsigned count = file.read<unsigned>();
			check( count == sizes[chart][layer], "NTF5 incomplete layer " + to_string( layer ) );
			const auto* data = file.take( count * sizeof( Sample ) );
			unsigned prior = 0;
			for ( unsigned r = 0; r < count; ++r ) {
				Sample s;
				memcpy( &s, data + sizeof( Sample ) * r, sizeof s );
				if ( s.id >= rows.size() || ( r && s.id <= prior ) )
					throw runtime_error( "Nell import: NTF5 index" );
				prior = s.id;
				auto p = base[s.id];
				auto v = s.rest;
				if ( !( abs( p.x - .1f * v.x ) < .000025f && abs( p.y + .1f * v.y ) < .000025f &&
						abs( p.z - ( .1f * v.z - 3.2f ) ) < .00004f ) )
					throw runtime_error( "Nell import: NTF5 registration" );
				auto d = s.delta;
				Change c{ pack( .1f * d.x ), pack( -.1f * d.y ), pack( .1f * d.z ), layer };
				if ( !( c.x || c.y || c.z ) )
					throw runtime_error( "Nell import: NTF5 empty entry" );
				// These two are already at full value in the fitted take.
				if ( layer == 0 || layer == 13 )
					continue;
				auto& row = rows[s.id];
				if ( row.n >= 15 )
					throw runtime_error( "Nell import: NTF5 row overflow" );
				row.sculpt[row.n++] = c;
			}
		}
	}

	unsigned attach( vector<FaceDelta>& dst, Point p, int mat, unsigned id, bool insert, unsigned previous ) {
		if ( mat == 12 )
			return 0;
		unsigned first = unsigned( dst.size() );
		unsigned mask = 0;
		short contactZ = 0;
		if ( !rows.empty() ) {
			const auto& row = rows.at( id );
			if ( insert && row.n ) {
				sourceLinks += row.n;
				++sourceSites;
			}
			for ( unsigned j = 0; j < row.n; ++j ) {
				auto d = row.sculpt[j];
				if ( d.key == 2 )
					contactZ = d.z;
				dst.push_back( { d.x, d.y, d.z, d.key, 0, 0, 0, 0 } );
				if ( d.key == 15 || d.key == 16 || d.key == 19 || d.key == 20 ) {
					float reach = mat == 14 ? 1.f : bell( max( 0.f, abs( p.z - 154.8f ) - .65f ) / 1.2f );
					mask = unsigned( lroundf( 31.f * reach ) );
				}
			}
		}
		controls( dst, p, mat, id, contactZ );
		unsigned n = unsigned( dst.size() ) - first;
		if ( n > 31 || first >= 0x400000u )
			throw runtime_error( "Nell import: facial range overflow" );
		unsigned range = n ? ( mask << 27 ) | ( first << 5 ) | n : 0;
		if ( insert )
			return range;
		if ( n != faceCount( previous ) || mask != ( previous >> 27 ) ||
			 ( n &&
			   memcmp( dst.data() + first, dst.data() + faceStart( previous ), n * sizeof( FaceDelta ) ) ) )
			throw runtime_error( "Nell import: welded face controls disagree" );
		dst.resize( first );
		return previous;
	}
	void finish() {
		file.end();
		check( seen == 3 && sourceLinks == 1102383 && sourceSites == 136635, "NTF5 missing sculpt site" );
		fprintf( stderr,
				 "NTF5: %zu distinct sites, %zu active corrective links, neutral fields 0 and 13 baked\n",
				 sourceSites, sourceLinks );
	}
};
