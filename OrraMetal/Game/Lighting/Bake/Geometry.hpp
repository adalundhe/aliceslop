#pragma once
#include "Game/Lighting/Bake/Panes.hpp"
#include <algorithm>
#include <cmath>
#include <span>

namespace orra::bake::transfer {
inline constexpr int pitch[3]{ 1, Width, Width* Width };
inline constexpr int limit[3]{ Width, Width, Height };
inline constexpr int count = Width * Width * Height;
inline constexpr float precision = 4096.f;
inline int address( int x, int y, int z ) {
	return x + Width * ( y + Width * z );
}
inline V3 probe( int i ) {
	return V3{ float( i % Width ), float( i / Width % Width ), float( i / ( Width * Width ) ) } + .5f;
}
inline constexpr float invPrecision = 1.f / precision;
inline float fixed( float x ) {
	return std::round( x * precision ) * invPrecision;
}
inline uint32_t colour( V3 tint, float projectedArea ) {
	auto channel = []( float v ) { return uint32_t( .5f + 255.f * std::clamp( v, 0.f, 1.f ) ); };
	const auto rank = std::min( 255u, 1u + unsigned( projectedArea / ( .125f * PitchCm * PitchCm ) ) );
	return channel( tint.x ) | ( channel( tint.y ) << 8 ) | ( channel( tint.z ) << 16 ) | ( rank << 24 );
}

// Cut the exact projected rectangle only after proving the pair of
// triangles covers it. Other triangles keep their centre-sampled faces.
// Quantization happens once in parcel space. An origin shift by twenty
// cells is then exact even for a sloping barrier.
struct Panel {
	uint16_t axis, errorSteps;
	uint32_t paint;
	float d, du, dv;
	float u, U, v, V;
	int b() const { return ( axis + 1 ) % 3; }
	int c() const { return ( axis + 2 ) % 3; }
	float at( float x, float y ) const { return d + du * x + dv * y; }
	float side( V3 p ) const { return p[axis] - at( p[b()], p[c()] ); }
	// Specialize the three finite-plane coordinate permutations. The
	// common axial case needs no slope terms or dynamic SIMD subscripts.
	template <int a> float crossing( V3 p, V3 ray, float from, float until, float range ) const {
		constexpr int i = ( a + 1 ) % 3, j = ( a + 2 ) % 3;
		float den = ray[a], num = d - p[a];
		if ( !aligned() ) {
			den -= du * ray[i];
			den -= dv * ray[j];
			num = at( p[i], p[j] ) - p[a];
		}
		if ( den == 0.f )
			return -1.f;
		const float t = num / den;
		if ( t < 0.f || t < from - .00001f || t > until + .00001f || t >= range )
			return -1.f;
		const float x = p[i] + ray[i] * t, y = p[j] + ray[j] * t;
		return x >= u && x <= U && y >= v && y <= V ? t : -1.f;
	}
	float intersection( V3 p, V3 ray, float from, float until, float range ) const {
		switch ( axis ) {
			case 0:
				return crossing<0>( p, ray, from, until, range );
			case 1:
				return crossing<1>( p, ray, from, until, range );
			default:
				return crossing<2>( p, ray, from, until, range );
		}
	}
	bool contains( V3 p ) const { return p[b()] >= u && p[b()] <= U && p[c()] >= v && p[c()] <= V; }
	bool aligned() const { return du == 0.f && dv == 0.f; }
	V3 normal() const {
		V3 result{};
		result[axis] = 1.f;
		result[b()] = -du;
		result[c()] = -dv;
		return aligned() ? result : simd_normalize( result );
	}
	bool separates( V3 p, V3 q ) const {
		const float a = side( p ), e = side( q );
		return ( a >= 0.f ) != ( e >= 0.f ) && contains( p + ( a / ( a - e ) ) * ( q - p ) );
	}
	bool translate( V3 base ) {
		d += base[axis] - du * base[b()] - dv * base[c()];
		u = std::max( 0.f, u + base[b()] );
		U = std::min( float( limit[b()] ), U + base[b()] );
		v = std::max( 0.f, v + base[c()] );
		V = std::min( float( limit[c()] ), V + base[c()] );
		if ( u >= U || v >= V )
			return false;
		const float l = d + std::min( du * u, du * U ) + std::min( dv * v, dv * V );
		const float h = d + std::max( du * u, du * U ) + std::max( dv * v, dv * V );
		return h >= 0.f && l < float( limit[axis] );
	}
	// A finite panel excludes an association only if the entire
	// luminous box lies on the far side. Its convex tangent rectangle
	// must also contain the fixture and the whole box. A central rib,
	// a close backing or a clipped projection is insufficient.
	bool obscures( V3 fixture, V3 low, V3 high ) const {
		const int a = axis, i = b(), j = c();
		const float guard = float( errorSteps ) / precision, margin = 1.f / precision;
		if ( std::min( low[i], fixture[i] ) < u + margin || std::max( high[i], fixture[i] ) > U - margin ||
			 std::min( low[j], fixture[j] ) < v + margin || std::max( high[j], fixture[j] ) > V - margin )
			return false;
		const float lamp = side( fixture );
		if ( lamp > guard ) {
			const float upper =
				high[a] - d - std::min( du * low[i], du * high[i] ) - std::min( dv * low[j], dv * high[j] );
			return upper < -guard;
		}
		if ( lamp < -guard ) {
			const float lower =
				low[a] - d - std::max( du * low[i], du * high[i] ) - std::max( dv * low[j], dv * high[j] );
			return lower > guard;
		}
		return false;
	}

