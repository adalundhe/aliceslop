// Project the live sparse pose and independently intersect the actual
// two material surfaces in cuts which follow the moving corners.
struct LipWitness {
	const Nell& nell;
	LipContact::Fit fit;
	const Vertex* corner[2][2]{};
	V3 last[2]{}, motion[2]{};
	float worst = 100, open = 0, stepMm = 0, jitterMm = 0, brush = 0, draw = 0;

	explicit LipWitness( const Nell& model ) : nell( model ) {
		float best[2][2]{};
		for ( const auto& v : nell.mesh.vertices ) {
			fit.offer( v );
			if ( v.p.w != 13 || v.uv.w != 4 )
				continue;
			// Check the corners independently, outside the contact fit.
			float y = std::abs( v.p.y );
			if ( std::abs( y - 1.9f ) > .035f )
				continue;
			int side = v.p.y < 0, top = v.p.z > 148.8125f;
			float error = std::abs( v.p.z - ( top ? 148.87f : 148.755f ) ) + .7f * std::abs( y - 1.9f );
			if ( !corner[side][top] || error < best[side][top] ) {
				best[side][top] = error;
				corner[side][top] = &v;
			}
		}
		for ( const auto& pair : corner )
			require( pair[0] && pair[1], "Lip corner missing" );
		for ( const auto& pair : fit.site )
			require( pair[0] && pair[1], "Lip edge missing" );
		auto broken = fit;
		broken.site[LipContact::count / 2][1] = nullptr;
		LipContact probe;
		bool rejected = false;
		try {
			probe.bind( broken, model, 1, []( const Vertex& v, unsigned ) { return v.p.xyz; } );
		} catch ( const std::runtime_error& ) {
			rejected = true;
		}
		require( rejected && !probe.ready( 1 ), "Missing upper lip accepted" );
	}
	V3 local( const Vertex& v, const FacePose& pose, int t ) const {
		auto delta =
			v.uv.z < 0 ? V3{}
					   : quietDelta(
							 listeningKey( t ),
							 [&]( int i ) { return nell.samples.at( i * nell.stride + unsigned( v.uv.z ) ); } );
		auto range = nell.faceMap.at( size_t( &v - nell.mesh.vertices.data() ) );
		V3 unused{};
		return flexSite( pose, range, nell.fields.data(), v.p.xyz, delta, false, unused );
	}
	void delivery( const LipContact& lip ) const {
		Registry world;
		auto player = world.create();
		SeatMargins::Services service{ lip };
		auto plan = player.send( SeatMargins{ {}, 0 } );
		auto run = [&]() { return plan.run( Context<SeatMargins::Services>{ world, service } ); };
		auto empty = run();
		require( !empty && std::get<Delivery>( empty.error() ) == Delivery::Unhandled,
				 "Missing contact mistaken for zero pressure" );
		attachFacialContact( world, player );
		auto quiet = run();
		require( bool( quiet ), "Neutral contact was rejected" );
		for ( auto unit : quiet.value().channel )
			require( simd_length_squared( unit ) == 0, "Resting take was overwritten" );
		auto check = [&]( const LipContact& resource, SeatMargins msg, SeatMargins::Error error ) {
			SeatMargins::Services with{ resource };
			const auto reply = player.send( msg ).run( Context<SeatMargins::Services>{ world, with } );
			require( !reply && std::get<SeatMargins::Error>( reply.error() ) == error,
					 "Invalid contact silently accepted" );
		};
		check( LipContact{}, {}, SeatMargins::Error::MissingFit );
		check( lip, { {}, ListeningTicks }, SeatMargins::Error::MissingSample );
		FacePose invalid{};
		invalid.channel[0].z = NAN;
		check( lip, { invalid, 0 }, SeatMargins::Error::InvalidLoad );
		FacePose active{};
		active.channel[0].z = .71f;
		active.channel[8].w = .64f;
		auto pressure = player.send( SeatMargins{ active, 0 } );
		const auto a = pressure.run( Context<SeatMargins::Services>{ world, service } );
		const auto b = pressure.run( Context<SeatMargins::Services>{ world, service } );
		require( a && b, "Fresh compression rejected" );
		float distance = 0;
		for ( int i = 0; i < FaceChannels; ++i ) {
			float value = facialWeight( a.value(), i );
			require( value == facialWeight( b.value(), i ), "Delivery changed a press" );
			if ( i < ContactLead )
				require( value == facialWeight( active, i ), "Delivery discarded a muscle" );
			else
				distance += std::abs( value );
		}
		require( distance > 1.f, "Active contact mistaken for zero pressure" );
		world.destroy( player );
		auto stale = run();
		require( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale,
				 "Stale contact mistaken for zero pressure" );
	}

