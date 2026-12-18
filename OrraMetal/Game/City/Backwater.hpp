#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/City/City.hpp"
#include <array>

// Construction survey in centimetres from the low corner of the parcel.
// A head basin has a short lighter landing and a timber stop-plank pen.
// Their water is continuous with the main pound. No LOD or weather
// decision changes the plan, the aperture, or any submerged dimensions.
namespace orra::environment {
struct Backwater {
	struct Solid {
		V2 lo, hi;
		float top;
		V2 centre() const { return ( lo + hi ) * .5f; }
		V2 span() const { return hi - lo; }
		bool contains( V2 p ) const { return simd_all( p >= lo ) && simd_all( p <= hi ); }
		std::array<V2, 4> outline() const { return { lo, V2{ hi.x, lo.y }, hi, V2{ lo.x, hi.y } }; }
	};
	static constexpr unsigned first = 200;
	static constexpr unsigned count = 6;
	static constexpr unsigned faceCount = 26;
	static constexpr float sill = 1765.5f;
	static bool present( const City::Reach& r ) { return r.left > 0 && r.right > r.left && r.east > 3970; }
	// Three bearings and one detached timber fender. The latter has a
	// clear path for the incident disturbance to pass on either side.
	static constexpr std::array<Solid, 4> piles = { { { { 2892, 2012 }, { 2928, 2048 }, -13 },
													  { { 3116, 2012 }, { 3152, 2048 }, -13 },
													  { { 3272, 2012 }, { 3308, 2048 }, -13 },
													  { { 3180, 2260 }, { 3240, 2320 }, 59 } } };
	static constexpr Solid landing{ { 2850, sill }, { 3350, 2080 }, 8 };
	static constexpr float underside = -13;
	// The western limb and upstream return meet. One concave outline,
	// two nonoverlapping rectangular contact prisms, no hydraulic
	// partition through the corner. The entrance is on the east face.
	static constexpr Solid west{ { 3440, sill }, { 3496, 2094 }, 4 };
	static constexpr Solid north{ { 3496, 2038 }, { 3904, 2094 }, 4 };
	static constexpr Solid east{ { 3848, sill }, { 3904, 1924 }, 4 };
	static constexpr std::array<V2, 6> turn{ west.lo,  V2{ west.hi.x, west.lo.y },
											 north.lo, V2{ north.hi.x, north.lo.y },
											 north.hi, V2{ west.lo.x, west.hi.y } };
	static_assert( west.hi.x == north.lo.x && west.hi.y == north.hi.y && west.top == north.top );
	static_assert( north.lo.y - east.hi.y == 114 && east.hi.x == north.hi.x );
	static_assert( piles[0].top == underside && piles[1].top == underside && piles[2].top == underside );
	template <class F> static void sections( F&& visit ) {
		unsigned member = first;
		for ( auto& pier : piles )
			visit( member++, pier.outline(), pier.top );
		visit( member++, turn, west.top );
		visit( member, east.outline(), east.top );
	}
};
} // namespace orra::environment

namespace game::orra::city {

struct BackwaterConfig {
	uint32_t firstMemberId = 200u;
	uint32_t memberCount = 6u;
	uint32_t faceCount = 26u;
	float sillCm = 1765.5f;
	float minEastReachCm = 3970.f;
	float undersideCm = -13.f;
	float fenderTopCm = 59.f;
	float landingTopCm = 8.f;
	float penWallTopCm = 4.f;
	float penEntranceGapCm = 114.f;

	[[nodiscard]] static ::engine::core::ConfigResult<BackwaterConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		BackwaterConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.firstMemberId = r.requireUint( "first_member_id", 1u, 100000u );
		cfg.memberCount = r.requireUint( "member_count", 1u, 64u );
		cfg.faceCount = r.requireUint( "face_count", 1u, 256u );
		cfg.sillCm = r.requireFloat( "sill_cm", 0.f, 5000.f );
		cfg.minEastReachCm = r.requireFloat( "min_east_reach_cm", 0.f, 5000.f );
		cfg.undersideCm = r.requireFloat( "underside_cm", -500.f, 500.f );
		cfg.fenderTopCm = r.requireFloat( "fender_top_cm", -500.f, 500.f );
		cfg.landingTopCm = r.requireFloat( "landing_top_cm", -500.f, 500.f );
		cfg.penWallTopCm = r.requireFloat( "pen_wall_top_cm", -500.f, 500.f );
		cfg.penEntranceGapCm = r.requireFloat( "pen_entrance_gap_cm", 10.f, 1000.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<BackwaterConfig>( std::move( status ).error() );
		return ::engine::core::configOk<BackwaterConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const BackwaterConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<BackwaterConfig>( "City/Backwater" );
	}
};

} // namespace game::orra::city
