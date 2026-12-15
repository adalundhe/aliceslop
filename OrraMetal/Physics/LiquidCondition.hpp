#pragma once
#include <cmath>
#include "Resources/Generated/LiquidFill.hpp"

namespace orra::physics::liquids {
// Authored fill conditions for an open vessel. The material is a
// LiquidMaterial asset UUID. Surface pressure is absolute. The initial
// temperature is distinct from transient air or liquid temperature.
using Fill = Resource<resources::LiquidFill::Data>;
// Point only to generated read-only fills. Eight bytes fit in an
// existing dry boundary's tail padding.
class Placement {
	const Fill* value{};

public:
	constexpr Placement() = default;
	constexpr explicit Placement( const Fill& fill ) : value( &fill ) {
		if ( resources::LiquidFill::find( fill.uuid ) != value )
			throw std::invalid_argument( "Unregistered liquid fill" );
	}
	constexpr Placement( const Fill&& ) = delete;
	constexpr explicit operator bool() const { return value != nullptr; }
	constexpr const Fill& fromWater() const { return value ? *value : resources::LiquidFill::Temperate; }
};
struct Condition {
	Uuid material{};
	double kelvin = 293.15;
	double surfacePa = 101325.;
	static Condition from( const Fill& fill ) {
		return { fill.data.material, std::round( double( fill.data.kelvin ) * 1000. ) / 1000.,
				 fill.data.surfacePa };
	}
	constexpr bool operator==( const Condition& ) const = default;
};
} // namespace orra::physics::liquids
