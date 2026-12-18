#pragma once
#include "Game/Characters/Nell/AxialSurface.h"
#include "Game/Characters/Garments/ClothSurface.h"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/SettingStudy.hpp"
#include "Game/Characters/Garments/StockFit.hpp"
#include "Game/Physics/LoopContact.hpp"
#include "Game/Characters/Garments/ArmVolumes.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <span>
#include <stdexcept>

namespace orra {
// Coordinates inside the integrator are world oriented, relative to
// Nell's root. Root travel enters once, as a difference of successive
// samples, never as a large origin in the link-length constraints.
struct Jewellery {
	using Study = SettingStudy;
	static constexpr float dt = SimulationTick;
	static constexpr int steps = 4;
	static constexpr float h = dt / steps;
	std::shared_ptr<const Study> study;
	struct Moving {
		V3 last{}, speed{}, acceleration{};
		V3 shift{}, velocity{};
		V4 spin{ 0, 0, 0, 1 };
		V3 omega{};
		float roll = 0, rate = 0;
	};
	struct Guide {
		V3 centre{}, backing{}, normal{}, gravity{};
		simd_quatf rotation;
	};
	Moving motion[140]{};
	V3 position{};
	bool ready = false;
	std::array<V3, Study::crestCount> crest{};
	std::span<const V3> lace() const {
		if ( !study )
			return {};
		return crest;
	}
	static float smooth( float a, float b, float z ) {
		float t = std::clamp( ( z - a ) / ( b - a ), 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	}
	static V3 unit( V3 v, V3 atRest ) {
		float d = simd_length_squared( v );
		return d > 1.e-10f ? v / std::sqrt( d ) : atRest;
	}
	static V3 bound( V3 v, float limit ) {
		float d = simd_length_squared( v );
		return d > limit * limit ? v * ( limit / std::sqrt( d ) ) : v;
	}
	static V3 point( const M4& m, V3 p ) { return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz; }
	static void store( Setting& result, simd_quatf q, V3 p, V3 bind ) {
		result.q = simd_normalize( q ).vector;
		result.offset = simd_make_float4( p - settingTurn( result.q, bind ), 0.f );
		if ( !std::isfinite( simd_length_squared( result.offset ) ) )
			throw std::runtime_error( "Invalid Nell setting" );
	}
	// Evaluate panel, tissue and shoulder exactly as the submitted surface.
	// The skirt uses a separate chart in the pelvis frame.
	V3 station( const Rig& r, const Study::Station& s, float key ) const {
		V3 p = s.p;
		if ( s.part == 7 )
			return point( r.bones[0], clothSurface( r.skirt, p ).cm );
		const V3 authored = point( r.transport[1], p + study->takes[size_t( s.take )].at( key ) );
		if ( r.yokeWeight >= 1.f )
			return authored;
		const auto frame = AxialSurface::frame( r.bones, p );
		const auto carried = point( frame, AxialSurface::local( p, r.muscles, r.breath ) );
		return carried + r.yokeWeight * ( authored - carried );
	}

	// Fixed pins have zero inverse mass. Linearize all distance
	// constraints in a swag together. The two nonzero incident columns
	// make J W J^T tridiagonal. Solving across the full path carries a
	// jerk at either pin through the chain within the same small step.
	void lengths( Study::Span r, V3* p, float compliance ) const {
		const int n = r.last - r.first;
		V3 axis[44];
		float upper[44], rhs[44];
		for ( int k = 0; k < n; ++k ) {
			int i = r.first + k;
			auto d = p[i + 1] - p[i];
			auto distance = std::max( .0001f, simd_length( d ) );
			axis[k] = d / distance;
			const float left = k ? -simd_dot( axis[k - 1], axis[k] ) : 0.f;
			const float diagonal = ( k == 0 || k == n - 1 ? 1.f : 2.f ) + compliance;
			float value = study->mount[i].pitch - distance;
			const float lead = diagonal - ( k ? left * upper[k - 1] : 0.f );
			if ( k )
				value -= left * rhs[k - 1];
			rhs[k] = value / lead;
			if ( k + 1 < n ) {
				V3 after = unit( p[i + 2] - p[i + 1], axis[k] );
				upper[k] = -simd_dot( axis[k], after ) / lead;
			}
		}
		for ( int k = n - 2; k >= 0; --k )
			rhs[k] -= upper[k] * rhs[k + 1];
		for ( int k = 1; k < n; ++k )
			p[r.first + k] += bound( axis[k - 1] * rhs[k - 1] - axis[k] * rhs[k], .45f );
	}
	void hipContact( V3* p ) const {
		// Keep the two swags apart. Their first and last loops are
		// deliberately threaded through the same two mounting rings.
		for ( int i = 58; i <= 88; ++i )
			for ( int j = 93; j <= 132; ++j ) {
				const auto d = p[i] - p[j];
				float dd = simd_length_squared( d );
				if ( dd >= .64f )
					continue;
				const auto rest = study->mount[i].bind.p - study->mount[j].bind.p;
				const float gap = std::min( .8f, .94f * simd_length( rest ) );
				if ( dd >= gap * gap )
					continue;
				auto correction = .5f * ( gap - std::sqrt( dd ) ) * unit( d, simd_normalize( rest ) );
				p[i] += correction;
				p[j] -= correction;
			}
	}
	static simd_quatf rollBy( V3 axis ) {
		float a = simd_length( axis );
		return a > .000001f ? simd_quaternion( a, axis / a ) : simd_quaternion( V4{ 0, 0, 0, 1 } );
	}
	// Recover the frame from the route and the original plane, then
	// integrate rotation in the same substep as cloth contact. This
	// gives the rim used by the constraint and by the renderer a single
	// state. The rate ceiling is a stop in the eyelet, in radians/s.
	void orient( int i, Study::Span r, const V3* p, const Guide& a, simd_quatf inverse, bool cut ) {
		auto& s = motion[i];
		auto& m = study->mount[i];
		const bool upper = r.first < 56;
		auto rest = simd_act( a.rotation, m.tangent );
		auto tangent = unit( p[std::min( i + 1, r.last )] - p[std::max( i - 1, r.first )], rest );
		auto axis = simd_cross( rest, tangent );
		const float angle = std::min( 1.24f, atan2f( simd_length( axis ), simd_dot( rest, tangent ) ) );
		auto bend = rollBy( angle * unit( axis, V3{} ) );
		const float arm = std::clamp( m.thickness, .1f, .75f );
		const float torque =
			simd_dot( simd_cross( a.normal, a.gravity - s.acceleration ), tangent ) * ( .08f + .1f * arm );
		s.rate += h * ( torque - ( upper ? 874.f : 529.f ) * s.roll - ( upper ? 21.f : 16.f ) * s.rate );
		s.roll = std::clamp( s.roll + h * s.rate, -.27f, .27f );
		auto twist = simd_quaternion( s.roll, tangent );
		auto target = simd_normalize( simd_mul( inverse, simd_mul( twist, simd_mul( bend, a.rotation ) ) ) );
		if ( cut ) {
			s.spin = target.vector;
			s.omega = V3{};
			return;
		}
		auto old = simd_quaternion( s.spin );
		auto error = simd_mul( target, simd_conjugate( old ) ).vector;
		if ( error.w < 0.f )
			error = -error;
		const float w = upper ? 215.f : 179.f;
		const auto angleError = 2.f * error.xyz;
		s.omega = bound( ( s.omega + h * w * w * angleError ) / ( 1.f + 1.78f * w * h + h * h * w * w ),
						 upper ? 26.f : 22.f );
		s.spin = simd_normalize( simd_mul( rollBy( h * s.omega ), old ) ).vector;
	}
	// A loop is very far from spherical. A centre can clear the skirt
	// while the rim turns through a pleat. Transform the support plane
	// into the loop's frame once and test the 44 actual points.
	float under( int i, V3 normal ) const {
		const auto direction = simd_act( simd_conjugate( simd_quaternion( motion[i].spin ) ), normal );
		float depth = 0.f;
		for ( auto p : study->rim[i] )
			depth = std::max( depth, simd_dot( direction, p ) );
		return depth;
	}

	void step( Rig& rig, unsigned tick, bool cut ) {
		if ( !study )
			return; // Isolated skeleton tests do not load a character.
		const bool reset = !ready || cut;
		const float key = listeningKey( tick );
		auto offset = [&]( const Study::Station& s ) { return rig.clothOffsetCm( s.part, s.material, s.p ); };
		for ( int i = 0; i < Study::crestCount; ++i ) {
			const auto& s = study->crest[i];
			crest[i] = station( rig, s, key ) + offset( s );
		}
		auto heading = simd_quaternion( rig.yaw, V3{ 0, 0, 1 } );
		auto inverse = simd_conjugate( heading );
		auto carry = [&]( V3 p ) { return simd_act( heading, p ); };
		auto toBody = [&]( V3 p ) { return simd_act( inverse, p ); };
		auto spin = [&]( int bone ) {
			return simd_normalize( simd_mul( heading, simd_quaternion( rig.bones[bone] ) ) );
		};
		const simd_quatf up = spin( 1 ), low = spin( 0 );
		Guide g[140];
		V3 p[135], prior[135], source[135];
		float limit[135];
		// The current cloth-backed guide and upper leg bearing share
		// one integration, motion history and final rigid transform.
		const StockFit::Surface knit( *study->stock, rig, rig.clothField() );
		const physics::LoopContact<armvolume::Hand::capacity> sleeves( armvolume::sample( rig ) );
		const V3 gravity = { 0, 0, -physics::gravityCmS2 };
		for ( int i = 0; i < 140; ++i ) {
			auto& a = g[i];
			const auto& m = study->mount[i];
			const bool chest = m.bind.part == 3;
			a.rotation = chest ? up : low;
			// Ring interpolation and sampling the chart do not commute.
			// Match the displacement of the actual backing triangle.
			V3 extra{}, surface{};
			if ( chest ) {
				extra = offset( m.ground );
				surface = station( rig, m.ground, key );
			} else {
				for ( int k = 0; k < 3; ++k ) {
					auto corner = m.ground;
					corner.p = m.backing[k];
					extra += float( m.weight[k] ) * offset( corner );
					surface += float( m.weight[k] ) * station( rig, corner, key );
				}
			}
			a.centre = carry( station( rig, m.bind, key ) + extra );
			a.backing = carry( surface + extra );
			a.normal = simd_act( a.rotation, m.outward );
			// ORR2 is already dressed and hanging in gravity. Remove the
			// load balanced by tension at bind, then apply the change
			// in gravity as the chest inclines or the hip rises.
			a.gravity = gravity - simd_act( a.rotation, gravity );
			auto& s = motion[i];
			if ( reset )
				s = {};
			else {
				const auto speed = bound( ( a.centre - s.last + ( rig.position - position ) ) / dt, 1500.f );
				auto force = bound( ( speed - s.speed ) / dt, chest ? 3680.f : 4280.f );
				s.acceleration += .42f * ( force - s.acceleration );
				s.speed = speed;
			}
			s.last = a.centre;
			if ( i >= 135 ) {
				// Only the clasp hangs on its short finding. The four
				// side buttons remain seated in their moving sockets.
				if ( i == 137 ) {
					const auto lever = a.centre - a.backing;
					auto torque = .21f * simd_cross( lever, a.gravity - s.acceleration );
					for ( int t = 0; t < steps; ++t ) {
						s.velocity += h * ( torque - 1320.f * s.shift - 21.f * s.velocity );
						s.shift = bound( s.shift + h * s.velocity, .24f );
					}
					auto turn = rollBy( s.shift );
					a.centre = a.backing + simd_act( turn, lever );
					a.rotation = simd_mul( turn, a.rotation );
				}
				store( rig.settings.item[i], simd_mul( inverse, a.rotation ), toBody( a.centre ), m.bind.p );
			}
		}
		for ( auto r : Study::route ) {
			for ( int i = r.first; i <= r.last; ++i ) {
				auto& a = g[i];
				const auto& m = study->mount[i];
				auto& s = motion[i];
				if ( i == r.first || i == r.last ) {
					// Both end links share each moving eyelet exactly.
					auto pin = i == r.first ? r.from : r.to;
					a.centre = carry( settingPoint( rig.settings.item[pin], m.bind.p ) );
				}
				p[i] = a.centre + s.shift;
			}
		}

		// The links are brass, with friction at the eyelets and a
		// smaller quadratic air term. The chest carries shorter loops.
		// The long low chain can travel further before the lining catches.
		for ( int t = 0; t < steps; ++t ) {
			for ( auto r : Study::route ) {
				bool upper = r.first < 56;
				const float stiffness = upper ? 485.f : ( r.first == 56 ? 229.f : 163.f );
				const float drag = upper ? 13.2f : ( r.first == 56 ? 8.8f : 7.6f );
				for ( int i = r.first; i <= r.last; ++i )
					source[i] = p[i] - g[i].centre;
				for ( int i = r.first + 1; i < r.last; ++i ) {
					auto& a = g[i];
					auto& s = motion[i];
					prior[i] = p[i];
					auto flow = s.speed + s.velocity;
					auto delta = source[i - 1] + source[i + 1] - 2.f * source[i];
					// A restoring bending moment only where adjacent
					// displacements disagree. Distinct bend and drag for
					// fine and heavy links. There is no periodic drive.
					auto force = a.gravity - s.acceleration - stiffness * source[i] +
								 ( upper ? 1150.f : 685.f ) * delta - drag * s.velocity -
								 ( upper ? .00052f : .00034f ) * simd_length( flow ) * flow;
					s.velocity = bound( s.velocity + h * force, upper ? 106.f : 167.f );
					p[i] += h * s.velocity;
				}
			}
			for ( auto r : Study::route ) {
				// Contact friction in the interlocked loops limits sharp
				// alternating folds. Evaluate both neighbours from one
				// snapshot to keep equal end conditions.
				for ( int i = r.first; i <= r.last; ++i )
					source[i] = p[i] - g[i].centre;
				for ( int i = r.first + 1; i < r.last; ++i )
					p[i] += .022f * ( source[i - 1] + source[i + 1] - 2.f * source[i] );
				for ( int i = r.first; i <= r.last; ++i ) {
					orient( i, r, p, g[i], inverse, reset && t == 0 );
					if ( i == r.first || i == r.last )
						continue;
					limit[i] = under( i, toBody( g[i].normal ) ) + ( r.first < 56 ? .025f : .038f );
				}
			}
			// Reuse the nearest finite leg facet through the three joint
			// projections. Refit next substep after the links turn.
			struct Support {
				V3 normal;
				float plane;
			};
			Support contact[135]{}, outside[135]{};
			// Fit the changing rim after angular response. Reuse the plane
			// only within this substep. End links and mounts are immovable.
			for ( auto r : Study::route ) {
				const bool upper = r.first < 56;
				for ( int i = r.first + 1; i < r.last; ++i ) {
					const auto pressure = sleeves.pressure( toBody( p[i] ), simd_quaternion( motion[i].spin ),
															study->rim[i], study->mount[i].radiusCm,
															-toBody( g[i].normal ), upper ? .025f : .038f );
					if ( pressure.engaged() ) {
						const V3 axis = carry( pressure.axis );
						outside[i] = { axis, simd_dot( p[i], axis ) + pressure.depth };
					}
				}
			}
			for ( int pass = 0; pass < 3; ++pass ) {
				for ( auto r : Study::route ) {
					const bool upper = r.first < 56;
					// Let both neighbouring loops carry the reaction before
					// enforcing pitch. Keep the existing hard backing and skin
					// projections last. No motion propagates into a fixed stud.
					const float permitted = h * ( upper ? 106.f : 167.f ) / 3.f;
					for ( int i = r.first + 1; i < r.last; ++i ) {
						const auto& arm = outside[i];
						if ( simd_length_squared( arm.normal ) < .5f )
							continue;
						const auto& guide = g[i];
						const float room = simd_dot( p[i] - guide.backing, guide.normal ) - limit[i];
						const float approach = arm.plane - simd_dot( p[i], arm.normal );
						p[i] += physics::LoopContact<armvolume::Hand::capacity>::travel(
							arm.normal, approach, guide.normal, room, permitted );
					}
					lengths( r, p, upper ? .0045f : .0032f );
					for ( int i = r.first + 1; i < r.last; ++i ) {
						auto& a = g[i];
						const int depth = std::min( i - r.first, r.last - i );
						const float travel =
							std::min( upper ? 1.82f : 3.35f, float( depth ) * ( upper ? .46f : .76f ) );
						p[i] = a.centre + bound( p[i] - a.centre, travel );
						const float depthInto = limit[i] - simd_dot( p[i] - a.backing, a.normal );
						if ( depthInto > 0.f )
							p[i] += depthInto * a.normal;
						if ( upper )
							continue;
						auto& body = contact[i];
						if ( !pass ) {
							const auto& m = study->mount[i];
							const auto hit = knit.nearest( toBody( p[i] ), 2.f * m.pitch );
							if ( hit.found() ) {
								body.normal = carry( hit.normal );
								body.plane = simd_dot( hit.point, hit.normal ) + under( i, hit.normal ) + .038f;
							}
						}
						if ( simd_length_squared( body.normal ) > .5f ) {
							const float gap = std::max( 0.f, -depthInto );
							const float push = body.plane - simd_dot( p[i], body.normal );
							p[i] += physics::FacetContact::separate( body.normal, push, a.normal, gap, travel );
						}
					}
				}
				if ( pass < 2 )
					hipContact( p );
			}
			for ( auto r : Study::route ) {
				for ( int i = r.first + 1; i < r.last; ++i ) {
					auto& a = g[i];
					auto& s = motion[i];
					s.velocity = bound( ( p[i] - prior[i] ) / h, r.first < 56 ? 106.f : 167.f );
					const auto gap = simd_dot( p[i] - a.backing, a.normal ) - limit[i];
					if ( gap <= .001f ) {
						const auto vn = simd_dot( s.velocity, a.normal );
						const auto vt = s.velocity - vn * a.normal;
						const float slide = study->mount[i].ground.material == 4 ? .924f : .955f;
						s.velocity = slide * vt + std::max( 0.f, vn ) * a.normal;
					}
				}
			}
			for ( auto r : Study::route ) {
				for ( int i = r.first; i <= r.last; ++i )
					source[i] = motion[i].velocity;
				for ( int i = r.first + 1; i < r.last; ++i )
					motion[i].velocity += .12f * ( source[i - 1] + source[i + 1] - 2.f * source[i] );
				// Remove only closing velocity at a touching rim, after
				// neighbor exchange. Free links keep all original motion.
				for ( int i = r.first + 1; i < r.last; ++i ) {
					const auto& body = contact[i];
					if ( simd_length_squared( body.normal ) < .5f ||
						 simd_dot( p[i], body.normal ) > body.plane + .001f )
						continue;
					auto& v = motion[i].velocity;
					const float vn = simd_dot( v, body.normal );
					if ( vn < 0.f )
						v -= vn * body.normal;
				}
			}
		}
		for ( int i = 0; i < 135; ++i ) {
			auto& s = motion[i];
			s.shift = p[i] - g[i].centre;
			store( rig.settings.item[i], simd_quaternion( s.spin ), toBody( p[i] ), study->mount[i].bind.p );
		}
		position = rig.position;
		ready = true;
	}
	void visit( const auto& add ) const {
		auto vector = [&]( V3 a ) {
			add( float( a.x ) );
			add( float( a.y ) );
			add( float( a.z ) );
		};
		add( ready );
		if ( !ready )
			return;
		vector( position );
		for ( const auto& s : motion ) {
			vector( s.last );
			vector( s.speed );
			vector( s.acceleration );
			vector( s.shift );
			vector( s.velocity );
			vector( s.spin.xyz );
			add( float( s.spin.w ) );
			vector( s.omega );
			add( s.roll );
			add( s.rate );
		}
	}
};
} // namespace orra
