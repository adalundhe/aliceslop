#pragma once
#include "Game/Characters/Garments/PalmarDrive.hpp"
#include "Game/Combat/Impact.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include "Game/Combat/Authority.hpp"
#include "Game/Combat/SurfaceSweep.hpp"
#include "Game/Combat/FaceChart.hpp"
#include "Game/Characters/Garments/PalmBounds.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Game/Combat/MaterialSeat.hpp"
#include <bit>
#include <cstdint>

namespace orra::applause {
// Contact volumes follow the same palm, phalanges and terminal pads as
// the draw. The small cuff ornaments do not deal damage.
struct Hull {
	struct Ball {
		V3 at;
		float radius;
	};
	std::array<Ball, 39> points;
};
inline Hull hull( int n, float t, bool second, const Aim& aim ) {
	Hull out;
	const auto frame = flight( n, t, second, aim );
	const auto bones = articulate( aim );
	size_t k = 0;
	auto add = [&]( V3 p, float r ) {
		out.points[k++] = { simd_mul( frame, simd_make_float4( p, 1 ) ).xyz, r * scale };
	};
	// The crossing heel presents its ulnar roll first. The other
	// strokes lead from the centre or the closed proximal digits.
	if ( stroke( n, second ) == Stroke::Swipe )
		add( placed( n, V3{ 14, 65, 70 } ), 13 );
	else
		add( placed( n, V3{ 8, 57, 77 } ), 14 );
	add( placed( n, V3{ 9, 39, 92 } ), 14 );
	add( placed( n, V3{ 9, 58, 96 } ), 15 );
	add( placed( n, V3{ 8, 76, 92 } ), 13 );
	for ( int i = 0; i < 5; ++i ) {
		const auto& ray = hand[n][i];
		V3 a = placed( n, ray.a );
		add( a, ray.width );
		const V3 path[] = { ray.b, ray.c, ray.d };
		for ( int j = 0; j < 3; ++j ) {
			const int digit = 5 * n + i;
			const V3 b = moveDigit( placed( n, path[j] ), bones, digit, j + 1, false );
			// The packed proximal pads overhang the straight finger
			// line as the closed hand turns its knuckles forward.
			const float pad =
				!j && i < 4 && stroke( n, second ) == Stroke::Punch ? aim.activation[digit].x * .36f : 0.f;
			add( ( a + b ) * .5f, ray.width * ( .98f - .128f * j + pad ) );
			add( b, ray.width * ( 1.02f - .181f * j ) );
			a = b;
		}
	}
	return out;
}
// Solve |offset + t velocity|² = (radius + t growth)². Folded
// proximal pads can change width between the two hand poses.
using impact::relativeEntry;
// Sweep each ball relative to the vertical body capsule over one fixed
// tick. Breakpoints between the lower cap, torso and upper cap give
// three quadratic intervals. Return the earliest entry, including tangency.
inline float contactTime( V3 a, V3 b, float radius, float growth = 0.f ) {
	const V3 d = b - a;
	constexpr float low = 21, high = 146;
	float first = 2;
	auto test = [&]( float start, float end, float z, bool body ) {
		if ( start >= end )
			return;
		V3 delta = d, base = a;
		base.z -= z;
		if ( body ) {
			base.z = 0;
			delta.z = 0;
		}
		const V3 offset = base + delta * start;
		const float r = radius + 20 + growth * start;
		const float u = start + relativeEntry( offset, delta, r, growth );
		if ( u <= end )
			first = std::min( first, u );
	};
	if ( fabsf( d.z ) < 1.e-5f ) {
		test( 0, 1, std::clamp( a.z, low, high ), false );
	} else {
		float l = std::clamp( ( low - a.z ) / d.z, 0.f, 1.f );
		float h = std::clamp( ( high - a.z ) / d.z, 0.f, 1.f );
		if ( d.z < 0 )
			std::swap( l, h );
		test( 0, l, d.z > 0 ? low : high, false );
		test( l, h, 0, true );
		test( h, 1, d.z > 0 ? high : low, false );
	}
	return first;
}

// Acceleration for one small patch of ulnar heel. Each bin references
// the ORIGINAL indexed triangles, including their material fold and joint
// weights. A Procession copy shares no pointers with a previous instance.
#include "Game/Combat/ContactSkin.inl"
struct PressPatch {
	ContactSkin skin;
	static constexpr int across = 8;
	static constexpr int cells = across * across;
	static constexpr float cell = 8.f;
	// Upload releases the full draw mesh. Compact and own only the
	// indexed vertices used by this query, once per load.
	std::vector<Vertex> sites;
	std::vector<uint16_t> corners;
	// New volar mesh has more than 60k triangles in the queried
	// field. Counts and offsets are wide, local vertex IDs stay compact.
	static constexpr unsigned capacity = 98304;
	std::array<uint32_t, cells + 1> boundary{};

