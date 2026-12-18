// Delivered rig poses on ordinary fixed ticks. Report the shape independently
// from sole contact. A correct baseline and a smooth joint trace still need
// review in the game camera with the complete costume.
#include "tests/FootSupport.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Resources/Generated/SkeletonBind.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/Characters/Garments/Jewellery.hpp"
#include <iterator>
#include <memory>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
using namespace orra;
namespace {
void check( bool value, const char* reason ) {
	if ( !value )
		throw std::runtime_error( reason );
}
V3 at( const Rig& r, int slot, V3 bind ) {
	return simd_mul( r.bones[slot], simd_make_float4( bind, 1.f ) ).xyz;
}
struct Outline {
	static constexpr auto& bind = resources::SkeletonBind::Nell.data;
	// These are the fitted pivots of the original Night pose in Rig.cpp.
	static constexpr V3 collarCm{ -2.32545f, .83349f, 134.38424f }, skullCm{ 0, 0, 151.8f };
	V3 hip, collar, face, left, right, foot[2], knee[2];
	float raised, sternum;
	static float angle( V3 d ) { return std::atan2( d.z, simd_length( d.xy ) ) * 57.29578f; }
	float lean() const {
		V3 d = collar - hip;
		return std::atan2( d.x, d.z ) * 57.29578f;
	}
	float spread() const { return foot[0].x - foot[1].x; }
	explicit Outline( const Rig& r )
		: hip( at( r, 0, bind.hipCentreCm ) ), collar( at( r, 15, collarCm ) ), face( at( r, 2, skullCm ) ),
		  left( at( r, 5, bind.leftWristCm ) ), right( at( r, 8, bind.rightWristCm ) ),
		  raised( angle( r.bones[2].columns[0].xyz ) ), sternum( angle( r.bones[1].columns[0].xyz ) ) {
		for ( int i = 0; i < 2; ++i ) {

			foot[i] = at( r, 11 + 3 * i, i ? bind.rightAnkleCm : bind.leftAnkleCm );
			knee[i] = at( r, 10 + 3 * i, i ? bind.rightKneeCm : bind.leftKneeCm );
		}
	}
};
struct Track {
	test::FootSupport floor[2];
	float soleGap = 0, slip = 0, kneeStep = 0, handStep = 0, headStep = 0, footStep = 0, contactStep = 0;
	int noSupport = 0, firstLift[2]{ -1, -1 }, slipAt = 0, kneeAt = 0, handAt = 0, footAt = 0;
	std::optional<Outline> prev;
	void take( const Rig& r, int t ) {
		bool down = false;
		const Outline curr( r );
		for ( int i = 0; i < 2; ++i ) {
			auto s = floor[i].observe( r, i, r.supportZ() );
			if ( s.lift && firstLift[i] < 0 )
				firstLift[i] = t;
			soleGap = std::min( soleGap, s.gapCm );
			down |= s.down;
			if ( s.linked && s.driftCm > slip ) {
				slip = s.driftCm;
				slipAt = t;
			}
			if ( s.linked && std::max( s.gapCm, s.previousGapCm ) < .01f )
				contactStep = std::max( contactStep, s.driftCm );
			if ( !prev )
				continue;
			const auto step = simd_distance( curr.knee[i], prev->knee[i] );
			const auto shoe = simd_distance( curr.foot[i], prev->foot[i] );
			if ( step > kneeStep ) {
				kneeStep = step;
				kneeAt = t;
			}
			if ( shoe > footStep ) {
				footStep = shoe;
				footAt = t;
			}
		}
		if ( !down )
			++noSupport;
		if ( prev ) {
			const float speed =
				std::max( simd_distance( curr.left, prev->left ), simd_distance( curr.right, prev->right ) );
			if ( speed > handStep ) {
				handStep = speed;
				handAt = t;
			}
			headStep = std::max( headStep, simd_distance( curr.face, prev->face ) );
		}
		prev = curr;
	}
	void print( const char* label ) const {
		std::printf( "%s lift %d/%d unsupported %d floor %.5f near %.5f@%d contact %.5f knee %.4f@%d ankle "
					 "%.4f@%d wrist %.4f@%d head %.4f\n",
					 label, firstLift[0], firstLift[1], noSupport, soleGap, slip, slipAt, contactStep, kneeStep,
					 kneeAt, footStep, footAt, handStep, handAt, headStep );
	}
};
void trace( const char* label, const Outline& p ) {
	std::printf( "%s pitch belt-to-neck %.2f sternum %.2f face %.2f ankleForeAft %.2f hip %.1f,%.1f knees "
				 "%.1f/%.1f hand %.1f/%.1f\n",
				 label, p.lean(), p.sternum, p.raised, p.spread(), p.hip.x, p.hip.z, p.knee[0].z, p.knee[1].z,
				 p.left.z, p.right.z );
}
struct Lab {
	City city;
	Cast cast;
	Rig ready;
	Lab() {
		auto actor = std::make_shared<Nell>();
		actor->load();
		auto eyes = std::make_shared<EyeStudy>();
		eyes->baseline = actor->prepareEyes( eyes.get() );
		auto skin = combat::ReceivingSkin::fit( actor );
		Groom groom;
		groom.load( actor->mesh );
		ready.attachEyes( eyes );
		ready.attachSurfaces( skin );
		ready.attachDress( actor->dress );
		ready.attachSettings( actor->settings );
		ready.attachStrands( groom.study );
		city.stream( V3{} );
		cast.load();
	}
	// Drive the character through a full change of pace on one
	// continuous support history. Start and finish with the full
	// unmodified direction. Sweep through partial and full stick
	// with run held. The speed bands are observations of
	// real travel. No target pitch or timing is written to the rig.
	void pacing( V2 axis, int lane ) {
		Rig r = ready;
		const auto name = "pace-" + std::to_string( lane );
		Track track;
		struct Band {
			int count = 0;
			double speed = 0, floorZ = 0, chest = 0, eyes = 0, forehead = 0;
			float excursion = 0;
			void add( const Rig& actor ) {
				const Outline p( actor );
				speed += actor.speed;
				floorZ += p.hip.z;
				chest += p.sternum;
				eyes += p.raised;
				forehead += p.face.z;
				excursion = std::max( excursion, simd_distance( p.foot[0], p.foot[1] ) );
				++count;
			}
			void report( int i ) const {
				check( count > 0, "Missing travel band" );
				std::printf( " %d: %.2f cm/s hip %.2f chest %.2f gaze %.2f skull %.2f stride %.2f\n", i,
							 speed / count, floorZ / count, chest / count, eyes / count, forehead / count,
							 excursion );
			}
		} bands[5];
		std::optional<Rig> resume;
		std::optional<Outline> rest;
		constexpr int run = 178;
		constexpr int duration = 180;
		constexpr int stop = run + duration * 5;
		constexpr int rise = stop + 110;
		const auto x = PlayerIntent::bit( ActionKey::Crouch );
		for ( int i = 0; i < rise + 275; ++i ) {
			PlayerIntent intent{};
			if ( i >= 43 && i < rise )
				intent.held = x;
			if ( i == 43 )
				intent.pressed = x;
			const int period = i >= run && i < stop ? ( i - run ) / duration : -1;
			const float gain = period < 0 ? 0.f : period == 1 || period == 3 ? .52f : 1.f;
			auto step = [&]( Rig& actor ) {
				actor.stepTick( axis * gain, period >= 1 && period <= 3, city, cast, false, false, {}, false,
								intent );
			};
			if ( i == run + 2 * duration + 27 && lane == 0 )
				resume.emplace( r );
			step( r );
			if ( resume ) {
				step( *resume );
				check( resume->digest() == r.digest(), "Pace lost its acceleration after restore" );
				if ( i > run + 3 * duration + 42 )
					resume.reset();
			}
			if ( i == 36 )
				rest.emplace( r );
			if ( i >= 42 ) {
				int air = track.noSupport;
				track.take( r, i );
				if ( track.noSupport > air )
					check( i >= run + 2 * duration && i < run + 3 * duration + 100,
						   "Unsupported careful step" );
			}
			check( !r.dashing(), "Shift caused a burst" );
			check( !r.airborne(), "Pace change invoked a jump or knockback" );
			if ( period >= 0 && ( i - run ) % duration >= 100 )
				bands[period].add( r );
		}
		track.print( name.c_str() );
		for ( int i = 0; i < 5; ++i )
			bands[i].report( i );
		check( track.soleGap > -.08f, "Sole below grade during pace change" );
		check( bands[0].speed / bands[0].count < 40. && bands[4].speed / bands[4].count < 40. &&
				   bands[2].speed / bands[2].count > 3. * bands[0].speed / bands[0].count,
			   "Run required a second input or careful pace drifted" );
		check( bands[0].speed < bands[1].speed && bands[1].speed < bands[2].speed &&
				   bands[2].speed > bands[3].speed && bands[3].speed > bands[4].speed,
			   "Travel input saturated" );
		// A real change in carriage, independent of small oscillations
		// through passing and support. Keep the final gaze opposite curl.
		check( bands[2].chest > bands[1].chest && bands[1].chest > bands[0].chest &&
				   bands[2].chest > bands[3].chest && bands[3].chest > bands[4].chest &&
				   bands[2].forehead > bands[0].forehead && bands[2].forehead > bands[4].forehead,
			   "Torso did not open and settle with speed" );
		check( r.speed == 0 && !( r.actions() & x ), "Lost release after crouched drive" );
		const Outline end( r );
		for ( int i = 0; i < 2; i++ )
			check( simd_distance( end.foot[i], rest->foot[i] ) < .15f,
				   "Pacing did not return both soles to rest" );
	}
	void trial( std::string label, V2 direction, int release, int repress = 0 ) {
		auto r = ready;
		Track track;
		std::optional<Outline> start;
		bool held = false;
		for ( int i = 0; i < release + 215; ++i ) {
			const bool x = i >= 54 && i < release && !( repress && i >= repress && i < repress + 13 );
			PlayerIntent key{};
			if ( x ) {
				key.held = PlayerIntent::bit( ActionKey::Crouch );
				if ( !held )
					key.pressed = key.held;
			}
			held = x;
			const bool drive = i >= 197 && i < 275;
			r.stepTick( drive ? direction : V2{}, false, city, cast, false, false, {}, false, key );
			if ( i == 50 )
				start.emplace( r );
			if ( i >= 51 )
				track.take( r, i );
			if ( i == 181 && release > i ) {
				const Outline settled( r );
				trace( label.c_str(), settled );
				check( settled.lean() > start->lean() && settled.raised > start->raised,
					   "Lost chest and head opposition" );
				check( settled.spread() > start->spread() && settled.knee[1].z < settled.knee[0].z,
					   "Expected a stagger over the left print" );
				check( track.firstLift[0] < 0 && track.firstLift[1] > 0, "Rear shoe needs a free step" );
			}
			if ( i == release - 1 && i > 300 )
				trace( "regathered", Outline( r ) );
			if ( r.airborne() )
				throw std::runtime_error( "Uncommanded flight" );
		}
		track.print( label.c_str() );
		const Outline end( r );
		check( simd_distance( end.foot[0], start->foot[0] ) < .15f &&
				   simd_distance( end.foot[1], start->foot[1] ) < .15f,
			   "Foot did not return to Listening" );
		check( !track.noSupport && track.soleGap > -.08f, "Lost grade" );
	}
};
} // namespace
int main( int argc, char** argv ) {
	try {
		// The full costume advances at 120 Hz. Keep the default exhaustive
		// run and allow disjoint pairs of directions on the shared machine.
		const std::string_view part = argc > 1 ? argv[1] : "";
		constexpr std::string_view groups[]{ "--front", "--right", "--back", "--left", "--settling" };
		int chosen = -1;
		if ( argc != 1 ) {
			check( argc == 2, "Expected a single crouch group" );
			auto found = std::find( std::begin( groups ), std::end( groups ), part );
			check( found != std::end( groups ), "Unknown crouch group" );
			chosen = int( found - std::begin( groups ) );
		}
		Lab lab;
		for ( int i = 0; i < 8; i++ ) {
			if ( chosen >= 0 && chosen != i / 2 )
				continue;
			const double theta = i * .7853981633974483;
			lab.pacing( { float( std::cos( theta ) ), float( std::sin( theta ) ) }, i );
		}
		if ( chosen < 0 || chosen == 4 )
			lab.trial( "sustain", {}, 425 );
		for ( int i = 0; i < 8; ++i ) {
			if ( chosen >= 0 && chosen != i / 2 )
				continue;
			const double theta = i * .7853981633974483;
			lab.trial( "low-" + std::to_string( i ), { float( std::cos( theta ) ), float( std::sin( theta ) ) },
					   425 );
		}
		if ( chosen >= 0 && chosen != 4 )
			return 0;
		for ( int t : { 55, 63, 74, 83, 94, 110, 134 } )
			lab.trial( "release-" + std::to_string( t ), {}, t );
		for ( int t : { 64, 75, 87, 109 } )
			lab.trial( "reverse-" + std::to_string( t ), {}, 251, t );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "Crouch test failed %s\n", e.what() );
		return 1;
	}
}
