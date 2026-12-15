// Bonded warehouses beside the public stair. The opening section follows
// its tenancy through a change of tile origin, weather and viewing range.
using Wharf = environment::Wharf;
using StoreHouse = Wharf::Store;

// Fit the rectangular portion of a real backed casement to this pane.
// The shared reader computes head = spring + .75 * width for unlit glass.
// Use all four corners, including the top ones. It is a flat sash here.
void warehousePane( Front f, float width, float height, const Variation& opening, const V3& frame, int range ) {
	const auto family = 1u + opening.pick( 0x5354, 2 );
	const V3 colour = V3{ .051f, .083f, .085f } * ( .54f + .72f * opening.unit( 1 ) );
	const size_t first = mesh.vertices.size();
	f.panel( 0, 0, 2, width, height, colour, Glass );
	if ( range >= 3 )
		return;
	const auto level = range ? 2u : 0u;
	const uint32_t tag = ( 1u + family + level * 4u ) << 16;
	const float measures =
		casement::measurements( width, height - width * .75f, opening.word( 0x524f4f4d ) >> 24 );
	for ( size_t i = 0; i < 4; i++ ) {
		auto& v = mesh.vertices[first + i];
		const unsigned u = i >= 2 ? 254 : 0, t = i == 1 || i == 2 ? 254 : 0;
		v.uv.z = -float( tag | ( u << 8 ) | t );
		v.uv.w = measures;
	}
	if ( !range ) {
		// The steel T sections stand proud of the glazing. At distance the
		// corresponding integral in casement::joinery carries the crossbars.
		for ( int s : { -1, 1 } ) {
			f.rail( s * ( width * .5f + 3 ), 0, 6, 7, height + 5, 8, frame, Metal );
			f.rail( 0, s * ( height * .5f + 2 ), 6, width, 5, 8, frame, Metal );
			f.panel( width * s * ( family == 1 ? 1.f / 6.f : .265f ), 0, 6, 6.f, height, frame, Metal );
		}
		const auto sash = casement::decode( tag >> 16, measures, false );
		f.rail( 0, sash.transom - height * .5f, 7, width, 6, 7, frame, Metal );
		f.panel( 0, height * .15f, 7.1f, width, 3, frame, Metal );
		f.panel( 0, height * .341f, 7.1f, width, 3, frame, Metal );
	}
}

void wharfHatch( Front f, const StoreHouse& unit, float w, float h, const Variation& door, int range ) {
	const auto& spec = unit.base->data;
	const float half = .5f * w;
	const V3 paint = spec.joinery * ( .64f + door.unit( 7 ) * .44f );
	f.panel( 0, .5f * h, 2, w, h, soot * .27f, Wood );
	if ( range > 1 )
		return;
	const bool missing = door.pick( 13, 8 ) == 0;
	for ( int leaf : { -1, 1 } ) {
		const float u = leaf * .25f * w;
		f.panel( u, h * .5f, 4, w * .5f - 4, h - 4, paint * ( leaf == 1 ? .87f : 1.f ), Wood );
		for ( int row : { -1, 1 } ) {
			const float z = h * ( .5f + .32f * row );
			f.rail( u, z, 7, w * .5f - 6, 10, 6, spec.ironwork, Metal );
			if ( !range ) {
				for ( unsigned i = 0; i < 4; ++i ) {
					const float a = leaf * ( .07f * w + ( i * w * .115f ) );
					const bool hole = missing && leaf == 1 && i == 1 && row == -1;
					f.panel( a, z, 10.35f, hole ? 2.5f : 3.6f, hole ? 2.5f : 3.6f,
							 hole ? soot * .17f : copper * .71f, Metal );
				}
			}
		}
		if ( !range ) {
			for ( int j = 1; j < 6; ++j ) {
				const float x = w * .5f * leaf * j / 6;
				f.panel( x, h * .5f, 4.17f, 1.4f, h - 4, paint * .24f, Wood );
			}
			const float sag = door.unit( 75 ) * 3;
			beam( f.p( leaf * ( half - 9 ), h * .18f + 8, 6 ), f.p( leaf * 8, h * .82f - 8 - sag, 6 ), 6,
				  paint * 1.21f, Wood );
		}
	}
	if ( !range ) {
		f.rail( 0, h * .449f, 10, 42, 8, 6, iron, Metal );
		f.rail( -12, h * .449f, 13, 8, 15, 6, copper * .54f, Metal );
		f.rail( 10, h * .449f, 15, 7, 19, 6, zinc, Metal );
	}
}

