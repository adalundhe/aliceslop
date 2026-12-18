#pragma once
#include "Game/Wildlife/DovePlumage.hpp"
#include "Game/Runtime/Visibility.hpp"

namespace orra::doves {

struct Pose {
	uint32_t id = 0;
	M4 model{};
	std::array<M4, 8> link{};
	bool separated = false;
	std::array<M4, 6> leg{};
	M4 limb( unsigned k ) const { return separated ? leg[k] : link[2]; }

	static M4 frame( V3 p, V3 x, V3 y ) {
		return simd_matrix( simd_make_float4( x, 0 ), simd_make_float4( y, 0 ),
							simd_make_float4( simd_cross( x, y ), 0 ), simd_make_float4( p, 1 ) );
	}
	static M4 pitch( V3 pivot, V3 target, float angle, float yaw = 0 ) {
		const float c = cosf( yaw ), s = sinf( yaw ), a = cosf( angle );
		auto m = frame( target, { c * a, s * a, sinf( angle ) }, { -s, c, 0 } );
		m.columns[3] -= simd_mul( m, simd_make_float4( pivot, 0 ) );
		return m;
	}
	static M4 wing( V3 anchor, float side, float sweep, float elevation, float twist ) {
		const float c = cosf( sweep ), s = sinf( sweep );
		const V3 across{ 0, side * cosf( elevation ), sinf( elevation ) };
		const V3 up{ 0, -side * sinf( elevation ), cosf( elevation ) };
		const V3 forward{ 1, 0, 0 };
		return frame( anchor, ( c * forward + s * across ) * cosf( twist ) + up * sinf( twist ),
					  side * ( c * across - s * forward ) );
	}
	static V3 spin( V3 p, float yaw ) {
		const float c = cosf( yaw ), s = sinf( yaw );
		return V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
	}
	// A rigid link from a,b to p,q. Both segment lengths are preserved.
	static M4 span( V3 a, V3 b, V3 p, V3 q ) {
		const auto turn = simd_quaternion( simd_normalize( b - a ), simd_normalize( q - p ) );
		auto m = simd_matrix4x4( turn );
		m.columns[3] = simd_make_float4( p - simd_act( turn, a ), 1 );
		return m;
	}
	void transfer( const Dove& b, float scale, float tick, float weight ) {
		const auto& gait = b.retreat;
		using weather::ramp;
		separated = true;
		const float beat = gait.beat( b.settings );
		const float remaining = gait.correction - gait.swivel( b.settings );
		for ( unsigned i = 0; i < 2; ++i ) {
			const float side = i ? 1.f : -1.f;
			const auto a = Plumage::heel( side ), h = Plumage::hock( side ), k = Plumage::knee( side );
			// The outside foot leads the turn, the inside foot passes,
			// the leader gathers. Pin each whole pad during support.
			const bool lead = i == unsigned( gait.correction < 0.f );
			const float u = lead ? ramp( .14f, .62f, beat ) : ramp( 1.14f, 1.62f, beat );
			const float v = lead ? ramp( 2.14f, 2.62f, beat ) : 0;
			const float reach = ( lead ? u + v : 2 * u ) * b.settings.retreatStepCm;
			const float rise = 4 * ( u * ( 1 - u ) + v * ( 1 - v ) );
			const float padYaw = remaining - ( 1 - u ) * gait.correction;
			auto heel = spin( a, padYaw ) +
						spin( V3{ ( reach - gait.distanceCm( b.settings ) ) / scale, 0, 0 }, remaining );
			heel.z += .94f * rise * ( 1 - ramp( -b.settings.liftTicks, 6 - b.settings.liftTicks, tick ) );
			heel = a + weight * ( heel - a );

			// Locate the hock on the circle where the fixed segments meet.
			// The undeformed shank defines the rearward bend plane.
			const V3 segment = k - heel;
			const float d = simd_length( segment );
			const V3 axis = segment / d;
			const V3 back = simd_normalize( simd_cross( axis, simd_cross( h - a, k - a ) ) );
			const float lower2 = simd_length_squared( h - a ), upper2 = simd_length_squared( k - h );
			const float along = ( d * d + lower2 - upper2 ) / ( 2 * d );
			const V3 ankle = heel + along * axis + sqrtf( std::max( 0.f, lower2 - along * along ) ) * back;
			leg[3 * i] = simd_mul( link[2], span( h, k, ankle, k ) );
			leg[3 * i + 1] = simd_mul( link[2], span( a, h, heel, ankle ) );
			leg[3 * i + 2] = simd_mul( link[2], pitch( a, heel, 0, padYaw * weight ) );
		}
	}
	static Pose at( const Dove& b, V3 origin, float scale = 1.f ) {
		using weather::ramp;
		Pose out;
		out.id = b.id;
		const V3 root = b.root( origin );
		out.model = pitch( {}, root, 0, b.yaw() );
		const float tick = float( b.age ) - b.settings.liftTicks;
		const float last = float( b.duration );
		const float t = b.progress(), height = ramp( 0, 52, b.altitude() );
		const float spread = ramp( -16, 0, tick ) * ( 1 - ramp( last, last + 26, tick ) );
		const float tuck = ( b.flyIn ? 1.f : ramp( 0, 23, tick ) ) *
						   ( b.flyPast ? 1.f : 1 - ramp( last - 41, last - 15, tick ) );
		const float compress = ramp( -18, -7, tick ) - ramp( -7, 0, tick ) + ramp( last, last + 6, tick ) -
							   ramp( last + 6, last + 26, tick );
		// Flare while the feet extend. The tail needs clearance near the floor,
		// but the chest stays pitched through the planted compression.
		const float brake = !b.active() || b.flyPast ? 0.f
													 : ramp( last - b.settings.descentTicks, last - 26, tick ) *
														   ( 1 - ramp( last + 6, last + 26, tick ) );
		// Preserve the decision clock and the filtered amplitude. Two
		// brief holds orient the eyes before the beak reaches the grit.
		const float reach = .75f * ramp( 0, .68f, b.feed ) + .23f * ramp( .83f, .94f, b.feed ) +
							.02f * ramp( .977f, .989f, b.feed );
		const float lean = -.47f * reach + .14f * spread + ( .22f + .38f * height ) * brake;
		const float bank = b.passBank();
		const V3 chest{ 0, 0, 11 };
		const float heave = -.98f * compress - .83f * reach;
		const M4 body = pitch( chest, chest + V3{ 0, 0, heave }, lean );
		const float glance = b.glance * ( 1 - reach ) * ( 1 - spread ) + .21f * bank;
		const V3 crown{ 7.9f, 0, 19.2f };
		V3 target = crown + V3{ 3.8f * reach + 2.3f * height, 0,
								-13.11f * reach + .79f * b.alert + heave * ( 1.f - reach ) - 2.12f * height };
		// The rising crop carries the base of the neck up and back.
		// Stabilise the skull independently, above the moving shoulders.
		if ( brake > 0.f ) {
			const V3 nape = simd_mul( body, V4{ 5.1f, 0, 16.75f, 1 } ).xyz;
			const V3 held = nape + V3{ 3.1f + .68f * height, 0, 2.45f + .4f * height + .6f * b.alert };
			target += ( held - target ) * brake;
		}
		const float groundWeight = b.stepping() ? 1.f - ramp( 0, 12, tick ) : 0.f;
		if ( groundWeight > 0 ) {
			// Three forward thrusts. Between them the body advances
			// beneath the head. The first and last transfers are shorter.
			const float beat = b.retreat.beat( b.settings );
			const float thrust =
				.5f * ramp( 0, .5f, beat ) + ramp( 1, 1.5f, beat ) + .5f * ramp( 2, 2.5f, beat );
			const float gain = ( 1 - reach ) * ( 1 - spread );
			target.x +=
				gain * ( thrust * b.settings.retreatStepCm - b.retreat.distanceCm( b.settings ) ) / scale;
		}
		out.link[0] = body;
		out.link[1] = pitch( crown, target, -1.13f * reach + .11f * brake, glance );
		const V3 hip{ 0, 0, 8 };
		// Bring the pads past vertical, then square them before contact.
		const float offer = brake * ( 1.f - tuck ) * ramp( 2, 26, b.altitude() );
		out.link[2] = pitch( hip, hip, -1.06f * tuck + .19f * offer );
		if ( groundWeight > 0 )
			out.transfer( b, scale, tick, groundWeight );
		// Track trunk pitch in the flare. Lift the rectrices a little as the
		// feet take weight, then settle between the gathering primaries.
		const V3 tail{ -5, 0, 13 };
		const float catchLoad =
			brake * ramp( last - 6, last + 6, tick ) * ( 1 - ramp( last + 6, last + 22, tick ) );
		const float tailPitch = .09f * height * brake - .1f * tuck - .11f * catchLoad;
		out.link[3] = simd_mul( body, pitch( tail, tail, tailPitch ) );

		// The forearm carries the secondaries. In a fold its leading
		// edge turns forwards, outer face out, and the wrist gathers
		// towards the breast. The hand folds back over the flank.
		const float beats = roundf( last * SimulationTick * 7.1f );
		const float beat = 2 * pi * ( beats * t + .16f * sinf( 2 * pi * t ) );
		const float flex = height * std::max( 0.f, -sinf( beat ) );
		const float power = .41f + .59f * height;
		for ( int i = 0; i < 2; ++i ) {
			const float side = i ? 1.f : -1.f;
			const float roll = side * ( .12f * sinf( pi * t ) * b.turn / pi - .24f * bank );
			const float beatArm = .23f + .978f * cosf( beat ) * power + roll;
			const float beatHand = .15f + 1.069f * cosf( beat - .48f ) * power + roll;
			// The last recovery stays open over the planted pads. The
			// wrist starts its rearward sweep before the elbow finishes.
			// Small differences in gathering side are stable on replay.
			const float lag = side * ( b.id & 1u ? .85f : -.85f );
			const float armOpen = ramp( -17, -1, tick ) * ( 1 - ramp( last + 3 + lag, last + 26, tick ) );
			const float handOpen = ramp( -15, 0, tick ) * ( 1 - ramp( last + 1 + lag, last + 23 + lag, tick ) );
			const V3 elbow{ -3.65f + 4.1f * armOpen, side * ( 3.45f - 1.1f * armOpen ),
							14.12f - .9f * armOpen };
			const M4 arm =
				wing( elbow, side, -1.29f + armOpen * ( 1.17f - .38f * flex ),
					  -.31f + armOpen * ( beatArm + .31f ), 1.08f + armOpen * ( -1.01f + .22f * flex ) );
			const V3 wrist = simd_mul( arm, V4{ 0, 10.f * side, 0, 1 } ).xyz;
			const M4 hand =
				wing( wrist, side, 1.738f + handOpen * ( -1.738f + .57f * flex ),
					  .05f + handOpen * ( beatHand - .05f ), .34f + handOpen * ( -.37f + .35f * flex ) );
			out.link[4 + 2 * i] = simd_mul( body, arm );
			out.link[5 + 2 * i] = simd_mul( body, hand );
		}
		return out;
	}
};

// One pair of poses per submitted frame. Shadow passes can see a bird
// outside the camera, but must never mark it present in the colour history.
struct History {
	struct Entry {
		Entity owner{};
		Pose now{}, previous{};
		V4 coat{};
		bool valid = false, seen = false;
		Object object( unsigned part ) const {
			Object o{ now.model, previous.model, { 2, 0, float( valid ), 0 }, {} };
			o.joints.info = { 4, -1, 0, 0 };
			o.joints.response = coat;
			// The soil mask in Glass reads local vertex height above the
			// feet. Wing coordinates start at the shoulder and wrist.
			if ( part == 1 )
				o.joints.response.w = 0;
			for ( unsigned k = 0; k < 4; ++k ) {
				o.joints.now[k] = now.link[part * 4 + k];
				o.joints.prev[k] = previous.link[part * 4 + k];
			}
			return o;
		}
	};
	std::array<Entry, Flock::capacity> entries{};
	void prepare( const Registry& world, const Flock& flock, V3 origin, bool cut ) {
		for ( size_t i = 0; i < entries.size(); ++i ) {
			auto& e = entries[i];
			if ( flock.suspended ) {
				e.seen = e.valid = false;
				e.now.id = 0;
				continue;
			}
			const auto* feathers = world.get<Feathering>( flock.birds[i] );
			if ( !feathers ) {
				e = {};
				continue;
			}
			const auto& bird = flock.state( world, i );
			e.valid = e.seen && !cut && bird.id && e.now.id == bird.id && e.owner == flock.birds[i];
			e.owner = flock.birds[i];
			e.seen = false;
			if ( !bird.id ) {
				e.now.id = 0;
				continue;
			}
			if ( e.valid )
				e.previous = e.now;
			const auto& individual = world.get<Memory>( e.owner )->instance;
			const auto& morph = individual.variant;
			e.now = Pose::at( bird, origin, feathers->extent * morph.scale );
			e.coat = { morph.warm * morph.density, morph.density, morph.blue * morph.density,
					   individual.mutation.soil };
			for ( int axis = 0; axis < 3; ++axis )
				e.now.model.columns[axis] *= feathers->extent * morph.scale;
			if ( !e.valid )
				e.previous = e.now;
		}
	}
	template <class Draw>
	void submit( const Visibility& volume, bool full, bool colour, uint32_t wingStart, uint32_t count,
				 Draw draw ) {
		if ( wingStart <= Plumage::legs || wingStart >= count )
			throw std::invalid_argument( "Missing dove body or wings" );
		for ( auto& e : entries ) {
			if ( !e.now.id )
				continue;
			const V3 centre = e.now.model.columns[3].xyz + V3{ 0, 0, 11 };
			if ( !full && !volume.intersects( centre - 48.f, centre + 48.f ) )
				continue;
			if ( colour )
				e.seen = true;
			if ( e.now.separated || e.previous.separated ) {
				uint32_t first = wingStart - Plumage::legs;
				auto object = e.object( 0 );
				draw( object, 0, first );
				for ( unsigned k = 0; k < 6; ++k ) {
					object.joints.now[2] = e.now.limb( k );
					object.joints.prev[2] = e.previous.limb( k );
					const uint32_t indices = Plumage::legIndices[k % 3];
					draw( object, first, indices );
					first += indices;
				}
			} else
				draw( e.object( 0 ), 0, wingStart );
			draw( e.object( 1 ), wingStart, count - wingStart );
		}
	}
};
} // namespace orra::doves
