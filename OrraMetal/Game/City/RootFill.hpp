#pragma once
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/FibreSpacing.hpp"
#include "Game/Characters/Garments/FibreSeat.hpp"
#include <bit>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra {
struct RootAnchor {
	uint32_t first, triangle, donor[2];
	V3 barycentric;
};
struct RootMeasure {
	unsigned donors{}, bundles{}, added{};
	float priorGap{}, gap{}, wideGap{}, area{};
};
struct RootBinding {
	std::array<RootMeasure, 2> side{};
	std::vector<RootAnchor> roots;
	std::vector<FibreSeat> bases;
};

// Short free roots and longer followers may share a scalp chart.
struct RootReach {
	float share{}, shortest{}, longest{}, rise{};
};
struct RootSpacing {
	float strength{}, peakCm{}, liftCm{};
};
// Fit new shafts in the open attachment intervals of a parted groom.
// Preserve source order, links and colour. A profile can opt into a
// bounded rest adjustment between the pin and a fixed downstream site.
// The supplied profile defines a right-handed chart of the actual scalp.
template <class Profile> class RootFill {
	static constexpr RootReach reach = [] {
		if constexpr ( requires { Profile::reach; } )
			return Profile::reach;
		return RootReach{};
	}();
	static constexpr RootSpacing spacing = [] {
		if constexpr ( requires { Profile::spacing; } )
			return Profile::spacing;
		return RootSpacing{};
	}();
	static constexpr float chain = std::max( Profile::longest, reach.longest );
	static_assert( reach.share >= 0.f && reach.share <= 1.f && reach.shortest <= reach.longest &&
				   reach.shortest >= 0.f );
	static constexpr unsigned bins = 32;
	static constexpr unsigned steps = Profile::steps;
	static_assert( steps >= 6 && Profile::targetPitch > 0 && Profile::first < Profile::last );
	static_assert( Profile::probeLength > 0 && Profile::probeLength <= Profile::longest );
	static_assert( Profile::minimumBundle > 0 && Profile::minimum > 0 );
	static float fraction( float t ) { return std::clamp( t, 0.f, 1.f ); }
	static unsigned cell( float u ) {
		const float lo = Profile::first - Profile::bound;
		return std::min( bins - 1, unsigned( bins * fraction( ( u - lo ) / ( Profile::last - Profile::first +
																			 2 * Profile::bound ) ) ) );
	}
	static V2 chart( V3 p ) {
		const auto q = p - Profile::origin;
		return V2{ simd_dot( q, Profile::along ), simd_dot( q, Profile::across ) };
	}
	static float cross( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; }
	static float sample( uint32_t key ) {
		key ^= key >> 16;
		key *= 0x7feb352du;
		key ^= key >> 15;
		key *= 0x846ca68bu;
		key ^= key >> 16;
		return float( key >> 8 ) / 16777216.f;
	}
	static void require( bool ok, const char* message ) {
		if ( !ok )
			throw std::runtime_error( message );
	}
	struct Facet {
		V2 start, a, b;
		float inverse;
		uint32_t index;
	};
	struct Site {
		V3 p, weights;
		uint32_t triangle;
	};
	const Mesh& head;
	std::array<std::vector<Facet>, bins> faces;
	Site attach( V2 q ) const {
		Site best{};
		float outer = -std::numeric_limits<float>::infinity();
		for ( const auto& f : faces[cell( q.x )] ) {
			const V2 r = q - f.start;
			const float s = cross( r, f.b ) * f.inverse, t = cross( f.a, r ) * f.inverse;
			if ( s < -.00001f || t < -.00001f || s + t > 1.00001f )
				continue;
			const float x = fraction( s ), y = std::min( 1.f - x, fraction( t ) );
			const V3 weights{ 1.f - x - y, x, y };
			V3 p{};
			for ( int i = 0; i < 3; ++i )
				p += weights[i] * head.vertices[head.indices[f.index + i]].p.xyz;
			const float depth = simd_dot( p, Profile::normal );
			if ( depth <= outer )
				continue;
			outer = depth;
			best = { p, weights, f.index / 3 };
		}
		require( std::isfinite( outer ), "Missing fitted crown triangle" );
		return best;
	}
	struct Donor {
		float s;
		uint32_t knot, last;
	};
	struct Run {
		unsigned begin, end;
	};
	using Roots = std::vector<Donor>;
	static V3 at( const Groom& groom, Donor d, float remaining ) {
		V3 p = groom.knots[d.knot].p.xyz;
		for ( unsigned i = d.knot + 1; i <= d.last; ++i ) {
			const auto q = groom.knots[i].p.xyz;
			const float length = simd_distance( p, q );
			if ( remaining <= length && length > 0.f )
				return p + ( q - p ) * ( remaining / length );
			remaining -= length;
			p = q;
		}
		return p;
	}
	// Reserve follicle widths of *all* source layers, including a
	// finer layer which cannot itself provide a long donor guide.
	struct Occupied {
		std::array<std::vector<V3>, bins> disks;
		void reserve( V2 p, float r ) { disks[cell( p.x )].push_back( V3{ p.x, p.y, r } ); }
		bool available( V2 p, float r ) const {
			const unsigned slot = cell( p.x );
			for ( unsigned k = slot ? slot - 1 : 0; k <= std::min( slot + 1, bins - 1 ); ++k )
				for ( auto q : disks[k] )
					if ( simd_length_squared( q.xy - p ) < ( q.z + r ) * ( q.z + r ) )
						return false;
			return true;
		}
	};
	static std::array<Roots, 2> sources( const Groom& groom, Occupied& occupied, unsigned firstDonor ) {
		std::array<Roots, 2> roots;
		require( !groom.knots.empty() && groom.knots.size() == groom.links.size(),
				 "Missing groom attachment data" );
		for ( uint32_t i = 0; i < groom.knots.size(); ++i ) {
			const Knot& k = groom.knots[i];
			if ( k.t.w != 0.f )
				continue;
			const auto start = chart( k.p.xyz );
			if ( start.x < Profile::first || start.x > Profile::last || !Profile::near( k ) )
				continue;
			occupied.reserve( start, k.p.w );
			if ( i < firstDonor || !Profile::possible( k ) )
				continue;
			uint32_t j = i;
			float length = 0;
			while ( j + 1 < groom.knots.size() && groom.knots[j + 1].t.w > groom.knots[j].t.w &&
					length < chain ) {
				length += simd_distance( groom.knots[j].p.xyz, groom.knots[j + 1].p.xyz );
				++j;
			}
			if ( length < chain )
				continue;
			const Donor d{ start.x, i, j };
			const float split = chart( at( groom, d, Profile::probeLength ) ).y - start.y;
			if ( std::abs( split ) <= Profile::minimumDeparture )
				continue;
			// Additional roots grow only from a stationary source region.
			// Never convert an authored moving guide into a pin.
			if ( std::any_of( groom.links.begin() + i, groom.links.begin() + j + 1,
							  []( uint32_t k ) { return k != 0; } ) )
				continue;
			roots[split > 0.f].push_back( d );
		}
		return roots;
	}
	void seat( Groom& g, RootBinding& result, Occupied& occupied, FibreSeats& pending ) const {
		if constexpr ( requires( const Knot& k ) { Profile::anchor( k ); } ) {

			unsigned owner = 0;
			for ( unsigned first = 0, end; first < g.knots.size(); first = end, ++owner ) {
				end = first + 1;
				while ( end < g.knots.size() && g.knots[end].t.w > g.knots[end - 1].t.w )
					++end;
				const auto& k = g.knots[first];
				if ( !Profile::anchor( k ) || g.links[first] )
					continue;
				const auto q = chart( k.p.xyz );
				if ( q.x < Profile::first || q.x > Profile::last )
					continue;
				const Donor donor{ q.x, first, end - 1 };
				const auto turn = at( g, donor, Profile::probeLength ) - k.p.xyz;
				if ( std::abs( simd_dot( turn, Profile::across ) ) < Profile::minimumDeparture )
					continue;
				const auto height = clearance( k.p.xyz );
				if ( height <= .00012f )
					continue;
				const auto direction = chart( k.p.xyz + k.t.xyz ) - q;
				const float pull = std::min( .070f, .86f * height );
				const auto site = attach( q - direction * pull );
				occupied.reserve( chart( site.p ), k.p.w );
				pending.add(
					g, first, owner, site.p, Profile::normal, [&]( V3 p ) { return clearance( p ); },
					site.triangle, site.weights, result.bases );
			}
		}
	}
	void open( Groom& g, const Roots& d, const std::vector<Run>& runs ) const {
		if constexpr ( spacing.strength > 0 ) {
			FibreSpacing solver;
			std::vector<Knot> source;
			std::vector<float> depth;
			for ( unsigned h = 0; h < runs.size(); ++h ) {
				const auto [first, end] = runs[h];
				const float from = d[first].s, to = d[end - 1].s;
				const float left = h ? from - d[runs[h - 1].end - 1].s : 0.f;
				const float right = h + 1 < runs.size() ? d[runs[h + 1].begin].s - to : 0.f;
				const float half = .5f * spacing.strength;
				for ( unsigned k = first; k < end; ++k ) {
					const auto lane = d[k];
					const auto p = g.knots[lane.knot].p.xyz;
					const auto key = Profile::seed ^ std::bit_cast<unsigned>( p.x ) ^
									 ( std::bit_cast<unsigned>( p.y ) * 73856093u );
					const float u = ( float( k - first ) + sample( key ) ) / ( end - first );
					const float order = .78f * u + .22f * sample( key + 1 );
					const float x = std::lerp( from - left * half, to + right * half, order ) - lane.s;
					const auto at = chart( p );
					const V3 tangent = attach( at + V2{ .06f, 0 } ).p - attach( at - V2{ .06f, 0 } ).p;
					const float rise = x * simd_dot( tangent, Profile::normal ) / .12f;
					const float h = rise + spacing.liftCm * ( .11f + .89f * sample( key + 2 ) );
					std::span<Knot> section( g.knots.data() + lane.knot, lane.last - lane.knot + 1 );
					source.assign( section.begin(), section.end() );
					// Compare each candidate with the source's true emergence.
					// A shaft already below the skin can remain inside but may
					// never sink further into it or re-enter an exposed surface.
					auto depths = [&]( std::span<const Knot> line, auto visit ) {
						float distance = 0;
						for ( unsigned i = 1; i < line.size() && distance < Profile::longest; i++ ) {
							const auto a = line[i - 1].p.xyz, b = line[i].p.xyz;
							distance += simd_distance( a, b );
							visit( clearance( .5f * ( a + b ) ) );
							visit( clearance( b ) );
						}
					};
					depth.clear();
					depths( source, [&]( float d ) { depth.push_back( std::min( 0.f, d ) ); } );
					const float peak = spacing.peakCm * ( .78f + .51f * sample( key + 3 ) );
					float amount = 1.f, lift = h;
					for ( unsigned pass = 0;; ++pass ) {
						if ( pass )
							std::copy( source.begin(), source.end(), section.begin() );
						if ( pass == 8 )
							break; // the source itself is the exact zero opening
						solver.open( section, amount * ( x * Profile::along + lift * Profile::normal ), peak );
						float miss = 0.f;
						unsigned j = 0;
						depths( section, [&]( float d ) {
							if ( j < depth.size() )
								miss = std::max( miss, depth[j] - d );
							++j;
						} );
						if ( miss < .0005f )
							break;
						if ( pass < 3 )
							lift += 1.8f * miss;
						else
							amount *= .32f;
					}
				}
			}
		}
	}
	using Strand = std::array<Knot, steps + 1>;
	static float area( const Strand& q ) {
		float a = 0;
		for ( unsigned i = 1; i <= steps; ++i )
			a += simd_distance( q[i].p.xyz, q[i - 1].p.xyz ) * ( q[i].p.w + q[i - 1].p.w );
		return a;
	}
	RootAnchor grow( Strand& shaft, const Groom& g, Donor lo, Donor hi, float sign, float u, unsigned key,
					 bool full, float span, float radius, float group, Occupied& occupied ) const {
		const auto& a = g.knots[lo.knot];
		const auto& b = g.knots[hi.knot];
		const float weight = fraction( ( u - lo.s ) / ( hi.s - lo.s ) );
		const auto hue = sample( key + 4 ) < weight ? b.d.xyz : a.d.xyz;
		const auto seam = Profile::line( u );
		V2 start{ u, seam.x + sign * ( seam.y * ( .79f + .45f * sample( key + 1 ) ) +
									   Profile::edgeVariance * sample( key + 2 ) * sample( key + 2 ) ) };
		if constexpr ( requires { Profile::interleave; } ) {
			const float overlap = sample( key + 15 );
			start.y -= sign * Profile::interleave * overlap * overlap;
		}
		unsigned tries = 0;
		while ( !occupied.available( start, 1.2f * radius ) ) {
			require( ++tries <= 24, "No free follicle surface" );
			start.y += sign * radius * 2.f;
		}
		occupied.reserve( start, 1.2f * radius );
		const auto home = attach( start );
		const float splay = Profile::tilt * ( 2.f * sample( key + 3 ) - 1.f );
		const float lift = Profile::lift * ( .55f + .84f * sample( key + 5 ) );
		const float bend = .055f * ( sample( key + 6 ) - .5f );
		const auto delta = [&]( float distance ) {
			const auto path = [&]( Donor d ) { return at( g, d, distance ) - g.knots[d.knot].p.xyz; };
			return ( 1.f - weight ) * path( lo ) + weight * path( hi );
		};
		// Fit a quadratic through measured neighbour departures. Follow
		// the bank on the scalp even where the donor rises into the mass.
		const auto chord = [&]( float distance ) {
			const auto shift = delta( distance );
			return V2{ std::clamp( simd_dot( shift, Profile::along ) / distance, -.56f, .56f ),
					   sign * std::clamp( sign * simd_dot( shift, Profile::across ) / distance, .78f, 1.f ) };
		};
		const auto early = chord( .38f * span );
		const auto late = chord( span );
		const auto startSlope = early + V2{ splay, 0 };
		const auto turn = late - early + V2{ bend, 0 };
		// Interpolate the corresponding physical distance down each lock.
		// Only the source edge of a single supporting surface is used for
		// lift. Longer fibres continue on the measured curves as they turn
		// away from that chart, without projecting back onto the skin.
		const auto middle = [&]( float f ) {
			const float u = span * f;
			const auto direction = delta( u );
			const float crest = 1.f - std::exp( -u / ( .33f + .21f * sample( key + 16 ) ) );
			const float settle = fraction( u / 1.23f );
			const float rise = reach.rise * ( .35f + .65f * sample( key + 19 ) ) * crest;
			const float inset = ( .23f + .28f * sample( key + 20 ) ) * ( 1.f - settle ) * ( 1.f - settle ) *
								simd_dot( direction, Profile::across );
			const float spread =
				u * splay * ( 1.f - .76f * f ) + bend * 4.f * f * ( 1.f - f ) +
				fraction( u / 1.6f ) * ( 2.f - fraction( u / 1.6f ) ) * ( sample( key + 24 ) - .5f ) * .27f;
			V3 p =
				home.p + direction + spread * Profile::along + rise * Profile::normal - inset * Profile::across;
			if ( u <= Profile::longest ) {
				const auto face = attach( chart( p ) );
				const float gap = simd_dot( p - face.p, Profile::normal );
				const float floor = .068f * settle;
				p += std::max( 0.f, floor - gap ) * Profile::normal;
			}
			return p;
		};
		for ( unsigned j = 0; j <= steps; ++j ) {
			const float phase = float( j ) / steps;
			const float f = full ? phase * ( .215f + .785f * phase ) : phase;
			const auto shortPath = [&] {
				const V2 q = start + ( span * f ) * ( startSlope + .84f * f * turn );
				const auto surface = j ? attach( q ) : home;
				const float h = f * ( lift * ( 1.f + .5f * ( 1.f - f ) ) + .06f * ( 1.f - f ) );
				return surface.p + h * Profile::normal;
			};
			const V3 p = !j ? home.p : full ? middle( f ) : shortPath();
			const float taper = fraction( ( 1.f - f ) / .42f );
			const float gauge = radius * ( .85f + .15f * fraction( f / .22f ) ) * taper * ( 2.f - taper );
			shaft[j] = { simd_make_float4( p, gauge ), {}, simd_make_float4( hue, group ) };
		}
		if ( full ) {
			auto prior = shaft[0].p.xyz;
			for ( unsigned j = 1; j < steps; ++j ) {
				V3 point = shaft[j].p.xyz;
				shaft[j].p.xyz = .26f * prior + .48f * point + .26f * shaft[j + 1].p.xyz;
				prior = point;
			}
		}
		float arc[steps + 1]{};
		for ( unsigned j = 1; j <= steps; ++j )
			arc[j] = arc[j - 1] + simd_distance( shaft[j].p.xyz, shaft[j - 1].p.xyz );
		for ( unsigned j = 0; j <= steps; ++j ) {
			const unsigned left = j ? j - 1 : 0, right = std::min( j + 1, steps );
			const V3 slope = shaft[right].p.xyz - shaft[left].p.xyz;
			require( simd_length_squared( slope ) > 1.e-8f && std::isfinite( arc[steps] ),
					 "Collapsed added strand" );
			shaft[j].t = simd_make_float4( simd_normalize( slope ), arc[j] / arc[steps] );
		}
		return { 0, home.triangle, { lo.knot, hi.knot }, home.weights };
	}

public:
	explicit RootFill( const Mesh& mesh ) : head( mesh ) {
		require( mesh.indices.size() % 3 == 0, "Invalid scalp topology" );
		for ( unsigned i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto& a = mesh.vertices.at( mesh.indices[i] );
			if ( !Profile::skin( a ) )
				continue;
			const auto& b = mesh.vertices.at( mesh.indices[i + 1] );
			const auto& c = mesh.vertices.at( mesh.indices[i + 2] );
			if ( !Profile::skin( b ) || !Profile::skin( c ) )
				continue;
			const auto p = chart( a.p.xyz ), q = chart( b.p.xyz ), r = chart( c.p.xyz );
			const float det = cross( q - p, r - p );
			if ( std::abs( det ) < 1.e-7f )
				continue;
			const unsigned first = cell( std::min( { p.x, q.x, r.x } ) ),
						   last = cell( std::max( { p.x, q.x, r.x } ) );
			for ( unsigned k = first; k <= last; ++k )
				faces[k].push_back( { p, q - p, r - p, 1.f / det, i } );
		}
	}
	float clearance( V3 p ) const {
		const auto ground = attach( chart( p ) );
		return simd_dot( p - ground.p, Profile::normal );
	}
	// Call once, after import and before generating *either* set of
	// ribbon indices. Only modify the temporary, unpublished import.
	RootBinding append( Groom& g, unsigned firstDonor = 0 ) const {
		Occupied occupied;
		if constexpr ( requires( const Knot& k ) { Profile::anchor( k ); } ) {
			if ( g.paths.empty() )
				for ( unsigned first = 0, end; first < g.knots.size(); first = end ) {
					end = first + 1;
					while ( end < g.knots.size() && g.knots[end].t.w > g.knots[end - 1].t.w )
						++end;
					g.paths.push_back(
						{ uint8_t( TempleRange::identify( g.knots.data() + first, end - first ) ), 0 } );
				}
		}
		auto sourcesBySide = sources( g, occupied, firstDonor );
		RootBinding result;
		std::vector<Knot> added;
		std::array<std::vector<Run>, 2> runsBySide;
		for ( unsigned side = 0; side < 2; ++side ) {
			auto& d = sourcesBySide[side];
			std::sort( d.begin(), d.end(),
					   []( Donor a, Donor b ) { return a.s != b.s ? a.s < b.s : a.knot < b.knot; } );
			auto& runs = runsBySide[side];
			for ( unsigned i = 0, end; i < d.size(); i = end ) {
				for ( end = i + 1; end < d.size() && d[end].s - d[end - 1].s < Profile::spread; ++end ) {
				}
				if ( end - i >= Profile::minimumBundle )
					runs.push_back( { i, end } );
			}
			require( runs.size() >= Profile::minimum, "Incomplete root profile" );
			open( g, d, runs );
		}
		FibreSeats pending;
		seat( g, result, occupied, pending );
		for ( unsigned side = 0; side < 2; ++side ) {
			const auto& d = sourcesBySide[side];
			const auto& runs = runsBySide[side];
			auto& stats = result.side[side];
			stats.bundles = unsigned( runs.size() );
			stats.donors = unsigned( d.size() );
			for ( unsigned h = 1; h < runs.size(); ++h ) {
				const auto a = runs[h - 1], b = runs[h];
				const float from = d[a.end - 1].s, to = d[b.begin].s;
				const float gap = to - from;
				stats.priorGap = std::max( stats.priorGap, gap );
				if ( gap < Profile::spread )
					continue;
				const unsigned count = 4 * unsigned( std::ceil( gap / ( 4 * Profile::targetPitch ) ) );
				const auto seed = Profile::seed + 0x234214bu * ( side + 1 ) + h * 0x804710fu;
				float last = from, wide = from;
				for ( unsigned i = 0; i < count; i += 4 ) {
					const auto packet = seed + i * 1091u;
					const bool full = sample( packet + 13 ) < reach.share;
					const float span = full
										   ? std::lerp( reach.shortest, reach.longest, sample( packet ) )
										   : std::lerp( Profile::shortest, Profile::longest, sample( packet ) );
					const auto choose = [&]( Run r, unsigned key ) {
						return d[r.begin + unsigned( ( r.end - r.begin ) * sample( key ) )];
					};
					const auto left = choose( a, packet + 1 ), right = choose( b, packet + 2 );
					const auto radius =
						.5f * Profile::down * ( g.knots[left.knot].p.w + g.knots[right.knot].p.w );
					float reference = 0;
					// Each quartet conserves projected area through both
					// existing density transitions (4 -> 2 -> 1).
					for ( unsigned j = 0; j < 4; ++j ) {
						const auto key = packet + ( j + 1 ) * 137u;
						const float u = std::lerp( from, to, ( i + j + .24f + .52f * sample( key ) ) / count );
						const unsigned phase = ( j + unsigned( h & 2 ) ) % 4;
						const float group = phase == 0 ? 2.f : phase == 2 ? 5.f : 4.f;
						Strand q;
						auto root = grow( q, g, choose( a, key + 7 ), choose( b, key + 8 ), side ? 1.f : -1.f,
										  u, key, full, span, radius, group, occupied );
						root.first = uint32_t( g.knots.size() + added.size() );
						result.roots.push_back( root );
						const float pigmentArea = area( q );
						require( pigmentArea > 0.f && std::isfinite( pigmentArea ),
								 "Invalid added strand area" );
						if ( !j )
							reference = pigmentArea;
						const float adjust = reference / pigmentArea;
						require( .85f * adjust <= 1.2f, "Added root exceeds reserved area" );
						for ( auto& p : q )
							p.p.w *= adjust;
						added.insert( added.end(), q.begin(), q.end() );
						stats.area += reference;
						++stats.added;
						stats.gap = std::max( stats.gap, u - last );
						last = u;
						if ( group == 2.f ) {
							stats.wideGap = std::max( stats.wideGap, u - wide );
							wide = u;
						}
					}
				}
				stats.gap = std::max( stats.gap, to - last );
				stats.wideGap = std::max( stats.wideGap, to - wide );
			}
		}
		for ( auto& r : result.roots ) {
			r.first += pending.size();
			for ( auto& d : r.donor )
				d = pending.shifted( d );
		}
		require( g.knots.size() + pending.size() + added.size() <= UINT32_MAX / 6, "Too many root knots" );
		g.knots.reserve( g.knots.size() + pending.size() + added.size() );
		g.links.reserve( g.links.size() + pending.size() + added.size() );
		pending.apply( g );
		g.knots.insert( g.knots.end(), added.begin(), added.end() );
		g.links.insert( g.links.end(), added.size(), 0u );
		if ( !g.paths.empty() )
			for ( const auto& r : result.roots )
				g.paths.push_back(
					{ uint8_t( TempleRange::identify( g.knots.data() + r.first, steps + 1 ) ), 0 } );
		return result;
	}
};
} // namespace orra
