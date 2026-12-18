#pragma once
#include "Game/Characters/Nell/TrimAnchor.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra::tailoring {
// Dynamic motion stays on the original NY01, OF01 and ear settings.
// Curved refinement and applied needlework live in those triangles'
// own moving frames. The material splits and source indices survive.
class Ornament {
public:
	struct Statistics {
		size_t original{}, refined{}, relief{}, loops{};
		float peakCm{}, minimumAreaRatio = 1.f;
	};
	ReliefSet mounts;
	std::vector<Vertex> points;
	std::vector<unsigned> faces;
	std::array<Statistics, 4> tally{};
	size_t reduced = 0;
	enum Band { Stand, Lawn, Cord, Pendant };

private:
	using Face = std::array<unsigned, 3>;
	struct Plane {
		V3 a, x, y, t, b, n;
		float scale;
		Face ids;
		Plane( const Mesh& m, Face vertices ) : ids( vertices ) {
			a = m.vertices.at( ids[0] ).p.xyz;
			x = m.vertices.at( ids[1] ).p.xyz - a;
			y = m.vertices.at( ids[2] ).p.xyz - a;
			V3 z = simd_cross( x, y );
			scale = simd_length( z );
			if ( !( scale > .0000004f ) )
				throw std::runtime_error( "Degenerate relief support" );
			n = z / scale;
			t = simd_normalize( x );
			b = simd_cross( n, t );
		}
		ReliefMount bind( unsigned base, V3 p, V3 normal ) const {
			V3 d = p - a;
			float u = simd_dot( d, simd_cross( y, n ) ) / scale;
			float v = simd_dot( d, simd_cross( n, x ) ) / scale;
			V4 place = { u, v, simd_dot( d, n ), 0 };
			V4 r = { simd_dot( normal, t ), simd_dot( normal, b ), simd_dot( normal, n ), 0 };
			if ( !( simd_length_squared( place ) < 256.f &&
					std::abs( simd_length_squared( r ) - 1.f ) < .005f ) )
				throw std::runtime_error( "Invalid relief address" );
			return { ids[0], ids[1], ids[2], base, place, r };
		}
	};
	struct Displaced {
		V3 flat;
		unsigned owner;
		bool raised;
	};
	struct Split {
		V3 axis;
		float scale;
		size_t first, last;
		Band band;
	};
	std::vector<Displaced> motion;
	std::vector<Split> surfaces;

	// At a tight return the normal of one ply can approach the opposite
	// ply's normal. Limit only the relief of the affected samples, sharing
	// the decision across every UV copy and both adjacent cells. Never
	// alter the source corners. Reject an unresolved or inverted face.
	void bound( const Mesh& mesh ) {
		std::vector<V3> positions( points.size() );
		std::vector<float> scale( points.size(), 1.f );
		std::vector<unsigned> change;
		for ( size_t i = 0; i < points.size(); i++ )
			positions[i] = points[i].p.xyz;
		auto point = [&]( unsigned id ) -> V3 {
			return id < start ? mesh.vertices[id].p.xyz : positions[id - start];
		};
		for ( int pass = 0; pass <= 14; ++pass ) {
			for ( auto& count : tally )
				count.minimumAreaRatio = 1.f;
			change.clear();
			for ( const auto& s : surfaces ) {
				for ( size_t i = s.first; i < s.last; i += 3 ) {
					V3 p = point( faces[i] );
					V3 cross = simd_cross( point( faces[i + 1] ) - p, point( faces[i + 2] ) - p );
					float ratio = simd_dot( cross, s.axis ) * s.scale;
					auto& statistic = tally[s.band];
					statistic.minimumAreaRatio = std::min( statistic.minimumAreaRatio, ratio );
					if ( ratio >= .30f && ratio <= 3.5f )
						continue;
					for ( unsigned j = 0; j < 3; ++j )
						if ( faces[i + j] >= start ) {
							const auto& wave = motion[faces[i + j] - start];
							if ( !wave.raised )
								throw std::runtime_error( "Unknown relief station" );
							change.push_back( wave.owner );
						}
				}
			}
			if ( change.empty() )
				break;
			if ( pass == 14 )
				throw std::runtime_error( "Folded collar triangle" );
			std::sort( change.begin(), change.end() );
			change.erase( std::unique( change.begin(), change.end() ), change.end() );
			for ( unsigned i : change )
				scale[i] *= .5f;
			for ( unsigned i = 0; i < points.size(); ++i ) {
				const auto& span = motion[i];
				if ( !span.raised || scale[span.owner] == 1.f )
					continue;
				const auto& leader = motion[span.owner];
				positions[i] = leader.flat + scale[span.owner] * ( points[span.owner].p.xyz - leader.flat );
			}
		}
		for ( unsigned i = 0; i < points.size(); ++i ) {
			const auto& wave = motion[i];
			if ( !wave.raised || scale[wave.owner] == 1.f )
				continue;
			auto& back = mounts.principal[i];
			const Plane frame( mesh, { back.a, back.b, back.c } );
			back = frame.bind( start, positions[i], points[i].n.xyz );
			points[i].p.xyz = positions[i];
			++reduced;
		}
		std::vector<Displaced>().swap( motion );
		std::vector<Split>().swap( surfaces );
	}

