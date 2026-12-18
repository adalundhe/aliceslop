// Render: how many liquids a pass may read from the table it is handed.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/Visuals/LiquidTable.hpp"

namespace thermo = engine::physics::thermo;

namespace {

// A buffer of liquid records as a pass is handed one, and how many of them its uniforms say to read.
struct Table {
	uint32_t tableBytes = uint32_t( sizeof( thermo::LiquidSpeciesGpu ) ) * thermo::kLiquidSpeciesBuiltinCount;
	uint32_t requestedCount = thermo::kLiquidSpeciesBuiltinCount;
	// A stream of the game's own in place of the built-in catalogue.
	bool custom = false;
};

struct Counted {
	uint32_t boundCount = 0;
	// What a record takes, and how many the built-in catalogue has.
	uint32_t recordBytes = 0, builtinCount = 0;
};

const orra::bench::Bound liquidTable{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Visuals/LiquidTable.hpp", "Liquid table record count against buffer length" )
		.input<Table>()
		.limit( "tableBytes", 0, 16384 )
		.limit( "requestedCount", 0, 64 )
		.answer( []( const Table& in ) {
			return Counted{ engine::render::visuals::boundLiquidTableCount( in.tableBytes, in.requestedCount, in.custom ),
							uint32_t( sizeof( thermo::LiquidSpeciesGpu ) ), thermo::kLiquidSpeciesBuiltinCount };
		} )
		.sweep( "requestedCount", 0, 28 );
} };

} // namespace
