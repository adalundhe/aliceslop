#include "Game/Characters/Nell/ActorPose.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/EncounterContact.hpp"
#include "Game/Enemies/ApplauseSurface.hpp"
#include <algorithm>
#include <cstring>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <source_location>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
void check( bool value, const char* why, std::source_location line = std::source_location::current() ) {
	if ( !value )
		throw std::runtime_error( std::to_string( line.line() ) + " " + why );
}
void sweep() {
	using applause::contactTime;
	using applause::gloveTime;
	check( std::abs( gloveTime( V3{ 7, 0, 0 }, V3{ 7, 0, 0 }, 5.f, 3.f ) - 2.f / 3.f ) < 1.e-6f,
		   "stationary expanding pad" );
	check( gloveTime( V3{ 8, 0, 0 }, V3{ 6, 0, 0 }, 7.f, -2.f ) > 1.f, "shrinking pad" );
	check( std::abs( contactTime( V3{ 0, 0, 180 }, V3{ 0, 0, 160 }, 5.f, 4.f ) - .375f ) < 1.e-6f,
		   "expanding pad over the capsule" );
	check( std::abs( gloveTime( V3{ -15, 0, 0 }, V3{ 25, 0, 0 }, 5.f ) - .25f ) < 1.e-6f,
		   "glove crossed between samples" );
	check( std::abs( gloveTime( V3{ -8, 6, 0 }, V3{ 8, 6, 0 }, 6.f ) - .5f ) < 1.e-6f, "glove tangency" );
	check( gloveTime( V3{ -8, 6.1f, 0 }, V3{ 8, 6.1f, 0 }, 6.f ) > 1.f, "glove escaped the closing finger" );
	check( gloveTime( V3{ 9, 0, 0 }, V3{ 7, 0, 0 }, 5.f ) > 1.f, "glove still outside pad" );
	check( gloveTime( V3{ 3, 0, 0 }, V3{ 3, 0, 0 }, 4.f ) == 0.f, "stationary glove overlap" );
	check( contactTime( V3{ 0, 0, -80 }, V3{ 0, 0, -50 }, 10 ) > 1, "below both feet" );
	check( contactTime( V3{ 0, 0, 204 }, V3{ 0, 0, 181 }, 8 ) > 1, "overhead near miss" );
	check( std::abs( contactTime( V3{ 0, 0, 300 }, V3{ 0, 0, -100 }, 14 ) - .30f ) < 1.e-5f, "vertical sweep" );
	check( std::abs( contactTime( V3{ -300, 0, 65 }, V3{ 300, 0, 65 }, 10 ) - .45f ) < 1.e-5f,
		   "lateral tunneling" );
	check( contactTime( V3{ -300, 31, 65 }, V3{ 300, 31, 65 }, 10 ) > 1, "lateral near miss" );
	check( contactTime( V3{ 0, 0, 77 }, V3{ 0, 0, 77 }, 12 ) == 0, "sustained contact" );
	check( contactTime( V3{ 59, 0, 75 }, V3{ 68, 0, 75 }, 12 ) > 1, "leaving sweep" );
}
void pursuit( bool second, bool evade, float distance, float heading, bool gloves = false ) {
	using namespace applause;
	Pursuit hunter, returned;
	V3 body{ distance, 0, 0 };
	int strikes = 0;
	float pressure = 0;
	V2 frozen[2]{};
	bool latched[2]{};
	for ( int k = 0; k <= 342; ++k ) {
		const float t = k <= 240 ? k * ( .65f / 240 ) : .65f + ( k - 240 ) * ( .35f / 102 );
		// Move away only after each hand has committed. Opposite sidestep on
		// the second threat crosses behind the first hand after its rush.
		if ( evade ) {
			const float one = std::clamp( ( t - .137f ) / .128f, 0.f, 1.f );
			const float two = std::clamp( ( t - .435f ) / .127f, 0.f, 1.f );
			body.x = distance + one * 156;
			body.y = two * 185;
		}
		const auto world = [heading]( V3 p ) { return local( p, -heading ); };
		// A synthetic high glove and a low one exchange places. Compare the
		// identical moving sites with a return offered at each contact.
		const float u = ramp( t, .215f, .612f );
		const V3 left{ -20 - 8 * u, 20.f, 133.f - 40.f * u };
		const V3 right{ -17 - 11 * u, -26.f, 87.f + 45.f * u };
		GloveSites support;
		if ( gloves ) {
			support = { world( left ), world( right ), world( left + V3{ -11, -1, 3 } ),
						world( right + V3{ -6, 5, 3 } ) };
		}
		float charge = hunter.advance( 12, t, second, world( body ), dt, 0, {}, nullptr, support );
		if ( gloves ) {
			const float held = returned.advance( 12, t, second, world( body ), dt, 12, {}, nullptr, support );
			check( held == charge && simd_all( hunter.aim.caught == returned.aim.caught ),
				   "incomplete receiver changed contact" );
			for ( int side = 0; side < 2; ++side )
				check( !returned.aim.turned[side], "unbound surface turned a hand" );
		}
		pressure += charge;
		strikes += charge > 0;
		for ( int n = 0; n < 2; ++n ) {
			if ( t < commit( leading( n, second ) ) )
				continue;
			const auto mark = hunter.aim.mark[n];
			if ( !latched[n] ) {
				frozen[n] = mark;
				latched[n] = true;
			}
			check( simd_distance( frozen[n], mark ) < .0001f, "tracking after commitment" );
		}
	}
	printf( "call %d, %.0f cm, angle %.2f, gloved %d, evade %d, contacts %d, phases %.4f %.4f, pressure %.3f, "
			"sound %d\n",
			second + 1, distance, heading, gloves, evade, strikes, hunter.aim.caught.x, hunter.aim.caught.y,
			pressure, int( hunter.sound ) );
	check( strikes == ( evade ? 0 : 2 ), "contact or miss on scripted route" );
	if ( evade && second )
		check( ( hunter.sound >> 4 ) == 3, "missed ground impact" );
	if ( evade )
		check( pressure == 0 && !simd_length( hunter.stepAside() ), "phantom hit" );
}
// The receiver is synthetic here. The full BraceTest checks the loaded
// skin, gloves, trim and whole hand independently. Vary both the angles
// in the world and the residual travel after each fixed commitment.
void pressureTurn( const applause::PressPatch& patch, float angle, float cross, bool evade ) {
	using namespace applause;
	Pursuit rider, control;
	int samples = 0, events = 0;
	float peak = 0.f, high = -1.e4f, low = 1.e4f;
	for ( int tick = 0; tick <= 342; ++tick ) {
		const float t = tick <= 240 ? .65f * tick / 240 : .65f + .35f * ( tick - 240 ) / 102;
		const float sideStep = ramp( t, .436f, .552f ) * ( evade ? 204.f * cross : 5.f * cross );
		const V3 player = local( V3{ 640.f, sideStep, 0.f }, -angle );
		const float elapsed = rider.aim.caught[0] > 0.f ? pressSeconds( t, rider.aim.caught[0] ) : 0.f;
		const float u = std::clamp( elapsed / .207f, 0.f, 1.f );
		const float down = u * u * ( 3.f - 2.f * u ) * ( 1 - ramp( elapsed, .312f, .81f ) );
		const auto skull =
			local( V3{ -7.6f - 10.4f * down, -5.3f - 8.2f * down, 157.5f - 33.9f * down }, -angle );
		const float cost = rider.advance( 19, t, true, player, dt, 0, skull, &patch );
		const float base = control.advance( 19, t, true, player, dt );
		events += cost > 0.f;
		check( cost == base && simd_all( rider.aim.caught == control.aim.caught ),
			   "support changed swept contact" );
		check( simd_all( rider.aim.mark[0] == control.aim.mark[0] ), "support changed lock" );
		const auto live = flight( 0, t, true, rider.aim );
		const auto free = flight( 0, t, true, control.aim );
		check( simd_distance( live.columns[3].xy, free.columns[3].xy ) < .001f, "receiver steered press" );
		peak = std::max( peak, std::abs( rider.aim.pressLift ) );
		if ( elapsed < .05f || elapsed > .30f )
			continue;
		const V3 crown = local( player + skull, rider.yaw );
		float h = 0;
		check( patch.height( live, articulate( rider.aim ), rider.drive.deformation(), crown, h ),
			   "oblique press outside pad" );
		high = std::max( high, h - crown.z );
		low = std::min( low, h - crown.z );
		++samples;
	}
	printf( "oblique yaw %.3f side %+.0f evade %d samples %d lift %.3f range %.3f %.3f cm\n", angle, cross,
			int( evade ), samples, peak, low, high );
	if ( evade ) {
		check( events == 1 && rider.aim.caught[0] == 0 && peak == 0.f, "dodged palm attracted to crown" );
		check( rider.ground && ( rider.sound >> 4 ) == 3, "missed palm did not hit paving" );
	} else {
		check( events == 2 && samples >= 28, "incomplete oblique hold" );
		check( high < 2.3f && low > .7f && peak < 12.f, "unstable palm seating" );
	}
}

