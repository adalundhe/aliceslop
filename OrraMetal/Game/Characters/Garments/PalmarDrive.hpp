#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/ApplauseFlex.hpp"
#include "Game/Characters/Garments/Weave.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace game::orra::characters::garments {

struct PalmarDriveConfig {
	float pressureSpringRate = 52.f;
	::engine::core::ConfigVec3 withdrawRate{ 8.8f, 22.f, 26.f };
	float pressContactDecayRate = 6.3f;
	float strikeContactDecayRate = 13.6f;
	float archDecayRate = 22.f;
	float tensionDecayRate = 13.f;
	float lidDecayRate = 25.f;
	float flexorGain = 77.f;
	float extensorGain = 104.f;
	float tendonStretchRate = 97.f;
	float tendonReleaseRatio = 0.78f;
	float wristOmegaPrimary = 26.f;
	float wristOmegaSecondary = 31.f;
	float repairCordBaseRate = 48.f;
	float repairCordStepRate = 2.7f;
	float maxSubstepSeconds = 1.f / 120.f;

	[[nodiscard]] static constexpr PalmarDriveConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<PalmarDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PalmarDriveConfig cfg{};
		cfg.pressureSpringRate = r.requireFloat( "pressure_spring_rate", 0.1f, 500.f );
		cfg.withdrawRate = r.requireVec3( "withdraw_rate", 0.1f, 500.f );
		cfg.pressContactDecayRate = r.requireFloat( "press_contact_decay_rate", 0.1f, 500.f );
		cfg.strikeContactDecayRate = r.requireFloat( "strike_contact_decay_rate", 0.1f, 500.f );
		cfg.archDecayRate = r.requireFloat( "arch_decay_rate", 0.1f, 500.f );
		cfg.tensionDecayRate = r.requireFloat( "tension_decay_rate", 0.1f, 500.f );
		cfg.lidDecayRate = r.requireFloat( "lid_decay_rate", 0.1f, 500.f );
		cfg.flexorGain = r.requireFloat( "flexor_gain", 0.1f, 500.f );
		cfg.extensorGain = r.requireFloat( "extensor_gain", 0.1f, 500.f );
		cfg.tendonStretchRate = r.requireFloat( "tendon_stretch_rate", 0.1f, 500.f );
		cfg.tendonReleaseRatio = r.requireFloat( "tendon_release_ratio", 0.05f, 2.f );
		cfg.wristOmegaPrimary = r.requireFloat( "wrist_omega_primary", 0.1f, 500.f );
		cfg.wristOmegaSecondary = r.requireFloat( "wrist_omega_secondary", 0.1f, 500.f );
		cfg.repairCordBaseRate = r.requireFloat( "repair_cord_base_rate", 0.1f, 500.f );
		cfg.repairCordStepRate = r.requireFloat( "repair_cord_step_rate", 0.f, 100.f );
		cfg.maxSubstepSeconds = r.requireFloat( "max_substep_seconds", 1.e-4f, 0.1f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<PalmarDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<PalmarDriveConfig>( cfg );
	}
};

} // namespace game::orra::characters::garments