	unsigned start = 0;
	using Edge = std::array<float, 7>;
	// The same point can have two UVs and different normals. Give it
	// the exact same backing on both sides, even at a closed tube cap.
	std::map<Edge, unsigned> edge;
	static Edge key( V3 a, V3 b, float u ) {
		std::array<float, 3> x{ a.x, a.y, a.z }, y{ b.x, b.y, b.z };
		if ( y < x ) {
			std::swap( x, y );
			u = 1.f - u;
		}
		return { x[0], x[1], x[2], y[0], y[1], y[2], std::round( u * 120.f ) };
	}
	static V3 normalOf( const Vertex& v ) { return simd_normalize( v.n.xyz ); }
	// seat, ridge, cord and rub are four integers carried in one float.
	// Interpolating the float itself leaks ridges into the lace flag.
	static float finish( float a, float b, float c, V3 w ) {
		unsigned z[3]{ unsigned( a ), unsigned( b ), unsigned( c ) };
		unsigned packed = 0;
		for ( unsigned s : { 0u, 6u, 12u, 17u, 22u, 23u } ) {
			const unsigned mask = s >= 22 ? 1 : ( s < 12 ? 63 : 31 );
			const V3 values = { float( ( z[0] >> s ) & mask ), float( ( z[1] >> s ) & mask ),
								float( ( z[2] >> s ) & mask ) };
			packed |= std::min( mask, unsigned( .5f + simd_dot( w, values ) ) ) << s;
		}
		return float( packed );
	}
	unsigned push( const Plane& plane, Vertex v, V3 p, V3 n ) {
		if ( points.size() > 460000 || !std::isfinite( simd_reduce_add( p ) ) )
			throw std::runtime_error( "Excess ornament or invalid point" );
		unsigned slot = start + unsigned( points.size() );
		mounts.principal.push_back( plane.bind( start, p, n ) );
		v.p.xyz = p;
		v.n.xyz = n;
		motion.push_back( { p, unsigned( points.size() ), false } );
		points.push_back( v );
		return slot;
	}
	// Preserve the old triangle's corners. Project intermediate samples
	// out of the chord using its tangent planes. The denominator is the
	// sagitta factor of a circular arc. Bound relief near a bevel or dart.
	unsigned sample( const Mesh& m, const Plane& plane, V3 w, Band band ) {
		for ( unsigned j = 0; j < 3; j++ )
			if ( w[j] == 1.f )
				return plane.ids[j];
		const Vertex& a = m.vertices[plane.ids[0]];
		const Vertex& b = m.vertices[plane.ids[1]];
		const Vertex& c = m.vertices[plane.ids[2]];
		const V3 source[3]{ a.p.xyz, b.p.xyz, c.p.xyz };
		const V3 directions[3]{ normalOf( a ), normalOf( b ), normalOf( c ) };
		V3 n = directions[0] * w.x + directions[1] * w.y + directions[2] * w.z;
		float mag = simd_length( n );
		if ( !( mag > .03f ) )
			throw std::runtime_error( "Opposed trim normals" );
		n /= mag;
		Vertex v = a;
		const V3 base = plane.a + w.y * plane.x + w.z * plane.y;
		v.c.xyz = w.x * a.c.xyz + w.y * b.c.xyz + w.z * c.c.xyz;
		v.uv.xy = w.x * a.uv.xy + w.y * b.uv.xy + w.z * c.uv.xy;
		if ( band != Pendant )
			v.c.w = finish( a.c.w, b.c.w, c.c.w, w );
		V3 p = base;
		unsigned other = UINT32_MAX;
		for ( unsigned j = 0; j < 3; j++ ) {
			if ( w[j] != 0.f )
				continue;
			const unsigned l = ( j + 1 ) % 3, r = ( j + 2 ) % 3;
			auto [where, added] = edge.try_emplace( key( source[l], source[r], w[r] ), points.size() );
			if ( !added )
				other = where->second;
			break;
		}
		if ( other != UINT32_MAX ) {
			auto back = mounts.principal.at( other );
			p = points.at( other ).p.xyz;
			// Motion is shared but the lighting normal can split.
			Plane previous( m, { back.a, back.b, back.c } );
			auto id = push( previous, v, p, n );
			mounts.principal.back().place = back.place;
			motion.back() = motion.at( other );
			return id;
		}
		float rise = 0, span = 0;
		for ( unsigned j = 0; j < 3; ++j ) {
			rise += w[j] * simd_dot( directions[j], source[j] - base );
			span += w[j] * simd_length_squared( source[j] - base );
		}
		const float cap = std::min( .34f * std::sqrt( span ), band == Stand	 ? .034f
															  : band == Lawn ? .047f
																			 : .028f );
		const float amount = std::clamp( rise / ( 1.f + mag ), -cap, cap );
		p += n * amount;
		auto& s = tally[band];
		s.peakCm = std::max( s.peakCm, std::abs( amount ) );
		s.relief += std::abs( amount ) > .0002f;
		const auto id = push( plane, v, p, n );
		motion.back() = { base, id - start, true };
		return id;
	}
	void subdivide( const Mesh& m, const Plane& a, unsigned density, Band band ) {
		auto& s = tally[band];
		++s.original;
		unsigned grid[5][5]{};
		if ( density < 2 || density > 4 )
			throw std::invalid_argument( "Invalid subdivision order" );
		for ( unsigned r = 0; r <= density; r++ )
			for ( unsigned j = 0; j + r <= density; j++ )
				grid[r][j] = sample(
					m, a, V3{ float( density - r - j ), float( j ), float( r ) } / float( density ), band );
		const auto first = faces.size();
		auto add = [&]( unsigned i, unsigned j, unsigned k ) {
			faces.insert( faces.end(), { i, j, k } );
			++s.refined;
		};
		for ( unsigned r = 0; r < density; r++ )
			for ( unsigned j = 0; j + r < density; j++ ) {
				add( grid[r][j], grid[r][j + 1], grid[r + 1][j] );
				if ( r + j + 1 < density )
					add( grid[r][j + 1], grid[r + 1][j + 1], grid[r + 1][j] );
			}
		surfaces.push_back( { a.n, float( density * density ) / a.scale, first, faces.size(), band } );
	}
	// The source hoop is a tube taken all the way back to its first
	// centre. The two end cuts have different phases and opposing caps.
	// Recover the periodic axis from all the measured cross sections,
	// including the original winding and in-plane eccentricity. Both
	// the fixed hoop and the gold bezel close around their own planes.
	// The suspension, backing, stone and opal keep their original mounts.
	template <unsigned stations>
	void rollWire( const Mesh& m, const std::vector<Face>& tube, float gaugeLow, float gaugeHigh ) {
		constexpr unsigned facets = 5, sweep = stations * 6, sides = 24;
		constexpr float tau = 6.283185307179586f;
		if ( tube.size() != 2 * facets * stations + 2 * ( facets - 2 ) )
			throw std::runtime_error( "Missing closed wire" );
		auto index = [&]( unsigned i, unsigned j ) {
			bool last = i == stations;
			return tube.at( 2 * ( facets * ( last ? i - 1 : i ) + j ) + unsigned( last ) )[last ? 2 : 0];
		};
		const auto& seed = m.vertices.at( index( 0, 0 ) );
		std::array<V3, stations + 1> path{};
		float gauge = 0;
		V3 origin{}, x{}, y{};
		const V3 ref = seed.p.xyz;
		for ( unsigned i = 0; i <= stations; i++ ) {
			V3 d{};
			for ( unsigned j = 0; j < facets; j++ )
				d += m.vertices.at( index( i, j ) ).p.xyz - ref;
			path[i] = d / float( facets );
			if ( i == stations )
				break;
			const float angle = tau * float( i ) / stations;
			origin += path[i];
			x += path[i] * std::cos( angle );
			y += path[i] * std::sin( angle );
			for ( unsigned j = 0; j < facets; j++ )
				gauge += simd_length( m.vertices[index( i, j )].p.xyz - ref - path[i] );
		}
		origin /= float( stations );
		x *= 2.f / stations;
		y *= 2.f / stations;
		gauge /= float( facets * stations );
		if ( !( gauge > gaugeLow && gauge < gaugeHigh && simd_length( simd_cross( x, y ) ) > .18f ) )
			throw std::runtime_error( "Invalid earring gauge" );
		auto rail = [&]( float a ) -> V3 { return origin + x * std::cos( a ) + y * std::sin( a ); };
		for ( unsigned i = 0; i <= stations; i++ ) {
			const float theta = tau * float( i ) / stations;
			if ( !( simd_distance( path[i], rail( theta ) ) < .0002f ) )
				throw std::runtime_error( "Unclosed earring seam" );
			for ( unsigned j = 0; j < facets; j++ ) {
				auto v = m.vertices.at( index( i, j ) );
				if ( !( std::abs( simd_distance( v.p.xyz - ref, path[i] ) - gauge ) < .00025f &&
						v.c.w == seed.c.w && v.uv.z == seed.uv.z && v.p.w == seed.p.w && v.uv.w == seed.uv.w ) )
					throw std::runtime_error( "Unbound hoop surface" );
			}
		}
		// A wide triangle of the actual rigid pin avoids amplifying
		// round-off from a tiny bevel into a visible step at the seam.
		Plane frame( m, { index( 0, 0 ), index( stations / 3, 0 ), index( 2 * stations / 3, 0 ) } );
		V3 pole = simd_normalize( simd_cross( x, y ) );
		const unsigned first = start + unsigned( points.size() );
		for ( unsigned i = 0; i < sweep; i++ ) {
			const float theta = tau * float( i ) / sweep;
			const V3 centre = ref + rail( theta );
			const V3 tang = simd_normalize( y * std::cos( theta ) - x * std::sin( theta ) );
			const V3 out = simd_cross( tang, pole );
			const Vertex& a = m.vertices[index( i / 6, 0 )];
			const Vertex& b = m.vertices[index( ( i / 6 + 1 ) % stations, 0 )];
			Vertex v = a;
			v.c.xyz = a.c.xyz + float( i % 6 ) / 6.f * ( b.c.xyz - a.c.xyz );
			for ( unsigned j = 0; j < sides; j++ ) {
				const float phi = tau * float( j ) / sides;
				const V3 n = pole * std::cos( phi ) + out * std::sin( phi );
				push( frame, v, centre + gauge * n, n );
			}
		}
		for ( unsigned i = 0; i < sweep; i++ )
			for ( unsigned j = 0; j < sides; j++ ) {
				const unsigned a = first + i * sides, b = first + ( ( i + 1 ) % sweep ) * sides,
							   next = ( j + 1 ) % sides;
				faces.insert( faces.end(), { a + j, a + next, b + next, a + j, b + next, b + j } );
			}
		auto& stats = tally[Pendant];
		stats.original += tube.size();
		stats.refined += 2 * sweep * sides;
		stats.loops++;
	}
	struct Support {
		Face first;
		Face second{};
		float share = 0.f;
	};
	struct Lane {
		std::span<const unsigned> ids;
		unsigned sides, steps;
		const Mesh* mesh;
		unsigned at( unsigned row, unsigned j ) const {
			const auto k = row == steps ? row - 1 : row;
			return ids[6 * ( k * sides + j % sides ) + ( row == steps ? 5 : 0 )];
		}
		V3 site( unsigned row, unsigned j ) const { return mesh->vertices.at( at( row, j ) ).p.xyz; }
		V3 centre( unsigned row ) const {
			V3 p{};
			for ( unsigned k = 0; k < sides; k++ )
				p += site( row, k );
			return p / float( sides );
		}
		V3 tangent( unsigned k ) const {
			if ( k == 0 )
				return centre( 1 ) - centre( 0 );
			if ( k == steps )
				return centre( k ) - centre( k - 1 );
			return .5f * ( centre( k + 1 ) - centre( k - 1 ) );
		}
		// Cubic through each measured centre with a shared tangent on
		// both sides of the joint. Piecewise chord frames could reverse
		// an entire half turn of a fine ply at a sharply curved picot.
		V3 midpoint( float t ) const {
			const float u = std::clamp( t, 0.f, 1.f ) * steps;
			const unsigned i = std::min( unsigned( u ), steps - 1 );
			const float s = u - i;
			return centre( i ) + ( centre( i + 1 ) - centre( i ) ) * s * s * ( 3.f - 2.f * s ) +
				   s * ( 1.f - s ) * ( ( 1.f - s ) * tangent( i ) - s * tangent( i + 1 ) );
		}
		V3 along( float t ) const { return simd_normalize( midpoint( t + .005f ) - midpoint( t - .005f ) ); }
		Face segment( unsigned arc ) const { return { at( arc, 0 ), at( arc + 1, 0 ), at( arc, 2 ) }; }
		Face frame( float t ) const { return segment( std::min( steps - 1, unsigned( t * steps ) ) ); }
		// A rolled stitch spans the break between consecutive backing faces.
		// Carry both fits of the SAME physical sample over one thread span.
		// The weights and their derivatives meet at each end. Never blend
		// between two unrelated pleats or between opposite layers of the lace.
		Support span( float t ) const {
			const float s = t * steps;
			unsigned joint = unsigned( s + .5f );
			if ( !joint || joint >= steps )
				return { frame( t ) };
			constexpr float overlap = 1.f / 3.f;
			const float w = ease( float( joint ) - overlap, float( joint ) + overlap, s );
			if ( w <= 0.f || w >= 1.f )
				return { frame( t ) };
			return { segment( joint - 1 ), segment( joint ), w };
		}
	};
	// An actual round thread with a continuous frame at bends. A crossing
	// is represented by two independently moving sections, with air between.
	template <class Centre, class Anchor>
	void embroider( const Mesh& m, unsigned steps, Vertex seed, float radius, Centre curve, Anchor backing ) {
		constexpr unsigned slices = 7;
		constexpr float tau = 6.283185307179586f;
		const unsigned first = start + unsigned( points.size() );
		V3 along{};
		V3 previous{};
		for ( unsigned k = 0; k <= steps; ++k ) {
			float u = float( k ) / steps;
			const V3 p = curve( u );
			const V3 span =
				curve( std::min( 1.f, u + .33f / steps ) ) - curve( std::max( 0.f, u - .33f / steps ) );
			if ( !( simd_length_squared( span ) > 1.e-9f ) )
				throw std::runtime_error( "Unresolved collar thread direction" );
			V3 tangent = simd_normalize( span );
			const auto support = backing( u );
			const Plane frame( m, support.first );
			const Plane following = support.share > 0.f ? Plane( m, support.second ) : frame;
			if ( !k )
				along = std::abs( simd_dot( tangent, frame.n ) ) < .9f ? frame.n : frame.t;
			along = simd_normalize( along - tangent * simd_dot( along, tangent ) );
			const V3 around = simd_cross( tangent, along );
			const float r = radius * ( .53f + .47f * ease( 0.f, .043f, std::min( u, 1.f - u ) ) );
			for ( unsigned j = 0; j < slices; j++ ) {
				const float phi = float( j ) * tau / slices;
				V3 n = along * std::cos( phi ) + around * std::sin( phi );
				Vertex v = seed;
				v.uv.xy = seed.uv.xy + V2{ .019f * float( j ) / slices, .23f * u };
				const V3 position = p + r * n;
				push( frame, v, position, n );
				if ( support.share > 0.f ) {
					auto& q = mounts.principal.back();
					q.place.w = float( mounts.adjoining.size() + 1 );
					q.grain.w = support.share;
					mounts.adjoining.push_back( following.bind( start, position, n ) );
				}
			}
			if ( k ) {
				if ( !( simd_distance( p, previous ) < .38f ) )
					throw std::runtime_error( "Broken sewn strand" );
				const unsigned base = first + ( k - 1 ) * slices;
				for ( unsigned i = 0; i < slices; i++ ) {
					unsigned a = base + i, b = base + ( i + 1 ) % slices;
					// ORR2 winding is opposite the shaded normal.
					faces.insert( faces.end(), { a, a + slices, b + slices, a, b + slices, b } );
					tally[Cord].refined += 2;
				}
			}
			previous = p;
		}
		++tally[Cord].loops;
	}
	static float ease( float a, float b, float x ) {
		const float t = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	}
	// Follow both gathered cotton cuts. The two plies have separate
	// fibre directions and dyes. Their tails sink through the backing.
	void couch( const Mesh& m, const Lane& rail, unsigned g, bool inner ) {
		constexpr float tau = 6.283185307179586f;
		std::array<V3, 13> rays{};
		if ( rail.steps != 12 || rail.sides != 5 )
			throw std::runtime_error( "Unregistered cord" );
		Vertex v = m.vertices.at( rail.at( 0, 0 ) );
		for ( unsigned j = 0; j <= rail.steps; ++j ) {
			rays[j] = rail.site( j, 0 ) - rail.centre( j );
			float radius = simd_length( rays[j] );
			if ( !( radius > .062f && radius < .13f ) )
				throw std::runtime_error( "Wrong collar cord" );
			if ( j && !( simd_distance( rail.centre( j ), rail.centre( j - 1 ) ) < .8f ) )
				throw std::runtime_error( "Discontinuous picot" );
		}
		for ( unsigned ply = 0; ply < 2; ply++ ) {
			Vertex yarn = v;
			yarn.c.xyz *= ply ? V3{ .62f, .56f, .51f } : V3{ 1.16f, 1.145f, 1.12f };
			embroider(
				m, inner ? 108 : 144, yarn, inner ? .017f : .0195f,
				[&]( float u ) -> V3 {
					float s = u * rail.steps;
					unsigned j = std::min( rail.steps - 1, unsigned( s ) );
					V3 t = rail.along( u );
					V3 normal = rays[j] + ( s - j ) * ( rays[j + 1] - rays[j] );
					normal = simd_normalize( normal - t * simd_dot( t, normal ) );
					V3 cross = simd_cross( t, normal );
					const float angle = tau * ( ( inner ? 6.7f : 8.93f ) * u + float( g ) * .093f + .5f * ply );
					float r = .043f + .057f * ease( .0f, .04f, std::min( u, 1.f - u ) );
					return rail.midpoint( u ) + r * ( std::cos( angle ) * normal + std::sin( angle ) * cross );
				},
				[&]( float u ) { return rail.span( u ); } );
		}
	}
	// Open picots are tied into the crown of a scallop. The plane
	// and pitch come from the tangent and the interval between the two
	// physical rows. Each loop has a pair of buried feet and a crossover.
	void picots( const Mesh& m, const Lane& rim, const Lane& foot, unsigned g ) {
		constexpr float tau = 6.283185307179586f;
		for ( unsigned j = 0; j < 5; ++j ) {
			const float u = ( j + 1 ) / 6.f;
			V3 p = rim.midpoint( u ), along = rim.along( u );
			V3 bridge = p - foot.midpoint( u );
			V3 y = bridge - along * simd_dot( bridge, along );
			if ( !( simd_length_squared( y ) > 1.e-5f ) )
				throw std::runtime_error( "Lost picot interval" );
			y = simd_normalize( y );
			const V3 z = simd_cross( along, y );
			const Face root = rim.frame( u );
			Vertex yarn = m.vertices.at( root[0] );
			yarn.c.xyz *= V3{ 1.09f, 1.095f, 1.087f };
			const float r = .079f + .011f * std::cos( float( g + j ) * 1.75f );
			const float side = ( g + j ) % 2 ? -1.f : 1.f;
			embroider(
				m, 20, yarn, .017f,
				[&]( float t ) -> V3 {
					const float theta = t * tau;
					const float crown = .5f - .5f * std::cos( theta );
					return p + along * ( r * std::sin( theta ) + .042f * ( t - .5f ) ) +
						   y * ( .060f + crown * r * 2.55f ) +
						   z * ( side * ( .034f * std::cos( .5f * theta ) + .014f * std::sin( theta ) ) );
				},
				[&]( float ) { return Support{ root }; } );
		}
	}
	// Recover the two open rows on the outer flounce. Each corner
	// below references the actual cut from the fitted mesh. The fine
	// stitches cannot stay behind on a turn or at the pendant contact.
	void needlework( const Mesh& m, size_t innerStart, size_t first ) {
		constexpr float tau = 6.283185307179586f;
		for ( unsigned g = 0; g < 21; g++ ) {
			std::span<const unsigned> span( m.indices );
			auto run = span.subspan( first + 3 * 586 * g, 3 * 586 );
			const Lane rim{ run.first( 3 * 126 ), 5, 12, &m };
			const Lane foot{ run.subspan( 3 * 126, 3 * 92 ), 4, 11, &m };
			Vertex v = m.vertices.at( rim.at( 0, 0 ) );
			const Lane lining{ span.subspan( innerStart + 3 * 126 * g, 3 * 126 ), 5, 12, &m };
			couch( m, lining, g, true );
			couch( m, rim, g, false );
			picots( m, rim, foot, g );
			// Pairs of buttonhole bars link the arches and the lower row
			// on either flank. Opposed offsets make the over-under join.
			for ( unsigned half = 0; half < 2; half++ ) {
				const float u0 = half ? .657f : .221f, u1 = u0 + .122f;
				V3 chord = rim.midpoint( u1 ) - rim.midpoint( u0 );
				V3 weft = foot.midpoint( u0 ) - rim.midpoint( u0 );
				V3 n = simd_normalize( simd_cross( chord, weft ) );
				const auto arc = unsigned( std::round( 12 * u0 ) );
				const Face anchor = { rim.at( arc, 0 ), rim.at( arc + 2, 0 ),
									  foot.at( unsigned( 11 * u0 ), 0 ) };
				for ( unsigned slant = 0; slant < 2; slant++ ) {
					const V3 a = rim.midpoint( slant ? u0 : u1 );
					const V3 b = foot.midpoint( slant ? u1 : u0 );
					Vertex bar = v;
					bar.c.xyz *= V3{ .92f, .89f, .82f };
					embroider(
						m, 12, bar, .014f,
						[&]( float t ) -> V3 {
							const float arch = std::sin( .5f * tau * t );
							return a + ( b - a ) * t + n * ( ( slant ? .027f : -.027f ) * arch ) +
								   chord * ( .037f * std::sin( t * tau ) );
						},
						[&]( float ) { return Support{ anchor }; } );
				}
			}
		}
	}
	// Geometry registration, not view selection. These counts come from
	// the two 189-station, seven-course strips and 21 matched scallops
	// in nell_tailor, and the four closed settings in nell_face.
	static bool cotton( const Vertex& a ) { return a.p.w == 4.f && a.uv.w == 3.f && a.p.z > 142.f; }
	static bool drop( const Vertex& a ) {
		return a.uv.w == 4.f && ( a.p.w == 7.f || a.p.w == 8.f ) && ( a.uv.z == -1.f || a.uv.z == -2.f );
	}

public:
	explicit Ornament( const Mesh& m ) {
		const size_t count = m.indices.size();
		if ( count % 3 || m.vertices.empty() || m.vertices.size() > UINT32_MAX - 500000 )
			throw std::runtime_error( "Invalid mounting mesh" );
		start = unsigned( m.vertices.size() );
		const auto first = std::find_if( m.indices.begin(), m.indices.end(),
										 [&]( unsigned i ) { return cotton( m.vertices.at( i ) ); } );
		const size_t neck = size_t( first - m.indices.begin() );
		static constexpr size_t band = 5712, buttons = 328, strip = 7 * 189 * 2, inner = 126 * 21,
								outer = 586 * 21;
		if ( first == m.indices.end() || neck % 3 || neck < 3 * ( band + buttons ) ||
			 neck + 3 * ( 2 * strip + inner + outer ) > count )
			throw std::runtime_error( "Missing needle lace" );
		const size_t stand = neck - 3 * ( band + buttons ), arc = neck + 3 * strip, edge2 = arc + 3 * inner,
					 rim = edge2 + 3 * strip, stop = rim + 3 * outer;
		mounts.principal.reserve( 285000 );
		points.reserve( 285000 );
		faces.reserve( count + 870000 );
		std::array<unsigned, 2> stems{}, jewels{};
		std::array<std::vector<Face>, 2> pins, bezels;
		for ( size_t i = 0; i < count; i += 3 ) {
			Face source = { m.indices[i], m.indices[i + 1], m.indices[i + 2] };
			const auto& p = m.vertices.at( source[0] );
			const bool lace = i >= neck && i < stop;
			const bool ground = i >= stand && i < neck - 3 * buttons;
			if ( lace != cotton( p ) )
				throw std::runtime_error( "Split neck material" );
			if ( !lace && !ground && !drop( p ) ) {
				faces.insert( faces.end(), source.begin(), source.end() );
				continue;
			}
			const bool pendant = drop( p );
			for ( unsigned v : source ) {
				const Vertex& a = m.vertices.at( v );
				if ( a.p.w != p.p.w || a.uv.w != p.uv.w || ( lace && !cotton( a ) ) ||
					 ( ground && ( a.p.w != 3.f || a.uv.w != 3.f || a.p.z < 140.f ) ) ||
					 ( pendant && ( !drop( a ) || a.uv.z != p.uv.z || ( a.p.y < 0 ) != ( p.p.y < 0 ) ) ) )
					throw std::runtime_error( "Trim crosses a surface boundary" );
			}
			if ( pendant ) {
				unsigned side = p.p.y < 0;
				if ( p.uv.z == -1.f ) {
					pins[side].push_back( source );
					continue;
				}
				if ( p.p.w == 8.f && p.c.w == -2.f ) {
					bezels[side].push_back( source );
					continue;
				}
				if ( p.p.w == 7.f )
					++stems[side];
				else
					++jewels[side];
			}
			const Band role = ground	? Stand
							  : pendant ? Pendant
										: ( ( i < arc || ( i >= edge2 && i < rim ) ) ? Lawn : Cord );
			const unsigned steps = role == Pendant ? 4 : role == Cord ? 3 : 2;
			subdivide( m, Plane( m, source ), steps, role );
			if ( i + 3 == stop )
				needlework( m, arc, rim );
		}
		for ( unsigned i = 0; i < 2; i++ )
			if ( pins[i].size() != 226 || stems[i] != 20 || jewels[i] != 558 || bezels[i].size() != 206 )
				throw std::runtime_error( "Incomplete earring detail" );
		for ( const auto& pin : pins )
			rollWire<22>( m, pin, .05f, .15f );
		for ( const auto& bezel : bezels )
			rollWire<20>( m, bezel, .042f, .064f );
		if ( tally[Lawn].original != strip * 2 || tally[Cord].original != inner + outer ||
			 tally[Stand].original != band || tally[Cord].loops != 273 ||
			 mounts.principal.size() != points.size() )
			throw std::runtime_error( "Incomplete cut or lace" );
		edge.clear();
		bound( m );
		for ( auto& q : mounts.principal )
			if ( q.place.w > 0.f )
				q.place.w += float( mounts.principal.size() - 1 );
		mounts.validate( start );
	}
	void install( Mesh& m ) {
		if ( m.vertices.size() != start || faces.empty() || points.empty() )
			throw std::runtime_error( "Invalid ornament handoff" );
		m.vertices.insert( m.vertices.end(), points.begin(), points.end() );
		faces.swap( m.indices );
	}
};
} // namespace orra::tailoring