struct ReturnField {
	applause::PressPatch patch;
	applause::GloveSites sites;
	ReturnField( bool second, uint8_t part ) {
		using namespace applause;
		// One moving material point on each articulated palette. Place
		// short isolated stations in each passage, with no other mount
		// within reach. The sweep must choose the first chart, never a
		// convenient arm behind the head.
		const V3 remote{ 0, 800, 130 };
		sites = { remote, remote, remote, remote, { remote, V3{ 1, 0, 0 } }, { remote, V3{ 1, 0, 0 } } };
		for ( int n = 0; n < 2; ++n ) {
			Vertex v{};
			v.p = simd_make_float4( palm( n ), 39.f );
			v.n = V4{ 1, 0, 0, .32 };
			v.uv = V4{ 0, 200.f + 5 * n, 0, 1.f + n };
			patch.skin.samples[n].push_back( v );
		}
		const V3 a = second ? V3{ -34, 10, 156 } : V3{ -21, -29, 189 };
		const V3 b = second ? V3{ 4, 26, 164 } : V3{ -57, 22, 157 };
		auto place = [&]( Receipt::Region region, float radius, uint8_t material ) {
			for ( V3 point : { a, b } )
				sites.body.put( region, point, radius, material );
		};
		if ( part == anatomy::CuffL ) {
			sites.near = { a, V3{ 0, 1, 0 } };
			sites.far = { b, second ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 } };
			sites.body.put( Receipt::Head, remote, 4.5f, anatomy::Head );
			return;
		}
		if ( part == anatomy::HandL )
			place( Receipt::Free, 4.5f, part );
		place( Receipt::Edging, part == anatomy::Carried ? 4.5f : 1.f, anatomy::Carried );
		if ( part == anatomy::Head )
			place( Receipt::Head, 4.5f, part );
	}
};

