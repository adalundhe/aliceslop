#include "Game/Audio/Sound.hpp"
#include <source_location>
#include <cstdio>
using namespace orra;
namespace {
using namespace orra::impact;
using namespace orra::combat;
void check( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Impact audio line " + std::to_string( line.line() ) );
}
Events contact( uint64_t id, Medium surface = Medium::Skin, impact::Object object = impact::Object::Guard,
				float sign = 1.f, float fraction = .25f, bool shared = false ) {
	Hit h;
	h.source = sign > 0 ? nell : 43;
	h.recipient = sign > 0 ? 43 : nell;
	h.serial = id;
	h.shape = { object, Action::Strike, 6.f, { 5.f, 7.f } };
	h.contact = { { 0, 0, 152 }, { 0, sign, 0 }, { 0, 6 * sign, 0 }, {}, fraction };
	h.site = { {}, { 0, -sign, 0 }, 1 };
	if ( shared )
		h.share = { 20, 0, 30, 16 };
	Injuries state;
	Events out;
	auto event = out.apply( state, h, { surface, 7.f } );
	check( event && event->surface == surface );
	return out;
}
void timbre( const auto& render ) {
	Registry world;
	const auto camera = world.create();
	attachImpactListener( world, camera );
	const HearImpact::Services ear{ { 0, 0, 152 }, { 0, 1 } };
	const Context<HearImpact::Services> ctx{ world, ear };
	auto event = *contact( 21 ).begin();
	event.response.strain = 1;
	const auto owner = event.hit.recipient;
	const auto address = Placement{ 0, owner, 712 };
	const auto read = hearImpact( camera, event );
	const auto plain = read.run( ctx ).value();
	check( plain.pitch == 0 && plain.damping == 0 && plain.stress == 255 );
	const auto receiver = world.create();
	check( world.bind( owner, receiver ) && read.run( ctx ).value() == plain );
	check( world.attach( receiver, address ) );
	const auto varied = read.run( ctx ).value();
	const auto& resource = resources::ImpactTone::Skin;
	const auto key = address.on( resource.uuid, 1u + event.hit.site.part );
	check( varied.pitch == int( key.pick( 0x7069746368ULL, 15 ) ) - 7 &&
		   unsigned( varied.damping ) == 8 + key.pick( 0x6c6f7373ULL, 8 ) );
	auto unchanged = varied;
	unchanged.pitch = 0;
	unchanged.damping = 0;
	check( unchanged == plain && render( varied ) != render( plain ) );
	auto dry = varied;
	dry.damping = 0;
	check( render( varied ) != render( dry ) );

	// Repeated commits preserve the part's voice. An unrelated higher
	// stress contact cannot leave invented wear on the next note.
	event.hit.serial += 100;
	check( hearImpact( camera, event ).run( ctx ).value() == varied );
	auto otherPart = event;
	otherPart.hit.site.part = 0;
	otherPart.surface = Medium::Glass;
	const auto glass = hearImpact( camera, otherPart ).run( ctx ).value();
	const auto firstPart = address.on( resources::ImpactTone::Glass.uuid, 1 );
	check( glass.target == Medium::Glass && glass.pitch == int( firstPart.pick( 0x7069746368ULL, 15 ) ) - 7 &&
		   unsigned( glass.damping ) == 8 + firstPart.pick( 0x6c6f7373ULL, 8 ) );
	event.response.strain = event.response.fracture = 0;
	event.response.local = .001f;
	event.disabled = event.separated = false;
	const auto soft = hearImpact( camera, event ).run( ctx ).value();
	check( soft.pitch == varied.pitch && !soft.damping && read.run( ctx ).value() == varied );
	event.surface = Medium::Count;
	check( !hearImpact( camera, event ).run( ctx ) );
	check( world.destroy( receiver ) && read.run( ctx ).value() == plain );
	const auto replacement = world.create();
	check( replacement != receiver && world.bind( owner + 1, replacement ) &&
		   world.attach( replacement, Placement{ 0, owner + 1, 712 } ) && read.run( ctx ).value() == plain );
	const auto restored = world.create();
	check( restored.index != receiver.index && world.bind( owner, restored ) &&
		   world.attach( restored, address ) && read.run( ctx ).value() == varied );
	const Registry replay = world;
	check( read.run( Context<HearImpact::Services>{ replay, ear } ).value() == varied );

	bool different = false;
	for ( uint32_t id = 1024; id < 1040; ++id ) {
		const auto other = world.create();
		check( world.bind( id, other ) && world.attach( other, Placement{ 0, id, 712 } ) );
		auto sample = *contact( 21 ).begin();
		sample.hit.recipient = id;
		sample.response.strain = 1;
		const auto voice = hearImpact( camera, sample ).run( ctx ).value();
		different |= voice.pitch != varied.pitch && render( voice ) != render( varied );
	}
	check( different );

	ImpactTrack track;
	auto cursor = track.opening();
	const auto pair = contact( 22, Medium::Skin, impact::Object::Guard, 1, .25f, true );
	const auto reverse = contact( 22, Medium::Iron, impact::Object::Palm, -1, .25f, true );
	track.observe( world, camera, {}, pair, ear.earCm, 0, 1. / 120 );
	track.observe( world, camera, reverse, {}, ear.earCm, 0, 1. / 120 );
	SoundMix mix{};
	mix.live = true;
	mix.impacts = track.snapshot( cursor );
	auto expected = hearImpact( camera, *pair.begin() ).run( ctx ).value();
	expected.offset = 100;
	check( mix.impacts.end == 1 && mix.impacts.notes[0] == expected );
	SoundDSP film, live;
	std::array<float, 800> a{}, b{}, c{}, d{};
	film.Render( mix, a.data(), b.data(), a.size() );
	live.Render( mix, c.data(), d.data(), 81 );
	live.Render( mix, c.data() + 81, d.data() + 81, c.size() - 81 );
	check( a == c && b == d );
}
void callbackTiming() {
	Registry world;
	const auto camera = world.create();
	attachImpactListener( world, camera );
	const V3 ear{ 0, 0, 152 };
	const auto first = contact( 1 ), second = contact( 2, Medium::Glass );
	const auto step = [&]( ImpactTrack& track, const Events& in, const Events& out, double dt = 1. / 120 ) {
		track.observe( world, camera, in, out, ear, 0, dt );
	};
	ImpactTrack track;
	auto reader = track.opening(), film = reader;
	step( track, {}, first );
	const auto a = track.snapshot( reader );
	const auto repeat = track.snapshot( reader );
	check( a.end == 1 && a.notes[0].offset == 100 && repeat.notes == a.notes );
	step( track, {}, second );
	const auto b = track.snapshot( reader ), pair = track.snapshot( film );
	check( b.end == 2 && b.notes == pair.notes && pair.notes[1].offset == 500 );

	// Keep a genuine reply bell sounding throughout the same comparison.
	// Its stroke number can equal the first contact ID without replacing it.
	ReplyChime bell;
	SoundListener listener;
	const auto listen = [&] { return listener.Listen( "Bell Street", false, 0, 0, bell ); };
	const auto quiet = listen();
	const ReplyCue cue{ 5, { 640, 0 }, true, true };
	bell.Observe( {}, 0, cue, {} );
	const auto room = listen();
	bell.Observe( {}, 0, cue, {} );
	check( !quiet.stroke && room.stroke == 1 && listen() == room && !room.impacts.end );
	const auto sound = [&]( const ImpactMix& score ) {
		auto mix = room;
		mix.impacts = score;
		return mix;
	};
	using Stereo = std::array<std::array<float, 1200>, 2>;
	const auto render = []( const SoundMix& mix ) {
		SoundDSP dsp;
		Stereo out{};
		dsp.Render( mix, out[0].data(), out[1].data(), out[0].size() );
		return out;
	};
	const auto expected = render( sound( pair ) ), bellOnly = render( room );
	check( render( quiet ) != bellOnly && expected != bellOnly );
	for ( size_t i = 0; i <= 100; ++i ) {
		const bool same = expected[0][i] == bellOnly[0][i] && expected[1][i] == bellOnly[1][i];
		check( same == ( i < 100 ) );
	}
	const auto split = [&]( const ImpactMix& one, const ImpactMix& two, size_t at, bool overwrite ) {
		ListenerSnapshots feed;
		SoundDSP dsp;
		Stereo out{};
		if ( overwrite )
			feed.publish( sound( a ) );
		feed.publish( sound( one ) );
		// No intervening publication. Both callbacks consume the first window.
		dsp.Render( feed.read(), out[0].data(), out[1].data(), 37 );
		dsp.Render( feed.read(), out[0].data() + 37, out[1].data() + 37, at - 37 );
		feed.publish( sound( two ) );
		dsp.Render( feed.read(), out[0].data() + at, out[1].data() + at, out[0].size() - at );
		return out;
	};
	check( split( repeat, b, 81, true ) == expected );
	check( split( a, b, 81, false ) == expected );
	check( split( a, b, 400, false ) == expected );
	check( split( a, b, 447, false ) == expected );
	auto late = pair;
	late.notes[1].offset = 560;
	check( split( a, b, 560, false ) == render( sound( late ) ) );
	// A published hold spends the rest of the audio block in the same pose.
	auto held = pair;
	held.through = 1200;
	held.notes[1].offset = 900;
	check( split( repeat, b, 800, true ) == render( sound( held ) ) );

	// Both later contacts are already overdue when delivered. Splitting
	// the second callback must not shift the third onset.
	step( track, {}, contact( 3 ) );
	const auto c = track.snapshot( reader );
	const auto stalled = [&]( size_t cut ) {
		SoundDSP dsp;
		Stereo out{};
		dsp.Render( sound( a ), out[0].data(), out[1].data(), 800 );
		dsp.Render( sound( b ), out[0].data() + 800, out[1].data() + 800, cut );
		dsp.Render( sound( b ), out[0].data() + 800 + cut, out[1].data() + 800 + cut, 120 - cut );
		dsp.Render( sound( c ), out[0].data() + 920, out[1].data() + 920, 280 );
		return out;
	};
	auto available = c;
	available.from = 0;
	available.notes[1].offset = 800;
	available.notes[2].offset = 920;
	check( stalled( 120 ) == render( sound( available ) ) && stalled( 37 ) == stalled( 120 ) );

	// An inbound contact is committed one interval later. Preserve its
	// original time if still available, otherwise use the first writable sample.
	ImpactTrack incoming;
	auto incomingReader = incoming.opening();
	step( incoming, {}, {} );
	const auto none = incoming.snapshot( incomingReader );
	step( incoming, first, second );
	const auto delayed = incoming.snapshot( incomingReader );
	check( split( none, delayed, 81, false ) == expected );
	auto overdue = pair;
	overdue.notes[0].offset = 400;
	check( split( none, delayed, 400, false ) == render( sound( overdue ) ) );

	// 1.75 * 48000 / 144 is 583.333 samples. Rounding the span
	// before placing the crossing incorrectly yields sample 584.
	ImpactTrack fractional;
	auto start = fractional.opening();
	const auto quarterToEnd = []( uint64_t id ) {
		return contact( id, Medium::Skin, impact::Object::Guard, 1, .75f );
	};
	step( fractional, {}, {}, 1. / 144 );
	step( fractional, {}, quarterToEnd( 2 ), 1. / 144 );
	step( fractional, quarterToEnd( 1 ), {}, 1. / 144 );
	const auto same = fractional.snapshot( start );
	check( same.end == 2 && same.notes[0].offset == 583 && same.notes[1].offset == 583 );

	ImpactTrack longTake;
	auto full = longTake.opening();
	step( longTake, {}, {}, 1 );
	step( longTake, {}, quarterToEnd( 3 ), 1 );
	auto opening = longTake.opening();
	const auto rolled = longTake.snapshot( full );
	check( rolled.through == 96000 && rolled.origin() + rolled.notes[0].offset == 84000 );
	step( longTake, {}, quarterToEnd( 4 ) );
	const auto fresh = longTake.snapshot( opening );
	check( fresh.opening == 1 && fresh.end == 1 && fresh.through == 400 && fresh.notes[0].offset == 300 );
}
void test() {
	Registry world;
	auto camera = world.create();
	attachImpactListener( world, camera );
	const HearImpact::Services ear{ { 0, 0, 152 }, { 0, 1 } };
	auto read = [&]( const Event& e ) {
		return camera.send( HearImpact{ e } ).run( Context<HearImpact::Services>{ world, ear } );
	};
	const auto a = contact( 1 );
	const auto b = contact( 1, Medium::Skin, impact::Object::Guard, -1 );
	auto event = *a.begin();
	const auto first = read( event ).value(), other = read( *b.begin() ).value();
	check( first.right > first.left && first.right == other.left && other.right == first.left );
	check( first.source == Medium::Iron && first.target == Medium::Skin );
	auto render = []( ImpactAccent pulse ) {
		ImpactMix mix{};
		mix.end = 1;
		mix.notes[0] = pulse;
		ImpactVoices<ambience::Mode> voice;
		std::array<float, 512> buffer{};
		check( voice.begin( mix, buffer.size() ) );
		for ( auto& left : buffer ) {
			float right = 0;
			voice.add( left, right );
		}
		return buffer;
	};
	auto altered = first;
	altered.source = Medium::Wood;
	check( render( first ) != render( altered ) );
	altered = first;
	altered.target = Medium::Wood;
	check( render( first ) != render( altered ) );
	event.hit.shape.action = Action::Deflect;
	const auto turned = read( event ).value();
	event.hit.shape.action = Action::Strike;
	event.response.outcome.guard = Guard::Blocked;
	const auto blocked = read( event ).value();
	check( blocked.brightness < first.brightness && first.brightness < turned.brightness );
	check( render( blocked ) != render( turned ) );
	check( read( *contact( 2, Medium::Textile ).begin() ).value().target == Medium::Textile );
	check( read( *contact( 2, Medium::Skin, impact::Object::Glass ).begin() ).value().source == Medium::Glass );
	event.response.outcome.guard = Guard::Broken;
	check( read( event ).value().stress == 255 && first.stress < 255 );
	event.response.transfer.energyJ = 1.e30f;
	const auto loud = read( event ).value();
	event.response.transfer.energyJ = 1600;
	check( loud == read( event ).value() && loud.right > first.right );
	event.response.transfer.energyJ = NAN;
	check( !read( event ) );
	event = *a.begin();
	event.response.transfer.impulseNs = -event.response.transfer.impulseNs;
	check( !read( event ) );
	event = *a.begin();
	event.surface = Medium::Count;
	check( !read( event ) );
	event = *a.begin();
	event.hit.serial = 0;
	check( !read( event ) );
	event = *a.begin();
	event.hit.shape = { impact::Object::Shade, Action::Strike,		 0, {},
						combat::Effect::Curse, impact::Delivery::Hex };
	check( !read( event ) );
	event = *a.begin();
	event.hit.contact.velocityMps = -event.hit.contact.velocityMps;
	check( !read( event ) );

	ImpactTrack track;
	auto cursor = track.opening();
	auto publish = [&]( const Events& arriving, const Events& outgoing ) {
		track.observe( world, camera, arriving, outgoing, {}, 0, 1. / 120 );
	};
	auto pair = contact( 7, Medium::Skin, impact::Object::Guard, 1, .25f, true );
	auto delayed = contact( 7, Medium::Iron, impact::Object::Palm, -1, .25f, true );
	publish( {}, pair );
	publish( contact( 6 ), contact( 9 ) );
	const auto score = track.snapshot( cursor );
	check( score.end == 3 && score.notes[0].offset == 100 && score.notes[1].offset == 100 &&
		   score.notes[2].offset == 500 );
	publish( delayed, pair );
	check( track.snapshot( cursor ).end == 3 );
	auto opening = track.opening();
	check( track.snapshot( opening ).end == 0 );
	publish( contact( 8 ), contact( 10 ) );
	check( track.snapshot( cursor ).end == 5 && track.snapshot( opening ).end == 2 );

	// A truly adjacent reciprocal must be silent even with a second source.
	ImpactTrack adjacent;
	auto reader = adjacent.opening();
	adjacent.observe( world, camera, {}, pair, {}, 0, 1. / 120 );
	adjacent.observe( world, camera, delayed, contact( 9 ), {}, 0, 1. / 120 );
	check( adjacent.snapshot( reader ).end == 2 );
	// One delayed player receipt can trail many silent support records.
	// Its distinct serial must survive, while the shared pair stays paid.
	ImpactTrack sparse;
	auto sparseReader = sparse.opening();
	sparse.observe( world, camera, {}, pair, {}, 0, 1. / 120 );
	const auto lateActor = contact( 80 );
	sparse.late( world, camera, { lateActor.begin(), lateActor.size() }, {}, 0 );
	const auto earlyPlayer = contact( 6, Medium::Iron, impact::Object::Palm, -1 );
	sparse.observe( world, camera, earlyPlayer, {}, {}, 0, 1. / 120 );
	const auto sparseMix = sparse.snapshot( sparseReader );
	check( sparseMix.end == 3 && sparseMix.notes[2].offset == 100 );
	sparse.observe( world, camera, delayed, pair, {}, 0, 1. / 120 );
	check( sparse.snapshot( sparseReader ).end == 3 );
	for ( uint64_t id = 81; id <= 96; ++id )
		sparse.observe( world, camera, {}, contact( id ), {}, 0, 1. / 120 );
	sparse.observe( world, camera, earlyPlayer, pair, {}, 0, 1. / 120 );
	check( sparse.snapshot( sparseReader ).end == 19 );
	ImpactTrack mixed;
	auto start = mixed.opening();
	mixed.observe( world, camera, {}, {}, {}, 0, 1. / 120 );
	mixed.observe( world, camera, contact( 2 ), contact( 3 ), {}, 0, 1. / 60 );
	const auto split = mixed.snapshot( start );
	check( split.notes[0].offset == 100 && split.notes[1].offset == 600 );

	// No reciprocal or tissue damage is published for a detached turn.
	ImpactTrack released;
	impact::Event turn = *a.begin();
	turn.hit.shape.delivery = impact::Delivery::Spell;
	turn.hit.serial = 12;
	const auto physical = turn.response.transfer;
	turn.response = {};
	turn.response.transfer = physical;
	turn.response.outcome.guard = Guard::Turned;
	auto detached = released.opening();
	for ( int i = 0; i < 2; ++i )
		released.observe( world, camera, {}, {}, ear.earCm, 0, 1. / 120, turn );
	check( released.snapshot( detached ).end == 1 && !turn.response.effective() );
	for ( int i = 0; i < 144; ++i )
		released.observe( world, camera, {}, {}, ear.earCm, 0, 1. / 144 );
	check( released.opening().sample == 48800 );

	SoundMix mix{};
	mix.live = true;
	mix.impacts = score;
	ListenerSnapshots feed;
	feed.publish( {} );
	feed.publish( mix );
	SoundDSP film, live, control;
	std::array<float, 800> aL{}, aR{}, bL{}, bR{}, cL{}, cR{};
	float peak = 0;
	for ( int block = 0; block < 4; ++block ) {
		film.Render( mix, aL.data(), aR.data(), aL.size() );
		auto plain = mix;
		plain.impacts = {};
		control.Render( block ? plain : mix, cL.data(), cR.data(), cL.size() );
		for ( size_t at = 0; at < aL.size(); ) {
			auto n = std::min( aL.size() - at, 1 + ( 13 * at + 19 ) % 117 );
			live.Render( feed.read(), bL.data() + at, bR.data() + at, n );
			at += n;
		}
		check( aL == bL && aR == bR && aL == cL && aR == cR );
		for ( size_t i = 0; i < aL.size(); ++i ) {
			check( std::isfinite( aL[i] ) && std::isfinite( aR[i] ) );
			peak = std::max( { peak, std::abs( aL[i] ), std::abs( aR[i] ) } );
		}
	}
	check( peak > .01f && peak < .25f );

	// Check the exact onset without other room sources or the output limiter.
	ImpactVoices<ambience::Mode> isolated;
	check( isolated.begin( score, 13000 ) );
	double l = 0, r = 0;
	for ( int i = 0; i < 13000; ++i ) {
		float left = 0, right = 0;
		isolated.add( left, right );
		if ( i < 100 )
			check( left == 0 && right == 0 );
		l += left * left;
		r += right * right;
	}
	check( r > l && l > 0 && !isolated.begin( score, 1 ) );
	check( world.remove<ImpactListener>( camera ) && !read( *a.begin() ) );
	timbre( render );
	callbackTiming();
	printf( "Committed accents, paired deduplication, split callback and film agree. Peak %.5f\n", peak );
}
} // namespace
int main() {
	test();
}