	// Independently compare both wet curves at overlapping depths, including
	// upper and lower skin beyond the vermilion. A vertical comparison alone
	// can miss a deep pocket or report a valid overbite as a penetration.
	void press( const FacePose& pose, int t ) const {
		struct Segment {
			V2 a, b;
			float at( float x ) const { return std::lerp( a.y, b.y, ( x - a.x ) / ( b.x - a.x ) ); }
		};
		struct Cut {
			float y;
			V2 n;
			std::vector<Segment> side[2];
		};
		std::array<Cut, 2 * LipContact::count - 1> cuts{};
		auto across = [&]( int i ) {
			auto p = fit.site[i];
			return 5.f * ( local( *p[0], pose, t ).y + local( *p[1], pose, t ).y );
		};
		for ( int k = 0; k < int( cuts.size() ); ++k ) {
			auto& cut = cuts[k];
			cut.y = .5f * ( across( k / 2 ) + across( ( k + 1 ) / 2 ) );
			auto n = PadSite::section( .5f * k - PadSite::radius ).normal;
			cut.n = V2{ n.x, n.z };
			require( !k || cut.y > cuts[k - 1].y, "Folded or reversed lip samples", t );
		}
		const auto& m = nell.mesh;
		for ( size_t first = 0; first < m.indices.size(); first += 3 ) {
			const auto& v = m.vertices[m.indices[first]];
			if ( ( v.p.w != 11 && v.p.w != 13 ) || v.uv.w != 4 || v.p.x < 7.f || v.p.z < 148.15f ||
				 v.p.z > 149.7f || std::abs( v.p.y ) > 2.3f )
				continue;
			V3 p[3];
			float h[3], low = 100, high = -100;
			bool use = true;
			for ( int i = 0; i < 3; ++i ) {
				const auto& point = m.vertices[m.indices[first + i]];
				auto row = PadSite::section( 10.f * point.p.y );
				h[i] = 10.f * ( point.p.z - 148.8f ) - row.mid();
				if ( std::abs( h[i] ) > 2.57f || point.p.x < 7.1f || point.p.x > 8.9f ) {
					use = false;
					break;
				}
				p[i] = 10.f * ( local( point, pose, t ) - V3{ 0, 0, 148.8f } );
				low = std::min( low, float( p[i].y ) );
				high = std::max( high, float( p[i].y ) );
			}
			if ( !use )
				continue;
			auto it = std::lower_bound( cuts.begin(), cuts.end(), low,
										[]( const Cut& c, float y ) { return c.y < y; } );
			for ( ; it != cuts.end() && it->y < high; ++it ) {
				V2 uv[2];
				float height[2];
				int k = 0;
				for ( int i = 0; i < 3; ++i ) {
					int j = ( i + 1 ) % 3;
					if ( ( p[i].y > it->y ) == ( p[j].y > it->y ) )
						continue;
					float f = ( it->y - p[i].y ) / ( p[j].y - p[i].y );
					auto a = p[i] + ( p[j] - p[i] ) * f;
					uv[k] = V2{ a.x * it->n.y - a.z * it->n.x, a.x * it->n.x + a.z * it->n.y };
					height[k++] = std::lerp( h[i], h[j], f );
				}
				require( k == 2, "Missing posed mouth contour", t );
				if ( height[0] * height[1] <= 0 || std::abs( uv[0].x - uv[1].x ) < 1.e-5f )
					continue;
				if ( uv[0].x > uv[1].x )
					std::swap( uv[0], uv[1] );
				it->side[height[0] > 0].push_back( { uv[0], uv[1] } );
			}
		}
		float least = 9, greatest = 0;
		for ( const auto& cut : cuts ) {
			float nearest = 9;
			for ( const auto& top : cut.side[1] )
				for ( const auto& bottom : cut.side[0] ) {
					float lo = std::max( top.a.x, bottom.a.x ), hi = std::min( top.b.x, bottom.b.x );
					if ( lo <= hi )
						nearest = std::min(
							{ nearest, top.at( lo ) - bottom.at( lo ), top.at( hi ) - bottom.at( hi ) } );
				}
			least = std::min( least, nearest );
			greatest = std::max( greatest, nearest );
		}
		std::printf( "Lip sections at %d: %zu moving cuts, %.4f..%.4f mm\n", t, cuts.size(), least, greatest );
		require( least > -.002f && greatest < .68f, "Surface fold or open lateral pocket", t );
	}