// Exercise the real recipient and publisher on the synthetic geometry.
// No test grants a turn by copying a sound or changing a hand's state.
struct Trial : applause::Pursuit {
	impact::Exchange exchange;
	float sample( const ReturnField& field, uint32_t offer, float phase, bool alternate ) {
		const V3 root{ 640, 0, 0 };
		Receiver r{};
		r.gloves = field.sites;
		r.parryTarget = offer;
		for ( auto& m : r.frame )
			m = matrix_identity_float4x4;
		r.carried = matrix_identity_float4x4;
		exchange.select( 77 );
		exchange.begin( r, root, dt );
		return advanceBound( 77, phase, alternate, root, dt, offer, {}, &field.patch, field.sites, nullptr,
							 impact::palmContact( exchange, r, alternate, {} ) );
	}
};

void firstSite() {
	using namespace applause;
	using namespace combat;
	constexpr Admission ready{ true, true, true, 0, 1, 1, 1, 1 };
	for ( const auto method : { Command::Return, Command::HighReturn, Command::SideReturn } ) {
		for ( bool second : { false, true } ) {
			const uint8_t bare = second ? anatomy::HandL : anatomy::Head;
			ReturnField unprotected( second, bare ), equipped( second, anatomy::Carried );
			ReturnField mounts( second, anatomy::CuffL );
			Trial body, tool, wrong, cuffs, rejected;
			Registry empty;
			const auto absent = rejected.exchange.bind( &empty );
			Sequence sequence, cuffSequence;
			Perception cue;
			cue.challenger = cue.target = 77;
			int contacts = 0;
			const int secondEdge = second ? 198 : 208;
			for ( int i = 0; i <= 238; ++i ) {
				const float t = i * .65f / 240.f;
				if ( sequence.awake( Command::None, 0 ) || i == 85 || i == secondEdge )
					sequence.step( cue, i == 85 || i == secondEdge ? method : Command::None, ready );
				auto cuffCue = cue;
				cuffCue.reply = cuffs.exchange.intercept().reply;
				if ( cuffSequence.awake( Command::None, 0 ) || i == 85 || i == secondEdge )
					cuffSequence.step( cuffCue, i == 85 || i == secondEdge ? method : Command::None, ready );
				const auto offer = sequence.eligible();
				auto advance = [&]( Trial& p, const ReturnField& field, uint32_t id ) {
					return p.sample( field, id, t, second );
				};
				const float ignored = advance( rejected, equipped, offer );
				// A rejected pair can still run out of travel and hit the
				// paving. That independent event must have no recipient.
				const bool floor = rejected.ground && second && t >= .625f;
				check( !ignored && !rejected.aim.turned[0] && !rejected.aim.turned[1] &&
						   !rejected.aim.caught[0] && !rejected.aim.caught[1] &&
						   !rejected.exchange.intercept().emitter && !rejected.exchange.delivered().count &&
						   !rejected.exchange.returns().size() && !rejected.recoilTime &&
						   ( floor ? rejected.sound == 49 && rejected.shock == .38f
								   : !rejected.ground && !rejected.sound && !rejected.shock ),
					   "missing binding acknowledged a contact" );
				const auto guarded = advance( cuffs, mounts, cuffSequence.eligible() );
				for ( int n = 0; n < 2; ++n )
					if ( cuffs.touches[n].time <= 1.f ) {
						const auto site = mounts.sites.body.part( cuffs.touches[n].index.station );
						check( site == ( leading( n, second ) ? anatomy::CuffL : anatomy::CuffR ) &&
								   cuffs.aim.turned[n] && !guarded,
							   "mounted return missed its site" );
					}
				const auto lost = advance( body, unprotected, offer );
				const auto saved = advance( tool, equipped, offer );
				const auto orphan = advance( wrong, equipped, offer ? 78 : 0 );
				for ( int n = 0; n < 2; ++n ) {
					const auto& sample = body.touches[n];
					if ( sample.time > 1 )
						continue;
					check( offer == 77 && lost > 0 && !saved && orphan > 0, "receipt ignored timing or site" );
					check( unprotected.sites.body.part( sample.index.station ) == bare, "wrong first surface" );
					check( sample.time == tool.touches[n].time && sample.time == wrong.touches[n].time,
						   "guard moved first contact" );
					check( !body.aim.turned[n] && tool.aim.turned[n] && !wrong.aim.turned[n],
						   "false turn on bare contact" );
					++contacts;
				}
				cue.reply = tool.exchange.intercept().reply;
			}
			check( cuffs.aim.turned[0] && cuffs.aim.turned[1], "no cuff witness" );
			check( contacts == 2, "wrong number of hand contacts" );
		}
	}
}

