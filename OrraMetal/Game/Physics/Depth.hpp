#pragma once
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Scene.hpp"
#include <cstdint>

namespace orra::physics::drainage {
// World cm, full diameters. The projected occupied fraction is
// occlusion times the actual leaf area, not its enclosing rectangle.
struct Cover {
	uint64_t id{};
	uint32_t portId{};
	V3 worldCm{}, major{}, normal{};
	float lengthCm{}, widthCm{}, areaCm2{}, occlusion{}, dryMassG{};
};
struct Solid {
	uint64_t id{};
	double dryKg{}, volumeM3{}, diameterM{};
};
// World cm on the same signed map as (parcel.origin + port.centre).
// centreCm.z is the hydraulic sill in cm. All levels use this fixed
// vertical datum, not distance from the camera, water or local paving.
// areaM2 and edgeM are unobstructed physical throat and spill lengths.
// clearM2 and clearEdgeM are currently connected hydraulic shares.
struct Aperture {
	uint32_t id{};
	V3 centreCm{};
	double sillM{}, areaM2{}, edgeM{}, clearM2{}, clearEdgeM{};
};
struct Advection {
	V3 impulseNs{};
	double kineticJ{};
};
struct GrateStrike {
	V3 pointCm{}, normal{}, velocityMps{};
	float radiusCm{};
	double volumeM3{};
	liquids::Charge water{};
};
// A successful lookup also identifies the chart member that receives the
// balance after the chamber reservation. A closed grate still gets wet.
struct GrateReceipt {
	V3 surfaceCm{};
	double throughM3{};
	liquids::Charge passed{};
	Advection arrival{};
};
// Immutable opening state of a drain chamber. Level is metres relative to
// the public street hydraulic datum. The owner supplies only its mobile
// liquid above the receiving sill, excluding ice and trapped low storage.
// Water sent by a crossing cannot fund a reverse crossing in the same join.
struct Stage {
	double levelM{}, acceptM3{}, offerM3{};
	liquids::Charge offer{};
};
} // namespace orra::physics::drainage
