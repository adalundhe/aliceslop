#include "Game/Combat/Exchange.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cassert>
#include <cstdio>
using namespace orra;
using namespace orra::impact;
namespace {
constexpr uint32_t actor = 23125;
Receiver player( float x, combat::Sample action ) {
	Receiver r{};
	r.action = action;
	r.frame[anatomy::bone( anatomy::Carried )] = matrix_identity_float4x4;
	auto& body = r.gloves.body;
	for ( unsigned i = 0; i <= combat::spans; ++i ) {
		const float u = float( i ) / combat::spans;
		body.put( applause::Receipt::Edging, V3{ x, -32.f + 64.f * u, 118.f }, combat::tipRadiusCm,
				  anatomy::Carried );
	}
	return r;
}
const Event* step( Exchange& x, float offset, combat::Sample sample, uint32_t id = actor, float floor = 0,
				   bool removed = false, uint32_t unavailable = 0 ) {
	auto r = player( offset, sample );
	r.gloves.body.unavailable = unavailable;
	x.begin( r, V3{ floor, 0, 0 }, SimulationTick );
	x.select( id );
	const auto* result = x.direct(
		r, id,
		[&]( auto& scan ) {
			scan.probe( 0, V3{ 5, 1, 118 }, 1, !removed );
			scan.probe( 1, V3{ 0, 1, 118 }, 1, !removed );
		},
		[]( unsigned probe ) {
			const Location site{ V3{ float( probe ), 2, 106 }, V3{ -1, 0, 0 }, uint8_t( 3 + probe ) };
			const Part skin{ Medium::Skin, 9, 1, 1 };
			return Exchange::Surface{ site, skin, matrix_identity_float3x3 };
		} );
	assert( !x.delivered().count );
	if ( result )
		assert( x.returns().size() == 1 && result->hit.recipient == id );
	return result;
}
void fixed() {
	for ( unsigned i = 1; i <= unsigned( combat::Command::Point ); ++i ) {
		Exchange x;
		combat::Sample s{ combat::Command( i ), 9, false };
		for ( float p : { -12.f, -11.f, -8.f } )
			assert( !step( x, p, s ) );
		s.contact = true;
		auto* ev = step( x, 8, s );
		assert( ev && ev->hit.site.part == 4 && ev->hit.stroke == s.stroke && ev->hit.source == nell );
		assert( ev->hit.contact.velocityMps.x > 0 && ev->hit.contact.normal.x > .99f );
		assert( ev->hit.contact.accelerationMps2.x > 0 );
		assert( !step( x, -8, s ) );
		assert( !step( x, 8, s, actor + 1 ) );
		assert( !step( x, -8, s, actor + 1 ) );
		assert( !step( x, 8, s, actor ) );
		std::printf( "move %u produced one directed event\n", i );
	}
}
void authority() {
	// A caller may retain an active sample after the attachment loses
	// authority. Ordinary probes must use the same rule as indexed faces.
	for ( auto site : { anatomy::Carried, anatomy::CuffL } ) {
		Exchange x;
		combat::Sample s{ combat::Command::Cut, 18, false };
		for ( float p : { -12.f, -11.f, -8.f } )
			assert( !step( x, p, s ) );
		s.contact = true;
		const auto* first = step( x, 8, s, actor, 0, false, 1u << site );
		if ( site == anatomy::CuffL ) {
			assert( first && first->hit.stroke == s.stroke );
			continue;
		}
		assert( !first && !x.sampling() && !x.returns().size() && !x.injuries( actor ).active() );
		// A fresh interval may connect. The disabled pose cannot seed it.
		assert( !step( x, -8, s ) );
		const auto* next = step( x, 8, s );
		assert( next && next->hit.stroke == s.stroke && next->hit.serial == 1 );
	}
}
void generationCuts() {
	for ( int replace = 0; replace < 2; ++replace ) {
		Registry world;
		auto bind = [&]( uint32_t key ) {
			const auto e = world.create();
			assert( world.bind( key, e ) );
			attachContact( world, e, key );
			return e;
		};
		auto owner = bind( nell );
		auto target = bind( actor );
		const auto replaceHandle = [&] {
			const auto before = replace ? target : owner;
			world.destroy( before );
			( replace ? target : owner ) = bind( replace ? actor : nell );
			assert( before != ( replace ? target : owner ) );
		};
		Exchange x;
		const auto binding = x.bind( &world );
		combat::Sample s{ combat::Command::Cut, 19, false };
		for ( float p : { -12.f, -11.f, -8.f } )
			assert( !step( x, p, s ) );
		s.contact = true;
		replaceHandle();
		assert( !step( x, 8, s ) );
		// The next uninterrupted interval is valid. Evidence from the
		// prior generation cannot be used to accelerate this sample.
		const auto* hit = step( x, -8, s );
		assert( hit && hit->hit.stroke == 19 );
		replaceHandle();
		assert( !step( x, 8, s ) && !step( x, -8, s ) );

		s.stroke = 20;
		s.contact = false;
		for ( float p : { -16.f, -10.f, -8.f } )
			assert( !step( x, p, s ) );
		s.contact = true;
		const auto r = player( 8, s );
		x.begin( r, {}, SimulationTick );
		replaceHandle();
		bool sampled = false;
		const auto* event = x.direct(
			r, actor, [&]( auto& ) { sampled = true; }, []( unsigned ) { return Exchange::Surface{}; } );
		assert( !event && !sampled );
	}
}
void rejected() {
	for ( unsigned mode = 0; mode < 6; ++mode ) {
		Exchange x;
		combat::Sample s{ combat::Command::Cut, 8, false };
		for ( float p : { -14.f, -10.f, -8.f } )
			assert( !step( x, p, s ) );
		s.contact = mode != 0;
		if ( mode == 1 )
			s.move = combat::Command::HighReturn;
		if ( mode == 2 )
			s.stroke = 0;
		assert( !step( x, 8, s, mode == 3 ? actor + 1 : actor, mode == 4 ? 301 : 0, mode == 5 ) );
	}
	Exchange x;
	combat::Sample overlap{ combat::Command::Cut, 3, false };
	for ( float p : { -1.f, -1.f, -1.f } )
		assert( !step( x, p, overlap ) );
	overlap.contact = true;
	assert( !step( x, -4, overlap ) );
}
} // namespace
int main() {
	fixed();
	authority();
	generationCuts();
	rejected();
	std::puts( "Directed contact passed" );
}
