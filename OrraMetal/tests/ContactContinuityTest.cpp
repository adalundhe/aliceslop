// Public component and exchange APIs. The geometry is the stationary
// two-site fixture from ResidentCampaignTest. No asset or clock overrides.
#include "Game/Combat/Exchange.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
constexpr uint32_t actor = 4207, other = 4208;
void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Contact continuity prerequisite line " + std::to_string( p.line() ) );
}
Entity admit( Registry& world, uint32_t id ) {
	const auto e = world.create();
	check( world.bind( id, e ) );
	attachContact( world, e, id );
	return e;
}

struct Fixture {
	Registry world;
	Exchange x;
	Exchange::Binding binding = x.bind( &world );
	Receiver r{};
	Fixture() {
		for ( auto id : { actor, other, nell } )
			admit( world, id );
		x.select( actor );
		for ( auto& m : r.frame )
			m = matrix_identity_float4x4;
		r.gloves.body.put( applause::Receipt::Edging, { 18, 0, 114 }, 3.5f, anatomy::Carried );
		r.gloves.body.put( applause::Receipt::Trunk, { 0, 0, 114 }, 7.f, anatomy::Thorax );
	}
	bool pay( const Crossing& q ) {
		return q.arrived() && x.commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, q,
										{ {}, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, false );
	}
	void drop( uint32_t id, bool remove ) {
		const auto e = world.resolve( id );
		check( remove ? world.remove<ContactBody>( e ) : world.replace( e, ContactBody{ 9001 } ) );
	}
	void restore( uint32_t id, bool removed ) {
		const auto e = world.resolve( id );
		check( removed ? world.attach( e, ContactBody{ id } ) : world.replace( e, ContactBody{ id } ) );
	}
};

enum class Cut { Interval, Start, Finish };
void connected( uint32_t id, bool remove, Cut cut ) {
	Fixture f;
	auto& x = f.x;
	const auto sample = [&]( float position, bool armed, bool independent = false ) {
		x.begin( f.r, {}, SimulationTick );
		x.start();
		x.sample( 0, { position, 0, 114 }, 1.f, armed );
		const auto q = x.finish();
		const bool paid = f.pay( q );
		if ( independent ) {
			// Producer-owned trajectories still find geometry when only
			// the source changed. The connected transaction must reject it.
			Crossing trace;
			x.gather( trace, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 );
			check( trace.arrived() == ( id == actor ) );
			check( !x.ready() && !f.pay( trace ) && !f.pay( x.palm( trace, 0 ) ) );
		}
		x.finishFlights();
		check( x.delivered().count == unsigned( paid ) && x.returns().size() == unsigned( paid ) );
		return paid;
	};
	check( !sample( 35, false ) );
	const auto e = f.world.resolve( id );
	if ( cut == Cut::Interval )
		f.drop( id, remove );
	x.begin( f.r, {}, SimulationTick );
	if ( cut == Cut::Start )
		f.drop( id, remove );
	x.start();
	if ( cut == Cut::Start )
		f.restore( id, remove );
	x.sample( 0, { 35, 0, 114 }, 1, false );
	if ( cut == Cut::Finish )
		f.drop( id, remove );
	check( !x.finish().arrived() );
	x.finishFlights();
	if ( cut != Cut::Start )
		f.restore( id, remove );
	check( f.world.resolve( id ) == e );
	const bool paid = sample( -5, true, cut == Cut::Interval && id != other );
	check( paid == ( id == other ) && x.injuries( actor ).active() == paid );
	if ( paid )
		return;
	check( !sample( 35, false ) && sample( -5, true ) );
	check( x.returns().begin()->hit.serial == 1 );
}

// The first pose back can initialize the opposing probe. A fresh
// following interval can pay once, including after losing ownership.
void directed( uint32_t id, bool remove ) {
	Fixture f;
	auto& x = f.x;
	auto probe = [&]( float position, bool active ) {
		Receiver r{};
		r.action = { combat::Command::Cut, 19, active };
		r.frame[anatomy::bone( anatomy::Carried )] = matrix_identity_float4x4;
		for ( unsigned i = 0; i <= combat::spans; ++i )
			r.gloves.body.put( applause::Receipt::Edging,
							   { position, -32.f + 64.f * ( float( i ) / combat::spans ), 118.f },
							   combat::tipRadiusCm, anatomy::Carried );
		x.begin( r, {}, SimulationTick );
		const auto* ev = x.direct(
			r, actor, []( auto& scan ) { scan.probe( 0, V3{ 0, 1, 118 }, 1 ); },
			[]( unsigned ) {
				return Exchange::Surface{
					{ { 0, 2, 106 }, { -1, 0, 0 }, 4 }, { Medium::Skin, 9 }, matrix_identity_float3x3 };
			} );
		x.finishFlights();
		if ( ev )
			check( ev->hit.serial == 1 && ev->hit.stroke == 19 && ev->hit.recipient == actor );
		return bool( ev );
	};
	check( !probe( -12, false ) && !probe( -11, false ) );
	f.drop( id, remove );
	check( !probe( -8, false ) );
	f.restore( id, remove );
	check( !probe( 8, true ) && probe( -8, true ) );
	f.drop( id, remove );
	check( !probe( 8, true ) );
	f.restore( id, remove );
	check( !probe( -8, true ) && !probe( 8, true ) );
}

void detached( uint32_t id, bool remove ) {
	Fixture f;
	auto& x = f.x;
	const combat::Cover open{};
	const auto step = [&] {
		x.begin( f.r, {}, SimulationTick, []( uint32_t, combat::AnchorResponse& ) {}, &open );
		x.finishFlights();
		check( x.returns().empty() && !x.injuries( actor ).active() && !x.inFlight() );
		return x.delivered().count;
	};
	const Release spell{
		actor,
		{ impact::Object::Shade, Action::Strike, 1, { 8, 8 }, combat::Effect::Chill, impact::Delivery::Spell },
		{ 35, 0, 114 },
		{ -18, 0, 114 },
		1,
		1 };
	check( !step() && x.release( spell ) );
	f.drop( id, remove );
	if ( id == actor ) {
		// The released front owns its motion even when the emitter leaves.
		check( step() == 1 && x.delivered().addressed == f.world.resolve( nell ) );
	} else {
		// No recipient on two consecutive samples, then one seed pose.
		check( !step() && x.release( spell ) && !step() );
		f.restore( id, remove );
		check( x.release( spell ) && !step() && x.release( spell ) && step() == 1 );
	}
	const auto& hit = x.delivered().records[0];
	check( hit.source == actor && hit.recipient == nell && hit.serial == 1 &&
		   hit.shape.delivery == impact::Delivery::Spell );
}
} // namespace

int main() {
	for ( bool remove : { false, true } ) {
		for ( auto id : { actor, nell, other } ) {
			for ( auto cut : { Cut::Interval, Cut::Start, Cut::Finish } )
				connected( id, remove, cut );
			if ( id != other ) {
				directed( id, remove );
				detached( id, remove );
			}
		}
	}
}
