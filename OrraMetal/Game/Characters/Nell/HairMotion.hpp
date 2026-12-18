#pragma once

#ifndef __METAL_VERSION__
#include "Game/Characters/Garments/FibrePose.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Characters/Nell/NellGroom.hpp"
#include "Resources/Generated/FibreProperty.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace orra {
using LockVec = V3;
inline float hairClamp( float x ) {
	return std::clamp( x, 0.f, 1.f );
}
inline float hairDot( V3 a, V3 b ) {
	return simd_dot( a, b );
}
#else
using LockVec = float3;
inline float hairClamp( float x ) {
	return saturate( x );
}
inline float hairDot( float3 a, float3 b ) {
	return dot( a, b );
}
#endif

#ifndef __METAL_VERSION__
inline bool pinnedHairRoot( float u ) {
	return u <= .08f;
}

inline bool fixedHairPoint( LockVec bind, float u ) {
	return bind.z >= 149.f || pinnedHairRoot( u ) || bind.x >= 0.f;
}

// The skull can remain upright while the ribs tip forward. Transfer that
// pitch around the tie before solving inertia, with a smooth onset. Yaw and
// lateral sway stay independent. Both the stations and the knots use this.
struct LockPitch {
	float sine, cosineChange;
	LockVec change( LockVec p ) const {
		return LockVec{ cosineChange * p.x + sine * p.z, 0, cosineChange * p.z - sine * p.x };
	}
};
inline LockPitch lockPitch( float incline ) {
	const float t = hairClamp( incline * 8.f );
	const float s = incline * t * ( 2.f - t );
	const float c = std::sqrt( std::max( 0.f, 1.f - s * s ) );
	return { s, c - 1.f };
}

