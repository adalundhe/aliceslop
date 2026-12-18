#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::fibre {
// Material contacts in the groom's frame, in centimetres. The address is
// anatomical. Removing a segment must never give another one its history.
struct Touch {
	// Preserve the original addresses of both hands, including the
	// unused third thumb links. A transverse nail rim follows each bed.
	static constexpr unsigned firstRim = 40, capacity = firstRim + 10;
	static_assert( capacity <= 64 );
	struct Segment {
		V3 a{}, b{};
		float radius{};
	};

private:
	friend struct Sweep;
	std::array<Segment, capacity> items{};
	uint64_t valid{};

public:
	uint64_t mask() const { return valid; }
	bool same( const Touch& other ) const {
		if ( valid != other.valid )
			return false;
		bool equal = true;
		each( [&]( unsigned i, const auto& x ) {
			const auto& y = other.items[i];
			equal &= x.radius == y.radius && simd_all( x.a == y.a ) && simd_all( x.b == y.b );
		} );
		return equal;
	}
	bool contains( unsigned key ) const { return key < capacity && ( valid & ( uint64_t( 1 ) << key ) ); }

	void add( unsigned key, V3 a, V3 b, float radius ) {
		if ( key >= capacity || contains( key ) || !( radius > 0 && radius < 20 ) ||
			 !( simd_length_squared( a ) < 1.e8f && simd_length_squared( b ) < 1.e8f ) )
			throw std::invalid_argument( "Invalid or duplicate hair collider" );
		items[key] = { a, b, radius };
		valid |= uint64_t( 1 ) << key;
	}
	template <class Fn> void each( Fn fn ) const {
		for ( uint64_t bits = valid; bits; bits &= bits - 1 ) {
			const unsigned i = std::countr_zero( bits );
			fn( i, items[i] );
		}
	}
};

inline V2 closest( V3 a, V3 b, V3 c, V3 d ) {
	const V3 axis = b - a, span = d - c, offset = a - c;
	const float l = simd_length_squared( axis ), m = simd_length_squared( span );
	const float dot = simd_dot( axis, span ), u = simd_dot( axis, offset ), v = simd_dot( span, offset );
	const auto sat = []( float x ) { return std::clamp( x, 0.f, 1.f ); };
	const float det = l * m - dot * dot;
	float x = 0.f;
	if ( l > 1.e-10f ) {
		if ( m <= 1.e-10f )
			return V2{ sat( -u / l ), 0 };
		if ( det > 1.e-7f * l * m )
			x = sat( ( dot * v - m * u ) / det );
	}
	float y = m > 1.e-10f ? ( v + dot * x ) / m : 0.f;
	if ( y < 0.f || y > 1.f ) {
		y = sat( y );
		x = l > 1.e-10f ? sat( ( dot * y - u ) / l ) : 0.f;
	}
	return V2{ x, y };
}

struct Sweep {
	struct Contact {
		V3 normal, travel;
		float fraction, along, depth;
	};
	struct Link {
		V3 a, b, da, db, low, high;
		float radius;
		unsigned key;
		bool overlaps( V3 lo, V3 hi ) const { return !simd_any( ( hi < low ) | ( lo > high ) ); }

		// a,b are the current pad endpoints. Follow both *material*
		// coordinates on approach, including glancing edge / edge hits.
		// A new collider has no prior motion. The swept normal is retained
		// when a pad has already crossed a hair by the end of the interval.
		bool contact( V3 oldA, V3 oldB, V3 nextA, V3 nextB, float layer, Contact& out ) const {
			const auto r = radius + layer;
			const auto ab = nextB - nextA, cd = b - a;
			const auto dq = nextA - oldA, ds = nextB - oldB;
			auto uv = closest( nextA, nextB, a, b );
			V3 gap = nextA + uv.x * ab - a - uv.y * cd;
			const float distance = simd_length_squared( gap );
			const auto travel = da + uv.y * ( db - da );
			const auto approach = dq + uv.x * ( ds - dq ) - travel;
			V3 normal = gap;
			const float r2 = r * r;
			if ( distance >= r2 || simd_dot( gap, gap - approach ) <= 0.f ) {
				// Relative speed bound applies to every pair of points on the two links.
				const float reach2 =
					std::max( { simd_length_squared( dq - da ), simd_length_squared( dq - db ),
								simd_length_squared( ds - da ), simd_length_squared( ds - db ) } );
				const float speed = std::sqrt( reach2 );
				if ( speed < 1.e-6f || distance > ( r + speed ) * ( r + speed ) )
					return false;
				float t = 0.f;
				bool entered = false;
				for ( unsigned i = 0; i < 10 && t <= 1.f; i++ ) {
					const auto h = oldA + t * dq, k = oldB + t * ds;
					const auto l = a - ( 1.f - t ) * da, m = b - ( 1.f - t ) * db;
					const auto pair = closest( h, k, l, m );
					const auto local = h + pair.x * ( k - h ) - l - pair.y * ( m - l );
					const float len = simd_length( local );
					if ( len <= r + 1.e-4f ) {
						const auto change = dq + pair.x * ( ds - dq ) - da - pair.y * ( db - da );
						// A separating previous contact has no tensile load.
						if ( simd_dot( local, change ) < 0.f ) {
							normal = local;
							uv = pair;
							gap = nextA + uv.x * ab - a - uv.y * cd;
							entered = true;
						}
						break;
					}
					t += ( len - r ) / speed;
				}
				if ( !entered && distance >= r2 )
					return false;
			}
			const auto len2 = simd_length_squared( normal );
			if ( len2 > 1.e-10f )
				normal /= std::sqrt( len2 );
			else {
				const auto cross = simd_cross( ab, cd );
				const auto axis = simd_length_squared( approach ) > 1.e-10f ? -approach : cross;
				normal = simd_length_squared( axis ) > 1.e-10f ? simd_normalize( axis ) : V3{ 0, 1, 0 };
			}
			const auto depth = r - simd_dot( normal, gap );
			if ( depth <= 0.f )
				return false;
			out = { normal, da + uv.y * ( db - da ), uv.x, uv.y, depth };
			return true;
		}
	};
	Link links[Touch::capacity];
	unsigned count{};
	V3 low{}, high{};
	Sweep( const Touch& now, const Touch& before ) {
		now.each( [&]( unsigned id, const auto& p ) {
			const auto& old = before.contains( id ) ? before.items[id] : p;
			const float r = std::max( old.radius, p.radius );
			const auto lo = simd_min( simd_min( p.a, p.b ), simd_min( old.a, old.b ) ) - r;
			const auto hi = simd_max( simd_max( p.a, p.b ), simd_max( old.a, old.b ) ) + r;
			low = count ? simd_min( low, lo ) : lo;
			high = count ? simd_max( high, hi ) : hi;
			links[count++] = { p.a, p.b, p.a - old.a, p.b - old.b, lo, hi, p.radius, id };
		} );
	}
	bool overlaps( V3 lo, V3 hi ) const { return count && !simd_any( ( hi < low ) | ( lo > high ) ); }
};
} // namespace orra::fibre
