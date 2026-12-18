// Fixed shop and house fittings. Coordinates are read from the street,
// positive u towards a viewer's right, positive depth towards the viewer.
struct Front {
	Mason& mason;
	V3 centre, normal;
	V3 right() const { return { normal.y, -normal.x, 0 }; }
	V3 p( float u, float v, float d ) const { return centre + right() * u + V3{ 0, 0, v } + normal * d; }
	void panel( float u, float v, float d, float w, float h, V3 colour, int mat = Wood, float emit = 0 ) const {
		const float a = w * .5f, b = h * .5f;
		mason.face( p( u - a, v - b, d ), p( u - a, v + b, d ), p( u + a, v + b, d ), p( u + a, v - b, d ),
					colour, mat, emit );
	}
	void rail( float u, float v, float d, float w, float h, float depth, V3 colour, int mat = Wood ) const {
		const V3 size = simd_abs( right() ) * w + simd_abs( normal ) * depth + V3{ 0, 0, h };
		mason.box( p( u, v, d ), size, colour, mat );
	}
	// Signwriter's filled strokes. A bias between intersecting strokes
	// keeps the small serif over the stem at grazing incidence.
	void lettering( const char* text, float height, float depth, V3 paint ) const {
		const float pitch = .94f * height;
		float x = -( float( std::strlen( text ) ) - 1 ) * pitch * .5f;
		for ( const char* letter = text; *letter; ++letter, x += pitch ) {
			int index = 0;
			auto line = [&]( float u, float v, float a, float b, float width = .105f ) {
				V2 t = simd_normalize( V2{ v - b, a - u } ) * ( .5f * width );
				const float d = depth + .017f * index++;
				auto ink = [&]( float k, float l ) {
					return p( x + height * ( k - .33f ), height * ( l - .5f ), d );
				};
				mason.face( ink( u - t.x, v - t.y ), ink( u + t.x, v + t.y ), ink( a + t.x, b + t.y ),
							ink( a - t.x, b - t.y ), paint, District );
			};
			auto stem = [&]( float u ) {
				line( u, 0, u, 1, .135f );
				line( u - .13f, .025f, u + .13f, .025f, .057f );
				line( u - .13f, .975f, u + .13f, .975f, .057f );
			};
			auto round = [&]( float centre, float r ) {
				float u = .12f, v = centre + r;
				for ( int i = 1; i <= 7; ++i ) {
					float t = pi * i / 7;
					float a = .12f + .48f * sinf( t ), b = centre + r * cosf( t );
					line( u, v, a, b, .11f );
					u = a;
					v = b;
				}
			};
			switch ( *letter ) {
				case 'B':
					stem( .07f );
					round( .73f, .23f );
					round( .27f, .235f );
					break;
				case 'E':
				case 'F':
				case 'L':
					stem( .08f );
					if ( *letter != 'F' ) {
						line( .1f, .046f, .65f, .046f, .08f );
						line( .63f, .02f, .67f, .21f, .066f );
					}
					if ( *letter != 'L' ) {
						line( .09f, .51f, .51f, .51f, .076f );
						line( .52f, .4f, .52f, .62f, .052f );
						line( .08f, .956f, .66f, .956f, .08f );
						line( .62f, .96f, .66f, .79f, .066f );
					}
					break;
				case 'I':
					stem( .33f );
					break;
				case 'O':
					for ( int j = 0; j < 14; ++j ) {
						float a = 2 * pi * j / 14, b = 2 * pi * ( j + 1 ) / 14;
						auto pt = [&]( float t, float f ) {
							return p( x + height * ( .34f - .115f * f ) * cosf( t ),
									  height * ( .51f - .066f * f ) * sinf( t ), depth );
						};
						mason.face( pt( a, 0 ), pt( a, 1 ), pt( b, 1 ), pt( b, 0 ), paint, District );
					}
					break;
				case 'R':
					stem( .07f );
					round( .73f, .23f );
					line( .32f, .49f, .66f, .035f, .128f );
					line( .58f, .028f, .77f, .028f, .06f );
					break;
				case 'S': {
					constexpr float pts[][2] = { { .61f, .80f },  { .52f, .95f },  { .25f, .967f },
												 { .056f, .85f }, { .068f, .68f }, { .22f, .56f },
												 { .49f, .44f },  { .62f, .31f },  { .60f, .14f },
												 { .41f, .025f }, { .18f, .05f },  { .04f, .23f } };
					for ( int j = 1; j < 12; ++j )
						line( pts[j - 1][0], pts[j - 1][1], pts[j][0], pts[j][1],
							  j >= 5 && j <= 7 ? .15f : .09f );
					break;
				}
				case 'T':
					stem( .33f );
					line( -.03f, .96f, .69f, .96f, .08f );
					line( .01f, .94f, -.035f, .76f, .066f );
					line( .64f, .94f, .7f, .76f, .066f );
					break;
				case 'A':
					line( .0f, 0, .33f, 1, .075f );
					line( .33f, 1, .65f, 0, .14f );
					line( .12f, .36f, .54f, .36f, .075f );
					break;
				case 'K':
					stem( .08f );
					line( .08f, .42f, .64f, 1, .085f );
					line( .30f, .64f, .66f, .02f, .14f );
					line( .46f, .02f, .76f, .02f, .061f );
					break;
				case 'V':
					line( .04f, 1, .33f, 0, .14f );
					line( .33f, 0, .66f, 1, .076f );
					break;
				case ' ':
					break;
				default:
					throw std::logic_error( "Missing painted shop letter" );
			}
		}
	}
	void fascia( const char* title, float w, float h, V3 enamel ) const {
		const V3 ivory{ .89f, .665f, .349f };
		// The overhanging board intersects crosswind, leaving the opening below.
		mason.boundary( centre, simd_abs( right() ) * w + simd_abs( normal ) * 5 + V3{ 0, 0, h }, Wood );
		rail( 0, 0, 0, w, h, 5, enamel );
		for ( float sign : { -1.f, 1.f } ) {
			rail( 0, .48f * h * sign, 2, w + 5, 4, 8, iron, Metal );
			panel( 0, .37f * h * sign, 2.85f, w - 6, 1.25f, ivory, District );
			panel( ( w * .5f - 5 ) * sign, 0, 2.91f, 1.2f, h * .74f, ivory, District );
		}
		lettering( title, h * .49f, 3.3f, ivory );
		// Projecting consoles stop the cornice and put the sign in shadow.
		rail( 0, h * .5f + 6, 5, w + 10, 5, 17, soot, Wood );
		rail( 0, h * .5f + 2, 8, w + 9, 2.4f, 14, copper, Metal );
		for ( float side : { -1.f, 1.f } )
			mason.fitting( designs::ConsoleNear, designs::ConsoleStreet, p( side * ( w * .5f - 8 ), 0, 4 ),
						   atan2f( -normal.x, normal.y ) );
	}
};

