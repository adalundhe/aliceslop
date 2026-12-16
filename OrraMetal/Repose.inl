// Short responses during an unoccupied watch. Authored in seconds on
// the game clock, independent of the 192-frame resting performance.
// A look can be interrupted before a shoulder or hand catches up.
struct Repose {
	enum class Action { Sound, Search, Brush, Inspect, Doubt, Breath };
	struct Beat {
		Action action;
		float length, side, amplitude;
	};
	static constexpr Beat beats[] = {
		{ Action::Sound, 3.18f, 1, .93f },	 { Action::Search, 3.71f, -1, .90f },
		{ Action::Brush, 4.16f, -1, 1 },	 { Action::Inspect, 4.84f, 1, 1 },
		{ Action::Doubt, 3.22f, -1, .78f },	 { Action::Breath, 5.03f, 1, .84f },
		{ Action::Search, 3.92f, 1, .75f },	 { Action::Sound, 4.27f, -1, 1.f },
		{ Action::Inspect, 5.91f, 1, .87f }, { Action::Breath, 4.46f, -1, .95f },
		{ Action::Doubt, 4.41f, 1, 1.f },	 { Action::Sound, 3.82f, 1, .72f },
		{ Action::Brush, 5.57f, -1, 1.f },	 { Action::Breath, 5.78f, -1, .58f } };
	unsigned choice = 0;
	unsigned timer = 0;
	float weight = 0;
	bool interrupted = false;
	float yaw = 0, pitch = 0, roll = 0;
	float focus = 0;
	float sigh = 0, unsettled = 0, scrutiny = 0, flinch = 0, breath = 0;
	float brush = 0, comb = 0, inspect = 0;
	float side = 1;
	void visit( const auto& add ) const {
		add( choice );
		add( timer );
		add( weight );
		add( interrupted );
		for ( auto v : { yaw, pitch, roll, focus, sigh, unsettled, scrutiny, flinch, breath, brush, comb,
						 inspect, side } )
			add( v );
	}
	void advance( bool free, bool canInspect = true ) {
		if ( !timer && !canInspect && beats[choice].action == Action::Inspect )
			choice = ( choice + 1 ) % std::size( beats );
		if ( !free && timer )
			interrupted = true;
		if ( interrupted ) {
			weight = std::max( 0.f, weight - tick / .34f );
			if ( weight == 0.f ) {
				timer = 0;
				choice = ( choice + 1 ) % std::size( beats );
				interrupted = false;
			}
		} else if ( free ) {
			++timer;
			weight = std::min( 1.f, weight + tick / .42f );
		}
		if ( timer * tick >= beats[choice].length ) {
			choice = ( choice + 1 ) % std::size( beats );
			timer = 0;
		}
		const auto& item = beats[choice];
		const float scale = ramp( weight, 0.f, 1.f );
		const float t = timer * tick;
		const auto shape = [&]( float a, float b, float c, float d ) {
			float enter = Counter::ease( t, a, b ), leave = 1.f - Counter::ease( t, c, d );
			return enter * leave;
		};
		const auto pulse = [&]( float a, float b, float c, float d ) {
			return scale * item.amplitude * shape( a, b, c, d );
		};
		side = item.side;
		yaw = pitch = roll = focus = 0;
		sigh = unsettled = scrutiny = flinch = breath = brush = comb = inspect = 0;
		switch ( item.action ) {
			case Action::Sound: {
				// Her attention goes first. Stopping the inhale loads the
				// mouth a moment after the inner eyebrow has lifted.
				float eye = pulse( .48f, .68f, 1.79f, 2.26f );
				float turn = pulse( .61f, 1.29f, 1.91f, 2.92f );
				float check = pulse( 1.31f, 1.54f, 1.68f, 1.97f );
				focus = eye;
				yaw = side * 20.3f * turn;
				pitch = 4.05f * turn - 3.1f * check;
				roll = side * 3.8f * pulse( .99f, 1.57f, 2.f, 2.69f );
				flinch = pulse( .49f, .87f, .99f, 1.69f );
				unsettled = .76f * pulse( .74f, 1.24f, 1.74f, 2.53f );
				breath = .71f * pulse( .55f, .88f, .96f, 1.67f );
				sigh = .44f * pulse( 1.93f, 2.42f, 2.59f, 3.1f );
				break;
			}
			case Action::Search: {
				float turn = pulse( .54f, 1.48f, 2.37f, 3.47f );
				float eye = pulse( .38f, .64f, 2.21f, 2.78f );
				focus = eye;
				yaw = side * 27.4f * turn;
				pitch = -6.4f * pulse( .75f, 1.16f, 1.46f, 2.22f ) + 2.11f * pulse( 2.f, 2.34f, 2.62f, 3.34f );
				roll = -side * 5.09f * pulse( .82f, 1.69f, 2.16f, 2.95f );
				scrutiny = .87f * pulse( .41f, 1.05f, 1.94f, 2.61f );
				unsettled = .45f * pulse( 1.15f, 1.83f, 2.32f, 3.23f );
				sigh = .55f * pulse( 2.18f, 2.69f, 2.93f, 3.57f );
				break;
			}
			case Action::Brush: {
				// The independent Listening performance owns the face and breath.
                // Reaching hair may move the skull under a stationary gaze.
				const float down = pulse( .49f, .94f, 1.67f, 2.47f );
				const float glance = pulse( 1.99f, 2.58f, 2.82f, 3.59f );
				focus = unit( down + glance );
				pitch = -9.34f * pulse( .61f, 1.22f, 2.43f, 3.33f );
				yaw = 3.92f * pulse( .81f, 1.64f, 2.51f, 3.69f );
				roll = -2.61f * pulse( 1.04f, 1.73f, 2.15f, 2.98f );
				scrutiny = .35f * pulse( 1.4f, 1.87f, 2.12f, 2.62f );
				unsettled = .73f * pulse( .72f, 1.24f, 1.92f, 2.88f );
				sigh = .27f * pulse( 2.28f, 2.84f, 3.13f, 3.84f );
				brush = scale * shape( .60f, 1.46f, 2.78f, 4.16f );
				comb = Counter::ease( t, 1.61f, 2.79f );
				break;
			}
			case Action::Inspect: {
				float glance = pulse( .77f, 1.17f, 2.68f, 3.45f );
				focus = glance;
				inspect = pulse( .94f, 1.94f, 2.74f, 3.81f );
				yaw = 10.6f * inspect;
				pitch = -19.4f * pulse( .94f, 1.9f, 2.79f, 3.78f );
				roll = -2.1f * pulse( 1.49f, 2.25f, 2.58f, 3.35f );
				scrutiny = .74f * pulse( .97f, 1.44f, 2.33f, 3.34f );
				breath = .54f * pulse( 1.07f, 1.67f, 1.98f, 2.45f );
				sigh = .33f * pulse( 2.97f, 3.52f, 3.79f, 4.49f );
				break;
			}
			case Action::Doubt: {
				float incline = pulse( .63f, 1.47f, 1.89f, 2.92f );
				focus = pulse( .48f, .88f, 1.79f, 2.41f );
				yaw = -side * 11.64f * incline;
				pitch = 4.22f * incline;
				roll = side * 6.34f * incline;
				flinch = .67f * pulse( .53f, 1.07f, 1.22f, 1.75f );
				unsettled = .64f * incline;
				scrutiny = .46f * pulse( 1.15f, 1.56f, 1.84f, 2.34f );
				break;
			}
			case Action::Breath: {
				focus = pulse( 1.12f, 1.88f, 2.19f, 3.17f );
				pitch = 3.5f * pulse( .72f, 1.69f, 1.96f, 2.47f ) - 4.f * pulse( 1.96f, 2.73f, 2.99f, 3.88f );
				breath = .87f * pulse( .46f, 1.45f, 1.66f, 2.45f );
				sigh = .82f * pulse( 1.83f, 2.33f, 2.77f, 4.11f );
				break;
			}
		}
	}
	void fingers( int side, HandKey& key, float opened, float clearing, float settling, float folding ) const {
		if ( side || opened <= 0.f )
			return;

		// Follow the existing reach, roll and peel. The fingertips are
		// allowed to leave at different points in the same wrist stroke.
		const float gather = .52f * settling + .48f * clearing;
		const float release = .42f * clearing + .58f * folding;
		const float unwind = 1.f - std::sqrt( std::max( 0.f, 1.f - folding ) );
		const auto ease = Counter::ease;
		const auto take = [&]( float& v, float target, float presence ) {
			v = std::lerp( v, target, presence );
		};
		const float weight = ease( opened, .10f, .87f );
		const float hollow = ease( gather, .06f, .62f );
		const float yield = ease( release, .24f, .92f );
		take( key.grip, 0.f, weight );
		take( key.cup, std::lerp( .24f + .26f * hollow, .20f, yield ), weight );
		take( key.oppose, std::lerp( -.65f + .11f * hollow, -.40f, yield ), weight );
		take( key.clear, .115f + .081f * ease( clearing, .32f, .92f ), weight );
		take( key.wrap, .207f + .212f * ease( release, .07f, .89f ), weight );

		struct Shape {
			float base, middle, tip, fan, roll;
		};
		struct Timing {
			float lead, meet, carry, slip;
		};
		auto finger = [&]( int d, Timing phase, Shape poised, Shape together, Shape curved, Shape clear,
						   Shape free, Shape relaxed ) {
			const auto bend = [&]( float Shape::* channel, float delay ) {
				const float seat = ease( gather, phase.meet + delay, phase.meet + .46f + delay );
				const float draw = ease( clearing, phase.carry + delay, phase.carry + .50f + delay );
				const float slip = ease( release, phase.slip + delay, phase.slip + .50f + delay );
				float v = std::lerp( poised.*channel, together.*channel, seat );
				v = std::lerp( v, curved.*channel, draw );
				v = std::lerp( v, clear.*channel, slip );
				// The last pads unwind as their own share of the lock leaves.
				// Recovery through a loose arc starts before the arm descends.
				const float trail = .62f * phase.slip + .82f * delay;
				const float peel = ease( unwind, .467f + trail, .926f + .118f * trail );
				const float rest =
					ease( 1.f - opened, .001f + .09f * delay, .415f - .645f * phase.slip + .41f * delay );
				return std::lerp( v, std::lerp( free.*channel, relaxed.*channel, rest ), peel );
			};
			const auto presence = [&]( float delay ) {
				const float start = phase.lead + delay;
				return ease( opened, .075f + start, .72f + start );
			};
			take( key.base[d], bend( &Shape::base, 0 ), presence( 0 ) );
			if ( d )
				take( key.middle[d], bend( &Shape::middle, .035f ), presence( .041f ) );
			take( key.tip[d], bend( &Shape::tip, .068f ), presence( .088f ) );
			take( key.spread[d], bend( &Shape::fan, .012f ), presence( 0 ) );
			take( key.roll[d], bend( &Shape::roll, .023f ), presence( 0 ) );
		};
		// Thumb stays clear. The index and middle pads approach first.
		// Keep the outer fingers rounded, then let the ring come through.
		finger( 0, { .080f, .17f, .30f, .19f }, { -.29f, 0, -.105f, -.37f, 0 }, { -.21f, 0, -.04f, -.28f, 0 },
				{ -.07f, 0, .12f, -.08f, 0 }, { -.17f, 0, -.04f, -.22f, 0 }, { -.29f, 0, -.058f, -.26f, 0 },
				{ -.11f, 0, .067f, -.14f, 0 } );
		finger( 1, { 0, .02f, .0f, .035f }, { .055f, .115f, .070f, -.32f, .20f },
				{ .145f, .23f, .165f, -.71f, .36f }, { .226f, .34f, .27f, -.94f, .44f },
				{ -.015f, .063f, .041f, -.24f, .19f }, { -.066f, .019f, .015f, -.055f, .27f },
				{ .126f, .237f, .176f, -.31f, .14f } );
		finger( 2, { .019f, .068f, .095f, .142f }, { .050f, .096f, .064f, -.06f, .075f },
				{ .116f, .163f, .128f, -.045f, .10f }, { .207f, .284f, .25f, -.135f, .18f },
				{ .018f, .113f, .083f, -.022f, .13f }, { -.030f, .045f, .006f, .029f, .014f },
				{ .170f, .28f, .175f, -.09f, .085f } );
		finger( 3, { .095f, .14f, .199f, .315f }, { .077f, .174f, .126f, -.52f, .24f },
				{ .118f, .208f, .132f, -.84f, .43f }, { .205f, .31f, .24f, -.96f, .56f },
				{ .068f, .125f, .096f, -.52f, .27f }, { .008f, .09f, .071f, -.50f, .23f },
				{ .221f, .33f, .245f, -.67f, .38f } );
		finger( 4, { .153f, .24f, .369f, .412f }, { .163f, .26f, .203f, -.78f, .46f },
				{ .163f, .31f, .226f, -.91f, .69f }, { .161f, .375f, .254f, -.99f, .79f },
				{ .126f, .196f, .157f, -.83f, .50f }, { .088f, .157f, .073f, -.87f, .43f },
				{ .253f, .394f, .282f, -.88f, .59f } );
	}

} repose;
