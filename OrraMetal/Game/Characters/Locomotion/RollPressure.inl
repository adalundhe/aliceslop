// Observe the committed pose on stationary ground. A moving support would
// supply its own surface displacement and tangent at this same witness.
// This owns no body velocity, support impulse, effort or locomotion clock.
struct RollPressure {
	static constexpr unsigned Count = RollSurface::Count;
	struct Reply {
		V2 demandCm{}, reachedCm{}, residualCm{}, slipCmps{};
		float worstSlipCmps = 0;
		uint8_t mask = 0, paired = 0;
	};
	// Columns of this body's frame in world space, stored as rows to
	// project the radius at the facing-independent ground tangent.
	struct Material {
		V3 along{}, across{}, down{};
		V2 centre{};
		float floor = 0, share = 0;
		V2 apply( V3 p ) const { return V2{ simd_dot( along, p ), simd_dot( across, p ) }; }
		V2 travel( const Material& prior ) const {
			// Each endpoint has zero horizontal projection of its own
			// vertical radius. Average both material paths over the arc.
			return centre - prior.centre + .5f * ( apply( prior.down ) - prior.apply( down ) );
		}
		void visit( const auto& add ) const {
			for ( auto p : { along, across, down } ) {
				add( p.x );
				add( p.y );
				add( p.z );
			}
			add( centre.x );
			add( centre.y );
			add( floor );
			add( share );
		}
	};
	struct Frame {
		Material site[Count]{};
		V2 root{};
		unsigned age = 0;
		uint8_t mask = 0;
		void visit( const auto& add ) const {
			add( age );
			add( unsigned( mask ) );
			if ( !mask )
				return;
			add( root.x );
			add( root.y );
			for ( unsigned i = 0; i < Count; ++i ) {
				if ( mask & ( 1u << i ) )
					site[i].visit( add );
			}
		}
	};
	Frame previous{};
	Reply motion{};

	static Reply compare( const Frame& old, const Frame& now, float seconds ) {
		Reply result{};
		result.mask = now.mask;
		if ( now.age != old.age + 1 || !( seconds > 0.f ) )
			return result;
		const V2 reached = now.root - old.root;
		float sum = 0;
		for ( unsigned i = 0; i < Count; ++i ) {
			const auto bit = uint8_t( 1u << i );
			if ( !( now.mask & old.mask & bit ) )
				continue;
			const auto& a = old.site[i];
			const auto& b = now.site[i];
			// A stair break is not the same stationary contact.
			if ( std::abs( a.floor - b.floor ) > .05f )
				continue;
			const auto swept = b.travel( a );
			const float share = std::min( a.share, b.share );
			sum += share;
			result.paired |= bit;
			result.demandCm -= swept * share;
			result.worstSlipCmps = std::max( result.worstSlipCmps, simd_length( reached + swept ) / seconds );
		}
		if ( sum > 0 ) {
			result.reachedCm = reached;
			result.demandCm /= sum;
			result.residualCm = result.demandCm - reached;
			result.slipCmps = -result.residualCm / seconds;
		}
		return result;
	}
	void observe( const Frame& now, float seconds ) {
		motion = compare( previous, now, seconds );
		previous = now;
	}
	void visit( const auto& add ) const {

		previous.visit( add );
		add( unsigned( motion.paired ) );
		if ( motion.paired ) {
			add( motion.demandCm.x );
			add( motion.demandCm.y );
			add( motion.reachedCm.x );
			add( motion.reachedCm.y );
			add( motion.worstSlipCmps );
		}
	}
};