// Two guide chains fitted to the settled ND01 back locks. Integrate
// world-space displacements in cm, keeping the city origin separate so a
// distant street retains small head turns.
template <class Profile> class LockMotion {
public:
	// Once per 120 Hz simulation step, after the final head and chest pose.
	// Reset on relocation, never on a camera cut or recording boundary.
	void step( const M4& head, const M4& chest, V3 root, float yaw, bool reset, V4 ( &out )[6], V3 windMps = {},
			   float wet = 0.f, float airKgM3 = physics::referenceAirKgM3 ) {
		if ( !std::isfinite( yaw ) || !std::isfinite( simd_length_squared( root ) ) ||
			 !hairEnvironment( windMps, wet, airKgM3 ) )
			throw std::invalid_argument( "Invalid Nell groom root" );
		const FibrePose pose{ head, chest, root, windMps, yaw, wet, airKgM3 };
		const float density = airKgM3 / physics::referenceAirKgM3;
		bool idle = ready && !reset && input.same( pose );
		if ( idle && sleeping() ) {
			std::copy_n( held, 6, out );
			return;
		}
		const float c = std::cos( yaw ), s = std::sin( yaw );
		const M4 heading =
			simd_matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, V4{ 0, 0, 0, 1 } );
		const M4 skull = simd_mul( heading, head );
		const M4 torso = simd_mul( heading, chest );
		const auto toHead = simd_transpose( skull );
		const auto toChest = simd_transpose( torso );
		// The transpose is used only on directions. A dropped binding must
		// fail explicitly before advancing any of the six stations.
		if ( !hairAttachment( skull ) || !hairAttachment( torso ) )
			throw std::invalid_argument( "Invalid Nell groom attachment" );

		// Store the X axis and one point of the rib frame in skull space.
		// The dot products below stay independent of the street origin.
		const auto axis = simd_mul( toHead, torso.columns[0] ).xyz;
		const auto centre = simd_mul( toHead, simd_mul( torso, V4{ 0, 1, 129, 1 } ) - skull.columns[3] ).xyz;
		const auto pitch = lockPitch( -axis.z );
		const auto delta = root - input.origin;
		// The six controls transfer the change in vertical support through
		// the bulk of the lock. The actual ND01 strands already resolve
		// transverse gravity in their moving skull frame. Tilting the
		// coarse field sideways too would apply that load a second time.
		const float mass = 1.f + response.base->data.wetMassGain * wet;
		const V3 gravity{ 0, 0, physics::gravityCmS2 * ( skull.columns[2].z / mass - 1.f ) };
		auto& nodes = response.state;
		Station next[6]{};
		for ( int i = 0; i < 6; ++i ) {
			auto& n = next[i];
			V4 rest = Profile::bind[i + 2];
			rest.xyz += pitch.change( rest.xyz - V3{ -11, 0, 149 } );
			n.target = simd_mul( skull, rest ).xyz;
			if ( !ready || reset ) {
				out[i] = {};
				continue;
			}
			const int row = i / 2;
			const auto& old = nodes[i];
			const V3 anchor = row ? next[i - 2].target : simd_mul( skull, Profile::bind[i] ).xyz;
			const V3 parent = row ? next[i - 2].offset : V3{};
			const V3 edge = n.target - anchor;
			const V3 prior = row ? nodes[i - 2].offset : V3{};
			const V3 direction = fibreAxis( edge + old.offset - prior, simd_normalize( edge ) );
			const V3 speed = limit( ( delta + ( n.target - old.target ) ) / dt, 1200.f );
			n.drive = old.drive + .4f * ( speed - old.drive );
			const V3 air = old.velocity + n.drive - 100.f * windMps;
			const V3 crossFlow = air - direction * simd_dot( air, direction );
			// Local response choices, not measured shaft parameters. The
			// shorter drop near the tie has the strongest restoring torque.
			const float freedom = ( row + 1 ) / 3.f;
			const float stiffness =
				physics::gravityCmS2 / ( 14.f * ( row + 1 ) ) + 52.f + 240.f * ( 1.f - freedom );
			const auto force =
				freedom * gravity + ( -stiffness * old.offset + 32.f * ( nodes[i ^ 1].offset - old.offset ) -
									  .0012f * density * simd_length( crossFlow ) * crossFlow ) /
										mass;
			V3 v = old.velocity + dt * force - .54f * freedom * ( n.drive - old.drive );
			v /= 1.f + dt * ( 32.f - 19.f * freedom );
			V3 offset = old.offset + dt * limit( v, 175.f * freedom );
			// Slide over the shoulder, bodice and back in the posed rib
			// frame. Resolve along the local normal, including on a turn.
			const V3 relative = n.target + offset - torso.columns[3].xyz;
			const V3 q = simd_mul( toChest, simd_make_float4( relative, 0 ) ).xyz;
			V3 correction{};
			for ( const auto& shell : Profile::contact ) {
				const auto local = q + correction - shell.center;
				const auto gradient = local / ( shell.radii * shell.radii );
				const float distance = simd_dot( local, gradient );
				if ( distance < 1.f ) {
					const float scale =
						.5f * ( 1.f - distance ) / std::max( 1.e-6f, simd_length_squared( gradient ) );
					correction += limit( scale * gradient, .6f );
				}
			}
			offset += simd_mul( torso, simd_make_float4( correction, 0 ) ).xyz;
			// Constrain bend from the new upstream sample, then restore each
			// fitted segment length. Only carry velocity that survived both.
			const auto swing = limit( offset - parent, .85f + row * .9f );
			const V3 bent = edge + swing;
			n.offset = parent + swing + bent * ( simd_length( edge ) / simd_length( bent ) - 1.f );
			n.velocity = limit( ( n.offset - old.offset ) / dt, 175.f * freedom );
			if ( idle )
				idle = simd_length_squared( n.drive ) < FibreRest::drive2 &&
					   simd_length_squared( n.velocity ) < FibreRest::speed2;
			out[i] = simd_make_float4( simd_mul( toHead, simd_make_float4( n.offset, 0 ) ).xyz, 0 );
		}
		for ( int i = 0; i < 3; ++i ) {
			out[i].w = axis[i];
			out[i + 3].w = centre[i];
		}
		std::copy_n( next, 6, nodes.begin() );
		input = pose;
		restState.record( idle );
		if ( sleeping() )
			std::copy_n( out, 6, held );
		ready = true;
	}

	bool sleeping() const { return restState.sleeping(); }
	template <class Add> void visit( const Add& add ) const {
		const auto vector = [&]( V3 v ) {
			add( v.x );
			add( v.y );
			add( v.z );
		};
		add( ready );
		input.visit( add );
		add( restState.quiet );
		if ( sleeping() )
			for ( const auto& c : held ) {
				vector( c.xyz );
				add( c.w );
			}
		for ( const auto b : response.base->uuid.bytes )
			add( b );
		for ( const auto& n : response.state ) {
			vector( n.target );
			vector( n.drive );
			vector( n.offset );
			vector( n.velocity );
		}
	}

