#pragma once
#include "Game/Physics/Aerosol.hpp"
#include "Game/Physics/Gust.h"
#include "Game/Physics/Fall.hpp"
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/FlightThermal.hpp"
#include <utility>
#include <type_traits>
#include "Game/Physics/RainImpact.hpp"
#include "Game/Graphs/Generated/EmissionYield.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <vector>
#include "Game/Physics/Shelter.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/StreetFace.hpp"
#include "Game/Physics/Transfer.hpp"
#include "Game/City/Exposure.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace orra::physics {
struct Particle {
	uint64_t id = 0;
	// The cargo ticket retains the exact chemical and thermal identity.
	// These cached launch values fit in the original SIMD alignment gaps.
	float liquidDensityKgM3{}, temperatureK{};
	V3 positionCm{}, velocityMps{}, angularRadS{};
	V4 rotation = identity;
	float radiusCm = 0, age = 0, lifetime = 0;
	Material material{};
	float start = 0, aspect = 1;
	bool precipitation = false;
	// Condensed pigment or a chip that came to rest on static scenery.
	bool deposited = false;
	// Dense index in this batch. A live ticket owns exactly one lane.
	// This ephemeral assignment never participates in identity or replay.
	uint16_t heatLane{};
	float tensionNm{};
	water::Cargo cargo{};
	float massKg() const {
		return cargo.id ? float( cargo.kg ) : sphereKg( radiusCm, substance( material ).densityKgM3 );
	}
	// Dilated optical footprints never change inertia. Close the rain
	// volume ledger with the population sampled by this trajectory.
	double liquidM3() const {
		if ( material == Material::Water || ( precipitation && material == Material::Spray ) )
			return massKg() * ( precipitation ? double( fall::multiplicity ) : 1. ) /
				   substance( material ).densityKgM3;
		return 0.;
	}
};
class Particles {
public:
	// Keep enough slots for 512 solids beside a 17-bit packed stream.
	// Only active trajectories are constructed or copied in a snapshot.
	static constexpr unsigned maximum = ( 1u << 17 ) - maxBodies - 256;
	std::span<const Particle> active() const { return { items.data(), size }; }
	unsigned denied() const { return overflows; }
	unsigned impacts() const { return solidContacts; }
	unsigned immersed() const { return liquidContacts; }
	struct RainBalance {
		double admittedM3 = 0, retainedM3 = 0, deliveredM3 = 0, lostM3 = 0;
		uint64_t splashed = 0;
	};
	const RainBalance& rainBalance() const { return rainfall; }
	// Accept only after reserving a trajectory. The fluid owner keeps the
	// water and work when this pool is full. A flight carries its mass even
	// when the source reach subsequently streams out.
	water::Admission admit( const water::Splash& e ) {
		if ( !( e.cargo.id && e.cargo.kg > 0 && e.cargo.kg < 1.e6 && e.reach && e.radiusCm > 0 &&
				e.parcel.valid() && e.reach == e.parcel.source &&
				e.cargo.kg == water::dropKg( e.radiusCm, e.parcel.densityKgM3 ) && e.radiusCm < 1.e4f &&
				e.start >= 0 && e.start <= 1 && simd_length_squared( e.positionCm ) < 1.e14f &&
				simd_length_squared( e.velocityMps ) <= 1.e8f ) )
			throw std::domain_error( "Bad water release" );
		if ( flying == water::maxFlights )
			return water::Admission::Denied;
		auto* q = newParticle( Material::Spray );
		if ( !q )
			return water::Admission::Denied;
		q->positionCm = e.positionCm;
		q->velocityMps = e.velocityMps;
		q->start = e.start;
		q->radiusCm = e.radiusCm;
		q->cargo = e.cargo;
		q->heatLane = uint16_t( flying++ );
		q->liquidDensityKgM3 = e.parcel.densityKgM3;
		q->temperatureK = float( e.parcel.temperatureK );
		q->tensionNm = e.parcel.tensionNm;
		q->lifetime = life( Material::Spray );
		return water::Admission::Accepted;
	}
	uint64_t births() const { return sequence; }
	void shift( V3 delta ) {
		for ( unsigned i = 0; i < size; ++i )
			items[i].positionCm += delta;
	}
	void receive( Registry& entities, const impact::Events& events, V3 origin, bool delayed ) {
		for ( const auto& e : events ) {
			if ( e.response.debris == impact::Debris::None || !e.response.effective() )
				continue;
			const auto target = entities.resolve( e.hit.recipient );
			const auto plan = target.send( Transfer::from( e, delayed ) );
			const auto result = plan.run( Context<TransferSpace>{ entities, { origin } } );
			if ( !result ) {
				const auto* cause = std::get_if<TransferFault>( &result.error() );
				if ( cause && *cause == TransferFault::Repeated )
					continue;
				throw std::logic_error( "Unbound physical contact recipient" );
			}
			if ( !consume( entities, target, result.value() ) )
				throw std::logic_error( "Stale physical transfer" );
			emit( result.value().release );
		}
	}
	// A fracture can use its post-separation work to choose the population,
	// yet reserve a smaller, explicit share for the velocities of the fines.
	void emit( const Emission& source, float maximumWorkJ = std::numeric_limits<float>::max() ) {
		if ( !( maximumWorkJ >= 0.f && std::isfinite( maximumWorkJ ) ) )
			throw std::invalid_argument( "Invalid particle work limit" );
		const auto& [seed, m, p, n, v, e, span, f] = source;
		if ( !( m > Material::None && m < Material::Count && e >= 0.f && e <= 1.e14f && span >= 0.f &&
				span <= 1.e4f && f >= 0.f && f <= 1.f && simd_length_squared( p ) < 1.e14f &&
				simd_length_squared( v ) <= 1.e8f && std::abs( simd_length_squared( n ) - 1.f ) < .002f ) )
			throw std::invalid_argument( "Invalid particle source" );
		if ( e < .000002f || maximumWorkJ == 0.f )
			return;
		Stream rng{ seed };
		const V3 tangent =
			simd_normalize( simd_cross( n, std::abs( n.z ) > .82f ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 } ) );
		const V3 bitangent = simd_cross( n, tangent );
		const V3 slip = v - n * simd_dot( v, n );
		const auto flow = graph::EmissionYield::evaluate( { e, simd_length( v ), liquid( m ), cloud( m ) } );
		if ( !( flow.fraction >= 0 && flow.fraction <= 1 && flow.count >= 1 && flow.count <= maximum &&
				flow.workBudgetJ >= 0 && flow.workBudgetJ <= e && flow.speedMps >= 0 &&
				flow.speedMps <= 1.e4f ) )
			throw std::domain_error( "Invalid particle graph output" );
		const float yield = flow.fraction;
		const unsigned count = unsigned( flow.count );
		const float allotted = std::min( maximumWorkJ, flow.workBudgetJ ) / count;
		const float speed = flow.speedMps;
		for ( unsigned j = 0; j < count; ++j ) {
			Particle* q = newParticle( m );
			if ( !q )
				break;
			float u = rng.unit();
			float r = radius( m ) * ( .37f + u * u * 1.17f ) * ( .75f + .5f * yield );
			q->radiusCm = r;
			const float theta = rng.unit() * 6.2831853f;
			const V3 radial = tangent * cosf( theta ) + bitangent * sinf( theta );
			q->positionCm = p + ( r + .025f ) * n + radial * ( span * sqrtf( rng.unit() ) * .62f );
			V3 out =
				simd_normalize( n * ( .36f + .67f * rng.unit() ) + radial * ( .12f + 1.37f * rng.unit() ) );
			V3 vel = speed * ( .25f + .75f * rng.unit() ) * out + .18f * slip;
			// Leave part of the upper bound for the rotational term. A
			// cloud parcel is a collection of grains, not a solid boulder.
			float weight = q->massKg();
			float kinetic = .5f * weight * simd_length_squared( vel );
			q->velocityMps = vel * std::min( 1.f, sqrtf( .89f * allotted / std::max( kinetic, 1.e-20f ) ) );
			q->angularRadS =
				cloud( m ) || liquid( m )
					? V3{}
					: radial * std::min( 5.f + 24.f * rng.unit(),
										 sqrtf( .11f * allotted / ( .5f * weight * 16.f * r * r * 1.e-4f ) ) );
			q->rotation = simd_quaternion( theta, radial ).vector;
			q->lifetime = life( m ) * ( .78f + .46f * rng.unit() );
			q->start = f;
		}
	}
	// A dry interval schedules no work. The source ID and the sequence of
	// precipitation events determine placement, independent of render time.
	void weather( const weather::Exposure& field, V3 centre, uint64_t source, float sleet = 0, float snow = 0,
				  float rain = -1, const Shelter* shelter = nullptr, V3 gravity = earth,
				  const RigidIndex* entering = nullptr, const air_motion::Domain* gust = nullptr ) {
		if ( rain < 0.f )
			rain = field.rain;
		if ( !field.valid() || !( rain >= 0 && snow >= 0 && sleet >= 0 && rain + snow + sleet <= 1.001f ) )
			throw std::invalid_argument( "Invalid precipitation" );
		const auto& cfg = fall::sample;
		const float drops = cfg.waterPerSecond * rain, ice = cfg.icePerSecond * sleet,
					flakes = cfg.snowPerSecond * snow;
		const float rate = drops + ice + flakes;
		const float g = simd_length( gravity );
		if ( field.sheltered || rate <= 0 || !( g > 1.e-5f ) ) {
			rainCarry = 0;
			return;
		}
		const V3 up = -gravity / g;
		const V3 axis =
			simd_normalize( simd_cross( std::abs( up.x ) < .8f ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 }, up ) );
		const V3 other = simd_cross( up, axis );
		const float rho = airDensityKgM3( field.airC, field.relativeHumidity );
		// On entering an existing shower, integrate over the possible
		// arrival ages directly. Sweep the travelled segment once. No
		// historical collision, sounds or duplicate water deposits.
		const float span = entering ? ( snow > 0 ? 4.5f : 2.f ) : SimulationTick;
		rainCarry += rate * span;
		while ( rainCarry >= 1.f ) {
			rainCarry -= 1.f;
			Stream rng{ source ^ ( ++attempts * 0x891879011ab3ULL ) };
			const float choice = rate * rng.unit();
			const Material m = choice < drops		  ? Material::Water
							   : choice < drops + ice ? Material::Sleet
													  : Material::Snow;
			const bool powder = m == Material::Snow;
			const float radius = powder
									 ? .152f + .216f * rng.unit()
									 : .1f * std::lerp( cfg.minimumRadiusMm, cfg.maximumRadiusMm, rng.unit() );
			const float speed =
				aerosol::resistance( m, radius, rho ).speed( g * ( 1.f - rho / substance( m ).densityKgM3 ) );
			const float a = rng.unit() - .5f, b = rng.unit() - .5f;
			const V3 base = centre + ( a * axis + b * other ) * ( 100.f * cfg.sideM ) +
							up * ( powder ? 390.f : 600.f ) -
							field.windMps * ( ( powder ? 252.f : 442.f ) / speed );
			const V3 still = field.windMps - up * speed;
			const float age = entering ? span * rng.unit() : 0.f;
			const bool shear = gust && ( gust->amplitude.x != 0 || gust->change.x != 0 );
			const V3 end = base + still * ( 100.f * age );
			const V3 p = shear ? air_motion::displaced( *gust, base, V3{}, -age, radius ) : base;
			const V3 sampled = shear ? air_motion::advected( *gust, end, radius ) : end;
			const V3 velocity = shear ? air_motion::incidentMps( *gust, sampled, still, radius ) : still;
			if ( entering && ( age >= ( powder ? 4.5f : 2.f ) || simd_dot( sampled - centre, up ) < 0.f ) )
				continue;
			if ( shelter && ( shelter->blocked( p ) || ( entering && shelter->crosses( p, sampled ) ) ) )
				continue;
			if ( entering && entering->sweepSphere( p, sampled, radius ).b )
				continue;
			// Reserve room for contact matter at the height of a storm.
			if ( size >= maximum - 384 ) {
				++overflows;
				continue;
			}
			auto& q = *newParticle( m );
			q.positionCm = sampled;
			q.age = age;
			q.precipitation = true;
			q.radiusCm = radius;
			q.velocityMps = velocity;
			q.lifetime = powder ? 4.5f : 2.f;
			q.start = entering ? 0.f : rng.unit();
			rainfall.admittedM3 += q.liquidM3();
			if ( powder ) {
				q.rotation = simd_quaternion( rng.unit() * 6.2831853f, V3{ 0, 1, 0 } ).vector;
				q.angularRadS = V3{ 3.5f, 5.1f, 1.2f } * ( rng.unit() - .5f );
			}
			shape( q, rho, shear ? velocity + up * speed : field.windMps );
		}
	}
	bool needsQueries() const { return airborne != 0; }
	// Disjoint workers have a read-only snapshot of the contact and
	// water fields. Only this owner compacts or applies water sources.
	// Chunk count and completion order cannot change the input order.
	struct DrySurface {
		float operator()( uint64_t, V3, float ) const { return 0; }
	};
	template <class Scene, class Water, class Deposit = DrySurface, class Settle = water::SameMaterial,
			  class Exchange = water::UncoupledGas>
	void step( const Scene& scene, Water& water, const weather::Exposure& air, V3 gravity,
			   const Shelter* cover = nullptr, const weather::Exposure* outside = nullptr,
			   const Deposit& deposit = {}, const air_motion::Domain* gust = nullptr, const Settle& decide = {},
			   const Exchange& exchange = {} ) {
		// The contact index stays read-only until every trajectory has
		// returned. Share the process query policy with runoff and cargo.
		stepBatch(
			scene, water, air, gravity, cover, outside,
			[]( size_t count, const auto& calculate ) {
				::engine::physics::collision::qbvh4Settings().forQueries( count, calculate );
			},
			deposit, gust, decide, exchange );
	}
	template <class Scene, class Water, class Batch, class Deposit = DrySurface,
			  class Settle = water::SameMaterial, class Exchange = water::UncoupledGas>
	void stepBatch( const Scene& scene, Water& water, const weather::Exposure& air, V3 gravity,
					const Shelter* cover, const weather::Exposure* outside, Batch&& run,
					const Deposit& deposit = {}, const air_motion::Domain* gust = nullptr,
					const Settle& decide = {}, const Exchange& exchange = {} ) {
		if ( !size )
			return;
		const float rho = airDensityKgM3( air.airC, air.relativeHumidity );
		const float outerDensity = outside ? airDensityKgM3( outside->airC, outside->relativeHumidity ) : rho;
		results.ensure( size );
		constexpr bool coupled = !std::is_same_v<Exchange, water::UncoupledGas>;
		[[maybe_unused]] gas::Ambient atmosphere{};
		if constexpr ( coupled )
			if ( flying ) {
				gasWork.ensure( flying );
				atmosphere = gas::ambient( air.airC, air.relativeHumidity );
			}
		const auto travelOne = [&]( size_t i ) {
			auto& delta = results[i];
			delta = {};
			Particle& q = delta.next;
			q = items[i];
			const float start = q.start;
			q.start = 0;
			const float end =
				q.cargo.id ? std::clamp( start + ( q.lifetime - q.age ) / SimulationTick, start, 1.f ) : 1.f;
			const float dt = ( end - start ) * SimulationTick;
			q.age += dt;
			if ( !q.cargo.id && q.age >= q.lifetime )
				return;
			if ( !q.deposited && dt > 0.f ) {
				float decay;
				if ( q.precipitation && outside ) {
					V3 wind = outside->windMps;
					if ( gust && ( gust->amplitude.x != 0 || gust->change.x != 0 ) ) {
						const float g = simd_length( gravity );
						if ( g > 1.e-5f ) {
							const float fall =
								aerosol::resistance( q.material, q.radiusCm, outerDensity )
									.speed( g * ( 1.f - outerDensity / substance( q.material ).densityKgM3 ) );
							const V3 settle = gravity * ( fall / g );
							wind = air_motion::incidentMps( *gust, q.positionCm, wind + settle, q.radiusCm ) -
								   settle;
						}
					}
					decay = accelerate( q, gravity, outerDensity, wind, dt );
				} else
					decay = accelerate( q, gravity, rho, air.windMps, dt );
				if ( !travel( q, start, end, scene, water, cover, delta, decide ) ) {
					// The sweep uses the full drift chord. Only the interval
					// before a paid contact can change incoming momentum and gas
					// exchange. For D=1/(1+k*dt), the velocity change at time a*dt
					// is a/(D+(1-D)*a) times the complete implicit change. The
					// moving surface velocity was already recovered from the cast.
					if ( q.cargo.id && delta.arrival.fraction < end ) {
						const float a =
							std::clamp( ( delta.arrival.fraction - start ) / ( end - start ), 0.f, 1.f );
						const auto initial = items[i].velocityMps;
						const float fraction = a > 0.f ? a / std::lerp( decay, 1.f, a ) : 0.f;
						q.velocityMps = initial + ( q.velocityMps - initial ) * fraction;
					}
					return;
				}
				q.rotation = rigid::rotate( q.rotation, q.angularRadS * dt );
			}
			if ( q.cargo.id && ( end < 1.f || q.age >= q.lifetime ) ) {
				delta.arrival.pointCm = q.positionCm;
				delta.arrival.fraction = end;
				return;
			}
			delta.keep = true;
		};
		run( size, [&]( size_t i ) {
			travelOne( i );
			if constexpr ( coupled ) {
				const auto& change = results[i];
				const auto& q = change.next;
				if ( q.cargo.id )
					gasWork[q.heatLane] = std::as_const( water ).planHeat(
						q.cargo, atmosphere, items[i].start, change.keep ? 1.f : change.arrival.fraction,
						q.velocityMps, air.windMps );
			}
		} );
		unsigned kept = 0;
		airborne = 0;
		flying = 0;
		for ( unsigned i = 0; i < size; ++i ) {
			auto& change = results[i];
			solidContacts += change.solids;
			if ( items[i].precipitation ) {
				const double incoming = items[i].liquidM3();
				const double leaving = change.next.liquidM3();
				if ( change.splashed ) {
					++rainfall.splashed;
					// New identity only at the ordered commit. A splash
					// cannot inherit a parent's velocity in the shutter.
					change.next.id = ( 6ull << 60 ) | ++sequence;
					rainfall.retainedM3 += incoming - leaving;
				}
				if ( change.immersed )
					rainfall.deliveredM3 += leaving;
				else if ( !change.keep ) {
					if ( change.solids > unsigned( change.splashed ) )
						rainfall.retainedM3 += leaving;
					else
						rainfall.lostM3 += leaving;
				}
			}
			if ( change.immersed )
				++liquidContacts;
			if constexpr ( coupled ) {
				auto& q = change.next;
				if ( q.cargo.id ) {
					const auto f = water.commitHeat( q.cargo, gasWork[q.heatLane], items[i].start,
													 change.keep ? 1.f : change.arrival.fraction,
													 change.keep ? q.positionCm : change.arrival.pointCm,
													 q.velocityMps, exchange );
					if ( !f.cargo.id )
						continue;
					q.cargo = f.cargo;
					q.radiusCm = f.radiusCm;
					q.temperatureK = float( f.source.temperatureK );
					q.liquidDensityKgM3 = f.source.densityKgM3;
					q.tensionNm = f.source.tensionNm;
					// Geometry in Submission uses the final radius and final Weber
					// number. The axis already followed this segment's velocity.
					if ( change.keep && gasWork[q.heatLane].pressurePa )
						q.aspect = aspectOf( q, rho, simd_length_squared( q.velocityMps - air.windMps ) );
				}
			}
			if ( change.next.cargo.id && !change.keep ) {
				const auto settle = [&] {
					if constexpr ( requires {
									   water.settle( change.next.cargo, change.arrival, change.next.velocityMps,
													 decide, 0, false, change.grainNormal );
								   } ) {
						if ( change.roof )
							return water.settle( change.next.cargo, change.arrival, change.next.velocityMps,
												 decide, 0, false, change.grainNormal );
					}
					if constexpr ( requires {
									   water.settle( change.next.cargo, change.arrival, change.next.velocityMps,
													 decide, change.receiver, false );
								   } )
						return water.settle( change.next.cargo, change.arrival, change.next.velocityMps, decide,
											 change.receiver, !change.receiver && !change.immersed );
					else if constexpr ( requires {
											water.settle( change.next.cargo, change.arrival,
														  change.next.velocityMps, decide, change.receiver );
										} )
						return water.settle( change.next.cargo, change.arrival, change.next.velocityMps, decide,
											 change.receiver );
					else
						return water.settle( change.next.cargo, change.arrival, change.next.velocityMps );
				};
				if ( !settle() )
					throw std::logic_error( "Water release lost or retired twice" );
			} else if ( change.immersed ) {
				water.disturb( change.arrival.pointCm, change.impulseNs, change.next.radiusCm, change.waterM3 );
			}
			// Deposit fine grains once, after the joined sweeps. A partly
			// accepted packet retains exactly the unbound volume.
			if ( change.receiver && !change.next.cargo.id ) {
				auto& packet = change.next;
				const float kg = packet.massKg();
				const float accepted = surface::deliverOnFace( deposit, change.receiver, change.localCm, kg,
															   change.grainNormal, change.incidence );
				if ( !( accepted >= 0 && accepted <= kg ) )
					throw std::logic_error( "Invalid powder receipt" );
				if ( accepted >= kg )
					continue;
				if ( accepted > 0 )
					packet.radiusCm *= std::cbrt( ( kg - accepted ) / kg );
			}
			if ( change.keep ) {
				if ( change.next.cargo.id )
					change.next.heatLane = uint16_t( flying++ );
				items[kept++] = change.next;
				airborne += !change.next.deposited;
			}
		}
		size = kept;
		items.trim( size );
	}
	uint64_t digest() const {
		uint64_t k = sequence;
		auto add = [&]( uint64_t x ) { k = ( k ^ x ) * 1099511628211ull; };
		auto scalar = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
		add( attempts );
		add( overflows );
		add( solidContacts );
		add( liquidContacts );
		if ( rainfall.admittedM3 != 0. ) {
			add( std::bit_cast<uint64_t>( rainfall.admittedM3 ) );
			add( std::bit_cast<uint64_t>( rainfall.retainedM3 ) );
			add( std::bit_cast<uint64_t>( rainfall.deliveredM3 ) );
			add( std::bit_cast<uint64_t>( rainfall.lostM3 ) );
			add( rainfall.splashed );
		}
		scalar( rainCarry );
		for ( const auto& q : active() ) {
			add( q.id );
			add( unsigned( q.material ) );
			add( q.deposited );
			add( q.precipitation );
			if ( q.cargo.id ) {
				add( q.cargo.id );
				add( std::bit_cast<uint64_t>( q.cargo.kg ) );
				scalar( q.liquidDensityKgM3 );
				scalar( q.temperatureK );
				scalar( q.tensionNm );
			}
			scalar( q.aspect );
			for ( V3 x : { q.positionCm, q.velocityMps, q.angularRadS, q.rotation.xyz } ) {
				scalar( x.x );
				scalar( x.y );
				scalar( x.z );
			}
			scalar( q.rotation.w );
			scalar( q.age );
			scalar( q.lifetime );
			scalar( q.radiusCm );
			scalar( q.start );
		}
		return k;
	}