void billings( Front f, const StoreHouse& store, float pitch, unsigned index, int range ) {
	const auto& spec = store.base->data;
	const auto rent = store.variant.site.part( 0x2000 + index );
	const float opening = std::min( 198.f, pitch - 102.f );
	const float spring = 223.f;
	const bool hatch = store.variant.door == index || rent.pick( 3, 6 ) == 0;
	const float radius = opening * .5f;
	const float rise = radius * .72f;
	if ( range >= 2 ) {
		f.panel( 0, 139, 2, opening, 273, hatch ? spec.joinery * .47f : soot, hatch ? Wood : Glass );
		return;
	}
	const V3 dress = spec.trim * ( .7f + rent.unit( 17 ) * .27f );
	// A recessed fan, separate spokes and a segmental ring. The lintel
	// starts at the pier, with its feet returned to the real wall plane.
	auto at = [&]( float u, float z, float d ) { return f.p( u, z, d ); };
	auto arc = [&]( float t, float offset, float depth ) {
		return at( ( radius + offset ) * sinf( t ), spring + ( rise + offset ) * cosf( t ), depth );
	};
	const int cuts = range ? 6 : 12;
	for ( int j = 0; j < cuts; ++j ) {
		const float a = pi * ( float( j ) / cuts - .5f ), b = pi * ( float( j + 1 ) / cuts - .5f );
		const V3 toe = arc( a, 0, 27 ), top = arc( b, 0, 27 ), heel = arc( a, 19, 27 ), next = arc( b, 19, 27 );
		const float quarry = .77f + .27f * rent.unit( 0x4500 + j );
		face( toe, heel, next, top, dress * quarry, Stone );
		face( top, arc( b, 0, .5f ), arc( a, 0, .5f ), toe, ash, Stone );
		face( heel, arc( a, 19, -1 ), arc( b, 19, -1 ), next, dress, Stone );
		const V3 eye = at( 0, spring, 3 );
		face( eye, arc( a, 0, 3 ), arc( b, 0, 3 ), eye, teal * .28f, Glass );
		if ( !range && j && j % 2 == 0 )
			beam( at( 0, spring, 6 ), arc( a, 0, 6 ), 3, iron, Metal );
	}
	for ( float sx : { -1.f, 1.f } ) {
		const float u = sx * ( radius + 10 );
		f.rail( u, spring * .5f, 13, 20, spring, 26, dress, Stone );
		f.rail( u, spring - 7, 16, 35, 14, 32, spec.trim, Stone );
		f.rail( u, 25, 16, 32, 50, 32, soot, Stone );
		if ( !range )
			f.rail( u, 54, 17, 34, 8, 34, dress, Stone );
	}
	f.rail( 0, spring, 9, opening + 2, 12, 18, spec.ironwork, Metal );
	f.rail( 0, spring + rise + 11, 18, 23, 39, 34, spec.trim, Stone );
	if ( hatch )
		wharfHatch( f, store, opening, 218, rent, range );
	else {
		f.rail( 0, 29, 6, opening, 58, 12, spec.brick * .76f, Brick );
		const float w = std::floor( opening * .25f ) * 4;
		warehousePane( Front{ *this, f.p( 0, 137, 0 ), f.normal }, w, 162, rent, spec.ironwork, range );
		f.rail( 0, 56, 14, opening + 9, 13, 29, spec.trim, Stone );
		if ( !range ) {
			for ( int i = -3; i <= 3; i++ )
				f.rail( i * opening * .119f, 135, 19, 1.94f, 151, 4.1f, iron, Metal );
			f.rail( 0, 103, 19, opening, 4, 4, spec.ironwork, Metal );
		}
	}
}

