#pragma once
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/Temple.h"
#include "Game/Characters/Garments/FibreSweep.hpp"
#include "Game/Characters/Garments/DigitContact.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Characters/Nell/NellGroom.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>

namespace orra {
inline M4 rigidInverse( const M4& m ) {
	const V3 c0 = m.columns[0].xyz, c1 = m.columns[1].xyz, c2 = m.columns[2].xyz, t = m.columns[3].xyz;
	return simd_matrix( V4{ c0.x, c1.x, c2.x, 0.f }, V4{ c0.y, c1.y, c2.y, 0.f }, V4{ c0.z, c1.z, c2.z, 0.f },
						V4{ -simd_dot( c0, t ), -simd_dot( c1, t ), -simd_dot( c2, t ), 1.f } );
}

// Four fingers and the opposable thumb, in skull bind centimetres.
// Measured NH01 distal radii and axes. The nail extends beyond the terminal
// skin ring, so the support centre is a little proximal to its authored tip.
struct TempleHand {
	fibre::Digit fit[5]{};
	unsigned owner{};
	V3 tip[5]{}, joint[5]{}, base[5]{}, root[5]{};
	static TempleHand fromRig( const auto& rig, int side = 0 ) {
		TempleHand hand;
		hand.owner = unsigned( side + 1 );
		const auto local = rigidInverse( rig.bones[2] );
		for ( int d = 0; d < 5; ++d ) {
			const auto site = [&]( int j ) {
				return simd_mul( local, simd_make_float4( rig.digitCm( side, ( d + 1 ) % 5, j ), 1 ) ).xyz;
			};
			const int end = d == 4 ? 2 : 3;
			hand.tip[d] = site( end );
			hand.joint[d] = site( end - 1 );
			hand.base[d] = site( end - 2 );
			hand.root[d] = site( 0 );
			hand.fit[d] = fibre::Digit::sample( local, rig.hands.side[side], side, ( d + 1 ) % 5 );
		}
		return hand;
	}
	nail::Plate plate( unsigned d ) const {
		const auto& f = fit[d];
		const auto marker = nail::marker( owner, d, f.nail );
		if ( !marker.w )
			return {};
		const auto p = nail::plate( d, marker, f.pad, simd_make_float4( joint[d] - f.pad.xyz, -f.radii.z ) );
		if ( !p.bed.start.w )
			throw std::invalid_argument( "Degenerate terminal finger frame" );
		return p;
	}
	// Nearest surface of a fitted pad, nail or phalanx. Use the
	// full taper for admission. The thinnest end alone is not a
	// conservative bound on an oblique proximal link.
	template <class Profile> float proximity( unsigned d ) const {
		const auto shape = Profile::surface();
		const auto& f = fit[d];
		float closest = INFINITY;
		const auto test = [&]( V3 a, V3 b, float radius ) {
			const float margin = radius + shape.padding + shape.padWidth;
			const auto v = b - a;
			const auto norm = std::max( 1.e-8f, simd_length_squared( v ) );
			for ( float side : { -1.f, 1.f } ) {
				if ( std::max( side * a.y, side * b.y ) + margin <= shape.threshold )
					continue;
				const auto start = a - Profile::handCentre * V3{ 1.f, side, 1.f };
				const auto q = start + v * std::clamp( -simd_dot( start, v ) / norm, 0.f, 1.f );
				const float len2 = simd_length_squared( q );
				const float limit = Profile::reach + margin;
				if ( len2 <= limit * limit )
					closest = std::min( closest, std::sqrt( len2 ) - radius );
			}
		};
		const auto knuckle = d == 4 ? f.radii.x : f.radii.y;
		test( f.pad.xyz, joint[d], std::max( f.pad.w, f.radii.z ) );
		test( base[d], joint[d], std::max( knuckle, f.radii.z ) );
		if ( f.nail.w != 0.f ) {
			auto contour = plate( d );
			for ( const auto& part : { contour.bed, contour.rim } )
				test( part.start.xyz, part.start.xyz + part.span.xyz, part.start.w );
		}
		return closest;
	}
	template <class Profile> void describe( TemplePose& out ) const {
		constexpr const auto& radius = Profile::radius;
		const auto shape = Profile::surface();
		for ( int d = 0; d < 5; ++d ) {
			const V3 edge = joint[d] - tip[d];
			const float length = simd_length( edge );
			if ( length < .1f )
				continue;
			auto near = [&]( V3 p, float reach ) {
				const auto origin = Profile::handCentre * V3{ 1.f, std::copysign( 1.f, p.y ), 1.f };
				const float covered = Profile::reach + reach;
				return std::abs( p.y ) + reach > shape.threshold &&
					   simd_distance_squared( p, origin ) <= covered * covered;
			};
			// The tip can turn in toward the centre of the face before
			// the nail edge or the middle phalanx clears the parting.
			const auto& f = fit[d];
			if ( f.fitted() ) {
				if ( !std::isfinite( proximity<Profile>( d ) ) )
					continue;
			} else if ( !near( tip[d], 0.f ) )
				continue;
			auto axis = []( V3 a ) {
				return simd_make_float4( a, 1.f / std::max( .00001f, a.x * a.x + a.z * a.z ) );
			};
			auto p = tip[d] + edge * ( ( radius[d] - Profile::nail ) / length );
			out.finger[d] = simd_make_float4( p, radius[d] );
			out.axis[d] = axis( joint[d] - p );
			if ( fit[d].fitted() ) {
				out.finger[d] = fit[d].pad;
				out.axis[d] = simd_make_float4( joint[d] - fit[d].pad.xyz, -fit[d].radii.z );
				out.knuckle[d] = simd_make_float4( base[d], d == 4 ? fit[d].radii.x : fit[d].radii.y );
				out.nail[d] = nail::marker( owner, d, fit[d].nail );
				continue;
			}
			const auto next = base[d] - joint[d];
			if ( simd_length_squared( next ) > .01f && simd_length_squared( next ) < 20.f ) {
				out.knuckle[d] = simd_make_float4( base[d], radius[d] + Profile::knuckle );
			}
		}
	}
};

#include "Game/Characters/Nell/CrownMotion.inl"

// Minimize squared distance between a material link and the supported
// part of a digit. An oblique crossing can have its closest pair in the
// interior of both links even when all four endpoints are well apart.
inline V2 closestPad( V3 a, V3 b, V3 pad, V3 span ) {
	return fibre::closest( a, b, pad, pad + span );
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
		const bool different = ready && hand.owner && previous.owner && hand.owner != previous.owner;
		bool idle = ready && !cut && !different && input.same( pose );
		if ( idle ) {
			for ( int d = 0; d < 5; ++d )
				idle &= simd_all( hand.tip[d] == previous.tip[d] ) &&
						simd_all( hand.joint[d] == previous.joint[d] ) &&
						simd_all( hand.base[d] == previous.base[d] ) &&
						simd_all( hand.fit[d].pad == previous.fit[d].pad ) &&
						simd_all( hand.fit[d].nail == previous.fit[d].nail ) &&
						simd_all( hand.fit[d].radii == previous.fit[d].radii );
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
		struct TrunkFrame {
			M4 ribs{}, toRibs{};
		};
		const TrunkFrame trunkFrame = [&] {
			TrunkFrame tf{};
			if constexpr ( Precomputed::trunkCount > 0 ) {
				tf.ribs = simd_mul( rigidInverse( head ), chest );
				tf.toRibs = rigidInverse( tf.ribs );
			}
			return tf;
		}();
		(void)trunkFrame;
		const float mass = 1.f + response.base->data.wetMassGain * wet;
		const float invMass = 1.f / mass;
		auto& grips = response.state;
		const auto gravity =
			turn( local, V3{ 0, 0, -physics::gravityCmS2 } ) + V3{ 0, 0, physics::gravityCmS2 * invMass };
		const bool reset = cut || !ready;
		out = {};
		hand.describe<Profile>( out );
		TemplePose old{};
		if ( !reset && !different )
			previous.describe<Profile>( old );
		supports[0].step( out, old, reset, wet, out.support.left, 1.f );
		supports[1].step( out, old, reset, wet, out.support.right, -1.f );
		if ( idle ) {
			for ( const auto& f : out.finger )
				idle &= f.w == 0.f;
			idle &= simd_all( out.support.left.bounds == 0.f ) && simd_all( out.support.right.bounds == 0.f );
		}
		const V3 delta = position - input.origin;
		const auto& pre = precomputed();
		const M4 headT = simd_transpose( head );
		const V3 headPos = head.columns[3].xyz;
		const V3 stones[2] = {
			turn( headT, collar.stone[0].xyz - headPos ),
			turn( headT, collar.stone[1].xyz - headPos ),
		};
		const V3 windCm = 100.f * windMps;
		const float dragScale = Profile::guideDrag * density * invMass;
		const float contactFric =
			std::lerp( response.base->data.contactFriction, response.base->data.wetFriction, wet );
		const float invArchDamp = 1.f / ( 1.f + dt * Profile::archDamping );
		const float baseLooseDamp = 1.f + dt * ( Profile::looseDamping + Profile::waterDamping * wet );
		const V3 down = turn( local, V3{ 0, 0, -1 } );
		bool hasDownQ = false;
		simd_quatf downQ{};
		for ( int g = 0; g < 18; ++g ) {
			if ( !( Profile::required & ( 1u << g ) ) )
				continue;
			const bool arch = g == 6 || g == 7;
			const int last = arch ? 9 : 12;
			const bool left = negativeTemple( g );
			const float side = left ? -1.f : 1.f;
			const V3* rest = &bind[g][0];
			const float* gSpan = pre.span[g];
			const V3* gTan = pre.tangent[g];
			const V3* gAxis = pre.restAxis[g];
			auto& chain = nodes[g];
			auto& grip = grips[g];
			V3 points[13]{};
			V3 prior[13]{};
			V3 contact[13]{};
			const auto stone = stones[!left];
			out.stone[!left] = simd_make_float4( stone, 1 );
			if ( reset )
				grip = {};
			else if ( different ) {
				grip.patch = {};
				grip.load = 0.f;
			}
			const bool hasGrip = !arch && grip.pressure > .0001f;
			V3 gripPivot{};
			if ( hasGrip ) {
				if ( !hasDownQ ) {
					downQ = simd_quaternion( V3{ 0, 0, -1 }, down );
					hasDownQ = true;
				}
				const float a = grip.arc / spacing;
				const int k = int( a );
				gripPivot = rest[k] + ( a - k ) * ( rest[k + 1] - rest[k] );
			}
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
				const auto tangent = gTan[i];
				const auto flow = turn( local, drive - windCm ) + v;
				const int next = std::min( i + 1, last );
				const auto chord = rest[next] - rest[i - 1] + turn( local, chain[next].offset ) - prior[i - 1];
				const auto axis = fibreAxis( chord, tangent );
				const auto cross = flow - simd_dot( flow, axis ) * axis;
				const float w = arch ? .09f : std::min( 1.f, .17f * i );
				const float memory =
					arch ? Profile::archSpring
						 : Profile::tipSpring + ( Profile::rootSpring - Profile::tipSpring ) * ( 1.f - w );
				auto force = w * ( .46f * gravity - .72f * accel - dragScale * simd_length( cross ) * cross ) -
							 ( memory * invMass ) * offset;
				if ( hasGrip ) {
					force *= 1.f - .92f * grip.pressure;
					const float below = i * spacing - grip.arc;
					if ( below > 0.f ) {
						// The lock's dry fall already contains its natural curl
						// and the shoulder. Translate that fall from the pad,
						// adding the change of gravity as the skull tips.
						const auto fall = rest[i] - gripPivot;
						const auto deflect = simd_act( downQ, fall );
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
					arch ? ( v + dt * force ) * invArchDamp : ( v + dt * force ) / ( baseLooseDamp + dt * w );
				points[i] += offset + dt * limit( velocity, 155.f );
			}
			if ( reset )
				continue;
			const V3 drag = !arch ? touch( grip, points, out, old, -side, contactFric ) : V3{};
			if ( grip.load > 0.f ) {
				const float first = grip.arc / spacing;
				for ( int i = 1; i <= last; i++ ) {
					const float along = std::clamp( i - first, 0.f, 5.f );
					// Sliding neighbouring hairs entrain the moving lock.
					const float influence = std::min( 1.f, i / first ) * ( 1.f - .05f * along );
					const auto velocity = points[i] - ( rest[i] + prior[i] );
					points[i] += influence * .67f * ( drag - grip.load * velocity );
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
			const auto tension = [&] {
				fibreTension(
					1, last, rows, [&]( unsigned i ) -> V3& { return points[i]; },
					[&]( unsigned i ) { return i && i <= unsigned( end ) ? 1.f : 0.f; },
					[&]( unsigned i ) { return gSpan[i]; }, [&]( unsigned i ) -> V3 { return gAxis[i]; } );
			};
			for ( int pass = 0; pass < 7; ++pass ) {
				if ( grip.load > 0.f ) {
					for ( unsigned slot = 0; slot < grip.patch.size(); ++slot ) {
						const auto& patch = grip.patch[pass & 1 ? 4 - slot : slot];
						if ( patch.load <= 0.f )
							continue;
						const float a = patch.arc / spacing;
						const int i = int( a );
						const float f = a - i;
						const auto p = ( 1.f - f ) * points[i] + f * points[i + 1];
						const auto pressure = limit( patch.seat - p, .069f );
						const float weight = patch.load * .64f / ( f * f + ( 1.f - f ) * ( 1.f - f ) );
						if ( i > 0 )
							points[i] += weight * ( 1.f - f ) * pressure;
						points[i + 1] += weight * f * pressure;
					}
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
					const auto correction = limit( change, fibreBendRatio * gSpan[i] ) - change;
					if ( i == 1 )
						p += correction;
					else {
						points[i - 1] -= .5f * correction;
						p += .5f * correction;
					}
					V3 ignored{};
					if ( i < last )
						mobileHand( out, p, ignored, -side, shape );
					body( p, side, stone, pre );
					if ( shape.orbital )
						faceSurface( p, ignored, spacing * i, contourWeight( ( 155.25f - p.z ) / 2.5f, 0.f ).x,
									 0.f );
					if constexpr ( Precomputed::trunkCount > 0 ) {
						const float torsoZ =
							trunkFrame.toRibs.columns[0].z * p.x + trunkFrame.toRibs.columns[1].z * p.y +
							trunkFrame.toRibs.columns[2].z * p.z + trunkFrame.toRibs.columns[3].z;
						// The shoulder extent is authored in the rib frame.
						// A raised or inverted torso can be above its bind Z.
						if ( torsoZ < Profile::shoulder ) {
							auto torso = simd_mul( trunkFrame.toRibs, simd_make_float4( p, 1 ) ).xyz;
							const auto before = torso;
							for ( size_t k = 0; k < Precomputed::trunkCount; ++k ) {
								const auto& shell = Profile::trunk[k];
								if ( !shell.side || side == shell.side )
									repelInvR2( torso, shell.center, pre.trunkInvR2[k] );
							}
							p += turn( trunkFrame.ribs, torso - before );
						}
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
				const auto from = gTan[1];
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
		add( previous.owner );
		for ( const auto& f : previous.fit ) {
			point( f.pad.xyz );
			add( f.pad.w );
			point( f.nail.xyz );
			add( f.nail.w );
			point( f.radii );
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
			for ( const auto& p : g.patch ) {
				add( p.load );
				add( p.arc );
				point( p.seat );
				point( p.normal );
			}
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
	struct Patch {
		V3 seat{}, normal{};
		float load{}, arc{};
	};
	struct Grip {
		std::array<Patch, 5> patch{};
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

	struct Precomputed {
		static constexpr size_t headCount = std::size( Profile::head );
		static constexpr size_t trunkCount = std::size( Profile::trunk );
		float span[18][13]{};
		V3 tangent[18][13]{};
		V3 restAxis[18][13]{};
		V3 headInvR2[headCount ? headCount : 1]{};
		V3 trunkInvR2[trunkCount ? trunkCount : 1]{};
		V3 gemInvR2{};
		Precomputed() {
			for ( int g = 0; g < 18; ++g ) {
				if ( !( Profile::required & ( 1u << g ) ) )
					continue;
				const bool arch = g == 6 || g == 7;
				const int last = arch ? 9 : 12;
				const V3* rest = &bind[g][0];
				for ( int i = 1; i <= last; ++i ) {
					const V3 d = rest[i] - rest[i - 1];
					const float s = simd_length( d );
					span[g][i] = s;
					tangent[g][i] = simd_normalize( d );
					restAxis[g][i] = d / s;
				}
			}
			if constexpr ( headCount > 0 ) {
				for ( size_t k = 0; k < headCount; ++k ) {
					const V3 r = Profile::head[k].radii;
					headInvR2[k] = 1.f / ( r * r );
				}
			}
			if constexpr ( trunkCount > 0 ) {
				for ( size_t k = 0; k < trunkCount; ++k ) {
					const V3 r = Profile::trunk[k].radii;
					trunkInvR2[k] = 1.f / ( r * r );
				}
			}
			if ( Profile::gem.x > 0.f )
				gemInvR2 = 1.f / ( Profile::gem * Profile::gem );
		}
	};
	static const Precomputed& precomputed() {
		static const Precomputed data;
		return data;
	}

	static bool finite( V3 p ) { return std::isfinite( simd_length_squared( p ) ); }
	static V3 turn( const M4& m, V3 v ) { return simd_mul( m, simd_make_float4( v, 0.f ) ).xyz; }
	static V3 limit( V3 v, float maximum ) {
		const float d = simd_length_squared( v );
		return d > maximum * maximum ? v * ( maximum / std::sqrt( d ) ) : v;
	}
	static void repelInvR2( V3& p, V3 c, V3 invR2 ) {
		const auto d = p - c;
		const auto normal = d * invR2;
		const float length = simd_dot( d, normal );
		if ( length < 1.f )
			p +=
				limit( normal * ( .5f * ( 1.f - length ) / std::max( .00001f, simd_length_squared( normal ) ) ),
					   .15f );
	}
	static void body( V3& p, float side, V3 stone, const Precomputed& pre ) {
		if ( Profile::surface().orbital ) {
			V3 slope{};
			pressScalp( p, slope, 1.f, 0.f, .101f );
		}
		if constexpr ( Precomputed::headCount > 0 ) {
			for ( size_t k = 0; k < Precomputed::headCount; ++k ) {
				const auto& shell = Profile::head[k];
				if ( !shell.side || shell.side == side )
					repelInvR2( p, shell.center * V3{ 1.f, side, 1.f }, pre.headInvR2[k] );
			}
		}
		if ( Profile::gem.x > 0.f )
			repelInvR2( p, stone, pre.gemInvR2 );
	}
	// Each pad retains the material coordinate it met. Two adjacent
	// fingers can act at different heights, on opposite sides, and release
	// on different steps. Friction can carry material only under compression.
	static V3 touch( Grip& grip, const V3* points, const TemplePose& now, const TemplePose& before,
					 float inward, float friction ) {
		V3 drag{};
		float total = 0.f, strength = 0.f, normalX = 0.f;
		const auto shape = Profile::surface();
		const auto coordinate = [&]( float arc ) {
			const float a = arc / spacing;
			const int i = int( a );
			return points[i] + ( a - i ) * ( points[i + 1] - points[i] );
		};
		for ( unsigned d = 0; d < 5; d++ ) {
			auto& patch = grip.patch[d];
			const bool held = patch.load > 0.f;
			const auto current = now.finger[d], last = before.finger[d];
			const auto plate = nail::plate( d, now.nail[d], current, now.axis[d] );
			if ( !current.w ||
				 ( fingerReach( current, now.axis[d], inward ) <= shape.threshold &&
				   ( !now.knuckle[d].w ||
					 fingerReach( now.knuckle[d], jointSpan( current, now.axis[d], now.knuckle[d] ), inward ) <=
						 shape.threshold ) &&
				   ( !plate.bed.start.w ||
					 ( fingerReach( plate.bed.start, plate.bed.span, inward ) <= shape.threshold &&
					   fingerReach( plate.rim.start, plate.rim.span, inward ) <= shape.threshold ) ) ) ) {
				patch = {};
				continue;
			}
			struct Meeting {
				float gap, arc;
				V3 normal, centre, travel, site;
				float radius;
			} best{ 100.f, 0, {}, {}, {}, {}, 0 };
			const auto section = [&]( V4 pad, V4 span, V4 prior, V4 prev ) {
				if ( pad.w <= 0.f )
					return;
				auto pair = [&]( V3 q, float along, float material ) {
					const auto centre = pad.xyz + along * span.xyz;
					const auto travel = prior.w > 0 ? centre - prior.xyz - along * prev.xyz : V3{};
					if ( simd_length_squared( travel ) > 2.25f )
						return;
					const auto off = q - centre;
					const float len = simd_length( off );
					const float radius = span.w < 0.f ? std::lerp( pad.w, -span.w, along ) : pad.w;
					const float gap = len - radius;
					if ( gap >= best.gap )
						return;
					V3 normal = len > 1.e-5f ? off / len : V3{ 0, inward, 0 };
					best = { gap, material, normal, centre, travel, q, radius };
				};
				if ( held ) {
					const auto q = patch.seat;
					const auto u = hairClamp( simd_dot( q - pad.xyz, span.xyz ) /
											  std::max( .00001f, simd_length_squared( span.xyz ) ) );
					pair( q, u, patch.arc );
				} else
					for ( int i = 1; i <= 11; ++i ) {
						const auto a = points[i - 1], b = points[i];
						const auto uv = closestPad( a, b, pad.xyz, span.xyz );
						pair( a + uv.x * ( b - a ), uv.y, spacing * ( i - 1 + uv.x ) );
					}
			};
			section( current, now.axis[d], last, before.axis[d] );
			if ( plate.bed.start.w > 0.f ) {
				const auto oldPlate = nail::plate( d, before.nail[d], last, before.axis[d] );
				section( plate.bed.start, plate.bed.span, oldPlate.bed.start, oldPlate.bed.span );
				section( plate.rim.start, plate.rim.span, oldPlate.rim.start, oldPlate.rim.span );
			}
			section( now.knuckle[d], jointSpan( current, now.axis[d], now.knuckle[d] ), before.knuckle[d],
					 jointSpan( last, before.axis[d], before.knuckle[d] ) );
			const float depth = ( held ? Profile::releaseDepth : Profile::seatDepth ) - best.gap;
			// Only an overlapping bundle carries pressure. A fast retreat
			// through the normal releases even when shear is still stored.
			if ( depth <= 0.f ||
				 ( held && simd_dot( best.normal, best.travel ) < -.085f && best.gap > .065f ) ) {
				patch = {};
				continue;
			}
			if ( !held ) {
				patch.arc = std::clamp( best.arc, .8f, Profile::gripLimit );
				patch.seat = best.site;
				patch.normal = best.normal;
			}
			float f = hairClamp( depth / .46f );
			float load = std::min( 1.f, 2.f * f * f * ( 3.f - 2.f * f ) );
			patch.load = std::lerp( patch.load, load, .52f );
			// Keep the side of entry when a thin link would cross the axis
			// in one interval. Roll the normal around the cylinder as it slides.
			const auto n = patch.normal + limit( best.normal - patch.normal, .21f );
			if ( simd_length_squared( n ) > .01f )
				patch.normal = simd_normalize( n );
			const auto v = limit( best.travel, .24f );
			const float closing = simd_dot( v, patch.normal );
			const auto shear = v - patch.normal * closing;
			// The contact cone acts on relative slip. On an already
			// supported lock do not remove its incoming tangential travel.
			const auto q = coordinate( patch.arc );
			const auto lag = q - patch.seat;
			const float compression = std::max( 0.f, depth + closing );
			const auto drift = lag - patch.normal * simd_dot( lag, patch.normal );
			const auto carry = limit( shear + .22f * drift, friction * compression * 2.1f );
			const auto step = patch.load * ( carry + patch.normal * closing );
			patch.seat += step;
			const float bury = best.radius + .08f - simd_dot( patch.seat - best.centre, patch.normal );
			patch.seat += patch.normal * std::clamp( .31f * bury, 0.f, .046f );
			const float reach = simd_distance( points[0], patch.seat ) + .18f;
			// The material coordinate only slips toward the tail when
			// the thread between root and pad has run out of length.
			const float feed = std::clamp( reach + .48f - patch.arc, 0.f, .24f );
			patch.arc = std::clamp( patch.arc + feed, .8f, Profile::gripLimit );
			const auto slip = coordinate( patch.arc ) - patch.seat;
			patch.seat += limit( slip, .028f ) * ( 1.f - load );
			if ( simd_length_squared( slip ) > 2.25f ) {
				patch = {};
				continue;
			}
			total += patch.load;
			strength = std::max( strength, patch.load );
			normalX += patch.load * patch.normal.x;
			drag += patch.load * step;
		}
		grip.load = strength;
		if ( total <= 0.f ) {
			grip.lean *= .79f;
			const auto pull = simd_distance( points[5], grip.seat );
			grip.pressure = std::max( 0.f, grip.pressure - dt * ( .59f + .24f * pull ) );
			return {};
		}
		// The free length below the lowest support keeps its own
		// momentum and gravitational sag after the last finger peels.
		const Patch* low = nullptr;
		for ( const auto& p : grip.patch )
			if ( p.load > 0.f && ( !low || p.arc > low->arc ) )
				low = &p;
		if ( low ) {
			grip.arc = low->arc;
			grip.seat = low->seat;
		}
		grip.pressure = std::lerp( grip.pressure, grip.load, .18f );
		grip.lean = std::lerp( grip.lean, .49f * normalX / total, .23f );
		return drag / total;
	}
};
using TempleMotion = SideLocks<NellGroom::Side>;
} // namespace orra