void compliance() {
	using namespace applause;
	float peakShear = 0.f, recoil = 0.f, held = 0.f, thumb = 0.f;
	float force[5]{}, bow[5]{}, flow[5]{};
	for ( bool second : { false, true } ) {
		Trial strike, blocked;
		const ReturnField field( second, anatomy::Carried );
		for ( int k = 0; k <= 342; ++k ) {
			const float f = k <= 240 ? .65f * k / 240 : .65f + .35f * ( k - 240 ) / 102;
			strike.sample( field, 0, f, second );
			blocked.sample( field, 77, f, second );
			const auto& aim = strike.aim;
			const auto& away = blocked.aim;
			check( simd_all( aim.caught == away.caught ), "return shifted contact time" );
			const auto palette = articulate( aim );
			if ( !k || k == 342 )
				check( aim.motion.seam == SoftMotion{}.seam && aim.motion.wrist == SoftMotion{}.wrist,
					   "repair remained loaded at rest" );
			for ( int i = 0; i < 5; ++i ) {
				const auto drag = strike.drive.airAccelerationMps2( i );
				const float tension = strike.drive.tensionN( i );
				check( std::isfinite( tension ) && tension >= 0 && std::isfinite( simd_length( drag ) ),
					   "nonphysical linen load" );
				flow[i] = std::max( flow[i], simd_length( drag ) );
				force[i] = std::max( force[i], tension );
				const auto& axes = palette.pad[0];
				const V4 tag{ 0, float( i + 200 ), 344.f, 1 };
				auto root = axes.centre.xyz - 50.f * axes.up.xyz;
				const auto pin = foldPoint( root, axes.front.xyz, tag, 0, 0, palette, false );
				check( simd_all( pin == root ), "thread walked out of skin" );
				auto top = tag;
				top.z += 1;
				const auto b = foldPoint( root, axes.front.xyz, top, 0, 0, palette, false );
				bow[i] = std::max( bow[i], simd_distance( root, b ) );
			}
			for ( int n = 0; n < 2; ++n ) {
				auto& pad = palette.pad[n];
				const auto edge = pad.centre.xyz + 26.f * pad.side.xyz - 129.f * pad.up.xyz;
				const auto move = palmLoad( edge, edge, n, BodyLoad{}, palette, false );
				const auto normal =
					pad.front.xyz + palmLoad( pad.front.xyz, edge, n, BodyLoad{}, palette, true );
				check( std::abs( simd_length( normal ) - 1.f ) < 1.e-5f, "invalid wrist normal" );
				peakShear = std::max( peakShear, simd_length( move ) );
				if ( !aim.caught[n] )
					continue;
				const float age = pressSeconds( f, aim.caught[n] );
				if ( age > .042f && age < .12f ) {
					const auto centre = [&]( const Aim& a ) {
						return simd_mul( flight( n, f, second, a ), simd_make_float4( palm( n ), 1 ) ).xyz;
					};
					recoil = std::max( recoil, simd_distance( centre( aim ), centre( away ) ) );
				}
				if ( second && n == 0 && age >= .27f && age < .293f )
					held = std::max( held, float( strike.drive.deformation().pressure.x ) );
				if ( !second && n == 1 && age > .106f && age < .196f )
					thumb = std::max( thumb, float( aim.activation[9].x - away.activation[9].x ) );
			}
		}
	}
	printf( "cuff %.3f cm, blocked travel %.3f cm, support %.3f, thumb recovery %.3f\n", peakShear, recoil,
			held, thumb );
	check( peakShear > .16f && peakShear < 7.f && held > .5f, "missing shear or sustained heel load" );
	check( recoil > 19.f && thumb > .012f, "blocked palm stayed closed" );
	for ( int i = 0; i < 5; ++i ) {
		printf( "repair %d peak tension %.3f N, centre %.3f cm, drag %.3f m/s^2\n", i, force[i], bow[i],
				flow[i] );
		check( force[i] > 0 && bow[i] > .03f && flow[i] > .1f, "inactive repair" );
	}
}

