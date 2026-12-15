// Construct the native panel and seam network from the actual ORR2
// materials. The upper byte separates binding, skirt, overskirt, lining,
// bow, fray, waist chain, cap and cuff. Geometry is in bind cm.
DressStudy::Cut DressStudy::piece( int part, uint16_t tag ) {
	const int mat = tag & 255;
	if ( part == 7 ) {
		switch ( tag ) {
			case 514:
				return Skirt;
			case 515:
				return Border;
			case 516:
				return Hem;
			case 771:
				return Pleat;
			case 1028:
				return Under;
			case 1283:
				return Tail;
			case 1795:
				return Bow;
			default:
				break;
		}
	} else if ( part == 3 ) {
		if ( mat == 2 )
			return Coat;
		if ( mat == 3 )
			return Facing;
		if ( mat == 4 )
			return Jabots;
		if ( mat == 6 )
			return Corset;
	} else if ( part == 1 || part == 2 ) {
		if ( tag == 2050 )
			return part == 1 ? SleeveL : SleeveR;
		if ( tag == 2051 )
			return part == 1 ? StripeL : StripeR;
		if ( tag == 2307 )
			return part == 1 ? CuffL : CuffR;
	} else if ( part == 5 || part == 6 ) {
		if ( mat == 2 )
			return part == 5 ? StockL : StockR;
		if ( mat == 4 )
			return part == 5 ? TiesL : TiesR;
	}
	return Cuts;
}
DressPin DressStudy::pin( Cut type, V3 p, uint32_t site ) const {
	const auto& f = cut[type];
	float x = p.x, y = p.y;
	float side = ( f.part == 1 || f.part == 5 ) ? -1.f : 1.f;
	if ( f.pattern == Leg )
		y -= side * 8.8f;
	if ( f.pattern == Arm ) {
		float t = std::clamp( ( p.z - 107.7f ) / 27.9f, 0.f, 1.f );
		float w = std::clamp( ( 107.7f - p.z ) / 19.032f, 0.f, 1.f );
		x -= -3.88f + 2.88f * t + 11.895f * w;
		y -= side * ( 21.915f - 6.165f * t + 4.758f * w );
	}
	float u = f.pattern == Fan ? std::clamp( ( y + 24.f ) / 51.f, 0.f, 1.f ) * ( f.columns - 1 )
							   : ( 1.f + atan2f( y, x ) * .159154943091895f ) * f.columns;
	float v = std::clamp( ( p.z - f.bottom ) / ( f.top - f.bottom ), 0.f, 1.f ) * ( f.rows - 1 );
	auto row = std::min( f.rows - 2, unsigned( v ) );
	unsigned col = unsigned( u ) % f.columns;
	unsigned right = ( col + 1 ) % f.columns;
	if ( f.pattern == Fan && col == f.columns - 1 )
		right = col;
	unsigned a = f.base + row * f.columns;
	auto pair = []( unsigned k, unsigned j ) { return k | ( j << 16 ); };
	return { site, pair( a + col, a + right ), pair( a + col + f.columns, a + right + f.columns ),
			 pair( unsigned( lroundf( ( u - floorf( u ) ) * 65535.f ) ),
				   unsigned( lroundf( ( v - row ) * 65535.f ) ) ) };
}
std::shared_ptr<const DressStudy> DressStudy::fit( Mesh& mesh, std::span<const uint16_t> tags,
												   std::span<const Delta> motion, unsigned stride ) {
	using namespace weave;
	if ( tags.size() != mesh.vertices.size() )
		throw std::invalid_argument( "Lost garment labels" );
	auto study = std::make_shared<DressStudy>();
	auto& panel = study->panel;
	auto add = [&]( Cut key, int part, Material cloth, Pattern path, unsigned w, unsigned h, float start,
					float end, float excursion, float follow, float drive ) {
		auto base = unsigned( panel.guide.size() );
		if ( base + w * h > 65535 )
			throw std::length_error( "Dress chart overflow" );
		study->cut[key] = { path, cloth, w, h, base, start, end, excursion, follow, drive, part };
		panel.guide.resize( base + w * h );
	};
	// Dry supports. Tight layers have less clearance and follow the body
	// more strongly. The light backing and streamers can travel below it.
	add( Coat, 3, Broadcloth, Rib, 16, 9, 98, 142, .29f, 84, .18f );
	add( Facing, 3, Taffeta, Rib, 16, 9, 98, 142, .38f, 76, .26f );
	add( Jabots, 3, Scallop, Rib, 16, 9, 98, 142, .53f, 61, .42f );
	add( Corset, 3, Hide, Rib, 16, 2, 102, 107, .085f, 106, .10f );
	for ( int i : { 0, 1 } ) {
		add( i ? StockR : StockL, 5 + i, Knit, Leg, 8, 10, 20, 91, .13f, 88, .13f );
		add( i ? TiesR : TiesL, 5 + i, Lawn, Leg, 8, 4, 12, 30, .092f, 112, .25f );
		add( i ? SleeveR : SleeveL, 1 + i, Broadcloth, Arm, 10, 8, 103, 142, .46f, 70, .23f );
		add( i ? StripeR : StripeL, 1 + i, SilkTape, Arm, 10, 2, 120, 124, .29f, 83, .33f );
		add( i ? CuffR : CuffL, 1 + i, Taffeta, Arm, 10, 4, 88, 104, .39f, 82, .31f );
	}
	add( Skirt, 7, Broadcloth, Ring, 24, 13, 21, 105, 1.12f, 43, .33f );
	add( Border, 7, SilkTape, Ring, 24, 13, 21, 105, .92f, 55, .27f );
	add( Pleat, 7, Taffeta, Ring, 24, 13, 21, 105, 1.55f, 39, .39f );
	add( Under, 7, Lawn, Ring, 24, 6, 21, 56, 1.20f, 44, .35f );
	add( Hem, 7, Lawn, Ring, 24, 4, 21, 42, .87f, 58, .38f );
	add( Bow, 7, Taffeta, Fan, 10, 4, 98, 114, .61f, 57, .41f );
	add( Tail, 7, SilkTape, Fan, 10, 10, 45, 104, 2.72f, 28, .61f );
	auto n = panel.guide.size();
	// Area, centroid and local normal from original triangles. A chart
	// split is a duplicate vertex, never a second piece of material.
	std::vector<float> area( tags.size(), 0 );
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
		if ( study->pleatIndex == SIZE_MAX && tags[a] == nellFacing::label && mesh.vertices[a].uv.w == 7.f )
			study->pleatIndex = i;
		if ( study->woolIndex == SIZE_MAX && tags[a] == nellFacing::wool && mesh.vertices[a].uv.w == 7.f )
			study->woolIndex = i;
		const auto p = mesh.vertices[a].p.xyz;
		float m =
			.0001f / 6.f * simd_length( simd_cross( mesh.vertices[b].p.xyz - p, mesh.vertices[c].p.xyz - p ) );
		area[a] += m;
		area[b] += m;
		area[c] += m;
	}
	std::vector<V3> witness( n, V3{} );
	const nellFold::Cut turn( mesh, tags );
	study->pins.reserve( 300000 );
	for ( unsigned i = 0; i < tags.size(); ++i ) {
		const auto& v = mesh.vertices[i];
		auto type = piece( int( v.uv.w ), tags[i] );
		if ( type == Cuts ) {
			if ( v.p.w >= 2 && v.p.w <= 4 )
				throw std::invalid_argument( "Unbound textile material in ORR2" );
			continue;
		}
		if ( ( tags[i] & 255u ) != unsigned( v.p.w ) )
			throw std::invalid_argument( "Garment label no longer matches surface" );
		++study->sites[type];
		auto pin = type == Border ? turn.pin( *study, i ) : study->pin( type, v.p.xyz, i );
		study->pins.push_back( pin );
		float x = ( pin.st & 65535u ) / 65535.f, y = ( pin.st >> 16 ) / 65535.f;
		for ( int k = 0; k < 4; ++k ) {
			float w = ( k & 1 ? x : 1 - x ) * ( k & 2 ? y : 1 - y ) * std::max( 1.e-11f, area[i] );
			auto& g = panel.guide[pin.tap( k )];
			g.normal += w * v.n.xyz;
			g.restCm += w * v.p.xyz;
			g.areaM2 += w;
			witness[pin.tap( k )] = v.n.xyz;
		}
	}
	std::vector<bool> used( n );
	for ( int i = 0; i < Cuts; ++i ) {
		if ( study->sites[i] < 24 )
			throw std::invalid_argument( "Missing ORR2 garment panel " + std::to_string( i ) );
		const auto& f = study->cut[i];
		for ( unsigned y = 0; y < f.rows; ++y )
			for ( unsigned x = 0; x < f.columns; ++x ) {
				unsigned id = f.base + y * f.columns + x;
				auto& g = panel.guide[id];
				g.part = f.part;
				g.fabric = f.material;
				g.follow = f.radians;
				g.drive = f.exposure;
				if ( g.areaM2 <= 1.e-14f ) {
					g.freeM = 0;
					g.normal = V3{ 1, 0, 0 };
					g.areaM2 = .00005f;
					continue;
				}
				used[id] = true;
				g.restCm /= g.areaM2;
				auto dir = g.normal / g.areaM2;
				if ( simd_length_squared( dir ) < .04f )
					dir = witness[id];
				g.normal = simd_length_squared( dir ) < .0001f ? V3{ 1, 0, 0 } : simd_normalize( dir );
				g.areaM2 = std::max( .00012f, g.areaM2 );
				// Preserve the pinned waist, bound neck and heel at the boot.
				float mobility = 1.f;
				if ( f.pattern == Ring )
					mobility = std::clamp( ( 96.f - g.restCm.z ) / 38.f, 0.f, 1.f );
				else if ( f.part == 3 )
					mobility = std::clamp( ( 145.f - g.restCm.z ) / 8.f, .09f, 1.f ) *
							   std::clamp( ( g.restCm.z - 99.f ) / 5.f, .12f, 1.f );
				else if ( f.pattern == Arm )
					mobility = .29f + .71f * std::clamp( ( 140.f - g.restCm.z ) / 9.f, 0.f, 1.f );
				else if ( i == Tail )
					mobility = std::clamp( ( 103.f - g.restCm.z ) / 25.f, 0.f, 1.f );
				else if ( i == Bow )
					mobility = std::clamp( std::abs( g.restCm.y ) / 8.f, 0.f, 1.f );
				g.freeM = .01f * mobility * f.excursionCm;
				g.drive *= mobility;
			}
	}
	for ( auto& f : study->cut ) {
		for ( unsigned y = 0; y < f.rows; ++y )
			for ( unsigned x = 0; x < f.columns; ++x ) {
				auto p = f.base + y * f.columns + x;
				auto join = [&]( unsigned across, unsigned up, Axis mode ) {
					if ( y + up >= f.rows || ( f.pattern == Fan && x + across >= f.columns ) )
						return;
					auto q = f.base + ( y + up ) * f.columns + ( x + across ) % f.columns;
					if ( !used[p] || !used[q] )
						return;
					if ( mode == Axis::Bend && !used[( p + f.columns )] )
						return;
					float gap = simd_distance( panel.guide[p].restCm, panel.guide[q].restCm );
					if ( gap > ( f.pattern == Ring ? 28.f : 18.f ) )
						return;
					panel.link( p, q, mode );
				};
				join( 0, 1, Axis::Warp );
				join( 1, 0, Axis::Fill );
				join( 1, 1, Axis::Bias );
				join( 0, 2, Axis::Bend );
			}
	}
	// Locate a facing, trim or ribbon on a contiguous underlying patch.
	// Use two different seams on the same hem. Keep a deliberate gap
	// between the loose lining and the outer apron at its lower edge.
	auto stitch = [&]( Cut outer, Cut inner, Join style, float distance, auto eligible ) {
		const auto& a = study->cut[outer];
		const auto& b = study->cut[inner];
		unsigned accepted = 0;
		for ( unsigned i = a.base; i < a.base + a.columns * a.rows; ++i ) {
			auto& g = panel.guide[i];
			if ( !used[i] || !eligible( g.restCm ) )
				continue;
			float best = distance * distance;
			unsigned near = UINT32_MAX;
			for ( unsigned j = b.base; j < b.base + b.columns * b.rows; ++j ) {
				if ( !used[j] )
					continue;
				float d = simd_length_squared( g.restCm - panel.guide[j].restCm );
				if ( d < best ) {
					best = d;
					near = j;
				}
			}
			if ( near == UINT32_MAX )
				continue;
			panel.link( i, near, Axis::Stitch, style, std::clamp( std::sqrt( g.areaM2 ), .007f, .092f ) );
			accepted++;
		}
		if ( !accepted )
			throw std::invalid_argument( "Unseated textile panel " + std::to_string( outer ) );
		study->stitches += accepted;
	};
	auto all = []( V3 ) { return true; };
	stitch( Facing, Coat, Fell, 9, all );
	stitch( Jabots, Facing, Lace, 9, all );
	stitch( Corset, Coat, Bind, 8, all );
	stitch( StripeL, SleeveL, Fell, 7, all );
	stitch( StripeR, SleeveR, Fell, 7, all );
	stitch( CuffL, SleeveL, Bind, 9, []( V3 p ) { return p.z > 98; } );
	stitch( CuffR, SleeveR, Bind, 9, []( V3 p ) { return p.z > 98; } );
	stitch( SleeveL, Coat, Fell, 9, []( V3 p ) { return p.z > 127 && p.y > -18; } );
	stitch( SleeveR, Coat, Fell, 9, []( V3 p ) { return p.z > 127 && p.y < 18; } );
	stitch( Border, Skirt, Bind, 12, all );
	stitch( Hem, Skirt, Baste, 12, all );
	stitch( Under, Skirt, Lace, 14, []( V3 p ) { return p.z > 43; } );
	stitch( Pleat, Skirt, Fell, 14, []( V3 p ) { return p.z > 76 || p.y > 31; } );
	stitch( Skirt, Coat, Tack, 13, []( V3 p ) { return p.z > 98; } );
	stitch( Tail, Bow, Tack, 13, []( V3 p ) { return p.z > 92; } );
	stitch( Bow, Skirt, Tack, 13, []( V3 p ) { return std::abs( p.y ) < 9; } );
	panel.finish();
	// The driven yoke and sleeve nodes sample real NY01/OF01 motion.
	// Retain the nearest fitted row to each centroid for inertial load.
	study->track.assign( n, -1 );
	std::vector<float> best( n, 1.e20f );
	std::vector<unsigned> nearest( n, UINT32_MAX );
	for ( auto& pin : study->pins ) {
		auto& vertex = mesh.vertices[pin.site];
		if ( vertex.uv.z < 0 || vertex.uv.w > 3 )
			continue;
		for ( int k = 0; k < 4; ++k ) {
			unsigned j = pin.tap( k );
			auto delta = simd_length_squared( vertex.p.xyz - panel.guide[j].restCm );
			if ( delta < best[j] ) {
				best[j] = delta;
				nearest[j] = uint32_t( vertex.uv.z );
			}
		}
	}
	for ( unsigned k = 0; k < n; ++k ) {
		auto id = nearest[k];
		if ( id == UINT32_MAX || !used[k] )
			continue;
		if ( id >= stride || motion.size() < size_t( stride ) * 192 )
			throw std::runtime_error( "Missing textile key row" );
		study->track[k] = int( study->sample.size() );
		auto& take = study->sample.emplace_back();
		for ( unsigned t = 0; t < 192; ++t ) {
			auto sampleAt = [&]( unsigned j ) {
				auto a = motion[id + stride * ( j % 192 )];
				return V3{ float( a.x ), float( a.y ), float( a.z ) } * .001f;
			};
			auto x = sampleAt( t );
			auto a = x - sampleAt( t + 191 ), b = sampleAt( t + 1 ) - x;
			auto& key = take.frame[t];
			key.displacement = x;
			for ( int c = 0; c < 3; c++ )
				key.derivative[c] =
					a[c] * b[c] > 0
						? std::copysign( std::min( .5f * std::abs( a[c] + b[c] ),
												   2.f * std::min( std::abs( a[c] ), std::abs( b[c] ) ) ),
										 a[c] )
						: 0;
		}
	}
	// Keep the measured mass, centroids, seams and inertial tracks of
	// the source panel. Rebind only the shaped reverse to the same cut.
	auto facing = nellFacing::seat( mesh, tags, study->pleatIndex, study->woolIndex );
	for ( auto site : facing ) {
		auto pin = std::lower_bound( study->pins.begin(), study->pins.end(), site,
									 []( const DressPin& p, unsigned id ) { return p.site < id; } );
		if ( pin == study->pins.end() || pin->site != site )
			throw std::invalid_argument( "Unbound silk facing" );
		*pin = study->pin( Pleat, mesh.vertices[site].p.xyz, site );
	}
	nellFacing::bindLayers( mesh, *study );
	turn.fit( *study );
	const auto cords = nellCouching::attach(
		mesh, tags,
		[&]( unsigned row ) {
			if ( row >= stride || row >= motion.size() )
				throw std::invalid_argument( "Missing fitted sleeve row" );
			const auto d = motion[row];
			return V3{ float( d.x ), float( d.y ), float( d.z ) } * .001f;
		},
		study->ties );
	for ( unsigned site : cords ) {
		auto pin = std::lower_bound( study->pins.begin(), study->pins.end(), site,
									 []( const DressPin& p, unsigned id ) { return p.site < id; } );
		if ( pin == study->pins.end() || pin->site != site )
			throw std::invalid_argument( "Unbound thread" );
		const auto& v = mesh.vertices[site];
		*pin = study->pin( piece( int( v.uv.w ), tags[site] ), v.p.xyz, site );
	}
	fprintf( stderr, "Couching %zu fitted ORR2 sites\n", cords.size() );
	fprintf( stderr, "Silk facing %zu sites rebound, %zu layer supports\n", facing.size(),
			 study->layers.contacts.size() );
	fprintf( stderr, "Dress %d cuts, %zu bound sites, %zu/%zu active guides, %zu constraints, %zu sewn spans\n",
			 int( Cuts ), study->pins.size(), size_t( std::count( used.begin(), used.end(), true ) ), n,
			 panel.edge.size(), study->stitches );
	return study;
}