private:
	struct Stream {
		uint64_t key;
		float unit() {
			uint64_t x = ( key += 0x9e3779b97f4a7c15ULL );
			x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
			x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
			return float( ( x ^ ( x >> 31 ) ) >> 40 ) * ( 1.f / 16777216.f );
		}
	};
	Particle* newParticle( Material m ) {
		if ( size == maximum ) {
			++overflows;
			return nullptr;
		}
		++airborne;
		auto& p = items.append();
		++size;
		p.id = ( 6ull << 60 ) | ++sequence;
		p.material = m;
		return &p;
	}
	static float radius( Material m ) {
		if ( m == Material::Thread )
			return .107f;
		if ( m == Material::Spark )
			return .081f;
		if ( cloud( m ) )
			return .076f;
		if ( liquid( m ) )
			return .195f;
		return .36f;
	}
	static float life( Material m ) {
		if ( m == Material::Spark )
			return .34f;
		if ( cloud( m ) )
			return 2.4f;
		if ( m == Material::Blood || m == Material::Oil )
			return 14.f;
		if ( liquid( m ) )
			return 1.65f;
		return 6.f;
	}
	static float aspectOf( const Particle& q, float rho, float relativeSquared ) {
		return q.cargo.id ? aerosol::waterAspect( q.radiusCm, rho, relativeSquared, q.tensionNm )
						  : aerosol::waterAspect( q.radiusCm, rho, relativeSquared );
	}
	static void shape( Particle& q, float rho, V3 wind ) {
		if ( q.material != Material::Water && q.material != Material::Spray )
			return;
		const V3 rel = q.velocityMps - wind;
		const float v2 = simd_length_squared( rel );
		q.aspect = aspectOf( q, rho, v2 );
		if ( v2 <= 1.e-8f )
			return;
		// Parallel transport the transverse axes. The ellipsoid is
		// unchanged if the direction reverses, so use the shorter arc.
		const auto prior = simd_quaternion( q.rotation );
		const V3 axis = simd_act( prior, V3{ 0, 0, 1 } );
		const V3 next = rel * ( ( simd_dot( axis, rel ) < 0.f ? -1.f : 1.f ) / std::sqrt( v2 ) );
		q.rotation = simd_normalize( simd_mul( simd_quaternion( axis, next ), prior ) ).vector;
	}
	static float accelerate( Particle& q, V3 gravity, float rho, V3 wind, float dt ) {
		const float reference = substance( q.material ).densityKgM3;
		const float density = q.cargo.id ? q.liquidDensityKgM3 : reference;
		auto force = aerosol::resistance( q.material, q.radiusCm, rho );
		// Keep the reference drop's aerodynamic force at a given size
		// and speed. Divide by the actual liquid mass for acceleration.
		if ( q.cargo.id ) {
			force.linearPerSec *= reference / density;
			force.quadraticPerM *= reference / density;
		}
		const V3 relative = q.velocityMps - wind;
		const float decay = force.decay( relative, dt );
		const float apparent = 1.f - rho / density;
		q.velocityMps = wind + ( relative + gravity * ( apparent * dt ) ) * decay;
		q.angularRadS *= decay;
		shape( q, rho, wind );
		return decay;
	}
	struct Flight {
		Particle next;
		V3 grainNormal, impulseNs, localCm;
		uint64_t receiver;
		double waterM3;
		water::Entry arrival;
		unsigned solids;
		surface::Incidence incidence;
		bool immersed, keep, splashed, roof;
	};
	static_assert( sizeof( Flight ) <= 272 );
	// Sweeps use relative velocity at impact, including angular surface
	// motion. Bound repeated hits and retain the last safe location.
	template <class Scene, class Water, class Settle>
	static bool travel( Particle& q, float start, float end, const Scene& scene, const Water& water,
						const Shelter* cover, Flight& out, const Settle& decide ) {
		// The continuous cast rejects an initial, separating pair
		// locally. Excluding all driven bodies by age let unrelated
		// moving hands pass through newborn matter.
		constexpr uint32_t mask = ~0u;
		for ( unsigned hop = 0; hop < 3 && start < end; ++hop ) {
			const float r = q.radiusCm;
			const auto medium = substance( q.material );
			V3 to = q.positionCm + q.velocityMps * ( ( end - start ) * 100.f * SimulationTick );
			auto hit = scene.sweepSphere( q.positionCm, to, r, mask, 0, start, end );
			const V3 dest =
				hit.b ? q.positionCm + ( to - q.positionCm ) * ( ( hit.fraction - start ) / ( end - start ) )
					  : to;
			if ( q.precipitation && cover && cover->crosses( q.positionCm, dest ) ) {
				++out.solids;
				return false;
			}
			// Stop at the earliest interface on the *clipped segment*.
			// Both endpoints can be dry on narrow or wavy reaches.
			auto arrival = [&] {
				if ( q.cargo.id ) {
					const auto second = [&]( uint64_t skip ) {
						return scene.sweepSphere( q.positionCm, to, r, mask, skip, start, end );
					};
					if constexpr ( requires {
									   water.intercept( q.positionCm, to, r, hit, start, end, cover, decide,
														second );
								   } ) {
						const auto c =
							water.intercept( q.positionCm, to, r, hit, start, end, cover, decide, second );
						hit = c.solid;
						if ( c.panel ) {
							++out.solids;
							out.roof = true;
							out.arrival.pointCm = c.panel.pointCm;
							out.arrival.fraction = std::lerp( start, end, c.progress );
							out.grainNormal = c.panel.normal;
						}
						return c.liquid;
					}
				}
				auto wet = [&] {
					if constexpr ( requires { water.delivery( q.positionCm, dest, r ); } ) {
						if ( q.cargo.id )
							return water.delivery( q.positionCm, dest, r );
					}
					return water.entry( q.positionCm, dest, r );
				}();
				if ( q.cargo.id && wet.reach )
					wet.fraction = std::lerp( start, hit.b ? hit.fraction : end, wet.fraction );
				return wet;
			}();
			if ( out.roof )
				return false;
			if ( arrival.reach ) {
				out.arrival = arrival;
				out.immersed = true;
				out.impulseNs = ( q.velocityMps - arrival.currentMps ) * q.massKg();
				out.waterM3 = q.liquidM3();
				// A collision can turn a sampled raindrop into spray.
				// That changes its impulse, not who supplied its water.
				if ( q.precipitation && water.ownsRain() )
					out.waterM3 = 0.;
				return false;
			}
			if ( !hit.b ) {
				q.positionCm = to;
				break;
			}
			++out.solids;
			if ( q.cargo.id ) {
				// Retain incidence before any dry rebound. The ordered
				// recipient decides whether it can take the material.
				out.receiver = hit.b;
				out.arrival.pointCm = hit.pointCm;
				out.arrival.currentMps = hit.castReceiverMps( q.positionCm, to, start, end );
				out.arrival.fraction = hit.fraction;
				return false;
			}
			const V3 n = hit.normal;
			if ( hit.fraction == start && simd_dot( dest - hit.pointCm, n ) < -r ) {
				// No energy for escape through a deep overlap, and no
				// teleport through the receiving object.
				return false;
			}
			// The impact law consumes the incident velocity in the receiver frame.
			hit.relativeMps = q.velocityMps - hit.castReceiverMps( q.positionCm, to, start, end );
			if ( q.material == Material::Water && q.precipitation ) {
				const auto child = rain::eject( q.id, q.velocityMps, r, hit );
				if ( !child )
					return false;
				q.positionCm = hit.pointCm + n * ( child.radiusCm + rain::law.clearanceCm );
				q.material = Material::Spray;
				q.velocityMps = child.velocityMps;
				q.radiusCm = child.radiusCm;
				q.rotation = identity;
				q.angularRadS = {};
				q.aspect = 1.f;
				q.lifetime = rain::law.durationS;
				q.age = ( 1.f - hit.fraction ) * SimulationTick;
				start = hit.fraction;
				out.splashed = true;
				continue;
			}
			q.positionCm = hit.pointCm + n * ( r + .012f );
			float closing = std::max( 0.f, -simd_dot( hit.relativeMps, n ) );
			V3 tangent = hit.relativeMps + n * closing;
			const float restitution =
				hit.restitutionB >= 0 ? std::max( medium.restitution, hit.restitutionB ) : medium.restitution;
			const float friction =
				hit.frictionB >= 0 ? std::sqrt( medium.friction * hit.frictionB ) : medium.friction;
			const float bounce = closing * restitution;
			const float slip = simd_length( tangent );
			const float shear = std::min( slip, friction * ( closing + bounce ) );
			q.velocityMps += n * ( closing + bounce ) - tangent * ( shear / std::max( .00001f, slip ) );
			const bool site = ( hit.b >> 60 ) == 1;
			if ( q.material == Material::Dust && closing > 0.f ) {
				out.receiver = hit.b;
				out.grainNormal = n;
				out.incidence = { closing, slip };
				out.localCm = hit.localPointBCm;
				break;
			}
			if ( q.material == Material::Snow )
				return false;
			if ( liquid( q.material ) ) {
				if ( !site || q.material == Material::Water || q.material == Material::Spray )
					return false;
				q.positionCm = hit.pointCm + n * .022f;
				q.rotation = simd_quaternion( V3{ 0, 0, 1 }, n ).vector;
				q.deposited = true;
			}
			if ( site && simd_length_squared( q.velocityMps ) < .0484f && n.z > .48f )
				q.deposited = true;
			if ( q.deposited ) {
				q.angularRadS = {};
				q.velocityMps = {};
				break;
			}
			q.angularRadS *= .56f;
			start = std::max( start + .0001f, hit.fraction );
		}
		return true;
	}
	RainBalance rainfall{};
	// reserve() claims address space once. A job never grows the store.
	// Snapshots contain no stale dead slots or worker scratch state.
	template <class T, bool scratch = false, unsigned capacity = maximum> class Active {
		std::vector<T> data_;

	public:
		Active() { data_.reserve( capacity ); }
		Active( const Active& other ) : Active() { *this = other; }
		Active& operator=( const Active& other ) {
			if constexpr ( !scratch )
				data_ = other.data_;
			return *this;
		}
		Active( Active&& ) noexcept = default;
		Active& operator=( Active&& ) noexcept = default;
		const T* data() const { return data_.data(); }
		T& operator[]( unsigned i ) { return data_[i]; }
		const T& operator[]( unsigned i ) const { return data_[i]; }
		void trim( unsigned n ) { data_.resize( n ); }
		void ensure( unsigned n ) {
			if ( n > data_.size() )
				data_.resize( n );
		}
		T& append() { return data_.emplace_back(); }
	};
	Active<Particle> items;
	uint64_t sequence = 0, attempts = 0;
	Active<Flight, true> results;
	static_assert( water::maxFlights <= 65536 );
	Active<water::GasWork, true, water::maxFlights> gasWork;
	unsigned flying = 0;
	unsigned size = 0, airborne = 0, overflows = 0, solidContacts = 0, liquidContacts = 0;
	float rainCarry = 0;
};
} // namespace orra::physics