// Deliberately drop the thread lanes while leaving the two wrists alive.
// A correctly tagged membrane must be insensitive to this omission.
void repairCoverage( const Mesh& mesh, const std::vector<uint8_t>& used ) {
	using namespace applause;
	Aim pose;
	pose.motion.wrist = { 48, -97, -41, 75 };
	pose.motion.seam = { 49, -72, 53, 71, 41, -101, 37, -92, 16, 41 };
	pose.sheet[30] = 161;
	pose.sheet[31] = 129;
	const auto bent = articulate( pose );
	pose.motion.seam = {};
	const auto unwound = articulate( pose );
	pose.motion.wrist = {};
	const auto still = articulate( pose );
	unsigned pin = 0, crown = 0, flank = 0, wrist = 0, bed = 0, palm = 0;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		const auto& v = mesh.vertices[i];
		if ( !used[i] || v.uv.w < 1.f || v.uv.w > 2.f )
			continue;
		const int n = int( v.uv.w ) - 1;
		const V3 p = v.p.xyz, normal = v.n.xyz;
		const float tag = v.uv.z;
		if ( ( tag >= 344.f && tag <= 345.f ) || carpalBundle( tag ) ) {
			const auto point = foldPoint( p, normal, v.uv, v.c.w, n, bent, false );
			const auto bare = foldPoint( p, normal, v.uv, v.c.w, n, unwound, false );
			const auto facing = foldPoint( point, normal, v.uv, v.c.w, n, bent, true );
			check( std::abs( simd_length( facing ) - 1.f ) < .0001f, "lost repair normal" );
			if ( carpalBundle( tag ) ) {
				check( simd_all( point == bare ), "carpal root bound as linen" );
				if ( v.c.w == 0 )
					check( simd_all( p == point ), "buried carpal attachment moved" );
				if ( v.c.w == 1.f ) {
					check( simd_distance( p, point ) > .05f, "dead carpal tissue" );
					if ( tag == 356.f ) {
						const int ray = int( v.uv.y ) - 200;
						auto extended = bent;
						const int k = 3 * ray;
						extended.sheet[k / 4][k % 4] = 1.f;
						const auto test = foldPoint( p, normal, v.uv, v.c.w, n, extended, false );
						check( simd_distance( test, point ) > .5f, "tendon lost local motor" );
					}
					bed |= 1u << n;
				}
				continue;
			}
			const unsigned k = 1u << ( int( v.uv.y ) - 200 );
			if ( tag == 344.f ) {
				check( simd_all( point == bare ) && simd_all( p == bare ), "loose repair entry" );
				pin |= k;
			} else if ( tag == 345.f ) {
				check( simd_distance( point, bare ) > .5f, "unloaded linen crest" );
				crown |= k;
			} else if ( simd_distance( facing, normal ) > .025f )
				flank |= k;
			continue;
		}
		const auto& pad = bent.pad[n];
		const float z = simd_dot( p - pad.centre.xyz, pad.up.xyz );
		if ( z < -115.f && tag == 0 && v.p.w == 39 && v.c.w < -.5f ) {
			if ( simd_length( palmLoad( p, p, n, BodyLoad{}, bent, false ) ) > .3f )
				wrist |= 1u << n;
		} else if ( z >= -103.f && tag > 244.f && tag < 260.f ) {
			const BodyLoad load{ V4{ .74f, .72f, 0, 0 }, V4{ .3f, .5f, 0, 0 } };
			const auto now = palmLoad( p, p, n, load, bent, false );
			const auto prior = palmLoad( p, p, n, load, still, false );
			check( simd_all( now == prior ), "wrist shear moved the pressure patch" );
			if ( simd_length( now ) > .1f )
				palm |= 1u << n;
		}
	}
	printf( "indexed repairs pin %x centre %x normals %x tissue %x wrist %x heel %x\n", pin, crown, flank, bed,
			wrist, palm );
	check( pin == 31 && crown == 31 && flank == 31, "incomplete indexed repair" );
	check( bed == 3 && wrist == 3 && palm == 3, "unbound wrist or heel" );
}

