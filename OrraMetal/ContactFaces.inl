combat::ContactWindow chart( const combat::SurfaceIndex::Cluster& group, V3 root, const GloveSites& g ) const {
	const auto& wearer = *g.surface;
	const auto [low, high] = wearer.clusterBounds( group, g.pose );
	const float angle = yaw - g.facing;
	const float c = cosf( angle ), s = sinf( angle );
	const auto abs = simd_max( simd_abs( low ), simd_abs( high ) );
	// Interval arithmetic also covers cancellation between root and
	// local chart transform. Only the envelope receives the error pad.
	const V3 error = 16.f * std::numeric_limits<float>::epsilon() *
					 ( simd_abs( root ) + V3{ abs.x + abs.y, abs.x + abs.y, abs.z } + 1.f );
	const auto x0 = V3{ c * low.x, -s * low.x, low.z }, x1 = V3{ c * high.x, -s * high.x, high.z };
	const auto y0 = V3{ s * low.y, c * low.y, 0 }, y1 = V3{ s * high.y, c * high.y, 0 };
	return combat::ContactWindow{ root + ( simd_min( x0, x1 ) + simd_min( y0, y1 ) ) - error,
								  root + ( simd_max( x0, x1 ) + simd_max( y0, y1 ) ) + error };
}
// Narrow phase for fitted moving meshes. Both ends of a pose are in
// the same locked local frame as the pursuit. Only the winning indexed
// features are converted to world space or granted gameplay authority.
static unsigned stationFor( uint8_t site, V3 target, float u, const CatchZone& first, const CatchZone& last ) {
	if ( site == anatomy::CuffL || site == anatomy::CuffR )
		return Witness::equipment + ( site == anatomy::CuffR );
	unsigned chosen = Witness::equipment;
	float best = std::numeric_limits<float>::infinity();
	for ( unsigned i = 0; i < last.body.start[Receipt::Count]; ++i ) {
		if ( last.body.parts[i] != site )
			continue;
		const V3 at = lerp( first.body.sites[i].xyz, last.body.sites[i].xyz, u );
		const float d = simd_length_squared( target - at );
		if ( d < best ) {
			chosen = i;
			best = d;
		}
	}
	if ( chosen == Witness::equipment )
		throw std::logic_error( "No receiving station for indexed contact" );
	return chosen;
}
float firstSurface( int n, const ContactSkin::Palm& low, const ContactSkin::Palm& high, V3 root0, V3 root1,
					const GloveSites& prior, const GloveSites& next, const CatchZone& from, const CatchZone& to,
					const combat::StrikingSkin& source, const PalmBounds& palmBounds, float since, float until,
					float through, Touch& tap ) {
	const auto& wearer = *next.surface;
	const auto pose = [&]( uint32_t k, V3 root, float heading, const combat::ReceivingPose& state ) {
		return root + local( wearer.at( k, state ), yaw - heading );
	};
	const auto pair = sweep.first(
		source, wearer, since, std::min( through, until ),
		[&]( const auto& group ) { return palmBounds.bounds( group.ordinal, n, low, high ); },
		[&]( const auto& group ) {
			combat::MovingBounds box;
			box.from = chart( group, root0, prior );
			box.to = chart( group, root1, next );
			return box;
		},
		[&]( const Vertex& v ) { return combat::VertexMotion{ low.at( v, n ), high.at( v, n ) }; },
		[&]( uint32_t k ) {
			return combat::VertexMotion{ pose( k, root0, prior.facing, prior.pose ),
										 pose( k, root1, next.facing, next.pose ) };
		},
		[&]( const auto& f ) {
			for ( auto id : f.v )
				if ( !canStrike( n, source.points[id].uv, high.pose ) )
					return false;
			return true;
		} );
	if ( !pair.arrived() || pair.hit.fraction >= through )
		return through;
	const auto& a = source.faces[pair.sending];
	const auto& b = wearer.faces[pair.receiving];
	const auto& hit = pair.hit;
	const auto x = combat::weighted( sweep.sourcePose( a ), hit.source );
	const auto y = combat::weighted( sweep.targetPose( b ), hit.target );
	const V3 point = lerp( y.from, y.to, hit.fraction );
	tap.time = hit.fraction;
	tap.pair = pair;
	tap.index = { stationFor( b.site, point, tap.time, from, to ), a.first };
	auto axes = [&]( V3 p ) { return local( p, -yaw ); };
	tap.before = axes( x.from );
	tap.now = axes( x.to );
	auto& material = tap.material;
	material.targetCorner = b.first;
	material.site = b.site;
	material.inward = axes( hit.normal );
	material.relative = { axes( x.from - y.from ), axes( x.to - y.to ) };
	V3 sample[3], normal[3], back[3];
	int dominant = 0;
	for ( int j = 0; j < 3; ++j ) {
		const auto& v = source.points[a.v[j]];
		sample[j] = v.p.xyz;
		normal[j] = v.n.xyz;
		back[j] = wearer.bind( b.v[j] );
		if ( hit.source[j] > hit.source[dominant] )
			dominant = j;
	}
	material.bindCm = combat::combine( back, hit.target );
	// The first submitted corner owns the flat recipient tag. Its bind
	// point and local deformation still vary over the whole face.
	tap.sourceSite = applause::part( source.points[a.v[0]] );
	tap.source = source.points[a.v[dominant]];
	tap.source.p.xyz = combat::combine( sample, hit.source );
	tap.source.n.xyz = impact::unitOr( combat::combine( normal, hit.source ), normal[dominant] );
	const auto chart = combat::faceChart( sample, sweep.sourcePose( a ), hit.fraction, [&] {
		return impact::inverseChart( tap.source.p.xyz, [&]( V3 p ) {
			V3 at[3];
			for ( int j = 0; j < 3; ++j ) {
				auto v = source.points[a.v[j]];
				v.p.xyz += p - tap.source.p.xyz;
				at[j] = lerp( low.at( v, n ), high.at( v, n ), hit.fraction );
			}
			return combat::combine( at, hit.source );
		} );
	} );
	// Source poses are in the attacker's axes. Rotate the differential,
	// never a translated world position, when mapping a world velocity.
	simd_float3x3 toLocal = matrix_identity_float3x3;
	for ( auto& axis : toLocal.columns )
		axis = local( axis, yaw );
	tap.toBind = simd_mul( chart, toLocal );
	if ( previousSurface.phase > 0 && previousSurface.phase < last ) {
		const auto& s = previousSurface;
		ContactSkin::Palm early{ flight( n, s.phase, second, s.posture ), articulate( s.posture ), s.load };
		for ( int j = 0; j < 3; ++j ) {
			sample[j] = early.at( source.points[a.v[j]], n );
			back[j] = pose( b.v[j], s.root, s.heading, s.pose );
		}
		tap.earlier = axes( combat::combine( sample, hit.source ) );
		material.earlier = tap.earlier - axes( combat::combine( back, hit.target ) );
		tap.continuous = true;
	}
	return hit.fraction;
}

