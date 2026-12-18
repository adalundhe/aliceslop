environment::Address address( V3 anchor, unsigned slot = 0 ) const {
	return environment::Address::local( origin, anchor, slot );
}
Variation placement( Uuid family, V3 anchor, unsigned slot = 0 ) const {
	return Variation::at( family, StaticTile::source.data.seed, address( anchor, slot ).owner,
						  address( anchor, slot ).key );
}
void fitting( const foundry::Design& fine, const foundry::Design& coarse, V3 anchor, float yaw = 0,
			  float scale = 1, bool metric = false, Mesh* atPivot = nullptr ) {
	using namespace environment;
	const Variation v = placement( fine.uuid, anchor );
	using Placed = Instance<resources::Fittings::Data, environment::Transform, Stock, Upkeep>;
	const Placed placed{ &fine, { anchor, yaw, scale }, Stock::choose( v ), Upkeep::existing( v ) };
	const auto& item = foundry::library().lookup( detail == 0 ? *placed.base : coarse );
	const bool mantle = fine.uuid == designs::LampNear.uuid;
	const V3 spectrum = fixture::optics( resources::Fixture::WindsorMantle ).xyz;
	auto& target = atPivot ? *atPivot : mesh;
	const auto first = uint32_t( target.vertices.size() );
	const auto& stock = placed.variant;
	const auto& history = placed.mutation;
	const bool reflect =
		stock.mirrored && ( fine.uuid == designs::MasonbayNear.uuid || mantle ||
							fine.uuid == designs::BouquetNear.uuid || fine.uuid == designs::BrazierNear.uuid );
	const float cs = cosf( placed.state.yaw ), sn = sinf( placed.state.yaw );
	auto turn = [&]( V3 p ) {
		if ( reflect )
			p.x = -p.x;
		return V3{ cs * p.x - sn * p.y, sn * p.x + cs * p.y, p.z };
	};
	const V2 phase{ v.unit( 0x54554c31 ), v.unit( 0x54554c32 ) };
	const auto& cut = foundry::library().part( detail == 0 ? *placed.base : coarse, history.lost );
	for ( const auto& src : item.vertices ) {
		if ( history.lost && unsigned( src.uv.z ) == history.lost )
			continue;
		const V3 p = origin + placed.state.anchor + placed.state.scale * turn( src.p.xyz );
		const V3 n = turn( src.n.xyz );
		auto out = vertex( p, n, src.c.xyz, int( src.p.w ), src.c.w );
		out.n.w = src.n.w;
		if ( src.p.w != float( District ) && src.p.w != float( Glass ) )
			out.uv.xy = phase + placed.state.scale * src.uv.xy;
		if ( mantle && out.p.w == float( Glass ) && out.c.w >= 2 )
			out.c.xyz = fixture::response( spectrum, out.c.xyz );
		if ( out.c.w == 0 ) {
			// Standing moisture settles at the foot. File-work on the
			// weather side and raised arrises catches narrow highlights.
			const float heel = std::clamp( ( history.waterline * 22.f + 6.f - src.p.z ) / 24.f, 0.f, 1.f );
			const float film = history.deposit * ( .42f + .31f * heel + .27f * std::max( 0.f, n.z ) );
			const float hue = ( stock.warmth - .5f ) * ( src.p.w == float( Glass ) ? .13f : .24f );
			const float clean = stock.burnish * ( 1 - film );
			out.c.xyz = simd_min( V3{ 1, 1, 1 }, out.c.xyz * V3{ 1 + hue, 1.f, 1 - hue } *
													 ( 1 - .25f * film + .16f * clean ) );
			out.n.w = std::clamp( out.n.w + .15f * film - .11f * clean, .13f, .95f );
			if ( fine.uuid == designs::BouquetNear.uuid )
				out.n.w = src.n.w;
			else if ( src.p.w == float( Metal ) )
				out.uv.w = -4.f - film;
		}
		if ( atPivot )
			out.p.xyz = placed.state.scale * turn( src.p.xyz );
		else if ( metric )
			out.p.xyz = placed.state.anchor + placed.state.scale * turn( src.p.xyz );
		target.vertices.push_back( out );
	}
	if ( metric && !atPivot )
		surveyed.claim( first, mesh.vertices.size() );
	auto index = [&]( uint32_t i ) { return first + i - ( i >= cut.end ? cut.count : 0 ); };
	for ( size_t j = 0; j < item.indices.size(); j += 3 ) {
		const auto a = item.indices[j];
		if ( a < cut.end && a >= cut.end - cut.count )
			continue;
		target.indices.push_back( index( a ) );
		target.indices.push_back( index( item.indices[j + 1 + reflect] ) );
		target.indices.push_back( index( item.indices[j + 2 - reflect] ) );
	}
}
