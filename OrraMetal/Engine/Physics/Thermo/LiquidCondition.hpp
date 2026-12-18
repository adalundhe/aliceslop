#pragma once
#include "Engine/Core/Resource.hpp"
#include <array>
#include <cmath>
#include <stdexcept>

namespace engine::physics::thermo {
// Authored fill conditions for an open vessel. The material is a
// liquid profile asset UUID. Surface pressure is absolute. The initial
// temperature is distinct from transient air or liquid temperature.
struct FillData {
	engine::core::Uuid material{};
	float kelvin = 293.15f;
	float surfacePa = 101325.f;
};
using Fill = engine::core::Resource<FillData>;

namespace fills {
inline constexpr std::array<Fill, 6> all{ {
	// Temperate fresh water (20 C, 1 atm)
	{ engine::core::Uuid{
		  { 0x45, 0x8c, 0xab, 0xc8, 0x5b, 0xaf, 0x46, 0x05, 0x85, 0x7e, 0xac, 0x97, 0x89, 0xb6, 0xd3, 0x2d } },
	  FillData{ engine::core::Uuid{ { 0x39, 0xc6, 0x2f, 0x93, 0x26, 0xbd, 0x4b, 0xa6, 0xb1, 0x49, 0xd8, 0x3f,
									  0x76, 0x12, 0xa5, 0x37 } },
				293.15f, 101325.f } },
	// Coastal seawater (20 C, 1 atm)
	{ engine::core::Uuid{
		  { 0xfa, 0xc9, 0xb1, 0x20, 0x1c, 0x44, 0x4d, 0xe3, 0x97, 0x64, 0x8a, 0x4a, 0xb8, 0x57, 0x23, 0xf9 } },
	  FillData{ engine::core::Uuid{ { 0xae, 0x28, 0x0e, 0x2d, 0x78, 0xef, 0x41, 0x8b, 0x83, 0xc4, 0x37, 0x8f,
									  0x88, 0xf9, 0x78, 0xd0 } },
				293.15f, 101325.f } },
	// Ethanol distillate (20 C, 1 atm)
	{ engine::core::Uuid{
		  { 0x9b, 0x0b, 0x35, 0x05, 0x7b, 0xbe, 0x4a, 0x74, 0xb8, 0x24, 0x22, 0x46, 0x6e, 0x85, 0xe5, 0x96 } },
	  FillData{ engine::core::Uuid{ { 0x86, 0xbd, 0xad, 0x40, 0xf8, 0x90, 0x4d, 0xef, 0x92, 0x65, 0xab, 0x58,
									  0xf7, 0x26, 0xde, 0xcb } },
				293.15f, 101325.f } },
	// Glycerol humectant (20 C, 1 atm)
	{ engine::core::Uuid{
		  { 0xfb, 0xcd, 0xc9, 0x17, 0x6e, 0x1d, 0x45, 0x6b, 0xb3, 0xca, 0xd8, 0x70, 0x0c, 0x26, 0x8e, 0x2b } },
	  FillData{ engine::core::Uuid{ { 0xfc, 0xcd, 0x98, 0xd5, 0xb5, 0x03, 0x4e, 0xe4, 0xa8, 0x4c, 0xf6, 0x04,
									  0x25, 0xe8, 0x6b, 0xbb } },
				293.15f, 101325.f } },
	// Silicone20 light bath (25 C, 1 atm)
	{ engine::core::Uuid{
		  { 0xcd, 0xc6, 0x7c, 0x7b, 0xf4, 0x02, 0x4a, 0xd3, 0x8c, 0x91, 0x0e, 0xce, 0xb3, 0x27, 0xb6, 0x73 } },
	  FillData{ engine::core::Uuid{ { 0x63, 0xa6, 0xc5, 0xb9, 0x2e, 0x33, 0x42, 0xd2, 0xb5, 0xf2, 0x30, 0x2f,
									  0xfd, 0x1a, 0x76, 0x54 } },
				298.15f, 101325.f } },
	// Silicone100 heavy bath (25 C, 1 atm)
	{ engine::core::Uuid{
		  { 0x56, 0x47, 0x52, 0x69, 0xd2, 0xb7, 0x4a, 0xc9, 0x9a, 0xbc, 0xe6, 0xb1, 0xbd, 0xfa, 0x6f, 0xfa } },
	  FillData{ engine::core::Uuid{ { 0x6d, 0xf3, 0xf1, 0x89, 0xaf, 0x48, 0x46, 0x8c, 0xbe, 0xa1, 0x22, 0xc7,
									  0x3b, 0xc8, 0x74, 0x70 } },
				298.15f, 101325.f } },
} };
inline constexpr const Fill& Temperate = all[0];
inline constexpr const Fill& Coastal = all[1];
inline constexpr const Fill& Distillate = all[2];
inline constexpr const Fill& Humectant = all[3];
inline constexpr const Fill& LightBath = all[4];
inline constexpr const Fill& HeavyBath = all[5];

constexpr const Fill* find( engine::core::Uuid id ) noexcept {
	for ( const auto& item : all ) {
		if ( item.uuid == id )
			return &item;
	}
	return nullptr;
}
} // namespace fills

// Point only to registered read-only fills. Eight bytes fit in an
// existing dry boundary's tail padding.
class Placement {
	const Fill* value{};

public:
	constexpr Placement() = default;
	constexpr explicit Placement( const Fill& fill ) : value( &fill ) {
		if ( fills::find( fill.uuid ) != value )
			throw std::invalid_argument( "Unregistered liquid fill" );
	}
	template <class FillLike>
		requires( !std::is_same_v<FillLike, Fill> ) && requires( const FillLike& f ) { f.uuid; }
	constexpr explicit Placement( const FillLike& fill ) : value( fills::find( fill.uuid ) ) {
		if ( !value )
			throw std::invalid_argument( "Unregistered liquid fill" );
		if constexpr ( requires( const FillLike& f ) {
						   f.data.material;
						   f.data.kelvin;
						   f.data.surfacePa;
					   } ) {
			if ( !( fill.data.material == value->data.material ) || fill.data.kelvin != value->data.kelvin ||
				 fill.data.surfacePa != value->data.surfacePa )
				throw std::invalid_argument( "Liquid fill data diverged from registered catalog" );
		}
	}
	constexpr Placement( const Fill&& ) = delete;
	constexpr explicit operator bool() const noexcept { return value != nullptr; }
	constexpr const Fill* assigned() const noexcept { return value; }
	constexpr const Fill& requireAssigned() const {
		if ( !value )
			throw std::invalid_argument( "Unassigned liquid placement" );
		return *value;
	}
	constexpr const Fill& fromWater() const noexcept { return value ? *value : fills::Temperate; }
};
struct Condition {
	engine::core::Uuid material{};
	double kelvin = 293.15;
	double surfacePa = 101325.;
	static Condition from( const Fill& fill ) {
		return { fill.data.material, std::round( double( fill.data.kelvin ) * 1000. ) / 1000.,
				 fill.data.surfacePa };
	}
	constexpr bool operator==( const Condition& ) const = default;
};
} // namespace engine::physics::thermo