	static V3 offset( V3 p ) { return simd_act( simd_conjugate( orient( suspension( 0 ) ) ), p - palm( 0 ) ); }
	static int column( float y ) { return int( floorf( ( y + 56.f ) / cell ) ); }
	static int row( float z ) { return int( floorf( ( z + 48.f ) / cell ) ); }

	void bind( const Mesh& mesh, uint32_t begin, uint32_t length ) {
		boundary.fill( 0 );
		skin.fit( mesh, begin, length );
		const V3 normal = simd_act( orient( suspension( 0 ) ), X );
		auto classify = [&]( uint32_t k ) {
			const auto& v = mesh.vertices.at( mesh.indices.at( k ) );
			if ( sectionCap( v.uv ) || v.uv.w != 1 || v.p.w != 39 || simd_dot( v.n.xyz, normal ) <= .08f )
				return -1;
			const V3 d = offset( v.p.xyz );
			const int i = column( d.y ), j = row( d.z );
			if ( d.x <= 11.f || i < 0 || i >= across || j < 0 || j >= across )
				return -1;
			return j * across + i;
		};
		uint32_t count = 0;
		for ( uint32_t k = begin; k < begin + length; k += 3 ) {
			const int index = classify( k );
			if ( index < 0 )
				continue;
			if ( ++count > capacity )
				throw std::length_error( "Applause pressure patch capacity" );
			++boundary[index + 1];
		}
		if ( !count )
			throw std::invalid_argument( "Applause wrist has no palmar surface" );
		for ( int i = 1; i <= cells; ++i )
			boundary[i] += boundary[i - 1];
		auto next = boundary;
		sites.clear();
		corners.resize( 3 * count );
		::engine::core::FlatHashMap<uint32_t, uint16_t> indexOf;
		indexOf.reserve( count );
		sites.reserve( count / 2 + 2048 );
		for ( uint32_t k = begin; k < begin + length; k += 3 ) {
			const int index = classify( k );
			if ( index < 0 )
				continue;
			const auto first = next[index]++ * 3;
			for ( int j = 0; j < 3; ++j ) {
				const auto id = mesh.indices.at( k + j );
				auto [where, inserted] = indexOf.try_emplace( id, uint16_t( sites.size() ) );
				if ( inserted ) {
					if ( sites.size() >= UINT16_MAX )
						throw std::length_error( "Palmar vertex index full" );
					sites.push_back( mesh.vertices.at( id ) );
				}
				corners[first + j] = where->second;
			}
		}
	}

	// Downward-facing triangles at a vertical line through Nell's scalp.
	// Use the same deformed points and the same ordering as actorPoint.
	bool height( const M4& frame, const Fingers& bones, BodyLoad load, V3 crown, float& result ) const {
		if ( !boundary.back() || size_t( boundary.back() ) * 3 != corners.size() || sites.empty() )
			throw std::logic_error( "Applause pressure patch is not bound" );
		const auto local = simd_mul( simd_inverse( frame ), simd_make_float4( crown, 1.f ) ).xyz;
		const auto d = offset( local );
		const int col = column( d.y ), line = row( d.z );
		const auto projected = [&]( uint32_t k ) {
			const auto& v = sites.at( corners[k] );
			auto p = foldPoint( v.p.xyz, v.n.xyz, v.uv, v.c.w, 0, bones, false );
			p += palmLoad( p, p, 0, load, bones, false );
			p = fingerPoint( p, v.uv, bones, false );
			return simd_mul( frame, simd_make_float4( p, 1.f ) ).xyz;
		};
		const auto wedge = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
		result = 1.e6f;
		for ( int j = std::max( 0, line - 1 ); j <= std::min( across - 1, line + 1 ); ++j ) {
			for ( int i = std::max( 0, col - 1 ); i <= std::min( across - 1, col + 1 ); ++i ) {
				const int id = j * across + i;
				for ( uint32_t h = boundary[id]; h < boundary[id + 1]; ++h ) {
					const auto k = h * 3;
					if ( ( bones.disabled || bones.detached ) &&
						 ( !canStrike( 0, sites[corners[k]].uv, bones ) ||
						   !canStrike( 0, sites[corners[k + 1]].uv, bones ) ||
						   !canStrike( 0, sites[corners[k + 2]].uv, bones ) ) )
						continue;
					const V3 a = projected( k );
					const V2 p = crown.xy - a.xy;
					if ( simd_length_squared( p ) > 25.f )
						continue;
					const V3 b = projected( k + 1 ) - a;
					const V3 c = projected( k + 2 ) - a;
					const float area = wedge( b.xy, c.xy );
					if ( area >= -1.e-6f )
						continue;
					const float u = wedge( p, c.xy ) / area;
					const float v = wedge( b.xy, p ) / area;
					if ( u >= -.0001f && v >= -.0001f && u + v <= 1.0001f )
						result = std::min( result, a.z + u * b.z + v * c.z );
				}
			}
		}
		return result < 1.e6f;
	}
};

// A glove and a pad are both moving. Work in pad-minus-glove
// coordinates over the fixed step so even a complete crossing registers.
inline float gloveTime( V3 a, V3 b, float radius, float growth = 0.f ) {
	return relativeEntry( a, b - a, radius, growth );
}

// The stroke owns aim, first contact and recovery. Controls, visibility,
// drawing, replay and audio can observe this state but never advance it.
struct Touch {
	Witness index{};
	combat::MaterialCrossing material{};
	combat::SurfacePair pair{};
	Vertex source{};
	float time = 2;
	V3 earlier{}, before{}, now{};
	simd_float3x3 toBind{};
	bool continuous = false;
	uint8_t sourceSite = UINT8_MAX;
};
enum class ContactResult : uint8_t { Rejected, Hit, Returned };
struct PalmReceipt {
	ContactResult result = ContactResult::Rejected;
	PalmImpact impact{};
};
// An unloaded pursuit can sample motion, but cannot acknowledge a
// dressed contact without a recipient and an exchange.
struct Unbound {
	PalmReceipt operator()( int, const Touch&, bool ) const { return {}; }
};
struct Pursuit {
	std::array<Touch, 2> touches{};
	struct Trace {
		float phase = 0;
		Aim posture{};
		BodyLoad load{};
		V3 root{};
		float heading = 0;
		combat::ReceivingPose pose{};
	} previousSurface;
	combat::SurfaceSweep sweep;
#include "Game/Combat/ContactFaces.inl"

