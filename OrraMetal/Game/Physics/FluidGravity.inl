// Included in FluidWorld. All unsteady state lives on resident reaches.
// Static ray support is populated only on geometry or cover changes.
water::GravityBasis gravityBasis_{};
bool gravityOpen( const Grid& g, int adjacent ) const {
	return sameCarrier( g, adjacent ) && ( exposed_ & bit( adjacent ) );
}
water::GravityFetch gravityRays( const Grid& g, int x, int y ) const {
	water::GravityFetch result;
	if ( ( !x && !gravityOpen( g, g.left ) ) || ( x == g.nx && !gravityOpen( g, g.right ) ) ||
		 ( !y && !gravityOpen( g, g.bottom ) ) || ( y == g.ny && !gravityOpen( g, g.top ) ) )
		return result;
	const auto& signal = field_.state.exposure;
	if ( signal[g.node( x, y )] & water::waveSolidBit )
		return {};
	const bool sheltered = signal[g.node( x, y )] & blockedNode;
	const float limit = g.gravity.sea.base->data.fetchLimitM;
	constexpr float maxShadow = ( water::gravityBins - 1 ) * water::gravityCoverStepM;
	for ( unsigned side = 0; side < 4; ++side ) {
		const Grid* r = &g;
		const int sx = ( side == 1 ) - ( side == 0 ), sy = ( side == 3 ) - ( side == 2 );
		int u = x, v = y;
		bool under = sheltered, seen = sheltered;
		float local = 0;
		float length = 0, shadow = 0;
		// Closed banks, changes of current and isolated domains cannot
		// exchange a travelling packet. A roof only stops local forcing.
		while ( length < limit && shadow <= maxShadow ) {
			if ( ( sx < 0 && !u ) || ( sx > 0 && u == r->nx ) ) {
				const int i = sx < 0 ? r->left : r->right;
				if ( !gravityOpen( *r, i ) )
					break;
				r = &grid_[i];
				u = sx < 0 ? r->nx : 0;
			}
			if ( ( sy < 0 && !v ) || ( sy > 0 && v == r->ny ) ) {
				const int i = sy < 0 ? r->bottom : r->top;
				if ( !gravityOpen( *r, i ) )
					break;
				r = &grid_[i];
				v = sy < 0 ? r->ny : 0;
			}
			// Switch to the adjacent chart before asking for this edge.
			// Reject an intervening piling even when neither endpoint is dry.
			if ( signal[r->node( u, v )] & ( water::waveEdgeBit << side ) )
				break;
			u += sx;
			v += sy;
			const auto flags = signal[r->node( u, v )];
			if ( flags & water::waveSolidBit )
				break;
			const bool next = flags & blockedNode;
			const float d = sx ? r->dx : r->dy;
			if ( under ) {
				shadow += next ? d : .5f * d;
				if ( !next )
					length = .5f * d;
			} else if ( next ) {
				length += .5f * d;
				if ( seen )
					break;
				local = length;
				// Transport over the roof and through the weakly
				// forced part of its lee. Treat the latter as passive.
				shadow = local + .5f * d;
				length = 0;
				seen = true;
			} else
				length += d;
			under = next;
		}
		if ( !seen )
			local = length;
		result.direct |= unsigned( std::min( limit, local ) / water::gravityFetchStepM ) << ( 8u * side );
		if ( !seen || under || shadow > maxShadow || length < water::gravityFetchStepM )
			continue;
		const auto f = unsigned( std::min( limit, length ) / water::gravityFetchStepM );
		const auto d = unsigned( std::ceil( shadow / water::gravityCoverStepM ) );
		result.open |= f << ( 8u * side );
		result.shadow |= d << ( 8u * side );
	}
	return result;
}
void prepareGravity() {
	for ( int i = 0; i < size_; ++i ) {
		auto& g = grid_[i];
		if ( !( exposed_ & bit( i ) ) ) {
			g.gravity = {};
			g.gravityExtent = {};
			g.gravityDigest = 0;
		}
	}
	// The exposure word retains five CPU-only cut bits. Rebuild
	// before any ray follows a link into a neighbouring chart.
	visit( exposed_, [&]( Grid& g ) {
		for ( int y = 0; y <= g.ny; ++y )
			for ( int x = 0; x <= g.nx; ++x ) {
				auto& tags = field_.state.exposure[g.node( x, y )];
				tags = ( tags & ~water::waveCutMask ) | water::incidentCuts( g, x, y );
			}
	} );
	visit( owners_, [&]( Grid& owner ) {
		water::GravityExtent extent{};
		visit( owner.members, [&]( Grid& g ) {
			const float dxInv = 1.5f / g.dx, dyInv = 1.5f / g.dy;
			extent.gradient2 = std::max( extent.gradient2, dxInv * dxInv + dyInv * dyInv );
			uint64_t hash = 0;
			for ( int y = 0; y <= g.ny; ++y )
				for ( int x = 0; x <= g.nx; ++x ) {
					const auto f = gravityRays( g, x, y );
					field_.state.gravityFetch[g.node( x, y )] = f;
					for ( unsigned a = 0; a < 4; ++a )
						extent.fetch[a] = std::max( { extent.fetch[a], f.local( a ), f.distance( a ) } );
					hash = ( hash ^ ( uint64_t( f.open ) << 32u ) ^ f.shadow ) * 1099511628211ull;
					hash = ( hash ^ f.direct ) * 1099511628211ull;
				}
			g.gravityDigest = hash;
		} );
		if ( !extent.supported( owner.gravity.sea.base->data ) )
			owner.gravity = {};
		else
			owner.gravity.bound( gravityBasis_, extent, response( owner ).windSlopeLimit - owner.wind.total );
		if ( !owner.wind.modes && !owner.gravity.modes )
			swell_ &= ~owner.members;
		visit( owner.members, [&]( Grid& g ) {
			g.gravityExtent = extent;
			g.gravity = owner.gravity;
			g.incident = owner.incident;
		} );
	} );
}
template <bool initial> void advanceGravity( Grid& g, V3 down ) {
	g.gravity.advance<initial>( gravityBasis_, g.gravityExtent, g.box, response( g ), g.depth,
								std::max( 0.f, -down.z ), air_, g.wind.total, revision_ );
}
static size_t gravityWords( const Grid& g ) {
	const size_t n = g.gravity.modes;
	return 2 * n + ( ( n + 3u ) / 4u ) * size_t( ( g.nodes() + 3 ) / 4 );
}
using GravityFrame = WaterHistory::Entry;
void packGravity( const Grid& g, std::span<V4> dst, size_t directoryEntry, size_t& cursor,
				  const GravityFrame* old = nullptr, GravityFrame* next = nullptr ) const {
	if ( directoryEntry >= dst.size() || cursor > dst.size() || gravityWords( g ) > dst.size() - cursor )
		throw std::length_error( "Short gravity destination" );
	auto& info = dst[directoryEntry];
	info = {};
	const auto& active = g.gravity;
	if ( !active.modes )
		return;
	const auto& s = active.sea.state;
	if ( next )
		next->gravityStart = s.started;
	const auto& nodes = field_.state.gravityFetch;
	const auto stride = size_t( ( g.nodes() + 3 ) / 4 );
	const size_t mask = cursor;
	cursor += stride * ( ( active.modes + 3u ) / 4u );
	info = V4{ float( cursor ), float( active.modes ), float( mask ), s.envelopeCm };
	std::array<water::GravityLookup, 4> gains;
	unsigned sent = 0;
	for ( unsigned j = 0; j < water::gravityModes; ++j ) {
		const auto& q = s.wave[j];
		float shutter = 1.f;
		if ( old && old->gravityStart == s.started ) {
			const double interval = q.shutter - old->gravityPhase[j];
			if ( interval >= 0. )
				shutter = interval == 0 ? old->gravityGain[j] : WaterHistory::gain( interval );
		}
		if ( next ) {
			next->gravityPhase[j] = q.shutter;
			next->gravityGain[j] = shutter;
		}
		if ( !q.power )
			continue;
		const auto lane = sent & 3u;
		gains[lane].make( q, gravityBasis_, gravityBasis_.axis[j] );
		const auto wave =
			active.mode( gravityBasis_, j, originXcm_ + g.box.lowCm.x, originYcm_ + g.box.lowCm.y, shutter );
		dst[cursor++] = wave[0];
		dst[cursor++] = wave[1];
		if ( lane == 3u || sent + 1u == active.modes ) {
			const size_t base = mask + ( sent / 4u ) * stride;
			for ( int n = 0; n < g.nodes(); n += 4 ) {
				V4 value{};
				for ( int a = 0; a < 4 && n + a < g.nodes(); ++a ) {
					const auto f = nodes[g.nodeFirst() + n + a];
					unsigned bits = 0;
					for ( unsigned l = 0; l <= lane; ++l )
						bits |= gains[l].codeAt( f ) << ( 6u * l );
					value[a] = float( bits );
				}
				dst[base + size_t( n / 4 )] = value;
			}
		}
		++sent;
	}
}
template <class Add, class Real> static void digestGravity( const Grid& g, const Add& add, const Real& real ) {
	if ( g.gravityDigest )
		add( g.gravityDigest );
	if ( !g.gravity.modes )
		return;
	const auto& state = g.gravity.sea.state;
	add( g.gravity.modes );
	real( state.down );
	for ( const auto& q : state.wave ) {
		add( std::bit_cast<uint64_t>( q.phase ) );
		add( std::bit_cast<uint64_t>( q.along ) );
		add( std::bit_cast<uint64_t>( q.cross ) );
		add( std::bit_cast<uint64_t>( q.shutter ) );
		real( q.power );
		real( q.speed2 );
		real( q.frontM );
		real( q.groundMps );
		real( q.loss );
		real( q.shape );
	}
}