	void check( const FacePose& pose, int t ) {
		auto gap = [&]( int i, const FacePose& p ) {
			const auto& pair = fit.site[i];
			V3 n = PadSite::section( i - PadSite::radius ).normal;
			return 10.f * simd_dot( n, local( *pair[1], p, t ) - local( *pair[0], p, t ) );
		};
		for ( int i = 0; i < LipContact::count; ++i ) {
			float mm = gap( i, pose );
			require( mm >= -.002f && mm < 5.f, "Crossed or detached oblique lip edge", t );
			worst = std::min( worst, mm );
			open = std::max( open, mm );
		}
		auto centre = [&]( const FacePose& p ) {
			constexpr int k = LipContact::count / 2;
			return .5f * ( gap( k - 1, p ) + gap( k, p ) );
		};
		const bool sweeping = t >= 996 && t <= 1098;
		if ( sweeping )
			brush = std::max( brush, centre( pose ) );
		if ( t == 1050 ) {
			press( pose, t );
			auto missing = pose;
			for ( int k = ContactLead / 4; k < FaceChannels / 4; ++k )
				missing.channel[k] = V4{};
			require( centre( missing ) < -.18f && gap( 5, missing ) > gap( 5, pose ) + .35f,
					 "Missing pad response went undetected", t );
			missing = pose;
			missing.channel[8].w = 0;
			require( centre( missing ) > centre( pose ) + .08f, "Central lip pad unused", t );
		}
		if ( t == 900 || t == 1160 )
			require( centre( pose ) > .38f, "Nervous closure failed to open either side", t );
		V3 offset[2]{};
		for ( int i = 0; i < 2; ++i ) {
			for ( auto* v : corner[i] )
				offset[i] += 5.f * ( local( *v, pose, t ) - local( *v, {}, t ) );
			auto v = offset[i] - last[i];
			stepMm = std::max( stepMm, simd_length( v ) );
			jitterMm = std::max( jitterMm, simd_distance( motion[i], v ) );
			motion[i] = v;
			last[i] = offset[i];
			if ( sweeping )
				require( offset[i].z < -.08f, "Upturned corner during nervous brush", t );
		}
		draw = std::max( draw, std::abs( offset[0].z - offset[1].z ) );
	}
	void finish() const {
		std::printf( "Lip profile mm %.4f..%.3f, brush max %.3f, corner difference %.3f, "
					 "step %.4f, second difference %.4f\n",
					 worst, open, brush, draw, stepMm, jitterMm );
		require( open > 1.8f && brush < .13f && draw > .36f, "Inexpressive or unsealed watch" );
		require( stepMm < .14f && jitterMm < .031f, "Corner discontinuity" );
	}
};
