// Include inside namespace orra in Nell.cpp after the Nell definition.
combat::ReceivingPose combat::ReceivingPose::capture( const M4* bones, const HandPose& hands,
													  const FacePose& face, const LidFrame& eyes,
													  unsigned sample, float yoke, const CollarPose& collar ) {
	if ( !bones || !std::isfinite( yoke ) )
		throw std::invalid_argument( "Incomplete receiving pose" );
	ReceivingPose result{};
	result.forearm[0] = bones[anatomy::ForearmL];
	result.forearm[1] = bones[anatomy::ForearmR];
	result.carried = bones[anatomy::HandR];
	result.hands = hands;
	result.head = bones[anatomy::Head];
	result.thorax = bones[anatomy::Thorax];
	result.neck = bones[anatomy::Neck];
	result.root = collar.root;
	result.bend = collar.bend;
	result.key = listeningKey( sample );
	const auto frame = Nell::Cervical( result.key, yoke );
	result.influence = frame.weights.x;
	std::copy_n( frame.spin, 7, result.spin );
	std::copy_n( frame.dual, 7, result.dual );
	result.face = face;
	result.lids = lidSupport( eyes );
	return result;
}

std::shared_ptr<const combat::ReceivingSkin>
combat::ReceivingSkin::fit( const std::shared_ptr<const Nell>& owner ) {
	if ( !owner )
		throw std::invalid_argument( "Missing receiver asset" );
	return fit( *owner, { owner, owner->samples.data() }, { owner, owner->fields.data() } );
}

