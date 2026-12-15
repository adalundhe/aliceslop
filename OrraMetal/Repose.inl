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
	void advance( bool free ) {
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
				// The free hand checks a loose lock. She looks down,
				// hesitates, gathers it behind the ear, then resumes
				// watching the street while the wrist decelerates.
				float down = pulse( .49f, .94f, 1.67f, 2.47f );
				float glance = pulse( 1.99f, 2.58f, 2.82f, 3.59f );
				focus = unit( down + glance );
				pitch = -9.86f * pulse( .68f, 1.31f, 2.32f, 3.f );
				yaw = 2.21f * pulse( .89f, 1.57f, 2.6f, 3.63f );
				roll = -2.12f * pulse( 1.14f, 1.74f, 2.09f, 2.73f );
				scrutiny = .35f * pulse( 1.4f, 1.87f, 2.12f, 2.62f );
				unsettled = .73f * pulse( .72f, 1.24f, 1.92f, 2.88f );
				sigh = .27f * pulse( 2.28f, 2.84f, 3.13f, 3.84f );
				brush = scale * shape( .71f, 1.64f, 2.51f, 3.73f );
				comb = Counter::ease( t, 1.8f, 2.50f );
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
	void fingers( int i, HandKey& key, float opened, float clearing, float settling, float folding ) const {
		if ( i || opened <= 0.f )
			return;

		// Meet the hair with a narrow, oblique pair. Open the palm before
		// straightening the last joints. The little finger never reaches
		// full extension, and the thumb stays free of the fingers.
		auto ease = []( float x, float a, float b ) { return Counter::ease( x, a, b ); };
		auto draw = []( float& joint, float target, float u ) { joint = std::lerp( joint, target, u ); };
		const float unroll = ease( opened, .17f, .91f );
		const float unbend = ease( opened, .62f, 1.f );
		const float seat = ease( settling, .015f, .68f );
		const float gather = ease( settling, .24f, .965f );
		const float comb = ease( clearing, .02f, .79f );
		const float leave = ease( folding, .08f, .84f );
		const float peel = ease( folding, .36f, .96f );
		const float fall = leave * ( 1.f - ease( opened, .6f, 1.f ) );
		const float close = comb * ( 1.f - peel );
		draw( key.grip, 0.f, unroll );
		draw( key.cup, .26f + .13f * gather + .23f * close - .16f * peel, unroll );
		draw( key.oppose, -.59f + .17f * seat + .22f * leave, unroll );
		draw( key.clear, .09f + .095f * close + .11f * fall, unroll );
		draw( key.wrap, .12f + .28f * close + .37f * fall, unroll );
		auto finger = [&]( int d, float lag, float base, float middle, float tip, float fan, float turn ) {
			float knuckle = ease( opened, .065f + lag, .684f + lag );
			draw( key.spread[d], fan, knuckle );
			draw( key.roll[d], turn, knuckle );
			draw( key.base[d], base, knuckle );
			if ( d )
				draw( key.middle[d], middle, ease( opened, .118f + lag, .766f + lag ) );
			draw( key.tip[d], tip, ease( opened, .215f + lag, .833f + lag ) );
		};
		finger( 0, .102f, -.29f + .14f * gather + .155f * peel, 0.f, -.195f + .16f * comb + .13f * fall,
				-.30f + .21f * gather, 0.f );
		// The index leads. Flex to find a lock and release progressively
		// through the first two joints as the pad of the long finger seats.
		finger( 1, .012f, -.284f + .209f * seat - .071f * comb - .083f * leave + .33f * fall,
				-.292f + .286f * seat - .094f * comb + .083f * peel + .24f * fall,
				-.146f + .129f * seat + .248f * leave - .17f * peel,
				.467f - .25f * seat - .15f * comb + .207f * leave, .05f + .12f * seat );
		finger( 2, .047f, .10f - .20f * unbend + .14f * gather + .07f * close + .11f * fall,
				.18f - .18f * unbend + .14f * gather + .11f * close + .13f * peel,
				.13f - .15f * unbend + .12f * gather + .16f * comb - .05f * peel,
				-.11f + .19f * gather - .12f * close, .065f );
		// Keep both outer fingers folded on approach. Their proximal
		// joints open after the first pad has arrived. Let the last
		// knuckles follow the wrist on the way down.
		finger( 3, .107f, .209f - .181f * unbend + .07f * seat + .083f * comb + .038f * leave,
				.292f - .141f * unbend + .16f * gather + .11f * comb - .12f * close,
				.21f - .126f * seat + .11f * gather + .12f * close + .085f * leave,
				-.33f + .12f * seat + .12f * gather - .04f * peel, .22f + .14f * comb );
		finger( 4, .159f, .34f - .179f * unbend + .08f * gather + .057f * comb - .05f * leave,
				.45f - .17f * unbend + .076f * gather + .142f * comb - .04f * leave + .078f * peel,
				.351f - .274f * unbend + .122f * gather + .14f * comb + .057f * peel,
				-.46f + .11f * gather + .23f * leave, .33f + .09f * close );
	}
} repose;
