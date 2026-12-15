// Included in PlantTest.cpp to share only the isolated inputs, the ORR2
// sole samples and the world-space readback. No internal stride flags.
// Closest points of two finite bones or shoe edges. Include all four
// projected endpoints so parallel legs also report the crossing distance.
float limbGap( V3 a, V3 b, V3 c, V3 d ) {
	const V3 u = b - a, v = d - c, w = a - c;
	const V3 normal = simd_cross( u, v );
	const float den = simd_length_squared( normal );
	if ( den > 1e-5f ) {
		const float x = simd_dot( simd_cross( v, w ), normal ) / den;
		const float y = simd_dot( simd_cross( u, w ), normal ) / den;
		if ( x >= 0 && x <= 1 && y >= 0 && y <= 1 )
			return simd_length( w + x * u - y * v );
	}
	const auto nearest = []( V3 offset, V3 axis ) {
		const float along = simd_dot( offset, axis ) / simd_length_squared( axis );
		return simd_length( offset - axis * std::clamp( along, 0.f, 1.f ) );
	};
	return std::min( { nearest( w, v ), nearest( b - c, v ), nearest( -w, u ), nearest( d - a, u ) } );
}

// ORR2 sites at the fixed waistband and on the moving front panels.
// Both legs pass both panels in a turn. Use ClothTest's tapered inner
// bounds after posing the skin and cloth, including between its samples.
bool garmentDuringTurn() {
	static constexpr V3 sites[] = { { 13.15445f, -9.95786f, 90.01926f }, { 11.22684f, -8.74365f, 90.46970f },
									{ 7.04954f, -17.03090f, 90.46580f }, { 13.54138f, 10.15188f, 90.75652f },
									{ 11.66514f, 10.93160f, 90.72820f }, { 6.49351f, 16.44327f, 90.43115f },
									{ 10.84421f, 14.37708f, 43.84030f }, { 13.01203f, -3.93947f, 43.80571f },
									{ 13.18131f, -4.45877f, 43.90184f } };
	Rig rig;
	City city;
	Cast cast;
	testWall = false;
	struct Closest {
		float gap = 1000;
		int at = 0;
		void note( float d, int n ) {
			if ( d < gap ) {
				gap = d;
				at = n;
			}
		}
	} waist, panel;
	V3 last[2]{}, delta[2]{};
	float peak = 0;
	int when = 0;
	for ( int n = 1; n <= 600; ++n ) {
		const bool moving = n >= 31 && n < 279;
		const float yaw = n > 160 ? -float( M_PI_2 ) : .00075f * ( n + 1 );
		rig.stepTick( moving ? V2{ cosf( yaw ), sinf( yaw ) } : V2{}, moving, city, cast );
		const auto seat = simd_inverse( rig.bones[0] );
		for ( int i = 0; i < 2; ++i ) {
			const float lane = i ? 8.8f : -8.8f;
			const auto joint = [&]( int slot, V4 bind ) {
				return simd_mul( seat, simd_mul( rig.bones[slot + 3 * i], bind ) ).xyz;
			};
			const auto hip = joint( 9, V4{ 0, lane, 86, 1 } );
			const auto knee = joint( 10, V4{ 1.2f, lane, 49.3f, 1 } );
			const auto ankle = joint( 11, V4{ -.8f, lane, 10, 1 } );
			const V3 world = point( rig, 11 + i * 3, V3{ -.8f, lane, 10 } );
			const V3 change = world - last[i];
			if ( n >= 279 ) {
				const float bend = simd_distance( change, delta[i] );
				if ( !std::isfinite( bend ) )
					return false;
				if ( bend > peak ) {
					peak = bend;
					when = n - 1;
				}
			}
			last[i] = world;
			delta[i] = change;
			for ( const auto& bind : sites ) {
				const auto cloth = clothSurface( rig.skirt, bind );
				const bool pin = bind.z >= 90;
				if ( !( cloth.determinant() > 0 ) || ( pin && !simd_all( cloth.cm == bind ) ) )
					return false;
				const auto gap = [&]( V3 end, float radius ) {
					const auto v = end - knee, w = cloth.cm - knee;
					const float t = std::clamp( simd_dot( w, v ) / simd_length_squared( v ), 0.f, 1.f );
					return simd_length( w - t * v ) - std::lerp( 5.1f, radius, t );
				};
				const float thigh = gap( hip, 8.2f ), shin = gap( ankle, 6.1f );
				if ( !std::isfinite( thigh ) || !std::isfinite( shin ) )
					return false;
				( pin ? waist : panel ).note( std::min( thigh, shin ), n );
			}
		}
	}
	printf( "Turn waist %.3f cm at %d panel %.3f cm at %d\n", waist.gap, waist.at, panel.gap, panel.at );
	printf( "Turn release ankle %.3f cm/tick^2 at %d\n", peak, when );
	// Regression threshold for this 120 Hz release. The full-speed
	// handoff previously snapped by 1.71 cm/tick^2.
	return waist.gap > 0 && panel.gap > 0 && peak < 1.3f;
}