namespace orra::applause {
// The two unmoored hands. Each segment has a shortening flexor, a
// separately recruited antagonist and an elastic attachment. Shortening
// and extension are fractions of this ray's authored excursion. These
// constants describe the creature, not measured human tissue forces.
class PalmarDrive {
	struct Tendon {
		float excitation = 0, stretch = 0;
		void pull( float request, float slack, float gain, float dt ) {
			const float rate = request > excitation ? gain : .78f * gain;
			excitation += ( request - excitation ) * ( dt * rate / ( 1.f + dt * rate ) );
			const float length = std::max( 0.f, excitation - slack );
			stretch += ( length - stretch ) * ( dt * 97.f / ( 1.f + dt * 97.f ) );
		}
	};
	// The free length of a fold does not change instantly with tendon
	// excursion. Integrate a separate damped mode on each flexure and heel.
	struct Fold {
		float pinch = 0, velocity = 0;
		uint8_t advance( float target, float stiffness, float dt, float coupling ) {
			const float u = dt * stiffness;
			velocity = ( velocity + stiffness * u * ( std::clamp( target, 0.f, 1.f ) - pinch ) ) /
					   ( 1.f + 1.64f * u + u * u );
			pinch += dt * velocity;
			return uint8_t( .5f + 255.f * coupling * std::clamp( pinch, 0.f, 1.f ) );
		}
	};
	struct Joint {
		Fold fold;
		Tendon flexor, extensor;
		float angle = 0, rate = 0;
		float pull( float dt, float make, float resist, float coupling, float stiffness ) {
			flexor.pull( make, .64f * angle, 77.f, dt );
			extensor.pull( resist, .48f * ( 1 - angle ), 104.f, dt );
			// The deep flexor spans adjacent joints. Extension tightens
			// the hood over the dorsal surface and limits distal lag.
			const float goal = std::clamp( .815f * flexor.excitation + .493f * flexor.stretch -
											   .116f * extensor.stretch + coupling,
										   0.f, 1.f );
			const float damping = 1.74f * stiffness;
			const float a = dt * stiffness;
			rate = ( rate + stiffness * a * ( goal - angle ) ) / ( 1 + dt * damping + a * a );
			angle += dt * rate;
			if ( angle <= 0 || angle >= 1 ) {
				angle = std::clamp( angle, 0.f, 1.f );
				rate = 0;
			}
			return angle;
		}
	};
	struct Digit {
		Joint hinge[3];
		Tendon abductor;
	};
	struct Heel {
		Fold fold;
		Digit digit[5];
		float contact = 0;
		float pressure = 0, pressureRate = 0;
		float arch = 0;
		V3 recoil{}, speed{};
		void compress( float target, float dt ) {
			// Pressure changes the local pad and folds. A step in demand
			// preserves their existing displacement and compression rate.
			if ( target == pressure && pressureRate == 0.f )
				return;
			constexpr float rate = 52.f;
			const auto c = ::engine::graph::springMatrixExp( dt, rate, 1.f );
			const float difference = pressure - target;
			pressure = std::clamp( target + difference * c.p0 + pressureRate * c.p1, 0.f, 1.f );
			pressureRate = difference * c.v0 + pressureRate * c.v1;
			if ( std::abs( pressure - target ) < 1.e-6f && std::abs( pressureRate ) < rate * 1.e-6f ) {
				pressure = target;
				pressureRate = 0.f;
			}
		}
		void withdraw( V3 request, float dt ) {
			// Only loss of support changes reach. Keep guarding and edge
			// strain as local signals independent of suspended motion.
			const V3 rate{ 8.8f, 22.f, 26.f };
			const V3 step = dt * rate;
			speed = ( speed + rate * step * ( request - recoil ) ) / ( 1.f + 2.f * step + step * step );
			recoil += dt * speed;
			if ( simd_length_squared( recoil ) + simd_length_squared( speed ) < 1.e-12f ) {
				recoil = {};
				speed = {};
			}
		}
	};
	Heel heels[2]{};
	V2 fixation{}, turnRate{};
	float lid = 0, tension = 0, coupling = 1;