	static bool capture( std::vector<Panel>& panels, const Vertex& a, const Vertex& b, const Vertex& c,
						 const Vertex& e ) {
		// True consumes the pair, including two provably irrelevant
		// triangles. Both original triangles have the same first vertex.
		// Glass goes through the pane collector even when too hot or
		// dark for transport. Both triangles must validate their lamp tag.
		if ( a.p.w == 45.f )
			return false;
		if ( a.c.w > 0.f || !City::opaqueForGas( a ) )
			return true;
		if ( a.p.w != b.p.w || a.p.w != c.p.w || a.p.w != e.p.w || simd_any( a.c != b.c ) ||
			 simd_any( a.c != c.c ) || simd_any( a.c != e.c ) )
			return false;
		V3 ab = b.p.xyz - a.p.xyz, ae = e.p.xyz - a.p.xyz;
		if ( simd_reduce_max( simd_abs( a.p.xyz + ab + ae - c.p.xyz ) ) > .001f )
			return false;
		const V3 cross = simd_cross( ab, ae ), area = simd_abs( cross );
		const unsigned k = area.x >= area.y && area.x >= area.z ? 0u : area.y >= area.z ? 1u : 2u;
		constexpr float minimum = .125f * PitchCm * PitchCm;
		if ( area[k] < minimum ) {
			// Test both actual triangles in case the fitted parallelogram
			// falls just below the cutoff and one triangle survives it.
			const V3 ac = c.p.xyz - a.p.xyz;
			return simd_reduce_max( simd_abs( simd_cross( ab, ac ) ) ) < minimum &&
				   simd_reduce_max( simd_abs( simd_cross( ac, ae ) ) ) < minimum;
		}
		int i = ( k + 1 ) % 3, j = ( k + 2 ) % 3;
		if ( !( ( ab[i] == 0 && ae[j] == 0 ) || ( ab[j] == 0 && ae[i] == 0 ) ) )
			return false;
		constexpr float invPitch = 1.f / PitchCm;
		const V3 lo = simd_min( a.p.xyz, c.p.xyz ) * invPitch, hi = simd_max( a.p.xyz, c.p.xyz ) * invPitch;
		const float zMin = std::min( std::min( a.p.z, b.p.z ), std::min( c.p.z, e.p.z ) );
		const float zMax = std::max( std::max( a.p.z, b.p.z ), std::max( c.p.z, e.p.z ) );
		if ( zMin > Height * PitchCm / 2 || zMax < -Height * PitchCm / 2 )
			return true;
		const V3 tint = a.c.xyz * ( a.p.w == 44 ? .18f : 1.f );
		if ( !std::isfinite( simd_reduce_add( tint ) + area[k] ) || !simd_all( lo > -127.f ) ||
			 !simd_all( hi < 127.f ) || !simd_all( simd_abs( b.p.xyz ) < 127.f * PitchCm ) ||
			 !simd_all( simd_abs( e.p.xyz ) < 127.f * PitchCm ) )
			throw std::invalid_argument( "Invalid static lighting panel" );
		const float invCrossK = ( cross[i] == 0.f && cross[j] == 0.f ) ? 0.f : ( -1.f / cross[k] );
		const float du = invCrossK == 0.f ? 0.f : fixed( cross[i] * invCrossK );
		const float dv = invCrossK == 0.f ? 0.f : fixed( cross[j] * invCrossK );
		const V3 midpoint = ( a.p.xyz + c.p.xyz ) * ( .5f * invPitch );
		const float d = fixed( midpoint[k] - du * midpoint[i] - dv * midpoint[j] );
		Panel panel{ uint16_t( k ),
					 0,
					 colour( tint, area[k] ),
					 d,
					 du,
					 dv,
					 fixed( lo[i] ),
					 fixed( hi[i] ),
					 fixed( lo[j] ),
					 fixed( hi[j] ) };
		if ( panel.u >= panel.U || panel.v >= panel.V )
			return false;
		// A plane residual is affine. Its maximum absolute value on
		// the two triangles occurs at a vertex. Add two steps for local
		// coordinate arithmetic and the finite precision of mesh points.
		if ( panel.aligned() && ab[k] == 0.f && ae[k] == 0.f && a.p[k] == c.p[k] )
			panel.errorSteps = 3;
		else {
			float error = 0.f;
			for ( V3 corner : std::array<V3, 4>{ a.p.xyz, b.p.xyz, c.p.xyz, e.p.xyz } )
				error = std::max( error, std::abs( panel.side( corner / PitchCm ) ) );
			if ( !( error < 1.f ) )
				throw std::invalid_argument( "Invalid panel fit" );
			panel.errorSteps = uint16_t( 2 + std::ceil( error * precision ) );
		}
		panels.push_back( panel );
		return true;
	}
};
static_assert( sizeof( Panel ) == 9 * sizeof( uint32_t ) );

// A structural triangle always has rank >= 2. Top byte 1 is reserved
// for a resolved rectangle. Bit 23 marks a complete aligned face. The low 16 bits contain its panel ID.
inline constexpr uint32_t flag = 1u << 24;
inline constexpr uint32_t regular = 1u << 23;
inline bool exact( uint32_t link ) {
	return ( link >> 24 ) == 1u;
}
inline bool gridFace( uint32_t wall ) {
	return wall && ( !exact( wall ) || ( wall & regular ) );
}
struct Cell {
	uint32_t wall[3]{};
	uint32_t head{};
};
struct Link {
	uint32_t panel, next;
};
static_assert( sizeof( Cell ) == 16 && sizeof( Link ) == 8 );
struct Geometry {
	std::vector<Cell> cells = std::vector<Cell>( count );
	std::vector<Panel> panels;
	std::vector<Link> links;
	const Panel& resolve( uint32_t wall ) const { return panels[wall & 65535u]; }
	uint32_t paint( uint32_t wall ) const { return exact( wall ) ? resolve( wall ).paint : wall; }
	// Between key and key-pitch[axis]. Zero for open. Otherwise
	// linear RGB8 in bits 0..23 and a nonzero priority in bits 24..31.
	// A finite panel covers this centre path, not necessarily the full cell.
	uint32_t wall( int key, int axis ) const { return paint( cells[key].wall[axis] ); }
	void mark( int key, int axis, uint32_t code, uint32_t rank ) {
		auto& value = cells[key].wall[axis];
		// Off-grid candidates have their own intersection list. A grid
		// crossing has none and must survive a larger displaced sheet.
		if ( gridFace( code ) != gridFace( value ) ) {
			if ( gridFace( code ) )
				value = code;
		} else if ( rank > paint( value ) )
			value = code;
	}
	void raster( int key, int axis, uint32_t tint ) { mark( key, axis, tint, tint ); }
	void insert( int key, uint32_t id ) {
		links.push_back( { id, cells[key].head } );
		cells[key].head = uint32_t( links.size() );
	}
	bool blocked( int key, V3 p, V3 q ) const {
		for ( auto k = cells[key].head; k; ) {
			const auto& link = links[k - 1];
			if ( panels[link.panel].separates( p, q ) )
				return true;
			k = link.next;
		}
		return false;
	}
	void append( Panel q, V3 base ) {
		if ( !q.translate( base ) )
			return;
		// Bound pathological input before growing the scratch bins.
		constexpr size_t maxPanels = 65536, maxLinks = 8 * count;
		if ( panels.size() >= maxPanels )
			throw std::length_error( "Too many static light panels" );
		const auto id = uint32_t( panels.size() );
		panels.push_back( q );
		const int a = q.axis, b = q.b(), c = q.c();
		const int lastU = std::min( limit[b] - 1, int( q.U ) ), lastV = std::min( limit[c] - 1, int( q.V ) );
		if ( q.aligned() ) {
			// A plane has one constant axial cut. Keep complete grid
			// faces on the cheap DDA path. Only the clipped rim needs
			// finite-intersection bins on either side of an exact face.
			const int cell = int( q.d ), k = int( std::ceil( q.d - .5f ) );
			const bool aligned = q.d == float( cell );
			for ( int y = int( q.v ); y <= lastV; ++y ) {
				const int start = pitch[c] * y;
				const bool whole = aligned && float( y ) >= q.v && float( y + 1 ) <= q.V;
				const bool centre = y + .5f >= q.v && y + .5f <= q.V && k < limit[a];
				for ( int x = int( q.u ); x <= lastU; ++x ) {
					const int row = start + pitch[b] * x;
					if ( whole && float( x ) >= q.u && float( x + 1 ) <= q.U ) {
						mark( row + cell * pitch[a], a, ( flag | regular ) + id, q.paint );
						continue;
					}
					if ( centre && x + .5f >= q.u && x + .5f <= q.U )
						mark( row + k * pitch[a], a, flag + id, q.paint );
					const bool earlier = aligned && cell > 0;
					if ( links.size() + 1 + size_t( earlier ) > maxLinks )
						throw std::length_error( "Too many static light crossings" );
					if ( earlier )
						insert( row + ( cell - 1 ) * pitch[a], id );
					insert( row + cell * pitch[a], id );
				}
			}
			return;
		}
		const float radius = .5f * ( std::abs( q.du ) + std::abs( q.dv ) );
		for ( int y = int( q.v ); y <= lastV; ++y )
			for ( int x = int( q.u ); x <= lastU; ++x ) {
				const int row = pitch[b] * x + pitch[c] * y;
				const float mid = q.at( x + .5f, y + .5f );
				int k = int( std::ceil( mid - .5f ) );
				if ( unsigned( k ) < unsigned( limit[a] ) && x + .5f >= q.u && x + .5f <= q.U &&
					 y + .5f >= q.v && y + .5f <= q.V )
					mark( row + k * pitch[a], a, flag + id, q.paint );
				const int hi = std::min( limit[a] - 1, int( std::floor( mid + radius ) ) );
				const int lo = std::max( 0, int( std::floor( mid - radius - .00001f ) ) );
				if ( lo > hi )
					continue;
				if ( links.size() + size_t( hi - lo + 1 ) > maxLinks )
					throw std::length_error( "Too many static light crossings" );
				for ( int z = lo; z <= hi; ++z ) {
					const int key = row + z * pitch[a];
					insert( key, id );

					// A sloped panel can cross a horizontal probe link as well.
					V3 p{};
					p[a] = z + .5f;
					p[b] = x + .5f;
					p[c] = y + .5f;
					for ( int k : { b, c } ) {
						const int sign = ( q.side( p ) >= 0.f ) == ( ( k == b ? q.du : q.dv ) >= 0.f ) ? 1 : -1;
						V3 other = p;
						other[k] += float( sign );
						if ( other[k] < 0.f || other[k] >= limit[k] || !q.separates( p, other ) )
							continue;
						mark( sign > 0 ? key + pitch[k] : key, k, flag + id, q.paint );
					}
				}
			}
	}

