// Exercise one human-rate tap through the queue, the actual opposed
// encounter, body and previous-pose histories, with no live save.
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "Game/Runtime/Residency.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
void require( bool ok, const char* message, int i = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( i ) );
}
#include "tests/ReceiptSurface.inl"
#include "tests/PalmMeasure.inl"
struct InputSink {
	bool portrait = false;
	float yaw = 0, pitch = 0, zoom = 1;
	void setPortrait( bool value ) { portrait = value; }
	void reviewMark( uint16_t ) { throw std::logic_error( "F moved the actor" ); }
	void answer() { throw std::logic_error( "F supplied E" ); }
};
static uint64_t stamp( const Rig& r ) {
	return poseStamp( r.bones, r.muscles, r.skirt, r.hair, r.face, r.neckline, r.hands, r.settings,
					  clothStamp( r.clothField() ), r.temple, strandStamp( r.strandFrames() ) );
}
static void prerequisites( const City& city, const std::shared_ptr<const StrandStudy>& strands ) {
	const Cast cast;
	Perception cue{};
	cue.markCm = V3{ 220, 89, 154 };
	cue.interest = .96f;
	cue.target = cue.challenger = 11;
	cue.arrival = 1.f;
	auto enter = [&]( Rig& r, const Perception& c, bool tap = false ) {
		r.stepTick( V2{}, false, city, cast, false, false, c, tap );
	};
	auto off = cue;
	off.challenger = 0;
	require( !off.valid(), "A direction without a challenger was admitted" );
	off.arrival = 0;
	Rig idle, plain;
	idle.attachStrands( strands );
	plain.attachStrands( strands );
	enter( idle, off, true );
	enter( plain, off );
	require( idle.digest() == plain.digest() && stamp( idle ) == stamp( plain ),
			 "F changed an unrelated encounter" );
	Rig jump;
	jump.stepTick( V2{}, false, city, cast, true, false, cue, true );
	require( !jump.parrying(), "F overrode Space" );
	Rig dash;
	for ( int i = 0; i < 90; ++i )
		dash.stepTick( V2{ 1, 0 }, true, city, cast );
	dash.stepTick( V2{ 1, 0 }, true, city, cast, false, true, cue, true );
	require( dash.dashing() && !dash.parrying(), "F overrode G" );
	Rig ready;
	enter( ready, cue, true );
	require( ready.parrying() && !ready.parryTarget() && ready.burstReserve() < .97f,
			 "No preparation, instant success or unpaid effort" );
	auto depleted = ready.recovery();
	Rig retry( depleted );
	require( !retry.parrying() && !retry.parryTarget() &&
				 std::abs( retry.burstReserve() - ready.burstReserve() ) < .00001f,
			 "Restart regained effort or retained the transient gesture" );
	// Additional taps during the same gesture never buy a second interval.
	auto spam = ready;
	int window = 0;
	for ( int age = 2; age < 99; ++age ) {
		enter( ready, cue );
		enter( spam, cue, age == 4 || age == 13 || age == 23 || age == 36 );
		require( ready.digest() == spam.digest(), "Repeated tap bought an overlap", age );
		bool in = age >= 11 && age <= 26;
		require( ready.parryTarget() == ( in ? cue.target : 0u ), "Window drift", age );
		window += !!ready.parryTarget();
	}
	require( !ready.parrying() && !ready.parryTarget() && window == 16, "Miss never recovered" );
	Rig switched;
	for ( int i = 0; i < 13; ++i )
		enter( switched, cue, !i );
	auto other = cue;
	other.target = other.challenger = 12;
	enter( switched, other );
	require( !switched.parryTarget(), "Changed owner inherited the parry" );
	auto contact = cue;
	contact.serial = 17;
	contact.contact = .78f;
	contact.impulse = V2{ -.6f, .7f };
	Rig late;
	enter( late, contact, true );
	require( !late.parryTarget() && late.burstReserve() > .99f, "Late input erased an already decided strike" );
	Recovery empty;
	empty.burst = 0;
	empty.refillDelay = .64f;
	Rig tired( empty );
	for ( int i = 0; i < 520; ++i ) {
		enter( tired, cue, i == 0 );
		require( !tired.parryTarget(), "Exhausted tap bought a deflection", i );
		if ( !i )
			require( tired.parrying(), "Exhausted attempt had no stage", i );
	}
	require( !tired.parrying() && tired.burstReserve() > .1f, "Failed attempt never recovered" );
	for ( int i = 0; i < 14; ++i )
		enter( tired, cue, !i );
	require( tired.parryTarget() == cue.target, "No fresh attempt after recovery" );
	std::printf( "F boundaries, missed call, repeated taps, owner switch, Space and G, depletion and recovery "
				 "passed.\n" );
}
void live() {
	auto fixture = std::make_shared<Nell>();
	auto& nell = *fixture;
	nell.load();
	auto eye = std::make_shared<EyeStudy>();
	eye->baseline = nell.prepareEyes( eye.get() );
	const auto surfaces = combat::ReceivingSkin::fit( fixture );
	Sample surface( nell );
	PalmMeasure measure;
	measure.deflected = true;
	City city;
	city.stream( V3{} );
	// Retain the same fitted strand data the runtime keeps after upload.
	const auto strands = [&] {
		Groom groom;
		groom.load( nell.mesh );
		return groom.study;
	}();
	prerequisites( city, strands );
	Cast cast;
	cast.load();
	Procession game;
	game.load();
	game.prepareContact( *surfaces );
	auto start = [&]( Rig& r ) {
		r.attachEyes( eye );
		r.attachDress( nell.dress );
		r.attachSettings( nell.settings );
		r.attachSurfaces( surfaces );
		r.attachStrands( strands );
		game.review( 21 );
		game.step( 0, r.position );
		cast.step( 0, r.position, city );
		game.RegisterContact( cast );
		require( game.current() == 21 && game.Snapshot().isolated == 21, "Unisolated trial" );
	};
	auto advance = [&]( const Rig& r, uint32_t token ) {
		game.step( dt, r.position, receiver( r, token ) );
		cast.step( dt, r.position, city );
		game.RegisterContact( cast );
	};
	// The two edges and their nearest misses are actual attacks. The
	// baseline receipt supplies the reference tick and no gesture.
	struct First {
		int tick;
		unsigned part;
		bool held;
		float fraction;
	};
	auto first = [&]( int tap, bool wrong ) {
		Rig r;
		start( r );
		for ( int i = 0; i < 144; ++i ) {
			auto cue = perceive( r, city, cast, game );
			r.stepTick( V2{}, false, city, cast, false, false, cue, i == tap );
			uint32_t key = r.parryTarget();
			advance( r, wrong && key ? key + 1 : key );
			auto event = game.handSound();
			if ( !event )
				continue;
			const auto& receipt = game.intercept();
			const bool held = receipt.confirmed( key );
			require( held == ( ( event & 0xf0 ) == 64 ), "Sound without turn or turn without sound", i );
			const auto& delivered = game.incoming();
			require( delivered.count == unsigned( !held ), "Missing or duplicate contact", i );
			const unsigned part = held ? receipt.site : delivered.records[0].site.part;
			const float fraction = held ? receipt.fraction : delivered.records[0].contact.fraction;
			std::printf( "First contact %d, F at %d, supplied wrong owner %d, resolved %u, incoming part %u\n",
						 i, tap, wrong, unsigned( event ), part );
			require( ( game.handShock() == 0 ) == held, "Inconsistent shock", i );
			return First{ i, part, held, fraction };
		}
		throw std::runtime_error( "First contact disappeared" );
	};
	const auto baseline = first( -1, false );
	require( !baseline.held, "Return without input", baseline.tick );
	const int touch = baseline.tick;
	// A moving forearm can arrive before the default body sample.
	// Change only the acknowledgement token on the same attempted motion.
	for ( int age : { 9, 10, 11, 12, 17, 25, 26, 27, 28 } ) {
		int tap = touch - age + 1;
		// Sample the same posed trajectory with an ineligible owner to
		// identify the first actual receiving part independently.
		const auto control = first( tap, true );
		const auto real = first( tap, false );
		require( !control.held && real.tick == control.tick, "Owner changed incoming contact", real.tick );
		const int when = real.tick - tap + 1;
		const bool expected = when >= 11 && when <= 26 && anatomy::carried( control.part );
		require( real.held == expected, "Hit boundary or receiving material", real.tick );
		require( real.part == control.part && real.fraction == control.fraction, "Offer changed the crossing",
				 real.tick );
	}
	Rig r;
	start( r );
	auto replay = r;
	// Bind through the same component set as live play. Both simulations
	// own their queues and histories. No replay consumes the live cues.
	Registry world;
	Residency residents;
	Entity player, camera;
	residents.initialize( world, player, camera );
	residents.publish( world, cast, game );
	auto playbackWorld = world;
	auto playbackResidents = residents;
	// The immutable draw meshes stay in the measurement copy, as they do
	// after a live upload. Both copies retain the compact contact surfaces.
	auto snapshot = []( auto& source ) {
		auto mesh = std::move( source.mesh );
		auto copy = std::make_unique<std::decay_t<decltype( source )>>( source );
		source.mesh = std::move( mesh );
		return copy;
	};
	auto playback = snapshot( game );
	auto playbackCast = snapshot( cast );
	static_assert( ParryRoute::taps == std::array<uint64_t, 4>{ 87, 210, 424, 539 } );
	const auto tape = [] {
		InputSink sink;
		Controls controls;
		ParryRoute::enqueue( controls );
		std::array<Controls::Command, 720> inputs;
		for ( size_t i = 0; i < inputs.size(); i++ ) {
			inputs[i] = ParryRoute::next( controls, i, sink );
			require( !inputs[i].focus && !inputs[i].intent.word() && !inputs[i].recordingEdges,
					 "Extra command in four-return route", int( i ) );
		}
		return inputs;
	}();
	float minHem = 1e4f, minGlove = 1e4f, minTrim = 1e4f, minSole = 1e4f, maxSocket = 0;
	float wristStep = 0, shoulderStep = 0, turn = 0, maxReturn = 0, maxDrop = 0, minRigid = 1e4f;
	V3 prior[2]{};
	M4 previous[2]{};
	uint8_t before = 0;
	int successes = 0, firstReturn = -999, lastTap = -999, worstWrist = -1;
	uint64_t lastReceipt = 0;
	int acknowledgments = 0;
	V2 restOrigin{};
	float finalDrift = 0, paidTravel = 0, worstImpulseError = 0;
	for ( int i = 0; i < int( tape.size() ); ++i ) {
		const auto& cmd = tape[i];
		auto cue = perceive( r, city, cast, game );
		if ( cmd.parry )
			lastTap = i;
		if ( game.intercept().emitter ) {
			require( cue.reply.returnedBy( game.intercept().emitter ) && cue.reply.serial() == lastReceipt &&
						 !cue.contact && !cue.press && simd_length( cue.travel ) == 0,
					 "Missing acknowledgment", i );
			++acknowledgments;
		}
		auto run = [&]( Rig& copy, const Perception& read, Cast& actors, Registry& registry ) {
			copy.stepTick( worldWish( 0, cmd.forward, cmd.side ), cmd.sprint, city, actors, cmd.jump, cmd.dash,
						   read, cmd.parry, cmd.intent, &registry );
		};
		const auto oldRoot = r.position.xy;
		const auto mass = float( r.supportedMassKg() );
		run( r, cue, cast, world );
		run( replay, perceive( replay, city, *playbackCast, *playback ), *playbackCast, playbackWorld );
		if ( i % 3 == 0 )
			replay.pose( ( i + 1 ) / 120.f );
		require( r.digest() == replay.digest() && stamp( r ) == stamp( replay ),
				 "Changed by a draw or replay copy", i );
		const auto supported = r.guardImpact();
		const auto stepCm = r.position.xy - oldRoot;
		if ( !acknowledgments )
			require( simd_length( r.position.xy ) < .02f, "Drift before a paid contact", i );
		if ( i == int( tape.size() ) - 61 )
			restOrigin = r.position.xy;
		if ( i >= int( tape.size() ) - 60 )
			finalDrift = std::max( finalDrift, simd_distance( r.position.xy, restOrigin ) );
		if ( game.intercept().emitter ) {
			require( !r.parryTarget() && r.parrying(), "Receipt not consumed", i );
			const auto& transfer = cue.reply.support();
			// This fixture starts each contact at rest on an empty flat
			// street. A signed tangential impulse determines the next step.
			const auto delta = transfer.impulseNs.xy * ( 100.f / mass );
			const auto expected = delta * dt;
			worstImpulseError = std::max( worstImpulseError, simd_distance( expected, stepCm ) );
			paidTravel += simd_length( stepCm );
			require( worstImpulseError < .002f && simd_dot( stepCm, delta ) > 0,
					 "Paid contact missing or misdirected", i );
			require( supported.serial && supported.serial == lastReceipt && supported.site == transfer.site &&
						 supported.load > 0 && supported.load <= 1 &&
						 simd_all( supported.impulseNs == transfer.impulseNs ) &&
						 simd_all( supported.pointCm == transfer.pointCm ) &&
						 r.injuries().vitals().life == combat::Vitality::full,
					 "Unpaid or damaging return", i );
			require( supported.serial == replay.guardImpact().serial &&
						 supported.load == replay.guardImpact().load &&
						 supported.broken == replay.guardImpact().broken,
					 "Different support receipt on replay", i );
			std::printf( "Support %d serial %llu load %.6f broken %d life %u rootCm %.4f %.4f %.4f\n", i,
						 (unsigned long long)supported.serial, supported.load, int( supported.broken ),
						 r.injuries().vitals().life, r.position.x, r.position.y, r.position.z );
		} else
			require( !supported.serial && !replay.guardImpact().serial, "Stale defense kicked twice", i );
		auto advanceWorld = [&]( Procession& scene, Rig& actor, Cast& actors, Registry& registry,
								 Residency& live ) {
			scene.step( dt, actor.position, receiver( actor, actor.parryTarget() ), nullptr, &city, nullptr,
						&registry );
			if ( const auto seat = scene.settlement( registry ) ) {
				const auto& confirmed = scene.intercept();
				const auto* placement = registry.get<Placement>( confirmed.source );
				require( placement && placement->owner == confirmed.emitter,
						 "Contact address did not preserve the resident placement", i );
				const auto body = receiver( actor, actor.parryTarget() );
				const auto proof = confirmed.digest();
				const auto again = scene.settlement( registry );
				require( again && again->same( *seat ) && seat->impact.serial == confirmed.reply.serial() &&
							 seat->impact.fraction == confirmed.fraction &&
							 seat->material.site == confirmed.site &&
							 seat->material.targetCorner == surfaces->faces.at( seat->receiving ).first,
						 "Guard effect lost its first surface", i );
				auto changed = *seat;
				++changed.impact.serial;
				require( !scene.refreshSettlement( registry, changed, body ), "Changed serial moved the body",
						 i );
				changed = *seat;
				changed.weights.y += .1f;
				require( !scene.refreshSettlement( registry, changed, body ), "Changed triangle moved the body",
						 i );
				auto stale = registry;
				stale.destroy( seat->owner );
				require( !scene.settlement( stale ), "Stale receiving generation retained a pose", i );
				stale = registry;
				stale.destroy( confirmed.source );
				require( !scene.settlement( stale ), "Stale opposing generation retained a pose", i );
				require( scene.refreshSettlement( registry, *seat, body ) &&
							 !scene.refreshSettlement( registry, *seat, body ) &&
							 !scene.settlement( registry ) && confirmed.digest() == proof,
						 "Receipt advanced, mutated or paid twice on settlement", i );
			} else
				require( !scene.intercept().emitter, "Loaded interception missing precise support", i );
			actors.step( dt, actor.position, city );
			live.publish( registry, actors, scene );
			scene.RegisterContact( actors );
		};
		advanceWorld( game, r, cast, world, residents );
		const auto& receipt = game.intercept();
		if ( receipt.emitter ) {
			const auto id = r.parryTarget();
			require( receipt.confirmed( id ) && receipt.reply.serial() > lastReceipt && receipt.channel >= 1 &&
						 receipt.channel <= 2 && anatomy::carried( receipt.site ) &&
						 game.incoming().count == 0 && game.enemyEvents().size() == 1,
					 "Missing or repeated typed contact", i );
			const auto& e = *game.enemyEvents().begin();
			const auto& load = receipt.reply.support();
			require( load.serial == receipt.reply.serial() && load.site == receipt.site &&
						 simd_all( load.pointCm == e.hit.contact.pointCm ) &&
						 simd_all( load.impulseNs == -e.response.transfer.impulseNs ),
					 "Unpaired support impulse", i );
			std::printf( "Load %d serial %llu site %u impulseNs %.5f %.5f %.5f worldCm %.3f %.3f %.3f loss %u "
						 "otherLife %u\n",
						 i, (unsigned long long)load.serial, unsigned( load.site ), load.impulseNs.x,
						 load.impulseNs.y, load.impulseNs.z, load.pointCm.x, load.pointCm.y, load.pointCm.z,
						 e.response.outcome.lost, game.injuries( id ).vitals().life );
			require( e.turned() && e.hit.recipient == id && e.hit.serial == receipt.reply.serial() &&
						 e.hit.contact.fraction == receipt.fraction && e.response.transfer.moving(),
					 "Receipt has no reciprocal transfer", i );
			lastReceipt = receipt.reply.serial();
			const auto hand = receipt.channel - 1;
			auto control = std::make_unique<Procession>( *playback );
			auto wrong = receiver( replay, id + 1 );
			control->step( dt, replay.position, wrong, nullptr, &city, nullptr, &playbackWorld );
			require( !control->intercept().emitter && control->incoming().count == 1,
					 "Wrong owner inherited turn", i );
			const auto& incoming = control->incoming().records[0];
			const auto& tap = control->palmTouches()[hand];
			const auto& original = game.palmTouches()[hand];
			require( incoming.source == id && incoming.site.part == receipt.site &&
						 incoming.serial == lastReceipt && incoming.contact.fraction == receipt.fraction &&
						 tap.time == receipt.fraction && tap.index.point == receipt.probe &&
						 tap.index.station == receipt.station &&
						 wrong.part( tap.index.station ) == receipt.site &&
						 simd_all( tap.before == original.before ) && simd_all( tap.now == original.now ),
					 "Changing only the owner moved or changed first contact", i );
			measure.record( i, id, hand, receipt.site, receipt.fraction );
			std::printf( "Confirmed %llu caller %u channel %u site %u station %u probe %u at %d + %.6f, "
						 "wrong owner same crossing, incoming %u\n",
						 static_cast<unsigned long long>( lastReceipt ), id, unsigned( receipt.channel ),
						 unsigned( receipt.site ), receipt.station, receipt.probe, i, receipt.fraction,
						 unsigned( incoming.site.part ) );
		}
		advanceWorld( *playback, replay, *playbackCast, playbackWorld, playbackResidents );
		require( game.motionDigest() == playback->motionDigest() && game.Snapshot() == playback->Snapshot() &&
					 receipt.digest() == playback->intercept().digest(),
				 "Divergent encounter replay", i );
		auto event = game.handSound();
		require( bool( receipt.emitter ) == ( event != before && ( event & 0xf0 ) == 64 ),
				 "Unpaired return sound", i );
		if ( event && event != before ) {
			if ( ( event & 0xf0 ) != 64 && game.incoming().count )
				std::fprintf( stderr, "Unreturned at tick %d, part %u, age %d\n", i,
							  unsigned( game.incoming().records[0].site.part ), i - lastTap + 1 );
			require( ( event & 0xf0 ) == 64 && r.parryTarget() != 0, "Unreturned or spurious hit", i );
			require( game.handShock() == 0 && simd_length( game.handRecoil() ) == 0, "Recoil survived a return",
					 i );
			require( i - lastTap >= 10 && i - lastTap <= 25, "Success outside eligible ticks", i );
			require( game.visible.size() == 1, "Lost the isolated actor", i );
			auto& actor = game.visible.front();
			require( actor.aim.turned[0] || actor.aim.turned[1], "Missing palm reaction", i );
			if ( !successes )
				firstReturn = i;
			++successes;
			std::printf( "F %d, contact %d, event %u, pressure %.3f, reserve %.3f\n", lastTap, i,
						 unsigned( event ), game.dread(), r.burstReserve() );
		}
		before = event;
		if ( i >= firstReturn && i - firstReturn < 42 ) {
			auto& actor = game.visible.front();
			for ( int k = 0; k < 2; ++k ) {
				if ( !actor.aim.turned[k] )
					continue;
				auto original = actor.aim;
				original.turned[k] = false;
				const auto pal = [&]( auto& aim ) {
					return pt( applause::flight( k, actor.phase, false, aim ), applause::palm( k ) );
				};
				maxReturn = std::max( maxReturn, simd_distance( pal( original ), pal( actor.aim ) ) );
			}
		}
		auto hips = pt( r.bones[0], V3{ 0, 0, 86 } );
		maxDrop = std::max( maxDrop, float( 86 - hips.z ) );
		turn = std::max( turn, std::abs( float( r.bones[1].columns[0].y ) ) );
		for ( int k = 0; k < 2; ++k ) {
			int arm = 3 + 3 * k;
			float s = k ? 1.f : -1.f;
			V3 elbow = { -3.88f, 21.915f * s, 107.7f }, wrist = { 8.015f, 26.673f * s, 88.668f };
			auto now = pt( r.bones[arm + 2], wrist );
			if ( i ) {
				float jump = simd_distance( now, prior[k] );
				if ( jump > wristStep ) {
					wristStep = jump;
					worstWrist = i;
				}
				float c = std::abs( float( simd_dot( simd_quaternion( r.bones[arm] ).vector,
													 simd_quaternion( previous[k] ).vector ) ) );
				shoulderStep =
					std::max( shoulderStep, 2.f * acosf( std::min( 1.f, c ) ) * float( 180. / M_PI ) );
			}
			prior[k] = now;
			previous[k] = r.bones[arm];
			maxSocket = std::max( { maxSocket,
									simd_distance( pt( r.bones[arm], elbow ), pt( r.bones[arm + 1], elbow ) ),
									simd_distance( pt( r.bones[arm + 1], wrist ), now ) } );
		}
		if ( measure.wants( i ) || i % 3 == 0 || ( i >= firstReturn - 1 && i - firstReturn <= 32 ) ) {
			auto sample = surface.measure( nell, r, i + 1 );
			measure.inspect( game, sample, r, i );
			minHem = std::min( minHem, sample.hem );
			minGlove = std::min( minGlove, sample.spacing );
			minTrim = std::min( minTrim, sample.trimGap );
			minRigid = std::min( minRigid, sample.trimLow );
			minSole = std::min( { minSole, sample.sole[0], sample.sole[1] } );
		}
	}
	std::printf( "Returned %d, peak palm divergence %.2f cm, seat drop %.2f, chest lateral %.3f, wrist %.3f "
				 "cm/tick at %d, shoulder %.3f deg/tick, socket %.5f. Minimum glove/trim skull gap %.2f/%.2f, "
				 "hem %.2f, sole %.3f, trim height %.2f cm.\n",
				 successes, maxReturn, maxDrop, turn, wristStep, worstWrist, shoulderStep, maxSocket, minGlove,
				 minTrim, minHem, minSole, minRigid );
	std::fflush( stdout );
	measure.finish();
	require( successes == 4 && acknowledgments == 4 && maxReturn > 35.f, "No real opposed return" );
	require( maxDrop > 15.f && maxDrop < 24.f && turn > .51f, "No structured transfer or full press on parry" );
	require( maxSocket < .003 && wristStep < 5.4f && shoulderStep < 8.f, "Arm snap", worstWrist );
	require( minGlove > 0 && minTrim > 0 && minRigid > 0 && minHem > 0 && minSole > -.55f,
			 "Crossed skin or street" );
	std::printf( "Paid first steps %.6f cm, largest error %.7f cm, settled drift %.7f cm, final speed %.6f "
				 "cm/s, heading %.6f\n",
				 paidTravel, worstImpulseError, finalDrift, r.speed, r.yaw );
	require( !r.parryTarget() && !r.parrying() && std::abs( r.yaw ) < .001f && paidTravel > 0 &&
				 finalDrift < .02f && r.speed < .02f,
			 "Turn, post-recovery drift or stuck state after input" );
	require( game.CampaignVictories().none() && game.victories() == 0 && game.Snapshot().beat == 0,
			 "F altered progress or answered the rite" );
}
} // namespace
int main() {
	try {
		live();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "ParryTest: %s\n", e.what() );
		return 1;
	}
}