public:
static constexpr size_t maxGravityWords =
	maxBoxes * ( 1u + 2u * water::gravityModes ) + 2u * ( ( maxNodes + 3u * maxBoxes ) / 4u );
float gravityEnvelopeCm() const noexcept {
	float result = 0;
	for ( int i = 0; i < size_; ++i )
		result = std::max( result, grid_[i].gravity.sea.state.envelopeCm );
	return result;
}
// A single-cell compact page reuses the same evaluator as actual
// submission, including the C1 gradient of the amplitude support.
water::WindSample gravitySample( V3 pCm, bool geometry = false ) const {
	if ( !within( pCm, 1.e7f ) )
		return {};
	const int i = column( pCm );
	if ( i < 0 || !grid_[i].gravity.modes )
		return {};
	const auto& g = grid_[i];
	const auto& active = g.gravity;
	const auto& state = active.sea.state;
	const V2 delta = pCm.xy - g.box.lowCm.xy;
	const V4 cells{ .01f / g.dx, .01f / g.dy, float( g.nx ), float( g.ny ) };
	auto grid = fluid_gravity::at( cells, delta );
	const unsigned ids[] = { grid.a, grid.a + 1u, grid.b, grid.b + 1u };
	std::array<V4, 2 + 2 * water::gravityModes> page{};
	unsigned out = 0;
	for ( unsigned j = 0; j < water::gravityModes; ++j ) {
		const auto& q = state.wave[j];
		if ( !q.power )
			continue;
		const auto& a = gravityBasis_.axis[j];
		for ( unsigned lane = 0; lane < 4; ++lane ) {
			const auto f = field_.state.gravityFetch[g.nodeFirst() + ids[lane]];
			page[out / 4][lane] += float( q.codeAt( f, gravityBasis_, a ) << ( 6u * ( out & 3u ) ) );
		}
		const auto wave =
			active.mode( gravityBasis_, j, originXcm_ + g.box.lowCm.x, originYcm_ + g.box.lowCm.y );
		page[2 + 2 * out] = wave[0];
		page[3 + 2 * out] = wave[1];
		++out;
	}
	grid.a = 0;
	grid.b = 2;
	grid.stride = 1;
	const auto value =
		fluid_gravity::sampleAt( page.data(), V4{ 2, float( out ), 0, 0 }, delta, grid, V2{}, V2{}, geometry );
	return { value.heightCm, value.slope, value.variance,
			 value.heightVarianceCm2 * ( .0001f * g.box.densityKgM3 * state.down ) +
				 value.variance * response( g ).tensionNm };
}

private:
