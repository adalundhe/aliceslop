#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Environment/Laid.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <utility>

// Centimetres throughout. An address groups 50 x 50 cm for residency, never
// for height. Every sample inside an address uses the actual triangular bed.
// The outer four polylines are a function of that edge alone. Sections may
// change course, width or tessellation independently across any such edge.
namespace orra::street::paviors {
inline constexpr float pageCm = 50.f;
inline constexpr float inset = 1.5f;
inline constexpr float end = pageCm - inset;
inline V2 origin( V2 worldCm ) {
	return V2{ float( course::courseIndex( worldCm.x, pageCm ) ),
			   float( course::courseIndex( worldCm.y, pageCm ) ) } *
		   pageCm;
}
namespace cut {
inline V2 plane( bool turn, float u, float v ) {
	return turn ? V2{ v, u } : V2{ u, v };
}
inline float wedge( V3 a, V3 b, V3 c ) {
	return ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x );
}
struct Knots {
	// One sixteenth cm is the representable increment even at the farthest
	// signed district. The bitset also folds coincident mitre and row cuts.
	unsigned long long word[13] = {};
	void insert( float p ) {
		if ( p < 0 || p > pageCm )
			return;
		const unsigned i = unsigned( p * 16.f + .5f );
		word[i >> 6] |= 1ull << ( i & 63u );
	}
	template <class F> void each( float start, float stop, F&& put ) const {
		put( start );
		float prior = start;
		for ( unsigned n = 0; n < 13; n++ ) {
			auto bits = word[n];
			while ( bits ) {
				const float t = float( ( n << 6 ) + __builtin_ctzll( bits ) ) * .0625f;
				if ( t >= prior + .25f && t <= stop - .25f ) {
					put( t );
					prior = t;
				}
				bits &= bits - 1;
			}
		}
		put( stop );
	}
};
inline float wrap( float w ) {
	return w - 5000.f * float( course::courseIndex( w + 2500.f, 5000.f ) );
}
// A line is always surveyed along a positive world axis. Include both
// shoulders of the gutter, arrises of a repair, and true course endings.
inline Knots ruling( V2 low, bool y, float other, bool split ) {
	using std::abs;
	Knots k;
	const float base = wrap( y ? low.y : low.x ), fixed = abs( wrap( ( y ? low.x : low.y ) + other ) );
	const float side = base < 0.f ? -1.f : 1.f;
	auto edge = [&]( float a, float lip ) {
		const float station = a * side - base;
		if ( station >= -lip && station <= pageCm + lip ) {
			k.insert( station - lip );
			k.insert( station );
			k.insert( station + lip );
		}
	};
	if ( fixed >= 383.f ) {
		edge( fixed, 1.75f );
		edge( 383.f, 1.5f );
		edge( 402.f, 1.5f );
		edge( 411.f, 0.f );
		edge( 421.f, 1.5f );
		edge( 440.f, 1.5f );
		edge( 458.f, 1.5f );
	} else
		edge( 383.f, 1.5f );
	float here = 0;
	while ( here < pageCm ) {
		const float a = std::min( pageCm, here + .0625f );
		const auto s = course::at( low + plane( y, a, other ) );
		const bool lengthwise = s.swap == y;
		const float width = lengthwise ? s.spanCm.x : s.spanCm.y;
		const float mid = a - ( lengthwise ? s.offsetCm.x : s.offsetCm.y );
		const float left = mid - .5f * width, right = mid + .5f * width;
		const bool sett = s.kind == course::Setts;
		const auto shape = course::margin( s );
		const float shoulderCm = sett ? .55f + .51f * shape.radiusCm : 1.5f;
		const float first = sett ? ( lengthwise ? shape.negativeCm.x : shape.negativeCm.y ) : 0.f;
		const float last = sett ? ( lengthwise ? shape.positiveCm.x : shape.positiveCm.y ) : 0.f;
		if ( left >= -4.5f ) {
			k.insert( left );
			if ( first > 1.12f )
				k.insert( left + first );
			k.insert( left + first + shoulderCm );
		}
		if ( right <= 54.5f ) {
			k.insert( right );
			if ( last > 1.12f )
				k.insert( right - last );
			k.insert( right - last - shoulderCm );
		}
		if ( lengthwise && split && s.kind == course::Setts && fabrication::missing( s ) &&
			 fabrication::lot( low + plane( y, a, other ), s ).stock == fabrication::Sand ) {
			const auto toe = course::heel( s );
			const float edge = mid + toe.x;
			for ( float at : { edge - 2.f, edge, edge + 2.f, mid - .2f * width, mid + .21f * width } )
				if ( at > left && at < right )
					k.insert( at );
		}
		if ( !lengthwise || split || width > 30.f )
			k.insert( mid );
		if ( split && lengthwise &&
			 ( s.kind == course::Setts ? course::fractureAmount( s.id ) > 0.f
									   : course::unit( s.id, 67 ) > .775f ) ) {
			const float dy = s.offsetCm.y;
			const float x = s.kind == course::Setts ? mid + course::fissure( s.id, width, dy )
													: mid - ( .48f + course::unit( s.id, 10 ) * .78f ) * dy -
														  ( course::unit( s.id, 7 ) - .5f ) * width * .46f +
														  .64f * abs( dy + 2.3f ) - .46f * abs( dy - 3.7f );
			if ( s.kind == course::Setts && course::forkStrength( s.id ) > .1f ) {
				const float fork = x + course::spur( s.id, dy );
				if ( fork > x + .94f && fork > left && fork < right ) {
					k.insert( fork - .75f );
					k.insert( fork );
					k.insert( fork + .75f );
				}
			}
			if ( x > left && x < right ) {
				k.insert( x - .875f );
				k.insert( x );
				k.insert( x + .875f );
			}
		}
		// Never skip a change of stock on a partially clipped stone.
		float next = right;
		if ( abs( base + here ) <= 458.f || fixed >= 383.f ) {
			for ( float edgeCm : { 383.f, 440.f, 458.f, fixed } ) {
				const float stop = edgeCm * side - base;
				if ( stop > here && stop < next )
					next = stop;
			}
		}
		here = std::max( a, next );
	}
	// In fully paved courts a single old flag can span an entire tile.
	// Retain the actual settlement in that face.
	if ( fixed >= 458.f && std::min( abs( base ), abs( base + 50.f ) ) >= 458.f )
		k.insert( 25.f );
	return k;
}
struct Line {
	std::array<V3, 202> v;
	unsigned count = 0;
	void add( V3 p ) {
		assert( count < v.size() );
		v[count++] = p;
	}
	V3 first() const { return v[0]; }
	V3 last() const { return v[count - 1]; }
};
// Collapse nearly straight intervals within one survey section. Keep
// both ends and bound the vertical error at every original knot. The
// edge decision sees only this row, including on a shared parcel edge.
// Protected profiles retain every gutter, kerb, invert and mitre knot.
inline bool paved( V2 low, bool y, float fixed ) {
	const float base = wrap( y ? low.y : low.x );
	return std::abs( wrap( ( y ? low.x : low.y ) + fixed ) ) < 383.f ||
		   std::max( std::abs( base ), std::abs( base + pageCm ) ) < 383.f;
}
inline void reduce( Line& path, bool y ) {
	const unsigned total = path.count;
	if ( total < 3 )
		return;
	const int axis = int( y );
	unsigned count = 1, first = 0;
	float lo = -std::numeric_limits<float>::infinity(), hi = -lo;
	for ( unsigned k = 1; k < total; ++k ) {
		const auto p = path.v[k];
		auto d = p - path.v[first];
		const float l = d[axis];
		const bool outside = d.z < lo * l || d.z > hi * l;
		if ( k > first + 1 && ( outside || l > 10.f ) ) {
			first = k - 1;
			path.v[count++] = path.v[first];
			lo = -std::numeric_limits<float>::infinity();
			hi = -lo;
			d = p - path.v[first];
		}
		const float inv = 1.f / d[axis];
		lo = std::max( lo, ( d.z - .125f ) * inv );
		hi = std::min( hi, ( d.z + .125f ) * inv );
	}
	path.v[count++] = path.v[total - 1];
	path.count = count;
}
// Follow the set-out of the two adjacent courses through each section.
// The edge at 25 cm is surveyed first. The two ends of the section
// follow the same warped bed joints that supply that face. The first and
// last section still meet the parcel mitres at the canonical corners.
struct Survey {
	float level[7], slope[7];
	bool valid = false;
	Survey( V2 low, bool turn ) {
		const float street = turn ? low.y : low.x;
		const float across = turn ? low.x : low.y;
		const float q = wrap( street + 25.f );
		if ( std::abs( wrap( across + 25.f ) ) > 350.f || ( std::abs( q ) > 350.f && std::abs( q ) < 410.f ) )
			return;
		const unsigned city = unsigned( course::courseIndex( street + 2525.f, 5000.f ) );
		const unsigned axis = course::mixKey( city ^ ( turn ? 0x9170b5du : 0xf3c8061du ) );
		const int origin = course::courseIndex( across, 12.5f );
		for ( int i = 0; i < 7; i++ ) {
			const int joint = origin + i - 1;
			level[i] = float( i - 1 ) * 12.5f + course::rule( axis, joint, q );
			slope[i] =
				( course::drift( axis, joint, q + 23.5f ) - course::drift( axis, joint, q - 23.5f ) ) / 47.f;
		}
		valid = true;
	}
	float gradient( float t ) const {
		if ( !valid || t <= inset || t >= end )
			return 0.f;
		int j = 0;
		while ( j < 5 && t > level[j + 1] )
			j++;
		const float p = ( t - level[j] ) / ( level[j + 1] - level[j] );
		const float r = slope[j] + p * ( slope[j + 1] - slope[j] );
		// 1/256 pitch retains a binary-exact interpolation at every
		// sixteenth-centimetre knot. The clipped mitre cannot invert.
		const float bound = .67f * std::min( t - inset, end - t ) / 23.5f;
		return std::round( 256.f * std::clamp( r, -bound, bound ) ) * ( 1.f / 256.f );
	}
};
inline void sampleRow( Line& line, V2 low, bool y, float fixed, bool outside, float rake ) {
	const auto ticks = ruling( low, y, fixed, true );
	ticks.each( outside ? 0.f : inset, outside ? pageCm : end, [&]( float t ) {
		const V2 p = plane( y, t, fixed + ( t - 25.f ) * rake );
		line.add( V3{ p.x, p.y, surface( low + p ) } );
	} );
	if ( paved( low, y, fixed ) )
		reduce( line, y );
}
inline Line row( V2 low, bool y, float fixed, bool outside, float rake = 0.f ) {
	Line line;
	sampleRow( line, low, y, fixed, outside, rake );
	return line;
}
template <class Emit> inline void bridge( const Line& lo, const Line& hi, bool y, Emit& face ) {
	unsigned i = 0, j = 0;
	const int axis = int( y );
	const auto submit = [&]( V3 a, V3 b, V3 c ) {
		if ( y )
			face( a, c, b );
		else
			face( a, b, c );
	};
	while ( i + 1 < lo.count || j + 1 < hi.count ) {
		// Compare the two diagonals in the common section. Never use
		// elevation to choose connectivity, even at a tall granite kerb.
		const bool first =
			j + 1 == hi.count || ( i + 1 < lo.count && std::abs( lo.v[i + 1][axis] - hi.v[j][axis] ) <=
														   std::abs( hi.v[j + 1][axis] - lo.v[i][axis] ) );
		if ( first ) {
			submit( lo.v[i], lo.v[i + 1], hi.v[j] );
			++i;
		} else {
			submit( lo.v[i], hi.v[j + 1], hi.v[j] );
			++j;
		}
	}
}
} // namespace cut
template <class Emit> void visit( V2 lowWorldCm, Emit&& emit ) {
	using namespace cut;
	const V2 low = lowWorldCm;
	const bool y = course::at( low + V2{ 25, 25 } ).swap;
	const auto ticks = ruling( low, !y, 25.f, false );
	const Survey survey( low, y );
	Line left, right;
	Line older = row( low, y, 0.f, true );
	ticks.each( inset, end, [&]( float t ) {
		Line next = row( low, y, t, false, survey.gradient( t ) );
		left.add( next.first() );
		right.add( next.last() );
		bridge( older, next, y, emit );
		std::copy_n( next.v.data(), next.count, older.v.data() );
		older.count = next.count;
	} );
	bridge( older, row( low, y, pageCm, true ), y, emit );
	bridge( row( low, !y, 0.f, true ), left, !y, emit );
	bridge( right, row( low, !y, pageCm, true ), !y, emit );
}
// Single point locator. The same rulings select the supporting triangle.
// No temporary complete patch, history, camera-dependent LOD or thread
// cache is needed. Any reduced section uses the same elevations as the submitted row.
inline float bed( V2 worldCm ) {
	using namespace cut;
	const V2 low = origin( worldCm ), uv = worldCm - low;
	const bool turn = course::at( low + V2{ 25, 25 } ).swap;
	const float u = uv[int( turn )], v = uv[int( !turn )];
	const auto ticks = ruling( low, !turn, 25.f, false );
	const bool side =
		std::min( u, pageCm - u ) < std::min( v, pageCm - v ) && std::min( u, pageCm - u ) < inset;
	const Survey survey( low, turn );
	Line lower, upper;
	bool axis = turn;
	bool elevations = !side;
	auto polyline = [&]( Line& line, bool vertical, float fixed, bool outside ) {
		if ( paved( low, vertical, fixed ) ) {
			sampleRow( line, low, vertical, fixed, outside, outside ? 0.f : survey.gradient( fixed ) );
			return;
		}
		elevations = false;
		ruling( low, vertical, fixed, true )
			.each( outside ? 0.f : inset, outside ? pageCm : end, [&]( float q ) {
				const auto t = plane( vertical, q, fixed );
				line.add( V3{ t.x, t.y, 0.f } );
			} );
	};
	if ( side ) {
		axis = !turn;
		const bool right = u > 25.f;
		Line& seam = right ? lower : upper;
		ticks.each( inset, end, [&]( float q ) {
			const float s = right ? end : inset;
			const V2 t = plane( turn, s, q + ( s - 25.f ) * survey.gradient( q ) );
			seam.add( V3{ t.x, t.y, 0.f } );
		} );
		polyline( right ? upper : lower, axis, right ? pageCm : 0.f, true );
	} else {
		float first = 0.f, last = pageCm;
		ticks.each( inset, end, [&]( float t ) {
			if ( double( v ) >= double( t ) + ( double( u ) - 25. ) * survey.gradient( t ) )
				first = t;
			else
				last = std::min( last, t );
		} );
		polyline( lower, axis, first, first == 0.f );
		polyline( upper, axis, last, last == pageCm );
	}
	V3 here{ uv.x, uv.y, 0.f };
	float z = std::numeric_limits<float>::quiet_NaN();
	auto locate = [&]( V3 a, V3 b, V3 c ) {
		const auto edge = [&]( V3 start, V3 finish ) {
			return double( finish.x - start.x ) * ( double( here.y ) - start.y ) -
				   double( finish.y - start.y ) * ( double( here.x ) - start.x );
		};
		const double x = edge( a, b );
		if ( x < 0 )
			return;
		const double y = edge( b, c );
		if ( y < 0 )
			return;
		const double w = edge( c, a );
		if ( w < 0 )
			return;
		const auto height = [&]( V3 v ) { return elevations ? v.z : surface( low + v.xy ); };
		z = float( ( height( c ) * x + height( a ) * y + height( b ) * w ) / ( x + y + w ) );
	};
	bridge( lower, upper, axis, locate );
	return z;
}
} // namespace orra::street::paviors

