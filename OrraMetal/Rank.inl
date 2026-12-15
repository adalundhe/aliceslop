// Night ferry waiting room. One hatch addresses the approach and the two
// open doors give separate access from the stand and the towpath.
// All dimensions include the post centres. The paving passes through.
void rankShelter( int range ) {
	constexpr auto& kit = resources::Cabinet::NightFerry;
	constexpr auto& stock = kit.data;
	constexpr float bay = stock.bayCm, half = bay * 3.5f, depth = stock.endCm * 1.5f;
	constexpr float eave = stock.eavesCm, rise = stock.ridgeCm - eave;
	constexpr float roofLength = half + 29.f, run = depth + 28.f, skin = 12.f;
	constexpr float plate = eave - skin + rise * ( run - depth ) / run;
	constexpr float ridge = eave + rise;
	constexpr float eastDoor = 54.f, westOpening = 57.f;
	static_assert( bay >= 100 && depth >= 119 && depth <= 129 && rise > 75 && eave > 258 );
	const V3 centre{ 2530, 4760, 0 }, X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
	const bool close = range == 0, near = range < 2, medium = range < 3;
	const auto identity = placement( kit.uuid, centre );
	const auto repair = environment::Upkeep::existing( identity );
	const V3 paint = stock.planks * ( .70f + .47f * identity.unit( 11 ) );
	const V3 frame = stock.casing * ( .81f + .53f * identity.unit( 12 ) );
	const V3 bell = stock.lozenge * ( 1 - .41f * repair.deposit );
	const V3 pane = V3{ .354f, .497f, .402f } * ( .88f + .12f * identity.unit( 13 ) );
	const V3 copperHead = copper * ( .82f + .29f * identity.unit( 15 ) );
	auto pos = [&]( float x, float y, float z ) { return centre + V3{ x, y, z }; };
	auto support = [&]( const Front& f, float u, float z, float d, float w, float h, float spanY, int m ) {
		if ( near )
			solid( f.p( u, z, d ), simd_abs( f.right() ) * w + simd_abs( f.normal ) * spanY + Z * h, 0, m );
	};
	auto stile = [&]( const Front& f, float u, float low, float high, float broad, float thick, V3 colour,
					  bool stop = true ) {
		f.rail( u, .5f * ( low + high ), 0, broad, high - low, thick, colour );
		if ( stop )
			support( f, u, .5f * ( low + high ), 0, broad, high - low, thick, Wood );
	};
	// Individual deal boards with rebated edges and a replacement
	// board occasionally introduced into the established coat.
	auto boards = [&]( const Front& f, float u, float w, float low, float high, unsigned seats ) {
		const auto key = placement( kit.uuid, f.p( u, low, 0 ) );
		const float mid = ( high + low ) * .5f;
		const float wide = w / seats;
		const float h = high - low;
		stile( f, u, low, high, w, 6, paint * .68f );
		if ( !medium )
			return;
		const unsigned graft = key.pick( 60, seats );
		const bool patched = key.pick( 61, 5 ) == 0;
		for ( unsigned i = 0; i < seats; ++i ) {
			const float x = u - w * .5f + ( i + .5f ) * wide;
			const auto plank = key.part( 0x42524400 + i );
			const bool splice = patched && i == graft;
			const V3 tint =
				splice ? paint * .43f + stock.decay * .57f : paint * ( .78f + .47f * plank.unit( 1 ) );
			const float lift = close && repair.lost == i + 1 ? 1.7f + plank.unit( 2 ) * 4.f : 0.f;
			if ( close ) {
				f.rail( x, mid + lift * .5f, 3.55f, wide - .41f, h - lift, 1.3f, tint );
				if ( splice || plank.pick( 5, 4 ) == 0 )
					f.panel( x, low + lift + 3.5f, 4.35f, wide - .69f, 5.8f, frame * .68f );
				if ( h > 24 && plank.pick( 7, 9 ) )
					f.panel( x, high - 6, 4.5f, 1.25f, 1.4f, iron, Metal );
			} else
				f.panel( x, mid, 3.35f, wide - .6f, h, tint );
		}
	};
	// Six small cold lights and a hopper. Both sides of each pane
	// look into this space, so these are genuine unbacked surfaces.
	auto sash = [&]( const Front& f, float u, float w, bool shutter ) {
		constexpr float lo = 94, hi = 214;
		const float spanZ = hi - lo;
		const V3 face = stock.sash * ( 1 - .30f * repair.deposit );
		if ( shutter ) {
			boards( f, u, w, lo, hi, 7 );
			for ( float v : { lo + 13, hi - 13 } )
				f.rail( u, v, 6.5f, w, 9, 5, frame );
			beam( f.p( u - .42f * w, lo + 19, 6 ), f.p( u + .42f * w, hi - 19, 6 ), 6, oak, Wood );
			if ( close ) {
				for ( float v : { lo + 13, hi - 13 } ) {
					f.panel( u - w * .32f, v, 9.26f, w * .36f, 5, iron, Metal );
					for ( float x : { -.45f, -.26f, -.17f } )
						f.panel( u + w * x, v, 9.56f, 1.8f, 1.8f, copperHead, Metal );
				}
			}
			return;
		}
		const auto first = mesh.indices.size();
		f.rail( u, lo + 3, 0, w, 6, 15, face );
		f.rail( u, hi - 3, 0, w, 6, 11, frame );
		f.rail( u, ( lo + hi ) * .5f, 0, w, spanZ - 12, 1.2f, pane, Glass );
		f.rail( u, 186, 0, w, 6, 10, face );
		if ( medium ) {
			f.rail( u, 141, 0, w, 3, 7, face );
			for ( float s : { -1.f, 1.f } ) {
				f.rail( u + s * w / 6.f, 141.5f, 0, 3, 83, 7.6f, face );
				if ( !near )
					continue;
				f.rail( u + s * ( w * .5f - 2.f ), 141.5f, 0, 4, 83, 9, frame );
				f.rail( u + s * w * .33f, 187, 5.4f, 8, 3, 1.5f, bell, Metal );
			}
		}
		if ( near ) {
			meshSolid( first, f.p( u, ( lo + hi ) * .5f, 0 ),
					   simd_abs( f.right() ) * w + simd_abs( f.normal ) * 6.f + Z * spanZ, 0, Glass );
		}
	};

	// The carriage side has one true open door. An enclosed cupboard
	// behind the stove closes one bay on the far side.
	const int door = 1;
	for ( float sign : { -1.f, 1.f } ) {
		const Front f{ *this, centre + Y * depth * sign, Y * sign };
		for ( int j = 0; j <= 7; ++j ) {
			const float u = ( float( j ) - 3.5f ) * bay;
			stile( f, u, 0, 214, 10, 12, frame );
			if ( medium ) {
				f.rail( u, 14, 0, 13, 28, 15, stock.stove, Metal );
				f.rail( u, 231, 0, 14, 9, 17, bell );
			}
			if ( close ) {
				for ( float h : { 17.f, 229.f } )
					f.panel( u, h, 8.75f, 2.2f, 2.2f, copperHead, Metal );
				beam( f.p( u, 215, 5.5f ), f.p( u, 241, 28.5f ), 5.8f, frame, Wood );
			}
		}
		for ( int j = -3; j <= 3; ++j ) {
			const float u = j * bay;
			if ( sign > 0 && j == door ) {
				if ( near )
					f.rail( u, 217, 6.5f, bay - 10, 6, 3, stock.sash );
				continue;
			}
			const bool cupboard = sign < 0 && j == 3;
			const bool blank = cupboard || j == 0 || j == ( sign < 0 ? 2 : 3 );
			const bool shutter =
				!blank && identity.part( sign > 0 ? 409 : 410 ).pick( 41, 14 ) == unsigned( j + 3 );
			const float h = blank ? 214.f : 94.f;
			boards( f, u, bay - 10, 0, h, 7 );
			if ( !blank )
				sash( f, u, bay - 10, shutter );
			if ( medium ) {
				f.rail( u, 8, 5, bay - 10, 15, 5, frame );
				f.rail( u, 89, 5, bay - 10, 9, 6, paint * 1.2f );
			}
			if ( near && blank ) {
				f.rail( u, 191, 5, bay - 10, 8, 5, frame );
				for ( float s : { -1.f, 1.f } ) {
					beam( f.p( u, 176, 7 ), f.p( u + s * 25, 141, 7 ), 3.4f, bell );
					beam( f.p( u, 106, 7 ), f.p( u + s * 25, 141, 7 ), 3.4f, bell );
				}
			}
		}
		stile( f, 0, 214, 243, half * 2 + 10, 11, frame );
		stile( f, 0, 243, plate, half * 2 + 10, 10, paint );
		if ( medium ) {
			f.rail( 0, plate - 12, 8, half * 2 + 21, 12, 8, frame );
			for ( int j = 0; j <= 7; ++j ) {
				const float u = ( j - 3.5f ) * bay;
				beam( f.p( u, plate - 4, 0 ), f.p( u, eave - skin - 4, run - depth + 3 ), 9, stock.passage,
					  Wood );
			}
		}
		if ( medium )
			f.rail( 0, 242, 0, half * 2 + 14, 7, 18, paint );
		if ( near ) {
			const Front signboard{ *this, f.p( 0, 227, 5.9f ), f.normal };
			signboard.lettering( "TEA", 19, 1, bell );
		}
	}
	for ( float sign : { -1.f, 1.f } ) {
		const Front f{ *this, centre + X * half * sign, X * sign };
		const bool serving = sign < 0;
		const float clear = serving ? westOpening : eastDoor;
		const float width = depth - 6 - clear - 9;
		for ( float side : { -1.f, 1.f } ) {
			const float u = side * ( clear + 9 + width * .5f );
			stile( f, side * ( clear + 4.5f ), 0, 214, 9, 14, frame );
			boards( f, u, width, 0, 214, 4 );
			if ( medium ) {
				f.rail( u, 15, 6, width, 28, 6, frame );
				f.rail( u, 103, 6, width, 11, 7, stock.sash );
				f.rail( u, 190, 6, width, 11, 7, frame );
				if ( close ) {
					for ( float x : { -1.f, 1.f } ) {
						for ( float h : { 30.f, 181.f } ) {
							f.panel( u + width * .31f * x, h, 5, 1.5f, 1.5f, stock.stove, Metal );
						}
					}
				}
			}
		}
		stile( f, 0, 214, plate, depth * 2 - 12, 10, frame );
		if ( serving ) {
			boards( f, 0, 2 * clear, 0, 99, 9 );
			f.rail( 0, 101, 3, 2 * clear + 12, 4, 46, stock.sash );
			support( f, 0, 101, 3, 2 * clear + 12, 4, 46, Wood );
			if ( medium ) {
				f.rail( 0, 103.6f, 13, 2 * clear + 12, 1.2f, 27, copperHead, Metal );
				for ( float edge : { -1.f, 1.f } ) {
					const float s = clear * .82f * edge;
					beam( f.p( s, 75, 6 ), f.p( s, 99, 24 ), 6, frame, Wood );
					if ( close ) {
						f.rail( s, 144, 2, 4, 81, 7, frame );
						f.rail( s, 160, 6, 6, 19, 4, copperHead, Metal );
					}
				}
				f.rail( 0, 192, 0, clear * 2, 41, 7, paint );
				f.rail( 0, 194, 5, clear * 2, 2, 4, bell, Metal );
				support( f, 0, 192, 0, clear * 2, 41, 7, Wood );
			}
		}
		const auto left = f.p( -depth, plate, 4 ), crown = f.p( 0, ridge - skin, 4 ),
				   right = f.p( depth, plate, 4 );
		const V3 back = 8.f * f.normal;
		face( left, crown, right, right, paint, Wood );
		face( right - back, crown - back, left - back, left - back, frame, Wood );
		f.rail( 0, 224, 6, depth * 2 + 19, 14, 12, paint );
		f.rail( 0, 262, 6, depth * 2 + 19, 13, 14, stock.sash );
		if ( medium ) {
			for ( float side : { -1.f, 1.f } ) {
				beam( f.p( 0, ridge - skin - 6, 6 ), f.p( side * ( depth + 3 ), plate - 8, 6 ), 9, frame,
					  Wood );
				beam( f.p( 0, plate - 6, 7 ), f.p( side * 55, plate + 30, 7 ), 5, bell, Wood );
			}
			const Front endSign{ *this, f.p( 0, 243, 5.3f ), f.normal };
			endSign.lettering( "TEA", 19, 1, bell );
			// A sliding louvred summer shutter in its closed position.
			f.panel( 0, plate + 31, 10, 40, 38, stock.stove );
			for ( int i = 0; i < 5; i++ ) {
				f.rail( 0, plate + 17 + i * 7, 12, 39, 4, 6, frame );
			}
			for ( float s : { -1.f, 1.f } )
				f.rail( s * 23, plate + 31, 9.5f, 6, 44, 12, stock.sash );
			f.rail( 0, plate + 9, 13, 53, 5, 21, stock.galvanized, Metal );
		}
	}
	// Cut the roof deck where the air shaft rises. Only the edges
	// leading to the street carry the rain collected on the large slopes.
	// The zinc hood sheds first onto these slopes. Its shadow on plan
	// is deliberately wider than the opening below.
	constexpr float hole = 52, throat = 37, hood = 72, hem = 55;
	constexpr float lip = ridge + 68, tent = 37, ceiling = lip - 7;
	constexpr float crown = ridge - rise * throat / run;
	static_assert( roofLength > hood && hood > hole && run > hem && hem > throat );
	const auto drop = skin * Z;
	for ( float sign : { -1.f, 1.f } ) {
		const V3 up{ 0, -sign * run, rise };
		const V3 a = pos( sign * roofLength, sign * run, eave ),
				 b = pos( -sign * roofLength, sign * run, eave );
		const V3 c = b + up, d = a + up;
		auto deck = [&]( float u, float v, float length ) {
			const auto low = pos( sign * u, sign * run, eave ), high = pos( sign * v, sign * run, eave );
			const auto slope = up * ( length / run );
			slateFace( low, high, high + slope, low + slope, stock.shingle );
			face( low - drop, low + slope - drop, high + slope - drop, high - drop, stock.passage, Wood );
			if ( near )
				canopy( low, high - low, slope );
		};
		deck( roofLength, hole, run );
		deck( hole, -hole, run - throat );
		deck( -hole, -roofLength, run );
		face( b, a, a - drop, b - drop, stock.galvanized, Metal );
		face( a, d, d - drop, a - drop, frame, Wood );
		face( c, b, b - drop, c - drop, frame, Wood );
		if ( medium ) {
			beam( a - drop * .85f, d - drop * .85f, 6, paint, Wood );
			beam( c - drop * .85f, b - drop * .85f, 6, paint, Wood );
		}
		if ( near ) {
			const unsigned side = sign > 0 ? 1 : 0;
			const auto east = pos( sign * hood, sign * run, eave ),
					   west = pos( -sign * hood, sign * run, eave );
			catchment( a, east, up, 160 + side );
			catchment( east, west, up * ( ( run - hem ) / run ), 162 + side );
			catchment( west, b, up, 164 + side );
		}
		// A lower return along the ridge. It stops at the cheek instead of
		// passing invisibly through the vents and obstructing the air path.
		box( pos( sign * ( hole + roofLength + 4 ) * .5f, 0, ridge + 1 ), { roofLength + 4 - hole, 10, 10 },
			 frame, Wood );
		// The drip nose projects past the sloping blades and their sill.
		const V3 left = pos( sign * hood, sign * hem, lip ), right = pos( -sign * hood, sign * hem, lip );
		const V3 runUp{ 0, -sign * hem, tent }, crownA = left + runUp, crownB = right + runUp;
		const V3 base = Z * 4.75f;
		face( left, right, crownB, crownA, stock.galvanized * .74f, Metal );
		face( left - base, crownA - base, crownB - base, right - base, frame, Wood );
		face( right, left, left - base, right - base, stock.galvanized, Metal );
		face( left, crownA, crownA - base, left - base, paint, Wood );
		face( crownB, right, right - base, crownB - base, paint, Wood );
		if ( near ) {
			canopy( left, right - left, runUp );
			catchment( left, right, runUp, 166u + unsigned( sign > 0 ) );
			for ( int i : { -1, 0, 1 } ) {
				const auto j = pos( i * .63f * hood, sign * hem, lip );
				beam( j, j + runUp, 1.74f, stock.galvanized, Metal );
			}
		}
		// Each wall runs down to the cut, with its underside returned.
		const auto web = [&]( V3 p, V3 q, V3 normal, V3 tint ) {
			auto l = p, r = q;
			l.z = r.z = ridge + 8;
			face( p, q, r, l, tint, Wood );
			const auto in = 6 * normal;
			face( q - in, p - in, l - in, r - in, tint * .43f, Wood );
			face( p - in, q - in, q, p, frame, Wood );
		};
		const float foot = crown - skin;
		web( pos( sign * hole, sign * throat, foot ), pos( -sign * hole, sign * throat, foot ), sign * Y,
			 frame );
		const V3 gable = pos( sign * hole, 0, ridge - skin );
		web( pos( sign * hole, -sign * throat, foot ), gable, sign * X, frame );
		web( gable, pos( sign * hole, sign * throat, foot ), sign * X, frame );
		if ( medium ) {
			// Only the weather side carries a turned-up flashing.
			for ( float far : { -1.f, 1.f } ) {
				const V3 bend = pos( sign * hole, far * throat, crown );
				beam( bend, gable + drop, 4.8f, stock.galvanized * .73f, Metal );
			}
			beam( pos( -hole, sign * throat, crown ), pos( hole, sign * throat, crown ), 4.85f,
				  stock.galvanized, Metal );
		}
		constexpr float soffit = lip + tent * ( 1.f - throat / hem ) - 4.75f;
		const V3 tip = pos( sign * hole, 0, lip + tent - 4.75f ), front = pos( sign * hole, 0, soffit );
		const V3 p = front - sign * Y * throat, q = front + sign * Y * throat;
		const auto ret = sign * X * 5.f;
		face( p, q, tip, tip, paint, Wood );
		face( q - ret, p - ret, tip - ret, tip - ret, frame, Wood );
		box( pos( sign * ( hole - 2.5f ), 0, ( soffit + ceiling ) * .5f ), { 5, 2 * throat, soffit - ceiling },
			 frame, Wood );
		box( pos( 0, sign * ( throat - 2.5f ), ( soffit + ceiling ) * .5f ),
			 { 2 * ( hole - 5 ), 5, soffit - ceiling }, paint, Wood );
		for ( float edge : { -1.f, 1.f } )
			box( pos( sign * ( hole - 3 ), edge * ( throat - 3 ), .5f * ( ridge + ceiling ) ),
				 { 8, 8, ceiling - ridge + 1 }, stock.sash * .64f, Wood );
	}
	for ( unsigned faceIndex = 0; faceIndex < 4; ++faceIndex ) {
		const V3 norm = faceIndex == 0 ? X : faceIndex == 1 ? -X : faceIndex == 2 ? Y : -Y;
		const V3 line = simd_cross( Z, norm );
		const bool ends = faceIndex < 2;
		const V3 off = centre + norm * ( ends ? hole : throat );
		const float extent = ends ? throat : hole;
		const auto slats = identity.part( 0x41495231 + faceIndex );
		for ( float z : { ridge + 8, ceiling - 2 } ) {
			box( off + Z * z, simd_abs( line ) * ( 2 * extent + 4 ) + simd_abs( norm ) * 10 + 6 * Z, paint,
				 Wood );
		}
		const int count = medium ? 5 : 3;
		const float spacing = ( ceiling - 5 - ( ridge + 11 ) ) / count;
		for ( int i = 0; i < count; ++i ) {
			const bool mended = slats.pick( 91, 17 ) == unsigned( i );
			const V3 colour = mended ? stock.passage : frame * ( 1.17f + .43f * slats.unit( 21, i ) );
			const float z = ridge + 11 + ( i + 1 ) * spacing;
			const float span = extent - 6;
			const V3 l = off - Z * .3f + Z * z - line * span - 4 * norm, r = l + line * ( span * 2 );
			const V3 tilt = 13.f * norm - Z * ( spacing * .81f );
			const V3 edge = Z * ( medium ? 1.6f : 2.1f );
			face( r, l, l + tilt, r + tilt, colour, Wood );
			face( r + tilt, l + tilt, l + tilt - edge, r + tilt - edge, colour * .51f, Wood );
			if ( near )
				face( l - edge, r - edge, r + tilt - edge, l + tilt - edge, frame * .46f, Wood );
		}
	}
	box( pos( 0, 0, lip + tent ), { 2 * hood + 4, 6, 6 }, stock.galvanized, Metal );
	if ( medium ) {
		const auto cap = pos( 0, 0, lip + tent + 2 );
		spindle( cap, 7, 4, 10, frame, Wood );
		spindle( cap + Z * 10, 4, 8, 9, copperHead, Metal );
		spindle( cap + Z * 19, 8, 1, 11, bell, Metal );
	}
	if ( medium ) {
		for ( float side : { -1.f, 1.f } ) {
			auto foot = pos( side * ( roofLength - 5 ), 0, ridge + 4 );
			spindle( foot, 7, 5, 16, copperHead, Metal );
			spindle( foot + Z * 16, 7, .9f, 11, bell, Metal );
		}
	}
	// Iron range at the blind bay with a high iron back and a throat
	// to the outside. The stack passes clear of the gutter.
	constexpr float stoveX = -3 * bay, flueY = -run - 23.f;
	const int sides = near ? 12 : 8;
	const V3 sootCap = stock.stove * ( 1.2f - .45f * repair.deposit );
	const auto collar = [&]( V3 top, float outer, float inner ) {
		for ( int i = 0; i < sides; ++i ) {
			const float v = 2 * pi * i / sides, q = 2 * pi * ( i + 1 ) / sides;
			const V3 a{ cosf( v ), sinf( v ), 0 }, b{ cosf( q ), sinf( q ), 0 };
			face( top + a * outer, top + b * outer, top + b * inner, top + a * inner, stock.galvanized, Metal );
		}
	};
	const V3 vent = pos( stoveX, flueY, ridge + 66 );
	const auto stack = mesh.indices.size();
	const V3 boot = pos( stoveX, flueY, 9 );
	spindle( boot, 9, 9, vent.z - boot.z - 11, sootCap, Metal, sides );
	spindle( vent - Z * 11, 9, 12, 11, copperHead, Metal, sides );
	spindle( vent, 7, 7, -28, sootCap * .4f, Metal, sides );
	collar( vent, 12, 7 );
	spindle( boot - Z * 9, 14, 11, 9, iron, Metal, sides );
	if ( medium ) {
		for ( float h : { 21.f, 138.f, 220.f, 326.f } ) {
			const V3 ring = pos( stoveX, flueY, h );
			spindle( ring, 11, 11, 5, stock.galvanized, Metal, sides );
			collar( ring + Z * 5, 11, 9 );
			if ( h > 245 )
				continue;
			beam( ring + Z * 2, pos( stoveX, -depth, h + 2 ), 5, iron, Metal );
		}
	}
	if ( near ) {
		meshSolid( stack, pos( stoveX, flueY, vent.z * .5f ), { 20, 20, vent.z }, 0, Metal );
		outlet( vent, 7, City::Source::Hearth );
		// Keep the projecting lower smoke pipe tangible. Its visible
		// connection crosses the blanked bay, never a passage.
		const V3 lower = pos( stoveX, -86, 169 ), outer = pos( stoveX, flueY, 169 );
		const auto lead = mesh.indices.size();
		beam( lower, outer, 15, iron, Metal );
		meshSolid( lead, ( lower + outer ) * .5f, { 15, lower.y - outer.y, 15 }, 0, Metal );
	}
	if ( !medium )
		return;
	const auto rangeBody = mesh.indices.size();
	box( pos( stoveX, -76, 39 ), { 67, 55, 72 }, stock.stove, Metal );
	box( pos( stoveX, -76, 76 ), { 74, 61, 5 }, stock.galvanized, Metal );
	box( pos( stoveX, -102, 120 ), { 71, 5, 90 }, iron, Metal );
	box( pos( stoveX, -76, 2 ), { 73, 61, 4 }, iron, Metal );
	box( pos( stoveX, -47, 43 ), { 47, 4, 41 }, sootCap * .49f, Metal );
	spindle( pos( stoveX, -86, 78 ), 8.6f, 8, 98, sootCap, Metal, sides );
	if ( near ) {
		meshSolid( rangeBody, pos( stoveX, -76, 39.25f ), { 74, 61, 78.5f }, 0, Metal );
		boundary( pos( stoveX, -86, 127 ), { 17, 17, 98 }, Metal );
		box( pos( stoveX - 15, -43, 42 ), { 13, 4, 3 }, copperHead, Metal );
		for ( int i = -3; i <= 3; ++i )
			box( pos( stoveX + i * 6, -44.5f, 13 ), { 2.9f, 1, 10 }, iron, Metal );
		// A kettle with a bail, darker base and worn rolled lip.
		const V3 kettle = pos( stoveX + 18, -66, 78.5f );
		spindle( kettle, 11, 14, 8, copperHead, Metal, sides );
		spindle( kettle + Z * 8, 14, 8, 12, stock.stove, Metal, sides );
		spindle( kettle + Z * 20, 8, .6f, 3, bell, Metal, sides );
		V3 edge = kettle + X * 12 + Z * 10;
		for ( int i = 1; i <= 6; ++i ) {
			const float a = pi * i / 6;
			const auto next = kettle + X * ( 12 * cosf( a ) ) + Z * ( 10 + 21 * sinf( a ) );
			beam( edge, next, 1.9f, iron );
			edge = next;
		}
		beam( kettle - X * 9 + Z * 10, kettle - X * 22 + Z * 19, 5, copperHead );
		if ( close )
			box( kettle + Z * 23, { 2, 2, 6 }, frame, Wood );
	}
	// Bench under the rear sashes. Underseat storage leaves the two
	// paths and the counter clear at all player sizes.
	const auto bench = mesh.indices.size();
	constexpr float seatX = 80.f, seatLength = 424.f;
	box( pos( seatX, -92, 19 ), { seatLength - 10, 38, 38 }, stock.passage, Wood );
	for ( int board = 0; board < 3; ++board ) {
		const float hue = .82f + identity.unit( 202 + board ) * .38f;
		box( pos( seatX, -91 + 14 * ( board - 1 ), 41 ), { seatLength, 13.6f, 6 }, stock.sash * hue, Wood );
	}
	if ( near ) {
		for ( int i = -1; i <= 2; ++i ) {
			const float x = seatX + ( i - .5f ) * 104;
			box( pos( x, -72, 18 ), { 99, 3, 30 }, paint, Wood );
			box( pos( x, -70, 30 ), { 12, 3, 3 }, copperHead, Metal );
		}
		meshSolid( bench, pos( seatX, -91, 22 ), { seatLength, 42, 44 }, 0, Wood );
		for ( int i = 0; i < 2; ++i )
			contactBox( pos( seatX, -108, 63 + i * 21 ), { seatLength, 10, 13 }, frame, Wood );
	}
}