	// R7B's five short linen repairs have different seats, lengths and skin
	// clearance. Approximate each arch by two legs of the measured free
	// length. Solve its centre in the local transverse plane, in metres.
	// Knots and the buried continuation are fixed by the Blender weights.
	struct Seat {
		V3 at;
		float arc, span, diameter, clearance;
	};
	static constexpr Seat repair[] = { { { -2.445f, 76.281f, 59.699f }, .14148f, .12319f, .00776f, .02094f },
									   { { -3.647f, 70.114f, 60.362f }, .14115f, .12443f, .00783f, .01845f },
									   { { -5.890f, 65.446f, 59.494f }, .13810f, .11837f, .00783f, .01282f },
									   { { -6.522f, 58.193f, 54.088f }, .12901f, .11620f, .00775f, .00943f },
									   { { -7.645f, 53.898f, 50.870f }, .12781f, .11587f, .00768f, .01106f } };
	struct Mount {
		V3 point{}, velocity{};
		bool live = false;
		V3 sample( V3 next, float dt ) {
			const auto v = live ? ( next - point ) / dt : V3{};
			const auto change = v - velocity;
			point = next;
			velocity = v;
			live = true;
			return change;
		}
	};
	struct Wrist {
		Mount seat;
		V2 shear{}, speed{};
	};
	struct Stitch {
		Mount seat;
		V2 offset{}, speed{}, air{};
		float pull = 0;
	};
	std::array<Wrist, 2> wrists{};
	std::array<Stitch, 5> repairs{};
	float heading = 0;
	static int8_t channel( float x, float maximum, float factor ) {
		return int8_t( lrintf( factor * 127.f * std::clamp( x / maximum, -1.f, 1.f ) ) );
	}
	void response( Aim& out, int n, float dt, float t, bool second ) {
		if ( dt < .00001f )
			return;
		const float influence = coupling * ramp( t, 0.f, .028f );
		const M4 frame =
			simd_mul( simd_matrix4x4( simd_quaternion( heading, Z ) ), flight( n, t, second, out ) );
		const auto point = [&]( V3 bind ) {
			return .01f * simd_mul( frame, simd_make_float4( placed( n, bind ), 1 ) ).xyz;
		};
		const auto axis = [&]( V3 unit ) {
			return simd_mul( frame, simd_make_float4( simd_act( orient( suspension( n ) ), unit ), 0 ) ).xyz;
		};
		const auto front = axis( X ), across = axis( Y ), up = axis( Z );
		const auto transverse = [&]( V3 v ) { return V2{ simd_dot( front, v ), simd_dot( across, v ) }; };
		auto& cuff = wrists[n];
		const auto dv = transverse( cuff.seat.sample( point( V3{ 4.5f, 59.f, 16.f } ), dt ) );
		const float omega = n ? 31.f : 26.f;
		const float u = dt * omega;
		cuff.speed = ( cuff.speed - .186f * dv - ( omega * u ) * cuff.shear ) / ( 1.f + 1.03f * u + u * u );
		cuff.shear += dt * cuff.speed;
		for ( int i = 0; i < 2; ++i )
			out.motion.wrist[2 * n + i] = channel( tanhf( cuff.shear[i] / .049f ), 1.f, influence );
		if ( n )
			return;
		// 96 equivalent ends of Gruschwitz WMZ 18/3. Use the coloured
		// yarn's break secant only as the stiff axial bound. Tissue seat
		// stiffness and damping below are creature choices.
		constexpr float massPerM = 96.f / 3500.f;
		constexpr float axialN = 96.f * 95.f / .03f;
		for ( int i = 0; i < 5; ++i ) {
			const auto& r = repair[i];
			auto& cord = repairs[i];
			const auto change = cord.seat.sample( point( r.at ), dt );
			const float inv = 1.f / ( massPerM * r.arc );
			const auto relative = -cord.seat.velocity - front * cord.speed.x - across * cord.speed.y;
			cord.air = inv * transverse( weave::cordDrag( relative, up, r.diameter * r.arc, 1.12f ) );
			const auto accel = cord.air + transverse( -physics::gravityMps2 * Z );
			const float rate = 48.f + float( i ) * 2.7f;
			const float h = dt * rate;
			const auto v = ( cord.speed + dt * accel - .098f * transverse( change ) - rate * h * cord.offset ) /
						   ( 1.f + 1.13f * h + h * h );
			const auto old = cord.offset;
			const auto rise = .5f * sqrtf( r.arc * r.arc - r.span * r.span );
			const float seat = std::min( .012f, r.clearance - .55f * r.diameter );
			cord.offset += dt * v;
			float lambda = 0;
			for ( int j = 0; j < 4; ++j ) {
				cord.offset.x = std::clamp( cord.offset.x, -.012f, seat );
				cord.offset.y = std::clamp( cord.offset.y, -.017f, .017f );
				const auto arm = cord.offset - V2{ rise, 0 };
				const float leg = sqrtf( .25f * r.span * r.span + simd_dot( arm, arm ) );
				const auto gradient = ( 2.f / leg ) * arm;
				const float dl = weave::project( 2.f * leg - r.arc, inv * simd_dot( gradient, gradient ),
												 axialN / r.arc, dt, lambda, true );
				cord.offset += ( inv * dl ) * gradient;
			}
			cord.pull = weave::tension( lambda, dt );
			cord.speed = ( cord.offset - old ) / dt;
			out.motion.seam[2 * i] = channel( cord.offset.x, .012f, influence );
			out.motion.seam[2 * i + 1] = channel( cord.offset.y, .017f, influence );
		}
	}

public:
	std::array<PalmSupport, 2> support{};
	float tensionN( size_t seam ) const { return repairs.at( seam ).pull; }
	V2 airAccelerationMps2( size_t seam ) const { return repairs.at( seam ).air; }
	void load( int n, float impulse ) { heels[n].contact = std::min( 1.f, heels[n].contact + impulse ); }
	void step( Aim& out, float dt, float t, bool second, V3 target, bool release,
			   const impact::Injuries* injury = nullptr ) {
		if ( !( dt >= 0 && dt <= 1.f / 120.f && t >= 0.f && t <= 1.f ) )
			throw std::invalid_argument( "Last Applause tendon step" );
		if ( injury )
			bindInjury( out, *injury );
		if ( dt == 0 )
			return;
		float force = 0;
		coupling = 1.f - ramp( t, .942f, 1.f );
		for ( int n = 0; n < 2; n++ ) {
			auto& palm = heels[n];
			const auto control = innervation( injury, n );
			palm.withdraw( control.response, dt );
			out.withdrawal[n] = palm.recoil;
			const bool lead = leading( n, second );
			const auto kind = stroke( n, second );
			const bool hit = out.caught[n] > 0.f && !release;
			const bool turned = hit && out.turned[n];
			const float age = hit ? pressSeconds( t, out.caught[n] ) : 0.f;
			const bool held = hit && !turned && kind == Stroke::Press && canStrike( n, out );
			// A body supports the palm until the heel unseats. A street
			// impact, a return and an empty reach have no sustained load.
			if ( held )
				palm.contact = std::max( palm.contact, .58f * ( 1.f - ramp( age, holdSeconds, .431f ) ) );
			response( out, n, dt, t, second );
			palm.compress( palm.contact * control.support, dt );
			palm.contact =
				::engine::graph::expAttenuate( palm.contact, kind == Stroke::Press ? 6.3f : 13.6f, dt );
			float flex = 0;
			for ( int i = 0; i < 5; i++ ) {
				auto& digit = palm.digit[i];
				const auto path = control.ray[i];
				auto& strain = out.activation[n * 5 + i];
				const auto base = recruitment( kind, lead, t, i, 0 );
				const bool opening = kind == Stroke::Press || kind == Stroke::Slap;
				const float spread = base.y + ( ( i == 4 ? .71f : .29f ) - base.y ) * path.guard;
				digit.abductor.pull( release ? 0 : path.power * spread, 0, 65.f + 3.f * i, dt );
				strain.w = std::clamp( digit.abductor.stretch, 0.f, 1.f );
				float prior = 0;
				for ( int j = 0; j < 3; j++ ) {
					auto& joint = digit.hinge[j];
					const auto want = j ? recruitment( kind, lead, t, i, j ) : base;
					const float brace = release ? 0
												: palm.pressure * ( ( i == 4 ) ? .051f
																	: opening  ? .044f
																			   : .085f );
					// The digits remain in the incoming configuration at touch.
					// A blocked fist loses its grip from the little finger in.
					// Under a sustained press only the far links drape.
					const float delay = .022f + .011f * float( 3 - std::min( i, 3 ) ) + .009f * j;
					const float ring = turned ? pulse( age - delay, 0.f, .075f, .147f, .319f ) : 0.f;
					const float relax = kind == Stroke::Punch ? ( i == 4 ? -.18f : -.295f + .02f * j )
															  : ( i == 4 ? .056f : .158f + .025f * j );
					const float drape =
						held && i < 4 && j > 0
							? pulse( age - delay, 0.f, .092f, .228f, .388f ) * ( .056f + .019f * j + .007f * i )
							: 0.f;
					const float request = std::clamp( want.x + brace + relax * ring + drape, 0.f, 1.f );
					const float shelter = i == 4 ? .14f : .31f + .115f * j;
					const float drive =
						release ? 0.f : path.power * ( request + ( shelter - request ) * path.guard );
					const float oppose =
						std::max( strain.w, release ? 0 : std::max( 0.f, prior - drive ) * .27f );
					const float shared = j == 0 ? 0 : ( prior - joint.angle ) * ( .217f + .035f * j );
					// Loss removes active drive and most stiffness, not the
					// passive span of the remaining attachment. It settles
					// from the struck configuration with its existing rate.
					const float stiffness = ( 67.f + 2.8f * i - 3.4f * j ) * ( 1.f - .68f * path.slack );
					const float passive = release ? 0.f : path.slack * ( .041f + .038f * j ) * palm.arch;
					strain[j] = joint.pull( dt, drive, oppose, shared + passive, stiffness );
					prior = strain[j];
					const float pressure = palm.pressure * ( 1.f - path.slack );
					out.sheet[n * 15 + 3 * i + j] =
						joint.fold.advance( prior * ( .867f + .164f * joint.flexor.stretch ) + .13f * strain.w +
												pressure * ( .33f - .066f * j ),
											53.f + 5.f * i - 4.f * j, dt, coupling );
					flex += prior / 15.f;
				}
			}

			for ( int i = 0; i < 5; i++ )
				out.activation[n * 5 + i] *= coupling;
			palm.arch = ::engine::graph::expDecay( palm.arch, flex, 22.f, dt );
			out.sheet[30 + n] =
				palm.fold.advance( .67f * palm.arch + .43f * out.activation[5 * n + 4].x + .5f * palm.pressure,
								   37.f, dt, coupling );
			force =
				std::max( force, std::max( .54f * palm.arch + .68f * palm.pressure, .91f * palm.recoil.y ) );
		}
		// Fixation follows the living target after both palms commit to their
		// own marks. Counter-rotate against the actual skull, including roll.
		const M4 head = pose( t, second, out )[2];
		const auto centre = simd_mul( head, V4{ 3.34124f, 13.34364f, 198.01116f, 1 } ).xyz;
		const auto ray =
			simd_mul( simd_transpose( head ), simd_make_float4( target + Z * 147.f - centre, 0 ) ).xyz;
		const float gate = release ? 0.f : pulse( t, .002f, .066f, .823f, .983f );
		float sight = 1.f;
		if ( injury && injury->active() ) {
			const auto& eye = injury->part( 15 );
			const auto& vault = injury->part( 16 );
			sight = eye.function() * ( 1.f - .51f * vault.inhibition );
			force = std::max( force, std::max( eye.shock, std::max( vault.shock, injury->part( 14 ).shock ) ) );
		}
		const V2 focus =
			( gate * sight ) * V2{ std::clamp( atan2f( ray.y, ray.x ), -.39f, .39f ),
								   std::clamp( atan2f( -ray.z, simd_length( ray.xy ) ), -.27f, .28f ) };
		// No scan when the mark is out of reach. The orbital pads continue
		// to carry the strain of a strike after the pupil has settled.
		turnRate = ( ( 1.f / ( 1 + dt * 129.f + dt * dt * 5184.f ) ) *
					 ( turnRate + dt * 5184.f * ( focus - fixation ) ) );
		fixation += dt * turnRate;
		tension = ::engine::graph::expDecay( tension, force, 13.f, dt );
		lid = ::engine::graph::expDecay( lid, release ? 0.f : .27f * gate + .63f * force, 25.f, dt );
	}
	void advance( Aim& out, float dt, float phase, bool second, V3 target, bool retreat, float yaw = 0.f,
				  const impact::Injuries* injury = nullptr ) {
		if ( !retreat && dt > 0.f )
			heading = yaw;
		if ( dt > 0.f )
			for ( int n = 0; n < 2; ++n )
				out.flex[n] = support[n].advance( dt, heading );
		constexpr float q = 1.f / 120.f;
		while ( dt > q ) {
			step( out, q, phase, second, target, retreat, injury );
			dt -= q;
		}
		step( out, dt, phase, second, target, retreat, injury );
	}
	BodyLoad deformation() const {
		return { coupling * V4{ heels[0].pressure, heels[1].pressure, lid, tension },
				 coupling * V4{ heels[0].arch, heels[1].arch, fixation.x, fixation.y } };
	}
	uint64_t digest() const {
		uint64_t v = 0;
		const auto add = [&]( float x ) { v = ( v ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull; };
		const auto cord = [&]( const Tendon& t ) {
			add( t.excitation );
			add( t.stretch );
		};
		for ( const auto& h : heels ) {
			for ( const auto& finger : h.digit ) {
				for ( const auto& j : finger.hinge ) {
					cord( j.flexor );
					cord( j.extensor );
					add( j.angle );
					add( j.rate );
					add( j.fold.pinch );
					add( j.fold.velocity );
				}
				cord( finger.abductor );
			}
			add( h.contact );
			add( h.pressure );
			if ( h.pressureRate != 0.f )
				add( h.pressureRate );
			add( h.arch );
			add( h.fold.pinch );
			add( h.fold.velocity );
			if ( simd_any( h.recoil != V3{} ) || simd_any( h.speed != V3{} ) )
				for ( const auto v : { h.recoil, h.speed } ) {
					add( v.x );
					add( v.y );
					add( v.z );
				}
		}
		const auto add2 = [&]( V2 value ) {
			add( value.x );
			add( value.y );
		};
		const auto mount = [&]( const Mount& m ) {
			for ( auto p : { m.point, m.velocity } ) {
				add( p.x );
				add( p.y );
				add( p.z );
			}
			add( float( m.live ) );
		};
		for ( const auto& w : wrists ) {
			mount( w.seat );
			add2( w.shear );
			add2( w.speed );
		}
		for ( const auto& s : repairs ) {
			mount( s.seat );
			add2( s.offset );
			add2( s.speed );
			add2( s.air );
			add( s.pull );
		}
		add( heading );
		add( fixation.x );
		add( fixation.y );
		add( turnRate.x );
		add( turnRate.y );
		add( lid );
		add( tension );
		add( coupling );
		return v ^ std::rotl( support[0].digest(), 17 ) ^ std::rotl( support[1].digest(), 39 );
	}
};
} // namespace orra::applause
