// From the project root, using the live models and campaign address rules:
// xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror OrraMetal/tests/ProcessionTest.cpp
//   OrraMetal/{Procession,Mourners,Players,Deep,Cast,City}.cpp -lz -o /tmp/orra-procession-check
#include "Game/Enemies/Procession.hpp"
#include <algorithm>
#include <source_location>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
namespace {
void Check( bool passed, const std::source_location& location = std::source_location::current() ) {
	if ( !passed )
		throw std::runtime_error( "Procession check failed on line " + std::to_string( location.line() ) );
}
constexpr float tick = 1.f / 120;
constexpr int beats[] = { 1, 2, 1, 2, 2, 1, 1, 2, 1, 2, 3, 1, 1, 2, 2, 1, 2, 2,
						  1, 2, 1, 2, 1, 1, 2, 1, 1, 2, 2, 2, 1, 2, 3, 2, 3, 2 };
static_assert( std::size( beats ) == Procession::types );
static_assert( sizeof( Procession::ReplayState ) <= 64 );

// Input to the encounter simulation, independent of the prompt text.
V3 NextPosition( int type, int answered, V3 p ) {
	switch ( type ) {
		case 3:
		case 15:
		case 35:
			p.x += .5f;
			break;
		case 4:
		case 8:
		case 12:
		case 21:
			p.x -= .333f;
			break;
		case 6:
		case 16:
		case 26:
			p.x = std::min( 375.f, p.x + 2.5f );
			break;
		case 7:
		case 19:
		case 27:
		case 31:
			p.y += std::clamp( ( answered % 2 ? -64.f : 64.f ) - p.y, -1.f, 1.f );
			break;
		case 18:
			p.y = std::min( 64.f, p.y + 1 );
			break;
		case 30:
			p.y = std::max( Procession::reviewStart( type ).y - 64.f, p.y - 1 );
			break;
		case 2:
		case 9:
		case 10:
		case 13:
		case 22:
		case 23:
		case 25:
		case 29:
		case 34:
			p.y += .75f;
			break;
	}
	return p;
}
struct Command {
	bool answer;
	V3 position;
	Procession::ReplayState after;
};
std::vector<Command> Record( Procession& game, int type ) {
	game.review( type );
	V3 p = Procession::reviewStart( type );
	game.step( 0, p );
	Check( !game.interact( p ) );
	int answered = 0;
	std::vector<Command> tape;
	for ( int i = 0; i < 120 * 12 && game.current() >= 0; ++i ) {
		auto state = game.Snapshot();
		Check( state.encounter == 300000 + type && state.type == type && state.beat == answered );
		Check( game.visible.size() == 1 && game.visible.front().name == Procession::name( type ) );
		if ( state.eligible ) {
			Check( game.visible.front().glow == 1 );
			Check( !game.interact( V3{ NAN, 0, 0 } ) );
			Check( game.interact( p ) );
			Check( !game.interact( p ) );
			++answered;
		}
		p = NextPosition( type, answered, p );
		game.step( tick, p );
		tape.push_back( { state.eligible, p, game.Snapshot() } );
	}
	Check( answered == beats[type] && game.current() == -1 && game.visible.empty() );
	auto final = game.Snapshot();
	Check( !final.eligible && final.beat == 0 && final.encounter == -1 );
	Check( final.reviewedMask == ( ( uint64_t{ 1 } << ( type + 1 ) ) - 1 ) );
	Check( game.CampaignVictories().none() && final.campaignVictories == 0 );
	return tape;
}

// An answer consumes the previous tick's eligible state, before movement.
size_t FirstMismatch( Procession& replay, int type, const std::vector<Command>& tape, size_t omit ) {
	replay.review( type );
	V3 p = Procession::reviewStart( type );
	replay.step( 0, p );
	for ( size_t i = 0; i < tape.size(); ++i ) {
		if ( tape[i].answer && i != omit )
			Check( replay.interact( p ) );
		p = tape[i].position;
		replay.step( tick, p );
		if ( replay.Snapshot() != tape[i].after )
			return i;
	}
	return tape.size();
}

void WinAtRest( Procession& game, V3 p, int key ) {
	game.step( 0, p );
	Check( game.Snapshot().encounter == key );
	for ( int i = 0; i < 720 && game.current() >= 0; ++i ) {
		if ( game.Snapshot().eligible )
			Check( game.interact( p ) );
		game.step( tick, p );
	}
	Check( game.current() == -1 && game.CampaignVictories().test( key ) );
}

void CheckInvalidInput( Procession& game ) {
	for ( float dt : { -tick, NAN } ) {
		auto before = game.Snapshot();
		bool rejected = false;
		try {
			game.step( dt, V3{} );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		Check( rejected && game.Snapshot() == before );
	}
}
// Exercise the same sparse body layout supplied to the live encounter.
// A single crossing starts a held response. Only Exchange delivers a hit.
void Hound( Procession& game ) {
	using R = applause::Receipt;
	Receiver caught{};
	for ( auto& m : caught.frame )
		m = matrix_identity_float4x4;
	auto& body = caught.gloves.body;
	body.put( R::Trunk, { 0, 0, 88 }, 12.2f, anatomy::Pelvis );
	for ( int i : { 0, 1 } ) {
		float y = i ? 8.8f : -8.8f;
		V3 a{ 0, y, 86 }, b{ 1.2f, y, 49.3f }, c{ -.8f, y, 10 };
		for ( int k = 0; k < 4; k++ )
			body.put( R::Legs, a + ( b - a ) * ( .25f * k ), 7.47f - .55f * k, 9 + 3 * i );
		for ( int k = 0; k <= 5; k++ )
			body.put( R::Legs, b + ( c - b ) * ( .2f * k ), 5.3f - .22f * k, k == 5 ? 11 + 3 * i : 10 + 3 * i );
	}
	for ( int sample : { 0, 1, 2 } ) {
		game.RestoreCampaignVictories( {} );
		game.review( 12 );
		game.step( 0, {}, caught );
		bool held = false;
		int contacts = 0, begins = 0;
		V3 p{};
		Check( !game.exhaust( {}, {} ).bounds.w );
		for ( int k = 1; k <= 320; k++ ) {
			if ( sample == 1 && k > 230 )
				p.x = -std::min( 65.f, ( k - 230 ) * 2.9f );
			if ( sample == 2 && k > 208 )
				p.y = std::min( 50.f, ( k - 208 ) * 2.7f );
			game.step( tick, p, caught );
			if ( k == 70 )
				Check( game.exhaust( {}, {} ).bounds.w > 0 );
			if ( k == 270 ) {
				Cast cast;
				game.RegisterContact( cast );
				auto pose = kiln::joints( game.visible.front().load, game.visible.front().phase );
				auto q = kiln::site( pose, 11 );
				auto at = V3{ 640 - q.x, -q.y, 0 };
				Check( simd_distance( at, cast.collide( at, at, 8 ) ) > 8 );
				V3 home{ 640, 0, 0 };
				Check( simd_distance( home, cast.collide( home, home, 8 ) ) < .001f );
			}
			Check( game.incoming().count == unsigned( game.struckPlayer() && !held ) );
			for ( const auto& h : game.incoming() ) {
				++contacts;
				Check( h.source == game.visible.front().instance && h.recipient == impact::nell );
				Check( h.valid() && anatomy::legSide( h.site.part ) >= 0 && k >= 246 && k <= 282 );
				Check( simd_length( h.contact.velocityMps ) > 0 &&
					   simd_length( h.contact.accelerationMps2 ) > 0 );
			}
			if ( game.struckPlayer() && !held )
				++begins;
			held = game.struckPlayer();
			if ( k <= 281 )
				Check( !game.Snapshot().eligible );
		}
		Check( sample == 0 ? begins == 1 && contacts == 1 : begins == 0 && contacts == 0 );
		Check( game.Snapshot().eligible == ( sample == 1 ) );
		Check( game.interact( p ) == ( sample == 1 ) );
		if ( sample == 1 ) {
			Check( game.afterimage() && !game.struckPlayer() && !game.exhaust( {}, {} ).bounds.w );
			Check( game.victories() == 1 && !game.incoming().count && game.enemyEvents().empty() );
		}
	}
}

// Both routes see the same moored subject. A one-tick excursion beyond
// the deck cannot reopen or reverse a wave, even after re-entering.
void Crossing( Procession& game ) {
	const auto start = Procession::reviewStart( 30 );
	const auto berth = quay::berth + V3{ 10000, 0, 0 };
	const V3 off = start + V3{ -232, 0, 0 };
	const V3 fare = start + V3{ 0, -67, 0 };
	using R = applause::Receipt;
	Receiver body{};
	for ( auto& f : body.frame )
		f = matrix_identity_float4x4;
	auto& sites = body.gloves.body;
	sites.put( R::Head, { 1, 0, 155 }, 10.f, anatomy::Head );
	sites.put( R::Trunk, { 0, 0, 112 }, 12.f, anatomy::Thorax );
	sites.put( R::Trunk, { 0, 0, 86 }, 14.f, anatomy::Pelvis );
	sites.put( R::Legs, { 7, 7, 48 }, 9.f, anatomy::ThighL );
	sites.put( R::Legs, { 4, -7, 24 }, 7.f, anatomy::CalfR );
	for ( int bail : { 0, 246, 301 } ) {
		game.RestoreCampaignVictories( {} );
		game.review( 30 );
		game.step( 0, start, body );
		Check( game.current() == 30 && simd_all( game.visible.at( 0 ).pos == berth ) );
		int hits = 0;
		float last = 0;
		for ( int k = 1; k < 624; ++k ) {
			game.step( tick, k == bail ? off : start, body );
			const auto& actor = game.visible.at( 0 );
			Check( actor.phase + .0001f >= last );
			last = actor.phase;
			if ( k == bail )
				Check( game.current() == -1 );
			if ( game.incoming().count ) {
				Check( game.incoming().records[0].shape.object == impact::Object::Water );
				hits += game.incoming().count;
			}
		}
		Check( hits == ( bail ? 0 : 1 ) );
	}
	game.RestoreCampaignVictories( {} );
	game.step( 0, fare, body );
	Check( game.current() == 30 && game.Snapshot().encounter == 60202 );
	for ( int k = 0; k < 425; ++k )
		game.step( tick, fare, body );
	Check( game.Snapshot().eligible );
	Check( !game.interact( off ) && !game.interact( start ) && game.interact( fare ) );
	const auto settled = game.CampaignVictories();
	Check( settled.test( 60202 ) && settled.count() == 1 );
	for ( int k = 1; k <= 263; ++k ) {
		game.step( tick, fare, body );
		Check( game.afterimage() && game.afterimage()->actor.action == 30 );
		Check( !game.incoming().count && game.current() != 30 );
	}
	Check( game.afterimage()->actor.load.strain.y < -.99f );
	game.step( tick, fare, body );
	Check( !game.afterimage() );
	game.RestoreCampaignVictories( settled );
	game.step( 0, fare, body );
	Check( game.current() != 30 && game.CampaignVictories() == settled );
}

void Campaign( Procession& game, Procession& other ) {
	// Two Jet Cameos at different addresses and a Glass Tide in the sewer.
	constexpr V3 street = { -18140, 50000, 0 }, otherStreet = { -38140, 60000, 0 },
				 sewer = { -17780, 17500, -1024 };
	game.RestoreCampaignVictories( {} );
	other.RestoreCampaignVictories( {} );
	WinAtRest( game, street, 64196 );
	WinAtRest( other, otherStreet, 64992 );
	Check( game.victories() == other.victories() && game.Snapshot() != other.Snapshot() );
	WinAtRest( game, sewer, 181396 );
	Check( game.Snapshot().campaignVictories == 2 );
	auto bits = game.CampaignVictories();
	other.RestoreCampaignVictories( {} );
	WinAtRest( other, sewer, 181396 );
	WinAtRest( other, street, 64196 );
	Check( other.Snapshot() == game.Snapshot() );
	other.RestoreCampaignVictories( {} );
	other.RestoreCampaignVictories( bits );
	Check( other.CampaignVictories() == bits && game.Snapshot() == other.Snapshot() );
	for ( V3 p : { street, sewer } ) {
		other.step( 0, p );
		Check( other.current() == -1 && !other.interact( p ) );
	}
	other.step( 0, otherStreet );
	auto before = other.Snapshot();
	Check( before.encounter == 64992 );
	// A story crossing cannot contain a campaign apparition. Reject the
	// entire update, including any valid bits preceding the bad address.
	bits.set( 64992 );
	bits.set( Procession::crossings + 150 * 400 + 200 );
	bool rejected = false;
	try {
		other.RestoreCampaignVictories( bits );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	Check( rejected && other.Snapshot() == before && other.CampaignVictories() == game.CampaignVictories() );
}
} // namespace

int main() {
	Procession game;
	game.load();
	Procession replay = game;
	CheckInvalidInput( game );
	for ( int type = 0; type < Procession::types; ++type ) {
		auto tape = Record( game, type );
		if ( type == 0 ) {
			size_t omitted =
				std::find_if( tape.begin(), tape.end(), []( const Command& c ) { return c.answer; } ) -
				tape.begin();
			Check( omitted < tape.size() && FirstMismatch( replay, type, tape, omitted ) == omitted );
			Check( replay.current() == 0 && replay.Snapshot().eligible && replay.victories() == 0 );
			printf( "First mismatch at omitted answer, zero-based input %zu\n", omitted );
		}
		Check( FirstMismatch( replay, type, tape, tape.size() ) == tape.size() );
		Check( replay.Snapshot() == game.Snapshot() && replay.victories() == type + 1 );
	}
	Hound( game );
	Crossing( game );
	Campaign( game, replay );
	puts( "All 36 rites, omitted answer, campaign addresses and restore passed" );
}