// Measure the five palmar material regions independently of rigid
// travel. A fist alone can conceal a dead channel and a frozen normal.
void foldCoverage( const Mesh& mesh, const std::vector<uint8_t>& used ) {
	using namespace applause;
	Fingers bones = articulate( Aim{} );
	float travel[10]{}, bend[10]{};
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		const Vertex& v = mesh.vertices[i];
		if ( !used[i] || v.uv.w < 1 || v.uv.w > 2 || v.uv.z <= 244.f || v.uv.z >= 324.f )
			continue;
		const int k = int( v.uv.z * .125f + .5f ) - 31;
		const int n = int( v.uv.w ) - 1;
		const V3 p = v.p.xyz, a = v.n.xyz;
		const auto apply = [&]( bool normal ) { return foldPoint( p, a, v.uv, v.c.w, n, bones, normal ); };
		const auto exercise = [&]( int lane ) {
			bones.sheet[lane / 4][lane % 4] = 1.f;
			const float moved = simd_distance( p, apply( false ) );
			bones.sheet[lane / 4][lane % 4] = 0;
			return moved;
		};
		constexpr int pulls[8] = { 12, 12, 3, 3, 12, 0, 6, 9 };
		const int lane = k < 2 ? 30 + n : 15 * n + pulls[k - 2];
		check( exercise( 15 * ( 1 - n ) ) == 0 && exercise( 15 * ( 1 - n ) + 12 ) == 0 &&
				   exercise( 30 + ( 1 - n ) ) == 0,
			   "opposite palm crossed material channels" );
		if ( k >= 2 && k < 6 )
			check( exercise( 15 * n + ( k < 4 ? 3 : 12 ) ) == 0, "thumb and distal banks coupled" );
		travel[k] = std::max( travel[k], exercise( lane ) );
		bones.sheet[lane / 4][lane % 4] = 1;
		const auto b = apply( true );
		bones.sheet[lane / 4][lane % 4] = 0;
		check( std::abs( simd_length( b ) - 1 ) < .0001f, "nonunit palmar normal" );
		bend[k] = std::max( bend[k], simd_distance( a, b ) );
	}
	for ( int k = 0; k < 10; ++k ) {
		printf( "palm region %d travel %.3f cm normal change %.4f\n", k + 30, travel[k], bend[k] );
		check( travel[k] > .05f && bend[k] > .012f, "unresponsive palm region" );
	}
}

