#pragma once
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Engine/Physics/Rigid/CollisionFilter.hpp"
#include <array>
#include <span>

namespace engine::physics::rigid {
using engine::core::SimulationTick;
using engine::core::Uuid;
using engine::core::V3;
using engine::core::V4;
// Centres are centimetres relative to a simulation origin. Rotations
// are unit quaternions (x,y,z,w), momenta and forces use SI units.
inline constexpr V3 earth{ 0, 0, -gravityMps2 };
inline constexpr V4 identity{ 0, 0, 0, 1 };
inline constexpr unsigned maxBodies = 256;
inline constexpr unsigned maxPairEvents = 12 * maxBodies;

// 1..10 share the contact system's debris values. Keep Lighting's
// optical table in step. A zero value has no visible material.
enum class Material : uint8_t {
	None,
	Blood,
	Thread,
	Pinion,
	Splinter,
	Dust,
	Chip,
	Spark,
	Oil,
	Smoke,
	Spray,
	Limestone,
	Glass,
	Iron,
	Wood,
	Water,
	Residue,
	Snow,
	Sleet,
	Count
};
enum class Geometry : uint8_t { Box, Sphere };
struct Shape {
	Geometry kind = Geometry::Box;
	V3 halfCm{ 1, 1, 1 };
};
struct Body {
	uint64_t id = 0;
	Shape shape{};
	V3 positionCm{};
	V4 rotation = identity;
	V3 velocityMps{}, angularRadS{};
	float densityKgM3 = 1000.f, friction = .6f, restitution = .1f;
	Material material = Material::Limestone;
	uint32_t group = bodyGroup, mask = ~0u;
	uint16_t sleepTicks = 0;
	bool asleep = false;
	float wetness = 0.f;
	double poreKg = 0.; // Retained liquid, distinct from a surface film.
};
// Kinematic poses are at the START of the interval. Static scenery
// has zero velocity. The solver never writes to either kind of object.
struct Collider {
	uint64_t id = 0;
	Shape shape{};
	V3 positionCm{};
	V4 rotation = identity;
	V3 velocityMps{}, angularRadS{};
	float friction = .6f, restitution = .1f;
	Material material = Material::Limestone;
	uint32_t group = sceneryGroup, mask = ~0u;
	float coupledKg = 0.f; // Effective contact mass for driven surfaces, zero for static.
	// A prescribed rounded support sweeps its spherical section along
	// local Z from -halfSpineCm to +halfSpineCm. A zero span is a ball.
	// This describes the contact shape only, never a free body's inertia.
	float halfSpineCm = 0.f;
	// For prescribed rotation about a separate shaft, velocityMps
	// describes the shaft and this is the initial world-space lever.
	V3 pivotArmCm{};
};
struct Collision {
	uint64_t a = 0, b = 0;
	V3 pointCm{}, normal{};		   // From B into A.
	V3 relativeMps{}, impulseNs{}; // A minus B before contact, impulse on A.
	float fraction = 0.f;
	float dissipatedJ = -1.f;			 // Pair work from the solver. Negative means unavailable.
	float slidingJ = 0.f;				 // Sliding share already included in dissipatedJ.
	V3 localPointACm{}, localPointBCm{}; // Contact point in each first-hit frame.
	// Surface of B at query time. Negative coefficients indicate that
	// the producer did not provide the receiving material.
	Material materialB = Material::None;
	float frictionB = -1.f, restitutionB = -1.f;
	// True only if the work belongs to this first loaded manifold.
	// Accumulated pair work with no single witness closes at step end.
	bool workAtContact = false;
	V4 firstRotationA = identity, firstRotationB = identity;
	// Sphere queries report relative velocity for the actual displacement
	// over [start,end]. Reconstruct the receiver with the same endpoints
	// before applying a separate integration law at the time of impact.
	// The rounded position difference can differ from nominal speed * dt.
	V3 castReceiverMps( V3 fromCm, V3 toCm, float start, float end ) const {
		const V3 cast = ( toCm - fromCm ) * ( .01f / ( ( end - start ) * SimulationTick ) );
		return cast - relativeMps;
	}
};
struct FluidBox {
	uint64_t id = 0;
	V3 lowCm{}, highCm{};
	float densityKgM3 = 1000.f;
	V3 currentMps{};
	// Explicit density is available for analytic, prescribed-transport
	// basins. A material-backed fill always owns its own density.
	thermo::Condition condition{};
};
struct FluidSample {
	bool valid = false;
	float surfaceCm = 0, depthCm = 0, densityKgM3 = 0;
	V3 currentMps{};
	// depthCm is signed relative to the query. mobileDepthM is
	// the thickness of the whole liquid column, clipped at the bed.
	double mobileDepthM{}, gaugePa{}, pressurePa{}, localDensityKgM3{}, temperatureK{};
	Uuid material{};
	// Each transport value belongs to this physical station. Exposure
	// is the fraction of its open area under vertical sky. Both rates
	// are per second. Renewal excludes internal exchange and spray.
	bool hasTransport{};
	float exposure{}, fractionOriginal{}, inflowPerS{}, renewalPerS{};
	float evaporatedKgM2s{}, iceFraction{}, foam{};
	double meanAgeSeconds{};
	// Composition at the free surface. See properties() for the
	// equation of state evaluated at the query depth.
	double salinityGkg{}, viscosityPaS{}, tensionNm{};
};
} // namespace engine::physics::rigid
