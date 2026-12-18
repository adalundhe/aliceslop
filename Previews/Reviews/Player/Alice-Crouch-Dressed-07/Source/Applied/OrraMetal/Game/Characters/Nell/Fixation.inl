// The two globes follow the same *point* from their different sockets.
// Capture each thing of interest once in city coordinates. Let the eye
// rotate back as the cervical chain catches up instead of carrying a
// fixed eye angle through a whole head turn.
struct Fixation {
	V3 world{};
	uint32_t key = 0;
	float influence = 0;
	void visit( const auto& add ) const {
		add( key );
		add( influence );
		for ( int k = 0; k < 3; ++k )
			add( world[k] );
	}
	// Both orbits follow one reachable point. Aiming each eye at
	// its stop separately would send an inspection to infinity.
	struct Orbit {
        float yaw, pitch;
        explicit Orbit( const ::engine::rigging::frontier::FacialRigSystemConfig& f )
            : yaw( float(degree) * f.eyeMaxYawDeg ), pitch( float(degree) * f.eyeMaxPitchDeg ) {}
    };
	static V3 inspection( const Rig& rig, V3 eyes, V3 cue, float& pursuit, Orbit orbit ) {
		const auto head = rig.bones[2];
		auto local = [&]( V3 d ) { return simd_mul( simd_transpose( head ), simd_make_float4( d, 0.f ) ).xyz; };
		auto detail = [&]( V3 p ) {
			auto now = simd_mul( rig.carried, simd_make_float4( p, 1.f ) ).xyz;
			return local( now - eyes );
		};

		// See the leading detail first. The quieter lift only brings
		// that part into view. Follow the surface toward the inner
		// mark when the gesture carries it high enough.
		// First intersections on the fitted trim in bind cm.
		const V3 mark = detail( resources::Inspection::Nell.data.innerCm );
		const V3 lead = detail( resources::Inspection::Nell.data.outerCm );
		const float traverse = ramp( atan2f( mark.z, simd_length( mark.xy ) ), -23.f * degree, -15.f * degree );
		const V3 pick = lead + traverse * ( mark - lead );

		// Look where it will arrive while the hand is low. Pick up
		// the actual motion as the detail turns into the field of view.
		const float facing = simd_normalize( lead ).x;
		const float acquire = ramp( facing, .20f, .88f );
		pursuit = ramp( facing, .84f, .95f );
		const V3 anticipate = local( cue );
		V3 d = anticipate + acquire * ( pick - anticipate );

		d = field( d, pursuit, orbit );
		return eyes + simd_mul( head, simd_make_float4( d, 0.f ) ).xyz;
	}
	static V3 field( V3 d, float pursuit, Orbit orbit ) {
		// Blend the last few cm into the common angular field using
		// the closest socket for pitch and the far one for yaw.
		auto shoulder = []( float x, float cap, float width ) {
			float excess = std::max( 0.f, x - ( cap - width ) );
			return x - excess * ( excess / ( width + excess ) );
		};
		constexpr float socket = 3.04519f;
		const float reach = tanf( orbit.yaw ) * d.x - socket;
		d.y = std::copysign( shoulder( std::abs( d.y ), reach, d.x * .055f ), d.y );
		const float offset = std::abs( d.y ) - socket;
		const float nearest = sqrtf( d.x * d.x + offset * offset );
		d.z = -shoulder( -d.z, tanf( orbit.pitch ) * nearest - .015f, nearest * ( .074f - .038f * pursuit ) );
		const float ceiling = tanf( orbit.pitch ) * nearest - .015f;
		d.z = shoulder( d.z, ceiling, nearest * .055f );
		return d;
	}
	V3 step( const Rig& rig, const Repose& rest, const City& city, const Cast& cast, float& pursuit, Orbit orbit ) {
		auto kind = Repose::beats[rest.choice].action;
		const float t = rest.timer * tick;
		V3 eyes = simd_mul( rig.bones[2], V4{ 6.15764f, 0.f, 154.921f, 1.f } ).xyz;
		float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		auto toWorld = [&]( V3 p ) { return rig.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z }; };
		const V3 origin = toWorld( eyes );
		enum class Subject { Free, Gas, Passer, Held };
		struct Place {
			unsigned index;
			float yaw, pitch, range;
			Subject subject;
		};
		float side = rest.side;
		Place point = { 0, 0, 0, 0, Subject::Free };
		// A change in intention moves the eyes before the chin.
		// Some shifts finish during a blink. Others stay fully visible.
		auto cue = [&]( unsigned index, float when, float yaw, float pitch, float range,
						Subject who = Subject::Free ) {
			if ( t >= when )
				point = { index, yaw, pitch, range, who };
		};
		using Action = Repose::Action;
		switch ( kind ) {
			case Action::Sound:
				cue( 1, .565f, side * 19.8f, 4.f, 1320, Subject::Gas );
				cue( 2, 1.20f, side * 39.8f, -7.8f, 498 );
				cue( 3, 1.83f, side * 12.f, -1.1f, 978 );
				cue( 4, 2.44f, 0, 0, 1395, Subject::Passer );
				break;
			case Action::Search:
				cue( 1, .428f, side * 24.f, -11.f, 480 );
				cue( 2, 1.06f, side * 49.f, 12.f, 606, Subject::Gas );
				cue( 3, 1.90f, side * 27.f, 3.f, 1110 );
				cue( 4, 2.32f, side * 18.f, -11.7f, 406 );
				cue( 5, 2.85f, -side * 4.8f, .7f, 1580, Subject::Passer );
				break;
			case Action::Brush:
				cue( 1, .401f, -6.f, -25.f, 186 );
				cue( 2, 1.48f, 6.5f, -22.5f, 242 );
				cue( 3, 2.51f, 14.8f, -7.1f, 520 );
				cue( 4, 2.87f, -4.2f, 0, 1395, Subject::Passer );
				break;
			case Action::Inspect:
				cue( 1, .71f, side * 17.f, -19.f, 185 );
				cue( 2, 1.24f, side * 28.f, -31.f, 93, Subject::Held );
				cue( 3, 2.35f, side * 15.f, -22.f, 160 );
				cue( 4, 2.86f, 0, 0, 1395, Subject::Passer );
				break;
			case Action::Doubt:
				cue( 1, .45f, side * 19.f, 6.f, 1300, Subject::Gas );
				cue( 2, 1.62f, -side * 7.1f, -4.1f, 692 );
				cue( 3, 2.21f, side * 5.2f, 1.4f, 1060 );
				break;
			case Action::Breath:
				cue( 1, .93f, side * 8.3f, -10.2f, 378 );
				cue( 2, 2.29f, -side * 11.8f, -6.f, 372 );
				cue( 3, 3.19f, -1.f, 1.2f, 1395, Subject::Passer );
				break;
		}
		const auto next = 1 + 8 * rest.choice + point.index;
		bool wanted = point.index && !rest.interrupted && rest.weight > 0;
		if ( wanted && ( key != next || point.subject == Subject::Held ) ) {
			key = next;
			float u = point.yaw * degree, v = point.pitch * degree;
			const V3 cueRay = point.range * V3{ cosf( u ) * cosf( v ), sinf( u ) * cosf( v ), sinf( v ) };
			V3 ray = toWorld( eyes + cueRay ) - origin;
			const auto wantedRay = simd_normalize( ray );
			float best = .980f;
			auto consider = [&]( V3 candidate ) {
				V3 d = candidate - origin;
				float length = simd_length( d );
				if ( length < 120 || length > 1990 )
					return;
				float score =
					simd_dot( wantedRay, d ) / length - .008f * std::abs( length - point.range ) / point.range;
				if ( score > best && simd_distance( city.camera( origin, candidate, 0.f ), candidate ) < 2.f ) {
					ray = d;
					best = score;
				}
			};
			if ( point.subject == Subject::Gas )
				for ( auto light : city.lights )
					consider( light.xyz );
			if ( point.subject == Subject::Passer )
				for ( const auto& a : cast.visible )
					consider( a.pos + V3{ 0, 0, 155.f } );
			if ( point.subject == Subject::Held ) {
				world = toWorld( inspection( rig, eyes, cueRay, pursuit, orbit ) );
			} else {
				auto surface = city.camera( origin, origin + ray, 0.f );
				if ( simd_distance( surface, origin ) > 60.f )
					world = surface;
				else {
					key = 0;
					wanted = false;
				}
			}
		}
		lag( influence, wanted ? 1.f : 0.f, .018f, .092f );
		const V3 d = world - rig.position;
		return V3{ c * d.x + s * d.y, c * d.y - s * d.x, d.z };
	}
} fixation;