	// Fraction of the donor-centred unit cube whose segment from the
	// donor hits this projected rectangle before the segment endpoint.
	// The plane lies a distance h in [0,1/2] from the donor along axis a.
	// Project an opposite-side strip at distance r >= h onto the plane.
	// Each clipped 1D factor is piecewise affine in r. Their product is
	// piecewise quadratic. Integrate exactly on the resulting intervals.
	static double stolen( double h, double loU, double hiU, double loV, double hiV ) {
		if ( h >= .5 )
			return 0.;
		if ( h <= 0. )
			return loU <= 0. && hiU > 0. && loV <= 0. && hiV > 0. ? .5 : 0.;
		double cuts[6] = { h, .5 };
		int n = 2;
		for ( double edge : { loU, hiU, loV, hiV } ) {
			if ( edge == 0 )
				continue;
			double t = .5 * h / std::abs( edge );
			if ( t > h && t < .5 )
				cuts[n++] = t;
		}
		std::sort( cuts, cuts + n );
		auto footprint = [&]( double t ) {
			auto interval = [&]( double b ) { return std::clamp( .5 + b * t / h, 0., 1. ); };
			return ( interval( hiU ) - interval( loU ) ) * ( interval( hiV ) - interval( loV ) );
		};
		double f = 0;
		for ( int i = 1; i < n; ++i ) {
			double a = cuts[i - 1], b = cuts[i];
			f += ( b - a ) * ( footprint( a ) + 4. * footprint( .5 * ( a + b ) ) + footprint( b ) ) / 6.;
		}
		return f;
	}