// The frame goes on the underlying closed masonry. It must never be
// installed across an open mews or over a walking support.
void doorcase( V3 foot, V3 normal, unsigned pattern, bool near ) {
	const Front f{ *this, foot, normal };
	const V3 colours[] = {
		{ .054f, .084f, .065f }, { .102f, .033f, .028f }, { .041f, .064f, .078f }, { .095f, .057f, .039f } };
	const V3 paint = colours[pattern % 4], edge = paint * 1.74f;
	const float width = pattern % 3 ? 112 : 134;
	f.panel( 0, 145, 1.1f, width + 48, 290, soot, Brick );
	f.panel( 0, 111, 2.3f, width, 216, paint );
	for ( float side : { -1.f, 1.f } ) {
		f.rail( side * ( width * .5f + 12 ), 137, 6, 16, 273, 16, ash, Stone );
		if ( near ) {
			f.rail( side * ( width * .5f + 12 ), 32, 8, 22, 64, 19, soot, Stone );
			f.rail( side * ( width * .5f + 12 ), 227, 8, 26, 12, 22, limestone, Stone );
			if ( ( pattern & 3 ) == 0 )
				fitting( designs::ConsoleNear, designs::ConsoleStreet,
						 f.p( side * ( width * .5f + 12 ), 252, 13 ), atan2f( -normal.x, normal.y ), .63f );
			f.rail( side * ( width * .5f + 1 ), 112, 5, 6, 224, 6, edge );
		}
		for ( int j = 0; j < 2; ++j ) {
			float x = side * width * .237f, z = j ? 161.f : 53.f, h = j ? 94.f : 72.f;
			f.panel( x, z, 2.95f, width * .404f, h, edge );
			f.panel( x, z, 3.45f, width * .404f - 7, h - 8, paint * .48f );
			f.panel( x, z, 4.05f, width * .404f - 12, h - 15, paint * 1.13f );
		}
	}
	f.panel( 0, 251, 2.8f, width, 44, { .77f, .345f, .123f }, Glass, pattern % 5 == 0 ? .61f : .025f );
	f.rail( 0, 222, 5, width + 10, 10, 8, edge );
	f.rail( 0, 281, 7, width + 54, 16, 19, ash, Stone );
	f.rail( 0, 293, 10, width + 66, 9, 25, limestone, Stone );
	if ( !near )
		return;
	for ( int j = -2; j <= 2; ++j ) {
		beam( f.p( 0, 231, 6 ), f.p( width * j * .235f, 272, 6 ), 3, iron, Metal );
	}
	f.rail( 0, 104, 5, 33, 6, 3, copper, Metal );
	f.panel( 0, 104, 6.8f, 26, 2, iron, Metal );
	f.rail( width * .385f, 107, 6, 7, 11, 6, copper, Metal );
}

