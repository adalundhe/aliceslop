// Included inside orra::applause, after hull and relativeEntry.
// Contact in actor centimetres. Each live mount is pinned to a forearm,
// independently of both the hand and the moving cuff. The centre and
// radial profile are fitted in bind space from ORR2, after the digit runs.
struct Mount {
	V3 origin{}, axis{};
	// A symmetry axis cannot encode axial spin. An authored seam on
	// the same bone follows material points without changing the shape.
	V3 seam{};
	bool present() const { return simd_length_squared( axis ) > .99f; }
	// The dome falls monotonically with radius. The same fitted profile
	// supplies point queries and interval bounds in the moving frame.
	static constexpr double width = double( 4.3f ) - double( 1.3f );
	static double cap( double r ) {
		const double u = std::clamp( ( r - 1.3f ) / width, 0., 1. );
		const double ramp = u * u * u * ( 10. + u * ( 6. * u - 15. ) );
		return 2.65f - .0146f * r * r + 2.50f * ( 1. - ramp );
	}
	static double rim( int arm ) { return arm ? 8.16f : 14.51f; }
	static double slope( double r ) {
		const double u = std::clamp( ( r - 1.3f ) / width, 0., 1. );
		return -2. * .0146f * r - 75. * u * u * ( 1. - u ) * ( 1. - u ) / width;
	}
	struct Section {
		double radial, front, back;
		double gap() const {
			const double face = std::max( front, back );
			if ( radial <= 0. || face <= 0. )
				return std::max( radial, face );
			return std::sqrt( radial * radial + face * face );
		}
	};
	// A lower bound when lo <= hi. Reverse both pairs for an upper bound.
	static Section section( int arm, double rLo, double rHi, double zLo, double zHi ) {
		if ( arm )
			return { rLo - rim( arm ), zLo - 6.61f, -3.10f - zHi };
		return { rLo - rim( arm ), zLo - std::max( double( .15f ), cap( rLo ) ), cap( rHi ) - 2.95f - zHi };
	}
	struct Surface {
		V3 armCm, outward;
	};
	// The fitted dome's clearance is axial. At a steep face, stepping
	// backwards by the cushion along the normal would put a mark inside.
	static Surface surface( V3 d, V3 n, int arm ) {
		const float z = simd_dot( d, n );
		const auto radial = d - n * z;
		const float r = simd_length( radial );
		const auto ray = impact::unitOr( radial, V3{} );
		const auto v = section( arm, r, r, z, z );
		const bool front = v.front >= v.back;
		const double face = front ? v.front : v.back;
		const float gradient = arm || ( front && cap( r ) <= .15f ) ? 0.f : float( slope( r ) );
		const auto axial = ( n - ray * gradient ) * ( front ? 1.f : -1.f );
		const auto outward = v.radial > 0 && face > 0 ? float( v.radial ) * ray + float( face ) * axial
							 : v.radial >= face		  ? ray
													  : axial;
		const bool side = v.radial >= face;
		const auto radius = side ? rim( arm ) : std::min( double( r ), rim( arm ) );
		const auto plane = section( arm, radius, radius, 0., 0. );
		const double height = side	  ? std::clamp( double( z ), plane.back, -plane.front )
							  : front ? -plane.front
									  : plane.back;
		return { ray * float( radius ) + n * float( height ), simd_normalize( outward ) };
	}
	float gap( V3 p, int arm ) const {
		if ( !present() )
			return 1.e6f;
		const V3 d = p - origin;
		const auto n = simd_normalize( axis );
		const double z = simd_dot( d, n ), r = simd_length( simd_cross( d, n ) );
		return float( section( arm, r, r, z, z ).gap() );
	}
};
// A rig sample in player-relative centimetres. The two arm clusters,
// carried trim and body keep separate bounds. A moving boot or a shoulder
// is never represented by an upright capsule at the control origin.
struct Receipt {
	enum Region : int { Free, Occupied, Edging, Head, Trunk, Legs, Count };
	static constexpr size_t capacity = 152;
	std::array<V4, capacity> sites{};
	std::array<uint8_t, capacity> parts{};
	std::array<unsigned, Count + 1> start{};
	// The old pose still participates in the sweep after damage. A disabled
	// piece can receive another hit but cannot actively defend the wearer.
	uint32_t unavailable = 0;
	uint8_t presentedSides = combat::Authority::both;
	combat::Authority authority() const { return { unavailable }; }
	bool usable( unsigned site ) const { return authority().usable( site ); }
	void put( Region group, V3 p, float radius, uint8_t part = 0 ) {
		auto& count = start[Count];
		if ( count >= capacity )
			throw std::logic_error( "Receiver site budget" );
		parts[count] = part;
		sites[count++] = simd_make_float4( p, radius );
		for ( int i = Count - 1; i > int( group ); --i )
			start[i] = count;
	}
	bool live() const { return start[Count] > 0; }
	// Mounted cuffs occupy the two addresses after the sampled body.
	// All incoming sweeps resolve the same first station to the same part.
	uint8_t part( unsigned station ) const {
		if ( station < capacity )
			return parts.at( station );
		if ( station > capacity + 1 )
			throw std::out_of_range( "Unknown receiving surface" );
		return uint8_t( anatomy::CuffL + station - capacity );
	}
	bool intercepts( uint32_t offered, uint32_t source, unsigned station ) const {
		return offered && offered == source && authority().covers( presentedSides, part( station ) );
	}
	void visit( const auto& add ) const {
		// Include explicit absence of a presented side even when the
		// state preceding this visit is zero. Preserve the old encoding
		// for the default two-sided offer and disabled-site snapshots.
		if ( unavailable )
			add( unavailable );
		if ( presentedSides != combat::Authority::both ) {
			static_assert( anatomy::Count < 32 );
			add( 0x80000000u | presentedSides );
		}
		for ( auto i : start )
			add( i );
		for ( unsigned j = 0; j < start[Count]; ++j ) {
			add( parts[j] );
			const auto s = sites[j];
			for ( float v : { s.x, s.y, s.z, s.w } )
				add( std::bit_cast<uint32_t>( v ) );
		}
	}
};
struct GloveSites {
	V3 left{}, right{}, leftTip{}, rightTip{};
	Mount near{}, far{};
	Receipt body{};
	// Root-relative height is a coordinate, including in a low or
	// inverted pose. Only an unloaded fixture can omit its mount data.
	bool posed = false;
	std::shared_ptr<const combat::ReceivingSkin> surface{};
	combat::ReceivingPose pose{};
	float facing = 0;
	bool live() const {
		if ( posed )
			return true;
		return simd_length_squared( left ) > 0.f && simd_length_squared( right ) > 0.f &&
			   simd_length_squared( leftTip ) > 0.f && simd_length_squared( rightTip ) > 0.f;
	}
	std::array<V3, 6> centres() const {
		return { left, .5f * ( left + leftTip ), leftTip, right, .5f * ( right + rightTip ), rightTip };
	}
	bool complete() const {
		const bool ready = near.present() && far.present() && body.live();
		if ( posed && !ready )
			throw std::logic_error( "Incomplete posed receiver" );
		return ready && live();
	}
};
struct CatchZone {
	Mount collar[2];
	std::array<V3, 6> hand;
	struct Bounds {
		V3 lo, hi;
		bool misses( V3 a, V3 b ) const {
			return simd_any( simd_min( a, b ) > hi ) || simd_any( simd_max( a, b ) < lo );
		}
	};
	std::array<Bounds, Receipt::Count> bounds;
	Receipt body{};
	void seat( const Receipt& sample, V3 root, float yaw ) {
		body.start = sample.start;
		body.parts = sample.parts;
		for ( int i = 0; i < Receipt::Count; ++i ) {
			auto& b = bounds[i];
			b.lo = V3{ 1.e6f, 1.e6f, 1.e6f };
			b.hi = -b.lo;
			for ( unsigned k = body.start[i]; k < body.start[i + 1]; ++k ) {
				V4 v = sample.sites[k];
				V3 p = root + local( v.xyz, yaw );
				body.sites[k] = simd_make_float4( p, v.w );
				b.lo = simd_min( b.lo, p - ( v.w + 2.f ) );
				b.hi = simd_max( b.hi, p + ( v.w + 2.f ) );
			}
		}
	}
	bool broad( V3 p, float allowance ) const {
		for ( const auto& c : collar )
			if ( simd_length_squared( p - c.origin ) < ( 16 + allowance ) * ( 16 + allowance ) )
				return true;
		for ( const auto& b : bounds )
			if ( !b.misses( p - allowance, p + allowance ) )
				return true;
		return false;
	}
	CatchZone( const GloveSites& g, V3 root, float yaw ) {
		seat( g.body, root, yaw );
		hand = g.centres();
		for ( auto& h : hand )
			h = root + local( h, yaw );
		for ( int i = 0; i < 2; ++i ) {
			auto& m = i ? g.far : g.near;
			collar[i] = { root + local( m.origin, yaw ), local( m.axis, yaw ) };
		}
	}
	// A gap is signed. Each receiving surface can move independently.
	float gap( V3 p ) const {
		float best = 1.e6f;
		for ( int i = 0; i < 2; ++i ) {
			if ( simd_length_squared( p - collar[i].origin ) < 32 * 32 )
				best = std::min( best, collar[i].gap( p, i ) );
			if ( simd_length_squared( p - hand[i * 3] ) > 38 * 38 )
				continue;
			constexpr float radius[6] = { 3.90f, 4.90f, 4.87f, 4.03f, 4.80f, 4.73f };
			for ( int k = 3 * i; k < 3 * i + 3; ++k )
				best = std::min( best, simd_distance( p, hand[k] ) - radius[k] );
		}
		return best;
	}
};
// The first crossing records both owners, not just a time. The
// response solver can re-evaluate the identical material station on the
// preceding tick for acceleration without resweeping either mesh.
struct Witness {
	unsigned station = 0;
	uint32_t point = 0;
	static constexpr unsigned equipment = Receipt::capacity;
};
struct ContactSkin {
	// One real vertex per occupied bind cell. Keep the original corrective,
	// width, tissue and flex controls. Contacts survive draw mesh retirement.
	std::vector<Vertex> samples[2];
	using Surfaces = std::array<combat::StrikingSkin, 2>;
	std::shared_ptr<const Surfaces> surface;
	using Envelopes = std::array<PalmBounds, 2>;
	std::shared_ptr<const Envelopes> envelopes;
	static constexpr float cellCm = 1.68f;

