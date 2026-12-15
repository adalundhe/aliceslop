#pragma once
#include "Physics/Gravity.hpp"
#include "Temple.h"
#include "SimulationTime.hpp"
#include "NellGroom.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra {
// Four fingers and the opposable thumb, in skull bind centimetres.
// Measured NH01 distal radii and axes. The nail extends beyond the terminal
// skin ring, so the support centre is a little proximal to its authored tip.
struct TempleHand {
	V3 tip[5]{}, joint[5]{}, base[5]{};
	static TempleHand fromRig( const auto& rig ) {
		TempleHand hand;
		const auto local = simd_inverse( rig.bones[2] );
		for ( int d = 0; d < 5; ++d ) {
			const auto site = [&]( int j ) {
				return simd_mul( local, simd_make_float4( rig.digitCm( 0, ( d + 1 ) % 5, j ), 1 ) ).xyz;
			};
			const int end = d == 4 ? 2 : 3;
			hand.tip[d] = site( end );
			hand.joint[d] = site( end - 1 );
			hand.base[d] = site( end - 2 );
		}
		return hand;
	}
	template <class Profile> void describe( TemplePose& out ) const {
		constexpr const auto& radius = Profile::radius;
		const auto shape = Profile::surface();
		for ( int d = 0; d < 5; ++d ) {
			const V3 edge = joint[d] - tip[d];
			const float length = simd_length( edge );
			if ( length < .1f || std::abs( tip[d].y ) <= shape.threshold ||
				 simd_distance( tip[d], Profile::handCentre * V3{ 1.f, std::copysign( 1.f, tip[d].y ), 1.f } ) >
					 Profile::reach )
				continue;
			auto axis = []( V3 a ) {
				return simd_make_float4( a, 1.f / std::max( .00001f, a.x * a.x + a.z * a.z ) );
			};
			auto p = tip[d] + edge * ( ( radius[d] - Profile::nail ) / length );
			out.finger[d] = simd_make_float4( p, radius[d] );
			out.axis[d] = axis( joint[d] - p );
			const auto next = base[d] - joint[d];
			if ( simd_length_squared( next ) > .01f && simd_length_squared( next ) < 20.f ) {
				out.knuckle[d] = simd_make_float4( base[d], radius[d] + Profile::knuckle );
			}
		}
	}
};

#include "CrownMotion.inl"

// Minimize squared distance between a material link and the supported
// part of a digit. An oblique crossing can have its closest pair in the
// interior of both links even when all four endpoints are well apart.
inline V2 closestPad( V3 a, V3 b, V3 pad, V3 span ) {
	const V3 edge = b - a, delta = a - pad;
	const float e = simd_length_squared( edge ), p = simd_length_squared( span );
	const float cross = simd_dot( edge, span ), x = simd_dot( edge, delta ), y = simd_dot( span, delta );
	const float determinant = e * p - cross * cross;
	float s = 0;
	if ( e > 1.e-10f ) {
		if ( p < 1.e-10f )
			return V2{ hairClamp( -x / e ), 0 };
		if ( determinant > 1.e-7f * e * p )
			s = hairClamp( ( cross * y - p * x ) / determinant );
	}
	float t = p > 1.e-10f ? ( cross * s + y ) / p : 0.f;
	if ( t < 0.f || t > 1.f ) {
		t = hairClamp( t );
		s = e > 1.e-10f ? hairClamp( ( cross * t - x ) / e ) : 0.f;
	}
	return V2{ s, t };
}

