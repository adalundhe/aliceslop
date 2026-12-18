#include <numeric>
// Delivered rig poses on ordinary fixed ticks. Report the shape independently
// from sole contact. A correct baseline and a smooth joint trace still need
// review in the game camera with the complete costume.
#include "tests/FootSupport.hpp"
#include "OrraGloveData.h"
#include "Game/Characters/Nell/CervicalBinding.hpp"
#include "Game/Characters/Nell/CharacterSetup.hpp"
#include "Game/Characters/Locomotion/LowPace.hpp"
#include "Game/Characters/Locomotion/CarriedStep.hpp"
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
// Read final matrices after carrying, combat and equipment. This is
// independent of the pose's internal targets, articulation and camera.
struct Posture {
    using Link = spine::Cervical;
    const resources::SkeletonBind::Data& bind = resources::SkeletonBind::Nell.data;
    float arc, tilt, raise, separation, hipHeight, sight, leftOpen, rightOpen;
    float crest, midline, shieldBend, swordBend;
    static float wrist( const Rig& r, int side ) {
        // The general hand-tail marker is offset from the middle knuckle.
        // Read the true lever after the handover to the equipped arm.
        const auto& skeleton = resources::SkeletonBind::Nell.data;
        const int link = 5 + side * 3;
        const auto elbow = at( r, link - 1, side ? skeleton.rightElbowCm : skeleton.leftElbowCm );
        const auto pivot = at( r, link, side ? skeleton.rightWristCm : skeleton.leftWristCm );
        const auto& site = OrraGlove::Bones[side][2][1].Head;
        const auto knuckle = at( r, link, V3{ float( site.X ), float( site.Y ), float( site.Z ) } );
        const auto u = pivot - elbow, v = knuckle - pivot;
        check( simd_length( u ) > 0.f && simd_length( v ) > 0.f, "Degenerate hand or forearm" );
        return std::atan2( simd_length( simd_cross( u, v ) ), simd_dot( u, v ) ) * 57.29578f;
    }
    void carrying() const {
        check( shieldBend < 10.f && swordBend < 7.f, "Carried wrist departed from its forearm" );
    }
    explicit Posture( const Rig& r ) {
        shieldBend = wrist( r, 0 );
        swordBend = wrist( r, 1 );
        V3 p[] = {at(r,0,bind.hipCentreCm),at(r,0,bind.waistCm),at(r,16,bind.lumbarCm),
            at(r,17,bind.ribsCm),at(r,15,bind.neckCm)};
        const auto path=p[4]-p[0];
        const auto span=simd_length(path.xz);
        check(span>0.f,"Degenerate sagittal line");
        arc=0.f;
        for(unsigned i=1;i<4;++i) {
            const auto v=p[i]-p[0];
            arc=std::max(arc,std::abs(path.x*v.z-path.z*v.x)/span);
        }
        const auto profile = [&]( V3 sample ) {
            const auto a = sample - p[0];
            return ( path.x * a.z - path.z * a.x ) / span;
        };
        crest = profile( p[3] );
        midline = profile( p[2] );
        tilt=std::atan2(path.z,path.x)*57.29578f;
        hipHeight=p[0].z+r.position.z-r.supportZ();
        const auto trunk=simd_quaternion(r.bones[1]);
        const auto head=simd_quaternion(r.bones[2]);
        const auto relative=simd_mul(simd_conjugate(trunk),head);
        const auto front=simd_act(relative,V3{1,0,0});
        raise=Outline::angle(front);
        const auto neck=spine::physical::AsymmetricJointEnvelope::makeNeckPreset();
        const auto legal=spine::physical::evaluateAsymmetricEnvelope(neck,relative.vector,V3{},Link::Constraints{});
        check(std::isfinite(legal.violationRad)&&legal.violationRad<.0005f,"Final neck outside joint envelope");
        separation=simd_distance(at(r,2,bind.headCm),p[4]);
        const float rest=simd_distance(bind.headCm,bind.neckCm);
        check(std::isfinite(separation)&&separation<1.12f*rest&&separation>.87f*rest,"Neck failed to carry the skull");
        auto knee=[](V3 hip,V3 centre,V3 ankle) {
            return std::acos(std::clamp(simd_dot(simd_normalize(hip-centre),simd_normalize(ankle-centre)),-1.f,1.f))*57.29578f;
        };
        leftOpen=knee(at(r,9,bind.leftHipCm),at(r,10,bind.leftKneeCm),at(r,11,bind.leftAnkleCm));
        rightOpen=knee(at(r,12,bind.rightHipCm),at(r,13,bind.rightKneeCm),at(r,14,bind.rightAnkleCm));
        const auto eyes=r.eyes.axis[0].xyz+r.eyes.axis[1].xyz;
        sight=Outline::angle(simd_act(head,eyes));
    }
    void held( const Outline& body ) const {
        std::printf("  hip %.2f sagittal %.2f arc %.3f knees %.1f/%.1f neck %.2f cm %.2f deg head %.2f sight %.2f\n",
            hipHeight,tilt,arc,leftOpen,rightOpen,separation,raise,body.raised,sight);
        // The two rejected profiles bracket this authored movement. A low
        // seat with a 9.8 cm hump and a horizontal reach with straightening
        // knees must both fail. These are regression bounds for this take.
        std::printf("  rib %.2f lumbar %.2f wrists %.2f / %.2f\n", crest, midline, shieldBend, swordBend);
        check( hipHeight > 49.f && hipHeight < 62.f && leftOpen > 78.f && leftOpen < 113.f &&
               rightOpen > 58.f && rightOpen < 102.f, "Lost the supported, bent-knee hold" );
        check( tilt > 28.f && tilt < 49.f && arc < 4.f && crest > 1.f && crest > midline && midline > 0.f,
               "Expected a mild convex arc at the upper ribs" );
        carrying();
        check(body.raised<0.f && raise>0.f && sight>body.raised,"Head and gaze did not separate in the hold");
    }
};
struct Track {
	test::FootSupport floor[2];
	float soleGap = 0, slip = 0, kneeStep = 0, handStep = 0, headStep = 0, footStep = 0, contactStep = 0;
	int noSupport = 0, firstLand[2]{ -1, -1 }, firstLift[2]{ -1, -1 }, slipAt = 0, kneeAt = 0, handAt = 0, footAt = 0;
	std::optional<Outline> prev;
	void take( const Rig& r, int t ) {
		bool down = false;
		const Outline curr( r );
        const Posture final( r );
        (void)final;
		for ( int i = 0; i < 2; ++i ) {
			auto s = floor[i].observe( r, i, r.supportZ() );
			if ( s.lift && firstLift[i] < 0 )
				firstLift[i] = t;
            if ( s.plant && firstLift[i] >= 0 && firstLand[i] < 0 )
                firstLand[i] = t;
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
// An arm can have a small arc but reverse at every tread. Count turns
// only after the elbow travels two degrees away from the last extreme.
struct ArmTravel {
    float start{}, previous{}, edge{}, low = 180.f, high = -180.f, travel{};
    int count{}, direction{}, turns{};
    void add( const Rig& r, int i ) {
        const auto& b = Outline::bind;
        const V3 d = at( r, 4 + 3 * i, i ? b.rightElbowCm : b.leftElbowCm )
                   - at( r, 3 + 3 * i, i ? b.rightShoulderCm : b.leftShoulderCm );
        const float a = std::atan2( d.x, -d.z ) * 57.29578f;
        check( std::isfinite( a ), "Nonfinite upper arm" );
        low = std::min( low, a );
        high = std::max( high, a );
        if ( count++ == 0 ) {
            start = previous = edge = a;
            return;
        }
        travel += std::abs( a - previous );
        previous = a;
        if ( !direction ) {
            if ( std::abs( a - start ) < 2.f )
                return;
            direction = a > start ? 1 : -1;
            edge = a;
        } else if ( ( a - edge ) * direction >= 0.f ) {
            edge = a;
        } else if ( ( a - edge ) * direction < -2.f ) {
            ++turns;
            direction = -direction;
            edge = a;
        }
    }
};
// Exercise the configured phase conversion with a signed wrap and
// multiple laps. A pause, a cancelled entry and a restored tick must
// not create a second independent clock.
void phaseTest() {
    const auto& profile = CharacterSetup::standalone().traversal.lowLine;
    using Carry = gesture::CarriedStep;
    check( Carry::share( profile, profile.armExchange[0], 1 ) == 0.
        && Carry::share( profile, profile.armExchange[1], 1 ) == 1.
        && Carry::share( profile, profile.armExchange[1], 0 ) == 0., "Uncommanded exchange" );
    for ( float bearing : { 0.f, .25f, .5f, .75f, 1.f } ) {
        const auto start = profile.armExchange[0];
        const auto finish = std::lerp( profile.armExchange[1], profile.obliqueFinish, bearing );
        check( Carry::share( profile, start, 1, bearing ) == 0.f &&
               Carry::share( profile, finish, 1, bearing ) == 1.f &&
               std::abs( Carry::share( profile, std::midpoint( start, finish ), 1, bearing ) - .5f ) < 1.e-5f,
               "Carriage exchange did not follow the travel bearing" );
    }
    auto sideAt = [&]( float angle ) {
        const double ray = angle * M_PI / 180.;
        return Carry::obliqueShare( profile, { std::cos( ray ), std::sin( ray ), 0. } );
    };
    for ( float sign : { -1.f, 1.f } ) {
        check( sideAt( sign * profile.oblique[0] ) < 1.e-5f &&
               std::abs( sideAt( sign * .5f * ( profile.oblique[0] + profile.oblique[1] ) ) - .5f ) < 1.e-5f &&
               sideAt( sign * profile.oblique[1] ) > .99999f, "Crossing carry changed on opposite lead" );
    }
    for ( float period : {profile.armStrides, 1.f, 2.5f} ) {
        auto p = profile;
        p.armStrides = period;
        for ( double sign : {-1., 1.} ) {
            Carry clock;
            for ( int i = 0; i <= 384; ++i ) {
                const double phase = sign * double( i ) / 64.;
                const float support = float( std::remainder( 2. * M_PI * phase, 2. * M_PI ) );
                clock.advance( p, support, 1. );
                check( clock.tracking && clock.cycle >= 0. && clock.cycle < 1.
                    && std::abs( std::remainder( clock.cycle - phase / period, 1. ) ) < 2.e-6,
                       "Arm advance did not track the supporting foot" );
                const auto still = clock.cycle;
                clock.advance( p, support, 1. );
                check( clock.cycle == still, "Arm advanced during a pause" );
            }
            clock.advance( p, .5f, 0. );
            check( !clock.tracking && clock.cycle == 0., "Carry still present after release" );
            clock.advance( p, -2.f, .5 );
            check( clock.tracking && clock.cycle == 0., "Carried stale support into a new entry" );
        }
    }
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
        // Clear approaches selected on the loaded city. Exercise the
        // complete motor envelope on dry level ground in each direction.
        // A wall contact makes the speed comparison invalid immediately.
        const V2 start[] = {
            V2{ -750.0f, 0.0f },
            V2{ -700.0f, -300.0f },
            V2{ -400.0f, -400.0f },
            V2{ -50.0f, -300.0f },
            V2{ 50.0f, 0.0f },
            V2{ -50.0f, 300.0f },
            V2{ -400.0f, 400.0f },
            V2{ -700.0f, 300.0f }
        };
        Rig r = ready;
        r.position.xy = start[lane];
        city.stream( r.position );
        const auto& settings = CharacterSetup::standalone();
        check( city.room( r.position, settings.body.capsuleRadiusCm, settings.traversal.standingHeightCm )
                  && std::abs( city.floor( r.position ) - r.position.z ) < .01f,
               "Changed grade or obstruction at the start of the crouch run" );
		const auto name = "pace-" + std::to_string( lane );
		Track track;
		struct Band {
			int count = 0;
            double speed = 0, floorZ = 0, chest = 0, eyes = 0, forehead = 0;
            double knee = 0, tilt = 0;
            ArmTravel arms[2];
            double mean( double sample ) const { return sample / count; }
			float excursion = 0, chestArc = 0, highest = -90, lowest = 90, extension = 0;
			void add( const Rig& actor ) {
				const Outline p( actor );
				const Posture seated( actor );
                seated.carrying();
                knee += .5 * ( seated.leftOpen + seated.rightOpen );
                tilt += seated.tilt;
                for ( int arm = 0; arm < 2; ++arm )
                    arms[arm].add( actor, arm );
                chestArc=std::max(chestArc,seated.arc);
                highest=std::max(highest,seated.tilt);
                lowest=std::min(lowest,seated.tilt);
                extension=std::max(extension,seated.raise);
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
            if ( r.wallStops().count ) {
                std::fprintf( stderr, "Lane %d tick %d, travel blocked at %.2f %.2f %.2f\n",
                              lane, i, r.position.x, r.position.y, r.position.z );
                check( false, "Crouch pacing lane is obstructed" );
            }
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
        // Compare the submitted motion with an independent, settled request
        // from the same motor. The two unboosted endpoints must agree.
        for ( int i = 0; i < 5; ++i ) {
            const auto& band = bands[i];
            const float gain = i == 1 || i == 3 ? .52f : 1.f;
            const float boost = i >= 1 && i <= 3 ? 1.f : 0.f;
            gesture::LowPace request;
            float expected = 0;
            for ( int k = 0; k < 360; ++k )
                expected = request.ask( 1.f, gain, boost, 0.f, 1.f, axis.x, 1.f / 120.f );
            std::printf( "   requested %.2f actual %.2f knee %.2f tilt %.2f range %.2f..%.2f arc %.2f extension %.2f\n",
                expected, band.mean( band.speed ), band.mean( band.knee ), band.mean( band.tilt ),
                band.lowest, band.highest, band.chestArc, band.extension );
            for ( const auto& arm : band.arms )
                std::printf( "   upper arm %.2f..%.2f travel %.2f turns %d\n", arm.low, arm.high, arm.travel, arm.turns );
            check( std::abs( band.mean( band.speed ) - expected ) <= .05 * expected,
                   "Crouched speed departed from the motor request" );
        }
        check( std::abs( bands[0].mean( bands[0].speed ) - bands[4].mean( bands[4].speed ) ) < 3.,
               "Failed to resume the careful pace" );
		check( bands[0].speed < bands[1].speed && bands[1].speed < bands[2].speed &&
				   bands[2].speed > bands[3].speed && bands[3].speed > bands[4].speed,
			   "Travel input saturated" );
        // A quicker pace can shorten the horizontal distance between
        // shoes. Measure how the moving body opens at the knees and hip.
        for ( const auto& band : bands ) {
            check( band.highest < 52.f && band.lowest > 23.f && band.chestArc < 4.0f,
                   "Lost crouch while changing pace" );
            check( band.eyes < 0 && band.extension < 46.f, "Raised skull at speed" );
        }
        const auto& quick = bands[2];
        for ( int band : {0, 4} ) {
            const auto& slow = bands[band];
            check( quick.mean( quick.knee ) > slow.mean( slow.knee )
                && quick.mean( quick.tilt ) > slow.mean( slow.tilt )
                && quick.mean( quick.floorZ ) > slow.mean( slow.floorZ ),
                   "Knees, back and belt did not open at speed" );
        }
        if ( lane == 0 ) {
            for ( const auto& arm : quick.arms ) {
                check( arm.count == 80 && arm.high - arm.low > 3.f && arm.high - arm.low < 21.f,
                       "Fast carried arm stuck or swinging too far" );
                check( arm.turns <= 1 && arm.travel < 25.f, "Arm reversed with the running feet" );
            }
        }
        check( r.speed == 0 && !( r.actions() & x ), "Lost release after crouched drive" );
		const Outline end( r );
		for ( int i = 0; i < 2; i++ )
			check( simd_distance( end.foot[i], rest->foot[i] ) < .15f,
				   "Pacing did not return both soles to rest" );
	}
	void trial( std::string label, V2 direction, int release, int repress = 0 ) {
        auto r = ready;
        city.stream( r.position );
		Track track;
		std::optional<Outline> start;
		bool held = false;
        // Judge the completed split after the same uninterrupted dwell on
        // every entry. A second press can redirect a still-moving boot.
        constexpr int press = 54, pause = 13, dwell = 127;
        const int settledAt = ( repress ? repress + pause : press ) + dwell;
        if ( repress ) check( settledAt < release, "Interrupted hold ended before the support check" );
        for ( int i = 0; i < release + 215; ++i ) {
			const bool x = i >= press && i < release && !( repress && i >= repress && i < repress + pause );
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
            const bool atHold = i == settledAt && release > i;
            const bool afterInterruption = repress && i == press + dwell;
            if ( afterInterruption || atHold ) {
                const Outline settled( r );
                trace( label.c_str(), settled );
                std::printf( "%s support at %d, L %d..%d, R %d..%d, gaps %.3f %.3f, unsupported %d\n",
                             label.c_str(), i, track.firstLift[0], track.firstLand[0], track.firstLift[1],
                             track.firstLand[1], track.floor[0].last.gapCm, track.floor[1].last.gapCm, track.noSupport );
                check( settled.lean() > start->lean() && settled.raised < start->raised,
                       "Lost forward reach or raised chin in crouch" );
                const Posture form( r );
                // Foot redirection is still in progress at the early check
                // for some re-presses. Retain the posture and grip checks,
                // testing the supported knee angles after equal dwell.
                form.carrying();
                if ( atHold )
                    form.held( settled );
                else {
                    std::printf( "  transfer knee L %.2f R %.2f, arc %.2f\n", form.leftOpen, form.rightOpen, form.arc );
                    check( form.tilt > 28.f && form.tilt < 49.f && form.arc < 4.f &&
                           form.crest > 1.f && form.crest > form.midline && form.midline > 0.f,
                           "Lost the upper rib curve during the second transfer" );
                    check( settled.raised < 0.f && form.raise > 0.f && form.sight > settled.raised,
                           "Head and gaze did not separate in the interrupted transfer" );
                    check( form.hipHeight > 49.f && form.hipHeight < 62.f, "Hip escaped the hold during transfer" );
                }
                check( settled.spread() > start->spread() && settled.knee[1].z < settled.knee[0].z,
                       "Expected a stagger over the left print" );
                check( !track.noSupport, "Lost both supports on entry" );
            }
            if ( atHold ) {
                // Both shoes relocate. Lead lands before the rear print leaves the floor.
                check( track.firstLift[0] > 0 && track.firstLand[0] > track.firstLift[0] &&
                       track.firstLift[1] > track.firstLand[0] && track.firstLand[1] > track.firstLift[1] &&
                       track.floor[0].last.down && track.floor[1].last.down && !track.noSupport,
                       "Split stance requires two supported steps" );
			}
			if ( i == release - 1 && i > 300 ) {
                const Outline last( r );
                trace( "regathered", last );
                Posture( r ).held( last );
            }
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
		phaseTest();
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
