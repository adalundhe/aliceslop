// Pure geometry over alternate dates, compared with the indexed world
// stream. The visitor below uses submitted faces for the support checks.
#include "Game/City/City.hpp"
#include "Game/City/Yew.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using namespace orra;
namespace {
constexpr float pi = 3.141592654f;
constexpr int District = 40, Stone = 43, Wood = 47;
Vertex vertex( V3 p, V3 n, V3 c, int mat ) {
	return { simd_make_float4( p, float( mat ) ),
			 simd_make_float4( n, .76f ),
			 simd_make_float4( c, 0 ),
			 { .01f * p.x, .01f * p.y, 0, 0 } };
}
#include "Game/City/Rootwork.inl"

using Tree = yew::Tree;
using Date = planting::Date;
struct Model {
	Mesh m;
	size_t timber, wood;
	Model( const Tree& tree, int level, const Date& date ) {
		tree.appendPlane(
			m, level,
			[&]( V3 p, V3 n, V3 c, bool wood ) {
				return vertex( tree.world + p, n, c, wood ? Wood : District );
			},
			date );
		timber = m.indices.size();
		assert( m.vertices.front().p.w == Wood && simd_equal( m.vertices.front().p.xyz, tree.world ) );
		Rootwork pit( m, tree, m.vertices.front().c.xyz, !level );
		pit.roots();
		wood = m.indices.size();
		pit.surround();
		assert( wood - timber == 3 * ( level ? 56u : 128u ) );
		assert( m.indices.size() - timber <= 3 * ( level ? 140u : 252u ) );
	}
	const Vertex& at( size_t i ) const { return m.vertices.at( m.indices.at( i ) ); }
	bool samePit( const Model& other ) const {
		if ( m.indices.size() - timber != other.m.indices.size() - other.timber )
			return false;
		for ( size_t i = timber; i < m.indices.size(); ++i ) {
			const auto& a = at( i );
			const auto& b = other.at( other.timber + i - timber );
			if ( !simd_equal( a.p, b.p ) || !simd_equal( a.n, b.n ) || !simd_equal( a.c, b.c ) ||
				 !simd_equal( a.uv, b.uv ) )
				return false;
		}
		return true;
	}
};

using Face = std::array<V3, 3>;
using Points = std::set<std::array<float, 3>>;

// Intersect a vertical ray with the emitted soil fan or a woody fork.
float top( const std::vector<Face>& surface, V3 q ) {
	float best = -100;
	auto cross = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
	for ( const auto& f : surface ) {
		const V3 p = f[0], u = f[1] - p, v = f[2] - p;
		const float d = cross( u.xy, v.xy );
		if ( d <= .001f )
			continue;
		const float a = cross( V2( q.xy - p.xy ), v.xy ) / d;
		const float b = cross( u.xy, V2( q.xy - p.xy ) ) / d;
		if ( a >= -.0001f && b >= -.0001f && a + b <= 1.0001f )
			best = std::max( best, p.z + a * u.z + b * v.z );
	}
	return best;
}

struct Survey {
	std::vector<Face> soil, roots, fork;
	Points seats;
	unsigned blocks = 0;
	bool attached() const {
		if ( soil.size() != 8 || fork.size() != 8 || seats.size() != 4 * blocks )
			return false;
		for ( const auto& p : seats )
			if ( top( soil, V3{ p[0], p[1], p[2] } ) <= p[2] )
				return false;
		unsigned buried = 0, high = 0;
		for ( const auto& tri : roots )
			for ( const V3 p : tri ) {
				buried += simd_length( p.xy ) > 46 && top( soil, p ) > p.z;
				high += simd_length( p.xy ) < 16 && p.z > 15;
			}
		bool inside = false, exposed = false, seated = false;
		for ( const auto& tri : fork )
			for ( const V3 p : tri ) {
				const float z = top( soil, p );
				inside |= p.z > z && p.z < top( roots, p );
				exposed |= p.z > z && p.z > top( roots, p );
				seated |= p.z < z && simd_length( p.xy ) > 45;
			}
		return buried && high && inside && exposed && seated;
	}