private:
	static constexpr float dt = SimulationTick;
	struct Station {
		V3 target, drive, offset, velocity;
	};
	Instance<resources::FibreProperty::Data, std::array<Station, 6>> response{
		&resources::FibreProperty::Combed };
	FibrePose input{};
	FibreRest restState{};
	V4 held[6]{};
	bool ready = false;

	static V3 limit( V3 v, float length ) {
		const float squared = simd_length_squared( v );
		return squared > length * length ? v * ( length / std::sqrt( squared ) ) : v;
	}
};

using HairMotion = LockMotion<NellGroom::Back>;
inline V3 hairOffset( const V4 ( &hair )[6], V3 bind, float u, V3& tangent ) {
	// Low-frequency support for the fitted guide chains at each simulation step.
	// Keep the part, comb, root tangent and front curls in skull space.
	if ( fixedHairPoint( bind, u ) )
		return LockVec{};
	// Settled tips now reach below 107 cm. Ease into the end of the
	// displacement field so crossing its lower limit leaves no tangent kink.
	const float depth = hairClamp( ( 149.f - bind.z ) / 50.f );
	const float h = depth * ( 1.f + depth * ( 1.f - depth ) );
	const float dh = -( 1.f - depth ) * ( 1.f + 3.f * depth ) * tangent.z / 50.f;
	const float y = hairClamp( .5f + ( bind.y - 7.f * h ) * .05f );
	const float side = y * y * ( 3.f - 2.f * y );
	const float ds = .3f * y * ( 1.f - y ) * ( tangent.y - 7.f * dh );
	const float rear = hairClamp( -bind.x / 12.f );
	const float weight = rear * rear * ( 3.f - 2.f * rear );
	const float dw = -.5f * rear * ( 1.f - rear ) * tangent.x;
	const LockVec da = hair[1].xyz - hair[0].xyz, db = hair[3].xyz - hair[2].xyz,
				  dc = hair[5].xyz - hair[4].xyz;
	const LockVec a = hair[0].xyz + side * da, b = hair[2].xyz + side * db, c = hair[4].xyz + side * dc;
	const float k = 1.f - h;
	// The first two Bezier controls are zero, so the derivative at the
	// release from the tie vanishes along with the displacement.
	const float wa = 6.f * k * k * h * h, wb = 4.f * k * h * h * h, wc = h * h * h * h;
	const LockVec offset = wa * a + wb * b + wc * c;
	const LockVec along = 4.f * h * ( 3.f * k * k * a + 3.f * k * h * ( b - a ) + h * h * ( c - b ) );
	// Differentiate the deformation along the strand. The ribbon pass
	// normalizes this direction after applying the matching head transform.
	tangent += dw * offset + weight * ( dh * along + ds * ( wa * da + wb * db + wc * dc ) );
	return weight * offset;
}

