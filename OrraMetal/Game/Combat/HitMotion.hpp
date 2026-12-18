#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include "Game/Combat/ResponseFrame.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include <string_view>

namespace game::orra::combat {

struct HitMotionConfig {
	struct SideOmegas {
		float retract = 10.1f;
		float carry = 4.2f;
		float open = 7.6f;
		float sting = 8.9f;
		float knee = 5.6f;
		float wince = 7.4f;
	} sideOmegas{};

	struct BodyOmegas {
		float tuck = 7.1f;
		float axial = 8.2f;
		float list = 6.15f;
		float release = 3.25f;
		float rear = 6.8f;
		float neck = 10.5f;
		float recoil = 9.3f;
		float weight = 5.2f;
		float lift = 9.1f;
		float breathe = 3.2f;
	} bodyOmegas{};

	float angularScaleAxialDegPerSec = 28.4f;
	float angularScaleListDegPerSec = 18.6f;
	float angularScaleRecoilDegPerSec = 12.2f;
	float settlePosEps = 1.e-5f;
	float settleSpeedEps = 1.e-4f;
	float balanceStepThreshold = 0.155f;
	float balanceStepBaseCm = 16.f;
	float balanceStepGainCm = 23.f;

	[[nodiscard]] static constexpr HitMotionConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<HitMotionConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		HitMotionConfig cfg{};
		r.requireObject( "side_omegas", [&]( ::engine::core::ConfigReader& s ) {
			cfg.sideOmegas.retract = s.requireFloat( "retract", 0.1f, 200.f );
			cfg.sideOmegas.carry = s.requireFloat( "carry", 0.1f, 200.f );
			cfg.sideOmegas.open = s.requireFloat( "open", 0.1f, 200.f );
			cfg.sideOmegas.sting = s.requireFloat( "sting", 0.1f, 200.f );
			cfg.sideOmegas.knee = s.requireFloat( "knee", 0.1f, 200.f );
			cfg.sideOmegas.wince = s.requireFloat( "wince", 0.1f, 200.f );
		} );
		r.requireObject( "body_omegas", [&]( ::engine::core::ConfigReader& b ) {
			cfg.bodyOmegas.tuck = b.requireFloat( "tuck", 0.1f, 200.f );
			cfg.bodyOmegas.axial = b.requireFloat( "axial", 0.1f, 200.f );
			cfg.bodyOmegas.list = b.requireFloat( "list", 0.1f, 200.f );
			cfg.bodyOmegas.release = b.requireFloat( "release", 0.1f, 200.f );
			cfg.bodyOmegas.rear = b.requireFloat( "rear", 0.1f, 200.f );
			cfg.bodyOmegas.neck = b.requireFloat( "neck", 0.1f, 200.f );
			cfg.bodyOmegas.recoil = b.requireFloat( "recoil", 0.1f, 200.f );
			cfg.bodyOmegas.weight = b.requireFloat( "weight", 0.1f, 200.f );
			cfg.bodyOmegas.lift = b.requireFloat( "lift", 0.1f, 200.f );
			cfg.bodyOmegas.breathe = b.requireFloat( "breathe", 0.1f, 200.f );
		} );
		r.requireObject( "angular_scales_deg_per_sec", [&]( ::engine::core::ConfigReader& a ) {
			cfg.angularScaleAxialDegPerSec = a.requireFloat( "axial", 0.1f, 500.f );
			cfg.angularScaleListDegPerSec = a.requireFloat( "list", 0.1f, 500.f );
			cfg.angularScaleRecoilDegPerSec = a.requireFloat( "recoil", 0.1f, 500.f );
		} );
		cfg.settlePosEps = r.requireFloat( "settle_pos_eps", 1.e-7f, 0.1f );
		cfg.settleSpeedEps = r.requireFloat( "settle_speed_eps", 1.e-7f, 0.1f );
		cfg.balanceStepThreshold = r.requireFloat( "balance_step_threshold", 0.f, 1.f );
		cfg.balanceStepBaseCm = r.requireFloat( "balance_step_base_cm", 0.f, 200.f );
		cfg.balanceStepGainCm = r.requireFloat( "balance_step_gain_cm", 0.f, 200.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<HitMotionConfig>( std::move( status ).error() );
		return ::engine::core::configOk<HitMotionConfig>( cfg );
	}
};

} // namespace game::orra::combat