	void read( const Mesh& city, V3 pivot, const Tree& tree, int level, const City::Boundary& b ) {
		Model source( tree, level, planting::story );
		for ( const auto& date : resources::Phenology::all ) {
			const Model alt( tree, level, date );
			assert( source.samePit( alt ) );
			if ( &date == &resources::Phenology::January )
				assert( alt.timber < source.timber );
		}
		assert( b.opticalCount == source.wood && b.matter == City::Matter::Wood );
		const size_t single = 3 * ( level ? 16u : 40u );
		const size_t side = source.timber + single;
		unsigned mineral = 0, earth = 0, returns = 0;
		for ( size_t i = source.timber; i < source.m.indices.size(); i += 3 ) {
			Face tri;
			const auto& one = source.at( i );
			const int mat = int( one.p.w );
			bool upright = false;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = city.vertices.at( city.indices.at( b.opticalFirst + i + j ) );
				const auto& ref = source.at( i + j );
				const V3 p = v.p.xyz + ( pivot - tree.world );
				tri[j] = p;
				assert( v.p.w == mat && simd_distance( v.p.xyz + pivot, ref.p.xyz ) < .11f );
				assert( simd_distance( v.n, ref.n ) < .001f && simd_equal( v.c, ref.c ) );
				assert( std::isfinite( simd_reduce_add( v.p + v.c + v.n + v.uv ) ) );
				assert( v.c.w == 0 && v.uv.z == 0 && v.uv.w == ( mat == District ? -1 : 0 ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
				assert( simd_length( p.xy ) < 80 && p.z >= -.42f && p.z <= 24 );
				if ( mat == Wood ) {
					assert( i < b.opticalCount && p.z > 0 );
					upright |= p.z > 2;
				} else {
					assert( i >= b.opticalCount && p.z < 2 );
					if ( mat == Stone && p.z < .1f )
						seats.insert( { p.x, p.y, p.z } );
				}
			}
			const V3 n = simd_cross( tri[1] - tri[0], tri[2] - tri[0] );
			assert( simd_length( n ) > .001f );
			if ( upright )
				for ( const V3 p : tri )
					assert( simd_reduce_max( simd_abs( p.xy ) ) < 42 );
			if ( mat == Wood ) {
				assert( n.z > 0 );
				( i >= side && i < side + 24 ? fork : roots ).push_back( tri );
			} else if ( mat == Stone ) {
				assert( n.z > 0 );
				++mineral;
			} else {
				assert( mat == District );
				// Project only the eight top facets. A SIMD cross of
				// identical XY edges can retain a positive rounding residual
				// from fused products on a truly vertical return.
				const auto rise = simd_normalize( n ).z;
				if ( rise > .99f ) {
					assert( std::min( { tri[0].z, tri[1].z, tri[2].z } ) > .24f );
					soil.push_back( tri );
				} else {
					assert( std::abs( rise ) < .0001f && std::min( { tri[0].z, tri[1].z, tri[2].z } ) < -.4f );
					assert( simd_equal( tri[0].xy, tri[1].xy ) || simd_equal( tri[1].xy, tri[2].xy ) ||
							simd_equal( tri[2].xy, tri[0].xy ) );
					++returns;
				}
				++earth;
			}
		}
		const unsigned size = level ? 6 : 10;
		blocks = mineral / size;
		assert( returns == 16 && earth == 24 && blocks >= 8 && blocks <= 10 && blocks * size == mineral );
		if ( !attached() ) {
			std::fprintf( stderr, "Root seat at %.1f %.1f level %d, %zu roof %zu fork %zu seats expected %u\n",
						  tree.world.x, tree.world.y, level, soil.size(), fork.size(), seats.size(),
						  4 * blocks );
		}
		assert( attached() );
		auto lost = source;
		lost.m.indices.resize( lost.m.indices.size() - 3 );
		assert( !source.samePit( lost ) );
		roots.clear();
		assert( !attached() );
	}
};

unsigned inspect( int x, int y ) {
	const auto court = City::forecourt( x, y );
	assert( court.side );
	const V3 lot{ x * City::block, y * City::block, 0 }, foot = court.centre();
	const auto tree = Tree::avenue( lot, court );
	Points near;
	unsigned count = 0;
	for ( int level : { 0, 1, 2 } ) {
		City city;
		bool seen = false;
		const V3 eye = lot + V3{ 2500 + ( x > 0 ? -level : level ) * City::block, 2500, 0 };
		city.stream( eye, [&]( const City::Parcel& page, const Mesh& m ) {
			if ( page.x != x || page.y != y )
				return;
			assert( !seen && page.lod == level );
			seen = true;
			unsigned posts = 0, lips = 0;
			for ( const auto& v : m.vertices ) {
				const V3 p = v.p.xyz + ( page.origin - lot - foot );
				if ( simd_length( p.xy ) < 80 && v.p.w == District && v.n.w == .87f && v.uv.w == -1 )
					++lips;
			}
			for ( const auto& b : city.boundaries( page ) )
				if ( simd_equal( b.centre, foot + V3{ 0, 0, 200 } ) ) {
					assert( level < 2 && tree && simd_equal( b.half, V3{ 42, 42, 200 } ) );
					Survey work;
					work.read( m, page.origin, *tree, level, b );
					if ( !level ) {
						near = work.seats;
						count = work.blocks;
					} else
						assert( near == work.seats && count == work.blocks );
					++posts;
				}
			assert( posts == unsigned( tree && level < 2 ) && lips == posts * 41 );
		} );
		assert( seen );
		if ( level < 2 ) {
			const V3 p = lot + foot;
			const V3 q = p + V3{ 140, 0, 0 };
			for ( const float h : { 131.f, 170.f } ) {
				assert( simd_equal( city.travel( q, p, 28, h ), p + V3{ tree ? 70.f : 0.f, 0, 0 } ) );
				for ( float s : { -1.f, 1.f } ) {
					const V3 a = p + V3{ s * 81, -136, 0 }, end = a + V3{ 0, 272, 0 };
					assert( simd_equal( city.travel( a, end, 28, h ), end ) );
				}
			}
		}
	}
	std::printf( "Planted edge at %d,%d, %u blocks\n", x, y, count );
	return count;
}
} // namespace

int main() {
	unsigned conditions = 0, quadrants = 0;
	bool blank = false;
	for ( int y = -10; y < 10; ++y )
		for ( int x = -10; x < 10; ++x ) {
			const auto f = City::forecourt( x, y );
			if ( !f.side )
				continue;
			const auto tree = Tree::avenue( V3{ x * City::block, y * City::block, 0 }, f );
			if ( !tree ) {
				if ( !blank ) {
					assert( inspect( x, y ) == 0 );
					blank = true;
				}
				continue;
			}
			const unsigned bit = 1u << ( 2 * ( f.side > 0 ) + ( f.end > 0 ) );
			const Model m( *tree, 1, planting::story );
			const unsigned count = unsigned( ( m.m.indices.size() - m.wood - 72 ) / 18 );
			const unsigned variation = 1u << ( count - 8 );
			if ( !( quadrants & bit ) || !( conditions & variation ) ) {
				assert( inspect( x, y ) == count );
				quadrants |= bit;
				conditions |= variation;
			}
		}
	assert( blank && quadrants == 15 && conditions == 7 );
}