inline V3 hairPoint( const V4 ( &hair )[6], V3 bind, float u, V3& tangent ) {
	if ( fixedHairPoint( bind, u ) )
		return bind;
	const LockVec axis{ hair[0].w, hair[1].w, hair[2].w };
	const LockVec centre{ hair[3].w, hair[4].w, hair[5].w };
	const auto pitch = lockPitch( -axis.z );
	const LockVec turn = pitch.change( bind - LockVec{ -11, 0, 149 } );
	const LockVec along = pitch.change( tangent );
	const float x = hairClamp( -.1f * bind.x ), z = hairClamp( .1f * ( 149.f - bind.z ) );
	const float rear = x * x * ( 3.f - 2.f * x ), drop = z * z * ( 3.f - 2.f * z );
	const float w = rear * drop;
	const float dw = -.6f * ( x * ( 1.f - x ) * tangent.x * drop + z * ( 1.f - z ) * tangent.z * rear );
	// Retain part of the original depth between neighbouring layers when
	// the outer locks press against the same region as the inner ones.
	const float layer = hairClamp( ( -bind.x - 11.f ) * .5f );
	const float depth = .25f * layer * ( -bind.x - 11.f - layer );
	const float change = -.25f * layer * tangent.x;
	const LockVec p = bind + w * turn + hairOffset( hair, bind, u, tangent );
	tangent += dw * turn + w * along;

	// Posterior support of all three ellipsoids in rib coordinates,
	// X = -12.95 + .016 ((Y - 1)^2 + (Z - 129)^2). Slide along the
	// surface, with a C1 onset over the last 8 mm of clearance.
	const LockVec d = p - centre;
	const float forward = hairDot( d, axis ), speed = hairDot( tangent, axis );
	const float inward = forward + 12.95f + depth - .016f * ( hairDot( d, d ) - forward * forward );
	const float rate = speed + change - .032f * ( hairDot( d, tangent ) - forward * speed );
	const float blend = hairClamp( ( inward + .8f ) * .625f );
	const float push = blend * ( inward + .8f * ( 1.f - blend ) );
	tangent -= ( dw * push + w * blend * rate ) * axis;
	return p - w * push * axis;
}

// Per-tick hoisted controls for tangent-free back-lock field evaluation.
struct HairField {
	LockVec h0, h2, h4;
	LockVec da, db, dc;
	LockVec axis, centre;
	LockPitch pitch;

	static HairField prepare( const V4 ( &hair )[6] ) {
		const LockVec axis{ hair[0].w, hair[1].w, hair[2].w };
		const LockVec centre{ hair[3].w, hair[4].w, hair[5].w };
		return { hair[0].xyz,
				 hair[2].xyz,
				 hair[4].xyz,
				 hair[1].xyz - hair[0].xyz,
				 hair[3].xyz - hair[2].xyz,
				 hair[5].xyz - hair[4].xyz,
				 axis,
				 centre,
				 lockPitch( -axis.z ) };
	}
};

// Tangent-free position-only evaluation matching hairPoint() bit-for-bit.
inline V3 hairPointPos( const HairField& f, V3 bind, float u ) {
	if ( fixedHairPoint( bind, u ) )
		return bind;
	const LockVec turn = f.pitch.change( bind - LockVec{ -11, 0, 149 } );
	const float x = hairClamp( -.1f * bind.x ), z = hairClamp( .1f * ( 149.f - bind.z ) );
	const float rear = x * x * ( 3.f - 2.f * x ), drop = z * z * ( 3.f - 2.f * z );
	const float w = rear * drop;
	const float layer = hairClamp( ( -bind.x - 11.f ) * .5f );
	const float depth = .25f * layer * ( -bind.x - 11.f - layer );
	const float d0 = hairClamp( ( 149.f - bind.z ) / 50.f );
	const float h = d0 * ( 1.f + d0 * ( 1.f - d0 ) );
	const float y = hairClamp( .5f + ( bind.y - 7.f * h ) * .05f );
	const float side = y * y * ( 3.f - 2.f * y );
	const float rear0 = hairClamp( -bind.x / 12.f );
	const float weight = rear0 * rear0 * ( 3.f - 2.f * rear0 );
	const LockVec a = f.h0 + side * f.da, b = f.h2 + side * f.db, c = f.h4 + side * f.dc;
	const float k = 1.f - h;
	const float wa = 6.f * k * k * h * h, wb = 4.f * k * h * h * h, wc = h * h * h * h;
	const LockVec offset = wa * a + wb * b + wc * c;
	const LockVec p = bind + w * turn + weight * offset;
	const LockVec d = p - f.centre;
	const float forward = hairDot( d, f.axis );
	const float inward = forward + 12.95f + depth - .016f * ( hairDot( d, d ) - forward * forward );
	const float blend = hairClamp( ( inward + .8f ) * .625f );
	const float push = blend * ( inward + .8f * ( 1.f - blend ) );
	return p - w * push * f.axis;
}

