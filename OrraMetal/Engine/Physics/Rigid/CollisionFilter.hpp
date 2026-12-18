#pragma once
#include <cstdint>

namespace engine::physics::rigid {
// These bits are part of the existing body and scene ABI. Membership
// and response are independent. A query-only wall has mask zero, while
// group zero makes a shape invisible to both pairs and group queries.
inline constexpr uint32_t bodyGroup = 1u, sceneryGroup = 1u << 1, drivenGroup = 1u << 3;

struct CollisionFilter {
	uint32_t group, mask;
	bool operator==( const CollisionFilter& ) const = default;
	static constexpr CollisionFilter of( const auto& target ) { return { target.group, target.mask }; }
};

inline constexpr bool acceptsPair( const auto& a, const auto& b ) {
	return ( a.group & b.mask ) && ( b.group & a.mask );
}

struct CollisionQuery {
	uint32_t mask = ~0u;
	uint64_t skip = 0;
	constexpr bool sees( const auto& target ) const {
		return ( target.group & mask ) && ( !skip || target.id != skip );
	}
};

// A revision is conditional on the pre-commit state. No filter mutation
// happens in a contact worker, or between solved path segments.
enum class FilterResult : uint8_t { Changed, Unchanged, Missing, Stale, Rejected };
} // namespace engine::physics::rigid
