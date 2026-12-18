// Euclidean distance from each loaded receiver site to the nearest
// drawn triangle (face, edge or corner). Count oriented crossings on
// each half ray independently. A gap between two fingers is outside,
// even when the two outermost crossings span the site.
struct GlanceSurface {
	struct Face {
		V3 a, b, c, norm;
	};
	struct Branch {
		V3 low, high;
		size_t first, last, left = 0, right = 0;
		float distance2( V3 p ) const { return simd_length_squared( p - simd_clamp( p, low, high ) ); }
		bool casts( V3 p ) const { return p.x >= low.x && p.x <= high.x && p.y >= low.y && p.y <= high.y; }
	};
	struct Probe {
		int above = 0, below = 0;
		float d2 = 1.e12f;
		V3 offset{};
		void nearPoint( V3 d ) {
			float q = simd_length_squared( d );
			if ( q < d2 ) {
				d2 = q;
				offset = d;
			}
		}
		void edge( V3 a, V3 b, V3 p ) {
			const V3 e = b - a;
			const float u = simd_dot( p - a, e ) / std::max( 1.e-16f, simd_length_squared( e ) );
			nearPoint( a + std::clamp( u, 0.f, 1.f ) * e - p );
		}
		void visit( const Face& f, V3 p, bool ray ) {
			const V3 a = f.a - p, b = f.b - p, c = f.c - p;
			const float plane = simd_dot( a, f.norm );
			if ( ray && fabsf( f.norm.z ) > 1.e-9f ) {
				const int sign = f.norm.z > 0 ? 1 : -1;
				const auto pass = [sign]( V3 u, V3 v ) {
					const float q = sign * ( u.x * v.y - u.y * v.x );
					if ( q != 0.f )
						return q > 0.f;
					// Exactly on a shared edge, let one triangle own it.
					return u.y == v.y ? sign * ( v.x - u.x ) > 0 : sign * ( v.y - u.y ) > 0;
				};
				if ( pass( a, b ) && pass( b, c ) && pass( c, a ) ) {
					if ( sign * plane > 0.f )
						above += sign;
					else
						below -= sign;
				}
			}
			const float n2 = simd_length_squared( f.norm );
			if ( plane * plane > d2 * n2 )
				return;
			if ( n2 > 1.e-16f && simd_dot( simd_cross( a, b ), f.norm ) >= 0 &&
				 simd_dot( simd_cross( b, c ), f.norm ) >= 0 && simd_dot( simd_cross( c, a ), f.norm ) >= 0 ) {
				nearPoint( ( plane / n2 ) * f.norm );
			} else {
				edge( f.a, f.b, p );
				edge( f.b, f.c, p );
				edge( f.c, f.a, p );
			}
		}
	};
	std::vector<Face> faces;
	std::vector<Branch> tree;
	size_t build( size_t first, size_t last ) {
		Branch node{ faces[first].a, faces[first].a, first, last };
		for ( size_t i = first; i < last; ++i ) {
			const auto& f = faces[i];
			node.low = simd_min( node.low, simd_min( f.a, simd_min( f.b, f.c ) ) );
			node.high = simd_max( node.high, simd_max( f.a, simd_max( f.b, f.c ) ) );
		}
		const size_t here = tree.size();
		tree.push_back( node );
		if ( last - first > 8 ) {
			const V3 d = node.high - node.low;
			const int axis = d.x >= d.y && d.x >= d.z ? 0 : d.y > d.z ? 1 : 2;
			const size_t mid = ( first + last ) / 2;
			std::nth_element( faces.begin() + first, faces.begin() + mid, faces.begin() + last,
							  [axis]( const Face& a, const Face& b ) {
								  return a.a[axis] + a.b[axis] + a.c[axis] < b.a[axis] + b.b[axis] + b.c[axis];
							  } );
			const size_t left = build( first, mid );
			const size_t right = build( mid, last );
			tree[here].left = left;
			tree[here].right = right;
		}
		return here;
	}
	void query( size_t k, V3 p, Probe& sample ) const {
		const auto& node = tree[k];
		const bool ray = node.casts( p );
		if ( !ray && node.distance2( p ) >= sample.d2 )
			return;
		if ( !node.left ) {
			for ( size_t j = node.first; j < node.last; ++j )
				sample.visit( faces[j], p, ray );
			return;
		}
		size_t a = node.left, b = node.right;
		if ( tree[a].distance2( p ) > tree[b].distance2( p ) )
			std::swap( a, b );
		query( a, p, sample );
		query( b, p, sample );
	}
	struct Witness {
		float distance = 1.e6f;
		V3 point{}, separate{};
		int inside = 0;
	};
	Witness closest( const std::vector<V3>& sites ) const {
		Witness w;
		for ( auto p : sites ) {
			const float budget = std::max( 0.f, w.distance );
			if ( tree.front().distance2( p ) > budget * budget )
				continue;
			Probe probe;
			// An earlier point bounds the positive search. The ray test still
			// runs for every possible interior. Recompute depth without a cap
			// for any contained point beyond the current exterior witness.
			const float limit = budget * budget;
			probe.d2 = limit;
			query( 0, p, probe );
			const bool in = probe.above * probe.below > 0;
			if ( probe.d2 == limit ) {
				if ( !in )
					continue;
				probe = Probe{};
				query( 0, p, probe );
			}
			w.inside += int( in );
			const float gap = ( in ? -1.f : 1.f ) * sqrtf( probe.d2 );
			if ( gap < w.distance ) {
				w.distance = gap;
				w.point = p;
				w.separate = fabsf( gap ) > 1.e-5f ? probe.offset / gap : V3{};
			}
		}
		return w;
	}
};

