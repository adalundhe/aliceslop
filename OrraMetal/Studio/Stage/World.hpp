#pragma once

// What a performance owns of the engine's shared machinery: made once for the shot, and reached by every
// system through what it is built from and through the frame.
//
// The engine's systems know nothing of one another. What they share is physical: how the air moves at a
// place, how wet a surface is, how warm it is, where the ground is. Each says what it knows to the engine's
// field bus and asks the bus for the rest, so a system bound to a stage needs nothing of another's added to
// the frame for it.

#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Stage.hpp"

#include <simd/simd.h>
#include <span>

namespace orra::stage {

namespace bus = ::engine::core::fields;

// The bus works in metres and the stage in centimetres. A place or a length crosses from one to the other
// here and nowhere else.
inline constexpr float centimetresInAMetre = 100.f;

[[nodiscard]] inline simd_float3 inMetres( simd_float3 centimetres ) noexcept {
	return centimetres / centimetresInAMetre;
}
[[nodiscard]] inline float inMetres( float centimetres ) noexcept {
	return centimetres / centimetresInAMetre;
}
[[nodiscard]] inline simd_float3 inCentimetres( simd_float3 metres ) noexcept {
	return metres * centimetresInAMetre;
}
[[nodiscard]] inline float inCentimetres( float metres ) noexcept {
	return metres * centimetresInAMetre;
}

class World {
public:
	// The bus as the engine's own settings make it: which ports are open, and how many events a frame holds.
	explicit World( Setting setting )
		: fields_( configured<bus::PhysicalFieldBusConfig>( setting, "Core/PhysicalFieldBus" ) ) {}

	// Once a frame, before any system steps. The bus keeps a deposit or an impulse until this is called and no
	// longer, and nothing in the engine calls it for a host: without it the two rings fill, and everything
	// pushed after that is dropped. The lights on the bus are one list for everything that shines, and the engine
	// leaves it standing from one frame to the next, so it is emptied here for this frame's.
	void beginFrame() noexcept {
		fields_.beginFrame();
		fields_.spectralIlluminants().clear();
	}

	// One system's lights, as the engine made them, beside those of the systems before it. False when the bus has
	// no room for all of them.
	bool light( std::span<const bus::SpectralIlluminantSample> lights ) noexcept {
		bool all = true;
		for ( const auto& each : lights )
			all = fields_.spectralIlluminants().pushIlluminant( each ) && all;
		return all;
	}

	[[nodiscard]] bus::PhysicalFieldBus& fields() noexcept { return fields_; }
	[[nodiscard]] const bus::PhysicalFieldBus& fields() const noexcept { return fields_; }

private:
	bus::PhysicalFieldBus fields_;
};

} // namespace orra::stage
