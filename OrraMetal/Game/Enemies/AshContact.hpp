#pragma once
#include "Game/Enemies/AshDrive.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/SourceReceipt.hpp"

namespace orra::carrion {
// Ashmouth has 180 independently moving bodies. Keep two actual poses
// plus the current sample instead of growing every Exchange by 900
// three-point histories. The integer probe is always animal*5+region.
class Contacts {
public:
	// Bind once to indexed anatomy, including both physical membranes.
	// Foreign slots, disconnected generated rows and missing surfaces
	// must never select a replacement from the next fly.
	void bind( const Mesh& mesh, size_t start, size_t count ) {
		reset();
		pins.clear();
		if ( !count || count % 3 || start >= mesh.indices.size() || count > mesh.indices.size() - start )
			throw std::invalid_argument( "Invalid Ashmouth receiver range" );
		std::vector<Pin> next( companies * seats * AshRegions );
		for ( size_t k = start; k < start + count; ++k ) {
			const auto& v = mesh.vertices.at( mesh.indices[k] );
			const auto uv = v.uv;
			if ( !( uv.z >= 0 && uv.z < companies * seats && uv.z == floorf( uv.z ) && uv.w >= 0 && uv.w <= 4 &&
					uv.w == floorf( uv.w ) ) )
				throw std::runtime_error( "Invalid flight chart" );
			if ( ( uv.w == 0 || uv.w == 4 ) ? v.p.w != 50 || v.c.w != 0
				 : uv.w == 1				? v.p.w != 54
				 : uv.w == 2				? v.p.w != 52
											: true )
				continue;
			const int region = ashRegion( int( uv.w ), v.c.w );
			const auto d = simd_length_squared( v.p.xyz - landmark( region ) );
			auto& best = next[int( uv.z ) * AshRegions + region];
			if ( d < best.error )
				best = { v.p.xyz, v.n.xyz, d };
		}
		for ( const auto& pin : next )
			if ( !( pin.error < 1.22f && std::abs( simd_length_squared( pin.normal ) - 1.f ) < .001f ) )
				throw std::runtime_error( "Missing indexed Ashmouth strike surface" );
		pins = std::move( next );
	}

	void reset() { depth = 0; }

