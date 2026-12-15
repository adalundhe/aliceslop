#pragma once

#ifndef __METAL_VERSION__
#include "FibrePose.hpp"
#include "Physics/Gravity.hpp"
#include "SimulationTime.hpp"
#include "NellGroom.hpp"
#include "Resources/Generated/FibreProperty.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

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
} // namespace orra
#endif
