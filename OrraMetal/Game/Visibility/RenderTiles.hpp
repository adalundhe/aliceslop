#pragma once
#include "Engine/Core/Jobs.hpp"
#include "Game/City/StaticTile.hpp"
#include "Game/Runtime/Visibility.hpp"
#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <vector>
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace orra {
// Immutable one-metre memberships over the existing index buffer. Compile
// only when City delivers a new mesh. Copies share the read-only page.
// Each contiguous packet is an acceleration structure, never a tile key.
class RenderTiles {
public:
	static constexpr unsigned maxDraws = 4;
	struct Range {
		uint32_t first = 0, count = 0;
	};
	struct Plan {
		std::array<Range, maxDraws> draws{};
		uint32_t size = 0;
		const Range* begin() const { return draws.data(); }
		const Range* end() const { return draws.data() + size; }
	};

	template <class Fn> static void compileTasks( size_t count, const Fn& task ) {
		if ( !::engine::jobs::parallelForNested( count, 1, task ) )
			throw std::runtime_error( "Page compilation did not complete" );
	}

	static RenderTiles compile( const Mesh& mesh, V3 origin ) {
		return compile( mesh, origin, []( size_t count, const auto& task ) { compileTasks( count, task ); } );
	}

	// A page producer may submit other readers of the same checked mesh in
	// this dispatch. The ordered merge below starts only once every task joins.
	template <class Dispatch> static RenderTiles compile( const Mesh& mesh, V3 origin, Dispatch&& dispatch ) {
		const auto anchor = StaticTile::at( origin.xy );
		if ( !simd_all( anchor.lowCm() == origin.xy ) || origin.z != 0.f ||
			 !( std::abs( origin.x ) <= StaticTile::halfWidth * unit &&
				std::abs( origin.y ) <= StaticTile::halfDepth * unit ) ||
			 mesh.indices.size() % 3 || mesh.indices.size() > UINT32_MAX )
			throw std::invalid_argument( "Invalid static render page" );
		if ( mesh.indices.empty() ) {
			dispatch( 0, []( size_t ) {} );
			return {};
		}
		const size_t nIdx = mesh.indices.size();
		const size_t vCount = mesh.vertices.size();
		const uint32_t* idxPtr = mesh.indices.data();
		const Vertex* vPtr = mesh.vertices.data();
		uint32_t maxIdx = 0u;
		size_t vi = 0;
#if defined( __ARM_NEON )
		uint32x4_t vMax = vdupq_n_u32( 0u );
		for ( ; vi + 4 <= nIdx; vi += 4 )
			vMax = vmaxq_u32( vMax, vld1q_u32( idxPtr + vi ) );
		maxIdx = vmaxvq_u32( vMax );
#endif
		for ( ; vi < nIdx; ++vi )
			maxIdx = std::max( maxIdx, idxPtr[vi] );
		if ( maxIdx >= vCount )
			throw std::out_of_range( "Render tile index outside vertex buffer" );

		auto page = std::make_shared<Page>();
		page->origin = origin;
		page->indices = uint32_t( nIdx );
		const size_t numGroups = ( nIdx + stride - 1 ) / stride;
		page->groups.reserve( numGroups );

		auto compileRange = [&]( Page& dst, size_t gBegin, size_t gEnd ) {
			for ( size_t g = gBegin; g < gEnd; ++g ) {
				const size_t start = g * stride;
				const size_t stop = std::min( nIdx, start + stride );
				V3 low = V3{ INFINITY, INFINITY, INFINITY }, high = -low;
				V3 finSq{};
				bool water = false;
				for ( size_t i = start; i < stop; i += 3 ) {
					const auto& first = vPtr[idxPtr[i]];
					const V3 a = first.p.xyz;
					water |= first.p.w == 48.f;
					const V3 b = vPtr[idxPtr[i + 1]].p.xyz;
					const V3 c = vPtr[idxPtr[i + 2]].p.xyz;
					finSq += a * a + b * b + c * c;
					const V3 lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
					low = simd_min( low, lo );
					high = simd_max( high, hi );
					dst.project( anchor, uint8_t( ( i - start ) / 3 ), a.xy, b.xy, c.xy, lo.xy, hi.xy );
				}
				if ( !std::isfinite( simd_reduce_add( finSq ) ) )
					throw std::invalid_argument( "Non-finite render tile vertex" );
				if ( dst.runs.size() > UINT32_MAX )
					throw std::length_error( "Too many render tile runs" );
				// Match the centimetre of tolerance used by City::build at the
				// remote city limits. Never inflate the actual tile membership.
				dst.groups.push_back( { low - 1.f, high + 1.f, uint32_t( dst.runs.size() ), water } );
				dst.water |= water;
			}
		};

		const auto width = numGroups >= 160 ? ::engine::jobs::workerCeiling() : 1u;
		if ( width > 1u ) {
			const uint32_t chunks = uint32_t( std::min<size_t>( width, ( numGroups + 31 ) / 32 ) );
			std::vector<Page> partial( chunks );
			dispatch( chunks, [&]( size_t c ) {
				const size_t g0 = ( numGroups * c ) / chunks;
				const size_t g1 = ( numGroups * ( c + 1 ) ) / chunks;
				auto& sub = partial[c];
				sub.groups.reserve( g1 - g0 );
				sub.runs.reserve( ( g1 - g0 ) * 64 );
				compileRange( sub, g0, g1 );
			} );
			size_t totalRuns = 0;
			for ( const auto& sub : partial )
				totalRuns += sub.runs.size();
			if ( totalRuns > UINT32_MAX )
				throw std::length_error( "Too many render tile runs" );
			page->runs.reserve( totalRuns );
			for ( const auto& sub : partial ) {
				const uint32_t runBase = uint32_t( page->runs.size() );
				page->runs.insert( page->runs.end(), sub.runs.begin(), sub.runs.end() );
				for ( Group g : sub.groups ) {
					g.end += runBase;
					page->groups.push_back( g );
				}
				page->water |= sub.water;
			}
		} else {
			page->runs.reserve( nIdx / 3 );
			dispatch( 1, [&]( size_t ) { compileRange( *page, 0, numGroups ); } );
			// Trim scratch capacity once before sharing an immutable page.
			if ( page->runs.capacity() > page->runs.size() + page->runs.size() / 4 )
				page->runs.shrink_to_fit();
		}
		RenderTiles result;
		result.page = std::move( page );
		return result;
	}

	void build( const Mesh& mesh, V3 origin ) { *this = compile( mesh, origin ); }
	size_t bytes() const {
		return page ? sizeof( Page ) + page->runs.capacity() * sizeof( Run ) +
						  page->groups.capacity() * sizeof( Group )
					: 0;
	}
	bool sharesStorageWith( const RenderTiles& other ) const { return page && page == other.page; }
	// Only the water moves vertically. Keep the immutable xy memberships,
	// group extents and per-source index order shared by all views.
	V3 excursion( float boundCm ) const { return { 0, 0, page && page->water ? boundCm : 0.f }; }
	size_t runCount() const { return page ? page->runs.size() : 0; }

	// Enumerate this tile's actual triangles, in original index order.
	// Closed primitive overlap agrees with City::forEachBoundary. A face
	// exactly on a seam covers both cells. Point lookup remains a signed
	// floor operation. A triangle occurs once in each touched cell.
	template <class Visit> void each( StaticTile tile, Visit&& visit ) const {
		if ( !page || !tile.inside() )
			return;
		const V2 low = tile.lowCm() - page->origin.xy, high = low + float( unit );
		uint32_t start = 0, base = 0;
		for ( const auto& g : page->groups ) {
			if ( simd_all( g.low.xy <= high ) && simd_all( g.high.xy >= low ) ) {
				for ( uint32_t i = start; i < g.end; ++i ) {
					const auto& span = page->runs[i];
					if ( span.contains( tile ) )
						visit( base + 3u * span.first, 3u * ( 1 + span.lastIndex() - span.first ) );
				}
			}
			start = g.end;
			base += stride;
		}
	}

	// Each view or emitter has its own job and its own result. A finite
	// number of draws may bridge short holes but cannot reorder or duplicate
	// any original index. No dynamic memory or writes to shared storage.
	Plan plan( const auto& volume, V3 translation, bool all, uint32_t indices, float waterCm = 0.f ) const {
		if ( !( waterCm >= 0.f && std::isfinite( waterCm ) ) )
			throw std::invalid_argument( "Invalid water extent" );
		if ( indices != ( page ? page->indices : 0u ) )
			throw std::logic_error( "Unbound render tile indices" );
		Plan result;
		if ( !indices )
			return result;
		if ( all ) {
			result.draws[result.size++] = { 0, indices };
			return result;
		}
		std::array<Range, maxDraws - 1> holes{};
		uint32_t begin = indices, end = 0, firstRun = 0;
		const V3 origin = translation - page->origin;
		for ( size_t i = 0; i < page->groups.size(); ++i ) {
			auto group = page->groups[i];
			if ( group.water ) {
				group.low.z -= waterCm;
				group.high.z += waterCm;
			}
			const uint32_t startRun = firstRun;
			firstRun = group.end;
			if ( !volume.intersects( group.low + translation, group.high + translation ) )
				continue;
			// Test the actual one-metre runs inside a surviving hull. A wide
			// hull may straddle the frustum through a completely empty gap.
			if ( !page->visible( volume, origin, group, startRun ) )
				continue;
			const uint32_t start = uint32_t( i * stride );
			if ( !end )
				begin = start;
			else if ( start - end >= 2 * stride ) {
				Range candidate{ end, start - end };
				for ( auto& gap : holes )
					if ( candidate.count > gap.count )
						std::swap( candidate, gap );
			}
			end = uint32_t( std::min( ( i + 1 ) * stride, size_t( indices ) ) );
		}
		if ( !end )
			return result;
		std::sort( holes.begin(), holes.end(), []( Range a, Range b ) { return a.first < b.first; } );
		for ( const auto& gap : holes )
			if ( gap.count ) {
				result.draws[result.size++] = { begin, gap.first - begin };
				begin = gap.first + gap.count;
			}
		result.draws[result.size++] = { begin, end - begin };
		return result;
	}
	template <class Draw>
	void submit( const auto& volume, V3 translation, bool all, uint32_t indices, Draw&& draw ) const {
		for ( auto r : plan( volume, translation, all, indices ) )
			draw( r.first, r.count );
	}

private:
	static constexpr int unit = StaticTile::centimetres;
	static constexpr size_t stride = 64 * 3;
	static constexpr uint16_t vertical = 0x8000;
	// A triangle's convex projection has one interval in each row or
	// column. Pick the shorter axis for iteration. A long wall between grid lines
	// can therefore be represented by a single 8-byte horizontal span.
	struct Run {
		int16_t x, y;
		uint16_t extent;
		uint8_t first, last;
		// Ordinary runs share a tile interval across consecutive triangles.
		// For one triangle, adjacent strips can instead share their first
		// interval and two exact integer endpoint deltas. Bit 7 of last
		// distinguishes a strip count from a triangle index.
		bool columns() const { return extent & vertical; }
		bool folded() const { return last & 128; }
		unsigned lastIndex() const { return folded() ? first : last; }
		int steps() const { return last & 127; }
		int width() const { return extent & ( folded() ? 511 : 32767 ); }
		int leftStep() const { return int( ( extent >> 9 ) & 7 ) - 3; }
		int rightStep() const { return int( ( extent >> 12 ) & 7 ) - 3; }

		bool extend( uint8_t tri, int a, int b, uint16_t next ) {
			if ( !folded() && last + 1 == tri && x == a && y == b && extent == next ) {
				last = tri;
				return true;
			}
			if ( first != tri || lastIndex() != tri || ( ( next ^ extent ) & vertical ) )
				return false;
			const int row = columns() ? a - x : b - y;
			const int left = columns() ? b - y : a - x;
			const int right = left + ( next & 32767 );
			if ( !folded() ) {
				const int dr = right - width();
				if ( row != 1 || width() > 511 || std::abs( left ) > 3 || std::abs( dr ) > 3 )
					return false;
				extent |= uint16_t( ( ( left + 3 ) << 9 ) | ( ( dr + 3 ) << 12 ) );
				last = 129;
				return true;
			}
			if ( row != steps() + 1 || row > 127 || left != row * leftStep() ||
				 right != width() + row * rightStep() )
				return false;
			++last;
			return true;
		}
		bool contains( StaticTile p ) const {
			const int row = columns() ? p.x - x : p.y - y;
			const int col = columns() ? p.y - y : p.x - x;
			if ( !folded() )
				return !row && col >= 0 && col <= width();
			return row >= 0 && row <= steps() && col >= leftStep() * row && col <= width() + rightStep() * row;
		}
		template <class Hit> bool intersects( Hit hit ) const {
			if ( !folded() )
				return hit( x, y, x + ( columns() ? 0 : width() ), y + ( columns() ? width() : 0 ) );
			int a = 0, b = width();
			for ( int i = 0; i <= steps(); ++i ) {
				if ( columns() ? hit( x + i, y + a, x + i, y + b ) : hit( x + a, y + i, x + b, y + i ) )
					return true;
				a += leftStep();
				b += rightStep();
			}
			return false;
		}
	};
	static_assert( stride / 3 <= 128 );
	static_assert( sizeof( Run ) == 8 );
	struct Group {
		V3 low, high;
		uint32_t end;
		bool water;
	};

	// Sign of the edge at a grid corner. All six products are exact in
	// binary64 because the source coordinates and grid lines fit binary32.
	// Grow a non-overlapping expansion only for ambiguous crossings. See
	// Shewchuk, Delaunay Refinement Mesh Generation, theorem 45.
	static int corner( V2 a, V2 b, double x, double y ) {
		// Integer centimetres within this grid have an exact determinant
		// in binary64 (two products of at most 22-bit differences).
		if ( a.x == std::trunc( a.x ) && a.y == std::trunc( a.y ) && b.x == std::trunc( b.x ) &&
			 b.y == std::trunc( b.y ) ) {
			const double d = ( a.x - x ) * ( b.y - y ) + ( b.x - x ) * ( y - a.y );
			return int( d > 0. ) - int( d < 0. );
		}
		double parts[6];
		unsigned used = 0;
		for ( double term : { double( a.x ) * b.y, double( b.x ) * y, x * a.y, -double( a.x ) * y,
							  -double( b.x ) * a.y, -x * b.y } ) {
			unsigned n = 0;
			for ( unsigned k = 0; k < used; ++k ) {
				const double s = term + parts[k], t = s - term;
				const double error = ( term - ( s - t ) ) + ( parts[k] - t );
				if ( error != 0. )
					parts[n++] = error;
				term = s;
			}
			if ( term != 0. )
				parts[n++] = term;
			used = n;
		}
		return used == 0 ? 0 : parts[used - 1] > 0. ? 1 : -1;
	}
	struct Crossing {
		int left, right;
	};
	// Same signed floor as StaticTile::at for finite local binary32.
	static int cell( float x ) { return int( std::floor( double( x ) * ( 1. / unit ) ) ); }
	struct Edge {
		V2 a, b;
		double slope;
		Edge( V2 u, V2 v )
			: a( u ), b( v ),
			  slope( ( b.y == a.y || b.x == a.x ) ? 0. : ( double( b.x ) - a.x ) / ( double( b.y ) - a.y ) ) {}
		bool integral() const {
			return slope == std::trunc( slope ) && std::abs( slope ) <= 3. && a.x == std::trunc( a.x ) &&
				   a.y == std::trunc( a.y ) && b.x == std::trunc( b.x ) && b.y == std::trunc( b.y );
		}
		Crossing cross( int line ) const {
			// Closed strips share the integer line. A crossing through an
			// exact grid corner belongs to both columns of both strips.
			if ( a.x == b.x || line == b.y )
				return { -cell( -b.x ) - 1, cell( b.x ) };
			if ( line == a.y )
				return { -cell( -a.x ) - 1, cell( a.x ) };
			const double x = a.x + slope * ( line - double( a.y ) );
			const int floor = int( std::floor( x * ( 1. / unit ) ) );
			const double remainder = x - floor * unit;
			// With local coordinates bounded to two million cm, 1e-7 cm
			// covers the absolute error of the preceding binary64 interpolation.
			if ( remainder > 1e-7 && remainder < unit - 1e-7 )
				return { floor, floor };
			const int edge = floor + ( remainder > unit * .5 );
			const int sign = corner( a, b, edge * unit, line );
			const int hit = edge - ( sign < 0 );
			return { hit - int( sign == 0 ), hit };
		}
	};
	struct Page {
		bool water = false;
		V3 origin{};
		uint32_t indices = 0;
		std::vector<Group> groups;
		std::vector<Run> runs;
		void add( StaticTile base, uint8_t tri, bool columns, int row, int lo, int hi ) {
			const int x = base.x + ( columns ? row : lo ), y = base.y + ( columns ? lo : row );
			if ( x < INT16_MIN || y < INT16_MIN || x + ( columns ? 0 : hi - lo ) > INT16_MAX ||
				 y + ( columns ? hi - lo : 0 ) > INT16_MAX || hi - lo >= vertical || lo > hi )
				throw std::invalid_argument( "Static tile run outside city coordinate range" );
			const uint16_t extent = uint16_t( ( columns ? vertical : 0 ) | ( hi - lo ) );
			if ( !runs.empty() && runs.back().extend( tri, x, y, extent ) )
				return;
			runs.push_back( { int16_t( x ), int16_t( y ), extent, tri, tri } );
		}
		void project( StaticTile base, uint8_t tri, V2 a, V2 b, V2 c, V2 low, V2 high ) {
			constexpr float span = 2.f * StaticTile::halfWidth * unit;
			if ( !simd_all( low >= -span ) || !simd_all( high <= span ) )
				throw std::invalid_argument( "Invalid render tile coordinates" );
			const StaticTile first{ -cell( -low.x ) - 1, -cell( -low.y ) - 1 },
				last{ cell( high.x ), cell( high.y ) };
			if ( first.y == last.y || low.y == high.y ) {
				for ( int y = first.y; y <= last.y; ++y )
					add( base, tri, false, y, first.x, last.x );
				return;
			}
			if ( first.x == last.x || low.x == high.x ) {
				for ( int x = first.x; x <= last.x; ++x )
					add( base, tri, true, x, first.y, last.y );
				return;
			}
			const bool columns = last.x - first.x < last.y - first.y;
			if ( columns ) {
				a = a.yx;
				b = b.yx;
				c = c.yx;
			}
			if ( a.y > b.y )
				std::swap( a, b );
			if ( b.y > c.y )
				std::swap( b, c );
			if ( a.y > b.y )
				std::swap( a, b );
			const Edge ac( a, c ), ab( a, b ), bc( b, c );
			const int mid = cell( b.y ), end = columns ? last.x : last.y;
			const int start = columns ? first.x : first.y;
			const bool ramps = end - start >= 6 && ac.integral();
			int lo = -cell( -a.x ) - 1, hi = cell( a.x );
			auto include = [&]( float x ) {
				lo = std::min( lo, -cell( -x ) - 1 );
				hi = std::max( hi, cell( x ) );
			};
			for ( int row = start; row < end; ++row ) {
				if ( mid == row )
					include( b.x );
				const int line = ( row + 1 ) * unit;
				const auto u = ac.cross( line );
				const auto& side = mid > row ? ab : bc;
				const auto v = side.cross( line );
				const int left = std::min( u.left, v.left ), right = std::max( u.right, v.right );
				add( base, tri, columns, row, std::min( lo, left ), std::max( hi, right ) );
				lo = left;
				hi = right;
				// Across complete strips with small integral slopes, each
				// crossing moves by an exact integer number of tiles. Edges
				// diverge from a before the middle vertex, then converge on c.
				// Never extrapolate through a partial strip or past a vertex.
				if ( !ramps || row == start || row == mid || row == mid + 1 || !side.integral() )
					continue;
				auto& tail = runs.back();
				if ( !tail.folded() )
					continue;
				const int m = int( ac.slope ), n = int( side.slope );
				const int dl = mid > row ? std::min( m, n ) : std::max( m, n );
				const int dr = m + n - dl;
				const int limit = ( mid > row ? mid : end ) - 1;
				const int skip = std::min( 127 - tail.steps(), limit - row );
				if ( skip > 0 && tail.leftStep() == dl && tail.rightStep() == dr ) {
					tail.last += skip;
					row += skip;
					lo += skip * dl;
					hi += skip * dr;
				}
			}
			if ( mid == end )
				include( b.x );
			include( c.x );
			add( base, tri, columns, end, lo, hi );
		}
		bool visible( const auto& volume, V3 origin, const Group& group, uint32_t first ) const {
			for ( ; first < group.end; ++first ) {
				const auto& r = runs[first];
				if ( r.intersects( [&]( int x, int y, int highX, int highY ) {
						 const V3 a{ float( x * unit ) - 1.f, float( y * unit ) - 1.f, group.low.z };
						 const V3 b{ float( ( highX + 1 ) * unit ) + 1.f, float( ( highY + 1 ) * unit ) + 1.f,
									 group.high.z };
						 return volume.intersects( a + origin, b + origin );
					 } ) )
					return true;
			}
			return false;
		}
	};
	std::shared_ptr<const Page> page;
};
} // namespace orra
