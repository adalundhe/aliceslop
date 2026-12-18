// Camera, film and filters: how a film stock prints an exposure, and what a polarizing filter does to glare and sky.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"

#include <cmath>
#include <numbers>

using namespace engine::camera;

namespace {

constexpr float pi = std::numbers::pi_v<float>;

[[nodiscard]] constexpr float radians( float degrees ) { return degrees * pi / 180.f; }

// A grey card's exposure, in stops from middle grey (18 %), on the stock chosen; the rest of the film's settings are
// the project's default film.
struct Exposure {
	FilmStockId stock = FilmStockId::KodakVision3_500T;
	float exposureStops = 0.f;
	// A colour cast on the scene, to see how the stock bends one.
	simd_float3 sceneTint{ 1.f, 1.f, 1.f };
};

struct Printed {
	simd_float3 printRgb{}, sceneLinearRgb{};
};

struct Polarized {
	float incidenceDeg = 53.f, polarizerRotationDeg = 0.f, viewToSunDeg = 90.f;
};

struct Glare {
	float surfaceDolp = 0.f, brewsterAngleDeg = 0.f, malusTransmission = 0.f, skyDolp = 0.f;
};

const orra::bench::Bound film{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/OpticalFiltersAndFilm.hpp", "Film stock print response to exposure" )
		.config<OpticalFiltersAndFilmConfig>()
		.input<Exposure>()
		.limit( "exposureStops", -12., 12. )
		.answer( []( const OpticalFiltersAndFilmConfig& config, const Exposure& in ) {
			FilmStockState state = config.defaultFilm;
			state.stockId = in.stock;
			const simd_float3 scene = .18f * std::exp2( in.exposureStops ) * in.sceneTint;
			return Printed{ evaluateFilmStockCpu( scene, state ), scene };
		} )
		.sweep( "exposureStops", -7., 9. );

	bind.at( "OrraMetal/Engine/Camera/OpticalFiltersAndFilm.hpp", "Polarizer against surface glare and skylight", "Polarizer" )
		.config<OpticalFiltersAndFilmConfig>()
		.input<Polarized>()
		.limit( "incidenceDeg", 0., 90. )
		.limit( "polarizerRotationDeg", -180., 180. )
		.limit( "viewToSunDeg", 0., 180. )
		.answer( []( const OpticalFiltersAndFilmConfig& config, const Polarized& in ) {
			const float turn = radians( in.viewToSunDeg );
			return Glare{ fresnelSurfaceDolp( radians( in.incidenceDeg ), config.defaultPolarizerIor ),
						  brewsterAngleRad( config.defaultPolarizerIor ) * 180.f / pi,
						  polarizerMalusTransmission( radians( in.polarizerRotationDeg ), config.defaultPolarizerEfficiency ),
						  rayleighSkyDolp( simd_float3{ std::cos( turn ), std::sin( turn ), 0.f }, simd_float3{ 1.f, 0.f, 0.f } ) };
		} )
		.sweep( "incidenceDeg", 0., 89. );
} };

} // namespace
