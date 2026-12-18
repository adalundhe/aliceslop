// Physics: heat, phase change and waves on a liquid's surface.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Engine/Physics/Thermo/WaveModes.hpp"

using namespace engine::physics;

namespace {

// What thermo::charge and thermo::advance take, by the names they have there.
struct Parcel {
	// A place in thermo::catalog::all.
	int liquid = 0;
	double kelvin = 293.15, absolutePa = thermo::atmospherePa, massKg = 1., heatJ = 1.2e6;
};

// What thermo::modes::surface takes. Fresh water at 20 C, 5 cm deep.
struct Surface {
	double wavenumberPerM = 60., depthM = .05, gravityMps2 = 9.81;
	double densityKgM3 = 998.2, tensionNm = .0728, viscosityPaS = .001002;
};

const orra::bench::Bound thermal{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Thermo/Enthalpy.hpp", "Enthalpy balance across freezing and boiling" )
		.input<Parcel>()
		.names( "liquid", { "FreshWater", "Seawater", "Ethanol", "Glycerol", "Silicone20", "Silicone100" } )
		.limit( "kelvin", 253.15, 383.15 )
		.limit( "absolutePa", 1.e3, 1.e7 )
		.limit( "massKg", .01, 10. )
		.answer( []( const Parcel& in ) {
			const thermo::Profile& profile = thermo::catalog::all.at( size_t( in.liquid ) );
			return thermo::advance( profile, in.absolutePa,
									thermo::charge( profile, in.kelvin, in.absolutePa, in.massKg ), in.heatJ );
		} )
		.sweep( "heatJ", -6.e5, 2.5e6 );

	bind.at( "OrraMetal/Engine/Physics/Thermo/WaveModes.hpp", "Capillary-gravity wave dispersion and damping" )
		.input<Surface>()
		.limit( "depthM", .001, 10. )
		.limit( "viscosityPaS", 1.e-4, 2. )
		.answer( []( const Surface& in ) {
			return thermo::modes::surface( in.wavenumberPerM, in.depthM, in.gravityMps2, in.densityKgM3,
										   in.tensionNm, in.viscosityPaS );
		} )
		.sweep( "wavenumberPerM", 1., 4000. );
} };

} // namespace
