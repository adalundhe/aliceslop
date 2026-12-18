#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cstdint>
namespace orra::physics {
// Environment handoff after a committed solve. Relative velocity is
// receiver minus source at the first contact point before response.
// The normal points into the receiver. The impulse acts on it. Sliding
// work is a subset of total dissipated work for this event.
struct Arrival {
	enum class Cause : uint8_t { Dynamic, Landing };
	uint64_t serial{}, source{}, site{};
	uint32_t instance{};
	V3 worldCm{}, normal{}, impulseNs{}, relativeMps{};
	// Total pair loss is available for reporting. Only recipientJ is
	// available for new material response after fracture and opposite face.
	double dissipatedJ{}, slidingJ{}, recipientJ{};
	V3 receiverCentreCm{};
	float receiverRadiusCm{};
	Shape sourceShape{};
	V3 sourceCentreCm{};
	V4 sourceRotation = identity;
	float fraction{};
	Material material = Material::None;
	Cause cause = Cause::Dynamic;
	uint8_t part = UINT8_MAX;
	V3 bindCm{}, bindNormal{};
	float patchAreaCm2{};
	bool chart{}, appliedToRecipient{};
};
} // namespace orra::physics