template <class Profile> class SideLocks {
public:
	// Called after hand posing and pendant contact, once per simulation tick.
	void step( const M4& head, const M4& chest, V3 position, float yaw, const TempleHand& hand,
			   const CollarPose& collar, bool cut, TempleState& out, V3 windMps = {}, float wet = 0.f,
			   float airKgM3 = physics::referenceAirKgM3 ) {
		const auto shape = Profile::surface();
		static_assert( Profile::spacing > 0.f && Profile::gripLimit >= .8f &&
					   Profile::gripLimit <= 11.f * Profile::spacing );
		if ( !( shape.pitch > 0.f && shape.feather > 0.f && shape.spacing == Profile::spacing &&
				shape.padWidth > 0.f && shape.jointWidth > 0.f && shape.earRadii.x > 0.f &&
				shape.earRadii.z > 0.f && shape.bounds.x < shape.bounds.y && shape.bounds.z < shape.bounds.w ) )
			throw std::invalid_argument( "Invalid groom contact data" );
		if ( !std::isfinite( yaw ) || !finite( position ) || !hairAttachment( head ) ||
			 !hairAttachment( chest ) || !hairEnvironment( windMps, wet, airKgM3 ) ||
			 !finite( collar.stone[0].xyz ) || !finite( collar.stone[1].xyz ) )
			throw std::invalid_argument( "Nell temple attachment" );
		for ( int d = 0; d < 5; ++d )
			if ( !finite( hand.tip[d] ) || !finite( hand.joint[d] ) || !finite( hand.base[d] ) )
				throw std::invalid_argument( "Nell temple hand" );
		const FibrePose pose{ head, chest, position, windMps, yaw, wet, airKgM3 };
		const float density = airKgM3 / physics::referenceAirKgM3;
		bool idle = ready && !cut && input.same( pose );
		if ( idle ) {
			for ( int d = 0; d < 5; ++d )
				idle &= simd_all( hand.tip[d] == previous.tip[d] ) &&
						simd_all( hand.joint[d] == previous.joint[d] ) &&
						simd_all( hand.base[d] == previous.base[d] );
			for ( int i = 0; i < 2; ++i )
				idle &= simd_all( gems[i] == collar.stone[i].xyz );
			if ( idle && sleeping() ) {
				// Sleep excludes fingers, active crown support and grip loads.
				static_cast<TemplePose&>( out ) = held;
				out.support = {};
				return;
			}
		}
		const float c = std::cos( yaw ), s = std::sin( yaw );
		const M4 heading =
			simd_matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, V4{ 0, 0, 0, 1 } );
		const M4 world = simd_mul( heading, head ), local = simd_transpose( world );
		const M4 ribs = simd_mul( simd_inverse( head ), chest );
		const M4 toRibs = simd_inverse( ribs );
		const float mass = 1.f + response.base->data.wetMassGain * wet;
		auto& grips = response.state;
		const auto gravity =
			turn( local, V3{ 0, 0, -physics::gravityCmS2 } ) + V3{ 0, 0, physics::gravityCmS2 / mass };
		const bool reset = cut || !ready;
		out = {};
		hand.describe<Profile>( out );
		TemplePose old{};
		if ( !reset )
			previous.describe<Profile>( old );
		supports[0].step( out, old, reset, wet, out.support.left, 1.f );
		supports[1].step( out, old, reset, wet, out.support.right, -1.f );
		if ( idle ) {
			for ( const auto& f : out.finger )
				idle &= f.w == 0.f;
			idle &= simd_all( out.support.left.bounds == 0.f ) && simd_all( out.support.right.bounds == 0.f );
		}
		const V3 delta = position - input.origin;
		for ( int g = 0; g < 18; ++g ) {
			if ( !( Profile::required & ( 1u << g ) ) )
				continue;
			const bool arch = g == 6 || g == 7;
			const int last = arch ? 9 : 12;
			const bool left = negativeTemple( g );
			const float side = left ? -1.f : 1.f;
			const V3* rest = &bind[g][0];
			auto& chain = nodes[g];
			auto& grip = grips[g];
			V3 points[13]{};
			V3 prior[13]{};
			V3 contact[13]{};
			const auto stone = turn( simd_transpose( head ), collar.stone[!left].xyz - head.columns[3].xyz );
			out.stone[!left] = simd_make_float4( stone, 1 );
			if ( reset )
				grip = {};
			for ( int i = 0; i <= last; ++i ) {
				auto& n = chain[i];
				const auto at = simd_mul( world, simd_make_float4( rest[i], 1 ) ).xyz;
				points[i] = rest[i];
				out.shift[g][i] = {};
				if ( reset || !i || ( arch && i == last ) ) {
					n = {};
					n.base = at;
					continue;
				}
				const auto speed = limit( ( delta + ( at - n.base ) ) / dt, 1150.f );
				const auto drive = n.drive + .39f * ( speed - n.drive );
				const auto accel = limit( turn( local, ( drive - n.drive ) / dt ), 2600.f );
				n.drive = drive;
				n.base = at;
				const auto offset = turn( local, n.offset );
				const auto v = turn( local, n.velocity );
				prior[i] = offset;
				// The ND01 rest shape already contains gravity at neutral.
				// Add only the change in its projection. Differences of the
				// full world attachment also include angular acceleration.
				const auto tangent = simd_normalize( rest[i] - rest[i - 1] );
				const auto flow = turn( local, drive - 100.f * windMps ) + v;
				const int next = std::min( i + 1, last );
				const auto chord = rest[next] - rest[i - 1] + turn( local, chain[next].offset ) - prior[i - 1];
				const auto axis = fibreAxis( chord, tangent );
				const auto cross = flow - simd_dot( flow, axis ) * axis;
				const float w = arch ? .09f : std::min( 1.f, .17f * i );
				const float memory =
					arch ? Profile::archSpring
						 : Profile::tipSpring + ( Profile::rootSpring - Profile::tipSpring ) * ( 1.f - w );
				auto force = w * ( .46f * gravity - .72f * accel -
								   Profile::guideDrag * density * simd_length( cross ) * cross / mass ) -
							 ( memory / mass ) * offset;
				if ( !arch && grip.pressure > .0001f ) {
					force *= 1.f - .92f * grip.pressure;
					const float below = i * spacing - grip.arc;
					if ( below > 0.f ) {
						// The lock's dry fall already contains its natural curl
						// and the shoulder. Translate that fall from the pad,
						// adding the change of gravity as the skull tips.
						const float a = grip.arc / spacing;
						const int k = int( a );
						const auto pivot = rest[k] + ( a - k ) * ( rest[k + 1] - rest[k] );
						const auto fall = rest[i] - pivot;
						const auto down = turn( local, V3{ 0, 0, -1 } );
						const auto deflect = simd_act( simd_quaternion( V3{ 0, 0, -1 }, down ), fall );
						const auto drop = grip.seat + .87f * deflect + .13f * below * down;
						const float spring = std::min( 650.f, 3450.f / ( 3.f + below ) );
						force +=
							grip.pressure * limit( spring * ( drop - rest[i] - offset ) - 13.f * v, 2300.f );
					}
				}
				if ( arch ) {
					// The arch is laid over the same compliant mass. Exchange
					// shear with the supporting course before enforcing its ties.
					V3 slope = tangent;
					contact[i] = crownPoint( out, out.support, 4.f, rest[i], slope, shape ) - rest[i];
					force += 680.f * ( contact[i] - offset );
				}
				const auto velocity =
					( v + dt * force ) /
					( 1.f + dt * ( arch ? Profile::archDamping
										: Profile::looseDamping + w + Profile::waterDamping * wet ) );
				points[i] += offset + dt * limit( velocity, 155.f );
			}
			if ( reset )
				continue;
			const V3 drag = !arch ? touch( grip, points, out, old, -side ) : V3{};
			if ( grip.load > 0.f ) {
				const float first = grip.arc / spacing;
				for ( int i = 1; i <= last; i++ ) {
					const float along = std::clamp( i - first, 0.f, 5.f );
					// Sliding neighbouring hairs entrain the moving lock.
					const float influence = std::min( 1.f, i / first ) * ( 1.f - .05f * along );
					const auto velocity = points[i] - ( rest[i] + prior[i] );
					points[i] += influence * .36f * ( drag - grip.load * velocity );
				}
			}
			const int end = arch ? last - 1 : last;
			// Solve the full tension system in each contact pass. Alternating
			// individual edge corrections leave a stretched long chain under
			// sustained traction, even when every predicted speed is bounded.
			struct Row {
				V3 edge;
				float inverse, rhs;
			};
			Row rows[13]{};
			float span[13]{};
			for ( int i = 1; i <= last; ++i )
				span[i] = simd_distance( rest[i], rest[i - 1] );
			const auto tension = [&] {
				fibreTension(
					1, last, rows, [&]( unsigned i ) -> V3& { return points[i]; },
					[&]( unsigned i ) { return i && i <= unsigned( end ) ? 1.f : 0.f; },
					[&]( unsigned i ) { return span[i]; },
					[&]( unsigned i ) -> V3 { return ( rest[i] - rest[i - 1] ) / span[i]; } );
			};
			for ( int pass = 0; pass < 7; ++pass ) {
				if ( grip.load > 0.f ) {
					const float a = grip.arc / spacing;
					const int i = int( a );
					const float f = a - i;
					const auto p = ( 1.f - f ) * points[i] + f * points[i + 1];
					const auto pressure = limit( grip.seat - p, .033f );
					const float weight = grip.load * .64f / ( f * f + ( 1.f - f ) * ( 1.f - f ) );
					if ( i > 0 )
						points[i] += weight * ( 1.f - f ) * pressure;
					points[i + 1] += weight * f * pressure;
				}
				tension();
				for ( int i = 1; i <= end; ++i ) {
					auto& p = points[i];
					if ( i < last ) {
						const float flex = arch ? Profile::archBend : Profile::looseBend;
						p += flex * ( ( points[i - 1] - rest[i - 1] ) + ( points[i + 1] - rest[i + 1] ) -
									  2.f * ( p - rest[i] ) );
					}
					if ( arch ) {
						p.y -= side * .21f * std::max( 0.f, -side * float( rest[i].y + contact[i].y - p.y ) );
						p = rest[i] + limit( p - rest[i], .66f );
						continue;
					}
					// Limit the same change of edge vector as the loose strand
					// bank. Preserve the common motion of a free pair, and let the
					// unpinned station take the full correction at a fixed root.
					const auto change = ( p - rest[i] ) - ( points[i - 1] - rest[i - 1] );
					const auto correction = limit( change, fibreBendRatio * span[i] ) - change;
					if ( i == 1 )
						p += correction;
					else {
						points[i - 1] -= .5f * correction;
						p += .5f * correction;
					}
					V3 ignored{};
					if ( i < last )
						mobileHand( out, p, ignored, -side, shape );
					body( p, side, stone );
					if ( shape.orbital )
						faceSurface( p, ignored, spacing * i );
					auto torso = simd_mul( toRibs, simd_make_float4( p, 1 ) ).xyz;
					// The shoulder extent is authored in the rib frame.
					// A raised or inverted torso can be above its bind Z.
					if ( torso.z < Profile::shoulder ) {
						const auto before = torso;
						for ( const auto& shell : Profile::trunk )
							if ( !shell.side || side == shell.side )
								repel( torso, shell.center, shell.radii );
						p += turn( ribs, torso - before );
					}
				}
			}
			tension();
			tension();
			for ( int i = 1; i <= end; ++i ) {
				auto& n = chain[i];
				const auto offset = points[i] - rest[i];
				n.offset = turn( world, offset );
				n.velocity = turn( world, limit( ( offset - prior[i] ) / dt, 140.f ) );
				if ( idle )
					idle = simd_length_squared( n.drive ) < FibreRest::drive2 &&
						   simd_length_squared( n.velocity ) < FibreRest::speed2;
				out.shift[g][i] = simd_make_float4( offset, 0.f );
			}
			if ( !arch ) {
				// Let the shaft rotate about its follicle. The first 2.1 cm
				// curve round the skull and are not parallel to the chord.
				// Store the derivative on three unused scalar lanes.
				const auto from = simd_normalize( rest[1] - rest[0] );
				const auto to = simd_normalize( points[1] - points[0] );
				const auto root = exitTangent[g];
				const auto turn =
					simd_dot( from, to ) > -.9999f ? simd_act( simd_quaternion( from, to ), root ) : to;
				const auto slope = spacing * ( turn - root );
				for ( int k = 0; k < 3; ++k )
					out.shift[g][k].w = slope[k];
				out.shift[g][3].w = grip.lean;
				if ( idle )
					idle = grip.load == 0 && grip.pressure == 0 && std::abs( grip.lean ) < 1.e-6f;
			}
		}
		previous = hand;
		input = pose;
		for ( int i = 0; i < 2; ++i )
			gems[i] = collar.stone[i].xyz;
		restState.record( idle );
		if ( sleeping() )
			held = out;
		ready = true;
	}

	bool sleeping() const { return restState.sleeping(); }
	void visit( const auto& add ) const {
		auto point = [&]( V3 v ) {
			add( v.x );
			add( v.y );
			add( v.z );
		};
		add( ready );
		input.visit( add );
		for ( const auto& gem : gems )
			point( gem );
		add( restState.quiet );
		if ( sleeping() ) {
			for ( auto& chain : held.shift )
				for ( auto v : chain ) {
					point( v.xyz );
					add( v.w );
				}
			for ( auto v : held.stone ) {
				point( v.xyz );
				add( v.w );
			}
		}
		for ( auto p : previous.tip )
			point( p );
		for ( auto p : previous.joint )
			point( p );
		for ( auto p : previous.base )
			point( p );
		for ( const auto& support : supports )
			support.visit( add );
		for ( const auto b : response.base->uuid.bytes )
			add( b );
		for ( const auto& g : response.state ) {
			add( g.load );
			add( g.arc );
			add( g.pressure );
			point( g.seat );
			add( g.lean );
		}
		for ( const auto& chain : nodes )
			for ( const auto& n : chain ) {
				point( n.base );
				point( n.drive );
				point( n.offset );
				point( n.velocity );
			}
	}

	static constexpr float spacing = Profile::spacing;
	static constexpr auto& bind = Profile::bind;
	static constexpr auto& exitTangent = Profile::exitTangent;