void missingFold( int lost ) {
	using namespace applause;
	std::ifstream input( handSource, std::ios::binary );
	std::string data{ std::istreambuf_iterator<char>( input ), {} };
	check( data.size() > 12, "missing hand data" );
	uint32_t count;
	std::memcpy( &count, data.data() + 4, 4 );
	check( count > 0 && count <= ( data.size() - 12 ) / sizeof( Vertex ), "invalid hand fixture" );
	for ( uint32_t i = 0; i < count; i++ ) {
		auto* out = data.data() + 12 + i * sizeof( Vertex );
		Vertex v;
		std::memcpy( &v, out, sizeof v );
		// Lose the right distal bank but keep all triangle and digit IDs.
		if ( !lost && v.uv.z > 284.f && v.uv.z < 292.f ) {
			v.uv.z = 0;
			v.c.w = 0;
		} else if ( lost == 1 && v.uv.z < 0 && v.uv.w == 1.f )
			v.uv.z = 0;
		else if ( lost == 2 && v.uv.z == 357 && v.uv.w == 2.f )
			v.uv.z = 359.f;
		else if ( lost == 3 && v.uv.z == 356 && v.uv.y == 204 )
			v.uv.y = 203.f;
		std::memcpy( out, &v, sizeof v );
	}
	std::istringstream altered( std::move( data ) );
	Mesh into;
	into.vertices.resize( 1 );
	into.indices.resize( 3 );
	bool refused = false;
	try {
		readSurface( into, altered, "missing distal bank", true );
	} catch ( const std::runtime_error& error ) {
		refused = std::string_view( error.what() ).ends_with( "unbound terminal surfaces" );
	}
	check( refused && into.vertices.size() == 1 && into.indices.size() == 3, "partial hand accepted" );
}