// Two opposing pads with a gap. Projection between the outermost
// crossings would incorrectly classify the first probe as penetrating.
inline void separatedFingers() {
	GlanceSurface g;
	for ( float centre : { -3.f, 3.f } ) {
		for ( int i = 0; i < 3; ++i ) {
			for ( float sign : { -1.f, 1.f } ) {
				V3 mid{ 0, 0, centre }, u{}, v{};
				mid[i] += sign;
				u[( i + 1 ) % 3] = 1;
				v[( i + 2 ) % 3] = sign;
				const V3 a = mid - u - v, b = mid + u - v;
				const V3 c = mid + u + v, d = mid - u + v;
				g.faces.push_back( { a, b, c, simd_cross( b - a, c - a ) } );
				g.faces.push_back( { a, c, d, simd_cross( c - a, d - a ) } );
			}
		}
	}
	g.build( 0, g.faces.size() );
	const auto gap = g.closest( { V3{} } );
	const auto inside = g.closest( { V3{ .25f, -.1f, -3.f } } );
	const auto edge = g.closest( { V3{ 1.4f, 1.3f, 3.f } } );
	require( gap.inside == 0 && fabsf( gap.distance - 2.f ) < 1.e-5f, "Gap counted as a solid" );
	require( inside.inside == 1 && fabsf( inside.distance + .75f ) < 1.e-5f, "Interior depth lost" );
	require( edge.inside == 0 && fabsf( edge.distance - .5f ) < 1.e-5f, "Edge distance lost" );
}

// Keep site selection independent of proximity. In particular, neither
// a glove nor the other cuff may satisfy the recorded cuff's check.
struct ReceiverGaps {
	float gloveL, gloveR, cuffL, cuffR, trim, scalp;
	constexpr float selected( unsigned site ) const {
		switch ( site ) {
			case anatomy::Head:
				return scalp;
			case anatomy::HandL:
				return gloveL;
			case anatomy::HandR:
				return gloveR;
			case anatomy::CuffL:
				return cuffL;
			case anatomy::CuffR:
				return cuffR;
			case anatomy::Carried:
				return trim;
			default:
				throw std::logic_error( "Unmeasured receiving surface" );
		}
	}
};
static_assert( [] {
	constexpr ReceiverGaps gaps{ 0, 1, 2, 3, 4, 5 };
	return gaps.selected( anatomy::HandL ) == 0 && gaps.selected( anatomy::HandR ) == 1 &&
		   gaps.selected( anatomy::CuffL ) == 2 && gaps.selected( anatomy::CuffR ) == 3 &&
		   gaps.selected( anatomy::Carried ) == 4 && gaps.selected( anatomy::Head ) == 5;
}() );