// At full distance retain the silhouette, separate apertures and the
// stacking thirds. Return the jambs at street distance and the ashlar,
// chain plates and metal at walking distance.
void wharfWall( Front facade, const StoreHouse& unit, float width, unsigned count, bool lane, bool principal,
				int range, const Wharf& wharf ) {
	const auto& spec = unit.base->data;
	const auto& lift = unit.variant;
	const auto& history = unit.mutation;
	const V3 render = spec.trim * ( 1.f - .21f * history.deposit );
	const float step = width / float( count );
	const V3 rolled = spec.ironwork * ( .72f + .52f * history.waterline );
	const float sash = std::min( spec.sashCm, 4.f * std::floor( .25f * ( step - 49.f ) ) );
	const float h = std::floor( .624f * spec.liftCm );
	auto set = [&]( float u, float v ) { return Front{ *this, facade.p( u, v, 0 ), facade.normal }; };
	if ( range < 3 ) {
		facade.rail( 0, Wharf::ground - 10, 9, width + 4, 24, 20, render, Stone );
		facade.rail( 0, lift.eaves - 22, 14, width + 14, 32, 29, render, Stone );
		if ( !range ) {
			facade.rail( 0, Wharf::ground - 26, 12, width + 10, 6, 29, spec.ironwork, Metal );
			facade.rail( 0, lift.eaves - 42, 9, width + 6, 8, 23, spec.trim * .64f, Stone );
		}
	}
	if ( range > 2 && !principal )
		return;
	for ( unsigned bay = 0; bay < count; ++bay ) {
		const float u = step * ( float( bay ) + .5f ) - width * .5f;
		if ( principal )
			billings( set( u, 0 ), unit, step, bay, range );
		else if ( range < 3 ) {
			const auto base = lift.site.part( 0x140000u + bay );
			if ( lane && bay == 0 && step >= 174 ) {
				wharfHatch( set( u, 0 ), unit, 139, 263, base, range );
				facade.rail( u, 277, 10, 171, 21, 22, render, Stone );
			} else {
				warehousePane( set( u, 162 ), sash, 194, base, rolled, range );
				facade.rail( u, 58, 12, sash + 19, 15, 25, render, Stone );
				if ( !range )
					for ( int i = -2; i <= 2; i++ )
						facade.rail( u + i * sash * .166f, 162, 13, 3.25f, 191, 7, iron, Metal );
			}
		}
		for ( unsigned floor = 0; floor < lift.floors; ++floor ) {
			const float z = Wharf::ground + floor * spec.liftCm;
			auto opening = lift.site.part( 0x5354u + floor * 16 + bay +
										   ( principal ? 0
											 : lane	   ? 1000
													   : 2000 ) );
			if ( lane ) {
				// The back of a real crossing is an internal doorway, never a
				// window or a glazed panel shining through the supporting wall.
				const float midY = facade.p( u, 0, 0 ).y;
				if ( ( wharf.closed && std::abs( midY - 1140.f ) < sash * .5f + 98 && floor == 0 ) ||
					 ( wharf.upper && std::abs( midY - 974.f ) < sash * .5f + 55 && floor == 2 ) )
					continue;
			}
			const bool raised = principal && bay == lift.door;
			const auto sashBox = set( u, z + spec.liftCm * .47f );
			const bool shutter = opening.pick( 15, 19 ) == 0;
			if ( raised ) {
				const float w = std::min( 181.f, step - 62 );
				wharfHatch( set( u, z + 18 ), unit, w, h + 43, opening, range );
				if ( range < 2 ) {
					facade.rail( u, z + 14, 21, w + 20, 17, 45, render * .80f, Stone );
					facade.rail( u, z + 54, 22, w, 5, 7, rolled, Metal );
					for ( float side : { -1.f, 1.f } )
						facade.rail( u + side * ( .5f * w - 2 ), z + 37, 18, 6, 52, 7, rolled, Metal );
				}
			} else if ( shutter ) {
				facade.panel( u, z + .47f * spec.liftCm, 2, sash, h, spec.joinery * .71f, Wood );
				if ( range < 2 )
					for ( int i = -2; i <= 2; i++ )
						facade.panel( u, z + .47f * spec.liftCm + i * h * .184f, 3, sash - 4, 7, rolled,
									  Metal );
			} else {
				warehousePane( sashBox, sash, h, opening, rolled, range );
			}
			if ( !raised && range < 2 ) {
				const float side = .5f * sash + 6;
				if ( !range )
					for ( int hand : { -1, 1 } )
						sashBox.rail( hand * side, 0, 6, 10, h + 7, 12, spec.brick * .76f, Brick );
				sashBox.rail( 0, -.5f * h - 7, 12, sash + 24, 13, 25, render, Stone );
				sashBox.rail( 0, .5f * h + 10, 6, sash + 25, 19, 13, spec.brick * 1.35f, Brick );
			}
		}
	}
	if ( range < 2 ) {
		for ( unsigned pier = 0; pier <= count; ++pier ) {
			const float u = pier * step - .5f * width, side = pier == 0 ? 15.f : pier == count ? -15.f : 0.f;
			const float top = lift.eaves - 39;
			if ( !principal && pier != 0 && pier != count )
				continue;
			const float height = top - Wharf::ground;
			facade.rail( u + side, Wharf::ground + height * .5f, 7, 29, height, 16, spec.brick * .87f, Brick );
			if ( range || pier == 0 || pier == count )
				continue;
			const float r = 6.f + lift.site.unit( 0x5100 + pier ) * 3;
			for ( unsigned j = 1; j < lift.floors; ++j ) {
				const float y = Wharf::ground + spec.liftCm * j;
				facade.rail( u, y, 18, 18, 23, 4, rolled, Metal );
				if ( history.lost != pier + j * 2 )
					facade.rail( u, y, 22, r, r, 6, copper * .71f, Metal );
			}
		}
	}
}

