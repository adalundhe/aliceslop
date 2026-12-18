// Assemble motor requests for the current intention. No face clock or
// periodic noise. The last fixed-step gaze, including its counterturn as
// the head catches up, can move the load between cheeks. Each actual
// muscle receives a request once and owns the onset and release.
struct ListeningFace {
	struct Side {
		float narrow = 0, cheek = 0, lift = 0, stretch = 0, lower = 0;
	};
	Side side[2]{};
	float close = 0, part = 0;

	ListeningFace( const Repose& rest, V2 gaze ) {
		if ( !rest.timer || rest.weight <= 0 )
			return;
		const auto& beat = Repose::beats[rest.choice];
		const float t = rest.timer * tick;
		const float amount = ramp( rest.weight, 0, 1 ) * beat.amplitude;
		auto pulse = [&]( float a, float b, float c, float d ) {
			return amount * Counter::arc( t, a, b, c, d );
		};
		const float turn = std::clamp( gaze.x / .29f, -1.f, 1.f );
		const float down = ramp( -gaze.y, .045f, .29f );
		// +Y belongs to Nell's right. Even on a large glance the turn
		// can redistribute only part of an existing response.
		const float bias = .66f * rest.side + .34f * turn;
		auto both = [&]( const auto& request ) {
			for ( int i = 0; i < 2; ++i ) {
				const float near = .5f + ( i ? -.5f : .5f ) * bias;
				request( side[i], near, 1.f - near );
			}
		};
		using Action = Repose::Action;
		switch ( beat.action ) {
			case Action::Sound: {
				// Breath breaks before the turn finishes. The nearer
				// wing of the upper lip follows the second, lower glance.
				float start = pulse( .59f, .91f, 1.01f, 1.45f );
				float listen = pulse( 1.16f, 1.49f, 1.71f, 2.19f );
				part = .54f * start;
				close = .46f * listen;
				both( [&]( Side& s, float near, float far ) {
					s.lift = ( .09f + .29f * near ) * start;
					s.narrow = ( .11f + .19f * down ) * listen * near;
					s.cheek = .29f * listen * near;
					s.stretch = ( .08f + .28f * far ) * listen;
					s.lower = ( .11f + .38f * far ) * listen;
				} );
				break;
			}
			case Action::Search: {
				// The lower lid gathers first. One cheek holds through
				// the change of focus while the lips unlock underneath.
				float hold = pulse( .55f, .95f, 1.98f, 2.52f );
				float draw = pulse( .86f, 1.43f, 1.74f, 2.12f );
				close = .57f * draw;
				part = .20f * pulse( 2.13f, 2.31f, 2.49f, 2.85f );
				both( [&]( Side& s, float near, float far ) {
					s.narrow = .29f * near * hold;
					s.cheek = ( .04f + .37f * near ) * hold;
					s.stretch = ( .13f + .38f * near ) * draw;
					s.lower = ( .17f + .26f * far ) * draw;
				} );
				break;
			}
			case Action::Brush: {
				// No corner lift or repeated opening. Hold while the
				// free hand passes the cheek. Let the chin release last.
				float brace = pulse( .56f, 1.12f, 2.14f, 2.75f );
				float pass = pulse( 1.31f, 1.79f, 2.06f, 2.55f );
				close = .70f * brace;
				both( [&]( Side& s, float near, float far ) {
					s.narrow = .16f * near * pass;
					s.cheek = .14f * near * pass;
					s.lower = ( .17f + .25f * near ) * brace + .08f * far * pass;
				} );
				break;
			}
			case Action::Inspect: {
				// A drawn-up lip on the looking side while the jaw
				// stays quiet. The far cheek drops before she looks away.
				float read = pulse( 1.27f, 1.69f, 2.08f, 2.54f );
				float drop = pulse( 1.85f, 2.37f, 2.68f, 3.26f );
				part = .17f * pulse( .84f, 1.14f, 1.32f, 1.68f );
				close = .40f * drop;
				both( [&]( Side& s, float near, float far ) {
					s.narrow = ( .08f + .16f * down ) * near * read;
					s.cheek = .30f * near * read;
					s.lift = .59f * near * read;
					s.stretch = .21f * near * read;
					s.lower = .48f * far * drop;
				} );
				break;
			}
			case Action::Doubt: {
				float catchLip = pulse( .79f, 1.23f, 1.55f, 2.24f );
				float reconsider = pulse( 1.47f, 1.82f, 2.07f, 2.66f );
				close = .32f * catchLip;
				part = .21f * reconsider;
				both( [&]( Side& s, float near, float far ) {
					s.narrow = .24f * near * reconsider;
					s.cheek = .27f * far * reconsider;
					s.lift = .26f * far * reconsider;
					s.stretch = .30f * far * catchLip;
					s.lower = .71f * near * catchLip;
				} );
				break;
			}
			case Action::Breath:
				// First let air go through the lips, then the jaw.
				// No forced clench between the two phases.
				part = .32f * pulse( 2.02f, 2.57f, 2.86f, 3.64f );
				break;
		}
	}
};
