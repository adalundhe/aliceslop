#pragma once
#include "Game/Combat/GuardImpact.hpp"
#include "Game/Combat/MaterialCrossing.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::combat {
// A const reply to the impact owner. Coordinates and indices identify
// one material point on the receiving mesh at the paid crossing. This
// reply carries neither permission to deal damage nor another impulse.
struct GuardSeat {
	GuardImpact impact{};
	MaterialCrossing material{};
	uint32_t receiving = UINT32_MAX;
	V3 weights{};
	Entity owner{};
	uint32_t emitter = 0;
	bool same( const GuardSeat& other ) const {
		const auto& x = impact;
		const auto& y = other.impact;
		const auto& a = material;
		const auto& b = other.material;
		return x.serial == y.serial && x.site == y.site && x.fraction == y.fraction && x.load == y.load &&
			   x.broken == y.broken && x.drive.same( y.drive ) && simd_all( x.impulseNs == y.impulseNs ) &&
			   simd_all( x.pointCm == y.pointCm ) && a.site == b.site && a.targetCorner == b.targetCorner &&
			   simd_all( a.inward == b.inward ) && simd_all( a.bindCm == b.bindCm ) &&
			   simd_all( a.relative.from == b.relative.from ) && simd_all( a.relative.to == b.relative.to ) &&
			   simd_all( a.earlier == b.earlier ) && emitter == other.emitter && owner == other.owner &&
			   receiving == other.receiving && simd_all( weights == other.weights );
	}
};
} // namespace orra::combat
