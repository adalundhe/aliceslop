// Inside Tree. All points are cm from the root. A managed London plane
// keeps two unequal scaffolds and four lifted leaders after reduction.
private:
struct Plane {
	static constexpr float circle = 6.2831853f;
	static constexpr V3 up{ 0, 0, 1 };
	Variation key;
	Winter autumn;
	float age, fade;
	V3 facing, fork;

	explicit Plane( Variation v )
		: key( v ), autumn( Winter::prior( v ) ), age( v.unit( 401 ) ),
		  fade( .24f + .31f * autumn.bronze + .13f * age ), facing( radial( circle * v.unit( 402 ) ) ),
		  fork( facing * ( 4 + 5 * v.unit( 403 ) ) + 401 * up ) {}
	static V3 radial( float angle ) { return { cosf( angle ), sinf( angle ), 0 }; }
	static V3 left( V3 v ) { return { -v.y, v.x, 0 }; }
	static float sun( V3 n ) { return .5f - .5f * n.y; }
	V3 rind( V3 n ) const {
		const V3 olive{ .099f, .094f, .062f }, bone{ .32f, .278f, .188f };
		return olive + ( bone - olive ) * ( .09f + .23f * fade + .17f * ( 1 - age ) + .25f * sun( n ) );
	}
	// Branch order stays fixed. Each cohort either bears a whole folded
	// spray or reveals the woody shoot beneath it. The distant lobes
	// reduce those same occupied shoots, including the four wind tips.
	struct Crown {
		float flush, loss;
		explicit Crown( const graph::LeafYear::Outputs& s ) : flush( s.planeFlush ), loss( s.planeLoss ) {}
	};
	Crown crown( const planting::Date& date ) const { return Crown( planting::season( key, date ) ); }
	float cohort( const Crown& leaves, unsigned k, unsigned j ) const {
		if ( !j && k == autumn.wornLeader )
			return 0;
		const auto v = key.part( 0x4c454146 + 7 * k + j );
		const float opening = .74f * v.unit( 1 );
		const float fall =
			.08f + .83f * v.unit( 2 ) + ( k == autumn.wornLeader ? -.06f : .04f ) * autumn.bronze;
		if ( leaves.flush <= opening || leaves.loss >= fall )
			return 0;
		const float area = ( leaves.flush - opening ) / ( 1 - opening );
		const float size = .87f + .08f * v.unit( 3 ) + .05f * age;
		return ( .3f + .7f * area ) * size;
	}
	float mass( const Crown& leaves, unsigned k, unsigned first, unsigned count ) const {
		float area = 0;
		for ( unsigned j = first; j < first + count; ++j ) {
			const float span = cohort( leaves, k, j );
			area += span * span;
		}
		const unsigned missing = !first && k == autumn.wornLeader ? 1 : 0;
		return std::sqrt( area / float( count - missing ) );
	}
	V3 pigment( const Crown& leaves, unsigned k, V3 heading ) const {
		const V3 green{ .048f, .103f, .036f }, copper{ .206f, .122f, .032f };
		const float wear = k == autumn.wornLeader ? .18f * autumn.bronze : 0.f;
		const float senescence = .16f * fade + wear + .08f * sun( heading ) + .77f * leaves.loss;
		return green + ( copper - green ) * std::min( 1.f, senescence );
	}
	V3 shoulder( unsigned pair ) const {
		const auto v = key.part( 410 + pair );
		return facing * ( ( pair ? -1.f : 1.f ) * ( 54 + 25 * v.unit( 1 ) ) ) +
			   left( facing ) * ( 35 * v.unit( 2 ) - 17 ) + up * ( 518 + 53 * pair + 42 * v.unit( 3 ) );
	}
	struct Arm {
		V3 dir, joint, turn;
		Bud bud;
	};
	Arm arm( unsigned k ) const {
		const auto v = key.part( 430 + k );
		const float angle = ( k & 1 ? -.91f : .54f ) + .34f * ( v.unit( 1 ) - .5f );
		const V3 side = k < 2 ? facing : -facing;
		const V3 radial = cosf( angle ) * side + sinf( angle ) * left( side );
		const V3 across = left( radial ), joint = shoulder( k / 2 );
		constexpr float level[]{ 989, 792, 901, 832 };
		const float reach = ( k ? 134.f : 86.f ) + 28 * v.unit( 2 );
		const V3 pivot = radial * reach + up * ( level[k] + 35 * age + 34 * v.unit( 3 ) );
		const V3 turn = joint + .46f * ( pivot - joint ) + side * ( 19 + 26 * v.unit( 4 ) ) -
						across * ( 31 * v.unit( 5 ) - 10 );
		return { radial,
				 joint,
				 turn,
				 { pivot, radial * ( 31 + 12 * v.unit( 6 ) ) + up * ( 70 + 24 * v.unit( 7 ) ), across } };
	}