namespace orra::anatomy {
// One-tick instruction to unweight a particular boot. No persistent
// locomotion state is kept here. Transfer owns both ground contacts.
struct BalanceLoss {
	V2 cm{};
	int foot = -1;
	float magnitude = 0;
};

// Two critically damped modes per response. A new hit changes velocity,
// never the joint position. Each mode can receive more than one contact
// in a tick. Peak is an artistic unit, not a tissue tolerance.
class Yield {
public:
	explicit constexpr Yield( float rate ) : omega( rate ) {}
	void kick( float peak ) {
		speed = std::clamp( speed + 2.71828183f * omega * peak, -3.f * omega, 3.f * omega );
	}
	void impulse( float rate ) { speed = std::clamp( speed + rate, -3.f * omega, 3.f * omega ); }
	void step( float dt ) {
		if ( !speed && !position )
			return;
		const auto c = ::engine::graph::springMatrixExp( dt, omega, 1.f );
		const float nextPosition = position * c.p0 + speed * c.p1;
		const float nextSpeed = position * c.v0 + speed * c.v1;
		position = nextPosition;
		speed = nextSpeed;
		if ( fabsf( position ) < 1.e-5f && fabsf( speed ) < 1.e-4f )
			position = speed = 0;
	}
	float value() const { return std::clamp( position, -1.f, 1.f ); }
	void visit( const auto& add ) const {
		add( position );
		add( speed );
	}

private:
	float omega;
	float position = 0, speed = 0;
};

struct SideResponse {
	Yield retract{ 10.1f }, carry{ 4.2f }, open{ 7.6f }, sting{ 8.9f }, knee{ 5.6f }, wince{ 7.4f };
	void visit( const auto& add ) const {
		for ( const Yield* m : { &retract, &carry, &open, &sting, &knee, &wince } )
			m->visit( add );
	}
	void step( float dt ) {
		for ( auto* m : { &retract, &carry, &open, &sting, &knee, &wince } )
			m->step( dt );
	}
};

// The planted hand exchange retains its separate measured compression
// constraint. A pinpoint impact, an equipment catch, a leg withdrawal
// and a broad shoulder load cannot share the same pair of arm targets.
struct HitMotion {
	V3 hipCm{};
	void capture( const M4& pelvis, float bindHeightCm ) {
		hipCm = simd_mul( pelvis, V4{ 0, 0, bindHeightCm, 1 } ).xyz;
	}
	SideResponse side[2]{};
	Yield tuck{ 7.1f }, axial{ 8.2f }, list{ 6.15f }, release{ 3.25f }, rear{ 6.8f }, neck{ 10.5f };
	Yield recoil{ 9.3f }, weight{ 5.2f }, lift{ 9.1f }, breathe{ 3.2f };
	void visit( const auto& add ) const {
		add( hipCm.x );
		add( hipCm.y );
		add( hipCm.z );
		for ( const auto& s : side )
			s.visit( add );
		for ( const Yield* m :
			  { &tuck, &axial, &list, &release, &rear, &neck, &recoil, &weight, &lift, &breathe } )
			m->visit( add );
	}

	BalanceLoss step( const impact::Events& events, const combat::ResponseFrame& frame, float dt ) {
		BalanceLoss balance{};
		V3 total{};
		for ( const auto& e : events )
			if ( e.response.transfer.moving() )
				strike( e, frame, balance, total );
		if ( simd_any( total != V3{} ) ) {
			// Brace uses degrees. These rates divide out its corresponding
			// goals so the same signed moment reaches all three axes.
			const auto spin = combat::ResponseFrame::angularDegreesPerSec( total );
			axial.impulse( spin.z / 28.4f );
			list.impulse( -spin.x / 18.6f );
			recoil.impulse( spin.y / 12.2f );
		}
		for ( auto& s : side )
			s.step( dt );
		for ( auto* m : { &tuck, &axial, &list, &release, &rear, &neck, &recoil, &weight, &lift, &breathe } )
			m->step( dt );
		return balance;
	}

