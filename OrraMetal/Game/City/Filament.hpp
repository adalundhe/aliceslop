#pragma once
#include "Game/Characters/Nell/Groom.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>

namespace orra {
// The triangulated strand exporter can describe a single hair or an
// aggregate. Recover the three *distinct* corners before passing this in.
struct FibreSection {
	uint32_t link;
	V3 p;
	float radius;
	V4 dye;
};

struct FibreProfile {
	float diameterCm; // upper end of one resolved shaft
	float sagCm;	  // transverse tolerance on one Hermite span
	float liftCm;	  // maximum departure from the bundle near its middle
	float looseSagCm{}, spreadCm{}, flightCm{}; // optional mobile refinement
};

// Load-time detailing, all in fitted centimetres. Each fibre keeps a real
// attachment on the first section, and the same material stations, guide,
// optical area and pigment through motion, shadows and both index buffers.
class Filament {
	struct Span {
		V3 a, b, da, db;
		V3 point( float t ) const {
			const auto m = b - a;
			return a + t * ( da + t * ( 3.f * m - 2.f * da - db + t * ( da + db - 2.f * m ) ) );
		}
		V3 slope( float t ) const {
			const auto m = b - a;
			return da + t * ( 2.f * ( 3.f * m - 2.f * da - db ) + 3.f * t * ( da + db - 2.f * m ) );
		}
	};
	struct Node {
		V3 p, tangent;
		uint32_t key;
		V4 dye;
		float radius, material, arc;
	};
	struct Pending {
		std::vector<Knot> knots;
		std::vector<uint32_t> links;
		std::vector<FibrePath> paths;
	} pending;
	std::vector<Node> nodes;
	std::vector<V3> directions;
	static void require( bool ok, const char* what ) {
		if ( !ok )
			throw std::runtime_error( what );
	}
	static V3 unit( V3 x ) {
		const float s = simd_dot( x, x );
		require( s > 1.e-14f && std::isfinite( s ), "Collapsed hair section" );
		return x / std::sqrt( s );
	}
	static float noise( unsigned key ) {
		key ^= key >> 16;
		key *= 0x7feb352du;
		key ^= key >> 15;
		key *= 0x846ca68bu;
		key ^= key >> 16;
		return float( key >> 8 ) / 16777216.f;
	}
	static V3 carry( V3 u, V3 a, V3 b ) {
		// Shortest rotation from the previous tangent, with zero twist.
		const float d = 1.f + simd_dot( a, b );
		require( d > .0001f, "Reversed hair section" );
		return unit( u - ( a + b ) * ( simd_dot( u, b ) / d ) );
	}
	static float smooth( float t ) {
		t = std::clamp( t, 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	}
	float sample( const FibreProfile& profile, std::span<const FibreSection> path, bool mobile, float& reach ) {
		const float sag = mobile ? profile.looseSagCm : profile.sagCm;
		reach = 0.f;
		nodes.clear();
		directions.clear();
		const unsigned last = unsigned( path.size() - 1 );
		float radius = 0;
		for ( unsigned j = 0; j <= last; ++j ) {
			const auto& p = path[j];
			require( std::isfinite( p.radius ) && p.radius > 0 && simd_all( p.dye >= 0.f ),
					 "Invalid hair cross-section" );
			radius = std::max( radius, p.radius );
			const auto a = path[j ? j - 1 : 0].p;
			const auto b = path[std::min( j + 1, last )].p;
			const auto before = j ? p.p - a : b - p.p;
			const auto after = j < last ? b - p.p : p.p - a;
			directions.push_back( unit( unit( before ) + unit( after ) ) );
		}
		float arc = 0;
		auto node = [&]( V3 p, V3 t, uint32_t key, V4 dye, float r, float w ) {
			if ( !nodes.empty() )
				arc += simd_distance( p, nodes.back().p );
			nodes.push_back( { p, unit( t ), key, dye, r, w, arc } );
		};
		for ( unsigned j = 0; j < last; ++j ) {
			const auto& a = path[j];
			const auto& b = path[j + 1];
			if ( a.link != b.link )
				(void)interiorGuide( a.link, b.link, 2 );
			const float length = simd_distance( a.p, b.p );
			// Scale by the material edge to avoid the usual overshoot
			// where a widely sampled turn meets a small terminal span.
			const Span span{ a.p, b.p, directions[j] * length, directions[j + 1] * length };
			node( a.p, directions[j], a.link, a.dye, a.radius, mobile ? reach : float( j ) / last );
			const V3 chord = b.p - a.p;
			float e = 0;
			for ( float t : { .25f, .5f, .75f } )
				e = std::max( e, simd_distance( span.point( t ), a.p + t * chord ) );
			// Articulated guide keys are exact at quarter stations.
			const bool fine = !a.link && !b.link && e > 5.f * sag;
			unsigned step = fine ? 1 : e < sag ? 8 : e < 3.4f * sag ? 4 : 2;
			// Even a straight station can be bent by the live lock or
			// a fingertip. A guide can represent exact quarters only.
			if ( mobile )
				step = std::min( step, length > .65f ? 2u : length > .32f ? 4u : 8u );
			unsigned splice = 0;
			if ( mobile && ( bool( a.link ) != bool( b.link ) ) ) {
				const unsigned span = unsigned( length * 128.f + .5f );
				require( span > 0 && span <= 4095u, "Invalid loose lock attachment length" );
				splice = ( span << 19 ) | ( !b.link ? 0x80000000u : 0u );
				step = 2;
			}
			for ( unsigned k = step; k < 8; k += step ) {
				const float t = .125f * k;
				const auto key = fine ? 0u : interiorGuide( a.link, b.link, k / 2 );
				require( key == guideStation( key ), "Loose lock physical guide overflow" );
				node( span.point( t ), span.slope( t ), key | splice,
					  a.dye + t * ( b.dye - a.dye ), std::lerp( a.radius, b.radius, t ),
					  mobile ? reach + t * length : ( j + t ) / last );
			}
			if ( mobile )
				reach += length;
		}
		const auto& end = path.back();
		node( end.p, directions.back(), end.link, end.dye, end.radius, mobile ? reach : 1.f );
		if ( mobile ) {
			require( reach > 0.f && reach < 31.99f, "Invalid source length on a loose lock" );
			auto station = []( float arc ) { return unsigned( 64.f * arc + .5f ); };
			float prior = -1.f;
			for ( auto& n : nodes ) {
				// Preserve the packed station even at a rounding boundary.
				float u = std::clamp( n.material / reach, 0.f, 1.f );
				if ( station( u * reach ) != station( n.material ) )
					u = std::nextafter( u, u * reach < n.material ? 1.f : 0.f );
				require( u > prior && station( u * reach ) == station( n.material ),
						 "Lost original lock station" );
				prior = n.material = u;
			}
		}
		return 2.f * radius;
	}
	template <class Output>
	void fibre( Output& g, const FibreProfile& profile, V3 anchor, unsigned count, unsigned member,
				unsigned seed, bool mobile ) const {
		const auto& root = nodes.front();
		auto tangent = root.tangent;
		const V3 delta = anchor - root.p;
		const V3 disk = delta - tangent * simd_dot( tangent, delta );
		auto u = member ? unit( disk ) : V3{};
		const float birth = simd_length( disk );
		const float wake = .83f + 1.77f * noise( seed );
		const float tilt = 2.f * noise( seed + 1 ) - 1.f;
		const float drift = .21f + .56f * noise( seed + 2 );
		const float spread = profile.liftCm * ( .22f + .78f * noise( seed + 3 ) );
		const float phase = 6.2831853f * noise( seed + 4 );
		const float span = nodes.back().arc;
		const float flight = noise( seed + 6 );
		const float lift = std::lerp( profile.spreadCm, profile.flightCm, flight * flight * flight * flight );
		const float departure = .19f + .50f * noise( seed + 7 );
		const float returnWidth = .29f + .24f * noise( seed + 8 );
		const unsigned first = unsigned( g.knots.size() );
		for ( const auto& n : nodes ) {
			V3 p = n.p;
			if ( member ) {
				u = carry( u, tangent, n.tangent );
				tangent = n.tangent;
				const float f = n.arc / span;
				const float grow = smooth( n.arc / wake );
				if ( mobile ) {
					// All children emerge at the true pin. Follow their own
					// parallel-transported section direction. Most stay close,
					// with a sparse secondary arc peeling off in free air.
					const float d = ( f - departure ) / returnWidth;
					const float openAir = smooth( 1.f - d * d );
					const float fan = grow * ( .26f + .74f * openAir );
					const float freeTurn = grow * ( tilt + .43f * std::sin( phase + .66f * drift * n.arc ) );
					const auto trail = u * std::cos( freeTurn ) + simd_cross( tangent, u ) * std::sin( freeTurn );
					const float width = lift * fan + n.radius * grow;
					p = n.p + width * trail;
				} else {
					const float envelope = grow * smooth( ( 1.f - f ) / .175f );
					const float turn = envelope * ( .54f * tilt + .36f * std::sin( phase + drift * n.arc ) );
					const auto side = u * std::cos( turn ) + simd_cross( tangent, u ) * std::sin( turn );
					const float open = .56f + .25f * std::cos( phase + .64f * n.arc ) +
									   .19f * std::sin( phase + drift * 1.91f * n.arc );
					const float rise = std::lerp( birth, n.radius * 1.17f, grow ) + spread * open * envelope;
					p += rise * side + tangent * ( ( 1.f - grow ) * simd_dot( root.tangent, delta ) );
					if ( !n.arc )
						p = anchor;
				}
			}
			auto dye = n.dye;
			if ( count == 4 ) {
				// Width transfer in FibreDensity leaves the source centreline
				// at distance and always integrates to four quarter widths.
				constexpr float groups[] = { 2, 4, 5, 4 };
				dye.w = groups[member];
			}
			g.knots.push_back(
				{ simd_make_float4( p, n.radius / count ), simd_make_float4( n.tangent, n.material ), dye } );
			g.links.push_back( n.key );
		}
		if ( member ) {
			const auto last = unsigned( g.knots.size() - 1 );
			for ( unsigned j = first; j <= last; ++j ) {
				auto& t = g.knots[j].t;
				const auto a = g.knots[j].p.xyz - g.knots[j - ( j > first )].p.xyz;
				const auto b = g.knots[j + ( j < last )].p.xyz - g.knots[j].p.xyz;
				t.xyz = j == first ? unit( b ) : j == last ? unit( a ) : unit( unit( a ) + unit( b ) );
			}
		}
	}

public:
	unsigned append( Groom& g, std::span<const FibreSection> path, const std::array<V3, 3>& wall,
					 const FibreProfile& profile, unsigned seed ) {
		require( path.size() >= 3 && profile.diameterCm > 0 && profile.sagCm > 0 && profile.liftCm >= 0,
				 "Invalid filament profile" );
		const auto bank = TempleRange::identify( path.data(), unsigned( path.size() ) );
		const bool mobile = bank >= 1 && bank <= 6 && profile.looseSagCm > 0.f;
		require( profile.looseSagCm >= 0.f && profile.spreadCm >= 0.f && profile.flightCm >= profile.spreadCm,
				 "Invalid loose lock profile" );
		if ( bank && bank != 8 && !mobile ) {
			// Keep two-pin arches, short curls and unconfigured grooms
			// on their original contact charts.
			const unsigned last = unsigned( path.size() - 1 );
			for ( unsigned j = 0; j <= last; ++j ) {
				const auto& k = path[j];
				const auto direction = unit( path[std::min( j + 1, last )].p - path[j ? j - 1 : 0].p );
				g.knots.push_back( { simd_make_float4( k.p, k.radius ),
									 simd_make_float4( direction, float( j ) / last ), k.dye } );
				g.links.push_back( k.link );
			}
			g.paths.push_back( { uint8_t( bank ), 0 } );
			return 1;
		}
		if ( mobile )
			require( !path.front().link, "Missing loose lock anchor" );
		float reach{};
		const float diameter = sample( profile, path, mobile, reach );
		const auto parent = unsigned( g.paths.size() ) + 1;
		const unsigned count = diameter > 2.f * profile.diameterCm ? 4 : diameter > profile.diameterCm ? 2 : 1;
		const auto& root = path.front().p;
		std::array<V3, 3> corners = wall;
		std::sort( corners.begin(), corners.end(), []( V3 a, V3 b ) {
			return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z;
		} );
		for ( unsigned j = 0; j < count; ++j ) {
			const unsigned key = seed + j * 11537u;
			V3 anchor = root;
			if ( j ) {
				const auto corner = corners[( j + seed ) % 3];
				require( simd_distance( corner, root ) < 3.f * path.front().radius,
						 "Detached filament anchor" );
				anchor += ( corner - root ) * ( .67f + .27f * noise( key + 5 ) );
			}
			if ( mobile && j ) {
				fibre( pending, profile, anchor, count, j, key, true );
				pending.paths.push_back( { uint8_t( bank ), 0, 0, reach, parent } );
			} else {
				fibre( g, profile, anchor, count, j, key, mobile );
				g.paths.push_back( { uint8_t( bank ), 0, 0, reach } );
			}
		}
		return mobile ? 1u : count;
	}
	void attach( Groom& g ) {
		g.knots.insert( g.knots.end(), pending.knots.begin(), pending.knots.end() );
		g.links.insert( g.links.end(), pending.links.begin(), pending.links.end() );
		g.paths.insert( g.paths.end(), pending.paths.begin(), pending.paths.end() );
		g.companions += unsigned( pending.paths.size() );
		pending = {};
	}
};
} // namespace orra