// Ship the real upper and lower roof, including verges beyond the party
// wall. Keys remain local to the parcel, slots 196..200 are new catchments.
void bondRoof( const StoreHouse& unit, unsigned lot, int range ) {
	const auto& p = unit.state;
	const auto& elevation = unit.variant;
	const auto& spec = unit.base->data;
	const float z = elevation.eaves;
	const float reach = .5f * p.depth() + 27.f, cy = p.centre().y;
	const V3 centre = p.centre() + V3{ 0, 0, z };
	const V3 crown = centre + V3{ 0, 0, elevation.rise };
	for ( int s : { -1, 1 } ) {
		const V3 hi = crown + V3{ s * ( p.width() * .5f + 8 ), 0, 0 };
		const V3 a = centre + V3{ -s * ( p.width() * .5f + 8 ), s * reach, 0 };
		const V3 b = centre + V3{ s * ( p.width() * .5f + 8 ), s * reach, 0 };
		const V3 run{ 0, -s * reach, elevation.rise };
		slateFace( b, a, a + run, b + run, spec.lead );
		const float x = b.x;
		// The outward gable faces join at the true ridge, including the
		// short wedge over the overhang. No open seam looking up the alley.
		const V3 v{ x, cy - s * reach, z };
		face( v, b, hi, v, spec.brick * .8f, Brick );
		if ( range < 2 ) {
			canopy( b, a - b, run );
			catchment( b, a, run, 196 + 2 * lot + unsigned( s > 0 ) );
			box( centre + V3{ 0, s * ( reach - 9 ), -7 }, { p.width() + 16, 18, 13 }, spec.ironwork, Metal );
			if ( !range ) {
				for ( int j = -1; j <= 1; j += 2 ) {
					const V3 end = centre + V3{ j * ( p.width() * .5f - 43 ), s * ( reach - 3.f ), -13 };
					// Open gutter stop ends. Do not put a fictitious outlet at
					// their foot. Runoff is issued by the full measured eave.
					box( end, { 7, 23, 21 }, spec.ironwork, Metal );
				}
			}
		}
		if ( range < 3 ) {
			beam( v + V3{ 0, 0, 6 }, hi + V3{ 0, 0, 6 }, 13, spec.trim * .84f, Stone );
			beam( b + V3{ 0, 0, 6 }, hi + V3{ 0, 0, 6 }, 13, spec.trim * .84f, Stone );
		}
	}
	if ( range < 3 )
		box( crown + V3{ 0, 0, 2 }, { p.width() + 23, 23, 12 }, spec.ironwork, Metal );
	if ( elevation.parapet ) {
		box( { centre.x, p.water + 4, z + 25 }, { p.width() + 14, 27, 64 }, spec.brick, Brick );
		box( { centre.x, p.water + 4, z + 61 }, { p.width() + 28, 43, 12 }, spec.trim, Stone );
	}
	// The ranges have separate fire walls and flue sizes. The high
	// edge and chimney blocks still exist in the outer silhouette.
	const unsigned stacks = 1 + elevation.site.pick( 24, 2 );
	for ( unsigned i = 0; i < stacks; ++i ) {
		const auto mark = elevation.site.part( 865 + i );
		const float x = i == 0 ? p.left + 116.f : p.right - 171.f;
		const float h = 98.f + mark.unit( 1 ) * 165.f;
		const V3 base{ x, cy - .36f * reach, z };
		const float rise = h + elevation.rise;
		const V3 top = base + V3{ 0, 0, rise };
		box( base + V3{ 0, 0, .5f * rise }, { 118, 61, rise }, spec.brick * .79f, Brick );
		if ( range < 3 )
			box( top, { 132, 72, 23 }, spec.trim * .63f, Stone );
		if ( range >= 2 )
			continue;
		for ( int j = -1; j <= 1; j++ ) {
			const V3 foot = top + V3{ 36.f * j, 0, 11 };
			const float stem =
				mark.pick( 32 + unsigned( j + 1 ), 7 ) == 0 ? 13.f : 45.f + mark.unit( 52 + j ) * 24;
			spindle( foot, 14, 10.5f, stem, spec.brick * 1.36f, Brick, 7 );
			if ( !range ) {
				spindle( foot + V3{ 0, 0, stem - 8 }, 13, 14, 9, spec.brick * .94f, Brick, 7 );
				spindle( foot + V3{ 0, 0, stem + .75f }, 8, 8, 1, soot * .21f, Brick, 7 );
			}
		}
	}
}