#include "Game/City/Tributes.inl"

// A rebated stall riser fitted between the iron posts, beneath the projecting
// zinc. One continuous painted surface carries the runoff and the exposed foot.
void stallRiser( const Front& f, int bay, bool close ) {
	const V3 body{ .053f, .131f, .107f }, raw{ .276f, .143f, .058f }, dirt{ .036f, .024f, .014f };
	const V3 stain{ .018f, .022f, .029f };
	constexpr float span = 154, pitch = 70.5f, start = -141, stile = 4, lo = 13, hi = 54;
	constexpr float proud = 3.2f, bed = 1.48f;
	// The dark brick remains the structural backing. End grain turns into it.
	for ( float s : { -1.f, 1.f } ) {
		const float x = s * span;
		const float a = s > 0 ? proud : -.2f, b = s > 0 ? -.2f : proud;
		face( f.p( x, lo, a ), f.p( x, hi + 7.5f, a ), f.p( x, hi + 7.5f, b ), f.p( x, lo, b ), body * .49f,
			  Wood );
	}
	f.panel( 0, 57.75f, proud, 2 * span, 7.5f, body * .62f );
	for ( int i = 0; i <= 4; ++i ) {
		const float a = i == 0 ? -span : start + pitch * i - stile;
		const float b = i == 4 ? span : start + pitch * i + stile;
		f.panel( .5f * ( a + b ), .5f * ( hi + lo ), proud, b - a, hi - lo,
				 body * ( .86f + .037f * ( hash( bay, i ) % 8 ) ) );
	}
	for ( int i = 0; i < 4; ++i ) {
		const uint32_t h = hash( 173 + bay, i );
		const float left = start + pitch * i + stile, right = start + pitch * ( i + 1 ) - stile;
		const V3 paint = body * ( .64f + .062f * ( h % 9 ) );
		auto bevel = [&]( float outer, float d0, float inner, float d1, V3 colour ) {
			auto corner = [&]( int k, float w, float d ) {
				return f.p( k < 2 ? left + w : right - w, k == 0 || k == 3 ? lo + w : hi - w, d );
			};
			for ( int j = 0; j < 4; ++j ) {
				const int k = ( j + 1 ) % 4;
				const V3 tint = j == 3 ? colour * .69f : j == 1 ? colour * 1.17f : colour;
				face( corner( j, outer, d0 ), corner( k, outer, d0 ), corner( k, inner, d1 ),
					  corner( j, inner, d1 ), tint, Wood );
			}
		};
		if ( close ) {
			bevel( 0, proud, .88f, 2.43f, paint * 1.67f );
			bevel( .88f, 2.43f, 2.25f, 1.04f, paint * .55f );
			bevel( 2.25f, 1.04f, 3.5f, bed, paint * 1.14f );
		} else
			bevel( 0, proud, 3.5f, bed, paint * 1.15f );

		// Rain carries iron from selected fixings. Keep a broad faded patch,
		// a dark tongue and a narrowing lower end in the board itself.
		const bool stained = ( i + bay ) % 3 != 1;
		const float pin = .5f * ( left + right ) + float( int( ( h >> 7 ) % 23 ) - 11 );
		const float skew = .39f * ( int( ( h >> 16 ) % 11 ) - 5 );
		const float run = 24.f + ( h >> 10 ) % 14;
		const int rows = close ? 5 : 3, cols = close ? 7 : 5;
		const auto first = uint32_t( mesh.vertices.size() );
		for ( int row = 0; row < rows; ++row ) {
			const int j = close ? row : 2 * row;
			const float z[] = { lo + 3.5f, run - 3, run, 45.5f, hi - 3.5f };
			const float x = pin + skew * ( j < 3 ? 1.f - .3f * j : 0.f );
			const float width = j == 3 ? 2.3f : j == 2 ? 1.25f : .64f;
			const float u[] = { left + 3.5f, x - 8, x - width, x, x + width, x + 7, right - 3.5f };
			for ( int col = 0; col < cols; ++col ) {
				const int k = close ? col : col == 0 ? 0 : col == 4 ? 6 : col + 1;
				const float band = k == 3 ? 1.f : k == 2 || k == 4 ? .52f : 0.f;
				const float drip = !stained ? .08f : j == 0 ? .05f : j == 1 ? .19f : j == 2 ? .79f : .93f;
				const V3 wood = paint * ( j == 0 ? .49f : j == 4 ? .67f : 1.f );
				const V3 colour = wood + ( stain - wood ) * ( drip * band );
				const float bow = j > 0 && j < 4 && k > 0 && k < 6 ? .058f * skew : 0.f;
				auto v = vertex( origin + f.p( u[k], z[j], bed + bow ), f.normal, colour, Wood );
				// Continue the grain through every iron run and the bend.
				v.uv.xy = V2{ u[k] - left, z[j] } / resources::Quarry::Stock.data.heightCm +
						  V2{ float( ( h >> 8 ) & 255u ), float( ( h >> 16 ) & 255u ) } / 256.f;
				v.uv.w = 10;
				v.n.w = .65f + .16f * band * drip;
				mesh.vertices.push_back( v );
				if ( !row || !col )
					continue;
				const uint32_t a = first + ( row - 1 ) * cols + col - 1, b = a + cols;
				mesh.indices.insert( mesh.indices.end(), { a, b, b + 1, a, b + 1, a + 1 } );
			}
		}
		if ( close && stained ) {
			// The perimeter bites into the wood, exposing a shallow iron head.
			auto stud = [&]( int k ) {
				const float a = k * pi / 3;
				return f.p( pin + 1.31f * cosf( a ), 45.5f - 1.31f * sinf( a ), bed - .23f );
			};
			const V3 crown = f.p( pin, 45.5f, bed + .58f );
			for ( int k = 0; k < 6; ++k )
				face( stud( k ), stud( ( k + 1 ) % 6 ), crown, crown, k < 2 ? V3{ .213f, .064f, .019f } : iron,
					  Metal );
		}
	}

	// The plinth board has a shallow canted wash above a splintered lower
	// edge. Its rough break and exposed end grain share the paint's mesh.
	const int cuts = close ? 24 : 12;
	uint32_t previous = 0;
	const uint32_t pitchZ = close ? 5 : 4;
	for ( int i = 0; i <= cuts; ++i ) {
		const uint32_t startCol = uint32_t( mesh.vertices.size() );
		const auto h = hash( bay + 392, close ? i : 2 * i );
		const float x = -span + i * ( 2 * span / cuts );
		const bool chip = h % 5 == 0;
		const float notch = 1.48f + .13f * ( h % 7 ) + ( chip ? 2.03f : 0.f );
		const float lip = 4.38f - ( chip ? 1.21f : .05f * ( h % 5 ) );
		auto put = [&]( float z, float d, V3 n, V3 colour ) {
			auto v = vertex( origin + f.p( x, z, d ), simd_normalize( n ), colour, Wood );
			const float scale = 1.f / resources::Quarry::Stock.data.heightCm;
			v.uv.xy = V2{ x, z * .96f + d * .18f } * scale + V2{ .18f * bay, .52f };
			v.uv.w = 10;
			v.n.w = z < 6 ? .87f : .73f;
			mesh.vertices.push_back( v );
		};
		const V3 up{ 0, 0, 1 };
		put( notch, -.3f, -up, dirt );
		put( notch + .64f, lip, f.normal - .8f * up, chip ? raw : dirt );
		if ( close )
			put( notch + ( chip ? 2.75f : 1.52f ), 4.48f, f.normal, chip ? raw * .61f : body * .4f );
		put( 11.52f, 4.6f, f.normal + .27f * up, body * ( .65f + .054f * ( h % 11 ) ) );
		put( lo, proud, f.normal + up, body * 1.3f );
		for ( uint32_t j = 0; j + 1 < pitchZ; ++j ) {
			const uint32_t b = startCol + j, a = previous + j;
			if ( i )
				mesh.indices.insert( mesh.indices.end(), { a, a + 1, b + 1, a, b + 1, b } );
		}
		previous = startCol;
		// Return the ends into the backing, under the side stiles.
		if ( !i || i == cuts ) {
			const uint32_t heel = uint32_t( mesh.vertices.size() );
			mesh.vertices.push_back(
				vertex( origin + f.p( x, lo, -.3f ), i ? f.right() : -f.right(), dirt, Wood ) );
			// Split the short end grain. Projecting the full board by
			// length would collapse its side into a single texture line.
			for ( uint32_t j = 0; j < pitchZ; ++j ) {
				const auto v = mesh.vertices.at( startCol + j );
				mesh.vertices.push_back( v );
			}
			for ( uint32_t j = 0; j <= pitchZ; ++j ) {
				auto& end = mesh.vertices[heel + j];
				end.n.xyz = i ? f.right() : -f.right();
				const V3 delta = end.p.xyz - origin - f.p( x, 0, 0 );
				end.uv.xy =
					V2{ simd_dot( delta, f.normal ), delta.z } / resources::Quarry::Stock.data.heightCm +
					V2{ .3f, .52f };
				end.uv.w = 10;
			}
			for ( uint32_t j = 0; j + 1 < pitchZ; ++j ) {
				const uint32_t a = heel + 1 + j, b = a + 1;
				mesh.indices.insert( mesh.indices.end(), { heel, i ? a : b, i ? b : a } );
			}
		}
	}
}

