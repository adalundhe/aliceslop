// The export contains Blender's constrained finger command and the
// independent input in Raw. Use the evaluated channels once. Do not
// add the finger flexors, grip and wrist tenodesis a second time.
namespace {
HandKey listeningHand( const OrraNightIdle::FSide& sample, const OrraWindow::FSide& frame,
					   const OrraWindow::FSide& first, float seam, float share ) {
	HandKey key;
	auto read = [&]( float OrraWindow::FSide::* field ) {
		return share * std::lerp( frame.*field, first.*field, seam );
	};
	key.grip = read( &OrraWindow::FSide::Grip );
	key.cup = read( &OrraWindow::FSide::Cup );
	key.oppose = read( &OrraWindow::FSide::Oppose );
	key.clear = read( &OrraWindow::FSide::ThumbClearance );
	key.wrap = read( &OrraWindow::FSide::ThumbWrap );
	key.roll[1] = read( &OrraWindow::FSide::IndexCurl );
	key.roll[2] = read( &OrraWindow::FSide::MiddleCurl );
	key.roll[3] = read( &OrraWindow::FSide::RingCurl );
	key.roll[4] = read( &OrraWindow::FSide::LittleCurl );
	for ( int d = 0; d < 5; d++ ) {
		key.base[d] = share * sample.Finger[d][0];
		key.middle[d] = share * sample.Finger[d][1];
		key.tip[d] = share * sample.Finger[d][2];
		key.spread[d] = share * sample.Finger[d][3];
	}
	return key;
}
V3 handCm( FVector v ) {
	return V3{ float( v.X ), float( v.Y ), float( v.Z ) };
}
HandJoint dualHand( V4 q, V3 t ) {
	return { q, simd_make_float4( q.w * t + simd_cross( t, q.xyz ), -simd_dot( t, q.xyz ) ) };
}
HandJoint dualHand( const M4& m ) {
	return dualHand( simd_normalize( simd_quaternion( m ) ).vector, m.columns[3].xyz );
}
} // namespace
HandBasis poseDigits( int side, const HandKey& command, const M4& forearm, const M4& wrist ) {
	using namespace OrraGlove;
	if ( side < 0 || side > 1 )
		throw std::out_of_range( "Nell hand index" );
	HandBasis h{};
	h.bone[0] = dualHand( wrist );
	h.bone[20] = dualHand( forearm );
	auto turn = []( FVector axis, float degrees ) {
		return simd_quaternion( degrees * float( M_PI / 180. ), simd_normalize( handCm( axis ) ) );
	};
	auto signedUnit = []( float x ) { return std::clamp( x, -1.f, 1.f ); };
	auto unit = []( float x ) { return std::clamp( x, 0.f, 1.f ); };
	auto gain = [&]( int i, float value ) { h.gain[i / 4][i % 4] = value; };
	auto glide = []( float x ) { return x > 0 ? x : .34f * x; };
	for ( int d = 0; d < 5; d++ ) {
		auto parent = h.bone[0];
		auto link = [&]( int i, float x, float y, float z ) {
			const auto& b = Bones[side][d][i];
			const V3 hinge = handCm( b.Head );
			auto local = simd_mul( turn( b.Z, z ), simd_mul( turn( b.Y, y ), turn( b.X, x ) ) );
			const V4 q = simd_normalize( simd_mul( simd_quaternion( parent.q ), local ) ).vector;
			const V3 t = handPoint( parent, hinge ) - handTurn( q, hinge );
			parent = dualHand( q, t );
			if ( d || i )
				h.bone[4 * d + i] = parent;
		};
		float base = signedUnit( command.base[d] ), tip = signedUnit( command.tip[d] );
		float middle = d ? signedUnit( command.middle[d] ) : tip;
		float spread = signedUnit( command.spread[d] ) * Spread[side][d];
		if ( !d ) {
			float add[7];
			for ( int k = 0; k < 7; k++ )
				add[k] =
					unit( command.clear ) * std::lerp( Clear[side][k], Wrap[side][k], unit( command.wrap ) );
			for ( int k = 0; k < 3; k++ )
				add[k] += signedUnit( command.oppose ) * Oppose[side][k];
			base = signedUnit( base - add[3] / 36.f );
			middle = tip = signedUnit( tip - add[6] / 79.f );
			link( 0, add[0], add[1], add[2] );
			link( 1, -36.f * base, add[4], add[5] + spread );
			link( 2, -79.f * tip, 0, 0 );
			h.bone[3] = parent; // NG01 omits the absent thumb middle
		} else {
			const auto& fit = Curl[side][d - 1];
			auto bend = [&]( float v, int k ) {
				return -v * ( v > 0.f ? std::lerp( Positive[side][k], fit[k], v * v ) : Negative[side][k] );
			};
			float lateral = unit( command.roll[d] );
			link( 0, Cup[d] * signedUnit( command.cup + .5f * command.grip ), 0, 0 );
			link( 1, bend( base, 0 ), lateral * fit[3], spread + lateral * fit[4] );
			link( 2, bend( middle, 1 ), 0, 0 );
			link( 3, bend( tip, 2 ), 0, 0 );
		}
		// Direct mappings of the existing Night corrective targets.
		gain( d, unit( .76f * base + .51f * middle ) );
		float gather = unit( .74f * base + .34f * middle );
		gain( 5 + d, gather * gather * ( 3.f - 2.f * gather ) );
		gain( 10 + d, std::clamp( 1.15f * base + .42f * middle, -.52f, 1.f ) );
		gain( 15 + d, glide( middle ) );
		gain( 20 + d, glide( tip ) );
	}
	gain( 25, signedUnit( command.cup + .55f * command.base[4] + .3f * command.base[3] ) );
	return h;
}
V3 digitPoint( const HandBasis& h, int side, int digit, int joint ) {
	if ( side < 0 || side > 1 || digit < 0 || digit >= 5 || joint < 0 || joint >= 4 )
		throw std::out_of_range( "Nell finger joint" );
	const int j = digit ? std::min( 3, joint + 1 ) : std::min( 2, joint + 1 );
	const auto& bone = OrraGlove::Bones[side][digit][j];
	return handPoint( h.bone[4 * digit + j], handCm( joint >= ( digit ? 3 : 2 ) ? bone.Tail : bone.Head ) );
}
V3 Rig::digitCm( int side, int digit, int joint ) const {
	if ( side < 0 || side > 1 )
		throw std::out_of_range( "Nell digit side" );
	return digitPoint( hands.side[side], side, digit, joint );
}