void clerkBridge( const Wharf& plan, int range ) {
	if ( !plan.closed && !plan.upper )
		return;
	const float x = plan.axis(), w = plan.clear();
	const V3 paint = plan.range[1].base->data.joinery;
	const V3 member = plan.range[0].base->data.ironwork;
	auto spanMember = [&]( V3 c, V3 size, V3 colour, int mat ) {
		if ( range < 2 )
			contactBox( c, size, colour, mat );
		else
			box( c, size, colour, mat );
	};
	if ( plan.closed ) {
		constexpr float h = Wharf::gallery, top = h + Wharf::galleryHeight;
		constexpr float north = Wharf::galleryFront, south = Wharf::galleryBack;
		constexpr float y = ( north + south ) * .5f;
		spanMember( V3{ x, y, ( h + top ) * .5f }, V3{ w, north - south, top - h }, paint * .76f, Wood );
		const V3 a{ plan.west() + 8, north + 15, top }, b{ plan.east() - 8, north + 15, top };
		const V3 run{ 0, south - north - 30, 17 };
		slateFace( b, a, a + run, b + run, slate );
		const V3 inset{ 0, 0, -4 };
		face( a + inset, b + inset, b + run + inset, a + run + inset, soot, Wood );
		face( a, b, b + inset, a + inset, member, Metal );
		face( b + run, a + run, a + run + inset, b + run + inset, member, Metal );
		if ( range < 2 ) {
			canopy( b, a - b, run );
			catchment( b, a, run, 200 );
			box( { x, y, h - 5 }, { w, north - south + 8, 16 }, member, Metal );
			for ( int j = -2; j <= 2; j++ )
				box( { x + w * ( .194f * j ), y, h - 12 }, { 14, north - south + 14, 19 }, oak, Wood );
		}
		for ( int s : { -1, 1 } ) {
			Front f{ *this, { x, s > 0 ? north : south, h }, { 0, float( s ), 0 } };
			const float pitch = ( w - 40 ) * .25f;
			f.rail( 0, 18, 4, w, 30, 13, member, Metal );
			if ( range < 2 )
				f.rail( 0, 229, 6, w, 16, 13, copper * .48f, Metal );
			for ( int j = 0; j < 4; ++j ) {
				const auto mark = plan.range[s > 0 ? 0 : 1].variant.site.part( 0x8000 + j );
				const float u = ( j - 1.5f ) * pitch;
				const float width = std::floor( ( pitch - 14 ) * .25f ) * 4.f;
				warehousePane( Front{ *this, f.p( u, 154, 0 ), f.normal }, width, 124, mark, member, range );
				if ( !range )
					f.rail( u, 58, 4, width + 5, 39, 6, paint * 1.37f, Wood );
			}
			if ( range < 2 ) {
				for ( int j = -2; j <= 2; ++j )
					f.rail( pitch * j, 131, 9, 12, 231, 19, member, Metal );
				for ( float end : { -1.f, 1.f } ) {
					V3 foot = f.p( end * ( w * .5f - 3.f ), -76, 4 );
					beam( foot, f.p( end * ( w * .5f - 104 ), -14, 4 ), 11, member, Metal );
					if ( !range )
						beam( foot, f.p( end * ( w * .5f - 42 ), -9, 4 ), 7, member, Metal );
				}
			}
		}
	}
	if ( plan.upper ) {
		constexpr float z = Wharf::gantry;
		constexpr float a = Wharf::gantryBack, b = Wharf::gantryFront;
		const V3 centre{ x, .5f * ( a + b ), z };
		spanMember( centre, V3{ w, b - a, 24 }, member, Metal );
		if ( range < 2 )
			weatherCap( centre, { w, b - a, 24 } );
		for ( float edge : { a, b } ) {
			const V3 axis{ x, edge, z };
			box( axis + V3{ 0, 0, 114 }, { w, 7, 7 }, member, Metal );
			for ( int j = 0; j <= 5; j++ ) {
				const V3 post = axis + V3{ w * ( .2f * j - .5f ), 0, 10 };
				if ( j > 0 && j < 5 )
					box( post + V3{ 0, 0, 52 }, { 7, 7, 105 }, member, Metal );
				if ( range < 2 && j != 5 )
					beam( post + V3{ 0, 0, ( j % 2 ) * 101.f },
						  post + V3{ w * .2f, 0, ( ( j + 1 ) % 2 ) * 101.f }, 4, member, Metal );
			}
		}
	}
}

