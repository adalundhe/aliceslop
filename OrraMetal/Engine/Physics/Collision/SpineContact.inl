// A straight rigid spine plus a radius. Minimise distance to the box in
// its own frame. Cutting at slab crossings leaves at most seven quadratic
// pieces. For a parallel flank keep both limits of the minimizing interval,
// otherwise a long member can acquire a spurious torque at its first end.
struct SpineContact {
	Gap gap;
	float lo, hi; // centimetres along A's local Z
};
inline SpineContact spineContact( const Frame& a, const Frame& b ) {
	using D = simd_double3;
	const auto wide = []( V3 v ) -> D { return { v.x, v.y, v.z }; };
	const auto asV = []( D v ) -> V3 { return { float( v.x ), float( v.y ), float( v.z ) }; };
	const D d = wide( a.centre ) - wide( b.centre ), direction = wide( a.axis( 2 ) );
	D p{}, v{};
	for ( int k = 0; k < 3; ++k ) {
		p[k] = simd_dot( wide( b.axis( k ) ), d );
		v[k] = simd_dot( wide( b.axis( k ) ), direction );
	}
	const D h = b.halfSpineCm ? D{ 0, 0, b.halfSpineCm } : wide( b.half );
	const double radius = a.half.x + ( b.halfSpineCm ? double( b.half.x ) : 0. );
	const double half = a.halfSpineCm;
	double cuts[8] = { -half, half };
	unsigned count = 2;
	for ( int k = 0; k < 3; ++k ) {
		if ( v[k] == 0 )
			continue;
		for ( double end : { -h[k], h[k] } ) {
			const double t = ( end - p[k] ) / v[k];
			if ( t <= -half || t >= half )
				continue;
			unsigned i = count++;
			while ( cuts[i - 1] > t ) {
				cuts[i] = cuts[i - 1];
				--i;
			}
			cuts[i] = t;
		}
	}
	double best = std::numeric_limits<double>::infinity(), first = -half, last = -half;
	D normal{};
	for ( unsigned k = 1; k < count; ++k ) {
		const double left = cuts[k - 1], right = cuts[k];
		if ( right <= left )
			continue;
		const D middle = p + ( .5 * ( left + right ) ) * v;
		double scale = 0., slope = 0.;
		for ( int j = 0; j < 3; ++j )
			if ( std::abs( middle[j] ) > h[j] ) {
				scale += v[j] * v[j];
				slope += v[j] * ( p[j] - std::copysign( h[j], middle[j] ) );
			}
		const double t = scale ? std::clamp( -slope / scale, left, right ) : left;
		const D c = p + t * v;
		const D delta = c - simd_clamp( c, -h, h );
		const double square = simd_length_squared( delta );
		// At identical boundary minima take the longer support.
		if ( square < best || ( !scale && square == best ) ) {
			best = square;
			first = t;
			last = scale ? t : right;
			normal = delta;
		}
	}
	double gap = 0;
	if ( best > 1.e-16 ) {
		gap = std::sqrt( best );
		normal /= gap;
	} else {
		// The spine enters the solid. The separating axes of a segment
		// and a box are face normals and the segment x edge directions.
		// Inflating that convex difference by a ball adds just its radius.
		gap = -std::numeric_limits<double>::infinity();
		auto test = [&]( D n ) {
			const double sq = simd_length_squared( n );
			if ( sq < 1.e-24 )
				return;
			n /= std::sqrt( sq );
			const double side = simd_dot( n, p );
			const double depth =
				std::abs( side ) - simd_dot( simd_abs( n ), h ) - half * std::abs( simd_dot( n, v ) );
			if ( depth > gap ) {
				gap = depth;
				normal = side < 0 ? -n : n;
			}
		};
		for ( int k = 0; k < 3; ++k ) {
			D n{};
			n[k] = 1.;
			test( n );
			test( simd_cross( n, v ) );
		}
		// Clip the spine at the minimum separating translation. Both ends
		// survive on a parallel face, one when the spine pierces a corner.
		const double slope = simd_dot( v, normal );
		if ( std::abs( slope ) > 1.e-10 ) {
			first = last = std::copysign( half, -slope );
		} else {
			double lo = -half, hi = half;
			const D start = p - gap * normal;
			for ( int j = 0; j < 3; ++j )
				if ( std::abs( v[j] ) > 1.e-12 ) {
					const double t0 = ( -h[j] - start[j] ) / v[j], t1 = ( h[j] - start[j] ) / v[j];
					lo = std::max( lo, std::min( t0, t1 ) );
					hi = std::min( hi, std::max( t0, t1 ) );
				}
			if ( lo <= hi ) {
				first = lo;
				last = hi;
			} else
				first = last = std::clamp( .5 * ( lo + hi ), -half, half );
		}
	}
	const V3 n = simd_normalize( simd_mul( b.axes, asV( normal ) ) );
	return { { n, float( gap - radius ), -2 }, float( first ), float( last ) };
}