	// The narrowest growth tapers from a single ring. Older limbs keep
	// both shoulders. All rings lie perpendicular to the local axis.
	template <class Paint>
	static void branch( Mesh& mesh, Paint paint, V3 a, V3 b, float radius, V3 colour, unsigned n,
						bool twig = false ) {
		const V3 axis = simd_normalize( b - a );
		const V3 u = simd_normalize( simd_cross( axis, std::abs( axis.z ) > .9f ? V3{ 1, 0, 0 } : up ) );
		const V3 v = simd_cross( axis, u );
		const auto first = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( a, -axis, colour * .64f, true ) );
		for ( unsigned row = 0; row < ( twig ? 1u : 2u ); ++row ) {
			const float t = row ? .99f : twig ? .31f : a.z == 0 ? 0.f : .03f;
			for ( unsigned i = 0; i < n; ++i ) {
				const float angle = circle * i / n;
				const V3 d = u * cosf( angle ) + v * sinf( angle );
				const V3 p = a + t * ( b - a ) + d * ( radius * ( row ? .68f : 1.f ) );
				mesh.vertices.push_back( paint( p, d, colour * ( .78f + .39f * sun( d ) ), true ) );
			}
		}
		const auto tip = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( b, axis, colour, true ) );
		for ( unsigned i = 0; i < n; ++i ) {
			const auto l = first + 1 + i, r = first + 1 + ( i + 1 ) % n;
			const auto h = twig ? 0u : n;
			mesh.indices.insert( mesh.indices.end(), { first, r, l, l + h, r + h, tip } );
			if ( h )
				mesh.indices.insert( mesh.indices.end(), { l, r, r + h, l, r + h, l + h } );
		}
	}

	// Two folded surfaces meet along a ragged perimeter. Their centre
	// lies on the supporting shoot. Tilt the whorl toward open air,
	// leaving gaps between bunches even in silhouette.
	template <class Paint>
	static V3 cluster( Mesh& mesh, Paint paint, V3 centre, V3 normal, float span, unsigned n, V3 colour,
					   const Variation& v ) {
		const V3 z = simd_normalize( normal );
		const V3 u = simd_normalize( left( z ) ), w = simd_cross( z, u );
		const auto a = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( centre + span * .36f * z, z, colour * 1.08f, false ) );
		mesh.vertices.push_back( paint( centre - span * .42f * z, -z, colour * .42f, false ) );
		const float phase = v.unit( 1 ) * circle;
		V3 rim{};
		for ( unsigned i = 0; i < n; ++i ) {
			const float angle = phase + circle * ( i + .32f * ( v.unit( 5, i ) - .5f ) ) / n;
			const V3 d = u * cosf( angle ) + w * ( .84f * sinf( angle ) );
			const float size = ( i & 1 ? .49f : .78f ) + .22f * v.unit( 2, i );
			const float pleat = .39f * v.unit( 3, i ) - .21f;
			const V3 p = centre + span * ( size * d + pleat * z );
			if ( !i )
				rim = p;
			const V3 tint = colour * ( .77f + .41f * v.unit( 4, i ) + .34f * d.z );
			mesh.vertices.push_back( paint( p, simd_normalize( d + z * .46f ), tint, false ) );
			const auto l = a + 2 + i, r = a + 2 + ( i + 1 ) % n;
			mesh.indices.insert( mesh.indices.end(), { a, l, r, a + 1, r, l } );
		}
		return rim;
	}

	// The exposed edge carries a single full-size, folded palmate blade.
	// The stalk end uses an actual corner of its parent cluster.
	template <class Paint> static void blade( Mesh& mesh, Paint paint, V3 seat, V3 across, V3 colour ) {
		const V3 down = .55f * left( across ) - .84f * up;
		const V3 face = simd_normalize( simd_cross( down, across ) );
		constexpr V2 lobes[]{ { 0, 0 },	 { 2, -7 }, { 5, -4 }, { 11, -10 }, { 10, -3 },
							  { 18, 0 }, { 10, 3 }, { 12, 9 }, { 5, 4 },	{ 2, 7 } };
		const auto start = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( seat + 7 * down + 1.9f * face, face, colour * 1.33f, false ) );
		for ( unsigned i = 0; i < 10; ++i ) {
			const auto q = lobes[i];
			const V3 p = seat + q.x * down + q.y * across + .022f * q.y * q.y * face;
			mesh.vertices.push_back( paint( p, simd_normalize( face + across * ( .05f * q.y ) ),
											colour * ( i & 1 ? 1.18f : .68f ), false ) );
			mesh.indices.insert( mesh.indices.end(), { start, start + 1 + i, start + 1 + ( i + 1 ) % 10 } );
		}
	}

	// Large flakes lift at one corner, attached to a triangular facet of
	// the lower bole. Grey-green skin breaks over the pale inner bark.
	template <class Paint>
	void scale( Mesh& mesh, Paint paint, V3 a, V3 b, V3 c, V3 normal, unsigned keyId ) const {
		const V3 u = b - a, v = c - a;
		const auto skin = key.part( 500 + keyId );
		const V3 rich = rind( normal ) * ( .56f + .23f * skin.unit( 1 ) );
		const V3 pale = V3{ .385f, .324f, .219f } * ( .84f + .25f * sun( normal ) );
		const V3 centre = a + .32f * u + .3f * v;
		const auto first = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( centre + normal * .91f, normal, rich, true ) );
		constexpr V2 rim[]{ { .06f, .15f }, { .38f, .04f }, { .74f, .11f },
							{ .49f, .39f }, { .21f, .53f }, { .07f, .68f } };
		for ( unsigned i = 0; i < 6; ++i ) {
			const float gap = i == 4 ? 1.53f : i == 3 ? .82f : -.17f;
			const V3 p = a + u * rim[i].x + v * rim[i].y + normal * gap;
			const V3 n = simd_normalize( normal + simd_normalize( p - centre ) * .49f );
			mesh.vertices.push_back( paint( p, n, i == 3 || i == 4 ? pale : rich * .85f, true ) );
			mesh.indices.insert( mesh.indices.end(), { first, first + 1 + i, first + 1 + ( i + 1 ) % 6 } );
		}
	}

	template <class Paint> void trunk( Mesh& mesh, Paint paint, bool near ) const {
		constexpr float level[]{ 0, 27, 76, 135, 212, 303, 401 };
		constexpr float radius[]{ 42, 30, 25, 24, 22, 19, 21 };
		const unsigned count = near ? 10 : 7;
		const auto first = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( V3{}, -up, rind( facing ) * .4f, true ) );
		std::array<V3, 10> last{}, row{};
		uint32_t prior = 0;
		for ( unsigned j = 0; j <= 6; j += near ? 1 : 2 ) {
			const float t = level[j] / 401.f;
			const V3 heart = fork * t + left( facing ) * ( 9 * t * ( 1 - t ) );
			const auto start = uint32_t( mesh.vertices.size() );
			for ( unsigned i = 0; i < count; ++i ) {
				const float a = circle * i / count + .062f * t;
				const V3 d = facing * cosf( a ) + left( facing ) * sinf( a );
				const float flute = ( i & 1 ? .83f : .93f ) + .07f * key.unit( 610, i );
				row[i] = heart + d * radius[j] * flute * ( .85f + .15f * age );
				const float shed = key.unit( 620 + j, i ) + .15f * ( 1 - age );
				const V3 tone = rind( d ) * ( shed > .68f ? 1.41f : .74f ) * ( j ? 1.f : .42f );
				mesh.vertices.push_back( paint( row[i], d, tone, true ) );
			}
			for ( unsigned i = 0; i < count; ++i ) {
				const auto next = ( i + 1 ) % count;
				if ( !j )
					mesh.indices.insert( mesh.indices.end(), { first, start + next, start + i } );
				else {
					const auto a = prior + i, b = prior + next, c = start + next, d = start + i;
					mesh.indices.insert( mesh.indices.end(), { a, b, c, a, c, d } );
					if ( near && i % 5 == j % 5 ) {
						const V3 n = simd_normalize( simd_cross( last[next] - last[i], row[next] - last[i] ) );
						scale( mesh, paint, last[i], last[next], row[next], n, j * 10 + i );
					}
				}
			}
			prior = start;
			last = row;
		}
		const auto tip = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( paint( fork + 6 * up, up, rind( facing ), true ) );
		for ( unsigned i = 0; i < count; ++i )
			mesh.indices.insert( mesh.indices.end(), { prior + i, prior + ( i + 1 ) % count, tip } );
	}

	template <class Paint> void timber( Mesh& mesh, int lod, Paint paint, const planting::Date& date ) const {
		const Crown leaves = crown( date );
		const bool near = lod == 0, far = lod >= 2;
		if ( far )
			branch( mesh, paint, V3{}, fork, 28, rind( facing ), 4 );
		else
			trunk( mesh, paint, near );
		for ( unsigned k = 0; k < 4; ++k ) {
			const auto limb = arm( k );
			const V3 dir = limb.dir, side = limb.bud.across, top = limb.bud.pivot;
			const V3 wood = rind( dir ), green = pigment( leaves, k, dir );
			if ( !( k & 1 ) )
				branch( mesh, paint, fork - up * 9, limb.joint, 17, wood, far ? 3 : near ? 5 : 4, far );
			if ( far ) {
				branch( mesh, paint, limb.joint, top, 11, wood, 3, true );
				const float lower = mass( leaves, k, 0, 4 ), upper = mass( leaves, k, 4, 3 );
				const V3 seat = limb.joint + .68f * ( top - limb.joint );
				if ( lower > 0 )
					cluster( mesh, paint, seat, dir + up, 105 * lower, 4, green, key.part( 701 + k ) );
				else
					branch( mesh, paint, seat, seat + 58 * side + 27 * dir + 19 * up, 4, wood, 3, true );
				if ( upper > 0 )
					cluster( mesh, paint, top, dir + up, 108 * upper, 5, green, key.part( 709 + k ) );
				else
					branch( mesh, paint, top, top + limb.bud.reach, 3, wood, 3, true );
				continue;
			}
			branch( mesh, paint, limb.joint, limb.turn, 12, wood, near ? 5 : 4 );
			branch( mesh, paint, limb.turn, top, 8.7f, wood * .85f, near ? 5 : 4 );
			for ( unsigned j = 0; j < 4; ++j ) {
				const auto v = key.part( 800 + k * 4 + j );
				const float sign = ( j + k ) & 1 ? 1.f : -1.f;
				const V3 tangent = sign * side;
				const V3 seat = j == 0 ? limb.joint + .36f * ( limb.turn - limb.joint )
									   : limb.turn + ( .08f + .305f * ( j - 1 ) ) * ( top - limb.turn );
				const V3 start = j == 3 ? top : seat;
				V3 end = start + tangent * ( 33 + 55 * v.unit( 1 ) ) + dir * ( 28 + 42 * v.unit( 2 ) ) +
						 up * ( 76 * v.unit( 3 ) - ( j == 3 ? 61.f : 16.f ) );
				end.xy *= std::min( 1.f, 202.f / std::max( simd_length( end.xy ), 1.f ) );
				branch( mesh, paint, start, end, j ? 3.7f : 5.3f, wood * .71f, 3, !near );
				if ( !j && k == autumn.wornLeader )
					continue;
				const V3 bud = start + .61f * ( end - start );
				const V3 spur = bud + up * ( 24 + 28 * v.unit( 8 ) ) - tangent * 31;
				if ( near )
					branch( mesh, paint, bud, spur, 2.3f, wood * .62f, 3, true );
				const float size = cohort( leaves, k, j );
				if ( !size )
					continue;
				const V3 tilt = dir + .57f * tangent + up * ( .38f + v.unit( 4 ) );
				const V3 tone = green * ( .73f + .47f * v.unit( 5 ) );
				const float scale = ( 48 + 15 * v.unit( 6 ) ) * size;
				const V3 edge = cluster( mesh, paint, end, tilt, scale, near ? 12 : 8, tone, v.part( 7 ) );
				if ( !near )
					continue;
				cluster( mesh, paint, spur, dir - .47f * tangent + .25f * up, .72f * scale, 10, tone * 1.19f,
						 v.part( 9 ) );
				cluster( mesh, paint, bud, tangent + .84f * up, .57f * scale, 8, tone * .78f, v.part( 10 ) );
				blade( mesh, paint, edge, tangent, tone * 1.28f );
			}
			if ( !near ) {
				const V3 tip = top + limb.bud.reach;
				branch( mesh, paint, top, tip, 2.5f, wood, 3, true );
				if ( const float size = mass( leaves, k, 4, 3 ) )
					cluster( mesh, paint, tip, dir + up, 39 * size, 10, green, key.part( 900 + k ) );
			}
		}
	}

	Mesh moving( const planting::Date& date ) const {
		const Crown leaves = crown( date );
		Mesh mesh;
		for ( unsigned k = 0; k < 4; ++k ) {
			const auto wind = [k]( V3 p, V3 n, V3 c, bool wood ) {
				return Vertex{ simd_make_float4( p, 34.f ),
							   simd_make_float4( n, wood ? .76f : .58f ),
							   simd_make_float4( c, 0 ),
							   { 0, 0, 0, float( k + 1 ) } };
			};
			const auto limb = arm( k );
			const auto& b = limb.bud;
			const V3 wood = rind( limb.dir ) * .74f;
			branch( mesh, wind, b.pivot, b.pivot + b.reach, 3, wood, 3 );
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto v = key.part( 950 + 3 * k + j );
				const V3 foot = b.pivot + ( .27f + .34f * j ) * b.reach;
				const V3 side = b.across * ( j == 0 ? 1.f : j == 1 ? -1.f : .24f );
				const V3 tip = foot + side * 28 + up * ( 12 + 10 * v.unit( 1 ) );
				branch( mesh, wind, foot, tip, 1.24f, wood, 3, true );
				if ( const float size = cohort( leaves, k, 4 + j ) ) {
					const V3 normal = limb.dir + side * .74f + up * .55f;
					cluster( mesh, wind, tip, normal, ( 22 + 5 * v.unit( 2 ) ) * size, 12,
							 pigment( leaves, k, limb.dir ) * ( .82f + .45f * v.unit( 3 ) ), v );
				}
			}
		}
		return mesh;
	}
};
Bud planeBud( unsigned k ) const {
	return Plane( traits() ).arm( k ).bud;
}
Mesh planeSprays( const planting::Date& date ) const {
	return Plane( traits() ).moving( date );
}

public:
template <class Paint>
void appendPlane( Mesh& out, int lod, Paint paint, const planting::Date& date = planting::story ) const {
	Plane( traits() ).timber( out, lod, paint, date );
}