// A cut tepal has two points of support, a bruised heel and an upturned tip.
// One crease remains visible from the street. The second opens at arm's length.
void floristFall( V3 cut, float yaw, const Variation& variation, unsigned slot, bool close ) {
	constexpr uint32_t bladeLength = 0x56414c10, bladeWidth = 0x56414c11, flowerColour = 0x56414c12;
	constexpr uint32_t tipCurl = 0x56414c13, browned = 0x56414c14;
	const V3 axis{ cosf( yaw ), sinf( yaw ), 0 }, side{ -axis.y, axis.x, 0 }, up{ 0, 0, 1 };
	const V3 length = axis * ( 10.4f + 5.66f * variation.unit( bladeLength, slot ) );
	const V3 width = side * ( 1.55f + 1.02f * variation.unit( bladeWidth, slot ) );
	const V3 bloom =
		variation.pick( flowerColour, 3, slot ) == 1 ? V3{ .665f, .15f, .142f } : V3{ .785f, .639f, .443f };
	const V3 heel = cut + .31f * length, belly = cut + .68f * length;
	const V3 a = heel - .58f * width + up * .55f;
	const V3 b = heel + .76f * width + up * .93f;
	const V3 c = belly - width + up * .37f;
	const V3 d = belly + width * .94f + up * 1.15f;
	const V3 tip = cut + length - width * .24f + up * ( .69f + 1.47f * variation.unit( tipCurl, slot ) );
	const V3 bruise = bloom * V3{ .56f, .37f, .18f };
	if ( close ) {
		const V3 rib = heel + .28f * up;
		face( cut, a, rib, rib, bruise, District );
		face( cut, rib, b, b, bruise * .71f, District );
		face( a, c, belly, rib, bloom * .93f, District );
		face( rib, belly, d, b, bloom * .74f, District );
	} else {
		face( cut, c, belly, belly, bloom * .85f, District );
		face( cut, belly, d, d, bloom * .58f, District );
	}
	face( belly, c, tip, tip, bloom, District );
	face( belly, tip, d, d, variation.pick( browned, 4, slot ) == 0 ? bruise : bloom * .78f, District );
}