	// A segment in a cut cell belongs to the accessible side. Never
	// move the emitter or donate to the far side of another separator.
	int recipient( int index, V3 point ) const {
		if ( !cells[index].head )
			return index;
		V3 to = probe( index );
		int target = index;
		unsigned changed = 0;
		for ( auto k = cells[index].head; k; ) {
			const auto link = links[k - 1];
			k = link.next;
			const auto& panel = panels[link.panel];
			int axis = int( panel.axis );
			if ( changed & ( 1u << axis ) || !panel.separates( point, to ) )
				continue;
			const int sign = panel.side( point ) >= 0.f ? 1 : -1;
			to[axis] += float( sign );
			if ( to[axis] < 0.f || to[axis] >= limit[axis] )
				return -1;
			target += sign * pitch[axis];
			changed |= 1u << axis;
		}
		if ( changed ) {
			if ( blocked( index, point, to ) || blocked( target, point, to ) )
				return -1;
			if ( std::has_single_bit( changed ) ) {
				if ( gridFace( cells[std::max( index, target )].wall[std::countr_zero( changed )] ) )
					return -1;
			} else {
				const V3 delta = to - probe( index );

				for ( unsigned bits = changed;; bits = ( bits - 1 ) & changed ) {
					int current = index;
					for ( int a = 0; a < 3; ++a )
						if ( bits & ( 1u << a ) )
							current += int( delta[a] ) * pitch[a];
					if ( bits && bits != changed && blocked( current, point, to ) )
						return -1;
					for ( unsigned axes = changed ^ bits; axes; axes &= axes - 1u ) {
						int axis = std::countr_zero( axes );
						int face = current + ( delta[axis] > 0.f ? pitch[axis] : 0 );
						if ( gridFace( cells[face].wall[axis] ) )
							return -1;
					}
					if ( !bits )
						break;
				}
			}
		}
		return target;
	}
	// A full aligned cut shifts a fraction of one cell across the next
	// centre link. The four intervals are the finite projected support.
	// When a panel edge clips the cell, integrate the projected square.
	static float displacement( const Panel& panel, V3 p ) {
		const int a = panel.axis, b = panel.b(), c = panel.c();
		float shift = panel.at( p[b], p[c] ) - ( p[a] - .5f );
		if ( !panel.aligned() || shift == 0.f )
			return shift;
		if ( p[b] - .5f >= panel.u && p[b] + .5f <= panel.U && p[c] - .5f >= panel.v && p[c] + .5f <= panel.V )
			return shift;
		return std::copysign( float( stolen( .5 - std::abs( shift ), panel.u - p[b], panel.U - p[b],
											 panel.v - p[c], panel.V - p[c] ) ),
							  shift );
	}
	std::vector<float> volumes() const {
		std::vector<float> result( count, 1.f );
		const Cell* cellPtr = cells.data();
		float* resPtr = result.data();
		for ( int i = 0; i < count; ++i ) {
			const auto& w = cellPtr[i].wall;
			if ( ( w[0] | w[1] | w[2] ) == 0u )
				continue;
			for ( int a = 0; a < 3; ++a ) {
				const auto wall = w[a];
				if ( !exact( wall ) || ( wall & regular ) )
					continue;
				const auto& panel = resolve( wall );
				if ( int( panel.axis ) != a )
					continue;
				const V3 p = probe( i );
				if ( p[a] < 1.f )
					continue;
				const auto delta = displacement( panel, p );
				resPtr[i - pitch[a]] *= 1.f + delta;
				resPtr[i] *= 1.f - delta;
			}
		}
		return result;
	}
	// Old pane placement chooses an outer cell along its authored normal.
	// Keep that path when the displacement crosses no actual surface.
	V3 emitter( V3 p, int a, float side ) const {
		V3 placed = p;
		placed[a] = std::round( p[a] ) + .0001f * side;
		if ( p[a] == std::round( p[a] ) )
			return placed;
		// A projected axial backing and authored glass can coincide.
		// Clear one Q12 step on the emitting side before the segment test.
		p[a] += side / precision;
		if ( std::floor( p[a] ) != std::floor( placed[a] ) ) {
			V3 upper = p;
			upper[a] = std::max( p[a], placed[a] );
			if ( simd_all( upper >= 0.f ) && upper.x < Width && upper.y < Width && upper.z < Height ) {
				int face = address( int( upper.x ), int( upper.y ), int( upper.z ) );
				if ( gridFace( cells[face].wall[a] ) )
					return p;
			}
		}
		for ( auto at : { p, placed } ) {
			if ( simd_any( at < 0.f ) || at.x >= Width || at.y >= Width || at.z >= Height )
				continue;
			int i = address( int( at.x ), int( at.y ), int( at.z ) );
			if ( blocked( i, p, placed ) )
				return p;
		}
		return placed;
	}

