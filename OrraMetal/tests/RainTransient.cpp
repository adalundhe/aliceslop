// Read decoded luma on stdin. A thin bright feature present in one frame
// and absent from both neighbours is a review candidate. This can catch a
// glint or a disocclusion as well as rain. No pixels are modified.
#include <vector>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>
int main() {
	constexpr int w = 3840, h = 2160, n = w * h;
	std::vector<uint8_t> a( n ), b( n ), c( n ), mask( n );
	std::vector<int> pending;
	auto read = []( auto& v ) { return std::fread( v.data(), 1, v.size(), stdin ) == v.size(); };
	if ( !read( a ) || !read( b ) )
		return 2;
	int frame = 0, total = 0, peak = 0, worst = 0, shown = 0;
	double longest = 0;
	while ( read( c ) ) {
		++frame;
		for ( int k = 0; k < n; ++k )
			mask[k] = b[k] > std::max( a[k], c[k] ) + 29;
		int count = 0;
		for ( int i = 0; i < n; ++i )
			if ( mask[i] ) {
				pending.clear();
				pending.push_back( i );
				mask[i] = 0;
				double sx = 0, sy = 0, xx = 0, yy = 0, xy = 0;
				int l = w, r = 0, t = h, d = 0;
				for ( size_t j = 0; j < pending.size(); ++j ) {
					const int x = pending[j] % w, y = pending[j] / w;
					sx += x;
					sy += y;
					xx += x * x;
					yy += y * y;
					xy += x * y;
					l = std::min( l, x );
					r = std::max( r, x );
					t = std::min( t, y );
					d = std::max( d, y );
					for ( int dy = -1; dy <= 1; ++dy )
						for ( int dx = -1; dx <= 1; ++dx ) {
							if ( unsigned( x + dx ) >= w || unsigned( y + dy ) >= h )
								continue;
							int next = pending[j] + dy * w + dx;
							if ( mask[next] ) {
								mask[next] = 0;
								pending.push_back( next );
							}
						}
				}
				double len = std::hypot( r - l, d - t );
				if ( len < 30 || r - l < 5 || d - t < 6 )
					continue;
				double m = pending.size();
				xx = xx / m - sx * sx / ( m * m );
				yy = yy / m - sy * sy / ( m * m );
				xy = xy / m - sx * sy / ( m * m );
				double disc = std::hypot( xx - yy, 2 * xy );
				if ( ( xx + yy - disc ) > .008 * ( xx + yy + disc ) || m > len * 8 )
					continue;
				++count;
				if ( len > longest ) {
					longest = len;
					worst = frame;
				}
				if ( shown < 12 || ( frame >= 56 && frame < 60 && len > 65 ) ) {
					std::printf( "f=%d length=%.1f box=[%d %d %d %d]\n", frame, len, l, t, r, d );
					++shown;
				}
			}
		total += count;
		peak = std::max( peak, count );
		a.swap( b );
		b.swap( c );
	}
	std::printf( "Decoded %d checked %d transients %d peak/frame %d longest %.1f at frame %d\n", frame + 2,
				 frame, total, peak, longest, worst );
	return frame != 178;
}