	float tension() const {
		return std::max( { tuck.value(), weight.value(), fabsf( axial.value() ), side[0].retract.value(),
						   side[1].retract.value(), side[0].open.value(), side[1].open.value() } );
	}

private:
	void strike( const impact::Event& e, const combat::ResponseFrame& frame, BalanceLoss& balance, V3& total ) {
		const auto& h = e.hit;
		const auto& d = e.response;
		const auto& j = d.transfer;
		const unsigned site = h.site.part;
		// Only committed loads on the player enter this path. In
		// particular, an opposed return on another body cannot flinch her.
		if ( h.recipient != impact::nell || site >= Count || !d.effective() || e.turned() )
			throw std::invalid_argument( "Misrouted body response" );
		const int arm = armSide( site ), leg = legSide( site );
		// Protection is evaluated after wear. A disabled receiver keeps
		// its anatomical attachment without the protected response.
		const bool guarded = carried( site ) && ( d.outcome.guard == combat::Guard::Blocked ||
												  d.outcome.guard == combat::Guard::Covered );
		const bool head = site == Head || site == Neck;
		const bool narrow = h.shape.action == impact::Action::Pierce || h.shape.action == impact::Action::Slice;
		const bool held = h.shape.action == impact::Action::Pin;
		const bool soft = h.shape.object == impact::Object::Water || h.shape.object == impact::Object::Shade;
		const auto local = frame.project( h.contact.pointCm, j.impulseNs );
		const auto f = impact::unitOr( local.impulseNs, V3{} );
		// Blend across the centre of the actual contact patch. Fold
		// and local pain may be bilateral even with nonzero momentum.
		const float span = std::max( .67f, .5f * sqrtf( j.areaCm2 ) );
		const float toward = arm >= 0	? ( arm ? 1.f : -1.f )
							 : leg >= 0 ? ( leg ? 1.f : -1.f )
										: std::clamp( ( local.pointCm.y - frame.hipCm.y ) / span, -1.f, 1.f );
		const int near = toward > 0.f;
		const float focus = 1.f / ( 1.f + .098f * sqrtf( j.areaCm2 ) );
		const float coupled = impact::unit( d.body * ( 1.18f - .57f * focus ) + .23f * d.strain );
		const float pain = impact::unit( .65f * d.local + .46f * d.cut + .33f * d.strain ) * ( guarded ? .21f
																							   : soft  ? .28f
																									   : 1.f );
		const auto onSide = [&]( int i ) { return .5f * ( 1.f + ( i ? toward : -toward ) ); };
		for ( int i = 0; i < 2; ++i )
			side[i].wince.kick( pain * ( .35f + onSide( i ) * ( ( head ? 1.15f : .83f ) - .35f ) ) );
		breathe.kick( .48f * pain + .26f * coupled );
		if ( held )
			return;
		// A broad lateral hit already moves the root through the
		// observed traveling contact. Do not add its impulse a second time.
		const bool broad = h.shape.object == impact::Object::Palm || h.shape.object == impact::Object::Knuckle;
		const float acute = impact::unit( pain * ( narrow ? 1.38f : 1.f ) + .36f * coupled );
		const float off = guarded ? .23f : broad ? .31f : 1.f;
		const float roll = impact::unit( acute * off + .22f * coupled );
		// Root travel has already been paid. Compression under a pin
		// belongs to its bilateral support solve. All other contacts
		// contribute a signed moment about the same fitted pivot.
		total += local.angularNms;
		if ( arm >= 0 ) {
			const float farther = bone( site ) == int( limb( HandL, arm ) ) ? 1.f : .67f;
			const float draw = impact::unit( ( narrow ? 1.28f : 1.f ) * acute *
											 ( guarded ? .67f
											   : broad ? .63f
													   : 1.f ) );
			side[arm].retract.kick( draw );
			side[arm].carry.kick( draw * ( .61f + .29f * farther ) );
			side[arm].sting.kick( draw * farther );
			side[1 - arm].open.kick( .74f * draw + .22f * coupled );
			tuck.kick( .67f * draw );
			neck.kick( .45f * toward * draw );
		} else if ( leg >= 0 ) {
			side[leg].knee.kick( acute );
			side[1 - leg].open.kick( .73f * acute );
			side[leg].retract.kick( .37f * acute );
			tuck.kick( .72f * acute );
		} else {
			neck.kick( ( head ? 1.f : .44f ) * ( toward * .62f - .38f * f.y ) * roll );
			tuck.kick( roll * ( head ? .71f : 1.13f ) );
			for ( int i = 0; i < 2; ++i ) {
				side[i].retract.kick( onSide( i ) * ( head ? .84f : .58f ) * roll );
				side[i].open.kick( ( 1.f - onSide( i ) ) * ( head ? .37f : .68f ) * roll );
			}
		}
		const float give = impact::unit( .45f * coupled + .65f * d.local * focus ) * ( broad ? .26f : 1.f );
		// Slow counter-rotation follows angular load, never an
		// arbitrary left/right tie at the centreline.
		const float turn = local.angularNms.z;
		release.kick( give * turn / std::hypot( turn, 1.7f ) );
		weight.kick( give );
		lift.kick( ( head ? 1.f : .33f ) * roll );
		rear.kick( std::max( 0.f, f.x ) * give );

		// A catching step can start on contact even without a visual
		// cue. Direction follows the actual local impulse. Keep a
		// stung leg light and place the other leg under a body impact.
		if ( broad || h.shape.object == impact::Object::Swarm )
			return;
		const float need = impact::unit(
			std::max( { leg >= 0 ? acute : 0.f, guarded ? 0.f : .64f * pain, ( coupled - .18f ) * 1.6f } ) );
		if ( need < .155f || balance.magnitude >= need )
			return;
		const int foot = leg >= 0 ? leg : ( fabsf( f.y ) > .34f ? int( f.y > 0.f ) : 1 - near );
		const float out = foot ? 1.f : -1.f;
		const float along = std::clamp( f.x - .11f, -1.f, 1.f );
		const float depth = std::max( .28f, fabsf( along ) );
		balance = { V2{ ( along > 0 ? 1.f : -1.f ) * depth * ( 16.f + 23.f * need ),
						out * ( 6.f + need * 8.f + fabsf( f.y ) * 9.f ) },
					foot, need };
	}
};
} // namespace orra::anatomy