inline V3 hairPointPos( const V4 ( &hair )[6], V3 bind, float u ) {
	return hairPointPos( HairField::prepare( hair ), bind, u );
}

// Per-sample bind-invariant factors and baseline calm position (computed once at attach).
struct HairSampleCache {
	LockVec calmBase{};
	float side = 0.f, weight = 0.f, wa = 0.f, wb = 0.f, wc = 0.f, w = 0.f, depth = 0.f;
	uint32_t fixedMask = 0u;

	static LockVec evalPos( const HairField& f, LockVec bind, const HairSampleCache& s ) {
		if ( s.fixedMask )
			return bind;
		const LockVec turn = f.pitch.change( bind - LockVec{ -11, 0, 149 } );
		const LockVec a = f.h0 + s.side * f.da, b = f.h2 + s.side * f.db, c = f.h4 + s.side * f.dc;
		const LockVec offset = s.wa * a + s.wb * b + s.wc * c;
		const LockVec p = bind + s.w * turn + s.weight * offset;
		const LockVec d = p - f.centre;
		const float forward = hairDot( d, f.axis );
		const float inward = forward + 12.95f + s.depth - .016f * ( hairDot( d, d ) - forward * forward );
		const float blend = hairClamp( ( inward + .8f ) * .625f );
		const float push = blend * ( inward + .8f * ( 1.f - blend ) );
		return p - s.w * push * f.axis;
	}

	static LockVec evalDelta( const HairField& f, LockVec bind, const HairSampleCache& s ) {
		if ( s.fixedMask )
			return LockVec{};
		return evalPos( f, bind, s ) - s.calmBase;
	}

	static HairSampleCache prepare( LockVec bind, const HairField& calmField ) {
		HairSampleCache out{};
		if ( fixedHairPoint( bind, 1.f ) ) {
			out.calmBase = bind;
			out.fixedMask = ~0u;
			return out;
		}
		const float d0 = hairClamp( ( 149.f - bind.z ) / 50.f );
		const float h = d0 * ( 1.f + d0 * ( 1.f - d0 ) );
		const float y = hairClamp( .5f + ( bind.y - 7.f * h ) * .05f );
		out.side = y * y * ( 3.f - 2.f * y );
		const float rear0 = hairClamp( -bind.x / 12.f );
		out.weight = rear0 * rear0 * ( 3.f - 2.f * rear0 );
		const float k = 1.f - h;
		out.wa = 6.f * k * k * h * h;
		out.wb = 4.f * k * h * h * h;
		out.wc = h * h * h * h;
		const float x = hairClamp( -.1f * bind.x ), z = hairClamp( .1f * ( 149.f - bind.z ) );
		const float rear = x * x * ( 3.f - 2.f * x ), drop = z * z * ( 3.f - 2.f * z );
		out.w = rear * drop;
		const float layer = hairClamp( ( -bind.x - 11.f ) * .5f );
		out.depth = .25f * layer * ( -bind.x - 11.f - layer );
		out.fixedMask = 0u;
		out.calmBase = evalPos( calmField, bind, out );
		return out;
	}
};

struct HairBulkField {
	HairField field;
	const HairSampleCache* cache;