// Three folded faces meet along a crumpled paper sleeve. The open end
// catches light. The compressed seam darkens along its contact with stone.
void floristPaper( V3 foot, float yaw, float size, bool damp, float shade, float buckle ) {
	const V3 along = size * V3{ cosf( yaw ), sinf( yaw ), 0 };
	const V3 side{ -along.y, along.x, 0 }, up{ 0, 0, size };
	const V3 fibre = ( damp ? V3{ .362f, .232f, .135f } : V3{ .644f, .471f, .26f } ) * shade;
	auto p = [&]( float x, float y, float z ) { return foot + along * x + side * y + up * z; };
	const V3 a = p( -10, -1.7f, .68f ), b = p( -9, .8f, 0 ), c = p( -8, 2, .42f );
	const V3 d = p( 3, -4.4f, 1.43f ), e = p( 3, -.38f, 0 ), g = p( 3, 3.9f, .5f );
	const V3 h = p( 7.92f, -5.1f, 2.43f ), j = p( 11.9f, .74f, .45f ), k = p( 8.7f, 4.1f, .76f );
	face( a, d, e, b, fibre * .76f, District );
	face( b, e, g, c, fibre * .52f, District );
	face( d, h, j, e, fibre * 1.13f, District );
	face( e, j, k, g, fibre * .64f, District );
	// The corner folds back over the open seam and shares its actual edge.
	const V3 fold = p( 8.19f, 2.75f, 2.63f + .78f * buckle ), point = p( 2.1f, .47f, 1.24f );
	face( c, point, g, g, fibre * .94f, District );
	face( g, point, fold, k, fibre * .86f, District );
	face( fold, j, k, k, fibre * .8f, District );
}