	bool deliver( impact::Exchange& exchange, const Receiver& recipient, AshDrive& swarm, const Actor& actor,
				  V3 player, float dt, bool retreat ) {
		if ( !std::isfinite( dt ) || dt < 0.f )
			throw std::invalid_argument( "Invalid Ashmouth interval" );
		if ( !dt )
			return false;
		const bool presenting = swarm.available() && actor.phase >= .28f && actor.phase <= .751f;
		if ( !exchange.ready() || retreat || ( !presenting && !exchange.sampling() ) || dt > 1.f / 120.f ) {
			reset();
			return false;
		}
		if ( !actor.instance || actor.action != 4 || pins.empty() )
			throw std::logic_error( "Missing Ashmouth contact binding" );
		const auto& damage = exchange.injuries( actor.instance );
		const Sample current( actor, recipient, player, dt, damage.disabled() );
		if ( depth && !current.follows( last ) )
			reset();
		impact::Crossing first;
		const bool armed = depth && presenting && actor.phase >= .31f;
		auto gather = [&]( const impact::Trace& trace, float radius, unsigned i ) {
			if ( armed )
				exchange.gather( first, trace, radius, i );
		};
		if ( exchange.sampling() ) {
			exchange.direct(
				recipient, actor.instance,
				[&]( auto& scan ) {
					if ( depth && ( armed || scan.armed() ) ) {
						sweep( current, [&]( const impact::Trace& t, float r, unsigned i ) {
							gather( t, r, i );
							scan.trace( i, t, r );
						} );
					}
				},
				[&]( unsigned i ) { return surface( i, current ); } );
		} else if ( armed )
			sweep( current, gather );
		if ( depth )
			older = last;
		last = current;
		depth = std::min( depth + 1, 2 );
		if ( !first.arrived() )
			return false;

		const auto animal = first.probe / AshRegions;
		const auto region = first.probe % AshRegions;
		const auto at = surface( first.probe, current );
		const auto feature = shape( animal, region, actor.load.loss.w );
		const auto result = impact::commitSource( exchange, recipient, actor.instance, feature, first, at.site,
												  at.material, at.worldToBind );
		if ( !result )
			return false;
		swarm.receive( ashScale( int( animal / seats ), int( animal % seats ) ), result.reaction().normalNs,
					   result.turned() );
		reset();
		return result.delivery != nullptr;
	}
	uint64_t digest() const {
		if ( !depth )
			return 0;
		return last.key ^ uint64_t( depth ) ^ ( depth == 2 ? std::rotl( older.key, 37 ) : 0 );
	}

private:
	struct Pin {
		V3 position{}, normal{};
		float error = INFINITY;
	};
	std::vector<Pin> pins;
	static V3 landmark( int region ) {
		switch ( region ) {
			case AshThorax:
				return { -.17f, 0, 1.90f };
			case AshFace:
				return { 4.41f, 0, .34f };
			case AshLeft:
				return { -.66f, -6.18f, 1.38f };
			case AshRight:
				return { -.66f, 6.18f, 1.38f };
			case AshAbdomen:
				return { -4.1f, 0, 1.51f };
			default:
				throw std::invalid_argument( "Invalid Ashmouth landmark" );
		}
	}
	// The body spheres touch the authored plates. The thin wing probes
	// ride the membrane itself and can vanish with its frayed contour.
	static V3 centre( const Pin& pin, unsigned region ) {
		switch ( region ) {
			case AshThorax:
				return { -.17f, 0, .20f };
			case AshFace:
				return { 3.01f, 0, .218f };
			case AshAbdomen:
				return { -4.1f, 0, .054f };
			default:
				return pin.position;
		}
	}
	struct Bounds {
		V3 lo{}, hi{};
		void include( V3 p, float r ) {
			lo = simd_min( lo, p - r );
			hi = simd_max( hi, p + r );
		}
		bool misses( V3 a, V3 b, float radius ) const {
			return simd_any( simd_min( a, b ) > hi + radius ) || simd_any( simd_max( a, b ) < lo - radius );
		}
	};
	struct Sample {
		Fingers pose{};
		Bounds targets{};
		V3 source{}, root{};
		float phase = 0, beat = 0, yaw = 0, seconds = 0;
		uint32_t instance = 0, disabled = 0;
		uint64_t identity = 0, key = 0;

		Sample() = default;
		Sample( const Actor& actor, const Receiver& receiver, V3 player, float dt, unsigned mask )
			: pose( ashJoints( actor.load, actor.phase ) ), source( actor.pos ), root( player ),
			  phase( actor.phase ), beat( actor.load.strain.w ), yaw( actor.yaw ), seconds( dt ),
			  instance( actor.instance ), disabled( mask ) {
			if ( !std::isfinite( simd_length_squared( source ) + simd_length_squared( root ) + yaw ) )
				throw std::invalid_argument( "Invalid Ashmouth transform" );
			const auto& body = receiver.gloves.body;
			auto add = []( uint64_t& h, uint32_t x ) { h = ( h ^ x ) * 1099511628211ull; };
			for ( auto i : body.start )
				add( identity, i );
			targets = { root + body.sites[0].xyz, root + body.sites[0].xyz };
			for ( unsigned i = 0; i < body.start[applause::Receipt::Count]; ++i ) {
				add( identity, body.parts[i] );
				targets.include( root + body.sites[i].xyz, body.sites[i].w );
			}
			for ( const auto& m : { receiver.gloves.near, receiver.gloves.far } ) {
				add( identity, m.present() );
				if ( m.present() )
					targets.include( root + m.origin, 17.f );
			}
			key = identity;
			add( key, instance );
			add( key, disabled );
			for ( auto u : { actor.load.pressure, actor.load.strain, actor.load.impairment, actor.load.loss,
							 simd_make_float4( source, yaw ), simd_make_float4( root, seconds ),
							 simd_make_float4( targets.lo, phase ), simd_make_float4( targets.hi, beat ) } )
				for ( auto x : { u.x, u.y, u.z, u.w } )
					add( key, std::bit_cast<uint32_t>( x ) );
		}
		bool follows( const Sample& previous ) const {
			const float elapsed = std::remainder( beat - previous.beat, 8.f );
			return previous.instance == instance && previous.identity == identity &&
				   previous.seconds == seconds && std::abs( elapsed - seconds ) < .00001f &&
				   phase > previous.phase && phase - previous.phase < .015f &&
				   std::abs( std::remainder( yaw - previous.yaw, turn ) ) < .12f &&
				   simd_distance( source, previous.source ) <= 120.f &&
				   simd_distance( root, previous.root ) <= 120.f;
		}
		V3 world( V3 p ) const { return source + ashYaw( p, yaw ); }
		V3 point( V3 p, V4 uv, float marker ) const {
			V3 normal{};
			return world( ashPoint( p, uv, marker, pose, false, normal ) );
		}
	};
	Sample older, last;
	int depth = 0;