	struct Hit {
		float distance;
		int axis;
		uint32_t paint;
		const transfer::Panel* panel = nullptr;
	};
	template <bool collect, class Output>
	Hit trace( Output flux, V3 start, V3 direction, float range, V4 energy ) const {

		if constexpr ( collect ) {
			if ( !flux.begin( energy ) )
				return { 0.f, 0, flag };
		}
		int cell[3], step[3], wallOffset[3];
		float next[3], delta[3];
		for ( int j = 0; j < 3; j++ ) {
			cell[j] = int( start[j] );
			bool forward = direction[j] > 0.f;
			step[j] = forward ? pitch[j] : -pitch[j];
			wallOffset[j] = forward ? pitch[j] : 0;
			delta[j] = 1.f / std::max( std::abs( direction[j] ), 1.e-12f );
			const float phase = start[j] - float( cell[j] );
			next[j] = direction[j] == 0.f ? INFINITY : delta[j] * ( forward ? 1.f - phase : phase );
		}
		const Cell* cellPtr = cells.data();
		const Link* linkPtr = links.data();
		const Panel* panelPtr = panels.data();
		int here = address( cell[0], cell[1], cell[2] );
		float from = 0.f;
		for ( ;; ) {
			// Preserve the original Z,Y,X crossing tie order.
			const float to = std::min( next[2], std::min( next[0], next[1] ) );
			float end = std::min( to, range );
			const transfer::Panel* winner = nullptr;
			// Signed first hit inside this bin only. Never march every panel
			// in the district or snap a point source through its own wall.
			const uint32_t head = cellPtr[here].head;
			for ( auto k = head; k; ) {
				const auto link = linkPtr[k - 1];
				k = link.next;
				const auto& panel = panelPtr[link.panel];
				const float d = panel.intersection( start, direction, from, end, range );
				if ( d < 0.f || ( winner && ( d > end || ( d == end && winner->paint >= panel.paint ) ) ) )
					continue;
				end = std::max( d, from );
				winner = &panel;
			}
			if constexpr ( collect ) {
				if ( end > from ) {
					const int target =
						head ? recipient( here, start + direction * ( ( from + end ) * .5f ) ) : here;
					if ( target >= 0 )
						flux.add( target, energy, end - from );
				}
			}
			if ( winner )
				return { end, int( winner->axis ), winner->paint, winner };
			auto advance = [&]( int axis ) {
				const int there = here + step[axis];
				static_assert( std::has_single_bit( unsigned( Width ) ) );
				const bool outside = axis == 2 ? unsigned( there ) >= unsigned( count )
											   : unsigned( here ^ there ) >= unsigned( pitch[axis + 1] );
				if ( to >= range || outside )
					return Hit{ 0.f, axis, flag };
				const auto wall = cellPtr[here + wallOffset[axis]].wall[axis];
				if ( gridFace( wall ) )
					return Hit{ to, axis, paint( wall ), exact( wall ) ? &panelPtr[wall & 65535u] : nullptr };
				from = to;
				next[axis] += delta[axis];
				here = there;
				return Hit{ 0.f, axis, 0 };
			};
			const auto edge = next[2] <= std::min( next[0], next[1] ) ? advance( 2 )
							  : next[0] < next[1]					  ? advance( 0 )
																	  : advance( 1 );
			if ( edge.paint )
				return edge;
		}
	}

	// Densities are mass divided by accessible volume. The exchange
	// across an open pair i,j is proportional to min(Vi,Vj). Equal and
	// opposite flux preserves the sum and has no effect on flat fields.
	static V4 redistribute( const Cell* cells, const V4* values, const float* volumes, int i ) {
		const float a = volumes[i];
		const V4 base = values[i];
		V4 output = base * .25f;
		auto neighbour = [&]( int face, int j, int axis ) {
			if ( cells[face].wall[axis] )
				return base;
			float b = volumes[j];
			const V4 value = values[j];
			return b >= a ? value : base + ( value - base ) * ( b / a );
		};
		for ( int axis = 0; axis < 3; axis++ ) {
			const int step = pitch[axis];
			output += neighbour( i, i - step, axis ) * .125f;
			output += neighbour( i + step, i + step, axis ) * .125f;
		}
		return output;
	}
};
} // namespace orra::bake::transfer