void floristSweep( const Front& f, int bay, const Variation& variation, bool close ) {
	// Shelf ends are at ±169 cm. The sill is 77 cm high and has a
	// 17.5 cm projection past the vessel axes. Avoid both feet and jambs.
	const float x = f.centre.x;
	// Stable event slots 0 and 1 describe where the sleeves came to rest.
	// Turning one over leaves its neighbour and the flowers unchanged.
	constexpr uint32_t offset = 0x56414c20, yaw = 0x56414c21, turn = 0x56414c22;
	constexpr uint32_t length = 0x56414c23, stock = 0x56414c24, fold = 0x56414c25;
	for ( unsigned i = 0; i < 2; ++i ) {
		const float u = i ? ( bay ? -94.f : 52.f ) : ( bay ? 34.f : -50.f );
		const V3 foot{ x + u + 4.f * variation.unit( offset, i ) - 2.f, i ? -451.f : -497.f, i ? 0.f : 77.f };
		const float pose = ( i ? 0.f : .5f * pi ) + pi * variation.pick( turn, 2, i );
		const float a = pose + ( variation.unit( yaw, i ) - .5f ) * ( i ? .16f : .31f );
		const float size = ( i ? .85f : .79f ) + .11f * variation.unit( length, i );
		floristPaper( foot, a, size, i != 0, .82f + .26f * variation.unit( stock, i ),
					  variation.unit( fold, i ) );
	}
	// The 19 cm strip of paving stops at Y -443, before the gutter fall.
	struct Fall {
		float u, y, yaw;
		bool shelf;
	};
	constexpr Fall loose[] = {
		{ -131, -500, .43f, true },	 { 105, -486, -.64f, true },  { -68, -452, .21f, false },
		{ 114, -451, -.13f, false }, { -31, -489, 2.28f, true },  { 12, -504, 1.15f, true },
		{ 130, -500, 1.32f, true },	 { -106, -481, 3.13f, true }, { -116, -453, 2.96f, false },
		{ 9, -451, .13f, false },	 { 83, -449, -.31f, false },  { -24, -453, .28f, false },
	};
	for ( unsigned i = 0; i < ( close ? std::size( loose ) : 4 ); ++i ) {
		const auto& q = loose[i];
		constexpr uint32_t along = 0x56414c30, bearing = 0x56414c31;
		const float shift = 4.f * variation.unit( along, i ) - 2.f;
		const V3 start{ x + q.u + shift, q.y, q.shelf ? 77.f : 0.f };
		floristFall( start, q.yaw + .16f * variation.unit( bearing, i ) - .08f, variation, i, close );
	}
}

void floristProvision() {
	for ( int bay = 0; bay < 2; ++bay ) {
		const V3 centroid{ 1104.f + bay * 352, -492, 77 };
		const auto variation = placement( designs::BouquetNear.uuid, centroid );
		const Front f{ *this, { centroid.x, -462, 0 }, { 0, 1, 0 } };
		stallRiser( f, bay, detail == 0 );
		floristSweep( f, bay, variation, detail == 0 );
	}
}
void mourningFlorist() {
	floristProvision();
	const V3 west{ -1, 0, 0 }, street{ 0, 1, 0 };
	// The stepped end return ties the fascia to the awning valance.
	Front{ *this, { 883, -555, 260 }, west }.fascia( "VALE", 314, 63, { .082f, .023f, .027f } );
	Front{ *this, { 1280, -380, 263 }, street }.fascia( "VALE  FLORIST", 772, 52, { .093f, .027f, .035f } );
	for ( float x : { 908.f, 1652.f } ) {
		beam( { x, -455, 201 }, { x, -390, 244 }, 5, copper, Metal );
		for ( int j = 0; j < 4; ++j ) {
			float s = float( j ) * .25f;
			spindle( { x, -404, 208 + 11 * s }, 7 - 4 * s, 6 - 4 * s, 4, iron, Metal, 6 );
		}
	}
	memorialOfferings();
}
