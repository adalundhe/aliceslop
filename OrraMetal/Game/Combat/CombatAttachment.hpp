#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Inspection.hpp"
namespace orra::combat {
// End points of the existing carried mesh segment in the exported
// hand palette's local bind coordinates, centimetres.
inline constexpr V3 startCm{ 19.1f, 23.77f, 78.51f };
inline constexpr V3 endCm{ 87.92f, 23.77f, 66.39f };
inline constexpr unsigned spans = 34;
inline constexpr float tipRadiusCm = .95f;
inline V3 attachmentAxis() {
	return simd_normalize( endCm - startCm );
}
} // namespace orra::combat
