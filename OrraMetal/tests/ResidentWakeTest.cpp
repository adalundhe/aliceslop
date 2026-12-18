#include "Game/Combat/Cases.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident wake line " + std::to_string( p.line() ) );
}

constexpr uint32_t actor = 4207;
struct Fixture {
	Registry live;
	Cases cases;
	ContactBook book;
	Entity original;
	Fixture() : original( live.create() ) {
		check( live.bind( actor, original ) );
		attachContact( live, original, actor );
		Record low;
		low.vitals.life = 8000;
		cases.open( actor, original ).wounds = Injuries( low );
	}
	uint32_t step( const Registry* world, ResidentActivity posture = {} ) {
		cases.advance( SimulationTick, []( uint32_t, combat::AnchorResponse& ) { check( false ); }, book, world,
					   posture, {}, {} );
		return cases.get( actor ).vitals().life;
	}
};

// Restoring a previous Registry snapshot must invalidate a negative
// membership decision, even when the restored token was observed earlier.
void restore( bool removeOnly ) {
	Fixture f;
	Registry absent = f.live;
	if ( removeOnly )
		check( absent.remove<ContactBody>( f.original ) && absent.resolve( actor ) == f.original );
	else
		check( absent.destroy( f.original ) && !absent.resolve( actor ) );
	check( f.step( &absent ) == 8000 && !f.cases.pending() );
	check( f.step( &f.live ) == 8003 && f.cases.pending() == 1 );
	check( f.step( &absent ) == 8003 && !f.cases.pending() && !f.cases.get( actor ).atRest() );
	auto shadow = f;
	check( f.step( &f.live ) == 8006 && f.cases.get( actor ).atRest() );
	check( shadow.step( &absent ) == 8003 && !shadow.cases.pending() );
	check( shadow.step( &shadow.live, { .stroke = actor } ) == 8003 && !shadow.cases.get( actor ).atRest() );
	check( shadow.step( &shadow.live ) == 8006 && shadow.cases.digest() == f.cases.digest() );
}

void standalone() {
	Fixture f;
	Registry absent;
	check( f.step( &absent ) == 8000 && !f.cases.pending() );
	auto isolated = f;
	check( isolated.step( nullptr ) == 8003 && isolated.cases.get( actor ).atRest() );
	check( f.step( &absent ) == 8000 && !f.cases.get( actor ).atRest() );
	check( isolated.step( &absent ) == 8003 && !isolated.cases.pending() );
	check( isolated.step( nullptr ) == 8006 );
}
} // namespace

int main() {
	restore( false );
	restore( true );
	standalone();
}