// At a rear start, crossing the hips can cancel the forward
// component of both hands. Track the passing interval separately
// from cruise. Use a second trace with the hand order inverted.
struct PivotRead {
	float low[2]{ 1000, 1000 }, high[2]{ -1000, -1000 };
	float shoulders = 0;
	int reaching = 0, opposing = 0;
	void sample( float a, float b, float fore, float turn, float across ) {
		if ( std::abs( across ) > .7f ) {
			const float wrists[] = { a, b };
			for ( int i : { 0, 1 } ) {
				low[i] = std::min( low[i], wrists[i] );
				high[i] = std::max( high[i], wrists[i] );
			}
			shoulders = std::max( shoulders, std::abs( turn ) );
		}
		if ( std::abs( fore ) > 16.f ) {
			++reaching;
			opposing += ( a - b ) * fore > 0;
		}
	}
	float reach( int i ) const { return high[i] - low[i]; }
	bool clear() const {
		return reach( 0 ) > 12.f && reach( 1 ) > 12.f && shoulders > 3.f && reaching > 0 &&
			   opposing > .75f * reaching;
	}
};

struct GaitRead {
	PivotRead pivot, reversed;
	float shinGap = 1000, bootGap = 1000, toeAngle = 0;
	float pitchMin = 1000, pitchMax = -1000, turnMin = 1000, turnMax = -1000;
	float handMin = 1000, handMax = -1000, hipMin = 1000, hipMax = -1000;
	float headMin = 1000, headMax = -1000;
	float peak[4]{};
	int tickAt[4]{};
	V3 previous[2][4]{}, speed[2][4]{};
	Patch patch[2][11];
	float slip = 0, floor = 1000, height = 1000, longestAir = 0;
	int timeAt = 0, wait = 0, last = -1, changes = 0, aligned = 0, reaching = 0;
	void sample( const Rig& r, int t, bool steady, bool rear = false ) {
		const auto hip = point( r, 0, V3{ 0, 0, 86 } );
		const auto nape = point( r, 15, V3{ -2.32545f, .83349f, 134.38424f } );
		const auto crown = point( r, 2, V3{ 0, 0, 151.8f } );
		height = std::min( height, hip.z );
		const V2 fwd{ cosf( r.yaw ), sinf( r.yaw ) }, lateral{ -fwd.y, fwd.x };
		float shoulder[2]{}, hand[2]{}, foot[2]{};
		float lowest = 1000;
		bool held[2]{};
		V3 lower[2][4]{};
		for ( int i : { 0, 1 } ) {
			const int b = i * 3;
			const float s = i ? 1.f : -1.f;
			const auto joint = point( r, 3 + b, V3{ -1, s * 15.75f, 135.6f } );
			const auto wrist = point( r, 5 + b, V3{ 8.015f, s * 26.673f, 88.668f } );
			const auto knee = point( r, 10 + b, V3{ 1.2f, s * 8.8f, 49.3f } );
			const auto ankle = point( r, 11 + b, V3{ -.8f, s * 8.8f, 10 } );
			lower[i][0] = knee;
			lower[i][1] = ankle;
			lower[i][2] = point( r, 11 + b, tread[i][0] );
			lower[i][3] = point( r, 11 + b, tread[i][10] );
			const auto sole = lower[i][3].xy - lower[i][2].xy;
			const float angle = atan2f( simd_dot( sole, lateral ), simd_dot( sole, fwd ) );
			toeAngle = std::max( toeAngle, std::abs( angle ) * 57.29578f );
			shoulder[i] = simd_dot( joint.xy - hip.xy, fwd );
			hand[i] = simd_dot( wrist.xy - hip.xy, fwd );
			foot[i] = simd_dot( ankle.xy - hip.xy, fwd );
			const V3 sites[]{ hip, knee, ankle, wrist };
			for ( int j = 0; j < 4; ++j ) {
				// Use motion relative to translation for acceleration. The
				// collision response can remove a full sprint in one tick.
				// Measure tread excursion separately in the world frame.
				const auto relative = sites[j] - r.position;
				const auto delta = relative - previous[i][j];
				const float change = simd_length( delta - speed[i][j] );
				if ( !std::isfinite( change ) )
					throw std::runtime_error( "Nonfinite gait joint" );
				if ( t >= 2 && change > peak[j] ) {
					peak[j] = change;
					tickAt[j] = t;
				}
				previous[i][j] = relative;
				speed[i][j] = delta;
			}
			for ( int j = 0; j < 11; ++j ) {
				auto& site = patch[i][j];
				const auto p = point( r, 11 + b, tread[i][j] );
				const bool was = site.down;
				site.sample( p );
				held[i] |= was && site.down;
				lowest = std::min( p.z, lowest );
				if ( site.peak > slip ) {
					slip = site.peak;
					timeAt = t;
				}
			}
		}
		// Knee to ankle and the three edges of the ankle, heel, toe triangle.
		// Check a boot against the opposite shin as well as the other boot.
		constexpr int end[] = { 1, 2, 3, 1 };
		for ( int i = 0; i < 4; ++i )
			for ( int j = 0; j < 4; ++j ) {
				auto& gap = i == 0 && j == 0 ? shinGap : bootGap;
				gap = std::min( gap, limbGap( lower[0][i], lower[0][end[i]], lower[1][j], lower[1][end[j]] ) );
			}
		if ( steady && held[0] != held[1] && int( held[1] ) != last ) {
			last = int( held[1] );
			++changes;
		}
		floor = std::min( floor, lowest );
		wait = lowest > .05f ? wait + 1 : 0;
		longestAir = std::max( longestAir, float( wait ) );
		if ( rear && t < 168 && r.speed > 45.f ) {
			const float fore = foot[1] - foot[0], turn = shoulder[1] - shoulder[0];
			pivot.sample( hand[0], hand[1], fore, turn, fwd.y );
			reversed.sample( hand[1], hand[0], fore, turn, fwd.y );
		}
		if ( !steady )
			return;
		const auto angle = std::atan2( simd_dot( nape.xy - hip.xy, fwd ), nape.z - hip.z ) * 57.29578f;
		const auto arc = shoulder[1] - shoulder[0];
		const float y = simd_dot( hip.xy - r.position.xy, lateral );
		const float head = simd_dot( crown.xy - r.position.xy, lateral );
		pitchMin = std::min( pitchMin, angle );
		pitchMax = std::max( pitchMax, angle );
		turnMin = std::min( turnMin, arc );
		turnMax = std::max( turnMax, arc );
		handMin = std::min( handMin, hand[0] );
		handMax = std::max( handMax, hand[0] );
		hipMin = std::min( hipMin, y );
		hipMax = std::max( hipMax, y );
		headMin = std::min( headMin, head );
		headMax = std::max( headMax, head );
		if ( std::abs( foot[0] - foot[1] ) > 25.f ) {
			++reaching;
			aligned += ( foot[0] - foot[1] ) * ( hand[1] - hand[0] ) > 0;
		}
	}
	bool articulate() const {
		// Gross regression checks only. Loaded points are checked separately.
		return changes >= 3 && pitchMax - pitchMin > 2.f && turnMax - turnMin > 8.f &&
			   handMax - handMin > 34.f && reaching > 0 && aligned > .75 * reaching;
	}
};
enum class GaitPath {
	Walk,
	WalkLeft,
	WalkRight,
	WalkReverseLeft,
	WalkStartLeft,
	WalkDiagonalLeft,
	WalkDiagonalRight,
	WalkStartRight,
	WalkReverseRight,
	Run,
	ReverseRight,
	SprintStartRight,
	SprintStartLeft,
	TurnLeft,
	Turn,
	Reverse,
	Change,
	Jog,
	Start,
	Resume,
	Pulse,
	Partial,
	Wall,
	Creep,
	Toe,
	Heel
};