private:
	static constexpr float dt = SimulationTick;
	struct Node {
		V3 base{}, drive{}, offset{}, velocity{};
	} nodes[18][13]{};
	struct Grip {
		float load = 0.f;
		float arc = 0, pressure = 0, lean = 0;
		V3 seat{};
	};
	Instance<resources::FibreProperty::Data, std::array<Grip, 18>> response{
		&resources::FibreProperty::Combed };
	TempleHand previous{};
	CrownMotion<Profile> supports[2];
	FibrePose input{};
	FibreRest restState{};
	V3 gems[2]{};
	TemplePose held{};
	bool ready = false;

	static bool finite( V3 p ) { return std::isfinite( simd_length_squared( p ) ); }
	static V3 turn( const M4& m, V3 v ) { return simd_mul( m, simd_make_float4( v, 0.f ) ).xyz; }
	static V3 limit( V3 v, float maximum ) {
		const float d = simd_length_squared( v );
		return d > maximum * maximum ? v * ( maximum / std::sqrt( d ) ) : v;
	}
	static void repel( V3& p, V3 c, V3 r ) {
		const auto d = p - c;
		const auto normal = d / ( r * r );
		const float length = simd_dot( d, normal );
		if ( length < 1.f )
			p +=
				limit( normal * ( .5f * ( 1.f - length ) / std::max( .00001f, simd_length_squared( normal ) ) ),
					   .15f );
	}
	static void body( V3& p, float side, V3 stone ) {
		for ( const auto& shell : Profile::head )
			if ( !shell.side || shell.side == side )
				repel( p, shell.center * V3{ 1.f, side, 1.f }, shell.radii );
		if ( Profile::gem.x > 0.f )
			repel( p, stone, Profile::gem );
	}
	// Contacts belong to a material patch. Exchange the load between pads
	// by their distances to that patch. Its retained bend survives a peel,
	// while the normal cannot pull a lock outwards after separation.
	static V3 touch( Grip& grip, const V3* points, const TemplePose& now, const TemplePose& before,
					 float inward ) {
		const bool held = grip.load > 0.f;
		V3 travel{}, seat{}, skin{};
		float total = 0, arc = 0, lean = 0;
		auto load = [&]( V4 pad, V4 edge, V4 last, V4 prior ) {
			if ( pad.w <= 0.f || -inward * pad.y <= Profile::surface().threshold )
				return;
			const auto axis = edge.xyz;
			auto approach = [&]( V3 q ) {
				const float u = hairClamp( simd_dot( axis, q - pad.xyz ) /
										   std::max( .00001f, simd_length_squared( axis ) ) );
				return u;
			};
			float u = 0, material = 0, nearest = 100.f;
			V3 site{};
			if ( held ) {
				site = grip.seat;
				u = approach( site );
				material = grip.arc;
			} else {
				for ( int i = 1; i <= 11; ++i ) {
					const auto a = points[i - 1], b = points[i];
					const auto pair = closestPad( a, b, pad.xyz, axis );
					const auto t = pair.y;
					const auto p = pad.xyz + t * axis, q = a + pair.x * ( b - a );
					const float d2 = simd_length_squared( p - q );
					if ( d2 >= nearest )
						continue;
					nearest = d2;
					site = q;
					u = t;
					material = spacing * ( i - 1 + pair.x );
				}
			}
			const V3 p = pad.xyz + u * axis, delta = p - ( last.xyz + u * prior.xyz );
			const float distance = simd_distance( site, p );
			// The bundle includes the followers on either side of its
			// centreline. A loaded patch loses support across a wider band.
			const float width = pad.w + ( held ? Profile::releaseDepth : Profile::seatDepth );
			const float f = hairClamp( ( width - distance ) / .46f );
			const float w = f * f * ( 3.f - 2.f * f );
			if ( w <= 0.f || ( last.w > 0.f && simd_length_squared( delta ) > 2.25f ) )
				return;
			auto normal = site - p;
			if ( simd_length_squared( normal ) < .00001f )
				normal = V3{ 0, inward, 0 };
			normal = simd_normalize( normal );
			lean += w * normal.x;
			const auto surface = p + normal * ( pad.w + .21f );
			const auto move = last.w > 0.f ? limit( delta, .24f ) : V3{};
			// Sliding over curvature can take the contact outwards while
			// the pad is still supplying tangential work. A normal peel
			// cannot tow the strand into the air.
			// The section normal is shared along the strand. This prevents
			// adjacent followers flipping to opposite faces of a finger.
			const float slip = std::sqrt( move.x * move.x + move.z * move.z );
			travel += w * V3{ move.x, inward * std::max( -.76f * slip, inward * move.y ), move.z };
			seat += w * site;
			skin += w * surface;
			arc += w * material;
			total += w;
		};
		for ( int d = 0; d < 5; ++d ) {
			load( now.finger[d], now.axis[d], before.finger[d], before.axis[d] );
			if ( now.knuckle[d].w > 0.f )
				load( now.knuckle[d], jointSpan( now.finger[d], now.axis[d], now.knuckle[d] ),
					  before.knuckle[d], jointSpan( before.finger[d], before.axis[d], before.knuckle[d] ) );
		}
		if ( total == 0.f ) {
			grip.load = 0;
			grip.lean *= .79f;
			// A strained lock slides out faster. No destination or
			// gesture duration enters the release law.
			const auto pull = simd_distance( points[5], grip.seat );
			grip.pressure = std::max( 0.f, grip.pressure - dt * ( .59f + .24f * pull ) );
			return {};
		}
		const float q = 1.f / total;
		const float pressure = std::min( total * 2.f, 1.f );
		const auto motion = q * pressure * travel;
		grip.lean = std::lerp( grip.lean, pressure * .49f * lean * q, .23f );
		grip.load = std::lerp( grip.load, pressure, .52f );
		grip.pressure = std::lerp( grip.pressure, grip.load, .18f );
		if ( !held ) {
			grip.seat = q * seat;
			grip.arc = std::clamp( q * arc, .8f, Profile::gripLimit );
		}
		grip.seat += motion;
		const auto contact = q * skin;
		auto correction = contact - grip.seat;
		correction.y = inward * std::max( 0.f, inward * correction.y );

		grip.seat += grip.load * limit( .23f * correction, .036f );
		const float reach = simd_distance( points[0], grip.seat ) + .18f;
		grip.arc =
			std::clamp( grip.arc + std::clamp( reach - grip.arc, -.14f, .23f ), .8f, Profile::gripLimit );
		return motion;
	}
};
using TempleMotion = SideLocks<NellGroom::Side>;
} // namespace orra