	// Retain exact indexed corners by hand. Repeated UVs may have
	// independent material coordinates even at the same rest position.
	void indexFaces( const Mesh& mesh, uint32_t start, uint32_t count ) {
		if ( !count || count % 3 || size_t( start ) + count > mesh.indices.size() )
			throw std::invalid_argument( "Invalid contact surface range" );
		auto result = std::make_shared<Surfaces>();
		const auto first = mesh.indices.begin() + start;
		const auto limits = std::minmax_element( first, first + count );
		const uint32_t base = *limits.first;
		if ( *limits.second >= mesh.vertices.size() )
			throw std::logic_error( "Contact vertex out of range" );
		std::vector<uint32_t> map( size_t( *limits.second ) - base + 1, UINT32_MAX );
		auto hand = []( const Vertex& v ) {
			const int n = int( v.uv.w ) - 1;
			return ( n >= 0 && n < 2 && !sectionCap( v.uv ) && v.uv.y >= 200.f &&
					 ( v.p.w == 39.f || v.p.w == 35.f ) )
					   ? n
					   : -1;
		};
		for ( uint32_t k = 0; k < count; k += 3 ) {
			const auto ids = first + k;
			const int n = hand( mesh.vertices[ids[0]] );
			if ( n < 0 || hand( mesh.vertices[ids[1]] ) != n || hand( mesh.vertices[ids[2]] ) != n )
				continue;
			auto& skin = ( *result )[n];
			combat::StrikingSkin::Face f{ {}, k };
			for ( int j = 0; j < 3; ++j ) {
				const unsigned id = ids[j];
				auto& slot = map[id - base];
				if ( slot == UINT32_MAX ) {
					slot = uint32_t( skin.points.size() );
					skin.points.push_back( mesh.vertices[id] );
				}
				f.v[j] = slot;
			}
			skin.faces.push_back( f );
		}
		for ( const auto& skin : *result )
			if ( skin.faces.empty() )
				throw std::logic_error( "No active contact faces" );
		auto fitted = std::make_shared<Envelopes>();
		for ( int n = 0; n < 2; ++n ) {
			auto& src = ( *result )[n];
			src.index.fit( src.faces, src );
			for ( const auto& group : src.index.clusters ) {
				const auto& node = src.index.nodes[group.top];
				( *fitted )[n].append( src, node.first, node.count );
			}
		}
		envelopes = std::move( fitted );
		surface = std::move( result );
	}
	void fit( const Mesh& mesh, uint32_t begin, uint32_t count ) {
		indexFaces( mesh, begin, count );
		for ( auto& v : samples )
			v.clear();
		::engine::core::FlatHashMap<uint64_t, unsigned> used;
		for ( uint32_t k = begin; k < begin + count; ++k ) {
			auto& v = mesh.vertices.at( mesh.indices.at( k ) );
			int n = int( v.uv.w ) - 1;
			if ( sectionCap( v.uv ) || n < 0 || n > 1 || v.uv.y < 200.f || ( v.p.w != 39.f && v.p.w != 35.f ) )
				continue;
			auto coord = []( float x ) { return uint64_t( uint16_t( int( floorf( x / cellCm ) ) ) ); };
			uint64_t key =
				( uint64_t( n ) << 48 ) | ( coord( v.p.x ) << 32 ) | ( coord( v.p.y ) << 16 ) | coord( v.p.z );
			if ( used.try_emplace( key, 0 ).second )
				samples[n].push_back( v );
		}
		for ( auto& v : samples )
			if ( v.size() < 2000 || v.size() > 42000 )
				throw std::runtime_error( "Unbound moving hand contact field" );
	}
	struct Palm {
		M4 frame;
		Fingers pose;
		BodyLoad load;
		V3 at( const Vertex& v, int n ) const { return project( frame, pose, load, v, n ); }
		static V3 project( const M4& frame, const Fingers& pose, const BodyLoad& load, const Vertex& v,
						   int n ) {
			auto p = foldPoint( v.p.xyz, v.n.xyz, v.uv, v.c.w, n, pose, false );
			p += palmLoad( p, p, n, load, pose, false );
			p = fingerPoint( p, v.uv, pose, false );
			return simd_mul( frame, simd_make_float4( p, 1.f ) ).xyz;
		}
	};
	// Solve relative motion of both endpoints. Only a coarse reject
	// uses bounds. A crossing in the interior of the tick still counts.
	static constexpr float cushion = .73f;
	static float shellGap( const Mount& a, const Mount& b, int k, V3 p, V3 q, float u ) {
		Mount m{ lerp( a.origin, b.origin, u ), impact::unitOr( lerp( a.axis, b.axis, u ), b.axis ) };
		return m.gap( lerp( p, q, u ), k );
	}
	// Absolute fractions of this one observed motion. A trial interval
	// can reject a crossing but only a point on the profile can win one.
	static float mountEntry( const Mount& s, const Mount& t, int arm, V3 a, V3 b, float skin, float first ) {
		if ( !s.present() || !t.present() || first <= 0.f )
			return 2.f;
		using D3 = simd_double3;
		auto wide = []( V3 v ) { return __builtin_convertvector( v, D3 ); };
		auto nearest2 = []( D3 p, D3 q ) {
			const D3 d = q - p;
			const double length2 = simd_length_squared( d );
			const double u = length2 ? std::clamp( -simd_dot( p, d ) / length2, 0., 1. ) : 0.;
			return simd_length_squared( p + u * d );
		};
		const D3 p = wide( a ) - wide( s.origin ), q = wide( b ) - wide( t.origin );
		const D3 x = wide( s.axis ), y = wide( t.axis );
		if ( !( skin >= 0.f && std::isfinite( skin ) && std::isfinite( first ) &&
				std::isfinite( simd_length_squared( p ) + simd_length_squared( q ) + simd_length_squared( x ) +
							   simd_length_squared( y ) ) ) )
			throw std::invalid_argument( "Invalid mount sweep" );
		const double radius = Mount::rim( arm ) + skin;
		const double height =
			( arm ? double( 6.61f ) : std::max( double( 2.65f ) + 2.50f, 2.95f - Mount::cap( radius ) ) ) +
			skin;
		if ( nearest2( p, q ) > radius * radius + height * height )
			return 2.f;
		if ( nearest2( x, y ) <= 1.e-10 )
			throw std::logic_error( "Discontinuous mount axis history" );
		// A fixed offset normal to the entire axis path has constant r and z.
		if ( simd_all( p == q ) &&
			 ( simd_all( x == y ) || ( simd_dot( p, x ) == 0. && simd_dot( p, y ) == 0. ) ) )
			return 2.f;
		struct Sample {
			double time;
			D3 d, axis, cross;
			double dot, length;
			double gap( int arm ) const {
				const double r = simd_length( cross );
				return Mount::section( arm, r, r, dot, dot ).gap();
			}
		};
		auto sample = [&]( double u ) {
			const D3 d = p + u * ( q - p ), axis = x + u * ( y - x );
			const double length = simd_length( axis );
			const D3 n = axis / length;
			return Sample{ u, d, n, simd_cross( d, n ), simd_dot( d, n ), length };
		};
		// Use a one-sided derivative for initial overlap and the closed
		// endpoint. A resting, tangent or departing pair has no impact.
		auto closing = [&]( const Sample& h ) {
			const D3 n = h.axis;
			const D3 dn = ( y - x - n * simd_dot( n, y - x ) ) / h.length;
			const D3 tangent = simd_cross( q - p, n ) + simd_cross( h.d, dn );
			const double r = simd_length( h.cross ), z = h.dot;
			const double dr = r ? simd_dot( h.cross, tangent ) / r : simd_length( tangent );
			const double dz = simd_dot( q - p, n ) + simd_dot( h.d, dn );
			const auto section = Mount::section( arm, r, r, z, z );
			const double dc = arm ? 0. : dr * Mount::slope( r );
			const double front = dz - ( !arm && Mount::cap( r ) > .15f ? dc : 0. );
			const double back = dc - dz;
			const auto rate = []( double a, double b, double da, double db ) {
				return a == b ? std::max( da, db ) : ( a > b ? da : db );
			};
			const double face = std::max( section.front, section.back );
			const double df = rate( section.front, section.back, front, back );
			if ( face > 0. && section.radial > 0. )
				return section.radial * dr + face * df < 0.;
			return rate( section.radial, face, dr, df ) < 0.;
		};
		const auto start = sample( 0. ), end = sample( std::min( 1.f, first ) );
		bool overlapped = start.gap( arm ) <= skin;
		if ( overlapped && closing( start ) )
			return 0.f;
		// A normalized affine axis departs from the chord of unit axes.
		// Bound both the change of interpolation weight and normalization.
		// Dot and cross of affine tracks have the additional chord error
		// -u(1-u) times the product of their endpoint differences.
		int remaining = 65536;
		auto visit = [&]( auto&& self, const Sample& l, const Sample& h, int depth ) -> float {
			if ( --remaining < 0 )
				throw std::runtime_error( "Unresolved mount sweep" );
			const D3 dd = h.d - l.d, dn = h.axis - l.axis;
			const double chord = simd_length( dn );
			const double warp = std::abs( h.length - l.length ) / std::min( h.length, l.length );
			const double arc =
				.25 * chord * ( chord + warp ) * std::max( simd_length( l.d ), simd_length( h.d ) );
			const double bend = arc + .25 * simd_length( simd_cross( dd, dn ) );
			const double rLo = std::max( 0., std::sqrt( nearest2( l.cross, h.cross ) ) - bend );
			const double rHi = std::max( simd_length( l.cross ), simd_length( h.cross ) ) + bend;
			const double bias = -.25 * simd_dot( dd, dn );
			const double zLo = std::min( l.dot, h.dot ) + std::min( 0., bias ) - arc;
			const double zHi = std::max( l.dot, h.dot ) + std::max( 0., bias ) + arc;
			const double lower = Mount::section( arm, rLo, rHi, zLo, zHi ).gap();
			if ( lower >= skin ) {
				if ( lower > skin || h.gap( arm ) > skin )
					overlapped = false;
				return 2.f;
			}
			if ( overlapped && Mount::section( arm, rHi, rLo, zHi, zLo ).gap() <= skin )
				return 2.f;
			// A separating initial overlap can leave and enter again.
			// Traverse in order and require a strictly interior witness.
			if ( depth == 0 ) {
				const double gap = h.gap( arm );
				if ( !overlapped && gap < skin )
					return float( h.time );
				if ( gap > skin )
					overlapped = false;
				return 2.f;
			}
			const auto middle = sample( .5 * ( l.time + h.time ) );
			const float early = self( self, l, middle, depth - 1 );
			return early <= 1.f ? early : self( self, middle, h, depth - 1 );
		};
		const float entry = visit( visit, start, end, 26 );
		if ( entry > 1.f && !overlapped && end.gap( arm ) == skin && closing( end ) )
			return float( end.time );
		return entry;
	}
	float sweep( int n, const Palm& before, const Palm& after, const CatchZone& old, const CatchZone& now,
				 Witness* witness = nullptr, const combat::ReceivingSkin* detailed = nullptr, float since = 0.f,
				 float until = 1.f ) const {
		if ( samples[n].empty() || old.body.start != now.body.start || !now.body.live() )
			throw std::logic_error( "Unbound receiving surfaces" );
		float first = 2.f;
		auto accept = [&]( float t, unsigned receiver, const Vertex& v ) {
			if ( t < since || t > until || t >= first )
				return;
			first = t;
			if ( witness )
				*witness = { receiver, uint32_t( &v - samples[n].data() ) };
		};
		auto swept = now.bounds;
		for ( int i = 0; i < Receipt::Count; ++i ) {
			swept[i].lo = simd_min( swept[i].lo, old.bounds[i].lo );
			swept[i].hi = simd_max( swept[i].hi, old.bounds[i].hi );
		}
		for ( const auto& v : samples[n] ) {
			if ( !canStrike( n, v.uv, after.pose ) )
				continue;
			V3 b = after.at( v, n );
			V3 a = before.at( v, n );
			// A large displacement can traverse a narrow arm with both
			// endpoints outside the old 48 cm endpoint test. Reject only
			// the swept interval. Equipment has independent bounds.
			bool near = false;
			for ( const auto& bounds : swept )
				near |= !bounds.misses( a, b );
			if ( !near ) {
				for ( int arm = 0; arm < 2; arm++ ) {
					V3 q0 = a - old.collar[arm].origin;
					V3 q1 = b - now.collar[arm].origin;
					near |= !simd_any( simd_min( q0, q1 ) > 18.f ) && !simd_any( simd_max( q0, q1 ) < -18.f );
				}
				if ( !near )
					continue;
			}
			for ( int i = 0; i < Receipt::Count; ++i ) {
				if ( swept[i].misses( a, b ) )
					continue;
				for ( unsigned j = now.body.start[i]; j < now.body.start[i + 1]; ++j ) {
					V4 p = old.body.sites[j], q = now.body.sites[j];
					const V3 offset = a - p.xyz;
					const auto site = now.body.parts[j];
					if ( detailed && detailed->index.regions.at( site ).count )
						continue;
					accept( impact::closingEntry( offset, b - q.xyz - offset,
												  p.w + ( detailed ? 0.f : cushion ), q.w - p.w ),
							j, v );
				}
			}
			if ( first <= 0.f )
				return 0.f;
			for ( int arm = 0; arm < 2; ++arm ) {
				if ( detailed )
					continue;
				const float t = mountEntry( old.collar[arm], now.collar[arm], arm, a, b, cushion, first );
				accept( t, Witness::equipment + arm, v );
				if ( first <= 0.f )
					return first;
			}
		}
		return first;
	}
	// The occupied volume can arrest the follow-through, but never pull
	// a hand toward a retreating player. Keep only the constrained
	// component of the current phase and release it with finite speed.
	float support( int n, const Palm& hand, const CatchZone& zone, V3 normal, float prior, float dt ) const {
		float offset = std::max( 0.f, prior - 1.28f * 120 * dt );
		for ( const auto& v : samples[n] ) {
			if ( !canStrike( n, v.uv, hand.pose ) )
				continue;
			V3 p = hand.at( v, n );
			if ( !zone.broad( p, offset + 7.f ) )
				continue;
			for ( int i = 0; i < Receipt::Count; ++i ) {
				if ( zone.bounds[i].misses( p, p + normal * ( offset + 6.f ) ) )
					continue;
				for ( unsigned j = zone.body.start[i]; j < zone.body.start[i + 1]; ++j ) {
					V4 s = zone.body.sites[j];
					auto w = p - s.xyz;
					const float dot = simd_dot( w, normal ), r = s.w + cushion;
					// Retain the incoming side of a thin moving edge.
					// Translation is only allowed along the incident axis.
					if ( simd_length_squared( w + normal * offset ) > r * r )
						continue;
					float span = r * r - simd_length_squared( w - normal * dot );
					if ( span > 0 )
						offset = std::max( offset, sqrtf( span ) - dot );
				}
			}
			for ( int k = 0; k < 2; ++k ) {
				const Mount& m = zone.collar[k];
				if ( simd_length_squared( p - m.origin ) > 38.f * 38.f )
					continue;
				for ( int j = 0; j < 6; ++j ) {
					float d = m.gap( p + offset * normal, k );
					float error = cushion - d;
					if ( error <= .002f )
						break;
					float response = ( m.gap( p + ( offset + .25f ) * normal, k ) - d ) * 4.f;
					offset += error / std::clamp( response, .48f, 1.f );
				}
			}
		}
		return std::clamp( offset, 0.f, prior + 5.f * 120 * dt );
	}
};