std::shared_ptr<const combat::ReceivingSkin>
combat::ReceivingSkin::fit( const Nell& nell, std::shared_ptr<const Delta> take,
							std::shared_ptr<const FaceDelta> fields ) {
	const auto& mesh = nell.mesh;
	const auto& h = nell.hands;
	const auto& vertices = mesh.vertices;
	if ( !nell.dress || !h.first || h.first >= vertices.size() || vertices.size() > UINT32_MAX ||
		 mesh.indices.empty() || mesh.indices.size() > UINT32_MAX || mesh.indices.size() % 3 ||
		 h.bind.size() != vertices.size() - h.first || h.skin.empty() || h.skin.size() > h.bind.size() ||
		 h.fields.empty() || h.fields.size() > UINT32_MAX )
		throw std::invalid_argument( "Incomplete fitted receiver" );
	if ( !take || !take.use_count() || !fields || !fields.use_count() || !nell.stride ||
		 nell.samples.size() != 192ull * nell.stride || nell.fields.empty() || nell.neck.empty() ||
		 nell.faceMap.size() != vertices.size() )
		throw std::invalid_argument( "Receiver requires a prepared portrait" );
	if ( ( take.get() != nell.samples.data() &&
		   std::memcmp( take.get(), nell.samples.data(), nell.samples.size() * sizeof( Delta ) ) ) ||
		 ( fields.get() != nell.fields.data() &&
		   std::memcmp( fields.get(), nell.fields.data(), nell.fields.size() * sizeof( FaceDelta ) ) ) )
		throw std::invalid_argument( "Mismatched portrait backing" );
	for ( const auto& d : nell.fields )
		if ( d.layer < 0 || d.layer >= FaceChannels )
			throw std::invalid_argument( "Invalid facial corrective channel" );

	// A rigid forearm mount and a fingertip can share leather but
	// must follow different transforms and receive separate contacts.
	const auto rigid = []( const Vertex& v ) {
		if ( v.uv.w == 8.f )
			return anatomy::Carried;
		if ( mountChart( v.uv ) )
			return v.uv.w == 1.f ? anatomy::CuffL : anatomy::CuffR;
		return anatomy::Count;
	};
	auto skin = std::make_shared<ReceivingSkin>();
	skin->samples = std::move( take );
	skin->controls = std::move( fields );
	skin->stride = nell.stride;
	// Only mixed triangles cross from the head into the cervical chart.
	// Keep their three real points without turning the entire neck and
	// hidden collar flange into head geometry.
	std::vector<bool> border( h.first );
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto* face = mesh.indices.data() + i;
		for ( int j = 0; j < 3; ++j )
			if ( face[j] >= vertices.size() )
				throw std::invalid_argument( "Invalid receiver mesh index" );
		if ( vertices[face[0]].uv.w < 0.f && vertices[face[1]].uv.w < 0.f && vertices[face[2]].uv.w < 0.f )
			continue;
		for ( int j = 0; j < 3; ++j )
			if ( vertices[face[j]].uv.w < 0.f )
				border.at( face[j] ) = true;
	}
	auto facial = [&]( uint32_t i ) {
		const auto& v = vertices[i];
		if ( v.uv.w < 0.f )
			return bool( border[i] );
		if ( v.uv.w != 4.f )
			return false;
		const float m = v.p.w;
		return m == 11.f || m == 12.f || m == 13.f || m == 5.f || m == 15.f || ( m == 14.f && v.c.w == -1.f );
	};
	uint32_t n = 0;
	for ( uint32_t i = 0; i < h.first; ++i )
		n += facial( i );
	skin->firstGlove =
		n + uint32_t( std::count_if( vertices.begin(), vertices.begin() + h.first,
									 [&]( const Vertex& v ) { return rigid( v ) != anatomy::Count; } ) );
	skin->points.reserve( skin->firstGlove + h.bind.size() );
	skin->portrait.reserve( n );
	std::vector<uint32_t> dense( vertices.size(), UINT32_MAX );
	bool seenMaterial[16]{}, rims[2][2]{};
	for ( uint32_t i = 0; i < h.first; ++i ) {
		if ( !facial( i ) )
			continue;
		const auto& v = vertices[i];
		const auto range = nell.faceMap[i];
		if ( !std::isfinite( simd_length_squared( v.p.xyz ) ) || !std::isfinite( v.uv.z ) ||
			 !( v.uv.z < float( nell.stride ) && v.uv.z == std::trunc( v.uv.z ) ) ||
			 ( v.uv.z < 0 && v.uv.z != -1.f && v.p.w != 5.f ) ||
			 faceStart( range ) + faceCount( range ) > nell.fields.size() )
			throw std::invalid_argument( "Invalid portrait track" );
		uint16_t neck = UINT16_MAX;
		if ( v.uv.w < 0.f ) {
			const float k = -1.f - v.uv.w;
			if ( v.p.w != 11.f || !( k >= 0.f && k == std::trunc( k ) && k < float( nell.neck.size() ) ) ||
				 skin->seam.size() >= UINT16_MAX )
				throw std::invalid_argument( "Invalid cervical site" );
			neck = uint16_t( skin->seam.size() );
			skin->seam.push_back( nell.neck[uint32_t( k )] );
		}
		const auto mat = uint8_t( v.p.w );
		seenMaterial[mat] = true;
		if ( mat == 14 || mat == 15 )
			rims[mat - 14][v.p.y < 0.f] = true;
		dense[i] = uint32_t( skin->points.size() );
		skin->points.push_back( { v.p.x, v.p.y, v.p.z, i, anatomy::Head, mat } );
		skin->portrait.push_back( { v.uv.z < 0.f ? UINT32_MAX : uint32_t( v.uv.z ), range, neck, mat } );
	}
	// Use the same material samples as the posed mesh. Neighbours are
	// evaluated on the pre-relief sheet exactly once, even within a split.
	nell.labial.validate( mesh );
	auto remap = [&]( unsigned k ) {
		auto site = dense.at( k );
		if ( site >= n || skin->portrait[site].material != 13 )
			throw std::invalid_argument( "Invalid lip recipient" );
		return site;
	};
	skin->lipFirst = remap( nell.labial.rows.front().site );
	skin->lipIndex.resize( remap( nell.labial.rows.back().site ) - skin->lipFirst + 1, UINT32_MAX );
	skin->furrows.reserve( nell.labial.rows.size() );
	for ( auto g : nell.labial.rows ) {
		g.site = remap( g.site );
		g.across0 = remap( g.across0 );
		g.across1 = remap( g.across1 );
		g.along0 = remap( g.along0 );
		g.along1 = remap( g.along1 );
		skin->lipIndex.at( g.site - skin->lipFirst ) = unsigned( skin->furrows.size() );
		skin->furrows.push_back( g );
	}
	if ( !seenMaterial[11] || !seenMaterial[12] || !seenMaterial[13] || !seenMaterial[5] || !rims[0][0] ||
		 !rims[0][1] || !rims[1][0] || !rims[1][1] || skin->seam.empty() )
		throw std::invalid_argument( "Missing head surface or lid margin" );
	for ( uint32_t i = 0; i < vertices.size(); ++i ) {
		const auto& v = vertices[i];
		auto site = rigid( v );
		if ( i >= h.first ) {
			const uint32_t k = i - h.first;
			if ( ( v.uv.w != 1.f && v.uv.w != 2.f ) || v.uv.z != -2.f - float( k ) )
				throw std::invalid_argument( "Invalid glove address" );
			site = v.uv.w == 1.f ? anatomy::HandL : anatomy::HandR;
			const auto& b = h.bind[k];
			if ( b.a >= 21 || b.b >= 21 || b.count > 8 || size_t( b.first ) + b.count > h.fields.size() )
				throw std::invalid_argument( "Invalid glove influence" );
		} else if ( site == anatomy::Count )
			continue;
		if ( !std::isfinite( simd_length_squared( v.p.xyz ) ) || !( v.uv.z < 0.f ) )
			throw std::invalid_argument( "Invalid or animated receiving bind" );
		dense[i] = uint32_t( skin->points.size() );
		if ( !( v.p.w >= 0.f && v.p.w < 256.f && v.p.w == std::trunc( v.p.w ) ) )
			throw std::invalid_argument( "Invalid receiving material" );
		skin->points.push_back( { v.p.x, v.p.y, v.p.z, i, site, uint8_t( v.p.w ) } );
	}
	// The sewn cuff has its own material tag. A future pinned mount or
	// carried piece would require a cloth history in ReceivingPose.
	for ( const auto& pin : nell.dress->pins )
		if ( pin.site >= dense.size() || dense[pin.site] != UINT32_MAX )
			throw std::invalid_argument( "Unexpected cloth binding on a receiving surface" );

	for ( const auto& d : h.fields )
		if ( d.channel < 0 || d.channel >= 26 )
			throw std::invalid_argument( "Invalid glove corrective channel" );
	skin->bindings = h.bind;
	skin->fields = h.fields;
	skin->gather.assign( h.skin.size(), UINT32_MAX );
	for ( uint32_t k = 0; k < h.skin.size(); ++k ) {
		auto line = h.skin[k];
		if ( line.inverseLower == 0.f && line.inverseUpper == 0.f )
			continue;
		const auto& v = vertices[h.first + k];
		const auto neighbour = [&]( uint32_t i ) {
			return i >= h.first && i - h.first < h.skin.size() && i != h.first + k &&
				   vertices[i].uv.w == v.uv.w;
		};
		if ( !( line.inverseLower > 0.f && line.inverseUpper > 0.f ) ||
			 !std::isfinite( line.inverseLower + line.inverseUpper ) || !neighbour( line.lower ) ||
			 !neighbour( line.upper ) || line.lower == line.upper )
			throw std::invalid_argument( "Broken glove neighbourhood" );
		bool active = false;
		for ( int j = 0; j < 6; ++j ) {
			if ( !std::isfinite( line.amplitude[j] ) || !std::isfinite( line.distance[j] ) )
				throw std::invalid_argument( "Invalid glove fold" );
			active |= line.amplitude[j] > 0.f;
		}
		if ( !active )
			continue;
		const float n2 = simd_length_squared( v.n.xyz );
		if ( !( n2 > 1.e-12f && std::isfinite( n2 ) ) )
			throw std::invalid_argument( "Missing glove fold normal" );
		line.lower -= h.first;
		line.upper -= h.first;
		skin->gather[k] = uint32_t( skin->folds.size() );
		skin->folds.push_back( { line, v.n.xyz } );
	}
	skin->folds.shrink_to_fit();

	size_t corners = 0;
	for ( auto i : mesh.indices )
		corners += dense[i] != UINT32_MAX;
	skin->faces.reserve( corners / 3 );
	std::vector<uint8_t> used( skin->size() );
	bool seen[anatomy::Count]{};
	for ( uint32_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto a = dense[mesh.indices[i]], b = dense[mesh.indices[i + 1]], c = dense[mesh.indices[i + 2]];
		if ( a == UINT32_MAX && b == UINT32_MAX && c == UINT32_MAX )
			continue;
		if ( vertices[mesh.indices[i]].uv.w < 0.f && vertices[mesh.indices[i + 1]].uv.w < 0.f &&
			 vertices[mesh.indices[i + 2]].uv.w < 0.f )
			continue;
		if ( a == UINT32_MAX || b == UINT32_MAX || c == UINT32_MAX || skin->site( a ) != skin->site( b ) ||
			 skin->site( a ) != skin->site( c ) )
			throw std::invalid_argument( "Triangle crosses receiving surfaces" );
		used[a] = used[b] = used[c] = 1;
		seen[skin->site( a )] = true;
		skin->faces.push_back( { { a, b, c }, i, skin->site( a ) } );
	}
	if ( !seen[anatomy::CuffL] || !seen[anatomy::CuffR] || !seen[anatomy::HandL] || !seen[anatomy::HandR] ||
		 !seen[anatomy::Carried] || std::find( used.begin(), used.end(), 0 ) != used.end() )
		throw std::invalid_argument( "Missing or unreferenced receiving geometry" );
	skin->index.fit( skin->faces, *skin );
	skin->activeSpan = impact::DirectedSpan::fit( *skin );
	skin->fitHeadBounds();
	skin->fitAccessories();
	return skin;
}