bool gaitTrial( const char* label, GaitPath path ) {
	using enum GaitPath;
	City city;
	Cast cast;
	testWall = path == Wall;
	Rig actor;
	const bool rear = path == WalkStartLeft || path == WalkStartRight;
	GaitRead read, missing;
	float rewind = 0;
	for ( int t = 0; t < 640; ++t ) {
		bool moving = t >= 32 && t < 420;
		float yaw = 0, amount = 1;
		bool sprint = path != Walk;
		switch ( path ) {
			case Walk:
			case Run:
			case Wall:
				break;
			case WalkLeft:
			case WalkRight:
				sprint = false;
				yaw = t < 176 ? .0008f * t : float( path == WalkLeft ? -M_PI_2 : M_PI_2 );
				break;
			case WalkDiagonalRight:
			case WalkDiagonalLeft:
				sprint = false;
				yaw = float( path == WalkDiagonalRight ? .75 * M_PI : -.75 * M_PI );
				break;
			case SprintStartLeft:
				yaw = float( M_PI );
				break;
			case WalkStartRight:
			case SprintStartRight:
				sprint = path == SprintStartRight;
				break;
			case WalkStartLeft:
			case WalkReverseLeft:
			case WalkReverseRight:
				sprint = false;
				if ( path == WalkStartLeft || t >= 176 )
					yaw = float( path == WalkReverseRight ? -M_PI : M_PI );
				break;
			case TurnLeft:
			case Turn:
				yaw = t >= 206 ? float( path == TurnLeft ? -M_PI_2 : M_PI_2 ) : 0;
				break;
			case ReverseRight:
			case Reverse:
				yaw = t >= 206 ? float( path == ReverseRight ? -M_PI : M_PI ) : 0;
				break;
			case Change:
				sprint = t > 170 && t <= 283;
				break;
			case Jog:
				amount = .615f;
				break;
			case Start:
				yaw = float( .75 * M_PI );
				break;
			case Resume:
				moving &= t < 91 || ( t > 99 && t < 208 ) || ( t > 256 && t < 338 ) || t > 371;
				yaw = t < 206 ? .095f * t / 120 : t < 287 ? -.75f : 1.45f;
				sprint = t > 123 && t < 260;
				break;
			case Pulse:
				sprint = t >= 122 && t < 143;
				break;
			case Partial:
				sprint = t < 212;
				amount = .30f;
				break;
			case Creep:
				sprint = t < 212;
				amount = .05f;
				break;
			case Toe:
				sprint = t >= 98 && t < 118;
				break;
			case Heel:
				sprint = t >= 220 && t < 241;
				break;
		}
		// An exact backwards key and a float bearing at the pi seam can
		// select different leading legs. Exercise both choices.
		const auto direction =
			path == WalkStartRight || path == SprintStartRight ? V2{ -1, 0 } : V2{ cosf( yaw ), sinf( yaw ) };
		const auto command = moving ? direction * amount : V2{};
		const bool movingBefore = actor.speed > .01f;
		const auto phaseBefore = actor.phase;
		actor.stepTick( command, sprint, city, cast );
		if ( movingBefore && path == Walk ) {
			// The same free heel finishes the current step after release.
			// A new phase origin here makes the arms reverse for one beat.
			const auto arc = std::remainder( actor.phase - phaseBefore, float( 2. * M_PI ) );
			rewind = std::max( rewind, -arc );
		}
		const bool steady = t >= 168 && t < 415;
		read.sample( actor, t, steady, rear );
		if ( path == Walk ) {
			auto flat = actor;
			for ( int i : { 3, 6 } ) {
				const float y = i == 3 ? -15.75f : 15.75f;
				flat.bones[i].columns[3].x -= simd_mul( flat.bones[i], V4{ -1, y, 135.6f, 1 } ).x;
			}
			missing.sample( flat, t, steady );
		}
	}
	const bool straight = path == Walk || path == Run || path == Jog;
	const bool opening = !rear || ( read.pivot.clear() && !read.reversed.clear() );
	if ( rear )
		std::printf( "%s opening wrists %.2f / %.2f shoulder %.2f cm opposition %d/%d swapped %d/%d %s\n",
					 label, read.pivot.reach( 0 ), read.pivot.reach( 1 ), read.pivot.shoulders,
					 read.pivot.opposing, read.pivot.reaching, read.reversed.opposing, read.reversed.reaching,
					 opening ? "ok" : "FAIL" );
	// Coarse guards against crossing a shin, driving the toe through
	// a boot, or turning the whole body past a planted shoe.
	const bool ok = opening && read.toeAngle < 90.f && read.shinGap > 9.f && read.bootGap > 6.f &&
					rewind < .001f && ( !straight || read.articulate() ) &&
					( path != Walk || !missing.articulate() ) && read.floor > -.05f && read.slip < .1f &&
					read.height > 65.f && read.peak[0] < 2.f && read.peak[1] < 4.f && read.peak[2] < 4.f &&
					read.peak[3] < 3.f;
	if ( rewind >= .001f )
		std::fprintf( stderr, "%s support phase reversed by %.5f rad\n", label, rewind );
	printf( "%s delta/tick hip %.2f@%d knee %.2f@%d ankle %.2f@%d wrist %.2f@%d "
			"pitch %.2f deg shoulder %.2f wrist %.2f hip %.2f head %.2f cm support %d opposed %d/%d "
			"air %.0f low %.2f tread %.3f@%d floor %.3f shin %.2f boot %.2f toeAngle %.1f %s\n",
			label, read.peak[0], read.tickAt[0], read.peak[1], read.tickAt[1], read.peak[2], read.tickAt[2],
			read.peak[3], read.tickAt[3], read.pitchMax - read.pitchMin, read.turnMax - read.turnMin,
			read.handMax - read.handMin, read.hipMax - read.hipMin, read.headMax - read.headMin, read.changes,
			read.aligned, read.reaching, read.longestAir, read.height, read.slip, read.timeAt, read.floor,
			read.shinGap, read.bootGap, read.toeAngle, ok ? "ok" : "FAIL" );
	return ok;
}
// Press after a heel accepts load on each side. A simultaneous reaction
// must preserve takeoff, the supporting toe and the horizontal trajectory.
bool supportedLaunch( int approach, int support ) {
	testWall = false;
	City city;
	Cast cast;
	Rig free;
	const V2 wish{ 1, 0 };
	for ( int t = 0; t < approach; ++t )
		free.stepTick( wish, true, city, cast );
	Rig hit = free;
	Perception reaction{};
	reaction.target = 1;
	reaction.serial = 17;
	reaction.contact = .8f;
	reaction.travel = reaction.impulse = V2{ -1, 0 };
	const auto treadHeight = [&]( const Rig& actor ) {
		float z = 1000;
		for ( auto p : tread[support] )
			z = std::min( z, point( actor, 11 + support * 3, p ).z );
		return z;
	};
	const float entry = treadHeight( free );
	float takeoff = 1000, separation = 0;
	int away = -1;
	for ( int t = 0; t <= 31; ++t ) {
		const float last = std::max( std::abs( treadHeight( free ) ), std::abs( treadHeight( hit ) ) );
		free.stepTick( wish, true, city, cast, !t );
		hit.stepTick( wish, true, city, cast, !t, false, reaction );
		if ( free.airborne() != hit.airborne() || std::abs( free.yaw - hit.yaw ) > .01f )
			return false;
		if ( away < 0 && free.airborne() ) {
			away = t;
			takeoff = last;
		}
		separation = std::max( separation, simd_distance( free.position, hit.position ) );
	}
	const bool ok = away > 0 && free.airborne() && hit.airborne() && std::abs( entry ) < .05f &&
					takeoff < .05f && separation < .01f;
	std::printf( "Loaded %c at %d, takeoff +%d, entry %.3f toe %.3f cm, shove difference %.4f cm %s\n",
				 support ? 'R' : 'L', approach, away, entry, takeoff, separation, ok ? "ok" : "FAIL" );
	return ok;
}