	impact::Exchange::Surface surface( unsigned i, const Sample& current ) const {
		const auto animal = i / AshRegions, region = i % AshRegions;
		const auto& pin = pins[i];
		const auto site = uint8_t( ashGroup( int( animal / seats ) ) * AshRegions + region );
		const impact::Location location{ chart( animal, pin.position ), pin.normal, site };
		const bool foil = region == AshLeft || region == AshRight;
		const V4 uv{ 0, 0, float( animal ), foil ? 2.f : float( region ) };
		const auto toBind = impact::inverseChart( pin.position, [&]( V3 p ) {
			V3 n{};
			const float marker = foil ? ( region == AshLeft ? -1.f : 1.f ) : 0.f;
			return ashYaw( ashPoint( p, uv, marker, current.pose, false, n ), current.yaw );
		} );
		return { location, anatomy( region, massKg( animal ) ), toBind };
	}
	void sweep( const Sample& now, const auto& emit ) const {
		const Bounds bounds{ simd_min( last.targets.lo, now.targets.lo ),
							 simd_max( last.targets.hi, now.targets.hi ) };
		const unsigned blocked = now.disabled | last.disabled;
		for ( int j = 0; j < companies; ++j ) {
			const auto a = last.pose.link[j].shift.xyz, b = now.pose.link[j].shift.xyz;
			// 5th slot maximum trail, lateral offset, tucked floor
			// clearance and full local wing envelope all fit in 150 cm.
			if ( bounds.misses( last.world( a ), now.world( b ), 150.f ) )
				continue;
			for ( int slot = 0; slot < seats; ++slot ) {
				const float scale = ashScale( j, slot );
				if ( bounds.misses( last.world( a + ashSlide( j, slot, last.pose ) ),
									now.world( b + ashSlide( j, slot, now.pose ) ), 14.f * scale ) )
					continue;
				const int id = j * seats + slot;
				for ( unsigned r = 0; r < AshRegions; ++r ) {
					if ( !available( blocked, j, r ) )
						continue;
					const auto index = id * AshRegions + r;
					const auto& pin = pins[index];
					const bool foil = r == AshLeft || r == AshRight;
					const float marker = foil ? ( r == AshLeft ? -1.f : 1.f ) : 0.f;
					const V4 uv{ 0, 0, float( id ), foil ? 2.f : float( r ) };
					if ( foil && ( ashRetained( pin.position, uv, marker, last.pose ) < 0.f ||
								   ashRetained( pin.position, uv, marker, now.pose ) < 0.f ) )
						continue;
					const V3 bind = centre( pin, r );
					const float radius = ( foil ? .154f : simd_distance( bind, pin.position ) ) * scale;
					const V3 p = last.point( bind, uv, marker ), q = now.point( bind, uv, marker );
					if ( bounds.misses( p, q, radius ) )
						continue;
					const bool continuous = depth == 2 && available( older.disabled, j, r );
					const V3 old = continuous ? older.point( bind, uv, marker ) : V3{};
					emit( impact::Trace{ p, q, old, continuous }, radius, index );
				}
			}
		}
	}
};
} // namespace orra::carrion