// At each corrected pose sample Nell's vertices against the indexed
// source palm triangles. This one-way check can miss edge crossings.
// It cannot determine which surface entered first during the sweep.
struct PalmMeasure {
	struct Entry {
		uint32_t actor = 0;
		int hand = -1;
		unsigned site = anatomy::Count;
		float fraction = 0.f;
	};
	Entry entry{};
	bool observed = false;
	int event = -1000, held = 0, receipts = 0;
	bool deflected = false;
	float closest[4]{ beyond, beyond, beyond, beyond };
	int at[4]{};
	float receiverGap[4]{ beyond, beyond, beyond, beyond };
	float directGap[3]{ beyond, beyond, beyond };
	float postGap[4]{ beyond, beyond, beyond, beyond };
	float scalpMin = beyond;

	float deepest = 1000.f, worst = 0.f, trim = 1000.f, gloves = 1000.f, release = -1000.f;
	static constexpr int count = 40;
	static constexpr float cell = 2.f;
	static constexpr float beyond = 10000.f;
	struct Site {
		V3 p;
		int layer;
		float lo = beyond;
	};
	void record( int tick, uint32_t actor, int hand, unsigned site, float fraction ) {
		require( deflected && actor && ( hand == 0 || hand == 1 ) && site < anatomy::Count && fraction >= 0.f &&
					 fraction <= 1.f,
				 "Invalid opposed receipt", tick );
		require( tick > event && ( !entry.actor || observed ), "Repeated or unmeasured receipt", tick );
		entry = { actor, hand, site, fraction };
		observed = false;
		event = tick;
	}
	bool wants( int tick ) const {
		const int age = tick - event;
		if ( deflected )
			return age >= 0 && age <= 12;
		return ( age >= -1 && age <= 12 ) || age == 15 || age == 18 || age == 21 || age == 24 || age == 30 ||
			   age == 36 || age == 48;
	}
	static int bin( float d ) { return std::clamp( int( floorf( d / cell ) ) + count / 2, 0, count - 1 ); }
	void inspect( const Procession& show, const Bounds& b, const Rig& rig, int tick ) {
		if ( !wants( tick ) )
			return;
		const int age = tick - event;
		require( !deflected || entry.actor, "Missing opposed receipt", tick );
		if ( deflected && age == 0 ) {
			require( !observed, "Reused opposed receipt", tick );
			require( std::count_if( show.visible.begin(), show.visible.end(),
									[&]( const Actor& actor ) { return actor.instance == entry.actor; } ) == 1,
					 "Missing or ambiguous opposing actor", tick );
		}
		for ( const auto& actor : show.visible ) {
			if ( actor.action != 21 || ( deflected && actor.instance != entry.actor ) )
				continue;
			const bool second = actor.phase > 1.f;
			const float phase = actor.phase - float( second );
			const int n = deflected ? entry.hand : int( actor.aim.caught[1] > actor.aim.caught[0] );
			if ( actor.aim.caught[n] <= 0 || actor.aim.turned[n] != deflected )
				continue;
			const auto kind = applause::stroke( n, second );
			const bool press = !deflected && kind == applause::Stroke::Press;
			if ( press && age > 0 && age < 24 && age != 3 && age % 6 != 0 )
				return;
			if ( !press && age > 24 )
				return;
			if ( age == 0 )
				receipts |= 1 << int( kind );
			const V3 direction = kind == applause::Stroke::Swipe   ? V3{ -.23f, -1, 0 }
								 : kind == applause::Stroke::Punch ? V3{ -1, .26f, 0 }
								 : press						   ? V3{ 0, 0, 1 }
																   : V3{ -.78f, .68f, .19f };
			const V3 axis = simd_normalize( direction );
			const V3 right = press ? applause::X : simd_normalize( simd_cross( applause::Z, axis ) );
			const V3 up = simd_cross( axis, right );
			const auto project = [&]( V3 p ) {
				return V3{ simd_dot( right, p ), simd_dot( up, p ), simd_dot( axis, p ) };
			};
			const V3 origin = rig.position - actor.pos;
			const auto body = [&]( V3 p ) {
				return applause::local( origin + applause::local( p, -rig.yaw ), actor.yaw );
			};
			const V3 crown = body( b.crown );
			const auto frame = applause::flight( n, phase, second, actor.aim );
			const auto pose = applause::articulate( actor.aim );
			const auto& mesh = show.mesh;
			const auto vertex = [&]( unsigned ordinal ) -> const Vertex& {
				return mesh.vertices.at( mesh.indices.at( ordinal ) );
			};
			const auto hand = [&]( const Vertex& v ) {
				auto p = foldPoint( v.p.xyz, v.n.xyz, v.uv, v.c.w, n, pose, false );
				p += palmLoad( p, p, n, actor.load, pose, false );
				p = fingerPoint( p, v.uv, pose, false );
				return project( pt( frame, p ) - crown );
			};
			if ( !press ) {
				GlanceSurface test;
				for ( unsigned k = actor.start; k < actor.start + actor.count; k += 3 ) {
					const auto& source = vertex( k );
					if ( int( source.uv.w ) != 1 + n )
						continue;
					const V3 a = hand( source ), d = hand( vertex( k + 1 ) ), e = hand( vertex( k + 2 ) );
					test.faces.push_back( { a, d, e, simd_cross( d - a, e - a ) } );
				}
				require( !test.faces.empty(), "Missing lateral receipt triangles", tick );
				test.build( 0, test.faces.size() );
				std::vector<V3> points;
				const auto sites = [&]( const std::vector<V3>& all ) {
					points.clear();
					points.reserve( all.size() );
					for ( auto q : all )
						points.push_back( project( body( q ) - crown ) );
					auto result = test.closest( points );
					require( std::isfinite( result.distance ) && result.distance < beyond, "No surface sample",
							 tick );
					return result;
				};
				const auto skin = sites( b.scalpSites );
				const auto left = sites( b.gloveSites[0] ), rightHand = sites( b.gloveSites[1] );
				const auto cuffL = sites( b.cuffSites[0] ), cuffR = sites( b.cuffSites[1] );
				const auto sleeve = sites( b.sleeveSites );
				const auto edge = sites( b.trimSites );
				const auto glove = left.distance < rightHand.distance ? left : rightHand;
				const auto rigid = cuffL.distance < cuffR.distance ? cuffL : cuffR;
				const auto cuff = sleeve.distance < rigid.distance ? sleeve : rigid;
				const ReceiverGaps gaps{ left.distance,	 rightHand.distance, cuffL.distance,
										 cuffR.distance, edge.distance,		 skin.distance };
				// In the passive run the first contact is visible one step before perception.
				// Measure the named surface here. A later approach by either arm is diagnostic only.
				if ( !deflected && age == -1 ) {
					const auto& hits = show.incoming();
					require( hits.valid() && hits.count == 1, "Missing or ambiguous direct contact", tick );
					const auto& hit = hits.records[0];
					require( hit.source == actor.instance && hit.recipient == impact::nell && !hit.guarded &&
								 hit.shape.delivery == impact::Delivery::Contact,
							 "Wrong direct contact", tick );
					require( int( kind ) < 3 && directGap[int( kind )] == beyond, "Repeated direct contact",
							 tick );
					directGap[int( kind )] = gaps.selected( hit.site.part );
					std::printf( "Direct %d tick %d site %u fraction %.6f gap %.4f cm\n", int( kind ), tick,
								 unsigned( hit.site.part ), hit.contact.fraction, directGap[int( kind )] );
					require( directGap[int( kind )] < 2.f, "Missed the registered receiving surface", tick );
				}
				const float selected = deflected ? gaps.selected( entry.site )
												 : std::min( { cuff.distance, glove.distance, edge.distance } );
				receiverGap[int( kind )] = std::min( receiverGap[int( kind )], selected );
				if ( deflected && age == 0 ) {
					observed = true;
					postGap[int( kind )] = selected;
				}
				scalpMin = std::min( scalpMin, skin.distance );
				const auto actorSpace = [&]( V3 u ) { return u.x * right + u.y * up + u.z * axis; };
				const auto worstSite = skin.distance < glove.distance ? skin : glove;
				const auto t = worstSite.distance < edge.distance ? worstSite : edge;
				const auto witness = t.distance < cuff.distance ? t : cuff;
				if ( witness.distance < closest[int( kind )] ) {
					closest[int( kind )] = witness.distance;
					at[int( kind )] = tick;
				}
				const auto pt =
					actorSpace( witness.point ) + crown - simd_make_float3( actor.aim.mark[n], 0.f );
				const auto unstick = actorSpace( witness.separate );
				std::printf( "Palm %d tick %d age %d actor %u hand %d ", int( kind ), tick, age,
							 unsigned( actor.instance ), n );
				if ( deflected )
					std::printf( "entry fraction %.6f site %u post gap %.3f cm ", entry.fraction, entry.site,
								 selected );
				std::printf(
					"signed sample cm scalp %.3f glove L/R %.3f/%.3f rigid cuff L/R %.3f/%.3f sleeve %.3f "
					"trim %.3f inside %d/%d/%d/%d/%d/%d/%d deepest (%.2f,%.2f,%.2f) retreat (%.3f,%.3f,%.3f)\n",
					skin.distance, gaps.gloveL, gaps.gloveR, gaps.cuffL, gaps.cuffR, sleeve.distance, gaps.trim,
					skin.inside, left.inside, rightHand.inside, cuffL.inside, cuffR.inside, sleeve.inside,
					edge.inside, pt.x, pt.y, pt.z, unstick.x, unstick.y, unstick.z );
				if ( deflected )
					require( anatomy::carried( entry.site ), "Returned against a bare hand", tick );
				return;
			}
			std::array<std::vector<Site>, count * count> bins;
			auto site = [&]( V3 q, int layer ) {
				const V3 p = project( body( q ) - crown );
				if ( std::abs( p.x ) < count * cell * .5f && std::abs( p.y ) < count * cell * .5f )
					bins[bin( p.x ) + count * bin( p.y )].push_back( { p, layer } );
			};
			site( b.crown, 0 );
			for ( auto q : b.scalpSites )
				site( q, 1 );
			for ( int side = 0; side < 2; ++side ) {
				for ( auto q : b.gloveSites[side] )
					site( q, 2 );
				for ( auto q : b.cuffSites[side] )
					site( q, 2 );
			}
			for ( auto q : b.sleeveSites )
				site( q, 2 );
			for ( auto q : b.trimSites )
				site( q, 3 );
			for ( unsigned k = actor.start; k < actor.start + actor.count; k += 3 ) {
				const auto& source = vertex( k );
				if ( int( source.uv.w ) != 1 + n )
					continue;
				const V3 a = hand( source ), d = hand( vertex( k + 1 ) ), e = hand( vertex( k + 2 ) );
				const auto small = simd_min( a, simd_min( d, e ) );
				const auto large = simd_max( a, simd_max( d, e ) );
				if ( small.x >= 40 || small.y >= 40 || large.x <= -40 || large.y <= -40 )
					continue;
				const V3 normal = simd_cross( d - a, e - a );
				if ( std::abs( normal.z ) < 1.e-7f )
					continue;
				const auto along = []( V3 u, V3 v, V3 q ) {
					return ( v.x - u.x ) * ( q.y - u.y ) - ( v.y - u.y ) * ( q.x - u.x );
				};
				const float facing = normal.z < 0.f ? -1.f : 1.f;
				for ( int y = bin( small.y ); y <= bin( large.y ); ++y ) {
					for ( int x = bin( small.x ); x <= bin( large.x ); ++x ) {
						for ( auto& s : bins[x + count * y] ) {
							if ( s.p.x < small.x || s.p.x > large.x || s.p.y < small.y || s.p.y > large.y )
								continue;
							if ( facing * along( a, d, s.p ) < -1.e-6f ||
								 facing * along( d, e, s.p ) < -1.e-6f ||
								 facing * along( e, a, s.p ) < -1.e-6f )
								continue;
							const float gap = simd_dot( normal, a - s.p ) / normal.z;
							s.lo = std::min( s.lo, gap );
						}
					}
				}
			}
			std::array<float, 4> margin{ beyond, beyond, beyond, beyond };
			for ( const auto& row : bins ) {
				for ( const auto& s : row ) {
					if ( s.lo == beyond )
						continue;
					margin[s.layer] = std::min( margin[s.layer], s.lo );
				}
			}
			std::printf( "Palm %d tick %d age %d signed projection cm crown %.3f scalp %.3f glove %.3f trim "
						 "%.3f lift %.3f\n",
						 int( kind ), tick, age, margin[0], margin[1], margin[2], margin[3],
						 actor.aim.pressLift );
			if ( age >= 3 && age <= 36 ) {
				++held;
				worst = std::max( worst, margin[0] );
				deepest = std::min( deepest, margin[1] );
				gloves = std::min( gloves, margin[2] );
				trim = std::min( trim, margin[3] );
			}
			if ( age == 48 )
				release = margin[0];
			return;
		}
		require( !deflected || age != 0, "Source hand did not receive the return", tick );
	}
	void finish() const {
		for ( unsigned i = 0; i < ( deflected ? 4u : 3u ); ++i )
			std::printf( "%s %u closest %.4f cm at %d\n", deflected ? "Parry" : "Strike", i, closest[i],
						 at[i] );
		std::printf( "Reception cm %.4f %.4f %.4f %.4f. Head %.4f\n", receiverGap[0], receiverGap[1],
					 receiverGap[2], receiverGap[3], scalpMin );
		if ( deflected ) {
			require( observed, "Missing corrected contact pose", event );
			std::printf( "Selected post-correction gaps at age zero cm %.4f %.4f %.4f %.4f\n", postGap[0],
						 postGap[1], postGap[2], postGap[3] );
		}
		require( receipts == 15, "Lost strike or return geometry" );
		for ( unsigned i = 0; i < ( deflected ? 4u : 3u ); ++i ) {
			require( closest[i] >= -.025f, "Overlap on actual moving arm or scalp", at[i] );
			if ( deflected )
				require( receiverGap[i] < 2.f, "No physical reception by the arm", at[i] );
			else
				require( directGap[i] < beyond, "Missing first receiving surface", at[i] );
		}
		if ( deflected )
			require( scalpMin > 2.f, "A return landed on the scalp" );
		if ( deflected )
			return;

		std::printf( "Palm measured calls %x samples %d scalp min %.3f crown max %.3f glove min %.3f trim min "
					 "%.3f release %.3f cm\n",
					 receipts, held, deepest, worst, gloves, trim, release );
		require( receipts == 15 && held == 7, "Incomplete indexed palm measurements" );
		require( deepest > -.35f && worst < 3.25f, "Pressure failed over the moving crown" );
		require( gloves > -.25f && trim > -.25f, "Palm cut through the raised glove or edging" );
		require( release > 7.f, "Loaded hand failed to peel away" );
	}
};