bool gaitTrials() {
	bool ok = garmentDuringTurn();
	ok &= supportedLaunch( 90, 1 );
	ok &= supportedLaunch( 132, 0 );
	using enum GaitPath;
	constexpr struct {
		const char* label;
		GaitPath command;
	} cases[] = { { "walk", Walk },
				  { "run", Run },
				  { "turn", Turn },
				  { "reverse", Reverse },
				  { "change", Change },
				  { "jog", Jog },
				  { "start", Start },
				  { "stopgo", Resume },
				  { "pulse", Pulse },
				  { "partial", Partial },
				  { "wall", Wall },
				  { "creep", Creep },
				  { "toe", Toe },
				  { "heel", Heel },
				  { "WalkLeft", WalkLeft },
				  { "WalkRight", WalkRight },
				  { "WalkReverseLeft", WalkReverseLeft },
				  { "WalkStartLeft", WalkStartLeft },
				  { "WalkDiagonalLeft", WalkDiagonalLeft },
				  { "TurnLeft", TurnLeft },
				  { "WalkDiagonalRight", WalkDiagonalRight },
				  { "WalkStartRight", WalkStartRight },
				  { "WalkReverseRight", WalkReverseRight },
				  { "ReverseRight", ReverseRight },
				  { "SprintStartRight", SprintStartRight },
				  { "SprintStartLeft", SprintStartLeft } };
	for ( auto route : cases )
		ok &= gaitTrial( route.label, route.command );
	return ok;
}