	uint32_t instance = 0;
	Aim aim;
	PalmarDrive drive;
	float yaw = 0, last = 0, recoilTime = 0, shock = 0;
	V3 before{};
	GloveSites preceding;
	V2 recoil{};
	bool second = false, ground = false;
	int misses = 0;
	// Low four bits count events. High bits distinguish a glancing blow,
	// a closed fist, paving and a turned call (64).
	uint8_t sound = 0;
	void prepare( const PressPatch& patch, const combat::ReceivingSkin& surface ) {
		if ( !patch.skin.surface )
			throw std::logic_error( "Missing loaded moving surface" );
		combat::SurfaceSweep::Room required{};
		for ( const auto& field : *patch.skin.surface )
			required.include( field );
		if ( !sweep.ready( required, surface ) )
			sweep.bind( required, surface );
	}
	void reset() {
		if ( !instance && !misses )
			return;
		auto storage = std::move( sweep );
		*this = {};
		sweep = std::move( storage );
	}
	void begin( uint32_t key, V3 player, float facing ) {
		instance = key;
		recoilTime = shock = 0;
		recoil = {};
		sound = 0;
		drive = {};
		yaw = facing;
		before = player;
		last = 0;
		aim = {};
		seated = {};
		ground = false;
	}
	void release( float dt ) {
		recoilTime = std::max( 0.f, recoilTime - dt );
		shock = std::max( 0.f, shock - 5.5f * dt );
	}
	V2 stepAside() const { return recoil * ramp( recoilTime, 0, .165f ); }
	void hit( Stroke kind, float s ) {
		const bool heavy = kind == Stroke::Press || kind == Stroke::Punch;
		const V3 impulse = kind == Stroke::Swipe  ? V3{ .23f, -s, 0 }
						   : kind == Stroke::Slap ? V3{ .78f, -s * .68f, 0 }
												  : V3{ 1.f, -.26f * s, 0 };
		recoil = simd_normalize( local( impulse, -yaw ).xy );
		recoilTime = heavy ? .246f : .191f;
		shock = heavy ? 1.f : .69f;
		sound = uint8_t( ( ( sound + 1 ) & 15 ) | ( heavy ? 32 : 16 ) );
	}
	float advance( uint32_t key, float t, bool next, V3 player, float dt, uint32_t parryTarget = 0,
				   V3 crownOffset = {}, const PressPatch* patch = nullptr, const GloveSites& gloves = {},
				   const impact::Injuries* injury = nullptr ) {
		return advanceBound( key, t, next, player, dt, parryTarget, crownOffset, patch, gloves, injury,
							 Unbound{} );
	}
	template <class Resolve>
	float advanceBound( uint32_t key, float t, bool next, V3 player, float dt, uint32_t parryTarget,
						V3 crownOffset, const PressPatch* patch, const GloveSites& gloves,
						const impact::Injuries* injury, Resolve resolve ) {
		if ( patch && gloves.posed && !gloves.surface )
			throw std::logic_error( "Posed contact missing receiving surfaces" );
		touches = {};
		constraints = {};
		const float desired = atan2f( player.y, player.x );
		if ( key != instance )
			begin( key, player, desired );
		if ( next != second || t < last ) {
			const auto support = drive.support;
			drive = {};
			drive.support = support;
			last = 0;
			aim = {};
			seated = {};
			ground = false;
		}
		second = next;
		if ( t < commit( true ) || t > .825f ) {
			const float dif = std::remainder( desired - yaw, 6.283185307f );
			yaw += std::clamp( dif, -2.66f * dt, 2.66f * dt );
		}
		const auto p = local( player, yaw ), old = local( before, yaw );
		if ( gloves.surface && patch )
			prepare( *patch, *gloves.surface );
		const auto prior = aim;
		const auto oldLoad = drive.deformation();
		drive.advance( aim, dt, t, second, p, false, yaw, injury );
		const bool dressed = gloves.live();
		auto handsNow = gloves.centres();
		auto handsLast = ( last > 0 && preceding.live() ? preceding : gloves ).centres();
		if ( dressed ) {
			for ( size_t g = 0; g < handsNow.size(); ++g ) {
				handsNow[g] = p + local( handsNow[g], yaw );
				handsLast[g] = old + local( handsLast[g], yaw );
			}
		}
		float dread = 0;
		// First gather both channels from the same unrestrained pose.
		float entry[2]{ 2.f, 2.f };
		V3 margin[2]{}, pivot[2]{}, approach[2]{}, spin[2]{};
		int landing = -1;
		for ( int n = 0; n < 2; ++n ) {
			const bool lead = leading( n, second );
			const auto kind = stroke( n, second );
			if ( last < commit( lead ) )
				aim.mark[n] = p.xy;
			if ( !canStrike( n, aim ) || t <= commit( lead ) || t <= last || last > accent( lead ) + .014f ||
				 aim.caught[n] > 0 )
				continue;
			const auto a = hull( n, last, second, prior ), b = hull( n, t, second, aim );
			float contact = 2;
			// The unloaded mathematical fixture has no rig. Live receivers
			// use only the posed surfaces, including the actual head height.
			if ( !gloves.complete() )
				for ( size_t k = 0; k < a.points.size(); ++k ) {
					if ( k >= 4 && !canStrikeDigit( n, int( ( k - 4 ) / 7 ), aim ) )
						continue;
					const auto &v = a.points[k], &w = b.points[k];
					const float growth = w.radius - v.radius;
					contact = std::min( contact, contactTime( v.at - old, w.at - p, v.radius, growth ) );
					// A glove carried in front of Nell can meet a passing pad
					// before the shoulder. Sweep its own motion over this tick.
					if ( kind == Stroke::Press || !dressed )
						continue;
					constexpr float reach[] = { 4.1f, 5.3f, 5.3f, 4.1f, 5.15f, 4.85f };
					for ( size_t g = 0; g < handsNow.size(); ++g ) {
						const float at =
							gloveTime( v.at - handsLast[g], w.at - handsNow[g], v.radius + reach[g], growth );
						contact = std::min( contact, at );
					}
				}
			if ( gloves.complete() ) {
				if ( !patch )
					throw std::logic_error( "Missing moving hand field" );
				// An endpoint alone cannot reject a sweep across the receiver.
				{
					const CatchZone previous( ( last > 0 && preceding.complete() ) ? preceding : gloves, old,
											  yaw ),
						current( gloves, p, yaw );
					ContactSkin::Palm low{ flight( n, last, second, prior ), articulate( prior ), oldLoad };
					ContactSkin::Palm high{ flight( n, t, second, aim ), articulate( aim ),
											drive.deformation() };
					auto& tap = touches[n];
					const float since = std::max( 0.f, ( commit( lead ) - last ) / ( t - last ) );
					const float until = std::min( 1.f, ( accent( lead ) + .014f - last ) / ( t - last ) );
					contact = patch->skin.sweep( n, low, high, previous, current, &tap.index,
												 gloves.surface.get(), since, until );
					if ( gloves.surface && contact > since ) {
						const auto& priorBody = last > 0 && preceding.complete() ? preceding : gloves;
						if ( gloves.surface != priorBody.surface )
							throw std::logic_error( "Contact topology changed within interval" );
						contact = firstSurface( n, low, high, old, p, priorBody, gloves, previous, current,
												( *patch->skin.surface )[n], ( *patch->skin.envelopes )[n],
												since, until, contact, tap );
					}
					if ( contact <= 1.f ) {
						// Use the same two deformed endpoint frames as the
						// crossing. Restrained poses are constructed afterward.
						const auto anchor = simd_make_float4( palm( n ), 1.f );
						const auto a0 = simd_mul( low.frame, anchor ).xyz;
						const auto a1 = simd_mul( high.frame, anchor ).xyz;
						pivot[n] = local( lerp( a0, a1, contact ), -yaw );
						if ( dt > 0.f ) {
							approach[n] = local( ( a1 - a0 ) / dt, -yaw );
							const auto qa = simd_quaternion( low.frame ), qb = simd_quaternion( high.frame );
							auto turn = simd_mul( qb, simd_conjugate( qa ) ).vector;
							if ( turn.w < 0.f )
								turn = -turn;
							const float sine = simd_length( turn.xyz );
							if ( sine > 0.f )
								spin[n] =
									local( turn.xyz * ( 2.f * atan2f( sine, turn.w ) / ( dt * sine ) ), -yaw );
						}
					}
					if ( contact <= 1.f && !tap.material.valid() ) {
						tap.time = contact;
						tap.source = patch->skin.samples[n][tap.index.point];
						tap.before = local( low.at( tap.source, n ), -yaw );
						tap.now = local( high.at( tap.source, n ), -yaw );
						tap.toBind = impact::inverseChart( tap.source.p.xyz, [&]( V3 p ) {
							auto v = tap.source;
							v.p.xyz = p;
							return local( high.at( v, n ), -yaw );
						} );
						// Each committed hand is already in a locked
						// yaw frame. Evaluate the identical moving site
						// on the last unrestrained sample, once per hit.
						if ( previousSurface.phase > 0 && previousSurface.phase < last ) {
							auto& s = previousSurface;
							ContactSkin::Palm early{ flight( n, s.phase, second, s.posture ),
													 articulate( s.posture ), s.load };
							tap.earlier = local( early.at( tap.source, n ), -yaw );
							tap.continuous = true;
						}
					}
				}
			}
			if ( contact <= 1 ) {
				entry[n] = contact;
				margin[n] = a.points[0].at - b.points[0].at + ( p - old );
			} else if ( kind == Stroke::Press && !ground && t >= .625f )
				landing = n;
		}
		// Only an accepted moving pair may turn the hand or cause a hit.
		// Earliest entry owns the offer. Equal times retain hand order.
		// Preserve the free endpoint for any competing directed query.
		// A seated hand is already constrained by the winning contact.
		if constexpr ( requires { resolve.gather( *this ); } )
			resolve.gather( *this );
		const int first = entry[1] < entry[0];
		for ( int n : { first, 1 - first } ) {
			if ( entry[n] > 1 )
				continue;
			const auto kind = stroke( n, second );
			bool returned = false;
			if ( gloves.complete() ) {
				if ( !( dt > 0 ) )
					continue;
				const bool offered = gloves.body.intercepts( parryTarget, key, touches[n].index.station );
				const auto receipt = resolve( n, touches[n], offered );
				if ( receipt.result == ContactResult::Rejected )
					continue;
				returned = receipt.result == ContactResult::Returned;
				if ( returned && !offered )
					throw std::logic_error( "Turn without a receiving surface" );
				auto load = receipt.impact;
				load.pivotCm = pivot[n];
				load.approachCmps = approach[n];
				load.approachRadps = spin[n];
				drive.support[n].receive( load, 2.f * ContactSkin::cushion );
				if ( touches[n].pair.arrived() && ( kind != Stroke::Press || returned ) ) {
					const auto& pair = touches[n].pair;
					seated[n] = { pair, false };
					aim.backing[n] = simd_make_float4( -pair.hit.normal, 0.f );
				} else if ( ( kind != Stroke::Press || returned ) && simd_length_squared( margin[n] ) > .0001f )
					aim.backing[n] = simd_make_float4( simd_normalize( margin[n] ), 0.f );
			}
			aim.caught[n] = std::max( commit( leading( n, second ) ), last + ( t - last ) * entry[n] );
			if ( returned ) {
				aim.turned[n] = true;
				drive.load( n, .62f );
				recoil = {};
				recoilTime = shock = 0.f;
				sound = uint8_t( ( ( sound + 1 ) & 15 ) | 64 );
				parryTarget = 0;
				continue;
			}
			drive.load( n, kind == Stroke::Press ? 1.f : .79f );
			hit( kind, side( n ) );
			dread += kind == Stroke::Press ? .236f : kind == Stroke::Punch ? .194f : .146f;
		}
		if ( landing >= 0 ) {
			ground = true;
			drive.load( landing, .92f );
			sound = uint8_t( ( ( sound + 1 ) & 15 ) | 48 );
			shock = .38f;
		}
		for ( int n = 0; n < 2; ++n ) {
			auto& margin = aim.backing[n];
			if ( simd_length_squared( margin.xyz ) < .5f )
				continue;
			if ( !canStrike( n, aim ) || !gloves.complete() || !patch ||
				 pressSeconds( t, aim.caught[n] ) > .132f ) {
				margin.w = std::max( 0.f, margin.w - 1.28f * 120 * dt );
				continue;
			}
			const float depth = margin.w;
			margin.w = 0;
			ContactSkin::Palm arm{ flight( n, t, second, aim ), articulate( aim ), drive.deformation() };
			if ( seated[n].witness.arrived() ) {
				if ( !gloves.surface || !patch->skin.surface || !patch->skin.envelopes )
					throw std::logic_error( "Missing bound contact material" );
				margin.w = materialDepth( n, arm, ( *patch->skin.surface )[n], ( *patch->skin.envelopes )[n],
										  gloves, old, p, depth, dt );
			} else
				margin.w = patch->skin.support( n, arm, CatchZone( gloves, p, yaw ), margin.xyz, depth, dt );
		}
		// A defensive turn or a miss cannot acquire a support. Sample the
		// actual folded patch at the observed crown. No correction to XY,
		// yaw, catch time, hit result or charge is allowed after commit.
		if ( canStrike( 0, aim ) && second && aim.caught[0] > 0.f && !aim.turned[0] &&
			 pressSeconds( t, aim.caught[0] ) <= holdSeconds && crownOffset.z > 0.f ) {
			if ( !patch )
				throw std::logic_error( "Missing Applause palm surface for a live crown" );
			const auto crown = local( player + crownOffset, yaw );
			const float priorLift = aim.pressLift;
			aim.pressLift = 0.f;
			const auto frame = flight( 0, t, true, aim );
			float z = 0.f;
			float requested = 0.f;
			if ( patch->height( frame, articulate( aim ), drive.deformation(), crown, z ) ) {
				// The dense NG03 crown projects 1.2–1.6 cm above the skin.
				// Only seat the hand where the broad heel actually overlaps.
				requested = std::clamp( crown.z + 1.55f - z, -12.f, 14.f );
			}
			const float allowance = 478.f * dt;
			aim.pressLift = priorLift + std::clamp( requested - priorLift, -allowance, allowance );
		}
		if constexpr ( requires { resolve.complete( *this ); } )
			resolve.complete( *this );
		previousSurface = { last, prior, oldLoad, old, preceding.facing, preceding.pose };
		preceding = gloves;
		last = t;
		before = player;
		return dread;
	}
	uint64_t digest() const {
		if ( !instance )
			return 0;
		uint64_t value = instance;
		auto add = [&]( uint32_t x ) { value = ( value ^ x ) * 1099511628211ull; };
		for ( float x : { yaw, last, before.x, before.y, before.z, aim.mark[0].x, aim.mark[0].y, aim.mark[1].x,
						  aim.mark[1].y, aim.caught.x, aim.caught.y, recoilTime, recoil.x, recoil.y, shock } )
			add( std::bit_cast<uint32_t>( x ) );
		for ( auto v :
			  { preceding.left, preceding.right, preceding.leftTip, preceding.rightTip, preceding.near.origin,
				preceding.near.axis, preceding.far.origin, preceding.far.axis } )
			for ( float x : { v.x, v.y, v.z } )
				add( std::bit_cast<uint32_t>( x ) );
		preceding.body.visit( add );
		for ( const auto& support : seated )
			support.visit( add );
		for ( auto v : aim.backing )
			for ( float f : { v.x, v.y, v.z, v.w } )
				add( std::bit_cast<uint32_t>( f ) );
		add( std::bit_cast<uint32_t>( aim.pressLift ) );
		for ( const auto& flex : aim.flex )
			for ( auto v : { flex.shiftCm, flex.turnRad } )
				if ( simd_any( v != V3{} ) )
					for ( float x : { v.x, v.y, v.z } )
						add( std::bit_cast<uint32_t>( x ) );
		add( aim.turned[0] );
		add( aim.turned[1] );
		if ( aim.disabled || aim.detached ) {
			add( aim.disabled );
			add( aim.detached );
		}
		for ( auto w : aim.motion.wrist )
			add( uint8_t( w ) );
		for ( auto w : aim.motion.seam )
			add( uint8_t( w ) );
		for ( auto w : aim.sheet )
			add( w );
		for ( auto v : aim.activation )
			for ( float x : { v.x, v.y, v.z, v.w } )
				add( std::bit_cast<uint32_t>( x ) );
		add( sound );
		add( second );
		add( ground );
		add( misses );
		return value ^ drive.digest();
	}
};
} // namespace orra::applause