void combat::ReceivingSkin::fitHeadBounds() {
	// Stream only the prefix used by this portrait. Every quietDelta
	// segment is monotone per axis. Its two slopes divided by its
	// secant lie in [0,2]. The derivative is affine in the two ratios
	// and nonnegative at all four corners. Equal endpoints stay fixed.
	struct Extent {
		Delta lo{}, hi{};
	};
	size_t rows = 0;
	for ( const auto& t : portrait )
		if ( t.row != UINT32_MAX )
			rows = std::max( rows, size_t( t.row ) + 1 );
	std::vector<Extent> motion( rows );
	for ( unsigned key = 0; key < 192; ++key ) {
		const auto* data = samples.get() + size_t( key ) * stride;
		for ( size_t j = 0; j < rows; ++j ) {
			const auto d = data[j];
			auto& [lo, hi] = motion[j];
			lo = { std::min( lo.x, d.x ), std::min( lo.y, d.y ), std::min( lo.z, d.z ) };
			hi = { std::max( hi.x, d.x ), std::max( hi.y, d.y ), std::max( hi.z, d.z ) };
		}
	}

	const auto& tops = index.regions[anatomy::Head].tops;
	if ( tops.empty() )
		throw std::logic_error( "Missing head partition" );
	headGroups.reserve( tops.size() );
	for ( auto top : tops ) {
		const auto& group = index.clusters.at( index.nodes.at( top ).group );
		if ( group.site != anatomy::Head || group.top != top || group.ordinal != headGroups.size() ||
			 !group.count )
			throw std::logic_error( "Invalid head partition" );
		auto& g = headGroups.emplace_back();
		constexpr float inf = std::numeric_limits<float>::infinity();
		g.low = { inf, inf, inf };
		g.high = -g.low;
		g.firstExact = uint32_t( headExact.size() );
		g.firstGain = uint32_t( headGains.size() );
		struct Channel {
			uint32_t last = UINT32_MAX;
			V3 sum{}, peak{};
		};
		Channel gain[FaceChannels]{};
		auto include = [&]( uint32_t id ) {
			const auto& t = portrait.at( id );
			if ( t.cervical != UINT16_MAX ) {
				headExact.push_back( id );
				return;
			}
			auto p = bind( id );
			auto fixed = []( Delta d ) { return .0005f * V3{ float( d.x ), float( d.y ), float( d.z ) }; };
			const Extent take = t.row == UINT32_MAX ? Extent{} : motion[t.row];
			const V3 lo = fixed( take.lo ), hi = fixed( take.hi );
			// Include zero for all eyelid masks. Quiet interpolation uses
			// integer differences and a bounded cubic. Eight times the
			// largest ordinate covers the sum of absolute polynomial terms.
			const V3 slack = rounding( 32 ) * ( 1.f + simd_abs( p ) + 8.f * simd_max( -lo, hi ) );
			// The signed response is bounded along a transported normal.
			float relief = 0.f;
			if ( t.material == 13 && id - lipFirst < lipIndex.size() ) {
				auto k = lipIndex[id - lipFirst];
				if ( k != UINT32_MAX )
					relief = std::abs( furrows[k].limitCm );
			}
			const V3 a = p + lo - slack - relief, b = p + hi + slack + relief;
			g.low = simd_min( g.low, a );
			g.high = simd_max( g.high, b );
			if ( t.material == 12 ) {
				for ( float sign : { -1.f, 1.f } ) {
					if ( sign > 0 ? a.y >= 0 : b.y < 0 )
						continue;
					const V3 centre{ 6.15764f, -sign * 3.04519f, 154.921f + sign * .015f };
					const V3 radius = simd_max( simd_abs( a - centre ), simd_abs( b - centre ) );
					g.globeRadius = std::max( g.globeRadius, simd_length( radius ) );
				}
				return;
			}
			if ( t.material == 5 )
				g.insert = true;
			if ( t.material == 11 && p.x >= 6.7f && p.z >= 154.36f && p.z <= 156.74f && p.y >= -4.52f &&
				 p.y <= 4.52f )
				g.lid = true;
			for ( unsigned j = faceStart( t.range ), end = j + faceCount( t.range ); j < end; ++j ) {
				const auto& d = controls.get()[j];
				auto& slot = gain[d.layer];
				if ( slot.last != id ) {
					slot.last = id;
					slot.sum = {};
				}
				// Sum repeated controls on one vertex before taking the
				// component-wise maximum over this subtree.
				slot.sum += simd_abs( V3{ float( d.x ), float( d.y ), float( d.z ) } );
				slot.peak = simd_max( slot.peak, slot.sum );
			}
		};
		for ( uint32_t j = group.first; j < group.first + group.count; ++j )
			include( index.keys.at( j ) );
		for ( uint32_t k = 0; k < FaceChannels; ++k ) {
			const auto s = gain[k].peak;
			if ( simd_reduce_max( s ) > 0.f )
				headGains.push_back( { s.x, s.y, s.z, k } );
		}
		g.endGain = uint32_t( headGains.size() );
		g.endExact = uint32_t( headExact.size() );
	}
	headGains.shrink_to_fit();
}