// The southern pair share a service right of way. Neither footprint
// reaches into the sewer stair, the lifting shoe or the bank rail.
void countingHouses( const City::Reach& water, int range ) {
	const auto plan = Wharf::at( origin, water );
	for ( unsigned side = 0; side < 2; ++side ) {
		const auto& office = plan.range[side];
		const auto& property = office.state;
		const auto& lift = office.variant;
		const auto& spec = office.base->data;
		const float h = lift.eaves, w = property.width(), d = property.depth();
		const V3 centre = property.centre();
		const V3 wallTone = spec.brick * ( 1.04f - .22f * office.mutation.deposit );
		const V3 half{ 0, 0, h * .5f };
		box( centre + half, { w, d, h }, wallTone, Brick, range < 2 );
		const V3 quayCentre{ centre.x, property.water, 0 };
		const V3 roadCentre{ centre.x, property.street, 0 };
		const V3 north{ 0, 1, 0 };
		wharfWall( Front{ *this, quayCentre, north }, office, w, lift.bays, false, true, range, plan );
		if ( range < 3 ) {
			wharfWall( Front{ *this, roadCentre, -north }, office, w, lift.bays, false, false, range, plan );
			const unsigned bays = std::max( 1u, unsigned( d / 214 ) );
			for ( float s : { -1.f, 1.f } ) {
				const bool lane = side == 0 ? s > 0 : s < 0;
				const V3 normal{ s, 0, 0 };
				wharfWall( Front{ *this, centre + normal * ( w * .5f ), normal }, office, d, bays, lane, false,
						   range, plan );
			}
		}
		if ( range < 2 ) {
			// Tall jambs project from the two entrances. Keep the public
			// passage between them, including at the street end.
			for ( float end : { -1.f, 1.f } ) {
				const float x = centre.x + end * ( w * .5f - 29 );
				const V3 post{ x, property.water + 13, 177 };
				box( post, { 57, 28, 354 }, spec.trim * .71f, Stone, true );
				box( post + V3{ 0, 3, 166 }, { 74, 38, 26 }, spec.trim, Stone );
				box( post - V3{ 0, -2, 146 }, { 65, 34, 62 }, ash, Stone );
				if ( !range ) {
					for ( unsigned joint = 1; joint < 7; joint++ )
						box( { x, property.water + 27, 55.f + joint * 39.f }, { 58, 1.8f, 1.67f }, soot,
							 Stone );
				}
			}
			// Cast downpipes at the outside corners. Offset the gutter below
			// the coping. They end on the paving, they are not active sources.
			const float u = side ? w * .5f - 62 : 62 - w * .5f;
			const V3 start{ quayCentre.x + u, property.water + 16, 23 };
			spindle( start, 6.3f, 6.3f, h - 36, spec.ironwork, Metal, range ? 5 : 8 );
			if ( !range ) {
				for ( float z = 67; z < h - 70; z += 227 )
					spindle( start + V3{ 0, 0, z }, 9, 9, 13, spec.ironwork * 1.6f, Metal, 8 );
				beam( start, start + V3{ 0, 21, -15 }, 11, spec.ironwork, Metal );
			}
			const auto& book = resources::BondStore::all;
			const char* trade = office.base == &book[0]	  ? "TEA"
								: office.base == &book[1] ? "SALT"
								: office.base == &book[2] ? "OIL"
														  : "SILK";
			const float x = ( float( lift.door ) + .5f ) * w / lift.bays - .5f * w;
			const Front plate{ *this, quayCentre + V3{ x, 12, 342 }, north };
			plate.rail( 0, 0, 0, 244, 45, 9, spec.joinery * .56f, Wood );
			plate.rail( 0, 23, 2, 259, 4, 19, spec.ironwork, Metal );
			plate.lettering( trade, 29, 5, spec.trim * 1.89f );
		}
		bondRoof( office, side, range );
	}
	clerkBridge( plan, range );
}
