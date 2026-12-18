#include "Game/Physics/LensFlux.hpp"
#include "Game/Physics/Shelter.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
float mass( const field::Catchment& c ) {
	double m = 0;
	for ( const auto& b : c )
		m += b.kgM2S;
	return float( m );
}
struct Screen {
	static constexpr float shelterFloorCm = -300.f;
	template <class Box, class Plane> void forEachShelter( Box box, Plane ) const {
		box( V2{ -450, -100 }, V2{ -25, 100 }, 345.f, 0.f );
	}
};
} // namespace
int main() {
	field::Column field;
	field::Forcing front{ { 4, 0, 0 }, earth, 1, 0, 0, 8, .70f };
	field.condition( front );
	const V3 p{ 0, 0, 110 }, up{ 0, 0, 1 }, wind{ -1, 0, 0 };
	auto clear = []( V3, V3 ) { return false; };
	const auto normal = field::incident( field, p, {}, up, clear );
	float fixed = mass( normal );
	check( std::abs( fixed - FOrraPrecipitation::LiquidKgM2S( 1.f ) ) < 1.e-8f, "flux changed in crosswind" );
	const auto head = field::incident( field, p, {}, wind, clear );
	const auto moving = field::incident( field, p, V3{ -4, 0, 0 }, wind, clear );
	const auto drift = field::incident( field, p, V3{ 4, 0, 0 }, wind, clear );
	const auto back = field::incident( field, p, {}, -wind, clear );
	check( !mass( back ) && !mass( drift ) && mass( head ) > 0, "back face interception" );
	for ( unsigned i = 0; i < normal.size(); ++i ) {
		check( head[i].radiusCm == field.bands[i].radiusCm && normal[i].kgM2S > 0, "lost bin" );
		check( moving[i].dropsM2S == 2 * head[i].dropsM2S, "wrong frame of reference" );
	}
	Shelter roof;
	roof.load( Screen{}, {} );
	auto blocker = [&]( V3 from, V3 to ) { return roof.blocked( to ) || roof.crosses( from, to ); };
	const auto overhang = field::incident( field, p, {}, wind, blocker );
	check( !roof.blocked( p ) && !mass( overhang ), "incoming path through eave" );
	check( !mass( field::incident( field, p, V3{ -16, 0, 0 }, wind, blocker ) ), "receiver dragged the world" );
	check( mass( field::incident( field, p + V3{ 0, 200, 0 }, {}, wind, blocker ) ) == mass( head ),
		   "clear band suppressed" );
	check( !mass( field::incident( field, p + V3{ -400, 0, 0 }, {}, wind, blocker ) ), "under roof" );
	auto frozen = front;
	frozen.rain = 0;
	frozen.snow = 1;
	field.condition( frozen );
	check( !mass( field::incident( field, p, {}, up, clear ) ), "solid ice charged as liquid" );
	std::printf(
		"Exposure kg/m²/s horizontal %.9f, stationary vertical %.9f moving %.9f leeward and shelter zero\n",
		fixed, mass( head ), mass( moving ) );
}
