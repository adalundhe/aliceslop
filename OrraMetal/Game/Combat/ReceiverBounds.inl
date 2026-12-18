// Immutable broad data for each fitted receiver chart. The exact pose
// remains ReceivingSkin::at, including its corrective order and gathers.
private:
using Envelope = std::pair<V3, V3>;
GloveBounds gloveBoxes;
std::vector<GloveBounds::Range> hands[2];
std::vector<Envelope> rigid[3];

void fitAccessories() {
	for ( const auto& group : index.clusters ) {
		if ( group.site == anatomy::Head )
			continue;
		const auto& node = index.nodes[group.top];
		if ( group.site == anatomy::HandL || group.site == anatomy::HandR ) {
			hands[group.site == anatomy::HandR].push_back(
				gloveBoxes.append( *this, node.first, node.count, firstGlove, bindings, fields ) );
			continue;
		}
		if ( !anatomy::carried( group.site ) )
			throw std::logic_error( "Unbound receiver cluster" );
		V3 lo = bind( index.keys[group.first] ), hi = lo;
		for ( uint32_t i = 1; i < group.count; ++i ) {
			const auto p = bind( index.keys[group.first + i] );
			lo = simd_min( lo, p );
			hi = simd_max( hi, p );
		}
		rigid[group.site - anatomy::CuffL].push_back( { lo, hi } );
	}
}

public:
Envelope clusterBounds( const SurfaceIndex::Cluster& group, const ReceivingPose& pose ) const {
	if ( group.site == anatomy::Head )
		return headBounds( group.ordinal, pose );
	if ( group.site == anatomy::HandL || group.site == anatomy::HandR )
		return gloveBoxes.at( hands[group.site == anatomy::HandR][group.ordinal], pose.hands );
	const M4& frame =
		group.site == anatomy::Carried ? pose.carried : pose.forearm[group.site == anatomy::CuffR];
	const auto& [l, h] = rigid[group.site - anatomy::CuffL][group.ordinal];
	V3 low = frame.columns[3].xyz, high = low, mag = simd_abs( low );
	for ( int j = 0; j < 3; ++j ) {
		V3 a = frame.columns[j].xyz * float( l[j] ), b = frame.columns[j].xyz * float( h[j] );
		low += simd_min( a, b );
		high += simd_max( a, b );
		mag += simd_max( simd_abs( a ), simd_abs( b ) );
	}
	const V3 pad = ( mag + 1.f ) * ( 16.f * std::numeric_limits<float>::epsilon() );
	return { low - pad, high + pad };
}