namespace game::orra::environment {

struct PaviorsConfig {
	float pageCm = 50.f;
	float insetCm = 1.5f;
	float parcelWrapCm = 5000.f;
	float carriagewayHalfCm = 383.f;
	float kerbOuterCm = 458.f;
	float gutterLipCm = 1.5f;
	float mitreLipCm = 1.75f;
	float maxReduceSpanCm = 10.f;
	float reduceVerticalTolCm = 0.125f;
	float knotMinSpacingCm = 0.25f;
	uint32_t lineMaxVertices = 202u;

	[[nodiscard]] static ::engine::core::ConfigResult<PaviorsConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		PaviorsConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.pageCm = r.requireFloat( "page_cm", 10.f, 500.f );
		cfg.insetCm = r.requireFloat( "inset_cm", 0.1f, 20.f );
		cfg.parcelWrapCm = r.requireFloat( "parcel_wrap_cm", 500.f, 50000.f );
		cfg.carriagewayHalfCm = r.requireFloat( "carriageway_half_cm", 50.f, 2000.f );
		cfg.kerbOuterCm = r.requireFloat( "kerb_outer_cm", 50.f, 2500.f );
		cfg.gutterLipCm = r.requireFloat( "gutter_lip_cm", 0.1f, 20.f );
		cfg.mitreLipCm = r.requireFloat( "mitre_lip_cm", 0.1f, 20.f );
		cfg.maxReduceSpanCm = r.requireFloat( "max_reduce_span_cm", 1.f, 100.f );
		cfg.reduceVerticalTolCm = r.requireFloat( "reduce_vertical_tol_cm", 0.005f, 5.f );
		cfg.knotMinSpacingCm = r.requireFloat( "knot_min_spacing_cm", 0.05f, 10.f );
		cfg.lineMaxVertices = r.requireUint( "line_max_vertices", 16u, 4096u );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<PaviorsConfig>( std::move( status ).error() );
		return ::engine::core::configOk<PaviorsConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const PaviorsConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<PaviorsConfig>( "Environment/Paviors" );
	}
};

} // namespace game::orra::environment
