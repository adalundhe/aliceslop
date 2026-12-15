// Keep NP01's own closures on their original clock. A separate motor
// can close the remaining aperture as attention changes. Its envelope
// finishes on interruption. A sighting can interrupt the *next* request.
struct AttentiveBlink {
	unsigned count = 0, age = 2400, rested = 240;
	float focus = 0, comb = 0, down = .066f, release = .094f, open = .177f;
	void visit( const auto& add ) const {
		add( count );
		add( age );
		add( rested );
		add( focus );
		add( comb );
		add( down );
		add( release );
		add( open );
	}
	void step( const EyeStudy* study, unsigned sample, const Repose& pose, bool free, bool protecting ) {
		if ( age < 2400 )
			++age;
		if ( rested < 1200 )
			++rested;
		const bool acquire = focus < .085f && pose.focus >= .085f;
		const bool leave = focus > .69f && pose.focus <= .69f;
		const bool hand = comb <= .028f && pose.comb > .028f && pose.brush > .7f;
		focus = pose.focus;
		comb = pose.comb;
		if ( !study )
			return;
		auto narrow = [&]( unsigned t ) {
			const auto& g = study->baseline[t % ListeningTicks];
			return std::min( float( g.film[0].z ), float( g.film[1].z ) ) < 5.6f;
		};
		if ( narrow( sample ) || protecting )
			rested = 0;
		// Wait for a fixation to break, a lock to brush the temple,
		// or a long uneventful pause. No extra closures during a threat.
		// Two closures per eight seconds already belong to the source.
		// Give the next *additional* one time to become meaningful.
		// During the brush, the hand approaching the eye takes priority.
		constexpr unsigned recovery[] = { 1670, 1530, 1390, 1820, 1140 };
		// Occasionally two changes of attention come close together.
		// Neither the hand nor a new fixation sets a rate ceiling.
		const bool cluster = leave && pose.scrutiny > .24f && count % 5 == 1 && age > 490;
		if ( !cluster && age < ( hand ? 344u : recovery[count % std::size( recovery )] ) )
			return;
		if ( !free || rested < ( hand ? 129u : 179u ) ||
			 !( hand || leave || ( acquire && rested > 265 ) || rested > 382 ) )
			return;
		// The independent performance can already be preparing a blink.
		// Probe the measured wet rims, including across its loop.
		for ( unsigned i = 0; i <= 137; i += 5 )
			if ( narrow( sample + i ) )
				return;
		struct Timing {
			float descend, dwell, lift;
		};
		constexpr Timing phrases[] = { { .061f, .031f, .086f },
									   { .076f, .034f, .112f },
									   { .054f, .036f, .092f },
									   { .066f, .041f, .103f },
									   { .075f, .023f, .083f } };
		auto t = phrases[count++ % std::size( phrases )];
		down = hand ? .073f : t.descend;
		release = down + ( hand ? .039f : t.dwell );
		open = release + ( hand ? .105f : t.lift );
		age = rested = 0;
	}
	float drive( int side ) const {
		const float t = age * tick - ( side == int( count & 1 ) ? .0035f : 0.f );
		return ramp( t, 0, down ) * ( 1.f - ramp( t, release, open ) );
	}
} attentive;