void surface() {
	Mesh m;
	makePlayer( 9, m );
	applause::PressPatch patch;
	patch.bind( m, 0, uint32_t( m.indices.size() ) );
	for ( float angle : { -.91f, 2.69f } ) {
		for ( float side : { -1.f, 1.f } ) {
			pressureTurn( patch, angle, side, false );
			pressureTurn( patch, angle, side, true );
		}
	}
	std::vector<uint8_t> used( m.vertices.size() );
	for ( auto index : m.indices )
		used.at( index ) = !sectionCap( m.vertices.at( index ).uv );
	repairCoverage( m, used );
	foldCoverage( m, used );
	unsigned digits = 0;
	for ( size_t i = 0; i < m.vertices.size(); ++i )
		if ( used[i] ) {
			const auto v = m.vertices[i];
			if ( v.uv.w > 2 || v.uv.y < 200 )
				continue;
			if ( std::abs( v.uv.x ) > 3 || v.uv.y > 209 )
				printf( "vertex %zu x %.9f y %.9f\n", i, v.uv.x, v.uv.y );
			check( std::abs( v.uv.x ) <= 3 && v.uv.y <= 209 &&
					   ( v.uv.x >= 0 || digitDistance( v.uv, int( v.uv.y ) - 200 ) > 0.f ),
				   "invalid hand binding" );
			if ( v.uv.x == 3 && v.p.w == 35 )
				digits |= 1u << ( int( v.uv.y ) - 200 );
		}
	check( digits == 1023, "missing independent nail link" );
	bool clear = true, contact = false;
	for ( int second = 0; second < 2; ++second ) {
		float minimum = 1.e6f, lowPress = 1.e6f, worst = 0, peakVelocity = 0;
		int ordinal = -1;
		applause::PalmarDrive driveTrain;
		applause::Aim grip;
		std::vector<V3> previous( m.vertices.size() );
		V3 at{};
		for ( int tick = 0; tick <= 342; ++tick ) {
			const float f = tick <= 240 ? .65f * tick / 240 : .65f + .35f * ( tick - 240 ) / 102;

			const auto links = applause::pose( f, second );
			driveTrain.advance( grip, dt, f, second, V3{ 640, 0, 0 }, false );
			const auto skin = applause::articulate( grip );

			float low = 1.e6f;
			for ( size_t i = 0; i < m.vertices.size(); ++i ) {
				if ( !used[i] )
					continue;
				const auto& v = m.vertices[i];
				if ( v.uv.w > 2 )
					continue;
				V3 p = v.p.xyz;
				p = foldPoint( p, v.n.xyz, v.uv, v.c.w, int( v.uv.w ) - 1, skin, false );
				p += palmLoad( p, p, int( v.uv.w ) - 1, driveTrain.deformation(), skin, false );
				p = fingerPoint( p, v.uv, skin, false );
				p = simd_mul( links[int( v.uv.w ) - 1], simd_make_float4( p, 1 ) ).xyz;
				check( std::isfinite( simd_length_squared( p ) ), "non-finite posed point" );
				if ( tick )
					peakVelocity = std::max( peakVelocity, simd_distance( p, previous[i] ) );
				previous[i] = p;
				if ( tick == 342 || !tick )
					worst = std::max( worst, simd_distance( p, v.p.xyz ) );
				if ( p.z < minimum ) {
					minimum = p.z;
					ordinal = tick;
					at = v.p.xyz;
				}
				low = std::min( low, p.z );
			}
			if ( second && tick >= 220 && tick <= 293 && tick % 4 == 0 )
				printf( "floor %d %.2f\n", tick, low );
			if ( second && tick >= 238 && tick <= 252 )
				lowPress = std::min( lowPress, low );
		}
		printf(
			"call %d floor %.3f cm at tick %d bind (%.1f %.1f %.1f) press %.3f return %.6f peak %.2f cm/tick\n",
			second + 1, minimum, ordinal, at.x, at.y, at.z, second ? lowPress : 0, worst, peakVelocity );
		check( worst < .002f, "unclosed cycle" );
		clear &= minimum >= -.05f;
		if ( second )
			contact = lowPress < 1.5f;
	}
	check( clear, "hand passed through the floor" );
	check( contact, "press did not reach street" );
	// Match Batch upload before the first live tick. Release both vectors
	// and remove the original acceleration structure before the query.
	std::vector<Vertex>().swap( m.vertices );
	std::vector<uint32_t>().swap( m.indices );
	auto loaded = patch;
	patch = {};
	pressureTurn( loaded, -.91f, 1.f, false );
	printf( "Upload released. Retained %zu palm sites and %zu corners (%zu bytes).\n", loaded.sites.size(),
			loaded.corners.size(),
			loaded.sites.capacity() * sizeof( Vertex ) + loaded.corners.capacity() * sizeof( uint16_t ) );
	loaded.sites.clear();
	bool detected = false;
	try {
		pressureTurn( loaded, -.91f, 1.f, false );
	} catch ( const std::logic_error& ) {
		detected = true;
	}
	check( detected, "Accepted missing contact vertices" );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	sweep();
	for ( bool second : { false, true } ) {
		for ( float angle : { 0.f, 2.83f, -.91f, .61f } )
			for ( float range : { 312.f, 640.f, 906.f } )
				pursuit( second, false, range, angle );
		pursuit( second, true, 640, 0 );
		for ( float angle : { -.91f, 2.83f } ) {
			for ( float range : { 312.f, 640.f, 906.f } )
				pursuit( second, false, range, angle, true );
			pursuit( second, true, 640, angle, true );
		}
	}
	firstSite();
	compliance();
	for ( int i = 0; i < 4; ++i )
		missingFold( i );
	surface();
}