// A proved pair is independent of the coarse stations. Resolve only the
// occupied depth on the incoming side. The pose may slip or separate.
// Re-evaluate both surfaces after folding, flexure and travel arrest.
struct Support {
	combat::SurfacePair witness{};
	bool loose = false;
	void visit( auto add ) const {
		if ( !witness.arrived() )
			return;
		add( witness.sourceCorner );
		add( witness.targetCorner );
		add( witness.site );
		add( loose );
		const auto& h = witness.hit;
		for ( V3 v : { h.normal, h.source, h.target } )
			for ( float f : { v.x, v.y, v.z } )
				add( std::bit_cast<uint32_t>( f ) );
	}
};
std::array<Support, 2> seated{};
struct SupportConstraint {
	V3 armCm{}, outward{};
	float externalCmps = 0;
	bool active = false;
};
std::array<SupportConstraint, 2> constraints{};
// A simultaneous directed touch can supply the other half of this
// crossing. Resolve the one constrained velocity only after publication.
void finishSupport() {
	for ( int n = 0; n < 2; ++n ) {
		auto& c = constraints[n];
		if ( c.active ) {
			drive.support[n].constrain( c.armCm, c.outward, c.externalCmps );
			c.active = false;
		}
	}
}
float materialDepth( int n, const ContactSkin::Palm& arm, const combat::StrikingSkin& skin,
					 const PalmBounds& outer, const GloveSites& next, V3 oldRoot, V3 root, float prior,
					 float dt ) {
	auto& support = seated[n];
	const auto& witness = support.witness;
	const auto& wearer = *next.surface;
	const auto& a = skin.faces.at( witness.sending );
	const auto& b = wearer.faces.at( witness.receiving );
	if ( a.first != witness.sourceCorner || b.first != witness.targetCorner || b.site != witness.site )
		throw std::logic_error( "Material support topology changed" );
	const float free = std::max( 0.f, prior - 1.28f * 120 * dt );
	if ( dt <= 0.f )
		return free;
	const V3 inward = witness.hit.normal;
	const float depth = prior + 5.f * 120 * dt;
	const V3 delta = depth * inward;
	// A fixed material pair can slide off its triangles in less than a
	// local sample. Rebuild the manifold on the same receiving surface.
	// The original contact and its impulse remain authoritative.
	const auto seat = sweep.first(
		skin, wearer, 0.f, 1.f,
		[&]( const auto& group ) {
			auto box = outer.bounds( group.ordinal, n, arm, arm );
			box.from.low -= delta;
			box.from.high -= delta;
			return box;
		},
		[&]( const auto& group ) {
			combat::MovingBounds box;
			box.from = box.to = chart( group, root, next );
			return box;
		},
		[&]( const Vertex& v ) {
			const auto x = arm.at( v, n );
			return combat::VertexMotion{ x - delta, x };
		},
		[&]( uint32_t k ) {
			const auto y = root + local( wearer.at( k, next.pose ), yaw - next.facing );
			return combat::VertexMotion{ y, y };
		},
		[&]( const auto& face ) {
			for ( auto id : face.v )
				if ( !canStrike( n, skin.points[id].uv, arm.pose ) )
					return false;
			return true;
		},
		&inward, depth, 1u << witness.site );
	if ( !seat.arrived() ) {
		support.loose = true;
		return free;
	}
	support.loose = false;
	const auto correction = depth * ( 1.f - seat.hit.fraction );
	const auto& triangle = wearer.faces[seat.receiving];
	const auto x = combat::weighted( sweep.sourcePose( skin.faces[seat.sending] ), seat.hit.source );
	const auto y = combat::weighted( sweep.targetPose( triangle ), seat.hit.target );
	const auto pivot = simd_mul( arm.frame, simd_make_float4( palm( n ), 1.f ) ).xyz;
	V3 previous[3];
	const auto& body = preceding.surface == next.surface ? preceding : next;
	for ( int j = 0; j < 3; ++j )
		previous[j] = oldRoot + local( wearer.at( triangle.v[j], body.pose ), yaw - body.facing );
	const V3 targetVelocity = ( y.to - combat::combine( previous, seat.hit.target ) ) / dt;
	constraints[n] = { local( x.to - pivot, -yaw ), local( -inward, -yaw ), simd_dot( inward, targetVelocity ),
					   true };
	return std::max( free, correction );
}