	V3 operator()( unsigned idx, V3 bind ) const {
		return HairSampleCache::evalDelta( field, bind, cache[idx] );
	}
	V3 operator()( V3 bind ) const {
		return hairPointPos( field, bind, 1.f ) - hairPointPos( NellGroom::Back::calm, bind, 1.f );
	}

#if defined( __aarch64__ )
	void eval4( const uint32_t idx[4], float32x4_t bx, float32x4_t by, float32x4_t bz, float32x4_t& outX,
				float32x4_t& outY, float32x4_t& outZ ) const {
		const auto& s0 = cache[idx[0]];
		const auto& s1 = cache[idx[1]];
		const auto& s2 = cache[idx[2]];
		const auto& s3 = cache[idx[3]];
		if ( ( s0.fixedMask & s1.fixedMask & s2.fixedMask & s3.fixedMask ) != 0u ) {
			outX = outY = outZ = vdupq_n_f32( 0.f );
			return;
		}
		auto pack4 = []( float a, float b, float c, float d ) {
			const float v[4] = { a, b, c, d };
			return vld1q_f32( v );
		};
		const uint32_t fm[4] = { s0.fixedMask, s1.fixedMask, s2.fixedMask, s3.fixedMask };
		const uint32x4_t vFixed = vld1q_u32( fm );
		const float32x4_t vSide = pack4( s0.side, s1.side, s2.side, s3.side );
		const float32x4_t vWeight = pack4( s0.weight, s1.weight, s2.weight, s3.weight );
		const float32x4_t vWa = pack4( s0.wa, s1.wa, s2.wa, s3.wa );
		const float32x4_t vWb = pack4( s0.wb, s1.wb, s2.wb, s3.wb );
		const float32x4_t vWc = pack4( s0.wc, s1.wc, s2.wc, s3.wc );
		const float32x4_t vW = pack4( s0.w, s1.w, s2.w, s3.w );
		const float32x4_t vDepth = pack4( s0.depth, s1.depth, s2.depth, s3.depth );
		const float32x4_t vCalmX = pack4( s0.calmBase.x, s1.calmBase.x, s2.calmBase.x, s3.calmBase.x );
		const float32x4_t vCalmY = pack4( s0.calmBase.y, s1.calmBase.y, s2.calmBase.y, s3.calmBase.y );
		const float32x4_t vCalmZ = pack4( s0.calmBase.z, s1.calmBase.z, s2.calmBase.z, s3.calmBase.z );

		const float32x4_t dx = vsubq_f32( bx, vdupq_n_f32( -11.f ) );
		const float32x4_t dz = vsubq_f32( bz, vdupq_n_f32( 149.f ) );
		const float32x4_t vCosC = vdupq_n_f32( field.pitch.cosineChange );
		const float32x4_t vSin = vdupq_n_f32( field.pitch.sine );
		const float32x4_t turnX = vaddq_f32( vmulq_f32( vCosC, dx ), vmulq_f32( vSin, dz ) );
		const float32x4_t turnZ = vsubq_f32( vmulq_f32( vCosC, dz ), vmulq_f32( vSin, dx ) );

		const float32x4_t ax =
			vaddq_f32( vdupq_n_f32( field.h0.x ), vmulq_f32( vSide, vdupq_n_f32( field.da.x ) ) );
		const float32x4_t ay =
			vaddq_f32( vdupq_n_f32( field.h0.y ), vmulq_f32( vSide, vdupq_n_f32( field.da.y ) ) );
		const float32x4_t az =
			vaddq_f32( vdupq_n_f32( field.h0.z ), vmulq_f32( vSide, vdupq_n_f32( field.da.z ) ) );
		const float32x4_t bxC =
			vaddq_f32( vdupq_n_f32( field.h2.x ), vmulq_f32( vSide, vdupq_n_f32( field.db.x ) ) );
		const float32x4_t byC =
			vaddq_f32( vdupq_n_f32( field.h2.y ), vmulq_f32( vSide, vdupq_n_f32( field.db.y ) ) );
		const float32x4_t bzC =
			vaddq_f32( vdupq_n_f32( field.h2.z ), vmulq_f32( vSide, vdupq_n_f32( field.db.z ) ) );
		const float32x4_t cx =
			vaddq_f32( vdupq_n_f32( field.h4.x ), vmulq_f32( vSide, vdupq_n_f32( field.dc.x ) ) );
		const float32x4_t cy =
			vaddq_f32( vdupq_n_f32( field.h4.y ), vmulq_f32( vSide, vdupq_n_f32( field.dc.y ) ) );
		const float32x4_t cz =
			vaddq_f32( vdupq_n_f32( field.h4.z ), vmulq_f32( vSide, vdupq_n_f32( field.dc.z ) ) );

		const float32x4_t offX =
			vaddq_f32( vaddq_f32( vmulq_f32( vWa, ax ), vmulq_f32( vWb, bxC ) ), vmulq_f32( vWc, cx ) );
		const float32x4_t offY =
			vaddq_f32( vaddq_f32( vmulq_f32( vWa, ay ), vmulq_f32( vWb, byC ) ), vmulq_f32( vWc, cy ) );
		const float32x4_t offZ =
			vaddq_f32( vaddq_f32( vmulq_f32( vWa, az ), vmulq_f32( vWb, bzC ) ), vmulq_f32( vWc, cz ) );

		const float32x4_t px = vaddq_f32( vaddq_f32( bx, vmulq_f32( vW, turnX ) ), vmulq_f32( vWeight, offX ) );
		const float32x4_t py = vaddq_f32( by, vmulq_f32( vWeight, offY ) );
		const float32x4_t pz = vaddq_f32( vaddq_f32( bz, vmulq_f32( vW, turnZ ) ), vmulq_f32( vWeight, offZ ) );

		const float32x4_t ddx = vsubq_f32( px, vdupq_n_f32( field.centre.x ) );
		const float32x4_t ddy = vsubq_f32( py, vdupq_n_f32( field.centre.y ) );
		const float32x4_t ddz = vsubq_f32( pz, vdupq_n_f32( field.centre.z ) );
		const float32x4_t vAx = vdupq_n_f32( field.axis.x );
		const float32x4_t vAy = vdupq_n_f32( field.axis.y );
		const float32x4_t vAz = vdupq_n_f32( field.axis.z );
		const float32x4_t forward =
			vaddq_f32( vaddq_f32( vmulq_f32( ddx, vAx ), vmulq_f32( ddy, vAy ) ), vmulq_f32( ddz, vAz ) );
		const float32x4_t d2 =
			vaddq_f32( vaddq_f32( vmulq_f32( ddx, ddx ), vmulq_f32( ddy, ddy ) ), vmulq_f32( ddz, ddz ) );
		const float32x4_t inward =
			vsubq_f32( vaddq_f32( vaddq_f32( forward, vdupq_n_f32( 12.95f ) ), vDepth ),
					   vmulq_f32( vdupq_n_f32( .016f ), vsubq_f32( d2, vmulq_f32( forward, forward ) ) ) );
		const float32x4_t vZero = vdupq_n_f32( 0.f );
		const float32x4_t vOne = vdupq_n_f32( 1.f );
		const float32x4_t v08 = vdupq_n_f32( .8f );
		const float32x4_t blend =
			vminq_f32( vOne, vmaxq_f32( vZero, vmulq_f32( vaddq_f32( inward, v08 ), vdupq_n_f32( .625f ) ) ) );
		const float32x4_t push =
			vmulq_f32( blend, vaddq_f32( inward, vmulq_f32( v08, vsubq_f32( vOne, blend ) ) ) );
		const float32x4_t wPush = vmulq_f32( vW, push );
		const float32x4_t rx = vsubq_f32( vsubq_f32( px, vmulq_f32( wPush, vAx ) ), vCalmX );
		const float32x4_t ry = vsubq_f32( vsubq_f32( py, vmulq_f32( wPush, vAy ) ), vCalmY );
		const float32x4_t rz = vsubq_f32( vsubq_f32( pz, vmulq_f32( wPush, vAz ) ), vCalmZ );
		outX = vreinterpretq_f32_u32( vbicq_u32( vreinterpretq_u32_f32( rx ), vFixed ) );
		outY = vreinterpretq_f32_u32( vbicq_u32( vreinterpretq_u32_f32( ry ), vFixed ) );
		outZ = vreinterpretq_f32_u32( vbicq_u32( vreinterpretq_u32_f32( rz ), vFixed ) );
	}
#endif
};
} // namespace orra
#endif
